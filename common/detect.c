/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/*
 * detect.c - VL-bus IDE controller detection, shared by IDETEST and
 * VLBPIO, included as source through probe.c (IDETEST links probe.c
 * built with PROBE_LIB as a second object).
 *
 * Holds the probes and their table, what they learned, the VLBPIO=
 * variable reader, the controller timing readout (show_timing) and
 * exact_chip(). Every probe re-implements a chip-detection sequence
 * recovered from the vendor's own DOS driver (see ../docs/CHIP-ID.md).
 *
 * The including file provides, before the #include:
 *   IN(), INW(), OUT(), CLI(), STI()   port I/O and interrupt macros
 *   say(), logonly(), flush_all()      output (screen and log)
 *   out_muted, verbose                 output switches
 *   cpu386(), rep_insd()               32-bit I/O (stubs without it)
 *   sys_report(), si_fsb10             ../common/sysinfo.c (bus clock)
 */

/* ~1us I/O delay: read of the POST port, as many drivers use port reads. */
static void io_delay(void) { (void)IN(0x80); (void)IN(0x80); }

#define V(args) do { if (verbose) { out_info_open(); say args; } } while (0)

/* What the probes learned, for the timing readout at the end */
static unsigned qdi_base = 0, cmd_base = 0, add2_base = 0, pl_ip = 0, pl_dp = 0, adi_base = 0;
static unsigned char adi_id = 0;
static unsigned char sis_tim = 0;       /* SiS: the setting byte VLBPIO wrote (VLBPIO=) */
static int sis_kept = 0;                /* set: sis_tim is valid */
static int sis_bios = 0;                /* set: sis_tim is the VLB Edition's (vb_sis), not VLBPIO's */
static int qdi_6580 = 0, pr_ok = 0, pr_630 = 0, ht_b = 0;
static unsigned char qdi_cfg = 0, cmd_rev = 0;
static unsigned char pr_c2 = 0, pr_c3 = 0, pr_c4 = 0;
static int safe_mode = 0;               /* /SAFE: primary and secondary channels only */

/* What VLBPIO set last: VLBPIO=<chip> <level> <byte, hex> in the
 * environment. VLBPIO writes it into COMMAND.COM's master environment, so
 * programs started after it get a copy, and every reboot (cold, reset
 * button or Ctrl-Alt-Del) clears it with the rest of the environment. The
 * byte is chip-specific (Holtek: timing byte, SiS: wait-state byte,
 * Promise: config 1F3h, UMC: timing byte, 2015PL: register 0, SiS 85C407:
 * port 104h) and 00 for the chips whose clock counts can be read back. */
static char vp_chip[12];
static int vp_level = -1, vp_loaded = 0;
static unsigned vp_byte = 0;
static int vp_for(const char *chip)
{
    if (!vp_loaded) {                   /* "<chip> <level> <hex byte>", parsed by hand: no sscanf */
        const char *e = getenv("VLBPIO");
        unsigned n = 0;
        vp_loaded = 1; vp_level = -1; vp_byte = 0;
        if (e) {
            while (*e == ' ') e++;
            while (*e && *e != ' ' && n < sizeof vp_chip - 1) vp_chip[n++] = *e++;
            vp_chip[n] = 0;
            while (*e == ' ') e++;
            if (n && *e >= '0' && *e <= '5' && (e[1] == ' ' || !e[1])) {
                vp_level = *e++ - '0';
                while (*e == ' ') e++;
                vp_byte = (unsigned)strtoul(e, 0, 16) & 0xFF;
            }
        }
    }
    return vp_level >= 0 && !stricmp(vp_chip, chip);
}

/* No VLBPIO= for the chip: on the VLB Edition of MR BIOS, the byte that
 * the BIOS's vlbide (BIOS/overlay/gen/vlbide.asm) wrote at POST, worked
 * out from the level in I13's table (biosinfo.c bi_vlb_post) the way
 * vlbide works it out, at the VL-bus clock the BIOS timed it for (I13's
 * "V5" table; 33 MHz in older builds: bi_vlb_mhz). Only for the SiS and Holtek chips,
 * whose timing can't be read back. */
static int vb_level = -1;               /* the BIOS's level, once a byte came from it */
static unsigned vb_clk(unsigned ns) { return (unsigned)(((unsigned long)ns * bi_vlb_mhz() + 999) / 1000); }

/* SiS VL-IDE (vlbide id 9): Set_Sis's wait-state byte, SisWs[level] in
 * the low nibble, the secondary's in the high nibble (7, the slowest,
 * unless the BIOS set the secondary too) */
static int vb_sis(unsigned char *b)
{
    static const unsigned char ws[6] = { 7, 4, 3, 2, 1, 0 };
    unsigned char bl, bh, bl2, bh2;
    if (!bi_vlb_post(9, &bl, &bh)) return 0;
    *b = (unsigned char)((bi_vlb_post2(9, &bl2, &bh2) ? ws[bl2] << 4 : 0x70) | ws[bl]);
    vb_level = bl;
    return 1;
}

/* Holtek HT-6560 (vlbide id 7): Set_Holtek. Plan's active and recovery
 * clocks for the level within the 6560B's ranges (2-15, 2-16) or the
 * 6560A's (2-15, 4-17); byte = recovery << 4 | active, so 16 and 17 wrap
 * to 0 and 1, as the chip takes them. */
static int vb_holtek(int b, unsigned char *t)
{
    static const unsigned cyc[5] = { 600, 383, 240, 180, 120 };
    static const unsigned char act[5] = { 165, 125, 100, 80, 70 }, rec[5] = { 0, 0, 0, 70, 25 };
    unsigned amin = 2, amax = 15, rmin = b ? 2 : 4, rmax = b ? 16 : 17, a, r, cy;
    unsigned char bl, bh;
    if (!bi_vlb_post(7, &bl, &bh)) return 0;
    if (bl == 0) { a = amax; r = rmax; }
    else if (bl == 5) { a = amin; r = rmin; }
    else {
        a = vb_clk(act[bl]); r = vb_clk(rec[bl]); cy = vb_clk(cyc[bl]);
        if (r < 1) r = 1;
        if (cy > a && r < cy - a) r = cy - a;       /* active + recovery fill the cycle */
        if (a < amin) a = amin;
        if (r < rmin) r = rmin;
        if (r > rmax) { a += r - rmax; r = rmax; }  /* too much recovery: move it to active */
        if (a > amax) a = amax;
    }
    *t = (unsigned char)(((r & 15) << 4) | (a & 15));
    vb_level = bl;
    return 1;
}

/* ------------------------------------------------------------------ */
/* Probes                                                              */
/* ------------------------------------------------------------------ */
typedef int (*probe_fn)(char *detail);

/* QD6500 / QD6580: config register at base+1, base 30h or B0h (R). */
static int probe_qdi(char *detail)
{
    static const unsigned ports[2] = { 0x31, 0xB1 };
    int i;
    for (i = 0; i < 2; i++) {
        unsigned char v = IN(ports[i]);
        unsigned char id = v & 0xF0;
        V(("port %03Xh = %02Xh\n", ports[i], v));
        /* Both drivers also need bit 1 to match the base (set = B0h). */
        if ((id == 0xC0 || id == 0xA0 || id == 0x50) && !(v & 2) == (ports[i] == 0x31)) {
            if (id == 0xC0)     /* the QD6500 driver tests bit 3 (disabled) and bit 2 (bus speed) */
                sprintf(detail, "%02Xh=%02Xh: QD6500 at base %02Xh, IDE %s, VLB %s 33 MHz%s", ports[i], v, ports[i] - 1,
                        (v & 1) ? "1F0h" : "170h", (v & 4) ? "<=" : ">",
                        (v & 8) ? ", DISABLED" : "");
            else                /* the QD6580 driver tests neither */
                sprintf(detail, "%02Xh=%02Xh: QD6580 at base %02Xh", ports[i], v, ports[i] - 1);
            qdi_base = ports[i] - 1; qdi_6580 = (id != 0xC0); qdi_cfg = v;
            return 1;
        }
    }
    return 0;
}

/* Appian ADI/2 = Adaptec AIC-25VL01 = Cirrus CL-PD7220, and AIC-25PC10 in
 * VL-bus mode: ID echo, as the vendor's driver does it (X).
 * Each chip has three ports: ID at base, index at base+4, data at base+8,
 * with base 0B4h (standard), 034h (alternate) or 0AD4h (rev B silicon).
 * The driver writes 30h, 31h ... 3Bh to the ID port; the chip's ID is the
 * value that reads back while the next value does not (a plain latch
 * echoes both). ADI/2 IDs are 30h-33h (jumpers); the driver treats 38h or
 * higher as a 25PC10. Base 34h is skipped when 35h only aliases the PIC.
 * Then, like the driver's register accessor, the ID is written to
 * the ID port and registers 13 (revision) and 1 (configuration) are read.
 * Only reads after the echo; the ID port's old value is written back. */
static int probe_adi2(char *detail)
{
    static const unsigned bases[3] = { 0xAD4, 0x34, 0xB4 };
    unsigned i;
    for (i = 0; i < 3; i++) {
        unsigned port = bases[i];
        unsigned char save, v, r, id = 0, rev, cfg;
        int found = 0;
        if (port == 0x34 && IN(0x35) == IN(0x21) && IN(0xB5) == IN(0xA1)) {
            V(("base 34h skipped: 35h aliases the PIC\n"));
            continue;
        }
        save = IN(port);
        for (v = 0x30; v <= 0x3B; v++) {
            OUT(port, v); io_delay();
            r = IN(port);
            if (r != v) continue;
            OUT(port, (unsigned char)(v + 1)); io_delay();
            r = IN(port);
            if (r == (unsigned char)(v + 1)) { V(("base %03Xh: plain latch (echoes %02Xh and %02Xh)\n", port, v, v + 1)); break; }
            id = v; found = 1;
            break;
        }
        if (!found) {
            OUT(port, save); io_delay();
            V(("base %03Xh: no ID echo\n", port));
            continue;
        }
        OUT(port, id); io_delay();
        OUT(port + 4, 0x0D); io_delay(); rev = IN(port + 8);
        OUT(port + 4, 0x01); io_delay(); cfg = IN(port + 8);
        OUT(port, save); io_delay();
        adi_base = port; adi_id = id;
        V(("base %03Xh: ID %02Xh, register 13 (revision) %02Xh, register 1 (config) %02Xh\n", port, id, rev, cfg));
        sprintf(detail, "ID %02Xh echo at %03Xh; reg13=%02Xh (rev), reg1=%02Xh%s%s",
                id, port, rev, cfg, id >= 0x38 ? ", 25PC10" : "",
                (cfg & 1) ? "" : ", disabled");
        return 1;
    }
    return 0;
}

/* OPTi 82C611 / 82C611A: config mode via IDE task-file ports (I). */
static int probe_opti(char *detail)
{
    unsigned char r, r2, h, save2 = IN(0x1F2), save3 = IN(0x1F3);
    /* With nothing on the ports, a read right after a write can return the
     * byte just written (the bus holds it). So 1F3h must still read C0h
     * after another value has been written to 1F2h, and the config-mode
     * read must not be the 03h just written, nor 1F3h after leaving config
     * mode anything but C0h. On Douglar's UM82C418 card with no drive, the
     * config-mode read returns the 03h just written. */
    OUT(0x1F3, 0xC0); io_delay();
    OUT(0x1F2, 0x3C); io_delay();
    h = IN(0x1F3);
    if (h != 0xC0) {
        V(("1F3h reads %02Xh after C0h was written and then 3Ch to 1F2h - no IDE task file\n", h));
        OUT(0x1F2, save2); OUT(0x1F3, save3); return 0;
    }
    CLI();
    (void)INW(0x1F1); (void)INW(0x1F1);
    OUT(0x1F2, 0x03);             /* enter config mode */
    r = IN(0x1F3);
    OUT(0x1F2, 0x83);             /* leave config mode */
    STI();
    io_delay();
    r2 = IN(0x1F3);
    OUT(0x1F2, save2); OUT(0x1F3, save3);
    V(("config-mode read of 1F3h = %02Xh, after leaving config mode %02Xh\n", r, r2));
    if (r == 0xC0) return 0;
    if (r == 0x03 || r2 != 0xC0) {
        V(("not OPTi: %s\n", r == 0x03 ? "the read gave back the 03h just written to 1F2h"
                                       : "1F3h didn't read C0h again after config mode"));
        return 0;
    }
    sprintf(detail, "config-mode read of %03Xh=%02Xh (not C0h)", 0x1F3, r);
    return 1;
}

