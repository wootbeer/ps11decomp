/* Compares the C of game/ with the original, call by call.
 *
 * While the original plays, each routine of the table below is caught as it starts: all of
 * memory is copied. When it ends, the C runs on that copy, and what the two left in memory
 * and wrote to the hardware must be the same, byte for byte. Interrupts wait meanwhile. The C
 * reads from the hardware what the original read.
 *
 * Not compared: the stack below the call, and $ffa6-$ffaa, bytes the assembly uses to pass
 * what are parameters and local variables in C.
 *
 * Where a routine waits for the next frame, the original really waits, and then both do what
 * the VBlank interrupt does; the C runs the sound first, as the original's WaitVBlank does.
 */
#include "check.h"
#include "../game/level.h"
#include "../port/hw.h"
#include <Core/gb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern GB_gameboy_t *gb;

GameMemory mem;
static uint8_t *ram, *vram, *hram, *oam;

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

/* In A: the sound, the song, the level. */
static uint8_t reg_a;
static void Run_PlaySfx(const Regs *r) { (void)r; PlaySfx(reg_a); }

static void Run_PlaySong(const Regs *r) { (void)r; PlaySong(reg_a); }
static void Run_LoadLevelRecord(const Regs *r) { (void)r; LoadLevelRecord(reg_a); }
CALL(UpdateSound, UpdateSound())
CALL(InitSound, InitSound())
CALL(StopMusic, StopMusic())
CALL(ReadKeys, ReadKeys())
CALL(RunPlayerFunc, RunPlayerFunc())
CALL(RunLevelScript, RunLevelScript())
CALL(LoadLevelExtras, LoadLevelExtras())
CALL(LoadLevelTiles, LoadLevelTiles())
CALL(LoadLevel, LoadLevel())
CALL(LoadOnePalette, LoadOnePalette())
CALL(StopMapScroll, StopMapScroll())
CALL(StartMapScroll, StartMapScroll())
CALL(PauseGame, PauseGame())
CALL(ClearStateVars, ClearStateVars())
CALL(UpdateWarp, UpdateWarp())
CALL(FadeIn, FadeIn())
CALL(FadeOut, FadeOut())
CALL(FadeToWhite, FadeToWhite())
/* What the original has but never uses. */
CALL(FadeFromWhite, FadeFromWhite())
CALL(HeatHazeSelect, HeatHazeSelect())
CALL(HoldWaveChannel, HoldWaveChannel())
CALL(FreeWaveChannel, FreeWaveChannel())
CALL(SilenceEffects, SilenceEffects())
CALL(ResumeMusic, ResumeMusic())
CALL(UpdateMapInPlace, UpdateMapInPlace())
CALL(Nothing, (void)0)
/* At power-on; it ends at Main. In the C it is without the stack, the ROM bank and the jumps and copy routine in HRAM. */
static void Run_ClearMemory(const Regs *r)
{
    ClearMemory(reg_a, r->d, r->e);
    memcpy(mem.wram[0] + 0x140, ram + 0x140, 0x60);
    memcpy(mem.hram, hram, 10);
    mem.hram[0x13] = hram[0x13];
    mem.hram[0x1b] = mem.hram[0x1e] = mem.hram[0x21] = 0xc3;
    mem.hram[0x1c] = 0xa1; mem.hram[0x1d] = 0x21; mem.hram[0x22] = 0xa6; mem.hram[0x23] = 0x21;
}
/* On the first Game Boy. It never returns, so its bank stays in. */
static void Run_ColorOnlyScreen(const Regs *r) { (void)r; ColorOnlyScreen(); mem.hram[0x13] = 0x0b; }
CALL(DrawSprites, DrawSprites())
CALL(SetStatForFrame, SetStatForFrame())
CALL(SpawnMiniBoss, SpawnMiniBoss())
CALL(UpdateMiniBoss, UpdateMiniBoss())
CALL(StartLevel, StartLevel())
CALL(ShowSunsoftLogo, ShowSunsoftLogo())
CALL(ShowParagonLogo, ShowParagonLogo())
CALL(BriefingScreen, BriefingScreen())
CALL(ContinueScreen, ContinueScreen())
CALL(TitleScreen, TitleScreen())
CALL(PasswordScreen, PasswordScreen())
CALL(LoadStoryPicture, LoadStoryPicture())
CALL(ShowStoryPage, ShowStoryPage())
CALL(WaitStoryKey, WaitStoryKey())
CALL(CloseStory, CloseStory())
static void Run_DrawMenu(const Regs *r) { (void)r; DrawMenu(reg_a); }
/* What the level ended with is in A. */
static int c_result;
static void Run_PlayLevelFrame(const Regs *r) { (void)r; c_result = PlayLevelFrame(); }

typedef struct Routine {
    uint8_t bank;
    uint16_t addr;
    const char *name;
    void (*run)(const Regs *);
    unsigned long calls, bad;
} Routine;

