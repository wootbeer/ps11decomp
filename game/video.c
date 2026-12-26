#include "level.h"
#include <string.h>

void WaitVBlank(void)
{
    enum { ALL_BUTTONS = 0xf0 };
    UpdateSound();
    if ((hKeys & ALL_BUTTONS) == ALL_BUTTONS) RestartGame();
    WaitFrame();
}

u8 *Vram(u8 bank, u16 addr) { return &mem.vram[bank][addr - 0x8000]; }

/* The original has the hardware copy these. */
void CopyBlocks(u8 bank, u16 dest, const u8 *src, int blocks)
{
    memcpy(Vram(bank, dest), src, blocks * 16);
}

/* 64 blocks a frame; gives back what comes after them. */
const u8 *CopyBlocksInFrames(u8 bank, u16 dest, const u8 *src, int frames)
{
    for (; frames; frames--) {
        WaitVBlank();
        CopyBlocks(bank, dest, src, 64);
        dest += 0x400;
        src += 0x400;
    }
    return src;
}

/* The screen buffer to the map: tiles in bank 0, attributes in bank 1. */
void ShowBuffer(u8 bank)
{
    WaitVBlank();
    UpdateWarp();
    CopyBlocks(bank, 0x9800, wScreenBuffer, 64);
}

/* The colors of one palette, in the frame after something changed them. */
void LoadOnePalette(void)
{
    u8 n = wPaletteToLoad;
    if (n == 0xff) return;
    bool sprites = n >= 8;
    if (sprites) n -= 8;
    WriteIo(sprites ? IO_OBPI : IO_BGPI, 0x80 | n * 8);
    /* For sprites this was meant to be + 0x80; nothing loads one this way. */
    const u8 *colors = wPalette + (n & 15) * 8 + (sprites ? 8 : 0);
    for (int i = 0; i < 8; i++) WriteIo(sprites ? IO_OBPD : IO_BGPD, colors[i]);
}

void WritePalettes(const u8 *colors)
{
    WriteIo(IO_BGPI, 0x80);
    WriteIo(IO_OBPI, 0x80);
    for (int i = 0; i < 0x40; i++) WriteIo(IO_BGPD, colors[i]);
    for (int i = 0; i < 0x40; i++) WriteIo(IO_OBPD, colors[0x40 + i]);
}

/* Level 0 is black (or white), 31 the palette as it is. The table has the 32 shades of each level. */
static void FadePalettes(u8 level, bool white)
{
    const u8 *shades = Rom(4, ROM_FADE_SHADES + level * 32);
    for (int i = 0; i < 0x80; i += 2) {
        u16 color = wPalette[i] | wPalette[i + 1] << 8, faded = 0;
        for (int shift = 0; shift < 15; shift += 5) {
            u8 c = color >> shift & 31;
            c = white ? 31 - shades[31 - c] : shades[c];
            faded |= c << shift;
        }
        wFadedPalette[i] = faded;
        wFadedPalette[i + 1] = faded >> 8;
    }
}

static void Fade(int level, int end, int step, bool white)
{
    for (; level != end; level += step) {
        FadePalettes(level, white);
        WaitVBlank();
        WaitVBlank();
        WritePalettes(wFadedPalette);
        if (!white && wFadeMusic) WriteIo(IO_NR50, (level >> 2) * 0x11);
    }
}

void FadeIn(void) { Fade(0, 32, 1, false); }
void FadeOut(void) { Fade(31, -1, -1, false); }
void FadeFromWhite(void) { Fade(0, 32, 1, true); } /* never used */
void FadeToWhite(void) { Fade(31, -1, -1, true); }

/* What the lines of the screen do this frame: nothing, or the volcano's heat. */
void SetStatForFrame(void)
{
    enum { STAT_NOTHING = 0x1423 };
    if (wHeatHaze != 1) {
        hStatJump = STAT_NOTHING;
        return;
    }
    WriteIo(IO_LYC, 0);
    hHazeScrollY = wScrollY;
    HeatHaze(0);
}

/* ---- Sprites ---- */

enum { OAM_SIZE = 0xa0 };

/* How a sprite is made of tiles: their number, then Y, X, tile, attributes of each. */
static const u8 *SpriteDef(u8 sprite) { return At(4, RomWord(Rom(4, ROM_SPRITES + sprite * 2))); }

static u8 *PutSprite(u8 *oam, const u8 *queued, const u8 *def)
{
    u8 count = *def++;
    do {
        *oam++ = queued[0] - 0x28 + *def++;
        *oam++ = queued[1] - 0x28 + *def++;
        *oam++ = *def++;
        *oam++ = *def++ | queued[3];
    } while (--count);
    return oam;
}

struct MoreSprites moreSprites;

static void ListAllSprites(u8 end)
{
    moreSprites.count = moreSprites.groups = 0;
    for (u8 at = 0; at != end; at += 4) {
        const u8 *def = SpriteDef(wSpriteQueue[at + 2]);
        if (moreSprites.count + def[0] > MORE_SPRITES) break;
        const u8 *queued = wSpriteQueue + at;
        const struct SpriteOwner *owner = &moreSprites.owners[at / 4];
        moreSprites.group[moreSprites.groups++] = (struct SpriteGroup){
            .who = owner->who, .y = queued[0] - 0x28, .x = queued[1] - 0x28, .y_part = owner->y_part, .x_part = owner->x_part,
            .first = moreSprites.count, .count = def[0]
        };
        for (int i = *def++; i; i--, def += 4)
            moreSprites.sprites[moreSprites.count++] = (struct Sprite){
                .x = queued[1] - 0x28 + (signed char)def[1], .y = queued[0] - 0x28 + def[0], .tile = def[2],
                .attrs = def[3] | queued[3]
            };
    }
}

/* Turns the queue into hardware sprites. When they don't all fit, the next frame starts with the
 * ones that were left; one frame fills from the front and the next from the back. When they do
 * fit, the queue goes around again until the hardware's 40 are full. */
void DrawSprites(void)
{
    for (int i = 0; i < OAM_SIZE; i += 4) wOamA[i] = 0;

    bool backward = hSpriteOrder;
    hSpriteOrder = !backward;
    u8 end = hSpriteQueueEnd;
    if (moreSprites.on) ListAllSprites(end);
    if (hSpriteQueueStart >= end) {
        if (!end) return;
        hSpriteQueueStart = 0;
    }

    u8 at = hSpriteQueueStart;
    int used = backward ? OAM_SIZE : 0;
    for (;;) {
        const u8 *queued = wSpriteQueue + at;
        const u8 *def = SpriteDef(queued[2]);
        if (backward) {
            at += 4;
            used -= def[0] * 4;
            if (used < 0) break;
            PutSprite(wOamA + used, queued, def);
        } else {
            /* A count of tiles against a count of bytes: a big one can run over the end. */
            if (used + def[0] >= OAM_SIZE) break;
            used = PutSprite(wOamA + used, queued, def) - wOamA;
            at += 4;
            if (used >= OAM_SIZE) break;
        }
        if (at == end) at = 0;
    }
    hSpriteQueueStart = backward ? at : end;
    hSpriteQueueEnd = 0;

    /* None over the status bar. */
    for (int i = 0; i < OAM_SIZE; i += 4)
        if (wOamA[i + 1] > 0x80) wOamA[i] = 0;
    if (moreSprites.on) memcpy(moreSprites.oam, wOamA, OAM_SIZE);
}
