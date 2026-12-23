# Software-adjustable timing and PIO-mode equivalents

## Units

- **clk** (or "clocks"): a count of VL-bus clocks. One is 40 ns at 25 MHz, 30 ns at 33.3, 25 ns at 40 and 20 ns at 50.
- **ns**: time. `active+recovery` settings are in clocks unless ns is given.
- **µs** (1,000 ns): used only for the time of a whole sector.
- **Speed, level, mode, wait state**: a driver's own setting numbers, neither clocks nor time.

## Chip names

The tables use one name per chip. Some were sold under others too:

- **ATronics 2015PL:** DTC 803.
- **Appian ADI/2:** Adaptec AIC-25VL01, Cirrus CL-PD7220.
- **SiS 85C407:** Micronics MIC491.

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

Which settings land in which PIO mode: each goes under the fastest mode its
cycle meets. `16–24 clk` under PIO 0 means any active + recovery that adds up
to 16–24 bus clocks. A bare number is the driver's own setting; ? = not known.

| Chip | Setting | PIO 0 (384–600 ns) | PIO 1 (241–383 ns) | PIO 2 (181–240 ns) | PIO 3 (121–180 ns) | PIO 4 (≤120 ns) |
|---|---|---|---|---|---|---|
| Winbond W83759A | speed, 33 MHz | 1–6 | 7–10 | 11, 12 | 13 | — |
| QDI QD6500, QD6580 | drive class | unknown, slow, medium1 | medium2, fast | — | — | — |
| QDI QD6500, QD6580 | active + recovery, 33 MHz | 13–20 clk | 9–12 clk | 7, 8 clk | 5, 6 clk | 2–4 clk |
| QDI QD6500, QD6580 | active + recovery, 40 MHz | 16–24 clk | 10–15 clk | 8, 9 clk | 5–7 clk | 4 clk |
| Holtek HT-6560B | active + recovery, 33 MHz | 13–20 clk | 9–12 clk | 7, 8 clk | 5, 6 clk | 4 clk |
| OPTi 82C611A | read pulse + recovery | 165 + 435 ns | 125 + 258 ns | 100 + 140 ns | 80 + 100 ns | — |
| Promise PDC20230C | `1F3h` speed, 33 or 50 MHz | 1–4 | 5, 6 | 7 | — | — |
| Promise PDC20630 | `1F3h` speed, 33 or 50 MHz | 1–4 | 5, 6 | 7 | — | — |
| Promise PDC20630 | driver level | 1–4 | 5, 6 | 7 | 8 | — |
| CMD PCI-0640 | `/O` mode | 0 | 1 | 2 | 3 | 4 |
| ATronics 2015PL | `/Dx:` | default | default | default | `P3` | `P4` |
| Appian ADI/2 | `ctime=` | 320 + 320 ns | 300 + 270 ns | 210 + 150 ns | 80 + 100 ns | 70 + 50 ns |
| Adaptec AIC-25PC10 | `ctime=` | 320 + 320 ns | 300 + 270 ns | 210 + 150 ns | 80 + 100 ns | 70 + 50 ns |
| Lion3+ | mode | 0 | 1 | 2 | 3 | ? |

- **QDI:** the vendor rates the QD6500 for mode 3 at most, and its shortest cycle measured 6 clk. The QD6580's driver adds mode 4.
- **ATronics 2015PL, Winbond:** DTC's driver takes modes 0–3 (`P:`).
- **Promise:** `/D0:A` on the PDC20630 is IORDY. CHIP-LIST has the clocks of each `1F3h` speed.
- **ADI/2 and AIC-25PC10:** FLEXIDRV also has a PIO 5 entry, 60 + 40 ns.
- **Not placed:** UMC UM8672F speeds 0–11 (10 = "proper speed" for EIDE), SiS 83C601 wait states 1–7 (7 = default, 1 = fastest), SiS 83C611 wait states 0–7 (0 = fastest), the ADD2's `S/ R/ W/` bytes and the VT82C496G's `PIO_TIME=`.

Slower than PIO 0:

- Winbond speed 0 (630 ns).
- Promise level 0, and `1F3h` speed 0 (630 ns at 33 MHz, 620 ns at 50 MHz).
- QD6500 21–24 clk at 33 MHz, 25–26 clk at 40 MHz.
- Holtek 21–31 clk, the default `15,15` (900 ns) included.

On another bus clock: cycle = clocks × clock period.

## How each driver writes the timing (from the code)

