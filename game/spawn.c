#include "objects.h"
#include <string.h>

/* An enemy of ObjectTypes: height, width, sprite, hits, score, routine, flags. */
void SpawnEnemy(u8 type, u8 x, u8 y, u8 param)
{
    const u8 *t = Rom(0, ROM_OBJECT_TYPES + type * 8);
    Object *o = AllocObject(wEnemies);
    if (!o) return;
    o->height = t[0];
    SetBig(&o->y, y << 8);
    SetBig(&o->ySpeed, 0);
    o->width = t[1];
    SetBig(&o->x, x << 8);
    SetBig(&o->xSpeed, 0);
    o->sprite = t[2];
    o->hits = t[3];
    o->timer = o->step = 0;
    o->score = t[4];
    o->param = param;
    SetRoutine(o, RomWord(t + 5));
    o->hitFlash = 1;
    o->flags = t[7];
}

void SpawnExplosion(u8 x, u8 y, u16 xSpeed, u16 ySpeed)
{
    Object *o = AllocObject(wSmallExplosions);
    if (!o) return;
    o->y.hi = y; /* the low bytes keep what they had */
    o->x.hi = x;
    SetBig(&o->ySpeed, ySpeed);
    SetBig(&o->xSpeed, xSpeed);
    SetRoutine(o, ROUTINE_SMALL_EXPLOSION);
    o->hitFlash = 1;
    o->timer = 8;
    o->step = 5;
    o->sprite = SPRITE_SMALL_EXPLOSION;
}

/* The item an enemy leaves, going on sideways the way the enemy did. */
void SpawnItem(const Object *enemy)
{
    Object *o = AllocObject(wItems);
    if (!o) return;
    o->height = o->width = 0x10;
    SetBig(&o->y, enemy->y.hi << 8);
    SetBig(&o->ySpeed, 0x0010);
    SetBig(&o->x, enemy->x.hi << 8);
    o->xSpeed = enemy->xSpeed;
    switch (enemy->flags & OBJ_ITEM) {
    case 1: o->sprite = *Rom(2, ROM_RANDOM_WEAPON_ITEMS + hFrame); break; /* any weapon */
    case 2: o->sprite = SPRITE_ITEM_BOMB; break;
    default: o->sprite = SPRITE_ITEM_LIFE; break;
    }
    o->hits = o->timer = o->step = o->score = o->param = 0;
    SetRoutine(o, ROUTINE_ITEM);
    o->hitFlash = 1;
    o->flags = 0;
}

void SpawnEnemyShot(u8 x, u8 y, u16 xSpeed, u16 ySpeed)
{
    Object *o = AllocObject(wEnemyShots);
    if (!o) return;
    o->height = o->width = 4;
    SetBig(&o->y, y << 8);
    SetBig(&o->ySpeed, ySpeed);
    SetBig(&o->x, x << 8);
    SetBig(&o->xSpeed, xSpeed);
    o->sprite = SPRITE_ENEMY_SHOT;
    o->hits = 0x10;
    o->timer = o->step = o->score = o->param = 0;
    SetRoutine(o, ROUTINE_STRAIGHT_ANY_EDGE);
    o->hitFlash = 1;
}

/* Closer means slower to cover, so near ones get a bigger factor and the speed stays alike. */
u16 AimedSpeed(u8 from, u8 to, u8 distance)
{
    u8 delta = to - from;
    if (distance >= 0x30) return (s8)delta * 4;
    delta = to >= from ? delta | 1 : delta & ~1;
    return (s8)delta * (distance >= 0x18 ? 16 : 32);
}

static u8 Distance(u8 a, u8 b) { return a > b ? a - b : b - a; }

void EnemyFireAtShip(u8 x, u8 y)
{
    u8 distance = Distance(hShipY.hi, y) + Distance(hShipX.hi, x);
    SpawnEnemyShot(x, y, AimedSpeed(x, hShipX.hi, distance), AimedSpeed(y, hShipY.hi, distance));
}

/* A shot of the tables: 12 bytes, from the height to the hits, then the routine. */
const u8 *PlaceShot(Object *o, const u8 *shot, u8 x, u8 y)
{
    memcpy(&o->height, shot, 12);
    o->timer = o->step = o->score = o->param = 0;
    memcpy(o->routine, shot + 12, 2);
    o->y.hi += y;
    o->x.hi += x;
    o->hitFlash = 1;
    return shot + 14;
}

/* A pattern: the sound, the number of shots, the shots. */
void EnemyFire(u8 pattern, u8 x, u8 y)
{
    const u8 *p = Rom(2, RomWord(Rom(2, ROM_ENEMY_FIRE_PATTERNS + pattern * 2)));
    if (!wBombFlash && !wBombTimer) PlaySfx(p[0]);
    int count = p[1];
    p += 2;
    for (; count; count--) {
        Object *o = AllocObject(wEnemyShots);
        if (!o) return;
        p = PlaceShot(o, p, x, y);
    }
}
