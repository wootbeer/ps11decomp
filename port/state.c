/* Keeping the game and going back to it.
 *
 * All of the game is in its memory and the hardware's registers, and at a LevelFrame no C function is
 * half-way through anything. So a copy taken there can be gone on with later, exactly. Between levels
 * there is nothing to keep: the latest copy is then of the level that was played. */
#include "port.h"
#include "hw.h"
#include <stddef.h>
#include <string.h>

enum { MEMORY = sizeof(GameMemory) - offsetof(GameMemory, vram), HARDWARE_MOST = 1024, MOST = MEMORY + HARDWARE_MOST };

static struct { u8 data[MOST]; } latest;
static int state_size;
static bool have, playing_now;

static void Take(u8 *to)
{
    memcpy(to, mem.vram, MEMORY);
    HwSaveState(to + MEMORY);
}

static void PutBack(const u8 *from)
{
    memcpy(mem.vram, from, MEMORY);
    HwLoadState(from + MEMORY);
}

/* ---- Rewind: for each frame, what to change to get the one before ---- */

enum { RING = 24 << 20, FRAMES = 60 * 120 };
static u8 *ring;
static struct { int at, size; } frames[FRAMES];
static int first, count, end;

void ForgetRewind(void)
{
    first = count = end = 0;
}

/* The two, one over the other by XOR: a word of how many bytes are the same, a word of how many
 * aren't, those. */
static int Difference(const u8 *a, const u8 *b, u8 *to)
{
    u8 *start = to;
    int i = 0;
    while (i < state_size) {
        int same = i, other;
        while (i < state_size && i - same < 0xffff && a[i] == b[i]) i++;
        same = i - same;
        other = i;
        while (i < state_size && i - other < 0xffff && (a[i] != b[i] || (i + 1 < state_size && a[i + 1] != b[i + 1]))) i++;
        other = i - other;
        *to++ = same; *to++ = same >> 8; *to++ = other; *to++ = other >> 8;
        for (int k = i - other; k < i; k++) *to++ = a[k] ^ b[k];
    }
    return to - start;
}

static void DropFirst(void)
{
    first = (first + 1) % FRAMES;
    count--;
}

static void Remember(const u8 *data, int size)
{
    if (!ring && !(ring = SDL_malloc(RING))) return;
    if (end + size > RING) {
        while (count && frames[first].at >= end) DropFirst();
        end = 0;
    }
    while (count && frames[first].at < end + size && frames[first].at + frames[first].size > end) DropFirst();
    if (count == FRAMES) DropFirst();
    int i = (first + count++) % FRAMES;
    frames[i].at = end;
    frames[i].size = size;
    memcpy(ring + end, data, size);
    end += size;
}

bool RewindFrame(void)
{
    if (!have || !count) return false;
    int i = (first + --count) % FRAMES;
    const u8 *p = ring + frames[i].at, *stop = p + frames[i].size;
    end = frames[i].at;
    for (int at = 0; p < stop;) {
        at += p[0] | p[1] << 8;
        int n = p[2] | p[3] << 8;
        for (p += 4; n; n--) latest.data[at++] ^= *p++;
    }
    PutBack(latest.data);
    return true;
}

void StateFrame(bool playing)
{
    static u8 now[MOST], change[MOST * 3];
    playing_now = playing;
    if (!playing) return;
    state_size = MEMORY + HwStateSize();
    SDL_assert_always(HwStateSize() <= HARDWARE_MOST);
    Take(now);
    if (!settings.rewind) ForgetRewind();
    else if (have && memcmp(now, latest.data, state_size)) Remember(change, Difference(now, latest.data, change));
    memcpy(latest.data, now, state_size);
    have = true;
}

void PictureAgain(void)
{
    static u8 now[MOST];
    Take(now);
    MakePicture(); /* the line effects change some of it */
    PutBack(now);
}

void StateRestore(void) { PutBack(latest.data); }

bool StateInLevel(void) { return have && playing_now; }

/* ---- Files ---- */

typedef struct {
    char mark[8];
    Uint32 version, size, check, helped;
} Header;
enum { VERSION = 1 };
static const char mark[8] = "PS11SAVE";

static char *SlotPath(int slot)
{
    char *path;
    if (slot == LAST_SLOT) SDL_asprintf(&path, "%slast.state", PortFolder());
    else SDL_asprintf(&path, "%ssave%d.state", PortFolder(), slot);
    return path;
}

bool SaveSlot(int slot)
{
    if (!StateInLevel()) return false;
    Header h = {.version = VERSION, .size = state_size, .check = SDL_crc32(0, latest.data, state_size), .helped = helped};
    memcpy(h.mark, mark, sizeof mark);
    char *path = SlotPath(slot), *temp;
    SDL_asprintf(&temp, "%s.new", path);
    SDL_IOStream *f = SDL_IOFromFile(temp, "wb");
    bool ok = f && SDL_WriteIO(f, &h, sizeof h) == sizeof h && SDL_WriteIO(f, latest.data, state_size) == (size_t)state_size;
    if (f) ok = SDL_CloseIO(f) && ok;
    ok = ok && SDL_RenamePath(temp, path);
    SDL_free(temp);
    SDL_free(path);
    return ok;
}

/* The file's state, to SDL_free, or NULL. */
static u8 *ReadSlot(int slot, bool *was_helped)
{
    size_t size;
    char *path = SlotPath(slot);
    u8 *file = SDL_LoadFile(path, &size);
    SDL_free(path);
    if (!file) return NULL;
    Header h;
    int want = MEMORY + HwStateSize();
    if (size == sizeof h + want) {
        memcpy(&h, file, sizeof h);
        if (!memcmp(h.mark, mark, sizeof mark) && h.version == VERSION && h.size == (Uint32)want &&
            h.check == SDL_crc32(0, file + sizeof h, want)) {
            if (was_helped) *was_helped = h.helped;
            memmove(file, file + sizeof h, want);
            return file;
        }
    }
    SDL_free(file);
    return NULL;
}

bool LoadSlot(int slot)
{
    u8 *data = ReadSlot(slot, &helped);
    if (!data) return false;
    state_size = MEMORY + HwStateSize();
    memcpy(latest.data, data, state_size);
    SDL_free(data);
    PutBack(latest.data);
    ForgetRewind();
    have = true;
    return true;
}

bool SlotInfo(int slot, char *text, size_t size)
{
    char *path = SlotPath(slot);
    SDL_PathInfo info;
    bool there = SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
    SDL_free(path);
    u8 *data = there ? ReadSlot(slot, NULL) : NULL;
    if (!data) {
        SDL_strlcpy(text, there ? "(can't be read)" : "(empty)", size);
        return false;
    }
    const u8 *ram = data + offsetof(GameMemory, wram) - offsetof(GameMemory, vram);
    SDL_DateTime t;
    SDL_TimeToDateTime(info.modify_time, &t, true);
    SDL_snprintf(text, size, "Level %d  %02x%02x  %02d-%02d %02d:%02d", ram[0x1d4] + 1, ram[0x1d6], ram[0x1d7],
                 t.month, t.day, t.hour, t.minute);
    SDL_free(data);
    return true;
}
