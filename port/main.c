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
static SDL_AudioStream *audio;

/* What the program does after a longjmp out of the game. */
enum { START_FIRST, START_OVER, START_LEVEL, START_RESUME };
static jmp_buf start;
static int start_level;

static unsigned actions; /* the buttons that are down, for this frame */
static bool level_on;
static bool want_menu;
bool helped;

/* For tests: runs without waiting, takes the buttons from a file, saves pictures. */
static struct { long frames, frame; const u8 *keys; size_t keys_size; const char *pictures; SDL_IOStream *sound; long state, rewind, level; bool settings; } test;

enum { SOUND_RATE = 48000 };

/* The window's size, for the next start. */
static void KeepWindowSize(void)
{
    if (SDL_GetWindowFlags(window) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED | SDL_WINDOW_MINIMIZED)) return;
    SDL_GetWindowSize(window, &settings.window_w, &settings.window_h);
}

static void Quit(int code)
{
    if (test.sound) SDL_CloseIO(test.sound);
    if (!test.frames && window) {
        SaveSlot(LAST_SLOT); /* if a level is being played */
        KeepWindowSize();
        SaveSettings();
    }
    SDL_Quit();
    exit(code);
}

void QuitProgram(int code) { Quit(code); }

/* The shape of the picture that the window has the size for. */
static int was_w = SCREEN_W, was_h = SCREEN_H;

void ApplySettings(void)
{
    static int full = -1;
    if (full != settings.full_screen) {
        if (full == 0) KeepWindowSize();
        full = settings.full_screen;
        SDL_SetWindowFullscreen(window, full);
    }
    if (audio) SDL_SetAudioStreamGain(audio, settings.volume * settings.volume / 100.0f);
    int shape_w, shape_h;
    PictureShape(&shape_w, &shape_h);
    if (!full && (was_w != shape_w || was_h != shape_h)) { /* the window gets the picture's shape, about as large */
        int w, h;
        SDL_Rect area = {0, 0, 1 << 14, 1 << 14};
        SDL_GetWindowSize(window, &w, &h);
        SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window), &area);
        /* the pixels stay as large as they are, or were before a shape that had no room for that */
        static float wanted, got;
        float scale = SDL_min((float)w / was_w, (float)h / was_h);
        if (!wanted || SDL_fabsf(scale - got) > 0.05f) wanted = scale;
        got = SDL_min(wanted, SDL_min((float)area.w / shape_w, area.h * 0.9f / shape_h));
        was_w = shape_w;
        was_h = shape_h;
        SDL_SetWindowSize(window, (int)(got * shape_w + 0.5f), (int)(got * shape_h + 0.5f));
    }
    moreSprites.on = settings.all_sprites || settings.wide; /* the 40 don't have those at the sides */
    fixes = (struct Fixes){.items = settings.fix_items, .shipHits = settings.fix_ship_hits, .bomb = settings.fix_bomb};
}

/* ---- Buttons ---- */

/* The Game Boy's. A real pad can't press left and right at once, and the game doesn't expect it. */
static u8 Buttons(void)
{
    if (test.frames) return test.frame < (long)test.keys_size ? test.keys[test.frame] : 0;
    u8 keys = actions;
    if ((keys & (KEY_LEFT | KEY_RIGHT)) == (KEY_LEFT | KEY_RIGHT)) keys &= ~(KEY_LEFT | KEY_RIGHT);
    if ((keys & (KEY_UP | KEY_DOWN)) == (KEY_UP | KEY_DOWN)) keys &= ~(KEY_UP | KEY_DOWN);
    /* A new press fires sooner than holding does. Falling Flame is better held: it spreads. */
    if (settings.rapid_fire && level_on && wWeapon >> 4 != WEAPON_FALLING_FLAME && hFrame & 2) keys &= ~KEY_B;
    return keys;
}

static void HandleEvent(const SDL_Event *e)
{
    InputEvent(e);
    switch (e->type) {
    case SDL_EVENT_QUIT: Quit(0); break;
    case SDL_EVENT_KEY_DOWN:
        if (e->key.repeat) break;
        if (e->key.scancode == SDL_SCANCODE_AC_BACK) want_menu = true; /* is up again at once */
        if (e->key.scancode == SDL_SCANCODE_F11 || (e->key.scancode == SDL_SCANCODE_RETURN && e->key.mod & SDL_KMOD_ALT)) {
            settings.full_screen = !settings.full_screen;
            ApplySettings();
            if (settings.full_screen) SDL_HideCursor();
            else SDL_ShowCursor();
        }
        break;
    case SDL_EVENT_GAMEPAD_REMOVED: /* its batteries are empty, say */
        if (level_on && PadInUse()) want_menu = true;
        break;
    }
}

