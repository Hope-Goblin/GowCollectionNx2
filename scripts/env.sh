# shared by every step; the repository is at /port and the game, read only, at /game
set -euo pipefail
export PORT=${PORT:-/port} GAME=${GAME:-/game} DEVKITPRO=${DEVKITPRO:-/opt/devkitpro} DRAKO3D=${DRAKO3D:-/opt/drako3d} UAM2=${UAM2:-uam2}
export W=${WORK:-$PORT/work} DIST=${DIST:-$PORT/dist} JOBS=${JOBS:-$(nproc)}
export RT=$W/src/vitart RC=$W/src/vitarecomp MENU=$W/src/menu
export PRE=$DEVKITPRO/devkitA64/bin/aarch64-none-elf-
export VERSION=$(cat "$PORT/VERSION")
say() { printf '\n== %s\n' "$*"; }
die() { printf 'STOPPED: %s\n' "$*" >&2; exit 1; }
