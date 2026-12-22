# Software-adjustable timing and PIO-mode equivalents

## Method: fractional PIO

A timing setting is converted to a 16-bit data cycle time in ns
(active + recovery), then placed on the ATA PIO cycle-time scale:

| PIO mode | 0 | 1 | 2 | 3 | 4 |
|---|---|---|---|---|---|
| Min. cycle time (ns) | 600 | 383 | 240 | 180 | 120 |

Between two modes the position is linear in cycle time:

    PIO = m + (t[m] - t) / (t[m] - t[m+1])     where t[m] >= t >= t[m+1]

For example, 315 ns lies between mode 1 (383) and mode 2 (240):
1 + 68/143 = **PIO 1.5**. Above 600 ns is "<0"; below 120 ns is ">4".

A cross-check: the Winbond doc labels speed 1 = mode 0, 6 = mode 1,
11 = mode 2 and 13 = mode 3. The formula gives 0.0, 0.97, 2.0 and 3.0.
Speed 6 is 390 ns, 7 ns slower than PIO 1's 383 ns limit, so Winbond
rounds it up to mode 1. This document doesn't.

Cycle time alone decides the number here. Real compliance also needs the
active pulse width and, for mode 3+, IORDY.

## Settings by PIO mode

One row per chip. A setting goes in the **PIO *n*** column if its cycle
time meets mode *n* but not mode *n*+1. The number in brackets is its
fractional PIO value. Settings slower than PIO 0 are listed under the
table. "?" means the chip has settings there but their timing isn't
decoded yet.

