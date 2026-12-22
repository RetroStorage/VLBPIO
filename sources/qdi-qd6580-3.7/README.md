# qdi-qd6580-3.7

**Status:** commented (disasm/qd6580.sys.commented.lst: every routine, the tables, the data areas and the chip register accesses)

## What it is

- **Device / hardware:** Vision QD6580 VL-bus IDE chip
- **Vendor:** QDI
- **Version:** 3.7
- **File:** `qd6580.sys`, DOS device driver

Vendor documentation (kept in `original/`, not committed): `qd6580.txt` 

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| qd6580.sys | 13290 | `0e6a005e1e6afcceaf922f87b7ce7cbfde46247102ef66b805cc89106114eb3f` |
| qd6580.txt | 8936 | `ce1277295ee612e97b75cdb7be2d8b7a2853a9794df4cb6bc586daffca796b7b` |
- **Source:** local collection `Retro\Drivers\VLB\Dos`

## Structure (from tools/triage.pl)

- Device header at 0000h: next FFFF:FFFF, attribute A000h (character), strategy 0457h, interrupt 0462h, name/units: QDIIDE30

## Notes

- Shares its code base and drive tables with qdi-qd6500-2.4. 3.7 adds EIDE mode-4 and secondary-channel timing.


## Findings (from the commented listing)

- **Chip check (1FB2h):** config register B1h (upper nibble A0h or 50h, bit 1 set, base B0h), else 31h (A0h/50h, bit 1 clear, base 30h). 15h is written to base+0 and must read back. Config bits 2 and 3 are not used. The "disable" message exists but nothing reaches it.
- **Bus clock (204Ch):** base+0 and base+2 = 00h (32 clocks per read), control base+3 = 4Fh, 400 word reads of 1F0h timed with the PIT. Afterwards base+0 is restored, base+2 = 0Ah (period 30 ns or more) or 00h, and base+3 = 5Fh, or DFh when control bit 1 reads set.
- **Timing registers (1183h):** clocks = ns / period + 1, low nibble = 17 - active (2-17), high nibble = 15 - recovery (2-15). Control bit 0 clear: larger times of both drives to base+0. Set: drive 0 to base+0, drive 1 to base+2. At 33 MHz: unknown 1Bh, slow 3Bh, medium1 5Ch, medium2 6Dh, fast 8Dh.
- **PIO 3/4 (13AAh):** with IDENTIFY word 49 bit 11 (IORDY) and word 64 bits 0-1, the driver sends SET FEATURES 03h with 0Bh (PIO 3, also for PIO 4 drives) and times from word 68: active 86 ns, recovery word 68 - 102, or for PIO 4 active 70 ns, recovery word 68 - 61. Else word 67 of 180 ns or more as in 2.4.
- **ATAPI slave (1339h):** with no BIOS drive 1, an ATAPI signature on the primary slave sets base+3 = 5Fh and the primary timing is not written.
- **Secondary channel (1D7Bh):** only with option T1/T2 (option byte high nibble 5/6) and control bit 0 clear: IDENTIFY at 170h on IRQ 15, active 115 ns, recovery word 67 - 115, written to base+2. Any ATAPI device: nothing written.
- **Option byte 042Dh:** low nibble 4 now means 16-bit; transfers are 32-bit (rep insd/outsd) by default. Drive 1 is served only if the BIOS found it; no NT-flag test in INT 13h (04ACh).

## Files

- [disasm/qd6580.sys.raw.lst](disasm/qd6580.sys.raw.lst): raw ndisasm listing (`tools/disasm.sh qdi-qd6580-3.7 qd6580.sys`)
- [disasm/qd6580.sys.commented.lst](disasm/qd6580.sys.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses
- [symbols/data-ranges.txt](symbols/data-ranges.txt): **auto-detected** data ranges. Check these first: text runs can swallow a few bytes of adjacent code, and data that doesn't look like text is still decoded as code.
- [symbols/entry-points.txt](symbols/entry-points.txt): ndisasm sync points
- [notes/triage.md](notes/triage.md): format details and a string dump with offsets

## Next steps

1. Check `data-ranges.txt` against the listing and regenerate (the commented listing notes where the detected ranges are wrong).
2. Done: see the commented listing.
3. Map the chip's I/O ports and registers into `notes/`.
