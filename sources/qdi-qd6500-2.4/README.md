# qdi-qd6500-2.4

**Status:** commented (disasm/QD6500.SYS.commented.lst: every routine, the tables, the data areas and the chip register accesses)

## What it is

- **Device / hardware:** Vision QD6500 VL-bus IDE chip
- **Vendor:** QDI
- **Version:** 2.4
- **File:** `QD6500.SYS`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `qd6500.txt` `qd6500i.txt` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| QD6500.SYS | 10902 | `2a2a26b6ec92c8d8b88ca9fdd1496aa8ed1b0ccb93f0bf360da235a464e47a3f` |
| qd6500.txt | 8116 | `b65dd04df36963eb2540db26c6b8a4032f58edcd3bebc461dc0f2332f4bf078a` |
| qd6500i.txt | 1044 | `2d62e195a44d3436bf865cc7f050fb10734f3ac90e524a588e530399b7a17a90` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute A000h (character), strategy 0453h, interrupt 045Eh, name/units: QDIIDE20

## Notes

- `qd6500i.txt` (third-party) documents the chip registers: base 30h/B0h, a timing register at +0 (active/recovery clocks) and a read-only config register at +1. Use it to label the port I/O.
- Shares its code base and drive tables with qdi-qd6580-3.7. Diffing the two should be quick.


## Findings (from the commented listing)

- **Chip check (1AACh):** config register 31h, else B1h, upper nibble C0h. The timing port comes from config bit 1 (B0h set, 30h clear), not from which config port answered. 19h is written to the timing register and must read back (old value restored). Config bit 3 set: "local bus is disable!" and no install. Config bit 0 (170h) is read but the IDE base is then forced to 1F0h (0D26h).
- **Bus clock (1B3Ch):** timing register set to 08h, 400 word reads of 1F0h timed with PIT channel 0; config bit 2 picks 24 or 26 clocks per read. Period rounded to 20/25/30/40 ns.
- **Timing register (107Ch), one value for both drives:** the larger active and recovery times (ns) of the two drives' entries, clocks = ns / period + 1. Period up to 29 ns: bits 2-0 = 8 - active (1-8), bits 7-4 = 18 - recovery (3-18). Otherwise 9 - active (2-9), 15 - recovery (0-15). Bit 3 always set. Written once, at INIT. At 33 MHz the classes give unknown 1Bh, slow 3Bh, medium1 5Ch, medium2 6Dh, fast 8Dh. The split follows the measured clock, not config bit 2.
- **Timing source:** drive table of about 90 models (2142h-274Fh, word active ns, word recovery ns, name), keyed by 4 model characters (1258h); unknown models 175/415 ns. IDENTIFY word 67 of 180 ns or more replaces it (active 110, recovery word 67 - 120, 1162h). Drives reporting under 180 ns (PIO 3/4) keep the table entry. No IORDY, no SET FEATURES.
- **Option byte 042Dh** (00h in the file, not written by the code, presumably patched by INSTALL): high nibble 1-4 = slow/medium1/medium2/fast, low nibble 4 = 32-bit transfers (default is 16-bit rep insw), 3 = no INT 13h hook, 2 = no block mode.
- **INT 13h (04A8h):** only AH=02h/03h on 80h/81h, READ/WRITE MULTIPLE (block size from IDENTIFY, at most 16). It first tests flags bit 14 (NT) and passes every call to the previous INT 13h when it is clear, which is the normal state on a 386/486, so the hook most likely does nothing and only the timing register write takes effect (inference from the code, not tested).

## Files

- [disasm/QD6500.SYS.raw.lst](disasm/QD6500.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh qdi-qd6500-2.4 QD6500.SYS`)
- [disasm/QD6500.SYS.commented.lst](disasm/QD6500.SYS.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Check `data-ranges.txt` against the listing and regenerate (the commented listing notes where the detected ranges are wrong).
2. Done: see the commented listing.
3. Map the chip's I/O ports and registers into `notes/`.