/* SiS VL-IDE: unlock with four 1F2h reads, F3h -> D3h echo (I). */
/* The drivers' own probe, and nothing more: one unlock, a setting written
 * to 1F2h, one read back. Bit 5 reads back clear, so F3h reads D3h.
 * The F3h is a handshake, not a setting: the vendor's 85C611 and 85C601
 * drivers write F3h, check for D3h, read once
 * more, and only then write the wait state and the other setting bytes.
 * The timing can't be read. If VLBPIO set it since power-on, it left the
 * byte in the VLBPIO environment variable, and the readout shows that.
 * In Douglar's run (S601-CF4) a probe run after VLBPIO left the
 * 83C601 slower (684 instead of 412 ns per word) at the same level. So
 * when VLBPIO's byte is known, the probe finishes the driver's sequence
 * with it, as VLBPIO writes it, and puts the third and fourth bytes back
 * as the chip reads them. Without VLBPIO's byte, on the VLB Edition of
 * MR BIOS, the byte the BIOS wrote at POST is used the same way (vb_sis).
 * With neither, a read of 1F7h ends the sequence before 1F2h is put back:
 * else the chip takes the old sector count as byte 1, the wait states, and
 * the next handshake (sis_sec_on) starts in the middle of this one. Seen in
 * 86Box; that a read ends it on the real chip isn't confirmed. */
static int probe_sis(char *detail)
{
    /* rd[]: every 1F2h read after the handshake, in order, for /V: the
     * chip answers these itself, and they may tell the 83C601 from the
     * 83C611 (their drivers write different sequences: 611 B5h and two
     * more bytes, 601 F5h and no more) */
    unsigned char r, v, s2 = IN(0x1F2), rd[8];
    int i, nrd = 0;
    sis_kept = vp_for("sis");
    sis_tim = sis_kept ? (unsigned char)vp_byte : 0;
    sis_bios = !sis_kept && vb_sis(&sis_tim);
    if (sis_bios) sis_kept = 1;
    CLI();                             /* back to back, as the drivers do: no */
    (void)IN(0x1F3);                   /* other I/O cycles in between */
    for (i = 0; i < 4; i++) (void)IN(0x1F2);
    OUT(0x1F2, 0xF3);
    r = IN(0x1F2);
    if (r == 0xD3) rd[nrd++] = IN(0x1F2);          /* the drivers' one read before byte 1 */
    if (r == 0xD3 && sis_kept) {
        OUT(0x1F2, sis_tim);                           /* 1. the wait states */
        rd[nrd++] = IN(0x1F2); rd[nrd++] = IN(0x1F2);
        OUT(0x1F2, 0xB5);                              /* 2. */
        rd[nrd++] = IN(0x1F2); rd[nrd++] = v = IN(0x1F2);
        OUT(0x1F2, v);                                 /* 3. PIO 3, post-write, prefetch: as read */
        rd[nrd++] = IN(0x1F2); rd[nrd++] = IN(0x1F2); rd[nrd++] = v = IN(0x1F2);
        OUT(0x1F2, v);                                 /* 4. as read */
    }
    if (r == 0xD3 && !sis_kept) (void)IN(0x1F7);   /* no setting known: end the sequence */
    STI();
    OUT(0x1F2, s2);
    V(("1F2h after the unlock and F3h written = %02Xh\n", r));
    if (nrd == 1) V(("1F2h read once more = %02Xh (no setting known: nothing more written)\n", rd[0]));
    if (nrd == 8)
        V(("1F2h reads in the sequence: %02Xh | byte 1 | %02Xh %02Xh | B5h | %02Xh %02Xh | byte 3 | %02Xh %02Xh %02Xh | byte 4\n",
           rd[0], rd[1], rd[2], rd[3], rd[4], rd[5], rd[6], rd[7]));
    if (r == 0xD3 && sis_kept) V(("%s setting byte %02Xh written again, as VLBPIO writes it\n", sis_bios ? "The BIOS's" : "VLBPIO's", sis_tim));
    if (r == 0xD3) {
        sprintf(detail, "after the unlock, 1F2h reads D3h when F3h is written");
        return 1;
    }
    return 0;
}

/* Promise PDC20230C and PDC20630 (I). From the vendor's DOS driver and
 * Petr Soucek's PDC20230C/20630 pages (ryston.cz/petr/vlb, 2000):
 *  1. Config-mode unlock, exactly as the driver does it: in 1F5h, set 1F2h
 *     bit 7, then (cli) 1F2h, 3F6h x2, 1F2h x3 reads, with no other I/O
 *     cycle in between (the driver only uses jmp $+2 as a delay). Bit 7 of
 *     the last 1F2h read is clear on a PDC20230C or PDC20630, which are
 *     now in config mode; the first read must still show bit 7 set, or the
 *     write didn't take. Reading 1F5h leaves config mode.
 *  2. PDC20630 only, as the driver does it: in config mode set 1F4h
 *     bit 3 and leave config mode; that enables an index/data pair at
 *     1F8h/1F9h, and a read of 1F8h returns the index in bits 0-2. Then
 *     unlock again, clear bit 3, leave, and put back 1F4h and 1F2h bit 7.
 * The PDC20230B (jumpers only, no config mode) isn't tested: the check
 * Linux and the vendor's driver describe (55h to 1F2h, third of three reads
 * 00h) didn't work on Douglar's card.
 * The task file is restored. /V prints every raw value. */
static unsigned char pr_trace[6];

static int promise_unlock(void)
{
    unsigned char r2;
    pr_trace[0] = IN(0x1F5);
    r2 = IN(0x1F2);
    OUT(0x1F2, r2 | 0x80);
    CLI();
    pr_trace[1] = IN(0x1F2);
    (void)IN(0x3F6);
    (void)IN(0x3F6);
    pr_trace[2] = IN(0x1F2);
    pr_trace[3] = IN(0x1F2);
    pr_trace[4] = IN(0x1F2);
    STI();
    pr_trace[5] = r2;
    /* The first read must still show the bit 7 just written (83h on
     * Douglar's PDC20230C, then 83h, 3Eh, 3Eh). A task file that didn't
     * take the write reads bit 7 clear throughout: VLBPIO run straight
     * after IDETEST on a PiC 1288A-125 card (PIC-CF1) took that for a
     * PDC20230C. */
    return (pr_trace[1] & 0x80) && !(pr_trace[4] & 0x80);
}

static int probe_promise(char *detail)
{
    unsigned char s2, s3, s4, st, c3 = 0, c4 = 0, i5 = 0, i2 = 0;
    int unlocked, is630 = 0;

    s2 = IN(0x1F2); s3 = IN(0x1F3); s4 = IN(0x1F4); st = IN(0x1F7);
    V(("before:   1F2h=%02Xh 1F3h=%02Xh 1F4h=%02Xh 1F7h=%02Xh\n", s2, s3, s4, st));

    /* 1. config-mode unlock */
    unlocked = promise_unlock();
    V(("unlock:   in 1F5h=%02Xh, in 1F2h=%02Xh, wrote %02Xh; 1F2h reads %02Xh, (3F6h x2),\n",
       pr_trace[0], pr_trace[5], (unsigned char)(pr_trace[5] | 0x80), pr_trace[1]));
    V(("          %02Xh %02Xh %02Xh -> %s\n", pr_trace[2], pr_trace[3], pr_trace[4],
       unlocked ? "bit 7 clear (config mode)"
       : !(pr_trace[1] & 0x80) ? "the write of bit 7 didn't read back (no match)"
       : "bit 7 set (no config mode)"));

    if (unlocked) {
        c3 = IN(0x1F3);
        c4 = IN(0x1F4);
        V(("config:   1F3h=%02Xh (master speed %u, slave speed %u) 1F4h=%02Xh\n",
           c3, c3 & 7, (c3 >> 3) & 7, c4));
        /* 2. 1F8h/1F9h pair (PDC20630), enabled from config mode */
        OUT(0x1F4, c4 | 0x08);
        (void)IN(0x1F5);                           /* leave config mode */
        OUT(0x1F8, 0x05); i5 = IN(0x1F8);
        OUT(0x1F8, 0x02); i2 = IN(0x1F8);
        is630 = (i5 & 7) == 5 && (i2 & 7) == 2 && i5 != 0xFF;
        V(("1F8h:     index 5 reads %02Xh, index 2 reads %02Xh -> %s\n",
           i5, i2, is630 ? "1F8h/1F9h present (PDC20630)" : "no 1F8h/1F9h"));
        if (promise_unlock()) {                    /* turn the pair off again */
            OUT(0x1F4, (unsigned char)(IN(0x1F4) & 0xF7));
            (void)IN(0x1F5);
        }
    } else
        OUT(0x1F2, pr_trace[4] & 0x7F);            /* bit 7 back off */

    OUT(0x1F4, s4); OUT(0x1F3, s3); OUT(0x1F2, s2);
    V(("after:    1F2h=%02Xh 1F3h=%02Xh 1F4h=%02Xh\n", IN(0x1F2), IN(0x1F3), IN(0x1F4)));

    if (unlocked) {
        pr_ok = 1; pr_c2 = pr_trace[4]; pr_c3 = c3; pr_c4 = c4; pr_630 = is630;
        sprintf(detail, "unlocked, 1F3h=%02Xh (master %u, slave %u), %s",
                c3, c3 & 7, (c3 >> 3) & 7,
                is630 ? "1F8h index echo: PDC20630" : "no 1F8h pair: PDC20230C");
        return 1;
    }
    return 0;
}

/* Lion3+: config window at 1F0h (index) / 1F1h (data) (I). */
static void lion_enter(void)
{
    CLI();
    (void)IN(0x1F3); (void)IN(0x1F2);
    (void)IN(0x3F6); (void)IN(0x3F6);
    (void)IN(0x1F2); (void)IN(0x1F2);
}
static void lion_exit(void) { (void)IN(0x1F5); STI(); }
static unsigned char lion_rd(unsigned char i) { OUT(0x1F0, i); return IN(0x1F1); }
static void lion_wr(unsigned char i, unsigned char v) { OUT(0x1F0, i); OUT(0x1F1, v); }

static int probe_lion3(char *detail)
{
    unsigned char r2, r3, r5, o2, o3;
    lion_enter();
    o2 = lion_rd(2); o3 = lion_rd(3);  /* the vendor's driver loads these with timing values: keep them */
    lion_wr(2, 0xAA);
    lion_wr(3, 0x55);
    r2 = lion_rd(2); r3 = lion_rd(3); r5 = lion_rd(5);
    if (r2 == 0xAA && r3 == 0x55) { lion_wr(2, o2); lion_wr(3, o3); }
    lion_exit();
    V(("reg2=%02X reg3=%02X reg5=%02X\n", r2, r3, r5));
    if (r2 == 0xAA && r3 == 0x55 && (r5 & 0xE0) == 0x60) {
        sprintf(detail, "reg5=%02Xh", r5);
        return 1;
    }
    return 0;
}

/* VIA VT83C461 (X), as VIA's DOS driver finds it:
 *    03h to F0B4h opens the config registers (index F0B8h, data F0BCh);
 *    register 07h, written with FFh, must read back 03h; the old value is
 *    put back and 04h to F0B4h closes them. The full 16-bit addresses keep
 *    the motherboard (slave PIC aliases at A0h-BFh) out of it; the driver
 *    itself uses B4h / B8h / BCh later, so the chip decodes 10 bits. */
static unsigned via461_b4 = 0;  /* set when the VT83C461 answers at F0B4h-F0BCh */
static int probe_via(char *detail)
{
    unsigned char old, v;
    unsigned i;
    OUT(0xF0B4, 0x03);
    OUT(0xF0B8, 0x07); old = IN(0xF0BC);
    OUT(0xF0BC, 0xFF); v = IN(0xF0BC);
    V(("03h to F0B4h; reg 07h at F0B8h/F0BCh: %02Xh, then %02Xh after FFh written\n", old, v));
    if (v != 0x03) return 0;           /* as the driver: no close when it isn't there */
    OUT(0xF0BC, old);
    if (verbose) {
        out_info_open(); say("regs 00h-0Fh:");
        for (i = 0; i < 16; i++) { OUT(0xF0B8, i); say(" %02X", IN(0xF0BC)); }
        say("\n");
    }
    OUT(0xF0B4, 0x04);
    via461_b4 = 1;
    sprintf(detail, "F0B4h=03h, reg07 reads 03h after FFh written (was %02Xh)", old);
    return 1;
}
/* VIA VT82C496G "Pluto" chipset, whose IDE controller is built in (X):
 * index A8h / data A9h, two E1h reads as delay, as VIA's DOS driver
 * does it: reg 00h upper nibble 7h or 9h, then
 * reg 71h bit 0 = IDE enabled. Also used on VIA's MIO V2 card. */
