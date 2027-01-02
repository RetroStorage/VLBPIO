/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the Opus VIC-X (Op VIC1 / VIC3) VLB IDE
 *          controller.
 *
 *          A model built from what the Opus drivers (VICMAIN 3.00,
 *          VIC3_BLK 3.01), ECS's driver for the ProChip PR4030 (PR4030.EXE
 *          1.6, the same registers) and the OPTi 495 VLB BIOS (vlbide.asm)
 *          do, not from a data book. It checks that software matches that model,
 *          not the real chip's quirks.
 *
 *          Index port 26h, 2Ah, 2Eh or 34h, data at index + 1; card
 *          number n (0-7). Locked, the data port reads FFh. Writing
 *          50h + n then 58h + n to the index port unlocks it. Open:
 *            0Fh  ID, 09h, read-only
 *            01h  read/write (the drivers' test)
 *            02h  bits 7-5 = the card number, read-only
 *            04h/05h  timing of 16-bit reads/writes, both drives
 *                     ((active << 4) | recovery)
 *            08h/09h  timing of the 8-bit registers
 *          04h slows the data port's reads and 05h its writes by their cycle
 *          (active + recovery clocks, a nibble of 0 read as 16); the rest is
 *          stored only. (These ports can alias the 8259 on a
 *          real board; 86Box's ISA machines don't alias them.)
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

#ifndef ENABLE_VICX_LOG
#    define ENABLE_VICX_LOG 1
#endif
int vicx_do_log = ENABLE_VICX_LOG;

static void
vicx_log(const char *fmt, ...)
{
    va_list ap;

    if (vicx_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

typedef struct vicx_t {
    uint16_t port;
    uint8_t  card;
    uint8_t  open;
    uint8_t  last; /* the last index write, for the unlock */
    uint8_t  idx;
    uint8_t  regs[16];
} vicx_t;

static double
vicx_cycle_ns(const uint8_t t)
{
    const int act = (t >> 4) ? (t >> 4) : 16;
    const int rec = (t & 0x0f) ? (t & 0x0f) : 16;

    return ide_bus_clocks_ns(act + rec);
}

static void
vicx_timing(const vicx_t *dev)
{
    const double rd = vicx_cycle_ns(dev->regs[4]);
    const double wr = vicx_cycle_ns(dev->regs[5]);

    for (int d = 0; d < 2; d++)
        ide_set_drive_pio_cycle_ns(0, d, rd, wr);
}

static uint8_t
vicx_read(uint16_t addr, void *priv)
{
    const vicx_t *dev = (vicx_t *) priv;

    if (!dev->open)
        return 0xff;
    if (addr == dev->port)
        return dev->idx;
    if (dev->idx >= 16)
        return 0xff;
    switch (dev->idx) {
        case 0x02:
            return (dev->card << 5) | (dev->regs[2] & 0x1f);
        case 0x0f:
            return 0x09;
        default:
            return dev->regs[dev->idx];
    }
}

static void
vicx_write(uint16_t addr, uint8_t val, void *priv)
{
    vicx_t *dev = (vicx_t *) priv;

    if (addr == dev->port) {
        if (!dev->open) {
            if ((dev->last == (0x50 | dev->card)) && (val == (0x58 | dev->card))) {
                dev->open = 1;
                vicx_log("VIC-X: card %i unlocked\n", dev->card);
            }
            dev->last = val;
            return;
        }
        dev->idx = val;
        return;
    }

    if (!dev->open || (dev->idx >= 16) || (dev->idx == 0x0f))
        return;

    if (dev->idx == 0x02)
        val &= 0x1f;
    dev->regs[dev->idx] = val;
    vicx_timing(dev);
    switch (dev->idx) {
        case 0x04: case 0x05: case 0x08: case 0x09:
            vicx_log("VIC-X: reg %02X <- %02X (active %i, recovery %i)\n",
                     dev->idx, val, val >> 4, val & 0x0f);
            break;
        case 0x01:
            break;
        default:
            vicx_log("VIC-X: reg %02X <- %02X\n", dev->idx, val);
            break;
    }
}

static void
vicx_reset(void *priv)
{
    vicx_t *dev = (vicx_t *) priv;

    dev->open = 0;
    dev->last = 0;
    dev->idx  = 0;
    memset(dev->regs, 0x00, sizeof(dev->regs));
    dev->regs[4] = dev->regs[5] = dev->regs[8] = dev->regs[9] = 0xff;
    vicx_timing(dev);
}

static void
vicx_close(void *priv)
{
    free(priv);
}

static void *
vicx_init(UNUSED(const device_t *info))
{
    vicx_t *dev = (vicx_t *) calloc(1, sizeof(vicx_t));

    dev->port = device_get_config_hex16("port");
    dev->card = device_get_config_int("card") & 7;

    device_add(&ide_vlb_device);

    io_sethandler(dev->port, 2, vicx_read, NULL, NULL, vicx_write, NULL, NULL, dev);

    vicx_reset(dev);

    return dev;
}

// clang-format off
static const device_config_t vicx_config[] = {
    {
        .name           = "port",
        .description    = "Index port",
        .type           = CONFIG_HEX16,
        .default_string = NULL,
        .default_int    = 0x26,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "26h", .value = 0x26 },
            { .description = "2Ah", .value = 0x2a },
            { .description = "2Eh", .value = 0x2e },
            { .description = "34h", .value = 0x34 },
            { .description = ""                   }
        },
        .bios           = { { 0 } }
    },
    {
        .name           = "card",
        .description    = "Card number",
        .type           = CONFIG_SELECTION,
        .default_string = NULL,
        .default_int    = 0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "0", .value = 0 },
            { .description = "1", .value = 1 },
            { .description = "2", .value = 2 },
            { .description = "3", .value = 3 },
            { .description = "4", .value = 4 },
            { .description = "5", .value = 5 },
            { .description = "6", .value = 6 },
            { .description = "7", .value = 7 },
            { .description = ""              }
        },
        .bios           = { { 0 } }
    },
    { .name = "", .description = "", .type = CONFIG_END }
};
// clang-format on

const device_t ide_vicx_vlb_device = {
    .name          = "Opus VIC-X VLB",
    .internal_name = "ide_vicx_vlb",
    .flags         = DEVICE_VLB,
    .local         = 0,
    .init          = vicx_init,
    .close         = vicx_close,
    .reset         = vicx_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = vicx_config,
    .short_name    = "VIC-X",
    .ide_boards    = ide_boards_primary
};
