/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/* XT-IDE cards: an 8-bit ISA card's ATA registers and data port. Included
 * by probe.c; IDETEST, which links probe.c as a second object, includes it
 * too. xtide.c has the code. A tool that doesn't want it defines NO_XTIDE.
 *
 *                               compatibility     hi-speed
 *   data, low and high byte     0, 8              0, 1
 *   registers 1, 3, 5, 7        1, 3, 5, 7        8, A, C, E
 *   registers 2, 4, 6           2, 4, 6           2, 4, 6
 *   alternate status / control  E                 7
 *
 * Compatibility is the Rev 1 card's map and J1/J2's setting of that name on
 * a Rev 4; hi-speed is the Rev 2 to Rev 4 map, and a Rev 1 with A0 and A3
 * swapped ("Chuck mod"). */
#ifdef NO_XTIDE
#define xt_base    0u
#define RG(b, n)   ((b) + (n))
#define xt_inw(b)  ((unsigned)INW(b))
#else
#define XT_COMPAT  1
#define XT_HISPEED 2
extern unsigned xt_base;                /* the card's base port, 0 = no card given */
extern int xt_mode;                     /* XT_COMPAT or XT_HISPEED */
unsigned xt_reg(unsigned b, unsigned n);        /* the port of ATA register n (0-7) at base b, on any card */
unsigned xt_ctl(void);                          /* the card's alternate status / device control port */
unsigned xt_inw(unsigned b);                    /* one word from the data port at base b, on any card */
void xt_outw(unsigned b, unsigned v);
void xt_in16(void far *p, unsigned n);          /* n words, the fastest way; the XT-IDE card only */
void xt_out16(void far *p, unsigned n);
int xt_open(unsigned base);                     /* finds the card's mode; 0 = nothing answers */
void xt_why(unsigned base);                     /* prints what the ports read, after xt_open() found nothing */
const char *xt_modename(void);
/* Any other card's port is worked out in line: a call here would show in the
 * command times. */
#define RG(b, n)   ((b) == xt_base ? xt_reg((b), (n)) : (b) + (n))
#endif
