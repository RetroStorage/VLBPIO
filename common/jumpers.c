/* Written in 2026 by Douglar.
 * To the extent possible under law, the author has dedicated all copyright
 * and related rights in this file to the public domain worldwide. It is
 * distributed without any warranty. See CC0 1.0:
 * https://creativecommons.org/publicdomain/zero/1.0/ */

/* The cards no probe can find, and the questions about their jumpers:
 * IDETEST asks them for its CSV row, HardTime for its controller column.
 * Needs <conio.h> (kbhit, getch), <stdio.h>, <string.h>, <ctype.h>. */

#include "busclk.c"                      /* the bus of an unknown card, from its register timing */

/* A line typed at a prompt, without its end of line and trailing spaces. */
static void ask(const char *q, char *out, int max)
{
    int n;
    printf("%s", q);
    fflush(stdout);
    if (!fgets(out, max, stdin)) out[0] = 0;
    n = (int)strlen(out);
    while (n && (out[n - 1] == '\n' || out[n - 1] == '\r' || out[n - 1] == ' ')) out[--n] = 0;
}

/* The cards no probe can find (docs/CHIP-LIST.md: jumper-configured and
 * no configuration), and the kinds of card that aren't VL-bus chips. */
static const char *const nodetect[] = {          /* alphabetical, the unknown one last */
    "Chaintech CT9000", "Discrete logic (no chip)", "DTC 805",
    "GoldStar GM82C711", "GoldStar GM82C712", "ISA IDE card",
    "Mach Speed GTK6189", "PiC 1288A-125",
    "Promise PDC20230B", "QDI Vision 5500", "Tans TS8310", "Tans TS8310A",
    "UMC UM82C871F", "UMC UM85C418F", "Winbond W83759F", "XT IDE card",
    "PCI, ISA, or unknown", 0 };

/* The jumper questions for the jumper-set cards above, one key each
 * (docs/CHIP-LIST.md has the tables these come from). rec goes into the
 * controller column; info is only shown. A rec that is just its key isn't
 * shown twice. */
struct jopt { char key; const char *rec, *info; };
struct jq { const char *card, *name, *title, *foot; const struct jopt *opt; };

/* The Chaintech CT9000's jumpers, all 3-pin and lying flat, drawn in code
 * page 437 with pin 1 on the left: a block for a pin under a jumper cap and
 * a dot for a bare pin. JP2, JP3 and JP4 are one block: JP2 is the VL-bus
 * speed (pins 1&2 for 33 MHz or slower, 2&3 for 40 or 50 MHz), JP3 and JP4
 * the mode, 0 (600 ns) to 3 (240 ns). JP6, apart from them, is IOCHRDY (pins
 * 1&2 on, 2&3 off). Logged as "IORDY on, Configured for VLB <= 33 MHz, speed
 * Mode 3 (240ns)". */
#define CT_J "\xDB"
#define CT_P "\xF9"
#define CT_12 "\xB3 \xDB\xDB\xF9 \xB3"
#define CT_23 "\xB3 \xF9\xDB\xDB \xB3"
#define CT_ROW(a, b, c, d) a "    " b "    " c "    " d "\n"
#define CT_MODES \
    "  JP3     " CT_ROW(CT_23, CT_23, CT_12, CT_12) \
    "  JP4     " CT_ROW(CT_23, CT_12, CT_23, CT_12) \
    "           Mode 0     Mode 1     Mode 2     Mode 3\n" \
    "           600ns      500ns      383ns      240ns"
static const char t_ct[] =
    "Bus speed (JP2) and mode (JP3, JP4), slowest first:\n"
    "  33 MHz      0          1          2          3\n"
    "  JP2     " CT_ROW(CT_12, CT_12, CT_12, CT_12)
    CT_MODES "\n"
    "\n"
    "  50 MHz      4          5          6          7\n"
    "  JP2     " CT_ROW(CT_23, CT_23, CT_23, CT_23)
    CT_MODES;
