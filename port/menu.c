/* The port's menu. Each page is a function that lists its rows, both to draw them and to act on what was pressed. */
#include "port.h"
#include "../game/level.h"
#include <string.h>

enum { WIDTH = 40, HEIGHT = 22, LETTER = 8, ROW = 11 }; /* of the text */

typedef void Page(void);
static Page Top, Saves, Levels, Picture, Sound, Play, Fixes, Buttons, Touch, About;

static SDL_Renderer *renderer;
static Page *page;
static int selected, rows, top_selected;
static int turn;                /* left or right, or 1 for a press */
static bool pressed, back, drawing;
static int result, chosen_level;
static bool done;
static const char *message;
static bool pointer_down;
static int waiting_for = -1;    /* the action that gets a new button */
static float scale, left, top, screen_w, screen_h;
static int height;              /* in letters: HEIGHT, or more if the page has many rows */

static void Letters(float x, float y, const char *text, Uint32 color)
{
    SDL_SetRenderDrawColor(renderer, color >> 16, color >> 8, color, 255);
    SDL_RenderDebugText(renderer, (left + x * scale) / scale, (top + y * scale) / scale, text);
}

static float RowY(int row) { return 3 * LETTER + row * ROW; }

/* A row: 0, or what was done with it if it is the selected one. A value can be turned both ways. */
static int Row(const char *label, const char *value)
{
    int row = rows++;
    if (drawing) {
        Uint32 color = row == selected ? 0xffffff : 0x9aa6c0;
        if (row == selected) {
            SDL_FRect bar = {left / scale + LETTER, top / scale + RowY(row) - 2, (WIDTH - 2) * LETTER, ROW};
            SDL_SetRenderDrawColor(renderer, 150, 26, 34, 255);
            SDL_RenderFillRect(renderer, &bar);
        }
        Letters(2 * LETTER, RowY(row), label, color);
        if (value) Letters((WIDTH - 2 - (float)SDL_strlen(value)) * LETTER, RowY(row), value, color);
        return 0;
    }
    if (row != selected) return 0;
    if (value) return pressed ? 1 : turn;
    return pressed;
}

static void Choice(const char *label, int *value, int count, const char *const *names)
{
    int by = Row(label, names[*value]);
    if (by) *value = (*value + count + by) % count;
}

static void OnOff(const char *label, int *value)
{
    static const char *const names[] = {"Off", "On"};
    Choice(label, value, 2, names);
}

static void Number(const char *label, int *value, int least, int most)
{
    char text[8];
    SDL_snprintf(text, sizeof text, least < 0 && *value > 0 ? "+%d" : "%d", *value);
    int by = Row(label, text);
    if (by) *value = pressed && *value == most ? least : SDL_clamp(*value + by, least, most);
}

static void Volume(const char *label, int *value)
{
    int before = *value;
    Number(label, value, 0, 10);
    if (*value == before) return;
    ApplySettings();
    TryVolume(value == &settings.volume ? 1 : *value * *value / 100.0f);
}

static void Go(Page *to)
{
    if (page == Top) top_selected = selected;
    page = to;
    selected = to == Top ? top_selected : 0;
    message = NULL;
}

static void Finish(int what)
{
    done = true;
    result = what;
}

static void BackRow(void)
{
    if (Row("Back", NULL) || back) Go(Top);
}

static bool HasTouch(void)
{
    int count = 0; /* asked each time: Windows knows of a touch screen only once it was touched */
    SDL_free(SDL_GetTouchDevices(&count));
    return count > 0;
}

static void Top(void)
{
    if (Row("Continue", NULL) || back) Finish(MENU_CONTINUE);
    if (Row("Save and load", NULL)) Go(Saves);
    if (Row("Choose a level", NULL)) Go(Levels);
    if (Row("Picture", NULL)) Go(Picture);
    if (Row("Sound", NULL)) Go(Sound);
    if (Row("Gameplay", NULL)) Go(Play);
    if (Row("Buttons", NULL)) Go(Buttons);
    if (HasTouch() && Row("Touch buttons", NULL)) Go(Touch);
    if (Row("About", NULL)) Go(About);
    if (Row("Back to the title", NULL)) Finish(MENU_START_OVER);
    if (Row("Quit", NULL)) Finish(MENU_QUIT);
}

