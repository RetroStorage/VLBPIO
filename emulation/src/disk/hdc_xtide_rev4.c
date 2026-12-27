/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of the XT-IDE Rev 4 (also 4A and 4B), the 8-bit
 *          ISA IDE card by Glitch Works and the Vintage Computer
 *          Federation Forums. Functionally the Rev 2 and Rev 3 cards too.
 *
 *          What it adds to 86Box's "PC/XT XTIDE", which has the Rev 1
 *          register map only:
 *
 *          - J1/J2, the mode. Hi-speed ("Chuck mod") swaps address lines
 *            A0 and A3, so that the data port's two halves are next to
 *            each other and a word read at the base takes both.
 *
 *                               Compatibility   Hi-speed
 *              data, low byte        0              0
 *              data, high byte       8              1
 *              registers 2, 4, 6     the same in both
 *              registers 1, 3, 5, 7  1, 3, 5, 7     8, A, C, E
 *              alternate status      E              7
 *
 *          - Two high byte latches, as on the card (U1 for reads, U2 for
 *            writes): what is written at the high byte's port doesn't
 *            come back when it is read. In a 16-bit write the high byte
 *            has to go first: a word OUT at the base in hi-speed mode
 *            sends the low byte first, with the high byte of the word
 *            before.
 *
 *          - SW2, the ROM: an Atmel 28C64B (8 KB) or 28C256 (32 KB)
 *            EEPROM that can be written in place, with the chip's software
 *            data protection (AAh, 55h, A0h and AAh, 55h, 80h, AAh, 55h,
 *            20h), as XTIDECFG.COM flashes it. What was flashed is kept in
 *            xtide_rev4_<n>.nvr, as long as the ROM image chosen in the
 *            settings stays the same. A write is done at once: no write
 *            cycle time, 64-byte pages or chip erase.
 *
 *          - J5, the drive's interrupt. XTIDE Universal BIOS doesn't use
 *            it.
 *
 *          The decoding is from the card's schematic (2018-03-15,
 *          github.com/glitchwrks/xt_ide), the switches from
 *          minuszerodegrees.net. Not modelled: the drive address register
 *          (reads FFh), slot 8 support, J4 (power on pin 20).
 *
 * Authors: Douglar's VLB project, with Claude.
 *          The I/O handlers follow hdc_xtide.c, by Sarah Walker, Miran
 *          Grca, Fred N. van Kempen and Jasmine Iwanek.
 *
 *          Copyright 2026 Douglar.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HAVE_STDARG_H
#include <86box/86box.h>
#include <86box/device.h>
#include <86box/hdc.h>
#include <86box/hdc_ide.h>
#include <86box/io.h>
#include <86box/machine.h>
#include <86box/mem.h>
#include <86box/nvr.h>
#include <86box/rom.h>
#include <86box/plat_unused.h>

#define ROM_PATH_XT_R4  "roms/hdd/xtide/ide_xt_r4.bin"  /* set for hi-speed mode */
#define ROM_PATH_XTP_R4 "roms/hdd/xtide/ide_xtp_r4.bin"
#define ROM_PATH_XT     "roms/hdd/xtide/ide_xt.bin"     /* set for compatibility mode */
#define ROM_PATH_XTP    "roms/hdd/xtide/ide_xtp.bin"
#define ROM_PATH_XT_115 "roms/hdd/xtide/ide_xt_1_1_5.bin"

#define SDP_STEPS 6

typedef struct xtide_r4_t {
    void   *ide_board;
    uint8_t hi_speed;   /* J1/J2: A0 and A3 swapped */
    uint8_t high_read;  /* U1: high byte of the last data read */
    uint8_t high_write; /* U2: high byte for the next data write */

    rom_t    rom;
    uint32_t image_sum; /* the ROM image chosen, to tell whose .nvr it is */
    uint8_t  protect;   /* software data protection is on */
    uint8_t  window;    /* a protect command has just been given: writes pass */
    uint8_t  step;      /* bytes of a command seen so far */
    uint8_t  dirty;
    uint32_t pend_addr[SDP_STEPS];
    uint8_t  pend_val[SDP_STEPS];
    char     nvr_path[64];
} xtide_r4_t;

#ifdef ENABLE_XTIDE_R4_LOG
int xtide_r4_do_log = ENABLE_XTIDE_R4_LOG;

