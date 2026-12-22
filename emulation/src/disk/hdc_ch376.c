/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of an ISA card with a WCH CH376 USB host chip
 *          and a USB stick on it, in the chip's host mode: the disk
 *          commands (as the CH375 has them, plus the CH376's own) and the
 *          file commands on a FAT12, FAT16 or FAT32 volume.
 *
 *          A model built from what software does with the chip: the XTIDE
 *          Universal BIOS's MODULE_CH37X and the djuseeq/Ch376msc driver,
 *          with WCH's command codes. Not from the datasheet text, nor from
 *          a card. It checks that software matches that model, not the
 *          real chip's quirks.
 *
 *          The chip has a data port and a command port. A read of the
 *          command port gives INT# in bit 7 (0: an interrupt is waiting).
 *          The stick is a raw image file: 512-byte sectors, either a
 *          partition table with a FAT partition or a FAT volume from
 *          sector 0. No USB device mode, no SD card, no IRQ (INT# is only
 *          read back), no serial or SPI interface.
 *
 *          Ports, 8-bit bus: data at base, command at base + 1.
 *          Lo-tech Fast mode: 16-bit data at base (two chip reads or
 *          writes a cycle), byte data at base + 1, command at base + 2.
 *
 *          File side, in short (the README has the rest):
 *          - SET_FILE_NAME takes "/NAME.EXT" (root) or "NAME.EXT" (the
 *            directory opened last), one level at a time, 8.3, as given
 *            (no case change); "*" at the end enumerates.
 *          - BYTE_READ / BYTE_WRITE move blocks of up to 255 bytes, never
 *            across a sector; the length in the directory entry changes on
 *            FILE_CLOSE with 1 or BYTE_WRITE of 0 bytes only.
 *          - New entries get 2004-01-01 00:00.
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

#ifndef ENABLE_CH376_LOG
#    define ENABLE_CH376_LOG 1
#endif
int ch376_do_log = ENABLE_CH376_LOG;

static void
ch376_log(const char *fmt, ...)
{
    va_list ap;

    if (ch376_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}

/* Commands */
#define CMD_GET_IC_VER    0x01
#define CMD_RESET_ALL     0x05
#define CMD_CHECK_EXIST   0x06
#define CMD_READ_VAR8     0x0a
#define CMD_WRITE_VAR8    0x0b
#define CMD_READ_VAR32    0x0c /* GET_FILE_SIZE is this with 68h */
#define CMD_WRITE_VAR32   0x0d /* SET_FILE_SIZE is this with 68h */
#define CMD_SET_USB_MODE  0x15
#define CMD_GET_STATUS    0x22
#define CMD_RD_USB_DATA0  0x27
#define CMD_RD_USB_DATA   0x28
#define CMD_WR_HOST_DATA  0x2c
#define CMD_WR_REQ_DATA   0x2d
#define CMD_WR_OFS_DATA   0x2e
#define CMD_SET_FILE_NAME 0x2f
#define CMD_DISK_CONNECT  0x30
#define CMD_DISK_MOUNT    0x31
#define CMD_FILE_OPEN     0x32
#define CMD_FILE_ENUM_GO  0x33
#define CMD_FILE_CREATE   0x34
#define CMD_FILE_ERASE    0x35
#define CMD_FILE_CLOSE    0x36
#define CMD_DIR_INFO_READ 0x37
#define CMD_DIR_INFO_SAVE 0x38
#define CMD_BYTE_LOCATE   0x39
#define CMD_BYTE_READ     0x3a
#define CMD_BYTE_RD_GO    0x3b
#define CMD_BYTE_WRITE    0x3c
#define CMD_BYTE_WR_GO    0x3d
#define CMD_DISK_CAPACITY 0x3e
#define CMD_DISK_QUERY    0x3f
#define CMD_DIR_CREATE    0x40
#define CMD_SEC_LOCATE    0x4a
#define CMD_SEC_READ      0x4b
#define CMD_SEC_WRITE     0x4c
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

/* File system errors, as interrupt status */
#define ERR_OPEN_DIR     0x41
#define ERR_MISS_FILE    0x42
#define ERR_FOUND_NAME   0x43
#define ERR_DISK_DISCON  0x82
#define ERR_LARGE_SECTOR 0x84
#define ERR_TYPE_ERROR   0x92
#define ERR_BPB_ERROR    0xa1
#define ERR_DISK_FULL    0xb1
#define ERR_FDT_OVER     0xb2
#define ERR_FILE_CLOSE   0xb4

#define RET_SUCCESS 0x51
#define RET_ABORT   0x5f

/* READ_VAR / WRITE_VAR addresses (CH376INC.H's VAR_*) */
#define VAR_SEC_PER_CLUS  0x38
#define VAR_FILE_DIR_INDEX 0x3b
#define VAR_CLUS_SEC_OFS  0x3c
#define VAR_DISK_ROOT     0x44
#define VAR_DSK_TOTAL_CLUS 0x48
#define VAR_DSK_START_LBA 0x4c
#define VAR_DSK_DAT_START 0x50
#define VAR_LBA_CURRENT   0x58
#define VAR_FAT_DIR_LBA   0x5c
#define VAR_START_CLUSTER 0x60
#define VAR_CURRENT_CLUST 0x64
#define VAR_FILE_SIZE     0x68
#define VAR_CURRENT_OFFSET 0x6c

#define DATE_2004_01_01 0x3021 /* ((2004 - 1980) << 9) | (1 << 5) | 1 */

enum {
    OP_NONE = 0,
    OP_READ,
    OP_WRITE
};

typedef struct fat_t {
    int      type;      /* 0 none, 12, 16, 32 */
    uint32_t start;     /* The volume's first LBA */
    uint32_t total;     /* Its sectors */
    uint32_t spc;
    uint32_t rsvd;
    uint32_t nfats;
    uint32_t fatsz;
    uint32_t root_ents; /* FAT12/16: the fixed root */
    uint32_t root_lba;
    uint32_t data_lba;
    uint32_t nclus;     /* Data clusters: 2 .. nclus + 1 */
    uint32_t root_clus; /* FAT32 */
    uint32_t fsinfo;    /* FAT32 FSInfo LBA, 0 if none */
    int      fsinfo_stale;
    uint32_t hint;      /* Where the next free-cluster search starts */
} fat_t;

typedef struct file_t {
    int      open;
    int      is_dir;
    int      is_root;
    int      has_ent;   /* Not the root: it has a directory entry */
    uint32_t clus;      /* First cluster (0: none yet) */
    uint32_t size;
    uint32_t ofs;
    uint32_t ent_lba;
    int      ent_off;
    uint32_t ci;        /* Cache: cluster index ci is cluster cl */
    uint32_t cl;
    int      cache;
} file_t;

typedef struct ch376_t {
    uint16_t base;
    int      fast;        /* Lo-tech Fast mode */
    uint16_t data_port;   /* Byte data */
    uint16_t cmd_port;

    FILE    *fp;
    int      read_only;
    uint32_t sectors;

    int      busy;        /* Resetting: deaf */
    int      host;        /* In a host mode */
    int      ready;       /* Disk set up: sector commands work */
    int      mounted;     /* A FAT volume found: file commands work */

    uint8_t  cmd;         /* The command whose data phase this is */
    int      in_count;
    uint8_t  in_buf[8];

    uint8_t  out_buf[264]; /* What reads of the data port give */
    int      out_len;
    int      out_pos;

    uint8_t  res_buf[256]; /* The chip's buffer: RD_USB_DATA0 hands it out,
                              WR_OFS_DATA writes into it, DIR_INFO_SAVE
                              stores its first 32 bytes */
    int      res_len;

    uint8_t  int_status;
    int      int_active;
    uint8_t  pending;
    pc_timer_t timer;
    pc_timer_t reset_timer;

    /* Sector transfers (DISK_READ / DISK_WRITE) */
    int      op;
    uint32_t lba;
    int      count;
    int      done;
    int      pos;
    int      wr_len;
    int      wr_got;
    int      words;
    int      bytes;
    uint8_t  sector[512];

    /* File side */
    fat_t    fat;
    file_t   f;
    uint32_t cur_dir;      /* The directory opened last (FAT12/16 root: 0) */
    char     name[72];     /* SET_FILE_NAME */
    int      name_len;
    int      enum_on;
    uint32_t enum_dir;
    uint32_t enum_idx;
    char     enum_prefix[16];
    uint32_t info_lba;     /* The entry DIR_INFO_READ read, for DIR_INFO_SAVE */
    int      info_off;
    int      info_ok;
    uint32_t sec_lba;      /* The directory sector last touched (DIR_INFO_READ 0-15) */
    int      byte_op;      /* 1 BYTE_READ, 2 BYTE_WRITE running */
    uint32_t byte_left;
    int      req_len;      /* WR_REQ_DATA: bytes asked for */
    int      req_got;
    uint8_t  req_buf[256];

    uint8_t  fc_buf[512];  /* One-sector read cache (FAT and directories) */
    uint32_t fc_lba;
    int      fc_ok;
} ch376_t;

/* ---------------------------------------------------------------------- */
/* Interrupts and the image                                                */

static void
ch376_raise_later(ch376_t *dev, uint8_t status, double us)
{
    dev->pending = status;
    timer_on_auto(&dev->timer, us);
}

static void
ch376_timer(void *priv)
{
    ch376_t *dev = (ch376_t *) priv;

    dev->int_status = dev->pending;
    dev->int_active = 1;
    ch376_log("CH376: INT %02X\n", dev->int_status);
}

static void
ch376_reset_done(void *priv)
{
    ch376_t *dev = (ch376_t *) priv;

    dev->busy = 0;
    ch376_log("CH376: reset done\n");
}

static void
ch376_out(ch376_t *dev, const uint8_t *p, int len)
{
    if (len > (int) sizeof(dev->out_buf))
        len = sizeof(dev->out_buf);
    memcpy(dev->out_buf, p, len);
    dev->out_len = len;
    dev->out_pos = 0;
}

static void
ch376_out1(ch376_t *dev, uint8_t val)
{
    ch376_out(dev, &val, 1);
}

static void
ch376_res32(ch376_t *dev, uint32_t v)
{
    dev->res_buf[0] = v;
    dev->res_buf[1] = v >> 8;
    dev->res_buf[2] = v >> 16;
    dev->res_buf[3] = v >> 24;
    dev->res_len    = 4;
}

static int
ch376_seek(ch376_t *dev, uint32_t lba)
{
#ifdef _WIN32
    return _fseeki64(dev->fp, (int64_t) lba * 512, SEEK_SET);
#else
    return fseeko64(dev->fp, (off64_t) lba * 512, SEEK_SET);
#endif
}

static int
img_rd(ch376_t *dev, uint32_t lba, uint8_t *buf)
{
    if (!dev->fp || lba >= dev->sectors)
        return 0;
    if (dev->fc_ok && dev->fc_lba == lba) {
        memcpy(buf, dev->fc_buf, 512);
        return 1;
    }
    if (ch376_seek(dev, lba) || fread(buf, 1, 512, dev->fp) != 512) {
        ch376_log("CH376: read error at LBA %u\n", lba);
        return 0;
    }
    memcpy(dev->fc_buf, buf, 512);
    dev->fc_lba = lba;
    dev->fc_ok  = 1;
    return 1;
}

static int
img_wr(ch376_t *dev, uint32_t lba, const uint8_t *buf)
{
    if (!dev->fp || dev->read_only || lba >= dev->sectors)
        return 0;
    if (ch376_seek(dev, lba) || fwrite(buf, 1, 512, dev->fp) != 512) {
        ch376_log("CH376: write error at LBA %u\n", lba);
        return 0;
    }
    fflush(dev->fp);
    if (dev->fc_ok && dev->fc_lba == lba)
        memcpy(dev->fc_buf, buf, 512);
    return 1;
}

static uint16_t
le16(const uint8_t *p)
{
    return p[0] | (p[1] << 8);
}

static uint32_t
le32(const uint8_t *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t) p[3] << 24);
}

