/* The boss at the end of each level.
 *
 * A boss is a picture on the map, moved with the scroll registers, with invisible or small objects
 * on top for what can be hit. Each has a chain of states that sets it up a frame at a time, and
 * then its fight. */
#include "level.h"
#include <string.h>

/* ---- The states' variables ---- */

/* Most of them; bosses 3 and 5 only keep X in the same place. */
#define wPhaseX RAM8(0xc520)
#define wBossX RAM8(0xc521)     /* how far from its place in the picture */
#define wPhaseY RAM8(0xc522)
#define wBossY RAM8(0xc523)
#define PART(addr) (&RAM16(addr)) /* the address of a part's object, 0 once it is gone */

#define wBoss1Timer RAM8(0xc527)
#define wBoss2Timer RAM8(0xc529)  /* and boss 8 */
#define wBoss2Move RAM8(0xc52a)
#define wBoss3Timer RAM8(0xc529)
#define wBoss3Guns RAM8(0xc52a)
#define wBoss3Blink RAM8(0xc52b)
#define wBoss4Timer RAM8(0xc52b)  /* and boss 6 */
#define wBoss4Move RAM8(0xc52c)
#define wBoss5Lives RAM8(0xc52c)
#define wBoss5Timer RAM8(0xc52d)
#define wBoss7Timer RAM8(0xc532)

/* ---- What the bosses are made of ---- */

typedef struct {
    u16 slot;           /* where its address goes */
    u8 height, y, yLow; /* the low bytes are its place in the picture, for those that move by it */
    u8 width, x, xLow;
    u8 sprite, hits, timer, flags;
} Part;

typedef struct {
    u8 bank;
    /* Its states: the first one, then the map, the tiles, the palettes one by one, the parts, the fight. */
    u16 start, map, tiles, setup, palette2, palette3, parts, fight;
    u16 spriteTiles;        /* in its own bank */
    u8 mapBank; u16 mapAt;  /* tiles, then attributes */
    u8 tilesBank; u16 tilesAt; bool moreTiles;
    u16 colors; u8 colorBytes;
    u8 loads[4];            /* the order the palettes are loaded in, a state each */
    Part part[8];           /* up to one without a height */
} Boss;

