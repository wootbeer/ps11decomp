/* Effects that change by line of the screen. In the original an interrupt runs these, at the line
 * that is in LYC, and hStatJump says which one. */
#include "level.h"

/* Ma'akai Volcano: a wave of ten steps down the screen, one every two lines. */
void HeatHaze(int step)
{
    static const struct { signed char y; u8 x; u16 addr; } steps[10] = {
        {0, 0, 0x1320}, {1, 1, 0x1338}, {0, 2, 0x1354}, {-1, 3, 0x136d}, {0, 3, 0x1389},
        {0, 3, 0x13a2}, {1, 2, 0x13bb}, {0, 1, 0x13d7}, {-1, 0, 0x13f0}, {0, 0, 0x140b}
    };
    if (steps[step].y) hHazeScrollY += steps[step].y;
    WriteIo(IO_SCY, hHazeScrollY);
    WriteIo(IO_SCX, steps[step].x);
    hStatJump = steps[(step + 1) % 10].addr;
    WriteIo(IO_LYC, ReadIo(IO_LYC) + 2);
}

/* Never used: starts the haze at a step that moves on every 16 frames, so that the wave would climb. */
void HeatHazeSelect(void)
{
    int step = ++wHeatHazeStep >> 4;
    if (step == 10) step = wHeatHazeStep = 0;
    if (step < 10) HeatHaze(step);
}

/* Before a boss: the scroll of every second line comes from a table. */
static void Warp(void)
{
    WriteIo(IO_LYC, ReadIo(IO_LYC) + 2);
    const u8 *line = Rom(0x18, wWarpLinePtr);
    WriteIo(IO_SCY, wScrollY + line[0]);
    WriteIo(IO_SCX, line[1]);
    wWarpLinePtr += 2;
}

/* The mission's number: from its line on, every line of the screen shows the same line of the map. */
static void BriefingStretch(void)
{
    WriteIo(IO_SCY, ReadIo(IO_SCY) - 1);
    WriteIo(IO_LYC, ReadIo(IO_LYC) + 1);
}

/* And then the same down to its line. */
static void BriefingSquash(void)
{
    WriteIo(IO_SCY, ReadIo(IO_SCY) - 1);
    if (ReadIo(IO_LY) < wBriefingLine) WriteIo(IO_LYC, ReadIo(IO_LYC) + 1);
}

void LineInterrupt(void)
{
    switch (hStatJump) {
    case 0x1320: HeatHaze(0); break;
    case 0x1338: HeatHaze(1); break;
    case 0x1354: HeatHaze(2); break;
    case 0x136d: HeatHaze(3); break;
    case 0x1389: HeatHaze(4); break;
    case 0x13a2: HeatHaze(5); break;
    case 0x13bb: HeatHaze(6); break;
    case 0x13d7: HeatHaze(7); break;
    case 0x13f0: HeatHaze(8); break;
    case 0x140b: HeatHaze(9); break;
    case 0x15c9: BriefingStretch(); break;
    case 0x15d6: BriefingSquash(); break;
    case 0x15ee: Warp(); break;
    }
}
