/* The game's picture on the player's screen: as it is, wider, or upright with the status bar under the field. */
#include "port.h"
#include "hw.h"
#include "../game/level.h"
#include <string.h>

static SDL_Window *window;
static SDL_Renderer *renderer;
enum { FIELD_W = 120, BAR_W = SCREEN_W - FIELD_W, TALL_BAR = 44, MOST_H = SCREEN_H + TALL_BAR };
static SDL_Texture *turned;     /* the screen before it is turned */
static int turned_w, turned_h;
static SDL_Texture *game;       /* WIDE_W x MOST_H, of which the first picture_w x picture_h are used */
static SDL_Texture *rounded;    /* the same with rounded pixels, 4 times as large */
static SDL_Texture *big;        /* the same, each pixel a whole number of times as large: for scales that aren't */
static SDL_Texture *mask;       /* the lines of a filter, over the picture's place on the screen */
static int big_scale, mask_filter, mask_w, mask_h;
static int picture_w = SCREEN_W, picture_h = SCREEN_H;
static Uint32 rgb[MOST_H][WIDE_W];

static bool MakeGameTexture(void)
{
    game = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, WIDE_W, MOST_H);
    return game;
}

bool OpenPicture(SDL_Window *w, SDL_Renderer *r)
{
    window = w;
    renderer = r;
    return MakeGameTexture();
}

static bool lost;

void LoseTextures(void) { lost = true; }

static void MakeTexturesAgain(void)
{
    SDL_Texture **const all[] = {&turned, &game, &rounded, &big, &mask};
    lost = false;
    LoseSmooth();
    for (int i = 0; i < 5; i++) {
        if (*all[i]) SDL_DestroyTexture(*all[i]);
        *all[i] = NULL;
    }
    if (MakeGameTexture()) SDL_UpdateTexture(game, NULL, rgb, sizeof rgb[0]); /* the menu shows the latest again */
}

void PictureShape(int *w, int *h)
{
    bool swap = settings.turn;
    int shape_w = settings.tall ? FIELD_W : settings.wide ? WIDE_W : SCREEN_W, shape_h = settings.tall ? MOST_H : SCREEN_H;
    *w = swap ? shape_h : shape_w;
    *h = swap ? shape_w : shape_h;
}

void StartScreen(void)
{
    if (lost) MakeTexturesAgain();
    if (!settings.turn) return;
    int w, h;
    SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
    if (!turned || turned_w != h || turned_h != w) {
        if (turned) SDL_DestroyTexture(turned);
        turned_w = h;
        turned_h = w;
        turned = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, turned_w, turned_h);
    }
    if (turned) SDL_SetRenderTarget(renderer, turned);
}

void ShowScreen(void)
{
    if (test.screens && test.frame >= test.frames - 200) { /* they are large */
        static int number;
        char name[512];
        SDL_Surface *s = SDL_RenderReadPixels(renderer, NULL);
        SDL_snprintf(name, sizeof name, "%s%05d.bmp", test.screens, number++);
        if (s) SDL_SaveBMP(s, name);
        SDL_DestroySurface(s);
    }
    if (SDL_GetRenderTarget(renderer)) {
        SDL_SetRenderTarget(renderer, NULL);
        SDL_FRect at = {(turned_h - turned_w) / 2.0f, (turned_w - turned_h) / 2.0f, turned_w, turned_h};
        SDL_SetTextureScaleMode(turned, SDL_SCALEMODE_NEAREST);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        SDL_RenderTextureRotated(renderer, turned, NULL, &at, settings.turn == TURN_RIGHT ? 90 : 270, NULL, SDL_FLIP_NONE);
    }
    SDL_RenderPresent(renderer);
}

void ScreenPoint(float *x, float *y)
{
    float at_x = *x, at_y = *y;
    if (settings.turn == TURN_RIGHT) *x = at_y, *y = 1 - at_x;
    if (settings.turn == TURN_LEFT) *x = 1 - at_y, *y = at_x;
}