static const Boss bosses[8] = {
    {0x15, 0x7390, 0x73c8, 0x7405, 0x7431, 0x7459, 0, 0x7467, 0x7526, 0x7308, 0x10, 0x7443, 0x0b, 0x7100, false,
     0x7388, 8, {0, 1, 0, 2},
     {{0xc524, 0x10, 0x48, 0x48, 0x08, 0x5c, 0x00, 0x26, 0x80, 0, 0}}},
    {0x12, 0x7b28, 0x7b7b, 0x7bb8, 0x7be4, 0x7c0c, 0, 0x7c1a, 0x7e1b, 0x7a20, 0x12, 0x7220, 0x0e, 0x7100, false,
     0x7b20, 8, {0, 1, 0, 2},
     {{0xc524, 0x10, 0x10, 0x37, 0x18, 0x00, 0x48, 0x26, 0x80, 0, 0}}},
    {0x0f, 0x7a18, 0x7aad, 0x7aea, 0x7b16, 0x7b3e, 0, 0x7b4c, 0x7c9a, 0x7900, 0x0e, 0x547d, 0x0a, 0x7100, false,
     0x7a00, 0x18, {0, 1, 0, 2},
     {{0xc526, 0x18, 0x48, 0x48, 0x18, 0x5c, 0x00, 0x28, 0x80, 0, OBJ_NO_HIT}, /* the core */
      {0xc522, 0x08, 0x3c, 0x3c, 0x08, 0x50, 0x00, 0x26, 0x20, 0, 0},          /* the guns */
      {0xc524, 0x08, 0x3c, 0x3c, 0x08, 0x78, 0x00, 0x27, 0x20, 0, 0}}},
    {0x14, 0x7798, 0x77e7, 0x7824, 0x7850, 0x7879, 0, 0x7887, 0x7a82, 0x76e0, 0x11, 0x7380, 0x0c, 0x7100, false,
     0x7780, 0x18, {2, 1, 0, 0},
     {{0xc524, 0x10, 0x00, 0x4f, 0x08, 0x00, 0x54, 0x26, 0xc0, 0, 0},
      {0xc526, 0x30, 0x00, 0x38, 0x18, 0x00, 0x30, 0x27, 0xc0, 0, OBJ_NO_HIT},
      {0xc528, 0x30, 0x00, 0x38, 0x1e, 0x00, 0x58, 0x27, 0xc0, 0, OBJ_NO_HIT}}},
    {0x0d, 0x7940, 0x7997, 0x79d4, 0x7a00, 0, 0, 0x7a2a, 0x7d80, 0x7810, 0x09, 0x7800, 0x06, 0x7100, false,
     0x7930, 8, {0, 0, 0, 2},
     {{0xc52a, 0x10, 0x58, 0x58, 0x10, 0x68, 0x00, 0x2a, 0x40, 0, 0},     /* the core */
      {0xc522, 0x10, 0x70, 0x70, 0x08, 0x60, 0x00, 0x26, 0x40, 0x00, 0},  /* the guns */
      {0xc524, 0x10, 0x70, 0x70, 0x08, 0x68, 0x00, 0x27, 0x40, 0x04, 0},
      {0xc526, 0x10, 0x70, 0x70, 0x08, 0x70, 0x00, 0x28, 0x40, 0x08, 0},
      {0xc528, 0x10, 0x70, 0x70, 0x08, 0x78, 0x00, 0x29, 0x40, 0x0c, 0}}},
    {0x0c, 0x5b83, 0x5bf5, 0x5c32, 0x5c5e, 0x5c87, 0, 0x5c95, 0x5eba, 0x5a53, 0x13, 0x6f40, 0x0f, 0x7100, false,
     0x5b73, 0x18, {2, 1, 0, 0},
     {{0xc524, 0x20, 0x00, 0x40, 0x28, 0x00, 0x54, 0x26, 0x60, 0, 0},
      {0xc526, 0x20, 0x00, 0x48, 0x28, 0x00, 0x30, 0x27, 0x60, 0, OBJ_NO_HIT},
      {0xc528, 0x20, 0x00, 0x48, 0x28, 0x00, 0x70, 0x27, 0x60, 0, OBJ_NO_HIT}}},
    {0x08, 0x7990, 0x7a18, 0x7a55, 0x7aa4, 0x7acc, 0x7ada, 0x7ae8, 0x7e5b, 0x7810, 0x13, 0x7740, 0x0e, 0x6000, true,
     0x7970, 0x20, {0, 1, 3, 2},
     {{0xc52a, 0x10, 0x10, 0x70, 0x08, 0x00, 0x3a, 0x28, 0x60, 0x02, 0}, /* the four guns */
      {0xc52c, 0x10, 0x10, 0x70, 0x08, 0x00, 0x42, 0x29, 0x60, 0x0a, 0},
      {0xc52e, 0x10, 0x10, 0x70, 0x08, 0x00, 0x7e, 0x2a, 0x60, 0x46, 0},
      {0xc530, 0x10, 0x10, 0x70, 0x08, 0x00, 0x86, 0x2b, 0x60, 0x4e, 0},
      {0xc528, 0x48, 0x48, 0x38, 0x68, 0x00, 0x30, 0x27, 0x80, 0, OBJ_NO_HIT},
      {0xc524, 0x10, 0x10, 0x56, 0x08, 0x00, 0x72, 0x26, 0x80, 0, 0},    /* the two eyes: it's beaten without them */
      {0xc526, 0x10, 0x10, 0x56, 0x08, 0x00, 0x4e, 0x26, 0x80, 0, 0}}},
    {0x05, 0x7b38, 0x7b92, 0x7bcf, 0x7c1e, 0x7c47, 0, 0x7c55, 0x7ec2, 0x79c0, 0x14, 0x6ee0, 0x0a, 0x4000, true,
     0x7b20, 0x18, {2, 1, 0, 0},
     {{0xc524, 0x10, 0x00, 0x62, 0x10, 0x00, 0x5c, 0x26, 0xf0, 0, OBJ_NO_HIT},
      {0xc526, 0x40, 0x00, 0x38, 0x58, 0x00, 0x38, 0x27, 0xf0, 0, OBJ_NO_HIT}}},
};