static unsigned char via_rd(unsigned char idx)
{
    OUT(0xA8, idx); (void)IN(0xE1); (void)IN(0xE1);
    return IN(0xA9);
}
static int probe_via496(char *detail)
{
    static const unsigned char regs[] = { 0x71, 0x90, 0x92, 0x93, 0x98, 0x9A };
    unsigned char r0 = via_rd(0x00), r71, idx = IN(0xA8);
    unsigned i;
    V(("reg00=%02Xh (index port A8h reads back %02Xh)\n", r0, idx));
    if (r0 == 0xFF && idx == 0xFF) { V(("A8h and A9h read FFh: nothing answers there\n")); return 0; }
    if (verbose) {                     /* the registers the vendor's driver goes on to use */
        out_info_open();
        for (i = 0; i < sizeof regs; i++) say("reg%02X=%02Xh ", regs[i], via_rd(regs[i]));
        say("\n");
    }
    if ((r0 & 0xF0) != 0x70 && (r0 & 0xF0) != 0x90) {
        V(("reg00 upper nibble is %Xh; the vendor's driver accepts only 7h or 9h\n", r0 >> 4));
        return 0;
    }
    r71 = via_rd(0x71);
    /* The driver also requires reg71 bit 0 (IDE enabled). A clear bit still
     * means the chip is there, so it counts as found, with a note. */
    sprintf(detail, "reg00=%02Xh (rev %Xh), reg71=%02Xh: %s", r0, r0 >> 4, r71,
            (r71 & 1) ? "IDE enabled" : "IDE disabled");
    return 1;
}

/* SiS 85C407, sold as the Micronics MIC491 (X): an ISA bus buffer and
 * peripheral controller that buffers the IDE signals on boards with the
 * SiS 85C461/471 chipset (Micronics MIC471/472). It has no ID register,
 * so the probe goes by its surroundings, as the Micronics GJX30G BIOS
 * (09-24-93) uses them:
 *  1. the chipset: registers 50h-5Ah behind index port 22h / data port 23h
 *     (the BIOS loads all eleven at 788Fh). Read only. They must not all
 *     read FFh or all read the same value;
 *  2. the 85C407's setup window: out 9Ch,7Fh opens ports 102h-106h, out
 *     9Ch,FFh closes it (BIOS E0DAh, E27Fh). The BIOS only writes there;
 *     this probe reads 102h-106h and calls it a match when 104h holds one
 *     of the BIOS's three IDE speed values (69h Normal, 67h Medium, 63h
 *     Fast). Whether the window reads back at all isn't known yet.
 * Step 1 alone is only a hint: other chipsets use 22h/23h too, and a SiS
 * board can carry a different IDE controller. Runs last. */
static unsigned char sis407_r[5];
static int probe_sis407(char *detail)
{
    unsigned char c[11], same = 1, ff = 1;
    unsigned i;
    for (i = 0; i < 11; i++) {
        CLI();
        OUT(0x22, 0x50 + i); io_delay(); c[i] = IN(0x23);
        STI();
        if (c[i] != 0xFF) ff = 0;
        if (c[i] != c[0]) same = 0;
    }
    if (verbose) {
        out_info_open(); say("chipset registers 50h-5Ah at 22h/23h:");
        for (i = 0; i < 11; i++) say(" %02X", c[i]);
        say("\n");
    }
    if (ff || same) { V(("no SiS-style chipset registers there\n")); return 0; }
    CLI();
    OUT(0x9C, 0x7F); io_delay();
    for (i = 0; i < 5; i++) { sis407_r[i] = IN(0x102 + i); io_delay(); }
    OUT(0x9C, 0xFF);
    STI();
    V(("setup window (out 9Ch,7Fh): 102h=%02Xh 103h=%02Xh 104h=%02Xh 105h=%02Xh 106h=%02Xh\n",
       sis407_r[0], sis407_r[1], sis407_r[2], sis407_r[3], sis407_r[4]));
    if (sis407_r[2] != 0x69 && sis407_r[2] != 0x67 && sis407_r[2] != 0x63) {
        V(("104h holds none of the BIOS's IDE speed values: a chipset answers at 22h/23h,\n"));
        V(("but the 85C407's window can't be confirmed (it may not read back)\n"));
        return 0;
    }
    sprintf(detail, "chipset regs 50h-5Ah at 22h/23h; window 102h=%02Xh, 104h=%02Xh (IDE %s, %s)",
            sis407_r[0], sis407_r[2], (sis407_r[0] & 1) ? "on" : "off",
            sis407_r[2] == 0x63 ? "Fast" : sis407_r[2] == 0x67 ? "Medium" : "Normal");
    return 1;
}

/* UMC UM8672F (X), as the vendor's driver does it. Two tries:
 *   first:  out 108h,5Ah (unlock); out 108h,D5h; in 109h; out 108h,D5h;
 *          ID A0h or A2h, then out 108h,A5h (lock). The driver puts long
 *          delays between the steps (loop 65536 times, out 80h, loop
 *          again); the probe uses the short io_delay() instead.
 *   second: out 108h,5Ah; 511 times out 108h,D5h / out 109h,D5h; then
 *          out 108h,D5h; in 109h; out 108h,A5h. Same ID test. */
static int probe_umc(char *detail)
{
    unsigned char id;
    unsigned n;
    CLI();
    OUT(0x108, 0x5A); io_delay();
    OUT(0x108, 0xD5); io_delay();
    id = IN(0x109);   io_delay();
    OUT(0x108, 0xD5);
    STI();
    V(("unlock 5Ah, reg D5h = %02Xh\n", id));
    if (id == 0xA0 || id == 0xA2) {
        io_delay(); OUT(0x108, 0xA5);
        sprintf(detail, "108h=5Ah, reg D5h = %02Xh (chip ID A0h/A2h), locked again with A5h", id);
        return 1;
    }
    io_delay(); OUT(0x108, 0xA5);
    CLI();
    OUT(0x108, 0x5A);
    for (n = 0; n < 511; n++) { OUT(0x108, 0xD5); OUT(0x109, 0xD5); }
    OUT(0x108, 0xD5); id = IN(0x109);
    OUT(0x108, 0xA5);
    STI();
    V(("second try (D5h written 511 times): reg D5h = %02Xh\n", id));
    if (id != 0xA0 && id != 0xA2) return 0;
    sprintf(detail, "108h=5Ah, reg D5h = %02Xh on the second try (chip ID A0h/A2h)", id);
    return 1;
}

/* Holtek HT-6560A / HT-6560B: 3E6h handshake (X). Both drivers do four
 * rounds of out 3E6h,0 / in 3E6h and differ only in what they accept:
 *   6560B driver: bits 0-5 not all set on rounds 1-3, all set on round 4
 *   6560A driver: non-zero on rounds 1-3, zero on round 4
 * What 3E6h reads back isn't the config byte. On a 6560B the old code wrote
 * the first read back as config, and the floppy controller stopped working
 * until a power cycle. Now a 6560B gets what the vendor's driver writes
 * (its defaults: config 3Ch, timing EFh), the way it writes it:
 * four reads of 3E6h, config to 3E6h, timing to 1F6h, a read of 1F7h.
 * Where VLBPIO= says prefetch is off, the config is 1Ch (6560A: 07h).
 * A 6560A, after the four rounds, takes the next 3E6h write as config and
 * the next 1F6h write as timing (as vlbide's probe has it). Writing the old
 * 3E6h value back made that the config (bit 0 clear would move the chip to
 * the secondary channel) and left the program's next drive select as the
 * timing. So a 6560A gets a whole set too: config 05h with the timing
 * VLBPIO or the BIOS left, else the 6560A driver's 07h with FFh (the
 * slowest), then the read of 1F7h. */
/* The chip's timing can't be read, and on a 6560B the probe has to write
 * one. So VLBPIO leaves the timing byte it set in its environment
 * variable (see vp_for), and the probe writes that one back instead of
 * the driver's default. Without it, on the VLB Edition of MR BIOS, the
 * byte the BIOS wrote at POST (vb_holtek). */
static unsigned char ht_tim = 0;        /* the timing byte VLBPIO left, or the BIOS's */
static int ht_kept = 0;                 /* set: ht_tim is valid */
static int ht_bios = 0;                 /* set: ht_tim is the VLB Edition's */
static unsigned char ht_cfg = 0;        /* the config byte last written; 0 = none */
/* The prefetch VLBPIO= says goes with that timing (" PF+", " PF-"), so the
 * probe doesn't turn it back on: 1, 0, or -1 if VLBPIO= doesn't say. */
static int ht_pf(void)
{
    const char *e = getenv("VLBPIO");
    if (!e || ht_bios || !ht_kept) return -1;
    return strstr(e, "PF+") ? 1 : strstr(e, "PF-") ? 0 : -1;
}
static int ht_saved(int b)
{
    ht_kept = vp_for("holtek");
    if (ht_kept) ht_tim = (unsigned char)vp_byte;
    else if (vb_holtek(b, &ht_tim)) ht_kept = ht_bios = 1;
    return ht_kept;
}

static int probe_holtek(char *detail)
{
    unsigned char v = IN(0x3E6), r[4];
    int i, a = 1, b = 1;
    V(("3E6h initial = %02Xh\n", v));
    if (v == 0xFF) return 0;
    for (i = 0; i < 4; i++) {
        OUT(0x3E6, 0); r[i] = IN(0x3E6);
        V(("  pass %d: %02Xh\n", i, r[i]));
    }
    for (i = 0; i < 3; i++) {
        if (((unsigned char)~r[i] & 0x3F) == 0) b = 0;
        if (r[i] == 0) a = 0;
    }
    if (((unsigned char)~r[3] & 0x3F) != 0) b = 0;
    if (r[3] != 0) a = 0;
    if (b && !a) {
        unsigned char t = ht_saved(1) ? ht_tim : 0xEF;
        ht_cfg = (unsigned char)(ht_pf() == 0 ? 0x1C : 0x3C);
        CLI();
        (void)IN(0x3E6); (void)IN(0x3E6); (void)IN(0x3E6); (void)IN(0x3E6);
        OUT(0x3E6, ht_cfg);
        OUT(0x1F6, t);
        (void)IN(0x1F7);
        STI();
        OUT(0x1F6, 0xA0);
        V(("HT-6560B: config %02Xh, timing %02Xh written (%s)\n", ht_cfg, t,
           ht_bios ? "the one the BIOS set at POST" : ht_kept ? "the one VLBPIO set" : "the vendor driver's default"));
    } else if (a) {
        int kept = ht_saved(0);
        unsigned char cfg = (unsigned char)(kept && ht_pf() != 0 ? 0x05 : 0x07), t = kept ? ht_tim : 0xFF;
        ht_cfg = cfg;
        CLI();
        OUT(0x3E6, cfg);
        OUT(0x1F6, t);
        (void)IN(0x1F7);
        STI();
        OUT(0x1F6, 0xA0);
        V(("HT-6560A: config %02Xh, timing %02Xh written (%s)\n", cfg, t,
           ht_bios ? "the one the BIOS set at POST" : kept ? "the one VLBPIO set" : "the 6560A driver's, the slowest"));
    } else
        OUT(0x3E6, v);                 /* neither: the old value back */
    ht_b = b;
    if (a || b)
        sprintf(detail, "3E6h answers %02Xh %02Xh %02Xh %02Xh: HT-6560%c%s",
                r[0], r[1], r[2], r[3], b ? 'B' : 'A',
                ht_bios ? "; the probe wrote the BIOS's timing back"
                       : ht_kept ? "; the probe wrote VLBPIO's timing back"
                                  : "; the probe wrote the vendor driver's default timing");
    return a || b;
}

/* CMD 640 on VL-bus: index base+8, data base+0Ch, base 170h or 70h (X). */
static int probe_cmd(char *detail)
{
    static const unsigned bases[2] = { 0x170, 0x70 };
    int i;
    for (i = 0; i < 2; i++) {
        unsigned b = bases[i];
        unsigned char v, t, old;
        OUT(b | 8, 0x50); v = IN(b | 0xC);
        V(("base %03Xh: reg50=%02Xh\n", b, v));
        /* CFR (50h) bit 5 says which port the chip sits at: 0 = 178h,
         * 1 = 78h (PCI0640B data sheet), as Linux's cmd640 checks it */
        if (v == 0xFF || v == 0x00 || ((v & 0x20) != 0) != (b == 0x70)) continue;
        OUT(b | 8, 0x5B); old = IN(b | 0xC);
        OUT(b | 8, 0x5B); OUT(b | 0xC, 0xBD);
        OUT(b | 8, 0x5B); t = IN(b | 0xC);
        OUT(b | 8, 0x5B); OUT(b | 0xC, old);  /* the driver writes 00h; put back what was there */
        V(("  reg5B was %02Xh, readback=%02Xh\n", old, t));
        if (t != 0xBD || (v & 3) < 1) continue;
        cmd_base = b; cmd_rev = v & 3;
        sprintf(detail, "reg50=%02Xh (revision %u), reg5B echoes BDh at %03Xh/%03Xh", v, v & 3, b | 8, b | 0xC);
        return 1;
    }
    return 0;
}

/* ATronics 2015PL on VL-bus: index/data E0h/E4h, then the
 * alternate pair B0h/B4h, as the vendor's driver tries them; reads of 3F6h
 * between accesses (X). Echo test on register 01h; the old value is put back. */
