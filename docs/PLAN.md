# Plan

## 1. Byte-exact decomp (done)
- [x] Assembly made from the ROM, that builds back to it (`tools/build.py`)
- [x] Code and data told apart; code nothing uses is marked
- [x] The test rig: the original, scripted, with traces and pictures (`rig/`)

The game was written in assembly, so this is the full byte match: there is no C that a compiler would turn
into the same bytes. It stays as it is in `decomp/`, for history. The C and the port go in folders of their own.

- [ ] Tag `byte-match-final`, before the first modern feature goes in

## 2. Names
- [x] The manual's names for weapons, items and levels
- [x] Main loop, player, objects, level scripts, bosses, screens
- [ ] The 6 routines and the jump targets that are still numbers
- [ ] The data: sprites, maps, songs, palettes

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

## 4. The port
SDL3, CMake; Windows, Linux, Steam Deck, Android. The original's look and play by default.
- [x] Video, sound, input (`port/`)
- [x] Finding the ROM: folders, a file dialog or drag and drop on the desktop; on Android the Descore picker, as in odelldecomp
- [x] Touch controls
- [x] Builds on GitHub Actions
- [ ] Tried on real machines: Windows, a Steam Deck, Android phones
- [ ] Releases: a signing key for Android, version tags

## 5. Modern features (all off by default)
- [ ] Remapping, save states, rewind, fast-forward, screen filters
- [ ] Widescreen: the map is only 128 pixels wide, so the sides need the status bar, art or an upright view that shows
      more of the way ahead
- [ ] More sprites than the hardware's 40, without the flicker
- [ ] Level select, difficulty options, high scores