static const struct jopt o_ct[] = {
    { '0', "<= 33 MHz, speed Mode 0 (600ns)", "=" }, { '1', "<= 33 MHz, speed Mode 1 (500ns)", "=" },
    { '2', "<= 33 MHz, speed Mode 2 (383ns)", "=" }, { '3', "<= 33 MHz, speed Mode 3 (240ns)", "=" },
    { '4', "> 33 MHz, speed Mode 0 (600ns)", "=" },  { '5', "> 33 MHz, speed Mode 1 (500ns)", "=" },
    { '6', "> 33 MHz, speed Mode 2 (383ns)", "=" },  { '7', "> 33 MHz, speed Mode 3 (240ns)", "=" }, { 0 } };
static const char t_cti[] =
    "IORDY jumper (JP6, apart from the others):\n"
    "  Select      0          1\n"
    "  JP6     " CT_12 "    " CT_23 "\n"
    "           \xFBIORDY     -IORDY";
static const struct jopt o_onoff[] = { { '0', "on", "=" }, { '1', "off", "=" }, { 0 } };
/* The DTC 805's jumpers, drawn like the CT9000's, lying flat with pin 1 on
 * the left. W5 (pins 1&2 for a 33 MHz bus or slower, 2&3 over 33 MHz),
 * then the setting: W4 W1 W2 W3 as a 4-bit number, W4 the high bit, pins
 * 1&2 = 1, drawn W1-W4 top to bottom, slowest first, with the card's
 * speeds in KB/s at 33 and 50 MHz. The card's list has 1-C and F; 0, D and
 * E aren't in it. Estimated (*) or guessed (?) figures: docs/CHIP-LIST.md. */
static const char t_dtcw[] =
    "Bus jumper:\n"
    "  Select      0            1\n"
    "  W5         \xDB\xDB\xF9          \xF9\xDB\xDB\n"
    "          Bus <=33     Bus >33";
static const struct jopt o_dtcw[] = { { '0', "<= 33 MHz", "=" }, { '1', "> 33 MHz", "=" }, { 0 } };
#define DT1 "  \xDB\xDB\xF9 "                /* pins 1&2 */
#define DT0 "  \xF9\xDB\xDB "                /* pins 2&3 */
static const char t_dtc[] =
    "Speed jumpers, slowest first (KB/s):\n"
    "  Select   0     1     2     3     4     5     6     7\n"
    "  W1    " DT0 DT0 DT0 DT0 DT1 DT1 DT1 DT1 "\n"
    "  W2    " DT0 DT0 DT1 DT1 DT0 DT0 DT1 DT1 "\n"
    "  W3    " DT0 DT1 DT0 DT1 DT0 DT1 DT0 DT1 "\n"
    "  W4    " DT0 DT0 DT0 DT0 DT0 DT0 DT0 DT0 "\n"
    "  33 MHz 3200* 3300  3500  3700  3900  4200  4400  4800\n"
    "  50 MHz 2500* 2600* 2800* 2900* 3100* 3300  3600  3800\n"
    "\n"
    "  Select   8     9     A     B     C     D     E     F\n"
    "  W1    " DT0 DT0 DT0 DT0 DT1 DT1 DT1 DT1 "\n"
    "  W2    " DT0 DT0 DT1 DT1 DT0 DT0 DT1 DT1 "\n"
    "  W3    " DT0 DT1 DT0 DT1 DT0 DT1 DT0 DT1 "\n"
    "  W4    " DT1 DT1 DT1 DT1 DT1 DT1 DT1 DT1 "\n"
    "  33 MHz 5100  5600  6100  6700  7400  7700* 8000* 8300\n"
    "  50 MHz 4200  4500  5000  5600  6300  6500* 6800* 7200";
