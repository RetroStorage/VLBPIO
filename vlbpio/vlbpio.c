/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/*
 * VLBPIO - set the PIO speed of a VL-bus IDE controller and its drives.
 *
 *   VLBPIO [options]               interactive: shows the system and what each
 *                                  level would set, asks, sets and checks
 *   VLBPIO pio [controller] [/DETECT:chip] [/P:n] [/V] [/BUS:n] [/PF:ON|OFF] [/PW:ON|OFF] [/IORDY:ON|OFF] [/32] [/R:rr=vv] [/LOG:file]
 *   VLBPIO /?  or /H               the usage text
 *
 *   pio         0-5. 0 = the slowest setting the controller has, 5 = the
 *               fastest it has, 1-4 = the setting that comes closest to ATA
 *               PIO mode 1-4 without being faster, worked out from the bus
 *               clock and what the chip can be set to.
 *   controller  optional: one of the probe names (qdi, adi2, via, cmd,
 *               add2, umc, holtek, lion3, sis, opti, promise, winbond, 2015pl,
 *               sis407). Without it the controller is detected, as IDETEST
 *               does. "drive" leaves the controller alone and only sets the
 *               drives' PIO mode: for jumper-configured cards.
 *   /DETECT:chip  the same as the controller's name, as in IDETEST; also
 *               without a level. /DETECT:? shows the usage text
 *   /P:n        a drive on the channel to set, numbered as in IDETEST: 0 or
 *               1 the primary (the default), 2 or 3 the secondary. It always
 *               sets the whole channel
 *   /P:2        set the secondary channel (170h) and its drives instead of
 *               the primary, on six chips only: qdi (the QD6580), umc,
 *               2015pl, sis, lion3 and winbond (on the 2015PL and Lion3+ it
 *               also turns the second port on; on the SiS it writes F5h as
 *               Tyan's T507P.SYS does)
 *   /V          show the detection sequence
 *   /BUS:n      VL-bus clock in MHz (default: measured, as IDETEST's System
 *               section does)
 *   /32         the check also reads the sectors 32-bit, 16 to a command
 *   /LOG:file   append the report to a file
 *
 * What it does, in this order: finds the bus clock, the controller and the
 * drives on the primary channel (1F0h); reads IDENTIFY and 128 sectors from
 * each drive as a reference; sends SET FEATURES 03h (set transfer mode) to
 * each drive; writes the controller's timing registers; reads the registers
 * back; then checks that IDENTIFY and the same 128 sectors still read the
 * same, twice. If they don't, the controller goes back to its slowest
 * setting and the check is repeated.
 *
 * This is a first version written from the vendors' DOS drivers and from
 * Linux's pata_legacy / qd65xx / umc8672 / cmd640 drivers. No setter has run
 * on hardware yet. Nothing is written to a disk.
 *
 * Exit codes (ERRORLEVEL): 0 set and the check passed; 1 no controller
 * found (the drives may still have been set); 2 the drive check failed at
 * the level asked for (the slowest setting was put back, or couldn't be);
 * 3 any other error (usage, Windows running, the log file).
 *
 * Build (Open Watcom, 16-bit DOS):  wcl -bt=dos -ms -0 -os -wx vlbpio.c
 */
#ifdef __WATCOMC__
#pragma disable_message(202)    /* probe.c's report functions aren't used here */
#endif
#include <io.h>
#ifndef VLBPIO_LIB
#define NO_XTIDE                        /* an XT-IDE card has no timing to set; HardTime times it */
#endif
#include "../common/probe.c"

/* ------------------------------------------------------------------ */
/* Bus clock and ATA PIO timing                                       */
/* ------------------------------------------------------------------ */
static unsigned long tps = 30030UL;           /* one bus clock, in ps */
static int g_pio = 0;                          /* the level asked for */
static unsigned char g_vpbyte = 0;  /* the chip-specific byte for VLBPIO= (see vp_for) */
/* HardTime's raw setting for the chips that take a level: when 0 or more,
 * lv_promise, lv_sis, lv_umc, lv_2015pl and lv_sis407 set this instead of
 * the level's choice (see each one). VLBPIO itself leaves it at -1. */
static int g_code = -1;
static unsigned g_lvcyc = 0;                        /* a level chip's cycle in clocks, 0 = not known */
/* The interactive mode's table: with g_dry set, a level chip's setter works
 * its choice out, fills these and returns without writing the chip. pv_act
 * and pv_cyc are 0 when not known; pv_est: the cycle is an estimate. */
static int g_dry = 0, pv_est;
static unsigned pv_act, pv_rec, pv_cyc;
static char pv_x[40];
/* What validate() reads besides its basic check, in READ SECTORS commands
 * of 16 sectors: g_multi 16-bit (interactive mode), g_chk32 32-bit (/32; ask_32() there). */
static int g_multi = 0, g_chk32 = 0;
/* /P:2: set the secondary channel (170h) instead of the primary (1F0h). The
 * setters of the six chips VLBPIO sets there look at it; VLBPIO refuses /P:2
 * for the others (chan_ok). */
static int g_sec = 0;
/* /PF and /PW: read prefetch and posted writes. -1 = leave them as they
 * are, 0 = off, 1 = on. Prefetch is on unless /PF:OFF is given (pf_given
 * 0): it is much faster on the CMD640. A setter that knows the bit sets
 * g_pf_done / g_pw_done to what it wrote and puts a line in g_fifo_note. */
static int opt_pf = 1, pf_given = 0, opt_pw = -1, g_pf_done = -1, g_pw_done = -1;
/* /IORDY (winbond only): -1 = the default (on at 1F0h, off at 170h), 0 =
 * off, 1 = on. set_winbond sets g_iordy_done to what it wrote. */
static int opt_iordy = -1, g_iordy_done = -1;
static char g_fifo_note[200];
static void fifo_note(const char *t)
{
    if (strlen(g_fifo_note) + strlen(t) + 4 < sizeof g_fifo_note) {
        if (g_fifo_note[0]) strcat(g_fifo_note, "; ");
        strcat(g_fifo_note, t);
    }
}

static const unsigned pio_t0[5]  = { 600, 383, 240, 180, 120 };   /* cycle, ns */
static const unsigned pio_t2[5]  = { 165, 125, 100,  80,  70 };   /* active (16-bit), ns */
static const unsigned pio_t2i[5] = {   0,   0,   0,  70,  25 };   /* recovery, ns */
static const unsigned pio_t1[5]  = {  70,  50,  30,  30,  25 };   /* address setup, ns */

/* ns -> whole bus clocks, rounded up: never faster than asked */
static unsigned clk(unsigned ns)
{
    return (unsigned)(((unsigned long)ns * 1000UL + tps - 1) / tps);
}
static unsigned long ns_of(unsigned clocks)
{
    return ((unsigned long)clocks * tps + 500UL) / 1000UL;
}

/* Address setup clocks on the chips that have a count for it (OPTi, CMD),
 * as their setters write it; 0 on the others. */
static unsigned setup_clk(const char *name, int pio)
{
    unsigned su;
    if (!strcmp(name, "opti")) {
        su = pio == 0 ? 4 : pio == 5 ? 1 : clk(pio_t1[pio]);
        return su < 1 ? 1 : su > 4 ? 4 : su;
    }
    if (!strcmp(name, "cmd")) {
        su = pio == 0 ? 5 : pio == 5 ? 2 : clk(pio_t1[pio]);
        return su < 2 ? 2 : su > 5 ? 5 : su;
    }
    return 0;
}

/* The shortest cycle on the cable, in bus clocks, that active a, recovery r
 * and address setup su give on a count chip, as HardTime measured it at 25
 * and 33 MHz (the VIA at 40 too): the time per 32-bit dword less the time
 * per 16-bit word, which leaves the second word's cycle. It is active +
 * recovery on the VIA, QDI and Holtek chips. *est is set when it depends on
 * more than the setting, and *why says where it isn't the plain sum. */
static unsigned cyc_of(const char *name, unsigned a, unsigned r, unsigned su, int *est, const char **why)
{
    *est = 0; *why = 0;
    if (!strcmp(name, "opti")) return su + a + r;          /* the setup counts in the cycle: all six levels fit */
    if (!strcmp(name, "winbond") && a < 3) {
        *why = "On this chip active 2 takes as long as active 3";
        return 3 + r;
    }
    if (!strcmp(name, "adi2") && a < 2) {
        *why = "On this chip active 1 takes as long as active 2";
        return 2 + r;
    }
    if (!strcmp(name, "qdi") && !qdi_6580 && !(qdi_cfg & 4)) {
        /* strapped for over 33 MHz: all 128 settings timed (at 33 MHz) */
        unsigned e = r - (a == 1 ? 2 : a == 2 ? 1 : 0);
        if (e < 5) e = 5;
        if (e > r)
            *why = "Strapped for over 33 MHz, the QD6500 takes a recovery under 5 clocks as 5";
        else if (e < r)
            *why = "Strapped for over 33 MHz, the QD6500 cuts the recovery short at active 1 and 2";
        return a + e;
    }
    if (!strcmp(name, "qdi") && !qdi_6580 && r < 4) {
        /* 1-4 clocks of recovery time the same, reads and writes */
        *why = "On the QD6500 a recovery under 4 clocks takes as long as 4";
        return a + 4;
    }
    if (!strcmp(name, "lion3")) {
        *why = "This chip adds a clock to every cycle";
        return a + r + 1;
    }
    if (!strcmp(name, "add2")) {
        if (pf_given && opt_pf == 1) {
            *why = "With read ahead on this chip adds 5 clocks to every cycle";
            return (a < 2 ? 2 : a) + (r < 2 ? 2 : r) + 5;
        }
        /* the recovery changes nothing: the next cycle waits for the CPU
         * only, 8 clocks on an Am5x86 at x4 */
        *est = 1;
        *why = "This chip ignores the recovery: a cycle takes active + about 8 clocks";
        return a + 8;
    }
    return a + r;                                   /* the CMD too: its setup falls inside the recovery */
}

/* ------------------------------------------------------------------ */
/* Chips that take an active and a recovery clock count                */
/* ------------------------------------------------------------------ */
static void set_via(unsigned a, unsigned r)
{
    unsigned char v = (unsigned char)(((a - 1) << 4) | (r - 1));
    OUT(0xF0B4, 0x03);
    /* 03h/04h = drive 0 read/write timing, 08h/09h = drive 1, as on the
     * ADI/2; VIA's driver writes the same byte to all four. */
    OUT(0xF0B8, 0x03); OUT(0xF0BC, v);
    OUT(0xF0B8, 0x04); OUT(0xF0BC, v);
    OUT(0xF0B8, 0x08); OUT(0xF0BC, v);
    OUT(0xF0B8, 0x09); OUT(0xF0BC, v);
    /* Register 01h bits 4 and 5: VIA's driver leaves 01h = 31h, the BIOS
     * 01h. On the ADI/2 bit 4 is read ahead always on and bit 5 IDE
     * command monitoring. Only with /PF given: /PF:ON sets both, as VIA's
     * driver, /PF:OFF clears both. */
    if (pf_given && opt_pf >= 0) {
        unsigned char t;
        OUT(0xF0B8, 0x01); t = IN(0xF0BC);
        t = (unsigned char)(opt_pf ? (t | 0x30) : (t & 0xCF));
        OUT(0xF0B8, 0x01); OUT(0xF0BC, t);
        g_pf_done = opt_pf;
        fifo_note(opt_pf ? "read ahead on: register 01h bits 4 and 5 set, as VIA's driver leaves it"
                         : "read ahead off: register 01h bits 4 and 5 clear, as the BIOS leaves it");
    }
    if (opt_pw >= 0) fifo_note("posted writes: no bit known on the VT83C461, left alone");
    OUT(0xF0B4, 0x04);
}

/* VIA VT82C496G: the Award 04/08/97-VT496G BIOS writes each drive's
 * timing byte to two registers (drive 0: 73h, 74h; drive 1: 78h, 79h),
 * in the VT83C461's format, through index A8h / data A9h. Register 71h
 * bit 4 is its "VLIDE Prefetch ReadBuffer" item: untried, so only with
 * /PF given. */
static void via_wr(unsigned char idx, unsigned char v)
{
    OUT(0xA8, idx); (void)IN(0xE1); (void)IN(0xE1);
    OUT(0xA9, v);
}
static void set_via496(unsigned a, unsigned r)
{
    unsigned char v = (unsigned char)(((a - 1) << 4) | (r - 1));
    via_wr(0x73, v); via_wr(0x74, v);
    via_wr(0x78, v); via_wr(0x79, v);
    if (pf_given && opt_pf >= 0) {
        unsigned char t = via_rd(0x71);
        via_wr(0x71, (unsigned char)(opt_pf ? (t | 0x10) : (t & 0xEF)));
        g_pf_done = opt_pf;
        fifo_note(opt_pf ? "read prefetch on: register 71h bit 4, the BIOS's VLIDE Prefetch ReadBuffer"
                         : "read prefetch off: register 71h bit 4 clear");
    }
    if (opt_pw >= 0) fifo_note("posted writes: no bit known on the VT82C496G, left alone");
}

static void set_qdi(unsigned a, unsigned r)
{
    unsigned char v;
    if (qdi_6580) {                                 /* Linux qd65xx, qd6580_compute_timing */
        v = (unsigned char)(((15 - r) << 4) | (17 - a));
        OUT(g_sec ? qdi_base + 2 : qdi_base, v);       /* base: primary channel, base+2: secondary */
        /* Control register base+3: bit 7 turns on read ahead and the
         * post-write buffer together. Linux's qd65xx and the XTIDE Universal
         * BIOS both write 5Fh, or DFh when bit 1 (the hard-drives-only
         * jumper) reads set. VLBPIO sets bit 7 by default, as prefetch on
         * the other chips, whatever the jumper; an OFF in either option
         * clears it. Only the primary channel's drives are checked for
         * ATAPI, so with a CD-ROM on the secondary use /PF:OFF. */
        if (opt_pf >= 0 || opt_pw >= 0) {
            int on = opt_pf != 0 && opt_pw != 0;
            OUT(qdi_base + 3, on ? 0xDF : 0x5F);
            g_pf_done = g_pw_done = on;
            fifo_note(on ? "read ahead and posted writes on: control register DFh (bit 7 covers both)"
                         : "read ahead and posted writes off: control register 5Fh (bit 7 covers both)");
        }
    } else {                                        /* qd6500_compute_timing; one register for both drives */
        if (qdi_cfg & 4) v = (unsigned char)(((15 - r) << 4) | 0x08 | (9 - a));
        else             v = (unsigned char)(((18 - r) << 4) | 0x08 | (8 - a));
        OUT(qdi_base, v);
    }
}

