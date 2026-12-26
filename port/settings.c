/* The player's settings and buttons, in settings.txt: a line each, name = value. */
#include "port.h"

struct Settings settings = {.sides_dim = 4, .volume = 10, .music = 10, .effects = 10, .pause_away = 1, .start_lives = 4, .slot = 1};

/* values: in the order of their numbers, for the command line. None: off and on, or a number. */
static const struct { const char *name; int *value, least, most; const char *values; } lines[] = {
    {"full screen", &settings.full_screen, 0, 1, NULL}, {"scale", &settings.scale, 0, 1, "whole fit"},
    {"filter", &settings.filter, 0, 4, "none grid scanlines smooth rounded"}, {"lcd colors", &settings.lcd_colors, 0, 1, NULL},
    {"wide", &settings.wide, 0, 1, NULL}, {"sides", &settings.sides, 0, 2, "ground fade color"},
    {"sides dim", &settings.sides_dim, 0, 10, NULL}, {"tall", &settings.tall, 0, 1, NULL}, {"turn", &settings.turn, 0, 2, "off left right"},
    {"turn pad", &settings.turn_pad, 0, 1, NULL}, {"all sprites", &settings.all_sprites, 0, 1, NULL},
    {"smooth motion", &settings.motion, 0, 1, NULL}, {"show fps", &settings.show_fps, 0, 1, NULL},
    {"volume", &settings.volume, 0, 10, NULL}, {"music", &settings.music, 0, 10, NULL}, {"effects", &settings.effects, 0, 10, NULL},
    {"tone", &settings.tone, 0, 2, "plain soft softer"},
    {"bass", &settings.bass, -5, 5, NULL}, {"treble", &settings.treble, -5, 5, NULL},
    {"pause away", &settings.pause_away, 0, 1, NULL}, {"touch off", &settings.touch_off, 0, 1, NULL},
    {"touch size", &settings.touch_size, 0, 2, "normal small large"}, {"touch look", &settings.touch_look, 0, 2, "normal faint strong"},
    {"touch mirrored", &settings.touch_mirrored, 0, 1, NULL}, {"touch raised", &settings.touch_raised, 0, 3, NULL},
    {"touch buzz", &settings.touch_buzz, 0, 1, NULL}, {"rumble", &settings.rumble, 0, 1, NULL},
    {"rapid fire", &settings.rapid_fire, 0, 1, NULL}, {"endless lives", &settings.endless_lives, 0, 1, NULL},
    {"endless armor", &settings.endless_armor, 0, 1, NULL}, {"endless bombs", &settings.endless_bombs, 0, 1, NULL},
    {"fix six items", &settings.fix_items, 0, 1, NULL}, {"fix ship hits", &settings.fix_ship_hits, 0, 1, NULL},
    {"fix bomb", &settings.fix_bomb, 0, 1, NULL}, {"fix menu flash", &settings.fix_flash, 0, 1, NULL}, {"rewind", &settings.rewind, 0, 1, NULL},
    {"mouse", &settings.mouse, 0, 1, NULL}, {"mouse fast", &settings.mouse_fast, 0, 1, NULL}, {"fast forward", &settings.fast_forward, 0, 1, NULL}, {"start lives", &settings.start_lives, 3, 5, NULL},
    {"slot", &settings.slot, 1, SLOTS - 1, NULL}, {"window width", &settings.window_w, 0, 1 << 14, NULL},
    {"window height", &settings.window_h, 0, 1 << 14, NULL},
    /* the port's own, not for the command line */
    {"hints", &settings.hints, 0, HINTS, NULL}, {"best score", &settings.best_score, 0, 9999, NULL}
};
enum { LINES = SDL_arraysize(lines), FOR_PLAYERS = LINES - 2 };
static int at_first[LINES];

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
    for (int i = 0; i < LINES; i++) at_first[i] = *lines[i].value;
    char *path = SettingsPath(), *text = SDL_LoadFile(path, NULL), *more = NULL;
    SDL_free(path);
    for (char *line = text ? SDL_strtok_r(text, "\r\n", &more) : NULL; line; line = SDL_strtok_r(NULL, "\r\n", &more)) {
        char *value = SDL_strstr(line, " = ");
        if (!value) continue;
        *value = 0;
        value += 3;
        for (int i = 0; i < LINES; i++)
            if (!SDL_strcmp(line, lines[i].name)) *lines[i].value = SDL_clamp(SDL_atoi(value), lines[i].least, lines[i].most);
        for (int i = 0; i < ACTIONS; i++) {
            size_t n = SDL_strlen(bindings[i].name);
            if (SDL_strncmp(line, bindings[i].name, n)) continue;
            if (!SDL_strcmp(line + n, " keys")) ReadBinding(bindings[i].keys, value, 0, SDL_SCANCODE_COUNT);
            if (!SDL_strcmp(line + n, " pad")) ReadBinding(bindings[i].pad, value, -1, PAD_BUTTONS);
        }
    }
    /* what the menu had at first: Select + Start does it now, and leaves those for the player */
    int *menu = bindings[ACTION_MENU_BIT].pad;
    if (menu[0] == SDL_GAMEPAD_BUTTON_RIGHT_STICK && menu[1] == SDL_GAMEPAD_BUTTON_GUIDE) menu[0] = menu[1] = -1;
    SDL_free(text);
}

