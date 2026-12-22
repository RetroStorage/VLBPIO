# umc-um82c871-bios

**Status:** triaged (what the ROM does and doesn't do is established)

## What it is

- **Device / hardware:** UMC UM82C871 VL-bus IDE card ("VESA SUPER I/O Card"), Douglar's UM8671 card
- **Vendor:** UMC, (C) 1992, dated 6/8/1993
- **Version:** "GCW757VL VESA local bus IDE BIOS", "TEST ROM FOR UM82C871"
- **Type:** option ROM, 16 KB (`55 AA 20`), checksum 00h
- **CPU / architecture:** x86 real mode, 386 instructions (`rep insd`)

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| HDS.BIN | 32768 | `6b042e007af6561b5cdd8af16124b1214885513fa46f844fccbf42b653e6d75d` |
| UM82C871.ROM | 16384 | `4bba7d86903060cd8e1b036c143d7c3969182ca54929fd5ce3981aa4dcb0e88b` |

- **Source:** supplied by Douglar (2026-11-13) with the card's driver. The driver's README calls `HDS.BIN` the EPROM image.
- **Dump layout:** the ROM is the first 16 KB; the second 16 KB is zeros. `UM82C871.ROM` is the first 16 KB, cut out with `dd`.
- **Load address:** option-ROM segment (offset 0)
- **Entry point(s):** `0003h` → `jmp 0091h`

## Tools used

`tools/disasm.sh umc-um82c871-bios UM82C871.ROM` (entry point `3`)

## Summary of findings

- **The same code as the driver** [UM82C871F.SYS](../umc-um82c871-idedrv/) (IDEDRV.SYS): the same F5 setup screen, the same "VESA Card Error !!" and multi-sector prompts, the same settings sector on disk.
- **No chip registers.** Ports used: the IDE task file and `3F6h`, the PICs, the timer (`61h`). `DX` = `80h`/`81h` are BIOS drive numbers; `2020h` is a pair of spaces, not a port.
- **Card check (`00BDh`):** IDENTIFY of drive 80h read with `rep insw`, again with 32-bit `rep insd`, and the two compared (`repe cmpsw`, then `jnc`, as in the driver). That tests the 32-bit data path; it doesn't identify the chip.
- **Signature table at `0653h`:** "GCW757VL" written column-wise, 16 copies of each letter.

So IDETEST can't name a UM82C871: there is nothing on the chip to read.

## Open questions

- What "GCW757VL" stands for (the card's model number?).
