# Emulated VL-bus IDE cards for 86Box

Source for VL-bus IDE controllers that [86Box](https://github.com/86Box/86Box)
doesn't have, made to test VLBPIO, IDETEST, HARDTIME and a BIOS without the
cards. Two ISA cards with a USB host chip (CH375B and CH376) are here too.
So is the 8-bit XT-IDE Rev 4.

**What these devices are.** Each is a model of the chip built from what
software does to it (the vendor drivers, Linux, our own tools) and from what
real cards answered and measured. Software that works here uses the right
ports in the right order. It can't show what only a real chip does, such as
timing that is too fast for a drive.

## Files

| File | What |
|---|---|
| `src/disk/*.c` | The devices. `hdc_ide_cmd640.c`, `hdc_ide_opti611.c` and `hdc_ide_qd6500.c` are 86Box's own files with our changes; the rest are new |
| `86box.patch` | The changes to 86Box's shared files: the device list, the headers, `CMakeLists.txt`, and `hdc_ide.c` (the data port's pace, the secondary channel, 32-bit moves) |
| `opti495-am5x86.patch` | Optional: lets the "[OPTi 495SX] DataExpert OPTI-495SX" machine take an Am5x86-133, as on our test board |

## Build

The patches are against 86Box commit `b9b4e10fa93e
`. On a later one they may need
small fixes by hand.

    git clone https://github.com/86Box/86Box.git
    cd 86Box
    git checkout b9b4e10fa93e

    git apply <this folder>/86box.patch
    git apply <this folder>/opti495-am5x86.patch    (optional)

Copy this folder's `src` over 86Box's `src`, then build as 86Box's own
documentation says. The cards are then in the list of hard disk controllers.

Not included: 86Box's ROM files, and any vendor's BIOS or driver.

## Devices

All take the primary channel (1F0h-1F7h, 3F6h, IRQ 14). The two-channel chips
(HT-6560A/B, QD6580, UM8672F, W83759A, 2015PL, Lion3+, SiS VL-IDE) take the
secondary too (170h-177h, 376h, IRQ 15); see "Secondary channels" below.
Timing is written to the 86Box log and paces the data port; see "Speed" below.