One row per chip: how the driver reaches the timing registers, and which
ones it writes. The last column is the vendor's driver and the offsets in
its raw listing. Names in
*italics* come from the public chip documentation. More on some chips is
under the table.

There are three ways in:

- **Own port:** the chip has an I/O port of its own that is the timing register. Write the byte, done.
- **Own index/data:** two ports of its own. Write the register's number to the first, its value to the second. Some need an unlock first.
- **Hidden behind the IDE ports:** the chip has no port for it, so the driver does a set sequence of reads and writes, mostly on the drive's own ports (`1F0h`–`1F7h`, `3F6h`), that the chip watches for. Then the chip takes what is written there. Each chip has its own sequence, and most have one to leave again. "Hidden" in the table.

| Chip | Access | Timing registers | Driver, offsets |
|---|---|---|---|
| ATronics 2015PL | Own index/data `E0h`/`E4h` or `B0h`/`B4h`, a read of `3F6h` between accesses | `00h`/`01h` primary, `02h`/`03h` secondary, from the bus-clock table (`/T:`) and the mode (`/Dx:`); `04h` bit 5 = secondary on | 2015PL.SYS `2300h`, `2387h` |
| Dataworld ADD2 | Own index/data, base `100h`–`1C0h`: `85h` to base, then index and data at base+1 | `80h`–`87h`, from `S/ R/ W/` | ADD_IDE.SYS `0295h`, `1523h` |
| CMD PCI-0640 | VLB: own index/data, base+8 and base+0Ch. PCI: BIOS config calls | `53h`–`56h` (*ARTTIM*/*DRWTIM 0/1*), from `/A<MHz>` and the drive's PIO | CMD640X.VL `40BEh`, `4173h`, `2981h`/`29C6h` |
| Appian ADI/2 | Own index/data, base+4 and base+8, after the chip's ID to base; base `B4h`, `34h` or `AD4h` | 3/4 = drive 0 read/write, 8/9 = drive 1, from `ctime=`/`dtime=` | FLEXIDRV.SYS `3A19h`, `3B07h`, `3DD1h` |
| Adaptec AIC-25PC10 | VLB: as the ADI/2, but the data port is a word. PCI: config registers (`1097:0038`) | As the ADI/2; DMA: `23h`/`24h` = drive 0, `28h`/`29h` = drive 1 | FLEXIDRV.SYS, as the ADI/2 |
| Holtek HT-6560B | Hidden: four reads of `3E6h`, config to `3E6h`, timing to `1F6h`, read `1F7h` | Recovery << 4 \| active, from `/Dn=rt,at` | HTIDE.SYS 2.41 `01B0h`, `2F54h`, `245Eh` |
| Holtek HT-6560A | As the HT-6560B | As the HT-6560B | HTIDE.SYS 1.80 `01B0h`, `2F54h` |
| Lion3+ | Hidden; then index `1F0h`, data `1F1h` | 0 = drive 0, 1 = drive 1 | LION3.SYS `1135h`–`11B9h`, `1241h`–`1266h` |
| OPTi 82C611A | Hidden: read `1F1h` twice (word), `1F2h`←`03h`; `83h` leaves | `1F0h` read timing, `1F1h` write timing, `1F6h` setup, from `-m`/SETUPVIC | optivic.sys `07FFh`, `040Dh`, `042Bh` |
| Promise PDC20230C | Hidden | `1F3h` speed, `1F4h` bits 6/7 (no effect on this chip) | PROMISE.SYS `34D5h` |
| Promise PDC20630 | PIO: hidden. DMA: own index/data `1F8h`/`1F9h` | PIO: `1F3h` speed, `1F4h` bits 6/7. DMA: 2n and 2n+1 for drive n | PROMISE.SYS `34D5h`; DMA `3B82h`–`3BDCh`, `3C20h` |
| QDI QD6500 | Own port `30h` or `B0h` | One byte: active in bits 0–2, recovery in bits 4–7 | QD6500.SYS `1AD8h`–`1B43h` |
| QDI QD6580 | As the QD6500 | As the QD6500, plus the secondary (`/T1`/`/T2`) | qd6580.sys `1FEAh`, `2023h`–`2069h` |
| SiS 83C601 | Hidden: read `1F3h`, read `1F2h` ×4, write `1F2h` | Wait state n (1–7) as `F0h` + n − 1 | S134XM1.SYS `09DDh`, `0A89h`–`0AFBh` |
| SiS 83C611 | As the 83C601 | `F3h` (probe), `B5h`, wait states for both channels | SIS611.SYS `0C27h`–`0C6Bh` |
| UMC UM85C418F | Own index/data `108h`/`109h`; `5Ah` unlocks, `A5h` locks | `D1h`, both drives | UM85C418F.SYS `1214h`, `129Eh`–`12E3h` |
| UMC UM8672F | As the UM85C418F | `D0h`–`DDh`, from `/D<n:m>` | UM8672.SYS `42CFh`–`43E8h`, `5463h` |
| VIA VT83C461 | Own index/data `B8h`/`BCh`; `03h` to `B4h` opens, `04h` closes | `03h`, `08h` ← `FFh` at INIT | VIA's driver 1.5 `0B34h`–`0B65h`, `1305h` |
| VIA VT82C496G | Own index/data `A8h`/`A9h`, two reads of `E1h` between | `93h`, and others from `PIO_TIME=`/`DMA_TIME=` | VIAIDE.SYS 4.02 `1B31h`–`1B67h`, `3547h` |
| Winbond W83759A | Own index/data, base+4 and base+8 | Per drive, from the stored speed 0–13 | WBIDE.EXE `212Ch`, `22A0h` |
| SiS 85C407 | Own ports `102h`–`106h`, by the system BIOS: `9Ch`←`7Fh` opens, `FFh` closes | `104h` = `63h` Fast, `67h` Medium, `69h` Normal; `102h` bit 0 = IDE on | GJX30G board BIOS `E0ACh`–`E283h` |

These drivers never write a timing register: the GoldStar GM82C711's
(`0330h`), the UMC UM82C871F's (`05E8h`, `0700h`) and the DTC 805's.

**ATronics 2015PL**
- DTC boards label it "DTC 803": VL 2278S/D/D Plus/E/B and PCI 2130D.
- 2015PL.SYS tries `E0h`, then `B0h` (`35BCh`–`3612h`; ports kept at `0AA7h`/`0AA9h`). On PCI it uses the PCI BIOS (INT 1Ah `B10xh`).
- DTC's driver, DOSEIDE.SYS (`12F6h`, `41AAh`), uses `B0h`/`B4h` only and starts `00h`–`03h` at `ACh`/`11h`/`ACh`/`11h`.
- On PCI (`107F:2015`; `128Ah`, `3C43h`, `3EE1h`) DOSEIDE writes config registers `40h` (primary) and `44h` (secondary), starting at `11ACh`, the same word. It sets `4Ch` bit 0, and `48h` bit 5 turns the secondary on. Mechanism #1 or #2, chip type `03h`.

**CMD PCI-0640**
- VL base `170h` or `70h`. The access routines are at `[96h]` (write) and `[94h]` (read).
- `51h` (*CNTRL*), `52h` (*CMDTIM*) and `57h`/`58h` (*ARTTIM23*/*DRWTIM23*) get fixed values.

