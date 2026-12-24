#!/bin/bash
# compile.sh <name.vert|name.frag>: one program of $S/glsl with uam2 into $S/dksh
f=$1; n=${f%.*}; o=$S/dksh/$n.dksh; [ -s "$o" ] && exit 0
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
# "mem" (reads of game memory) is only declared where a program uses it
if [ "$(grep -c 'mem(' "$S/glsl/$f")" = 1 ]; then sed -e '1a #define DK 1' -e '/^uint.mem(/d' "$S/glsl/$f" > "$t/a.glsl"; else sed -e '1a #define DK 1' "$S/glsl/$f" > "$t/a.glsl"; fi
"${UAM2:-uam2}" -s "${f##*.}" -o "$t/a.dksh" "$t/a.glsl" > "$t/log" 2>&1 && mv "$t/a.dksh" "$o" || { echo "FAIL $f"; head -4 "$t/log"; }
exit 0
