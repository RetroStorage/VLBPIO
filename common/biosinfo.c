/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/*
 * biosinfo.c - who owns INT 13h, which option ROMs are present, and what
 * the BIOS can address on each hard disk. Used by IDETEST through probe.c:
 * #include it after wrap.c (the report's line types).
 *
 * Read-only, apart from INT 2Fh AH=13h, which is called twice so that DOS
 * ends up with the same handlers it had.
 *
 * Define BI_PIT_MODE2 first if the caller already runs timer channel 0 in
 * mode 2; otherwise the shadow test switches it to mode 2 and
 * back to mode 3 (the BIOS default).
 *
 * Define BI_VERBOSE as an expression (probe.c: IDETEST's /V) to print the
 * shadow test's read times.
 *
 *   bios_report(sectors80)  prints the "BIOS:" section. 'sectors80' is the
 *                           drive's own size for BIOS drive 80h from
 *                           IDENTIFY, or 0 if unknown.
 */
#include <dos.h>

#include <conio.h>
#if defined(__WATCOMC__)
#define BI_CLI() _disable()
#define BI_STI() _enable()
#define BI_IN(p) ((unsigned char)inp(p))
#define BI_OUT(p, v) outp((p), (v))
#else
#define BI_CLI() disable()
#define BI_STI() enable()
#define BI_IN(p) ((unsigned char)inportb(p))
#define BI_OUT(p, v) outportb((p), (unsigned char)(v))
#endif

#ifndef BI_VERBOSE
static int bi_quiet = 0;
#define BI_VERBOSE bi_quiet
#endif

#define BI_PB(lin) (*(unsigned char far *)MK_FP((unsigned)((lin) >> 4), (unsigned)((lin) & 15)))
#define BI_PW(seg, off) (*(unsigned far *)MK_FP((seg), (off)))

struct bi_rom { unsigned long at, size; };
static struct bi_rom bi_roms[16];
static int bi_nroms = 0;
/* The segment of an option ROM that isn't shadowed and handles INT 13h
 * below DOS (set by bios_report), or 0. Every BIOS disk call then runs
 * code fetched from the ROM chip, which is slow. */
static unsigned bi_i13_rom = 0;
/* The INT 13h handler below DOS (set by bios_report); read by QUAKECPY */
static unsigned bi_h13_seg = 0, bi_h13_off = 0;

/* Option ROMs: a 55h AAh header on a 2 KB boundary from C0000h to EFFFFh,
 * byte 2 = size in 512-byte blocks. */
static void bi_scan_roms(void)
{
    unsigned long a, sz;
    bi_nroms = 0;
    for (a = 0xC0000UL; a < 0xF0000UL; a += 0x800) {
        if (BI_PB(a) != 0x55 || BI_PB(a + 1) != 0xAA) continue;
        sz = (unsigned long)BI_PB(a + 2) * 512;
        if (!sz) continue;
        if (bi_nroms < 16) { bi_roms[bi_nroms].at = a; bi_roms[bi_nroms].size = sz; bi_nroms++; }
        a += ((sz + 0x7FF) & ~0x7FFUL) - 0x800;  /* skip the rest of this ROM */
    }
}

/* Shadow test: read up to 16 KB of the ROM and the same amount of
 * ordinary RAM, timed with timer channel 0 in mode 2 (0.838 us per count).
 * A ROM chip on the ISA bus costs at least about 360 ns more per word
 * than RAM (one 16-bit ISA cycle with a wait state; an 8-bit ROM about
 * 1.5 us). Shadow RAM costs at most about 200 ns more than conventional
 * memory: it is often not cached, while the conventional RAM the test
 * compares with is. So the test calls a ROM shadowed when it reads less
 * than 250 ns per word slower than RAM. (The first version compared the
 * two times, and a ROM had to read less than twice as slowly as RAM: an
 * uncached shadow copy could fail that.) */
