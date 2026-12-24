#!/bin/bash
# make-game-files.sh <folder with your game>: makes the files the port needs from your own copy of the game (README.md, Tutorial)
set -euo pipefail
cd "$(dirname "$0")"
GAME=${1:?usage: ./make-game-files.sh <folder with your game> (see README.md)}
GAME=$(cd "$GAME" && pwd); IMG=${IMAGE:-gow-game-files}
command -v docker > /dev/null || { echo "Docker is not installed: https://docs.docker.com/get-docker/"; exit 1; }
docker image inspect "$IMG" > /dev/null 2>&1 || { echo "Preparing the tools. This happens once and takes a while."; docker build --target maker -t "$IMG" docker; }
mkdir -p dist
exec docker run --rm -v "$PWD":/port -v "$GAME":/game:ro -v gow-game-files-work:/port/work -e JOBS="${JOBS:-}" "$IMG" bash /port/scripts/all.sh sources game recompile shaders menu gamefile package