static void
put16(uint8_t *p, uint16_t v)
{
    p[0] = v;
    p[1] = v >> 8;
}

static void
put32(uint8_t *p, uint32_t v)
{
    p[0] = v;
    p[1] = v >> 8;
    p[2] = v >> 16;
    p[3] = v >> 24;
}

/* ---------------------------------------------------------------------- */
/* FAT                                                                     */

static uint32_t
fat_root(ch376_t *dev)
{
    return (dev->fat.type == 32) ? dev->fat.root_clus : 0;
}

static uint32_t
clus_lba(ch376_t *dev, uint32_t cl)
{
    return dev->fat.data_lba + (cl - 2) * dev->fat.spc;
}

static int
fat_byte(ch376_t *dev, int copy, uint32_t off, int set, uint8_t val, uint8_t *got)
{
    uint8_t  buf[512];
    uint32_t lba = dev->fat.start + dev->fat.rsvd + copy * dev->fat.fatsz + off / 512;

    if (!img_rd(dev, lba, buf))
        return 0;
    if (!set) {
        *got = buf[off % 512];
        return 1;
    }
    buf[off % 512] = val;
    return img_wr(dev, lba, buf);
}

static uint32_t
fat_get(ch376_t *dev, uint32_t cl)
{
    uint8_t  b[4] = { 0 };
    uint32_t off;
    int      i;

    switch (dev->fat.type) {
        case 12:
            off = cl + cl / 2;
            fat_byte(dev, 0, off, 0, 0, &b[0]);
            fat_byte(dev, 0, off + 1, 0, 0, &b[1]);
            return (cl & 1) ? (le16(b) >> 4) : (le16(b) & 0xfff);
        case 16:
            off = cl * 2;
            for (i = 0; i < 2; i++)
                fat_byte(dev, 0, off + i, 0, 0, &b[i]);
            return le16(b);
        default:
            off = cl * 4;
            for (i = 0; i < 4; i++)
                fat_byte(dev, 0, off + i, 0, 0, &b[i]);
            return le32(b) & 0x0fffffff;
    }
}

static void
fat_mark_fsinfo(ch376_t *dev)
{
    uint8_t buf[512];

    /* Free count and next free unknown: Windows and DOS then count again */
    if (dev->fat.fsinfo && !dev->fat.fsinfo_stale && img_rd(dev, dev->fat.fsinfo, buf) &&
        le32(buf) == 0x41615252 && le32(buf + 484) == 0x61417272) {
        put32(buf + 488, 0xffffffff);
        put32(buf + 492, 0xffffffff);
        img_wr(dev, dev->fat.fsinfo, buf);
    }
    dev->fat.fsinfo_stale = 1;
}

static int
fat_set(ch376_t *dev, uint32_t cl, uint32_t v)
{
    uint32_t off;
    uint8_t  b0;
    uint8_t  b1;
    int      c;
    int      i;

    fat_mark_fsinfo(dev);
    for (c = 0; c < (int) dev->fat.nfats; c++) {
        switch (dev->fat.type) {
            case 12:
                off = cl + cl / 2;
                if (!fat_byte(dev, c, off, 0, 0, &b0) || !fat_byte(dev, c, off + 1, 0, 0, &b1))
                    return 0;
                if (cl & 1) {
                    b0 = (b0 & 0x0f) | ((v << 4) & 0xf0);
                    b1 = v >> 4;
                } else {
                    b0 = v;
                    b1 = (b1 & 0xf0) | ((v >> 8) & 0x0f);
                }
                if (!fat_byte(dev, c, off, 1, b0, NULL) || !fat_byte(dev, c, off + 1, 1, b1, NULL))
                    return 0;
                break;
            case 16:
                off = cl * 2;
                for (i = 0; i < 2; i++)
                    if (!fat_byte(dev, c, off + i, 1, (v >> (8 * i)) & 0xff, NULL))
                        return 0;
                break;
            default:
                off = cl * 4;
                if (!fat_byte(dev, c, off + 3, 0, 0, &b0))
                    return 0;
                v = (v & 0x0fffffff) | ((uint32_t) (b0 & 0xf0) << 24);
                for (i = 0; i < 4; i++)
                    if (!fat_byte(dev, c, off + i, 1, (v >> (8 * i)) & 0xff, NULL))
                        return 0;
                break;
        }
    }
    return 1;
}

static uint32_t
fat_eoc(ch376_t *dev)
{
    return (dev->fat.type == 12) ? 0xfff : (dev->fat.type == 16) ? 0xffff : 0x0fffffff;
}

/* The chain ends here: end of chain, free, bad or out of range */
static int
fat_end(ch376_t *dev, uint32_t v)
{
    return (v < 2) || (v > dev->fat.nclus + 1);
}

static uint32_t
fat_alloc(ch376_t *dev, uint32_t prev, int zero)
{
    uint8_t  z[512];
    uint32_t n = dev->fat.nclus;
    uint32_t i;
    uint32_t c;
    uint32_t s;

    if (dev->fat.hint < 2 || dev->fat.hint > n + 1)
        dev->fat.hint = 2;
    for (i = 0; i < n; i++) {
        c = dev->fat.hint + i;
        if (c > n + 1)
            c -= n;
        if (fat_get(dev, c) != 0)
            continue;
        if (!fat_set(dev, c, fat_eoc(dev)))
            return 0;
        if (prev && !fat_set(dev, prev, c))
            return 0;
        if (zero) {
            memset(z, 0, sizeof(z));
            for (s = 0; s < dev->fat.spc; s++)
                img_wr(dev, clus_lba(dev, c) + s, z);
        }
        dev->fat.hint = c + 1;
        return c;
    }
    return 0;
}

static void
fat_free_chain(ch376_t *dev, uint32_t cl)
{
    uint32_t nx;
    uint32_t guard = dev->fat.nclus + 2;

    while (!fat_end(dev, cl) && guard--) {
        nx = fat_get(dev, cl);
        fat_set(dev, cl, 0);
        cl = nx;
    }
}

static uint32_t
fat_free_count(ch376_t *dev)
{
    uint32_t c;
    uint32_t n = 0;

    for (c = 2; c < dev->fat.nclus + 2; c++)
        if (fat_get(dev, c) == 0)
            n++;
    return n;
}

