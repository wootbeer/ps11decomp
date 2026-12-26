/* The mouse: the ship flies to the pointer, at the speed it always has, as if the direction buttons were pressed. */
#include "port.h"
#include "../game/level.h"

static bool steering;           /* the mouse was moved after the last direction from elsewhere */
static unsigned clicked;        /* also a click that is over before the frame is */
static int wheel;               /* steps not yet pressed */

void ForgetMouse(void)
{
    steering = false;
    clicked = 0;
    wheel = 0;
}

void MouseEvent(const SDL_Event *e)
{
    if (!settings.mouse) return;
    if (e->type == SDL_EVENT_MOUSE_MOTION) steering = true;
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) clicked |= SDL_BUTTON_MASK(e->button.button);
    if (e->type == SDL_EVENT_MOUSE_WHEEL) wheel = SDL_clamp(wheel + (e->wheel.y > 0 ? 1 : e->wheel.y < 0 ? -1 : 0), -4, 4);
}

static unsigned Steer(float x, float y)
{
    enum { NEAR = 2, SHIP_X = 46, SHIP_Y = 55 }; /* from the ship's place to the middle of its picture */
    unsigned keys = 0;
    int w, h;
    SDL_Window *window = SDL_GetMouseFocus();
    if (!window || !SDL_GetWindowSize(window, &w, &h) || !w || !h) return 0;
    x /= w;
    y /= h;
    FieldPoint(&x, &y);
    float right = x + SHIP_X - (wTargetX.hi + wTargetX.lo / 256.0f), down = y + SHIP_Y - (wTargetY.hi + wTargetY.lo / 256.0f);
    if (right >= NEAR) keys |= KEY_RIGHT;
    if (right <= -NEAR) keys |= KEY_LEFT;
    if (down >= NEAR) keys |= KEY_DOWN;
    if (down <= -NEAR) keys |= KEY_UP;
    return keys;
}

/* others: what the keyboard and the rest press. A direction from them takes the ship back. */
unsigned MouseActions(bool level, unsigned others)
{
    enum { STEP = 4 }; /* frames for one step of the wheel, half of them with the button up */
    static int step;
    float x, y;
    unsigned buttons = SDL_GetMouseState(&x, &y) | clicked, keys = 0;
    clicked = 0;
    if (!settings.mouse) return 0;
    if (others & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)) steering = false;
    if (buttons & SDL_BUTTON_MMASK) keys |= ACTION_MENU;
    if (level) {
        wheel = step = 0;
        if (buttons & SDL_BUTTON_LMASK) keys |= KEY_B;
        if (buttons & SDL_BUTTON_RMASK) keys |= KEY_A;
        return steering ? keys | Steer(x, y) : keys;
    }
    /* the game's menus: A chooses, B goes back */
    if (buttons & SDL_BUTTON_LMASK) keys |= KEY_A;
    if (buttons & SDL_BUTTON_RMASK) keys |= KEY_B;
    if (!step && wheel) step = wheel > 0 ? STEP : -STEP;
    if (SDL_abs(step) > STEP / 2) keys |= step > 0 ? KEY_UP : KEY_DOWN;
    if (step) {
        step -= step > 0 ? 1 : -1;
        if (!step) wheel -= wheel > 0 ? 1 : -1;
    }
    return keys;
}

/* playing: not in the port's menu. The pointer shows where the ship goes, so it stays; in full screen it can't leave
 * for another screen. */
void ShowPointer(SDL_Window *window, bool playing)
{
    static SDL_Cursor *cross;
    bool aims = playing && settings.mouse;
    if (aims && !cross) cross = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
    SDL_SetCursor(aims && cross ? cross : SDL_GetDefaultCursor());
    SDL_SetWindowMouseGrab(window, aims && settings.full_screen);
    if (playing && settings.full_screen && !settings.mouse) SDL_HideCursor();
    else SDL_ShowCursor();
}
