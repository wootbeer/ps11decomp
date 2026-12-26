#include "level.h"
#include "objects.h"

/* The blast is drawn on the window's map a bit each frame while the bomb falls, from a big
 * picture in the ROM; which part depends on where the ship is. */
enum { FLASH_PALETTES = 3 };

static u8 BlastColumn(u8 x) { return ((s8)(0x2c - x) >> 3) + 0x10; }

/* For the wide picture: a tile of the blast and its attributes, `column` counted from the field's left. */
const u8 *BlastTile(int row, int column)
{
    enum { ROW_TILES = 20 };
    column += BlastColumn(wBombX);
    if (column < 0 || column >= ROW_TILES) column = 0; /* an empty one */
    return Rom(1, ROM_BLAST_MAP + (row * ROW_TILES + column) * 2);
}

void DropBomb(void)
{
    if (wBombFlash || wBombTimer || !wBombs) return;
    wBombs--;
    wFlashFrame = 0;
    PlaySfx(SFX_BOMB_DROPPED);
    wBombTimer = 0x28;
    wBombX = hShipX.hi;
    wBombGfxSrc = ROM_BLAST_MAP + BlastColumn(wBombX) * 2;
    wBombGfxDest = 0x9c10;
    wBombY = hShipY.hi - 0x20;
    wBombFlashScrollY = 0x60 - wBombY;
}

void UpdateBomb(void)
{
    if (wBombFlash && wScrollTimer == 1) { /* the blast stays on the map */
        wBombFlashScrollY--;
        wBombY++;
    }
    if (!wBombTimer) return;
    if (!--wBombTimer) {
        wBombFlash = 0x80;
        PlaySfx(SFX_BOMB_GOES_OFF);
        return;
    }
    QueueSpriteOf(SPRITE_OF_BOMB, (Big){wBombY + (wBombTimer >> 1), 0}, (Big){wBombX, 0}, SPRITE_BOMB + (wBombTimer >> 4), 0);

    if (wBombTimer & 1) return;
    wBombGfxSrc += 0x10;
    if (wBombTimer & 2) {
        wBombGfxDest += 8;
    } else {
        wBombGfxDest += 0x18;
        wBombGfxSrc += 8;
    }
}

/* Eight tiles of the blast, or their attributes the next time. */
void DrawBombGfx(void)
{
    u8 bank = wBombTimer & 1;
    const u8 *src = Rom(1, wBombGfxSrc + bank);
    for (int i = 0; i < 8; i++) mem.vram[bank][wBombGfxDest - 0x8000 + i] = src[i * 2];
}

/* One frame the blast with its own colors, one frame the level. */
void BombFlash(void)
{
    const u8 *colors;
    wBombFlash--;
    if (wBombFlash & 1) {
        WriteIo(IO_SCX, 0x80 + (wBombFlash >> 2 & 1));
        WriteIo(IO_SCY, (wBombFlash & 2) + wBombFlashScrollY);
        WriteIo(IO_LCDC, ReadIo(IO_LCDC) | 0x08);
        u8 frame = wFlashFrame + 1;
        if (frame != 15) wFlashFrame = frame;
        colors = Rom(1, ROM_BLAST_COLORS + frame / 2 * FLASH_PALETTES * 8);
    } else {
        WriteIo(IO_SCY, wScrollY);
        WriteIo(IO_SCX, wScrollX);
        WriteIo(IO_LCDC, ReadIo(IO_LCDC) & ~0x08);
        colors = wPalette;
    }
    WriteIo(IO_BGPI, 0x80);
    for (int i = 0; i < FLASH_PALETTES * 8; i++) WriteIo(IO_BGPD, colors[i]);
}
