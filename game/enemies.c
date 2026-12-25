/* What each object does in a frame. True means: remove it.
 * `param` comes from the level script; what it is depends on the enemy. */
#include "objects.h"

static void ScrollWithMap(Object *o)
{
    if (wScrollTimer == 1) o->y.hi++;
}

/* The start of many: the first frame sets the timer. */
static bool StartTimer(Object *o)
{
    if (o->step) return false;
    o->step = 1;
    o->timer = o->param;
    return true;
}

/* ---- Shots, explosions, items ---- */

static bool Obj_BossPart(Object *o) { return o->flags & OBJ_GONE; }
static bool Obj_Straight(Object *o) { return OffBottomOrTop(o); }
static bool Obj_StraightAnyEdge(Object *o) { return OffAnyEdge(o); }

static bool Obj_FallingFlame(Object *o)
{
    AddBig(&o->ySpeed, 0x80);
    return OffAnyEdge(o);
}

/* Faster and faster up. */
static bool Obj_Missile(Object *o)
{
    AddBig(&o->ySpeed, -0x20);
    return OffAnyEdge(o);
}

static bool Obj_SpeedingDown(Object *o)
{
    AddBig(&o->ySpeed, 0x20);
    return OffAnyEdge(o);
}

static bool Obj_Explosion(Object *o)
{
    if (--o->timer) return false;
    o->timer = 4;
    if (!--o->step) return true;
    o->sprite++;
    return false;
}

static bool Item_Update(Object *o)
{
    if (o->x.hi < 0x30 || o->x.hi >= 0x98) { /* bounces off the sides */
        o->x.hi = o->x.hi < 0x30 ? 0x30 : 0x97;
        SetBig(&o->xSpeed, ~GetBig(&o->xSpeed));
    }
    o->timer = (o->timer - 1) & 0x3f;
    if (!o->timer) { /* and changes into the next kind */
        const u8 *pair = Rom(2, ROM_NEXT_ITEM);
        while (pair[0] != o->sprite) pair += 2;
        o->sprite = pair[1];
    }
    return OffAnyEdge(o);
}

/* ---- Enemies that come down and turn back ---- */

static bool Enemy_SwoopUp(Object *o)
{
    AddBig(&o->ySpeed, -8);
    if (OffBottomOrTop(o)) return true;
    if (!(--o->timer & 0x3f)) EnemyFireAtShip(o->x.hi + 7, o->y.hi + 14);
    return false;
}

static void SpawnTrail(u8 x, u8 y)
{
    Object *o = AllocObject(wEnemyShots);
    if (!o) return;
    o->height = 10;
    o->y = (Big){y, y};
    SetBig(&o->ySpeed, 0x0404);
    o->width = 8;
    o->x = (Big){x, x};
    SetBig(&o->xSpeed, 0);
    o->sprite = SPRITE_TRAIL;
    o->hits = 8;
    o->timer = o->step = o->score = o->param = 0;
    SetRoutine(o, ROUTINE_STRAIGHT);
}

/* Slows down to a stop (step 0), waits for `param` frames (1), goes on down (2).
 * Gives back true while it waits. */
static bool StopThenGo(Object *o, bool changesSprite, s8 *accel)
{
    if (o->step == 1) {
        *accel = 0;
        if (!--o->param) {
            o->step = 2;
            *accel = 4;
            if (changesSprite) o->sprite++;
        }
        return true;
    }
    *accel = o->step == 2 ? 4 : -8;
    return false;
}

static bool StopThenGoMove(Object *o, bool changesSprite, s8 accel)
{
    AddBig(&o->ySpeed, accel);
    if (!GetBig(&o->ySpeed) && o->step != 1) {
        o->step = 1;
        if (changesSprite) o->sprite--;
    }
    return OffBottomOrTop(o);
}

static bool Enemy_Trail(Object *o)
{
    s8 accel;
    if (StopThenGo(o, true, &accel) && !(hFrame & 7)) SpawnTrail(o->x.hi + 5, o->y.hi + 14);
    return StopThenGoMove(o, true, accel);
}

static bool Enemy_WideTrail(Object *o)
{
    s8 accel;
    if (StopThenGo(o, false, &accel) && !(hFrame & 3))
        SpawnTrail(o->x.hi + (hFrame & 7 ? 0x14 : 4), o->y.hi + 14);
    return StopThenGoMove(o, false, accel);
}

