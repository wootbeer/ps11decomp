# How the game works

A Game Boy Color only game: 512 KB, MBC5, no save memory. Hand-written assembly.

## Basics
- `FarCall`: `bc` the bank, `hl` the routine. `rst 0` is `jp hl`.
- `WaitVBlank` also runs the sound. Start, Select, A and B together restart the game there.
- Sprites go in a queue (`wSpriteQueue`: Y, X, sprite, flags); `DrawSprites` turns it into hardware sprites.
  It goes forward one frame and backward the next, so when there are too many they flicker instead of going missing.
- In Ma'akai Volcano a chain of STAT interrupts waves the screen (`HeatHaze0` to `9`).

## A level
`PlayLevel` runs a frame at a time: palette, the state function or the level's own update, the map, the mini boss,
the ship, the objects, the sprites. The map moves a pixel every fifth frame.

`Levels` has 20 bytes for each: the map, the script, the tiles, the palettes. A script is lines of
`count, items..., delay`, the delay in script steps. Items:

| Byte | Then | |
|---|---|---|
| `00` | | the end of the level |
| `01`-`5f` | Y, Y speed (2), X, X speed (2), parameter, item | an enemy of type byte - 1 |
| `60`-`69` | | an event: state function byte - $60 of `EventStates` |
| `80`-`9f` | | song byte - $80 |
| `c0`-`c7` | | the mini boss |
| `fe` | 2 bytes | rows of the map left |
| `ff` | number, 8 bytes | a palette |

Every level is: song, enemies, a mini boss, more enemies, song 10, event 0 (the warp), the boss, event 1 (it blows up).

| Level | Enemies | Boss event |
|---|---|---|
| 1 Ekans Desert | 16-21 | 6 |
| 2 Kenhull Badlands | 10-15 | 2 |
| 3 Lewap Forest | 16, 17, 27-30 | 8 |
| 4 Bern Jungle | 0-4 | 7 |
| 5 Ma'akai Volcano | 23-26, 31 | 9 |
| 6 Giel Glacial Park | 32-35 | 5 |
| 7 Notav Space Quadrant | 0-9 | 4 |
| 8 Planet Cephei | 37-39, 41 | 3 |

## Objects
Shots, enemies, items, boss parts and explosions are 25 bytes each, in WRAM bank 2, in linked lists with a list of
free ones for each kind.

| Offset | |
|---|---|
| 0, 2 | next, previous (high byte first) |
| 4 | height |
| 5, 7 | Y, Y speed (8.8, high byte first) |
| 9 | width |
| a, c | X, X speed (8.8) |
| e | sprite |
| f | hits left |
| 10, 11 | the routine's own: a timer, a step |
| 12 | score, BCD |
| 13 | the routine's own, from the level script |
| 14 | `jp`, 15-16 the object's routine |
| 17 | frames it still shows as hit |
| 18 | flags: 0-1 the item it leaves, 2 can't touch the ship, 3 can't be hit, 4 shots push it back |

The routine is called by jumping to offset 14, so changing 15-16 changes what the object does: an enemy that dies
becomes its explosion that way.

The assembly has the names of all these (`OBJ_Y`, `FLAG_NO_HIT`, `ENEMY_...`, `SPRITE_...`): `decomp/constants.inc`.

## The ship
- `wWeapon`: the high nibble is the weapon (0 Laser, 1 Sonic, 2 Missile, 3 Sinus, 4 Falling Flame), the low one its
  power, 0 to 4. Holding B fires again every `wFireDelay` frames; pressing it again is faster.
- An item of the weapon you have adds power; another one changes the weapon and also adds power.
- `wArmor` is $90 when full. A bump or shot takes some; at 0 the ship is lost.
- The ship moves to a target an eighth of the way each frame, which is why it glides.

## Bosses
A boss is a picture on the map, moved with the scroll registers, so the level's map stops and comes back afterwards. What can
be hit are objects on top (`wBossParts`), moved along with it. Event 0 is the warp; the boss's own event sets it up in
six to eight frames (attributes and tiles, pictures, palettes one at a time, parts) and its last state is the fight.

| | How it fights |
|---|---|
| 1 | Flies around and fires from four guns |
| 2, 8 | Open (it can be hit), open and fast, open, then closed while it fires more |
| 3 | Two guns; without them the core opens |
| 4, 6 | A list of moves: right, left, drop, rise; it fires while it goes sideways |
| 5 | Four guns that open and close; the core takes its 64 hits four times |
| 7 | Four guns, and two eyes that must both go |

Mini bosses are a table of steps each: time and routine (`MiniBosses`, bank 9).

## Sound
A song is an order of patterns; a pattern is commands for all four channels: notes, instruments, waits, slides. An instrument is
a sound effect: for each channel a small program that writes its registers. Effects of the game take a channel from
the music until they end. `game/sound.c` has the commands; it all runs once a frame, in `UpdateSound`.

## The screen, line by line
Three effects change the scroll while the picture is drawn, by an interrupt at a chosen line (`game/lines.c`):
- Ma'akai Volcano's heat: a wave of ten steps, one every two lines.
- The warp before a boss: the scroll of every second line comes from a table.
- The mission number, which is pulled down the screen like a blind.

