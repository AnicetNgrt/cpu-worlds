#!/usr/bin/env python3
"""Reproduce the active cloud field on a background simulation machine."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

from pelagos_sky import ATLAS, checked


ROOT = Path(__file__).resolve().parents[2]
SURFACE = "9d3069cdb7211915153b71ec5d4d2ce4ae005103a5c40cdcc34805b1c59a243f"
ANALYSIS = "6b5becaca660ce2f9d0501b86e1716c39cb6df619dd333f6a2d23eb1ab62186b"
FORECAST = "fe6590a4ff75a0eb09781563e55a37db925611698017db69f6dd4f0ab32d1add"
RESULT = "5e3471955c7a979d72814efd88e6a0addda448f7dbac94f492cf37c0f9510da3"


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("reference", type=Path, help="first-generation volume atlas")
    p.add_argument("analysis", type=Path, help="channel 4 state at step 15776")
    p.add_argument("output", type=Path)
    p.add_argument("--bin", type=Path, default=ROOT / "planets" / "build")
    source = p.add_mutually_exclusive_group(required=True)
    source.add_argument("--surface", type=Path, help="archived 1024² × 6 surface")
    source.add_argument("--data", type=Path, help="read the current worker's game data")
    args = p.parse_args()
    executables = args.bin.resolve()
    atlas = checked(args.reference, ATLAS)
    initial = checked(args.analysis, ANALYSIS)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        work = Path(tmp)
        surface = args.surface
        if args.data:
            data = args.data.resolve()
            surface = work / "surface.bin"
            environment = os.environ.copy()
            settings = json.loads((ROOT / "game/settings/worker.json").read_text())
            for key, value in settings.items():
                environment[key] = value.replace("{game}", str(data)).replace("{cache}", str(work.resolve()))
            with surface.open("xb") as out:
                subprocess.run([executables / "cloud_ground", "1024"], cwd=data,
                               env=environment, stdout=out, check=True)
        forecast, result = work / "forecast.near", work / "mixed.near"
        subprocess.run([executables / "mesoscale", atlas, checked(surface, SURFACE),
                        initial, "420", forecast], check=True)
        subprocess.run([executables / "sky_mixing", checked(forecast, FORECAST), result],
                       check=True)
        checked(result, RESULT)
        subprocess.run([executables / "cloud_prefix"], check=True,
                       env=dict(os.environ, PERI_NEAR_SKY=str(result)))
        # A concurrent publisher must never replace a file in use.
        os.link(result, args.output)
    print(f"{RESULT}  {args.output}")


if __name__ == "__main__":
    main()