**Dataworld ADD2:** init ends with `87h`←`00h` and `80h`←`FFh`.

**Appian ADI/2**
- Each access writes the chip's ID to the ID port first (`3DD1h`). The ports are kept at `[423Ah]`, `[4236h]` and `[4238h]`.
- Timing byte: active in bits 7–4, recovery in bits 3–0. 7/12 = address setup (bits 1–0).
- Others: 1 = configuration, 2 = 8-bit timing, 5/6 and 10/11 = read-ahead, 13 = revision, 15 = mode. See [notes/adi2-registers.md](../sources/adaptec-flexidrv-2.14/notes/adi2-registers.md).

**Adaptec AIC-25PC10**
- The ADI/2's registers, plus DMA timing: the same byte format in `23h`/`24h` and `28h`/`29h`, turned on by bit 4 of 7/12.
- It works on VL-bus or PCI. On PCI the driver uses config mechanism #2.
- An ID of `38h` or higher is this chip.

**Holtek HT-6560A and B**
- Tables: config at `28Ah`, timing at `28Eh`. HTIDE 1.80 is the same code base as 2.41.
- 6560B: default config `3Ch`, timing `EFh`. Config bits 5 and 2 are the FIFO enables (Linux). Other config values: `00h`, `08h`, `0Ch`, `3Dh`, `A0h`, `B0h`.
- 6560A: config `05h`, `05h`, `04h`, `04h`; `06h` to switch to the secondary, `07h` after detection; timing `FFh`. The code takes recovery 4–17 and active 3–15; the readme says 4–15 and 2–15.