static int
bpb_ok(const uint8_t *b)
{
    int spc = b[13];

    return (b[0] == 0xeb || b[0] == 0xe9) && le16(b + 11) == 512 && spc && !(spc & (spc - 1)) &&
           le16(b + 14) && b[16] && (le16(b + 19) || le32(b + 32)) && (le16(b + 22) || le32(b + 36));
}

static int
fat_part_type(uint8_t t)
{
    switch (t) {
        case 0x01: case 0x04: case 0x06: case 0x0b: case 0x0c: case 0x0e:
        case 0x11: case 0x14: case 0x16: case 0x1b: case 0x1c: case 0x1e:
            return 1;
        default:
            return 0;
    }
}

/* Finds the FAT volume. Returns INT_SUCCESS or an ERR_ code. */
static uint8_t
fat_mount(ch376_t *dev)
{
    uint8_t  b[512];
    uint32_t start = 0;
    uint32_t data_rel;
    int      i;
    int      parts = 0;
    fat_t   *f = &dev->fat;

    memset(f, 0, sizeof(fat_t));
    dev->fc_ok = 0;
    if (!img_rd(dev, 0, b))
        return INT_DISK_ERR;
    if (le16(b + 11) != 512 && (b[0] == 0xeb || b[0] == 0xe9) && b[510] == 0x55)
        return ERR_LARGE_SECTOR;
    if (!bpb_ok(b)) {
        if (b[510] != 0x55 || b[511] != 0xaa)
            return ERR_BPB_ERROR;
        for (i = 0; i < 4; i++) {
            const uint8_t *e = b + 446 + 16 * i;

            if (!e[4])
                continue;
            parts++;
            if (fat_part_type(e[4]) && le32(e + 8)) {
                start = le32(e + 8);
                break;
            }
        }
        if (i == 4)
            return parts ? ERR_TYPE_ERROR : ERR_BPB_ERROR;
        if (!img_rd(dev, start, b))
            return INT_DISK_ERR;
        if (le16(b + 11) != 512)
            return ERR_LARGE_SECTOR;
        if (!bpb_ok(b))
            return ERR_BPB_ERROR;
    }

    f->start     = start;
    f->spc       = b[13];
    f->rsvd      = le16(b + 14);
    f->nfats     = b[16];
    f->root_ents = le16(b + 17);
    f->total     = le16(b + 19) ? le16(b + 19) : le32(b + 32);
    f->fatsz     = le16(b + 22) ? le16(b + 22) : le32(b + 36);
    f->root_lba  = start + f->rsvd + f->nfats * f->fatsz;
    data_rel     = f->rsvd + f->nfats * f->fatsz + (f->root_ents * 32 + 511) / 512;
    if (f->total <= data_rel)
        return ERR_BPB_ERROR;
    f->data_lba = start + data_rel;
    f->nclus    = (f->total - data_rel) / f->spc;
    if (f->nclus < 4085)
        f->type = 12;
    else if (f->nclus < 65525)
        f->type = 16;
    else {
        f->type      = 32;
        f->root_clus = le32(b + 44);
        if (le16(b + 48) && le16(b + 48) < f->rsvd)
            f->fsinfo = start + le16(b + 48);
    }
    f->hint = 2;
    ch376_log("CH376: FAT%d volume at LBA %u, %u sectors, %u clusters of %u sectors\n",
              f->type, f->start, f->total, f->nclus, f->spc);
    return INT_SUCCESS;
}

/* ---------------------------------------------------------------------- */
/* Directories                                                             */

/* Where entry idx of a directory is. 1: found; 0: past its end;
   -1: no cluster left to extend it. */
static int
dir_pos(ch376_t *dev, uint32_t dir, uint32_t idx, int alloc, uint32_t *lba, int *off)
{
    uint32_t epc;
    uint32_t cl;
    uint32_t nx;
    uint32_t i;

    if (dir == 0 && dev->fat.type != 32) {
        if (idx >= dev->fat.root_ents)
            return 0;
        *lba = dev->fat.root_lba + idx / 16;
        *off = (idx % 16) * 32;
        return 1;
    }
    if (dir == 0)
        dir = dev->fat.root_clus;
    epc = dev->fat.spc * 16;
    cl  = dir;
    for (i = 0; i < idx / epc; i++) {
        nx = fat_get(dev, cl);
        if (fat_end(dev, nx)) {
            if (!alloc)
                return 0;
            nx = fat_alloc(dev, cl, 1);
            if (!nx)
                return -1;
        }
        cl = nx;
    }
    *lba = clus_lba(dev, cl) + (idx % epc) / 16;
    *off = (idx % 16) * 32;
    return 1;
}

static int
ent_rd(ch376_t *dev, uint32_t lba, int off, uint8_t *ent)
{
    uint8_t buf[512];

    if (!img_rd(dev, lba, buf))
        return 0;
    memcpy(ent, buf + off, 32);
    dev->sec_lba = lba;
    return 1;
}

static int
ent_wr(ch376_t *dev, uint32_t lba, int off, const uint8_t *ent)
{
    uint8_t buf[512];

    if (!img_rd(dev, lba, buf))
        return 0;
    memcpy(buf + off, ent, 32);
    return img_wr(dev, lba, buf);
}

static uint32_t
ent_clus(ch376_t *dev, const uint8_t *ent)
{
    uint32_t c = le16(ent + 26);

    if (dev->fat.type == 32)
        c |= (uint32_t) le16(ent + 20) << 16;
    return c;
}

static void
ent_set_clus(ch376_t *dev, uint8_t *ent, uint32_t c)
{
    put16(ent + 26, c & 0xffff);
    put16(ent + 20, (dev->fat.type == 32) ? (c >> 16) : 0);
}

/* A directory's cluster as stored ("..", 0) to the one this model uses */
static uint32_t
dir_of(ch376_t *dev, uint32_t c)
{
    return (c == 0 || (dev->fat.type == 32 && c == dev->fat.root_clus)) ? fat_root(dev) : c;
}

/* Skips free, deleted, long-name and volume-label entries */
static int
ent_visible(const uint8_t *ent)
{
    return ent[0] != 0 && ent[0] != 0xe5 && (ent[11] & 0x0f) != 0x0f && !(ent[11] & 0x08);
}

static int
dir_find(ch376_t *dev, uint32_t dir, const uint8_t *n11, uint32_t *lba, int *off, uint8_t *ent)
{
    uint32_t idx;
    int      r;

    for (idx = 0;; idx++) {
        r = dir_pos(dev, dir, idx, 0, lba, off);
        if (r <= 0 || !ent_rd(dev, *lba, *off, ent) || ent[0] == 0)
            return 0;
        if (ent_visible(ent) && !memcmp(ent, n11, 11))
            return 1;
    }
}

/* A free entry, extending the directory if need be. INT_SUCCESS or an error. */
static uint8_t
dir_slot(ch376_t *dev, uint32_t dir, uint32_t *lba, int *off)
{
    uint8_t  ent[32];
    uint32_t idx;
    int      r;

    for (idx = 0;; idx++) {
        r = dir_pos(dev, dir, idx, 1, lba, off);
        if (r == 0)
            return ERR_FDT_OVER;
        if (r < 0)
            return ERR_DISK_FULL;
        if (!ent_rd(dev, *lba, *off, ent))
            return INT_DISK_ERR;
        if (ent[0] == 0 || ent[0] == 0xe5)
            return INT_SUCCESS;
    }
}

/* "NAME.EXT" (or "." / "..") to the 11-byte entry form */
static int
name_83(const char *s, uint8_t *n11)
{
    int i = 0;
    int j;

    memset(n11, ' ', 11);
    if (!strcmp(s, ".") || !strcmp(s, "..")) {
        memcpy(n11, s, strlen(s));
        return 1;
    }
    while (*s && *s != '.') {
        if (i == 8 || *s == ' ' || *s == '/' || *s == '\\' || *s == '*' || *s == '?')
            return 0;
        n11[i++] = *s++;
    }
    if (!i)
        return 0;
    if (*s == '.') {
        s++;
        for (j = 0; *s; j++) {
            if (j == 3 || *s == '.' || *s == ' ' || *s == '/' || *s == '\\' || *s == '*' || *s == '?')
                return 0;
            n11[8 + j] = *s++;
        }
    }
    if (n11[0] == 0xe5)
        n11[0] = 0x05;
    return 1;
}

static void
name_show(const uint8_t *ent, char *out)
{
    int i;
    int n = 0;

    for (i = 0; i < 8 && ent[i] != ' '; i++)
        out[n++] = (i == 0 && ent[0] == 0x05) ? 0xe5 : ent[i];
    if (ent[8] != ' ') {
        out[n++] = '.';
        for (i = 8; i < 11 && ent[i] != ' '; i++)
            out[n++] = ent[i];
    }
    out[n] = 0;
}

/* SET_FILE_NAME's string: the directory it names and the last part. */
static int
name_split(ch376_t *dev, uint32_t *dir, const char **last)
{
    const char *p = dev->name;

    if (*p == '/' || *p == '\\') {
        *dir = fat_root(dev);
        dev->cur_dir = *dir;
        p++;
    } else
        *dir = dev->cur_dir;
    if (strchr(p, '/') || strchr(p, '\\')) {
        ch376_log("CH376: \"%s\": more than one level in one name; open each level\n", dev->name);
        return 0;
    }
    *last = p;
    return 1;
}

