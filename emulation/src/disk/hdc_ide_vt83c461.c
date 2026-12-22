/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the VIA VT83C461 VLB IDE controller.
 *
 *          A model built from what VIA's VESA/IDE DOS driver V1.5 and the
 *          OPTi 495 VLB BIOS (vlbide.asm) do, not from a data book. It
 *          checks that software matches that model, not the real chip's
 *          quirks.
 *
 *            F0B4h  03h opens the config registers, 04h closes them
 *            F0B8h  index, F0BCh data, while open: registers 00h-0Fh.
 *                   03h/04h drive 0 read/write timing, 08h/09h drive 1
 *                   (((active-1) << 4) | (recovery-1)), 01h read ahead,
 *                   02h block mode. Register 07h keeps only bits 0-1
 *                   (FFh written reads 03h: the driver's test).
 *          Each drive's data port is slowed by its cycle (active +
 *          recovery clocks), with the read timing for reads and the
 *          write timing for writes.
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

#ifndef ENABLE_VT83C461_LOG
#    define ENABLE_VT83C461_LOG 1
#endif
int vt83c461_do_log = ENABLE_VT83C461_LOG;

static void
vt83c461_log(const char *fmt, ...)
{
    va_list ap;

    if (vt83c461_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

typedef struct vt83c461_t {
    uint8_t open;
    uint8_t idx;
    uint8_t regs[16];
} vt83c461_t;

static void
vt83c461_timing(const vt83c461_t *dev)
{
    static const ide_pio_extra_t x_rd      = { 0, 0, 3, 3, 9 }; /* read ahead (01h bit 4) on */
    static const ide_pio_extra_t x_wr      = { 0, 0, 5, 5, 9 };
    static const uint8_t         reg[2][2] = { { 3, 4 }, { 8, 9 } };

    for (int d = 0; d < 2; d++)
        for (int w = 0; w < 2; w++) {
            const uint8_t t   = dev->regs[reg[d][w]];
            const int     act = (t >> 4) + 1;
            const int     rec = (t & 0x0f) + 1;
            int           gap16;
            int           gap32;

            if (dev->regs[1] & 0x10) {
                ide_set_drive_pio_clocks(0, d, w, act, rec, w ? &x_wr : &x_rd);
                continue;
            }
            /* Without it the chip waits in steps of 4 clocks between transfers
               (these are for a CPU at 4 x the bus; at 3 x they are a clock more). */
            if (w) {
                gap16 = (rec <= 6) ? 6 : (rec <= 10) ? 10 : rec;
                gap32 = rec + ((rec <= 7) ? 7 : (rec <= 11) ? 11 : rec);
            } else {
                gap16 = (rec <= 7) ? 7 : (rec <= 11) ? 11 : rec;
                gap32 = rec + ((rec <= 9) ? 9 : (rec <= 13) ? 13 : rec);
                if (((2 * act) + gap32) < 14)
                    gap32 = 14 - (2 * act);
            }
            ide_set_drive_pio_times(0, d, w, act + gap16, (2 * act) + gap32);
        }
}

static uint8_t
vt83c461_read(uint16_t addr, void *priv)
{
    const vt83c461_t *dev = (vt83c461_t *) priv;

    if (!dev->open)
        return 0xff;
    if (addr == 0xf0b8)
        return dev->idx;
    if (addr == 0xf0bc)
        return (dev->idx < 16) ? dev->regs[dev->idx] : 0xff;
    return 0xff;
}

static void
vt83c461_write(uint16_t addr, uint8_t val, void *priv)
{
    vt83c461_t *dev = (vt83c461_t *) priv;

    if (addr == 0xf0b4) {
        if (val == 0x03)
            dev->open = 1;
        else if (val == 0x04)
            dev->open = 0;
        return;
    }
    if (!dev->open)
        return;
    if (addr == 0xf0b8) {
        dev->idx = val;
        return;
    }
    if ((addr != 0xf0bc) || (dev->idx >= 16))
        return;

    if (dev->idx == 7)
        val &= 0x03;
    dev->regs[dev->idx] = val;
    vt83c461_timing(dev);

    switch (dev->idx) {
        case 3: case 4: case 8: case 9:
            vt83c461_log("VT83C461: drive %i %s timing %02X (active %i, recovery %i)\n",
                         dev->idx >= 8, ((dev->idx == 3) || (dev->idx == 8)) ? "read" : "write",
                         val, (val >> 4) + 1, (val & 0x0f) + 1);
            break;
        case 7:
            break;
        default:
            vt83c461_log("VT83C461: reg %02X <- %02X\n", dev->idx, val);
            break;
    }
}

static void
vt83c461_reset(void *priv)
{
    vt83c461_t *dev = (vt83c461_t *) priv;

    dev->open = 0;
    dev->idx  = 0;
    memset(dev->regs, 0x00, sizeof(dev->regs));
    dev->regs[3] = dev->regs[4] = dev->regs[8] = dev->regs[9] = 0xff;
    vt83c461_timing(dev);
}

static void
vt83c461_close(void *priv)
{
    free(priv);
}

static void *
vt83c461_init(UNUSED(const device_t *info))
{
    vt83c461_t *dev = (vt83c461_t *) calloc(1, sizeof(vt83c461_t));

    device_add(&ide_vlb_device);

    io_sethandler(0xf0b4, 1, vt83c461_read, NULL, NULL, vt83c461_write, NULL, NULL, dev);
    io_sethandler(0xf0b8, 1, vt83c461_read, NULL, NULL, vt83c461_write, NULL, NULL, dev);
    io_sethandler(0xf0bc, 1, vt83c461_read, NULL, NULL, vt83c461_write, NULL, NULL, dev);

    vt83c461_reset(dev);

    return dev;
}

const device_t ide_vt83c461_vlb_device = {
    .name          = "VIA VT83C461 VLB",
    .internal_name = "ide_vt83c461_vlb",
    .flags         = DEVICE_VLB,
    .local         = 0,
    .init          = vt83c461_init,
    .close         = vt83c461_close,
    .reset         = vt83c461_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = NULL,
    .short_name    = "VT83C461",
    .ide_boards    = ide_boards_primary
};
