# HARDTIME

HardTime times a VL-bus IDE card's data port at every setting the card's chip takes. For each setting it times reads and writes, 16-bit and 32-bit, with prefetch off and on, and writes one CSV row per measurement.

**Why:** IDETEST measures one setting per run, and VLBPIO's six levels give only a few distinct settings on most chips. HardTime collects the per-setting times needed for a table of waits by chip, setting, width, direction and prefetch, from which unsampled settings can be interpolated (for 86Box's chip models among others). It also shows which cards work 32-bit and which work with prefetch.

```
HARDTIME file.csv [controller] [/BUS:n] [/NO32] [/NOPF] [/LABEL:text] [/RESTART[:n]] [/XTIDE[:n]]
```

| Switch | What |
|---|---|
| `file.csv` | The results. Rows are appended; the header goes only into a new file |
| `controller` | One of VLBPIO's controller names: `via via496 qdi winbond holtek opti add2 adi2 lion3 cmd vic promise sis umc 2015pl sis407`. Default: detected, as VLBPIO does. A name is a manual override, as in VLBPIO: `via via496 opti lion3 sis umc sis407` are timed even when their probe finds nothing |
| `/BUS:n` | VL-bus clock in MHz. Default: measured |
| `/NO32` | 16-bit transfers only |
| `/NOPF` | Prefetch off only: each setting runs once |
| `/LABEL:text` | Added to the controller column |
| `/RESTART` | Ignore an interrupted run and start from the first setting |
| `/RESTART:n` | Ignore an interrupted run and start from run n (the CSV's `run` column), still appending to the CSV. For going back over a stretch, or past a setting that keeps hanging |
| `/XTIDE[:n]` | Time the master on an 8-bit XT-IDE card at port n (hex, 200 to 3E0, default 300) instead of the primary channel: one run, `bits` 8, ns per byte, on any CPU from an 8088 up. The `setting` column has the card's mode, hi-speed or compatibility (`common/xtide.c`) |

Exit codes: 0 done; 1 no ATA drive as primary master, or the controller asked for wasn't found and can't be set without its probe; 2 stopped with Esc, or the CSV couldn't be written; 3 any other error (usage, Windows running, no 386).

## What it does

1. Finds the bus clock, the CPU (type, clock, and whether its L1 cache is off), the controller and the primary master, with VLBPIO's code. The drive must be ATA. It's set to its fastest PIO mode once (SET FEATURES), and keeps that mode for the whole run.
2. If no chip is found, it asks which card it is, with IDETEST's list of the cards no probe finds. A jumper card then gets IDETEST's jumper questions (`common/jumpers.c`). The answers go into the controller column, for example `DTC 805, Configured for VLB <= 33 MHz, setting A`. Only the current setting is timed then: change the jumpers and run HardTime again for the next one. For "PCI, ISA, or unknown" and "ISA IDE card" it guesses the bus and its clock instead, from how fast the ATA status register answers (`common/busclk.c`). With stdin redirected nothing is asked, and the column reads `not detected`.
3. Picks a test sector no partition uses: the last sector after the last partition, or the last one before the first partition, or sector 1 on a disk with no partition table. HardTime only reads it. If every sector is in a partition, sector 0 is read instead, and the Test sector line says so.
4. Reads the test sector at the slowest setting as the reference, and the 16-sector block that starts at it (or ends at it, at the end of the disk) twice, as the multi-sector reference. If the two reads differ, the multi-sector check is left out. The block may lie in a partition: it is only read. Then it checks whether the drive takes WRITE BUFFER (E8h). Last, still at the slowest setting and once for each prefetch state, it checks whether 32-bit transfers work: 32-bit reads of the test sector, and a 32-bit WRITE BUFFER read back with READ BUFFER. A direction that moves only 16 bits per transfer is left out at every setting with that prefetch state, and a prefetch state where neither works gets 16-bit rows only. Some cards are never timed 32-bit, without the check: the ADD2 and the PiC 1288A-125 (no 32-bit transfers), the Promise PDC20230B (32-bit needs a special unlock and gains nothing), and the CMD 640 with prefetch off (its data port takes 32-bit only with read ahead on). The run screen says which.
5. Runs every setting, slowest first, each with prefetch off and then on where the chip has a prefetch bit:
   - sets the chip with VLBPIO's setter, and reads IDENTIFY to compare with the reference;
   - **reads**: READ SECTORS of the test sector 16 times, 16-bit, then 16 times 32-bit. After the first read the data comes from the drive's buffer, so the time is the data port's. Each read is compared with the reference;
   - **multi-sector reads**: READ SECTORS of the 16-sector block in one command, twice, 16-bit, then 32-bit if the 32-bit reads worked. Between sectors the drive goes busy, and a chip that prefetches can read a word ahead past a sector's end, which then turns up in the wrong place. The single-sector reads can't show that, so this check is the one that tells whether prefetch is safe on the card. Its KB/s counts from the first sector's data to the last word, the drive's time between sectors included;
   - **writes**: WRITE BUFFER 16 times, 16-bit, then 32-bit. Each write fills the drive's sector buffer and never reaches the media. After each width the slowest setting is put back, and READ BUFFER (E4h) reads the buffer to check what arrived. A drive that refuses WRITE BUFFER gets read times only;
   - puts the slowest setting back and appends the rows.
6. At the end it leaves the chip at its slowest setting. Run VLBPIO to set the speed you want.

Each figure is the fastest of the 16 transfers, in ns per transfer: a 16-bit word or a 32-bit dword. It's timed with the 8254 (0.84 µs per count) over 256 words or 128 dwords, so about 3 ns per word. The timer reads themselves are in it: about 4.7 µs a sector at a 33 MHz bus (7 µs at 25), 18 ns a word or 37 ns a dword. Take that off to get the chip's own clocks. The OPTi and the CMD 640 are timed at their longest address setup (4 and 5 clocks), so VLBPIO's levels 1–5 are faster than the same active and recovery here.

Nothing is written to the disk except the CSV and `HARDTIME.RUN`. Those are written only while the slowest setting is in place.

## The settings

| Chip | Settings run, slowest first |
|---|---|
| Clock-count chips: VIA VT83C461 and VT82C496G, QDI, Winbond W83759A, Holtek, OPTi, ADD2, ADI/2, Lion3+, CMD 640, Opus VIC-X | Every active × recovery pair in VLBPIO's range for the chip (up to 16 × 16 = 256), ordered by total cycle, then by active clocks |
| Promise PDC20230C / 20630 | Speed 0–7, then speed 7 + max (1F2h bit 6), + fast (1F4h bits 6/7), + both. Then the same four at speed 7 with `1F3h` bit 7 clear (`b7=0`), as PROMISE.SYS writes it with both drives at speed 7. Last, for a master with PIO 3 and IORDY, the chip's IORDY mode (`1F4h` bit 4, bit 5 for such a slave): speed 1, PROMISE.SYS's `/D0:A`, and the four at speed 7. A hang skips only the rest of its group |
| SiS VL-IDE | Wait states 7 down to 0 |
| UMC UM8672F | Linux's speeds 0–11, then speed 11 with the vendor driver's DCh field |
| ATronics 2015PL | The vendor driver's three tables (default, PIO 3, PIO 4) for each bus class (50, 40, 33, 25 MHz) |
| SiS 407 | Normal, Medium, Fast |
| Anything else | The current setting only |

**HT-6560B, active 2:** all 210 settings run, active 2 with recovery 2–15 included. At 33 MHz 2 + 15 failed on a Transcend and a Swissbit CF, and 2 + 14 on a Transcend and a SMART CF; after it no card answered again at any setting for the rest of the run, so expect to power the PC off and resume with the same command (the setting is then recorded as `HUNG`, and the faster ones are skipped). At a slower bus clock they may pass.

Prefetch runs twice (off, on) only when VLBPIO's setter has a prefetch bit for the chip, and not with an ATAPI drive on the channel or with `/NOPF`. The coded settings come from VLBPIO's level setters through `g_code` (`vlbpio.c`).

## Hangs

A fast setting can hang the PC. Before each setting HardTime writes its place to `HARDTIME.RUN` (in the CSV's folder) and commits it to disk.

- **After a reset**, run HardTime again with the same CSV. If the CSV, controller and drive match, it writes HUNG rows for the setting that was running and carries on with the next.
  - On a clock-count chip it then skips any setting with no more active and no more recovery clocks than one that hung, with the same prefetch state.
  - On a coded chip it skips every later setting with the same prefetch state (on the Promise only within its group: plain, bit 7 clear, IORDY).
  - Skipped settings get rows that say so.
- **Answers carried over:** a run on a card picked from the list keeps the answers in `HARDTIME.RUN`, so a resumed run doesn't ask again.
- **Esc** stops after the current setting. The next run carries on from there, not as a hang. `/RESTART` starts over.
- **When a run ends**, `HARDTIME.RUN` is deleted.

Put the CSV on a floppy if you can. HardTime only writes it at the slowest setting, but a disk on the card under test is still at risk.

## CSV columns

A CSV started by an older HardTime with other columns is still appended to: the new rows get their own header line first.

| Column | What |
|---|---|
| `hardtime_version` | The build, yymmdd.hhmm |
| `controller` | The chip found (VLBPIO's exact name), or the card and jumper answers from the list, plus `/LABEL` |
| `drive_model`, `serial_hash` | From IDENTIFY. The hash is IDETEST's: 24-bit FNV-1a of the serial in upper case |
| `test_sector` | The LBA read |
| `bus_mhz` | The bus clock used |
| `cpu` | The CPU, its clock, and `L1 off` when the CPU's cache is off, for example `Am5x86, 133.4 MHz`. The data-port times depend on the CPU as well as the card |
| `run`, `runs` | This setting's number and the total (setting × prefetch state) |
| `setting` | In words, for example `active 4 + recovery 6 clocks`, `wait states 3`, `speed 7 + fast` |
| `active_clk`, `recovery_clk`, `active_ns`, `recovery_ns`, `cycle_ns` | Clock-count chips only |
| `chip_byte` | Coded chips: the byte the setter wrote (as VLBPIO's `VLBPIO=` byte) |
| `prefetch` | `off`, `on`, or `none` (no prefetch bit known) |
| `bits` | 16 or 32 |
| `read_ns`, `read_kbs` | ns per transfer and KB/s. Empty when the reads failed or 32-bit moved only 16 bits |
| `read_check` | `OK`, `BAD n words` (the most in any of the 16 reads), `16 bits per transfer`, `not tested: 16 bits per transfer` (the check at the start), `FAILED: READ SECTORS`, `HUNG`, `skipped` |
| `write_ns`, `write_kbs` | The same for WRITE BUFFER |
| `write_check` | `OK`, `BAD n words` (READ BUFFER at the slowest setting), `16 bits per transfer`, `not tested: 16 bits per transfer`, `FAILED: WRITE BUFFER`, `not checked: READ BUFFER refused`, `no WRITE BUFFER`, `HUNG`, `skipped` |
| `multi_kbs` | KB/s of the multi-sector read: the faster of the two |
| `multi_check` | `OK`, `BAD n words in m of 16 sectors` (the worse of the two reads), `FAILED: READ SECTORS stopped at sector n of 16`, `not checked: no 32-bit reads`, `not checked: stopped after n sectors, XXh` (the reference read at the slowest setting stopped early, with that status), `not checked: reference read differently`, `not checked: no memory`, `not checked: no reference block` (older builds), `HUNG`, `skipped` |
| `error` | For the setting: `the chip didn't take the setting`, `no answer to IDENTIFY`, `IDENTIFY read n words wrong`, `1F4h bit 4 (IORDY) reads back 0` (the Promise didn't keep the IORDY bit), `HUNG: ...`, `skipped: ...` |

## Combining runs

Each analysed CSV is archived on its own in `testing/ArchiveTests`. `tools/hardtime2csv.pl` joins them into one table, `testing/ArchiveTests/HARDTIME.CSV`: the columns above, then `l1` (`on` or `off`, from `cpu`; empty for CSVs older than that column) and `log` (the file the row came from). Columns an older CSV lacks are left empty, and a row a resumed run repeated is kept once, the newest.

```
perl tools/hardtime2csv.pl testing/ArchiveTests/HARDTIME*.CSV > testing/ArchiveTests/HARDTIME.CSV
```

## Building

Open Watcom 2.0, in this folder (the path has a space, so use relative paths):

```
wcl -bt=dos -mm -0 -os -wx -q hardtime.c
```

It includes `../vlbpio/vlbpio.c` with `VLBPIO_LIB` defined, which leaves out VLBPIO's `main`. So a change to VLBPIO's setters, or to `common\`, means rebuilding HardTime too. The medium model is needed: the code is over 64 KB.

## Licence

Written in 2026 by Douglar. To the extent possible under law, the author
has dedicated all copyright and related rights in this document to the
public domain worldwide, under CC0 1.0
(https://creativecommons.org/publicdomain/zero/1.0/). It is distributed
without any warranty.
