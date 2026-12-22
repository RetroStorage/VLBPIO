# cmd-cmd640x-vl-2.09

**Status:** commented (every routine, table, data area and chip register access in `disasm/CMD640X.VL.commented.lst`)

## What it is

- **Device / hardware:** CMD Technology PCI-0640 / 0640B local-bus IDE controller (VL-bus and PCI)
- **Vendor:** CMD Technology, Inc.
- **Version:** "CMD 32-Bit PCI-0640X IDE Driver V2.09 MB". The build stamp at 66h reads `950321 11:28` (21 Mar 1995).
- **Type:** DOS `.SYS` holding **two chained device headers**: a character device `$CMDIDE$` and a block device for drives the BIOS doesn't see. Shipped as `CMD640X.VL`, the VL-bus build of CMD640X.SYS.
- **CPU / architecture:** x86 real mode, 386+. Compiled C, Borland-style (`enter`/`leave`, args on the stack, `pop cx` cleanup), tiny model with CS=DS.

## Original image

| File | Size (bytes) | SHA-256 |
|------|--------------|---------|
| CMD640X.VL | 23261 | `bced06769a1760b25ca18353a412d18fb72efd70bb66298f08d87a5bcf64c689` |
| CMD640X.TXT | 5263 | `79aa579610f0257d88baaf74f3974c14aa1b3cdab57b5db4b9fe0ecd6cc5ed25` |

- **Source:** distribution disk (local collection `Retro\Drivers\VLB\Dos`)
- **Load address:** offset 0 in its segment
- **Entry point(s):** strategy `0513h` and interrupt `051Eh` (shared by both headers); INIT `5614h`; INT 13h handler `17ACh`

## Layout

| Range | Contents |
|-------|----------|
| `0000` | Header 1: next → `0012h`, attr `C000h` (char, IOCTL), name `$CMDIDE$` |
| `0012` | Header 2: next `FFFF:FFFF`, attr `08C0h` (block: open/close/removable, generic IOCTL, IOCTL query) |
| `0024–0057` | Command table, commands 00h–19h (see below) |
| `0066` | Build stamp `NO NAME` / `950321 11:28` |
| `0086/0088` | Old INT 13h vector |
| `00AE` | Switch flags word (see switch table) |
| `00BC–04C6` | Saved caller SS:SP and private stack (top `04C6h`) |
| `0500–2A83` | Resident code |
| `2A84–38B3` | Resident data: messages, timing tables, per-vendor drive timing table (Maxtor 7, QUANTUM, SAMSUNG, Conner) |
| `38B4–577F` | INIT-only code |
| `5780–5ADC` | INIT-only data: banner, switch names, PCI messages |

### Command dispatch (table at `24h`)

The interrupt routine switches to its private stack and rejects
commands ≥ 1Ah with status `8003h` (unknown command). It calls the
handler, ORs in the done bit, and sets the error bit if the handler
returned non-zero.

| Cmd | Handler | | Cmd | Handler |
|-----|---------|-|-----|---------|
| 00 INIT | 5614 | | 0D open / 0E close | 050A (return 0) |
| 01 media check | 2048 | | 0F removable media | 2351 |
| 02 build BPB | 2068 | | 13 generic IOCTL | 23C1 |
| 04 read, 08 write, 09 write+verify | 2190 | | 19 IOCTL query | 235B |
| all others | 0500 (return 3, unknown command) | | | |

### INIT (`5614h`)

DOS calls INIT once per header, and `[37E2h]` counts the calls:

1. **First call (`$CMDIDE$`):** sets default flags, prints the banner
   with the decoded copyright, parses switches (`532Dh`), prints the
   load segment and bus speed, then detects the chip (`43F4h`) and does
   the main hardware/drive setup and INT 13h hook (`494Ch`).
2. **Second call (block device):** `5290h` sets up the block units and
   prints "Rerouting INT 13h for drive 80h…". If `/P` was given, it then
   waits for a key (`43CBh`): the test at `5770h` is for flag 0002h.

### Chip detection

Register access goes through function pointers: `[96h]` write,
`[94h]` read, `[92h]` method.

- **PCI** (`40BEh`): INT 1Ah `B101h` (PCI BIOS present, "PC" signature
  check), then `B102h` (find device 1095:0640). Accessors are at
  `29C6h`/`29A7h`.
- **VL-bus** (`4173h`): writes index `50h` to port `178h` and reads
  port `17Ch`; the value must be neither `00h` nor `FFh` and have bit 5
  clear. Otherwise it tries `78h`/`7Ch`, where bit 5 must be set. The
  `5Bh` test writes `00h` afterwards; the old value is not kept. Accessors are at
  `2981h`/`295Ah`: the index goes to base|8 and the data to base|0Ch,
  with a chain of `jmp short` delays between them.
