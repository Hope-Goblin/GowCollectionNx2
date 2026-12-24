#!/bin/bash
# console.sh: the two programs for the console, with the safety checks before each NRO is written
. "$(dirname "$0")/env.sh"
say "The programs for the console"
export ARCH="-mcpu=cortex-a78c+crypto -mtp=soft -ftls-model=local-exec -fPIE -ffunction-sections -fdata-sections -D__SWITCH__ -D__SWITCH2__"
# the renderer's own shaders
D=$W/dksl; mkdir -p "$D"
{ echo '#pragma once'
  for f in blit.vert blit.frag fxaa.frag post.frag scale.frag; do
      "$UAM2" -s "${f#*.}" -o "$D/$f.dksh" "$PORT/src/dksl/$f" || die "$f does not compile"
      echo "alignas(256) static const unsigned char k_$(echo "$f" | sed 's/\.vert/_vs/;s/\.frag/_fs/')[] = {"; python3 -c "print(*open('$D/$f.dksh','rb').read(), sep=',')"; echo '};'
  done; echo 'static const unsigned char k_easu_fs[1] = {0};'; } > "$D/new.h"
cmp -s "$D/new.h" "$D/dk_shaders.h" || cp "$D/new.h" "$D/dk_shaders.h"
sed "s|%:getenv(DEVKITPRO /libounce/switch.ld)|$DEVKITPRO/libounce/switch.ld|" "$DEVKITPRO/libounce/switch.specs" > "$W/switch.specs"
one() { # compiler, source, object, flags...: only when something is newer
    local cc=$1 s=$2 o=$3; shift 3
    if [ -f "$o" ] && [ -f "$o.d" ] && ! sed 's/^[^:]*://;s/\\$//' "$o.d" | tr ' ' '\n' | grep -v '^$' | while read -r h; do [ "$h" -nt "$o" ] || [ ! -e "$h" ] && echo x; done | grep -q x; then return 0; fi
    "$cc" "$@" -MMD -MF "$o.d" -c "$s" -o "$o" 2> "$o.err" || { rm -f "$o"; echo "FAIL $s"; grep -m8 -E 'error|undefined' "$o.err"; return 1; }
}
export -f one
for n in 1 2; do
    O=$W/obj$n; mkdir -p "$O"/{rt,gow$n,libc,libfios2}; export O n
    # the recompiled game
    export GF="$ARCH -DARC_STATIC -O2 -w -fwrapv -fno-strict-aliasing -ffp-contract=off -fno-math-errno -fno-trapping-math -I$RT/runtime/arm -I$W/gen$n/inc"
    for m in gow$n libc libfios2; do ls -S "$W/gen$n/$m"/*.c | xargs -P"$JOBS" -I{} bash -c 'one ${PRE}gcc {} $O/'$m'/$(basename {} .c).o $GF -I'"$W/gen$n/$m"; done
    # the runtime, the renderer and the console's side
    export IN="-I$RT/runtime/arm -I$RT/runtime/vitart -I$RT/third_party/libatrac9/src -I$RT/third_party/stb -I$RT/third_party/font8x8 -I$PORT/src -I$PORT/src/third_party -I$PORT/src/compat -I$D -isystem $DRAKO3D/include -isystem $DEVKITPRO/libounce/include"
    ls "$RT"/third_party/libatrac9/src/*.c | xargs -P"$JOBS" -I{} bash -c 'one ${PRE}gcc {} $O/rt/at9_$(basename {} .c).o $ARCH -O2 -w $IN'
    { ls "$RT"/runtime/vitart/*.cpp "$RT"/games/gow/*.cpp | grep -vE 'd3d11|gxm_vk|gxm_window|host_input.cpp|host_audio.cpp|trophy_banner|video_hd'; ls "$PORT"/src/*.cpp "$PORT"/src/ui/{ui,launcher,launcher_nx}.cpp; } \
        | xargs -P"$JOBS" -I{} bash -c 'one ${PRE}g++ {} $O/rt/$(basename {} .cpp).o $ARCH -std=gnu++20 -O2 -w -DNX -D_GNU_SOURCE -DGOW=$n -DVERSION=\"$VERSION\" -D__ANDROID__ -include $RT/runtime/vitart/plat.h -include $PORT/src/nx_compat.h $IN'
    python3 "$PORT/src/ui/embed.py" $n "$O/ui_data.S"; "${PRE}gcc" $ARCH -c "$O/ui_data.S" -o "$O/rt/ui_data.o"
    E=$W/gow$n.elf
    "${PRE}g++" -specs="$W/switch.specs" -mcpu=cortex-a78c+crypto -mtp=soft -ftls-model=local-exec -fPIE -Wl,--gc-sections -Wl,--no-relax -Wl,--wrap=svcUnmapTransferMemory -Wl,-Map,"$W/gow$n.map" \
        -L"$DEVKITPRO/libounce/lib" "$O"/{rt,gow$n,libc,libfios2}/*.o "$DRAKO3D/lib/libdrako3d.a" -lnx -lm -o "$E"
    bash "$W/src/checks/check-elf.sh" "$E"; bash "$W/src/checks/svc-audit.sh" "$E"
    tool() { command -v "$1" || find "$DEVKITPRO/tools" -name "$1" | head -1; }
    "$(tool nacptool)" --create "God of War $([ $n = 2 ] && echo II || echo I)" "Hope Goblin" "$VERSION" "$W/gow$n.nacp"
    "${PRE}strip" -o "$W/gow$n.strip.elf" "$E"
    "$(tool elf2nro)" "$W/gow$n.strip.elf" "$W/GodOfWar$n.nro" --nacp="$W/gow$n.nacp" --icon="$PORT/src/ui/art/icon$n.jpg"
done
ls -l "$W"/*.nro | awk '{print $5, $9}'
