/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the Holtek HT-6560A and HT-6560B VLB IDE
 *          controllers.
 *
 *          A model built from what the vendor drivers (HTIDE 1.80 for the
 *          6560A, 2.41 for the 6560B), Linux ht6560b.c and the OPTi 495
 *          VLB BIOS (vlbide.asm) do, and from what Douglar's cards answer,
 *          not from a data book. It checks that software matches that
 *          model, not the real chips' quirks.
 *
 *          The chip has one port, 3E6h, and listens to writes of 1F6h:
 *
 *          - Reads of 3E6h count. The first four answer the chip's idle
 *            byte (6560A 0Fh, 6560B 03h, as Douglar's cards do). After
 *            four, the chip is open: reads answer 00h (6560A) or BFh
 *            (6560B), and every write to 3E6h is the config byte.
 *          - While open, a write of 3E6h arms the timing: the next write
 *            to 1F6h is taken as the timing byte (recovery << 4 | active)
 *            and closes the chip. That write also reaches the drive (the
 *            model doesn't know whether the real chip passes it on).
 *          - Writes to 3E6h while closed are ignored.
 *
 *          The drivers' detection (four rounds of out 3E6h,0 / in 3E6h:
 *          the 6560A answers 0Fh 0Fh 0Fh 00h, the 6560B 03h 03h 03h BFh)
 *          and their timing write (four reads, config, timing to 1F6h,
 *          in 1F7h) both work against it. The timing slows the data port
 *          of both drives by its cycle (active + recovery clocks; a nibble
 *          of 0 is 16, and on the 6560A a recovery of 1 is 17). The config
 *          byte is stored only.
 *
 *          Two channels. Config bit 0 picks the one the chip serves (6560B
 *          PSPORT: clear = primary; 6560A: set = primary), and a timing
 *          write goes to that channel's base+6 (1F6h or 176h); each channel
 *          keeps its own timing. The chip seems to answer on one channel
 *          at a time: HTIDE 2.41 parks the 6560B on 170h and the primary
 *          stops answering. So by default (an option) the channel not
 *          selected reads FFh and drops writes until config selects it
 *          again.
 *
 *          The 6560A also wedges (an option, on by default) on a 32-bit read
 *          of the data port while the drive has no data waiting (no DRQ):
 *          MR BIOS's 32-bit check (33h to the sector count, then a dword
 *          from 1F0h) hung Douglar's board at POST that way, with prefetch
 *          on; the next access to the chip never finished. 86Box can't stall
 *          an I/O read, so the channel reads busy (80h) and drops writes
 *          until a hard reset: software then times out where the board
 *          hung. Not seen on the 6560B. Not known: whether a 16-bit read, or
 *          prefetch off, does it too.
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

/* hdc_ide.c's boards; board 0 is the primary channel this chip sits on. */
extern void *ide_boards[];

#ifndef ENABLE_HT6560_LOG
#    define ENABLE_HT6560_LOG 1
#endif
int ht6560_do_log = ENABLE_HT6560_LOG;