static void Link(const char *label, const char *address)
{
    if (!Row(label, NULL)) return;
    message = SDL_OpenURL(address) ? "Opened in your browser." : "No browser opens here.";
}

static void About(void)
{
    static const char *const lines[] = {
        "Fan-made decomp and port: wootbeer.", "", "The original game (2001, Game Boy",
        "Color): Paragon 5 and Sunsoft.", "Not affiliated with either.", "",
        "Made with SDL (libsdl.org).", "Free software: GPL-3.0, no warranty."
    };
    Link("github.com/wootbeer", "https://github.com/wootbeer");
    Link("This port's page, and its source", "https://github.com/wootbeer/ps11decomp");
    BackRow();
    for (int i = 0; drawing && i < (int)SDL_arraysize(lines); i++)
        Letters(2 * LETTER, RowY(rows + 1) + i * (LETTER + 2), lines[i], 0x9aa6c0);
}

static char slot_text[SLOTS][64];

static void ReadSlots(void)
{
    for (int i = 0; i < SLOTS; i++) SlotInfo(i, slot_text[i], sizeof slot_text[i]);
}

static void Saves(void)
{
    char label[16];
    settings.slot = SDL_clamp(settings.slot, 1, SLOTS - 1);
    SDL_snprintf(label, sizeof label, "Place %d", settings.slot);
    int by = Row(label, slot_text[settings.slot]);
    if (by) settings.slot = (settings.slot - 1 + SLOTS - 1 + by) % (SLOTS - 1) + 1;
    if (Row("Save here", NULL)) {
        message = !StateInLevel() ? "Only while you play a level." : SaveSlot(settings.slot) ? "Saved." : "It couldn't be saved.";
        ReadSlots();
    }
    if (Row("Load it", NULL)) {
        if (LoadSlot(settings.slot)) Finish(MENU_RESUME);
        else message = "Nothing to load there.";
    }
    if (Row("Go on from where you last quit", NULL)) {
        if (LoadSlot(LAST_SLOT)) Finish(MENU_RESUME);
        else message = "Nothing to load there.";
    }
    if (drawing) Letters(2 * LETTER, RowY(rows), slot_text[LAST_SLOT], 0x6a7690);
    rows++;
    BackRow();
}

static void Levels(void)
{
    static const char *const names[] = {
        "1  Ekans Desert", "2  Kenhull Badlands", "3  Lewap Forest", "4  Bern Jungle", "5  Ma'akai Volcano",
        "6  Giel Glacial Park", "7  Notav Space Quadrant", "8  Planet Cephei"
    };
    for (int i = 0; i < 8; i++)
        if (Row(names[i], NULL)) {
            chosen_level = i;
            Finish(MENU_LEVEL);
        }
    Number("Ships in reserve", &settings.start_lives, 3, 5);
    BackRow();
}

static void Picture(void)
{
    static const char *const scales[] = {"Whole pixels", "As large as it fits"};
    static const char *const turns[] = {"Off", "Left", "Right"};
    static const char *const filters[] = {"None", "LCD grid", "Scanlines", "Soft", "Rounded pixels"};
    static const char *const colors[] = {"Plain", "Game Boy Color screen"};
    static const char *const sides[] = {"The ground", "Fade to its color", "Its color"};
    static const char *const sprites[] = {"As the original", "All, no flicker"};
#ifndef SDL_PLATFORM_ANDROID
    OnOff("Full screen", &settings.full_screen);
#endif
    OnOff("Widescreen", &settings.wide);
    if (settings.wide) {
        Choice("  At its sides", &settings.sides, 3, sides);
        Number("  Darker there", &settings.sides_dim, 0, 10);
    }
    OnOff("Tall picture on upright screens", &settings.tall);
    Choice("Turn the picture", &settings.turn, 3, turns);
    if (settings.turn) OnOff("Turn the gamepad too", &settings.turn_pad);
    Choice("Size", &settings.scale, 2, scales);
    Choice("Filter", &settings.filter, 5, filters);
    Choice("Colors", &settings.lcd_colors, 2, colors);
    Choice("Sprites", &settings.all_sprites, 2, sprites);
    OnOff("Smooth motion, high frame rate", &settings.motion);
    OnOff("Show frames a second", &settings.show_fps);
    BackRow();
}

