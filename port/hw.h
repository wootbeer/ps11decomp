/* The parts of the Game Boy Color that the game's C still talks to: the display and the sound. */
#ifndef PS11_HW_H
#define PS11_HW_H

#include "../game/memory.h"

#define FRAMES_A_SECOND (4194304 / 70224.0) /* 59.73 */
enum { SCREEN_W = 160, SCREEN_H = 144 };

void HwReset(void);
u8 HwRead(u8 reg);          /* the buttons and the timer are the host's */
void HwWrite(u8 reg, u8 value);

/* The picture as the registers and video RAM are now, running the line effects on the way down.
 * Colors are the hardware's: 5 bits each, red lowest. */
void HwDrawFrame(u16 pixels[SCREEN_H][SCREEN_W]);

/* One frame's sound as this many samples: left and right, -1 to 1. */
void HwSound(float *samples, int count);

#endif
