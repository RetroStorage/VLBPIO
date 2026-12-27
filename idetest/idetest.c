/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/*
 * IDETEST - simple DOS disk tester for VL-bus IDE controllers.
 *
 * Writes a file of pseudo-random data through DOS, once, then reads it
 * back and checks it on several read passes. /RAW does the same straight
 * on the IDE ports, into sectors no file uses (unpartitioned space, or
 * free FAT16 clusters); each sector's data is seeded from its own sector
 * number. If the drive has no file system DOS can use, IDETEST asks
 * whether to run the raw test instead. Reports the write speed and each pass's read speed (KB/s,
 * KB = 1024 bytes, as every speed here). Also times buffered reads,
 * register reads and a no-data command on the ports, and random reads
 * (on the ports in the raw test, through INT 13h in the file test), with
 * the 8253/8254 timer (0.84 us resolution). Before the tests it reports
 * the system, the BIOS, the IDE ports and drives, and the VL-bus IDE
 * controller, found with the shared probes (../common/probe.c and
 * ../common/detect.c, linked as a second object). /ATAINFO stops there.
 *
 * Sections: System, BIOS, Environment, IDE controllers, Drives, VLB IDE
 * controllers (and the controller's timing), Buffered reads, Bus Latency,
 * Seek Tests, Read/Write Tests, Summary.
 *
 * Build (16-bit real mode, large model: two objects are too big for one
 * segment), from this directory:
 *     wcc -bt=dos -ml -0 -os -wx -dPROBE_LIB -fo=probelib.obj ..\common\probe.c
 *     wcl -bt=dos -ml -0 -os -wx -zt256 -k8192 idetest.c probelib.obj
 *   (BUILD.BAT does both. Everything is 8086 code; the 186, 286 and 386
 *   instructions are only used where cpu_detect() found them.)
 *
 * Usage: IDETEST [drive] [MB] [passes] [/RAW] [/BLANK] [/SINGLE] [/U:nn] [/NOSEEK]
 *                [/P:n] [/NODRIVE] [/NO32] [/NOBIOS] [/NOSYS] [/PLAIN] [/LOG:file]
 *                [/ATAINFO] [/SAFE] [/DETECT:list] [/NOSTOP] [/V]
 *   /ATAINFO  only the report, System to VLB IDE controllers: no tests.
 *             Exit code 0 = a controller was identified, 2 = none. (Its
 *             old name, /PROBE, still works)
 *   /SAFE     only probe classes R (read-only) and I (IDE-port config
 *             sequences), and only the primary and secondary channels.
 *             Class X probes write to non-IDE I/O ports, which another
 *             card could decode
 *   /DETECT:x,y  look only for these chips (/DETECT:? lists them; the old
 *             name, /ONLY, still works); with /ATAINFO, no System, BIOS or
 *             Drives sections. /DETECT:none: no probe runs, the rest does
 *   /NOSTOP   keep probing after the first controller is identified
 *   /NOSYS    skip the System section (CPU, clock, FSB, caches, memory)
 *   /V        verbose: what each probe does, its raw register values, the
 *             IDENTIFY words. With /LOG each probe's subsection is on the
 *             disk before the probe runs, so after a hang the log shows
 *             which one it was
 *   drive     drive letter for the file test (default C)
 *   MB        file size in MB (default 30; with /RAW, test area, default 8)
 *   /RAW      the raw test on the IDE ports instead of a file
 *   /BLANK    the raw test, and a disk with no partition table may be
 *             written (from sector 63)
 *   /Y        go ahead with the raw write test without asking
 *   /SINGLE   the raw test with READ/WRITE SECTORS even when the drive has
 *             multiple mode
 *   passes    number of read passes after the one write (default 5)
 *   /U:nn     BIOS drive for the file test's random read test, hex (default 80)
 *   /NOSEEK   skip the random read test
 *   /CONTROLLER:x  the controller is x: no probe runs, and x goes into the CSV
 *             row. A chip's name (/DETECT:? lists them) or any other text
 *   /P:n      IDE device for the drive report (0-3, default from /U)
 *   /NODRIVE  skip the Drives section and the tests on the ports before
 *             the read/write test (buffered reads, bus latency)
 *   /NO32     skip the 32-bit data-port test *   /NOBIOS   skip the BIOS section (INT 13h owner, option ROMs, disk limits)
 *   /PLAIN    plain text output, no progress bars
 *   /LOG:file append a plain-text report to a file
 *   /CSV:file append one row of results to a CSV file. The controller and
 *             its active / recovery times (ns) come from the probes; what
 *             they can't tell is asked for (the controller from a list of
 *             the cards no probe finds), or given with /CONTROLLER:text
 *             /AT:ns /RT:ns. Times nobody gives are estimated from the
 *             data-port time
 *
 * Timing covers only the DOS read/write/commit calls, not the time spent
 * generating or checking the data. Run from a plain DOS boot without a
 * disk cache (SMARTDRV), or the read figures measure the cache.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <signal.h>
#include <dos.h>
#include <conio.h>
#include <io.h>
#include <i86.h>

#include <stdarg.h>

#define BUFSZ   32768u                  /* bytes per DOS call */
#define DWORDS  (BUFSZ / 4)
#define PIT_HZ  1193182.0

static unsigned long buf[DWORDS];
static char path[] = "C:\\IDETEST.TMP";
static int file_open = -1;              /* handle while the test file is open */
static int file_made = 0;
static int pit_mode2 = 0;
static int plain = 0;                   /* /PLAIN: no progress bars on screen */
static FILE *logf = 0;                  /* /LOG:file: plain report appended here */
#include "../common/logchk.c"      /* write errors on the log and the CSV */
#include "../common/version.h"     /* build_id() */

/* Text for both the screen and the log. */
/* From the tests on the ports to the end of the run, log text is kept in
 * memory (log_hold) and written out when IDETEST finishes: no disk writes
 * for the log while the tests run (they could land on the drive under
 * test, or its controller, mid-test), and none into free clusters of a
 * FAT volume the raw test is writing. */
static int log_hold = 0;
static char held[32000];
static unsigned held_n = 0;
static unsigned long held_lost = 0;     /* bytes that didn't fit */

/* The log's half of the report (wrap.c). */
static void out_log(const char *s)
{
    unsigned l;
    if (!logf) return;
    if (!log_hold) { fputs(s, logf); fflush(logf); log_check(); return; }
    l = (unsigned)strlen(s);
    if (held_n + l < sizeof held) { memcpy(held + held_n, s, l); held_n += l; }
    else held_lost += l;
}

static void log_release(void)
{
    log_hold = 0;
    if (logf && held_n) { fwrite(held, 1, held_n, logf); fflush(logf); log_check(); }
    if (logf && held_lost)
        fprintf(logf, "* %lu bytes of report text didn't fit in the memory the log is held in "
            "during the tests, and are missing above.\n", held_lost);
    held_n = 0; held_lost = 0;
}

/* The end of the run: the held log text, then close the log. */
static int it_close(int rc)
{
    log_release();
    return log_close(rc);
}

#include "../common/wrap.c"         /* the report's line types, screen and log */

/* The probe library's text (../common/probe.c, the second object) comes
 * here, so it goes to the same log, held with the rest while the raw
 * test writes. it_flush() puts what has been said onto the disk (DOS 3.3+
 * commit), so it survives a hang in the next probe. */
void it_log(const char *s) { out_log(s); }
void it_flush(void)
{
    union REGS r;
    fflush(stdout);
    if (!logf || log_hold) return;
    fflush(logf);
    log_check();
    if (!logf) return;
    r.h.ah = 0x68; r.x.bx = fileno(logf);
    int86(0x21, &r, &r);
}

/* In ../common/probe.c, built as the second object (PROBE_LIB). */
void ip_setup(int verb, int safe);
void ip_system(void);
void ip_bios(void);
unsigned ip_i13_rom(void);
unsigned ip_fsb10(void);
void ip_ports(void);
int ip_drives(void);
int ip_xtide(unsigned base);
const char *ip_known(const char *name);
void ip_list(void);
int ip_vlb(const char *only, int nostop, char *chip, char *detail, const char **probe);
int ip_timing(int show, int dev, unsigned *act, unsigned *rec, int *vplevel);
int ip_bios_level(int sec);

#include "../common/xtide.h"        /* XT-IDE cards: RG() is an ATA register's port on any card */
#include "../common/media.c"        /* SD adapter / CompactFlash / SATA / SSD / rotating */

/* ------------------------------------------------------------------ */
/* CPU class, and the port transfers that suit it. IDETEST is built for  */
/* the 8086 (-0); the instructions below that need more are given as    */
/* bytes and only run on a CPU that has them:                           */
/*   rep insw / rep outsw (F3 6D, F3 6F)   80186/188, NEC V20/V30, later */
/*   smsw ax (0F 01 E0)                    286 and later                 */
/*   rep insd / rep outsd (F3 66 6D/6F)    386 and later                 */
/* An 8086/8088 moves the data port with an in/stosw or lodsw/out loop.  */
/* ------------------------------------------------------------------ */
void rep_insw(void far *b, unsigned port, unsigned n);
#pragma aux rep_insw = "cld" 0xF3 0x6D parm [es di] [dx] [cx] modify [di cx];
void rep_insd(void far *b, unsigned port, unsigned n);
#pragma aux rep_insd = "cld" 0xF3 0x66 0x6D parm [es di] [dx] [cx] modify [di cx];
/* in ax,dx / stosw / loop back (ED AB E2 FC) */
void loop_inw(void far *b, unsigned port, unsigned n);
#pragma aux loop_inw = "cld" 0xED 0xAB 0xE2 0xFC parm [es di] [dx] [cx] modify [ax di cx];
unsigned get_msw(void);
#pragma aux get_msw = 0x0F 0x01 0xE0 value [ax];
/* Data-port writes for the raw test. OUTS and LODSW take DS:SI and the
 * buffer is in a far segment (large model), so DS is swapped for them. */
void rep_outsw(void far *b, unsigned port, unsigned n);
#pragma aux rep_outsw = "push ds" "push es" "pop ds" "cld" 0xF3 0x6F "pop ds" parm [es si] [dx] [cx] modify [si cx];
void rep_outsd(void far *b, unsigned port, unsigned n);
#pragma aux rep_outsd = "push ds" "push es" "pop ds" "cld" 0xF3 0x66 0x6F "pop ds" parm [es si] [dx] [cx] modify [si cx];
/* lodsw / out dx,ax / loop back (AD EF E2 FC) */
void loop_outw(void far *b, unsigned port, unsigned n);
#pragma aux loop_outw = "push ds" "push es" "pop ds" "cld" 0xAD 0xEF 0xE2 0xFC "pop ds" parm [es si] [dx] [cx] modify [ax si cx];
unsigned get_flags(void);
#pragma aux get_flags = "pushf" "pop ax" value [ax];
void set_flags(unsigned f);
#pragma aux set_flags = "push ax" "popf" parm [ax];
/* INSB (6Ch) then NOP (90h), with SF = OF = 0. A CPU with INS reads one
 * byte from port 'port' to ES:DI and moves DI on. An 8086/8088 has no
 * INS: there 60h-6Fh act as 70h-7Fh, so 6Ch is JL with a displacement of
 * 90h, not taken because SF = OF, and DI stays where it was. */
unsigned ins_probe(void far *b, unsigned port);
#pragma aux ins_probe = "cld" "xor ax,ax" 0x6C 0x90 parm [es di] [dx] value [di] modify [ax];

/* 0 = 8086/8088, 1 = 80186/188 or NEC V20/V30, 2 = 286, 3 = 386 or later */
static int cpu_cls = 0;
static const char *cpu_names[4] = {
    "8086/8088: no INS/OUTS, so the data port is moved with an IN/OUT loop",
    "80186/188 or NEC V20/V30: REP INSW/OUTSW, no 32-bit transfers",
    "286: REP INSW/OUTSW, no 32-bit transfers",
    "386 or later: REP INSW/OUTSW"
};

static int cpu_detect(void)
{
    static unsigned char scratch[4];
    unsigned f = get_flags(), t;
    set_flags(f & 0x0FFF); t = get_flags(); set_flags(f);
    if ((t & 0xF000) == 0xF000)                 /* 8086, 80186 and the NEC chips keep bits 12-15 set */
        return ins_probe((void far *)scratch, 0x61) != FP_OFF((void far *)scratch) ? 1 : 0;
    set_flags(f | 0x7000); t = get_flags(); set_flags(f);
    return (t & 0x7000) ? 3 : 2;                /* a 286 in real mode keeps bits 12-14 clear */
}

/* 16-bit data-port transfers of n words, the fastest way this CPU has; on
 * an XT-IDE card two bytes a word */
static void in16(void far *b, unsigned port, unsigned n)
{
    if (xt_base && port == xt_base) xt_in16(b, n);
    else if (cpu_cls) rep_insw(b, port, n); else loop_inw(b, port, n);
}
static void out16(void far *b, unsigned port, unsigned n)
{
    if (xt_base && port == xt_base) xt_out16(b, n);
    else if (cpu_cls) rep_outsw(b, port, n); else loop_outw(b, port, n);
}

/* ------------------------------------------------------------------ */
/* Timer: channel 0 in mode 2 counts down by 1 per 1/1193182 s, so the */
/* latched count plus the BIOS tick count gives a 32-bit timestamp.    */
/* ------------------------------------------------------------------ */
static void pit_start(void)
{
    _disable();
    outp(0x43, 0x34);                   /* channel 0, lo/hi byte, mode 2 */
    outp(0x40, 0); outp(0x40, 0);       /* divisor 65536: still 18.2 Hz */
    _enable();
    pit_mode2 = 1;
}

static void pit_stop(void)
{
    if (!pit_mode2) return;
    _disable();
    outp(0x43, 0x36);                   /* back to mode 3, as the BIOS sets it */
    outp(0x40, 0); outp(0x40, 0);
    _enable();
    pit_mode2 = 0;
}

/* The BIOS tick count at 40:6Ch went back during a run on the board (the
 * 1 MB file test's close measured -0.45 s), so now() never returns less
 * than it did last time: time while the count is set back counts as none.
 * clk_back_n and clk_back_max say how often and how far, for the Summary. */
static unsigned long clk_last = 0, clk_bias = 0, clk_back_max = 0;
static unsigned clk_back_n = 0;

static unsigned long now(void)
{
    unsigned char lo, hi, irr;
    unsigned long t, v;
    unsigned in_tick;
    _disable();
    outp(0x43, 0x00);                   /* latch channel 0 */
    lo = (unsigned char)inp(0x40);
    hi = (unsigned char)inp(0x40);
    t = *(volatile unsigned long far *)MK_FP(0x40, 0x6C);
    outp(0x20, 0x0A);                   /* PIC: read IRR */
    irr = (unsigned char)inp(0x20);
    _enable();
    in_tick = (unsigned)(0u - (((unsigned)hi << 8) | lo));
    if ((irr & 1) && in_tick < 0x8000u) t++;    /* counter wrapped, IRQ 0 not serviced yet */
    v = (t << 16) + in_tick + clk_bias;  /* wraps after ~1 hour: fine for differences */
    if (clk_last && (long)(v - clk_last) < 0) {
        unsigned long back = clk_last - v;
        clk_bias += back; v += back;
        clk_back_n++;
        if (back > clk_back_max) clk_back_max = back;
    }
    clk_last = v;
    return v;
}

static double secs(unsigned long units) { return (double)units / PIT_HZ; }

/* ------------------------------------------------------------------ */
/* Figures kept for the summary at the end                             */
/* ------------------------------------------------------------------ */
#define WR_CAP 512u
#define RD_CAP 512u
static unsigned wr_kbs[WR_CAP], rd_kbs[RD_CAP];     /* speed of single 32 KB transfers, KB/s */
static unsigned wr_n = 0, rd_n = 0, wr_stride = 1, rd_stride = 1;
static unsigned long wr_seen = 0, rd_seen = 0;
static unsigned long seek_rnd[200];                  /* random seek times, timer units */
static unsigned seek_rnd_n = 0;
static double sum_reg_ns = 0;                        /* one read of the status register */
static double sum_cmd_us = 0;                        /* one CHECK POWER MODE command */
static double dp_ns = 0;                             /* data port: ns per 16-bit word */
static double dp32_ns = 0;                           /* data port: ns per 32-bit dword read */
static double wp_ns = 0, wp32_ns = 0;                /* WRITE BUFFER: ns per word and per dword */
static double sm[3][4];                              /* min, max, avg, median: random seek, write, read */
static int smok[3];
static char g_model[41], g_fw[9], g_serial[21], g_media[28];       /* from the drive report, for the CSV row */
static int g_udma = -1;                              /* highest UDMA mode the drive has, -1 none */
static char g_card[112], g_at[16], g_rt[16];          /* controller and timing, from the probes */
static int g_vplevel = -1;                           /* VLBPIO's level, if its variable names this chip */
static unsigned g_fsb10 = 0;                         /* VL-bus clock in tenths of MHz, from the probe library */
static int g_ctl = 0;                                /* 0 not found, 1 chip known, 2 timing known too */
static char g_pick[128];                              /* the card picked from the list when no probe found one (/CSV) */