| Device (hdc_1 =) | File | Ports | What it models |
|---|---|---|---|
| `ide_pdc20230c_vlb` | `src/disk/hdc_ide_pdc20230.c` | task file | Config mode on the task file: `in 1F5h`; `1F2h` ← `1F2h \| 80h`; `in 1F2h`; `in 3F6h` ×2; `in 1F2h` ×2 enters it, with no other 1F2h-1F7h/3F6h access between. In config mode the chip answers 1F0h-1F7h (the drive is cut off): 1F2h (bit 7 reads 0), 1F3h speed, 1F4h enables; `in 1F5h` leaves |
| `ide_pdc20630_vlb` | the same | + 1F8h/1F9h | As above, and with 1F4h bit 3 set an index register at 1F8h whose bits 0-2 read back (the 20630 test). Multiword DMA the PROMISE.SYS 3.3 way (below) |
| `ide_ht6560a_vlb` | `src/disk/hdc_ide_ht6560.c` | 3E6h, 1F6h | Reads of 3E6h answer 0Fh until four have been made; then the chip is open: reads answer 00h and every write to 3E6h is the config byte. A config write arms the timing: the next 1F6h write is the timing byte (it reaches the drive too) and closes the chip. Writes while closed are ignored. Douglar's card answers 0Fh 0Fh 0Fh 00h to the probe |
| `ide_ht6560b_vlb` | the same | 3E6h, 1F6h | The same with the 6560B's answers, 03h and BFh (Douglar's card: 03h 03h 03h BFh) |
| `ide_qd6580_vlb` | `src/disk/hdc_ide_qd6580.c` | 30h or B0h (+0-3) | Config at base+1 = A0h + bit 1 (base B0h) + bit 0 (primary); timing at base+0 and base+2, control at base+3. Control bits 0-1 are jumpers and read only (options): bit 0 (JP5) = one channel, base+0/base+2 for its drives 0/1, and the secondary absent; clear, base+0 times both primary drives and base+2 both secondary ones. Bit 1 = hard drives only |
| `ide_um8672f_vlb` | `src/disk/hdc_ide_um8672f.c` | 108h/109h | 5Ah to 108h unlocks, A5h locks; index/data; reg D5h = A0h (ID); D0h-D3h time primary drives 0/1 and secondary drives 0/1; D4h bit 3 turns the primary on, bit 2 the secondary (both at reset) |
| `ide_w83759a_vlb` | `src/disk/hdc_ide_w83759a.c` | 5B0h (+0, 4, 8, 0Ch) | base+0 latch that reads back at base+0Ch; index base+4 / data base+8 for regs 80h-8Fh; 80h bit 7 set (software timing), 87h = 0Ah (rev A). Two channels: 88h-8Bh and 8Ch-8Fh, 81h bits 0-1 turn them on. Base selectable |
| `ide_qd6500_vlb` | upstream `hdc_ide_qd6500.c` (+ local logging) | 30h or B0h (+0, 1) | Upstream's model, measured on a real QD6500A, and it matches Douglar's card: config at base+1 = C0h + 01h (primary) + 02h (base B0h) + 04h (ID3: VL-bus at or under 33 MHz) = C7h; Timer1 at base+0, bit 3 always reads 1. Nothing at base+2 or base+3 (no second timing or control register). Local changes: every access to base+0-7 goes to the 86Box log, a programmed Timer1 runs at the pace HARDTIME measured instead of upstream's fixed waits per QD6500.SYS profile, and upstream's 97 us a sector falls between sectors (at the next status read), not inside the data |
| `ide_adi2_vlb` | `src/disk/hdc_ide_adi2.c` | 0AD4h, 34h or B4h (+0, 4, 8) | ID port at base: writing the chip's ID (30h-33h, an option) selects it and it reads back; any other value deselects it (reads FFh), so the ID echoes and the next value doesn't. Index base+4 / data base+8 for registers 0-15 while selected: 3/4 and 8/9 timing, 6/11 bit 7 read ahead, 13 revision |
| `ide_vt83c461_vlb` | `src/disk/hdc_ide_vt83c461.c` | F0B4h, F0B8h, F0BCh | 03h to F0B4h opens, 04h closes; index F0B8h / data F0BCh; register 07h keeps bits 0-1 (FFh reads 03h); 03h/04h and 08h/09h timing |
| `ide_add2_vlb` | `src/disk/hdc_ide_add2.c` | 100h-1C0h (+0, 1) | ID reads: 85h, index, 85h, then base+1 reads 0Ah = 41h, 17h = B5h. Timing: index then value, no 85h, registers 80h-83h and 87h, not readable |
| `ide_lion3_vlb` | `src/disk/hdc_ide_lion3.c` | task file | Window opened by `in 1F3h, 1F2h, 3F6h, 3F6h, 1F2h, 1F2h` with nothing else between; then 1F0h index / 1F1h data for registers 0-7 (5 = 70h: bits 7-5 = 011b), and `in 1F5h` closes it. The drive is cut off while it's open. Registers 0, 1 time the primary's drives, 2, 3 the second port's (taken from LION3.SYS's tables); the second port (170h, `ide_vlb_2ch_device`) is absent until register 6 bit 7 is set, as the vendor's IDEPORT2.SYS does |
| `ide_sisvl_vlb` | `src/disk/hdc_ide_sisvl.c` | task file | `in 1F3h`, `in 1F2h` ×4, `out 1F2h,F3h` unlocks; then `1F2h` reads D3h, and the writes go wait states, B5h, options, last byte, as S134XM1/SIS611 write them (each also reaches the drive). The first read after a write shows the register just written, the reads after it the next one; the wait states always read FFh. The option "Chip" picks the 83C601 (the default) or the 83C611: they differ in the low digit of the second byte (1 or 3), the options and last byte at power-on (00h 0Ch or 0Ch 0Eh) and the speed. The reads are one run on each real card; any other task-file access ends it. The wait-state byte's low nibble times the primary, the high nibble the secondary |
| `ide_vicx_vlb` | `src/disk/hdc_ide_vicx.c` | 26h, 2Ah, 2Eh or 34h (+0, 1) | Card 0-7 (an option). `50h+n`, `58h+n` to the index port unlocks; register 0Fh = 09h read-only, 01h read/write, 02h bits 7-5 = card, 04h/05h and 08h/09h timing |
| `ide_2015pl_vlb` | `src/disk/hdc_ide_2015pl.c` | B0h or E0h (+0, 4) | Index / data at +4, registers 0-7 read/write; 00h/01h primary timing, 02h/03h secondary, 04h bit 5 secondary on (off at power-on, so the secondary is absent until it's set). Default B0h, where IDETEST found Douglar's card |

The task-file devices (Promise, Holtek) watch ports that the IDE device also
serves. 86Box runs every handler on a port and ANDs their reads, so a watcher
that answers FFh leaves the drive's value alone. The watchers are put after
the IDE handlers (again at each reset) because a handler may only remove the
ones before it while a port is being served.

### Speed

A data-port transfer starts no sooner than the chip's time after the last one
did. The CPU's own time in between counts towards it, so a slow CPU isn't
slowed further. The times are what HARDTIME measured on Douglar's cards with
an Am5x86-133 at 33.3 MHz, in bus clocks:

    16-bit = active + max(recovery + k16, f16)
    32-bit = 2 x active + max(2 x recovery + k32, recovery + f32), at least t32

`ide_set_drive_pio_clocks()` takes active, recovery and the chip's
`ide_pio_extra_t` (k16, k32, f16, f32, t32), one for reads and one for writes
and per prefetch state; `ide_set_drive_pio_times()` takes the two times
outright, for the chips that don't fit (SiS, 2015PL, ADD2, CMD 640, the VIA
with read ahead off, UM8672F's slow settings). What each chip adds is in its
`*_timing()` function.

Checked 2026-12-22 by running HARDTIME in the emulator on 16 cards, some 2,200
reads: about 0.1 clocks from the real card on 16-bit reads and 0.3 on 32-bit.
The exceptions:

- A 16-bit read takes at least 8 clocks here, 7 on the board: the emulated
  CPU's `rep insw` is a clock slower.
- Writes aren't checked: the emulated disk refuses WRITE BUFFER.
- The VIC-X's cycle is active + recovery, never measured on a card.
- Nothing models a drive that can't keep up with a fast setting.
- The SiS 83C601 and 83C611 are timed apart, checked 2026-12-27: 61 reads, 0.2
  clocks off on average and 0.5 at worst. The real 83C601 hangs at wait state 0
  with prefetch on; the emulated one doesn't.

**Promise DMA.** Only the PDC20630 has it (PROMISE.SYS 3.3 uses it only after the
1F8h test passes). It's the chip's own DMA, not ISA DMA: the
host moves the data through 1F0h with 32-bit `in`/`out`, and register 7 of the
1F8h/1F9h pair reports progress (02h = sector ready to read, 01h = ready for
data to write, 10h = done). The device hooks 86Box's bus-master interface, so
the drive reports ATA-4 with multiword DMA 0-2 and takes READ DMA (C8h) and
WRITE DMA (CAh); while a transfer runs the device answers 1F0h from its
buffer, and the drive's IRQ 14 is passed through at the end. The PDC20230C
has no bus master, so the drive reports no DMA (IDENTIFY word 49 = 0C00h,
word 63 = 0) and aborts C8h/CAh (status 51h, error 04h), and register 7 reads
FFh. This is for the drivers: VLBPIO doesn't use
DMA.

The HT-6560 devices have an option, "Timing write to 1F6h also reaches the
drive" (on by default). Off, the drive keeps its old select value when the chip
takes a 1F6h write as timing. That's for testing what happens if the real chip
swallows that write; nobody knows which the real one does.

**HT-6560A wedge.** The 6560A has a second option, "Wedge on a 32-bit
data-port read with no data waiting" (on by default). On Douglar's board a
32-bit read of 1F0h while the drive had no DRQ hung the bus: MR BIOS's 32-bit
check (33h, then CCh, to the sector count, each followed by a dword from 1F0h)
stopped POST right after it, with prefetch on. 86Box can't stall an I/O read, so on such a read the device wedges the
board instead: every register reads 80h (BSY) and every write is dropped,
until a hard reset. Software then times out where the board hung, and the log
says "HT-6560A: wedged". The IDE core's `ide_set_idle32_hook()` and
`ide_set_board_wedged()` do it. Not known: whether a 16-bit read, or prefetch
off, wedges the chip too; the model wedges on any 32-bit read with no DRQ.
The 6560B doesn't wedge: Douglar's booted the same BIOS with 32-bit on.

**Secondary channels.** The IDE core has an "absent" state per board
(`ide_set_board_absent()`): every register reads FFh, as an empty ISA port,
and writes are dropped, until the device turns the channel on again. A chip
whose channel-on bit is clear (UM8672F D4h, 2015PL 04h, W83759A 81h bits 0-1, the QD6580's JP5)
sets it. Each channel's timing slows its own drives. The CMD 640 (upstream's
device) already turned its secondary on and off with 51h bit 3; it now also
slows the secondary drives by 57h/58h (one setting for both, Linux cmd640's
layout) and applies read ahead's 32-bit narrowing from 57h bits 2-3. The
QD6500 (upstream) keeps its JP4 strap: primary or secondary, not both. The W83759A
has both channels: 88h-8Bh time the primary's drives and 8Ch-8Fh the
secondary's (the data sheet's PD0, PD1, SD0, SD1); 81h is 03h at reset, both
on. Upstream's OPTi 82C611 already had a variant strapped to 170h, never
listed; here it is selectable as `ide_opti611_vlb_sec` (`hdc_1`), with a plain
port at 1F0h beside it.

