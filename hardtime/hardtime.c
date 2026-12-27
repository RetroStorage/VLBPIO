/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/*
 * HARDTIME - time a VL-bus IDE card's data port at every setting it has.
 *
 *   HARDTIME file.csv [controller] [/BUS:n] [/NO32] [/NOPF] [/LABEL:text] [/RESTART[:n]]
 *            [/XTIDE[:n]]
 *
 *   file.csv    the results, one row per setting, prefetch state and
 *               transfer width; appended to (the header goes into a new file)
 *   controller  optional: one of VLBPIO's controller names (opti, sis,
 *               winbond, ...). Without it the controller is detected, as
 *               VLBPIO does
 *   /BUS:n      VL-bus clock in MHz (default: measured)
 *   /NO32       16-bit transfers only
 *   /NOPF       leave prefetch off: don't run each setting twice
 *   /LABEL:text added to the controller column
 *   /RESTART    ignore an interrupted run and start from the first setting
 *   /RESTART:n  ignore an interrupted run and start from run n (the CSV's
 *               run column); the CSV is still appended to
 *   /XTIDE:n    time the 8-bit XT-IDE card at port n, hex (default 300),
 *               instead of the primary channel: one run, 8 bits, on any CPU
 *
 * When no chip is found, it asks which card it is and, for a jumper card,
 * how its jumpers are set, with IDETEST's questions (common/jumpers.c);
 * the answers go into the controller column. Only the current setting is
 * timed then: change the jumpers and run it again for the next one.
 *
 * What it does: finds the bus clock, the controller and the primary master
 * (as VLBPIO does, with VLBPIO's own setters), sets the drive to its
 * fastest PIO mode, and picks a sector no partition uses. Then, for every
 * setting the chip takes, slowest first, with prefetch off and on where
 * the chip has it:
 *   - sets the chip and reads IDENTIFY, compared with the reference;
 *   - reads the test sector 16 times with READ SECTORS (after the first
 *     read it comes from the drive's buffer, so only the data port is
 *     timed), 16-bit and 32-bit, each read compared with the reference;
 *   - reads a 16-sector block with one READ SECTORS, twice, compared with
 *     the block read at the slowest setting: the drive goes busy between
 *     sectors, where a prefetching chip can read past a sector's end;
 *   - writes the drive's sector buffer 16 times with WRITE BUFFER (E8h),
 *     16-bit and 32-bit, then puts the slowest setting back and reads the
 *     buffer with READ BUFFER (E4h) to check what arrived. WRITE BUFFER
 *     never reaches the media: nothing is written to the disk. A drive
 *     that refuses it gets read timings only;
 *   - puts the slowest setting back and appends the rows to the CSV.
 * The fastest of the 16 transfers is kept, as ns per transfer (a word for
 * 16-bit, a dword for 32-bit), timed with the 8254 (0.84 us per count,
 * over 256 or 128 transfers).
 *
 * A setting can hang the PC. Before each one HardTime writes its place to
 * HARDTIME.RUN beside the CSV and commits it to disk. Run it again with the
 * same CSV after a reset: it records that setting as HUNG and carries on
 * with the next. On a chip with clock counts, a setting with no more
 * active and no more recovery clocks than one that hung (same prefetch
 * state) is skipped; on a chip with coded settings (Promise, SiS, UMC,
 * 2015PL, SiS 407), every later setting with the same prefetch state is
 * (on the Promise only within its group: plain, bit 7 clear, IORDY). The CSV and HARDTIME.RUN are only written with the
 * slowest setting in place. A floppy is the safest place for them.
 *
 * Esc stops after the current setting. At the end the chip is left at its
 * slowest setting: run VLBPIO to set the speed you want.
 *
 * Exit codes: 0 done; 1 no drive or no controller to time; 2 stopped with
 * Esc; 3 any other error.
 *
 * Build (Open Watcom, 16-bit DOS, in this folder):
 *   wcl -bt=dos -mm -0 -os -wx -q hardtime.c
 */
#define VLBPIO_LIB
#include "../vlbpio/vlbpio.c"
#include <conio.h>
#include <io.h>                         /* isatty */
#include <malloc.h>                     /* _fmalloc */
#include "../common/jumpers.c"     /* IDETEST's list of the cards no probe finds, and their jumpers */

#define TRIES 16
#define HT_OK 0
#define HT_NOTHING 1
#define HT_STOPPED 2
#define HT_ERROR 3

/* 16-bit and 32-bit string I/O on the data port (186+ and 386+ opcodes,
 * written as bytes: the build is 8086 code). rep_insd is probe.c's. */
void ht_insw(void far *b, unsigned port, unsigned n);
#pragma aux ht_insw = "cld" 0xF3 0x6D parm [es di] [dx] [cx] modify [di cx];
void ht_outsw(void far *b, unsigned port, unsigned n);
#pragma aux ht_outsw = "push ds" "push es" "pop ds" "cld" 0xF3 0x6F "pop ds" parm [es si] [dx] [cx] modify [si cx];
void ht_outsd(void far *b, unsigned port, unsigned n);
#pragma aux ht_outsd = "push ds" "push es" "pop ds" "cld" 0xF3 0x66 0x6F "pop ds" parm [es si] [dx] [cx] modify [si cx];

/* The channel under test: the primary, or an XT-IDE card (/XTIDE). RG(HB, n)
 * is the port of its ATA register n. */
#define HB (CHN->base)
#define HC (CHN->ctl)

/* One sector through the data port hb; on an XT-IDE card two bytes a word.
 * In line, and with the port in a local: they run inside the timed part. */
#define ht_in16(b)  if (xt_base) xt_in16((b), 256);  else ht_insw((b), hb, 256)
#define ht_out16(b) if (xt_base) xt_out16((b), 256); else ht_outsw((b), hb, 256)

/* ------------------------------------------------------------------ */
/* Timer: channel 0 in mode 2 counts down by 1 per 1/1193182 s         */
/* ------------------------------------------------------------------ */
#define PIT_HZ 1193182.0
static int pit2 = 0;
static void pit_mode2(int on)
{
    if (on == pit2) return;
    CLI();
    OUT(0x43, on ? 0x34 : 0x36);        /* mode 2, or back to mode 3 as the BIOS sets it */
    OUT(0x40, 0); OUT(0x40, 0);         /* divisor 65536: still 18.2 Hz */
    STI();
    pit2 = on;
}
static unsigned pit_count(void)
{
    unsigned char lo, hi;
    OUT(0x43, 0x00);
    lo = IN(0x40); hi = IN(0x40);
    return ((unsigned)hi << 8) | lo;
}

