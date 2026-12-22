# FLEXIDRV.SYS 2.14 command-line parameters

Offsets are in [../disasm/FLEXIDRV.SYS.raw.lst](../disasm/FLEXIDRV.SYS.raw.lst). The vendor manual covers installation only and doesn't list these.

## How the line is parsed

- **Case:** the CONFIG.SYS line is lower-cased first (`109Ah`).
- **Matching (`10BBh`):** each keyword is found by a substring search anywhere on the line, so order doesn't matter and no separators are needed.
- **Keyword string:** `initonlynoinitio16io32b=floppyctimedtimec=sc=md=sd=mc=ad=averbose` at `30E7h`. The `c=`/`d=` keywords overlap inside it: `c=s` `3110h`, `c=m` `3113h`, `d=s` `3116h`, `d=m` `3119h`, `c=a` `311Ch`, `d=a` `311Fh`.
- **Numbers:** decimal (`10F5h`).
- **Drives:** "c" means hard disk 0 and "d" means hard disk 1, as in the C: and D: drive letters.

## Parameters

| Parameter | Effect | Code |
|---|---|---|
| `verbose` | Prints debug output while loading (`[36C2h]` = 1; printed by `4204h`) | `0969h` |
| `floppy` | Changes chip register `0Fh` (Mode: port `3F7h` handling) so the chip coexists with a floppy controller. On a 25PC10 it clears bit 4; on a 25VL01 it sets bit 0 | `097Bh` |
| `initonly` | Programs the chip, then skips the INT 13h set-up (`0C98h` → `0F30h`), so the disks stay on the BIOS ("Hard disks will be accessed using built-in BIOS routines"). Inferred from the jump and the strings. Also turns multiple mode off for both drives | `09AFh` |
| `noinit` | Skips the call to `3B74h` (not traced; probably the chip timing set-up). The driver still loads | `09D0h` |
| `io16` / `io32` | Forces 16-bit or 32-bit data-port transfers and skips the width auto-detect (`3EBBh`) | `09E2h`, `09F9h` |
| `b=n` | Bus clock **period** in ns. It's used to convert all the ns timings below into clock counts. Without it, the driver times a PIT loop and picks 30 ns (33 MHz) or 20 ns (50 MHz). If the measurement looks wrong, it uses 20 ns, the safe choice because it gives more clocks per cycle, and prints the "turbo switch" warning. `b=25` is the only way to get 40 MHz | `0C44h`, `14A4h`, `379Fh` |
| `c=m` / `d=m` | Multiple-sector (block) transfers for that drive. This is on by default whenever the drive reports a SET MULTIPLE size (word 47) | `0A10h`, `0AA1h` |
| `c=s` / `d=s` | Single-sector transfers for that drive | `0A69h`, `0AFAh` |
| `c=m,a` / `d=m,a` | Multiword DMA timing for that drive, from IDENTIFY word 63 (25PC10 only) | same |
| `c=s,a` / `d=s,a` | Single-word DMA timing for that drive, from IDENTIFY word 62, or word 52 if that is empty (25PC10 only) | same |
| `c=a` / `d=a` | Either kind of DMA: multiword if the drive supports it, otherwise single-word (25PC10 only) | `0A48h`, `0AD9h` |
| `ctime=…` | Drive 0 timing, below | `0BE6h` |
| `dtime=…` | Drive 1 timing, below | `0C10h` |

**The `,a` options:** on a 25VL01, any of them marks that drive's parameters as bad (`[31B3h]` bit `80h` or `100h`). The driver then prints "WARNING: One or more of the driver parameters in CONFIG.SYS are bad. Default mode 0 parameters will be used." "a" seems to mean DMA, but that is inferred from the code paths; no string spells it out.

