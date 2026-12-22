# goldstar-gs_dos-1.21

**Status:** triaged (chip check found: there is none)

## What it is

- **Device / hardware:** GoldStar VESA Super IO card (VL-bus IDE)
- **Vendor:** GoldStar Electron Co.
- **Version:** Rev. 1.21, 1993
- **File:** `GS_DOS.SYS`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `GS_DOS.TXT` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| GS_DOS.SYS | 2433 | `80514f5c4949506c374abdee7bfce0e0b524743830606865c68befc19a96c9aa` |
| GS_DOS.TXT | 3368 | `a6891866b1ce5f9815e343b7afa13a6004873f2d0b2e097ce8633a353693aae1` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute 8000h (character), strategy 0030h, interrupt 003Bh, name/units: CL32_DOS

## Notes

- The device name `CL32_DOS` points to the CompassLab CL3202, which is the same chip as the GoldStar GM82C712.
- **No chip registers.** Ports used: the IDE task file (`1F0h`-`1F7h`), `3F6h`, and the PIC masks (`21h`, `A1h`). The `DX` values `05E9h`, `0658h` and `00B9h` are message and handler offsets, not ports.
- **INIT (`0564h`):** fails with "ERROR !!! GoldStar VL-Bus MS-DOS Device Driver cannot be installed" only when the BIOS disk count (`0:0475h`) is 0, IDENTIFY of a drive doesn't bring data (`06D4h`), or SET MULTIPLE (`C6h`, `0175h`) fails. Nothing reads the chip, so there is nothing for IDETEST's probes to detect.
- **Transfers:** 32-bit `rep insd` / `rep outsd` (`0273h`, `0509h`), with 16-bit versions beside them. A per-drive flag (`[bx+18h]`) is set for drives under 280,000 sectors (`445C0h`, about 143 MB); how it picks the transfer width isn't traced.
- Every command writes `FFh` to `1F1h` (the old write-precompensation register) first (`0338h`).

## Files

- [disasm/GS_DOS.SYS.raw.lst](disasm/GS_DOS.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh goldstar-gs_dos-1.21 GS_DOS.SYS`)
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Check `data-ranges.txt` against the listing and regenerate.
2. Decode the command dispatch and INIT; find the INT 13h hook and the chip probe.
3. Map the chip's I/O ports and registers into `notes/`.
