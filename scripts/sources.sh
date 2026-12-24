#!/bin/bash
# sources.sh: the projects this port stands on, at the exact revisions it was made with, plus this port's changes
. "$(dirname "$0")/env.sh"
say "Sources"
get() { # folder, repository, revision, patch
    local d=$1 url=$2 rev=$3 p="${4:+$PORT/patches/$4}" want; set -- "$1" "$2" "$3" "${4:-}"
    want="$rev $(cat ${p:+"$p"} < /dev/null | sha256sum)"
    [ "$(cat "$d/.at" 2>/dev/null)" = "$want" ] && return 0
    rm -rf "$d"; mkdir -p "$d"; git -C "$d" init -q
    git -C "$d" fetch -q --depth 1 "$url" "$rev" || die "$url is not reachable (or no longer has $rev)"
    git -C "$d" checkout -q FETCH_HEAD
    [ -z "$p" ] || git -C "$d" apply --whitespace=nowarn "$p" || die "$4 does not apply"
    echo "$want" > "$d/.at"; echo "$(basename "$d") at ${rev:0:10}${4:+ with $4}"
}
get "$RT" https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT 301e251cb6c5bf17d2bc64b304e90c7a90e39e12 vitart.patch
get "$RC" https://github.com/soyjxck/vitarecomp 5a095d7f429b1e51ffca3af438b18ad1502f07fb vitarecomp.patch
get "$MENU" https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION 75e7d945a67f9793b3dd259a96f7965fa13fffaa menu.patch
get "$W/src/vita-headers" https://github.com/vitasdk/vita-headers c00157c2abd6dfa05c126e7f2f4efb29e8431ba6 # the names of the system's calls

# the checks every program goes through before it may run on a console (blur-nx's, GPL-3.0: tools of the build, not part of it)
C=$W/src/checks; mkdir -p "$C/tools"
while read -r sum f; do
    echo "$sum  $C/$f" | sha256sum -c --status 2>/dev/null && continue
    curl -sSfL "https://raw.githubusercontent.com/brendongl/blur-nx/b0edbfa70eb6794c2a5410b4f39bbc3574621aa3/switch2/$f" -o "$C/$f" || die "$f is not reachable"
    echo "$sum  $C/$f" | sha256sum -c --status || die "$f is not the expected one"
done < "$PORT/tools/checks.sha256"
chmod +x "$C"/*.sh
