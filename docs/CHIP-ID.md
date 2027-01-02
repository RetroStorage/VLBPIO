# How to identify each controller chip

These are the checks IDETEST, VLBPIO, HARDTIME and QUAKECPY run
(`common/detect.c`). They cover the VL-bus only, not PCI.

**Risk:**

- **R:** only reads ports.
- **I:** uses the IDE ports (`1F0h`–`1F7h`, `3F6h`). Harmless when no drive command is running.
- **X:** writes to other ports, which another card may be using.

## Chips you can identify

| Chip | Risk | Do this | It is this chip if |
|---|---|---|---|
| Adaptec AIC-25PC10 | X | As the Appian ADI/2 | The ID is `38h` or higher |
| Appian ADI/2 | X | At each base `AD4h`, `34h`, `B4h`: write `30h`, `31h` … `3Bh` to the base, reading it back each time | One value (the ID) reads back and the next one doesn't, and the ID is below `38h` |
| ATronics 2015PL | X | Write `55h`, then `AAh`, to register `01h` through index `E0h` / data `E4h`, then `B0h`/`B4h`. Read `3F6h` between accesses | Both values read back |
| CMD PCI-0640 | X | Read register `50h` through index `178h` / data `17Ch`, then `78h`/`7Ch`. Write `BDh` to register `5Bh` | `50h` isn't `00h` or `FFh`, its bit 5 is clear at `178h` or set at `78h`, its bits 1–0 (the revision) are 1–3, and `BDh` reads back |
| Dataworld ADD2 | X | At each base `100h`, `140h`, `180h`, `1C0h`: write `85h` to the base, `0Ah` to base+1, `85h` to the base, then read base+1 | It reads `41h`. On a genuine part register `17h` reads `B5h` |
| Holtek HT-6560A | X | Four times: write `00h` to `3E6h`, then read it | It wasn't `FFh` to begin with, reads non-zero three times, then `00h` |
| Holtek HT-6560B | X | As the HT-6560A | It wasn't `FFh` to begin with, bits 0–5 aren't all set three times, then all are |
| Lion3+ | I | Read `1F3h`, `1F2h`, `3F6h` twice, `1F2h` twice. Then, through index `1F0h` / data `1F1h`, write `AAh` to register 2 and `55h` to register 3. Read `1F5h` to leave | Both values read back, and register 5 bits 7–5 are `011` |
| OPTi 82C611 | I | As the 82C611A | As the 82C611A, and `1F5h` bits 6–5 are 0 in config mode. None seen yet |
| OPTi 82C611A | I | Write `C0h` to `1F3h` and `3Ch` to `1F2h`; `1F3h` must still read `C0h`. Read `1F1h` twice as a word, write `03h` to `1F2h`, read `1F3h`, write `83h` to `1F2h` to leave | In between, `1F3h` reads neither `C0h` nor `03h`; afterwards it reads `C0h` again |
| Opus VIC1 (probably also the ProChip PR4030) | X | As the VIC3 | As the VIC3: the check can't tell them apart |
| Opus VIC3 | X | At each index port `26h`, `2Ah`, `2Eh`, `34h` (data at index + 1), for n = 0–7: write `50h` + n, then `58h` + n, to the index port | Register `0Fh` bits 7–3 are `00001` and stay so when written, and register `01h` keeps what is written |
| Promise PDC20230C | I | Read `1F5h`, set `1F2h` bit 7, then read `1F2h`, `3F6h` twice and `1F2h` three times. Read `1F5h` to leave | `1F2h` bit 7 is set on the first read and clear on the last, and the PDC20630's check fails |
| Promise PDC20630 | I | As the PDC20230C. Then set `1F4h` bit 3, leave, and write `05h`, then `02h`, to `1F8h` | As the PDC20230C, and `1F8h` bits 2–0 read back each value |
| QDI QD6500 | R | Read `31h`, then `B1h` | Bits 7–4 are `C`; bit 1 is clear at `31h`, set at `B1h` |
| QDI QD6580 | R | Read `31h`, then `B1h` | Bits 7–4 are `A` or `5`; bit 1 is clear at `31h`, set at `B1h` |
| SiS 83C601 | I | As the 83C611 | As the 83C611: the check can't tell them apart. Reads later in the setting sequence differed, in one run on each chip |
| SiS 83C611 | I | Read `1F3h`, then `1F2h` four times. Write `F3h` to `1F2h` and read it | It reads `D3h` |
| SiS 85C407 | X | Read registers `50h`–`5Ah` of the chipset through index `22h` / data `23h`. Then write `7Fh` to `9Ch`, read `104h`, write `FFh` to `9Ch` | The chipset registers aren't all `FFh` or all equal, and `104h` reads `69h`, `67h` or `63h`. Untested on a board |
| UMC UM8672F | X | Write `5Ah` to `108h` (unlock), then `D5h`; read `109h`; write `A5h` to `108h` (lock) | It reads `A0h` or `A2h` |
| VIA VT82C496G | X | Write `00h` to `A8h`, read `E1h` twice as a delay, read `A9h` | Bits 7–4 are `7` or `9`. Register `71h` bit 0 says whether its IDE is on |
| VIA VT83C461 | X | Write `03h` to `F0B4h` (open), `07h` to `F0B8h`, `FFh` to `F0BCh`; read `F0BCh`; write `04h` to `F0B4h` (close) | It reads `03h` |
| Winbond W83759A | X | At each base `4B0h`, `5B0h` … `FFB0h`, then `430h`, `530h` … `FF30h`: write `63h`, `62h`, `61h`, `60h` to the base, reading base+0Ch each time | One of them reads back. Register `80h` bit 7 (index base+4, data base+8) is set, or the card's straps have it in W83759 mode. Register `87h` bits 3–0 are the revision |

