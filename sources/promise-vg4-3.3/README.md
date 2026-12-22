# promise-vg4-3.3

**Status:** commented (the whole raw listing has comments: every routine, the tables, the data areas and the chip register accesses; see `disasm/PROMISE.SYS.commented.lst`)

## What it is

- **Device / hardware:** Promise PDC20230-B, PDC20230-C and PDC20630 VL-bus IDE controllers. PROMISE.SYS 3.3 works with all three. It is nearly identical to the Promise VG4 driver (VG4.SYS) made for OEM cards, which is why its strings say "VG4 DOS Device Driver V3.3" and its README uses `VG4.SYS` (Douglar)
- **Vendor:** Promise Technology, Inc.
- **Version:** V3.3, 1995
- **File:** `PROMISE.SYS`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `PROMISE.TXT` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| PROMISE.SYS | 18668 | `79a392fc06f45b24b5dc9b9c2f92de214c82f40d55f7b22d426fabac84d8cf86` |
| PROMISE.TXT | 14065 | `f64702a8027c66b6a7013ab4a01c4dc8c4194361f61f763b006d552dfc0fbac3` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute 2042h (block), strategy 00BCh, interrupt 00C7h, name/units: units byte 56h, then "G4  ERR"

## Notes

- The drive model table is stored byte-swapped (in ATA IDENTIFY byte order), as in atronics-2015pl-sys-3.27.

## Findings from the commented listing

Offsets are in [disasm/PROMISE.SYS.commented.lst](disasm/PROMISE.SYS.commented.lst). More detail on DMA and the levels: [notes/dma-and-levels.md](notes/dma-and-levels.md).

- **Two drivers in one file.** An INT 13h handler for the primary (VL-bus) channel at 1F0h (`0247h` for two drives, `027Eh` for one; AH=02h/03h only), and a DOS block device for up to two drives on a secondary ISA-IDE channel at 170h/IRQ 15 (16-bit PIO only, own partition scan, `4042h`). `/X2` turns the second part off. With no secondary drive the header becomes a character device (`2D9Ah`).
- **VLB sync is done.** In 32-bit mode (`[0203h]` = 1, cleared by `/W`) every PIO read and write path does `cli`, three reads of 1F2h, `sti` (`038Fh`, `040Bh`, `048Fh`, `0507h`): once per command, after the command is written and before the first interrupt/DRQ wait, not before each block. The DMA paths (`05DEh`, `06B1h`) have no sync.
- **Unlock (`0AD4h`) against common/detect.c `promise_unlock()`:** same ports, order and count (in 1F5h, 1F2h \|= 80h, cli, 1F2h, 3F6h ×2, 1F2h ×3). Differences: the driver's last 1F2h read comes after `sti`; it tests only that last read (detect.c also needs the first read to show bit 7). Only `0AA8h` (end of a DMA transfer) puts back the task-file 1F4h and clears 1F2h bit 7; the other config-mode users leave 1F2h bit 7 set.
- **Order of the speed sources (`2AF6h`):** `/Dn:A` → `/Dn:0-8` → built-in model table (`355Eh`) → two installer-patched slots after the "PROMISEVG4" marker (`1B09h`, `373Ah`) → IDENTIFY timing words, but only for models starting "WD" (`2C52h` → `2DDBh`) → otherwise the 1F3h field found at load, i.e. the jumpers ("HARDWARE JUMPER SETTING"). So without a switch most drives not in the table get the jumper setting, not an IDENTIFY-derived level.
- **IDENTIFY tables per bus class.** Classes 1–2: DMA from word 65 `2EA8h` (≤150, 180, 210, 240, 270, 300, 330 ns → 7…1), PIO from word 67 `2FADh`. Classes 4–8: DMA `2F2Ah` (≤120…240 ns), PIO `3032h` (≤180, 240, 300, 380, 400, 500, 520, 560 ns → 8…1). `30B7h` sets the "A" banner byte when word 64 = 3 and word 68 ≤ 120 ns, but no IORDY SET FEATURES or 1F4h bit follows on that path.
- **Bus class (`3873h`)** comes from timing 256 `outsb` writes to the config register 1F3h with PIT channel 2; the ratio also goes to POST port 80h. Classes 1 and 2 (the slower buses) set 1F3h bit 6 (`389Ch`).
- **Model table entries** (`2756h`, 9 bytes): PIO level for class 1–2 / 4–8, four bytes that are loaded and then dropped (`3632h`), DMA level for class 1–2 / 4–8, flags (bit 0: block mode allowed; without it, and without `/F`, the drive runs in Fast mode, `3D0Eh`).
- **DMA needs block mode:** a drive gets DMA only if SET MULTIPLE worked (`2CC7h`); `/F` or `/Dn:n` therefore means PIO. While in DMA its 1F3h field is set to 1. `1F4h` bit 3 (the 1F8h/1F9h pair) is turned on around each DMA transfer (`0A91h`/`0AA8h`), not left on.
- **Addressing:** the driver uses LBA (drive/head E0h, `08DBh`) when the drive has LBA, and converts to physical CHS only for drives without it and for the Quantum LPS540A (`3D38h`, `38EEh`).
- **Bugs in the driver:** with both drives at PIO level 8, the drive 1 bit for 1F4h goes to port 0000h (DX was zeroed at `3546h`); on the IDENTIFY path drive 1's 1F3h field is taken from its DMA level (`2E8Eh`), and a drive 0 at level 8 is ORed in as 8, giving field 0 plus bit 3 (`2E77h`); `3CC7h` clears 1F4h with `0Eh` for drive 0 (also drive 1's bits); `373Ah` picks the level-8 byte by slot, not by drive.
- **Other:** a Ctrl+Alt+Del during DMA writes 02h to 1F7h first (INT 15h hook `0B4Ah`); `/P` sends CHECK POWER MODE before each command (`06FCh`); the secondary probe clears 0028:008E instead of 0040:008E (`466Ch`) and reads IDENTIFY data to 4000:0000 (`467Eh`).


