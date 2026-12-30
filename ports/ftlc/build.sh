#!/bin/sh
# ports/ftlc/build.sh OUT: builds the C++ source with FTLC into the folder OUT.
set -eu
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1"; out=$(cd "$1" && pwd); t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
build() { /opt/cpuw/ftlc/ftlc -std=c++20 -O3 -ffp-contract=fast -fno-math-errno -I"$here/../../contracts" -c "$here/../cpp/warmup.cpp" "$@"; }
build -march=x86-64-v3 -DLANES=8 -o "$t/8.o" & build -march=x86-64-v4 -DLANES=16 -o "$t/16.o" & build -march=x86-64-v3 -o "$t/main.o" & wait
/opt/cpuw/ftlc/ftlc "$t"/*.o -pthread -o "$out/engine"
