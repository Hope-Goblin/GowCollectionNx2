#!/bin/bash
# preview.sh <1|2> <0|1|2> <folder>: builds and runs preview.cpp
set -e; H=$(cd "$(dirname "$0")" && pwd); S=${STB:-$H/../../rt/third_party/stb}; mkdir -p "$3"; T=$(mktemp -d)
python3 "$H/embed.py" $1 $T/d.S
g++ -std=gnu++20 -O2 -Wall -Wno-unused-function -I"$H" -I"$S" "$H"/{ui,launcher,preview}.cpp $T/d.S -o $T/p
$T/p $1 $2 "$3"