static unsigned bi_sink;
static unsigned bi_count(void)
{
    unsigned char lo, hi;
    BI_OUT(0x43, 0x00);
    lo = BI_IN(0x40); hi = BI_IN(0x40);
    return ((unsigned)hi << 8) | lo;
}
static unsigned bi_time(unsigned seg, unsigned words)
{
    volatile unsigned far *p = (volatile unsigned far *)MK_FP(seg, 0);
    unsigned i, c0, c1, sum = 0;
    BI_CLI();
    c0 = bi_count();
    for (i = 0; i < words; i++) sum += p[i];
    c1 = bi_count();
    BI_STI();
    bi_sink = sum;
    return c0 - c1;                         /* mode 2 counts down */
}
static void bi_pit(int mode2)
{
#ifndef BI_PIT_MODE2
    BI_CLI();
    BI_OUT(0x43, mode2 ? 0x34 : 0x36);      /* channel 0, lo/hi, mode 2 or 3 */
    BI_OUT(0x40, 0); BI_OUT(0x40, 0);       /* divisor 65536: still 18.2 Hz */
    BI_STI();
#else
    (void)mode2;
#endif
}
/* 1 = shadowed, 0 = not. 'size' bytes from linear address 'at'; for the
 * 64 KB motherboard BIOS the top 16 KB (FC00h), which holds the BIOS code.
 * ns_rom/ns_ram get the read times per word. 16 KB of 8-bit ROM is about
 * 12 ms, well inside the timer's 55 ms period. */
static int bi_shadowed(unsigned long at, unsigned long size, unsigned *ns_rom, unsigned *ns_ram)
{
    unsigned words = (unsigned)((size > 16384UL ? 16384UL : size) / 2), rom, ram;
    if (size > 16384UL) at += size - 16384UL;
    (void)bi_time(0x1000, words);           /* get the loop itself into the cache */
    ram = bi_time(0x2000, words);
    rom = bi_time((unsigned)(at >> 4), words);
    *ns_rom = (unsigned)((unsigned long)rom * 838UL / words);
    *ns_ram = (unsigned)((unsigned long)ram * 838UL / words);
    return *ns_rom < *ns_ram + 250u;
}

/* First run of 10+ printable characters with 4+ letters in a ROM (usually
 * the vendor's name or copyright), up to 'max' characters. Shorter runs
 * are mostly code bytes that happen to be printable. */
static void bi_rom_text(const struct bi_rom *r, char *out, int max)
{
    unsigned long i, lim = r->size < 8192 ? r->size : 8192;
    int n = 0, letters = 0;
    for (i = 3; i < lim; i++) {
        unsigned char ch = BI_PB(r->at + i);
        if (ch >= 0x20 && ch < 0x7F) {
            if (n < max) out[n] = (char)ch;
            n++;
            if ((ch | 0x20) >= 'a' && (ch | 0x20) <= 'z') letters++;
        } else {
            if (n >= 10 && letters >= 4) break;
            n = 0; letters = 0;
        }
    }
    if (n < 10 || letters < 4) n = 0;
    if (n > max) n = max;
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
}

/* Name of the DOS memory block holding 'lin', or 0. */
static int bi_mcb_owner(unsigned long lin, char *out)
{
    union REGS r;
    struct SREGS s;
    unsigned mcb, owner, size, guard = 0;
    segread(&s);
    r.h.ah = 0x52;                          /* list of lists: ES:BX-2 = first MCB */
    int86x(0x21, &r, &r, &s);
    mcb = BI_PW(s.es, r.x.bx - 2);
    if (lin < (unsigned long)mcb * 16) { strcpy(out, "DOS"); return 1; }
    while (guard++ < 2000) {
        unsigned char sig = *(unsigned char far *)MK_FP(mcb, 0);
        if (sig != 'M' && sig != 'Z') return 0;
        owner = BI_PW(mcb, 1);
        size = BI_PW(mcb, 3);
        if (lin >= (unsigned long)(mcb + 1) * 16 && lin < (unsigned long)(mcb + 1 + size) * 16) {
            if (owner == 0) strcpy(out, "free memory");
            else if (owner == 8) strcpy(out, "DOS");
            else {
                unsigned char far *nm = (unsigned char far *)MK_FP(owner - 1, 8);
                int k;
                for (k = 0; k < 8 && nm[k] > 0x20 && nm[k] < 0x7F; k++) out[k] = (char)nm[k];
                out[k] = 0;
                if (!k) sprintf(out, "program at %04Xh", owner);
            }
            return 1;
        }
        if (sig == 'Z') return 0;
        mcb += size + 1;
    }
    return 0;
}

