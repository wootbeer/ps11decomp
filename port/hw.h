/* The parts of the Game Boy Color that the game's C still talks to: the display and the sound. */
#ifndef PS11_HW_H
#define PS11_HW_H

#include "../game/memory.h"

#define FRAMES_A_SECOND (4194304 / 70224.0) /* 59.73 */
enum { SCREEN_W = 160, SCREEN_H = 144 };

void HwReset(void);
bool HwInLevel(void);       /* the picture is a level's: the field and the status bar */
u8 HwRead(u8 reg);          /* the buttons and the timer are the host's */
void HwWrite(u8 reg, u8 value);

/* The picture as the registers and video RAM are now, running the line effects on the way down.
 * Colors are the hardware's: 5 bits each, red lowest. */
void HwDrawFrame(u16 pixels[SCREEN_H][SCREEN_W]);

/* Not the hardware's: in a level, the picture with up to WIDE_SIDE more pixels left and right of the field, and
 * the status bar at the end. Elsewhere it is as ever. Gives back how wide it is. */
enum { WIDE_SIDE = 48, WIDE_W = SCREEN_W + 2 * WIDE_SIDE }; /* 16:9 */
int HwDrawWide(u16 pixels[SCREEN_H][WIDE_W], int side);

/* Sprites to draw in place of the 40 in mem.oam, as many on a line as there are. NULL: those 40. */
struct Sprite;
void HwSprites(const struct Sprite *list, int count);

/* The registers, colors and channels; the size is that of this build only. */
int HwStateSize(void);
void HwSaveState(u8 *to);
void HwLoadState(const u8 *from);

/* How loud each channel is, 0 to 1; not the hardware's, and not part of its state. */
extern float hwVolumes[4];

/* One frame's sound as this many samples: left and right, -1 to 1. */
void HwSound(float *samples, int count);

#endif
