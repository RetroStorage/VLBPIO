# via-viaide-1.5

**Status:** triaged (chip check and config-register access found)

## What it is

- **Device / hardware:** VIA VT83C461 VESA/IDE. The driver that loads on Douglar's VT83C461 card
- **Vendor:** VIA Technologies, (C) 1993
- **Version:** "VESA/IDE DOS DRIVER V1.5" (also prints "VESA/IDE BIOS V1.5")
- **Type:** DOS device driver; header attribute A000h, name "VT3002  "
- **CPU / architecture:** x86 real mode, 386 instructions

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| VIAIDE.SYS | 6117 | `9ba41ed996f144332feb46dbd34a29dcccbb71ea77be769fb234a890333b758b` |

- **Source:** supplied by Douglar (2026-11-13), from the VT83C461 card's setup.
- **Load address:** 0 (device driver)
- **Entry point(s):** strategy 0025h, interrupt 0030h

## Tools used

`tools/triage.pl`, `tools/disasm.sh via-viaide-1.5 VIAIDE.SYS`. `disasm/VIAIDE.SYS.commented.lst` is the same listing with comments on every routine, the INT 13h function table, the data areas and the chip register accesses.

## Summary of findings

- **Chip check (`15F8h`, called from INIT at `12ECh`):**
  ```
  out F0B4h,03h          ; open the config registers
  out F0B8h,07h          ; index 07h
  in  F0BCh              ; old value, kept
  out F0BCh,FFh
  in  F0BCh              ; must read 03h, else carry: "VIA VESA/IDE does not exist !!"
  out F0BCh,old
  out F0B4h,04h          ; close
  ```
  Only `jmp $+2` pairs between the accesses. On failure the registers are left open.
- **Register access later (`0B34h` read, `0B4Dh` write):** `out B4h,03h`; `out B8h,index`; `in`/`out BCh`; `out B4h,04h`, with `out E1h,ax` after each access as a delay. The detection uses the full 16-bit F0B4h/F0B8h/F0BCh, the rest the 8-bit ports, so the chip decodes only 10 address bits. The 16-bit form keeps motherboards that repeat the second PIC across A0h–BFh from seeing the check.
- **Init writes (`1305h`):** register `01h` = `31h`, `03h` = `FFh`, `08h` = `FFh`; after timing the data port with PIT channel 2 (`rep insb` from `1F0h`), register `01h` = `01h`. These match the VOGONS findings: register 1 switches between a basic and a full mode.
- **No A8h/A9h.** Ports used: `21h`/`A1h` (PIC), `42h`/`43h`/`61h` (timer), `70h`/`71h` (CMOS), `9Eh` (writes of a computed value: debug or delay), `B4h`/`B8h`/`BCh`, `E1h` (delay), the IDE task file and `3F6h`. (`14Ch` is the offset of its INT 13h handler, not a port.)

IDETEST's `via` probe makes this check.

## Speed settings

There's no speed switch. The driver sets the chip's timing itself, only for a drive it finds by name in its built-in table, and only on the primary channel.

1. **Bus clock (`1305h`–`136Bh`).** With register `01h` = `31h` and `03h`/`08h` = `FFh` (slowest), it times 512 `rep insb` reads of `1F0h` with PIT channel 2, and stores ticks × 2 / 39 at `[12C8h]` (also written to port `9Eh`). That count picks a clock period `t` (`1495h`): below `13h` 15 ns, `18h` 20 ns, `1Dh` 25 ns, `27h` 30 ns, `31h` 40 ns, `3Bh` 50 ns, otherwise 60 ns.
2. **Drive lookup (`143Eh`).** The IDENTIFY model name (at `1276h`) is compared with:
   - two 40-character slots at `0BB3h` and `0BDFh`, each a word cycle time, a word active time and the full model name. Both are empty (zeros) in this copy: room for a setup program or a patch;
   - the table at `0C0Bh`: word cycle time (ns), word active time (ns), a length byte, then a model-name prefix of that length. 54 drives, from Quantum, Conner, WD, Seagate, Samsung, Maxtor, Toshiba and others; the fastest entry is 240 ns cycle / 120 ns active (Quantum LPS525A), the slowest 600 / 300.