- Both paths verify the chip by writing `BDh` to register `5Bh`,
  reading it back, then clearing it. The low 2 bits of register `50h`
  go to `[A0h]` (revision?), and the device is rejected if it's < 1.

### Command-line switches (parser at `532Dh`, letter jump table at `55B7h`)

| Switch | Effect | Verbose name | Documented? |
|--------|--------|--------------|-------------|
| `/A<mhz>` | bus MHz → `[5780h]` | advtiming | yes |
| `/B` | flags \|= 0100h | diswrtback | yes |
| **`/CMD`** | flags \|= 0010h: prints the plain copyright, then both encoded copies raw, then **hangs** (`jmp $`) | — | **no** |
| `/D` | `[A2h]` = 0 (verbose) | verboseOn | yes |
| **`/FOO:BAR`** | flags \|= 0200h: skips the chip check (`4951h`), so the driver runs as a plain IDE driver with no chip accesses; also clears bit 0 (read-ahead toggling) | — | **no** |
| `/G` | flags \|= 0400h: no BIOS query, both primary drives taken from IDENTIFY and made block devices; chip register `04h` = `01h` | ignoreBIOS | **no** |
| `/H` | flags \|= 1000h, **never tested: no effect** | fasthost | yes |
| `/I<irq>` | secondary IRQ mask `[A8h]` = 1 << (irq−8); default 80h = IRQ 15 | — | yes |
| `/L` | flags \|= 0800h | LBAmode | yes |
| `/M<n>` | max multiple-sector count → `[37E4h]`. Default 0, so READ/WRITE MULTIPLE is **off unless `/M` is given** (`488Ah`) | maxmult= | **no** |
| `/N` | flags \|= 0008h | 16bit | yes |
| `/O<p><d><m>` | PIO override table `[37E5h + p*2 + d]` = m (p,d < 2; m < 5) | — | yes |
| `/P` | flags \|= 0002h: waits for a key at the end of INIT (`5770h`) | pause | yes |
| `/Q<irq>` | primary IRQ mask `[A9h]` | — | yes |
| `/R` | flags &= ~0001h | notoggleRA | **no** |
| `/S` | flags \|= 0080h | singlemode | yes |
| `/T` | flags &= ~4000h | truncate | yes |
| `/V` | flags \|= 0004h | noverify | yes |
| `/W` | accepted and ignored | — | no |
| `/X` | flags \|= 2000h | notuneprimary | yes |
| `/Y` | flags \|= 0040h | noseek | **no** |
| `/Z` | flags \|= 8000h | noINT13 | **no** |
| `/E /J /K /U` | "Invalid switch: /x" | | |

Note: the README says `/O` accepts modes 0–5, but the parser rejects
mode 5 (`cmp cl,5 / jnc`).

### Obfuscated copyright

The banner doesn't print the plain copyright string at `3574h`. It
prints an encoded copy at `35A2h`, decoded in place by `55EBh`: byte
*i* (1-based) becomes `ror(b − i, 1)`. A second encoded copy at `35D0h`
decodes to the same text with a leading space. The hidden `/CMD` switch
prints the plain copy and both encoded copies, then halts the machine,
which looks like a way for CMD to check whether a build was genuine or
had its copyright patched. The encoding is easy to reverse; it doesn't
hide any code.

### Timing (`/A<MHz>`, `3CA4h` → `3B59h` → `391Fh`)

Only with `/A`. Clock = 1000 / MHz ns (integer). The mode is IDENTIFY
word 51 bits 15–8; if words 64–70 are valid, the drive has IORDY (word 49
bit 11) and word 64 is not 0, mode 5/4/3 (word 64 bit 2/1/0) is set on the
drive with SET FEATURES 03h (`29E1h`) and the cycle comes from word 68.
Without IORDY the cycle is word 67. IORDY is never set in the chip. `/O`
replaces the mode; without `/O` the drive table at `3819h` (below) may.
Times per mode (table at `37E9h`, ns: setup, data active, command active, cycle):
0: 70/165/290/600, 1: 50/125/290/383, 2: 30/100/290/240, 3: 30/80/80/180,
4: 25/70/80/125, 5: 20/50/80/100.

- Setup clocks = ceil(setup / clock): ≤ 2 → `40h`, 3 → `80h`, 4 → `00h`, more → `C0h`.
- Active/recovery byte (`3AC2h`): active = ceil(active / clock), at least 2;
  recovery = ceil(cycle / clock) − active; ≤ 2 clocks gets one more clock
  (revision 1: 2); later revisions store recovery − 1 (data sheet n + 1),
  revision 1 stores the count itself. Active > 15 → 0, recovery > 16 → 0.
  Example `/A33`, PIO 4: setup `40h`, data `32h` (3 + 3 clocks = 180 ns), command `32h`.