#define R(bank, addr, name) {bank, addr, #name, Run_##name, 0, 0}
#define O(addr) {2, addr, NULL, Run_Object, 0, 0}
#define S(bank, addr) {bank, addr, "(state)", Run_State, 0, 0}
#define L(addr) {0, addr, "(line effect)", Run_Line, 0, 0}
#define M(addr) {9, addr, "(mini boss step)", Run_Step, 0, 0}
/* These find out what they are from the address. */
static void Run_Object(const Regs *r) { (void)r; }
static void Run_State(const Regs *r) { (void)r; }
static void Run_Step(const Regs *r) { (void)r; }
static void Run_Line(const Regs *r) { (void)r; }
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
    R(0x1e, 0x4c4f, PlaySfx), R(0x1e, 0x4bf7, InitSound), R(0x1e, 0x4cf2, StopMusic),
    R(0, 0x167e, PlaySong), R(0, 0x16a4, UpdateSound), R(0, 0x2161, ReadKeys), R(0, 0x1195, RunLevelScript),
    R(1, 0x4ece, LoadLevelExtras), R(1, 0x4ef6, PauseGame), R(1, 0x4f44, LoadLevelRecord),
    R(1, 0x5072, LoadOnePalette), R(1, 0x50ac, LoadLevelTiles), R(1, 0x5106, LoadLevel),
    R(1, 0x55af, StartLevel), R(1, 0x5628, PlayLevelFrame), R(1, 0x5c0b, RunPlayerFunc),
    R(1, 0x5c18, StopMapScroll), R(1, 0x5c2e, StartMapScroll), R(1, 0x5dda, ClearStateVars),
    R(4, 0x4a68, FadeIn), R(4, 0x4a70, FadeOut), R(4, 0x4ac7, FadeToWhite), R(4, 0x4bca, DrawSprites),
    R(4, 0x4abf, FadeFromWhite), R(4, 0x4d0e, HeatHazeSelect), R(0x1e, 0x4c73, HoldWaveChannel), R(0x1e, 0x4c8b, FreeWaveChannel),
    R(0x1e, 0x4c98, SilenceEffects), R(0x1e, 0x4d51, ResumeMusic), R(1, 0x56d3, UpdateMapInPlace), R(1, 0x4ef5, Nothing),
    R(1, 0x4200, ColorOnlyScreen), R(1, 0x5c45, ClearMemory),
    R(4, 0x4cf1, SetStatForFrame), R(0x18, 0x6931, UpdateWarp),
    R(9, 0x4f65, SpawnMiniBoss), R(9, 0x505e, UpdateMiniBoss),
    R(0, 0x0c88, ShowSunsoftLogo), R(0, 0x105d, ShowParagonLogo), R(6, 0x5e08, TitleScreen), R(6, 0x60ee, DrawMenu),
    R(6, 0x61d2, PasswordScreen), R(0x0e, 0x5342, BriefingScreen), R(2, 0x7e60, ContinueScreen),
    R(0x1a, 0x63f2, LoadStoryPicture), R(0x1a, 0x651a, ShowStoryPage), R(0x1a, 0x6558, CloseStory), R(0x1a, 0x6566, WaitStoryKey),
    L(0x1320), L(0x1338), L(0x1354), L(0x136d), L(0x1389), L(0x13a2), L(0x13bb), L(0x13d7), L(0x13f0), L(0x140b),
    L(0x15c9), L(0x15d6), L(0x15ee),
    M(0x5032), M(0x503f), M(0x48a4), M(0x48b7), M(0x48d6), M(0x491e), M(0x49c3), M(0x49ec), M(0x4a21), M(0x4a87),
    M(0x4b63), M(0x4b8c), M(0x4bc1), M(0x4c35), M(0x4ccc), M(0x4cd6), M(0x4d26), M(0x4d70), M(0x4d75), M(0x4dd4),
    M(0x4dea), M(0x4e3a), M(0x4e84), M(0x4e89),
    S(1, 0x5cdf), S(1, 0x5cf2), S(1, 0x5e3b), S(1, 0x5e6c), S(1, 0x5eca), S(1, 0x5ef7), S(1, 0x5f66), S(1, 0x5f80),
    S(0x15, 0x7390), S(0x15, 0x73c8), S(0x15, 0x7405), S(0x15, 0x7431), S(0x15, 0x7459), S(0x15, 0x7467), S(0x15, 0x7526),
    S(0x12, 0x7b28), S(0x12, 0x7b7b), S(0x12, 0x7bb8), S(0x12, 0x7be4), S(0x12, 0x7c0c), S(0x12, 0x7c1a), S(0x12, 0x7e1b),
    S(0x0f, 0x7a18), S(0x0f, 0x7aad), S(0x0f, 0x7aea), S(0x0f, 0x7b16), S(0x0f, 0x7b3e), S(0x0f, 0x7b4c), S(0x0f, 0x7c9a),
    S(0x14, 0x7798), S(0x14, 0x77e7), S(0x14, 0x7824), S(0x14, 0x7850), S(0x14, 0x7879), S(0x14, 0x7887), S(0x14, 0x7a82),
    S(0x0d, 0x7940), S(0x0d, 0x7997), S(0x0d, 0x79d4), S(0x0d, 0x7a00), S(0x0d, 0x7a2a), S(0x0d, 0x7d80),
    S(0x0c, 0x5b83), S(0x0c, 0x5bf5), S(0x0c, 0x5c32), S(0x0c, 0x5c5e), S(0x0c, 0x5c87), S(0x0c, 0x5c95), S(0x0c, 0x5eba),
    S(0x08, 0x7990), S(0x08, 0x7a18), S(0x08, 0x7a55), S(0x08, 0x7aa4), S(0x08, 0x7acc), S(0x08, 0x7ada), S(0x08, 0x7ae8),
    S(0x08, 0x7e5b),
    S(0x05, 0x7b38), S(0x05, 0x7b92), S(0x05, 0x7bcf), S(0x05, 0x7c1e), S(0x05, 0x7c47), S(0x05, 0x7c55), S(0x05, 0x7ec2),
    /* Objects' own: they end by jumping to ObjectDone or ExplosionDone, carry set to be removed. */
    O(0x4c64), O(0x4c70), O(0x4c7a), O(0x4c8e), O(0x4cb5), O(0x4cdc), O(0x4d03), O(0x4d20), O(0x4d3d),
    O(0x4d7e), O(0x4e29), O(0x4f0f), O(0x4fa3), O(0x4fd2), O(0x5034), O(0x50e4), O(0x5196), O(0x51a0),
    O(0x5218), O(0x5290), O(0x52bd), O(0x5376), O(0x542f), O(0x54ac), O(0x54f3), O(0x5548), O(0x55f8),
    O(0x563f), O(0x5686), O(0x5724), O(0x57c2), O(0x5816), O(0x5873), O(0x58a3), O(0x58f2), O(0x5940),
    O(0x59ae), O(0x5ad7), O(0x5b6f), O(0x5bdf), O(0x5cd3), O(0x5dc7), O(0x5e32), O(0x5e8c), O(0x5f28),
    O(0x5fce),
};
enum { ROUTINES = sizeof routines / sizeof *routines, OBJECT_DONE = 0x44e5, EXPLOSION_DONE = 0x4470,
       LEVEL_LOOP = 0x5628, MAP_DONE = 0x57b0, COLOR_ONLY_LOOP = 0x7f7e, MAIN = 0x4040 };