/* Which PIO mode a read speed looks like. Douglar's ranges of 2026-11-16,
 * in MB/s: PIO 0 1.5-2.5, PIO 1 2.5-4.0, PIO 2 4.0-6.0, PIO 3 6.0-8.0,
 * PIO 4 8.0-20.0, here in KB/s. Below the first it is slower than PIO 0,
 * above the last faster than PIO 4. The fastest read figure of the run is
 * the one judged, whatever its block size. */
static const unsigned like_lim[6] = { 1536, 2560, 4096, 6144, 8192, 20480 };
static double like_kbs = 0;
static char like_src[40];
static int g_like = -2;                              /* 0-4, 5 = faster than PIO 4, -1 = slower than PIO 0, -2 no figure */

static int like_pio(double kbs)
{
    int k;
    for (k = 0; k < 6 && kbs >= like_lim[k]; k++) ;
    return k - 1;
}

static void like_note(double kbs, const char *src)
{
    int n;
    if (kbs <= like_kbs) return;
    like_kbs = kbs;
    strncpy(like_src, src, sizeof like_src - 1);
    like_src[sizeof like_src - 1] = 0;
    n = (int)strlen(like_src);
    if (n && like_src[n - 1] == ':') like_src[n - 1] = 0;
}

/* One 32 KB transfer took 'units' timer units. When there are more
 * transfers than room, every wr_stride-th / rd_stride-th one is kept. */
static void sample(int rd, unsigned long units)
{
    unsigned long k = units ? (unsigned long)(32.0 * PIT_HZ / (double)units) : 65535UL;
    if (k > 65535UL) k = 65535UL;
    if (rd) { if (rd_seen++ % rd_stride == 0 && rd_n < RD_CAP) rd_kbs[rd_n++] = (unsigned)k; }
    else    { if (wr_seen++ % wr_stride == 0 && wr_n < WR_CAP) wr_kbs[wr_n++] = (unsigned)k; }
}

/* ------------------------------------------------------------------ */
/* Clean-up on exit or Ctrl-C                                          */
/* ------------------------------------------------------------------ */
static int raw_mult_restore(void);

static void cleanup(void)
{
    raw_mult_restore();
    if (file_open >= 0) { _dos_close(file_open); file_open = -1; }
    if (file_made) { remove(path); file_made = 0; }
    pit_stop();
}

static volatile int raw_active = 0;     /* the raw test is running */
static volatile int break_req = 0;      /* Ctrl-C seen during the raw test */

static void on_break(int sig)
{
    (void)sig;
    if (raw_active) {                   /* finish the block and put it back first */
        break_req = 1;
        signal(SIGINT, on_break);
        return;
    }
    {
        int had = file_made;            /* only the file test makes one */
        cleanup();
        printf(had ? "\nInterrupted: test file removed.\n" : "\nInterrupted.\n");
    }
    exit(3);
}

/* ------------------------------------------------------------------ */
/* Data                                                                */
/* ------------------------------------------------------------------ */
static unsigned long rng;

static unsigned long next(void)         /* xorshift32 */
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static void fill(void)
{
    unsigned i;
    for (i = 0; i < DWORDS; i++) buf[i] = next();
}

static int dos_commit(int h)            /* INT 21h AH=68h: flush to disk */
{
    union REGS r;
    r.h.ah = 0x68;
    r.x.bx = (unsigned)h;
    intdos(&r, &r);
    return r.x.cflag ? -1 : 0;
}

static int smartdrv_present(void)
{
    union REGS r;
    r.x.ax = 0x4A10; r.x.bx = 0; r.x.cx = 0;
    int86(0x2F, &r, &r);
    return r.x.ax == 0xBABE;
}

/* ------------------------------------------------------------------ */
/* Progress bars: one screen line per pass, redrawn in place with \r.  */
/* The write fills the left half of the bar, the read the right half.  */
/* When the pass ends, the bar is redrawn full, the verify result     */
/* inside, the speed after it, and the line is kept.                   */
/* ------------------------------------------------------------------ */
#define BARW     46                     /* characters inside [ ] */
#define FULL     '\xDB'                 /* CP437 full block */
#define EMPTY    '\xB0'                 /* CP437 light shade */

static char label[16];                  /* "Pass  1/5 " etc. */
static int last_pos = -1;

/* Draw a bar: 'pos' of BARW cells filled, then 'status' after the bar. */
static void bar_draw(int pos, const char *status)
{
    char line[80];
    int i, n;
    if (plain) return;
    n = sprintf(line, "%-10s[", label);
    for (i = 0; i < BARW; i++) line[n++] = (char)(i < pos ? FULL : EMPTY);
    line[n++] = ']'; line[n++] = ' ';
    for (i = 0; status[i] && n < 79; i++) line[n++] = status[i];
    while (n < 79) line[n++] = ' ';     /* clear what the last draw left */
    line[n] = 0;
    printf("\r%s", line);
    fflush(stdout);
}

/* Progress during a pass: done/total units, current phase and its rate. */
static void bar_progress(unsigned long done, unsigned long total, const char *phase, double rate)
{
    char st[32];
    int pos = (int)(done * BARW / total);
    if (plain) return;
    if (pos == last_pos && done != total) return;
    last_pos = pos;
    sprintf(st, "%s %6.0f KB/s", phase, rate);
    bar_draw(pos, st);
}

/* A finished bar: 'text' centred inside a full bar ("* Validated *"),
 * 'after' (the speed) after it, line kept. */
static void bar_done(const char *text, const char *after)
{
    char line[80];
    int i, n, tl = (int)strlen(text), lead;
    if (tl > BARW) tl = BARW;
    lead = (BARW - tl) / 2;
    n = sprintf(line, "%-10s[", label);
    for (i = 0; i < BARW; i++) {
        if (i >= lead && i < lead + tl) line[n++] = text[i - lead];
        else line[n++] = FULL;
    }
    line[n++] = ']'; line[n++] = ' ';
    for (i = 0; after[i] && n < 79; i++) line[n++] = after[i];
    while (n < 79) line[n++] = ' ';
    line[n] = 0;
    printf("\r%s\n", line);
    last_pos = -1;
}

struct pass { unsigned long seed; double wr, rd; unsigned long bad; unsigned long first_bad; };

/* The file test: the file is written once, 'chunks' x 32 KB from the seed,
 * then read back and checked on every read pass. Both return 0, or -1 on
 * a DOS error (message printed). The file is removed by cleanup(). */
static int file_write(unsigned long chunks, struct pass *p)
{
    unsigned long c, t0, t_io = 0, d;
    unsigned n;

    if (_dos_creat(path, _A_NORMAL, &file_open)) { out_info("\ncannot create %s", path); file_open = -1; return -1; }
    file_made = 1;
    rng = p->seed;
    for (c = 0; c < chunks; c++) {
        fill();
        t0 = now();
        if (_dos_write(file_open, buf, BUFSZ, &n) || n != BUFSZ) {
            out_info("\nwrite failed at %lu KB (disk full?)", c * (BUFSZ / 1024));
            return -1;
        }
        d = now() - t0;
        t_io += d;
        sample(0, d);
        bar_progress(c + 1, chunks, "Write", (double)(c + 1) * BUFSZ / 1024.0 / secs(t_io ? t_io : 1));
    }
    t0 = now();
    dos_commit(file_open);
    _dos_close(file_open);
    file_open = -1;
    t_io += now() - t0;
    p->wr = (double)chunks * BUFSZ / 1024.0 / secs(t_io);
    return 0;
}

static int file_read(unsigned long chunks, struct pass *p)
{
    unsigned long c, t0, t_io = 0, d;
    unsigned n, i;

    if (_dos_open(path, 0, &file_open)) { out_info("\ncannot reopen %s", path); file_open = -1; return -1; }
    rng = p->seed;
    p->bad = 0; p->first_bad = 0;
    for (c = 0; c < chunks; c++) {
        t0 = now();
        if (_dos_read(file_open, buf, BUFSZ, &n) || n != BUFSZ) {
            out_info("\nread failed at %lu KB", c * (BUFSZ / 1024));
            return -1;
        }
        d = now() - t0;
        t_io += d;
        sample(1, d);
        for (i = 0; i < DWORDS; i++) {
            if (buf[i] != next()) {
                if (!p->bad) p->first_bad = c * BUFSZ + i * 4UL;
                p->bad++;
            }
        }
        bar_progress(c + 1, chunks, "Read ", (double)(c + 1) * BUFSZ / 1024.0 / secs(t_io ? t_io : 1));
    }
    _dos_close(file_open);
    file_open = -1;
    p->rd = (double)chunks * BUFSZ / 1024.0 / secs(t_io);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Environment: Windows, SMARTDRV, V86 mode                            */
/* ------------------------------------------------------------------ */
static int in_windows = 0;              /* enhanced-mode Windows: ports and timer virtualised */

/* Windows running, in any mode? (INT 2Fh 1600h: enhanced mode; 4680h:
 * real or standard mode.) Asked before the test is chosen: under Windows
 * the ports are virtualised, so the raw test gives way to the file test. */
static int windows_running(void)
{
    union REGS r;
    r.x.ax = 0x1600;
    int86(0x2F, &r, &r);
    if (r.h.al != 0x00 && r.h.al != 0x80) return 1;
    r.x.ax = 0x4680;
    int86(0x2F, &r, &r);
    return r.x.ax == 0;
}

static void environment(void)
{
    union REGS r;
    out_sect("Environment:");
    r.x.ax = 0x1600;                    /* Windows enhanced mode installation check */
    int86(0x2F, &r, &r);
    if (r.h.al != 0x00 && r.h.al != 0x80) {
        in_windows = 1;
        if (r.h.al == 0x01 || r.h.al == 0xFF) out_kv("Windows", "Windows/386 2.x is running");
        else out_kv("Windows", "%u.%02u enhanced mode is running", r.h.al, r.h.ah);
        out_kv("WARNING", "Windows traps the disk ports and the timer. Results are not "
            "meaningful, and the direct drive tests are skipped. Run from plain DOS.\n");
    } else {
        r.x.ax = 0x4680;                /* Windows real or standard mode */
        int86(0x2F, &r, &r);
        if (r.x.ax == 0) { in_windows = 1; out_kv("Windows", "real or standard mode is running; direct drive tests skipped"); }
        else out_kv("Windows", "not running\n");
    }
    if (smartdrv_present()) out_kv("SMARTDRV", "loaded. WARNING: read speeds will measure its cache\n");
    else out_kv("SMARTDRV", "not loaded\n");
    out_kv("CPU", "%s\n", cpu_names[cpu_cls]);
    if (cpu_cls >= 2 && (get_msw() & 1))
        out_kv("CPU mode", "virtual 8086 (EMM386, QEMM or similar). Timing still works, "
            "but I/O can be slower than from real mode\n");
    else out_kv("CPU mode", "real mode\n");
}

/* ------------------------------------------------------------------ */
/* Drive report: IDENTIFY DEVICE and a data-port speed test, done      */
/* straight on the IDE ports. Device 0-3 = primary master, primary     */
/* slave, secondary master, secondary slave.                           */
/* ------------------------------------------------------------------ */
static unsigned id[256];

/* With /XTIDE devices 0 and 1 are the XT-IDE card's master and slave. */
static unsigned dev_base(int dev) { return xt_base ? xt_base : dev < 2 ? 0x1F0 : 0x170; }
static unsigned dev_ctl(int dev)  { return xt_base ? xt_ctl() : dev < 2 ? 0x3F6 : 0x376; }
static const char *dev_name(int dev)
{
    static const char *names[4] = { "primary master", "primary slave", "secondary master", "secondary slave" };
    if (xt_base) return dev ? "XT-IDE slave" : "XT-IDE master";
    return names[dev];
}
static unsigned char dev_sel(int dev) { return (unsigned char)((dev & 1) ? 0xB0 : 0xA0); }

static int wait_status(unsigned ctl, unsigned char mask, unsigned char want, unsigned ticks)
{
    unsigned long t0 = *(volatile unsigned long far *)MK_FP(0x40, 0x6C);
    unsigned char st;
    for (;;) {
        st = (unsigned char)inp(ctl);
        if (!(st & 0x80) && (st & mask) == want) return st;
        if (!(st & 0x80) && (st & 0x01)) return -1;                     /* error */
        if (*(volatile unsigned long far *)MK_FP(0x40, 0x6C) - t0 > ticks) return -1;
    }
}

/* Send a command with no parameters (or READ SECTORS of CHS 0/0/1) and
 * wait for DRQ. Returns 0 when data is ready. */
/* Right after a command is written the status can still be the old one.
 * An old drive that aborted its last command (say the BIOS's INITIALIZE
 * DRIVE PARAMETERS, when the CMOS drive type is wrong) still shows ERR,
 * and takes longer than 400 ns to raise BSY: a Seagate ST3290A, after the
 * IDENTIFY of its absent slave was aborted, took longer than 4,000 status
 * reads (6 ms on a slow port). Wait until BSY or DRQ shows, or ERR is gone,
 * for up to two to three timer ticks (110-165 ms), before the status is
 * trusted. A command the drive aborts costs that wait once. */
static void cmd_settle(unsigned c)
{
    unsigned long t0 = *(volatile unsigned long far *)MK_FP(0x40, 0x6C);
    unsigned char st;
    for (;;) {
        st = (unsigned char)inp(c);
        if ((st & 0x88) || !(st & 0x01)) break;
        if (*(volatile unsigned long far *)MK_FP(0x40, 0x6C) - t0 > 2) break;
    }
}

static int dev_command(int dev, unsigned char cmd)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev);
    outp(RG(b, 6), dev_sel(dev));
    inp(c); inp(c); inp(c); inp(c);
    if (wait_status(c, 0x40, 0x40, 18) < 0) return -1;                   /* DRDY */
    outp(RG(b, 2), 1); outp(RG(b, 3), 1); outp(RG(b, 4), 0); outp(RG(b, 5), 0);      /* 1 sector, CHS 0/0/1 */
    outp(RG(b, 7), cmd);
    inp(c); inp(c); inp(c); inp(c);
    cmd_settle(c);
    return wait_status(c, 0x08, 0x08, 182) < 0 ? -1 : 0;                  /* DRQ */
}

static void id_text(char *out, int w, int nw)
{
    int i, n = 0;
    for (i = 0; i < nw; i++) { out[n++] = (char)(id[w + i] >> 8); out[n++] = (char)id[w + i]; }
    out[n] = 0;
    for (i = 0; i < n; i++) if (out[i] < 32 || out[i] > 126) out[i] = '?';
    while (n && out[n - 1] == ' ') out[--n] = 0;
    for (i = 0; out[i] == ' '; i++) ;
    if (i) memmove(out, out + i, strlen(out + i) + 1);
}

static int top_bit(unsigned v) { int n = -1; while (v) { n++; v >>= 1; } return n; }

static unsigned pit_count(void)         /* raw channel 0 count (mode 2 counts down) */
{
    unsigned char lo, hi;
    outp(0x43, 0x00);
    lo = (unsigned char)inp(0x40); hi = (unsigned char)inp(0x40);
    return ((unsigned)hi << 8) | lo;
}

/* Time one sector moved through the data port, 'tries' times; returns
 * the fastest, in timer units (0 on failure). dword: 0 = 16-bit, 1 =
 * 32-bit. */
static unsigned time_sector(int dev, int dword, unsigned tries, unsigned *drained)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev), k, best = 0xFFFF, c0, c1, left;
    unsigned char far *dst = (unsigned char far *)buf + (dword ? 512 : 0);
    *drained = 0;
    for (k = 0; k < tries; k++) {
        if (dev_command(dev, 0x20)) return 0;
        _disable();
        c0 = pit_count();
        if (dword) rep_insd(dst, b, 128); else in16(dst, b, 256);
        c1 = pit_count();
        _enable();
        if ((unsigned)(c0 - c1) < best) best = (unsigned)(c0 - c1);
        for (left = 0; (inp(c) & 0x88) == 0x08 && left < 512; left++) (void)xt_inw(b);   /* drain */
        if (left > *drained) *drained = left;
        inp(RG(b, 7));
    }
    return best;
}