/* What can't wait until the events are read, or comes while the menu reads them. Those of the app's coming and
 * going are only ever sent here. */
static bool SDLCALL Watch(void *data, SDL_Event *e)
{
    (void)data;
    if (e->type == SDL_EVENT_RENDER_DEVICE_RESET) LoseTextures();
    if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND) { /* Android may end the program without another word */
        SaveSlot(LAST_SLOT);
        SaveSettings();
    }
    if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND && level_on && settings.pause_away) want_menu = true;
    return true;
}

/* ---- The hardware the game sees ---- */

u8 ReadIo(u8 reg)
{
    static u8 keys;
    if (reg == IO_DIV && test.frames) return test.frame * 37; /* the same each time */
    if (reg == IO_DIV) return SDL_GetTicksNS() * 16384 / 1000000000;
    if (reg != IO_JOYP) return HwRead(reg);
    keys = Buttons();
    u8 rows = HwRead(IO_JOYP), up = 0; /* a button that is down reads as 0 */
    if (!(rows & 0x10)) up |= keys & 15;
    if (!(rows & 0x20)) up |= keys >> 4;
    return 0xc0 | (rows & 0x30) | (~up & 15);
}

void WriteIo(u8 reg, u8 value) { HwWrite(reg, value); }

void RestartGame(void) { longjmp(start, START_OVER); }

/* ---- Frames ---- */

static void ShowPicture(void)
{
    StartScreen();
    MakePicture();
    if (test.pictures && test.frame % 60 == 0) {
        char name[512];
        SDL_snprintf(name, sizeof name, "%s%05ld.bmp", test.pictures, test.frame);
        SavePicture(name);
    }
    DrawPicture();
    DrawTouch(renderer);
    if (!test.frames) DrawNote(renderer, !HwInLevel());
    ShowScreen();
}

/* A little more or less than a frame's samples, so that what waits to be played stays the same
 * however fast the screen is. */
static void PlayFrame(bool heard)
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
    for (int ch = 0; ch < 4; ch++) {
        int v = wChannelsFree >> ch & 1 ? settings.music : settings.effects;
        hwVolumes[ch] = v * v / 100.0f;
    }
    HwSound(samples, count);
    if (test.sound) SDL_WriteIO(test.sound, samples, count * FRAME);
    if (audio && heard && waiting < WANTED * 4) SDL_PutAudioStreamData(audio, samples, count * FRAME);
}

/* In the menu, where the game is silent. */
void TryVolume(float of)
{
    enum { COUNT = SOUND_RATE / 8, PITCH = 660 };
    static float tone[COUNT * 2];
    if (!audio) return;
    for (int i = 0; i < COUNT; i++) /* a square wave, as the Game Boy's, that fades out */
        tone[i * 2] = tone[i * 2 + 1] = (i * 2 * PITCH / SOUND_RATE % 2 ? 0.12f : -0.12f) * of * (COUNT - i) / COUNT;
    SDL_ClearAudioStream(audio);
    SDL_PutAudioStreamData(audio, tone, sizeof tone);
    SDL_ResumeAudioStreamDevice(audio);
}

/* A frame's time on this screen, and whether each of the screen's own is one of the game's. A screen of 60 Hz or a
 * multiple gets the game's pace changed a little to fit; the others show each frame at their next chance. */
static Uint64 FrameTime(float hz, bool *each)
{
    int times = SDL_max(1, (int)(hz / (float)FRAMES_A_SECOND + 0.5f));
    bool fits = hz / times > 59 && hz / times < 60.5f;
    *each = fits && times == 1;
    return (Uint64)(1000000000 / (fits ? hz / times : FRAMES_A_SECOND));
}

static void WaitForNextFrame(void)
{
    static Uint64 next;
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    bool each;
    const Uint64 frame = FrameTime(mode ? mode->refresh_rate : 0, &each);
    static int vsync = -1;
    int want = mode && mode->refresh_rate > 59; /* a slower screen would hold the game back */
    if (want != vsync) {
        if (!SDL_SetRenderVSync(renderer, want)) SDL_SetRenderVSync(renderer, 0);
        vsync = want;
    }
    Uint64 now = SDL_GetTicksNS();
    int on = 0;
    SDL_GetRenderVSync(renderer, &on);
    if (on && each) next = SDL_max(next + frame / 2, now); /* only holds back a screen that doesn't wait: hidden windows */
    else {
        next += frame;
        if (now > next + frame * 4 || next > now + frame * 2) next = now;
    }
    if (next > now) SDL_DelayPrecise(next - now);
}

