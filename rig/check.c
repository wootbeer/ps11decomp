/* Compares the C of game/ with the original, call by call.
 *
 * While the original plays, each routine of the table below is caught as it starts: all of
 * memory is copied. When it ends, the C runs on that copy, and what the two left in memory
 * and wrote to the hardware must be the same, byte for byte. Interrupts wait meanwhile. The C
 * reads from the hardware what the original read.
 *
 * Not compared: the stack below the call, and $ffa6-$ffaa, bytes the assembly uses to pass
 * what are parameters and local variables in C.
 */
#include "check.h"
#include "../game/objects.h"
#include <Core/gb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern GB_gameboy_t *gb;

GameMemory mem;

typedef struct { uint8_t b, c, d, e; uint16_t hl; } Regs;

/* ---- The routines: what the assembly has in registers, handed to the C ---- */

#define T0 mem.hram[0x26]
#define T1 mem.hram[0x27]
#define CALL(name, code) static void Run_##name(const Regs *r) { (void)r; code; }
static ObjectList *ListAt(uint16_t a) { return LIST(a); }

CALL(InitObjects, InitObjects())
CALL(FreeBossObject, FreeBossObject())
CALL(FreeObject, FreeObject(ObjectAt(r->hl), ListAt(r->d << 8 | r->e)))
CALL(SpawnItem, SpawnItem(ObjectAt(r->hl - 0x18)))
CALL(KillEnemy, KillEnemy(ObjectAt(r->hl)))
CALL(UpdateObjects, UpdateObjects())
CALL(SpawnEnemyShot, SpawnEnemyShot(T1, T0, r->d << 8 | r->e, r->b << 8 | r->c))
CALL(EnemyFireAtShip, EnemyFireAtShip(T1, T0))
CALL(EnemyFire, EnemyFire(r->e, T1, T0))
CALL(AllocPlayerShot, AllocObject(wPlayerShots))
CALL(AllocEnemyShot, AllocObject(wEnemyShots))
CALL(AllocEnemy, AllocObject(wEnemies))
CALL(AllocItem, AllocObject(wItems))
CALL(AllocBossPart, AllocObject(wBossParts))
CALL(AllocExplosion, AllocObject(wSmallExplosions))
CALL(SpawnExplosion, SpawnExplosion(r->d, r->e, r->b << 8 | r->c, r->hl))
CALL(SpawnEnemy, SpawnEnemy(r->c, r->d, r->e, r->b))
CALL(ResetShip, ResetShip())
CALL(NewGame, NewGame())
CALL(DrawBombGfx, DrawBombGfx())
CALL(BombFlash, BombFlash())
CALL(UpdateShip, UpdateShip())
CALL(DrawShip, DrawShip())
CALL(DrawStatusBar, DrawStatusBar())
CALL(UpdateBomb, UpdateBomb())
CALL(DropBomb, DropBomb())
CALL(FireWeapon, FireWeapon())

/* The sound to play is in A. */
static uint8_t reg_a;
static void Run_PlaySfx(const Regs *r) { (void)r; PlaySfx(reg_a); }

typedef struct {
    uint8_t bank;
    uint16_t addr;
    const char *name;
    void (*run)(const Regs *);
    unsigned long calls, bad;
} Routine;

