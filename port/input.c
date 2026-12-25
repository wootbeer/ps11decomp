/* Keyboard and gamepads, and what their buttons do. */
#include "port.h"

Binding bindings[ACTIONS];

void DefaultBindings(void)
{
#define KEYS(...) {__VA_ARGS__}
    static const Binding defaults[ACTIONS] = {
        {"Right", "right", KEYS(SDL_SCANCODE_RIGHT, SDL_SCANCODE_D), {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, -1, -1}},
        {"Left", "left", KEYS(SDL_SCANCODE_LEFT, SDL_SCANCODE_A), {SDL_GAMEPAD_BUTTON_DPAD_LEFT, -1, -1}},
        {"Up", "up", KEYS(SDL_SCANCODE_UP, SDL_SCANCODE_W), {SDL_GAMEPAD_BUTTON_DPAD_UP, -1, -1}},
        {"Down", "down", KEYS(SDL_SCANCODE_DOWN, SDL_SCANCODE_S), {SDL_GAMEPAD_BUTTON_DPAD_DOWN, -1, -1}},
        {"A: bomb", "a", KEYS(SDL_SCANCODE_X, SDL_SCANCODE_K), {SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_NORTH, -1}},
        {"B: fire", "b", KEYS(SDL_SCANCODE_Z, SDL_SCANCODE_J, SDL_SCANCODE_SPACE), {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_WEST, -1}},
        {"Select", "select", KEYS(SDL_SCANCODE_RSHIFT, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_TAB), {SDL_GAMEPAD_BUTTON_BACK, -1, -1}},
        {"Start", "start", KEYS(SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER), {SDL_GAMEPAD_BUTTON_START, -1, -1}},
        {"This menu", "menu", KEYS(SDL_SCANCODE_ESCAPE, SDL_SCANCODE_F1), {SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_GUIDE, -1}},
        {"Rewind", "rewind", KEYS(SDL_SCANCODE_R), {PAD_LEFT_TRIGGER, -1, -1}},
        {"Fast", "fast", KEYS(SDL_SCANCODE_F), {PAD_RIGHT_TRIGGER, -1, -1}},
        {"Quick save", "quick save", KEYS(SDL_SCANCODE_F5), {-1, -1, -1}},
        {"Quick load", "quick load", KEYS(SDL_SCANCODE_F9), {-1, -1, -1}}
    };
    SDL_memcpy(bindings, defaults, sizeof bindings);
}

const char *PadButtonName(int button)
{
    static const char *const names[] = {
        "A (south)", "B (east)", "X (west)", "Y (north)", "Back", "Guide", "Start", "Left stick", "Right stick", "LB", "RB",
        "Pad up", "Pad down", "Pad left", "Pad right"
    };
    static char other[16];
    if (button < 0) return "-";
    if (button == PAD_LEFT_TRIGGER) return "LT";
    if (button == PAD_RIGHT_TRIGGER) return "RT";
    if (button < (int)SDL_arraysize(names)) return names[button];
    SDL_snprintf(other, sizeof other, "Button %d", button);
    return other;
}

void InputEvent(const SDL_Event *e)
{
    TouchEvent(e);
    if (e->type == SDL_EVENT_GAMEPAD_ADDED) SDL_OpenGamepad(e->gdevice.which);
    if (e->type == SDL_EVENT_GAMEPAD_REMOVED) SDL_CloseGamepad(SDL_GetGamepadFromID(e->gdevice.which));
}

static unsigned KeyboardActions(void)
{
    const bool *down = SDL_GetKeyboardState(NULL);
    unsigned result = 0;
    if (SDL_GetModState() & (SDL_KMOD_ALT | SDL_KMOD_GUI)) return 0; /* Alt+Enter, Alt+Tab */
    for (int i = 0; i < ACTIONS; i++)
        for (int k = 0; k < KEYS_AN_ACTION; k++)
            if (bindings[i].keys[k] && down[bindings[i].keys[k]]) result |= 1u << i;
    return result;
}

static bool PadDown(SDL_Gamepad *pad, int button)
{
    enum { PULLED = 12000 };
    if (button < 0) return false;
    if (button == PAD_LEFT_TRIGGER) return SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > PULLED;
    if (button == PAD_RIGHT_TRIGGER) return SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > PULLED;
    return SDL_GetGamepadButton(pad, button);
}

