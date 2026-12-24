/* Project S-11 on SDL3: the window, the buttons, the sound's output, and the game's frames.
 *
 * The game runs as it did: from one WaitFrame to the next. Here that shows the picture, plays the
 * frame's sound, reads the buttons and waits until the next frame is due.
 */
#include "port.h"
#include "hw.h"
#include "../game/level.h"
#include <SDL3/SDL_main.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

GameMemory mem;

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static SDL_AudioStream *audio;
static jmp_buf start_over;
static u8 pad_keys;

/* For tests: runs without waiting, takes the buttons from a file, saves pictures. */
static struct { long frames, frame; const u8 *keys; size_t keys_size; const char *pictures; SDL_IOStream *sound; } test;

enum { SOUND_RATE = 48000 };

static void Quit(int code)
{
    if (test.sound) SDL_CloseIO(test.sound);
    SDL_Quit();
    exit(code);
}

/* ---- Buttons ---- */

static u8 KeyboardKeys(void)
{
    static const struct { SDL_Scancode code; u8 key; } keys[] = {
        {SDL_SCANCODE_RIGHT, KEY_RIGHT}, {SDL_SCANCODE_LEFT, KEY_LEFT}, {SDL_SCANCODE_UP, KEY_UP}, {SDL_SCANCODE_DOWN, KEY_DOWN},
        {SDL_SCANCODE_D, KEY_RIGHT}, {SDL_SCANCODE_A, KEY_LEFT}, {SDL_SCANCODE_W, KEY_UP}, {SDL_SCANCODE_S, KEY_DOWN},
        {SDL_SCANCODE_Z, KEY_B}, {SDL_SCANCODE_J, KEY_B}, {SDL_SCANCODE_SPACE, KEY_B},
        {SDL_SCANCODE_X, KEY_A}, {SDL_SCANCODE_K, KEY_A},
        {SDL_SCANCODE_RETURN, KEY_START}, {SDL_SCANCODE_KP_ENTER, KEY_START},
        {SDL_SCANCODE_RSHIFT, KEY_SELECT}, {SDL_SCANCODE_BACKSPACE, KEY_SELECT}, {SDL_SCANCODE_TAB, KEY_SELECT}
    };
    const bool *down = SDL_GetKeyboardState(NULL);
    u8 result = 0;
    if (SDL_GetModState() & (SDL_KMOD_ALT | SDL_KMOD_GUI)) return 0; /* Alt+Enter, Alt+Tab */
    for (size_t i = 0; i < SDL_arraysize(keys); i++)
        if (down[keys[i].code]) result |= keys[i].key;
    return result;
}

static u8 PadKeys(void)
{
    static const struct { SDL_GamepadButton button; u8 key; } keys[] = {
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, KEY_RIGHT}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, KEY_LEFT},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, KEY_UP}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, KEY_DOWN},
        {SDL_GAMEPAD_BUTTON_SOUTH, KEY_B}, {SDL_GAMEPAD_BUTTON_WEST, KEY_B},
        {SDL_GAMEPAD_BUTTON_EAST, KEY_A}, {SDL_GAMEPAD_BUTTON_NORTH, KEY_A},
        {SDL_GAMEPAD_BUTTON_START, KEY_START}, {SDL_GAMEPAD_BUTTON_BACK, KEY_SELECT}
    };
    enum { DEAD = 12000 };
    u8 result = 0;
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; i < count; i++) {
        SDL_Gamepad *pad = SDL_GetGamepadFromID(ids[i]);
        if (!pad) continue;
        for (size_t k = 0; k < SDL_arraysize(keys); k++)
            if (SDL_GetGamepadButton(pad, keys[k].button)) result |= keys[k].key;
        int x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
        if (x > DEAD) result |= KEY_RIGHT;
        if (x < -DEAD) result |= KEY_LEFT;
        if (y > DEAD) result |= KEY_DOWN;
        if (y < -DEAD) result |= KEY_UP;
    }
    SDL_free(ids);
    return result;
}