**Lion3+**
- Enter: read `1F3h`, `1F2h`, `3F6h` ×2, `1F2h` ×2 with interrupts off. Leave: read `1F5h`.
- Timing byte: high nibble = 16 − active, low nibble = 16 − recovery. Mode 3 on the fastest bus is `CEh` (4 + 2 clk), mode 0 is `33h` (13 + 13).
- It comes from the table at `152Ch`: bus class (0–4, measured at `10F5h`) × 4 + mode (0–3).
- Registers 2 and 3 get the mode 0 byte (`1559h`), 4 two bits per drive (`1540h`), 5 a value `7xh` per class (`1554h`; the top bits `011` are the probe's ID), 6 = `60h`, 7 = `00h`.

**Promise PDC20230C**
- To enter config mode: read `1F5h`, set bit 7 of `1F2h`, then read `1F2h`, `3F6h` ×2 and `1F2h` ×3 (bit 7 clear on the last one: it is in). A read of `1F5h` leaves it.
- PROMISE.SYS runs the same PIO code as for the PDC20630. The chip has no DMA.

**Promise PDC20630**
- Config mode: as the PDC20230C.
- The driver's PIO level 8 is speed 7 plus `1F4h` bit 6 (drive 0) or 7 (drive 1), written after `1F3h` (`34D5h`).
- DMA: a 16-bit word per drive, low byte to 2n. It comes from one of four 9-entry tables (`2A8Eh`, `2AA0h`, `2AB2h`, `2AC4h`) by bus speed and DMA level (`[1FCCh]`/`[1FCDh]`), only for a drive run in DMA (`2D13h` → `3B82h`).
- The drive gets SET FEATURES `21h` (multiword DMA 1) at levels 7–8 only. See [notes/dma-and-levels.md](../sources/promise-vg4-3.3/notes/dma-and-levels.md).

**QDI**
- The base comes from config bit 1. The default byte is `19h`; per drive it is worked out from the class's ns pair and the bus clock.
- QD6580: also writes `15h`, `4Fh` and `00h`.

**SiS 83C601, 83C611:** the unlock routine is at `110Fh` in S134XM1.SYS. The 83C611's driver reads PCI ID `1039:0601`, but never uses the result (`[50Eh]`).

**UMC UM85C418F**
- The jumpers set the timing unless every drive is one of 28 known models (Conner, Maxtor, WD, Quantum, Seagate; list at `0BEFh`).
- For those it writes `33h`/`34h` (table `1051h`) or `64h`–`66h` (table `106Dh`), by a timed CPU speed test. With two drives it takes the larger of each nibble.

**UMC UM8672F:** init writes the slow `CBh` to all, then the values from `/D`. `C0h`/`C1h` are super-I/O registers.

**VIA**
- VT83C461 INIT: `01h`←`31h`, `03h`←`FFh`, `08h`←`FFh`, `01h`←`01h`, with `out E1h` as a delay. Open and close are at `0B34h`/`0B4Dh`.
- VT82C496G: `00h` = ID, `71h` bit 0 = IDE on; `93h` gets bit 2 set.

**Winbond W83759A**
- The base is kept at `[298h]` (CHIP-ID.md has the probe). The driver times the bus clock with the PC timer first. Values look like `8Ch`/`0Dh`.
- DTC's DOSEIDE.SYS (`12B5h`, `4056h`) finds it at `5B4h`/`5B8h` and starts `88h` + 4×channel + 2×drive and the next register at `FFh`/`0Dh`; it sets up `80h`–`86h` at probe time.
- Linux (v5.15) uses base `130h` or `1B0h`, index base+1, data base+2. `81h` bit 7 = leave jumper mode, bit 6 = 50 MHz bus; `83h`/`85h` high nibble = software timing. Its timing registers are the same as DOSEIDE's.

**SiS 85C407:** the speed is CMOS `34h` bits 2–3. The BIOS writes ports `102h`–`106h` between open and close. See [micronics-gjx30g-bios-1993-09-24](../sources/micronics-gjx30g-bios-1993-09-24/).

## Cross-check against Linux pata_legacy

Linux v5.15's `drivers/ata/pata_legacy.c` had code for these chips; the
current one doesn't.

| Chip | Linux v5.15 | Same as the DOS code? |
|---|---|---|
| Promise PDC20230B, PDC20230C, PDC20630 | `1F2h` bit 7 clear after the unlock = PDC20230C or PDC20630; `55h` in `1F2h` cleared by reads = PDC20230B. `1F3h`: 3-bit speed per drive | Yes (PROMISE.SYS `0AD4h`, `2D3Bh`) |
| QDI QD6500, QD6580 | Base `30h`/`B0h`. base+1: `Cxh` = 6500, `Axh`/`5xh` = 6580, bit 3 = disabled, bit 0 = channel. Timing: recovery << 4 \| active \| `08h` | Yes (QD6500.SYS `1AACh`, qd6580.sys `1FB2h`) |
| Holtek HT-6560A/B | Active 2–15; recovery 4–17 (A) or 2–16 (B). The timing goes to `1F6h` | Yes |
| OPTi 82C611A | The registers below | Yes (optivic.sys `07DBh`) |
| Winbond W83759A | `81h`/`83h`/`85h`, timing at `88h` + 4×channel + 2×drive | Registers as DOSEIDE's; ports differ from WBIDE's |

- **Promise:** Linux sets `1F2h` bit 0 before `in 1F5h`.
- **Holtek 6560A:** its data book gives recovery `0000` = 16, `0001` = 17.
- **OPTi 82C611A** (Data Book 1.0, 1995, not kept here):
  - `1F2h`←`03h` enters (VICID 3, config enabled), `83h` leaves.
  - `1F0h` = read timing, `1F1h` = write timing: high nibble = pulse − 1, low nibble = recovery − 2. `1F6h` bit 0 picks set A or B.
  - `1F3h` bits 2, 3, 7: which drive uses A, B or the strap timing.
  - `1F6h` bits 5–4 = address setup − 1, 3–1 = DRDY delay − 2, 6 = prefetch.

## Timing tables in the drivers

These are the raw tables. Where the bit meanings aren't known, the values are given as stored and not converted to ns.

### Which chips share a timing table or format

| Group | What is shared | Evidence |
|---|---|---|
| Promise PDC20230B, PDC20230C, PDC20630 | One driver (PROMISE.SYS 3.3), the same four tables and the same code for all three chips | No branch on chip type; Douglar confirms the driver supports all three |
| UMC UM8672F | UM8672.SYS and Linux's `umc8672.c` have the same speed values: Linux's `speedtab` is UM8672.SYS's table for chip ID `A0h` on the slowest bus, at 10 of 12 speeds | Below; the Linux comments say UMC supplied the values |
| UMC UM8672F and UM85C418F | Probably the same timing-byte format (two 4-bit clock counts): the UM85C418F's register `D1h` values `33h`, `34h`, `64h`–`66h` sit in the same range as the UM8672F's `33h`–`36h` and `58h`. | Not proven: same vendor, same `108h`/`109h` access |
| ATronics 2015PL | 2015PL.SYS, DTC's DOSEIDE.SYS and Linux's `dtc2278.c` write the same two registers per drive (`00h`/`01h` primary, `02h`/`03h` secondary), with bit 5 of the first always set and bit 7 marking IORDY. The values differ: 2015PL.SYS uses per-clock tables, DOSEIDE starts at `ACh`/`11h`, and Linux writes `A0h`/`C3h` for PIO 3 and up. | Below |
| Winbond W83759A | WBIDE.EXE, DOSEIDE.SYS and Linux write the same registers (`88h` + 4×channel + 2×drive and the next one). DOSEIDE writes the fixed values `FFh`/`0Dh`; WBIDE uses its speed 0–13 table; Linux computes active/recovery clocks | The register formula matches in all three |
| Holtek HT-6560B | HTIDE.SYS and Linux: the same byte format, (recovery << 4) OR active, written to `1F6h` after four reads of `3E6h` | Linux `ht6560b` code and HTIDE `01B0h` |
| QDI QD6500, QD6580 | QD6500.SYS, qd6580.sys and Linux: the same byte format, (recovery << 4) OR active OR `08h` (Linux) | QD6500.SYS's class table holds ns pairs; Linux computes clocks |

### UMC UM8672F

From UM8672.SYS 2.1. The chip ID comes from register `D5h`: `A0h` (the value Linux checks for) or `A2h`, presumably a later revision. A bus-speed class is measured at start-up (`[2213h]`): 0 below about 27, 1 below about 36, 2 above. The thresholds are `1Bh` and `24h` in the driver's own units. Each table has 12 four-byte entries, one per speed 0–11:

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

**Jumpers.** Some UM8672F cards have jumpers for the timing, others solder bridges. The chip reads them at reset, loads the matching timing into its registers, and shows the position in register `DDh` bits 4-5. UM8672.SYS reads the same bits (`4A86h`). For a drive with no `/D` speed that is neither in its list nor Enhanced IDE (flags `[220Fh]`, `[2211h]`, `[2210h]` clear; `44E5h`, `4ED7h`), it writes the matching entry of the table at `1B75h` and says "using the jumper setting speed". Active is the high nibble + 3, cycle is active + the low nibble + 4:

| `DDh` bits 4-5 | Driver index | Timing byte (`D0h`-`D3h`, `D8h`-`DBh`) | `D6h`/`D7h` nibble | `DCh` field | ACT / CYC from the byte, clk | Douglar's list, clk | Same as speed |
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

### ATronics 2015PL

From 2015PL.SYS 3.27.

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

| Registers 0 / 1 | 32-bit, ns per dword | 36 + 2 × (reg 1 + 3) × 30, ns |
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

### Promise PDC20630

From PROMISE.SYS 3.3. These are the multiword DMA timings: the driver loads them only for a drive it runs in DMA, so PIO doesn't use them. There are four tables, chosen by a bus-speed class measured with the PIT. Each has 9 words, one per DMA level 0–8. The low byte goes to register 2n and the high byte to 2n+1.

| Class | Table | Level 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | `2A8Eh` | 04/09 | 04/08 | 04/07 | 03/06 | 02/05 | 02/05 | 02/04 | 02/04 | 02/04 |
| 2 | `2AA0h` | 05/0B | 05/0A | 05/09 | 04/08 | 03/07 | 03/06 | 03/05 | 02/04 | 02/04 |
| 4 | `2AB2h` | 05/0A | 04/09 | 04/08 | 04/08 | 04/07 | 03/06 | 03/06 | 03/05 | 03/05 |
| 8 | `2AC4h` | 06/0C | 05/0B | 05/0A | 05/09 | 05/08 | 04/07 | 03/06 | 03/05 | 03/05 |

Values are register 2n / 2n+1. Both bytes fall steadily from level 0 to level 8 and are larger for the higher classes, which fits clock counts at a faster bus. The level-to-ns mapping from the driver's IDENTIFY code is in the PIO table above.

### VIA VT82C496G

From an Award board BIOS, 04/08/97-VT496G-2A4L6F0IC-00, v4.50PG (image `1175j705.bin`, LH5-packed; the offsets below are in its unpacked 128 KB main image, which maps to E000:0000–F000:FFFF). Registers are reached through index `A8h` / data `A9h`, with two reads of `E1h` after each access (read routine `1F601h`, write `1F611h`).

**Timing (`17F8Bh`):** for drive 0 and drive 1 it takes the PIO mode, from Setup's "IDE Primary Master / Slave PIO" (CMOS `37h` bits 0–2 and 4–6: Auto, Mode 0–4) or, on Auto, from the detected drive. It writes one byte to `73h` and `74h` (drive 0) and to `78h` and `79h` (drive 1). The table depends on the bus clock code at `0:04B5h` (from the CPU clock table at `0A0A0h`: `40h` = 33 MHz, `50h` = 40 MHz, `60h` = 50 MHz, `80h` = 66 MHz):

| Bus | Table | PIO 0 | PIO 1 | PIO 2 | PIO 3 | PIO 4 |
|---|---|---|---|---|---|---|
| 33 MHz or slower | `8005h` | `A8h` (20 clk, 600 ns) | `65h` (13 clk, 390 ns) | `65h` | `31h` (6 clk, 180 ns) | `31h` |
| 40 MHz | `8000h` | (`CAh`: 24 clk, 600 ns) | `86h` (16 clk, 400 ns) | `86h` | `42h` (8 clk, 200 ns) | `42h` |
| 50 MHz or faster | `7FFBh` | (`FDh`: 30 clk, 600 ns) | `A8h` (20 clk, 400 ns) | `A8h` | `43h` (9 clk, 180 ns) | `43h` |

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

- **SiS 83C601, 83C611:** the drivers write a wait-state count (`F0h` + n − 1), not a table, so the ns depend on the bus clock.
- **VIA VT82C496G:** `PIO_TIME=` is not decoded.
- **Lion3+:** decoded: see the register table above.
- **ADD2:** the user supplies the `S/ R/ W/` bytes.
- **DTC's DOSEIDE.SYS:** its per-mode values aren't decoded yet.
- **Appian ADI/2:** FLEXIDRV's `ctime=`/`dtime=` take active and recovery times in ns, converted to clocks with the `b=` bus period. See sources/adaptec-flexidrv-2.14/notes/switches.md.

## Chips with software-adjustable timing

| Chip | Adjustable? | How it's set | Source |
|---|---|---|---|
| ATronics 2015PL | yes | per-bus-clock table (`/T:25/33/40/50`), per drive `/Dx:P3`/`P4`. DTC's driver prints `P:<pio>` per drive; its switches aren't decoded | driver, README |
| Dataworld ADD2 | yes | per drive `D0:S/xx R/xx W/xx M/xx P/xx` written by the installer's benchmark | README |
| CMD PCI-0640 | yes | `/A<MHz>` turns on per-drive tuning from IDENTIFY data; `/O<p><d><m>` overrides the mode; `/H` fast host timing | driver switch parser |
| Appian ADI/2 | yes | `ctime=` / `dtime=` (ns timings), `b=` (bus period in ns), `c=s/m` and `d=s/m` (single, multiple) | driver strings |
| Adaptec AIC-25PC10 | yes | as the ADI/2, plus DMA (`c=a`, `d=a`) | driver strings |
| Holtek HT-6560B | yes | per drive `/Dn=rt,at[,m]`: recovery 2–16, active 2–15 (bus clocks) | README |
| Lion3+ | yes | config.sys parameter; "Drive n Speed set to Mode x" | driver strings |
| OPTi 82C611A | yes | SETUPVIC: read/write pulse and recovery, address setup, DRDY in ns, 25/33 MHz | README |
| Promise PDC20630 | yes | `/D0:n` PIO level 0–8 or `A` (IORDY: speed 1, `1F4h` bit 4/5), `/M0:m` DMA level 0–8 | README |
| QDI QD6500 | yes | driver picks from a drive table (ns pairs); installer `/S /N1 /N2 /F` forces a class | driver table, qd6500i.txt |
| QDI QD6580 | yes | as QD6500, adds mode 4 and secondary-channel `/T1 /T2` | driver, README |
| SiS 83C601 | yes | wait state 1–7 (`S134XD1 n`, `S134XM1.SYS X Y`) | README |
| SiS 83C611 | yes | wait state 0–7 for each channel | README |
| UMC UM8672F | yes | `/D<n:m>` speed 0–11 | README |
| VIA VT82C496G | yes | `PIO_TIME=`, `DMA_TIME=` (and `SET_DMAM=`) | driver strings |
| Winbond W83759A | yes | speed 0–13 (ns table documented), stored in WBIDE.EXE / DEVICE.LOG | README |
| GoldStar GM82C711 | no | "self-tuning"; the code never writes a timing register | README, code |
| UMC UM82C871F | no | only standard IDE commands; F5 setup toggles multi-sector mode | code |
| DTC 805 | no | jumpers W1–W5 only | DOSEIDE.TXT, code |
| UMC UM85C418F | jumpers, with a software override | The driver overrides them only for 28 known drive models | code |
| SiS 85C407 | yes (BIOS Setup) | Setup "IDE Speed": Fast / Medium / Normal | BIOS code, Setup help text |

## Timing settings and PIO equivalents

"exact" means the ns values come from vendor docs or driver tables.
"derived" uses an assumed bus clock (stated). "not decoded" means the
settings are known but their ns values aren't yet.

### Winbond W83759A (exact, 33 MHz VL-bus, from WBIDE.TXT)

| Speed | Cycle (ns) | Clocks | PIO | WBIDE's own byte (active + recovery clocks) |
|---|---|---|---|---|
| 0 | 630 | 21 | <0 |  |
| 1 | 600 | 20 | 0.0 | `8Ch` (9 + 11), PIO 0 |
| 2 | 540 | 18 | 0.3 |  |
| 3 | 480 | 16 | 0.6 |  |
| 4 | 450 | 15 | 0.7 |  |
| 5 | 420 | 14 | 0.8 |  |
| 6 | 390 | 13 | 1.0 | `58h` (6 + 7), PIO 1 |
| 7 | 360 | 12 | 1.2 |  |
| 8 | 330 | 11 | 1.4 |  |
| 9 | 300 | 10 | 1.6 |  |
| 10 | 270 | 9 | 1.8 |  |
| 11 | 240 | 8 | 2.0 | `44h` (5 + 3), PIO 2 |
| 12 | 210 | 7 | 2.5 | `34h` (4 + 3), PIO 3 and 4 |
| 13 | 180 | 6 | 3.0 | `33h` (4 + 2) PIO 3, `24h` (3 + 3) a lone PIO 4 |

- **Clocks:** each speed is a whole number of 30 ns clocks: 21 − n for speeds 0 and 1, 18 for speed 2, 19 − n from 3 on.
- **WBIDE's bytes** (its PIO table, `30B7h`: active = high nibble + 1, read recovery = low nibble − 1) land on speeds 1, 6, 11, 12 and 13. For PIO 0 on a bus over 33 MHz it uses `FFh`, 16 + 14 = 30 clk (600 ns at 50 MHz), slower than speed 0.
- **Other bus clocks:** INSTALL.EXE 1.38 has a table each for 20, 25, 30, 40 and 50 ns clocks, all with about the same ns (speed 0 is 16 clk at 40 ns and 13 at 50). It measures the clock with data-port reads at `88h` = `00h` and `A0h`, 6 clocks apart; the limits are 22, 27, 35 and 45 ns.
- **The 30 ns table:** `8Dh 8Ch 6Ch 6Ah 5Ah 59h 58h 57h 56h 46h 45h 44h 34h 33h`, plus a speed 14 the doc leaves out: `22h`, 3 + 1 clk, 120 ns (PIO 4).
- **Its drive speed test** steps up from the stored speed with tables one recovery clock slower (`8Eh 8Dh 6Dh` …) and saves the speed that failed minus 2, or 13 if all pass.
- **WBIDE.EXE 2.06** has none of these tables: it sets the timing by PIO mode.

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

### OPTi 82C611A (exact, from optivic.txt, 33 MHz PCI examples)

| Doc example | Read pulse + recovery (ns) | Cycle (ns) | PIO |
|---|---|---|---|
| Mode 0 disk | 165 + 435 | 600 | 0.0 |
| Mode 1 disk | 125 + 258 | 383 | 1.0 |
| Mode 2 disk | 100 + 140 | 240 | 2.0 |
| Mode 3 disk | 80 + 100 | 180 | 3.0 |

SETUPVIC accepts arbitrary ns values, so in-between settings are possible.
The chip rounds them up to whole bus clocks.

### Settings known, ns not yet decoded

| Chip | Setting | What's known |
|---|---|---|
| Promise PDC20630 | DMA level 0–8 | Auto picks by IDENTIFY word 65, below |
| UMC UM8672F | speed 0–11 | Active = high nibble + 3, recovery = low nibble + 4 clk. Speed 10 is the "proper speed" for Enhanced IDE |
| SiS 83C601, 83C611 | wait state 0/1–7 | 7 by default, 2 for ≤33 MHz, 5 for >33 MHz, 1 for a DX4-100 |
| ATronics 2015PL | `P3`/`P4`, 4 bus tables | Cycle = register 1 + 3 clk. The 50 MHz table is the default |
| CMD PCI-0640 | mode 0–4 (the code rejects 5) | The driver works out the clocks from the bus MHz |
| Dataworld ADD2 | `S/ R/ W/ M/ P/` bytes | Active − 1 in the low nibble, recovery − 1 in the high one; below |
| VIA VT82C496G | `PIO_TIME=`, `DMA_TIME=` | The registers are known (its section below), the switch values aren't |
| Appian ADI/2 | `ctime=ra,rr[,wa,wr]` or `ctime=id` | Active and recovery in ns, rounded up to clocks of `b=` ns |
| Adaptec AIC-25PC10 | as the ADI/2 | As the ADI/2; DMA timing in `23h`/`24h` and `28h`/`29h` |
| SiS 85C407 | Normal / Medium / Fast | `104h` = `69h` / `67h` / `63h`; the low nibble is probably clocks. Normal is "equivalent to ISA IDE speed" |
| Lion3+ | PIO mode | |

- **Promise DMA levels:** ≤120 ns → 7, ≤140 → 6, ≤160 → 5, ≤180 → 4, ≤200 → 3, ≤220 → 2, ≤240 → 1. Only levels 7–8 set the drive to multiword DMA 1; mode 2 is never set.
- **SiS 83C601** (Douglar's card): wait states 7, 4, 3, 2, 1 and 0 all gave 412 ns a word and 609 a dword. Only the first write after boot changed it, from 832 ns.
- **ADD2:** R → `80h`/`82h` (read), W → `81h`/`83h` (write), M → `84h` (shared), P → `87h`, S = SET MULTIPLE block size.
  - P bits: 0 = read ahead, 1 = posted write, 2 = no read wait state, 3 = write wait state (polarity unconfirmed), 4 = 32-bit. The driver itself acts on bits 0 and 4 only.
  - See sources/dataworld-add_ide-sys-1.03/notes/switches.md.
- **ADI/2 and AIC-25PC10 switches:** see sources/adaptec-flexidrv-2.14/notes/switches.md.
