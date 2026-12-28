#!/bin/bash
# package.sh: dist/ as it goes to the root of the SD card. It holds your game: it is for you alone.
. "$(dirname "$0")/env.sh"
say "Package"
S=$DIST/switch; G=$S/gow-nx-sw2; mkdir -p "$G" "$DIST/gow-game"
for n in 1 2; do # the port: built here, or the one that came with the release
    if [ -f "$W/GodOfWar$n.nro" ]; then cp "$W/GodOfWar$n.nro" "$S/"; elif [ -f "$PORT/port/GodOfWar$n.nro" ]; then cp "$PORT/port/GodOfWar$n.nro" "$S/"; else MISSING=1; fi
done
[ "${NO_GAME:-}" ] || cp -ru "$GAME/PCSA00126" "$DIST/gow-game/"
for n in 1 2; do
    mkdir -p "$G/gow$n/data/mods" "$G/gow$n/data/mods-playstation" "$G/gow$n/data/texpack_switch"
    cp "$W/shaders$n.pak" "$G/gow$n/shaders.pak"; cp "$W/gen$n/gow$n.hlevars.txt" "$G/gow$n/hlevars.txt"; cp "$W/game$n.bin" "$G/gow$n/game.bin"
    cp "$W/menu/playstation/gow${n}_psp2_SCEA.psarc.vtpatch" "$G/gow$n/data/mods-playstation/"
    cp "$W/menu/gow${n}_psp2_SCEA.psarc.vtpatch" "$G/gow$n/data/mods/"; cp -r "$W/menu/texpack_switch/gow$n" "$G/gow$n/data/texpack_switch/"
done
cp "$PORT/docs/ON-THE-CONSOLE.txt" "$DIST/README.txt"
du -sh "$DIST" | cut -f1
[ -z "${MISSING:-}" ] || echo "GodOfWar1.nro and GodOfWar2.nro are not here: take them from the project's Releases page and put them in dist/switch."
echo "Copy what is in dist/ to the root of the SD card."
