# umc-um82c871-idedrv

**Status:** commented (no chip check, no chip registers. The full listing is commented in disasm/UM82C871F.SYS.commented.lst)

## What it is

- **Device / hardware:** UM82C871 VL-bus IDE
- **Vendor:** UMC
- **Version:** (C) 1993-06-10
- **File:** `UM82C871F.SYS`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `UM82C871F.txt` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| UM82C871F.SYS | 4221 | `c420afe9e64d86576f1bc44a556c5b52d9b8f278538797fb3e35252cffc0db6f` |
| UM82C871F.txt | 294 | `c945c98069c64e2d1013534bd590243ccd91c352345519c1f2561e1ae8289edd` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute 8000h (character), strategy 0016h, interrupt 0021h, name/units: IDEDRV$ 

## Notes

- Same banner date (1993,6,10) and drive-info screen as umc-um82c418-idedrv-1.07, so probably the same code base.
- Douglar's UM8671 card came with this same file (as `IDEDRV.SYS`, identical SHA-256) and the card BIOS `HDS.BIN`: see [umc-um82c871-bios](../umc-um82c871-bios/).
- **No chip registers.** Ports used: the IDE task file (`1F0h`-`1F7h`), PIC (`20h`/`21h`, `A0h`/`A1h`), timer (`61h`), CMOS (`70h`/`71h`). The `DX` = `80h`/`81h` loads are BIOS drive numbers for INT 13h.
- **"VESA Card Error !!" check (`0F2Eh`):** IDENTIFY of drive 80h read with `rep insw` into 6000:0000 (`05EEh`), IDENTIFY again read with 32-bit `rep insd` (128 dwords) into 6000:0200 (`0613h`), then `repe cmpsw` over 256 words. It tests the 32-bit data path, nothing UMC-specific. Note the test is `jnc` after `repe cmpsw`, not `jz`: a mismatch only fails when the first differing word compares lower, so the check lets some mismatches through.
- **Settings on disk:** the F5 setup's multi-sector choices are written to cylinder 0, sector 14 of each drive with INT 13h (`02ADh`-`03D9h`).
- **Multi-sector settings (`00FCh`, `0182h`):** at INIT, sector 14 of cylinder 0, head 0 of each drive is read through the BIOS. If its first 60h bytes match the pattern at `0E31h`, multi-sector mode is on. 40:B0h-40:B2h (drive 0) and 40:B3h-40:B5h (drive 1) then hold 47h, the block size (IDENTIFY word 47) and its NOT. The F5 setup writes the pattern (on) or the screen text at `09D1h` (off) to that sector of the user's disk.
- **Reads (`0813h`):** READ MULTIPLE (`C4h`) is used only for 10h sectors or more, with SET MULTIPLE (`C6h`) sent first on every call. Smaller reads use READ SECTORS (`20h`). Writes always use WRITE SECTORS (`30h`, `096Ch`). Every transfer is 32-bit: `rep insd`/`outsd`, plus a word at each end when the buffer isn't dword-aligned (`094Ah`). There is no 16-bit path.
- **Hooks:** INIT writes the vectors directly. INT 13h = `0070h`, the old INT 13h goes to INT F1h. INT 76h = `07D3h`, the old one goes to INT F2h (`0FF5h`). The driver uses 6000:0000-0FFFh as scratch memory without allocating it.
- **Interrupt wait timeout bug (`0658h`):** a timeout writes 80h to 40:47, not 40:74, and returns with carry clear.
- **Data ranges:** the auto range `09CEh`-`0ED0h` hides code. `09CEh`-`09D0h` is the end of the write loop (`jnz 0999h`, `ret`). `0ECDh`-`0ED0h` is the start of INIT (`push ax`/`bx`/`cx`/`dx`, the break address).


## Files

- [disasm/UM82C871F.SYS.raw.lst](disasm/UM82C871F.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh umc-um82c871-idedrv UM82C871F.SYS`)
- [disasm/UM82C871F.SYS.commented.lst](disasm/UM82C871F.SYS.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Correct `data-ranges.txt` (see Notes) and regenerate the listing if needed.
