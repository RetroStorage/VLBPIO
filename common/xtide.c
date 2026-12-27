/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/* XT-IDE cards: see xtide.h. Included by probe.c (IN, OUT, INW, get_flags,
 * set_flags). 8086 code: the one 80186 instruction is written as bytes and
 * only runs on a CPU that has it. */
#ifndef NO_XTIDE
unsigned xt_base = 0;
int xt_mode = 0;
static int xt_ins = 0;                  /* the CPU has REP INSW (80186, V20 or later) */

unsigned xt_reg(unsigned b, unsigned n)
{
    if (b == xt_base && xt_mode == XT_HISPEED && (n & 1)) return b + (n ^ 9);
    return b + n;
}

unsigned xt_ctl(void) { return xt_base + (xt_mode == XT_HISPEED ? 7 : 0x0E); }

const char *xt_modename(void) { return xt_mode == XT_HISPEED ? "hi-speed mode" : "compatibility mode"; }

/* The low byte's read latches the high byte; the low byte's write sends
 * the word, so there the high byte goes first. */
unsigned xt_inw(unsigned b)
{
    unsigned lo;
    if (b != xt_base) return INW(b);
    lo = IN(b);
    return lo | ((unsigned)IN(b + (xt_mode == XT_HISPEED ? 1 : 8)) << 8);
}

void xt_outw(unsigned b, unsigned v)
{
    if (b != xt_base) { outpw(b, v); return; }
    OUT(b + (xt_mode == XT_HISPEED ? 1 : 8), v >> 8);
    OUT(b, v & 0xFF);
}

/* Hi-speed reads are word INs: the 8-bit bus splits each into the base, then
 * base + 1. A word OUT would send the low byte first, so writes are bytes. */
void xt_rep_insw(void far *p, unsigned port, unsigned n);
#pragma aux xt_rep_insw = "cld" 0xF3 0x6D parm [es di] [dx] [cx] modify [di cx];
void xt_loop_inw(void far *p, unsigned port, unsigned n);
#pragma aux xt_loop_inw = "cld" "L1: in ax,dx" "stosw" "loop L1" parm [es di] [dx] [cx] modify [ax di cx];
void xt_loop_inb8(void far *p, unsigned port, unsigned n);
#pragma aux xt_loop_inb8 = "cld" "L1: in al,dx" "stosb" "xor dl,8" "in al,dx" "stosb" "xor dl,8" "loop L1" \
    parm [es di] [dx] [cx] modify [ax di cx dx];
/* 'x': the high byte's port, base XOR 1 or 8 */
void xt_loop_outb(void far *p, unsigned port, unsigned n, unsigned char x);
#pragma aux xt_loop_outb = "push ds" "push es" "pop ds" "cld" "xor dl,bl" \
    "L1: lodsw" "xchg al,ah" "out dx,al" "xor dl,bl" "mov al,ah" "out dx,al" "xor dl,bl" "loop L1" "pop ds" \
    parm [es si] [dx] [cx] [bl] modify [ax si cx dx];
/* As IDETEST's ins_probe: INSB moves DI; an 8086/8088 runs 6Ch as a jump not taken. */
unsigned xt_ins_probe(void far *p, unsigned port);
#pragma aux xt_ins_probe = "cld" "xor ax,ax" 0x6C 0x90 parm [es di] [dx] value [di] modify [ax];

void xt_in16(void far *p, unsigned n)
{
    if (xt_mode != XT_HISPEED) xt_loop_inb8(p, xt_base, n);
    else if (xt_ins) xt_rep_insw(p, xt_base, n);
    else xt_loop_inw(p, xt_base, n);
}

void xt_out16(void far *p, unsigned n)
{
    xt_loop_outb(p, xt_base, n, (unsigned char)(xt_mode == XT_HISPEED ? 1 : 8));
}

/* Is register 3 at port p? Registers 2 and 4 are at the same place in both
 * modes; 2 is written after 3, so a floating bus can't echo the 5Ah. */
