# holtek-htide-1.80

**Status:** commented ([disasm/HTIDE18.SYS.commented.lst](disasm/HTIDE18.SYS.commented.lst)), compared with [holtek-htide-2.41](../holtek-htide-2.41/) (detection, timing, parameters, disk addressing)

## What it is

- **Device / hardware:** Holtek HT-6560A VL-bus IDE controller (the driver's banner: "Holtek HT-6560A VL IDE Controller DOS Device Driver Ver 1.80")
- **Vendor:** Holtek Microelectronics, (C) 1994; readme dated 09/20/1995
- **Version:** 1.80
- **Type:** DOS device driver in EXE format (`HTIDE$`, character device, attribute 8010h)
- **CPU / architecture:** x86 real mode, 386 instructions in the LBA path

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| HTIDE18.SYS | 12698 | `0c3da4a36c15250e709bd80c0b0a2923f4636364a3a75f3f5d3aade4abc23afa` |
| HTIDE18.TXT | 23622 | `8125e15f4808a24266a1983ae47f018179b29f5b2705d62395897639f209a740` |

- **Source:** supplied by Douglar (`HTIDE18.SYS` / `HTIDE18.TXT`; the readme calls them `HTIDE.SYS` and `READ.ME`)
- **Load address:** MZ, 512-byte header, image 12186 bytes (offsets below are load-image offsets)
- **Entry point(s):** strategy `0024h`, interrupt `002Fh`

## Tools used

`tools/triage.pl`, `tools/disasm.sh holtek-htide-1.80 HTIDE18.SYS`, side-by-side listing comparison with HTIDE 2.41.

- [disasm/HTIDE18.SYS.commented.lst](disasm/HTIDE18.SYS.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses. The comments were carried over from HTIDE 2.41's listing where the instructions match (diffed by instruction text, offsets ignored); the differences are commented on their own.

## Summary of findings

HTIDE 1.80 (HT-6560A) and HTIDE 2.41 (HT-6560B) are the same code base. Most routines are byte-identical, 0 to 18 bytes apart. The differences:

| | 1.80 (HT-6560A) | 2.41 (HT-6560B) |
|---|---|---|
| Detection (`2F54h`) | `v = in 3E6h` (absent if `FFh`). Three rounds of `out 3E6h,0` / `in 3E6h` must read **non-zero**; the fourth must read **`00h`** | Same rounds; bits 0–5 must **not all be set** on rounds 1–3 and **all set** on round 4 |
| Config byte after detection | `[2F53h]` OR `02h` = `07h` | `[2F53h]` OR `20h` = `3Ch` |
| Config table (`28Ah`, per drive 0–3) | `05h 05h 04h 04h` | `1Ch 1Ch 1Dh 1Dh` |
| Parking on the secondary channel (`01EFh`, values at `0207h`) | config `06h`, timing `EFh` to `176h` | config `3Dh`, timing `FFh` to `176h` |
| Config bit switched for ATAPI units (`22E4h`, `2400h`; cleared for disks by INT 2Fh AX=7703h, `022Ch`) | bit 1 (no prefetch) | bit 5 (prefetch) |
| Ctrl+Alt+Del / INT 19h (`0240h`): unit 0 | config `0Fh`, timing `EFh` | config `3Ch`, timing `EFh` |
| Disk interrupt wait (`042Eh`) | F00h x 65536 polls | 400h x 65536 |
| Single-sector write (`0791h`) | `cli` around `rep outsd` | interrupts on |
| INT 2Fh AH=13h (`1F85h`) | called once: the reboot handler (ES:BX) is also set to `0619h` | called twice: the reboot handler is put back |
| INT 2Fh AX=7704h (`00ADh`) | BX = `0180h` | BX = `0241h` |
| Round 4 failure | first value inverted back to `3E6h` | first value back |
| `/Dn=rt,at` limits (`2C0Dh`) | recovery 4–17, active 3–15 | recovery 2–16, active 2–15 |
| Readme limits | recovery 4–15, active 2–15 | recovery 2–16, active 2–15 |

**Shared code:**
- **Everything else** (INT 13h handler and tables, 32-bit `rep insd`/`rep outsd` transfers, SET FEATURES `0Bh` = PIO 3 with IORDY to every disk, block mode, secondary-channel disks as DOS drives, ATAPI/Philips CR 940I probe) is as described in [holtek-htide-2.41](../holtek-htide-2.41/README.md), offsets up to 10h higher from `0A74h` on.
- **Timing write (`0196h`):** four reads of `3E6h`, the config byte to `3E6h`, then the timing byte (recovery << 4 OR active; `FFh` until INIT loads the `/Dn` values, default `EFh`) to base+6, then `in` base+7.
- **Drive detection (`2457h`):** the same `A0h`/`B0h` select test.
- **Disk addressing:** LBA, bit-shift eCHS or plain CHS, the same code as 2.41 (`04FEh` LBA, `0533h` bit-shift, `057Eh` CHS). That gives an 8.4 GB limit through INT 13h.

**Readme vs code:** the parser rejects `active = 2`, although the readme allows it. It accepts recovery 16 and 17, which the readme doesn't mention; shifted into a nibble, those become `0` and `1`.

**Config bit:** the HT-6560B driver sets bit 5 after detection, and Linux calls bits 5 and 2 the FIFO enables. The HT-6560A driver sets bit 1 instead. Bit 0 of the per-drive config values is set for the primary channel on the 6560A and for the secondary channel on the 6560B. What these bits do on the 6560A isn't known. With the HT6560A data book's reading (bit 1 = no prefetch) 1.80 runs ATAPI units with prefetch off and disks with it on; 2.41 sets bit 5 (prefetch per the HT6560B data book) for ATAPI units and clears it for disks, the opposite. Which reading matches the chips isn't tested.

## Open questions

- The meaning of config bits 0–2 on the HT-6560A.
- Whether `/Dn` recovery values 16 and 17 (nibble `0` and `1`) are valid on the chip.