/* ---- The hardware registers ---- */

typedef struct { uint8_t reg, value; } Io;
enum { LOG = 1 << 20 };
static Io reads[LOG], writes[LOG], c_writes[LOG];
static unsigned read_count, write_count, c_read_at, c_read_end, c_write_count;
static bool c_read_failed;

uint8_t ReadIo(uint8_t reg)
{
    if (whole_on) return whole_read(reg);
    for (; c_read_at < c_read_end; c_read_at++)
        if (reads[c_read_at].reg == reg) return reads[c_read_at++].value;
    c_read_failed = true;
    return 0;
}

void WriteIo(uint8_t reg, uint8_t value)
{
    if (whole_on) { HwWrite(reg, value); return; }
    if (c_write_count < LOG) c_writes[c_write_count++] = (Io){reg, value};
}

void check_read(uint16_t a, uint8_t v)
{
    if (a >= 0xff00 && a < 0xff80 && read_count < LOG) reads[read_count++] = (Io){a, v};
}

void check_write(uint16_t a, uint8_t v)
{
    if (a < 0xff00 || a >= 0xff80 || a == 0xff70 || a == 0xff4f || a == 0xff0f) return; /* banks, interrupts */
    if (a >= 0xff51 && a <= 0xff55) return; /* the hardware copies: compared by what they leave */
    /* SameBoy tells of these twice: LCDC, STAT. */
    if ((a == 0xff40 || a == 0xff41) && write_count && writes[write_count - 1].reg == (a & 0xff)) write_count--;
    if (write_count < LOG) writes[write_count++] = (Io){a, v};
}

/* ---- The next frame ---- */

/* What the VBlank interrupt does. */
void WaitFrame(void)
{
    if (whole_on) { whole_wait(); return; }
    HIGH8(0xff90) = 1;
    hFrame++;
    memcpy(mem.oam, wOamA, sizeof mem.oam);
}

void LevelFrame(bool playing) { (void)playing; }

void RestartGame(void)
{
    if (whole_on) whole_restart();
    printf("the C started over\n");
    exit(1);
}

static uint8_t rom_bank(uint16_t a)
{
    uint16_t bank = 0;
    if (a >= 0x4000) GB_get_direct_access(gb, GB_DIRECT_ACCESS_ROM, NULL, &bank);
    return bank & 0x1f;
}

/* The original waits with interrupts off: once VBlank is due, its handler's work is done here. */
static bool waiting;
static void watch_wait(uint16_t addr)
{
    enum { HALT = 0x1459, LOOK = 0x145b, BRIEFING_1 = 0x53fb, BRIEFING_2 = 0x5436, VBLANK_JUMP = 0xff9b - 0xff80, VBLANK_END = 0x21a1 };
    /* The mission's number has loops of its own, without a halt. */
    bool briefing = (addr == BRIEFING_1 || addr == BRIEFING_2) && rom_bank(addr) == 0x0e;
    if (addr == HALT || (briefing && !waiting)) {
        gb->io_registers[GB_IO_IF] &= ~7;
        waiting = true;
        if (!(gb->io_registers[GB_IO_LCDC] & 0x80)) gb->io_registers[GB_IO_IF] |= 1; /* none comes with the screen off */
    }
    if ((addr == LOOK || briefing) && waiting && gb->io_registers[GB_IO_IF] & 1) {
        gb->io_registers[GB_IO_IF] &= ~1;
        waiting = false;
        if ((hram[VBLANK_JUMP + 1] | hram[VBLANK_JUMP + 2] << 8) != VBLANK_END) {
            printf("a frame's end the check doesn't know\n");
            exit(1);
        }
        hram[0x10] = 1;
        hram[0x11]++;
        memcpy(oam, ram, 0xa0);
    }
}