## Chips you can't identify

Pick these by hand from IDETEST's or HARDTIME's card list.

| Chip | Why |
|---|---|
| Chaintech CT9000 | No check known |
| DTC 805 | No registers: timing is set by jumpers |
| GoldStar GM82C711 | No registers: its driver uses only the IDE ports |
| GoldStar GM82C712 | As the GM82C711 |
| Mach Speed GTK6189 | No check known |
| PiC 1288A-125 | No check known |
| Promise PDC20230B | No config mode. The published check (write `55h` to `1F2h`; the third read in a row gives `00h`) failed on the card tested: it read `55h` every time |
| QDI Vision 5500 | No check known |
| Tans TS8310 | No check known |
| Tans TS8310A | No check known |
| UMC UM82C871F | No registers. Its driver only checks that 32-bit reads work, which any 32-bit card passes |
| UMC UM85C418F | Its registers can't be read: `109h` returns the last byte on the bus |
| Winbond W83759F | No registers: timing is set by straps |

## Rules for every check

- **Turn interrupts off** for each unlock, and put no other port access inside it.
- **Put back what you wrote:** the IDE ports, the test registers and the ID port.
- **Stop at the first match.** Only one of these cards is ever fitted.
- **Run the surest checks first:** QD6500/QD6580, ADI/2, VT83C461, VT82C496G, CMD PCI-0640, ADD2, UM8672F, Holtek, Lion3+, SiS 83C601/83C611, OPTi, Promise, Opus, Winbond, 2015PL, SiS 85C407.

Some chips need more care:

- **ADI/2:** skip base `34h` when `35h` reads the same as `21h` and `B5h` the same as `A1h`. There the ports are copies of the interrupt controller. The ID is set by jumpers to `30h`–`33h`, and base `AD4h` came with revision B.
- **2015PL:** any latch passes this check, so skip `B0h`/`B4h` when a VT83C461, a Winbond or a QDI chip is there.
- **Holtek:** the chip takes the next writes to `3E6h` and `1F6h` as its settings. Write a full set, then read `1F7h`: `3Ch` and `EFh` on the HT-6560B, `07h` and `FFh` on the HT-6560A, or the timing it had.
- **Opus:** the index ports can be copies of the interrupt controller. After each access set it up again: `FFh` to `21h`; `11h` to `20h`; `08h`, `04h`, `01h` to `21h`; then its old mask. If register `0Fh` reads `09h`, the chip is already unlocked.
- **SiS 83C601 and 83C611:** the check can leave the chip slower. Write its timing again afterwards.
- **UM8672F:** if the first read fails, unlock, write `D5h` to `108h` and `109h` 511 times, and read again.
- **VT83C461:** use the full 16-bit ports. `B4h`–`BCh` also reach the board's second interrupt controller.

## Where each check comes from

Offsets are in the driver's raw listing.

