# PROMISE.SYS 3.3: DMA, speed levels and chip variants

Offsets are load-image offsets in [../disasm/PROMISE.SYS.raw.lst](../disasm/PROMISE.SYS.raw.lst).

## DMA transfers: drive to controller only

The driver issues the ATA DMA commands to the drive, but moves the data
between the controller and memory with PIO. The DMA runs between the drive
and the Promise chip, not to system RAM.

| Step | Read (`054Ch`) | Write (`062Fh`) |
|---|---|---|
| ATA command | `C8h` READ DMA (`056Bh`) | `CAh` WRITE DMA (`063Bh`) |
| Wait for the chip | Promise register 7 (index `1F8h`←`07h`, data `1F9h`): bit 4 = done/error, bit 1 = sector ready | Same register: bit 4 = done/error, bit 0 = ready for data |
| Data to/from host | `rep insd` (32-bit I/O) or `rep insw` from `1F0h`, 512 bytes per sector (`05D2h`) | `rep outsd` / `rep outsw` to `1F0h` (`06A5h`) |

## Putting the drive into multiword DMA (`3C20h`)

The drive is set up with ATA SET FEATURES (`1F7h`←`EFh`), feature `03h`
(set transfer mode, written to `1F1h`):

1. `3BE1h`: sector count `01h` (PIO default mode, IORDY off).
2. Then, depending on the DMA level:
   - **Levels 7 and 8:** sector count `21h` = **multiword DMA mode 1**.
   - **Levels 0–6:** nothing more is sent.

   The code sets up a mode 0 value (`20h`) for levels 0–4, but levels 0–6
   skip the command before it is sent. **The driver never sends `22h`
   (multiword DMA mode 2).**
3. The controller side is then set from the speed table (below), through
   Promise registers 2n/2n+1 at `1F8h`/`1F9h`.

If the command times out, the driver reads port `101h` (`3C6Ch`).

The PIO path (`37CBh`) sends sector count `0Bh` (PIO mode 3 with IORDY),
or `0Ch` (PIO mode 4) when the bus-speed class is above 2.

## Automatic level selection from IDENTIFY

When no `/D` or `/M` switch is given, the levels come from the drive's IDENTIFY data.

DMA level, from word 65 (minimum multiword DMA cycle, `2F2Ah`). If word 65 is 0, the level isn't changed.

| Word 65 (ns) | ≤120 | ≤140 | ≤160 | ≤180 | ≤200 | ≤220 | ≤240 | >240 |
|---|---|---|---|---|---|---|---|---|
| DMA level | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |

PIO level, from word 67 (minimum PIO cycle without IORDY, `2FADh`):

| Word 67 (ns) | ≤180 | ≤240 | ≤270 | ≤300 | ≤390 | ≤480 | ≤510 | ≤600 | >600 |
|---|---|---|---|---|---|---|---|---|---|
| PIO level | 8 | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |

So the PIO levels are spaced by cycle time:
- Level 8 is ≤180 ns (PIO 3); the README also calls it "MODE 3".
- Level 7 is ≤240 ns (PIO 2).
- Level 4 is ≤390 ns (about PIO 1).
- Level 1 is ≤600 ns (PIO 0).

## PIO levels on the chip (`34D5h`)

The PIO level of each drive (`/D0:n`, `/D1:n` or the IDENTIFY table above) goes to the config-mode registers, with no branch on the chip type:

1. **Levels 0–7:** the 3-bit field of `1F3h`, bits 0–2 for drive 0 and 3–5 for drive 1 (`2E72h`, `3355h`). The 1F3h write (`34E0h`) sets bit 7 unless both fields are 7, or drive 1's is 0 and drive 0's 7; a field at 7 with bit 7 set is written as 6. On Douglar's PDC20230-C bit 7 made no difference.
2. **Level 8:** field 7, and the level is kept at `[1FC8h]` (drive 0) / `[1FC9h]` (drive 1). After the `1F3h` write and `1F2h` \|= `01h`, still in config mode, the driver sets `1F4h` bit 6 for drive 0 and bit 7 for drive 1 (`353Ch`–`3554h`), then leaves with `in 1F5h`.
3. **The drive:** for level 8 the driver sends SET FEATURES `03h` with `0Bh` (PIO 3, IORDY), or `0Ch` (PIO 4) when the bus-speed class is above 2 (`37CBh`).

