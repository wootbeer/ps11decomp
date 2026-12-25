/* The game's memory, laid out as on the Game Boy Color, with the names of decomp/symbols.txt.
 *
 * Keeping the layout is what lets each routine be compared with the original, byte for byte.
 * The host (the test rig now, the port later) owns `mem` and the hardware registers. */
#ifndef PS11_MEMORY_H
#define PS11_MEMORY_H

#include "rom.h"
#include <stdbool.h>
#include <stdint.h>

typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;

typedef struct {
    const u8 *rom;
    u8 vram[2][0x2000]; /* $8000 */
    u8 wram[8][0x1000]; /* $c000 is bank 0, $d000 the others */
    u8 oam[0xa0];       /* $fe00 */
    u8 hram[0x80];      /* $ff80 */
} GameMemory;

extern GameMemory mem;

/* Also from the host: shows the frame, waits for its end, then does what the VBlank interrupt
 * does: copies the sprites and counts the frame. */
void WaitFrame(void);
/* Starts the game over; doesn't come back. */
void RestartGame(void);
/* The same with the sound run first, and the four buttons looked at. */
void WaitVBlank(void);
/* Hardware registers, by the low byte of their address. */
u8 ReadIo(u8 reg);
void WriteIo(u8 reg, u8 value);
enum {
    IO_JOYP = 0x00, IO_DIV = 0x04, IO_NR10 = 0x10, IO_NR50 = 0x24, IO_NR51 = 0x25, IO_NR52 = 0x26, IO_WAVE = 0x30,
    IO_LCDC = 0x40, IO_STAT = 0x41, IO_SCY = 0x42, IO_SCX = 0x43, IO_LY = 0x44, IO_LYC = 0x45, IO_WY = 0x4a, IO_WX = 0x4b,
    IO_BGP = 0x47, IO_OBP0 = 0x48, IO_OBP1 = 0x49, IO_BGPI = 0x68, IO_BGPD = 0x69, IO_OBPI = 0x6a, IO_OBPD = 0x6b
};

/* The CPU and all the targets are little-endian: a plain word is read as it is. */
#ifdef _MSC_VER
#define MAY_ALIAS
#else
#define MAY_ALIAS __attribute__((may_alias))
#endif
#pragma pack(push, 1)
typedef struct { u16 v; } MAY_ALIAS Word;
#pragma pack(pop)
/* The game keeps positions, speeds and links the other way round, high byte first. */
typedef struct { u8 hi, lo; } Big;

static inline u16 GetBig(const Big *b) { return b->hi << 8 | b->lo; }
static inline void SetBig(Big *b, u16 v) { b->hi = v >> 8; b->lo = v; }
static inline void AddBig(Big *b, u16 v) { SetBig(b, GetBig(b) + v); }
static inline void NegateBig(Big *b) { SetBig(b, -GetBig(b)); }

static inline const u8 *Rom(u8 bank, u16 addr)
{
    return mem.rom + (addr < 0x4000 ? addr : bank * 0x4000 + addr - 0x4000);
}
/* A pointer of the original's that may be to ROM or to RAM. */
static inline const u8 *At(u8 bank, u16 addr)
{
    if (addr < 0x8000) return Rom(bank, addr);
    return addr < 0xd000 ? &mem.wram[0][addr - 0xc000] : &mem.wram[1][addr - 0xd000];
}
static inline u16 RomWord(const u8 *p) { return p[0] | p[1] << 8; }

#define RAM8(a) (mem.wram[0][(a) - 0xc000])
#define RAM16(a) (((Word *)&mem.wram[0][(a) - 0xc000])->v)
#define RAMBIG(a) (*(Big *)&mem.wram[0][(a) - 0xc000])
#define WRAM1(a) (mem.wram[1][(a) - 0xd000])
#define HIGH16(a) (((Word *)&mem.hram[(a) - 0xff80])->v)
#define HIGH8(a) (mem.hram[(a) - 0xff80])
#define HIGHBIG(a) (*(Big *)&mem.hram[(a) - 0xff80])

/* Bombs */
#define wFlashFrame RAM8(0xc1aa)
#define wBombFlash RAM8(0xc1ab)        /* frames of the flash left */
#define wBombFlashScrollY RAM8(0xc1ac)
#define wBombTimer RAM8(0xc1ad)        /* frames until it goes off */
#define wBombX RAM8(0xc1ae)
#define wBombY RAM8(0xc1af)
#define wBombGfxSrc RAM16(0xc1b0)
#define wBombGfxDest RAM16(0xc1b2)