/* Time one sector written through the data port with WRITE BUFFER (E8h),
 * 'tries' times; returns the fastest, in timer units. It goes to the
 * drive's sector buffer only, never to the media, so it costs no wear.
 * 0 when the drive refuses the command (it's optional before ATA-4).
 * *left: the most words the drive still wanted after the transfer (a
 * 32-bit write that moved only 16 bits leaves it half-filled). */
static unsigned time_wbuf(int dev, int dword, unsigned tries, unsigned *left)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev), k, best = 0xFFFF, c0, c1, n;
    unsigned char far *src = (unsigned char far *)buf;
    *left = 0;
    for (k = 0; k < tries; k++) {
        if (dev_command(dev, 0xE8)) { inp(RG(b, 7)); return 0; }
        _disable();
        c0 = pit_count();
        if (dword) rep_outsd(src, b, 128); else out16(src, b, 256);
        c1 = pit_count();
        _enable();
        inp(c); inp(c); inp(c); inp(c);
        for (n = 0; (inp(c) & 0x88) == 0x08 && n < 512; n++) xt_outw(b, 0);   /* fill the rest */
        if (n > *left) *left = n;
        if (wait_status(c, 0x08, 0x00, 18) < 0) { inp(RG(b, 7)); return 0; }
        inp(RG(b, 7));
        if ((unsigned)(c0 - c1) < best) best = (unsigned)(c0 - c1);
    }
    return best;
}

/* READ BUFFER (E4h) into 'dst', 16-bit: what the last WRITE BUFFER left.
 * -1 when the drive refuses it. */
static int read_wbuf(int dev, void far *dst)
{
    unsigned b = dev_base(dev);
    if (dev_command(dev, 0xE4)) { inp(RG(b, 7)); return -1; }
    in16(dst, b, 256);
    inp(RG(b, 7));
    return 0;
}

static int io32 = 0;                    /* set by the data-port test: 1 = 32-bit data-port I/O works */
static const char *xfer_bits(void) { return xt_base ? "8-bit" : io32 ? "32-bit" : "16-bit"; }
static int drv_ok = 0;                  /* set by the drive report: IDENTIFY answered */
static int is_ssd = 0;                  /* set by the drive report: flash, not a disk */
static unsigned long drv_sectors = 0;   /* the drive's size from IDENTIFY (28-bit range) */

/* The Media text: see common/media.c. */
static const char *media(void)
{
    int flash;
    const char *k = media_kind(id, &flash);
    if (flash) is_ssd = 1;
    return k;
}

/* After the card is picked as a Winbond W83759F: the nearest jumper
 * setting for that time (W83759A data sheet, 1995, Table 7: W83759 mode,
 * read/write cycle in VL-bus clocks by the SP1 and MD1/MD0 straps).
 * The word time less ~200 ns of bus and CPU overhead, measured on
 * Douglar's Am5x86-133 board (a W83759A on strap mode 0 with SP1 set,
 * 31 clocks, 930 ns, took 1129 ns per word), gives the clocks. Below
 * about 550 ns the time stops following the clocks (a VT83C461 took
 * 416 ns at 8 clocks and 442 ns at 13), so no guess is made there. */
static void winbond_guess(void)
{
    static const unsigned char cyc[2][4] = { { 22, 19, 13, 9 }, { 31, 27, 19, 13 } };
    static const char *mode[4] = { "mode 0 (MD1, MD0 off)", "mode 0+ (MD0 on)", "mode 1 (MD1 on)", "mode 2 (MD1, MD0 on)" };
    double clk, d, best = 1e9;
    int sp, m, bs = 0, bm = 0, only = -1;
    if (!g_fsb10 || dp_ns < 550) return;
    if (strstr(g_pick, "VLB > 33 MHz")) only = 1;      /* SP1, as answered */
    else if (strstr(g_pick, "VLB <= 33 MHz")) only = 0;
    clk = (dp_ns - 200.0) * g_fsb10 / 10000.0;
    for (sp = 0; sp < 2; sp++)
        for (m = 0; m < 4; m++) {
            if (only >= 0 && sp != only) continue;
            d = clk - cyc[sp][m];
            if (d < 0) d = -d;
            if (d < best) { best = d; bs = sp; bm = m; }
        }
    out_info("Winbond W83759F: %.0f clocks is nearest %s with the over-33 MHz "
        "strap (SP1) %s, %u clocks. Its fastest is mode 2 with SP1 off, 9 clocks.\n",
        clk, mode[bm], bs ? "on" : "off", cyc[bs][bm]);
}

/* The data-port lines of the drive report, shown in the Bus Latency
 * section: the 16-bit transfer first, then the 32-bit results. Each has
 * its label; an empty one continues the line above. */
static char dp_line[6][96];
static const char *dp_lab[6];
static int dp_lines = 0;
static const char *drv_why = 0;         /* why the drive report stopped, if it did */

static void dp_add(const char *lab, const char *fmt, ...)
{
    va_list ap;
    if (dp_lines >= 6) return;
    dp_lab[dp_lines] = lab;
    va_start(ap, fmt);
    vsprintf(dp_line[dp_lines++], fmt, ap);
    va_end(ap);
}

/* IDENTIFY of the drive under test, for the tests and the CSV row, and
 * the data-port speed. Prints nothing: the Drives section has shown the
 * drive, and dp_line[] goes into Bus Latency. */
static void drive_report(int dev, int no32)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev), t16, t32 = 0, dr16, dr32 = 0, i;
    char line[80];
    double ns16, ns32 = 0;
    int lba;

    if (in_windows) { drv_why = "skipped under Windows"; return; }
    if (inp(RG(b, 7)) == 0xFF) { drv_why = "no IDE ports there"; return; }
    outp(c, 0x0A);                                         /* nIEN: no IRQs while we poll */
    if (dev_command(dev, 0xEC)) { drv_why = "no answer to IDENTIFY"; outp(c, 0x08); return; }
    for (i = 0; i < 256; i++) id[i] = xt_inw(b);
    inp(RG(b, 7));
    drv_ok = 1;

    id_text(g_model, 27, 20); id_text(g_fw, 23, 4);
    id_text(g_serial, 10, 10);
    if ((id[53] & 4) && (id[88] & 0x7F)) g_udma = top_bit(id[88] & 0x7F);
    lba = (id[83] & 0xC400) == 0x4400 ? 48 : (id[49] & 0x0200) ? 28 : 0;
    if (lba == 48 && !id[102] && !id[103]) drv_sectors = id[100] | ((unsigned long)id[101] << 16);
    if (!drv_sectors && lba) drv_sectors = id[60] | ((unsigned long)id[61] << 16);
    strncpy(g_media, media(), sizeof g_media - 1);

    /* Data-port speed: sector 0 (CHS 0/0/1) is read again and again, so it
     * comes from the drive's buffer and only the host side is timed. */
    t16 = time_sector(dev, 0, 32, &dr16);
    if (!t16) { dp_add("16bit xfer", "could not read sector 0"); outp(c, 0x08); return; }
    ns16 = t16 * 1e9 / PIT_HZ / 256;
    dp_ns = ns16;
    dp_add("16bit xfer", "%.0f ns/word   %.0f KB/s%s", ns16, 2e9 / ns16 / 1024.0,
           xt_base ? "   (two bytes: an 8-bit card)" : "");

    if (!no32 && cpu_cls < 3)
        dp_add("32bit xfer", "not tested: it needs a 386");
    else if (!no32) {
        int bad = 0;
        do {
            t32 = time_sector(dev, 1, 32, &dr32);
            if (!t32) break;
            ns32 = t32 * 1e9 / PIT_HZ / 128;
            bad = dr32 >= 64 ? 1
                : _fmemcmp((unsigned char far *)buf, (unsigned char far *)buf + 512, 512) ? 2 : 0;
            if (!bad) {
                double pct = (ns16 * 2 / ns32 - 1) * 100;    /* one dword against two words */
                io32 = 1;
                dp32_ns = ns32;
                dp_add("32bit xfer", "%.0f ns/dword  %.0f KB/s", ns32, 4e9 / ns32 / 1024.0);
                if (pct >= 0) dp_add("Comparison", "32-bit dword reads are +%.0f%% faster than "
                    "two 16-bit words", pct);
                else dp_add("Comparison", "32-bit dword reads are %.0f%% slower than "
                    "two 16-bit words", -pct);
                break;
            }
            dp_add("32bit xfer", bad == 1 ? "NOT supported: each read moved only 16 bits"
                                          : "reads return different data: not usable");
        } while (0);
    }
    /* Data-port writes: WRITE BUFFER, which fills the drive's buffer
     * and nothing else. Sector 0's data from the reads above is sent. */
    {
        unsigned tw, left;
        double ns;
        tw = time_wbuf(dev, 0, 32, &left);
        if (!tw || left)
            dp_add("16bit write", "not tested: the drive refused WRITE BUFFER");
        else {
            ns = tw * 1e9 / PIT_HZ / 256;
            wp_ns = ns;
            dp_add("16bit write", "%.0f ns/word   %.0f KB/s   (WRITE BUFFER)", ns, 2e9 / ns / 1024.0);
            if (io32 == 1) {
                tw = time_wbuf(dev, 1, 32, &left);
                if (!tw)
                    dp_add("32bit write", "the drive stopped answering WRITE BUFFER");
                else if (left >= 64)
                    dp_add("32bit write", "NOT supported: each write moved only 16 bits");
                else {
                    int chk = read_wbuf(dev, (unsigned char far *)buf + 1024);
                    ns = tw * 1e9 / PIT_HZ / 128;
                    if (!chk && _fmemcmp((unsigned char far *)buf, (unsigned char far *)buf + 1024, 512))
                        dp_add("32bit write", "the drive's buffer got different data: not usable");
                    else {
                        wp32_ns = ns;
                        dp_add("32bit write", "%.0f ns/dword  %.0f KB/s%s", ns, 4e9 / ns / 1024.0,
                               chk ? "   (not checked: no READ BUFFER)" : "");
                    }
                }
            }
        }
    }
    outp(RG(b, 6), 0xA0);
    outp(c, 0x08);                                          /* IRQs back on */
}

/* ------------------------------------------------------------------ */
/* Random read test through INT 13h (the file test)                   */
/* ------------------------------------------------------------------ */
static int bios_read(unsigned char unit, unsigned cyl, unsigned char head, unsigned char sect)
{
    union REGS r;
    struct SREGS s;
    segread(&s);
    r.h.ah = 0x02; r.h.al = 1;
    r.h.ch = (unsigned char)cyl;
    r.h.cl = (unsigned char)(sect | ((cyl >> 2) & 0xC0));
    r.h.dh = head; r.h.dl = unit;
    r.x.bx = FP_OFF((void far *)buf);
    s.es = FP_SEG((void far *)buf);
    int86x(0x13, &r, &r, &s);
    return r.x.cflag ? r.h.ah : 0;
}

static double ms(unsigned long units) { return (double)units * 1000.0 / PIT_HZ; }

struct tstat { unsigned long sum, mn, mx; unsigned n; unsigned long *v; };   /* v: every time, for the summary */
static void st_init(struct tstat *s) { s->sum = 0; s->mn = 0xFFFFFFFFUL; s->mx = 0; s->n = 0; s->v = 0; }
static void st_add(struct tstat *s, unsigned long d)
{
    s->sum += d; s->n++;
    if (s->v) s->v[s->n - 1] = d;
    if (d < s->mn) s->mn = d;
    if (d > s->mx) s->mx = d;
}

/* One timed single-sector read. Returns the BIOS error, 0 if fine. */
static int timed_read(unsigned char unit, unsigned cyl, unsigned char head, unsigned char sect, struct tstat *s)
{
    unsigned long t0 = now(), d;
    int e = bios_read(unit, cyl, head, sect);
    d = now() - t0;
    if (e) { out_info("read error %02Xh at cylinder %u head %u sector %u\n", e, cyl, head, sect); return e; }
    st_add(s, d);
    return 0;
}

static void st_say(const char *what, struct tstat *s, const char *unit_name)
{
    out_kv(what, "avg %.2f ms, min %.2f ms, max %.2f ms (%u %s)\n",
        ms(s->sum / s->n), ms(s->mn), ms(s->mx), s->n, unit_name);
}

/* The file test's random read test: 200 single-sector reads through
 * INT 13h at random cylinders, heads and sectors over the whole BIOS
 * geometry, on every kind of drive. The raw test reads the ports instead:
 * raw_seek_test(). On a disk each one is a
 * seek and a rotational wait; on flash it is the command alone. */
static void seek_test(unsigned char unit)
{
    union REGS r;
    unsigned cyls, i;
    unsigned char heads, spt;
    unsigned long x;
    struct tstat s;
    int e;

    out_blank(); out_sect("Seek Tests:");
    r.h.ah = 0x08; r.h.dl = unit;
    int86(0x13, &r, &r);
    if (r.x.cflag) { out_info("BIOS drive %02Xh not found\n", unit); return; }
    cyls = (r.h.ch | ((r.h.cl & 0xC0) << 2)) + 1;
    heads = (unsigned char)(r.h.dh + 1);
    spt = (unsigned char)(r.h.cl & 0x3F);
    if (cyls < 4 || !spt || !heads) { out_info("BIOS drive %02Xh: geometry too small, skipped\n", unit); return; }
    if ((e = bios_read(unit, 0, 0, 1)) != 0) { out_info("BIOS drive %02Xh: read error %02Xh, skipped\n", unit, e); return; }

    out_kv("Method", "INT 13h reads of BIOS drive %02Xh\n", unit);
    x = now() | 1;                              /* xorshift32, never 0 */
    st_init(&s);
    s.v = seek_rnd;
    for (i = 0; i < 200; i++) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        if (timed_read(unit, (unsigned)((x >> 8) % cyls), (unsigned char)((x >> 24) % heads),
                       (unsigned char)(x % spt + 1), &s)) return;
    }
    st_say("Random", &s, "reads");
    seek_rnd_n = s.n;
    if (ip_i13_rom())
        out_info("These go through INT 13h, which runs from the option ROM at "
            "%04Xh without shadowing: that adds time to every read. Shadow "
            "it in the BIOS setup for a fair figure.\n", ip_i13_rom());

    /* same sector again: one revolution if the drive has no read cache */
    st_init(&s);
    bios_read(unit, 1, 0, 1);
    for (i = 0; i < 20; i++) if (timed_read(unit, 1, 0, 1, &s)) return;
    st_say("Buffered", &s, "reads of same sector");
}

/* ------------------------------------------------------------------ */
/* Raw sector I/O on the IDE ports: READ / WRITE SECTORS with LBA when */
/* the drive has it, otherwise CHS in the drive's current geometry.    */
/* ------------------------------------------------------------------ */
#define BLK 64u                         /* sectors per raw command (32 KB) */
/* A second sector buffer for the FAT comparison: the upper half of buf. */
#define orig ((unsigned char *)buf + 16384u)

static int raw_lba = 0;                 /* the drive takes LBA addresses */
static int raw_lba48 = 0;               /* and 48-bit ones (used past 2^28 - 1) */
#define RAW_ADDR (raw_lba48 ? "LBA48" : raw_lba ? "LBA" : "CHS")
static unsigned geo_h = 16, geo_s = 63; /* CHS: heads and sectors per track */
static unsigned long raw_total = 0;     /* sectors on the drive */

static void io_wait(unsigned c) { inp(c); inp(c); inp(c); inp(c); }   /* 400 ns */

/* Where and how the last raw transfer failed, for the message */
static unsigned raw_fail_i = 0;
static unsigned char raw_fail_st = 0, raw_fail_er = 0;
static int raw_fail(int dev, unsigned i)
{
    raw_fail_i = i;
    raw_fail_st = (unsigned char)inp(dev_ctl(dev));
    raw_fail_er = (unsigned char)inp(RG(dev_base(dev), 1));
    return -1;
}

static unsigned rd16(const unsigned char *p) { return p[0] | ((unsigned)p[1] << 8); }
static unsigned long rd32(const unsigned char *p)
{
    return rd16(p) | ((unsigned long)rd16(p + 2) << 16);
}