#define R(bank, addr, name) {bank, addr, #name, Run_##name, 0, 0}
#define O(addr) {2, addr, NULL, NULL, 0, 0}
static Routine routines[] = {
    R(0, 0x0063, SpawnExplosion), R(0, 0x1110, SpawnEnemy),
    R(1, 0x500a, ResetShip), R(1, 0x5041, NewGame), R(1, 0x532a, DrawBombGfx), R(1, 0x5366, BombFlash),
    R(1, 0x53bf, UpdateShip), R(1, 0x54f9, DrawShip), R(1, 0x589b, DrawStatusBar),
    R(1, 0x593b, UpdateBomb), R(1, 0x59eb, DropBomb), R(1, 0x5a52, FireWeapon),
    R(2, 0x4182, EnemyFire), R(2, 0x4243, InitObjects), R(2, 0x42ac, FreeBossObject),
    R(2, 0x42b8, FreeObject), R(2, 0x4336, SpawnItem), R(2, 0x43ad, KillEnemy), R(2, 0x4454, UpdateObjects),
    R(2, 0x4ab4, SpawnEnemyShot), R(2, 0x4af4, EnemyFireAtShip),
    R(2, 0x4c14, AllocPlayerShot), R(2, 0x4c19, AllocEnemyShot), R(2, 0x4c1e, AllocEnemy),
    R(2, 0x4c23, AllocItem), R(2, 0x4c28, AllocBossPart), R(2, 0x4c2d, AllocExplosion),
    R(0x1e, 0x4c4f, PlaySfx),
    /* Objects' own: they end by jumping to ObjectDone or ExplosionDone, carry set to be removed. */
    O(0x4c64), O(0x4c70), O(0x4c7a), O(0x4c8e), O(0x4cb5), O(0x4cdc), O(0x4d03), O(0x4d20), O(0x4d3d),
    O(0x4d7e), O(0x4e29), O(0x4f0f), O(0x4fa3), O(0x4fd2), O(0x5034), O(0x50e4), O(0x5196), O(0x51a0),
    O(0x5218), O(0x5290), O(0x52bd), O(0x5376), O(0x542f), O(0x54ac), O(0x54f3), O(0x5548), O(0x55f8),
    O(0x563f), O(0x5686), O(0x5724), O(0x57c2), O(0x5816), O(0x5873), O(0x58a3), O(0x58f2), O(0x5940),
    O(0x59ae), O(0x5ad7), O(0x5b6f), O(0x5bdf), O(0x5cd3), O(0x5dc7), O(0x5e32), O(0x5e8c), O(0x5f28),
    O(0x5fce),
};
enum { ROUTINES = sizeof routines / sizeof *routines, OBJECT_DONE = 0x44e5, EXPLOSION_DONE = 0x4470 };

/* ---- The hardware registers ---- */

typedef struct { uint8_t reg, value; } Io;
enum { LOG = 65536 };
static Io reads[LOG], writes[LOG], c_writes[LOG];
static unsigned read_count, write_count, c_read_at, c_read_end, c_write_count;
static bool c_read_failed;

uint8_t ReadIo(uint8_t reg)
{
    for (; c_read_at < c_read_end; c_read_at++)
        if (reads[c_read_at].reg == reg) return reads[c_read_at++].value;
    c_read_failed = true;
    return 0;
}

void WriteIo(uint8_t reg, uint8_t value)
{
    if (c_write_count < LOG) c_writes[c_write_count++] = (Io){reg, value};
}

void check_read(uint16_t a, uint8_t v)
{
    if (a >= 0xff00 && a < 0xff80 && read_count < LOG) reads[read_count++] = (Io){a, v};
}

void check_write(uint16_t a, uint8_t v)
{
    if (a < 0xff00 || a >= 0xff80 || a == 0xff70 || a == 0xff4f) return; /* these pick a bank */
    if (a == 0xff40 && write_count && writes[write_count - 1].reg == 0x40) write_count--; /* SameBoy tells of these twice */
    if (write_count < LOG) writes[write_count++] = (Io){a, v};
}

/* ---- Calls ---- */

typedef struct {
    Routine *routine;
    GameMemory before;
    Regs regs;
    uint8_t a;
    uint16_t sp, ret;
    unsigned read_at, write_at;
} Call;

static Call calls[16];
static int depth;
static bool on, ime, ended;
static uint8_t *covered;
static unsigned long total_bad;
static const uint8_t *rom;
static uint8_t *ram, *vram, *hram, *oam;
static signed char routine_at[0x20][0x8000];

static void copy_memory(GameMemory *m)
{
    m->rom = rom;
    memcpy(m->vram, vram, sizeof m->vram);
    memcpy(m->wram, ram, sizeof m->wram);
    memcpy(m->hram, hram, 0x7f);
    memcpy(m->oam, oam, sizeof m->oam);
}

