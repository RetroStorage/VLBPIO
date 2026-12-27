# VLBPIO

Sets the PIO speed of a VL-bus IDE controller and its drives from plain DOS.

**Why:** with the vendors' drivers, changing speed means editing CONFIG.SYS and remembering each driver's own switches, dozens of them. Each driver also brings its own INT 13h handler, so two cards can't be compared on equal terms. VLBPIO sets any supported chip with one command and the same six levels, and leaves INT 13h to the BIOS.

**Status, 2026-11-15:** the first version ran on Douglar's 2015PL, ADI/2, Lion3+, QD6500, VIA VT83C461, ADD2, PDC20630 and PDC20230C cards: each took a setting and got faster. Changed since those runs and not run again: the VIA setter also writes `04h`/`09h`, the Promise setter sets the bus clock bit and the PDC20630's fast mode. Not run at all: QD6580, Winbond, Holtek, OPTi, CMD, SiS, UMC, SiS 85C407. The setters are written from the driver disassemblies in this repo and from Linux's `pata_legacy`, `qd65xx`, `umc8672` and `cmd640` drivers.

The ADD2's registers can't be read back: in those runs they read the same at every level while the speed changed, so IDETEST shows the byte VLBPIO stored instead. VLBPIO writes the ADD2's register `87h` as `00h` (`01h`, read ahead, with `/PF:ON`). With `11h` (32-bit transfers and read ahead) VLBPIO's own check failed at level 0 in ADD2-CF4, build 261129.1715. The new value hasn't been run on the card yet.

    VLBPIO                      the interactive mode, see below
    VLBPIO pio [controller] [/DETECT:chip] [/P:n] [/V] [/BUS:n] [/PF:ON|OFF] [/PW:ON|OFF] [/IORDY:ON|OFF] [/32] [/R:rr=vv] [/LOG:file]
    VLBPIO /?  or  -h           the usage text