static int raw_identify(int dev)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev), i;
    unsigned long cyl;
    if (inp(RG(b, 7)) == 0xFF) return -1;
    outp(c, 0x0A);
    if (dev_command(dev, 0xEC)) { outp(c, 0x08); return -1; }
    for (i = 0; i < 256; i++) id[i] = xt_inw(b);
    inp(RG(b, 7));
    outp(c, 0x08);
    raw_lba = (id[49] & 0x0200) != 0;
    raw_lba48 = raw_lba && (id[83] & 0xC400) == 0x4400;
    if ((id[53] & 1) && id[54] && id[55] && id[56]) { cyl = id[54]; geo_h = id[55]; geo_s = id[56]; }
    else { cyl = id[1]; geo_h = id[3]; geo_s = id[6]; }
    if (!geo_h || !geo_s || geo_s > 63 || geo_h > 255) return -1;
    if (!raw_lba && geo_h > 16) return -1;
    if (raw_lba48)                              /* 2 TB and up: what 32 bits reach */
        raw_total = (id[102] || id[103]) ? 0xFFFFFFFFUL : id[100] | ((unsigned long)id[101] << 16);
    else if (raw_lba)
        raw_total = id[60] | ((unsigned long)id[61] << 16);
    else
        raw_total = cyl * geo_h * geo_s;
    if (!raw_lba48 && raw_total > 0x0FFFFFFFUL) raw_total = 0x0FFFFFFFUL;     /* 28-bit commands */
    return raw_total ? 0 : -1;
}

/* The 48-bit (EXT) form of a read or write command. */
static unsigned char raw_ext(unsigned char cmd)
{
    switch (cmd) {
    case 0x20: return 0x24;                     /* READ SECTORS EXT */
    case 0x30: return 0x34;                     /* WRITE SECTORS EXT */
    case 0xC4: return 0x29;                     /* READ MULTIPLE EXT */
    case 0xC5: return 0x39;                     /* WRITE MULTIPLE EXT */
    case 0xC8: return 0x25;                     /* READ DMA EXT */
    case 0xCA: return 0x35;                     /* WRITE DMA EXT */
    }
    return cmd;
}

/* Load the task file for n sectors (1-255) at 'lba' and send 'cmd'. */
static int raw_start(int dev, unsigned long lba, unsigned n, unsigned char cmd)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev);
    unsigned char sel = dev_sel(dev);
    if (raw_lba48 && lba + n > 0x0FFFFFFFUL) {  /* past 28 bits: EXT commands */
        outp(RG(b, 6), sel | 0x40);
        io_wait(c);
        if (wait_status(c, 0x40, 0x40, 36) < 0) return -1;
        outp(RG(b, 2), 0);                         /* the high bytes first */
        outp(RG(b, 3), (unsigned char)(lba >> 24));
        outp(RG(b, 4), 0);
        outp(RG(b, 5), 0);
        outp(RG(b, 2), n);
        outp(RG(b, 3), (unsigned char)lba);
        outp(RG(b, 4), (unsigned char)(lba >> 8));
        outp(RG(b, 5), (unsigned char)(lba >> 16));
        cmd = raw_ext(cmd);
    } else if (raw_lba) {
        outp(RG(b, 6), sel | 0x40 | (unsigned char)((lba >> 24) & 0x0F));
        io_wait(c);
        if (wait_status(c, 0x40, 0x40, 36) < 0) return -1;
        outp(RG(b, 2), n);
        outp(RG(b, 3), (unsigned char)lba);
        outp(RG(b, 4), (unsigned char)(lba >> 8));
        outp(RG(b, 5), (unsigned char)(lba >> 16));
    } else {
        unsigned long track = (unsigned long)geo_h * geo_s;
        unsigned long cyl = lba / track;
        unsigned rem = (unsigned)(lba % track);
        if (cyl > 0xFFFFUL) return -1;
        outp(RG(b, 6), sel | (unsigned char)(rem / geo_s));
        io_wait(c);
        if (wait_status(c, 0x40, 0x40, 36) < 0) return -1;
        outp(RG(b, 2), n);
        outp(RG(b, 3), (unsigned char)(rem % geo_s + 1));
        outp(RG(b, 4), (unsigned char)cyl);
        outp(RG(b, 5), (unsigned char)(cyl >> 8));
    }
    outp(RG(b, 7), cmd);
    io_wait(c);
    cmd_settle(c);
    return 0;
}

/* Read n sectors. 'cmd' is READ SECTORS (20h, per = 1) or READ MULTIPLE
 * (C4h, per = sectors per data block). */
static int raw_readx(int dev, unsigned long lba, unsigned n, void *dst, unsigned char cmd, unsigned per)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev), i, k;
    unsigned char *p = (unsigned char *)dst;
    if (raw_start(dev, lba, n, cmd)) return raw_fail(dev, 0);
    for (i = 0; i < n; ) {
        if (wait_status(c, 0x08, 0x08, 182) < 0) return raw_fail(dev, i);
        /* Reading the Status register itself is the step ATA-1 drives wait
         * for before they go on to the next sector; the alternate status
         * used for polling doesn't count. */
        inp(RG(b, 7));
        for (k = 0; k < per && i < n; k++, i++, p += 512) {
            if (io32) rep_insd(p, b, 128); else in16(p, b, 256);
        }
        io_wait(c);
    }
    if (wait_status(c, 0x00, 0x00, 36) < 0) return raw_fail(dev, n);
    return (inp(RG(b, 7)) & 0x21) ? raw_fail(dev, n) : 0;
}

static int raw_read(int dev, unsigned long lba, unsigned n, void *dst)
{
    return raw_readx(dev, lba, n, dst, 0x20, 1);
}

/* Write n sectors. 'cmd' is WRITE SECTORS (30h, per = 1) or WRITE MULTIPLE
 * (C5h, per = sectors per data block). */
static int raw_writex(int dev, unsigned long lba, unsigned n, void *src, unsigned char cmd, unsigned per)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev), i, k;
    unsigned char *p = (unsigned char *)src;
    if (raw_start(dev, lba, n, cmd)) return raw_fail(dev, 0);
    for (i = 0; i < n; ) {
        if (wait_status(c, 0x08, 0x08, 182) < 0) return raw_fail(dev, i);
        inp(RG(b, 7));                             /* Status read: see raw_readx() */
        for (k = 0; k < per && i < n; k++, i++, p += 512) {
            if (io32) rep_outsd(p, b, 128); else out16(p, b, 256);
        }
        io_wait(c);
    }
    if (wait_status(c, 0x00, 0x00, 182) < 0) return raw_fail(dev, n);
    return (inp(RG(b, 7)) & 0x21) ? raw_fail(dev, n) : 0;
}

/* SET MULTIPLE (C6h): n sectors per block, 0 = multiple mode off.
 * Returns 0 when the drive took it. */
static int raw_setmult(int dev, unsigned n)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev);
    int e;
    outp(c, 0x0A);
    outp(RG(b, 6), dev_sel(dev));
    io_wait(c);
    if (wait_status(c, 0x40, 0x40, 36) < 0) { outp(c, 0x08); return -1; }
    outp(RG(b, 2), n);
    outp(RG(b, 7), 0xC6);
    io_wait(c);
    cmd_settle(c);
    e = wait_status(c, 0x00, 0x00, 182) < 0 || (inp(RG(b, 7)) & 0x21);
    outp(c, 0x08);
    return e ? -1 : 0;
}

/* A command without data (FLUSH CACHE). */
static int raw_nodata(int dev, unsigned char cmd)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev);
    outp(RG(b, 6), dev_sel(dev));
    io_wait(c);
    if (wait_status(c, 0x40, 0x40, 36) < 0) return -1;
    outp(RG(b, 7), cmd);
    io_wait(c);
    return wait_status(c, 0x00, 0x00, 546) < 0 ? -1 : 0;
}

/* No TRIM: DATA SET MANAGEMENT (06h) is a DMA-protocol command. Its range
 * list has to go to the drive by DMA, and this test, like the VL-bus
 * controllers it is for, only does PIO. */

/* ------------------------------------------------------------------ */
/* Promise PDC20630 multiword DMA, as PROMISE.SYS 3.3 does it          */
/* (sources/promise-vg4-3.3/notes/dma-and-levels.md). The DMA runs     */
/* between the drive and the chip only: the data still crosses the     */
/* VL bus by PIO from 1F0h, one sector each time the chip's register 7 */
/* says it is ready. Primary channel only.                             */
/* ------------------------------------------------------------------ */
static int g_pr630 = 0;                 /* the probes found a Promise PDC20630 */
static int raw_dma = 0;                 /* the raw passes use READ/WRITE DMA */
static unsigned long raw_dma_noirq = 0;  /* DMA commands without the IRQ 14 flag */
static unsigned char raw_dma_mode = 0;  /* multiword DMA mode set on the drive */

/* PROMISE.SYS's timing words, DMA levels 0-8, for its four bus-speed
 * classes (1, 2, 4, 8: slowest bus first). Low byte to register 2n, high
 * byte to 2n+1, n = the drive. */
static const unsigned pr_dma_tab[4][9] = {
    { 0x0904, 0x0804, 0x0704, 0x0603, 0x0502, 0x0502, 0x0402, 0x0402, 0x0402 },
    { 0x0B05, 0x0A05, 0x0905, 0x0804, 0x0703, 0x0603, 0x0503, 0x0402, 0x0402 },
    { 0x0A05, 0x0904, 0x0804, 0x0804, 0x0704, 0x0603, 0x0603, 0x0503, 0x0503 },
    { 0x0C06, 0x0B05, 0x0A05, 0x0905, 0x0805, 0x0704, 0x0603, 0x0503, 0x0503 } };

/* The config-mode unlock, as common/detect.c's promise_unlock(): in 1F5h,
 * 1F2h bit 7 set, then (interrupts off) 1F2h, 3F6h x2, 1F2h x3. Returns 1
 * in config mode, else 1F2h bit 7 is cleared again. */
static int pr_unlock(void)
{
    unsigned char r2, first, last;
    inp(0x1F5);
    r2 = (unsigned char)inp(0x1F2);
    outp(0x1F2, r2 | 0x80);
    _disable();
    first = (unsigned char)inp(0x1F2);
    inp(0x3F6); inp(0x3F6);
    inp(0x1F2); inp(0x1F2);
    last = (unsigned char)inp(0x1F2);
    _enable();
    if ((first & 0x80) && !(last & 0x80)) return 1;
    outp(0x1F2, last & 0x7F);
    return 0;
}

/* The 1F8h/1F9h pair on (config 1F4h bit 3), as PROMISE.SYS 0A91h, or off
 * with the task file's 1F4h and 1F2h bit 7 put back, as 0AA8h. */
static int pr_pair(int on)
{
    unsigned char tf4 = (unsigned char)inp(0x1F4), v;
    if (!pr_unlock()) return -1;
    v = (unsigned char)inp(0x1F4);
    outp(0x1F4, on ? (v | 0x08) : (v & 0xF7));
    inp(0x1F5);                                 /* leave config mode */
    if (!on) {
        outp(0x1F4, tf4);
        outp(0x1F2, inp(0x1F2) & 0x7F);
    }
    return 0;
}

/* SET FEATURES (EFh) with feature f and count n. Returns 0 when taken. */
/* A command with no data: features f, sector count n. 0 = done. */
static int raw_cmdnd(int dev, unsigned char cmd, unsigned char f, unsigned char n)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev);
    int e;
    outp(c, 0x0A);
    outp(RG(b, 6), dev_sel(dev));
    io_wait(c);
    if (wait_status(c, 0x40, 0x40, 36) < 0) { outp(c, 0x08); return -1; }
    outp(RG(b, 1), f);
    outp(RG(b, 2), n);
    outp(RG(b, 7), cmd);
    io_wait(c);
    cmd_settle(c);
    e = wait_status(c, 0x00, 0x00, 182) < 0 || (inp(RG(b, 7)) & 0x21);
    outp(c, 0x08);
    return e ? -1 : 0;
}

static int raw_setfeat(int dev, unsigned char f, unsigned char n)
{
    return raw_cmdnd(dev, 0xEF, f, n);
}

/* SECURITY FREEZE LOCK (F5h) before anything is written, on a drive with
 * the security feature set (word 82 bit 1, or word 128 bit 0) only:
 * before ATA-3 the F0h-FFh codes were the vendor's. Frozen, the drive
 * rejects every security command until a power-off or hardware reset, so a write
 * command garbled on the way into SECURITY SET PASSWORD (F1h) can't
 * leave it locked. Uses id[], which must be this drive's. */
static void raw_freeze(int dev, int off)
{
    unsigned char st, er;
    int sec = (id[128] != 0xFFFF && (id[128] & 1)) ||
              ((id[83] & 0xC000) == 0x4000 && (id[82] & 0x0002));
    if (!sec) return;
    if (off) { out_kv("Security", "not frozen (/NOFREEZE)\n"); return; }
    if (id[128] != 0xFFFF && (id[128] & 4)) {
        out_kv("Security", "the drive is LOCKED with a password: it will reject the tests\n");
        return;
    }
    if (id[128] != 0xFFFF && (id[128] & 8)) { out_kv("Security", "already frozen (BIOS or earlier run)\n"); return; }
    if (!raw_cmdnd(dev, 0xF5, 0, 0)) {
        out_kv("Security", "ATA security freeze in effect to prevent accidental ATA locks\n");
        return;
    }
    st = (unsigned char)inp(dev_ctl(dev));
    er = (unsigned char)inp(RG(dev_base(dev), 1));
    out_kv("Security", "SECURITY FREEZE LOCK failed (status %02Xh, error %02Xh): not frozen\n", st, er);
}

/* Before the passes: multiword DMA on the drive and the chip, if this is
 * a PDC20630, the drive lists multiword DMA 0 or 1, and /DMA:ON is
 * given (off by default, on every chip). As PROMISE.SYS 3B82h: the pair on, SET FEATURES transfer mode,
 * the timing word, the pair off.
 *  - Mode: 1 if the drive lists it, else 0. PROMISE.SYS never sets
 *    mode 2, and its timing tables have no level for it.
 *  - Level: PROMISE.SYS's choice from IDENTIFY word 65 (minimum
 *    multiword DMA cycle): <= 120 ns level 7, then one level less per
 *    20 ns, > 240 ns level 0.
 *  - Bus class: from the measured bus clock, up to 27 MHz class 1, 36
 *    class 2, 45 class 4, faster class 8. PROMISE.SYS times writes to
 *    the chip instead; classes 1 and 2 are its "33 MHz or slower". With
 *    no bus clock, class 8: the most clocks, the slowest timing. */
static void raw_dma_begin(int dev, int dmaon)
{
    static const char *bus[4] = { "25 MHz", "33 MHz", "40 MHz", "50 MHz" };
    unsigned w65 = id[65], lvl, cls, t;
    raw_dma = 0;
    if (!dmaon) return;
    if (!g_pr630) { out_kv("DMA", "not used: /DMA:ON works only on a Promise PDC20630: PIO\n"); return; }
    if (dev > 1) { out_kv("DMA", "not used: the PDC20630 is the primary channel's controller\n"); return; }
    if (!(id[49] & 0x0100) || !(id[53] & 0x0002) || !(id[63] & 0x0003)) {
        out_kv("DMA", "not used: the drive doesn't list multiword DMA mode 0 or 1 (word 63 = "
            "%04Xh): PIO\n", id[63]);
        return;
    }
    raw_dma_mode = (unsigned char)((id[63] & 0x0002) ? 1 : 0);
    if (!w65) lvl = 0;
    else if (w65 <= 120) lvl = 7;
    else if (w65 > 240) lvl = 0;
    else lvl = 7 - (w65 - 101) / 20;
    cls = !g_fsb10 ? 3 : g_fsb10 <= 270 ? 0 : g_fsb10 <= 360 ? 1 : g_fsb10 <= 450 ? 2 : 3;
    t = pr_dma_tab[cls][lvl];
    if (pr_pair(1)) { out_kv("DMA", "not used: the chip's config mode didn't open: PIO\n"); return; }
    if (raw_setfeat(dev, 0x03, (unsigned char)(0x20 | raw_dma_mode))) {
        pr_pair(0);
        out_kv("DMA", "not used: the drive refused SET FEATURES multiword DMA %u: PIO\n", raw_dma_mode);
        return;
    }
    outp(0x1F8, (dev & 1) * 2);     outp(0x1F9, t & 0xFF);
    outp(0x1F8, (dev & 1) * 2 + 1); outp(0x1F9, t >> 8);
    pr_pair(0);
    raw_dma = 1;
    out_kv("DMA", "multiword DMA mode %u, drive to PDC20630, READ/WRITE DMA; the chip at "
        "PROMISE.SYS's DMA level %u (word 65: %u ns), timing %04Xh for a %s bus%s. The data "
        "crosses the VL bus by %s PIO\n", raw_dma_mode, lvl, w65, t, bus[cls],
        g_fsb10 ? "" : " (bus clock not measured: the slowest table)", io32 == 1 ? "32-bit" : "16-bit");
}