/* ---------------------------------------------------------------------- */
/* The open file                                                           */

static void
file_close(ch376_t *dev, int update)
{
    uint8_t ent[32];

    if (dev->f.open && update && dev->f.has_ent && !dev->f.is_dir &&
        ent_rd(dev, dev->f.ent_lba, dev->f.ent_off, ent)) {
        put32(ent + 28, dev->f.size);
        ent_wr(dev, dev->f.ent_lba, dev->f.ent_off, ent);
    }
    memset(&dev->f, 0, sizeof(file_t));
    dev->byte_op = 0;
}

static void
file_open_ent(ch376_t *dev, const uint8_t *ent, uint32_t lba, int off)
{
    memset(&dev->f, 0, sizeof(file_t));
    dev->f.open    = 1;
    dev->f.has_ent = 1;
    dev->f.is_dir  = !!(ent[11] & 0x10);
    dev->f.clus    = ent_clus(dev, ent);
    dev->f.size    = dev->f.is_dir ? 0 : le32(ent + 28);
    dev->f.ent_lba = lba;
    dev->f.ent_off = off;
}

/* The LBA holding byte ofs of the open file. 1: there; 0: past its
   clusters; -1: disk full (alloc). */
static int
file_lba(ch376_t *dev, uint32_t ofs, int alloc, uint32_t *lba)
{
    file_t  *f  = &dev->f;
    uint32_t cb = dev->fat.spc * 512;
    uint32_t ci = ofs / cb;
    uint32_t cur;
    uint32_t cl;
    uint32_t nx;
    uint8_t  ent[32];

    if (f->is_root && dev->fat.type != 32) {
        if (ofs >= dev->fat.root_ents * 32)
            return 0;
        *lba = dev->fat.root_lba + ofs / 512;
        return 1;
    }
    if (f->clus == 0) {
        if (!alloc)
            return 0;
        cl = fat_alloc(dev, 0, f->is_dir);
        if (!cl)
            return -1;
        f->clus = cl;
        if (f->has_ent && ent_rd(dev, f->ent_lba, f->ent_off, ent)) {
            ent_set_clus(dev, ent, cl);
            ent_wr(dev, f->ent_lba, f->ent_off, ent);
        }
        f->cache = 0;
    }
    if (f->cache && ci >= f->ci) {
        cur = f->ci;
        cl  = f->cl;
    } else {
        cur = 0;
        cl  = f->clus;
    }
    while (cur < ci) {
        nx = fat_get(dev, cl);
        if (fat_end(dev, nx)) {
            if (!alloc)
                return 0;
            nx = fat_alloc(dev, cl, f->is_dir);
            if (!nx)
                return -1;
        }
        cl = nx;
        cur++;
    }
    f->ci    = ci;
    f->cl    = cl;
    f->cache = 1;
    *lba     = clus_lba(dev, cl) + (ofs % cb) / 512;
    return 1;
}

/* ---------------------------------------------------------------------- */
/* Sector transfers (DISK_READ / DISK_WRITE)                               */

static void
ch376_end_op(ch376_t *dev, uint8_t status, double us)
{
    ch376_log("CH376: %s LBA %u, %d of %d sectors, INT %02X; data as %d words, %d bytes\n",
              (dev->op == OP_READ) ? "read" : "write", dev->lba - dev->done,
              dev->done, dev->count, status, dev->words, dev->bytes);
    dev->op = OP_NONE;
    ch376_raise_later(dev, status, us);
}

static void
ch376_read_block(ch376_t *dev)
{
    memcpy(dev->res_buf, dev->sector + dev->pos, 64);
    dev->res_len = 64;
    ch376_raise_later(dev, INT_DISK_READ, (dev->pos == 0) ? 500.0 : 60.0);
}

static void
ch376_start_transfer(ch376_t *dev, int write)
{
    dev->lba   = le32(dev->in_buf);
    dev->count = dev->in_buf[4] ? dev->in_buf[4] : 256;
    dev->done  = 0;
    dev->pos   = 0;
    dev->op    = write ? OP_WRITE : OP_READ;
    dev->words = dev->bytes = 0;

    if (!dev->fp || !dev->host) {
        ch376_end_op(dev, INT_DISCONNECT, 100.0);
        return;
    }
    if (!dev->ready || ((uint64_t) dev->lba + dev->count > dev->sectors) || (write && dev->read_only)) {
        ch376_end_op(dev, INT_DISK_ERR, 500.0);
        return;
    }
    if (write) {
        dev->wr_len = dev->wr_got = 0;
        ch376_raise_later(dev, INT_DISK_WRITE, 500.0);
    } else if (!img_rd(dev, dev->lba, dev->sector))
        ch376_end_op(dev, INT_DISK_ERR, 500.0);
    else
        ch376_read_block(dev);
}

static void
ch376_rd_go(ch376_t *dev)
{
    if (dev->op != OP_READ)
        return;
    dev->pos += 64;
    if (dev->pos < 512) {
        ch376_read_block(dev);
        return;
    }
    dev->pos = 0;
    dev->done++;
    dev->lba++;
    if (dev->done == dev->count)
        ch376_end_op(dev, INT_SUCCESS, 60.0);
    else if (!img_rd(dev, dev->lba, dev->sector))
        ch376_end_op(dev, INT_DISK_ERR, 60.0);
    else
        ch376_read_block(dev);
}

static void
ch376_wr_go(ch376_t *dev)
{
    if (dev->op != OP_WRITE)
        return;
    if (dev->wr_got != 64)
        ch376_log("CH376: WR_GO after %d of 64 bytes\n", dev->wr_got);
    dev->pos += 64;
    dev->wr_len = dev->wr_got = 0;
    if (dev->pos < 512) {
        ch376_raise_later(dev, INT_DISK_WRITE, 60.0);
        return;
    }
    dev->pos = 0;
    if (!img_wr(dev, dev->lba, dev->sector)) {
        ch376_end_op(dev, INT_DISK_ERR, 60.0);
        return;
    }
    dev->done++;
    dev->lba++;
    if (dev->done == dev->count)
        ch376_end_op(dev, INT_SUCCESS, 500.0);
    else
        ch376_raise_later(dev, INT_DISK_WRITE, 500.0);
}

static void
ch376_inquiry(ch376_t *dev)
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

static int
ch376_disk_there(ch376_t *dev)
{
    if (!dev->host || !dev->fp) {
        ch376_raise_later(dev, INT_DISCONNECT, 1000.0);
        return 0;
    }
    return 1;
}

/* File commands need a mounted volume */
static int
ch376_fs_there(ch376_t *dev)
{
    if (!dev->host || !dev->fp || !dev->mounted) {
        ch376_raise_later(dev, ERR_DISK_DISCON, 1000.0);
        return 0;
    }
    return 1;
}

/* ---------------------------------------------------------------------- */
/* File commands                                                           */

static void
fs_done(ch376_t *dev, const char *what, uint8_t status)
{
    ch376_log("CH376: %s \"%s\": %02X\n", what, dev->name, status);
    ch376_raise_later(dev, status, 1000.0);
}

static void
fs_enum_next(ch376_t *dev)
{
    uint8_t  ent[32];
    uint32_t lba;
    int      off;
    char     shown[16];
    size_t   pl = strlen(dev->enum_prefix);

    for (;; dev->enum_idx++) {
        if (dir_pos(dev, dev->enum_dir, dev->enum_idx, 0, &lba, &off) <= 0 ||
            !ent_rd(dev, lba, off, ent) || ent[0] == 0)
            break;
        if (!ent_visible(ent))
            continue;
        name_show(ent, shown);
        if (strncmp(shown, dev->enum_prefix, pl))
            continue;
        dev->enum_idx++;
        memcpy(dev->res_buf, ent, 32);
        dev->res_len  = 32;
        dev->info_lba = lba;
        dev->info_off = off;
        dev->info_ok  = 1;
        ch376_log("CH376: enumerate \"%s\": %s\n", dev->name, shown);
        ch376_raise_later(dev, INT_DISK_READ, 1000.0);
        return;
    }
    dev->enum_on = 0;
    fs_done(dev, "enumeration ends", ERR_MISS_FILE);
}

