#!/usr/bin/env python3
"""Repack the Pelagos cloud atlas from the archived procedural simulations."""

import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile


SECOND = 982988
WEATHER = "18d9744fb99509931597656956611189ed284109502b4a6576488d91f97fc2d0"
GLOBE = "d2d4a4dcad6492dc54d4335354570f6b6964f6c19d60a84a7303b35156b917ed"
ATLAS = "d7800cf8b034332e4cb0455d532f2784bfc21e8dd4cb1735d1768045844cebfe"
# Order fixes the offsets in the output file.
TILES = (
    ("fair-150.sky", "0ca018a0d2d6ecc938e11b24ad2cb5c3f85b3d23a6e3b2380d603b6d234f44e4"),
    ("trade-175.sky", "ed4a32338bdfebbd8a8eaab18f4b9f39f70a41332eca3ee1a464d57b413570e2"),
    ("streets-120.sky", "8d6fcc5c629859e1ad5457c098df72c1e41d0adcea875c2e2289e616b947d48a"),
    ("storm-105.sky", "ccbb3ed4ecb2c5c31b5f20f13b7d636825d6cd2b8190059a6d50ff4857d3a0b6"),
    ("open-300.sky", "e4c0fab62de7c83c02d441bfab8a69cff564e626c04cab9531cadc16f5e63503"),
    ("towers-170.sky", "12d108a7dd206a5b921fc581d5f59f123b5b1dde32cfe963e79a84b91633d22a"),
    ("closed-150.sky", "c68eb35fa27c3f336578aa901d5c59c00a47b6bb91b42dd314060bbfc6279223"),
    ("ice-110.sky", "4f12a5d141e0e26415ac157056de6f89c42a8082f924c7b4bbab4e6caee3dee8"),
)


def checked(path, expected):
    sha = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            sha.update(chunk)
    if sha.hexdigest() != expected:
        raise SystemExit(f"{path} has SHA-256 {sha.hexdigest()}, expected {expected}")
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("tiles", "weather", "globe", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--packer", type=Path, default=Path(__file__).resolve().parents[1] / "build" / "near_sky")
    args = parser.parse_args()
    tiles = [f"{name.split('-')[0]}={checked(args.tiles / name, digest)}" for name, digest in TILES]
    env = dict(os.environ, PERI_CLOUD_GLOBE=str(checked(args.globe, GLOBE)))
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        result = Path(tmp) / "skies.near"
        subprocess.run([args.packer, result, checked(args.weather, WEATHER), str(SECOND), *tiles],
                       env=env, check=True)
        checked(result, ATLAS).replace(args.output)
    print(f"{ATLAS}  {args.output}")


if __name__ == "__main__":
    main()
