# VICMAIN.BIN: Opus VIC-X boot-time driver 3.00

Offsets are file offsets in VICMAIN.BIN (origin 0; SWPART loads it at
`07C0:0000`). Disassembly: `disasm/VICMAIN.BIN.raw.lst`.

## How it loads

- **SWPART.BIN** is the MBR boot code (the partition table stays in the
  same sector). It reads 18 sectors from cylinder 0, head 0, sector 2 of
  drive 80h to `0000:7C00`. If `OPUSVIC` is at `7C03h` it far-calls
  `07C0:0000`. It then waits 5Ah timer ticks (about 5 s) for CTRL, which
  boots drive A:; otherwise it boots the active partition.
- **VICMAIN** starts with `JMP 0DC4h`, then `OPUSVIC`, 0, then a setup
  header the installer fills: word `10h` = option bits (bit 1: leave the
  timing alone; bits 7-10: one per drive), word `14h` = bus-speed class.
- It takes its memory from the top of conventional memory (`40:13h`),
  hooks INT 13h, and warns if the card's own VIC-BIOS is enabled.

## The VIC registers

- **Ports:** index port, data port at index + 1. Tried in order: `26h`,
  `2Ah`, `2Eh`, `34h` (table `16FAh`), each with a card number n = 0-7.
- **PIC:** every access (`1C92h`/`1C9Ah`) runs with interrupts off and the
  master 8259 masked (`21h` = FFh), and afterwards re-initialises the 8259
  (ICW1 11h, ICW2 08h, ICW3 04h, ICW4 01h) and puts the old mask back. Ports
  20h-3Fh alias the master PIC on boards that decode only A0 there, so these
  index and data writes can land in the PIC; the driver repairs it each time.
- **Read** `1C74h`: index to the port, value from port + 1.
  **Write** `1C81h`: index to the port, value to port + 1.

## Detection (`1C15h`-`1C67h`, `148Eh`-`1516h`)

For each port and card number n:

1. Already open: register `0Fh` = `09h`, register `01h` has equal nibbles,
   and register `02h` bits 7-5 = n. Then it is used as found.
2. Otherwise write `50h | n`, then `58h | n`, to the index port (the
   unlock).
3. Then all of these must hold: register `0Fh` AND `F8h` = `08h`;
   register `0Fh` still `08h`-`0Fh` after writing `FFh` to it (read-only);
   register `01h` reads back `FFh` and then `00h` after writing those
   (read/write); the old `01h` is put back.
4. `1517h`: register `00h` bit 0 set and register `01h` = `FFh` marks the
   chip at `1F0h` (bit 15 of the chip's entry at `1E6Ch`; `1218h` looks for
   that bit for channel 0). `1249h` keeps register `01h` AND `F0h` as the low
   byte of the IDE base (`[12h]`, with DH = 1): `F0h` = `1F0h`, `70h` =
   `170h`. So bit 0 of `00h` is probably the IDE port's enable.
5. Register `0Fh` is kept at `8Eh`. `199Fh` then writes register `00h` =
   `87h` and register `0Ah` = `11h` (meaning not traced).

The IDE channels checked are `1F0h` and `170h` (table `16FEh`: `F0h`,
`70h`, then more base low bytes not used here). "No VIC found" (`0EDFh`)
when nothing answers.

## Bus clock (`1A3Eh`-`1BEDh`)

It writes a routine at `1FFBh`: 1,000 × `IN AL,DX; IN AL,DX` (2,000 reads
of `1F7h`, the IDE status port), timed by PIT channel 2. It times the reads
with registers `04h` and `08h` = `FFh`, then `FBh`. The difference is 4
clocks × 2,000 reads, so ax = 954,480 ÷ ticks = bus clock in 10 kHz units
(3300 = 33 MHz). 40 measurements, outliers over 20h ticks dropped.

| Class | Up to (MHz) | Class | Up to (MHz) |
|---|---|---|---|
| 0 | 4.5 | 7 | 22.5 |
| 1 | 5.5 | 8 | 27.5 (25 MHz) |
| 2 | 7 | 9 | 36.3 (33 MHz) |
| 3 | 9 | 10 | 44 (40 MHz) |
| 4 | 11 | 11 | 56 (50 MHz) |
| 5 | 14 | 12 | 71 |
| 6 | 18 | 13 | above 71 |

The class goes to word `14h`. If it differs from the one saved at setup,
the driver prints "The System frequency has been changed since the last
setup".