static void
fs_open(ch376_t *dev)
{
    uint8_t     n11[11];
    uint8_t     ent[32];
    uint32_t    dir;
    uint32_t    lba;
    int         off;
    const char *last;
    size_t      l;

    if (!ch376_fs_there(dev))
        return;
    dev->enum_on = 0;
    file_close(dev, 0);
    if (!name_split(dev, &dir, &last)) {
        fs_done(dev, "FILE_OPEN", ERR_MISS_FILE);
        return;
    }
    if (!*last) {
        if (last == dev->name) {         /* "": open nothing */
            fs_done(dev, "FILE_OPEN", ERR_MISS_FILE);
            return;
        }
        memset(&dev->f, 0, sizeof(file_t));
        dev->f.open    = 1;
        dev->f.is_dir  = 1;
        dev->f.is_root = 1;
        dev->f.clus    = fat_root(dev);
        fs_done(dev, "FILE_OPEN (root)", ERR_OPEN_DIR);
        return;
    }
    l = strlen(last);
    if (last[l - 1] == '*') {
        if (l - 1 >= sizeof(dev->enum_prefix)) {
            fs_done(dev, "FILE_OPEN", ERR_MISS_FILE);
            return;
        }
        memcpy(dev->enum_prefix, last, l - 1);
        dev->enum_prefix[l - 1] = 0;
        dev->enum_on  = 1;
        dev->enum_dir = dir;
        dev->enum_idx = 0;
        fs_enum_next(dev);
        return;
    }
    if (!name_83(last, n11)) {
        ch376_log("CH376: \"%s\" isn't an 8.3 name\n", dev->name);
        fs_done(dev, "FILE_OPEN", ERR_MISS_FILE);
        return;
    }
    if (!dir_find(dev, dir, n11, &lba, &off, ent)) {
        fs_done(dev, "FILE_OPEN", ERR_MISS_FILE);
        return;
    }
    file_open_ent(dev, ent, lba, off);
    if (dev->f.is_dir) {
        dev->f.clus  = dir_of(dev, dev->f.clus);
        dev->cur_dir = dev->f.clus;
        if (dev->f.clus == fat_root(dev)) {
            dev->f.is_root = 1;
            dev->f.has_ent = 0;
        }
        fs_done(dev, "FILE_OPEN (directory)", ERR_OPEN_DIR);
    } else
        fs_done(dev, "FILE_OPEN", INT_SUCCESS);
}

static void
ent_new(ch376_t *dev, uint8_t *ent, const uint8_t *n11, uint8_t attr, uint32_t clus)
{
    memset(ent, 0, 32);
    memcpy(ent, n11, 11);
    ent[11] = attr;
    put16(ent + 16, DATE_2004_01_01); /* Created */
    put16(ent + 18, DATE_2004_01_01); /* Accessed */
    put16(ent + 24, DATE_2004_01_01); /* Written */
    ent_set_clus(dev, ent, clus);
}

static void
fs_create(ch376_t *dev, int is_dir)
{
    const char *what = is_dir ? "DIR_CREATE" : "FILE_CREATE";
    uint8_t     n11[11];
    uint8_t     ent[32];
    uint8_t     sub[32];
    uint32_t    dir;
    uint32_t    lba;
    uint32_t    cl;
    int         off;
    uint8_t     st;
    const char *last;

    if (!ch376_fs_there(dev))
        return;
    dev->enum_on = 0;
    file_close(dev, 0);
    if (!name_split(dev, &dir, &last) || !name_83(last, n11) || n11[0] == '.') {
        fs_done(dev, what, ERR_MISS_FILE);
        return;
    }
    if (dev->read_only) {
        fs_done(dev, what, INT_DISK_ERR);
        return;
    }

    if (dir_find(dev, dir, n11, &lba, &off, ent)) {
        if (is_dir) {
            if (!(ent[11] & 0x10)) {
                fs_done(dev, what, ERR_FOUND_NAME);
                return;
            }
            file_open_ent(dev, ent, lba, off);   /* Open it as it is */
            dev->f.clus  = dir_of(dev, dev->f.clus);
            dev->cur_dir = dev->f.clus;
            fs_done(dev, "DIR_CREATE (exists, opened)", INT_SUCCESS);
            return;
        }
        if (ent[11] & 0x10) {
            fs_done(dev, what, ERR_FOUND_NAME);
            return;
        }
        fat_free_chain(dev, ent_clus(dev, ent)); /* An existing file starts again empty */
        ent_set_clus(dev, ent, 0);
        put32(ent + 28, 0);
        ent_wr(dev, lba, off, ent);
        file_open_ent(dev, ent, lba, off);
        fs_done(dev, "FILE_CREATE (existed, emptied)", INT_SUCCESS);
        return;
    }

    st = dir_slot(dev, dir, &lba, &off);
    if (st != INT_SUCCESS) {
        fs_done(dev, what, st);
        return;
    }
    cl = 0;
    if (is_dir) {
        cl = fat_alloc(dev, 0, 1);
        if (!cl) {
            fs_done(dev, what, ERR_DISK_FULL);
            return;
        }
        ent_new(dev, sub, (const uint8_t *) ".          ", 0x10, cl);
        ent_wr(dev, clus_lba(dev, cl), 0, sub);
        ent_new(dev, sub, (const uint8_t *) "..         ", 0x10, (dir == fat_root(dev)) ? 0 : dir);
        ent_wr(dev, clus_lba(dev, cl), 32, sub);
    }
    ent_new(dev, ent, n11, is_dir ? 0x10 : 0x20, cl);
    ent_wr(dev, lba, off, ent);
    file_open_ent(dev, ent, lba, off);
    if (is_dir)
        dev->cur_dir = cl;
    fs_done(dev, what, INT_SUCCESS);
}

static void
fs_erase(ch376_t *dev)
{
    uint8_t     n11[11];
    uint8_t     ent[32];
    uint32_t    dir;
    uint32_t    lba;
    uint32_t    cl;
    int         off;
    const char *last;

    if (!ch376_fs_there(dev))
        return;
    dev->enum_on = 0;
    if (dev->f.open && dev->f.has_ent) {
        /* The open file goes, whatever the name says */
        lba = dev->f.ent_lba;
        off = dev->f.ent_off;
        file_close(dev, 0);
    } else {
        file_close(dev, 0);
        if (!name_split(dev, &dir, &last) || !name_83(last, n11) || n11[0] == '.' ||
            !dir_find(dev, dir, n11, &lba, &off, ent)) {
            fs_done(dev, "FILE_ERASE", ERR_MISS_FILE);
            return;
        }
    }
    if (!ent_rd(dev, lba, off, ent)) {
        fs_done(dev, "FILE_ERASE", INT_DISK_ERR);
        return;
    }
    cl = ent_clus(dev, ent);
    if ((ent[11] & 0x10) && dir_of(dev, cl) == dev->cur_dir)
        dev->cur_dir = fat_root(dev);
    if (ent[11] & 0x10)
        ch376_log("CH376: erasing a directory; anything in it is lost\n");
    fat_free_chain(dev, cl);
    ent[0] = 0xe5;
    ent_wr(dev, lba, off, ent);
    fs_done(dev, "FILE_ERASE", INT_SUCCESS);
}

/* One BYTE_READ block, or the end */
static void
fs_byte_read_step(ch376_t *dev)
{
    uint8_t  buf[512];
    uint32_t lba;
    uint32_t n;
    file_t  *f = &dev->f;

    n = dev->byte_left;
    if (n > f->size - f->ofs)
        n = f->size - f->ofs;
    if (n > 512 - f->ofs % 512)
        n = 512 - f->ofs % 512;
    if (n > 255)
        n = 255;
    if (!n || f->ofs >= f->size) {
        dev->byte_op = 0;
        ch376_raise_later(dev, INT_SUCCESS, 100.0);
        return;
    }
    if (file_lba(dev, f->ofs, 0, &lba) != 1 || !img_rd(dev, lba, buf)) {
        dev->byte_op = 0;
        ch376_raise_later(dev, INT_DISK_ERR, 100.0);
        return;
    }
    memcpy(dev->res_buf, buf + f->ofs % 512, n);
    dev->res_len = n;
    f->ofs += n;
    dev->byte_left -= n;
    ch376_raise_later(dev, INT_DISK_READ, (f->ofs % 512 == n) ? 500.0 : 100.0);
}

/* BYTE_WRITE asks for the next block, or ends */
static void
fs_byte_write_step(ch376_t *dev)
{
    dev->req_len = dev->req_got = 0;
    if (!dev->byte_left) {
        dev->byte_op = 0;
        ch376_raise_later(dev, INT_SUCCESS, 100.0);
        return;
    }
    ch376_raise_later(dev, INT_DISK_WRITE, 100.0);
}

/* BYTE_WR_GO: the block WR_REQ_DATA took goes to the file */
static void
fs_byte_write_commit(ch376_t *dev)
{
    uint8_t  buf[512];
    uint32_t lba;
    int      r;
    file_t  *f = &dev->f;

    if (dev->req_got) {
        r = file_lba(dev, f->ofs, 1, &lba);
        if (r != 1) {
            dev->byte_op = 0;
            ch376_log("CH376: BYTE_WRITE at %u: disk full\n", f->ofs);
            ch376_raise_later(dev, (r < 0) ? ERR_DISK_FULL : INT_DISK_ERR, 100.0);
            return;
        }
        if (!img_rd(dev, lba, buf)) {
            dev->byte_op = 0;
            ch376_raise_later(dev, INT_DISK_ERR, 100.0);
            return;
        }
        memcpy(buf + f->ofs % 512, dev->req_buf, dev->req_got);
        if (!img_wr(dev, lba, buf)) {
            dev->byte_op = 0;
            ch376_raise_later(dev, INT_DISK_ERR, 100.0);
            return;
        }
        f->ofs += dev->req_got;
        if (f->ofs > f->size)
            f->size = f->ofs;
        dev->byte_left -= dev->req_got;
    }
    fs_byte_write_step(dev);
}

