#!/bin/sh
# build.sh OUT   the live game's own code with the benchmark's player as its way in
exec python3 "$(dirname "$0")/../../benchmark/build.py" "$1"
