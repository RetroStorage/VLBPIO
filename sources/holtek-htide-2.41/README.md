# holtek-htide-2.41

**Status:** commented (every routine, table, data area and chip register access in [disasm/HTIDE.SYS.commented.lst](disasm/HTIDE.SYS.commented.lst)); chip access in [notes/chip-access.md](notes/chip-access.md)

## What it is

- **Device / hardware:** HT-6560B VL-bus IDE controller
- **Vendor:** Holtek Microelectronics
- **Version:** 2.41, 04/20/1995
- **File:** `HTIDE.SYS`, DOS device driver (EXE format; MZ executable (header 512 bytes, 0 relocations, image 12192 bytes))

Vendor documentation (kept in `original/`, not committed): `HTIDE.TXT` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| HTIDE.SYS | 12704 | `9de08f7e5a3cb2af3c853e95d7cf33082908a70bb16b2a69e484f2376289898f` |
| HTIDE.TXT | 18192 | `13c93478008cab28cd0cfcff8145643c36810d12d159f513b158d259575f29d5` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- EXE entry CS:IP = 0000:0000 (image offset 0000h)
- Device header at 0000h: next FFFF:FFFF, attribute 8010h (character), strategy 0024h, interrupt 002Fh, name/units: HTIDE$  

## Notes

- EXE-format device driver: the MZ header is stripped before disassembly. Contains an `ONTRACK` check and an ATAPI "Philips CR 940I" entry.


## Findings from the commented listing

Offsets are load-image offsets.

- **Chip access:** one routine (`0196h`) for every unit switch: four reads of `3E6h`, config[unit] (`028Ah`: `1Ch 1Ch 1Dh 1Dh`) to `3E6h`, timing[unit] (`028Eh`) to base+6, a read of base+7. Units 0-3 are primary master/slave, secondary master/slave; config bit 0 picks the channel.
- **Timing values:** `/Dn=rt,at[,b]` (`2BD4h`): recovery 2-16, active 2-15, stored as `rt << 4 | at` (16 becomes 0); the default is `EFh` (`1E7Ch`). The third value is the block size, with no range check. The start-up report prints the recovery nibble as stored, so `/D0=16` shows 0.
- **ATAPI units:** if any unit is ATAPI, INIT gives all four units timing `EFh` and config bit 5 on (`23EAh`). INT 2Fh AX=7703h (`021Fh`) puts the `/Dn` timings back and clears bit 5 for the disks. So disks run with bit 5 clear (`1Ch`/`1Dh`) except right after detection (`3Ch`) and after Ctrl+Alt+Del or INT 19h (`0240h`: unit 0 `3Ch`/`EFh`).
- **Transfer mode:** SET FEATURES 03h is sent to every disk with the value at `027Eh`, which is `0Bh` (PIO flow control mode 3, IORDY). INIT ORs the drive's PIO mode into it (`230Dh`), which leaves `0Bh` unchanged: every disk is told PIO 3 whatever it reports.
- **32-bit I/O:** all run-time sector transfers are `rep insd`/`rep outsd` on base+0 (`067Ah`); there is no 16-bit path. Only INIT's IDENTIFY (`2417h`) and boot-sector reads (`2B59h`) use `rep insw`. Interrupts are off around reads and block writes, on around single-sector writes.
- **Block mode:** READ/WRITE MULTIPLE when a block size is set (the drive's word 47 maximum, or `/Dn`'s third value; `22E7h`).
- **Unit probe (`244Bh`):** select, `out 3E6h,00h`, status read, then a write/read-back of base+5. After a soft reset, cylinder `14h`/`EBh` = ATAPI; error and sector count registers reading `DAh` (masked `FAh`) = Philips CR 940I.
- **`/SEC`** (`2C22h`) sets the park-on-secondary flag (`0302h`) without an ATAPI unit. The option table (`1E94h`) has D0-D3 and SEC only; the string "DMA" at `1E90h` has no entry.
- **Secondary-channel disks:** when the BIOS does not count them, the driver hooks INT 77h (IRQ 15), serves them as INT 13h 82h/83h (table `09C6h`), and gives their FAT partitions DOS drive letters by adding entries to DOS's drive list (INT 2Fh AX=0803h, entries at `0A70h`) and DPBs (INT 21h AH=52h, `26D8h`). It needs DOS 4+ and 177h reading FFh. INT 2Fh AH=77h (`0066h`, signature registers) is the driver's API; AX=7704h returns BX=`0241h`.
- **Other hooks:** INT 2Fh AH=13h installs `0619h` as DOS's disk handler; INT 09h (Ctrl+Alt+Del) and INT 19h restore slow timing on unit 0 first.
- **Suspect code:** AH=15h for 82h/83h (`0A4Ch`) starts with `pop bp` and ends with `popf`, off the frame the other functions use; it reads as a bug (not tested). With a BIOS-translated FDPT the bit-shift count is ratio/2 (`208Dh`), wrong for a ratio of 8.
- **Data ranges:** `symbols/data-ranges.txt` marks `1A20h-1E36h` as text; it is buffers. The listing shows the code starts the disassembler misses (`0066h`, `030Eh`, `09F8h`-`09FDh`, `2F54h`).

## Files

- [disasm/HTIDE.SYS.raw.lst](disasm/HTIDE.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh holtek-htide-2.41 HTIDE.SYS`)
- [disasm/HTIDE.SYS.commented.lst](disasm/HTIDE.SYS.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Correct `symbols/data-ranges.txt` (see "Data ranges" above) if the raw listing is regenerated.
2. Test whether config bit 5 on the HT-6560B is prefetch on or off: the driver sets it for ATAPI units and clears it for disks, the opposite of what HTIDE 1.80 does with bit 1 on the HT-6560A.
