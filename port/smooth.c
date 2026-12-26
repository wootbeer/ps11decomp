/* Smooth motion: in a level, the ground and everything on it drawn where it really is, between the Game Boy's pixels,
 * as many times a frame as the screen can show. Nothing in the game changes.
 *
 * The original moves the ground a whole pixel every fifth frame. On a small screen that was fine; on a large one each
 * is a jump. Here such steps are spread over the frames until the next one. What has a speed of its own has a place
 * in 1/256 of a pixel already, and is drawn there. */
#include "port.h"
#include "hw.h"
#include "../game/level.h"

enum { FIELD = 120, MARGIN = 8, JUMP = 24, TIMES = 4 }; /* TIMES: how much larger rounded pixels are made */
enum { GROUND_W = FIELD + 2 * WIDE_SIDE + 2 * MARGIN, GROUND_H = SCREEN_H + 2 * MARGIN, SHEET = 1024 };

/* ---- Where things are ---- */

typedef struct {
    float at;               /* where the game has it */
    float late;             /* how much of its last steps is still to be shown */
    float rate;             /* and how much of that a frame */
    float before, now;      /* where it was shown last frame, and is in this one */
    int still;              /* frames since it moved */
} Axis;

static void Place(Axis *a, float at)
{
    *a = (Axis){.at = at, .before = at, .now = at, .still = 100};
}

/* ground: the ground's own move, for what stands on it and hasn't moved before. */
static void Move(Axis *a, float at, const Axis *ground, bool ship)
{
    enum { SLOWEST = 8 };
    float by = at - a->at;
    if (SDL_fabsf(by) > JUMP) {
        Place(a, at);
        return;
    }
    a->before = a->now;
    a->at = at;
    if (by == 0) {
        a->still++;
    } else {
        int frames = a->still + 1;
        bool steps = by == SDL_floorf(by) && SDL_fabsf(by) <= 2 && !ship;
        if (steps && ground && ground->still == 0 && ground->late * by > 0 && frames > SLOWEST) {
            a->late = ground->late;
            a->rate = ground->rate;
            a->still = 0;
            a->now = at - a->late;
            return;
        }
        if (steps && frames > 1 && frames <= SLOWEST) {
            a->late += by;
            a->rate = SDL_fabsf(a->late) / frames;
        } else {
            a->late = 0;
        }
        a->still = 0;
    }
    if (a->late > 0) a->late = SDL_max(0, a->late - a->rate);
    if (a->late < 0) a->late = SDL_min(0, a->late + a->rate);
    if (SDL_fabsf(a->late) < 0.001f) a->late = 0;
    a->now = at - a->late;
}

static float Between(const Axis *a, float part) { return a->before + (a->now - a->before) * part; }

/* ---- The layers ---- */

static SDL_Texture *ground_picture, *sheet;
static int made_times;
static Axis ground[2];                      /* down, right */
static u8 last_scroll[2];
static Uint32 frame_number;

/* Objects by their address, then the ship and the bomb. */
static struct { Axis axis[2]; Uint32 seen; } tracks[0x1000 + 16];

static struct Shown {
    int track;
    SDL_FRect from;         /* on the sheet */
    float dx, dy;           /* from its place */
} shown[MORE_GROUPS];
static int shown_count;
static bool ready;
static int side_now;
static Uint32 small[GROUND_H * GROUND_W], large[GROUND_H * GROUND_W * TIMES * TIMES];
static Uint32 sheet_pixels[SHEET * SHEET];

void LoseSmooth(void)
{
    if (ground_picture) SDL_DestroyTexture(ground_picture);
    if (sheet) SDL_DestroyTexture(sheet);
    ground_picture = sheet = NULL;
    ready = false;
}

static bool MakeTextures(SDL_Renderer *r, int times)
{
    if (ground_picture && sheet && made_times == times) return true;
    LoseSmooth();
    made_times = times;
    ground_picture = SDL_CreateTexture(r, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, GROUND_W * times, GROUND_H * times);
    sheet = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SHEET, SHEET);
    if (sheet) SDL_SetTextureBlendMode(sheet, SDL_BLENDMODE_BLEND_PREMULTIPLIED); /* clear pixels are 0: no dark edges */
    return ground_picture && sheet;
}

