/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/* A guess at the bus an IDE port sits on and at its clock, from how the ATA
 * status register answers, for the cards the probes don't know. Included by
 * jumpers.c. Needs <conio.h> (inp, outp), <dos.h>, <i86.h>, <stdio.h>.
 *
 * An I/O cycle starts on an edge of the bus clock. So a loop that reads the
 * register always takes a whole number of bus clocks, and a slightly longer
 * delay in the loop either costs nothing or costs one clock more. The loop
 * is timed with 56 delays, and bc_clock() finds the clock whose multiples
 * all the times are. Wait states and the chipset's own delays only change
 * how many clocks, not their length. ISA clocks are 80-275 ns (3.6-12.5
 * MHz: a 25 MHz bus over 6 is 4.17), VL-bus and PCI clocks 20-40 ns.
 *
 * Reading the status register is harmless: it only clears a pending
 * interrupt request. Memory refresh, where it holds the bus, makes the
 * clock look a few per cent slow. */

#define BC_N    56
#define BC_LOOP 2048
#define BC_NOPS 512                     /* the longest delay */

static unsigned bc_port = 0x1F7;        /* the status register; IDETEST sets its own channel's */
static unsigned char bc_code[BC_NOPS + 32];
static unsigned long bc_t[BC_N];        /* one round of the loop, in 0.01 ns */

/* Timer counts for n rounds of: IN AL,DX (or none), CLC (or none), the NOPs.
 * The loop is built here, so that the delay adds no jump of its own. The
 * timer is in mode 2. */
static unsigned bc_run(unsigned n, unsigned nops, int clc, int rd)
{
    unsigned char *p = bc_code;
    void (__far *f)(void) = (void (__far *)(void))(void __far *)bc_code;
    unsigned c0, c1, i, top;
    *p++ = 0x50; *p++ = 0x51; *p++ = 0x52;                  /* push ax, cx, dx */
    *p++ = 0xBA; *p++ = (unsigned char)bc_port; *p++ = (unsigned char)(bc_port >> 8);
    *p++ = 0xB9; *p++ = (unsigned char)n; *p++ = (unsigned char)(n >> 8);
    top = (unsigned)(p - bc_code);
    if (rd) *p++ = 0xEC;                                    /* in al,dx */
    if (clc) *p++ = 0xF8;                                   /* clc: 2 clocks on a 386, a NOP is 3 */
    for (i = 0; i < nops; i++) *p++ = 0x90;
    *p++ = 0x49;                                            /* dec cx */
    *p++ = 0x74; *p++ = 0x03;                               /* jz +3 */
    i = top - (unsigned)(p - bc_code) - 3;
    *p++ = 0xE9; *p++ = (unsigned char)i; *p++ = (unsigned char)(i >> 8);   /* jmp top */
    *p++ = 0x5A; *p++ = 0x59; *p++ = 0x58; *p++ = 0xCB;     /* pop dx, cx, ax; retf */
    _disable();
    outp(0x43, 0x00);
    c0 = inp(0x40); c0 |= (unsigned)inp(0x40) << 8;
    f();
    outp(0x43, 0x00);
    c1 = inp(0x40); c1 |= (unsigned)inp(0x40) << 8;
    _enable();
    return c0 - c1;                                         /* it counts down */
}

/* One round in 0.01 ns: a timer count is 838.10 ns. */
static unsigned long bc_round(unsigned nops, int clc, int rd)
{
    unsigned a = bc_run(BC_LOOP + 1, nops, clc, rd), b = bc_run(1, nops, clc, rd);
    return a > b ? (unsigned long)(a - b) * 41905UL / (BC_LOOP / 2) : 0;
}

/* How far the times lie from multiples of c, in thousandths of c on average:
 * 250 for a wrong clock. */
static unsigned bc_score(const unsigned long *t, int n, unsigned long c)
{
    unsigned long r, sum = 0;
    int i;
    for (i = 0; i < n; i++) {
        r = t[i] % c;
        if (r > c / 2) r = c - r;
        sum += r * 1000UL / c;
    }
    return (unsigned)(sum / n);
}