/* ------------------------------------------------------------------ */
/* The test sector and the drive commands                              */
/* ------------------------------------------------------------------ */
static unsigned char ref[512];          /* the test sector, read at the slowest setting */
static unsigned char rbuf[512];         /* what each read brought */
static unsigned char wbuf[512];         /* what WRITE BUFFER sends */
static unsigned long t_lba;             /* the test sector */
static unsigned char t_dh, t_s, t_clo, t_chi;   /* its task-file values */
static int use32 = 0;                   /* 32-bit transfers are tried */
static int has_wbuf = 0;                /* the drive takes WRITE BUFFER */

static void test_regs(unsigned long lba)
{
    const unsigned *w = dr[0].id;
    t_lba = lba;
    if (w[49] & 0x0200) {
        t_dh = (unsigned char)(0xE0 | ((lba >> 24) & 0x0F));
        t_s = (unsigned char)lba; t_clo = (unsigned char)(lba >> 8); t_chi = (unsigned char)(lba >> 16);
    } else {
        unsigned heads = w[3], spt = w[6];
        unsigned long cyl;
        if ((w[53] & 1) && w[55] && w[56]) { heads = w[55]; spt = w[56]; }
        cyl = lba / ((unsigned long)heads * spt);
        t_dh = (unsigned char)(0xA0 | ((lba / spt) % heads));
        t_s = (unsigned char)(lba % spt + 1);
        t_clo = (unsigned char)cyl; t_chi = (unsigned char)(cyl >> 8);
    }
}

/* Send a command for the test sector (or with no sector: WRITE BUFFER,
 * READ BUFFER) and wait for DRQ. 0 = data ready, -1 = error or timeout. */
static int cmd_gon(unsigned char cmd, unsigned char count)
{
    int st;
    OUT(RG(HB, 6), t_dh);
    delay400(HC);
    if (wait_bsy(HC, 18) < 0) return -1;
    OUT(RG(HB, 2), count); OUT(RG(HB, 3), t_s); OUT(RG(HB, 4), t_clo); OUT(RG(HB, 5), t_chi);
    OUT(RG(HB, 7), cmd);
    delay400(HC);
    st = wait_drq(HC, 36);
    if (st < 0 || (st & 0x01) || !(st & 0x08)) { (void)IN(RG(HB, 7)); return -1; }
    return 0;
}
static int cmd_go(unsigned char cmd) { return cmd_gon(cmd, 1); }

/* What the drive still wants or offers after a transfer: 32-bit on a card
 * that moves only 16 bits leaves half the sector. 'wr' writes zero words
 * into it, else it is read out. Returns the words moved. */
static unsigned drain(int wr)
{
    unsigned n = 0;
    delay400(HC);
    while ((IN(HC) & 0x88) == 0x08 && n < 512) {
        if (wr) xt_outw(HB, 0); else (void)xt_inw(HB);
        n++;
    }
    return n;
}

static unsigned words_differ(const unsigned char *a, const unsigned char *b)
{
    unsigned i, n = 0;
    for (i = 0; i < 512; i += 2) if (a[i] != b[i] || a[i + 1] != b[i + 1]) n++;
    return n;
}

/* READ SECTORS of the test sector TRIES times. Returns the fastest
 * transfer in timer counts, 0 if a command failed. *bad: the most words
 * that differed from the reference; *left: the most words left over. */
static unsigned t_read(int dw, unsigned *bad, unsigned *left)
{
    unsigned k, best = 0xFFFF, c0, c1, n, hb = HB;
    *bad = 0; *left = 0;
    for (k = 0; k < TRIES; k++) {
        if (cmd_go(0x20)) return 0;
        CLI();
        c0 = pit_count();
        if (dw) rep_insd((void far *)rbuf, hb, 128); else ht_in16((void far *)rbuf);
        c1 = pit_count();
        STI();
        n = drain(0);
        if (n > *left) *left = n;
        (void)IN(RG(HB, 7));
        if ((unsigned)(c0 - c1) < best) best = (unsigned)(c0 - c1);
        n = words_differ(rbuf, ref);
        if (n > *bad) *bad = n;
    }
    return best;
}

/* WRITE BUFFER TRIES times. Returns the fastest transfer in timer counts,
 * 0 if a command failed. *left: the most words the drive still wanted. */
static unsigned t_write(int dw, unsigned *left)
{
    unsigned k, best = 0xFFFF, c0, c1, n, hb = HB;
    int st;
    *left = 0;
    for (k = 0; k < TRIES; k++) {
        if (cmd_go(0xE8)) return 0;
        CLI();
        c0 = pit_count();
        if (dw) ht_outsd((void far *)wbuf, hb, 128); else ht_out16((void far *)wbuf);
        c1 = pit_count();
        STI();
        n = drain(1);
        if (n > *left) *left = n;
        st = wait_bsy(HC, 18);
        (void)IN(RG(HB, 7));
        if (st < 0 || (st & 0x01)) return 0;
        if ((unsigned)(c0 - c1) < best) best = (unsigned)(c0 - c1);
    }
    return best;
}

/* The multi-sector check: READ SECTORS of MSEC sectors in one command, so
 * the drive goes busy between sectors, where a prefetching chip can read
 * ahead past a sector's last word. Only reads: the block can lie in a
 * partition. */
#define MSEC 16
#define MTRIES 2
static unsigned char __far *mref;               /* the block, read at the slowest setting (far heap) */
static unsigned char __far *mbuf;
static unsigned long m_lba;
static int has_multi = 0;               /* the reference block was read the same twice */

/* Reads the block into dst. Returns the sectors read (MSEC = all);
 * *cnt: timer counts from the first sector's data to the last word,
 * the drive's busy time between sectors included. */
static int m_st = 0;                    /* m_read: the status it stopped on, -1 a timeout */
static char m_why[48] = "not checked: no reference block";
static unsigned m_read(int dw, unsigned char __far *dst, unsigned long *cnt)
{
    unsigned i, c0, c1, hb = HB;
    unsigned long keep = t_lba;
    int st;
    *cnt = 0;
    test_regs(m_lba);
    st = cmd_gon(0x20, MSEC);
    test_regs(keep);
    if (st) { m_st = IN(RG(HB, 7)); return 0; }
    for (i = 0; i < MSEC; i++) {
        if (i) {
            c0 = pit_count();
            delay400(HC);                            /* the drive sets BSY after the last word */
            st = wait_drq(HC, 36);
            c1 = pit_count();
            *cnt += (unsigned)(c0 - c1);
            if (st < 0 || (st & 0x01) || !(st & 0x08)) { m_st = st; break; }
        }
        CLI();
        c0 = pit_count();
        if (dw) rep_insd((void far *)(dst + i * 512), hb, 128);
        else ht_in16((void far *)(dst + i * 512));
        c1 = pit_count();
        STI();
        *cnt += (unsigned)(c0 - c1);
    }
    (void)drain(0);
    (void)IN(RG(HB, 7));
    return i;
}

