/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/*
 * wrap.c - the report's line types, wrapped at column 79. Shared by
 * IDETEST (and its probe.c object) and VLBPIO, included as source. The screen and the
 * log get the same lines; the tool defines out_log(text), the log's half.
 *
 * Line types:
 *   out_exec(args, fmt)   "===== IDETEST ..." run header, column 0, and a
 *                         "Params: ..." line under it (log only)
 *   out_sect(fmt)         section title, column 0
 *   out_sub(fmt)          subsection title, column 2
 *   out_kv(label, fmt)    "Label:" at column 2 (in a section) or 4 (in a
 *                         subsection), data from column 14; wrapped lines
 *                         start at column 14
 *   out_more(fmt)         another data line of the label above, column 14
 *   out_info(fmt)         "* text" with the * at the section's column (0)
 *                         or the subsection's (2); wrapped lines start two
 *                         columns past the *
 *   out_row(fmt)          a table row, printed as given, never wrapped
 *   out_blank()           an empty line
 * Each prints one whole line and adds the newline; text with '\n' in it
 * goes on in the same line type. out_kv_open() and out_info_open() start a
 * line that say() pieces finish (a probe's name before it runs, its
 * result after), up to say()'s '\n'.
 *
 *   say(fmt)              raw text, as it arrives; a word that would cross
 *                         column 79 starts a new line two columns past the
 *                         line's own indent (or the open line type's)
 *   logonly(fmt)          the same, to the log only
 *   out_muted             while set, nothing is printed
 *   out_scr               while 0, the line types go to the log only
 */
#if defined(__WATCOMC__)
#define WRAP_VSPRINTF(buf, size, fmt, ap) (_vbprintf((buf), (size), (fmt), (ap)), (buf)[(size) - 1] = 0)
#else
#define WRAP_VSPRINTF(buf, size, fmt, ap) vsprintf((buf), (fmt), (ap))
#endif

#if defined(__WATCOMC__)
#pragma disable_message(202)        /* each tool uses only some line types; Watcom checks at the end of the file */
#endif

#define WRAP_COLS 79
#define OUT_DATA  14                    /* the column data starts in */

static void out_log(const char *s);     /* the tool's: text for the log */

struct wsink {
    int col;                            /* column the cursor is in */
    int wrap;                           /* column wrapped lines start in; -1 = the line's indent + 2 */
    int cont;                           /* 1 while a line type's text runs: after '\n' it goes on at wrap */
    int nl;                             /* a '\n' of that text was just printed */
};
static struct wsink ws_scr = { 0, -1, 0, 0 }, ws_log = { 0, -1, 0, 0 };
static int out_lvl = 0;                 /* 0 top, 1 in a section, 2 in a subsection */
static int out_muted = 0;
static int out_nowrap = 0;              /* table rows */
static int out_scr = 1;                 /* 0: line types go to the log only */

static char ob[1200];                   /* one sink's output of one call */
static unsigned on;

static void ob_c(int c) { if (on < sizeof ob - 1) ob[on++] = (char)c; }
static void ob_sp(int n) { while (n-- > 0) ob_c(' '); }

/* Lay text out for one sink into ob. */
static void ws_text(struct wsink *w, const char *t)
{
    int sp, wl, i;
    while (*t) {
        if (*t == '\n' || *t == '\r') {
            ob_c(*t);
            w->col = 0;
            if (*t == '\n') { if (w->cont) w->nl = 1; else w->wrap = -1; }
            t++;
            continue;
        }
        if (w->col == 0 && w->cont && w->nl) {  /* a further line of the same type */
            while (*t == ' ') t++;
            if (!*t || *t == '\n') continue;
            ob_sp(w->wrap); w->col = w->wrap;
            w->nl = 0;
        }
        for (sp = 0; t[sp] == ' '; sp++) ;
        if (w->col == 0 && w->wrap < 0) w->wrap = sp + 2;
        for (wl = 0; t[sp + wl] && t[sp + wl] != ' ' && t[sp + wl] != '\n' && t[sp + wl] != '\r'; wl++) ;
        if (!out_nowrap && wl && w->col + sp + wl > WRAP_COLS && w->col > w->wrap && w->wrap + wl <= WRAP_COLS) {
            ob_c('\n'); ob_sp(w->wrap); w->col = w->wrap;
            t += sp; sp = 0;                    /* the spaces before the word are dropped */
        }
        for (i = 0; i < sp + wl; i++) { ob_c(t[i]); w->col++; }
        t += sp + wl;
    }
}

/* Text to the screen (scr) and the log (lg). */
static void out_text(const char *t, int scr, int lg)
{
    if (scr && out_scr) { on = 0; ws_text(&ws_scr, t); ob[on] = 0; fputs(ob, stdout); }
    if (lg)  { on = 0; ws_text(&ws_log, t); ob[on] = 0; out_log(ob); }
}

static void out_vtext(const char *fmt, va_list ap, int scr, int lg)
{
    static char fb[900];
    WRAP_VSPRINTF(fb, sizeof fb, fmt, ap);
    out_text(fb, scr, lg);
}