/* Each group of tiles as one picture, so that rounding its pixels leaves no seams. */
static bool DrawSheet(const struct MoreSprites *list, const Uint32 *colors, int times)
{
    enum { MOST = 96 };
    static Uint32 one[MOST * MOST], big[MOST * MOST * TIMES * TIMES];
    int x = 0, y = 0, row_h = 0;
    shown_count = 0;
    for (int i = 0; i < list->groups; i++) {
        const struct SpriteGroup *g = &list->group[i];
        int left = 1000, top = 1000, right = -1000, bottom = -1000;
        for (int n = g->first; n < g->first + g->count; n++) {
            const struct Sprite *s = &list->sprites[n];
            int dx = s->x - g->x, dy = (signed char)(s->y - g->y);
            left = SDL_min(left, dx);
            top = SDL_min(top, dy);
            right = SDL_max(right, dx + 8);
            bottom = SDL_max(bottom, dy + 16);
        }
        int w = right - left + 2, h = bottom - top + 2; /* a clear edge */
        if (g->count < 1 || w > MOST || h > MOST) return false;
        if (x + w * times > SHEET) {
            x = 0;
            y += row_h;
            row_h = 0;
        }
        if (y + h * times > SHEET) return false;
        SDL_memset(one, 0, w * h * sizeof *one);
        for (int n = g->first + g->count - 1; n >= g->first; n--) {
            const struct Sprite *s = &list->sprites[n];
            u16 tile[16][8];
            int tile_h = HwSpriteTile(s, tile);
            if (!tile_h) return false;
            Uint32 *to = one + (1 + (signed char)(s->y - g->y) - top) * w + 1 + s->x - g->x - left;
            for (int ty = 0; ty < tile_h; ty++)
                for (int tx = 0; tx < 8; tx++)
                    if (tile[ty][tx] != HW_CLEAR) to[ty * w + tx] = colors[tile[ty][tx]];
        }
        const Uint32 *from = one;
        if (times > 1) {
            RoundPixels(one, w, h, w, big);
            from = big;
        }
        for (int row = 0; row < h * times; row++)
            SDL_memcpy(sheet_pixels + (y + row) * SHEET + x, from + row * w * times, w * times * sizeof *from);
        shown[shown_count++] = (struct Shown){.track = g->who - 0xd000, .from = {x, y, w * times, h * times},
                                              .dx = left - 1 - 8, .dy = top - 1 - 16};
        x += w * times;
        row_h = SDL_max(row_h, h * times);
    }
    if (shown_count) {
        SDL_Rect used = {0, 0, SHEET, y + row_h};
        SDL_UpdateTexture(sheet, &used, sheet_pixels, SHEET * sizeof *sheet_pixels);
    }
    return true;
}

static void Follow(const struct MoreSprites *list)
{
    frame_number++;
    int top_y, top_x;
    HwTopScroll(&top_y, &top_x);
    const u8 scroll[2] = {top_y, top_x};
    for (int i = 0; i < 2; i++) {
        /* the map goes around: only its moves count. A bomb's blast and the warp before a boss have places of their own */
        signed char by = last_scroll[i] - scroll[i];
        last_scroll[i] = scroll[i];
        if (HwGroundIsOther()) Place(&ground[i], 0);
        else if (SDL_abs(by) >= MARGIN / 2) Place(&ground[i], ground[i].at);
        else {
            float at = ground[i].at + by;
            Move(&ground[i], at, NULL, false);
            if (at > 4096 || at < -4096) { /* keep the fractions exact */
                ground[i].at -= at;
                ground[i].before -= at;
                ground[i].now -= at;
            }
        }
    }
    for (int i = 0; i < list->groups; i++) {
        const struct SpriteGroup *g = &list->group[i];
        int n = g->who - 0xd000;
        const float at[2] = {g->y + g->y_part / 256.0f, g->x + g->x_part / 256.0f};
        bool goes_on = tracks[n].seen == frame_number - 1;
        for (int k = 0; k < 2; k++) {
            Axis *a = &tracks[n].axis[k];
            if (goes_on) Move(a, at[k], &ground[k], g->who >= SPRITE_OF_SHIP);
            else Place(a, at[k]);
        }
        tracks[n].seen = frame_number;
    }
}

void MakeSmooth(SDL_Renderer *r, const struct MoreSprites *list, const Uint32 *colors, int side, bool rounded)
{
    static u16 pixels[GROUND_H][GROUND_W];
    const int times = rounded ? TIMES : 1;
    ready = false;
    if (!list || !HwInLevel()) return;
    side_now = side;
    Follow(list);
    if (!MakeTextures(r, times)) return;
    if (!HwDrawGround(pixels[0], GROUND_W, side, MARGIN)) return;
    int w = FIELD + 2 * side + 2 * MARGIN;
    for (int y = 0; y < GROUND_H; y++)
        for (int x = 0; x < w; x++) small[y * w + x] = colors[pixels[y][x] & 0x7fff];
    if (rounded) RoundPixels(small, w, GROUND_H, w, large);
    SDL_UpdateTexture(ground_picture, &(SDL_Rect){0, 0, w * times, GROUND_H * times}, rounded ? large : small, w * times * sizeof(Uint32));
    ready = DrawSheet(list, colors, times);
}

bool SmoothReady(void) { return ready; }