/* What runs each frame, as addresses of the original's routines */
#define wPlayerFunc RAM16(0xc1a0)
#define wPaletteToLoad RAM8(0xc1a3)    /* 0xff none */
#define wStateFunc RAM16(0xc1a4)       /* 0, or what runs in place of the level's own update */
#define wStateBank RAM16(0xc1a6)
#define wHeatHazeStep RAM8(0xc501)     /* only for HeatHazeSelect */
#define wLevelUpdateFunc RAM16(0xc1a8)

/* The map */
#define wScrollTimer RAM8(0xc1b4)      /* 5 to 1: the map moves a pixel when it gets to 1 */
#define wScrollY RAM8(0xc1b5)
#define wMapColumnDest RAM16(0xc1b6)   /* where the next two tiles of the new row go, right to left */
#define wMapColumnSrc RAM16(0xc1b8)
#define wMapBank RAM16(0xc1ba)
#define wMapPtr RAM16(0xc1bc)
#define wScrollX RAM8(0xc1be)
#define wMapScrolling RAM8(0xc1bf)
#define wSavedScrollTimer RAM8(0xc1c0)
#define wSavedScrollY RAM8(0xc1c1)
#define wRowsLeft RAM16(0xc1c2)

/* The level */
#define wLevelTilesBank RAM16(0xc1c4)
#define wLevelTilesPtr RAM16(0xc1c6)
#define wLevelPaletteBank RAM16(0xc1c8)
#define wLevelPalettePtr RAM16(0xc1ca)
#define wScriptBank RAM16(0xc1cc)
#define wScriptPtr RAM16(0xc1ce)
#define wScriptDelay RAM8(0xc1d0)
#define wScriptRunning RAM8(0xc1d1)
#define wLevelDone RAM8(0xc1d2)
#define wBossIntro RAM8(0xc1d3)
#define wLevel RAM8(0xc1d4)
#define wWarpLinePtr RAM16(0xc1fc)
#define wWarpStep RAM8(0xc1fe)
#define wHeatHaze RAM8(0xc500)
#define wFadeMusic RAM8(0xc502)

/* The mini boss */
#define wMiniBoss RAM8(0xc61f)         /* its number, 0x80 added once beaten, 0xff none */
#define wMiniBossObject RAM16(0xc620)
#define wMiniBossX RAM8(0xc622)
#define wMiniBossY RAM8(0xc623)
#define wMiniBossStep RAM8(0xc624)
#define wMiniBossFunc RAM16(0xc625)
#define wMiniBossStepTimer RAM8(0xc627)
#define wMiniBossWave RAM8(0xc628)
#define wMiniBossSpeedX RAM8(0xc629)
#define wMiniBossSpeedY RAM8(0xc62a)
#define wMiniBossBaseX RAM8(0xc62b)    /* what it circles around */
#define wMiniBossBaseY RAM8(0xc62c)
#define wMiniBossSteps RAM16(0xc62d)

/* The player */
#define wStartLives RAM8(0xc1d5)
/* The screens around the game */
#define wCreditsTimer RAM8(0xc1eb)
#define wCreditsScroll RAM8(0xc1ec)
#define wCreditsLinesLeft RAM8(0xc1ed)
#define wCreditsTilesPtr RAM16(0xc1ee)
#define wCreditsAttrsPtr RAM16(0xc1f0)
#define wCreditsDest RAM16(0xc1f2)
#define wContinue RAM8(0xc1f4)
#define wMenuItem RAM8(0xc1f5)
#define wSongChoice RAM8(0xc1f6)       /* BCD */
#define wCheatSelect RAM8(0xc1f7)      /* Select and B counted on the title: 3 and 2 with Start show the ending */
#define wCheatB RAM8(0xc1f8)
#define wBriefingTimer RAM8(0xc1f9)
#define wBriefingLine RAM8(0xc1fa)
#define wStoryPage RAM8(0xc1fb)

