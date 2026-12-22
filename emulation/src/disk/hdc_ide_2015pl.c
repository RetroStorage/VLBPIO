/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the ATronics IDE-2015PL (DTC 803) VLB IDE
 *          controller.
 *
 *          A model built from what 2015PL.SYS 3.27, DTC DOSEIDE 2.1A and
 *          the OPTi 495 VLB BIOS (vlbide.asm) do, not from a data book.
 *          It checks that software matches that model, not the real
 *          chip's quirks.
 *
 *          Index port E0h or B0h, data at index + 4. Registers 00h-07h
 *          read and write back. 00h/02h: drive timing (bit 7 IORDY, bit 5
 *          set by the drivers), 01h/03h: the second timing byte, 04h bit 5
 *          secondary channel on. The drivers read 3F6h around each index
 *          write; the model doesn't need that. Ports are decoded in full,
 *          as 86Box does (a real card may decode only 10 bits).
 *          With bit 5 of 00h set, the data port of both primary drives is
 *          slowed by a cycle of 01h + 3 clocks, as measured on a real card
 *          (the count in 00h made no difference there); with it clear, by
 *          the chip's slow default of about 29 clocks, also measured.
 *          02h/03h do the same for the secondary channel, which answers
 *          only while 04h bit 5 is set (the vendor driver's /2:ON; clear
 *          at power-on, so the secondary is off until software turns it
 *          on).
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

#ifndef ENABLE_ATR2015PL_LOG
#    define ENABLE_ATR2015PL_LOG 1
#endif
int atr2015pl_do_log = ENABLE_ATR2015PL_LOG;

static void
atr2015pl_log(const char *fmt, ...)
{
    va_list ap;

    if (atr2015pl_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

typedef struct atr2015pl_t {
    uint16_t port;
    uint8_t  idx;
    uint8_t  regs[8];
} atr2015pl_t;

static void
atr2015pl_timing(const atr2015pl_t *dev)
{
    for (int ch = 0; ch < 2; ch++) {
        const uint8_t r0 = dev->regs[2 * ch], r1 = dev->regs[2 * ch + 1];
        const int     clk = (r0 & 0x20) ? (r1 + 3) : 29;

        /* 16-bit transfers run at ISA speed whatever the setting. */
        for (int d = 0; d < 2; d++) {
            ide_set_drive_pio_times(ch, d, 0, 37.0, 2.0 * clk);
            ide_set_drive_pio_times(ch, d, 1, 30.0, 2.0 * clk);
        }
    }
    ide_set_board_absent(1, !(dev->regs[4] & 0x20));
}

static uint8_t
atr2015pl_read(uint16_t addr, void *priv)
{
    const atr2015pl_t *dev = (atr2015pl_t *) priv;

    if (addr == dev->port)
        return dev->idx;
    return dev->regs[dev->idx & 7];
}

static void
atr2015pl_write(uint16_t addr, uint8_t val, void *priv)
{
    atr2015pl_t *dev = (atr2015pl_t *) priv;

    if (addr == dev->port) {
        dev->idx = val;
        return;
    }

    dev->regs[dev->idx & 7] = val;
    atr2015pl_timing(dev);
    if ((dev->idx & 7) != 1 || ((val != 0x55) && (val != 0xaa)))
        atr2015pl_log("2015PL: reg %02X <- %02X\n", dev->idx & 7, val);
}

static void
atr2015pl_reset(void *priv)
{
    atr2015pl_t *dev = (atr2015pl_t *) priv;

    dev->idx = 0;
    memset(dev->regs, 0x00, sizeof(dev->regs));
    atr2015pl_timing(dev);
}

static void
atr2015pl_close(void *priv)
{
    free(priv);
}

static void *
atr2015pl_init(UNUSED(const device_t *info))
{
    atr2015pl_t *dev = (atr2015pl_t *) calloc(1, sizeof(atr2015pl_t));

    dev->port = device_get_config_hex16("port");

    device_add(&ide_vlb_2ch_device);

    io_sethandler(dev->port, 1, atr2015pl_read, NULL, NULL, atr2015pl_write, NULL, NULL, dev);
    io_sethandler(dev->port + 4, 1, atr2015pl_read, NULL, NULL, atr2015pl_write, NULL, NULL, dev);

    atr2015pl_reset(dev);

    return dev;
}

// clang-format off
static const device_config_t atr2015pl_config[] = {
    {
        .name           = "port",
        .description    = "Index port",
        .type           = CONFIG_HEX16,
        .default_string = NULL,
        .default_int    = 0xb0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "B0h", .value = 0xb0 },
            { .description = "E0h", .value = 0xe0 },
            { .description = ""                   }
        },
        .bios           = { { 0 } }
    },
    { .name = "", .description = "", .type = CONFIG_END }
};
// clang-format on

const device_t ide_2015pl_vlb_device = {
    .name          = "ATronics IDE-2015PL VLB",
    .internal_name = "ide_2015pl_vlb",
    .flags         = DEVICE_VLB,
    .local         = 0,
    .init          = atr2015pl_init,
    .close         = atr2015pl_close,
    .reset         = atr2015pl_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = atr2015pl_config,
    .short_name    = "2015PL",
    .ide_boards    = ide_boards_pri_sec
};
