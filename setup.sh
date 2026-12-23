#!/bin/sh
# Extract the disc and recompile the game to C. Usage: ./setup.sh <game.iso>
set -eu
[ $# -eq 1 ] || { echo "usage: $0 <game.iso>" >&2; exit 2; }
cd "$(dirname "$0")"
mkdir -p data/disc gen
cmake -S psprecomp -B build/tool -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build/tool --target allegrexrecomp --config Release
tool=$(find build/tool/tools/allegrexrecomp -name 'allegrexrecomp*' -type f -perm -u+x | head -1)
# Copy every file out by sector (bsdtar cannot read PSP discs).
"$tool" ls "$1" | grep -v "^d" | while read -r size lba path; do
    out="data/disc$path"; mkdir -p "$(dirname "$out")"
    dd if="$1" bs=2048 skip="${lba#lba=}" count=$(( (size + 2047) / 2048 )) 2>/dev/null | head -c "$size" > "$out"
done
# The PRX's relocations are segment-relative: lift it to where a PSP loads it.
# Keep BASE in step with src/main.c.
BASE=0x08804000
"$tool" relocate data/disc/PSP_GAME/SYSDIR/BOOT.BIN $BASE data/boot.img
"$tool" emit data/disc/PSP_GAME/SYSDIR/BOOT.BIN gen bomberman --base $BASE
# The file list the Android build unpacks its assets by.
( cd data && find disc boot.img -type f | LC_ALL=C sort > files.txt )
echo "done: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j"
