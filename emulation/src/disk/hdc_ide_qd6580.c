/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the QDI Vision QD6580 VLB IDE controller.
 *
 *          A model built from what Linux qd65xx.c and the OPTi 495 VLB
 *          BIOS (vlbide.asm) do, not from a data book. It checks that
 *          software matches that model, not the real chip's quirks. The
 *          QD6500 has its own, measured, model (hdc_ide_qd6500.c).
 *
 *          Registers at 30h or B0h (JP3):
 *            base+0  timing, drive 0   ((15 - recovery) << 4 | (17 - active))
 *            base+1  config, read-only: A0h (QD6580), bit 1 = base B0h,
 *                    bit 0 = primary
 *            base+2  timing: the secondary channel's drives, or the
 *                    primary's drive 1 when the secondary is off
 *            base+3  control: bit 7 read ahead and posted writes; bits 0
 *                    and 1 read the jumpers (bit 0 set = JP5, secondary
 *                    channel off; bit 1 set = hard drives only) whatever
 *                    is written, as Linux's qd65xx and the XTIDE Universal
 *                    BIOS expect: both read it, then write 5Fh or DFh
 *          With the secondary on (the default) the card has two channels,
 *          base+0 timing both primary drives and base+2 both secondary
 *          drives (Linux qd65xx); with JP5 set the secondary doesn't answer
 *          and base+0 / base+2 time the primary's drives 0 / 1.
 *          The timing slows the data port by the programmed cycle
 *          (active + recovery clocks), for reads and writes alike.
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

#ifndef ENABLE_QD6580_LOG
#    define ENABLE_QD6580_LOG 1
#endif
int qd6580_do_log = ENABLE_QD6580_LOG;

static void
qd6580_log(const char *fmt, ...)
{
    va_list ap;

    if (qd6580_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

typedef struct qd6580_t {
    uint16_t base;
    uint8_t  config;
    uint8_t  regs[4];
    uint8_t  jumpers; /* control bits 0 (JP5: secondary off) and 1 (hard drives only) */
} qd6580_t;

static uint8_t
qd6580_read(uint16_t addr, void *priv)
{
    const qd6580_t *dev = (qd6580_t *) priv;

    if ((addr - dev->base) == 1)
        return dev->config;
    if ((addr - dev->base) == 3)
        return (dev->regs[3] & 0xfc) | dev->jumpers;

    return dev->regs[(addr - dev->base) & 3];
}

static void
qd6580_set(const qd6580_t *dev, int ch, int drive, uint8_t val)
{
    static const ide_pio_extra_t rd[2] = { { 0, 0, 7, 9, 0 }, { 0, 0, 3, 3, 12 } }; /* prefetch off, on */
    static const ide_pio_extra_t wr    = { 0, 0, 3, 3, 0 };
    const int                    act   = 17 - (val & 0x0f);
    const int                    rec   = 15 - (val >> 4);

    ide_set_drive_pio_clocks(ch, drive, 0, act, rec, &rd[dev->regs[3] >> 7]);
    ide_set_drive_pio_clocks(ch, drive, 1, act, rec, &wr);
}

static void
qd6580_timing(const qd6580_t *dev)
{
    const int one = dev->jumpers & 0x01; /* JP5: one channel, a register per drive */

    qd6580_set(dev, 0, 0, dev->regs[0]);
    qd6580_set(dev, 0, 1, dev->regs[one ? 2 : 0]);
    if (!one) {                          /* two channels, a register per channel */
        qd6580_set(dev, 1, 0, dev->regs[2]);
        qd6580_set(dev, 1, 1, dev->regs[2]);
    }
    ide_set_board_absent(1, one);
}

static void
qd6580_write(uint16_t addr, uint8_t val, void *priv)
{
    qd6580_t *dev = (qd6580_t *) priv;
    int       reg = (addr - dev->base) & 3;

    if (reg == 1)
        return;

    dev->regs[reg] = val;
    qd6580_timing(dev);
    if (reg == 3)
        qd6580_log("QD6580: control %02X\n", val);
    else
        qd6580_log("QD6580: timing %s %02X (active %i, recovery %i clocks)\n",
                   (dev->jumpers & 0x01) ? (reg ? "primary drive 1" : "primary drive 0")
                                         : (reg ? "secondary channel" : "primary channel"),
                   val, 17 - (val & 0x0f), 15 - (val >> 4));
}

static void
qd6580_reset(void *priv)
{
    qd6580_t *dev = (qd6580_t *) priv;

    dev->regs[0] = dev->regs[2] = 0x00; /* slowest */
    dev->regs[3] = 0x00;
    qd6580_timing(dev);
}

static void
qd6580_close(void *priv)
{
    qd6580_t *dev = (qd6580_t *) priv;

    free(dev);
}

static void *
qd6580_init(UNUSED(const device_t *info))
{
    qd6580_t *dev = (qd6580_t *) calloc(1, sizeof(qd6580_t));

    dev->base   = device_get_config_int("config_base") == 0xb0 ? 0x00b0 : 0x0030;
    dev->config = 0xa1 | ((dev->base == 0x00b0) ? 0x02 : 0x00);
    dev->jumpers = (device_get_config_int("jp5_one_channel") ? 0x01 : 0x00)
                 | (device_get_config_int("hd_only") ? 0x02 : 0x00);

    qd6580_reset(dev);

    device_add(&ide_vlb_2ch_device);
    qd6580_timing(dev);

    io_sethandler(dev->base, 4, qd6580_read, NULL, NULL, qd6580_write, NULL, NULL, dev);

    return dev;
}

// clang-format off
static const device_config_t qd6580_config[] = {
    {
        .name           = "config_base",
        .description    = "Chipset register address (JP3)",
        .type           = CONFIG_SELECTION,
        .default_string = NULL,
        .default_int    = 0xb0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "30h", .value = 0x30 },
            { .description = "B0h", .value = 0xb0 },
            { .description = "" }
        },
        .bios           = { { 0 } }
    },
    {
        .name           = "jp5_one_channel",
        .description    = "Secondary channel off (JP5)",
        .type           = CONFIG_BINARY,
        .default_string = NULL,
        .default_int    = 0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios           = { { 0 } }
    },
    {
        .name           = "hd_only",
        .description    = "Hard drives only (control bit 1)",
        .type           = CONFIG_BINARY,
        .default_string = NULL,
        .default_int    = 0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios           = { { 0 } }
    },
    { .name = "", .description = "", .type = CONFIG_END }
};
// clang-format on

const device_t ide_qd6580_vlb_device = {
    .name          = "QDI Vision QD6580 VLB",
    .internal_name = "ide_qd6580_vlb",
    .flags         = DEVICE_VLB,
    .local         = 0,
    .init          = qd6580_init,
    .close         = qd6580_close,
    .reset         = qd6580_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = qd6580_config,
    .short_name    = "QD6580",
    .ide_boards    = ide_boards_pri_sec
};