/* The clock the times in t[] are multiples of, in 0.01 ns, or 0: the best
 * score from 280 down to 18 ns. The times are then multiples of a half or a
 * third of that clock too, which may win by a hair, so the longest multiple
 * of the winner that also fits is taken. */
static unsigned long bc_clock(const unsigned long *t, int n)
{
    unsigned long c, m, top, bc = 0, lo = t[0], hi = t[0];
    unsigned s, best = 0xFFFF;
    int i, k;
    for (i = 1; i < n; i++) { if (t[i] < lo) lo = t[i]; if (t[i] > hi) hi = t[i]; }
    for (c = 28000; c >= 1800; c -= c / 1024 + 1)
        if ((s = bc_score(t, n, c)) < best) { best = s; bc = c; }
    if (best > 90) return 0;                                /* no clear winner */
    for (k = 6; k > 1; k--) {
        if (bc * k > 28000) continue;
        m = 0; best = 90;
        top = bc * k + bc * k / 256;
        for (c = bc * k - bc * k / 256; c <= top; c += c / 4096 + 1)
            if ((s = bc_score(t, n, c)) < best) { best = s; m = c; }
        if (m) { bc = m; break; }
    }
    if ((hi - lo) / 5 < bc / 2) return 0;                   /* under 2.5 clocks of delay tried */
    return bc;
}

/* The bus, as text for the controller column: "ISA about 8.3 MHz, registers
 * 1280 ns". Empty when nothing answers at the port. */
static void bus_guess(char *out)
{
    unsigned long nop, loop0, clk, reg, mhz10;
    unsigned step;
    int i;
    out[0] = 0;
    if (inp(bc_port) == 0xFF) { printf("  Bus: no drive answers at %03Xh, so no guess\n", bc_port); return; }
    printf("  Timing the ATA registers ...\n");
    fflush(stdout);
    _disable(); outp(0x43, 0x34); outp(0x40, 0); outp(0x40, 0); _enable();     /* mode 2, still 18.2 Hz */
    loop0 = bc_round(0, 0, 0);
    nop = bc_round(16, 0, 0);
    nop = nop > loop0 ? (nop - loop0) / 16 : 1;
    if (!nop) nop = 1;
    step = (unsigned)((2500UL + nop - 1) / nop);            /* at least 25 ns a step: 28 steps are 700 ns */
    if (step > BC_NOPS / (BC_N / 2)) step = BC_NOPS / (BC_N / 2);
    for (i = 0; i < BC_N; i++) bc_t[i] = bc_round(i / 2 * step, i & 1, 1);
    _disable(); outp(0x43, 0x36); outp(0x40, 0); outp(0x40, 0); _enable();     /* mode 3, as the BIOS has it */
    reg = bc_t[0] > loop0 ? (bc_t[0] - loop0 + 50) / 100 : 0;
    clk = bc_clock(bc_t, BC_N);
    mhz10 = clk ? (1000000UL + clk / 2) / clk : 0;          /* tenths of MHz */
#ifndef NO_XTIDE
    if (xt_base && (clk < 8000 || clk > 27500))             /* known to be ISA, whatever the times look like */
        sprintf(out, "ISA, registers %lu ns", reg);
    else
#endif
    if (clk >= 8000 && clk <= 27500)
        sprintf(out, "ISA about %lu.%lu MHz, registers %lu ns", mhz10 / 10, mhz10 % 10, reg);
    else if (reg >= 700)
        sprintf(out, "as slow as ISA, registers %lu ns", reg);
    else if (clk && clk < 8000)
        sprintf(out, "VLB or PCI about %lu MHz, registers %lu ns", (mhz10 + 5) / 10, reg);
    else
        sprintf(out, "faster than ISA, registers %lu ns", reg);
    printf("  Bus: %s\n", out);
}