void check_start(uint8_t *cov)
{
    size_t size;
    rom = GB_get_direct_access(gb, GB_DIRECT_ACCESS_ROM, &size, NULL);
    ram = GB_get_direct_access(gb, GB_DIRECT_ACCESS_RAM, &size, NULL);
    vram = GB_get_direct_access(gb, GB_DIRECT_ACCESS_VRAM, &size, NULL);
    hram = GB_get_direct_access(gb, GB_DIRECT_ACCESS_HRAM, &size, NULL);
    oam = GB_get_direct_access(gb, GB_DIRECT_ACCESS_OAM, &size, NULL);
    covered = cov;
    memset(routine_at, -1, sizeof routine_at);
    for (int i = 0; i < ROUTINES; i++) routine_at[routines[i].bank][routines[i].addr] = i;
    on = true;
}

static uint8_t rom_bank(uint16_t a)
{
    uint16_t bank = 0;
    if (a >= 0x4000) GB_get_direct_access(gb, GB_DIRECT_ACCESS_ROM, NULL, &bank);
    return bank & 0x1f;
}

static int differences(const char *what, unsigned base, const uint8_t *was, const uint8_t *c,
                       const uint8_t *asm_, unsigned n, bool print)
{
    int bad = 0;
    for (unsigned i = 0; i < n; i++) {
        if (c[i] == asm_[i]) continue;
        if (print && bad < 12) printf("    %s%04x: was %02x, the C %02x, the original %02x\n", what, base + i, was[i], c[i], asm_[i]);
        bad++;
    }
    return bad;
}

static int compare_memory(const Call *k, const GameMemory *after, bool print)
{
    int bad = 0;
    static const char *banks[8] = {"", "1:", "2:", "3:", "4:", "5:", "6:", "7:"};
    const GameMemory *b = &k->before;
    if (!memcmp(mem.vram, after->vram, sizeof mem.vram) && !memcmp(mem.wram, after->wram, sizeof mem.wram)
        && !memcmp(mem.hram, after->hram, 0x7f) && !memcmp(mem.oam, after->oam, sizeof mem.oam)) return 0;
    for (int i = 0; i < 2; i++)
        bad += differences(i ? "vram 1:" : "vram 0:", 0x8000, b->vram[i], mem.vram[i], after->vram[i], 0x2000, print);
    for (int i = 0; i < 8; i++)
        bad += differences(banks[i], i ? 0xd000 : 0xc000, b->wram[i], mem.wram[i], after->wram[i], 0x1000, print);
    bad += differences("", 0xff80, b->hram, mem.hram, after->hram, 0x7f, print);
    bad += differences("", 0xfe00, b->oam, mem.oam, after->oam, sizeof mem.oam, print);
    return bad;
}

static void finish(Call *k, bool carry)
{
    static GameMemory after;
    Routine *t = k->routine;
    copy_memory(&after);
    mem = k->before;
    c_read_at = k->read_at;
    c_read_end = read_count;
    c_write_count = 0;
    c_read_failed = false;
    bool removed = carry;
    if (t->run) {
        reg_a = k->a;
        t->run(&k->regs);
    } else {
        removed = FindObjectRoutine(t->addr)(ObjectAt(k->regs.hl - 0x14));
    }
    memcpy(mem.hram + 0x26, after.hram + 0x26, 5);
    if (k->sp > 0xc140 && k->sp <= 0xc1a0) memcpy(mem.wram[0] + 0x140, after.wram[0] + 0x140, k->sp - 0xc140);

    unsigned n = write_count - k->write_at;
    bool io = n == c_write_count && !memcmp(writes + k->write_at, c_writes, n * sizeof(Io)) && !c_read_failed;
    t->calls++;
    if (!compare_memory(k, &after, false) && io && removed == carry) return;
    total_bad++;
    if (t->bad++ >= 3) return;
    printf("DIFFERENT: %x:%04x %s, call %lu\n", t->bank, t->addr, t->name ? t->name : "(object)", t->calls);
    printf("    a=%02x bc=%02x%02x de=%02x%02x hl=%04x\n", k->a, k->regs.b, k->regs.c, k->regs.d, k->regs.e, k->regs.hl);
    if (removed != carry) printf("    removed: the C %d, the original %d\n", removed, carry);
    if (!io) printf("    hardware: %u writes, the original %u%s\n", c_write_count, n, c_read_failed ? "; read what the original didn't" : "");
    if (!io)
        for (unsigned i = 0; i < 6; i++)
            printf("    %02x=%02x, the original %02x=%02x\n", c_writes[i].reg, c_writes[i].value, writes[k->write_at + i].reg, writes[k->write_at + i].value);
    compare_memory(k, &after, true);
}

