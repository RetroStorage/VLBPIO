/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of an ISA card with a WCH CH375B USB host chip
 *          and a USB stick on it (the Lo-tech ISA USB card and the like).
 *
 *          A model built from WCH's CH375 datasheet (version 3E) and
 *          what the XTIDE Universal BIOS's MODULE_CH37X (from the Flex
 *          BIOS's usb.asm) does, not from the silicon. It checks that
 *          software matches that model, not the real chip's quirks.
 *
 *          The chip has a data port and a command port. A read of the
 *          command port gives INT# in bit 7 (0: an interrupt is waiting).
 *          Only the disk commands are modelled (the "USB disk" command
 *          set of the datasheet), with the stick as a raw image file:
 *          512-byte sectors, the image's size in sectors. No USB device
 *          mode, no IRQ (INT# is only read back). The CH376 (other
 *          commands, and a file system) is left out: no card to check it on.
 *
 *          Ports, 8-bit bus: data at base, command at base + 1.
 *          Lo-tech Fast mode: 16-bit data at base (two chip reads or
 *          writes a cycle), byte data at base + 1, command at base + 2.
 *
 *          Each read or write ends in one log line with how its data moved:
 *          words at the base and bytes at the data port (each 64-byte block's
 *          length byte included). A byte access to the 16-bit port, and a
 *          word access anywhere else or outside a transfer, get a line each.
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
#include <86box/io.h>
#include <86box/timer.h>
#include <86box/device.h>
#include <86box/path.h>
#include <86box/plat.h>
#include <86box/hdc.h>
#include <86box/plat_unused.h>

#ifndef ENABLE_CH37X_LOG
#    define ENABLE_CH37X_LOG 1
#endif
int ch37x_do_log = ENABLE_CH37X_LOG;