**Holtek, one channel at a time.** The HT-6560A/B's config bit 0 picks the
channel the chip serves (6560B: clear = primary, as HTIDE's PSPORT; 6560A:
set = primary), and the timing byte goes to that channel's base+6 (1F6h or
176h); each channel keeps its own timing. HTIDE 2.41 parks a 6560B on 170h,
and then the primary stops answering, so the chip seems to serve one channel
at a time. With the option "Serves one channel at a time" (on by default) the
channel not selected is absent until config selects it again. Off, both
channels answer and only the timing follows config.

**CMD 640 32-bit.** On the VL-bus CMD 640 (`hdc_ide_cmd640.c`), a 32-bit
access to the data port can move only 16 bits, as on a 16-bit board: the high
half goes to the sector count port. That follows Douglar's PCI0640B: with read
ahead on for the drive (51h bit 6 clear for drive 0, bit 7 for drive 1),
32-bit works in READ/WRITE SECTORS and READ/WRITE MULTIPLE but moves 16 bits in
IDENTIFY and WRITE BUFFER; with it off, it moves 16 bits in every command. The
IDE core's `ide_set_drive_narrow32()` (`IDE_NARROW32_NEVER`, `_ALWAYS`,
`_BUT_SECTORS`) does it. With the change IDETEST gives what the board gave:
read ahead off, "each read moved only 16 bits"; on, its IDENTIFY check says
No but the raw test runs 32-bit and verifies.

