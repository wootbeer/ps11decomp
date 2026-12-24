"""Makes the game's assembly from your ROM: decomp/ps11.asm, for RGBDS.

  python tools/gen_asm.py [ROM]

Code comes from tools/codemap.py, names from decomp/symbols.txt, pointer tables from
decomp/tables.txt. What isn't code is written as bytes. The output is the game's own
code and data, so it is never committed.
"""
import os
import re
import sys

import codemap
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
      0x46: 'rDMA', 0x4A: 'rWY', 0x4B: 'rWX', 0x4D: 'rKEY1', 0x4F: 'rVBK', 0x51: 'rHDMA1', 0x52: 'rHDMA2',
      0x53: 'rHDMA3', 0x54: 'rHDMA4', 0x55: 'rHDMA5', 0x68: 'rBCPS', 0x69: 'rBCPD', 0x6A: 'rOCPS',
      0x6B: 'rOCPD', 0x70: 'rSVBK', 0xFF: 'rIE'}


def read_symbols():
    """{offset or RAM address + a bank mark: name}. ROM names are BANK:ADDRESS, RAM names ADDRESS."""
    code, ram, notes = {}, {}, {}
    names = set()
    with open(SYMBOLS) as f:
        for n, line in enumerate(f, 1):
            m = re.match(r'(?:([0-9a-f]{2}):)?([0-9a-f]{4})\s+([A-Za-z_][A-Za-z0-9_]*)\s*(?:;\s*(.*))?$', line)
            if not m:
                if line.strip() and not line.startswith('#'):
                    sys.exit(f'{SYMBOLS}:{n}: not understood: {line.strip()}')
                continue
            if m[3] in names:
                sys.exit(f'{SYMBOLS}:{n}: {m[3]} is there twice')
            names.add(m[3])
            a = int(m[2], 16)
            if m[1] is not None:
                k = off(int(m[1], 16), a)
                code[k] = m[3]
                if m[4]:
                    notes[k] = m[4]
            else:
                ram[a] = m[3]
                if m[4]:
                    notes['%04x' % a] = m[4]
    return code, ram, notes


class Generator:
    def __init__(self, rom):
        self.rom = rom
        self.map = codemap.load(rom)
        self.names, self.ram, self.notes = read_symbols()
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
        self.label_all()

    def label_all(self):
        for o, why in self.map.targets.items():
            local = why <= {'jr', 'jp'}
            if o < len(self.rom):
                self.labels[o] = ('_' if local else 'Sub_') + '%02x_%04x' % loc(o)
        for o, n in self.names.items():
            if self.map.kind[o] == codemap.ARG:
                sys.exit(f'{n} is in the middle of an instruction')
            self.labels[o] = n

    def rom_label(self, bank, a):
        o = off(bank, a)
        return self.labels.get(o)

    def ram_name(self, a):
        if a >= 0xFF00 and (a & 0xFF) in IO:
            return IO[a & 0xFF]
        if a in self.ram:
            return self.ram[a]
        return None

    def operand(self, o, i):
        bank = loc(o)[0]
        v = i.val
        if i.kind in ('jr', 'jp', 'call'):
            b = 1 if bank == 0 and v >= 0x4000 else bank    # bank 0 only jumps to bank 1, at start
            if v < 0x8000:
                return self.rom_label(b, v) or '$%04x' % v
            return self.ram_name(v) or '$%04x' % v
        if i.kind in ('mem16', 'io'):
            if v >= 0x8000:
                return self.ram_name(v) or '$%04x' % v
            if v in (0x2000, 0x3000):
                return 'rROMB0' if v == 0x2000 else 'rROMB1'
            return '$%04x' % v
        if i.kind == 'imm16':
            return self.pointer(o, v) or '$%04x' % v
        if i.kind == 'sp8':
            return str((v ^ 0x80) - 0x80)
        if i.kind == 'imm8':
            return '$%02x' % v
        return str(v)

    def pointer(self, o, v):
        """The name of what a 16-bit constant points to, if that's sure."""
        r, bank = self.rom, loc(o)[0]
        if 0xC000 <= v < 0xE000 or v >= 0xFF80:
            # negative offsets look like HRAM: ld de, -3 / add hl, de
            if v >= 0xFF80 and (r[o] != 0x21 or r[o + 3] in (0x09, 0x19)):
                return None
            return self.ram.get(v)
        if r[o] == 0x21 and v < 0x8000:
            # the address of a call to another bank
            for call in (o + 3,):
                if r[call] in (0xCD, 0xC3) and r[call + 1] | r[call + 2] << 8 == codemap.FARCALL and \
                        r[o - 3] == 0x01:
                    return self.labels.get(off(r[o - 2], v))
        if v < 0x8000 and v >= 0x4000 and bank:
            n = self.names.get(off(bank, v))
            return n
        if 0x40 <= v < 0x4000:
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
                t = f'ld bc, BANK({far})' if far else \
                    i.text.format(self.operand(o, i)) if i.val is not None else i.text
        return t

    def section(self, bank, out):
        r, m = self.rom, self.map
        start, end = bank * 0x4000, (bank + 1) * 0x4000
        where = 'ROM0[$0000]' if bank == 0 else f'ROMX[$4000], BANK[${bank:02x}]'
        out.append(f'\nSECTION "Bank {bank:02x}", {where}\n')
        o = start
        while o < end:
            if o in self.labels:
                n = self.labels[o]
                if not n.startswith('_'):
                    out.append('')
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
                out.append('\t' + self.code_line(o, i))
                o += i.len
            elif o in self.words:
                out.append(f'\tdw {self.labels[self.words[o]]}')
                o += 2
            else:
                e = o + 1
                while e < end and e - o < 16 and m.kind[e] == 0 and e not in self.labels and \
                        e not in self.words:
                    e += 1
                if e - o == 16:
                    run = e
                    while run < end and r[run] == r[o] and m.kind[run] == 0 and run not in self.labels \
                            and run not in self.words:
                        run += 1
                    if len(set(r[o:run])) == 1:
                        out.append(f'\tds {run - o}, ${r[o]:02x}')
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
        for a, n in sorted(self.ram.items()):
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