void check_exec(uint16_t addr, uint8_t op)
{
    (void)op;
    if (!on) return;
    uint8_t bank = 0xff;
    while (depth) {
        Call *k = &calls[depth - 1];
        bool done = k->routine->run ? addr == k->ret && gb->sp == k->sp + 2
                                    : gb->sp == k->sp && (addr == OBJECT_DONE || addr == EXPLOSION_DONE);
        if (!done) break;
        depth--;
        finish(k, gb->af & GB_CARRY_FLAG);
        if (!depth) {
            gb->ime = ime;
            ended = true;
            read_count = write_count = 0;
        }
    }
    if (addr >= 0x8000) return;
    bank = rom_bank(addr);
    if (depth) covered[addr < 0x4000 ? addr : bank * 0x4000 + addr - 0x4000] = 1;
    int i = routine_at[bank][addr];
    if (i < 0) return;
    if (depth == 16) { printf("calls too deep\n"); exit(1); }
    if (!depth) {
        ime = gb->ime;
        gb->ime = false;
        read_count = write_count = 0;
    }
    Call *k = &calls[depth++];
    k->routine = &routines[i];
    k->regs = (Regs){gb->bc >> 8, gb->bc, gb->de >> 8, gb->de, gb->hl};
    k->a = gb->af >> 8;
    k->sp = gb->sp;
    k->ret = ram[gb->sp - 0xc000] | ram[gb->sp - 0xc000 + 1] << 8;
    k->read_at = read_count;
    k->write_at = write_count;
    copy_memory(&k->before);
    covered[addr < 0x4000 ? addr : bank * 0x4000 + addr - 0x4000] = 1;
}

bool check_report(void)
{
    unsigned long n = 0;
    int never = 0;
    for (int i = 0; i < ROUTINES; i++) {
        Routine *t = &routines[i];
        n += t->calls;
        if (!t->calls) {
            printf("%s %x:%04x", never++ ? "," : "not called:", t->bank, t->addr);
            if (t->name) printf(" %s", t->name);
        }
        else if (t->bad) printf("%x:%04x %s: %lu of %lu calls DIFFERENT\n", t->bank, t->addr, t->name ? t->name : "", t->bad, t->calls);
    }
    if (never) printf("\n");
    printf("%lu calls compared in %d routines, %lu different\n", n, ROUTINES - never, total_bad);
    return !total_bad;
}

/* ---- Made-up scenes: what play seldom or never gets to ---- */

static unsigned rnd_state;
static unsigned rnd(unsigned n)
{
    rnd_state ^= rnd_state << 13; rnd_state ^= rnd_state >> 17; rnd_state ^= rnd_state << 5;
    return (rnd_state >> 3) % n;
}
#define PICK(...) ((const unsigned[]){__VA_ARGS__}[rnd(sizeof((unsigned[]){__VA_ARGS__}) / sizeof(unsigned))])

static uint16_t rnd_speed(void) { return rnd(8) ? (int)rnd(0x600) - 0x300 : PICK(0, 4, 8, 0x10, 0xfff8, 0xfffc, 0xffff); }
static uint8_t rnd_bcd(void) { return rnd(10) << 4 | rnd(10); }

