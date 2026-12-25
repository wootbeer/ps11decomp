/* Buttons on a touch screen: a stick for the directions wherever the left thumb goes down, and round
 * buttons on the right. They show on a phone, elsewhere once the screen is touched, and go when a gamepad or keyboard is used. */
#include "port.h"
#include <string.h>

enum { FINGERS = 10 };

typedef struct { unsigned key; const char *label; float x, y, r; } Button;

static Button buttons[] = {{KEY_B, "B", 0, 0, 0}, {KEY_A, "A", 0, 0, 0}, {KEY_START, "START", 0, 0, 0}, {KEY_SELECT, "SELECT", 0, 0, 0},
                           {ACTION_MENU, "MENU", 0, 0, 0}, {ACTION_REWIND, "<<", 0, 0, 0}, {ACTION_FAST, ">>", 0, 0, 0}};
enum { BUTTONS = sizeof buttons / sizeof buttons[0] };

static struct { bool down; SDL_FingerID id; bool stick; float x, y, from_x, from_y; } fingers[FINGERS];
#ifdef SDL_PLATFORM_ANDROID
static bool shown = true;       /* or a phone would show no way to do anything until it is touched */
#else
static bool shown;
#endif
static float width, height, unit;
static float stick_x, stick_y; /* where the stick is drawn while nothing holds it */

/* From the right and bottom edges, but the last three from the left and top. Upright, the picture is at the top
 * and the buttons under it; else they are over its sides. */
static void Layout(float w, float h)
{
    static const float wide[BUTTONS][3] = {{-2.7f, -1.2f, 0.85f}, {-1.1f, -2.4f, 0.85f}, {-0.9f, -5.6f, 0.55f}, {-0.9f, -7.0f, 0.55f},
                                           {0.9f, 0.8f, 0.5f}, {0.9f, 2.1f, 0.5f}, {2.1f, 2.1f, 0.5f}};
    static const float tall[BUTTONS][3] = {{-2.7f, -2.6f, 0.85f}, {-1.1f, -3.8f, 0.85f}, {-1.1f, -0.9f, 0.55f}, {-2.6f, -0.9f, 0.55f},
                                           {0.7f, -0.9f, 0.45f}, {1.75f, -0.9f, 0.45f}, {2.8f, -0.9f, 0.45f}};
    width = w;
    height = h;
    unit = SDL_min(w, h) / (w > h ? 8.5f : 7.0f);
    /* larger ones have no room upright: there only the buttons grow, not what is between them */
    if (settings.touch_size == TOUCH_SMALL) unit *= 0.8f;
    if (settings.touch_size == TOUCH_LARGE && w > h) unit *= 1.15f;
    float grown = settings.touch_size == TOUCH_LARGE && w < h ? 1.15f : 1;
    /* sideways they can go up, but not over those at the top */
    float up = w > h ? SDL_min(settings.touch_raised * h / 12, h - 5.9f * unit) : 0;
    for (int i = 0; i < BUTTONS; i++) {
        const float *p = w > h ? wide[i] : tall[i];
        buttons[i].x = (p[0] < 0 ? w : 0) + p[0] * unit;
        buttons[i].y = (p[1] < 0 ? h : 0) + p[1] * unit;
        buttons[i].r = p[2] * unit * grown;
        if (i < 2) buttons[i].y -= up;
        else if (w > h && i < 4) buttons[i].y = SDL_max(buttons[i].y - up, (i == 2 ? 2.1f : 0.7f) * unit);
        if (settings.touch_mirrored) buttons[i].x = w - buttons[i].x;
    }
    stick_x = settings.touch_mirrored ? w - 1.9f * unit : 1.9f * unit;
    stick_y = h - (w > h ? 1.9f : 3.2f) * unit - up;
}

bool TouchShown(void) { return shown && !settings.touch_off; }
float TouchHeight(void) { return 4.4f * unit; }

static bool Offered(const Button *b)
{
    return (b->key != ACTION_REWIND || settings.rewind) && (b->key != ACTION_FAST || settings.fast_forward);
}

static bool Near(const Button *b, float x, float y)
{
    float dx = x - b->x, dy = y - b->y, r = b->r * 1.25f;
    return dx * dx + dy * dy < r * r;
}

static const Button *ButtonAt(float x, float y)
{
    for (int b = 0; b < BUTTONS; b++)
        if (Offered(&buttons[b]) && Near(&buttons[b], x, y)) return &buttons[b];
    return NULL;
}

void ReleaseTouch(void) { memset(fingers, 0, sizeof fingers); }