## Drive class (`11CCh`)

From the drive's IDENTIFY: the PIO mode in word 51 bits 15-8 (0-3; 4 or
more counts as 0), raised to 3 when word 53 bit 1 is set and word 64 bit 0
(PIO 3) is set. Kept ×2 in the low byte of the drive's word at `56h`.

## Timing (`180Bh`-`18EFh`)

A word from the table at `170Eh`: row = bus class (8 bytes a row, 14 rows,
`170Eh`-`177Dh`), column = PIO mode 0-3.

- High byte to registers `04h` and `05h`, low byte to registers `08h` and
  `09h`.
- When setup saved a value for this drive, register `04h` gets it, and
  register `05h` the slower of it and the table's (nibble sums compared,
  the saved one scaled × 1.5 by `177Eh`/`18F0h`). So `04h` times reads and
  `05h` writes, with slower writes for safety: ECS's driver for the ProChip
  PR4030, the same registers, sets `04h` from its IOR# options and `05h`
  from its IOW# ones.
- The values before are saved (`17DEh`: `04h`, `05h`, `08h`, `09h` to
  `5Eh`-`61h` for each drive).

| Class | PIO 0-2 | PIO 3 |
|---|---|---|
| 0, 1 | `2222` | `2222` |
| 2 | `2322` | `2222` |
| 3 | `2332` | `2232` |
| 4 | `2433` | `2232` |
| 5 | `2644` | `2242` |
| 6 | `3755` | `2352` |
| 7 | `4866` | `2462` |
| 8 (25 MHz) | `5A87` | `3582` |
| 9 (33 MHz) | `6EAA` | `46A2` |
| 10 (40 MHz) | `9FCC` | `48C2` |
| 11 (50 MHz) | `FFFF` | `5AF2` |
| 12 | `FFFF` | `7DFF` |
| 13 | `FFFF` | `9FFF` |

**Reading (fits every row, and ECS's PR4030.EXE prints the nibbles this way):** each byte is two clock counts,
high nibble active, low nibble recovery.

- PIO 0-2, high byte: 5+10 = 15 clocks = 600 ns at 25 MHz; 6+14 = 20 =
  600 ns at 33; 9+15 = 24 = 600 ns at 40; 15+15 = 30 = 600 ns at 50. That is
  the PIO 0 cycle, with at least the PIO 0 16-bit active time (165 ns).
- PIO 0-2, low byte: active 8, 10, 12, 15 clocks = 320, 300, 300, 300 ns,
  cycle 600 ns. That is the PIO 0 8-bit timing (active 290 ns).
- So the high byte (`04h`/`05h`) is the 16-bit data port and the low byte
  (`08h`/`09h`) the 8-bit registers. PIO 1 and 2 drives get PIO 0 timing.
- PIO 3, high byte: 4+6 = 10 clocks = 300 ns at 33 MHz, 5+10 = 15 =
  300 ns at 50: about 300 ns, not the 180 ns PIO 3 allows.
- The bus-clock test fits too: it changes the low nibble (recovery) of
  `04h` and `08h` by 4 and sees 4 clocks per read.

## Not traced

- Registers `00h` (`87h`; bit 0 is under Detection, bit 1 is the FIFO in PR4030.EXE), `02h` (bits 7-5 = card
  number), `0Ah` (`11h`).
- The INT 13h handler and its translation for disks over 528 MB.
- VIC31.386 (Windows): reads `VICADDR`, `VICTIMING0`-`3`, `VICBLOCKSIZE0`-
  `3` from SYSTEM.INI.
- INSTALL.EXE (Turbo C, function names `_DetectVIC`, `_InitVIC1`,
  `_CheckVICIDEaddr`), SUBINST.EXE (`_GetVLFreq`, `_GetAllSpeed`,
  `_DrvTest`).

## The two .DAT files

Written by INSTALL on the PC it ran on, for UNINST:

- **VICDOS.DAT:** track 0 as text: hex words, 8 to a line, 544 lines (17
  sectors). Sector 0 is a standard MS-DOS MBR, one active FAT16 partition
  from sector 63, 1,054,305 sectors, in a 32-head geometry; the rest is
  empty.
- **VICSYS.DAT:** `1995040302` (3 April 1995, then `02`), `1 0 0 0`
  (probably a flag for each of drives 1-4), `1048 16 63` (drive 1's
  geometry, 540 MB), `0`.