static void random_object(ObjectList *list, const uint16_t *kinds, int count)
{
    Object *o = AllocObject(list);
    if (!o) return;
    uint16_t routine = kinds[rnd(count)];
    o->height = PICK(4, 8, 10, 16, 16, 32);
    o->width = PICK(4, 8, 10, 16, 16, 32);
    SetBig(&o->y, rnd(3) ? 0x3000 + rnd(0x9000) : rnd(0x10000));
    SetBig(&o->x, rnd(3) ? 0x3000 + rnd(0x7000) : rnd(0x10000));
    if (rnd(3) == 0) { o->y.hi = hShipY.hi + rnd(24) - 12; o->x.hi = hShipX.hi + rnd(24) - 12; }
    SetBig(&o->ySpeed, rnd_speed());
    SetBig(&o->xSpeed, rnd_speed());
    o->sprite = routine == 0x5034 ? 0x39 + rnd(5) : routine == 0x50e4 ? 0x3e + rnd(5)
        : routine == ROUTINE_ITEM ? PICK(0x21, 0x22, 0x23, 0x6e, 0x6f, 0x24, 0x25) : rnd(256);
    o->hits = rnd(2) ? rnd(6) : rnd(256);
    o->timer = rnd(2) ? rnd(4) : rnd(3) ? PICK(0x10, 0x13, 0x33, 0x40, 0x41, 0x3f, 0x45, 0x46, 0x81) : rnd(256);
    o->step = rnd(6);
    if (!rnd(12)) o->step = rnd(16);
    o->score = rnd_bcd();
    o->param = rnd(2) ? rnd(4) : rnd(3) ? PICK(0x10, 0x20, 0x21, 0x40, 0x41, 0x80, 0x81) : rnd(256);
    SetRoutine(o, routine);
    o->hitFlash = rnd(3) ? 1 : 1 + rnd(5);
    o->flags = rnd(3) ? rnd(4) : rnd(32);
}

static void random_scene(void)
{
    static const uint16_t shots[] = {0x4c70, 0x4c7a, 0x4c8e, 0x4cb5, 0x4cdc}, items[] = {ROUTINE_ITEM},
        parts[] = {0x4c64}, booms[] = {0x4d20}, dying[] = {0x4d03};
    static uint16_t enemies[43];
    for (int i = 0; i < 43; i++) enemies[i] = RomWord(rom + 0x1461 + i * 8 + 5);

    wBombTimer = rnd(3) ? 0 : 1 + rnd(0x28);
    wBombFlash = rnd(3) ? 0 : rnd(2) ? rnd(16) * 8 : rnd(0x80);
    wBombX = rnd(256); wBombY = rnd(256); wBombFlashScrollY = rnd(256); wFlashFrame = rnd(15);
    wBombGfxSrc = 0x42c9 + rnd(32); wBombGfxDest = 0x9c10 + rnd(0x3e0);
    wScrollTimer = 1 + rnd(5);
    wScrollX = rnd(256); wScrollY = rnd(256);
    wStartLives = 3 + rnd(3); wLives = rnd(9); wBombs = rnd(7);
    wScoreHigh = rnd(4) ? rnd_bcd() : 0x99; wScoreLow = rnd_bcd();
    wWeapon = rnd(5) << 4 | rnd(5);
    wArmor = rnd(2) ? rnd(0xa0) : rnd(0x38);
    wShipSprite = rnd(8); wFireDelay = rnd(3); wReloadTimer = rnd(3) ? 0 : rnd(8);
    wShipBlink = rnd(3) ? 0 : rnd(0x78); wAutopilot = rnd(3) ? 1 : rnd(0x1f);
    SetBig(&wTargetX, rnd(0x10000)); SetBig(&wTargetY, rnd(0x10000));
    wAutopilotX = rnd(3) ? 0x70 : wTargetX.hi; wAutopilotY = rnd(3) ? 0xa8 : wTargetY.hi;
    wShipHitFlash = rnd(6); wShipExplosion = rnd(4) ? 0 : rnd(0x60);
    wFlameHeat = rnd(5) ? rnd(256) : 0xfd + rnd(3);
    hFrame = rnd(3) ? rnd(256) : rnd(16) * 16;
    hRamBank = 1;
    hSpriteQueueEnd = rnd(4) * 4;
    hShipKeys = rnd(256); hShipKeysPressed = rnd(256);
    SetBig(&hShipX, 0x3700 + rnd(0x6a00)); SetBig(&hShipY, 0x5b00 + rnd(0x6700));
    for (int i = 0; i < 4; i++) wSfxQueue[i] = rnd(2) ? 0xff : rnd(0x20);

    InitObjects();
    int crowd = PICK(1, 3, 8, 25);
    for (int i = rnd(crowd + 1); i; i--) random_object(wEnemies, dying, 1);
    wDyingEnemies = wEnemies->head;
    wEnemies->head = 0;
    for (int i = rnd(crowd + 1); i; i--) random_object(wEnemies, enemies, 43);
    for (int i = rnd(crowd + 1); i; i--) random_object(wPlayerShots, shots, 5);
    for (int i = rnd(crowd + 1); i; i--) random_object(wEnemyShots, shots, 5);
    for (int i = rnd(crowd + 1); i; i--) random_object(wItems, items, 1);
    for (int i = rnd(crowd + 1); i; i--) random_object(wBossParts, parts, 1);
    for (int i = rnd(crowd + 1); i; i--) random_object(wSmallExplosions, booms, 1);
    wObjectToFree = wBossParts->head;
}

