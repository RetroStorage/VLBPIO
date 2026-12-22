# via-viaide-4.02

**Status:** raw (automated first pass: header and entry points identified, data ranges auto-detected but not checked, raw listing generated)

## What it is

- **Device / hardware:** VIA VT82C496G: the IDE controller integrated into the VT82C496G (Pluto) chipset; also VIA's MIO V2 card (VT82C496G plus a Winbond W83757 for the second channel). Not the VT83C461: that card's driver is [V1.5](../via-viaide-1.5/)
- **Vendor:** VIA Technologies
- **Version:** 4.02, July 1994
- **File:** `VIAIDE.SYS`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `VIAIDE.TXT` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| VIAIDE.SYS | 14104 | `4443bf271795aadba4c55d768a44110d24ad979c274f06f2b298a1322e834448` |
| VIAIDE.TXT | 13769 | `75d275a3006d343d22bfa2275ed77a54b92ec630e1b9dfa19f8d164b88b0f5e4` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute 00C2h (block), strategy 0225h, interrupt 0230h, name/units: units byte 56h, then "T1011$ "

## Notes

- Also contains "VESA/IDE BIOS V3.06" and "VESA/IDE DOS DRIVER V1.0 (EVALUATION ONLY)" strings, and finds a PCI IDE controller through the PCI BIOS.


## Files

- [disasm/VIAIDE.SYS.raw.lst](disasm/VIAIDE.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh via-viaide-4.02 VIAIDE.SYS`)
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Check `data-ranges.txt` against the listing and regenerate.
2. Decode the command dispatch and INIT; find the INT 13h hook and the chip probe.
3. Map the chip's I/O ports and registers into `notes/`.