/* The words and sectors of a that differ from the reference block. */
static unsigned m_differ(const unsigned char __far *a, unsigned *secs)
{
    unsigned i, s, n = 0, ns;
    *secs = 0;
    for (s = 0; s < MSEC; s++) {
        ns = 0;
        for (i = s * 512; i < s * 512 + 512; i += 2)
            if (a[i] != mref[i] || a[i + 1] != mref[i + 1]) ns++;
        if (ns) { n += ns; (*secs)++; }
    }
    return n;
}

/* READ BUFFER into rbuf, 16-bit. 0 = read, -1 = refused. */
static int read_buffer(void)
{
    unsigned hb = HB;
    if (cmd_go(0xE4)) return -1;
    ht_in16((void far *)rbuf);
    (void)drain(0);
    (void)IN(RG(HB, 7));
    return 0;
}

/* IDENTIFY at the setting under test: the words that differ from the
 * reference, outside those that change with the transfer mode. -1: no
 * answer. */
static int id_check(void)
{
    int w, n = 0;
    if (identify(CHN, 0) != 1) return -1;
    for (w = 0; w < 256; w++) if (!id_volatile(w) && id[w] != dr[0].id[w]) n++;
    return n;
}

/* ------------------------------------------------------------------ */
/* The settings                                                        */
/* ------------------------------------------------------------------ */
static struct ctl *c = 0;               /* VLBPIO's setter, 0 = none */
static const char *cname = 0;           /* its probe name */
static const signed char *codes = 0;    /* a level chip's raw settings, slowest first */
static int nset = 1, npf = 1;           /* settings; 2 = with prefetch off and on */
static unsigned char cur_byte = 0;      /* the chip byte of the setting under test (level chips) */           /* settings; 2 = with prefetch off and on */
static unsigned bus10 = 0;

/* speed, +8 max, +16 fast, +32 1F3h bit 7 clear (as PROMISE.SYS writes it with
 * both drives at speed 7), +64 IORDY mode (its /D0:A: speed 1; speed 7 tried
 * too). The IORDY runs come last: only for a master with PIO 3 and IORDY. */
static const signed char cd_promise[] = { 0, 1, 2, 3, 4, 5, 6, 7, 15, 23, 31, 39, 47, 55, 63, 65, 71, 79, 87, 95, -1 };
static const signed char cd_sis[]     = { 7, 6, 5, 4, 3, 2, 1, 0, -1 };
static const signed char cd_umc[]     = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, -1 };
static const signed char cd_2015pl[]  = { 3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, -1 };
static const signed char cd_sis407[]  = { 0, 1, 2, -1 };

struct setting { unsigned a, r; int code; char text[40]; };

static char g_ctlname[100];

/* The k-th setting, slowest first: on a clock-count chip by total cycle,
 * then by active clocks, both from the most. */
static void nth_setting(int k, struct setting *s)
{
    s->a = s->r = 0; s->code = -1; s->text[0] = 0;
    if (c && c->set) {
        unsigned cyc, a;
        int i = 0;
        for (cyc = c->amax + c->rmax; cyc >= c->amin + c->rmin; cyc--)
            for (a = c->amax; a >= c->amin; a--) {
                unsigned r = cyc - a;
                if (a > cyc || r < c->rmin || r > c->rmax) continue;
                if (i++ == k) {
                    s->a = a; s->r = r;
                    sprintf(s->text, "active %u + recovery %u clocks", a, r);
                    return;
                }
            }
    } else if (codes) {
        s->code = codes[k];
        if (!strcmp(cname, "promise"))
            sprintf(s->text, "speed %d%s%s%s%s", s->code & 7, (s->code & 8) ? " + max" : "", (s->code & 16) ? " + fast" : "",
                    (s->code & 32) ? " + b7=0" : "", (s->code & 64) ? " + IORDY" : "");
        else if (!strcmp(cname, "sis")) sprintf(s->text, "wait states %d", s->code);
        else if (!strcmp(cname, "umc")) sprintf(s->text, s->code > 11 ? "speed 11 (driver's DCh)" : "speed %d", s->code);
        else if (!strcmp(cname, "2015pl")) {
            static const char *tn[3] = { "default", "PIO 3", "PIO 4" };
            static const char *bn[4] = { "25", "33", "40", "50" };
            sprintf(s->text, "%s table, %s MHz", tn[s->code / 4], bn[s->code % 4]);
        } else if (!strcmp(cname, "sis407")) {
            static const char *sn[3] = { "Normal", "Medium", "Fast" };
            sprintf(s->text, "%s", sn[s->code]);
        } else sprintf(s->text, "code %d", s->code);
    } else strcpy(s->text, xt_base ? xt_modename() : "as found");
}

static int count_settings(void)
{
    int n = 0;
    if (c && c->set)
        return (int)((c->amax - c->amin + 1) * (c->rmax - c->rmin + 1));
    if (codes) {
        while (codes[n] >= 0 && !(codes == cd_promise && (codes[n] & 64) && !(pr_iordy_bits() & 0x10))) n++;
        return n;
    }
    return 1;
}

/* Set the chip; pf: 1 on, 0 off, -1 leave. Quiet. Returns 0 if the chip
 * didn't take it. */
static int set_chip(const struct setting *s, int pf)
{
    static char what[400];
    int ok = 1;
    if (!c) return 1;
    out_muted = 1;
    pf_given = pf >= 0;
    opt_pf = pf;
    opt_pw = -1;
    g_pf_done = g_pw_done = -1;
    g_fifo_note[0] = 0;
    g_vpbyte = 0;
    if (c->set) c->set(s->a, s->r);
    else {
        g_code = s->code;
        ok = c->level(0, what);
        g_code = -1;
    }
    out_muted = 0;
    return ok;
}

static struct setting slowest;
static void set_safe(void)
{
    (void)set_chip(&slowest, npf == 2 ? 0 : -1);
}

/* ------------------------------------------------------------------ */
/* The CSV and the run file                                            */
/* ------------------------------------------------------------------ */
static const char *csvname = 0;
static char runname[80];
static char g_model[44], g_hash[8];
static int asked = 0;                   /* g_ctlname came from the card list (no chip found) */
static int nrun = 0;                    /* combinations: settings x prefetch states */
static int hung[64], nhung = 0;         /* combinations that hung */

static unsigned long serial_hash(const char *t)
{
    unsigned long hv = 0x811C9DC5UL;
    for (; *t; t++) {
        hv ^= (unsigned char)toupper((unsigned char)*t);
        hv = (hv * 0x01000193UL) & 0xFFFFFFFFUL;
    }
    return ((hv >> 24) ^ hv) & 0xFFFFFFUL;
}

