#!/usr/bin/env python3
"""Regrow the upper ice volume and retain the current lower weather and forecast."""

import argparse
import os
from pathlib import Path
import subprocess
import tempfile

from pelagos_airmass import RESULT as AIRMASS, check_forecast
from pelagos_marine import integrate
from pelagos_sky import checked

STREAK = "f6b3eaa29a2dff230bd315bc3c1b65654fc988341ad8fe922e5f6a77d1a99ee2"
RESULT = "91977758f97502adebd5a78d206226567aa3976c406759a30857618d6b9ffc1e"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("forecast", type=Path, help="result of pelagos_airmass.py")
    parser.add_argument("output", type=Path)
    parser.add_argument("--bin", type=Path, default=Path(__file__).resolve().parents[1] / "build")
    parser.add_argument("--tiles", type=Path, help="use a previously integrated streak.sky")
    args = parser.parse_args()
    programs = args.bin.resolve()
    source = checked(args.forecast, AIRMASS)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        work = Path(tmp)
        tile = (args.tiles or work) / "streak.sky"
        if not args.tiles:
            integrate(programs, work, "streak", 6, (32, 44, 60, 60), (28, 42, 50, 53),
                      tile, waves=True, ice_cells=True)
        result = work / "ice.near"
        subprocess.run([programs / "sky_mixing", source, result, "ice", checked(tile, STREAK)], check=True)
        check_forecast(result)
        checked(result, RESULT)
        subprocess.run([programs / "cloud_prefix"], check=True,
                       env=dict(os.environ, PERI_NEAR_SKY=str(result.resolve())))
        os.link(result, args.output)
    print(f"{RESULT}  {args.output}")


if __name__ == "__main__":
    main()