static unsigned wb_base = 0;     /* set by probe_winbond, which runs first */
static int wb_a = 0;                    /* register 80h bit 7 set: the W83759A, software timing */
static int pl2015_pair(unsigned ip, unsigned dp)
{
    unsigned char save, r1, r2;
    (void)IN(0x3F6); OUT(ip, 0x01); (void)IN(0x3F6);
    save = IN(dp);
    (void)IN(0x3F6); OUT(ip, 0x01); (void)IN(0x3F6); OUT(dp, 0x55); (void)IN(0x3F6);
    OUT(ip, 0x01); (void)IN(0x3F6); r1 = IN(dp);
    (void)IN(0x3F6); OUT(ip, 0x01); (void)IN(0x3F6); OUT(dp, 0xAA); (void)IN(0x3F6);
    OUT(ip, 0x01); (void)IN(0x3F6); r2 = IN(dp);
    (void)IN(0x3F6); OUT(ip, 0x01); (void)IN(0x3F6); OUT(dp, save);
    V(("%02Xh/%02Xh: readbacks %02Xh %02Xh (orig %02Xh)\n", ip, dp, r1, r2, save));
    return r1 == 0x55 && r2 == 0xAA;
}
static int probe_2015pl_vlb(char *detail)
{
    if (pl2015_pair(0xE0, 0xE4)) { pl_ip = 0xE0; pl_dp = 0xE4; strcpy(detail, "reg01 echoes 55h and AAh at index E0h / data E4h"); return 1; }
    if (via461_b4) { V(("B0h/B4h skipped: B4h is the VT83C461's config port\n")); return 0; }
    if (wb_base && (wb_base & 0x3FF) == 0xB0) {   /* 4B0h, 8B0h, CB0h: B0h on a 10-bit decode */
        V(("B0h/B4h skipped: the Winbond at %04Xh answers there too (10-bit decode)\n", wb_base));
        return 0;
    }
    {   /* B0h is also the QD6500/6580 timing register: leave it alone if a QDI ID is at B1h */
        unsigned char q = (unsigned char)(IN(0xB1) & 0xF0);
        if (q == 0xC0 || q == 0xA0 || q == 0x50) { V(("B0h/B4h skipped: QDI ID %02Xh at B1h\n", q)); return 0; }
    }
    if (pl2015_pair(0xB0, 0xB4)) { pl_ip = 0xB0; pl_dp = 0xB4; strcpy(detail, "reg01 echoes 55h and AAh at index B0h / data B4h"); return 1; }
    return 0;
}
/* Winbond W83759(A)F: the vendor driver's scan. Bases 4B0h, 5B0h ... FFB0h,
 * then 430h, 530h ... FF30h. At each base write 63h, 62h, 61h, 60h to
 * base+0 and look for the same value at base+0Ch. On a hit, register 87h
 * (index base+4, data base+8) low nibble = revision, register 80h bit 7
 * must be set (X). */
/* /V only: the W83759A config port as Linux pata_legacy 5.10 uses it
 * (its winbond= parameter: 130h, or 1B0h; index port+1, data port+2).
 * Registers 81h, 83h and 85h are read and nothing is written back: only
 * the index port is written. Linux has no ID check, so this just shows
 * whether anything answers there. */
static void winbond_linux_regs(void)
{
    static const unsigned port[2] = { 0x130, 0x1B0 };
    static const unsigned char reg[3] = { 0x81, 0x83, 0x85 };
    unsigned char v[3];
    int i, j;
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 3; j++) { OUT(port[i] + 1, reg[j]); v[j] = IN(port[i] + 2); }
        V(("Linux W83759A port %03Xh: reg81=%02Xh reg83=%02Xh reg85=%02Xh%s\n",
           port[i], v[0], v[1], v[2],
           (v[0] == 0xFF && v[1] == 0xFF && v[2] == 0xFF) ? " (nothing answers)" : ""));
    }
}

static int probe_winbond(char *detail)
{
    unsigned base, lo;
    if (verbose) winbond_linux_regs();
    for (lo = 0xB0; ; lo = 0x30) {
        for (base = 0x400 + lo; base >= 0x400; base += 0x100) {
            unsigned char v, rev, r80;
            for (v = 0x63; v >= 0x60; v--) {
                OUT(base, v); io_delay();
                if (IN(base + 0x0C) == v) break;
            }
            if (v < 0x60) { if (base == 0xFF00 + lo) break; continue; }
            OUT(base + 4, 0x87); io_delay(); rev = IN(base + 8);
            OUT(base + 4, 0x80); io_delay(); r80 = IN(base + 8);
            V(("base %04Xh: base+0Ch echoed %02Xh; reg 87h=%02Xh reg 80h=%02Xh\n", base, v, rev, r80));
            /* The vendor's driver takes the chip on the echo alone and
             * programs timing only when 80h bit 7 is set. By the W83759A
             * data sheet (1995) that bit is the ADV strap pin: clear, the
             * W83759A runs in W83759 mode, its timing from the SP1/MD1/MD0
             * straps (which 80h/81h show). The plain W83759F has none of
             * these registers and isn't found here at all. */
            wb_base = base; wb_a = (r80 & 0x80) != 0;
            sprintf(detail, "base+0Ch echoes %02Xh at %04Xh; reg80=%02Xh, reg87=%02Xh (rev %Xh): %s",
                    v, base, r80, rev, rev & 0x0F,
                    wb_a ? "W83759A, software timing" : "bit 7 of reg80 clear: a W83759A strapped into W83759 mode, timing from its jumpers");
            return 1;
            if (base == 0xFF00 + lo) break;
        }
        if (lo == 0x30) break;
    }
    return 0;
}

/* IDE task files at the four usual bases, checked before the VL-bus
 * probes: the sector count and sector number registers (base+2, base+3)
 * are written with 55h / AAh and read back, then restored; a floating bus
 * reads FFh. A channel with no drive on it may not hold the values. /SAFE
 * checks 1F0h and 170h only. Doesn't count as an identified controller. */
static void ide_scan(void)
{
    static const unsigned base[4] = { 0x1F0, 0x170, 0x1E8, 0x168 };
    char list[32];
    int i, n = 0, len = 0;
    for (i = 0; i < (safe_mode ? 2 : 4); i++) {
        unsigned b = base[i];
        unsigned char st = IN(b + 7), s2 = IN(b + 2), s3 = IN(b + 3), r2, r3;
        OUT(b + 2, 0x55); OUT(b + 3, 0xAA);
        r2 = IN(b + 2); r3 = IN(b + 3);
        OUT(b + 2, s2); OUT(b + 3, s3);
        V(("%03Xh: status %02Xh, base+2/+3 read back %02Xh/%02Xh -> %s\n",
           b, st, r2, r3, (r2 == 0x55 && r3 == 0xAA) ? "IDE" : "nothing"));
        if (r2 == 0x55 && r3 == 0xAA) len += sprintf(list + len, "%s%03Xh", n++ ? ", " : "", b);
    }
    if (n) out_kv("Found at", "%s", list);
#ifndef NO_XTIDE
    else if (xt_base) ;                 /* the XT-IDE card's line follows */
#endif
    else   out_info("No active IDE controllers found");
}

/* Dataworld "ADD2": ports 100h-1C0h step 40h, unlock 85h, reg 0Ah = 'A' (X). */
static unsigned char add2_rd(unsigned b, unsigned char idx)
{
    OUT(b, 0x85); OUT(b + 1, idx);
    OUT(b, 0x85); return IN(b + 1);
}
static int probe_add2(char *detail)
{
    unsigned b;
    for (b = 0x100; b <= 0x1C0; b += 0x40) {
        unsigned char id = add2_rd(b, 0x0A);
        V(("base %03Xh: reg0A=%02Xh\n", b, id));
        if (id == 0x41) {
            unsigned char r17 = add2_rd(b, 0x17);
            OUT(b, 0x0F);              /* driver's final write after probing */
            add2_base = b;
            sprintf(detail, "base %03Xh: reg0A=41h ('A'), reg17=%02Xh", b, r17);
            return 1;
        }
    }
    return 0;
}

/* Opus VIC-X ("VESA-IDE Interface Controller"): an index/data pair at 26h,
 * 2Ah, 2Eh or 34h, with a card number n of 0-7 (X). As VICMAIN.BIN 3.00
 * (1C15h-1C67h, 148Eh-1516h) and VIC3_BLK.SYS 3.01 (21E1h), the same code:
 *   - open already: reg 0Fh = 09h, reg 01h's nibbles equal, reg 02h bits
 *     7-5 = n; else unlock with 50h | n, then 58h | n, to the index port;
 *   - match: reg 0Fh AND F8h = 08h, still so after FFh is written to it
 *     (read-only), and reg 01h reads back FFh and 00h (old value put back).
 * Ports 20h-3Fh are copies of the master 8259 on boards that decode only A0
 * there, so any of these accesses can land in the PIC. As the driver does,
 * each one runs with interrupts off, then the 8259 is set up again the way
 * the BIOS sets it for DOS (ICW1 11h, ICW2 08h, ICW3 04h, ICW4 01h) and its
 * mask is put back. On such a board reg 0Fh reads the PIC's mask, and the
 * read-only test fails it. The drivers leave the chip unlocked; so does this. */
static unsigned vic_port = 0;
static unsigned char vic_n = 0, vic_mask = 0;
static void vic_begin(void) { CLI(); vic_mask = IN(0x21); }
static void vic_end(void)
{
    OUT(0x21, 0xFF);
    OUT(0x20, 0x11); OUT(0x21, 0x08); OUT(0x21, 0x04); OUT(0x21, 0x01);
    OUT(0x21, vic_mask);
    STI();
}
static unsigned char vic_rd(unsigned p, unsigned char r)
{
    unsigned char v;
    vic_begin(); OUT(p, r); v = IN(p + 1); vic_end();
    return v;
}
static void vic_wr(unsigned p, unsigned char r, unsigned char v)
{
    vic_begin(); OUT(p, r); OUT(p + 1, v); vic_end();
}
static int probe_vic(char *detail)
{
    static const unsigned char port[4] = { 0x26, 0x2A, 0x2E, 0x34 };
    unsigned i, n;
    for (i = 0; i < 4; i++)
        for (n = 0; n < 8; n++) {
            unsigned p = port[i];
            unsigned char id = vic_rd(p, 0x0F), r1, a, b;
            int open = 0;
            if (id == 0x09) {
                r1 = vic_rd(p, 0x01); a = vic_rd(p, 0x02);
                if ((r1 >> 4) != (r1 & 15) || (unsigned)(a >> 5) != n) continue;
                open = 1;
            } else {
                vic_begin(); OUT(p, 0x50 | n); OUT(p, 0x58 | n); vic_end();
            }
            a = vic_rd(p, 0x0F);
            if (!n || open) V(("port %02Xh card %u: reg 0Fh = %02Xh%s, %02Xh after\n", p, n, id,
                               open ? " (open)" : ", unlocked", a));
            if ((a & 0xF8) != 0x08) continue;
            vic_wr(p, 0x0F, 0xFF);
            if ((vic_rd(p, 0x0F) & 0xF8) != 0x08) continue;
            r1 = vic_rd(p, 0x01);
            vic_wr(p, 0x01, 0xFF); a = vic_rd(p, 0x01);
            vic_wr(p, 0x01, 0x00); b = vic_rd(p, 0x01);
            vic_wr(p, 0x01, r1);
            V(("port %02Xh card %u: reg 01h read back %02Xh / %02Xh\n", p, n, a, b));
            if (a != 0xFF || b != 0x00) continue;
            vic_port = p; vic_n = (unsigned char)n;
            sprintf(detail, "index %02Xh / data %02Xh, card %u (%s): reg 0Fh = %02Xh, read-only; "
                    "reg 01h read/write", p, p + 1, n, open ? "already unlocked" : "unlocked with 5xh, 5xh+8",
                    vic_rd(p, 0x0F));
            return 1;
        }
    return 0;
}

/* ------------------------------------------------------------------ */
/* The table is alphabetical (the order of the output and the usage
 * text); 'run' is the order the probes run in. Only one VL-bus IDE
 * controller is ever fitted, so the scan stops at the first match
 * (unless /NOSTOP):
 *  1-7   probes that read a real chip ID or revision from the chip's own
 *        ports (qdi, adi2, via, via496, cmd, add2, umc);
 *  8     the Holtek 3E6h handshake (a fixed answer pattern, no ID byte);
 *  9-12  config-mode sequences on the IDE task-file ports (class I), after
 *        the probes above have had the chance to claim the controller;
 *  13    the Opus VIC-X: a read-only chip ID, but its ports are copies of
 *        the 8259 on many boards, so it runs after the others with an ID;
 *  14-15 weak tests: the Winbond scan (writes ~500 ports), then the
 *        2015PL register echo, which any latch at E0h/E4h or B0h/B4h
 *        could pass;
 *  16    sis407: no chip ID at all, only the chipset and a setup window.
 * The IDE task-file check (ide_scan) runs before all of them. */
/* 'how' is printed by /V before the probe runs: what it does and what
 * counts as a match. */