static void commit(FILE *f)
{
    union REGS r;
    fflush(f);
    r.h.ah = 0x68; r.x.bx = fileno(f);
    int86(0x21, &r, &r);
}

static const char csv_head[] =
    "hardtime_version,controller,drive_model,serial_hash,test_sector,bus_mhz,cpu,run,runs,setting,"
    "active_clk,recovery_clk,active_ns,recovery_ns,cycle_ns,chip_byte,prefetch,bits,"
    "read_ns,read_kbs,read_check,write_ns,write_kbs,write_check,multi_kbs,multi_check,error\n";
static int head_due = 0;                /* the CSV's header is another HardTime's: write ours first */

struct result {
    int bits;
    double rns, wns, mkbs;              /* ns per transfer, KB/s; 0 = none */
    char rchk[40], wchk[40], mchk[48];
};

static void csv_text(FILE *f, const char *t)
{
    fputc('"', f);
    for (; *t; t++) fputc(*t == '"' ? '\'' : *t, f);
    fputc('"', f);
}

static int csv_rows(int k, const struct setting *s, int pf, const struct result *res, int nres, const char *err)
{
    FILE *f = fopen(csvname, "a");
    int i, bad;
    if (!f) return 0;
    fseek(f, 0L, SEEK_END);
    if (ftell(f) == 0L || head_due) { fputs(csv_head, f); head_due = 0; }
    for (i = 0; i < nres; i++) {
        const struct result *r = &res[i];
        fprintf(f, "%s,", build_id());
        csv_text(f, g_ctlname); fputc(',', f);
        csv_text(f, g_model); fputc(',', f);
        fprintf(f, "%s,%lu,", g_hash, t_lba);
        if (bus10) fprintf(f, "%u.%u", bus10 / 10, bus10 % 10);        /* empty: an XT-IDE card on a CPU before the 386 */
        fputc(',', f);
        csv_text(f, si_cpu);
        fprintf(f, ",%d,%d,", k + 1, nrun);
        csv_text(f, s->text); fputc(',', f);
        if (s->a) fprintf(f, "%u,%u,%lu,%lu,%lu,", s->a, s->r, ns_of(s->a), ns_of(s->r), ns_of(s->a + s->r));
        else fputs(",,,,,", f);
        if (cur_byte && s->code >= 0) fprintf(f, "%02X", cur_byte);
        fprintf(f, ",%s,%d,", pf < 0 ? "none" : pf ? "on" : "off", r->bits);
        if (r->rns > 0) fprintf(f, "%.0f,%.0f,", r->rns, r->bits / 8 * 1e9 / r->rns / 1024.0);
        else fputs(",,", f);
        csv_text(f, r->rchk); fputc(',', f);
        if (r->wns > 0) fprintf(f, "%.0f,%.0f,", r->wns, r->bits / 8 * 1e9 / r->wns / 1024.0);
        else fputs(",,", f);
        csv_text(f, r->wchk); fputc(',', f);
        if (r->mkbs > 0) fprintf(f, "%.0f,", r->mkbs); else fputc(',', f);
        csv_text(f, r->mchk); fputc(',', f);
        csv_text(f, err ? err : ""); fputc('\n', f);
    }
    commit(f);
    bad = ferror(f) != 0;
    if (fclose(f)) bad = 1;
    return !bad;
}

/* HARDTIME.RUN: who, then the next combination and the ones that hung. */
static void run_save(int next, int clean)
{
    FILE *f = fopen(runname, "w");
    int i;
    if (!f) return;
    fprintf(f, "%s|%s|%s|%s\n", csvname, cname ? cname : "-", g_hash, g_model);
    if (asked) fprintf(f, "label %s\n", g_ctlname);
    fprintf(f, "next %d\n", next);
    for (i = 0; i < nhung; i++) fprintf(f, "hung %d\n", hung[i]);
    if (clean) fprintf(f, "stopped\n");
    commit(f);
    fclose(f);
}

/* The card picked from the list in an interrupted run with this CSV and
 * drive, so a resumed run doesn't ask again. 0 if there is none. */
static int run_label(char *out, int max)
{
    FILE *f = fopen(runname, "r");
    static char line[200], want[200];
    int got = 0, l;
    if (!f) return 0;
    sprintf(want, "%s|-|%s|%s\n", csvname, g_hash, g_model);
    if (fgets(line, sizeof line, f) && !stricmp(line, want))
        while (fgets(line, sizeof line, f))
            if (!strncmp(line, "label ", 6)) {
                strncpy(out, line + 6, max - 1);
                out[max - 1] = 0;
                l = (int)strlen(out);
                while (l && (out[l - 1] == '\n' || out[l - 1] == '\r')) out[--l] = 0;
                /* the card list's name for it before 2026-12-23 */
                if (!strncmp(out, "Promise PDC20230-B", 18)) memmove(out + 16, out + 17, strlen(out + 17) + 1);
                got = 1;
            }
    fclose(f);
    return got;
}

/* Returns the combination that was running when the PC was reset, or -1.
 * *clean: the run was stopped with Esc there, not reset. */
static int run_load(int *clean)
{
    FILE *f = fopen(runname, "r");
    static char line[200], want[200];
    int next = -1, v;
    *clean = 0;
    if (!f) return -1;
    sprintf(want, "%s|%s|%s|%s\n", csvname, cname ? cname : "-", g_hash, g_model);
    if (!fgets(line, sizeof line, f) || stricmp(line, want)) {
        fclose(f);
        printf("%s is from another run (another CSV, card or drive): starting from the first setting.\n", runname);
        return -1;
    }
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "next %d", &v) == 1) next = v;
        else if (sscanf(line, "hung %d", &v) == 1 && nhung < 64) hung[nhung++] = v;
        else if (!strncmp(line, "stopped", 7)) *clean = 1;
    }
    fclose(f);
    return next;
}

/* A combination at least as fast as one that hung: no more active and no
 * more recovery clocks, same prefetch state. Clock-count chips only. */
static int beyond_hang(int k)
{
    struct setting s, h;
    int i;
    if (!c) return -1;
    if (!c->set) {                      /* level chips: settings get faster down the list */
        for (i = 0; i < nhung; i++)
            if (hung[i] % npf == k % npf && hung[i] < k
                && (codes != cd_promise || codes[hung[i] / npf] / 32 == codes[k / npf] / 32)) return hung[i];
        return -1;
    }
    nth_setting(k / npf, &s);
    for (i = 0; i < nhung; i++) {
        if (hung[i] % npf != k % npf) continue;
        nth_setting(hung[i] / npf, &h);
        if (s.a <= h.a && s.r <= h.r) return hung[i];
    }
    return -1;
}

