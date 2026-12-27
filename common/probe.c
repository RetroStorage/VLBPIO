/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/*
 * probe.c - the drive scan, the VL-bus probe runner and the report
 * sections built on them. Shared by IDETEST and VLBPIO: VLBPIO includes
 * it as source; IDETEST links it as a second object built with
 * PROBE_LIB (see the section functions at the end).
 *
 * The probes themselves are in detect.c. Every probe re-implements a
 * chip-detection sequence recovered from the vendor's own DOS driver
 * (see ../docs/CHIP-ID.md for the source addresses).
 *
 * The sections, as IDETEST shows them:
 *   System               CPU, clock, FSB, caches, memory speed (sysinfo.c)
 *   BIOS                 INT 13h owner, option ROMs, BIOS disk limits
 *   IDE controllers      the task-file ports that answer
 *   Drives               IDENTIFY on each channel (four, or two with /SAFE)
 *                        and the 32-bit IDENTIFY check
 *   VLB IDE controllers  the probes in their order, then the timing readout
 *
 * Run from a plain DOS boot: no EMM386, no Windows, and no disk cache
 * writing behind. Not while a disk operation is in progress.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <dos.h>
#include <conio.h>

#if defined(__WATCOMC__)
#include <i86.h>
#define IN(p)      ((unsigned char)inp(p))
#define INW(p)     ((unsigned)inpw(p))
#define OUT(p, v)  outp((p), (v))
#define CLI()      _disable()
#define STI()      _enable()
/* 32-bit data-port reads for the Drives section's 32-bit check. The build
 * is 8086 code, so rep insd is written as bytes (F3 66 6D); it only runs
 * after cpu386() says yes. */
void rep_insd(void far *b, unsigned port, unsigned n);
#pragma aux rep_insd = "cld" 0xF3 0x66 0x6D parm [es di] [dx] [cx] modify [di cx];
unsigned get_flags(void);
#pragma aux get_flags = "pushf" "pop ax" value [ax];
void set_flags(unsigned f);
#pragma aux set_flags = "push ax" "popf" parm [ax];
/* 386 or later: an 8086 keeps FLAGS bits 12-15 set, a 286 in real mode
 * keeps bits 12-14 clear. */
static int cpu386(void)
{
    unsigned f = get_flags(), t;
    set_flags(f & 0x0FFF); t = get_flags(); set_flags(f);
    if ((t & 0xF000) == 0xF000) return 0;
    set_flags(f | 0x7000); t = get_flags(); set_flags(f);
    return (t & 0x7000) != 0;
}
#define HAVE_INSD 1
#elif defined(__TURBOC__) || defined(__BORLANDC__)
#define IN(p)      ((unsigned char)inportb(p))
#define INW(p)     ((unsigned)inport(p))
#define OUT(p, v)  outportb((p), (unsigned char)(v))
#define CLI()      disable()
#define STI()      enable()
#else
#error "Build with Open Watcom or Borland/Turbo C"
#endif
#ifndef HAVE_INSD
static int cpu386(void) { return 0; }   /* the 32-bit check is Watcom-only */
#define rep_insd(b, p, n)
#endif

#include "../common/xtide.h"
#include "../common/xtide.c"     /* 8-bit XT-IDE cards: the register map and the data port */

static int verbose = 0;
static FILE *logf = 0;                  /* /LOG:file */
#include "../common/logchk.c"      /* write errors on the log */
#include "../common/version.h"     /* build_id() */

/* While log_hold is set (VLBPIO, from its reference read of sectors
 * 0-127 to the end of the run), log text is kept in memory and written
 * out by log_release(): nothing goes to the disk, so a log on the drive
 * being checked can't change those sectors (its data, FAT or directory
 * entry) before the check reads them again. */
static int log_hold = 0;
static char held[8192];
static unsigned held_n = 0;
static unsigned long held_lost = 0;

static void log_release(void)
{
    log_hold = 0;
    if (logf && held_n) { fwrite(held, 1, held_n, logf); log_check(); }
    if (logf && held_lost) { fprintf(logf, "[%lu bytes of log text didn't fit in memory and are missing]\n", held_lost); log_check(); }
    held_n = 0; held_lost = 0;
}

/* The end of every run: held log text goes out, then the log is closed. */
static int log_end(int rc)
{
    log_release();
    return log_close(rc);
}

#ifdef PROBE_LIB
/* IDETEST's: its log (and its hold while the raw test writes). */
void it_log(const char *s);
void it_flush(void);
static void out_log(const char *s) { it_log(s); }
#else
/* The log's half of the report (wrap.c). */
static void out_log(const char *s)
{
    unsigned l;
    if (!logf) return;
    if (!log_hold) { fputs(s, logf); log_check(); return; }
    l = (unsigned)strlen(s);
    if (held_n + l <= sizeof held) { memcpy(held + held_n, s, l); held_n += l; }
    else held_lost += l;
}
#endif