/* n sectors by READ DMA (C8h) or WRITE DMA (CAh), as PROMISE.SYS 054Ch /
 * 062Fh: the pair on, the command, then per sector: wait until register
 * 7 says the chip has a sector (bit 1) or room for one (bit 0), and move
 * it through 1F0h; bit 4 = done or error. 32-bit when the data-port
 * test found it working, as PROMISE.SYS does. Polled,
 * the drive's IRQ off. */
static int raw_dmax(int dev, unsigned long lba, unsigned n, void *p0, int wr)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev), i;
    unsigned char *p = (unsigned char *)p0, s = 0, ready = (unsigned char)(wr ? 0x01 : 0x02);
    unsigned long t0;
    int r = 0;
    volatile unsigned char far *irqf = (volatile unsigned char far *)MK_FP(0x40, 0x8E);
    if (pr_pair(1)) return raw_fail(dev, 0);
    outp(c, 0x08);                              /* the drive's interrupt on: the BIOS flags it */
    *irqf = 0;
    if (raw_start(dev, lba, n, (unsigned char)(wr ? 0xCA : 0xC8))) { r = raw_fail(dev, 0); goto out; }
    for (i = 0; i < n; i++, p += 512) {
        outp(0x1F8, 7);                         /* register 7: DMA status */
        t0 = *(volatile unsigned long far *)MK_FP(0x40, 0x6C);
        for (;;) {
            s = (unsigned char)inp(0x1F9);
            if (s & (0x10 | ready)) break;
            if (*(volatile unsigned long far *)MK_FP(0x40, 0x6C) - t0 > 182) {
                outp(RG(b, 7), 0x02);              /* as PROMISE.SYS on a timeout */
                r = raw_fail(dev, i);
                goto out;
            }
        }
        if (!(s & ready)) break;                /* done or error before all sectors */
        if (wr) { if (io32 == 1) rep_outsd(p, b, 128); else out16(p, b, 256); }
        else    { if (io32 == 1) rep_insd(p, b, 128);  else in16(p, b, 256); }
    }
    /* The chip may still be moving the last sectors to the drive: a read
     * of the drive's status now would put a host cycle on the IDE cable in
     * the middle of that DMA (the drive then stays busy). As PROMISE.SYS
     * 0799h: wait for the BIOS's IRQ 14 flag (40:8Eh bit 7), then 00h to
     * 1F7h with the pair still on (the chip takes it: a NOP to the drive
     * would set ERR), then the status. Register 7 bit 4 isn't a done flag
     * for writes: it stayed clear after a good one. Without the interrupt
     * within a second, the same, counted in raw_dma_noirq. */
    t0 = *(volatile unsigned long far *)MK_FP(0x40, 0x6C);
    while (!(*irqf & 0x80))
        if (*(volatile unsigned long far *)MK_FP(0x40, 0x6C) - t0 > 18) { raw_dma_noirq++; break; }
    outp(RG(b, 7), 0x00);
    inp(RG(b, 7));
    *irqf = 0;
    if (wait_status(c, 0x00, 0x00, 182) < 0 || (inp(c) & 0x21) || i < n) r = raw_fail(dev, i);
    else outp(RG(b, 2), 0);                        /* as PROMISE.SYS after a good transfer */
out:
    pr_pair(0);
    return r;
}

/* ------------------------------------------------------------------ */
/* Buffered reads: the same sectors read again and again straight on   */
/* the ports. The first read of each size fetches them from the media; */
/* the rest come from the drive's buffer, so they time the command and */
/* the transfer without the media.                                     */
/* ------------------------------------------------------------------ */
static void buffered_line(int dev, const char *what, unsigned n, unsigned char cmd, unsigned per)
{
    unsigned long t0, d, first = 0, sum = 0, mn = 0xFFFFFFFFUL;
    unsigned i;
    double kbs;
    for (i = 0; i <= 16; i++) {
        t0 = now();
        if (raw_readx(dev, 0, n, buf, cmd, per)) {
            out_row("  %-22s read failed at sector %u of the command (status %02Xh, error %02Xh)\n",
                what, raw_fail_i, raw_fail_st, raw_fail_er);
            return;
        }
        d = now() - t0;
        if (!i) first = d;
        else { sum += d; if (d < mn) mn = d; }
    }
    sum /= 16;
    kbs = (double)n * 512.0 / 1024.0 / secs(sum ? sum : 1);
    out_row("  %-19s%4.0f KB/s, %.2f ms/cmd, first %.2f ms, best %.2f ms\n",
        what, kbs, ms(sum), ms(first), ms(mn));
}

static void buffered_reads(int dev)
{
    static const unsigned cnt[3] = { 1, 8, 64 };
    unsigned c = dev_ctl(dev), k, bufsec, mult;
    char what[32];
    if (raw_identify(dev)) return;
    /* Buffer size in sectors: old hard disks report it. Flash devices put a
     * token value there (CF cards say 2) and have no read buffer to outrun. */
    media();
    bufsec = is_ssd ? 0 : id[21];
    out_blank(); out_sect("Buffered reads:");
    out_kv("Method", "from sector 0, %s transfers, %s addressing\n",
        xfer_bits(), RAW_ADDR);
    outp(c, 0x0A);
    for (k = 0; k < 3; k++) {
        if (bufsec && cnt[k] > bufsec) {
            out_info("%2u sectors: skipped, the drive's buffer holds %u sectors\n", cnt[k], bufsec);
            continue;
        }
        sprintf(what, "READ SECTORS x %u:", cnt[k]);
        buffered_line(dev, what, cnt[k], 0x20, 1);
    }
    mult = (id[59] & 0x0100) ? (id[59] & 0xFF) : 0;
    if (mult >= 2 && mult <= 64 && !(bufsec && mult > bufsec)) {
        sprintf(what, "READ MULTIPLE x %u:", mult);
        buffered_line(dev, what, mult, 0xC4, mult);
    }
    inp(RG(dev_base(dev), 7));
    outp(c, 0x08);
}

/* ------------------------------------------------------------------ */
/* Latency: how long one register read takes (CPU, bus and controller  */
/* timing), and how long a command without data takes (the drive too). */
/* ------------------------------------------------------------------ */
static double port_ns(unsigned port)
{
    unsigned long t0;
    unsigned i;
    t0 = now();
    for (i = 0; i < 2000; i++) inp(port);
    return (double)(now() - t0) * 1e9 / PIT_HZ / 2000.0;
}

static void latency(int dev)
{
    unsigned b = dev_base(dev), c = dev_ctl(dev), cmd = RG(b, 7), i, done = 0;
    unsigned long t0, d, sum = 0, mn = 0xFFFFFFFFUL, spin;
    unsigned char st = 0;

    out_blank(); out_sect("Bus Latency:");
    for (i = 0; i < (unsigned)dp_lines; i++) {
        if (dp_lab[i][0]) out_kv(dp_lab[i], "%s\n", dp_line[i]);
        else out_more("%s\n", dp_line[i]);
    }
    if (!strncmp(g_pick, "Winbond W83759F", 15)) winbond_guess();
    outp(c, 0x0A);
    outp(RG(b, 6), dev_sel(dev));
    io_wait(c);
    sum_reg_ns = port_ns(RG(b, 7));
    out_kv("Reg read", "%03Xh %.0f ns, %03Xh %.0f ns; motherboard port 61h %.0f ns\n",
        RG(b, 7), sum_reg_ns, c, port_ns(c), port_ns(0x61));

    /* CHECK POWER MODE (E5h): no data, no media access, nothing changed */
    for (i = 0; i < 200; i++) {
        t0 = now();
        outp(cmd, 0xE5);
        io_wait(c);
        for (spin = 0; spin < 400000UL; spin++) { st = (unsigned char)inp(c); if (!(st & 0x80)) break; }
        d = now() - t0;
        if ((st & 0x80) || (st & 0x01)) break;
        sum += d; done++;
        if (d < mn) mn = d;
    }
    inp(RG(b, 7));
    outp(c, 0x08);
    if (!done)
        out_kv("ATA cmd", "CHECK POWER MODE (E5h) isn't accepted by this drive\n");
    else {
        sum_cmd_us = (double)sum / done * 1e6 / PIT_HZ;
        out_kv("ATA cmd", "CHECK POWER MODE (E5h, no data) avg %.1f us, best %.1f us\n",
            sum_cmd_us, (double)mn * 1e6 / PIT_HZ);
    }
}

/* ------------------------------------------------------------------ */
/* Raw write test: a test area outside every file is written with a    */
/* pattern, read back and compared, straight on the IDE ports. The     */
/* area is, in this order:                                             */
/*  1. unpartitioned sectors after the last partition (never track 0,  */
/*     never a disk with an overlay or GPT partition entry);           */
/*  2. the largest run of free clusters in a FAT16 partition, found by */
/*     reading the boot sector and both FATs. Nothing in the FAT or    */
/*     the directories is written.                                     */
/* The area is written once and then read back and compared on every  */
/* read pass; its old contents are not put back. Each sector's pattern */
/* is seeded from its own sector number and the test's seed, so a      */
/* sector that lands at the wrong address is caught too.               */
/* ------------------------------------------------------------------ */
static int raw_dev = 0;
static unsigned raw_mult = 0;                   /* sectors per block for READ/WRITE MULTIPLE; 0 = READ/WRITE SECTORS */
static unsigned raw_mult_old = 0;               /* the drive's own setting (word 59), 0 = off */
static int raw_mult_set = 0;                    /* the drive is at raw_mult, not its own setting */
static unsigned long raw_at = 0, raw_n = 0;     /* test area: first sector, sector count */
static int raw_kind = 0;                        /* 1 unpartitioned, 2 free FAT clusters */
static unsigned long fatp[8];                   /* FAT16 partitions: first sector */
static int nfatp = 0;
static int raw_noparts = 0;                     /* sector 0 holds no partition table */
static int blank_ok = 0;                        /* /BLANK: a disk without one may be written */
static unsigned long raw_fatpart = 0;           /* the FAT16 volume the free clusters are in */

static int scan_partitions(int dev, unsigned long *free_at, unsigned long *free_n)
{
    unsigned char *m = (unsigned char *)buf, t;
    unsigned long end = 0, ext = 0, ebr, s, n;
    int i, k, any = 0;

    nfatp = 0; raw_noparts = 0;
    /* Sector 0 four times: a controller that corrupts reads must not be
     * able to make a partitioned disk look blank. A W83759F card has read
     * bit 5 of some words as set, which can cost sector 0 its 55AAh
     * (WBF-CF4.TXT). */
    for (k = 0; k < 4; k++)
        if (raw_read(dev, 0, 1, m + 512 * k)) {
            out_info("The partition table can't be read (sector 0: status %02Xh, error %02Xh).\n", raw_fail_st, raw_fail_er);
            return -1;
        }
    for (k = 1; k < 4; k++)
        if (memcmp(m, m + 512 * k, 512)) {
            out_info("Sector 0 reads differently on repeated reads: this controller is corrupting "
                "data at its current setting. Nothing is written.\n");
            return -1;
        }
    if (m[510] != 0x55 || m[511] != 0xAA) {
        /* No boot record at all: nothing DOS knows lives on this disk, or
         * the controller corrupts what it reads. Only with /BLANK does the
         * whole of it, apart from the first track, count as unused. */
        if (!blank_ok) {
            out_info("Sector 0 has no partition table (its last two bytes read %02Xh %02Xh, not "
                "55h AAh). A controller that corrupts reads shows the same, so nothing is "
                "written. If the disk really is blank, run again with /BLANK.\n", m[510], m[511]);
            return -1;
        }
        /* /BLANK: only an all-zero sector 0 counts as blank. A drive that
         * has stopped answering, or a controller reading junk, can return
         * the same wrong bytes every time (ADD2.TXT: a partitioned card
         * looked blank and the test area moved to sector 63). */
        for (i = 0; i < 512 && !m[i]; i++) ;
        if (i < 512) {
            out_info("Sector 0 has no partition table, but it isn't blank either: byte %d reads "
                "%02Xh, not 00h. A drive that isn't answering properly, or a controller that "
                "corrupts reads, looks like this, so nothing is written, even with /BLANK. "
                "/BLANK takes a disk whose sector 0 is all zeros, or holds an empty partition "
                "table.\n", i, m[i]);
            return -1;
        }
        raw_noparts = 1;
        *free_at = 63;
        *free_n = raw_total > 127 ? raw_total - 127 : 0;
        return 0;
    }
    if ((m[0] == 0xEB || m[0] == 0xE9) && rd16(m + 11) == 512 && m[13] && m[16]) {
        out_info("Sector 0 is a boot sector of a volume without a partition table: this disk "
            "is left alone.\n");
        return -1;
    }
    for (i = 0; i < 4; i++) {
        unsigned char *e = m + 446 + i * 16;
        t = e[4]; s = rd32(e + 8); n = rd32(e + 12);
        if (!t) continue;
        any = 1;
        if (t == 0x54 || t == 0x55 || t == 0xEE || t == 0xEF) {
            out_info("Partition type %02Xh (a disk overlay or GPT): this disk is left alone.\n", t);
            return -1;
        }
        if (!s || !n || s + n < s || s + n > raw_total) {
            out_info("Partition %d (sectors %lu-%lu) doesn't fit the drive's %lu sectors.\n",
                i + 1, s, s + n - 1, raw_total);
            return -1;
        }
        if (s + n > end) end = s + n;
        if (t == 0x05 || t == 0x0F || t == 0x85) ext = s;
        else if ((t == 0x04 || t == 0x06 || t == 0x0E) && nfatp < 8) fatp[nfatp++] = s;
    }
    if (!any) {                                 /* a boot record with an empty table */
        if (!blank_ok) {
            out_info("Sector 0 has an empty partition table. Nothing is written; if the disk "
                "really is blank, run again with /BLANK.\n");
            return -1;
        }
        raw_noparts = 1;
        *free_at = 63;
        *free_n = raw_total > 127 ? raw_total - 127 : 0;
        return 0;
    }

    /* logical drives inside the extended partition */
    ebr = ext;
    for (k = 0; ext && k < 24; k++) {
        if (raw_read(dev, ebr, 1, m) || m[510] != 0x55 || m[511] != 0xAA) break;
        t = m[446 + 4];
        if ((t == 0x04 || t == 0x06 || t == 0x0E) && nfatp < 8) fatp[nfatp++] = ebr + rd32(m + 446 + 8);
        t = m[462 + 4];
        if (t != 0x05 && t != 0x0F && t != 0x85) break;
        ebr = ext + rd32(m + 462 + 8);
        if (ebr >= raw_total) break;
    }

    /* 63 sectors clear of the last partition, 64 clear of the end of the disk */
    *free_at = end + 63;
    *free_n = raw_total > end + 127 ? raw_total - 64 - (end + 63) : 0;
    return 0;
}

/* Largest run of free clusters in the FAT16 volume starting at 'part'.
 * Returns 0 and the run as sectors, -1 if it isn't a usable FAT16
 * volume, -2 if its two FAT copies differ. */
static int fat_free_run(int dev, unsigned long part, unsigned long *at, unsigned long *len)
{
    unsigned char *a = (unsigned char *)buf;
    unsigned spc, rsv, nf, spf, i;
    unsigned long rootent, total, data, clusters, k = 0, fs;
    unsigned long run = 0, runstart = 0, best = 0, beststart = 0;

    if (raw_read(dev, part, 1, a)) return -1;
    if (a[510] != 0x55 || a[511] != 0xAA || rd16(a + 11) != 512) return -1;
    spc = a[13]; rsv = rd16(a + 14); nf = a[16]; rootent = rd16(a + 17); spf = rd16(a + 22);
    total = rd16(a + 19);
    if (!total) total = rd32(a + 32);
    if (!spc || (spc & (spc - 1)) || !rsv || nf != 2 || !spf || !rootent) return -1;
    data = rsv + 2UL * spf + (rootent + 15) / 16;       /* first data sector, from 'part' */
    if (total <= data || part + total > raw_total) return -1;
    clusters = (total - data) / spc;
    if (clusters < 4085UL || clusters > 65524UL) return -1;     /* FAT16 only */
    if ((unsigned long)spf * 256 < clusters + 2) return -1;

    for (fs = 0; fs < spf && k < clusters + 2; fs++) {
        if (raw_read(dev, part + rsv + fs, 1, a) || raw_read(dev, part + rsv + spf + fs, 1, orig)) return -1;
        if (memcmp(a, orig, 512)) return -2;
        if (!fs && (a[0] < 0xF0 || a[1] != 0xFF)) return -1;
        for (i = 0; i < 256 && k < clusters + 2; i++, k++) {
            if (k >= 2 && !rd16(a + 2 * i)) {
                if (!run) runstart = k;
                if (++run > best) { best = run; beststart = runstart; }
            } else run = 0;
        }
    }
    if (!best) { *at = 0; *len = 0; return 0; }
    *at = part + data + (beststart - 2) * spc;
    *len = best * spc;
    return 0;
}