/* Describe what lives at seg:off. */
static void bi_owner(unsigned seg, unsigned off, char *out)
{
    unsigned long lin = (unsigned long)seg * 16 + off;
    unsigned memkb = BI_PW(0x40, 0x13), ebda = BI_PW(0x40, 0x0E);
    int i;
    char nm[24];

    if (lin >= 0x100000UL) { strcpy(out, "DOS in the HMA (DOS=HIGH)"); return; }
    if (lin >= 0xF0000UL) { strcpy(out, "motherboard BIOS"); return; }
    for (i = 0; i < bi_nroms; i++)
        if (lin >= bi_roms[i].at && lin < bi_roms[i].at + bi_roms[i].size) {
            sprintf(out, "%s at %04Xh", bi_roms[i].at == 0xC0000UL ? "video BIOS" : "option ROM",
                    (unsigned)(bi_roms[i].at >> 4));
            return;
        }
    if (bi_mcb_owner(lin, nm)) { strcpy(out, nm); return; }
    if (lin >= 0xE0000UL) { strcpy(out, "motherboard BIOS area"); return; }
    if (lin >= 0xA0000UL) { strcpy(out, "upper memory"); return; }
    if (ebda >= 0x8000 && lin >= (unsigned long)ebda * 16 && lin < 0xA0000UL) {
        strcpy(out, "extended BIOS data area"); return;
    }
    if (memkb < 640 && lin >= (unsigned long)memkb * 1024) {
        sprintf(out, "top of memory, %u KB reserved: disk overlay?", 640 - memkb);
        return;
    }
    strcpy(out, "conventional memory, owner unknown");
}

/* "528 MB" or "16.0 GB" (decimal) from a count of 512-byte sectors. */
static void bi_size(unsigned long sec, char *out)
{
    unsigned long mb = (sec / 1000000UL) * 512 + (sec % 1000000UL) * 512 / 1000000UL;
    if (mb >= 1000) sprintf(out, "%lu.%lu GB", mb / 1000, (mb % 1000) / 100);
    else sprintf(out, "%lu MB", mb);
}

static void bi_disk(unsigned char unit, unsigned long known)
{
    union REGS r;
    struct SREGS s;
    static unsigned char edd[0x42];
    unsigned cyls, heads, spt;
    unsigned long chs;
    char a[16], b[16], lb[12];

    r.h.ah = 0x08; r.h.dl = unit;
    int86(0x13, &r, &r);
    sprintf(lb, "Drive %02Xh", unit);
    if (r.x.cflag) { out_kv(lb, "no answer to INT 13h AH=08h"); return; }
    cyls = (r.h.ch | ((r.h.cl & 0xC0) << 2)) + 1;
    heads = r.h.dh + 1;
    spt = r.h.cl & 0x3F;
    chs = (unsigned long)cyls * heads * spt;
    bi_size(chs, a);
    out_kv(lb, "CHS %u/%u/%u = %s (%s)", cyls, heads, spt, a,
             heads > 16 ? "translated: 8.4 GB CHS limit" : "16 heads, no translation: 528 MB limit");

    r.h.ah = 0x41; r.x.bx = 0x55AA; r.h.dl = unit;
    int86(0x13, &r, &r);
    if (r.x.cflag || r.x.bx != 0xAA55 || !(r.x.cx & 1)) {
        if (known) {
            bi_size(known, b);
            if (chs > known + known / 50)        /* more than 2% past the end of the drive */
                out_more("LBA BIOS: No. WARNING: the BIOS geometry (%s) is bigger than the "
                         "drive (%s): the CMOS drive type is set for another drive\n", a, b);
            else
                out_more("LBA BIOS: No. The BIOS reaches %s of the drive's %s\n", a, b);
        } else out_more("LBA BIOS: No (no INT 13h extensions)\n");
        return;
    }
    {
        unsigned char ver = r.h.ah;
        const char *vs = ver == 0x01 ? "1.x" : ver == 0x20 ? "2.0" : ver == 0x21 ? "1.1" :
                         ver == 0x30 ? "3.0" : "?";
        unsigned long tot = 0;
        segread(&s);
        memset(edd, 0, sizeof edd);
        edd[0] = 0x1A;
        r.h.ah = 0x48; r.h.dl = unit; r.x.si = FP_OFF((void far *)edd);
        s.ds = FP_SEG((void far *)edd);
        int86x(0x13, &r, &r, &s);
        if (!r.x.cflag && !edd[0x14] && !edd[0x15] && !edd[0x16] && !edd[0x17])
            tot = (unsigned long)edd[0x10] | ((unsigned long)edd[0x11] << 8) |
                  ((unsigned long)edd[0x12] << 16) | ((unsigned long)edd[0x13] << 24);
        if (tot) {
            bi_size(tot, b);
            out_more("LBA BIOS: Yes, EDD %s (%02Xh), %lu sectors = %s\n", vs, ver, tot, b);
        } else
            out_more("LBA BIOS: Yes, EDD %s (%02Xh)\n", vs, ver);
    }
}

