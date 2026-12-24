# Building

## The decomp
Needs Python 3, [RGBDS](https://rgbds.gbdev.io) 0.9 or newer (tested with 0.9.4) and your ROM at `gamefiles/ps11.gbc`.
```
python tools/build.py
```
The assembly is the game's own code and data, so it isn't in the repo: this makes `decomp/ps11.asm` from
your ROM, builds `build/ps11.gbc` from it, and checks that it is the same as the original. If RGBDS isn't in
`PATH`, set `RGBDS_DIR` to its folder.

What the assembly is made from:
- `decomp/symbols.txt`: names of routines and variables
- `decomp/tables.txt`: tables of pointers to code
- `decomp/entries.txt`: code that can't be found by following jumps

## Tools
- `tools/codemap.py`: finds the code; `--trace FILE...` adds what a rig trace shows
- `tools/gen_asm.py`: makes the assembly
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
```
About a minute and a half on four cores. Plays the start of all eight levels, each mini boss and boss, a game over, and
thousands of made-up scenes. Each time the original runs a routine that is
in `game/`, the C runs from the same memory, and what both leave there and write to the hardware must be the same.
It also says how much of the original's code was compared. `rig/check.c` has the details.