static void wb_wr(unsigned char reg, unsigned char v)
{
    OUT(wb_base + 4, reg); io_delay(); OUT(wb_base + 8, v); io_delay();
}
static void set_winbond(unsigned a, unsigned r)
{
    /* The vendor driver's init, with VLBPIO's timing byte in place of
     * the driver's: 81h = (81h & 73h) | 0Ch, 83h |= F2h, 85h = FDh,
     * 86h = 80h, each drive's two timing registers (the second one 0Dh, as
     * the driver writes it), then 81h |= 8Ch. Writing 88h/8Ah alone changes
     * nothing on Douglar's W83759AF (WBA-CF4.TXT). With /P:2 (VLBPIO's, only
     * with 81h bit 1 set: chan_ok) the secondary's 8Ch-8Fh get the timing
     * instead of the primary's 88h-8Bh, as the data sheet lays them out
     * (SD0, SD1) and the vendor's install utility addresses them (88h + 4
     * for the 170h channel, + 2 for the slave). */
    /* W83759A data sheet (1995): high nibble n = read active n + 1 clocks
     * (0 = 17), low nibble n = read recovery n - 1 (0 = 15); writes get one
     * clock less active and one more recovery, the same cycle */
    /* 81h bit 6 says the VL-bus is faster than 33 MHz (Linux takes it as
     * 50 MHz; the vendor's driver sets it from the bus clock it measures).
     * Douglar's board strap sets it on a 33 MHz bus, so it is cleared when
     * the bus measures 34 MHz or slower. */
    unsigned char keep81 = (unsigned char)(tps >= 29400UL ? 0x33 : 0x73);
    unsigned char v = (unsigned char)((((a - 1) & 15) << 4) | ((r + 1) & 15)), t;
    OUT(wb_base + 4, 0x81); io_delay(); t = IN(wb_base + 8);
    wb_wr(0x81, (unsigned char)((t & keep81) | 0x0C));
    OUT(wb_base + 4, 0x83); io_delay(); t = IN(wb_base + 8);
    wb_wr(0x83, (unsigned char)(t | 0xF2));
    wb_wr(0x85, 0xFD);
    wb_wr(0x86, 0x80);
    {   /* the second register: the vendor's driver writes 0Dh = register timing, IORDY
         * on, DMA off, prefetch and posted writes off (bit 3, data sheet
         * PDxPRE#). One bit covers both, so /PF and /PW set it together;
         * /PF wins if they disagree. */
        unsigned char t2 = 0x0D;
        unsigned char b = (unsigned char)(g_sec ? 0x8C : 0x88);   /* the channel's first timing register */
        int pf = pf_given ? opt_pf : -1;     /* not by default: it turns on posted writes too,
                                              * and prefetch gave trouble in Douglar's tests */
        int on = pf >= 0 ? pf : opt_pw;
        if (pf >= 0 && opt_pw >= 0 && pf != opt_pw)
            fifo_note("/PF and /PW disagree, and one bit covers both: /PF used");
        if (on == 1) { t2 = 0x05; fifo_note(g_sec ? "prefetch and posted writes on: bit 3 of 8Dh/8Fh cleared" : "prefetch and posted writes on: bit 3 of 89h/8Bh cleared"); }
        else if (on == 0) fifo_note(g_sec ? "prefetch and posted writes off: bit 3 of 8Dh/8Fh set, as the vendor's driver leaves it" : "prefetch and posted writes off: bit 3 of 89h/8Bh set, as the vendor's driver leaves it");
        if (on >= 0) { g_pf_done = on; g_pw_done = on; }
        {   /* IORDY off on the secondary unless /IORDY:ON: on, reads from a
             * CF there hung the PC on Douglar's WBAF card (the VLB Edition
             * BIOS writes 0Fh there too). /IORDY:OFF turns it off on the
             * primary. */
            int io = opt_iordy >= 0 ? opt_iordy : !g_sec;
            if (!io) t2 |= 0x02;
            g_iordy_done = io;
        }
        wb_wr(b, v); wb_wr((unsigned char)(b + 1), t2);                 /* drive 0 */
        wb_wr((unsigned char)(b + 2), v); wb_wr((unsigned char)(b + 3), t2);   /* drive 1 */
    }
    OUT(wb_base + 4, 0x81); io_delay(); t = IN(wb_base + 8);
    wb_wr(0x81, (unsigned char)((t | 0x8C) & (keep81 | 0x8C)));  /* software timing, not the jumpers */
}

static void set_holtek(unsigned a, unsigned r)
{
    unsigned char v = (unsigned char)(((r & 15) << 4) | a);    /* recovery 16 is written as 0 */
    /* HT-6560B data book: config bit 0 PSPORT (0 = primary), bit 2 FIFOEN,
     * bit 5 PFTCH. The vendor's 6560B driver writes 3Ch, both on. But with
     * PFTCH set every read is slower (HardTime at 25 and 33 MHz: a dword at
     * 3 + 2 in 19 clocks against 10), so VLBPIO writes 1Ch, and 3Ch only
     * with /PF:ON; /PW:OFF clears bit 2.
     * HT-6560A data book: bit 0 set = primary, bit 1 set = no prefetch,
     * bit 2 normally set, bit 3 set = 3 clocks of address setup. The vendor's
     * 6560A driver writes 07h (prefetch off); VLBPIO writes 05h, or 07h
     * with /PF:OFF. */
    unsigned char cfg = 0x1C;
    int wcfg = ht_b;
    if (ht_b) {
        g_pf_done = pf_given && opt_pf == 1;
        if (g_pf_done) cfg |= 0x20;
        if (opt_pw == 0) cfg &= (unsigned char)~0x04;
        fifo_note(g_pf_done ? "prefetch on: config bit 5 (PFTCH) set. Reads are slower with it on this chip"
                : pf_given ? "prefetch off: config bit 5 (PFTCH) clear"
                           : "prefetch off: config bit 5 (PFTCH) clear, since reads are slower with it on this chip");
        if (opt_pw >= 0) {
            g_pw_done = opt_pw;
            fifo_note(opt_pw ? "FIFO on: config bit 2 (FIFOEN) set, as the vendor's driver has it" : "FIFO off: config bit 2 (FIFOEN) clear");
        }
    } else {
        /* the 6560A takes the timing only after a config byte: always one */
        wcfg = 1;
        cfg = (unsigned char)(opt_pf > 0 ? 0x05 : 0x07);
        if (opt_pf >= 0) {
            g_pf_done = opt_pf;
            fifo_note(opt_pf ? "prefetch on: config 05h (bit 1 clear)" : "prefetch off: config 07h, as the vendor's driver writes it");
        } else
            fifo_note("config 07h (prefetch off), as the vendor's driver writes it: the 6560A needs a config byte with each timing");
        if (opt_pw >= 0) fifo_note("posted writes: no bit on the HT-6560A, left alone");
    }
    CLI();
    (void)IN(0x3E6); (void)IN(0x3E6); (void)IN(0x3E6); (void)IN(0x3E6);
    if (wcfg) OUT(0x3E6, cfg);
    OUT(0x1F6, v);
    (void)IN(0x1F7);
    STI();
    OUT(0x1F6, 0xA0);
    ht_tim = v; ht_kept = 1; ht_bios = 0; ht_cfg = cfg; g_vpbyte = v;
}

static void set_opti(unsigned a, unsigned r)
{
    unsigned char t = (unsigned char)(((a - 1) << 4) | (r - 2)), c3, c6;
    unsigned su = setup_clk("opti", g_pio);
    if (opt_pf >= 0) {
        g_pf_done = opt_pf;
        fifo_note(opt_pf ? "prefetch on: 1F6h bit 6 (ENPREF)" : "prefetch off: 1F6h bit 6 (ENPREF) cleared");
    }
    if (opt_pw >= 0) {
        g_pw_done = opt_pw;
        fifo_note(opt_pw ? "posted writes on: 1F3h bit 6 (0 wait state writes)" : "posted writes off: 1F3h bit 6 cleared (1 wait state writes)");
    }
    /* OPTi 82C611A Data Book 1.0 (912-3000-007, 1995), 4.11: timing register
     * A (1F6h bit 0 = 0) and B (bit 0 = 1), read timing at 1F0h and write
     * timing at 1F1h, high nibble = command pulse - 1 (1-16 clocks), low
     * nibble = recovery - 2 (2-17); 1F6h bits 5-4 = address setup - 1, kept
     * DRDY delay (3-1) and read prefetch (6), IDE float (7) off; then 1F3h
     * REGTIM0 + REGTIM2 (drive 0 on A, drive 1 on B, the data book's
     * recommended setting; REGTIM1 off). 1F3h bit 4 (1 wait state for
     * reads, else 2) is cleared at level 0 and set at the others; bit 6 (0
     * wait states for writes: posted writes) and 1F6h bit 6 (read prefetch)
     * follow /PW and /PF (prefetch on by default). Both drives get the\n     * same timing. */
    CLI();
    (void)INW(0x1F1); (void)INW(0x1F1);
    OUT(0x1F2, 0x03);                          /* config mode */
    c6 = (unsigned char)((IN(0x1F6) & 0x4E) | ((su - 1) << 4));
    if (opt_pf == 1) c6 |= 0x40;                    /* ENPREF: read prefetch */
    else if (opt_pf == 0) c6 = (unsigned char)(c6 & 0xBF);
    OUT(0x1F6, c6);                            /* register A */
    OUT(0x1F0, t); OUT(0x1F1, t);
    OUT(0x1F6, (unsigned char)(c6 | 1));       /* register B */
    OUT(0x1F0, t); OUT(0x1F1, t);
    OUT(0x1F6, c6);
    c3 = (unsigned char)((IN(0x1F3) & 0x13) | 0x84);   /* keep ENDO, ENSMI; REGTIM0 + REGTIM2 */
    /* bit 4: 1 wait state for VL-bus reads (else 2), set at levels 1-5;
     * bit 6: 0 wait states for writes, into the posted-write FIFO (else 1),
     * only with /PW. */
    if (g_pio) c3 |= 0x10; else c3 = (unsigned char)(c3 & 0xEF);
    if (opt_pw == 1) c3 |= 0x40;
    else if (opt_pw == 0) c3 = (unsigned char)(c3 & 0xBF);
    OUT(0x1F3, c3);
    OUT(0x1F2, 0x83);                          /* leave config mode */
    STI();
    OUT(0x1F6, 0xA0);
}

static void set_add2(unsigned a, unsigned r)
{
    /* as the vendor's driver writes it: index to base, value to base+1, then 06h to base */
    unsigned char v = (unsigned char)(((r - 1) << 4) | (a - 1)), i, p;
    for (i = 0x80; i <= 0x83; i++) { OUT(add2_base, i); OUT(add2_base + 1, v); }
    g_vpbyte = v;
    /* 87h is the driver's P/ byte: bit 4 = 32-bit transfers, bit 0 = read
     * ahead. Bit 4 must never be set: with it set (ADD2-CF4, build
     * 261129.1715) VLBPIO's 16-bit check reads came back wrong, and a test
     * build of IDETEST that set it around its 32-bit commands left a CF card
     * locked with an ATA password (a secure erase got it back). No option
     * may set it. Bit 0 only with /PF:ON:
     * the driver reads and drops one word of each sector after the first
     * when it is set. Bits 1-3 (posted writes, wait states) and 5-7
     * (unknown) are clear, as the driver's start-up check (P = 00h) has
     * them. The register can't be read back. */
    p = (unsigned char)(pf_given && opt_pf == 1 ? 0x01 : 0x00);
    OUT(add2_base, 0x87); OUT(add2_base + 1, p);
    g_pf_done = p != 0;
    fifo_note(p ? "read ahead on: register 87h bit 0, the driver's P/ bit 0 (32-bit bit 4 clear)"
                : "register 87h = 00h: read ahead and 32-bit transfers off");
    OUT(add2_base, 0x06);
}

static void set_adi2(unsigned a, unsigned r)
{
    static const unsigned char reg[4] = { 3, 4, 8, 9 };        /* drive 0 read/write, drive 1 read/write */
    unsigned char v = (unsigned char)(((a & 15) << 4) | (r & 15)), save = IN(adi_base);
    int i;
    for (i = 0; i < 4; i++) {
        OUT(adi_base, adi_id); io_delay();
        OUT(adi_base + 4, reg[i]); io_delay();
        OUT(adi_base + 8, v); io_delay();
    }
    if (opt_pf >= 0) {   /* registers 6 and 11 bit 7: read ahead for disk 0 and 1 */
        static const unsigned char ra[2] = { 6, 11 };
        unsigned char t;
        for (i = 0; i < 2; i++) {
            OUT(adi_base, adi_id); io_delay();
            OUT(adi_base + 4, ra[i]); io_delay(); t = IN(adi_base + 8);
            t = (unsigned char)(opt_pf ? (t | 0x80) : (t & 0x7F));
            OUT(adi_base, adi_id); io_delay();
            OUT(adi_base + 4, ra[i]); io_delay(); OUT(adi_base + 8, t); io_delay();
        }
        g_pf_done = opt_pf;
        fifo_note(opt_pf ? "read ahead on: registers 6 and 11 bit 7 set" : "read ahead off: registers 6 and 11 bit 7 clear");
    }
    if (opt_pw >= 0) fifo_note("posted writes: no bit on the ADI/2, left alone");
    OUT(adi_base, save); io_delay();
}

/* Registers 0 and 1 time the primary's drives; with /P:2 registers 2 and 3,
 * taken as the second port's (LION3.SYS loads them by bus class, as it does
 * 0 and 1; not yet confirmed on a card). */
static void set_lion3(unsigned a, unsigned r)
{
    unsigned char v = (unsigned char)(((16 - a) << 4) | (16 - r));
    lion_enter();
    lion_wr((unsigned char)(g_sec ? 2 : 0), v);
    lion_wr((unsigned char)(g_sec ? 3 : 1), v);
    lion_exit();
}

/* /P:2 on the SiS VL-IDE: before the drives at 170h are looked for, Tyan's
 * T507P.SYS sequence (the SiS kit's driver for second-channel drives,
 * which writes it once at load): the wait-state byte as last written (else
 * 77h, as T507P.SYS writes), then F5h. Bit 6 of that byte may be what turns
 * the second channel on; not confirmed. */
static void sis_sec_on(void)
{
    unsigned char s2 = IN(0x1F2), b = sis_kept ? sis_tim : 0x77, v;
    int i;
    CLI();
    (void)IN(0x1F3);
    for (i = 0; i < 4; i++) (void)IN(0x1F2);
    OUT(0x1F2, 0xF3);
    v = IN(0x1F2);
    if (v == 0xD3) {
        (void)IN(0x1F2);
        OUT(0x1F2, b);
        (void)IN(0x1F2); (void)IN(0x1F2);
        OUT(0x1F2, 0xF5);
        (void)IN(0x1F2); (void)IN(0x1F2); (void)IN(0x1F2);
    }
    STI();
    OUT(0x1F2, s2);
    if (v == 0xD3)
        out_kv("Channel", "wrote %02Xh and F5h, as Tyan's T507P.SYS does: bit 6 of F5h may turn the "
            "second channel on (not confirmed)", b);
    else
        out_kv("Channel", "the SiS handshake failed (1F2h read %02Xh after F3h): F5h not written", v);
}

/* /P:2 on the Lion3+: its second port (170h) answers only with register 6
 * bit 7 set, which the vendor's IDEPORT2.SYS sets and LION3.SYS leaves
 * clear. Turned on before the drives are looked for, unless something else
 * already answers at 170h (its status port not floating). Returns 0 and
 * says why when it's left off. */
static int lion_sec_on(char *why)
{
    unsigned char r6, st;
    lion_enter(); r6 = lion_rd(6); lion_exit();
    if (r6 & 0x80) return 1;
    st = IN(0x177);
    if (st != 0xFF) {
        sprintf(why, "the Lion3+'s second port is off (register 6 = %02Xh, bit 7 clear) and something "
            "else answers at 170h (status %02Xh): left off", r6, st);
        return 0;
    }
    lion_enter(); lion_wr(6, (unsigned char)(r6 | 0x80)); lion_exit();
    out_kv("Channel", "the Lion3+'s second port turned on (register 6: %02Xh -> %02Xh, bit 7)", r6, r6 | 0x80);
    return 1;
}

/* /P:2 on the 2015PL: its secondary connector answers only with register 04h
 * bit 5 set, which the vendor's 2015PL.SYS clears at start-up and sets
 * with /2:ON. Turned on before the drives are looked for, unless something
 * else already answers at 170h; the other bits (bit 0: /T:33) are kept.
 * Returns 0 and says why when it's left off. */
static int pl_sec_on(char *why)
{
    unsigned char t, st;
    if (!pl_ip) return 1;                       /* chan_ok says why */
    (void)IN(0x3F6); OUT(pl_ip, 4); (void)IN(0x3F6); t = IN(pl_dp);
    if (t & 0x20) return 1;
    st = IN(0x177);
    if (st != 0xFF) {
        sprintf(why, "the 2015PL's secondary channel is off (register 04h = %02Xh, bit 5 clear) and "
            "something else answers at 170h (status %02Xh): left off", t, st);
        return 0;
    }
    (void)IN(0x3F6); OUT(pl_ip, 4); (void)IN(0x3F6); OUT(pl_dp, (unsigned char)(t | 0x20));
    out_kv("Channel", "the 2015PL's secondary channel turned on (register 04h: %02Xh -> %02Xh, bit 5, "
        "as the vendor driver's /2:ON)", t, t | 0x20);
    return 1;
}

/* Opus VIC-X: the vendor's drivers (VICMAIN.BIN 3.00, VIC3_BLK.SYS 3.01)
 * write the data-port timing to 04h (drive 0) and 05h (drive 1), high
 * nibble = active clocks and low nibble = recovery clocks as far as their
 * tables show; 3.01 takes no nibble below 2. 08h/09h (the 8-bit registers)
 * are left alone. */