/* Douglar's VLB Edition of MR BIOS (../BIOS): the Storage page's settings
 * from CMOS, and what POST and the BIOS's own INT 13h (I13, BIOS/i13)
 * set, from I13's drive table. Prints nothing on any other BIOS. The
 * layouts are the BIOS's (BIOS/README.md, i13.asm): the table starts with
 * the signature "V3", "V4" or "V5", a drive count, a byte (0; in "V5" the
 * VL-bus clock in MHz POST timed the chip for), the chip as POST set it
 * (the AX, DX, BX it gave vlbide's VLB_SetPio; "V4" and "V5" add a
 * word, the secondary channel's BX, set if its BH bit 4 is), then one
 * 16h-byte entry per drive found, in BIOS drive order. */
static const char *bi_vlb_names[16] = {
    "QDI QD6500/6580", "Appian ADI/2", "VIA VT83C461", "VIA VT82C496G",
    "CMD 640", "Dataworld ADD2", "UMC UM8672F", "Holtek HT-6560",
    "Lion3+", "SiS VL-IDE", "OPTi 82C611", "Promise PDC20x30",
    "Opus VIC-X", "Winbond W83759A", "ATronics 2015PL", "SiS 85C407"
};
static const char *bi_vlb_lvl[6] = { "0 (slowest)", "1", "2", "3", "4", "4+" };

static unsigned char bi_cmos(unsigned char reg)
{
    unsigned char v;
    BI_CLI();
    BI_OUT(0x70, reg);
    v = BI_IN(0x71);
    BI_STI();
    return v;
}

/* 1 if the bytes at linear address 'lin' are the string 's' */
static int bi_at(unsigned long lin, const char *s)
{
    for (; *s; s++, lin++)                  /* BI_PB uses its argument twice: no lin++ in it */
        if (BI_PB(lin) != (unsigned char)*s) return 0;
    return 1;
}

/* A chip id from the BIOS (I13's table, CMOS 3Eh) in the numbering above.
 * A build can leave chips out of vlbide (since 2026-12-11: the VT82C496G,
 * VIC-X and 85C407), which moves the ids after them down. The BIOS keeps
 * the names of the chips it has as Pascal strings in its own order, from
 * the QDI's (in F000h, near 0160h): the id's name there gives its place
 * above. If they aren't found, the id is taken as it is. */
static unsigned long bi_vlb_nm = 1;     /* the names' linear address; 0 not found, 1 not looked for */
static unsigned bi_vlb_id(unsigned id)
{
    unsigned long a;
    unsigned i, k, len;
    if (bi_vlb_nm == 1) {
        for (a = 0xF0000UL; a < 0xFFFF0UL; a++)
            if (BI_PB(a) == 15 && bi_at(a + 1, "QDI QD6500/6580")) break;
        bi_vlb_nm = a < 0xFFFF0UL ? a : 0;
    }
    if (id >= 16 || !bi_vlb_nm) return id;
    for (i = 0, a = bi_vlb_nm; ; i++) {
        len = BI_PB(a);
        if (len == 0 || len > 17) return id;
        if (i == id) break;
        a += len + 1;
    }
    for (k = 0; k < 16; k++)
        if (strlen(bi_vlb_names[k]) == len && bi_at(a + 1, bi_vlb_names[k])) return k;
    return id;
}