## CH375B USB disk card

`src/disk/hdc_ch37x.c`: an ISA card with a WCH CH375B USB host chip and a
stick on it, like the Lo-tech ISA USB card. It's there to
test a USB disk module for the XTIDE Universal BIOS (XUB). Like the
chips above, it's a model built from WCH's CH375 datasheet (version 3E) and
from what that module does, not from a card. The CH376 is a device of its
own (next section).

`hdc_2 = ch375b_isa`. GET_IC_VER answers B7h. The commands:
- CHECK_EXIST (06h), RESET_ALL (05h), SET_USB_MODE (15h), GET_STATUS (22h).
- DISK_INIT (51h), and DISK_SIZE (53h): 8 bytes, the sectors and the sector
  size, big-endian, read with RD_USB_DATA (28h).
- DISK_READ and DISK_WRITE (54h, 56h): the LBA, low byte first, then a
  count (0 = 256). Each 64-byte block raises 1Dh or 1Eh and moves with
  RD_USB_DATA or WR_USB_DATA7 (2Bh); DISK_RD_GO and DISK_WR_GO (55h, 57h) go
  on to the next. The last block ends in 14h.
- DISK_RESET, DISK_INQUIRY, DISK_READY and DISK_R_SENSE (52h, 58h-5Ah).

