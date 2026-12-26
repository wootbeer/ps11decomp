# Plan

## 1. Byte-exact decomp (done)
- [x] Assembly made from the ROM, that builds back to it (`tools/build.py`)
- [x] Code and data told apart; code nothing uses is marked
- [x] The test rig: the original, scripted, with traces and pictures (`rig/`)

The game was written in assembly, so this is the full byte match: there is no C that a compiler would turn
into the same bytes. It stays as it is in `decomp/`, for history. The C and the port go in folders of their own.

- [x] Tag `byte-match-final` on commit `01d8b71`, the last one before the modern features

## 2. Names
- [x] The manual's names for weapons, items and levels
- [x] Main loop, player, objects, level scripts, bosses, screens
- [x] The last 6 routines; the data: sprites, maps, songs, palettes (`game/rom.h` has them for the C)
- [x] The 729 jump targets inside routines: local labels named after what jumps to them (`.loop`, `.next`, `.done`)
- [x] The rest of the variables: arrays with their size, and the bosses' own, which share the same bytes
- [x] The numbers in the code: buttons, sounds, sprites, items, an object's fields, hardware registers, and addresses kept
  a byte at a time (`tools/names.py`)
- [x] The data in words (`tools/data.py`): songs note by note, sound effects, level scripts, weapons, enemies, sprites,
  colors, the header, and the game's texts in its own letters

These came after the tag: it has the same bytes, with fewer names. The game's manual and texts name no enemy and no
boss, so those are named after what they do. What is left as numbers is really numbers (sizes, places, times) or pictures.

## 3. The game as C
Each routine runs beside the original from the same states, and all of memory is compared (`tools/compare.py`).
- [x] Objects: enemies, shots, items, explosions, collisions
- [x] The ship, weapons, bombs, the status bar
- [x] Levels: the scripts, the map, mini bosses, the main loop
- [x] The eight bosses
- [x] Title, menus, story, warp and continue screens, credits
- [x] Sound: music and effects
- [x] The effects that change by screen line: the volcano's heat, the warp, the mission number (interrupts in the original)
- [x] The whole game on the C, frame by frame the same as the original (`rig whole`)
- [x] All of the original's code is C and was compared, also what the game never uses. `tools/coverage.py` lists the
  few instructions that can't run

## 4. The port
SDL3, CMake; Windows, Linux, Steam Deck, Android. The original's look and play by default.
- [x] Video, sound, input (`port/`)
- [x] Finding the ROM: folders, a file dialog or drag and drop on the desktop; on Android a picker of its own
- [x] Touch controls
- [x] Builds on GitHub Actions
- [x] Tried on Windows and an Android phone
- [ ] Tried on a Steam Deck, and on screens faster than 60 Hz
- [x] Releases are built and published from a version tag ([RELEASING.md](RELEASING.md))
- [x] The Android signing key
- [ ] The first release

## 5. Modern features (off by default, but for the pause)
- [x] A menu over the game, for keyboard, gamepad, mouse and touch; settings are kept
- [x] Saved games, rewind, fast-forward (`tools/states.py` checks that they are exact)
- [x] Buttons of the player's choice, rapid fire, rumble
- [x] Screen filters, the LCD's colors, sizes that aren't whole
- [x] All sprites, more than the hardware's 40, without the flicker
- [x] Level select, endless ships, armor and bombs, best score
- [x] Fixes of the original's bugs, a switch for each (`rig/fixes.c` tests them)
- [x] Widescreen in levels: 48 more pixels on each side, with the objects that the original hides there
- [x] The title and the first logo go on at the sides in widescreen; the other screens are black there anyway
- [x] A tall picture for upright screens, with the status bar under the field, and turned pictures (tate)
- [x] A pause when the player goes to another window or app, or the gamepad goes away
- [x] Quick save and load, volumes for music and effects, the window's size kept
- [x] Touch buttons: size, look, side, height; the phone vibrates
- [x] Mouse control, smooth motion, tone, bass and treble, a log to share
