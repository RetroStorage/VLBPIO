# opus-vicx-3.01

**Status:** timing path traced in VIC3_BLK.SYS and $SUBINST.EXE ([notes/vic3blk.md](notes/vic3blk.md)); the rest not started

## What it is

- **Device / hardware:** Opus VIC-X VL-bus IDE card; the driver and installer call the chip "VIC-1" ("no VIC-1 found")
- **Vendor:** OPUS International, Inc.
- **Version:** V3.01, 1995 (README.BAT: July 18, 1995; driver © 1994)
- **Type:** DOS block device driver VIC3_BLK.SYS (installed as `C:\OPUSVIC3\VIC3.SYS`), VIC31.386 Windows driver, DDATAPI.SYS CD-ROM driver, Turbo C installers
- **CPU / architecture:** 16-bit real mode

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| $SUBINST.EXE | 47581 | `e6c47d92715e1e868ed24d9a536a2ec6a130eccd25f67ebca4f53cbd54ce64df` |
| DDATAPI.SYS | 28640 | `30d59a90eff957088da81df34a4cba6db95b6667df221d57ff7fd11bce85dba7` |
| DISKTAB.DAT | 2635 | `6fffb4b6794868773129f95f2d1e22678de23e33fd48f5a6799e17e60a4c3870` |
| INSTALL.EXE | 111060 | `a2109c74dea323ba0a199f48ea3782c749b8c348109595ad3ce496901313e40a` |
| INSTWIN.EXE | 43253 | `4eed7420291013ca378ca2074213856881592d020efeddebf0ae0559a7fc78da` |
| README.BAT | 7232 | `e4660cdf31cf0f49e7ad208907bdb8d62d42e2f0e27babcc4385b70c53095241` |
| VIC31.386 | 18614 | `acbde9e6c2575280b9971b57ec6aef2cb6e0c5d1d0c4f2f3bd51685a8bfb92a5` |
| VIC3_BLK.SYS | 12288 | `cee8b5a59eff9b7df12c1ae3cc085b3b7a1d5085dcc08689e50ad482b3e18183` |


- **Source:** archive `vlcb2-d2`
- **Load address:** origin 0 (device driver)
- **Entry point(s):** device header at 0: next FFFF:FFFF, attribute 0010h, strategy 00A8h, interrupt 00B3h, 1 unit, then "VIC-1", then version bytes 03h 01h

## Summary of findings

- **Same chip interface as 3.00:** the port table `26h`, `2Ah`, `2Eh`, `34h` (`1D36h`), the IDE base table (`1D3Ah`), the ID check and unlock (`21E1h`-`2231h`, the same code as VICMAIN `1C15h`), the bus-clock test with its thresholds (`2092h`), and timing writes to registers `04h`, `05h` (`1E52h`-`1EA0h`).
- **Timing from the command line:** the driver's own table (`1D4Ah`) is `FFFFh` (slowest) for every VL-bus clock. The speed comes from `/Tdcxy` (drive, bus class, timing byte), which $SUBINST.EXE writes into CONFIG.SYS from DISKTAB.DAT, from its own table by PIO mode, or from a speed test. A DISKTAB digit d becomes the byte `(d << 4) | (d + 1)`; lower digits are tighter timing.
- **Other switches:** `/F`, `/S`, `/P`, `/X`, `/V` (leave the timing alone), `/Bn`.

## Open questions

- What `/F`, `/P`, `/X` and `/B` do.
- $SUBINST's speed test (`0E66h`).
- LBA support on the primary channel (README.BAT); not traced.
