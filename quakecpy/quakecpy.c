/* quakecpy.c - QUAKECPY.EXE: times a tree copy, as a disk benchmark.
 *
 *   QUAKECPY [source [dest [note]]] [/LOG:file] [/NOVLB] [/Y]
 *
 *   source  default C:\BENCHES\MARKS\QUAKES
 *   dest    default C:\TEMP. Made if it isn't there; never emptied
 *   note    free text for the log; the rest of the line, quotes optional
 *
 *   1. Makes the dest folder if it isn't there. If it holds names the source
 *      has (a copy left by a run that stopped), deletes those, and only
 *      those, after asking unless /Y is given.
 *   2. Copies the source with all its subdirectories into it.
 *   3. Reports how long step 2 took, and the files, bytes and KB/s.
 *   4. Deletes the copy: in the dest, only the names the source has, and
 *      the dest itself if step 1 made it. Also done when the copy fails.
 *   5. With /LOG, appends one CSV line, after a header row if the file is
 *      new or empty:
 *      date,time,source,dest,files,dirs,bytes,seconds,kb_per_s,cpu,bus_mhz,
 *      l1_kb,mem_read_kbs,mem_write_kbs,int13_vector,int13_handler,int13_rom,
 *      controller,active_clk,recovery_clk,pio_level,level_from,prefetch,
 *      posted_writes,note
 *
 * First it shows the PC and who handles INT 13h, with IDETEST's code
 * (common\sysinfo.c, biosinfo.c): int13_vector is what the vector points at,
 * int13_handler the one DOS itself calls, and int13_rom whether that one runs
 * from a ROM copied to RAM (shadowed), from the ROM chip (not shadowed) or
 * isn't in a ROM (not ROM). A ROM counts as shadowed when it reads less than
 * 250 ns a word slower than RAM.
 *
 * Then the VL-bus IDE card, with IDETEST's probes (common\detect.c), and what
 * VLBPIO set since the last boot, from its variable VLBPIO=. When that names
 * a chip only its probe runs, the others only if it isn't found. active_clk
 * and recovery_clk are the primary master's, empty when the chip can't be
 * read. pio_level is VLBPIO's for that chip (level_from VLBPIO), else the one the VLB
 * Edition BIOS set at POST (BIOS); prefetch and posted_writes are on or off
 * when VLBPIO= says. /NOVLB skips the probes. The Holtek chips are looked for
 * only when VLBPIO= or the VLB Edition BIOS gives their timing: they can't be
 * read, and the probe would leave them at the slowest.
 *
 * With /LOG, when no chip was found and someone is at the keyboard, it asks
 * which card it is and how its jumpers are set, with IDETEST's questions
 * (common\jumpers.c). The answers go into the controller column. /NOVLB skips
 * them too.
 *
 * Refused: a drive's root as dest, and a dest that holds the source or lies
 * in it.
 *
 * Hidden, system and read-only files are copied too; each copy keeps its
 * date, time and attributes. Step 2 starts on a timer tick and ends after a
 * DOS disk reset (INT 21h 0Dh), so a write-behind cache such as SMARTDRV has
 * to finish writing inside the timed part. Timing is the BIOS tick count
 * (18.2 a second, 55 ms each). Exit code 0 when it worked, 1 on any error.
 * Nothing in the dest is deleted but the copy's own names.
 *
 * Build (Open Watcom, in quakecpy\):
 *   wcl -bt=dos -ms -0 -os -wx -q -k4096 quakecpy.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <dos.h>
#include <i86.h>
#include <conio.h>
#include <ctype.h>
#include <io.h>

/* IDETEST's report code, in this object: the INT 13h owner, ROMs and shadow
 * test, CPU, clock, bus and memory, and the VL-bus card probes. */
#define PROBE_LIB
#define NO_XTIDE
void it_log(const char *s) { (void)s; }		/* no text log here */
void it_flush(void) { }
#include "../common/probe.c"
#include "../common/jumpers.c"		/* the cards no probe finds, and their jumper questions */

#define SRC "C:\\BENCHES\\MARKS\\QUAKES"
#define DST "C:\\TEMP"