/* ---- Calls ---- */

typedef struct {
    Routine *routine;
    GameMemory before;
    Regs regs;
    uint8_t a;
    uint16_t sp, ret;
    unsigned read_at, write_at;
    bool started, waited;
} Call;

static Call calls[16];
static int depth;
static bool on, ime, ended;
static uint8_t *covered;
static unsigned long total_bad;
static const uint8_t *rom;
static short routine_at[0x20][0x8000];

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


static void differences(const char *what, unsigned base, const uint8_t *was, const uint8_t *c,
                       const uint8_t *asm_, unsigned n)
{
    int bad = 0;
    for (unsigned i = 0; i < n; i++) {
        if (c[i] == asm_[i]) continue;
        if (bad++ < 12) printf("    %s%04x: was %02x, the C %02x, the original %02x\n", what, base + i, was[i], c[i], asm_[i]);
    }
}

static void print_differences(const Call *k, const GameMemory *after)
{
    static const char *banks[8] = {"", "1:", "2:", "3:", "4:", "5:", "6:", "7:"};
    const GameMemory *b = &k->before;
    for (int i = 0; i < 2; i++)
        differences(i ? "vram 1:" : "vram 0:", 0x8000, b->vram[i], mem.vram[i], after->vram[i], 0x2000);
    for (int i = 0; i < 8; i++)
        differences(banks[i], i ? 0xd000 : 0xc000, b->wram[i], mem.wram[i], after->wram[i], 0x1000);
    differences("", 0xff80, b->hram, mem.hram, after->hram, 0x7f);
    differences("", 0xfe00, b->oam, mem.oam, after->oam, sizeof mem.oam);
}

static bool is_object(const Routine *t) { return t->run == Run_Object; }

static void finish(Call *k, bool carry, uint8_t a, bool returned)
{
    static GameMemory after;
    Routine *t = k->routine;
    mem = k->before;
    c_read_at = k->read_at;
    c_read_end = read_count;
    c_write_count = 0;
    c_read_failed = false;
    bool removed = carry;
    c_result = -1;
    if (t->run == Run_State) {
        if (!RunState(STATE(t->bank, t->addr))) c_read_failed = true;
    } else if (t->run == Run_Line) {
        hStatJump = t->addr;
        LineInterrupt();
    } else if (t->run == Run_Step) {
        if (!RunMiniBossStep(t->addr)) c_read_failed = true;
    } else if (!is_object(t)) {
        reg_a = k->a;
        t->run(&k->regs);
        if (t->run == Run_PlayLevelFrame && c_result != (returned ? a : LEVEL_GOES_ON)) {
            printf("the level's result: the C %d, the original %d\n", c_result, returned ? a : LEVEL_GOES_ON);
            c_read_failed = true;
        }
    } else {
        removed = FindObjectRoutine(t->addr)(ObjectAt(k->regs.hl - 0x14));
    }
    memcpy(mem.hram + 0x26, hram + 0x26, 5);
    if (k->sp > 0xc140 && k->sp <= 0xc1a0) memcpy(mem.wram[0] + 0x140, ram + 0x140, k->sp - 0xc140);

    unsigned n = write_count - k->write_at;
    bool io = n == c_write_count && !memcmp(writes + k->write_at, c_writes, n * sizeof(Io)) && !c_read_failed;
    t->calls++;
    bool same = !memcmp(mem.vram, vram, sizeof mem.vram) && !memcmp(mem.wram, ram, sizeof mem.wram)
        && !memcmp(mem.hram, hram, 0x7f) && !memcmp(mem.oam, oam, sizeof mem.oam);
    if (same && io && removed == carry) return;
    copy_memory(&after);
    total_bad++;
    if (t->bad++ >= 3) return;
    printf("DIFFERENT: %x:%04x %s, call %lu\n", t->bank, t->addr, t->name ? t->name : "(object)", t->calls);
    printf("    a=%02x bc=%02x%02x de=%02x%02x hl=%04x\n", k->a, k->regs.b, k->regs.c, k->regs.d, k->regs.e, k->regs.hl);
    if (removed != carry) printf("    removed: the C %d, the original %d\n", removed, carry);
    if (!io) printf("    hardware: %u writes, the original %u%s\n", c_write_count, n, c_read_failed ? "; read what the original didn't" : "");
    unsigned first = 0;
    while (first < n && first < c_write_count && !memcmp(&writes[k->write_at + first], &c_writes[first], sizeof(Io))) first++;
    if (!io)
        for (unsigned i = first; i < first + 6; i++)
            printf("    %02x=%02x, the original %02x=%02x\n", c_writes[i].reg, c_writes[i].value, writes[k->write_at + i].reg, writes[k->write_at + i].value);
    print_differences(k, &after);
}

