/* Playing a level: the map, the script, the bosses, the screen. */
#ifndef PS11_LEVEL_H
#define PS11_LEVEL_H

#include "objects.h"

/* level.c */
enum { LEVEL_LOST, LEVEL_ENDED, LEVEL_DONE, LEVEL_GOES_ON };
void LoadLevelRecord(u8 level);
int PlayLevel(void);
/* For the host, before each frame of a level: all of the game is in `mem` and the hardware then, so it can be
 * kept, and gone on with later by ResumeLevel. False: the level is over. */
void LevelFrame(bool playing);
void StartLevel(void);
int PlayLevelFrame(void);
void StopMapScroll(void);
void StartMapScroll(void);
void PauseGame(void);
void UpdateMapInPlace(void);

/* script.c */
void RunLevelScript(void);

/* load.c */
void LoadLevel(void);
void LoadLevelTiles(void);
void LoadLevelExtras(void);

/* states.c: what runs in place of the level's own update, before and after a boss.
 * A state is the original's address of its routine, with the bank. */
#define STATE(bank, addr) ((uint32_t)(bank) << 16 | (addr))
enum {
    STATE_NOTHING = STATE(1, 0x5cde), STATE_BOSS_WARP_RUN = STATE(1, 0x5cf2),
    STATE_BOSS_EXPLODES = STATE(1, 0x5e6c), STATE_BOSS_FADE_OUT = STATE(1, 0x5eca),
    STATE_RESTORE_MAP = STATE(1, 0x5ef7), STATE_WAIT_FOR_SCROLL = STATE(1, 0x5f66),
    STATE_FADE_TO_NEXT_LEVEL = STATE(1, 0x5f80)
};
void SetState(uint32_t state);
bool RunState(uint32_t state); /* false if there is no such state */
void ClearStateVars(void);
void UpdateWarp(void);

#define wStateVars (&RAM8(0xc51f)) /* a state's own */

/* bosses.c */
bool RunBossState(uint32_t state);

/* miniboss.c */
void SpawnMiniBoss(void);
void UpdateMiniBoss(void);
bool RunMiniBossStep(u16 addr);

/* video.c */
u8 *Vram(u8 bank, u16 addr);
void CopyBlocks(u8 bank, u16 dest, const u8 *src, int blocks); /* of 16 bytes */
const u8 *CopyBlocksInFrames(u8 bank, u16 dest, const u8 *src, int frames);
void ShowBuffer(u8 bank);
void LoadOnePalette(void);
void WritePalettes(const u8 *colors);
void FadeIn(void);
void FadeOut(void);
void FadeToWhite(void);
void FadeFromWhite(void);
void DrawSprites(void);
enum { BLAST_ROWS = 10 };
const u8 *BlastTile(int row, int column);
/* Not in the original: all the sprites of a frame, also those that wait for the next one as the hardware has
 * only 40. The first is in front. */
enum { MORE_SPRITES = 512, MORE_GROUPS = 64, SPRITE_OF_SHIP = 0xe000, SPRITE_OF_EXPLODING_SHIP, SPRITE_OF_BOMB };
extern struct MoreSprites {
    bool on;
    int count;
    struct Sprite {
        s16 x;                   /* the hardware's, but also left and right of what it shows */
        u8 y, tile, attrs;
    } sprites[MORE_SPRITES];
    u8 oam[0xa0];                /* what wOamA is as long as they are up to date */
    /* the same by what they belong to, and where exactly that is */
    int groups;
    struct SpriteGroup {
        u16 who;                 /* an object's address, or SPRITE_OF_* */
        s16 y, x;                /* as in Sprite; its tiles' are relative to these */
        u8 y_part, x_part;       /* 1/256 of a pixel */
        int first, count;
    } group[MORE_GROUPS];
    struct SpriteOwner { u16 who; u8 y_part, x_part; } owners[MORE_GROUPS]; /* of what is in wSpriteQueue */
} moreSprites;
void SetStatForFrame(void);

/* lines.c */
void LineInterrupt(void);
void HeatHaze(int step);
void HeatHazeSelect(void);

/* screens.c, menus.c, story.c, main.c */
void ColorOnlyScreen(void);
void ShowSunsoftLogo(void);
void ShowParagonLogo(void);
void BriefingScreen(void);
void ContinueScreen(void);
void CreditsScreen(void);
void TitleScreen(void);
void DrawMenu(u8 menu);
void PasswordScreen(void);
void LoadStoryPicture(void);
void ShowStoryPage(void);
void WaitStoryKey(void);
void CloseStory(void);
void ClearMemory(u8 a, u8 d, u8 e);
void Main(void);
void PlayFromLevel(u8 level, u8 lives);
void ResumeLevel(void);
#define PASSWORDS Rom(0, ROM_LEVEL_PASSWORDS) /* 2 bytes a level */
void NewGame(void);

/* input.c */
void ReadKeys(void);
bool RunPlayerFunc(void); /* true ends the level */

#endif
