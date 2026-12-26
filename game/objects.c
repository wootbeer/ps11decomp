#include "level.h"
#include "objects.h"
#include <string.h>

/* The game tests a link by comparing its two bytes with each other. Of all the addresses in
 * use, only the sixth item's, $d6d6, looks empty by mistake: with six items on the screen the
 * list breaks, and the original can hang. */
struct Fixes fixes;
static bool IsLinked(const Big *link) { return fixes.items ? GetBig(link) != 0 : link->hi != link->lo; }

static void InitObjectList(u16 addr, int count, ObjectList *list)
{
    u16 prev = 0;
    list->free = addr;
    for (; count; count--) {
        Object *o = ObjectAt(addr);
        SetBig(&o->next, count == 1 ? 0 : addr + sizeof(Object));
        SetBig(&o->prev, prev);
        o->jump = 0xc3;
        prev = addr;
        addr += sizeof(Object);
    }
}

void InitObjects(void)
{
    memset(&RAM8(0xc503), 0, 0x1a);
    InitObjectList(0xd000, 25, wPlayerShots);
    InitObjectList(0xd271, 20, wEnemyShots);
    InitObjectList(0xd465, 20, wEnemies);
    InitObjectList(0xd659, 10, wItems);
    InitObjectList(0xd753, 10, wBossParts);
    InitObjectList(0xd84d, 16, wSmallExplosions);
}

/* Takes a free object and puts it first in the list. */
Object *AllocObject(ObjectList *list)
{
    Object *o = ObjectAt(list->free);
    if (!o) return NULL;
    list->free = GetBig(&o->next);
    if (list->free) SetBig(&ObjectAt(list->free)->prev, 0);

    SetBig(&o->next, list->head);
    if (list->head) SetBig(&ObjectAt(list->head)->prev, AddressOf(o));
    list->head = AddressOf(o);
    return o;
}

static void Unlink(Object *o, Word *head)
{
    if (head->v == AddressOf(o)) head->v = GetBig(&o->next);
    if (IsLinked(&o->next)) NextObject(o)->prev = o->prev;
    if (IsLinked(&o->prev)) ObjectAt(GetBig(&o->prev))->next = o->next;
}

static void MoveToFree(Object *o, Word *head, Word *free)
{
    Unlink(o, head);
    SetBig(&o->next, free->v);
    SetBig(&o->prev, 0);
    free->v = AddressOf(o);
}

static Word *Head(ObjectList *list) { return (Word *)list; }
static Word *Free(ObjectList *list) { return (Word *)list + 1; }

void FreeObject(Object *o, ObjectList *list) { MoveToFree(o, Head(list), Free(list)); }

void FreeBossObject(void) { FreeObject(ObjectAt(wObjectToFree), wBossParts); }

static void FreeDyingEnemy(Object *o) { MoveToFree(o, (Word *)&wDyingEnemies, Free(wEnemies)); }

static u8 AddBcd(u8 a, u8 b, u8 *carry)
{
    int low = (a & 15) + (b & 15) + *carry;
    int high = (a >> 4) + (b >> 4);
    if (low > 9) { low -= 10; high++; }
    *carry = high > 9;
    if (high > 9) high -= 10;
    return high << 4 | low;
}

/* Scores an enemy, leaves its item, and makes it an explosion. */
void KillEnemy(Object *o)
{
    /* The explosion is 16 pixels wide: center it. */
    o->x.hi += ((s8)o->width >> 1) - 8;
    o->y.hi += ((s8)o->height >> 1) - 8;
    SetRoutine(o, ROUTINE_ENEMY_EXPLOSION);

    u8 carry = 0;
    wScoreLow = AddBcd(wScoreLow, o->score, &carry);
    wScoreHigh = AddBcd(wScoreHigh, 0, &carry);

    o->hitFlash = 1;
    if (o->flags & OBJ_ITEM) SpawnItem(o);
    o->timer = 8;
    o->step = 6;
    o->sprite = SPRITE_EXPLOSION;

    Unlink(o, Head(wEnemies));
    if (wDyingEnemies) SetBig(&ObjectAt(wDyingEnemies)->prev, AddressOf(o));
    SetBig(&o->next, wDyingEnemies);
    SetBig(&o->prev, 0);
    wDyingEnemies = AddressOf(o);
}

void QueueSprite(u8 y, u8 x, u8 sprite, u8 flags)
{
    u8 *s = wSpriteQueue + hSpriteQueueEnd;
    hSpriteQueueEnd += 4;
    s[0] = y;
    s[1] = x;
    s[2] = sprite;
    s[3] = flags;
}

void QueueSpriteOf(u16 who, Big y, Big x, u8 sprite, u8 flags)
{
    moreSprites.owners[hSpriteQueueEnd / 4] = (struct SpriteOwner){who, y.lo, x.lo};
    QueueSprite(y.hi, x.hi, sprite, flags);
}

static bool RunRoutine(Object *o)
{
    return FindObjectRoutine(RomWord(o->routine))(o);
}

static void MoveObject(Object *o)
{
    AddBig(&o->y, GetBig(&o->ySpeed));
    AddBig(&o->x, GetBig(&o->xSpeed));
}

/* Moves and draws all the objects, then finds what hits what. */
void UpdateObjects(void)
{
    Object *next;

    for (Object *o = ObjectAt(wDyingEnemies); o; o = next) {
        bool remove = RunRoutine(o);
        next = NextObject(o);
        if (remove) {
            FreeDyingEnemy(o);
            continue;
        }
        MoveObject(o);
        QueueSpriteOf(AddressOf(o), o->y, o->x, o->sprite, 0);
    }

    for (int i = 0; i < OBJECT_LISTS; i++) {
        ObjectList *list = wPlayerShots + i;
        for (Object *o = ObjectAt(list->head); o; o = next) {
            bool remove = RunRoutine(o);
            next = NextObject(o);
            if (remove) {
                FreeObject(o, list);
                continue;
            }
            MoveObject(o);
            u8 flags = 0;
            if (o->hitFlash != 1) { /* 1 is no flash */
                o->hitFlash--;
                flags = 7;
            }
            QueueSpriteOf(AddressOf(o), o->y, o->x, o->sprite, flags);
        }
    }

    HitObjects();
}
