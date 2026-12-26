/* When each frame of the game is due, and when it is shown. */
#include "port.h"
#include "hw.h"

static SDL_Window *window;
static SDL_Renderer *renderer;

void OpenPace(SDL_Window *w, SDL_Renderer *r)
{
    window = w;
    renderer = r;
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

static Uint64 next; /* when the next frame of the game is due */

/* Waits for the screen, or not; a slower one would hold the game back. */
static bool SetVSync(float hz)
{
    static int vsync = -1;
    int want = hz > 59 && !test.refresh, on = 0;
    if (want != vsync) {
        if (!SDL_SetRenderVSync(renderer, want)) SDL_SetRenderVSync(renderer, 0);
        vsync = want;
    }
    SDL_GetRenderVSync(renderer, &on);
    return on;
}

static float ScreenHz(void)
{
    if (test.refresh) return test.refresh;
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    return mode ? mode->refresh_rate : 0;
}

void WaitForNextFrame(void)
{
    bool each;
    const float hz = ScreenHz();
    const Uint64 frame = FrameTime(hz, &each);
    bool on = SetVSync(hz);
    Uint64 now = SDL_GetTicksNS();
    if (on && each) next = SDL_max(next + frame / 2, now); /* only holds back a screen that doesn't wait: hidden windows */
    else {
        next += frame;
        if (now > next + frame * 4 || next > now + frame * 2) next = now;
    }
    if (next > now) SDL_DelayPrecise(next - now);
}

/* ---- Smooth motion: a picture each time the screen shows one while the frame lasts ---- */

static Uint64 last; /* when the screen took the latest picture */

/* The screen shows a whole number of pictures a frame. */
static void ShowInStep(ShowPart *show, int times, Uint64 frame, Uint64 turn)
{
    const Uint64 start_at = SDL_GetTicksNS();
    for (int i = 1; i <= times; i++) {
        /* too slow for all of them: the game's speed comes first */
        if (i > 1 && SDL_GetTicksNS() - start_at > (i - 1) * turn + turn * 3 / 4) break;
        show((float)i / times);
    }
    last = SDL_GetTicksNS();
    next = SDL_max(next + frame / 2, last); /* as WaitForNextFrame */
    if (next > last) SDL_DelayPrecise(next - last);
}

/* The screen has a pace of its own: what is shown is where things are when it takes the picture. */
static void ShowBetween(ShowPart *show, Uint64 begin, Uint64 frame, Uint64 turn)
{
    for (int i = 0; i < 16; i++) {
        const Uint64 now = SDL_GetTicksNS();
        Uint64 at = now;
        if (last && now - last < turn * 4) /* the next time the screen takes one */
            for (at = last + turn; at < now; at += turn) {}
        if (at > begin + frame && !(i == 0 && now - last > frame * 3)) break; /* the next frame's */
        show(at <= begin ? 0 : SDL_min(1, (float)(at - begin) / frame));
        last = SDL_GetTicksNS();
    }
}

/* The screen doesn't wait: by our own clock, which goes on from frame to frame. */
static void ShowByClock(ShowPart *show, Uint64 begin, Uint64 frame, Uint64 turn)
{
    static Uint64 due;
    if (due < begin || due > begin + frame + turn) due = begin;
    for (; due < begin + frame; due += turn) {
        const Uint64 now = SDL_GetTicksNS();
        if (now > due + turn) continue; /* too slow for all of them */
        if (due > now) SDL_DelayPrecise(due - now);
        show((float)(due - begin) / frame);
    }
}

void ShowFrameSmoothly(ShowPart *show)
{
    bool each;
    const float hz = ScreenHz() > 1 ? ScreenHz() : 60;
    const Uint64 frame = FrameTime(hz, &each), turn = (Uint64)(1000000000 / hz);
    const int times = (int)((frame + turn / 2) / turn);
    if (test.frames) {
        for (int i = 1; i <= SDL_max(times, 1); i++) show((float)i / SDL_max(times, 1));
        return;
    }
    const bool on = SetVSync(hz);
    if (on && times && SDL_fabs((double)frame / turn - times) < 0.01) {
        ShowInStep(show, times, frame, turn);
        return;
    }
    Uint64 now = SDL_GetTicksNS();
    if (now > next + frame * 4 || next > now + frame * 2) next = now;
    const Uint64 begin = next;
    if (on) ShowBetween(show, begin, frame, turn);
    else ShowByClock(show, begin, frame, turn);
    next = begin + frame;
    now = SDL_GetTicksNS();
    /* with the screen's pace the next frame is made at once, but never more than one ahead */
    const Uint64 until = on ? begin : next;
    if (until > now) SDL_DelayPrecise(until - now);
}
