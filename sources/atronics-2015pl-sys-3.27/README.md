# atronics-2015pl-sys-3.27

**Status:** commented (the whole listing has comments: every routine, the tables, the data areas and the chip register accesses)

## What it is

- **Device / hardware:** ATronics 2015PL local-bus Enhanced IDE interface chip (VL-bus and PCI cards). DTC boards carry it under a "DTC 803" sticker (VL 2278S/D/E, PCI 2130D); see [dtc-doseide-2.1a](../dtc-doseide-2.1a/)
- **Vendor:** ATronics International, Inc. (Fremont, CA)
- **Version:** 3.27, 06/08/95 (README.DOC v5.40, 01 Sep 1995)
- **Type:** DOS block device driver (`.SYS`) that replaces INT 13h disk routines
- **CPU / architecture:** x86 real mode, 286+ (uses `PUSHA`); claims 32-bit I/O, so expect 386 `IN EAX`/`REP INSD`

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| 2015PL.SYS | 25870 | `e24d0bd2c7ebdba926c63e6f76f1e0afcc118e4b167c41c3a3e25e1eec92511f` |
| 2015PL.TXT | 33024 | `9d6b656c31480f49aad5cfe884cdaabcc51cd246fcfb1cb74d022737f9224615` |

- **Source:** distribution disk, `DOS\` directory (local collection `Retro\Drivers\VLB\Dos`)
- **Load address:** offset 0 in its segment (standard `.SYS`)
- **Entry point(s):** strategy `0AC7h`, interrupt `0AD2h`

## What the driver does (from the vendor README)

1. Replaces the BIOS INT 13h hard disk routines with 32-bit I/O versions.
2. Programs the 2015PL chip's transfer timing per drive, using one of four
   timing tables for 25/33/40/50 MHz VL-bus clocks. 50 MHz is the default.
3. Turns on Multiple Sector Transfer (block mode), with an exception
   table for drives that misbehave.
4. Adds drives on the secondary connector, including LBA for drives over
   528 MB, and negotiates drive letters with DOS.

### CONFIG.SYS switches

| Switch | Meaning |
|--------|---------|
| `/2:ON` `/2:OFF` | Enable or disable the secondary connector |
| `/Dx:P3` `/Dx:P4` | Mode 3/4 (IORDY flow-control) timing for drive x (0–3) |
| `/Dx:Mxx` | Force MST value (0,1,2,4,8,16,32,64) for drive x |
| `/T:xx` | VL-bus timing table: 25, 33, 40, 50 |
| `/M` | Verbose message mode |
| `/X` | Alternate drive identification routine |
| `/S` | Do a real seek on seek commands (for Norton benchmarks) |

The parser (491Bh) also takes switches the README doesn't document: `/B` (chip at
B0h/B4h only), `/E` (VL chip at E0h/E4h only), `/Dx:Tnn` (timing word nn of the
table at 630Ch) and, in a second pass (4764h), `/Dx:Cccc,Hhh,Sss` (geometry for a
secondary drive). The `:F`/`:N` compares belong to `/2:OFF`/`/2:ON`. `/S` is
rejected as an illegal switch: the code that would set it (4C5Bh) is never reached
and its flag is never tested, and AH=0Ch seek sends nothing to the drive. `/M` sets a
flag that is already set by default, so messages are always on.

## Tools used

- NASM 3.02 `ndisasm`, run through `tools/disasm.sh atronics-2015pl-sys-3.27 2015PL.SYS`.
  It skips the data ranges in [symbols/data-ranges.txt](symbols/data-ranges.txt)
  and writes [disasm/2015PL.SYS.raw.lst](disasm/2015PL.SYS.raw.lst).
- [disasm/2015PL.SYS.commented.lst](disasm/2015PL.SYS.commented.lst): the same listing
  with comments on every routine, the tables, the data areas and the chip register
  accesses (checked with `tools/lstcheck.pl`).
- `xxd` and a Perl string extractor for finding where strings and data sit.

## Findings so far

- The header attribute `68C2h` is a block device with 32-bit sector
  addressing, generic IOCTL and removable-media support.
- `ATI-DC50` at offset 0Ah serves as the unit-count byte (DOS overwrites
  it) and as a signature. The driver searches memory for it to report
  "already loaded".
- The interrupt routine switches to a private stack at `04CCh` and maps
  the DOS sub-unit to a physical drive through a table at `078Bh`. See
  [disasm/entry.asm](disasm/entry.asm).
- Command dispatch starts at `0B05h`. It reads the request command byte
  (`es:[bx+2]`), and command 0 (INIT) branches to `0B29h`.
- Reads with block mode (READ MULTIPLE C4h, 1CE2h) use `rep insd` at 1D3Ah.
  Writes (WRITE MULTIPLE C5h, 1E83h) use `rep outsw` at 1ED8h: there is no 32-bit
  write. With MST 0 or 1 the driver uses READ/WRITE SECTORS (190Eh/194Bh), 16-bit
  both ways.
- The IDE model strings are stored byte-swapped, ready to compare
  against IDENTIFY data. See
  [notes/drive-exception-table.md](notes/drive-exception-table.md).
- One binary seems to handle both the VL and PCI cards; it has separate
  "VL driver loaded" and "PCI driver loaded" messages.
- A "2015P Optimizer V.1.0" (1993) with motherboard speed detection sits
  at the end of the file.

- INIT returns break address 244Eh: the resident part is 0000h–244Dh, and INIT
  (244Eh on) is discarded. The optimizer messages at the end are data only.
- Chip search (356Ah, test at 5EB4h): PCI first (INT 1Ah B102h, device 2015h of
  vendor 107Fh, else 907Fh), then VL index/data E0h/E4h, then B0h/B4h. The test
  writes 00h, 01h, 02h to register 01h and reads each back; the old value is not
  saved. Each register write (2300h) is wrapped in reads of 3F6h, the value is read
  back without rewriting the index, up to 3 tries, and the index is then parked at
  07h.
- Timing (2263h): register 01h/03h = high byte of a timing word, register 00h/02h =
  low byte OR 20h, plus 80h (IORDY) when the drive is PIO 3/4. Bus-clock tables
  (25/33/40/50 MHz): default 5EDCh, PIO 3 3E33h, PIO 4 3E3Bh. Per-drive choice
  (3B7Dh), in order: `/Dx:Tnn` (table 630Ch); the model's word in table B (5F0Ah)
  or C (6208h, values A0h/C2h–C4h); `/Dx:P` for an unlisted drive gives
  A0h/C4h (6330h); IDENTIFY PIO 3/4 gives the PIO 3/4 table; else the default.
  The chosen value is checked on the primary channel by summing two sectors read at
  slow timing and again at the new timing ("Timing-Good/Fail"); the secondary
  channel is not tested.
- With two drives on the primary channel the chip is reprogrammed before each
  read/write (1D75h) and set back to 0AB8h after each call (17EDh): the default
  table, or the PIO 3 table with IORDY when both drives are PIO 3/4.
- Register 04h at INIT: bits 5 and 0 cleared, bit 5 set by `/2:ON`, bit 0 set by
  `/T:33`. Without `/2:ON` the secondary connector is off. On PCI the same bits are
  in config 48h; config 40h/41h and 44h/45h hold registers 00h–03h; config 4Ch is
  written with 1 first.
- IDENTIFY (4D5Fh): PIO 3/4 from word 51 = 0180h/0120h or word 64 bits 1/0. If
  word 49 bit 11 (IORDY) is set the driver sends SET FEATURES 03h with 0Bh (PIO flow
  control mode 3) at 46CEh, PIO 4 drives included. Table A (500Ah) is the MST
  exception list (model prefix -> MST, 4F13h).
- INT 2Fh hook (20A9h): after 1608h (Windows init complete) all INT 13h calls go
  to the previous handler until 1609h. IRQ 15 (INT 77h) is hooked at 205Eh while
  secondary drives exist.

See [notes/memory-map.md](notes/memory-map.md).

## Open questions

- What do the high bits (C0h) of register 01h/03h in the table C values mean?
- The "2015P Optimizer" messages at the end have no code in this file that uses
  them; is the optimizer a separate program?