/* The chip's name; with the probe's info byte (info_ok), the Holtek and
 * Promise variants as the BIOS names them */
static void bi_vlb_chip(unsigned id, unsigned info, int info_ok, char *out)
{
    if (id >= 16) { sprintf(out, "chip id %u", id); return; }
    if (info_ok && id == 7) { strcpy(out, (info & 2) ? "Holtek HT-6560B" : "Holtek HT-6560A"); return; }
    if (info_ok && id == 11) { strcpy(out, (info & 1) ? "Promise PDC20630" : "Promise PDC20230C"); return; }
    strcpy(out, bi_vlb_names[id]);
}

/* Where I13's drive entries start: 0Ah in a "V3" table, 0Ch in a "V4" or "V5" */
static unsigned bi_i13_drv(unsigned seg)
{
    return BI_PW(seg, 0) == 0x3356 ? 0x0A : 0x0C;
}

/* 1 if the paragraph 'seg' holds a plausible I13 table */
static int bi_i13_table(unsigned seg)
{
    unsigned long b = (unsigned long)seg << 4;
    unsigned n, i;
    if (BI_PW(seg, 0) != 0x3356 && BI_PW(seg, 0) != 0x3456 && BI_PW(seg, 0) != 0x3556) return 0;  /* "V3"-"V5" */
    n = BI_PB(b + 2);
    if (n > 4) return 0;
    if (BI_PW(seg, 0) == 0x3556 ? BI_PB(b + 3) < 25 || BI_PB(b + 3) > 50 : BI_PB(b + 3) != 0) return 0;
    if (BI_PB(b + 4) != 0xFF && BI_PB(b + 4) >= 16) return 0;
    for (i = 0; i < n; i++) {
        unsigned d = bi_i13_drv(seg) + i * 0x16;
        if (BI_PW(seg, d) != 0x1F0 && BI_PW(seg, d) != 0x170) return 0;
        if (BI_PB(b + d + 2) != 0xA0 && BI_PB(b + d + 2) != 0xB0) return 0;
        if (BI_PB(b + d + 4) < 1 || BI_PB(b + d + 4) > 64) return 0;
    }
    return 1;
}

/* The VLB Edition and I13's table, looked for once: bi_vlb_ed is 1 on the
 * VLB Edition, bi_vlb_tab the table's paragraph (0 if not found). The
 * table is in the BIOS's shadow copy (a paragraph in F000h), else in the
 * 1 KB I13 took from the top of base memory, looked for as I13 looks for
 * it. */
static int bi_vlb_ed = -1;
static unsigned bi_vlb_tab = 0;
static void bi_vlb_find(void)
{
    unsigned long a;
    unsigned seg;
    if (bi_vlb_ed >= 0) return;
    bi_vlb_ed = 0;
    /* the VLB Edition names itself in setup's top line */
    for (a = 0xF0000UL; a < 0xFFFF0UL; a++)
        if (BI_PB(a) == 'V' && bi_at(a, "VLB Edition ")) break;
    if (a >= 0xFFFF0UL) return;
    bi_vlb_ed = 1;
    for (seg = 0xF000; seg < 0xFFFF; seg++)
        if (bi_i13_table(seg)) { bi_vlb_tab = seg; return; }
    for (seg = BI_PW(0x40, 0x13) * 64u; seg && seg < 0xA000; seg += 64)
        if (bi_i13_table(seg)) { bi_vlb_tab = seg; return; }
}

/* What the VLB Edition set the chip to at POST: 1 if it set chip 'id'
 * (vlbide's numbering), with VLB_SetPio's BL (level 0-5) and BH (bit 0
 * master PIO 3+, bit 1 slave PIO 3+, bit 2 IORDY). Read by the probes when
 * VLBPIO hasn't left a setting (see vp_for in detect.c). */
static int bi_vlb_post(unsigned id, unsigned char *bl, unsigned char *bh)
{
    unsigned long tb;
    bi_vlb_find();
    if (!bi_vlb_tab) return 0;
    tb = (unsigned long)bi_vlb_tab << 4;
    if (bi_vlb_id(BI_PB(tb + 4)) != id || BI_PB(tb + 8) > 5) return 0;
    *bl = BI_PB(tb + 8); *bh = BI_PB(tb + 9);
    return 1;
}

