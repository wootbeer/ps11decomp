/* Everything that moves but the ship: shots, enemies, items, boss parts and explosions. */
#ifndef PS11_OBJECTS_H
#define PS11_OBJECTS_H

#include "memory.h"

typedef struct {
    Big next, prev;    /* 0 at either end of a list */
    u8 height;
    Big y, ySpeed;     /* in 1/256 of a pixel */
    u8 width;
    Big x, xSpeed;
    u8 sprite;
    u8 hits;           /* what an enemy still takes, or what a shot gives */
    u8 timer, step;    /* the routine's own */
    u8 score;          /* BCD; what an enemy is worth */
    u8 param;          /* the routine's own: set by the level script */
    u8 jump;           /* a jp instruction with the address after it, on the original */
    u8 routine[2];     /* what moves it: see ObjectRoutine */
    u8 hitFlash;
    u8 flags;
} Object;
_Static_assert(sizeof(Object) == 25, "an object is 25 bytes");

enum {
    OBJ_ITEM = 0x03,       /* what it leaves: 0 nothing, 1 a weapon, 2 a bomb, 3 a life */
    OBJ_GONE = 0x01,       /* the same bit, on a boss part: remove it */
    OBJ_NO_TOUCH = 0x04,   /* can't touch the ship */
    OBJ_NO_HIT = 0x08,     /* can't be hit */
    OBJ_PUSHED = 0x10      /* shots push it back */
};

/* The two ends of a kind of object: the ones in play and the free ones. */
#pragma pack(push, 1)
typedef struct { u16 head, free; } MAY_ALIAS ObjectList;
#pragma pack(pop)

#define LIST(a) ((ObjectList *)&RAM8(a))
#define wPlayerShots LIST(0xc503)
#define wEnemyShots LIST(0xc507)
#define wEnemies LIST(0xc50b)
#define wItems LIST(0xc50f)
#define wBossParts LIST(0xc513)
#define wSmallExplosions LIST(0xc517)
#define wDyingEnemies RAM16(0xc51b)    /* from wEnemies, and go back to its free ones */
#define wObjectToFree RAM16(0xc51d)
enum { OBJECT_LISTS = 6 };

/* Objects are in RAM bank 2; lists keep their addresses there. */
static inline Object *ObjectAt(u16 addr) { return addr ? (Object *)&mem.wram[2][addr & 0xfff] : 0; }
static inline u16 AddressOf(const Object *o) { return o ? 0xd000 + ((const u8 *)o - mem.wram[2]) : 0; }
/* Not in the original: its bugs, fixed. All off unless the host turns them on. */
extern struct Fixes {
    bool items;    /* six items at once don't break their list */
    bool shipHits; /* all that touches the ship hits it, and only that */
    bool bomb;     /* the bomb hits every enemy in its blast, once */
    bool menuFlash; /* the title's menu gets its colors and its letters in the same frame */
} fixes;

static inline Object *NextObject(const Object *o) { return ObjectAt(GetBig(&o->next)); }

/* Positions count from outside the screen, so one compare finds what left it. */
static inline bool OffBottomOrTop(const Object *o) { return o->y.hi >= 0xc8; }
static inline bool OffAnyEdge(const Object *o) { return o->y.hi >= 0xc8 || o->x.hi >= 0xd8; }

/* A routine moves its object for a frame; true removes the object. */
typedef bool (*ObjectRoutine)(Object *);
/* The original's address of a routine is what objects, level tables and shot tables hold. */
ObjectRoutine FindObjectRoutine(u16 addr);
static inline void SetRoutine(Object *o, u16 addr) { o->routine[0] = addr; o->routine[1] = addr >> 8; }
enum {
    ROUTINE_STRAIGHT = 0x4c70, ROUTINE_STRAIGHT_ANY_EDGE = 0x4c7a, ROUTINE_ENEMY_EXPLOSION = 0x4d03,
    ROUTINE_SMALL_EXPLOSION = 0x4d20, ROUTINE_ITEM = 0x5548
};

enum {
    SPRITE_EXPLOSION = 0x14, SPRITE_SMALL_EXPLOSION = 0x15, SPRITE_ENEMY_SHOT = 0x1a, SPRITE_TRAIL = 0x1b,
    SPRITE_BOMB = 0x1e,
    SPRITE_ITEM_LASER = 0x21, SPRITE_ITEM_SONIC = 0x22, SPRITE_ITEM_MISSILE = 0x23,
    SPRITE_ITEM_BOMB = 0x24, SPRITE_ITEM_LIFE = 0x25,
    SPRITE_ITEM_SINUS = 0x6e, SPRITE_ITEM_FLAME = 0x6f
};

/* objects.c */
void InitObjects(void);
Object *AllocObject(ObjectList *list);
void FreeObject(Object *o, ObjectList *list);
void FreeBossObject(void);
void KillEnemy(Object *o);
void UpdateObjects(void);
void QueueSprite(u8 y, u8 x, u8 sprite, u8 flags);
void QueueSpriteOf(u16 who, Big y, Big x, u8 sprite, u8 flags); /* the same, and moreSprites knows whose it is */

/* spawn.c */
void SpawnEnemy(u8 type, u8 x, u8 y, u8 param);
void SpawnExplosion(u8 x, u8 y, u16 xSpeed, u16 ySpeed);
void SpawnItem(const Object *enemy);
void SpawnEnemyShot(u8 x, u8 y, u16 xSpeed, u16 ySpeed);
void EnemyFireAtShip(u8 x, u8 y);
void EnemyFire(u8 pattern, u8 x, u8 y);
u16 AimedSpeed(u8 from, u8 to, u8 distance);
const u8 *PlaceShot(Object *o, const u8 *shot, u8 x, u8 y);

/* collisions.c */
void HitObjects(void);

/* ship.c */
void NewGame(void);
void ResetShip(void);
void UpdateShip(void);
void DrawShip(void);
void FireWeapon(void);
void DrawStatusBar(void);

/* bomb.c */
void DropBomb(void);
void UpdateBomb(void);
void DrawBombGfx(void);
void BombFlash(void);

#endif
