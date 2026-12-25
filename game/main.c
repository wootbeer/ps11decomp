#include "level.h"
#include <string.h>

/* At power-on: clears memory, and makes the random numbers' start from what was in it. A, D and
 * E are the registers as the boot ROM leaves them; A tells the Game Boys apart. */
void ClearMemory(u8 a, u8 d, u8 e)
{
    enum { GAME_BOY_COLOR = 0x11 };
    WriteIo(IO_LCDC, 0);
    mem.wram[0][0xa0] = a;
    for (int i = 0x1a0; i < 0x1fa0; i++) {
        u8 *p = &mem.wram[i >> 12][i & 0xfff];
        e += *p;
        *p = 0;
    }
    for (int i = 0; i < 0xa0; i++) {
        d += wOamA[i];
        wOamA[i] = 0;
    }
    for (int i = 0; i < 0x7f; i++) {
        d += mem.hram[i];
        mem.hram[i] = 0;
    }
    hRandom = e;
    HIGH8(0xffa5) = d;
    HIGH8(0xff92) = a == 0xff ? 1 : a;
    HIGH8(0xff96) = 1; /* the RAM bank, which C has no use for */
    hStatJump = 0x00ff;
}

static void ShowStory(u8 first, u8 end)
{
    wStoryPage = first;
    LoadStoryPicture();
    WaitStoryKey();
    while (++wStoryPage != end && !(hKeysPressed & KEY_START)) {
        ShowStoryPage();
        WaitStoryKey();
    }
    CloseStory();
}

static void ShowEnding(void)
{
    wStoryPage = 11;
    LoadStoryPicture();
    WaitStoryKey();
    CloseStory();
    CreditsScreen();
}

/* The levels, until the last one is done (true) or the player gives up. */
static bool PlayGame(bool resume)
{
    enum { FOREST_BASE = 3, LEVELS = 8 };
    if (!resume) NewGame();
    for (;;) {
        if (!resume) {
            if (wLevel == FOREST_BASE) ShowStory(7, 11);
            BriefingScreen();
            LoadLevelRecord(wLevel);
            ResetShip();
            StartLevel();
        }
        resume = false;
        switch (PlayLevel()) {
        case LEVEL_LOST:
            ContinueScreen();
            if (!wContinue) return false;
            NewGame();
            break;
        case LEVEL_DONE:
            if (++wLevel == LEVELS) return true;
            break;
        default:
            return true;
        }
    }
}

static void PlayToTheEnd(bool resume)
{
    if (PlayGame(resume)) ShowEnding();
    RestartGame();
}

static void StartSound(void)
{
    InitSound();
    wSfxBank = 0x10;
    wSfxTable = ROM_SOUND_EFFECTS;
}

/* From after ClearMemory. */
void Main(void)
{
    StartSound();
    hSpriteQueueEnd = hSpriteQueueStart = hSpriteOrder = 0;
    if (hIsColor == 1) {
        ColorOnlyScreen();
        for (;;) WaitFrame();
    }
    PlaySong(0);
    wFadeMusic = 0;
    ShowSunsoftLogo();
    ShowParagonLogo();
    WriteIo(IO_LCDC, 0x81);
    memcpy(wPalette, Rom(1, ROM_BLANK_COLORS), 0x40);
    memcpy(wSpritePalette, Rom(1, ROM_BLANK_COLORS), 0x40);
    wLevel = 0;
    wStartLives = 4;
    TitleScreen();

    if (hKeys & KEY_START && wCheatSelect == 3 && wCheatB == 2) ShowEnding();
    if (!wLevel) ShowStory(0, 7);
    PlayToTheEnd(false);
}

/* Not in the original, which has passwords for it. From after ClearMemory too. */
void PlayFromLevel(u8 level, u8 lives)
{
    StartSound();
    WriteIo(IO_LCDC, 0x81);
    wLevel = level;
    wStartLives = lives;
    wFadeMusic = 0xff;
    PlayToTheEnd(false);
}

/* Not in the original: from memory and hardware as they were at a LevelFrame. */
void ResumeLevel(void) { PlayToTheEnd(true); }
