#!/usr/bin/env python3
"""Regrow the mixed layer, storms and falling ice in the Pelagos forecast."""

import argparse
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import tempfile

from pelagos_marine import MAP, RESULT as MARINE, integrate
from pelagos_sky import checked


# Name, atlas slot, initial level, vertical cells, cumulative model minutes
# and SHA-256 of the simulation with its 25 photon fields.
VOLUMES = (
    ("squall", "storm", 7, (72, 100), (42, 53),
     "bb1c1825ef58bbce4e100fd65faafa08430407fd1fcf1dee558cdaf2e88fe1d5"),
    ("gaps", "fair", 7, (48, 84, 132, 132), (48, 59, 65, 70),
     "735b6f14613f32c289e74163d0e4304b837297dd1339b993aa5dacff2bd1b935"),
    ("streak", "ice", 6, (32, 44, 60), (28, 42, 50),
     "219f428616f03b5f41e78e3e8bf27549a0780345cfaf6a82ddfdfc3f82eb4e27"),
)
RESULT = "bfea61144214f033a0ee4e20437f22c8e3c184914357f1815d774fda8c7e0513"


def check_forecast(atlas):
    with atlas.open("rb") as f:
        _, _, _, offset, size, _ = struct.unpack("<8siiqqd", f.read(40))
        f.seek(offset)
        cells = f.read()
    if len(cells) != size - offset or hashlib.sha256(cells).hexdigest() != MAP:
        raise SystemExit("Weather forecast changed while packing the new cloud states")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("forecast", type=Path, help="result of pelagos_marine.py")
    parser.add_argument("output", type=Path)
    parser.add_argument("--bin", type=Path, default=Path(__file__).resolve().parents[1] / "build")
    parser.add_argument("--tiles", type=Path, help="use previously integrated and verified .sky files")
    args = parser.parse_args()
    programs = args.bin.resolve()
    source = checked(args.forecast, MARINE)
    pack = programs / "sky_mixing"
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        work = Path(tmp)
        for name, slot, level, heights, times, digest in VOLUMES:
            tile = (args.tiles or work) / f"{name}.sky"
            if not args.tiles:
                integrate(programs, work, name, level, heights, times, tile, airmass=True)
            atlas = work / f"{name}.near"
            subprocess.run([pack, source, atlas, slot, checked(tile, digest)], check=True)
            source = atlas
        # Re-measure every lower volume from its newly packed columns,
        # including rainfall, then verify the unchanged global forecast.
        result = work / "airmass.near"
        subprocess.run([pack, source, result, "closure"], check=True)
        check_forecast(result)
        checked(result, RESULT)
        subprocess.run([programs / "cloud_prefix"], check=True,
                       env=dict(os.environ, PERI_NEAR_SKY=str(result.resolve())))
        os.link(result, args.output)
    print(f"{RESULT}  {args.output}")


if __name__ == "__main__":
    main()
