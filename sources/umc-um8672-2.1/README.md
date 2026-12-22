# umc-um8672-2.1

**Status:** commented (the whole listing has comments: routines, tables, data areas, chip register accesses; data ranges not regenerated, the comments mark where they are wrong)

## What it is

- **Device / hardware:** UM8672 VL-bus IDE (setup also covers UM82C863/8663/8668 super I/O)
- **Vendor:** UMC
- **Version:** V2.1, 1994
- **File:** `UM8672.SYS`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `UM8672.TXT` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| UM8672.SYS | 25106 | `563e1c8950f57e707c8b82433d0a3bb2d2916042488d420be2f5d421396ede47` |
| UM8672.TXT | 11431 | `6e3467926682fcdc841177bde05d16d42494b4bc56c437cc8810afd40899044c` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute 2042h (block), strategy 05BEh, interrupt 05C9h, name/units: units byte 18h, then "....(3X"

## Notes

- Also contains a full-screen F10 setup for the UMC super-I/O chips (UM82C863/8663/8668/8672): FDC, serial, parallel, IDE, game port and partition-table write protection.


## Findings (from the code)

- **Chip access:** `5Ah` to `108h` unlocks, index to `108h`, data at `109h`, `A5h` locks. ID in register `D5h` = `A0h` or `A2h` (first probe `49A8h`, second probe `4A1Fh` writes `D5h` to `D5h` 511 times first).
- **Preset (`42CCh`):** `D0h`-`D3h` and `D8h`-`DBh` = `CBh`, `D6h`/`D7h` = `BBh`, `DCh` = `AAh`. `D4h`, `D5h`, `DDh` untouched there.
- **Timing (`4ED7h`):** 4-byte entries per speed 0-11. Byte 0 -> `D0h`+drive, byte 2 -> `D8h`+drive, byte 1 -> a nibble of `D6h` (drives 0/1) or `D7h` (drives 2/3), byte 3 -> two bits of `DCh` per drive. `DDh` = `09h`/`0Bh`/`0Ch` for bus-speed class 0/1/2 (`157Eh`). Tables: chip `A0h` at `1AE5h`/`1B15h`/`1B45h`, `A2h` at `1B85h`/`1BB5h`/`1BE5h`; a 4-entry "jumper" table at `1B75h`, used for drives without a speed, picked by `DDh` bits 7-4 read at INIT (`4A6Ch`).
- **Bus-speed class (`4156h`):** a timed CPU loop and 5000 `OUTSB` to `1F2h`; the result (looks like MHz) below 27 -> class 0, 27-35 -> 1, 36 and up -> 2. The class also goes to port `80h`.
- **Speed sources:** `/D<n:m>` first, then the model table (`163Ah`, three speeds per model, one per class), then PIO-3 drives (IDENTIFY word 64 bit 0) get SET FEATURES `03h`/`0Bh` (PIO flow-control mode 3, IORDY) (`4E45h`) and speed 10 (chip `A2h`) or 9 (chip `A0h`, 10 only when all four drives are PIO-3) (`4C93h`/`4D98h`).
- **32-bit:** on by default; IDENTIFY read with `rep insw` and with `rep insd`, and if the two differ the driver drops to 16-bit (`36E5h`).
- **Block mode:** IDENTIFY word 47, above 8 halved, SET MULTIPLE; `/DM` turns it off.
- **LBA:** turned on per drive by IDENTIFY word 49 bit 9 (`4C1Ch`), except for "QUANTUM LPS540A" (`513Ch`). The LBA is computed from the BIOS CHS (`10E8h`), so the 8.4 GB limit stands. Translated BIOS FDPTs (byte 3 = `A0h`) use a logical-to-physical CHS path (`0FEFh`).
- **Register `D4h`:** bit 3 primary IDE enable, bit 2 secondary IDE enable, bits 7 and 5 partition-table write protection (setup screens, `5414h`).
- **Read shortcut (`0C3Eh`/`0D2Fh`):** for PIO-3 drives, repeated full- or half-cylinder reads at cylinder 0 sector 1 into the same buffer sometimes return success without reading the drive. Looks aimed at benchmarks (a guess).
- **Other ports written at INIT:** `28h`/`2Ah` register `02h` bit 4 set and `C022h`/`C024h` register `C3h` bit 6 cleared, both put back before INIT ends. Purpose not known.
- **Super-I/O:** UM82C863/8663/8668 at the same `108h`/`109h` with key `AAh` before each index `C0h`/`C1h`.

## Files

- [disasm/UM8672.SYS.raw.lst](disasm/UM8672.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh umc-um8672-2.1 UM8672.SYS`)
- [disasm/UM8672.SYS.commented.lst](disasm/UM8672.SYS.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Check the timing table meanings (bytes 1 and 3, `D8h`-`DBh`) on a card.
