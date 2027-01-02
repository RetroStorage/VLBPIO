# VIC3_BLK.SYS 3.01 and $SUBINST.EXE: how the timing is set

Offsets in VIC3_BLK.SYS are file offsets (origin 0). Offsets in
$SUBINST.EXE are in its load image (the 200h-byte MZ header stripped);
`DS:` offsets are in its data segment, which starts at file offset 6860h.

## The chip code is 3.00's

The ports (`26h`, `2Ah`, `2Eh`, `34h`), the card number, the unlock, the ID
check, the PIC masking and re-initialisation, and the bus-clock test with
its 14 classes are the same code as VICMAIN.BIN 3.00 (see
[../../opus-vicx-3.00/notes/vicmain.md](../../opus-vicx-3.00/notes/vicmain.md)):
`21E1h`-`2231h`, `200Ah`-`2130h`. The class goes to word `1Eh`. A table at
`1FFCh` turns the class into the MHz shown: 4, 5, 6, 8, 10, 12, 16, 20,
25, 33, 40, 50, 66, 80. The CMOS byte `12h` (the BIOS drive types) is read
at `1C13h`.

## Command line (`1C33h`-`1D22h`)

| Switch | Effect |
|---|---|
| `/F` | word `1Ah` bit 0 |
| `/S` | clears word `1Ah` bit 0 |
| `/P` | word `1Ah` bit 6 |
| `/X` | word `1Ah` bit 7 |
| `/V` | word `1Ah` bit 1: leave the timing alone |
| `/Bn` | word `1Ah` bit n + 2, n = 0-3; `/B` alone sets bits 2-5 |
| `/Tdcxy` | four hex digits: drive d, bus class c, timing byte xy |

`/T`: the class is kept at `245Ch` (one for all drives, the last given),
the timing byte at `2458h` + d. x and y must each be 2 or more, or the
driver prints an error and ignores it.

## Timing (`1E1Fh`-`1EF2h`)

The driver's own table (`1D4Ah`) is looked up by bus class × 6 + PIO mode
× 2, as in 3.00. Its rows hold values only for classes 0-5 (up to 14 MHz);
classes 6-13 are all `FFFFh`. So on a VL-bus the table always gives the
slowest setting, and the speed comes from `/T`:

1. Registers `04h` and `05h` = the table's high byte, `08h` and `09h` =
   its low byte.
2. If `/T` gave a class and a byte for this drive and the class matches
   the measured one: register `04h` = the `/T` byte. Register `05h` = the
   `/T` byte too when it is slower than the table's (nibble sums compared);
   when the table's is slower but by less than × 1.5, `05h` keeps the
   table's; otherwise `05h` = the `/T` byte with each nibble × 1.5 (at most
   15).
   `04h` times reads and `05h` writes, as in 3.00.
3. If the class doesn't match, `/T` is ignored and the driver prints "The
   System frequency has been changed since the last setup".

## $SUBINST.EXE: the `/T` value

It writes `DEVICE = C:\OPUSVIC3\VIC3.SYS` into CONFIG.SYS, with
` /t%d%03x` for each drive (`1D2Ah`, format at `DS:04A8h`) and ` /b%d`.
The value is the bus class × 100h + a timing byte, from one of three
places:

- **DISKTAB.DAT** (`13A4h`-`150Bh`): each line is a model name and four hex
  digits, read as 50, 40, 33 and 25 MHz (`sscanf` at `139Ah` into
  `DS:0CD6h`, `0CD4h`, `0CD8h`, `0CDAh`). For the measured bus clock
  (25 MHz or less, 33, 40, else 50) the digit d becomes the byte
  `(d << 4) | (d + 1)`.
- **Its own table** when the model isn't listed (`1512h`-`158Eh`, copied from
  `DS:01A0h`): a digit d by bus clock and the drive's PIO mode, turned into
  a byte the same way. PIO 3 is used when IDENTIFY word 53 bit 1 and word 64
  bit 0 are set.

  | Bus | PIO 0 | PIO 1 | PIO 2 | PIO 3 |
  |---|---|---|---|---|
  | 25 MHz | 10 | 5 | 4 | 3 |
  | 33 MHz | 12 | 7 | 5 | 4 |
  | 40 MHz | 15 | 8 | 6 | 5 |
  | 50 MHz | 15 | 10 | 7 | 6 |

- **"Test-speed to Install"** (`1187h`-`11DFh`): the byte comes from a speed
  test (`0E66h`, run twice; not traced).

With d = 15, d + 1 doesn't fit in the low nibble and the byte comes out as
`F0h`, which the driver rejects (nibble 0), so it keeps the slowest table
setting.

## Reading the byte

If the high nibble is the active time and the low nibble the recovery
time, both in bus clocks (as the 3.00 table suggests), d gives a cycle of
2d + 1 clocks. DISKTAB's digits then give nearly the same time at every bus
clock, which is what a drive's own limit would look like:

| Drive | 25 MHz | 33 MHz | 40 MHz | 50 MHz |
|---|---|---|---|---|
| Conner CP30104H (7, A, B, C) | 15 clocks = 600 ns | 21 = 630 ns | 23 = 575 ns | 25 = 500 ns |
| Quantum LPS540A (3, 3, 4, 5) | 7 = 280 ns | 7 = 210 ns | 9 = 225 ns | 11 = 220 ns |

So lower digits ask for tighter timing. The own table gives, at 33 MHz:
750 ns (PIO 0), 450 ns (PIO 1), 330 ns (PIO 2), 270 ns (PIO 3), each
slower than the PIO limits (600, 383, 240, 180 ns). A fixed offset of a
clock or two on each nibble would fit these about as well; that can only be
told on a card.
