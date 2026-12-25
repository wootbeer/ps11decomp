#include "hw.h"
#include "../game/level.h"
#include <math.h>
#include <string.h>

static u8 regs[0x80];
static u8 bg_colors[0x40], sprite_colors[0x40];

static void SoundWrite(u8 reg, u8 value);

u8 HwRead(u8 reg) { return regs[reg]; }

static void WriteColor(u8 *colors, u8 index_reg, u8 value)
{
    u8 *index = &regs[index_reg];
    colors[*index & 0x3f] = value;
    if (*index & 0x80) *index = 0x80 | ((*index + 1) & 0x3f);
}

void HwWrite(u8 reg, u8 value)
{
    regs[reg] = value;
    if (reg == IO_BGPD) WriteColor(bg_colors, IO_BGPI, value);
    if (reg == IO_OBPD) WriteColor(sprite_colors, IO_OBPI, value);
    if (reg >= IO_NR10 && reg < IO_WAVE + 16) SoundWrite(reg, value);
}

/* ---- The display ---- */

enum {
    LCDC_PRIORITY = 0x01, LCDC_SPRITES = 0x02, LCDC_TALL_SPRITES = 0x04, LCDC_MAP = 0x08, LCDC_TILES_8000 = 0x10,
    LCDC_WINDOW = 0x20, LCDC_WINDOW_MAP = 0x40, LCDC_ON = 0x80,
    ATTR_PALETTE = 0x07, ATTR_BANK = 0x08, ATTR_FLIP_X = 0x20, ATTR_FLIP_Y = 0x40, ATTR_PRIORITY = 0x80,
    SPRITES = 40, SPRITES_A_LINE = 10
};

static u16 Color(const u8 *colors, int palette, int color)
{
    const u8 *c = colors + palette * 8 + color * 2;
    return (c[0] | c[1] << 8) & 0x7fff;
}

static int TilePixel(int bank, int addr, int x)
{
    const u8 *t = &mem.vram[bank][addr];
    return (t[0] >> (7 - x) & 1) | (t[1] >> (7 - x) & 1) << 1;
}

/* A background tile's pixel: its color of the palette's four. */
static int GroundPixel(u8 tile, u8 attrs, int x, int y)
{
    x &= 7;
    y &= 7;
    if (attrs & ATTR_FLIP_X) x = 7 - x;
    if (attrs & ATTR_FLIP_Y) y = 7 - y;
    int addr = regs[IO_LCDC] & LCDC_TILES_8000 ? tile * 16 : 0x1000 + (signed char)tile * 16;
    return TilePixel(attrs & ATTR_BANK ? 1 : 0, addr + y * 2, x);
}

static int MapPixel(int map, int x, int y, u8 *attrs)
{
    int at = 0x1800 + map * 0x400 + (y >> 3) * 32 + (x >> 3);
    *attrs = mem.vram[1][at];
    return GroundPixel(mem.vram[0][at], *attrs, x, y);
}

/* The warp before a boss works out its scroll so slowly that the first tiles of the line still have
 * the last one. */
enum { LATE = 40 };

static const struct Sprite *sprite_list;
static int sprite_count;

void HwSprites(const struct Sprite *list, int count)
{
    sprite_list = list;
    sprite_count = count;
}

/* Of the 160 pixels of a level the status bar, on the window, has the last ones. */
enum { FIELD_W = 120, LEVEL_WX = 7 + FIELD_W, GROUND_W = 128 };

bool HwInLevel(void)
{
    return regs[IO_LCDC] & LCDC_ON && regs[IO_LCDC] & LCDC_WINDOW && regs[IO_WX] == LEVEL_WX && !regs[IO_WY];
}

/* The ground is only half the map wide, with empty tiles in the other half: it goes on there mirrored.
 * The bosses' maps are whole. */
static bool IsMirrored(int map, int y)
{
    enum { EMPTY_TILE = 0xdb, EMPTY_ATTRS = 0x0f, COLUMN = 24 };
    int at = 0x1800 + map * 0x400 + (y >> 3) * 32 + COLUMN;
    return mem.vram[0][at] == EMPTY_TILE && mem.vram[1][at] == EMPTY_ATTRS;
}

/* The bomb's blast is right of the status bar on its map, and only what the field shows of it. */
static int BlastPixel(int x, int y, u8 *attrs)
{
    enum { AT = 128, BELOW = BLAST_ROWS * 8 };
    if (y >= BELOW || (x >= AT && x < 256)) return MapPixel(1, x < AT || x >= 256 ? AT + (x & 7) : x, y, attrs);
    const u8 *tile = BlastTile(y >> 3, (x >> 3) - AT / 8);
    *attrs = tile[1];
    return GroundPixel(tile[0], tile[1], x, y);
}