#define PROBE_RUNS 16                   /* the highest .run in the table below */
struct probe { const char *name; char cls; probe_fn fn; const char *chip; int run; const char *how; };
static const struct probe probes[] = {
    { "2015pl",  'X', probe_2015pl_vlb,  "ATronics 2015PL / DTC 803", 15,
      "write 55h, AAh to reg 01h via index E0h / data E4h, then B0h / B4h;\n"
      "match: both read back (old value put back)" },
    { "add2",    'X', probe_add2,        "Dataworld ADD2", 6,
      "at 100h, 140h, 180h, 1C0h: unlock 85h, read reg 0Ah via base / base+1;\n"
      "match: 41h ('A'); reg 17h is then read for the key" },
    { "adi2",    'X', probe_adi2,        "Appian ADI/2 (AIC-25VLxx)", 2,
      "write 30h-3Bh to the ID port at AD4h, 34h, B4h; match: one value reads\n"
      "back and the next doesn't; then reg 13 (revision) and reg 1 (config)" },
    { "cmd",     'X', probe_cmd,         "CMD PCI-0640 (VL-bus)", 5,
      "reg 50h via 178h / 17Ch (then 78h / 7Ch); match: bit 5 set, revision\n"
      "1-3, and BDh written to reg 5Bh reads back (old value put back)" },
    { "holtek",  'X', probe_holtek,      "Holtek HT-6560A / HT-6560B", 8,
      "four rounds of out 3E6h,0 / in 3E6h; match: the answer pattern of\n"
      "the 6560B or the 6560A; 3E6h put back" },
    { "lion3",   'I', probe_lion3,       "Lion3+ VL IDE", 9,
      "config mode on the task file (1F3h, 1F2h, 3F6h x2, 1F2h x2 reads),\n"
      "AAh / 55h to regs 2 / 3 via 1F0h / 1F1h; match: echo and reg 5 = 6xh" },
    { "opti",    'I', probe_opti,        "OPTi 82C611 / 82C611A", 11,
      "write C0h to 1F3h, two word reads of 1F1h, 03h to 1F2h (config mode),\n"
      "read 1F3h, 83h to 1F2h; match: 1F3h no longer reads C0h" },
    { "promise", 'I', probe_promise,     "Promise PDC20230C / 20630", 12,
      "unlock: 1F5h, 1F2h bit 7 set, 1F2h, 3F6h x2, 1F2h x3;\n"
      "match: bit 7 clear (C or 20630; 1F8h echo = 20630)" },
    { "qdi",     'R', probe_qdi,         "QDI Vision QD6500 / QD6580", 1,
      "read 31h and B1h; match: ID nibble Ch (6500), Ah or 5h (6580) and\n"
      "bit 1 matching the base (set = B0h). Read-only" },
    { "sis",     'I', probe_sis,         "SiS VL-IDE", 10,
      "unlock: 1F3h and four 1F2h reads back to back, then write F3h to 1F2h;\n"
      "match: 1F2h reads D3h (1F2h put back)" },
    { "sis407",  'X', probe_sis407,      "SiS 85C407 / Micronics MIC491", 16,
      "read chipset regs 50h-5Ah via index 22h / data 23h (SiS 85C461/471);\n"
      "then out 9Ch,7Fh, read 102h-106h, out 9Ch,FFh; match: 104h holds\n"
      "an IDE speed value of the Micronics BIOS (69h, 67h or 63h)" },
    { "umc",     'X', probe_umc,         "UMC UM8672F", 7,
      "out 108h,5Ah (unlock), index D5h at 108h, read 109h, with long delays;\n"
      "match: chip ID A0h or A2h, then A5h locks. Else the driver's second\n"
      "try: D5h to 108h and 109h 511 times, then read again" },
    { "vic",     'X', probe_vic,         "Opus VIC-X", 13,
      "reg 0Fh via 26h, 2Ah, 2Eh, 34h / port+1, card n = 0-7; unless open (09h),\n"
      "unlock with 50h+n, 58h+n; match: reg 0Fh = 08h-0Fh and read-only, reg 01h\n"
      "read/write. The 8259 is set up again after each access" },
    { "via",     'X', probe_via,         "VIA VT83C461", 3,
      "as VIA's DOS driver: 03h to F0B4h, FFh to reg 07h (index F0B8h, data\n"
      "F0BCh); match: it reads 03h. Old value put back, 04h to F0B4h" },
    { "via496",  'X', probe_via496,      "VIA VT82C496G (Pluto)", 4,
      "reg 00h via index A8h / data A9h (two E1h reads as delay); match: upper\n"
      "nibble 7h or 9h. Reg 71h bit 0 = IDE enabled" },
    { "winbond", 'X', probe_winbond,     "Winbond W83759(A)F", 14,
      "scan 4B0h-FFB0h and 430h-FF30h: 63h-60h written to base must\n"
      "read back at base+0Ch, and reg 80h bit 7 set; reg 87h = revision.\n"
      "/V first reads regs 81h/83h/85h at 130h and 1B0h (Linux's ports)" },
    { 0, 0, 0, 0, 0, 0 }
};


/* ------------------------------------------------------------------ */
/* Controller timing: what the chip found is set to right now. Read    */
/* only. Clock counts are turned into ns with the FSB the System       */
/* section measured (on a 486 board the VL-bus runs at the FSB).       */
/* ------------------------------------------------------------------ */
static unsigned tp_n = 0, tp_act[8], tp_rec[8];     /* the pairs of the last show_timing(), for IDETEST */
static unsigned char tp_drv[8];                     /* 1 = the line is about drive 1 */
static unsigned char tp_sec[8];                     /* 1 = the line is about the secondary channel */
static void tim_pair(const char *who, unsigned act, unsigned rec)
{
    if (tp_n < 8) {
        tp_act[tp_n] = act; tp_rec[tp_n] = rec;
        tp_sec[tp_n] = !strncmp(who, "Second", 6);  /* "Secondary", "Secondary 0", "Secondary 1" */
        tp_drv[tp_n++] = !strncmp(who, "Drive 1", 7) || !strncmp(who, "D1 ", 3) || !strncmp(who, "Primary 1", 9)
                      || !strncmp(who, "Secondary 1", 11);
    }
    if (si_fsb10)
        out_kv(who, "active %u clk (%lu ns), recovery %u clk (%lu ns), cycle %lu ns",
            act, (unsigned long)act * 10000UL / si_fsb10, rec, (unsigned long)rec * 10000UL / si_fsb10,
            (unsigned long)(act + rec) * 10000UL / si_fsb10);
    else
        out_kv(who, "active %u clk, recovery %u clk, cycle %u clk", act, rec, act + rec);
}

/* A cycle whose split into active and recovery isn't known: clocks and ns. */
static void cyc_line(const char *who, unsigned clk)
{
    if (si_fsb10)
        out_kv(who, "cycle %u clk (%lu ns)", clk, (unsigned long)clk * 10000UL / si_fsb10);
    else
        out_kv(who, "cycle %u clk", clk);
}

/* W83759A data sheet (1995), Tables 7 and 8: read active and cycle in
 * VL-bus clocks for the strap timing. Table 7 (W83759 mode, or a drive
 * whose 89h-type bit 0 is clear and whose 85h EM# bit is set): indexed by
 * SP1 and MD1/MD0. Table 8 (85h EM# bit clear: enhanced PIO 2-4 timing):
 * by SP1 and the drive's EMD bits in 86h. Writes are one clock shorter
 * active, same cycle. */
static const unsigned char wb_t7[2][4][2] = { { { 7, 22 }, { 7, 19 }, { 9, 13 }, { 5, 9 } },
                                              { { 10, 31 }, { 10, 27 }, { 8, 19 }, { 7, 13 } } };
static const unsigned char wb_t8[2][4][2] = { { { 5, 8 }, { 4, 6 }, { 4, 6 }, { 3, 4 } },
                                              { { 5, 11 }, { 5, 9 }, { 4, 7 }, { 3, 5 } } };
static const char *wb_md[4] = { "mode 0, 600 ns", "mode 0+, 500 ns", "mode 1, 400 ns", "mode 2, 240 ns" };

/* The section title of show_timing(); VLBPIO sets "Before the change:" and
 * "After the change:". */
static const char *tim_title = 0;

