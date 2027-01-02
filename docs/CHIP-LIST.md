# Full VL-bus IDE chip list

One row per chip; the details for each are in its own section below.

- **PIO:** the fastest PIO mode the chip supports (as in its Fastest mode line below); MWDMA = the chip also does multiword DMA; ? = not known
- **Config:** how the timing is set: Jumper, Software (a driver or the BIOS setup), Both, None (no driver or setup utility found), or Unknown (nothing known about how it is set).
- **Read** and **Write:** the fastest pass, in KB/s, of IDETEST's raw test in a run that passed verify, with a CompactFlash card. The raw test reads and writes the IDE ports directly, without interrupts; the file test is slower because of DOS and INT 13h overhead. Blank = not tested yet.
- **Latency:** IDETEST's average random read, in ms.
- **32-bit:** a percentage: how much faster 32-bit reads of the data port were than 16-bit, in IDETEST's data-port test at the card's best setting; Y = 32-bit data-port transfers worked, with no IDETEST figure; N/A = 32-bit transfers aren't available; ? = not known; †, ‡ and ⹋ = see the notes under the table.
- **Prefetch:** a percentage: how much faster IDETEST's raw-test reads (1.4 MB or more, sequential) were with read prefetch (read ahead) on than off, at the card's best setting; Y = the chip has a prefetch setting, not yet compared that way; Fails = with it on, reads failed verify or the machine hung; N = no prefetch setting (also where no driver, BIOS, datasheet or other source shows a way to turn it on).
- **Extra:** not a speed but what links cycle time to speed: the bus clocks a 32-bit read takes beyond its two cycles, as extra/gap. The first is added to every read; the second is the shortest wait between two reads. 0/0 = all of the cycle time turns into speed. Measured, with prefetch as VLBPIO leaves it; blank = not measured, – = doesn't fit. [Cycle time and speed](#cycle-time-and-speed) has the formula and the other prefetch state.

