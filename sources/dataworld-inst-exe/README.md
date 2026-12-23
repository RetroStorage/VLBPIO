# dataworld-inst-exe

**Status:** in progress (field layout of the switch string and all P bits decoded; raw listing at [disasm/INST.EXE.raw.lst](disasm/INST.EXE.raw.lst))

## What it is

- **Device / hardware:** Dataworld ADD2 (DW729) VL-bus IDE controller: installer and tuner for ADD_IDE.SYS
- **Vendor:** Dataworld Int'l Ltd., (C) 1993-94
- **Version:** 1.03
- **Type:** DOS MZ executable (Microsoft C run-time)
- **CPU / architecture:** x86 real mode

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| INST.EXE | 51630 | `13a2ba75b253466cc234044177b3196ab3495f775bfb051cadeca5323eddf7c5` |

- **Source:** `Retro\Drivers\VLB\Dos\INST.EXE`, supplied by Douglar
- **Load address:** MZ, 512-byte header; data segment at paragraph `0B77h`
- **Entry point(s):** `0000:664Eh`

## Tools used

## Summary of findings

Writes the `D0:S/.. R/.. W/.. M/.. P/..` switch line for ADD_IDE.SYS, ADD_IDE.386 and ADD_OS2.EXE. The field layout it reveals is in [../dataworld-add_ide-sys-1.03/notes/switches.md](../dataworld-add_ide-sys-1.03/notes/switches.md). Template at `5D90h`, filled at `4ED1h`; defaults at `4F7Bh`; results table at `4C96h`.

## Open questions
