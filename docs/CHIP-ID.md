# How each driver identifies its controller chip

This file is extracted from the raw listings. Addresses are load-image offsets in each
target's listing. These sequences are what `common/detect.c` implements (IDETEST's and VLBPIO's probes).

Only the VL-bus probes are listed. Where a driver also searches PCI
(through the PCI BIOS or config ports `CF8h`/`CFCh`), that part is left
out. IDETEST doesn't scan PCI either.

Risk class (used by IDETEST's probes):

- **R**: read-only.
- **I**: uses the standard IDE task-file ports (1F0h–1F7h, 3F6h) in a vendor
  "config mode" sequence. Harmless if no drive command is in progress.
- **X**: writes to non-IDE ports. Another card may decode those ports.

| Chip (target) | Class | Sequence | Where |
|---|---|---|---|
| QDI QD6500 / QD6580 ([qdi-qd6500-2.4](../sources/qdi-qd6500-2.4/), [qdi-qd6580-3.7](../sources/qdi-qd6580-3.7/)) | R | Read config register at `31h` (base 30h) or `B1h` (base B0h). Upper nibble `C0h` = QD6500, `A0h` or `50h` = QD6580. Bit 3 set = disabled | 6500: `1AACh`; 6580: `1FB2h` |
| VIA VT83C461 ([via-viaide-1.5](../sources/via-viaide-1.5/)) | X | `out F0B4h,03h` (open); `out F0B8h,07h`; `in F0BCh` (saved); `out F0BCh,FFh`; `in F0BCh` must be `03h`; saved value back; `out F0B4h,04h` (close) | `15F8h` |
| VIA VT82C496G, IDE built into the Pluto chipset; also the MIO V2 card ([via-viaide-4.02](../sources/via-viaide-4.02/), 3.12 the same) | X | `out A8h,00h`; two `in E1h` (delay); `in A9h`; upper nibble `70h` or `90h`. Then register `71h` bit 0 must be set | `1B31h` |
| Holtek HT-6560B ([holtek-htide-2.41](../sources/holtek-htide-2.41/)) | X | `v=in 3E6h`, absent if `FFh`. Three times: `out 3E6h,0`, `r=in 3E6h`, need `(~r & 3Fh) != 0`. Fourth time need `(~r & 3Fh) == 0`. Restore `v` on failure | `2F54h` |
| Holtek HT-6560A ([holtek-htide-1.80](../sources/holtek-htide-1.80/)) | X | `v=in 3E6h`, absent if `FFh`. Three times: `out 3E6h,0`, `r=in 3E6h`, need `r != 0`. Fourth time need `r == 0`. Then `out 3E6h,07h` (config `05h` OR `02h`). The same four rounds as the 6560B with a different test | `2F54h` |
| CMD PCI-0640 ([cmd-cmd640x-vl-2.09](../sources/cmd-cmd640x-vl-2.09/)) | X | `out 178h,50h`; `v=in 17Ch`; need `v` not `00h`/`FFh` and bit 5 set (else try `78h`/`7Ch`). Then write `BDh` to register `5Bh`, read it back, write `00h`. Chip revision = `reg50 & 3` (≥1). The driver runs this only after its PCI search fails | `4173h` |
| ATronics 2015PL ([atronics-2015pl-sys-3.27](../sources/atronics-2015pl-sys-3.27/)) | X | Index port `E0h`, data `E4h`, then the alternate pair `B0h`/`B4h` (variables at `0AA7h`/`0AA9h`, order at `35BCh`), reading `3F6h` between accesses; write a value and compare the readback. Also sold as the DTC 803 | `2300h`, `35BCh` |
| DTC DOSEIDE ([dtc-doseide-2.1a](../sources/dtc-doseide-2.1a/)) | X | Run only after its PCI search finds nothing. **1** `B0h` = DTC 803 / ATronics 2015PL: write `05h` to register 0 and `0Ah` to register 1 (index `B0h`, data `B4h`), need both back (`050Ah`) → names the board "2278S". If that fails the name becomes "EIDE Ultima" (no programmable chip). **2** Winbond W83759(A)F at `5B0h` (the same check as WBIDE, at one base only): `out 5B0h,63h`; `out 5B4h,65h`; need `in 5BCh == 63h`, then register `87h` (`5B4h`/`5B8h`) low nibble ≥ `0Bh` → "2278E Rev W". There is no probe for the DTC 805 (2278VL), whose timing is set by jumpers W1–W5 | `4156h`, `401Eh` |
| Dataworld "ADD2" ([dataworld-add_ide-sys-1.03](../sources/dataworld-add_ide-sys-1.03/)) | X | For base in `100h,140h,180h,1C0h`: `out base,85h`; `out base+1,0Ah`; `out base,85h`; `in base+1 == 41h`. Genuine part: register `17h == B5h` | `1523h`, `12ABh` |
| OPTi 82C611 / 82C611A ([opti-optivic-1.0](../sources/opti-optivic-1.0/)) | I | `out 1F3h,C0h`, must read back `C0h`. Then (cli) `in 1F1h` ×2 (word), `out 1F2h,03h` (config mode), `r=in 1F3h`, `out 1F2h,83h` (exit). OPTi present if `r != C0h` | `07DBh`, `07FFh` |
| SiS VL-IDE ([sis-s134xm1-sys-2.0](../sources/sis-s134xm1-sys-2.0/)), also SIS611.SYS ([sis-sis611-2.11](../sources/sis-sis611-2.11/)) | I | (cli) `in 1F3h`; `in 1F2h` ×4; `out 1F2h,F3h`; need `in 1F2h == D3h` | S134XM1 `09DDh`; SIS611 `0C14h`. SIS611 also reads PCI `1039:0601` at bus 0 device 1 (`12A8h`), but only sets a flag at `[50Eh]` that nothing reads |
| Lion3+ ([lion3-lion3](../sources/lion3-lion3/)) | I | Enter: (cli) `in 1F3h`, `in 1F2h`, `in 3F6h` ×2, `in 1F2h` ×2. Register write: `out 1F0h,idx` then `out 1F1h,val`. Register read: `out 1F0h,idx` then `in 1F1h`. Write reg2=`AAh`, reg3=`55h`; need readbacks and `(reg5 & E0h) == 60h`. Exit: `in 1F5h`, sti | `1393h`, `1241h`–`1266h` |
| Appian ADI/2 = Adaptec AIC-25VL01 = Cirrus CL-PD7220, and AIC-25PC10 ([adaptec-flexidrv-2.14](../sources/adaptec-flexidrv-2.14/)) | R (first step), X (ID) | Compare `in B5h`/`in 35h` with the PIC masks `in A1h`/`in 21h`. Equal means the ports only alias the PIC, so no chip at `34h`. The driver goes on to change the PIC mask and recheck. Then the ID echo (`3A8Eh`): for each base `0AD4h`, `34h`, `B4h` (the `34h` base only after the PIC-alias check), write `30h`, `31h` … `3Bh`. The ID is the value that reads back while the next one does not; a plain latch echoes both. ID `38h` or higher = AIC-25PC10 in VL-bus mode, lower = AIC-25VL01. The driver stores the chip type at `[423Ch]` (0 = 25VL01, 1 = 25PC10 VL-bus, 2 = 25PC10 PCI). The PCI 25PC10 is Appian `1097:0038` (not covered here). Per Petr Soucek's ADI/2 page, the ID is set by jumpers to `30h`–`33h`; the index register is at base+4 and the data register at base+8, and base `0AD4h` was added in revision B silicon. The `adi2` probe runs the ID echo | `3BF7h`, `3A8Eh`, `3B42h` |
| Winbond W83759(A)F ([winbond-wbide-exe](../sources/winbond-wbide-exe/)) | X | Scan bases `4B0h`, `5B0h`, … `FFB0h`, then `430h`, `530h`, … in steps of `100h`. At each base write `63h`, `62h`, `61h`, `60h` to base+0 and look for the same value at base+0Ch. On a hit: index base+4 ← `87h`, data base+8 low nibble = chip revision (WBIDE adds `37h` to print it as a letter, `0Ah` → 'A'); register `80h` bit 7 must be set or the chip is treated as absent. DOSEIDE runs the same test at `5B0h` only and needs revision ≥ `0Bh` | `21C7h`–`223Ah` |
| Promise PDC20230B / 20230C / 20630 ([promise-vg4-3.3](../sources/promise-vg4-3.3/)) | I | `in 1F5h`; `1F2h` ← (`in 1F2h` OR `80h`); (cli) `in 1F2h`; `in 3F6h` ×2; `in 1F2h` ×3. Bit 7 of the last `1F2h` read clear = config mode entered (Promise present). Bit 7 still set = no Promise; write `1F2h` & `7Fh` back. Passes on the PDC20230-C and PDC20630. In config mode `1F3h` holds the speed (bits 3–5 master, 0–2 slave) and `1F4h` holds enable bits. `in 1F5h` leaves config mode. **20630 vs 20230-C:** in config mode set `1F4h` bit 3; on a 20630 a read of `1F8h` returns the index just written in bits 0–2. **PDC20230-B** (no config mode): write `55h` to `1F2h` and read it three times back to back; the B returns `00h` on the third read, other controllers `55h`. On Douglar's PDC20230-B it read `55h` all three times, so the probe doesn't make this check. The B and the 20630 checks come from Petr Soucek, ryston.cz/petr/vlb (2000). The B check is also in PROMISE.SYS at `2D3Bh`, but nothing jumps to it | `0AD4h` (unlock), `0AA8h` (exit), `2D3Bh` (B check, unreached) |
| UMC UM8672 ([umc-um8672-2.1](../sources/umc-um8672-2.1/)) | X | `out 108h,5Ah` (unlock); `out 108h,D5h`; `in 109h` must be `A0h` or `A2h`; `out 108h,A5h` (lock). Long delays between the steps. Fallback: `D5h` to `108h` and `109h` 511 times, then the same read | `49A8h`, `4A1Fh` |
| Opus VIC-X, Op VIC1 and Op VIC3 ([opus-vicx-3.00](../sources/opus-vicx-3.00/), [opus-vicx-3.01](../sources/opus-vicx-3.01/)) | X | For index port in `26h`, `2Ah`, `2Eh`, `34h` (data at index + 1) and card n = 0-7, with interrupts off and the 8259 masked: unless reg `0Fh` reads `09h` (already open), `out idx,50h+n`; `out idx,58h+n` (unlock). Reg `0Fh` AND `F8h` must be `08h` and keep its value when written; reg `01h` must read back what is written. Afterwards the 8259 is initialised again (`out 21h,FFh`; ICW1 `11h` to `20h`; `08h`, `04h`, `01h` to `21h`) and its mask put back, since those ports alias it | VICMAIN `1C15h`, `148Eh`; VIC3_BLK `21E1h` |
| UMC UM82C418 | – | **None.** The driver unlocks with `5Ah` to `108h` and writes register `D1h` through `109h`; it reads nothing back. On Douglar's card `109h` returned the last byte on the bus, so the chip can't be found this way | `12A0h` |
| SiS 85C407, sold as the Micronics MIC491 ([micronics-gjx30g-bios-1993-09-24](../sources/micronics-gjx30g-bios-1993-09-24/)), onboard | – | **None.** The system BIOS knows the chip is on the board. It only writes `55h` to `1F4h` and reads it back. If that works, another IDE controller is already at `1F0h`, so it leaves the onboard IDE off. No ID is read from the chip or from its `9Ch`/`102h`–`106h` setup window | BIOS `E203h` |
| SiS 85C407 / MIC491, the probe's own check (no driver does this) | X | Companion chipset: `out 22h,50h`…`5Ah`, `in 23h`: the SiS 85C461/471 registers the GJX30G BIOS loads; not all `FFh`, not all equal. Then `out 9Ch,7Fh`; `in 102h`…`106h`; `out 9Ch,FFh`: `104h` must be `69h`, `67h` or `63h`. Untested: the window may be write-only | BIOS `788Fh`, `E0DAh` |

| UMC UM82C871 ([umc-um82c871-idedrv](../sources/umc-um82c871-idedrv/), [umc-um82c871-bios](../sources/umc-um82c871-bios/)) | – | **None.** The chip has no registers to read. The driver and the card BIOS (same code) send IDENTIFY to the primary master twice, read it once with `rep insw` and once with 32-bit `rep insd`, and compare the 512 bytes; "VESA Card Error !!" if they differ. Any VL-bus controller with a 32-bit data path passes, so it isn't an ID | driver `0F2Eh`, BIOS `00BDh` |

| GoldStar GM82C711 / GM82C712, CompassLab CL3202 ([goldstar-gs_dos-1.21](../sources/goldstar-gs_dos-1.21/)) | – | **None.** GS_DOS.SYS (device name `CL32_DOS`) touches only the IDE task file, `3F6h` and the PIC masks. INIT fails ("cannot be installed") only when the BIOS disk count at `0:0475h` is 0, IDENTIFY gives no data, or SET MULTIPLE fails | `0564h` |

## Not yet found

The ID logic for the SiS S134XD1 TSR hasn't been found yet. Look for it in the next in-depth pass
on each of those drivers.

## Licence

Written in 2026 by Douglar. To the extent possible under law, the author
has dedicated all copyright and related rights in this document to the
public domain worldwide, under CC0 1.0
(https://creativecommons.org/publicdomain/zero/1.0/). It is distributed
without any warranty.
