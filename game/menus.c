/* The title, the options, the password. */
#include "level.h"
#include "objects.h"
#include <string.h>

/* wMenuItem, and what DrawMenu shows: a picture of the lower half of the screen for each. */
enum {
    ITEM_NEW_GAME, ITEM_PASSWORD, ITEM_OPTIONS,
    ITEM_SONG, ITEM_LIVES, ITEM_EXIT,
    MENU_PASSWORD
};
enum { TITLE_BANK = 6, LAST_SONG = 0x11 };

static bool Pressed(u8 keys) { return hKeysPressed & keys; }

/* The title's map with the menu's four rows in it, then the same for the attributes. */
static void LoadMenuMap(u16 title, u16 menus, u8 menu)
{
    enum { ROWS_AT = 0x160, SIZE = 5 * 32 };
    memcpy(wScreenBuffer, Rom(TITLE_BANK, title), 0x240);
    memcpy(wScreenBuffer + ROWS_AT, Rom(TITLE_BANK, menus + menu * SIZE), SIZE);
}

void DrawMenu(u8 menu)
{
    enum { DIGITS = 0x7a };
    LoadMenuMap(ROM_TITLE_ATTRS, ROM_MENU_ATTRS, menu);
    static u8 attrs[0x400];
    if (fixes.menuFlash) {
        memcpy(attrs, wScreenBuffer, sizeof attrs);
        WaitVBlank();
        UpdateWarp();
    } else {
        ShowBuffer(1); /* the colors, a frame before the letters: they flash */
    }
    LoadMenuMap(ROM_TITLE_MAP, ROM_MENU_MAPS, menu);
    if (menu >= ITEM_SONG && menu != MENU_PASSWORD) {
        wScreenBuffer[0x1ad] = DIGITS + wStartLives;
        wScreenBuffer[0x18f] = DIGITS + (wSongChoice >> 4);
        wScreenBuffer[0x190] = DIGITS + (wSongChoice & 15);
    }
    ShowBuffer(0);
    if (fixes.menuFlash) CopyBlocks(1, 0x9800, attrs, 64);
}

static void ChooseItem(u8 item)
{
    wMenuItem = item;
    DrawMenu(item);
}

/* ---- Password ---- */

#define wCursor RAM8(0xc51f)
#define wCursorFrame RAM8(0xc520)
#define wDigits (&RAM8(0xc521))

/* Sets the level if it is one. */
static bool CheckPassword(void)
{
    u8 first = wDigits[0] << 4 | wDigits[1], second = wDigits[2] << 4 | wDigits[3];
    for (int level = 0; level < 8; level++) {
        const u8 *password = PASSWORDS + level * 2;
        if (password[0] != second || password[1] != first) continue;
        wLevel = level;
        PlaySfx(SFX_CHOOSE);
        return true;
    }
    PlaySfx(SFX_WRONG);
    return false;
}

static void DrawCursor(void)
{
    const u8 *place = Rom(TITLE_BANK, ROM_PASSWORD_CURSOR_PLACES + wCursor * 2);
    u8 tile = wCursorFrame >> 3 & 3;
    const u8 sprites[8] = {place[1], place[0], tile, 0, place[1] + 0x10, place[0], tile, 0x40};
    memcpy(wOamA, sprites, sizeof sprites);
}

void PasswordScreen(void)
{
    enum { DIGITS = 0x87 };
    DrawMenu(MENU_PASSWORD);
    WriteIo(IO_LCDC, 0x83);
    memset(wOamA, 0, 0xa0);
    ClearStateVars();
    for (;;) {
        WaitVBlank();
        for (int i = 0; i < 4; i++) *Vram(0, 0x99c8 + i) = DIGITS + wDigits[i];
        ReadKeys();
        if (Pressed(KEY_RIGHT)) {
            PlaySfx(SFX_CHANGE);
            if (++wCursor == 4) wCursor = 0;
        }
        if (Pressed(KEY_LEFT)) {
            PlaySfx(SFX_CHANGE);
            if (--wCursor == 0xff) wCursor = 3;
        }
        if (Pressed(KEY_UP)) {
            wDigits[wCursor] = (wDigits[wCursor] + 1) & 15;
            PlaySfx(SFX_CURSOR);
        }
        if (Pressed(KEY_DOWN)) {
            wDigits[wCursor] = (wDigits[wCursor] - 1) & 15;
            PlaySfx(SFX_CURSOR);
        }
        wCursorFrame++;
        DrawCursor();
        if (Pressed(KEY_A | KEY_START) && CheckPassword()) break;
        if (Pressed(KEY_B)) break;
    }
    DrawMenu(ITEM_PASSWORD);
    memset(wOamA, 0, 0xa0);
}

