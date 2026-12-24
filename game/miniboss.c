/* The mini boss halfway through each level. The map stops until it is beaten. */
#include "level.h"
#include <string.h>

enum { MINI_BOSSES = 0x4840, MINI_BOSS_SPRITE = 0x4f45, WAVE = 0x4800, ROUTINE_BOSS_PART = 0x4c64 };

/* A step of its table: how long, and the routine that runs meanwhile. */
static void SetStep(u8 step)
{
    const u8 *s = Rom(9, wMiniBossSteps + step * 3);
    wMiniBossStep = step;
    wMiniBossStepTimer = s[0];
    wMiniBossFunc = RomWord(s + 1);
}

/* MiniBosses has for each: its palette, its hits, its steps. */
void SpawnMiniBoss(void)
{
    const u8 *b = Rom(9, MINI_BOSSES + wMiniBoss * 4);
    memcpy(wBossTiles, Rom(9, 0x4000 + wMiniBoss * 0x100), 0x100);
    wBossSprites[0] = 8;
    memcpy(wBossSprites + 1, Rom(9, MINI_BOSS_SPRITE), 0x20);
    for (int i = 0; i < 8; i++) wBossSprites[4 + i * 4] = b[0] | 8;
    wMiniBossWave = 0;
    wMiniBossSteps = RomWord(b + 2);
    SetStep(0);

    wMiniBossX = 0x78;
    wMiniBossY = 0x48;
    Object *o = AllocObject(wBossParts);
    wMiniBossObject = AddressOf(o);
    if (o) {
        o->height = o->width = 0x20;
        SetBig(&o->y, wMiniBossY << 8);
        SetBig(&o->ySpeed, 0);
        SetBig(&o->x, wMiniBossX << 8);
        SetBig(&o->xSpeed, 0);
        o->sprite = 0x26;
        o->hits = b[1];
        o->timer = o->step = o->score = o->param = 0;
        SetRoutine(o, ROUTINE_BOSS_PART);
        o->hitFlash = 1;
        o->flags = OBJ_NO_HIT;
    }
    StopMapScroll();
    wScriptRunning = 0;
}

/* ---- What it does ---- */

static void Fire(u8 x, u8 y) { EnemyFire(0, x, y); }

/* Its two guns, straight down; aimed too for the harder ones. */
static void FireGuns(u8 x, u8 y, u8 every, bool aimed)
{
    if (hFrame & (every - 1)) return;
    Fire(x + 0x08, y + 0x18);
    if (aimed) EnemyFireAtShip(x + 0x08, y + 0x18);
    Fire(x + 0x18, y + 0x18);
    if (aimed) EnemyFireAtShip(x + 0x18, y + 0x18);
}

static void FireWide(void)
{
    if (hFrame & 0x1f) return;
    Fire(wMiniBossX + 0x08, wMiniBossY + 0x18);
    EnemyFireAtShip(wMiniBossX + 0x02, wMiniBossY + 0x18);
    Fire(wMiniBossX + 0x18, wMiniBossY + 0x18);
    EnemyFireAtShip(wMiniBossX + 0x1e, wMiniBossY + 0x18);
}

/* 64 steps of a sine, 0 to 0x1e. */
static u8 Wave(u8 at) { return *Rom(9, WAVE + (at & 0x3f)); }

/* From side to side: step 2 goes right, step 3 left. */
static void Sweep(bool right, bool aimed, bool wavy)
{
    FireGuns(wMiniBossX, wMiniBossY, 0x20, aimed);
    if (wavy) wMiniBossY = Wave(++wMiniBossWave) + 0x38;
    if (right) {
        if (++wMiniBossX >= 0x88) SetStep(3);
    } else {
        if (--wMiniBossX < 0x30) SetStep(2);
    }
}

/* Past the far edge the original goes on to compare the speed with the near one. */
static void BounceOne(u8 *pos, u8 *speed, u8 min, u8 max)
{
    u8 a = *pos += *speed;
    if (a >= max) a = *speed = -*speed;
    if (a < min) *speed = -*speed;
}

static void Bounce(u8 *x, u8 *y)
{
    BounceOne(x, &wMiniBossSpeedX, 0x30, 0x88);
    BounceOne(y, &wMiniBossSpeedY, 0x38, 0xa8);
}

static void Circle(u8 at)
{
    wMiniBossX = wMiniBossBaseX - 15 + Wave(at);
    wMiniBossY = wMiniBossBaseY - 15 + Wave(at + 0x20);
}

static void StartBounce(bool circles)
{
    wMiniBossSpeedX = wMiniBossSpeedY = -1;
    if (circles) {
        wMiniBossBaseX = wMiniBossX;
        wMiniBossBaseY = wMiniBossY;
    }
    SetStep(3);
}