static void set_vic(unsigned a, unsigned r)
{
    unsigned char v = (unsigned char)((a << 4) | r);
    vic_wr(vic_port, 0x04, v);
    vic_wr(vic_port, 0x05, v);
}

static void set_cmd(unsigned a, unsigned r)
{
    /* ARTTIM0/1 (53h, 55h) bits 6-7: address setup, 40h = 2 clocks, 80h = 3,
     * 00h = 4, C0h = 5 (Linux cmd640). The chip powers up with 4, and CMD's
     * driver left it there on Douglar's card: at 2 + 2 clocks the data port
     * still took 500 ns per word (CMD-CF4.TXT, 2026-11-15). */
    static const unsigned char sc[6] = { 0x40, 0x40, 0x40, 0x80, 0x00, 0xC0 };
    /* PCI0640B data sheet: active nibble n = n clocks (0 = 16), recovery
     * nibble n = n + 1 (0 = 17). 51h bits 6 and 7 = read ahead off for
     * drive 0 and 1 (/PF); the data port is 32-bit only with read ahead on. */
    unsigned char v = (unsigned char)(((a & 15) << 4) | ((r - 1) & 15)), t;
    unsigned su = setup_clk("cmd", g_pio);
    if (opt_pf >= 0) {
        OUT(cmd_base | 8, 0x51); t = IN(cmd_base | 0xC);
        t = (unsigned char)(opt_pf ? (t & 0x3F) : (t | 0xC0));
        OUT(cmd_base | 8, 0x51); OUT(cmd_base | 0xC, t);
        g_pf_done = opt_pf;
        fifo_note(opt_pf ? "read ahead on: 51h bits 6, 7 cleared (also lets the data port do 32-bit)"
                         : "read ahead off: 51h bits 6, 7 set, as CMD's driver leaves them");
    }
    if (opt_pw >= 0) fifo_note("posted writes: no bit on the CMD640, left alone");
    OUT(cmd_base | 8, 0x53); t = IN(cmd_base | 0xC);
    OUT(cmd_base | 8, 0x53); OUT(cmd_base | 0xC, (unsigned char)((t & 0x3F) | sc[su]));     /* ARTTIM0 */
    OUT(cmd_base | 8, 0x55); t = IN(cmd_base | 0xC);
    OUT(cmd_base | 8, 0x55); OUT(cmd_base | 0xC, (unsigned char)((t & 0x3F) | sc[su]));     /* ARTTIM1 */
    OUT(cmd_base | 8, 0x54); OUT(cmd_base | 0xC, v);            /* DRWTIM0 */
    OUT(cmd_base | 8, 0x56); OUT(cmd_base | 0xC, v);            /* DRWTIM1 */
}

/* ------------------------------------------------------------------ */
/* Chips that take a level. Each sets the chip and says what it chose. */
/* Returns 0 if the chip couldn't be set.                              */
/* ------------------------------------------------------------------ */
static unsigned char pr_fast_bits(void);     /* PDC20630 1F4h bits 6/7 for the drives with PIO 3 */
static unsigned char pr_iordy_bits(void);    /* 1F4h bits 4/5 for the drives with IORDY and PIO 3 */
static int lv_promise(int pio, char *what)
{
    /* speed 0-7 in config-mode 1F3h (bits 0-2 master, 3-5 slave). Levels 1
     * and 2 (PIO 1 and 2) take the fastest speed whose clocks, in MR BIOS
     * 3.21's table (SiS 471 build, 6D41h/6D39h: the BIOS picks its level
     * from it), cover the PIO cycle at the bus clock. At 33 MHz that is
     * speed 4 (13 clocks, 390 ns) and 7 (8 clocks, 240 ns), Linux's choice
     * for PIO 1 and 2. Bit 6 is the bus clock: set for 33 MHz or slower. The
     * chip powers up with it clear, and then counts as for a 50 MHz bus: at
     * 33 MHz level 7 gave 380 ns per word with it clear and 291 ns with it
     * set, as the vendor's driver leaves it (P230CSSD*.TXT, 2026-11-15).
     * Levels 3-5: speed 7 plus config-mode 1F4h bit 6 (master) and bit 7
     * (slave), PROMISE.SYS's PIO level 8, its fastest. The driver writes
     * them on either chip (it has no chip check); Soucek documents them for
     * the PDC20630 only. The
     * driver writes them after 1F3h and 1F2h, still in config mode (34D5h),
     * and then sets the drive to PIO 3, or PIO 4 on a faster bus (37CBh).
     * It does so only for a drive with PIO 3 (IDENTIFY word 67 <= 180 ns),
     * so here only a drive that lists PIO 3 or 4 gets its bit. The
     * 1F8h/1F9h registers are the 20630's multiword DMA timing: the driver
     * loads them only for a drive it runs in DMA (3B82h), so PIO doesn't
     * use them.
     * Config-mode 1F2h bit 6 puts both drives at the chip's maximum speed
     * (Soucek). PROMISE.SYS never sets it (its only 1F2h writes are the
     * unlock's |= 80h, |= 01h in config mode and & 7Fh afterwards). The
     * XTIDE Universal BIOS sets it with speed 7: on an Octek VL-COMBO with
     * a PDC20230C only this bit made the chip faster. So it is set at
     * level 3 and up on the PDC20230C, at level 5 only on the PDC20630,
     * and cleared otherwise. Not at level 2: its cycle is 6 clocks, 180 ns
     * at 33 MHz, and PIO 2 needs 240, which speed 7 alone gives. It is 6
     * clocks with the bus clock bit clear too: 150 ns at 40 MHz and 120 at
     * 50, too short for PIO 3 (180), so on a bus over 34 MHz it is set from
     * level 4 up and level 3 is speed 7 alone. The PDC20630's IORDY mode is
     * the same 6 clocks, and has the same rule.
     * With /IORDY:ON, levels 3-5 on the PDC20630 use its IORDY mode (1F4h
     * bits 4, 5) for a drive that has IORDY and PIO 3, in place of fast mode:
     * HardTime found it the chip's fastest, whatever the 1F3h speed, fast and
     * maximum bits say (a dword in 12 clocks against 14 with fast). But with
     * it on, writes to C: hung on Douglar's board (HardTime writes only the
     * drive's buffer), so it is off unless asked for. It overrides the speed,
     * so every other setting clears it. On the PDC20230C it does nothing. */
    static const unsigned char pc[2][8] = {
        { 31, 28, 26, 25, 20, 19, 15, 12 },     /* bit 6 clear */
        { 21, 20, 17, 16, 13, 12, 9, 8 } };     /* bit 6 set */
    unsigned char s2 = IN(0x1F2), s3 = IN(0x1F3), s4 = IN(0x1F4), rt, s = 7, fb = 0, io = 0;
    int slow_bus = tps >= 29400UL;                  /* 34 MHz or slower */
    int six = pio >= (slow_bus ? 3 : 4);            /* a cycle of 6 clocks is long enough */
    int mx = pio == 5 || (!pr_630 && six), fast = pio >= 3, f;
    unsigned cyc;
    if (pio == 0) s = 0;
    else if (pio <= 2) {
        unsigned need = clk(pio_t0[pio]);
        while (s > 0 && pc[slow_bus][s] < need) s--;
    }
    if (g_code >= 0) {                              /* HardTime: speed, +8 maximum, +16 fast, +32 1F3h bit 7 clear, +64 IORDY */
        s = (unsigned char)(g_code & 7);
        mx = (g_code & 8) != 0;
        fast = (g_code & 16) != 0;
        if (g_code & 64) io = pr_iordy_bits();
    } else if (six && pr_630 && opt_iordy == 1) io = pr_iordy_bits();
    /* HardTime at 25 and 33 MHz, with bit 6 set and (at 33) clear: a dword
     * takes two cycles of the table's clocks. By that, fast mode on the
     * PDC20630 is 7 with bit 6 set and 9 with it clear (max changes nothing
     * there). With max on the PDC20230C (fast mode changes nothing there)
     * a dword takes 12 clocks either way, reads and writes alike: two
     * cycles of 6. IORDY mode on the PDC20630 gives the same times. */
    f = fast && pr_fast_bits() != 0;
    cyc = pc[slow_bus][s];
    if (io || (!pr_630 && mx && s == 7)) cyc = 6;
    else if (pr_630 && f && s == 7) cyc = slow_bus ? 7 : 9;
    /* level 5 without IORDY mode isn't the PDC20630's fastest: no "Reaches" */
    g_lvcyc = pr_630 && pio == 5 && !io ? 0 : cyc;
    if (g_dry) {
        /* where max and fast are both set the table says "max" alone, to
         * keep the line short */
        pv_cyc = cyc;
        sprintf(pv_x, "speed %u%s", s, io ? ", IORDY" : mx ? ", max" : f && pr_630 ? ", fast" : "");
        return 1;
    }
    if (!promise_unlock()) {
        OUT(0x1F2, pr_trace[4] & 0x7F);
        OUT(0x1F4, s4); OUT(0x1F3, s3); OUT(0x1F2, s2);
        return 0;
    }
    rt = IN(0x1F3);
    /* Bit 7 is set at power-on and stays as it is. PROMISE.SYS clears it when
     * both speeds are 7 (34E0h). HardTime times both states. */
    if (g_code >= 0) rt = (g_code & 32) ? 0 : 0x80;
    OUT(0x1F3, (unsigned char)((rt & 0x80) | (slow_bus ? 0x40 : 0) | (s << 3) | s));
    io_delay();
    pr_c3 = IN(0x1F3);                              /* read back, for the readout */
    g_vpbyte = pr_c3;
    /* bit 0 as Linux does before leaving; bit 6 maximum speed, level 5 */
    OUT(0x1F2, (unsigned char)((IN(0x1F2) & 0xBF) | 0x01 | (mx ? 0x40 : 0)));
    io_delay();
    pr_c2 = IN(0x1F2);
    if (fast) fb = pr_fast_bits();                  /* fast mode: see above */
    if (g_code < 0) fb &= (unsigned char)~(io << 2);    /* a drive in IORDY mode doesn't need fast */
    rt = (unsigned char)(IN(0x1F4) & 0x0F);
    OUT(0x1F4, (unsigned char)(rt | io | fb));      /* IORDY mode: bit 4 master, 5 slave (PROMISE.SYS's /Dn:A) */
    io_delay();
    pr_c4 = IN(0x1F4);
    (void)IN(0x1F5);                                /* leave config mode */
    OUT(0x1F4, s4); OUT(0x1F3, s3); OUT(0x1F2, s2);
    sprintf(what, "speed level %u of 0-7 for both drives, bus clock bit %s%s", s,
            slow_bus ? "set (33 MHz or slower)" : "clear (faster than 33 MHz)",
            !fast || (io && !fb) ? ""
            : fb == 0xC0 ? ", and fast mode (1F4h bits 6, 7: PROMISE.SYS's level 8) for both drives"
            : fb == 0x40 ? ", and fast mode (1F4h bit 6: PROMISE.SYS's level 8) for the master"
            : fb == 0x80 ? ", and fast mode (1F4h bit 7: PROMISE.SYS's level 8) for the slave"
            : "; not fast mode: no drive lists PIO 3");
    if (io)
        sprintf(what + strlen(what), ", and IORDY mode (1F4h bit%s) for %s",
            io == 0x30 ? "s 4, 5" : io == 0x10 ? " 4" : " 5",
            io == 0x30 ? "both drives" : io == 0x10 ? "the master" : "the slave");
    if (mx)
        strcat(what, ", and 1F2h bit 6 (both drives at maximum speed; the vendor's driver never sets it)");
    return 1;
}

static int any_pio3(void);                   /* a drive on the channel being set lists PIO 3 or 4 */
static int lv_sis(int pio, char *what)
{
    /* The vendor driver's sequence, step for step: the unlock, F3h as a
     * handshake (it must read back D3h), one more read, then four writes
     * with reads in between:
     *   1. the wait states: low nibble primary, high nibble secondary,
     *      0 fastest to 7 slowest (the driver's two digits)
     *   2. B5h
     *   3. what 1F2h reads, OR 02h when the drive has PIO 3 (the
     *      driver sets 02h from IDENTIFY), 10h for the post-write buffer
     *      and 20h for the prefetch buffer. SIS611.SYS 2.11 has prompts
     *      for both, but its post-write routine (1359h) answers "n" itself
     *      and the prefetch one (1339h) is never called, so it sets
     *      neither. VLBPIO sets them with /PW:ON and /PF:ON, clears them
     *      with :OFF, and leaves what the chip reads without either:
     *      prefetch isn't on by default here, it gave trouble in Douglar's
     *      tests
     *   4. what 1F2h reads
     * A wait state measured 2 clocks a cycle at 33 MHz (below), but the
     * levels are still an even spread, not worked out from it. The secondary channel is set to 7, the slowest.
     * With /P:2 it follows Tyan's T507P.SYS 1.1, the SiS kit's driver for
     * drives on the second channel: the wait states, then F5h instead of
     * B5h, three reads and no third byte. Bit 6 may be what turns the
     * second channel on (not confirmed). The SiS README loads T507P.SYS
     * before the SiS driver, which then writes B5h, so a later primary run
     * (or IDETEST's probe) writing B5h is the vendor's own order. */
    static const unsigned char ws[6] = { 7, 4, 3, 2, 1, 0 };
    unsigned char s2 = IN(0x1F2), n = g_code >= 0 ? (unsigned char)(g_code & 7) : ws[pio], b, v, p3, fc = 0, rd[8];
    /* the other channel's nibble: the byte last written (VLBPIO= or the VLB
     * Edition), else 7, the slowest */
    unsigned char o = sis_kept ? (unsigned char)(g_sec ? (sis_tim & 7) : ((sis_tim >> 4) & 7)) : 7;
    int i, pf = pf_given ? opt_pf : -1;
    b = (unsigned char)(g_sec ? ((n << 4) | o) : ((o << 4) | n));
    p3 = any_pio3() ? 0x02 : 0x00;
    if (pf == 1) p3 |= 0x20; else if (pf == 0) fc |= 0x20;             /* prefetch buffer */
    if (opt_pw == 1) p3 |= 0x10; else if (opt_pw == 0) fc |= 0x10;     /* post-write buffer */
    if (g_dry) {
        /* HardTime at 33 MHz, 32-bit reads: the second word of a dword takes
         * 8 clocks at wait state 0 and 2 more for each wait state, 2 less
         * with the prefetch buffer on. Writes are longer. Whether these are
         * bus clocks isn't known: no other bus speed has been run. */
        pv_cyc = 8 + 2 * n - (pf == 1 ? 2 : 0); pv_est = 1;
        sprintf(pv_x, "wait %u%s", n, (p3 & 2) && !g_sec ? ", PIO 3" : "");
        return 1;
    }
    CLI();
    (void)IN(0x1F3);
    for (i = 0; i < 4; i++) (void)IN(0x1F2);
    OUT(0x1F2, 0xF3);
    v = IN(0x1F2);
    if (v != 0xD3) {
        STI();
        OUT(0x1F2, s2);
        sprintf(what, "the handshake failed (1F2h read %02Xh after F3h, not D3h): nothing written", v);
        return 0;
    }
    rd[0] = IN(0x1F2);
    OUT(0x1F2, b);
    rd[1] = IN(0x1F2); rd[2] = IN(0x1F2);
    if (g_sec) {                                    /* T507P.SYS: F5h, three reads */
        OUT(0x1F2, 0xF5);
        rd[3] = IN(0x1F2); rd[4] = IN(0x1F2); rd[5] = IN(0x1F2);
        STI();
        OUT(0x1F2, s2);
        V(("SiS 1F2h reads: %02Xh | %02Xh | %02Xh %02Xh | F5h | %02Xh %02Xh %02Xh\n",
           rd[0], b, rd[1], rd[2], rd[3], rd[4], rd[5]));
        sprintf(what, "wait state %u of 0-7 for the secondary channel (setting byte %02Xh; the primary "
                "channel at %u, %s), then F5h, as Tyan's T507P.SYS (the SiS kit's second-channel "
                "driver) writes it: bit 6 may turn the second channel on. No third byte, as there: "
                "the PIO 3 bit and the buffers are left as they were%s. A wait state is "
                "about 2 clocks (measured at 33 MHz); the levels are an even spread, not worked out from it",
                n, b, o, sis_kept ? "as last written" : "the slowest: no setting known",
                (pf >= 0 || opt_pw >= 0) ? " (/PF and /PW are ignored with /P:2)" : "");
        sis_tim = b; sis_kept = 1; sis_bios = 0; g_vpbyte = b;
        return 1;
    }
    OUT(0x1F2, 0xB5);
    rd[3] = IN(0x1F2); rd[4] = v = IN(0x1F2);
    OUT(0x1F2, (unsigned char)((v & ~fc) | p3));
    rd[5] = IN(0x1F2); rd[6] = IN(0x1F2); rd[7] = v = IN(0x1F2);
    OUT(0x1F2, v);
    STI();
    OUT(0x1F2, s2);
    V(("SiS 1F2h reads: %02Xh | %02Xh | %02Xh %02Xh | B5h | %02Xh %02Xh | %02Xh | %02Xh %02Xh %02Xh | %02Xh\n",
       rd[0], b, rd[1], rd[2], rd[3], rd[4], (unsigned char)((rd[4] & ~fc) | p3), rd[5], rd[6], rd[7], rd[7]));
    sis_tim = b; sis_kept = 1; sis_bios = 0; g_vpbyte = b;
    if (pf >= 0) {
        g_pf_done = pf;
        fifo_note(pf ? "prefetch buffer on: bit 5 (20h) of the third byte" : "prefetch buffer off: bit 5 (20h) of the third byte cleared");
    }
    if (opt_pw >= 0) {
        g_pw_done = opt_pw;
        fifo_note(opt_pw ? "post-write buffer on: bit 4 (10h) of the third byte" : "post-write buffer off: bit 4 (10h) of the third byte cleared");
    }
    sprintf(what, "wait state %u of 0-7 for the %s channel (setting byte %02Xh; the %s channel at %u, %s), "
            "PIO 3 bit %s, written as the vendor's driver does. A wait state is about 2 clocks "
            "(measured at 33 MHz); the levels are an even spread, not worked out from it",
            n, g_sec ? "secondary" : "primary", b, g_sec ? "primary" : "secondary", o,
            sis_kept ? "as last written" : "the slowest: no setting known", p3 ? "on (a drive has PIO 3)" : "off");
    return 1;
}

