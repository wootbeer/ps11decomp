/* What a player can send when something is wrong: log.txt, next to the settings, and the one of the start before in
 * log-before.txt. Only what the program did and what it runs on: no folders, which may have the player's name. */
#include "port.h"

static SDL_IOStream *file;
static SDL_LogOutputFunction usual;
static void *usual_data;

/* SDL calls it for one message at a time. */
static void SDLCALL Write(void *data, int category, SDL_LogPriority priority, const char *message)
{
    enum { MOST = 2000 }; /* lines, should something go wrong at each frame */
    static int count;
    (void)data;
    usual(usual_data, category, priority, message);
    if (!file || count > MOST) return;
    Uint64 ms = SDL_GetTicks();
    SDL_IOprintf(file, "%6d.%03d  %s\n", (int)(ms / 1000), (int)(ms % 1000), count++ == MOST ? "and more" : message);
    SDL_FlushIO(file); /* there is no later, if it crashes */
}

void StartLog(void)
{
    char *path, *before;
    SDL_asprintf(&path, "%slog.txt", PortFolder());
    SDL_asprintf(&before, "%slog-before.txt", PortFolder());
    SDL_RenamePath(path, before);
    file = SDL_IOFromFile(path, "wb");
    SDL_free(path);
    SDL_free(before);
    SDL_GetLogOutputFunction(&usual, &usual_data);
    SDL_SetLogOutputFunction(Write, NULL);

    SDL_Time now;
    SDL_DateTime date = {0};
    if (SDL_GetCurrentTime(&now)) SDL_TimeToDateTime(now, &date, true);
    int sdl = SDL_GetVersion();
    SDL_Log("Project S-11 port " PORT_VERSION ", %04d-%02d-%02d %02d:%02d", date.year, date.month, date.day, date.hour, date.minute);
    SDL_Log("%s, SDL %d.%d.%d, %d processors, %d MB", SDL_GetPlatform(), SDL_VERSIONNUM_MAJOR(sdl), SDL_VERSIONNUM_MINOR(sdl),
            SDL_VERSIONNUM_MICRO(sdl), SDL_GetNumLogicalCPUCores(), SDL_GetSystemRAM());
}

/* Once the window and the sound are there, or aren't. */
void LogDevices(SDL_Window *window, SDL_Renderer *renderer, SDL_AudioStream *audio)
{
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    SDL_Log("Picture: %s, %s, %d x %d on a screen of %d x %d, %.1f Hz", SDL_GetCurrentVideoDriver(), SDL_GetRendererName(renderer),
            w, h, mode ? mode->w : 0, mode ? mode->h : 0, mode ? mode->refresh_rate : 0);
    SDL_AudioSpec spec;
    int samples;
    if (audio && SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(audio), &spec, &samples))
        SDL_Log("Sound: %s, %d Hz, %d channels, %d samples at a time", SDL_GetCurrentAudioDriver(), spec.freq, spec.channels, samples);
}

void EndLog(void)
{
    if (!file) return;
    SDL_Log("The end");
    SDL_SetLogOutputFunction(usual, usual_data);
    SDL_CloseIO(file);
    file = NULL;
}