static Uint32 Rgb(u16 c)
{
    int r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
    if (settings.lcd_colors) { /* about what the Game Boy Color's own screen makes of them: softer, mixed */
        int r2 = SDL_min(r * 26 + g * 4 + b * 2, 960) >> 2, g2 = SDL_min(g * 24 + b * 8, 960) >> 2;
        int b2 = SDL_min(r * 6 + g * 4 + b * 22, 960) >> 2;
        return 0xff000000 | (Uint32)r2 << 16 | g2 << 8 | b2;
    }
    return 0xff000000 | (Uint32)(r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

/* All of the frame's sprites, from when mem.oam got the 40 of the same frame. */
static struct MoreSprites shown;

void TakeSprites(void)
{
    if (moreSprites.on) shown = moreSprites;
}

/* How much wider the picture can be on each side in this window. */
static int Side(void)
{
    int w, h;
    if (!settings.wide) return 0;
    SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
    float scale = (float)h / SCREEN_H;
    if (scale > 1 && settings.scale == SCALE_WHOLE) scale = SDL_floorf(scale);
    return SDL_clamp((int)((w / scale - SCREEN_W) / 2), 0, WIDE_SIDE);
}

static bool Upright(void)
{
    int w, h;
    SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
    return h > w;
}

static u16 picture[MOST_H][WIDE_W];
static int side_shown;

/* The screens that aren't a level's: where the background is the same at both ends of most lines (the title, the
 * first logo) it goes on at the sides, else they are black. */
static void FillSides(int side)
{
    enum { TILE = 8, BLACK = 0 };
    int same = 0;
    bool pattern[SCREEN_H];
    for (int y = 0; y < SCREEN_H; y++) {
        const u16 *line = picture[y], *end = line + SCREEN_W;
        pattern[y] = !memcmp(line, end - TILE, TILE * sizeof *line);
        same += line[0] != BLACK && (pattern[y] || line[0] == end[-1]);
    }
    for (int y = 0; y < SCREEN_H; y++) {
        u16 *line = picture[y], tile[TILE];
        for (int x = 0; x < TILE; x++) tile[x] = same < SCREEN_H / 2 ? BLACK : line[pattern[y] ? x : 0];
        memmove(line + side, line, SCREEN_W * sizeof *line);
        for (int x = 0; x < side; x++) {
            line[side - 1 - x] = tile[TILE - 1 - x % TILE];
            line[side + SCREEN_W + x] = tile[x % TILE];
        }
    }
}

/* From the status bar at the right of the field to a place in the strip under it. */
static void MovePart(u16 bar[SCREEN_H][BAR_W], int from_x, int from_y, int w, int h, int x, int y)
{
    for (int i = 0; i < h; i++) memcpy(&picture[SCREEN_H + y + i][x], &bar[from_y + i][from_x], w * sizeof(u16));
}

static void MakeTall(void)
{
    enum { FRAME_X = 1, FRAME = 3, LETTERS = 5, LETTERS_X = 26, GAUGE_X = 32, GAUGE_Y = 48, GAUGE = 72, RAIL_X = 29 };
    enum { PARTS_Y = 20, SHIPS = 6, SHIPS_X = 30 };
    static const u8 letters_y[LETTERS] = {41, 46, 52, 57, 62};
    u16 bar[SCREEN_H][BAR_W];
    for (int y = 0; y < SCREEN_H; y++) memcpy(bar[y], &picture[y][FIELD_W], sizeof bar[y]);
    u16 empty = bar[0][0];
    for (int y = SCREEN_H; y < MOST_H; y++)
        for (int x = 0; x < FIELD_W; x++) picture[y][x] = empty;

    for (int y = 0; y < FRAME; y++)
        for (int x = 0; x < FIELD_W; x++) picture[SCREEN_H + y][x] = bar[0][FRAME_X + y];
    /* the armor's gauge lies on its side, full at the right */
    for (int i = 0; i < LETTERS; i++) MovePart(bar, LETTERS_X, letters_y[i], 3, i == 1 || i == 4 ? 5 : 4, 10 + i * 5, 8);
    for (int i = 0; i < GAUGE; i++) {
        const u16 *from = bar[GAUGE_Y + GAUGE - 1 - i];
        for (int y = 0; y < 8; y++) picture[SCREEN_H + 6 + y][38 + i] = from[GAUGE_X + y];
        picture[SCREEN_H + 15][38 + i] = bar[GAUGE_Y + GAUGE - 1 - i % 32][RAIL_X];
    }
    MovePart(bar, 8, 43, 16, 13, 6, PARTS_Y);           /* weapon and its power */
    MovePart(bar, 8, 59, 16, 5, SHIPS_X + 4, PARTS_Y);
    for (int i = 0; i < SHIPS; i++)
        MovePart(bar, 8 + i % 2 * 8, 64 + i / 2 * 8, 8, 8, SHIPS_X + i % 3 * 8, PARTS_Y + 6 + i / 3 * 8);
    MovePart(bar, 8, 91, 17, 13, 61, PARTS_Y);          /* bombs */
    MovePart(bar, 8, 129, 32, 13, 84, PARTS_Y);         /* score */
    picture_w = FIELD_W;
    picture_h = MOST_H;
}

void MakePicture(void)
{
    /* only while they are the same frame's: menus and loaded games have no list */
    bool listed = moreSprites.on && !memcmp(shown.oam, mem.oam, sizeof mem.oam);
    if (listed)
        HwSprites(shown.sprites, shown.count);
    else
        HwSprites(NULL, 0);
    bool tall = settings.tall && Upright();
    int side = tall ? 0 : Side();
    side_shown = side;
    picture_w = HwDrawWide(picture, side);
    picture_h = SCREEN_H;
    if (tall && HwInLevel()) MakeTall();
    if (side && !HwInLevel()) {
        FillSides(side);
        picture_w += side * 2;
    }
    static Uint32 colors[0x8000];
    static int colors_for = -1;
    if (colors_for != settings.lcd_colors) {
        for (int i = 0; i < 0x8000; i++) colors[i] = Rgb(i);
        colors_for = settings.lcd_colors;
    }
    for (int y = 0; y < picture_h; y++)
        for (int x = 0; x < picture_w; x++) rgb[y][x] = colors[picture[y][x] & 0x7fff];
    SDL_UpdateTexture(game, NULL, rgb, sizeof rgb[0]);
    MakeSmooth(renderer, settings.motion && listed ? &shown : NULL, colors, side, settings.filter == FILTER_ROUNDED);
}

/* Only when it is shown: the menu may have changed the filter since. */
static SDL_Texture *Rounded(void)
{
    enum { TIMES = 4 };
    static Uint32 large[MOST_H * WIDE_W * TIMES * TIMES];
    if (!rounded) rounded = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, WIDE_W * TIMES, MOST_H * TIMES);
    if (!rounded) return NULL;
    RoundPixels(rgb[0], picture_w, picture_h, WIDE_W, large);
    SDL_UpdateTexture(rounded, &(SDL_Rect){0, 0, picture_w * TIMES, picture_h * TIMES}, large, picture_w * TIMES * sizeof(Uint32));
    return rounded;
}

bool SavePicture(const char *path)
{
    SDL_Surface *s = SDL_CreateSurfaceFrom(picture_w, picture_h, SDL_PIXELFORMAT_XRGB8888, rgb, sizeof rgb[0]);
    bool ok = SDL_SaveBMP(s, path);
    SDL_DestroySurface(s);
    return ok;
}

/* In the middle; near the top on an upright screen, which has the touch buttons below. A tall picture leaves
 * them their place. */
static SDL_FRect RectOn(int w, int h)
{
    int top = 0, free_h = h;
    if (settings.tall && h > w && TouchShown()) {
        SDL_Rect safe; /* not under a phone's camera */
        if (!settings.turn && SDL_GetWindowSafeArea(window, &safe)) top = safe.y * SDL_GetWindowPixelDensity(window);
        free_h -= top + (int)TouchHeight();
    }
    float scale = SDL_min((float)w / picture_w, (float)free_h / picture_h);
    if (scale > 1 && settings.scale == SCALE_WHOLE) scale = SDL_floorf(scale);
    SDL_FRect r = {0, 0, SDL_floorf(picture_w * scale), SDL_floorf(picture_h * scale)};
    r.x = SDL_floorf((w - r.w) / 2);
    r.y = SDL_floorf((h - r.h) / 2);
    if (free_h < h) r.y = top + SDL_floorf((free_h - r.h) / 2);
    else if (!settings.tall && h > w * 1.3f) r.y = SDL_floorf(h * 0.08f);
    return r;
}

static SDL_FRect PictureRect(void)
{
    int w, h;
    SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
    return RectOn(w, h);
}

void FieldPoint(float *x, float *y)
{
    int w, h;
    ScreenPoint(x, y);
    SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
    if (settings.turn) { /* what PictureRect measures is the turned screen */
        int was = w;
        w = h;
        h = was;
    }
    SDL_FRect at = RectOn(w, h);
    *x = (*x * w - at.x) * picture_w / at.w - side_shown;
    *y = (*y * h - at.y) * picture_h / at.h;
}

/* Darker lines between the pixels: under each row for scanlines, around each pixel for the grid. */
static void MakeMask(int w, int h)
{
    if (mask && mask_w == w && mask_h == h && mask_filter == settings.filter) return;
    if (mask) SDL_DestroyTexture(mask);
    mask = NULL;
    mask_w = w;
    mask_h = h;
    mask_filter = settings.filter;
    SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_XRGB8888);
    if (!s) return;
    for (int y = 0; y < h; y++) {
        Uint32 *line = (Uint32 *)((u8 *)s->pixels + y * s->pitch);
        float fy = (float)y * picture_h / h, py = fy - (int)fy, step = (float)picture_h / h;
        bool last_y = py + step >= 0.999f;
        for (int x = 0; x < w; x++) {
            float fx = (float)x * picture_w / w, px = fx - (int)fx;
            int v = 255;
            if (settings.filter == FILTER_SCANLINES) v = 255 - (int)(130 * SDL_min(1, SDL_fabsf(py + step / 2 - 0.45f) * 2.2f));
            else if (last_y || px + step >= 0.999f) v = 176;
            line[x] = 0xff000000 | v << 16 | v << 8 | v;
        }
    }
    mask = SDL_CreateTextureFromSurface(renderer, s);
    SDL_DestroySurface(s);
    if (mask) SDL_SetTextureBlendMode(mask, SDL_BLENDMODE_MOD);
}