/* Darker, to tell where the ship can't go. */
static u16 Shade(u16 c)
{
    return (c & 31) * 5 / 8 | (c >> 5 & 31) * 5 / 8 << 5 | (c >> 10 & 31) * 5 / 8 << 10;
}

/* A line, `side` pixels wider on both sides of the field: x is 0 where the hardware's picture starts. */
static void DrawLine(int line, int *window_line, bool late, u8 last_scx, u8 last_scy, int side, u16 *out)
{
    u8 lcdc = regs[IO_LCDC], attr[WIDE_W], colors[WIDE_W], *attrs = attr + side, *color = colors + side;
    int window_x = regs[IO_WX] - 7 + side, right = SCREEN_W + side, map = !!(lcdc & LCDC_MAP);
    bool window = lcdc & LCDC_WINDOW && line >= regs[IO_WY] && window_x < right;
    bool blast = side && map, mirrored = side && !map && IsMirrored(map, (line + regs[IO_SCY]) & 255);
    out += side;
    for (int x = -side; x < right; x++) {
        if (window && x >= window_x) {
            color[x] = MapPixel(!!(lcdc & LCDC_WINDOW_MAP), x - window_x, *window_line, &attrs[x]);
        } else if (blast) {
            color[x] = BlastPixel(x + regs[IO_SCX], (line + regs[IO_SCY]) & 255, &attrs[x]);
        } else if (side) {
            int map_x = (x + regs[IO_SCX]) & 255;
            if (mirrored && map_x >= GROUND_W) map_x = 255 - map_x;
            color[x] = MapPixel(map, map_x, (line + regs[IO_SCY]) & 255, &attrs[x]);
        } else {
            color[x] = late && x + (last_scx & 7) < LATE
                ? MapPixel(map, (x + last_scx) & 255, (line + last_scy) & 255, &attrs[x])
                : MapPixel(map, (x + regs[IO_SCX]) & 255, (line + regs[IO_SCY]) & 255, &attrs[x]);
        }
        out[x] = Color(bg_colors, attrs[x] & ATTR_PALETTE, color[x]);
        if (mirrored && (x < 0 || (x >= FIELD_W && x < window_x))) out[x] = Shade(out[x]);
    }
    if (window) ++*window_line;
    if (!(lcdc & LCDC_SPRITES)) return;

    int height = lcdc & LCDC_TALL_SPRITES ? 16 : 8, count = 0;
    int number = sprite_list ? sprite_count : SPRITES, most = sprite_list ? sprite_count : SPRITES_A_LINE;
    if (side) right = window_x; /* none over the status bar */
    bool take[WIDE_W] = {false}, *taken = take + side; /* the first sprite in the list is in front */
    for (int i = 0; i < number && count < most; i++) {
        const u8 *o = mem.oam + i * 4;
        const struct Sprite s = sprite_list ? sprite_list[i] : (struct Sprite){.x = o[1], .y = o[0], .tile = o[2], .attrs = o[3]};
        int row = line - (s.y - 16);
        if (row < 0 || row >= height) continue;
        if (sprite_list && !side && (s.x < 0 || s.x > 0x80)) continue; /* the game hides these */
        count++;
        if (s.attrs & ATTR_FLIP_Y) row = height - 1 - row;
        int tile = height == 16 ? s.tile & 0xfe : s.tile;
        for (int i = 0; i < 8; i++) {
            int x = s.x - 8 + i;
            if (x < -side || x >= right || taken[x]) continue;
            int c = TilePixel(s.attrs & ATTR_BANK ? 1 : 0, tile * 16 + row * 2, s.attrs & ATTR_FLIP_X ? 7 - i : i);
            if (!c) continue;
            taken[x] = true;
            if (color[x] && lcdc & LCDC_PRIORITY && (s.attrs | attrs[x]) & ATTR_PRIORITY) continue;
            out[x] = Color(sprite_colors, s.attrs & ATTR_PALETTE, c);
        }
    }
}

