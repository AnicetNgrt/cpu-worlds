#!/bin/sh
# The whole Odin player: ports/odin/build.sh OUT makes OUT/player and OUT/worker.json
exec python3 "$(dirname "$0")/build.py" "$@"