#include "../common/wrap.c"         /* the report's line types, screen and log */

/* Push what has been said to the screen and onto the disk (DOS 3.3+
 * commit, INT 21h AH=68h), so it survives a hang in the next step. */
static void flush_all(void)
{
#ifdef PROBE_LIB
    fflush(stdout);
    it_flush();
#else
    union REGS r;
    fflush(stdout);
    if (!logf || log_hold) return;
    fflush(logf);
    log_check();
    if (!logf) return;
    r.h.ah = 0x68; r.x.bx = fileno(logf);
    int86(0x21, &r, &r);
#endif
}


#define BI_VERBOSE verbose
#include "../common/biosinfo.c"     /* INT 13h owner, option ROMs, BIOS disk limits */
#include "../common/media.c"        /* SD adapter / CompactFlash / SATA / SSD / rotating */
#ifndef HAVE_INSD
static int cpu386(void);
#endif
#include "../common/sysinfo.c"      /* CPU, clock, FSB, caches, memory speed */

static unsigned long pm_sectors = 0;    /* primary master's size, for BIOS drive 80h */

#include "../common/detect.c"     /* the probes, their table and the timing readout */

static int found_any = 0;
/* ------------------------------------------------------------------ */
/* Drive scan: IDENTIFY DEVICE / IDENTIFY PACKET DEVICE on each channel */
/* ------------------------------------------------------------------ */
struct chan { unsigned base, ctl; const char *name; int ext; };
static const struct chan chans[] = {
    { 0x1F0, 0x3F6, "Primary",    0 },
    { 0x170, 0x376, "Secondary",  0 },
    { 0x1E8, 0x3EE, "Tertiary",   1 },     /* not with /SAFE */
    { 0x168, 0x36E, "Quaternary", 1 },
    { 0, 0, 0, 0 }
};

#ifndef NO_XTIDE
static struct chan xt_chan = { 0, 0, "XT-IDE", 0 };     /* set by xt_find() */

/* The XT-IDE card at 'base': its mode and its channel. 0 = none. */
static int xt_find(unsigned base)
{
    if (!xt_open(base)) return 0;
    xt_chan.base = xt_base;
    xt_chan.ctl = xt_ctl();
    return xt_mode;
}
#endif

static unsigned id[256];
static unsigned char sec[512];

static unsigned long ticks(void)
{
    return *(volatile unsigned long far *)MK_FP(0x40, 0x6C);
}

/* 400 ns after a device select or command: four alternate-status reads. */
static void delay400(unsigned ctl) { (void)IN(ctl); (void)IN(ctl); (void)IN(ctl); (void)IN(ctl); }

/* Wait for BSY to clear. Returns the status, or -1 after 'max' ticks (1/18 s). */
static int wait_bsy(unsigned ctl, unsigned max)
{
    unsigned long t0 = ticks();
    unsigned char st;
    for (;;) {
        st = IN(ctl);
        if (!(st & 0x80)) return st;
        if (ticks() - t0 > max) return -1;
    }
}

/* Wait for DRQ (or an error). Returns the status, or -1 on timeout. */
static int wait_drq(unsigned ctl, unsigned max)
{
    unsigned long t0 = ticks();
    unsigned char st;
    for (;;) {
        st = IN(ctl);
        if (!(st & 0x80) && (st & 0x09)) return st;     /* DRQ or ERR */
        if (ticks() - t0 > max) return -1;
    }
}

/* Is anything answering for this device? Floating bus reads FFh; a missing
 * slave behind a present master reads status 00h. */
static int drive_present(const struct chan *ch, int dev)
{
    unsigned b = ch->base;
    unsigned char st;
    OUT(RG(b, 6), dev ? 0xB0 : 0xA0);
    delay400(ch->ctl);
    st = IN(ch->ctl);
    V(("%s %s: status %02Xh after select\n", ch->name, dev ? "slave" : "master", st));
    if (st == 0xFF || st == 0x7F) return 0;
    if (wait_bsy(ch->ctl, 18) < 0) return 0;          /* 1 s */
    OUT(RG(b, 2), 0x55); OUT(RG(b, 3), 0xAA);
    OUT(RG(b, 2), 0xAA); OUT(RG(b, 3), 0x55);
    OUT(RG(b, 2), 0x55); OUT(RG(b, 3), 0xAA);
    if (IN(RG(b, 2)) != 0x55 || IN(RG(b, 3)) != 0xAA) return 0;
    return 1;
}

/* Send IDENTIFY (ECh); if the device answers with the ATAPI signature,
 * retry with IDENTIFY PACKET DEVICE (A1h). Returns 0 = nothing,
 * 1 = ATA, 2 = ATAPI. */
