#!/usr/bin/env python3
"""How much of the original's code was compared with the C.

    python3 tools/coverage.py COVERED...     the files "rig ... -c COVERED" wrote
"""
import sys

import codemap

# What can't run, so that nothing can be compared: the first and last address of each, and why.
CANT = [
    (0x01, 0x41a1, 0x41a4, "after the credits, which never end"),
    (0x02, 0x59cf, 0x59d1, "for a ship above the seeker: looked at before"),
    (0x02, 0x59f9, 0x59f9, "the same"), (0x02, 0x5a4c, 0x5a4c, "the same"),
    (0x08, 0x7ee4, 0x7ef1, "frees a part of boss 7 that was found gone just before"), (0x08, 0x7f02, 0x7f0f, "the same"),
]

# What the C has no use for: calls between banks, copies, interrupts' starts.
PLUMBING = [
    (0x00, 0x0000, 0x0063), (0x00, 0x00ff, 0x0104), (0x00, 0x1423, 0x1461), (0x00, 0x210e, 0x2161), (0x00, 0x2191, 0x21a9),
    (0x01, 0x5cd4, 0x5cde), (0x04, 0x4bc2, 0x4bca),
]

# The routines of game/, as ranges of the original: bank, first address, the address after the last.
RANGES = [
    (0x00, 0x0063, 0x00d7, "explosions"), (0x00, 0x1110, 0x1195, "SpawnEnemy"),
    (0x01, 0x500a, 0x5072, "new game, new ship"), (0x01, 0x532a, 0x53bf, "bomb pictures"),
    (0x01, 0x53bf, 0x55af, "the ship"), (0x01, 0x589b, 0x593b, "status bar"),
    (0x01, 0x593b, 0x5a52, "bombs"), (0x01, 0x5a52, 0x5b69, "weapons"),
    (0x02, 0x4182, 0x4454, "spawning, lists"), (0x02, 0x4454, 0x4ab4, "UpdateObjects"),
    (0x02, 0x4ab4, 0x4c64, "enemy shots"), (0x02, 0x4c64, 0x60ba, "what objects do"),
    (0x00, 0x0c88, 0x0d4d, "Sunsoft's logo"), (0x00, 0x105d, 0x1110, "Paragon 5's logo"),
    (0x01, 0x4040, 0x4209, "main"), (0x01, 0x5c45, 0x5cd4, "clearing memory"), (0x0b, 0x7f40, 0x7f81, "Color only"), (0x1d, 0x61e7, 0x63a4, "credits"),
    (0x00, 0x1320, 0x1423, "heat haze"), (0x00, 0x15c9, 0x161e, "other line effects"),
    (0x02, 0x7e60, 0x7fb1, "continue"), (0x06, 0x5e08, 0x62fc, "title, options, password"),
    (0x0e, 0x5342, 0x547d, "mission number"), (0x1a, 0x63e7, 0x6582, "story"),
    (0x00, 0x1195, 0x1320, "level scripts"), (0x00, 0x2161, 0x2191, "ReadKeys"),
    (0x01, 0x4eac, 0x500a, "loading, pause"), (0x01, 0x5072, 0x52ab, "loading a level"),
    (0x01, 0x52bb, 0x532a, "level updates"), (0x01, 0x55af, 0x589b, "PlayLevel"),
    (0x01, 0x5b69, 0x5b6b, "a level given up"), (0x01, 0x5c0b, 0x5c45, "input, map scroll"), (0x01, 0x5cde, 0x5fff, "states"),
    (0x04, 0x4a68, 0x4bc2, "fades"), (0x04, 0x4bca, 0x4d47, "DrawSprites"),
    (0x09, 0x486c, 0x4f45, "mini bosses' moves"), (0x09, 0x4f65, 0x5197, "mini bosses"),
    (0x18, 0x6910, 0x697f, "the warp"),
    (0x15, 0x7390, 0x7637, "boss 1"), (0x12, 0x7b28, 0x7ee0, "boss 2"), (0x0f, 0x7a18, 0x7dde, "boss 3"),
    (0x14, 0x7798, 0x7b65, "boss 4"), (0x0d, 0x7940, 0x7f90, "boss 5"), (0x0c, 0x5b83, 0x5f9d, "boss 6"),
    (0x08, 0x7990, 0x7ff5, "boss 7"), (0x05, 0x7b38, 0x7f87, "boss 8"),
    (0x00, 0x167e, 0x16a3, "PlaySong"), (0x00, 0x16a4, 0x18ab, "UpdateSound"),
    (0x00, 0x18ab, 0x1b66, "slides"), (0x00, 0x1b66, 0x1dd6, "music commands"),
    (0x00, 0x1dd6, 0x20a2, "sound commands"), (0x00, 0x20a2, 0x210e, "StartMusic"),
    (0x1e, 0x4bf7, 0x4c4f, "InitSound"), (0x1e, 0x4c4f, 0x4c73, "PlaySfx"), (0x1e, 0x4c73, 0x4cf2, "effects off"), (0x1e, 0x4cf2, 0x4d61, "music off, on"),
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
    cant = {codemap.off(b, a) for b, start, end, why in CANT for a in range(start, end + 1)}
    listed = set()
    for r in RANGES + PLUMBING:
        listed.update(range(codemap.off(*r[:2]), codemap.off(*r[:2]) + r[2] - r[1]))
    total = hit = impossible = 0
    for bank, start, end, name in RANGES:
        first = codemap.off(bank, start)
        ops = [o for o in range(first, first + end - start) if code.kind[o] == codemap.OP]
        if any(seen[o] for o in ops if o in cant):
            sys.exit("what can't run did: %s" % name)
        impossible += sum(o in cant for o in ops)
        ops = [o for o in ops if o not in cant]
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
    print("%d of %d instructions (%.1f%%), and %d that can't run" % (hit, total, 100 * hit / total, impossible))
    other = [o for o, k in enumerate(code.kind) if k == codemap.OP and o not in listed]
    if other:
        print("%d instructions in no range, the first at %02x:%04x" % ((len(other),) + codemap.loc(other[0])))


if __name__ == "__main__":
    main()