/* How the sprites are made: where, the number of tiles, and for each Y, X, tile, attributes. */
typedef struct { u8 boss, at, count, tile[6][4]; } BossSprite;
static const BossSprite sprites[] = {
    {1, 0x00, 1, {{0, 0, 0x60, 0x0a}}},
    {2, 0x00, 3, {{0, 0, 0x60, 0x0a}, {0, 8, 0x62, 0x0a}, {0, 16, 0x64, 0x0a}}},
    {3, 0x00, 1, {{0, 0, 0x6c, 0x28}}},
    {3, 0x20, 1, {{0, 0, 0x6c, 0x08}}},
    {3, 0x40, 6, {{0, 0, 0x60, 0x09}, {0, 8, 0x62, 0x09}, {0, 16, 0x64, 0x09},
                  {16, 0, 0x66, 0x09}, {16, 8, 0x68, 0x09}, {16, 16, 0x6a, 0x09}}},
    {4, 0x00, 1, {{0, 0, 0x60, 0x0a}}},
    {4, 0x20, 1, {{0, 0, 0x62, 0x0a}}},
    {5, 0x00, 1, {{0, 0, 0x60, 0x09}}},
    {5, 0x20, 1, {{0, 0, 0x62, 0x09}}},
    {5, 0x40, 1, {{0, 0, 0x64, 0x09}}},
    {5, 0x60, 1, {{0, 0, 0x66, 0x09}}},
    {5, 0x80, 2, {{0, 0, 0x68, 0x8d}, {0, 8, 0x6a, 0x8d}}},
    {6, 0x00, 4, {{0, 1, 0x60, 0x0a}, {0, 9, 0x62, 0x0a}, {0, 16, 0x64, 0x0a}, {0, 24, 0x66, 0x0a}}},
    {6, 0x20, 1, {{0, 0, 0x6c, 0x0a}}},
    {7, 0x00, 2, {{0, 0, 0x60, 0x0a}, {0, 8, 0x62, 0x0a}}},
    {7, 0x20, 1, {{0, 0, 0x64, 0x0a}}},
    {7, 0x40, 1, {{0, 0, 0x66, 0x28}}},
    {7, 0x60, 1, {{0, 0, 0x68, 0x28}}},
    {7, 0x80, 1, {{0, 0, 0x6a, 0x08}}},
    {7, 0xa0, 1, {{0, 0, 0x6c, 0x08}}},
    {8, 0x00, 2, {{0, 0, 0x60, 0x09}, {0, 8, 0x62, 0x09}}},
    {8, 0x20, 1, {{0, 0, 0x64, 0x0a}}},
};

/* ---- Setting one up ---- */

static void Start(const Boss *b, int number)
{
    ClearStateVars();
    switch (number) {
    case 2: wBoss2Timer = 1; break;
    case 3: wBoss3Guns = 2; break;
    case 4: case 6: wBoss4Timer = 1; wBossX = -2; break;
    case 8: wBoss2Timer = 1; wBossX = -2; break;
    }
    memcpy(wBossTiles, Rom(b->bank, b->spriteTiles), 0x100);
    for (unsigned i = 0; i < sizeof sprites / sizeof *sprites; i++) {
        const BossSprite *s = &sprites[i];
        if (s->boss != number) continue;
        wBossSprites[s->at] = s->count;
        memcpy(wBossSprites + s->at + 1, s->tile, s->count * 4);
    }
}

static void ShowMap(const Boss *b)
{
    for (int bank = 1; bank >= 0; bank--) {
        memcpy(wScreenBuffer, Rom(b->mapBank, b->mapAt + bank * 0x400), 0x400);
        ShowBuffer(bank);
    }
}

static void ShowTiles(const Boss *b)
{
    const u8 *p = CopyBlocksInFrames(0, 0x9000, Rom(b->tilesBank, b->tilesAt), 2);
    if (b->moreTiles) CopyBlocksInFrames(0, 0x8800, p, 2);
}

static void SetUp(const Boss *b, int number)
{
    memcpy(wPalette, Rom(b->bank, b->colors), b->colorBytes);
    wStateVars[0] = 0;
    if (number == 5) {
        memcpy(wPalette + 0x10, Rom(b->bank, b->colors + 8), 8);
        return;
    }
    wScrollY = 0;
    wScrollX = 4;
}