static uint32_t
fs_cur_lba(ch376_t *dev)
{
    uint32_t lba;

    if (!dev->f.open || dev->f.ofs >= dev->f.size || file_lba(dev, dev->f.ofs, 0, &lba) != 1)
        return 0xffffffff;
    return lba;
}

static void
fs_sec_rw(ch376_t *dev, int write, uint32_t want)
{
    file_t  *f = &dev->f;
    uint32_t sec = f->ofs / 512;
    uint32_t contig;
    uint32_t avail;
    uint32_t k;
    uint32_t lba = 0;
    int      r;

    if (!ch376_fs_there(dev))
        return;
    if (!f->open || f->is_dir) {
        fs_done(dev, write ? "SEC_WRITE" : "SEC_READ", ERR_FILE_CLOSE);
        return;
    }
    f->ofs = sec * 512;
    contig = dev->fat.spc - sec % dev->fat.spc;
    k      = want < contig ? want : contig;
    if (!write) {
        avail = (f->size + 511) / 512;
        avail = (avail > sec) ? avail - sec : 0;
        if (k > avail)
            k = avail;
    }
    if (k) {
        r = file_lba(dev, f->ofs, write, &lba);
        if (r < 0) {
            fs_done(dev, "SEC_WRITE", ERR_DISK_FULL);
            return;
        }
        if (r == 0)
            k = 0;
    }
    put32(dev->res_buf, k);
    put32(dev->res_buf + 4, k ? lba : 0);
    dev->res_len = 8;
    f->ofs += k * 512;
    if (write && f->ofs > f->size)
        f->size = f->ofs;
    if (!write && f->ofs > f->size)
        f->ofs = f->size;
    ch376_log("CH376: %s %u sectors: %u at LBA %u\n", write ? "SEC_WRITE" : "SEC_READ", want, k, lba);
    ch376_raise_later(dev, INT_SUCCESS, 1000.0);
}

static uint32_t
fs_var32(ch376_t *dev, uint8_t a)
{
    uint32_t lba;

    switch (a) {
        case VAR_FILE_SIZE:
            return dev->f.size;
        case VAR_CURRENT_OFFSET:
            return dev->f.ofs;
        case VAR_START_CLUSTER:
            return dev->f.clus;
        case VAR_CURRENT_CLUST:
            return (dev->f.open && file_lba(dev, dev->f.ofs, 0, &lba) == 1) ? dev->f.cl : 0;
        case VAR_DSK_TOTAL_CLUS:
            return dev->fat.nclus;
        case VAR_DSK_START_LBA:
            return dev->fat.start;
        case VAR_DSK_DAT_START:
            return dev->fat.data_lba;
        case VAR_DISK_ROOT:
            return (dev->fat.type == 32) ? dev->fat.root_clus : dev->fat.root_lba;
        case VAR_FAT_DIR_LBA:
            return dev->f.has_ent ? dev->f.ent_lba : 0;
        case VAR_LBA_CURRENT:
            return fs_cur_lba(dev);
        default:
            ch376_log("CH376: READ_VAR32 %02X not modelled: 0\n", a);
            return 0;
    }
}

static uint8_t
fs_var8(ch376_t *dev, uint8_t a)
{
    switch (a) {
        case VAR_SEC_PER_CLUS:
            return dev->fat.spc;
        case VAR_FILE_DIR_INDEX:
            return dev->f.has_ent ? dev->f.ent_off / 32 : 0;
        case VAR_CLUS_SEC_OFS:
            return dev->fat.spc ? (dev->f.ofs / 512) % dev->fat.spc : 0;
        default:
            ch376_log("CH376: READ_VAR8 %02X not modelled: 0\n", a);
            return 0;
    }
}

/* A command's input is complete */
static void
ch376_execute(ch376_t *dev)
{
    uint32_t v;
    file_t  *f = &dev->f;
    uint8_t  ent[32];

    switch (dev->cmd) {
        case CMD_CHECK_EXIST:
            ch376_out1(dev, ~dev->in_buf[0]);
            break;

        case CMD_SET_USB_MODE:
            v         = dev->in_buf[0];
            dev->host = (v >= 4) && (v <= 7);
            dev->ready = dev->mounted = 0;
            file_close(dev, 0);
            ch376_log("CH376: USB mode %02X\n", v);
            ch376_out1(dev, (v <= 7) ? RET_SUCCESS : RET_ABORT);
            if ((v == 5 || v == 6) && dev->fp)
                ch376_raise_later(dev, INT_CONNECT, 10000.0);
            break;

        case CMD_READ_VAR8:
            ch376_out1(dev, fs_var8(dev, dev->in_buf[0]));
            break;

        case CMD_WRITE_VAR8:
            ch376_log("CH376: WRITE_VAR8 %02X = %02X ignored\n", dev->in_buf[0], dev->in_buf[1]);
            break;

        case CMD_READ_VAR32:
            v = fs_var32(dev, dev->in_buf[0]);
            put32(dev->in_buf + 4, v);
            ch376_out(dev, dev->in_buf + 4, 4);
            break;

        case CMD_WRITE_VAR32:
            v = le32(dev->in_buf + 1);
            if (dev->in_buf[0] == VAR_FILE_SIZE && f->open && !f->is_dir) {
                f->size = v;
                ch376_log("CH376: file size set to %u\n", v);
            } else if (dev->in_buf[0] == VAR_CURRENT_OFFSET && f->open)
                f->ofs = (v > f->size) ? f->size : v;
            else
                ch376_log("CH376: WRITE_VAR32 %02X = %08X ignored\n", dev->in_buf[0], v);
            break;

        case CMD_DISK_READ:
        case CMD_DISK_WRITE:
            ch376_start_transfer(dev, dev->cmd == CMD_DISK_WRITE);
            break;

        case CMD_FILE_CLOSE:
            ch376_log("CH376: FILE_CLOSE %d (size %u)\n", dev->in_buf[0], f->size);
            file_close(dev, dev->in_buf[0]);
            ch376_raise_later(dev, INT_SUCCESS, 1000.0);
            break;

        case CMD_DIR_INFO_READ:
            if (!ch376_fs_there(dev))
                break;
            v = dev->in_buf[0];
            if (v == 0xff) {
                if (!f->open || !f->has_ent) {
                    fs_done(dev, "DIR_INFO_READ FF", ERR_FILE_CLOSE);
                    break;
                }
                dev->info_lba = f->ent_lba;
                dev->info_off = f->ent_off;
            } else if (v < 16 && dev->sec_lba) {
                dev->info_lba = dev->sec_lba;
                dev->info_off = v * 32;
            } else {
                fs_done(dev, "DIR_INFO_READ", ERR_MISS_FILE);
                break;
            }
            if (!ent_rd(dev, dev->info_lba, dev->info_off, ent)) {
                fs_done(dev, "DIR_INFO_READ", INT_DISK_ERR);
                break;
            }
            dev->sec_lba = dev->info_lba;
            dev->info_ok = 1;
            memcpy(dev->res_buf, ent, 32);
            dev->res_len = 32;
            ch376_raise_later(dev, INT_SUCCESS, 1000.0);
            break;

        case CMD_BYTE_LOCATE:
            if (!ch376_fs_there(dev))
                break;
            if (!f->open) {
                fs_done(dev, "BYTE_LOCATE", ERR_FILE_CLOSE);
                break;
            }
            v = le32(dev->in_buf);
            f->ofs = (v > f->size) ? f->size : v;
            ch376_res32(dev, fs_cur_lba(dev));
            ch376_log("CH376: BYTE_LOCATE %u: at %u\n", v, f->ofs);
            ch376_raise_later(dev, INT_SUCCESS, 1000.0);
            break;

        case CMD_SEC_LOCATE:
            if (!ch376_fs_there(dev))
                break;
            if (!f->open) {
                fs_done(dev, "SEC_LOCATE", ERR_FILE_CLOSE);
                break;
            }
            v      = le32(dev->in_buf);
            f->ofs = ((uint64_t) v * 512 > f->size) ? f->size : v * 512;
            ch376_res32(dev, fs_cur_lba(dev));
            ch376_raise_later(dev, INT_SUCCESS, 1000.0);
            break;

        case CMD_SEC_READ:
        case CMD_SEC_WRITE:
            fs_sec_rw(dev, dev->cmd == CMD_SEC_WRITE, dev->in_buf[0]);
            break;

        case CMD_BYTE_READ:
        case CMD_BYTE_WRITE:
            if (!ch376_fs_there(dev))
                break;
            if (!f->open || (f->is_dir && dev->cmd == CMD_BYTE_WRITE)) {
                fs_done(dev, (dev->cmd == CMD_BYTE_READ) ? "BYTE_READ" : "BYTE_WRITE", ERR_FILE_CLOSE);
                break;
            }
            dev->byte_left = le16(dev->in_buf);
            if (dev->cmd == CMD_BYTE_READ) {
                dev->byte_op = 1;
                fs_byte_read_step(dev);
            } else if (!dev->byte_left) {
                /* 0 bytes: the length goes into the directory entry */
                if (f->has_ent && ent_rd(dev, f->ent_lba, f->ent_off, ent)) {
                    put32(ent + 28, f->size);
                    ent_wr(dev, f->ent_lba, f->ent_off, ent);
                }
                ch376_log("CH376: BYTE_WRITE 0: length %u stored\n", f->size);
                ch376_raise_later(dev, INT_SUCCESS, 1000.0);
            } else if (dev->read_only) {
                ch376_raise_later(dev, INT_DISK_ERR, 1000.0);
            } else {
                dev->byte_op = 2;
                fs_byte_write_step(dev);
            }
            break;

        default:
            break;
    }
    if (dev->cmd != CMD_WR_OFS_DATA && dev->cmd != CMD_SET_FILE_NAME)
        dev->cmd = 0;
}