static const struct jopt o_dtc[] = {
    { '0', "0", "=" }, { '1', "1", "=" }, { '2', "2", "=" }, { '3', "3", "=" },
    { '4', "4", "=" }, { '5', "5", "=" }, { '6', "6", "=" }, { '7', "7", "=" },
    { '8', "8", "=" }, { '9', "9", "=" }, { 'A', "A", "=" }, { 'B', "B", "=" },
    { 'C', "C", "=" }, { 'D', "D", "=" }, { 'E', "E", "=" }, { 'F', "F", "=" }, { 0 } };
/* The GoldStar GM82C711/712 speed jumpers: JP2 JP3 JP4 as a 3-bit
 * number, JP2 the high bit, pins 1&2 = 1. 0 is the fastest. Drawn like
 * the DTC 805's, lying flat with pin 1 on the left, slowest first, and in
 * the card's order: JP4 on top, JP2 at the bottom. */
static const char t_gs[] =
    "Speed jumpers:\n"
    "  Select   7     6     5     4     3     2     1     0\n"
    "        Slowest                                   Fastest\n"
    "  JP4   " DT1 DT0 DT1 DT0 DT1 DT0 DT1 DT0 "\n"
    "  JP3   " DT1 DT1 DT0 DT0 DT1 DT1 DT0 DT0 "\n"
    "  JP2   " DT1 DT1 DT1 DT1 DT0 DT0 DT0 DT0;
static const struct jopt o_gs[] = {
    { '7', "7", "=" }, { '6', "6", "=" }, { '5', "5", "=" }, { '4', "4", "=" },
    { '3', "3", "=" }, { '2', "2", "=" }, { '1', "1", "=" }, { '0', "0", "=" }, { 0 } };
/* The PiC 1288A-125 jumpers, drawn with pin 1 on the left: JP10 is a
 * 2-pin jumper (closed = IORDY on), JP2 the VL-bus speed (pins 1&2 for
 * 40 or 50 MHz), and JP3 and JP12 the speed, 0 the fastest. A card
 * without JP12 has settings 1 and 3 only. */
#define PC_C2 "\xB3\xDB\xDB \xB3"
#define PC_O2 "\xB3\xF9\xF9 \xB3"
#define PC_12 "\xB3\xDB\xDB\xF9\xB3"
#define PC_23 "\xB3\xF9\xDB\xDB\xB3"
#define PC_ROW(a, b, c, d) a "    " b "    " c "    " d
static const char t_picb[] =
    "Select  0        1        2        3\n"
    "  JP10  " PC_ROW(PC_C2, PC_C2, PC_O2, PC_O2) "\n"
    "  JP2   " PC_ROW(PC_12, PC_23, PC_12, PC_23) "\n"
    "        \xFBIORDY   \xFBIORDY   -IORDY   -IORDY\n"
    "        Bus>=40  Bus<=33  Bus>=40  Bus<=33";
static const struct jopt o_picb[] = {
    { '0', "on, Configured for VLB > 33 MHz", "=" },  { '1', "on, Configured for VLB <= 33 MHz", "=" },
    { '2', "off, Configured for VLB > 33 MHz", "=" }, { '3', "off, Configured for VLB <= 33 MHz", "=" }, { 0 } };
static const char t_pics[] =
    "Select  0        1        2        3\n"
    "  JP3   " PC_ROW(PC_12, PC_12, PC_23, PC_23) "\n"
    "  JP12  " PC_ROW(PC_12, PC_23, PC_12, PC_23) "\n"
    "        Fast                       Slow";
static const struct jopt o_pics[] = { { '0', "0", "=" }, { '1', "1", "=" }, { '2', "2", "=" }, { '3', "3", "=" }, { 0 } };
/* The Winbond W83759F card's jumpers. JP4 is an upright 2-pin jumper
 * (closed = IOCHRDY on) away from JP1. JP1-3, JP1-4 and JP1-5 are three upright
 * 3-pin jumpers side by side, drawn as one block with pin 1 at the top:
 * JP1-3 is the bus speed (pins 1&2 for 50 MHz, 2&3 for 33 MHz), JP1-4 and
 * JP1-5 the cycle time. The answers are logged as "IORDY on, Configured
 * for VLB > 33 MHz, cycle 240 ns"; IDETEST's winbond_guess reads the bus
 * speed from that. */
