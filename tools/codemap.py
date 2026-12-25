"""Finds the code in the ROM: follows it from known entry points (decomp/entries.txt), through
jumps, calls, calls to other banks and the state pointers the game writes to RAM.

  python tools/codemap.py [ROM]                    print a summary
  python tools/codemap.py [ROM] --trace FILE...    add the entry points a rig trace shows
"""
import os
import re
import sys

import sm83

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SHA1 = 'cbedd34a0c6a2f4e58d05f0bb6d54f7cbcda815c'
DEFAULT_ROM = os.path.join(ROOT, 'gamefiles', 'ps11.gbc')
TABLES = os.path.join(ROOT, 'decomp', 'tables.txt')
ENTRIES = os.path.join(ROOT, 'decomp', 'entries.txt')
FARCALL = 0x2147       # call hl in ROM bank c
OBJECT_BANK = 2        # the objects' routines
FARJUMP = 0x214D       # the same, entered by a jump

UNKNOWN, OP, ARG = 0, 1, 2


def off(bank, addr):
    return addr if addr < 0x4000 else bank * 0x4000 + addr - 0x4000


def loc(o):
    return (o >> 14, o if o < 0x4000 else 0x4000 | o & 0x3FFF)


class CodeMap:
    def __init__(self, rom):
        self.rom = rom
        self.kind = bytearray(len(rom))
        self.bank_of = {}      # offset of an instruction in bank 0 -> bank it runs with, if known
        self.targets = {}      # offset -> set of 'call' 'jp' 'far' 'state' 'entry'
        self.refs = {}         # offset -> offsets of the instructions that go there
        self.conflicts = []
        self.unresolved = {}   # bank 0 code that goes to a switchable bank: which isn't known
        self.jump_tables = {}  # offset -> number of pointers
        self.data = set()      # where code that seems to go on doesn't: what is called before never returns
        self.dynamic = []      # jp hl / rst 0 that isn't in the far call routine

    def add(self, start, why, ref=None):
        self.targets.setdefault(start, set()).add(why)
        if ref is not None:
            self.refs.setdefault(start, set()).add(ref)
        todo = [start]
        while todo:
            o = todo.pop()
            while True:
                if o >= len(self.rom) or self.kind[o] == OP or o in self.data:
                    break
                bank, pc = loc(o)
                i = sm83.decode(self.rom, o, pc)
                if self.kind[o] == ARG or i is None or \
                        (pc & 0x3FFF) + i.len > 0x4000 or \
                        any(self.kind[o + k] == OP for k in range(1, i.len)):
                    self.conflicts.append((o, start))
                    break
                self.kind[o] = OP
                for k in range(1, i.len):
                    self.kind[o + k] = ARG
                nxt = o + i.len
                if i.kind in ('jr', 'jp', 'call') and i.val < 0x8000:
                    if bank == 0 and i.val >= 0x4000:
                        self.unresolved[o] = i.val
                    else:
                        t = off(bank, i.val)
                        self.targets.setdefault(t, set()).add(i.kind)
                        self.refs.setdefault(t, set()).add(o)
                        todo.append(t)
                elif i.kind == 'rst' or (i.text == 'jp hl'):
                    self.dynamic.append(o)
                for t, why in self.idiom(o, i):
                    self.targets.setdefault(t, set()).add(why)
                    self.refs.setdefault(t, set()).add(o)
                    todo.append(t)
                if i.flow == 'end' or i.kind == 'rst' and i.val == 0x38:
                    break
                o = nxt

    def idiom(self, o, i):
        """Code addresses that the instructions ending at o set up."""
        r = self.rom
        # ld bc, BANK / ld hl, ADDRESS / call FarCall (or jp)
        if i.kind in ('call', 'jp') and i.val == FARCALL and r[o - 6] == 1 and r[o - 3] == 0x21:
            b, a = r[o - 5], r[o - 2] | r[o - 1] << 8
            if a < 0x8000 and b * 0x4000 < len(r):
                yield off(b, a), 'far'
        # ld hl, VARIABLE / ld a, LOW / ld [hl+], a / ld a, HIGH / ld [hl+], a /
        # ld a, BANK / ld [hl+], a / ld a, 0 / ld [hl+], a
        if r[o] == 0x3E and r[o + 2] == 0x22 and r[o + 3] == 0x3E and r[o + 5] == 0x22 and \
                r[o + 6] == 0x3E and r[o + 8] == 0x22 and r[o + 9:o + 11] == b'\x3e\x00' and \
                r[o + 11] in (0x22, 0x77) and r[o - 3] == 0x21 and r[o - 1] == 0xC1:
            b, a = r[o + 7], r[o + 1] | r[o + 4] << 8
            if 0x100 <= a < 0x8000 and b * 0x4000 < len(r):
                yield off(b, a), 'state'
        # A jump table: ld hl, TABLE / add a, a / add a, l / ld l, a / ld a, h / adc a, 0 / ld h, a /
        # ld a, [hl+] / ld h, [hl] / ld l, a / jp hl. It ends where its first routine starts.
        if i.text == 'jp hl' and r[o - 13] == 0x21 and r[o - 10:o] == b'\x87\x85\x6f\x7c\xce\x00\x67\x2a\x66\x6f':
            b = loc(o)[0]
            t = p = off(b, r[o - 12] | r[o - 11] << 8)
            end = (t | 0x3FFF) + 1
            while p < end:
                a = r[p] | r[p + 1] << 8
                if not 0x4000 <= a < 0x8000:
                    break
                yield off(b, a), 'table'
                if off(b, a) > t:
                    end = min(end, off(b, a))
                p += 2
            self.jump_tables[t] = (p - t) // 2
        # The same in the bank that runs, bank unchanged:
        # ld hl, wStateFunc or wPlayerFunc / ld a, LOW / ld [hl+], a / ld [hl], HIGH
        if r[o] == 0x21 and r[o + 2] == 0xC1 and r[o + 1] in (0xA0, 0xA4) and r[o + 3] == 0x3E and \
                r[o + 5:o + 7] == b'\x22\x36' and 0x40 <= r[o + 7] < 0x80:
            yield off(loc(o)[0], r[o + 4] | r[o + 7] << 8), 'state'
        # An interrupt's jump in HRAM: ld a, LOW / ldh [N], a / ld a, HIGH / ldh [N + 1], a
        if r[o] == 0x3E and r[o + 2] == 0xE0 and r[o + 3] in (0x9C, 0x9F, 0xA2) and \
                r[o + 4] == 0x3E and r[o + 6:o + 8] == bytes((0xE0, r[o + 3] + 1)) and r[o + 5] < 0x80:
            yield off(loc(o)[0], r[o + 1] | r[o + 5] << 8), 'interrupt'
        # or: ld a, $c3 (jp) / ld hl, N / ld [hl+], a / ld a, LOW / ld [hl+], a / ld a, HIGH
        if r[o:o + 2] == b'\x3e\xc3' and r[o + 2] == 0x21 and r[o + 4:o + 7] == b'\xff\x22\x3e' and \
                r[o + 8:o + 10] == b'\x22\x3e' and r[o + 10] < 0x80:
            yield off(loc(o)[0], r[o + 7] | r[o + 10] << 8), 'interrupt'
        # An object holds "jp ROUTINE" at $14: inc hl / ld a, LOW / ld [hl+], a / ld a, HIGH /
        # ld [hl+], a / ld a, 1, or without the ends: ... ld [hl-], a
        if r[o] == 0x3E and r[o + 2] == 0x22 and r[o + 3] == 0x3E and 0x40 <= r[o + 4] < 0x80 and \
                (r[o + 5] == 0x32 and loc(o)[0] == OBJECT_BANK or r[o - 1] == 0x23 and r[o + 5:o + 8] == b'\x22\x3e\x01'):
            yield off(OBJECT_BANK, r[o + 1] | r[o + 4] << 8), 'object'