/* ------------------------------------------------------------------ */
/* One combination                                                      */
/* ------------------------------------------------------------------ */
#define BITS(w) (xt_base ? 8 : (w) ? 32 : 16)            /* the CSV's bits column */
#define NTR(w)  (xt_base ? 512 : (w) ? 128 : 256)        /* transfers in a sector */
static double ns_per(unsigned counts, unsigned n) { return counts * 1e9 / PIT_HZ / n; }

/* Which 32-bit transfers work, checked once at the slowest setting for
 * each prefetch state ([0] off or none, [1] on): a card that moves only
 * 16 bits per 32-bit access (or, like the CMD 640, only with read ahead
 * on) isn't timed 32-bit at every setting. */
static int ok32r[2], ok32w[2];
static const char *no32why[2];          /* 32-bit left out by rule, not by the check */

/* Cards never timed 32-bit (Douglar, 2026-12-09): the ADD2 and the PiC
 * 1288A-125 don't do it; the Promise PDC20230B needs a special unlock
 * (the "VLB sync") and gains nothing; the CMD 640's data port takes 32-bit
 * only with read ahead on. pf: 1 on, 0 off, -1 none. */
static const char *no32_rule(int pf)
{
    if (cname && !strcmp(cname, "add2")) return "the ADD2 has no 32-bit transfers";
    if (!strncmp(g_ctlname, "PiC 1288A-125", 13)) return "the PiC 1288A-125 has no 32-bit transfers";
    if (!strncmp(g_ctlname, "Promise PDC20230B", 17)) return "the PDC20230B needs an unlock for 32-bit and gains nothing";
    if (cname && !strcmp(cname, "cmd") && pf != 1) return "the CMD 640 does 32-bit only with read ahead on";
    return 0;
}

static void probe32(void)
{
    int p;
    unsigned t, bad, left, i;
    ok32r[0] = ok32r[1] = ok32w[0] = ok32w[1] = 0;
    no32why[0] = no32why[1] = 0;
    if (!use32) return;
    OUT(HC, 0x0A);
    for (p = 0; p < npf; p++) {
        no32why[p] = no32_rule(npf == 2 ? p : -1);
        if (no32why[p]) continue;
        (void)set_chip(&slowest, npf == 2 ? p : -1);
        t = t_read(1, &bad, &left);
        ok32r[p] = t && left < 64 && !bad;
        if (has_wbuf) {
            for (i = 0; i < 512; i++) wbuf[i] = (unsigned char)(i * 53 + p * 7 + 1);
            t = t_write(1, &left);
            set_safe();
            if (t && left < 64) ok32w[p] = read_buffer() || !words_differ(rbuf, wbuf);
        }
    }
    set_safe();
    OUT(HC, 0x08);
}

/* Rows per combination: 16-bit, and 32-bit if either direction works. */
static int nwidths(int pf)
{
    int p = pf == 1;
    return use32 && (ok32r[p] || ok32w[p]) ? 2 : 1;
}

static void one(int k, const struct setting *s, int pf, struct result *res, int *nres, char *err)
{
    int w, idn, p = pf == 1;
    unsigned t, bad, left;
    *nres = 0; err[0] = 0;
    for (w = 0; w < 2; w++) {
        res[w].bits = BITS(w);
        res[w].rns = res[w].wns = res[w].mkbs = 0;
        res[w].rchk[0] = res[w].wchk[0] = res[w].mchk[0] = 0;
    }
    *nres = nwidths(pf);

    OUT(HC, 0x0A);                                   /* nIEN: no IRQs while we poll */
    cur_byte = 0;
    if (!set_chip(s, pf)) { strcpy(err, "the chip didn't take the setting"); goto done; }
    cur_byte = g_vpbyte;
    if (codes == cd_promise && (s->code & 64) && !(pr_c4 & 0x10)) strcpy(err, "1F4h bit 4 (IORDY) reads back 0");
    idn = id_check();
    if (idn < 0) { strcpy(err, "no answer to IDENTIFY"); goto done; }
    if (idn > 0) sprintf(err, "IDENTIFY read %d words wrong", idn);

    for (w = 0; w < *nres; w++) {
        struct result *r = &res[w];
        if (w && !ok32r[p]) { strcpy(r->rchk, "not tested: 16 bits per transfer"); continue; }
        t = t_read(w, &bad, &left);
        if (!t) strcpy(r->rchk, "FAILED: READ SECTORS");
        else {
            r->rns = ns_per(t, NTR(w));
            if (w && left >= 64) { strcpy(r->rchk, "16 bits per transfer"); r->rns = 0; }
            else if (bad) sprintf(r->rchk, "BAD %u words", bad);
            else strcpy(r->rchk, "OK");
        }
    }
    for (w = 0; w < *nres; w++) {                       /* the multi-sector check */
        struct result *r = &res[w];
        unsigned m, got, worst = 0, wsecs = 0, nb, secs;
        unsigned long cnt, best = 0;
        if (!has_multi) { sprintf(r->mchk, "%.47s", m_why); continue; }
        if (w && r->rns <= 0) { strcpy(r->mchk, "not checked: no 32-bit reads"); continue; }
        for (m = 0; m < MTRIES; m++) {
            got = m_read(w, mbuf, &cnt);
            if (got < MSEC) { sprintf(r->mchk, "FAILED: READ SECTORS stopped at sector %u of %u", got + 1, MSEC); break; }
            if (!best || cnt < best) best = cnt;
            nb = m_differ(mbuf, &secs);
            if (nb > worst) { worst = nb; wsecs = secs; }
        }
        if (r->mchk[0]) continue;
        if (best) r->mkbs = MSEC * 512.0 / (best / PIT_HZ) / 1024.0;
        if (worst) sprintf(r->mchk, "BAD %u words in %u of %u sectors", worst, wsecs, MSEC);
        else strcpy(r->mchk, "OK");
    }
    for (w = 0; w < *nres; w++) {
        struct result *r = &res[w];
        unsigned i;
        if (!has_wbuf) { strcpy(r->wchk, "no WRITE BUFFER"); continue; }
        if (w && !ok32w[p]) { strcpy(r->wchk, "not tested: 16 bits per transfer"); continue; }
        for (i = 0; i < 512; i++) wbuf[i] = (unsigned char)(i * 37 + k * 11 + w * 101 + (i >> 8));
        if (w && !set_chip(s, pf)) { strcpy(r->wchk, "the chip didn't take the setting"); continue; }
        t = t_write(w, &left);
        set_safe();
        if (!t) { strcpy(r->wchk, "FAILED: WRITE BUFFER"); continue; }
        r->wns = ns_per(t, NTR(w));
        if (w && left >= 64) { strcpy(r->wchk, "16 bits per transfer"); r->wns = 0; continue; }
        if (read_buffer()) { strcpy(r->wchk, "not checked: READ BUFFER refused"); continue; }
        bad = words_differ(rbuf, wbuf);
        if (bad) sprintf(r->wchk, "BAD %u words", bad);
        else strcpy(r->wchk, "OK");
    }
done:
    set_safe();
    OUT(HC, 0x08);                                   /* IRQs back on */
}