| Chip | Source | Offsets |
|---|---|---|
| Adaptec AIC-25PC10 | [FLEXIDRV.SYS](../sources/adaptec-flexidrv-2.14/) | `3BF7h`, `3A8Eh`, `3B42h` |
| Appian ADI/2 | [FLEXIDRV.SYS](../sources/adaptec-flexidrv-2.14/) | `3BF7h`, `3A8Eh`, `3B42h` |
| ATronics 2015PL | [2015PL.SYS](../sources/atronics-2015pl-sys-3.27/); [DOSEIDE.SYS](../sources/dtc-doseide-2.1a/), at `B0h` only | `2300h`, `35BCh`, ports at `0AA7h`/`0AA9h`; `4156h` |
| CMD PCI-0640 | [CMD640X.VL](../sources/cmd-cmd640x-vl-2.09/) | `4173h` |
| Dataworld ADD2 | [ADD_IDE.SYS](../sources/dataworld-add_ide-sys-1.03/) | `1523h`, `12ABh` |
| GoldStar GM82C711 | [GS_DOS.SYS](../sources/goldstar-gs_dos-1.21/) | `0564h` |
| Holtek HT-6560A | [HTIDE.SYS 1.80](../sources/holtek-htide-1.80/) | `2F54h` |
| Holtek HT-6560B | [HTIDE.SYS 2.41](../sources/holtek-htide-2.41/) | `2F54h` |
| Lion3+ | [LION3.SYS](../sources/lion3-lion3/) | `1393h`, `1241h`–`1266h` |
| OPTi 82C611A | [optivic.sys](../sources/opti-optivic-1.0/) | `07DBh`, `07FFh` |
| Opus VIC1 | [VICMAIN.BIN 3.00](../sources/opus-vicx-3.00/); [VIC3_BLK.SYS 3.01](../sources/opus-vicx-3.01/) | `1C15h`, `148Eh`; `21E1h` |
| Opus VIC3 | [VICMAIN.BIN 3.00](../sources/opus-vicx-3.00/); [VIC3_BLK.SYS 3.01](../sources/opus-vicx-3.01/) | `1C15h`, `148Eh`; `21E1h` |
| Opus VIC1, as the ProChip PR4030 | PR4030.EXE 1.6, which checks registers `01h` and `02h` only | `2159h` |
| Promise PDC20230B | [PROMISE.SYS](../sources/promise-vg4-3.3/), which never runs it; Petr Soucek, ryston.cz/petr/vlb (2000) | `2D3Bh` |
| Promise PDC20230C | [PROMISE.SYS](../sources/promise-vg4-3.3/) | `0AD4h` (unlock), `0AA8h` (leave) |
| Promise PDC20630 | [PROMISE.SYS](../sources/promise-vg4-3.3/); Petr Soucek for `1F8h` | `0AD4h` (unlock), `0AA8h` (leave) |
| QDI QD6500 | [QD6500.SYS](../sources/qdi-qd6500-2.4/) | `1AACh` |
| QDI QD6580 | [qd6580.sys](../sources/qdi-qd6580-3.7/) | `1FB2h` |
| SiS 83C601 | [S134XM1.SYS](../sources/sis-s134xm1-sys-2.0/) | `09DDh` |
| SiS 83C611 | [SIS611.SYS](../sources/sis-sis611-2.11/) | `0C14h` |
| SiS 85C407 | [GJX30G board BIOS](../sources/micronics-gjx30g-bios-1993-09-24/). It has no check of its own: ours uses the registers it sets | `788Fh`, `E0DAh`, `E203h` |
| UMC UM82C871F | [driver](../sources/umc-um82c871-idedrv/), [card BIOS](../sources/umc-um82c871-bios/) | `0F2Eh`, `00BDh` |
| UMC UM85C418F | UM85C418F.SYS | `12A0h` |
| UMC UM8672F | [UM8672.SYS](../sources/umc-um8672-2.1/) | `49A8h`, `4A1Fh` |
| VIA VT82C496G | [VIAIDE.SYS 4.02](../sources/via-viaide-4.02/) | `1B31h` |
| VIA VT83C461 | [VIA's driver 1.5](../sources/via-viaide-1.5/) | `15F8h` |
| Winbond W83759A | [WBIDE.EXE](../sources/winbond-wbide-exe/); [DOSEIDE.SYS](../sources/dtc-doseide-2.1a/), at `5B0h` only, revision `0Bh` or later | `21C7h`–`223Ah`; `401Eh` |

## Licence

Written in 2026 by Douglar. To the extent possible under law, the author
has dedicated all copyright and related rights in this document to the
public domain worldwide, under CC0 1.0
(https://creativecommons.org/publicdomain/zero/1.0/). It is distributed
without any warranty.
