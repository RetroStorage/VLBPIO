/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the SiS VL-IDE (83C601 / 83C611) VLB IDE
 *          controller.
 *
 *          A model built from what S134XM1.SYS, SIS611.SYS and the OPTi
 *          495 VLB BIOS (vlbide.asm) do, not from a data book. It checks
 *          that software matches that model, not the real chip's quirks.
 *
 *          Unlock, with nothing else touching 1F2h-1F7h or 3F6h between:
 *
 *            in 1F3h; in 1F2h x4; out 1F2h, F3h
 *
 *          Then the chip answers 1F2h reads itself, through a short
 *          sequence of writes (each also reaches the drive):
 *            reads D3h (the ID);       write 1 = wait states (low nibble
 *                                      primary, high secondary)
 *            reads the wait states;    write 2 must be B5h, else it ends
 *            reads the option byte;    write 3 = options (02h PIO 3,
 *                                      10h post write, 20h prefetch)
 *            reads the last register;  write 4 = it, and the sequence ends
 *          Any access to another task-file port or 3F6h also ends it (and
 *          goes to the drive). The primary wait states slow the data port
 *          of both primary drives, the secondary ones (high nibble) both
 *          secondary drives; the card has two channels, and no bit that
 *          turns the secondary off is known. There's no data book with their cycle times, so
 *          these are what HARDTIME measured on a real 83C611 card, for reads
 *          (prefetch, option bit 5, off and on) and writes at wait states
 *          0-7. The rest is stored only.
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
#include <86box/device.h>
#include <86box/hdc.h>
#include <86box/hdc_ide.h>
#include <86box/plat_unused.h>

/* hdc_ide.c's boards; board 0 is the primary channel the chip sits on. */
extern void *ide_boards[];

#ifndef ENABLE_SISVL_LOG
#    define ENABLE_SISVL_LOG 1
#endif
int sisvl_do_log = ENABLE_SISVL_LOG;