#define WB_C(a, b, c) "\xB3 " a " " b " " c " \xB3"
#define WB_ROW(a, b, c, d) a "    " b "    " c "    " d
static const char t_wbi[] =
    "IORDY jumper (JP4, 2 pins, away from JP1):\n"
    "  Select      0          1\n"
    "  Pin 1     \xB3 " CT_J " \xB3      \xB3 " CT_P " \xB3\n"
    "  Pin 2     \xB3 " CT_J " \xB3      \xB3 " CT_P " \xB3\n"
    "           \xFBIORDY     -IORDY";
#define WB_HEAD "  JP1-      3 4 5        3 4 5        3 4 5        3 4 5\n"
#define WB_TIME "           600ns        500ns        400ns        240ns"
static const char t_wbc[] =
    "Bus speed (JP1-3) and cycle time (JP1-4, JP1-5), slowest first:\n"
    "  33 MHz      0            1            2            3\n"
    WB_HEAD
    "  Pin 1   " WB_ROW(WB_C(CT_P, CT_J, CT_J), WB_C(CT_P, CT_P, CT_J), WB_C(CT_P, CT_J, CT_P), WB_C(CT_P, CT_P, CT_P)) "\n"
    "  Pin 2   " WB_ROW(WB_C(CT_J, CT_J, CT_J), WB_C(CT_J, CT_J, CT_J), WB_C(CT_J, CT_J, CT_J), WB_C(CT_J, CT_J, CT_J)) "\n"
    "  Pin 3   " WB_ROW(WB_C(CT_J, CT_P, CT_P), WB_C(CT_J, CT_J, CT_P), WB_C(CT_J, CT_P, CT_J), WB_C(CT_J, CT_J, CT_J)) "\n"
    WB_TIME "\n"
    "\n"
    "  50 MHz      4            5            6            7\n"
    WB_HEAD
    "  Pin 1   " WB_ROW(WB_C(CT_J, CT_J, CT_J), WB_C(CT_J, CT_P, CT_J), WB_C(CT_J, CT_J, CT_P), WB_C(CT_J, CT_P, CT_P)) "\n"
    "  Pin 2   " WB_ROW(WB_C(CT_J, CT_J, CT_J), WB_C(CT_J, CT_J, CT_J), WB_C(CT_J, CT_J, CT_J), WB_C(CT_J, CT_J, CT_J)) "\n"
    "  Pin 3   " WB_ROW(WB_C(CT_P, CT_P, CT_P), WB_C(CT_P, CT_J, CT_P), WB_C(CT_P, CT_P, CT_J), WB_C(CT_P, CT_J, CT_J)) "\n"
    WB_TIME;
/* The Promise PDC20230B speed jumpers, drawn in code page 437: two
 * 3-pin headers side by side, a block for a pin under a jumper cap and a
 * dot for a bare pin. Options with the info "=" are in the picture and
 * aren't listed again. */
#define PB_V   "\xB3"
#define PB_J   " \xDB "
#define PB_P   " \xF9 "
#define PB_TOP "\xDA\xC4\xC4\xC4\xC2\xC4\xC4\xC4\xBF"
#define PB_BOT "\xC0\xC4\xC4\xC4\xC1\xC4\xC4\xC4\xD9"
#define PB_ROW(a, b) PB_V a PB_V b PB_V
static const char t_pdc[] =
    "Speed setting:\n"
    "    Speed 0      Speed 1      Speed 2\n"
    "    Slowest                   Fastest\n"
    "    " PB_TOP "    " PB_TOP "    " PB_TOP "\n"
    "    " PB_ROW(PB_J, PB_J) "    " PB_ROW(PB_P, PB_J) "    " PB_ROW(PB_P, PB_P) "\n"
    "    " PB_ROW(PB_J, PB_J) "    " PB_ROW(PB_J, PB_J) "    " PB_ROW(PB_J, PB_J) "\n"
    "    " PB_ROW(PB_P, PB_P) "    " PB_ROW(PB_J, PB_P) "    " PB_ROW(PB_J, PB_J) "\n"
    "    " PB_BOT "    " PB_BOT "    " PB_BOT;
