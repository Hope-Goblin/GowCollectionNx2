#!/bin/bash
# menu.sh: the port's lines in the game's own Options menu, and the Switch's button pictures
. "$(dirname "$0")/env.sh"
say "Menu and button pictures"
mkdir -p "$W/menu"
key=$(cat "$MENU/.at" "$PORT/tools/switch_icons.py" | sha256sum) # made again when what makes it changes
[ "$(cat "$W/menu/.made" 2>/dev/null)" = "$key" ] || rm -rf "$W"/menu/*
for n in 1 2; do
    p=gow${n}_psp2_SCEA.psarc
    [ -s "$W/menu/$p.vtpatch" ] || (cd "$W/menu" && python3 "$MENU/tools/gow_menu_mod.py" "$GAME/PCSA00126/exec/$p" "$W/menu/$p.vtpatch" | tail -1)
    # the same menu with the game's own PlayStation pictures, for who prefers them
    [ -s "$W/menu/playstation/$p.vtpatch" ] || (mkdir -p "$W/menu/playstation" && cd "$W/menu" && python3 "$MENU/tools/gow_menu_mod.py" "$GAME/PCSA00126/exec/$p" "$W/menu/playstation/$p.vtpatch" --playstation | tail -1)
    [ -s "$W/menu/texpack_switch/gow$n/font_switch.png" ] || python3 "$PORT/tools/switch_icons.py" "$MENU/tools" gow$n "$GAME/PCSA00126/exec/$p" "$W/menu"
done
echo "$key" > "$W/menu/.made"