int check_fuzz(unsigned count, unsigned seed)
{
    static const uint16_t bank1[] = {0x500a, 0x5041, 0x532a, 0x5366, 0x53bf, 0x54f9, 0x589b, 0x593b, 0x59eb, 0x5a52};
    size_t size = GB_get_save_state_size(gb);
    uint8_t *state = malloc(size);
    GB_save_state_to_buffer(gb, state);
    rnd_state = seed * 2654435761u | 1;
    on = false;
    unsigned hangs = 0;
    for (unsigned n = 0; n < count; n++) {
        GB_load_state_from_buffer(gb, state, size);
        copy_memory(&mem);
        random_scene();
        memcpy(ram, mem.wram, sizeof mem.wram);
        memcpy(hram, mem.hram, 0x7f);

        uint8_t bank = 2;
        uint16_t addr = 0x4454;
        gb->bc = rnd(0x10000); gb->de = rnd(0x10000);
        gb->af = rnd(0x20) << 8;
        unsigned pick = rnd(16);
        if (pick < 6) { bank = 1; addr = bank1[rnd(10)]; }
        if (pick == 6) addr = rnd(2) ? 0x4243 : 0x4c28;
        if (pick == 7 && wBossParts->head) addr = 0x42ac;
        if (pick == 8) { addr = 0x4182; gb->de = rnd(6); }
        if (pick == 9) { bank = 0; addr = 0x1110; gb->bc = rnd(256) << 8 | rnd(43); }
        if (addr == 0x5366) {
            if (!wBombFlash) continue;
            gb->af = wBombFlash << 8; gb->hl = 0xc1ab;
        }
        GB_write_memory(gb, 0x2000, bank ? bank : 1);
        hram[0x13] = bank ? bank : 1;
        /* These are called with the objects' bank already in. */
        hram[0x16] = addr == 0x42ac || addr == 0x4c28 || addr == 0x5a52 ? 2 : 1;
        GB_write_memory(gb, 0xff70, hram[0x16]);
        /* The screen off, or video RAM is closed part of the time. */
        gb->io_registers[GB_IO_LCDC] &= 0x7f;
        gb->ime = false;
        gb->halted = false;
        gb->sp = 0xc180;
        ram[0x180] = 0x5b; ram[0x181] = 0; /* returns to $005b, which nothing else uses */
        gb->pc = addr;
        depth = 0;
        read_count = write_count = 0;
        on = true;
        ended = false;
        for (long guard = 0; !ended; guard++) {
            GB_run(gb);
            if (guard > 200000 && ram[0x2000 + 0x6d6 + 4]) { /* six items: see IsLinked in game/objects.c */
                hangs++;
                break;
            }
            if (guard > 2000000) {
                printf("%x:%04x doesn't end (scene %u, at %04x, in %x:%04x, hl=%04x)\n", bank, addr, n, gb->pc,
                       calls[depth - 1].routine->bank, calls[depth - 1].routine->addr, gb->hl);
                return 1;
            }
        }
        on = false;
    }
    free(state);
    printf("%u scenes, %u left out: six items hang the original\n", count, hangs);
    return check_report() ? 0 : 1;
}
