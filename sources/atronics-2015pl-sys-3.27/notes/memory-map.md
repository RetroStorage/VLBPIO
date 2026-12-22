# Memory map (file offsets)

Rough map from the header, entry code and string locations. Refine as
code is decoded.

| Range | Contents |
|-------|----------|
| 0000–0011 | Device header + `ATI-DC50` signature |
| 0012–0015 | Request header far pointer (saved by strategy) |
| ~0016–04CC | Data and private stack (stack top 04CC) |
| 04CD–04D0 | Saved caller SS:SP |
| 078B | Unit → physical drive map |
| 0AC1 | Current physical drive |
| 0AC7 | Strategy routine |
| 0AD2 | Interrupt routine |
| 0AFF–~272A | Resident code: command dispatch, INT 13h replacement, IDE I/O (not decoded) |
| 272A–2DB8 | Messages for the 2nd-connector logical drive report |
| 2DB9–34F0 | Banner, status and error messages (`$`-terminated, printed with INT 21h/09h) |
| ~34F0–4877 | INIT code (likely discarded after load; not decoded) |
| 4878–4910 | Command-line switch error messages |
| ~4910–5009 | Switch parser (`/2:` `/D` `/M` `/T` `/X` `/B` `/E` `/S` ...) |
| 500A–51xx | IDE model table A (byte-swapped) |
| 5F0A–62FB | IDE model tables B and C (byte-swapped) |
| 635F–end | "2015P Optimizer V.1.0" messages and motherboard speed detection (25/33/40/50 MHz) |

## Messages of interest

| Offset | Text |
|--------|------|
| 2DB9 | Copyright (C) 1993-1995 ATronics International, Inc. / Enhanced IDE Device Driver Version 3.27 06/08/95 |
| 3263 | no 2015pl card found, driver is not loading ! |
| 33DF | 2015PL PCI driver loaded |
| 33FE | 2015PL VL driver loaded |
| 3465 | Incorrect PIO Mode option in config.sys |
| 34B4 | , MST error!!! check config.sys |
| 34E2 | Debug Step 00 |

The PCI and VL messages suggest one binary handles both the VL-bus and
PCI versions of the card.