enum { ENEMY_SMALL = 22 };

static bool Enemy_TrailCarrier(Object *o)
{
    s8 accel;
    if (StopThenGo(o, false, &accel) && !(hFrame & 15)) {
        EnemyFireAtShip(o->x.hi + 7, o->y.hi + 14);
        SpawnEnemy(ENEMY_SMALL, o->x.hi + 4, o->y.hi + 7, 0);
    }
    return StopThenGoMove(o, false, accel);
}

/* Slows for `param` frames, then speeds up. */
static bool Enemy_BigDiver(Object *o)
{
    o->param--;
    if (o->param >= 0x80) o->param = 0xff;
    AddBig(&o->ySpeed, o->param == 0xff ? 4 : -8);
    return OffBottomOrTop(o);
}

static bool Enemy_DiveAndAim(Object *o)
{
    o->param--;
    if (o->param == 0x40 || o->param == 0x20 || o->param == 0)
        EnemyFireAtShip(o->x.hi + 7, o->y.hi + 10);
    if (o->param == 0 || o->param >= 0x80) o->param = 0xff;
    AddBig(&o->ySpeed, o->param == 0xff ? 12 : -16);
    return OffBottomOrTop(o);
}

/* ---- Turrets: 5 sprites, one for each way they point ---- */

static void TurretFire(Object *o)
{
    if (--o->timer & 0x3f) return;
    const u8 *aim = Rom(2, ROM_TURRET_AIM); /* sprite, X speed, Y speed */
    while (aim[0] != o->sprite) aim += 5;
    SpawnEnemyShot(o->x.hi + 2, o->y.hi + 6, RomWord(aim + 1), RomWord(aim + 3));
}

/* 0 straight up or down, 1 slanted, 2 sideways. */
static int TurretSlant(u8 dy, u8 dx)
{
    if (dy >> 1 >= dx) return 0;
    return dy >= dx >> 1 ? 1 : 2;
}

static bool Enemy_TurretLeft(Object *o)
{
    TurretFire(o);
    ScrollWithMap(o);
    u8 dy = hShipY.hi - o->y.hi, dx = hShipX.hi - o->x.hi;
    bool above = hShipY.hi < o->y.hi, behind = hShipX.hi < o->x.hi;
    if (above) o->sprite = 0x39 + (behind ? 0 : TurretSlant(~dy, dx));
    else o->sprite = 0x3d - (behind ? 0 : TurretSlant(dy, dx));
    return OffAnyEdge(o);
}

static bool Enemy_TurretRight(Object *o)
{
    TurretFire(o);
    ScrollWithMap(o);
    u8 dy = hShipY.hi - o->y.hi, dx = ~(hShipX.hi - o->x.hi);
    bool above = hShipY.hi < o->y.hi, behind = hShipX.hi >= o->x.hi;
    if (above) o->sprite = 0x3e + (behind ? 0 : TurretSlant(~dy, dx));
    else o->sprite = 0x42 - (behind ? 0 : TurretSlant(dy, dx));
    return OffAnyEdge(o);
}

/* ---- Enemies that weave or turn ---- */

static bool Enemy_Weaver(Object *o)
{
    AddBig(&o->xSpeed, (s8)o->param);
    return OffAnyEdge(o);
}

/* Straight for `param` frames, then a curve; 16 frames on the sprite leans too. */
static bool Bank(Object *o, s8 accel, u8 sprite)
{
    if (o->step == 0) {
        if (!--o->param) {
            o->param = 0x10;
            o->step = 1;
        }
        return OffAnyEdge(o);
    }
    if (o->step == 1 && !--o->param) {
        o->step = 2;
        o->sprite = sprite;
    }
    AddBig(&o->xSpeed, accel);
    return OffAnyEdge(o);
}

static bool Enemy_BankLeft(Object *o) { return Bank(o, -8, 0x37); }
static bool Enemy_BankRight(Object *o) { return Bank(o, 8, 0x38); }

static bool Enemy_ZigZag(Object *o)
{
    if (!o->timer--) {
        o->timer = o->param;
        NegateBig(&o->xSpeed);
    }
    return OffBottomOrTop(o);
}

