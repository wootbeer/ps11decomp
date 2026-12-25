/* The logos, the mission's number, continue, the credits. */
#include "level.h"
#include <string.h>

enum { SCREEN_WIDTH = 20, MAP_WIDTH = 32 };

static void WaitFrames(int n) { while (n--) WaitVBlank(); }

/* ---- On the first Game Boy ---- */

/* That the game is only for the Game Boy Color. The screen is off. */
void ColorOnlyScreen(void)
{
    enum { BANK = 0x0b, TILES = 0x7900, MAP = 0x7d00 };
    /* It copies more than there is, past the end of the ROM into video RAM: what it has just put there. */
    for (int i = 0; i < 0x1000; i++) mem.vram[0][i] = TILES + i < 0x8000 ? *Rom(BANK, TILES + i) : mem.vram[0][TILES + i - 0x8000];
    for (int i = 0; i < 0x400; i++) mem.vram[0][0x1800 + i] = MAP + i < 0x8000 ? *Rom(BANK, MAP + i) : mem.vram[0][MAP + i - 0x8000];
    WriteIo(IO_BGP, 0xe4);
    WriteIo(IO_OBP0, 0xe4);
    WriteIo(IO_OBP1, 0xe4);
    WriteIo(IO_LCDC, 0x91);
}

/* ---- Logos ---- */

/* A picture's map: tile, attributes, 19 rows. */
static void ShowLogoMap(const u8 *p, bool rowAFrame)
{
    for (int row = 0; row < 19; row++) {
        if (rowAFrame) WaitVBlank();
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            u16 at = 0x9800 + row * MAP_WIDTH + x;
            *Vram(0, at) = *p++;
            *Vram(1, at) = *p++;
        }
    }
}

static void ShowLogo(const u8 *colors, u8 scrollY, u8 windowX)
{
    WriteIo(IO_WY, 0xc8);
    WriteIo(IO_SCX, 0);
    WriteIo(IO_SCY, scrollY);
    WriteIo(IO_WX, windowX);
    WriteIo(IO_LCDC, 0x91);
    memcpy(wPalette, colors, 0x40);
    memcpy(wSpritePalette, colors, 0x40);
    FadeIn();
    WaitFrames(60);
    FadeOut();
}

/* The screen is still off. */
void ShowSunsoftLogo(void)
{
    WriteIo(IO_BGPI, 0x80);
    WriteIo(IO_OBPI, 0x80);
    for (int i = 0; i < 0x40; i++) {
        WriteIo(IO_BGPD, 0);
        WriteIo(IO_OBPD, 0);
    }
    memset(Vram(0, 0x9800), 0, 0x400);
    memset(Vram(1, 0x9800), 2, 0x400);
    ShowLogoMap(Rom(0, ROM_SUNSOFT_MAP), false);
    memcpy(Vram(0, 0x8000), Rom(0, ROM_SUNSOFT_TILES), 0x1000); /* more than there are: the rest is code */
    ShowLogo(Rom(0, ROM_SUNSOFT_COLORS), 8, 8);
}

void ShowParagonLogo(void)
{
    ShowLogoMap(Rom(0, ROM_PARAGON_MAP), true);
    CopyBlocksInFrames(0, 0x8000, Rom(3, ROM_PARAGON_TILES), 4);
    ShowLogo(Rom(0, ROM_PARAGON_COLORS), 0, 0);
}

/* ---- Before a level: MISSION and its number ---- */

static void LoadFont(void)
{
    const u8 *p = CopyBlocksInFrames(0, 0x9000, Rom(5, ROM_FONT_TILES), 2);
    CopyBlocksInFrames(0, 0x8800, p, 2);
}

/* Seven rows in the middle of an empty screen. */
static const u8 *ShowBriefingMap(u8 bank, u8 blank, const u8 *p)
{
    memset(wScreenBuffer, blank, 0x401);
    for (int row = 0; row < 7; row++, p += SCREEN_WIDTH)
        memcpy(wScreenBuffer + 0xa0 + row * MAP_WIDTH, p, SCREEN_WIDTH);
    ShowBuffer(bank);
    return p;
}

/* It is drawn from the top like a blind, then goes the same way. No sound runs meanwhile. */
void BriefingScreen(void)
{
    enum { FIRST_LINE = 0x28, LAST_LINE = 0x74, STAT_STRETCH = 0x15c9, STAT_SQUASH = 0x15d6, STAT_DONE = 0x15d5 };
    LoadFont();
    const u8 *p = Rom(0x0e, RomWord(Rom(0x0e, ROM_BRIEFINGS + wLevel * 2)));
    p = ShowBriefingMap(0, 0x60, p);
    ShowBriefingMap(1, 0, p);

    wBriefingLine = FIRST_LINE;
    WaitVBlank();
    WriteIo(IO_LYC, 0);
    WriteIo(IO_SCY, 0);
    WriteIo(IO_SCX, 0);
    hStatJump = STAT_STRETCH;
    WriteIo(IO_STAT, ReadIo(IO_STAT) | 0x40);
    WriteIo(IO_LCDC, 0x81);
    WriteIo(IO_BGPI, 0x80);
    const u8 *colors = Rom(0x0e, ROM_BRIEFING_COLORS);
    for (int i = 0; i < 0x40; i++) WriteIo(IO_BGPD, colors[i]);

    wBriefingTimer = 2;
    do {
        WaitFrame();
        WriteIo(IO_SCY, 0);
        WriteIo(IO_LYC, wBriefingLine);
        if (--wBriefingTimer) continue;
        wBriefingTimer = 2;
        WriteIo(IO_LYC, ++wBriefingLine);
    } while (wBriefingLine != LAST_LINE);

    hStatJump = STAT_SQUASH;
    wBriefingLine = FIRST_LINE;
    WriteIo(IO_SCY, wBriefingLine + 1);
    do {
        WaitFrame();
        WriteIo(IO_LYC, 0);
        WriteIo(IO_SCY, wBriefingLine + 1);
        if (--wBriefingTimer) continue;
        wBriefingTimer = 2;
        wBriefingLine++;
        WriteIo(IO_SCY, wBriefingLine + 1);
    } while (wBriefingLine != LAST_LINE);

    WriteIo(IO_BGPI, 0x80);
    for (int i = 0; i < 0x40; i++) WriteIo(IO_BGPD, 0);
    hStatJump = STAT_DONE;
}

