/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/*
 * sysinfo.c - IDETEST's "System:" section: CPU type, CPU clock, FSB,
 * cache sizes and memory speed. Included as source after biosinfo.c
 * (uses its BI_ macros) and after cpu386().
 *
 *   sys_report()   prints the section. The caller has timer channel 0 in
 *                  mode 2 (bi_pit(1)).
 *
 * How each line is found:
 *   CPU        8086/286 by FLAGS bits 12-15; 386 vs 486 by the AC flag
 *              (EFLAGS bit 18); CPUID when the ID flag (bit 21) toggles.
 *              FPU from the BIOS equipment word (INT 11h bit 1).
 *              Cyrix (and TI) chips, including the 486SLC/DLC family
 *              that fits 386 sockets, have no CPUID or have it switched
 *              off: they are told by a DIV that leaves the flags alone,
 *              then named from device ID register FEh (DIR0) behind
 *              ports 22h/23h. Early SLC/DLC chips have no DIR0.
 *   CPU clock  with a time-stamp counter (CPUID bit 4): RDTSC against the
 *              timer. Otherwise a "dec cx / jnz" loop, which takes 4
 *              clocks per turn on a 486 and 10 on a 386.
 *   FSB        CPU clock / multiplier. The multiplier comes from the CPUID
 *              model (DX2 = 2, DX4 = 3, Am5x86 = 4) or, failing that, is
 *              the smallest that brings the bus to 50 MHz or less.
 *   CPU cache  whether the CPU's own cache is on: CR0 bit 30 (CD, cache
 *              disable) and bit 29 (NW, no write-through), read with
 *              "mov eax, cr0". Only in real mode (SMSW's PE bit clear):
 *              under EMM386 or Windows the read faults or is emulated.
 *              On the VLB Edition of MR BIOS, also what setup asks for,
 *              from CMOS 1Ch: bit 6 the internal (L1) cache, bits 5 and 7
 *              both set the external (L2) cache. A 386 has no CD bit.
 *   Caches     a block of conventional memory is read one word per 16-byte
 *              cache line, again and again, for block sizes from 1 KB up.
 *              While the block fits a cache every read hits; one size up
 *              the time per read steps up. The first step is the CPU's
 *              cache (none on a 386). The motherboard's (L2) cache isn't
 *              reported: the BIOS doesn't leave its size anywhere a DOS
 *              program can read, and the measured step wasn't reliable.
 *   Memory     rep lodsd / rep stosd over the largest block: KB/s.
 */
static unsigned si_fsb10 = 0;           /* FSB in tenths of MHz, once sys_report() has measured it */
static char si_cpu[48] = "";              /* CPU, clock and L1 state in one line, for CSVs */
static unsigned si_l1kb = 0;            /* L1 cache size seen, 0 if none; for QUAKECPY's log */
static unsigned long si_rd_kbs = 0, si_wr_kbs = 0;     /* memory speed, the same */

#if defined(__WATCOMC__)

/* --- 386+ instructions, written as bytes: the build is 8086 code --- */
/* Toggle EFLAGS bit 18 (AC) or 21 (ID); returns the bits that changed,
 * shifted down 16. EFLAGS is put back. */
unsigned si_flag_ac(void);
#pragma aux si_flag_ac = \
    0x66 0x9C 0x66 0x58 0x66 0x8B 0xC8 0x66 0x35 0x00 0x00 0x04 0x00 \
    0x66 0x50 0x66 0x9D 0x66 0x9C 0x66 0x58 0x66 0x33 0xC1 0x66 0x51 \
    0x66 0x9D 0x66 0xC1 0xE8 0x10 value [ax] modify [cx];
unsigned si_flag_id(void);
#pragma aux si_flag_id = \
    0x66 0x9C 0x66 0x58 0x66 0x8B 0xC8 0x66 0x35 0x00 0x00 0x20 0x00 \
    0x66 0x50 0x66 0x9D 0x66 0x9C 0x66 0x58 0x66 0x33 0xC1 0x66 0x51 \
    0x66 0x9D 0x66 0xC1 0xE8 0x10 value [ax] modify [cx];
