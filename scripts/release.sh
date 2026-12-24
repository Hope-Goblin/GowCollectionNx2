#!/bin/bash
# release.sh: dist-release/, what goes on the Releases page: the port with the game-file maker, and the update alone. Refuses
# if anything of the game would be in it. Run it after a full build: ./build.sh your-game release
. "$(dirname "$0")/env.sh"
say "Release"
bash "$PORT/tools/clean_check.sh"
gcc -O2 "$PORT/tools/leftovers.c" -o "$W/leftovers"
for n in 1 2; do
    echo "GodOfWar$n.nro against the game:"
    "${PRE}objcopy" -O binary "$W/gow$n.strip.elf" "$W/gow$n.flat"
    "$W/leftovers" "$W/gow$n.flat" "$GAME"/elf/{gow$n,libc,libfios2}.elf || die "GodOfWar$n.nro holds something of the game: not a release"
done
R=$PORT/dist-release; rm -rf "$R"; T=$(mktemp -d); N=GowCollectionNx2-$VERSION; mkdir -p "$R" "$T/$N" "$T/update/switch"
(cd "$PORT" && find . -type f -not -path './.git/*' -not -path './work/*' -not -path './dist*/*' -not -path './game/*' -not -path './port/*' -print0 | tar cf - --null -T -) | tar xf - -C "$T/$N"
mkdir "$T/$N/port"; cp "$W"/GodOfWar{1,2}.nro "$T/$N/port/"; cp "$W"/GodOfWar{1,2}.nro "$T/update/switch/"
mkdir -p "$T/update/switch/gow-nx-sw2"; cp "$PORT/LICENSE" "$PORT/THIRD_PARTY_NOTICES.md" "$T/update/switch/gow-nx-sw2/"
python3 - "$T" "$N" "$R" <<'P'
import os,sys,zipfile
t,n,r=sys.argv[1:]
def pack(base,sub,out):
    with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for d,_,fs in sorted(os.walk(os.path.join(base,sub) if sub else base)):
            for f in sorted(fs): p=os.path.join(d,f); z.write(p,os.path.relpath(p,base))
pack(t,n,f'{r}/{n}.zip'); pack(t+'/update','',f'{r}/{n}-update.zip')
P
(cd "$R" && sha256sum *.zip | tee SHA256SUMS.txt)
