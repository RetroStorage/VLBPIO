# adaptec-flexidrv-2.14

**Status:** commented (disasm/FLEXIDRV.SYS.commented.lst covers every routine, table and chip access)

## What it is

- **Device / hardware:** AIC-25VL01 (VL-bus) / 25PC10 (PCI or VLB) IDE interface chips. The driver keeps the chip type at `[423Ch]`: 0 = 25VL01 (one banner says 25VL06), 1 = 25PC10 in VL-bus mode (ID echo `38h`+ at `0AD4h`/`34h`/`B4h`), 2 = 25PC10 in PCI mode (Appian `1097:0038`, found with config mechanism #2). Each has its own banner and init message. See docs/CHIP-ID.md. The vendor manual gives the IDE configuration ports as fixed at `B4h`, `B8h`, `BCh`
- **Vendor:** Adaptec, Inc.
- **Version:** 2.14, (C) 1992-1995
- **File:** `FLEXIDRV.SYS`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `FLEXIDRV Manual.pdf` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| FLEXIDRV Manual.pdf | 573550 | `9bb5c73a0eb329f6b2d4d778065b7b9e57e51ef737d610cfff857ff17d26388d` |
| FLEXIDRV.SYS | 18184 | `87c25de6cd16041e16445db5c3e7f9773dd8cf059efd774e1065a1b05468372a` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute A000h (character), strategy 0892h, interrupt 089Dh, name/units: AICFLEXI

## Notes

- Easter egg near the end of the file: the string "So, why are you poking around inside my code????" repeated 18 times.
- One driver covers the AIC-25VL01 (VL-bus) and the 25PC10 in either VL or PCI mode; it prints a different banner for each.


## Findings from the code

Offsets are load-image offsets. These add to, and in places correct, [notes/switches.md](notes/switches.md) and [notes/adi2-registers.md](notes/adi2-registers.md).

- **Detection (`3A02h`):**
  - It looks for PCI first, with config mechanism #2 (`10h` to `CF8h`, devices `C000h`-`CF00h`, `1097:0038`; config `40h` bit 0 = enabled), then the VL-bus ID echo.
  - After each access it writes `FCh` to the ID port to deselect the chip (`3BA2h`). In PCI mode it writes `FCh` to `Cx00h` and then sets `CF8h` = 0.
- **The PIC check (`3BF7h`/`3C67h`):** before any access at `34h` or `B4h` (not `0AD4h`), the driver checks whether `35h`/`B5h` follow the PIC masks. If they do, it masks all IRQs and afterwards sets both PICs up again (ICW1 `11h`, vectors `08h`/`70h`) and restores the masks. common/detect.c instead skips base `34h` in that case.
- **Register access on the 25PC10:** after each write, the driver does a dummy word read of the same port. In PCI mode, register n is at the config offset in the table at `4358h` (e.g. 3 `48h`, 4 `50h`, 1Ch `80h`, 23h `4Ch`).
- **Bus clock (`379Fh`):**
  - The measurement first writes 0 to chip registers 2-0Fh. The 25PC10 counts clocks in register `1Ch` over 500 us (3 = start, 2 = stop, a guess), with register `10h` bit 0 clear and set, and keeps the faster setting. The 25VL01 times 838 reads of `1F7h`.
  - Only 30 ns (a result of 28-35) or 20 ns comes out.
  - With `noinit`, registers 2-0Fh are left at 0 after the measurement, unless `b=` is given.
- **Data-port width (`3EBBh`):** on the 25PC10 it comes from register `10h` bit 7 (set = 16-bit), with no data test. On the 25VL01 the driver compares a 16-bit and a 32-bit IDENTIFY.
- **Read ahead (`1778h`):** register 6/`0Bh` is written 0 (read ahead off) only for PIO 0 (mode entry byte `+0Dh` = 0). For every other mode the image's `82h` stays.
- **IORDY and drive modes:**
  - PIO 3-5 are used only if IDENTIFY word 49 bit 11 (IORDY supported) is set. No chip IORDY bit is changed: register 1 stays `21h`.
  - Right after IDENTIFY, each drive gets SET FEATURES `03h` with its highest word-64 PIO mode (`0B5Fh`), whatever mode is chosen later.
- **DMA:**
  - When SET FEATURES fails for a single-word DMA mode taken from word 52, a test READ DMA of sector 1 decides (`1302h`).
  - The DMA write path (`0722h`) waits for alternate-status bit 0 before DRQ. On a plain drive this would time out after about 1 s, so the 25PC10 probably sets that bit (not known).
- **Dead code:**
  - `verbose` has no effect: its print routine `4204h` is never called.
  - The "turbo switch" warning is never shown: `[4241h]` is only ever set to 0.
  - The "configuration changed" and "overridden to use identify data / command line values" messages are unreachable (`0F95h`-`0FA8h`).
  - So are the "not responding" and "IDE hard disks only" failures (`1046h`, `104Eh`). Only the "bad parameters" warning is printed.
- **Translation:** the driver uses a BIOS interface (INT 13h AX=`F900h`/`E000h`, CX=`1234h` reply; which BIOS is not known) or a translated FDPT. For drive 1 the FDPT path stores the heads and sectors one byte low (`0DB5h`), a slip.
- **Interrupts and transfer size:** the driver hooks IRQ 14 (INT 76h) itself. Requests are limited to 128 sectors (127 if the buffer is not paragraph-aligned).
- **Mislabelled data ranges:** `data-ranges.txt` is off by a byte at `14DEh` (a data byte before code), `379Eh`, `3A02h` (taken into the instruction at `39FFh`) and `4233h`.

## Files

- [disasm/FLEXIDRV.SYS.raw.lst](disasm/FLEXIDRV.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh adaptec-flexidrv-2.14 FLEXIDRV.SYS`)
- [disasm/FLEXIDRV.SYS.commented.lst](disasm/FLEXIDRV.SYS.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Update notes/switches.md for `verbose`, the "overridden" messages and the turbo warning (all dead code, see above).
2. Test the 25PC10 register `1Ch`/`10h` clock counter and alternate-status bit 0 in DMA writes on a card.
