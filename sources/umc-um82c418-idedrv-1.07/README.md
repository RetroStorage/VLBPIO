# umc-um82c418-idedrv-1.07

**Status:** commented (disasm/UM85C418F.SYS.commented.lst covers every routine, table and chip access)

## What it is

- **Device / hardware:** UM82C418 VL-bus IDE (file named UM85C418F)
- **Vendor:** UMC
- **Version:** 1.07, (C) 1993-06-10
- **File:** `UM85C418F.SYS`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `UM85C418F.TXT` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| UM85C418F.SYS | 5636 | `ed1a7dcb9afd7291c5660db44f30c93c08a63c1f96c5b6a3ab47201475c9f5fa` |
| UM85C418F.TXT | 3780 | `34a67090a89798a62c5c85b476d3328d2eced5e2af382ad07f2382e481a6a3c2` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute 8000h (character), strategy 00DAh, interrupt 00E5h, name/units: IDEDRV$ 

## Notes

- Same banner date and drive-info screen as umc-um82c871-idedrv. Has a drive model table (Conner, Maxtor, WDC, Quantum, Seagate).


## Findings from the code

Offsets are load-image offsets in the listing.

- **Chip access is write-only (`129Eh`):** `5Ah` to `108h` (unlock), index `D1h` to `108h`, one byte to `109h`, `A5h` to `108h` (lock). Nothing is ever read from `109h`, and there is no chip check.
- **The timing byte comes from a model table:** INIT compares the IDENTIFY model string with 28 entries at `0BEFh` (Conner, Maxtor, WDC, Quantum, Seagate; `1214h`). The entry's index picks a byte from `1051h` (`33h`/`34h`) or `106Dh` (`64h`/`65h`/`66h`).
- **Which table:** a CPU speed figure from a DIV loop timed on PIT channel 2 (`12E4h`): `005A4000h / ticks`, `0DACh` or more = fast CPU = the `64h`-`66h` table. It measures the CPU clock, not the VL-bus clock.
- **Two drives:** each nibble of `D1h` is the larger of the two drives' nibbles, so the nibbles are separate settings and larger is slower. They are probably active and recovery clocks (a guess). If either drive's model isn't in the table, `D1h` isn't written at all, and the jumper setting stays.
- **32-bit:** drive 0 is read with IDENTIFY twice, 16-bit into `04ACh` and 32-bit into `06ACh`. If the two differ, the driver uses `rep insw`/`outsw` (`[0120h]` = 1); otherwise it uses `rep insd`/`outsd`.
- **Which calls it handles:** only INT 13h AH=02h/03h, with READ/WRITE MULTIPLE (`C4h`/`C5h`) when the block size is above 1. The block size is IDENTIFY word 47; above 8 it is halved. AH=00h goes to the BIOS, then SET MULTIPLE is sent again. Everything else goes to the BIOS.
- **Small drives stay on the BIOS:** a drive with fewer than 3 x 65536 sectors (96 MB) is left to the BIOS (`[012Ch]`, `1108h`).
- **No IORDY or prefetch handling:** the driver has none.
- **Where errors go:** error codes are stored at 40:47 instead of 40:74 (`0347h`, `03C0h`), probably a slip.
- **Unreached code:** `15E6h` is a run-as-program entry (INIT, then TSR), and nothing reaches it.
- **Mislabelled data range:** `data-ranges.txt` marks `1050h`-`108Dh` as text, but INIT starts at `1089h` inside it.

## Files

- [disasm/UM85C418F.SYS.raw.lst](disasm/UM85C418F.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh umc-um82c418-idedrv-1.07 UM85C418F.SYS`)
- [disasm/UM85C418F.SYS.commented.lst](disasm/UM85C418F.SYS.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Test on a card: write `D1h` with the nibbles changed one at a time, and measure the data-port speed to pin down the meaning of each nibble.