static void Sound(void)
{
    static const char *const tones[] = {"Plain", "Soft", "Softer"};
    Volume("Volume", &settings.volume);
    Volume("Music", &settings.music);
    Volume("Sound effects", &settings.effects);
    int tone = settings.tone, bass = settings.bass, treble = settings.treble;
    Choice("Tone", &settings.tone, 3, tones);
    Number("Bass", &settings.bass, -5, 5);
    Number("Treble", &settings.treble, -5, 5);
    if (tone != settings.tone || bass != settings.bass || treble != settings.treble) TryVolume(1);
    BackRow();
}

static void Play(void)
{
    OnOff("Rapid fire while B is held", &settings.rapid_fire);
    OnOff("Endless ships", &settings.endless_lives);
    OnOff("Endless armor", &settings.endless_armor);
    OnOff("Endless bombs", &settings.endless_bombs);
    OnOff("Rewind button", &settings.rewind);
    OnOff("Fast forward button", &settings.fast_forward);
    OnOff("Mouse steers the ship", &settings.mouse);
    if (settings.mouse) OnOff("  Faster than the original", &settings.mouse_fast);
    OnOff("Rumble", &settings.rumble);
    OnOff("Pause when you switch away", &settings.pause_away);
    if (Row("Fixes of the original's bugs", NULL)) Go(Fixes);
    BackRow();
}

static void Fixes(void)
{
    static const char *const notes[] = {
        "", "Six at once can hang the original.", "The original counts one a frame, and",
        "The original's spares some enemies.", "Wrong colors for a frame at each move."
    };
    int all = settings.fix_items && settings.fix_ship_hits && settings.fix_bomb && settings.fix_flash, before = all;
    OnOff("All of them", &all);
    if (all != before) settings.fix_items = settings.fix_ship_hits = settings.fix_bomb = settings.fix_flash = all;
    OnOff("Many items at once", &settings.fix_items);
    OnOff("What hits the ship (harder)", &settings.fix_ship_hits);
    OnOff("What the bomb hits", &settings.fix_bomb);
    OnOff("The title menu's flash", &settings.fix_flash);
    if (Row("Back", NULL) || back) {
        Go(Play);
        selected = settings.mouse ? 10 : 9;
    }
    if (drawing && selected < (int)SDL_arraysize(notes)) {
        Letters(2 * LETTER, RowY(rows + 1), notes[selected], 0x6a7690);
        if (selected == 2) Letters(2 * LETTER, RowY(rows + 2), "things at the left edge then hit too", 0x6a7690);
    }
}

static void ButtonNames(const Binding *b, char *text, size_t size)
{
    char key[24] = "";
    for (int i = 0; i < 2; i++) {
        if (!b->keys[i]) continue;
        if (i) SDL_strlcat(key, ",", sizeof key);
        SDL_strlcat(key, SDL_GetScancodeName(b->keys[i]), sizeof key);
    }
    SDL_snprintf(text, size, "%-13.13s %-11.11s", key,
                 b == &bindings[ACTION_MENU_BIT] && b->pad[0] < 0 ? "Sel + Start" : PadButtonName(b->pad[0]));
}

static void Touch(void)
{
    static const char *const shows[] = {"When you touch", "Never"};
    static const char *const sizes[] = {"Normal", "Small", "Large"};
    static const char *const looks[] = {"Normal", "Faint", "Strong"};
    static const char *const sides[] = {"Left", "Right"};
    static const char *const heights[] = {"Low", "Higher", "High", "Very high"};
    Choice("Show them", &settings.touch_off, 2, shows);
    Choice("Size", &settings.touch_size, 3, sizes);
    Choice("Look", &settings.touch_look, 3, looks);
    Choice("Stick", &settings.touch_mirrored, 2, sides);
    Choice("Height, phone sideways", &settings.touch_raised, 4, heights);
#ifdef SDL_PLATFORM_ANDROID
    OnOff("Buzz when pressed", &settings.touch_buzz);
#endif
    BackRow();
}