| Argument | Meaning |
|---|---|
| `pio` | 0–5. **0** = the controller's slowest setting. **5** = its fastest. **1–4** = the setting closest to ATA PIO mode 1–4 that isn't faster, worked out from the bus clock and what the chip can be set to. `PIO3` is accepted for `3` |
| `controller` | Optional. Without it the controller is detected with IDETEST's probes, in the same order. With it only that probe runs, and the name is a manual override: if the probe finds nothing, `via`, `via496`, `opti`, `lion3`, `sis`, `umc` and `sis407` (fixed ports) are set anyway. The others need the probe to find the card's port or which chip it is, so for them nothing is changed. Names: `via` `via496` `qdi` `winbond` `holtek` `opti` `add2` `adi2` `lion3` `cmd` `promise` `sis` `umc` `vic` `2015pl` `sis407` |
| `DRIVE` (as the controller) | Leave the controller alone and only set the drives' PIO mode. For jumper-configured cards |
| `/DETECT:chip` | The same as giving the controller's name, spelled as in IDETEST: `VLBPIO 4 /DETECT:opti` is `VLBPIO 4 opti`, manual override included. One chip only, and not together with a name. It also works without a level: the interactive mode then looks for that chip alone. `/DETECT:?` shows the usage text |
| `/P:n` | The channel to set, by IDETEST's drive numbers: `/P:0` or `/P:1` is the primary (1F0h, the default), `/P:2` or `/P:3` the secondary (170h). Both drives on the channel are set, whichever number is given. The secondary has its own timing registers. It works on six chips only, and only when the channel is on: QDI QD6580 (base+2, one byte for both drives; not with jumper JP5, control bit 0 set, where base+2 is the primary's drive 1), UMC UM8672F (`D2h`/`D3h`, `DAh`/`DBh`, the `D7h` and `DCh` halves; `D4h` bit 2 on), ATronics 2015PL (registers `02h`/`03h`; `04h` bit 5, which `/P:2` sets, as the vendor driver's `/2:ON` does, when it's clear and nothing else answers at 170h), SiS VL-IDE (the wait-state byte's high nibble; the primary's nibble is kept as VLBPIO or the BIOS left it, else 7; then `F5h` instead of `B5h` and no third byte, as Tyan's T507P.SYS writes them, since bit 6 may turn the second channel on, unconfirmed), Lion3+ (registers 2 and 3, taken as the second port's drives 0 and 1, not yet confirmed on a card; the second port is off until register 6 bit 7 is set, as the vendor's IDEPORT2.SYS does, so VLBPIO sets it first, unless something else already answers at 170h), Winbond W83759A (`8Ch`-`8Fh`, the data sheet's SD0 and SD1, with the same init as the primary; only with `81h` bit 1 set, probably the secondary-on bit, which nothing changes). On any other chip nothing is changed and the exit code is 1. A QD6500 is set only when strapped to the primary. `VLBPIO=` keeps the primary's level only and isn't updated. Tested in 86Box only |
| `/V` | Show the detection sequence: each probe, its raw values and its result |
| `/BUS:n` | VL-bus clock in MHz. Default: measured from the CPU clock, as IDETEST's System section does; halved when the CPU bus is faster than 52 MHz. If it can't be measured, 33.3 MHz is assumed and the report says so |
| `/PF:ON`, `/PF:OFF` | Read prefetch (read ahead) on or off, after the level is set. On is the default: without `/PF`, every chip below with a prefetch bit gets it set, except the Holtek HT-6560B, where it makes reads slower (HardTime at 25 and 33 MHz: a dword at 3 + 2 clocks in 19 clocks with it on, 10 with it off), SiS and Winbond, where prefetch gave trouble in Douglar's tests, the Dataworld ADD2 (only with `/PF:ON`: its driver drops a word of each sector after the first when read ahead is on), the VIA VT83C461, which gets it only at level 5 or with `/PF:ON` (on Douglar's card read ahead is what takes reads from about 8,900 to about 12,900 KB/s), and the VIA VT82C496G, untried, only with `/PF:ON` (the Winbond's bit also turns on posted writes, so `/PW:ON` sets it too). On the CMD640 prefetch is much faster, but don't leave it on under Windows or another multitasking system: the chip's read-ahead buffer has hardware bugs (stale or misaligned sectors when writes or interrupts come in mid-read), so VLBPIO prints a warning when it turns it on; run VLBPIO with `/PF:OFF` before starting Windows. OPTi 82C611A: `1F6h` bit 6. Holtek HT-6560B: config bit 5 (PFTCH), cleared unless `/PF:ON` is given (HTIDE sets it). The setting goes into `VLBPIO=` (`PF+`, `PF-`), and the probe of the next tool run writes it back with the timing. SiS VL-IDE: bit 5 (`20h`) of the third setting byte, which SIS611.SYS 2.11 has a prompt for but never sets. Holtek HT-6560A: config `05h` (on) or `07h` (off, as HTIDE 1.80 writes it); the 6560A gets `05h` unless `/PF:OFF` is given. Winbond W83759A: bit 3 of `89h`/`8Bh`, which also covers posted writes. CMD640: `51h` bits 6 and 7 (CMD's driver leaves read ahead off; the chip takes 32-bit data-port accesses only with it on). Appian ADI/2: registers 6 and 11 bit 7. VIA VT83C461: register `01h` bits 4 and 5 (`31h`, as VIA's driver leaves it; read ahead and command monitoring on the ADI/2); `/PF:OFF` clears them, as the BIOS leaves `01h`. VIA VT82C496G: register `71h` bit 4, the Award BIOS's "VLIDE Prefetch ReadBuffer". QDI QD6580: control register bit 7 (base+3 = `DFh`, or `5Fh` for off), which also covers posted writes; on by default. Linux's qd65xx and the XTIDE Universal BIOS set it only when the card is jumpered for hard drives only (control bit 1); VLBPIO sets it whatever the jumper, and checks only the primary channel for ATAPI drives, so use `/PF:OFF` with a CD-ROM on the secondary. Dataworld ADD2: register `87h` bit 0, the vendor driver's `P/` bit 0 (from ADD_IDE.SYS, not a data sheet); the register can't be read back, so with an ATAPI drive read ahead is turned off rather than left. All but the QD6580 and the ADD2 from the chips' data sheets. Other chips: nothing changed (with `/PF` given, reported as not known). Not turned on when an ATAPI drive is on the primary channel. VLBPIO's check reads sectors back, so a prefetch problem shows there; when the check fails, the slowest setting it goes back to has prefetch and posted writes off |

| `/PW:ON`, `/PW:OFF` | Posted writes on or off. OPTi 82C611A: `1F3h` bit 6 (zero-wait-state writes into its write FIFO). Winbond W83759A: the same bit 3 as `/PF` (`/PF` wins if they disagree). Holtek HT-6560B: config bit 2 (FIFOEN), on by default. SiS VL-IDE: bit 4 (`10h`) of the third setting byte; SIS611.SYS 2.11's prompt for it answers "n" itself, so the vendor's driver never turns it on. QDI QD6580: the same control bit 7 as `/PF`; OFF in either option clears it. VLBPIO's check doesn't write, so run IDETEST afterwards (the file test, or `/RAW`) |

| `/IORDY:ON`, `/IORDY:OFF` | IORDY on or off, Winbond W83759A only: bit 1 of the second timing register (`89h`/`8Bh`, or `8Dh`/`8Fh` with `/P:2`). Without `/IORDY` it is on at 1F0h and off with `/P:2`: on Douglar's card, IORDY on at the second connector hung the PC. On the PDC20630, `/IORDY:ON` sets its IORDY mode at levels 3–5 (see the Promise row); without it, fast mode. Other chips: nothing changed, and VLBPIO says so |
| `/32` | The check also reads sectors 0–127 with 32-bit reads (`rep insd`), 16 to a READ SECTORS command. It changes nothing on the controller: the BIOS or driver decides how wide it reads. Says when a card moves only 16 bits per 32-bit read. Needs a 386 |
| `/R:rr=vv` | After the level is set, write hex value `vv` to chip register `rr`, and show the old value. For trying single values by hand; up to 8 of them. Only for the chips with an index/data pair that it knows: `cmd`, `umc` (UM8672), `2015pl`, `vic`, `winbond`. The check and the fallback to level 0 still run |
| `/LOG:file` | Append the report to a file. From the read of sectors 0–127 that the check compares against until the run ends, the report is kept in memory (8 KB) and written at the end, so a log on the drive being checked can't change those sectors (its data, FAT or directory entry) before the check reads them again. If VLBPIO hangs in that time, that part is only on the screen. When the check finds sectors that differ, it lists the first six |

Exit codes (`ERRORLEVEL`):

| Code | Meaning |
|---|---|
| 0 | The level is set and the drive check passed, or the interactive mode was quit with nothing changed (also with `DRIVE`, and on a detected chip VLBPIO has no setter for, where only the drives are set) |
| 1 | No controller found: the named controller's probe found nothing and it can't be set without it (nothing changed), or detection found none (the drives were still set, as with `DRIVE`), or `/P:2` on a chip or channel it can't set (nothing changed) |
| 2 | The drive check failed at the level asked for (in the interactive mode: and no other level was set after it). The log says whether the slowest setting was put back and passes, or still fails (then reset the machine) |
| 3 | Any other error: wrong arguments, Windows running, the `/LOG` file can't be opened or written (a full disk: one line on the screen says so, and the run goes on without the log) |

In a batch file, `if errorlevel 2` is true for 2 and 3, `if errorlevel 1` for all three.

## Interactive mode

`VLBPIO` with no level on the command line (other options may be given: `VLBPIO /P:2`, `VLBPIO /BUS:40`; `/PF`, `/PW`, `/IORDY` and `/32` then become the default answers).

1. **System.** CPU, bus clock, the VLB Edition BIOS's settings if it is there, the controller, the drives, and the timing set now. The page is kept to one screen: one line per drive, no blank lines, short wording (`g_tight` in `vlbpio.c`, `bi_brief` in `common/biosinfo.c`; IDETEST and `VLBPIO n` keep the full text). It ends here with exit code 1 if there is no controller, or none VLBPIO can set. Otherwise Space goes on to the levels; Esc quits.
2. **The six levels** (`level_table()`): active, recovery and cycle at this bus clock, the PIO mode that cycle meets, and what else the level sets (Promise speed, IORDY mode, fast and max bits; SiS wait state; UMC speed; 2015PL table and IORDY; address setup). The count chips go through `plan()`; the level chips' own setters work it out and return before writing when `g_dry` is set, so the table can't drift from what gets set. `R` shows the chip's full readout.
   - Estimates (marked `~`), from HardTime's runs: the SiS's cycle as 8 clocks + 2 per wait state (timed at 33 MHz only; 2 less with `/PF:ON`); the ADD2's as active + 8, since it ignores the recovery with read ahead off.
   - The cycle is the shortest one the drive sees (`cyc_of()`), from HardTime's runs: the time per dword less the time per 16-bit word leaves the second word's cycle. It is active + recovery on the VIA, QDI, Holtek and CMD 640; setup + active + recovery on the OPTi; one clock more on the Lion3+; the QD6500 takes a recovery under 4 as 4 (strapped for over 33 MHz: under 5 as 5, after active 1 takes 2 clocks off it and active 2 takes 1); the PDC20230C's maximum speed and the PDC20630's IORDY mode are 6 clocks at any bus setting, the PDC20630's fast mode 7, or 9 with the bus clock bit clear; the ADI/2 takes active 1 as 2 and the W83759A active 2 as 3; the 2015PL's is the count in `01h` + 3. The tables for 25, 33.3, 40 and 50 MHz are in `docs/CHIP-LIST.md`, "Timing by bus speed". It shows what the drive must stand, not the chip's speed: most chips add clocks between transfers ("What a 32-bit read really takes", there).
   - The SiS 85C407's speeds have no known cycle.
   - The line above the table gives the VL-bus clock the times are worked out for.
   - The Meets column says `PIO 0` for anything slower than PIO 0 too, and `RISK!` for a cycle under PIO 4's 120 ns.
   - `Q` quits without setting a speed. `C`, on the six chips `/P:2` covers, changes to the other channel (`chan_ready()` turns the secondary on as `/P:2` does), shows its drives and timing, and comes back to the table; if that channel can't be set it says why and stays. One run sets one channel.
3. **Extras**, by chip (the `extras[]` table): read prefetch, posted writes, IORDY (Winbond). Enter leaves an option off the command line, so its default applies.
4. **Set and check** (`set_level()`, `validate()`), as from the command line, plus the sectors 16 to a command (`multi_check()`): a prefetching chip can read ahead past a sector's last word, which single-sector reads don't show. If it fails, the slowest setting goes back (`go_slowest()`) and the table comes up again with that level marked. From here on the screen shows failures only (`g_quiet`: `out_muted` around the setters); `/V` shows the whole report, as `VLBPIO n` does.
5. **32-bit** (`ask_32()`), tried by itself once the check has passed. If 32-bit reads don't work it says why and the level stays (after a failed try the 16-bit reads are checked again). If they work it asks whether you want 32-bit; yes adds `/32` to the command line. The controller has no setting for it: the BIOS or driver decides. Not tried on the ADD2, or on the CMD 640 with prefetch off.
6. **Passed:** the setting stays. `done_text()` prints the settings, the timing (`level_row()`, the table's own figures), a pointer to `VLBPIO.TXT` and the command line that sets the same.

Keys are read through DOS (INT 21h AH=08h), so they can come from a file: `VLBPIO < KEYS.TXT`. With `/LOG` the table is logged once.

Tested in 86Box on 17 emulated cards, and on the W83759A's second channel; a failing level was tested with a build that fails the check on purpose. Not yet run on a card.

## What it does

1. **Bus clock.** Measured or from `/BUS`.
2. **Controller.** Detected or named. If none is found, or the chip has no setter, only the drives are set.
3. **Drives.** IDENTIFY for both drives on the primary channel (`1F0h`), and sectors 0–127 of each ATA drive are read and checksummed as a reference. Only the primary channel is handled.
4. **Before.** The controller's timing registers, as IDETEST prints them.
5. **Drive mode.** SET FEATURES 03h with count `08h + mode` to each drive. The mode is the level asked for, at most 4, and at most the fastest PIO mode the drive lists. A drive from before ATA-2 rejects the command; that is reported and is harmless for PIO 0–2.
6. **Controller setting.** The report says which setting was chosen and why.
7. **After.** The timing registers again, read back from the chip.
8. **Safety checks.** IDENTIFY three times, compared with the first one (words that can change with the transfer mode are left out); then sectors 0–127 twice, compared with the reference checksums. A drive that passes gets one line, "Basic Transfer Tests Successful"; a failure is shown with what differed.
9. **Fallback.** If the check fails, the controller goes to level 0, the drives to PIO 0, and the check runs again.

Nothing is written to a disk. The setting lasts until the next reset or power cycle. Don't load the card's own DOS driver with it: most drivers set the timing again.

A drive doesn't report which PIO mode it is in. The line under each drive's model shows what IDENTIFY does give: the fastest PIO mode listed, IORDY, and the cycle times.

## The VLBPIO variable

On a chip that has the prefetch or posted-write bit, the variable ends with `PF+`/`PF-` and `PW+`/`PW-`, for example `VLBPIO=opti 5 00 PF+ PW+`. IDETEST's timing readout shows the whole value, and IDETEST copies the flags into the CSV's card column ("OPTi 82C611 / 82C611A, VLBPIO level 5 PF+ PW+"), so each row says which combination it was.


After it sets a controller, including the fallback to level 0, VLBPIO writes `VLBPIO=<chip> <level> <byte>` into COMMAND.COM's master environment, and says so in its report:

```
  Stored:     VLBPIO=holtek 5 22, for IDETEST (cleared by any reboot)
```

- `<chip>` is the probe name (`via`, `holtek`, `sis` …), `<level>` the level 0–5, `<byte>` a chip-specific hex byte: the Holtek timing byte, the SiS wait-state byte, Promise's `1F3h`, the UMC timing byte, the 2015PL's register 0, the SiS 85C407's port `104h`; `00` for the chips whose clock counts can be read back.
- IDETEST shows it in the VLB IDE controllers section and at the end of the timing readout. The Holtek HT-6560B probe writes its byte back instead of HTIDE's default. Without the variable, on the VLB Edition of MR BIOS, IDETEST and VLBPIO's probe use the Holtek or SiS byte the BIOS set at POST instead, worked out from the level in the BIOS's drive table. IDETEST puts "<chip>, VLBPIO level n" in the CSV's card column, and doesn't ask for active and recovery times then.
- Every reboot clears it: cold boot, reset button or Ctrl-Alt-Del, as COMMAND.COM starts afresh. So it never outlives the setting. (After Ctrl-Alt-Del the chip may still hold VLBPIO's setting while the variable is gone; the tools then report it as unknown.) `SET VLBPIO=` clears it by hand.
- It is only written to the master environment, the primary COMMAND.COM's. Run VLBPIO from the prompt or a batch file. Under a secondary shell (`COMMAND /C`, a DOS shell program) the variable is lost when that shell exits.
- If the environment is full, VLBPIO says so and goes on; `SHELL=C:\COMMAND.COM /E:512 /P` in CONFIG.SYS makes it bigger. The variable needs about 20 bytes.
- `DRIVE` doesn't touch it.

## How a level becomes a setting

**Chips with an active and a recovery clock count.** For levels 1–4 the ATA figures are rounded up to whole bus clocks:

| PIO mode | 1 | 2 | 3 | 4 |
|---|---|---|---|---|
| Cycle, ns | 383 | 240 | 180 | 120 |
| Active, ns | 125 | 100 | 80 | 70 |
| Recovery, ns (minimum) | – | – | 70 | 25 |
| At 33.3 MHz: active + recovery clocks | 5 + 8 | 4 + 4 | 3 + 3 | 3 + 1 |

Active gets its minimum, recovery gets the rest of the cycle, and both are then held inside what the chip takes. Level 0 is the most clocks the chip takes, level 5 the fewest, except where a chip failed there on test (ADD2 level 0, HT-6560B level 5, in their rows). Level 5 is faster than any PIO mode on most buses; it is there to find where a card stops working. Both drives get the same setting.

**What the setting reaches.** When the chip can't meet the PIO mode a level asks for, a "Reaches" line under "Set" says which mode's cycle the setting does meet, counted in whole bus clocks, and why: the chip's shortest active or recovery, the address setup counted in the cycle (OPTi: its recovery is what is left of the PIO cycle after setup and active; the CMD 640's setup adds nothing), a clock the chip adds (Lion3+), a recovery it ignores (ADD2), or no faster setting on a level chip. At level 5 it always says how far the chip's fastest setting goes, for example "PIO 2 at most: a 210 ns cycle at the chip's fastest setting … this chip tops out at PIO 2" on a UMC UM8672F, or "PIO 4 or faster". At 33 MHz the HT-6560A (180 ns), the HT-6560B (150 ns), the CMD 640 (150 ns) and the Winbond (150 ns) top out at PIO 3, the UMC at PIO 2 (210 ns) and the ADD2 at PIO 1 (about 270 ns), and the QD6580 reaches PIO 4 only at level 5 (its level 4 is 150 ns, PIO 3). The SiS VL-IDE, the 2015PL, the SiS 85C407 and a Promise with its fast or maximum bit get no such line.

| Chip | Active / recovery clocks | Registers written | Layout from |
|---|---|---|---|
| VIA VT82C496G (`via496`) | 1–16 / 1–16 | `73h`/`74h` (drive 0) and `78h`/`79h` (drive 1), the same byte to both registers of a drive, through index `A8h` / data `A9h` with two reads of `E1h` after the index. High nibble = active − 1, low nibble = recovery − 1, the VT83C461's format; read prefetch in `71h` bit 4 (`/PF`). Not run yet | The Award 04/08/97-VT496G BIOS, whose PIO tables fit that format (33 MHz: PIO 0 `A8h`, 1–2 `65h`, 3–4 `31h`) |
| VIA VT83C461 (`via`) | 1–16 / 1–16 | `03h`/`04h` (drive 0 read / write) and `08h`/`09h` (drive 1), the same byte to all four, as VIA's driver does. VIA's driver also writes `0Fh` = `10h` and leaves `01h` = `31h`; VLBPIO leaves those two as the BIOS set them. Level 5 (1 + 1 clocks, the fastest) also turns read ahead on in `01h` (as `/PF:ON`, unless `/PF` is given or an ATAPI drive is on the channel) | VIA's V1.5 DOS driver |
| QDI QD6580 (`qdi`) | 2–17 / 2–15 | base and base+2 (per channel, or per drive when control register base+3 bit 0 is set) | Linux qd65xx, Petr Soucek's QD6580 page |
| QDI QD6500 (`qdi`) | 2–9 / 1–15 with the ≤33 MHz strap, else 1–8 / 3–18 | base (one register for both drives) | Linux qd65xx, Petr Soucek's QD6500 page |
| Winbond W83759A (`winbond`) | 2–17 / 2–15 | Recovery is at least 2 clocks: at 1 clock drive 0's register didn't keep its value on Douglar's W83759AF. Levels 1–4 keep active 3, so level 4 is 3 + 2 clocks (150 ns at 33 MHz) and level 5 2 + 2 (120 ns): both faster than WBIDE's fastest speed (13, 3 + 3, 180 ns), and both passed every HardTime check on a TS4GCF card. WBIDE.EXE's init around the timing bytes: `81h` = (`81h` & `73h`) \| `0Ch` (bit 6, "bus over 33 MHz", is cleared on a bus of 34 MHz or slower), `83h` \|= `F2h`, `85h` = `FDh`, `86h` = `80h`, `88h`/`8Ah` = timing, `89h`/`8Bh` = `0Dh`, then `81h` \|= `8Ch`. A W83759A in W83759 mode (register `80h` bit 7 clear) gets no controller setting: its timing comes from the straps | Linux pata_legacy, WBIDE.EXE. Timing byte from the W83759A data sheet (1995): high nibble = read active − 1 (0 = 17), low nibble = read recovery + 1 (0 = 15); writes run one clock shorter active and one longer recovery. `89h`/`8Bh` = `0Dh` is register timing, IORDY on, DMA off, prefetch and posted writes off |
| Holtek HT-6560B (`holtek`) | 3–15 / 2–16 (the chip takes active 2, but every active-2 setting but 2 + 16 failed in HardTime, with three cards, and left the card not answering until a reset; so level 5 is 3 + 2) | four reads of `3E6h`, config to `3E6h` (`1Ch`, or `3Ch` with `/PF:ON`: bit 2 FIFOEN, bit 5 PFTCH, bit 0 clear = primary), timing byte to `1F6h` | HTIDE.SYS 2.41, HT6560B data book |
| Holtek HT-6560A (`holtek`) | 2–15 / 4–17 | four reads of `3E6h`, config to `3E6h` (`05h`, or `07h` with `/PF:OFF`), timing byte to `1F6h` (recovery 16 = `0`, 17 = `1` in the high nibble) | HT6560A data book, HTIDE 1.80. |
| OPTi 82C611 / 611A (`opti`) | 1–16 / 2–17 | config mode: timing registers A and B (`1F0h` read, `1F1h` write; `1F6h` bit 0 picks A or B), the same byte in both; address setup in `1F6h` bits 5–4; `1F3h` REGTIM0 + REGTIM2 (drive 0 on A, drive 1 on B). `1F3h` bit 4 (1 wait state for VL-bus reads instead of 2) set at levels 1–5, cleared at level 0; bit 6 (posted writes) and the prefetch bit only with `/PW` and `/PF`. | OPTi 82C611A data book |
| Dataworld ADD2 (`add2`) | 1–16 / 1–16; level 0 is PIO 0 at the bus clock, active and recovery equal (10 + 10 at 33 MHz, 12 + 12 at 40, 15 + 15 at 50): at 33 MHz settings with cycles of 26–30 clocks failed or stopped answering on a tested card, and one run hung at 14 + 16 | `80h`–`83h` (the same byte to read and write timing of both drives), then `87h` = `00h`, or `01h` (read ahead) with `/PF:ON`, as the driver's `P/` switch; bit 4 (32-bit transfers) clear, since with it set VLBPIO's check failed; bits 1–3 (posted writes, wait states) and 5–7 (unknown) clear, as the driver's start-up check has them | ADD_IDE.SYS 1.03 |
| Appian ADI/2 (`adi2`) | 1–16 / 1–16 | 3, 4, 8, 9; read ahead in 6 and 11 bit 7 (`/PF`) | FLEXIDRV.SYS, Petr Soucek's register list |
| Lion3+ (`lion3`) | 1–16 / 1–16 | 0, 1; with `/P:2` 2, 3, after turning the second port on (6 bit 7) | LION3.SYS, IDEPORT2.SYS |
| CMD PCI-0640 (`cmd`) | 2–16 / 3–17 | `54h`, `56h` (active nibble, 0 = 16; recovery nibble = recovery − 1, 0 = 17); address setup (2–5 clocks) in bits 6–7 of `53h`, `55h`; read ahead in `51h` bits 6–7 (`/PF`) | CMD PCI0640B data sheet (1994). |
| Opus VIC-X (`vic`) | 2–15 / 2–15 | `04h`, `05h` (16-bit data port, drives 0 and 1): high nibble = active clocks, low nibble = recovery clocks, as the drivers' tables read. The 8-bit registers `08h`/`09h` are left alone. The PIC is set up again after each access | VICMAIN.BIN 3.00, VIC3_BLK.SYS 3.01 (the nibble meaning is inferred, not tested) |

**Chips with a level.** These take the chip's own level; the bus clock is used only on the 2015PL and the UMC.

| Chip | Level 0 | 1 | 2 | 3 | 4 | 5 | Basis |
|---|---|---|---|---|---|---|---|
| Promise PDC20230C / 20630 (`promise`), speed 0–7 | 0 | 4 at 33 MHz | 7 at 33 MHz | 7 + fast on the 20630 (IORDY mode with `/IORDY:ON`), 7 + max on the 20230C | the same | the same | Levels 1 and 2 take the fastest speed whose clocks cover PIO 1's or PIO 2's cycle (383 or 240 ns) at the bus clock, from MR BIOS 3.21's clocks per speed (SiS 471 build): 21, 20, 17, 16, 13, 12, 9, 8 with the bus clock bit set, 31, 28, 26, 25, 20, 19, 15, 12 with it clear. At 33 MHz that gives 4 and 7, as Linux uses for PIO 1 and 2. **Max**: config-mode `1F2h` bit 6, which per Soucek puts both drives at the chip's maximum speed. PROMISE.SYS never sets it. The XTIDE Universal BIOS sets it with speed 7: on an Octek VL-COMBO with a PDC20230C only this bit made the chip faster. VLBPIO sets it at levels 3–5 on the PDC20230C (not at 2: its 6-clock cycle, 180 ns at 33 MHz, is too short for a PIO 2 drive), or 4–5 on a bus over 34 MHz (150 ns at 40 MHz is too short for PIO 3) and at level 5 on the PDC20630; lower levels clear it. **IORDY mode** (PDC20630, with `/IORDY:ON` only): config-mode `1F4h` bit 4 (master) and bit 5 (slave), at levels 3–5 (4–5 on a bus over 34 MHz) for a drive that lists IORDY and PIO 3 or 4. HardTime found it the chip's fastest setting: a dword in 12 clocks against 14 with fast, whatever the speed, fast and max bits say. But with it on, writes to C: hung on Douglar's board (HardTime writes only the drive's buffer, never the media), so it is off by default. Because it overrides the speed, every other setting clears it. On the PDC20230C it does nothing. **Fast** (PDC20630, levels 3–5; also written on the PDC20230C, where it does nothing): config-mode `1F4h` bit 6 (master) and bit 7 (slave) on top of speed 7, PROMISE.SYS's PIO level 8, its fastest; only for a drive that lists PIO 3 or 4, as the driver does it. The driver writes them on either chip; Soucek documents them for the PDC20630. The bus clock bit (`1F3h` bit 6) is set when the bus is 33 MHz or slower, as PROMISE.SYS leaves it: the chip powers up with it clear, and level 7 then gave 380 ns per word instead of 291 |
| SiS VL-IDE (`sis`), wait state 0 (fastest) to 7 | 7 | 4 | 3 | 2 | 1 | 0 | Written as SIS611.SYS 2.11 does it: the `F3h`/`D3h` handshake, one read, then the wait-state byte (low nibble primary, high nibble secondary, here 7), `B5h`, the read-back value with `02h` added when a drive has PIO 3, and the read-back value again, each with the driver's reads in between. The levels are an even spread. A wait state is about 2 clocks a cycle (timed at 33 MHz) |
| UMC UM8672 (`umc`), speed 0–11 | 0 | 5 at 33 MHz | 10 at 33 MHz | 11 | 11 | 11, with the `DCh` field at 0 as UM8672.SYS has it | Linux umc8672's table. Levels 1–4 take the fastest speed whose clocks cover the PIO mode at the bus clock, reading the `D0h` byte as active = high nibble + 3 and recovery = low nibble + 4 clocks, which HardTime's times fit. Linux's own PIO list (0, 3, 7, 10, 11) is about one mode slower at each |
| ATronics 2015PL (`2015pl`), driver table | default | default | default | PIO 3 | PIO 4 | PIO 4 of the next slower bus clock (one count less in each register) | 2015PL.SYS's three tables, by bus clock (25 / 33 / 40 / 50 MHz). IORDY is turned on for PIO 3/4 when every drive has it |
| SiS 85C407 / MIC491 (`sis407`) | Normal | Normal | Medium | Fast | Fast | Fast | The BIOS Setup's three values |

## Known gaps

- Primary channel only; both drives get the same setting.
- The 8-bit (task file) timing of the chips that have one is left as it is.
- Winbond: the second timing register of each drive (IORDY, FIFO, address setup) gets WBIDE's fixed `0Dh`, not a value worked out per drive; on the secondary (`/P:2`) `0Fh`, IORDY off (`07h` with prefetch on), unless `/IORDY:ON` is given.
- UMC UM82C418 / UM85C418F: jumper-configured and not detected; use `DRIVE`.
- The Holtek HT-6560B probe has to write a timing. It writes back the one VLBPIO set last (from the `VLBPIO=` variable), so IDETEST runs after VLBPIO keep the setting; before any VLBPIO run it writes the timing the VLB Edition of MR BIOS set at POST, or on another BIOS HTIDE's default, the slowest.
- The SiS probe writes only the `F3h` handshake, as the drivers' probes do, and doesn't change the setting. VLBPIO leaves the wait state it set in the `VLBPIO=` variable, so the readout can show it.
- With HTIDE.SYS loaded, none of the three tools can work on a Holtek card: see `sources/holtek-htide-2.41/notes/chip-access.md`.
- IORDY is only switched on the 2015PL (by the drives), the PDC20630 (`/IORDY:ON`) and the W83759A (off with `/P:2` unless `/IORDY:ON` is given; `/IORDY:OFF` on the primary).

## Build

Open Watcom, 16-bit DOS. The source includes `../common/probe.c`, which brings in the probes and the timing readout from `../common/detect.c`, shared with IDETEST.

    wcl -bt=dos -ms -0 -os -wx vlbpio.c

## Licence

Written in 2026 by Douglar. To the extent possible under law, the author
has dedicated all copyright and related rights in this document to the
public domain worldwide, under CC0 1.0
(https://creativecommons.org/publicdomain/zero/1.0/). It is distributed
without any warranty.