static void show(int k, const struct setting *s, int pf, const struct result *res, int nres, const char *err)
{
    int w;
    printf("%4d/%d %-28s %-4s", k + 1, nrun, s->text, pf < 0 ? "" : pf ? "PF+" : "PF-");
    for (w = 0; w < nres; w++) {
        printf(" %d: R ", res[w].bits);
        if (res[w].rns > 0) printf("%4.0f", res[w].rns); else printf("   -");
        printf(" W ");
        if (res[w].wns > 0) printf("%4.0f", res[w].wns); else printf("   -");
        if (strcmp(res[w].rchk, "OK") || (has_wbuf && strcmp(res[w].wchk, "OK")) || (has_multi && strcmp(res[w].mchk, "OK"))) printf("!");
    }
    if (err && err[0]) printf("  %s", err);
    printf("\n");
}

/* ------------------------------------------------------------------ */
/* The test sector: one no partition uses                              */
/* ------------------------------------------------------------------ */
static unsigned long drv_size(void)
{
    const unsigned *w = dr[0].id;
    if (w[49] & 0x0200) return w[60] | ((unsigned long)w[61] << 16);
    return (unsigned long)w[1] * w[3] * w[6];
}

static unsigned long pick_sector(char *why)
{
    unsigned long size = drv_size(), first = 0xFFFFFFFFUL, end = 0, st, ln;
    int i, any = 0;
    memcpy(id, dr[0].id, sizeof id);                    /* read_sector's geometry */
    if (!read_sector(CHN, 0, 0UL, (dr[0].id[49] & 0x0200) != 0)) { strcpy(why, "sector 0 couldn't be read"); return 0; }
    if (sec[510] == 0x55 && sec[511] == 0xAA)
        for (i = 0; i < 4; i++) {
            const unsigned char *p = sec + 446 + 16 * i;
            if (!p[4]) continue;
            st = p[8] | ((unsigned long)p[9] << 8) | ((unsigned long)p[10] << 16) | ((unsigned long)p[11] << 24);
            ln = p[12] | ((unsigned long)p[13] << 8) | ((unsigned long)p[14] << 16) | ((unsigned long)p[15] << 24);
            if (st < first) first = st;
            if (st + ln > end) end = st + ln;
            any = 1;
        }
    if (!any) { strcpy(why, "no partition table: sector 1"); return 1; }
    if (end < size) { sprintf(why, "after the last partition (sectors %lu-%lu unused)", end, size - 1); return size - 1; }
    if (first > 1) { sprintf(why, "before the first partition (sectors 1-%lu unused)", first - 1); return first - 1; }
    strcpy(why, "EVERY SECTOR IS IN A PARTITION: sector 0 (the partition table) is read instead");
    return 0;
}

/* ------------------------------------------------------------------ */
static void usage(void)
{
    printf("HARDTIME %s: a VL-bus IDE card's data-port timing at every setting\n\n"
           "HARDTIME file.csv [controller] [/BUS:n] [/NO32] [/NOPF] [/LABEL:text]\n"
           "         [/RESTART[:n]] [/XTIDE[:n]]\n\n"
           "file.csv     the results; rows are added to an existing file\n"
           "controller   optional; detected if left out. One of:\n"
           "             via via496 qdi winbond holtek opti add2 adi2 lion3 cmd vic\n"
           "             promise sis umc 2015pl sis407\n"
           "/BUS:n       VL-bus clock in MHz (default: measured)\n"
           "/NO32        16-bit transfers only\n"
           "/NOPF        prefetch off only\n"
           "/LABEL:text  text to add to the controller column\n"
           "/RESTART     ignore an interrupted run and start over\n"
           "/RESTART:n   the same, but start at run n\n"
           "/XTIDE[:n]   time the 8-bit XT-IDE card at port n, hex (default 300)\n\n"
           "Nothing is written to the disk: it reads one unused sector and writes only\n"
           "the drive's buffer (WRITE BUFFER).\n"
           "If the PC hangs, reset and run it again with the same CSV: it carries on.\n",
           build_id());
}

