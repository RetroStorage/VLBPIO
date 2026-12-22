# SiS 85C407 (Micronics MIC491) local-bus IDE setup (BIOS routine at `E0ACh`)

The MIC491 is a rebranded SiS 85C407, an ISA bus buffer and peripheral controller. It isn't a dedicated VL-bus IDE controller: for IDE it acts as a dumb bus buffer (Douglar, 2026-11-14).

Offsets are file offsets in the 128 KB image. CMOS reads go through the
helper at `E32Ah` (`out 70h,index`; `in al,71h`).

## Register access

| Step | Code | Notes |
|---|---|---|
| Open setup window | `out 9Ch,7Fh` (`E0DAh`, `E251h`) | The source comment says "set port 102-106" |
| Write registers | `out 102h`…`106h`, one byte each from a 5-byte buffer at `[si]` (`E257h`–`E27Ch`) | Long `jmp $+2` delay chains and `out EDh` between writes |
| Close setup window | `out 9Ch,FFh` (`E27Fh`) | |

At `E0DEh` the routine first clears `103h` and `106h` and writes `10h` to `102h`. That leaves IDE off with flash write enabled.

## Buffer layout (ports `102h`–`106h`)

| Offset | Port | What the BIOS puts there |
|---|---|---|
| `[si+0]` | `102h` | Bit 4 always set ("set flash memory write"). Bit 0 set when the onboard IDE is turned on |
| `[si+1]` | `103h` | Bits from CMOS `29h` (bits 4–5 → bits 0–1 plus bit 4; bits 6–7 → bits 2–3 plus bit 5). Not decoded |
| `[si+2]` | `104h` | **IDE speed** (below) |
| `[si+3]` | `105h` | Left at 0 by the built code. CMOS defaults: `69h` |
| `[si+4]` | `106h` | 0, 1 or 2 from CMOS `28h` bits 6–7. Not decoded |

## IDE enable and speed (`E1EFh`–`E236h`)

1. Wait for `1F7h` bit 7 (BSY) to clear.
2. Write `55h` to `1F4h` and read it back. **If it reads back, another IDE controller already answers at `1F0h`, so the onboard IDE stays off** and the speed is not set.
3. Otherwise set `102h` bit 0 and pick the speed from CMOS `34h` bits 2–3:

| Setup "IDE Speed" | CMOS `34h` & `0Ch` | `104h` |
|---|---|---|
| Medium | `00h` | `67h` |
| Fast | `04h` (also `0Ch`) | `63h` |
| Normal ("equivalent to ISA IDE speed") | `08h` | `69h` |

How the names were matched:
- The Setup choice strings are stored in the order Medium, Fast, Normal (`1EDDh`). Taking those as choices 0, 1 and 2 gives the table above.
- The leftover source comment says `63h` is "set IDE speed fast".
- The CMOS-invalid defaults use `69h`, the safe Normal setting.

## CMOS-invalid defaults (`E11Eh`)

If CMOS `0Eh` (diagnostic status) has bit 6 or 7 set, the buffer is
loaded from `E0A2h` instead: `05 31 69 69 02` for `102h`–`106h`. That turns
the IDE on at Normal speed.

## Companion chipset

The same BIOS programs the chipset through index port `22h` and data port `23h`: 28 index writes in the image, for registers `50h`, `51h`, `52h`, `53h`, `57h`, `58h` and `59h`, and a loop at `788Fh` that loads eleven registers from `50h` up. That register range fits the SiS 85C461/471 (sold by Micronics as the MIC471/472). IDETEST's `sis407` probe reads those registers as its first step.

## No chip detection

Nothing reads an ID back from the chip:
- No read of `100h`/`101h`.
- No read from the `102h`–`106h` window.
- No echo test on the chip's own ports.

The only test is the `1F4h` echo in step 2, which looks for a *different*
IDE controller so the BIOS doesn't clash with it.

## Other setup in the same routine

- **National PC87311 super I/O:** index/data at `26Eh`/`26Fh`, or `398h`/`399h` if `398h` reads `88h` twice (`E294h`). FER (register 0) and FAR (register 1) are written from flags gathered in `DI`.
- **ATI video registers:** port `36EEh` bit 4 is set at the start and cleared at the end. This disables the ATI registers' address decode while the routine runs (source comment).
- **IRQs:** `HARD_SETUP` (source fragment) points the IRQ10 and IRQ15 vectors at the IRQ14 handler.