**Mode bits:** set in `[30E4h]`, one bit per drive (drive 1 is drive 0's bit shifted left by 1):
- `01h` multiple mode;
- `10h` multiple mode forced;
- `04h` multiword DMA;
- `40h` single-word DMA.

The default is `03h`: multiple mode on both drives.

## `ctime=` / `dtime=`

The driver first picks a transfer mode from the drive's IDENTIFY data (`11F5h`). Each mode has a timing entry of 9 words (12h bytes):
1. command (8-bit) active and cycle time;
2. read active and cycle time;
3. write active and cycle time;
4. flags;
5. the SET FEATURES (`EFh`/`03h`) mode value.

All times are in ns. The forms are:

| Form | Read timing | Write timing |
|---|---|---|
| `ctime=ra,rr` | active `ra` ns, recovery `rr` ns (cycle = `ra`+`rr`) | Taken from the mode table |
| `ctime=ra,rr,wa,wr` | active `ra`, recovery `rr` | active `wa`, recovery `wr` |
| `ctime=id` | From the mode table (active) and IDENTIFY (cycle time) | Same |

`ctime=id` sets `[31B3h]` bit `10h` (drive 1: `20h`), which prints "Drive configuration overridden to use identify data". A number list sets bit `04h` (drive 1: `08h`), which prints "…to use command line values". A malformed value prints the "bad parameters" warning and falls back to mode 0.

**Bug:** `dtime=` is applied only if drive **0**'s error bit is clear (`0C28h` tests `80h`, not `100h`). So a bad `ctime=` also throws away a good `dtime=`.

### Conversion to clocks (`41ADh`, `41CFh`)

`active clocks = ceil(active ns / b)` and `recovery clocks = ceil(cycle ns / b) − active clocks`.

Each count goes in a nibble: active in bits 7–4, recovery in bits 3–0. A count above 15 becomes 0.

| Pair | PIO modes | DMA modes (`,a`) |
|---|---|---|
| Command (always 290 / 600 ns) | Register 2, shared. Drive 1's value is raised to at least drive 0's | Same |
| Read | Register 3 (drive 0) / 8 (drive 1) | Register `23h` / `28h` |
| Write | Register 4 / 9 | Register `24h` / `29h` |
| Control | Not changed | Register 7 / `0Ch`, bit 4 set |

Register tables are at `4390h`–`43A7h`.

### Built-in mode table (ns, active / cycle; read and write the same)

| Mode | Entry | SET FEATURES value |
|---|---|---|
| PIO 0 | 320 / 640 | `00h` (none) |
| PIO 1 | 300 / 570 | `09h` |
| PIO 2 | 210 / 360 | `0Ah` |
| PIO 3 | 80 / 180 | `0Bh` |
| PIO 4 | 70 / 120 | `0Ch` |
| PIO 5 | 60 / 100 | `0Dh` |
| SW DMA 0 / 1 / 2 | 480/960, 240/480, 120/240 | `10h`, `11h`, `12h` |
| MW DMA 0 / 1 / 2 | 240/480, 80/150, 75/120 | `20h`, `21h`, `22h` |

PIO tables start at `35B9h`, single-word DMA at `3625h`, multiword DMA at `365Bh`. The command timing (290 / 600 ns) is the same in every entry.

**Example:** at 33 MHz (`b=30`), PIO 4 (70 / 120) gives 3 active clocks + 1 recovery clock = `31h`. `ctime=90,90` gives 3 + 3 = `33h`.

## What the DMA options actually do

DMA here means DMA **on the IDE cable only**. The host side is still the CPU reading and writing the data port. The driver never programs the 8237 DMA controller or a bus-master engine.

1. **Drive mode:** the drive is switched to the chosen mode with SET FEATURES `03h`, value `20h`+n (multiword) or `10h`+n (single-word) (`416Fh`, called from `12EFh`).
2. **Chip set-up:** the chip gets the DMA timing registers (`23h`/`24h`, `28h`/`29h`), and bit 4 of control register 7 / `0Ch` is set. The vendor register list doesn't name that bit; it is probably "drive DMA handshake on".
3. **Transfers:**
   - A disk read whose drive has the DMA flag (`[3Eh]` bit `400h` << drive) issues **READ DMA (`C8h`)** (`0378h`). Writes issue **WRITE DMA (`CAh`)** (`04CDh`).
   - Then, for each sector, the driver waits for DRQ in the alternate status register (`06F2h`). It moves the data with `rep insw`/`insd` (or `outsw`/`outsd`) on port `1F0h`, exactly as in PIO mode (`0385h`–`03A4h`).

So the 25PC10 must run the DMARQ/DMACK handshake with the drive itself, and buffer the data for the CPU's port reads. The likely benefit is that a drive with multiword DMA 2 but no PIO 4 (common in 1994–95) can still run at a 120 ns cycle. The 25VL01 has no such path, so the driver rejects `,a` on it.
