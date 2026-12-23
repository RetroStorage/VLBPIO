# sis-t507p-1.1

**Status:** chip setup read (`1849h`-`18ADh`); disk code not commented

## What it is

- **Device / hardware:** SiS 83C611 VL-bus IDE, second channel (`170h`)
- **Vendor:** Tyan Computer Corporation (hidden banner, each byte + A0h, at `18B0h`/`18D9h`: "DEVICE DRIVER FOR 2ND IDE CHANNEL V1.1", "TYAN COMPUTER CORPORATION (C) 1993")
- **Version:** 1.1; shipped in the SiS 611 v2.11 kit as `T507P.SYS`. Strings also say "*****EVALUATION ONLY*****"
- **File:** `T507P.SYS`, DOS block device driver ("FOURDSK")
- **Source:** local collection `Retro\Drivers\VLB\sis_611_vl-ide_device_drivers_v2.11\DOS`

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| T507P.SYS | 11224 | `7120295919dcd836bc56aa3646d86fc45ba68ba880d6425df3e5b9ded08857f5` |

## Findings

- **README:** "If you want connect the hard disk at 2nd IDE channel, you must install t507p.sys", with `DEVICE=C:\T507P.SYS` before `DEVICE=C:\611B01.SYS`.
- **Chip setup (`1849h`, interrupts off):** `in 1F3h`; on `1F2h`: `in`, `out` (the value read), `out` again, four `in`; `out F3h`, `in` must be `D3h` (else "DRIVER CANNOT RECOGNIZE SIS CHIP!!", `1A33h`); `in`, `out 77h`, `in`, `in`, `out F5h`, `in` ×3.
- **Against 611B01.SYS (sis-sis611-2.11, `0C14h`):** the same handshake; byte 1 `77h` (both channels at wait state 7); byte 2 `F5h` where 611B01 writes `B5h` (bit 6); no byte 3. The 83C601's driver S134XM1.SYS 2.0 (sis-s134xm1-sys-2.0, also a "TYN" build) writes the same `F5h` and stops, for the primary channel. So `F5h` is a sequence of its own, not a second-channel switch; what bit 6 does isn't known.
- **Disks:** its own drive code on `170h`-`177h` and `376h` (`1A80h`, `2717h`, `2929h` on), with "2nd Channel Master Drive" / "Slave Drive" lines.

## Files

- [disasm/T507P.SYS.raw.lst](disasm/T507P.SYS.raw.lst): raw ndisasm listing (`tools/disasm.sh sis-t507p-1.1 T507P.SYS`)