static void DrawFrame(u16 *pixels, int pitch, int side)
{
    enum { STAT_LINE = 0x40, LINES = 154, STAT_WARP = 0x15ee };
    if (!(regs[IO_LCDC] & LCDC_ON)) {
        memset(pixels, 0xff, SCREEN_H * pitch * sizeof *pixels);
        return;
    }
    int window_line = 0;
    for (int line = 0; line < LINES; line++) { /* the line effects go on below the screen */
        u8 scx = regs[IO_SCX], scy = regs[IO_SCY];
        regs[IO_LY] = line;
        bool effect = regs[IO_STAT] & STAT_LINE && regs[IO_LYC] == line, late = effect && hStatJump == STAT_WARP;
        if (effect) LineInterrupt();
        if (line < SCREEN_H) DrawLine(line, &window_line, late, scx, scy, side, pixels + line * pitch);
    }
}

void HwDrawFrame(u16 pixels[SCREEN_H][SCREEN_W]) { DrawFrame(pixels[0], SCREEN_W, 0); }

int HwDrawWide(u16 pixels[SCREEN_H][WIDE_W], int side)
{
    if (!HwInLevel()) side = 0;
    DrawFrame(pixels[0], WIDE_W, side);
    return SCREEN_W + side * 2;
}

/* ---- Sound ---- */

enum { CLOCK = 4194304, SEQUENCER = CLOCK / 512, CHANNELS = 4, WAVE = 2, NOISE = 3 };

typedef struct {
    bool on, dac;
    int length, volume, envelope_timer;
    int freq;           /* 11 bits */
    double timer;       /* clocks to the next step */
    int step;           /* of the wave form */
    unsigned lfsr;
} Channel;

static Channel ch[CHANNELS];
static int sweep_freq, sweep_timer;
static bool sweep_on;
static double sequencer_timer = SEQUENCER;
static int sequencer_step;
static double held[2]; /* what the output's capacitors hold */

static u8 *ChannelRegs(int i) { return &regs[IO_NR10 + i * 5]; }

void HwReset(void)
{
    memset(regs, 0, sizeof regs);
    memset(ch, 0, sizeof ch);
    memset(held, 0, sizeof held);
    sweep_on = false;
}

static double Period(int i)
{
    if (i == NOISE) {
        u8 r = regs[IO_NR10 + 0x12];
        int divisor = r & 7 ? (r & 7) * 16 : 8;
        return (double)divisor * (1 << (r >> 4));
    }
    return (2048 - ch[i].freq) * (i == WAVE ? 2 : 4);
}

static int SweptFreq(void)
{
    u8 r = regs[IO_NR10];
    int by = sweep_freq >> (r & 7), freq = r & 8 ? sweep_freq - by : sweep_freq + by;
    if (freq > 2047) ch[0].on = false;
    return freq;
}

static void Trigger(int i)
{
    const u8 *r = ChannelRegs(i);
    Channel *c = &ch[i];
    c->on = c->dac;
    if (!c->length) c->length = i == WAVE ? 256 : 64;
    c->timer = Period(i);
    c->volume = r[2] >> 4;
    c->envelope_timer = r[2] & 7;
    if (i == WAVE) c->step = 0;
    if (i == NOISE) c->lfsr = 0x7fff;
    if (i == 0) {
        int every = r[0] >> 4 & 7;
        sweep_freq = c->freq;
        sweep_timer = every ? every : 8;
        sweep_on = every || r[0] & 7;
        if (r[0] & 7) SweptFreq();
    }
}

static void SoundWrite(u8 reg, u8 value)
{
    if (reg >= IO_NR50) return;
    int i = (reg - IO_NR10) / 5;
    Channel *c = &ch[i];
    switch ((reg - IO_NR10) % 5) {
    case 0:
        if (i == WAVE) c->dac = value & 0x80;
        break;
    case 1: c->length = i == WAVE ? 256 - value : 64 - (value & 63); break;
    case 2:
        if (i != WAVE) c->dac = value & 0xf8;
        break;
    case 3: c->freq = (c->freq & 0x700) | value; break;
    case 4:
        c->freq = (c->freq & 0xff) | (value & 7) << 8;
        if (value & 0x80) Trigger(i);
        break;
    }
    if (!c->dac) c->on = false;
}

