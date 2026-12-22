/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the Appian ADI/2 (Adaptec AIC-25VL01,
 *          Cirrus CL-PD7220) VLB IDE controller.
 *
 *          A model built from what FLEXIDRV.SYS 2.14, Petr Soucek's
 *          register list and the OPTi 495 VLB BIOS (vlbide.asm) do, not
 *          from a data book. It checks that software matches that model,
 *          not the real chip's quirks.
 *
 *          Three ports from a base (0AD4h, 34h or B4h):
 *            base     ID port: writing the chip's ID (30h-33h, set by
 *                     jumpers) selects the chip, which then reads back
 *                     its ID; any other value deselects it (reads FFh).
 *                     So the ID echoes while the next value doesn't,
 *                     unlike a plain latch.
 *            base+4   index, base+8 data, while selected: registers
 *                     0-15. 3/4 drive 0 read/write timing, 8/9 drive 1
 *                     ((active << 4) | recovery), 7/12 address setup,
 *                     6/11 bit 7 read ahead, 1 config, 13 revision.
 *          Each drive's data port is slowed by its address setup plus
 *          active plus recovery clocks (a nibble of 0 is 16), with the
 *          read timing for reads and the write timing for writes.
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

#ifndef ENABLE_ADI2_LOG
#    define ENABLE_ADI2_LOG 1
#endif
int adi2_do_log = ENABLE_ADI2_LOG;

static void
adi2_log(const char *fmt, ...)
{
    va_list ap;

    if (adi2_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

typedef struct adi2_t {
    uint16_t base;
    uint8_t  id;
    uint8_t  sel;
    uint8_t  idx;
    uint8_t  regs[16];
} adi2_t;

static void
adi2_timing(const adi2_t *dev)
{
    static const ide_pio_extra_t rd = { 2, 2, 6, 8, 0 }; /* the same with read ahead */
    static const ide_pio_extra_t wr = { 2, 2, 0, 0, 0 };

    for (int d = 0; d < 2; d++)
        for (int w = 0; w < 2; w++) {
            const uint8_t t   = dev->regs[(d ? 8 : 3) + w];
            int           act = (t >> 4) ? (t >> 4) : 16;
            const int     rec = (t & 0x0f) ? (t & 0x0f) : 16;

            if (act == 1)
                act = 2; /* measured the same */
            ide_set_drive_pio_clocks(0, d, w, (dev->regs[d ? 12 : 7] & 3) + act, rec, w ? &wr : &rd);
        }
}

static uint8_t
adi2_read(uint16_t addr, void *priv)
{
    const adi2_t *dev = (adi2_t *) priv;

    switch (addr - dev->base) {
        case 0:
            return dev->sel ? dev->id : 0xff;
        case 4:
            return dev->sel ? dev->idx : 0xff;
        case 8:
            return dev->sel ? dev->regs[dev->idx & 0x0f] : 0xff;
        default:
            return 0xff;
    }
}

static void
adi2_write(uint16_t addr, uint8_t val, void *priv)
{
    adi2_t *dev = (adi2_t *) priv;
    uint8_t r;

    switch (addr - dev->base) {
        case 0:
            dev->sel = (val == dev->id);
            break;
        case 4:
            if (dev->sel)
                dev->idx = val;
            break;
        case 8:
            if (!dev->sel)
                break;
            r = dev->idx & 0x0f;
            if (r == 13)
                break; /* revision, read-only */
            dev->regs[r] = val;
            adi2_timing(dev);
            switch (r) {
                case 3: case 4: case 8: case 9:
                    adi2_log("ADI/2: drive %i %s timing %02X (active %i, recovery %i)\n",
                             (r >= 8), ((r == 3) || (r == 8)) ? "read" : "write",
                             val, val >> 4, val & 0x0f);
                    break;
                default:
                    adi2_log("ADI/2: reg %i <- %02X\n", r, val);
                    break;
            }
            break;
        default:
            break;
    }
}

static void
adi2_reset(void *priv)
{
    adi2_t *dev = (adi2_t *) priv;

    dev->sel = 0;
    dev->idx = 0;
    memset(dev->regs, 0x00, sizeof(dev->regs));
    dev->regs[3] = dev->regs[4] = dev->regs[8] = dev->regs[9] = 0xff;
    dev->regs[13] = 0x01;
    adi2_timing(dev);
}

static void
adi2_close(void *priv)
{
    free(priv);
}

static void *
adi2_init(UNUSED(const device_t *info))
{
    adi2_t *dev = (adi2_t *) calloc(1, sizeof(adi2_t));

    dev->base = device_get_config_hex16("base");
    dev->id   = device_get_config_hex16("chip_id");

    device_add(&ide_vlb_device);

    io_sethandler(dev->base, 1, adi2_read, NULL, NULL, adi2_write, NULL, NULL, dev);
    io_sethandler(dev->base + 4, 1, adi2_read, NULL, NULL, adi2_write, NULL, NULL, dev);
    io_sethandler(dev->base + 8, 1, adi2_read, NULL, NULL, adi2_write, NULL, NULL, dev);

    adi2_reset(dev);

    return dev;
}

// clang-format off
static const device_config_t adi2_config[] = {
    {
        .name           = "base",
        .description    = "ID port",
        .type           = CONFIG_HEX16,
        .default_string = NULL,
        .default_int    = 0xad4,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "0AD4h", .value = 0xad4 },
            { .description = "34h",   .value = 0x034 },
            { .description = "B4h",   .value = 0x0b4 },
            { .description = ""                      }
        },
        .bios           = { { 0 } }
    },
    {
        .name           = "chip_id",
        .description    = "Chip ID (jumpers)",
        .type           = CONFIG_HEX16,
        .default_string = NULL,
        .default_int    = 0x30,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "30h", .value = 0x30 },
            { .description = "31h", .value = 0x31 },
            { .description = "32h", .value = 0x32 },
            { .description = "33h", .value = 0x33 },
            { .description = ""                   }
        },
        .bios           = { { 0 } }
    },
    { .name = "", .description = "", .type = CONFIG_END }
};
// clang-format on

const device_t ide_adi2_vlb_device = {
    .name          = "Appian ADI/2 VLB",
    .internal_name = "ide_adi2_vlb",
    .flags         = DEVICE_VLB,
    .local         = 0,
    .init          = adi2_init,
    .close         = adi2_close,
    .reset         = adi2_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = adi2_config,
    .short_name    = "ADI/2",
    .ide_boards    = ide_boards_primary
};