/* Find the test area. Returns 0 with raw_at / raw_n / raw_kind set, or
 * -1 when there is no safe place (a message says why). */
static int raw_setup(int dev, unsigned long mb)
{
    unsigned c = dev_ctl(dev);
    unsigned long want = mb * 2048UL, free_at = 0, free_n = 0, fat_at = 0, fat_n = 0, at, n;
    union REGS r;
    int i, e;

    raw_dev = dev; raw_n = 0; raw_kind = 0;
    out_kv("Test", "raw, on the IDE ports: %s (%03Xh)\n", dev_name(dev), dev_base(dev));
    if (in_windows) { out_info("Not run under Windows.\n"); return -1; }
    /* The drive report's IDENTIFY failed earlier in this run: a drive that
     * answers now and didn't then can't be trusted with a write (ADD2.TXT:
     * the card had stopped answering, a later IDENTIFY got through, and
     * sector 0 read back as junk). */
    if (drv_why && !drv_ok) {
        out_info("The drive didn't answer IDENTIFY earlier in this run (%s), so it isn't "
            "trusted with a write. Nothing is written.\n", drv_why);
        return -1;
    }
    if (raw_identify(dev)) { out_info("The drive doesn't answer IDENTIFY, or its geometry can't be used.\n"); return -1; }
    out_kv("Addressing", "%s; transfers: %s; drive: %lu sectors\n",
        RAW_ADDR, xfer_bits(), raw_total);

    outp(c, 0x0A);
    e = scan_partitions(dev, &free_at, &free_n);
    if (!e && free_n < want && !raw_noparts) {
        /* not enough unpartitioned space: look for free clusters */
        if (smartdrv_present())
            out_info("SMARTDRV is loaded: free clusters aren't used (its cache may still write).\n");
        else if (!isatty(1))
            out_info("Output is redirected to a file: free clusters aren't used.\n");
        else {
            outp(c, 0x08);
            r.h.ah = 0x0D; intdos(&r, &r);              /* DOS: flush its buffers */
            outp(c, 0x0A);
            for (i = 0; i < nfatp; i++) {
                int f = fat_free_run(dev, fatp[i], &at, &n);
                if (f == -2) out_info("FAT16 volume at sector %lu: its two FAT copies differ, not used.\n", fatp[i]);
                else if (!f && n > fat_n) { fat_at = at; fat_n = n; raw_fatpart = fatp[i]; }
            }
        }
    }
    inp(RG(dev_base(dev), 7));
    outp(c, 0x08);
    if (e) return -1;

    if (raw_noparts)
        out_info("Sector 0 holds no partition table: Assuming unused after sector 63\n");
    if (free_n >= want || (free_n >= fat_n && free_n >= 2 * BLK)) {
        raw_kind = raw_noparts ? 3 : 1; raw_at = free_at; raw_n = free_n < want ? free_n : want;
    } else if (fat_n >= 8 * BLK) {
        /* the far end of the run, at least 1 MB (or half the run) from where
         * DOS would allocate next */
        unsigned long gap = fat_n / 2 < 2048UL ? fat_n / 2 : 2048UL;
        n = fat_n - gap < want ? fat_n - gap : want;
        raw_kind = 2; raw_at = fat_at + fat_n - n; raw_n = n;
    }
    raw_n -= raw_n % BLK;
    if (!raw_kind || raw_n < BLK) {
        out_info("No safe test area: no room after the last partition and no usable run of "
            "free FAT16 clusters.\n");
        raw_n = 0;
        return -1;
    }
    out_kv("Test area", "%lu sectors (%lu KB), sectors %lu-%lu\n", raw_n, raw_n / 2,
        raw_at, raw_at + raw_n - 1);
    return 0;
}

/* What the write test is about to assume, and what goes wrong if that
 * is false. Returns 1 to go ahead: /Y, or the Y key. */
static int raw_confirm(int yes)
{
    int ch;
    if (yes) return 1;                  /* /Y: the Test area line names the sectors */
    out_info("\nWARNING: the write test overwrites sectors %lu-%lu (%lu KB)\n",
        raw_at, raw_at + raw_n - 1, raw_n / 2);
    if (raw_kind == 1)
        out_info("They lie after the end of the last partition, so IDETEST takes them to be "
            "unused. That is a guess from the partition table. It is wrong if the table "
            "doesn't cover everything on the disk: a partition made on another machine or "
            "under a disk manager, a hidden or recovery area, or data kept outside any "
            "partition. Whatever is there will be lost.\n");
    else if (raw_kind == 3)
        out_info("Sector 0 holds no partition table, so IDETEST takes the whole disk to be "
            "unused. If the disk holds data in a form DOS doesn't know, it will be lost.\n");
    else
        out_info("They are free clusters of the FAT16 volume at sector %lu, by the FAT as it "
            "is on the disk now. The FAT and the directories are not written. The risks: "
            "if the FAT is damaged or out of date (a cache or another program still "
            "holding changes), the clusters may belong to a file, and that file would be "
            "corrupted. Deleted files in this space can't be undeleted afterwards.\n", raw_fatpart);
    out_info("With any write test, a controller whose timing is wrong can also put data in "
        "the wrong sector, anywhere on the disk. Keep a backup of anything that matters.\n");
    if (!isatty(0)) { out_info("Not confirmed: input isn't the keyboard. Use /Y to go ahead.\n"); return 0; }
    printf("  Write to this area? (Y/N) ");
    fflush(stdout);
    ch = getch();
    printf("%c\n", ch >= 32 && ch < 127 ? ch : ' ');
    if (ch != 'y' && ch != 'Y') { out_info("Not confirmed.\n"); return 0; }
    out_scr = 0; out_info("Confirmed at the keyboard."); out_scr = 1;
    return 1;
}

static void pat_fill(unsigned long *d, unsigned long lba, unsigned n, unsigned long seed)
{
    unsigned s, i;
    for (s = 0; s < n; s++) {
        rng = ((lba + s) * 0x9E3779B1UL) ^ seed;
        if (!rng) rng = 1;
        for (i = 0; i < 128; i++) *d++ = next();
    }
}

/* Block mode for the passes: the largest block the drive takes, the
 * largest power of two up to its maximum (word 47) and BLK. A driver may
 * rely on the drive's own setting (word 59): one that set 16 sectors per
 * block and finds 64 moves the wrong amount of data per interrupt. So the
 * size is set at the start of each pass and the drive's setting put back
 * at its end (multiple mode off, if it was off), before IDETEST writes
 * its log or the screen through DOS again. A drive that doesn't report its
 * setting (word 59 bit 8 clear) can't have it put back, and gets
 * READ/WRITE SECTORS. */
static void raw_mult_begin(int single)
{
    unsigned max = id[47] & 0xFF, cur = id[59] & 0xFF, m;
    raw_mult = 0;
    if (single) { out_kv("Block mode", "1 sector per block, READ/WRITE SECTORS\n"); return; }
    if (max < 2) { out_kv("Block mode", "1 sector per block, READ/WRITE SECTORS\n"); return; }
    if (!(id[59] & 0x0100)) {
        out_kv("Block mode", "1 sector per block, READ/WRITE SECTORS: the drive doesn't report "
            "its multiple-mode setting, so it couldn't be put back\n");
        return;
    }
    for (m = 1; m * 2 <= max && m * 2 <= BLK; m *= 2) ;
    raw_mult_old = cur;
    if (m == cur) {
        raw_mult = m;
        out_kv("Block mode", "%u sectors per block, READ/WRITE MULTIPLE\n", m);
        return;
    }
    if (raw_setmult(raw_dev, m)) {              /* a trial, put back below */
        raw_mult = cur;
        if (cur) out_kv("Block mode", "%u sector%s per block, READ/WRITE MULTIPLE: the drive's setting; SET "
                     "MULTIPLE %u was refused\n", cur, cur == 1 ? "" : "s", m);
        else out_kv("Block mode", "1 sector per block, READ/WRITE SECTORS: SET MULTIPLE %u was refused\n", m);
        return;
    }
    raw_mult = m; raw_mult_set = 1;
    if (raw_mult_restore()) { raw_mult = 0; return; }
    out_kv("Block mode", "%u sectors per block, READ/WRITE MULTIPLE\n", m);
}

/* Before a pass: the drive to raw_mult. Returns -1 if it refuses. */
static int raw_mult_apply(void)
{
    if (!raw_mult || raw_mult == raw_mult_old || raw_mult_set) return 0;
    if (raw_setmult(raw_dev, raw_mult)) {
        out_info("\nSET MULTIPLE %u was refused before this pass\n", raw_mult);
        return -1;
    }
    raw_mult_set = 1;
    return 0;
}

/* After a pass, and on exit: the drive's own setting back. Returns -1 if
 * the drive refuses it while a driver may depend on it. */
static int raw_mult_restore(void)
{
    if (!raw_mult_set) return 0;
    raw_mult_set = 0;
    if (!raw_setmult(raw_dev, raw_mult_old)) return 0;
    if (!raw_mult_old) {
        out_info("\nSET MULTIPLE 0 was refused: the drive keeps %u sectors per block until it is "
            "reset. READ/WRITE SECTORS work as before.\n", raw_mult);
        return 0;
    }
    out_info("\nWARNING: SET MULTIPLE %u was refused: the drive is left at %u sectors per block. "
        "A driver that set %u may now move the wrong amount of data. Reset the machine "
        "before using this disk.\n", raw_mult_old, raw_mult, raw_mult_old);
    return -1;
}

/* Write the whole test area once. Returns 0, or -1 on an I/O error or Ctrl-C. */
static int raw_write_pass(struct pass *p)
{
    unsigned b = dev_base(raw_dev), c = dev_ctl(raw_dev), e = 0;
    unsigned long off, lba = 0, t0, tw = 0;

    if (raw_mult_apply()) return -1;
    raw_active = 1;
    for (off = 0; off < raw_n && !break_req && !e; off += BLK) {
        lba = raw_at + off;
        pat_fill(buf, lba, BLK, p->seed);
        outp(c, 0x0A);
        t0 = now();
        if (raw_dma ? raw_dmax(raw_dev, lba, BLK, buf, 1)
                    : raw_writex(raw_dev, lba, BLK, buf, raw_mult ? 0xC5 : 0x30, raw_mult ? raw_mult : 1)) e = 1;
        t0 = now() - t0;
        tw += t0;
        if (!e) sample(0, t0);
        inp(RG(b, 7));
        outp(c, 0x08);
        if (!e) bar_progress(off + BLK, raw_n, "Write", (double)(off + BLK) * 512.0 / 1024.0 / secs(tw ? tw : 1));
    }
    raw_active = 0;
    if (raw_mult_restore()) return -1;
    if (e) {
        out_info("\nWrite failed at sector %lu (sector %u of the command: status %02Xh, error %02Xh)\n",
            lba, raw_fail_i, raw_fail_st, raw_fail_er);
        return -1;
    }
    if (break_req) { out_info("\nInterrupted.\n"); return -1; }
    p->wr = (double)raw_n * 512.0 / 1024.0 / secs(tw ? tw : 1);
    return 0;
}

/* Read the whole test area and compare it with the pattern. */
static int raw_read_pass(struct pass *p)
{
    unsigned b = dev_base(raw_dev), c = dev_ctl(raw_dev), s, i, e = 0;
    unsigned long off, lba = 0, t0, tr = 0, bad_lba = 0, want = 0, got = 0, w;
    unsigned bad_off = 0;
    const unsigned long *d;

    p->bad = 0; p->first_bad = 0;
    if (raw_mult_apply()) return -1;
    raw_active = 1;
    for (off = 0; off < raw_n && !break_req && !e; off += BLK) {
        lba = raw_at + off;
        outp(c, 0x0A);
        t0 = now();
        if (raw_dma ? raw_dmax(raw_dev, lba, BLK, buf, 0)
                    : raw_readx(raw_dev, lba, BLK, buf, raw_mult ? 0xC4 : 0x20, raw_mult ? raw_mult : 1)) e = 1;
        t0 = now() - t0;
        tr += t0;
        if (!e) sample(1, t0);
        inp(RG(b, 7));
        outp(c, 0x08);
        if (e) break;
        d = buf;
        for (s = 0; s < BLK; s++) {
            rng = ((lba + s) * 0x9E3779B1UL) ^ p->seed;
            if (!rng) rng = 1;
            for (i = 0; i < 128; i++, d++) {
                w = next();
                if (*d != w) {
                    if (!p->bad) {
                        bad_lba = lba + s; bad_off = i * 4; want = w; got = *d;
                        p->first_bad = (off + s) * 512UL + i * 4UL;
                    }
                    p->bad++;
                }
            }
        }
        bar_progress(off + BLK, raw_n, "Read ", (double)(off + BLK) * 512.0 / 1024.0 / secs(tr ? tr : 1));
    }
    raw_active = 0;
    if (raw_mult_restore()) return -1;
    if (e) {
        out_info("\nRead failed at sector %lu (sector %u of the command: status %02Xh, error %02Xh)\n",
            lba, raw_fail_i, raw_fail_st, raw_fail_er);
        return -1;
    }
    if (break_req) { out_info("\nInterrupted.\n"); return -1; }
    p->rd = (double)raw_n * 512.0 / 1024.0 / secs(tr ? tr : 1);
    if (p->bad) {
        if (!plain) printf("\n");
        out_info("First difference: sector %lu, byte %u: wrote %08lX, read %08lX\n", bad_lba, bad_off, want, got);
    }
    return 0;
}

/* After the passes: flush the drive's cache and let the log go. */
/* The raw test's random read test: 200 single-sector READ SECTORS at
 * random addresses over the whole drive, on the ports, as the raw passes
 * read, so the BIOS and any option ROM aren't in the time. Then 20
 * re-reads of one sector. Polled, with the drive's IRQ off. */
static int raw_timed(unsigned long lba, struct tstat *s)
{
    unsigned long t0 = now(), d;
    int e = raw_read(raw_dev, lba, 1, buf);
    d = now() - t0;
    if (e) { out_info("read error at sector %lu (status %02Xh, error %02Xh)\n", lba, raw_fail_st, raw_fail_er); return e; }
    st_add(s, d);
    return 0;
}

static void raw_seek_test(void)
{
    unsigned c = dev_ctl(raw_dev), i;
    unsigned long x;
    struct tstat s;
    if (!raw_total) return;
    out_blank(); out_sect("Seek Tests:");
    out_kv("Method", "raw READ SECTORS on %03Xh drive %d (%lu sectors, %s)\n",
        dev_base(raw_dev), raw_dev & 1, raw_total, RAW_ADDR);
    outp(c, 0x0A);
    x = now() | 1;                              /* xorshift32, never 0 */
    st_init(&s);
    s.v = seek_rnd;
    for (i = 0; i < 200; i++) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        if (raw_timed(x % raw_total, &s)) { outp(c, 0x08); return; }
    }
    st_say("Random", &s, "reads");
    seek_rnd_n = s.n;

    /* same sector again: one revolution if the drive has no read cache */
    st_init(&s);
    if (!raw_timed(1, &s)) {
        st_init(&s);
        for (i = 0; i < 20; i++) if (raw_timed(1, &s)) break;
        if (i == 20) st_say("Buffered", &s, "reads of same sector");
    }
    inp(RG(dev_base(raw_dev), 7));
    outp(c, 0x08);
}

static void raw_finish(void)
{
    unsigned c = dev_ctl(raw_dev);
    if (!raw_n) return;
    outp(c, 0x0A);
    if ((id[83] & 0xD000) == 0x5000) raw_nodata(raw_dev, 0xE7);         /* FLUSH CACHE */
    inp(RG(dev_base(raw_dev), 7));
    outp(c, 0x08);
    raw_mult_restore();
}

/* ------------------------------------------------------------------ */
/* Summary: the figures of the whole run in one place, and which PIO    */
/* mode they look like.                                                 */
/* ------------------------------------------------------------------ */
static int cmp_u(const void *a, const void *b)
{
    unsigned x = *(const unsigned *)a, y = *(const unsigned *)b;
    return x < y ? -1 : x > y;
}
static int cmp_ul(const void *a, const void *b)
{
    unsigned long x = *(const unsigned long *)a, y = *(const unsigned long *)b;
    return x < y ? -1 : x > y;
}