static unsigned id2[256];               /* IDENTIFY read with 32-bit IN */
static int id_dword = 0;                /* 1: identify() reads into id2 with rep insd */
static int identify(const struct chan *ch, int dev)
{
    unsigned b = ch->base;
    unsigned char cmd = 0xEC;
    int st, i;

    for (;;) {
        OUT(RG(b, 6), dev ? 0xB0 : 0xA0);
        delay400(ch->ctl);
        OUT(RG(b, 7), cmd);
        delay400(ch->ctl);
        st = IN(ch->ctl);
        if (st == 0x00 || st == 0xFF) return 0;       /* nobody there */
        st = wait_bsy(ch->ctl, 182);                   /* 10 s */
        if (st < 0) { V(("IDENTIFY %02Xh: still busy\n", cmd)); return 0; }
        if (st & 0x01) {
            unsigned char m = IN(RG(b, 4)), h = IN(RG(b, 5));
            V(("IDENTIFY %02Xh aborted, signature %02Xh %02Xh\n", cmd, m, h));
            if (cmd == 0xEC && ((m == 0x14 && h == 0xEB) || (m == 0x69 && h == 0x96))) {
                cmd = 0xA1;
                continue;
            }
            return 0;
        }
        st = wait_drq(ch->ctl, 18);
        if (st < 0 || !(st & 0x08)) return 0;
        if (id_dword) {
            rep_insd((void far *)id2, b, 128);
            /* A card that splits a 32-bit read into 16-bit reads at 1F0h and
             * 1F2h leaves half the data in the drive: drain it. */
            for (i = 0; i < 256 && (IN(RG(b, 7)) & 0x08); i++) (void)xt_inw(b);
        } else
            for (i = 0; i < 256; i++) id[i] = xt_inw(b);
        (void)IN(RG(b, 7));                                /* clear any pending IRQ */
        return cmd == 0xA1 ? 2 : 1;
    }
}

/* Read one 512-byte sector with READ SECTORS (20h): LBA 28 if the drive
 * has it, otherwise CHS from the drive's current geometry. */
static int read_sector(const struct chan *ch, int dev, unsigned long lba, int use_lba)
{
    unsigned b = ch->base;
    unsigned char dh, s, c_lo, c_hi;
    int st, i;

    if (use_lba) {
        dh = (unsigned char)((dev ? 0xF0 : 0xE0) | ((lba >> 24) & 0x0F));
        s = (unsigned char)lba; c_lo = (unsigned char)(lba >> 8); c_hi = (unsigned char)(lba >> 16);
    } else {
        unsigned heads = id[3], spt = id[6];
        unsigned long cyl;
        if ((id[53] & 1) && id[55] && id[56]) { heads = id[55]; spt = id[56]; }
        if (!heads || !spt || heads > 16) return 0;
        cyl = lba / ((unsigned long)heads * spt);
        dh = (unsigned char)((dev ? 0xB0 : 0xA0) | ((lba / spt) % heads));
        s = (unsigned char)(lba % spt + 1);
        c_lo = (unsigned char)cyl; c_hi = (unsigned char)(cyl >> 8);
    }
    OUT(RG(b, 6), dh);
    delay400(ch->ctl);
    if (wait_bsy(ch->ctl, 18) < 0) return 0;
    OUT(RG(b, 2), 1); OUT(RG(b, 3), s); OUT(RG(b, 4), c_lo); OUT(RG(b, 5), c_hi);
    OUT(RG(b, 7), 0x20);
    delay400(ch->ctl);
    st = wait_drq(ch->ctl, 182);
    if (st < 0 || (st & 0x01) || !(st & 0x08)) return 0;
    for (i = 0; i < 256; i++) {
        unsigned w = xt_inw(b);
        sec[2 * i] = (unsigned char)w; sec[2 * i + 1] = (unsigned char)(w >> 8);
    }
    (void)IN(RG(b, 7));
    return 1;
}

/* IDENTIFY strings are byte-swapped ASCII, space padded. */
static void id_string(char *out, int w, int nw)
{
    int i, n = 0;
    for (i = 0; i < nw; i++) {
        out[n++] = (char)(id[w + i] >> 8);
        out[n++] = (char)(id[w + i] & 0xFF);
    }
    out[n] = 0;
    for (i = 0; i < n; i++) if (out[i] && (out[i] < 32 || out[i] > 126)) out[i] = '?';
    while (n > 0 && (out[n - 1] == ' ' || out[n - 1] == 0)) out[--n] = 0;
    for (i = 0; out[i] == ' '; i++) ;
    if (i) memmove(out, out + i, strlen(out + i) + 1);
}

static int high_bit(unsigned v)            /* index of the highest set bit, -1 if none */
{
    int n = -1;
    while (v) { n++; v >>= 1; }
    return n;
}

static unsigned long le32(const unsigned char *p)
{
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) |
           ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

