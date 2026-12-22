# opti-optivic-1.0

**Status:** commented (full listing commented in disasm/optivic.sys.commented.lst)

## What it is

- **Device / hardware:** OPTi PIDE / "OPTiVIC" local-bus IDE controller
- **Vendor:** OPTi Inc.
- **Version:** 1.0, (C) 1993 (diskette 1994-12-02)
- **File:** `optivic.sys`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `optivic.txt` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| optivic.sys | 3070 | `bb8a0bce7a25719c7e2d5c7668c6f2925e93df418e4dced384caed6820930cd7` |
| optivic.txt | 4265 | `1d1b944d6bf48fa49cc392aca875893630445d304ad39bfdd32e23fe3212554d` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute 8000h (character), strategy 00CAh, interrupt 00D5h, name/units: OPTi_VIC

## Notes

Offsets are in [disasm/optivic.sys.commented.lst](disasm/optivic.sys.commented.lst).

- **Chip check only (`07DBh`, `07FFh`):** `out 1F3h,C0h`, which must read back as C0h. Then two word reads of `1F1h` and `out 1F2h,03h` (config mode). `1F3h` is read, and must no longer be C0h. Then `out 1F2h,83h`. The driver reads or writes no timing register: the timing is left to SETUPVIC -t.
- **32-bit only:** every transfer, IDENTIFY included, uses `rep insd`/`outsd` (`0274h`, `0296h`). There is no 16-bit path.
- **SET FEATURES at INIT (`06F8h`):** for each drive whose IDENTIFY word 49 bits 11-10 (IORDY) are not both 0, the driver sends EFh with subcommand 03h. The mode is 0Bh (PIO 3 with flow control) if word 53 bit 1 and word 64 bit 0 are set. Otherwise it is 08h + (word 51 high byte AND 3).
- **INT 13h (`011Fh`):** only AH=02h/03h on 80h/81h. AH=00h/0Dh go to the BIOS, then SET MULTIPLE is sent again (`0517h`). READ/WRITE MULTIPLE (`C4h`/`C5h`) are used for transfers of more than one sector. The block size is IDENTIFY word 47, capped at 16 sectors (`05F6h`). The driver has its own IRQ 14 handler, on INT 76h (`04C7h`).
- **Switches (`083Ch`):** `-Mx` (hex bit mask: bits 0/1 read multiple on drive 0/1, bits 2/3 write multiple) and `-Cd=n` (block size, at most the IDENTIFY value; SET MULTIPLE is sent again, `0816h`).
- **Heads:** DH goes to `1F6h` as it is (`0496h`): 16 heads at most.
- **Data ranges:** `0049h`-`00C9h` is zeros (the status byte and the driver's stack), not text. `0012h`-`0048h` (variables, error table at `0029h`, command table at `0040h`) is shown as code.

## Files

- [disasm/optivic.sys.raw.lst](disasm/optivic.sys.raw.lst): raw ndisasm listing (`tools/disasm.sh opti-optivic-1.0 optivic.sys`)
- [disasm/optivic.sys.commented.lst](disasm/optivic.sys.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Correct `data-ranges.txt` (see Notes) and regenerate the listing if needed.