static void AddParts(const Boss *b)
{
    enum { ROUTINE_BOSS_PART = 0x4c64 };
    for (const Part *p = b->part; p < b->part + 8 && p->height; p++) {
        Object *o = AllocObject(wBossParts);
        *PART(p->slot) = AddressOf(o);
        if (!o) continue;
        o->height = p->height;
        o->y = (Big){p->y, p->yLow};
        SetBig(&o->ySpeed, 0);
        o->width = p->width;
        o->x = (Big){p->x, p->xLow};
        SetBig(&o->xSpeed, 0);
        o->sprite = p->sprite;
        o->hits = p->hits;
        o->timer = p->timer;
        o->step = o->score = o->param = 0;
        SetRoutine(o, ROUTINE_BOSS_PART);
        o->hitFlash = 1;
        o->flags = p->flags;
    }
}

/* ---- What the fights share ---- */

static bool IsDead(u16 slot) { return ObjectAt(RAM16(slot))->hits == 0; }

static void FreePart(u16 slot)
{
    wObjectToFree = RAM16(slot);
    if (!wObjectToFree) return;
    FreeBossObject();
    RAM16(slot) = 0;
}

/* Frees a part when it is shot down; true if it was now. */
static bool FreeIfDead(u16 slot)
{
    if (!RAM16(slot) || !IsDead(slot)) return false;
    FreePart(slot);
    return true;
}

/* All the parts gone: it blows up. */
static void Beaten(u16 firstSlot, int parts)
{
    for (int i = 0; i < parts; i++) FreePart(firstSlot + i * 2);
    WriteIo(IO_SCY, wScrollY);
    WriteIo(IO_SCX, wScrollX);
    WriteIo(IO_LCDC, ReadIo(IO_LCDC) & ~0x08);
    wStateVars[1] = 0x70; /* where: see State_BossExplodes */
    wStateVars[2] = 0x40;
    wStateVars[3] = 0x08;
    wStateVars[4] = 0x10;
    SetState(STATE_NOTHING);
    wScriptRunning = 1;
}

/* The parts go where the boss is. */
static void MoveParts(u16 firstSlot, int parts)
{
    for (int i = 0; i < parts; i++) {
        Object *o = ObjectAt(RAM16(firstSlot + i * 2));
        if (!o) continue;
        o->x.hi = wBossX + o->x.lo;
        o->y.hi = wBossY + o->y.lo;
    }
}

static void MoveBoss(u16 firstSlot, int parts)
{
    wScrollX = -wBossX;
    wScrollY = -wBossY;
    MoveParts(firstSlot, parts);
}

static void FireFrom(u8 pattern, u8 x, u8 y) { EnemyFire(pattern, wBossX + x, wBossY + y); }
static void AimFrom(u8 x, u8 y) { EnemyFireAtShip(wBossX + x, wBossY + y); }

/* The palette of a sprite's tiles: it changes when the boss can be hit. */
static void SetSpriteColor(u8 at, int tiles, u8 color)
{
    for (int i = 0; i < tiles; i++) wBossSprites[at + 4 + i * 4] = color;
}

/* Each move lasts until its timer runs out; the timer starts in its first frame. */
static void NextMove(u8 *timer, u8 *move)
{
    if (!--*timer) ++*move;
}
static void StartTimer(u8 *timer, u8 frames)
{
    if (!*timer) *timer = frames;
}

/* ---- 1, Ekans Desert ---- */

static void Boss1Fight(void)
{
    enum { PATH_Y = 0x7328, PATH_X = 0x7348 };
    wScrollX = *Rom(0x15, PATH_X + (++wPhaseX >> 1 & 0x3f)) - 0x18;
    wBossX = -wScrollX;
    wScrollY = *Rom(0x15, PATH_Y + (--wPhaseY >> 3 & 0x1f)) - 0x10;
    wBossY = -wScrollY;
    Object *o = ObjectAt(*PART(0xc524));
    o->x.hi = wBossX + 0x5c;
    o->y.hi = wBossY + 0x61;

    wBoss1Timer--;
    if (!(wBoss1Timer & 0x1f)) {
        FireFrom(5, 0x72, 0x64);
        FireFrom(5, 0x4a, 0x64);
    }
    if (!((wBoss1Timer + 0x10) & 0x1f)) {
        FireFrom(5, 0x86, 0x60);
        FireFrom(5, 0x36, 0x60);
    }
    if (IsDead(0xc524)) Beaten(0xc524, 1);
}