/* Extra: where does the first partition start, and is it 4K aligned? */
static void check_alignment(const struct chan *ch, int dev, int lba_bits, unsigned ratio, unsigned off)
{
    unsigned long first = 0xFFFFFFFFUL, start;
    int i, found = 0, gpt = 0;
    unsigned align = ratio > 1 ? ratio : 8;      /* 8 x 512 = 4K */

    if (!read_sector(ch, dev, 0, lba_bits != 0)) { out_kv("Parts", "could not read sector 0\n"); return; }
    if (sec[510] != 0x55 || sec[511] != 0xAA) { out_kv("Parts", "no partition table (no 55AAh in sector 0)\n"); return; }
    for (i = 0; i < 4; i++) {
        const unsigned char *e = sec + 446 + 16 * i;
        if (!e[4]) continue;
        if (e[4] == 0xEE) gpt = 1;
        start = le32(e + 8);
        if (start && start < first) first = start;
        found = 1;
    }
    if (gpt && lba_bits) {                          /* protective MBR: look at the GPT */
        unsigned long ent_lba;
        if (read_sector(ch, dev, 1, 1) && !memcmp(sec, "EFI PART", 8)) {
            ent_lba = le32(sec + 72);
            if (read_sector(ch, dev, ent_lba, 1)) {
                first = 0xFFFFFFFFUL;
                for (i = 0; i < 4; i++) {
                    const unsigned char *e = sec + 128 * i;
                    int used = 0, k;
                    for (k = 0; k < 16; k++) if (e[k]) used = 1;
                    if (!used) continue;
                    if (le32(e + 36)) { out_kv("Parts", "GPT, first partition beyond 2 TB\n"); return; }
                    start = le32(e + 32);
                    if (start < first) first = start;
                }
                out_kv("Parts", "GPT\n");
            }
        }
    }
    if (!found || first == 0xFFFFFFFFUL) { out_kv("Parts", "partition table is empty\n"); return; }
    out_kv_open("Parts"); say("first starts at LBA %lu: %s", first,
           ((first + off) % align) == 0 ? "4K aligned" : "NOT 4K aligned");
    say("\n");
}

/* The Media text: see common/media.c. ATAPI devices are Removable or Fixed. */
static const char *media(int atapi)
{
    int flash;
    if (atapi) return (id[0] & 0x80) ? "Removable" : "Fixed";
    return media_kind(id, &flash);
}

/* READ NATIVE MAX ADDRESS (F8h): the last sector the drive really has. A
 * Host Protected Area makes IDENTIFY report fewer. No data, nothing changed. */
static int native_max(const struct chan *ch, int dev, unsigned long *max)
{
    unsigned b = ch->base;
    int st;
    OUT(RG(b, 6), dev ? 0xF0 : 0xE0);
    delay400(ch->ctl);
    OUT(RG(b, 7), 0xF8);
    delay400(ch->ctl);
    st = wait_bsy(ch->ctl, 36);
    if (st < 0 || (st & 0x01)) { (void)IN(RG(b, 7)); return 0; }
    *max = (unsigned long)IN(RG(b, 3)) | ((unsigned long)IN(RG(b, 4)) << 8) |
           ((unsigned long)IN(RG(b, 5)) << 16) | ((unsigned long)(IN(RG(b, 6)) & 0x0F) << 24);
    (void)IN(RG(b, 7));
    return 1;
}

