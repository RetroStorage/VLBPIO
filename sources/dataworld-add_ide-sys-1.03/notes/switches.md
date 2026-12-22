# ADD_IDE.SYS command-line switches

Example from ADD_IDE.txt: `DEVICE=C:\ADD_IDE\ADD_IDE.SYS D0:S/20 R/68 W/FF M/FF P/11`.
The installer's benchmark writes these values for each drive.

Offsets are in the decrypted image ([../disasm/ADD_IDE.dec.SYS.raw.lst](../disasm/ADD_IDE.dec.SYS.raw.lst)).

## Parsing (`0E0Dh`–`0F59h`)

- **Drive selector:** `D0:` and `D1:` pick the drive. Each drive has a 16-byte settings block, at `cs:80h` for D0 and `cs:90h` for D1.
- **Values:** each is two hex digits after the slash, so `S/20` = 20h = 32.

| Switch | Stored at | Goes to chip register | What it does |
|---|---|---|---|
| `S/xx` | block+0 (and a "given" flag in block+0Ch) | none | Block size for **SET MULTIPLE** (ATA `C6h`, routine `0992h`): sectors per interrupt. If the drive rejects it, the driver drops to 1. `S/20` = 32 sectors |
| `R/xx` | block+2 (copy at block+0Dh) | `80h` (D0) / `82h` (D1) | **Read timing**: low 4 bits = active clocks − 1, high 4 bits = recovery clocks − 1 |
| `W/xx` | block+3 | `81h` (D0) / `83h` (D1) | **Write timing**, same layout as R |
| `M/xx` | block+4 | `84h` (shared) | **Other I/O access timing** (the non-data IDE registers), same layout, shared by both drives |
| `P/xx` | block+5, and `[8Fh]` while that drive is in use | `87h` (shared) | **Mode bits.** Bit 4 (`10h`): 32-bit data transfers (`rep insd`/`outsd` instead of `insw`/`outsw`). Bit 0 (`01h`): read-ahead (below) |
| `X/` | flag at `[157Bh]` bit 0 | none | Undocumented. **Skips the start-up speed check** (below). The same flag is set by a hooked interrupt handler at `123Dh`, matching the README: "This test may cause a time delay. Press any key will…" |

## How the values reach the chip (`01BEh`)

Every time the driver switches drive, it writes R, W, M and P to the drive's registers through the unlocked index/data pair. It then writes `06h` to the index port.

## P bit 0: read-ahead

With bit 0 set, the transfer loop takes the `03E4h` path for every sector after the first. For each sector it reads one word (or dword) into the buffer, steps the buffer pointer back over it, then reads the full sector over the top. This is an inference: it fits a read-ahead or prefetch mode where the chip has already fetched the start of the next sector, and the first word read has to be thrown away. In `P/11`, both 32-bit I/O and this mode are on.

## Field layout, from the installer INST.EXE

INST.EXE 1.03 ([../../dataworld-inst-exe/](../../dataworld-inst-exe/)) builds the switch string from a template, "D0:S/00 R/00 W/00 M/00 P/00" (`5D90h`), at `4ED1h`. It keeps one byte per field. Its "User define setting" screen and results table name them:

| Switch | Installer screen label | Encoding |
|---|---|---|
| `S/xx` | CONTROLLER BLOCK SIZE | Sectors per SET MULTIPLE block |
| `R/xx` | READ I/O ACCESS CYCLE: active cycle, recovery cycle | Low 4 bits = read **active** clocks − 1. High 4 bits = read **recovery** clocks − 1. The results table prints them as "Read/ac" = low + 1 and "Read/rc" = high + 1 (`4C96h`) |
| `W/xx` | WRITE I/O ACCESS CYCLE: active cycle, recovery cycle | Same layout as R, for writes |
| `M/xx` | OTHER I/O ACCESS CYCLE (for both hard disks): active cycle, recovery cycle | Same layout, for the non-data IDE registers. Shared by both drives, as the driver's register `84h` is |
| `P/xx` | READ AHEAD, POST WRITE, NO. OF WAIT STATE FOR READ, NO. OF WAIT STATE FOR WRITE | Bit field, below |

**Examples:** `R/68` = read active 9 clocks, recovery 7 clocks. `FF` = 16 + 16 clocks, the slowest, which is the installer's default for R, W and M (`4F7Bh`).

### P bits

