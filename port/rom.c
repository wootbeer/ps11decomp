/* Finds the player's own ROM and checks that it is the right one. */
#include "port.h"
#include <string.h>

static const u8 rom_sha1[20] = {0xcb, 0xed, 0xd3, 0x4a, 0x0c, 0x6a, 0x2f, 0x4e, 0x58, 0xd0,
                                0x5f, 0x0b, 0xb6, 0xd5, 0x4f, 0x7c, 0xbc, 0xda, 0x81, 0x5c};

/* ---- SHA-1 ---- */

static Uint32 Rol(Uint32 x, int n) { return x << n | x >> (32 - n); }

static void Sha1Block(Uint32 h[5], const u8 *p)
{
    Uint32 w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 16; i++, p += 4) w[i] = (Uint32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
    for (int i = 16; i < 80; i++) w[i] = Rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    for (int i = 0; i < 80; i++) {
        Uint32 f = i < 20 ? ((b & c) | (~b & d)) + 0x5a827999 : i < 40 ? (b ^ c ^ d) + 0x6ed9eba1 :
                   i < 60 ? ((b & c) | (b & d) | (c & d)) + 0x8f1bbcdc : (b ^ c ^ d) + 0xca62c1d6;
        Uint32 t = Rol(a, 5) + f + e + w[i];
        e = d; d = c; c = Rol(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}

static bool IsTheRom(const u8 *data, size_t size)
{
    if (size != ROM_SIZE) return false;
    Uint32 h[5] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
    for (size_t i = 0; i < size; i += 64) Sha1Block(h, data + i);
    u8 last[64] = {0x80};
    Uint32 bits = ROM_SIZE * 8;
    for (int i = 0; i < 4; i++) last[60 + i] = bits >> (24 - i * 8);
    Sha1Block(h, last);
    for (int i = 0; i < 20; i++)
        if ((u8)(h[i / 4] >> (24 - i % 4 * 8)) != rom_sha1[i]) return false;
    return true;
}

/* ---- Zip ---- */

typedef struct { const u8 *in, *end; Uint32 bits; int count; bool bad; } Bits;
typedef struct { u16 count[16], symbol[288]; } Huffman;

static int GetBits(Bits *b, int n)
{
    while (b->count < n) {
        if (b->in == b->end) { b->bad = true; return 0; }
        b->bits |= (Uint32)*b->in++ << b->count;
        b->count += 8;
    }
    int v = b->bits & ((1u << n) - 1);
    b->bits >>= n;
    b->count -= n;
    return v;
}

static void MakeHuffman(Huffman *h, const u8 *lengths, int n)
{
    u16 at[16];
    memset(h, 0, sizeof *h);
    for (int i = 0; i < n; i++) h->count[lengths[i]]++;
    h->count[0] = 0;
    at[1] = 0;
    for (int i = 1; i < 15; i++) at[i + 1] = at[i] + h->count[i];
    for (int i = 0; i < n; i++)
        if (lengths[i]) h->symbol[at[lengths[i]]++] = i;
}

static int Decode(Bits *b, const Huffman *h)
{
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
        code |= GetBits(b, 1);
        if (code - first < h->count[len]) return h->symbol[index + code - first];
        index += h->count[len];
        first = (first + h->count[len]) << 1;
        code <<= 1;
    }
    b->bad = true;
    return 256;
}

static bool Inflate(const u8 *in, size_t in_size, u8 *out, size_t size)
{
    static const u16 len_base[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const u8 len_extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const u16 dist_base[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const u8 order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    Bits b = {in, in + in_size, 0, 0, false};
    size_t at = 0;
    bool last = false;
    while (!last && !b.bad) {
        last = GetBits(&b, 1);
        int type = GetBits(&b, 2);
        if (type == 0) {
            b.bits = b.count = 0;
            if (b.end - b.in < 4) return false;
            size_t n = b.in[0] | b.in[1] << 8;
            b.in += 4;
            if (n > (size_t)(b.end - b.in) || n > size - at) return false;
            memcpy(out + at, b.in, n);
            b.in += n;
            at += n;
            continue;
        }
        if (type == 3) return false;
        u8 lengths[288 + 32] = {0};
        int literals = 288, distances = 30;
        if (type == 1) {
            for (int i = 0; i < 288; i++) lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            memset(lengths + 288, 5, 30);
        } else {
            Huffman codes;
            literals = GetBits(&b, 5) + 257;
            distances = GetBits(&b, 5) + 1;
            int n = GetBits(&b, 4) + 4;
            if (literals > 286 || distances > 30) return false;
            for (int i = 0; i < n; i++) lengths[order[i]] = GetBits(&b, 3);
            MakeHuffman(&codes, lengths, 19);
            memset(lengths, 0, sizeof lengths);
            for (int i = 0; i < literals + distances && !b.bad;) {
                int s = Decode(&b, &codes), value = 0, times = 1;
                if (s < 16) value = s;
                else if (s == 16) { if (!i) return false; value = lengths[i - 1]; times = 3 + GetBits(&b, 2); }
                else if (s == 17) times = 3 + GetBits(&b, 3);
                else times = 11 + GetBits(&b, 7);
                if (i + times > literals + distances) return false;
                while (times--) lengths[i++] = value;
            }
        }
        Huffman lit, dist;
        MakeHuffman(&lit, lengths, literals);
        MakeHuffman(&dist, lengths + literals, distances);
        while (!b.bad) {
            int s = Decode(&b, &lit);
            if (s == 256) break;
            if (s < 256) {
                if (at == size) return false;
                out[at++] = s;
                continue;
            }
            if ((s -= 257) >= 29) return false;
            size_t len = len_base[s] + GetBits(&b, len_extra[s]);
            int d = Decode(&b, &dist);
            if (d >= 30) return false;
            size_t back = dist_base[d] + GetBits(&b, d < 4 ? 0 : d / 2 - 1);
            if (back > at || len > size - at) return false;
            for (; len; len--, at++) out[at] = out[at - back];
        }
    }
    return !b.bad && at == size;
}

static Uint32 Le32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (Uint32)p[3] << 24; }

/* Any file in the zip of the ROM's size is tried, whatever its name. */
static u8 *RomFromZip(const u8 *zip, size_t size)
{
    u8 *rom = SDL_malloc(ROM_SIZE);
    for (size_t at = 0; rom && at + 46 <= size; at++) {
        const u8 *e = zip + at;
        if (memcmp(e, "PK\1\2", 4)) continue;
        size_t packed = Le32(e + 20), header = Le32(e + 42);
        int method = e[10] | e[11] << 8;
        if (Le32(e + 24) != ROM_SIZE || header > size - 30 || memcmp(zip + header, "PK\3\4", 4)) continue;
        size_t data = header + 30 + (zip[header + 26] | zip[header + 27] << 8) + (zip[header + 28] | zip[header + 29] << 8);
        if (data > size || packed > size - data) continue;
        if (method == 0 && packed == ROM_SIZE) memcpy(rom, zip + data, ROM_SIZE);
        else if (method != 8 || !Inflate(zip + data, packed, rom, ROM_SIZE)) continue;
        if (IsTheRom(rom, ROM_SIZE)) return rom;
    }
    SDL_free(rom);
    return NULL;
}

/* ---- Files ---- */

u8 *LoadRom(const char *path)
{
    enum { MOST = 8 << 20 }; /* a zip with only the game in it */
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE || info.size > MOST) return NULL;
    size_t size;
    u8 *data = SDL_LoadFile(path, &size);
    if (!data || IsTheRom(data, size)) return data;
    u8 *rom = size > 4 && !memcmp(data, "PK", 2) ? RomFromZip(data, size) : NULL;
    SDL_free(data);
    return rom;
}

static SDL_EnumerationResult SDLCALL TryFile(void *found, const char *folder, const char *name)
{
    const char *dot = SDL_strrchr(name, '.');
    if (!dot || (SDL_strcasecmp(dot, ".gbc") && SDL_strcasecmp(dot, ".gb") && SDL_strcasecmp(dot, ".zip"))) return SDL_ENUM_CONTINUE;
    char *path;
    SDL_asprintf(&path, "%s%s", folder, name);
    u8 *rom = LoadRom(path);
    SDL_free(path);
    if (!rom) return SDL_ENUM_CONTINUE;
    *(u8 **)found = rom;
    return SDL_ENUM_SUCCESS;
}

static u8 *RomInFolder(const char *folder)
{
    u8 *rom = NULL;
    if (folder) SDL_EnumerateDirectory(folder, TryFile, &rom);
    return rom;
}

#ifndef SDL_PLATFORM_ANDROID
static bool FileIn(const char *folder, const char *name)
{
    char *path;
    SDL_asprintf(&path, "%s%s", folder, name);
    bool there = SDL_GetPathInfo(path, NULL);
    SDL_free(path);
    return there;
}

/* Makes the file if there is none. False if the folder can't be written to. */
static bool MarkPortable(const char *folder)
{
    static const char text[] = "Settings, saved games and the ROM are kept in this folder while this file is here.\r\n"
                               "Without it they are kept in your user folder. See COMMAND_LINE.md.\r\n";
    bool there = FileIn(folder, "portable.txt");
    char *path;
    SDL_asprintf(&path, "%sportable.txt", folder);
    SDL_IOStream *f = SDL_IOFromFile(path, "ab");
    SDL_free(path);
    if (!f) return false;
    bool ok = there || SDL_WriteIO(f, text, sizeof text - 1) == sizeof text - 1;
    return SDL_CloseIO(f) && ok;
}

/* The program's own folder if portable.txt is there or it is the first start; else, or if it can't be written to, the
 * user's: %APPDATA%, ~/.local/share. */
static void ChooseFolder(char *folder, size_t size)
{
    const char *base = test.frames ? NULL : SDL_GetBasePath();
    if (base && FileIn(base, "portable.txt") && MarkPortable(base)) {
        SDL_strlcpy(folder, base, size);
        return;
    }
    char *user = SDL_GetPrefPath("wootbeer", "Project S-11"); /* makes it too */
    if (base && !(user && FileIn(user, "settings.txt")) && !FileIn(base, "settings.txt") && MarkPortable(base)) {
        SDL_strlcpy(folder, base, size);
        for (int i = 0; user && i < 2; i++) { /* it and the one it is in, if they are empty: the system refuses otherwise */
            size_t n = SDL_strlen(user);
            user[n - 1] = 0;
            SDL_RemovePath(user);
            while (--n && user[n - 1] != '/' && user[n - 1] != '\\') user[n - 1] = 0;
        }
    } else {
        SDL_strlcpy(folder, user ? user : "./", size);
    }
    SDL_free(user);
}
#endif

const char *PortFolder(void)
{
    static char folder[1024];
    if (folder[0]) return folder;
#ifdef SDL_PLATFORM_ANDROID
    SDL_snprintf(folder, sizeof folder, "%s/", SDL_GetAndroidInternalStoragePath());
#else
    if (options.data && *options.data) {
        SDL_CreateDirectory(options.data);
        SDL_snprintf(folder, sizeof folder, "%s/", options.data);
    } else {
        ChooseFolder(folder, sizeof folder);
    }
#endif
    return folder;
}

char *PortFile(const char *name)
{
    char *path;
    SDL_asprintf(&path, "%s%s", PortFolder(), name);
    return path;
}

const char *RomFolder(void)
{
    static char folder[1100];
    if (folder[0]) return folder;
    SDL_snprintf(folder, sizeof folder, "%sgamefiles/", PortFolder());
    SDL_CreateDirectory(folder);
    return folder;
}

u8 *FindRom(void)
{
    u8 *rom = NULL;
#ifndef SDL_PLATFORM_ANDROID
    const char *base = SDL_GetBasePath();
    if (base) {
        static const char *const beside[] = {"gamefiles/", "", "../gamefiles/", "../../gamefiles/"};
        for (int i = 0; i < 4 && !rom; i++) {
            char *folder;
            SDL_asprintf(&folder, "%s%s", base, beside[i]);
            rom = RomInFolder(folder);
            SDL_free(folder);
        }
    }
#endif
    return rom ? rom : RomInFolder(RomFolder());
}

bool KeepRom(const u8 *rom)
{
    char *path;
    SDL_asprintf(&path, "%sps11.gbc", RomFolder());
    bool ok = SDL_SaveFile(path, rom, ROM_SIZE);
    SDL_free(path);
    return ok;
}
