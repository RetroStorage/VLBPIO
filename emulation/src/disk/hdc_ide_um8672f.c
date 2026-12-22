/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the UMC UM8672F VLB IDE controller.
 *
 *          A model built from what the UMC driver (UM8672 2.1), Linux
 *          umc8672.c and the OPTi 495 VLB BIOS (vlbide.asm) do, not from a
 *          data book. It checks that software matches that model, not the
 *          real chip's quirks.
 *
 *          Index 108h, data 109h. 5Ah to 108h unlocks the registers and
 *          A5h to 108h locks them again; while unlocked, other writes to
 *          108h set the index. Locked, 109h reads FFh and takes nothing.
 *          Register D5h is the chip ID, A0h (read-only). D0h/D1h slow the
 *          data port of drives 0/1 by their cycle: high nibble + 3 active
 *          and low nibble + 4 recovery clocks (UM8672.SYS's jumper table
 *          against the card's ACT / CYC jumper list). At reset they hold
 *          CBh, the slowest jumper position's byte. D2h/D3h do the same
 *          for the secondary channel's drives 0/1 (Linux umc8672 numbers
 *          the drives 0-3). D4h bit 3 turns the primary channel on and
 *          bit 2 the secondary (UM8672.SYS's setup screens); a channel
 *          turned off doesn't answer. At reset both are on. The rest (D8h-
 *          DBh; D6h, D7h, DCh) are stored only.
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

#ifndef ENABLE_UM8672F_LOG
#    define ENABLE_UM8672F_LOG 1
#endif
int um8672f_do_log = ENABLE_UM8672F_LOG;

static void
um8672f_log(const char *fmt, ...)
{
    va_list ap;

    if (um8672f_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

typedef struct um8672f_t {
    uint8_t unlocked;
    uint8_t index;
    uint8_t regs[256];
} um8672f_t;

static void
um8672f_timing(const um8672f_t *dev)
{
    static const ide_pio_extra_t rd = { 0, 2, 9, 11, 0 };
    static const ide_pio_extra_t wr = { 0, 0, 8, 9, 0 };
    /* The drivers' slow settings don't follow the formula: as measured,
       16-bit read, 16-bit write, 32-bit read, 32-bit write. */
    static const uint8_t slow[4][5] = {
        { 0xff, 41, 40, 80, 78 }, { 0xcb, 34, 33, 66, 64 }, { 0xc0, 25, 24, 46, 44 }, { 0x58, 18, 17, 40, 38 }
    };

    for (int d = 0; d < 4; d++) {
        const uint8_t t  = dev->regs[0xd0 + d];

        ide_set_drive_pio_clocks(d >> 1, d & 1, 0, (t >> 4) + 3, (t & 0x0f) + 4, &rd);
        ide_set_drive_pio_clocks(d >> 1, d & 1, 1, (t >> 4) + 3, (t & 0x0f) + 4, &wr);
        for (int i = 0; i < 4; i++)
            if (slow[i][0] == t) {
                ide_set_drive_pio_times(d >> 1, d & 1, 0, slow[i][1], slow[i][3]);
                ide_set_drive_pio_times(d >> 1, d & 1, 1, slow[i][2], slow[i][4]);
            }
    }
    ide_set_board_absent(0, !(dev->regs[0xd4] & 0x08));
    ide_set_board_absent(1, !(dev->regs[0xd4] & 0x04));
}

static void
um8672f_write(uint16_t addr, uint8_t val, void *priv)
{
    um8672f_t *dev = (um8672f_t *) priv;

    if (addr == 0x0108) {
        if (!dev->unlocked) {
            if (val == 0x5a)
                dev->unlocked = 1;
        } else if (val == 0xa5) {
            dev->unlocked = 0;
            um8672f_log("UM8672F: locked; timing D0h=%02X D1h=%02X D8h=%02X D9h=%02X,"
                        " D6h=%02X DCh=%02X\n",
                        dev->regs[0xd0], dev->regs[0xd1], dev->regs[0xd8], dev->regs[0xd9],
                        dev->regs[0xd6], dev->regs[0xdc]);
        } else
            dev->index = val;
        return;
    }

    if (dev->unlocked && (dev->index != 0xd5)) {
        dev->regs[dev->index] = val;
        um8672f_timing(dev);
    }
}

static uint8_t
um8672f_read(uint16_t addr, void *priv)
{
    const um8672f_t *dev = (um8672f_t *) priv;

    if (!dev->unlocked)
        return 0xff;

    if (addr == 0x0108)
        return dev->index;

    return dev->regs[dev->index];
}

static void
um8672f_reset(void *priv)
{
    um8672f_t *dev = (um8672f_t *) priv;

    memset(dev->regs, 0x00, sizeof(dev->regs));
    dev->regs[0xd0] = dev->regs[0xd1] = dev->regs[0xd2] = dev->regs[0xd3] = 0xcb;
    dev->regs[0xd4] = 0x0c; /* both channels on */
    dev->regs[0xd5] = 0xa0;
    um8672f_timing(dev);
    dev->unlocked   = 0;
    dev->index      = 0;
}

static void
um8672f_close(void *priv)
{
    um8672f_t *dev = (um8672f_t *) priv;

    free(dev);
}

static void *
um8672f_init(UNUSED(const device_t *info))
{
    um8672f_t *dev = (um8672f_t *) calloc(1, sizeof(um8672f_t));

    um8672f_reset(dev);

    device_add(&ide_vlb_2ch_device);
    um8672f_timing(dev);

    io_sethandler(0x0108, 2, um8672f_read, NULL, NULL, um8672f_write, NULL, NULL, dev);

    return dev;
}

const device_t ide_um8672f_vlb_device = {
    .name          = "UMC UM8672F VLB",
    .internal_name = "ide_um8672f_vlb",
    .flags         = DEVICE_VLB,
    .local         = 0,
    .init          = um8672f_init,
    .close         = um8672f_close,
    .reset         = um8672f_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = NULL,
    .short_name    = "UM8672F",
    .ide_boards    = ide_boards_pri_sec
};
