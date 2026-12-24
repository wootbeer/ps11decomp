/* The game's picture on the player's screen. */
#include "port.h"
#include "hw.h"
#include "../game/level.h"
#include <string.h>

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *game;       /* 160 x 144 */
static SDL_Texture *big;        /* the same, each pixel a whole number of times as large: for scales that aren't */
static SDL_Texture *mask;       /* the lines of a filter, over the picture's place on the screen */
static int big_scale, mask_filter, mask_w, mask_h;
static Uint32 rgb[SCREEN_H][SCREEN_W];

bool OpenPicture(SDL_Window *w, SDL_Renderer *r)
{
    window = w;
    renderer = r;
    game = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
    return game;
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
    if (settings.all_sprites) shown = moreSprites;
}

void MakePicture(void)
{
    static u16 picture[SCREEN_H][SCREEN_W];
    /* only while they are the same frame's: menus and loaded games have no list */
    if (settings.all_sprites && !memcmp(shown.oam, mem.oam, sizeof mem.oam))
        HwSprites(shown.sprites[0], shown.count, true);
    else
        HwSprites(NULL, 0, false);
    HwDrawFrame(picture);
    static Uint32 colors[0x8000];
    static int colors_for = -1;
    if (colors_for != settings.lcd_colors) {
        for (int i = 0; i < 0x8000; i++) colors[i] = Rgb(i);
        colors_for = settings.lcd_colors;
    }
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++) rgb[y][x] = colors[picture[y][x] & 0x7fff];
    SDL_UpdateTexture(game, NULL, rgb, sizeof rgb[0]);
}

bool SavePicture(const char *path)
{
    SDL_Surface *s = SDL_CreateSurfaceFrom(SCREEN_W, SCREEN_H, SDL_PIXELFORMAT_XRGB8888, rgb, sizeof rgb[0]);
    bool ok = SDL_SaveBMP(s, path);
    SDL_DestroySurface(s);
    return ok;
}

/* In the middle; near the top on an upright screen, which has the touch buttons below. */
static SDL_FRect PictureRect(void)
{
    int w, h;
    SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
    float scale = SDL_min((float)w / SCREEN_W, (float)h / SCREEN_H);
    if (scale > 1 && settings.scale == SCALE_WHOLE) scale = SDL_floorf(scale);
    SDL_FRect r = {0, 0, SDL_floorf(SCREEN_W * scale), SDL_floorf(SCREEN_H * scale)};
    r.x = SDL_floorf((w - r.w) / 2);
    r.y = h > w * 1.3f ? SDL_floorf(h * 0.08f) : SDL_floorf((h - r.h) / 2);
    return r;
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
        float fy = (float)y * SCREEN_H / h, py = fy - (int)fy, step = (float)SCREEN_H / h;
        bool last_y = py + step >= 0.999f;
        for (int x = 0; x < w; x++) {
            float fx = (float)x * SCREEN_W / w, px = fx - (int)fx;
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

void DrawPicture(void)
{
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_FRect at = PictureRect();
    float scale = at.w / SCREEN_W;
    bool whole = scale == SDL_floorf(scale);
    SDL_Texture *from = game;
    SDL_SetTextureScaleMode(game, settings.filter == FILTER_SMOOTH ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    if (!whole && settings.filter != FILTER_SMOOTH) {
        /* larger than needed with sharp pixels, then down: they stay even in size */
        int want = (int)SDL_ceilf(scale);
        if (!big || big_scale != want) {
            if (big) SDL_DestroyTexture(big);
            big = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, SCREEN_W * want, SCREEN_H * want);
            big_scale = want;
        }
        if (big) {
            SDL_SetRenderTarget(renderer, big);
            SDL_RenderTexture(renderer, game, NULL, NULL);
            SDL_SetRenderTarget(renderer, NULL);
            SDL_SetTextureScaleMode(big, SDL_SCALEMODE_LINEAR);
            from = big;
        }
    }
    SDL_RenderTexture(renderer, from, NULL, &at);
    if ((settings.filter == FILTER_GRID || settings.filter == FILTER_SCANLINES) && scale >= 2) {
        MakeMask((int)at.w, (int)at.h);
        if (mask) SDL_RenderTexture(renderer, mask, NULL, &at);
    }
}
