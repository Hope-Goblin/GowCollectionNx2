#!/bin/bash
# clean_check.sh: is there anything of the game, a key or a built program in what would be published? Run it before every push.
cd "$(dirname "$0")/.."; bad=0
if git rev-parse --git-dir > /dev/null 2>&1; then list() { git ls-files -co --exclude-standard; }; else list() { find . -type f -not -path './work/*' -not -path './dist*/*' -not -path './port/*' -not -path './game/*' | sed 's|^\./||'; }; fi
flag() { echo "NOT CLEAN: $1: $2"; bad=1; }
while IFS= read -r f; do
    case $f in
        *.pkg|*.psarc|*.self|*.elf|*.suprx|*.skprx|*.sprx|*.bk2|*.wad*|*.rif|*work.bin|*.gxp|*.dksh|*.spv|*.pak|*.vtpatch|*.nro|*.nso|*.nsp|*.rgba|*.at9) flag "$f" "a kind of file that comes from the game or the build" ;;
    esac
    case $(head -c 8 "$f" | od -An -tx1 | tr -d ' \n') in
        7f454c46*|7f504b47*|53434500*|50534152*|47585000*|4b423266*|444b5348*|04224d18*) flag "$f" "the contents of a game file or a program" ;;
    esac
    [ "$(stat -c %s "$f")" -lt 1500000 ] || flag "$f" "larger than anything here should be"
    case $f in src/ui/art/*.jpg|src/ui/fonts/*.ttf|docs/*.jpg|tools/clean_check.sh) ;; *)
        LC_ALL=C grep -qP '[^\x09\x0a\x0d\x20-\xff]' "$f" && flag "$f" "binary data in a text file"
        grep -qE 'vita_func_[0-9A-F]{8}' "$f" && flag "$f" "recompiled game code"
        grep -qiE '\b(klicensee|rif_key|metadata_key)\b *[=:] *["{]' "$f" && flag "$f" "a key" ;;
    esac
done < <(list)
[ $bad = 0 ] && echo "clean: $(list | wc -l) files, nothing of the game, no keys, no built programs"
exit $bad