#define A_RDONLY 0x01
#define A_HIDDEN 0x02
#define A_SYSTEM 0x04
#define A_SUBDIR 0x10
#define A_ARCH   0x20
#define FIND_ALL (A_RDONLY | A_HIDDEN | A_SYSTEM | A_SUBDIR | A_ARCH)

#define BIGBUF   0xFE00u			/* 127 sectors, from DOS memory */
#define PATHMAX  160
#define TICKS_PER_DAY 0x1800B0UL

#pragma pack(1)
struct dta {						/* the DOS find-first/next area */
	char          reserved[21];
	unsigned char attrib;
	unsigned      time;
	unsigned      date;
	unsigned long size;
	char          name[13];
};
#pragma pack()

static char __far *buf;
static unsigned bufsize;
static unsigned long nfiles, ndirs, nbytes;

static void cleanup(void);

static void fail(const char *what, const char *path, unsigned err)
{
	printf("\nQUAKECPY: %s %s failed", what, path);
	if (err)
		printf(", DOS error %u", err);
	printf("\n");
	cleanup();						/* what was copied so far */
	exit(1);
}

/* INT 21h with DS:DX = path. Returns 0, or the DOS error code. */
static unsigned dos_path(unsigned char fn, const char *path)
{
	union REGS r;
	r.h.ah = fn;
	r.h.al = 0;
	r.x.cx = 0;
	r.x.dx = (unsigned)path;
	intdos(&r, &r);
	return r.x.cflag ? r.x.ax : 0;
}
#define dos_mkdir(p)  dos_path(0x39, p)
#define dos_rmdir(p)  dos_path(0x3A, p)
#define dos_delete(p) dos_path(0x41, p)

/* Find first (pat != NULL) or next, always pointing DOS at this level's DTA
 * first, so a recursive call can't disturb the search it returns to. */
static unsigned find(struct dta *f, const char *pat)
{
	union REGS r;
	r.h.ah = 0x1A;
	r.x.dx = (unsigned)f;
	intdos(&r, &r);
	if (pat) {
		r.h.ah = 0x4E;
		r.x.cx = FIND_ALL;
		r.x.dx = (unsigned)pat;
	} else
		r.h.ah = 0x4F;
	intdos(&r, &r);
	return r.x.cflag ? r.x.ax : 0;
}

static int is_dots(const char *n)
{
	return n[0] == '.' && (n[1] == 0 || (n[1] == '.' && n[2] == 0));
}

/* Deletes from dst only what the source holds: for each file and folder in
 * src, the one of the same name in dst. Something of another name, or a
 * folder that still holds one, is left in place. Both are PATHMAX buffers,
 * restored on return. Returns how many could not be deleted; it never calls
 * fail(), since fail() calls it. */
static unsigned remove_copy(char *src, char *dst)
{
	struct dta f;
	size_t sl = strlen(src), dl = strlen(dst);
	unsigned r, left = 0, attr;

	if (sl + 14 >= PATHMAX || dl + 14 >= PATHMAX)
		return 1;
	strcpy(src + sl, "\\*.*");
	for (r = find(&f, src); r == 0; r = find(&f, NULL)) {
		if (is_dots(f.name))
			continue;
		src[sl] = '\\';
		strcpy(src + sl + 1, f.name);
		dst[dl] = '\\';
		strcpy(dst + dl + 1, f.name);
		if (_dos_getfileattr(dst, &attr) != 0)
			continue;				/* not there: never copied */
		if ((f.attrib & A_SUBDIR) && (attr & A_SUBDIR)) {
			left += remove_copy(src, dst);
			r = dos_rmdir(dst);
		} else if (!(f.attrib & A_SUBDIR) && !(attr & A_SUBDIR)) {
			if (attr & (A_RDONLY | A_HIDDEN | A_SYSTEM))
				_dos_setfileattr(dst, 0);
			r = dos_delete(dst);
		} else
			r = 5;					/* a file where a folder was, or so */
		if (r) {
			printf("QUAKECPY: couldn't delete %s, DOS error %u\n", dst, r);
			left++;
		}
	}
	src[sl] = dst[dl] = 0;
	return left;
}

