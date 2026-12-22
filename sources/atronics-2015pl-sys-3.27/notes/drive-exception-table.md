# IDE model tables

The driver holds IDE model strings in **ATA IDENTIFY byte order** (each
16-bit word byte-swapped), so they can be compared directly against words
27–46 of the IDENTIFY DEVICE response. Read as plain ASCII they look like
`aMtxro7 21 0TA`; swapping each byte pair gives `Maxtor 7120 AT`.

The vendor README says the driver has an "exception table" of drives that
must use a lower MST (block-mode) value. These tables are the likely
candidates. Which table means what, and the per-entry parameters (the
bytes between strings, e.g. `A0 00 E0 ...` around 6234h–62FBh), still
need to be confirmed from the code.

## Table A: 500Ah–51xxh (packed, no per-entry spacing seen yet)

- Maxtor 7120 AT
- Samsung Electronics 120MB SHD-3062A
- SAMSUNG SHD-3122A (APOLLO)
- Conner Peripherals 120MB - CP3H104
- Conner Peripherals 120MB - CP30124
- Conner Peripherals 240MB - CP30254
- Conner Peripherals 120MB - CP30104H
- WDC AC2200F
- QUANTUM LP… (truncated)

## Table B: 5F0Ah–61F1h (length-prefixed entries; the first byte, e.g. `"` = 22h, looks like a length)

| Offset | Model (decoded) |
|--------|-----------------|
| 5F0A | Conner Peripherals 121MB - CP30104 |
| 5F35 | Conner Peripherals 120MB - CP3H104 |
| 5F60 | Conner Peripherals 120MB - CP30104H |
| 5F8D | Conner Peripherals 210MB - CP30204 |
| 5FB8 | Conner Peripherals 340MB - CP30344 |
| 5FE3 | Conner Peripherals 340MB - CFA340A |
| 600E | Conner Peripherals 545MB - CP30544 |
| 603B | Conner Peripherals 210MB - CFS210A |
| 6066 | Conner Peripherals 420MB - CFS420A |
| 6093 | WDC AC2340H |
| 60A8 | WDC AC2200F |
| 60BD | WDC AC2250F |
| 60D2 | WDC AC2250 |
| 60E5 | WDC AC2420H |
| 60FB | Maxtor 7120 AT |
| 6112 | Maxtor 7213 AT |
| 6129 | Maxtor 7131 AT |
| 6140 | Maxtor 7245 AT |
| 6157 | Maxtor 7345 AT |
| 616E | MAXTOR LXT-340A |
| 6189 | QUANTUM LP240A GM240A01X |
| 61AB | ST3144AT |
| 61BC | ST3283A |
| 61CD | ST3655A |
| 61DE | ST3491A-XR |
| 61F1 | T-61PB3-AT-0Ch (?? not a model; maybe a firmware revision) |

## Table C: 6208h–62FBh (entries followed by what look like parameter bytes)

| Offset | Model (decoded) |
|--------|-----------------|
| 6208 | Conner Peripherals 540MB - CFA540A |
| 6234 | WDC AC2420H |
| 6249 | WDC AC2540H |
| 625E | WDC AC1207H |
| 6273 | WDC AC2340H |
| 6288 | QUANTUM LPS540A |
| 62A1 | QUANTUM LPS270A |
| 62BA | Maxtor 7273 AT |
| 62D1 | Maxtor 7546 AT |
| 62E8 | ST3491A-XR |

Hypothesis: one table is the MST exception list, and another is a list of
drives known to be safe at Mode 3/4 (IORDY) timing. Confirm from the code
that references these offsets.