/* Those that aren't as at first, if that isn't the latest that was said. */
void LogSettings(void)
{
    char text[1024] = "Settings:";
    for (int i = 0; i < FOR_PLAYERS; i++) {
        char one[48];
        if (*lines[i].value == at_first[i]) continue;
        SDL_snprintf(one, sizeof one, "%s %s %d", text[9] ? "," : "", lines[i].name, *lines[i].value);
        SDL_strlcat(text, one, sizeof text);
    }
    static Uint32 logged;
    Uint32 sum = SDL_crc32(1, text, SDL_strlen(text));
    if (sum != logged) SDL_Log("%s", text[9] ? text : "Settings: as at first");
    logged = sum;
}

void SaveSettings(void)
{
    char *path = SettingsPath(), *temp;
    SDL_asprintf(&temp, "%s.new", path);
    SDL_IOStream *f = SDL_IOFromFile(temp, "wb");
    if (f) {
        for (int i = 0; i < LINES; i++) SDL_IOprintf(f, "%s = %d\n", lines[i].name, *lines[i].value);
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

/* ---- As the player writes them on the command line ---- */

/* Without regard to case and to what is between the words: full-screen, full_screen, FullScreen. The word ends
 * at its end or, in a list, at a space. */
static bool Same(const char *written, const char *word, bool list)
{
    for (;; written++, word++) {
        while (*written == '-' || *written == '_' || *written == ' ') written++;
        while (*word == ' ' && !list) word++;
        if (!*word || *word == ' ') return !*written;
        if (SDL_tolower((unsigned char)*written) != *word) return false;
    }
}

/* Which word of a list, or -1. */
static int WordIn(const char *written, const char *list)
{
    for (int n = 0; list; n++) {
        if (Same(written, list, true)) return n;
        list = SDL_strchr(list, ' ');
        if (list) list++;
    }
    return -1;
}

int SetSetting(const char *name, const char *value)
{
    for (int i = 0; i < FOR_PLAYERS; i++) {
        if (!Same(name, lines[i].name, false)) continue;
        bool is_switch = lines[i].most == 1 && !lines[i].values;
        bool good = false;
        int n = -1;
        char *end;
        if (!value) n = is_switch ? 1 : -1;
        else if (lines[i].values) n = WordIn(value, lines[i].values);
        else if (is_switch && (n = WordIn(value, "off on false true no yes")) >= 0) n &= 1;
        good = n >= 0;
        if (!good && value && *value) {
            long number = SDL_strtol(value, &end, 10);
            if (!*end && number >= lines[i].least && number <= lines[i].most) good = true, n = number;
        }
        if (!good) return SET_BAD_VALUE;
        *lines[i].value = n;
        return SET_DONE;
    }
    return SET_NO_SUCH;
}

void ListSettings(char *text, size_t size)
{
    SDL_strlcpy(text, "Setting            Now        Values\n", size);
    for (int i = 0; i < FOR_PLAYERS; i++) {
        char name[24], values[40], now[16], line[96];
        const char *list = lines[i].values ? lines[i].values : lines[i].most == 1 ? "off on" : NULL;
        SDL_strlcpy(name, lines[i].name, sizeof name);
        for (char *c = name; *c; c++)
            if (*c == ' ') *c = '-';
        if (list) {
            SDL_strlcpy(values, list, sizeof values);
            for (int n = *lines[i].value; n; n--) list = SDL_strchr(list, ' ') + 1;
            SDL_strlcpy(now, list, sizeof now);
            if (SDL_strchr(now, ' ')) *SDL_strchr(now, ' ') = 0;
        } else {
            SDL_snprintf(values, sizeof values, "%d to %d", lines[i].least, lines[i].most);
            SDL_snprintf(now, sizeof now, "%d", *lines[i].value);
        }
        SDL_snprintf(line, sizeof line, "--%-16s %-10s %s\n", name, now, values);
        SDL_strlcat(text, line, size);
    }
    SDL_strlcat(text, "\nKept in: ", size);
    SDL_strlcat(text, PortFolder(), size);
    SDL_strlcat(text, "\n", size);
}
