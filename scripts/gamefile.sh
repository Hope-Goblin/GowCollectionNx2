#!/bin/bash
# gamefile.sh: the game's recompiled code as game1.bin and game2.bin, which the port loads. It is your copy of the game: do not share it.
. "$(dirname "$0")/env.sh"
say "Your game files"
# the Switch 2 toolchain's compiler when it is here, the ordinary ARM one otherwise: this code calls no system
X=$PRE; command -v "${X}gcc" > /dev/null || X=aarch64-linux-gnu-
CC=${X}gcc; command -v "$CC" > /dev/null || CC=aarch64-linux-gnu-gcc-14
export CC GF="-mcpu=cortex-a78c+crypto -fPIE -ffunction-sections -fdata-sections -fno-stack-protector -fno-stack-clash-protection -U_FORTIFY_SOURCE -mbranch-protection=none -mno-outline-atomics -fno-asynchronous-unwind-tables -DARC_STATIC -O2 -w -fwrapv -fno-strict-aliasing -ffp-contract=off -fno-math-errno -fno-trapping-math -I$RT/runtime/arm"
A=$("$CC" --version | head -1)
for n in 1 2; do
    O=$W/code$n; mkdir -p "$O"
    key=$(echo "$A $GF" | cat - "$W/gen$n/.made" "$PORT"/recomp/{game_image.c,game.ld,pack_game.py} "$PORT/src/game_file.h" "$RT"/runtime/arm/*.h | sha256sum)
    [ "$(cat "$O/.made" 2>/dev/null)" = "$key" ] && [ -s "$W/game$n.bin" ] && { echo "gow$n: already done"; continue; }
    [ "$(cat "$O/.at" 2>/dev/null)" = "$key" ] || { rm -f "$O"/*.o; echo "$key" > "$O/.at"; }
    echo "gow$n: compiling (this is the long part)"
    export O; I=$W/gen$n/inc
    for m in gow$n libc libfios2; do
        ls -S "$W/gen$n/$m"/*.c | M=$m xargs -P"$JOBS" -I{} bash -c 'o=$O/${M}_$(basename {} .c).o; [ -s "$o" ] || { "$CC" $GF -I'"$I"' -I'"$W/gen$n/$m"' -c {} -o "$o.new" && mv "$o.new" "$o"; }' || die "gow$n did not compile"
    done
    "$CC" $GF -fno-builtin -DGOW=$n -I"$PORT/src" -c "$PORT/recomp/game_image.c" -o "$O/image.o"
    "${X}ld" -pie -no-dynamic-linker -z norelro -z noexecstack -z max-page-size=4096 --no-warn-rwx-segments --no-undefined --gc-sections -T "$PORT/recomp/game.ld" "$O"/*.o -o "$W/game$n.elf"
    GAME_FILE_H=$PORT/src/game_file.h python3 "$PORT/recomp/pack_game.py" $n "$W/game$n.elf" "$W/game$n.bin"
    echo "$key" > "$O/.made"
done