/* Goes back as long as the button is held, then plays on from there. */
static void Rewind(void)
{
    bool any = false;
    while (actions & ACTION_REWIND && RewindFrame()) {
        any = true;
        ShowPicture(); /* the line effects change some of the state... */
        WaitForNextFrame();
        SDL_Event e;
        while (SDL_PollEvent(&e)) HandleEvent(&e);
        actions = ActionsDown(true);
    }
    if (!any) return;
    StateRestore(); /* ...so once more without them */
    longjmp(start, START_RESUME);
}

static void Menu(void)
{
    settings.hints = HINTS;
    if (audio) SDL_PauseAudioStreamDevice(audio);
    int what = RunMenu(window, renderer, &start_level);
    want_menu = false; /* it was open already */
    if (settings.full_screen) SDL_HideCursor();
    if (audio) SDL_ResumeAudioStreamDevice(audio);
    switch (what) {
    case MENU_QUIT: Quit(0); break;
    case MENU_START_OVER: longjmp(start, START_OVER);
    case MENU_LEVEL: longjmp(start, START_LEVEL);
    case MENU_RESUME: longjmp(start, START_RESUME);
    }
}

/* Goes on from the game's latest frame, as if from a file; or some frames back. What comes then must be the same
 * as without. */
static void TestState(void)
{
    if (test.rewind) {
        for (long i = 0; i < test.rewind; i++, test.frame--)
            if (!RewindFrame()) { SDL_Log("only %ld frames back", i); Quit(3); }
        longjmp(start, START_RESUME);
    }
    static u8 file[sizeof mem];
    if (!StateInLevel() || !SaveSlot(1)) { SDL_Log("no state to save at %ld", test.frame); Quit(3); }
    const u8 *rom = mem.rom;
    memset(&mem, 0x5a, sizeof file);
    mem.rom = rom;
    HwReset();
    if (!LoadSlot(1)) { SDL_Log("the state can't be loaded"); Quit(3); }
    longjmp(start, START_RESUME);
}

/* The player went to another window: the menu, in a level; else the game waits. Not at once, as a change to full
 * screen takes the window away for a moment too, and only if the window ever is the one in use. */
static void PauseWhileAway(void)
{
    enum { FRAMES_AWAY = 15 };
    static int away;
    static bool was_here;
    bool here = SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS;
    if (here || !settings.pause_away) {
        was_here |= here;
        away = 0;
        return;
    }
    if (!was_here || ++away != FRAMES_AWAY) return;
    if (level_on) {
        want_menu = true;
        return;
    }
    if (audio) SDL_PauseAudioStreamDevice(audio);
    while (!(SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS)) {
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, 100)) HandleEvent(&e);
        StartScreen();
        DrawPicture();
        ShowScreen();
    }
    if (audio) SDL_ResumeAudioStreamDevice(audio);
}

static void QuickSave(void)
{
    char text[32];
    SDL_snprintf(text, sizeof text, "Saved in place %d", settings.slot);
    ShowNote(!StateInLevel() ? "You can save while you play a level" : SaveSlot(settings.slot) ? text : "It couldn't be saved");
}

static void QuickLoad(void)
{
    char text[32];
    SDL_snprintf(text, sizeof text, "Nothing in place %d", settings.slot);
    if (!LoadSlot(settings.slot)) {
        ShowNote(text);
        return;
    }
    SDL_snprintf(text, sizeof text, "Loaded place %d", settings.slot);
    ShowNote(text);
    longjmp(start, START_RESUME);
}

/* Select + Start opens the menu, but nobody presses both in the same frame. With Start first the game would pause, or
 * begin, before the menu is there: so a gamepad's Start waits a moment for Select. One let go before that still counts. */
static int start_waited;

static unsigned HoldStart(unsigned down)
{
    enum { MOST = 5 };
    if (down & KEY_START && down & KEY_SELECT) start_waited = MOST;
    else if (down & KEY_START && start_waited < MOST && PadInUse()) {
        start_waited++;
        return down & ~(unsigned)KEY_START;
    } else if (!(down & KEY_START)) {
        if (start_waited && start_waited < MOST) down |= KEY_START;
        start_waited = 0;
    }
    return down;
}