#define wScoreHigh RAM8(0xc1d6)        /* BCD */
#define wScoreLow RAM8(0xc1d7)
#define wBombs RAM8(0xc1d8)
#define wWeapon RAM8(0xc1d9)           /* the weapon in the high nibble, its power in the low */
#define wLives RAM8(0xc1da)
#define wArmor RAM8(0xc1db)
#define wShipSprite RAM8(0xc1dc)
#define wUnusedShip RAM8(0xc1dd)
#define wFireDelay RAM8(0xc1de)
#define wShipBlink RAM8(0xc1df)        /* frames the ship can't be hit */
#define wAutopilot RAM8(0xc1e0)        /* runs while above 1 */
#define wTargetX RAMBIG(0xc1e1)
#define wTargetY RAMBIG(0xc1e3)
#define wShipHitFlash RAM8(0xc1e5)
#define wShipExplosion RAM8(0xc1e6)
#define wReloadTimer RAM8(0xc1e7)
#define wFlameHeat RAM8(0xc1e8)
#define wAutopilotX RAM8(0xc1e9)
#define wAutopilotY RAM8(0xc1ea)

#define wOamA (&RAM8(0xc000))          /* what goes to the hardware's sprites each frame */
#define wSpriteQueue (&RAM8(0xc200))   /* Y, X, sprite, flags */
#define wBossSprites (&RAM8(0xc300))   /* how a boss's tiles make its sprites, 0x20 bytes each */
#define wBossTiles (&RAM8(0xce00))     /* 32 tiles, copied to video RAM all the time */

/* In RAM bank 1 */
#define wSfxTable (((Word *)&WRAM1(0xdf82))->v)
#define wSfxBank (((Word *)&WRAM1(0xdf84))->v)
#define wChannelsFree WRAM1(0xdf81)    /* a bit for each that no sound effect has */
#define wPalette (&WRAM1(0xd000))      /* 8 palettes of 4 colors for the map, 8 for sprites */
#define wSpritePalette (&WRAM1(0xd080))
#define wFadedPalette (&WRAM1(0xd100))
#define wMapBuffer (&WRAM1(0xd200))    /* the map around the screen: tile, attributes */
#define wScreenBuffer (&WRAM1(0xda00))

#define hFrame HIGH8(0xff91)
#define hIsColor HIGH8(0xff92)         /* the first Game Boy's is 1 */
#define hKeys HIGH8(0xff97)
#define hKeysChanged HIGH8(0xff98)
#define hKeysPressed HIGH8(0xff99)
#define hKeysReleased HIGH8(0xff9a)
#define hStatJump HIGH16(0xff9f)       /* what the STAT interrupt runs: effects that change by line */
#define hRandom HIGH8(0xffa4)
#define hSpriteQueueEnd HIGH8(0xffab)
#define hSpriteQueueStart HIGH8(0xffac)
#define hSpriteOrder HIGH8(0xffad)
#define hShipKeys HIGH8(0xffae)
#define hShipKeysPressed HIGH8(0xffaf)
#define hHazeScrollY HIGH8(0xffba)
#define hShipY HIGHBIG(0xffb2)
#define hShipX HIGHBIG(0xffb4)

enum {
    KEY_RIGHT = 0x01, KEY_LEFT = 0x02, KEY_UP = 0x04, KEY_DOWN = 0x08,
    KEY_A = 0x10, KEY_B = 0x20, KEY_SELECT = 0x40, KEY_START = 0x80
};

enum { ARMOR_FULL = 0x90, POWER_MAX = 4 };
enum { WEAPON_LASER, WEAPON_SONIC, WEAPON_MISSILE, WEAPON_SINUS, WEAPON_FALLING_FLAME };

/* sound.c */
enum {
    SFX_CHOOSE = 0x03, SFX_WRONG = 0x02, SFX_LOW_ARMOR = 0x05, SFX_CURSOR = 0x05, SFX_CHANGE = 0x06, SFX_EXTRA_LIFE = 0x0a, SFX_ITEM = 0x0b, SFX_ENEMY_DIES = 0x0f,
    SFX_SHIP_HIT = 0x15, SFX_CONTINUE = 0x16, SFX_SHIP_EXPLODES = 0x17, SFX_BOSS_EXPLODES = 0x18, SFX_BOMB_GOES_OFF = 0x1e, SFX_BOMB_DROPPED = 0x1f
};
void PlaySfx(u8 sfx);
void PlaySong(u8 song);
void StopMusic(void);
void ResumeMusic(void);
void SilenceEffects(void);
void HoldWaveChannel(void);
void FreeWaveChannel(void);
void InitSound(void);
void UpdateSound(void);

#endif
