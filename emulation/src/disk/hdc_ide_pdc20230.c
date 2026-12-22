/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the Promise PDC20230-C and PDC20630 VLB IDE
 *          controllers.
 *
 *          A model built from what the drivers do (Promise VG4 3.3, Linux
 *          pata_legacy, Petr Soucek's notes) and what the OPTi 495 VLB
 *          BIOS (vlbide.asm) reads and writes, not from a data book or
 *          the silicon. It checks that software matches that model, not
 *          the real chips' quirks.
 *
 *          Both chips sit on the primary task file. Config mode is entered
 *          by this sequence, with nothing else touching 1F2h-1F7h or 3F6h
 *          in between:
 *
 *            in 1F5h; out 1F2h, (in 1F2h) | 80h; in 1F2h;
 *            in 3F6h; in 3F6h; in 1F2h; in 1F2h
 *
 *          From then on the chip, not the drive, answers 1F0h-1F7h:
 *            1F2h  config register 2 (bit 0, bit 6 = maximum speed);
 *                  bit 7 always reads 0 (the drivers' test)
 *            1F3h  speed: bits 0-2 drive 0, 3-5 drive 1, 6 = bus <= 33 MHz
 *            1F4h  enables: bit 3 = 20630 1F8h/1F9h pair, bits 4-5 IORDY,
 *                  bits 6-7 fast
 *            1F5h  a read leaves config mode
 *          Everything else reads FFh and writes go nowhere. Once config
 *          mode ends, each drive's data port is slowed by its speed's
 *          cycle: MR BIOS 3.21's clocks for speeds 0-7 (with bit 6 of
 *          1F3h set 21 20 17 16 13 12 9 8, clear 31 28 26 25 20 19 15 12).
 *          Speed 7 with the drive's fast bit (1F4h bit 6/7) is taken as 7
 *          clocks: 229 ns per word measured on a real PDC20630, less the
 *          about 21 ns the other speeds measured above their clocks.
 *
 *          The PDC20630 only, with 1F4h bit 3 set: 1F8h is an index register
 *          whose bits 0-2 read back (the drivers' 20630 test), with data at
 *          1F9h. Registers 0-3 are the DMA timing words; register 7 is the
 *          transfer status. And it does multiword DMA, as PROMISE.SYS 3.3
 *          uses it (0554h, 062Fh): the DMA runs between the drive and the
 *          chip, and the host moves the data by PIO at 1F0h, a sector at a
 *          time, polling register 7:
 *            READ DMA (C8h):  bit 1 = a sector is ready to read at 1F0h
 *            WRITE DMA (CAh): bit 0 = the chip is ready for a sector
 *            both:            bit 4 = done or error
 *          Here the drive's side goes through 86Box's bus master hook, which
 *          also makes the drive offer DMA modes in IDENTIFY; the PDC20230-C
 *          has none, so its drive shows no DMA and DMA commands abort.
 *
 * Authors: Douglar's VLB project, with Claude.
 *
 *          Copyright 2026 Douglar.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#define HAVE_STDARG_H
#include <86box/86box.h>
#include "cpu.h"
#include <86box/io.h>
#include <86box/pic.h>
#include <86box/device.h>
#include <86box/hdc.h>
#include <86box/hdc_ide.h>
#include <86box/plat_unused.h>

/* hdc_ide.c's boards; board 0 is the primary channel the chip sits on. */
extern void *ide_boards[];

#ifndef ENABLE_PDC20230_LOG
#    define ENABLE_PDC20230_LOG 1
#endif
int pdc20230_do_log = ENABLE_PDC20230_LOG;

static void
pdc20230_log(const char *fmt, ...)
{
    va_list ap;

    if (pdc20230_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

/* Unlock sequence steps. */
enum {
    STEP_IDLE = 0, /* waiting for in 1F5h */
    STEP_1F5,      /* in 1F5h seen; in 1F2h may follow; then out 1F2h bit 7 */
    STEP_W1F2,     /* out 1F2h with bit 7 seen: in 1F2h next */
    STEP_R1F2,     /* in 3F6h next */
    STEP_3F6A,     /* in 3F6h again next */
    STEP_3F6B,     /* in 1F2h next */
    STEP_R1F2B     /* in 1F2h next: config mode */
};

/* PDC20630 DMA states. */
enum {
    DMA_NONE = 0,
    DMA_READ_WAIT,  /* READ DMA issued, the drive hasn't sent the data yet */
    DMA_READ_DATA,  /* the chip holds data for the host */
    DMA_WRITE_DATA, /* WRITE DMA issued, the host is filling the chip */
    DMA_WRITE_WAIT, /* the chip is full, the drive hasn't taken it yet */
    DMA_DONE
};

#define PDC_BUF_SIZE (256 * 512)

typedef struct pdc20230_t {
    uint8_t  is_20630;
    uint8_t  step;
    uint8_t  in_cfg;
    uint8_t  regs[8];  /* config registers, by port & 7 */
    uint8_t  ext_idx;  /* PDC20630 1F8h index */
    uint8_t  ext[8];   /* PDC20630 1F9h data, by index */

    /* PDC20630 DMA */
    uint8_t  dma;      /* DMA_* */
    uint8_t  taken;    /* the chip has 1F0h-1F7h and 3F6h from the IDE */
    uint8_t  count;    /* the last 1F2h written: sectors for the command */
    uint32_t len;      /* bytes in the transfer */
    uint32_t pos;      /* bytes the host has moved */
    uint8_t *buf;
} pdc20230_t;

static void
pdc20230_timing(const pdc20230_t *dev)
{
    static const uint8_t clocks[2][8] = {
        { 31, 28, 26, 25, 20, 19, 15, 12 }, /* 1F3h bit 6 clear */
        { 21, 20, 17, 16, 13, 12, 9, 8 }    /* 1F3h bit 6 set: bus <= 33 MHz */
    };

    for (int d = 0; d < 2; d++) {
        const int speed = (dev->regs[3] >> (3 * d)) & 7;
        int       clk   = clocks[(dev->regs[3] >> 6) & 1][speed];

        /* What beats speed 7, by a clock on the PDC20630 (fast mode, 1F4h bits
           6-7) and two on the PDC20230-C (maximum speed, 1F2h bit 6; not timed
           with the bus clock bit clear). The PDC20630's IORDY mode (1F4h bits
           4-5) runs 6 clocks whatever the speed. */
        if (speed == 7) {
            if (dev->is_20630 && (dev->regs[4] & (0x40 << d)))
                clk -= 1;
            else if (!dev->is_20630 && (dev->regs[2] & 0x40))
                clk -= 2;
        }
        if (dev->is_20630 && (dev->regs[4] & (0x10 << d)))
            clk = 6;

        const double ns = ide_bus_clocks_ns(clk);
        ide_set_drive_pio_cycle_ns(0, d, ns, ns);
    }
}

static uint8_t pdc20230_snoop_read(uint16_t addr, void *priv);
static void    pdc20230_snoop_write(uint16_t addr, uint8_t val, void *priv);
static uint8_t pdc20230_cfg_read(uint16_t addr, void *priv);
static void    pdc20230_cfg_write(uint16_t addr, uint8_t val, void *priv);
static uint8_t  pdc_dma_readb(uint16_t addr, void *priv);
static uint16_t pdc_dma_readw(uint16_t addr, void *priv);
static uint32_t pdc_dma_readl(uint16_t addr, void *priv);
static void     pdc_dma_writeb(uint16_t addr, uint8_t val, void *priv);
static void     pdc_dma_writew(uint16_t addr, uint16_t val, void *priv);
static void     pdc_dma_writel(uint16_t addr, uint32_t val, void *priv);

/* The snooping handlers answer FFh, which leaves the drive's value as it is
   (86Box ANDs the answers of all the handlers on a port). They must come
   after the IDE handlers in each port's list: a handler may only remove the
   ones before it while the port is being served. */
static void
pdc20230_snoop(pdc20230_t *dev, int set)
{
    io_handler(set, 0x01f2, 6,
               pdc20230_snoop_read, NULL, NULL,
               pdc20230_snoop_write, NULL, NULL, dev);
    io_handler(set, 0x03f6, 1,
               pdc20230_snoop_read, NULL, NULL,
               pdc20230_snoop_write, NULL, NULL, dev);
}

static void
pdc20230_set_cfg(pdc20230_t *dev, int on)
{
    if (on) {
        pdc20230_snoop(dev, 0);
        ide_pri_disable();
        io_sethandler(0x01f0, 8,
                      pdc20230_cfg_read, NULL, NULL,
                      pdc20230_cfg_write, NULL, NULL, dev);
        dev->in_cfg = 1;
        pdc20230_log("PDC20%s: config mode on\n", dev->is_20630 ? "630" : "230-C");
    } else {
        io_removehandler(0x01f0, 8,
                         pdc20230_cfg_read, NULL, NULL,
                         pdc20230_cfg_write, NULL, NULL, dev);
        ide_pri_enable();
        pdc20230_snoop(dev, 1);
        dev->in_cfg = 0;
        pdc20230_timing(dev);
        pdc20230_log("PDC20%s: config mode off: 1F2h=%02X 1F3h=%02X 1F4h=%02X"
                     " (speed drive 0 = %i, drive 1 = %i)\n",
                     dev->is_20630 ? "630" : "230-C",
                     dev->regs[2], dev->regs[3], dev->regs[4],
                     dev->regs[3] & 7, (dev->regs[3] >> 3) & 7);
    }
    dev->step = STEP_IDLE;
}

/* PDC20630: while the chip holds DMA data, it answers 1F0h itself and passes
   the other task-file ports and 3F6h on to the drive. */
static void
pdc_dma_take(pdc20230_t *dev, int take)
{
    if (take == dev->taken)
        return;

    if (take) {
        pdc20230_snoop(dev, 0);
        ide_pri_disable();
        io_sethandler(0x01f0, 8,
                      pdc_dma_readb, pdc_dma_readw, pdc_dma_readl,
                      pdc_dma_writeb, pdc_dma_writew, pdc_dma_writel, dev);
        io_sethandler(0x03f6, 1,
                      pdc_dma_readb, NULL, NULL,
                      pdc_dma_writeb, NULL, NULL, dev);
    } else {
        io_removehandler(0x01f0, 8,
                         pdc_dma_readb, pdc_dma_readw, pdc_dma_readl,
                         pdc_dma_writeb, pdc_dma_writew, pdc_dma_writel, dev);
        io_removehandler(0x03f6, 1,
                         pdc_dma_readb, NULL, NULL,
                         pdc_dma_writeb, NULL, NULL, dev);
        ide_pri_enable();
        pdc20230_snoop(dev, 1);
    }
    dev->taken = take;
}

static uint8_t
pdc_dma_status(const pdc20230_t *dev)
{
    switch (dev->dma) {
        case DMA_READ_DATA:
            return ((dev->len - dev->pos) >= 512) ? 0x02 : 0x00;
        case DMA_WRITE_DATA:
            return 0x01;
        case DMA_DONE:
            return 0x10;
        default:
            return 0x00;
    }
}

/* A sector's worth of bytes moved by the host. */
static void
pdc_dma_moved(pdc20230_t *dev, int n)
{
    dev->pos += n;
    if (dev->pos < dev->len)
        return;

    if (dev->dma == DMA_READ_DATA) {
        dev->dma = DMA_DONE;
        pdc_dma_take(dev, 0);
        pdc20230_log("PDC20630: DMA read, %i bytes to the host\n", dev->len);
    } else if (dev->dma == DMA_WRITE_DATA) {
        dev->dma = DMA_WRITE_WAIT; /* the drive takes it at its next try */
    }
}

static uint16_t
pdc_dma_data_in(pdc20230_t *dev, int bytes)
{
    uint16_t ret = 0xffff;

    if ((dev->dma != DMA_READ_DATA) || (dev->pos >= dev->len))
        return (bytes == 1) ? 0xff : 0xffff;

    ret = dev->buf[dev->pos];
    if (bytes == 2)
        ret |= dev->buf[dev->pos + 1] << 8;
    pdc_dma_moved(dev, bytes);
    return ret;
}

static void
pdc_dma_data_out(pdc20230_t *dev, uint16_t val, int bytes)
{
    if ((dev->dma != DMA_WRITE_DATA) || (dev->pos >= dev->len))
        return;

    dev->buf[dev->pos] = val & 0xff;
    if (bytes == 2)
        dev->buf[dev->pos + 1] = val >> 8;
    pdc_dma_moved(dev, bytes);
}

static uint8_t
pdc_dma_readb(uint16_t addr, void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;

    if (addr == 0x01f0)
        return pdc_dma_data_in(dev, 1);
    if (addr == 0x03f6)
        return ide_read_alt_status(addr, ide_boards[0]);
    return ide_readb(addr, ide_boards[0]);
}

static uint16_t
pdc_dma_readw(uint16_t addr, void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;

    if (addr == 0x01f0)
        return pdc_dma_data_in(dev, 2);
    return ide_readw(addr, ide_boards[0]);
}

static uint32_t
pdc_dma_readl(uint16_t addr, void *priv)
{
    uint32_t ret = pdc_dma_readw(addr, priv);

    return ret | ((uint32_t) pdc_dma_readw(addr, priv) << 16);
}

static void
pdc_dma_writeb(uint16_t addr, uint8_t val, void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;

    if (addr == 0x01f0) {
        pdc_dma_data_out(dev, val, 1);
        return;
    }
    if (addr == 0x03f6) {
        ide_write_devctl(addr, val, ide_boards[0]);
        return;
    }
    ide_writeb(addr, val, ide_boards[0]);
    if (addr == 0x01f7) {
        /* A new command (or PROMISE.SYS's 02h on a timeout) ends the transfer. */
        dev->dma = DMA_NONE;
        pdc_dma_take(dev, 0);
    }
}

static void
pdc_dma_writew(uint16_t addr, uint16_t val, void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;

    if (addr == 0x01f0) {
        pdc_dma_data_out(dev, val, 2);
        return;
    }
    pdc_dma_writeb(addr, val & 0xff, priv);
    pdc_dma_writeb(addr + 1, val >> 8, priv);
}

static void
pdc_dma_writel(uint16_t addr, uint32_t val, void *priv)
{
    pdc_dma_writew(addr, val & 0xffff, priv);
    if (addr == 0x01f0)
        pdc_dma_writew(addr, val >> 16, priv);
    else
        pdc_dma_writew(addr + 2, val >> 16, priv);
}

/* 86Box's bus master hook: the drive's side of the DMA. */
static int
pdc_dma(uint8_t *data, int transfer_length, UNUSED(int total_length), int out, void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;

    if (transfer_length > PDC_BUF_SIZE)
        transfer_length = PDC_BUF_SIZE;

    if (!out) {
        /* Drive to chip: the host can read it now. */
        if (dev->dma != DMA_READ_WAIT)
            return 0;
        memcpy(dev->buf, data, transfer_length);
        dev->len = transfer_length;
        dev->pos = 0;
        dev->dma = DMA_READ_DATA;
        pdc_dma_take(dev, 1);
        return 1;
    }

    /* Chip to drive: only once the host has filled it. 2 = not yet, try
       again later (86Box keeps the drive waiting with DRQ set). */
    if (dev->dma == DMA_WRITE_DATA)
        return 2;
    if (dev->dma != DMA_WRITE_WAIT)
        return 0;
    memcpy(data, dev->buf, transfer_length);
    dev->dma = DMA_DONE;
    pdc_dma_take(dev, 0);
    pdc20230_log("PDC20630: DMA write, %i bytes to the drive\n", transfer_length);
    return 1;
}

static void
pdc_dma_irq(uint8_t status, void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;
    int         set = !!(status & 0x04);

    /* A drive that ends a DMA command without moving data has failed it. */
    if (set && ((dev->dma == DMA_READ_WAIT) || (dev->dma == DMA_WRITE_DATA))) {
        pdc20230_log("PDC20630: DMA command ended by the drive without data\n");
        dev->dma = DMA_DONE;
        pdc_dma_take(dev, 0);
    }

    picint_common(1 << 14, PIC_IRQ_EDGE, set, NULL);
}

static uint8_t
pdc20230_snoop_read(uint16_t addr, void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;

    switch (dev->step) {
        case STEP_1F5:
            if (addr == 0x01f2)
                return 0xff; /* the read before the write */
            break;
        case STEP_W1F2:
            if (addr == 0x01f2) {
                dev->step = STEP_R1F2;
                return 0xff;
            }
            break;
        case STEP_R1F2:
            if (addr == 0x03f6) {
                dev->step = STEP_3F6A;
                return 0xff;
            }
            break;
        case STEP_3F6A:
            if (addr == 0x03f6) {
                dev->step = STEP_3F6B;
                return 0xff;
            }
            break;
        case STEP_3F6B:
            if (addr == 0x01f2) {
                dev->step = STEP_R1F2B;
                return 0xff;
            }
            break;
        case STEP_R1F2B:
            if (addr == 0x01f2) {
                /* This read still comes from the drive; the next one is ours. */
                pdc20230_set_cfg(dev, 1);
                return 0xff;
            }
            break;
        default:
            break;
    }

    dev->step = (addr == 0x01f5) ? STEP_1F5 : STEP_IDLE;
    return 0xff;
}

static void
pdc20230_snoop_write(uint16_t addr, uint8_t val, void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;

    if ((dev->step == STEP_1F5) && (addr == 0x01f2) && (val & 0x80))
        dev->step = STEP_W1F2;
    else
        dev->step = STEP_IDLE;

    if (addr == 0x01f2)
        dev->count = val;

    if (dev->is_20630 && (addr == 0x01f7)) {
        /* The drive (before this handler) has taken the command already. */
        switch (val) {
            case 0xc8: /* READ DMA */
            case 0xc9:
                dev->dma = DMA_READ_WAIT;
                dev->len = dev->pos = 0;
                break;
            case 0xca: /* WRITE DMA */
            case 0xcb:
                dev->dma = DMA_WRITE_DATA;
                dev->len = (dev->count ? dev->count : 256) * 512;
                dev->pos = 0;
                pdc_dma_take(dev, 1);
                break;
            default:
                dev->dma = DMA_NONE;
                break;
        }
    }
}

static uint8_t
pdc20230_cfg_read(uint16_t addr, void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;
    uint8_t     ret = 0xff;

    switch (addr & 7) {
        case 2:
            ret = dev->regs[2] & 0x7f;
            break;
        case 3:
        case 4:
            ret = dev->regs[addr & 7];
            break;
        case 5:
            pdc20230_set_cfg(dev, 0);
            break;
        default:
            break;
    }

    return ret;
}

static void
pdc20230_cfg_write(uint16_t addr, uint8_t val, void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;

    switch (addr & 7) {
        case 2:
        case 3:
        case 4:
            dev->regs[addr & 7] = val;
            break;
        default:
            break;
    }
}

/* PDC20630 only: the 1F8h index / 1F9h data pair, decoded while 1F4h bit 3
   is set. */
static uint8_t
pdc20630_ext_read(uint16_t addr, void *priv)
{
    const pdc20230_t *dev = (pdc20230_t *) priv;

    if (!dev->is_20630 || !(dev->regs[4] & 0x08))
        return 0xff;

    if (addr == 0x01f8)
        return dev->ext_idx & 0x07;

    if ((dev->ext_idx & 0x07) == 7)
        return pdc_dma_status(dev);

    return dev->ext[dev->ext_idx & 0x07];
}

static void
pdc20630_ext_write(uint16_t addr, uint8_t val, void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;

    if (!dev->is_20630 || !(dev->regs[4] & 0x08))
        return;

    if (addr == 0x01f8)
        dev->ext_idx = val;
    else if ((dev->ext_idx & 0x07) != 7) {
        dev->ext[dev->ext_idx & 0x07] = val;
        pdc20230_log("PDC20630: DMA timing register %i <- %02X\n", dev->ext_idx & 0x07, val);
    }
}

static void
pdc20230_reset(void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;

    if (dev->in_cfg)
        pdc20230_set_cfg(dev, 0);
    if (dev->taken)
        pdc_dma_take(dev, 0);

    /* Put the snooping handlers back after the IDE ones. */
    pdc20230_snoop(dev, 0);
    pdc20230_snoop(dev, 1);

    memset(dev->regs, 0x00, sizeof(dev->regs));
    memset(dev->ext, 0x00, sizeof(dev->ext));
    dev->ext_idx = 0;
    dev->step    = STEP_IDLE;
    dev->dma     = DMA_NONE;
    pdc20230_timing(dev);

    if (dev->is_20630)
        ide_set_bus_master(0, pdc_dma, pdc_dma_irq, dev);
}

static void
pdc20230_close(void *priv)
{
    pdc20230_t *dev = (pdc20230_t *) priv;

    free(dev->buf);
    free(dev);
}

static void *
pdc20230_init(const device_t *info)
{
    pdc20230_t *dev = (pdc20230_t *) calloc(1, sizeof(pdc20230_t));

    dev->is_20630 = info->local;

    device_add(&ide_vlb_device);
    pdc20230_timing(dev);

    pdc20230_snoop(dev, 1);
    io_sethandler(0x01f8, 2,
                  pdc20630_ext_read, NULL, NULL,
                  pdc20630_ext_write, NULL, NULL, dev);

    if (dev->is_20630) {
        dev->buf = (uint8_t *) calloc(1, PDC_BUF_SIZE);
        ide_set_bus_master(0, pdc_dma, pdc_dma_irq, dev);
    }

    return dev;
}

const device_t ide_pdc20230c_vlb_device = {
    .name          = "Promise PDC20230-C VLB",
    .internal_name = "ide_pdc20230c_vlb",
    .flags         = DEVICE_VLB,
    .local         = 0,
    .init          = pdc20230_init,
    .close         = pdc20230_close,
    .reset         = pdc20230_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = NULL,
    .short_name    = "PDC20230-C",
    .ide_boards    = ide_boards_primary
};

const device_t ide_pdc20630_vlb_device = {
    .name          = "Promise PDC20630 VLB",
    .internal_name = "ide_pdc20630_vlb",
    .flags         = DEVICE_VLB,
    .local         = 1,
    .init          = pdc20230_init,
    .close         = pdc20230_close,
    .reset         = pdc20230_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = NULL,
    .short_name    = "PDC20630",
    .ide_boards    = ide_boards_primary
};
