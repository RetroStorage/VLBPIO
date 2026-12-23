# sis-s134xd1-com-3.5

**Status:** raw (automated first pass: header and entry points identified, data ranges auto-detected but not checked, raw listing generated)

## What it is

- **Device / hardware:** SiS VL-IDE chip (TSR driver)
- **Vendor:** SiS
- **Version:** V3.5, 02/09/95
- **File:** `S134XD1.COM`, .COM program (loads at 100h)

Vendor documentation (kept in `original/`, not committed): `S134XD1.TXT` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| S134XD1.COM | 44242 | `9ced98e9a475ad755ce8b96a40a71509d16252ead89f69aa618a79641ec1c29d` |
| S134XD1.TXT | 2740 | `5b6ae2f02f1a67faf494b3c125212dc004a2c5e5f96c06facf72dfacd597358b` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- .COM entry at 0100h: `jmp 0650h` (resident part below, installer above)

## Notes

- A TSR (.COM), not a .SYS. Most of its 44 KB is zero-filled buffer.


## Files

- [disasm/S134XD1.COM.raw.lst](disasm/S134XD1.COM.raw.lst): raw ndisasm listing (`tools/disasm.sh sis-s134xd1-com-3.5 S134XD1.COM`)
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Check `data-ranges.txt` against the listing and regenerate.
2. Decode the command dispatch and INIT; find the INT 13h hook and the chip probe.
3. Map the chip's I/O ports and registers into `notes/`.
