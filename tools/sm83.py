"""SM83 (Game Boy CPU) instruction decoder, in RGBDS syntax."""

R8 = ['b', 'c', 'd', 'e', 'h', 'l', '[hl]', 'a']
R16 = ['bc', 'de', 'hl', 'sp']
R16S = ['bc', 'de', 'hl', 'af']
CC = ['nz', 'z', 'nc', 'c']
ALU = ['add a,', 'adc a,', 'sub a,', 'sbc a,', 'and a,', 'xor a,', 'or a,', 'cp a,']
ROT = ['rlc', 'rrc', 'rl', 'rr', 'sla', 'sra', 'swap', 'srl']

# operand kinds of an instruction: None, 'imm8', 'imm16', 'mem16' (a memory
# operand), 'io' (ldh), 'jr', 'jp', 'call', 'rst', 'sp8'
# flow: '' falls through, 'end' does not, 'branch' may do either


class Op:
    __slots__ = ('len', 'text', 'kind', 'val', 'flow')

    def __init__(self, length, text, kind=None, val=None, flow=''):
        self.len, self.text, self.kind, self.val, self.flow = length, text, kind, val, flow


INVALID = {0xD3, 0xDB, 0xDD, 0xE3, 0xE4, 0xEB, 0xEC, 0xED, 0xF4, 0xFC, 0xFD}


def decode(d, o, pc):
    """Decode the instruction at d[o], which runs at address pc. `text` has {} where the
    operand goes. None if it isn't an instruction, or runs past the end."""
    op = d[o]
    n = len(d) - o
    if op in INVALID:
        return None
    x, y, z = op >> 6, (op >> 3) & 7, op & 7

    def b():
        return d[o + 1]

    def w():
        return d[o + 1] | d[o + 2] << 8

    if op == 0xCB:
        if n < 2:
            return None
        c = b()
        r = R8[c & 7]
        k = (c >> 3) & 7
        t = f'{ROT[k]} {r}' if c < 0x40 else f"{['', 'bit', 'res', 'set'][c >> 6]} {k}, {r}"
        return Op(2, t)
    if x == 1:
        return Op(1, 'halt') if op == 0x76 else Op(1, f'ld {R8[y]}, {R8[z]}')
    if x == 2:
        return Op(1, f'{ALU[y]} {R8[z]}')

    three = op in (0x01, 0x11, 0x21, 0x31, 0x08, 0xC3, 0xCD, 0xEA, 0xFA) or \
        (x == 3 and y < 4 and z in (2, 4))
    two = (x == 0 and z == 6) or (x == 3 and z == 6) or op in (
        0x10, 0x18, 0x20, 0x28, 0x30, 0x38, 0xE0, 0xF0, 0xE8, 0xF8)
    if n < (3 if three else 2 if two else 1):
        return None

    if x == 0:
        if op == 0x00:
            return Op(1, 'nop')
        if op == 0x08:
            return Op(3, 'ld [{}], sp', 'mem16', w())
        if op == 0x10:
            return Op(2, 'stop {}', 'imm8', b())
        if z == 0:
            t = (pc + 2 + (b() ^ 0x80) - 0x80) & 0xFFFF
            if op == 0x18:
                return Op(2, 'jr {}', 'jr', t, 'end')
            return Op(2, f'jr {CC[y - 4]}, {{}}', 'jr', t, 'branch')
        if z == 1:
            if op & 8:
                return Op(1, f'add hl, {R16[y >> 1]}')
            return Op(3, f'ld {R16[y >> 1]}, {{}}', 'imm16', w())
        if z == 2:
            m = ['[bc]', '[de]', '[hl+]', '[hl-]'][y >> 1]
            return Op(1, f'ld a, {m}' if op & 8 else f'ld {m}, a')
        if z == 3:
            return Op(1, f"{'dec' if op & 8 else 'inc'} {R16[y >> 1]}")
        if z == 4:
            return Op(1, f'inc {R8[y]}')
        if z == 5:
            return Op(1, f'dec {R8[y]}')
        if z == 6:
            return Op(2, f'ld {R8[y]}, {{}}', 'imm8', b())
        return Op(1, ['rlca', 'rrca', 'rla', 'rra', 'daa', 'cpl', 'scf', 'ccf'][y])

    if z == 0:
        if y < 4:
            return Op(1, f'ret {CC[y]}', flow='branch')
        if op == 0xE0:
            return Op(2, 'ldh [{}], a', 'io', 0xFF00 | b())
        if op == 0xF0:
            return Op(2, 'ldh a, [{}]', 'io', 0xFF00 | b())
        return Op(2, 'add sp, {}' if op == 0xE8 else 'ld hl, sp + {}', 'sp8', b())
    if z == 1:
        if not op & 8:
            return Op(1, f'pop {R16S[y >> 1]}')
        return [Op(1, 'ret', flow='end'), Op(1, 'reti', flow='end'),
                Op(1, 'jp hl', flow='end'), Op(1, 'ld sp, hl')][y >> 1]
    if z == 2:
        if y < 4:
            return Op(3, f'jp {CC[y]}, {{}}', 'jp', w(), 'branch')
        if op == 0xE2:
            return Op(1, 'ldh [c], a')
        if op == 0xF2:
            return Op(1, 'ldh a, [c]')
        return Op(3, 'ld [{}], a' if op == 0xEA else 'ld a, [{}]', 'mem16', w())
    if z == 3:
        if op == 0xC3:
            return Op(3, 'jp {}', 'jp', w(), 'end')
        return Op(1, 'di' if op == 0xF3 else 'ei')
    if z == 4:
        return Op(3, f'call {CC[y]}, {{}}', 'call', w())
    if z == 5:
        if op == 0xCD:
            return Op(3, 'call {}', 'call', w())
        return Op(1, f'push {R16S[y >> 1]}')
    if z == 6:
        return Op(2, f'{ALU[y]} {{}}', 'imm8', b())
    return Op(1, f'rst ${y * 8:02x}', 'rst', y * 8)