| Chip (setting) | PIO 0 (384–600 ns) | PIO 1 (241–383 ns) | PIO 2 (181–240 ns) | PIO 3 (121–180 ns) | PIO 4 (≤120 ns) |
|---|---|---|---|---|---|
| **Winbond W83759(A)F**, speed n, 33 MHz | 1 (0.0), 2 (0.3), 3 (0.6), 4 (0.7), 5 (0.8), 6 (0.97) | 7 (1.2), 8 (1.4), 9 (1.6), 10 (1.8) | 11 (2.0), 12 (2.5) | 13 (3.0) | — |
| **QDI QD6500 / QD6580**, driver drive classes | unknown (0.0), slow (0.4), medium1 (0.7) | medium2 (1.1), fast (1.5) | — | — | — |
| **QDI QD6500**, register, active+recovery clocks, ≤33 MHz bus (30 ns, ID3=1) | 13 (0.97), 14 (0.8), 15 (0.7), 16 (0.6), 17 (0.4), 18 (0.3), 19 (0.1), 20 (0.0) | 9 (1.8), 10 (1.6), 11 (1.4), 12 (1.2) | 7 (2.5), 8 (2.0) | 5 (3.5), 6 (3.0) | 2–4 (4.0); vendor rates the chip mode 3 max |
| **QDI QD6500**, register, active+recovery clocks, 40 MHz bus (25 ns, ID3=0) | 16 (0.9), 17 (0.8), 18 (0.7), 19 (0.6), 20 (0.5), 21 (0.3), 22 (0.2), 23 (0.1), 24 (0.0) | 10 (1.9), 11 (1.8), 12 (1.6), 13 (1.4), 14 (1.2), 15 (1.1) | 8 (2.7), 9 (2.2) | 5 (3.9), 6 (3.5), 7 (3.1) | 4 (4.0) |
| **QDI QD6580** | as QD6500 | as QD6500 | as QD6500 | as QD6500 | as QD6500; driver adds mode-4 drive support |
| **Holtek HT-6560B**, `/Dn=rt,at`, rt+at clocks, 33 MHz assumed | 13 (0.97), 14 (0.8), 15 (0.7), 16 (0.6), 17 (0.4), 18 (0.3), 19 (0.1), 20 (0.0) | 9 (1.8), 10 (1.6), 11 (1.4), 12 (1.2) | 7 (2.5), 8 (2.0) | 5 (3.5), 6 (3.0) | 4 = `2,2` (4.0) |
| **OPTi PIDE**, SETUPVIC read pulse + recovery ns, 33 MHz | `165 435` (0.0) | `125 258` (1.0) | `100 140` (2.0) | `80 100` (3.0) | none documented; ns values are free-form |
| **Promise 20630**, PIO level (ns from the driver's own IDENTIFY mapping) | 1 (0.0), 2 (0.41), 3 (0.55), 4 (0.97) | 5 (1.58), 6 (1.79) | 7 (2.0) | 8 (3.0); `A` = IORDY | — |
| **Promise 20230-C / 20630**, config-mode `1F3h` speed, 33 MHz (Soucek; as cycles 630, 600, 510, 480, 390, 360, 270, 240 ns = 21, 20, 17, 16, 13, 12, 9, 8 clocks for speeds 0–7; Douglar's 230C-CF4 run measured 21 and 13 clocks at speeds 0 and 4) | 1 (0.0), 2 (0.41), 3 (0.55), 4 (0.97) | 5 (1.16), 6 (1.79) | 7 (2.0) | — | — |
| **Promise 20230-C / 20630**, `1F3h` speed, 50 MHz | 1 (0.18), 2 (0.37), 3 (0.46), 4 (0.92) | 5 (1.02), 6 (1.58) | 7 (2.0) | — | — |
| **CMD PCI-0640**, `/O<port><drive><mode>` with `/A<MHz>` | `/Opd0` | `/Opd1` | `/Opd2` | `/Opd3` | `/Opd4` (mode 5 rejected by code) |
| **ATronics 2015PL**, `/T:MHz` table + `/Dx:Pn` | ? (bus-clock table) | ? | ? | `/Dx:P3` | `/Dx:P4` |
| **UMC UM8672**, `/D<n:m>` speed 0–11 | ? | ? | ? | ? (speed 10 = "proper speed" for EIDE) | ? |
| **SiS VL-IDE (S134X)**, wait states 1–7 | ? (7 = default) | ? | ? | ? | ? (1 = fastest) |
| **SiS 83C611**, wait states 0–7 | ? (7 = slowest) | ? | ? | ? | ? (0 = fastest) |
| **Dataworld ADD2**, `S/ R/ W/` bytes | ? | ? | ? | ? | ? |
| **VIA VT82C496G**, `PIO_TIME=` | ? | ? | ? | ? | ? |
| **Adaptec AIC-25VL01/25PC10**, `ctime=ra,rr` (ns, from the driver's own mode table) | `ctime=320,320` | `ctime=300,270` | `ctime=210,150` | `ctime=80,100` | `ctime=70,50` (PIO 5 = `60,40`) |
| **Lion3+**, mode | mode 0 | mode 1 | mode 2 | mode 3 | ? |
| **DTC DOSEIDE** (any of its chips), `P:` mode | P:0 | P:1 | P:2 | P:3 (IORDY) | ? |

Slower than PIO 0 (not listed above):

- Winbond speed 0 (630 ns).
- Promise level 0 (slower than 600 ns), and config-mode speed 0 (630 ns at 33 MHz, 620 ns at 50 MHz).
- QD6500 21–24 clocks at 30 ns, and 25–26 clocks at 25 ns.
- Holtek rt+at 21–31, which includes the doc's default `15,15` (900 ns).

Per-clock values assume the stated bus clock. On a different clock,
re-bucket with cycle = clocks × clock period.

## How each driver writes the timing (from the code)

One row per chip. "Access path" is how the driver reaches the chip's
timing registers; "Timing registers / values" is what it writes there.
Addresses are load-image offsets in each target's raw listing. Register
names in *italics* come from the public chip documentation, not from these
drivers.

| Chip | Software-set? | Access path | Timing registers / values | Where |
|---|---|---|---|---|
| ATronics 2015PL (DTC boards put a "DTC 803" sticker on it: VL 2278S/D/D Plus/E/B and PCI 2130D) | Yes | VLB: index port `E0h`, data port `E4h`, or the alternate pair `B0h`/`B4h` (2015PL.SYS tries `E0h` first, then `B0h`, at `35BCh`–`3612h`; port variables at `0AA7h`/`0AA9h`), a read of `3F6h` between every access. PCI: config space through the PCI BIOS (INT 1Ah B10xh) | One register per drive. Value comes from the bus-clock table selected by `/T:` and the drive's mode (`/Dx:P3`/`P4`) | `2300h`, `2387h` |
| Dataworld ADD2 | Yes | Base `100h`–`1C0h` from the probe. Each access is `out base,85h` (unlock), `out base+1,index`, then data through base+1 | Config registers `80h`–`87h`. Per-drive values come from the CONFIG.SYS `S/ R/ W/` bytes. Init ends by writing `87h`←00h and `80h`←FFh | `0295h`, `1523h` |
| CMD PCI-0640 | Yes | Function pointers `[96h]` (write) and `[94h]` (read). VLB: index at base+8, data at base+0Ch (base `170h`/`70h`). PCI: BIOS config access | Writes registers `51h` (*CNTRL*), `52h` (*CMDTIM*), `57h`/`58h` (*ARTTIM23*/*DRWTIM23*) as immediates. The per-drive `53h`–`56h` (*ARTTIM*/*DRWTIM 0/1*) are computed: clock counts derived from the `/A<MHz>` bus speed and the drive's PIO timing | `40BEh`, `4173h`, `2981h`/`29C6h` |
| DTC DOSEIDE: DTC 803 = ATronics 2015PL at `B0h` (2278S/D) | Yes | Index `B0h`, data `B4h`. DOSEIDE only tries this pair, not `E0h`/`E4h` | Registers `00h`–`03h`, one per drive, init `ACh`/`11h`/`ACh`/`11h`. Register `04h` bit 5 enables the secondary port | `12F6h`, `41AAh` |
| DTC DOSEIDE: DTC 803 = ATronics 2015PL on PCI (2130D) | Yes | PCI config, `107F:2015` (mechanism #1 or #2), chip type `03h` | Timing word to register `40h` (primary) or `44h` (secondary), starting value `11ACh`. Also sets `4Ch` bit 0 and `48h` bit 5 (enables the secondary port). The VL path at `B0h` starts registers `00h`/`01h` at `ACh`/`11h`, the same word, which fits one chip on both buses | `128Ah`, `3C43h`, `3EE1h` |
| DTC DOSEIDE: Winbond W83759(A)F at `5B0h` (2278E Rev W) | Yes | Index `5B4h`, data `5B8h` | Two bytes per drive at `88h`+(4 secondary)+(2 slave) and the next register, init `FFh`/`0Dh`. Also `80h`–`86h` set up at probe time | `12B5h`, `4056h` |
| DTC 805 (DTC 2278VL) | **No** | None. DOSEIDE has no probe or register access for it | DOSEIDE.TXT: the transfer rate "can only be set with jumpers W1-W5"; the driver only shows the drive's own reported rate as a guide for setting the jumpers | – |
| Appian ADI/2 = Adaptec AIC-25VL01 = Cirrus CL-PD7220; AIC-25PC10 | Yes | VLB: three ports per chip, kept at `[423Ah]` (ID, base), `[4236h]` (index, base+4) and `[4238h]` (data, base+8); base `0B4h`, `034h` or `0AD4h`. Each access writes the chip's ID to the ID port first, then index, then data (byte on the 25VL01, word on the 25PC10) (`3DD1h`). PCI 25PC10 (Appian `1097:0038`): config mechanism #2 | Register 3/4 = drive 0 read/write timing and 8/9 = drive 1, each active clocks in bits 7–4 and recovery clocks in bits 3–0. 7/12 = address setup clocks (bits 1–0). Register 1 = configuration, 2 = 8-bit data timing, 5/6 and 10/11 = read-ahead, 13 = revision, 15 = mode. Values come from `ctime=`/`dtime=`. See [notes/adi2-registers.md](../sources/adaptec-flexidrv-2.14/notes/adi2-registers.md) | `3A19h`, `3B07h`, `3DD1h` |
| GoldStar | **No** | Standard IDE task file only (writes to `1F1h`–`1F7h` are ordinary commands) | None. No chip timing register is ever written | `0330h` |
| Holtek HT-6560B | Yes | Four reads of `3E6h`, then `out 3E6h` ← config byte (table at `28Ah`, default `3Ch`), then `out 1F6h` (base+6) ← timing byte (table at `28Eh`, default `EFh`), then `in 1F7h`. Linux `pata_legacy.c` (v5.15) does the same: timing byte = (recovery << 4) OR active, written to base+6; `3E6h` bits 5 and 2 are the FIFO enables | Per-drive timing bytes from `/Dn=rt,at`. Config values `00h`, `08h`, `0Ch`, `3Dh`, `A0h`, `B0h` | `01B0h`, `2F54h`, `245Eh` |
| Holtek HT-6560A | Yes | As the HT-6560B (HTIDE 1.80 is the same code base): four reads of `3E6h`, config byte to `3E6h` (table at `28Ah`: `05h`, `05h`, `04h`, `04h`; `06h` when switching to the secondary channel; `07h` after detection), then the timing byte (recovery << 4 OR active, default `FFh`) to base+6 | Per-drive timing bytes from `/Dn=rt,at`: the code accepts recovery 4–17 and active 3–15 (the readme says 4–15 and 2–15) | `01B0h`, `2F54h` |
| Lion3+ | Yes | Config window: enter with reads of `1F3h`, `1F2h`, `3F6h`×2, `1F2h`×2 (CLI). Index `1F0h`, data `1F1h`. Leave with a read of `1F5h` (STI) | Register 0 = drive 0 timing, register 1 = drive 1 timing, from a table at `152Ch` indexed by bus class (0–4, measured at `10F5h` by timing writes) × 4 + mode (0–3). In each byte the high nibble is 16 − active clocks and the low nibble 16 − recovery clocks: mode 3 on the fastest class is `CEh` = 4 + 2 clocks, mode 0 is `33h` = 13 + 13. Registers 2 and 3 get the mode-0 byte for the bus class (`1559h`), register 4 two bits per drive (`1540h`), register 5 a per-class value `7xh` (`1554h`; its top bits `011` are the ID the probe checks), register 6 = `60h`, register 7 = `00h` | `1135h`–`11B9h`, `1241h`–`1266h` |
| OPTi PIDE | Yes | Config mode on the IDE ports: two word reads of `1F1h`, `1F2h`←03h to enter, `1F2h`←83h to leave | Timing written to the remapped task-file registers while in config mode (e.g. through `1F6h`); values from the `-m`/SETUPVIC parameters | `07FFh`, `040Dh`, `042Bh` |
| Promise 20630 | Yes | Config-mode `1F3h` and `1F4h`; private index/data pair: index `1F8h`, data `1F9h` | PIO: the `1F3h` speed, and for PIO level 8 speed 7 plus `1F4h` bit 6 (drive 0) / bit 7 (drive 1), written in config mode after `1F3h` (`34D5h`). DMA: two registers per drive: index = drive×2 gets the low byte and drive×2+1 the high byte of a 16-bit timing word. The word comes from one of four 9-entry tables (`2A8Eh`, `2AA0h`, `2AB2h`, `2AC4h`), chosen by a bus-speed class the driver measures with the PIT, and indexed by the DMA level (`[1FCCh]`/`[1FCDh]`). They are loaded only for a drive run in DMA (`2D13h` → `3B82h`). For DMA it first sets the drive with SET FEATURES (`21h` = multiword DMA mode 1, levels 7–8 only). See [notes/dma-and-levels.md](../sources/promise-vg4-3.3/notes/dma-and-levels.md) | `3B82h`–`3BDCh`, `3C20h` |
| QDI QD6500 | Yes | Direct port, no index: base `30h` or `B0h` (from config register bit 1) | One timing byte, active time in bits 0–2 and recovery time in bits 4–7 (qd6500i.txt). Default `19h`; per-drive value computed from the drive table's ns pair and the bus clock | `1AD8h`–`1B43h` |
| QDI QD6580 | Yes | As QD6500, base `30h`/`B0h` | Writes `15h`, `4Fh`, `00h` and computed bytes; adds secondary-channel timing (`/T1`/`/T2`) | `1FEAh`, `2023h`–`2069h` |
| SiS VL-IDE (S134XM1 / S134XD1) | Yes | Unlock on the IDE port: (CLI) read `1F3h`, read `1F2h` four times (routine at `110Fh`), then write `1F2h` | Wait state *n* (1–7) is written as `F0h + (n−1)` to `1F2h` | `09DDh`, `0A89h`–`0AFBh` |
| SiS 83C611 | Yes | Same `1F2h` unlock as S134X (VL-bus). The driver also reads PCI ID `1039:0601`, but it only sets a flag at `[50Eh]` that is never read | `1F2h` gets `F3h` (probe), `B5h`, and computed wait-state values for both channels | `0C27h`–`0C6Bh` |
| UMC UM82C871 | **No** | Standard IDE task file only | None. The F5 setup only turns multi-sector mode on or off | `05E8h`, `0700h` |
| UMC UM82C418 | Jumpers by default; the driver can override | Config index `108h`, data `109h`. Unlock `108h`←5Ah, lock `108h`←A5h | One register, `D1h`, for both drives. The driver compares each drive's IDENTIFY model with a list of 28 drives (Conner, Maxtor, WD, Quantum, Seagate; table at `0BEFh`). A matched drive gets a byte from one of two tables (`1051h` or `106Dh`, chosen by a PIT-timed CPU speed test). The values are `33h`/`34h` from the first table and `64h`–`66h` from the second. For two drives it takes the larger value of each nibble. If any drive is unknown, it writes nothing and the jumpers stay in effect | `1214h`, `129Eh`–`12E3h` |
| UMC UM8672 | Yes | As UM82C418 (`108h`/`109h`, unlock `5Ah`, lock `A5h`) | Timing registers `D0h`–`DDh` (init writes `CBh`, the slowest, to `D0h`/`D8h`/`D1h`…, then per-drive values from `/D<n:m>`). `C0h`/`C1h` are super-I/O registers | `42CFh`–`43E8h`, `5463h` |
| VIA VT83C461 | Yes | Index `B8h`, data `BCh`, opened with `03h` to `B4h` and closed with `04h` (DOS driver V1.5, `0B34h`/`0B4Dh`); `out E1h` as delay | INIT: `01h` = `31h`, `03h` = `FFh`, `08h` = `FFh`, then `01h` = `01h` | `0B34h`–`0B65h`, `1305h` |
| VIA VT82C496G (Pluto chipset IDE), VIAIDE.SYS 4.02 | Yes | Index `A8h`, data `A9h`, two reads of `E1h` as a delay after each index write | `00h` = ID, `71h` bit 0 = IDE enable, `93h` = timing/mode (read-modify-write, `or al,04h`). Further registers through computed indexes from `PIO_TIME=`/`DMA_TIME=` | `1B31h`–`1B67h`, `3547h` |
| Winbond W83759(A)F | Yes | Base port variable `[298h]` (found by the probe in CHIP-ID.md; DOSEIDE uses the same chip at base `5B0h`): index at base+4, data at base+8 (e.g. `out base+4,81h`, `in base+8`). The bus clock is measured first with the PC timer (PIT channel 2) | Per-drive values built in `CL`/`CH` (e.g. `8Ch`/`0Dh`) from the speed 0–13 stored by INSTALL | `212Ch`, `22A0h`. Linux `pata_legacy.c` (v5.15) drives the W83759A at base `130h` or `1B0h` with index base+1, data base+2: register `81h` bit 7 = leave jumper mode, bit 6 = 50 MHz bus; `83h`/`85h` high nibble = software timing; timing at `88h` + 4×channel + 2×drive. That register formula matches DOSEIDE's `5B0h` path exactly |
| SiS 85C407 = Micronics MIC491 (onboard, GJX30G board) | Yes, by the **system BIOS** (no DOS driver) | `out 9Ch,7Fh` opens a setup window, the BIOS writes ports `102h`–`106h`, then `out 9Ch,FFh` closes it. See [micronics-gjx30g-bios-1993-09-24](../sources/micronics-gjx30g-bios-1993-09-24/) | `104h` = IDE speed from Setup: `63h` Fast, `67h` Medium, `69h` Normal (CMOS `34h` bits 2–3). `102h` bit 0 turns the IDE on | BIOS `E0ACh`–`E283h` |

## Cross-check against Linux pata_legacy

Linux `drivers/ata/pata_legacy.c` up to the 5.x/6.x series had chip-specific code. The current master branch doesn't. Version v5.15 was compared with the findings above, summarised in our own words:

| Chip | Linux v5.15 | Agrees with the DOS code? |
|---|---|---|
| Promise 20230-B/-C, 20630 | Unlock (`1F2h` bit 7 clear) = C or 20630; otherwise `55h` in `1F2h` cleared by reads = B. `1F3h` 3-bit speed per drive; `1F2h` bit 0 set before `in 1F5h` | Yes (PROMISE.SYS `0AD4h`, `2D3Bh`) |
| QDI QD6500/6580 | Base `30h`/`B0h`; base+1 upper nibble `C0h` = 6500, `A0h`/`50h` = 6580; bit 3 = disabled, bit 0 = channel; timing byte = (recovery << 4) OR active OR `08h` | Yes (QD6500.SYS `1AACh`, qd6580.sys `1FB2h`) |
| Holtek HT6560A/B | Four reads of `3E6h`, timing byte to base+6, read status. 6560A: active 2–15, recovery 4–17 (data book: `0000` = 16, `0001` = 17); 6560B: active 2–15, recovery 2–16 | Yes, after fixing our note: the timing goes to `1F6h`, not `3E6h` |
| OPTi 82C611A | `1F1h` read twice (16-bit), `1F2h`←`03h` (ID register: VICID 3, config enabled), then: timing register A or B picked with `1F6h` bit 0, read timing `1F0h`, write timing `1F1h`, high nibble = command pulse − 1, low nibble = recovery − 2 clocks; `1F3h` bits 2/3/7 = which drive uses A, B or the strap timing; `1F6h` bits 5–4 = address setup − 1, 3–1 = DRDY delay − 2, 6 = prefetch; `1F2h`←`83h` to leave. Source: OPTi 82C611A Data Book 1.0 (1995), not kept here | Yes (optivic.sys `07DBh`) |
| Winbond W83759A | Base `130h`/`1B0h`, index base+1, data base+2; registers `81h`/`83h`/`85h`; timing at `88h` + 4×channel + 2×drive | Register numbers match DOSEIDE `5B0h`; port layout differs from WBIDE (base+4/base+8) |

## Timing tables in the drivers

These are the raw tables. Where the bit meanings aren't known, the values are given as stored and not converted to ns.

### Which chips share a timing table or format

| Group | What is shared | Evidence |
|---|---|---|
| Promise PDC20230-B, 20230-C, 20630 | One driver (PROMISE.SYS 3.3), the same four tables and the same code for all three chips | No branch on chip type; Douglar confirms the driver supports all three |
| UMC UM8672 and Linux `umc8672.c` | The same speed values: Linux's `speedtab` is UM8672.SYS's table for chip ID `A0h` on the slowest bus, at 10 of 12 speeds | Below; the Linux comments say UMC supplied the values |
| UMC UM8672 and UM82C418 | Probably the same timing-byte format (two 4-bit clock counts): the UM82C418's register `D1h` values `33h`, `34h`, `64h`–`66h` sit in the same range as the UM8672's `33h`–`36h` and `58h`. | Not proven: same vendor, same `108h`/`109h` access |
| ATronics 2015PL / DTC 803 (2015PL.SYS, DOSEIDE.SYS, Linux `dtc2278.c`) | The same two registers per drive (`00h`/`01h` primary, `02h`/`03h` secondary), with bit 5 of the first always set and bit 7 marking IORDY. The values differ: 2015PL.SYS uses per-clock tables, DOSEIDE starts at `ACh`/`11h`, and Linux writes `A0h`/`C3h` for PIO 3 and up. | Below |
| Winbond W83759(A)F (WBIDE.EXE, DOSEIDE.SYS, Linux) | The same registers (`88h` + 4×channel + 2×drive and the next one). DOSEIDE writes the fixed values `FFh`/`0Dh`; WBIDE uses its speed 0–13 table; Linux computes active/recovery clocks | The register formula matches in all three |
| Holtek HT6560B (HTIDE.SYS and Linux) | The same byte format: (recovery << 4) OR active, written to `1F6h` after four reads of `3E6h` | Linux `ht6560b` code and HTIDE `01B0h` |
| QDI QD6500/6580 (QD6500.SYS, qd6580.sys and Linux) | The same byte format: (recovery << 4) OR active OR `08h` (Linux) | QD6500.SYS's class table holds ns pairs; Linux computes clocks |

### UMC UM8672 (UM8672.SYS 2.1)

The chip ID comes from register `D5h`: `A0h` (the value Linux checks for) or `A2h`, presumably a later revision. A bus-speed class is measured at start-up (`[2213h]`): 0 below about 27, 1 below about 36, 2 above. The thresholds are `1Bh` and `24h` in the driver's own units. Each table has 12 four-byte entries, one per speed 0–11:

| Chip ID | Bus class | Table |
|---|---|---|
| `A0h` | 0 / 1 / 2 | `1AE5h` / `1B15h` / `1B45h` |
| `A2h` | 0 / 1 / 2 | `1B85h` / `1BB5h` / `1BE5h` |

Each entry has four bytes:

| Byte | Meaning |
|---|---|
| b0 | Timing byte for registers `D0h`–`D3h` (Linux `speedtab[2]`) |
| b1 | 4-bit value packed into `D6h`/`D7h` (Linux `speedtab[0]`) |
| b2 | Second timing byte (Linux writes `speedtab[2]` here too) |
| b3 | 2-bit field packed into `DCh` (close to Linux `speedtab[1]`) |

Chip `A0h`, bus class 0 (`1AE5h`), compared with Linux:

| Speed | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| b0 | FF | CB | C0 | 58 | 36 | 33 | 23 | **60** | 21 | 11 | 10 | 00 |
| Linux `speedtab[2]` | FF | CB | C0 | 58 | 36 | 33 | 23 | **22** | 21 | 11 | 10 | 00 |
| b1 | 0F | 0B | **00** | 02 | 02 | 01 | 01 | **00** | 01 | 01 | 01 | 01 |
| Linux `speedtab[0]` | 0F | 0B | **02** | 02 | 02 | 01 | 01 | **01** | 01 | 01 | 01 | 01 |

How the tables vary:
- **Bus class:** only b2 changes. On chip `A0h` it is `A3h` / `C3h` / `C5h` at speeds 3–6 and `53h` / `64h` / `75h` at speeds 8–11, for bus classes 0 / 1 / 2. It rises with the bus speed, as a clock count would.
- **Chip `A2h`:** its tables use larger values (for example `DCh` at speed 1 and `69h` at speed 3), so the later chip seems to need more clocks.
- **Speed 7:** it is `60 00 60 00` in every `A0h` table and `71 01 71 00` in every `A2h` table. That breaks the steady progression, so speed 7 may be a special setting.
- **Linux's PIO mapping:** `{PIO 0..4} → speed {0, 3, 7, 10, 11}`, which its own comments call rough guesses. The UMC README calls speed 10 the "proper speed" for Enhanced IDE drives.

**Jumpers.** Some UM8672F cards have jumpers for the timing, others solder bridges. The chip reads them at reset, loads the matching timing into its registers, and shows the position in register `DDh` bits 4-5. UM8672.SYS reads the same bits (`4A86h`) and, for a drive with no `/D` speed that isn't in its drive list and isn't an Enhanced IDE drive, writes the matching entry of a four-entry table, `1B75h` (flags `[220Fh]`, `[2211h]`, `[2210h]` clear for that drive, `44E5h`, `4ED7h`), and says "using the jumper setting speed". That table's four entries are the first three of the speed table and speed 7, and they match Douglar's list of the jumper settings (ACT / CYC) exactly, with active = high nibble + 3 and cycle = active + low nibble + 4:

| `DDh` bits 4-5 | Driver index | Timing byte (`D0h`-`D3h`, `D8h`-`DBh`) | `D6h`/`D7h` nibble | `DCh` field | ACT / CYC from the byte | Douglar's list | Same as speed |
|---|---|---|---|---|---|---|---|
| 3 | 0 | `FFh` | F | 3 | 18 / 37 | 18 / 37 | 0 |
| 0 | 1 | `CBh` | B | 2 | 15 / 30 | 15 / 30 | 1 |
| 1 | 2 | `C0h` | 0 | 1 | 15 / 19 | 15 / 19 | 2 |
| 2 | 3 | `60h` | 0 | 0 | 9 / 13 | 9 / 13 (hasn't worked for Douglar) | 7 |

The units aren't stated; clocks, presumably of the bus clock. The register values after boot, without UM8672.SYS, are the table's entries:
- U672-CF4: `DDh` = `07h`, timing `CBh`, `D6h` `BBh`, `DCh` `AAh` (15 / 30). IDETEST: 16-bit data port 1100 ns per word, raw read 1,949 KB/s.
- U672-00, -01, -10, -11 (the jumpers changed between them weren't the timing jumpers, which stayed at 15 / 19): all `DDh` = `17h`, timing `C0h`, `D6h` `00h`, `DCh` `55h` (15 / 19). 773 ns per word, 2,937 KB/s in all four.
- U672JCF4: `DDh` = `27h`, timing `60h`, `D6h` `00h`, `DCh` `00h` (9 / 13). Also 773 ns per word and 2,937 KB/s: no faster than 15 / 19.
- U672SLOW, three boots with the timing jumpers moved: `DDh` = `37h`, timing `FFh`, `D6h` `FFh`, `DCh` `FFh` (18 / 37); `DDh` = `07h`, `CBh` (15 / 30); `DDh` = `27h`, `60h` (9 / 13). All four positions now seen, each with the table's byte. The drive didn't answer IDENTIFY on any of these boots, so there are no speeds.
- U672RCF4, with UM8672.SYS loaded (it needed a Trident card: with the Mach32 the screen went black when the driver loaded): `DDh` = `0Ch` (position 15 / 30); drive 0 got speed 10 as an Enhanced IDE drive (`10h`, `D8h` = `75h`, the bus class 2 value), drive 1 the jumper entry `CBh`. 471 ns per word, 5,500 KB/s.

At 30 ns per clock, the cycle counts plus about 200 ns fit the 16-bit times at `FFh` (37 clocks, 1310 ns), `CBh` (30, 1100 ns) and `C0h` (19, 773 ns), but not `60h` (13 clocks; measured as `C0h`), so something else limits that one, perhaps the `D6h` nibble 0 the two share. Once VLBPIO writes the registers, the jumpers no longer matter.

### ATronics 2015PL / DTC 803 (2015PL.SYS 3.27)

**Bus clock:** `/T:25`, `33`, `40`, `50` or `66` sets a byte offset of 0, 2, 4, 6 or 8 (`4C78h`). The default is 6 (50 MHz).

**Three word tables, one per mode,** indexed by that offset. Byte 1 goes to register 1 (or 3); byte 0 OR `20h` goes to register 0 (or 2), plus `80h` with IORDY in PIO 3/4 (`2280h`–`22D2h`).

| Table | Mode | 25 MHz | 33 MHz | 40 MHz | 50 MHz | 66 MHz |
|---|---|---|---|---|---|---|
| `5EDCh` | Default (PIO 0) | 04 / 0C | 07 / 11 | 0D / 1D | 0D / 1D | reads into the next table (bug) |
| `3E33h` | PIO 3 | 00 / 04 | 03 / 08 | 02 / 06 | 03 / 08 | = the PIO 4 table's 25 MHz entry (overlap) |
| `3E3Bh` | PIO 4 | 00 / 04 | 01 / 05 | 01 / 05 | 03 / 07 | reads into code (bug) |

Values are register 0 / register 1. The three tables don't leave room for a 66 MHz entry, so `/T:66` reads past the end of each one, which looks like a driver bug. The register-1 value rises with the bus clock in the default table, so it looks like a clock count, but the field layout isn't known.

**Same chip, other drivers:**
- **DOSEIDE.SYS:** starts both drives at `ACh`/`11h` (`80h` | `20h` | `0Ch`, then `11h`).
- **Linux `dtc2278.c`:** writes `A0h`/`C3h` through `B0h`/`B4h` for PIO 3 and up, and nothing for slower modes.

**Measured (Douglar's 2015-CF4 run, 33 MHz bus, 30 ns clocks):** the 32-bit data-port time was two cycles of (register 1 + 3) clocks plus about 1.2 clocks (36 ns) at every setting tried. The 1.2 clocks are the test's own, the same on every chip. The default table then gives a 600 ns cycle at 25 and at 33 MHz, PIO 0's.

| Registers 0 / 1 | 32-bit, ns per dword | 36 + 2 × (reg 1 + 3) × 30 |
|---|---|---|
| `00` / `00` (after boot, bit 5 clear) | 1840 | — (about 29 clocks per cycle) |
| `27` / `11` (count 17) | 1237 | 1236 |
| `A3` / `08` | 701 | 696 |
| `A1` / `05` | 517 | 516 |
| `A0` / `04` | 458 | 456 |

- Register 1 is the cycle, less 3 clocks.
- Register 0's count (7, 3, 1, 0) didn't change the time on its own. It is part of the cycle, probably the active time.
- Register 0 bit 5, which every driver sets, switches the programmed timing on. With it clear the chip uses a slow default.
- 16-bit data-port reads took 1192 ns at every setting, so only 32-bit reads get faster.

### Promise 20630 (PROMISE.SYS 3.3)

These are the multiword DMA timings: the driver loads them only for a drive it runs in DMA, so PIO doesn't use them. There are four tables, chosen by a bus-speed class measured with the PIT. Each has 9 words, one per DMA level 0–8. The low byte goes to register 2n and the high byte to 2n+1.

| Class | Table | Level 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | `2A8Eh` | 04/09 | 04/08 | 04/07 | 03/06 | 02/05 | 02/05 | 02/04 | 02/04 | 02/04 |
| 2 | `2AA0h` | 05/0B | 05/0A | 05/09 | 04/08 | 03/07 | 03/06 | 03/05 | 02/04 | 02/04 |
| 4 | `2AB2h` | 05/0A | 04/09 | 04/08 | 04/08 | 04/07 | 03/06 | 03/06 | 03/05 | 03/05 |
| 8 | `2AC4h` | 06/0C | 05/0B | 05/0A | 05/09 | 05/08 | 04/07 | 03/06 | 03/05 | 03/05 |

Values are register 2n / 2n+1. Both bytes fall steadily from level 0 to level 8 and are larger for the higher classes, which fits clock counts at a faster bus. The level-to-ns mapping from the driver's IDENTIFY code is in the PIO table above.

### VIA VT82C496G (Award BIOS 04/08/97-VT496G-2A4L6F0IC-00, v4.50PG)

A board BIOS (image `1175j705.bin`, LH5-packed; the offsets below are in its unpacked 128 KB main image, which maps to E000:0000–F000:FFFF). Registers are reached through index `A8h` / data `A9h`, with two reads of `E1h` after each access (read routine `1F601h`, write `1F611h`).

**Timing (`17F8Bh`):** for drive 0 and drive 1 it takes the PIO mode, from Setup's "IDE Primary Master / Slave PIO" (CMOS `37h` bits 0–2 and 4–6: Auto, Mode 0–4) or, on Auto, from the detected drive. It writes one byte to `73h` and `74h` (drive 0) and to `78h` and `79h` (drive 1). The table depends on the bus clock code at `0:04B5h` (from the CPU clock table at `0A0A0h`: `40h` = 33 MHz, `50h` = 40 MHz, `60h` = 50 MHz, `80h` = 66 MHz):

| Bus | Table | PIO 0 | PIO 1 | PIO 2 | PIO 3 | PIO 4 |
|---|---|---|---|---|---|---|
| 33 MHz or slower | `8005h` | `A8h` (20 clk, 600 ns) | `65h` (13, 390) | `65h` | `31h` (6, 180) | `31h` |
| 40 MHz | `8000h` | (`CAh`: 24 clk, 600 ns) | `86h` (16, 400) | `86h` | `42h` (8, 200) | `42h` |
| 50 MHz or faster | `7FFBh` | (`FDh`: 30 clk, 600 ns) | `A8h` (20, 400) | `A8h` | `43h` (9, 180) | `43h` |

- The clocks are worked out in the VT83C461's format (high nibble = active − 1, low nibble = recovery − 1), and every entry comes out at the standard cycle for its mode on its bus.
- For PIO 0 the code writes `A8h` whatever the bus: the bracketed table entries aren't used. On a 50 MHz bus that is 400 ns, too fast for PIO 0.
- PIO 4 gets the PIO 3 value.
- `19502h` writes `A8h` to all four registers. `188D9h` saves `73h` and `78h`, and `194B6h` writes them back to all four (power management, by the look of it).

**Setup items and registers.** Each Setup item record names its chipset register: "Onboard local bus IDE" is `71h` bit 0.
- **IDE on (`17842h`):** with IDE on, the BIOS also sets `93h` bit 2, as VIAIDE.SYS does, and `40h` bit 3.
- **Revision `72h` or above (`17D5Dh`):** if register `00h` reads `72h` or more, it writes `77h` = `03h`, `7Ch` = `03h`, sets `7Fh` bit 4 and writes `71h` = `83h`.
- **"VLIDE Prefetch ReadBuffer" (`17818h`):** `71h` bit 4, only on a bus of 33 MHz or slower. The BIOS sets `71h` bit 5 at the same time.
- **CMOS only:** "IDE HDD Block Mode", "2nd IDE Controller" and "IDE Second Channel Control" are only CMOS bits.
- **No Setup item:** "IDE 32-bit Transfer Mode" is in the string table but no item uses it.

IDETEST reads and decodes `73h`/`74h`/`78h`/`79h` this way; VLBPIO's `via496` setter writes them.

### Not yet decoded

- **SiS S134X / 611:** these drivers write a wait-state count (`F0h` + n − 1), not a table, so the ns depend on the bus clock.
- **VIA `PIO_TIME=`:** not decoded.
- **Lion3+:** decoded: see the register table above.
- **ADD2:** the user supplies the `S/ R/ W/` bytes.
- **DTC:** DOSEIDE's per-mode values aren't decoded yet.
- **Appian / FLEXIDRV:** `ctime=`/`dtime=` take active and recovery times in ns, converted to clocks with the `b=` bus period. See sources/adaptec-flexidrv-2.14/notes/switches.md.

## Chips with software-adjustable timing

| Chip | Adjustable? | How it's set | Source |
|---|---|---|---|
| ATronics 2015PL | yes | per-bus-clock table (`/T:25/33/40/50`), per drive `/Dx:P3`/`P4` | driver, README |
| Dataworld ADD2 | yes | per drive `D0:S/xx R/xx W/xx M/xx P/xx` written by the installer's benchmark | README |
| CMD PCI-0640 | yes | `/A<MHz>` turns on per-drive tuning from IDENTIFY data; `/O<p><d><m>` overrides the mode; `/H` fast host timing | driver switch parser |
| DTC DOSEIDE (2015PL/DTC 803 at `B0h`, Winbond W83759 at `5B0h`) | yes | prints `P:<pio>` per drive; switch syntax not decoded | driver strings, code |
| Adaptec AIC-25VL01/25PC10 | yes | `ctime=` / `dtime=` (ns timings), `c=s/m/a` and `d=s/m/a` (single, multiple, DMA), `b=` (bus period in ns); also a clock-speed check | driver strings |
| Holtek HT-6560B | yes | per drive `/Dn=rt,at[,m]`: recovery 2–16, active 2–15 (bus clocks) | README |
| Lion3+ | yes | config.sys parameter; "Drive n Speed set to Mode x" | driver strings |
| OPTi PIDE | yes | SETUPVIC: read/write pulse and recovery, address setup, DRDY in ns, 25/33 MHz | README |
| Promise 20630 | yes | `/D0:n` PIO level 0–8 or `A` (IORDY: speed 1, `1F4h` bit 4/5, drive PIO 3 with IORDY), `/M0:m` DMA level 0–8 | README |
| QDI QD6500 | yes | driver picks from a drive table (ns pairs); installer `/S /N1 /N2 /F` forces a class | driver table, qd6500i.txt |
| QDI QD6580 | yes | as QD6500, adds mode 4 and secondary-channel `/T1 /T2` | driver, README |
| SiS VL-IDE (S134X) | yes | wait state 1–7 (`S134XD1 n`, `S134XM1.SYS X Y`) | README |
| SiS 83C611 | yes | wait state 0–7 for each channel | README |
| UMC UM8672 | yes | `/D<n:m>` speed 0–11 | README |
| VIA VT82C496G | yes | `PIO_TIME=`, `DMA_TIME=` (and `SET_DMAM=`) | driver strings |
| Winbond W83759(A)F | yes | speed 0–13 (ns table documented), stored in WBIDE.EXE / DEVICE.LOG | README |
| GoldStar | no | "self-tuning"; the code never writes a timing register | README, code |
| UMC UM82C871 | no | only standard IDE commands; F5 setup toggles multi-sector mode | code |
| DTC 805 (2278VL) | no | jumpers W1–W5 only | DOSEIDE.TXT, code |
| UMC UM82C418 | jumpers, with a software override | The card's jumpers set the recovery time. The driver overrides them through register D1h only when every attached drive is one of 28 models in its built-in list | code |
| SiS 85C407 (Micronics MIC491) | yes (BIOS Setup) | Setup "IDE Speed": Fast / Medium / Normal | BIOS code, Setup help text |

## Timing settings and PIO equivalents

"exact" means the ns values come from vendor docs or driver tables.
"derived" uses an assumed bus clock (stated). "not decoded" means the
settings are known but their ns values aren't yet.

### Winbond W83759(A)F (exact, 33 MHz VL-bus, from WBIDE.TXT)

| Speed | Cycle (ns) | Clocks | PIO | WBIDE's own byte (active + recovery clocks) |
|---|---|---|---|---|
| 0 | 630 | 21 | <0 |  |
| 1 | 600 | 20 | 0.0 | `8Ch` (9 + 11), PIO 0 |
| 2 | 540 | 18 | 0.3 |  |
| 3 | 480 | 16 | 0.6 |  |
| 4 | 450 | 15 | 0.7 |  |
| 5 | 420 | 14 | 0.8 |  |
| 6 | 390 | 13 | 0.97 (vendor: mode 1) | `58h` (6 + 7), PIO 1 |
| 7 | 360 | 12 | 1.2 |  |
| 8 | 330 | 11 | 1.4 |  |
| 9 | 300 | 10 | 1.6 |  |
| 10 | 270 | 9 | 1.8 |  |
| 11 | 240 | 8 | 2.0 | `44h` (5 + 3), PIO 2 |
| 12 | 210 | 7 | 2.5 | `34h` (4 + 3), PIO 3 and 4 |
| 13 | 180 | 6 | 3.0 | `33h` (4 + 2) PIO 3, `24h` (3 + 3) a lone PIO 4 |

Each speed is a whole number of 30 ns clocks: 21 − n for speeds 0 and 1, 19 − n from speed 3 on, with speed 2 at 18. The bytes WBIDE.EXE writes itself (its PIO table at `30B7h`, decoded with the register layout: active = high nibble + 1, read recovery = low nibble − 1) land exactly on speeds 1, 6, 11, 12 and 13, so the table and the layout agree at one clock per count. Speed 0 isn't the slowest the chip can do: `FFh` is 16 + 14 = 30 clocks, which WBIDE uses for PIO 0 on a bus over 33 MHz (600 ns at 50 MHz). The doc says other bus clocks change the times only slightly: INSTALL.EXE 1.38 keeps one table per bus clock. It measures the clock through the chip (data-port reads timed at `88h` = `00h` and `A0h`, 6 clocks apart) and picks the table for a 20, 25, 30, 40 or 50 ns clock (up to 22, 27, 35, 45 ns measured, else 50). The 30 ns table is the one above, bytes `8Dh 8Ch 6Ch 6Ah 5Ah 59h 58h 57h 56h 46h 45h 44h 34h 33h`, plus a speed 14 the doc leaves out: `22h`, 3 + 1 clocks, 120 ns (PIO 4). The other tables keep about the same ns: speed 0 is 16 clocks at 40 ns (640 ns) and 13 at 50 ns (650 ns). Its drive speed test steps up from the stored speed with a second set of tables one recovery clock slower (30 ns: `8Eh 8Dh 6Dh` …), and saves the speed that failed minus 2 (13 if all pass up to 14). WBIDE.EXE 2.06 has none of these tables: it sets the timing by PIO mode.

### QDI QD6500 / QD6580 driver classes (exact ns from QD6500.SYS table at 2146h–2751h)

Each drive entry holds two words, read here as active and recovery ns.
That reading is inferred, but "unknown disk" comes out at ≈600 ns.

| Class | Active (ns) | Recovery (ns) | Cycle (ns) | PIO |
|---|---|---|---|---|
| unknown disk | 175 | 415 | 590 | 0.0 |
| slow disk | 175 | 335 | 510 | 0.4 |
| medium1 disk | 145 | 295 | 440 | 0.7 |
| medium2 disk | 110 | 265 | 375 | 1.1 |
| fast disk | 110 | 205 | 315 | 1.5 |

The driver's power-on default register value is `19h`: 7 active + 17
recovery clocks with ID3=0 (>33 MHz). At 40 MHz that's 24 × 25 ns =
600 ns, PIO 0.0.

QD6500 hardware range (qd6500i.txt): active 1–8 clocks and recovery
3–18 clocks when ID3=0; 2–9 and 0–15 clocks when ID3=1 (≤33 MHz bus).
At 33 MHz (30 ns) the cycle spans 60–720 ns, so PIO <0 through >4.
The vendor rates the chip for mode 3 without IORDY.

### Holtek HT-6560B (derived, assuming 33 MHz VL-bus, 30 ns clock)

`/Dn=rt,at`: cycle = (rt + at) clocks. The doc's defaults are 15,15.

| rt + at (clocks) | Cycle (ns) | PIO |
|---|---|---|
| 4 (2+2, minimum) | 120 | 4.0 |
| 6 | 180 | 3.0 |
| 8 | 240 | 2.0 |
| 10 | 300 | 1.6 |
| 12 | 360 | 1.2 |
| 14 | 420 | 0.8 |
| 16 | 480 | 0.6 |
| 20 | 600 | 0.0 |
| 30 (15+15, default) | 900 | <0 |
| 31 (16+15, maximum) | 930 | <0 |

At 25 MHz multiply by 40 ns instead; at 40 MHz by 25 ns. The exact
register encoding of rt/at hasn't been decoded from HTIDE.SYS.

### OPTi PIDE (exact, from optivic.txt, 33 MHz PCI examples)

| Doc example | Read pulse + recovery (ns) | Cycle (ns) | PIO |
|---|---|---|---|
| Mode 0 disk | 165 + 435 | 600 | 0.0 |
| Mode 1 disk | 125 + 258 | 383 | 1.0 |
| Mode 2 disk | 100 + 140 | 240 | 2.0 |
| Mode 3 disk | 80 + 100 | 180 | 3.0 |

SETUPVIC accepts arbitrary ns values, so in-between settings are possible.
The chip rounds them up to whole bus clocks.

### Settings known, ns not yet decoded

| Chip | Settings | What's known | PIO |
|---|---|---|---|
| Promise 20630 | DMA level 0–8 | Auto level from IDENTIFY word 65: ≤120 ns → 7, ≤140 → 6, ≤160 → 5, ≤180 → 4, ≤200 → 3, ≤220 → 2, ≤240 → 1. Only levels 7–8 put the drive into multiword DMA mode 1; mode 2 is never set | DMA, not PIO |
| UMC UM8672 | speed 0–11 | speed 10 is the "proper speed" for Enhanced IDE drives. The b0 byte is active = high nibble + 3 and recovery = low nibble + 4 clocks (see the UM8672 section) | not worked out per speed |
| SiS S134X / 611 | wait states 0/1–7 | 2 for ≤33 MHz bus, 5 for >33 MHz, 7 default; DX4-100 → 1. On Douglar's 85C601 (S601-CF4) wait states 7, 4, 3, 2, 1 and 0 all gave the same time (412 ns per 16-bit word, 609 per dword); only the first write after boot changed it (832 ns before) | not decoded |
| ATronics 2015PL | 4 tables × modes, `P3`/`P4` | 50 MHz table is the default. Measured: cycle = register 1 + 3 clocks (see the 2015PL section) | P3 = 3.0, P4 = 4.0 |
| CMD PCI-0640 | modes 0–4 (code rejects 5) at a given bus MHz | driver computes clocks from bus MHz | the mode as given |
| Dataworld ADD2 | `S/ R/ W/ M/ P/` hex bytes | R → register 80h/82h (read timing), W → 81h/83h (write timing), M → 84h (shared), P → 87h (bit 4 = 32-bit I/O, bit 0 = read-ahead), S = SET MULTIPLE block size. See sources/dataworld-add_ide-sys-1.03/notes/switches.md | R/W/M: low 4 bits = active clocks − 1, high 4 bits = recovery clocks − 1 (from INST.EXE). P: bit 0 read-ahead, bit 1 POST WRITE, bit 2 no read wait state, bit 3 write wait state (polarity unconfirmed), bit 4 32-bit. Only bits 0 and 4 change what the driver does; the rest go only to the chip |
| VIA VT82C496G | `PIO_TIME=`, `DMA_TIME=` | The timing registers and their format are known from the Award VT496G BIOS (see its section) | `PIO_TIME=` values not decoded |
| Appian ADI/2 / AIC-25VL01 / 25PC10 | `ctime=`, `dtime=` | `ctime=ra,rr[,wa,wr]` or `ctime=id`: read (and write) active and recovery times in ns | Clocks = ceil(ns / `b=` period), active in bits 7-4 and recovery in bits 3-0 of registers 3/4 (drive 0) and 8/9 (drive 1); DMA modes use 23h/24h and 28h/29h. See sources/adaptec-flexidrv-2.14/notes/switches.md |
| SiS 85C407 (Micronics MIC491) | BIOS Setup Normal / Medium / Fast → `104h` = `69h` / `67h` / `63h` | Normal is "equivalent to ISA IDE speed" (Setup help). The low nibble 9/7/3 is probably a clock count | not decoded |
| Lion3+, DTC | mode-based | | the mode as given |

The timing tables for Promise, UMC, SiS and 2015PL are in the drivers.
Decoding them is a natural part of each driver's in-depth pass.


## Measured data-port waits (HardTime)

From HardTime's combined table (`testing\ArchiveTests\HARDTIME.CSV`): the
passing L1-on rows, on Douglar's board, nearly all with a Transcend TS4GCF
card (the VIA also with a Seagate ST31277A and a Quantum Fireball EX6.4A). Most chips were run once, on the Am5x86-133 with a 33.3 MHz VL bus
(30 ns a clock). The VIA VT83C461 was also run at ×4 with a 25 MHz bus and
at ×3 with 33.3 and 40 MHz buses; the CMD 640, HT-6560A, HT-6560B, Lion3+,
ADD2, OPTi 82C611A and QD6580 also at ×4 with a 25 MHz bus. The table below is the output of
`perl tools/hardtimefit.pl testing/ArchiveTests/HARDTIME.CSV`; `-csv` gives
the same as a CSV, with the full H and G tables.

The time per 16-bit word, in bus clocks (a 32-bit dword counts as two
words), is

    t = max(H(active) + G(recovery), floor)

- **Drive:** the drive's model. Groups are fitted per drive.
- **CPU ×:** the CPU's multiplier (CPU clock / bus clock). Groups are fitted
  per multiplier; see below.
- **H(a):** the active clocks as set, except where listed ("a from 3; below:
  2: 3.0" means active 2 takes as long as active 3).
- **G(r):** the recovery clocks plus a constant ("r + 0.6"), from the
  recovery given; below that, each recovery's own value is listed (on the
  VIA with prefetch off at ×4, recovery 1–7 all give 7.6).
- **Floor:** the fastest time seen in that group.
- **RMS / max error:** how far the formula is from the measured times, in
  clocks (0.04 = 1.2 ns at 33 MHz), and where the largest miss is.

In ns: t × the bus clock per word (30 ns at 33.3 MHz, 40 at 25, 25 at 40),
twice that per dword.

**About 0.6 clocks of every constant is HardTime's own.** The timer is read before and after each sector, about 4.7 µs a sector at 33.3 MHz (7 µs at 25): 18 ns a word, or 37 ns a dword. The Promise chips show it: their speeds of 21, 20, 17, 16, 13, 12, 9 and 8 clocks all measure 17–21 ns over. Less that, nearly every time measured on any chip is a whole number of clocks. HARDTIME.CSV and the table below are as measured, with it in.

**The short form.** With HardTime's own time off, a 32-bit read on an Am5x86-133 is

    clocks = 2 × active + max(2 × recovery + extra, recovery + gap)

with two whole numbers per chip and prefetch state. CHIP-LIST's "Extra" column and "Cycle time and speed" give them. The emulated chips in 86Box run
at the same pace (`hdc_ide_*.c`), writes and 16-bit transfers included, and
HardTime run in 86Box matches the real cards to about half a clock.

What it shows:

- On every chip fitted, each active or recovery clock costs exactly one bus
  clock: the settings are bus clocks, as the drivers' tables assume.
- **Bus speed changes nothing in a setting's own clocks**, 16-bit reads and
  nearly all writes. The VIA at 25 and 33.3 MHz (both ×4) gives the same times
  in clocks to 0.1, and so does 33.3 against 40 MHz (both ×3); so do the
  CMD 640, ADD2 and Promise chips at 25 against 33.3 MHz.
- **32-bit reads are 2 clocks shorter at 25 MHz on six chips**, in what the chip
  adds, not in the setting: the Lion3+ (extra 9 at 33.3 MHz, 7 at 25) and the
  UM8672F at every setting; the HT-6560A with prefetch off (gap 10, 8), the
  HT-6560B with it on (11, 9), the QD6580 with it off (9, 7) and the OPTi with it
  off only where the gap counts. So part of the gap is a time, not a count; what
  causes it isn't known. The UM8672F's 16-bit writes are a clock shorter too.
- **The CPU multiplier moves the CPU-bound cells only.** Where the time
  stops falling as recovery drops (the listed values), the limit is the
  CPU's gap between one IN and the next. At ×3 it is one bus clock longer
  than at ×4 (VIA 16-bit reads, prefetch off: active + 8.6 against
  active + 7.6, for recovery 1–8 against 1–7). Across the four runs the
  fastest read fits 5.7 bus clocks + 11.6 CPU clocks to within 3 ns; the
  CPU part waits for the next bus clock, so it costs 3 bus clocks at ×4 and
  4 at ×3. Cells the chip's own timing limits (long recovery, or prefetch
  on at r ≥ 7) are the same at both multipliers.
- The constant is about 0.5 clocks (15–18 ns) on the HT-6560A and B, the
  QDI chips, the VIA and the CMD 640: HardTime's own time, so these chips add
  nothing at long recoveries. The OPTi's 4.6 on reads (3.8 on writes) is its
  address setup, which HardTime leaves at 4 clocks; VLBPIO sets 1 to 3 at
  levels 1–5, so it is that much faster there. (The CMD 640 was timed at its
  longest setup too, 5 clocks.) Other chips add clocks of their own, the 0.6
  included: the Winbond 9.6 with prefetch off
  and 2.6 with it on, the Lion3+ 8.6 on 16-bit reads, the ADI/2 2.5.
- The CPU-bound limit for 16-bit reads at ×4 is active + 7.6 clocks on the
  VIA, QD6500 and QD6580, and active + 8.6 on the HT-6560A with prefetch off.
- In 32-bit reads that limit is about half as long per word (VIA with
  prefetch off at ×4: 5.7, 6.2, 6.7 … at recovery 1, 2, 3 …): the second
  word of a dword follows the first without the CPU's gap.
- The ADD2 ignores recovery with prefetch off, and on writes either way:
  active + 8.6 clocks on reads, active + 9.6 on writes.
- **The drive holds some reads a clock longer.** On the VIA the two hard
  disks give the same times as each other, and one bus clock more than the
  CF card in the CPU-bound read cells (16-bit, prefetch off: active + 8.6
  for recovery 1–8, against active + 7.6 for 1–7; the 16-bit floor with
  prefetch on 8.6 against 7.6): the same as the CF card at ×3. Probably the
  disks' IORDY. Writes, and cells the chip's timing limits, are the same.
  The Fireball takes no write at active 1 (30 ns).
- A few cells don't fit the formula: VIA 16-bit writes with prefetch on at
  recovery 2–4 (up to 2.4 clocks off, at 5 + 2), OPTi writes at 1 + 2 (1.2),
  CMD 640 32-bit reads at 3 + 4 (1.0), VIA 32-bit with prefetch off at 2 + 1
  (0.5).
- Not fitted: the chips set by a code rather than by clocks (Promise
  PDC20230-C and PDC20630, ATronics 2015PL, SiS VL-IDE, UMC UM8672F). Their
  times per setting are in HARDTIME.CSV.

| Chip | Drive | CPU × | Prefetch | Bits | Dir | Rows | Active H(a) | Recovery G(r) | Floor | RMS / max error |
|---|---|---|---|---|---|---|---|---|---|---|
| Appian ADI/2 (AIC-25VLxx) | TS4GCF22IG14IMB | 4 | off | 16 | read | 256 | a from 2; below: 1: 2.0 | r + 2.5 from 4; below: 1: 6.6, 2: 6.6, 3: 6.6 | 8.6 | 0.04 / 0.1 at 6+12 |
| Appian ADI/2 (AIC-25VLxx) | TS4GCF22IG14IMB | 4 | off | 16 | write | 256 | a from 2; below: 1: 2.0 | r + 2.5 | 7.6 | 0.04 / 0.1 at 12+4 |
| Appian ADI/2 (AIC-25VLxx) | TS4GCF22IG14IMB | 4 | off | 32 | read | 256 | a from 2; below: 1: 2.0 | r + 1.6 from 6; below: 1: 5.1, 2: 5.6, 3: 6.2, 4: 6.6, 5: 7.1 | 7.2 | 0.04 / 0.1 at 16+12 |
| Appian ADI/2 (AIC-25VLxx) | TS4GCF22IG14IMB | 4 | off | 32 | write | 256 | a from 2; below: 1: 2.1 | r + 1.5 | 4.7 | 0.04 / 0.1 at 7+2 |
| Appian ADI/2 (AIC-25VLxx) | TS4GCF22IG14IMB | 4 | on | 16 | read | 256 | a from 2; below: 1: 2.0 | r + 2.6 from 4; below: 1: 6.6, 2: 6.6, 3: 6.6 | 8.6 | 0.04 / 0.1 at 15+13 |
| Appian ADI/2 (AIC-25VLxx) | TS4GCF22IG14IMB | 4 | on | 16 | write | 256 | a from 2; below: 1: 2.0 | r + 2.5 | 7.6 | 0.04 / 0.1 at 16+10 |
| Appian ADI/2 (AIC-25VLxx) | TS4GCF22IG14IMB | 4 | on | 32 | read | 256 | a from 2; below: 1: 2.0 | r + 1.6 from 6; below: 1: 5.1, 2: 5.6, 3: 6.1, 4: 6.6, 5: 7.1 | 7.2 | 0.04 / 0.1 at 16+13 |
| Appian ADI/2 (AIC-25VLxx) | TS4GCF22IG14IMB | 4 | on | 32 | write | 256 | a from 2; below: 1: 2.1 | r + 1.5 | 4.7 | 0.04 / 0.1 at 13+14 |
| CMD PCI-0640 (VL-bus) | TS4GCF22IG14IMB | 4 | off | 16 | read | 450 | a | r + 0.6 from 13; below: 3: 13.6, 4: 13.6, 5: 13.6, 6: 13.6, 7: 13.6, 8: 13.6, 9: 13.6, 10: 13.6, 11: 13.6, 12: 13.6 | 15.6 | 0.03 / 0.1 at 13+14 |
| CMD PCI-0640 (VL-bus) | TS4GCF22IG14IMB | 4 | off | 16 | write | 450 | a | r + 0.6 from 13; below: 3: 13.6, 4: 13.6, 5: 13.6, 6: 13.6, 7: 13.6, 8: 13.6, 9: 13.6, 10: 13.6, 11: 13.6, 12: 13.6 | 15.6 | 0.04 / 0.1 at 4+16 |
| CMD PCI-0640 (VL-bus) | TS4GCF22IG14IMB | 4 | on | 16 | read | 450 | a | r + 0.6 from 6; below: 3: 6.7, 4: 6.7, 5: 6.7 | 9.7 | 0.03 / 0.1 at 16+4 |
| CMD PCI-0640 (VL-bus) | TS4GCF22IG14IMB | 4 | on | 16 | write | 450 | a | r + 0.6 from 13; below: 3: 13.6, 4: 13.6, 5: 13.6, 6: 13.6, 7: 13.6, 8: 13.6, 9: 13.6, 10: 13.6, 11: 13.6, 12: 13.6 | 15.6 | 0.04 / 0.1 at 3+14 |
| CMD PCI-0640 (VL-bus) | TS4GCF22IG14IMB | 4 | on | 32 | read | 450 | a | r + 0.6 from 6; below: 3: 6.7, 4: 6.7, 5: 6.7 | 7.7 | 0.17 / 1.0 at 3+4 |
| Dataworld ADD2 | SFCF8192H1BO2TO-I-Q1-523-SMA | 4 | off | 16 | read | 7 | a | ignored: 8.5 | 22.6 | 0.00 / 0.0 at 16+16 |
| Dataworld ADD2 | SFCF8192H1BO2TO-I-Q1-523-SMA | 4 | off | 16 | write | 7 | a | ignored: 9.6 | 23.5 | 0.00 / 0.0 at 16+16 |
| Dataworld ADD2 | SFCF8192H1BO2TO-I-Q1-523-SMA | 4 | on | 16 | read | 6 | a | r + 5.5 | 35.5 | 0.01 / 0.0 at 15+15 |
| Dataworld ADD2 | SFCF8192H1BO2TO-I-Q1-523-SMA | 4 | on | 16 | write | 6 | a | ignored: 9.6 | 23.5 | 0.00 / 0.0 at  |
| Dataworld ADD2 | TS4GCF22IG14IMB | 4 | off | 16 | read | 526 | a | ignored: 8.6 | 8.6 | 0.04 / 0.1 at 15+15 |
| Dataworld ADD2 | TS4GCF22IG14IMB | 4 | off | 16 | write | 525 | a | ignored: 9.6 | 9.6 | 0.04 / 0.2 at 1+3 |
| Dataworld ADD2 | TS4GCF22IG14IMB | 4 | on | 16 | read | 548 | a from 2; below: 1: 0.0 | r + 5.6 from 2; below: 1: 5.6 | 7.6 | 0.04 / 0.1 at 10+13 |
| Dataworld ADD2 | TS4GCF22IG14IMB | 4 | on | 16 | write | 547 | a | ignored: 9.6 | 9.6 | 0.04 / 0.2 at 1+10 |
| Holtek HT-6560A | TS4GCF22IG14IMB | 4 | off | 16 | read | 392 | a | r + 0.6 from 8; below: 4: 8.6, 5: 8.6, 6: 8.6, 7: 8.6 | 10.6 | 0.03 / 0.1 at 4+16 |
| Holtek HT-6560A | TS4GCF22IG14IMB | 4 | off | 16 | write | 392 | a | r + 0.5 | 6.7 | 0.06 / 1.0 at 2+4 |
| Holtek HT-6560A | TS4GCF22IG14IMB | 4 | off | 32 | read | 392 | a | r + 0.6 from 9; below: 4: 7.6, 5: 7.6, 6: 8.1, 7: 8.6, 8: 9.1 | 8.7 | 0.32 / 1.0 at 6+4 |
| Holtek HT-6560A | TS4GCF22IG14IMB | 4 | off | 32 | write | 392 | a | r + 0.4 | 6.6 | 0.03 / 0.1 at 5+15 |
| Holtek HT-6560A | TS4GCF22IG14IMB | 4 | on | 16 | read | 392 | a | r + 0.6 | 7.6 | 0.03 / 0.1 at 2+4 |
| Holtek HT-6560A | TS4GCF22IG14IMB | 4 | on | 16 | write | 392 | a | r + 0.5 | 6.7 | 0.06 / 1.0 at 2+4 |
| Holtek HT-6560A | TS4GCF22IG14IMB | 4 | on | 32 | read | 392 | a | r + 0.6 | 6.6 | 0.03 / 0.1 at 13+16 |
| Holtek HT-6560A | TS4GCF22IG14IMB | 4 | on | 32 | write | 392 | a | r + 0.4 | 6.6 | 0.03 / 0.1 at 3+9 |
| Holtek HT-6560B | SFCF8192H1BO2TO-I-Q1-523-SMA | 4 | off | 16 | read | 118 | a | r + 0.6 from 5; below: 3: 5.6, 4: 5.6 | 17.5 | 0.03 / 0.1 at 15+2 |
| Holtek HT-6560B | SFCF8192H1BO2TO-I-Q1-523-SMA | 4 | off | 16 | write | 118 | a | r + 0.5 from 5; below: 2: 5.7, 3: 5.7, 4: 5.7 | 17.5 | 0.04 / 0.1 at 7+10 |
| Holtek HT-6560B | SFCF8192H1BO2TO-I-Q1-523-SMA | 4 | off | 32 | read | 118 | a | r + 0.6 from 5; below: 3: 4.7, 4: 5.1 | 17.5 | 0.04 / 0.1 at 15+2 |
| Holtek HT-6560B | SFCF8192H1BO2TO-I-Q1-523-SMA | 4 | off | 32 | write | 118 | a | r + 0.5 from 5; below: 2: 4.1, 3: 4.6, 4: 5.0 | 17.4 | 0.03 / 0.1 at 4+14 |
| Holtek HT-6560B | SFCF8192H1BO2TO-I-Q1-523-SMA | 4 | on | 16 | read | 118 | a | r + 0.6 from 9; below: 2: 9.6, 3: 9.6, 4: 9.6, 5: 9.6, 6: 9.6, 7: 9.6, 8: 9.6 | 17.5 | 0.03 / 0.1 at 10+15 |
| Holtek HT-6560B | SFCF8192H1BO2TO-I-Q1-523-SMA | 4 | on | 16 | write | 118 | a | r + 0.5 from 5; below: 2: 5.5, 3: 5.6, 4: 5.6 | 17.5 | 0.04 / 0.1 at 9+11 |
| Holtek HT-6560B | SFCF8192H1BO2TO-I-Q1-523-SMA | 4 | on | 32 | read | 118 | a | r + 0.6 from 11; below: 2: 7.1, 3: 7.6, 4: 8.1, 5: 8.6, 6: 9.1, 7: 9.6, 8: 10.1, 9: 10.6, 10: 11.1 | 17.5 | 0.04 / 0.1 at 10+15 |
| Holtek HT-6560B | SFCF8192H1BO2TO-I-Q1-523-SMA | 4 | on | 32 | write | 118 | a | r + 0.4 from 5; below: 2: 4.0, 3: 4.6, 4: 5.0 | 17.4 | 0.03 / 0.1 at 6+13 |
| Holtek HT-6560B | SMART CF | 4 | off | 16 | read | 130 | a | r + 0.6 from 5; below: 2: 2.7, 3: 5.6, 4: 5.6 | 16.6 | 0.04 / 0.1 at 5+11 |
| Holtek HT-6560B | SMART CF | 4 | off | 16 | write | 130 | a | r + 0.5 from 5; below: 2: 5.6, 3: 5.6, 4: 5.6 | 16.6 | 0.04 / 0.1 at 12+12 |
| Holtek HT-6560B | SMART CF | 4 | off | 32 | read | 130 | a | r + 0.6 from 5; below: 2: 2.7, 3: 4.7, 4: 5.1 | 16.6 | 0.05 / 0.1 at 11+11 |
| Holtek HT-6560B | SMART CF | 4 | off | 32 | write | 130 | a | r + 0.5 from 5; below: 2: 4.1, 3: 4.6, 4: 5.0 | 16.5 | 0.03 / 0.1 at 5+15 |
| Holtek HT-6560B | SMART CF | 4 | on | 16 | read | 130 | a | r + 0.6 from 9; below: 2: 9.6, 3: 9.6, 4: 9.6, 5: 9.6, 6: 9.6, 7: 9.6, 8: 9.6 | 16.6 | 0.04 / 0.1 at 4+13 |
| Holtek HT-6560B | SMART CF | 4 | on | 16 | write | 130 | a | r + 0.5 from 5; below: 2: 5.6, 3: 5.6, 4: 5.6 | 16.6 | 0.04 / 0.1 at 7+15 |
| Holtek HT-6560B | SMART CF | 4 | on | 32 | read | 130 | a | r + 0.6 from 11; below: 2: 7.1, 3: 7.6, 4: 8.1, 5: 8.6, 6: 9.1, 7: 9.6, 8: 10.1, 9: 10.5, 10: 11.1 | 16.6 | 0.05 / 0.1 at 10+16 |
| Holtek HT-6560B | SMART CF | 4 | on | 32 | write | 130 | a | r + 0.5 from 5; below: 2: 4.1, 3: 4.6, 4: 5.0 | 16.5 | 0.03 / 0.1 at 3+13 |
| Holtek HT-6560B | TS4GCF22IG14IMB | 4 | off | 16 | read | 490 | a | r + 0.6 from 5; below: 2: 2.7, 3: 5.6, 4: 5.6 | 7.6 | 0.03 / 0.1 at 14+4 |
| Holtek HT-6560B | TS4GCF22IG14IMB | 4 | off | 16 | write | 490 | a | r + 0.5 from 5; below: 2: 5.6, 3: 5.6, 4: 5.6 | 8.6 | 0.04 / 0.1 at 11+11 |
| Holtek HT-6560B | TS4GCF22IG14IMB | 4 | off | 32 | read | 490 | a | r + 0.6 from 5; below: 2: 2.7, 3: 4.7, 4: 5.2 | 5.7 | 0.04 / 0.1 at 12+14 |
| Holtek HT-6560B | TS4GCF22IG14IMB | 4 | off | 32 | write | 490 | a | r + 0.5 from 5; below: 2: 4.1, 3: 4.6, 4: 5.1 | 7.1 | 0.03 / 0.1 at 8+10 |
| Holtek HT-6560B | TS4GCF22IG14IMB | 4 | on | 16 | read | 491 | a | r + 0.6 from 9; below: 2: 9.6, 3: 9.6, 4: 9.6, 5: 9.6, 6: 9.6, 7: 9.6, 8: 9.6 | 12.6 | 0.03 / 0.1 at 12+7 |
| Holtek HT-6560B | TS4GCF22IG14IMB | 4 | on | 16 | write | 491 | a | r + 0.5 from 5; below: 2: 5.6, 3: 5.6, 4: 5.6 | 8.6 | 0.04 / 0.1 at 4+14 |
| Holtek HT-6560B | TS4GCF22IG14IMB | 4 | on | 32 | read | 491 | a | r + 0.6 from 11; below: 2: 6.6, 3: 7.1, 4: 8.0, 5: 8.6, 6: 9.0, 7: 9.6, 8: 10.1, 9: 10.5, 10: 11.1 | 9.2 | 0.41 / 1.0 at 14+8 |
| Holtek HT-6560B | TS4GCF22IG14IMB | 4 | on | 32 | write | 491 | a | r + 0.5 from 5; below: 2: 4.1, 3: 4.6, 4: 5.1 | 7.1 | 0.03 / 0.1 at 15+14 |
| Lion3+ VL IDE | TS4GCF22IG14IMB | 4 | none | 16 | read | 512 | a | r + 8.6 | 10.6 | 0.04 / 0.1 at 14+3 |
| Lion3+ VL IDE | TS4GCF22IG14IMB | 4 | none | 16 | write | 512 | a | r + 1.6 | 6.6 | 0.14 / 1.0 at 3+1 |
| Lion3+ VL IDE | TS4GCF22IG14IMB | 4 | none | 32 | read | 512 | a from 2; below: 1: 1.3 | r + 5.5 from 2; below: 1: 6.8 | 7.2 | 0.50 / 1.0 at 1+1 |
| Lion3+ VL IDE | TS4GCF22IG14IMB | 4 | none | 32 | write | 512 | a | r + 1.5 | 4.1 | 0.03 / 0.1 at 12+4 |
| OPTi 82C611 / 82C611A | TS4GCF22IG14IMB | 4 | off | 16 | read | 512 | a | r + 4.6 from 7; below: 2: 11.6, 3: 11.6, 4: 11.6, 5: 11.6, 6: 11.6 | 12.6 | 0.04 / 0.1 at 7+17 |
| OPTi 82C611 / 82C611A | TS4GCF22IG14IMB | 4 | off | 16 | write | 512 | a from 3; below: 1: 1.3, 2: 2.2 | r + 3.8 from 5; below: 2: 6.2, 3: 7.2, 4: 8.1 | 7.5 | 0.10 / 2.1 at 1+2 |
| OPTi 82C611 / 82C611A | TS4GCF22IG14IMB | 4 | off | 32 | read | 512 | a | r + 4.6 from 8; below: 2: 10.1, 3: 10.1, 4: 10.6, 5: 11.1, 6: 11.6, 7: 12.1 | 10.2 | 0.32 / 0.9 at 14+2 |
| OPTi 82C611 / 82C611A | TS4GCF22IG14IMB | 4 | off | 32 | write | 512 | a from 3; below: 1: 1.2, 2: 2.2 | r + 3.8 from 5; below: 2: 6.2, 3: 7.2, 4: 8.1 | 7.5 | 0.03 / 0.1 at 2+10 |
| OPTi 82C611 / 82C611A | TS4GCF22IG14IMB | 4 | on | 16 | read | 512 | a | r + 4.6 | 8.6 | 0.03 / 0.2 at 14+3 |
| OPTi 82C611 / 82C611A | TS4GCF22IG14IMB | 4 | on | 16 | write | 512 | a from 3; below: 1: 1.3, 2: 2.2 | r + 3.8 from 5; below: 2: 6.2, 3: 7.2, 4: 8.1 | 7.5 | 0.10 / 2.1 at 1+2 |
| OPTi 82C611 / 82C611A | TS4GCF22IG14IMB | 4 | on | 32 | read | 512 | a | r + 4.6 | 7.7 | 0.04 / 0.1 at 1+13 |
| OPTi 82C611 / 82C611A | TS4GCF22IG14IMB | 4 | on | 32 | write | 512 | a from 2; below: 1: 1.3 | r + 3.8 from 5; below: 2: 6.2, 3: 7.2, 4: 8.2 | 7.5 | 0.03 / 0.1 at 16+13 |
| QDI Vision QD6500 | TS4GCF22IG14IMB | 4 | none | 16 | read | 120 | a | r + 0.6 from 7; below: 1: 7.6, 2: 7.6, 3: 7.6, 4: 7.6, 5: 7.6, 6: 7.6 | 9.6 | 0.04 / 0.1 at 5+15 |
| QDI Vision QD6500 | TS4GCF22IG14IMB | 4 | none | 16 | write | 120 | a | r + 0.6 from 7; below: 1: 7.7, 2: 7.7, 3: 7.7, 4: 7.7, 5: 7.7, 6: 7.7 | 9.6 | 0.05 / 0.1 at 8+14 |
| QDI Vision QD6500 | TS4GCF22IG14IMB | 4 | none | 32 | read | 120 | a | r + 0.6 from 9; below: 1: 7.1, 2: 7.1, 3: 7.1, 4: 7.1, 5: 7.6, 6: 8.1, 7: 8.7, 8: 9.1 | 9.2 | 0.04 / 0.1 at 4+11 |
| QDI Vision QD6500 | TS4GCF22IG14IMB | 4 | none | 32 | write | 120 | a | r + 0.6 from 7; below: 1: 6.2, 2: 6.2, 3: 6.2, 4: 6.2, 5: 6.7, 6: 7.1 | 8.2 | 0.05 / 0.1 at 6+11 |
| QDI Vision QD6580 | TS4GCF22IG14IMB | 4 | off | 16 | read | 448 | a | r + 0.6 from 7; below: 2: 7.6, 3: 7.6, 4: 7.6, 5: 7.6, 6: 7.6 | 9.6 | 0.03 / 0.1 at 14+7 |
| QDI Vision QD6580 | TS4GCF22IG14IMB | 4 | off | 16 | write | 448 | a | r + 0.5 from 3; below: 2: 3.6 | 6.6 | 0.11 / 1.0 at 2+3 |
| QDI Vision QD6580 | TS4GCF22IG14IMB | 4 | off | 32 | read | 448 | a | r + 0.6 from 8; below: 2: 6.1, 3: 6.1, 4: 6.6, 5: 7.1, 6: 7.6, 7: 8.1 | 7.1 | 0.35 / 1.0 at 13+2 |
| QDI Vision QD6580 | TS4GCF22IG14IMB | 4 | off | 32 | write | 448 | a | r + 0.5 from 3; below: 2: 3.1 | 5.1 | 0.03 / 0.1 at 8+11 |
| QDI Vision QD6580 | TS4GCF22IG14IMB | 4 | on | 16 | read | 448 | a | r + 0.6 | 8.7 | 0.04 / 0.1 at 5+2 |
| QDI Vision QD6580 | TS4GCF22IG14IMB | 4 | on | 16 | write | 448 | a | r + 0.5 from 3; below: 2: 3.6 | 6.6 | 0.11 / 1.0 at 2+3 |
| QDI Vision QD6580 | TS4GCF22IG14IMB | 4 | on | 32 | read | 448 | a | r + 0.6 | 5.8 | 0.09 / 1.0 at 2+2 |
| QDI Vision QD6580 | TS4GCF22IG14IMB | 4 | on | 32 | write | 448 | a | r + 0.5 from 3; below: 2: 3.1 | 5.1 | 0.03 / 0.1 at 9+15 |
| VIA VT83C461 | QUANTUM FIREBALL EX6.4A | 4 | off | 16 | read | 256 | a | r + 0.6 from 12; below: 1: 8.6, 2: 8.6, 3: 8.6, 4: 8.6, 5: 8.6, 6: 8.6, 7: 8.6, 8: 8.6, 9: 12.6, 10: 12.6, 11: 12.6 | 9.7 | 0.04 / 0.1 at 16+15 |
| VIA VT83C461 | QUANTUM FIREBALL EX6.4A | 4 | off | 16 | write | 240 | a | r + 0.6 from 10; below: 1: 6.7, 2: 6.7, 3: 6.7, 4: 6.7, 5: 6.7, 6: 6.7, 7: 8.8, 8: 10.6, 9: 10.6 | 8.7 | 0.04 / 0.2 at 15+7 |
| VIA VT83C461 | QUANTUM FIREBALL EX6.4A | 4 | off | 32 | read | 256 | a | r + 1.1 from 16; below: 1: 6.6, 2: 7.1, 3: 7.6, 4: 8.1, 5: 8.6, 6: 9.1, 7: 9.6, 8: 10.1, 9: 10.6, 10: 11.1, 11: 11.6, 12: 14.1, 13: 14.6, 14: 15.1, 15: 15.6 | 8.6 | 0.05 / 0.5 at 2+1 |
| VIA VT83C461 | QUANTUM FIREBALL EX6.4A | 4 | off | 32 | write | 240 | a | r + 0.6 from 11; below: 1: 4.7, 2: 5.1, 3: 5.7, 4: 6.1, 5: 6.7, 6: 7.2, 7: 7.7, 8: 10.2, 9: 10.6, 10: 11.1 | 7.2 | 0.05 / 0.1 at 9+3 |
| VIA VT83C461 | QUANTUM FIREBALL EX6.4A | 4 | on | 16 | read | 256 | a | r + 0.6 from 3; below: 1: 3.7, 2: 3.7 | 8.6 | 0.04 / 0.1 at 4+3 |
| VIA VT83C461 | QUANTUM FIREBALL EX6.4A | 4 | on | 16 | write | 240 | a | r + 0.5 from 5; below: 1: 1.7, 2: 5.6, 3: 5.6, 4: 5.6 | 6.7 | 0.14 / 1.8 at 5+2 |
| VIA VT83C461 | QUANTUM FIREBALL EX6.4A | 4 | on | 32 | read | 256 | a | r + 0.6 from 3; below: 1: 2.7, 2: 3.1 | 6.2 | 0.05 / 0.1 at 2+16 |
| VIA VT83C461 | QUANTUM FIREBALL EX6.4A | 4 | on | 32 | write | 240 | a | r + 0.5 from 5; below: 1: 1.7, 2: 4.1, 3: 4.6, 4: 5.1 | 4.2 | 0.04 / 0.1 at 3+8 |
| VIA VT83C461 | ST31277A | 4 | off | 16 | read | 256 | a | r + 0.6 from 12; below: 1: 8.6, 2: 8.6, 3: 8.6, 4: 8.6, 5: 8.6, 6: 8.6, 7: 8.6, 8: 8.6, 9: 12.6, 10: 12.6, 11: 12.6 | 9.7 | 0.04 / 0.1 at 16+15 |
| VIA VT83C461 | ST31277A | 4 | off | 16 | write | 256 | a | r + 0.6 from 10; below: 1: 6.7, 2: 6.7, 3: 6.7, 4: 6.7, 5: 6.7, 6: 6.7, 7: 9.0, 8: 10.6, 9: 10.6 | 7.7 | 0.04 / 0.1 at 2+14 |
| VIA VT83C461 | ST31277A | 4 | off | 32 | read | 255 | a | r + 1.1 from 16; below: 1: 6.7, 2: 7.1, 3: 7.6, 4: 8.1, 5: 8.6, 6: 9.1, 7: 9.6, 8: 10.1, 9: 10.6, 10: 11.1, 11: 11.6, 12: 14.1, 13: 14.6, 14: 15.1, 15: 15.6 | 8.6 | 0.05 / 0.5 at 2+1 |
| VIA VT83C461 | ST31277A | 4 | off | 32 | write | 256 | a | r + 0.6 from 11; below: 1: 4.7, 2: 5.2, 3: 5.7, 4: 6.2, 5: 6.7, 6: 7.2, 7: 7.6, 8: 10.1, 9: 10.7, 10: 11.1 | 6.6 | 0.06 / 0.4 at 2+1 |
| VIA VT83C461 | ST31277A | 4 | on | 16 | read | 256 | a | r + 0.6 from 3; below: 1: 3.7, 2: 3.7 | 8.6 | 0.04 / 0.1 at 4+3 |
| VIA VT83C461 | ST31277A | 4 | on | 16 | write | 256 | a | r + 0.5 from 5; below: 1: 1.7, 2: 5.6, 3: 5.6, 4: 5.6 | 6.7 | 0.13 / 1.8 at 5+2 |
| VIA VT83C461 | ST31277A | 4 | on | 32 | read | 255 | a | r + 0.6 from 3; below: 1: 2.7, 2: 3.1 | 6.2 | 0.05 / 0.1 at 2+16 |
| VIA VT83C461 | ST31277A | 4 | on | 32 | write | 256 | a | r + 0.5 from 5; below: 1: 1.7, 2: 4.1, 3: 4.6, 4: 5.1 | 4.2 | 0.04 / 0.1 at 2+16 |
| VIA VT83C461 | TS4GCF22IG14IMB | 3 | off | 16 | read | 512 | a | r + 0.6 from 12; below: 1: 8.6, 2: 8.6, 3: 8.6, 4: 8.6, 5: 8.6, 6: 8.6, 7: 8.6, 8: 8.6, 9: 12.6, 10: 12.6, 11: 12.6 | 9.6 | 0.06 / 0.2 at 16+8 |
| VIA VT83C461 | TS4GCF22IG14IMB | 3 | off | 16 | write | 512 | a | r + 0.6 from 11; below: 1: 7.6, 2: 7.6, 3: 7.6, 4: 7.6, 5: 7.6, 6: 7.6, 7: 7.6, 8: 11.6, 9: 11.6, 10: 11.6 | 8.6 | 0.05 / 0.2 at 10+16 |
| VIA VT83C461 | TS4GCF22IG14IMB | 3 | off | 32 | read | 512 | a | r + 1.3 from 14; below: 1: 7.1, 2: 7.6, 3: 8.1, 4: 8.6, 5: 9.1, 6: 9.6, 7: 10.1, 8: 10.6, 9: 11.1, 10: 11.6, 11: 12.1, 12: 12.6, 13: 15.1 | 9.0 | 0.07 / 0.6 at 2+1 |
| VIA VT83C461 | TS4GCF22IG14IMB | 3 | off | 32 | write | 512 | a | r + 0.6 from 12; below: 1: 5.1, 2: 5.6, 3: 6.1, 4: 6.6, 5: 7.1, 6: 7.6, 7: 8.1, 8: 8.6, 9: 11.1, 10: 11.6, 11: 12.1 | 7.1 | 0.07 / 0.6 at 2+1 |
| VIA VT83C461 | TS4GCF22IG14IMB | 3 | on | 16 | read | 512 | a | r + 0.6 from 3; below: 1: 3.6, 2: 3.6 | 8.6 | 0.05 / 0.2 at 12+14 |
| VIA VT83C461 | TS4GCF22IG14IMB | 3 | on | 16 | write | 512 | a | r + 0.5 from 5; below: 1: 1.6, 2: 5.6, 3: 5.6, 4: 5.6 | 7.6 | 0.14 / 1.8 at 5+2 |
| VIA VT83C461 | TS4GCF22IG14IMB | 3 | on | 32 | read | 512 | a | r + 0.6 from 3; below: 1: 2.6, 2: 3.1 | 6.6 | 0.06 / 0.2 at 2+2 |
| VIA VT83C461 | TS4GCF22IG14IMB | 3 | on | 32 | write | 512 | a | r + 0.4 from 5; below: 1: 1.6, 2: 4.0, 3: 4.5, 4: 5.0 | 4.6 | 0.06 / 0.1 at 8+10 |
| VIA VT83C461 | TS4GCF22IG14IMB | 4 | off | 16 | read | 511 | a | r + 0.6 from 11; below: 1: 7.6, 2: 7.6, 3: 7.6, 4: 7.6, 5: 7.6, 6: 7.6, 7: 7.6, 8: 11.6, 9: 11.6, 10: 11.6 | 8.6 | 0.03 / 0.1 at 14+6 |
| VIA VT83C461 | TS4GCF22IG14IMB | 4 | off | 16 | write | 512 | a | r + 0.6 from 10; below: 1: 6.7, 2: 6.7, 3: 6.7, 4: 6.7, 5: 6.7, 6: 6.7, 7: 8.3, 8: 10.6, 9: 10.6 | 7.6 | 0.04 / 0.1 at 9+7 |
| VIA VT83C461 | TS4GCF22IG14IMB | 4 | off | 32 | read | 512 | a | r + 0.6 from 13; below: 1: 5.7, 2: 6.2, 3: 6.7, 4: 7.1, 5: 7.6, 6: 8.1, 7: 8.6, 8: 9.1, 9: 9.6, 10: 12.1, 11: 12.6, 12: 13.1 | 7.6 | 0.05 / 0.5 at 2+1 |
| VIA VT83C461 | TS4GCF22IG14IMB | 4 | off | 32 | write | 512 | a | r + 0.6 from 11; below: 1: 4.7, 2: 5.2, 3: 5.7, 4: 6.2, 5: 6.7, 6: 7.2, 7: 7.7, 8: 10.1, 9: 10.6, 10: 11.1 | 6.6 | 0.05 / 0.5 at 2+1 |
| VIA VT83C461 | TS4GCF22IG14IMB | 4 | on | 16 | read | 512 | a | r + 0.6 from 3; below: 1: 3.7, 2: 3.7 | 7.6 | 0.04 / 0.1 at 12+13 |
| VIA VT83C461 | TS4GCF22IG14IMB | 4 | on | 16 | write | 512 | a | r + 0.5 from 5; below: 1: 1.7, 2: 5.6, 3: 5.6, 4: 5.6 | 6.6 | 0.19 / 2.4 at 5+2 |
| VIA VT83C461 | TS4GCF22IG14IMB | 4 | on | 32 | read | 512 | a | r + 0.6 from 3; below: 1: 2.7, 2: 3.2 | 5.1 | 0.04 / 0.1 at 1+3 |
| VIA VT83C461 | TS4GCF22IG14IMB | 4 | on | 32 | write | 512 | a | r + 0.5 from 5; below: 1: 1.7, 2: 4.1, 3: 4.6, 4: 5.1 | 4.1 | 0.04 / 0.1 at 15+8 |
| Winbond W83759A | TS4GCF22IG14IMB | 4 | off | 16 | read | 224 | a from 3; below: 2: 3.0 | r + 9.6 | 14.6 | 0.04 / 0.1 at 11+12 |
| Winbond W83759A | TS4GCF22IG14IMB | 4 | off | 16 | write | 224 | a from 3; below: 2: 3.0 | r + 9.6 | 14.6 | 0.04 / 0.1 at 6+9 |
| Winbond W83759A | TS4GCF22IG14IMB | 4 | off | 32 | read | 224 | a from 3; below: 2: 3.0 | r + 6.1 | 11.1 | 0.04 / 0.1 at 12+11 |
| Winbond W83759A | TS4GCF22IG14IMB | 4 | off | 32 | write | 224 | a from 3; below: 2: 3.0 | r + 5.1 | 10.1 | 0.04 / 0.1 at 9+12 |
| Winbond W83759A | TS4GCF22IG14IMB | 4 | on | 16 | read | 224 | a from 3; below: 2: 3.0 | r + 2.6 | 8.6 | 0.03 / 0.1 at 11+11 |
| Winbond W83759A | TS4GCF22IG14IMB | 4 | on | 16 | write | 224 | a from 3; below: 2: 3.1 | r + 2.5 | 8.6 | 0.04 / 0.1 at 16+2 |
| Winbond W83759A | TS4GCF22IG14IMB | 4 | on | 32 | read | 224 | a from 3; below: 2: 3.0 | r + 1.6 | 6.6 | 0.05 / 0.1 at 5+3 |
| Winbond W83759A | TS4GCF22IG14IMB | 4 | on | 32 | write | 153 | a from 3; below: 2: 3.1 | r + 1.5 | 6.6 | 0.04 / 0.1 at 17+12 |