/* ---- Continue? YES NO, and the level's password ---- */

static void HighlightAnswer(void)
{
    static const u8 attrs[2][8] = {{2, 2, 2, 2, 0x24, 0, 0, 0}, {0, 0, 0, 0, 4, 2, 2, 2}};
    memcpy(Vram(1, 0x9a06), attrs[wContinue != 0], 8);
}

void ContinueScreen(void)
{
    enum { DIGITS = 0x20, OUTSIDE = 0x8b };
    PlaySong(0);
    CopyBlocksInFrames(0, 0x8800, Rom(2, ROM_CONTINUE_TILES), 4);
    const u8 *p = Rom(2, ROM_CONTINUE_MAP);
    WaitVBlank();
    for (int row = 0; row < 18; row++) {
        WaitVBlank();
        for (int x = 0; x < MAP_WIDTH; x++) {
            u16 at = 0x9800 + row * MAP_WIDTH + x;
            bool inside = x < SCREEN_WIDTH;
            *Vram(0, at) = inside ? *p++ ^ 0x80 : OUTSIDE;
            *Vram(1, at) = inside ? *p++ : 0;
        }
    }
    memcpy(wPalette, Rom(2, ROM_CONTINUE_COLORS), 0x40);
    WaitVBlank();
    WriteIo(IO_SCY, 0);
    WriteIo(IO_SCX, 0xfc);
    WriteIo(IO_WY, 0);
    WriteIo(IO_WX, 0xa9);
    WriteIo(IO_LCDC, 0x81);
    wContinue = 1;
    WaitVBlank();
    HighlightAnswer();

    const u8 *password = PASSWORDS + wLevel * 2;
    u8 *digits = Vram(0, 0x998d);
    digits[0] = DIGITS + (password[1] >> 4);
    digits[1] = DIGITS + (password[1] & 15);
    digits[2] = DIGITS + (password[0] >> 4);
    digits[3] = DIGITS + (password[0] & 15);
    FadeIn();

    do {
        WaitVBlank();
        HighlightAnswer();
        ReadKeys();
        if (hKeysPressed & KEY_LEFT) wContinue = 1;
        if (hKeysPressed & KEY_RIGHT) wContinue = 0;
    } while (!(hKeysPressed & (KEY_A | KEY_B | KEY_SELECT | KEY_START)));
    PlaySfx(SFX_CONTINUE);
    FadeOut();
}

/* ---- Credits ---- */

/* Digits are two tiles high. */
static void ShowFinalScore(void)
{
    const u8 digits[4] = {wScoreHigh >> 4, wScoreHigh & 15, wScoreLow >> 4, wScoreLow & 15};
    for (int i = 0; i < 4; i++) {
        *Vram(0, 0x9a9b + i) = digits[i] * 2;
        *Vram(0, 0x9abb + i) = digits[i] * 2 + 1;
    }
}

/* They scroll up, then the score stays until the game is started over. */
void CreditsScreen(void)
{
    PlaySong(9);
    LoadFont();
    CopyBlocksInFrames(0, 0x9800, Rom(5, ROM_CREDITS_FIRST_MAP), 1);
    CopyBlocksInFrames(1, 0x9800, Rom(5, ROM_CREDITS_FIRST_ATTRS), 1);
    wCreditsScroll = 0;
    wCreditsTilesPtr = ROM_CREDITS_MAP;
    wCreditsAttrsPtr = ROM_CREDITS_ATTRS;
    wCreditsDest = 0x1800;
    wCreditsLinesLeft = 169;
    WriteIo(IO_SCX, 0x60);
    WaitVBlank();
    WriteIo(IO_BGPI, 0x80);
    memcpy(wPalette, Rom(0x1d, ROM_CREDITS_COLORS), 0x10);
    wCreditsTimer = 0x40;
    FadeIn();

    for (;;) {
        WaitVBlank();
        if (!wCreditsLinesLeft || --wCreditsTimer) continue;
        wCreditsTimer = 4;
        WriteIo(IO_SCY, ++wCreditsScroll);
        if (wCreditsScroll & 7) continue;
        CopyBlocks(0, 0x8000 + wCreditsDest, Rom(5, wCreditsTilesPtr), 2);
        CopyBlocks(1, 0x8000 + wCreditsDest, Rom(5, wCreditsAttrsPtr), 2);
        if (!--wCreditsLinesLeft) ShowFinalScore();
        wCreditsDest = 0x1800 | ((wCreditsDest + MAP_WIDTH) & 0x3ff);
        wCreditsTilesPtr += MAP_WIDTH;
        wCreditsAttrsPtr += MAP_WIDTH;
    }
}
