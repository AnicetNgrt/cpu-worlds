#!/bin/bash
# engine/build.sh OUT: builds the program `engine` for the live game, see contracts/release.md. METHOD=triangles (default), voxels, grey, or burn (for tests).
set -eu
mkdir -p "$1"; out=$(cd "$1" && pwd); cd "$(dirname "$0")"; mkdir -p "$out/world"; obj=$(mktemp -d); trap 'rm -r "$obj"' EXIT
case ${METHOD:-triangles} in grey) method=test/grey.cpp ;; burn) method=cluster/burn.cpp ;; triangles) method=triangles/triangles.cpp ;; voxels) method=voxels/draw.cpp ;; *) echo "no method $METHOD" >&2; exit 1 ;; esac
flags="-std=c++20 -O3 -march=x86-64-v4 -mavx512vbmi -mavx512vbmi2 -mavx512vpopcntdq -mtune=znver4 -ffp-contract=off -fno-math-errno -Wall -Wextra -Wno-missing-field-initializers -pthread"
cxx="$(command -v ccache || true) clang++"
for f in cluster/main.cpp cluster/serve.cpp cluster/work.cpp cluster/surface.cpp $method $(ls air/*.cpp | grep -v bench) ${TOOLS:+cluster/meter.cpp cluster/codec.cpp cluster/netcheck.cpp cluster/splitcheck.cpp}; do $cxx $flags -c "$f" -o "$obj/$(basename "$f" .cpp).o" & jobs="${jobs:-} $!"; done
for j in $jobs; do wait "$j"; done
clang++ -pthread $(ls "$obj"/*.o | grep -v -E '/(meter|codec|netcheck|splitcheck)\.o') -o "$out/engine.new"; mv "$out/engine.new" "$out/engine"
if [ -n "${TOOLS:-}" ]; then for t in meter codec netcheck splitcheck; do clang++ -pthread "$obj/$t.o" -o "$out/$t.new"; mv "$out/$t.new" "$out/$t"; done; fi
python3 test/plainblock.py "$out/world" > /dev/null
