/* The player's settings and buttons, in settings.txt: a line each, name = value. */
#include "port.h"

struct Settings settings = {.volume = 10, .music = 10, .effects = 10, .pause_away = 1, .start_lives = 4, .slot = 1};

static const struct { const char *name; int *value, most; } lines[] = {
    {"full screen", &settings.full_screen, 1}, {"scale", &settings.scale, 1}, {"filter", &settings.filter, 3},
    {"lcd colors", &settings.lcd_colors, 1}, {"wide", &settings.wide, 1}, {"tall", &settings.tall, 1}, {"turn", &settings.turn, 2},
    {"turn pad", &settings.turn_pad, 1}, {"all sprites", &settings.all_sprites, 1}, {"volume", &settings.volume, 10},
    {"music", &settings.music, 10}, {"effects", &settings.effects, 10}, {"pause away", &settings.pause_away, 1},
    {"touch off", &settings.touch_off, 1}, {"touch size", &settings.touch_size, 2}, {"touch look", &settings.touch_look, 2},
    {"touch mirrored", &settings.touch_mirrored, 1}, {"touch raised", &settings.touch_raised, 3}, {"touch buzz", &settings.touch_buzz, 1},
    {"hints", &settings.hints, HINTS}, {"window width", &settings.window_w, 1 << 14}, {"window height", &settings.window_h, 1 << 14},
    {"rumble", &settings.rumble, 1}, {"rapid fire", &settings.rapid_fire, 1}, {"endless lives", &settings.endless_lives, 1},
    {"endless armor", &settings.endless_armor, 1}, {"endless bombs", &settings.endless_bombs, 1}, {"fix six items", &settings.fix_items, 1},
    {"fix ship hits", &settings.fix_ship_hits, 1}, {"fix bomb", &settings.fix_bomb, 1},
    {"rewind", &settings.rewind, 1}, {"fast forward", &settings.fast_forward, 1}, {"start lives", &settings.start_lives, 5},
    {"slot", &settings.slot, SLOTS - 1}, {"best score", &settings.best_score, 9999}
};

static char *SettingsPath(void)
{
    char *path;
    SDL_asprintf(&path, "%ssettings.txt", PortFolder());
    return path;
}

static void ReadBinding(int *to, char *value, int from, int before)
{
    char *more = NULL;
    for (int i = 0; i < KEYS_AN_ACTION; i++) {
        char *word = SDL_strtok_r(i ? NULL : value, " ", &more);
        int v = word ? SDL_atoi(word) : from;
        to[i] = v >= from && v < before ? v : from;
    }
}

void LoadSettings(void)
{
    DefaultBindings();
    char *path = SettingsPath(), *text = SDL_LoadFile(path, NULL), *more = NULL;
    SDL_free(path);
    for (char *line = text ? SDL_strtok_r(text, "\r\n", &more) : NULL; line; line = SDL_strtok_r(NULL, "\r\n", &more)) {
        char *value = SDL_strstr(line, " = ");
        if (!value) continue;
        *value = 0;
        value += 3;
        for (size_t i = 0; i < SDL_arraysize(lines); i++)
            if (!SDL_strcmp(line, lines[i].name)) *lines[i].value = SDL_clamp(SDL_atoi(value), 0, lines[i].most);
        for (int i = 0; i < ACTIONS; i++) {
            size_t n = SDL_strlen(bindings[i].name);
            if (SDL_strncmp(line, bindings[i].name, n)) continue;
            if (!SDL_strcmp(line + n, " keys")) ReadBinding(bindings[i].keys, value, 0, SDL_SCANCODE_COUNT);
            if (!SDL_strcmp(line + n, " pad")) ReadBinding(bindings[i].pad, value, -1, PAD_BUTTONS);
        }
    }
    SDL_free(text);
    settings.start_lives = SDL_max(settings.start_lives, 3);
    settings.slot = SDL_max(settings.slot, 1);
}

void SaveSettings(void)
{
    char *path = SettingsPath(), *temp;
    SDL_asprintf(&temp, "%s.new", path);
    SDL_IOStream *f = SDL_IOFromFile(temp, "wb");
    if (f) {
        for (size_t i = 0; i < SDL_arraysize(lines); i++) SDL_IOprintf(f, "%s = %d\n", lines[i].name, *lines[i].value);
        for (int i = 0; i < ACTIONS; i++) {
            const Binding *b = &bindings[i];
            SDL_IOprintf(f, "%s keys = %d %d %d\n", b->name, b->keys[0], b->keys[1], b->keys[2]);
            SDL_IOprintf(f, "%s pad = %d %d %d\n", b->name, b->pad[0], b->pad[1], b->pad[2]);
        }
        if (SDL_CloseIO(f)) SDL_RenamePath(temp, path);
    }
    SDL_free(temp);
    SDL_free(path);
}
