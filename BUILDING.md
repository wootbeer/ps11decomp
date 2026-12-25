# Building

## The port
Needs CMake 3.16 or newer and a C compiler: Visual Studio, GCC, Clang or MinGW-w64. SDL3 is downloaded and built in if it
isn't installed.
```
cmake -S . -B build/port
```
```
cmake --build build/port --config Release
```
On Linux, SDL3 also needs the headers for X11 or Wayland and for sound; its
[README](https://github.com/libsdl-org/SDL/blob/main/docs/README-linux.md) lists the packages. `-DPS11_STATIC_SDL3=ON`
builds SDL3 in even if there is one.

Android: open `android/` in Android Studio, or, with the SDK, NDK 26.3.11579264 and CMake 3.22.1:
```
cd android && ./gradlew assembleRelease
```

GitHub Actions builds all of them on each push (`.github/workflows/build.yml`).

`--test-frames N`, `--test-settings` (use the player's), `--test-level 1-8` (start there), `--test-state FRAME`, `--test-rewind FRAMES`, `--test-keys FILE` (one byte a frame, the bits of `KEY_*`), `--test-pictures PREFIX` and `--test-sound FILE`
run the program without waiting and save what it shows and plays.

## The decomp
Needs Python 3, [RGBDS](https://rgbds.gbdev.io) 0.9 or newer (tested with 0.9.4) and your ROM at `gamefiles/ps11.gbc`.
```
python tools/build.py
```
The assembly is the game's own code and data, so it isn't in the repo: this makes `decomp/ps11.asm` from
your ROM, builds `build/ps11.gbc` from it, and checks that it is the same as the original. If RGBDS isn't in
`PATH`, set `RGBDS_DIR` to its folder.

What the assembly is made from:
- `decomp/symbols.txt`: names of routines and variables. `BANK:ADDRESS NAME` or `ADDRESS NAME[SIZE]`; a variable with a bank
  has that name only in the bank's code. Labels inside routines get their names from `tools/gen_asm.py`
- `decomp/tables.txt`: tables of pointers to code
- `decomp/entries.txt`: code that can't be found by following jumps
- `decomp/constants.inc`: names of numbers: buttons, sounds, songs, enemies, sprites, an object's fields, notes
- `decomp/macros.inc`: how songs, sound effects, level scripts, weapons, sprites and texts are written
- `decomp/charmap.inc`: the letters of each screen, by their tiles

## Tools
- `tools/codemap.py`: finds the code; `--trace FILE...` adds what a rig trace shows
- `tools/gen_asm.py`: makes the assembly, with `tools/names.py`, which finds what the numbers in the code are, and
  `tools/data.py`, which writes the data in words
- `tools/levels.py`: what is in each level; `--script N` prints a level's script

## Test rig
Runs the original in [SameBoy](https://sameboy.github.io)'s core. Needs a C compiler, curl, make and RGBDS in `PATH`;
Linux or WSL. The first build downloads SameBoy.
```
rig/build.sh
```
```
build/rig/rig play gamefiles/ps11.gbc build/rig/cgb_boot.bin rig/scripts/start.txt -s build/shot
```
`rig/rig.c` says how scripts are written.

## Checking the C
```
python3 tools/compare.py
python3 tools/states.py     # the port's saved games and rewind
```
The fixes of the original's bugs have a test of their own, which needs no ROM:
```
cc -std=gnu11 -o build/fixes rig/fixes.c game/*.c -lm && build/fixes
```
`compare.py` takes about three minutes on four cores; add `20000 routines` or `1 whole` for one of the two halves. Only both together reach all of the code.

**Routines.** Plays the start of all eight levels, each mini boss and boss, a game over, the menus and
thousands of made-up scenes. Each time the original runs a routine that is
in `game/`, the C runs from the same memory, and what both leave there and write to the hardware must be the same.
It also says how much of the original's code was compared. `rig/check.c` has the details.

**The whole game.** Plays the same with the complete C game beside the original. The C gets only the buttons, and
after each frame all of memory must be the same. The picture and the sound come from `port/hw.c`, the port's own: the
pictures are counted where they differ, with `PS11_DIFFS=1` saved too, and `PS11_SOUND=NAME` saves both sounds.
