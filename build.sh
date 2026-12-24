#!/bin/bash
# build.sh <folder with your game> [step...]: everything from source, the port's programs included. docs/BUILDING.md has the
# details. To play, make-game-files is enough. Run it again and only what changed is made again.
set -euo pipefail
cd "$(dirname "$0")"
GAME=${1:?usage: ./build.sh <folder with your game> (see docs/BUILDING.md)}; shift
GAME=$(cd "$GAME" && pwd); IMG=${IMAGE:-gow-collection-sw2}
docker image inspect "$IMG" > /dev/null 2>&1 || docker build --target full -t "$IMG" docker
exec docker run --rm -v "$PWD":/port -v "$GAME":/game:ro -e JOBS="${JOBS:-}" "$IMG" bash /port/scripts/all.sh "$@"
