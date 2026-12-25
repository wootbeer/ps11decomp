"""Writes the game's data in words: songs, sound effects, level scripts, weapons, sprites, texts, colours.

Each kind has a macro in decomp/macros.inc; the formats are in docs/NOTES.md. What doesn't fit its format is
left as bytes, so the assembly is always the same as the ROM.
"""
import os
import re

import codemap
from codemap import loc, off
from names import Constants

LEVELS = ['Desert', 'Badlands', 'Forest', 'Jungle', 'Volcano', 'Glacier', 'Space', 'Cephei']
# Maps and the bytes in a row of theirs. Tiles have 16 each.
MAP_ROWS = [(r'Boss\dMap|(Menu|Credits|CreditsFirst)(Map|Attrs)\w*|(%s)Map' % '|'.join(LEVELS), 32),
            (r'(Sunsoft|Paragon|Continue|Blast)Map', 40), (r'Title(Map|Attrs)|ColorOnlyMap', 32),
            (r'StoryMap\d+|\w+Briefing', 20), (r'StatusBarMap', 10), (r'WarpLines', 16)]
START = bytes((0x51, 0x2B, 0x52, 0x53, 0x5C, 0x84))     # the word, its letters half a tile over
CHARMAPS = os.path.join(codemap.ROOT, 'decomp', 'charmap.inc')
MUSIC_LENGTHS = [1, 2, 1, 1, 1, 1, 1, 0, 2, 0, 1, 0, 0, 0, 0, 1, 1, 2, 1]
SFX_LENGTHS = [1, 1, 0, 1, 2, 1, 3, 0, 0, 0, 1, 1]
NEXT_PATTERN, JUMP, STOP = 7, 8, 9
PASSWORD_LETTERS = '!FHLNPSTVXZG3470'     # a digit is one of these
SFX_END, SFX_TONE, WAVE_CHANNEL = 2, 10, 2


def read_charmaps():
    """{screen: {tile: letter}}"""
    maps = {}
    with open(CHARMAPS) as f:
        for line in f:
            m = re.match(r'NEWCHARMAP (\w+)', line)
            if m:
                now = maps[m[1]] = {}
            m = re.match(r'\tCHARMAP "(.+)", \$(\w\w)', line)
            if m:
                now.setdefault(int(m[2], 16), m[1])
    return maps


def camel(name):
    return ''.join(w.capitalize() for w in name.split('_'))