/* Ten legs, each with its speed and sprite; the script's speed is the first. */
static bool FollowPath(Object *o, u16 path)
{
    if (!--o->param) {
        o->param = 10;
        if (o->step < 9) {
            o->step++;
            o->sprite++;
            const u8 *leg = Rom(2, path + o->step * 4);
            SetBig(&o->xSpeed, RomWord(leg));
            SetBig(&o->ySpeed, RomWord(leg + 2));
        }
    }
    return OffBottomOrTop(o);
}

static bool Enemy_PathA(Object *o) { return FollowPath(o, ROM_PATH_A); }
static bool Enemy_PathB(Object *o) { return FollowPath(o, ROM_PATH_B); }
static bool Enemy_PathC(Object *o) { return FollowPath(o, ROM_PATH_C); }
static bool Enemy_PathD(Object *o) { return FollowPath(o, ROM_PATH_D); }

static bool Enemy_SwingSide(Object *o)
{
    if (!o->timer--) {
        o->step ^= 1;
        o->timer = o->param;
    }
    AddBig(&o->xSpeed, o->step ? -8 : 8);
    return OffAnyEdge(o);
}

/* Like SwingSide, after 32 frames straight. */
static bool Enemy_Sway(Object *o)
{
    if (!o->step) {
        o->step = 1;
        o->timer = 0x20;
    }
    if (!o->timer--) {
        o->timer = o->param;
        o->step ^= 1;
        if (!o->step) {
            o->step = 2;
            AddBig(&o->xSpeed, -(o->param >> 1) * 8);
        }
    }
    if (o->step != 1) AddBig(&o->xSpeed, o->step == 2 ? 8 : -8);
    return OffAnyEdge(o);
}

static void SwapSpeed(Big *from, Big *to, bool negate)
{
    *to = *from;
    SetBig(from, 0);
    if (negate) NegateBig(to);
}

/* Around a rectangle, twice as far sideways as down. */
static bool Square(Object *o, bool leftFirst)
{
    if (!StartTimer(o) && !--o->timer) {
        o->timer = o->step == 1 || o->step == 3 ? o->param * 2 : o->param;
        switch (o->step) {
        case 1: SwapSpeed(&o->ySpeed, &o->xSpeed, leftFirst); break;
        case 2: SwapSpeed(&o->xSpeed, &o->ySpeed, leftFirst); break;
        case 3: SwapSpeed(&o->ySpeed, &o->xSpeed, !leftFirst); break;
        default: SwapSpeed(&o->xSpeed, &o->ySpeed, !leftFirst); break;
        }
        o->step = o->step < 4 ? o->step + 1 : 1;
    }
    return OffBottomOrTop(o);
}

static bool Enemy_SquareA(Object *o) { return Square(o, false); }
static bool Enemy_SquareB(Object *o) { return Square(o, true); }

/* ---- Enemies on the ground ---- */

/* Opens (it can be hit from then on), fires from each side, closes. */
static bool Hatch(Object *o, u8 pattern, u8 x1, u8 x2)
{
    if (!StartTimer(o) && !--o->timer && o->step <= 4) {
        u8 step = o->step++;
        o->sprite++;
        o->timer = 0x10;
        if (step == 2) o->flags &= ~OBJ_NO_HIT;
        if (step == 3) EnemyFire(pattern, o->x.hi + x1, o->y.hi + 8);
        if (step == 4) EnemyFire(pattern, o->x.hi + x2, o->y.hi + 6);
    }
    ScrollWithMap(o);
    return OffBottomOrTop(o);
}

static bool Enemy_HatchA(Object *o) { return Hatch(o, 2, 6, 10); }
static bool Enemy_HatchB(Object *o) { return Hatch(o, 3, 6, 2); }

static bool Enemy_GroundGun(Object *o)
{
    if (++o->timer == 0x46) {
        o->timer = 0;
        EnemyFire(4, o->x.hi + 6, o->y.hi + 15);
    }
    if (!--o->param) {
        SetBig(&o->ySpeed, 0);
        SetBig(&o->xSpeed, 0);
    }
    ScrollWithMap(o);
    return OffBottomOrTop(o);
}

/* A bit faster than the ground, blinking. */
static bool Enemy_Homing(Object *o)
{
    o->timer++;
    if ((o->timer & 0x13) == 0x13) o->sprite ^= 1;
    if (wScrollTimer == 3 || wScrollTimer == 1) o->y.hi++;
    return OffBottomOrTop(o);
}