/* A real pad can't press left and right at once, and the game doesn't expect it. */
static u8 Buttons(void)
{
    if (test.frames) return test.frame < (long)test.keys_size ? test.keys[test.frame] : 0;
    u8 keys = KeyboardKeys() | pad_keys | TouchKeys();
    if ((keys & (KEY_LEFT | KEY_RIGHT)) == (KEY_LEFT | KEY_RIGHT)) keys &= ~(KEY_LEFT | KEY_RIGHT);
    if ((keys & (KEY_UP | KEY_DOWN)) == (KEY_UP | KEY_DOWN)) keys &= ~(KEY_UP | KEY_DOWN);
    return keys;
}

static void HandleEvent(const SDL_Event *e)
{
    TouchEvent(e);
    switch (e->type) {
    case SDL_EVENT_QUIT: Quit(0); break;
    case SDL_EVENT_GAMEPAD_ADDED: SDL_OpenGamepad(e->gdevice.which); break;
    case SDL_EVENT_GAMEPAD_REMOVED: SDL_CloseGamepad(SDL_GetGamepadFromID(e->gdevice.which)); break;
    case SDL_EVENT_KEY_DOWN: {
        bool full = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN;
        if (e->key.repeat) break;
        if (e->key.scancode == SDL_SCANCODE_F11 || (e->key.scancode == SDL_SCANCODE_RETURN && e->key.mod & SDL_KMOD_ALT))
            SDL_SetWindowFullscreen(window, !full);
        else if (e->key.scancode == SDL_SCANCODE_ESCAPE && full) SDL_SetWindowFullscreen(window, false);
        else if (e->key.scancode == SDL_SCANCODE_AC_BACK) SDL_MinimizeWindow(window);
        break;
    }
    }
}

/* ---- The hardware the game sees ---- */

u8 ReadIo(u8 reg)
{
    static u8 keys;
    if (reg == IO_DIV) return SDL_GetTicksNS() * 16384 / 1000000000;
    if (reg != IO_JOYP) return HwRead(reg);
    keys = Buttons();
    u8 rows = HwRead(IO_JOYP), up = 0; /* a button that is down reads as 0 */
    if (!(rows & 0x10)) up |= keys & 15;
    if (!(rows & 0x20)) up |= keys >> 4;
    return 0xc0 | (rows & 0x30) | (~up & 15);
}

void WriteIo(u8 reg, u8 value) { HwWrite(reg, value); }

void RestartGame(void) { longjmp(start_over, 1); }

/* ---- Frames ---- */

/* The largest whole number of times the picture fits; at the top on an upright screen. */
static SDL_FRect PictureRect(void)
{
    int w, h;
    SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
    float scale = SDL_min((float)w / SCREEN_W, (float)h / SCREEN_H);
    if (scale > 1) scale = SDL_floorf(scale);
    SDL_FRect r = {0, 0, SCREEN_W * scale, SCREEN_H * scale};
    r.x = SDL_floorf((w - r.w) / 2);
    r.y = h > w * 1.3f ? SDL_floorf(h * 0.08f) : SDL_floorf((h - r.h) / 2);
    return r;
}

static Uint32 Rgb(u16 c)
{
    Uint32 r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
    return 0xff000000 | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

static void ShowPicture(void)
{
    static u16 picture[SCREEN_H][SCREEN_W];
    static Uint32 rgb[SCREEN_H][SCREEN_W];
    HwDrawFrame(picture);
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++) rgb[y][x] = Rgb(picture[y][x]);
    if (test.pictures && test.frame % 60 == 0) {
        char name[512];
        SDL_snprintf(name, sizeof name, "%s%05ld.bmp", test.pictures, test.frame);
        SDL_Surface *s = SDL_CreateSurfaceFrom(SCREEN_W, SCREEN_H, SDL_PIXELFORMAT_XRGB8888, rgb, sizeof rgb[0]);
        SDL_SaveBMP(s, name);
        SDL_DestroySurface(s);
    }
    SDL_UpdateTexture(texture, NULL, rgb, sizeof rgb[0]);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_FRect at = PictureRect();
    SDL_RenderTexture(renderer, texture, NULL, &at);
    DrawTouch(renderer);
    SDL_RenderPresent(renderer);
}