static int lv_umc(int pio, char *what)
{
    /* Linux umc8672.c: speed 0-11, PIO 0-4 = speed 0, 3, 7, 10, 11 */
    static const unsigned char st[3][12] = {
        { 0x0F, 0x0B, 0x02, 0x02, 0x02, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01 },
        { 0x03, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x01, 0x01, 0x01, 0x01 },
        { 0xFF, 0xCB, 0xC0, 0x58, 0x36, 0x33, 0x23, 0x22, 0x21, 0x11, 0x10, 0x00 } };
    /* The vendor driver's own speed 11 has 0 in the DCh field on every bus class,
     * where Linux has 1: level 5 uses the driver's value. */
    int vend = g_code >= 0 ? g_code == 12 : pio == 5;  /* HardTime: 0-11 Linux's speed, 12 the driver's 11 */
    unsigned char s, dc, f1;
    unsigned a, r, na, nr, nc;
    int i;
    /* Levels 1-4: the fastest of Linux's speeds whose clocks cover the PIO
     * mode at this bus clock. HardTime's times fit active = high nibble + 3
     * and recovery = low nibble + 4 clocks (IDETEST's reading of D0h-D3h),
     * so at 33 MHz PIO 1-4 get speeds 5, 10, 11, 11. Linux's own list (0, 3,
     * 7, 10, 11) is about one PIO mode slower at each. */
    if (g_code >= 0) s = (unsigned char)(g_code > 11 ? 11 : g_code);
    else if (pio == 0) s = 0;
    else if (pio == 5) s = 11;
    else {
        na = clk(pio_t2[pio]); nr = clk(pio_t2i[pio]); nc = clk(pio_t0[pio]);
        for (s = 0, i = 11; i > 0; i--) {
            a = (st[2][i] >> 4) + 3; r = (st[2][i] & 0x0F) + 4;
            if (a >= na && r >= nr && a + r >= nc) { s = (unsigned char)i; break; }
        }
    }
    f1 = vend ? 0 : st[1][s];
    g_lvcyc = (st[2][s] >> 4) + 3 + (st[2][s] & 0x0F) + 4;
    if (g_dry) {
        pv_act = (st[2][s] >> 4) + 3; pv_rec = (st[2][s] & 0x0F) + 4; pv_cyc = g_lvcyc;
        sprintf(pv_x, "speed %u%s", s, vend ? ", DCh 0" : "");
        return 1;
    }
    CLI();
    OUT(0x108, 0x5A); io_delay();
    /* Linux umc8672 numbers the drives 0-3: 0, 1 primary, 2, 3 secondary.
     * D6h/D7h a nibble per drive, DCh two bits per drive, D0h-D3h and
     * D8h-DBh a byte per drive. */
    OUT(0x108, g_sec ? 0xD7 : 0xD6); io_delay(); OUT(0x109, (unsigned char)(st[0][s] | (st[0][s] << 4))); io_delay();
    OUT(0x108, 0xDC); io_delay(); dc = IN(0x109); io_delay();
    OUT(0x108, 0xDC); io_delay();
    OUT(0x109, (unsigned char)(g_sec ? ((dc & 0x0F) | (f1 << 4) | (f1 << 6)) : ((dc & 0xF0) | f1 | (f1 << 2)))); io_delay();
    for (i = g_sec ? 2 : 0; i < (g_sec ? 4 : 2); i++) {
        OUT(0x108, (unsigned char)(0xD0 + i)); io_delay(); OUT(0x109, st[2][s]); io_delay();
        OUT(0x108, (unsigned char)(0xD8 + i)); io_delay(); OUT(0x109, st[2][s]); io_delay();
    }
    g_vpbyte = st[2][s];
    OUT(0x108, 0xA5);
    STI();
    sprintf(what, "speed %u of 0-11 for both drives of the %s channel (registers %s = %02Xh: active %u, "
            "recovery %u clocks; DCh field %u)%s%s", s,
            g_sec ? "secondary" : "primary", g_sec ? "D2h/D3h/DAh/DBh" : "D0h/D1h/D8h/D9h", st[2][s],
            (st[2][s] >> 4) + 3, (st[2][s] & 0x0F) + 4, f1,
            (pio >= 1 && pio <= 4 && g_code < 0) ? ": the fastest speed whose clocks cover the PIO mode "
            "at this bus clock (active = high nibble + 3, recovery = low nibble + 4, as HardTime measured)" : "",
            vend ? "; the DCh field as the vendor's driver has it at speed 11" : "");
    return 1;
}

static int pl_iordy = 0;                            /* every drive on the channel has IORDY */
static int lv_2015pl(int pio, char *what)
{
    /* The vendor driver's tables: default, PIO 3, PIO 4, for
     * 25 / 33 / 40 / 50 MHz. Byte 0 OR 20h goes to register 0, byte 1 to 1. */
    static const unsigned char tb[3][4][2] = {
        { { 0x04, 0x0C }, { 0x07, 0x11 }, { 0x0D, 0x1D }, { 0x0D, 0x1D } },
        { { 0x00, 0x04 }, { 0x03, 0x08 }, { 0x02, 0x06 }, { 0x03, 0x08 } },
        { { 0x00, 0x04 }, { 0x01, 0x05 }, { 0x01, 0x05 }, { 0x03, 0x07 } } };
    static const char *tn[3] = { "default (PIO 0-2)", "PIO 3", "PIO 4" };
    static const char *bn[4] = { "25", "33", "40", "50" };
    int t = pio >= 4 ? 2 : pio == 3 ? 1 : 0;
    int b = tps > 37000UL ? 0 : tps > 27700UL ? 1 : tps > 22200UL ? 2 : 3;
    unsigned char r0, r1;
    /* Level 5: the PIO 4 values of the next slower bus clock, one count
     * less in each register than the driver uses on this bus. */
    int tight = pio == 5 && b > 0 && (tb[2][b - 1][0] != tb[2][b][0] || tb[2][b - 1][1] != tb[2][b][1]);
    if (tight) b--;
    if (g_code >= 0) { t = g_code / 4 % 3; b = g_code % 4; tight = 0; }   /* HardTime: table * 4 + bus */
    r0 = (unsigned char)(tb[t][b][0] | 0x20 | ((t && pl_iordy) ? 0x80 : 0)); r1 = tb[t][b][1];
    if (g_dry) {                                    /* cycle = 01h count + 3, measured at 33 MHz */
        pv_cyc = r1 + 3;
        sprintf(pv_x, "%s%s", t == 2 ? "PIO 4" : t ? "PIO 3" : "default", (r0 & 0x80) ? ", IORDY" : "");
        return 1;
    }
    g_vpbyte = r0;
    (void)IN(0x3F6); OUT(pl_ip, g_sec ? 2 : 0); (void)IN(0x3F6); OUT(pl_dp, r0);     /* 02h/03h: the secondary's */
    (void)IN(0x3F6); OUT(pl_ip, g_sec ? 3 : 1); (void)IN(0x3F6); OUT(pl_dp, r1);
    sprintf(what, "the vendor driver's %s table for a %s MHz bus%s: register %s = %02Xh, %s = %02Xh%s. "
            "The driver has only these three tables", tn[t], bn[b],
            tight ? " (the next slower bus's values: tighter than the driver's for this bus)" : "",
            g_sec ? "02h" : "00h", r0, g_sec ? "03h" : "01h", r1,
            (r0 & 0x80) ? " (IORDY on)" : t ? " (IORDY off: a drive doesn't have it)" : "");
    return 1;
}

static int lv_sis407(int pio, char *what)
{
    static const unsigned char v[6] = { 0x69, 0x69, 0x67, 0x63, 0x63, 0x63 };
    if (g_dry) { strcpy(pv_x, v[pio] == 0x63 ? "Fast" : v[pio] == 0x67 ? "Medium" : "Normal"); return 1; }
    CLI();
    OUT(0x9C, 0x7F); io_delay();
    if (g_code >= 0) pio = g_code == 0 ? 0 : g_code == 1 ? 2 : 5;  /* HardTime: Normal, Medium, Fast */
    OUT(0x104, v[pio]); io_delay();
    sis407_r[2] = IN(0x104); io_delay();
    g_vpbyte = v[pio];
    OUT(0x9C, 0xFF);
    STI();
    sprintf(what, "the BIOS Setup's %s speed (%02Xh to port 104h). The chip has three settings; "
            "which PIO mode each one is isn't known", v[pio] == 0x63 ? "Fast" : v[pio] == 0x67 ? "Medium" : "Normal", v[pio]);
    return 1;
}

/* ------------------------------------------------------------------ */
/* The controllers                                                     */
/* ------------------------------------------------------------------ */
struct ctl {
    const char *name;                               /* the probe's name */
    unsigned amin, amax, rmin, rmax;                /* clock counts the chip takes; amax 0 = level chip */
    void (*set)(unsigned act, unsigned rec);
    int (*level)(int pio, char *what);
    const char *src;                                /* where the register layout comes from */
};
static struct ctl ctls[] = {
    { "via",     1, 16, 1, 16, set_via,     0, "VIA's DOS driver" },
    { "via496",  1, 16, 1, 16, set_via496,  0, "the Award VT496G BIOS (04/08/97)" },
    { "qdi",     2, 17, 2, 15, set_qdi,     0, "Linux's qd65xx driver" },
    /* Winbond: active 2-17 and recovery 1-15 by the data sheet, but at 1
     * clock drive 0's register didn't keep its value on Douglar's W83759AF
     * (WBAF-CF4.TXT), so 2 is the minimum here. Level 5 is 2 + 2; levels
     * 1-4 keep active 3, so PIO 4 is 3 + 2 at 33 MHz (see plan()) */
    { "winbond", 2, 17, 2, 15, set_winbond, 0, "the Winbond W83759A data sheet" },
    { "holtek",  2, 15, 2, 16, set_holtek,  0, "the vendor's DOS driver and the Holtek data books" },
    { "opti",    1, 16, 2, 17, set_opti,    0, "the OPTi 82C611A data book" },
    { "add2",    1, 16, 1, 16, set_add2,    0, "the vendor's DOS driver and its installer" },
    { "adi2",    1, 16, 1, 16, set_adi2,    0, "the vendor's DOS driver and Petr Soucek's register list" },
    { "lion3",   1, 16, 1, 16, set_lion3,   0, "the tables in the vendor's DOS driver" },
    { "cmd",     2, 16, 3, 17, set_cmd,     0, "the CMD PCI0640B data sheet" },
    { "vic",     2, 15, 2, 15, set_vic,     0, "the vendor's DOS drivers (VICMAIN.BIN 3.00, VIC3_BLK.SYS 3.01)" },
    { "promise", 0, 0, 0, 0, 0, lv_promise, "the vendor's DOS driver and Linux's pata_legacy" },
    { "sis",     0, 0, 0, 0, 0, lv_sis,     "the SiS drivers" },
    { "umc",     0, 0, 0, 0, 0, lv_umc,     "Linux's umc8672 driver" },
    { "2015pl",  0, 0, 0, 0, 0, lv_2015pl,  "the vendor's DOS driver" },
    { "sis407",  0, 0, 0, 0, 0, lv_sis407,  "the Micronics GJX30G BIOS" },
    { 0, 0, 0, 0, 0, 0, 0, 0 }
};

/* Ranges that depend on what the probe found */
static void ctl_fix(struct ctl *c)
{
    if (!strcmp(c->name, "qdi") && !qdi_6580) {
        if (qdi_cfg & 4) { c->amin = 2; c->amax = 9; c->rmin = 1; c->rmax = 15; }
        else             { c->amin = 1; c->amax = 8; c->rmin = 3; c->rmax = 18; }
    }
    /* HT-6560A data book: active 2-15, recovery 4-17 (16 = 0000, 17 = 0001) */
    if (!strcmp(c->name, "holtek") && !ht_b) { c->amin = 2; c->amax = 15; c->rmin = 4; c->rmax = 17; }
}

/* A controller named on the command line is a manual override: when its
 * probe finds nothing it is set anyway, if its setter needs nothing the
 * probe finds. These chips sit at fixed ports. The others need the probe
 * for the card's port (qdi, winbond, add2, adi2, cmd, vic, 2015pl), the
 * chip's variant (holtek: a config byte for the 6560A selects the
 * secondary channel on a 6560B) or its state (promise). */
static const struct probe *forced_probe(const char *name)
{
    static const char *const fixed[] = { "via", "via496", "opti", "lion3", "sis", "umc", "sis407", 0 };
    int i;
    for (i = 0; fixed[i] && stricmp(name, fixed[i]); i++) ;
    if (!fixed[i]) return 0;
    for (i = 0; probes[i].name && stricmp(name, probes[i].name); i++) ;
    return probes[i].name ? &probes[i] : 0;
}