static const struct jopt o_pdc[] = { { '0', "0", "=" }, { '1', "1", "=" }, { '2', "2", "=" }, { '3', "undefined", "the fourth jumper state" }, { 0 } };
/* The UMC UM82C871F timing jumpers, each a 4-bit number (JPC3 ... JPC0,
 * JPR3 ... JPR0), each jumper a 3-pin header drawn with pin 1 at the
 * top: a cap on pins 1&2 is a 1. The card's own chart gives the active
 * time (ACT) as JPC + 3 bus clocks and the recovery time (REC) as
 * JPR + 4. Slowest first. */
static const char t_jpc[] =
    "Active time (ACT) jumper settings, slowest first:\n"
    "  Select    F     E     D     C     B     A     9     8\n"
    "  JPC     3210  3210  3210  3210  3210  3210  3210  3210\n"
    "  Pin 1   \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xF9  \xDB\xDB\xF9\xDB  \xDB\xDB\xF9\xF9  \xDB\xF9\xDB\xDB  \xDB\xF9\xDB\xF9  \xDB\xF9\xF9\xDB  \xDB\xF9\xF9\xF9\n"
    "  Pin 2   \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB\n"
    "  Pin 3   \xF9\xF9\xF9\xF9  \xF9\xF9\xF9\xDB  \xF9\xF9\xDB\xF9  \xF9\xF9\xDB\xDB  \xF9\xDB\xF9\xF9  \xF9\xDB\xF9\xDB  \xF9\xDB\xDB\xF9  \xF9\xDB\xDB\xDB\n"
    "  ACT      18T   17T   16T   15T   14T   13T   12T   11T\n"
    "\n"
    "  Select    7     6     5     4     3     2     1     0\n"
    "  JPC     3210  3210  3210  3210  3210  3210  3210  3210\n"
    "  Pin 1   \xF9\xDB\xDB\xDB  \xF9\xDB\xDB\xF9  \xF9\xDB\xF9\xDB  \xF9\xDB\xF9\xF9  \xF9\xF9\xDB\xDB  \xF9\xF9\xDB\xF9  \xF9\xF9\xF9\xDB  \xF9\xF9\xF9\xF9\n"
    "  Pin 2   \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB\n"
    "  Pin 3   \xDB\xF9\xF9\xF9  \xDB\xF9\xF9\xDB  \xDB\xF9\xDB\xF9  \xDB\xF9\xDB\xDB  \xDB\xDB\xF9\xF9  \xDB\xDB\xF9\xDB  \xDB\xDB\xDB\xF9  \xDB\xDB\xDB\xDB\n"
    "  ACT      10T    9T    8T    7T    6T    5T    4T    3T";
static const struct jopt o_jpc[] = {
    { '0', "0 (3T)", "=" }, { '1', "1 (4T)", "=" }, { '2', "2 (5T)", "=" }, { '3', "3 (6T)", "=" },
    { '4', "4 (7T)", "=" }, { '5', "5 (8T)", "=" }, { '6', "6 (9T)", "=" }, { '7', "7 (10T)", "=" },
    { '8', "8 (11T)", "=" }, { '9', "9 (12T)", "=" }, { 'A', "A (13T)", "=" }, { 'B', "B (14T)", "=" },
    { 'C', "C (15T)", "=" }, { 'D', "D (16T)", "=" }, { 'E', "E (17T)", "=" }, { 'F', "F (18T)", "=" },
    { 0 } };