/* A little more or less than a frame's samples, so that what waits to be played stays the same
 * however fast the screen is. */
static void PlayFrame(void)
{
    enum { MOST = 1024, FRAME = 4 * 2, WANTED = SOUND_RATE / 20 };
    static float samples[MOST * 2];
    static double part;
    int waiting = audio ? SDL_GetAudioStreamQueued(audio) / FRAME : WANTED;
    double wanted = SOUND_RATE / FRAMES_A_SECOND;
    wanted *= 1 + SDL_clamp((WANTED - waiting) / (double)WANTED, -1, 1) * 0.005;
    part += wanted;
    int count = (int)part;
    part -= count;
    HwSound(samples, count);
    if (test.sound) SDL_WriteIO(test.sound, samples, count * FRAME);
    if (audio && waiting < WANTED * 4) SDL_PutAudioStreamData(audio, samples, count * FRAME);
}

/* The screen's own pace if it is that of the Game Boy, near enough; else the clock's. */
static void WaitForNextFrame(void)
{
    static Uint64 next;
    const Uint64 frame = (Uint64)(1000000000 / FRAMES_A_SECOND);
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    static int vsync = -1;
    int want = mode && mode->refresh_rate > 59 && mode->refresh_rate < 60.5f;
    if (want != vsync) {
        if (!SDL_SetRenderVSync(renderer, want)) SDL_SetRenderVSync(renderer, 0);
        vsync = want;
    }
    Uint64 now = SDL_GetTicksNS();
    int on = 0;
    SDL_GetRenderVSync(renderer, &on);
    if (on) next = SDL_max(next + frame / 2, now); /* only holds back a screen that doesn't wait: hidden windows */
    else {
        next += frame;
        if (now > next + frame * 4 || next > now + frame * 2) next = now;
    }
    if (next > now) SDL_DelayPrecise(next - now);
}

void WaitFrame(void)
{
    PlayFrame();
    ShowPicture();
    if (!test.frames) WaitForNextFrame();
    else if (++test.frame == test.frames) Quit(0);
    SDL_Event e;
    while (SDL_PollEvent(&e)) HandleEvent(&e);
    pad_keys = PadKeys();
    memcpy(mem.oam, wOamA, sizeof mem.oam);
    hFrame++;
}

/* ---- Start ---- */

static char *chosen; /* by the file dialog, which may answer on another thread */
static SDL_AtomicInt dialog_done;

static void SDLCALL Chosen(void *data, const char *const *files, int filter)
{
    (void)data;
    (void)filter;
    chosen = files && files[0] ? SDL_strdup(files[0]) : NULL;
    SDL_SetAtomicInt(&dialog_done, 1);
}

static void Text(float y, const char *text)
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

