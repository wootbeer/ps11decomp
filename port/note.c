/* A line of text at the bottom of the screen, or over the touch buttons there: what a button did, and at first where the menu is. */
#include "port.h"

static char note[64];
static Uint64 until;

void ShowNote(const char *text)
{
    SDL_strlcpy(note, text, sizeof note);
    until = SDL_GetTicks() + 2000;
}

static void DrawLine(SDL_Renderer *r, const char *text)
{
    enum { LETTER = 8 };
    int w, h;
    SDL_GetCurrentRenderOutputSize(r, &w, &h);
    float length = SDL_strlen(text) * LETTER, scale = SDL_min((float)w / (length + 4 * LETTER), SDL_min(w, h) / 220.0f);
    if (scale > 1) scale = SDL_floorf(scale);
    float x = SDL_floorf((w / scale - length) / 2), over = h > w && TouchShown() ? TouchHeight() * 1.1f : 0; /* the buttons */
    float y = SDL_floorf((h - over) / scale - 2.5f * LETTER);
    SDL_SetRenderScale(r, scale, scale);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 18, 24, 44, 220);
    SDL_RenderFillRect(r, &(SDL_FRect){x - LETTER, y - 4, length + 2 * LETTER, LETTER + 8});
    SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
    SDL_RenderDebugText(r, x, y, text);
    SDL_SetRenderScale(r, 1, 1);
}

void DrawNote(SDL_Renderer *r, bool hint)
{
    if (SDL_GetTicks() < until) {
        DrawLine(r, note);
        return;
    }
    if (!hint || settings.hints >= HINTS) return;
    const Binding *menu = &bindings[ACTION_MENU_BIT];
    char text[64];
    if (TouchShown()) SDL_strlcpy(text, "MENU: settings and more", sizeof text);
    else if (SDL_HasGamepad()) SDL_strlcpy(text, "Settings and more: Select + Start", sizeof text);
    else SDL_snprintf(text, sizeof text, "Settings and more: %s", SDL_GetScancodeName(menu->keys[0]));
    DrawLine(r, text);
}

void DrawFps(SDL_Renderer *r)
{
    enum { LETTER = 8 };
    static Uint64 since;
    static int pictures;
    static char text[16];
    Uint64 now = SDL_GetTicksNS(), past = now - since;
    pictures++;
    if (past >= SDL_NS_PER_SECOND / 2) {
        if (past < SDL_NS_PER_SECOND * 2) SDL_snprintf(text, sizeof text, "%d FPS", (int)(pictures * (double)SDL_NS_PER_SECOND / past + 0.5));
        since = now;
        pictures = 0;
    }
    if (!settings.show_fps || !text[0]) return;
    int w, h;
    SDL_GetCurrentRenderOutputSize(r, &w, &h);
    float scale = SDL_max(1, SDL_floorf(SDL_min(w, h) / 360.0f)), length = SDL_strlen(text) * LETTER;
    SDL_SetRenderScale(r, scale, scale);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 170);
    SDL_RenderFillRect(r, &(SDL_FRect){4, 4, length + 8, LETTER + 6});
    SDL_SetRenderDrawColor(r, 140, 255, 140, 255);
    SDL_RenderDebugText(r, 8, 7, text);
    SDL_SetRenderScale(r, 1, 1);
}
