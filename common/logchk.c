/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/* Write errors on the /LOG file (a full disk, a write-protected floppy).
 * The tool goes on without the log, so a test that is under way isn't
 * cut off; one line on the screen says the log stopped, and the exit
 * code becomes 5 if it would have been 0.
 *
 * The including file declares 'static FILE *logf' first and sets
 * log_name when it opens the log. IDETEST also sets out_failed when its
 * CSV row isn't written. */

static const char *log_name = "";
static int out_failed = 0;              /* the log or the CSV row wasn't written */

static void log_stop(void)
{
    if (logf) fclose(logf);
    logf = 0;
    out_failed = 1;
    printf("\nLog file %s: write failed (disk full?), logging stopped\n", log_name);
}

/* After each write to the log */
static void log_check(void)
{
    if (logf && ferror(logf)) log_stop();
}

/* Close the log at the end of the run; returns the exit code to use */
static int log_close(int rc)
{
    if (logf) {
        int bad = fflush(logf) != 0 || ferror(logf);
        if (fclose(logf)) bad = 1;
        logf = 0;
        if (bad) {
            out_failed = 1;
            printf("\nLog file %s: write failed (disk full?), the log is incomplete\n", log_name);
        }
    }
    return rc == 0 && out_failed ? 5 : rc;
}
