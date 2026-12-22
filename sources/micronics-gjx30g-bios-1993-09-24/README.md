# micronics-gjx30g-bios-1993-09-24

**Status:** in progress. Only the local-bus IDE setup code (`E0ACh`–`E2A5h`) has been examined.

## What it is

- **Device / hardware:** Micronics GJX30G motherboard with an onboard SiS 85C407 (rebranded as the Micronics MIC491): an ISA bus buffer and peripheral controller that buffers the IDE signals, not a dedicated VL-bus IDE controller
- **Vendor:** Micronics. The BIOS is Phoenix-based and carries the string "Gateway 2000 Local Bus BIOS" (at `E079h`)
- **Version:** 09-24-93 (from the file name). Phoenix SETUP Utility 1.00
- **Type:** system BIOS
- **CPU / architecture:** x86 real mode

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| Micronics_GJX30G-04P_09-24-93.BIN | 131072 | `5dc00203cacdfbe706f9cefd1292cdb1ad264080f0a811932a96e227ffdfc742` |

- **Source:** BIOS image supplied by Douglar
- **Load address:** 128 KB image. Offsets below are file offsets
- **Entry point(s):** local-bus setup routine at `E0ACh` (the source fragment calls it `set_lbus_config`)

## Tools used

- NASM 3.02 `ndisasm -b16`, on the range only: [disasm/ide-setup-E0AC.raw.lst](disasm/ide-setup-E0AC.raw.lst)
- The image's slack space at `12200h`–`13200h` holds leftover assembler source text and symbol names (`SET_LBUS_*`, `IDE_SPEED_DEF`, `IDE_SPEED_A`, `IDE_SPEED_B`, `HARD_SETUP`, `CHK_311_BASE`). Its comments confirm the reading below

## Summary of findings

See [notes/ide-setup.md](notes/ide-setup.md).

- The IDE timing is set by the BIOS, from the Setup option **IDE Speed: Fast / Medium / Normal**. There is no DOS driver.
- The config registers are at ports `102h`–`106h`, opened by writing `7Fh` to port `9Ch` and closed by writing `FFh` to it. This is like MCA "card setup", with `9Ch` as the slot select.
- Register `104h` holds the IDE speed: `63h` Fast, `67h` Medium, `69h` Normal.
- There's no chip detection. The BIOS knows the chip is on the board. It only checks whether another IDE controller already answers at `1F0h` before it turns the onboard one on.

## Open questions

- Is register `105h` a second-drive timing? The leftover source writes the speed to both `[si+2]` (`104h`) and `[si+3]` (`105h`). The built code only writes `104h`, and the CMOS defaults put `69h` in both.
- What are the bit fields of the speed byte? The upper nibble is always `6`. The lower nibble is 3, 7 or 9, which is probably a clock count. No ns values are known.
- The rest of `102h`, `103h` and `106h` aren't decoded. `103h` bits come from CMOS `28h`/`29h`.