The port's picture is the same as the emulator's but for: the first frame after the screen turns on (blank on the hardware);
a few pixels at the left of the warp, where the original changes the scroll too late in the line; and lines 2 and 3 of the
volcano in frames where the original is busy and its interrupt comes late. The sound has the same loudness and
tones; only where each wave starts differs.

## Saved games and rewind (port)
At the top of the level loop (`LevelFrame`) all of the game is in `mem` and the hardware's registers: no C function is
half-way. A saved game is those two, about 50 KB, with a checksum. If the hardware part (`HwSaveState`) changes,
raise `VERSION` in `port/state.c`: older saved games are then refused. Rewind keeps what changed each frame, up to two minutes. To go on from one,
the port leaves the game with `longjmp` and calls `ResumeLevel`.

## Widescreen (port)
Nothing in the game changes; `HwDrawWide` only draws more of what is there. The field is the picture's first 120 pixels,
the status bar (the window) the last 40. Objects live from about 40 pixels left of the field to 48 right of it, and the
original hides those; `moreSprites` has them all, so there is no flicker in this mode.
- The ground is 128 pixels wide and the other half of its map is empty tiles (`$db`, `$0f`): it goes on mirrored, darker.
- `SidePixel` in `port/hw.c` makes the sides' looks. The common color comes from how much of the field each palette color
  has had in the last seconds.
- The bosses' maps are whole, 256 pixels wide, and are shown as they are.
- The bomb's blast is on the other map, beside the status bar, cut off where the field ends. The rest of it comes from
  its picture in the ROM (`BlastTile`).
- Screens without a level: `FillSides` in `port/picture.c` repeats the background if it is the same at both ends.

## Smooth motion (port)
The map moves a whole pixel every fifth frame, and what stands on it does the same: on a large screen that shakes.
`port/smooth.c` draws the field again over the plain picture, from layers: the ground (`HwDrawGround`) and each group of
sprites (`moreSprites.group`), at their places in fractions of a pixel.
- What has a speed has a place in 1/256 pixels. Whole steps, a few frames apart, are spread until the next one is due;
  the picture is then up to a pixel behind the game. The ship is never late.
- A faster screen gets pictures between the last frame's places and this one's (`ShowFrameSmoothly` in `port/main.c`).
  The game still makes 60 frames a second, and its speed goes before the number of pictures.
- `QueueSpriteOf` says whose each sprite is, so that it can be followed. All sprites are shown, as in widescreen.
- If a level's picture can't be made of these layers (a sprite behind the ground), the plain one is shown.

## Tall picture (port)
Also only the port's: `MakeTall` cuts the status bar (40 x 144) up and lays the parts under the field, 120 x 188 in all.
The places are the bar's tiles as `DrawStatusBar` in `game/ship.c` puts them. A turned picture is drawn upright to a
texture first (`StartScreen`, `ShowScreen`); touch and mouse go through `ScreenPoint`.

## Bugs of the original, kept in the C
The port can fix the first four (`fixes` in `game/objects.h`); all are off by default.
- **Ship hits.** After something hits the ship, the sound call loses the registers with the ship's left and right edges:
  for the rest of that list the ship is a strip off the left of the screen. In effect the ship takes one hit a frame of
  each kind, and things at the left edge can hit it from afar.
- **Items.** A list's links are tested by comparing their two bytes, so the sixth item's address, `$d6d6`, looks like none.
  Six items at once break the list and can hang the game.
- **Bomb.** An enemy the bomb kills moves to the list of the exploding ones and the bomb's loop goes along: the enemies
  after it are spared that time, and exploding ones can be hit again. If that enemy leaves an item, the blast's top and
  left become the enemy's place.
- **The title's menu.** `DrawMenu` copies the new colors in one frame and the new letters in the next, so at each move a frame
  has the old letters in the new colors.

Not fixed:
- Every effect plays at the same pitch: the pitch goes in a register that the call through `FarCall` overwrites. No caller
  sets a pitch, so what was meant isn't known.
- Boss 7: freeing an eye overwrites the loop's count, so it looks at more parts. Nothing comes of it.

## Hidden
On the title screen, Select three times, B twice, then Start shows the ending.

## In the original, but never used
All of it is in the C, and compared with the original.
- **On the first Game Boy:** a screen that says the game is for the Game Boy Color only (`ColorOnlyScreen`).
- **Levels:** tiles that move, as in the jungle and the forest, that no level has (`RunLevelUpdate`); an odd number of extra tiles;
  the map loading while it stands still (`UpdateMapInPlace`); a way to give a level up, which goes to the ending
  (`RunPlayerFunc`).
- **Pictures:** a fade from white (`FadeFromWhite`); the volcano's heat with a wave that climbs (`HeatHazeSelect`).
- **Songs and effects:** a twelfth song (`SongUnused`, only in the options' song test), three patterns that are in no
  song (`PatternUnused1` to `3`), and 14 of the 32 sound effects.
- **Enemies:** `ENEMY_TRAIL_CARRIER`, `ENEMY_TURN_AND_FIRE_A` and `B`: no level's script has them.
- **Sound:** a music command for the panning, without a number (`PAN`); music on again (`ResumeMusic`), effects off
  (`SilenceEffects`), and the wave channel kept from the music and the effects (`HoldWaveChannel`).