/* CPUID leaf 'leaf': eax, ebx, ecx, edx to out[0..3] */
void si_cpuid(unsigned leaf, unsigned long *out);
#pragma aux si_cpuid = \
    0x66 0x0F 0xB7 0xC0 0x0F 0xA2 0x66 0x89 0x05 0x66 0x89 0x5D 0x04 \
    0x66 0x89 0x4D 0x08 0x66 0x89 0x55 0x0C parm [ax] [di] modify [ax bx cx dx];
/* low 32 bits of the time-stamp counter */
unsigned long si_rdtsc(void);
#pragma aux si_rdtsc = 0x0F 0x31 0x66 0x8B 0xD0 0x66 0xC1 0xEA 0x10 value [dx ax];
/* smsw ax: bit 0 (PE) set in protected or virtual 8086 mode */
unsigned si_smsw(void);
#pragma aux si_smsw = 0x0F 0x01 0xE0 value [ax];
/* mov eax, cr0 / shr eax, 16: CR0's top word (CD is bit 14, NW bit 13).
 * Real mode only. */
unsigned si_cr0hi(void);
#pragma aux si_cr0hi = 0x0F 0x20 0xC0 0x66 0xC1 0xE8 0x10 value [ax];
/* dec cx / jnz, n turns (0 = 65536) */
void si_spin(unsigned n);
#pragma aux si_spin = 0x49 0x75 0xFD parm [cx] modify [cx];
/* read one word per 16 bytes from seg:0, 'lines' times (0 = 65536... use 1-4096) */
void si_walk16(unsigned seg, unsigned lines);
#pragma aux si_walk16 = \
    0x1E 0x8E 0xD8 0x33 0xF6 0x8B 0x04 0x83 0xC6 0x10 0x49 0x75 0xF8 0x1F \
    parm [ax] [cx] modify [ax si cx];
/* rep lodsd / rep stosd from seg:0, 'dwords' dwords */
void si_rd32(unsigned seg, unsigned dwords);
#pragma aux si_rd32 = 0x1E 0x8E 0xD8 0x33 0xF6 0xFC 0xF3 0x66 0xAD 0x1F \
    parm [ax] [cx] modify [ax si cx];
void si_wr32(unsigned seg, unsigned dwords);
#pragma aux si_wr32 = 0x06 0x8E 0xC0 0x33 0xFF 0xFC 0x66 0x33 0xC0 0xF3 0x66 0xAB 0x07 \
    parm [ax] [cx] modify [ax di cx];

/* Cyrix test: 5 / 2 leaves the flags as they were (02h after SAHF with
 * AH = 0) on a Cyrix CPU; Intel and AMD CPUs change them. */
unsigned char si_div_flags(void);
#pragma aux si_div_flags = "xor ax,ax" "sahf" "mov ax,5" "mov bl,2" "div bl" "lahf" "mov al,ah" \
    value [al] modify [ax bx];

/* Name and clock multiplier (in halves) for a Cyrix device ID (DIR0). */
static const char *si_cyrixname(unsigned char d, unsigned *mult2, int *socket386)
{
    static const char *lc[12] = { "Cx486SLC", "Cx486DLC", "Cx486SLC2", "Cx486DLC2", "Cx486SRx", "Cx486DRx",
                                  "Cx486SRx2", "Cx486DRx2", "Cx486SRu", "Cx486DRu", "Cx486SRu2", "Cx486DRu2" };
    *mult2 = 2; *socket386 = 0;
    if (d <= 0x0B) { *socket386 = 1; if (d & 2) *mult2 = 4; return lc[d]; }    /* the "2" chips are clock-doubled */
    switch (d) {
        case 0x10: return "Cx486S";
        case 0x11: *mult2 = 4; return "Cx486S2";
        case 0x12: return "Cx486Se";
        case 0x13: *mult2 = 4; return "Cx486S2e";
        case 0x1A: return "Cx486DX";
        case 0x1B: *mult2 = 4; return "Cx486DX2";
        case 0x1F: *mult2 = 6; return "Cx486DX4";
    }
    if (d >= 0x28 && d <= 0x2F) { *mult2 = 6; return "Cx5x86"; }
    if (d >= 0x30 && d <= 0x37) { *mult2 = 4; return "Cyrix 6x86"; }
    *socket386 = 1;
    return "Cx486SLC or DLC";           /* no device ID register on the early chips */
}