class Data:
    """`lines`: offset -> (how many bytes, the line). `labels`: offset -> name. `notes`: offset -> comment."""

    def __init__(self, rom, names, ram_name):
        self.rom, self.names, self.ram_name = rom, names, ram_name
        self.at = {n: o for o, n in names.items()}
        self.const = Constants()
        self.lines, self.labels, self.notes = {}, {}, {}
        self.maps = read_charmaps()
        self.widths = {}    # offset of a map -> the bytes of a row
        self.header()
        self.songs()
        self.sound_effects()
        self.level_tables()
        self.level_scripts()
        self.weapons()
        self.fire_patterns()
        self.object_types()
        self.sprites()
        self.mini_bosses()
        self.story()
        self.texts()
        self.colors()
        self.small_tables()
        for o, name in list(self.names.items()) + list(self.labels.items()):
            for pattern, width in MAP_ROWS:
                if re.match(pattern + '$', name):
                    self.widths[o] = width

    # ---- helpers ----

    def word(self, o):
        return self.rom[o] | self.rom[o + 1] << 8

    def big(self, o):
        return ((self.rom[o] << 8 | self.rom[o + 1]) ^ 0x8000) - 0x8000

    def signed(self, o):
        return (self.word(o) ^ 0x8000) - 0x8000

    def put(self, o, n, text):
        for k in range(o, o + n):
            if k in self.lines:
                raise SystemExit('two lines for %02x:%04x' % loc(k))
        self.lines[o] = (n, text)
        return o + n

    def label(self, o, name, note=None):
        """Names a place, if it has no name yet, and gives its name."""
        name = self.names.get(o) or self.labels.setdefault(o, name)
        if note and o not in self.notes:
            self.notes[o] = note
        return name

    def label_at(self, o):
        return self.names.get(o) or self.labels.get(o)

    def constant(self, kind, v):
        return self.const.name(kind, v) or '$%02x' % v

    def next_name(self, o):
        """Where the next thing with a name starts."""
        return min((p for p in list(self.names) + list(self.labels) if p > o), default=len(self.rom))

    def header(self):
        for name, n in (('HeaderTitle', 11), ('HeaderCode', 4), ('HeaderLicensee', 2)):
            o = self.at[name]
            t = self.rom[o:o + n].rstrip(b'\0')
            self.put(o, n, f'db "{t.decode("ascii")}"' + ', 0' * (n - len(t)))

    # ---- music ----

    def songs(self):
        self.instrument_channels = {}   # offset of a program -> the channels that play it
        notes = {v: k for k, v in self.const.all.items() if re.match(r'[A-G][_s]\d$', k)}
        rom, songs = self.rom, self.at['Songs']
        for n in sorted(v for v in self.const.kind('SONG')):
            name = 'Song' + camel(self.const.kind('SONG')[n][5:])
            o = songs + 8 * n
            instruments, order = off(self.word(o), self.word(o + 2)), off(self.word(o + 4), self.word(o + 6))
            self.put(o, 4, f'far_pointer {self.label(instruments, name + "Instruments")}')
            self.put(o + 4, 4, f'far_pointer {self.label(order, name + "Order")}')
            entries, patterns, e = [], [], order
            while True:
                p = off(self.word(e + 2), self.word(e))
                entries.append(p)
                if p not in patterns:
                    patterns.append(p)
                e += 4
                if self.pattern_end(p)[1] != NEXT_PATTERN:
                    break
            used = {}
            for k, p in enumerate(patterns):
                self.label(p, f'{name}_Pattern{k:02d}')
                self.pattern(p, notes, used)
            for p in patterns:      # most have another end after the first
                end = self.pattern_end(p)
                after = end[0] + 1 + MUSIC_LENGTHS[end[1]]
                if self.rom[after] == NEXT_PATTERN and after not in self.lines and after not in self.names:
                    self.put(after, 1, 'next_pattern ; never read')
            for k, p in enumerate(entries):
                self.put(order + 4 * k, 4, f'pattern {self.label_at(p)}')
            self.instruments(name, instruments, used)
        for n in range(1, 4):
            self.pattern(self.at[f'PatternUnused{n}'], notes, {})

    def pattern_end(self, o):
        while True:
            c = self.rom[o]
            if c in (NEXT_PATTERN, JUMP, STOP):
                return o, c
            o += 1 + MUSIC_LENGTHS[c]

    def pattern(self, o, notes, used):
        r = self.rom
        while True:
            c = r[o]
            n = 1 + MUSIC_LENGTHS[c]
            a = r[o + 1]
            ch, rest = a & 3, a >> 2
            t = None
            if c == 0:
                t = f'music_wait {a}'
            elif c == 1:
                b = r[o + 2]
                used.setdefault(b >> 2, set()).add(b & 3)
                t = f'note {notes.get(a, a)}, {b >> 2}, {b & 3}'
            elif c == 2:
                used.setdefault(rest, set()).add(ch)
                t = f'instrument {rest}, {ch}'
            elif c in (3, 4) and not a & 0x0C:
                t = f'{"music_volume" if c == 3 else "vibrato"} {a >> 4}, {ch}'
            elif c == 5:
                t = f'no_slide {a}'
            elif c == 6:
                t = f'priority {a}'
            elif c == NEXT_PATTERN:
                t = 'next_pattern'
            elif c == JUMP:
                t = f'jump_pattern {self.signed(o + 1)} ; {-self.signed(o + 1) // 4} patterns back'
            elif c == 10:
                t = f'tempo {a}'
            elif 11 <= c <= 14:
                t = f'rows {c - 10}'
            elif c in (15, 16):
                t = f'slide_{"up" if c == 15 else "down"} {a >> 4}, {(a >> 2 & 3) + 1}, {ch}'
            elif c == 17:
                t = f'arpeggio {a >> 4}, {a & 15}, {r[o + 2]}'
            elif c == 18:
                t = f'duty ${a & 0xFC:02x}, {ch}'
            if o not in self.lines:     # two songs could share a pattern
                self.put(o, n, t or 'db ' + ', '.join('$%02x' % x for x in r[o:o + n]))
            o += n
            if c in (NEXT_PATTERN, JUMP, STOP):
                return

    def instruments(self, name, table, used):
        bank, count = loc(table)[0], max(used) + 1
        end = min(self.next_name(table), (bank + 1) * 0x4000)
        # the rest of the table, if there is any, still points to programs before it
        while table + 2 * count + 2 <= end and 0x4000 <= self.word(table + 2 * count) < loc(table)[1] and \
                self.word(table + 2 * count) > self.word(table + 2 * count - 2):
            count += 1
        places = [off(bank, self.word(table + 2 * k)) for k in range(count)]
        for k, p in enumerate(places):
            self.put(table + 2 * k, 2, f'dw {self.label(p, f"{name}_Instrument{k:02d}")}')
        for k, p in enumerate(places):
            if p not in self.lines:
                wave = WAVE_CHANNEL in used.get(k, ())
                if k not in used:   # nothing plays it: a wave, if only that ends where the next thing starts
                    wave = self.program_end(p, False) not in places + [table]
                    if wave and self.program_end(p, True) not in places + [table]:
                        continue
                self.program(p, wave)

    def program_end(self, o, wave):
        while self.rom[o] < len(SFX_LENGTHS):
            c = self.rom[o]
            o += 1 + (17 if c == SFX_TONE and wave else SFX_LENGTHS[c])
            if c == SFX_END:
                return o
        return None

    def program(self, o, wave):
        """A channel's program. The wave channel's have their waves in them."""
        r, start = self.rom, o
        done = []
        while True:
            c = r[o]
            if c >= len(SFX_LENGTHS):
                return
            n = 1 + (17 if c == SFX_TONE and wave else SFX_LENGTHS[c])
            a = '$%02x' % r[o + 1]
            if c == 0:
                t = f'sfx_wait {r[o + 1]}'
            elif c == SFX_TONE and wave:
                t = f'sfx_wave {a}, ' + ', '.join('$%02x%02x' % (r[k], r[k + 1]) for k in range(o + 2, o + 18, 2))
            else:
                t = {1: f'sfx_play {a}', 2: 'sfx_end', 3: f'sfx_music_volume {a}',
                     4: 'sfx_frequency $%04x' % self.word(o + 1), 5: f'sfx_volume {a}',
                     6: f'sfx_volume_frequency {a}, $%04x' % self.word(o + 2), 7: 'sfx_pan_both', 8: 'sfx_pan_right',
                     9: 'sfx_pan_left', 10: f'sfx_tone {a}', 11: f'sfx_sweep {a}'}[c]
            done.append((o, n, t))
            o += n
            if c == SFX_END:
                break
            if o != start and self.label_at(o):
                break
        for x in done:
            self.put(*x)

    def sound_effects(self):
        table = self.at['SoundEffects']
        for n, c in sorted(self.const.kind('SFX').items()):
            if n == 0xFF:
                continue
            row = []
            for ch in range(4):
                p = self.word(table + 8 * n + 2 * ch)
                if p:
                    p = off(0x10, p)
                    row.append(self.label(p, f'Sfx{camel(c[4:])}_Ch{ch + 1}'))
                    if p not in self.lines:
                        self.program(p, ch == WAVE_CHANNEL)
                else:
                    row.append('0')
            self.put(table + 8 * n, 8, f'dw {", ".join(row)} ; {c}')
        o = self.at['Notes']
        for octave in range(6):
            self.put(o + 24 * octave, 24, 'dw ' + ', '.join(
                '$%04x' % self.word(o + 24 * octave + 2 * k) for k in range(12)) + f' ; C{octave + 2} to B{octave + 2}')

    # ---- levels ----

    def level_tables(self):
        o = self.at['Levels']
        for n, name in enumerate(LEVELS):
            for k, what in enumerate(('map', 'script', 'nothing reads it', 'tiles', 'palettes')):
                p = o + 20 * n + 4 * k
                to = self.label_at(off(self.word(p), self.word(p + 2)))
                if to:
                    self.put(p, 4, f'far_pointer {to} ; ' + (f'{name}: ' if k == 0 else '') + what)
        o = self.at['LevelExtraTiles']
        for n in range(11):     # three more than there are levels
            to = off(1, self.word(o + 2 * n))
            self.put(o + 2 * n, 2, f'dw {self.label_at(to)}')
            while self.rom[to] and to not in self.lines:
                self.put(to, 3, f'db {self.rom[to]}, ${self.rom[to + 1]:02x}, {self.rom[to + 2]} '
                                '; tiles, the first, the video bank')
                to += 3 + 16 * self.rom[to]
        o = self.at['LevelPasswords']
        for n, name in enumerate(LEVELS):
            v = self.word(o + 2 * n)
            letters = ''.join(PASSWORD_LETTERS[v >> s & 15] for s in (12, 8, 4, 0))
            self.put(o + 2 * n, 2, f'dw ${v:04x} ; {name}: {letters}')

    def level_scripts(self):
        r = self.rom
        for name in LEVELS:
            o = self.at[name + 'Script']
            while True:
                count = r[o]
                o = self.put(o, 1, f'script_line {count}')
                for _ in range(count):
                    c = r[o]
                    if c == 0:
                        self.put(o, 1, 'script_end')
                        break
                    if c < 0x60:
                        o = self.put(o, 9, 'enemy ' + ', '.join(str(x) for x in (
                            self.constant('ENEMY', c - 1), r[o + 1], r[o + 4], self.big(o + 2), self.big(o + 5),
                            r[o + 7], self.constant('ITEM', r[o + 8]))))
                    elif c < 0x80:
                        o = self.put(o, 1, f'event {self.constant("EVENT", c - 0x60)}')
                    elif c < 0xA0:
                        o = self.put(o, 1, f'play_song {self.constant("SONG", c - 0x80)}')
                    elif c < 0xC0:
                        o = self.put(o, 1, 'db $%02x ; nothing' % c)
                    elif c < 0xFE:
                        o = self.put(o, 1, f'mini_boss {c - 0xC0}')
                    elif c == 0xFE:
                        o = self.put(o, 3, f'rows_left {self.word(o + 1)}')
                    else:
                        o = self.put(o, 2, f'load_palette {r[o + 1]}')
                        o = self.rgb(o, 4)
                else:
                    o = self.put(o, 1, f'script_wait {r[o]}')
                    continue
                break

    # ---- weapons, enemies, sprites ----

    def shot(self, o):
        r = self.rom
        y, x = self.big(o + 1), self.big(o + 6)
        routine = self.names.get(off(2, self.word(o + 12)))
        if y & 255 or x & 255 or not routine:
            return o + 14
        return self.put(o, 14, f'shot {r[o]}, {r[o + 5]}, {y >> 8}, {x >> 8}, {self.big(o + 3)}, {self.big(o + 8)}, '
                               f'{self.constant("SPRITE", r[o + 10])}, {r[o + 11]}, {routine}')

    def weapons(self):
        o = self.at['Weapons']
        for w, c in sorted(self.const.kind('WEAPON').items()):
            powers = off(1, self.word(o + (w >> 4) * 2))
            self.put(o + (w >> 4) * 2, 2, f'dw {self.label_at(powers)} ; {c}')
            for p in range(5):
                v = off(1, self.word(powers + 2 * p))
                self.put(powers + 2 * p, 2, f'dw {self.label(v, camel(c[7:]) + "Power%d" % p)}')
                q = self.put(v, 4, f'volley {self.constant("SFX", self.rom[v])}, {self.rom[v + 1]}, {self.rom[v + 2]}, '
                                   f'{self.rom[v + 3]}')
                for _ in range(self.rom[v + 3]):
                    q = self.shot(q)

    def fire_patterns(self):
        o = self.at['EnemyFirePatterns']
        for n, c in sorted(self.const.kind('FIRE').items()):
            p = off(2, self.word(o + 2 * n))
            self.put(o + 2 * n, 2, f'dw {self.label(p, camel(c))}')
            q = self.put(p, 2, f'fire_pattern {self.constant("SFX", self.rom[p])}, {self.rom[p + 1]}')
            for _ in range(self.rom[p + 1]):
                q = self.shot(q)

    def object_types(self):
        o, r = self.at['ObjectTypes'], self.rom
        for n, c in sorted(self.const.kind('ENEMY').items()):
            self.put(o, 8, f'object_type {r[o]}, {r[o + 1]}, {self.constant("SPRITE", r[o + 2])}, {r[o + 3]}, '
                           f'${r[o + 4]:02x}, {self.names[off(2, self.word(o + 5))]}, '
                           f'{self.const.name("FLAG", r[o + 7]) or 0} ; {c}')
            o += 8

    def sprites(self):
        o, r = self.at['Sprites'], self.rom
        for n in range(160):
            p, c = self.word(o + 2 * n), self.constant('SPRITE', n)
            if p >= 0x8000:
                self.put(o + 2 * n, 2, f'dw {self.ram_name(p, 4)} ; {c}')
                continue
            p = off(4, p)
            base, _, k = c[7:].partition(' + ')
            self.put(o + 2 * n, 2, f'dw {self.label(p, "Sprite" + camel(base) + (f"_{k}" if k else ""))} ; {c}')
            if p not in self.lines:
                self.sprite(p)

    def sprite(self, p):
        q = self.put(p, 1, f'db {self.rom[p]}')
        for _ in range(self.rom[p]):
            q = self.sprite_part(q)

    def sprite_part(self, q):
        r = self.rom
        return self.put(q, 4, f'sprite_part {r[q]}, {r[q + 1]}, ${r[q + 2]:02x}, ${r[q + 3]:02x}')

    def mini_bosses(self):
        o, r = self.at['MiniBosses'], self.rom
        for n in range(8):
            self.put(o + 4 * n, 4, f'db {r[o + 4 * n]}, {r[o + 4 * n + 1]}\n\tdw '
                                   f'{self.label_at(off(9, self.word(o + 4 * n + 2)))}')
        for k in range(8):
            self.sprite_part(self.at['MiniBossSprite'] + 4 * k)
        self.words('MiniBossExplosionSpeeds', 2, 16)

    # ---- texts ----

    def text(self, macro, charmap, o, n):
        """n tiles of text: letters where they are letters, or None when there are too few of them."""
        letters = self.maps[charmap]
        out, now, words = [], '', 0
        row = self.rom[o:o + n]
        for run in re.findall(r'[A-Za-z0-9]+', ''.join(
                letters.get(t, '\0') if len(letters.get(t, '\0')) == 1 else '\0' for t in row)):
            words = max(words, len(run))
        if words < 3:
            return None
        for t in row:
            if t in letters:
                now += letters[t]
            else:
                if now:
                    out.append(f'"{now}"')
                    now = ''
                out.append('$%02x' % t)
        if now:
            out.append(f'"{now}"')
        return f'{macro} ' + ', '.join(out)

    def rows(self, o, rows, width, screens, shown=None):
        """A map with texts: each row in the letters of one of the screens, or bytes. `shown`: the tiles of a row
        that are on the screen."""
        for _ in range(rows):
            for macro, charmap in screens:
                t = self.text(macro, charmap, o, shown or width)
                if t:
                    self.put(o, shown or width, t)
                    break
            if START in self.rom[o:o + width] and o not in self.lines:
                self.put(o, shown, 'db ' + ', '.join('$%02x' % x for x in self.rom[o:o + shown]) + ' ; START')
            o += width

    def texts(self):
        font = (('text', 'font'), ('big_top', 'font_top'), ('big_bottom', 'font_bottom'))
        for name in LEVELS:
            self.rows(self.at[name + 'Briefing'], 7, 20, font)
        self.rows(self.at['CreditsFirstMap'], 32, 32, font)
        o = self.at['CreditsMap']
        self.rows(o, (self.next_name(o) - o) // 32, 32, font)
        self.rows(self.at['ColorOnlyMap'] + 12 * 32, 4, 32, (('color_only_text', 'color_only'),))
        o = self.at['MenuMaps']
        for n, c in sorted(self.const.kind('MENU').items()):
            self.label(o + 160 * n, 'MenuMap' + camel(c[5:]))
            self.label(self.at['MenuAttrs'] + 160 * n, 'MenuAttrs' + camel(c[5:]))
            self.rows(o + 160 * n, 5, 32, (('menu_text', 'menu'),), 20)

    def story(self):
        o = self.at['StoryPages']
        for n in range(12):
            to = [self.word(o + 8 * n + 2 * k) for k in range(4)]
            banks = (0x1A, 8 if n == 11 else 7, 0x1A, 0x1A)
            self.put(o + 8 * n, 8, 'dw ' + ', '.join(self.label_at(off(b, a)) for b, a in zip(banks, to)))
            self.rows(off(0x1A, to[0]) + 12 * 20, 6, 20, (('story_text', 'story'),))  # a picture is above
        for name in ('StorySprites', 'EndingSprites', 'NoStorySprites'):
            p = self.at[name]
            while self.rom[p]:
                p = self.sprite_part(p)
            if p not in self.lines and p not in self.names:
                self.put(p, 1, 'db 0')

    # ---- colours and small tables ----

    def rgb(self, o, n):
        """n colours, or bytes if one has a bit too many."""
        v = [self.word(o + 2 * k) for k in range(n)]
        if any(x & 0x8000 for x in v):
            return self.put(o, 2 * n, 'dw ' + ', '.join('$%04x' % x for x in v))
        return self.put(o, 2 * n, 'rgb ' + ', '.join('%d,%d,%d' % (x & 31, x >> 5 & 31, x >> 10 & 31) for x in v))

    def colors(self):
        for o, name in list(self.names.items()):
            if name.endswith('Colors'):
                end = min(self.next_name(o), o + (0xC0 if name == 'BlastColors' else 0x80))
                while o + 8 <= end and not any(k in self.lines for k in range(o, o + 8)):
                    o = self.rgb(o, 4)

    def words(self, name, per_line, lines):
        o = self.at[name]
        for _ in range(lines):
            o = self.put(o, 2 * per_line, 'dw ' + ', '.join(str(self.signed(o + 2 * k)) for k in range(per_line)))

    def small_tables(self):
        r = self.rom
        for p in 'ABCD':
            self.words('Path' + p, 2, 10)
        o = self.at['RandomWeaponItems']
        for k in range(0, 260, 4):
            self.put(o + k, 4, 'db ' + ', '.join(self.constant('SPRITE', x) for x in r[o + k:o + k + 4]))
        o, end = self.at['NextItem'], self.next_name(self.at['NextItem'])
        while o + 2 <= end and r[o] in self.const.kind('SPRITE'):
            o = self.put(o, 2, f'db {self.constant("SPRITE", r[o])}, {self.constant("SPRITE", r[o + 1])}')
        o = self.at['PasswordCursorPlaces']
        for k in range(4):
            self.put(o + 2 * k, 2, f'db {r[o + 2 * k]}, {r[o + 2 * k + 1]}')
        o = self.at['EventStates']
        for n, c in sorted(self.const.kind('EVENT').items()):
            to = self.names[off(r[o + 4 * n + 2], self.word(o + 4 * n))]
            self.put(o + 4 * n, 4, f'dw {to}, BANK({to}) ; {c}')
