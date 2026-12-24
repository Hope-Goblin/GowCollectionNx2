#!/bin/bash
# recompile.sh: the game's ARM programs as C (work/gen1, work/gen2)
. "$(dirname "$0")/env.sh"
say "The game's code as C"
B=$W/build; mkdir -p "$B" "$W/elf"
cmake -S "$RC" -B "$B/vitarecomp" -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build "$B/vitarecomp" --target armrecomp -j"$JOBS" > "$B/armrecomp.log" 2>&1 || { tail -20 "$B/armrecomp.log"; die "armrecomp does not build"; }
A=$RC/tools/armrecomp
gcc -O2 -w -I"$A" "$PORT/recomp/rebase.c" "$A"/{container,extract,inflate,reloc}.c -o "$B/rebase"
# the game and its two libraries share one address space here, so the libraries move out of the game's way
for g in gow1 gow2; do cp "$GAME/elf/$g.elf" "$W/elf/"; done
"$B/rebase" "$GAME/elf/libc.elf" "$W/elf/libc.elf" 0x82000000
"$B/rebase" "$GAME/elf/libfios2.elf" "$W/elf/libfios2.elf" 0x82100000
R=$W/recomp; mkdir -p "$R/ar/include"; cp "$PORT"/recomp/{genmod.py,simd_extra.py,glue_head.h,glue_tail.h,glue_mod.c} "$R/"
cp -r "$RC/include/vitarecomp" "$R/ar/include/"; cp "$(find "$B/vitarecomp" -name armrecomp -type f | head -1)" "$R/armrecomp"
key=$(cat "$R"/*.py "$R"/glue* "$R/armrecomp" "$W"/elf/*.elf | sha256sum)
for n in 1 2; do
    [ "$(cat "$W/gen$n/.made" 2>/dev/null)" = "$key" ] && { echo "gow$n: already done"; continue; }
    rm -rf "$W/gen$n"
    python3 "$R/genmod.py" "$W/src/vita-headers/db/360" "$W/elf" "$W/gen$n" gow$n libc libfios2 > "$W/gen$n.log" || { tail -20 "$W/gen$n.log"; die "gow$n was not recompiled"; }
    head -1 "$W/gen$n.log" | cut -c1-150; echo "$key" > "$W/gen$n/.made"
done