static void Buttons(void)
{
    char text[48];
    for (int i = 0; i < ACTIONS; i++) {
        ButtonNames(&bindings[i], text, sizeof text);
        if (Row(bindings[i].label, waiting_for == i ? "Press a key or button" : text) && pressed) {
            waiting_for = i;
            message = "A tap or click leaves it as it is.";
        }
    }
    if (Row("Default", NULL)) {
        DefaultBindings();
        message = "Done.";
    }
    BackRow();
}

/* The first press takes the place of all the action's buttons of that kind. An action that had it before loses
 * it, but the menu can't be left without one. */
static void Bind(int key, int pad)
{
    Binding *b = &bindings[waiting_for];
    const int menu = ACTION_MENU_BIT;
    for (int i = 0; i < ACTIONS; i++) {
        for (int k = 0; k < KEYS_AN_ACTION; k++) {
            bool same = key ? bindings[i].keys[k] == key : bindings[i].pad[k] == pad;
            if (!same || i == waiting_for) continue;
            if (i == menu) {
                message = "That one opens this menu.";
                waiting_for = -1;
                return;
            }
            if (key) bindings[i].keys[k] = 0;
            else bindings[i].pad[k] = -1;
        }
    }
    for (int k = 0; k < KEYS_AN_ACTION; k++) {
        if (key) b->keys[k] = k ? 0 : key;
        else b->pad[k] = k ? -1 : pad;
    }
    waiting_for = -1;
    message = NULL;
}

/* How many rows the page has: nothing is selected, so nothing happens. */
static void Measure(void)
{
    int was = selected;
    selected = -1;
    rows = 0;
    page();
    selected = was;
    height = SDL_max(HEIGHT, (int)(RowY(rows) / LETTER) + 3);
}

static void Draw(void)
{
    static const struct { Page *page; const char *title; } titles[] = {
        {Top, "PROJECT S-11"}, {Saves, "SAVE AND LOAD"}, {Levels, "CHOOSE A LEVEL"}, {Picture, "PICTURE"},
        {Sound, "SOUND"}, {Play, "GAMEPLAY"}, {Fixes, "FIXES"}, {Buttons, "BUTTONS"}, {Touch, "TOUCH BUTTONS"},
        {About, "ABOUT"}
    };
    int w, h;
    Measure();
    StartScreen();
    SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
    screen_w = w;
    screen_h = h;
    scale = SDL_min((float)w / (WIDTH * LETTER), (float)h / (height * LETTER));
    scale = scale >= 1 ? SDL_floorf(scale) : scale;
    left = SDL_floorf((w - WIDTH * LETTER * scale) / 2);
    top = SDL_floorf((h - height * LETTER * scale) / 2);

    DrawPicture(1);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 130);
    SDL_RenderFillRect(renderer, NULL);
    SDL_FRect panel = {left, top, WIDTH * LETTER * scale, height * LETTER * scale};
    SDL_SetRenderDrawColor(renderer, 18, 24, 44, 235);
    SDL_RenderFillRect(renderer, &panel);

    SDL_SetRenderScale(renderer, scale, scale);
    for (size_t i = 0; i < SDL_arraysize(titles); i++)
        if (titles[i].page == page) Letters(2 * LETTER, LETTER, titles[i].title, 0xffaa28);
    if (page == Top && settings.best_score) {
        char best[32];
        SDL_snprintf(best, sizeof best, "Best score %04d", settings.best_score);
        Letters((WIDTH - 2 - (float)SDL_strlen(best)) * LETTER, LETTER, best, 0x9aa6c0);
    }
    if (page == Buttons) Letters((WIDTH - 2 - 25) * LETTER, LETTER, "Keyboard      Gamepad", 0x6a7690);
    if (page == Top || (page == About && !message)) Letters(2 * LETTER, (height - 1.3f) * LETTER, "Version " PORT_VERSION, 0x6a7690);
    drawing = true;
    rows = 0;
    page();
    drawing = false;
    if (message) Letters(2 * LETTER, (height - 1.3f) * LETTER, message, 0xffaa28);
    SDL_SetRenderScale(renderer, 1, 1);
    ShowScreen();
}

static void Act(void)
{
    rows = 0;
    Page *now = page;
    now();
    if (page != now && page == Saves) ReadSlots();
    if (page == now) ApplySettings();
    if (now == Picture) PictureAgain();
    turn = 0;
    pressed = back = false;
}

