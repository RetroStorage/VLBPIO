# sis-sis611-2.11

**Status:** commented (every routine, table, data area and chip access commented in `disasm/SIS611.SYS.commented.lst`)

## What it is

- **Device / hardware:** SiS 83C611 VL-bus IDE (shipped as 611B01.SYS). The driver banner reads "SIS VL/PCI-IDE DRIVER LOADED V2.11 08/04/94". It also reads PCI ID `1039:0601` (the later 601) at `12A8h`, but the flag it sets is never used, so detection and timing are VL-bus only (`1F2h` unlock at `0C14h`)
- **Vendor:** SiS
- **Version:** V2.11, 08/04/94
- **File:** `SIS611.SYS`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `SIS611.TXT` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| SIS611.SYS | 5120 | `ea71922baab3cf3a0182b615a0c78544ebff4c3359c09588143de27a74c3c776` |
| SIS611.TXT | 2739 | `48b518c7fc4e5d02651fa853ae365ff38c74cc1e5ee03553d312934898cbd500` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute 8000h (character), strategy 0A14h, interrupt 0A1Fh, name/units: DEV0314 

## Notes

- Shares its code base with sis-s134xm1-sys-2.0. Adds the PIO mode 3 check and second-channel wait states. The prefetch and post-write prompt texts are there, but they are never shown (see below).

Found while commenting the listing (offsets are load-image offsets). The disk code (`0DABh`-`13B8h`) is S134XM1.SYS's (`0C35h`-`11AAh`), with 32-bit transfers.

- **Chip setup (`0C0Ah`-`0C87h`).** With interrupts off: the `D3h` unlock, then four writes to `1F2h`:
  1. the wait-state byte: `F0h` + n with only the first channel given, or (n2 shl 4) + n with a second-channel wait state n2 (n, n2 = 0-7);
  2. `B5h`;
  3. the value read from `1F2h` OR `02h` when IDENTIFY says PIO 3;
  4. the value read from `1F2h`, unchanged.

  The wait-state byte comes before `B5h`.
- **Prompts.** The post-write prompt (`1359h`) has the answer `n` built in, and the prefetch prompt (`1339h`) is never called. Neither prompt text is printed, so bits `10h`/`20h` are never set.
- **PIO 3 check (`12E7h`).** IDENTIFY goes to whichever drive is selected, and only words 0-64 are read. Word 53 bit 0 and word 64 bit 0 must both be set.
- **DEVICE= line.** `.`+5 is the first-channel wait state, `.`+7 and `.`+8 the block size, and `.`+10 the second-channel wait state. A missing wait state is asked for at the keyboard (INT 16h). There's no bus-clock timing: the PIT routines at `1266h`/`1280h` are never called.
- **PCI check (`12A8h`).** It writes `80000800h` to `CF8h` but reads the dword from `CFEh`, not `CFCh`. Its flag `[050Eh]` is never read.
- **Transfers.** Always `rep insd`/`rep outsd` (`11CCh`, `11E4h`), with no test.
- **Same as S134XM1.SYS.** Block mode only for 8 or more sectors, everything else to the BIOS, errors turn block mode off. The variables are at 0000:0443-0448 and 0000:04F0-0504, and INT 2Fh switches the driver off and on around Windows.

## Files

- [disasm/SIS611.SYS.raw.lst](disasm/SIS611.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh sis-sis611-2.11 SIS611.SYS`)
- [disasm/SIS611.SYS.commented.lst](disasm/SIS611.SYS.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. `data-ranges.txt` is still the auto-detected one. The commented listing marks where it is wrong.