3. **Register value (`1495h`–`14F4h`).** A = ceil(active / t), C = ceil(cycle / t); the timing byte is `((A - 1) << 4) | (C - A - 1)`: high nibble active clocks - 1, low nibble recovery clocks - 1.
4. **Writes (`139Ch`–`13F7h`).** Register `0Fh` = `10h`, then the byte goes to registers `03h` and `04h` for drive 0 (read and write timing, as on the ADI/2; a VOGONS post calls them data and non-data timing) and `08h` and `09h` for drive 1. Drive 1 is done only if CMOS `12h` has a type for it. At the end register `01h` goes back to `31h`.

**A drive not in the table gets no timing at all:** the lookup fails (DL = `CFh`, carry), registers `03h`/`04h` (or `08h`/`09h`) are skipped: `03h`/`08h` stay at `FFh` from INIT, the slowest setting, and `04h`/`09h` at whatever was there before: `CFh` (13 + 16 clocks), the chip's own value when nothing has set it, unless the BIOS set it. Any drive newer than 1994, such as an SSD or CF card, falls in this case.

**`/n` switch (`170Fh`):** a digit 0–8 after `/` on the DEVICE= line. It doesn't touch the timing: the block size (IDENTIFY word 47, sectors per READ/WRITE MULTIPLE) is shifted right by n, with 1 as the minimum (`15D6h`). Register `02h` gets a nibble per drive (`0Fh` drive 0, `F0h` drive 1) when block mode is on (`0A2Ah`).

## How it runs disk I/O

The driver replaces the BIOS's INT 13h for units 80h and 81h; everything else goes to the old vector. Found while commenting the listing:

- **32-bit transfers (`1636h`).** At INIT, drive 0 is sent IDENTIFY twice: words 0–19 read with `in ax`, then with `in eax`. If they match, every transfer uses `rep insd`/`rep outsd`; otherwise `rep insw`/`rep outsw`. This happens before any timing register is written.
- **Block mode, kept in register `02h`.** At INIT each drive gets SET MULTIPLE with IDENTIFY word 47 (shifted by `/n`), and the block size is written to register `02h`: low nibble drive 0, high nibble drive 1, `Fh` = none, `Eh` = 8, `Dh` = 16, `Ch` = 32, `Bh` = 64, `Ah` = 128 sectors (`0A7Eh`). Each INT 13h call reads it back (`0A46h`): a read or write of more than one sector becomes READ MULTIPLE (`C4h`) or WRITE MULTIPLE (`C5h`). After a reset, a drive that refuses SET MULTIPLE gets its nibble set to `Fh` (`0A2Ah`). The register may only be the driver's storage; whether the chip itself uses it isn't known.
- **Interrupts, not polling.** Each data command unmasks IRQ 14, calls INT 15h AX=9000h and waits for the BIOS's IRQ 14 handler to set 40:8E. INIT masks IRQ 14 when it is done. Interrupts are off (`cli`) during each block's `rep ins`/`rep outs`.
- **LBA** when IDENTIFY word 49 bit 9 is set: the INT 13h CHS address is turned into an LBA with the BIOS's geometry (`06B1h`).
- **WD drives:** a model name starting "WDC" gets SET FEATURES `03h` with count `0Bh` (PIO mode 3, IORDY) at INIT (`1785h`).
- **Register `01h` stays `31h`** after INIT: `31h` while the bus is timed, `01h` while the drives are set up, `31h` again at the end.
- **`0B97h`–`0BB2h`**, not read by the code: register indexes `0Fh 03h 04h 08h 09h` with the values `10h 37h 37h 37h 37h`, "178P" twice and "VT83C461". It looks like a block for a setup program: `0Fh` = `10h` and a timing byte of `37h` (active 4, recovery 8 clocks).

## Open questions

- Register `01h` (`31h`/`01h`), `07h` (reads `03h` after `FFh` is written), `0Fh` (`10h`).
- Whether register `02h` does anything in the chip, or only holds the driver's block size.
- Whether the chip goes faster than the table's fastest entry.