/* The row that isn't one, a line of text in Saves, is stepped over. */
static void Move(int by)
{
    selected = (selected + by + rows) % rows;
    if (page == Saves && selected == rows - 2) selected = (selected + by + rows) % rows;
    message = NULL;
}

/* x, y: 0 to 1; -1 if there is none */
static int RowAt(float x, float y)
{
    ScreenPoint(&x, &y);
    x *= screen_w;
    y *= screen_h;
    int row = (int)SDL_floorf(((y - top) / scale - 3 * LETTER + 2) / ROW);
    if (x < left || x > left + WIDTH * LETTER * scale) return -1;
    return row < 0 || row >= rows || (page == Saves && row == rows - 2) ? -1 : row;
}

static void Hover(float x, float y)
{
    int row = RowAt(x, y);
    if (row < 0 || row == selected || waiting_for >= 0) return;
    selected = row;
    message = NULL;
}

static void Pointer(float x, float y)
{
    if (!pointer_down) return; /* it opened the menu, and is only now lifted */
    pointer_down = false;
    if (waiting_for >= 0) {
        waiting_for = -1;
        message = NULL;
        return;
    }
    int row = RowAt(x, y);
    if (row < 0) return;
    selected = row;
    pressed = true;
}

/* What opens the menu closes it too, unless it does something else here. */
static bool OpensMenu(int key, int pad)
{
    const Binding *b = &bindings[ACTION_MENU_BIT];
    for (int k = 0; k < KEYS_AN_ACTION; k++)
        if (key ? b->keys[k] == key : b->pad[k] == pad) return true;
    return false;
}

static void Key(const SDL_KeyboardEvent *k)
{
    if (k->scancode == SDL_SCANCODE_F11 || (k->scancode == SDL_SCANCODE_RETURN && k->mod & SDL_KMOD_ALT)) {
        if (k->repeat) return;
        settings.full_screen = !settings.full_screen;
        ApplySettings();
        return;
    }
    if (waiting_for >= 0) {
        if (k->repeat) return;
        if (k->scancode == SDL_SCANCODE_AC_BACK) {
            waiting_for = -1;
            message = NULL;
        } else if (k->scancode == SDL_SCANCODE_LALT || k->scancode == SDL_SCANCODE_RALT || k->scancode == SDL_SCANCODE_LGUI ||
                   k->scancode == SDL_SCANCODE_RGUI) message = "Not that one: it is for the system.";
        else Bind(k->scancode, 0);
        return;
    }
    switch (k->scancode) {
    case SDL_SCANCODE_UP: Move(-1); break;
    case SDL_SCANCODE_DOWN: Move(1); break;
    case SDL_SCANCODE_LEFT: turn = -1; break;
    case SDL_SCANCODE_RIGHT: turn = 1; break;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: case SDL_SCANCODE_Z: case SDL_SCANCODE_X:
        pressed = !k->repeat && !(k->mod & SDL_KMOD_ALT);
        break;
    case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE: case SDL_SCANCODE_AC_BACK: case SDL_SCANCODE_F1:
        back = !k->repeat;
        break;
    default:
        back = !k->repeat && OpensMenu(k->scancode, -1);
        break;
    }
}

static unsigned held_key;       /* a direction that is held on a gamepad: again and again, as a keyboard's */
static Uint64 again_at;

static void PadDirection(unsigned key)
{
    held_key = key;
    again_at = SDL_GetTicks() + 400;
    switch (TurnedKeys(key)) {
    case KEY_UP: Move(-1); break;
    case KEY_DOWN: Move(1); break;
    case KEY_LEFT: turn = -1; break;
    case KEY_RIGHT: turn = 1; break;
    }
}

static void PadAgain(void)
{
    if (!held_key || waiting_for >= 0 || SDL_GetTicks() < again_at) return;
    PadDirection(held_key);
    again_at = SDL_GetTicks() + 90;
}

static void PadButton(int button)
{
    if (waiting_for >= 0) {
        Bind(0, button);
        return;
    }
    switch (button) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP: PadDirection(KEY_UP); break;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: PadDirection(KEY_DOWN); break;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: PadDirection(KEY_LEFT); break;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: PadDirection(KEY_RIGHT); break;
    case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: pressed = true; break;
    case SDL_GAMEPAD_BUTTON_EAST: case SDL_GAMEPAD_BUTTON_BACK: back = true; break;
    default: back = OpensMenu(0, button); break;
    }
}