What's left out:
- Any other command is ignored (logged as "not modelled"), the CH376's
  included.
- USB device mode.
- The IRQ: INT# is only read back, in bit 7 of the command port (0 = an
  interrupt waiting).
- The CH375 before the B, which shows INT# on the data port.

Behaviour:
- **Reset:** RESET_ALL makes the chip deaf for 40 ms: reads give FFh and
  commands are dropped.
- **Host mode:** SET_USB_MODE 05h or 06h answers 51h and, with a stick,
  raises USB_INT_CONNECT (15h) 10 ms later.
- **Timing:** DISK_INIT takes 50 ms, other disk commands 1 ms. The first
  block of a sector takes 0.5 ms, the rest 60 µs each.
- **Errors:**
  - with no stick, or not in host mode, a disk command gives 16h
    (disconnect);
  - before DISK_INIT, or past the end of the stick, 1Fh (disk error).

Options:
- `base`: 260h-360h, default 2C0h.
- `fast`: the Lo-tech Fast mode. 16-bit data at the base (each word is two
  data-port transfers, low byte first), byte data at base + 1, command at
  base + 2. Off: data at the base, command at base + 1.
- `image`: the stick, a raw image of 512-byte sectors (relative to the VM's
  folder). Writes go to the file at once. A read-only file makes writes
  fail with 1Fh.

The config section is `[WCH CH375B USB disk (ISA) #2]`, for `hdc_2`.

**Log:** lines start with `CH375B:`. Each read or write ends in one line
that says how its data moved, for example:

    CH375B: read LBA 5, 2 of 2 sectors, INT 14; data as 512 words, 16 bytes

- Words are 16-bit transfers at the base (Fast mode).
- Bytes are byte transfers at the data port, counting each 64-byte block's
  length byte.
- So Fast mode gives 32 words and 1 byte a block, and 8-bit mode gives 65
  bytes.

One line each:
- a byte access to the 16-bit port (dropped, or read as FFh: Auto's 8-bit
  probe of a Fast-mode card shows up here);
- a word access to another port (split into two byte accesses);
- a word access at the base outside a transfer.

## CH376 USB disk card, with files

`src/disk/hdc_ch376.c`, `hdc_2 = ch376_isa`: the same kind of ISA card with
a WCH CH376, in USB host mode. It has the disk commands, as the CH375B has
them plus the CH376's own, and the chip's file commands on a FAT12, FAT16 or
FAT32 stick. The ports, the Fast mode, the options (`base`, `fast`, `image`)
and the word and byte counts in the log are the CH375B's. The config section
is `[WCH CH376 USB disk (ISA) #2]`, and log lines start with `CH376:`.

It's a model built from what software does with the chip: XUB's earlier
CH376 path and the open-source Ch376msc driver, with WCH's command codes.
The datasheet itself couldn't be read here, and there's no card to check it
on, so details the driver doesn't show are guesses. They're listed below.

**Disk commands:**
- GET_IC_VER answers 43h; RESET_ALL makes the chip deaf for 35 ms.
- CHECK_EXIST, SET_USB_MODE, GET_STATUS.
- DISK_CONNECT (30h) and DISK_INIT (51h).
- DISK_MOUNT (31h) also finds the FAT volume (below).
- DISK_CAPACITY (3Eh): 4 bytes, little-endian. DISK_SIZE (53h): the
  CH375's 8 big-endian bytes.
