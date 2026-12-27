# IDETEST: 16-bit ISA and VL-bus IDE report and DOS disk write/verify/speed tester

`IDETEST.EXE` reports the machine, its BIOS, its IDE drives and the IDE controller, on the 16-bit ISA bus or the VL-bus, then checks that a drive on that controller stores data correctly with the current settings and measures how fast it is. A VL-bus controller is found with the chip-detection sequences the vendors' own DOS drivers use, as recovered in [../docs/CHIP-ID.md](../docs/CHIP-ID.md); there is no PCI scan. By default the test writes a file through DOS on drive C: (or the drive letter given), reads it back several times and checks it. With `/RAW` it does the same straight on the IDE ports, into sectors no file uses. It shows a progress bar per pass. It's meant for comparing timing settings such as `ctime=`, `/Dn=rt,at` or `R/xx W/xx`, or VLBPIO's levels, against each other.

`IDETEST /ATAINFO` gives the report alone (System to VLB IDE controllers) and runs no test.

**16-bit ISA and VL-bus:** on a 16-bit ISA IDE card, or a motherboard's own ISA IDE port, everything works but the chip part: the report, the file test, `/RAW` and the tests on the ports run on any ATA drive at 1F0h, 170h, 1E8h or 168h, and the VLB IDE controllers section finds no chip (`/ATAINFO` exits with 2). The probes still run, and the class X ones write to ports another ISA card might use: `/SAFE` leaves those out, `/DETECT:none` runs none. With `/CSV`, pick "ISA IDE card" from the list; with no chip timing to read, the row gets an estimate from the data port's time. On the ISA bus the data port, and so the Estimate line, is usually PIO 2 at most: the bus's limit, not the drive's.

**8-bit XT-IDE cards:** `/XTIDE` (300h) or `/XTIDE:320` runs the report and all the tests on the ports on the card's drive, on any CPU from an 8088 up. The mode, compatibility (Rev 1) or hi-speed (Rev 2 to 4), is found from where the drive's register 3 answers (`common/xtide.c`); a drive must be connected, and only the port given is tried. Transfers are 8-bit, the high byte first on writes, and no VL-bus probe runs. XT-CF cards aren't supported.

**Why:** disk benchmarks go through INT 13h, so each driver's or BIOS's handler changes the result; `/RAW` works on the IDE ports and leaves the handler out. Each run writes its test area only once (8 MB by default with `/RAW`, and the size is up to you), to spare old drives and CF cards. It covers what other tools don't: the chip's timing read back, the data-port speed 16-bit and 32-bit, and a write and verify at each setting. Each run can add a CSV row (`/CSV`), so results import straight into a database.

**Status:** builds cleanly with Open Watcom 2.0. It is 8086 code with CPU detection, for the 8088 to the 486, and the file test is the default. On an 8086 or 286 the System section stops after the CPU line: the rest needs a 386.

## Build

16-bit real mode, large model, 8086 code, so it runs on an 8088, 8086, NEC V20/V30, 80186/188, 286 or later. The instructions that need more are only used where IDETEST finds them: `REP INSW`/`OUTSW` on an 80186, V20/V30 or later (an 8086/8088 moves the data port with an `IN`/`STOSW` and `LODSW`/`OUT` loop), `SMSW` (the virtual-8086 check) on a 286 or later, and 32-bit transfers on a 386 or later. The report and the probes (`../common/probe.c`, which includes `../common/detect.c`, `sysinfo.c`, `biosinfo.c` and `media.c`) are compiled as a second object; the two don't fit in one 64 KB code segment, and the 32 KB transfer buffer sits in its own far segment. `BUILD.BAT` runs both steps:

```
wcc -bt=dos -ml -0 -os -wx -dPROBE_LIB -fo=probelib.obj ..\common\probe.c
wcl -bt=dos -ml -0 -os -wx -zt256 -k8192 idetest.c probelib.obj
```

## Usage

```
IDETEST [drive] [MB] [passes] [options]
```