/* The VL-bus clock in MHz the VLB Edition timed the chip for: a "V5"
 * table's; older builds took 33 MHz always */
static unsigned bi_vlb_mhz(void)
{
    bi_vlb_find();
    if (!bi_vlb_tab || BI_PW(bi_vlb_tab, 0) != 0x3556) return 33;
    return BI_PB(((unsigned long)bi_vlb_tab << 4) + 3);
}

/* The same for the secondary channel: 1 if a "V4" or "V5" table says POST set
 * chip 'id''s secondary (BH bit 4), with its BL and BH */
static int bi_vlb_post2(unsigned id, unsigned char *bl, unsigned char *bh)
{
    unsigned long tb;
    bi_vlb_find();
    if (!bi_vlb_tab || bi_i13_drv(bi_vlb_tab) != 0x0C) return 0;
    tb = (unsigned long)bi_vlb_tab << 4;
    if (bi_vlb_id(BI_PB(tb + 4)) != id || !(BI_PB(tb + 0x0B) & 0x10) || BI_PB(tb + 0x0A) > 5) return 0;
    *bl = BI_PB(tb + 0x0A); *bh = BI_PB(tb + 0x0B);
    return 1;
}

static int bi_brief = 0;                /* 1: the short form, for VLBPIO's info page */
static void bi_vlbbios(void)
{
    unsigned long tb = 0;
    unsigned tab, i, n = 0, n32 = 0, port = 0;
    unsigned char c3d, c3e, card, lvl, id = 0xFF, info = 0, bl = 0, bh = 0, bl2 = 0, bh2 = 0;
    char nm[24], fl[48], tx[40];
    const char *ctl;

    bi_vlb_find();
    if (!bi_vlb_ed) return;
    tab = bi_vlb_tab;
    if (tab) {
        tb = (unsigned long)tab << 4;
        id = (unsigned char)bi_vlb_id(BI_PB(tb + 4)); info = BI_PB(tb + 5);
        port = BI_PW(tab, 6);
        bl = BI_PB(tb + 8); bh = BI_PB(tb + 9);
        n = BI_PB(tb + 2);
        for (i = 0; i < n; i++) if (BI_PB(tb + bi_i13_drv(tab) + i * 0x16 + 3) & 4) n32++;
        if (bi_i13_drv(tab) == 0x0C) { bl2 = BI_PB(tb + 0x0A); bh2 = BI_PB(tb + 0x0B); }
    }

    /* The Storage page's controller settings (CMOS 3Eh, 3Dh bits 0-2), each
     * with what POST did with it (I13's table) */
    c3e = bi_cmos(0x3E); c3d = bi_cmos(0x3D);
    card = (unsigned char)(c3e & 31); lvl = (unsigned char)(c3d & 7);
    ctl = card == 30 ? "Disabled" : card > 16 ? "Legacy" : "Autodetect";
    if (!tab) strcpy(tx, card == 30 ? "no INT 13h for the drives" : "I13's drive table not found");
    else if (id == 0xFF) strcpy(tx, (c3e & 0x80) ? "no controller found" : "no chip set up (legacy)");
    else {
        bi_vlb_chip(id, info, 1, nm);
        sprintf(tx, "%s at %03Xh", nm, port);
    }
    out_kv("VLB BIOS", "%s; POST: %s\n", ctl, tx);

    if (tab && id != 0xFF) {
        fl[0] = 0;
        if (bh & 1) strcat(fl, ", master PIO 3+");
        if (bh & 2) strcat(fl, ", slave PIO 3+");
        if (bh & 4) strcat(fl, ", IORDY");
        if (bi_brief)
            out_kv("PIO", "%s; POST: %s%s, %u MHz VL-bus\n", lvl == 0 ? "Auto" : lvl <= 6 ? bi_vlb_lvl[lvl - 1] : "?",
                   bl <= 5 ? bi_vlb_lvl[bl] : "?", fl, bi_vlb_mhz());
        else
            out_kv("PIO", "%s; POST: %s%s, for a %u MHz VL-bus%s\n", lvl == 0 ? "Auto" : lvl <= 6 ? bi_vlb_lvl[lvl - 1] : "?",
               bl <= 5 ? bi_vlb_lvl[bl] : "?", fl, bi_vlb_mhz(),
               BI_PW(tab, 0) == 0x3556 ? "" : " (this BIOS build always takes 33)");
        if (bi_i13_drv(tab) == 0x0C) {
            fl[0] = 0;
            if (bh2 & 1) strcat(fl, ", master PIO 3+");
            if (bh2 & 2) strcat(fl, ", slave PIO 3+");
            if (bh2 & 4) strcat(fl, ", IORDY");
            if (bh2 & 0x10) out_kv("Secondary", "POST: %s%s\n", bl2 <= 5 ? bi_vlb_lvl[bl2] : "?", fl);
            else if (bi_brief) out_kv("Secondary", "not set at POST\n");
            else out_kv("Secondary", "not set at POST: no ATA drive there, or the BIOS doesn't time this chip's secondary\n");
        }
    } else
        out_kv("PIO", "%s; POST: no chip timing set\n", lvl == 0 ? "Auto" : lvl <= 6 ? bi_vlb_lvl[lvl - 1] : "?");
    if (bi_brief) {
        out_kv_open("Prefetch"); say("%s; 32-bit: %s", (c3e & 0x40) ? "Off" : "On", (c3e & 0x20) ? "On" : "Off");
        if (n) say(", used on %u of %u drives\n", n32, n); else say("; no drives\n");
    } else out_kv("Prefetch", "%s\n", (c3e & 0x40) ? "Off" : "On");
    if (bi_brief) ;
    else if (!n) out_kv("32-bit", "%s; no drives\n", (c3e & 0x20) ? "On" : "Off");
    else out_kv("32-bit", "%s; I13 runs %u of %u drives 32-bit\n", (c3e & 0x20) ? "On" : "Off", n32, n);

    /* where POST didn't do what setup asks */
    if (card >= 1 && card <= 16 && tab && id != bi_vlb_id(card - 1u)) {
        bi_vlb_chip(bi_vlb_id(card - 1u), 0, 0, nm);
        if (bi_brief) out_info("POST didn't set up the %s found last time.", nm);
        else out_info("POST didn't set up the %s found last time: it wasn't found this boot (legacy mode), or failed the controller test.", nm);
    } else if (lvl >= 1 && lvl <= 6 && tab && id != 0xFF && bl != lvl - 1)
        out_info("POST set PIO %s, not setup's %s.", bl <= 5 ? bi_vlb_lvl[bl] : "?", bi_vlb_lvl[lvl - 1]);
    if ((c3e & 0x20) && card != 30 && n && !n32)
        if (bi_brief) out_info("Setup has 32-bit on, but POST's test turned it off.");
        else out_info("Setup has 32-bit on, but I13 runs every drive 16-bit: the controller test or I13's 32-bit check turned it off.");
}

