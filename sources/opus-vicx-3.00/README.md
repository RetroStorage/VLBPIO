# opus-vicx-3.00

**Status:** detection, bus-clock test and timing table traced in VICMAIN.BIN; the rest not started

## What it is

- **Device / hardware:** Opus VIC-X VL-bus IDE card ("VESA-IDE Interface Controller")
- **Vendor:** OPUS International, Inc.
- **Version:** 3.00, 1995 (README.BAT: January 28, 1995)
- **Type:** MBR loader (SWPART.BIN) and boot-time driver (VICMAIN.BIN) loaded before DOS, like Disk Manager; VIC31.386 Windows 3.1 32-bit disk access driver (from WDCTRL); DDATAPI.SYS CD-ROM driver; installer and uninstaller EXEs (Turbo C)
- **CPU / architecture:** 16-bit real mode (VICMAIN), 32-bit VxD (VIC31.386)

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| DDATAPI.SYS | 28640 | `30d59a90eff957088da81df34a4cba6db95b6667df221d57ff7fd11bce85dba7` |
| INSTALL.EXE | 114998 | `002db0bba5e508ceca3f081c06d925c692edddbaf1b348605dc522fdd72c06b4` |
| INSTWIN.EXE | 42115 | `0988b85e164df6afc9bf3d3e0c5458207ab16668ce33ca085dc0595ba02862b8` |
| NEWFMT.EXE | 39008 | `083febfa9b19663a7f37067bf44bb3cf9a053f6aad05e71149dfd1cbdd69a0bf` |
| README.BAT | 9600 | `0235e605f5fd4ac319493ced1c45c43dfcdd8c472352fdae26cf736fb153c570` |
| RECOVERY.EXE | 40610 | `d293bef9a9568b4b2dba250cb0c34a30913c6c0123e3386ad4c128560e97620a` |
| SUBINST.EXE | 38992 | `40ce51e846c6ab539faac2f1ef0054849fb75d6511c3370a21542282fa8f3501` |
| SWPART.BIN | 422 | `726ba25c73a834c185b98eb18951a58949449ff3921c2f310e13945def7d2aac` |
| UNINST.EXE | 48612 | `0e0904048526e1f3411b4112ef2df45e14f4cc8ed056ac33cb2a4c53c8fdba2e` |
| VIC31.386 | 18650 | `1e2eee092fd47fa18dc43f8d85fbaa8722006e94325a6c9f915c0ef582cbf851` |
| VICDOS.DAT | 22304 | `4381956460797ea368cc9affea0b0b025f4a953e8a59665f1fb0f16a5578339e` |
| VICMAIN.BIN | 8187 | `9ca1429d3fe0194c12c7fca48ee72d1a9f7ffca3a5ac65c4767e0288cb24caeb` |
| VICSYS.DAT | 37 | `a88e2c4a3a988c0177e66372ef96d09e5b41dd37c9cec7b3a64c9e61d0d1cdde` |


- **Source:** archive `cb2ide30`
- **Load address:** SWPART at `0000:0600` (moves itself from `7C00h`); VICMAIN at `07C0:0000`, origin 0
- **Entry point(s):** SWPART `0600h`; VICMAIN `0000h` (`JMP 0DC4h`)
- VICDOS.DAT and VICSYS.DAT are not part of the package: INSTALL writes them on the PC it runs on, for UNINST ([notes/vicmain.md](notes/vicmain.md)).

## Tools used

- `tools/disasm.sh` (ndisasm), with `symbols/data-ranges.txt` and `symbols/entry-points.txt`

## Summary of findings

See [notes/vicmain.md](notes/vicmain.md).

- **Ports:** index/data pair at `26h`, `2Ah`, `2Eh` or `34h`, card number 0-7. These are aliases of the master PIC on many boards; the driver masks the PIC and re-initialises it after every access.
- **Unlock:** `50h | n`, then `58h | n`, to the index port.
- **ID:** register `0Fh` AND `F8h` = `08h`, and read-only; register `01h` read/write.
- **Timing:** registers `04h`/`05h` (16-bit data port, reads/writes) and `08h`/`09h` (8-bit registers), each byte probably active clocks (high nibble) and recovery clocks (low nibble). From a table by measured bus clock and the drive's PIO mode: 600 ns cycles for PIO 0-2, about 300 ns for PIO 3.

## Open questions

- Registers `00h`, `01h`, `02h`, `0Ah`.
- Whether VIC-X here is the Op VIC1, the Op VIC3, or both (the 3.01 package names its chip "VIC-1"; see [opus-vicx-3.01](../opus-vicx-3.01/)).
- What VIC31.386 does with `VICTIMING0`-`3`.
