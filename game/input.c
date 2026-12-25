#include "level.h"

/* The buttons, and what changed since the last time. */
void ReadKeys(void)
{
    u8 before = hKeys;
    WriteIo(IO_JOYP, 0x10); /* half of them at a time; reading again gives the lines time */
    ReadIo(IO_JOYP);
    u8 keys = (ReadIo(IO_JOYP) & 15) << 4;
    WriteIo(IO_JOYP, 0x20);
    WriteIo(IO_JOYP, 0x20);
    WriteIo(IO_JOYP, 0x20);
    keys |= ReadIo(IO_JOYP) & 15;
    WriteIo(IO_JOYP, 0x30);

    hKeys = ~keys;
    hKeysChanged = hKeys ^ before;
    hKeysPressed = hKeysChanged & hKeys;
    hKeysReleased = hKeysChanged & before;
}

bool RunPlayerFunc(void)
{
    if (wPlayerFunc != 0x5c0b) return true; /* 1:5b69, which nothing sets, ends the level */
    ReadKeys();
    hShipKeys = hKeys;
    hShipKeysPressed = hKeysPressed;
    return false;
}
