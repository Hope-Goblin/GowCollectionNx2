#!/bin/bash
# build.sh <folder with your game> : from your own copy of the game to dist/, ready for the SD card. docs/BUILDING.md says
# what the folder has to hold. Everything runs in a container; run it again and only what changed is made again.
set -euo pipefail
cd "$(dirname "$0")"
GAME=${1:?usage: ./build.sh <folder with your game> (see docs/BUILDING.md)}; shift
GAME=$(cd "$GAME" && pwd); IMG=${IMAGE:-gow-collection-sw2}
docker image inspect "$IMG" > /dev/null 2>&1 || docker build -t "$IMG" docker
exec docker run --rm -v "$PWD":/port -v "$GAME":/game:ro -e JOBS="${JOBS:-}" "$IMG" bash /port/scripts/all.sh "$@"
