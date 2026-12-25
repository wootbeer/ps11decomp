#include "level.h"
#include <string.h>

/* An enemy of a script: type, Y, Y speed, X, X speed, parameter, the item it leaves. */
static void ScriptEnemy(u8 type, const u8 *p)
{
    const u8 *t = Rom(0, ROM_OBJECT_TYPES + type * 8);
    Object *o = AllocObject(wEnemies);
    if (!o) return;
    SetBig(&o->y, (u8)(p[0] + 0x28) << 8);
    memcpy(&o->ySpeed, p + 1, 2);
    SetBig(&o->x, (u8)(p[3] + 0x28) << 8);
    memcpy(&o->xSpeed, p + 4, 2);
    o->param = p[6];
    o->height = t[0];
    o->width = t[1];
    o->sprite = t[2];
    o->hits = t[3];
    o->timer = o->step = 0;
    o->score = t[4];
    SetRoutine(o, RomWord(t + 5));
    o->hitFlash = 1;
    o->flags = t[7] | p[7];
}

/* An event takes over from the script until it sets wScriptRunning again. */
static void ScriptEvent(u8 event)
{
    const u8 *state = Rom(0, ROM_EVENT_STATES + event * 4);
    wStateFunc = RomWord(state);
    wStateBank = RomWord(state + 2);
    wScriptRunning = 0;
}

/* A step of the level's script, each time the map moves. When the delay is over it does a line:
 * a count, that many items, and the delay to the next line. */
void RunLevelScript(void)
{
    if (!wScriptRunning || --wScriptDelay) return;

    const u8 *start = At(wScriptBank, wScriptPtr), *p = start;
    for (u8 count = *p++; count; count--) {
        u8 item = *p++;
        if (item == 0) {
            wScriptRunning = 0;
            wLevelDone = 1;
            break;
        } else if (item < 0x60) {
            ScriptEnemy(item - 1, p);
            p += 8;
        } else if (item < 0x80) {
            ScriptEvent(item - 0x60);
        } else if (item < 0xa0) {
            PlaySong(item - 0x80);
        } else if (item < 0xc0) {
            /* nothing */
        } else if (item < 0xfe) {
            wMiniBoss = item - 0xc0;
            SpawnMiniBoss();
        } else if (item == 0xfe) {
            wRowsLeft = RomWord(p);
            p += 2;
        } else {
            wPaletteToLoad = *p++;
            memcpy(wPalette + wPaletteToLoad * 8, p, 8);
            p += 8;
        }
    }
    wScriptDelay = *p++;
    wScriptPtr += p - start;
}
