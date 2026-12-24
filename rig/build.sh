#!/bin/sh
# Builds the test rig: fetches SameBoy (its core and its own boot ROM), then rig.c.
# Needs clang or gcc, curl, make and RGBDS (rgbasm, rgblink, rgbgfx) in PATH.
set -e
V=1.0.2
cd "$(dirname "$0")/.."
OUT=build/rig
SB=${SAMEBOY_DIR:-$OUT/SameBoy-$V}
mkdir -p $OUT
if [ ! -d "$SB" ]; then
    curl -fsSL https://github.com/LIJI32/SameBoy/archive/refs/tags/v$V.tar.gz | tar xz -C $OUT
fi
[ -f $OUT/cgb_boot.bin ] || {
    make -C "$SB" bootroms CONF=release > $OUT/bootroms.log 2>&1
    cp "$SB/build/bin/BootROMs/cgb_boot.bin" $OUT/
}
SRC=
for f in apu camera cheats cheat_search debugger display gb joypad mbc memory printer random \
    rewind rumble save_state sgb sm83_cpu sm83_disassembler symbol_hash timing workboy; do
    SRC="$SRC $SB/Core/$f.c"
done
${CC:-cc} -O2 -std=gnu11 -DGB_INTERNAL -DGB_VERSION="\"$V\"" -DGB_COPYRIGHT_YEAR='"2025"' \
    -Wno-multichar -I"$SB" -Irig rig/rig.c rig/check.c rig/whole.c port/hw.c game/*.c $SRC -lm -o $OUT/rig
echo "built $OUT/rig"