/* Active and recovery clocks for a level on a count chip. */
static void plan(const struct ctl *c, int pio, unsigned *act, unsigned *rec, char *why)
{
    unsigned a, r, cyc;
    int htb = !strcmp(c->name, "holtek") && ht_b;
    if (pio == 0) {
        a = c->amax; r = c->rmax;
        sprintf(why, "Level 0 is the chip's slowest setting: the most clocks it takes");
        /* ADD2: on Douglar's card (HardTime, 33 MHz) settings with cycles of
         * 26-30 clocks failed or stopped answering, and one run hung at
         * 14 + 16; 10 + 10 and everything faster passed. Level 0 is also
         * where the check falls back to. The chip counts VL-bus clocks, so
         * level 0 is PIO 0 (165 ns active, 600 ns cycle) at the measured bus
         * clock, active and recovery equal: 10 + 10 at 33 MHz, 12 + 12 at 40,
         * 15 + 15 at 50. Whether the failures follow clocks or ns isn't
         * known: only 33 MHz has been run. */
        if (!strcmp(c->name, "add2")) {
            a = (clk(pio_t0[0]) + 1) / 2;
            if (a < clk(pio_t2[0])) a = clk(pio_t2[0]);
            if (a > c->amax) a = c->amax;
            r = a;
            sprintf(why, "Level 0 on the ADD2 is PIO 0 at this bus clock, %u + %u clocks, not its "
                    "slowest 16 + 16: at 33 MHz settings with cycles of 26-30 clocks failed or "
                    "stopped answering on a tested card, and one run hung at 14 + 16", a, r);
        }
    } else if (pio == 5) {
        a = c->amin; r = c->rmin;
        sprintf(why, "Level 5 is the chip's fastest setting: the fewest clocks it takes. That is "
                "faster than any PIO mode on most buses, so expect the check to fail");
        /* Winbond: the data sheet allows 2 active and 1 recovery clocks.
         * Recovery 1 didn't hold on Douglar's W83759AF; 2 + 2 passed every
         * HardTime check. */
        if (!strcmp(c->name, "winbond")) {
            sprintf(why, "Level 5 on the Winbond is 2 + 2 clocks, under WBIDE.EXE's fastest speed "
                    "(13, 3 + 3, 180 ns); it passed every check on a tested card");
        }
        /* HT-6560B: every active-2 setting tried but 2 + 16 failed, with
         * three cards, and left the card not answering until a reset.
         * Active 3 passed down to 3 + 2. */
        if (htb) {
            a = 3;
            sprintf(why, "Level 5 on the HT-6560B is 3 + %u clocks: active 2 failed on every card "
                    "tried and left it not answering until a reset", r);
        }
    } else {
        /* OPTi: the address setup is a count of its own that adds to the cycle
         * (82C611A data book, and measured), so the recovery is what is left
         * of the cycle after setup and active. The CMD has a setup count too,
         * but its cycle measured active + recovery with the setup at 2 and at
         * 5 clocks: it falls inside the recovery. */
        unsigned su = strcmp(c->name, "opti") ? 0 : setup_clk(c->name, pio);
        a = clk(pio_t2[pio]);
        r = clk(pio_t2i[pio]);
        cyc = clk(pio_t0[pio]);
        if (r < 1) r = 1;
        if (su + a + r < cyc) r = cyc - a - su;
        if (su)
            sprintf(why, "PIO %d needs %u ns address setup, %u ns active and a %u ns cycle. At %lu.%lu ns "
                    "per clock that is %u + %u + %u clocks, the setup counted in the cycle", pio, pio_t1[pio],
                    pio_t2[pio], pio_t0[pio], tps / 1000UL, (tps % 1000UL) / 100UL, su, a, r);
        else
            sprintf(why, "PIO %d needs %u ns active and a %u ns cycle. At %lu.%lu ns per clock that is "
                    "%u + %u clocks", pio, pio_t2[pio], pio_t0[pio], tps / 1000UL, (tps % 1000UL) / 100UL, a, r);
        if (a < c->amin) a = c->amin;
        if (r < c->rmin) r = c->rmin;
        if (htb && a < 3) a = 3;                /* HT-6560B: active 2 fails (above) */
        if (!strcmp(c->name, "winbond") && a < 3) a = 3;    /* levels 1-4: 3 + 2 at the fastest */
        if (r > c->rmax) { a += r - c->rmax; r = c->rmax; }
        if (a > c->amax) {
            a = c->amax;
            strcat(why, ". The chip can't go that slow: this is its slowest setting");
        }
    }
    *act = a; *rec = r;
}

/* ------------------------------------------------------------------ */
/* Drives on the primary channel                                       */
/* ------------------------------------------------------------------ */
#define NSEC 128
struct drv {
    int kind;                                       /* 0 none, 1 ATA, 2 ATAPI */
    unsigned id[256];                               /* IDENTIFY before the change */
    unsigned long sum[NSEC];                        /* checksums of sectors 0..NSEC-1 before the change */
    int nsum, maxpio, iordy, sent, accepted;
    char model[41];
};
static struct drv dr[2];
static int any_pio3(void) { return (dr[0].kind && dr[0].maxpio >= 3) || (dr[1].kind && dr[1].maxpio >= 3); }
static unsigned char pr_fast_bits(void)
{
    return (unsigned char)(((dr[0].kind && dr[0].maxpio >= 3) ? 0x40 : 0) | ((dr[1].kind && dr[1].maxpio >= 3) ? 0x80 : 0));
}
static unsigned char pr_iordy_bits(void)
{
    return (unsigned char)(((dr[0].kind && dr[0].iordy && dr[0].maxpio >= 3) ? 0x10 : 0) | ((dr[1].kind && dr[1].iordy && dr[1].maxpio >= 3) ? 0x20 : 0));
}
static const struct chan *PRI = &chans[0];
static const struct chan *CHN = &chans[0];      /* the channel being set: chans[1] with /P:2 */

static unsigned long sec_sum(void)
{
    unsigned long s = 0;
    int i;
    for (i = 0; i < 512; i += 2)
        s = ((s << 1) | (s >> 31)) ^ (((unsigned)sec[i + 1] << 8) | sec[i]);
    return s;
}

/* Words that may change when the transfer mode is set */
static int id_volatile(int w)
{
    return (w >= 53 && w <= 59) || w == 62 || w == 63 || w == 88 || w == 163 || w == 255;
}

/* The drive's fastest PIO mode and cycle times, under its model line */
static int g_tight = 0;                 /* 1: the interactive mode's info page, kept to one screen */
static int g_quiet = 0;                 /* 1: the interactive mode after the choice: one line per result (not with /V) */
static void drv_line(int d, const unsigned *w)
{
    char dma[24];
    dma[0] = 0;
    if ((w[53] & 2) && (w[63] & 7)) sprintf(dma, "; multiword DMA %d", high_bit(w[63] & 7));
    out_more("PIO %d; IORDY %s; cycle %u ns without IORDY, %u ns with%s",
        dr[d].maxpio, dr[d].iordy ? "yes" : "no",
        (w[53] & 2) ? w[67] : 0, (w[53] & 2) ? w[68] : 0, dma);
}

/* The drive in one line: "model: PIO 4, 120 ns with IORDY, MWDMA 2" */
static void drv_short(const char *lb, const struct drv *p)
{
    const unsigned *w = p->id;
    char ns[28], dma[12];
    ns[0] = dma[0] = 0;
    if ((w[53] & 2) && w[p->iordy ? 68 : 67]) sprintf(ns, ", %u ns", w[p->iordy ? 68 : 67]);
    if ((w[53] & 2) && (w[63] & 7)) sprintf(dma, ", MWDMA %d", high_bit(w[63] & 7));
    out_kv(lb, "%s%s: PIO %d%s %s IORDY%s", p->model, p->kind == 2 ? " (ATAPI)" : "", p->maxpio, ns,
        p->iordy ? "with" : "without", dma);
}

static void drives_before(void)
{
    int d, i;
    char lb[12];
    if (!g_tight) out_blank();
#ifndef NO_XTIDE
    if (xt_base) out_sect("Drives on the XT-IDE card (%03Xh):", CHN->base);
    else
#endif
    out_sect("Drives on the %s channel (%03Xh):", g_sec ? "secondary" : "primary", CHN->base);
    for (d = 0; d < 2; d++) {
        struct drv *p = &dr[d];
        p->kind = drive_present(CHN, d) ? identify(CHN, d) : 0;
        sprintf(lb, "Drive %d", d);
        if (!p->kind) { out_kv(lb, "none"); continue; }
        memcpy(p->id, id, sizeof id);
        id_string(p->model, 27, 20);
        p->iordy = (id[49] & 0x0800) != 0;
        if (id[53] & 2) p->maxpio = (id[64] & 2) ? 4 : (id[64] & 1) ? 3 : (id[51] >> 8) > 2 ? 2 : (id[51] >> 8);
        else            p->maxpio = (id[51] >> 8) > 2 ? 2 : (id[51] >> 8);
        if (g_tight) drv_short(lb, p);
        else {
            out_kv(lb, "%s%s", p->model, p->kind == 2 ? " (ATAPI)" : "");
            drv_line(d, p->id);
        }
        if (p->kind == 1) {
            if (logf && !log_hold) { flush_all(); log_hold = 1; }  /* on the disk so far; held from here on */
            for (i = 0; i < NSEC; i++) {
                if (!read_sector(CHN, d, (unsigned long)i, (p->id[49] & 0x0200) != 0)) break;
                p->sum[i] = sec_sum();
            }
            p->nsum = i;
            if (i < NSEC) out_kv(lb, "reference read stopped at sector %d", i);
        }
        flush_all();
    }
    pl_iordy = (dr[0].kind || dr[1].kind) && (!dr[0].kind || dr[0].iordy) && (!dr[1].kind || dr[1].iordy);
}

/* SET FEATURES 03h. Returns 1 accepted, 0 rejected, -1 no answer. */
static int set_xfer(int d, unsigned char count)
{
    int st;
    unsigned b = CHN->base, c = CHN->ctl;
    OUT(b + 6, d ? 0xB0 : 0xA0);
    delay400(c);
    if (wait_bsy(c, 18) < 0) return -1;
    OUT(b + 1, 0x03);
    OUT(b + 2, count);
    OUT(b + 7, 0xEF);
    delay400(c);
    st = wait_bsy(c, 91);
    (void)IN(b + 7);
    if (st < 0) return -1;
    return (st & 0x01) ? 0 : 1;
}

/* Ask the drive to perform at the requested PIO mode */
static void drives_set(int pio)
{
    int d, m, r;
    char lb[12];
    out_blank(); out_sect("Drive transfer mode (SET FEATURES 03h):");
    for (d = 0; d < 2; d++) {
        struct drv *p = &dr[d];
        if (!p->kind) continue;
        m = pio > 4 ? 4 : pio;
        if (m > p->maxpio) {
            out_info("Drive %d lists PIO %d as its fastest mode: it is set to PIO %d, not %d.", d, p->maxpio, p->maxpio, m);
            m = p->maxpio;
        }
        r = set_xfer(d, (unsigned char)(0x08 | m));
        p->sent = m; p->accepted = r;
        sprintf(lb, "Drive %d", d);
        out_kv(lb, "PIO %d (count %02Xh): %s", m, 0x08 | m,
            r == 1 ? "accepted" :
            r == 0 ? (m <= 2 ? "rejected. Drives from before ATA-2 don't know the command and need no setting for PIO 0-2"
                             : "REJECTED by the drive")
                   : "NO ANSWER");
        flush_all();
    }
}

#ifdef HAVE_INSD
/* rep insw (186+), as the BIOS reads: a tighter loop than one IN at a time */
void vp_insw(void far *b, unsigned port, unsigned n);
#pragma aux vp_insw = "cld" 0xF3 0x6D parm [es di] [dx] [cx] modify [di cx];
#else
#define vp_insw(b, p, n)
#endif

/* The reference sectors again, 16 to a READ SECTORS command (the first on
 * its own), 16- or 32-bit: between sectors the drive goes busy, where a
 * prefetching chip can read ahead past a sector's last word. Returns 0 =
 * the same as the reference, 1 = sectors differ (*n of them), 2 = a command
 * failed, 3 = 32-bit reads move only 16 bits. */
static int multi_check(int d, int dw, int *n)
{
    struct drv *p = &dr[d];
    unsigned b = CHN->base, c = CHN->ctl, heads, spt, k, i, left;
    unsigned char dh, s, lo, hi;
    int fast = cpu386(), at, st;
    *n = 0;
    heads = p->id[3]; spt = p->id[6];
    if ((p->id[53] & 1) && p->id[55] && p->id[56]) { heads = p->id[55]; spt = p->id[56]; }
    for (at = 0, k = 1; at < p->nsum; at += k, k = 16) {
        if (k > (unsigned)(p->nsum - at)) k = p->nsum - at;
        if (p->id[49] & 0x0200) { dh = (unsigned char)(d ? 0xF0 : 0xE0); s = (unsigned char)at; lo = hi = 0; }
        else {
            unsigned cyl = (unsigned)at / spt / heads;      /* the reference read has checked both */
            dh = (unsigned char)((d ? 0xB0 : 0xA0) | ((unsigned)at / spt % heads));
            s = (unsigned char)((unsigned)at % spt + 1); lo = (unsigned char)cyl; hi = (unsigned char)(cyl >> 8);
        }
        OUT(b + 6, dh);
        delay400(c);
        if (wait_bsy(c, 18) < 0) return 2;
        OUT(b + 2, k); OUT(b + 3, s); OUT(b + 4, lo); OUT(b + 5, hi);
        OUT(b + 7, 0x20);
        for (i = 0; i < k; i++) {
            delay400(c);
            st = wait_drq(c, i ? 36 : 182);
            if (st < 0 || (st & 0x01) || !(st & 0x08)) { (void)IN(b + 7); return 2; }
            if (dw) rep_insd((void far *)sec, b, 128);
            else if (fast) vp_insw((void far *)sec, b, 256);
            else {
                unsigned w, j;
                for (j = 0; j < 256; j++) { w = INW(b); sec[2 * j] = (unsigned char)w; sec[2 * j + 1] = (unsigned char)(w >> 8); }
            }
            if (k == 1) {                           /* anything left in the drive? */
                delay400(c);
                for (left = 0; left < 256 && (IN(c) & 0x88) == 0x08; left++) (void)INW(b);
                if (left && dw) { (void)IN(b + 7); return 3; }
            }
            (void)IN(b + 7);
            if (sec_sum() != p->sum[at + i]) ++*n;
        }
    }
    return *n ? 1 : 0;
}

/* IDENTIFY three times and the reference sectors twice. 
 * Returns the number of drives that failed. */
static int validate(void)
{
    int d, pass, i, bad = 0;
    char lb[12];
    out_blank();
    if (g_quiet) out_level(1); else out_sect("Safety Checks:");
    for (d = 0; d < 2; d++) {
        struct drv *p = &dr[d];
        int idbad = 0, noans = 0, diff = 0, first = -1, secbad = 0, rderr = 0, nbs = 0;
        int bs[6], k, more = 0;                     /* the first sectors that differ */
        if (!p->kind) continue;
        sprintf(lb, "Drive %d", d);
        for (pass = 0; pass < 3; pass++) {
            if (identify(CHN, d) != p->kind) { noans++; continue; }
            for (i = 0, diff = 0; i < 256; i++)
                if (id[i] != p->id[i] && !id_volatile(i)) { if (first < 0) first = i; diff++; }
            if (diff) idbad++;
        }
        if (noans) out_kv(lb, "IDENTIFY got no answer %d of 3 times: FAILED", noans);
        else if (idbad) out_kv(lb, "IDENTIFY differs from before in %d of 3 reads (first at word %d): FAILED", idbad, first);
        if (p->kind == 1 && p->nsum && !noans) {
            memcpy(id, p->id, sizeof id);           /* read_sector takes the geometry from id[] */
            for (pass = 0; pass < 2; pass++)
                for (i = 0; i < p->nsum; i++) {
                    if (!read_sector(CHN, d, (unsigned long)i, (p->id[49] & 0x0200) != 0)) { rderr++; break; }
                    if (sec_sum() != p->sum[i]) {
                        secbad++;
                        for (k = 0; k < nbs && bs[k] != i; k++) ;
                        if (k == nbs) { if (nbs < 6) bs[nbs++] = i; else more = 1; }
                    }
                }
            if (rderr) out_kv(lb, "a read command failed: FAILED");
            else if (secbad) {
                out_kv(lb, "%d of %d sector reads differ from before the change: FAILED", secbad, 2 * p->nsum);
                if (nbs) {
                    out_kv_open(""); say("Sector%s that differ:", nbs > 1 ? "s" : "");
                    for (k = 0; k < nbs; k++) say("%s %d", k ? "," : "", bs[k]);
                    say("%s\n", more ? ", ..." : "");
                }
            }
        }
        if (noans || idbad || rderr || secbad) bad++;
        else {
            int w, r, fail = 0;
            if (!g_quiet) out_kv(lb, "Basic Transfer Tests Successful");
            for (w = 0; w < 2 && p->kind == 1 && p->nsum && !fail; w++) {
                if (!(w ? g_chk32 : g_multi)) continue;
                r = multi_check(d, w, &i);
                if (g_quiet && !r) continue;
                out_kv_open(g_quiet ? lb : ""); say("%d-bit reads, 16 sectors at a time: ", w ? 32 : 16);
                if (!r) say("passed\n");
                else if (r == 1) say("%d of %d sectors differ: FAILED\n", i, p->nsum);
                else if (r == 2) say("a read command failed: FAILED\n");
                else say("only 16 bits move at a time: FAILED\n");
                if (r) fail = 1;
            }
            bad += fail;
        }
        flush_all();
    }
    if (!dr[0].kind && !dr[1].kind) out_info(g_quiet ? "No drive to check it with." : "No drive to check with.");
    return bad;
}

/* ------------------------------------------------------------------ */
/* Controller                                                         */
/* ------------------------------------------------------------------ */
static char g_detail[128];