/* Slows to a stop on the ground. */
static bool Enemy_Brake(Object *o)
{
    o->timer--;
    if ((o->timer & 0x33) == 0x33) EnemyFire(1, o->x.hi + 9, o->y.hi + 8);
    AddBig(&o->ySpeed, (s16)-GetBig(&o->ySpeed) >> 2);
    ScrollWithMap(o);
    return OffBottomOrTop(o);
}

/* ---- Enemies that fire ---- */

static bool Enemy_Straight(Object *o) { return OffBottomOrTop(o); }

static bool Enemy_DropOnShip(Object *o)
{
    if ((u8)(hShipX.hi + 8) >= o->x.hi && (u8)(hShipX.hi - 0x10) < o->x.hi) {
        SetBig(&o->ySpeed, 0x0280);
        o->sprite = 0x64;
    }
    return OffBottomOrTop(o);
}

/* Dashes ahead leaving smoke, falls back; B does it again and again. */
static bool SideStep(Object *o, u8 afterDash)
{
    if (StartTimer(o)) return OffAnyEdge(o);
    if (o->step == 1) {
        if (--o->timer) return OffAnyEdge(o);
        o->timer = o->param;
        o->step = 2;
        o->ySpeed.hi += 3;
        return OffAnyEdge(o);
    }
    if (o->step == 2) {
        if (!(o->timer & 3)) SpawnExplosion(o->x.hi, o->y.hi, 0, 0xff00);
        if (--o->timer) return OffAnyEdge(o);
        o->timer = o->param;
        o->step = afterDash;
        o->ySpeed.hi -= 3;
        return false; /* the original tests its size here, not its position */
    }
    return OffAnyEdge(o);
}

static bool Enemy_SideStepA(Object *o) { return SideStep(o, 3); }
static bool Enemy_SideStepB(Object *o) { return SideStep(o, 1); }

static bool Enemy_Mine(Object *o)
{
    AddBig(&o->ySpeed, -8);
    if (OffBottomOrTop(o)) return true;
    if (++o->timer == o->param) {
        o->timer = 0;
        SpawnEnemyShot(o->x.hi + 7, o->y.hi + 14, 0x00c0, 0x00c0);
        SpawnEnemyShot(o->x.hi + 7, o->y.hi + 14, -0x00c0, 0x00c0);
    }
    return false;
}

static bool Enemy_Carrier(Object *o)
{
    if (!o->timer) o->timer = o->param;
    if (OffAnyEdge(o)) return true;
    if (!--o->timer) {
        o->timer = o->param;
        SpawnEnemy(ENEMY_SMALL, o->x.hi + 4, o->y.hi + 7, 0);
    }
    return false;
}

static bool Enemy_StopAndFire(Object *o)
{
    if (OffAnyEdge(o)) return true;
    if (StartTimer(o)) return false;
    if (o->step == 1) {
        if (!--o->timer) o->step = 2;
    } else if (!(--o->timer & 7)) {
        EnemyFire(0, o->x.hi + 8, o->y.hi + 6);
    }
    return false;
}

/* Turns to the ship every 7 frames until it is past it. */
static bool Enemy_Seeker(Object *o)
{
    if (o->param && !--o->param) {
        o->param = 7;
        if (hShipY.hi < o->y.hi) {
            o->param = 0;
        } else {
            u8 dx = hShipX.hi > o->x.hi ? hShipX.hi - o->x.hi : o->x.hi - hShipX.hi;
            u8 distance = hShipY.hi - o->y.hi + dx;
            SetBig(&o->ySpeed, AimedSpeed(o->y.hi, hShipY.hi, distance));
            SetBig(&o->xSpeed, AimedSpeed(o->x.hi, hShipX.hi, distance));
        }
    }
    return OffAnyEdge(o);
}

static bool Enemy_FireSpread(Object *o)
{
    if (!StartTimer(o) && !--o->timer) {
        o->timer = o->param;
        EnemyFire(5, o->x.hi + 7, o->y.hi + 8);
    }
    return OffAnyEdge(o);
}