/* Timestamp in timer units (0.838 us): BIOS ticks and the latched count. */
static unsigned long si_now(void)
{
    unsigned char lo, hi, irr;
    unsigned long t;
    unsigned in_tick;
    BI_CLI();
    BI_OUT(0x43, 0x00);
    lo = BI_IN(0x40); hi = BI_IN(0x40);
    t = *(volatile unsigned long far *)MK_FP(0x40, 0x6C);
    BI_OUT(0x20, 0x0A);
    irr = BI_IN(0x20);
    BI_STI();
    in_tick = (unsigned)(0u - (((unsigned)hi << 8) | lo));
    if ((irr & 1) && in_tick < 0x8000u) t++;
    return (t << 16) + in_tick;
}

static void si_walk(unsigned seg, unsigned long bytes)
{
    while (bytes) {
        unsigned long c = bytes > 65536UL ? 65536UL : bytes;
        si_walk16(seg, (unsigned)(c / 16));
        seg += 0x1000;
        bytes -= c;
    }
}

/* Time per line read, in tenths of a ns, for a block of 'bytes'. */
static unsigned long si_line_time(unsigned seg, unsigned long bytes)
{
    unsigned passes = (unsigned)(2097152UL / bytes), i, r;
    unsigned long t0, d, best = 0xFFFFFFFFUL, lines;
    if (!passes) passes = 1;
    lines = bytes / 16 * passes;
    si_walk(seg, bytes);                            /* fill the cache */
    for (r = 0; r < 2; r++) {
        t0 = si_now();
        for (i = 0; i < passes; i++) si_walk(seg, bytes);
        d = si_now() - t0;
        if (d < best) best = d;
    }
    return best * 8381UL / lines;
}

/* Read (rep lodsd) or write (rep stosd) speed over a block of 'bytes', in
 * tenths of MB/s (MB = 1,048,576 bytes): about 4 MB moved in all. si_tier()
 * prints it in KB/s (KB = 1024 bytes), the unit of every speed in these tools. */
static unsigned si_speed(unsigned seg, unsigned long bytes, int wr)
{
    unsigned long passes = 4194304UL / bytes, p, t0 = 0, dt, left, c;
    unsigned s;
    if (!passes) passes = 1;
    for (p = 0; p <= passes; p++) {                 /* pass 0 warms the cache, untimed */
        if (p == 1) t0 = si_now();
        for (s = seg, left = bytes; left; left -= c, s += 0x1000) {
            c = left > 65536UL ? 65536UL : left;
            if (wr) si_wr32(s, (unsigned)(c / 4)); else si_rd32(s, (unsigned)(c / 4));
        }
    }
    dt = si_now() - t0;
    return (unsigned)(passes * (bytes / 1024) * 11652UL / (dt ? dt : 1));
}

/* "read x KB/s, write y KB/s" for a block of 'kbytes' KB */
static void si_tier(unsigned seg, unsigned kbytes, char *out)
{
    unsigned r = si_speed(seg, (unsigned long)kbytes * 1024UL, 0);
    unsigned w = si_speed(seg, (unsigned long)kbytes * 1024UL, 1);
    si_rd_kbs = (unsigned long)r * 1024UL / 10; si_wr_kbs = (unsigned long)w * 1024UL / 10;    /* the last call is main memory */
    sprintf(out, "read %lu KB/s, write %lu KB/s", si_rd_kbs, si_wr_kbs);
}

