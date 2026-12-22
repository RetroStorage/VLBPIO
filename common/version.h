/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/* Build id yymmdd.hhmm from the compiler's __DATE__ ("Nov 13 2026") and
 * __TIME__ ("09:30:12"), shown in each tool's banner and /LOG header. The test PCs' clocks
 * can't be trusted, so this is what ties a log or CSV row to a build.
 * Needs <stdio.h> and <string.h>. */
static const char *build_id(void)
{
    static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    static char b[12];
    const char *d = __DATE__, *t = __TIME__;
    int m;
    for (m = 0; m < 12 && strncmp(mon + 3 * m, d, 3); m++) ;
    sprintf(b, "%c%c%02d%02d.%c%c%c%c", d[9], d[10], m + 1,
            (d[4] == ' ' ? 0 : d[4] - '0') * 10 + d[5] - '0', t[0], t[1], t[3], t[4]);
    return b;
}