/* How many input bytes a command takes before it runs; -1 varies */
static int
ch376_inputs(uint8_t cmd)
{
    switch (cmd) {
        case CMD_CHECK_EXIST:
        case CMD_SET_USB_MODE:
        case CMD_READ_VAR8:
        case CMD_READ_VAR32:
        case CMD_FILE_CLOSE:
        case CMD_DIR_INFO_READ:
        case CMD_SEC_READ:
        case CMD_SEC_WRITE:
            return 1;
        case CMD_WRITE_VAR8:
        case CMD_BYTE_READ:
        case CMD_BYTE_WRITE:
            return 2;
        case CMD_BYTE_LOCATE:
        case CMD_SEC_LOCATE:
            return 4;
        case CMD_WRITE_VAR32:
        case CMD_DISK_READ:
        case CMD_DISK_WRITE:
            return 5;
        case CMD_WR_HOST_DATA:
        case CMD_WR_REQ_DATA:
        case CMD_WR_OFS_DATA:
        case CMD_SET_FILE_NAME:
            return -1;
        default:
            return 0;
    }
}

static void
ch376_command(ch376_t *dev, uint8_t val)
{
    uint32_t n;
    int      len;
    file_t  *f = &dev->f;

    if (dev->busy) {
        ch376_log("CH376: command %02X while resetting, ignored\n", val);
        return;
    }

    if (val != CMD_RD_USB_DATA && val != CMD_RD_USB_DATA0 && val != CMD_WR_HOST_DATA &&
        val != CMD_DISK_RD_GO && val != CMD_DISK_WR_GO && val != CMD_GET_STATUS &&
        val != CMD_WR_REQ_DATA && val != CMD_BYTE_RD_GO && val != CMD_BYTE_WR_GO)
        ch376_log("CH376: command %02X\n", val);

    dev->cmd      = val;
    dev->in_count = 0;
    dev->out_len  = dev->out_pos = 0;

    if (ch376_inputs(val) > 0)
        return; /* ch376_execute runs on the last input byte */

    switch (val) {
        case CMD_GET_IC_VER:
            ch376_out1(dev, 0x43);
            break;

        case CMD_RESET_ALL:
            timer_disable(&dev->timer);
            dev->busy = 1;
            dev->host = dev->ready = dev->mounted = 0;
            dev->int_active = 0;
            dev->op         = OP_NONE;
            dev->res_len    = 0;
            dev->cmd        = 0;
            dev->enum_on    = 0;
            file_close(dev, 0);
            timer_on_auto(&dev->reset_timer, 35000.0);
            break;

        case CMD_GET_STATUS:
            ch376_out1(dev, dev->int_status);
            dev->int_active = 0;
            break;

        case CMD_RD_USB_DATA:
        case CMD_RD_USB_DATA0:
            dev->out_buf[0] = dev->res_len;
            memcpy(dev->out_buf + 1, dev->res_buf, dev->res_len);
            dev->out_len = dev->res_len + 1;
            dev->out_pos = 0;
            dev->int_active = 0;
            break;

        case CMD_WR_HOST_DATA:
            dev->wr_len = -1;    /* The length comes first */
            dev->wr_got = 0;
            break;

        case CMD_WR_REQ_DATA:
            if (dev->byte_op != 2) {
                ch376_log("CH376: WR_REQ_DATA outside BYTE_WRITE: 0\n");
                ch376_out1(dev, 0);
                dev->req_len = 0;
                break;
            }
            len = dev->byte_left;
            if (len > 512 - (int) (f->ofs % 512))
                len = 512 - f->ofs % 512;
            if (len > 255)
                len = 255;
            dev->req_len = len;
            dev->req_got = 0;
            ch376_out1(dev, len);
            break;

        case CMD_WR_OFS_DATA:
            break;               /* Offset, length, data */

        case CMD_SET_FILE_NAME:
            dev->name_len = 0;
            dev->name[0]  = 0;
            break;

        case CMD_DISK_CONNECT:
            if (ch376_disk_there(dev))
                ch376_raise_later(dev, INT_SUCCESS, 1000.0);
            break;

        case CMD_DISK_INIT:
            if (ch376_disk_there(dev)) {
                dev->ready = 1;
                ch376_inquiry(dev);
                ch376_raise_later(dev, INT_SUCCESS, 50000.0);
            }
            break;

        case CMD_DISK_MOUNT:
            if (ch376_disk_there(dev)) {
                uint8_t st;

                dev->ready = 1;          /* Sector commands work either way */
                file_close(dev, 0);
                st           = fat_mount(dev);
                dev->mounted = (st == INT_SUCCESS);
                dev->cur_dir = fat_root(dev);
                dev->sec_lba = 0;
                if (dev->mounted)
                    ch376_inquiry(dev);
                ch376_log("CH376: DISK_MOUNT: %02X\n", st);
                ch376_raise_later(dev, st, 50000.0);
            }
            break;

        case CMD_DISK_RESET:
        case CMD_DISK_READY:
            if (ch376_disk_there(dev))
                ch376_raise_later(dev, dev->ready ? INT_SUCCESS : INT_DISK_ERR, 1000.0);
            break;

        case CMD_DISK_INQUIRY:
            if (ch376_disk_there(dev)) {
                ch376_inquiry(dev);
                ch376_raise_later(dev, INT_SUCCESS, 1000.0);
            }
            break;

        case CMD_DISK_R_SENSE:
            if (ch376_disk_there(dev)) {
                memset(dev->res_buf, 0, 18);
                dev->res_buf[0] = 0x70;
                dev->res_buf[7] = 10;
                dev->res_len    = 18;
                ch376_raise_later(dev, INT_SUCCESS, 1000.0);
            }
            break;

        case CMD_DISK_SIZE:
            if (ch376_disk_there(dev)) {
                if (!dev->ready) {
                    ch376_raise_later(dev, INT_DISK_ERR, 1000.0);
                    break;
                }
                n = dev->sectors;
                dev->res_buf[0] = n >> 24;
                dev->res_buf[1] = n >> 16;
                dev->res_buf[2] = n >> 8;
                dev->res_buf[3] = n;
                dev->res_buf[4] = 0;
                dev->res_buf[5] = 0;
                dev->res_buf[6] = 2;
                dev->res_buf[7] = 0;
                dev->res_len    = 8;
                ch376_raise_later(dev, INT_SUCCESS, 1000.0);
            }
            break;

        case CMD_DISK_CAPACITY:
            if (ch376_disk_there(dev)) {
                if (!dev->ready) {
                    ch376_raise_later(dev, INT_DISK_ERR, 1000.0);
                    break;
                }
                ch376_res32(dev, dev->sectors);
                ch376_raise_later(dev, INT_SUCCESS, 1000.0);
            }
            break;

        case CMD_DISK_QUERY:
            if (ch376_fs_there(dev)) {
                put32(dev->res_buf, dev->fat.total);
                put32(dev->res_buf + 4, fat_free_count(dev) * dev->fat.spc);
                dev->res_buf[8] = (dev->fat.type == 12) ? 1 : (dev->fat.type == 16) ? 2 : 3;
                dev->res_len    = 9;
                ch376_log("CH376: DISK_QUERY: %u sectors, %u free, FAT%d\n", dev->fat.total,
                          le32(dev->res_buf + 4), dev->fat.type);
                ch376_raise_later(dev, INT_SUCCESS, 2000.0);
            }
            break;

        case CMD_DISK_RD_GO:
            ch376_rd_go(dev);
            break;

        case CMD_DISK_WR_GO:
            ch376_wr_go(dev);
            break;

        case CMD_FILE_OPEN:
            fs_open(dev);
            break;

        case CMD_FILE_ENUM_GO:
            if (!ch376_fs_there(dev))
                break;
            if (dev->enum_on)
                fs_enum_next(dev);
            else
                fs_done(dev, "FILE_ENUM_GO without an enumeration", ERR_MISS_FILE);
            break;

        case CMD_FILE_CREATE:
            fs_create(dev, 0);
            break;

        case CMD_DIR_CREATE:
            fs_create(dev, 1);
            break;

        case CMD_FILE_ERASE:
            fs_erase(dev);
            break;

        case CMD_DIR_INFO_SAVE:
            if (!ch376_fs_there(dev))
                break;
            if (!dev->info_ok || dev->read_only) {
                fs_done(dev, "DIR_INFO_SAVE", dev->read_only ? INT_DISK_ERR : ERR_FILE_CLOSE);
                break;
            }
            ent_wr(dev, dev->info_lba, dev->info_off, dev->res_buf);
            if (f->open && f->has_ent && f->ent_lba == dev->info_lba && f->ent_off == dev->info_off &&
                !f->is_dir)
                f->size = le32(dev->res_buf + 28);
            ch376_log("CH376: DIR_INFO_SAVE at LBA %u +%d\n", dev->info_lba, dev->info_off);
            ch376_raise_later(dev, INT_SUCCESS, 1000.0);
            break;

        case CMD_BYTE_RD_GO:
            if (dev->byte_op == 1)
                fs_byte_read_step(dev);
            else
                ch376_log("CH376: BYTE_RD_GO outside BYTE_READ\n");
            break;

        case CMD_BYTE_WR_GO:
            if (dev->byte_op == 2)
                fs_byte_write_commit(dev);
            else
                ch376_log("CH376: BYTE_WR_GO outside BYTE_WRITE\n");
            break;

        default:
            ch376_log("CH376: command %02X not modelled\n", val);
            dev->cmd = 0;
            break;
    }
}