static const char *si_486name(const char *v, unsigned model)
{
    if (!strcmp(v, "GenuineIntel")) switch (model) {
        case 0: case 1: return "486DX";
        case 2: return "486SX";
        case 3: return "486DX2";
        case 4: return "486SL";
        case 5: return "486SX2";
        case 7: return "486DX2 (write-back)";
        case 8: return "486DX4";
    }
    if (!strcmp(v, "AuthenticAMD")) switch (model) {
        case 3: return "Am486DX2";
        case 7: return "Am486DX2 (write-back)";
        case 8: return "Am486DX4";
        case 9: return "Am486DX4 (write-back)";
        case 14: case 15: return "Am5x86";
    }
    if (!strcmp(v, "CyrixInstead")) switch (model) {
        case 4: return "MediaGX";
        case 9: return "Cx5x86";
    }
    if (!strcmp(v, "UMC UMC UMC ")) return model == 1 ? "U5D" : "U5S";
    return "486 class";
}

static void si_tenths(char *out, unsigned long x10)
{
    sprintf(out, "%lu.%lu", x10 / 10, x10 % 10);
}

static void sys_report(void)
{
    static const unsigned bus10[6] = { 160, 200, 250, 333, 400, 500 };
    unsigned long id[4], t0, dt, c0, khz = 0, mhz10, t[12], ns;
    unsigned kb[12], family = 0, model = 0, step = 0, seg = 0, maxp = 0, blocks, i, n = 0;
    unsigned mult2 = 2, s1 = 0, fsb10;
    int have_id = 0, tsc = 0, cls, fpu, guess = 0, approx = 0, cyrix = 0, cx386 = 0;
    unsigned char dir0 = 0xFF, dir1 = 0xFF;
    unsigned cxmult = 2;
    char vendor[13], name[40], a[16], speed[48];
    union REGS r;

    out_blank(); out_sect("System:");
    int86(0x11, &r, &r);
    fpu = (r.x.ax & 2) != 0;
    vendor[0] = 0;

    /* CPU type */
    if (!cpu386()) {
        out_kv("CPU", "8086/8088 or 286: the rest of this section needs a 386\n");
        strcpy(si_cpu, "8086/8088 or 286");
        return;
    }
    cls = si_flag_ac() ? 4 : 3;
    if (cls == 4 && si_flag_id()) {
        have_id = 1;
        si_cpuid(0, id);
        memcpy(vendor, &id[1], 4); memcpy(vendor + 4, &id[3], 4); memcpy(vendor + 8, &id[2], 4);
        vendor[12] = 0;
        if (id[0] >= 1) {
            si_cpuid(1, id);
            family = (unsigned)(id[0] >> 8) & 15; model = (unsigned)(id[0] >> 4) & 15; step = (unsigned)id[0] & 15;
            tsc = (id[3] & 0x10) != 0;
            if (family > 4) cls = family;
        }
    }
    if (!have_id && si_div_flags() == 0x02) {
        cyrix = 1;
        BI_CLI();
        BI_OUT(0x22, 0xFE); dir0 = BI_IN(0x23);
        BI_OUT(0x22, 0xFF); dir1 = BI_IN(0x23);
        BI_STI();
        strcpy(name, si_cyrixname(dir0, &cxmult, &cx386));
    }
    else if (cls == 3) strcpy(name, "386");
    else if (!have_id) strcpy(name, fpu ? "486DX (no CPUID)" : "486SX (no CPUID)");
    else if (cls == 4) strcpy(name, si_486name(vendor, model));
    else sprintf(name, "%s class", cls == 5 ? "Pentium" : "P6 or later");
    if (have_id)
        out_kv("CPU", "%s; %s family %u model %u stepping %u; FPU: %s\n",
                 name, vendor, family, model, step, fpu ? "Yes" : "No");
    else if (cyrix && !strcmp(name, "Cx486SLC or DLC"))
        out_kv("CPU", "%s (Cyrix or TI, no device ID register; fits a 386 socket); FPU: %s\n",
                 name, fpu ? "Yes" : "No");
    else if (cyrix)
        out_kv("CPU", "%s; Cyrix device ID %02Xh, revision %02Xh%s; FPU: %s\n", name, dir0, dir1,
                 cx386 ? "; fits a 386 socket" : "", fpu ? "Yes" : "No");
    else
        out_kv("CPU", "%s; FPU: %s\n", name, fpu ? "Yes" : "No");

    /* CPU clock */
    if (tsc) {
        t0 = si_now(); c0 = si_rdtsc();
        do { si_spin(2000); dt = si_now() - t0; } while (dt < 16384UL);
        c0 = si_rdtsc() - c0;
        while (c0 > 3500000UL) { c0 >>= 1; dt >>= 1; }
        khz = c0 * 1193UL / dt;
    } else {
        unsigned turns = cls == 3 ? 8 : 16, per = (cls == 3 && !cyrix) ? 10 : 4;
        unsigned long clocks = 65536UL * turns * per;
        si_spin(0);
        t0 = si_now();
        for (i = 0; i < turns; i++) si_spin(0);
        dt = si_now() - t0;
        khz = (clocks / 64) * 1193UL / (dt / 64 ? dt / 64 : 1);
        approx = cls == 3 || cyrix || !strcmp(vendor, "CyrixInstead");
    }
    mhz10 = (khz + 50) / 100;
    si_tenths(a, mhz10);
    sprintf(si_cpu, "%.30s, %s%s MHz", name, approx ? "about " : "", a);
    out_kv("CPU clock", "%s%s MHz (%s)\n", approx ? "about " : "", a,
             tsc ? "time-stamp counter" : (cls == 3 && !cyrix) ? "dec/jnz loop, 10 clocks per turn" : "dec/jnz loop, 4 clocks per turn");

    /* FSB: multiplier in halves (2 = x1) */
    if (cyrix) { mult2 = cxmult; guess = 1; }
    else if (cls == 5 && model == 3) mult2 = 5;   /* Pentium OverDrive for 486 sockets: x2.5 */
    else if (cls >= 5) {
        static const unsigned pbus[3] = { 500, 600, 667 };
        unsigned long best = 0xFFFFFFFFUL, e;
        unsigned m, k;
        guess = 1;
        for (m = 2; m <= 8; m++)
            for (k = 0; k < 3; k++) {
                unsigned long f = mhz10 * 2 / m;
                e = f > pbus[k] ? f - pbus[k] : pbus[k] - f;
                if (e < best) { best = e; mult2 = m; }
            }
    } else if (cls == 4) {
        int amd = !strcmp(vendor, "AuthenticAMD"), intel = !strcmp(vendor, "GenuineIntel");
        if ((intel || amd) && (model == 3 || model == 5 || model == 7)) mult2 = 4;
        else if ((intel || amd) && (model == 8 || model == 9)) mult2 = 6;
        else if (amd && model >= 14) mult2 = 8;
        else if (have_id && (intel || !strcmp(vendor, "UMC UMC UMC "))) mult2 = 2;
        else { guess = 1; for (mult2 = 2; mhz10 * 2 / mult2 > 520 && mult2 < 8; mult2 += 2) ; }
        if (mhz10 * 2 / mult2 > 520 || mhz10 * 2 / mult2 < 140) guess = 1;
    }
    fsb10 = (unsigned)(mhz10 * 2 / mult2);
    si_fsb10 = fsb10;
    if (cls < 5 || mult2 == 5 && model == 3)
        for (i = 0; i < 6; i++) {               /* snap to a standard 386/486 bus clock within 6% */
            unsigned d = fsb10 > bus10[i] ? fsb10 - bus10[i] : bus10[i] - fsb10;
            if ((unsigned long)d * 100 <= (unsigned long)bus10[i] * 6) { fsb10 = bus10[i]; break; }
        }
    si_fsb10 = fsb10;
    si_tenths(a, fsb10);
    if (mult2 == 2) out_kv("FSB", "%s MHz (the CPU runs at the bus clock%s)\n", a, guess ? ", probably" : "");
    else out_kv("FSB", "%s MHz (CPU clock / %u%s%s)\n", a, mult2 / 2, (mult2 & 1) ? ".5" : "", guess ? ", probably" : "");

    /* CPU cache: CR0 CD/NW, and setup's CMOS 1Ch on the VLB Edition */
    if (cls >= 4 || cyrix) {
        int cr0ok = !(si_smsw() & 1), cd = 0, nw = 0, setup;
        unsigned char c1c = 0;
        char st[48];
        bi_vlb_find();
        setup = bi_vlb_ed == 1;
        if (setup) {
            c1c = bi_cmos(0x1C);
            sprintf(st, "; setup: internal %s, external %s", (c1c & 0x40) ? "on" : "off",
                    (c1c & 0xA0) == 0xA0 ? "on" : "off");
        } else st[0] = 0;
        if (cr0ok) {
            unsigned hi = si_cr0hi();
            cd = (hi >> 14) & 1; nw = (hi >> 13) & 1;
            if (cd) strcat(si_cpu, ", L1 off");
            out_kv("CPU cache", "%s (CR0 CD %u, NW %u)%s\n", cd ? "off" : "on", cd, nw, st);
        } else
            out_kv("CPU cache", "not read (CR0 can't be read from virtual 8086 mode)%s\n", st);
        if (setup && cr0ok && (c1c & 0x40) && cd)
            out_info("Setup has the internal cache on, but the CPU's cache is off: POST left it off, "
                     "or a program loaded since turned it off.");
        else if (setup && cr0ok && !(c1c & 0x40) && !cd)
            out_info("Setup has the internal cache off, but the CPU's cache is on.");
    }

    /* caches and memory speed, on the largest free block of conventional memory */
    if (_dos_allocmem(0xFFFF, &seg)) maxp = seg;
    blocks = maxp / 0x1000;
    if (blocks > 8) blocks = 8;
    if (!blocks || _dos_allocmem(blocks * 0x1000, &seg)) {
        out_kv("Caches", "not tested (less than 64 KB of free memory)\n");
        return;
    }
    for (i = 1; i <= 256 && (unsigned long)i <= (unsigned long)blocks * 64; i *= 2) kb[n++] = i;
    if (blocks * 64 > kb[n - 1]) kb[n++] = blocks * 64;
    for (i = 0; i < n; i++) t[i] = si_line_time(seg, (unsigned long)kb[i] * 1024UL);
    for (i = 1; i < n; i++) {
        /* a step: 25% and at least 10 ns more than the size before */
        if (t[i] * 4 > t[i - 1] * 5 && t[i] > t[i - 1] + 100) {
            s1 = i;
            break;
        }
    }
    if (BI_VERBOSE) {
        out_kv_open("Line read");
        for (i = 0; i < n; i++) {
            ns = t[i];
            say(" %uK %lu.%lu", kb[i], ns / 10, ns % 10);
        }
        say(" ns per cache line\n");
    }
    /* The L1's speed is measured on a block half its size. The L2 isn't
     * reported (see the top of this file). */
    {
        unsigned c1 = s1 ? kb[s1 - 1] : 0, h;
        if (cls == 3 && !cyrix) {
            out_kv("L1 cache", "none (386)\n");
        } else if (cx386 && c1 > 8) {
            /* the 386-socket Cyrix chips have a 1 KB cache that is off until
             * the BIOS or a utility turns it on: a bigger first step is the L2 */
            out_kv("L1 cache", "not seen: the chip's own 1 KB cache looks switched off\n");
        } else if (c1) {
            si_l1kb = c1;
            h = c1 > 1 ? c1 / 2 : 1;
            si_tier(seg, h, speed);
            out_kv("L1 cache", "%u KB, in the CPU; %s\n", c1, speed);
        } else
            out_kv("L1 cache", "not seen: read times are flat up to %u KB (caches off?)\n", kb[n - 1]);
        si_tier(seg, blocks * 64, speed);
        out_kv("Memory", "%s (%u KB block)\n", speed, blocks * 64);
    }
    _dos_freemem(seg);
}

#else
static void sys_report(void)
{
    out_blank(); out_sect("System:");
    out_info("not available in this build (Open Watcom only)");
}
#endif