/* ---- 2, Kenhull Badlands, and 8, Planet Cephei: open, fly around, close ---- */

static void FlyAround(u8 bank, u8 speed, u8 x, u8 y)
{
    enum { PATH = 0x7ae0 }; /* the same place for both */
    wPhaseX += speed;
    wBossX = *Rom(bank, PATH + (wPhaseX >> 1 & 0x3f)) + x;
    wPhaseY += speed;
    wBossY = *Rom(bank, PATH + (wPhaseY >> 2 & 0x3f)) + y;
}

static void Boss2Aim(void)
{
    if (!(hFrame & 0x1f)) AimFrom(0x38, 0x50);
    else if (!((hFrame ^ 0x10) & 0x1f)) AimFrom(0x68, 0x50);
}

static void Boss2Rain(void)
{
    if (hFrame & 7) return;
    u8 random = (ReadIo(IO_DIV) >> 1 & 0x38) >> 1;
    EnemyFire(5, ((hFrame & 8) * 4 + random) * 2 + 0x28, 0x30);
}

static void Boss2Fight(void)
{
    NextMove(&wBoss2Timer, &wBoss2Move);
    switch (wBoss2Move) {
    case 1: case 3:
        StartTimer(&wBoss2Timer, 0x1f);
        ObjectAt(*PART(0xc524))->flags = 0;
        SetSpriteColor(0, 3, (hFrame & 1) + 9);
        FlyAround(0x12, 1, 8, 0);
        break;
    case 2:
        StartTimer(&wBoss2Timer, 0xbf);
        Boss2Aim();
        SetSpriteColor(0, 3, 0x0a);
        FlyAround(0x12, 2, 8, 0);
        break;
    case 4:
        StartTimer(&wBoss2Timer, 0xbf);
        Boss2Rain();
        SetSpriteColor(0, 3, 9);
        ObjectAt(*PART(0xc524))->flags = OBJ_NO_HIT;
        break;
    default: /* over again */
        StartTimer(&wBoss2Timer, 1);
        wBoss2Move = 0;
        break;
    }
    MoveBoss(0xc524, 2);
    if (IsDead(0xc524)) Beaten(0xc524, 2);
}

/* Three pairs of guns in turn. */
static void Boss8Aim(void)
{
    enum { GUNS = 0x7e69 };
    int pair = hFrame >> 4 & 3;
    if (hFrame & 15 || !pair) return;
    const u8 *gun = Rom(5, GUNS + (pair - 1) * 4);
    AimFrom(gun[0], gun[1]);
    AimFrom(gun[2], gun[3]);
}

static void Boss8Fire(void)
{
    if (hFrame & 3) return;
    FireFrom(0, 0x5b, 0x83);
    FireFrom(0, 0x6d, 0x83);
}

static void Boss8Fight(void)
{
    NextMove(&wBoss2Timer, &wBoss2Move);
    switch (wBoss2Move) {
    case 1: case 3:
        StartTimer(&wBoss2Timer, 0x3f);
        Boss8Aim();
        ObjectAt(*PART(0xc524))->flags = 0;
        SetSpriteColor(0, 2, (hFrame & 1) + 9);
        FlyAround(5, 1, -0x08, -0x18);
        break;
    case 2:
        StartTimer(&wBoss2Timer, 0xff);
        Boss8Aim();
        SetSpriteColor(0, 2, 0x0a);
        FlyAround(5, 2, -0x06, -0x18);
        break;
    case 4:
        StartTimer(&wBoss2Timer, 0x3f);
        Boss8Aim();
        Boss8Fire();
        SetSpriteColor(0, 2, 9);
        ObjectAt(*PART(0xc524))->flags = OBJ_NO_HIT;
        break;
    default:
        StartTimer(&wBoss2Timer, 1);
        wBoss2Move = 0;
        break;
    }
    MoveBoss(0xc524, 2);
    if (IsDead(0xc524)) Beaten(0xc524, 2);
}

/* ---- 3, Lewap Forest: two guns, then the core ---- */

static void Boss3CheckGun(u16 slot)
{
    if (!FreeIfDead(slot) || --wBoss3Guns) return;
    SetSpriteColor(0x40, 6, 0x0d);
    ObjectAt(*PART(0xc526))->flags = 0;
    wBoss3Blink = 0x20;
}