| Name | PIO | Config | Read § | Write § | Latency § | 32-bit | Prefetch | Extra |
|---|---|---|---|---|---|---|---|---|
| [Adaptec AIC-25PC10](#adaptec-aic-25pc10) | MWDMA | Software |  |  |  | ? | Y |  |
| [ADD2 DW729](#add2-dw729) | PIO-3 | Software | 6640 | 5523 | 0.36 | N/A † | Fails | – |
| [Appian ADI/2](#appian-adi2) | PIO-4 | Software | 9106 | 10165 | 0.41 | +52% | Y | 2/8 |
| [Atronics IDE-2015PL](#atronics-ide-2015pl) | PIO-4 | Software | 7480 | 7124 | 0.35 | +421% ‡ | N | 0/0 |
| [Chaintech CT9000](#chaintech-ct9000) | PIO-3 | Jumper | 5694 | 5005 | 0.24 | +22% | N | 3/0 |
| [CMD PCI0640B](#cmd-pci0640b) | PIO-4 | Software | 10021 | 9441 | 0.40 | +90% † | Y | 0/12 |
| [DTC 805](#dtc-805) | PIO-2 | Jumper | 5754 | 5195 | 0.37 | +15% | N | 2/0 |
| [GoldStar GM82C711](#goldstar-gm82c711) | PIO-2 | Jumper | 5169 | 4676 | 0.37 | +25% | N |  |
| [GoldStar GM82C712](#goldstar-gm82c712) | PIO-2 | Jumper | 5082 | 4634 | 0.38 | +25% | N |  |
| [Holtek HT6560A](#holtek-ht6560a) | PIO-4 | Both | 9213 | 8671 | 0.43 | +46% | Y | 0/0 |
| [Holtek HT6560B](#holtek-ht6560b) | PIO-4 | Both | 7618 | 9249 | 0.45 | +50% | Y | 0/5 |
| [Lion 3+](#lion-3) | PIO-4 | Both | 8632 | 11799 | 0.33 | +56% | N | 9/0 |
| [Mach Speed GTK6189](#mach-speed-gtk6189) | PIO-1? | None |  |  |  | ? | N |  |
| [OPTI 82C611](#opti-82c611) | PIO-3 | Both |  |  |  | ? | N |  |
| [OPTI 82C611A](#opti-82c611a) | PIO-4 | Both | 12292 | 11411 | 0.20 | +89% | +36% | 0/0 |
| [Opus Op VIC1](#opus-op-vic1) | PIO-2? | Software |  |  |  | ? | N |  |
| [Opus Op VIC3](#opus-op-vic3) | PIO-2? | Software |  |  |  | ? | N |  |
| [PiC 1288A-125](#pic-1288a-125) | PIO-2 | Jumper | 3552 | 3243 | 0.62 | N/A | N |  |
| [Promise PDC20230B](#promise-pdc20230b) | PIO-3 | Jumper | 4262 | 4132 | 0.39 | -2% † | N |  |
| [Promise PDC20230C](#promise-pdc20230c) | PIO-4 | Software | 9956 | 8566 | 0.19 | +48% | N | 0/0 |
| [Promise PDC20630](#promise-pdc20630) | MWDMA | Software | 11721 ⹋ | 9665 ⹋ | 0.20 | +28% | N | 0/0 |
| [QDI Vision 5500](#qdi-vision-5500) | PIO-2? | Unknown | ? | ? | ? | ? | N |  |
| [QDI Vision 6500](#qdi-vision-6500) | PIO-3 | Software | 7659 | 6863 | 0.33 | +29% | N | 0/9 |
| [QDI Vision 6580](#qdi-vision-6580) | PIO-4 | Software | 10143 | 10109 | 0.20 | +59% | +20% | 0/3 |
| [SIS 83C601](#sis-83c601) | PIO-3 | Software | 6830 | 4643 | 0.35 | +35% | Fails | 2/0 |
| [SIS 83C611](#sis-83c611) | PIO-3 | Software | 6490 | 4333 | 0.35 | +28% | +0% | 4/0 |
| [SIS 85C407](#sis-85c407) | PIO-2? | Software |  |  |  | ? | N |  |
| [Tans TS8310](#tans-ts8310) | PIO-1? | Unknown |  |  |  | ? | N |  |
| [Tans TS8310A](#tans-ts8310a) | PIO-1? | Unknown | 2293 | 2153 | 0.50 | +4% | N |  |
| [UMC UM82C871F](#umc-um82c871f) | PIO-3 | Jumper | 5514 | 4841 | 0.38 | +26% | N | 8/0 |
| [UMC UM85C418F](#umc-um85c418f) | PIO-2 | Jumper | 3787 | 3577 | 0.40 | +17% | N | 6/0 |
| [UMC UM8672F](#umc-um8672f) | PIO-3 | Software | 6076 | 5556 | 0.34 | +32% | N | 2/11 |
| [VIA VT82C496G](#via-vt82c496g) | MWDMA | Software |  |  |  | ? | Y |  |
| [VIA VT83C461](#via-vt83c461) | PIO-4 | Software | 12951 | 10990 | 0.43 | +88% | +45% | 0/9 |
| [Winbond W83759AF](#winbond-w83759af) | PIO-3 | Software | 5759 | 5297 | 0.37 | +49% | Fails | 11/0 |
| [Winbond W83759F](#winbond-w83759f) | PIO-2 | Jumper | 3761 | 3371 | 0.42 | +25% | N | 3/0 |

§ Measured on OPTi 495sx MV008 Motherboard, fastest RAM, AMD 486DX4-133Mhz, 33 MHz VL bus

† 32-bit transfers need to be unlocked first:

- **ADD2 DW729:** register `87h` bit 4 should turn on 32-bit transfers, but it hasn't been stable and may have left CF cards ATA-locked. See [its section](#add2-dw729).
- **CMD PCI0640B:** prefetch must be enabled (`51h` bits 6/7 clear) to use 32-bit reads. Hardware bugs exist when multitasking. See [its section](#cmd-pci0640b).
- **Promise PDC20230B:** a complicated unlock that needs INT 13h changes, and no speed gain. See [its section](#promise-pdc20230b).

‡ Atronics IDE-2015PL: 16-bit transfers seem to run at ISA speeds, and so the gain going to 32-bit is very large. At its fastest setting, 16-bit reads took 1,192 ns per word (1,639 KB/s) and 32-bit reads 458 ns per dword (8,523 KB/s) (2015-CF4). See [its section](#atronics-ide-2015pl).

⹋ Promise PDC20630: Read and Write are with multiword DMA 1 (IDETEST's raw test, READ/WRITE DMA at PROMISE.SYS's DMA level 7), not PIO. The data still crosses the VL bus by 32-bit PIO from `1F0h`; the DMA runs between the drive and the chip. The best PIO raw read was 8,462 KB/s (iCF4000, VLBPIO level 3). See [its section](#promise-pdc20630).

## Timing by bus speed

What VLBPIO's levels 0–5 set on each software-programmable chip, on a VL bus of 25, 33.3, 40 and 50 MHz (one clock = 40, 30, 25 and 20 ns). Both drives get the same setting.

- **Units:** `clk` is a count of VL-bus clocks, `ns` is time. A count of clocks is worth less time on a faster bus: 4 clk is 160 ns at 25 MHz and 80 ns at 50.
- **Each cell:** the setting, then the cycle it gives, in clocks and under that in ns. `5+8: 13 clk, 390 ns` is active 5 clk and recovery 8 clk, a cycle of 13 clk, which takes 390 ns at 33.3 MHz. On the OPTi the address setup comes first (`2+5+6`). `speed`, `wait` and `PIO` are the chip's own setting numbers, not clocks.
- **The cycle** is the shortest one the drive can see, so it shows whether a setting is safe for the drive, not how fast the chip is. On most chips it is active + recovery; the notes say where it isn't.
- **Don't compare chips by their cycles.** Most chips add clocks of their own between transfers, from none on the Promise chips to 9 and more on others. [What a 32-bit read really takes](#what-a-32-bit-read-really-takes) has the measured times.
- **Reads with prefetch off** often run about 2 clocks longer than the cycle given at short recoveries (VIA, QD6580, HT-6560A, Winbond, OPTi, ADI/2, UMC; the Lion3+ too).
- **`~`** marks an estimate, and **`!`** a cycle under PIO 4's 120 ns: high risk.
- **How the levels are worked out:** level 0 is the most clocks the chip takes, level 5 the fewest. Levels 1–4 are PIO 1–4: the ATA active time rounded up to whole clocks, and recovery the rest of the ATA cycle, both then held inside the chip's range. A cycle also counts as reaching a PIO mode when it is the mode's cycle rounded up to whole clocks (390 ns for PIO 1 at 33 MHz).
- **What has been timed:** nearly every chip at 33.3 MHz, most at 25 MHz too, and the VIA VT83C461 at 40 MHz. A setting's cycle counted the same clocks at each speed on all of them, so the other speeds are worked out from the clocks. Nothing has been timed at 50 MHz.
- **Cycle, not throughput:** a 16-bit transfer moves 2 bytes per cycle, so 240 ns is at most 8.1 MB/s and 120 ns 16.3 MB/s; no chip got near that at its fastest cycles. A 32-bit transfer is two cycles on the IDE side.

What the PIO modes need, in whole clocks:

| Mode | Cycle, ns | 25 MHz, clk | 33.3 MHz, clk | 40 MHz, clk | 50 MHz, clk |
|---|---|---|---|---|---|
| PIO 0 | 600 | 15 | 20 | 24 | 30 |
| PIO 1 | 383 | 10 | 13 | 16 | 20 |
| PIO 2 | 240 | 6 | 8 | 10 | 12 |
| PIO 3 | 180 | 5 | 6 | 8 | 9 |
| PIO 4 | 120 | 3 | 4 | 5 | 6 |

What the chips take:

| Chip | Active / recovery clocks |
|---|---|
| VIA VT83C461, VT82C496G; Dataworld ADD2; Appian ADI/2; Lion3+ | 1–16 / 1–16 |
| QDI QD6580 | 2–17 / 2–15 |
| QDI QD6500, strapped for 33 MHz or slower | 2–9 / 1–15 (24 in all at most; measured) |
| QDI QD6500, strapped for over 33 MHz | 1–8 / 3–18 (26 in all at most; measured) |
| Winbond W83759A | 2–17 / 2–15 |
| Holtek HT-6560B | 2–15 / 2–16 |
| Holtek HT-6560A | 2–15 / 4–17 |
| OPTi 82C611 / 611A | 1–16 / 2–17, address setup 1–4 |
| CMD PCI0640B | 2–16 / 3–17, address setup 2–5 |
| Opus VIC-X | 2–15 / 2–15 |

### 25 MHz (40 ns a clock)

| Chip | Level 0 | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| VIA VT83C461 ¹ | 16+16: 32 clk<br>1280 ns | 4+6: 10 clk<br>400 ns | 3+3: 6 clk<br>240 ns | 2+3: 5 clk<br>200 ns | 2+1: 3 clk<br>120 ns | 1+1: 2 clk<br>80 ns ! |
| VIA VT82C496G ⁴ | 16+16: 32 clk<br>1280 ns | 4+6: 10 clk<br>400 ns | 3+3: 6 clk<br>240 ns | 2+3: 5 clk<br>200 ns | 2+1: 3 clk<br>120 ns | 1+1: 2 clk<br>80 ns ! |
| QDI QD6580 | 17+15: 32 clk<br>1280 ns | 4+6: 10 clk<br>400 ns | 3+3: 6 clk<br>240 ns | 2+3: 5 clk<br>200 ns | 2+2: 4 clk<br>160 ns | 2+2: 4 clk<br>160 ns |
| QDI QD6500 (≤33 MHz strap) ¹² | 9+15: 24 clk<br>960 ns | 4+6: 10 clk<br>400 ns | 3+3: 7 clk<br>280 ns | 2+3: 6 clk<br>240 ns | 2+1: 6 clk<br>240 ns | 2+1: 6 clk<br>240 ns |
| Winbond W83759A ² | 17+15: 32 clk<br>1280 ns | 4+6: 10 clk<br>400 ns | 3+3: 6 clk<br>240 ns | 3+3: 6 clk<br>240 ns | 3+2: 5 clk<br>200 ns | 2+2: 5 clk<br>200 ns |
| Holtek HT-6560B ⁷ | 15+16: 31 clk<br>1240 ns | 4+6: 10 clk<br>400 ns | 3+3: 6 clk<br>240 ns | 3+3: 6 clk<br>240 ns | 3+2: 5 clk<br>200 ns | 3+2: 5 clk<br>200 ns |
| Holtek HT-6560A | 15+17: 32 clk<br>1280 ns | 4+6: 10 clk<br>400 ns | 3+4: 7 clk<br>280 ns | 2+4: 6 clk<br>240 ns | 2+4: 6 clk<br>240 ns | 2+4: 6 clk<br>240 ns |
| OPTi 82C611 / 611A ³ | 4+16+17: 37 clk<br>1480 ns | 2+4+4: 10 clk<br>400 ns | 1+3+2: 6 clk<br>240 ns | 1+2+2: 5 clk<br>200 ns | 1+2+2: 5 clk<br>200 ns | 1+1+2: 4 clk<br>160 ns |
| CMD PCI0640B ³ | 16+17: 33 clk<br>1320 ns | 4+6: 10 clk<br>400 ns | 3+3: 6 clk<br>240 ns | 2+3: 5 clk<br>200 ns | 2+3: 5 clk<br>200 ns | 2+3: 5 clk<br>200 ns |
| Dataworld ADD2 ⁸ | 8+8: ~16 clk<br>640 ns | 4+6: ~12 clk<br>480 ns | 3+3: ~11 clk<br>440 ns | 2+3: ~10 clk<br>400 ns | 2+1: ~10 clk<br>400 ns | 1+1: ~9 clk<br>360 ns |
| Appian ADI/2 ¹⁰ | 16+16: 32 clk<br>1280 ns | 4+6: 10 clk<br>400 ns | 3+3: 6 clk<br>240 ns | 2+3: 5 clk<br>200 ns | 2+1: 3 clk<br>120 ns | 1+1: 3 clk<br>120 ns |
| Lion3+ ¹¹ | 16+16: 33 clk<br>1320 ns | 4+6: 11 clk<br>440 ns | 3+3: 7 clk<br>280 ns | 2+3: 6 clk<br>240 ns | 2+1: 4 clk<br>160 ns | 1+1: 3 clk<br>120 ns |
| Opus VIC-X ⁴ | 15+15: 30 clk<br>1200 ns | 4+6: 10 clk<br>400 ns | 3+3: 6 clk<br>240 ns | 2+3: 5 clk<br>200 ns | 2+2: 4 clk<br>160 ns | 2+2: 4 clk<br>160 ns |
| Promise PDC20230C ⁵ | speed 0: 21 clk<br>840 ns | speed 5: 12 clk<br>480 ns | speed 7: 8 clk<br>320 ns | speed 7, max: 6 clk<br>240 ns | speed 7, max: 6 clk<br>240 ns | speed 7, max: 6 clk<br>240 ns |
| Promise PDC20630 ⁵ | speed 0: 21 clk<br>840 ns | speed 5: 12 clk<br>480 ns | speed 7: 8 clk<br>320 ns | speed 7, fast: 7 clk<br>280 ns | speed 7, fast: 7 clk<br>280 ns | speed 7, max: 7 clk<br>280 ns |
| UMC UM8672 ⁹ | speed 0 (18+19): 37 clk<br>1480 ns | speed 8 (5+5): 10 clk<br>400 ns | speed 11 (3+4): 7 clk<br>280 ns | speed 11 (3+4): 7 clk<br>280 ns | speed 11 (3+4): 7 clk<br>280 ns | speed 11 (3+4): 7 clk<br>280 ns |
| SiS VL-IDE ⁶ | wait 7: ~22 clk<br>880 ns | wait 4: ~16 clk<br>640 ns | wait 3: ~14 clk<br>560 ns | wait 2: ~12 clk<br>480 ns | wait 1: ~10 clk<br>400 ns | wait 0: ~8 clk<br>320 ns |
| ATronics 2015PL ⁶ | default: 15 clk<br>600 ns | default: 15 clk<br>600 ns | default: 15 clk<br>600 ns | PIO 3: 7 clk<br>280 ns | PIO 4: 7 clk<br>280 ns | PIO 4: 7 clk<br>280 ns |
| SiS 85C407 / MIC491 ⁶ | Normal: ? | Normal: ? | Medium: ? | Fast: ? | Fast: ? | Fast: ? |

### 33.3 MHz (30 ns a clock)

| Chip | Level 0 | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| VIA VT83C461 ¹ | 16+16: 32 clk<br>960 ns | 5+8: 13 clk<br>390 ns | 4+4: 8 clk<br>240 ns | 3+3: 6 clk<br>180 ns | 3+1: 4 clk<br>120 ns | 1+1: 2 clk<br>60 ns ! |
| VIA VT82C496G ⁴ | 16+16: 32 clk<br>960 ns | 5+8: 13 clk<br>390 ns | 4+4: 8 clk<br>240 ns | 3+3: 6 clk<br>180 ns | 3+1: 4 clk<br>120 ns | 1+1: 2 clk<br>60 ns ! |
| QDI QD6580 | 17+15: 32 clk<br>960 ns | 5+8: 13 clk<br>390 ns | 4+4: 8 clk<br>240 ns | 3+3: 6 clk<br>180 ns | 3+2: 5 clk<br>150 ns | 2+2: 4 clk<br>120 ns |
| QDI QD6500 (≤33 MHz strap) ¹² | 9+15: 24 clk<br>720 ns | 5+8: 13 clk<br>390 ns | 4+4: 8 clk<br>240 ns | 3+3: 7 clk<br>210 ns | 3+1: 7 clk<br>210 ns | 2+1: 6 clk<br>180 ns |
| Winbond W83759A ² | 17+15: 32 clk<br>960 ns | 5+8: 13 clk<br>390 ns | 4+4: 8 clk<br>240 ns | 3+3: 6 clk<br>180 ns | 3+2: 5 clk<br>150 ns | 2+2: 5 clk<br>150 ns |
| Holtek HT-6560B ⁷ | 15+16: 31 clk<br>930 ns | 5+8: 13 clk<br>390 ns | 4+4: 8 clk<br>240 ns | 3+3: 6 clk<br>180 ns | 3+2: 5 clk<br>150 ns | 3+2: 5 clk<br>150 ns |
| Holtek HT-6560A | 15+17: 32 clk<br>960 ns | 5+8: 13 clk<br>390 ns | 4+4: 8 clk<br>240 ns | 3+4: 7 clk<br>210 ns | 3+4: 7 clk<br>210 ns | 2+4: 6 clk<br>180 ns |
| OPTi 82C611 / 611A ³ | 4+16+17: 37 clk<br>1110 ns | 2+5+6: 13 clk<br>390 ns | 1+4+3: 8 clk<br>240 ns | 1+3+3: 7 clk<br>210 ns | 1+3+2: 6 clk<br>180 ns | 1+1+2: 4 clk<br>120 ns |
| CMD PCI0640B ³ | 16+17: 33 clk<br>990 ns | 5+8: 13 clk<br>390 ns | 4+4: 8 clk<br>240 ns | 3+3: 6 clk<br>180 ns | 3+3: 6 clk<br>180 ns | 2+3: 5 clk<br>150 ns |
| Dataworld ADD2 ⁸ | 10+10: ~18 clk<br>540 ns | 5+8: ~13 clk<br>390 ns | 4+4: ~12 clk<br>360 ns | 3+3: ~11 clk<br>330 ns | 3+1: ~11 clk<br>330 ns | 1+1: ~9 clk<br>270 ns |
| Appian ADI/2 ¹⁰ | 16+16: 32 clk<br>960 ns | 5+8: 13 clk<br>390 ns | 4+4: 8 clk<br>240 ns | 3+3: 6 clk<br>180 ns | 3+1: 4 clk<br>120 ns | 1+1: 3 clk<br>90 ns ! |
| Lion3+ ¹¹ | 16+16: 33 clk<br>990 ns | 5+8: 14 clk<br>420 ns | 4+4: 9 clk<br>270 ns | 3+3: 7 clk<br>210 ns | 3+1: 5 clk<br>150 ns | 1+1: 3 clk<br>90 ns ! |
| Opus VIC-X ⁴ | 15+15: 30 clk<br>900 ns | 5+8: 13 clk<br>390 ns | 4+4: 8 clk<br>240 ns | 3+3: 6 clk<br>180 ns | 3+2: 5 clk<br>150 ns | 2+2: 4 clk<br>120 ns |
| Promise PDC20230C ⁵ | speed 0: 21 clk<br>630 ns | speed 4: 13 clk<br>390 ns | speed 7: 8 clk<br>240 ns | speed 7, max: 6 clk<br>180 ns | speed 7, max: 6 clk<br>180 ns | speed 7, max: 6 clk<br>180 ns |
| Promise PDC20630 ⁵ | speed 0: 21 clk<br>630 ns | speed 4: 13 clk<br>390 ns | speed 7: 8 clk<br>240 ns | speed 7, fast: 7 clk<br>210 ns | speed 7, fast: 7 clk<br>210 ns | speed 7, max: 7 clk<br>210 ns |
| UMC UM8672 ⁹ | speed 0 (18+19): 37 clk<br>1110 ns | speed 5 (6+7): 13 clk<br>390 ns | speed 10 (4+4): 8 clk<br>240 ns | speed 11 (3+4): 7 clk<br>210 ns | speed 11 (3+4): 7 clk<br>210 ns | speed 11 (3+4): 7 clk<br>210 ns |
| SiS VL-IDE ⁶ | wait 7: ~22 clk<br>660 ns | wait 4: ~16 clk<br>480 ns | wait 3: ~14 clk<br>420 ns | wait 2: ~12 clk<br>360 ns | wait 1: ~10 clk<br>300 ns | wait 0: ~8 clk<br>240 ns |
| ATronics 2015PL ⁶ | default: 20 clk<br>600 ns | default: 20 clk<br>600 ns | default: 20 clk<br>600 ns | PIO 3: 11 clk<br>330 ns | PIO 4: 8 clk<br>240 ns | PIO 4, 25 MHz: 7 clk<br>210 ns |
| SiS 85C407 / MIC491 ⁶ | Normal: ? | Normal: ? | Medium: ? | Fast: ? | Fast: ? | Fast: ? |

### 40 MHz (25 ns a clock)

| Chip | Level 0 | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| VIA VT83C461 ¹ | 16+16: 32 clk<br>800 ns | 5+11: 16 clk<br>400 ns | 4+6: 10 clk<br>250 ns | 4+4: 8 clk<br>200 ns | 3+2: 5 clk<br>125 ns | 1+1: 2 clk<br>50 ns ! |
| VIA VT82C496G ⁴ | 16+16: 32 clk<br>800 ns | 5+11: 16 clk<br>400 ns | 4+6: 10 clk<br>250 ns | 4+4: 8 clk<br>200 ns | 3+2: 5 clk<br>125 ns | 1+1: 2 clk<br>50 ns ! |
| QDI QD6580 | 17+15: 32 clk<br>800 ns | 5+11: 16 clk<br>400 ns | 4+6: 10 clk<br>250 ns | 4+4: 8 clk<br>200 ns | 3+2: 5 clk<br>125 ns | 2+2: 4 clk<br>100 ns ! |
| QDI QD6500 (>33 MHz strap) ¹² | 8+18: 26 clk<br>650 ns | 5+11: 16 clk<br>400 ns | 4+6: 10 clk<br>250 ns | 4+4: 9 clk<br>225 ns | 3+3: 8 clk<br>200 ns | 1+3: 6 clk<br>150 ns |
| Winbond W83759A ² | 17+15: 32 clk<br>800 ns | 5+11: 16 clk<br>400 ns | 4+6: 10 clk<br>250 ns | 4+4: 8 clk<br>200 ns | 3+2: 5 clk<br>125 ns | 2+2: 5 clk<br>125 ns |
| Holtek HT-6560B ⁷ | 15+16: 31 clk<br>775 ns | 5+11: 16 clk<br>400 ns | 4+6: 10 clk<br>250 ns | 4+4: 8 clk<br>200 ns | 3+2: 5 clk<br>125 ns | 3+2: 5 clk<br>125 ns |
| Holtek HT-6560A | 15+17: 32 clk<br>800 ns | 5+11: 16 clk<br>400 ns | 4+6: 10 clk<br>250 ns | 4+4: 8 clk<br>200 ns | 3+4: 7 clk<br>175 ns | 2+4: 6 clk<br>150 ns |
| OPTi 82C611 / 611A ³ | 4+16+17: 37 clk<br>925 ns | 2+5+9: 16 clk<br>400 ns | 2+4+4: 10 clk<br>250 ns | 2+4+3: 9 clk<br>225 ns | 1+3+2: 6 clk<br>150 ns | 1+1+2: 4 clk<br>100 ns ! |
| CMD PCI0640B ³ | 16+17: 33 clk<br>825 ns | 5+11: 16 clk<br>400 ns | 4+6: 10 clk<br>250 ns | 4+4: 8 clk<br>200 ns | 3+3: 6 clk<br>150 ns | 2+3: 5 clk<br>125 ns |
| Dataworld ADD2 ⁸ | 12+12: ~20 clk<br>500 ns | 5+11: ~13 clk<br>325 ns | 4+6: ~12 clk<br>300 ns | 4+4: ~12 clk<br>300 ns | 3+2: ~11 clk<br>275 ns | 1+1: ~9 clk<br>225 ns |
| Appian ADI/2 ¹⁰ | 16+16: 32 clk<br>800 ns | 5+11: 16 clk<br>400 ns | 4+6: 10 clk<br>250 ns | 4+4: 8 clk<br>200 ns | 3+2: 5 clk<br>125 ns | 1+1: 3 clk<br>75 ns ! |
| Lion3+ ¹¹ | 16+16: 33 clk<br>825 ns | 5+11: 17 clk<br>425 ns | 4+6: 11 clk<br>275 ns | 4+4: 9 clk<br>225 ns | 3+2: 6 clk<br>150 ns | 1+1: 3 clk<br>75 ns ! |
| Opus VIC-X ⁴ | 15+15: 30 clk<br>750 ns | 5+11: 16 clk<br>400 ns | 4+6: 10 clk<br>250 ns | 4+4: 8 clk<br>200 ns | 3+2: 5 clk<br>125 ns | 2+2: 4 clk<br>100 ns ! |
| Promise PDC20230C ⁵ | speed 0: 31 clk<br>775 ns | speed 5: 19 clk<br>475 ns | speed 7: 12 clk<br>300 ns | speed 7: 12 clk<br>300 ns | speed 7, max: 6 clk<br>150 ns | speed 7, max: 6 clk<br>150 ns |
| Promise PDC20630 ⁵ | speed 0: 31 clk<br>775 ns | speed 5: 19 clk<br>475 ns | speed 7: 12 clk<br>300 ns | speed 7, fast: 9 clk<br>225 ns | speed 7, fast: 9 clk<br>225 ns | speed 7, max: 9 clk<br>225 ns |
| UMC UM8672 ⁹ | speed 0 (18+19): 37 clk<br>925 ns | speed 4 (6+10): 16 clk<br>400 ns | speed 8 (5+5): 10 clk<br>250 ns | speed 10 (4+4): 8 clk<br>200 ns | speed 11 (3+4): 7 clk<br>175 ns | speed 11 (3+4): 7 clk<br>175 ns |
| SiS VL-IDE ⁶ | wait 7: ~22 clk<br>550 ns | wait 4: ~16 clk<br>400 ns | wait 3: ~14 clk<br>350 ns | wait 2: ~12 clk<br>300 ns | wait 1: ~10 clk<br>250 ns | wait 0: ~8 clk<br>200 ns |
| ATronics 2015PL ⁶ | default: 32 clk<br>800 ns | default: 32 clk<br>800 ns | default: 32 clk<br>800 ns | PIO 3: 9 clk<br>225 ns | PIO 4: 8 clk<br>200 ns | PIO 4: 8 clk<br>200 ns |
| SiS 85C407 / MIC491 ⁶ | Normal: ? | Normal: ? | Medium: ? | Fast: ? | Fast: ? | Fast: ? |

### 50 MHz (20 ns a clock)

| Chip | Level 0 | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|---|
| VIA VT83C461 ¹ | 16+16: 32 clk<br>640 ns | 7+13: 20 clk<br>400 ns | 5+7: 12 clk<br>240 ns | 4+5: 9 clk<br>180 ns | 4+2: 6 clk<br>120 ns | 1+1: 2 clk<br>40 ns ! |
| VIA VT82C496G ⁴ | 16+16: 32 clk<br>640 ns | 7+13: 20 clk<br>400 ns | 5+7: 12 clk<br>240 ns | 4+5: 9 clk<br>180 ns | 4+2: 6 clk<br>120 ns | 1+1: 2 clk<br>40 ns ! |
| QDI QD6580 | 17+15: 32 clk<br>640 ns | 7+13: 20 clk<br>400 ns | 5+7: 12 clk<br>240 ns | 4+5: 9 clk<br>180 ns | 4+2: 6 clk<br>120 ns | 2+2: 4 clk<br>80 ns ! |
| QDI QD6500 (>33 MHz strap) ¹² | 8+18: 26 clk<br>520 ns | 7+13: 20 clk<br>400 ns | 5+7: 12 clk<br>240 ns | 4+5: 9 clk<br>180 ns | 4+3: 9 clk<br>180 ns | 1+3: 6 clk<br>120 ns |
| Winbond W83759A ² | 17+15: 32 clk<br>640 ns | 7+13: 20 clk<br>400 ns | 5+7: 12 clk<br>240 ns | 4+5: 9 clk<br>180 ns | 4+2: 6 clk<br>120 ns | 2+2: 5 clk<br>100 ns ! |
| Holtek HT-6560B ⁷ | 15+16: 31 clk<br>620 ns | 7+13: 20 clk<br>400 ns | 5+7: 12 clk<br>240 ns | 4+5: 9 clk<br>180 ns | 4+2: 6 clk<br>120 ns | 3+2: 5 clk<br>100 ns ! |
| Holtek HT-6560A | 15+17: 32 clk<br>640 ns | 7+13: 20 clk<br>400 ns | 5+7: 12 clk<br>240 ns | 4+5: 9 clk<br>180 ns | 4+4: 8 clk<br>160 ns | 2+4: 6 clk<br>120 ns |
| OPTi 82C611 / 611A ³ | 4+16+17: 37 clk<br>740 ns | 3+7+10: 20 clk<br>400 ns | 2+5+5: 12 clk<br>240 ns | 2+4+4: 10 clk<br>200 ns | 2+4+2: 8 clk<br>160 ns | 1+1+2: 4 clk<br>80 ns ! |
| CMD PCI0640B ³ | 16+17: 33 clk<br>660 ns | 7+13: 20 clk<br>400 ns | 5+7: 12 clk<br>240 ns | 4+5: 9 clk<br>180 ns | 4+3: 7 clk<br>140 ns | 2+3: 5 clk<br>100 ns ! |
| Dataworld ADD2 ⁸ | 15+15: ~23 clk<br>460 ns | 7+13: ~15 clk<br>300 ns | 5+7: ~13 clk<br>260 ns | 4+5: ~12 clk<br>240 ns | 4+2: ~12 clk<br>240 ns | 1+1: ~9 clk<br>180 ns |
| Appian ADI/2 ¹⁰ | 16+16: 32 clk<br>640 ns | 7+13: 20 clk<br>400 ns | 5+7: 12 clk<br>240 ns | 4+5: 9 clk<br>180 ns | 4+2: 6 clk<br>120 ns | 1+1: 3 clk<br>60 ns ! |
| Lion3+ ¹¹ | 16+16: 33 clk<br>660 ns | 7+13: 21 clk<br>420 ns | 5+7: 13 clk<br>260 ns | 4+5: 10 clk<br>200 ns | 4+2: 7 clk<br>140 ns | 1+1: 3 clk<br>60 ns ! |
| Opus VIC-X ⁴ | 15+15: 30 clk<br>600 ns | 7+13: 20 clk<br>400 ns | 5+7: 12 clk<br>240 ns | 4+5: 9 clk<br>180 ns | 4+2: 6 clk<br>120 ns | 2+2: 4 clk<br>80 ns ! |
| Promise PDC20230C ⁵ | speed 0: 31 clk<br>620 ns | speed 4: 20 clk<br>400 ns | speed 7: 12 clk<br>240 ns | speed 7: 12 clk<br>240 ns | speed 7, max: 6 clk<br>120 ns | speed 7, max: 6 clk<br>120 ns |
| Promise PDC20630 ⁵ | speed 0: 31 clk<br>620 ns | speed 4: 20 clk<br>400 ns | speed 7: 12 clk<br>240 ns | speed 7, fast: 9 clk<br>180 ns | speed 7, fast: 9 clk<br>180 ns | speed 7, max: 9 clk<br>180 ns |
| UMC UM8672 ⁹ | speed 0 (18+19): 37 clk<br>740 ns | speed 3 (8+12): 20 clk<br>400 ns | speed 6 (5+7): 12 clk<br>240 ns | speed 9 (4+5): 9 clk<br>180 ns | speed 10 (4+4): 8 clk<br>160 ns | speed 11 (3+4): 7 clk<br>140 ns |
| SiS VL-IDE ⁶ | wait 7: ~22 clk<br>440 ns | wait 4: ~16 clk<br>320 ns | wait 3: ~14 clk<br>280 ns | wait 2: ~12 clk<br>240 ns | wait 1: ~10 clk<br>200 ns | wait 0: ~8 clk<br>160 ns |
| ATronics 2015PL ⁶ | default: 32 clk<br>640 ns | default: 32 clk<br>640 ns | default: 32 clk<br>640 ns | PIO 3: 11 clk<br>220 ns | PIO 4: 10 clk<br>200 ns | PIO 4, 40 MHz: 8 clk<br>160 ns |
| SiS 85C407 / MIC491 ⁶ | Normal: ? | Normal: ? | Medium: ? | Fast: ? | Fast: ? | Fast: ? |

### What a 32-bit read really takes

**In bus clocks (clk), not ns:** how long a 32-bit read of the data port takes at each VLBPIO level, with everything the CPU and the chip add. One clk is 30 ns here, so 10 clk is 300 ns. Measured on real cards at a 33.3 MHz bus with an Am5x86-133 and CompactFlash cards. Fewer is faster. This is the table to compare chips by.

- **Prefetch:** on or off for the whole row; – means the chip has no such setting. Without `/PF`, VLBPIO leaves a chip as in its first row, except the VIA: off at levels 0–4, on at 5.
- **Most, KB/s:** what level 5 comes to at 33.3 MHz if nothing else took time. Disk reads reach about 90% of it.
- **Extra:** extra/gap in bus clocks, for the formula under the table.
- **`~`** is worked out, not measured.
- **At 25 MHz** the settings count the same clocks, but some chips add less: a 32-bit read is about 2 clocks shorter on the UM8672 and Lion3+, and wherever the gap counts on the HT-6560A, QD6580 and OPTi with prefetch off and the HT-6560B with it on. The VIA, CMD 640, Promise chips, QD6500, SiS 83C611, ADI/2, 2015PL and W83759A take the same clocks at both. Not timed at 25 MHz: the SiS 83C601.
- **A slower CPU** adds a clock or so to the fastest settings.

| Chip | Prefetch | Extra, clk | Level 0, clk | 1, clk | 2, clk | 3, clk | 4, clk | 5, clk | Most, KB/s |
|---|---|---|---|---|---|---|---|---|---|
| VIA VT83C461 | on | 0/3 ᵉ | 64 | 26 | 16 | 12 | 10 | 9 | 14,500 |
| VIA VT83C461 | off | 0/9 ᵉ | 64 | 27 | 21 | 18 | 16 | 14 | 9,300 |
| OPTi 82C611A ᵃ | on | 0/0 | ~74 | ~26 | ~16 | ~14 | ~12 | ~10 | 13,000 |
| Holtek HT-6560B | off | 0/5 ᶠ | 62 | 26 | 17 | 14 | 10 | 10 | 13,000 |
| Holtek HT-6560B | on | 0/11 | 62 | 29 | 23 | 20 | 19 | 19 | 6,900 |
| Promise PDC20230C | – | 0/0 | 42 | 26 | 16 | 12 | 12 | 12 | 10,900 |
| Holtek HT-6560A | on | 0/0 | 64 | 26 | 16 | 14 | 14 | 12 | 10,900 |
| Holtek HT-6560A | off | 0/10 | 64 | 28 | 22 | 20 | 20 | 18 | 7,200 |
| QDI QD6580 | on | 0/3 ᵍ | 64 | 26 | 17 | 13 | 12.5 | 12.5 | 10,400 |
| QDI QD6580 | off | 0/9 | 64 | 27 | 21 | 18 | 17 | 15 | 8,700 |
| Appian ADI/2 | on or off | 2/8 | 66 | 28 | 20 | 17 | 15 | 13 | 10,000 |
| Promise PDC20630 ᵇ | – | 0/0 | 42 | 26 | 16 | 14 | 14 | 14 | 9,300 |
| ATronics 2015PL | – | 0/0 | 40 | 40 | 40 | 22 | 16 | 14 | 9,300 |
| CMD PCI0640B ᶜ | on | 0/12 | 66 | 26 | 20 | 16 | 16 | 14 | 9,300 |
| Lion3+ | – | 9/0 | 75 | 37 | 27 | 23 | 19 | 15 | 8,700 |
| Dataworld ADD2 ᵈ | off | ᵈ | 36 | 26 | 24 | 22 | 22 | 16 | 8,100 |
| Dataworld ADD2 ᵈ | on | 10/0 | 50 | 36 | 26 | 22 | 16 | 14 | 9,300 |
| QDI QD6500 | – | 0/9 | 48 | 27 | 21 | 19 | 19 | 17 | 7,700 |
| SiS 83C611 | on or off | 4/0 | 48 | 36 | 32 | 28 | 24 | 20 | 6,500 |
| SiS 83C601 | off | 2/0 | 46 | 34 | 30 | 26 | 22 | 19 | 6,900 |
| SiS 83C601 | on | -3/0 | 41 | 29 | 25 | 21 | 17 | | |
| UMC UM8672 | – | 2/11 | 80 | 30 | 23 | 21 | 21 | 21 | 6,200 |
| Winbond W83759A | off | 11/0 | 75 | 37 | 27 | 23 | 21 | 21 | 6,200 |
| Winbond W83759A | on | 2/0 | 66 | 28 | 18 | 14 | 12 | 12 | 10,900 |

#### Cycle time and speed

A 32-bit read is two 16-bit cycles on the cable, plus what the chip adds. Fitted to every setting measured, a few hundred on most chips, it comes out in whole clocks:

`clocks = 2 × active + the longer of (2 × recovery + extra) and (recovery + gap)`

`KB/s = 3,906 × bus MHz ÷ clocks` (130,200 ÷ clocks at 33.3 MHz)

- **Extra 0, gap 0** (Promise, OPTi and HT-6560A with prefetch on): speed follows the cycle time exactly. This is why the Promise chips do well with cycles that look slow.
- **Extra above 0** (Lion3+, Winbond with prefetch off): every read pays it, at any setting. A shorter cycle helps less than it seems to.
- **Gap above 0:** only recoveries shorter than the gap pay it. Below that a shorter recovery saves half of what it should, so a short active time is worth more.
- **Prefetch** mostly shrinks the gap, since the next word is waiting when the CPU asks. The HT-6560B is the exception: its gap grows from 5 to 11.
- **CMD:** its 12 is different: the two recoveries together take at least 12 clocks (10 with active 2 or 3).
- **What counts as active and recovery:** the OPTi's address setup is part of active, the Lion3+'s added clock and the ATronics' three are in the cycle, the Winbond's active 2 and the ADI/2's active 1 count as 3 and 2, and the QD6500's recoveries under 4 count as 4. Promise, SiS and ATronics have no separate active and recovery: take their cycle twice, plus extra.
- **With an Am5x86-133.** On the VIA, a DX4-100 made the gap with read ahead off 12 clocks instead of 9, and the fastest read with it on 12 clocks instead of 9.

ᵃ OPTi: timed with the address setup at 4 clocks only, where a read took 2 × (setup + active + recovery) with prefetch on; the levels are worked out from that. Level 5's sum is 8, but its disk reads (12,292 KB/s) put it at about 10.

ᵇ PDC20630: PIO only. With multiword DMA between the drive and the chip its disk reads reached 11,721 KB/s, against 8,462 with PIO. IORDY mode takes 12 clocks, but disk writes hung with it.

ᶜ CMD: timed with the address setup at 5 clocks only. VLBPIO sets less at levels 1–5, and the disk reads at level 5 (10,021 KB/s) show it is a clock or more faster than given.

ᵈ ADD2: 16-bit transfers only, so two 16-bit reads. With read ahead off the recovery doesn't count: each takes active + 8 clocks.

ᵉ VIA: from recovery 10 on, with read ahead off, the gap is 13. No read took under 9 clocks with it on, or 14 with it off.

ᶠ HT-6560B: at recovery 2 a read takes 2 × active + 4, without the gap.

ᵍ QD6580: no read took under 12 clocks.

### Notes

¹ VIA VT83C461: level 5 also turns read ahead on (register `01h`), unless `/PF` is given or an ATAPI drive is on the channel.

² Winbond: active 2 measured the same as active 3, so level 5 (2 + 2) is no faster than 3 + 2. With prefetch off, reads take 2 clocks more than the cycle given; writes take it as given. Recovery 1 didn't hold on Douglar's card, so 2 is the floor; levels 1–4 keep active 3. Every setting down to 2 + 2 passed on a TS4GCF card.

³ OPTi and CMD: the chip has a count for the address setup. On the OPTi it adds to the cycle, as its data book says and as every level measured, so VLBPIO gives recovery what is left of the PIO cycle after setup and active. On the CMD it doesn't: the cycle measured active + recovery with the setup at 2 clocks and at 5, so the setup falls inside the recovery. VLBPIO sets the CMD's setup to the PIO mode's need, 2 clocks at least and 5 at level 0. The OPTi's writes measured up to a clock shorter than the cycle given.

⁴ VIA VT82C496G and Opus VIC-X: not timed on a card. The register format is read from the Award BIOS (VT82C496G) and the vendor's drivers (VIC-X).

⁵ Promise: clocks per speed from MR BIOS 3.21. The bus clock bit (`1F3h` bit 6) is set on a bus of 34 MHz or slower and clear on a faster one, which gives the two sets of clocks: 21, 20, 17, 16, 13, 12, 9, 8 and 31, 28, 26, 25, 20, 19, 15, 12 for speeds 0–7. With the bit set, both chips measured those clocks at 25 and 33.3 MHz, and speed 7 measured 7 clocks with fast mode on the PDC20630. IORDY mode on the PDC20630 and the maximum speed bit on the PDC20230C each made a 32-bit read and a 32-bit write 12 clocks: two cycles of 6. Both chips run one cycle straight after another, with no clocks added. With the bit clear (timed on a 33.3 MHz bus) both chips measured MR BIOS's clocks too. Fast mode on the PDC20630 is then 9 clocks. Maximum speed on the PDC20230C and IORDY mode on the PDC20630 are 6 clocks whichever way the bit is set: 150 ns at 40 MHz and 120 ns at 50. The PDC20230C gets maximum speed from level 3 up, and from level 4 up on a bus over 34 MHz: below that its cycle would be too short for the drive (180 ns for PIO 2 at 33.3 MHz, 150 for PIO 3 at 40). "max" is the maximum speed bit; on the PDC20630 it changes nothing, and its level 5 is fast mode too. The PDC20630's levels 3–5 use fast mode, not IORDY mode: with IORDY mode on, writes to the disk hung the PC on Douglar's board. VLBPIO sets IORDY mode only when asked, at the levels where the PDC20230C gets maximum speed (6 clocks, 180 ns at 33.3 MHz). Fast mode is set only for a drive that lists PIO 3 or better; with a slower drive the PDC20630's levels 3–5 are the same as level 2.

⁶ SiS VL-IDE: timed at 33.3 MHz, the 83C611 at 25 MHz too (the same clocks): 8 clocks at wait state 0 and 2 more for each wait state, on reads. On the 83C601 the prefetch buffer takes 2 off; on the 83C611 it does nothing. Writes are longer. The other speeds assume bus clocks. ATronics 2015PL: the vendor driver's tables, a set for each bus speed; the cycle is the count in register `01h` + 3 clocks (timed at 25 and 33.3 MHz, 32-bit). Level 5 uses the PIO 4 values of the next slower bus where they differ. 16-bit transfers don't follow the setting. SiS 85C407: what its three BIOS settings are in ns isn't known.

⁷ Holtek HT-6560B: level 5 keeps active 3. Every active-2 setting tried except 2 + 16 failed, with three different cards, and left the card not answering until a reset; active 3 passed down to 3 + 2. VLBPIO leaves prefetch off: with it on, every read is slower.

⁸ Dataworld ADD2: 16-bit transfers only. With read ahead off, as VLBPIO leaves it, the chip ignores the recovery: a read takes active + 8 clocks and a write active + 9, timed at 25 and 33.3 MHz with the CPU at four times the bus clock, so another CPU may differ. With read ahead on, a read takes active + recovery + 5, counting each as 2 at least. Level 0 (also where VLBPIO falls back after a failed check) is active and recovery equal at PIO 0's cycle, not the slowest 16 + 16. On a TS4GCF card at 33.3 MHz settings with 26–30 clocks of active + recovery (active 11–16 with recovery 10–16) failed or stopped answering, and one run hung at 14 + 16; 10 + 10 and everything faster passed. At 25 MHz the same card passed every setting, those included, so the failures follow neither the clock count nor the time in ns; the card may have been at fault.

⁹ UMC UM8672: from Linux's umc8672 table, read as active = high nibble + 3 and recovery = low nibble + 4 clocks, which the measured writes fit at 25 and 33.3 MHz; reads take about 2 clocks more. Levels 1–4 take the fastest speed whose clocks cover the PIO mode at the bus clock; Linux's own list (speeds 0, 3, 7, 10, 11) is about one PIO mode slower at each. Level 5 is speed 11 with the vendor driver's `DCh` field.

¹⁰ Appian ADI/2: active 1 measured the same as active 2, so level 5 (1 + 1) is 3 clocks.

¹¹ Lion3+: the chip adds a clock to every cycle, so levels 1–4 come out a clock slower than the PIO mode asked for.

¹² QDI QD6500: recoveries of 1–4 clocks all measured the same, 4 clocks on writes and 6 on reads, so a shorter setting gains nothing. That is with the strap for 33 MHz or slower. Strapped for over 33 MHz (timed on a 33.3 MHz bus), active 1 takes 2 clocks off the recovery and active 2 takes 1 off, and what is left counts as at least 5. So there 1+3 is a cycle of 6 clocks, 3+3 is 8 and 4+3 is 9.

## Chips

Each section gives what the chip is, how VLBPIO, IDETEST and HardTime find it, its timing registers, and how VLBPIO sets it.

- **Detection:** the probes VLBPIO, IDETEST and HardTime share, in the order they run (run 1 to 16). Only one VL-bus IDE controller is ever fitted, so the scan stops at the first match. A chip with no probe is picked by hand from the card list in IDETEST and HardTime.
- **How VLBPIO sets it:** level 0 is the slowest setting, levels 1–4 are PIO 1–4 worked out from the measured bus clock (at 33 MHz 5 + 8, 4 + 4, 3 + 3 and 3 + 1 clocks of active + recovery), and level 5 the fastest the chip takes. Each chip clamps these to its own range, given in its section.
- **Jumper tables:** the time is a whole 16-bit data-port read as IDETEST measures it on the 33.3 MHz test board, and the bus clocks are that time at 30 ns a clock. The IDE cycle itself is shorter, by an overhead that isn't known. A value with ~ is an estimate.

### Adaptec AIC-25PC10

- **Earliest observed Fab date:** 9515 (a CL-PD7232)
- **IDE ports:** 1
- **Fastest mode:** MWDMA-2
- **IORDY:** Yes
- **Config method:** Software
- **Other names:** Cirrus Logic CL-PD7232 (on GSI's VESA Extender V1; it answers to the same ID and registers, not yet confirmed on a card)
- **Notes:** The AIC-25PC10 seems to have additional functionality. Its DMA is on the IDE cable only: the driver sends READ/WRITE DMA, but the CPU still moves the data through the data port
- **Detection:** the ADI/2 probe (`adi2`):
  - an ID of `38h` or higher at `0AD4h`, `34h` or `B4h` is reported as a 25PC10.
  - In PCI mode it is Appian `1097:0038`, which the tools don't look for.
- **Timing registers:** as the ADI/2, plus:
  - the data port is a word wide;
  - DMA timing in registers `23h`/`24h` (drive 0) and `28h`/`29h` (drive 1);
  - bit 4 of registers 7/12 set for DMA.
- **How VLBPIO sets it:** as the ADI/2.
- **Multiword DMA:** on the IDE cable only: the drive and the chip run the DMA, and the CPU still moves the data through `1F0h`. This is how FLEXIDRV.SYS 2.14 does it (`c=m,a` for C:, `d=m,a` for D:). Not tried.
  - **The drive:** SET FEATURES `03h` with `20h` + the mode, the highest multiword DMA mode in IDENTIFY word 63.
  - **The chip:** the DMA read timing goes in register `23h` (drive 0) or `28h` (drive 1), and the write timing in `24h` or `29h`: active clocks in bits 7–4, recovery in bits 3–0, from the table below. Then set bit 4 of register 7 (drive 0) or 12 (drive 1). The registers are reached as the ADI/2's, and the command timing (register 2) stays as it is.
  - **Each transfer:** READ DMA (`C8h`) or WRITE DMA (`CAh`); then, for each sector, wait for DRQ in the alternate status and move 512 bytes through `1F0h` with `insw`/`insd` (or `outsw`/`outsd`), as in PIO. For writes the driver also waits for alternate-status bit 0 before DRQ, which the 25PC10 probably sets (a plain drive would make it time out).
  - The ADI/2 and AIC-25VL01 have no DMA path: FLEXIDRV.SYS rejects the DMA switches on them.

| Mode | FLEXIDRV's times, active / cycle (ns) | At 33 MHz, active + recovery clocks | Register byte | SET FEATURES value |
|---|---|---|---|---|
| Multiword DMA 0 | 240 / 480 | 8 + 8 | `88h` | `20h` |
| Multiword DMA 1 | 80 / 150 | 3 + 2 | `32h` | `21h` |
| Multiword DMA 2 | 75 / 120 | 3 + 1 | `31h` | `22h` |

- The clocks are FLEXIDRV's rounding: active = the active time ÷ the clock, rounded up; recovery = the cycle ÷ the clock, rounded up, less the active clocks.

### ADD2 DW729

- **Earliest observed Fab date:** Late 93
- **IDE ports:** 2 on the chip. On the one card known (a multi-I/O card), both 40-pin headers sit beside the chip: IDE0 at the card's edge and IDE1 next to the chip. Seen from the solder side, pins 1–20 of the two headers (reset and the data lines) are joined pin for pin, and pins 21–40 (strobes, address, chip selects, interrupt) each have their own traces: one shared data bus and two channels' control lines, so IDE1 is the chip's own second channel, not a separate ISA port. A device on IDE1 stops every drive being found, on IDE0 as well, with the original MR BIOS too: probably it drives the shared data bus while its channel is off. No register that turns that channel on is known, nor any timing for it. `JP22`–`JP25`, a 2 × 4 block beside the chip, has no pins fitted
- **Fastest mode:** PIO-3
- **Config method:** Software
- **Other names:** Dataworld DW729
- **Detection:** probe run 6 of 16.
  - **Ports:** bases `100h`, `140h`, `180h`, `1C0h`.
  - **Read a register:** `85h` to base (the unlock), the register number to base+1, `85h` to base again, then read base+1.
  - **Match:** register `0Ah` reads `41h` ('A').
  - Register `17h` is then read: `B5h` on a genuine part.
  - `0Fh` goes to base at the end, as the driver does.
- **Timing registers:** written only, with no `85h` before them: the register number to base, the value to base+1. Each burst ends with `06h` to base.

| Register | Bits | Meaning |
|---|---|---|
| `80h`–`83h` | | Drive 0 read, drive 0 write, drive 1 read, drive 1 write (the driver's `R/` and `W/` per drive): the primary's two drives. No secondary timing is known |
| | 7–4 | Recovery clocks − 1 |
| | 3–0 | Active clocks − 1 |
| `84h` | | Other I/O cycles (the driver's `M/`); not written by VLBPIO |
| `87h` | 0 | Read ahead (the driver's `P/` bit 0) |
| | 1 | Posted writes |
| | 2, 3 | Read waits off, write waits off |
| | 4 | 32-bit transfers. Never set: with it, two CF cards were left locked with an ATA password |

- **Readback:** registers `80h`–`87h` can't be read. They read the same at every level in ADD2-CF4 while the speed changed. IDETEST shows the byte VLBPIO left in its environment variable instead.
- **How VLBPIO sets it:**
  - Active 1–16 and recovery 1–16 clocks, the same byte to `80h`–`83h`. Level 0 is PIO 0 at the bus clock with active and recovery equal (10 + 10 at 33 MHz), not 16 + 16: slower settings failed on a tested card.
  - Register `87h` = `00h`, or `01h` (read ahead) with `/PF:ON`. Bits 1–7 are always clear.
  - `06h` to base at the end.
### Appian ADI/2

- **Earliest observed Fab date:** Mid 93
- **IDE ports:** 1 on VL-bus. The card's second connector is labelled "ISA IDE": a plain ISA port the chip doesn't time, so there is no secondary timing to set
- **Fastest mode:** PIO-4
- **IORDY:** Yes
- **Config method:** Software
- **Other names:** ALi M5213; CL-PD7220; AIC-25VL01; AIC-25VL06
- **Detection:** probe run 2 of 16.
  - **Ports:** each chip has an ID port at base, an index port at base+4 and a data port at base+8. Bases `0AD4h` (rev B silicon), `34h` (alternate), `B4h` (standard).
  - **Base `34h` is skipped** when `35h` and `B5h` read the same as the PIC masks at `21h` and `A1h`: there they are copies of the PIC.
  - **Test:** write `30h`, `31h` … `3Bh` to the ID port in turn.
  - **Match:** one value reads back and the next one doesn't (a plain latch echoes both).
    - IDs `30h`–`33h` (jumpers): an ADI/2, AIC-25VL01 or AIC-25VL06, which look the same.
    - `38h` or higher: an AIC-25PC10.
  - Then the ID goes to the ID port and registers 13 (revision) and 1 (config) are read. The ID port's old value is put back.
- **Timing registers:** write the chip's ID to the ID port before each access, then the register number to base+4; the value is at base+8.

| Register | Bits | Meaning |
|---|---|---|
| 1 | 0 | Chip enabled |
| | 2, 3 | LRDY in T2 for reads, writes (else 1 wait state minimum) |
| | 4 | Read ahead always active |
| 2 | 7–4, 3–0 | 8-bit registers: active, recovery clocks |
| 3, 4 | 7–4 | Drive 0 read, write: active clocks (0 = 16) |
| | 3–0 | Recovery clocks (0 = 16) |
| 7, 12 | 1–0 | Address setup, drive 0, 1 |
| 8, 9 | | Drive 1 read, write: as 3, 4 |
| 5, 6 | 7 (of 6) | Read ahead, drive 0. 5 and 6 also hold a 10-bit read-ahead count |
| 10, 11 | 7 (of 11) | Read ahead, drive 1, with its count in 10 and 11 |
| 13 | | Revision |
| 15 | 1 | Zero wait state reads |

- Registers 5, 6, 10, 11 and 15 come from Petr Soucek's register list.
- **How VLBPIO sets it:**
  - Active 1–16 and recovery 1–16 clocks, the same byte to registers 3, 4, 8 and 9.
  - `/PF:ON` sets bit 7 of registers 6 and 11, `/PF:OFF` clears it. Without `/PF` they are left alone.
  - There is no posted-write bit.

### Atronics IDE-2015PL

- **Earliest observed Fab date:** Late 94
- **Other names:** DTC 803
- **IDE ports:** 2 (primary and secondary)
- **Fastest mode:** PIO-4
- **Config method:** Software
- **Detection:** probe run 15 of 16. It's a weak test, since any latch at these ports could pass it.
  - **Ports:** index `E0h` / data `E4h` first, then index `B0h` / data `B4h`.
  - **Test:** on register `01h`:
    - save its value;
    - write `55h` and read it back, then write `AAh` and read it back;
    - put the saved value back.
  - **Match:** both values read back.
  - **Access:** a read of `3F6h` between every port access.
  - **`B0h`/`B4h` is skipped when:**
    - a VIA VT83C461 was found (`B4h` is its config port);
    - a Winbond is at `4B0h`, `8B0h`… (the same as `B0h` on a 10-bit decode);
    - `B1h` holds a QDI ID (`C0h`, `A0h` or `50h` in the top nibble; `B0h` is the QDI's timing register).
- **Timing registers:** one pair per channel, through the same index/data pair. IDETEST reads them back.

| Register | Bits | Meaning |
|---|---|---|
| `00h` | 7 | IORDY on (primary) |
| | 5 | Use the programmed timing. Clear: the chip's slow default, about 29 clocks |
| | 4–0 | Count: part of the cycle, probably active |
| `01h` | 7–0 | Count: cycle = count + 3 clocks (primary) |
| `02h`, `03h` | | The same for the secondary channel |
| `04h` | 5 | Secondary channel on: clear, `170h` doesn't answer. The vendor driver clears it at start-up and sets it with `/2:ON`. On a card with a drive on its second connector, the board stopped at POST when the BIOS set it |

- **How VLBPIO sets it:**
  - `/P:2` sets the secondary's `02h` and `03h` the same way. If `04h` bit 5 is clear and nothing else answers at `170h` (`177h` reads `FFh`), it sets the bit first, keeping the other bits; untried on a real card. The VLB Edition BIOS leaves the bit alone: with it set at POST and a drive on the card's second connector, the board stopped before the boot screen.
  - Levels 0–2 use the default table, level 3 the PIO 3 table, level 4 the PIO 4 table.
  - Level 5 uses the next slower bus's PIO 4 values: one count tighter than the driver uses for this bus.
  - Register `00h` gets the table's first byte with bit 5 set. Bit 7 (IORDY) is also set for the PIO 3/4 tables when every drive on the channel has IORDY.
  - Register `01h` gets the table's second byte.

| Table (`00h` `01h`) | 25 MHz | 33 MHz | 40 MHz | 50 MHz |
|---|---|---|---|---|
| Default (PIO 0–2) | `04h` `0Ch` | `07h` `11h` | `0Dh` `1Dh` | `0Dh` `1Dh` |
| PIO 3 | `00h` `04h` | `03h` `08h` | `02h` `06h` | `03h` `08h` |
| PIO 4 | `00h` `04h` | `01h` `05h` | `01h` `05h` | `03h` `07h` |

- **Prefetch:** none known
- **32-bit:**
  - 32-bit transfers follow the timing: two cycles of (`01h` count + 3) clocks per dword.
  - 16-bit transfers took about 1,190 ns per word at every setting.

### Chaintech CT9000

- **Earliest observed Fab date:** Late 93
- **IDE ports:** 1
- **Fastest mode:** PIO-3
- **IORDY:** Yes
- **Config method:** Jumper
- **Other names:** Mervin (MIL) CT9000
- **Detection:** none.
- **Config Jumpers:**
  - JP2 is the VL-bus speed: pins 1&2 for 33 MHz or slower, 2&3 for 40 or 50 MHz (the manual says CPU speed).
  - JP3 and JP4 set the mode (the table below).
  - JP6 is IOCHRDY: pins 1&2 enabled, 2&3 disabled.
  - JP1 is the IDE port: pins 1&2 disabled, 2&3 enabled. JP5 is the IRQ: pins 1&2 enabled, 2&3 disabled.
  - **Another card layout** (seen in a photo only, not tested) numbers them differently, and its bus-speed jumper is the other way round: JP1 is IOCHRDY (pins 1&2 disabled, 2&3 enabled), JP2 the bus speed (1&2 for 50 MHz, 2&3 for 33 MHz), and JP13 (MD1) and JP14 (MD0) the mode. Which pins give which mode isn't known. IDETEST and HardTime draw the first layout only.
  - JP2, JP3 and JP4 are one block of 3-pin jumpers lying flat; JP6 lies flat apart from them. IDETEST and HardTime draw them that way: first the block (modes 0-3 are keys 0-3 with JP2 at 33 MHz, 4-7 at 50 MHz), then JP6 (0: IORDY on, 1: off). The mode is logged with its time, "Mode 3 (240ns)".

| Mode (label) | JP3 | JP4 | Cycle | 16-bit read | 32-bit read |
|---|---|---|---|---|---|
| 3, 240 ns (fastest) | 1&2 | 1&2 | 9 clk | 12 clk | 21 clk |
| 2, 383 ns | 1&2 | 2&3 | 13 clk * | | |
| 1, 500 ns | 2&3 | 1&2 | 19 clk * | | |
| 0, 600 ns (slowest) | 2&3 | 2&3 | 22 clk | 25 clk | 47 clk |

- **Timing per mode:** in VL-bus clocks (30 ns at 33 MHz), bus jumper at 33 MHz or slower, IORDY off, with a Transcend CF card. Modes 3 and 0 are measured and fit the plain Winbond W83759's cycles for the same labels exactly; the rows with a * are that chip's, not timed here.
- **Notes:** A combo IDE and VGA card: with it fitted, its VGA replaces the test PC's usual video card (video BIOS "'IBM VGA Compatible", 32 KB at `C000h`). The internet has references to a ct9000.zip driver that hasn't been found yet. A BIOS was found on a card with a CT9000, but it had no code specific to the CT9000 chip
### CMD PCI0640B

- **Earliest observed Fab date:** Late 94
- **IDE ports:** 2 on the chip, but only 1 in VLB mode: the chip's second port isn't available on VL-bus. A card's second connector (labelled "ISA IDE" on the card tested) is a plain ISA port the chip doesn't time
- **Fastest mode:** PIO-4
- **IORDY:** Yes
- **Config method:** Software
- **Notes:** The chip has five hardware flaws:
  - **Shared data and status FIFO.** Disk data and the IDE status registers share a single buffer. Interrupts during reads can make the CPU mistake data bytes for status bytes (and the reverse), scrambling transfers
  - **Spurious Data Available interrupts.** Under heavy multitasking, the controller raises extra "Data Available" interrupts after a block finishes, throwing disk read routines out of step
  - **Shared primary and secondary channel registers.** Both IDE ports share one set of internal registers and data paths. Simultaneous commands on the two channels overwrite each other's state
  - **Flawed read-ahead prefetch buffer.** Its invalidation fails when writes or interrupts come in mid-read, so the buffer serves stale or misaligned sectors
  - **Floppy/tape DMA and 32-bit I/O bus contention.** The bus interface mishandles 32-bit host writes and collides with floppy or tape DMA running at the same time, dropping bytes during transfers
- **Detection:** probe run 5 of 16.
  - **Ports:** index `178h` / data `17Ch` first, then index `78h` / data `7Ch`.
  - **Test:**
    - register `50h` must not read `00h` or `FFh`;
    - its bit 5 must match the port pair: clear at `178h`, set at `78h` (the data sheet's CFR bit, as Linux checks it);
    - its bits 1–0 (the revision) must be 1–3;
    - `BDh` written to register `5Bh` must read back. The old value is put back.
- **Timing registers:** through the index/data pair (PCI0640B data sheet, Rev 1.4, Oct 1994).

| Register | Bits | Meaning |
|---|---|---|
| `50h` | 5 | Port pair: clear = `178h`, set = `78h` |
| | 1–0 | Revision |
| `51h` | 6, 7 | Read ahead off for drive 0, 1. With read ahead on, 32-bit works in READ/WRITE SECTORS, but moves only 16 bits in IDENTIFY and WRITE BUFFER; with it off, 32-bit moves only 16 bits in every command |
| | 3 | Secondary channel on: clear, `170h` doesn't answer. Clear at power-on on VL-bus, where the second port isn't available: it didn't seem to work, and setting it locked the PC at once. CMD's own drivers set it only on PCI |
| `52h` | | Shared by both channels |
| `53h`, `55h` | 7–6 | Address setup, drive 0, 1: `00` = 4 clocks, `01` = 2, `10` = 3, `11` = 5 |
| `54h`, `56h` | 7–4 | Drive 0, 1 active clocks: 0 = 16, 1 = 2, n = n |
| | 3–0 | Recovery clocks: 0 = 17, n = n + 1 |
| `57h`, `58h` | | Shared by the two secondary drives. Never seen working: the second port isn't available in VLB mode |
| `59h` | | Read-ahead length in quad words |

- **How VLBPIO sets it:**
  - Active 2–16 and recovery 3–17 clocks, the same byte to `54h` and `56h`.
  - Address setup in `53h` and `55h` bits 7–6 from the PIO mode's setup time, 2–5 clocks (5 at level 0, 2 at level 5).
  - `/PF:ON` clears bits 6 and 7 of `51h` (read ahead on, and 32-bit works); `/PF:OFF` sets them.
  - There is no posted-write bit.
  - **Secondary channel:** not set. A drive on the card's second connector is plain ISA IDE, timed by nothing.
- **Read ahead:**
  - Anything that leaves read ahead off, the BIOS included, runs slowly; this may explain the slow results seen before VLBPIO.
  - VLBPIO turns it on by default (`/PF:OFF` leaves it off), which is much faster on Douglar's card.
  - A 32-bit transfer also needs software that reads the data port with 32-bit `IN`: the BIOS's INT 13h reads 16 bits; IDETEST's raw test uses 32 bits when its check finds them working. With read ahead on, IDETEST `/RAW` should report `32-bit: Yes` and `transfer_bits` 32, with no verify errors

### DTC 805

- **Earliest observed Fab date:** Early 94
- **IDE ports:** 1
- **Fastest mode:** PIO-2
- **Config method:** Jumper
- **Config Jumpers:** W5 adds a wait state for a bus over 33 MHz: pins 1–2 for a 33 MHz bus, pins 2–3 (its 50 MHz position, the list's 50 MHz column) for over 33 MHz. IDETEST asks for W5 (0: bus 33 MHz or slower, 1: over 33 MHz), then the setting 0–F, drawn as W1–W4 in two rows of eight, slowest first, with the card's speeds at 33 and 50 MHz (0, D and E marked estimated).

| Setting | W1 | W2 | W3 | W4 | 33 MHz (KB/s) | 50 MHz (KB/s) | 33 MHz cycle (clocks) | 33 MHz cycle (ns) | 50 MHz cycle (clocks) | 50 MHz cycle (ns) | W5 on, 33 MHz bus (ns, est.) | Drive needs, 33 / 50 MHz |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 (not listed) | 2–3 | 2–3 | 2–3 | 2–3 | 3200 (est.) | 2500 (est.) | 21 | 630 | 40 | 800 | 1200 | PIO 0 / PIO 0 |
| 1 | 2–3 | 2–3 | 1–2 | 2–3 | 3300 | 2600 (est.) | 20 | 600 | 38 | 760 | 1140 | PIO 0 / PIO 0 |
| 2 | 2–3 | 1–2 | 2–3 | 2–3 | 3500 | 2800 (est.) | 19 | 570 | 36 | 720 | 1080 | PIO 1 / PIO 0 |
| 3 | 2–3 | 1–2 | 1–2 | 2–3 | 3700 | 2900 (est.) | 18 | 540 | 34 | 680 | 1020 | PIO 1 / PIO 0 |
| 4 | 1–2 | 2–3 | 2–3 | 2–3 | 3900 | 3100 (est.) | 17 | 510 | 32 | 640 | 960 | PIO 1 / PIO 0 |
| 5 | 1–2 | 2–3 | 1–2 | 2–3 | 4200 | 3300 | 16 | 480 | 30 | 600 | 900 | PIO 1 / PIO 0 |
| 6 | 1–2 | 1–2 | 2–3 | 2–3 | 4400 | 3600 | 15 | 450 | 28 | 560 | 840 | PIO 1 / PIO 1 |
| 7 | 1–2 | 1–2 | 1–2 | 2–3 | 4800 | 3800 | 14 | 420 | 26 | 520 | 780 | PIO 1 / PIO 1 |
| 8 | 2–3 | 2–3 | 2–3 | 1–2 | 5100 | 4200 | 13 | 390 | 24 | 480 | 720 | PIO 1 / PIO 1 |
| 9 | 2–3 | 2–3 | 1–2 | 1–2 | 5600 | 4500 | 12 | 360 | 22 | 440 | 660 | PIO 2 / PIO 1 |
| A | 2–3 | 1–2 | 2–3 | 1–2 | 6100 | 5000 | 11 | 330 | 20 | 400 | 600 | PIO 2 / PIO 1 |
| B | 2–3 | 1–2 | 1–2 | 1–2 | 6700 | 5600 | 10 | 300 | 18 | 360 | 540 | PIO 2 / PIO 2 |
| C | 1–2 | 2–3 | 2–3 | 1–2 | 7400 | 6300 | 9 | 270 | 16 | 320 | 480 | PIO 2 / PIO 2 |
| D (not listed) | 1–2 | 2–3 | 1–2 | 1–2 | 7700 (est.) | 6500 (est.) | 8.7 (est.) | 260 (est.) | 15.3 (est.) | 307 (est.) | 460 (est.) | PIO 2 / PIO 2 |
| E (not listed) | 1–2 | 1–2 | 2–3 | 1–2 | 8000 (est.) | 6800 (est.) | 8.3 (est.) | 250 (est.) | 14.7 (est.) | 293 (est.) | 440 (est.) | PIO 2 / PIO 2 |
| F | 1–2 | 1–2 | 1–2 | 1–2 | 8300 | 7200 | 8 | 240 | 14 | 280 | 420 | PIO 2 / PIO 2 |

- **The card's list:** it has 1–C and F (all four on pins 1–2); it leaves out 0 (all on pins 2–3, run once), D and E. 0 is estimated one step below 1; D and E are estimated a third and two thirds of the way from C to F (the cycle in equal steps, so neither is faster than F), to be replaced by measurements. Their clock counts aren't whole numbers, so the card's real values are probably C's or F's. The list gives no 50 MHz speed for 1–4. Listed speeds are its MB/s × 1000; "(est.)" marks a speed worked out here from the cycle time
- **Jumpers, cycle times:** each listed speed is one 16-bit word per data-port cycle, rounded to 0.1 MB/s, so cycle = 2 bytes ÷ speed. Every listed speed fits a whole number of bus clocks. For 1–C, one step per setting: at 33 MHz (30 ns) the cycle is 21 − n clocks; at 50 MHz (20 ns) it is 2 × (20 − n), two clocks per step. F doesn't follow that: it is 8 clocks at 33 MHz and 14 at 50, where the steps would give 6 and 10. The only listed speed off by more than rounding is F at 50 MHz: 14 clocks gives 7100, not 7200. "Drive needs" is the slowest PIO mode whose minimum cycle (PIO 0 600 ns, PIO 1 383 ns, PIO 2 240 ns, PIO 3 180 ns) is no longer than the setting's cycle. With W5 in its 50 MHz position on a 33 MHz bus, the card still counts the 50 MHz column's clocks, which are 30 ns long there, so every setting is slower than at 33 MHz: the "W5 on, 33 MHz bus" column gives those clock counts at 30 ns, an estimate
- **Detection:** none.
- **Measured:** settings 7 and 0 take one clock more than the 33 MHz cycle above for a 16-bit word, and a 32-bit read is two cycles plus 2 clocks. F reads a clock slower than that (10 clocks a word, 21 for 32-bit; writes 9 and 19), so its cycle is nearer 9 clocks than 8. The clock counts are the same on a 25 MHz bus.
- **Registers:** the chip leaves the drive's registers on the ISA bus; only the data port is on the VL bus.
- **Notes:** Only one card is known to use the chip; IDETEST's `/CSV` list uses the setting numbers above

- **Other names:** DTC 2278VL, jumpers W1–W5

### GoldStar GM82C711

- **Earliest observed Fab date:** Early 93
- **IDE ports:** 1
- **Fastest mode:** PIO-2
- **Config method:** Jumper
- **Other names:** CompassLab CL3202 (GS_DOS.SYS's device name is `CL32_DOS`). Not a PC Chips 82C711
- **Detection:** none.
- **Config Jumpers:** On the card JP4 is on top, JP3 below it and JP2 at the bottom. IDETEST draws them that way for each setting and logs the setting number.

| Setting | JP2 | JP3 | JP4 | 16-bit word, clk | 16-bit word, ns at 33 MHz | 32-bit read, clk |
|---|---|---|---|---|---|---|
| 7 (slowest) | 1&2 | 1&2 | 1&2 | ~20 | ~600 | ~39 |
| 6 | 1&2 | 1&2 | 2&3 | ~19 | ~570 | ~37 |
| 5 | 1&2 | 2&3 | 1&2 | ~18 | ~540 | ~35 |
| 4 | 1&2 | 2&3 | 2&3 | 17 | 510 | 33 |
| 3 | 2&3 | 1&2 | 1&2 | 16 | 480 | 31 |
| 2 | 2&3 | 1&2 | 2&3 | ~15 | ~450 | ~29 |
| 1 | 2&3 | 2&3 | 1&2 | ~14 | ~420 | ~27 |
| 0 (fastest) | 2&3 | 2&3 | 2&3 | 13 | 390 | 25 |

- **Timing per setting:** each setting adds one bus clock to a 16-bit word and two to a 32-bit read. Settings 0, 3 and 4 were measured (33.3 MHz bus, the loop's own time taken out; 4 on a GM82C712, which times the same); the others (~) follow from them. Setting 7 was measured another way, 7 clocks a word slower than 0. A 32-bit write takes 2 clocks less than a 32-bit read. The chip answers the drive's registers on the VL bus too, at the jumpered speed.

### GoldStar GM82C712

- **Earliest observed Fab date:** Mid 95
- Same as GoldStar GM82C711

### Holtek HT6560A

- **Earliest observed Fab date:** Late 94
- **IDE ports:** 1: the card has one connector, so it has no second channel to set
- **Fastest mode:** PIO-4
- **Config method:** Jumper + Software
- **Detection:** probe run 8 of 16 (the `holtek` probe, shared with the HT6560B).
  - **Test:** four rounds of `out 3E6h,00h` then `in 3E6h`.
  - **Match (6560A):** the first three reads are non-zero and the fourth reads `00h`.
  - What `3E6h` reads isn't the config byte. After the four rounds the chip takes the next `3E6h` write as config and the next `1F6h` write as timing, so the probe writes a whole set: config `05h` with the timing VLBPIO or the VLB Edition left, else the driver's `07h` with `FFh` (the slowest), then reads `1F7h`.
- **Timing registers:** write only (HT6560A data book).
  - **Sequence:** four reads of `3E6h`, the config byte to `3E6h`, the timing byte to `1F6h`, then a read of `1F7h`; `A0h` to `1F6h` afterwards.

| Byte | Bits | Meaning |
|---|---|---|
| Config (`3E6h`) | 0 | Set = primary channel (`1F0h`); clear moves the one connector to `170h` |
| | 1 | Set = no prefetch |
| | 2 | Normally set |
| | 3 | Set = 3 clocks of address setup |
| Timing (`1F6h`) | 7–4 | Recovery clocks 4–15; `0000` = 16, `0001` = 17 |
| | 3–0 | Active clocks 2–15; `0000` = 16 |

- **Readback:** the chip can't be read. IDETEST shows the byte VLBPIO left in its environment variable, or on the VLB Edition the byte the BIOS wrote at POST; else the `FFh` its probe wrote.
- **How VLBPIO sets it:**
  - Active 2–15 and recovery 2–16 clocks.
  - A config byte goes with every timing, since the chip expects one: `05h` (prefetch on, the default), `07h` with `/PF:OFF`, or when prefetch is left alone (an ATAPI drive on the channel).
  - There is no posted-write bit.

### Holtek HT6560B

- **Earliest observed Fab date:** Early 95
- **IDE ports:** 2
- **Fastest mode:** PIO-4
- **IORDY:** Yes
- **Config method:** Jumper + Software
- **Detection:** probe run 8 of 16 (the `holtek` probe).
  - **Test:** four rounds of `out 3E6h,00h` then `in 3E6h`.
  - **Match (6560B):** some of bits 0–5 read clear on the first three rounds, and all six are set on the fourth.
  - **The probe has to write a timing** on a 6560B: writing back what `3E6h` read once stopped the floppy controller until a power cycle. So it writes config `3Ch` and a timing byte the way the vendor's driver does:
    - the byte VLBPIO left in its environment variable;
    - else, on the VLB Edition, the byte the BIOS wrote at POST;
    - else the driver's default, `EFh`.
- **Timing registers:** write only, the same sequence as the HT6560A (HT6560B data book; Linux pata_legacy 5.15 agrees).

| Byte | Bits | Meaning |
|---|---|---|
| Config (`3E6h`) | 0 | PSPORT: 0 = primary |
| | 2 | FIFOEN: posted writes |
| | 5 | PFTCH: prefetch |
| Timing (`1F6h`) | 7–4 | Recovery clocks 2–15; `0000` = 16 |
| | 3–0 | Active clocks 2–15; `0000` = 16 |

- **Straps:** CS3FXN/CS37XN give 15/15, 10/10, 7/7 or 4/4 clocks before any software runs.
- **Readback:** the chip can't be read. IDETEST shows the byte VLBPIO left, the VLB Edition's, or the default the probe wrote.
- **How VLBPIO sets it:**
  - Active 3–15 and recovery 2–16 clocks. The chip takes active 2, but that failed on every card tried.
  - Config `1Ch`: FIFO on, prefetch off. `/PF:ON` sets bit 5 (`3Ch`, both on, as the vendor's driver writes it), `/PW:OFF` clears bit 2.
- **Prefetch makes reads slower** on this chip, at every setting timed (25 and 33.3 MHz, a CompactFlash card): at 3 + 2 clocks a 32-bit read takes 10 clocks with it off and 19 with it on, and 16 sectors in one command read at 9,395 KB/s against 5,689. Writes are the same. The Read figure in the table at the top was measured with prefetch on, so it is low.

### Lion 3+

- **Earliest observed Fab date:** Mid 95
- **IDE ports:** 2
- **Fastest mode:** PIO-4
- **Config method:** Jumper + Software
- **Detection:** probe run 9 of 16.
  - **Config window:** with interrupts off, read `1F3h`, `1F2h`, `3F6h` twice and `1F2h` twice; then `1F0h` is an index port and `1F1h` a data port. A read of `1F5h` closes the window.
  - **Test:** save registers 2 and 3, write `AAh` to 2 and `55h` to 3.
  - **Match:** both read back, and register 5 AND `E0h` = `60h`. Registers 2 and 3 are put back.
- **Timing registers:** through the config window. What each nibble counts is taken from the vendor driver's tables, not a data sheet.

| Register | Bits | Meaning |
|---|---|---|
| 0, 1 | 7–4 | Drive 0, 1: 16 − active clocks |
| | 3–0 | 16 − recovery clocks |
| 2, 3 | | Set by the main driver by bus class, the same value to both (`CCh` at the slowest class to `33h` at the fastest): probably the second port's drives 0, 1, set to the class's mode-0 value since the driver doesn't know those drives. Not yet confirmed |
| 4 | | 2 bits per drive, by bus class and mode; not decoded |
| 5 | 7–5 | `011` on this chip (the probe's match) |
| 6 | 7 | The second IDE port (170h) on. The vendor's main driver writes `60h`, leaving it off; its second-port driver sets the bit and nothing else, and then runs the drives at 170h without writing any timing. Off (`00h`) at power-on: a drive on the second connector doesn't answer until it is set |

- `00h` in registers 0 and 1 is the slowest.
- **How VLBPIO sets it:** active 1–16 and recovery 1–16 clocks, the same byte to registers 0 and 1. No prefetch or posted-write bit. With `/P:2`: registers 2 and 3, after setting register 6 bit 7 if the second port is off and nothing else answers at 170h.

### Mach Speed GTK6189

- **Earliest observed Fab date:** Early 94
- **IDE ports:** 1
- **Fastest mode:** PIO-1?
- **Detection:** none.
- No driver found.
- Frequently found paired with a Cirrus CL-GD5428 VGA;
- The 40-pin IDE header has never been seen fitted, some traces run to the VGA chip.
- The card ROM is a standard Cirrus VGA BIOS with nothing about IDE. Jumper positions are unpopulated except one that is hard-shorted, probably to disable the IDE function. Possibly IDE functionality was dropped late in the design

### OPTI 82C611

- **Earliest observed Fab date:** Early 93
- **IDE ports:** 1 accelerated. A card's second connector is a plain ISA port the chip doesn't time
- **Fastest mode:** PIO-3
- **Config method:** Jumper + Software
- **Notes:** Should be found and set the same way as the 82C611A. Not tested on a card
- **Revision:** `1F5h` bits 6–5 in config mode. OPTi's SETUPVIC takes revision 0 as the 82C611 and any other as the 82C611A, and programs them differently:
  - Timing registers A and B at `1F0h`/`1F1h`, selected by `1F6h` bit 0, with the same layout as the 82C611A.
  - `1F3h` bit 2 puts drive 0 on register timing and bit 3 drive 1; with both set both drives use it (SETUPVIC's "drive 2", programmed through register A). SETUPVIC leaves bit 7 (the 82C611A's REGTIM2) alone, so the 82C611 likely can't time the two drives separately.
  - The address setup in the cycle is the mode strap's: SETUPVIC takes it from a table by bus clock and mode strap, not from its command line.
  - Every OPTi card logged so far reads revision 1, which is how VLBPIO sets it (REGTIM2 + REGTIM0). A card reading revision 0 hasn't been seen.

### OPTI 82C611A

- **Earliest observed Fab date:** Late 94
- **IDE ports:** 1 accelerated. A card's second connector is a plain ISA port the chip doesn't time
- **Fastest mode:** PIO-4
- **IORDY:** Card
- **Config method:** Jumper + Software
- **Notes:** MR BIOS V1.60 for the OPTi 495XLC (build `OPTI4BH`) finds this chip at POST and programs it from its "VL-Bus IDE & Local-Bus IDE Controller Configuration" screen: External Jumper or Selectable Rate per drive, a rate in MB/S, and the LRDY wait state.
- **Detection:** probe run 11 of 16.
  - **Task file check:** write `C0h` to `1F3h`, then `3Ch` to `1F2h`; `1F3h` must still read `C0h` (else there's no task file there).
  - **Config mode:** with interrupts off, two word reads of `1F1h`, then `03h` to `1F2h`. Read `1F3h`, then `83h` to `1F2h` leaves config mode.
  - **Match:** the config-mode read of `1F3h` isn't `C0h`, isn't the `03h` just written, and `1F3h` reads `C0h` again afterwards.
  - `1F2h` and `1F3h` are put back.
- **Timing registers:** in config mode (OPTi 82C611A Data Book 1.0, 1995). Linux pata_legacy 5.15 uses the same sequence.

| Register | Bits | Meaning |
|---|---|---|
| `1F0h` | 7–4 | Read: command pulse − 1 clocks (1–16) |
| | 3–0 | Read: recovery − 2 clocks (2–17) |
| `1F1h` | | Write timing, as `1F0h` |
| `1F3h` | 2, 3, 7 | REGTIM0, REGTIM1, REGTIM2: which drive uses timing register A, B or the strap timing (Table 4-1) |
| | 4 | 1 wait state for VL-bus reads (else 2) |
| | 6 | 0 wait states for writes (posted writes; else 1) |
| `1F5h` | 1–0 | Bus clock strap: 50, 40, 33, 25 MHz |
| | 3–2 | Mode strap |
| | 6–5 | Revision |
| `1F6h` | 0 | Selects timing register A (0) or B (1) at `1F0h`/`1F1h` |
| | 3–1 | DRDY delay − 2 |
| | 5–4 | Address setup − 1 (used only with REGTIM2 set) |
| | 6 | Read prefetch (ENPREF) |
| | 7 | IDE float |

- Without register timing a drive runs at the mode straps, whose timing is the data book's Table 4-2.
- **How VLBPIO sets it:**
  - Command pulse 1–16 and recovery 2–17 clocks, the same byte to `1F0h` and `1F1h` of both A and B.
  - `1F6h`: address setup from the PIO mode, 1–4 clocks; DRDY delay and float kept; bit 6 set with `/PF:ON` and cleared with `/PF:OFF`.
  - `1F3h`: REGTIM0 and REGTIM2 (drive 0 on A, drive 1 on B, the data book's recommended setting), ENDO and ENSMI kept. Bit 4 set at levels 1–5, clear at level 0. Bit 6 set with `/PW:ON`, cleared with `/PW:OFF`.
  - **Secondary channel:** not set: the chip times one port only, at `1F0h`.
### Opus Op VIC1

- **Earliest observed Fab date:** 9337 (9335 as the ProChip PR4030)
- **IDE ports:** 1
- **Fastest mode:** PIO-2?
- **Config method:** Software
- **Other names:** ProChip PR4030 (the same ports, unlock and registers in Elitegroup's driver; probably the VIC1: their earliest dates are two weeks apart, and the VIC3's is most of a year later)
- **Detection, timing registers and VLBPIO:** as the Opus Op VIC3, the same code. Not tested on a card
- "VIC" = VESA-IDE Interface Controller, the drivers' own name

### Opus Op VIC3

- **Earliest observed Fab date:** 9423
- **IDE ports:** 2
- **Fastest mode:** PIO-2?
- **Config method:** Software
- **Detection:** probe run 13 of 16.
  - **Ports:** index port `26h`, `2Ah`, `2Eh` or `34h`, data port at index + 1; card number n = 0–7.
  - **PIC:** those ports are copies of the master 8259 on boards that decode only A0 at `20h`–`3Fh`. So each access runs with interrupts off, and the 8259 is set up again afterwards the way the BIOS sets it for DOS (ICW1 `11h`, ICW2 `08h`, ICW3 `04h`, ICW4 `01h`), its mask put back.
  - **Already open** when register `0Fh` reads `09h`, register `01h`'s two nibbles are equal and register `02h` bits 7–5 = n.
  - **Else unlock:** `50h | n`, then `58h | n`, to the index port.
  - **Match:**
    - register `0Fh` AND `F8h` = `08h`, and still so after `FFh` is written to it (read-only);
    - register `01h` reads back `FFh` and `00h`; its old value is put back.
  - The chip is left unlocked, as the drivers leave it.
- **Timing registers:** active clocks (high nibble) and recovery clocks (low nibble), from the vendor's tables and the PR4030's driver; not checked on a card.

| Register | Meaning |
|---|---|
| `00h` | Bit 0: IDE port on, it seems. The drivers only take a channel with it set, then write `87h` (3.00) or `83h` (3.01). Bit 1: FIFO on, as the PR4030's driver names it. Bits 7–4: that driver's option `IDRZ`, meaning not given; it writes `07h` |
| `01h` | The IDE port's address: high nibble `F` = `1F0h`, `7` = `170h`; both nibbles are the same |
| `02h` | Bits 7–5: the card number |
| `04h` | 16-bit data port reads, both drives |
| `05h` | 16-bit data port writes, both drives |
| `08h`, `09h` | 8-bit registers, probably reads and writes |
| `0Ah` | The Opus drivers write `11h`, the PR4030's `33h`; meaning not known |
| `0Bh` | Bit 4: LRDY#, 0 = synchronous, 1 = asynchronous, from the PR4030's driver |
| `0Fh` | ID: `08h`–`0Fh`, read-only |

- **How VLBPIO sets it:** active 2–15 and recovery 2–15 clocks, the same byte to `04h` and `05h`. `08h` and `09h` are left alone. Not tested on a card
- "VIC" = VESA-IDE Interface Controller, the drivers' own name

### PiC 1288A-125

- **Earliest observed Fab date:** Late 93
- **IDE ports:** 1
- **Fastest mode:** PIO-2
- **IORDY:** Yes
- **Config method:** Jumper
- **Other names:** VIDE-1
- **Detection:** none.
  - VLBPIO run straight after IDETEST once took it for a Promise PDC20230C: the Promise unlock's write to `1F2h` didn't take. The Promise probe now rejects that.
- **Config Jumpers:**
  - JP10 (2-pin) closed for IORDY.
  - JP2 the VL-bus speed: pins 1&2 for 40 or 50 MHz, 2&3 for 33 MHz or slower.
  - A card without JP12 has settings 1 and 3 only.
  - IDETEST asks for JP10 and JP2 together (0: IORDY on, 40/50 MHz; 1: IORDY on, 33 MHz or slower; 2: IORDY off, 40/50 MHz; 3: IORDY off, 33 MHz or slower), then the speed 0–3.

| Speed | JP3 | JP12 | JP2 on 33 MHz or slower | JP2 on 40/50 MHz |
|---|---|---|---|---|
| 0 (fastest) | 1&2 | 1&2 | 953 ns / 32 clk | not run |
| 1 | 1&2 | 2&3 | 1,490 ns / 50 clk | 832 ns / 28 clk |
| 2 | 2&3 | 1&2 | not run | not run |
| 3 (slowest) | 2&3 | 2&3 | not run | not run |

- **Timing per speed:** measured on a 512 MB Xceed CF card (a SMART CF card for the 40/50 MHz run), IORDY on and off alike; every one of those runs failed its disk tests, so the times may not be the card's best. There are too few points, and JP2 acts the reverse of its labels, so speeds 2 and 3 aren't estimated. An earlier run with the jumpers not logged gave 832 ns (28 clocks) and 563 ns (19 clocks) on its "normal" and "fast" settings.
- **Notes:** No driver found. The card tested is PCB v1.4. A v1.6 PCB with the same chip has two speed jumpers (JP3 and JP12) labeled for speeds 0–3, and the same JP2 bus-speed jumper. On Douglar's v1.6 the BIOS stops at "waiting for 80 to spin up" with every CF card tried, so it hasn't been tested
- **32-bit:** none. HardTime doesn't time it 32-bit.
### Promise PDC20230B

- **Earliest observed Fab date:** Mid 93
- **IDE ports:** 1
- **Fastest mode:** PIO-3
- **Config method:** Jumper
- **Other names:** CompassLab CL3201 (fab 9314); TurboChip B
- **Detection:** none.
  - The check Linux and the vendor's driver describe (`55h` to `1F2h`, the third of three reads back to back returns `00h`; Soucek) didn't work on Douglar's card: `55h` read back three times (2026-11-13).
- **Config Jumpers:** two 3-pin headers side by side; IDETEST draws them and logs "setting 0" and so on.

| Setting | Left cap | Right cap | 16-bit word, ns | Bus clocks |
|---|---|---|---|---|
| 0 (slowest) | top two pins | top two pins | 622 | 21 |
| 1 | bottom two | top two | 622 | 21 |
| 2 (fastest) | bottom two | bottom two | 442 | 15 |
| 3 (undefined) | top two | bottom two | the fast CF card didn't answer IDENTIFY | – |

- **Timing per setting:** all measured, the same on two CF cards. Settings 0 and 1 time the same.
- **32-bit:**
  - Plain 32-bit `IN` from `1F0h` gives bad data (IDENTIFY: 154 of 256 words differ, 230B-CF4).
  - The chip needs a "VLB sync" (interrupts off, three reads of `1F2h`) before 32-bit I/O (Soucek).
  - With it, 32-bit reads return the right data, but each dword takes two 16-bit cycles, so it is no faster.
  - The tools time it 16-bit only; HardTime doesn't time it 32-bit.

### Promise PDC20230C

- **Earliest observed Fab date:** Late 93
- **IDE ports:** 1
- **Fastest mode:** PIO-4
- **IORDY:** Yes
- **Config method:** Software
- **Other names:** VG3, TurboChip C
- **Detection:** probe run 12 of 16 (the `promise` probe, shared with the PDC20630).
  - **Config-mode unlock**, exactly as the driver does it, with no other I/O cycle in between:
    - read `1F5h`;
    - set `1F2h` bit 7;
    - with interrupts off, read `1F2h`, `3F6h` twice, then `1F2h` three times.
  - **Match:** the first `1F2h` read still shows bit 7 set (so the write took), and the last one shows it clear: the chip is now in config mode.
  - A read of `1F5h` leaves config mode.
  - **PDC20230C or PDC20630:** see the PDC20630 for the `1F8h` check that tells them apart.
  - The task file (`1F2h`–`1F4h`) is put back.
- **Timing registers:** in config mode.

| Register | Bits | Meaning |
|---|---|---|
| `1F2h` | 6 | Both drives at the chip's maximum speed (Soucek) |
| `1F3h` | 2–0 | Master speed, 0 (slowest) to 7 |
| | 5–3 | Slave speed |
| | 6 | Bus clock: set for 33 MHz or slower. Clear, every level runs about a third slower on a 33 MHz bus |
| `1F4h` | 4, 5 | IORDY mode, master, slave: works on the PDC20630 only |
| | 6, 7 | Fast mode, master, slave: with speed 7, PROMISE.SYS's level 8. Works on the PDC20630 only |

- Bus clocks per speed (MR BIOS 3.21, SiS 471 build, `6D41h`/`6D39h`; IDETEST's readout uses it):

| `1F3h` bit 6 | Speed 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| Set, clk | 21 | 20 | 17 | 16 | 13 | 12 | 9 | 8 |
| Clear, clk | 31 | 28 | 26 | 25 | 20 | 19 | 15 | 12 |

- **Measured** with a CompactFlash card at 25 and 33.3 MHz: maximum speed is the only bit that beats speed 7, a dword in 12 clocks against 16, reads and writes alike. Fast mode, IORDY mode and `1F3h` bit 7 change nothing on this chip.
- The jumpers give speeds 2, 4 and 6.
- **How VLBPIO sets it:** the same speed for both drives.
  - Level 0: speed 0. Levels 1 and 2: the fastest speed whose clocks in the table above cover the PIO cycle (at 33 MHz, speed 4 and 7). Levels 3–5: speed 7. The cycle of each level at each bus speed is in [Timing by bus speed](#timing-by-bus-speed).
  - `1F3h` bit 6 set on a bus of 34 MHz or slower.
  - `1F2h` bit 0 set, as Linux does; bit 6 (maximum speed) set at level 3 and up, or level 4 and up on a bus over 34 MHz. Below that it would be too fast for the drive: 180 ns at 33.3 MHz, where speed 7 alone gives PIO 2's 240, and 150 ns at 40 MHz, where PIO 3 needs 180.
  - Levels 3–5 also set fast mode (`1F4h` bit 6, 7) for each drive that lists PIO 3 or 4.
  - No prefetch setting: `/PF` changes nothing.

### Promise PDC20630

- **Earliest observed Fab date:** Mid 94
- **IDE ports:** 1 on VL-bus. No card with a second port the chip times is known: a card's second connector is a plain ISA port, so there is no secondary timing to set
- **Fastest mode:** WDMA2
- **IORDY:** Yes
- **Config method:** Software
- **Other names:** VG4
- **Notes:** READ/WRITE DMA (`C8h`/`CAh`) enables MWDMA to the chip, but data still moves to memory by PIO from `1F0h`. MWDMA runs very slowly with many PATA-to-SATA adapters, and it failed on some very compatible CompactFlash cards
- **Detection:** as the PDC20230C, then:
  - in config mode set `1F4h` bit 3 and leave config mode: on a PDC20630 that turns on an index/data pair at `1F8h`/`1F9h`;
  - **match:** writes of `05h` and `02h` to `1F8h` read back the index in bits 2–0;
  - unlock again, clear bit 3, leave, and put `1F4h` and `1F2h` back.
- **Timing registers:** `1F2h`–`1F4h` as the PDC20230C, plus:
  - Four multiword DMA timing registers through `1F8h`/`1F9h`, answering only while `1F4h` bit 3 is set. PIO doesn't use them.
  - Register 7 = transfer status.
  - **IORDY mode** (`1F4h` bits 4, 5) is the fastest PIO setting: the chip then ignores the `1F3h` speed, fast mode and maximum speed. A dword takes 12 clocks against 14 with fast mode, 360 ns against 420 at 33.3 MHz, measured with a CompactFlash card at 25 and 33.3 MHz. The drive must support IORDY. Those runs wrote only the drive's sector buffer. With IORDY mode set by VLBPIO, DOS writes to the disk hung the PC.
  - `1F3h` bit 7 makes no difference to the cycle.
- **How VLBPIO sets it:** as the PDC20230C, except that `1F2h` bit 6 (maximum speed) is set only at level 5, and that levels 3–5 set IORDY mode (`1F4h` bit 4, 5) in place of fast mode for each drive that lists IORDY and PIO 3 or 4 only when asked to (`/IORDY:ON`), since disk writes hung with it. IORDY mode overrides the speed, so every other setting clears it.
- **Multiword DMA:** the DMA runs between the drive and the chip only; the data still crosses the VL bus by PIO from `1F0h`, one sector at a time. This is how PROMISE.SYS 3.3 does it, and IDETEST's `/DMA:ON` does the same (primary channel only):
  - **The drive must list it:** IDENTIFY word 49 bit 8 (DMA), word 53 bit 1 (words 64–70 valid), and word 63 bit 0 or 1 (multiword DMA 0 or 1).
  - **Set up, once:** unlock config mode and set `1F4h` bit 3, which turns on the `1F8h`/`1F9h` pair. Send SET FEATURES `03h` with `20h` + the mode (`21h` for mode 1). PROMISE.SYS never sets mode 2, and its tables have no timing for it.
  - **The chip's timing:** a word per drive, low byte to register 2n and high byte to 2n+1 (n = 0 master, 1 slave), from PROMISE.SYS's tables. The level comes from word 65 (≤120 ns level 7, one level less per 20 ns, >240 ns level 0), the table from the bus speed; on a 33 MHz bus level 7 is `0402h`. What the bits mean isn't known. Then clear `1F4h` bit 3 until a transfer.
  - **Each transfer:** turn the pair on and send READ DMA (`C8h`) or WRITE DMA (`CAh`). For each sector, select register 7 (`07h` to `1F8h`) and poll `1F9h`: bit 1 = a sector is ready to read, bit 0 = room for one to write, bit 4 = done or error. Then move 512 bytes through `1F0h`, 16- or 32-bit.
  - **Finishing:** wait for IRQ 14 before touching the drive: reading its status earlier puts a host cycle on the cable in the middle of the DMA, and the drive stays busy. Then write `00h` to `1F7h` with the pair still on (the chip takes it, not the drive), read the status, write `00h` to `1F2h` after a good transfer, and turn the pair off. On a timeout PROMISE.SYS writes `02h` to `1F7h`.

### QDI Vision 5500

- **Earliest observed Fab date:** Not seen yet
- **IDE ports:** 1
- **Fastest mode:** PIO-2?
- **Config method:** Unknown
- **Detection:** none.
- **Note:** The existence of this chip was inferred because the TH99 repository listed a card named "QDI5500 VLB IDE". No other references exist.

### QDI Vision 6500

- **Earliest observed Fab date:** Mid 93
- **IDE ports:** 1
- **Fastest mode:** PIO-3
- **Config method:** Software
- **Detection:** probe run 1 of 16. Read only.
  - **Ports:** the config register at `31h`, then `B1h`.
  - **Match:** upper nibble `C0h`, and bit 1 matching the port (set = `B1h`).
- **Timing registers:** one timing register for both drives, at `30h` or `B0h` (Petr Soucek's QD6500 page, Linux qd65xx).

| Register | Bits | Meaning |
|---|---|---|
| Config (`31h`/`B1h`) | 7–4 | ID: `Ch` |
| | 0 | IDE at `1F0h` (else `170h`) |
| | 1 | Base `B0h` (else `30h`) |
| | 2 | Bus clock strap (ID3): set = 33 MHz or slower, clear = over 33 MHz. Picks the formulas below |
| | 3 | Disabled |
| Timing (`30h`/`B0h`) | 7–4 | Recovery: 15 − bits with config bit 2 set, else 18 − bits |
| | 3 | Set by the drivers |
| | 2–0 | Active: 9 − bits with config bit 2 set, else 8 − bits |

- **How VLBPIO sets it:** active 2–9 and recovery 1–15 clocks with config bit 2 set, active 1–8 and recovery 3–18 with it clear, worked into one byte by that formula, with bit 3 set. No prefetch setting: `/PF` changes nothing. Set only when strapped to the primary channel (`1F0h`).
- **The two ranges:** the pairing looks crossed (the faster strap has the longer recovery but the shorter active), but the vendor's driver uses the same limits, and takes the slowest setting as 24 clocks with bit 2 set and 26 with it clear. On a card with bit 2 set, 72 settings timed at 33 MHz fit 2–9 / 0–15 to 0.1 clocks. With bit 2 clear, all 128 settings timed on the same bus fit 1–8 / 3–18, apart from the shortest: active 1 takes 2 clocks off the recovery, active 2 takes 1 off, and a recovery under 5 counts as 5. A jumper on the card can take the strap from the VL-bus slot: with "Sense clock frequency from VL slot" enabled the chip saw a 33 MHz slot as 33 MHz or slower, and with it disabled the chip ran as over 33 MHz.

### QDI Vision 6580

- **Earliest observed Fab date:** Late 94
- **IDE ports:** 2
- **Fastest mode:** PIO-4
- **IORDY:** Card
- **Config method:** Software
- **Notes:** PIO timing based on bus clock makes the controller less robust on some systems
- **Detection:** the QD6500's probe; the upper nibble is `A0h` or `50h`.
- **Timing registers:** at base (`30h` or `B0h`), base+2 and base+3 (Petr Soucek's QD6580 page, Linux qd65xx).

| Register | Bits | Meaning |
|---|---|---|
| Base, base+2 | 7–4 | 15 − recovery clocks |
| | 3–0 | 17 − active clocks |
| Base+3 (control) | 0 | Set (jumper JP5): secondary channel off, and the two registers are the primary's master and slave. Clear: base is the primary channel and base+2 the secondary, each for both drives |
| | 1 | Hard drives only (jumper); clear = ATAPI drives allowed |
| | 7 | Read ahead and posted writes together |

- **How VLBPIO sets it:**
  - Active 2–17 and recovery 2–15 clocks, the same byte to base and base+2.
  - Control register `DFh` (bit 7 set) with `/PF:ON` or `/PW:ON`, `5Fh` with either `:OFF`; without them it is left alone.
  - Only the primary channel's drives are checked for ATAPI, so with a CD-ROM on the secondary use `/PF:OFF`.

### SIS 83C601

- **Earliest observed Fab date:** Early 95
- **IDE ports:** 1
- **Fastest mode:** PIO-3
- **IORDY:** Yes
- **Config method:** Software
- **Notes:** 83C601 has newer fab dates than the 83C611.
- **Other names:** Might also work as a PCI controller PCI ID `1039:0601`
- **Detection, timing registers and VLBPIO:** as the SiS 83C611: one probe (`sis`) and one setter cover both.
- **Prefetch:** gives about a 10% to 30% performance increase but intermittently crashes at the fastest wait states. The bit is the 83C611's; this chip's own drivers have no prompt for it.

### SIS 83C611

- **Earliest observed Fab date:** Late 93
- **IDE ports:** 1
- **Fastest mode:** PIO-3
- **IORDY:** Yes
- **Config method:** Software
- **Notes:** Older than the 83C601, and slightly slower: with prefetch off on both, a 32-bit read takes 2 clocks more at the same wait state (1 more at wait state 0)
- **Other names:** Driver banner says "VL/PCI-IDE"; the PCI check is unused
- **Detection:** probe run 10 of 16.
  - **Unlock:** with interrupts off and nothing in between, read `1F3h`, then `1F2h` four times.
  - **Match:** write `F3h` to `1F2h`; it reads back `D3h` (bit 5 reads clear), and `FFh` on the next read, on both chips. `1F2h` is put back.
  - The `F3h` is a handshake, not a setting: the drivers go on to write the setting bytes. When the timing is known (VLBPIO's byte, or the VLB Edition's from POST), the probe finishes that sequence with it, since a bare probe left the chip slower. When it isn't known, the probe reads `1F7h` to end the sequence before `1F2h` is put back: the next byte written to `1F2h` could otherwise be taken as byte 1, the wait states. Run this way on both chips from power-on, the probe left the speed as it was. It hasn't been tried on a chip that another program set faster.
- **Timing registers:** written only, through `1F2h` after the unlock and the `F3h` handshake, with reads of `1F2h` between the bytes:

| Byte | Bits | Meaning |
|---|---|---|
| 1 | 3–0 | Primary channel wait states, 0 fastest to 7 slowest |
| | 7–4 | Secondary channel wait states |
| 2 | | `B5h` from the 83C611's driver, followed by bytes 3 and 4. The 83C601's driver (S134XM1.SYS 2.0) writes `F5h` and stops there, for the primary channel, and so does Tyan's second-channel driver (T507P.SYS 1.1). So `F5h` is a complete sequence of its own, not a second-channel switch; what bit 6 does isn't known |
| 3 | 1 | PIO 3 |
| | 4 | Post-write buffer |
| | 5 | Prefetch buffer |
| 4 | | What `1F2h` reads, written back |

- A wait state is 2 clocks a cycle, from about 8 clocks at wait state 0 (32-bit reads), at 25 and 33.3 MHz alike. The 83C611 adds 4 clocks to a 32-bit read, the 83C601 about 2.
- **At power-on** both chips run at the 83C611's wait state 7: 832 ns a word, 1,480 ns a dword and about 2,670 KB/s at 33.3 MHz. The 83C601 gets 2 clocks a dword faster once wait state 7 is written to it.
- **Prefetch:** gives no performance increase, but causes no trouble either: it was stable at every wait state, the fastest too.
- **Readback:** the timing can't be read: byte 1 read `FFh` right after `71h` was written, on both chips. IDETEST shows the byte VLBPIO left, or the VLB Edition's. The other bytes do read back, and each `1F2h` read after the first shows the next byte's register. In one run on each chip, byte 2 kept a low digit of its own, 1 on the 83C601 and 3 on the 83C611, and byte 3 was `00h` and `0Ch` before it was set. Whether that marks the chip, or a strap on the card, isn't known. `VLBPIO /V` logs every read.
- **How VLBPIO sets it:**
  - Byte 1: `70h` + n, the secondary at 7 and the primary at 7, 4, 3, 2, 1, 0 for levels 0–5: an even spread, not a calculation.
  - Byte 3: what `1F2h` reads, with bit 1 set when a drive lists PIO 3; bit 5 with `/PF:ON` (cleared with `/PF:OFF`), bit 4 with `/PW:ON` (cleared with `/PW:OFF`). Without them the bits stay as the chip reads.
  - With `/P:2`: the secondary's wait states in the high nibble, the primary's kept as last written, then `F5h` instead of `B5h` and no byte 3, as Tyan's second-channel driver writes them (the 83C601's own driver writes the same pair). The same `F5h` sequence goes out once before the drives at `170h` are looked for. A later primary setting writes `B5h` again, as the SiS driver does after the Tyan one.

### SIS 85C407

- **Earliest observed Fab date:** Mid 93
- **IDE ports:** 1
- **Fastest mode:** PIO-2?
- **Config method:** BIOS Setup
- **Notes:** An ISA bus buffer and peripheral controller, not a dedicated VL-bus IDE controller: for IDE it acts as a dumb bus buffer. Micronics sold it rebranded as the MIC491. No driver; but a Gateway BIOS seems to set the controller speed
- **Other names:** Micronics MIC491 (onboard on the Micronics GJX30G; BIOS says "Gateway 2000 Local Bus BIOS")
- **Detection:** probe run 16 of 16, the last: there is no ID register. Untested.
  - **Chipset:** registers `50h`–`5Ah` of the companion SiS 85C461/471 (Micronics MIC471/472) at index `22h` / data `23h`. They must not all read `FFh` or all read the same.
  - **Setup window:** `out 9Ch,7Fh` opens ports `102h`–`106h`, `out 9Ch,FFh` closes it.
  - **Match:** `104h` holds one of the BIOS's IDE speeds: `69h` (Normal), `67h` (Medium) or `63h` (Fast).
- **Timing registers:** in the setup window.

| Port | Bits | Meaning |
|---|---|---|
| `102h` | 0 | IDE on |
| `104h` | | Speed: `69h` Normal, `67h` Medium, `63h` Fast |

- **How VLBPIO sets it:** `69h` at level 0, `67h` at level 1, `63h` at levels 2–5. Which PIO mode each speed is isn't known.

### Tans TS8310

- **Earliest observed Fab date:** Mid 94
- **IDE ports:** 2
- **Fastest mode:** PIO-1?
- **Config method:** Unknown
- **Detection:** Unknown
- **Timing registers:** Unknown

### Tans TS8310A

- **Earliest observed Fab date:** Late 94
- **IDE ports:** 2
- **Fastest mode:** PIO-1?
- **Config method:** Unknown
- **Detection:** Unknown
- **Timing registers:** Unknown
- **Notes:** No jumpers.

### UMC UM82C871F

- **Earliest observed Fab date:** Mid 93
- **IDE ports:** 1
- **Fastest mode:** PIO-3
- **Config method:** Jumper
- **Config Jumpers:** each drive has a JPC setting (JPC3–JPC0), the active time, and a JPR setting (JPR3–JPR0), the recovery; the cycle is the two added. All on pins 2&3 is the fastest, the card's "Best speed: AT:3 RT:4". IDETEST asks for JPC, then JPR, each 0–F drawn slowest first, and logs them as "JPC 3 (6T), JPR 3 (7T)".

JPC, the active time (ACT = JPC + 3 clocks):

| Hex | JPC3 | JPC2 | JPC1 | JPC0 | ACT (clocks) | 25 MHz (ns) | 33 MHz (ns) | 40 MHz (ns) | 50 MHz (ns) |
|---|---|---|---|---|---|---|---|---|---|
| 0 | 2–3 | 2–3 | 2–3 | 2–3 | 3 | 120 | 90 | 75 | 60 |
| 1 | 2–3 | 2–3 | 2–3 | 1–2 | 4 | 160 | 120 | 100 | 80 |
| 2 | 2–3 | 2–3 | 1–2 | 2–3 | 5 | 200 | 150 | 125 | 100 |
| 3 | 2–3 | 2–3 | 1–2 | 1–2 | 6 | 240 | 180 | 150 | 120 |
| 4 | 2–3 | 1–2 | 2–3 | 2–3 | 7 | 280 | 210 | 175 | 140 |
| 5 | 2–3 | 1–2 | 2–3 | 1–2 | 8 | 320 | 240 | 200 | 160 |
| 6 | 2–3 | 1–2 | 1–2 | 2–3 | 9 | 360 | 270 | 225 | 180 |
| 7 | 2–3 | 1–2 | 1–2 | 1–2 | 10 | 400 | 300 | 250 | 200 |
| 8 | 1–2 | 2–3 | 2–3 | 2–3 | 11 | 440 | 330 | 275 | 220 |
| 9 | 1–2 | 2–3 | 2–3 | 1–2 | 12 | 480 | 360 | 300 | 240 |
| A | 1–2 | 2–3 | 1–2 | 2–3 | 13 | 520 | 390 | 325 | 260 |
| B | 1–2 | 2–3 | 1–2 | 1–2 | 14 | 560 | 420 | 350 | 280 |
| C | 1–2 | 1–2 | 2–3 | 2–3 | 15 | 600 | 450 | 375 | 300 |
| D | 1–2 | 1–2 | 2–3 | 1–2 | 16 | 640 | 480 | 400 | 320 |
| E | 1–2 | 1–2 | 1–2 | 2–3 | 17 | 680 | 510 | 425 | 340 |
| F | 1–2 | 1–2 | 1–2 | 1–2 | 18 | 720 | 540 | 450 | 360 |

JPR, the recovery time (REC = JPR + 4 clocks), as the card's chart has it:

| Hex | JPR3 | JPR2 | JPR1 | JPR0 | REC (clocks) | 25 MHz (ns) | 33 MHz (ns) | 40 MHz (ns) | 50 MHz (ns) |
|---|---|---|---|---|---|---|---|---|---|
| 0 | 2–3 | 2–3 | 2–3 | 2–3 | 4 | 160 | 120 | 100 | 80 |
| 1 | 2–3 | 2–3 | 2–3 | 1–2 | 5 | 200 | 150 | 125 | 100 |
| 2 | 2–3 | 2–3 | 1–2 | 2–3 | 6 | 240 | 180 | 150 | 120 |
| 3 | 2–3 | 2–3 | 1–2 | 1–2 | 7 | 280 | 210 | 175 | 140 |
| 4 | 2–3 | 1–2 | 2–3 | 2–3 | 8 | 320 | 240 | 200 | 160 |
| 5 | 2–3 | 1–2 | 2–3 | 1–2 | 9 | 360 | 270 | 225 | 180 |
| 6 | 2–3 | 1–2 | 1–2 | 2–3 | 10 | 400 | 300 | 250 | 200 |
| 7 | 2–3 | 1–2 | 1–2 | 1–2 | 11 | 440 | 330 | 275 | 220 |
| 8 | 1–2 | 2–3 | 2–3 | 2–3 | 12 | 480 | 360 | 300 | 240 |
| 9 | 1–2 | 2–3 | 2–3 | 1–2 | 13 | 520 | 390 | 325 | 260 |
| A | 1–2 | 2–3 | 1–2 | 2–3 | 14 | 560 | 420 | 350 | 280 |
| B | 1–2 | 2–3 | 1–2 | 1–2 | 15 | 600 | 450 | 375 | 300 |
| C | 1–2 | 1–2 | 2–3 | 2–3 | 16 | 640 | 480 | 400 | 320 |
| D | 1–2 | 1–2 | 2–3 | 1–2 | 17 | 680 | 510 | 425 | 340 |
| E | 1–2 | 1–2 | 1–2 | 2–3 | 18 | 720 | 540 | 450 | 360 |
| F | 1–2 | 1–2 | 1–2 | 1–2 | 19 | 760 | 570 | 475 | 380 |

- **JPR2 and JPR3 look swapped in the chart:** on Douglar's card JPR2 alone (setting 4) takes 12 clocks of recovery, not 8, and setting 7 takes 15, not 11. So JPR2 counts as 8, and JPR3 probably as 4: settings 4-7 would be the chart's 8-B, and 8-B its 4-7. Settings 8-B haven't been timed.
- **Jumpers, the tables:** the clock counts are from a chart on the card; the tables give them at 25 MHz (40 ns per clock), 33 MHz (30 ns), 40 MHz (25 ns) and 50 MHz (20 ns). A 16-bit word takes the cycle plus 5 clocks, a 32-bit read two cycles plus 8, a 32-bit write two plus 6.
- **Jumpers, the timing:** JPC is the read/write strobe's active time, not VL-bus wait states: the card's own list of settings by drive type picks values that come out at nearly the same time on a 33 and a 50 MHz bus (120 ns for its fastest drives: JPC 1 at 33 MHz, 3 at 50 MHz), which is what a timing set to meet the drive's limits looks like. Setting JPC0 alone should change the data-port time by one bus clock, JPC3 alone by eight; Douglar's runs fit the chart at F/F, F/0, 3/3 and 0/0
- **Detection:** none: no chip registers.

### UMC UM85C418F

- **Earliest observed Fab date:** Late 93
- **IDE ports:** 1
- **Fastest mode:** PIO-2
- **Config method:** Jumper
- **Config Jumpers:** JP1/1, JP1/2 and JP1/3, each closed or open. Times are in bus clocks (T); the ns and KB/s columns take T = 30 ns (a 33 MHz VL bus), and the ceiling is one 16-bit word per cycle, before any CPU or driver overhead. IDETEST numbers the settings 0 (slowest) to 7 (fastest), with the cycle time at 33 and 50 MHz, and logs them as "5T/9T (7)" and so on.

| Speed rank | JP1/1 | JP1/2 | JP1/3 | Active (T) | Cycle (T) | Recovery (T) | Active, 33 MHz (ns) | Cycle, 33 MHz (ns) | Ceiling, 33 MHz (KB/s) |
|---|---|---|---|---|---|---|---|---|---|
| 1 (fastest) | Closed | Closed | Open | 5 | 9 | 4 | 150 | 270 | 7407 |
| 2 | Open | Closed | Open | 9 | 13 | 4 | 270 | 390 | 5128 |
| 3 | Closed | Open | Closed | 10 | 14 | 4 | 300 | 420 | 4762 |
| 4 | Open | Open | Closed | 15 | 19 | 4 | 450 | 570 | 3509 |
| 5 | Closed | Open | Open | 10 | 20 | 10 | 300 | 600 | 3333 |
| 6 (default) | Open | Open | Open | 15 | 30 | 15 | 450 | 900 | 2222 |
| 7 (slowest) | Open | Closed | Closed | 18 | 37 | 19 | 540 | 1110 | 1802 |
| 7 (slowest) | Closed | Closed | Closed | 18 | 37 | 19 | 540 | 1110 | 1802 |

- **Jumpers, the pattern:** recovery (cycle − active) is a fixed 4T when exactly one of JP1/2 and JP1/3 is closed. With both open it equals the active time, so the cycle is twice the active time. With both closed the card falls back to 18T / 37T whatever JP1/1 is set to. Closing JP1/1 shortens the active time by 4–5T (9T → 5T, 15T → 10T, 15T → 10T). Rank 1 (5T / 9T) matches the card's "Best speed: AT:5 RT:9", so there RT is the whole cycle, not the recovery time.
- **Measured:** ranks 1, 3 and 6 at 33 MHz. T is the VL-bus clock: a 16-bit word takes the cycle plus 4 clocks, a 32-bit read two cycles plus 6, a 32-bit write two plus 4
- **Notes:** Combo IDE & VGA controller. Stability issues at fastest speeds
- **Timing registers:** register `D1h` through index `108h` / data `109h`, one value for both drives (from the driver; meaning not decoded). Write only.
- **Detection:** none. With the unlock `5Ah` to `108h`, port `109h` returned whatever byte was last on the bus, so the chip doesn't answer reads there; its driver only ever writes. VLBPIO sets only the drive (`DRIVE`)
- **32-bit:** 32-bit reads work, but the card splits each into two 16-bit cycles, so they are no faster

### UMC UM8672F

- **Earliest observed Fab date:** Late 94
- **IDE ports:** 1
- **Fastest mode:** PIO-3
- **Config method:** Software
- **Other names:** UM82C872F
- **Detection:** probe run 7 of 16.
  - **Ports:** index `108h` / data `109h`. `5Ah` to `108h` unlocks them, `A5h` locks them again.
  - **First try:** with interrupts off, unlock, select register `D5h`, read `109h`, select `D5h` again.
  - **Match:** register `D5h` (the chip ID) = `A0h` or `A2h`; then lock.
  - **Second try**, the driver's: unlock, write `D5h` to both `108h` and `109h` 511 times, then read register `D5h` again with the same test.
  - The driver puts long delays between the steps; the probe uses short ones.
- **Timing registers:** through the index/data pair, after the unlock.

| Register | Bits | Meaning |
|---|---|---|
| `D0h`–`D3h` | 7–4 | Primary drive 0, 1, secondary drive 0, 1: active = bits + 3 clocks |
| | 3–0 | Recovery = bits + 4 clocks |
| `D4h` | 3, 2 | Primary, secondary channel on |
| `D5h` | | Chip ID: `A0h` or `A2h` |
| `D6h`, `D7h` | | A nibble per drive (primary, secondary); not decoded |
| `D8h`–`DBh` | | A second timing byte per drive, by bus class; didn't change the data-port speed in Douglar's tests |
| `DCh` | | Two bits per drive; not decoded |
| `DDh` | 7–4 | The jumper position the chip read at reset |

- At reset the chip loads `D0h`–`D3h` from the jumpers: ACT / CYC, in clocks, 15 / 30 (`CBh`), 15 / 19 (`C0h`), 9 / 13 (`60h`) or 18 / 37 (`FFh`), positions 0–3.
- **How VLBPIO sets it:** both drives the same, from Linux's umc8672 table.
  - Level 0 is speed 0. Levels 1–4 take the fastest speed whose clocks (active = high nibble + 3, recovery = low nibble + 4, which the measured times fit) cover the PIO mode at the bus clock: speeds 5, 10, 11, 11 at 33 MHz. Level 5 is speed 11 with the `DCh` field as the vendor's driver has it.
  - The table's byte to `D0h`, `D1h`, `D8h` and `D9h`; its nibble to both halves of `D6h`; its field to `DCh`'s low bits.
  - Then `A5h` locks the chip. No prefetch or posted-write bit.

| Speed | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `D0h` byte | `FFh` | `CBh` | `C0h` | `58h` | `36h` | `33h` | `23h` | `22h` | `21h` | `11h` | `10h` | `00h` |
| `D6h` nibble | `Fh` | `Bh` | `2h` | `2h` | `2h` | `1h` | `1h` | `1h` | `1h` | `1h` | `1h` | `1h` |
| `DCh` field | 3 | 2 | 2 | 2 | 2 | 2 | 2 | 2 | 1 | 1 | 1 | 1 |

### VIA VT82C496G

- **Earliest observed Fab date:** Late 94
- **IDE ports:** 2
- **Fastest mode:** PIO-3
- **IORDY:** Yes
- **Config method:** Software
- **Notes:** The IDE controller is integrated into the VIA VT82C496G (Pluto) chipset. VIA's MIO V2 card pairs a VT82C496G (first channel, `1Fx`) with a Winbond W83757 (second channel, `17x`). Not seen in hardware yet
- **Detection:** probe run 4 of 16.
  - **Ports:** index `A8h` / data `A9h`, with two reads of `E1h` as a delay after each index write.
  - If `A8h` and `A9h` both read `FFh`, nothing is there.
  - **Match:** register `00h` upper nibble `7h` or `9h` (the revision).
  - Register `71h` bit 0 says whether IDE is on. The driver requires it; the probe counts the chip as found either way, with a note.
- **Timing registers:** through the index/data pair (the Award 04/08/97-VT496G BIOS).

| Register | Bits | Meaning |
|---|---|---|
| `00h` | 7–4 | Revision: `7h` or `9h` |
| `71h` | 0 | IDE on |
| | 4 | VLIDE Prefetch ReadBuffer (the BIOS sets it only at 33 MHz or slower) |
| | 5 | Set by the BIOS |
| `73h`, `74h` | 7–4 | Drive 0: active clocks − 1 |
| | 3–0 | Recovery clocks − 1 |
| `78h`, `79h` | | Drive 1, as `73h`, `74h` |

- The format is the VT83C461's. Which of a drive's two registers is read and which write timing isn't known. The BIOS's 33 MHz values: PIO 0 `A8h`, PIO 1–2 `65h`, PIO 3–4 `31h`.
- **How VLBPIO sets it:**
  - Active 1–16 and recovery 1–16 clocks, the same byte to `73h`, `74h`, `78h` and `79h`.
  - `71h` bit 4 set with `/PF:ON`, cleared with `/PF:OFF`; without `/PF` left alone (untried).
  - No posted-write bit known. Not tested on a card.
- **Multiword DMA:** only partly known, from VIAIDE.SYS 4.02. Not tried: no board has been seen.
  - **Switches:** `/DMA_TIME=` and `/SET_DMAM=`, written like `/PIO_TIME=`: up to four values separated by commas, each a number of up to four digits, `Y` (1) or `N` (0); one value per drive, it seems. The parser keeps them in tables of their own (`1EECh` and `1EFCh`) and flags that each was given (`1F06h`, `1F08h`), but the code that reads them hasn't been found. `/PIO_TIME=` is the one traced: a cycle time in ns, used when it is longer than the drive's IDENTIFY cycle (`0BE2h`).
  - **The chip's registers:** every access is index `70h` + n to `A8h`, then data at `A9h` (`3545h` reads, `3550h` writes), so the driver only reaches registers `70h`–`7Fh` that way; `00h`, `71h` and `93h` are read or written directly at the probe. No DMA timing register in that range has been found.
  - **At start-up:** it sets bit 2 of register `93h` (`1B57h`). What that bit does isn't known; it may be a DMA or transfer-mode enable.
  - **Each transfer:** a drive with the DMA flag in the driver's drive table (`2898h` = 1) gets READ DMA (`C8h`) or WRITE DMA (`CAh`) instead of READ/WRITE SECTORS (`2D8Ah`). After the command the driver waits for the interrupt (INT 15h AX=`9000h`, `31D1h`) and reads the status (`3202h`), with no loop on the data port (`2E56h`). So, unlike the Promise and Adaptec chips, the data seems to reach memory by real DMA. How isn't known: the driver writes no fixed 8237 DMA port, so if it programs one it does so through a port number held in a register.
  - **Still to find:** where the DMA timing and mode go on the chip, how the 8237 (or the chipset's own DMA) is set up, and what `SET_DMAM=` chooses.

### VIA VT83C461

- **Earliest observed Fab date:** Mid 94
- **IDE ports:** 2
- **Fastest mode:** PIO-4
- **IORDY:** Yes
- **Config method:** Software
- **Notes:** Has a BIOS / AV140 / AV150 / AV300
- **Detection:** probe run 3 of 16.
  - **Open:** `03h` to `F0B4h` opens the config registers at index `F0B8h` / data `F0BCh`.
  - **Match:** register `07h`, written with `FFh`, reads back `03h`. Its old value is put back.
  - **Close:** `04h` to `F0B4h`.
  - The full 16-bit addresses keep the board's slave PIC copies at `A0h`–`BFh` out of it. The chip decodes 10 bits: the driver itself later uses `B4h`, `B8h` and `BCh`.
  - **Not found with some old drives:** the config ports can stop answering (register `07h` reads `FFh` before and after `FFh` is written, a floating bus) while the chip still runs the data port at its own timing. A Quantum LP240A (PIO 2) and a Seagate ST157A (PIO 0) were found at POST and in DOS. A WDC AC280 (PIO 0) wasn't found at POST, right after the drive reset and before any command, but was in DOS after IDENTIFY. A Seagate ST351A/X (1990, pre-ATA) was never found, though it read at 887 ns per word at 33.3 MHz, the 29 clocks of `CFh`. One explanation that fits: the chip ignores its config ports while the drive asserts a signal such as DASP, which a drive may hold after a reset until its first command. Not confirmed.
- **Timing registers:** through the index/data pair while open.

| Register | Bits | Meaning |
|---|---|---|
| `01h` | 4 | Read ahead (as on the ADI/2) |
| | 5 | Command monitoring |
| `02h` | | A block-mode nibble per drive |
| `03h`, `04h` | 7–4 | Drive 0 read, write: active clocks − 1 |
| | 3–0 | Recovery clocks − 1 |
| `07h` | | Reads `03h` after `FFh` is written (the probe's match) |
| `08h`, `09h` | | Drive 1, as `03h`, `04h` |

- With nothing set (no driver, no BIOS setup): `01h` = `01h`, `02h` = `FFh`, `03h`, `04h`, `08h`, `09h` = `CFh` (active 13, recovery 16 clocks), `0Fh` = `10h`.
- `FFh` is the slowest setting. The driver leaves `01h` = `31h`, the BIOS `01h`.
- **How VLBPIO sets it:**
  - Active 1–16 and recovery 1–16 clocks, the same byte to `03h`, `04h`, `08h` and `09h`.
  - `/PF:ON` sets `01h` bits 4 and 5 (`31h`, as VIA's driver leaves it); `/PF:OFF` clears them, as the BIOS leaves it. Without `/PF` they are left alone.
  - No posted-write bit known.
  - **Secondary channel:** not set: its timing registers aren't known. On the AV150 and AV150F jumpers JP7 and JP8 turn the second channel on and off. On the AV150 tested, both on pins 2-3 turned it on, the reverse of what its manual says (both on 1-2 for on, both on 2-3 for off, the default); the manual says not to use the mixed settings. The AV150 manual also lists jumpers J21 and J22 as "IDE-2 DMA channel" (open: none, the default; 1-2: channel 6; 2-3: channel 7). Traced on the AV150 tested: the middle pins go to the IDE-2 connector's DMARQ and DMACK-, pins 1 to ISA DRQ6 and DACK6, pins 3 to DRQ7 and DACK7, which matches the manual. Whether the rest of the card (its data buffers and strobes) follows DACK isn't known, and no DMA has been tried. VIA's DOS driver for this chip and the AV150's own BIOS are PIO only.

### Winbond W83759AF

- **Earliest observed Fab date:** Early 95
- **IDE ports:** 2
- **Fastest mode:** PIO-3
- **IORDY:** Yes
- **Config method:** Software
- **Notes:** software speed config and "advanced mode". Might support PIO 4; "A" version is software configurable
- **Other names:** DTC 2278E Rev W.
- **Detection:** probe run 14 of 16. A weak test: it writes about 500 ports.
  - **Ports:** bases `4B0h`, `5B0h` … `FFB0h`, then `430h`, `530h` … `FF30h`.
  - **Test:** write `63h`, `62h`, `61h`, `60h` to base in turn.
  - **Match:** one of them reads back at base+0Ch.
  - Then register `87h` (index base+4, data base+8) gives the revision in its low nibble, and register `80h` bit 7 says whether timing is set by software:
    - set: a W83759A;
    - clear: a W83759A strapped into W83759 mode (its ADV pin low), timing from its straps.
  - The plain W83759F has none of these registers and isn't found.
  - With `/V` the probe first reads registers `81h`, `83h` and `85h` at Linux's ports `130h` and `1B0h` (index port+1, data port+2), writing only the index.
- **Timing registers:** index base+4, data base+8 (W83759A data sheet, May 1995). The data sheet puts the config ports at `1B4h`/`1B8h` or `134h`/`138h` (strap IDD0).

| Register | Bits | Meaning |
|---|---|---|
| `80h` | 7 | ADV strap: set = advanced (software) mode |
| `81h` | 7 | Advanced (W83759A) mode: software timing, not the jumpers |
| | 6 | VL-bus over 33 MHz (Linux: 50 MHz); the SP1 strap |
| | 5–4 | MD1/MD0 mode straps |
| | 1–0 | Probably the channels enabled (Linux reads them so; bit 1 the secondary). Writable: the vendor's install utility writes `55h` and `AAh` to `81h` when it looks for the chip. Both set at power-on on Douglar's card (`81h` = `CFh`), and the vendor driver keeps them |
| `83h` | 7–4 | Local control |
| `85h` | 7–4 | Per drive: programmable timing; clear = the EMD strap's PIO 2–4 timing |
| `86h` | | EMD bits per drive |
| `87h` | 3–0 | Revision: `Ah` on the A |
| `88h`, `8Ah`, `8Ch`, `8Eh` | 7–4 | PD0, PD1, SD0, SD1: read active n + 1 clocks (0 = 17, 1 = 3); writes one less |
| | 3–0 | Read recovery n − 1 clocks (0 = 15, 1 = 1); writes one more, the same cycle |
| `89h`, `8Bh`, `8Dh`, `8Fh` | 0 | Use the register timing (else the straps) |
| | 1 | IORDY off |
| | 2 | DMA off |
| | 3 | Prefetch and posted writes off |
| | 5–4 | Data hold |
| | 7–6 | Extra address setup |

- Without register timing the straps give the data sheet's Table 7 (by SP1 and MD1/MD0), or Table 8 when `85h` selects enhanced timing; IDETEST decodes both.
- **How VLBPIO sets it:** the vendor driver's sequence, with VLBPIO's timing byte.
  - `81h` = (`81h` AND `73h`) OR `0Ch`, and bit 6 cleared on a bus of 34 MHz or slower (Douglar's board strap sets it at 33 MHz).
  - `83h` OR= `F2h`; `85h` = `FDh`; `86h` = `80h`.
  - Active 2–17 and recovery 2–15 clocks: the byte to `88h` and `8Ah`, and `0Dh` to `89h` and `8Bh` (register timing, IORDY on, DMA off, prefetch and posted writes off).
  - `/PF:ON` or `/PW:ON` writes `05h` instead (bit 3 clear: both on); one bit covers both, and `/PF` wins if they disagree.
  - Then `81h` OR= `8Ch`: software timing.
  - **Secondary channel (`/P:2`):** the same init, then the byte and the control value to `8Ch`/`8Dh` and `8Eh`/`8Fh` (SD0, SD1) instead of `88h`-`8Bh`. Only when `81h` bit 1 is set, probably the secondary-on bit (set at power-on on Douglar's card, never changed by the vendor's tools). The control value has IORDY off (`0Fh`, or `07h` with prefetch on) unless `/IORDY:ON` is given, since IORDY on there hung the PC on Douglar's card. `/IORDY:OFF` turns it off on the primary too. `/P:2` itself not yet run on the card.
  - Writing `88h`/`8Ah` alone changes nothing on Douglar's W83759AF.
  - `8Ch`-`8Fh` read `00h` on Douglar's W83759AF when nothing has written them: the secondary drives on the straps, with prefetch and posted writes on and IORDY on.
  - **The second connector on Douglar's card:** with the secondary's IORDY on (`8Dh`/`8Fh` bit 1 clear, as at power-on), reads from a CF card there (a Transcend TS4GCF, a Swissbit) hung the PC hard, Ctrl-Alt-Del included; with `0Fh` (register timing, IORDY, prefetch and posted writes off) they ran. 32-bit transfers there then lost data bit 4 of each dword's upper word in a raw write and read test, while 16-bit transfers passed and a 32-bit IDENTIFY matched the 16-bit one. Only this one card has been seen; it may be the card alone. The VLB Edition BIOS keeps that channel at `0Fh` (17 + 15 clocks) and 16-bit.
  - Level 5 is 2 + 2 clocks. At 3 + 1 clocks drive 0's register didn't keep its value on Douglar's card.

### Winbond W83759F

- **Earliest observed Fab date:** Early 94
- **IDE ports:** 2
- **Fastest mode:** PIO-2
- **Config method:** Jumper
- **Config Jumpers:** JP4 (an upright 2-pin jumper, away from JP1) closed for IOCHRDY. JP1-3, JP1-4 and JP1-5 are three upright 3-pin jumpers in a row. JP1-3 is the bus speed (the SP1 strap): pins 1&2 for 50 MHz, 2&3 for 33 MHz. JP1-4 and JP1-5 are the cycle time. IDETEST and HardTime ask for JP4 (0: IORDY on, 1: off), then for the row: 0-3 with JP1-3 at 33 MHz, 4-7 at 50 MHz, each from 600 ns down to 240 ns.

| Cycle (label) | JP1-4 | JP1-5 | JP1-3 on 33 MHz | JP1-3 on 50 MHz |
|---|---|---|---|---|
| 600 ns (slowest) | 1&2 | 1&2 | 22 clk * | 31 clk |
| 500 ns | 2&3 | 1&2 | 19 clk * | 27 clk * |
| 400 ns | 1&2 | 2&3 | 13 clk * | 19 clk * |
| 240 ns (fastest) | 2&3 | 2&3 | 9 clk | 13 clk |

- **Timing per setting:** cycles in VL-bus clocks, from the W83759A data sheet's table for the plain W83759. The three without a * are confirmed on a card at 33 MHz: a 16-bit read takes 12 clocks (9), 18 (13) and 33 (31), a 32-bit read 21, 31 and 64. JP1-3 works as labelled: its 33 MHz position is the faster one.
- **Notes:** Linux pata_legacy (5.10; current mainline no longer has the VL-bus chip code) lists the plain W83759 with the jumper-only chips (GoldStar, PIC, UM82C871F, PDC20230B)
- **Detection:** none.
  - No config registers: on Douglar's card nothing answers at any Winbond port, nor at Linux's ports `130h`/`1B0h`. No software interface found.
  - A W83759A with its ADV pin strapped low runs in W83759 mode but still answers; IDETEST calls that one "W83759A (W83759 mode)" and reads its straps.
  - For a real W83759F, IDETEST's Bus Latency section guesses the setting from the data-port time.
- **Datasheet (W83759A, May 1995, "W83759 mode"):** the plain W83759 takes its timing from the MD1/MD0 straps only: 600, 500, 400 or 240 ns cycles (PIO 0, 0+, 1, 2), with the SP1 strap for buses over 33 MHz. Mode 2 with SP1 off is 9 clocks

## Licence

Written in 2026 by Douglar. To the extent possible under law, the author
has dedicated all copyright and related rights in this document to the
public domain worldwide, under CC0 1.0
(https://creativecommons.org/publicdomain/zero/1.0/). It is distributed
without any warranty.