/* For a gamepad that is turned with the screen, as one that is part of it. */
unsigned TurnedKeys(unsigned keys)
{
    if (!settings.turn_pad) return keys;
    static const unsigned from[] = {KEY_RIGHT, KEY_UP, KEY_LEFT, KEY_DOWN}; /* counterclockwise */
    int by = settings.turn == TURN_RIGHT ? 1 : settings.turn == TURN_LEFT ? 3 : 0;
    unsigned result = keys & ~(unsigned)(KEY_RIGHT | KEY_UP | KEY_LEFT | KEY_DOWN);
    for (int i = 0; i < 4; i++)
        if (keys & from[i]) result |= from[(i + by) & 3];
    return result;
}

static unsigned PadActions(void)
{
    enum { DEAD = 12000 };
    unsigned result = 0;
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; i < count; i++) {
        SDL_Gamepad *pad = SDL_GetGamepadFromID(ids[i]);
        if (!pad) continue;
        for (int a = 0; a < ACTIONS; a++)
            for (int k = 0; k < KEYS_AN_ACTION; k++)
                if (PadDown(pad, bindings[a].pad[k])) result |= 1u << a;
        int x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
        if (x > DEAD) result |= KEY_RIGHT;
        if (x < -DEAD) result |= KEY_LEFT;
        if (y > DEAD) result |= KEY_DOWN;
        if (y < -DEAD) result |= KEY_UP;
    }
    SDL_free(ids);
    return TurnedKeys(result);
}

/* Outside the levels A chooses and B goes back, but fire (B) is where a gamepad has the button to choose with:
 * there the two change places. Only while both are up, or a press would become the other's. */
static unsigned ChoosingKeys(unsigned pad, bool level)
{
    static bool changed;
    const int *fire = bindings[5].pad; /* not if the player has it otherwise */
    if (fire[0] != SDL_GAMEPAD_BUTTON_SOUTH && fire[1] != SDL_GAMEPAD_BUTTON_SOUTH) return pad;
    if (!(pad & (KEY_A | KEY_B))) changed = !level;
    if (!changed) return pad;
    return (pad & ~(unsigned)(KEY_A | KEY_B)) | (pad & KEY_A ? KEY_B : 0) | (pad & KEY_B ? KEY_A : 0);
}

/* Not all have a right stick to press. */
bool PadHasMenuButton(void)
{
    int count = 0;
    bool has = false;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; i < count; i++) {
        SDL_Gamepad *pad = SDL_GetGamepadFromID(ids[i]);
        int button = bindings[ACTION_MENU_BIT].pad[0];
        has |= pad && button >= 0 && (button >= SDL_GAMEPAD_BUTTON_COUNT || SDL_GamepadHasButton(pad, button));
    }
    SDL_free(ids);
    return has;
}

static bool pad_in_use;
bool PadInUse(void) { return pad_in_use; }

unsigned ActionsDown(bool level)
{
    unsigned keyboard = KeyboardActions(), pad = ChoosingKeys(PadActions(), level), touch = TouchActions();
    if (pad) pad_in_use = true;
    else if (keyboard || touch) pad_in_use = false;
    return keyboard | pad | touch;
}

/* The phone's own. Elsewhere this could be a wheel or a joystick that nobody uses. */
static void ShakePhone(float strength, int ms)
{
#ifdef SDL_PLATFORM_ANDROID
    static SDL_Haptic *phone;
    static bool tried;
    if (!tried) {
        tried = true;
        int count = 0;
        SDL_HapticID *ids = SDL_InitSubSystem(SDL_INIT_HAPTIC) ? SDL_GetHaptics(&count) : NULL;
        for (int i = 0; i < count && !phone; i++) {
            const char *name = SDL_GetHapticNameForID(ids[i]);
            if (name && !SDL_strcmp(name, "VIBRATOR_SERVICE")) phone = SDL_OpenHaptic(ids[i]);
        }
        SDL_free(ids);
        if (phone) SDL_InitHapticRumble(phone);
    }
    if (phone) SDL_PlayHapticRumble(phone, strength, ms);
#else
    (void)strength;
    (void)ms;
#endif
}

void Buzz(void) { ShakePhone(0.4f, 15); }

void Rumble(float strength, int ms)
{
    if (TouchShown()) ShakePhone(strength, ms);
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; i < count; i++) {
        SDL_Gamepad *pad = SDL_GetGamepadFromID(ids[i]);
        if (pad) SDL_RumbleGamepad(pad, strength * 0xffff, strength * 0xc000, ms);
    }
    SDL_free(ids);
}
