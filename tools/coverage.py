#!/usr/bin/env python3
"""How much of the original's code, of the routines that are C now, was compared with the C.

    python3 tools/coverage.py COVERED...     the files "rig ... -c COVERED" wrote
"""
import sys

import codemap

# The routines of game/, as ranges of the original: bank, first address, the address after the last.
RANGES = [
    (0x00, 0x0063, 0x00d7, "explosions"), (0x00, 0x1110, 0x1195, "SpawnEnemy"),
    (0x01, 0x500a, 0x5072, "new game, new ship"), (0x01, 0x532a, 0x53bf, "bomb pictures"),
    (0x01, 0x53bf, 0x55af, "the ship"), (0x01, 0x589b, 0x593b, "status bar"),
    (0x01, 0x593b, 0x5a52, "bombs"), (0x01, 0x5a52, 0x5b69, "weapons"),
    (0x02, 0x4182, 0x4454, "spawning, lists"), (0x02, 0x4454, 0x4ab4, "UpdateObjects"),
    (0x02, 0x4ab4, 0x4c64, "enemy shots"), (0x02, 0x4c64, 0x60ba, "what objects do"),
    (0x1e, 0x4c4f, 0x4c73, "PlaySfx"),
]


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    rom = codemap.read_rom()
    code = codemap.load(rom)
    seen = bytearray(len(rom))
    for name in sys.argv[1:]:
        for o, v in enumerate(open(name, "rb").read()):
            if v:
                seen[o] = 1
    total = hit = 0
    for bank, start, end, name in RANGES:
        first = codemap.off(bank, start)
        ops = [o for o in range(first, first + end - start) if code.kind[o] == codemap.OP]
        missed = [o for o in ops if not seen[o]]
        total += len(ops)
        hit += len(ops) - len(missed)
        print("%-20s %5d of %5d instructions" % (name, len(ops) - len(missed), len(ops)))
        run = None
        for o in missed + [None]:  # the missed ones, in runs
            if run and o is not None and not any(code.kind[i] == codemap.OP and seen[i] for i in range(run[1], o)):
                run[1] = o
                continue
            if run:
                print("    not run: %02x:%04x-%04x" % (bank, codemap.loc(run[0])[1], codemap.loc(run[1])[1]))
            run = [o, o]
    print("%d of %d instructions (%.1f%%)" % (hit, total, 100 * hit / total))


if __name__ == "__main__":
    main()