static void show_timing(const char *name)
{
    unsigned char v[14];
    unsigned i;

    tp_n = 0;
    out_blank(); out_sect("%s", tim_title ? tim_title : "Controller timing, as it is set now:");
    if (!strcmp(name, "via")) {
        static const unsigned char r[6] = { 0x01, 0x02, 0x03, 0x04, 0x08, 0x09 };
        OUT(0xF0B4, 0x03);
        for (i = 0; i < 6; i++) { OUT(0xF0B8, r[i]); v[i] = IN(0xF0BC); }
        OUT(0xF0B4, 0x04);
        out_kv_open("Registers"); say("01h=%02Xh 02h=%02Xh 03h=%02Xh 04h=%02Xh 08h=%02Xh 09h=%02Xh\n",
            v[0], v[1], v[2], v[3], v[4], v[5]);
        if (verbose) {
            /* Every register, read only: the secondary channel's timing
             * registers aren't known (03h/04h and 08h/09h are the primary's
             * drives). At power-on the four known ones read CFh; others
             * that do may be the secondary's. */
            unsigned char a[16];
            OUT(0xF0B4, 0x03);
            for (i = 0; i < 16; i++) { OUT(0xF0B8, (unsigned char)i); a[i] = IN(0xF0BC); }
            OUT(0xF0B4, 0x04);
            out_info_open(); say("All registers 00h-0Fh:");
            for (i = 0; i < 16; i++) say(" %02Xh", a[i]);
            say("\n");
        }
        tim_pair("D0 read", (v[2] >> 4) + 1, (v[2] & 15) + 1);
        tim_pair("D0 write", (v[3] >> 4) + 1, (v[3] & 15) + 1);
        tim_pair("D1 read", (v[4] >> 4) + 1, (v[4] & 15) + 1);
        tim_pair("D1 write", (v[5] >> 4) + 1, (v[5] & 15) + 1);
        out_info("High nibble = active clocks - 1, low nibble = recovery clocks - 1 (from VIA's "
            "DOS driver). FFh is the slowest setting.\n");
        out_info("01h bit 4 (read ahead, as on the ADI/2) %s, bit 5 (command monitoring) %s; "
            "VIA's driver leaves 31h, the BIOS 01h.\n",
            (v[0] & 0x10) ? "set" : "clear", (v[0] & 0x20) ? "set" : "clear");
    } else if (!strcmp(name, "qdi") && qdi_6580) {
        /* Petr Soucek's QD6580 page and Linux qd65xx: base+3 is the control
         * register. Bit 0 set (jumper JP5): the secondary channel is off and
         * the two timing registers are the primary's master and slave; clear:
         * base is the primary channel and base+2 the secondary, each register
         * for both drives on its channel. */
        int one = 0;
        v[0] = IN(qdi_base); v[1] = IN(qdi_base + 2); v[2] = IN(qdi_base + 3);
        one = v[2] & 1;
        out_kv_open("Registers"); say("%02Xh=%02Xh, %02Xh=%02Xh; control %02Xh=%02Xh\n",
            qdi_base, v[0], qdi_base + 2, v[1], qdi_base + 3, v[2]);
        tim_pair(one ? "Drive 0" : "Primary", 17 - (v[0] & 15), 15 - (v[0] >> 4));
        tim_pair(one ? "Drive 1" : "Secondary", 17 - (v[1] & 15), 15 - (v[1] >> 4));
        out_info("Low nibble = 17 - active clocks, high nibble = 15 - recovery clocks (Linux's "
            "qd65xx, Petr Soucek's page). Control bit 0 = %u: %s.\n", one,
            one ? "secondary channel off, one register per drive"
                : "one register per channel, for both of its drives");
        out_info("Control bit 7 = %u: read ahead and posted writes %s. Bit 1 = %u: %s.\n",
            v[2] >> 7, (v[2] & 0x80) ? "on" : "off", (v[2] >> 1) & 1,
            (v[2] & 2) ? "jumpered for hard drives only" : "ATAPI drives allowed");
    } else if (!strcmp(name, "qdi")) {
        /* QD6500: one register for both drives (Petr Soucek's page, Linux
         * qd65xx). Bit 2 of the config register (qdi_cfg) picks the bus-clock
         * table: set, active = 9 - bits 2-0 and recovery = 15 - bits 7-4;
         * clear, active = 8 - bits 2-0 and recovery = 18 - bits 7-4. */
        unsigned char t = IN(qdi_base);
        const char *ch = (qdi_cfg & 1) ? "Both" : "Secondary";     /* config bit 0 clear: strapped to 170h */
        out_kv_open("Registers"); say("%02Xh=%02Xh, config %02Xh\n", qdi_base, t, qdi_cfg);
        if (qdi_cfg & 4) tim_pair(ch, 9 - (t & 7), 15 - (t >> 4));
        else             tim_pair(ch, 8 - (t & 7), 18 - (t >> 4));
        out_info("Config bit 0 = %u: the chip serves the %s channel (%s).\n", qdi_cfg & 1,
            (qdi_cfg & 1) ? "primary" : "secondary", (qdi_cfg & 1) ? "1F0h" : "170h");
        out_info("Active = %u - bits 2-0, recovery = %u - bits 7-4 (Linux's qd65xx, Petr "
            "Soucek's page; config bit 2 = %u).\n", (qdi_cfg & 4) ? 9 : 8, (qdi_cfg & 4) ? 15 : 18,
            (qdi_cfg >> 2) & 1);
    } else if (!strcmp(name, "winbond") && wb_base && !wb_a) {
        /* the ADV strap is low: W83759 mode, Table 7 from the straps in 81h */
        unsigned char r81, sp, md;
        OUT(wb_base + 4, 0x81); io_delay(); r81 = IN(wb_base + 8);
        sp = (unsigned char)((r81 >> 6) & 1); md = (unsigned char)((r81 >> 4) & 3);
        out_info("W83759A in W83759 mode (ADV strap low): register 81h=%02Xh. Straps: %s, "
            "VL-bus %s (SP1). The vendor's driver leaves the timing alone here.\n", r81,
            wb_md[md], sp ? "over 33 MHz" : "33 MHz or less");
        tim_pair("Drive 0", wb_t7[sp][md][0], wb_t7[sp][md][1] - wb_t7[sp][md][0]);
        tim_pair("Drive 1", wb_t7[sp][md][0], wb_t7[sp][md][1] - wb_t7[sp][md][0]);
        out_info("Read active and cycle from the W83759A data sheet's Table 7 (writes one "
            "clock shorter active). The fastest strap is mode 2 with SP1 off: 9 clocks.\n");
    } else if (!strcmp(name, "winbond") && wb_base) {
        /* Winbond W83759A data sheet (May 1995): 88h/8Ah/8Ch/8Eh are the
         * timing of PD0, PD1, SD0, SD1. High nibble n: read active n + 1
         * clocks, write n (0 = 17/16, 1 = 3/2); low nibble n: read recovery
         * n - 1, write n (0 = 15/16, 1 = 1/2), so reads and writes have the
         * same cycle. 89h/8Bh: bits 7-6 extra address setup, 5-4 data hold,
         * bit 3 set = prefetch and posted writes off, bit 2 set = DMA off,
         * bit 1 set = IORDY off, bit 0 set = the timing registers apply
         * (else the SP1/MD1/MD0 straps). 81h bit 7 = advanced (W83759A)
         * mode, bit 6 = VL-bus over 33 MHz. 85h bits 7-4 set = programmable
         * timing per drive (clear = the EMD strap's PIO 2-4 timing). */
        static const unsigned char r[13] = { 0x81, 0x88, 0x8A, 0x8C, 0x8E, 0x83, 0x85, 0x86, 0x89, 0x8B, 0x87, 0x8D, 0x8F };
        static const char *lbl[4] = { "Primary 0", "Primary 1", "Second 0", "Second 1" };
        unsigned n;
        for (i = 0; i < 13; i++) { OUT(wb_base + 4, r[i]); io_delay(); v[i] = IN(wb_base + 8); }
        out_kv_open("Registers"); say("81h=%02Xh 83h=%02Xh 85h=%02Xh 86h=%02Xh 87h=%02Xh "
            "88h=%02Xh 89h=%02Xh 8Ah=%02Xh 8Bh=%02Xh 8Ch=%02Xh 8Dh=%02Xh 8Eh=%02Xh 8Fh=%02Xh\n",
            v[0], v[5], v[6], v[7], v[10], v[1], v[8], v[2], v[9], v[3], v[11], v[4], v[12]);
        out_kv("Reg 81h", "%s mode, VL-bus %s\n", (v[0] & 0x80) ? "advanced (W83759A)" : "W83759",
            (v[0] & 0x40) ? "over 33 MHz" : "33 MHz or less");
        for (n = 0; n < 4; n++) {
            /* register timing only in advanced mode with the drive's bit 0
             * (89h, 8Bh, 8Dh, 8Fh) set; else the strap tables */
            unsigned hi = v[1 + n] >> 4, lo = v[1 + n] & 15, sp = (v[0] >> 6) & 1;
            unsigned char c = n < 2 ? v[8 + n] : v[9 + n];
            if ((v[0] & 0x80) && (c & 1))
                tim_pair(lbl[n], hi == 0 ? 17 : hi == 1 ? 3 : hi + 1, lo == 0 ? 15 : lo == 1 ? 1 : lo - 1);
            else if ((v[0] & 0x80) && !(v[6] & (0x80 >> n))) {
                unsigned e = n < 2 ? (v[7] >> 2) & 3 : v[7] & 3;
                tim_pair(lbl[n], wb_t8[sp][e][0], wb_t8[sp][e][1] - wb_t8[sp][e][0]);
            } else {
                unsigned m = (v[0] >> 4) & 3;
                tim_pair(lbl[n], wb_t7[sp][m][0], wb_t7[sp][m][1] - wb_t7[sp][m][0]);
            }
        }
        for (n = 0; n < 4; n++) {
            static const char *cr[4] = { "89h", "8Bh", "8Dh", "8Fh" };
            unsigned char t = n < 2 ? v[8 + n] : v[9 + n];
            out_info("%s %u (%s): %s timing; prefetch and posted writes %s; IORDY %s; "
                "extra address setup %u, data hold %u clk\n", n < 2 ? "Primary" : "Second", n & 1, cr[n],
                (t & 1) ? "register" : "strap", (t & 8) ? "off" : "on", (t & 2) ? "off" : "on",
                (t >> 6) == 0 ? 0 : (t >> 6) == 3 ? 3 : 2, ((t >> 4) & 3) == 0 ? 0 : ((t >> 4) & 3) == 3 ? 3 : 2);
        }
        out_info("A drive with 89h-type bit 0 set uses its register: high nibble n = read "
            "active n + 1 clocks, low nibble n = read recovery n - 1 (writes: one less "
            "active, one more recovery). Otherwise the straps (%s, SP1 %s) through the "
            "data sheet's Table 7, or Table 8 if 85h selects enhanced timing.\n",
            wb_md[(v[0] >> 4) & 3], (v[0] & 0x40) ? "on" : "off");
    } else if (!strcmp(name, "promise") && pr_ok) {
        out_info("Promise %s speed level (1F3h=%02Xh): master %u, slave %u\n", pr_630 ? "PDC20630" : "PDC20230C",
            pr_c3, pr_c3 & 7, (pr_c3 >> 3) & 7);
        out_info("0 is the slowest, 7 the fastest.\n");
        /* Bus clocks per level, from MR BIOS 3.21's tables (SiS 471 build,
         * 6D41h with the bus clock bit set, 6D39h with it clear), which it
         * picks the level from. The bit-set row is Soucek's 630-240 ns at
         * 33 MHz. Douglar's PDC20230C run (230C-CF4), bit set: the 16-bit
         * data-port time was 651 ns at level 0 and 412 ns at level 4, 21
         * and 13 clocks plus about 21 ns. With the bit clear, level 0 took
         * 982 ns (about 32 clocks; the table has 31). */
        {
            static const unsigned char pc[2][8] = {
                { 31, 28, 26, 25, 20, 19, 15, 12 },     /* bit 6 clear */
                { 21, 20, 17, 16, 13, 12, 9, 8 } };     /* bit 6 set */
            const unsigned char *p = pc[(pr_c3 & 0x40) ? 1 : 0];
            /* HardTime on both chips: the PDC20630's IORDY mode takes 6
             * clocks at any speed, and so does speed 7 with maximum speed on
             * the PDC20230C, whichever way the bus clock bit is. Speed 7
             * with fast mode on the PDC20630 takes 7 with the bit set and 9
             * with it clear. */
            for (i = 0; i < 2; i++) {
                unsigned s = (pr_c3 >> (3 * i)) & 7, c = p[s];
                if (pr_630 && (pr_c4 & (0x10 << i))) c = 6;
                else if (s == 7 && pr_630 && (pr_c4 & (0x40 << i))) c = (pr_c3 & 0x40) ? 7 : 9;
                else if (s == 7 && !pr_630 && (pr_c2 & 0x40)) c = 6;
                cyc_line(i ? "Slave" : "Master", c);
            }
            out_info("Cycle per level: MR BIOS 3.21's clocks for each level, with the bus clock "
                "bit %s; every level measured the same.\n", (pr_c3 & 0x40) ? "set" : "clear");
        }
        /* Douglar's runs of 2026-11-15 on a PDC20230C with the drive as master:
         * 47h and 7Fh gave the same, fastest, data-port time and C1h a slow one,
         * so bits 0-2 are the master. Bit 6 set cut 380 ns to 291 ns at level 7. */
        out_info("Bus clock bit (bit 6): %s\n", (pr_c3 & 0x40)
            ? "set, for a bus of 33 MHz or slower"
            : "clear, for a bus faster than 33 MHz. On a slower bus "
              "every level runs about a third slower than it could. The vendor's driver "
              "sets it; VLBPIO does too.");
        /* pr_c2: 1F2h as read in config mode (the unlock's last read) */
        out_info("Maximum speed bit (config 1F2h=%02Xh, bit 6): %s\n", pr_c2, (pr_c2 & 0x40)
            ? "set: both drives at maximum speed (Soucek; the vendor's driver never sets it)"
            : "clear");
        if (pr_630) {
            /* the index/data pair at 1F8h/1F9h only answers while 1F4h bit 3
             * is set, which is done from config mode, as the probe does */
            unsigned char s2 = IN(0x1F2), s3 = IN(0x1F3), s4 = IN(0x1F4);
            int ok = 0;
            if (promise_unlock()) {
                pr_c4 = IN(0x1F4);
                OUT(0x1F4, pr_c4 | 0x08);
                (void)IN(0x1F5);
                for (i = 0; i < 4; i++) { OUT(0x1F8, i); v[i] = IN(0x1F9); }
                if (promise_unlock()) { OUT(0x1F4, (unsigned char)(IN(0x1F4) & 0xF7)); (void)IN(0x1F5); }
                ok = 1;
            }
            OUT(0x1F4, s4); OUT(0x1F3, s3); OUT(0x1F2, s2);
            if (ok) {
                /* PROMISE.SYS's PIO level 8 is speed 7 plus these bits (34D5h) */
                out_info("Fast mode (config 1F4h=%02Xh, bits 6/7 = master/slave): master %s, slave %s\n",
                    pr_c4, (pr_c4 & 0x40) ? "on" : "off", (pr_c4 & 0x80) ? "on" : "off");
                out_info("With speed 7 it is the vendor's driver's PIO level 8, its fastest.\n");
                out_info("IORDY mode (bits 4/5 = master/slave): master %s, slave %s. It overrides the speed.\n",
                    (pr_c4 & 0x10) ? "on" : "off", (pr_c4 & 0x20) ? "on" : "off");
                out_info("PDC20630 DMA timing registers (1F8h/1F9h): master %02Xh/%02Xh, slave %02Xh/%02Xh\n",
                    v[0], v[1], v[2], v[3]);
                out_info("The vendor's driver loads them (02h-06h / 04h-0Ch) only for a drive run in "
                    "multiword DMA; PIO transfers don't use them.\n");
            }
        } else {
            /* the probe's config-mode read of 1F4h, or VLBPIO's after setting */
            out_info("Fast mode (config 1F4h=%02Xh, bits 6/7 = master/slave): master %s, slave %s\n",
                pr_c4, (pr_c4 & 0x40) ? "on" : "off", (pr_c4 & 0x80) ? "on" : "off");
            out_info("With speed 7 it is the vendor's driver's PIO level 8, its fastest.\n");
        }
    } else if (!strcmp(name, "cmd") && cmd_base) {
        for (i = 0; i < 9; i++) { OUT(cmd_base | 8, 0x51 + i); v[i] = IN(cmd_base | 0xC); }
        out_kv_open("Registers"); say("%02X %02X %02X %02X %02X %02X %02X %02X %02X\n",
            v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8]);
        /* CMD PCI0640B data sheet (Rev 1.4, Oct 1994), 1.3.3/1.3.4: active
         * nibble 0 = 16 clocks, 1 = 2, n = n; recovery nibble 0 = 17, n =
         * n + 1 (1 = 3, or 2 for reads with an active count of 1-3). 53h/55h
         * bits 7-6: address setup 00 = 4, 01 = 2, 10 = 3, 11 = 5. 51h bit 6
         * (drive 0) and bit 7 (drive 1): read ahead, set = off; the data
         * port takes 32-bit accesses only with read ahead on. 59h = read-ahead
         * length in quad words. */
        tim_pair("Drive 0", (v[3] >> 4) == 0 ? 16 : (v[3] >> 4) == 1 ? 2 : (v[3] >> 4),
                 (v[3] & 15) == 0 ? 17 : (v[3] & 15) + 1);
        tim_pair("Drive 1", (v[5] >> 4) == 0 ? 16 : (v[5] >> 4) == 1 ? 2 : (v[5] >> 4),
                 (v[5] & 15) == 0 ? 17 : (v[5] & 15) + 1);
        out_info("Address setup: drive 0 %u clk, drive 1 %u clk. Read ahead: drive 0 %s, drive 1 "
            "%s (51h bits 6, 7), %u bytes (59h). The data port takes 32-bit reads and "
            "writes only with read ahead on.\n", (unsigned)"\4\2\3\5"[v[2] >> 6], (unsigned)"\4\2\3\5"[v[4] >> 6],
            (v[0] & 0x40) ? "off" : "on", (v[0] & 0x80) ? "off" : "on", (unsigned)v[8] * 8);
        out_info("54h/56h: active = high nibble (0 = 16), recovery = low nibble + 1 (0 = 17). "
            "CMD PCI0640B data sheet, 1994.\n");
    } else if (!strcmp(name, "via496")) {
        /* Award BIOS 04/08/97-VT496G (4.50PG): drive 0's timing byte goes to
         * 73h and 74h, drive 1's to 78h and 79h, the same byte to both, from
         * tables per bus speed (33 MHz: PIO 0 A8h, 1-2 65h, 3-4 31h). The
         * values fit the VT83C461's format: high nibble = active - 1, low =
         * recovery - 1 (A8h = 20 clocks = 600 ns at 33 MHz). 71h bit 0 = IDE
         * on, bit 4 = "VLIDE Prefetch ReadBuffer" (the BIOS sets it only at
         * 33 MHz or slower), bit 5 set by the BIOS. */
        unsigned char r71 = via_rd(0x71), r93 = via_rd(0x93);
        for (i = 0; i < 4; i++) v[i] = via_rd((unsigned char)("\x73\x74\x78\x79"[i]));
        out_kv_open("Registers"); say("71h=%02Xh 73h=%02Xh 74h=%02Xh 78h=%02Xh 79h=%02Xh 93h=%02Xh\n",
            r71, v[0], v[1], v[2], v[3], r93);
        tim_pair("D0 73h", (v[0] >> 4) + 1, (v[0] & 15) + 1);
        tim_pair("D0 74h", (v[1] >> 4) + 1, (v[1] & 15) + 1);
        tim_pair("D1 78h", (v[2] >> 4) + 1, (v[2] & 15) + 1);
        tim_pair("D1 79h", (v[3] >> 4) + 1, (v[3] & 15) + 1);
        out_info("IDE %s (71h bit 0); read prefetch %s (71h bit 4).\n",
            (r71 & 1) ? "on" : "off", (r71 & 0x10) ? "on" : "off");
        out_info("High nibble = active clocks - 1, low nibble = recovery clocks - 1: the "
            "VT83C461's format, which the Award VT496G BIOS's PIO tables fit. The BIOS "
            "writes the same byte to both registers of a drive; which is read and which "
            "write timing isn't known.\n");
    } else if (!strcmp(name, "umc")) {
        CLI();
        OUT(0x108, 0x5A); io_delay();
        for (i = 0; i < 14; i++) { OUT(0x108, 0xD0 + i); io_delay(); v[i] = IN(0x109); io_delay(); }
        OUT(0x108, 0xA5);
        STI();
        out_kv_open("Registers"); say("D0h-DDh:");
        for (i = 0; i < 14; i++) say(" %02X", v[i]);
        say("\n");
        /* D0h-D3h: data-port timing of primary 0/1, secondary 0/1; active =
         * high nibble + 3 clocks, cycle = active + low nibble + 4. The chip
         * loads the jumper position's byte at reset and shows the position in
         * DDh's high nibble (UM8672.SYS reads it there, 4A86h); the driver's
         * jumper table (1B75h) has these four bytes, and their clocks are the
         * ACT / CYC values of the card's jumper list. D8h-DBh: the driver's
         * second byte (bus-class dependent); it didn't change the data-port
         * speed in Douglar's tests. */
        tim_pair("Drive 0", (v[0] >> 4) + 3, (v[0] & 15) + 4);
        tim_pair("Drive 1", (v[1] >> 4) + 3, (v[1] & 15) + 4);
        tim_pair("Secondary 0", (v[2] >> 4) + 3, (v[2] & 15) + 4);
        tim_pair("Secondary 1", (v[3] >> 4) + 3, (v[3] & 15) + 4);
        out_kv("Channels", "primary %s, secondary %s (D4h bits 3 and 2).\n",
            (v[4] & 8) ? "on" : "off", (v[4] & 4) ? "on" : "off");
        {
            static const char *jp[4] = { "15 / 30", "15 / 19", "9 / 13", "18 / 37" };
            static const unsigned char jb[4] = { 0xCB, 0xC0, 0x60, 0xFF };
            unsigned j = v[13] >> 4;
            if (j < 4)
                out_kv("Jumpers", "ACT / CYC %s (DDh high nibble %u); at reset the chip loads %02Xh.\n",
                    jp[j], j, jb[j]);
            else
                out_kv("Jumpers", "DDh high nibble %u, not one of the four known positions.\n", j);
        }
        out_kv("D0h-D3h", "active = high nibble + 3 clocks, recovery = low nibble + 4 (from "
            "UM8672.SYS's jumper table and the jumper list's ACT / CYC). D8h-DBh: second "
            "timing byte, D6h/D7h and DCh: per-drive fields, not decoded.\n");
    } else if (!strcmp(name, "vic") && vic_port) {
        static const unsigned char r[9] = { 0x00, 0x01, 0x02, 0x04, 0x05, 0x08, 0x09, 0x0A, 0x0F };
        for (i = 0; i < 9; i++) v[i] = vic_rd(vic_port, r[i]);
        out_kv_open("Registers"); say("00h=%02Xh 01h=%02Xh 02h=%02Xh 04h=%02Xh 05h=%02Xh "
            "08h=%02Xh 09h=%02Xh 0Ah=%02Xh 0Fh=%02Xh\n", vic_port, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8]);
        /* VICMAIN.BIN 3.00 (180Bh) writes a table word's high byte to 04h
         * and 05h and its low byte to 08h and 09h, by bus clock and PIO
         * mode; with a second drive 04h keeps the first drive's value. Read
         * as active / recovery clocks the table gives 600 ns cycles for PIO
         * 0-2 at every bus clock, the high byte with the 16-bit active time
         * and the low byte with the 8-bit one. VIC3_BLK.SYS 3.01 rejects a
         * nibble below 2. */
        tim_pair("Drive 0", v[3] >> 4, v[3] & 15);
        tim_pair("Drive 1", v[4] >> 4, v[4] & 15);
        tim_pair("8-bit 08h", v[5] >> 4, v[5] & 15);
        tim_pair("8-bit 09h", v[6] >> 4, v[6] & 15);
        out_info("04h/05h: data port of drives 0 and 1; 08h/09h: the 8-bit registers. "
            "High nibble = active clocks, low nibble = recovery clocks: a reading of the "
            "vendor's tables (VICMAIN.BIN 3.00, VIC3_BLK.SYS 3.01), not checked on a card.\n");
    } else if (!strcmp(name, "sis407")) {
        out_kv_open("Registers"); say("102h=%02Xh 103h=%02Xh 104h=%02Xh 105h=%02Xh 106h=%02Xh\n",
            sis407_r[0], sis407_r[1], sis407_r[2], sis407_r[3], sis407_r[4]);
        out_info("IDE %s; speed %s (the BIOS Setup's Normal / Medium / Fast: 69h / 67h / 63h)\n",
            (sis407_r[0] & 1) ? "on" : "off",
            sis407_r[2] == 0x63 ? "Fast" : sis407_r[2] == 0x67 ? "Medium" : "Normal");
    } else if (!strcmp(name, "lion3")) {
        /* As the vendor's driver sets them: registers 0 and 1 are the drives' timing,
         * from a table by bus class and mode; a nibble n means 16 - n clocks */
        lion_enter();
        for (i = 0; i < 8; i++) v[i] = lion_rd((unsigned char)i);
        lion_exit();
        out_kv_open("Registers"); say("%02X %02X %02X %02X %02X %02X %02X %02X\n",
            v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
        tim_pair("Drive 0", 16 - (v[0] >> 4), 16 - (v[0] & 15));
        tim_pair("Drive 1", 16 - (v[1] >> 4), 16 - (v[1] & 15));
        /* Register 6 bit 7 turns the second port (170h) on, as the vendor's
         * IDEPORT2.SYS does; registers 2 and 3 are then probably its drives'
         * timing (LION3.SYS loads them by bus class, as it does 0 and 1) */
        if (v[6] & 0x80) {
            tim_pair("Secondary 0", 16 - (v[2] >> 4), 16 - (v[2] & 15));
            tim_pair("Secondary 1", 16 - (v[3] >> 4), 16 - (v[3] & 15));
        }
        out_info("High nibble = 16 - active clocks, low nibble = 16 - recovery clocks (from the "
            "vendor driver's tables). 00h, the driver's first value, is the slowest. The second "
            "port (170h) is %s (register 6 bit 7)%s.\n", (v[6] & 0x80) ? "on" : "off",
            (v[6] & 0x80) ? "; registers 2 and 3 taken as its drives' timing, not yet confirmed" : "");
    } else if (!strcmp(name, "add2") && add2_base) {
        /* Registers 80h-87h can't be read: in Douglar's run (ADD2-CF4) they
         * read the same at every level while the speed changed. The vendor's
         * driver never reads them either. */
        if (vp_for("add2")) {
            unsigned char t = (unsigned char)vp_byte;
            out_info("Timing byte %02Xh in registers 80h-83h, as VLBPIO set it:\n", t);
            tim_pair("Timing", (t & 15) + 1, (t >> 4) + 1);
            out_info("Low nibble = active clocks - 1, high nibble = recovery clocks - 1 (the R/ and "
                "W/ switches of the vendor's driver). VLBPIO also writes register 87h: "
                "00h, or 01h (read ahead) with /PF:ON. The chip can't be read: this is "
                "what was written to it.\n");
        } else
            out_info("Not readable: registers 80h-87h don't give back what is written to them, "
                "and VLBPIO hasn't set them since power-on.\n");
    } else if (!strcmp(name, "2015pl") && pl_ip) {
        for (i = 0; i < 5; i++) {
            (void)IN(0x3F6); OUT(pl_ip, i); (void)IN(0x3F6); v[i] = IN(pl_dp);
        }
        out_kv_open("Registers"); say("%02X %02X %02X %02X %02X\n", v[0], v[1], v[2], v[3], v[4]);
        out_kv("Primary", "register 00h=%02Xh (IORDY %s, count %u), 01h=%02Xh (count %u)\n",
            v[0], (v[0] & 0x80) ? "on" : "off", v[0] & 0x1F, v[1], v[1]);
        out_kv("Secondary", "register 02h=%02Xh (IORDY %s, count %u), 03h=%02Xh (count %u)%s\n",
            v[2], (v[2] & 0x80) ? "on" : "off", v[2] & 0x1F, v[3], v[3],
            (v[4] & 0x20) ? "" : "; port off");
        /* Douglar's runs (2015-CF4, HardTime): the 32-bit data-port time was two
         * cycles of (01h count + 3) clocks plus 1.2 clocks, the test's own
         * overhead on every chip, at all settings tried (01h = 29, 17, 12, 8, 7,
         * 6, 5, 4). The driver's default table is 600 ns that way at 25 and at
         * 33 MHz, PIO 0's cycle. 00h's count (7, 3, 1, 0)
         * made no difference on its own, so it is a part of the cycle, probably
         * active. With bit 5 of 00h clear (after boot) it took 1840 ns, about 29
         * clocks: the programmed timing is used only with bit 5 set, as every
         * driver writes it. 16-bit data-port reads took 1192 ns at every
         * setting. */
        for (i = 0; i < 2; i++) {
            if (v[2 * i] & 0x20)
                cyc_line(i ? "Secondary" : "Primary", v[2 * i + 1] + 3);
            else
                out_kv(i ? "Secondary" : "Primary", "bit 5 of %02Xh clear: the chip's own slow default (about 29 clk)\n",
                    2 * i);
        }
        out_info("Cycle = count in 01h/03h + 3 clocks, used only with bit 5 of 00h/02h set "
            "(measured). The count in 00h/02h is part of the cycle, probably the active "
            "time. On Douglar's board 16-bit data-port reads took 1192 ns at every "
            "setting: only 32-bit reads got faster.\n");
    } else if (!strcmp(name, "adi2") && adi_base) {
        /* registers as on Petr Soucek's ADI/2 page and in the vendor's driver: the
         * chip's ID goes to the ID port before each access */
        static const unsigned char r[11] = { 1, 2, 3, 4, 7, 8, 9, 12, 15, 6, 11 };
        unsigned char save = IN(adi_base);
        OUT(adi_base, adi_id); io_delay();
        for (i = 0; i < 11; i++) { OUT(adi_base + 4, r[i]); io_delay(); v[i] = IN(adi_base + 8); }
        OUT(adi_base, save); io_delay();
        out_kv_open("Registers"); say("1=%02Xh 2=%02Xh 3=%02Xh 4=%02Xh 7=%02Xh 8=%02Xh 9=%02Xh 12=%02Xh 15=%02Xh\n",
            v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8]);
        tim_pair("D0 read", (v[2] >> 4) ? (v[2] >> 4) : 16, (v[2] & 15) ? (v[2] & 15) : 16);
        tim_pair("D0 write", (v[3] >> 4) ? (v[3] >> 4) : 16, (v[3] & 15) ? (v[3] & 15) : 16);
        tim_pair("D1 read", (v[5] >> 4) ? (v[5] >> 4) : 16, (v[5] & 15) ? (v[5] & 15) : 16);
        tim_pair("D1 write", (v[6] >> 4) ? (v[6] >> 4) : 16, (v[6] & 15) ? (v[6] & 15) : 16);
        tim_pair("8-bit data", (v[1] >> 4) ? (v[1] >> 4) : 16, (v[1] & 15) ? (v[1] & 15) : 16);
        out_info("High nibble = active clocks, low nibble = recovery clocks, 0 = 16. Address "
            "setup: drive 0 %u clk, drive 1 %u clk. Chip %s.\n", v[4] & 3, v[7] & 3,
            (v[0] & 1) ? "enabled" : "disabled");
        out_kv("Read ahead", "drive 0 %s, drive 1 %s (registers 6 and 11, bit 7) "
            "VL-bus: %s wait states on reads; LRDY in T2 for reads %s, writes %s "
            "(register 15 bit 1, register 1 bits 2 and 3)\n",(v[9] & 0x80) ? "on" : "off", (v[10] & 0x80) ? "on" : "off",
            (v[8] & 2) ? "0" : "1", (v[0] & 4) ? "on" : "off", (v[0] & 8) ? "on" : "off");
    } else if (!strcmp(name, "opti")) {
        /* OPTi 82C611A Data Book 1.0 (912-3000-007, Oct 1995), section 4. In
         * config mode 1F0h is the read timing and 1F1h the write timing of
         * timing register A (1F6h bit 0 = 0) or B (bit 0 = 1): high nibble =
         * command pulse - 1, low nibble = recovery - 2, in bus clocks. 1F3h
         * bits 2, 3 and 7 (REGTIM0, REGTIM1, REGTIM2) say which drive uses
         * A, B or the timing of the mode strap (Table 4-1). 1F6h bits 5-4 =
         * address setup - 1 and bits 3-1 = DRDY delay - 2, used only while
         * REGTIM2 is set; bit 6 = read prefetch. 1F5h bits 1-0 = bus clock
         * strap, 3-2 = mode strap, 6-5 = revision. 1F3h bit 4 = 1 wait state
         * for reads (else 2), bit 6 = 0 wait states for writes (else 1).
         * Nothing is written here but 1F6h bit 0, which is put back. */
        static const char *strap[4] = { "50", "40", "33", "25" };
        static const unsigned mns[4] = { 480, 383, 240, 180 };
        static const char *gname[3] = { "the mode strap", "timing register A", "timing register B" };
        /* Table 4-2, recommended 16-bit timing [bus strap][mode]: setup, pulse, recovery */
        static const unsigned char tab[4][4][3] = {
            { { 4, 9, 17 }, { 3, 7, 10 }, { 2, 6, 4 }, { 2, 5, 2 } },        /* 50 MHz */
            { { 3, 7, 14 }, { 3, 6, 7 },  { 2, 5, 3 }, { 2, 4, 2 } },        /* 40 MHz */
            { { 3, 6, 11 }, { 2, 5, 6 },  { 2, 4, 2 }, { 1, 3, 2 } },        /* 33 MHz */
            { { 2, 5, 8 },  { 2, 4, 4 },  { 1, 3, 2 }, { 1, 2, 2 } } };      /* 25 MHz */
        unsigned char c3, c5, c6, rg[2][2];
        int g[2], sp, md, d, r0, r1, r2;
        CLI();
        (void)INW(0x1F1); (void)INW(0x1F1);
        OUT(0x1F2, 0x03);
        c3 = IN(0x1F3); c5 = IN(0x1F5); c6 = IN(0x1F6);
        OUT(0x1F6, (unsigned char)(c6 & 0xFE)); rg[0][0] = IN(0x1F0); rg[0][1] = IN(0x1F1);
        OUT(0x1F6, (unsigned char)(c6 | 0x01)); rg[1][0] = IN(0x1F0); rg[1][1] = IN(0x1F1);
        OUT(0x1F6, c6);
        OUT(0x1F2, 0x83);
        STI();
        sp = c5 & 3; md = (c5 >> 2) & 3;
        r0 = (c3 >> 2) & 1; r1 = (c3 >> 3) & 1; r2 = (c3 >> 7) & 1;
        if (r0 && r1) g[0] = g[1] = 1;                  /* Table 4-1: 0 strap, 1 A, 2 B */
        else { g[0] = r0 ? 1 : r2 ? 2 : 0; g[1] = r1 ? 1 : r2 ? 2 : 0; }
        out_kv_open("Registers"); say("%03Xh=%02Xh %03Xh=%02Xh %03Xh=%02Xh\n", 0x1F3, c3, 0x1F5, c5, 0x1F6, c6);
        out_kv("Straps", "bus clock %s MHz, mode %d (cycle %u ns or more); revision %u\n",
            strap[sp], md, mns[md], (c5 >> 5) & 3);
        out_info("Timing register A: read %02Xh, write %02Xh; B: read %02Xh, write %02Xh\n",
            rg[0][0], rg[0][1], rg[1][0], rg[1][1]);
        for (d = 0; d < 2; d++) {
            if (!g[d]) {
                tim_pair(d ? "D1 data" : "D0 data", tab[sp][md][1], tab[sp][md][2]);
            } else {
                unsigned char rd = rg[g[d] - 1][0], wr = rg[g[d] - 1][1];
                tim_pair(d ? "D1 read" : "D0 read", (rd >> 4) + 1, (rd & 15) + 2);
                tim_pair(d ? "D1 write" : "D0 write", (wr >> 4) + 1, (wr & 15) + 2);
            }
        }
        out_info("Drive 0 uses %s, drive 1 %s (1F3h bits 2, 3, 7).\n", gname[g[0]], gname[g[1]]);
        out_info("Address setup %u clk (%s); read prefetch %s; VL-bus wait states: reads %s, "
            "writes %s.\n",
            r2 ? ((c6 >> 4) & 3) + 1 : tab[sp][md][0], r2 ? "1F6h" : "from the mode strap",
            (c6 & 0x40) ? "on" : "off", (c3 & 0x10) ? "1" : "2", (c3 & 0x40) ? "0" : "1");
        out_info("Active = command pulse = high nibble + 1, recovery = low nibble + 2 clocks "
            "(OPTi 82C611A data book). Strap timing is the data book's Table 4-2 for the "
            "strap's mode and bus clock.\n");
    } else if (!strcmp(name, "sis")) {
        if (sis_kept)
            out_info("SiS wait states %u for the primary channel and %u for the secondary (0 fastest, "
                "7 slowest), setting byte %02Xh, as %s set it. The chip can't be read: this is the "
                "byte that was written to it.\n", sis_tim & 7, (sis_tim >> 4) & 7, sis_tim,
                sis_bios ? "the VLB Edition of MR BIOS" : "VLBPIO");
        else
            out_info("Not readable: the SiS chip doesn't give its setting back, and neither VLBPIO nor "
                "the VLB Edition of MR BIOS has set one since power-on.\n");
    } else if (!strcmp(name, "holtek")) {
        /* The chip doesn't read back, but the probe always writes a timing:
         * VLBPIO's byte, the VLB Edition's, or else the driver's default (6560B
         * EFh) or the slowest (6560A FFh). */
        {
            unsigned char t = ht_kept ? ht_tim : ht_b ? 0xEF : 0xFF;
            out_info("Timing byte %02Xh, %s:\n", t,
                ht_bios ? "as the VLB Edition of MR BIOS set it" : ht_kept ? "as VLBPIO set it"
                        : ht_b ? "the vendor driver's default, which the probe wrote"
                               : "the slowest, which the probe wrote with the 6560A driver's config 07h");
            tim_pair("Both", t & 15, (t >> 4) == 0 ? 16 : (!ht_b && (t >> 4) == 1) ? 17 : (t >> 4));
            out_info("Low nibble = active clocks, high nibble = recovery clocks, 0 = 16 (and on the "
                "6560A 1 = 17; Holtek data books). The chip can't be read: this is the byte "
                "that was written to it.\n");
            if (ht_cfg)
                out_info("Prefetch: %s (config byte %02Xh, written with it).%s\n",
                    (ht_b ? ht_cfg & 0x20 : !(ht_cfg & 0x02)) ? "on" : "off", ht_cfg,
                    ht_b && (ht_cfg & 0x20) ? " Reads are slower with it on this chip; VLBPIO turns it off." : "");
        }
    } else {
        out_info("Not decoded yet for this chip.\n");
    }
    if (vp_for(name))
        out_info("VLBPIO set level %d since the last boot (VLBPIO=%s).\n", vp_level, getenv("VLBPIO") ? getenv("VLBPIO") : "");
    else if ((!strcmp(name, "sis") && sis_bios) || (!strcmp(name, "holtek") && ht_bios))
        out_info("The VLB Edition of MR BIOS set level %d at POST (I13's table); the byte is worked out "
            "as its vlbide works it out, at its fixed 33 MHz VL-bus clock.\n", vb_level);
}