static void Boss3Fight(void)
{
    if (wBoss3Blink) SetSpriteColor(0x40, 6, --wBoss3Blink & 2 ? 9 : 0x0d);
    Boss3CheckGun(0xc522);
    Boss3CheckGun(0xc524);

    wBoss3Timer--;
    if (!(wBoss3Timer & 0x3f)) {
        EnemyFireAtShip(wBossX + 0x7e, 0x70);
        EnemyFireAtShip(wBossX + 0x4e, 0x70);
    }
    if (!wBoss3Guns) {
        if (!wBoss3Timer) wBoss3Blink = 0x20;
        if ((wBoss3Timer & 0xf1) == 0xe0) EnemyFire(6, 0x64, 0x74);
    }
    if (IsDead(0xc526)) Beaten(0xc522, 3);
}

/* ---- 4, Bern Jungle, and 6, Giel Glacial Park: a list of moves ---- */

typedef struct { enum { AGAIN, RIGHT, LEFT, WAIT, DROP, RISE } move; u8 frames; } Move;

static void Boss4Fight(const Move *moves, u8 gunX)
{
    NextMove(&wBoss4Timer, &wBoss4Move);
    const Move *m = &moves[wBoss4Move];
    StartTimer(&wBoss4Timer, m->frames);
    switch (m->move) {
    case RIGHT: case LEFT:
        wBossX += m->move == RIGHT ? 1 : -1;
        if (wBossX & 7) break;
        FireFrom(5, gunX, 0x58);
        FireFrom(5, gunX + 8, 0x58);
        break;
    case WAIT: break;
    case DROP: wBossY += 4; break;
    case RISE: if (!--wBossY) wBoss4Timer = 1; break;
    case AGAIN: wBoss4Move = 0; break;
    }
    MoveBoss(0xc524, 3);
    if (IsDead(0xc524)) Beaten(0xc524, 3);
}

static const Move boss4Moves[] = {
    {AGAIN, 1}, {RIGHT, 0x2f}, {WAIT, 0x0f}, {DROP, 0x1b}, {RISE, 0x6f}, {LEFT, 0x2f}, {WAIT, 0x0f}, {DROP, 0x1b},
    {RISE, 0x6f}, {AGAIN, 1},
};
#define DIVE {WAIT, 0x2f}, {DROP, 0x1b}, {WAIT, 0x0f}
static const Move boss6Moves[] = {
    {AGAIN, 1}, {RIGHT, 0x17}, DIVE, {LEFT, 0x17}, {RISE, 0x6f}, DIVE, {RIGHT, 0x17}, {RISE, 0x6f}, {LEFT, 0x17}, DIVE,
    {RIGHT, 0x17}, {RISE, 0x6f}, DIVE, {LEFT, 0x17}, {RISE, 0x6f}, {AGAIN, 1},
};

/* ---- 5, Ma'akai Volcano, and 7, Notav Space Quadrant: guns that open and close ---- */

/* The timer goes by twos. The gun opens, fires, closes; its tiles are in the sprites' first 16,
 * `tile` the first of its own. */
static void UpdateGun(u16 slot, u8 tile, u8 bank, const u16 pictures[5])
{
    Object *o = ObjectAt(RAM16(slot));
    if (!o) return;
    o->timer += 2;
    int picture = -1;
    switch (o->timer) {
    case 0x10: case 0x90: picture = 1; break;
    case 0x20: case 0x80: picture = 2; break;
    case 0x30: case 0x70: picture = 3; break;
    case 0x40: picture = 4; break;
    case 0x50:
        EnemyFire(0, o->x.hi + 3, o->y.hi + 4);
        EnemyFireAtShip(o->x.hi + 3, o->y.hi + 4);
        break;
    case 0xa0: picture = 0; break;
    }
    if (picture >= 0) {
        u8 *to = wBossTiles + tile * 16;
        const u8 *from = Rom(bank, pictures[picture]);
        memcpy(to, from, 0x10);
        memcpy(to + 0x10, bank == 6 ? from : from + 0x10, 0x10); /* boss 5's are one tile, twice */
    }
    FreeIfDead(slot);
}