static void show_drive(const struct chan *ch, int dev, int kind)
{
    char model[41], fw[9];
    int atapi = (kind == 2), lba_bits = 0, pio, n;
    unsigned long lo = 0, hi = 0, lsize = 512;
    unsigned ratio = 1, off = 0;

    id_string(model, 27, 20);
    id_string(fw, 23, 4);
    out_sub("%s %s (%03Xh): %s", ch->name, dev ? "slave" : "master", ch->base,
           atapi ? "ATAPI" : (id[0] == 0x848A ? "ATA (CompactFlash)" : "ATA"));
    if ((id[255] & 0xFF) == 0xA5) {          /* integrity word: all 512 bytes sum to 0 */
        unsigned char sum = 0;
        for (n = 0; n < 256; n++) sum = (unsigned char)(sum + (id[n] & 0xFF) + (id[n] >> 8));
        if (sum) out_kv("WARNING", "IDENTIFY checksum is wrong: the data below is probably corrupt\n");
    } else if (!model[0] || strchr(model, '?')) {
        out_kv("WARNING", "IDENTIFY data looks corrupt (unreadable model name)\n");
    }
    out_kv("Drive", "%s (firmware %s)\n", model[0] ? model : "(blank)", fw[0] ? fw : "blank");
    if (!atapi) {
        char ser[21];
        int ver = (id[80] && id[80] != 0xFFFF) ? high_bit(id[80] & 0x7FFE) : -1;
        id_string(ser, 10, 10);
        out_kv_open("ATA");
        if (ver > 0) say("version ATA-%d", ver); else say("version not reported");
        say("; serial %s\n", ser[0] ? ser : "(blank)");
    }
    if (verbose) {
        static const int w[] = { 0, 1, 3, 6, 47, 49, 51, 53, 54, 55, 56, 59, 60, 61, 62, 63, 64,
                                 76, 80, 83, 88, 100, 101, 102, 103, 106, 117, 118, 163, 169, 209, 217, -1 };
        out_kv_open("Words");
        for (n = 0; w[n] >= 0; n++) say("%s%d=%04X", n ? " " : "", w[n], id[w[n]]);
        say("\n");
    }

    if (atapi) {
        static const char *types[] = { "direct access (ZIP, LS-120)", "tape", "printer", "processor",
                                       "write-once", "CD/DVD", "scanner", "optical" };
        unsigned t = (id[0] >> 8) & 0x1F;
        out_kv("Type", "%s, %s\n", t < 8 ? types[t] : "other",
               (id[0] & 0x80) ? "removable" : "fixed");
    }

    /* Sector sizes (word 106, valid if bit 14 set and bit 15 clear) */
    if ((id[106] & 0xC000) == 0x4000) {
        if (id[106] & 0x1000) lsize = 2UL * ((unsigned long)id[117] | ((unsigned long)id[118] << 16));
        if (id[106] & 0x2000) ratio = 1u << (id[106] & 0x0F);
        if ((id[209] & 0xC000) == 0x4000) off = id[209] & 0x3FFF;
    }

    /* Capacity and LBA */
    if (!atapi) {
        if ((id[83] & 0xC400) == 0x4400) {               /* 48-bit feature set */
            lba_bits = 48;
            lo = id[100] | ((unsigned long)id[101] << 16);
            hi = id[102] | ((unsigned long)id[103] << 16);
        }
        if (!lo && !hi && (id[49] & 0x0200)) {
            if (!lba_bits) lba_bits = 28;
            lo = id[60] | ((unsigned long)id[61] << 16);
        }
        if (!lo && !hi) {
            if ((id[53] & 1) && id[54] && id[55] && id[56])
                lo = id[57] | ((unsigned long)id[58] << 16);
            else
                lo = (unsigned long)id[1] * id[3] * id[6];
        }
        out_kv_open("Capacity");
        if (hi) {
            say("%lX%08lXh sectors (over 2 TB)", hi, lo);
        } else {
            /* decimal MB = lo * lsize / 10^6, without overflowing 32 bits */
            unsigned long mb = (lo / 1000000UL) * lsize + (lo % 1000000UL) * (lsize / 8) / 125000UL;
            say("%lu sectors, ", lo);
            if (mb >= 1000) say("%lu.%lu GB", mb / 1000, (mb % 1000) / 100);
            else say("%lu MB", mb);
        }
        if (id[1] == 16383 && (id[3] == 16 || id[3] == 15) && id[6] == 63)
            say(" (CHS reports > 8.4 GB)\n");     /* the ATA placeholder geometry */
        else
            say(" (CHS %u/%u/%u)\n", id[1], id[3], id[6]);
        if (ch->base == 0x1F0 && !dev && !hi) pm_sectors = lo;
    } else {
        out_kv("Capacity", "n/a (ATAPI: needs READ CAPACITY on a disc)\n");
    }

    /* Media and addressing */
    out_kv_open("Media"); say("%s", media(atapi));
    if (!atapi) say("; LBA: %s; TRIM: %s", lba_bits == 48 ? "48" : lba_bits == 28 ? "28" : "No",
                    (id[169] != 0xFFFF && (id[169] & 1)) ? "Yes" : "No");
    say("\n");

    /* Transfer modes. UDMA can't be used on these controllers: it goes to
     * the log only. */
    pio = (id[51] >> 8) & 0xFF;
    if (pio > 2) pio = 2;
    if ((id[53] & 0x02) && (id[64] & 0x03)) pio = (id[64] & 0x02) ? 4 : 3;
    out_kv_open("Modes"); say("PIO %d", pio);
    if (id[0] == 0x848A || (id[83] & 0xC004) == 0x4004) {     /* CFA: word 163 */
        n = id[163] & 0x07;
        if (n == 1 || n == 2) say(" (CF PIO %d)", n + 4);
    }
    if (!atapi && (id[62] & 0x07)) say("; SWDMA %d", high_bit(id[62] & 0x07));
    if (id[63] & 0x07) say("; MWDMA %d", high_bit(id[63] & 0x07));
    if ((id[53] & 0x04) && (id[88] & 0x7F)) logonly("; UDMA %d", high_bit(id[88] & 0x7F));
    if (!(id[49] & 0x0100)) say("; no DMA");
    say("\n");

    /* Minimum PIO cycle times (words 67, 68; valid with word 53 bit 1) */
    if ((id[53] & 0x02) && (id[67] || id[68]))
        out_kv("Cycle", "PIO minimum %u ns with IORDY, %u ns without\n", id[68], id[67]);
    out_kv_open("IORDY"); say("%s", (id[49] & 0x0800) ? "Yes" : "No");
    if (id[49] & 0x0800) say("; can be disabled: %s", (id[49] & 0x0400) ? "Yes" : "No");
    say("\n");

    if (!atapi) {
        /* Multiple-sector transfers: word 47 = maximum, word 59 = current */
        if (!(id[47] & 0xFF)) out_kv("Multi", "not supported\n");
        else if (!(id[59] & 0x0100)) out_kv("Multi", "maximum %u sector%s per interrupt; current setting not reported\n",
                                         id[47] & 0xFF, (id[47] & 0xFF) == 1 ? "" : "s");
        else if (id[59] & 0xFF) out_kv("Multi", "on, %u sector%s per interrupt (maximum %u)\n", id[59] & 0xFF,
                                    (id[59] & 0xFF) == 1 ? "" : "s", id[47] & 0xFF);
        else out_kv("Multi", "off (maximum %u sector%s per interrupt)\n", id[47] & 0xFF, (id[47] & 0xFF) == 1 ? "" : "s");

        if ((id[83] & 0xC000) == 0x4000 && (id[82] & 0x60))    /* words 82-85 valid, a cache to report */
            out_kv("Caches", "write cache: %s; prefetch: %s\n",
                (id[82] & 0x20) ? ((id[85] & 0x20) ? "on" : "off") : "n/a",
                (id[82] & 0x40) ? ((id[85] & 0x40) ? "on" : "off") : "n/a");

        /* Security and HPA: only when there is something to see */
        if (id[128] != 0xFFFF && (id[128] & 0x000E))
            out_kv("Security", "%s%s%s\n", (id[128] & 2) ? "password set" : "no password",
                (id[128] & 4) ? ", LOCKED" : "", (id[128] & 8) ? ", frozen" : "");
        if (lba_bits && !hi && lo < 0x0FFFFFFFUL && (id[83] & 0xC000) == 0x4000 && (id[82] & 0x0400)) {
            unsigned long nat;
            if (native_max(ch, dev, &nat) && nat + 1 > lo)
                out_kv("HPA", "%lu sectors hidden (the drive really has %lu)\n", nat + 1 - lo, nat + 1);
        }
    }

    if (!atapi) {
        if (lsize != 512 || ratio > 1 || off) {       /* plain 512-byte sectors aren't worth a line */
            out_kv_open("Sectors"); say("%lu bytes logical, %lu bytes physical", lsize, lsize * ratio);
            if (off) say(", sector 0 at offset %u", off);
            say("\n");
        }
        /* Alignment only matters with physical sectors bigger than logical */
        if (lsize == 512 && ratio > 1) check_alignment(ch, dev, lba_bits, ratio, off);
    }
}

