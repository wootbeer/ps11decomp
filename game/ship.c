#include "level.h"
#include "objects.h"

/* What steers the ship in play: Player_ReadInput. */
enum { PLAYER_READ_INPUT = 0x5c0b };

void NewGame(void)
{
    wPlayerFunc = PLAYER_READ_INPUT;
    wShipSprite = 0;
    wWeapon = WEAPON_LASER << 4;
    wLives = wStartLives;
    wUnusedShip = 0;
    wFireDelay = 0;
    wBombTimer = 0;
    wBombFlash = 0;
    wFlashFrame = 0;
    wScoreHigh = wScoreLow = 0;
}

/* A new ship flies in from below, blinking. */
void ResetShip(void)
{
    wShipBlink = 0x78;
    wAutopilot = 0x1e;
    wTargetX.hi = wAutopilotX = 0x70;
    wTargetY.hi = wAutopilotY = 0xa8;
    hShipX.hi = 0x70;
    hShipY.hi = 0xd1;
    wBombs = 2;
    wArmor = ARMOR_FULL;
    wShipHitFlash = 0;
    wShipExplosion = 0;
    wReloadTimer = 0;
}

/* A volley: the sound, the reload time, the delay while B is held, the number of shots, the shots. */
void FireWeapon(void)
{
    if (wReloadTimer) return;
    u8 weapon = wWeapon >> 4, power = wWeapon & 15;
    const u8 *p = Rom(1, RomWord(Rom(1, ROM_WEAPONS + weapon * 2)));
    p = Rom(1, RomWord(p + power * 2));

    if (!wBombFlash && !wBombTimer) PlaySfx(p[0]);
    wReloadTimer = p[1];
    wFireDelay = p[2];
    int count = p[3];
    p += 4;
    if (wFlameHeat != 0xfe) wFlameHeat++;

    for (; count; count--) {
        Object *o = AllocObject(wPlayerShots);
        if (!o) return;
        p = PlaceShot(o, p, hShipX.hi, hShipY.hi);
        if (weapon == WEAPON_FALLING_FLAME) {
            /* It spreads at random, and rises slower the longer it burns. */
            u8 random = ReadIo(IO_DIV);
            SetBig(&o->xSpeed, (s8)(random << 4 | random >> 4));
            unsigned speed = GetBig(&o->ySpeed) + wFlameHeat * 16;
            SetBig(&o->ySpeed, speed);
            if (speed > 0xffff) o->ySpeed.hi = 0xff;
        }
    }
}

/* One step to where the autopilot goes. */
static u16 AutopilotStep(u8 from, u8 to)
{
    return from < to ? 0x0100 : from == to ? 0 : 0xff00;
}

static void MoveTarget(Big *target, u16 step, u8 min, u8 max)
{
    AddBig(target, step);
    if (target->hi < min) target->hi = min;
    if (target->hi > max) target->hi = max;
}

/* The ship covers an eighth of what's left to its target each frame. */
static void Glide(Big *pos, const Big *target)
{
    AddBig(pos, (s16)(GetBig(target) - GetBig(pos)) >> 3);
}

void UpdateShip(void)
{
    if (wShipExplosion) return;

    if (wAutopilot == 1) {
        if (hShipKeysPressed & KEY_A) DropBomb();
        if (wFireDelay) wFireDelay--;
        if (hShipKeysPressed & KEY_B) wFireDelay = 0;
        if (!(hShipKeys & KEY_B)) wFlameHeat = 0;
        else if (hFrame & 1 && !wFireDelay) FireWeapon();
    }

    u16 stepX = 0, stepY = 0;
    if (hShipKeys & KEY_UP) stepY = -0x0200;
    if (hShipKeys & KEY_DOWN) stepY = 0x0200;
    if (hShipKeys & KEY_LEFT) stepX = -0x0200;
    if (hShipKeys & KEY_RIGHT) stepX = 0x0200;

    if (wAutopilot != 1) {
        wAutopilot--;
        stepY = AutopilotStep(wTargetY.hi, wAutopilotY);
    }
    MoveTarget(&wTargetY, stepY, 0x5b, 0xc1);
    /* Its last frame already has the keys steer sideways. */
    if (wAutopilot != 1) stepX = AutopilotStep(wTargetX.hi, wAutopilotX);
    MoveTarget(&wTargetX, stepX, 0x37, 0xa0);

    Glide(&hShipX, &wTargetX);
    Glide(&hShipY, &wTargetY);
}

static void DrawShipSprite(void)
{
    if (wShipExplosion) {
        QueueSpriteOf(SPRITE_OF_EXPLODING_SHIP, (Big){hShipY.hi - 7, 0}, (Big){hShipX.hi - 7, 0}, SPRITE_EXPLOSION + (wShipExplosion >> 4), 0);
        return;
    }
    if (wShipBlink) {
        wShipBlink--;
        if (wShipBlink & 2) return;
    }
    u8 flags = 0;
    if (wShipHitFlash) {
        wShipHitFlash--;
        flags = 7;
    }
    QueueSpriteOf(SPRITE_OF_SHIP, hShipY, hShipX, wShipSprite + (hFrame >> 1 & 1), flags);
}

void DrawShip(void)
{
    DrawShipSprite();
    if (wArmor >= 0x38 || wShipExplosion) return;

    /* Low armor: an alarm, some repair, and the ship smokes. */
    if (!(hFrame & 0x3f)) {
        PlaySfx(SFX_LOW_ARMOR);
        wArmor++;
    }
    if (wScrollTimer == 1) {
        u8 random = ReadIo(IO_DIV);
        SpawnExplosion(hShipX.hi - 8, hShipY.hi, (s8)(random << 4 | random >> 4), 0x0100);
        wShipHitFlash = (hFrame & 3) | 1;
    }
}

static void PutTile(u16 addr, u8 tile) { mem.vram[0][addr - 0x8000] = tile; }

void DrawStatusBar(void)
{
    enum { ROW = 0x20, TILE_LIFE = 0xa4, TILE_DIGITS = 0xac, TILE_BOMBS = 0xc4, TILE_NONE = 0xdb };
    enum { TILE_ARMOR_EMPTY = 0xbb, TILE_ARMOR_TOP = 0xbc, TILE_ARMOR = 0xbd, ARMOR_TILES = 9 };

    for (int i = 0; i < 6; i++)
        PutTile(0x9d01 + i / 2 * ROW + i % 2, i < wLives ? TILE_LIFE : TILE_NONE);
    PutTile(0x9d82, TILE_BOMBS + wBombs);
    PutTile(0x9cc1, TILE_NONE + (wWeapon & 15)); /* no tile, then the numbers */

    PutTile(0x9e01, TILE_DIGITS + (wScoreHigh >> 4));
    PutTile(0x9e02, TILE_DIGITS + (wScoreHigh & 15));
    PutTile(0x9e03, TILE_DIGITS + (wScoreLow >> 4));
    PutTile(0x9e04, TILE_DIGITS + (wScoreLow & 15));

    int armor = (u8)(wArmor + 15) >> 4;
    if (armor > ARMOR_TILES) armor = ARMOR_TILES;
    for (int i = 0; i < ARMOR_TILES; i++) {
        int left = ARMOR_TILES - i;
        PutTile(0x9cc4 + i * ROW, left > armor ? TILE_ARMOR_EMPTY : left == armor ? TILE_ARMOR_TOP : TILE_ARMOR);
    }
}