/* Until the player gives the right ROM. */
static u8 *AskForRom(void)
{
    static const SDL_DialogFileFilter filters[] = {{"Game Boy Color ROM", "gbc;gb;zip"}, {"All files", "*"}};
    const char *problem = NULL;
    for (;;) {
        bool ask = false;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            HandleEvent(&e);
            if (e.type == SDL_EVENT_DROP_FILE) {
                chosen = SDL_strdup(e.drop.data);
                SDL_SetAtomicInt(&dialog_done, 1);
            }
            ask |= (e.type == SDL_EVENT_KEY_DOWN && !e.key.mod && e.key.scancode != SDL_SCANCODE_ESCAPE && e.key.scancode != SDL_SCANCODE_F11)
                || e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        }
        if (ask) SDL_ShowOpenFileDialog(Chosen, NULL, window, filters, SDL_arraysize(filters), NULL, false);
        if (SDL_SetAtomicInt(&dialog_done, 0)) {
            u8 *rom = chosen ? LoadRom(chosen) : FindRom();
            if (rom) {
                KeepRom(rom);
                return rom;
            }
            if (chosen) problem = "That isn't Project S-11 (USA, Game Boy Color).";
            SDL_free(chosen);
            chosen = NULL;
        }
        SDL_SetRenderDrawColor(renderer, 16, 20, 32, 255);
        SDL_RenderClear(renderer);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        Text(0, "PROJECT S-11");
        Text(30, "The game doesn't come with this program.");
        Text(42, "You need the ROM of your own copy.");
        Text(66, "Press a key to choose it, or drop it here,");
        Text(78, "or put it in this folder and start again:");
        Text(90, RomFolder());
        SDL_SetRenderDrawColor(renderer, 255, 120, 120, 255);
        if (problem) Text(130, problem);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
}

static void Fail(const char *what)
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Project S-11", SDL_GetError(), window);
    SDL_Log("%s: %s", what, SDL_GetError());
    Quit(1);
}

int main(int argc, char **argv)
{
    const char *rom_path = NULL;
    bool full = false;
    for (int i = 1; i < argc; i++) {
        size_t size;
        if (!SDL_strcmp(argv[i], "--fullscreen")) full = true;
        else if (!SDL_strcmp(argv[i], "--test-frames") && i + 1 < argc) test.frames = SDL_atoi(argv[++i]);
        else if (!SDL_strcmp(argv[i], "--test-keys") && i + 1 < argc) {
            test.keys = SDL_LoadFile(argv[++i], &size);
            test.keys_size = test.keys ? size : 0;
        }
        else if (!SDL_strcmp(argv[i], "--test-pictures") && i + 1 < argc) test.pictures = argv[++i];
        else if (!SDL_strcmp(argv[i], "--test-sound") && i + 1 < argc) test.sound = SDL_IOFromFile(argv[++i], "wb");
        else rom_path = argv[i];
    }
#ifdef SDL_PLATFORM_ANDROID
    full = true;
#endif
    SDL_SetAppMetadata("Project S-11", PORT_VERSION, "io.github.wootbeer.ps11");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait PortraitUpsideDown");
    if (!SDL_Init(SDL_INIT_VIDEO)) Fail("SDL");
    SDL_InitSubSystem(SDL_INIT_GAMEPAD);

    int scale = 4;
    SDL_Rect area;
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &area))
        scale = SDL_clamp(SDL_min(area.w / SCREEN_W, area.h / SCREEN_H) * 5 / 6, 2, 12);
    if (!SDL_CreateWindowAndRenderer("Project S-11", SCREEN_W * scale, SCREEN_H * scale,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (full ? SDL_WINDOW_FULLSCREEN : 0),
                                     &window, &renderer)) Fail("the window");
    SDL_SetWindowMinimumSize(window, SCREEN_W, SCREEN_H);
    if (full) SDL_HideCursor();
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
    if (!texture) Fail("the picture");
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);

    u8 *rom = rom_path ? LoadRom(rom_path) : FindRom();
    if (!rom && test.frames) { SDL_Log("no ROM"); Quit(2); }
    mem.rom = rom ? rom : AskForRom();

    if (!test.frames && SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        const SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, SOUND_RATE};
        audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
        if (audio) SDL_ResumeAudioStreamDevice(audio);
    }

    HwReset();
    setjmp(start_over); /* the game comes back here when it starts over */
    Uint64 random = test.frames ? 0 : SDL_GetTicksNS();
    ClearMemory(0x11, random >> 8 & 0xff, random & 0xff);
    Main();
    return 0;
}