enum { LET_GO = 10000 };
static int held[SDL_GAMEPAD_AXIS_COUNT];

/* What is held as the menu opens does nothing in it until it was let go. */
static void ReadAxes(void)
{
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    SDL_zeroa(held);
    for (int i = 0; i < count; i++)
        for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; a++) {
            int value = SDL_GetGamepadAxis(SDL_GetGamepadFromID(ids[i]), a);
            if (SDL_abs(value) > LET_GO) held[a] = value > 0 ? 1 : -1;
        }
    SDL_free(ids);
}

/* Sticks and triggers as buttons: once each time they go past half-way. */
static void Axis(const SDL_GamepadAxisEvent *a)
{
    if (a->axis >= SDL_GAMEPAD_AXIS_COUNT) return;
    int now = a->value > 18000 ? 1 : a->value < -18000 ? -1 : 0;
    if (!now && SDL_abs(a->value) > LET_GO) return;
    if (now == held[a->axis]) return;
    held[a->axis] = now;
    if (a->axis == SDL_GAMEPAD_AXIS_LEFTX || a->axis == SDL_GAMEPAD_AXIS_LEFTY) held_key = 0;
    if (!now) return;
    if (a->axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || a->axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
        int button = a->axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? PAD_LEFT_TRIGGER : PAD_RIGHT_TRIGGER;
        if (waiting_for >= 0) Bind(0, button);
        else back = OpensMenu(0, button);
    } else if (waiting_for < 0) {
        if (a->axis == SDL_GAMEPAD_AXIS_LEFTY) PadDirection(now < 0 ? KEY_UP : KEY_DOWN);
        if (a->axis == SDL_GAMEPAD_AXIS_LEFTX) PadDirection(now < 0 ? KEY_LEFT : KEY_RIGHT);
    }
}

int RunMenu(SDL_Window *window, SDL_Renderer *r, int *level)
{
    renderer = r;
    page = Top;
    selected = top_selected = 0;
    message = NULL;
    waiting_for = -1;
    done = false;
    turn = 0;
    pressed = back = false;
    pointer_down = false;
    held_key = 0;
    ReadAxes();
    ReadSlots();
    ShowPointer(window, false);
    ReleaseTouch();
    while (!done) {
        Draw();
        int w, h;
        SDL_GetWindowSize(window, &w, &h);
        SDL_Event e;
        while (!done && SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_EVENT_QUIT: Finish(MENU_QUIT); break;
            case SDL_EVENT_KEY_DOWN: Key(&e.key); break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN: PadButton(e.gbutton.button); break;
            case SDL_EVENT_GAMEPAD_AXIS_MOTION: Axis(&e.gaxis); break;
            case SDL_EVENT_GAMEPAD_BUTTON_UP: held_key = 0; break;
            case SDL_EVENT_GAMEPAD_ADDED: case SDL_EVENT_GAMEPAD_REMOVED:
                held_key = 0;
                InputEvent(&e);
                break;
            case SDL_EVENT_MOUSE_WHEEL:
                if (e.wheel.y && waiting_for < 0) Move(e.wheel.y > 0 ? -1 : 1);
                break;
            case SDL_EVENT_MOUSE_MOTION:
                Hover(e.motion.x / w, e.motion.y / h);
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_FINGER_DOWN: pointer_down = true; break;
            case SDL_EVENT_MOUSE_BUTTON_UP:
                if (e.button.button == SDL_BUTTON_LEFT || waiting_for >= 0) Pointer(e.button.x / w, e.button.y / h);
                else if (pointer_down) back = e.button.button == SDL_BUTTON_RIGHT;
                break;
            case SDL_EVENT_FINGER_UP:
                Pointer(e.tfinger.x, e.tfinger.y);
                break;
            }
            if (turn || pressed || back) Act();
        }
        if (!done) PadAgain();
        if (turn) Act();
        SDL_Delay(15);
    }
    *level = chosen_level;
    SaveSettings();
    return result;
}