/* ---- Options ---- */

static void ChangeOption(void)
{
    if (wMenuItem == ITEM_LIVES) {
        if (Pressed(KEY_RIGHT) && wStartLives != 5) {
            wStartLives++;
            DrawMenu(wMenuItem);
            PlaySfx(SFX_CHANGE);
        }
        if (Pressed(KEY_LEFT) && wStartLives != 3) {
            wStartLives--;
            DrawMenu(wMenuItem);
            PlaySfx(SFX_CHANGE);
        }
    }
    if (wMenuItem == ITEM_SONG) {
        if (Pressed(KEY_RIGHT) && wSongChoice != LAST_SONG) {
            wSongChoice += (wSongChoice & 15) == 9 ? 7 : 1;
            DrawMenu(wMenuItem);
            PlaySfx(SFX_CHANGE);
        }
        if (Pressed(KEY_LEFT) && wSongChoice) {
            wSongChoice -= (wSongChoice & 15) == 0 ? 7 : 1;
            DrawMenu(wMenuItem);
            PlaySfx(SFX_CHANGE);
        }
        if (Pressed(KEY_A)) PlaySong((wSongChoice >> 4) * 10 + (wSongChoice & 15));
    }
}

static void OptionsMenu(void)
{
    ChooseItem(ITEM_SONG);
    for (;;) {
        WaitVBlank();
        ReadKeys();
        if (Pressed(KEY_UP)) {
            PlaySfx(SFX_CURSOR);
            if (wMenuItem != ITEM_SONG) ChooseItem(wMenuItem - 1);
        }
        ChangeOption();
        if (Pressed(KEY_DOWN)) {
            PlaySfx(SFX_CURSOR);
            if (wMenuItem != ITEM_EXIT) ChooseItem(wMenuItem + 1);
        }
        if (Pressed(KEY_A | KEY_START) && wMenuItem == ITEM_EXIT) break;
        if (Pressed(KEY_B)) break;
    }
    ChooseItem(ITEM_NEW_GAME);
}

/* ---- Title ---- */

static void TitleLoop(void)
{
    for (;;) {
        WaitVBlank();
        ReadKeys();
        if (Pressed(KEY_B)) wCheatB++;
        if (Pressed(KEY_SELECT)) wCheatSelect++;
        if (Pressed(KEY_UP)) {
            PlaySfx(SFX_CURSOR);
            if (wMenuItem != ITEM_NEW_GAME) ChooseItem(wMenuItem - 1);
        }
        if (Pressed(KEY_DOWN)) {
            PlaySfx(SFX_CURSOR);
            if (wMenuItem != ITEM_OPTIONS) ChooseItem(wMenuItem + 1);
        }
        if (!Pressed(KEY_A | KEY_START)) continue;
        if (wMenuItem == ITEM_NEW_GAME) break;
        if (wMenuItem == ITEM_PASSWORD) PasswordScreen();
        else if (wMenuItem == ITEM_OPTIONS) OptionsMenu();
    }
    PlaySfx(SFX_CHOOSE);
    FadeOut();
}

void TitleScreen(void)
{
    wSongChoice = 0;
    wCheatSelect = 0;
    wCheatB = 0;
    CopyBlocksInFrames(0, 0x8000, Rom(TITLE_BANK, ROM_TITLE_SPRITE_TILES), 2);
    const u8 *p = CopyBlocksInFrames(0, 0x9000, Rom(TITLE_BANK, ROM_TITLE_TILES), 2);
    p = CopyBlocksInFrames(0, 0x8800, p, 2);
    CopyBlocksInFrames(1, 0x9000, p, 2);
    memcpy(wScreenBuffer, Rom(TITLE_BANK, ROM_TITLE_ATTRS), 0x400);
    ShowBuffer(1);
    memcpy(wScreenBuffer, Rom(TITLE_BANK, ROM_TITLE_MAP), 0x400);
    ShowBuffer(0);
    memcpy(wPalette, Rom(TITLE_BANK, ROM_TITLE_COLORS), 0x40);
    memcpy(wPalette + 0x40, Rom(TITLE_BANK, ROM_TITLE_SPRITE_COLORS), 0x40);
    FadeIn();
    wFadeMusic = 0xff;
    wMenuItem = ITEM_NEW_GAME;
    TitleLoop();
}
