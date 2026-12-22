/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the Winbond W83759A VLB IDE controller.
 *
 *          A model built from what Winbond's WBIDE, DTC's DOSEIDE and the
 *          OPTi 495 VLB BIOS (vlbide.asm) do, not from a data book. It
 *          checks that software matches that model, not the real chip's
 *          quirks.
 *
 *          Four ports from the base (jumpered; 5B0h by default, the one
 *          DOSEIDE looks at): a write to base+0 reads back at base+0Ch
 *          (the drivers' presence test), base+4 is the index and base+8
 *          the data of registers 80h-8Fh. Register 80h bit 7 set =
 *          software timing (W83759A); 87h low nibble = revision (0Ah, 'A').
 *          Two channels: 88h-8Bh time the primary's drives, 8Ch-8Fh the
 *          secondary's (PD0, PD1, SD0, SD1), and 81h bits 0 and 1 turn the
 *          primary and secondary on (both on at reset, as on Douglar's
 *          card, 81h = CFh; a channel that's off is absent). Each drive's
 *          data port is slowed by its read cycle (writes have the same
 *          cycle): with its control register's bit 0 (89h/8Bh/8Dh/8Fh)
 *          set, the timing in 88h/8Ah/8Ch/8Eh (high nibble n = active
 *          n + 1 clocks, 0 = 17, 1 = 3; low nibble n = recovery n - 1,
 *          0 = 15, 1 = 1); otherwise the strap timing of 81h (SP1,
 *          MD1/MD0) from the data sheet's Table 7. The other registers
 *          are stored only.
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

#ifndef ENABLE_W83759A_LOG
#    define ENABLE_W83759A_LOG 1
#endif
int w83759a_do_log = ENABLE_W83759A_LOG;

static void
w83759a_log(const char *fmt, ...)
{
    va_list ap;

    if (w83759a_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

typedef struct w83759a_t {
    uint16_t base;
    uint8_t  latch;
    uint8_t  index;
    uint8_t  regs[16]; /* 80h-8Fh */
} w83759a_t;

/* Data sheet Table 7: read cycle in clocks, [SP1][MD1/MD0]. */
static const uint8_t w83759a_strap_cycle[2][4] = { { 22, 19, 13, 9 }, { 31, 27, 19, 13 } };

static void
w83759a_timing(const w83759a_t *dev)
{
    /* Reads and writes, prefetch and posted writes off (89h bit 3 set) and on. */
    static const ide_pio_extra_t rd[2] = { { 9, 11, 0, 0, 0 }, { 2, 2, 0, 0, 0 } };
    static const ide_pio_extra_t wr[2] = { { 9, 9, 0, 0, 0 }, { 2, 2, 0, 0, 0 } };

    for (int d = 0; d < 4; d++) {
        const uint8_t t   = dev->regs[0x8 + (d << 1)];
        const uint8_t c   = dev->regs[0x9 + (d << 1)];
        const int     pf  = !(c & 0x08);
        int           act = t >> 4;
        int           rec = t & 0x0f;

        if (c & 0x01) {
            act = (act == 0) ? 17 : (act <= 2) ? 3 : (act + 1); /* 2 clocks measured as 3 */
            rec = (rec == 0) ? 15 : (rec == 1) ? 1 : (rec - 1);
        } else {                                                 /* the straps' whole cycle */
            act = 3;
            rec = w83759a_strap_cycle[(dev->regs[1] >> 6) & 1][(dev->regs[1] >> 4) & 3] - 3;
        }
        ide_set_drive_pio_clocks(d >> 1, d & 1, 0, act, rec, &rd[pf]);
        ide_set_drive_pio_clocks(d >> 1, d & 1, 1, act, rec, &wr[pf]);
    }
    ide_set_board_absent(0, !(dev->regs[1] & 0x01));
    ide_set_board_absent(1, !(dev->regs[1] & 0x02));
}

static uint8_t
w83759a_read(uint16_t addr, void *priv)
{
    const w83759a_t *dev = (w83759a_t *) priv;

    switch (addr - dev->base) {
        case 0x0:
        case 0xc:
            return dev->latch;
        case 0x4:
            return dev->index;
        case 0x8:
            if ((dev->index & 0xf0) == 0x80)
                return dev->regs[dev->index & 0x0f];
            return 0xff;
        default:
            return 0xff;
    }
}

static void
w83759a_write(uint16_t addr, uint8_t val, void *priv)
{
    w83759a_t *dev = (w83759a_t *) priv;

    switch (addr - dev->base) {
        case 0x0:
            dev->latch = val;
            break;
        case 0x4:
            dev->index = val;
            break;
        case 0x8:
            if ((dev->index & 0xf0) != 0x80)
                break;
            switch (dev->index) {
                case 0x80: /* bit 7: the strap; read-only */
                    dev->regs[0] = (dev->regs[0] & 0x80) | (val & 0x7f);
                    break;
                case 0x87: /* revision: read-only */
                    break;
                default:
                    dev->regs[dev->index & 0x0f] = val;
                    break;
            }
            w83759a_timing(dev);
            if (dev->index >= 0x88)
                w83759a_log("W83759A: reg %02X <- %02X (timing)\n", dev->index, val);
            else
                w83759a_log("W83759A: reg %02X <- %02X\n", dev->index, val);
            break;
        default:
            break;
    }
}

static void
w83759a_reset(void *priv)
{
    w83759a_t *dev = (w83759a_t *) priv;

    memset(dev->regs, 0x00, sizeof(dev->regs));
    dev->regs[0x0] = 0x80; /* software timing */
    dev->regs[0x1] = 0x03; /* both channels on */
    dev->regs[0x7] = 0x0a; /* revision A */
    dev->latch     = 0xff;
    dev->index     = 0;
    w83759a_timing(dev);
}

static void
w83759a_close(void *priv)
{
    w83759a_t *dev = (w83759a_t *) priv;

    free(dev);
}

static void *
w83759a_init(UNUSED(const device_t *info))
{
    w83759a_t *dev = (w83759a_t *) calloc(1, sizeof(w83759a_t));

    dev->base = device_get_config_hex16("base");

    w83759a_reset(dev);

    device_add(&ide_vlb_2ch_device);
    w83759a_timing(dev);

    io_sethandler(dev->base, 1, w83759a_read, NULL, NULL, w83759a_write, NULL, NULL, dev);
    io_sethandler(dev->base + 4, 1, w83759a_read, NULL, NULL, w83759a_write, NULL, NULL, dev);
    io_sethandler(dev->base + 8, 1, w83759a_read, NULL, NULL, w83759a_write, NULL, NULL, dev);
    io_sethandler(dev->base + 12, 1, w83759a_read, NULL, NULL, w83759a_write, NULL, NULL, dev);

    return dev;
}

// clang-format off
static const device_config_t w83759a_config[] = {
    {
        .name           = "base",
        .description    = "Register base",
        .type           = CONFIG_HEX16,
        .default_string = NULL,
        .default_int    = 0x5b0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "4B0h", .value = 0x4b0 },
            { .description = "5B0h", .value = 0x5b0 },
            { .description = "6B0h", .value = 0x6b0 },
            { .description = "430h", .value = 0x430 },
            { .description = "530h", .value = 0x530 },
            { .description = ""                     }
        },
        .bios           = { { 0 } }
    },
    { .name = "", .description = "", .type = CONFIG_END }
};
// clang-format on

const device_t ide_w83759a_vlb_device = {
    .name          = "Winbond W83759A VLB",
    .internal_name = "ide_w83759a_vlb",
    .flags         = DEVICE_VLB,
    .local         = 0,
    .init          = w83759a_init,
    .close         = w83759a_close,
    .reset         = w83759a_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = w83759a_config,
    .short_name    = "W83759A",
    .ide_boards    = ide_boards_pri_sec
};
