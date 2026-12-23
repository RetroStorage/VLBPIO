# via-viaide-3.12

**Status:** triaged (chip check found and compared with 4.02)

## What it is

- **Device / hardware:** VIA VT82C496G (Pluto chipset IDE): the same chip check as [VIAIDE.SYS 4.02](../via-viaide-4.02/), which VIA's manual ties to the VT82C496G. Not the VT83C461 driver (that is [V1.5](../via-viaide-1.5/))
- **Vendor:** VIA Technologies
- **Version:** 3.12, July 1994 (banner "VIA IDE DOS driver ver 3.12")
- **Type:** DOS device driver (block), device header name field "VT1011$"
- **CPU / architecture:** x86 real mode, 386 instructions (32-bit registers, `rep insd`)

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| VIAIDE.SYS | 12518 | `ed08204e7b2df1a2cadb715522fe4551f95176535c4ced9f11fcb68bef8d1aff` |

- **Source:** supplied by Douglar (2026-11-13).
- **Load address:** 0 (device driver)
- **Entry point(s):** strategy and interrupt from the device header (`symbols/entry-points.txt`)

## Tools used

`tools/triage.pl`, `tools/disasm.sh via-viaide-3.12 VIAIDE.SYS`

## Summary of findings

- **Chip check (`175Fh`, called from INIT at `1603h` via `0E02h`):** byte for byte the same as 4.02's `1B31h`. `out A8h,00h`; two `in E1h`; `in A9h`; upper nibble `70h` or `90h`, else carry set and "VIA VESA/IDE does not exist !!" (`15E0h`). Then register `71h` bit 0 must be set, and register `93h` gets bit 2 set. INIT returns an error (driver not kept) when the check fails.
- **No other chip ports.** Every immediate port in the listing: `21h`, `42h`/`43h`/`61h` (timer), `70h`/`71h` (CMOS), `A1h`, `A8h`/`A9h`, `E1h` (delay), and `9Eh`/`9Fh`. The `9Eh`/`9Fh` writes sit in the middle of unrelated code (before `int 21h` calls, inside the 32-bit IDENTIFY test at `0832h`) and write whatever is in AL: debug or delay writes, not chip access. `DX` ports are the IDE task file, `3F6h`, `172h` and the PIC.
- So, like 4.02, this driver loads only if A8h/A9h answer with register `00h` = `7xh` or `9xh`.

## Open questions

- None for the VT83C461: the driver that loads on that card is [VESA/IDE DOS DRIVER V1.5](../via-viaide-1.5/), which uses B4h/B8h/BCh.
