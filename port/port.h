/* The parts of the port itself. */
#ifndef PS11_PORT_H
#define PS11_PORT_H

#include <SDL3/SDL.h>
#include "../game/memory.h"

enum { ROM_SIZE = 0x80000 };

/* ---- rom.c: the player's ROM. All return 0x80000 bytes to SDL_free, or NULL. ---- */
u8 *LoadRom(const char *path);      /* the ROM, or a zip with it in it */
u8 *FindRom(void);                  /* in the folders it is looked for in */
bool KeepRom(const u8 *rom);        /* so that the next start finds it */
const char *RomFolder(void);        /* the folder to tell the player */
const char *PortFolder(void);       /* where settings and saved games go */
char *PortFile(const char *name);   /* a file there, to SDL_free */

/* ---- settings.c ---- */
enum { SCALE_WHOLE, SCALE_FIT };
enum { TURN_NONE, TURN_LEFT, TURN_RIGHT };
enum { TOUCH_NORMAL, TOUCH_SMALL, TOUCH_LARGE };
enum { TOUCH_FAINT = 1, TOUCH_STRONG };
enum { FILTER_NONE, FILTER_GRID, FILTER_SCANLINES, FILTER_SMOOTH, FILTER_ROUNDED };
enum { TONE_PLAIN, TONE_SOFT, TONE_SOFTER };
enum { HINTS = 3 }; /* starts that say where the menu is, unless it was opened */
/* Everything that isn't as in the original is off (0) by default. */
extern struct Settings {
    int full_screen, scale, filter, lcd_colors, all_sprites, motion, show_fps, wide, sides, sides_dim, tall, turn, turn_pad;
    int volume, music, effects, tone, bass, treble, rumble;
    int touch_off, touch_size, touch_look, touch_mirrored, touch_raised, touch_buzz;
    int pause_away, hints, window_w, window_h;
    int rapid_fire, endless_lives, endless_armor, endless_bombs;
    int fix_items, fix_ship_hits, fix_bomb, fix_flash;
    int rewind, fast_forward, mouse, mouse_fast;
    int start_lives, slot, best_score;
} settings;
void LoadSettings(void);
void SaveSettings(void);
enum { SET_DONE, SET_NO_SUCH, SET_BAD_VALUE };
int SetSetting(const char *name, const char *value); /* as the player writes it; no value turns it on */
void ListSettings(char *text, size_t size);

void LogSettings(void);                 /* those that aren't as at first */

/* ---- log.c: for when something is wrong ---- */
void StartLog(void);
void LogDevices(SDL_Window *window, SDL_Renderer *renderer, SDL_AudioStream *audio);
void EndLog(void);

/* ---- options.c: the command line ---- */
enum { SAY_NOTHING, SAY_HELP, SAY_VERSION, SAY_SETTINGS };
extern struct Options {
    const char *rom, *data;             /* NULL: not given */
    int level, load, say;               /* level 1 to 8, load a slot; 0 and -1 for none */
    char problem[64];                   /* to tell the player */
} options;
/* For tests: runs without waiting, takes the buttons from a file, saves pictures. */
extern struct Test { long frames, frame, state, rewind, refresh; const char *keys, *pictures, *sound, *screens; bool settings; } test;
void ReadOptions(int argc, char **argv, bool with_settings); /* once before the settings are loaded, once after */
bool SayAndQuit(void);                  /* it was only asked for text */

/* ---- input.c ---- */
/* What a button can do: the Game Boy's (KEY_*, the low 8 bits), then the port's own. */
enum { ACTION_MENU = 0x100, ACTION_REWIND = 0x200, ACTION_FAST = 0x400, ACTION_SAVE = 0x800, ACTION_LOAD = 0x1000,
       ACTIONS = 13, ACTION_MENU_BIT = 8 };
enum { KEYS_AN_ACTION = 3, PAD_LEFT_TRIGGER = SDL_GAMEPAD_BUTTON_COUNT, PAD_RIGHT_TRIGGER, PAD_BUTTONS };
typedef struct {
    const char *label, *name; /* in the menu; in the file */
    int keys[KEYS_AN_ACTION]; /* SDL_Scancode, 0 none */
    int pad[KEYS_AN_ACTION];  /* SDL_GamepadButton or PAD_*, -1 none */
} Binding;
extern Binding bindings[ACTIONS]; /* number i is bit i */
void DefaultBindings(void);
const char *PadButtonName(int button);
void InputEvent(const SDL_Event *e);    /* gamepads that come and go, touch */
unsigned ActionsDown(bool level);       /* in a level, or its menus and stories */
unsigned TurnedKeys(unsigned keys);     /* a gamepad's, if it is turned with the picture */
bool PadInUse(void);                    /* rather than the keyboard or the screen */
void Rumble(float strength, int ms);    /* the gamepads, or the phone while it is touched */
void Buzz(void);                        /* the phone: a touch button went down */

