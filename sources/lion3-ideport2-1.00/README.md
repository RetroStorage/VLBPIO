# lion3-ideport2-1.00

**Status:** chip access traced (the chip check and the second-port switch); the disk code is only skimmed

## What it is

- **Device / hardware:** Lion3+ VL IDE card, its second IDE connector (170h)
- **Vendor:** unknown ("Lion3+"); the header names "PNYeung Apr 94"
- **Version:** "IDEPORT2.SYS 1.00", "Lion3+ 32-bit IDEPORT2 Hard Disk Driver Version 1.0"
- **Type:** DOS block device driver (attribute `0002h`, one unit byte; DOS 5 or later)
- **CPU / architecture:** 386 (32-bit registers in the transfer code)

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| IDEPORT2.SYS | 5588 | `06eab2a1699e6e6abf4dd160c909ebe864b95b59c43d5bdf7ba0ec1579db8a47` |

- **Source:** local collection `Retro\Drivers\VLB\lion3+_2.0`, with INSTALL.EXE, LION3.386 (Windows) and a LION3.SYS identical to the one in `lion3-lion3`
- **Entry point(s):** strategy `0177h`, interrupt `0182h`

## Tools used

`perl tools/triage.pl`, `tools/disasm.sh lion3-ideport2-1.00 IDEPORT2.SYS`.

## Summary of findings

Offsets are load-image offsets.

- **Chip check (`0F7Ch`):** the same config window as LION3.SYS (`0FB2h`: interrupts off, reads of `1F3h`, `1F2h`, `3F6h` x2, `1F2h` x2; `0FC6h`: a read of `1F5h` closes it and turns interrupts back on). Register 2 = `AAh`, 3 = `55h`, both must read back, and register 5 AND `E0h` = `60h`. The old values aren't put back. Its carry is the other way round from LION3.SYS: set when the card is there. Not found: "No Lion3+ VL IDE card".
- **The second port on (`01C3h`):** the window again, then register 6 read and written back with bit 7 set:
  ```
  out 1F0h,06h
  in  al,1F1h
  or  al,80h
  out 1F1h,al
  ```
  That's the only other chip access. No timing register is written: the drives at 170h run at whatever registers 2 and 3 (if those are the second port's) hold. LION3.SYS loads them by bus class (`CCh` to `33h`); this driver's own check leaves `AAh` and `55h` in them.
- **Ports:** a table at `015Dh`-`0174h`: `170h`-`177h`, `376h`, `377h`. Everything after the switch goes through the 170h task file.
- **Transfers:** polled, `rep insw` / `rep outsw` (16-bit, despite the name). No interrupt vector is hooked.
- **DOS drives:** it reads the partition table and each partition's BPB and mounts the partitions as its own drive letters ("First Mounted Drive is ...").

## Open questions

- Whether registers 2 and 3 time the second port's drives 0 and 1. A test: load this driver (it leaves `AAh` and `55h` there, 6 + 6 and 11 + 11 clocks if they count like registers 0 and 1), then time a drive at 170h as master and as slave with IDETEST `/P:2`.
- Register 4's other bits (LION3.SYS sets 2 bits per primary drive), for IORDY on the second port.
- LION3.386 and INSTALL.EXE, not examined.

## Files

- [disasm/IDEPORT2.SYS.raw.lst](disasm/IDEPORT2.SYS.raw.lst): raw ndisasm listing
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets
