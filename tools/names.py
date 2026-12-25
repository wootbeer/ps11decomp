"""Finds what the numbers in the code are, so the assembly can name them.

It runs each routine without its values, and only keeps track of what the registers hold: a number and the
instruction it is from, a place in an object, or what was read from a variable. A number that is compared
with a variable, kept in one or given to a routine then has the names of its kind, from decomp/constants.inc.
"""
import os
import re

import codemap
import sm83
from codemap import OP, loc, off

CONSTANTS = os.path.join(codemap.ROOT, 'decomp', 'constants.inc')
OBJECT_SIZE = 25
JUMP = 20   # an object's routine starts with hl there

# What is in a variable, or goes to a routine in a register.
KINDS = {
    'hKeys': 'KEY', 'hKeysPressed': 'KEY', 'hKeysChanged': 'KEY', 'hKeysReleased': 'KEY', 'hShipKeys': 'KEY',
    'hShipKeysPressed': 'KEY', 'wArmor': 'ARMOR', 'wMiniBoss': 'MINI_BOSS', 'wLevel': 'LEVEL', 'wMenuItem': 'MENU',
    'wStoryPage': 'STORY', 'rLCDC': 'LCDC', 'rIE': 'INT', 'rIF': 'INT', 'rBCPS': 'PALETTE', 'rOCPS': 'PALETTE',
    'rP1': 'JOYPAD', 'rSTAT': 'STAT', 'wSfxQueue': 'SFX', 'wBombs': 'BOMBS', 'wWeapon': 'WEAPON',
    'wChannelsFree': 'CHANNEL',
}
FIELD_KINDS = {'OBJ_SPRITE': 'SPRITE', 'OBJ_FLAGS': 'FLAG'}
ARGUMENTS = {
    'PlaySfx': ('a', 'SFX'), 'PlaySong': ('a', 'SONG'), 'EnemyFire': ('e', 'FIRE'), 'SpawnEnemy': ('c', 'ENEMY'),
    'DrawMenu': ('a', 'MENU'),
}
FLAGS = {'CHANNEL', 'KEY', 'LCDC', 'INT', 'FLAG', 'STAT'}
# Where an address of code or data goes a byte at a time, and the bank it is in; None: the code's own.
ADDRESSES = {'OBJ_ROUTINE': 2, 'wStateFunc': None, 'wMiniBossFunc': 9, 'wLevelUpdateFunc': 1, 'wPlayerFunc': 1,
             'hStatJump': 0, 'hVBlankJump': 0, 'hTimerJump': 0, 'wSfxPtr': 0}
# What these routines leave as it was.
KEEP = {'WaitVBlank': 'bcdehl', 'HdmaFromBank': 'bc', 'Enemy_PathANext': 'hl', 'Enemy_PathBNext': 'hl',
        'Enemy_PathCNext': 'hl', 'Enemy_PathDNext': 'hl'}
BOSS_BANKS = (0x05, 0x08, 0x0C, 0x0D, 0x0F, 0x12, 0x14, 0x15)


def read_constants():
    """{name: number}, in the file's order."""
    with open(CONSTANTS) as f:
        found = re.findall(r'^DEF (\w+) EQU (\$?)([0-9a-f]+)', f.read(), re.M)
    return {n: int(v, 16 if h else 10) for n, h, v in found}


class Constants:
    def __init__(self):
        self.all = read_constants()

    def kind(self, kind):
        return {v: n for n, v in self.all.items() if n.startswith(kind + '_')}

    def name(self, kind, v):
        """The name of a number of this kind, or None. Flags are put together; a sprite can be one of several."""
        names = self.kind(kind)
        if v in names and not (kind in FLAGS and v == 0):
            return names[v]
        if kind in FLAGS:
            got = [n for b, n in sorted(names.items()) if b and v & b == b and bin(b).count('1') == 1]
            if v and sum(self.all[n] for n in got) == v:
                return ' | '.join(got)
        if kind == 'SPRITE':
            first = max((s for s in names if s <= v), default=None)
            if first is not None and v < 160:
                return f'{names[first]} + {v - first}'
        if kind == 'WEAPON' and v >> 4 << 4 in names and 0 < v & 15 <= 4:
            return f'{names[v >> 4 << 4]} | {v & 15}'
        return None

    def bit(self, kind, k):
        return self.kind(kind).get(1 << k) if kind in FLAGS else None


# What a register can hold: ('n', number, {(instruction, 'l' or 'h' or '')}); ('o', 'h' or 'l', place): half of
# an object's address and the place in it; ('v', what): read from a variable or field; None: not known.
class State:
    __slots__ = ('r', 'stack')

    def __init__(self, r=None, stack=()):
        self.r = r or dict.fromkeys('abcdehl')
        self.stack = tuple(stack)

    def copy(self):
        return State(dict(self.r), self.stack)

    def pair(self, p):
        """('n', number, sources) or ('o', place), or None."""
        h, l = self.r[p[0]], self.r[p[1]]
        if h and l and h[0] == l[0] == 'n':
            return ('n', h[1] << 8 | l[1], h[2] | l[2])
        if h and l and h[0] == l[0] == 'o' and h[1] == 'h' and l[1] == 'l' and h[2] == l[2]:
            return ('o', h[2])
        return None

    def set_pair(self, p, v):
        if v is None:
            self.r[p[0]] = self.r[p[1]] = None
        elif v[0] == 'n':
            self.r[p[0]] = ('n', v[1] >> 8 & 255, v[2])
            self.r[p[1]] = ('n', v[1] & 255, v[2])
        else:
            self.r[p[0]], self.r[p[1]] = ('o', 'h', v[1]), ('o', 'l', v[1])


def join(a, b):
    if a == b:
        return a
    if a and b and a[0] == b[0] == 'n' and a[1] == b[1]:
        return ('n', a[1], a[2] | b[2])
    return None


class Analysis:
    def __init__(self, rom, m, names, ram_name):
        """ram_name(address, bank) gives a variable's name."""
        self.rom, self.map, self.ram_name = rom, m, ram_name
        self.at = {n: o for o, n in names.items()}
        self.names = names
        self.const = Constants()
        self.places = {}    # instruction -> the place in an object its [hl] or [de] is at
        self.kinds = {}     # instruction with a number -> the kinds it was seen as
        self.wide = {}      # the same for ld bc, number with 0 as its high byte
        self.bits = {}      # bit, res, set -> kind
        self.moves = {}     # ld de, number -> {(place before, place after)}
        self.far = {}       # ld de, number -> {offset in the ROM}
        self.bank_of = {}   # ld bc, bank -> {offset in the ROM}
        self.edges = {}     # add a, 256 - edge -> its name
        self.halves = {}    # ld a, half of an address -> ('LOW' or 'HIGH', 'rom' or 'video', address)
        self.recent = {}    # a name -> (where, number, the instruction it is from)
        self.dma = None     # what HDMA copies, until its bank is known
        self.run()

    def field(self, place):
        base = [n for n, v in self.const.all.items() if n.startswith('OBJ_') and v == place]
        if base:
            return base[0]
        if 0 < place < OBJECT_SIZE:
            return self.field(place - 1) + ' + 1'
        return None

    def seeds(self):
        obj = ('o', 0)
        out = {}
        for n, o in self.at.items():
            if n.startswith(('Obj_', 'Enemy_')) or n == 'Item_Update':
                s = State()
                s.set_pair('hl', ('o', JUMP))
                s.stack = (obj,)
                out[o] = s
        s = State()
        s.set_pair('hl', obj)
        out[self.at['RunObject']] = s
        for n in ('ObjectDone', 'ExplosionDone'):
            out[self.at[n]] = State(None, (obj,))
        return out

    def run(self):
        fixed = self.seeds()
        states = {o: State() for o in self.map.targets if o < len(self.rom) and self.map.kind[o] == OP and
                  not self.map.targets[o] <= {'jr', 'jp', 'call'}}
        states.update(fixed)
        work = list(states)
        steps = {}

        def go(o, s):
            if o in fixed or o >= len(self.rom) or self.map.kind[o] != OP:
                return
            old = states.get(o)
            if old is None:
                states[o] = s.copy()
            else:
                r = {k: join(old.r[k], s.r[k]) for k in old.r}
                stack = []
                for x, y in zip(old.stack[::-1], s.stack[::-1]):
                    j = x if x == y else ('n', x[1], x[2] | y[2]) if x and y and x[0] == y[0] == 'n' and x[1] == y[1] \
                        else None
                    stack.append(j)
                n = State(r, stack[::-1])
                if n.r == old.r and n.stack == old.stack:
                    return
                states[o] = n
            work.append(o)

        while work:
            o = work.pop()
            steps[o] = steps.get(o, 0) + 1
            if steps[o] > 60:
                continue
            self.step(o, states[o].copy(), go, False)
        for o in sorted(states):    # with the last states only: what an earlier one saw may not hold
            if self.map.kind[o] == OP:
                self.step(o, states[o].copy(), lambda *_: None, True)

    # ---- what is seen ----

    def see(self, reg, kind):
        if reg and reg[0] == 'n' and kind:
            for src, half in reg[2]:
                (self.kinds if half == '' else self.wide).setdefault(src, set()).add(kind)

    def kind_of(self, value):
        """The kind of what a register holds, if it is from a variable or a field."""
        if not value or value[0] != 'v':
            return None
        return FIELD_KINDS.get(value[1]) or KINDS.get(value[1])

    def where(self, s, o, mem):
        """What a [hl], [de] or [bc] is: the name of a field or a variable."""
        p = s.pair(mem)
        if not p:
            return None, None
        if p[0] == 'o':
            return self.field(p[1]), p
        n = self.ram_name(p[1], loc(o)[0]) if p[1] >= 0x8000 else None
        return n, p

    def load(self, s, o, mem):
        n, p = self.where(s, o, mem)
        if p and p[0] == 'o' and p[1] < 4:      # the next or the one before: an object's address too
            return ('o', 'lh'[p[1] % 2 == 0], 0)
        return self.load_name(n)

    def load_name(self, n):
        if n is None:
            return None
        base, _, plus = n.partition(' + ')
        if re.match(r'(w(PlayerShots|EnemyShots|Enemies|Items|BossParts|SmallExplosions)(Free)?|wDyingEnemies|'
                    r'wObjectToFree|wMiniBossObject|wBoss\d(Core|Gun\d|Left|Right|Body|Eye\d|Part2))$', base):
            return ('o', 'h' if plus else 'l', 0)
        return ('v', n)

    def store(self, n, reg, o):
        self.see(reg, FIELD_KINDS.get(n) or KINDS.get(n))
        if not n or not reg or reg[0] != 'n':
            return
        src = [x for x, half in reg[2] if half == '']
        self.recent[n] = (o, reg[1], src[0] if len(src) == 1 else None)
        base, _, k = n.partition(' + ')
        k = int(k or 0)
        first = {'hStatJump': 1, 'hVBlankJump': 1, 'hTimerJump': 1}.get(base, 0)
        if base in ADDRESSES and k >= first:
            low = k - (k - first) % 2
            a, b = (self.recent.get(f'{base} + {x}' if x else base) for x in (low, low + 1))
            bank = ADDRESSES[base]
            if a and b and abs(a[0] - b[0]) < 12:
                v = b[1] << 8 | a[1]
                if v < 0x8000:
                    at = off(loc(o)[0] if bank is None or bank and v < 0x4000 else bank, v)
                    if at not in self.names:
                        at = off(1, v)      # the states that all the bosses share
                    if at in self.names:
                        self.half(a, b, 'rom', at)
        if n in ('rHDMA1', 'rHDMA2'):
            a, b = self.recent.get('rHDMA2'), self.recent.get('rHDMA1')
            if a and b and abs(a[0] - b[0]) < 12:
                self.dma = (a, b)
        if n in ('rHDMA3', 'rHDMA4'):
            a, b = self.recent.get('rHDMA4'), self.recent.get('rHDMA3')
            if a and b and abs(a[0] - b[0]) < 12:
                self.half(a, b, 'video', 0x8000 | b[1] << 8 | a[1])

    def half(self, a, b, what, at):
        for which, x in (('LOW', a), ('HIGH', b)):
            if x[2] is not None:
                old = self.halves.setdefault(x[2], (which, what, at))
                if old != (which, what, at):
                    self.halves[x[2]] = None

    # ---- an instruction ----

    def step(self, o, s, go, last):
        i = sm83.decode(self.rom, o, loc(o)[1])
        t, r, bank = i.text, s.r, loc(o)[0]
        nxt = o + i.len
        m = re.search(r'\[(hl|de|bc)([+-]?)\]', t)
        mem = None
        if m and t != 'jp hl':
            n, p = self.where(s, o, m[1])
            if last and p and p[0] == 'o' and n:
                self.places[o] = n
            mem = (m[1], m[2], n, p)
        flow = True
        if bank in BOSS_BANKS and self.rom[o:o + 5] == b'\x2a\x66\x6f\xb4\x28':
            s.set_pair('hl', None)      # ld a, [hl+] / ld h, [hl] / ld l, a / or a, h / jr z: one of its parts
            r['a'] = ('o', 'l', 0)
            r['h'] = ('o', 'h', 0)
            r['l'] = ('o', 'l', 0)
            if last:
                return
            go(o + 4, s)
            return

        def imm():
            return ('n', i.val & 255, frozenset({(o, '')}))

        def after():
            if mem and mem[1]:
                p = s.pair('hl')
                d = 1 if mem[1] == '+' else -1
                s.set_pair('hl', p and (('n', p[1] + d & 0xFFFF, p[2]) if p[0] == 'n' else ('o', p[1] + d)))

        g = re.match(r'(\w+)(?: (.*))?$', t)
        op, args = g[1], (g[2] or '').split(', ')
        if op == 'ld' and args[0] in ('bc', 'de', 'hl', 'sp') and i.kind == 'imm16':
            if args[0] != 'sp':
                s.set_pair(args[0], ('n', i.val, frozenset({(o, 'w')})))
        elif op == 'ld' and args[0] == 'hl' and args[1].startswith('sp'):
            s.set_pair('hl', None)
        elif op in ('ld', 'ldh'):
            to, frm = args
            if mem and frm.startswith('['):
                v = self.load(s, o, mem[0])
                r[to] = v
                if to not in 'hl':
                    after()
            elif mem:
                v = imm() if i.kind == 'imm8' else r.get(frm)
                if last:
                    self.store(mem[2], v, o)
                after()
            elif i.kind in ('mem16', 'io'):
                if to == 'a':
                    r['a'] = self.load_name(self.ram_name(i.val, bank)) if i.val >= 0x8000 else None
                elif last:
                    self.store(self.ram_name(i.val, bank), r['a'] if frm == 'a' else None, o)
            elif i.kind == 'imm8':
                r[to] = imm()
            elif to in r and frm in r:
                r[to] = r[frm]
            elif to in r:
                r[to] = None
        elif op == 'push':
            s.stack += (s.pair(args[0]) if args[0] != 'af' else None,)
        elif op == 'pop':
            v = s.stack[-1] if s.stack else None
            s.stack = s.stack[:-1]
            if args[0] == 'af':
                r['a'] = None
            else:
                s.set_pair(args[0], v)
        elif op in ('inc', 'dec') and args[0] in ('bc', 'de', 'hl'):
            p, d = s.pair(args[0]), 1 if op == 'inc' else -1
            s.set_pair(args[0], p and (('n', p[1] + d & 0xFFFF, p[2]) if p[0] == 'n' else ('o', p[1] + d)))
        elif op == 'add' and args[0] == 'hl':
            a, b = s.pair('hl'), s.pair(args[1]) if args[1] != 'sp' else None
            res = None
            if a and b and a[0] == 'n' and b[0] == 'o':
                a, b = b, a
            if a and b and b[0] == 'n':
                d = (b[1] ^ 0x8000) - 0x8000
                if a[0] == 'o':
                    if 0 <= a[1] + d <= OBJECT_SIZE:
                        res = ('o', a[1] + d)
                        if last:
                            for src, half in b[2]:
                                self.moves.setdefault(src, set()).add((a[1], a[1] + d))
                else:
                    res = ('n', a[1] + b[1] & 0xFFFF, frozenset())
            if last and res is None:
                for x in (a, b):
                    if x and x[0] == 'n':
                        for src, half in x[2]:
                            self.moves.setdefault(src, set()).add(None)
            s.set_pair('hl', res)
        elif op in ('inc', 'dec') and args[0] in ('c', 'e', 'l') and s.pair({'c': 'bc', 'e': 'de', 'l': 'hl'}[args[0]]):
            q = {'c': 'bc', 'e': 'de', 'l': 'hl'}[args[0]]
            p, d = s.pair(q), 1 if op == 'inc' else -1
            s.set_pair(q, ('n', p[1] + d & 0xFFFF, frozenset()) if p[0] == 'n' else ('o', p[1] + d))
        elif op in ('add', 'adc', 'sub', 'sbc', 'and', 'xor', 'or', 'cp'):
            v = imm() if i.kind == 'imm8' else self.load(s, o, mem[0]) if mem else r.get(args[1])
            kind = self.kind_of(r['a'])
            if last and (op == 'cp' or op in ('and', 'or', 'xor') and kind in FLAGS | {'WEAPON'}):
                self.see(v, kind)
                if op == 'cp':
                    self.see(r['a'], self.kind_of(v))
            if last and op == 'add' and i.kind == 'imm8' and r['a'] and r['a'][0] == 'v':
                for field, edge in (('OBJ_Y', 'OFF_BOTTOM'), ('OBJ_X', 'OFF_RIGHT')):
                    if r['a'][1] == field and i.val == 256 - self.const.all[edge]:
                        self.edges[o] = f'$100 - {edge}'
            if op == 'cp' or op in ('and', 'or') and args[1] == 'a':
                pass
            elif op == 'xor' and args[1] == 'a':
                r['a'] = ('n', 0, frozenset())
            elif op in ('and', 'or') and kind in FLAGS | {'WEAPON'}:
                pass
            else:
                r['a'] = None
        elif op in ('bit', 'res', 'set'):
            reg = args[1]
            v = self.load(s, o, 'hl') if mem else r.get(reg)
            if last and self.kind_of(v):
                self.bits[o] = self.kind_of(v)
            if op != 'bit' and not mem and self.kind_of(v) not in FLAGS:
                r[reg] = None
        elif op in ('call', 'rst') or i.kind == 'jp' and i.val < 0x4000 and bank:
            far = i.kind in ('call', 'jp') and i.val == codemap.FARCALL
            if far:
                h, b = s.pair('hl'), s.pair('bc')
                to = off(b[1] & 0x1F, h[1]) if h and b and h[0] == b[0] == 'n' and h[1] < 0x8000 else None
            elif i.kind in ('call', 'jp') and i.val < 0x8000:
                to = off(bank if i.val >= 0x4000 else 0, i.val)
            else:
                to = None
            name = self.names.get(to)
            if last:
                if name in ARGUMENTS:
                    reg, kind = ARGUMENTS[name]
                    self.see(r[reg], kind)
                if name == 'CopyFromBank':
                    self.see_far(s.pair('de'), s.pair('bc'))
                if name == 'HdmaFromBank' and self.dma:
                    (a, b), self.dma = self.dma, None
                    bank_reg, v = r['c'], b[1] << 8 | a[1]
                    if bank_reg and bank_reg[0] == 'n' and 0x4000 <= v < 0x8000 and o - b[0] < 24:
                        at = off(bank_reg[1], v)
                        self.half(a, b, 'rom', at)
                        for src, half in bank_reg[2]:
                            self.bank_of.setdefault(src, set()).add(at)
            if to is not None and not far:
                q = s.copy()
                if op == 'call':
                    q.stack += (None,)
                go(to, q)
            s.r = {k: v if k in KEEP.get(name, '') else None for k, v in s.r.items()}
            if name and re.match(r'Alloc\w+$', name):
                s.set_pair('hl', ('o', 0))
            if op != 'call' and op != 'rst':
                flow = False
        elif op in ('jr', 'jp'):
            if t != 'jp hl' and i.val < 0x8000:
                go(off(bank if i.val >= 0x4000 else 0, i.val), s)
            flow = i.flow != 'end' and t != 'jp hl'
        elif op in ('ret', 'reti'):
            flow = len(args[0]) > 0 and op == 'ret'
        elif op in ('nop', 'di', 'ei', 'halt', 'stop', 'scf', 'ccf'):
            pass
        else:   # inc, dec, rotations: the register is something else now
            reg = args[0] if args[0] else 'a'
            if reg in r:
                r[reg] = None
            if op in ('rlca', 'rrca', 'rla', 'rra', 'daa', 'cpl'):
                r['a'] = None
        if flow:
            go(nxt, s)

    def see_far(self, address, bank):
        if not (address and bank and address[0] == bank[0] == 'n'):
            return
        if not (0x4000 <= address[1] < 0x8000 and bank[1] < 0x20):
            return
        o = off(bank[1], address[1])
        for src, half in address[2]:
            self.far.setdefault(src, set()).add(o)
        for src, half in bank[2]:
            self.bank_of.setdefault(src, set()).add(o)

    # ---- what to write ----

    def wide_number(self, o, v):
        kinds = self.wide.get(o, ())
        return self.const.name(next(iter(kinds)), v) if len(kinds) == 1 and v < 256 else None

    def number(self, o, v):
        """The name of the number of an instruction that takes a byte."""
        if o in self.edges:
            return self.edges[o]
        r = self.rom
        if r[o] in (0xC6, 0xD6) and v == self.const.all['SCREEN_EDGE'] or r[o] == 0xC6 and v == 0x38:
            # add a, or sub a,: past an edge, if the object's routine ends with it; or else to or from the screen
            if r[o + 2] in (0xC3, 0xDA) and self.names.get(off(2, r[o + 3] | r[o + 4] << 8)) == 'ObjectDone':
                return '$100 - ' + ('OFF_BOTTOM' if v == 0x38 else 'OFF_RIGHT')
            if v != 0x38:
                return 'SCREEN_EDGE'
        kinds = self.kinds.get(o)
        if not kinds or len(kinds) > 1:
            return None
        return self.const.name(next(iter(kinds)), v)

    def move(self, o):
        """ld de, number / add hl, de: from a field of an object to another."""
        seen = self.moves.get(o)
        if not seen or None in seen or len(seen) != 1:
            return None
        a, b = next(iter(seen))
        if b == OBJECT_SIZE:
            to = 'OBJ_SIZE'
        else:
            to = self.field(b)
        return to if a == 0 else f'{to} - {self.field(a)}' if ' + ' not in self.field(a) else \
            f'{to} - ({self.field(a)})'

    def bit_text(self, o, text):
        """bit 3, a: with the bit's name."""
        kind = self.bits.get(o)
        if not kind:
            return None
        g = re.match(r'(bit|res|set) (\d), (.*)$', text)
        n = self.const.bit(kind, int(g[2]))
        return n and f'{g[1]} B_{n}, {g[3]}'