/* With smooth pixels or without, then what moves between them. */
static void DrawAt(SDL_Texture *from, float times, SDL_FRect at, float scale, float part, SDL_ScaleMode mode)
{
    SDL_FRect used = {0, 0, picture_w * times, picture_h * times};
    SDL_SetTextureScaleMode(from, mode);
    SDL_RenderTexture(renderer, from, &used, &at);
    DrawSmooth(renderer, at.x, at.y, scale, part, mode);
}

void DrawPicture(float part)
{
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_FRect at = PictureRect();
    float scale = at.h / picture_h;
    bool whole = scale == SDL_floorf(scale), soft = settings.filter == FILTER_SMOOTH || settings.filter == FILTER_ROUNDED;
    SDL_Texture *round = settings.filter == FILTER_ROUNDED ? Rounded() : NULL;
    if (whole || soft) {
        DrawAt(round ? round : game, round ? 4 : 1, at, scale, part, soft ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    } else {
        /* larger than needed with sharp pixels, then down: they stay even in size */
        int want = (int)SDL_ceilf(scale);
        if (!big || big_scale != want) {
            if (big) SDL_DestroyTexture(big);
            big = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, WIDE_W * want, MOST_H * want);
            big_scale = want;
        }
        SDL_FRect larger = {0, 0, picture_w * want, picture_h * want};
        if (big) {
            SDL_Texture *before = SDL_GetRenderTarget(renderer);
            SDL_SetRenderTarget(renderer, big);
            DrawAt(game, 1, larger, want, part, SDL_SCALEMODE_NEAREST);
            SDL_SetRenderTarget(renderer, before);
            SDL_SetTextureScaleMode(big, SDL_SCALEMODE_LINEAR);
            SDL_RenderTexture(renderer, big, &larger, &at);
        } else {
            DrawAt(game, 1, at, scale, part, SDL_SCALEMODE_NEAREST);
        }
    }
    if ((settings.filter == FILTER_GRID || settings.filter == FILTER_SCANLINES) && scale >= 2) {
        MakeMask((int)at.w, (int)at.h);
        if (mask) SDL_RenderTexture(renderer, mask, NULL, &at);
    }
}