/* The cleanup: what copy_tree put in the dest, then the dest itself if
 * QUAKECPY made it. Armed just before the copy starts. */
static char c_src[PATHMAX], c_dst[PATHMAX];
static int c_armed, c_made;

static void cleanup(void)
{
	unsigned left;

	if (!c_armed)
		return;
	c_armed = 0;
	printf("Deleting the copy in %s ...\n", c_dst);
	left = remove_copy(c_src, c_dst);
	if (c_made && left == 0 && dos_rmdir(c_dst) != 0)
		printf("QUAKECPY: %s isn't empty, left in place\n", c_dst);
	if (left)
		printf("QUAKECPY: %u files or folders of the copy are left in %s\n",
			   left, c_dst);
}

/* How many of the source's top-level names are already in dst. */
static unsigned leftovers(char *src, char *dst)
{
	struct dta f;
	size_t sl = strlen(src), dl = strlen(dst);
	unsigned r, n = 0, attr;

	strcpy(src + sl, "\\*.*");
	for (r = find(&f, src); r == 0; r = find(&f, NULL)) {
		if (is_dots(f.name))
			continue;
		dst[dl] = '\\';
		strcpy(dst + dl + 1, f.name);
		if (_dos_getfileattr(dst, &attr) == 0)
			n++;
	}
	src[sl] = dst[dl] = 0;
	return n;
}

static void copy_file(const char *src, const char *dst, const struct dta *f)
{
	int in, out;
	unsigned r, got, put;

	if ((r = _dos_open(src, 0, &in)) != 0)
		fail("open", src, r);
	if ((r = _dos_creat(dst, 0, &out)) != 0)
		fail("create", dst, r);
	for (;;) {
		if ((r = _dos_read(in, buf, bufsize, &got)) != 0)
			fail("read", src, r);
		if (got == 0)
			break;
		if ((r = _dos_write(out, buf, got, &put)) != 0)
			fail("write", dst, r);
		if (put != got)
			fail("write (disk full?)", dst, 0);
		nbytes += got;
		if (got < bufsize)
			break;
	}
	_dos_setftime(out, f->date, f->time);
	_dos_close(in);
	if ((r = _dos_close(out)) != 0)
		fail("close", dst, r);
	if (f->attrib & (A_RDONLY | A_HIDDEN | A_SYSTEM))
		_dos_setfileattr(dst, f->attrib & (A_RDONLY | A_HIDDEN | A_SYSTEM | A_ARCH));
	nfiles++;
}

/* Copies everything inside src into dst (both PATHMAX buffers, restored). */
static void copy_tree(char *src, char *dst)
{
	struct dta f;
	size_t sl = strlen(src), dl = strlen(dst);
	unsigned r;

	if (sl + 14 >= PATHMAX || dl + 14 >= PATHMAX)
		fail("path too long:", src, 0);
	strcpy(src + sl, "\\*.*");
	for (r = find(&f, src); r == 0; r = find(&f, NULL)) {
		if (is_dots(f.name))
			continue;
		src[sl] = '\\';
		strcpy(src + sl + 1, f.name);
		dst[dl] = '\\';
		strcpy(dst + dl + 1, f.name);
		if (f.attrib & A_SUBDIR) {
			if ((r = dos_mkdir(dst)) != 0)
				fail("make directory", dst, r);
			ndirs++;
			copy_tree(src, dst);
		} else
			copy_file(src, dst, &f);
	}
	src[sl] = dst[dl] = 0;
	if (r != 18 && r != 2)			/* 18: no more files; 2: none at all */
		fail("search", src, r);
}

static void usage(void)
{
	printf("QUAKECPY [source [dest [note]]] [/LOG:file] [/NOVLB] [/Y]\n\n"
		   "Times the copy of a folder with all its subfolders.\n\n"
		   "source     default %s\n"
		   "dest       default %s. The copy is deleted at the end\n"
		   "note       free text for the log\n"
		   "/LOG:file  append one CSV line to file, after a header row if it's empty:\n"
		   "           date,time,source,dest,files,dirs,bytes,seconds,kb_per_s,cpu,\n"
		   "           bus_mhz,l1_kb,mem_read_kbs,mem_write_kbs,int13_vector,\n"
		   "           int13_handler,int13_rom,controller,active_clk,recovery_clk,\n"
		   "           pio_level,level_from,prefetch,posted_writes,note\n"
		   "/NOVLB     don't look for a VL-bus IDE card or ask which one it is\n"
		   "/Y         delete a copy an earlier run left in dest without asking\n",
		   SRC, DST);
}

