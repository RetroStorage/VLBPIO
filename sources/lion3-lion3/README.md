# lion3-lion3

**Status:** commented (every routine, table, data area and chip access commented in `disasm/LION3.SYS.commented.lst`)

## What it is

- **Device / hardware:** Lion3+ VL IDE card
- **Vendor:** unknown ("Lion3+")
- **Version:** "32 Bit Access Driver Version 1.5" / "LION3+ ... Version 1.0"
- **File:** `LION3.SYS`, DOS device driver

No vendor documentation in the collection.

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| LION3.SYS | 5729 | `3837a01d7559ff75a8f5cdfab41063a86dfc0afc366cbcf0aa1395b8ad9779bc` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute 8000h (character), strategy 0016h, interrupt 0021h, name/units: LION3$  

## Notes

Found while commenting the listing (offsets are load-image offsets).

- **Chip access (`1241h`-`126Ch`).** Interrupts off, reads of `1F3h`, `1F2h`, `3F6h`, `3F6h`, `1F2h`, `1F2h` open a config window: index to `1F0h`, data at `1F1h`. A read of `1F5h` closes it and interrupts go back on.
- **Chip check (`1393h`).** Register 2 = `AAh`, register 3 = `55h`, both must read back, and register 5 AND `E0h` must be `60h`. The old values aren't put back (INIT rewrites them). Not found: "No Lion3+ VL IDE card", nothing hooked, but the break address is still `0F6Eh`, so 3.9 KB stays resident.
- **Switches (`12ECh`).** `/MC:n` and `/MD:n` set the mode (0-3) of drive 0 and drive 1. Without them the mode is "auto". `/W:D` (the default) installs the INT 13h driver and sets the timing, while `/W:W` sets the timing only. `/T` allows the PIO 3 raise with two drives. Anything else prints "Invalid parameter in Config.sys" and parsing stops.
- **Auto mode.** IDENTIFY word 51 high byte (the PIO mode), raised to 3 when word 64 low byte is `01h`. With two drives the raise happens only with `/T` (`0A5Fh`). Auto mode 3 also sends SET FEATURES `03h`, count `0Bh` (PIO 3 with IORDY flow control, `127Eh`), and doesn't wait for the result.
- **Bus-speed class (`10D1h`).** Registers 0, 1 and 4 = `00h`, 5 = `60h`, 7 = `0Fh`. Then it counts 16 KB `rep outsw` bursts to `1F0h`, with no command issued, over 9 timer ticks (about 0.5 s). Up to `20h` bursts is class 0, up to `2Bh` class 1, up to `37h` class 2, up to `40h` class 3, and above that class 4.
- **Timing registers (`1132h`-`11BCh`).** Index = class x 4 + mode:

  | Register | Source | Class 0 | 1 | 2 | 3 | 4 |
  |---|---|---|---|---|---|---|
  | 0 (drive 0), 1 (drive 1) | `152Ch`, modes 0-3 | CC DF EF EF | BA CE CF EF | B6 CC DE DE | 66 B9 CE CE | 33 98 BD CE |
  | 4, bits 0-1 drive 0, bits 2-3 drive 1 | `1540h`, modes 0-3 | 0 0 2 3 | 0 0 2 2 | 0 0 1 3 | 0 0 0 1 | 0 0 0 1 |
  | 5 | `1554h` | 78 | 76 | 76 | 70 | 70 |
  | 2 and 3 (same value) | `1559h` | CC | BA | B6 | 66 | 33 |

  Then register 6 = `60h` and register 7 = `00h`. A higher mode gives larger values and a faster bus gives smaller ones, so a larger value looks like a shorter cycle. What each nibble means isn't known.
- **Transfers.** Reads always use `rep insd` (`03E1h`, `0C2Fh`), and writes always use `rep outsw`. There's no 32-bit test and no switch. Commands are interrupt-driven: INT 76h goes to `0072h`, and the driver waits through INT 15h AX=9000h and 40:8E.
- **Block mode.** At INIT the driver sends IDENTIFY through its own INT 13h AH=`DEh` AL=`00h`. A drive whose word 64 low byte isn't `01h` gets word 47 forced to `0101h`, so block mode is off for it. SET MULTIPLE (`0B9Dh`) puts log2 of the block size in 40:77, low nibble for drive 0 and high nibble for drive 1. Reads and writes of more than one sector then use READ/WRITE MULTIPLE (`0BD4h`, `0C43h`).
- **FDPTs.** The driver builds them from IDENTIFY at 0000:0300 and 0000:0310 and points INT 41h and INT 46h there. Cylinders are capped at 1024 in AH=08h, and DH AND `0Fh` goes to the drive as the head.
- **Stepping aside.** If DOS's saved INT 13h vector at 0070:00B4 changes after INIT, every call goes to the previous INT 13h (`0091h`).
- **Not called:** a block-mode benchmark that would turn block mode off below 1.0 % gain (`0DD7h`-`0F6Ch`), and the helpers at `11C4h`, `11F1h`, `1225h` and `129Fh`. AH=`DEh` AL=`01h` (power commands) checks BL against a list without ever advancing the pointer, so any BL other than `00h` loops forever (`0D3Ch`).

## Files

- [disasm/LION3.SYS.raw.lst](disasm/LION3.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh lion3-lion3 LION3.SYS`)
- [disasm/LION3.SYS.commented.lst](disasm/LION3.SYS.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Test the register values on the card: what the nibbles of registers 0, 1 and 5 count.
2. `data-ranges.txt` is still the auto-detected one. The commented listing marks where it is wrong (text at `1437h`-`1470h`, tables at `1526h`-`155Dh`).
