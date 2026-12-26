/* The command line: COMMAND_LINE.md. */
#include "port.h"
#include <stdio.h>
#ifdef SDL_PLATFORM_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

struct Options options = {.load = -1};
struct Test test;

/* A Windows program with a window has no output of its own: it goes to the terminal that started it, if one did. */
static void Print(const char *text)
{
#ifdef SDL_PLATFORM_WINDOWS
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE); /* there is one already if it goes to a file */
    if (!out || out == INVALID_HANDLE_VALUE || !GetFileType(out)) {
        if (!AttachConsole(ATTACH_PARENT_PROCESS)) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Project S-11", text, NULL);
            return;
        }
        out = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        DWORD written;
        WriteFile(out, "\r\n", 2, &written, NULL);
    }
    DWORD written;
    WriteFile(out, text, (DWORD)SDL_strlen(text), &written, NULL);
#else
    fputs(text, stdout);
    fflush(stdout);
#endif
}

static void Problem(const char *text, const char *option)
{
    if (!options.problem[0]) SDL_snprintf(options.problem, sizeof options.problem, "%s: %.30s", text, option);
    SDL_Log("%s: %s", text, option);
}

/* The value of an option that needs one, as --name=value or --name value; NULL if it isn't this option. */
static const char *Value(const char *name, int argc, char **argv, int *i)
{
    size_t n = SDL_strlen(name);
    const char *arg = argv[*i];
    if (SDL_strncmp(arg, name, n)) return NULL;
    if (arg[n] == '=') return arg + n + 1;
    if (arg[n]) return NULL;
    if (*i + 1 < argc) return argv[++*i];
    Problem("This needs a value", arg);
    return "";
}

static int Number(const char *text, int least, int most, const char *option)
{
    char *end;
    long n = SDL_strtol(text, &end, 10);
    if (*text && !*end && n >= least && n <= most) return n;
    Problem("Not a number for this", option);
    return -1;
}

static void Set(const char *arg)
{
    char name[40];
    const char *value = SDL_strchr(arg, '=');
    SDL_strlcpy(name, arg, SDL_min(sizeof name, value ? (size_t)(value - arg) + 1 : sizeof name));
    switch (SetSetting(name, value ? value + 1 : NULL)) {
    case SET_NO_SUCH: Problem("No such option", arg); break;
    case SET_BAD_VALUE: Problem("Not a value for this", arg); break;
    case SET_DONE: break;
    }
}

void ReadOptions(int argc, char **argv, bool with_settings)
{
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i], *v;
        if (arg[0] != '-') {
            options.rom = arg;
        } else if ((v = Value("--rom", argc, argv, &i))) {
            options.rom = v;
        } else if ((v = Value("--data", argc, argv, &i))) {
            options.data = v;
        } else if ((v = Value("--level", argc, argv, &i))) {
            if (!with_settings) options.level = SDL_max(Number(v, 1, 8, arg), 0);
        } else if ((v = Value("--load", argc, argv, &i))) {
            if (!with_settings) options.load = Number(v, 1, SLOTS - 1, arg);
        } else if (!SDL_strcmp(arg, "--continue")) {
            options.load = LAST_SLOT;
        } else if (!SDL_strcmp(arg, "--windowed") || !SDL_strcmp(arg, "--window")) {
            if (with_settings) settings.full_screen = 0;
        } else if (!SDL_strcmp(arg, "--help") || !SDL_strcmp(arg, "-h") || !SDL_strcmp(arg, "/?")) {
            options.say = SAY_HELP;
        } else if (!SDL_strcmp(arg, "--version")) {
            options.say = SAY_VERSION;
        } else if (!SDL_strcmp(arg, "--list-settings")) {
            options.say = SAY_SETTINGS;
        } else if (!SDL_strcmp(arg, "--test-settings")) {
            test.settings = true;
        } else if ((v = Value("--test-state", argc, argv, &i))) {
            test.state = SDL_atoi(v);
        } else if ((v = Value("--test-rewind", argc, argv, &i))) {
            settings.rewind = test.rewind = SDL_atoi(v);
        } else if ((v = Value("--test-frames", argc, argv, &i))) {
            test.frames = SDL_atoi(v);
        } else if ((v = Value("--test-keys", argc, argv, &i))) {
            test.keys = v;
        } else if ((v = Value("--test-pictures", argc, argv, &i))) {
            test.pictures = v;
        } else if ((v = Value("--test-screens", argc, argv, &i))) { /* as shown, each one */
            test.screens = v;
        } else if ((v = Value("--test-refresh", argc, argv, &i))) {
            test.refresh = SDL_atoi(v);
        } else if ((v = Value("--test-sound", argc, argv, &i))) {
            test.sound = v;
        } else if ((v = Value("--set", argc, argv, &i))) {
            if (with_settings) Set(v);
        } else if (with_settings) {
            if (!SDL_strncmp(arg, "--", 2)) Set(arg + 2);
            else Problem("No such option", arg);
        }
    }
}

bool SayAndQuit(void)
{
    static const char help[] =
        "ProjectS11 [options] [ROM file]\n\n"
        "  --rom <file>           this ROM, or a zip of it; kept, so it is needed only once\n"
        "  --level <1-8>          straight into a level\n"
        "  --continue             go on from where you last quit\n"
        "  --load <1-4>           go on from a saved game\n"
        "  --fullscreen           full screen\n"
        "  --windowed             in a window\n"
        "  --<setting>=<value>    any setting, for example --wide=on --filter=scanlines\n"
        "  --list-settings        the settings, their values, and what they are now\n"
        "  --data <folder>        keep the settings and saved games there\n"
        "  --version\n"
        "  --help\n\n"
        "Settings given here are kept, as if changed in the menu. More: COMMAND_LINE.md\n";
    if (options.say == SAY_NOTHING) return false;
    if (options.say == SAY_HELP) Print(help);
    if (options.say == SAY_VERSION) Print("Project S-11 port " PORT_VERSION "\n");
    if (options.say == SAY_SETTINGS) {
        static char text[4096];
        ListSettings(text, sizeof text);
        Print(text);
    }
    return true;
}