/* Start a line: indent, a prefix, and where its wrapped lines start. */
static void out_start(int ind, const char *pre, int wrap)
{
    static char p[48];
    int n = 0;
    while (n < ind && n < (int)sizeof p - 1) p[n++] = ' ';
    while (*pre && n < (int)sizeof p - 1) p[n++] = *pre++;
    p[n] = 0;
    ws_scr.wrap = ws_log.wrap = wrap;
    ws_scr.nl = ws_log.nl = 0;
    out_text(p, 1, 1);
}

/* Empty lines asked for with '\n' at the start of a line type's text. */
static const char *out_lead(const char *fmt)
{
    while (*fmt == '\n') { out_text("\n", 1, 1); fmt++; }
    return fmt;
}

/* Finish a line type: its text, then the newline if the text had none. */
static void out_finish(const char *fmt, va_list ap)
{
    static char fb[900];
    unsigned l;
    WRAP_VSPRINTF(fb, sizeof fb, fmt, ap);
    ws_scr.cont = ws_log.cont = 1;
    out_text(fb, 1, 1);
    ws_scr.cont = ws_log.cont = 0;
    l = (unsigned)strlen(fb);
    if (!l || fb[l - 1] != '\n') out_text("\n", 1, 1);
    ws_scr.wrap = ws_log.wrap = -1;
}

/* The run header goes to the log only, after an empty line; the screen
 * has the tool's banner instead. The command line's parameters (args,
 * may be empty) follow on a "Params:" line of their own. */
static void out_exec(const char *args, const char *fmt, ...)
{
    static char fb[300];
    va_list ap;
    out_lvl = 0;
    va_start(ap, fmt); WRAP_VSPRINTF(fb, sizeof fb, fmt, ap); va_end(ap);
    out_text("\n===== ", 0, 1);
    ws_log.wrap = 6; ws_log.cont = 1;
    out_text(fb, 0, 1);
    ws_log.cont = 0;
    out_text("\nParams: ", 0, 1);
    ws_log.wrap = 8; ws_log.cont = 1;
    out_text(*args ? args : "none", 0, 1);
    ws_log.cont = 0;
    out_text("\n", 0, 1);
    ws_log.wrap = -1;
}

static void out_sect(const char *fmt, ...)
{
    va_list ap;
    const char *f;
    if (out_muted) return;
    f = out_lead(fmt);
    out_lvl = 1;
    out_start(0, "", 2);
    va_start(ap, fmt); out_finish(f, ap); va_end(ap);
}

static void out_sub(const char *fmt, ...)
{
    va_list ap;
    const char *f;
    if (out_muted) return;
    f = out_lead(fmt);
    out_lvl = 2;
    out_start(2, "", 4);
    va_start(ap, fmt); out_finish(f, ap); va_end(ap);
}

/* Back to the section's level after a subsection, or to the top. */
static void out_level(int lvl) { out_lvl = lvl; }

static void out_kv_open(const char *label)
{
    static char p[40];
    int ind = out_lvl >= 2 ? 4 : 2, n;
    if (out_muted) return;
    n = 0;
    if (*label) {
        while (*label && n < (int)sizeof p - 3) p[n++] = *label++;
        p[n++] = ':';
    }
    while (n < OUT_DATA - ind || (n && p[n - 1] != ' ')) p[n++] = ' ';
    p[n] = 0;
    out_start(ind, p, OUT_DATA);
}

static void out_kv(const char *label, const char *fmt, ...)
{
    va_list ap;
    if (out_muted) return;
    out_kv_open(label);
    va_start(ap, fmt); out_finish(fmt, ap); va_end(ap);
}

static void out_more(const char *fmt, ...)
{
    va_list ap;
    if (out_muted) return;
    out_kv_open("");
    va_start(ap, fmt); out_finish(fmt, ap); va_end(ap);
}

static void out_info_open(void)
{
    int ind = out_lvl >= 2 ? 2 : 0;
    if (out_muted) return;
    out_start(ind, "* ", ind + 2);
}

static void out_info(const char *fmt, ...)
{
    va_list ap;
    const char *f;
    if (out_muted) return;
    f = out_lead(fmt);
    out_info_open();
    va_start(ap, fmt); out_finish(f, ap); va_end(ap);
}

static void out_row(const char *fmt, ...)
{
    va_list ap;
    if (out_muted) return;
    out_nowrap = 1;
    va_start(ap, fmt); out_vtext(fmt, ap, 1, 1); va_end(ap);
    out_nowrap = 0;
}

static void out_blank(void)
{
    if (out_muted) return;
    out_text("\n", 1, 1);
}

static void say(const char *fmt, ...)
{
    va_list ap;
    if (out_muted) return;
    va_start(ap, fmt); out_vtext(fmt, ap, 1, 1); va_end(ap);
}

static void logonly(const char *fmt, ...)
{
    va_list ap;
    if (out_muted) return;
    va_start(ap, fmt); out_vtext(fmt, ap, 0, 1); va_end(ap);
}