def read_rom(path=None):
    path = path or DEFAULT_ROM
    try:
        with open(path, 'rb') as f:
            rom = f.read()
    except OSError:
        sys.exit(f'{path}: not found. Put your own copy of the game there (see README.md).')
    import hashlib
    if hashlib.sha1(rom).hexdigest() != SHA1:
        sys.exit(f'{path}: not the USA version of Project S-11 (its SHA-1 must be {SHA1}).')
    return rom


def read_entries():
    out = []
    with open(ENTRIES) as f:
        for line in f:
            m = re.match(r'([0-9a-f]{2}):([0-9a-f]{4})\s*(\w*)', line)
            if m:
                out.append((off(int(m[1], 16), int(m[2], 16)), m[3] or 'entry'))
    return out


class Table:
    """COUNT records of STRIDE bytes, each with a pointer to code at OFFSET. BANK is the bank it
    points into, None if the byte after the pointer says it."""

    def __init__(self, line):
        f = line.split(None, 6)
        b, a = f[0].split(':')
        self.start = off(int(b, 16), int(a, 16))
        self.count, self.stride, self.offset = (int(x) for x in f[1:4])
        self.bank = None if f[4] == 'far' else int(f[4], 16)
        self.name = f[5]

    def pointers(self, rom):
        for i in range(self.count):
            p = self.start + i * self.stride + self.offset
            a = rom[p] | rom[p + 1] << 8
            bank = rom[p + 2] if self.bank is None else self.bank
            if 0 < a < 0x8000 and a != 0xFFFF:
                yield p, off(bank, a)


def read_tables():
    with open(TABLES) as f:
        return [Table(x) for x in f if re.match(r'[0-9a-f]{2}:', x)]


def load(rom):
    m = CodeMap(rom)
    m.data = {o for o, why in read_entries() if why == 'data'}
    for t in read_tables():
        for p, o in t.pointers(rom):
            m.add(o, 'table')
    for o in (0x100, 0x40, 0x48, 0x50, 0x58):
        m.add(o, 'entry')
    for o, why in read_entries():
        if why != 'data':
            m.add(o, why)
    return m


def main():
    args = sys.argv[1:]
    traces = []
    if '--trace' in args:
        k = args.index('--trace')
        args, traces = args[:k], args[k + 1:]
    rom = read_rom(args[0] if args else None)
    m = load(rom)
    if traces:
        seen = bytearray(len(rom))
        for t in traces:
            for i, v in enumerate(open(t, 'rb').read()):
                seen[i] |= v
        new = []
        for o, v in enumerate(seen):
            if v & 1 and m.kind[o] != OP and rom[o] != 0xFF:
                new.append(o)
                m.add(o, 'entry')
        with open(ENTRIES, 'a') as f:
            for o in new:
                f.write('%02x:%04x\n' % loc(o))
        print(len(new), 'new entry points')
    total = 0
    for b in range(len(rom) // 0x4000):
        k = m.kind[b * 0x4000:(b + 1) * 0x4000]
        n = sum(x != UNKNOWN for x in k)
        total += n
        print(f'{b:02x} {n:5d}', end='\n' if b % 8 == 7 else '  ')
    print(f'{total} bytes of code, {m.kind.count(OP)} instructions, {len(m.targets)} targets')
    for name, lst in (('conflicts', [c[0] for c in m.conflicts]), ('unresolved', list(m.unresolved)),
                      ('dynamic', m.dynamic)):
        print(name, len(lst), ' '.join('%02x:%04x' % loc(o) for o in sorted(set(lst))[:60]))


if __name__ == '__main__':
    main()
