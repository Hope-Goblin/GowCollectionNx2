#!/bin/bash
# all.sh [step...]: every step in order, or only the named ones
. "$(dirname "$0")/env.sh"
[ $# -gt 0 ] || set -- sources game recompile shaders menu gamefile console package
for s in "$@"; do bash "$PORT/scripts/$s.sh"; done
