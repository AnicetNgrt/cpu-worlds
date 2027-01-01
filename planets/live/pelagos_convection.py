#!/usr/bin/env python3
"""Regrow three Pelagos cloud volumes and replace them in the verified forecast."""

import argparse
import os
from pathlib import Path
import subprocess
import tempfile

from pelagos_fronts import RESULT as FORECAST
from pelagos_sky import checked


# (solver profile, atlas slot, vertical cells, cumulative model minutes,
#  SHA-256 of the .sky containing extinction, rain and 25 photon fields).
DECKS = (
    ("land", "fair", (40, 76, 140), (52, 78, 90), "26d76582e800ea8bce26af47d5957e5e3041d83ba0c4e0f6aebc0ca687eefb48"),
    ("marine", "trade", (40, 64, 96), (42, 62, 74), "cb14a8ef5afd3d27dc0ed30d57c448ba4a9f997dc6995146f9e4fcbb83037057"),
    ("cirrus", "ice", (28, 38, 40), (18, 30, 40), "70c9b4061eed4afd50ad7f8c1e9502d3a1de27c6234e2d7a8ce00b73c499115d"),
)
RESULT = "cd938fb311778ad34cf7082057c2e23a488aa8425e243de9b86604eab7338fe5"


def integrate(executables, work, name, heights, times, tile):
    # All three grids cover the same physical box. Refine both horizontal
    # axes, interpolate the vertical state, then continue integrating.
    folder = work / name
    solver = executables / "skies_layer"
    level0 = 9 if name == "land" else 8
    subprocess.run([solver, name, "start", folder, "128", str(heights[0]), str(level0),
                    str(times[0])], check=True)
    for level, before, after, height in zip((level0 + 1, level0 + 2), times, times[1:], heights[1:]):
        subprocess.run([solver, name, "finer", folder, str(before), str(height),
                        str(after - before)], check=True)
        folder = work / f"{folder.name}-{level}"
    minute = times[-1]
    # Let the projected fine eddies carry heat, vapour and condensate
    # through a further minute of the same moist solver.
    if name == "land":
        subprocess.run([solver, name, "eddy", folder, str(minute)], check=True)
        minute += 1
    subprocess.run([executables / "sky_layer", name, folder, str(minute),
                    tile, "384"], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("forecast", type=Path, help="result of pelagos_fronts.py")
    parser.add_argument("output", type=Path)
    parser.add_argument("--bin", type=Path, default=Path(__file__).resolve().parents[1] / "build")
    parser.add_argument("--tiles", type=Path,
                        help="read verified land.sky, marine.sky and cirrus.sky instead of growing them")
    args = parser.parse_args()
    binaries = args.bin.resolve()
    source = checked(args.forecast, FORECAST)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        work = Path(tmp)
        for name, slot, heights, times, expected in DECKS:
            tile = (args.tiles or work) / f"{name}.sky"
            if not args.tiles:
                integrate(binaries, work, name, heights, times, tile)
            atlas = work / f"{name}.near"
            subprocess.run([binaries / "sky_mixing", source, atlas, slot, checked(tile, expected)],
                           check=True)
            source = atlas
        checked(source, RESULT)
        subprocess.run([binaries / "cloud_prefix"], check=True,
                       env=dict(os.environ, PERI_NEAR_SKY=str(source.resolve())))
        os.link(source, args.output)
    print(f"{RESULT}  {args.output}")


if __name__ == "__main__":
    main()