static const char t_jpr[] =
    "Recovery time (REC) jumper settings, slowest first:\n"
    "  Select    F     E     D     C     B     A     9     8\n"
    "  JPR     3210  3210  3210  3210  3210  3210  3210  3210\n"
    "  Pin 1   \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xF9  \xDB\xDB\xF9\xDB  \xDB\xDB\xF9\xF9  \xDB\xF9\xDB\xDB  \xDB\xF9\xDB\xF9  \xDB\xF9\xF9\xDB  \xDB\xF9\xF9\xF9\n"
    "  Pin 2   \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB\n"
    "  Pin 3   \xF9\xF9\xF9\xF9  \xF9\xF9\xF9\xDB  \xF9\xF9\xDB\xF9  \xF9\xF9\xDB\xDB  \xF9\xDB\xF9\xF9  \xF9\xDB\xF9\xDB  \xF9\xDB\xDB\xF9  \xF9\xDB\xDB\xDB\n"
    "  REC      19T   18T   17T   16T   15T   14T   13T   12T\n"
    "\n"
    "  Select    7     6     5     4     3     2     1     0\n"
    "  JPR     3210  3210  3210  3210  3210  3210  3210  3210\n"
    "  Pin 1   \xF9\xDB\xDB\xDB  \xF9\xDB\xDB\xF9  \xF9\xDB\xF9\xDB  \xF9\xDB\xF9\xF9  \xF9\xF9\xDB\xDB  \xF9\xF9\xDB\xF9  \xF9\xF9\xF9\xDB  \xF9\xF9\xF9\xF9\n"
    "  Pin 2   \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB  \xDB\xDB\xDB\xDB\n"
    "  Pin 3   \xDB\xF9\xF9\xF9  \xDB\xF9\xF9\xDB  \xDB\xF9\xDB\xF9  \xDB\xF9\xDB\xDB  \xDB\xDB\xF9\xF9  \xDB\xDB\xF9\xDB  \xDB\xDB\xDB\xF9  \xDB\xDB\xDB\xDB\n"
    "  REC      11T   10T    9T    8T    7T    6T    5T    4T";
static const struct jopt o_jpr[] = {
    { '0', "0 (4T)", "=" }, { '1', "1 (5T)", "=" }, { '2', "2 (6T)", "=" }, { '3', "3 (7T)", "=" },
    { '4', "4 (8T)", "=" }, { '5', "5 (9T)", "=" }, { '6', "6 (10T)", "=" }, { '7', "7 (11T)", "=" },
    { '8', "8 (12T)", "=" }, { '9', "9 (13T)", "=" }, { 'A', "A (14T)", "=" }, { 'B', "B (15T)", "=" },
    { 'C', "C (16T)", "=" }, { 'D', "D (17T)", "=" }, { 'E', "E (18T)", "=" }, { 'F', "F (19T)", "=" },
    { 0 } };
/* The UMC UM85C418F JP1 jumpers, drawn the same way: one column per
 * setting, a block for a closed jumper and dots for an open one. Active
 * / cycle time in bus clocks (T); both JP1/2 and JP1/3 closed is 18T/37T
 * whatever JP1/1 is. The ns rows are the cycle time at a 33 MHz (30 ns)
 * and a 50 MHz (20 ns) bus clock, an estimate from the T counts. */
#define U4_C "\xB3\xDB\xDB\xB3"
#define U4_O "\xB3\xF9\xF9\xB3"
#define U4_S "    "
#define U4_ROW(a,b,c,d,e,f,g,h) a U4_S b U4_S c U4_S d U4_S e U4_S f U4_S g U4_S h
static const char t_418[] =
    "JP1, active / cycle time in bus clocks (T):\n"
    "        Slowest                                               Fastest\n"
    "  Select  0       1       2       3       4       5       6       7\n"
    "  JP1/1  " U4_ROW(U4_C, U4_O, U4_O, U4_C, U4_O, U4_C, U4_O, U4_C) "\n"
    "  JP1/2  " U4_ROW(U4_C, U4_C, U4_O, U4_O, U4_O, U4_O, U4_C, U4_C) "\n"
    "  JP1/3  " U4_ROW(U4_C, U4_C, U4_O, U4_O, U4_C, U4_C, U4_O, U4_O) "\n"
    "Cycles  18T/37T 18T/37T 15T/30T 10T/20T 15T/19T 10T/14T 9T/13T  5T/9T\n"
    "33 MHz  1110ns  1110ns   900ns   600ns   570ns   420ns  390ns   270ns\n"
    "50 MHz   740ns   740ns   600ns   400ns   380ns   280ns  260ns   180ns";