static const struct probe *detect(const char *want)
{
    int k, i, r, no_ide = IN(0x1F7) == 0xFF && IN(0x1F1) == 0xFF;
    for (k = 1; k <= PROBE_RUNS; k++)
        for (i = 0; probes[i].name; i++) {
            const struct probe *p = &probes[i];
            if (p->run != k) continue;
            if (want && stricmp(want, p->name)) continue;
            if (p->cls == 'I' && no_ide) {
                if (verbose) out_sub("%-8s %s: skipped (no IDE at 1F0h)", p->name, p->chip);
                continue;
            }
            if (verbose) { out_sub("%-8s %s", p->name, p->chip); flush_all(); }
            g_detail[0] = 0;
            r = p->fn(g_detail);
            if (verbose) out_kv("Result", "%s", r ? "** FOUND **" : "not found");
            if (r) return p;
        }
    return 0;
}

static void timing_now(const char *name, const char *when)
{
    static char title[24];
    sprintf(title, "%s the change:", when);
    if (!strcmp(name, "qdi") && !qdi_6580) {
        unsigned char v = IN(qdi_base);
        out_blank(); out_sect("%s", title);
        out_kv("Registers", "%02Xh=%02Xh", qdi_base, v);
        if (qdi_cfg & 4) tim_pair("Both", 9 - (v & 7), 15 - (v >> 4));
        else             tim_pair("Both", 8 - (v & 7), 18 - (v >> 4));
    } else {
        tim_title = title;
        show_timing(name);
        tim_title = 0;
    }
    flush_all();
}

/* /R:reg=val - single register writes after the level is set, for trying
 * values by hand on the chips that have an index/data pair. */
static unsigned char raw_reg[8], raw_val[8];
static int raw_n = 0;

static int raw_writes(const char *name)
{
    int i;
    if (!raw_n) return 1;
    out_blank(); out_sect("Register writes asked for with /R:");
    if (!name || (strcmp(name, "cmd") && strcmp(name, "umc") && strcmp(name, "2015pl") && strcmp(name, "vic") && strcmp(name, "winbond"))) {
        out_info("Not done: /R only knows the cmd, umc, 2015pl, vic and winbond chips.");
        return 0;
    }
    for (i = 0; i < raw_n; i++) {
        unsigned char old = 0;
        if (!strcmp(name, "cmd")) {
            OUT(cmd_base | 8, raw_reg[i]); old = IN(cmd_base | 0xC);
            OUT(cmd_base | 8, raw_reg[i]); OUT(cmd_base | 0xC, raw_val[i]);
        } else if (!strcmp(name, "umc")) {
            CLI();
            OUT(0x108, 0x5A); io_delay();
            OUT(0x108, raw_reg[i]); io_delay(); old = IN(0x109); io_delay();
            OUT(0x108, raw_reg[i]); io_delay(); OUT(0x109, raw_val[i]); io_delay();
            OUT(0x108, 0xA5);
            STI();
        } else if (!strcmp(name, "winbond")) {
            OUT(wb_base + 4, raw_reg[i]); io_delay(); old = IN(wb_base + 8);
            wb_wr(raw_reg[i], raw_val[i]);
        } else if (!strcmp(name, "vic")) {
            old = vic_rd(vic_port, raw_reg[i]);
            vic_wr(vic_port, raw_reg[i], raw_val[i]);
        } else {
            (void)IN(0x3F6); OUT(pl_ip, raw_reg[i]); (void)IN(0x3F6); old = IN(pl_dp);
            (void)IN(0x3F6); OUT(pl_ip, raw_reg[i]); (void)IN(0x3F6); OUT(pl_dp, raw_val[i]);
        }
        out_kv_open("Register"); say("%02Xh: %02Xh -> %02Xh\n", raw_reg[i], old, raw_val[i]);
    }
    return 1;
}

/* VLBPIO=<chip> <level> <byte> into COMMAND.COM's master environment, for
 * IDETEST (see vp_for() in ../common/detect.c). The shell is the first
 * PSP up the parent chain that is its own parent; its environment is the
 * segment at PSP:2Ch, or before DOS 3.3 the memory block right after it,
 * and the block's MCB must name that PSP as owner. An existing VLBPIO= is
 * replaced; what follows the variables (a word count and the program
 * name, on some DOS versions) is kept. Returns 0 if it can't be stored. */
static void vp_note(const char *chip, int level, unsigned byte);
static int vp_store(const char *chip, int level, unsigned byte, char *why)
{
    char val[40], *b;
    unsigned psp = _psp, par = 0, env, size, i, o, n, tail = 0, k;
    unsigned char far *e;
    for (k = 0; k < 32; k++) {
        par = *(unsigned far *)MK_FP(psp, 0x16);
        if (!par || par == psp) break;
        psp = par;
    }
    if (par != psp) { strcpy(why, "COMMAND.COM's environment wasn't found"); return 0; }
    env = *(unsigned far *)MK_FP(psp, 0x2C);
    if (!env) env = psp + *(unsigned far *)MK_FP(psp - 1, 3) + 1;
    e = (unsigned char far *)MK_FP(env - 1, 0);
    if ((e[0] != 'M' && e[0] != 'Z') || *(unsigned far *)(e + 1) != psp) {
        strcpy(why, "COMMAND.COM's environment block wasn't found"); return 0;
    }
    size = *(unsigned far *)(e + 3);
    if (size > 2048) size = 2048;                   /* 32 KB at most; ours needs far less */
    size *= 16;
    e = (unsigned char far *)MK_FP(env, 0);
    if (!(b = (char *)malloc(size))) { strcpy(why, "not enough memory"); return 0; }
    for (i = 0, o = 0; i < size && e[i]; ) {        /* every variable but VLBPIO= */
        for (n = 0; i + n < size && e[i + n]; n++) ;
        if (i + n >= size) { free(b); strcpy(why, "COMMAND.COM's environment looks damaged"); return 0; }
        if (n < 7 || _fmemicmp(e + i, "VLBPIO=", 7)) { _fmemcpy(b + o, e + i, n + 1); o += n + 1; }
        i += n + 1;
    }
    i++;                                            /* past the closing NUL */
    if (i + 2 < size && e[i] == 1 && e[i + 1] == 0) {   /* DOS 3+: count 1, then a program name */
        for (n = 0; i + 2 + n < size && e[i + 2 + n]; n++) ;
        if (i + 2 + n < size) tail = n + 3;
    }
    sprintf(val, "VLBPIO=%s %d %02X%s%s", chip, level, byte & 0xFF,
            g_pf_done < 0 ? "" : g_pf_done ? " PF+" : " PF-", g_pw_done < 0 ? "" : g_pw_done ? " PW+" : " PW-");
    n = (unsigned)strlen(val) + 1;
    if (o + n + 1 + tail > size) {
        free(b);
        sprintf(why, "COMMAND.COM's environment is full (%u bytes); SHELL=...COMMAND.COM /E:512 makes it bigger", size);
        return 0;
    }
    memcpy(b + o, val, n); o += n;
    b[o++] = 0;
    if (tail) { _fmemcpy(b + o, e + i, tail); o += tail; }
    _fmemcpy(e, b, o);
    _fmemset(e + o, 0, size - o);
    free(b);
    vp_note(chip, level, byte);
    strcpy(why, val);
    return 1;
}

static void vp_note(const char *chip, int level, unsigned byte)
{
    strncpy(vp_chip, chip, sizeof vp_chip - 1); vp_chip[sizeof vp_chip - 1] = 0;
    vp_level = level; vp_byte = byte & 0xFF; vp_loaded = 1;
}

static void vp_save(const char *chip, int level)
{
    char why[120];
    if (vp_store(chip, level, g_vpbyte, why))
        out_kv("Stored", "%s, for IDETEST (cleared by any reboot)", why);
    else
        out_kv("Stored", "no: %s", why);
}

/* Which PIO mode's cycle the setting meets: said when it is less than the
 * level asked for, and always at level 5 (the chip's fastest). cyc is in
 * clocks, 0 = not known; why says what stops it. */
static void reach(int pio, unsigned cyc, const char *why)
{
    unsigned long ns = ns_of(cyc);
    int n = 4;
    char m[24];
    if (pio < 1 || !cyc) return;
    while (n > 0 && cyc > clk(pio_t0[n])) n--;      /* in whole clocks: rounding up isn't a shortfall */
    sprintf(m, "PIO %d", n);                        /* anything slower than PIO 0 counts as PIO 0 */
    if (pio == 5) {
        if (n >= 4)
            out_kv("Reaches", "PIO 4 or faster: a %lu ns cycle at the chip's fastest setting (PIO 4 "
                   "needs 120 ns).", ns);
        else
            out_kv("Reaches", "%s at most: a %lu ns cycle at the chip's fastest setting, where PIO %d "
                   "needs %u ns. Level 5 asked for the fastest: this chip tops out at %s.",
                   m, ns, n + 1, pio_t0[n + 1], m);
    } else if (n < pio) {
        out_kv("Reaches", "%s only: a %lu ns cycle, where PIO %d needs %u ns. %s", m, ns, pio,
               pio_t0[pio], why);
    }
}

static int apply(const struct ctl *c, int pio)
{
    static char why[400];
    unsigned a, r, su, cyc;
    int est;
    const char *cw;
    char lim[240];               /* the longest reason is about 150 */
    why[0] = 0;
    g_pio = pio;
    g_vpbyte = 0;
    g_lvcyc = 0;
    out_blank(); out_sect("Controller setting:");
    if (c->set) {
        /* VT83C461: level 5 also turns read ahead on (as /PF:ON) unless /PF
         * was given or an ATAPI drive turned it off. */
        if (!strcmp(c->name, "via") && pio == 5 && !pf_given && opt_pf == 1) pf_given = 1;
        plan(c, pio, &a, &r, why);
        out_kv("Why", "%s.\n", why);
        if (!strcmp(c->name, "via") && pio == 5 && pf_given && opt_pf == 1)
            out_info("On the VT83C461, level 5 also turns read ahead on (as /PF:ON).");
        su = setup_clk(c->name, pio);
        cyc = cyc_of(c->name, a, r, su, &est, &cw);
        if (su)
            out_kv("Set", "address setup %u clocks (%lu ns), active %u clocks (%lu ns), recovery %u clocks "
                "(%lu ns), cycle %lu ns, both drives. The chip takes active %u-%u and recovery %u-%u "
                "clocks (register layout from %s).\n", su, ns_of(su),
                a, ns_of(a), r, ns_of(r), ns_of(cyc), c->amin, c->amax, c->rmin, c->rmax, c->src);
        else
            out_kv("Set", "active %u clocks (%lu ns), recovery %u clocks (%lu ns), cycle %s%lu ns, both drives. "
                "The chip takes active %u-%u and recovery %u-%u clocks (register layout from %s).\n",
                a, ns_of(a), r, ns_of(r), est ? "about " : "", ns_of(cyc), c->amin, c->amax, c->rmin, c->rmax, c->src);
        if (cw) out_info("%s (measured).", cw);
        if (cw) sprintf(lim, "%s.", cw);
        else if (pio >= 1 && pio <= 4 && (a > clk(pio_t2[pio]) || r == c->rmin))
            sprintf(lim, "The chip goes no lower than %u + %u clocks here%s.", a, r,
                    !strcmp(c->name, "opti") ? ", with the address setup counted in the cycle" : "");
        else if (!strcmp(c->name, "opti"))
            sprintf(lim, "The address setup (%u clocks) counts in the cycle: setup, active and recovery, "
                    "each rounded up to whole clocks, come to more than PIO %d's cycle.", su, pio);
        else strcpy(lim, "Each count is rounded up to whole clocks.");
        reach(pio, cyc, lim);
        flush_all();
        c->set(a, r);
        return 1;
    }
    flush_all();
    if (!c->level(pio, why)) { out_info("The chip didn't take the setting: nothing changed."); return 0; }
    out_kv("Set", "%s (from %s).\n", why, c->src);
    sprintf(lim, "No faster setting of this chip keeps PIO %d's timing at this bus clock.", pio);
    if (!strcmp(c->name, "promise") && pr_630 && pio >= (tps >= 29400UL ? 3 : 4) && opt_iordy != 1)
        strcpy(lim, "The chip's IORDY mode (/IORDY:ON) is faster, but writes to the disk hung the PC "
               "with it on a tested board.");
    reach(pio, g_lvcyc, lim);
    return 1;
}

#ifndef VLBPIO_LIB                      /* HardTime includes this file for its setters */
/* One key through DOS (INT 21h AH=08h): input can be redirected, and
 * Ctrl-C works. Letters come back as capitals, 27 for Esc. */
static int get_key(void)
{
    union REGS r;
    flush_all();
    for (;;) {
        r.h.ah = 0x08; int86(0x21, &r, &r);
        if (r.h.al == 0) { r.h.ah = 0x08; int86(0x21, &r, &r); continue; }     /* a function key */
        if (r.h.al == 0x1A) return 27;              /* the end of redirected input */
        if (r.h.al != 0x0A) return toupper(r.h.al);
    }
}

/* paged: wait for a key half way (asked for on the screen, not after an error) */
static void usage_text(int paged)
{
    int i;
    say("Usage: VLBPIO                 interactive: shows the speeds, asks, sets, checks\n"
        "       VLBPIO pio [controller] [/P:n] [/V] [/BUS:n] [/PF:ON|OFF] [/PW:ON|OFF]\n"
        "              [/IORDY:ON|OFF] [/32] [/R:rr=vv] [/LOG:file] [/DETECT:x]\n\n"
        "pio         0-5: 0 = the controller's slowest setting, 5 = its fastest,\n"
        "            1-4 = the closest setting to ATA PIO mode 1-4 that isn't faster\n"
        "controller  optional; detected if left out. One of:\n"
        "           ");
    for (i = 0; ctls[i].name; i++) say(" %s", ctls[i].name);
    say("\n            or DRIVE: leave the controller alone and set only the drives'\n"
        "            PIO mode (for jumper-configured cards)\n"
        "/DETECT:x   look only for chip x: the same as naming it as the controller\n"
        "/P:n        the channel: 0-1 primary (default), 2-3 secondary (170h). Sets both\n"
        "            of its drives. The secondary only on qdi (QD6580), umc, 2015pl,\n"
        "            sis, lion3, winbond (turns the 2015PL's and Lion3+'s second port\n"
        "            on)\n");
    if (paged && isatty(fileno(stdout))) {
        printf("-- press a key --"); fflush(stdout);
        (void)get_key();
        printf("\r                 \r");
    }
    say("/V          show the detection sequence\n"
        "/BUS:n      VL-bus clock in MHz (default: measured)\n"
        "/PF:ON|OFF  read prefetch on or off. On by default for opti, cmd, adi2, the\n"
        "            HT-6560A and QD6580, and via at level 5; the HT-6560B, sis,\n"
        "            winbond, via and via496 only with /PF:ON\n"
        "            Not under Windows with cmd: its read ahead has hardware bugs\n"
        "/PW:ON|OFF  posted writes on or off (opti, sis, winbond, QD6580; holtek B: its\n"
        "            FIFO)\n"
        "            Without /PW they are left as they are. Check writes with IDETEST.\n");
    say("/IORDY:ON|OFF  IORDY on or off (winbond). Default: on, but off with /P:2\n"
        "            PDC20630: /IORDY:ON uses its IORDY mode at levels 3-5 (writes hung)\n"
        "/32         check 32-bit reads too (16 sectors at a time)\n"
        "/R:rr=vv    after the level is set, write hex value vv to chip register rr\n"
        "            (cmd, umc, 2015pl and winbond only; up to 8 of them)\n"
        "/LOG:f      append the report to file f\n"
        "/? or /H    this text. Options without pio start the interactive mode with them\n\n"
        "The setting lasts until the next reset or power cycle. Nothing is written to\n"
        "a disk. Don't use it with the card's own DOS driver loaded.\n\n"
        "ERRORLEVEL: 0 set and checked, 1 no controller found, 2 the drive check\n"
        "failed at this level, 3 any other error.\n");
}
static void usage_pio(void) { usage_text(0); }

/* VLBPIO's exit codes: 0 ok, 1 no controller found, 2 the drive check
 * failed, 3 any other error. log_close's 5 (the log couldn't be written)
 * becomes 3. */
