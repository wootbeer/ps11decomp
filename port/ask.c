/* The first start: asks for the ROM until the player gives the right one. */
#include "port.h"

static char *chosen; /* by the file dialog, which may answer on another thread */
static bool no_dialog;
static SDL_AtomicInt dialog_done;

static void SDLCALL Chosen(void *data, const char *const *files, int filter)
{
    (void)data;
    (void)filter;
    no_dialog = !files;
    chosen = files && files[0] ? SDL_strdup(files[0]) : NULL;
    SDL_SetAtomicInt(&dialog_done, 1);
}

static void Text(SDL_Renderer *renderer, float y, const char *text)
{
    int w, h;
    SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
    float scale = SDL_max(1, SDL_floorf(w / 440.0f));
    size_t line = (size_t)(w / scale / 8) - 2;
    SDL_SetRenderScale(renderer, scale, scale);
    for (size_t n = SDL_strlen(text); n; y += 12) { /* cut long folder names */
        size_t len = SDL_min(n, line);
        SDL_RenderDebugTextFormat(renderer, (w / scale - 8 * len) / 2, h / scale * 0.25f + y, "%.*s", (int)len, text);
        text += len;
        n -= len;
    }
    SDL_SetRenderScale(renderer, 1, 1);
}

/* Any key or button, but not those that do something else. */
static bool Asks(const SDL_Event *e)
{
    if (e->type == SDL_EVENT_MOUSE_BUTTON_UP || e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) return true;
    const SDL_Scancode key = e->key.scancode;
    return e->type == SDL_EVENT_KEY_DOWN && !e->key.mod && key != SDL_SCANCODE_ESCAPE && key != SDL_SCANCODE_F11 &&
           key != SDL_SCANCODE_AC_BACK;
}

u8 *AskForRom(SDL_Window *window, SDL_Renderer *renderer)
{
    static const SDL_DialogFileFilter filters[] = {{"Game Boy Color ROM", "gbc;gb;zip"}, {"All files", "*"}};
    const char *problem = NULL;
    for (;;) {
        bool ask = false;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            HandleEvent(&e);
            if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED) { /* it may be in the folder now */
                u8 *rom = FindRom();
                if (rom) return rom;
            }
            if (e.type == SDL_EVENT_DROP_FILE) {
                chosen = SDL_strdup(e.drop.data);
                SDL_SetAtomicInt(&dialog_done, 1);
            }
            ask |= Asks(&e);
        }
        if (ask) SDL_ShowOpenFileDialog(Chosen, NULL, window, filters, SDL_arraysize(filters), NULL, false);
        if (SDL_SetAtomicInt(&dialog_done, 0)) {
            u8 *rom = chosen ? LoadRom(chosen) : FindRom();
            if (rom) {
                if (!KeepRom(rom)) SDL_Log("The ROM couldn't be kept: %s", SDL_GetError());
                return rom;
            }
            if (no_dialog) problem = "No window to choose a file with opens here. Please use the folder.";
            if (chosen) problem = "That isn't Project S-11 (USA, Game Boy Color).";
            SDL_free(chosen);
            chosen = NULL;
        }
        StartScreen();
        SDL_SetRenderDrawColor(renderer, 16, 20, 32, 255);
        SDL_RenderClear(renderer);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        Text(renderer, 0, "PROJECT S-11");
        Text(renderer, 30, "The game doesn't come with this program.");
        Text(renderer, 42, "You need the ROM of your own copy.");
        Text(renderer, 66, "Press a key or button to choose it, or drop it here,");
        Text(renderer, 78, "or put it in this folder:");
        Text(renderer, 90, RomFolder());
        SDL_SetRenderDrawColor(renderer, 255, 120, 120, 255);
        if (problem) Text(renderer, 130, problem);
        ShowScreen();
        SDL_Delay(16);
    }
}