static void bios_report(unsigned long sectors80)
{
    union REGS r;
    struct SREGS s;
    unsigned v_seg = BI_PW(0, 0x4E), v_off = BI_PW(0, 0x4C), i, ndisk;
    char who[64], txt[40], line[100];
    int sh[17];
    unsigned ns_rom[17], ns_ram[17];
    unsigned long h13 = ((unsigned long)v_seg << 4) + v_off;   /* the handler below DOS */

    bi_h13_seg = v_seg; bi_h13_off = v_off;
    bi_scan_roms();
    out_blank(); out_sect("BIOS:");
    bi_owner(v_seg, v_off, who);
    out_kv("INT 13h", "%04X:%04X, %s\n", v_seg, v_off, who);

    /* DOS 3.2+: INT 2Fh AH=13h swaps the handler DOS calls (DS:DX) and the
     * one restored at shutdown (ES:BX), returning the old ones. Call it
     * once to read them, again to put them back. */
    r.h.ah = 0x30;
    int86(0x21, &r, &r);
    if (r.h.al > 3 || (r.h.al == 3 && r.h.ah >= 20)) {
        unsigned ds1, dx1, es1, bx1;
        segread(&s);
        BI_CLI();
        r.h.ah = 0x13; s.ds = v_seg; r.x.dx = v_off; s.es = v_seg; r.x.bx = v_off;
        int86x(0x2F, &r, &r, &s);
        ds1 = s.ds; dx1 = r.x.dx; es1 = s.es; bx1 = r.x.bx;
        r.h.ah = 0x13; s.ds = ds1; r.x.dx = dx1; s.es = es1; r.x.bx = bx1;
        int86x(0x2F, &r, &r, &s);
        BI_STI();
        segread(&s);
        bi_owner(ds1, dx1, who);
        out_kv("Below DOS", "%04X:%04X, %s\n", ds1, dx1, who);
        h13 = ((unsigned long)ds1 << 4) + dx1;
        bi_h13_seg = ds1; bi_h13_off = dx1;
        if (es1 != ds1 || bx1 != dx1) {
            bi_owner(es1, bx1, who);
            out_kv("At boot", "%04X:%04X, %s\n", es1, bx1, who);
        }
    }

    /* Option ROMs (C000h is the video BIOS on every PC), then the
     * motherboard BIOS at F000h with its date from F000:FFF5. */
    bi_pit(1);
    for (i = 0; i < (unsigned)bi_nroms; i++)
        sh[i] = bi_shadowed(bi_roms[i].at, bi_roms[i].size, &ns_rom[i], &ns_ram[i]);
    sh[16] = bi_shadowed(0xF0000UL, 0x10000UL, &ns_rom[16], &ns_ram[16]);
    bi_pit(0);
    bi_i13_rom = 0;
    for (i = 0; i < (unsigned)bi_nroms; i++)
        if (!sh[i] && h13 >= bi_roms[i].at && h13 < bi_roms[i].at + bi_roms[i].size)
            bi_i13_rom = (unsigned)(bi_roms[i].at >> 4);
    for (i = 0; i <= (unsigned)bi_nroms; i++) {
        int n, mb = (i == (unsigned)bi_nroms);
        unsigned long at = mb ? 0xF0000UL : bi_roms[i].at, size = mb ? 0x10000UL : bi_roms[i].size;
        /* "32KB @ C000h in RAM; Video BIOS "...": in RAM = shadowed */
        n = sprintf(line, "%2luKB @ %04Xh in %s; ",
                    size / 1024, (unsigned)(at >> 4), sh[mb ? 16 : i] ? "RAM" : "ROM");
        if (mb) {
            int k;
            n += sprintf(line + n, "Motherboard BIOS, ");
            for (k = 0; k < 8; k++) {
                unsigned char ch = BI_PB(0xFFFF5UL + k);
                line[n++] = (char)(ch >= 0x20 && ch < 0x7F ? ch : '?');
            }
            line[n] = 0;
        } else {
            n += sprintf(line + n, at == 0xC0000UL ? "Video BIOS" : "Option ROM");
            bi_rom_text(&bi_roms[i], txt, 39);
            if (txt[0]) n += sprintf(line + n, " \"%s\"", txt);
        }
        if (n > WRAP_COLS - OUT_DATA) { line[WRAP_COLS - OUT_DATA - 1] = '"'; line[WRAP_COLS - OUT_DATA] = 0; }
        if (i) out_more("%s", line); else out_kv("ROMs", "%s", line);
        if (BI_VERBOSE)
            out_more("read time: ROM %u ns per word, RAM %u ns per word\n",
                     ns_rom[mb ? 16 : i], ns_ram[mb ? 16 : i]);
    }

    if (bi_i13_rom)
        out_info("INT 13h runs from the option ROM at %04Xh, which isn't shadowed, "
                 "so BIOS disk calls are slow. Shadow it in the BIOS setup.", bi_i13_rom);
    ndisk = *(unsigned char far *)MK_FP(0x40, 0x75);
    if (ndisk > 4) ndisk = 4;
    for (i = 0; i < ndisk; i++) bi_disk((unsigned char)(0x80 + i), i == 0 ? sectors80 : 0);
    if (!ndisk) out_kv("Hard disks", "none known to the BIOS\n");
    bi_vlbbios();
}