static int xt_try(unsigned base, unsigned p)
{
    OUT(base + 2, 0x55); OUT(base + 4, 0xAA);
    if (IN(base + 2) != 0x55 || IN(base + 4) != 0xAA) return 0;
    OUT(p, 0x5A); OUT(base + 2, 0x33);
    return IN(p) == 0x5A && IN(base + 2) == 0x33 && IN(base + 4) == 0xAA;
}

/* The registers are the drive's, not the card's: without a drive nothing
 * answers. They are written only at the base given, never searched for. In
 * the other mode the port tried is the control block's register 2, which
 * ATA leaves unused. A drive still busy gets a second. */
int xt_open(unsigned base)
{
    static unsigned char scratch[4];
    unsigned long t0;
    unsigned char st;
    int d, m;
    xt_ins = (get_flags() & 0xF000) != 0xF000 ||
             xt_ins_probe((void far *)scratch, 0x61) != FP_OFF((void far *)scratch);
    t0 = *(volatile unsigned long far *)MK_FP(0x40, 0x6C);
    do {
        for (d = 0; d < 2; d++) {
            OUT(base + 6, d ? 0xB0 : 0xA0);
            (void)IN(base + 6); (void)IN(base + 6); (void)IN(base + 6); (void)IN(base + 6);
            m = xt_try(base, base + 0x0A) ? XT_HISPEED : xt_try(base, base + 3) ? XT_COMPAT : 0;
            if (!m) continue;
            xt_base = base; xt_mode = m;
            st = IN(RG(base, 7));
            OUT(base + 2, 1); OUT(RG(base, 3), 1); OUT(base + 4, 0);
            OUT(base + 6, 0xA0);
            if (st != 0xFF && ((st ^ IN(xt_ctl())) & 0xC0) == 0) return m;
            xt_base = 0; xt_mode = 0;           /* registers, but not a drive's */
        }
    } while (*(volatile unsigned long far *)MK_FP(0x40, 0x6C) - t0 < 18);
    return 0;
}

/* xt_open() found nothing: what the card's ports read, so that a log shows
 * why. The registers are written as in xt_try(), at both modes' places. */
void xt_why(unsigned base)
{
    static unsigned char r[16];
    unsigned char c3, cA, c2, c4;
    int i, ff = 1;
    OUT(base + 6, 0xA0);
    for (i = 0; i < 4; i++) (void)IN(base + 6);
    for (i = 0; i < 16; i++) { r[i] = IN(base + i); if (r[i] != 0xFF) ff = 0; }
    OUT(base + 2, 0x55); OUT(base + 4, 0xAA); OUT(base + 3, 0x5A); OUT(base + 0x0A, 0xA5);
    c2 = IN(base + 2); c4 = IN(base + 4); c3 = IN(base + 3); cA = IN(base + 0x0A);
    OUT(base + 2, 1); OUT(base + 4, 0); OUT(base + 3, 1); OUT(base + 0x0A, 1);
    printf("Ports %03X-%03X read:", base, base + 15);
    for (i = 0; i < 16; i++) printf(" %02X", r[i]);
    printf("\nWritten and read back: %03X 55 %02X, %03X AA %02X, %03X 5A %02X, %03X A5 %02X\n",
           base + 2, c2, base + 4, c4, base + 3, c3, base + 10, cA);
    if (c2 == 0x55 && c4 == 0xAA && (c3 == 0x5A || cA == 0xA5))
        printf("The registers answer (%s), but the status at %03X and %03X\ndoesn't look like a drive's.\n",
               cA == 0xA5 ? "hi-speed mode" : "compatibility mode", base + 7, base + 14);
    else if (ff && c2 == 0xFF && c4 == 0xFF)
        printf("All FF: nothing is on these ports. Check the card's port switches.\n");
    else
        printf("Something reads there, but it doesn't hold what is written: no drive, a drive\n"
               "that is still busy, or another card on these ports.\n");
}
#endif
