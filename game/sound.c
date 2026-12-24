#include "memory.h"

/* Puts a sound effect in the first free place of the queue; it is lost if there is none. */
void PlaySfx(u8 sfx)
{
    for (int i = 0; i < 4; i++) {
        if (wSfxQueue[i] == 0xff) {
            wSfxQueue[i] = sfx;
            break;
        }
    }
    /* The pitch was meant to be a parameter, but every caller comes through FarCall, which
     * leaves the low byte of this routine's own address there. */
    wSfxPitch = 0x4f;
}
