# VLBPIO
Everything about VLB IDE controllers

DOS tools for VL-bus IDE controllers.

| Tool | What it does | Manual |
|---|---|---|
| [VLBPIO](vlbpio/) | Sets the PIO speed of a VL-bus IDE controller and its drives, with one command and the same six levels on every chip | [README](vlbpio/README.md), [VLBPIO.TXT](vlbpio/VLBPIO.TXT) |
| [IDETEST](idetest/) | Reports the system, the controller and the drives, then tests the disk on the IDE ports, without INT 13h. Writes a log and a CSV row | [README](idetest/README.md), [IDETEST.TXT](idetest/IDETEST.TXT) |
| [HARDTIME](hardtime/) | Times the data port at every setting a chip takes (16/32-bit, read/write, prefetch off/on) into a CSV | [README](hardtime/README.md), [HARDTIME.TXT](hardtime/HARDTIME.TXT) |
| [QUAKECPY](quakecpy/) | Times the copy of a folder through DOS and the BIOS, as a real-world disk benchmark, and logs a CSV line, with a header row in a new log: the PC, the INT 13h handler, the card and its settings | [QUAKECPY.TXT](quakecpy/QUAKECPY.TXT) |

[`deploy/`](deploy/) has the programs ready to copy to the DOS PC: the four EXEs and their manuals.

`common/` holds the code they share: the chip probes and timing readouts (`detect.c`), the system, BIOS and drive reports, and the screen and log output.

[docs/CHIP-LIST.md](docs/CHIP-LIST.md) describes every chip: how it is detected, its timing registers, how VLBPIO sets it, and its timing at each bus clock.

[docs/TIMING.md](docs/TIMING.md) has the timing registers and switches of every chip and driver. [docs/CHIP-TESTING.md](docs/CHIP-TESTING.md) has the test runs, card by card.

[docs/CHIP-ID.md](docs/CHIP-ID.md) says how to identify each chip: the checks IDETEST and VLBPIO run.

[`emulation/`](emulation/) has the source of emulated VL-bus IDE cards for 86Box: most of the chips below as 86Box devices, with the data-port times measured on real cards, and the patch that adds them.

`sources/` has a folder for each vendor driver studied: a README, notes, the data areas and entry points, and the disassembly in `disasm/`. A `.raw.lst` is the disassembler's output; a `.commented.lst` is the same with comments added. The listings leave out the machine code bytes, and the drivers themselves are not included.

## Chips

VIA VT83C461 and VT82C496G, QDI QD6500 and QD6580, Winbond W83759A, Holtek HT-6560A and HT-6560B, OPTi 82C611/611A, Dataworld ADD2, Appian ADI/2, Lion3+, CMD PCI-0640, Promise PDC20230C and PDC20630, SiS 83C601 and 83C611, UMC UM8672F, VIC-X, ATronics 2015PL and SiS 85C407. Cards set only by jumpers are covered by IDETEST's questions.

## Building

Open Watcom 2.0, from each tool's own folder (Watcom's `wcl` fails on paths with spaces):

    cd vlbpio
    wcl -bt=dos -ms -0 -os -wx -q vlbpio.c

    cd hardtime
    wcl -bt=dos -mm -0 -os -wx -q hardtime.c

    cd idetest
    BUILD.BAT

    cd quakecpy
    wcl -bt=dos -ms -0 -os -wx -q -k4096 quakecpy.c

HARDTIME includes `vlbpio.c`, and all four include files from `common/`, so a change there means rebuilding each tool that uses it.

## Licence

CC0 1.0: public domain. See [LICENSE](LICENSE).

`emulation/` is the exception: it is part of 86Box and under 86Box's licence, the GNU GPL version 2 or later. See [emulation/COPYING](emulation/COPYING).

The disassembly in `sources/` is of the vendors' drivers, whose copyright stays with the vendors. Only the comments and notes are CC0.