void TouchEvent(const SDL_Event *e)
{
    if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        if (e->type == SDL_EVENT_KEY_DOWN && e->key.scancode == SDL_SCANCODE_AC_BACK) return;
        shown = false;
        ReleaseTouch();
        return;
    }
    if (settings.touch_off) return;
    if (e->type < SDL_EVENT_FINGER_DOWN || e->type > SDL_EVENT_FINGER_CANCELED) return;
    int i;
    float x = e->tfinger.x, y = e->tfinger.y;
    ScreenPoint(&x, &y);
    x *= width;
    y *= height;
    for (i = 0; i < FINGERS && !(fingers[i].down && fingers[i].id == e->tfinger.fingerID); i++) {}
    if (e->type == SDL_EVENT_FINGER_UP || e->type == SDL_EVENT_FINGER_CANCELED) {
        if (i < FINGERS) fingers[i].down = false;
        return;
    }
    if (e->type == SDL_EVENT_FINGER_DOWN && i == FINGERS) {
        shown = true;
        for (i = 0; i < FINGERS && fingers[i].down; i++) {}
        if (i == FINGERS) return;
        fingers[i].down = true;
        fingers[i].id = e->tfinger.fingerID;
        fingers[i].stick = (settings.touch_mirrored ? width - x : x) < width * 0.45f && !ButtonAt(x, y);
        if (settings.touch_buzz && ButtonAt(x, y)) Buzz();
        fingers[i].from_x = x;
        fingers[i].from_y = y;
    }
    if (i == FINGERS) return;
    fingers[i].x = x;
    fingers[i].y = y;
    if (!fingers[i].stick) return;
    /* the stick's middle comes along when the thumb goes far */
    float dx = x - fingers[i].from_x, dy = y - fingers[i].from_y, far = SDL_sqrtf(dx * dx + dy * dy), most = unit;
    if (far > most) {
        fingers[i].from_x = x - dx * most / far;
        fingers[i].from_y = y - dy * most / far;
    }
}

unsigned TouchActions(void)
{
    unsigned keys = 0;
    for (int i = 0; i < FINGERS; i++) {
        if (!fingers[i].down) continue;
        if (fingers[i].stick) {
            float dx = fingers[i].x - fingers[i].from_x, dy = fingers[i].y - fingers[i].from_y;
            float ax = SDL_fabsf(dx), ay = SDL_fabsf(dy);
            if (ax * ax + ay * ay < unit * unit * 0.04f) continue;
            if (ax > ay * 0.414f) keys |= dx < 0 ? KEY_LEFT : KEY_RIGHT;
            if (ay > ax * 0.414f) keys |= dy < 0 ? KEY_UP : KEY_DOWN;
        } else {
            const Button *b = ButtonAt(fingers[i].x, fingers[i].y);
            if (b) keys |= b->key;
        }
    }
    return keys;
}

static void Circle(SDL_Renderer *r, float x, float y, float radius, float alpha)
{
    enum { PARTS = 48 };
    SDL_Vertex v[PARTS + 1] = {0};
    int index[PARTS * 3];
    for (int i = 0; i <= PARTS; i++) {
        float a = i * 2 * SDL_PI_F / PARTS;
        v[i].position.x = x + (i == PARTS ? 0 : SDL_cosf(a) * radius);
        v[i].position.y = y + (i == PARTS ? 0 : SDL_sinf(a) * radius);
        v[i].color = (SDL_FColor){1, 1, 1, alpha};
    }
    for (int i = 0; i < PARTS; i++) {
        index[i * 3] = PARTS;
        index[i * 3 + 1] = i;
        index[i * 3 + 2] = (i + 1) % PARTS;
    }
    SDL_RenderGeometry(r, NULL, v, PARTS + 1, index, PARTS * 3);
}

void DrawTouch(SDL_Renderer *r)
{
    int w, h;
    SDL_GetCurrentRenderOutputSize(r, &w, &h);
    Layout(w, h);
    if (!TouchShown()) return;
    const float look = settings.touch_look == TOUCH_FAINT ? 0.5f : settings.touch_look == TOUCH_STRONG ? 2 : 1;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    unsigned keys = TouchActions();
    float x = stick_x, y = stick_y, kx = x, ky = y;
    for (int i = 0; i < FINGERS; i++)
        if (fingers[i].down && fingers[i].stick) {
            x = fingers[i].from_x; y = fingers[i].from_y;
            kx = fingers[i].x; ky = fingers[i].y;
        }
    Circle(r, x, y, 1.3f * unit, 0.12f * look);
    Circle(r, kx, ky, 0.55f * unit, 0.25f * look);
    for (int i = 0; i < BUTTONS; i++) {
        const Button *b = &buttons[i];
        if (!Offered(b)) continue;
        Circle(r, b->x, b->y, b->r, (keys & b->key ? 0.45f : 0.2f) * look);
        float scale = SDL_max(1, SDL_floorf(b->r * (b->label[1] ? 1.75f / 6 : 1) / 8));
        SDL_SetRenderScale(r, scale, scale);
        SDL_SetRenderDrawColorFloat(r, 1, 1, 1, SDL_min(0.8f * look, 1));
        SDL_RenderDebugText(r, b->x / scale - 4 * SDL_strlen(b->label), b->y / scale - 4, b->label);
        SDL_SetRenderScale(r, 1, 1);
    }
}
