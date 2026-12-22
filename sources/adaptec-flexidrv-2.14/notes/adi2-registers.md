# Appian ADI/2 / Adaptec AIC-25VL01 / Cirrus CL-PD7220 registers

## Sources

- **The register list:** Petr Soucek's ADI/2 page (originally on ryston.cz, edited by Tomáš Slavotínek), summarised here in our own words.
- **The code addresses:** FLEXIDRV.SYS 2.14.

## Names and boards

The same VL-bus IDE controller is sold as the Appian ADI/2, the Cirrus Logic CL-PD7220 and the Adaptec AIC-25VL01. FLEXIDRV also drives the AIC-25PC10, which works in VL-bus mode or as the PCI device Appian `1097:0038`.

Boards it is used on, per the page:
- Reply PowerBoard 50/70 and 60/65/80
- IWILL SIDEjr L
- Acculogic sIDE4-VL

## Ports

| Set | ID | Index | Data | Note |
|---|---|---|---|---|
| Standard | `0B4h` | `0B8h` | `0BCh` | |
| Alternate | `034h` | `038h` | `03Ch` | |
| Rev B silicon | `0AD4h` | `0AD8h` | `0ADCh` | |

The set is chosen by jumpers.

**Reading the ID:** the ID can be read from the ID port. It is set by jumpers to `30h`–`33h`.

**How FLEXIDRV finds it (`3A8Eh`):** it writes `30h`…`3Bh` to the ID port and takes the value that reads back while the next one doesn't. An ID of `38h` or higher is treated as a 25PC10.

**How FLEXIDRV accesses a register (`3DD1h`):**
1. Write the chip's ID to the ID port.
2. Write the register number to the index port.
3. Read or write the data port: a byte on the 25VL01, a word on the 25PC10.

The tables at `39F0h` / `39F6h` / `39FCh` hold the three port sets in the order rev B, alternate, standard.

## Registers

| # | Name | Bits |
|---|---|---|
| 1 | Configuration | 0 enable chip; 1 data in first T2; 2 / 3 zero-wait (LRDY# in T2) reads / writes; 4 read-ahead always on; 5 IDE command monitoring; 6 config ready; 7 fast switch |
| 2 | 8-bit data timing | 7–4 active clocks, 3–0 recovery clocks |
| 3 | Drive 0 read timing | 7–4 active clocks, 3–0 recovery clocks |
| 4 | Drive 0 write timing | 7–4 active clocks, 3–0 recovery clocks |
| 5 | Drive 0 read-ahead count | low 8 bits |
| 6 | Drive 0 read-ahead control | 1–0 high count bits; 7 enable read-ahead |
| 7 | Drive 0 control | 1–0 address setup clocks before DIOR#/DIOW# |
| 8–12 | Drive 1 | as 3–7 |
| 13 | Revision (read-only) | chip revision |
| 14 | Read-ahead counter (read-only) | debug |
| 15 | Mode | 0 enable reading `3F7h`; 1 zero wait state for reads |

**After detection** (`3B01h`–`3B1Ah`), FLEXIDRV selects register 1 and keeps bit 0 (chip enabled) at `[4240h]`. In PCI mode it reads the same bit from config register `40h`.

## Default register image (25VL01)

**Where it comes from:** `3B74h` loads the chip at init. It writes registers 15 down to 1 from an image picked by chip type.

**The per-type tables:**
- `4381h`: the image addresses.
- `4387h`: the entry shifts.
- `438Ah`: the register counts.

| Chip type | Image | Entry | Registers |
|---|---|---|---|
| 0: 25VL01 | `4242h` | 2 ASCII hex digits | 15 |
| 1: 25PC10, VL-bus | `4262h` | 2 ASCII hex digits | 41 (`29h`) |
| 2: 25PC10, PCI | `42B4h` | 4 ASCII hex digits | 41 (`29h`) |

`3CF6h` turns each pair of digits into a byte. `3CDEh` converts each digit.

**The 25VL01 image** is the string `217b7b7b0082017b7b008201010000`:

| Register | Value | Meaning |
|---|---|---|
| 1 | `21h` | Chip enabled, IDE command monitoring on |
| 2 | `7Bh` | 8-bit timing: 7 active + 11 recovery clocks |
| 3, 4 | `7Bh` | Drive 0 read and write timing, the same |
| 5, 6 | `00h`, `82h` | Drive 0 read-ahead on, count `200h` (one sector) |
| 7 | `01h` | Drive 0: 1 address setup clock |
| 8–12 | As 3–7 | Drive 1 |
| 13 | `01h` | Read-only (revision), but written anyway |
| 14 | `00h` | Read-only (read-ahead counter) |
| 15 | `00h` | Mode: `3F7h` reads off, no zero-wait reads |

Afterwards the `ctime=`/`dtime=` values (or the mode picked from IDENTIFY) overwrite the timing registers, and `floppy` changes register 15.

**The 25VL06:** the banner for chip type 0 says "25VL06" (`190Dh`), while that type's init and "IS DISABLED" messages say 25VL01. The driver never reads the revision register, so it can't tell a 25VL06 from a 25VL01, and both get the image above.

## Still to do

- **Switch mapping:** done; see [switches.md](switches.md). The address setup in registers 7/12 isn't set from the switches.
- **PIO equivalents:** with that mapping, active plus recovery clocks at the bus clock would give PIO equivalents for `docs/TIMING.md`.