- DISK_READ, DISK_WRITE, DISK_RD_GO, DISK_WR_GO: 64-byte blocks through
  RD_USB_DATA0 (27h; RD_USB_DATA 28h works the same) and WR_HOST_DATA
  (2Ch).
- DISK_RESET, DISK_INQUIRY, DISK_READY, DISK_R_SENSE.
- The CH375's WR_USB_DATA7 (2Bh) is not taken: on a CH376 it's a device-mode
  command.

**The volume:**
- DISK_MOUNT takes sector 0 as the volume if it holds a BPB (a
  "superfloppy").
- Otherwise it takes the first FAT partition in the partition table: types
  01h, 04h, 06h, 0Bh, 0Ch or 0Eh, or their hidden forms.
- The FAT type comes from the cluster count, as Microsoft's rule has it.
- DISK_MOUNT answers:
  - 14h on success;
  - 84h (ERR_LARGE_SECTOR) when sectors aren't 512 bytes;
  - 92h (ERR_TYPE_ERROR) when the partitions are none of those types;
  - A1h (ERR_BPB_ERROR) with no FAT at all.
- The sector commands work after DISK_MOUNT either way, as XUB's
  mount-then-size sequence expects.
- File commands before a successful DISK_MOUNT answer 82h
  (ERR_DISK_DISCON).

**File commands** (all end in an interrupt unless noted):

| Command | In | Out |
|---|---|---|
| SET_FILE_NAME (2Fh) | the name, 00h at the end | no interrupt |
| FILE_OPEN (32h) | | 14h file open, 41h a directory (now the current one), 42h not found; with `*`, 1Dh per match |
| FILE_ENUM_GO (33h) | | 1Dh the next match, 42h no more |
| FILE_CREATE (34h) | | 14h, the file open and empty |
| DIR_CREATE (40h) | | 14h, the directory open and current; 43h if a file has the name |
| FILE_ERASE (35h) | | 14h |
| FILE_CLOSE (36h) | 1 stores the length, 0 doesn't | 14h |
| BYTE_LOCATE (39h) | offset, 4 bytes (FFFFFFFFh: the end) | 14h; RD_USB_DATA0 gives the sector's LBA, FFFFFFFFh at the end |
| BYTE_READ (3Ah) | count, 2 bytes | 1Dh per block (RD_USB_DATA0, then BYTE_RD_GO 3Bh), 14h at the end |
| BYTE_WRITE (3Ch) | count, 2 bytes (0: store the length) | 1Eh per block (WR_REQ_DATA 2Dh gives the length, then the data, then BYTE_WR_GO 3Dh), 14h at the end |
| DIR_INFO_READ (37h) | FFh: the open file's entry; 0-15: that entry of the directory sector touched last | 14h; RD_USB_DATA0 gives the 32 bytes |
| WR_OFS_DATA (2Eh) | offset, length, data, into the buffer | no interrupt |
| DIR_INFO_SAVE (38h) | | 14h; the buffer's 32 bytes go back to the entry DIR_INFO_READ read |
| DISK_QUERY (3Fh) | | 14h; 9 bytes: volume sectors, free sectors (4 each, little-endian), FAT type 1/2/3 |
| SEC_LOCATE (4Ah) | sector offset, 4 bytes | 14h; the LBA as for BYTE_LOCATE |
| SEC_READ / SEC_WRITE (4Bh, 4Ch) | count | 14h; 8 bytes: the sectors allowed (to the end of the cluster, and for reads the file), then their first LBA, for DISK_READ / DISK_WRITE |
| READ_VAR8 / READ_VAR32 (0Ah, 0Ch) | the variable | 1 or 4 bytes, no interrupt. GET_FILE_SIZE is READ_VAR32 68h |
| WRITE_VAR32 (0Dh) | variable, 4 bytes | no interrupt. 68h sets the file size (SET_FILE_SIZE), 6Ch the offset |

**Names:**
- "/NAME.EXT" is in the root; "NAME.EXT" is in the directory opened last.
  "/" opens the root, and "" opens nothing.
