#!/bin/sh
# ports/odin/build.sh OUT: builds the program into the folder OUT.
set -eu
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1"
/opt/cpuw/odin/odin build "$here" -out:"$1/engine" -o:speed -microarch:x86-64-v3 -no-bounds-check -vet
