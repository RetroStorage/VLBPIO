# dataworld-add_ide-sys-1.03

**Status:** commented (code decrypted; full listing commented in disasm/ADD_IDE.dec.SYS.commented.lst; protection, switches and INT 13h code mapped)

## What it is

- **Device / hardware:** "ADD2" VESA (VL-bus) IDE controller card
- **Vendor:** Dataworld Int'l Ltd.
- **Version:** 1.03, (C) 1993-94
- **Type:** DOS character device driver (`.SYS`). It's a vehicle for a
  resident INT 13h replacement and handles only the INIT command.
- **CPU / architecture:** x86 real mode, 386+ (uses `rep insd`/`outsd` and `shl r,imm`)

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| ADD_IDE.SYS | 5648 | `b5105b8bfff4e68be4d51ba82f7f9a56070d1bf422c4893a9d39ef09d5947cc8` |
| ADD_IDE.txt | 5077 | `b3902b6ff97fe2844a599ca88015dde10707e6c45e6b59b0d84ccd31c4a7f9a9` |
| ADD_IDE.dec.SYS (derived, see below) | 5648 | `a8279c060cbb13b85390f025546f3a6079eb80f36ddfa08e73b8a131d13f169a` |

- **Source:** distribution disk (local collection `Retro\Drivers\VLB\Dos`)
- **Load address:** offset 0 in its segment
- **Entry point(s):** strategy `0016h`, interrupt `0025h`, INIT `0A20h`, INT 13h handler `00A0h`

**The code is encrypted.** Rebuild `ADD_IDE.dec.SYS` with the two
`tools/xor-range.sh` commands in [notes/protection.md](notes/protection.md)
before running `tools/disasm.sh dataworld-add_ide-sys-1.03 ADD_IDE.dec.SYS`.

## From the vendor README

- The disk ships ADD_IDE.SYS (DOS), ADD_IDE.386 (Windows 3.1),
  ADD_OS2.EXE (OS/2) and INSTALL.BAT.
- The installer benchmarks the drive at several controller speed
  settings and writes the best one to CONFIG.SYS, for example:
  `DEVICE=C:\ADD_IDE\ADD_IDE.SYS D0:S/20 R/68 W/FF M/FF P/11`.
  Per drive (`D0`, `D1`), the parameters look like speed (`S`),
  read timing (`R`), write timing (`W`), multiple-sector count (`M`)
  and PIO (`P`), all in hex. These meanings are guesses; confirm them
  in the parser.
- At boot the driver re-tests drive stability at the configured speed.
  Pressing any key aborts the test; INIT hooks INT 9 at `123Dh` to
  catch the keypress.

## Findings so far

- **Header:** attribute `8000h` (character device), name `ADD_IDE$`,
  followed by the text `0100`. The interrupt routine handles only
  command 0 (INIT) and returns "done" for everything else.
- **Copy protection:** the INIT code and the resident code are
  XOR-encrypted, with the key taken from chip register 17h. Control
  flow is hidden with return-address tricks. Full details are in
  [notes/protection.md](notes/protection.md).
- **Resident size:** INIT returns a break address of `CS:0A20h`. Only
  the header, variables and the `00A0h–0A1Fh` handler stay resident.
- **INT 13h hook:** set at `0C4Eh`, with the old vector saved at `21h`.
  It also saves the words at `0070:00B4` (inside IO.SYS) and compares
  them on every call, falling through to the old handler if they change.
  The purpose of that check is unknown.
- **INT 13h handler (`00A0h`):** handles drives 80h/81h only. Function
  08h and 15h go to the BIOS. Other functions dispatch through the
  table at `[70h]` = `0166h`:

  | AH | Handler | | AH | Handler |
  |----|---------|-|----|---------|
  | 00 reset | 02D7 | | 0B write long | 0510 |
  | 01 status | 0368 | | 0C seek | 060F |
  | 02 read | 037B | | 0D alt reset | 02D9 |
  | 03 write | 04F7 | | 0E/0F | 02D4 |
  | 04 verify | 05F1 | | 10 test ready | 062B |
  | 05 format | 02D4 | | 11 recalibrate | 065B |
  | 06–08, 12–13 | 0192 (pass to BIOS) | | 14 diagnostic | 065F |
  | 09 init params | 060C | | 15 | 02D4 |
  | 0A read long | 0394 | | | |