At start-up `2AFFh` clears `1F4h` bits 3–7. VLBPIO's levels 3–5 on a PDC20630 are this level 8.

## IORDY: `/D0:A` and `/D1:A`

The README lists `A` as "IORDY indicator" next to the PIO levels 0–8. What the code does with it:

1. **Parsing (`3AB1h`).** A scan of its own looks for `/D0:` or `/D1:` followed by `A` or `a`. The `D` is compared only with upper case `D`, as in the 0–8 parser (`32E7h`), so `/d0:a` is ignored unless DOS hands the line over upper-cased. The 0–8 parser takes only the digits, so it never sees the `A`.
2. **Western Digital drives are left out (`3D62h`).** If the drive's IDENTIFY model starts with "WD", the `A` is dropped and the drive gets the automatic level from IDENTIFY (`2C51h` → `2DDBh`), as with no switch.
3. **The drive and the chip (`3CA0h`).** It calls `37CBh`: SET FEATURES `03h` with count `0Bh` (PIO mode 3 with IORDY), or `0Ch` (PIO 4) when the bus-speed class is above 2, the same call as level 8. Then, in config mode, it sets `1F4h` bit 4 for drive 0 or bit 5 for drive 1 (`((drive & 1) + 1) << 4`) and leaves with `in 1F5h`. If config mode can't be entered, the driver goes on to the 0–8 parser, which ignores the `A`.
4. **No DMA (`3C7Ah`).** It clears the drive's byte at `211h`/`212h`. `34B5h` loads that byte from IDENTIFY word 49 bit 8 (DMA supported), and the I/O path at `0345h` uses DMA only when it is 1. So an `A` drive always runs PIO.
5. **Speed field 1.** The drive's 3-bit field in the `1F3h` image at `[1FBCh]` is set to 1 (bits 0–2 for drive 0, 3–5 for drive 1): one step above the slowest. `[1FCAh]`/`[1FCBh]` is set to 1, and the start-up banner shows the speed as "A" (`3147h`).

So `1F4h` bits 4 and 5 go with the drive's IORDY mode and are probably the chip's IORDY enable. With them set, the slow field-1 timing may be only a base that the drive stretches with IORDY, or the chip may then time the cycle from IORDY alone. Not tested: write field 1 with and without bit 4 on a PDC20630 and compare the data-port time.

Level 8 is the other `1F4h` user: bits 6 and 7, with field 7 and the same SET FEATURES.

## Bus-speed class and DMA timing tables

At start-up (`3839h`–`38B1h`) the driver times a burst of `outsb` with
PIT channel 2 and sorts the result into a class at `[1FBEh]`:

| Timer ratio | ≤1Dh | ≤24h | ≤2Dh | larger |
|---|---|---|---|---|
| `[1FBEh]` | 1 | 2 | 4 | 8 |

The class picks one of four 9-entry word tables (one word per DMA level 0–8).
They are written to `1F8h`/`1F9h` registers 2n and 2n+1 only for a drive the
driver runs in DMA (`2D13h` → `3B82h`, indexed by `[1FCCh]`/`[1FCDh]`), so PIO
doesn't use them:

| Class | 1 | 2 | 4 | 8 |
|---|---|---|---|---|
| Table | `2A8Eh` | `2AA0h` | `2AB2h` | `2AC4h` |

## Detection: config-mode unlock (`0AD4h`)