/* ---- touch.c ---- */
void TouchEvent(const SDL_Event *e);
unsigned TouchActions(void);
void DrawTouch(SDL_Renderer *renderer);
void ReleaseTouch(void);
bool TouchShown(void);
float TouchHeight(void);                /* how much of an upright screen the buttons are on */

/* ---- mouse.c ---- */
void MouseEvent(const SDL_Event *e);
unsigned MouseActions(bool level, unsigned others);
void MouseFlies(void);                  /* before each frame of a level */
void ForgetMouse(void);
void ShowPointer(SDL_Window *window, bool playing);

/* ---- tone.c ---- */
enum { TONE_TIMES = 4, TONE_MOST = 1024 };
void Tone(const float *in, float *out, int count, int rate); /* in: TONE_TIMES as many */
void Equalize(float *samples, int count, int rate);

/* ---- picture.c ---- */
/* All drawing is between these two, on a screen that is turned if the player wants it to be. */
void StartScreen(void);
void LoseTextures(void);                /* the graphics card forgot them: made again for the next frame */
void ShowScreen(void);
void ScreenPoint(float *x, float *y);   /* from the window to the turned screen, both 0 to 1 */
void FieldPoint(float *x, float *y);    /* from the window, 0 to 1, to the game's own pixels in the field */
void PictureShape(int *w, int *h);      /* of the window that shows it best */
bool OpenPicture(SDL_Window *window, SDL_Renderer *renderer);
void TakeSprites(void);                 /* with each copy to mem.oam */
void MakePicture(void);                 /* from the game's hardware as it is now */
void DrawPicture(float part);           /* not yet presented; part: with smooth motion, how far into the frame, 0 to 1 */
bool SavePicture(const char *path);

/* ---- smooth.c ---- */
struct MoreSprites;
void MakeSmooth(SDL_Renderer *renderer, const struct MoreSprites *list, const Uint32 *colors, int side, bool rounded); /* NULL: none */
void DrawSmooth(SDL_Renderer *renderer, float x, float y, float scale, float part, SDL_ScaleMode mode);
bool SmoothReady(void);                 /* the latest picture can be drawn between two frames */
void LoseSmooth(void);
void RoundPixels(const Uint32 *from, int w, int h, int pitch, Uint32 *to); /* 4 times as large */

/* ---- state.c: a game to go on with later ---- */
enum { SLOTS = 5, LAST_SLOT = 0 };      /* slot 0 is written when the program ends */
void StateFrame(bool playing);          /* at each LevelFrame */
bool StateInLevel(void);
bool SaveSlot(int slot);
bool LoadSlot(int slot);                /* then ResumeLevel */
bool SlotInfo(int slot, char *text, size_t size);
void PictureAgain(void);                /* with the settings as they are now, while the game stands still */
bool RewindFrame(void);                 /* a frame back; false: no more */
void StateRestore(void);                /* the latest frame, again */
void ForgetRewind(void);

/* ---- note.c ---- */
void ShowNote(const char *text);        /* for two seconds */
void DrawNote(SDL_Renderer *renderer, bool hint);
void DrawFps(SDL_Renderer *renderer);   /* counts the pictures too */

/* ---- menu.c ---- */
enum { MENU_CONTINUE, MENU_RESUME, MENU_START_OVER, MENU_LEVEL, MENU_QUIT };
int RunMenu(SDL_Window *window, SDL_Renderer *renderer, int *level); /* what to do then */

/* ---- ask.c ---- */
u8 *AskForRom(SDL_Window *window, SDL_Renderer *renderer);

/* ---- pace.c ---- */
typedef void ShowPart(float part);      /* shows the picture, so far into the frame, 0 to 1 */
void OpenPace(SDL_Window *window, SDL_Renderer *renderer);
void WaitForNextFrame(void);
void ShowFrameSmoothly(ShowPart *show); /* and waits */

/* ---- main.c ---- */
void HandleEvent(const SDL_Event *e);
extern bool helped;                     /* some of this score was made with the endless options */
void ApplySettings(void);
void TryVolume(float of);               /* a tone, as loud as the volume times this */
void QuitProgram(int code);

#endif
