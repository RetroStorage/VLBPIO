# sis-s134xm1-sys-2.0

**Status:** commented (every routine, table, data area and chip access commented in `disasm/S134XM1.SYS.commented.lst`)

## What it is

- **Device / hardware:** SiS VL-IDE chip, multi-sector driver
- **Vendor:** SiS ("TYN" OEM build)
- **Version:** V2.0, 01/06/95
- **File:** `S134XM1.SYS`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `S134XD1.TXT` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| S134XD1.TXT | 2740 | `5b6ae2f02f1a67faf494b3c125212dc004a2c5e5f96c06facf72dfacd597358b` |
| S134XM1.SYS | 4523 | `01d748cb4b86c538c832d3232df65de1ef1078db0c9547267b2e3996ac9b3147` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute 8000h (character), strategy 08E3h, interrupt 08EEh, name/units: DEV0314 

## Notes

- Same device name (`DEV0314`) and message set as sis-sis611-2.11. Probably the same code base rebuilt for an OEM ("TYN").

Found while commenting the listing (offsets are load-image offsets):

- **Chip setup (`09DBh`-`0B17h`).** With interrupts off: `in 1F3h`, four reads of `1F2h`, `out 1F2h,F3h`, and `1F2h` must read `D3h`. Then `in`, out the wait-state byte, `in`, `in`, `out 1F2h,F5h`, `in`, `in`, `in`. The wait-state byte is `F0h` + n for n = 1-7 (`F1h`-`F7h`). The `F0h` case (`0AB5h`) can't be reached, and `0` is refused. There's no third or fourth write, and the second byte is `F5h` where SIS611.SYS writes `B5h`.
- **Before that (`1118h`).** The same unlock writes `77h`, then `F5h`, before INIT times the bus.
- **Default wait state (`0958h`).** INIT times 1000 `outsb` writes to `1F3h` with PIT channel 2. Up to `2E4h` ticks counts as 50 MHz, up to `389h` as 40, up to `46Ah` as 33, and anything slower as 25 MHz. With no valid digit on the line, the wait state is 2 (25 MHz), 4 (33), 5 (40) or 7 (50).
- **DEVICE= line.** It's read at fixed places after the first `.`: `.`+5 is the wait state, and `.`+7 and `.`+8 are the block size in hex (4, 8, 10, 20 or 40, default 20h). A block size of 16 is cut to 8 (`0DD0h`).
- **Disk I/O (INT 13h at `0C6Bh`).** Only reads and writes of 8 or more sectors on a drive that took SET MULTIPLE are done here, as READ/WRITE MULTIPLE. Transfers are 16-bit (`rep insw`/`rep outsw`). Everything else goes to the BIOS. After any other hard-disk call the next read or write sends SET MULTIPLE again, without selecting the drive, and that one call goes to the BIOS. Any error turns block mode off for both drives and passes the call to the BIOS.
- **Variables in low memory.** They're reached with DS = 0: a task-file image in 0000:0443-0448 (the BIOS floppy status bytes), and the state, the old INT 13h and the old INT 2Fh in 0000:04F0-0504. DOS also uses 0000:0504 for single-floppy drive swapping. A non-zero 0000:04F4 at INIT is taken to mean "already loaded". The image's own `0012h`-`0504h` is that layout, almost all zeros, and isn't used.
- **INT 2Fh (`0C35h`).** AX=`1310h` and AX=`1607h` with CX=3 turn the driver off, and AX=`1606h` turns it back on.
- **Unused data.** Several messages and an 11-byte 360 KB diskette parameter table (`07EDh`) aren't used.

## Files

- [disasm/S134XM1.SYS.raw.lst](disasm/S134XM1.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh sis-s134xm1-sys-2.0 S134XM1.SYS`)
- [disasm/S134XM1.SYS.commented.lst](disasm/S134XM1.SYS.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. `data-ranges.txt` is still the auto-detected one. The commented listing marks where it is wrong.