static void
xtide_r4_log(const char *fmt, ...)
{
    va_list ap;

    if (xtide_r4_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}
#else
#    define xtide_r4_log(fmt, ...)
#endif

/* The card's register number (compatibility mode's) for a port. */
static uint8_t
xtide_r4_reg(const xtide_r4_t *dev, uint16_t port)
{
    uint8_t reg = port & 0x0f;

    if (dev->hi_speed)
        reg = (reg & 0x06) | ((reg & 0x01) << 3) | ((reg & 0x08) >> 3);

    return reg;
}

static void
xtide_r4_write(uint16_t port, uint8_t val, void *priv)
{
    xtide_r4_t *dev = (xtide_r4_t *) priv;
    uint8_t     reg = xtide_r4_reg(dev, port);

    switch (reg) {
        case 0x0:
            ide_writew(0x0, val | (dev->high_write << 8), dev->ide_board);
            break;

        case 0x1 ... 0x7:
            ide_writeb(reg, val, dev->ide_board);
            break;

        case 0x8:
            dev->high_write = val;
            break;

        case 0xe:
            ide_write_devctl(0x0, val, dev->ide_board);
            break;

        default:
            break;
    }
}

static uint8_t
xtide_r4_read(uint16_t port, void *priv)
{
    xtide_r4_t *dev = (xtide_r4_t *) priv;
    uint8_t     reg = xtide_r4_reg(dev, port);
    uint16_t    ret = 0xff;

    switch (reg) {
        case 0x0:
            ret            = ide_readw(0x0, dev->ide_board);
            dev->high_read = ret >> 8;
            break;

        case 0x1 ... 0x7:
            ret = ide_readb(reg, dev->ide_board);
            break;

        case 0x8:
            ret = dev->high_read;
            break;

        case 0xe:
            ret = ide_read_alt_status(0x0, dev->ide_board);
            break;

        default:
            break;
    }

    return ret & 0xff;
}

/* A byte that wasn't part of a protect command goes to the array. */
static void
xtide_r4_ee_store(xtide_r4_t *dev, uint32_t addr, uint8_t val)
{
    if (dev->protect && !dev->window)
        return;

    if (dev->rom.rom[addr] != val) {
        dev->rom.rom[addr] = val;
        dev->dirty         = 1;
    }
}

/* What was held back as the start of a command was data after all. */
static void
xtide_r4_ee_flush(xtide_r4_t *dev)
{
    for (uint8_t i = 0; i < dev->step; i++)
        xtide_r4_ee_store(dev, dev->pend_addr[i], dev->pend_val[i]);
    dev->step = 0;
}

/* Is this byte number dev->step of a protect command? The 28C64B has the
   28C256's addresses less A13 and A14. */
static int
xtide_r4_ee_is_cmd(const xtide_r4_t *dev, uint32_t addr, uint8_t val)
{
    static const uint8_t cmd[SDP_STEPS] = { 0xaa, 0x55, 0x80, 0xaa, 0x55, 0x20 };
    uint32_t             want           = ((dev->step == 1) || (dev->step == 4)) ? 0x2aaa : 0x5555;

    if (addr != (want & dev->rom.mask))
        return 0;

    return (val == cmd[dev->step]) || ((dev->step == 2) && (val == 0xa0));
}

static void
xtide_r4_rom_write(uint32_t addr, uint8_t val, void *priv)
{
    xtide_r4_t *dev = (xtide_r4_t *) priv;

    addr &= dev->rom.mask;

    if (!xtide_r4_ee_is_cmd(dev, addr, val)) {
        xtide_r4_ee_flush(dev);
        if (!xtide_r4_ee_is_cmd(dev, addr, val)) {
            xtide_r4_ee_store(dev, addr, val);
            return;
        }
    }

    dev->pend_addr[dev->step] = addr;
    dev->pend_val[dev->step]  = val;
    dev->step++;

    if ((dev->step == 3) && (val == 0xa0)) {
        dev->dirty |= !dev->protect;
        dev->protect = 1;
        dev->window  = 1;
        dev->step    = 0;
        xtide_r4_log("XT-IDE Rev 4: EEPROM protect command\n");
    } else if (dev->step == SDP_STEPS) {
        dev->dirty |= dev->protect;
        dev->protect = 0;
        dev->step    = 0;
        xtide_r4_log("XT-IDE Rev 4: EEPROM protection off\n");
    }
}

/* Reading ends a page load, and with it the writes a command let through. */
static uint8_t
xtide_r4_rom_read(uint32_t addr, void *priv)
{
    xtide_r4_t *dev = (xtide_r4_t *) priv;

    if (dev->step)
        xtide_r4_ee_flush(dev);
    dev->window = 0;

    return dev->rom.rom[addr & dev->rom.mask];
}

/* The .nvr: the EEPROM, then the chosen image's sum and the protect flag. */
static void
xtide_r4_nvr_load(xtide_r4_t *dev)
{
    uint32_t sz  = dev->rom.sz;
    uint8_t *buf = malloc(sz + 5);
    FILE    *fp  = nvr_fopen(dev->nvr_path, "rb");

    if (fp != NULL) {
        size_t n = fread(buf, 1, sz + 5, fp);
        int    c = fgetc(fp);

        fclose(fp);
        if ((n == (sz + 5)) && (c == EOF) && !memcmp(&buf[sz], &dev->image_sum, 4)) {
            memcpy(dev->rom.rom, buf, sz);
            dev->protect = buf[sz + 4] & 1;
        }
    }

    free(buf);
}

static void
xtide_r4_nvr_save(xtide_r4_t *dev)
{
    FILE *fp = nvr_fopen(dev->nvr_path, "wb");

    if (fp != NULL) {
        fwrite(dev->rom.rom, 1, dev->rom.sz, fp);
        fwrite(&dev->image_sum, 1, 4, fp);
        fwrite(&dev->protect, 1, 1, fp);
        fclose(fp);
    }
}

static void *
xtide_r4_init(const device_t *info)
{
    xtide_r4_t *dev       = calloc(1, sizeof(xtide_r4_t));
    uint32_t    rom_addr  = device_get_config_hex20("bios_addr");
    uint32_t    rom_size  = device_get_config_int("eeprom") ? 0x8000 : 0x2000;
    int         irq       = device_get_config_int("irq");
    int         writes_on = device_get_config_int("rom_writes_enabled");

    dev->hi_speed = !!device_get_config_int("hi_speed");

    if (device_get_config_int("rom_enabled")) {
        /* The 28C256 doesn't compare A13 and A14 with the switches. */
        rom_addr &= ~(rom_size - 1);

        if (rom_init(&dev->rom, device_get_bios_file(info, device_get_config_bios("bios"), 0),
                     rom_addr, rom_size, rom_size - 1, 0, MEM_MAPPING_EXTERNAL) == 0) {
            for (uint32_t i = 0; i < rom_size; i++)
                dev->image_sum = (dev->image_sum * 31) + dev->rom.rom[i];

            snprintf(dev->nvr_path, sizeof(dev->nvr_path), "xtide_rev4_%i.nvr", device_get_instance());
            xtide_r4_nvr_load(dev);

            mem_mapping_set_handler(&dev->rom.mapping,
                                    xtide_r4_rom_read, NULL, NULL,
                                    writes_on ? xtide_r4_rom_write : NULL, NULL, NULL);
            mem_mapping_set_p(&dev->rom.mapping, dev);
        }
    }

    dev->ide_board = ide_xtide_init();
    if (irq > 0) {
        /* The slot's IRQ 2 line is IRQ 9 on an AT. */
        if ((irq == 2) && machine_has_bus(machine, MACHINE_BUS_ISA16))
            irq = 9;
        ide_set_irq(0, irq);
    }

    io_sethandler(device_get_config_hex16("base"), 16,
                  xtide_r4_read, NULL, NULL,
                  xtide_r4_write, NULL, NULL,
                  dev);

    return dev;
}

static void
xtide_r4_close(void *priv)
{
    xtide_r4_t *dev = (xtide_r4_t *) priv;

    if (dev->rom.rom != NULL) {
        xtide_r4_ee_flush(dev);
        if (dev->dirty)
            xtide_r4_nvr_save(dev);
        free(dev->rom.rom);
    }

    free(dev);

    ide_xtide_close();
}

// clang-format off
#define R4_BIOS(nm, id, path) {     \
        .name          = nm,        \
        .internal_name = id,        \
        .bios_type     = BIOS_NORMAL, \
        .files_no      = 1,         \
        .local         = 0,         \
        .size          = 8192,      \
        .files         = { path, "" } \
    }

