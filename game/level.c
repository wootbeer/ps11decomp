#include "level.h"
#include <string.h>

/* A record of Levels, 20 bytes: banks (a word) and pointers. */
void LoadLevelRecord(u8 level)
{
    InitObjects();
    StopMusic();
    wRowsLeft = 0xffff;
    wMapScrolling = 0xff;

    const u8 *r = Rom(1, ROM_LEVELS + level * 20);
    wScrollY = wScrollX = 0;
    wBombTimer = 0;
    wFlashFrame = 0;
    wBombFlash = 0;
    wStateFunc = 0;
    wMapBank = RomWord(r);
    wMapPtr = RomWord(r + 2) + 0x400; /* the first rows are loaded with the level */
    wScriptBank = RomWord(r + 4);
    wScriptPtr = RomWord(r + 6);
    wScriptDelay = 1;
    wScriptRunning = 1;
    wLevelTilesBank = RomWord(r + 12);
    wLevelTilesPtr = RomWord(r + 14);
    wScrollTimer = 5;
    wLevelPaletteBank = RomWord(r + 16);
    wLevelPalettePtr = RomWord(r + 18);
    wMapColumnDest = 0x9a5f;
    wMapColumnSrc = 0xd6bf;
    memcpy(wSpritePalette + 0x40, Rom(1, ROM_SPRITE_COLORS), 0x40);
    hShipY.hi = 0x64;
    hShipX.hi = 0x30;
}

/* Bosses stand still on the screen, so the map has to. */
void StopMapScroll(void)
{
    if (!wMapScrolling) return;
    wMapScrolling = 0;
    wSavedScrollTimer = wScrollTimer;
    wSavedScrollY = wScrollY;
}

void StartMapScroll(void)
{
    if (wMapScrolling) return;
    wMapScrolling = 0xff;
    wScrollTimer = wSavedScrollTimer;
    wScrollY = wSavedScrollY;
}

/* Water and leaves: four pictures of four tiles in turn. */
static void AnimateTiles(u16 dest)
{
    CopyBlocks(0, dest, Rom(1, ROM_WATER_TILES + (hFrame & 0x30) * 4), 4);
}

static void RunLevelUpdate(void)
{
    switch (wLevelUpdateFunc) {
    case 0x52bc: CopyBlocks(0, 0x91c0, Rom(1, 0x78e0 + (hFrame & 0x30) * 4), 4); break; /* no level has it */
    case 0x52e1: AnimateTiles(0x9100); break; /* Bern Jungle */
    case 0x5305: AnimateTiles(0x9180); break; /* Lewap Forest */
    }
}

/* PAUSE, in sprites with a shadow. */
void PauseGame(void)
{
    memset(wOamA, 0, 0xa0);
    u8 *s = wOamA;
    for (int i = 0; i < 5; i++) {
        for (int shadow = 0; shadow < 2; shadow++) {
            *s++ = 0x44 + shadow;
            *s++ = 0x34 + i * 8 + shadow;
            *s++ = 0xe2 + i * 2;
            *s++ = 9 - shadow;
        }
    }
    do {
        WaitVBlank();
        RunPlayerFunc();
    } while (!(hShipKeysPressed & KEY_START));
}

static void ShowScroll(void)
{
    WriteIo(IO_SCY, wScrollY);
    WriteIo(IO_SCX, wScrollX);
}

/* The next row of the map goes up in eight parts, two tiles for each pixel it moves. */
static void ShowNextTiles(void)
{
    if (!wRowsLeft) return;
    for (int i = 0; i < 2; i++) {
        *Vram(1, wMapColumnDest) = WRAM1(wMapColumnSrc);
        *Vram(0, wMapColumnDest) = WRAM1(wMapColumnSrc - 1);
        wMapColumnSrc -= 2;
        wMapColumnDest--;
    }
}

/* A row of the map into the buffer, every eight pixels. */
static void LoadNextRow(void)
{
    if (wScrollY & 7 || !wRowsLeft) return;
    wRowsLeft--;
    memcpy(wMapBuffer + (u8)(wScrollY + 0x88) / 8 * 0x40, Rom(wMapBank, wMapPtr), 0x20);
    wMapPtr += 0x20;
    /* On to the row above; both the map and the buffer wrap around. */
    wMapColumnDest -= 0x10;
    if (wMapColumnDest >> 8 == 0x97) wMapColumnDest += 0x400;
    wMapColumnSrc -= 0x20;
    if (wMapColumnSrc >> 8 == 0xd1) wMapColumnSrc += 0x800;
}