static void CanBeHit(void) { ObjectAt(wMiniBossObject)->flags = 0; }

/* Left and right by turns, less and less. */
static void Shake(void)
{
    wMiniBossX += wMiniBossStepTimer & 1 ? -wMiniBossStepTimer : wMiniBossStepTimer;
}

static void BounceAround(void)
{
    FireGuns(wMiniBossX, wMiniBossY, 0x20, true);
    Bounce(&wMiniBossX, &wMiniBossY);
}

static void CircleAround(void)
{
    FireGuns(wMiniBossX, wMiniBossY, 0x20, true);
    Bounce(&wMiniBossBaseX, &wMiniBossBaseY);
    Circle(++wMiniBossWave);
}

bool RunMiniBossStep(u16 addr)
{
    switch (addr) {
    case 0x5032: CanBeHit(); break;
    case 0x503f: Shake(); break;
    /* 0 */
    case 0x48a4: Sweep(true, false, false); break;
    case 0x48b7: Sweep(false, false, false); break;
    /* 1 */
    case 0x48d6: StartBounce(false); break;
    case 0x491e:
        SetStep(3);
        FireGuns(wMiniBossX, wMiniBossY, 0x20, false);
        Bounce(&wMiniBossX, &wMiniBossY);
        break;
    /* 2 and 4 */
    case 0x49c3: case 0x4b63: Sweep(true, true, true); break;
    case 0x49ec: case 0x4b8c: Sweep(false, true, true); break;
    /* 3 */
    case 0x4a21: StartBounce(true); break;
    case 0x4a87:
        SetStep(3);
        FireGuns(wMiniBossBaseX, wMiniBossBaseY, 0x20, true);
        Bounce(&wMiniBossBaseX, &wMiniBossBaseY);
        Circle(++wMiniBossWave >> 1);
        break;
    /* 5 */
    case 0x4bc1: StartBounce(true); break;
    case 0x4c35:
        SetStep(3);
        FireWide();
        Bounce(&wMiniBossBaseX, &wMiniBossBaseY);
        Circle(++wMiniBossWave);
        break;
    /* 6: bounces, slows down, stops to fire */
    case 0x4ccc: StartBounce(false); break;
    case 0x4cd6: SetStep(3); break;
    case 0x4d26: FireGuns(wMiniBossX, wMiniBossY, 8, true); break;
    case 0x4d70: if (!(hFrame & 1)) BounceAround(); break;
    case 0x4d75: BounceAround(); break;
    /* 7: the same in circles */
    case 0x4dd4: StartBounce(true); break;
    case 0x4dea: SetStep(3); break;
    case 0x4e3a: FireGuns(wMiniBossX, wMiniBossY, 8, true); break;
    case 0x4e84: if (!(hFrame & 1)) CircleAround(); break;
    case 0x4e89: CircleAround(); break;
    default: return false;
    }
    return true;
}

/* Explosions fly off it while the ship is repaired. */
static void Explode(void)
{
    enum { EXPLOSION_SPEEDS = 0x50e0 };
    u8 step = wMiniBossStep;
    if (!(step & 3) && wArmor != ARMOR_FULL) {
        if (wArmor > ARMOR_FULL || wArmor + 0x13 >= ARMOR_FULL) {
            wArmor = ARMOR_FULL;
        } else {
            wArmor += 0x13;
            PlaySfx(SFX_LOW_ARMOR);
        }
    }
    if (step == 0x20) {
        wMiniBoss = 0xff;
        StartMapScroll();
        wScriptRunning = 1;
        return;
    }
    wMiniBossStep++;
    if (step & 1) return;
    const u8 *speed = Rom(9, EXPLOSION_SPEEDS + (step >> 1 & 15) * 4);
    SpawnExplosion(wMiniBossX + 8, wMiniBossY + 8, RomWord(speed), RomWord(speed + 2));
}

void UpdateMiniBoss(void)
{
    if (wMiniBoss == 0xff) return;
    if (wMiniBoss >= 0x80) {
        Explode();
        return;
    }
    if (!--wMiniBossStepTimer) SetStep(wMiniBossStep + 1);
    RunMiniBossStep(wMiniBossFunc);

    Object *o = ObjectAt(wMiniBossObject);
    if (!o->hits) {
        wMiniBoss += 0x80;
        wMiniBossStep = 0;
        wObjectToFree = wMiniBossObject;
        FreeBossObject();
        return;
    }
    o->x.hi = wMiniBossX;
    o->y.hi = wMiniBossY;
}
