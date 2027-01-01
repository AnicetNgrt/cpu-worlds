#!/usr/bin/env bash
# Run from the repository with PERI_NEAR_SKY set to the packed worker sky.
# Optional physical fixtures use the original sky that contains both storms.
#   PERI_CIV_PLACES=... PERI_NEAR_SKY=... game/test/cloud-volume.sh \
#       --reference old.near --portside portside-mast-town --ark longlens-ark
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
: "${PERI_NEAR_SKY:?Set PERI_NEAR_SKY to a packed weather volume}"
[[ -r "$PERI_NEAR_SKY" ]] || { echo "Unreadable weather file $PERI_NEAR_SKY" >&2; exit 2; }
reference="$PERI_NEAR_SKY"
portside=''
ark=''
while (( $# )); do
    case "$1" in
        --reference) reference=${2:?Missing reference atmosphere} ;;
        --portside) portside=${2:?Missing Portside camera file} ;;
        --ark) ark=${2:?Missing Ark camera file} ;;
        *) echo "Unknown option $1" >&2; exit 2 ;;
    esac
    shift 2
done
if [[ -n "$ark" ]]; then
    : "${PERI_CIV_PLACES:?Ark requires the worker settlement manifest}"
fi
export OMP_NUM_THREADS=${OMP_NUM_THREADS:-8}
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
base="$root/game/scene"
check() {
    local src=$1
    shift
    echo "Checking $src"
    "${CXX:-g++}" -std=c++20 -march=x86-64-v4 -O3 -ffp-contract=off \
        -fno-math-errno -fno-trapping-math -fwrapv -fopenmp \
        -DPERI_WEATHER -DPERI_NATIVE -DPART_ALL -I"$base" -I"$base/render" \
        -I"$base/kit/civ/history/shared6" -I"$base/kit" -I"$base/kit/extra" \
        "$root/$src.cpp" -o "$out/check"
    "$out/check" "$@"
}
for test in cloud_projection cloud_transforms cloud_prefix cloud_support cloud_room; do
    check "planets/check/$test"
done
check game/test/cloud-motion
check game/test/cloud-paths
export PERI_NEAR_SKY=$reference
if [[ -n "$portside" ]]; then check game/test/cloud-near "$portside" 684; fi
if [[ -n "$ark" ]]; then check game/test/cloud-exit "$ark" 615; fi