/* The full path of p, in upper case and with no \ at the end (INT 21h 60h:
 * relative paths and SUBST drives resolved). out holds PATHMAX. */
static void full_path(const char *p, char *out)
{
	static char tmp[128];
	union REGS r;
	struct SREGS s;
	size_t n = strlen(p);

	if (n == 0 || n > 100)
		fail("resolving the path", p, 0);
	strcpy(tmp, p);
	if (n > 1 && tmp[n - 1] == '\\' && tmp[n - 2] != ':')
		tmp[n - 1] = 0;
	segread(&s);
	s.es = s.ds;
	r.h.ah = 0x60;
	r.x.si = (unsigned)tmp;
	r.x.di = (unsigned)out;
	intdosx(&r, &r, &s);
	if (r.x.cflag)
		fail("resolving the path", p, r.x.ax);
	strupr(out);
	n = strlen(out);
	if (n && out[n - 1] == '\\')
		out[n - 1] = 0;
}

/* 1 if path a is folder b or something in it */
static int inside(const char *a, const char *b)
{
	size_t n = strlen(b);
	return !strncmp(a, b, n) && (a[n] == 0 || a[n] == '\\');
}

/* One CSV text field, quoted, a quote inside it doubled */
static void csv_text(FILE *f, const char *s)
{
	putc('"', f);
	for (; *s; s++) {
		if (*s == '"')
			putc('"', f);
		putc(*s, f);
	}
	putc('"', f);
}

static char h_vec[88], h_dos[132];
static const char *h_rom = "not ROM";

/* "F000:E3FE motherboard BIOS" */
static void who_at(unsigned seg, unsigned off, char *out)
{
	char who[64];
	bi_owner(seg, off, who);
	sprintf(out, "%04X:%04X %s", seg, off, who);
}

/* The PC and the INT 13h handler, shown and kept for the log. Runs before the
 * copy: it uses the timer and the free memory, and puts both back. */
static void system_info(void)
{
	unsigned v_seg = BI_PW(0, 0x4E), v_off = BI_PW(0, 0x4C), a, b;
	unsigned long lin;
	char txt[40];
	int i, sh = -1;

	out_muted = 1;
	bi_pit(1); sys_report(); bi_pit(0);
	bios_report(0);
	out_muted = 0;

	who_at(v_seg, v_off, h_vec);
	who_at(bi_h13_seg, bi_h13_off, h_dos);
	lin = ((unsigned long)bi_h13_seg << 4) + bi_h13_off;
	bi_pit(1);
	for (i = 0; i < bi_nroms; i++)
		if (lin >= bi_roms[i].at && lin < bi_roms[i].at + bi_roms[i].size) {
			sh = bi_shadowed(bi_roms[i].at, bi_roms[i].size, &a, &b);
			bi_rom_text(&bi_roms[i], txt, 39);
			if (txt[0])
				sprintf(h_dos + strlen(h_dos), ": %s", txt);
			break;
		}
	if (sh < 0 && strstr(h_dos, "motherboard BIOS"))	/* the 16 KB it runs in */
		sh = bi_shadowed(lin & 0xFC000UL, 0x4000UL, &a, &b);
	bi_pit(0);
	if (sh >= 0)
		h_rom = sh ? "shadowed" : "not shadowed";

	out_sect("System:");
	out_kv("CPU", "%s", si_cpu);
	if (si_fsb10)
		out_kv("Bus clock", "%u.%u MHz", si_fsb10 / 10, si_fsb10 % 10);
	if (si_l1kb)
		out_kv("L1 cache", "%u KB", si_l1kb);
	if (si_rd_kbs)
		out_kv("Memory", "read %lu KB/s, write %lu KB/s", si_rd_kbs, si_wr_kbs);
	out_kv("INT 13h", "%s", h_dos);
	out_kv("Runs from", "%s", sh < 0 ? "RAM, not a ROM" : sh ? "RAM: the ROM is shadowed"
		   : "the ROM chip: not shadowed, so BIOS disk calls are slow");
	if (v_seg != bi_h13_seg || v_off != bi_h13_off)
		out_kv("Vector", "%s", h_vec);
	out_blank();
}

