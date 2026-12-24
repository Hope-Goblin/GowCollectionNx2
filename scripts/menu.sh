#!/bin/bash
# menu.sh: the port's lines in the game's own Options menu, and the Switch's button pictures in its font
. "$(dirname "$0")/env.sh"
say "Menu and button pictures"
mkdir -p "$W/menu"
for n in 1 2; do
    p=gow${n}_psp2_SCEA.psarc
    [ -s "$W/menu/$p.vtpatch" ] || (cd "$W/menu" && python3 "$MENU/tools/gow_menu_mod.py" "$GAME/PCSA00126/exec/$p" "$W/menu/$p.vtpatch" | tail -1)
    [ -s "$W/menu/texpack_switch/gow$n/font_switch.png" ] || python3 "$PORT/tools/switch_icons.py" "$MENU/tools" gow$n "$GAME/PCSA00126/exec/$p" "$W/menu"
done