#define VX_NOCARD 1
#define VX_CHECK  2
#define VX_ERROR  3
static int vx_end(int rc)
{
    rc = log_end(rc);
    return rc == 5 ? VX_ERROR : rc;
}

/* VLBPIO= holds the primary channel's level. With /P:2 only the SiS byte
 * matters (it holds both channels' wait states): it is stored with the
 * primary's level as it was known, else 0. */
static void save_env(const char *name, int pio)
{
    if (!g_sec) vp_save(name, pio);
    else if (!strcmp(name, "sis")) vp_save(name, vp_for("sis") ? vp_level : vb_level >= 0 ? vb_level : 0);
    else out_kv("Stored", "no: VLBPIO= holds the primary channel's level only");
}

/* The drives' transfer mode, then the controller (c 0: the drives only),
 * with what was done to prefetch, posted writes and IORDY. 'brief' leaves
 * the readout after the change out. Returns 0 if the chip wasn't set. */
static int set_level(const struct ctl *c, const char *name, int pio, int brief)
{
    int set_ok;
    drives_set(pio);
    if (!c) return 0;
    g_fifo_note[0] = 0;
    g_pf_done = g_pw_done = -1;
    g_iordy_done = -1;
    set_ok = apply(c, pio);
    if (set_ok && (opt_pf >= 0 || opt_pw >= 0)) {
        if (!g_fifo_note[0] && (pf_given || opt_pw >= 0))
            fifo_note("no prefetch or posted-write bit is known for this chip: nothing changed");
        if (g_fifo_note[0]) out_kv("Prefetch", "prefetch / posted writes: %s.", g_fifo_note);
        if (g_pf_done == 1 && !strcmp(name, "cmd"))
            out_kv("WARNING", "don't use read ahead under Windows (or any multitasking system) on the "
                "CMD640: hardware bugs in its read-ahead buffer can serve stale or misaligned "
                "sectors when writes or interrupts come in mid-read. Run VLBPIO with /PF:OFF "
                "before starting Windows.");
    }
    if (set_ok && g_iordy_done >= 0 && (opt_iordy >= 0 || g_sec))
        out_kv("IORDY", "%s: bit 1 of %s %s%s.", g_iordy_done ? "on" : "off", g_sec ? "8Dh/8Fh" : "89h/8Bh",
            g_iordy_done ? "clear" : "set", opt_iordy < 0 ? " (the default on the secondary: IORDY on there hung the PC on one card; /IORDY:ON turns it on)" : "");
    else if (set_ok && opt_iordy >= 0 && !(pr_630 && !strcmp(name, "promise")))
        out_kv("IORDY", "/IORDY is only used on winbond and the PDC20630: nothing changed.");
    if (set_ok) save_env(name, pio);
    if (set_ok) raw_writes(name);
    flush_all();
    if (set_ok && !brief) timing_now(name, "After");
    return set_ok;
}

/* After a failed check: the slowest setting, without prefetch and posted
 * writes, checked again (16-bit only). Returns the drives that still fail. */
static int go_slowest(const struct ctl *c, const char *name)
{
    if (opt_pf == 1) opt_pf = 0;
    if (opt_pw == 1) opt_pw = 0;
    out_blank(); out_level(0);
    out_info("The check failed: going back to the controller's slowest setting (level 0)%s.",
        g_pf_done == 1 || g_pw_done == 1 ? ", prefetch and posted writes off" : "");
    g_pf_done = g_pw_done = -1;
    g_fifo_note[0] = 0;
    g_chk32 = 0;
    flush_all();
    if (apply(c, 0)) save_env(name, 0);
    drives_set(0);
    return validate();
}

/* ------------------------------------------------------------------ */
/* Interactive mode: VLBPIO with no level on the command line          */
/* ------------------------------------------------------------------ */
/* A prompt answered with one of the keys in 'valid', or Esc */
static int ask(const char *prompt, const char *valid)
{
    int k;
    say("%s ", prompt);
    do k = get_key(); while (k != 27 && !strchr(valid, k));
    if (k == 13) say("\n");
    else if (k == 27) say("Esc\n");
    else say("%c\n", k);
    flush_all();
    return k;
}

/* The end of a page: Space (or Enter) goes on; returns 0 for Esc */
static int pause_key(void)
{
    int k;
    out_level(1);
    say("Press space to continue ");
    do k = get_key(); while (k != ' ' && k != 13 && k != 27);
    say("\n");
    return k != 27;
}

/* Yes or no: 1, 0, -1 = Enter (the default), -2 = Esc */
static int ask_yn(const char *what, const char *dflt)
{
    static char p[78];
    int k;
    sprintf(p, "  %s? (Y/N, Enter = %s)", what, dflt);
    k = ask(p, "YN\r");
    return k == 'Y' ? 1 : k == 'N' ? 0 : k == 13 ? -1 : -2;
}

/* The chips with a timing of its own per channel that VLBPIO can set (/P:2) */
static int two_chan(const char *name)
{
    return !strcmp(name, "2015pl") || !strcmp(name, "lion3") || !strcmp(name, "sis") || !strcmp(name, "umc")
        || !strcmp(name, "winbond") || (!strcmp(name, "qdi") && qdi_6580);
}

static void pick_chan(int sec)
{
    g_sec = sec;
    CHN = &chans[sec];
}

/* The channel picked can be set: turns the secondary on where VLBPIO knows
 * how. Returns 0 and says why when it can't. */
static int chan_ready(const char *name, char *why)
{
    if ((g_sec && !strcmp(name, "2015pl") && !pl_sec_on(why)) || !chan_ok(name, g_sec, why)
        || (g_sec && !strcmp(name, "lion3") && !lion_sec_on(why))) return 0;
    if (g_sec && !strcmp(name, "sis")) sis_sec_on();
    return 1;
}

/* The channel's setting in one line per drive, from the timing readout's
 * clock pairs; for the chips that have none, what the probe or VLBPIO
 * knows. The R key shows the whole readout. */
static void now_lines(const char *name)
{
    unsigned n, cyc;
    int d, est;
    const char *lb = "Current", *cw;
    static char t[2][72];
    if (!strcmp(name, "promise") && pr_ok) {
        out_kv(lb, "speed %u (master), %u (slave) of 0-7%s%s%s", pr_c3 & 7, (pr_c3 >> 3) & 7,
            pr_630 && (pr_c4 & 0x30) ? "; IORDY mode" : "",
            (pr_c4 & 0xC0) ? "; fast mode" : "", (pr_c2 & 0x40) ? "; max" : "");
        return;
    }
    if (!strcmp(name, "2015pl") && pl_ip) {
        unsigned char r0, r1;
        (void)IN(0x3F6); OUT(pl_ip, g_sec ? 2 : 0); (void)IN(0x3F6); r0 = IN(pl_dp);
        (void)IN(0x3F6); OUT(pl_ip, g_sec ? 3 : 1); (void)IN(0x3F6); r1 = IN(pl_dp);
        if (r0 & 0x20) out_kv(lb, "cycle %u clocks (%lu ns), IORDY %s", r1 + 3, ns_of(r1 + 3),
                              (r0 & 0x80) ? "on" : "off");
        else out_kv(lb, "the chip's slow default, about 29 clocks (%lu ns)", ns_of(29));
        return;
    }
    if (!strcmp(name, "sis407")) {
        out_kv(lb, "%s (the BIOS Setup's Normal, Medium or Fast)",
            sis407_r[2] == 0x63 ? "Fast" : sis407_r[2] == 0x67 ? "Medium" : "Normal");
        return;
    }
    if (!strcmp(name, "sis") && sis_kept) {
        out_kv(lb, "wait state %u of 0-7, as %s set it",
            (g_sec ? sis_tim >> 4 : sis_tim) & 7, sis_bios ? "the BIOS" : "VLBPIO");
        return;
    }
    tp_n = 0;
    out_muted = 1; timing_now(name, "Before"); out_muted = 0;
    for (d = 0; d < 2; d++) {
        t[d][0] = 0;
        for (n = 0; n < tp_n && (tp_drv[n] != d || tp_sec[n] != g_sec); n++) ;
        if (n >= tp_n) continue;
        cyc = cyc_of(name, tp_act[n], tp_rec[n], 0, &est, &cw);
        sprintf(t[d], "%u + %u clocks (%lu + %lu ns), cycle %s%lu ns%s", tp_act[n], tp_rec[n],
            ns_of(tp_act[n]), ns_of(tp_rec[n]), est ? "about " : "", ns_of(cyc),
            !strcmp(name, "opti") ? " + address setup" : "");
    }
    if (!t[0][0]) out_kv(lb, "not known: this chip can't be read back");
    else if (!t[1][0] || !strcmp(t[0], t[1])) out_kv(lb, "%s", t[0]);
    else { out_kv(lb, "0: %s", t[0]); out_more("1: %s", t[1]); }
}

/* What level p would set, worked out without touching the chip: active and
 * recovery, the cycle, the PIO mode it meets and what else is set, as text.
 * Returns the note that goes with the cycle, or 0. */
static char lr_ar[32], lr_cy[24], lr_mt[8], lr_ex[40];
static const char *level_row(const struct ctl *c, int p)
{
    static char why[400];
    unsigned a, r, su, cyc;
    int n, e;
    const char *cw = 0;
    pv_act = pv_rec = pv_cyc = 0; pv_est = 0; pv_x[0] = 0;
    if (c->set) {
        plan(c, p, &a, &r, why);
        su = setup_clk(c->name, p);
        cyc = cyc_of(c->name, a, r, su, &e, &cw);
        pv_est = e;
        if (su) sprintf(pv_x, "%u clk setup", su);
        else if (!strcmp(c->name, "via") && p == 5 && !pf_given && opt_pf == 1) strcpy(pv_x, "read ahead");
    } else {
        g_dry = 1; c->level(p, why); g_dry = 0;
        a = pv_act; r = pv_rec; cyc = pv_cyc;
    }
    if (a) sprintf(lr_ar, "%u + %u (%lu + %lu ns)", a, r, ns_of(a), ns_of(r)); else strcpy(lr_ar, "not known");
    strcpy(lr_mt, "?");
    if (cyc) {
        sprintf(lr_cy, "%s%u clk, %lu ns", pv_est ? "~" : "", cyc, ns_of(cyc));
        for (n = 4; n > 0 && cyc > clk(pio_t0[n]); n--) ;           /* slower than PIO 0 counts as PIO 0 */
        if ((unsigned long)cyc * tps < pio_t0[4] * 1000UL) strcpy(lr_mt, "RISK!");   /* under PIO 4's 120 ns */
        else sprintf(lr_mt, "PIO %d", n);
    } else strcpy(lr_cy, "not known");
    strcpy(lr_ex, pv_x);
    return cw;
}

/* Step 2: the six levels */
static void level_table(const struct ctl *c, const unsigned char *failed)
{
    static const char *asks[6] = { "slowest", "PIO 1", "PIO 2", "PIO 3", "PIO 4", "fastest" };
    static int shown = 0;
    FILE *lf = logf;
    int p, est = 0;
    const char *cw, *note = 0;
    if (shown++) logf = 0;                      /* once is enough for the log */
    out_blank();
    out_row("All times are adjusted for a %u.%u MHz VLB speed.%s\n\n", si_fsb10 / 10, si_fsb10 % 10,
        !two_chan(c->name) ? "" : g_sec ? " Secondary channel (170h)." : " Primary channel (1F0h).");
    out_row("Level  For      Active + recovery       Cycle            Meets  Also set\n");
    for (p = 0; p <= 5; p++) {
        cw = level_row(c, p);
        if (cw) note = cw;
        est |= pv_est;
        if (failed[p]) strcpy(lr_ex, "FAILED");
        out_row("  %d    %-7s  %-22s  %-15s  %-5s  %s\n", p, asks[p], lr_ar, lr_cy, lr_mt, lr_ex);
    }
    say("  Q    Quit without setting a speed\n");
    if (two_chan(c->name)) say("  C    Change to the %s\n", g_sec ? "primary channel (1F0h)" : "secondary channel (170h)");
    say("  R    Show the chip's full timing readout\n\n"
        "  Meets: the PIO mode whose cycle the setting reaches\n");
    if (note) out_info("%s.", note);
    if (est) say("  ~ = estimated from the times measured on real cards\n");
    out_blank();
    logf = lf;
}

/* Which extras a chip has: 0 none, 1 on by default, 2 off by default, 3
 * left as it is by default. one: one bit covers prefetch and posted
 * writes. */
struct extra { const char *name; unsigned char pf, pw, one; const char *note; };
static const struct extra extras[] = {
    { "via",     3, 0, 0, "Read ahead is left as it is at levels 0-4 and turned on at level 5." },
    { "via496",  3, 0, 0, "Read prefetch hasn't been tried on this chip." },
    { "qdi",     1, 0, 1, 0 },
    { "winbond", 2, 0, 1, "Prefetch gave trouble on this chip in tests." },
    { "holtek",  1, 1, 0, 0 },                      /* the HT-6560B: off, see ask_extras */
    { "opti",    1, 3, 0, 0 },
    { "add2",    2, 0, 0, "Read ahead gave wrong data on this chip in tests with some CF cards." },
    { "adi2",    1, 0, 0, 0 },
    { "cmd",     1, 0, 0, "Read ahead has hardware bugs under Windows; 32-bit reads need it on." },
    { "sis",     3, 3, 0, "Prefetch gave trouble on this chip in tests." },
    { 0, 0, 0, 0, 0 }
};
static const char *ex_dflt(int st, int given, int val)
{
    if (given) return val ? "yes" : "no";
    return st == 1 ? "yes" : st == 2 ? "no" : "leave it as it is";
}

/* Step 3: the extras. Returns 0 if Esc was pressed. */
static int ask_extras(const char *name, int level, int atapi)
{
    static const struct extra none = { "", 0, 0, 0, 0 };
    const struct extra *e;
    int pf, pw, r;
    for (e = extras; e->name && strcmp(e->name, name); e++) ;
    if (!e->name) e = &none;
    pf = e->pf; pw = e->pw;
    if ((!strcmp(name, "qdi") && !qdi_6580) || (!strcmp(name, "sis") && g_sec)) pf = pw = 0;
    if (!strcmp(name, "holtek") && !ht_b) pw = 0;
    if (!strcmp(name, "holtek") && ht_b) pf = 2;
    if (!strcmp(name, "via") && level == 5) pf = 1;
    if (pf && atapi) {
        out_info("Prefetch isn't offered: an ATAPI drive is on the channel.");
        pf = 0;
        if (opt_pf == 1) opt_pf = -1;
    }
    if (pf) {
        if (e->note) out_info("%s", e->note);
        if (!strcmp(name, "holtek") && ht_b) out_info("Prefetch makes reads slower on the HT-6560B.");
        r = ask_yn(e->one ? "Read prefetch and posted writes" : "Read prefetch", ex_dflt(pf, pf_given, opt_pf));
        if (r == -2) return 0;
        if (r >= 0) { opt_pf = r; pf_given = 1; }
    }
    if (pw) {
        r = ask_yn(!strcmp(name, "holtek") ? "FIFO (posted writes)" : "Posted writes", ex_dflt(pw, opt_pw >= 0, opt_pw));
        if (r == -2) return 0;
        if (r >= 0) opt_pw = r;
    }
    if (!strcmp(name, "winbond")) {
        if (g_sec) out_info("IORDY on at the second connector hung the PC on one card.");
        r = ask_yn("IORDY", ex_dflt(g_sec ? 2 : 1, opt_iordy >= 0, opt_iordy));
        if (r == -2) return 0;
        if (r >= 0) opt_iordy = r;
    }
    return 1;
}

/* 32-bit reads, tried once the level has passed the check: says no and why,
 * or that they work and asks if they are wanted. The controller has no
 * setting for it: yes adds /32 to the command line, and the BIOS or driver
 * decides. Returns 1 yes, 0 no, -1 the drives no longer read 16-bit after
 * a failed try. */