void WaitFrame(void)
{
    enum { FAST = 4 };
    static int skipped;
    static unsigned before, ignored; /* ignored: down since before the menu closed */
    if (test.frames && test.state && test.frame >= test.state && StateInLevel()) {
        test.state = 0;
        TestState();
    }
    bool shown = !(settings.fast_forward && actions & ACTION_FAST) || ++skipped >= FAST;
    PlayFrame(shown);
    if (shown) {
        skipped = 0;
        ShowPicture();
    } else {
        MakePicture(); /* the line effects are part of the game */
    }
    if (test.frames) {
        if (++test.frame == test.frames) Quit(0);
    } else if (shown) {
        WaitForNextFrame();
    }
    SDL_Event e;
    while (SDL_PollEvent(&e)) HandleEvent(&e);
    if (!test.frames) PauseWhileAway();
    actions = ActionsDown(level_on);
    ignored &= actions;
    actions = HoldStart(actions & ~ignored);
    if ((actions & 0xff) == (KEY_SELECT | KEY_START)) actions |= ACTION_MENU; /* every gamepad has these; A and B too restart the game */
    if (want_menu || actions & ~before & ACTION_MENU) {
        want_menu = false;
        before = ignored = ~0u;
        start_waited = 0;
        Menu();
        actions = 0;
    }
    unsigned now = actions & ~before;
    before = actions;
    if (now & ACTION_SAVE) QuickSave();
    if (now & ACTION_LOAD) QuickLoad();
    if (settings.rewind && actions & ACTION_REWIND) Rewind();

    memcpy(mem.oam, wOamA, sizeof mem.oam);
    TakeSprites();
    hFrame++;
}

/* What the player chose to have different from the original, before each frame of a level. */
void LevelFrame(bool playing)
{
    static u8 armor, flash;
    level_on = playing;
    StateFrame(playing);
    if (!playing) {
        armor = 0;      /* what a loaded game has less of was not lost now */
        flash = 0xff;
        return;
    }
    if (settings.rumble) {
        if (wArmor < armor) Rumble(wArmor ? 0.5f : 1, wArmor ? 120 : 500);
        if (wBombFlash > flash) Rumble(0.8f, 400);
    }
    if (settings.endless_lives && wLives < 1) wLives = 1;
    if (settings.endless_armor && wArmor) wArmor = ARMOR_FULL;
    if (settings.endless_bombs && wBombs < 1) wBombs = 1;
    armor = wArmor;
    flash = wBombFlash;
    int score = (wScoreHigh >> 4) * 1000 + (wScoreHigh & 15) * 100 + (wScoreLow >> 4) * 10 + (wScoreLow & 15);
    if (!score) helped = false; /* a new game */
    helped |= settings.endless_lives || settings.endless_armor || settings.endless_bombs;
    if (!helped && score > settings.best_score) settings.best_score = score;
}

