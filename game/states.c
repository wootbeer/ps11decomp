#include "level.h"
#include <string.h>

/* What each needs to remember. */
#define wTimer (wStateVars[0])
#define wWarpRunStep (wStateVars[1])
/* Where a beaten boss blows up; its fight's last frame sets this. */
#define wBlastWidth (wStateVars[1])
#define wBlastHeight (wStateVars[2])
#define wBlastX (wStateVars[3])
#define wBlastY (wStateVars[4])

enum { BLANK_TILE = 0xdb, BLANK_ATTRS = 0x0f };

void SetState(uint32_t state)
{
    wStateFunc = state;
    wStateBank = state >> 16;
}

void ClearStateVars(void) { memset(wStateVars, 0, 0x100); }

/* The ship flies by itself to the bottom of the screen; nothing can hit it. */
static void FlyToMiddle(u8 frames)
{
    wAutopilot = wShipBlink = frames;
    wAutopilotX = 0x6c;
    wAutopilotY = 0xaa;
}

static void ClearMap(u8 bank)
{
    if (!bank) StopMapScroll();
    memset(wScreenBuffer, bank ? BLANK_ATTRS : BLANK_TILE, 0x404); /* four too many */
}

/* ---- Before the boss: the lines of the screen tear apart ---- */

/* The table has the scroll of each second line, for each two frames; the STAT interrupt goes
 * along it, from the line that LYC is set to. */
static void StartWarp(void)
{
    enum { STAT_WARP = 0x15ee };
    wAutopilot = 0x90;
    wWarpLinePtr = ROM_WARP_LINES;
    wWarpStep = 0;
    hStatJump = STAT_WARP;
    WriteIo(IO_LYC, 0);
}

void UpdateWarp(void)
{
    enum { STAT_WARP_END = 0x161d, WARP_STEPS = 0x90, WARP_LINES = 72 };
    if (wWarpStep == WARP_STEPS) return;
    wWarpStep++;
    WriteIo(IO_LYC, 0);
    wWarpLinePtr = ROM_WARP_LINES + wWarpStep / 2 * WARP_LINES * 2;
    if (wWarpStep == WARP_STEPS) hStatJump = STAT_WARP_END;
}

static void State_BossWarp(void)
{
    ClearStateVars();
    SetState(STATE_BOSS_WARP_RUN);
}

static void State_BossWarpRun(void)
{
    if (wTimer--) return;
    u8 step = wWarpRunStep++;
    wTimer = 0;
    switch (step) {
    case 0:
        wTimer = 0xa8;
        FlyToMiddle(0xb2);
        break;
    case 1:
        wTimer = 0x8c;
        wBossIntro = 1;
        StartWarp();
        wHeatHaze = 0;
        break;
    case 2:
        ClearMap(0);
        ShowBuffer(0);
        break;
    case 3:
        ClearMap(1);
        ShowBuffer(1);
        break;
    case 4:
        wPaletteToLoad = 0;
        memset(wPalette, 0, 7 * 8);
        break;
    default: /* the palettes, now black, one a frame */
        if (step <= 10) {
            wPaletteToLoad = step - 4;
            break;
        }
        wTimer = 0xff;
        wScrollY = 0;
        wScrollX = 0x80;
        SetState(STATE_NOTHING);
        wScriptRunning = 1;
        break;
    }
}

/* ---- After it ---- */

static void State_BossBeaten(void)
{
    wTimer = 0;
    FlyToMiddle(0xd0);
    PlaySfx(SFX_BOSS_EXPLODES);
    SetState(STATE_BOSS_EXPLODES);
}

static void State_BossExplodes(void)
{
    wTimer++;
    if (wTimer < 0x94 && !(wTimer & 3)) {
        u8 x = wBlastX + 0x28, y = wBlastY + 0x28;
        if (wBlastWidth) x += ReadIo(IO_DIV) % wBlastWidth;
        if (wBlastHeight) {
            hRandom = (u8)(hRandom >> 1 | hRandom << 7) + 1;
            y += hRandom % wBlastHeight;
        }
        SpawnExplosion(x, y, 0, 0);
    }
    if (wTimer == 0xa8) SetState(STATE_BOSS_FADE_OUT);
}

static void State_BossFadeOut(void)
{
    wPaletteToLoad = 0xff;
    FadeToWhite();
    StopMusic();
    for (int bank = 0; bank < 2; bank++) {
        ClearMap(bank);
        WaitVBlank();
        CopyBlocks(bank, 0x9800, wScreenBuffer, 64);
    }
    SetState(STATE_RESTORE_MAP);
}

static void State_RestoreMap(void)
{
    for (int bank = 1; bank >= 0; bank--) {
        /* One too many; the last one comes from the buffer itself. */
        for (int i = 0; i < 0x401; i++) wScreenBuffer[i] = wMapBuffer[i * 2 + bank];
        ShowBuffer(bank);
    }
    memset(wPalette, 0xff, 0x100);
    LoadLevelTiles();
    StartMapScroll();
    SetState(STATE_WAIT_FOR_SCROLL);
}

static void State_WaitForScroll(void)
{
    wScrollX = 0;
    if (wScrollTimer == 1) SetState(STATE_FADE_TO_NEXT_LEVEL);
}

static void State_FadeToNextLevel(void)
{
    wScriptRunning = 1;
    memset(wPalette, 0xff, 0x80);
    FadeOut();
    SetState(STATE_NOTHING);
}

bool RunState(uint32_t state)
{
    switch (state) {
    case STATE_NOTHING: return true;
    case STATE(1, 0x5cdf): State_BossWarp(); return true;
    case STATE_BOSS_WARP_RUN: State_BossWarpRun(); return true;
    case STATE(1, 0x5e3b): State_BossBeaten(); return true;
    case STATE_BOSS_EXPLODES: State_BossExplodes(); return true;
    case STATE_BOSS_FADE_OUT: State_BossFadeOut(); return true;
    case STATE_RESTORE_MAP: State_RestoreMap(); return true;
    case STATE_WAIT_FOR_SCROLL: State_WaitForScroll(); return true;
    case STATE_FADE_TO_NEXT_LEVEL: State_FadeToNextLevel(); return true;
    }
    return RunBossState(state);
}