/* Whether the chip a probe found serves channel 'sec' (0 primary 1F0h, 1
 * secondary 170h) with timing VLBPIO knows how to set; if not, 'why' says
 * why. VLBPIO sets the secondary on six chips only (docs\SECONDARY-PLAN.md):
 * QD6580, UM8672F, ATronics 2015PL, SiS VL-IDE, Lion3+ (whose second port
 * VLBPIO turns on) and W83759A. A QD6500 is set only when strapped to the
 * primary. */
static int chan_ok(const char *name, int sec, char *why)
{
    unsigned char t;
    why[0] = 0;
    if (!strcmp(name, "qdi") && !qdi_6580) {
        if (!sec && (qdi_cfg & 1)) return 1;            /* bit 0 set = 1F0h */
        if (sec) strcpy(why, "VLBPIO sets the QD6500 on the primary channel only");
        else strcpy(why, "this QD6500 is strapped to the secondary channel, 170h (config bit 0 = 0), "
            "which VLBPIO doesn't set");
        return 0;
    }
    if (!sec) return 1;
    if (!strcmp(name, "qdi")) {
        t = IN(qdi_base + 3);
        if (!(t & 1)) return 1;
        sprintf(why, "the QD6580's secondary channel is off (control register %02Xh, bit 0 set: jumper JP5)", t);
        return 0;
    }
    if (!strcmp(name, "umc")) {
        CLI();
        OUT(0x108, 0x5A); io_delay();
        OUT(0x108, 0xD4); io_delay(); t = IN(0x109); io_delay();
        OUT(0x108, 0xA5);
        STI();
        if (t & 0x04) return 1;
        sprintf(why, "the UM8672F's secondary channel is off (D4h = %02Xh, bit 2 clear)", t);
        return 0;
    }
    if (!strcmp(name, "2015pl") && pl_ip) {
        (void)IN(0x3F6); OUT(pl_ip, 4); (void)IN(0x3F6); t = IN(pl_dp);
        if (t & 0x20) return 1;
        sprintf(why, "the 2015PL's secondary channel is off (register 04h = %02Xh, bit 5 clear; the "
            "vendor driver's /2:ON sets it)", t);
        return 0;
    }
    if (!strcmp(name, "winbond") && wb_base && wb_a) {
        /* W83759A data sheet: 8Ch/8Dh and 8Eh/8Fh time the secondary's
         * drives. 81h bits 1-0 are probably the channels on (Linux reads
         * them so); the vendor's tools never change them. */
        OUT(wb_base + 4, 0x81); io_delay(); t = IN(wb_base + 8);
        if (t & 0x02) return 1;
        sprintf(why, "the W83759A's secondary channel looks off (81h = %02Xh, bit 1 clear)", t);
        return 0;
    }
    if (!strcmp(name, "sis")) return 1;                 /* no channel-on bit known */
    if (!strcmp(name, "lion3")) return 1;               /* VLBPIO turns the second port on */
    strcpy(why, "VLBPIO doesn't set this chip's secondary channel");
    return 0;
}

/* The chip a probe found, where it tells two apart; else the probe's name. */
static const char *exact_chip(const struct probe *p)
{
    if (!strcmp(p->name, "holtek")) return ht_b ? "Holtek HT-6560B" : "Holtek HT-6560A";
    if (!strcmp(p->name, "qdi")) return qdi_6580 ? "QDI Vision QD6580" : "QDI Vision QD6500";
    if (!strcmp(p->name, "winbond")) return wb_a ? "Winbond W83759A" : "Winbond W83759A (W83759 mode)";
    if (!strcmp(p->name, "promise")) return pr_630 ? "Promise PDC20630" : "Promise PDC20230C";
    return p->chip;
}

