"""Reads the level table and the level scripts from your ROM, and prints them.

  python tools/levels.py [ROM]              what each level holds
  python tools/levels.py [ROM] --script N   level N's script (1 to 8), line by line

See docs/NOTES.md for the format.
"""
import collections
import sys

import codemap
from codemap import off
from names import Constants

LEVELS = ['Ekans Desert', 'Kenhull Badlands', 'Lewap Forest', 'Bern Jungle', "Ma'akai Volcano",
          'Giel Glacial Park', 'Notav Space Quadrant', 'Planet Cephei']
TABLE = off(1, 0x5B6B)


def level_record(rom, n):
    r = rom[TABLE + 20 * n:TABLE + 20 * n + 20]
    return {'map': (r[0], r[2] | r[3] << 8), 'script': (r[4], r[6] | r[7] << 8),
            'tiles': (r[12], r[14] | r[15] << 8), 'palettes': (r[16], r[18] | r[19] << 8)}


def script(rom, n):
    """Yields (time, item). Time counts script steps, about 25 frames each."""
    bank, a = level_record(rom, n)['script']
    o = off(bank, a)
    time = 0
    while True:
        count = rom[o]
        o += 1
        for _ in range(count):
            c = rom[o]
            o += 1
            if c == 0:
                yield time, ('end',)
                return
            if c < 0x60:
                b = rom[o:o + 8]
                yield time, ('object', c - 1, b[0], int.from_bytes(b[1:3], 'big', signed=True), b[3],
                             int.from_bytes(b[4:6], 'big', signed=True), b[6], b[7])
                o += 8
            elif c < 0x80:
                yield time, ('event', c - 0x60)
            elif c < 0xA0:
                yield time, ('song', c - 0x80)
            elif c < 0xC0:
                yield time, ('nothing', c)
            elif c < 0xFE:
                yield time, ('mini boss', c - 0xC0)
            elif c == 0xFE:
                yield time, ('rows left', rom[o] | rom[o + 1] << 8)
                o += 2
            else:
                yield time, ('palette', rom[o], rom[o + 1:o + 9].hex())
                o += 9
        time += rom[o]
        o += 1


def main():
    args = sys.argv[1:]
    one = None
    if '--script' in args:
        k = args.index('--script')
        one = int(args[k + 1]) - 1
        del args[k:k + 2]
    rom = codemap.read_rom(args[0] if args else None)
    names = Constants()
    kinds = {'object': 'ENEMY', 'event': 'EVENT', 'song': 'SONG'}

    def call(kind, v):
        return names.name(kinds[kind], v) if kind in kinds else str(v)

    for n, name in enumerate(LEVELS):
        if one is not None and n != one:
            continue
        print(f'Level {n + 1}: {name}')
        items = collections.Counter()
        end = 0
        for t, item in script(rom, n):
            if one is not None:
                print(f'  {t:5d} {item[0]} {" ".join([call(*item[:2])] if item[1:] else [])} '
                      f'{" ".join(str(x) for x in item[2:])}'.rstrip())
            if item[0] in ('object', 'event', 'song', 'mini boss', 'palette'):
                items[item[:2]] += 1
            end = t
        for kind in ('object', 'mini boss', 'event', 'song', 'palette'):
            l = [call(*k) + (f' x{c}' if c > 1 else '') for k, c in sorted(items.items()) if k[0] == kind]
            print(f'  {kind}: {", ".join(l)}')
        print(f'  length: {end} steps')


if __name__ == '__main__':
    main()