## Files

- [disasm/PROMISE.SYS.raw.lst](disasm/PROMISE.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh promise-vg4-3.3 PROMISE.SYS`)
- [disasm/PROMISE.SYS.commented.lst](disasm/PROMISE.SYS.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Bring notes/dma-and-levels.md in line with the findings above (the order of the speed sources, the per-class IDENTIFY tables, the port-0000h bug at `3546h`).
2. The auto-detected data ranges miss the tables and variables decoded as code; the listing marks them, and two wrong decodes (`0BD1h`, `2AF4h`).

## The option ROM (VG4.BIN from the 3.3 kit, 16 KB)

Read from a plain disassembly of the kit's copy; the ROM on Douglar's card may be another version. Offsets are in the file.

- **`1F3h` (`1C98h`), the same rule as PROMISE.SYS's `34E0h`:** speed 7 goes with bit 7 clear when both drives are at 7, or the master is at 7 and the slave at 0. In any other mix a drive at 7 is written as 6. Every other setting has bit 7 set. So the ROM never writes speed 7 with bit 7 set. IDETEST read `47h` on Douglar's PDC20630 after its own Promise ROM had run (master 7, slave 0, bit 7 clear).
- **VLBPIO differs:** it leaves bit 7 as it finds it, which is set after power-on, so its speed 7 is `FFh`. HardTime timed the PDC20630 both ways: bit 7 makes no difference to the cycle.
- **IORDY (`2F44h`):** sets `1F4h` bits 4 and 0 for the master, 5 and 1 for the slave (PROMISE.SYS sets only 4 or 5). It is used only if `1F4h` bits 0 and 1 can be set (`3339h`), which probably tells chip revisions apart.
- **Fast mode (`2F6Dh`):** `1F4h` bit 6 or 7, for PIO level 8, as PROMISE.SYS.
