# dtc-doseide-2.1a

**Status:** raw (automated first pass: header and entry points identified, data ranges auto-detected but not checked, raw listing generated)

## What it is

- **Device / hardware:** DTC EIDE host adapters. VL-bus: the DTC 803 (a relabelled ATronics 2015PL) at `B0h`/`B4h` on the 2278S/D/D Plus/E/B, and a Winbond W83759(A)F at `5B0h`/`5B4h`/`5B8h` on the 2278E Rev W (same probe as WBIDE.EXE). There is no code for the DTC 805 on the 2278VL, which uses jumpers W1–W5. On PCI it finds the same DTC 803 / 2015PL as `107F:2015` (2130D). It also probes for three PCI-only chips on the other 2130 boards (Symphony 82C101, Winbond W83769F, PCTech RZ1000); those are out of scope here.
- **Vendor:** DTC Data Technology Corp.
- **Version:** 2.1A, 04/02/98
- **File:** `DOSEIDE.SYS`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `DOSEIDE.TXT` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| DOSEIDE.SYS | 18557 | `edddc1e33f6d815d89fa20bbc21130b57c30d06854b6c8e0acb4bbdcc3a24f28` |
| DOSEIDE.TXT | 66094 | `e6b82928cd7656c9c26669d858f03c550b02e5fd1bdc5d90f178226091cc9715` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute 60C2h (block), strategy 004Bh, interrupt 0056h, name/units: units byte 44h, then "TC-EIDE"

## Notes

- Mentions a companion secondary-port driver, DTC4IDE.SYS.


## Files

- [disasm/DOSEIDE.SYS.raw.lst](disasm/DOSEIDE.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh dtc-doseide-2.1a DOSEIDE.SYS`)
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Check `data-ranges.txt` against the listing and regenerate.
2. Decode the command dispatch and INIT; find the INT 13h hook and the chip probe.
3. Map the chip's I/O ports and registers into `notes/`.