- One level a name: a name with a second "/" is not found, and is logged.
- Names are 8.3, compared as given with no change of case; real sticks
  hold upper case.
- A name over 14 characters is logged but still used.
- A trailing `*` enumerates the names that begin with what's before it.
  The scan skips deleted, long-name and volume-label entries, and each
  match's 32-byte entry is read with RD_USB_DATA0.

**Data blocks:** BYTE_READ and BYTE_WRITE move at most 255 bytes a block
(the length is one byte), and never across a sector. So a 1,300-byte read
takes 8 blocks: 255, 255, 2 for each sector, then 255, 21.

**Lengths:** the length in the directory entry changes only on FILE_CLOSE
with 1, BYTE_WRITE of 0 bytes, or DIR_INFO_SAVE. A file written and closed
with 0 keeps its old length on disk, though its clusters are allocated. The
first cluster goes into the entry as soon as it's allocated.

**What else it does:**
- FILE_OPEN closes the open file without storing its length.
- FILE_ERASE deletes the open file if there is one, whatever the name says,
  as the driver's notes warn.
- FILE_CREATE on an existing file empties it; on a directory it gives 43h.
- New entries are dated 2004-01-01 00:00, attribute 20h (10h for
  directories). A new directory gets "." and ".." entries.
- Both FATs are written. On FAT32 the FSInfo free count and next-free hint
  are set to "unknown" on the first change, so DOS and Windows count again.

**Guesses** (not in the driver; check them against a card or the
datasheet):
- the 255-byte block limit and the sector boundary;
- what BYTE_LOCATE and SEC_LOCATE return;
- DIR_INFO_READ 0-15;
- the variable addresses other than 68h;
- the ERR_ codes for the failures above;
- that a second "/" is refused.

Left out:
- USB device mode, SD cards, the serial and SPI interfaces and the IRQ;
- long file names;
- erasing a directory with files in it frees the directory but not its
  files (logged);
- BYTE_READ of a directory reads nothing.

## XT-IDE Rev 4

`src/disk/hdc_xtide_rev4.c`, `hdc_1 = xtide_rev4`: the 8-bit ISA card by
Glitch Works and the VCF forums (4, 4A and 4B; Rev 2 and 3 work alike).
86Box's own `xtide` has the Rev 1 register map only. The decoding is from the
card's schematic, the switches from minuszerodegrees.net. There was no card
to check it on.

- **Mode, J1/J2 (`hi_speed`, 1 by default):** hi-speed swaps A0 and A3.

  | | Compatibility | Hi-speed |
  |---|---|---|
  | Data, low and high byte | 0, 8 | 0, 1 |
  | Registers 1, 3, 5, 7 | 1, 3, 5, 7 | 8, A, C, E |
  | Registers 2, 4, 6 | 2, 4, 6 | 2, 4, 6 |
  | Alternate status | E | 7 |

- **High byte:** reads and writes have a latch each. A write needs the high
  byte first, so a word OUT in hi-speed mode writes wrong data, as on the card.
- **ROM, SW2:** `bios_addr`, `rom_enabled`, `rom_writes_enabled`, and `eeprom`
  (0 = 28C64, 8 KB; 1 = 28C256, 32 KB). It takes the EEPROM's protect commands,
  so XTIDECFG can flash it. What was flashed is kept in
  `nvr\xtide_rev4_<n>.nvr`, and used while `bios` names the same image; delete
  it to go back. Writes are instant.
- **IRQ, J5 (`irq`):** none by default; XUB doesn't use it.
- **ROM images (`bios`):** `ide_xt_r4.bin` and `ide_xtp_r4.bin` (`xt_r4`,
  `xtp_r4`) are 86Box's `ide_xt.bin` and `ide_xtp.bin` (XUB r631) set for
  XTIDE rev 2: byte 52h is 08h instead of 06h, and the checksum fixed.
  Make them that way; they aren't included. `xt`, `xt_plus` and
  `xt_115` are for compatibility mode.
- **Not modelled:** the drive address register, slot 8, J4.