/* Turns sideways, turns back, goes straight up; fires each time. */
static bool TurnAndFire(Object *o, bool negate)
{
    if (!StartTimer(o) && !--o->timer) {
        o->timer = o->param;
        u8 step = o->step++;
        if (step == 1) {
            o->xSpeed = o->ySpeed;
            if (negate) NegateBig(&o->xSpeed);
        }
        if (step == 2) NegateBig(&o->ySpeed);
        if (step == 3) SetBig(&o->xSpeed, 0);
        if (step >= 1 && step <= 3) EnemyFire(5, o->x.hi + 7, o->y.hi + 7);
    }
    return OffAnyEdge(o);
}

static bool Enemy_TurnAndFireA(Object *o) { return TurnAndFire(o, false); }
static bool Enemy_TurnAndFireB(Object *o) { return TurnAndFire(o, true); }

/* Comes to a stop, shakes more and more, jumps `param` pixels sideways, calms down, goes on. */
static bool Enemy_Shaker(Object *o)
{
    if (o->step == 0 || o->step == 2) {
        AddBig(&o->ySpeed, o->step ? 4 : -8);
        if (!GetBig(&o->ySpeed)) o->step = 1;
        return OffBottomOrTop(o);
    }
    if (o->step == 1) {
        o->step = 3;
        return false;
    }
    bool growing = o->step == 3;
    NegateBig(&o->xSpeed);
    o->timer += growing ? 1 : -1;
    u8 reach = o->timer >> 2;
    if (o->timer & 1) {
        o->x.hi -= reach;
        if (!(reach & 3)) o->x.hi--;
    } else {
        o->x.hi += reach;
    }
    if (growing && o->timer == 0x40) {
        o->x.hi += o->param;
        o->step++;
    }
    if (!growing && !o->timer) o->step = 2;
    return false;
}

ObjectRoutine FindObjectRoutine(u16 addr)
{
    switch (addr) {
    case 0x4c64: return Obj_BossPart;
    case 0x4c70: return Obj_Straight;
    case 0x4c7a: return Obj_StraightAnyEdge;
    case 0x4c8e: return Obj_FallingFlame;
    case 0x4cb5: return Obj_Missile;
    case 0x4cdc: return Obj_SpeedingDown;
    case 0x4d03: return Obj_Explosion; /* the original has one for enemies, */
    case 0x4d20: return Obj_Explosion; /* and one for the small ones */
    case 0x4d3d: return Enemy_SwoopUp;
    case 0x4d7e: return Enemy_Trail;
    case 0x4e29: return Enemy_WideTrail;
    case 0x4f0f: return Enemy_TrailCarrier;
    case 0x4fa3: return Enemy_BigDiver;
    case 0x4fd2: return Enemy_Weaver;
    case 0x5034: return Enemy_TurretLeft;
    case 0x50e4: return Enemy_TurretRight;
    case 0x5196: return Enemy_Straight;
    case 0x51a0: return Enemy_BankLeft;
    case 0x5218: return Enemy_BankRight;
    case 0x5290: return Enemy_ZigZag;
    case 0x52bd: return Enemy_HatchA;
    case 0x5376: return Enemy_HatchB;
    case 0x542f: return Enemy_DropOnShip;
    case 0x54ac: return Enemy_PathA;
    case 0x54f3: return Enemy_PathB;
    case 0x5548: return Item_Update;
    case 0x55f8: return Enemy_PathC;
    case 0x563f: return Enemy_PathD;
    case 0x5686: return Enemy_SideStepA;
    case 0x5724: return Enemy_SideStepB;
    case 0x57c2: return Enemy_GroundGun;
    case 0x5816: return Enemy_Mine;
    case 0x5873: return Enemy_Homing;
    case 0x58a3: return Enemy_Carrier;
    case 0x58f2: return Enemy_SwingSide;
    case 0x5940: return Enemy_StopAndFire;
    case 0x59ae: return Enemy_Seeker;
    case 0x5ad7: return Enemy_Sway;
    case 0x5b6f: return Enemy_DiveAndAim;
    case 0x5bdf: return Enemy_SquareA;
    case 0x5cd3: return Enemy_SquareB;
    case 0x5dc7: return Enemy_Brake;
    case 0x5e32: return Enemy_FireSpread;
    case 0x5e8c: return Enemy_TurnAndFireA;
    case 0x5f28: return Enemy_TurnAndFireB;
    case 0x5fce: return Enemy_Shaker;
    }
    return 0;
}