static char v_chip[128];					/* the card's chip, or the card picked and its
											 * jumpers; empty: neither */
static unsigned v_act, v_rec;				/* clocks, 0: not known */
static int v_level = -1;
static const char *v_from = "", *v_pf = "", *v_pw = "";

/* The VL-bus IDE card, its timing and VLBPIO='s settings, shown and kept for
 * the log. A write-behind cache is flushed first: the probes use the IDE
 * ports. With want, a card no probe finds is asked for. */
static void card_info(int want)
{
	char detail[160];
	const char *probe, *env = getenv("VLBPIO");
	int r = 0, fits, bios = 0, i, k, no_ide, no_ht = 0;
	unsigned char bl, bh;

	bdos(0x0D, 0, 0);
	vp_for("");								/* parses VLBPIO= */
	out_muted = 1;
	if (vp_level >= 0 && ip_known(vp_chip))
		r = ip_vlb(vp_chip, 0, v_chip, detail, &probe);
	/* One at a time, to leave the Holtek's out: that chip can't be read and its
	 * probe has to set the timing again, to the slowest if nobody knows it. */
	no_ide = IN(0x1F7) == 0xFF && IN(0x1F1) == 0xFF;
	for (k = 1; k <= PROBE_RUNS && !r; k++)
		for (i = 0; probes[i].name && !r; i++) {
			if (probes[i].run != k || (probes[i].cls == 'I' && no_ide))
				continue;
			if (!strcmp(probes[i].name, "holtek") && !vp_for("holtek") &&
				!bi_vlb_post(7, &bl, &bh)) {
				no_ht = 1;
				continue;
			}
			r = ip_vlb(probes[i].name, 0, v_chip, detail, &probe);
		}
	if (r && ip_timing(0, 0, &v_act, &v_rec, &v_level) < 2)
		v_act = v_rec = 0;
	out_muted = 0;

	fits = r && v_level >= 0;				/* VLBPIO= names this chip */
	if (fits) {
		v_level = vp_level;
		v_from = "VLBPIO";
		v_pf = strstr(env, " PF+") ? "on" : strstr(env, " PF-") ? "off" : "";
		v_pw = strstr(env, " PW+") ? "on" : strstr(env, " PW-") ? "off" : "";
	} else if (r && (v_level = ip_bios_level(0)) >= 0) {
		v_from = "BIOS";
		bios = 1;
	}

	out_sect("VL-bus IDE card:");
	out_kv("Chip", "%s", r ? v_chip : !no_ht ? "none found"
		   : "none found. A Holtek HT-6560 is looked for only after VLBPIO has set it: "
			 "the probe would reset its timing");
	if (v_act)
		out_kv("Timing", "active %u, recovery %u clocks", v_act, v_rec);
	else if (r)
		out_kv("Timing", "can't be read from this chip");
	if (fits)
		out_kv("VLBPIO", "level %d%s%s%s%s", v_level, *v_pf ? ", prefetch " : "", v_pf,
			   *v_pw ? ", posted writes " : "", v_pw);
	else if (env)
		out_kv("VLBPIO", "%s, but that isn't the card found: ignored", env);
	else
		out_kv("VLBPIO", "not run since the last boot");
	if (bios)
		out_kv("BIOS level", "%d, set at POST", v_level);
	out_blank();
	if (!r && want && isatty(0)) {
		pick_controller(v_chip, sizeof v_chip);
		out_kv("Card", "%s", v_chip[0] ? v_chip : "not selected");
		out_blank();
	}
}

