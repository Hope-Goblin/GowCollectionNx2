#!/bin/bash
# package.sh: dist/ as it goes to the root of the SD card. It holds your game: it is for you alone.
. "$(dirname "$0")/env.sh"
say "Package"
S=$DIST/switch; G=$S/gow-nx-sw2; mkdir -p "$G/game"
cp "$W"/GodOfWar{1,2}.nro "$S/"
[ "${NO_GAME:-}" ] || cp -ru "$GAME/PCSA00126" "$G/game/"
for n in 1 2; do
    mkdir -p "$G/gow$n/data/mods" "$G/gow$n/data/texpack_switch"
    cp "$W/shaders$n.pak" "$G/gow$n/shaders.pak"; cp "$W/gen$n/gow$n.hlevars.txt" "$G/gow$n/hlevars.txt"
    cp "$W/menu/gow${n}_psp2_SCEA.psarc.vtpatch" "$G/gow$n/data/mods/"; cp -r "$W/menu/texpack_switch/gow$n" "$G/gow$n/data/texpack_switch/"
done
cp "$PORT/docs/ON-THE-CONSOLE.txt" "$DIST/README.txt"
du -sh "$DIST" | cut -f1; echo "Copy what is in dist/ to the root of the SD card."