static void UpdateMap(void)
{
    if (!wMapScrolling) {
        if (!wBombFlash) ShowScroll();
        if (!--wScrollTimer) wScrollTimer = 5;
        return;
    }
    if (!--wScrollTimer) {
        wScrollTimer = 5;
        wScrollY--;
        if (!wBombFlash) ShowScroll();
        ShowNextTiles();
    } else if (wScrollTimer == 1) {
        LoadNextRow();
    }
}

/* Never used: loads the map's rows as it does when it scrolls, but stands still. */
void UpdateMapInPlace(void)
{
    if (!wBombFlash) ShowScroll();
    if (!--wScrollTimer) wScrollTimer = 5;
    else if (wScrollTimer == 1) LoadNextRow();
}

void StartLevel(void)
{
    enum { VOLCANO = 4 };
    wBossIntro = 0;
    wLevelDone = 0;
    wMiniBoss = 0xff;
    ShowScroll();
    WriteIo(IO_WY, wScrollX);
    WriteIo(IO_WX, 0x7f);
    WriteIo(IO_LCDC, 0xe7);
    WriteIo(IO_STAT, 0x40);
    wLevelUpdateFunc = RomWord(Rom(1, ROM_LEVEL_UPDATES + wLevel * 2));
    LoadLevel();
    LoadLevelExtras();
    hShipKeys = hShipKeysPressed = 0;
    HIGH8(0xffb0) = HIGH8(0xffb1) = 0;
    WaitVBlank();
    DrawStatusBar();
    RunLevelUpdate();
    FadeIn();
    WaitVBlank();
    wHeatHaze = wLevel == VOLCANO;
}

/* The ship is lost bit by bit; the next one has half the power. */
static bool ExplodeShip(void)
{
    PlaySfx(SFX_SHIP_EXPLODES);
    wShipExplosion += 3;
    if (wShipExplosion < 0x60) return true;
    if (!wLives) return false;
    wLives--;
    ResetShip();
    wWeapon = (wWeapon & 0xf0) | (wWeapon & 15) >> 1;
    return true;
}

/* What needs the screen's pause comes first: palettes, tiles, the map. */
static void UpdateScreen(void)
{
    if (wBossIntro) {
        UpdateWarp();
        wBossIntro = wWarpStep - 0x90;
    } else if (!wBombFlash || wBombFlash & 1) {
        SetStatForFrame();
    }
    LoadOnePalette();
    if (!wStateFunc) RunLevelUpdate();
    int half = hFrame & 1;
    CopyBlocks(1, 0x8600 + half * 0x100, wBossTiles + half * 0x100, 16);
    if (wBombTimer) DrawBombGfx();
    if (wBombFlash) BombFlash();
    if (wScrollTimer == 2) DrawStatusBar();
}

int PlayLevelFrame(void)
{
    WaitVBlank();
    UpdateScreen();
    UpdateMap();
    UpdateMiniBoss();
    if (wStateFunc) RunState(STATE(wStateBank, wStateFunc));

    if (RunPlayerFunc()) {
        wHeatHaze = 0;
        SetStatForFrame();
        FadeOut();
        return LEVEL_ENDED;
    }
    if (wReloadTimer) wReloadTimer--;
    UpdateBomb();
    UpdateShip();
    if (wLevelDone) {
        wHeatHaze = 0;
        SetStatForFrame();
        return LEVEL_DONE;
    }
    if (hShipKeysPressed & KEY_START) PauseGame();
    if (wScrollTimer == 2) RunLevelScript();
    DrawShip();
    UpdateObjects();
    DrawSprites();

    if (!wArmor && !ExplodeShip()) {
        wHeatHaze = 0;
        SetStatForFrame();
        ShowScroll();
        WriteIo(IO_LCDC, ReadIo(IO_LCDC) & ~0x08);
        FadeOut();
        return LEVEL_LOST;
    }
    return LEVEL_GOES_ON;
}

/* From a level that has started. */
int PlayLevel(void)
{
    int result;
    do {
        LevelFrame(true);
        result = PlayLevelFrame();
    } while (result == LEVEL_GOES_ON);
    LevelFrame(false);
    return result;
}