static void
sisvl_log(const char *fmt, ...)
{
    va_list ap;

    if (sisvl_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

typedef struct sisvl_t {
    uint8_t step;  /* unlock reads matched: 1 = 1F3h, 2-5 = 1F2h */
    uint8_t cfg;   /* in the config sequence */
    uint8_t cstep; /* writes taken in it */
    uint8_t ws;
    uint8_t opt;
    uint8_t last;
} sisvl_t;

static void
sisvl_timing(const sisvl_t *dev)
{
    /* Writes at wait states 0-7, in clocks, 16-bit and 32-bit. */
    static const uint8_t wr16[8] = { 13, 17, 19, 21, 23, 25, 29, 29 };
    static const uint8_t wr32[8] = { 24, 32, 36, 40, 44, 48, 56, 56 };
    const int            pf      = (dev->opt >> 5) & 1; /* third byte bit 5: prefetch */

    for (int ch = 0; ch < 2; ch++) {
        const int n    = (ch ? (dev->ws >> 4) : dev->ws) & 7;
        int       rd16 = 10 + (2 * n) - (pf ? 3 : 0);
        int       rd32 = 18 + (4 * n) - (pf ? 5 : 0);

        if (!pf && (n == 0)) {
            rd16 = 11;
            rd32 = 19;
        }
        for (int d = 0; d < 2; d++) {
            ide_set_drive_pio_times(ch, d, 0, rd16, rd32);
            ide_set_drive_pio_times(ch, d, 1, wr16[n], wr32[n]);
        }
    }
}

static uint8_t  sisvl_snoop_read(uint16_t addr, void *priv);
static void     sisvl_snoop_write(uint16_t addr, uint8_t val, void *priv);
static uint8_t  sisvl_cfg_readb(uint16_t addr, void *priv);
static uint16_t sisvl_cfg_readw(uint16_t addr, void *priv);
static void     sisvl_cfg_writeb(uint16_t addr, uint8_t val, void *priv);
static void     sisvl_cfg_writew(uint16_t addr, uint16_t val, void *priv);

/* Snooping handlers answer FFh (86Box ANDs the answers on a port) and go
   after the IDE handlers: a handler may only remove the ones before it. */
static void
sisvl_snoop(sisvl_t *dev, int set)
{
    io_handler(set, 0x01f2, 6, sisvl_snoop_read, NULL, NULL, sisvl_snoop_write, NULL, NULL, dev);
    io_handler(set, 0x03f6, 1, sisvl_snoop_read, NULL, NULL, sisvl_snoop_write, NULL, NULL, dev);
}

static void
sisvl_set_cfg(sisvl_t *dev, int on)
{
    if (on == dev->cfg)
        return;

    if (on) {
        sisvl_snoop(dev, 0);
        ide_pri_disable();
        io_sethandler(0x01f0, 8, sisvl_cfg_readb, sisvl_cfg_readw, NULL,
                      sisvl_cfg_writeb, sisvl_cfg_writew, NULL, dev);
        io_sethandler(0x03f6, 1, sisvl_cfg_readb, NULL, NULL, sisvl_cfg_writeb, NULL, NULL, dev);
        dev->cstep = 0;
    } else {
        io_removehandler(0x01f0, 8, sisvl_cfg_readb, sisvl_cfg_readw, NULL,
                         sisvl_cfg_writeb, sisvl_cfg_writew, NULL, dev);
        io_removehandler(0x03f6, 1, sisvl_cfg_readb, NULL, NULL, sisvl_cfg_writeb, NULL, NULL, dev);
        ide_pri_enable();
        sisvl_snoop(dev, 1);
        sisvl_log("SiS VL-IDE: config ended after %i write(s): wait states %02X, options %02X, last %02X\n",
                  dev->cstep, dev->ws, dev->opt, dev->last);
    }
    dev->cfg  = on;
    dev->step = 0;
}

static uint8_t
sisvl_snoop_read(uint16_t addr, void *priv)
{
    sisvl_t *dev = (sisvl_t *) priv;

    if ((addr == 0x01f2) && (dev->step >= 1) && (dev->step <= 4))
        dev->step++;
    else
        dev->step = (addr == 0x01f3) ? 1 : 0;

    return 0xff;
}

static void
sisvl_snoop_write(uint16_t addr, uint8_t val, void *priv)
{
    sisvl_t *dev = (sisvl_t *) priv;

    /* The drive, before this handler, has taken the F3h too. */
    if ((dev->step == 5) && (addr == 0x01f2) && (val == 0xf3)) {
        sisvl_log("SiS VL-IDE: unlocked\n");
        sisvl_set_cfg(dev, 1);
    } else
        dev->step = 0;
}

static uint8_t
sisvl_cfg_value(const sisvl_t *dev)
{
    switch (dev->cstep) {
        case 0:
            return 0xd3;
        case 1:
            return dev->ws;
        case 2:
            return dev->opt;
        default:
            return dev->last;
    }
}

static uint8_t
sisvl_cfg_readb(uint16_t addr, void *priv)
{
    sisvl_t *dev = (sisvl_t *) priv;
    uint8_t  ret;

    if (addr == 0x01f2)
        return sisvl_cfg_value(dev);

    sisvl_set_cfg(dev, 0);
    if (addr == 0x03f6)
        ret = ide_read_alt_status(addr, ide_boards[0]);
    else
        ret = ide_readb(addr, ide_boards[0]);
    return ret;
}

static uint16_t
sisvl_cfg_readw(uint16_t addr, void *priv)
{
    sisvl_t *dev = (sisvl_t *) priv;

    sisvl_set_cfg(dev, 0);
    return ide_readw(addr, ide_boards[0]);
}

static void
sisvl_cfg_writeb(uint16_t addr, uint8_t val, void *priv)
{
    sisvl_t *dev = (sisvl_t *) priv;

    if (addr != 0x01f2) {
        sisvl_set_cfg(dev, 0);
        if (addr == 0x03f6)
            ide_write_devctl(addr, val, ide_boards[0]);
        else
            ide_writeb(addr, val, ide_boards[0]);
        return;
    }

    ide_writeb(addr, val, ide_boards[0]);
    switch (dev->cstep) {
        case 0:
            dev->ws    = val;
            dev->cstep = 1;
            sisvl_timing(dev);
            sisvl_log("SiS VL-IDE: wait states %02X (primary %i, secondary %i)\n",
                      val, val & 0x0f, val >> 4);
            break;
        case 1:
            if (val != 0xb5) {
                sisvl_set_cfg(dev, 0);
                break;
            }
            dev->cstep = 2;
            break;
        case 2:
            dev->opt   = val;
            dev->cstep = 3;
            sisvl_timing(dev);
            sisvl_log("SiS VL-IDE: options %02X\n", val);
            break;
        default:
            dev->last  = val;
            dev->cstep = 4;
            sisvl_set_cfg(dev, 0);
            break;
    }
}

static void
sisvl_cfg_writew(uint16_t addr, uint16_t val, void *priv)
{
    sisvl_t *dev = (sisvl_t *) priv;

    sisvl_set_cfg(dev, 0);
    ide_writew(addr, val, ide_boards[0]);
}

static void
sisvl_reset(void *priv)
{
    sisvl_t *dev = (sisvl_t *) priv;

    sisvl_set_cfg(dev, 0);

    sisvl_snoop(dev, 0);
    sisvl_snoop(dev, 1);

    dev->step = 0;
    dev->ws   = 0x77;
    dev->opt  = 0x00;
    dev->last = 0x00;
    sisvl_timing(dev);
}

static void
sisvl_close(void *priv)
{
    free(priv);
}

static void *
sisvl_init(UNUSED(const device_t *info))
{
    sisvl_t *dev = (sisvl_t *) calloc(1, sizeof(sisvl_t));

    device_add(&ide_vlb_2ch_device);

    sisvl_snoop(dev, 1);
    dev->ws = 0x77;
    sisvl_timing(dev);

    return dev;
}

const device_t ide_sisvl_vlb_device = {
    .name          = "SiS VL-IDE (83C601/611) VLB",
    .internal_name = "ide_sisvl_vlb",
    .flags         = DEVICE_VLB,
    .local         = 0,
    .init          = sisvl_init,
    .close         = sisvl_close,
    .reset         = sisvl_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = NULL,
    .short_name    = "SiS VL-IDE",
    .ide_boards    = ide_boards_pri_sec
};