| Bit | Meaning | Evidence |
|---|---|---|
| 0 (`01h`) | Read-ahead on | Results table prints "enable" when set (`4CC6h`). The auto test clears it after a failure (`3E5Eh`). The driver uses its read-ahead read path |
| 2 (`04h`) | No wait state for reads | Results table prints wait-state 0 if set, 1 if clear (`4CB6h`) |
| 4 (`10h`) | 32-bit data transfers | The driver uses `rep insd`/`outsd` when set. On its slowest fallback, the auto test keeps only this bit (`and 10h`, `43D7h`) |
| 1 (`02h`) | POST WRITE (write posting) on | User-define screen, field 08. See below |
| 3 (`08h`) | Write wait states | User-define screen, field 0A. Probably the same polarity as bit 2 (set = no wait state), but not confirmed. See below |
| 5–7 | Unknown | Set in the installer default `E0h`. The auto test starts from `80h`. When the test resets the timing registers to `FF`, it keeps only these bits (`and 0E0h`, `3108h`, `312Eh`) |

`P/11` (the README example) = 32-bit transfers + read-ahead, with one wait state on reads.

#### Bits 1 and 3

The "User define setting" screen (`243Eh`) has one display handler and one edit handler per field, reached through a table at `24A2h`. The four P fields all work on one byte of the screen's state (`[bp+11h]`, set to `1Fh` on entry at `186Eh`):

| Field | Label | Bit | Edit handler | Display |
|---|---|---|---|---|
| 07 | READ AHEAD | 0 | `273Ch` | `2786h`: "OFF" / " ON" |
| 08 | POST WRITE | 1 | `2761h` | `279Ah`: "OFF" / " ON", same strings as READ AHEAD |
| 09 | NO. OF WAIT STATE FOR READ | 2 | `27ACh` | `27F6h`: "0" / "1" |
| 0A | NO. OF WAIT STATE FOR WRITE | 3 | `27D1h` | `2806h`: "0" / "1", same strings as the read field |

Each edit handler flips its bit when the left or right arrow key is pressed (`xor al,02h` / `xor al,08h`).

So bit 1 is POST WRITE and bit 3 is the write wait state. The screen labels and handlers settle that. How they behave on the chip is less certain:
- **Polarity of bit 3.** The screen shows bit 2 *set* as "1", but the results table (`4CB6h`, `5130h`) prints bit 2 set as wait state **0**, and the auto test ends with bit 2 clear (`3CF6h`). The results table drives the real switch value, so trust it: bit 2 set = no read wait state. Bit 3 most likely follows the same rule for writes, but no code in INST.EXE reads bit 3 from a real P value to confirm it.
- **In version 1.03, the screen's byte is never copied out.** On exit (`18C3h`), only block size and the R/W bytes are saved, to `1465h`–`146Eh`. Nothing reads `[bp+11h]` outside the screen handlers. So bits 1 and 3 can't be set through INST.EXE 1.03; they can only be typed into `P/` by hand.
- **The auto test never sets bits 1 or 3.** It only sets or clears bits 0, 2, 4 and 7.
- **The driver doesn't test bits 1 or 3.** ADD_IDE.SYS checks only bits 0 and 4 of `[cs:8Fh]`. It writes the whole byte to chip register `87h`, so bits 1 and 3 work only on the chip.

To check on hardware: write posting and the write wait state can corrupt data if the drive can't keep up, so test them with a write-and-verify pass, not a read benchmark.

### Auto detect

The auto test starts from `P = 80h` and R = `FF` (`3B32h`). It times transfers at each block size, then tightens or loosens the R active/recovery counts one step at a time ("+"/"-" speed level, F5 to adjust). It keeps the fastest setting that passes a verify ("(Verify OK)").

## Start-up speed check, and what X/ skips

1. **Safe read (`1014h`):** register `87h` (P) is set to `00h`, so 32-bit I/O and read-ahead are off. The driver reads the first 8 sectors of the disk (cylinder 0, head 0, sector 1) into a buffer at `15B0h`.
2. **Real read (`104Ch`):** the drive's own settings are loaded (`01BEh`) and the same 8 sectors are read into a second buffer, `2000h` further on.
3. **Compare (`1073h`):** the two buffers are compared word by word (`repe cmpsw`, 800h words). If they differ, bit 7 of the drive's flag byte (block+0Ch) is set to mark the settings as failed.

With the skip flag set (by `X/` or by the interrupt handler):
- the safe read and the compare are skipped;
- the transfer code doesn't wait on the drive (`10BCh`, `10D1h`, `1106h`);
- the busy-wait loops at `11B3h` and `11E9h` stop counting down their timeouts.

So the check is skipped completely.
