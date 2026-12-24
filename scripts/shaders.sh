#!/bin/bash
# shaders.sh: the game's Vita GPU programs -> GLSL -> Switch 2 GPU code (dist/.../shaders.pak).
. "$(dirname "$0")/env.sh"
say "Shaders"
B=$W/build; mkdir -p "$B"
gcc -O2 -w -I"$RC/src" -I"$RC/include" "$PORT"/shaders/{gxp2glsl,gxp_vt}.c "$RC"/src/{gxp,usse,half_rows,half_rows_avx2}.c -mavx2 -mf16c -lm -o "$B/gxp2glsl"
for n in 1 2; do
    S=$W/shaders$n; mkdir -p "$S"/{gxp,raw,glsl,dksh}; export S

    if [ ! -f "$S/.gxp" ]; then
        python3 "$PORT/tools/elf_gxp.py" "$GAME/elf/gow$n.elf" "$S/gxp" | tail -1; touch "$S/.gxp"
    fi
    "$B/gxp2glsl" "$S/gxp" "$S/raw" | tail -1
    python3 "$PORT/shaders/halfpass.py" "$S/raw" "$S/glsl" | tail -1
    ls "$S/glsl" | grep -E '\.(vert|frag)$' | xargs -P"$JOBS" -n1 bash "$PORT/shaders/compile.sh"
    m=$(( $(ls "$S/raw" | wc -l) - $(ls "$S/dksh" | wc -l) )); [ $m = 0 ] || die "gow$n: $m shaders did not compile"
    python3 "$PORT/shaders/pack.py" "$S/glsl" "$S/dksh" "$W/shaders$n.pak"
done
