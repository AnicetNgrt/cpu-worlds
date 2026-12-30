#!/bin/sh
# Builds everything the platform needs in a live release: front, standin, web/. See contracts/release.md.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"; out=$(cd "$1" && pwd)
build=${CPUW_BUILD:-$here/build}
cmake -S "$here" -B "$build" -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_COMPILER_LAUNCHER=ccache >/dev/null
cmake --build "$build"
rm -rf "$out/web"
cp --remove-destination "$build/stream/front" "$build/stream/standin" "$out/"
cp -R "$here/web" "$out/web"
cp "$here/../content/places.json" "$out/web/places.json"