| Argument | Default | Meaning |
|---|---|---|
| `drive` | `C` | Drive letter for the file test (`D` or `D:`) |
| `MB` | `30` | Size of the file in MB (1–2047; 1 MB = 1,048,576 bytes). With `/RAW` or `/BLANK`: the size of the test area, default 8; the area found may be smaller |
| `passes` | `5` | Number of read passes after the one write |
| `/ATAINFO` | | The report only, from System to VLB IDE controllers (and the controller's timing). No test runs and no drive letter is checked. The IDE ports are read and probed even under Windows |
| `/RAW` | | The raw test instead of the file test: straight to the IDE ports, into unpartitioned space or free FAT16 clusters. No file system structure is written. Not possible under Windows |
| `/BLANK` | | The raw test, and a disk with no partition table may be written: sector 0 all zeros, or a partition table with no entries. Without it such a disk is never written: a controller that corrupts reads makes a partitioned disk look exactly like that |
| (no file system) | | If the drive letter has no file system DOS can use, IDETEST asks: `R` for the raw test (as `/RAW`), `B` for the raw test on a blank disk (as `/BLANK`), `Q` to stop. Without a keyboard (input redirected) it stops and names the two switches |
| `/Y` | | Don't ask before the raw write test. No `WARNING` is shown; the Test area line names the sectors |
| `/SINGLE` | | The raw test with READ/WRITE SECTORS (one sector per DRQ) even when the drive has multiple mode, to compare with the default |
| `/DMA:ON`, `/DMA:OFF` | | Multiword DMA in the raw test, on a Promise PDC20630 only. Off by default, on every chip: the raw test runs by PIO unless `/DMA:ON` is given. On any other chip `/DMA:ON` is reported as not used |
| `/NOFREEZE` | | Don't send SECURITY FREEZE LOCK before the write test (see "Security freeze" below) |
| `/SAFE` | | Only the probes of classes R and I (see [Probes](#probes)), and only the primary and secondary channels in the IDE controllers and Drives sections |
| `/DETECT:list` | | Look only for these chips, with commas and no spaces between them: `/DETECT:promise,sis`. They are looked for in IDETEST's own order, whatever the list's. `/DETECT:?` (or a name that doesn't exist) lists the probes in that order, with their classes. With `/ATAINFO`, the System, BIOS, IDE controllers and Drives sections are left out too |
| `/DETECT:none` | | Look for no chip: no probe runs, and no port outside the task file is written. The report and the tests run as usual, and `/CSV` asks which card it is (`/CONTROLLER` skips the question). Use this if the PC hangs while IDETEST looks for the chip, or if another ISA card might not like the probes |
| `/NOSTOP` | | Keep probing after the first match (useful when checking for false matches) |
| `/CONTROLLER:x` | | The controller is x: IDETEST looks for no chip, and x goes into the CSV row. For a card you know, or one IDETEST can't detect. x is a chip, written out in full in the report and the CSV row (`2015pl add2 adi2 cmd holtek lion3 opti promise qdi sis sis407 umc via via496 vic winbond`), or any other text: `/CONTROLLER:"DTC 805, JP1 on"`. The chip's timing isn't read, since that takes its probe: `/DETECT:x` reads it |
| `/NOSYS` | | Skip the System section (CPU, clock, FSB, caches, memory speed) |
| `/NOBIOS` | | Skip the BIOS section |
| `/NODRIVE` | | Skip the Drives section and the tests on the ports before the read/write test (buffered reads, bus latency) |
| `/NO32` | | Skip the 32-bit data-port test |
| `/P:n` | from `/U` | IDE device for the tests on the ports: 0 primary master, 1 primary slave, 2 secondary master, 3 secondary slave. `/U:80` means 0 and `/U:81` means 1 |
| `/XTIDE[:n]` | off; port 300 | The tests on the ports run on the 8-bit XT-IDE card at port n (hex, 200 to 3E0). `/P:0` is its master, `/P:1` its slave. Not under Windows, nor with `/DETECT` |
| `/U:nn` | `80` | BIOS drive number (hex) for the file test's random read test (the raw test reads the drive it tests) |
| `/NOSEEK` | | Skip the random read test |
| `/V` | | Verbose: what each probe does and its raw register values, the IDENTIFY words, the ROM read times, the cache measurements per block size |
| `/PLAIN` | | Plain text on screen, no progress bars |
| `/LOG:file` | | Append the report to `file`: the run header, then the same lines as the screen, plus the figures kept off the screen. See [Log file](#log-file) |
| `/CSV:file` | | Append one row with the run's results to a CSV file, for loading into a database. See [Summary and CSV](#summary-and-csv) |
| `/AT:ns` `/RT:ns` | | The controller's active and recovery times in ns for the CSV row. They replace what the probe found. With either of them, or `/CONTROLLER`, `/CSV` asks nothing |

Examples: `IDETEST` (file test on C:, 30 MB, one write and 5 read passes), `IDETEST D 100 3` (file test on D:, 100 MB, 3 read passes), `IDETEST 2 3 /RAW /P:1` (raw test, 2 MB, 3 read passes, primary slave), `IDETEST /ATAINFO /LOG:A:P.TXT` (the report only), `IDETEST /ATAINFO /DETECT:promise /V` (one probe, every raw value).

Exit code: 0 all read passes verified, 2 verify errors, 3 an I/O or DOS error stopped the test, 4 no safe test area (nothing was written), 1 bad arguments, not enough free space for the file, or no file system and the raw test not chosen, 5 everything verified but the `/LOG` file or the `/CSV` row couldn't be written (a full disk: one line on the screen says which, and the run goes on without it). With `/ATAINFO`: 0 a known controller was found, 2 none, so it can drive a batch file:

```
IDETEST /ATAINFO
IF ERRORLEVEL 2 GOTO NONE
```

## The report

The sections, in order:

1. **System:** CPU, CPU clock, FSB, caches, memory speed.
2. **BIOS:** who owns INT 13h, the option ROMs, the BIOS disk sizes.
3. **Environment:** Windows, SMARTDRV, the CPU class IDETEST uses, virtual 8086 mode.
4. **IDE controllers:** which IDE bases answer.
5. **Drives:** IDENTIFY of every device on the channels.
6. **VLB IDE controllers:** the probes, what they found, and the controller's timing as it is set now.
7. **Buffered reads**, **Bus Latency**, **Seek Tests:** read-only tests on the drive under test.
8. **Read/Write Tests:** the write pass and the read passes.
9. **Summary.**

`/ATAINFO` stops after 6. The drives are read before any probe has touched the chip, so a probe that upsets the controller can't spoil the drive list. Under Windows (without `/ATAINFO`) sections 4–6 and the tests on the ports are skipped: Windows traps the disk ports.

The report uses five kinds of line, the same in IDETEST and VLBPIO: the `=====` run header (the `/LOG` file only), a section title at column 0, a subsection title at column 2, `Label:` lines (at column 2 in a section, 4 in a subsection) whose value starts at column 14, and notes that start with `*` at the section's or subsection's column. Tables such as the pass lines keep their own layout. A line that would run past column 79 breaks at a word: a value goes on at column 14, a note two columns past its `*`. The `/LOG` file gets the same lines as the screen, plus the figures kept off the screen (UDMA, the pass lines under the progress bars). Its header carries the build id, `yymmdd.hhmm` from the compiler's date and time, so results can be matched to a build, then a `Params:` line with the switches.

A raw run, as it goes to the `/LOG` file (the figures are from different runs):

```
===== IDETEST 261201.1900  1980-01-01 16:26:39
Params: /y /csv:results.csv /RAW /log:ADD2.txt

System:
  CPU:        Am5x86; AuthenticAMD family 4 model 14 stepping 4; FPU: Yes
  CPU clock:  133.9 MHz (dec/jnz loop, 4 clocks per turn)
  FSB:        33.3 MHz (CPU clock / 4)
  CPU cache:  on (CR0 CD 0, NW 0); setup: internal on, external on
  L1 cache:   16 KB, in the CPU; read 98304 KB/s, write 31744 KB/s
  Memory:     read 19456 KB/s, write 25600 KB/s (448 KB block)

BIOS:
  INT 13h:    0070:03EE, DOS
  Below DOS:  F000:CC68, motherboard BIOS
  ROMs:       32KB @ C000h in RAM; Video BIOS "ISA MACH32, BIOS P/N 112-189"
              64KB @ F000h in RAM; Motherboard BIOS, 01/26/94
  Drive 80h:  CHS 986/16/63 = 508 MB (16 heads, no translation: 528 MB limit)
              LBA BIOS: No. The BIOS reaches 508 MB of the drive's 4.0 GB

Environment:
  Windows:    not running
  SMARTDRV:   not loaded
  CPU:        386 or later: REP INSW/OUTSW
  CPU mode:   real mode

IDE controllers:
  Found at:   1F0h

Drives:
  Primary master (1F0h): ATA (CompactFlash)
    Drive:    TS4GCF22IG14IMB (firmware 20150912)
    ATA:      version not reported; serial D33214023503FA1E0002
    Capacity: 7962192 sectors, 4.0 GB (CHS 7899/16/63)
    Media:    CompactFlash; LBA: 48; TRIM: No
    Modes:    PIO 4 (CF PIO 6); MWDMA 2
    Multi:    off (maximum 1 sectors per interrupt)
    32-bit:   No: 154 of 256 words differ

VLB IDE controllers:
  Found:      Dataworld ADD2
  Evidence:   base 1C0h: reg0A=41h ('A'), reg17=B5h.
  VLBPIO:     level 2, set since the last boot
  Timing:     active 4 clocks (120 ns), recovery 4 clocks (120 ns), at a bus clock
              of 33.3 MHz

Controller timing, as it is set now:
  ...

Buffered reads:
  Method:     from sector 0, 16-bit transfers, LBA addressing
  READ SECTORS x 1:  1912 KB/s, 0.26 ms/cmd, first 0.32 ms, best 0.26 ms
  READ SECTORS x 64: 4397 KB/s, 7.28 ms/cmd, first 7.28 ms, best 7.27 ms

Bus Latency:
  16bit xfer: 412 ns/word   4735 KB/s
  32bit xfer: NOT supported: each read moved only 16 bits
  16bit write: 442 ns/word   4419 KB/s   (WRITE BUFFER)
  Reg read:   1F7h 1581 ns, 3F6h 1561 ns; motherboard port 61h 1641 ns
  ATA cmd:    CHECK POWER MODE (E5h, no data) avg 28.3 us, best 25.1 us

Seek Tests:
  Method:     raw READ SECTORS on 1F0h drive 0 (7962192 sectors, LBA)
  Random:     avg 0.39 ms, min 0.26 ms, max 0.47 ms (200 reads)
  Buffered:   avg 0.26 ms, min 0.26 ms, max 0.31 ms (20 reads of same sector)

Read/Write Tests:
  Test:       raw, on the IDE ports: primary master (1F0h)
  Addressing: LBA; transfers: 16-bit; drive: 7962192 sectors
  Test area:  2880 sectors (1440 KB), sectors 7959231-7962110
  Block mode: 1 sector per block, READ/WRITE SECTORS
  Passes:     write once, then 5 read passes (seed FE045ADD)

  Write       4061 KB/s
  Read 1/5    4403 KB/s  verify OK
...

Summary:
  Reg reads:  632317 per second (1581 ns each)
  ATA cmds:   35286 per second (28.3 us each)
  Seeks:      min 0.26  max 0.47  avg 0.39  median 0.40 ms
  Write:      min 3076  max 4124  avg 4061  median 4122 KB/s
  Read:       min 4374  max 4407  avg 4402  median 4405 KB/s
  Estimate:   PIO 2 (based on median read)
```

The report runs straight through, with no pauses before the test: page an `/ATAINFO` run with `IDETEST /ATAINFO | MORE`, or save it with `/LOG`.

## Log file

`/LOG:file` appends the whole report to a file: a `=====` header with the build id, date and time, a `Params:` line with the switches (`none` without any), then the same text as the screen. Before each probe runs, the log is flushed and committed to disk (INT 21h `AH=68h`), so a log on a floppy or hard disk still shows the last probe started after a hang and a reset; without `/V` that is only done once before the probes, since saving the log after every probe is slow on a floppy. Use a drive the probes can't disturb, such as `A:`. If a write to the log fails (a full disk), one line on the screen says so, the run goes on without the log, and an exit code of 0 becomes 5. From the tests on the ports (Buffered reads, Bus Latency) to the end of the run, nothing is written to the log: its text is kept in memory (about 32 KB) and written when IDETEST finishes, so there is no disk activity for the log while the tests run, and DOS has no reason to allocate clusters in a test area. A hang during the tests loses that part of the log; the probes before them are already on the disk. If the text outgrows the memory, a line at the end of the log says how much is missing.

## System section

The first section describes the machine the controller sits in. The code is in `common/sysinfo.c`; `/NOSYS` skips it.

| Line | How it is found |
|---|---|
| CPU | 8086/286 by FLAGS bits 12–15 (the section stops there: the rest needs a 386). 386 or 486 by the AC flag (EFLAGS bit 18). If the ID flag (bit 21) toggles, CPUID gives the vendor, family, model and stepping, and a name for the 486-class models (486DX/SX/DX2/SX2/DX4, Am486, Am5x86, Cx5x86, UMC U5). A 486 without CPUID shows as 486DX or 486SX by the FPU. **Cyrix and TI chips**, including the Cx486SLC/DLC family that plugs into a 386 socket, have no CPUID (or have it off): they are recognised by a division that leaves the flags unchanged, then named from the Cyrix device ID register (index `FEh` behind ports `22h`/`23h`): Cx486SLC, DLC, SLC2, DLC2, SRx, DRx, SRx2, DRx2, SRu, DRu, SRu2, DRu2, and the 486-socket Cx486S/DX/DX2/DX4 and Cx5x86. Early SLC/DLC chips have no such register and show as "Cx486SLC or DLC". (Many chipsets use ports `22h`/`23h` too; on a chip without the register the value read comes from the chipset and could be misread as an ID.) FPU: the BIOS equipment word (INT 11h bit 1) |
| CPU clock | With a time-stamp counter (Pentium and later): RDTSC against the PC timer. Otherwise a `dec cx` / `jnz` loop, timed: it takes 4 clocks per turn on a 486 and 10 on a 386. "about" marks the 386 and Cyrix figures, where the clock count per turn is less certain |
| FSB | CPU clock divided by the multiplier: 2 for a DX2 or SX2, 3 for a DX4, 4 for an Am5x86, 2.5 for a Pentium OverDrive, from the CPUID model. Without CPUID, the smallest multiplier that brings the bus to 50 MHz or less. The result is snapped to 16, 20, 25, 33.3, 40 or 50 MHz when within 6%. "probably" marks a guessed multiplier (a DX4 can also run at ×2). On a 486 board the VL-bus clock is the FSB, or half of it on some 50 MHz boards |
| CPU cache | Whether the CPU's own cache is switched on, read from the CPU, not measured: CR0 bit 30 (CD, cache disable) and bit 29 (NW, no write-through). CD 0 is "on". Only in real mode: under EMM386, QEMM or Windows the line says "not read". Not shown on a 386 (no CD bit). On the VLB Edition of MR BIOS the line adds what setup asks for, from CMOS `1Ch`: bit 6 the internal (L1) cache, bits 5 and 7 both set the external (L2) cache. If setup has the internal cache on but CD is set, a note says POST left the cache off (or a program loaded since turned it off). The external cache's real state isn't read: that is in the chipset |
| L1 cache | Measured, not read from the chip. A block of conventional memory is read one word per 16-byte cache line, over and over, for block sizes 1, 2, 4 … 256 KB and the largest free block (usually 448 KB). While a block fits in a cache every read hits; one size up, the time per read steps up by at least 25%. The first step is the L1 cache (in the CPU); a 386 has none. The 386-socket Cyrix chips have a 1 KB cache that stays off until the BIOS or a utility turns it on: if the first step is bigger than 8 KB it is taken as the motherboard's cache, and the L1 line says the chip's cache looks switched off. The line then gives the `rep lodsd` read and `rep stosd` write speed for a block half the size of the cache. There is no L2 line: the step to the motherboard's cache wasn't reliable, and the BIOS doesn't leave the cache size anywhere a DOS program can read it. `/V` prints the time per line for every block size |
| Memory | The same read and write speed over the largest free block, which is main memory when it is bigger than the motherboard's cache |

Limits: only free conventional memory can be used, so with a motherboard cache as big as the largest block the Memory line measures that cache. A 486's internal cache is write-through, so the L1 write figure includes the write reaching the bus. Under EMM386 the figures still hold, a little slower.

The VL-bus clock used for the controller's timing in ns is this FSB, halved when it is above 52 MHz. With `/NOSYS` it is still measured, without printing (a few seconds).

## BIOS section

How the BIOS reaches the drives (code in [../common/biosinfo.c](../common/biosinfo.c); `/NOBIOS` skips it):

```
BIOS:
  INT 13h:    0070:0F2A, DOS
  Below DOS:  C800:0123, option ROM at C800h
  ROMs:       32KB @ C000h in RAM; Video BIOS "IBM VGA Compatible BIOS"
              16KB @ C800h in ROM; Option ROM "CMD640 IDE BIOS"
              64KB @ F000h in RAM; Motherboard BIOS, 07/15/95
  Drive 80h:  CHS 1024/16/63 = 528 MB (16 heads, no translation: 528 MB limit)
              LBA BIOS: No. The BIOS reaches 528 MB of the drive's 16.0 GB
  Trace:      INT 13h read of drive 80h (CHS 812/9/41), 2817 instructions
              32-bit: rep insd at C800:1A2F, port 1F0h, option ROM at C800h
```

| Line | Source |
|---|---|
| INT 13h | The vector at `0000:004Ch`, and what is there: motherboard BIOS (F000h), an option ROM (C000h–EFFFh with a `55AAh` header), a DOS program or driver (by its memory block's name), DOS itself, the HMA, the extended BIOS data area, or memory above the size at `40:13h` (a disk overlay such as EZ-Drive or Disk Manager) |
| Below DOS | DOS hooks INT 13h itself, so the vector usually points into DOS. INT 2Fh `AH=13h` (DOS 3.2 and later) returns the handler DOS calls: the ROM, overlay or driver underneath. It is called twice, so DOS keeps its handlers |
| At boot | The handler DOS puts back at shutdown, shown only when it differs from "Below DOS" |
| Note | Shown when the handler below DOS is in an option ROM that isn't shadowed: every BIOS disk call then runs code read from the ROM chip, which is slow (Douglar's XTIDE Universal BIOS in ROM took about 5.5 ms per random one-sector read through INT 13h, against about 0.4 ms from the shadowed motherboard BIOS). Shadow that area in the BIOS setup. The file test's Seek Tests section repeats this note |
| ROMs | Every option ROM from C000h to EFFFh, as `32KB @ C000h in RAM; Video BIOS "..."`: size, address, `in RAM` when it is shadowed or `in ROM` when it isn't, then `Video BIOS` (the ROM at C000h: on a PC the video card's ROM always sits there) or `Option ROM`, and the first readable text in it (usually the vendor). Last comes the `Motherboard BIOS` at F000h with the date stored at `F000:FFF5`. **Shadowed** means the ROM has been copied into RAM: IDETEST reads up to 16 KB of the ROM (for the motherboard BIOS, the top 16 KB at FC00h, where its code is) and the same amount of ordinary RAM, timed with the 8253/8254 timer. It calls the ROM shadowed when it reads less than 250 ns per word slower than RAM. A ROM chip on the ISA bus costs at least about 360 ns more per word (a 16-bit ISA cycle with a wait state; an 8-bit ROM about 1.5 µs); shadow RAM costs at most about 200 ns more, because it is often not cached while the conventional RAM it is compared with is. `/V` prints both read times under each ROM line |
| Drive 80h … | INT 13h `AH=08h` geometry and size; more than 16 heads means the BIOS translates (8.4 GB limit), 16 or fewer means no translation (528 MB limit). Then INT 13h `AH=41h`: whether the BIOS has the LBA extensions (EDD), their version, and the size from `AH=48h`. Without them, the BIOS size is compared with the primary master's own size from IDENTIFY (read quietly first, before the Drives section) |

The drive comparison assumes BIOS drive 80h is the primary master.

### VLB Edition of MR BIOS

On Douglar's VLB Edition of MR BIOS (the `BIOS` project: MR BIOS 1.60 with its own INT 13h, I13), four or five more lines follow the drives: the Storage setup page's controller settings, each with what POST did with it, and (on a BIOS that times the secondary channel) the secondary's. On any other BIOS they don't appear.

```
  VLB BIOS:   Autodetect; POST: UMC UM8672F at 108h
  PIO:        Auto; POST: 4, master PIO 3+, IORDY
  Secondary:  POST: 3, master PIO 3+, IORDY
  Prefetch:   On
  32-bit:     On; I13 runs 2 of 2 drives 32-bit
```

| Line | Source |
|---|---|
| VLB BIOS | Shown when the text "VLB Edition" is in the F000h segment. CMOS `3Eh` bits 0-4: Autodetect, Legacy or Disabled. After "POST:", the chip POST set up after the controller test and its port, from I13's drive table: the Holtek HT-6560A or 6560B and the Promise PDC20230C or PDC20630 are told apart by the probe's info byte, as the BIOS does. Otherwise "no chip set up (legacy)", or "no controller found" (CMOS `3Eh` bit 7) |
| PIO | CMOS `3Dh` bits 0-2: Auto, 0-4 or 4+. After "POST:", the level POST gave the chip, and the drive flags it used (master or slave lists PIO 3 or 4; every drive has IORDY) |
| Secondary | On a BIOS whose I13 table is "V4": the level and drive flags POST gave the secondary channel, or "not set at POST" when it has no ATA drive or the BIOS doesn't time that chip's secondary |
| Prefetch | CMOS `3Eh` bit 6 (set = off) |
| 32-bit | CMOS `3Eh` bit 5, and how many of I13's drives run 32-bit: only those where the controller test and I13's 32-bit check passed |
| Notes | Printed when POST didn't do what setup asks: the chip found last time wasn't set up (not found this boot, or it failed the controller test), a PIO level other than the one set, or 32-bit on with every drive running 16-bit |

I13's drive table is found by its "V3" signature, in the BIOS's shadow copy (a paragraph in F000h) or in the 1 KB I13 takes from the top of base memory when it can't write the shadow, and is only used when each drive in it is on 1F0h or 170h as master or slave. With the controller Disabled there is no table, and the POST parts say so.

The chip's timing registers as they are now are in the VLB IDE controllers section's Timing line: compare them with the PIO line's "POST:" to see whether something (a drive reset, a DOS driver) changed the chip after boot.

## Environment

- **Windows:** INT 2Fh `1600h`/`4680h`. Under Windows the disk ports and the timer are virtualised, so the IDE controllers, Drives and VLB IDE controllers sections and the tests on the ports are skipped and a warning is printed, and `/RAW` and `/BLANK` are refused. `/ATAINFO` still runs those sections.
- **SMARTDRV:** INT 2Fh `4A10h`.
- **CPU:** the class IDETEST found and what it uses on it: 8086/8088 (an `IN`/`OUT` loop for the data port), 80186/188 or NEC V20/V30 (`REP INSW`/`OUTSW`), 286 (the same), 386 or later (the same; 32-bit transfers are tried in Bus Latency). The 80186 and the NEC chips are told from the 8086 by whether they have `INS`; the 286 and 386 by the FLAGS bits 12–15. The data-port line and every speed are then what that CPU can move, not only the controller.
- **CPU mode:** on a 286 or later, whether the CPU is in virtual 8086 mode (EMM386, QEMM). I/O is slower there.

## IDE controllers

IDETEST checks the four usual IDE bases (1F0h, 170h, 1E8h, 168h; 1F0h and 170h with `/SAFE`): it writes 55h/AAh to base+2/base+3 (sector count, sector number), reads them back and puts the old values back. `Found at:` lists the bases that answer, or it says none did. A floating bus reads FFh; a channel with no drive may not hold the values. This doesn't count as an identified controller.

## Drives

IDETEST sends IDENTIFY DEVICE (`ECh`) to the master and slave on the primary (`1F0h`), secondary (`170h`), tertiary (`1E8h`) and quaternary (`168h`) channels. With `/SAFE` it stops after the secondary. A device that answers with the ATAPI signature gets IDENTIFY PACKET DEVICE (`A1h`) instead. Interrupts from the drive are masked (nIEN) during the scan and switched back on afterwards. `/NODRIVE` skips the section.

For each device:

| Line | Source (IDENTIFY words) |
|---|---|
| Drive | Model (27–46) and firmware (23–26). ATAPI devices also get a Type line (CD/DVD, ZIP/LS-120, tape …) |
| ATA | The highest ATA version the drive claims (word 80) and its serial number (10–19) |
| Capacity | Sectors and decimal MB/GB: 48-bit count (100–103), else 28-bit LBA count (60–61), else current or default CHS. Default CHS is shown too, except the placeholder 16383/16/63 (or /15/) that ATA drives over 8.4 GB report, shown as "CHS reports > 8.4 GB" |
| Modes | Highest PIO (51, 64; CompactFlash PIO 5/6 from 163), SWDMA (62) and MWDMA (63), with the mode currently switched on. UDMA (88) can't be used on these controllers, so it goes to the `/LOG` file only, not to the screen |
| Cycle | The drive's minimum PIO cycle time with IORDY (word 68) and without (word 67), in ns, when the drive reports them (word 53 bit 1) |
| IORDY | Whether the drive has IORDY (word 49 bit 11) and whether it can be disabled (bit 10), which matters on cards that don't wire IORDY. Whether the controller uses it can't be read from the drive |
| Multi | Multiple-sector transfers: on or off with the current block size (word 59, set by the BIOS or a driver with SET MULTIPLE), and the maximum (word 47) |
| Caches | Write cache and prefetch (the drive's read look-ahead): on, off or n/a (words 82 and 85) |
| Security | Only shown when a password is set or the drive is locked or frozen (word 128) |
| HPA | Only shown when a Host Protected Area hides sectors: READ NATIVE MAX ADDRESS (`F8h`, no data) gives the drive's real size, compared with the size in IDENTIFY. Sent only to LBA drives that have the feature (word 82 bit 10) |
| Media | **LBA:** No, 28 (word 49 bit 9) or 48 (word 83 bit 10). **TRIM:** word 169 bit 0. **Media**, checked in this order: `SD card (adapter)` if the model name holds SINTECHI, FC1307, SD2CF, SD/MMC or CARD READER (an SD-to-IDE or SD-to-CF adapter); `CompactFlash` if word 0 is `848Ah` (the CompactFlash Association signature) or `044Ah` (some True IDE cards), or has bits 15 and 6 set, or the CFA feature bit is set in word 83; `SATA-SSD` or `SATA-Disk` if word 76 (Serial ATA capabilities) is neither `0000h` nor `FFFFh`, which means a SATA drive behind a bridge (SSD when word 217 is 1); `SSD` if word 217 is 1 (non-rotating); `Removable` if word 0 bit 7 is set; otherwise `Disk`, with the rpm when word 217 gives it (drives before ATA-8 leave it 0). ATAPI devices show Removable or Fixed. The rules are in `common/media.c`. A few old hard disks also report `044Ah` in word 0 and would show as CompactFlash |
| Sectors | Only shown when the sectors aren't plain 512 bytes: logical and physical sector size (106, 117–118), and where logical sector 0 sits inside the first physical sector (209) |
| Partition | Only for drives whose physical sectors are bigger than their logical ones (4K "Advanced Format" drives): reads sector 0 (and the GPT if the MBR is protective) and checks whether the first partition starts on a physical-sector boundary, using the drive's sector ratio and the offset of logical sector 0 (word 209) |
| 32-bit | IDENTIFY is sent a second time and read with 32-bit `IN` (`rep insd`), then compared with the 16-bit read, as the UM82C871 driver and BIOS check the card. `Yes` means the controller passes 32-bit reads of the data port through whole (a VL-bus card with a 32-bit data path); `No` gives the number of words that differ (on a 16-bit path the upper half of each dword comes from `1F2h`, and IDETEST reads out what the drive still holds). Needs a 386; `/V` shows the first difference. `/NO32` skips it |

The partition check only reads (READ SECTORS `20h`, LBA 0–2). It uses LBA when the drive has it, and CHS 0/0/1 otherwise. No reset or SET FEATURES is sent during the scan. If IDENTIFY's checksum (word 255) is wrong, or the model name is unreadable, a WARNING line says so. Drives from before ATA-1 that don't support IDENTIFY are skipped silently (`/V` shows them).

## VLB IDE controllers

Without `/V` the probes run in their fixed order (see [Probes](#probes)) with nothing printed per probe. On a match, `Found:` gives the chip and `Evidence:` the register values that matched; otherwise a note says no known controller was identified. If a probe hangs the machine, run again with `/V /LOG:A:P.TXT` to see which one. The scan stops at the first match unless `/NOSTOP` is given. Probes that are skipped (`/SAFE`, or no IDE at 1F0h) aren't named.

With `/V` each probe gets its own lines: the name, class and chip name, then a `Test:` line (what the probe writes and reads, and what counts as a match), then the raw values it read, then `Result:`. Class X probes show `skipped (/SAFE)` with `/SAFE`:

```
  via      X  VIA VT83C461
      Test: as VIA's V1.5 driver: 03h to F0B4h, FFh to reg 07h (index F0B8h,
            data F0BCh); match: it reads 03h. Old value put back, 04h to F0B4h
      03h to F0B4h; reg 07h at F0B8h/F0BCh: FFh, then FFh after FFh written
      Result: not found
```

When a chip is found, the section goes on:

- **VLBPIO:** when VLBPIO's `VLBPIO=` environment variable names the chip found, "level n, set since the last boot". The CSV's controller column then gets ", VLBPIO level n" (and the `PF+`/`PW+` flags). The level isn't a time, so the CSV row takes the read or estimated active and recovery times (see below). See `vlbpio/README.md`.
- **BIOS level:** with no `VLBPIO=` for the chip found, on the VLB Edition of MR BIOS when its INT 13h table names that same chip: "n, set at POST by the VLB Edition BIOS", the level POST set from the Storage page. The CSV's controller column then gets ", BIOS level n" ("Promise PDC20230C, BIOS level 0").
- **Timing:** the first data timing line of the readout below for the tested drive (drive 1's line when `/P:1` is given and the chip has one), in clocks and ns at the measured bus clock. Readable: VIA VT83C461 and VT82C496G, QD6580, Winbond, CMD, Lion3+, ADD2, ADI/2, OPTi and UMC UM8672F, Holtek when the byte last written is known (always on a 6560B; on a 6560A after VLBPIO or on the VLB Edition of MR BIOS), and SiS on the same terms as the 6560A. The others (Promise, 2015PL, SiS 85C407, QD6500) say "can't be read". For a drive on the secondary channel (`/P:2` or `/P:3`) it is that drive's or that channel's line (QD6580, UMC UM8672F, W83759A, Lion3+, or a QD6500 strapped to 170h, its one port), else "can't be read for the secondary channel"; the VLBPIO and BIOS levels belong to the primary channel, so they aren't given for it.

On a board with a VIA VT82C496G or SiS 85C407 chipset, the chipset's own IDE is what gets found, even when the drive is on a jumper-set VL-bus card. Name the card then, `/CONTROLLER:"DTC 805"`, and the chipset isn't probed.

**No controller found, with `/CSV`:** IDETEST asks which card it is, right here (see [Summary and CSV](#summary-and-csv)), and shows the answer as `Chip:`.

### Controller timing

When a chip was found, IDETEST reads the timing it is set to right now and prints it as its own section, `Controller timing, as it is set now:`. Nothing is written except the unlock and index writes each chip needs. Clock counts are turned into ns with the bus clock from the System section; if it couldn't be measured only clocks are shown.

| Chip | What is shown |
|---|---|
| VIA VT83C461 | Registers 01h–04h, 08h, 09h; active and recovery clocks for each drive's read and write timing (03h/04h, 08h/09h, as on the ADI/2) (high nibble = active - 1, low nibble = recovery - 1, from VIA's V1.5 driver) |
| VIA VT82C496G | Registers `71h`, `73h`, `74h`, `78h`, `79h` and `93h`; active and recovery clocks for drive 0 (`73h`, `74h`) and drive 1 (`78h`, `79h`): high nibble = active − 1, low nibble = recovery − 1, the VT83C461's format, which the Award 04/08/97-VT496G BIOS's PIO tables fit. Which register of each pair is read and which write timing isn't known; the BIOS writes the same byte to both. IDE on or off (`71h` bit 0) and read prefetch (`71h` bit 4) |
| QDI QD6580 | The two timing registers at the base and base+2 (low nibble = 17 − active clocks, high nibble = 15 − recovery clocks, as Linux's qd65xx driver sets them) and the control register at base+3: bit 0 set means the secondary channel is off and the two registers are the primary's master and slave, else one register per channel; bit 1 set means the card is jumpered for hard drives only; bit 7 is read ahead and posted writes. QD6500: its one register, decoded by the config register's bus-clock bit (active = 9 or 8 − bits 2–0, recovery = 15 or 18 − bits 7–4) |
| Winbond W83759A / W83759F | W83759A: registers 81h, 83h, 85h, 86h, 87h, the timing registers 88h–8Eh and the control registers 89h/8Bh, decoded as the W83759A data sheet (1995) has them: high nibble n = read active n + 1 clocks (0 = 17), low nibble n = read recovery n − 1 (0 = 15); 89h/8Bh give register or strap timing, prefetch/posted writes, IORDY, address setup and data hold. A drive whose 89h-type bit 0 is clear runs on the straps instead: the data sheet's Table 7 (SP1, MD1/MD0 from 81h) or Table 8 (enhanced, when 85h says so), and that is what is shown for it. In W83759 mode (ADV strap low) the straps' Table 7 timing for both drives. A real W83759F isn't detected |
| Promise PDC20230C / 20630 | The speed levels in `1F3h` (0 slowest to 7 fastest; master in bits 0–2, slave in bits 3–5) and the bus clock bit (bit 6: set for 33 MHz or slower; with it clear on a 33 MHz bus every level runs about a third slower). Each drive's cycle in clocks, from MR BIOS 3.21's tables (SiS 471 build), which the BIOS picks its level from: 21, 20, 17, 16, 13, 12, 9 and 8 clocks for levels 0–7 with the bit set (Soucek's 630–240 ns at 33 MHz), 31, 28, 26, 25, 20, 19, 15 and 12 with it clear. In Douglar's PDC20230C run, bit set, the 16-bit data-port time was 651 ns at level 0 and 412 ns at level 4, 21 and 13 clocks plus about 21 ns; with the bit clear level 0 took about 32 clocks. The other levels weren't measured. For the 20630 also its own timing registers behind `1F8h`/`1F9h`, two counts per drive, raw: how they split into active and recovery isn't decoded |
| CMD 640 | Registers 51h–59h raw; active/recovery clocks from 54h and 56h as the CMD PCI0640B data sheet (1994) has them (active nibble, 0 = 16; recovery = nibble + 1, 0 = 17), address setup from 53h/55h, read ahead per drive from 51h, read-ahead length from 59h. The secondary channel's one setting from 58h, its address setup and read ahead from 57h, or "Secondary channel off" when 51h bit 3 is clear |
| UMC UM8672F | Registers D0h–DDh raw, then D0h–D3h (primary drive 0 and 1, secondary drive 0 and 1) as active = high nibble + 3 and recovery = low nibble + 4 clocks. That is UM8672.SYS's jumper table, whose four bytes give exactly the ACT / CYC values of the card's jumper list. The jumper position from `DDh`'s high nibble, where UM8672.SYS reads it: 0 = 15 / 30 (`CBh`), 1 = 15 / 19 (`C0h`), 2 = 9 / 13 (`60h`), 3 = 18 / 37 (`FFh`); the chip loads that byte at reset. D8h–DBh, D6h/D7h and DCh: not decoded. A "Channels" line says which channels `D4h` has on (bit 3 primary, bit 2 secondary) |
| SiS 85C407 (MIC491) | The setup window's five registers, IDE on or off, and the BIOS speed name (Normal / Medium / Fast) |
| Holtek | The timing byte that was last written, as active and recovery clocks (high nibble 0 = 16, and on the 6560A 1 = 17, from the Holtek data books): VLBPIO's (from its `VLBPIO=` environment variable); without it, on the VLB Edition of MR BIOS, the BIOS's (see below); otherwise on a 6560B the default the probe wrote. The chip itself doesn't read back, so a 6560A that neither has set shows "set by the card's jumpers" |
| Lion3+ | Registers 0–7; active and recovery clocks per drive (a nibble n means 16 - n clocks, from the tables in LION3.SYS) |
| Dataworld ADD2 | The timing byte VLBPIO wrote to registers 80h–83h, if it set one since power-on (low nibble = active - 1, high nibble = recovery - 1). The registers can't be read back: they read the same whatever is written |
| ATronics 2015PL | Registers 00h–04h raw, with the IORDY bit and the two counts per channel, then each channel's cycle as the count in `01h`/`03h` + 3 clocks. That is from Douglar's run: at all four settings tried, the 32-bit data-port time was two such cycles plus 98 ns. The cycle is used only with bit 5 of `00h`/`02h` set, as every driver writes it; with it clear (after boot) the chip ran about 29 clocks per cycle, shown as its default. The count in `00h`/`02h` didn't change the speed on its own: it is part of the cycle, probably the active time, and isn't split out. 16-bit data-port reads took 1192 ns at every setting: only 32-bit reads got faster |
| Appian ADI/2 | Registers 1–4, 6, 7–9, 11, 12 and 15; read and write timing per drive and the 8-bit data timing (high nibble = active clocks, low nibble = recovery clocks, 0 = 16), address setup, read ahead per drive, VL-bus wait states, chip enabled or not |
| OPTi 82C611 / 82C611A | As the OPTi 82C611A data book (1995) describes them: the straps in `1F5h` (bus clock, mode 0–3, revision), timing registers A and B (`1F0h` read, `1F1h` write, picked with `1F6h` bit 0; pulse = high nibble + 1, recovery = low nibble + 2 clocks), which drive uses A, B or the strap timing (`1F3h` bits 2, 3, 7), the address setup, read prefetch and VL-bus wait states. For a drive on strap timing it shows the data book's Table 4-2 figures for the strap's mode and bus clock |
| SiS VL-IDE | The wait states VLBPIO set since power-on, if it did, or else the ones the VLB Edition of MR BIOS set at POST: the low nibble for the primary channel, the high one for the secondary. The chip can't be read |

The readout ends with "VLBPIO set level n since the last boot" when VLBPIO's `VLBPIO=<chip> <level> <byte>` variable names the chip (for example `VLBPIO=sis 5 70`). Any reboot clears it, and so does `SET VLBPIO=`. On the Holtek and SiS chips, whose settings can't be read, it is one of two ways to show the setting. The other: On the VLB Edition of MR BIOS without a `VLBPIO=` variable, the byte the BIOS wrote at POST: IDETEST takes the level from I13's table and works the byte out as the BIOS's vlbide does, at the BIOS's fixed 33 MHz bus clock (SiS: wait-state byte `77h`, `74h`, `73h`, `72h`, `71h`, `70h` for levels 0–5; Holtek: the clock counts for the level, within the 6560A's or 6560B's ranges). The readout then ends with "The VLB Edition of MR BIOS set level n at POST".

### Probes

The probes are the same code VLBPIO uses: `../common/detect.c`. A system only ever has one VL-bus IDE controller, so the scan stops at the first match; `/NOSTOP` runs the rest anyway. The run order:

1. Probes that read a real chip ID or revision from the chip's own ports (qdi, adi2, via, via496, cmd, add2, umc).
2. The Holtek `3E6h` handshake: a fixed answer pattern, no ID byte.
3. Config-mode sequences on the IDE task-file ports (class I), once the probes above have had a chance to claim the controller.
4. The Opus VIC-X ports, which can alias the 8259 interrupt controller.
5. Weak tests: the Winbond scan, which writes about 500 ports, then the 2015PL register echo, which any latch at those ports could pass. Last, `sis407`, which has no chip ID to go by.

There is no port-decode check for the Adaptec AIC-25VL01 (do ports 35h/B5h answer apart from the PIC masks?): it could only give a hint, and `adi2` identifies the chip itself.

| Run | Name | Class | Chip | Method |
|---|------|-------|------|--------|
| 1 | qdi | R | QD6500 / QD6580 | config register 31h/B1h: ID nibble, and bit 1 must match the base (set = B0h). Bits 2 (bus speed) and 3 (disabled) are decoded for the QD6500 only, as only QD6500.SYS tests them |
| 2 | adi2 | X | Appian ADI/2 = AIC-25VL01, AIC-25PC10 (VL-bus) | ID echo at 0AD4h, 34h, B4h: 30h-3Bh written, ID 38h+ = 25PC10; then reads register 13 (revision) and 1 (config) via base+4/base+8. Base 34h is skipped when 35h only aliases the PIC |
| 3 | via | X | VT83C461 (VL-bus IDE cards such as the Aresys AV150) | As VIA's VESA/IDE DOS DRIVER V1.5: `03h` to `F0B4h` opens the config registers, register `07h` (index `F0B8h`, data `F0BCh`) written with `FFh` must read `03h`, then the old value goes back and `04h` to `F0B4h` closes them. `/V` dumps registers 00h-0Fh. With `/NOSTOP`, `2015pl` then skips B0h/B4h |
| 4 | via496 | X | VT82C496G "Pluto" chipset: the IDE controller is built into the chipset (also on VIA's MIO V2 card) | A8h/A9h index, two `E1h` reads as delay, as VIAIDE.SYS 4.02 (3.12 is the same): register `00h` upper nibble 7h or 9h. Found even when register `71h` bit 0 (IDE enabled) is clear, which VIAIDE.SYS rejects; the Evidence line then says "IDE disabled". `/V` also dumps registers 71h and 90h-9Ah |
| 5 | cmd | X | CMD 0640 on VLB | 178h/17Ch (or 78h/7Ch) index 50h, 5Bh echo |
| 6 | add2 | X | Dataworld ADD2 | 100h–1C0h, unlock 85h, reg 0Ah = 'A' |
| 7 | umc | X | UMC UM8672F | As UM8672.SYS 2.1: `out 108h,5Ah` (unlock), index `D5h` at 108h, read 109h, with a short port-80h delay between the steps (the driver's own delays are much longer); chip ID `A0h` or `A2h`, then `A5h` to 108h locks it. If that fails, the driver's second try: `D5h` to 108h and 109h 511 times, then the same read |
| 8 | holtek | X | HT-6560A, HT-6560B | 3E6h handshake: four rounds of `out 3E6h,0` / `in 3E6h`. 6560B: bits 0–5 not all set on rounds 1–3, all set on round 4 (HTIDE 2.41). 6560A: non-zero on rounds 1–3, zero on round 4 (HTIDE 1.80). After a 6560B match it writes HTIDE 2.41's defaults back (four 3E6h reads, config 3Ch, or 1Ch when `VLBPIO=` says prefetch is off (`PF-`), timing EFh via 1F6h, a 1F7h read) instead of the value it read: writing that back stopped the floppy controller until a power cycle |
| 9 | lion3 | I | Lion3+ | 1F0h/1F1h config window, reg 5 ID. Registers 2 and 3, which the test writes, hold timing values, so the probe reads them first and puts them back |
| 10 | sis | I | SiS VL-IDE | The drivers' own probe and nothing more: the unlock (a read of `1F3h` and four of `1F2h`, back to back), `F3h` written to `1F2h`, one read back; a match reads `D3h`. The `F3h` is a handshake, not a setting: the drivers write the settings after it (see `vlbpio/README.md`). If VLBPIO set the chip since power-on, the probe finishes that sequence with VLBPIO's stored wait-state byte and writes the third and fourth bytes back as the chip reads them, so the setting stays as VLBPIO left it; the same with the byte the VLB Edition of MR BIOS set at POST. With neither, it reads `1F7h` to end the sequence before it puts `1F2h` back, or the chip could take that write as its wait states (seen in 86Box, not confirmed on a card) |
| 11 | opti | I | OPTi 82C611, 82C611A | C0h written to 1F3h must still read back after 3Ch is written to 1F2h (an empty bus can hand back the byte just written). Then the config-mode unlock (two word reads of 1F1h, 03h to 1F2h): 1F3h must read something other than C0h and other than the 03h just written, and C0h again once 83h to 1F2h has left config mode |
| 12 | promise | I | Promise PDC20230C, PDC20630 (the jumper-only PDC20230B isn't tested) | 1F5h/1F2h/3F6h unlock exactly as PROMISE.SYS, with no other I/O in between (the first 1F2h read still shows the bit 7 written, the last reads it clear = C or 20630; a first read with bit 7 clear means the write didn't take, which VLBPIO run straight after IDETEST on a PiC 1288A-125 once took for a PDC20230C); 1F4h bit 3 set in config mode enables the 1F8h/1F9h pair outside it, and 1F8h reads back the index (20630); else 1F2h 55h cleared by three reads (B) |
| 13 | vic | X | Opus VIC-X (Op VIC1, Op VIC3) | As VICMAIN.BIN 3.00 and VIC3_BLK.SYS 3.01: index port `26h`, `2Ah`, `2Eh` or `34h`, data at index + 1, card number n = 0-7. Unless register `0Fh` already reads `09h` (open), `50h + n` then `58h + n` to the index port unlock it. Match: register `0Fh` AND `F8h` = `08h` and read-only, register `01h` read/write (put back). Those ports alias the master 8259 on many boards, so each access runs with interrupts off and the PIC masked, and the PIC is initialised again afterwards, as the drivers do |
| 14 | winbond | X | Winbond W83759(A)F | WBIDE's scan: bases 4B0h, 5B0h … FFB0h, then 430h … FF30h; 63h-60h written at base+0 must read back at base+0Ch; register 87h = revision, 80h bit 7 set. With `/V` it first reads registers 81h, 83h and 85h at 130h and 1B0h, the W83759A config ports Linux pata_legacy uses (index port+1, data port+2; only the index is written), to show whether anything answers there. Register 80h bit 7 is the W83759A's ADV strap: set = W83759A mode (software timing), clear = the W83759A strapped into W83759 mode (jumper timing; WBIDE leaves its timing alone), reported as "W83759A (W83759 mode)". The plain W83759F has none of these registers (W83759A data sheet) and isn't found: Bus Latency guesses its jumpers from the data-port time instead |
| 15 | 2015pl | X | ATronics 2015PL / DTC 803 on VLB | E0h/E4h register echo, then the alternate B0h/B4h pair (skipped if a QDI ID is at B1h, since B0h is a QDI timing register, or if the Winbond probe answered at 4B0h, 8B0h or CB0h, which B0h aliases on a 10-bit ISA decode) |
| 16 | sis407 | X | SiS 85C407, sold as the Micronics MIC491 (onboard, with the SiS 85C461/471 chipset = Micronics MIC471/472) | The chip has no ID register, so the probe goes by its surroundings, as the Micronics GJX30G BIOS uses them. First the chipset: registers 50h–5Ah behind index 22h / data 23h, read only; they must not all read FFh or all the same. Then the 85C407's setup window: `out 9Ch,7Fh`, read 102h–106h, `out 9Ch,FFh`; a match needs 104h to hold one of the BIOS's IDE speed values (69h Normal, 67h Medium, 63h Fast). The BIOS only writes that window, so whether it reads back isn't known: until a run on the board shows it, expect "not found" with a hint under `/V`. The chipset step alone proves little: other chipsets use 22h/23h, and a SiS board can carry a different IDE controller |

Classes:

- **R**: read-only.
- **I**: vendor "config mode" sequences on the standard IDE ports. They're skipped when no IDE task file responds at 1F0h.
- **X**: writes to I/O ports another ISA card might use. They run by default; `/SAFE` leaves them out.

Chip notes:

- **Holtek HT-6560B:** its timing can't be read and its probe has to write one. VLBPIO leaves the timing byte and the prefetch it set in its `VLBPIO=` variable, and the probe writes those back, so an IDETEST run after VLBPIO tests VLBPIO's setting and reports it as the timing. Without a VLBPIO run since power-on it writes the VLB Edition's byte on that BIOS (see the timing readout), and HTIDE's default (the slowest) on any other; the Evidence line says which. **Don't run IDETEST or VLBPIO with HTIDE.SYS loaded:** that driver can leave the chip switched to the secondary channel between disk calls, and then nothing answers at `1F0h`.
- **SiS:** the probe writes only the `F3h` handshake, as the drivers do, then ends the sequence with a read of `1F7h`, to leave the setting alone. The setting itself can't be read; VLBPIO's level comes from the `VLBPIO=` variable.
- **Promise:** `IDETEST /ATAINFO /DETECT:promise /V` runs only the Promise probe and prints every raw value: the task-file registers `1F2h`–`1F5h` and `1F7h` before the probe, each `1F2h` read during the unlock and whether bit 7 ended up clear, `1F3h` (master speed in bits 0–2, slave in bits 3–5) and `1F4h` in config mode, then the `1F8h` index readback that marks a 20630, and the registers after they are restored. The probe only writes `1F4h` bit 3 (in config mode, set and then cleared again, as PROMISE.SYS does) and the `1F8h` index; it never writes a timing register. It does the unlock reads back to back, as the driver does (it has only `jmp $+2` between them): a VL-bus chip sees every I/O cycle, so any other I/O there can break the sequence. The SiS unlock does the same. The 20630 and 20230B checks come from Petr Soucek's pages (ryston.cz/petr/vlb) and haven't been tested on hardware yet.
- **Not detected:** GoldStar, UMC UM82C871F, UMC UM82C418 / UM85C418F, the plain Winbond W83759F and the other jumper-set cards: they have nothing that reads back (see CHIP-ID.md). `/CSV` lists them to pick by hand.
- **SiS 85C407** (onboard, sold as the Micronics MIC491): an ISA bus buffer and peripheral controller that only buffers the IDE signals, not a dedicated IDE controller, with no ID to read. The `sis407` probe looks for its companion SiS chipset and its setup window instead; it is untested. Its BIOS has no ID check to copy, only a test for a second IDE controller at 1F0h.
- The `winbond` probe writes to about 500 I/O addresses (every `x30h` and `xB0h` from `430h` to `FFB0h`), as WBIDE does. The `cmd` probe writes `BDh` to register `5Bh` and reads it back, as the driver does; the driver then writes `00h`, IDETEST puts back the old value instead. The `vic` probe writes to ports `26h`, `2Ah`, `2Eh` and `34h` (and the next port up); on boards that decode only A0 at `20h`-`3Fh` these reach the master 8259, so the probe masks it, then sets it up again (ICW1-ICW4 as the BIOS does: vector 08h, cascade on IRQ 2) and puts back the mask. `/SAFE` leaves all three out.
- The 2015PL VL-bus probe uses register index 01h. The driver's exact index for its echo test isn't confirmed.

## Buffered reads, Bus Latency, Seek Tests

Read-only tests on the drive under test (`/P`), straight on the IDE ports, before anything is written. IDETEST first reads the drive's IDENTIFY again quietly, for the figures it needs (model, size, block mode, 32-bit). `/NODRIVE` skips the first two.

- **Buffered reads:** READ SECTORS from sector 0 for 1, 8 and 64 sectors, 17 times each. The first read of each size fetches the sectors from the media and is shown apart; the other 16 are answered from the drive's buffer, so they show the command and transfer time without the media: KB/s, ms per command, the first read and the best time. On hard disks a size bigger than the drive's reported buffer (IDENTIFY word 21) is skipped; flash devices report a token size and are always read. If multiple mode is on (word 59), one more line uses READ MULTIPLE with the current block size. Transfers are 32-bit when the 32-bit test found them working, with LBA or CHS addressing as the drive has it.
- **Bus Latency:**
  - **16bit xfer: the transfer time alone.** IDENTIFY has no field for the PIO mode in use. With PIO the host generates the timing, and SET FEATURES only tells the drive a mode, which it doesn't report back. So IDETEST measures the transfer: sector 0 is read 32 times with READ SECTORS. After the first read it comes from the drive's buffer, so only the host side is timed: the 256 `in` instructions of `rep insw`, with interrupts off, using the timer. The line gives the fastest time per 16-bit word and the KB/s that comes to. It doesn't name a PIO mode: that is judged from whole read commands, in the summary's Estimate line.
  - **32bit xfer** repeats the test with `rep insd`. A **Comparison** line follows, for example "32-bit dword reads are +15% faster than two 16-bit words". A small gain like that usually means the card splits each 32-bit read into two 16-bit cycles, and the gain comes only from fewer CPU instructions. If 32-bit reads only move 16 bits each, the drive is left holding half the sector; IDETEST reads out the rest and reports 32-bit as not supported. If the 32-bit data differs from the 16-bit data, it says so. `/NO32` skips it.
  - **16bit write** and **32bit write** time the other direction the same way, with WRITE BUFFER (E8h): sector 0's data goes into the drive's sector buffer 32 times, and nothing reaches the media, so it costs no wear. Each line gives the fastest time per word or dword. The 32-bit write runs only when 32-bit reads worked. It is then read back with READ BUFFER (E4h) and compared. If each 32-bit write moved only 16 bits, or the buffer got different data, the line says so. WRITE BUFFER is optional before ATA-4, and a drive that refuses it gets "not tested". 86Box's emulated disk refuses it.
  - If Winbond W83759F was picked from the `/CSV` list and the 16bit xfer time is 550 ns or more, IDETEST gives the nearest W83759F jumper setting (MD1/MD0 mode and the over-33 MHz SP1 strap, from the W83759A data sheet's Table 7). It takes the word time in bus clocks after about 200 ns of bus and CPU time, a guess from timing, not a reading. The 200 ns comes from Douglar's Am5x86-133 board, where a W83759A on its mode-0 straps (31 clocks, 930 ns) took 1129 ns per word. Below 550 ns no guess is made, because the word time no longer follows the clocks: a VT83C461 took 416 ns at 8 clocks and 442 ns at 13.
  - The data-port result is what the controller's current timing for that drive, the bus and the CPU deliver together. The CPU's own time for each `in` is included, so a slow CPU makes it read low. It's the figure a timing switch changes, and it caps the read speed.
  - **Reg read:** 2000 reads each of the status register (`1F7h`), the alternate status register (`3F6h`) and, for comparison, motherboard port `61h`, in ns per read. One read is one I/O cycle through the controller, at its timing setting, with no work for the drive.
  - **ATA cmd:** 200 CHECK POWER MODE commands (`E5h`: no data, no media access, nothing changed), average and best time in µs. This adds the drive's own response time, and includes five register accesses.
  - Neither figure gives the bus clock directly: an I/O cycle is a number of bus clocks that the controller's timing registers set.
- **Seek Tests** (one sector per read; `/NOSEEK` skips it). The raw test (`/RAW`, `/BLANK`) reads the tested drive directly on its ports with READ SECTORS, polled, as its passes do, so the BIOS and any option ROM aren't in the time. The file test goes through INT 13h on the BIOS drive (`/U`); there, if INT 13h runs from an option ROM that isn't shadowed (an XTIDE Universal BIOS in ROM, say), a note says the times include that.
  - **Random:** 200 reads of one sector each, at random places over the whole drive (raw) or the whole BIOS geometry (file). On a disk each is a seek plus the rotational wait. On flash nothing moves, so the time is the command alone.
  - **Buffered:** 20 re-reads of one sector. On a disk without a drive cache, this takes about one revolution.

If the drive under test doesn't answer IDENTIFY, or the run is under Windows, a note says the tests on the ports were skipped and why.

## Read/Write Tests

The section starts with a `Test:` line (file or raw, and where), then, for the raw test, the addressing, the test area and the warning, then `Passes:` with the number of read passes and the seed.

The test area is written once, then read back and checked several times. Each step gets one line with a progress bar: first the write, then one bar per read pass. The speed so far is shown after the bar while it runs. When a step ends, its bar is redrawn full with the final speed after it, a read pass's bar with `* Validated *` (or `* VERIFY FAILED *`) inside it, and the line stays on screen. The `/LOG` file gets one plain line per step instead, with `KB/s` lined up. Example, as it looks on a DOS screen (`█` and `░` are the CP437 block characters):

```
Write     [██████████████████████████████████████████████] Write   3287 KB/s
Read 1/5  [███████████████ * Validated * ████████████████] Read    4669 KB/s
Read 2/5  [███████████████ * Validated * ████████████████] Read    4690 KB/s
Read 3/5  [██████████████████████████████░░░░░░░░░░░░░░░░] Read    4618 KB/s
```

A read pass that finds differences prints the number of bad 32-bit words and the first bad offset under its bar (the raw test also prints the sector, and the word written and read). Because the data is written only once, the read passes tell where the fault is: the same wrong words in every pass mean the data was written wrong (or is wrong on the media); wrong words that change from pass to pass mean the reads are at fault. IDETEST says which.

Only the disk I/O is timed. Checking the data happens outside the timed part, so it doesn't lower the KB/s figures; it only makes the test take longer.

The raw test (`/RAW`, `/BLANK`):

1. **Finds a test area** on the IDE device (`/P`), reading only:
   - **Unpartitioned space** after the end of the last partition, 63 sectors clear of it and 64 clear of the end of the disk. Track 0 is never used. The disk is left alone if its partition table holds an overlay or GPT entry (types `54h`, `55h`, `EEh`, `EFh`), has a partition that doesn't fit the drive, or if sector 0 is the boot sector of a volume without a partition table.
   - **Sector 0 is read four times** first. If the copies differ, the controller is corrupting data and nothing is written.
   - **A disk with no partitions** (sector 0 has no `55AAh`, or its table is empty) is only used with `/BLANK`, and then counts as unused from sector 63 on. Without `55AAh`, sector 0 must also be all zeros: a drive that has stopped answering, or a controller reading junk, can return the same wrong bytes on every read, so any other content stops the test even with `/BLANK`.
   - **The drive must have answered IDENTIFY in the Drives report** of the same run. If it didn't, nothing is written, even if it answers when the raw test asks again.
   - **Free clusters**, if that space is smaller than the size asked for: the largest run of free clusters in a FAT16 partition (primary or logical). IDETEST flushes DOS's buffers, reads the boot sector and both FATs, and uses the far end of the run, at least 1 MB (or half the run) from its start. It never writes the FAT or a directory, so DOS still sees the clusters as free. Not used when SMARTDRV is loaded, when the output is redirected to a file, or when the two FAT copies differ. FAT12 and FAT32 volumes aren't used.
   - If neither gives room, nothing is written (exit code 4). Without `/RAW` IDETEST runs the file test.
   - **Warning and go-ahead:** before anything is written, IDETEST names the sectors and says what it is assuming and what is lost if that is wrong: for unpartitioned space, that the partition table covers everything on the disk; for free clusters, that the FAT on the disk is sound and up to date; for a disk without partitions, that it holds nothing in a form DOS doesn't know. It then asks `Write to this area? (Y/N)`. `/Y` skips the warning and the question, for batch runs; the Test area line still names the sectors. With any write test, a controller whose timing is wrong can also put data in the wrong sector, anywhere on the disk, so keep a backup of anything that matters. If input isn't the keyboard and `/Y` isn't given, nothing is written.
   - **A big drive behind a small BIOS:** the area after the last partition is taken from the partition table, not from what the BIOS can reach. On a 4 GB drive partitioned under a 528 MB BIOS, the 3.5 GB beyond the last partition counts as unpartitioned, and the test area is its first megabytes. The warning shows the sector range, so this is visible before the go-ahead.
2. **Block mode:** when the drive has multiple mode (IDENTIFY word 47 above 1), the passes use WRITE MULTIPLE / READ MULTIPLE (`C5h`/`C4h`, one DRQ and Status read per block) with the drive's largest block: the largest power of two up to its maximum, at most 64 (one command). Otherwise, or with `/SINGLE`, WRITE SECTORS / READ SECTORS (`30h`/`20h`, one per sector). The line `Block mode:` says which, and how many sectors per block.
   - **The drive's own setting is put back after each pass**, before IDETEST writes its log or the screen through DOS again, and on Ctrl-C: the size from word 59, or multiple mode off. A driver that set 16 sectors per block and found 64 would move the wrong amount of data per interrupt. If the drive refuses to go back to a size a driver may use, IDETEST stops with a warning to reset the machine; if it only refuses to turn multiple mode off, it says so (READ/WRITE SECTORS still work).
   - **Setting not reported** (word 59 bit 8 clear): READ/WRITE SECTORS, as it couldn't be put back.
   - **SET MULTIPLE refused:** the drive's own setting, or READ/WRITE SECTORS if it has none.
   - **Multiword DMA on a Promise PDC20630 (`/DMA:ON`):** with `/DMA:ON`, when the probes found a PDC20630 and the device is on the primary channel, the passes use READ DMA / WRITE DMA (`C8h`/`CAh`) instead, as PROMISE.SYS 3.3 does it. The `DMA:` line says which mode and timing, or why it is PIO. The DMA runs only between the drive and the chip: the data still crosses the VL bus by PIO from `1F0h`, one sector each time the chip's register 7 (index `1F8h`, data `1F9h`) says it is ready (bit 1 a sector to read, bit 0 room for one to write, bit 4 done or error). After the last sector it doesn't touch the drive while the chip may still be moving that sector to it. As PROMISE.SYS does, it waits for the BIOS's IRQ 14 flag (40:8Eh), writes `00h` to `1F7h` for the chip, and only then reads the status. When a command brings no interrupt within a second, it reads the status anyway, and a line after the passes counts those commands. That PIO is 32-bit when the data-port test found 32-bit working, as PROMISE.SYS does it.
     - **Needs:** the drive lists multiword DMA mode 0 or 1 (IDENTIFY words 49, 53 and 63). It is set to mode 1 if it lists it, else mode 0, with SET FEATURES `03h`. PROMISE.SYS never sets mode 2, and its tables have no timing for it.
     - **Timing:** PROMISE.SYS's DMA level from word 65 (the drive's minimum multiword DMA cycle: 120 ns or less is level 7, one level less per 20 ns, over 240 ns level 0) and its table for the bus clock (up to 27 MHz, 36, 45, faster). The word goes to the chip's registers `2n`/`2n+1` for drive n. With no bus clock measured, the table for the fastest bus: the most clocks, the slowest timing.
     - The `Block mode:` line still describes the drive's multiple mode, which the DMA commands don't use. The CSV's `test` column is `raw-mwdma0` or `raw-mwdma1`, and `transfer_bits` is the PIO width that carries the data.
     - Without `/DMA:ON` (or with `/DMA:OFF`) the test runs by PIO, and there is no `DMA:` line.
3. **Write, once**, in 32 KB commands (64 sectors) on the ports (LBA when the drive has it, otherwise CHS in the drive's current geometry; 32-bit transfers when they work). On a drive with 48-bit LBA (word 83 bit 10) the raw test takes the drive's size from words 100-103 and uses the EXT commands (`24h`, `34h`, `29h`, `39h`) for any command that reaches past sector 268,435,454; below that it sends the 28-bit ones, and the Addressing line shows "LBA48". Each sector's data is an xorshift32 sequence seeded from **its own sector number** and the test's seed, so a sector written to the wrong address is caught, not only wrong bits.
4. **Read passes** (default 5): the whole area is read in the same block mode and every 32-bit word compared with the pattern. The first difference is printed with its sector, offset, and the word written and read.
5. **After the passes:** FLUSH CACHE. The area's old contents are not put back: it is unused space, and it keeps the test pattern. For free clusters that means data of deleted files there can no longer be undeleted. No TRIM is sent: TRIM (DATA SET MANAGEMENT, `06h`) is a DMA-protocol command, and IDETEST doesn't send it.

   Ctrl-C stops between commands.

The file test, the default:

1. **Checks** that the drive has room for the file plus 64 KB, and warns if SMARTDRV is loaded (its read cache would be measured instead of the disk).
2. **Write, once:** creates `X:\IDETEST.TMP` and fills it with a pseudo-random sequence (xorshift32) from the seed, 32 KB per DOS call. It then commits the file (INT 21h `68h`) and closes it.
3. **Read passes:** reads the file back and compares every 32-bit word with the same sequence regenerated from the seed. It counts mismatched words and reports the offset of the first one. The file is deleted after the last pass.

### Security freeze

Before the write test, in both the raw and the file test, IDETEST sends SECURITY FREEZE LOCK (`F5h`) to the drive under test. A frozen drive rejects every security command until it is powered off or reset, so a write command garbled on its way into SECURITY SET PASSWORD (`F1h`), with test data taken as the password, can't lock the drive at the next power-on. This happened to a CF card in these tests.

- **Only on drives with the security feature set** (IDENTIFY word 128 bit 0, or word 82 bit 1). Before ATA-3 the command codes `F0h`–`FFh` belonged to the drive's maker, so older drives get nothing.
- **The `Security:` line** says what happened: frozen, already frozen (some BIOSes do it at boot, or an earlier IDETEST run did since the last power-off), LOCKED (the drive will reject the tests), or the freeze failed.
- **`/NOFREEZE`** leaves it out. The freeze ends at the next power-off or hardware reset (the reset button); a soft reset doesn't clear it.

## Summary and CSV

The run ends with a summary of its figures:

```
Summary:
  Reg reads:  608922 per second (1642 ns each)
  ATA cmds:   34396 per second (29.1 us each)
  Seeks:      min 0.33  max 0.45  avg 0.37  median 0.38 ms
  Write:      min 1272  max 5262  avg 4904  median 5256 KB/s
  Read:       min 5392  max 5760  avg 5740  median 5757 KB/s
  Estimate:   PIO 2 (based on median read)
```

- **Reg reads** and **ATA cmds** come from Bus Latency.
- **Seeks** is from the 200 random reads; "not measured" with `/NOSEEK` or when the BIOS drive couldn't be read.
- **Write** and **Read** are taken per 32 KB transfer: the minimum, maximum and median are of single transfers, the average is the whole test's. With more than 1024 transfers, every n-th one is kept.
- **The BIOS tick count went back …:** IDETEST's clock is the BIOS tick count at 40:6Ch plus the timer's count within the tick. Should something set that tick count back during the run, IDETEST's clock doesn't follow: the time while it is set back counts as none, and this line says how often and by how much. On the board, a Maxtor 7270 AV's file test once lost about 0.45 s while the file was closed, which put the write average above the fastest transfer.
- **Estimate** is the PIO mode the read speed points to, by these ranges, always judged from the test's median read (through DOS in the file test). The buffered READ SECTORS and READ MULTIPLE lines aren't used:

  | Read speed | Estimate | CSV |
  |---|---|---|
  | below 1536 KB/s (1.5 MB/s) | slower than PIO 0 | -1 |
  | 1536 – 2560 KB/s (1.5 – 2.5 MB/s) | PIO 0 | 0 |
  | 2560 – 4096 KB/s (2.5 – 4.0 MB/s) | PIO 1 | 1 |
  | 4096 – 6144 KB/s (4.0 – 6.0 MB/s) | PIO 2 | 2 |
  | 6144 – 8192 KB/s (6.0 – 8.0 MB/s) | PIO 3 | 3 |
  | 8192 – 20480 KB/s (8.0 – 20.0 MB/s) | PIO 4 | 4 |
  | 20480 KB/s or more | faster than PIO 4 | 5 |

  The block size makes no difference to the ranges.

`/CSV:file` appends one row per run (with a header line when the file is new). The columns:

| Column | What it holds |
|---|---|
| `date`, `time` | When the run ended |
| `controller` | The chip the probes found (with ", VLBPIO level n" when VLBPIO set it, else ", BIOS level n" when the VLB Edition BIOS set it), what you picked from the list, or your own text from `/CONTROLLER` |
| `active_ns`, `recovery_ns` | The controller's active and recovery times in ns: always ns, never clocks |
| `timing_source` | Where those came from: `read` (the chip's registers at the measured bus clock), `given` (`/AT`, `/RT`), `estimated` (from `data_port_ns`, see below) |
| `model`, `firmware`, `media` | From IDENTIFY |
| `serial_hash` | A 24-bit hash of the drive's serial number in upper case (32-bit FNV-1a, xor-folded), six hex digits: rows from the same drive match without the serial in the file |
| `test`, `addressing`, `transfer_bits`, `size_kb` | File or raw test, CHS or LBA, 16 or 32-bit (8 on an XT-IDE card), test size |
| `sectors_per_block` | Raw test: sectors per DRQ block in the passes, 1 for READ/WRITE SECTORS. Empty for the file test |
| `ata_command_ms` | One CHECK POWER MODE command, in ms |
| `data_port_ns` | The data port's time per 16-bit word |
| `pio_looks_like` | 0–4; 5 = faster than PIO 4; -1 = slower than PIO 0 |
| `seek_rnd_*_ms`, `write_*_kbs`, `read_*_kbs` | Min, max, avg and median of the random reads (one sector each), writes and reads |
| `bad_dwords`, `result` | Bad dwords, and OK, ERRORS or FAILED |
| `idetest_build` | The IDETEST build that wrote the row, yymmdd.hhmm, as in its banner and `/LOG` header. The test PC's clock can be wrong, so this, not `date`, tells which build a row came from |
| `data_port32_ns` | The data port's time per 32-bit dword read. Empty when 32-bit wasn't tested or didn't work |
| `write_port_ns`, `write_port32_ns` | The data port's time per 16-bit word and per 32-bit dword written, by WRITE BUFFER. Empty when the drive refuses WRITE BUFFER, or 32-bit writes weren't tested or didn't work |

Figures that weren't measured are left empty. IDETEST appends its row to whatever file is named, and writes the header line only into an empty file, so a file started by an older IDETEST can mix column sets. `tools/logs2csv.pl` rebuilds the rows of `/LOG` files in the current columns.

With `/CSV`, when no controller was detected and input is the keyboard, IDETEST asks which card it is in the VLB IDE controllers section, before the tests. Every question takes one key, and the Space bar skips it. The list holds the cards no probe can find, alphabetically, numbered 1–9 down the left column and A on down the right: Chaintech CT9000, Discrete logic (no chip), DTC 805, GoldStar GM82C711 and GM82C712, ISA IDE card, Mach Speed GTK6189, PiC 1288A-125, Promise PDC20230B, QDI Vision 5500, Tans TS8310 and TS8310A, UMC UM82C871F and UM85C418F, Winbond W83759F, XT IDE card, and last Other, which asks for a name:

```
  Select a controller from this list for logging purposes:
  1 - Chaintech CT9000          A - QDI Vision 5500
  2 - Discrete logic (no chip)  B - Tans TS8310
  3 - DTC 805                   C - Tans TS8310A
  4 - GoldStar GM82C711         D - UMC UM82C871F
  5 - GoldStar GM82C712         E - UMC UM85C418F
  6 - ISA IDE card              F - Winbond W83759F
  7 - Mach Speed GTK6189        G - XT IDE card
  8 - PiC 1288A-125             H - PCI, ISA, or unknown
  9 - Promise PDC20230B
  *** Space Bar to Skip ***
```

- **A jumper-set card** then gets its jumper questions, each picked with one key (the Space bar skips). A card with a bus-speed jumper is first asked how it is set (33 MHz or slower, or the 40 or 50 MHz position), then about its timing jumpers. DTC 805: the bus speed (W5), drawn as a jumper picture, then setting 0–F (W4 W1 W2 W3 as a 4-bit number, W4 the high bit, pins 1&2 = 1), drawn as W1–W4 jumpers lying flat, slowest first, in two blocks of eight, each with its 33 and 50 MHz speed in KB/s. 0, D and E aren't in the card's list; their speeds are marked `*`, estimated (see CHIP-LIST.md). PiC 1288A-125: IORDY on or off (JP10) and the VL-bus speed (JP2), together in one picture, then speed 0–3 (JP3 and JP12, 0 the fastest; 1 or 3 on a card without JP12). Winbond W83759F: IORDY on or off (JP4), then the bus speed (JP1-3, the chip's SP1 strap, the "over 33 MHz" strap of the W83759A data sheet) and the cycle time, 600, 500, 400 or 240 ns (JP1-4 and JP1-5), drawn together as one row of upright jumpers, 0-3 at 33 MHz and 4-7 at 50; the Bus Latency jumper guess then keeps to the SP1 answered. Chaintech CT9000: the VL-bus speed (JP2) and Mode 0–3 (JP3 and JP4: 600, 500, 383 and 240 ns), drawn together as one block of jumpers lying flat, 0–3 at 33 MHz and 4–7 at 50, then IORDY on or off (JP6), drawn by itself; the mode is logged with the time, for example `speed Mode 3 (240ns)`. GoldStar GM82C711 and GM82C712: setting 7–0 (JP2 JP3 JP4 as a 3-bit number, JP2 the high bit, pins 1&2 = 1), drawn as jumpers lying flat, JP4 on top and JP2 at the bottom as on the card, slowest (7) first. Promise PDC20230B: 0, 1 or 2, drawn as jumper pictures, or the undefined fourth jumper state. UMC UM82C871F: JPC 0–F, then JPR 0–F, for the drive under test, each drawn as jumper pictures slowest first with its active time (ACT, JPC + 3) or recovery time (REC, JPR + 4) in bus clocks, as the card's chart gives them; logged as, for example, `JPC 0 (3T)`. UMC UM85C418F: JP1 setting 0–7, drawn as jumper pictures with each one's active / cycle time (0 and 1 are both 18T/37T). The answers are added to the controller column, which then reads, for example, `DTC 805, Configured for VLB <= 33 MHz, setting F`. A bus-speed jumper is logged as `Configured for VLB <= 33 MHz` or `Configured for VLB > 33 MHz` on every card.
- **Any other choice** (QDI Vision 5500, Tans, Mach Speed, ISA IDE card, XT IDE card, Discrete logic): one short note, typed as text (up to 31 characters), added to the controller column after a comma.
- **PCI, ISA, or unknown:** its name instead, typed as text (Enter keeps "PCI, ISA, or unknown").
- **The bus:** for "PCI, ISA, or unknown" and "ISA IDE card" IDETEST then guesses the bus and its clock from the ATA status register (`common/busclk.c`), and adds it to the column: `ISA about 8.3 MHz, registers 1280 ns` or `VLB or PCI about 33 MHz, registers 450 ns`.
  - An I/O cycle starts on a bus clock edge, so a loop that reads the register always takes a whole number of bus clocks. IDETEST times it with 56 slightly different delays and finds the clock all the times are multiples of. Wait states don't matter.
  - Memory refresh can make the clock look a few per cent slow. If no clock shows, it only says `as slow as ISA` (700 ns a read or more) or `faster than ISA`.
  - On a real PC it gave 5.5 and 11.1 MHz for an ISA bus at a sixth and a third of 33.3 MHz, and 33 MHz for a VL-bus card.

Times aren't asked for. When the chip's timing can't be read and `/AT` and `/RT` aren't given, the row gets the estimate, and `timing_source` says `estimated`. With `/LOG`, the answer goes into the log as the `Chip:` line.

**The estimate.** The data port's time per word, less about 200 ns of bus and CPU time, is taken as the cycle (at least 120 ns), split into active and recovery the way the ATA PIO mode with the nearest cycle splits it (600/165, 383/125, 240/100, 180/80, 120/70 ns). The 200 ns is from Douglar's Am5x86-133 board: a W83759A on a known 930 ns cycle took 1129 ns per word there. Below about 550 ns per word the bus and CPU set the time, not the card, so the estimate is rough; and on some chips the data-port time doesn't follow the setting at all (the 2015PL's runs all measured 1188 ns at very different read speeds). `timing_source` says when a time is an estimate.

`/CONTROLLER`, `/AT:ns` and `/RT:ns` give them on the command line instead, for batch files, and nothing is asked.

## Timing

The 8253/8254 timer channel 0 is switched from mode 3 to mode 2 for the tests (and for the ROM read times in the BIOS section). It keeps the same 18.2 Hz tick, so DOS time is unaffected. In mode 2 the latched count and the BIOS tick count combine into a timestamp with 0.84 µs resolution. Mode 3 is put back at the end, on Ctrl-C, and on errors.

Only the I/O is timed: the port transfers of the raw test, or the DOS read, write and commit calls in the file test. Generating and checking the data is CPU work and isn't counted, so a slow CPU doesn't lower the KB/s figures, but it does make the test take longer.

The random read times include the rotational wait and the transfer of one sector. In the file test they also include the BIOS or driver overhead (which is what a VLB driver changes), and the random places are spread over the BIOS geometry, so on a drive bigger than the BIOS can reach they cover only the part it reaches. In the raw test they cover the whole drive (up to 2 TB) and leave the BIOS out. SSDs and CF cards give short, even times.

## Caveats

- Run it from a clean DOS boot: no EMM386, no Windows, no SMARTDRV or other write-behind cache.
- The class I and X probe sequences come from disassembly; not all have been tested on real hardware. Several probes write to chip configuration registers. The probes restore what they can, but power off and on again if the disk behaves oddly afterwards.
- Raw test: the test area keeps the test pattern afterwards. It lies outside every file, so nothing in use is lost, but deleted-file data in free clusters used for the test is gone.
- File test: Ctrl-C deletes the test file and restores the timer. A crash or reset would leave `IDETEST.TMP` behind.
- The file test's random read test uses BIOS drive 80h whatever drive letter is tested. Use `/U:81` for a second physical drive.
- The tests on the ports talk to the IDE ports directly, at whatever timing the controller was last set to. On controllers whose driver reprograms the timing on every drive switch, that is the timing of the last drive the driver used.
- `/P` and `/U` are separate because BIOS drive numbers don't always map to the same IDE device: with no primary slave, 81h is usually the secondary master.
- The Drives section printed correct data from a Kingston SSD on most cards; on the ADI/2 (dirty contacts) and the CMD640 card the IDENTIFY data was corrupt.

## Licence

Written in 2026 by Douglar. To the extent possible under law, the author
has dedicated all copyright and related rights in this document to the
public domain worldwide, under CC0 1.0
(https://creativecommons.org/publicdomain/zero/1.0/). It is distributed
without any warranty.
