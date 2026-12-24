/* The story: a picture, and pages of map, palettes and sprites over it. Pages 0 to 6 are the
 * beginning, 7 to 10 the base in the forest, 11 the ending. */
#include "level.h"
#include <string.h>

enum { STORY_BANK = 0x1a, STORY_PAGES = 0x6387, ENDING = 11 };
enum { STORY_MAP, STORY_TILES, STORY_COLORS, STORY_SPRITES };

static u16 StoryPointer(int which) { return RomWord(Rom(STORY_BANK, STORY_PAGES + wStoryPage * 8 + which * 2)); }

static void ClearSprites(void) { memset(wOamA, 0, 0xa0); }

/* Y, X, tile, attributes of each, up to a Y of 0. */
static void DrawStorySprites(void)
{
    ClearSprites();
    const u8 *p = Rom(STORY_BANK, StoryPointer(STORY_SPRITES));
    for (u8 *to = wOamA; *p; p += 4, to += 4) memcpy(to, p, 4);
}

static void CopyRows(u8 bank, int first, const u8 *map)
{
    for (int row = first; row < first + 9; row++) memcpy(Vram(bank, 0x9800 + row * 32), map + row * 20, 20);
}

void ShowStoryPage(void)
{
    enum { MAP_SIZE = 18 * 20 };
    WaitVBlank();
    const u8 *map = Rom(STORY_BANK, StoryPointer(STORY_MAP));
    CopyRows(0, 0, map);
    WaitVBlank();
    CopyRows(0, 9, map);
    WaitVBlank();
    CopyRows(1, 0, map + MAP_SIZE);
    DrawStorySprites();
    WaitVBlank();
    CopyRows(1, 9, map + MAP_SIZE);
}

void LoadStoryPicture(void)
{
    PlaySong(9);
    WriteIo(IO_SCX, 0);
    WriteIo(IO_SCY, 0);
    ClearSprites();
    const u8 *tiles = Rom(wStoryPage == ENDING ? 8 : 7, StoryPointer(STORY_TILES));
    tiles = CopyBlocksInFrames(0, 0x8000, tiles, 4);
    CopyBlocksInFrames(1, 0x8000, tiles, 4);
    memcpy(wPalette, Rom(STORY_BANK, StoryPointer(STORY_COLORS)), 0x80);
    ShowStoryPage();
    WriteIo(IO_LCDC, 0x97);
    FadeIn();
}

/* Five seconds at most. */
void WaitStoryKey(void)
{
    for (int i = 0; i < 300; i++) {
        WaitVBlank();
        ReadKeys();
        if (hKeysPressed & (KEY_A | KEY_B | KEY_START)) return;
    }
}

void CloseStory(void)
{
    FadeOut();
    WriteIo(IO_LCDC, 0x81);
}
