# winbond-wbide-exe

**Status:** commented (disasm/WBIDE.EXE.commented.lst covers the whole image; data ranges noted in the listing, raw listing not regenerated)

## What it is

- **Device / hardware:** W83759(A)F VL-bus IDE
- **Vendor:** Winbond (Tekram card)
- **Version:** 2.06-01 (Apr-23-1996), setup screen 2.06
- **File:** `WBIDE.EXE`, DOS device driver (EXE format; MZ executable (header 512 bytes, 13 relocations, image 22201 bytes))

Vendor documentation (kept in `original/`, not committed): `WBIDE.TXT` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| WBIDE.EXE | 22713 | `be6edf6dad2de99fde883d47606254425e8a516171025c3aeed7b733ccba1f63` |
| WBIDE.TXT | 15957 | `363aef425fe7c839cc7694ce09945963da76e3c1d622cd3e8ca13a2d3d66da64` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- EXE entry CS:IP = 0000:19D4 (image offset 19D4h)
- Device header at 0000h: next FFFF:FFFF, attribute 2042h (block), strategy 029Eh, interrupt 02A9h, name/units: units byte 00h, then "......."

## Notes

- **Dual-format file**: an EXE whose load image starts with a valid device header, so it works both as a program (entry `19D4h`) and from CONFIG.SYS. The README says the installer writes drive configuration into `A:\DOSDRV\WBIDE.EXE`, so this copy may hold one machine's settings.


## Findings from the code (offsets in the commented listing)

- **Three uses:** DEVICE= block driver (INIT 1967h), TSR with `/D` (entry 19D4h, INT 21h AH=31h), and with no `/D` a setup screen (4B6Ch) that edits the resident driver's drive table in memory through INT 13h AH=F8h. The setup screen does no file I/O, and its C/H/S save builds a "WB" record in the MBR buffer but never writes it (no INT 13h AH=03h at 5331h).
- **Switches:** `/T[:n|:nn]` drive wait, `/S` single sector, `/L` 16-bit, `/C` load even if a Winbond BIOS answers INT 13h AX=F857h (and then no drive letters).
- **Chip probe (21C7h):** 63h..60h to base+0, echo at base+0Ch, bases 4B0h..FFB0h then 430h..FF30h. Register 87h low nibble = revision letter, shown as "W83C759A-x". Register 80h bit 7 clear: the chip is used without any timing writes.
- **Bus clock:** a PIT-timed NOP loop (212Ch) picks a CPU clock from a table (20EDh): 40, 50 and 80 MHz CPUs set register 81h bit 6 (bus over 33 MHz), the bit is never cleared.
- **First register writes (22ABh):** 81h = (81h AND 73h) OR 0Ch, 83h OR= F2h, 85h = FDh, 86h = 80h, timing 88h/8Ah/8Ch/8Eh = 8Ch (FFh over 33 MHz), control 89h/8Bh/8Dh/8Fh = 0Dh, then 81h OR= 8Ch.
- **Timing per drive (3045h, table 30B7h):** by the larger of the strap mode (81h bits 5-4) and the drive's PIO mode. 33 MHz: 8Ch, 58h, 44h, 34h, 34h for modes 0-4. Over 33 MHz: FFh, 8Ch, 57h, 46h, 46h. A per-drive byte (+18h, 1 for "WD"/"QU" PIO 3 drives) is added. With two drives or fewer (30F7h) a PIO 3 drive gets 01h less (34h -> 33h) and a lone PIO 4 drive 10h less (34h -> 24h): 6 clocks, 180 ns, the fastest it sets. Control stays 0Dh (IORDY on, DMA off). PIO 3/4 drives get SET FEATURES 03h/0Bh (PIO mode 3 with IORDY) at 0B29h.
- **Prefetch:** bit 3 of 89h/8Bh/8Dh/8Fh is cleared only before a read (0723h) and set again after it and before writes and formats (06F6h). Not for 16-bit or ATAPI channels, Maxtor 7245 AT (and 7345 AT at 33 MHz), or drives below PIO 3 when there is more than one hard disk.
- **32-bit test (262Dh):** 55h/AAh to base+2/+3, then `in eax` from the data port; AAh in the top byte means the access was split, so 16-bit. 32-bit transfers use `rep insd/outsd` (0661h/06C2h).
- **Ctrl+Alt+Del (INT 15h hook 02D7h):** registers 88h-8Fh are all written with 00h before the reboot.
- **Disks:** drives the BIOS doesn't have get INT 13h units and, in DEVICE= mode, DOS drive letters for FAT partitions (32B1h). The "BEST PERFORMANCE" timing test at 2DBDh-2F36h is skipped by a jmp at 2DBAh (dead code).

## Files

- [disasm/WBIDE.EXE.raw.lst](disasm/WBIDE.EXE.raw.lst): raw ndisasm listing (`tools/disasm.sh winbond-wbide-exe WBIDE.EXE`)
- [disasm/WBIDE.EXE.commented.lst](disasm/WBIDE.EXE.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Map the chip's I/O ports and registers into `notes/`.