/* The primary master's size for the BIOS section, which now comes first:
 * a quiet IDENTIFY of that one drive. */
static void pm_size(void)
{
    const struct chan *ch = &chans[0];
    int kind;
    if (IN(RG(ch->base, 7)) == 0xFF && IN(ch->ctl) == 0xFF) return;
    out_muted = 1;
    OUT(ch->ctl, 0x0A);
    if (drive_present(ch, 0) && (kind = identify(ch, 0)) != 0) show_drive(ch, 0, kind);
    OUT(RG(ch->base, 6), 0xA0);
    delay400(ch->ctl);
    OUT(ch->ctl, 0x08);
    out_muted = 0;
}

/* 32-bit check, as the UM82C871 driver and BIOS do it ("VESA Card
 * Error"): IDENTIFY again, read with 32-bit IN this time, and compare with
 * the 16-bit read. A VL-bus card with a 32-bit data path gives the same
 * 512 bytes; on a 16-bit path (ISA) the second half of each dword comes
 * from 1F2h instead. */
static int id_diff(int *first)
{
    int i, diff = 0;
    *first = -1;
    for (i = 0; i < 256; i++)
        if (id2[i] != id[i]) { diff++; if (*first < 0) *first = i; }
    return diff;
}

/* IDENTIFY a second time with 32-bit IN, compared with the 16-bit read. */
static void check32(const struct chan *ch, int dev)
{
    int i, diff, first;
#ifndef NO_XTIDE
    if (xt_base && ch->base == xt_base) { out_kv("32-bit", "No: an 8-bit card"); return; }
#endif
    if (!cpu386()) { out_kv("32-bit", "not tested (needs a 386)"); return; }
    id_dword = 1;
    i = identify(ch, dev);
    id_dword = 0;
    if (!i) { out_kv("32-bit", "not tested (second IDENTIFY failed)"); return; }
    diff = id_diff(&first);
    if (!diff) {
        out_kv("32-bit", "Yes");
        return;
    }
    out_kv("32-bit", "No: %d of 256 words differ", diff);
    V(("first difference: word %d, %04Xh with 32-bit IN, %04Xh with 16-bit\n",
       first, id2[first], id[first]));
}