/* Over the plain picture's field, in the picture that `at` is the top left of. */
void DrawSmooth(SDL_Renderer *r, float at_x, float at_y, float scale, float part, SDL_ScaleMode mode)
{
    if (!ready) return;
    const int w = FIELD + 2 * side_now;
    const SDL_Rect field = {(int)at_x, (int)at_y, (int)SDL_ceilf(w * scale), (int)SDL_ceilf(SCREEN_H * scale)};
    /* to the screen's pixels: the same for all, so that nothing trembles against the ground */
    float down = SDL_roundf((Between(&ground[0], part) - ground[0].at) * scale);
    float right = SDL_roundf((Between(&ground[1], part) - ground[1].at) * scale);
    SDL_SetRenderClipRect(r, &field);
    SDL_SetTextureScaleMode(ground_picture, mode);
    SDL_SetTextureScaleMode(sheet, mode);
    SDL_FRect from = {0, 0, (w + 2 * MARGIN) * made_times, GROUND_H * made_times};
    SDL_FRect to = {at_x + right - MARGIN * scale, at_y + down - MARGIN * scale, (w + 2 * MARGIN) * scale, GROUND_H * scale};
    SDL_RenderTexture(r, ground_picture, &from, &to);
    for (int i = shown_count - 1; i >= 0; i--) {
        const struct Shown *s = &shown[i];
        const Axis *a = tracks[s->track].axis;
        /* its place rounded, not its corner: what is on the ground moves in the same steps as the ground */
        float y = SDL_roundf(Between(&a[0], part) * scale) + s->dy * scale;
        float x = SDL_roundf(Between(&a[1], part) * scale) + (s->dx + side_now) * scale;
        to = (SDL_FRect){at_x + x, at_y + y, s->from.w / made_times * scale, s->from.h / made_times * scale};
        SDL_RenderTexture(r, sheet, &s->from, &to);
    }
    SDL_SetRenderClipRect(r, NULL);
}

/* ---- Rounded pixels ---- */

static Uint32 Mix(Uint32 a, Uint32 b) { return (a & b) + ((a ^ b) >> 1 & 0x7f7f7f7f); }

/* The Game Boy has few colors, so its artists made shades of two in a checkerboard. Large pixels show the board: here
 * such places get the shade that was meant. */
static void Blend(const Uint32 *from, int w, int h, int pitch, Uint32 *to)
{
    enum { ALIKE = 3 };
    for (int y = 0; y < h; y++) {
        const Uint32 *row = from + y * pitch;
        for (int x = 0; x < w; x++) {
            const Uint32 e = row[x];
            to[y * w + x] = e;
            /* past the picture's edge it goes on mirrored: so does a checkerboard */
            const Uint32 *up = y ? row - pitch : row + pitch, *down = y < h - 1 ? row + pitch : row - pitch;
            const int l = x ? x - 1 : x + 1, r = x < w - 1 ? x + 1 : x - 1;
            const Uint32 other = row[l];
            if (other == e || !(other >> 24) || !(e >> 24) || row[r] != other || up[x] != other || down[x] != other) continue;
            if ((up[l] == e) + (up[r] == e) + (down[l] == e) + (down[r] == e) >= ALIKE) to[y * w + x] = Mix(e, other);
        }
    }
}

/* From Scale2x (Andrea Mazzoleni): a corner between two neighbors of one color takes that color. Only where the
 * pixel is part of a shape and not a dot or a thin line's end, so that letters stay as they are. */
static void Twice(const Uint32 *from, int w, int h, Uint32 *to)
{
    for (int y = 0; y < h; y++) {
        const Uint32 *row = from + y * w, *up = y ? row - w : row, *down = y < h - 1 ? row + w : row;
        Uint32 *a = to + y * 2 * w * 2, *b = a + w * 2;
        for (int x = 0; x < w; x++) {
            const int left = x ? x - 1 : x, right = x < w - 1 ? x + 1 : x;
            const Uint32 e = row[x], l = row[left], r = row[right], u = up[x], d = down[x];
            a[x * 2] = a[x * 2 + 1] = b[x * 2] = b[x * 2 + 1] = e;
            if (u == d || l == r) continue;
            const bool ul = up[left] == e, ur = up[right] == e, dl = down[left] == e, dr = down[right] == e;
            if (l == u && (ur || dl) && (r == e || d == e)) a[x * 2] = l;
            if (u == r && (ul || dr) && (l == e || d == e)) a[x * 2 + 1] = r;
            if (l == d && (ul || dr) && (r == e || u == e)) b[x * 2] = l;
            if (d == r && (ur || dl) && (l == e || u == e)) b[x * 2 + 1] = r;
        }
    }
}

/* Four times as large, w * 4 a line. */
void RoundPixels(const Uint32 *from, int w, int h, int pitch, Uint32 *to)
{
    static Uint32 blended[GROUND_W * (SCREEN_H + 64)], half[GROUND_W * (SCREEN_H + 64) * 4];
    SDL_assert(w * h <= (int)SDL_arraysize(blended));
    Blend(from, w, h, pitch, blended);
    Twice(blended, w, h, half);
    Twice(half, w * 2, h * 2, to);
}
