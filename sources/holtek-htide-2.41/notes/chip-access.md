# HTIDE.SYS 2.41: how it finds and drives the HT-6560B

Read from `disasm/HTIDE.SYS.raw.lst` on 2026-11-16, after Douglar's HT-6560B runs (`HTB-*.TXT`). Offsets are load-image offsets.

## Finding the chip (`2F54h`)

1. `in 3E6h`. `FFh` = no chip. The value is kept to put back on a failure.
2. Three rounds of `out 3E6h,00h` / `in 3E6h`. If bits 0–5 of an answer are all set, it isn't a 6560B: the first value goes back to `3E6h`, carry set.
3. A fourth round. Here bits 0–5 must all be set, or it fails the same way (and reads `1F7h`).
4. On a match it writes config `1Ch | 20h` = `3Ch` to `3E6h`, timing `FFh` to `1F6h`, and reads `1F7h`.

So the driver tells a 6560B from anything else, a 6560A included, only by that answer pattern: three answers without all of bits 0–5, then one with all of them. There is no ID register and no version read. HTIDE 1.80 (6560A) expects non-zero answers on rounds 1–3 and zero on round 4. IDETEST's `holtek` probe uses both patterns.

**The driver's probe is not read-only either.** After the fourth read the chip takes the next write to `3E6h` as its config byte and the next write to `1F6h` as its timing byte, and the driver writes both. There is no way in this driver to identify the chip and leave its timing alone.

## Setting config and timing (`0196h`)

Called with the BIOS drive number in DL, before each INT 13h call for a drive it handles:

    cli
    in 3E6h  x4
    out 3E6h, config[drive]      ; table at 028Ah
    out base+6, timing[drive]    ; table at 028Eh; base = 1F0h or 170h
    in base+7

- `0240h` loads the defaults: config `3Ch`, timing `EFh`.
- Config bit 0 selects the secondary channel (`3Dh` at `0207h`). Bit 5 is cleared for a drive whose type byte at `0286h` is 0 (`022Ch`); Linux's ht6560b driver calls bit 5 "prefetch" and bit 0 "secondary interface", with `1Ch` as its default.
- Timing byte: high nibble recovery clocks (0 = 16), low nibble active clocks, as Linux's ht6560b driver also has it.

VLBPIO's `set_holtek()` is this sequence with config `3Ch`.

## Why the tools see nothing at 1F0h while HTIDE is loaded

The INT 13h hook (`0136h`–`0193h`) ends with a call to `01EFh` when the flag at `0302h` is 1. That routine does the four reads, writes config `3Dh` (secondary channel) and timing `FFh` to `176h`, reads `177h`, and leaves the base at `170h`. The flag is set at `2411h` when the device type of the secondary master or slave (`0288h`, `0289h`) is 1, which per HTIDE.TXT is the ATAPI CD-ROM case: the chip is parked on the secondary channel between disk calls so a CD-ROM driver that knows nothing about the chip can reach its drive.

With the chip parked there, the primary channel doesn't answer direct port access: in `HTB-DRV.TXT` IDEPROBE found no drive and no task file at `1F0h`, IDETEST read `FFh` for every IDENTIFY word, and the Holtek probe didn't match. DOS still works, because the driver switches the chip back for each INT 13h call.

So IDEPROBE, IDETEST and VLBPIO can't be used on a Holtek card while HTIDE.SYS is loaded. Whether the flag was set on Douglar's card because the driver saw something on the empty secondary channel isn't checked.

## 1.80 against 2.41: why each rejects the other chip

HTIDE 1.80 (for the 6560A) has the same probe at the same place (`2F54h`) with a different test on each answer:

| | Rounds 1–3 must be | Round 4 must be | Config written on a match |
|---|---|---|---|
| 1.80 (6560A) | non-zero | zero | `05h \| 02h` = `07h` |
| 2.41 (6560B) | not all of bits 0–5 set | all of bits 0–5 set | `1Ch \| 20h` = `3Ch` |

Douglar's cards answer `0Fh 0Fh 0Fh 00h` (6560A) and `03h 03h 03h BFh` (6560B). The 6560A's fourth answer is `00h`, which fails 2.41's fourth-round test, so 2.41 prints "Holtek HT-6560B IDE Controller is not found." The 6560B's fourth answer is `BFh`, not zero, so 1.80 rejects it the same way. Rounds 1–3 pass in both drivers on both chips. On a failure 2.41 writes the first value it read back to `3E6h`; 1.80 writes that value inverted in the fourth-round case.

## "DMA Mode enabled"

Both drivers carry the text (`16B8h` in 2.41, `16C8h` in 1.80), next to "Block Mode enabled" and "Block Mode disabled". Nothing in either image points at it: no word in the file holds its offset, or an offset up to six bytes before it, while the two Block Mode texts are loaded at `236Fh`/`2379h`. The start-up report (`2344h`–`23CCh`) prints only the drive name, Block Mode on or off, and the recovery and active times. Neither listing has a READ DMA or WRITE DMA command byte (`C8h`, `CAh`) or an access to the DMA controller's ports. It reads as a message left over from a shared code base or a planned feature; neither HTIDE.TXT mentions DMA.