static const struct jopt o_418[] = {
    { '0', "18T/37T (0)", "=" }, { '1', "18T/37T (1)", "=" }, { '2', "15T/30T (2)", "=" },
    { '3', "10T/20T (3)", "=" }, { '4', "15T/19T (4)", "=" }, { '5', "10T/14T (5)", "=" },
    { '6', "9T/13T (6)", "=" }, { '7', "5T/9T (7)", "=" }, { 0 } };
static const struct jopt o_wb[] = {
    { '0', "<= 33 MHz, cycle 600 ns", "=" }, { '1', "<= 33 MHz, cycle 500 ns", "=" },
    { '2', "<= 33 MHz, cycle 400 ns", "=" }, { '3', "<= 33 MHz, cycle 240 ns", "=" },
    { '4', "> 33 MHz, cycle 600 ns", "=" },  { '5', "> 33 MHz, cycle 500 ns", "=" },
    { '6', "> 33 MHz, cycle 400 ns", "=" },  { '7', "> 33 MHz, cycle 240 ns", "=" }, { 0 } };

static const struct jq jumpq[] = {
    { "Chaintech CT9000", "Configured for VLB", t_ct, 0, o_ct },
    { "Chaintech CT9000", "IORDY", t_cti, 0, o_onoff },
    { "DTC 805", "Configured for VLB", t_dtcw, 0, o_dtcw },
    { "DTC 805", "setting", t_dtc, "  * estimated: 0, D and E aren't in the card's list", o_dtc },
    { "GoldStar GM82C711", "setting", t_gs, 0, o_gs },
    { "GoldStar GM82C712", "setting", t_gs, 0, o_gs },
    { "PiC 1288A-125", "IORDY", t_picb, 0, o_picb },
    { "PiC 1288A-125", "speed", t_pics, "  Choose 1 or 3 if JP12 is not on your card", o_pics },
    { "Promise PDC20230B", "setting", t_pdc, 0, o_pdc },
    { "UMC UM82C871F", "JPC", t_jpc, 0, o_jpc },
    { "UMC UM82C871F", "JPR", t_jpr, 0, o_jpr },
    { "UMC UM85C418F", "JP1", t_418, 0, o_418 },
    { "Winbond W83759F", "IORDY", t_wbi, 0, o_onoff },
    { "Winbond W83759F", "Configured for VLB", t_wbc, 0, o_wb },
    { 0 } };

/* One key: Space (or Esc) returns -1; Enter, function and arrow keys
 * are ignored, so an Enter pressed after the last answer can't skip this
 * question; anything else comes back in upper case. Keys typed before the
 * question was shown are thrown away first. */
static int one_key(void)
{
    int ch;
    fflush(stdout);
    while (kbhit()) { if ((ch = getch()) == 0 || ch == 0xE0) getch(); }
    for (;;) {
        ch = getch();
        if (ch == 0 || ch == 0xE0) { getch(); continue; }   /* function and arrow keys */
        if (ch == '\r' || ch == '\n') continue;
        if (ch == ' ' || ch == 27) return -1;
        return toupper(ch);
    }
}

/* One jumper question: the options, then a single key. Space skips (-1);
 * any other key that isn't an option is ignored. */
