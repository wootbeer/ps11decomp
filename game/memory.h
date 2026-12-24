/* The game's memory, laid out as on the Game Boy Color, with the names of decomp/symbols.txt.
 *
 * Keeping the layout is what lets each routine be compared with the original, byte for byte.
 * The host (the test rig now, the port later) owns `mem` and the hardware registers. */
#ifndef PS11_MEMORY_H
#define PS11_MEMORY_H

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

/* Hardware registers, by the low byte of their address. */
u8 ReadIo(u8 reg);
void WriteIo(u8 reg, u8 value);
enum {
    IO_DIV = 0x04, IO_LCDC = 0x40, IO_SCY = 0x42, IO_SCX = 0x43, IO_BGPI = 0x68, IO_BGPD = 0x69
};

/* The CPU and all the targets are little-endian: a plain word is read as it is. */
typedef struct { u16 v; } __attribute__((packed, may_alias)) Word;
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
static inline u16 RomWord(const u8 *p) { return p[0] | p[1] << 8; }

#define RAM8(a) (mem.wram[0][(a) - 0xc000])
#define RAM16(a) (((Word *)&mem.wram[0][(a) - 0xc000])->v)
#define RAMBIG(a) (*(Big *)&mem.wram[0][(a) - 0xc000])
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

/* The map */
#define wPlayerFunc RAM16(0xc1a0)
#define wScrollTimer RAM8(0xc1b4)      /* 5 to 1: the map moves a pixel when it gets to 1 */
#define wScrollY RAM8(0xc1b5)
#define wScrollX RAM8(0xc1be)

/* The player */
#define wStartLives RAM8(0xc1d5)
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

#define wSpriteQueue (&RAM8(0xc200))   /* Y, X, sprite, flags */

/* Sound, in RAM bank 1 */
#define wSfxQueue (&mem.wram[1][0xf86])
#define wSfxPitch (mem.wram[1][0xf8a])

#define hFrame HIGH8(0xff91)
#define hRamBank HIGH8(0xff96)
#define hSpriteQueueEnd HIGH8(0xffab)
#define hShipKeys HIGH8(0xffae)
#define hShipKeysPressed HIGH8(0xffaf)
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
    SFX_LOW_ARMOR = 0x05, SFX_EXTRA_LIFE = 0x0a, SFX_ITEM = 0x0b, SFX_ENEMY_DIES = 0x0f,
    SFX_SHIP_HIT = 0x15, SFX_BOMB_GOES_OFF = 0x1e, SFX_BOMB_DROPPED = 0x1f
};
void PlaySfx(u8 sfx);

#endif