static void Boss5Move(void)
{
    enum { PATH = 0x7910 };
    static const struct { u16 slot; u8 x; } parts[5] = {
        {0xc52a, 0x68}, {0xc522, 0x60}, {0xc524, 0x68}, {0xc526, 0x70}, {0xc528, 0x78}
    };
    wScrollY = 0;
    wScrollX = *Rom(0x0d, PATH + (++wPhaseX >> 2 & 0x1f));
    wBossX = -wScrollX;
    for (int i = 0; i < 5; i++) {
        Object *o = ObjectAt(RAM16(parts[i].slot));
        if (o) o->x.hi = wBossX + parts[i].x;
    }
}

static void Boss5Fight(void)
{
    static const u16 pictures[5] = {0x7770, 0x7780, 0x7790, 0x77a0, 0x77b0};
    Boss5Move();
    if (!(--wBoss5Timer & 0x67)) {
        EnemyFireAtShip(wBossX + 0x3a, 0x5c);
        EnemyFireAtShip(wBossX + 0xa2, 0x5c);
    }
    for (int i = 0; i < 4; i++) UpdateGun(0xc522 + i * 2, i * 2, 6, pictures);

    /* The core takes four times its hits, and looks worse each time. */
    if (!IsDead(0xc52a)) return;
    ObjectAt(*PART(0xc52a))->hits = 0x40;
    if (++wBoss5Lives == 4) {
        Beaten(0xc522, 5);
        return;
    }
    WaitVBlank();
    CopyBlocks(0, 0x9000, Rom(6, 0x7900 + wBoss5Lives * 0x100), 16);
}

static void Boss7Fight(void)
{
    enum { PATH_Y = 0x7910, PATH_X = 0x7930 };
    static const u16 pictures[5] = {0x7870, 0x7870, 0x7890, 0x78b0, 0x78d0};
    for (int i = 0; i < 4; i++) UpdateGun(0xc52a + i * 2, 6 + i * 2, 8, pictures);

    wScrollX = *Rom(8, PATH_X + (++wPhaseX >> 1 & 0x3f)) - 0x18;
    wBossX = -wScrollX;
    wScrollY = *Rom(8, PATH_Y + (--wPhaseY >> 3 & 0x1f));
    wBossY = -wScrollY;
    MoveParts(0xc524, 7);

    wBoss7Timer--;
    /* The two eyes. Freeing one starts the original's count again, so it looks at more of the
     * parts then; that changes nothing, as only the eyes can lose hits. */
    int left = 2;
    for (u16 slot = 0xc524; left; slot += 2, left--)
        if (FreeIfDead(slot)) left = 2;
    if (!*PART(0xc524) && !*PART(0xc526)) Beaten(0xc524, 7);
}

/* ---- */

static void Fight(int number)
{
    switch (number) {
    case 1: Boss1Fight(); break;
    case 2: Boss2Fight(); break;
    case 3: Boss3Fight(); break;
    case 4: Boss4Fight(boss4Moves, 0x50); break;
    case 5: Boss5Fight(); break;
    case 6: Boss4Fight(boss6Moves, 0x60); break;
    case 7: Boss7Fight(); break;
    case 8: Boss8Fight(); break;
    }
}

bool RunBossState(uint32_t state)
{
    u16 addr = state;
    for (int i = 0; i < 8; i++) {
        const Boss *b = &bosses[i];
        if (state >> 16 != b->bank) continue;
        int number = i + 1;
        u16 next = 0;
        if (addr == b->start) {
            Start(b, number);
            next = b->map;
        } else if (addr == b->map) {
            ShowMap(b);
            next = b->tiles;
        } else if (addr == b->tiles) {
            ShowTiles(b);
            next = b->setup;
        } else if (addr == b->setup) {
            SetUp(b, number);
            wPaletteToLoad = b->loads[0];
            next = b->palette2 ? b->palette2 : b->parts;
        } else if (addr == b->palette2) {
            wPaletteToLoad = b->loads[1];
            next = b->palette3 ? b->palette3 : b->parts;
        } else if (addr == b->palette3) {
            wPaletteToLoad = b->loads[2];
            next = b->parts;
        } else if (addr == b->parts) {
            wPaletteToLoad = b->loads[3];
            AddParts(b);
            if (number == 5) Boss5Move();
            next = b->fight;
        } else if (addr == b->fight) {
            Fight(number);
            return true;
        } else {
            return false;
        }
        SetState(STATE(b->bank, next));
        return true;
    }
    return false;
}