static void
ch37x_log(const char *fmt, ...)
{
    va_list ap;

    if (ch37x_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

/* Commands */
#define CMD_GET_IC_VER    0x01
#define CMD_RESET_ALL     0x05
#define CMD_CHECK_EXIST   0x06
#define CMD_SET_USB_MODE  0x15
#define CMD_GET_STATUS    0x22
#define CMD_RD_USB_DATA   0x28
#define CMD_WR_USB_DATA7  0x2b /* CH375 */
#define CMD_DISK_INIT     0x51
#define CMD_DISK_RESET    0x52
#define CMD_DISK_SIZE     0x53
#define CMD_DISK_READ     0x54
#define CMD_DISK_RD_GO    0x55
#define CMD_DISK_WRITE    0x56
#define CMD_DISK_WR_GO    0x57
#define CMD_DISK_INQUIRY  0x58
#define CMD_DISK_READY    0x59
#define CMD_DISK_R_SENSE  0x5a

/* Interrupt status */
#define INT_SUCCESS    0x14
#define INT_CONNECT    0x15
#define INT_DISCONNECT 0x16
#define INT_DISK_READ  0x1d
#define INT_DISK_WRITE 0x1e
#define INT_DISK_ERR   0x1f

#define RET_SUCCESS 0x51
#define RET_ABORT   0x5f

enum {
    OP_NONE = 0,
    OP_READ,
    OP_WRITE
};

typedef struct ch37x_t {
    uint16_t base;
    int      fast;        /* Lo-tech Fast mode */
    uint16_t data_port;   /* Byte data */
    uint16_t cmd_port;

    FILE    *fp;
    int      read_only;
    uint32_t sectors;

    int      busy;        /* Resetting: deaf */
    uint8_t  usb_mode;
    int      host;        /* In a host mode */
    int      ready;       /* DISK_INIT done */

    uint8_t  cmd;         /* The command whose data phase this is */
    int      in_count;    /* Data bytes written to it so far */
    uint8_t  in_buf[8];

    uint8_t  out_buf[80]; /* What reads of the data port give */
    int      out_len;
    int      out_pos;

    uint8_t  res_buf[64]; /* What RD_USB_DATA hands out */
    int      res_len;

    uint8_t  int_status;
    int      int_active;  /* INT# low */
    uint8_t  pending;     /* Raised when the timer runs out */
    pc_timer_t timer;
    pc_timer_t reset_timer;

    int      op;
    uint32_t lba;
    int      count;       /* Sectors in the operation */
    int      done;        /* Sectors finished */
    int      pos;         /* Byte in the current sector */
    int      wr_len;      /* Bytes the host said it would give */
    int      wr_got;
    int      words;       /* Data moved in the operation: 16-bit transfers at the base */
    int      bytes;       /* and byte transfers at the data port (lengths included) */
    uint8_t  sector[512];
} ch37x_t;

static void
ch37x_raise_later(ch37x_t *dev, uint8_t status, double us)
{
    dev->pending = status;
    timer_on_auto(&dev->timer, us);
}

static void
ch37x_timer(void *priv)
{
    ch37x_t *dev = (ch37x_t *) priv;

    dev->int_status = dev->pending;
    dev->int_active = 1;
    ch37x_log("CH375B: INT %02X\n", dev->int_status);
}

static void
ch37x_reset_done(void *priv)
{
    ch37x_t *dev = (ch37x_t *) priv;

    dev->busy = 0;
    ch37x_log("CH375B: reset done\n");
}

static void
ch37x_out(ch37x_t *dev, const uint8_t *p, int len)
{
    if (len > (int) sizeof(dev->out_buf))
        len = sizeof(dev->out_buf);
    memcpy(dev->out_buf, p, len);
    dev->out_len = len;
    dev->out_pos = 0;
}

static void
ch37x_out1(ch37x_t *dev, uint8_t val)
{
    ch37x_out(dev, &val, 1);
}

static int
ch37x_seek(ch37x_t *dev, uint32_t lba)
{
#ifdef _WIN32
    return _fseeki64(dev->fp, (int64_t) lba * 512, SEEK_SET);
#else
    return fseeko64(dev->fp, (off64_t) lba * 512, SEEK_SET);
#endif
}

static int
ch37x_load_sector(ch37x_t *dev)
{
    if (ch37x_seek(dev, dev->lba) ||
        fread(dev->sector, 1, 512, dev->fp) != 512) {
        ch37x_log("CH375B: read error at LBA %u\n", dev->lba);
        return 0;
    }
    return 1;
}

static int
ch37x_store_sector(ch37x_t *dev)
{
    if (dev->read_only || ch37x_seek(dev, dev->lba) ||
        fwrite(dev->sector, 1, 512, dev->fp) != 512) {
        ch37x_log("CH375B: write error at LBA %u\n", dev->lba);
        return 0;
    }
    fflush(dev->fp);
    return 1;
}

static void
ch37x_end_op(ch37x_t *dev, uint8_t status, double us)
{
    ch37x_log("CH375B: %s LBA %u, %d of %d sectors, INT %02X; data as %d words, %d bytes\n", (dev->op == OP_READ) ? "read" : "write", dev->lba - dev->done,
              dev->done, dev->count, status, dev->words, dev->bytes);
    dev->op = OP_NONE;
    ch37x_raise_later(dev, status, us);
}

/* A 64-byte block of the current sector, for RD_USB_DATA. */
static void
ch37x_read_block(ch37x_t *dev)
{
    memcpy(dev->res_buf, dev->sector + dev->pos, 64);
    dev->res_len = 64;
    ch37x_raise_later(dev, INT_DISK_READ, (dev->pos == 0) ? 500.0 : 60.0);
}

static void
ch37x_start_transfer(ch37x_t *dev, int write)
{
    dev->lba   = dev->in_buf[0] | (dev->in_buf[1] << 8) |
                 (dev->in_buf[2] << 16) | ((uint32_t) dev->in_buf[3] << 24);
    dev->count = dev->in_buf[4] ? dev->in_buf[4] : 256;
    dev->done  = 0;
    dev->pos   = 0;
    dev->op    = write ? OP_WRITE : OP_READ;
    dev->words = dev->bytes = 0;

    if (!dev->fp || !dev->host) {
        ch37x_end_op(dev, INT_DISCONNECT, 100.0);
        return;
    }
    if (!dev->ready || ((uint64_t) dev->lba + dev->count > dev->sectors) ||
        (write && dev->read_only)) {
        ch37x_end_op(dev, INT_DISK_ERR, 500.0);
        return;
    }
    if (write) {
        dev->wr_len = dev->wr_got = 0;
        ch37x_raise_later(dev, INT_DISK_WRITE, 500.0);
    } else if (!ch37x_load_sector(dev))
        ch37x_end_op(dev, INT_DISK_ERR, 500.0);
    else
        ch37x_read_block(dev);
}

static void
ch37x_rd_go(ch37x_t *dev)
{
    if (dev->op != OP_READ)
        return;
    dev->pos += 64;
    if (dev->pos < 512) {
        ch37x_read_block(dev);
        return;
    }
    dev->pos = 0;
    dev->done++;
    dev->lba++;
    if (dev->done == dev->count)
        ch37x_end_op(dev, INT_SUCCESS, 60.0);
    else if (!ch37x_load_sector(dev))
        ch37x_end_op(dev, INT_DISK_ERR, 60.0);
    else
        ch37x_read_block(dev);
}

static void
ch37x_wr_go(ch37x_t *dev)
{
    if (dev->op != OP_WRITE)
        return;
    if (dev->wr_got != 64)
        ch37x_log("CH375B: WR_GO after %d of 64 bytes\n", dev->wr_got);
    dev->pos += 64;
    dev->wr_len = dev->wr_got = 0;
    if (dev->pos < 512) {
        ch37x_raise_later(dev, INT_DISK_WRITE, 60.0);
        return;
    }
    dev->pos = 0;
    if (!ch37x_store_sector(dev)) {
        ch37x_end_op(dev, INT_DISK_ERR, 60.0);
        return;
    }
    dev->done++;
    dev->lba++;
    if (dev->done == dev->count)
        ch37x_end_op(dev, INT_SUCCESS, 500.0);
    else
        ch37x_raise_later(dev, INT_DISK_WRITE, 500.0);
}

/* The 36-byte INQUIRY answer a stick gives. */
static void
ch37x_inquiry(ch37x_t *dev)
{
    static const char id[] = "86Box   USB Disk Image  1.00";

    memset(dev->res_buf, 0, 36);
    dev->res_buf[1] = 0x80; /* Removable */
    dev->res_buf[2] = 0x02;
    dev->res_buf[3] = 0x02;
    dev->res_buf[4] = 31;
    memcpy(dev->res_buf + 8, id, 28);
    dev->res_len = 36;
}

/* A disk command that ends in an interrupt: needs host mode and a stick. */
static int
ch37x_disk_there(ch37x_t *dev)
{
    if (!dev->host || !dev->fp) {
        ch37x_raise_later(dev, INT_DISCONNECT, 1000.0);
        return 0;
    }
    return 1;
}

static void
ch37x_command(ch37x_t *dev, uint8_t val)
{
    uint32_t n;

    if (dev->busy) {
        ch37x_log("CH375B: command %02X while resetting, ignored\n", val);
        return;
    }

    if (val != CMD_RD_USB_DATA && val != CMD_WR_USB_DATA7 &&
        val != CMD_DISK_RD_GO && val != CMD_DISK_WR_GO)
        ch37x_log("CH375B: command %02X\n", val);

    dev->cmd      = val;
    dev->in_count = 0;
    dev->out_len  = dev->out_pos = 0;

    switch (val) {
        case CMD_GET_IC_VER:
            ch37x_out1(dev, 0xb7);
            break;

        case CMD_RESET_ALL:
            timer_disable(&dev->timer);
            dev->busy = 1;
            dev->host = dev->ready = 0;
            dev->usb_mode   = 0;
            dev->int_active = 0;
            dev->op         = OP_NONE;
            dev->res_len    = 0;
            dev->cmd        = 0;
            timer_on_auto(&dev->reset_timer, 40000.0);
            break;

        case CMD_GET_STATUS:
            ch37x_out1(dev, dev->int_status);
            dev->int_active = 0;
            break;

        case CMD_RD_USB_DATA:
            dev->out_buf[0] = dev->res_len;
            memcpy(dev->out_buf + 1, dev->res_buf, dev->res_len);
            dev->out_len = dev->res_len + 1;
            dev->out_pos = 0;
            dev->int_active = 0; /* RD_USB_DATA clears it too */
            break;

        case CMD_WR_USB_DATA7:
            dev->wr_len = -1;    /* The length comes first */
            dev->wr_got = 0;
            break;

        case CMD_DISK_INIT:
            if (ch37x_disk_there(dev)) {
                dev->ready = 1;
                ch37x_inquiry(dev);
                ch37x_raise_later(dev, INT_SUCCESS, 50000.0);
            }
            break;

        case CMD_DISK_RESET:
        case CMD_DISK_READY:
            if (ch37x_disk_there(dev))
                ch37x_raise_later(dev, dev->ready ? INT_SUCCESS : INT_DISK_ERR, 1000.0);
            break;

        case CMD_DISK_INQUIRY:
            if (ch37x_disk_there(dev)) {
                ch37x_inquiry(dev);
                ch37x_raise_later(dev, INT_SUCCESS, 1000.0);
            }
            break;

        case CMD_DISK_R_SENSE:
            if (ch37x_disk_there(dev)) {
                memset(dev->res_buf, 0, 18);
                dev->res_buf[0] = 0x70;
                dev->res_buf[7] = 10;
                dev->res_len    = 18;
                ch37x_raise_later(dev, INT_SUCCESS, 1000.0);
            }
            break;

        case CMD_DISK_SIZE:
            if (ch37x_disk_there(dev)) {
                if (!dev->ready) {
                    ch37x_raise_later(dev, INT_DISK_ERR, 1000.0);
                    break;
                }
                n = dev->sectors;            /* The last LBA + 1, big-endian, as the
                                                datasheet's example reads it */
                dev->res_buf[0] = n >> 24;
                dev->res_buf[1] = n >> 16;
                dev->res_buf[2] = n >> 8;
                dev->res_buf[3] = n;
                dev->res_buf[4] = 0;
                dev->res_buf[5] = 0;
                dev->res_buf[6] = 2;
                dev->res_buf[7] = 0;
                dev->res_len    = 8;
                ch37x_raise_later(dev, INT_SUCCESS, 1000.0);
            }
            break;

        case CMD_DISK_RD_GO:
            ch37x_rd_go(dev);
            break;

        case CMD_DISK_WR_GO:
            ch37x_wr_go(dev);
            break;

        case CMD_CHECK_EXIST:
        case CMD_SET_USB_MODE:
        case CMD_DISK_READ:
        case CMD_DISK_WRITE:
            break;           /* They take data */

        default:
            ch37x_log("CH375B: command %02X not modelled\n", val);
            dev->cmd = 0;
            break;
    }
}

static void
ch37x_data_write(ch37x_t *dev, uint8_t val)
{
    if (dev->busy)
        return;

    switch (dev->cmd) {
        case CMD_CHECK_EXIST:
            ch37x_out1(dev, ~val);
            break;

        case CMD_SET_USB_MODE:
            dev->usb_mode = val;
            dev->host     = (val >= 4) && (val <= 7);
            dev->ready    = 0;
            ch37x_log("CH375B: USB mode %02X\n", val);
            ch37x_out1(dev, (val <= 7) ? RET_SUCCESS : RET_ABORT);
            if ((val == 5 || val == 6) && dev->fp)
                ch37x_raise_later(dev, INT_CONNECT, 10000.0);
            dev->cmd = 0;
            break;

        case CMD_DISK_READ:
        case CMD_DISK_WRITE:
            if (dev->in_count < 5)
                dev->in_buf[dev->in_count++] = val;
            if (dev->in_count == 5) {
                ch37x_start_transfer(dev, dev->cmd == CMD_DISK_WRITE);
                dev->cmd = 0;
            }
            break;

        case CMD_WR_USB_DATA7:
            if (dev->wr_len < 0) {
                dev->wr_len = val;
                if (val != 64)
                    ch37x_log("CH375B: write length %d\n", val);
            } else if (dev->op == OP_WRITE && dev->wr_got < dev->wr_len &&
                       dev->pos + dev->wr_got < 512)
                dev->sector[dev->pos + dev->wr_got++] = val;
            break;

        default:
            ch37x_log("CH375B: stray data write %02X (command %02X)\n", val, dev->cmd);
            break;
    }
}

static uint8_t
ch37x_data_read(ch37x_t *dev)
{
    if (dev->busy)
        return 0xff;
    if (dev->out_pos < dev->out_len)
        return dev->out_buf[dev->out_pos++];
    return 0x00;
}

static uint8_t
ch37x_status_read(ch37x_t *dev)
{
    if (dev->busy)
        return 0xff;
    /* Bit 7: INT#. Nothing else is defined. */
    return dev->int_active ? 0x00 : 0x80;
}

/* RD_USB_DATA, WR_USB_DATA7: a block's length and data */
static int
ch37x_data_cmd(uint8_t cmd)
{
    return (cmd == CMD_RD_USB_DATA) || (cmd == CMD_WR_USB_DATA7);
}

static void
ch37x_outb(uint16_t port, uint8_t val, void *priv)
{
    ch37x_t *dev = (ch37x_t *) priv;

    if (port == dev->cmd_port)
        ch37x_command(dev, val);
    else if (port == dev->data_port) {
        if (dev->op != OP_NONE && ch37x_data_cmd(dev->cmd))
            dev->bytes++;
        ch37x_data_write(dev, val);
    } else /* Fast mode: a byte write to the 16-bit port goes nowhere */
        ch37x_log("CH375B: byte write %02X to the 16-bit port %03Xh, dropped\n",
                  val, port);
}

static uint8_t
ch37x_inb(uint16_t port, void *priv)
{
    ch37x_t *dev = (ch37x_t *) priv;

    if (port == dev->cmd_port)
        return ch37x_status_read(dev);
    if (port == dev->data_port) {
        if (dev->op != OP_NONE && ch37x_data_cmd(dev->cmd))
            dev->bytes++;
        return ch37x_data_read(dev);
    }
    ch37x_log("CH375B: byte read of the 16-bit port %03Xh: FFh\n", port);
    return 0xff;
}

/* Fast mode: 16 bits at the base are two transfers of the data port. They
   are counted per operation, for its log line; outside one, each is logged. */
static void
ch37x_outw(uint16_t port, uint16_t val, void *priv)
{
    ch37x_t *dev = (ch37x_t *) priv;

    if (port == dev->base) {
        if (dev->op != OP_NONE)
            dev->words++;
        else
            ch37x_log("CH375B: word write %04X outside a transfer (command %02X)\n",
                      val, dev->cmd);
        ch37x_data_write(dev, val & 0xff);
        ch37x_data_write(dev, val >> 8);
    } else {
        ch37x_log("CH375B: word write %04X to %03Xh: two byte writes\n", val, port);
        ch37x_outb(port, val & 0xff, priv);
        ch37x_outb(port + 1, val >> 8, priv);
    }
}

static uint16_t
ch37x_inw(uint16_t port, void *priv)
{
    ch37x_t *dev = (ch37x_t *) priv;
    uint16_t ret;

    if (port == dev->base) {
        ret = ch37x_data_read(dev);
        ret |= ch37x_data_read(dev) << 8;
        if (dev->op != OP_NONE)
            dev->words++;
        else
            ch37x_log("CH375B: word read %04X outside a transfer (command %02X)\n",
                      ret, dev->cmd);
        return ret;
    }
    ret = ch37x_inb(port, priv) | (ch37x_inb(port + 1, priv) << 8);
    ch37x_log("CH375B: word read %04X of %03Xh: two byte reads\n", ret, port);
    return ret;
}

static void
ch37x_open_image(ch37x_t *dev, const char *fn)
{
    char    path[1024];
    int64_t size;

    if (!fn || !fn[0])
        return;
    if (path_abs((char *) fn))
        snprintf(path, sizeof(path), "%s", fn);
    else
        path_append_filename(path, usr_path, fn);

    dev->fp = plat_fopen(path, "rb+");
    if (!dev->fp) {
        dev->fp        = plat_fopen(path, "rb");
        dev->read_only = 1;
    }
    if (!dev->fp) {
        ch37x_log("CH375B: can't open %s: no stick\n", path);
        return;
    }
#ifdef _WIN32
    _fseeki64(dev->fp, 0, SEEK_END);
    size = _ftelli64(dev->fp);
#else
    fseeko64(dev->fp, 0, SEEK_END);
    size = ftello64(dev->fp);
#endif
    dev->sectors = (uint32_t) (size / 512);
    ch37x_log("CH375B: stick %s, %u sectors%s\n", path, dev->sectors,
              dev->read_only ? ", read only" : "");
    if (!dev->sectors) {
        fclose(dev->fp);
        dev->fp = NULL;
    }
}

static void
ch37x_reset(void *priv)
{
    ch37x_t *dev = (ch37x_t *) priv;

    timer_disable(&dev->timer);
    timer_disable(&dev->reset_timer);
    dev->busy = dev->host = dev->ready = 0;
    dev->usb_mode   = 0;
    dev->cmd        = 0;
    dev->out_len    = dev->out_pos = 0;
    dev->res_len    = 0;
    dev->int_status = 0;
    dev->int_active = 0;
    dev->op         = OP_NONE;
}

static void *
ch37x_init(const device_t *info)
{
    ch37x_t *dev = (ch37x_t *) calloc(1, sizeof(ch37x_t));

    dev->base = device_get_config_hex16("base");
    dev->fast = device_get_config_int("fast");
    if (dev->fast) {
        dev->data_port = dev->base + 1;
        dev->cmd_port  = dev->base + 2;
        io_sethandler(dev->base, 3, ch37x_inb, ch37x_inw, NULL, ch37x_outb, ch37x_outw, NULL, dev);
    } else {
        dev->data_port = dev->base;
        dev->cmd_port  = dev->base + 1;
        io_sethandler(dev->base, 2, ch37x_inb, NULL, NULL, ch37x_outb, NULL, NULL, dev);
    }

    timer_add(&dev->timer, ch37x_timer, dev, 0);
    timer_add(&dev->reset_timer, ch37x_reset_done, dev, 0);

    ch37x_open_image(dev, device_get_config_string("image"));
    ch37x_log("CH375B: at %03Xh, %s\n", dev->base,
              dev->fast ? "Lo-tech Fast mode (16-bit data at base)" : "8-bit bus");

    ch37x_reset(dev);
    return dev;
}

static void
ch37x_close(void *priv)
{
    ch37x_t *dev = (ch37x_t *) priv;

    if (dev->fp)
        fclose(dev->fp);
    free(dev);
}

// clang-format off
static const device_config_t ch37x_config[] = {
    {
        .name           = "base",
        .description    = "Address",
        .type           = CONFIG_HEX16,
        .default_string = NULL,
        .default_int    = 0x2c0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = {
            { .description = "260h", .value = 0x260 },
            { .description = "280h", .value = 0x280 },
            { .description = "2A0h", .value = 0x2a0 },
            { .description = "2C0h", .value = 0x2c0 },
            { .description = "300h", .value = 0x300 },
            { .description = "320h", .value = 0x320 },
            { .description = "340h", .value = 0x340 },
            { .description = "360h", .value = 0x360 },
            { .description = ""                     }
        },
        .bios           = { { 0 } }
    },
    {
        .name           = "fast",
        .description    = "Lo-tech Fast mode (16-bit data)",
        .type           = CONFIG_BINARY,
        .default_string = NULL,
        .default_int    = 0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios           = { { 0 } }
    },
    {
        .name           = "image",
        .description    = "USB stick image (raw)",
        .type           = CONFIG_FNAME,
        .default_string = NULL,
        .default_int    = 0,
        .file_filter    = "Raw disk images (*.img *.ima *.bin *.raw)|*.img,*.ima,*.bin,*.raw",
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios           = { { 0 } }
    },
    { .name = "", .description = "", .type = CONFIG_END }
};
// clang-format on

const device_t ch375b_isa_device = {
    .name          = "WCH CH375B USB disk (ISA)",
    .internal_name = "ch375b_isa",
    .flags         = DEVICE_ISA,
    .local         = 0,
    .init          = ch37x_init,
    .close         = ch37x_close,
    .reset         = ch37x_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = ch37x_config,
    .short_name    = "CH375B"
};