- Written: primary `53h`/`54h` (drive 0), `55h`/`56h` (drive 1). Secondary
  `57h`/`58h` are shared: the slower setup and the larger nibbles of both drives
  are kept. `52h` (command timing, both channels) is merged the same way.
- INIT with `/A` sets `57h` &= `0Fh`, `58h` = `00h`, and `52h` = `00h` unless `/X`.
- **On VL-bus the secondary channel never gets `/A` timing**: drives added
  through `4C35h` (secondary, or primary with `/G`) are timed only when the
  chip was found on PCI (`4D07h`). So with `/A` on VL-bus the secondary stays
  at `58h` = `00h` (16 active + 17 recovery clocks).
- Drive table (`3819h`, 1Fh-byte entries): "Maxtor 7" → mode 1, "QUANTUM" →
  mode 0, "SAMSUNG" → mode 1, "Conner" → mode 1, each only for drives that
  report PIO 2 and no PIO 3/4. This is the "Overriding Vendor Mode" message.

### Read ahead and 32-bit transfers

- INIT (`3FCFh`) sets `51h` |= `C0h` and `57h` |= `0Ch`: read ahead off.
- Before every data command (`0C23h`) the driver clears the bits for that
  channel (primary `51h` bits 7–6, secondary `57h` bits 3–2; revision 1:
  `51h` bit 6 only), and sets them again after it (`13A6h`). So a register
  dump between commands shows `51h` = `C0h`, but the driver's own transfers
  run with read ahead on. `/R` or `/FOO:BAR` stops the toggling: read ahead stays off.
- Data moves with `rep insd/outsd` unless unit flag 01h: `/N`, IDENTIFY,
  READ/WRITE LONG and buffer commands, and secondary drives while `51h` bit 3
  (secondary channel on) is clear. On PCI only, if no secondary drive answers
  and bit 3 is clear, the driver sets it and scans again (`5248h`).
- INIT also sets `51h` bit 2 on revision ≥ 2 (VL-bus) or revision 3 (PCI); its meaning is not known.

### Private INT 13h API (`AH=BDh`, handler `1A95h`)

AL=00h install check (ES:BX = entry, DH = units), 03h/04h keep read ahead
on / toggle again, 05h raw ATA command block at ES:BX, 07h pointer to the
unit record, 09h pointer to the runtime flags at `ACh` (bit 2 makes the
driver hand every INT 13h call to DOS's disk handler, turning read ahead on
for all drives first), 0Ah read/write a chip register (CH = register,
CL = value, old value back in CL).

### Other details

- The block device holds the secondary-channel drives (`505Dh`) and, with
  `/G`, the primary ones: partitions of type 1, 4, 6 and the extended chain,
  at most 24 logical drives. Hooked INT 13h units are primary drives only.
- The INT 13h vector is `17AAh + 2` because `17AAh` holds the C function's
  `push si / push di` prologue; the handler body is inline assembler.
- Command timeout B6h ticks (10 s). Errors: ATA errors all map to DOS error
  06h (`20AAh`, `or al,2` makes the test always true); INT 13h status 04h maps
  to 02h, not 08h (`213Dh` falls through).
- Unused code: `05A8h`–`0620h`, `2934h`, `294Ch`, `3F2Fh`, and `28D3h`
  (which would put the old INT 08h vector into INT 1Ch).
- The first INIT call returns `[bp-8]`, which is never set on that path.
- Data decoded as code (not in `symbols/data-ranges.txt`): `1E87h`–`1EB2h`,
  `1F90h`–`1F9Fh`, `2160h`–`216Fh`, `2399h`–`23C0h`, `27DEh`–`2805h`,
  `390Fh`–`391Eh`. Marked in the commented listing.

## Tools used

- [disasm/CMD640X.VL.commented.lst](disasm/CMD640X.VL.commented.lst): the same listing with comments on every routine, the tables, the data areas and the chip register accesses

- NASM 3.02 `ndisasm` via `tools/disasm.sh cmd-cmd640x-vl-2.09 CMD640X.VL`,
  with the data ranges in [symbols/data-ranges.txt](symbols/data-ranges.txt)
  → [disasm/CMD640X.VL.raw.lst](disasm/CMD640X.VL.raw.lst)

## Helper routines identified

| Addr | Routine |
|------|---------|
| `06FE` | print char |
| `0711` | print NUL-terminated string |
| `072C` | print CR/LF |
| `0734` | print signed decimal (dword arg) |
| `0750` | print hex |
| `4379` | parse decimal number from far string |
| `43C1` | digit char − 30h (decimal only) |
| `43CB` | "Press any key to continue..." + INT 16h wait |
| `55EB` | decode obfuscated string in place |

## Open questions

- What is `51h` bit 2, set at INIT on later revisions?
- How does this compare with the CMD640X.SYS (PCI) and CMD640X2.SYS builds?