/* 512 times a second: lengths, the sweep, the envelopes. */
static void Sequencer(void)
{
    sequencer_step = (sequencer_step + 1) & 7;
    if (!(sequencer_step & 1)) {
        for (int i = 0; i < CHANNELS; i++)
            if (ChannelRegs(i)[4] & 0x40 && ch[i].length && !--ch[i].length) ch[i].on = false;
    }
    if ((sequencer_step & 3) == 2 && --sweep_timer <= 0) {
        int every = regs[IO_NR10] >> 4 & 7;
        sweep_timer = every ? every : 8;
        if (sweep_on && every) {
            int freq = SweptFreq();
            if (freq <= 2047 && regs[IO_NR10] & 7) {
                sweep_freq = ch[0].freq = freq;
                SweptFreq();
            }
        }
    }
    if (sequencer_step == 7) {
        for (int i = 0; i < CHANNELS; i++) {
            u8 r = ChannelRegs(i)[2];
            if (i == WAVE || !(r & 7) || --ch[i].envelope_timer > 0) continue;
            ch[i].envelope_timer = r & 7;
            int v = ch[i].volume + (r & 8 ? 1 : -1);
            if (v >= 0 && v <= 15) ch[i].volume = v;
        }
    }
}

static int Level(int i) /* 0 to 15 */
{
    static const u8 duty[4] = {0x01, 0x81, 0x87, 0x7e}; /* first step in the top bit */
    const Channel *c = &ch[i];
    if (!c->on) return 0;
    if (i == WAVE) {
        u8 b = regs[IO_WAVE + (c->step >> 1)], shift = ChannelRegs(i)[2] >> 5 & 3;
        b = c->step & 1 ? b & 15 : b >> 4;
        return shift ? b >> (shift - 1) : 0;
    }
    if (i == NOISE) return c->lfsr & 1 ? 0 : c->volume;
    return duty[ChannelRegs(i)[1] >> 6] >> (7 - c->step) & 1 ? c->volume : 0;
}

static void Step(int i)
{
    Channel *c = &ch[i];
    c->timer += Period(i);
    if (i == NOISE) {
        unsigned bit = (c->lfsr ^ c->lfsr >> 1) & 1;
        c->lfsr = c->lfsr >> 1 | bit << 14;
        if (regs[IO_NR10 + 0x12] & 8) c->lfsr = (c->lfsr & ~0x40u) | bit << 6;
    } else {
        c->step = (c->step + 1) & (i == WAVE ? 31 : 7);
    }
}

/* A channel's average over some clocks. */
static double Run(int i, double clocks)
{
    double sum = 0, left = clocks;
    if (!ch[i].on) return 0;
    while (ch[i].timer <= left) {
        sum += Level(i) * ch[i].timer;
        left -= ch[i].timer;
        ch[i].timer = 0;
        Step(i);
    }
    sum += Level(i) * left;
    ch[i].timer -= left;
    return sum / clocks;
}

float hwVolumes[4] = {1, 1, 1, 1};

void HwSound(float *samples, int count)
{
    enum { CLOCKS_A_FRAME = 70224 };
    double clocks = (double)CLOCKS_A_FRAME / count;
    double keep = pow(0.999958, clocks); /* the output's highpass */
    for (int n = 0; n < count; n++) {
        double side[2] = {0, 0};
        u8 pan = regs[IO_NR51];
        for (int i = 0; i < CHANNELS; i++) {
            if (!ch[i].dac) continue;
            double v = (Run(i, clocks) / 7.5 - 1) * hwVolumes[i];
            if (pan >> i & 0x10) side[0] += v;
            if (pan >> i & 0x01) side[1] += v;
        }
        sequencer_timer -= clocks;
        if (sequencer_timer <= 0) {
            sequencer_timer += SEQUENCER;
            Sequencer();
        }
        u8 volume = regs[IO_NR50];
        side[0] *= ((volume >> 4 & 7) + 1) / 64.0;
        side[1] *= ((volume & 7) + 1) / 64.0;
        for (int s = 0; s < 2; s++) {
            double out = side[s] - held[s];
            held[s] = side[s] - out * keep;
            *samples++ = (float)out;
        }
    }
}

/* ---- All of it, to keep and bring back ---- */

static const struct { void *data; int size; } parts[] = {
    {regs, sizeof regs}, {bg_colors, sizeof bg_colors}, {sprite_colors, sizeof sprite_colors}, {ch, sizeof ch},
    {&sweep_freq, sizeof sweep_freq}, {&sweep_timer, sizeof sweep_timer}, {&sweep_on, sizeof sweep_on},
    {&sequencer_timer, sizeof sequencer_timer}, {&sequencer_step, sizeof sequencer_step},
    {held, sizeof held}
};

int HwStateSize(void)
{
    int size = 0;
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; i++) size += parts[i].size;
    return size;
}

void HwSaveState(u8 *to)
{
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; to += parts[i++].size) memcpy(to, parts[i].data, parts[i].size);
}

void HwLoadState(const u8 *from)
{
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; from += parts[i++].size) memcpy(parts[i].data, from, parts[i].size);
}
