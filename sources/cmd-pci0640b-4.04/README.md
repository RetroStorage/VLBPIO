# cmd-pci0640b-4.04

**Status:** only the secondary-channel code is traced (`disasm/CMD640X2.VL.raw.lst`, `disasm/CMD2CH.SYS.raw.lst`). CMD640X.VL 2.13 is copied but not disassembled.

## What it is

- **Device / hardware:** CMD Technology PCI-0640 / 0640B local-bus IDE controller (VL-bus and PCI)
- **Vendor:** CMD Technology, Inc.
- **Package:** the CMD PCI-0640B driver set 4.04 (DOS, Windows, OS/2, NetWare, NT, SCO). Its `DOS\` folder holds the VL-bus builds studied here.
- **Versions:** CMD640X2.VL "CMD 32-Bit PCI-064X IDE Driver V2.13", build stamp `950928 11:35` (28 Sep 1995); CMD640X.VL from the same build; CMD2CH.SYS (21 Dec 1994).
- **Type:** DOS `.SYS` device drivers. CMD640X.VL is for a BIOS that knows one IDE channel, CMD640X2.VL for a BIOS that knows two (DOSDRVR.DOC). CMD2CH.SYS turns on the second channel and unloads.
- **CPU / architecture:** x86 real mode, 386+. Compiled C, Borland-style, like 2.09.

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| CMD640X2.VL | 21104 | `3192efed194627cc1b1a25ecedb50773a4d84e6e88691b060a606cff58dc9290` |
| CMD640X.VL | 24848 | `29da271b75b9aa5a57891d5279e95b398c7e8f673693dd3dccb171c6e9cc5da0` |
| CMD2CH.SYS | 300 | `b7f8ce3faf3e2beb81a671265b5c214fc96d16a3a877dc14efe93df0763d2120` |

- **Source:** distribution disk (local collection `Retro\Drivers\VLB\cmd_pci-0640b_v4.04`)

## The secondary channel

- **README.DOS** says CMD640X.SYS and CMD640X2.SYS "automatically enable the secondary channel if necessary", and that CMD2CH.SYS is only needed with other drivers.
- **CMD2CH.SYS** is PCI only. It looks for vendor `1095h`, device `0640h` (or `1C1Ch`) with configuration mechanism 2 (`CF8h` = `10h`, ports `C000h`–`CF00h`), then mechanism 1 (`CF8h`/`CFCh`, devices 0–31 of bus 0), and writes `08h` to register `51h`: the secondary on, read ahead on for both primary drives. It never looks at the VL-bus ports `78h`/`178h`.
- **CMD640X2.VL 2.13:**
  - Finds the chip as 2.09 does (`178h`/`17Ch`, else `78h`/`7Ch`; `50h` bit 5; `5Bh` echoes `BDh`). On that path it sets its bus flag (`[7Ah]`) to 0, VL-bus; nothing in this build sets it to anything else.
  - The secondary turn-on (`4B0Fh`) runs only when that flag is set, so never on VL-bus. On PCI it reads `51h`; if bit 3 is clear and no drive answers at `170h` (`4A50h`: drive select `A0h` to `176h`, then `175h` must read back `EBh` written to it), it sets bit 3, tests `170h` again, and writes the old `51h` back if still nothing answers.
  - Its port table has `170h`/`376h` for the secondary (`3668h`), and the secondary IRQ defaults to 15 (`/I<irq>`).
  - It handles four drives, but only the ones the BIOS already counts: its scan (`45xxh`-`471Fh`) sends IDENTIFY to each BIOS hard disk in turn and times the drives it finds there, the secondary ones through `57h`/`58h`. On VL-bus it never checks or sets `51h` bit 3, so a secondary drive is seen only if it already answers at `170h` at boot.
  - INIT (`3473h`) sets `51h` bits 6-7 when it turns read ahead off, and `51h` bit 2 on revision 2 or later on VL-bus (revision 3 on PCI), as 2.09 does; bits 0, 1, 2, 5 under an option bit (`[96h]` `1000h`), not traced.

## Notes

- Douglar's VL-bus card's second connector is labelled "ISA IDE": a plain ISA port, not the chip's secondary. Setting `51h` bit 3 on that card locked the PC.