static void sum_speed(const char *what, unsigned *v, unsigned n, double avg_kbs, int idx)
{
    if (!n) { out_kv(what, "not measured\n"); return; }
    qsort(v, n, sizeof *v, cmp_u);
    sm[idx][0] = v[0]; sm[idx][1] = v[n - 1]; sm[idx][2] = avg_kbs; sm[idx][3] = v[n / 2]; smok[idx] = 1;
    out_kv(what, "min %u  max %u  avg %.0f  median %u KB/s\n", v[0], v[n - 1], avg_kbs, v[n / 2]);
}

static void sum_seek(const char *what, unsigned long *v, unsigned n, int idx)
{
    unsigned long sum = 0;
    unsigned i;
    if (!n) return;
    qsort(v, n, sizeof *v, cmp_ul);
    for (i = 0; i < n; i++) sum += v[i];
    sm[idx][0] = ms(v[0]); sm[idx][1] = ms(v[n - 1]); sm[idx][2] = ms(sum / n); sm[idx][3] = ms(v[n / 2]); smok[idx] = 1;
    out_kv(what, "min %.2f  max %.2f  avg %.2f  median %.2f ms\n", ms(v[0]), ms(v[n - 1]), ms(sum / n), ms(v[n / 2]));
}

static void final_summary(double w_kbs, double r_kbs, int filemode)
{
    out_blank(); out_sect("Summary:");
    if (sum_reg_ns > 0) out_kv("Reg reads", "%.0f per second (%.0f ns each)\n", 1e9 / sum_reg_ns, sum_reg_ns);
    else out_kv("Reg reads", "not measured\n");
    if (sum_cmd_us > 0) out_kv("ATA cmds", "%.0f per second (%.1f us each)\n", 1e6 / sum_cmd_us, sum_cmd_us);
    else out_kv("ATA cmds", "not measured\n");
    if (!seek_rnd_n) out_kv("Seeks", "not measured\n");
    sum_seek("Seeks", seek_rnd, seek_rnd_n, 0);
    sum_speed("Write", wr_kbs, wr_n, w_kbs, 1);
    sum_speed("Read", rd_kbs, rd_n, r_kbs, 2);
    if (clk_back_n)
        out_info("The BIOS tick count went back %u time%s during the run, by up to %.0f ms; "
            "that time counted as none.\n", clk_back_n, clk_back_n == 1 ? "" : "s", clk_back_max / PIT_HZ * 1000.0);
    /* the median 32 KB read of the test */
    if (rd_n) like_note((double)rd_kbs[rd_n / 2], filemode ? "median read through DOS" : "median read");

    if (xt_base) ;                       /* an 8-bit card: its bus, not a PIO mode, sets the speed */
    else if (like_kbs > 0) {
        g_like = like_pio(like_kbs);
        if (g_like >= 5)
            out_kv("Estimate", "faster than PIO 4 (based on %s)\n", like_src);
        else if (g_like < 0)
            out_kv("Estimate", "slower than PIO 0 (based on %s)\n", like_src);
        else
            out_kv("Estimate", "PIO %d (based on %s)\n", g_like, like_src);
    } else
        out_kv("Estimate", "not enough data\n");
}

/* ------------------------------------------------------------------ */
/* /CSV:file - one row per run, for loading into a database. Text       */
/* fields are quoted; a figure that wasn't measured is left empty.      */
/* ------------------------------------------------------------------ */
static void csv_text(FILE *f, const char *t)
{
    fputc('"', f);
    for (; *t; t++) fputc(*t == '"' ? '\'' : *t, f);
    fputc('"', f);
}

static void csv_stat(FILE *f, int idx, const char *fmt)
{
    int k;
    for (k = 0; k < 4; k++) { fputc(',', f); if (smok[idx]) fprintf(f, fmt, sm[idx][k]); }
}

/* A 24-bit hash of the drive's serial number, so rows from the same drive
 * match without the serial itself in the file: 32-bit FNV-1a (offset basis
 * 811C9DC5h, prime 01000193h) xor-folded to 24 bits, as the FNV authors
 * recommend for short hashes. Letters count in upper case, so a serial
 * written either way gives one value. tools/logs2csv.pl computes the same. */
static unsigned long serial_hash(const char *t)
{
    unsigned long hv = 0x811C9DC5UL;
    for (; *t; t++) {
        hv ^= (unsigned char)toupper((unsigned char)*t);
        hv = (hv * 0x01000193UL) & 0xFFFFFFFFUL;
    }
    return ((hv >> 24) ^ hv) & 0xFFFFFFUL;
}

/* Active and recovery in ns from the data-port time, when nothing better
 * is known: the cycle is the time per word less about 200 ns of bus and
 * CPU time (measured on Douglar's Am5x86-133 board, 2026-11-16), at least
 * 120 ns, and it is split the way the ATA PIO mode with the nearest cycle
 * splits it (600/165, 383/125, 240/100, 180/80, 120/70 ns). Below about
 * 550 ns per word the bus and CPU set the time, so the estimate is rough.
 * tools/logs2csv.pl computes the same. */
static void est_timing(double ns, unsigned *act, unsigned *rec)
{
    static const unsigned cy[5] = { 600, 383, 240, 180, 120 }, ac[5] = { 165, 125, 100, 80, 70 };
    double c = ns - 200.0, d, best = 1e9;
    int m, bm = 0;
    if (c < 120.0) c = 120.0;
    for (m = 0; m < 5; m++) {
        d = c - cy[m];
        if (d < 0) d = -d;
        if (d < best) { best = d; bm = m; }
    }
    *act = (unsigned)(c * ac[bm] / cy[bm] + 0.5);
    *rec = (unsigned)(c + 0.5) - *act;
}

static const char csv_head[] =
    "date,time,controller,active_ns,recovery_ns,timing_source,model,firmware,serial_hash,media,"
    "test,addressing,transfer_bits,size_kb,sectors_per_block,ata_command_ms,data_port_ns,pio_looks_like,"
    "seek_rnd_min_ms,seek_rnd_max_ms,seek_rnd_avg_ms,seek_rnd_median_ms,"
    "write_min_kbs,write_max_kbs,write_avg_kbs,write_median_kbs,"
    "read_min_kbs,read_max_kbs,read_avg_kbs,read_median_kbs,bad_dwords,result,idetest_build,"
    "data_port32_ns,write_port_ns,write_port32_ns\n";

#include "../common/jumpers.c"     /* the cards no probe finds, and their jumper questions */

static void write_csv(const char *name, const char *card, const char *at, const char *rt, const char *src,
                      int filemode, unsigned long kb, unsigned long bad, int failed)
{
    FILE *f;
    struct dosdate_t dd;
    struct dostime_t dt;
    int werr;
    f = fopen(name, "a");       /* the header goes only into an empty file */
    if (!f) { out_info("cannot open %s: CSV row NOT written", name); out_failed = 1; return; }
    fseek(f, 0L, SEEK_END);
    if (ftell(f) == 0L) fputs(csv_head, f);
    _dos_getdate(&dd); _dos_gettime(&dt);
    fprintf(f, "%04u-%02u-%02u,%02u:%02u:%02u,", dd.year, dd.month, dd.day, dt.hour, dt.minute, dt.second);
    csv_text(f, card); fputc(',', f);
    fprintf(f, "%s,%s,%s,", at, rt, src);
    csv_text(f, g_model); fputc(',', f);
    csv_text(f, g_fw); fputc(',', f);
    if (g_serial[0]) fprintf(f, "%06lX", serial_hash(g_serial));
    fputc(',', f);
    csv_text(f, g_media); fputc(',', f);
    fprintf(f, "%s,%s,%d,%lu,", filemode ? "file" : raw_dma ? (raw_dma_mode ? "raw-mwdma1" : "raw-mwdma0") : "raw",
            filemode ? "" : raw_lba ? "LBA" : "CHS",
            filemode ? 0 : xt_base ? 8 : (raw_dma ? io32 == 1 : io32 != 0) ? 32 : 16, kb);
    if (!filemode) fprintf(f, "%u", raw_mult ? raw_mult : 1);
    fputc(',', f);
    if (sum_cmd_us > 0) fprintf(f, "%.3f", sum_cmd_us / 1000.0);
    fputc(',', f);
    if (dp_ns > 0) fprintf(f, "%.0f", dp_ns);
    fputc(',', f);
    if (g_like >= -1) fprintf(f, "%d", g_like);     /* 5 = faster than PIO 4, -1 = slower than PIO 0 */
    csv_stat(f, 0, "%.2f");
    csv_stat(f, 1, "%.0f");
    csv_stat(f, 2, "%.0f");
    fprintf(f, ",%lu,%s,%s,", bad, failed ? "FAILED" : bad ? "ERRORS" : "OK", build_id());
    if (dp32_ns > 0) fprintf(f, "%.0f", dp32_ns);
    fputc(',', f);
    if (wp_ns > 0) fprintf(f, "%.0f", wp_ns);
    fputc(',', f);
    if (wp32_ns > 0) fprintf(f, "%.0f", wp32_ns);
    fputc('\n', f);
    werr = ferror(f) != 0;
    if (fclose(f)) werr = 1;
    if (werr) { out_info("CSV row NOT written to %s (write failed: disk full?)\n", name); out_failed = 1; }
}

/* ------------------------------------------------------------------ */
/* VLB IDE controllers: the probes, in their order, and the timing      */
/* readout of the chip they find; with 'ask' (/CSV, nothing found, the   */
/* keyboard), the card picked from the list. Runs before the timer     */
/* goes to mode 2.                                                      */
/* ------------------------------------------------------------------ */
static void controller(int dev, const char *only, int nostop, int ask)
{
    char chip[64], detail[160];
    unsigned act = 0, rec = 0, fsb10 = g_fsb10;
    int vpl = -1, bpl = -1;
    const char *probe = 0;

    if (only && !stricmp(only, "none")) {       /* /DETECT:none: no probe runs */
        out_blank(); out_sect("VLB IDE controllers:");
        out_kv("Detection", "off (/DETECT:none)\n");
    } else
        g_ctl = ip_vlb(only, nostop, chip, detail, &probe);
    out_level(1);
    if (!g_ctl) {
        /* For the CSV row: which card it is, from the list of the cards no
         * probe finds (and its jumpers, for the known jumper cards). */
        if (ask) {
            printf("\n");
            bc_port = dev_base(dev) + 7;
            pick_controller(g_pick, sizeof g_pick);
            out_kv("Chip", "%s\n", g_pick[0] ? g_pick : "not selected");
        }
        return;
    }
    g_pr630 = !strcmp(chip, "Promise PDC20630");
    g_ctl = ip_timing(0, dev, &act, &rec, &vpl);
    if (dev > 1) vpl = -1;                     /* VLBPIO= is the primary channel's */
    /* VLBPIO's level, from its environment variable, goes into the CSV's
     * card column: "SiS VL-IDE, VLBPIO level 5"; without one, the level the
     * VLB Edition BIOS set at POST: "Promise PDC20230C, BIOS level 0" */
    if (vpl >= 0) {
        /* the PF+/PF-/PW+/PW- flags that follow the third word of VLBPIO= */
        const char *e = getenv("VLBPIO");
        char fl[16];
        int w = 0;
        fl[0] = 0;
        while (e && *e && w < 3) { while (*e == ' ') e++; while (*e && *e != ' ') e++; w++; }
        if (e) { while (*e == ' ') e++; strncpy(fl, e, sizeof fl - 1); fl[sizeof fl - 1] = 0; }
        sprintf(g_card, "%.40s, VLBPIO level %d%s%s", chip, vpl, fl[0] ? " " : "", fl);
    }
    else if ((bpl = ip_bios_level(dev > 1)) >= 0)
        sprintf(g_card, "%.40s, BIOS level %d", chip, bpl);
    else strncpy(g_card, chip, sizeof g_card - 1);
    g_vplevel = vpl;
    if (vpl >= 0) out_kv("VLBPIO", "level %d, set since the last boot\n", vpl);
    else if (bpl >= 0) out_kv("BIOS level", "%d, set at POST by the VLB Edition BIOS\n", bpl);
    if (g_ctl < 2)
        out_kv("Timing", "can't be read from this chip%s%s\n", dev > 1 ? " for the secondary channel" : "",
            vpl >= 0 ? "; VLBPIO's level is above" : bpl >= 0 ? "; the BIOS level is above" : "");
    else if (fsb10) {
        sprintf(g_at, "%lu", (unsigned long)act * 10000UL / fsb10);
        sprintf(g_rt, "%lu", (unsigned long)rec * 10000UL / fsb10);
        out_kv("Timing", "active %u clocks (%s ns), recovery %u clocks (%s ns), at a bus clock "
            "of %u.%u MHz\n", act, g_at, rec, g_rt, fsb10 / 10, fsb10 % 10);
    } else {
        g_at[0] = g_rt[0] = 0;          /* no ns figure: the CSV row estimates one */
        out_kv("Timing", "active %u clocks, recovery %u clocks (the bus clock couldn't be "
            "measured)\n", act, rec);
    }
    ip_timing(1, dev, &act, &rec, &vpl);  /* the full readout, as its own section */
}

/* /XTIDE: the card is known, so no probe runs. Its bus is timed on a 386 or
 * later (busclk.c's loops take too long for the timer on an 8088). */
static void xt_controller(int dev)
{
    char bus[64];
    out_blank(); out_sect("IDE controller:");
    out_kv("Found", "XT-IDE card at %03Xh, %s\n", xt_base, xt_modename());
    out_kv("Timing", "none to set: the bus and the CPU set the speed\n");
    sprintf(g_card, "XT-IDE card at %03Xh, %s", xt_base, xt_modename());
    if (cpu_cls == 3) {
        outp(RG(xt_base, 6), dev_sel(dev));
        bc_port = RG(xt_base, 7);
        bus_guess(bus);
        out_scr = 0; if (bus[0]) out_kv("Bus", "%s\n", bus); out_scr = 1;
        if (bus[0]) { strcat(g_card, ", "); strcat(g_card, bus); }
    }
    g_ctl = 1;
}

/* ------------------------------------------------------------------ */
static void usage(void)
{
    printf("Usage: IDETEST [drive] [MB] [passes] [options]\n"
           "  Reports the system, drives and IDE controller (16-bit ISA or VL-bus), then\n"
           "  writes a file through DOS on 'drive' (default C), reads it back and checks\n"
           "  it. MB: the file size (default 30; with /RAW the test area, default 8).\n"
           "  passes: reads (default 5)\n"
           "  /ATAINFO the report only, no tests (exit code 0 found, 2 no controller)\n"
           "  /RAW     the raw test: straight to the IDE ports, into unpartitioned space or\n"
           "           free FAT16 clusters. No file system structure is written\n"
           "  /BLANK   the raw test, and a disk with no partition table may be written\n"
           "  /Y       don't ask before the raw write test  /SINGLE  no READ/WRITE MULTIPLE\n"
           "  /DMA:ON|OFF  multiword DMA in the raw test on a PDC20630 (default OFF)\n"
           "  /NOFREEZE  no SECURITY FREEZE LOCK before the write test\n"
           "  /SAFE    probe classes R and I only, primary and secondary channels only\n"
           "  /DETECT:x,y  look only for these chips; /DETECT:none for none, :? lists them\n"
           "  /CONTROLLER:x  it is x (a chip in /DETECT:? or any text): no detection\n"
           "  /NOSTOP  go on after a match   /NOSYS, /NOBIOS  leave out that section\n"
           "  /NODRIVE no Drives section or port tests  /NO32  no 32-bit data-port test\n"           "  /NOSEEK  no random reads   /U:nn  BIOS drive for them, hex (default 80)\n"
           "  /P:n     device on the ports: 0-1 primary, 2-3 secondary (default from /U)\n"
           "  /XTIDE[:n]  test the 8-bit XT-IDE card at port n, hex (default 300); /P:0-1\n"
           "  /PLAIN   no progress bars  /V  verbose: probe steps, registers, IDENTIFY\n"
           "  /LOG:f   append the report to file f\n"
           "  /CSV:f   append a row of results to CSV file f. What the probes can't tell\n"
           "           is asked for, or given with /CONTROLLER:x /AT:ns /RT:ns\n");
}