/* What a script changes must not change in the middle of a call. */
static struct { uint16_t addr; uint8_t value; } pokes[256];
static int poke_count;
/* The C reads the same ROM. */
void check_patch(uint8_t bank, uint16_t addr, uint8_t value)
{
    size_t size;
    uint8_t *data = GB_get_direct_access(gb, GB_DIRECT_ACCESS_ROM, &size, NULL);
    data[addr < 0x4000 ? addr : bank * 0x4000 + addr - 0x4000] = value;
}

void check_poke(uint16_t addr, uint8_t value)
{
    if (!depth) {
        GB_write_memory(gb, addr, value);
    } else if (poke_count < 256) {
        pokes[poke_count].addr = addr;
        pokes[poke_count++].value = value;
    }
}

void check_exec(uint16_t addr, uint8_t op)
{
    if (!on) return;
    uint8_t bank = 0xff;
    if (depth) {
        gb->ime = gb->ime_toggle = false; /* some routines turn interrupts on */
        if (op == 0xd9 || op == 0xfb) gb->io_registers[GB_IO_IF] &= ~7;
        watch_wait(addr);
    }
    while (depth) {
        Call *k = &calls[depth - 1];
        bool returned = addr == k->ret && gb->sp == k->sp + 2, done = returned;
        if (is_object(k->routine)) done = gb->sp == k->sp && (addr == OBJECT_DONE || addr == EXPLOSION_DONE);
        if (k->routine->run == Run_PlayLevelFrame || k->routine->run == Run_StartLevel)
            done |= addr == LEVEL_LOOP && gb->sp == k->sp && k->started && rom_bank(addr) == 1;
        if (k->routine->run == Run_UpdateMapInPlace) done = addr == MAP_DONE;
        if (k->routine->run == Run_ClearMemory) done = addr == MAIN && rom_bank(addr) == 1;
        if (k->routine->run == Run_ColorOnlyScreen) {
            bool loop = addr == COLOR_ONLY_LOOP && rom_bank(addr) == 0x0b;
            done = loop && k->waited; /* once around */
            if (loop && !done) { k->waited = true; gb->io_registers[GB_IO_IF] |= 1; }
        }
        k->started = true;
        if (!done) break;
        depth--;
        finish(k, gb->af & GB_CARRY_FLAG, gb->af >> 8, returned);
        if (!depth) {
            for (int i = 0; i < poke_count; i++) GB_write_memory(gb, pokes[i].addr, pokes[i].value);
            poke_count = 0;
            gb->ime = ime || k->routine->run == Run_Line; /* those are interrupts: they end with them on */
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
    k->started = k->waited = false;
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
        if (!t->calls) never++;
        else if (t->bad) printf("%x:%04x %s: %lu of %lu calls DIFFERENT\n", t->bank, t->addr, t->name ? t->name : "", t->bad, t->calls);
    }
    const char *before = "not called: ";
    for (int i = 0; i < ROUTINES; i++) {
        if (routines[i].calls) continue;
        printf("%s%x:%04x %s", before, routines[i].bank, routines[i].addr, routines[i].name ? routines[i].name : "");
        before = ", ";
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

static Object *random_object(ObjectList *list, const uint16_t *kinds, int count)
{
    Object *o = AllocObject(list);
    if (!o) return o;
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
    return o;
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
    HIGH8(0xff96) = 1;
    hSpriteQueueEnd = rnd(4) * 4;
    hShipKeys = rnd(256); hShipKeysPressed = rnd(256);
    SetBig(&hShipX, 0x3700 + rnd(0x6a00)); SetBig(&hShipY, 0x5b00 + rnd(0x6700));
    for (int i = 0; i < 4; i++) WRAM1(0xdf86 + i) = rnd(2) ? 0xff : rnd(0x20);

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

/* Boss parts, for the slots that have one; those of `needed` are always there. */
static void random_parts(uint16_t slot, int count, unsigned needed)
{
    static const uint16_t parts[] = {0x4c64};
    InitObjects();
    for (int i = 0; i < count; i++) {
        RAM16(slot + i * 2) = 0;
        if (!(needed >> i & 1) && !rnd(4)) continue;
        Object *o = random_object(wBossParts, parts, 1);
        RAM16(slot + i * 2) = AddressOf(o);
        o->hits = rnd(3) ? rnd(256) : 0;
        if (rnd(2)) o->timer = rnd(11) * 16 - 2;
    }
}

/* A frame of a boss's fight. */
static void random_fight(uint8_t *bank, uint16_t *addr)
{
    int boss = rnd(8);
    static const struct { uint8_t bank; uint16_t addr, slot; uint8_t count, needed, timer, moves; } fights[8] = {
        {0x15, 0x7526, 0xc524, 1, 1, 0, 0}, {0x12, 0x7e1b, 0xc524, 2, 1, 0x29, 6}, {0x0f, 0x7c9a, 0xc522, 3, 4, 0, 0},
        {0x14, 0x7a82, 0xc524, 3, 1, 0x2b, 10}, {0x0d, 0x7d80, 0xc522, 5, 0x1f, 0, 0}, {0x0c, 0x5eba, 0xc524, 3, 1, 0x2b, 24},
        {0x08, 0x7e5b, 0xc524, 7, 0, 0, 0}, {0x05, 0x7ec2, 0xc524, 2, 1, 0x29, 6}
    };
    *bank = fights[boss].bank;
    *addr = fights[boss].addr;
    for (int i = 0; i < 0x20; i++) RAM8(0xc51f + i) = rnd(3) ? rnd(256) : rnd(3);
    random_parts(fights[boss].slot, fights[boss].count, fights[boss].needed);
    if (fights[boss].timer) {
        uint8_t *timer = &RAM8(0xc500 + fights[boss].timer);
        timer[1] = rnd(fights[boss].moves);
        if (timer[1] == fights[boss].moves - 1 && *timer == 1) *timer = 2;
    }
    if (boss == 2) RAM8(0xc52a) = rnd(3);
    if (boss == 4) RAM8(0xc52c) = rnd(4);
    if (boss == 4 && !rnd(3)) RAM8(0xc52d) = rnd(8) * 8 + 1;
}

static void random_mini_boss(uint16_t *addr)
{
    random_parts(0xc620, 1, 1);
    wMiniBoss = rnd(8);
    const uint8_t *b = Rom(9, 0x4840 + wMiniBoss * 4);
    wMiniBossSteps = RomWord(b + 2);
    wMiniBossStep = rnd(wMiniBoss < 6 ? 3 : 6);
    const uint8_t *s = Rom(9, wMiniBossSteps + wMiniBossStep * 3);
    wMiniBossFunc = RomWord(s + 1);
    wMiniBossStepTimer = rnd(3) ? 2 + rnd(200) : 1;
    wMiniBossX = PICK(rnd(256), 0x30 + rnd(4), 0x86 + rnd(4)); wMiniBossY = PICK(rnd(256), 0x38 + rnd(4), 0xa6 + rnd(4));
    wMiniBossBaseX = PICK(rnd(256), 0x30 + rnd(4), 0x86 + rnd(4)); wMiniBossBaseY = PICK(rnd(256), 0x38 + rnd(4), 0xa6 + rnd(4));
    wMiniBossSpeedX = PICK(1, 0xff); wMiniBossSpeedY = PICK(1, 0xff);
    wMiniBossWave = rnd(256);
    if (!rnd(4)) {
        wMiniBoss += 0x80;
        wMiniBossStep = rnd(0x21);
    }
    *addr = 0x505e;
}

/* A program of a channel's or a pattern, at an address in RAM: every command, any arguments. */
static void random_commands(uint16_t at, const signed char *args, int count, int waits, bool music)
{
    uint8_t *p = &RAM8(at);
    int order = rnd(2);
    for (int n = rnd(9); n; n--) {
        int c = rnd(count);
        if (args[c] < 0) continue;
        *p++ = c;
        for (int i = 0; i < args[c]; i++) *p++ = rnd(256);
        /* some have a channel only, or a note */
        if (music && c == 8) { p[-2] = rnd(16) * 4; p[-1] = 0; }
        if (music && c == 5) p[-1] = rnd(4);
        if (music && c == 1) { p[-2] = rnd(0x48); p[-1] = rnd(32); }
        if (music && c == 2) p[-1] = rnd(32);
        if (!music && c == 10 && args[c] == 17 && rnd(2)) p[-17] = PICK(0xff, 3);
    }
    *p++ = order ? waits : 0;
    *p = 1 + rnd(9);
}

/* Any state the sound can be in. Its programs and songs are in RAM, from $c700. */
static void random_sound(uint8_t *bank, uint16_t *addr)
{
    enum { PROGRAMS = 0xc700, ORDER = 0xca00, PATTERN = 0xcb80, INSTRUMENTS = 0xcc00 };
    static const signed char sfx[4][12] = {
        {-1, 1, -1, 1, 2, 1, 3, 0, 0, 0, 1, 1}, {-1, 1, -1, 1, 2, 1, 3, 0, 0, 0, 1, 1},
        {-1, 1, -1, 1, 2, 1, 3, 0, 0, 0, 17, 1}, {-1, 1, -1, 1, 2, 1, 3, 0, 0, 0, 1, 1}
    };
    static const signed char music[20] = {-1, 2, 1, 1, 1, 1, 1, -1, 2, -1, 1, -1, -1, -1, -1, 1, 1, 2, 1, 1};
    uint8_t *s = &WRAM1(0xdf80);
    for (int i = 0; i < 0x64; i++) if (i < 2 || i > 0x0a) s[i] = rnd(256);
    s[0x0a] = rnd(4) ? 0x4f : rnd(0x48);
    if (rnd(3) == 0) { /* no effect of the game's has the wave channel */
        *(Word *)&s[2] = (Word){ORDER + 0x80};
        for (int i = 0; i < 0x40; i++) RAM16(ORDER + 0x80 + i * 2) = rnd(4) ? PROGRAMS + i % 4 * 0xc0 : 0;
        for (int i = 0; i < 4; i++) s[6 + i] = rnd(2) ? 0xff : rnd(0x10);
    }
    s[0x21] = rnd(4) ? 0 : 1; /* wNoWaveSfx */
    s[0x20] = PICK(0xff, 3);
    s[0x22] = rnd(6) != 0;
    s[0x23] = rnd(3) ? 1 : rnd(256);
    for (int ch = 0; ch < 4; ch++) {
        s[0x0c + ch] = rnd(2) ? 1 : rnd(256);
        random_commands(PROGRAMS + ch * 0xc0, sfx[ch], 12, 2, false);
        *(Word *)&s[0x10 + ch * 2] = (Word){PROGRAMS + ch * 0xc0};
        s[0x18 + ch * 2] = 1 + rnd(31);
        s[0x39 + ch] = rnd(0x48);
        s[0x4e + ch] = rnd(8);
        s[0x52 + ch * 2] = rnd(3) ? 1 : rnd(16);
        s[0x53 + ch * 2] = rnd(3) ? 1 : rnd(16);
    }
    *(Word *)&s[0x24] = (Word){PATTERN};
    *(Word *)&s[0x26] = (Word){1 + rnd(31)};
    *(Word *)&s[0x28] = (Word){ORDER};
    *(Word *)&s[0x2a] = (Word){1 + rnd(31)};
    *(Word *)&s[0x2c] = (Word){INSTRUMENTS};
    *(Word *)&s[0x2e] = (Word){1 + rnd(31)};
    random_commands(PATTERN, music, 20, PICK(7, 9, 11, 12, 13, 14), true);
    for (int i = 0; i < 0x80; i++) { RAM8(ORDER + i) = rnd(256); RAM8(INSTRUMENTS + i) = rnd(256); }
    *bank = 1;
    *addr = 0x16a4;
    int pick = rnd(24);
    if (pick == 0) { *bank = 0x1e; *addr = 0x4cf2; }
    if (pick == 1) *addr = 0x167e; /* A is under 12 */
}

static void random_script(uint8_t *bank, uint16_t *addr)
{
    uint16_t at = 0xc700;
    uint8_t *p = &RAM8(at);
    *p++ = 0;
    for (int n = 1 + rnd(6); n; n--, RAM8(at)++) {
        unsigned pick = rnd(10);
        if (pick < 5) {
            *p++ = 1 + rnd(43);
            for (int i = 0; i < 8; i++) *p++ = rnd(256);
        }
        if (pick == 5) *p++ = 0x60 + rnd(10);
        if (pick == 6) *p++ = 0xa0 + rnd(0x20);
        if (pick == 7) { *p++ = 0xfe; *p++ = rnd(256); *p++ = rnd(256); }
        if (pick == 8) { *p++ = 0xff; *p++ = rnd(16); for (int i = 0; i < 8; i++) *p++ = rnd(256); }
        if (pick == 9) *p++ = rnd(3) ? 0x80 + rnd(12) : 0;
    }
    *p = rnd(256);
    wScriptPtr = at;
    wScriptBank = 1;
    wScriptRunning = rnd(9) != 0;
    wScriptDelay = rnd(9) ? 1 : 2;
    *bank = 1;
    *addr = 0x1195;
}

/* One that is made of tiles; the numbers of the bosses' point to RAM. */
static uint8_t rnd_sprite(void)
{
    for (;;) {
        uint8_t n = rnd(0x80);
        uint16_t def = RomWord(Rom(4, 0x4400 + n * 2));
        if (def >= 0xc300 && def < 0xc400) RAM8(def) = 1 + rnd(8);
        else if (def < 0x4400 || def >= 0x4a68) continue;
        uint8_t tiles = *At(4, def);
        if (tiles && tiles <= 16) return n;
    }
}

/* What the original has but never uses. */
static void random_leftover(uint8_t *bank, uint16_t *addr)
{
    static const struct { uint8_t bank; uint16_t addr; } leftovers[] = {
        {4, 0x4abf}, {4, 0x4d0e}, {4, 0x4d0e}, {4, 0x4d0e}, {4, 0x4d0e}, {0x1e, 0x4c73}, {0x1e, 0x4c8b}, {0x1e, 0x4c98}, {0x1e, 0x4c98},
        {0x1e, 0x4d51}, {1, 0x56d3}, {1, 0x56d3}, {1, 0x56d3}, {1, 0x4ef5}, {1, 0x4200}, {1, 0x5c45}
    };
    int i = rnd(sizeof leftovers / sizeof *leftovers);
    if (leftovers[i].bank == 0x1e) random_sound(bank, addr);
    *bank = leftovers[i].bank;
    *addr = leftovers[i].addr;
    wHeatHazeStep = rnd(256);
    wRowsLeft = rnd(4) ? rnd(0x300) : 0;
    wMapBank = 1 + rnd(31);
    wMapPtr = 0x4000 + rnd(0x1fe) * 0x20;
    wMapColumnDest = 0x9800 + rnd(0x400);
    wMapColumnSrc = 0xd200 + rnd(0x800);
    if (rnd(2)) wScrollY &= 0xf8;
    if (rnd(2)) wScrollTimer = 2;
}

/* Something of the level's, the bosses' or the sound's. */
static void random_level_call(uint8_t *bank, uint16_t *addr)
{
    static const struct { uint8_t bank; uint16_t addr; } others[] = {
        {1, 0x5072}, {1, 0x5c18}, {1, 0x5c2e}, {4, 0x4bca}, {4, 0x4bca}, {4, 0x4bca}, {4, 0x4cf1}, {0x18, 0x6931},
        {0, 0x1320}, {0, 0x1338}, {0, 0x1354}, {0, 0x136d}, {0, 0x1389}, {0, 0x13a2}, {0, 0x13bb}, {0, 0x13d7}, {0, 0x13f0},
        {0, 0x140b}, {0, 0x15c9}, {0, 0x15d6}, {0, 0x15ee}, {0x1a, 0x651a}, {6, 0x60ee},
        {1, 0x5cdf}, {1, 0x5cf2}, {1, 0x5cf2}, {1, 0x5e3b}, {1, 0x5e6c}, {1, 0x5e6c}, {1, 0x5f66}, {1, 0x4f44}, {0x1e, 0x4bf7}
    };
    unsigned pick = rnd(9);
    HIGH8(0xff9b + 1) = 0xa1; HIGH8(0xff9b + 2) = 0x21; /* the end of VBlank, in a level */
    hKeys &= 0x7f;
    for (int i = 0; i < 0x100; i++) wPalette[i] = rnd(256);
    for (int i = 0; i < 0x100; i++) RAM8(0xc200 + i) = i % 4 == 2 ? rnd_sprite() : rnd(256);
    hSpriteQueueStart = rnd(64) * 4; hSpriteQueueEnd = rnd(64) * 4; hSpriteOrder = rnd(2);
    wMapScrolling = rnd(2) ? 0xff : 0; wHeatHaze = rnd(2); wWarpStep = rnd(0x91);
    wPaletteToLoad = rnd(3) ? rnd(16) : 0xff;
    if (pick < 2) {
        random_fight(bank, addr);
    } else if (pick == 2) {
        *bank = 9;
        random_mini_boss(addr);
    } else if (pick < 6) {
        random_sound(bank, addr);
    } else if (pick == 6) {
        random_script(bank, addr);
    } else if (pick == 8) {
        random_leftover(bank, addr);
    } else {
        int i = rnd(sizeof others / sizeof *others);
        *bank = others[i].bank;
        *addr = others[i].addr;
        for (int j = 0; j < 8; j++) RAM8(0xc51f + j) = rnd(256);
        wStoryPage = rnd(12); wLevel = rnd(8); wBriefingLine = rnd(0x90); wSongChoice = rnd(18);
        wWarpLinePtr = 0x4000 + rnd(0x1480) * 2;
        if (*addr >= 0x1320 && *addr < 0x1600) hStatJump = *addr;
        if (*addr == 0x5cf2) { RAM8(0xc51f) = rnd(5) == 0; RAM8(0xc520) = rnd(12); }
        if (*addr == 0x5e6c) { RAM8(0xc51f) = rnd(3) ? rnd(0x2b) * 4 - 1 : rnd(0xa9); }
    }
}

int check_fuzz(unsigned count, unsigned seed)
{
    static const uint16_t bank1[] = {0x500a, 0x5041, 0x532a, 0x5366, 0x53bf, 0x54f9, 0x589b, 0x593b, 0x59eb, 0x5a52};
    size_t size = GB_get_save_state_size(gb);
    uint8_t *state = malloc(size);
    GB_save_state_to_buffer(gb, state);
    rnd_state = seed * 2654435761u | 1;
    on = false;
    check_patch(0, 0x3f26, 0x83); check_patch(0, 0x3f27, 0x1c); /* a number for the music command that has none */
    unsigned hangs = 0;
    for (unsigned n = 0; n < count; n++) {
        GB_load_state_from_buffer(gb, state, size);
        copy_memory(&mem);
        random_scene();
        uint8_t level_bank = 0;
        uint16_t level_addr = 0;
        if (rnd(3) == 0) random_level_call(&level_bank, &level_addr);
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
        if (level_addr) {
            bank = level_bank;
            addr = level_addr;
            gb->af = (addr == 0x4f44 ? rnd(8) : addr == 0x60ee ? rnd(7) : addr == 0x5c45 ? PICK(1, 0x11, 0xff) : rnd(12)) << 8;
        }
        GB_write_memory(gb, 0x2000, bank ? bank : 1);
        hram[0x13] = bank ? bank : 1;
        /* These are called with the objects' bank already in. */
        hram[0x16] = addr == 0x42ac || addr == 0x4c28 || addr == 0x5a52 ? 2 : 1;
        GB_write_memory(gb, 0xff70, hram[0x16]);
        /* The screen off, or video RAM is closed part of the time. */
        GB_write_memory(gb, 0xff40, gb->io_registers[GB_IO_LCDC] & 0x7f);
        if (addr == 0x5c45) GB_write_memory(gb, 0xff40, 0x91); /* which waits to turn it off */
        gb->ime = false;
        gb->halted = false;
        gb->sp = 0xc180;
        ram[0x180] = 0x5b; ram[0x181] = 0; /* returns to $005b, which nothing else uses */
        gb->pc = addr;
        depth = 0;
        read_count = write_count = 0;
        on = true;
        ended = waiting = false;
        for (long guard = 0; !ended; guard++) {
            GB_run(gb);
            if (guard > 200000 && !level_addr && ram[0x2000 + 0x6d6 + 4]) { /* six items: see IsLinked in game/objects.c */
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