- **Transfers:** reads use `rep insd` at `03DFh`, `040Fh`, `0497h` and
  `04D8h`; writes use `rep outsd` at `055Bh` and `05D7h`. Each sits
  next to a `rep insw`/`outsw` fallback.
- **AH=05h, 0Eh, 0Fh and 15h** (`02D4h`) also go to the BIOS, through `0192h`.
- **Timing register writes (`01BEh`, `0295h`, `1014h`):** index to
  base, value to base+1, with no `85h` before them. Each burst ends with
  `06h` to the index port. `85h` goes before the index only for the
  ID register reads (`0Ah`, `17h`, `0Bh`). The card search ends with
  `0Fh` to the index port (`154Eh`).
- **Slowest timing between commands:** `0295h` sets `87h` = `00h` and
  `80h`–`84h` = `FFh` at the end of INIT (`0CA0h`) and at the end of
  every INT 13h command (`043Ah`, `02FFh`, `0364h`). The drive's own
  values are loaded (`01BEh`) only at the start of each read, write or
  reset. Anything that goes to the disk past this driver (the BIOS,
  a Windows driver) gets the slowest timing.
- **P bit 7: drive handed to the BIOS.** The handler passes a drive
  whose P has bit 7 set to the previous INT 13h (`0112h`, `0129h`).
  The translation check sets P = `80h` when it fails (`0D95h`,
  `0DA5h`). The default P in both drive blocks is `10h` (32-bit on).
- **Translation check (`0CBAh`):** if the BIOS (INT 13h AH=08h) reports
  more heads and fewer cylinders than IDENTIFY, the driver picks a
  cylinder shift of 1–4. It seeks through the BIOS to cylinder 3Fh and
  reads `1F4h`/`1F5h`/`1F6h` back to check that the BIOS translates the
  same way. If they match, the shift stays. If the drive got cylinder
  3Fh, the shift is dropped. Anything else also sets P = `80h`.
- **Commands:** one sector, or block size 1, uses READ/WRITE SECTORS in
  the no-retry form (`21h`/`31h`, `07F6h`). Otherwise READ/WRITE
  MULTIPLE (`C4h`/`C5h`). Before every read or write, CHECK POWER MODE
  (`E5h`, `08B4h`) runs. If the drive is in standby, SET MULTIPLE is sent
  again, or IDLE IMMEDIATE (`E1h`) when the block size is 1.
- **S/ is used only when it is the drive's only flag** (block+0Ch =
  `01h`, `0AC5h`). Otherwise the block size comes from IDENTIFY word 47.
- **Interrupt wait (`06FBh`):** INT 15h AX=9000h, then polls 40:8E.
  The driver has no IRQ 14 handler of its own; it relies on the BIOS's.
- **AH=01h status bug (`0368h`):** it sets DS = 0, so it reads and
  clears the byte at `0:0074h` (inside the INT 1Dh vector), not 40:74.
- **Speed check read (`10A3h`):** only the first sector is read by the
  INIT copy of the read loop. The `jz 0429h` at `113Ch` continues in the
  resident loop, which reads sectors 2–8 and returns to the caller.
- **Not called:** `0691h` (CHS check against the FDPT) and `120Ch`
  (delay calibration into `[120Ah]`).

## Tools used

- NASM 3.02 `ndisasm` via `tools/disasm.sh`, with the data ranges in
  [symbols/data-ranges.txt](symbols/data-ranges.txt)
- `tools/xor-range.sh` for static decryption
- [disasm/ADD_IDE.dec.SYS.commented.lst](disasm/ADD_IDE.dec.SYS.commented.lst):
  the same listing with comments on every routine, the tables, the data
  areas and the chip register accesses

## Open questions

- What chip is this? It uses index/data ports at 100h/140h/180h/1C0h,
  an `85h` unlock write, register 0Ah = `'A'` and register 17h = `B5h`.
- Why does the driver check the words at `0070:00B4`?
- What does the junk-looking code at `15F2h` near EOF do? It's
  unreachable so far.
- Does ADD_IDE.386 use the same register-17h key scheme?