/* ---- Start ---- */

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
            if (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED) { /* it may be in the folder now */
                u8 *rom = FindRom();
                if (rom) return rom;
            }
            if (e.type == SDL_EVENT_DROP_FILE) {
                chosen = SDL_strdup(e.drop.data);
                SDL_SetAtomicInt(&dialog_done, 1);
            }
            ask |= (e.type == SDL_EVENT_KEY_DOWN && !e.key.mod && e.key.scancode != SDL_SCANCODE_ESCAPE && e.key.scancode != SDL_SCANCODE_F11 && e.key.scancode != SDL_SCANCODE_AC_BACK)
                || e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        }
        if (ask) SDL_ShowOpenFileDialog(Chosen, NULL, window, filters, SDL_arraysize(filters), NULL, false);
        if (SDL_SetAtomicInt(&dialog_done, 0)) {
            u8 *rom = chosen ? LoadRom(chosen) : FindRom();
            if (rom) {
                KeepRom(rom);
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
        Text(0, "PROJECT S-11");
        Text(30, "The game doesn't come with this program.");
        Text(42, "You need the ROM of your own copy.");
        Text(66, "Press a key or button to choose it, or drop it here,");
        Text(78, "or put it in this folder:");
        Text(90, RomFolder());
        SDL_SetRenderDrawColor(renderer, 255, 120, 120, 255);
        if (problem) Text(130, problem);
        ShowScreen();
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
    bool full = false, window_only = false;
    for (int i = 1; i < argc; i++) {
        size_t size;
        if (!SDL_strcmp(argv[i], "--fullscreen")) full = true;
        else if (!SDL_strcmp(argv[i], "--window")) window_only = true;
        else if (!SDL_strcmp(argv[i], "--test-settings")) test.settings = true;
        else if (!SDL_strcmp(argv[i], "--test-state") && i + 1 < argc) test.state = SDL_atoi(argv[++i]);
        else if (!SDL_strcmp(argv[i], "--test-rewind") && i + 1 < argc) settings.rewind = test.rewind = SDL_atoi(argv[++i]);
        else if (!SDL_strcmp(argv[i], "--test-level") && i + 1 < argc) test.level = SDL_atoi(argv[++i]);
        else if (!SDL_strcmp(argv[i], "--test-frames") && i + 1 < argc) test.frames = SDL_atoi(argv[++i]);
        else if (!SDL_strcmp(argv[i], "--test-keys") && i + 1 < argc) {
            test.keys = SDL_LoadFile(argv[++i], &size);
            test.keys_size = test.keys ? size : 0;
        }
        else if (!SDL_strcmp(argv[i], "--test-pictures") && i + 1 < argc) test.pictures = argv[++i];
        else if (!SDL_strcmp(argv[i], "--test-sound") && i + 1 < argc) test.sound = SDL_IOFromFile(argv[++i], "wb");
        else rom_path = argv[i];
    }
    SDL_SetAppMetadata("Project S-11", PORT_VERSION, "io.github.wootbeer.ps11");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait PortraitUpsideDown");
    if (!SDL_Init(SDL_INIT_VIDEO)) Fail("SDL");
    if (test.frames && !test.settings) DefaultBindings();
    else LoadSettings();
    if (full) settings.full_screen = 1;
    if (window_only) settings.full_screen = 0;
#ifdef SDL_PLATFORM_ANDROID
    settings.full_screen = 1;
#endif
    SDL_InitSubSystem(SDL_INIT_GAMEPAD);

    int scale = 4;
    SDL_Rect area = {0, 0, 1 << 14, 1 << 14};
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &area))
        scale = SDL_clamp(SDL_min(area.w / SCREEN_W, area.h / SCREEN_H) * 5 / 6, 2, 12);
    int window_w = SCREEN_W * scale, window_h = SCREEN_H * scale;
    bool same_size = settings.window_w >= SCREEN_H && settings.window_h >= SCREEN_H;
    if (same_size) { /* as large as last time, if that fits */
        window_w = SDL_min(settings.window_w, area.w);
        window_h = SDL_min(settings.window_h, area.h);
    }
    if (!SDL_CreateWindowAndRenderer("Project S-11", window_w, window_h,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (settings.full_screen ? SDL_WINDOW_FULLSCREEN : 0),
                                     &window, &renderer)) Fail("the window");
    SDL_SetWindowMinimumSize(window, SCREEN_H, SCREEN_H);
    if (settings.full_screen) SDL_HideCursor();
    if (!OpenPicture(window, renderer)) Fail("the picture");
    if (same_size) PictureShape(&was_w, &was_h);
    SDL_AddEventWatch(Watch, NULL);

    u8 *rom = rom_path ? LoadRom(rom_path) : FindRom();
    if (!rom && test.frames) { SDL_Log("no ROM"); Quit(2); }
    mem.rom = rom ? rom : AskForRom();
    if (settings.hints < HINTS) settings.hints++;

    if (!test.frames && SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        const SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, SOUND_RATE};
        audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
        if (audio) SDL_ResumeAudioStreamDevice(audio);
    }
    ApplySettings();

    HwReset();
    int how = setjmp(start); /* the game comes back here when it starts over */
    if (how == START_FIRST && test.level >= 1 && test.level <= 8) {
        how = START_LEVEL;
        start_level = test.level - 1;
    }
    HwSprites(NULL, 0);
    level_on = false;
    if (how == START_RESUME) ResumeLevel();
    LevelFrame(false);
    ForgetRewind();
    Uint64 random = test.frames ? 0 : SDL_GetTicksNS();
    ClearMemory(0x11, random >> 8 & 0xff, random & 0xff);
    if (how == START_LEVEL) PlayFromLevel(start_level, settings.start_lives);
    Main();
    return 0;
}