int main(int argc, char **argv)
{
	static char src[PATHMAX], dst[PATHMAX], logp[PATHMAX], note[128];
	static char s[PATHMAX], d[PATHMAX];
	const char *a_src = SRC, *a_dst = DST, *a_log = NULL;
	struct dosdate_t dd;
	struct dostime_t tt;
	FILE *lf;
	int i, k, n = 0, yes = 0, novlb = 0;
	unsigned attr, r, seg;
	unsigned long t0, t1, dt, ms, cs, kb, rate10;

	for (i = 1; i < argc; i++) {
		if (argv[i][0] == '/') {
			if (!strnicmp(argv[i], "/LOG:", 5) && argv[i][5])
				a_log = argv[i] + 5;
			else if (!stricmp(argv[i], "/Y"))
				yes = 1;
			else if (!stricmp(argv[i], "/NOVLB"))
				novlb = 1;
			else {
				if (strcmp(argv[i], "/?"))
					printf("QUAKECPY: unknown option %s\n\n", argv[i]);
				usage();
				return 1;
			}
		} else if (n == 0) {
			a_src = argv[i]; n++;
		} else if (n == 1) {
			a_dst = argv[i]; n++;
		} else {						/* the note: all the rest */
			if (note[0])
				strcat(note, " ");
			strncat(note, argv[i], sizeof note - 2 - strlen(note));
		}
	}
	full_path(a_src, src);
	full_path(a_dst, dst);

	if (strlen(dst) < 3) {
		printf("QUAKECPY: %s is a drive's root: refused\n", a_dst);
		return 1;
	}
	if (inside(src, dst) || inside(dst, src)) {
		printf("QUAKECPY: %s and %s overlap: refused\n", src, dst);
		return 1;
	}
	if (strlen(src) > 2 && (_dos_getfileattr(src, &attr) != 0 || !(attr & A_SUBDIR))) {
		printf("QUAKECPY: source %s not found, nothing done\n", src);
		return 1;
	}
	if (a_log) {
		full_path(a_log, logp);
		if ((lf = fopen(logp, "a")) == NULL) {	/* now, not after a long copy */
			printf("QUAKECPY: can't write the log %s\n", logp);
			return 1;
		}
		fclose(lf);
	}

	system_info();
	if (!novlb)
		card_info(a_log != NULL);

	/* Step 1: the dest, which is never emptied. Only a copy left by an
	 * earlier run that stopped (the same names as in the source) is deleted,
	 * after asking unless /Y. */
	printf("QUAKECPY: copy %s to %s, timed\n", src, dst);
	strcpy(s, src);
	strcpy(d, dst);
	r = _dos_getfileattr(dst, &attr);
	if (r == 0) {
		if (!(attr & A_SUBDIR)) {
			printf("QUAKECPY: %s is a file, not a directory\n", dst);
			return 1;
		}
		if ((n = leftovers(s, d)) != 0) {
			printf("%s already holds %d of the names in %s, from an earlier run?\n",
				   dst, n, src);
			if (!yes) {
				printf("Delete those (only those)? (Y/N) ");
				fflush(stdout);
				do
					k = toupper(getch());
				while (k != 'Y' && k != 'N' && k != 27);
				printf("%c\n", k == 'Y' ? 'Y' : 'N');
				if (k != 'Y')
					return 1;
			}
			printf("Deleting the old copy ...\n");
			remove_copy(s, d);
			if (leftovers(s, d)) {
				printf("QUAKECPY: the old copy in %s couldn't all be deleted\n", dst);
				return 1;
			}
		}
	} else {
		printf("Making %s ...\n", dst);
		if ((r = dos_mkdir(d)) != 0)
			fail("make directory", d, r);
		c_made = 1;
	}
	strcpy(c_src, src);
	strcpy(c_dst, dst);
	c_armed = 1;					/* from here on, fail() cleans up */

	/* A 63.5 KB copy buffer outside our own data, else the largest one DOS
	 * has, in whole sectors. */
	r = _dos_allocmem(BIGBUF >> 4, &seg);
	bufsize = BIGBUF;
	if (r && seg >= 32) {				/* seg: the largest block, in paragraphs */
		bufsize = (seg & ~31u) << 4;
		r = _dos_allocmem(bufsize >> 4, &seg);
	}
	if (r)
		fail("getting memory for", "the copy buffer", r);
	buf = MK_FP(seg, 0);

	/* Step 2, timed: start on a tick edge, end after the caches are flushed. */
	strcpy(s, src);
	strcpy(d, dst);
	printf("Copying %s to %s (%u byte buffer) ...\n", src, dst, bufsize);
	bdos(0x0D, 0, 0);
	t1 = ticks();
	while ((t0 = ticks()) == t1)
		;
	copy_tree(s, d);
	bdos(0x0D, 0, 0);
	t1 = ticks();

	/* Step 3: report. */
	dt = (t1 >= t0) ? t1 - t0 : t1 + TICKS_PER_DAY - t0;	/* past midnight */
	ms = dt * 54 + (dt * 9254 + 5000) / 10000;			/* 54.9254 ms a tick */
	cs = (ms + 5) / 10;
	printf("\nCopied %lu files, %lu directories, %lu bytes\n",
		   nfiles, ndirs, nbytes);
	printf("Copy time: %lu.%02lu s (%lu ticks)\n", cs / 100, cs % 100, dt);
	kb = nbytes / 1024;
	if (ms == 0)
		rate10 = 0;
	else if (kb < 400000UL)
		rate10 = kb * 10000 / ms;
	else
		rate10 = kb / ms * 10000;
	if (ms == 0)
		printf("Rate: too fast to time\n");
	else
		printf("Rate: %lu.%lu KB/s\n", rate10 / 10, rate10 % 10);

	/* Step 4: delete the copy, and the dest if it was made here. */
	cleanup();

	/* Step 5: the log. */
	if (a_log) {
		if ((lf = fopen(logp, "a")) == NULL) {
			printf("QUAKECPY: can't write the log %s\n", logp);
			return 1;
		}
		fseek(lf, 0L, SEEK_END);
		if (ftell(lf) == 0L)				/* new or empty: the header row */
			fputs("date,time,source,dest,files,dirs,bytes,seconds,kb_per_s,cpu,"
				  "bus_mhz,l1_kb,mem_read_kbs,mem_write_kbs,int13_vector,"
				  "int13_handler,int13_rom,controller,active_clk,recovery_clk,"
				  "pio_level,level_from,prefetch,posted_writes,note\n", lf);
		_dos_getdate(&dd);
		_dos_gettime(&tt);
		fprintf(lf, "%04u-%02u-%02u,%02u:%02u:%02u,", dd.year, dd.month, dd.day,
				tt.hour, tt.minute, tt.second);
		csv_text(lf, src);
		putc(',', lf);
		csv_text(lf, dst);
		fprintf(lf, ",%lu,%lu,%lu,%lu.%02lu,", nfiles, ndirs, nbytes, cs / 100, cs % 100);
		if (ms)
			fprintf(lf, "%lu.%lu", rate10 / 10, rate10 % 10);
		putc(',', lf);
		csv_text(lf, si_cpu);
		putc(',', lf);
		if (si_fsb10)
			fprintf(lf, "%u.%u", si_fsb10 / 10, si_fsb10 % 10);
		fprintf(lf, ",%u,", si_l1kb);
		if (si_rd_kbs)
			fprintf(lf, "%lu,%lu,", si_rd_kbs, si_wr_kbs);
		else
			fprintf(lf, ",,");
		csv_text(lf, h_vec);
		putc(',', lf);
		csv_text(lf, h_dos);
		fprintf(lf, ",\"%s\",", h_rom);
		csv_text(lf, v_chip);
		if (v_act)
			fprintf(lf, ",%u,%u,", v_act, v_rec);
		else
			fprintf(lf, ",,,");
		if (v_level >= 0)
			fprintf(lf, "%d", v_level);
		fprintf(lf, ",%s,%s,%s,", v_from, v_pf, v_pw);
		csv_text(lf, note);
		putc('\n', lf);
		k = ferror(lf);
		if (fclose(lf) || k) {
			printf("QUAKECPY: writing the log %s failed\n", logp);
			return 1;
		}
		printf("Logged to %s\n", logp);
	}
	return 0;
}
