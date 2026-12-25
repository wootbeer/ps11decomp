#include "objects.h"

/* A box on the screen. Edges are bytes that wrap, like the original's. */
typedef struct { u8 top, left, bottom, right; } Box;

static Box ShotBox(const Object *o)
{
    return (Box){o->y.hi, o->x.hi, o->y.hi + o->height, o->x.hi + o->width};
}

/* The ship can only be hit in its middle. */
static Box ShipBox(void)
{
    return (Box){hShipY.hi - 2, hShipX.hi - 2, hShipY.hi + 8, hShipX.hi + 6};
}

/* A shot, or the bomb's flash: bottom and right edges are part of it, the object's aren't. */
static bool ShotTouches(const Box *b, const Object *o)
{
    return b->top < (u8)(o->y.hi + o->height) && b->bottom >= o->y.hi
        && b->left < (u8)(o->x.hi + o->width) && b->right >= o->x.hi;
}

/* The ship: the other way round. */
static bool ShipTouches(const Box *b, const Object *o)
{
    return o->x.hi < b->right && (u8)(o->x.hi + o->width) >= b->left
        && o->y.hi < b->bottom && (u8)(o->y.hi + o->height) >= b->top;
}

/* Takes hits off an enemy; true when it has none left. */
static bool Damage(Object *o, u8 damage)
{
    bool dead = o->hits <= damage;
    o->hits -= damage;
    return dead;
}

/* Boss parts stay at 0: the boss itself looks at them. */
static void DamageBossPart(Object *o, u8 damage)
{
    o->hits = o->hits > damage ? o->hits - damage : 0;
}

static void DamageShip(u8 damage)
{
    wArmor = wArmor > damage ? wArmor - damage : 0;
}

static void ShotsHitEnemies(void)
{
    Object *next;
    for (Object *shot = ObjectAt(wPlayerShots->head); shot; shot = next) {
        Box box = ShotBox(shot);
        for (Object *o = ObjectAt(wEnemies->head); o; o = NextObject(o)) {
            if (!ShotTouches(&box, o) || o->flags & OBJ_NO_HIT) continue;
            if (o->flags & OBJ_PUSHED) o->ySpeed.hi -= 6;
            o->hitFlash = 5;
            if (Damage(o, shot->hits)) {
                KillEnemy(o);
                PlaySfx(SFX_ENEMY_DIES);
            }
            next = NextObject(shot);
            FreeObject(shot, wPlayerShots);
            goto nextShot;
        }
        next = NextObject(shot);
    nextShot:;
    }
}

static void ShotsHitBossParts(void)
{
    Object *next;
    for (Object *shot = ObjectAt(wPlayerShots->head); shot; shot = next) {
        Box box = ShotBox(shot);
        next = NextObject(shot);
        for (Object *o = ObjectAt(wBossParts->head); o; o = NextObject(o)) {
            if (!ShotTouches(&box, o) || o->flags & OBJ_NO_HIT) continue;
            o->hitFlash = 5;
            DamageBossPart(o, shot->hits);
            FreeObject(shot, wPlayerShots);
            break;
        }
    }
}

/* The sound call loses the registers with the ship's left and right edges, so for the rest of
 * the list the ship is a strip off the left of the screen, and one hit a frame is what counts. */
static void ShipWasHit(Box *box)
{
    PlaySfx(SFX_SHIP_HIT);
    wShipHitFlash = 5;
    if (fixes.shipHits) return;
    box->left = 0;
    box->right = 0x1e;
}

static void EnemiesHitShip(void)
{
    Box box = ShipBox();
    Object *next;
    for (Object *o = ObjectAt(wEnemies->head); o; o = next) {
        next = NextObject(o);
        if (!ShipTouches(&box, o) || o->flags & OBJ_NO_TOUCH) continue;
        o->hitFlash = 5;
        if (Damage(o, 2)) KillEnemy(o);
        ShipWasHit(&box);
        DamageShip(4);
    }
}

static void BossPartsHitShip(void)
{
    Box box = ShipBox();
    for (Object *o = ObjectAt(wBossParts->head); o; o = NextObject(o)) {
        if (!ShipTouches(&box, o) || o->flags & OBJ_NO_TOUCH) continue;
        ShipWasHit(&box);
        DamageShip(4);
    }
}

static void EnemyShotsHitShip(void)
{
    Box box = ShipBox();
    Object *next;
    for (Object *o = ObjectAt(wEnemyShots->head); o; o = next) {
        next = NextObject(o);
        if (!ShipTouches(&box, o)) continue;
        ShipWasHit(&box);
        DamageShip(o->hits);
        FreeObject(o, wEnemyShots);
    }
}

/* Any weapon's item also adds power to it. */
static void TakeWeapon(u8 weapon)
{
    u8 power = wWeapon & 15;
    if (power != POWER_MAX) power++;
    wWeapon = weapon << 4 | power;
}

static void TakeItem(u8 sprite)
{
    PlaySfx(sprite == SPRITE_ITEM_LIFE ? SFX_EXTRA_LIFE : SFX_ITEM);
    switch (sprite) {
    case SPRITE_ITEM_LASER: TakeWeapon(WEAPON_LASER); break;
    case SPRITE_ITEM_SONIC: TakeWeapon(WEAPON_SONIC); break;
    case SPRITE_ITEM_MISSILE: TakeWeapon(WEAPON_MISSILE); break;
    case SPRITE_ITEM_SINUS: TakeWeapon(WEAPON_SINUS); break;
    case SPRITE_ITEM_FLAME: TakeWeapon(WEAPON_FALLING_FLAME); break;
    case SPRITE_ITEM_BOMB: if (wBombs != 6) wBombs++; break;
    default: wLives++; break;
    }
}

/* One item a frame. */
static void ShipTakesItem(void)
{
    Box box = ShipBox();
    for (Object *o = ObjectAt(wItems->head); o; o = NextObject(o)) {
        if (!ShipTouches(&box, o)) continue;
        TakeItem(o->sprite);
        FreeObject(o, wItems);
        return;
    }
}

/* While the screen flashes, the bomb hurts what is around it every eighth frame. */
static void BombHits(void)
{
    if (!wBombFlash || wBombFlash & 7) return;
    const Box blast = {wBombY - 0x28, wBombX - 0x28, wBombY + 0x28, wBombX + 0x28};
    Box box = blast;

    /* A killed enemy moves to the dying ones, and the loop goes with it: the enemies after it
     * are spared this time, and those already exploding can be hit again. */
    Object *next;
    for (Object *o = ObjectAt(wEnemies->head); o; o = next) {
        next = NextObject(o);
        if (!ShotTouches(&box, o) || o->flags & OBJ_NO_HIT) continue;
        o->hitFlash = 5;
        if (Damage(o, 4)) {
            KillEnemy(o);
            if (fixes.bomb) continue;
            next = NextObject(o);
            /* Leaving an item uses the same two bytes as the blast's top and left. */
            if (o->flags & OBJ_ITEM) {
                box.top = o->y.hi;
                box.left = o->x.hi;
            }
        }
    }
    box = blast;
    for (Object *o = ObjectAt(wBossParts->head); o; o = NextObject(o)) {
        if (!ShotTouches(&box, o) || o->flags & OBJ_NO_HIT) continue;
        o->hitFlash = 5;
        DamageBossPart(o, 1);
    }
}

void HitObjects(void)
{
    ShotsHitEnemies();
    ShotsHitBossParts();
    if (!wShipBlink) {
        EnemiesHitShip();
        BossPartsHitShip();
        EnemyShotsHitShip();
    }
    ShipTakesItem();
    BombHits();
}
