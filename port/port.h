/* The parts of the port itself. */
#ifndef PS11_PORT_H
#define PS11_PORT_H

#include <SDL3/SDL.h>
#include "../game/memory.h"

enum { ROM_SIZE = 0x80000 };

/* rom.c: the player's ROM. All return 0x80000 bytes to SDL_free, or NULL. */
u8 *LoadRom(const char *path);      /* the ROM, or a zip with it in it */
u8 *FindRom(void);                  /* in the folders it is looked for in */
bool KeepRom(const u8 *rom);        /* so that the next start finds it */
const char *RomFolder(void);        /* the folder to tell the player */

/* touch.c */
void TouchEvent(const SDL_Event *e);
u8 TouchKeys(void);
void DrawTouch(SDL_Renderer *renderer);

#endif
