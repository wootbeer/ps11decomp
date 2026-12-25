"""Makes the game's assembly from your ROM: decomp/ps11.asm, for RGBDS.

  python tools/gen_asm.py [ROM]

Code comes from tools/codemap.py, names from decomp/symbols.txt, pointer tables from
decomp/tables.txt. tools/names.py finds what the numbers in the code are, tools/data.py
writes the data; their names and macros are in decomp/*.inc. Pictures and maps are
written as bytes. The output is the game's own code and data, so it is never committed.
"""
import bisect
import os
import re
import sys

import codemap
import data
import names
import sm83
from codemap import OP, loc, off

ROOT = codemap.ROOT
SYMBOLS = os.path.join(ROOT, 'decomp', 'symbols.txt')
OUT = os.path.join(ROOT, 'decomp', 'ps11.asm')

IO = {0x00: 'rP1', 0x04: 'rDIV', 0x07: 'rTAC', 0x0F: 'rIF', 0x10: 'rNR10', 0x11: 'rNR11', 0x12: 'rNR12',
      0x13: 'rNR13', 0x14: 'rNR14', 0x16: 'rNR21', 0x17: 'rNR22', 0x18: 'rNR23', 0x19: 'rNR24',
      0x1A: 'rNR30', 0x1B: 'rNR31', 0x1C: 'rNR32', 0x1D: 'rNR33', 0x1E: 'rNR34', 0x20: 'rNR41',
      0x21: 'rNR42', 0x22: 'rNR43', 0x23: 'rNR44', 0x24: 'rNR50', 0x25: 'rNR51', 0x26: 'rNR52',
      0x30: 'rWaveRAM', 0x40: 'rLCDC', 0x41: 'rSTAT', 0x42: 'rSCY', 0x43: 'rSCX', 0x44: 'rLY', 0x45: 'rLYC',
      0x46: 'rDMA', 0x47: 'rBGP', 0x48: 'rOBP0', 0x49: 'rOBP1', 0x4A: 'rWY', 0x4B: 'rWX', 0x4D: 'rKEY1',
      0x4F: 'rVBK', 0x51: 'rHDMA1', 0x52: 'rHDMA2',
      0x53: 'rHDMA3', 0x54: 'rHDMA4', 0x55: 'rHDMA5', 0x68: 'rBCPS', 0x69: 'rBCPD', 0x6A: 'rOCPS',
      0x6B: 'rOCPD', 0x70: 'rSVBK', 0xFF: 'rIE'}


def read_symbols():
    """{ROM offset: name}, {RAM address: name}, {name: size}, {(bank, RAM address): name}, notes. ROM names are
    BANK:ADDRESS, RAM names ADDRESS, with [SIZE] if more than a byte; or BANK:ADDRESS, for that bank's code only."""
    code, ram, sizes, banked, notes = {}, {}, {}, {}, {}
    names, banked_at = set(), {}
    with open(SYMBOLS) as f:
        for n, line in enumerate(f, 1):
            m = re.match(r'(?:([0-9a-f]{2}):)?([0-9a-f]{4})\s+([A-Za-z_][A-Za-z0-9_]*)(?:\[(\d+)\])?\s*(?:;\s*(.*))?$', line)
            if not m:
                if line.strip() and not line.startswith('#'):
                    sys.exit(f'{SYMBOLS}:{n}: not understood: {line.strip()}')
                continue
            a = int(m[2], 16)
            if m[1] is not None and a >= 0x8000:
                if ram.get(a, m[3]) not in (m[3], 'wStateVars') and not 0xD000 <= a < 0xE000 or \
                        banked_at.setdefault(m[3], a) != a:
                    sys.exit(f'{SYMBOLS}:{n}: {m[3]} has another place or name already')
                for k in range(int(m[4] or 1)):
                    if (int(m[1], 16), a + k) in banked:
                        sys.exit(f'{SYMBOLS}:{n}: {m[3]} is where another name is')
                    banked[int(m[1], 16), a + k] = f'{m[3]} + {k}' if k else m[3]
                continue
            if m[3] in names:
                sys.exit(f'{SYMBOLS}:{n}: {m[3]} is there twice')
            names.add(m[3])
            if m[1] is not None:
                k = off(int(m[1], 16), a)
                code[k] = m[3]
                if m[5]:
                    notes[k] = m[5]
            else:
                ram[a] = m[3]
                sizes[m[3]] = int(m[4] or 1)
                if m[5]:
                    notes['%04x' % a] = m[5]
    return code, ram, sizes, banked, notes