int main(int argc, char **argv)
{
    char drive = 'C';
    unsigned long mb = 30, passes = 5, chunks, p, total_bad = 0;
    unsigned unit = 0x80;
    int bad_name = 0, none = 0, noseek = 0, nodrive = 0, no32 = 0, nobios = 0, dev = -1, npos = 0, i, failed = 0;
    int filemode = 1, mb_given = 0, yes = 0, single = 0, dmaon = 0, nofreeze = 0;
    unsigned xtide = 0;
    int probe_only = 0, safe = 0, nostop = 0, nosys = 0, verb = 0, ports;
    const char *only = 0;                       /* /DETECT's probes */
    const char *csvname = 0;
    char card[128], atime[16], rtime[16];
    int card_given = 0;
    const char *logname = 0;
    struct dosdate_t dd;
    struct dostime_t dt;
    struct diskfree_t df;
    unsigned long free_kb;
    struct pass ps;
    double wspeed = 0, rsum = 0, rmin = 1e9, rmax = 0;
    unsigned long bad0 = 0, first0 = 0;
    int same = 1;
    unsigned long done = 0;
    char text[64];

    card[0] = atime[0] = rtime[0] = 0;
    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (*a == '/' || *a == '-') {
            a++;
            if (!stricmp(a, "NOSEEK")) noseek = 1;
            else if (!stricmp(a, "BLANK")) { blank_ok = 1; filemode = 0; }
            else if (!stricmp(a, "RAW")) filemode = 0;
            else if (!stricmp(a, "ATAINFO") || !stricmp(a, "PROBE")) probe_only = 1;
            else if (!stricmp(a, "SAFE")) safe = 1;
            else if (!stricmp(a, "NOSTOP")) nostop = 1;
            else if (!stricmp(a, "NOSYS")) nosys = 1;
            else if (!stricmp(a, "V")) verb = 1;
            else if (!strnicmp(a, "DETECT:", 7) && a[7]) only = a + 7;
            else if (!strnicmp(a, "ONLY:", 5) && a[5]) only = a + 5;
            else if (!stricmp(a, "NODRIVE") || !stricmp(a, "NODRIVES")) nodrive = 1;
            else if (!stricmp(a, "NO32")) no32 = 1;
            else if (!stricmp(a, "NOBIOS")) nobios = 1;
            else if (!stricmp(a, "PLAIN")) plain = 1;
            else if (!stricmp(a, "Y")) yes = 1;
            else if (!stricmp(a, "SINGLE")) single = 1;
            else if (!stricmp(a, "DMA:ON")) dmaon = 1;
            else if (!stricmp(a, "DMA:OFF")) dmaon = 0;
            else if (!stricmp(a, "NOFREEZE")) nofreeze = 1;
            else if (!strnicmp(a, "LOG:", 4) && a[4]) logname = a + 4;
            else if (!strnicmp(a, "CSV:", 4) && a[4]) csvname = a + 4;
            else if (!strnicmp(a, "CONTROLLER:", 11)) { strncpy(card, a + 11, sizeof card - 1); card[sizeof card - 1] = 0; card_given = 1; }
            else if (!strnicmp(a, "CARD:", 5)) { strncpy(card, a + 5, sizeof card - 1); card[sizeof card - 1] = 0; card_given = 1; }
            else if (!strnicmp(a, "AT:", 3)) { strncpy(atime, a + 3, sizeof atime - 1); atime[sizeof atime - 1] = 0; card_given = 1; }
            else if (!strnicmp(a, "RT:", 3)) { strncpy(rtime, a + 3, sizeof rtime - 1); rtime[sizeof rtime - 1] = 0; card_given = 1; }
            else if (!strnicmp(a, "P:", 2) && a[2] >= '0' && a[2] <= '3' && !a[3]) dev = a[2] - '0';
            else if (!stricmp(a, "XTIDE")) xtide = 0x300;
            else if (!strnicmp(a, "XTIDE:", 6) && a[6]) xtide = (unsigned)strtoul(a + 6, 0, 16);
            else if (!strnicmp(a, "U:", 2)) unit = (unsigned)strtoul(a + 2, 0, 16);
            else { usage(); return 1; }
        } else if (npos == 0 && isalpha((unsigned char)a[0]) && (!a[1] || (a[1] == ':' && !a[2]))) {
            drive = (char)toupper((unsigned char)a[0]); npos = 1;
        } else if (npos <= 1 && isdigit((unsigned char)a[0])) {
            mb = strtoul(a, 0, 10); npos = 2; mb_given = 1;
        } else if (npos == 2 && isdigit((unsigned char)a[0])) {
            passes = strtoul(a, 0, 10); npos = 3;
        } else { usage(); return 1; }
    }
    if (only && !stricmp(only, "none")) { none = 1; only = 0; }  /* the whole report, but no probe */
    if (only) {                         /* each name in the list must be a probe's */
        const char *l = only;
        unsigned k;
        for (text[0] = 0; *l; l += k, l += *l != 0) {
            k = strcspn(l, ",");
            sprintf(text, "%.*s", k < 32 ? (int)k : 32, l);
            if (!ip_known(text)) break;
        }
        if (*l || !text[0]) bad_name = 1;
    }
    if (bad_name) {
        if (strcmp(only, "?")) printf("No probe called \"%s\". ", text);
        printf("The probes, in the order they run (class R read-only, I IDE-port config\n"
               "sequence, X writes non-IDE ports):\n");
        ip_list();
        printf("Or /DETECT:none, to look for no chip.\n");
        return 1;
    }
    if (xtide) {
        if (xtide < 0x200 || xtide > 0x3E0 || (xtide & 0x0F)) {
            printf("/XTIDE:%X: the card's port is 200 to 3E0, in steps of 10 (hex).\n", xtide);
            return 1;
        }
        if (only || dev > 1) { printf("/XTIDE doesn't go with %s.\n", only ? "/DETECT: no probe runs" : "/P:2 or /P:3: the card has one channel"); return 1; }
        if (windows_running()) { printf("Windows is running: /XTIDE needs plain DOS.\n"); return 1; }
        if (!ip_xtide(xtide)) {
            printf("No drive answers on an XT-IDE card at %03Xh.\n", xtide);
            xt_why(xtide);
            return 1;
        }
        no32 = 1;
    }
    /* /CONTROLLER:x says which card it is, so no probe runs (unless /DETECT asks
     * for one). A chip's short name stands for its full one. */
    if (card[0] && ip_known(card)) strcpy(card, ip_known(card));
    if (probe_only) filemode = 1;               /* no test: no drive letter or raw-test checks */
    if (!probe_only && !filemode && windows_running()) {
        printf("Windows is running: the raw test isn't possible. Run IDETEST without /RAW or\n"
               "/BLANK for the file test, or run it from plain DOS.\n");
        return 1;
    }
    if (!mb_given && !filemode) mb = 8;
    if (mb < 1 || mb > 2047 || passes < 1 || passes > 999 || unit > 0xFF) { usage(); return 1; }

    if (dev < 0) dev = (unit == 0x81) ? 1 : 0;
    path[0] = drive;
    if (logname && !(logf = fopen(logname, "a"))) { printf("cannot open log file %s\n", logname); return 1; }
    if (logname) log_name = logname;
    chunks = mb * (1048576UL / BUFSZ);
    printf("IDETEST %s - 16-bit ISA and VL-bus IDE report, disk write/verify/speed\n", build_id());
    if (logf) {
        static char args[160];
        _dos_getdate(&dd); _dos_gettime(&dt);
        args[0] = 0;
        for (i = 1; i < argc; i++)
            if (strlen(args) + strlen(argv[i]) + 2 < sizeof args) { if (args[0]) strcat(args, " "); strcat(args, argv[i]); }
        out_exec(args, "IDETEST %s  %04u-%02u-%02u %02u:%02u:%02u", build_id(),
                 dd.year, dd.month, dd.day, dt.hour, dt.minute, dt.second);
        it_flush();
    }
    if (!probe_only && filemode && _dos_getdiskfree((unsigned)(drive - 'A' + 1), &df)) {
        /* No file system DOS can use on that drive letter: offer the raw test. */
        int ch;
        out_info("Drive %c: has no file system DOS can use, so the file test can't run.\n", drive);
        if (windows_running()) { out_info("Windows is running, so the raw test isn't possible either.\n"); return it_close(1); }
        if (!isatty(0)) {
            out_info("Input isn't the keyboard, so nothing is asked: run again with /RAW (the raw "
                "test in unpartitioned space or free clusters) or /BLANK (a disk with no "
                "partition table).\n");
            return it_close(1);
        }
        printf("  R  the raw test: straight to the IDE ports, into unpartitioned space or\n"
               "     free FAT16 clusters (as /RAW)\n"
               "  B  the raw test on a disk with no partition table (as /BLANK)\n"
               "  Q  quit, nothing written\n"
               "Which? ");
        fflush(stdout);
        ch = getch();
        printf("%c\n", ch >= 32 && ch < 127 ? ch : ' ');
        if (ch == 'r' || ch == 'R') { filemode = 0; out_scr = 0; out_info("Chosen at the keyboard: the raw test (/RAW)."); out_scr = 1; }
        else if (ch == 'b' || ch == 'B') { filemode = 0; blank_ok = 1; out_scr = 0; out_info("Chosen at the keyboard: the raw test on a blank disk (/BLANK)."); out_scr = 1; }
        else { out_info("Nothing written.\n"); return it_close(1); }
        if (!mb_given) mb = 8;
        chunks = mb * (1048576UL / BUFSZ);
    }
    if (!probe_only && filemode) {
        free_kb = (unsigned long)df.avail_clusters * df.sectors_per_cluster * (df.bytes_per_sector / 512) / 2;
        if (free_kb < mb * 1024UL + 64) {
            out_info("Drive %c: not enough free space for the file test: %lu KB free, %lu KB needed\n",
                drive, free_kb, mb * 1024UL + 64);
            return it_close(1);
        }
    }
    signal(SIGINT, on_break);
    cpu_cls = cpu_detect();
    ip_setup(verb, safe);

    /* The report: System, BIOS, Environment, IDE controllers, Drives, VLB
     * IDE controllers. With /ATAINFO /DETECT:x only the probe runs. The ports
     * aren't touched under Windows, except with /ATAINFO (a probe report is
     * still wanted there). */
    if (!nosys && !(probe_only && only)) ip_system();
    if (!nobios && !(probe_only && only)) ip_bios();
    out_blank();
    environment();
    ports = !in_windows || probe_only;
    if (ports && !(probe_only && only)) {
        ip_ports();
        if (!nodrive) ip_drives();
    }
    if (ports) g_fsb10 = ip_fsb10();
    if (xt_base) xt_controller(dev);
    else if (ports && card[0] && !only) {
        out_blank(); out_sect("VLB IDE controllers:");
        out_kv("Named", "%s: from /CONTROLLER, so no probe ran\n", card);
    } else if (ports)
        controller(dev, none ? "none" : only, nostop, csvname && !card_given && isatty(0) && !probe_only);
    if (probe_only) {
        out_blank();
        out_level(0);
        out_info("Done.");
        return it_close(g_ctl ? 0 : 2);
    }

    /* The tests on the ports: Buffered reads, Bus Latency. From here on
     * the log is held in memory and written when IDETEST finishes. */
    if (logf) { fflush(logf); log_check(); }
    log_hold = 1;
    pit_start();
    if (!nodrive) {
        drive_report(dev, no32);
        if (drv_ok && !in_windows) { buffered_reads(dev); latency(dev); }
        else if (drv_why) {
            out_blank(); out_level(0);
            out_info("No tests on the ports: the %s (%03Xh) %s.", dev_name(dev), dev_base(dev),
                !strcmp(drv_why, "skipped under Windows") ? "is skipped under Windows" : drv_why);
        }
    }

    /* Seek Tests: reads only, before anything is written */
    if (!noseek) {
        if (filemode) seek_test((unsigned char)unit);
        else if (!in_windows) { raw_dev = dev; if (!raw_identify(dev)) raw_seek_test(); }
    }

    /* Read/Write Tests */
    out_blank(); out_sect("Read/Write Tests:");
    if (filemode)
        out_kv("Test", "file %s, %lu MB, %u KB per DOS call\n", path, mb, BUFSZ / 1024);
    if (!filemode && (raw_setup(dev, mb) || !raw_confirm(yes))) {
        pit_stop();
        out_info("\nNothing was written. IDETEST without /RAW or /BLANK runs the DOS file test.\n");
        return it_close(4);
    }
    {
        unsigned long blocks = filemode ? chunks : raw_n / BLK;
        wr_stride = (unsigned)(blocks / WR_CAP) + 1;
        rd_stride = (unsigned)(blocks * passes / RD_CAP) + 1;
    }
    if (!filemode) { raw_freeze(raw_dev, nofreeze); raw_mult_begin(single); raw_dma_begin(raw_dev, dmaon); }
    else if (drv_ok && !in_windows && !raw_identify(dev)) raw_freeze(dev, nofreeze);
    ps.seed = now() | 1;                        /* never 0: xorshift would stick */
    out_kv("Passes", "write once, then %lu read pass%s (seed %08lX)\n", passes, passes == 1 ? "" : "es", ps.seed);
    out_blank();
    strcpy(label, "Write");
    bar_draw(0, "");
    if (filemode ? file_write(chunks, &ps) : raw_write_pass(&ps)) failed = 1;
    else {
        wspeed = ps.wr;
        sprintf(text, "Write %6.0f KB/s", ps.wr);
        if (plain) say("  %-10s%6.0f KB/s\n", label, ps.wr);
        else { bar_done("", text); logonly("  %-10s%6.0f KB/s\n", label, ps.wr); }
        for (p = 0; p < passes; p++) {
            sprintf(label, "Read %lu/%lu", p + 1, passes);
            bar_draw(0, "");
            if (filemode ? file_read(chunks, &ps) : raw_read_pass(&ps)) { failed = 1; break; }
            sprintf(text, "Read  %6.0f KB/s", ps.rd);
            if (plain) say("  %-10s%6.0f KB/s  %s\n", label, ps.rd, ps.bad ? "VERIFY FAILED" : "verify OK");
            else {
                bar_done(ps.bad ? " * VERIFY FAILED * " : " * Validated * ", text);
                logonly("  %-10s%6.0f KB/s  %s\n", label, ps.rd, ps.bad ? "VERIFY FAILED" : "verify OK");
            }
            if (ps.bad) out_row("          %lu bad dwords, first at byte %lu\n", ps.bad, ps.first_bad);
            if (!done) { bad0 = ps.bad; first0 = ps.first_bad; }
            else if (ps.bad != bad0 || ps.first_bad != first0) same = 0;
            total_bad += ps.bad;
            rsum += ps.rd; done++;
            if (ps.rd < rmin) rmin = ps.rd;
            if (ps.rd > rmax) rmax = ps.rd;
        }
    }
    if (raw_dma && raw_dma_noirq)
        out_info("%lu DMA command%s brought no interrupt (IRQ 14) within a second: IDETEST then "
            "read the status anyway.\n", raw_dma_noirq, raw_dma_noirq == 1 ? "" : "s");
    if (!filemode) {
        if (!plain && failed) printf("\n");
        raw_finish();
    }
    cleanup();
    pit_stop();

    /* Which side the errors are on */
    if (done && total_bad && done > 1)
        out_info(same ? "\nThe same words are wrong in every read pass: the data was written wrong, or "
                   "is wrong on the media."
                 : "\nThe wrong words differ between read passes: the errors are on the read side.\n");

    final_summary(wspeed, done ? rsum / done : 0, filemode);
    if (csvname) {
        /* /CONTROLLER's text, /AT and /RT win; then what the probes found, or the
         * card picked from the list; times still missing are estimated. */
        unsigned ea = 0, er = 0;
        const char *src = "given";
        if (!card[0] && g_ctl) strcpy(card, g_card);
        if (!card[0] && g_pick[0]) strcpy(card, g_pick);
        if (!atime[0] && !rtime[0] && g_ctl == 2 && g_at[0]) { strcpy(atime, g_at); strcpy(rtime, g_rt); src = "read"; }
        if (dp_ns > 0) est_timing(dp_ns, &ea, &er);
        if (!atime[0] && !rtime[0]) {
            if (dp_ns > 0 && !xt_base) { sprintf(atime, "%u", ea); sprintf(rtime, "%u", er); src = "estimated"; }
            else src = "";
        } else {        /* keep the digits: the column is ns */
            char *p, *q;
            for (p = q = atime; *p; p++) if (*p >= '0' && *p <= '9') *q++ = *p;
            *q = 0;
            for (p = q = rtime; *p; p++) if (*p >= '0' && *p <= '9') *q++ = *p;
            *q = 0;
        }
        write_csv(csvname, card, atime, rtime, src, filemode, filemode ? mb * 1024UL : raw_n / 2, total_bad, failed);
    }
    return it_close(failed ? 3 : total_bad ? 2 : 0);
}
