/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the Lion3+ VLB IDE controller.
 *
 *          A model built from what LION3.SYS and the OPTi 495 VLB BIOS
 *          (vlbide.asm) do, not from a data book. It checks that software
 *          matches that model, not the real chip's quirks.
 *
 *          The config window opens on this sequence of reads, with nothing
 *          else touching 1F2h-1F7h or 3F6h in between:
 *
 *            in 1F3h; in 1F2h; in 3F6h; in 3F6h; in 1F2h; in 1F2h
 *
 *          (the last read still comes from the drive). Then the chip, not
 *          the drive, answers 1F0h-1F7h:
 *            1F0h  index (written)
 *            1F1h  data: registers 0-7. 0/1 drive 0/1 timing
 *                  ((16-active) << 4 | (16-recovery) as vlbide writes it;
 *                  what each nibble counts isn't known), 2/3 the second
 *                  port's drive 0/1 timing, the same way (a reading of
 *                  LION3.SYS, which loads them by bus class; also the
 *                  drivers' read/write test), 4 mode bits, 5 bits 7-5 =
 *                  011b (the ID), 6 bit 7 the second port (170h) on
 *                  (IDEPORT2.SYS sets it; off at power-on), 7
 *            1F5h  a read closes the window
 *          Everything else reads FFh. This is stricter than the real chip
 *          may be: the Promise unlock, which has the same reads in it,
 *          doesn't open this model. Each drive's data port is slowed by its
 *          cycle: (16 - high nibble) active + (16 - low nibble) recovery
 *          clocks, for reads and writes.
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

#ifndef ENABLE_LION3_LOG
#    define ENABLE_LION3_LOG 1
#endif
int lion3_do_log = ENABLE_LION3_LOG;

static void
lion3_log(const char *fmt, ...)
{
    va_list ap;

    if (lion3_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

typedef struct lion3_t {
    uint8_t step; /* reads of the entry sequence matched so far */
    uint8_t open;
    uint8_t idx;
    uint8_t regs[8];
    uint8_t writes; /* register writes in this window, for the log */
} lion3_t;

/* The entry sequence: port of each read. */
static const uint16_t lion3_seq[6] = { 0x01f3, 0x01f2, 0x03f6, 0x03f6, 0x01f2, 0x01f2 };

static uint8_t lion3_snoop_read(uint16_t addr, void *priv);
static void    lion3_snoop_write(uint16_t addr, uint8_t val, void *priv);
static uint8_t lion3_win_read(uint16_t addr, void *priv);
static void    lion3_win_write(uint16_t addr, uint8_t val, void *priv);

/* Snooping handlers answer FFh (86Box ANDs the answers on a port) and go
   after the IDE handlers: a handler may only remove the ones before it. */
static void
lion3_snoop(lion3_t *dev, int set)
{
    io_handler(set, 0x01f2, 6, lion3_snoop_read, NULL, NULL, lion3_snoop_write, NULL, NULL, dev);
    io_handler(set, 0x03f6, 1, lion3_snoop_read, NULL, NULL, lion3_snoop_write, NULL, NULL, dev);
}

static void
lion3_set_open(lion3_t *dev, int on)
{
    if (on) {
        lion3_snoop(dev, 0);
        ide_pri_disable();
        io_sethandler(0x01f0, 8, lion3_win_read, NULL, NULL, lion3_win_write, NULL, NULL, dev);
        dev->open   = 1;
        dev->writes = 0;
    } else {
        io_removehandler(0x01f0, 8, lion3_win_read, NULL, NULL, lion3_win_write, NULL, NULL, dev);
        ide_pri_enable();
        lion3_snoop(dev, 1);
        dev->open = 0;
        lion3_log("Lion3+: window %s: regs %02X %02X %02X %02X %02X %02X %02X %02X\n",
                  dev->writes ? "closed" : "closed, nothing written",
                  dev->regs[0], dev->regs[1], dev->regs[2], dev->regs[3],
                  dev->regs[4], dev->regs[5], dev->regs[6], dev->regs[7]);
    }
    dev->step = 0;
}

static void
lion3_timing(const lion3_t *dev)
{
    /* The chip adds a clock to each cycle, and 9 more to a 32-bit read. */
    static const ide_pio_extra_t rd = { 8, 11, 0, 0, 0 };
    static const ide_pio_extra_t wr = { 1, 2, 0, 0, 0 };

    for (int ch = 0; ch < 2; ch++)
    for (int d = 0; d < 2; d++) {
        const uint8_t t  = dev->regs[2 * ch + d];
        const int     act = 16 - (t >> 4);
        const int     rec = 16 - (t & 0x0f);

        ide_set_drive_pio_clocks(ch, d, 0, act, rec, &rd);
        ide_set_drive_pio_clocks(ch, d, 1, act, rec, &wr);
    }
    ide_set_board_absent(1, !(dev->regs[6] & 0x80));
}

static uint8_t
lion3_snoop_read(uint16_t addr, void *priv)
{
    lion3_t *dev = (lion3_t *) priv;

    if (addr == lion3_seq[dev->step]) {
        if (++dev->step == 6)
            lion3_set_open(dev, 1);
    } else
        dev->step = (addr == lion3_seq[0]) ? 1 : 0;

    return 0xff;
}

static void
lion3_snoop_write(UNUSED(uint16_t addr), UNUSED(uint8_t val), void *priv)
{
    lion3_t *dev = (lion3_t *) priv;

    dev->step = 0;
}

static uint8_t
lion3_win_read(uint16_t addr, void *priv)
{
    lion3_t *dev = (lion3_t *) priv;

    switch (addr) {
        case 0x01f0:
            return dev->idx;
        case 0x01f1:
            return dev->regs[dev->idx & 7];
        case 0x01f5:
            lion3_set_open(dev, 0);
            return 0xff;
        default:
            return 0xff;
    }
}

static void
lion3_win_write(uint16_t addr, uint8_t val, void *priv)
{
    lion3_t *dev = (lion3_t *) priv;

    if (addr == 0x01f0)
        dev->idx = val;
    else if (addr == 0x01f1) {
        dev->regs[dev->idx & 7] = val;
        dev->writes++;
        lion3_timing(dev);
        if ((dev->idx & 7) <= 1)
            lion3_log("Lion3+: drive %i timing %02X (16-active %i, 16-recovery %i)\n",
                      dev->idx & 1, val, val >> 4, val & 0x0f);
        else if ((dev->idx & 7) == 6)
            lion3_log("Lion3+: register 6 = %02X (second port %s)\n", val, (val & 0x80) ? "on" : "off");
    }
}

static void
lion3_reset(void *priv)
{
    lion3_t *dev = (lion3_t *) priv;

    if (dev->open)
        lion3_set_open(dev, 0);

    lion3_snoop(dev, 0);
    lion3_snoop(dev, 1);

    dev->step = 0;
    dev->idx  = 0;
    memset(dev->regs, 0x00, sizeof(dev->regs));
    dev->regs[5] = 0x70;
    lion3_timing(dev);
}

static void
lion3_close(void *priv)
{
    free(priv);
}

static void *
lion3_init(UNUSED(const device_t *info))
{
    lion3_t *dev = (lion3_t *) calloc(1, sizeof(lion3_t));

    device_add(&ide_vlb_2ch_device);
    lion3_timing(dev);

    lion3_snoop(dev, 1);
    dev->regs[5] = 0x70;

    return dev;
}

const device_t ide_lion3_vlb_device = {
    .name          = "Lion3+ VLB",
    .internal_name = "ide_lion3_vlb",
    .flags         = DEVICE_VLB,
    .local         = 0,
    .init          = lion3_init,
    .close         = lion3_close,
    .reset         = lion3_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = NULL,
    .short_name    = "Lion3+",
    .ide_boards    = ide_boards_pri_sec
};
