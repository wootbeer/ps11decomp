#include "level.h"
#include <string.h>

enum { BLANK_TILE = 0xdb, BLANK_ATTRS = 0x0f, BUFFER_ROWS = 32, ROW_TILES = 32, MAP_TILES = 16 };

/* The tiles of the level: two sets in video bank 0, one in bank 1. */
void LoadLevelTiles(void)
{
    const u8 *p = Rom(wLevelTilesBank, wLevelTilesPtr);
    p = CopyBlocksInFrames(0, 0x9000, p, 2);
    p = CopyBlocksInFrames(0, 0x8800, p, 2);
    CopyBlocksInFrames(1, 0x9000, p, 2);
}

/* Some levels have more tiles: a count, where, the video bank, and the tiles, two a frame. */
void LoadLevelExtras(void)
{
    const u8 *p = Rom(1, RomWord(Rom(1, ROM_LEVEL_EXTRA_TILES + wLevel * 2)));
    while (*p) {
        int pairs = (p[0] + 1) / 2;
        u16 dest = 0x8000 + p[1] * 16;
        u8 bank = p[2];
        p += 3;
        for (; pairs; pairs--) {
            WaitVBlank();
            memcpy(Vram(bank, dest), p, 32);
            dest += 32;
            p += 32;
        }
    }
}

/* Puts rows of the buffer on a map, a row a frame. */
static void ShowRows(u16 dest, const u8 *tiles, int width)
{
    for (int row = 0; row < BUFFER_ROWS; row++) {
        WaitVBlank();
        for (int x = 0; x < width; x++) {
            *Vram(0, dest + x) = tiles[x * 2];
            *Vram(1, dest + x) = tiles[x * 2 + 1];
        }
        dest += ROW_TILES;
        tiles += ROW_TILES * 2;
    }
}

/* The status bar: 5 tiles a row, on the window's map. */
static void DrawStatusBarFrame(void)
{
    enum { ROWS = 18, WIDTH = 5 };
    const u8 *p = Rom(1, ROM_STATUS_BAR_MAP);
    for (int row = 0; row < ROWS; row++, p += WIDTH * 2) memcpy(wMapBuffer + row * ROW_TILES * 2, p, WIDTH * 2);
    WaitVBlank();
    ShowRows(0x9c00, wMapBuffer, ROW_TILES);
}

/* The rows of the map that show at the start, into the left half of the buffer. */
static void LoadFirstRows(void)
{
    u16 map = wMapPtr - 0x400;
    u8 y = wScrollY;
    do {
        memcpy(wMapBuffer + (u8)(y + 0x88) / 8 * ROW_TILES * 2, Rom(wMapBank, map), MAP_TILES * 2);
        map += MAP_TILES * 2;
        y -= 8;
    } while (y != wScrollY);
}

void LoadLevel(void)
{
    memset(wOamA, 0, 0xa0);
    memcpy(wSpritePalette, Rom(wLevelPaletteBank, wLevelPalettePtr), 0x40);
    WaitVBlank();
    memcpy(wPalette, wSpritePalette, 0x80);

    DrawStatusBarFrame();
    LoadFirstRows();
    for (int row = 0; row < BUFFER_ROWS; row++) {
        for (int x = MAP_TILES; x < ROW_TILES; x++) {
            wMapBuffer[(row * ROW_TILES + x) * 2] = BLANK_TILE;
            wMapBuffer[(row * ROW_TILES + x) * 2 + 1] = BLANK_ATTRS;
        }
    }
    WaitVBlank();
    ShowRows(0x9800, wMapBuffer, ROW_TILES);
    WaitVBlank();
    ShowRows(0x9c10, wMapBuffer + MAP_TILES * 2, MAP_TILES); /* room for the bomb's blast */

    LoadLevelTiles();

    /* The sprites' tiles. */
    WaitVBlank();
    WaitVBlank();
    CopyBlocks(1, 0x8800, Rom(1, ROM_STATUS_BAR_TILES), 0x19);
    WaitVBlank();
    WaitVBlank();
    CopyBlocks(1, 0x8990, Rom(1, ROM_MORE_SPRITE_TILES), 0x67);
    const u8 *p = CopyBlocksInFrames(0, 0x8000, Rom(1, ROM_SPRITE_TILES), 2);
    WaitVBlank();
    CopyBlocksInFrames(1, 0x8000, p, 2);
}