static void
ch376_data_write(ch376_t *dev, uint8_t val)
{
    int need;

    if (dev->busy)
        return;

    switch (dev->cmd) {
        case CMD_WR_HOST_DATA:
            if (dev->wr_len < 0) {
                dev->wr_len = val;
                if (val != 64)
                    ch376_log("CH376: write length %d\n", val);
            } else if (dev->op == OP_WRITE && dev->wr_got < dev->wr_len && dev->pos + dev->wr_got < 512)
                dev->sector[dev->pos + dev->wr_got++] = val;
            return;

        case CMD_WR_REQ_DATA:
            if (dev->req_got < dev->req_len)
                dev->req_buf[dev->req_got++] = val;
            else
                ch376_log("CH376: WR_REQ_DATA: byte %02X past the %d asked for\n", val, dev->req_len);
            return;

        case CMD_WR_OFS_DATA:
            if (dev->in_count < 2)
                dev->in_buf[dev->in_count++] = val;
            else if (dev->in_count - 2 < dev->in_buf[1]) {
                int o = dev->in_buf[0] + dev->in_count - 2;

                if (o < (int) sizeof(dev->res_buf))
                    dev->res_buf[o] = val;
                dev->in_count++;
            }
            return;

        case CMD_SET_FILE_NAME:
            if (val == 0) {
                ch376_log("CH376: SET_FILE_NAME \"%s\"\n", dev->name);
                if (dev->name_len > 14)
                    ch376_log("CH376: the name is over 14 characters\n");
                dev->cmd = 0;
            } else if (dev->name_len < (int) sizeof(dev->name) - 1) {
                dev->name[dev->name_len++] = val;
                dev->name[dev->name_len]   = 0;
            }
            return;

        default:
            break;
    }

    need = ch376_inputs(dev->cmd);
    if (need <= 0) {
        ch376_log("CH376: stray data write %02X (command %02X)\n", val, dev->cmd);
        return;
    }
    if (dev->in_count < (int) sizeof(dev->in_buf))
        dev->in_buf[dev->in_count++] = val;
    if (dev->in_count == need)
        ch376_execute(dev);
}

static uint8_t
ch376_data_read(ch376_t *dev)
{
    if (dev->busy)
        return 0xff;
    if (dev->out_pos < dev->out_len)
        return dev->out_buf[dev->out_pos++];
    return 0x00;
}

static uint8_t
ch376_status_read(ch376_t *dev)
{
    if (dev->busy)
        return 0xff;
    /* Bit 7: INT#. Nothing else is modelled. */
    return dev->int_active ? 0x00 : 0x80;
}

/* RD_USB_DATA(0), WR_HOST_DATA: a disk block's length and data */
static int
ch376_data_cmd(uint8_t cmd)
{
    return (cmd == CMD_RD_USB_DATA) || (cmd == CMD_RD_USB_DATA0) || (cmd == CMD_WR_HOST_DATA);
}

static void
ch376_outb(uint16_t port, uint8_t val, void *priv)
{
    ch376_t *dev = (ch376_t *) priv;

    if (port == dev->cmd_port)
        ch376_command(dev, val);
    else if (port == dev->data_port) {
        if (dev->op != OP_NONE && ch376_data_cmd(dev->cmd))
            dev->bytes++;
        ch376_data_write(dev, val);
    } else
        ch376_log("CH376: byte write %02X to the 16-bit port %03Xh, dropped\n", val, port);
}

static uint8_t
ch376_inb(uint16_t port, void *priv)
{
    ch376_t *dev = (ch376_t *) priv;

    if (port == dev->cmd_port)
        return ch376_status_read(dev);
    if (port == dev->data_port) {
        if (dev->op != OP_NONE && ch376_data_cmd(dev->cmd))
            dev->bytes++;
        return ch376_data_read(dev);
    }
    ch376_log("CH376: byte read of the 16-bit port %03Xh: FFh\n", port);
    return 0xff;
}

/* Fast mode: 16 bits at the base are two transfers of the data port. They
   are counted per sector operation, for its log line; outside one, each is
   logged. */
static void
ch376_outw(uint16_t port, uint16_t val, void *priv)
{
    ch376_t *dev = (ch376_t *) priv;

    if (port == dev->base) {
        if (dev->op != OP_NONE)
            dev->words++;
        else
            ch376_log("CH376: word write %04X outside a sector transfer (command %02X)\n", val, dev->cmd);
        ch376_data_write(dev, val & 0xff);
        ch376_data_write(dev, val >> 8);
    } else {
        ch376_log("CH376: word write %04X to %03Xh: two byte writes\n", val, port);
        ch376_outb(port, val & 0xff, priv);
        ch376_outb(port + 1, val >> 8, priv);
    }
}

static uint16_t
ch376_inw(uint16_t port, void *priv)
{
    ch376_t *dev = (ch376_t *) priv;
    uint16_t ret;

    if (port == dev->base) {
        ret = ch376_data_read(dev);
        ret |= ch376_data_read(dev) << 8;
        if (dev->op != OP_NONE)
            dev->words++;
        else
            ch376_log("CH376: word read %04X outside a sector transfer (command %02X)\n", ret, dev->cmd);
        return ret;
    }
    ret = ch376_inb(port, priv) | (ch376_inb(port + 1, priv) << 8);
    ch376_log("CH376: word read %04X of %03Xh: two byte reads\n", ret, port);
    return ret;
}

static void
ch376_open_image(ch376_t *dev, const char *fn)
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
        ch376_log("CH376: can't open %s: no stick\n", path);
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
    ch376_log("CH376: stick %s, %u sectors%s\n", path, dev->sectors, dev->read_only ? ", read only" : "");
    if (!dev->sectors) {
        fclose(dev->fp);
        dev->fp = NULL;
    }
}

static void
ch376_reset(void *priv)
{
    ch376_t *dev = (ch376_t *) priv;

    timer_disable(&dev->timer);
    timer_disable(&dev->reset_timer);
    dev->busy = dev->host = dev->ready = dev->mounted = 0;
    dev->cmd        = 0;
    dev->out_len    = dev->out_pos = 0;
    dev->res_len    = 0;
    dev->int_status = 0;
    dev->int_active = 0;
    dev->op         = OP_NONE;
    dev->enum_on    = 0;
    dev->fc_ok      = 0;
    file_close(dev, 0);
}

static void *
ch376_init(UNUSED(const device_t *info))
{
    ch376_t *dev = (ch376_t *) calloc(1, sizeof(ch376_t));

    dev->base = device_get_config_hex16("base");
    dev->fast = device_get_config_int("fast");
    if (dev->fast) {
        dev->data_port = dev->base + 1;
        dev->cmd_port  = dev->base + 2;
        io_sethandler(dev->base, 3, ch376_inb, ch376_inw, NULL, ch376_outb, ch376_outw, NULL, dev);
    } else {
        dev->data_port = dev->base;
        dev->cmd_port  = dev->base + 1;
        io_sethandler(dev->base, 2, ch376_inb, NULL, NULL, ch376_outb, NULL, NULL, dev);
    }

    timer_add(&dev->timer, ch376_timer, dev, 0);
    timer_add(&dev->reset_timer, ch376_reset_done, dev, 0);

    ch376_open_image(dev, device_get_config_string("image"));
    ch376_log("CH376: at %03Xh, %s\n", dev->base,
              dev->fast ? "Lo-tech Fast mode (16-bit data at base)" : "8-bit bus");

    ch376_reset(dev);
    return dev;
}

static void
ch376_close(void *priv)
{
    ch376_t *dev = (ch376_t *) priv;

    if (dev->fp)
        fclose(dev->fp);
    free(dev);
}

// clang-format off
static const device_config_t ch376_config[] = {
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
        .description    = "USB stick image (raw, FAT)",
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

const device_t ch376_isa_device = {
    .name          = "WCH CH376 USB disk (ISA)",
    .internal_name = "ch376_isa",
    .flags         = DEVICE_ISA,
    .local         = 0,
    .init          = ch376_init,
    .close         = ch376_close,
    .reset         = ch376_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = ch376_config,
    .short_name    = "CH376"
};