static int ask_32(const char *name, int given)
{
    const char *lb = "32-bit";
    int d, r, n, any = 0;
    if (!cpu386()) { out_kv(lb, "no: it needs a 386"); return 0; }
    if (!strcmp(name, "add2")) { out_kv(lb, "no: the ADD2 has none"); return 0; }
    if (!strcmp(name, "cmd") && opt_pf != 1) { out_kv(lb, "no: the CMD 640 does it only with prefetch on"); return 0; }
    for (d = 0; d < 2; d++) {
        if (dr[d].kind != 1 || !dr[d].nsum) continue;
        any = 1;
        r = multi_check(d, 1, &n);
        if (!r) continue;
        if (r == 1) out_kv(lb, "no: %d of %d sectors read wrong on drive %d", n, dr[d].nsum, d);
        else out_kv(lb, r == 2 ? "no: a read command failed on drive %d" : "no: only 16 bits move at a time (drive %d)", d);
        for (d = 0; d < 2; d++)
            if (dr[d].kind == 1 && dr[d].nsum && multi_check(d, 0, &n)) return -1;
        return 0;
    }
    if (!any) return 0;
    r = given || !(g_sec && !strcmp(name, "winbond"));  /* it lost data there on one card */
    n = ask_yn("32-bit works. Do you want it", r ? "yes" : "no");
    if (n == -1) n = r;
    return n == 1;
}

/* The command line that sets the same again */
static void cmd_text(char *t, const char *name, int level, unsigned given10)
{
    int i;
    t += sprintf(t, "VLBPIO %d %s", level, name);
    if (g_sec) t += sprintf(t, " /P:2");
    if (given10) t += sprintf(t, " /BUS:%u", given10 / 10);
    if (pf_given && opt_pf >= 0) t += sprintf(t, " /PF:%s", opt_pf ? "ON" : "OFF");
    if (opt_pw >= 0) t += sprintf(t, " /PW:%s", opt_pw ? "ON" : "OFF");
    if (opt_iordy >= 0) t += sprintf(t, " /IORDY:%s", opt_iordy ? "ON" : "OFF");
    if (g_chk32) t += sprintf(t, " /32");
    for (i = 0; i < raw_n; i++) t += sprintf(t, " /R:%02X=%02X", raw_reg[i], raw_val[i]);
}

/* The last screen: what is set, its timing, where to read more and the
 * command that sets it again. The timing is level_row()'s, from before. */
static void done_text(int lv, int w32, const char *cl)
{
    static char s[120];
    char *q = s;
    q += sprintf(q, "level %d", lv);
    if (lr_ex[0] && strcmp(lr_ex, "read ahead")) q += sprintf(q, ", %s", lr_ex);
    if (g_pf_done >= 0) q += sprintf(q, ", prefetch %s", g_pf_done ? "on" : "off");
    if (g_pw_done >= 0) q += sprintf(q, ", posted writes %s", g_pw_done ? "on" : "off");
    if (g_iordy_done >= 0) q += sprintf(q, ", IORDY %s", g_iordy_done ? "on" : "off");
    if (w32) q += sprintf(q, ", 32-bit");
    out_blank(); out_level(1);
    out_kv("Settings", "%s", s);
    if (lr_mt[0] == '?') out_kv("Timing", "not known");
    else out_kv("Timing", "%s%s%s, %s", !strncmp(lr_ar, "not", 3) ? "" : lr_ar, !strncmp(lr_ar, "not", 3) ? "" : ", ", lr_cy, lr_mt);
    out_kv("More info", "VLBPIO.TXT");
    say("\nCommand line equivalent:\n %s\n", cl);
}

/* Steps 2-5. The system, controller and drives have been shown. Returns
 * VLBPIO's exit code. */
static int interactive(const struct ctl *c, const char *name, unsigned given10)
{
    static unsigned char failed[2][6];              /* per channel */
    static char cl[200], why[160];
    int pf0 = opt_pf, pg0 = pf_given, pw0 = opt_pw, io0 = opt_iordy, ck0 = g_chk32;
    int k, lv, bad, slow = 0;                       /* slow: the channels put back to level 0, 1 + 2 */

    now_lines(name);
    if (!pause_key()) k = 'Q';
    else for (;;) {
        opt_pf = pf0; pf_given = pg0; opt_pw = pw0; opt_iordy = io0; g_chk32 = 0;
        level_table(c, failed[g_sec]);
        k = ask("Select number 0-5 to set speed or Q to quit:", two_chan(name) ? "012345RQC" : "012345RQ");
        if (k == 'Q' || k == 27) break;
        if (k == 'R') {
            show_timing(name);
            if (!pause_key()) break;
            continue;
        }
        if (k == 'C') {
            out_blank(); out_level(1);
            pick_chan(!g_sec);
            if (!chan_ready(name, why)) {
                pick_chan(!g_sec);
                out_kv("Channel", "%s. Still on the %s channel.", why, g_sec ? "secondary" : "primary");
            } else {
                drives_before();
                now_lines(name);
            }
            if (!pause_key()) break;
            continue;
        }
        lv = k - '0';
        if (!ask_extras(name, lv, dr[0].kind == 2 || dr[1].kind == 2)) continue;
        cmd_text(cl, name, lv, given10);
        (void)level_row(c, lv);                     /* for done_text(): with the extras chosen */
        g_multi = 1;
        g_quiet = !verbose;
        out_muted = g_quiet;                        /* the result is what counts here; /V shows it all */
        bad = !set_level(c, name, lv, 1);
        out_muted = 0;
        out_level(1);
        if (bad && g_quiet) out_info("The controller didn't take level %d.", lv);
        if (!bad) {
            bad = validate();
            if (!bad) {
                k = ask_32(name, ck0);
                if (k > 0) strcat(cl, " /32");
                if (k < 0) {
                    bad = 1;
                }
            }
            if (!bad) {
                done_text(lv, k > 0, cl);
                return 0;
            }
            slow |= 1 << g_sec;
            out_muted = g_quiet;
            k = go_slowest(c, name);
            out_muted = 0;
            out_level(1);
            if (k) {
                out_info("Level %d FAILED, and so did the slowest setting: RESET THE MACHINE.", lv);
                return VX_CHECK;
            }
            out_info("Level %d FAILED. The slowest setting is back.", lv);
        }
        failed[g_sec][lv] = 1;
        if (!pause_key()) break;
    }
    out_blank(); out_level(0);
    if (slow) out_info("Left at the slowest setting: %s.", !two_chan(name) ? "level 0" : slow == 3 ? "both channels"
        : slow == 2 ? "the secondary channel" : "the primary channel");
    else out_info("Nothing changed.");
    return slow ? VX_CHECK : 0;
}

int main(int argc, char **argv)
{
    const char *want = 0, *det = 0, *logname = 0, *name = 0;
    const struct probe *found = 0;
    struct ctl *c = 0;
    int pio = -1, i, bad, drive_only = 0, set_ok = 0, no_card = 0, inter;
    unsigned bus10 = 0, given10;
    const char *chip = "Chip";
    union REGS rg;

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (*a == '/' || *a == '-') {
            a++;
            if (!stricmp(a, "?") || !stricmp(a, "H") || !stricmp(a, "HELP")) { usage_text(1); return 0; }
            else if (!stricmp(a, "V")) verbose = 1;
            else if (!strcmp(a, "32")) g_chk32 = 1;
            else if (!strnicmp(a, "P:", 2) && a[2] >= '0' && a[2] <= '3' && !a[3]) pick_chan(a[2] >= '2');  /* IDETEST's device numbers */
            else if (!strnicmp(a, "DETECT:", 7) && a[7]) det = a + 7;
            else if (!strnicmp(a, "BUS:", 4) && atoi(a + 4) >= 8 && atoi(a + 4) <= 66) bus10 = (unsigned)atoi(a + 4) * 10;
            else if (!strnicmp(a, "LOG:", 4) && a[4]) logname = a + 4;
            else if (!stricmp(a, "PF:ON")) { opt_pf = 1; pf_given = 1; }
            else if (!stricmp(a, "PF:OFF")) { opt_pf = 0; pf_given = 1; }
            else if (!stricmp(a, "PW:ON")) opt_pw = 1;
            else if (!stricmp(a, "PW:OFF")) opt_pw = 0;
            else if (!stricmp(a, "IORDY:ON")) opt_iordy = 1;
            else if (!stricmp(a, "IORDY:OFF")) opt_iordy = 0;
            else if (!strnicmp(a, "R:", 2) && strchr(a, '=') && raw_n < 8) {
                raw_reg[raw_n] = (unsigned char)strtoul(a + 2, 0, 16);
                raw_val[raw_n++] = (unsigned char)strtoul(strchr(a, '=') + 1, 0, 16);
            }
            else { usage_pio(); return VX_ERROR; }
        } else if (pio < 0) {
            if (!strnicmp(a, "PIO", 3)) a += 3;
            if (a[0] < '0' || a[0] > '5' || a[1]) { usage_pio(); return VX_ERROR; }
            pio = a[0] - '0';
        } else if (!want) want = a;
        else { usage_pio(); return VX_ERROR; }
    }
    inter = pio < 0;                            /* no level: ask for one */
    given10 = bus10;
    if (det && !strcmp(det, "?")) { usage_text(1); return 0; }
    if (det && want) {
        say("Give the controller once: %s or /DETECT:%s, not both.\n", want, det);
        return VX_ERROR;
    }
    if (det && strchr(det, ',')) {
        say("/DETECT takes one chip here: VLBPIO sets one controller.\n");
        return VX_ERROR;
    }
    if (want && !stricmp(want, "DRIVE")) { drive_only = 1; want = 0; }
    if (det) want = det;                        /* /DETECT:x is the controller's name, spelled as in IDETEST */
    if (want) {
        for (i = 0; ctls[i].name && stricmp(want, ctls[i].name); i++) ;
        if (!ctls[i].name) { say("No controller called %s\n\n", want); usage_pio(); return VX_ERROR; }
    }
    if (g_chk32 && !cpu386()) { say("/32 needs a 386\n"); return VX_ERROR; }
    if (logname && !(logf = fopen(logname, "a"))) { say("cannot open log file %s\n", logname); return VX_ERROR; }
    if (logname) log_name = logname;

    printf("VLBPIO %s: VL-bus IDE PIO speed setter\n", build_id());
    if (logf) {
        struct dosdate_t dd;
        struct dostime_t dt;
        static char args[160];
        _dos_getdate(&dd); _dos_gettime(&dt);
        args[0] = 0;
        for (i = 1; i < argc; i++)
            if (strlen(args) + strlen(argv[i]) + 2 < sizeof args) { if (args[0]) strcat(args, " "); strcat(args, argv[i]); }
        out_exec(args, "VLBPIO %s  %04u-%02u-%02u %02u:%02u:%02u", build_id(),
                 dd.year, dd.month, dd.day, dt.hour, dt.minute, dt.second);
        fflush(logf);
        log_check();
    }
    rg.x.ax = 0x1600;
    int86(0x2F, &rg, &rg);
    if (rg.h.al != 0x00 && rg.h.al != 0x80) {
        out_info("Windows is running: VLBPIO only works from plain DOS. Nothing changed.");
        return vx_end(VX_ERROR);
    }
    g_tight = bi_brief = inter;
    if (inter) {
        out_sect("System:");
        flush_all();
        out_muted = 1; bi_pit(1); sys_report(); bi_pit(0); out_muted = 0;
        out_level(1);
        out_kv("CPU", "%s", si_cpu);
    } else {
        g_pio = pio;
        out_sect("\nRequest:");
        out_kv_open("Level"); say("%d", pio);
        if (pio == 0) say(" (slowest)\n");
        else if (pio == 5) say(" (fastest)\n");
        else say(" (ATA PIO mode %d: %u ns cycle, %u ns active)\n", pio, pio_t0[pio], pio_t2[pio]);
    }

    /* bus clock */
    if (!drive_only) {
        const char *how = "given with /BUS";
        if (!bus10) {
            flush_all();
            if (!inter) { out_muted = 1; bi_pit(1); sys_report(); bi_pit(0); out_muted = 0; }
            bus10 = si_fsb10;
            how = "measured from the CPU clock";
            if (bus10 > 520) { bus10 /= 2; how = "half the measured CPU bus clock"; }
            if (bus10 < 140) { bus10 = 333; how = "ASSUMED: it couldn't be measured. Give it with /BUS:n"; }
        }
        si_fsb10 = bus10;                           /* the timing readout uses it */
        tps = 10000000UL / bus10;
        if (inter && how[0] == 'm')
            out_kv("Bus clock", "%u.%u MHz, %lu.%lu ns per clock", bus10 / 10, bus10 % 10,
                tps / 1000UL, (tps % 1000UL) / 100UL);
        else out_kv("Bus clock", "%u.%u MHz, %lu.%lu ns per clock (%s)", bus10 / 10, bus10 % 10,
            tps / 1000UL, (tps % 1000UL) / 100UL, how);
        if (inter) bi_vlbbios();                    /* the VLB Edition's setup and what POST did */
    }

    /* controller */
    if (!drive_only) {
        if (verbose) out_sect("\nDetection%s:", want ? "" : ", in the probes' order");
        flush_all();
        found = detect(want);
        if (inter) { out_level(1); chip = "Controller"; }     /* one more line of the System section */
        else out_sect("\nController:");
        if (!found && want && (found = forced_probe(want)) != 0) {
            name = found->name;
            out_kv(chip, "%s, as asked: its probe found nothing, so it is set without it (manual override)", found->chip);
            for (i = 0; ctls[i].name && strcmp(ctls[i].name, name); i++) ;
            if (ctls[i].name) { c = &ctls[i]; ctl_fix(c); }
        } else if (found) {
            name = found->name;
            out_kv(chip, "%s", exact_chip(found));
            if (g_detail[0] && (!inter || verbose)) out_kv("Evidence", "%s.\n", g_detail);
            for (i = 0; ctls[i].name && strcmp(ctls[i].name, name); i++) ;
            if (!strcmp(name, "winbond") && !wb_a)
                out_info("This W83759A is strapped into W83759 mode (ADV pin low): its timing comes "
                         "from the card's jumpers, so only the drives are set.");
            else if (ctls[i].name) { c = &ctls[i]; ctl_fix(c); }
            else out_info("VLBPIO has no setter for this chip: only the drives are set.");
        } else if (want) {
            out_kv(chip, "%s was asked for, but its probe found nothing, and it can't be set without "
                "it: the probe finds the card's port or which chip it is. Nothing changed.", want);
            return vx_end(VX_NOCARD);
        } else {
            out_kv(chip, "no software-configurable controller found");
            no_card = 1;
        }
        if (c) {
            static char why[160];
            if (!chan_ready(name, why)) {
                out_kv("Channel", "%s. Nothing changed.", why);
                return vx_end(VX_NOCARD);
            }
            if (g_sec) out_kv("Channel", "secondary (170h)");
        }
    } else {
        out_sect("\nController:");
        out_kv("Chip", "left alone (DRIVE)");
    }
    flush_all();
    if (inter && !c) {
        out_info(no_card ? "Nothing to set. For a card set with jumpers, VLBPIO n DRIVE sets the drives' PIO "
                           "mode n (0-4) and leaves the card alone."
                         : "Nothing to choose here. VLBPIO n sets the drives' PIO mode n (0-4).");
        return vx_end(VX_NOCARD);
    }

    drives_before();
    if (inter) return vx_end(interactive(c, name, given10));
    if (c) timing_now(name, "Before");

    if (opt_pf == 1 && (dr[0].kind == 2 || dr[1].kind == 2)) {
        out_blank(); out_level(0);
        out_info("Prefetch not turned on: an ATAPI drive is on the channel, and "
                 "drivers turn prefetch off for those. Prefetch is left as it is.");
        opt_pf = -1;
    }
    set_ok = set_level(c, name, pio, 0);
    if (!c && !dr[0].kind && !dr[1].kind) {
        out_blank(); out_level(0);
        out_info(g_sec ? "No controller to set and no drive on the secondary channel: nothing changed." : "No controller to set and no drive on the primary channel: nothing changed.");
        return vx_end(no_card ? VX_NOCARD : VX_ERROR);
    }

    bad = validate();
    if (!bad) return vx_end(no_card ? VX_NOCARD : 0);
    if (!c || !set_ok || pio == 0) {
        out_info("THE CHECK FAILED%s.", c && set_ok ? " at the slowest setting" : " and there is no controller setting to fall back to");
        return vx_end(VX_CHECK);
    }
    bad = go_slowest(c, name);
    timing_now(name, "After");
    out_info("Level %d FAILED the check. The slowest setting was put back and %s.", pio,
        bad ? "THE CHECK STILL FAILS: reset the machine" : "passes the check");
    return vx_end(VX_CHECK);
}
#endif /* VLBPIO_LIB */