static void
ht6560_log(const char *fmt, ...)
{
    va_list ap;

    if (ht6560_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

typedef struct ht6560_t {
    uint8_t is_b;
    uint8_t reads;  /* reads of 3E6h while closed, up to 4 */
    uint8_t open;
    uint8_t armed;  /* the next write to the selected channel's base+6 is the timing */
    uint8_t config;
    uint8_t timing[2];   /* per channel */
    uint8_t config_writes;
    uint8_t timing_writes;
    uint8_t swallow;     /* the timing write doesn't reach the drive */
    uint8_t last_sel[2]; /* the last drive-select value each channel's drive took */
    uint8_t wedge;       /* 6560A: a 32-bit data-port read with no DRQ wedges it */
    uint8_t one_chan;    /* the chip serves only the channel config bit 0 selects */
    uint8_t sel;         /* the selected channel: 0 primary, 1 secondary */
} ht6560_t;

/* Config bit 0 picks the channel: on the 6560B (PSPORT) clear = primary,
   on the 6560A set = primary (the data books; the drivers write 1Ch and 07h
   for the primary). */
static uint8_t
ht6560_sel_of(const ht6560_t *dev, uint8_t config)
{
    return dev->is_b ? (config & 1) : !(config & 1);
}

static void
ht6560_timing(const ht6560_t *dev, int ch)
{
    int act = dev->timing[ch] & 0x0f;
    int rec = dev->timing[ch] >> 4;

    if (act == 0)
        act = 16;
    if (rec == 0)
        rec = 16;
    else if ((rec == 1) && !dev->is_b)
        rec = 17;

    /* Prefetch makes the 6560B's reads slower and the 6560A's faster.
       6560B: config bit 5 set = on; 6560A: bit 1 clear = on. */
    static const ide_pio_extra_t rd_b[2] = { { 0, 0, 5, 5, 0 }, { 0, 0, 9, 11, 0 } }; /* off, on */
    static const ide_pio_extra_t rd_a[2] = { { 0, 0, 8, 10, 0 }, { 0, 0, 0, 0, 0 } };
    static const ide_pio_extra_t wr_b    = { 0, 0, 5, 5, 0 };
    static const ide_pio_extra_t wr_a    = { 0, 0, 0, 0, 0 };
    const int                    pf      = dev->is_b ? ((dev->config >> 5) & 1) : !(dev->config & 0x02);

    for (int d = 0; d < 2; d++) {
        if (dev->is_b && !pf && (rec == 2)) /* recovery 2 skips the wait on reads */
            ide_set_drive_pio_times(ch, d, 0, (act < 5) ? 7 : (act + 2), (2 * act) + 4);
        else
            ide_set_drive_pio_clocks(ch, d, 0, act, rec, dev->is_b ? &rd_b[pf] : &rd_a[pf]);
        ide_set_drive_pio_clocks(ch, d, 1, act, rec, dev->is_b ? &wr_b : &wr_a);
    }
}

/* Switch the chip to a channel: with one_chan, the other one stops
   answering (HTIDE 2.41 parks the 6560B on 170h and the primary goes dark). */
static void
ht6560_select(ht6560_t *dev, uint8_t sel)
{
    if (sel != dev->sel)
        ht6560_log("HT-6560%c: now on the %s channel\n", dev->is_b ? 'B' : 'A', sel ? "secondary" : "primary");
    dev->sel = sel;
    ide_set_board_absent(sel ? 0 : 1, dev->one_chan);
    ide_set_board_absent(sel ? 1 : 0, 0);
}

static uint8_t
ht6560_read(UNUSED(uint16_t addr), void *priv)
{
    ht6560_t *dev = (ht6560_t *) priv;

    if (dev->open)
        return dev->is_b ? 0xbf : 0x00;

    if (++dev->reads >= 4) {
        dev->reads = 4;
        dev->open  = 1;
    }

    return dev->is_b ? 0x03 : 0x0f;
}

static void
ht6560_write(UNUSED(uint16_t addr), uint8_t val, void *priv)
{
    ht6560_t *dev = (ht6560_t *) priv;

    if (!dev->open) {
        ht6560_log("HT-6560%c: 3E6h <- %02X ignored (closed)\n",
                   dev->is_b ? 'B' : 'A', val);
        return;
    }

    dev->config = val;
    dev->armed  = 1;
    dev->config_writes++;
    ht6560_select(dev, ht6560_sel_of(dev, val));
    ht6560_log("HT-6560%c: config %02X (%s channel)\n", dev->is_b ? 'B' : 'A', val,
               dev->sel ? "secondary" : "primary");
}

/* Listens to 1F6h and 176h after the IDE handlers; answers nothing. */
static void
ht6560_sel_write(uint16_t addr, uint8_t val, void *priv)
{
    ht6560_t *dev = (ht6560_t *) priv;
    int       ch  = (addr == 0x0176);

    if (!dev->armed || (ch != dev->sel)) {
        dev->last_sel[ch] = val;
        return;
    }

    dev->timing[ch] = val;
    if (dev->swallow) {
        /* The IDE handler, before this one, has already taken the write:
           give the drive its old select value back, straight to the IDE
           board (not through outb(), which would run the port's handlers
           again from inside them). */
        if (ide_boards[ch] != NULL)
            ide_writeb(addr, dev->last_sel[ch], ide_boards[ch]);
        ht6560_log("HT-6560%c: %03Xh <- %02X kept from the drive (select stays %02X)\n",
                   dev->is_b ? 'B' : 'A', addr, val, dev->last_sel[ch]);
    }
    dev->timing_writes++;
    dev->armed = 0;
    dev->open  = 0;
    dev->reads = 0;

    ht6560_timing(dev, ch);
    ht6560_log("HT-6560%c: %s timing %02X, config %02X\n",
               dev->is_b ? 'B' : 'A', ch ? "secondary" : "primary", val, dev->config);
}

/* A 32-bit data-port read with no DRQ (hdc_ide.c's idle32 hook). */
static void
ht6560_idle32(void *priv)
{
    const ht6560_t *dev = (ht6560_t *) priv;

    if (!dev->wedge)
        return;
    ide_set_board_wedged(dev->sel, 1);
    ht6560_log("HT-6560A: wedged by a 32-bit data-port read with no data waiting "
               "(as on Douglar's card); the channel reads busy until a hard reset\n");
}

static void
ht6560_handlers(ht6560_t *dev)
{
    /* Put the select listeners back after the IDE handlers. */
    io_removehandler(0x01f6, 1, NULL, NULL, NULL, ht6560_sel_write, NULL, NULL, dev);
    io_removehandler(0x0176, 1, NULL, NULL, NULL, ht6560_sel_write, NULL, NULL, dev);
    io_sethandler(0x01f6, 1, NULL, NULL, NULL, ht6560_sel_write, NULL, NULL, dev);
    io_sethandler(0x0176, 1, NULL, NULL, NULL, ht6560_sel_write, NULL, NULL, dev);
}

static void
ht6560_reset(void *priv)
{
    ht6560_t *dev = (ht6560_t *) priv;

    dev->reads  = 0;
    dev->open   = 0;
    dev->armed  = 0;
    dev->config = dev->is_b ? 0x1c : 0x05; /* the drivers' defaults: primary */
    dev->timing[0] = dev->timing[1] = 0xff;
    ide_set_board_wedged(0, 0);
    ide_set_board_wedged(1, 0);
    dev->sel = 0;
    ht6560_select(dev, ht6560_sel_of(dev, dev->config));
    ht6560_timing(dev, 0);
    ht6560_timing(dev, 1);
    ht6560_handlers(dev);
}

static void
ht6560_close(void *priv)
{
    ht6560_t *dev = (ht6560_t *) priv;

    free(dev);
}

static void *
ht6560_init(const device_t *info)
{
    ht6560_t *dev = (ht6560_t *) calloc(1, sizeof(ht6560_t));

    dev->is_b        = info->local;
    dev->swallow     = !device_get_config_int("timing_to_drive");
    dev->one_chan    = device_get_config_int("one_channel");
    dev->last_sel[0] = dev->last_sel[1] = 0xa0;
    dev->config      = dev->is_b ? 0x1c : 0x05;
    dev->timing[0]   = dev->timing[1] = 0xff;

    device_add(&ide_vlb_2ch_device);
    ht6560_timing(dev, 0);
    ht6560_timing(dev, 1);
    ht6560_select(dev, ht6560_sel_of(dev, dev->config));
    if (!dev->is_b) {
        dev->wedge = device_get_config_int("wedge_idle32");
        ide_set_idle32_hook(0, ht6560_idle32, dev);
        ide_set_idle32_hook(1, ht6560_idle32, dev);
    }

    io_sethandler(0x03e6, 1, ht6560_read, NULL, NULL, ht6560_write, NULL, NULL, dev);
    io_sethandler(0x01f6, 1, NULL, NULL, NULL, ht6560_sel_write, NULL, NULL, dev);
    io_sethandler(0x0176, 1, NULL, NULL, NULL, ht6560_sel_write, NULL, NULL, dev);

    return dev;
}

// clang-format off
#define HT6560_ONE_CHANNEL { \
        .name           = "one_channel", \
        .description    = "Serves one channel at a time (config bit 0); the other doesn't answer", \
        .type           = CONFIG_BINARY, \
        .default_string = NULL, \
        .default_int    = 1, \
        .file_filter    = NULL, \
        .spinner        = { 0 }, \
        .selection      = { { 0 } }, \
        .bios           = { { 0 } } \
    }
static const device_config_t ht6560_config[] = {
    HT6560_ONE_CHANNEL,
    {
        .name           = "timing_to_drive",
        .description    = "Timing write to 1F6h also reaches the drive",
        .type           = CONFIG_BINARY,
        .default_string = NULL,
        .default_int    = 1,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios           = { { 0 } }
    },
    { .name = "", .description = "", .type = CONFIG_END }
};
static const device_config_t ht6560a_config[] = {
    HT6560_ONE_CHANNEL,
    {
        .name           = "timing_to_drive",
        .description    = "Timing write to 1F6h also reaches the drive",
        .type           = CONFIG_BINARY,
        .default_string = NULL,
        .default_int    = 1,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios           = { { 0 } }
    },
    {
        .name           = "wedge_idle32",
        .description    = "Wedge on a 32-bit data-port read with no data waiting",
        .type           = CONFIG_BINARY,
        .default_string = NULL,
        .default_int    = 1,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios           = { { 0 } }
    },
    { .name = "", .description = "", .type = CONFIG_END }
};
// clang-format on

const device_t ide_ht6560a_vlb_device = {
    .name          = "Holtek HT-6560A VLB",
    .internal_name = "ide_ht6560a_vlb",
    .flags         = DEVICE_VLB,
    .local         = 0,
    .init          = ht6560_init,
    .close         = ht6560_close,
    .reset         = ht6560_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = ht6560a_config,
    .short_name    = "HT-6560A",
    .ide_boards    = ide_boards_pri_sec
};

const device_t ide_ht6560b_vlb_device = {
    .name          = "Holtek HT-6560B VLB",
    .internal_name = "ide_ht6560b_vlb",
    .flags         = DEVICE_VLB,
    .local         = 1,
    .init          = ht6560_init,
    .close         = ht6560_close,
    .reset         = ht6560_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = ht6560_config,
    .short_name    = "HT-6560B",
    .ide_boards    = ide_boards_pri_sec
};
