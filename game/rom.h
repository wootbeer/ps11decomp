/* Where the game's data is in the ROM: the address in its bank. The same names, without ROM_, are in
 * decomp/symbols.txt, with what each is made of; the levels' and most of the bosses' own data is found
 * through ROM_LEVELS and the table in bosses.c. */
#ifndef PS11_ROM_H
#define PS11_ROM_H

enum {
    ROM_EVENT_STATES = 0x00d7,         /* bank 00 */
    ROM_SUNSOFT_MAP = 0x0150,          /* bank 00 */
    ROM_SUNSOFT_TILES = 0x0448,        /* bank 00 */
    ROM_SUNSOFT_COLORS = 0x0c48,       /* bank 00 */
    ROM_PARAGON_MAP = 0x0d4d,          /* bank 00 */
    ROM_PARAGON_COLORS = 0x101d,       /* bank 00 */
    ROM_OBJECT_TYPES = 0x1461,         /* bank 00 */
    ROM_LEVEL_PASSWORDS = 0x15b9,      /* bank 00 */
    ROM_SONGS = 0x161e,                /* bank 00 */
    ROM_NO_SOUND = 0x16a3,             /* bank 00 */
    ROM_NOTES = 0x3f70,                /* bank 00 */
    ROM_BLANK_COLORS = 0x4000,         /* bank 01 */
    ROM_BLAST_COLORS = 0x4209,         /* bank 01 */
    ROM_BLAST_MAP = 0x42c9,            /* bank 01 */
    ROM_STATUS_BAR_MAP = 0x4481,       /* bank 01 */
    ROM_SPRITE_COLORS = 0x4535,        /* bank 01 */
    ROM_WEAPONS = 0x4575,              /* bank 01 */
    ROM_LEVEL_EXTRA_TILES = 0x48c3,    /* bank 01 */
    ROM_LEVEL_UPDATES = 0x52ab,        /* bank 01 */
    ROM_LEVELS = 0x5b6b,               /* bank 01 */
    ROM_SPRITE_TILES = 0x6000,         /* bank 01 */
    ROM_STATUS_BAR_TILES = 0x7000,     /* bank 01 */
    ROM_MORE_SPRITE_TILES = 0x7190,    /* bank 01 */
    ROM_WATER_TILES = 0x77e0,          /* bank 01 */
    ROM_RANDOM_WEAPON_ITEMS = 0x4000,  /* bank 02 */
    ROM_ENEMY_FIRE_PATTERNS = 0x4104,  /* bank 02 */
    ROM_TURRET_AIM = 0x5002,           /* bank 02 */
    ROM_PATH_A = 0x545c,               /* bank 02 */
    ROM_PATH_B = 0x5484,               /* bank 02 */
    ROM_NEXT_ITEM = 0x553a,            /* bank 02 */
    ROM_PATH_C = 0x55a8,               /* bank 02 */
    ROM_PATH_D = 0x55d0,               /* bank 02 */
    ROM_CONTINUE_TILES = 0x7000,       /* bank 02 */
    ROM_CONTINUE_MAP = 0x7b50,         /* bank 02 */
    ROM_CONTINUE_COLORS = 0x7e20,      /* bank 02 */
    ROM_PARAGON_TILES = 0x4000,        /* bank 03 */
    ROM_FADE_SHADES = 0x4000,          /* bank 04 */
    ROM_SPRITES = 0x4400,              /* bank 04 */
    ROM_FONT_TILES = 0x4000,           /* bank 05 */
    ROM_CREDITS_FIRST_MAP = 0x4b00,    /* bank 05 */
    ROM_CREDITS_MAP = 0x4f00,          /* bank 05 */
    ROM_CREDITS_FIRST_ATTRS = 0x6260,  /* bank 05 */
    ROM_CREDITS_ATTRS = 0x6660,        /* bank 05 */
    ROM_BOSS8_PATH = 0x7ae0,           /* bank 05 */
    ROM_BOSS8_GUNS = 0x7e69,           /* bank 05 */
    ROM_TITLE_TILES = 0x4000,          /* bank 06 */
    ROM_TITLE_SPRITE_TILES = 0x5000,   /* bank 06 */
    ROM_TITLE_MAP = 0x5040,            /* bank 06 */
    ROM_MENU_MAPS = 0x5280,            /* bank 06 */
    ROM_TITLE_ATTRS = 0x56e0,          /* bank 06 */
    ROM_MENU_ATTRS = 0x5920,           /* bank 06 */
    ROM_TITLE_COLORS = 0x5d80,         /* bank 06 */
    ROM_PASSWORD_CURSOR_PLACES = 0x5dc0, /* bank 06 */
    ROM_TITLE_SPRITE_COLORS = 0x5dc8,  /* bank 06 */
    ROM_BOSS5_CORE_TILES = 0x7900,     /* bank 06 */
    ROM_BOSS7_PATH_Y = 0x7910,         /* bank 08 */
    ROM_BOSS7_PATH_X = 0x7930,         /* bank 08 */
    ROM_MINI_BOSS_TILES = 0x4000,      /* bank 09 */
    ROM_MINI_BOSS_WAVE = 0x4800,       /* bank 09 */
    ROM_MINI_BOSSES = 0x4840,          /* bank 09 */
    ROM_MINI_BOSS_SPRITE = 0x4f45,     /* bank 09 */
    ROM_MINI_BOSS_EXPLOSION_SPEEDS = 0x50e0, /* bank 09 */
    ROM_BOSS5_PATH = 0x7910,           /* bank 0d */
    ROM_BRIEFING_COLORS = 0x4a62,      /* bank 0e */
    ROM_BRIEFINGS = 0x4a72,            /* bank 0e */
    ROM_SOUND_EFFECTS = 0x7343,        /* bank 10 */
    ROM_BOSS2_PATH = 0x7ae0,           /* bank 12 */
    ROM_BOSS1_PATH_Y = 0x7328,         /* bank 15 */
    ROM_BOSS1_PATH_X = 0x7348,         /* bank 15 */
    ROM_WARP_LINES = 0x4000,           /* bank 18 */
    ROM_STORY_PAGES = 0x6387,          /* bank 1a */
    ROM_CREDITS_COLORS = 0x61d7,       /* bank 1d */
};

#endif