static int ask_jumper(const struct jq *q)
{
    char line[80];
    int n, i, ch;
    for (n = 0; q->opt[n].key; n++) ;
    printf("  %s\n", q->title);
    for (i = 0; i < n; i++) {
        const struct jopt *o = &q->opt[i];
        if (!strcmp(o->info, "=")) continue;                          /* drawn in the title */
        if (o->rec[0] == o->key && !o->rec[1]) sprintf(line, "%.40s", o->info);
        else if (o->info[0]) sprintf(line, "%-8.8s %.60s", o->rec, o->info);
        else sprintf(line, "%.40s", o->rec);
        if (o->info[0] == '-') printf("  %c %s\n", o->key, o->info);   /* a table row */
        else if (n > 8) printf("  %c  %-32s%s", o->key, line, (i & 1) ? "\n" : "");
        else printf("  %c  %s\n", o->key, line);
    }
    if (n > 8 && (n & 1) && q->opt[0].info[0] != '-') printf("\n");
    if (q->foot) printf("%s\n", q->foot);
    printf("  *** Space Bar to Skip ***\n");
    for (;;) {
        if ((ch = one_key()) < 0) { printf("  %s: skipped\n", q->name); return -1; }
        for (i = 0; i < n; i++)
            if (q->opt[i].key == ch) { printf("  %s: %s\n", q->name, q->opt[i].rec); return i; }
    }
}

/* The key for entry i of the card list: 1-9, then A, B ... */
static int pick_key(int i) { return i < 9 ? '1' + i : 'A' + i - 9; }

/* The card, for the CSV row, from the list of the cards no probe finds, in
 * two columns: 1-9 down the left, A on down the right. One key; Space
 * skips. Then a known jumper card's own questions, or a short note. For an
 * ISA or unknown card its bus is then guessed from the ATA registers. */
static void pick_controller(char *out, int max)
{
    char j[32], bus[64];
    const struct jq *q;
    int n, i, r, k, ch, known = 0, base;
    for (n = 0; nodetect[n]; n++) ;
    printf("  Select a controller from this list for logging purposes:\n");
    for (r = 0; r < 9 || 9 + r < n; r++) {
        if (r < 9 && r < n) printf("  %c - %-26s", pick_key(r), nodetect[r]);
        else printf("  %-30s", "");
        if (9 + r < n) printf("%c - %s", pick_key(9 + r), nodetect[9 + r]);
        printf("\n");
    }
    printf("  *** Space Bar to Skip ***\n");
    out[0] = 0;
    for (;;) {
        if ((ch = one_key()) < 0) { printf("  Controller: skipped\n"); return; }
        for (i = 0; i < n; i++)
            if (pick_key(i) == ch) break;
        if (i < n) break;
    }
    printf("  Controller: %s\n", nodetect[i]);
    if (!nodetect[i + 1]) {                     /* the last one: unknown */
        ask("  Its name (Enter skips): ", out, max);
        if (!out[0]) strcpy(out, nodetect[i]);
        known = 1;                              /* no short note as well */
    } else {
        strncpy(out, nodetect[i], max - 1);
        out[max - 1] = 0;
    }
    base = (int)strlen(out);
    for (q = jumpq; q->card; q++) {             /* a known jumper card: its own questions */
        if (strcmp(nodetect[i], q->card)) continue;   /* not out: the answers are added to it */
        known = 1;
        if ((k = ask_jumper(q)) < 0) continue;
        if ((int)(strlen(out) + strlen(q->name) + strlen(q->opt[k].rec) + 4) < max) {
            char rest[128];                     /* IORDY goes right after the card, whenever asked */
            int at = strcmp(q->name, "IORDY") ? (int)strlen(out) : base;
            strcpy(rest, out + at);
            sprintf(out + at, ", %s %s%s", q->name, q->opt[k].rec, rest);
        }
    }
    if (!known) {                              /* any other card */
        ask("  Short note (Enter skips): ", j, sizeof j);
        if (j[0] && (int)(strlen(out) + strlen(j) + 3) < max) { strcat(out, ", "); strcat(out, j); }
    }
    if (!nodetect[i + 1] || !strcmp(nodetect[i], "ISA IDE card")) {
        bus_guess(bus);
        if (bus[0] && (int)(strlen(out) + strlen(bus) + 3) < max) { strcat(out, ", "); strcat(out, bus); }
    }
}