int main(int argc, char **argv)
{
    const char *want = 0, *label = 0;
    const struct probe *found = 0;
    int i, k, start = 0, restart = 0, restart_at = 0, no32 = 0, nopf = 0, stopped = 0;
    static char why[160], err[100];
    struct setting s;
    struct result res[2];
    int nres;
    unsigned xtide = 0;
    union REGS rg;

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (*a == '/' || *a == '-') {
            a++;
            if (!strnicmp(a, "BUS:", 4) && atoi(a + 4) >= 8 && atoi(a + 4) <= 66) bus10 = (unsigned)atoi(a + 4) * 10;
            else if (!stricmp(a, "NO32")) no32 = 1;
            else if (!stricmp(a, "NOPF")) nopf = 1;
            else if (!stricmp(a, "RESTART")) restart = 1;
            else if (!strnicmp(a, "RESTART:", 8) && atoi(a + 8) >= 1) { restart = 1; restart_at = atoi(a + 8); }
            else if (!stricmp(a, "XTIDE")) xtide = 0x300;
            else if (!strnicmp(a, "XTIDE:", 6) && a[6]) xtide = (unsigned)strtoul(a + 6, 0, 16);
            else if (!strnicmp(a, "LABEL:", 6) && a[6]) label = a + 6;
            else { usage(); return HT_ERROR; }
        } else if (!csvname) csvname = a;
        else if (!want) want = a;
        else { usage(); return HT_ERROR; }
    }
    if (!csvname) { usage(); return HT_ERROR; }
    if (want) {
        for (i = 0; ctls[i].name && stricmp(want, ctls[i].name); i++) ;
        if (!ctls[i].name) { printf("No controller called %s\n\n", want); usage(); return HT_ERROR; }
    }
    if (xtide && want) { printf("/XTIDE doesn't go with a controller name.\n"); return HT_ERROR; }
    if (xtide && (xtide < 0x200 || xtide > 0x3E0 || (xtide & 0x0F))) {
        printf("/XTIDE:%X: the card's port is 200 to 3E0, in steps of 10 (hex).\n", xtide);
        return HT_ERROR;
    }
    /* HARDTIME.RUN beside the CSV */
    strncpy(runname, csvname, sizeof runname - 14);
    runname[sizeof runname - 14] = 0;
    for (i = (int)strlen(runname); i > 0 && runname[i - 1] != '\\' && runname[i - 1] != ':' && runname[i - 1] != '/'; i--) ;
    strcpy(runname + i, "HARDTIME.RUN");

    printf("HARDTIME %s: VL-bus IDE data-port timing at every setting\n", build_id());
    rg.x.ax = 0x1600;
    int86(0x2F, &rg, &rg);
    if (rg.h.al != 0x00 && rg.h.al != 0x80) { printf("Windows is running: HardTime only works from plain DOS.\n"); return HT_ERROR; }
    if (!xtide && !cpu386()) { printf("HardTime needs a 386 or later, except for an XT-IDE card (/XTIDE).\n"); return HT_ERROR; }
    if (xtide) {
        if (!xt_find(xtide)) {
            printf("No drive answers on an XT-IDE card at %03Xh.\n", xtide);
            xt_why(xtide);
            return HT_NOTHING;
        }
        PRI = CHN = &xt_chan;
        no32 = nopf = 1;
    }

    /* bus clock, as VLBPIO measures it */
    {
        const char *how = "given with /BUS";
        out_muted = 1; bi_pit(1); sys_report(); bi_pit(0); out_muted = 0;   /* also si_cpu */
        if (!bus10) {
            bus10 = si_fsb10;
            how = "measured";
            if (bus10 > 520) { bus10 /= 2; how = "half the measured CPU bus clock"; }
            if (bus10 < 140 && xt_base) bus10 = 0;
            else if (bus10 < 140) { bus10 = 333; how = "ASSUMED: it couldn't be measured. Give it with /BUS:n"; }
        }
        si_fsb10 = bus10;
        if (bus10) tps = 10000000UL / bus10;
        out_sect("\nRun:");
        if (!bus10) out_kv("Bus clock", "not measured (it needs a 386)");
        else out_kv("Bus clock", "%u.%u MHz (%s)", bus10 / 10, bus10 % 10, how);
        out_kv("CPU", "%s", si_cpu);
    }

    /* controller */
    if (!xt_base) found = detect(want);
    if (xt_base) ;                                     /* named below, once the drive is known */
    else if (!found && want && (found = forced_probe(want)) != 0) {
        cname = found->name;
        sprintf(g_ctlname, "%.60s", found->chip);
        printf("%s: its probe found nothing, so it is set without it, as asked (manual override).\n", found->chip);
        for (i = 0; ctls[i].name && strcmp(ctls[i].name, cname); i++) ;
        if (ctls[i].name) { c = &ctls[i]; ctl_fix(c); }
    } else if (found) {
        cname = found->name;
        sprintf(g_ctlname, "%.60s", exact_chip(found));
        for (i = 0; ctls[i].name && strcmp(ctls[i].name, cname); i++) ;
        if (!strcmp(cname, "winbond") && !wb_a) ;      /* W83759 mode: jumper timing */
        else if (ctls[i].name) { c = &ctls[i]; ctl_fix(c); }
    } else if (want) {
        printf("%s was asked for, but its probe found nothing, and it can't be set without it.\n", want);
        return HT_NOTHING;
    } else asked = 1;                                  /* asked once the drive is known */
    if (c) {                                           /* a QD6500 strapped to 170h isn't the primary's */
        static char why[160];
        if (!chan_ok(cname, 0, why)) {
            printf("%s: HardTime times the primary channel only.\n", why);
            return HT_NOTHING;
        }
    }

    /* the drive */
    drives_before();
    if (dr[0].kind != 1) {
        out_info("HardTime needs an ATA drive as %s master. Nothing done.", xt_base ? "the XT-IDE card's" : "primary");
        return HT_NOTHING;
    }
    strcpy(g_model, dr[0].model);
    {
        char sn[24];
        memcpy(id, dr[0].id, sizeof id);
        id_string(sn, 10, 10);
        sprintf(g_hash, "%06lX", serial_hash(sn));
    }

    /* the XT-IDE card: its mode, and its bus timed as for an unknown card
     * (on an 8088 those loops take too long for the timer) */
    if (xt_base) {
        char bus[64];
        sprintf(g_ctlname, "XT-IDE card at %03Xh, %s", xt_base, xt_modename());
        if (cpu386()) {
            OUT(RG(HB, 6), 0xA0);
            bc_port = RG(HB, 7);
            bus_guess(bus);
            if (bus[0]) { strcat(g_ctlname, ", "); strcat(g_ctlname, bus); }
        }
    }

    /* no chip found: the card and its jumpers, from IDETEST's list, or
     * the answers given before an interrupted run */
    if (asked) {
        int resumed = !restart && run_label(g_ctlname, sizeof g_ctlname);
        if (!resumed && isatty(0)) {
            out_blank();
            out_info("No software-configurable controller was found. Pick the card for the CSV "
                     "rows; a jumper card then gets its jumper questions.");
            flush_all();
            pick_controller(g_ctlname, sizeof g_ctlname);
        }
        if (!g_ctlname[0]) strcpy(g_ctlname, "not detected");
    }
    if (label) { strcat(g_ctlname, ", "); strncat(g_ctlname, label, sizeof g_ctlname - strlen(g_ctlname) - 1); }
    out_blank();
    out_kv("Controller", "%s%s", g_ctlname, c ? "" : xt_base ? ": it has no timing to set" : ": HardTime can't set it, so only its current setting is timed");

    if (!xt_base) drives_set(4);                        /* the drive's fastest PIO mode; an XT-IDE card is far slower */

    /* the settings */
    if (c && !c->set) {
        if (!strcmp(cname, "promise")) codes = cd_promise;
        else if (!strcmp(cname, "sis")) codes = cd_sis;
        else if (!strcmp(cname, "umc")) codes = cd_umc;
        else if (!strcmp(cname, "2015pl")) codes = cd_2015pl;
        else if (!strcmp(cname, "sis407")) codes = cd_sis407;
        else c = 0;
    }
    nset = count_settings();
    nth_setting(0, &slowest);
    npf = 1;
    if (c && !nopf && dr[1].kind != 2) {                /* does the setter know a prefetch bit? */
        (void)set_chip(&slowest, 1);
        if (g_pf_done == 1) npf = 2;
    }
    set_safe();
    nrun = nset * npf;
    use32 = !no32;

    /* the test sector and its reference */
    t_lba = pick_sector(why);
    test_regs(t_lba);
    out_kv("Test sector", "%lu, %s", t_lba, why);
    memcpy(id, dr[0].id, sizeof id);
    if (!read_sector(CHN, 0, t_lba, (dr[0].id[49] & 0x0200) != 0)) {
        out_info("The test sector couldn't be read at the slowest setting. Nothing done.");
        return HT_ERROR;
    }
    memcpy(ref, sec, 512);
    OUT(HC, 0x0A);
    /* the multi-sector block: from the test sector on, or ending at it near the end of the disk */
    {
        unsigned long size = drv_size(), cnt;
        unsigned secs;
        unsigned n1 = 0, n2 = 0, nd = 0;
        mref = _fmalloc(MSEC * 512); mbuf = _fmalloc(MSEC * 512);
        m_lba = t_lba + MSEC <= size ? t_lba : (t_lba >= MSEC - 1 ? t_lba - (MSEC - 1) : 0);
        if (mref && mbuf) { n1 = m_read(0, mref, &cnt); if (n1 == MSEC) n2 = m_read(0, mbuf, &cnt); }
        if (n2 == MSEC) nd = m_differ(mbuf, &secs);
        has_multi = n2 == MSEC && !nd;
        if (has_multi)
            out_kv("Multi-sector", "sectors %lu-%lu, %u per READ SECTORS, read only", m_lba, m_lba + MSEC - 1, MSEC);
        else if (!mref || !mbuf) {
            strcpy(m_why, "not checked: no memory");
            out_kv("Multi-sector", "NOT CHECKED: no memory for the two blocks");
        } else if (nd) {
            strcpy(m_why, "not checked: reference read differently");
            out_kv("Multi-sector", "NOT CHECKED: sectors %lu-%lu read differently twice at the slowest setting (%u words in %u sectors)",
                   m_lba, m_lba + MSEC - 1, nd, secs);
        } else {
            sprintf(m_why, "not checked: stopped after %u sectors, %02Xh",
                    n1 < MSEC ? n1 : n2, m_st < 0 ? 0 : m_st);
            out_kv("Multi-sector", "NOT CHECKED: READ SECTORS of %u at %lu stopped after %u sectors at the slowest setting (status %02Xh%s)",
                   MSEC, m_lba, n1 < MSEC ? n1 : n2, m_st < 0 ? 0 : m_st, m_st < 0 ? ", timed out" : "");
        }
    }
    for (i = 0; i < 512; i++) wbuf[i] = (unsigned char)i;
    has_wbuf = cmd_go(0xE8) == 0;
    if (has_wbuf) { unsigned hb = HB; ht_out16((void far *)wbuf); (void)drain(1); (void)wait_bsy(HC, 18); }
    (void)IN(RG(HB, 7));
    OUT(HC, 0x08);
    out_kv("Writes", has_wbuf ? "WRITE BUFFER: the drive's buffer only, never the media"
                              : "the drive refuses WRITE BUFFER: reads only");
    probe32();
    if (use32)
        for (i = 0; i < npf; i++)
            if (no32why[i])
                out_kv(i ? "32-bit, PF on" : npf == 2 ? "32-bit, PF off" : "32-bit", "not timed: %s", no32why[i]);
            else
                out_kv(i ? "32-bit, PF on" : npf == 2 ? "32-bit, PF off" : "32-bit",
                       "reads %s; writes %s (checked at the slowest setting)",
                       ok32r[i] ? "work" : "move only 16 bits, so skipped",
                       !has_wbuf ? "untimed (no WRITE BUFFER)" : ok32w[i] ? "work" : "move only 16 bits, so skipped");
    out_kv("Settings", "%d%s, %s: %d runs", nset, npf == 2 ? " x prefetch off and on" : "",
           xt_base ? "8-bit" : use32 ? "16-bit, and 32-bit where it works" : "16-bit", nrun);
    out_kv("Results", "%s (place kept in %s)", csvname, runname);
    {                                                   /* a CSV started by another HardTime */
        FILE *f = fopen(csvname, "r");
        static char line[400], last[400];
        last[0] = 0;
        if (f) {
            while (fgets(line, sizeof line, f))
                if (!strncmp(line, "hardtime_version,", 17)) strcpy(last, line);
            fclose(f);
        }
        if (last[0] && strcmp(last, csv_head)) {
            head_due = 1;
            out_info("The CSV's columns are another HardTime's: the new rows get their own header line.");
        }
    }

    /* an interrupted run */
    if (!restart) {
        int clean, h = run_load(&clean);
        if (h >= 0 && h < nrun && clean) {
            out_kv("Resumed", "carrying on from run %d, where Esc stopped it", h + 1);
            start = h;
        } else if (h >= 0 && h < nrun) {
            struct result hr[2];
            int pf = npf == 2 ? h % 2 : -1;
            nth_setting(h / npf, &s);
            if (nhung < 64) hung[nhung++] = h;
            for (i = 0; i < 2; i++) {
                hr[i].bits = BITS(i); hr[i].rns = hr[i].wns = hr[i].mkbs = 0;
                strcpy(hr[i].rchk, "HUNG"); strcpy(hr[i].wchk, "HUNG"); strcpy(hr[i].mchk, "HUNG");
            }
            csv_rows(h, &s, pf, hr, nwidths(pf), "HUNG: the PC was reset during this setting");
            out_kv("Resumed", "run %d (%s) hung the PC; carrying on from run %d", h + 1, s.text, h + 2);
            start = h + 1;
        } else if (h >= nrun) start = nrun;
    } else {
        remove(runname);
        if (restart_at > nrun) { printf("There are only %d runs: /RESTART:%d is past the last.\n", nrun, restart_at); return HT_ERROR; }
        if (restart_at) {
            start = restart_at - 1;
            nth_setting(start / npf, &s);
            out_kv("Restarted", "from run %d (%s)", restart_at, s.text);
        }
    }
    printf("\n");
    flush_all();

    pit_mode2(1);
    for (k = start; k < nrun; k++) {
        int pf = npf == 2 ? k % 2 : -1, hk;
        if (kbhit() && getch() == 27) { stopped = 1; break; }
        nth_setting(k / npf, &s);
        hk = beyond_hang(k);
        if (hk >= 0) {
            for (i = 0; i < 2; i++) {
                res[i].bits = BITS(i); res[i].rns = res[i].wns = res[i].mkbs = 0;
                strcpy(res[i].rchk, "skipped"); strcpy(res[i].wchk, "skipped"); strcpy(res[i].mchk, "skipped");
            }
            sprintf(err, "skipped: no slower than run %d, which hung", hk + 1);
            if (!csv_rows(k, &s, pf, res, nwidths(pf), err)) { printf("CSV write FAILED\n"); break; }
            show(k, &s, pf, res, 0, err);
            continue;
        }
        run_save(k, 0);
        one(k, &s, pf, res, &nres, err);
        if (!csv_rows(k, &s, pf, res, nres, err)) { printf("Writing %s FAILED: stopped.\n", csvname); stopped = 1; break; }
        show(k, &s, pf, res, nres, err);
    }
    pit_mode2(0);
    set_safe();
    if (!stopped) remove(runname);
    else run_save(k, 1);
    printf("\n%s.%s\n",
           stopped ? "Stopped (run HARDTIME again to carry on, /RESTART to start over)" : "Done",
           c ? " The chip is at its slowest setting: run VLBPIO to set the speed you want." : "");
    return stopped ? HT_STOPPED : HT_OK;
}