`in 1F5h`; `1F2h` ← (`in 1F2h` | `80h`); (cli) `in 1F2h`; `in 3F6h` ×2; `in 1F2h` ×3. Bit 7 of the last `1F2h` read clear = config mode entered (Promise present). Bit 7 still set = no Promise; write `1F2h` & `7Fh` back. In config mode `1F3h` holds 3-bit timing fields per drive and `1F4h` holds enable bits. `in 1F5h` leaves config mode. Every chip access goes through this routine, so failing it is how the driver finds there's no Promise chip.

The driver uses two register sets:
- **Config mode:** 3-bit timing per drive in `1F3h`, written from `[1FBCh]` at `34D5h`, and enable bits in `1F4h`.
- **Index/data pair at `1F8h`/`1F9h`:** 16-bit timing words, and register 7 for transfer status.

Both are used in the same start-up path; there's no branch between them.

## No separate logic per chip

There is no chip ID read and no branch on the chip type:
- The only variant switches are the bus-speed class at `[1FBEh]` and the 32-bit I/O flag at `[203h]`.
- The same code would run on a PDC20230C or a PDC20630, or on any Promise chip with the same register 7 / 2n,2n+1 layout.
- A jumper-only PDC20230B has no software timing for this driver to program.

## Outside reference: Petr Soucek's Promise pages (2000)

These pages are at `http://www.ryston.cz/petr/vlb/` (`pdc20230b.html`, `pdc20230c.html`, `pdc20630.html`), and they agree with the code above. This summary is in our own words.

- **PDC20230-B** ("TurboChip B"):
  - It has no config mode, and its speed is set by jumpers to 0, 1 or 2.
  - **Detection:** write `55h` to `1F2h`, then read it three times. The third read returns `00h`; other controllers return `55h`. PROMISE.SYS has the same check at `2D3Bh`, but nothing in 3.3 jumps to it.
  - The same three reads are needed as a "VLB sync" before 32-bit I/O.
- **PDC20230-C** ("VG3", "TurboChip C"):
  - It uses the config-mode unlock above. Its jumpers give speeds 2, 4 or 6.
  - **`1F3h`:** bits 3–5 are the master speed and bits 0–2 the slave speed (0–7). Bit 6 is the bus clock: 1 for 33 MHz or slower.
    - **Measured on Douglar's PDC20230-C, 2026-11-15, 33 MHz bus, drive as master: the fields are the other way round.** `47h` and `7Fh` gave the same data-port time (291 ns per word) and `C1h` gave 619 ns, so bits 0–2 are the master. IDETEST and VLBPIO now read them that way.
    - Bit 6 is confirmed: level 7 gave 380 ns per word with it clear (`BFh`) and 291 ns with it set (`FFh`, `7Fh`). The chip powers up with it clear (`80h`); PROMISE.SYS sets it. Bit 7 made no difference.
  - Speeds 0–7 run from 630 ns to 240 ns at 33 MHz (21 down to 8 clocks), and from 620 ns to 240 ns at 50 MHz.
  - `1F2h` bit 6 = 1 sets both drives to maximum speed. PROMISE.SYS 3.3 never sets it: its only `1F2h` writes are the unlock's `|= 80h` (`0ADCh`), `|= 01h` before leaving config mode (`352Dh`), and `& 7Fh` afterwards or when the unlock fails (`0AC9h`, `0AFAh`). VLBPIO level 5 sets it, to try it.
- **PDC20630** ("VG4"):
  - It uses the same unlock and the same `1F3h` speed field.
  - **`1F4h`:** bit 3 turns on the `1F8h`/`1F9h` index/data pair. Bits 5 and 4 are per-drive transfer-mode bits: PROMISE.SYS sets bit 4 (drive 0) or bit 5 (drive 1) for `/Dn:A`, its IORDY setting (above). Bits 7 and 6 are set for drive speed level 8.
  - **`1F8h`/`1F9h` registers:** 0 and 1 hold the master's timing, 2 and 3 the slave's, and 7 is the status register. A read of `1F8h` returns the selected index in bits 0–2.
  - The page lists multiword DMA 2 support. PROMISE.SYS 3.3 only ever sets the drive to mode 1 (see above).