static int scan_drives(int all)
{
    int c, dev, kind, n = 0;
    out_blank(); out_sect("Drives:");
#ifdef NO_XTIDE
    for (c = 0; chans[c].base; c++) {
        const struct chan *ch = &chans[c];
#else
    for (c = xt_base ? -1 : 0; c < 0 || chans[c].base; c++) {   /* the XT-IDE card given comes first */
        const struct chan *ch = c < 0 ? &xt_chan : &chans[c];
#endif
        if (ch->ext && !all) continue;
        if (IN(RG(ch->base, 7)) == 0xFF && IN(ch->ctl) == 0xFF) {
            V(("%s channel (%03Xh): floating bus\n", ch->name, ch->base));
            continue;
        }
        OUT(ch->ctl, 0x0A);                             /* nIEN: no IRQs while we poll */
        for (dev = 0; dev < 2; dev++) {
            if (!drive_present(ch, dev)) continue;
            flush_all();
            kind = identify(ch, dev);
            if (!kind) continue;
            show_drive(ch, dev, kind);
            flush_all();
            check32(ch, dev);
            n++;
        }
        OUT(RG(ch->base, 6), 0xA0);                        /* leave the master selected */
        delay400(ch->ctl);
        OUT(ch->ctl, 0x08);                             /* IRQs back on */
    }
    if (!n) out_info("none found");
    return n;
}


/* One probe: with /V its subsection goes out (and onto the disk with /LOG)
 * before it runs, so a hang leaves the name of the probe that caused it.
 * 'detail' gets its evidence. */
static int run_probe(const struct probe *p, char *detail)
{
    int r;
    if (!verbose) {                 /* nothing per probe, and no log flush: that is slow on a floppy */
        detail[0] = 0;
        r = p->fn(detail);
        if (r) {
            out_kv("Found", "%s\n", exact_chip(p));
            if (detail[0]) out_kv("Evidence", "%s.\n", detail);
            flush_all();
        }
        return r;
    }
    {                               /* /V: a subsection per probe, with its "Test:" text */
        static char flat[256];
        int n;
        for (n = 0; p->how[n] && n < 255; n++) flat[n] = p->how[n] == '\n' ? ' ' : p->how[n];
        flat[n] = 0;
        out_sub("%-8s %c  %s", p->name, p->cls, p->chip);
        out_kv("Test", "%s", flat);
    }
    flush_all();
    detail[0] = 0;
    r = p->fn(detail);
    out_kv("Result", "%s", r ? "** FOUND **" : "not found");
    if (r && detail[0]) out_kv("Evidence", "%s.\n", detail);
    flush_all();
    return r;
}

/* ------------------------------------------------------------------ */
/* Report sections for IDETEST, which links this file as a second       */
/* object built with PROBE_LIB. Its text goes to IDETEST's screen and   */
/* log through it_log() and it_flush().                                 */
/* ------------------------------------------------------------------ */
#ifdef PROBE_LIB
static const struct probe *ip_found = 0;

/* /V and /SAFE */
void ip_setup(int verb, int safe)
{
    verbose = verb;
    safe_mode = safe;
}

void ip_system(void)
{
    bi_pit(1); sys_report(); bi_pit(0);
    flush_all();
}

void ip_bios(void)
{
    pm_size();
    bios_report(pm_sectors);
    flush_all();
}

#ifndef NO_XTIDE
/* The XT-IDE card at 'base' (/XTIDE): 0 when no drive answers there */
int ip_xtide(unsigned base) { return xt_find(base); }
#endif

/* The option ROM segment INT 13h runs from without shadowing, 0 if none
 * (known once the BIOS section has run). */
unsigned ip_i13_rom(void) { return bi_i13_rom; }

/* The VL-bus clock in tenths of MHz, 0 if it can't be measured. Measured
 * here, printing nothing, if the System section didn't run. Call it before
 * the timer is put into mode 2. */
unsigned ip_fsb10(void)
{
    unsigned f;
    if (!si_fsb10) { out_muted = 1; bi_pit(1); sys_report(); bi_pit(0); out_muted = 0; }
    f = si_fsb10;
    if (f > 520) f /= 2;                /* a 66 MHz CPU bus: the VL-bus runs at half */
    if (f < 140) f = 0;
    return f;
}

void ip_ports(void)
{
    out_blank();
    out_sect("%s", verbose ? "IDE controllers (55h / AAh written to base+2 / base+3, then put back):"
                           : "IDE controllers:");
    flush_all();
    ide_scan();
#ifndef NO_XTIDE
    if (xt_base) out_kv("XT-IDE card", "%03Xh, %s", xt_base, xt_modename());
#endif
    flush_all();
}

int ip_drives(void)
{
    int n = scan_drives(!safe_mode);
    flush_all();
    return n;
}

/* The chip of the probe called 'name', 0 if there is no such probe */
const char *ip_known(const char *name)
{
    int i;
    for (i = 0; probes[i].name; i++) if (!stricmp(name, probes[i].name)) return probes[i].chip;
    return 0;
}

/* The probes, one row each: name, class, chip */
void ip_list(void)
{
    int i;
    for (i = 0; probes[i].name; i++)
        out_row("  %-8s %c  %s\n", probes[i].name, probes[i].cls, probes[i].chip);
}

/* 1 if 'name' is in the comma-separated 'list' */
static int in_list(const char *list, const char *name)
{
    unsigned n = strlen(name), k;
    for (; *list; list += k, list += *list != 0) {
        k = strcspn(list, ",");
        if (k == n && !strnicmp(list, name, n)) return 1;
    }
    return 0;
}

/* The "VLB IDE controllers:" section: the probes in their order (or only
 * those named in 'only', with commas between them), stopping at the first that finds its chip unless
 * 'nostop'. Each one found gets a Found line and its evidence; with none,
 * a note. Returns 1 with 'chip' and 'detail' (the first one found's) and
 * 'probe' (its name) filled, 0 if none. */
int ip_vlb(const char *only, int nostop, char *chip, char *detail, const char **probe)
{
    static char det[128];
    int i, k, stop, no_ide = IN(0x1F7) == 0xFF && IN(0x1F1) == 0xFF;
    ip_found = 0;
    *probe = 0;
    chip[0] = detail[0] = 0;
    out_blank();
    out_sect("%s", verbose ? "VLB IDE controllers (the probes, in the order they run):" : "VLB IDE controllers:");
    flush_all();
    for (k = 1, stop = 0; k <= PROBE_RUNS; k++)
        for (i = 0; probes[i].name; i++) {
            const struct probe *p = &probes[i];
            if (p->run != k || stop) continue;
            if (only && !in_list(only, p->name)) continue;
            if (!only && p->cls == 'X' && safe_mode) {
                if (verbose) out_sub("%-8s %c  %s: skipped (/SAFE)", p->name, p->cls, p->chip);
                continue;
            }
            if (!only && p->cls == 'I' && no_ide) {
                if (verbose) out_sub("%-8s %c  %s: skipped (no IDE at 1F0h)", p->name, p->cls, p->chip);
                continue;
            }
            det[0] = 0;
            if (run_probe(p, det)) {
                if (!ip_found) {
                    ip_found = p;
                    strcpy(chip, exact_chip(p));
                    strcpy(detail, det);
                    *probe = p->name;
                }
                if (!nostop) stop = 1;     /* one VL-bus IDE controller per system */
            }
        }
    out_level(1);
    if (!ip_found)
        out_info("%s", safe_mode ? "No known controller identified (class X probes not run: /SAFE)."
                                 : "No known controller identified.");
    flush_all();
    return ip_found != 0;
}

/* The timing of the controller ip_vlb() found: with 'show' the "Controller
 * timing" section, otherwise nothing is printed. Returns 0 = nothing
 * found, 1 = its timing can't be read, 2 = read: 'act' and 'rec' are the
 * clock counts of the first timing line for that device (0-1 primary,
 * 2-3 secondary). 'vplevel' gets VLBPIO's level if its variable names this
 * chip, else -1. */
int ip_timing(int show, int dev, unsigned *act, unsigned *rec, int *vplevel)
{
    unsigned n;
    unsigned char d1 = (unsigned char)(dev & 1), sc = (unsigned char)(dev > 1);
    if (!ip_found) return 0;
    if (show) { show_timing(ip_found->name); flush_all(); }
    else { out_muted = 1; show_timing(ip_found->name); out_muted = 0; }
    *vplevel = vp_for(ip_found->name) ? vp_level : -1;
    if (!tp_n) return 1;
    for (n = 0; n < tp_n && (tp_sec[n] != sc || tp_drv[n] != d1); n++) ;     /* the drive's own line */
    if (n >= tp_n) for (n = 0; n < tp_n && tp_sec[n] != sc; n++) ;          /* the channel's */
    if (n >= tp_n) return 1;
    *act = tp_act[n]; *rec = tp_rec[n];
    return 2;
}

/* The level (0-5) the VLB Edition BIOS set at POST on the controller
 * ip_vlb() found, for the primary channel or (sec) the secondary, if
 * I13's table names that chip; else -1. The probe names in vlbide's chip
 * numbering (bi_vlb_names in biosinfo.c). */
int ip_bios_level(int sec)
{
    static const char *ids[16] = {
        "qdi", "adi2", "via", "via496", "cmd", "add2", "umc", "holtek",
        "lion3", "sis", "opti", "promise", "vic", "winbond", "2015pl", "sis407"
    };
    unsigned i;
    unsigned char bl, bh;
    if (!ip_found) return -1;
    for (i = 0; i < 16 && strcmp(ids[i], ip_found->name); i++) ;
    if (i >= 16 || !(sec ? bi_vlb_post2(i, &bl, &bh) : bi_vlb_post(i, &bl, &bh))) return -1;
    return bl;
}
#endif
