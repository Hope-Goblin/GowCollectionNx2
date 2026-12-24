#!/bin/bash
# make.sh: draws the start screens' pictures and the icons again (scene.c; needs gcc, Python with OpenCV and Pillow). ~8 minutes.
set -e; cd "$(dirname "$0")"; T=$(mktemp -d)
gcc -O3 -march=native -ffast-math -fopenmp scene.c -lm -o $T/scene
for g in 1 2; do for s in 0 1; do $T/scene $g $s 1920 1080 ${S:-3} $T/$g$s.ppm; done; done
python3 finish.py $T
