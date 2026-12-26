/* Tests the fixes of the original's bugs: each scene with its fix off, where the bug must show, and on, where it
 * must not. Needs no ROM: nothing here reads it but the choice of an item.
 *
 * BUILDING.md says how to build it. */
#include "../game/level.h"
#include "../game/objects.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

GameMemory mem;
static u8 no_rom[0x80000];

u8 ReadIo(u8 reg) { (void)reg; return 0; }
void WriteIo(u8 reg, u8 value) { (void)reg; (void)value; }
static int mixed; /* frames that have the menu's new colors or its new letters, but not both */
void WaitFrame(void) { mixed += mem.vram[0][0x1800 + 0x160] != mem.vram[1][0x1800 + 0x160]; }
void RestartGame(void) { exit(2); }
void LevelFrame(bool playing) { (void)playing; }

static int bad;

static void Check(const char *what, int got, int want)
{
    printf("%-58s %3d%s\n", what, got, got == want ? "" : "  WRONG");
    if (got != want) {
        printf("    %d expected\n", want);
        bad = 1;
    }
}

static void Scene(struct Fixes with)
{
    memset(&mem, 0, sizeof mem);
    mem.rom = no_rom;
    fixes = with;
    InitObjects();
    wArmor = ARMOR_FULL;
    hShipX.hi = hShipY.hi = 0x80;
}

static Object *Put(ObjectList *list, u8 x, u8 y, u8 hits)
{
    Object *o = AllocObject(list);
    o->x.hi = x;
    o->y.hi = y;
    o->height = o->width = 8;
    o->hits = hits;
    o->flags = 0;
    o->hitFlash = 1;
    return o;
}

static int Count(u16 at)
{
    int n = 0;
    for (Object *o = ObjectAt(at); o && n < 100; o = NextObject(o)) n++;
    return n;
}

/* Three weak enemies in the blast; those not killed. */
static int BombSpares(bool fixed)
{
    Scene((struct Fixes){.bomb = fixed});
    wShipBlink = 1;
    wBombX = wBombY = 0x60;
    wBombFlash = 0x78;
    for (int i = 0; i < 3; i++) Put(wEnemies, 0x58 + i * 4, 0x60, 1);
    HitObjects();
    return Count(wEnemies->head);
}

/* The first leaves an item at the right; the second is left of it, in the blast. It only takes a hit. */
static int BombMisses(bool fixed)
{
    Scene((struct Fixes){.bomb = fixed});
    wShipBlink = 1;
    wBombX = wBombY = 0x60;
    wBombFlash = 0x78;
    Object *left = Put(wEnemies, 0x40, 0x40, 20);
    Put(wEnemies, 0x70, 0x70, 1)->flags = 2;
    HitObjects();
    return left->hits;
}

/* Armor lost to two shots at once. */
static int TwoShots(bool fixed)
{
    Scene((struct Fixes){.shipHits = fixed});
    Put(wEnemyShots, 0x80, 0x80, 5);
    Put(wEnemyShots, 0x82, 0x80, 7);
    HitObjects();
    return ARMOR_FULL - wArmor;
}

/* A shot that hits, and one far off at the left edge. */
static int FarShot(bool fixed)
{
    Scene((struct Fixes){.shipHits = fixed});
    Put(wEnemyShots, 0x10, 0x80, 7);
    Put(wEnemyShots, 0x80, 0x80, 5);
    HitObjects();
    return ARMOR_FULL - wArmor;
}

/* Ten items, taken away in the order they came: how many are still linked half-way and at the end. */
static int ItemsLeft(bool fixed, int taken)
{
    Object *items[10];
    Scene((struct Fixes){.items = fixed});
    for (int i = 0; i < 10; i++) items[i] = Put(wItems, 0x20, 0x20, 0);
    for (int i = 0; i < taken; i++) FreeObject(items[i], wItems);
    return Count(wItems->head);
}

/* From one item of the title's menu to the next. */
static int Flashes(bool fixed)
{
    enum { TITLE = 6 * 0x4000 - 0x4000, ROWS = 5 * 32 };
    Scene((struct Fixes){.menuFlash = fixed});
    memset(mem.vram, 0, sizeof mem.vram);
    memset(no_rom + TITLE + ROM_MENU_MAPS + ROWS, 1, ROWS);
    memset(no_rom + TITLE + ROM_MENU_ATTRS + ROWS, 1, ROWS);
    mixed = 0;
    DrawMenu(1);
    WaitFrame();
    return mem.vram[0][0x1960] == 1 && mem.vram[1][0x1960] == 1 ? mixed : -1;
}

int main(void)
{
    Check("The bomb, original: spared of 3 weak enemies", BombSpares(false), 2);
    Check("The bomb, fixed", BombSpares(true), 0);
    Check("The bomb after an item, original: hits left of 20", BombMisses(false), 20);
    Check("The bomb after an item, fixed", BombMisses(true), 16);
    Check("Shots of 5 and 7 at once, original: armor lost", TwoShots(false), 7);
    Check("Shots of 5 and 7 at once, fixed", TwoShots(true), 12);
    Check("A shot of 5, one of 7 far off, original: armor lost", FarShot(false), 12);
    Check("A shot of 5, one of 7 far off, fixed", FarShot(true), 5);
    Check("Items on the screen after 6 of 10 went, original", ItemsLeft(false, 6) == 4, false);
    Check("Items on the screen after 6 of 10 went, fixed", ItemsLeft(true, 6), 4);
    Check("Items on the screen after all went, fixed", ItemsLeft(true, 10), 0);
    Check("The title's menu, original: frames of mixed colors", Flashes(false), 1);
    Check("The title's menu, fixed", Flashes(true), 0);
    puts(bad ? "FAILED" : "ALL RIGHT");
    return bad;
}