class Generator:
    def __init__(self, rom):
        self.rom = rom
        self.map = codemap.load(rom)
        self.names, self.ram, sizes, self.banked, self.notes = read_symbols()
        for a, n in self.ram.items():
            if any(a + k in self.ram for k in range(1, sizes[n])):
                sys.exit(f'{SYMBOLS}: {n} goes over the next name')
        self.ram_all = {a + k: f'{n} + {k}' if k else n for a, n in self.ram.items() for k in range(sizes[n])}
        self.labels = {}
        self.words = {}     # offset of a pointer in a table -> the offset it points to
        self.inside = set()
        for t in codemap.read_tables():
            self.names.setdefault(t.start, t.name)
            for p, o in t.pointers(rom):
                self.words[p] = o
        for t, n in self.map.jump_tables.items():
            self.names.setdefault(t, 'JumpTable_%02x_%04x' % loc(t))
            for p in range(t, t + 2 * n, 2):
                self.words[p] = off(loc(t)[0], rom[p] | rom[p + 1] << 8)
        self.seen = names.Analysis(rom, self.map, self.names, self.ram_name)
        self.data = data.Data(rom, self.names, self.ram_name)
        for o, n in self.data.labels.items():
            if n in self.seen.at:
                sys.exit(f'{n} is there twice')
            self.names[o] = n
        for o, n in self.data.notes.items():
            self.notes.setdefault(o, n)
        self.label_all()

    def label_all(self):
        for o, why in self.map.targets.items():
            local = why <= {'jr', 'jp'}
            if o < len(self.rom):
                self.labels[o] = ('_' if local else 'Sub_') + '%02x_%04x' % loc(o)
        self.sorted_names = sorted(self.names)
        for o, n in self.names.items():
            if self.map.kind[o] == codemap.ARG:
                sys.exit(f'{n} is in the middle of an instruction')
            self.labels[o] = n
        self.name_locals()

    def name_locals(self):
        """Jump targets inside a routine become its local labels, named after what the jumps to them do."""
        r, m = self.rom, self.map
        starts = sorted(o for o, n in self.labels.items() if not n.startswith('_'))
        self.scope = {}
        for o, n in self.labels.items():
            if n.startswith('_'):
                self.scope[o] = self.labels[starts[bisect.bisect_right(starts, o) - 1]]
        code = [o for o in range(len(r)) if m.kind[o] == OP]
        at = {o: k for k, o in enumerate(code)}
        ins = [sm83.decode(r, o, loc(o)[1]) for o in code]
        goes, jumps = {}, {}    # place in `code` -> target, target -> the places that jump there
        for k, o in enumerate(code):
            if ins[k].kind in ('jr', 'jp') and ins[k].val < 0x8000:
                bank = loc(o)[0] or ins[k].val >= 0x4000
                goes[k] = off(int(bank), ins[k].val)
                jumps.setdefault(goes[k], []).append(k)

        def always(i):
            return i.text in ('ret', 'reti', 'jp hl') or i.kind in ('jr', 'jp') and ',' not in i.text

        def block(k):
            """The instructions from one on, up to the next label or the end."""
            for j in range(k, min(k + 30, len(code))):
                if j > k and code[j] in self.labels:
                    return
                yield j
                if always(ins[j]):
                    return

        def action(k):
            """What a short block is for: the first routine it calls, or else the first variable it sets."""
            sets = None
            for n, j in enumerate(block(k)):
                i = ins[j]
                if n > 11:
                    break
                if i.kind == 'call' and i.val < 0x8000:
                    to = off(int(loc(code[j])[0] or i.val >= 0x4000) if i.val >= 0x4000 else 0, i.val)
                    if i.val == codemap.FARCALL:
                        to = off(r[code[j] - 5], r[code[j] - 2] | r[code[j] - 1] << 8) \
                            if r[code[j] - 6] == 0x01 and r[code[j] - 3] == 0x21 else None
                    n = self.names.get(to)
                    if n and n not in ('SwapRomBank', 'WaitVBlank'):
                        return n[0].lower() + n[1:]
                elif not sets and i.text in ('ld [{}], a', 'ldh [{}], a') and i.val >= 0xC000:
                    n = self.ram_name(i.val, loc(code[j])[0])
                    if n and n[0] in 'wh' and not n.startswith(('hTemp', 'hRamBank', 'hRomBank')):
                        sets = 'set' + n[1:].partition(' ')[0]
                elif not sets and self.seen.places.get(code[j]) and i.text.startswith(('ld [', 'inc [', 'dec [')):
                    sets = 'set' + data.camel(self.seen.places[code[j]].partition(' ')[0][4:])
            return sets

        def name(o):
            k = at[o]
            back = [j for j in jumps.get(o, ()) if code[j] >= o]
            if back:
                body = range(k, max(back) + 1)
                waits = len(body) <= 6 and any(ins[j].kind == 'io' and ins[j].val & 0xFF in (0x41, 0x44) for j in body)
                return 'wait' if waits else 'loop'
            b = list(block(k))
            if ins[b[-1]].text == 'ret' and all(ins[j].text.startswith(('pop', 'xor', 'scf', 'ret')) for j in b):
                return 'done'
            compared = {ins[j - 1].val for j in jumps.get(o, ())
                        if ins[j - 1].text.startswith('cp a') and ins[j - 1].kind == 'imm8' and ' z' in ins[j].text}
            if len(compared) == 1 and all(' z' in ins[j].text for j in jumps[o]):
                return self.compared(jumps[o], ins, code) or 'is%02x' % compared.pop()
            if any(goes.get(j, o) < o and goes[j] in self.scope for j in b):
                return 'next'
            does = action(k)
            if does:
                return does
            before = ins[k - 1]
            if goes.get(k - 1, o) < o and ',' in before.text:
                return 'end'
            return 'else' if always(before) else 'skip'

        count = {}
        for o in sorted(self.scope):
            n = name(o) if o in at else 'data'
            c = count[self.scope[o], n] = count.get((self.scope[o], n), 0) + 1
            self.labels[o] = '%s.%s%s' % (self.scope[o], n, c if c > 1 else '')

    def compared(self, jumps, ins, code):
        """The name of the number a jump's cp has."""
        n = self.seen.number(code[jumps[0] - 1], ins[jumps[0] - 1].val)
        return n and re.match(r'\w+$', n) and 'is' + data.camel(n)

    def rom_label(self, bank, a):
        o = off(bank, a)
        return self.labels.get(o)

    def ram_name(self, a, bank):
        if a >= 0xFF00 and (a & 0xFF) in IO:
            return IO[a & 0xFF]
        return self.banked.get((bank, a)) or self.ram_all.get(a)

    def operand(self, o, i):
        bank = loc(o)[0]
        v = i.val
        if i.kind in ('jr', 'jp', 'call'):
            b = 1 if bank == 0 and v >= 0x4000 else bank    # bank 0 only jumps to bank 1, at start
            if v < 0x8000:
                return self.rom_label(b, v) or '$%04x' % v
            return self.ram_name(v, bank) or '$%04x' % v
        if i.kind in ('mem16', 'io'):
            if v >= 0x8000:
                return self.ram_name(v, bank) or v < 0xA000 and self.video_name(v) or '$%04x' % v
            if v in (0x2000, 0x3000):
                return 'rROMB0' if v == 0x2000 else 'rROMB1'
            return '$%04x' % v
        if i.kind == 'imm16':
            return self.seen.move(o) or self.seen.wide_number(o, v) or self.far_data(o) or self.pointer(o, v) or self.video(o, v) or \
                (str(v - 0x10000) if v >= 0xF000 else str(v) if v < 0x100 else '$%04x' % v)
        if i.kind == 'sp8':
            return str((v ^ 0x80) - 0x80)
        if i.kind == 'imm8':
            return self.seen.number(o, v) or self.half(o) or '$%02x' % v
        return str(v)

    def near_name(self, places):
        """A name for data in the ROM, or one before it with how far it is."""
        if not places or len(places) != 1:
            return None
        o = next(iter(places))
        k = bisect.bisect_right(self.sorted_names, o) - 1
        first = self.sorted_names[k]
        if first // 0x4000 != o // 0x4000 or self.map.kind[first]:
            return None
        return self.names[first], o - first

    def far_data(self, o):
        """What CopyFromBank reads: its address, or its bank."""
        n = self.near_name(self.seen.far.get(o))
        if n:
            return n[0] + (f' + ${n[1]:x}' if n[1] else '')
        n = self.near_name(self.seen.bank_of.get(o))
        return n and f'BANK({n[0]})'

    def half(self, o):
        """Half of an address that is kept a byte at a time."""
        h = self.seen.halves.get(o)
        if not h:
            return None
        if h[1] == 'video':     # HDMA counts from the start of video RAM
            return f'{h[0]}({self.video_name(h[2])} - vTiles0)'
        n = (self.names[h[2]], 0) if h[2] in self.names else self.near_name({h[2]})
        return n and f'{h[0]}({n[0]}' + (f' + ${n[1]:x})' if n[1] else ')')

    def video(self, o, v):
        """An address in video RAM."""
        return self.video_name(v) if self.rom[o] in (0x11, 0x21) and 0x8000 <= v < 0xA000 else None

    def video_name(self, v):
        base = 'vMap1' if v >= 0x9C00 else 'vMap0' if v >= 0x9800 else 'vTiles2' if v >= 0x9000 else \
            'vTiles1' if v >= 0x8800 else 'vTiles0'
        d = v - self.seen.const.all[base]
        return base + (f' + ${d:x}' if d else '')

    def pointer(self, o, v):
        """The name of what a 16-bit constant points to, if that's sure."""
        r, bank = self.rom, loc(o)[0]
        if bank == 2 and 0xD000 <= v < 0xE000 and \
                self.names[self.sorted_names[bisect.bisect_right(self.sorted_names, o) - 1]] != 'InitObjects':
            bank = 0    # the other routines of the bank have another RAM bank
        if 0xC000 <= v < 0xE000 or v >= 0xFF80:
            # negative offsets look like HRAM: ld de, -3 / add hl, de
            if v >= 0xFF80 and (r[o] != 0x21 or r[o + 3] in (0x09, 0x19)):
                return None
            return self.banked.get((bank, v)) or self.ram_all.get(v)
        if r[o] == 0x21 and v < 0x8000:
            # the address of a call to another bank
            for call in (o + 3,):
                if r[call] in (0xCD, 0xC3) and r[call + 1] | r[call + 2] << 8 == codemap.FARCALL and \
                        r[o - 3] == 0x01:
                    return self.labels.get(off(r[o - 2], v))
        if r[o] == 0x21 and 0xFF00 <= v < 0xFF80 and r[o + 3] not in (0x09, 0x19):
            return self.ram_name(v, bank)
        if v < 0x8000 and v >= 0x4000 and bank:
            n = self.names.get(off(bank, v))
            if n or r[o] not in (0x01, 0x11, 0x21):
                return n
            if self.names.get(off(bank, v + 1)) and r[o + 3] == 0x03:   # inc bc comes first
                return self.names[off(bank, v + 1)] + ' - 1'
            # just before a table that a loop goes along, or just after its start
            if r[o] == 0x21 and r[o + 3] == 0x11 and off(bank, v) + r[o + 4] in self.names and r[o + 5] == 0:
                return f'{self.names[off(bank, v) + r[o + 4]]} - {r[o + 4]}'
            n = self.near_name({off(bank, v)})
            return f'{n[0]} + {n[1]}' if n and n[1] < 4 else None
        if 0x40 <= v < 0x4000 and v not in (0x40, 0x100):   # those two are only ever numbers
            return self.names.get(v)
        return None

    def far_bank(self, o):
        """ld bc, BANK / ld hl, ADDRESS / call FarCall: the name to take the bank from."""
        r = self.rom
        if r[o] == 0x01 and r[o + 3] == 0x21 and r[o + 6] in (0xCD, 0xC3) and \
                r[o + 7] | r[o + 8] << 8 == codemap.FARCALL:
            v = r[o + 4] | r[o + 5] << 8
            n = self.labels.get(off(r[o + 1], v))
            if n and loc(off(r[o + 1], v))[0] == r[o + 1]:
                return n
        return None

    # The assembler picks one encoding for these; others are written as bytes.
    def exact(self, o, i):
        r = self.rom
        op = r[o]
        if op == 0xC7 and i.val == 0:
            return 'rst CallHL' if self.labels.get(0) == 'CallHL' else 'rst $00'
        if op == 0x10:
            return 'stop' if r[o + 1] == 0 else f'db $10, ${r[o + 1]:02x}'
        if op in (0xEA, 0xFA) and i.val >= 0xFF00:
            return None
        return None

    def code_line(self, o, i):
        t = self.exact(o, i)
        if t is None:
            if i.kind == 'rst':
                t = i.text
            else:
                far = self.far_bank(o)
                t = f'ld bc, BANK({far})' if far else self.seen.bit_text(o, i.text) or \
                    (i.text.format(self.operand(o, i)) if i.val is not None else i.text)
        return t

    def section(self, bank, out):
        r, m = self.rom, self.map
        start, end = bank * 0x4000, (bank + 1) * 0x4000
        where = 'ROM0[$0000]' if bank == 0 else f'ROMX[$4000], BANK[${bank:02x}]'
        out.append(f'\nSECTION "Bank {bank:02x}", {where}\n')
        o, scope, row = start, None, None    # row: where a map starts, and the bytes in a row of it
        while o < end:
            if o in self.labels:
                n = self.labels[o]
                if o in self.scope:
                    n = n[n.index('.'):]
                else:
                    scope = n
                    out.append('')
                if o in self.data.widths:
                    row = (o, self.data.widths[o])
                elif '.' not in n:
                    row = None
                note = self.notes.get(o)
                if note:
                    out.append(f'; {note}')
                if 'unused' in m.targets.get(o, ()):
                    out.append('; not used')
                out.append(f'{n}: ; {loc(o)[0]:02x}:{loc(o)[1]:04x}')
            if m.kind[o] == OP:
                i = sm83.decode(r, o, loc(o)[1])
                for k in range(1, i.len):
                    if o + k in self.labels:
                        sys.exit('label inside an instruction at %02x:%04x' % loc(o))
                place = self.seen.places.get(o)
                out.append('\t' + self.code_line(o, i).replace(f' {scope}.', ' .') + (f' ; {place}' if place else ''))
                o += i.len
            elif o in self.data.lines:
                n, text = self.data.lines[o]
                for k in range(o + 1, o + n):
                    if k in self.labels:
                        sys.exit('label %s inside other data' % self.labels[k])
                out.append('\t' + text)
                o += n
            elif o in self.words:
                out.append(f'\tdw {self.labels[self.words[o]]}')
                o += 2
            else:
                e = o + 1

                def plain(k):
                    return m.kind[k] == 0 and k not in self.labels and k not in self.words and k not in self.data.lines

                most = row[1] - (o - row[0]) % row[1] if row else 16
                while e < end and e - o < most and plain(e):
                    e += 1
                if e - o == most:
                    run = e
                    while run < end and r[run] == r[o] and plain(run):
                        run += 1
                    if row:
                        run -= (run - row[0]) % row[1]
                    if run - o >= 16 and len(set(r[o:run])) == 1:
                        out.append(f'\tds {run - o}, ${r[o]:02x}' + (' ; free' if r[o] == 0xFF and not row else ''))
                        o = run
                        continue
                out.append('\tdb ' + ', '.join('$%02x' % x for x in r[o:e]))
                o = e

    def write(self, path):
        out = ['; Project S-11 (USA). Made from the ROM by tools/gen_asm.py: change that or',
               '; decomp/*.txt, not this file. The game is the property of its owners: do not share it.', '']
        for a, n in sorted(IO.items()):
            out.append(f'DEF {n} EQU $ff{a:02x}')
        out += ['DEF rROMB0 EQU $2000', 'DEF rROMB1 EQU $3000', '']
        for f in ('constants', 'macros', 'charmap'):
            out.append(f'INCLUDE "{f}.inc"')
        out.append('')
        for a, n in sorted(set(self.ram.items()) | {(a, n) for (_, a), n in self.banked.items() if ' ' not in n}):
            note = self.notes.get('%04x' % a)
            out.append(f'DEF {n} EQU ${a:04x}' + (f' ; {note}' if note else ''))
        for b in range(len(self.rom) // 0x4000):
            self.section(b, out)
        with open(path, 'w', newline='\n') as f:
            f.write('\n'.join(out) + '\n')


def main():
    rom = codemap.read_rom(sys.argv[1] if len(sys.argv) > 1 else None)
    g = Generator(rom)
    g.write(OUT)
    named = sum(1 for o in g.map.targets if o in g.names)
    routines = [o for o, w in g.map.targets.items() if not w <= {'jr', 'jp'}]
    print(f'{os.path.relpath(OUT)}: {len(routines)} routines, '
          f'{sum(1 for o in routines if o in g.names)} named; {len(g.ram)} variables named')


if __name__ == '__main__':
    main()
