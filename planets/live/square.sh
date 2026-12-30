#!/bin/sh
# A square of new land for the live game: rivers and slopes work on what stands there now. Run on a VM with the game's data and settings (PERI_...), 16 cores, 12 GB.
# square.sh NAME LATITUDE LONGITUDE CELLS CELL_M OLD_SQUARES OUT_FOLDER     CELLS: a power of two times 256. OLD_SQUARES: the PERI_RANGES file the new one is added to
set -eu
here=$(cd "$(dirname "$0")/../build" && pwd); name=$1 at="$2 $3" n=$4 cell=$5 old=$(realpath "$6") out=$(realpath "$7")
"$here/squares" empty $at "$n" "$cell" "$old" "$out/$name.zero"                                       # inside a square the game leaves its gullies, steps and sand out:
PERI_RANGES="$out/$name.zero" "$here/heights" $at "$n" "$cell" "$out/$name.was"                        # so the old land is measured with an empty one
"$here/heights" lakes $at 256 $((n * cell / 256)) "$out/$name.lakes"
"$here/squares" grow $at "$n" "$cell" "$out/$name.was" "$old" "$out/$name.bin" "$out/$name.lakes"
rm "$out/$name.zero" "$out/$name.was" "$out/$name.lakes"; sha256sum "$out/$name.bin"
