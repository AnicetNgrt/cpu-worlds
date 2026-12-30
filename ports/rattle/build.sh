#!/bin/sh
# build.sh OUT   the benchmark's player in Rattle
exec python3 "$(dirname "$0")/build.py" "$1"