static const device_config_t xtide_r4_config[] = {
    {
        .name           = "bios",
        .description    = "BIOS Revision",
        .type           = CONFIG_BIOS,
        .default_string = "xt_r4",
        .default_int    = 0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios           = {
            R4_BIOS("XT, set for hi-speed mode",                    "xt_r4",   ROM_PATH_XT_R4),
            R4_BIOS("XT+ (V20/V30/8018x), set for hi-speed mode",   "xtp_r4",  ROM_PATH_XTP_R4),
            R4_BIOS("XT, set for compatibility mode",               "xt",      ROM_PATH_XT),
            R4_BIOS("XT+ (V20/V30/8018x), set for compatibility mode", "xt_plus", ROM_PATH_XTP),
            R4_BIOS("XT 1.1.5 (compatibility mode only)",           "xt_115",  ROM_PATH_XT_115),
            { .files_no = 0 }
        },
    },
    {
        .name           = "hi_speed",
        .description    = "Mode (J1, J2)",
        .type           = CONFIG_SELECTION,
        .default_string = NULL,
        .default_int    = 1,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "Hi-speed (XTIDE rev 2)",      .value = 1 },
            { .description = "Compatibility (XTIDE rev 1)", .value = 0 },
            { .description = ""                                        }
        },
        .bios           = { { 0 } }
    },
    {
        .name           = "base",
        .description    = "Address (SW1)",
        .type           = CONFIG_HEX16,
        .default_string = NULL,
        .default_int    = 0x300,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "200H", .value = 0x200 },
            { .description = "210H", .value = 0x210 },
            { .description = "220H", .value = 0x220 },
            { .description = "230H", .value = 0x230 },
            { .description = "240H", .value = 0x240 },
            { .description = "250H", .value = 0x250 },
            { .description = "260H", .value = 0x260 },
            { .description = "270H", .value = 0x270 },
            { .description = "280H", .value = 0x280 },
            { .description = "290H", .value = 0x290 },
            { .description = "2A0H", .value = 0x2a0 },
            { .description = "2B0H", .value = 0x2b0 },
            { .description = "2C0H", .value = 0x2c0 },
            { .description = "2D0H", .value = 0x2d0 },
            { .description = "2E0H", .value = 0x2e0 },
            { .description = "2F0H", .value = 0x2f0 },
            { .description = "300H", .value = 0x300 },
            { .description = "310H", .value = 0x310 },
            { .description = "320H", .value = 0x320 },
            { .description = "330H", .value = 0x330 },
            { .description = "340H", .value = 0x340 },
            { .description = "350H", .value = 0x350 },
            { .description = "360H", .value = 0x360 },
            { .description = "370H", .value = 0x370 },
            { .description = "380H", .value = 0x380 },
            { .description = "390H", .value = 0x390 },
            { .description = "3A0H", .value = 0x3a0 },
            { .description = "3B0H", .value = 0x3b0 },
            { .description = "3C0H", .value = 0x3c0 },
            { .description = "3D0H", .value = 0x3d0 },
            { .description = "3E0H", .value = 0x3e0 },
            { .description = "3F0H", .value = 0x3f0 },
            { .description = ""                     }
        },
        .bios           = { { 0 } }
    },
    {
        .name           = "irq",
        .description    = "IRQ (J5)",
        .type           = CONFIG_SELECTION,
        .default_string = NULL,
        .default_int    = 0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "None",  .value = 0 },
            { .description = "IRQ 2", .value = 2 },
            { .description = "IRQ 3", .value = 3 },
            { .description = "IRQ 4", .value = 4 },
            { .description = "IRQ 5", .value = 5 },
            { .description = "IRQ 7", .value = 7 },
            { .description = ""                  }
        },
        .bios           = { { 0 } }
    },
    {
        .name           = "rom_enabled",
        .description    = "Enable BIOS ROM (SW2 ENA)",
        .type           = CONFIG_BINARY,
        .default_string = NULL,
        .default_int    = 1,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios           = { { 0 } }
    },
    {
        .name           = "rom_writes_enabled",
        .description    = "Enable BIOS ROM writes (SW2 WR)",
        .type           = CONFIG_BINARY,
        .default_string = NULL,
        .default_int    = 1,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios           = { { 0 } }
    },
    {
        .name           = "eeprom",
        .description    = "BIOS ROM type (SW2 8K)",
        .type           = CONFIG_SELECTION,
        .default_string = NULL,
        .default_int    = 0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "28C64 (8 KB)",                        .value = 0 },
            { .description = "28C256 (32 KB: C800, D000 or D800H)", .value = 1 },
            { .description = ""                                                }
        },
        .bios           = { { 0 } }
    },
    {
        .name           = "bios_addr",
        .description    = "BIOS address (SW2)",
        .type           = CONFIG_HEX20,
        .default_string = NULL,
        .default_int    = 0xd0000,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "C800H", .value = 0xc8000 },
            { .description = "CA00H", .value = 0xca000 },
            { .description = "CC00H", .value = 0xcc000 },
            { .description = "CE00H", .value = 0xce000 },
            { .description = "D000H", .value = 0xd0000 },
            { .description = "D200H", .value = 0xd2000 },
            { .description = "D400H", .value = 0xd4000 },
            { .description = "D600H", .value = 0xd6000 },
            { .description = "D800H", .value = 0xd8000 },
            { .description = "DA00H", .value = 0xda000 },
            { .description = "DC00H", .value = 0xdc000 },
            { .description = "DE00H", .value = 0xde000 },
            { .description = ""                        }
        },
        .bios           = { { 0 } }
    },
    { .name = "", .description = "", .type = CONFIG_END }
};
// clang-format on

const device_t xtide_rev4_device = {
    .name          = "XT-IDE Rev 4",
    .internal_name = "xtide_rev4",
    .flags         = DEVICE_ISA,
    .local         = 0,
    .init          = xtide_r4_init,
    .close         = xtide_r4_close,
    .reset         = NULL,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = xtide_r4_config,
    .short_name    = "XT-IDE Rev 4",
    .ide_boards    = ide_boards_primary
};
