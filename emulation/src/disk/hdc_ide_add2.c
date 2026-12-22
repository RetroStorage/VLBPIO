/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the Dataworld ADD2 (DW729) VLB IDE
 *          controller.
 *
 *          A model built from what ADD_IDE.SYS 1.03 and the OPTi 495 VLB
 *          BIOS (vlbide.asm) do, not from a data book. It checks that
 *          software matches that model, not the real chip's quirks.
 *
 *          Two ports from a base (100h, 140h, 180h or 1C0h):
 *          - ID registers: 85h to base, index to base+1, 85h to base
 *            again, then base+1 reads the register: 0Ah = 41h ('A'),
 *            17h = B5h (a genuine part).
 *          - Timing registers 80h-84h and 87h: index to base, value to
 *            base+1, without 85h. They can't be read back (base+1 reads
 *            FFh). 80h-83h: ((recovery-1) << 4) | (active-1); 87h bit 0
 *            read ahead, bit 4 32-bit. The driver ends each burst with
 *            06h to base.
 *          80h's timing slows the data port of both drives by its cycle
 *          (active + recovery clocks), for reads and writes. 80h-83h get
 *          the same byte from VLBPIO and the BIOS; which of them is read,
 *          write or other-I/O timing isn't known.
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

#ifndef ENABLE_ADD2_LOG
#    define ENABLE_ADD2_LOG 1
#endif
int add2_do_log = ENABLE_ADD2_LOG;

static void
add2_log(const char *fmt, ...)
{
    va_list ap;

    if (add2_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

typedef struct add2_t {
    uint16_t base;
    uint8_t  armed;  /* 85h written: the next base+1 access is an ID access */
    uint8_t  id_idx;
    uint8_t  idx;
    uint8_t  regs[8]; /* 80h-87h */
} add2_t;

static uint8_t
add2_id_reg(uint8_t idx)
{
    switch (idx) {
        case 0x0a:
            return 0x41;
        case 0x17:
            return 0xb5;
        default:
            return 0x00;
    }
}

static void
add2_timing(const add2_t *dev)
{
    /* The recovery counts only on reads with read ahead on (87h bit 0). */
    const uint8_t t   = dev->regs[0];
    const int     act = (t & 0x0f) ? ((t & 0x0f) + 1) : 0; /* 1 clock measures as none */
    const int     rec = (t >> 4) ? ((t >> 4) + 1) : 0;
    const int     ra  = dev->regs[7] & 0x01;

    for (int d = 0; d < 2; d++) {
        const double rd = ra ? (act + rec + 5) : (act + 8);

        ide_set_drive_pio_times(0, d, 0, rd, 2.0 * rd);
        ide_set_drive_pio_times(0, d, 1, act + 9, 2.0 * (act + 9));
    }
}

static uint8_t
add2_read(uint16_t addr, void *priv)
{
    add2_t *dev = (add2_t *) priv;

    if ((addr == dev->base + 1) && dev->armed) {
        dev->armed = 0;
        return add2_id_reg(dev->id_idx);
    }
    return 0xff;
}

static void
add2_write(uint16_t addr, uint8_t val, void *priv)
{
    add2_t *dev = (add2_t *) priv;

    if (addr == dev->base) {
        if (val == 0x85)
            dev->armed = 1;
        else {
            dev->armed = 0;
            dev->idx   = val;
        }
        return;
    }

    if (dev->armed) {
        dev->armed  = 0;
        dev->id_idx = val;
        return;
    }

    if ((dev->idx >= 0x80) && (dev->idx <= 0x87)) {
        dev->regs[dev->idx & 7] = val;
        add2_timing(dev);
        if (dev->idx <= 0x83)
            add2_log("ADD2: reg %02X <- %02X (active %i, recovery %i)\n",
                     dev->idx, val, (val & 0x0f) + 1, (val >> 4) + 1);
        else
            add2_log("ADD2: reg %02X <- %02X\n", dev->idx, val);
    }
}

static void
add2_reset(void *priv)
{
    add2_t *dev = (add2_t *) priv;

    dev->armed = 0;
    dev->idx   = 0;
    memset(dev->regs, 0xff, sizeof(dev->regs));
    dev->regs[7] = 0x00;
    add2_timing(dev);
}

static void
add2_close(void *priv)
{
    free(priv);
}

static void *
add2_init(UNUSED(const device_t *info))
{
    add2_t *dev = (add2_t *) calloc(1, sizeof(add2_t));

    dev->base = device_get_config_hex16("base");

    device_add(&ide_vlb_device);

    io_sethandler(dev->base, 2, add2_read, NULL, NULL, add2_write, NULL, NULL, dev);

    add2_reset(dev);

    return dev;
}

// clang-format off
static const device_config_t add2_config[] = {
    {
        .name           = "base",
        .description    = "Base",
        .type           = CONFIG_HEX16,
        .default_string = NULL,
        .default_int    = 0x100,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "100h", .value = 0x100 },
            { .description = "140h", .value = 0x140 },
            { .description = "180h", .value = 0x180 },
            { .description = "1C0h", .value = 0x1c0 },
            { .description = ""                     }
        },
        .bios           = { { 0 } }
    },
    { .name = "", .description = "", .type = CONFIG_END }
};
// clang-format on

const device_t ide_add2_vlb_device = {
    .name          = "Dataworld ADD2 VLB",
    .internal_name = "ide_add2_vlb",
    .flags         = DEVICE_VLB,
    .local         = 0,
    .init          = add2_init,
    .close         = add2_close,
    .reset         = add2_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = add2_config,
    .short_name    = "ADD2",
    .ide_boards    = ide_boards_primary
};
