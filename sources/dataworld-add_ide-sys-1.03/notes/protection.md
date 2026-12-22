# Code encryption / hardware lock

Most of ADD_IDE.SYS is XOR-encrypted on disk. The key comes from a
register on the controller chip, so the driver only decrypts correctly on
the genuine card. Two regions are encrypted, each with a different
single-byte key:

| Region | Contents | Key | Decrypted by |
|--------|----------|-----|--------------|
| `0A56h–128Ch` | INIT code (the bulk of initialisation) | `69h` | `128Dh`, called via `129Eh` |
| `00A0h–0A1Fh` | Resident INT 13h handler and helpers | `CAh` | `1285h`, reached via the stub at `60h` |

The decrypted image used for disassembly is rebuilt with:

```bash
o=sources/dataworld-add_ide-sys-1.03/original
tools/xor-range.sh $o/ADD_IDE.SYS     $o/ADD_IDE.dec.SYS A56 128D 69
tools/xor-range.sh $o/ADD_IDE.dec.SYS $o/ADD_IDE.dec.SYS A0  A20  CA
```

Expected SHA-256 of the result:
`a8279c060cbb13b85390f025546f3a6079eb80f36ddfa08e73b8a131d13f169a`

## Sequence at INIT (`0A20h`)

1. Prints the banner, then `call 12ABh` with `DX = [1573h]` (= `0060h`).
2. `12ABh` calls `1523h`, which probes for the card. For each base port
   in `100h, 140h, 180h, 1C0h` it does:
   - `out base, 85h` then `out base+1, 0Ah` (select register 0Ah)
   - `out base, 85h` then `in base+1`
   - If the value read is `41h` (`'A'`), that base is the card's port,
     saved in `[6Ch]`. The default `1234h` means no card.
3. If there's no card, it sets `[75h]=1` and returns CF=1. INIT prints
   "Invalid IDE card ! Driver not installed !" and returns a break
   address of `CS:0000`, so nothing stays resident.
4. Otherwise it reads chip register `17h` into AH and register `0Bh` into
   AL, then XORs AX with `[1579h]` (= `DC42h`). The result is stored in
   `[72h]` as the key word. Only AH is used as the key, so a genuine chip
   must return **register 17h = `B5h`** (`B5h ^ DCh = 69h`).
5. `call 129Eh` decrypts `[156Fh]..[1571h]` = `0A56h..128Ch` with AH.
6. Then `129Eh` does `jmp 1254h` instead of returning. `1254h` pops the
   return address into AX and the caller's DX (still `0060h`) into DX,
   reads CMOS `87h–89h` in a loop that does nothing useful, then
   `push ax / push dx / ret`. That `ret` "returns" to **`0060h`**.
7. The stub at `0060h` does `xor word [72h], A378h`, which turns the key
   high byte into `69h ^ A3h = CAh`. It then calls `1285h`, which loads
   `[1250h]..[1252h]` = `00A0h..0A1Fh` and decrypts that range. Its `ret`
   lands back at `12FDh`.
8. `12FDh` compares AX with `[1577h]` (=4). AX holds `12FDh` at that
   point, so the compare never matches. It looks like a decoy.
9. Back in INIT at `0A31h`, CF=0, so execution continues into the
   now-decrypted code at `0A56h`.

The `sub dx,[1575h]` / `mov cx,[1577h]` before `call 1523h` in `12ABh`
look like decoys too: `1523h` overwrites both registers straight away.

## Hardware notes from the protection code

- The chip uses an index/data port pair at base/base+1 (base is one of
  `100h`, `140h`, `180h`, `1C0h`).
- Writing `85h` to the index port before each access looks like an
  unlock sequence.
- Register `0Ah` reads `41h` (`'A'`), an ID byte.
- Register `17h` reads `B5h` on a genuine chip, probably a
  revision or ID byte.
- Register `0Bh` is read, but only its value XOR `42h` ends up in the
  unused low byte of the key.
- At the end of INIT, `295h` writes registers `87h` (00h) and `80h` (FFh).
  The meaning is unknown.

Which chip this is (it's not the 2015PL) is an open question.
