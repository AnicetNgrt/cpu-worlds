#!/usr/bin/env python3
"""Regrow six Pelagos weather volumes and advect the global cloud forecast."""

import argparse
import os
from pathlib import Path
import subprocess
import tempfile

from pelagos_convection import RESULT as FORECAST
from pelagos_sky import checked


# Name, atlas slot, first horizontal level, vertical cells, cumulative model
# minutes, SHA-256 of the simulation with its 25 photon fields.
VOLUMES = (
    ("gaps", "fair", 8, (48, 84, 132), (48, 59, 65),
     "83d9a6a781cc7fac38ea8899845471f9b746ceff6500c34eebd31f59e6b0c61d"),
    ("shelf", "closed", 8, (48, 72, 92), (31, 43, 48),
     "4c66c275b7e37f47f4957da1f7298c72f721a92564e3ba7cb43ed0fe0aa8d45f"),
    ("curl", "open", 6, (52, 76, 100), (32, 48, 56),
     "9f22bcfb0d495df41cc2fd5a9cea5fb04613b0fe0c8b0ca07dc91f27901f78f5"),
    ("squall", "storm", 7, (72, 100), (42, 53),
     "47a5b37a80afc247fb8c82dd35f5c44a3cac8307c9a0e37a674a5e12cebcd825"),
    ("streak", "ice", 6, (32, 44, 60), (28, 42, 50),
     "65b7218e2fb11aa81e1b6b2d37d10a2eec193b6f18408df794f30365afdcaa93"),
    ("congestus", "towers", 7, (68, 104, 144), (40, 54, 61),
     "c8a6425a64b035c8bca1a0e70578004d84e3346228bb4bc631bc8e8da4dcb3b0"),
)
MAP = "4e1abaa5d2dfe9dec81e9bd6e24a7742275b5d79a9dc55ac7fb82cf87bb6ff0c"
RESULT = "4efaf64640d037eabfcc949c9e58f1e18a4f8ed2d7529055e628fd5f36955313"


def integrate(programs, work, name, level, heights, times, tile, *,
              airmass=False, waves=False, ice_cells=False):
    solver = [programs / "skies_layer"]
    if waves:
        solver.append("--waves")
    elif airmass:
        solver.append("--airmass")
    state = work / name
    subprocess.run([*solver, name, "start", state, "128", str(heights[0]),
                    str(level), str(times[0])], check=True)
    for before, after, height in zip(times, times[1:], heights[1:]):
        subprocess.run([*solver, name, "finer", state, str(before),
                        str(height), str(after - before)], check=True)
        level += 1
        state = work / f"{state.name}-{level}"
    exposure = [programs / "sky_layer"]
    if ice_cells:
        exposure.append("--cells")
    subprocess.run([*exposure, name, state, str(times[-1]), tile, "384"], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("forecast", type=Path, help="result of pelagos_convection.py")
    parser.add_argument("output", type=Path)
    parser.add_argument("--bin", type=Path, default=Path(__file__).resolve().parents[1] / "build")
    parser.add_argument("--tiles", type=Path, help="use previously integrated and verified .sky files")
    args = parser.parse_args()
    programs = args.bin.resolve()
    source = checked(args.forecast, FORECAST)
    pack = programs / "sky_mixing"
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        work = Path(tmp)
        coverage = work / "cells"
        subprocess.run([programs / "organisation", source, coverage, "264", "256"], check=True)
        cells = checked(coverage, MAP).read_bytes()
        for name, slot, level, heights, times, digest in VOLUMES:
            tile = (args.tiles or work) / f"{name}.sky"
            if not args.tiles:
                integrate(programs, work, name, level, heights, times, tile)
            atlas = work / f"{name}.near"
            subprocess.run([pack, source, atlas, slot, checked(tile, digest)], check=True)
            source = atlas
        # The byte and cell counts are checked by both readers before
        # replacing the last section of this temporary atlas.
        result = work / "forecast.near"
        subprocess.run([pack, source, result, "closure"], check=True)
        with result.open("r+b") as output:
            output.seek(-len(cells), os.SEEK_END)
            output.write(cells)
        checked(result, RESULT)
        subprocess.run([programs / "cloud_prefix"], check=True,
                       env=dict(os.environ, PERI_NEAR_SKY=str(result.resolve())))
        os.link(result, args.output)
    print(f"{RESULT}  {args.output}")


if __name__ == "__main__":
    main()
