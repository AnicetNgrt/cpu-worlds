#!/bin/sh
# The whole Blood player: ports/blood/build.sh OUT makes OUT/player and OUT/worker.json
exec python3 "$(dirname "$0")/build.py" "$@"
