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

/* ---- settings.c ---- */
enum { SCALE_WHOLE, SCALE_FIT };
enum { TURN_NONE, TURN_LEFT, TURN_RIGHT };
enum { FILTER_NONE, FILTER_GRID, FILTER_SCANLINES, FILTER_SMOOTH };
/* Everything that isn't as in the original is off (0) by default. */
extern struct Settings {
    int full_screen, scale, filter, lcd_colors, all_sprites, wide, tall, turn, turn_pad;
    int volume, rumble;
    int rapid_fire, endless_lives, endless_armor, endless_bombs;
    int fix_items, fix_ship_hits, fix_bomb;
    int rewind, fast_forward;
    int start_lives, slot, best_score;
} settings;
void LoadSettings(void);
void SaveSettings(void);

/* ---- input.c ---- */
/* What a button can do: the Game Boy's (KEY_*, the low 8 bits), then the port's own. */
enum { ACTION_MENU = 0x100, ACTION_REWIND = 0x200, ACTION_FAST = 0x400, ACTIONS = 11 };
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
unsigned ActionsDown(void);
unsigned TurnedKeys(unsigned keys);     /* a gamepad's, if it is turned with the picture */
void Rumble(float strength, int ms);

/* ---- touch.c ---- */
void TouchEvent(const SDL_Event *e);
unsigned TouchActions(void);
void DrawTouch(SDL_Renderer *renderer);
void ReleaseTouch(void);
bool TouchShown(void);
float TouchHeight(void);                /* how much of an upright screen the buttons are on */

/* ---- picture.c ---- */
/* All drawing is between these two, on a screen that is turned if the player wants it to be. */
void StartScreen(void);
void LoseTextures(void);                /* the graphics card forgot them: made again for the next frame */
void ShowScreen(void);
void ScreenPoint(float *x, float *y);   /* from the window to the turned screen, both 0 to 1 */
void PictureShape(int *w, int *h);      /* of the window that shows it best */
bool OpenPicture(SDL_Window *window, SDL_Renderer *renderer);
void TakeSprites(void);                 /* with each copy to mem.oam */
void MakePicture(void);                 /* from the game's hardware as it is now */
void DrawPicture(void);                 /* not yet presented */
bool SavePicture(const char *path);

/* ---- state.c: a game to go on with later ---- */
enum { SLOTS = 5, LAST_SLOT = 0 };      /* slot 0 is written when the program ends */
void StateFrame(bool playing);          /* at each LevelFrame */
bool StateInLevel(void);
bool SaveSlot(int slot);
bool LoadSlot(int slot);                /* then ResumeLevel */
bool SlotInfo(int slot, char *text, size_t size);
bool RewindFrame(void);                 /* a frame back; false: no more */
void StateRestore(void);                /* the latest frame, again */
void ForgetRewind(void);

/* ---- menu.c ---- */
enum { MENU_CONTINUE, MENU_RESUME, MENU_START_OVER, MENU_LEVEL, MENU_QUIT };
int RunMenu(SDL_Window *window, SDL_Renderer *renderer, int *level); /* what to do then */

/* ---- main.c ---- */
void ApplySettings(void);
void QuitProgram(int code);

#endif
