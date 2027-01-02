# VL-bus IDE chip testing

Test results for each chip: the runs of IDETEST, VLBPIO and HardTime on Douglar's Am5x86-133 board (33 MHz VL-bus), with the log each comes from. The chips themselves, their detection and their timing registers are in [CHIP-LIST.md](CHIP-LIST.md); the summary table there (Read, Write, Latency, 32-bit, Prefetch) comes from these runs.

## Not tested yet

| Chip | Why |
|---|---|
| Adaptec AIC-25PC10 | The card (GSI's, with the CL-PD7232) finds no drive on the VL-bus board's IDE port, and its floppy ports don't work either |
| Mach Speed GTK6189 | The cards have no IDE connector |
| OPTI 82C611 | No card yet |
| Opus Op VIC1 | The card finds no drive. Nobody known has a card with a ProChip PR4030, probably the same chip |
| Opus Op VIC3 | No card yet |
| QDI Vision 5500 | Never seen |
| SIS 85C407 | The card finds no drive. On the Micronics board the BIOS has to turn the IDE port on (`102h` bit 0) |
| Tans TS8310 | The card finds no drive |
| VIA VT82C496G | Probably only part of a motherboard chipset |

## Chips

### ADD2 DW729

- **32-bit and read ahead:**
  - With nothing set in `87h`, 32-bit moved only 16 bits per read.
  - With `11h` (bits 4 and 0) written, VLBPIO's check failed at level 0: IDENTIFY differed from word 1, and 80 of 256 sectors differed (ADD2-CF4, build 261129.1715).
  - With `00h` every level 0–5 passed VLBPIO's check and IDETEST's verify (ADD2-CF2, build 261129.2112):
    - level 5 (`00h` timing): 324 ns per word, raw test 6,635 KB/s read, 5,518 write, random reads 0.36 ms;
    - levels 3 and 4 both 412 ns;
    - 32-bit moved only 16 bits per read at every level, with or without the VLB sync.
  - With `/PF:ON` (`01h`, ADD2.TXT, build 261129.2112):
    - writes were unchanged;
    - reads were slower at levels 0–2: 1,685, 3,297 and 4,405 KB/s against 2,525, 4,398 and 4,716 without it (1129, 560 and 412 ns per word against 802, 471 and 442);
    - at level 3 it read 5,090 KB/s (354 ns per word), but every read pass failed verify, with the bad words different on each pass (read side);
    - so read ahead gives no gain on this card, and 32-bit still moved only 16 bits per read.
  - HardTime (build 261208.1919) agrees: with read ahead on, a read takes the whole active + recovery cycle, against the active time alone without it (at active 16 + recovery 16, 1126 ns per word against 737), so it is slower at every setting it reached.
  - With read ahead on, HardTime's 16-sector READ SECTORS check failed on a Swissbit SFCF8192 at every setting tried: 3810 bad words in 15 of 16 sectors, while single-sector reads and the same check with read ahead off were right. On a TS4GCF at the same settings the check passed with read ahead on too; that run only reached the slow settings (it hung at active 14 + recovery 16 and stopped after 80 of 512). The full TS4GCF run below fails the check at recovery 1 only. Why the two cards differ is not settled.
- **HardTime, all settings (build 261208.1919, TS4GCF serial hash 10F9DF, L1 on; `HARDTIME ADI2 ADD2 - TS4GCF 10F9DF.CSV`):** all 256 settings (active and recovery 1–16 clocks), read ahead off and on. No hang. 32-bit moved only 16 bits per transfer at every setting, as before.
  - **Read ahead off:** a 16-bit read takes about active + 8.6 clocks, whatever the recovery: 318 ns per word at active 2 up to 737 ns at 16 (259 ns at 1 + 1). Writes take about one clock more, with read ahead off or on.
  - **Read ahead on:** a read takes the whole cycle, active + recovery + about 5.5 clocks, down to 229 ns per word at 1 + 1 and 2 + 1; slower than with it off from about 4 + 4 up (1,126 ns at 16 + 16).
  - **16-sector check with read ahead on:** failed at recovery 1 for 15 of the 16 active times, with 7–12 bad words in as many of the 16 sectors (one bad word per sector); the single-sector reads and writes at those settings passed. With recovery 2 or more it passed (one exception below). With read ahead off it passed at every setting, recovery 1 included. Best that passed: 6,235 KB/s with read ahead off (1 + 6), and 6,907 with it on at 1 + 1, the one recovery-1 setting that passed.
  - **Slow settings, runs 17–46:** at active 11–16 with recovery 10–16 (cycles of 26–30 clocks) the card failed some reads and writes (WRITE BUFFER and READ SECTORS errors), then didn't answer IDENTIFY for several settings (11 + 16, 12 + 15 with read ahead on, 15 + 11, 16 + 10), and from run 47 on worked again. The earlier run hung at 14 + 16, in the same range. Faster settings were all right.
- **Second header (IDE 2), VLB Edition and the original MR BIOS:** with any device on IDE 2 no drive is found, on IDE 1 either, under both BIOSes, so it is the card, not the VLB Edition. Photos of the card show IDE 2 (IDE1 on the silkscreen) sharing the first header's data lines, pins 1–20 joined pin for pin, with its own control lines on pins 21–40: the chip's second channel on a shared data bus. A device there probably drives that bus while its channel is off. No register or jumper that turns it on is known; `JP22`–`JP25` beside the chip has no pins fitted.
- **HardTime at a 25 MHz bus (build 261212.2124, Am5x86 at 100 MHz, the same TS4GCF; `HARDTIME ADD2 25MHz - TS4GCF 10F9DF.CSV`):** all 256 settings, read ahead off and on, 16-bit, and every check passed: no hang, no lost IDENTIFY, and the 16-sector check passed with read ahead on at recovery 1 too.
  - **Times:** every one is 1.333 times the 33.3 MHz run's (33.3 / 25), so the clock counts match: reads active + 8.6 clocks with read ahead off (recovery ignored), the whole cycle + 5.6 with it on; writes active + 9.6 either way. The chip counts VL-bus clocks. At 1 + 1: 347 ns per word with read ahead off, 308 with it on; at 16 + 16: 985 and 1,503.
  - **16-sector check, best:** 5,160 KB/s with read ahead on (2 + 1), 4,670 with it off (1 + 11).
  - **The 33.3 MHz failures didn't come back.** The slow settings that failed at 33.3 MHz (cycles of 26–30 clocks, 780–900 ns) passed here at the same clock counts (1,040–1,200 ns) and at the same times in ns (about 20–22 clocks). Recovery 1 with read ahead on passed at 40 ns (one clock here) where it failed at 30 ns. So the slow-setting failures follow neither the clock count nor the time in ns, and may have been the card's: it had been locked and erased not long before (below). The recovery-1 failure may be a time limit.
- **32-bit with `87h` bit 4 (ADD2.TXT, test build 261202.2041, since removed):**
  - Bit 4 was set before each 32-bit command and cleared after it, as ADD_IDE.SYS does, with read ahead off.
  - Without VLBPIO run first (the chip as the BIOS left it) the raw test wrote, then a read failed at the 64th sector of a command.
  - At VLBPIO level 0: 802 ns per word, 1,840 ns per dword (13% slower than two 16-bit words), raw test 2,119 KB/s read, 2,010 write, passed verify.
  - Level 1: 471 ns per word, 936 per dword (+1%), 4,134 / 3,750, passed.
  - So 32-bit with the bit set returns the right data but runs as two 16-bit cycles, with no gain.
  - The level 1 run passed, then the TS4GCF card stopped answering for good: IDETEST's first IDENTIFY after VLBPIO set level 2 got no answer, before any level 2 command had run, so it failed at the end of the level 1 run or as the level 2 timing went in (level 3 was never run). It didn't answer at level 4, after cold boots, or in a USB CF reader.
  - **It wasn't dead: it was locked with an ATA password.** A secure erase with the master password (CFPROBE `/ERASE`: SECURITY ERASE PREPARE and SECURITY ERASE UNIT) cleared the lock. A second TS4GCF (serial hash 10F9DF) was locked the same way and came back the same way.
  - Recovery wasn't clean: after the erase both cards still failed on a few boots, then started working again. They are being left powered and in use to see whether they need a long internal clean-up (garbage collection) after the erase (Douglar).
  - Its CFPROBE log (build 261204.0829, CFPROBE - TS4GCF 10F9DF.TXT) shows what a locked card looks like: every stage works up to IDENTIFY, word 128 is `0007h` (security on, a user password set, LOCKED; master password revision `FFFEh`, the factory value), and every sector read is rejected with ABRT.
  - Its logged runs (ADI2-CF4, CMD-CF4, 230C-CF4, and the November CF4 runs in the archive) all passed verify, so what locked it isn't known. A third TS4GCF, also checked with CFPROBE, was never locked.
  - The likely cause for both: a write command reached the card garbled into SECURITY SET PASSWORD (`F1h`), so the next sector of test data became the password, and the lock took effect at the next power-on.
  - Bit 4 is never set: VLBPIO and vlbide.asm write `87h` as `00h` or `01h`, and the IDETEST build that set it is gone. IDETEST now sends SECURITY FREEZE LOCK before its write test, so a garbled command can't lock a card again.

### Appian ADI/2

- **HardTime (build 261208.1919, TS4GCF serial hash 10F9DF, L1 on; `HARDTIME ADI2 ADD2 - TS4GCF 10F9DF.CSV`):** all 256 settings (active and recovery 1–16 clocks), read ahead off and on, 16- and 32-bit. Every read, write and 16-sector check passed.
  - **Read ahead (bit 7 of registers 6 and 11, as VLBPIO's `/PF` sets it) changed nothing:** the data-port times and the 16-sector check were the same with it off and on, to a few ns.
  - **16-bit reads** take the longer of active + recovery + about 2.5 clocks, and active + about 6.6 clocks: 259 ns per word at the fastest settings (1 + 1 to 2 + 3) up to 1,035 ns at 16 + 16.
  - **16-bit writes** are a little quicker at the fast settings, the longer of active + recovery + about 2.6 clocks and active + about 3.7 clocks: 229 ns per word from 1 + 1 to 2 + 2.
  - **32-bit** works both ways: reads 432 ns per dword at 1 + 1 (+20% against two 16-bit reads), writes 282. From about 4 + 4 up a dword takes two cycles.
  - **16-sector check:** best 7,522 KB/s 32-bit (2 + 1) and 6,424 16-bit.
  - **With L1 off** (`HARDTIME 2015PL ADI2 CMD640 - TS4GCF 10F9DF.CSV`; HardTime's CPU loop ran at 22.3 MHz): about 18 ns more per 16-bit read, 34 per 32-bit read and 24–42 on average per write. The card's own timing is the same.
- **HardTime at a 25 MHz bus (build 261222.1110, Am5x86 at 100 MHz, TS4GCF serial hash F410B1, L1 on; `HARDTIME QD6500 W83759A ADI2 2015PL SiS611 25MHz, SiS611 - TS4GCF F410B1.CSV`):** all 256 settings, read ahead off and on, 16- and 32-bit; every check passed. In clocks every time is the 33.3 MHz run's to about 0.1. Best 16-sector check: 5,642 KB/s, 32-bit at 2 + 1.

### Atronics IDE-2015PL

- **HardTime at a 25 MHz bus (build 261222.1110, Am5x86 at 100 MHz, TS4GCF serial hash F410B1, L1 on; `HARDTIME QD6500 W83759A ADI2 2015PL SiS611 25MHz, SiS611 - TS4GCF F410B1.CSV`):** the 12 settings, every check passed, the same clocks as at 33.3 MHz to 0.2. A 16-bit word takes 1,503 ns read and 1,221 written at every setting; a dword 2,612 ns down to 615 (`04h`). Best 16-sector check: 5,162 KB/s.
- **HardTime (build 261208.1919, TS4GCF serial hash 10F9DF, L1 on; `HARDTIME CMD640 2015PL - TS4GCF 10F9DF.CSV`):** the 12 settings VLBPIO's setter knows (the driver's default, PIO 3 and PIO 4 tables for each bus class). Every read, write and 16-sector check passed.
  - 16-bit reads took 1,126 ns per word and writes 917 ns at every setting: the timing registers don't change 16-bit transfers.
  - 32-bit reads and writes follow the `01h` count: two cycles of (count + 3) clocks per dword, plus the 1.2 clocks (36 ns) of overhead every chip shows in this test. That runs from 1,958 ns (default table for 50 MHz, `1Dh`) down to 458 ns (the PIO 3 or PIO 4 table for 25 MHz, `04h`). On this 33 MHz bus VLBPIO's level 4 (PIO 4 table, `05h`) gave 524 ns, and level 5 (the 25 MHz values) 458 ns.
  - The 16-sector check read up to 6,892 KB/s 32-bit, and 1,655 KB/s 16-bit.
  - **With L1 off** (the same 12 settings earlier in this file, and `HARDTIME 2015PL ADI2 CMD640 - TS4GCF 10F9DF.CSV`; HardTime's CPU loop ran at 22.3 MHz): 20 ns more per word and 32–40 ns more per dword. The card's own timing is the same.

### Chaintech CT9000

- **IORDY in the runs below:** IDETEST's picture called the IORDY jumper JP5. On the card IORDY is JP6, and JP5 is the IRQ. If JP5 was the one moved, the "IORDY on" and "IORDY off" runs differ in the IRQ jumper instead, and the labels don't count.
- **Compatibility:** picky about CF cards.
  - In build 261202.1053 runs (CT9K-CF4, CT9K-CF8):
    - the TS4GCF22IG14IMB (PIO 4 with IORDY) gave bad dwords at Mode 0 with IORDY off (62,975) and at Mode 3 with IORDY on (2,332), the same words wrong in every read pass;
    - a 515 MB Samsung CF card read sector 0 wrong at Mode 0 (all zeros, then a partition table that doesn't fit the card), so nothing was written;
    - an 8 GB SFCF8192H1BO2TO didn't answer IDENTIFY;
    - an 8 GB InnoDisk iCF4000 passed every run, as did a 509 MB SMART CF card earlier (CT9K-CF2).
  - In the JUMPER runs (build 261202.1108), with the same iCF4000 at 33 MHz:
    - Mode 3 and Mode 1 with IORDY on passed;
    - Mode 0 with IORDY on, the PC didn't finish POST;
    - Mode 0 with IORDY off, no drive was found: the status and error registers (`1F7h`, `1F1h`) read back `A0h`/`A1h`, the drive select byte last written, while the alternate status at `3F6h` read the drive's `50h`, and some of their 16-bit aliases read the right values. That is the card's read timing, not the drive; it contradicts the CT9K-CF8 Mode 0 run with IORDY off, which passed.
  - Douglar's fastest CF card didn't work on the card at all.
- **Testing:** CT9K-CF8 (build 261202.1053) with an InnoDisk iCF4000 8 GB CF card (16,128,000 sectors; PIO 4, CF PIO 6, MWDMA 2, UDMA 4; 2 sectors per block), bus jumper at 33 MHz. That build lost the speed answer from the log (its controller text didn't fit); Douglar gave it as Mode 0 for the first run and Mode 3 for the other two
  - Mode 3 (240 ns), IORDY off: data port 16-bit 442 ns per word (4,419 KB/s), 32-bit 727 ns per dword (5,375 KB/s), +22%. Buffered reads (32-bit): 3,107 KB/s for 1 sector per command, 4,698 for 8, 4,943 for 64; READ MULTIPLE x 2 4,017. Raw test (32-bit, LBA, 2 sectors per block): all five verify passes OK, reads 5,694 KB/s, write 5,005. Random reads average 0.24 ms. IDETEST's estimate: PIO 2
  - Mode 3, IORDY on: the same within 1% (32-bit 733 ns per dword, +21%; reads 5,694, write 5,000; random 0.24 ms)
  - Mode 0 (600 ns), IORDY off: 16-bit 832 ns per word (2,349 KB/s), 32-bit 1,506 ns per dword (2,594 KB/s), +10%. Raw test passed: reads 2,668 KB/s, write 2,540. Random reads average 0.34 ms. IDETEST's estimate: PIO 1
  - Register reads took 1,641–1,643 ns at `1F7h`, `3F6h` and the motherboard's port `61h` alike, in every run
  - JUMPER (build 261202.1108), IORDY on: Mode 3 reads 5,694 KB/s, write 4,854, random reads 0.24 ms; Mode 1 reads 3,112, write 2,890, random 0.31 ms. IDETEST's estimates: PIO 2 and PIO 1
  - IDEPROBE dumps between those runs (build 261202.1336, /W /ALL): every IDE register answered at the ISA time of an empty port (1,280 ns by its loop), whatever the jumpers; no unlock sequence got an answer, no port in `100h`-`3FFh` changed with the jumpers, and the card decodes 10 address bits. No identifying register found. The card's own VGA ports (`3C0h`-`3DFh`) answered on the VL bus, in 239-422 ns, and decode all 16 address bits
- **HardTime (build 261223.1417, TS4GCF serial hash F410B1, 33.3 MHz bus, L1 on; `HARDTIME UM82C871F UM85C418F CT9000 W83759F - TS4GCF F410B1.CSV`):** bus jumper at 33 MHz, IORDY (JP6) off. Every check passed at both modes, on the card model that gave bad dwords before.

  | Mode | 16-bit read | 16-bit write | 32-bit read | 32-bit write | 16 sectors (KB/s) |
  |---|---|---|---|---|---|
  | 3 (240 ns) | 12 clk | 11 clk | 21 clk | 21 clk | 4,647 |
  | 0 (600 ns) | 25 clk | 24 clk | 47 clk | 47 clk | 2,412 |

  - Less HardTime's own time. They fit cycles of 9 and 22 clocks, the plain W83759's modes 2 and 0 for a bus of 33 MHz or slower; the W83759F takes the same times to the clock at 240 ns.
  - The TS4GCF's bad dwords came with JP6 not known to be off (see the first point), so IORDY may have been the cause.

### CMD PCI0640B

- **Read ahead:** CMD's driver leaves read ahead off outside its own transfers, and so does the BIOS, which may explain the slow results seen before VLBPIO. With VLBPIO's default (read ahead on) Douglar's card is much faster.
- **HardTime (build 261208.1919, TS4GCF serial hash 10F9DF, L1 on; `HARDTIME CMD640 2015PL - TS4GCF 10F9DF.CSV`):** all 225 settings (active 2–16 and recovery 3–17 clocks), read ahead off and on. Every read, write and 16-sector check passed.
  - **Read ahead off:** a 16-bit read or write takes the longer of active + recovery clocks + about 18 ns, and active + 13 clocks + about 18 ns. That runs from 468 ns per word at 2 + 3 to 1,008 ns at 16 + 17, so below 13 clocks of recovery, recovery costs nothing.
  - **Read ahead on:** a 16-bit read takes the longest of active + recovery clocks + about 18 ns, active + 6 clocks + about 20 ns, and the board's 16-bit floor of 291 ns. So it reaches 291 ns for any cycle of 9 clocks or less with active 3 or less. Writes are the same as with read ahead off.
  - **32-bit:** reads work only with read ahead on, and take about twice the 16-bit time from active 4 up; at the fastest settings less, 465 ns per dword at 2 + 3. 32-bit reads with read ahead off, and 32-bit writes either way, moved only 16 bits per transfer. Later HardTime builds don't time the CMD 32-bit with read ahead off.
  - **It depends on the command:** HardTime's writes are WRITE BUFFER. With read ahead on, IDETEST's raw test wrote and verified 32-bit with WRITE SECTORS (10,185 KB/s on the ST31277A, `CMD 640 - ST31277A.TXT`), while its 32-bit IDENTIFY check failed in the same log (125 of 256 words). So with read ahead on, 32-bit works in READ and WRITE SECTORS but not in IDENTIFY or WRITE BUFFER. 86Box's CMD 640 now does the same (`VLB-IDE-README.md`, "CMD 640 32-bit").
  - **16-sector check:** passed at every setting with read ahead on, 16- and 32-bit. Best: 6,988 KB/s 32-bit (2 + 4), 5,761 16-bit with read ahead on, 3,777 with it off.
  - **With L1 off** (`HARDTIME 2015PL ADI2 CMD640 - TS4GCF 10F9DF.CSV`; HardTime's CPU loop ran at 22.3 MHz): about 18 ns more per 16-bit read, 34 per 32-bit read and up to 82 per write, and 120–1,400 KB/s less in the 16-sector check. The chip's own timing is the same.
- **HardTime at a 25 MHz bus (build 261212.1649, Am5x86 at 100 MHz, the same TS4GCF; `HARDTIME CMD640 25MHz - TS4GCF 10F9DF.CSV`):** all 225 settings, read ahead off (16-bit) and on (16- and 32-bit), every check passed. Every time is 1.333 times the 33.3 MHz run's, so the clock counts match, the board's 16-bit floor included: reads and writes the cycle + about 4.3 clocks with read ahead off (the address setup), reads the cycle + about 1.1 with it on. The chip counts VL-bus clocks. At 2 + 3 (200 ns): 16-bit reads 625 ns with read ahead off and 386 with it on, 32-bit 615 ns per dword, writes 625. The 16-sector check's best: 5,236 KB/s 32-bit and 4,315 16-bit with read ahead on (2 + 3), 2,832 with it off.
- **Secondary channel (IDETEST 261212.1649 and VLBPIO 261212.2124, `/2 /V`, VLB Edition `76805f59…`, 25 MHz bus; `CMD640 - secondary lock (PROBE).TXT`):** a drive on the card's second connector only, nothing on the primary. The chip is at `078h`/`07Ch` (`50h` = `BEh`, revision 2); `51h` = `00h`: the secondary off, and nothing answers at 170h. VLBPIO `3 /2` found the CMD 640 and then locked the PC. Its log stops after the probe line: the next write to the log comes after the channel setup, where VLBPIO reads `51h`, reads `177h` (`FFh`), writes `51h` with bit 3 set and reads `51h` again. So setting `51h` bit 3 locks this card, as it stopped the VLB Edition `0ee24b96…` at POST code `E1h` right after the same write. The card's second connector is labelled "ISA IDE": a plain ISA port, not the chip's secondary, so the bit turns on a channel the card probably doesn't wire. Yet the drive on that ISA port didn't answer at `170h` either (IDETEST `/P:2` found nothing, and the BIOS knew no hard disk): the port is probably off, or at another address, by a jumper on the card.

### DTC 805

- **Jumper runs (DTC805.TXT, build 261201.1645, raw test, 32-bit, the TS4GCF22IG14IMB CF card):** both passed verify. W5 was moved between the two runs (Douglar)
  - **F, W5 in its 33 MHz position:** 383 ns per word, 668 ns per dword (32-bit is two 16-bit cycles, but 15% faster than 16-bit reads); reads 5,734–5,745 KB/s, write 4,904, random reads 0.37 ms. 383 ns is about what the other chips reach at their fastest on this board, so the card is at the bus's limit there and the 240 ns cycle can't be checked from it
  - **0, W5 in its 50 MHz position:** 1,277 ns per word, 2,521 per dword; reads 1,502–1,503 KB/s, write 1,478, random reads 0.62 ms. Less the ~51 ns that the W5-off runs of 0 and 8 (build 261201.2053, below) add to the cycle, that is about 1,226 ns, 41 clocks at 33 MHz, near the 40 clocks estimated for 0 in the 50 MHz column (1,200 ns in the W5-on column)
- **Jumper runs (DTC805.TXT, build 261201.1933, same card and test):** both passed verify. The setting question was skipped both times, so only W5 is in the log
  - **W5 off:** 383 ns per word, 668 per dword, the same as F above; reads 5,747–5,752 KB/s, write 4,834, random reads 0.38 ms
  - **W5 on:** 501 ns per word, 969 per dword; reads 3,762–3,763 KB/s, write 3,598, random reads 0.42 ms
- **Jumper runs (DTC805.TXT, build 261201.2015, same card and test, W5 off):** four runs, settings F, E, then D twice (Douglar); all passed verify
  - **All four:** 383 ns per word, 668 per dword, the same as F in the earlier runs; reads 5,747–5,754 KB/s, writes 4,982–5,195, random reads 0.37 ms. The table's Read (5,754, setting D) and Write (5,195, the second D run) are from here
  - **What it shows:** F, E and D can't be told apart on this board: all three hit the same 383 ns limit, so none of them measured faster than the others, and the D and E estimates stay unchecked
- **Jumper runs (DTC805.TXT, build 261201.2053, same card and test, W5 off):** settings 0 and 8; both passed verify
  - **0:** 681 ns per word, 1,355 per dword (+0% for 32-bit); reads 2,731–2,733 KB/s, write 2,660, random reads 0.47 ms
  - **8:** 442 ns per word, 877 per dword (+1% for 32-bit); reads 4,124–4,125 KB/s, write 3,767, random reads 0.40 ms
  - **What it shows:** both are the table's cycle plus about 51 ns: 0 is 630 + 51 (21 clocks, so the estimate for 0 holds) and 8 is 390 + 52 (13 clocks). That fits the 21 − n clock steps. With the ~51 ns added, the earlier setting-0 run with W5 on (1,277 ns) comes to about 1,226 ns, 41 clocks of 30 ns, close to the 40 estimated. At these slower cycles 32-bit reads gain nothing, while F gained 15%
- **Jumper runs (JUMPER.TXT, build 261202.1108, same card and test, W5 off):** settings F and 7; both passed verify
  - **F:** 383 ns per word, 668 per dword (+15%), as before; reads 5,753 KB/s, write 5,037, random reads 0.37 ms
  - **7:** 471 ns per word, 936 per dword (+1%); reads 3,878 KB/s, write 3,572, random reads 0.41 ms. 471 is 420 + 51: 14 clocks, which fits 21 − n
  - **IDEPROBE** (build 261202.1524) before each run: the task-file registers read in 1,280 ns at both settings, the ISA bus's time, so the chip doesn't answer them on the VL bus (unlike the GoldStar cards). No unlock sequence got an answer, and no port changed with the setting
- **HardTime (build 261223.1442, TS4GCF serial hash F410B1, L1 on; `HARDTIME GM82C711 GM82C712 DTC805 ISA - TS4GCF F410B1.CSV`):** W5 in its 33 MHz position. Every check passed. Net clocks:

  | Setting | Bus | 16-bit read, write | 32-bit read | 32-bit write | 16 sectors (KB/s) |
  |---|---|---|---|---|---|
  | F | 33.3 MHz | 10, 9 clk | 21 clk | 19 clk | 5,202 (16-bit), 5,005 (32-bit) |
  | F | 25 MHz | 10, 9 clk | 21 clk | 19 clk | 3,888 (16-bit), 3,740 (32-bit) |
  | 7 | 33.3 MHz | 15, 15 clk | 30 clk | 30 clk | 3,720 (16-bit), 3,723 (32-bit) |

  - The chip counts bus clocks: the same at 25 and 33.3 MHz.
  - 7 is its chart's 14 clocks plus 1; F reads as if its cycle were 9 clocks, not the chart's 8.
  - The drive's registers answered at the ISA bus's speed (1,232 ns), as IDEPROBE had shown.

### GoldStar GM82C711

- **Testing:** GS711 runs in JUMPER.TXT (build 261202.1108, raw test, 32-bit, 1 sector per block, the TS4GCF22IG14IMB CF card), both passed verify
  - Setting 0: data port 16-bit 534 ns per word (3,660 KB/s), 32-bit 851 ns per dword (4,589 KB/s), +25%. Reads 5,169 KB/s, write 4,676, random reads 0.37 ms. IDETEST's estimate: PIO 2. The table's figures are from here
  - Setting 7: 740 ns per word, 1,388 per dword, +7%. Reads 2,744 KB/s, write 2,673, random reads 0.45 ms. IDETEST's estimate: PIO 1. So 0 is the fastest, as the jumper list says
  - The task-file registers answer on the VL bus, at the jumpered speed: IDEPROBE (build 261202.1524) read `1F1h`-`1F7h` and `3F6h` in 449 ns at setting 0 and 717-720 ns at setting 7, against 1,280 ns for the ISA bus; `170h` stays at ISA speed. No unlock sequence got an answer, and no other port changed with the setting. The GM82C712 times the same at both settings, so the two can't be told apart this way
- **HardTime (build 261223.1442, TS4GCF serial hash F410B1, 33.3 MHz bus, L1 on; `HARDTIME GM82C711 GM82C712 DTC805 ISA - TS4GCF F410B1.CSV`):** every check passed. Net clocks:

  | Card | Logged setting | 16-bit read, write | 32-bit read | 32-bit write | 16 sectors, 32-bit (KB/s) |
  |---|---|---|---|---|---|
  | GM82C711 | 0 | 13 clk | 25 clk | 23 clk | 4,503 |
  | GM82C711 | 5, really 3 | 16 clk | 31 clk | 29 clk | 3,720 |
  | GM82C712 | 0 | 13 clk | 25 clk | 23 clk | 4,500 |
  | GM82C712 | 4 | 17 clk | 33 clk | 31 clk | 3,513 |

  - **One clock a setting:** 4 adds 4 clocks to a word, and setting 7 added 7 in the runs above. The GM82C711's second run added 3, so its jumpers were at 3 (JP2 on 2-3, JP3 and JP4 on 1-2), not the 5 that was logged (Douglar thought they may have been misread). The CSVs keep the 5.
  - The two chips time the same.
  - The registers read in 491 ns at setting 3, on the VL bus.

### Holtek HT-6560A

- **HardTime, all settings (build 261209.2042, TS4GCF serial hash 10F9DF, L1 on; `HARDTIME HT6560A - TS4GCF 10F9DF.CSV`):** 196 settings (active 2–15, recovery 4–17), prefetch off and on, 16- and 32-bit. Every read, write and 16-sector check passed, 32-bit included.
  - **Prefetch off:** a 16-bit read takes the longer of the cycle + about 0.6 clocks and active + about 8.6 clocks: 318 ns at 2 + 4, 498 at 8 + 8, 976 at 15 + 17.
  - **Prefetch on:** a read takes the cycle + about 0.6 clocks, but no less than 229 ns; it gains wherever active + 8.6 clocks was the longer (229 against 350 ns at 3 + 4).
  - **Writes** take the cycle + about 0.6 clocks either way (200 ns at 2 + 4).
  - **32-bit** takes two cycles: no gain per word, some in the 16-sector check.
  - **16-sector check:** best 8,201 KB/s 32-bit and 7,298 16-bit with prefetch on (2 + 4, 2 + 5); 5,962 and 5,480 with it off.
  - **Repeat:** the same build ran again, all 392 runs and then runs 1–22 once more, by accident (kept out of the combined table: `Archive/HARDTIME HT6560A repeat - TS4GCF 10F9DF.CSV`). Every row passed again; reads and writes came within 7 ns of the first run on every row, and the 16-sector check within 0.6%.
- **HardTime at a 25 MHz bus (build 261212.1649, Am5x86 at 100 MHz, the same TS4GCF; `HARDTIME HT6560A 25MHz - TS4GCF 10F9DF.CSV`):** all 196 settings, prefetch off and on, 16- and 32-bit, every check passed, 2 + 4 included. Every time is 1.333 times the 33.3 MHz run's (33.3 / 25), so the clock counts match: reads the cycle + about 1.3 clocks with prefetch off and 0.6 with it on, writes the cycle + about 0.5. The chip counts VL-bus clocks. At 2 + 4 (240 ns): 16-bit reads 426 ns with prefetch off and 308 with it on, writes 308; the 16-sector check's best 6,166 KB/s 32-bit and 5,470 16-bit with prefetch on, 4,481 and 4,102 with it off. 32-bit reads don't scale so: with prefetch off, 84 of the 196 settings (the short recoveries) take 2 clocks fewer at 25 MHz.
- **IDETEST `/PROBE` on the VLB Edition (build 261209.2042, `Holtek HT-6560A - TS4GCF (PROBE).TXT`):** setup at Autodetect, PIO 2, prefetch on, 32-bit off; POST set level 2 (timing byte `44h`). IDENTIFY read with 32-bit `IN` matched ("32-bit: Yes"). `3E6h` answered `07h 07h 07h 00h` (86Box's model answers `0Fh`).

### Holtek HT-6560B

- **HardTime (build 261208.1919, L1 on; `HARDTIME HT6560B - TS4GCF SFCF8192.CSV`):** two runs, one per card (Transcend TS4GCF and Swissbit SFCF8192), each 420 runs of active 2–15 and recovery 2–16 clocks, slowest cycle first. Read ahead (config bit 5) off and on, 16- and 32-bit.
  - **Third run (build 261209.1710, which leaves out active 2 except 2 + 16; TS4GCF serial hash 10F9DF; `HARDTIME HT6560B UMC8672 W83759A - TS4GCF 10F9DF.CSV`):** runs 300–392 of 392 (the file starts at run 300). Every setting passed, down to 3 + 2, the fastest left.
    - **Fast settings, read ahead off:** a 16-bit read takes about the cycle + 1.6 clocks (229 ns at 4 + 2 and 3 + 2); writes 259–288 ns.
    - **32-bit pays off here:** 340 ns per dword read at 3 + 2, and the 16-sector check's best, 9,395 KB/s, against 7,275 16-bit.
    - **Read ahead on is slower** at every setting, as in the slow half: best 5,689 KB/s 32-bit. A dword at 3 + 2 takes 19 clocks with it on and 10 with it off, so VLBPIO leaves it off. The disk reads in the chip list (7,618 KB/s) were made with it on.
  - **Second run (build 261209.1558, which leaves out 2 + 15; TS4GCF and SMART CF serial hash B0ED15; `HARDTIME HT6560B - TS4GCF SMART CF.CSV`):** 418 runs each. Both cards failed together again, at 2 + 14 (run 261), the first active-2 setting after 2 + 15: READ SECTORS failed, then neither answered IDENTIFY at any setting to the end. 2 + 16 passed in both runs; every other active-2 setting tried (2 + 15, 2 + 14) has failed, with three different cards. Settings with cycles under 16 clocks are still untested.
  - **Both cards failed at the same point:** every setting passed down to 3 + 14; at 2 + 15 (run 237) READ SECTORS and WRITE BUFFER failed, and from then on neither card answered IDENTIFY at any setting, slower ones included, to the end of the run. Nothing failed on one card and not the other, and their times agree to 7 ns. So the failure comes from the chip or HardTime, not the card. 2 + 16 passed earlier in the same runs. Settings with cycles under 17 clocks were never reached. HardTime now leaves out active 2 with recovery 2–15 on the 6560B (2 + 16 stays).
  - **Read ahead off:** a 16-bit read or write takes the longer of the cycle + about 0.6 clocks and active + about 5.6 clocks: 527 ns at cycles of 17 clocks with active 3–12, 828 ns at 12 + 15.
  - **Read ahead on is no faster, and slower with long active times:** reads take about active + 9.6 clocks from active 9 up (707 ns at 14 + 3 against 589 off). Writes are the same as with it off.
  - **32-bit** gains nothing: a dword takes two 16-bit cycles (1,054 ns at 3 + 14), and the 16-sector check is the same speed.
  - **16-sector check:** best 3,444 KB/s (3 + 14).
- **HardTime at a 25 MHz bus (build 261212.1649, which still left out active 2 but 2 + 16; Am5x86 at 100 MHz, the same TS4GCF; `HARDTIME HT6560B 25MHz - TS4GCF 10F9DF.CSV`):** 196 settings, read ahead off and on, 16- and 32-bit, every check passed, down to 3 + 2. On the 118 settings the TS4GCF also ran at 33.3 MHz, every time is 1.333 times the 33.3 MHz one, so the clock counts match: reads the cycle + about 0.6 clocks with read ahead off and 1.3 with it on, writes the cycle + about 0.6. The chip counts VL-bus clocks. At 3 + 2 (200 ns): 16-bit reads 308 ns with read ahead off and 504 with it on, 32-bit 458 ns per dword (off), writes 347. The 16-sector check's best: 6,978 KB/s 32-bit and 5,442 16-bit with read ahead off (3 + 2); 4,261 and 3,497 with it on. 32-bit reads don't scale so: with read ahead on, the short recoveries take 2 clocks fewer at 25 MHz.

### Lion3+

- **HardTime (build 261208.1919, TS4GCF serial hash 10F9DF, L1 on; `HARDTIME Lion3 - TS4GCF 10F9DF.CSV`):** all 256 settings (active and recovery 1–16 clocks), 16- and 32-bit; HardTime has no read-ahead bit for the chip. Every read, write and 16-sector check passed.
  - **Only the total cycle matters:** at the same active + recovery the split makes no difference (1 + 12 and 12 + 1 both 648 ns).
  - **16-bit reads** take the cycle + about 8.6 clocks: 318 ns per word at 1 + 1, 1,218 at 16 + 16.
  - **16-bit writes** take the cycle + about 1.5 clocks, but no less than 229 ns (up to a cycle of 6 clocks).
  - **32-bit** works both ways. A dword read takes two cycles + about 12.3 clocks, about 5 clocks less than two 16-bit reads: 491 ns at 1 + 1. A dword write takes two cycles + about 3 clocks: 249 ns at 1 + 1.
- **HardTime at a 25 MHz bus (Am5x86 at 100 MHz, the same TS4GCF; `HARDTIME Lion3 25MHz - TS4GCF 10F9DF.CSV`):** all 256 settings, 16- and 32-bit, every check passed. In clocks every setting matches the 33.3 MHz run: 16-bit reads the cycle + 8.6 clocks (1,624 ns at 16 + 16 against 1,218), writes the cycle + 1.6. The times grow by 33.3 / 25 = 1.33: the chip counts VL-bus clocks, with no strobes of its own. The 16-bit write floor is 268 ns (229 at 33.3 MHz). 32-bit reads don't scale so: they take 2 clocks fewer at 25 MHz at every setting (2,966 ns a dword at 16 + 16, 74.2 clocks, against 2,285, 76.1).
- **Secondary channel (IDETEST 261212.1255, VLB Edition `59560493…`, Am5x86 at 100 MHz, 25 MHz bus; `IDETEST Lion3 - TS4GCF and CF CARD (secondary floats).TXT`):** a TS4GCF on the primary, a 2 GB "CF CARD" (ATA-7) on the card's second connector. 170h floats (FFh, no echo): the card's second connector didn't answer at all. The 2 GB card answers on the primary by itself (`IDETEST Lion3 - CF CARD 2GB.TXT`; partition type 55h, so no raw test). Register 6 read `00h`: bit 7 turns the second port on, and only the vendor's second-port driver (IDEPORT2.SYS) sets it; LION3.SYS writes `60h`. Nothing of ours sets it yet.
  - **Both runs at the chip's slowest:** POST left 00h 00h (16 + 16 clocks), 16-bit. The file test on the TS4GCF: 1,138 KB/s read, 1,002 write; 16-bit data port 1,709 ns a word, 32-bit 3,051 ns a dword; 16-bit write 1,342 ns. See the VLB Edition's chip list for why POST stayed at level 0.
  - **16-sector check:** best 6,897 KB/s 32-bit and 5,473 16-bit, both at 1 + 1.

### OPTI 82C611A

- **HardTime, all settings (build 261209.1710, TS4GCF serial hash 10F9DF, L1 on; `HARDTIME OPTi - TS4GCF 10F9DF.CSV`):** 256 settings (active and recovery 1–16 clocks), prefetch off and on, 16- and 32-bit. Every read, write and 16-sector check passed.
  - **Prefetch off:** a 16-bit read takes the longer of the cycle + about 4.6 clocks and active + about 11.6 clocks: 409 ns at 2 + 2 and 1 + 8, 619 at 8 + 8, 1,097 at 16 + 16.
  - **Prefetch on:** a read takes the cycle + about 4.7 clocks, so it gains only where active + 11.6 clocks is the longer: 262 ns at 2 + 2 against 409; the same as with it off from about 8 + 8 up.
  - **Writes** take the cycle + about 4.4 clocks either way (252 ns at 2 + 2).
  - **32-bit** works both ways and takes two cycles: no gain per word, a little in the 16-sector check.
  - **16-sector check:** best 7,113 KB/s 32-bit and 6,424 16-bit with prefetch on (1 + 2); 5,165 and 4,622 with it off.
  - **The first run** (`HARDTIME OPTi QD6580 SiS UMC8672 - TS4GCF 10F9DF.CSV`, build 261208.0956, no CPU column) was about 19 ns slower per 16-bit read and write and 36–39 per 32-bit at every setting, the L1-off difference seen on the other chips: it ran with L1 off.
- **HardTime at a 25 MHz bus (build 261218.1921, Am5x86 at 100 MHz, the same TS4GCF; `HARDTIME OPTi 25MHz - TS4GCF 10F9DF.CSV`):** all 256 settings, prefetch off and on, 16- and 32-bit, every read, write and 16-sector check passed. Every time is 1.33 times the 33.3 MHz run's (33.3 / 25; reads 1.331–1.335, writes 1.329–1.338), so the clock counts match: the chip counts VL-bus clocks. At 1 + 2 (120 ns): 16-bit reads 504 ns with prefetch off and 347 with it on, writes 301; 32-bit 615 ns a dword. The 16-sector check's best: 5,339 KB/s 32-bit and 4,821 16-bit with prefetch on, 3,882 with it off. 32-bit reads don't scale so: with prefetch off, 112 of the 256 settings (the short recoveries) take 2 clocks fewer at 25 MHz.

- **Levels 0–5, prefetch off and on (Swissbit SFCF8192, `OPTi 82C611A - Swissbit (TIMING).TXT`, two runs):** every run passed verify, and the two runs agree to a few KB/s.
  - Reads with prefetch off: 1,678, 3,860, 5,274, 6,002, 6,292 and 7,757 KB/s at levels 0–5.
  - With it on: 1,677, 3,859, 5,994, 7,329, 8,188 and 10,588 (+14%, +22%, +30% and +36% from level 2 up).
  - Writes are the same either way: 1,648, 3,716, 5,656, 6,838, 7,639 and 9,835.
  - The data port takes 295 ns per word with prefetch on from level 2 up, against 442–354 ns with it off.
  - Random reads 0.20 ms at level 5, the lowest for this chip.
  - The VLB Edition's PIO 4+ (1 + 2 clocks, prefetch on) read 10,582 KB/s, the same as level 5

### PiC 1288A-125

- **Testing:** PIC-CF1 (build 261129.2040, a 515 MB Samsung CF card, not the usual CF4 card). Normal: 832 ns/word; 32-bit reads worked with no gain (two 16-bit cycles); raw test up to 2,554 KB/s read, 2,373 write, passed. Fast: 563 ns/word; 32-bit reads returned wrong data, so IDETEST used 16-bit; up to 3,552 KB/s read, 3,243 write, passed
- **Jumpers (build 261202.1547):** all four runs failed.
  - Runs 1–3 used a 512 MB Xceed CF card, the only CF card that didn't lock the bus while booting Win98 on this card; IDETEST read its model name as garbage in all three.
  - Speed 0, JP2 at 33 MHz or slower, IORDY on: 953 ns per word, IDENTIFY came back corrupt and 32-bit was unusable.
  - Speed 1, JP2 at 33 MHz or slower, IORDY on or off: 1,490 ns per word, the drive wasn't identified.
  - Speed 1, JP2 at 40/50 MHz, IORDY on, with a SMART CF card: 832 ns per word, IDENTIFY worked but reading sector 0 failed (status `51h`, error `04h`).
  - IDEPROBE: the IDE registers answer at ISA speed.
  - At speed 1 the JP2 "40/50 MHz" position gave faster cycles (832 ns per word) than "33 MHz or slower" (1,490 ns), the opposite of what the labels suggest; the jumpers were set as logged (Douglar)
- **Compatibility:** didn't work with the fast CF card (TS4GCF22IG14IMB, PIO 4 with IORDY) used for the other chips; it worked with a slower one, a 515 MB Samsung CF card (PIO 4, no IORDY). The table figures are from the Samsung card. In its fast setting it is very picky about CF cards in general (Douglar)

### Promise PDC20230B

- **Earlier run (230B-CF4, 16-bit only):** its jumper settings were logged wrongly, so only its figures count: at 442 ns per word it read 4,262 KB/s and wrote 4,132, passing verify (the table's Read and Write). With PROMISE.SYS 3.3 at level 8 the drive stopped answering and DOS saw no drive (230B-DRV)
- **Jumpers (230B-CF2, build 261129.2112, 32-bit with the VLB sync):** on the same CF card, setting 0: 622 ns per word, raw test 3,009 KB/s read, 2,953 write; setting 1: 622 ns, 3,689 / 4,041; setting 2: 442 ns, 4,152 / 4,042, random reads 0.39 ms; all passed verify. On the undefined setting that card didn't answer IDENTIFY
- **Jumpers (TS4GCF, build 261202.1547, 32-bit with the VLB sync):** setting 0: 622 ns per word, raw test 3,008 KB/s read, 2,855 write, random reads 0.44 ms; setting 2: 442 ns, 4,150 / 3,849, 0.40 ms; both passed verify. IDEPROBE: the registers at `1F1h`–`1F7h` answer at 599 ns on setting 0 and 537 ns on setting 2, faster than ISA, so they are on the VL bus and follow the speed jumper
- **Compatibility:** on the undefined setting the fast CF card (TS4GCF22IG14IMB) didn't answer IDENTIFY (230B-CF2). A 509 MB SMART CF card (no IORDY) worked: 622 ns per word, 3,013 KB/s read, 2,969 write, all passes verified

- **32-bit with the VLB sync:** earlier IDETEST builds tried it when plain 32-bit failed. 32-bit reads then returned the right data on every setting and with both CF cards (the 32-bit check: "Yes, it matches"; raw tests verified), but each dword took two 16-bit cycles: at setting 2, 904 ns per dword against 442 ns per word, 2% slower than 16-bit (230B-CF2). It has been taken out, since it gave no speed, so IDETEST now tests a 20230B as 16-bit.

- **HardTime (build 261222.1110, TS4GCF F410B1, 16-bit; `HARDTIME PDC20630 PDC20230-C BUS50, SiS601 TS8310A PDC20230-B QD6500 over-33 strap - SFCF8192 TS4GCF F410B1.CSV`):** setting 2 reads and writes a word in 439 ns at 33.3 MHz and 586 at 25 MHz (14 clocks, less HardTime's 0.6), setting 0 in 619 and 615 ns at 33.3 (20 clocks). Writes take as long as reads. Every check passed.

### Promise PDC20230C

- **Per level (PDC20230C - iCF4000 (TIMING).TXT, build 261206.2019, 3 MB raw test, 32-bit):** level 0: 3,005 KB/s read, 2,961 write; level 1: 4,759 / 4,616; levels 2–5: 9,956 / 8,223, all the same (that build set maximum speed from level 2 up; level 2 is now speed 7 alone). Latency 0.19 ms on this card. The chip has no prefetch setting, so `/PF` changes nothing
- **HardTime at a 25 MHz bus (build 261218.1921, Am5x86 at 100 MHz, TS4GCF serial hash F410B1; `HARDTIME PDC20230-C 25MHz 11 settings - TS4GCF F410B1.CSV`):** the 11 settings (speeds 0–7, speed 7 with fast, max, or both), 16- and 32-bit, every check passed. Every time is 1.33 times the 33.3 MHz run's (on the 10F9DF card of the same model; `HARDTIME PDC20230-C PDC20630 QD6500 QD6580 SiS - TS4GCF iCF4000 SMART CF.CSV`): the chip counts VL-bus clocks. One exception: 16-bit writes with max, 268 ns against 305 scaled. Max is what speeds it up (308 ns a 16-bit read, 537 a dword), fast alone doesn't. In clocks, less the test's 0.6 a word: every speed 0–7 is MR BIOS's table to within 0.2 of a clock on both chips and at both bus speeds; with max a dword is 12 clocks on reads and writes, two cycles of 6 (a 16-bit read takes 7, the fastest the CPU reads any chip; a 16-bit write took 6 in most runs). Not timed: the bus clock bit clear. The 16-sector check's best: 6,143 KB/s 32-bit and 5,476 16-bit with max.
- **IORDY mode and `1F3h` bit 7 (HardTime build 261221.1538, TS4GCF serial hash F410B1, all 20 settings at 25 and 33.3 MHz; `HARDTIME PDC20230-C - TS4GCF F410B1.CSV`, `HARDTIME PDC20230-C 25MHz - TS4GCF F410B1.CSV`):** every check passed. Neither changes anything on this chip: speed 1 and speed 7 with IORDY mode, and speed 7 with bit 7 clear, took the same times as without. Only max speeds it up: at 33.3 MHz a dword 399 ns against 517, a 16-bit read 229, a write 200, the 16-sector check 8,201 KB/s (25 MHz: 6,143). Those are the PDC20630's times in IORDY mode

- **Bus clock bit clear (`/BUS:50` on a 33.3 MHz bus, HardTime build 261222.1110, an SFCF8192H1BO2TO CF card, serial hash BC808E; `HARDTIME PDC20630 PDC20230-C BUS50, SiS601 TS8310A PDC20230-B QD6500 over-33 strap - SFCF8192 TS4GCF F410B1.CSV`, whose `bus_mhz` says 50 for these rows):** all 20 settings, every check passed. Speeds 0-7 take MR BIOS's 31, 28, 26, 25, 20, 19, 15 and 12 clocks. Max ignores the bit: a dword is 399 ns, two cycles of 6 clocks, as with the bit set. Fast and IORDY mode change nothing.
- **TS4GCF stopped working (Douglar, 2026-12-23):** see the PDC20630.

### Promise PDC20630

- **Multiword DMA (PDC20630 - TS4GCF F410B1.TXT, IDETEST build 261204.0856):** the first raw test with IDETEST's DMA path, the chip as the BIOS left it (speed 2 for both drives, bus clock bit clear). The card took SET FEATURES multiword DMA 1 and the chip took timing `0402h` (PROMISE.SYS's level 7 for a 120 ns drive), then the first WRITE DMA (64 sectors) failed: the chip asked for and took all 64 sectors, but the drive was still busy 10 s later (status `B7h`). That build read the drive's status as soon as the last sector was in the chip, while the chip might still be moving it to the drive; PROMISE.SYS waits for the interrupt instead. Before that run, an earlier one in the same log got no answer to IDENTIFY. Build 261204.0938 (PDC20630 - TS4GCF F410B1 2.TXT) waited for register 7 bit 4 before the status read: the drive then finished the write (status `50h`), but bit 4 never came on, so it isn't a done flag for writes (PROMISE.SYS only tests it inside the sector loop). In both runs of that log, before any DMA, IDETEST's PIO READ SECTORS x 64 failed at the third sector (status `80h`, then `50h` with error `01h`) where it had passed in the first log, and the first run then got no answer to IDENTIFY. That looks like the chip left in its DMA state by the failed write: after every DMA transfer PROMISE.SYS writes `00h` to `1F7h` with the `1F8h`/`1F9h` pair on (`02h` on a timeout), which the chip must take itself, since a NOP to the drive would set ERR. Build 261204.0956 does that, after waiting for the BIOS's IRQ 14 flag as the driver does, and DMA now works:
  - **Results (PDC20630 - <device>.TXT, one log per device):** every device reported word 65 = 120 ns, so every run used PROMISE.SYS's DMA level 7 (timing `0402h` on this 33 MHz bus). The DMA speed doesn't follow VLBPIO's PIO level, since the DMA timing is separate: iCF4000 passed at levels 0-5, reads 11,138-11,721 KB/s, writes 6,951-7,485; SINTECHI SD adapter passed at levels 0-5, reads 9,786-10,125, writes 9,006-9,665; ST31277A passed at levels 0 and 1, reads 7,630-9,613 (median 11,514), writes 9,042-9,449. The best PIO READ SECTORS x 64 in the same runs was 7,913 KB/s, so DMA reads are about 1.5 times the fastest PIO. The table's Read, Write and Latency are from these DMA runs
  - **TS4GCF 10F9DF** (the card that was locked and erased): the first WRITE DMA after power-on failed with the drive busy (status `80h`), as F410B1 did with the earlier build. The next run wrote everything, but each read pass had about a quarter of its dwords wrong, at different sectors each pass: each bad sector started with an extra word `D0D0h` and the rest was shifted by one word (wrote `3C544532h`, read `4532D0D0h`). `D0h` looks like a status byte, so the chip handed over a word before it had the sector's first data word
  - **KINGSTON SNS4151 and SQF-SHMM1** (SATA SSDs on an IDE adapter): no IRQ 14 after the DMA commands (114 and 12 of them), so IDETEST waited a second for each. The writes crawled at 31 KB/s and both runs were stopped with Esc, with no error reported before that
- **Latency:** about 5.5 ms because the XUB option ROM ran unshadowed in those runs; the cards tested with it shadowed took about 0.4 ms
- **PIO per level (PDC20630 - iCF4000 (TIMING).TXT, build 261206.2019, 3 MB raw test, 32-bit):** level 0: 3,005 KB/s read, 2,960 write; level 1: 4,759 / 4,616; level 2: 7,491 / 6,662; levels 3–5: 8,462 / 7,313, the same at each. Latency 0.20 ms. The 20230C on the same card reaches 9,956 from level 2, so the 20630 is about 15% slower at the same `1F3h` speed. No prefetch setting: `/PF` changes nothing
.1921, Am5x86 at 100 MHz, TS4GCF serial hash F410B1; `HARDTIME PDC20630 25MHz 11 settings - TS4GCF F410B1.CSV`):** the 11 settings, 16- and 32-bit, every check passed. Every time is 1.33 times the 33.3 MHz run's (10F9DF card, same model): the chip counts VL-bus clocks. Here fast is what speeds it up (308 ns a 16-bit read, 615 a dword), max alone doesn't: the other way round from the 20230C. The two words of a dword take 7 clocks each, 7 against the 6 of PROMISE.SYS's level 8 (180 ns by its IDENTIFY table). The 16-sector check's best: 5,321 KB/s 16-bit and 5,300 32-bit with fast.
- **IORDY mode and `1F3h` bit 7 (HardTime build 261221.1538, TS4GCF serial hash F410B1, all 20 settings at 25 and 33.3 MHz; `HARDTIME PDC20630 - TS4GCF F410B1.CSV`, `HARDTIME PDC20630 25MHz - TS4GCF F410B1.CSV`):** every check passed. IORDY mode (`1F4h` bit 4) is the chip's fastest PIO setting: at 33.3 MHz a dword took 399 ns against 458-465 with fast, a 16-bit write 200 against 229, a 16-bit read 229, the same as with fast. The 16-sector check reached 7,974 KB/s against 7,102 (25 MHz: 5,981 against 5,321). The `1F3h` speed doesn't matter in this mode (speeds 1 and 7 gave the same times), nor do fast and max. In clocks a dword is 12 on reads and writes, two cycles of 6, as on the 20230C with max. `1F3h` bit 7 clear, as Promise's own driver and ROM write it at speed 7, changed nothing. Not timed: the bus clock bit clear
- **IORDY mode with DOS (VLBPIO 97,892, levels 3-5 in IORDY mode, Douglar's board):** writes to C: hung the PC. HardTime's write timing only fills the drive's sector buffer (WRITE BUFFER), so it never wrote the media in this mode. VLBPIO now sets IORDY mode only with `/IORDY:ON`; levels 3-5 use fast mode again. Not known yet whether IORDY mode fails with every drive or only on writes to flash.

- **Bus clock bit clear (the same run and CF card as the PDC20230C's):** all 20 settings, every check passed. Speeds 0-7 are the same 31-12 clocks. Fast is 9 clocks (a dword 576-583 ns). IORDY mode ignores the bit (399 ns a dword).
- **TS4GCF stopped working (Douglar, 2026-12-23, no log):** the three TS4GCF22IG14IMB cards no longer work on the PDC20630 or the PDC20230C, and nor does a fourth that had never been in this PC. The same with several CF adapters and with the original MR BIOS. They still work on the other controllers, the PDC20230B included, and in USB readers. On 2026-12-21 F410B1 passed every HardTime setting on both chips at 25 and 33.3 MHz; an SFCF8192 still does. Cause not known. The motherboard's CPU jumper was in its 487 position for some of that day's runs.

### QDI Vision 6500

- **Compatibility:** on Douglar's board the card works only in the VL-bus slot closest to the CPU; in the other slot the tests report a stuck bit

- **Latency:** 0.33 ms (6500-CF4, build 261129.1715). Earlier runs took about 5.5 ms, with the XUB option ROM unshadowed
- **Per level (QD6500 - TS4GCF (TIMING).TXT, build 261206.2019, 3 MB raw test, 32-bit):** level 0 (9/15 clocks): 2,596 KB/s read, 2,542 write; level 1 (5/8): 4,638 / 4,360; level 2 (4/4): 6,186 / 5,640; levels 3 and 4 (3/3, 3/1): 6,848 / 6,188; level 5 (2/1): 7,659 / 6,853. The recovery clock alone (3/3 against 3/1) makes no difference. No prefetch setting: `/PF` changes nothing.

- **Timing formula (QD6500, build 261129.2112):** on Douglar's card (config `C7h`, bit 2 set, 33 MHz bus, QD6500.SYS not loaded) the data port follows the 9−/15− formula: `0Ch` (the value at boot) took 619 ns per word against 600 ns decoded (the other formula gives 660), and VLBPIO's `08h` 740 ns against 720 (780).

- **HardTime strapped for over 33 MHz (build 261222.1110, TS4GCF F410B1, 33.3 MHz bus; `HARDTIME PDC20630 PDC20230-C BUS50, SiS601 TS8310A PDC20230-B QD6500 over-33 strap - SFCF8192 TS4GCF F410B1.CSV`, labelled "JP2-Autosense"):** Douglar moved the jumper from "Sense clock frequency from VL slot enabled" to "disabled". All 128 settings (active 1-8, recovery 3-18), 16- and 32-bit, every check passed, and the times fit those ranges, so the strap took. With HardTime's own 0.6 clocks a word off, a dword read is 2 x active + max(2 x r, r + 10) clocks and a write 2 x active + max(2 x r, r + 8), where r is the recovery less 2 at active 1 and less 1 at active 2, and at least 5. That fits 510 of the 512 times to 0.4 clocks; the other two are the dword times at 2 + 3, a clock longer. Best 16-sector check: 6,309 KB/s, at 1 + 5.
- **HardTime at a 25 MHz bus (build 261222.1110, Am5x86 at 100 MHz, TS4GCF serial hash F410B1, L1 on; `HARDTIME QD6500 W83759A ADI2 2015PL SiS611 25MHz, SiS611 - TS4GCF F410B1.CSV`):** the jumper back on "Sense clock frequency from VL slot enabled" and all 120 settings (active 1-9 range), so the strap took. Every check passed, and every time is the same in clocks as at 33.3 MHz with that strap, to about 0.1. Best 16-sector check: 4,705 KB/s, at 2 + 2.

### QDI Vision 6580

- **Read ahead and posted writes (control bit 7):**
  - In Douglar's runs (6580-CF4, VLBPIO's default `DFh`, bit 7 set) the data port stayed at 327 ns per word from level 2 to level 5 while raw reads rose from 6,946 to 10,133 KB/s, well past what the port time alone allows, which a read-ahead buffer explains.
  - With `/PF:OFF` (bit 7 clear; QD6580 - iCF4000.TXT, build 261203.0927, a different card) the port time fell with every level instead: 979, 442, 412, 383, 383 and 354 ns per word at levels 0–5, with raw reads 2,001, 4,789, 6,438, 7,565, 8,030 and 9,157 KB/s, all passing verify, and random reads down to 0.20 ms.
  - The same card with bit 7 clear and set settles it (QD6580 - TS4GCF (TIMING).TXT, build 261206.2019, 3 MB raw test, 32-bit): reads at levels 0–5 were 1,968, 4,599, 6,104, 7,093, 7,492 and 8,449 KB/s with `/PF:OFF`, and 1,967, 4,578, 6,952, 8,763, 10,047 and 10,143 with `/PF:ON`.
  - Read ahead helps reads only, from level 2 up (+14% at level 2, +24% at 3, +34% at 4, +20% at 5). The writes were the same either way (1,941, 4,458, 6,736, 8,467, 9,049, 10,101), so the posted writes on the same bit show no gain in this test. The port time also drops to 327 ns per word with it on.
- **Before VLBPIO:** the BIOS left `0Ah` (7 + 15 clocks, 681 ns per word); the first two `/BLANK` runs got no answer to IDENTIFY
- **HardTime at a 25 MHz bus (build 261220.1459, Am5x86 at 100 MHz, TS4GCF serial hash F410B1; `HARDTIME QD6580 25MHz - TS4GCF F410B1.CSV`):** all 448 settings (active 2-17, recovery 2-15), prefetch off and on, 16- and 32-bit: every read, write and 16-sector check passed. The 16-sector check's best: 5,918 KB/s 32-bit and 4,811 16-bit with read ahead on (2 + 2 clocks), 5,121 and 4,432 with it off. In clocks the times match the 33.3 MHz run's, but with read ahead off half the 32-bit reads (the short recoveries) take 2 clocks fewer.

### SIS 83C601

- **Levels 0–5 (TS4GCF, `SiS VL-IDE - Swissbit and TS4GCF (TIMING).TXT`):** every level passed verify. Reads 2,793, 3,790, 4,301, 4,972, 5,892 and 6,830 KB/s; writes 2,148, 2,693, 2,942, 3,240, 3,608 and 4,640; 802, 622, 560, 501, 442 and 412 ns per word. Level 5 matches this chip's best, and so did the VLB Edition's PIO 4+ (6,830). With `/PF:ON` the next IDETEST run hung the machine at level 0, with the TS4GCF and with a Swissbit SFCF8192, as in the S601-CF4 test. The Swissbit also failed verify at PIO 4+ and at level 0 with prefetch off (32,416 and 5,920 bad dwords), so that card doesn't work with this chip at any speed

- **Prefetch test (S601-CF4):** level 5 with `/PF:ON` set it and VLBPIO's check passed, then the machine locked up hard before the next IDETEST run logged anything

- **HardTime (build 261222.1110, TS4GCF F410B1, 33.3 MHz bus, L1 on; `HARDTIME PDC20630 PDC20230-C BUS50, SiS601 TS8310A PDC20230-B QD6500 over-33 strap - SFCF8192 TS4GCF F410B1.CSV`):** wait states 7-0 with prefetch off and on. Everything passed except IDENTIFY and a 16-bit READ SECTORS at wait state 5 with prefetch on (159 words wrong). Wait state 0 with prefetch on hung the PC; HardTime wrote that row on its next start, so it carries that start's label, `sis611`. The times are those of the two L1-on runs of build 261208.1919 to a clock, and no run has got past the same setting.

- **Power-on timing, and what the probe does to it (build 261226.2318, TS4GCF F410B1, 33.3 MHz, no setting since power-on; `SiS 83C601 - TS4GCF F410B1 (power-on timing, DETECT none and sis).TXT`):** the same numbers as the 83C611 in every test (see there): 832 ns per word and 1,480 per dword, 2,673 KB/s read and 2,076 write (medians). That is 2 clocks a dword slower than wait state 7 as VLBPIO writes it on this chip (1,421 ns, 2,793 KB/s).

### SIS 83C611

- **Power-on timing, and what the probe does to it (build 261226.2318, TS4GCF F410B1, 33.3 MHz, stock MR BIOS, so no setting since power-on; `SiS 83C611 - TS4GCF F410B1 (power-on timing, DETECT none and sis).TXT`, the 83C601 run right after it):**
  - **The probe leaves the speed alone.** With `/DETECT:none` and then `/DETECT:sis`, both cards gave 838 and 832 ns per word, 1,486 and 1,480 per dword, 956 and 949 per word written, 1,755 and 1,748 per dword written, and 2,673 KB/s read. The 6-7 ns are the same for a word and a dword, so they are not the chip's: one wait state is 60 ns a word. Verify passed in all four runs.
  - **The start of the handshake is the same on both chips:** `1F2h` reads `D3h` after the `F3h`, then `FFh` on the next read. They differ further on (next entry).
  - **Power-on is this chip's wait state 7** (HardTime: 1,480 ns per dword).
  - **The first write test after power-on is slow** (882 and 1,053 KB/s average, one block at about 170, against 2,064 on the second run). It was the first run on both chips, so it is more likely the CF card than the controller.
  - **The older probe,** which put `1F2h` back without ending the sequence, probably did no harm either: the first runs of build 261129.1603 gave 832 ns per word and 2,674 KB/s on both chips. Only their CSV rows are left, so that nothing had set the chip before them can't be checked.

- **What `1F2h` reads through the whole setting sequence (VLBPIO 261226.2318, level 4, `/V`, TS4GCF F410B1, 33.3 MHz, no setting since power-on; `SiS 83C601` and `SiS 83C611 - TS4GCF F410B1 (VLBPIO 4, handshake reads).TXT`):** one run on each chip; VLBPIO's check passed on both.

  | After writing | 83C601 reads | 83C611 reads |
  |---|---|---|
  | `F3h` | `D3h FFh` | `D3h FFh` |
  | byte 1, `71h` | `FFh 01h` | `FFh 03h` |
  | byte 2, `B5h` | `B1h 00h` | `B3h 0Ch` |
  | byte 3, `02h` / `0Eh` (as read, plus the PIO 3 bit) | `02h 0Ch 0Ch` | `0Eh 0Eh 0Eh` |

  - **They fit one pattern:** the first read after a write shows the register just written, the next one the register that comes next. Byte 1 read `FFh`, not the `71h` written. Byte 2 takes its high digit from the write and keeps its low digit, 1 on the 83C601 and 3 on the 83C611.
  - **That low digit might tell the chips apart,** but it could also be a strap on the card or a power-on value: it needs a second run, and another card of either chip.

- **Still open: the probe on a chip that something else has set.** The two power-on runs can't show it, as the chip is at its slowest there. IDETEST's probe of 2026-12-06 took the 83C601 from the BIOS's PIO 4+ (6,830 KB/s) to 3,386. The present probe writes a known setting again; with an unknown one it only ends the sequence, and that hasn't been tried on a chip set faster.

- **HardTime at 33.3 and 25 MHz (build 261222.1110, TS4GCF serial hash F410B1, L1 on; `HARDTIME QD6500 W83759A ADI2 2015PL SiS611 25MHz, SiS611 - TS4GCF F410B1.CSV`, labelled `611-33` and `sis611`):** wait states 7-0 with prefetch off and on, 16- and 32-bit; every check passed, also wait state 0 with prefetch on, which hangs the 83C601. (The two empty 33.3 MHz rows labelled `sis611` in HARDTIME.CSV are that 83C601 hang.)
  - **In clocks both speeds agree.** Less HardTime's own time, a dword read takes 48, 44, 40, 36, 32, 28, 24 and 20 clocks at wait states 7-0, and a write 58, 58, 50, 46, 42, 38, 34 and 26.
  - **Against the 83C601 with prefetch off:** 1 or 2 clocks more on each dword read and mostly 2 on a write.
  - **Prefetch changes nothing**, as in the test below.
  - **Best 16-sector check:** 5,461 KB/s at 33.3 MHz, 4,097 at 25.

- **Prefetch test (S611-CF4):** level 5 with `/PF:ON` (the `20h` bit) passed verify but changed nothing: 412 ns per word and about 6,485 KB/s reads either way, in two runs each

### Tans TS8310A

- **Registers (IDEPROBE):** the IDE registers on both channels (`1F1h`–`1F7h`, `171h`–`177h`, `3F6h`, `376h`) answer at 809 ns, faster than ISA, so on the VL bus. Ports `21Ch`–`21Fh` answer at the same speed and read `F0h FFh AFh FFh`; every other card tested reads `FFh` there. No aliases of `21Ch` above `3FFh` differ, so the card decodes 10 address bits there like the IDE ports. Possibly an ID or configuration register: not yet known what it does

- **Testing (TS4GCF, build 261202.1547):** 894 ns per word, 1,715 ns per dword (32-bit 4% faster); raw test 2,293 KB/s read, 2,153 write, random reads 0.50 ms; passed verify. No jumpers, and no driver has been found, so this is the only speed seen so far

- **HardTime (build 261222.1110, TS4GCF F410B1; `HARDTIME PDC20630 PDC20230-C BUS50, SiS601 TS8310A PDC20230-B QD6500 over-33 strap - SFCF8192 TS4GCF F410B1.CSV`):** 828 ns a word and 1,715 a dword read, 828 and 1,657 written, at 33.3 MHz (27 clocks a word, less HardTime's 0.6). At 25 MHz every time is 1.33 times as long (1,103 ns a word), so the card counts VL-bus clocks. Every check passed.

### UMC UM8672F

- **HardTime (build 261209.1710, TS4GCF serial hash 10F9DF, L1 on; `HARDTIME HT6560B UMC8672 W83759A - TS4GCF 10F9DF.CSV`):** the 13 codes (Linux's speeds 0–11, then speed 11 with the driver's `DCh` field), 16- and 32-bit. Every check passed.
  - **16-bit reads:** 1,247 ns per word at speed 0 down to 380 at speed 11; speeds 6–8 are the same (439 ns).
  - **32-bit** gains from speed 8 up: 668 ns per dword at speed 11, best 16-sector check 5,176 KB/s against 4,627 16-bit. The driver's `DCh` field changes nothing.
- **HardTime at a 25 MHz bus (build 261218.1921, Am5x86 at 100 MHz, the same TS4GCF; `HARDTIME UMC8672 25MHz - TS4GCF 10F9DF.CSV`):** the 13 codes, 16- and 32-bit, every check passed. Every 16-bit read took 1.33 times as long as at 33.3 MHz (33.3 / 25): the chip counts VL-bus clocks. 16-bit writes and 32-bit reads came out about one 25 MHz clock shorter than that (speed 11: 16-bit reads 504 ns, writes 465; 32-bit 812 ns a dword). The 16-sector check's best: 3,887 KB/s 32-bit and 3,467 16-bit at speed 11.
- **Two cards, power-on state (IDETEST 261218.1921 `/PROBE /V`, VLB Edition `0714c571…` in Legacy, so the BIOS didn't touch the chip; `UM8672F 1-port - TS4GCF (0714c571, Legacy).TXT` and `UM8672F 2-port - TS4GCF (0714c571, Legacy).TXT`):** both found at `108h` (`D5h` = `A0h`), both found the TS4GCF on the primary. `D4h` = `08h` on both: the primary on, the secondary off, the card with a second connector included.
  - **One-connector card:** `D0h`-`DDh` = `CB CB CB CB 08 A0 BB BB CB CB CB CB AA 07`: 15 + 15 clocks on all four drives (ACT / CYC jumpers 15 / 30, `DDh` high nibble 0).
  - **Two-connector card:** `C0 C0 C0 C0 08 A0 00 00 C0 C0 C0 C0 55 17`: 15 + 4 clocks (ACT / CYC 15 / 19, `DDh` high nibble 1). With a drive on its second connector POST locks at `E1h`, in Legacy too (BIOS-CHIP-LIST.md).

### UMC UM82C871F

- **Jumper runs (JUMPER.TXT, build 261202.1547, raw test, 32-bit, 1 sector per block, the TS4GCF22IG14IMB CF card, 33 MHz bus):** all five passed verify. Data port per 16-bit word, less about 200 ns that every run adds, against JPC + 3 and JPR + 4 clocks of 30 ns:

| JPC / JPR | Chart: active + recovery | Chart (ns) | 16-bit ns/word | Less 200 ns | 32-bit gain | Reads (KB/s) | Write (KB/s) | Random (ms) |
|---|---|---|---|---|---|---|---|---|
| F / F | 18 + 19 = 37T | 1110 | 1310 | 1110 | +8% | 1,597 | 1,529 | 0.60 |
| F / 0 | 18 + 4 = 22T | 660 | 861 | 661 | +12% | 2,523 | 2,387 | 0.48 |
| 7 / 7 | 10 + 11 = 21T | 630 | 949 | 749 (25T) | +11% | 2,261 | 2,139 | 0.51 |
| 3 / 3 | 6 + 7 = 13T | 390 | 593 | 393 | +19% | 3,872 | 3,525 | 0.42 |
| 0 / 0 | 3 + 4 = 7T | 210 | 442 | (floor) | +26% | 5,514 | 4,841 | 0.38 |

  - **What it shows:** the chart's ACT = JPC + 3 and REC = JPR + 4 hold for F/F, F/0 and 3/3 to within one nanosecond, plus a fixed ~200 ns per cycle (about 7 clocks; the DTC 805 adds ~51). 7/7 is 4 clocks slower than the chart: 25T, which fits JPR B (15T): see the HardTime runs below. 0/0 sits at 442 ns, the same floor the CT9000 reaches at Mode 3 on this board, so 7T can't be checked from it. The table's Latency (0.38 ms) is from 0/0
  - **IDEPROBE** (build 261202.1524) before each run: the task-file registers read in 1,280 ns at every setting, the ISA bus's time; no unlock sequence got an answer, and no port changed with the jumpers. With this card fitted, every empty port in `100h`-`3FFh` (and `170h`-`17Fh`, `1F8h`-`1FFh`) reads `F7h` instead of `FFh`: data bit 3 is held low on ISA reads nobody answers. The card is a "VESA SUPER I/O Card", so its other functions are the likely cause; a sign the card is fitted, though not of the chip itself

- **HardTime (build 261222.1110, TS4GCF serial hash F410B1, 33.3 MHz bus, L1 on; `HARDTIME UM82C871F UM85C418F CT9000 W83759F - TS4GCF F410B1.CSV`):** every check passed.

  | JPC / JPR | Chart | 16-bit read, write | 32-bit read | 32-bit write | 16 sectors (KB/s) |
  |---|---|---|---|---|---|
  | 0 / 0 | 3 + 4 = 7T | 12 clk | 22 clk | 20 clk | 4,814 |
  | 0 / 4 | 3 + 8 = 11T | 20 clk | 38 clk | 36 clk | 3,024 |
  | 4 / 4 | 7 + 8 = 15T | 24 clk | 46 clk | 44 clk | 2,552 |

  - **JPR2 counts as 8, not 4.** JPC 0 to 4 costs its 4 clocks, JPR 0 to 4 costs 8. With JPR2 as 8 and JPR3 as 4 every run fits: these three, 7/7 above (10 + 15 = 25T), and F/F and 3/3, where the swap makes no difference. Settings 8-B, with JPR3 alone of the two, haven't been run; they should take 4 clocks less than the chart.
  - **What the card adds:** 5 clocks to a 16-bit word, 8 to a 32-bit read and 6 to a 32-bit write.

### UMC UM85C418F

- **HardTime (build 261222.1110, TS4GCF serial hash F410B1, 33.3 MHz bus, L1 on; `HARDTIME UM82C871F UM85C418F CT9000 W83759F - TS4GCF F410B1.CSV`):** every check passed, at the fastest setting too.

  | Setting | Chart: active / cycle | 16-bit read, write | 32-bit read | 32-bit write | 16 sectors (KB/s) |
  |---|---|---|---|---|---|
  | 7 (fastest) | 5T / 9T | 13 clk | 24 clk | 22 clk | 4,663 |
  | 5 | 10T / 14T | 18 clk | 34 clk | 32 clk | 3,418 |
  | 2 | 15T / 30T | 34 clk | 66 clk | 64 clk | 1,846 |

  - Each is the chart's cycle plus 4 clocks for a 16-bit word, 6 for a 32-bit read and 4 for a 32-bit write, so the chart's T is the VL-bus clock.

### VIA VT83C461

- **Read ahead:** turning it on (`01h` = `31h`) took reads on Douglar's card from about 8,900 to about 12,900 KB/s.
- **HardTime, all settings (build 261209.2042, TS4GCF serial hash 10F9DF, L1 on; `HARDTIME VT83C461 - TS4GCF 10F9DF.CSV`):** 256 settings (active 1–16, recovery 1–16), read ahead off and on, 16- and 32-bit. Two failures, alone among passing neighbours and both with read ahead off: the 16-sector check read 109 bad words in 9 of 16 sectors at 13 + 5, 32-bit (run 217), and READ SECTORS failed at 11 + 7, 16-bit (run 221).
  - **Read ahead on:** a read takes active + recovery + about 0.6 clocks, with recovery counted as at least 3, and no less than 229 ns (7.6 clocks) 16-bit, the floor the HT-6560A hit too. 32-bit gets under it: 308–314 ns per dword at 1 + 1 to 1 + 3.
  - **Read ahead off, recovery acts in steps:** a 16-bit read takes active + 7.6 clocks for recovery 1–7, active + 11.6 for recovery 8–11, and active + recovery + 0.6 from 12 up (288 ns at 2 + 1 to 2 + 7, 408 at 2 + 8). In a 32-bit read the second word steps at 9 and 13 instead (recovery as set from 14).
  - **Writes, read ahead off:** the same kind of steps: active + 6.6 clocks for recovery 1–6, active + 10.7 for 8–10, the cycle + 0.6 from 11 up; recovery 7 falls between.
  - **Writes, read ahead on:** the cycle + about 0.6 clocks, no less than 201 ns 16-bit; from active 8 up, recovery 2–5 all take as long as 5, while recovery 1 runs as set (288 against 408 ns at 8 + 1 and 8 + 2).
  - **16-sector check:** best 9,632 KB/s 32-bit with read ahead on (1 + 1 to 1 + 3, 2 + 1), the fastest of any chip in HardTime so far, and 7,071 16-bit (1 + 3); with it off 7,065 32-bit (1 + 1) and 6,368 16-bit (1 + 6).
- **HardTime at other CPU and bus speeds (build 261209.2042, the same TS4GCF, L1 on):** three more full runs, with no failures: ×3 at 33.3 MHz (CPU 100 MHz), ×4 at 25 MHz (100 MHz) and ×3 at 40 MHz (120 MHz); `HARDTIME VT83C461 3x33`, `4x25` and `3x40 - TS4GCF 10F9DF.CSV`. At ×3 the CPU names itself Am486DX4; at ×4 Am5x86.
  - **Bus speed:** in bus clocks, 25 MHz gives the same times as 33.3 MHz (both ×4), and 40 MHz the same as 33.3 MHz (both ×3), to 0.1 clock in every cell. In ns the times scale with the clock.
  - **Multiplier:** the cells the CPU limits (short recovery with read ahead off, the floors with it on) take one bus clock more at ×3 than at ×4: a 16-bit read with read ahead off is active + 8.6 clocks for recovery 1–8 (×4: active + 7.6 for 1–7), and the 16-bit floor with read ahead on is 8.6 clocks (×4: 7.6). The fastest read across the four runs fits 5.7 bus clocks + 11.6 CPU clocks to within 3 ns. Cells the chip limits are the same at both.
  - **A few cells near the step** go the other way: with read ahead off, 8 + 8 reads take 16.6 clocks at ×3 and 19.6 at ×4, where the CPU's next IN lands just inside the chip's longer recovery step at ×4.
  - **16-sector check, best (32-bit, read ahead on):** 9,632 KB/s at ×4 33.3 MHz, 9,285 at ×3 40 MHz, 7,869 at ×3 33.3 MHz, 7,226 at ×4 25 MHz. At the same 100 MHz CPU, the 33.3 MHz bus beats the 25 MHz one by 9%.
- **HardTime with hard disks (build 261209.2042, ×4 at 33.3 MHz, L1 on):** a Seagate ST31277A (`HARDTIME VT83C461 - ST31277A B1E7A6.CSV`) and a Quantum Fireball EX6.4A (`... - FIREBALL EX6.4A C8612E.CSV`), all 256 settings each.
  - **Reads a clock slower where the CPU sets the pace:** both disks give the same times as each other, and one bus clock more than the TS4GCF in the CPU-bound read cells (16-bit with read ahead off: active + 8.6 clocks for recovery 1–8, against active + 7.6 for 1–7; the 16-bit floor with read ahead on: 8.6 clocks, 259 ns, against 7.6). That matches the TS4GCF at ×3. Writes, and the cells the chip's timing limits, are the same as on the card. Probably the disks' IORDY.
  - **ST31277A:** one failure, 32-bit reads at 1 + 1 (one bad word, read ahead off and on; the 16-sector check 5–6 bad words). Best 16-sector check 8,279 KB/s (32-bit, read ahead on, 1 + 4).
  - **Fireball:** every write at active 1 (30 ns) fails, 16-bit (253–256 bad words) and 32-bit; active 2 (60 ns) and up pass. Reads pass everywhere. No 16-sector check: the reference read at the slowest setting failed (sector 1, the disk has no partition table), and this build doesn't say why; HardTime now records the reason.
- **ST351A/X (1990 Seagate, ×4 at 33.3 MHz):** with it as the drive, the `via` probe found no chip: register 07h didn't read back 03h (VLBPIO log `VLBPIO VT83C461 - ST351A.TXT`), so VLBPIO set nothing and HardTime timed only the BIOS's setting (887 ns per 16-bit read). VLBPIO and HardTime now set the VIA when it is named, even if the probe finds nothing.
  - **The config ports don't answer** (IDETEST 261211.0811 `/PROBE /V`, FSB 25 MHz; `IDETEST VT83C461 - ST351A.TXT`): after `03h` to `F0B4h`, register 07h read `FFh`, and `FFh` again after `FFh` was written: a floating bus, not another value. The VLB Edition's POST didn't find the chip either ("no chip set up"), and no option ROM was mapped besides the video BIOS.
  - **The chip is still timing the drive:** HardTime's "as found" 887 ns per 16-bit read at 33.3 MHz is 29 bus clocks plus the 15 ns the TS4GCF showed over its cycle at `FFh` (961 ns cycle, 976 measured). That fits `CFh` (13 + 16 clocks), the value the chip holds when nothing has set it (see the WDC AC280 below). So the chip runs the data port but doesn't decode its config ports with this drive attached.
- **WDC AC280 (85 MB, PIO 0, no IORDY; IDETEST 261211.0811 `/PROBE /V`, FSB 25 MHz; `IDETEST VT83C461 - WDC AC280.TXT`):** found in DOS but not at POST. The VLB Edition's boot found no chip ("no chip set up (legacy)", so it wasn't a failed safety test), yet IDETEST's probe read register 07h `00h`, then `03h` after `FFh`. Registers 00h–0Fh: `00 01 FF CF CF 00 00 00 CF CF 00 00 00 00 00 10`. With no option ROM and nothing set at POST, this is the chip's own state: `01h` = `01h`, `02h` = `FFh`, the four timing registers `CFh` (13 + 16 clocks), `0Fh` = `10h`.
- **Quantum LP240A (245 MB, PIO 2, no IORDY; `IDETEST VT83C461 - LP240A.TXT`):** found at POST and in DOS. The BIOS set level 0 (`FFh` in all four timing registers, 16 + 16 clocks); `01h` = `01h`. At 25 MHz: 1,306 ns per 16-bit word, 2,606 per dword (32-bit +0%), writes the same; 1F7h read 1,524 ns; buffered reads 1,038 KB/s (64 sectors); random reads 27.89 ms. The raw test didn't run: sector 0 has no partition table.
- **Seagate ST157A (44 MB, 560/6/26, PIO 0, no multiple; `IDETEST VT83C461 - ST157A.TXT`, 1 MB file test at level 0, 25 MHz):** found at POST and in DOS, and it boots from it. It answers IDENTIFY but refuses CHECK POWER MODE. Writes 384 KB/s, reads 485, verify OK; single-sector READ SECTORS 16.64 ms each (the drive's speed: its buffer holds 4 sectors); random reads 45.34 ms. The data port is the same as the LP240A's (1,306 ns per word).
  - **The absent slave reads `EFh`:** with the slave selected, the status has BSY set and never clears. Every wait for a slave that isn't there then runs to its timeout, which at 1,522 ns per status read is about 6 s. POST stops on `E2h` for several of these: the SET FEATURES to master and slave at level 0 and again at the new level, and the safety test's IDENTIFY of the slave. POST `2Fh` (the bootstrap) stops again: the INT 13h reset sends SET FEATURES to both positions too. I13's own detection (`E3h`) doesn't stop, as it skips a position whose type is None.
- **Seagate ST3290A (261 MB, PIO 0, multiple 32; `IDETEST VT83C461 - ST3290A.TXT`, VLB Edition level 0, 25 MHz):** found at POST. 1 MB file test: 464 KB/s write (median block 623), 843 read, verify OK; INT 13h random reads 24.67 ms. The tests on the ports didn't run ("no answer to IDENTIFY"), although the Drives section had read its IDENTIFY: there the absent slave's IDENTIFY was aborted, which leaves ERR in the status, and IDETEST waited only 4,000 status reads (about 6 ms at 1,522 ns a read) for a new command to clear it; from build 261212.1255 it waits two to three timer ticks.
- **Maxtor 7270 AV (270 MB, PIO 3, IORDY, multiple 8; `IDETEST VT83C461 - MAXTOR 7270AV PIO0.TXT` and `... PIO3.TXT`, 25 MHz):**
  - **Level 0** (`FFh`, 16 + 16 clocks): data port 1,306 ns a word, 2,606 a dword (+0%); file test 923 KB/s write (median block 623), 1,194 read, verify OK.
  - **Level 3** (the VLB Edition at Auto: PIO 3, `22h`, 3 + 3 clocks, 240 ns): 511 ns a word 16-bit, 773 a dword 32-bit (+32%); WRITE BUFFER 429 and 655; READ MULTIPLE x 8 3,512 KB/s; file test 2,132 KB/s read, verify OK. The write line reads 8,499 KB/s, above the fastest single 32 KB write (2,364): the file's total time came out about 0.5 s shorter than its blocks' times added up, so the commit-and-close interval measured negative. The median block is 1,794 KB/s.
  - At 25 MHz level 3 is 6 clocks, but a 16-bit read takes about 12.8: at this speed the CPU and the bus cycle, not the chip, set most of the time.
- **What the three old drives show:** the config ports answer with the LP240A always, with the AC280 in DOS but not at POST, and with the ST351A never. At POST the probes run right after a drive reset (SRST) and the wait for DRDY, before any command; in DOS IDETEST has already sent IDENTIFY. One explanation that fits all three: the chip ignores its config ports while something from the drive is asserted, perhaps DASP (pin 39), which a drive may hold after a reset until its first command and an old drive may hold all the time. Not confirmed.
  - **Still to try:** whether the card's drive LED (driven by DASP on most cards) stays lit with the ST351A, and with the AC280 until DOS; the ST351A on a cable with pin 39 removed; `VLBPIO 0 via` and `VLBPIO 5 via` with the ST351A (does the speed change, so writes reach the chip?); the ST351A as slave behind a CF card.

### Winbond W83759AF

- **Prefetch test (W759ACF4.TXT.fail):** level 5 with `/PF:ON` (bit 3 of `89h`/`8Bh` cleared, which turns on posted writes too) was much faster, 324 instead of 534 ns per word and 7,330 instead of 5,275 KB/s reads, but every read pass failed verify. The bad-dword count changed from pass to pass (29,177, 13,388, 18,868 ...) over the same written data, so the reads are what go wrong
- **Prefetch per read (WBAF.TXT, test build 261202.2041, since removed):** prefetch switched on only for each read command and off after it, as WBIDE.EXE does. At VLBPIO level 0 (17 + 15 clocks, 1,310 ns per word) every read pass failed verify on both CF cards tried, with the bad words different on each pass: 58,121–94,870 bad dwords per pass on the TS4GCF card, 8,403–9,596 on a Swissbit SFCF8192 card. So prefetch reads wrong data on this card even at its slowest timing, not just at speed
- **Power-on state (WBAF.TXT):** before VLBPIO runs, `89h`/`8Bh` are `00h` (strap timing, 600 ns mode 0 with SP1 on). That gave 1,133 ns per word and passed verify: TS4GCF 1,928 KB/s read, 1,789 write, random reads 0.54 ms; SFCF8192 1,129 ns, 1,900 / 1,753, 0.44 ms
- **Levels 0–5 (W83759AF - TS4GCF F410B1.TXT, build 261203.0927):** every level passed verify on a third TS4GCF card. Raw reads (average) 1,926 KB/s before VLBPIO, then 1,702, 3,371, 4,550, 5,285, 5,285 and 5,753 at levels 0–5; 1,313, 743, 593, 530, 534 and 501 ns per word. Level 5 (2 + 2 clocks, 90/60 ns) is the fastest so far: 4,785 KB/s write, random reads 0.37 ms, 32-bit +49%
- **Levels 0–5, prefetch off and on (TS4GCF, `W83759A - TS4GCF (TIMING).TXT`):** with prefetch off every level passed verify: reads 1,703, 3,377, 4,554, 5,290, 5,290 and 5,759 KB/s, writes 1,660, 3,210, 4,258, 4,897, 4,896 and 5,297. With `/PF:ON` (posted writes on too) every run failed: at level 0 a write failed (status D0h), and at levels 1–5 every read pass failed verify, with 15,536 to 118,208 bad dwords, though the reads ran up to 8,293 KB/s and the port at 324 ns per word. The VLB Edition leaves prefetch off on this chip (`89h` = `0Dh`), and its PIO 4+ read 5,759 KB/s, as level 5

- **HardTime, all settings (build 261209.1710, TS4GCF serial hash 10F9DF, L1 on; `HARDTIME HT6560B UMC8672 W83759A - TS4GCF 10F9DF.CSV`):** 224 settings (active 2–17, recovery 2–15), prefetch off and on, 16- and 32-bit. Reads and the 16-sector check passed everywhere.
  - **32-bit writes with prefetch on (the bit also turns on posted writes) failed at slow settings:** WRITE BUFFER read back 1 or 4 bad words at 71 of the 91 settings with a cycle of 20 clocks or more (all 13 at 20 clocks), and at none of the 133 faster ones. 16-bit writes, and 32-bit with prefetch off, passed everywhere.
  - **L1 decides it:** the older run without a CPU column (`HARDTIME W83759A - TS4GCF 10F9DF.CSV`, so most likely L1 on) has the same 71 failures; the L1-off run (`HARDTIME ADD2 UMC8672 W83759A - TS4GCF SFCF8192.CSV`, CPU loop at 22.3 MHz) has none. So it needs the CPU's 32-bit writes to come quickly on a slow cycle; why is not settled.
  - **IDENTIFY read 1 word wrong** once, at 3 + 6 with prefetch on (run 416); the same setting's reads and writes passed.
  - **At a 25 MHz bus (build 261222.1110, Am5x86 at 100 MHz, TS4GCF serial hash F410B1, L1 on; `HARDTIME QD6500 W83759A ADI2 2015PL SiS611 25MHz, SiS611 - TS4GCF F410B1.CSV`):** all 448 settings, and the times are the 33.3 MHz run's in clocks. Reads and the 16-sector check passed everywhere (best 5,706 KB/s with prefetch on, 3,754 off, at 2 + 2). The same 32-bit writes with prefetch on failed: 1 or 4 bad words at 60 settings, from a cycle of 18 clocks up (none of the 105 faster ones); 16-bit writes and prefetch off passed. IDENTIFY read 1 word wrong once, at 17 + 12 with prefetch on. A second card (F410B1) with the same fault, so it isn't the drive.
  - **Best 16-sector check:** prefetch on 7,612 KB/s 32-bit (3 + 2) and 6,178 16-bit (2 + 3); prefetch off 4,995 and 3,941.
- **Second connector (secondary channel, VLB Edition `82f6c303…`, IDETEST build 261218.1921, TS4GCF serial hash 10F9DF, the card that passed every HardTime setting on the first connector):** with the secondary's IORDY on (`8Dh` = `00h` as POST leaves it, or `0Dh`), IDETEST `/P:2` froze the PC hard (Ctrl-Alt-Del dead) in its first IDENTIFY there. With `8Dh`/`8Fh` = `0Fh` (register timing at `8Ch` = `00h`, 17 + 15 clocks at 25 MHz, prefetch and posted writes off, IORDY off) it ran to the end: 1,751 ns per 16-bit word, 3,051 per dword, raw test (32-bit) write 1,133 KB/s, read 1,278 KB/s, but every read pass failed verify the same way: 579,909 bad dwords, bit 4 of the upper word (wrote `F7EE0094`, read `F7FE0094`). The same test with `/NO32` (16-bit transfers) passed (Douglar).


### Winbond W83759F

- **Jumpers (W759F.TXT, build 261129.2112, 32-bit), bus-speed jumper in its 50 MHz position:** each jumper setting, 16-bit data-port time, raw test read / write, random reads; all passed verify. The table's Read and Write come from the 240 ns row. In this position the screen (an ISA Mach32 card) showed flashes of corruption while the faster settings ran; it looked like the card failing to draw the image, not bad characters written to video RAM:

| Jumper | 16-bit (ns per word) | 32-bit (ns per dword) | Read (KB/s) | Write (KB/s) | Random reads (ms) |
|---|---|---|---|---|---|
| 240 ns | 681 | 1087 | 3,761 | 3,371 | 0.42 |
| 400 ns | 805 | 1388 | 2,916 | 2,681 | 0.45 |
| 500 ns | 1012 | 1840 | 2,186 | 2,048 | 0.51 |
| 600 ns | 1133 | 2076 | 1,928 | 1,820 | 0.55 |
- **Jumpers, cycle times:** the 600 ns setting gives the 1,129–1,133 ns per word of the earlier logs, so the card had been on 600 ns. IDETEST's estimate (data-port time less about 200 ns) is about 16, 20, 27 and 31 bus clocks for the four settings, well over the labels' 8, 13, 17 and 20 clocks at 33 MHz. 32-bit is 1.25x the 16-bit speed at 240 ns and gains less at the slower settings
- **Bus-speed jumper in its 33 MHz position (W759F.TXT, second part):** the 240 ns and 600 ns settings both gave 1,133 ns per word (2,076 per dword, 32-bit no faster than two 16-bit cycles), 1,926 KB/s read and 1,782–1,805 write, random reads 0.54–0.55 ms, and passed verify. That is the 600 ns row above: in this position the timing jumpers made no difference on these two settings, and the card ran at its slowest. The HardTime runs below contradict that. The 400 and 500 ns settings were not run in this position

- **HardTime (build 261223.1417, TS4GCF serial hash F410B1, 33.3 MHz bus, L1 on; `HARDTIME UM82C871F UM85C418F CT9000 W83759F - TS4GCF F410B1.CSV`):** IORDY on. Every check passed.

  | Bus-speed jumper | Cycle | 16-bit read | 16-bit write | 32-bit read | 32-bit write | 16 sectors (KB/s) |
  |---|---|---|---|---|---|---|
  | 33 MHz | 240 ns | 12 clk | 11 clk | 21 clk | 21 clk | 4,645 |
  | 50 MHz | 240 ns | 18 clk | 19 clk | 31 clk | 33 clk | 3,257 |
  | 50 MHz | 600 ns | 33 clk | 34 clk | 64 clk | 66 clk | 1,786 |

  - They fit the data sheet's strap table: 9 clocks at 33 MHz; 13 and 31 at 50 MHz. In each row a 32-bit read is the 16-bit time plus one such cycle.
  - **The bus-speed jumper works as labelled:** the 33 MHz position is the faster one. In the W759F.TXT runs above it ran at its slowest (31 clocks) in that position, so the jumper probably wasn't where the log says.

- **Bad reads (WBF-CF4.TXT):** some reads came back with bit 5 of a word set.
- **Which setting it was on:** Douglar's card took 1129 ns per word, the same as the W83759A on mode 0 with SP1 set (31 clocks); the W759F.TXT jumper runs below show it was on the 600 ns setting.

## ISA bus clock

HardTime's guess at the bus (build 261223.1442, `HARDTIME GM82C711 GM82C712 DTC805 ISA - TS4GCF F410B1.CSV`), from how the drive's status register answers:

| Card | Bus | Registers | The tool said | The clock |
|---|---|---|---|---|
| DTC 805 (registers on ISA) | 33.3 MHz | 1,232 ns | ISA about 5.5 MHz | bus / 6 = 5.55 MHz |
| ISA IDE card | 33.3 MHz | 1,231 ns | ISA about 5.5 MHz | bus / 6 = 5.55 MHz |
| ISA IDE card, "isaide fast" | 33.3 MHz | 675 ns | ISA about 11.1 MHz | bus / 3 = 11.1 MHz |
| DTC 805 | 25 MHz | 1,652 ns | as slow as ISA (no clock) | bus / 6 = 4.17 MHz, below what that build looked for |
| GM82C711 (registers on VLB) | 33.3 MHz | 491 ns | VLB or PCI about 33 MHz | 33.3 MHz |

- A register read is 6 ISA clocks plus 135-210 ns in all three ISA cases, which fits an 8-bit ISA I/O cycle and backs up the clocks (the 25 MHz one is worked out that way, not measured).
- The ISA card's data port: 750 ns a word and 2,418 KB/s at 5.55 MHz; 468 ns and 3,835 KB/s at 11.1 MHz. Every check passed at both.

## Licence

Written in 2026 by Douglar. To the extent possible under law, the author
has dedicated all copyright and related rights in this document to the
public domain worldwide, under CC0 1.0
(https://creativecommons.org/publicdomain/zero/1.0/). It is distributed
without any warranty.
