#!/usr/bin/env python3
"""Check that the cloud deck stays in place during a zoom or descent.

python3 planets/check/aurelia.py views > /tmp/gas.txt
python3 game/draw/draw.py /tmp/gas.txt /tmp/gas
python3 planets/check/aurelia.py check /tmp/gas

Use the same weather, sun, latitude and longitude for a whole sequence.
Inspect the slant views for fine structure at an angle. The last three
views should keep the belts and rings visible at similar apparent sizes.
"""
import argparse
from pathlib import Path

ZOOM = [1, 1.5, 2, 3, 4, 5, 6, 8, 10, 12, 16, 24, 30, 32, 48, 64, 96, 128, 192, 256, 384, 512, 768, 1000]
HEIGHT = [1701, 1699, 1120, 1101, 1099, 1000, 900, 801, 799, 775, 600, 300, 155]
STORM = '15.1,-122.1'


def lens(zoom):
    return 'z' + str(zoom).replace('.', '_')


def views():
    for zoom in ZOOM:
        print(lens(zoom), 1, STORM, 30000000, 90, 0, 42, 1920, 1080, zoom)
    for km in HEIGHT:
        print(f'h{km}', 1, STORM, km * 1000, 90, 0, 42, 1920, 1080, 1)
    for i, where in enumerate([STORM, '2.1,42']):
        for zoom in [1, 8, 32, 125, 1000]:
            print(f'slant{i}x{zoom}', 1, where, 900000, 35, 0, 37, 1920, 1080, zoom)
    for mm, zoom in [(600, 16), (5000, 128), (30000, 1000)]:
        print(f'away{mm}x{zoom}', 1, STORM, mm * 1000000, 90, 0, 42, 1920, 1080, zoom)


def check(folder):
    import numpy as np
    from PIL import Image

    def patches(key, scale):
        # The same central rays in both images. Avoid the curved limb.
        with Image.open(folder / (key + '.png')) as im:
            data = np.asarray(im, dtype='f')[:, :, :3]
        light = .213 * data[:, :, 0] + .715 * data[:, :, 1] + .072 * data[:, :, 2]
        y, x = [np.rint((.5 + np.linspace(-.38, .38, n + 1) / scale) * size).astype(int)
                for n, size in zip((25, 45), light.shape)]
        summed = np.pad(light, ((1, 0), (1, 0))).cumsum(0, dtype=float).cumsum(1)
        return (np.diff(np.diff(summed[np.ix_(y, x)], axis=0), axis=1) / np.outer(np.diff(y), np.diff(x))).ravel()

    def compare(first, second, scale, limit):
        a, b = patches(first, scale), patches(second, 1)
        error = np.abs(a - b).mean()
        if not (a.std() and b.std()):
            raise ValueError(f'No visible cloud detail at {first} or {second}')
        correlation = np.corrcoef(a, b)[1, 0]
        print(f'{first:6} {second:6}  correlation {correlation:.3f}  mean difference {error:.1f} / 255')
        return correlation >= limit or error <= 1

    results = [compare(lens(a), lens(b), b / a, .90) for a, b in zip(ZOOM, ZOOM[1:])]
    # The cloud deck is about 72 km above the pressure reference.
    # Allow for parallax on a long descent through a volume.
    for a, b in [(1701, 1699), (1101, 1099), (801, 799), (1101, 799), (1120, 775)]:
        results.append(compare(f'h{a}', f'h{b}', (a - 72) / (b - 72), .85 if a - b > 2 else .98))
    if not all(results):
        raise SystemExit('Inspect the cloud patterns where the two views lose correspondence')


if __name__ == '__main__':
    args = argparse.ArgumentParser(description=__doc__)
    modes = args.add_subparsers(dest='mode', required=True)
    modes.add_parser('views')
    modes.add_parser('check').add_argument('folder', type=Path)
    request = args.parse_args()
    if request.mode == 'views':
        views()
    else:
        check(request.folder)
