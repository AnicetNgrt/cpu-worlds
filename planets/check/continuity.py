#!/usr/bin/env python3
"""Measure a real approach through a rendering boundary, in standalone game frames.

views prints named cameras for game/draw/draw.py
check OUT compares its pictures on adjacent intervals and nested boxes
No previous frame, rescaled texture or exposure override enters the drawing.
"""
import argparse
from pathlib import Path

# Body, surface point and elevation of the sun. A shell uses the reference
# radius so it stays centred even when erosion changes the terrain.
SITES = {
    'river': (0, '-60.03164,-164.42921', 35),
    'snow': (0, 'snow-range', 28),
    'birch': (0, 'birch-wood', 40),
    'fjord': (0, 'fjord', 37),
    'gulf': (0, 'dune-field', 21),
    'lava': (3, 'volcano-vesper', 19),
    'caldera': (3, '70.10168302076043,92.96307686716318', 31),
    'crater': (3, '-9.915327442901798,-44.801524747163064', 31),
    'moon': (2, '8.269,32.137', 31),
    'shelf': (4, 'rock-island', 36),
    'storm': (1, '15.1,-122.1', 42),
    'zone': (1, '2.1,42', 37)
}
# Each test has four equally spaced heights or lens powers. The middle pair
# straddles the boundary. The outer two pairs measure ordinary parallax.
SHELLS = [
    ('caldera', 1500000, 640), ('crater', 1500000, 640),
    ('caldera', 1700000, 760), ('crater', 1700000, 760),
    ('caldera', 2800000, 1000), ('crater', 2800000, 1000),
    ('river', 105000, 32), ('snow', 105000, 8), ('gulf', 105000, 1),
    ('birch', 182000, 64), ('river', 182000, 128), ('snow', 182000, 8),
    ('lava', 105000, 16), ('shelf', 105000, 8), ('fjord', 105000, 8),
    ('river', 1300000, 64), ('snow', 1300000, 128),
    ('river', 1700000, 128), ('snow', 1700000, 64),
    ('storm', 1700000, 1), ('storm', 1700000, 32),
    ('storm', 1100000, 8), ('storm', 800000, 1), ('zone', 800000, 64),
    ('zone', 300000, 64), ('shelf', 1500000, 256),
    *((site, height, 640) for site in ('river', 'shelf', 'storm', 'moon') for height in (1700000, 2800000)),
]
# Compare identical rays on the native lens zoomed by two, averaged 2 x 2.
# The tone curve and aperture meter remain active, so this is a measure
# of displayed light, not the integral of a physical material field.
LENSES = [
    ('river', 900, 1), ('river', 60000, 32), ('snow', 10000, 1),
    ('birch', 4600, 1), ('fjord', 25000, 1), ('gulf', 4600, 4),
    ('shelf', 2000, 1), ('lava', 2000, 1),
    ('storm', 30000000, 1), ('storm', 30000000, 32),
    ('storm', 30000000, 500), ('zone', 900000, 8),
]
STOPS = [-3, -1, 1, 3]


def all_cases():
    for site, radius, zoom in SHELLS:
        yield f'{site}-h{radius}-x{zoom}', site, [(f'datum={radius + s}', zoom) for s in STOPS]
    for site, height, zoom in LENSES:
        yield f'{site}-g{height}-x{zoom}', site, [(height, zoom), (height, zoom * 2)]
    for site, height, zoom in [('storm', 30000000, .55 / .548), ('storm', 900000, .55 / .548),
                               ('snow', 300000, 1.01), ('river', 120, .55 / .18)]:
        yield f'{site}-lens{height}', site, [(height, zoom * (1 + s * 5e-6)) for s in STOPS]


def cases(only):
    return (c for c in all_cases() if not only or c[1] in only)


def views(only):
    for name, site, positions in cases(only):
        body, where, sun = SITES[site]
        for i, (height, zoom) in enumerate(positions):
            print(f'{name}-{i}', body, where, height, 90, 0, sun, 1920, 1080, f'{zoom:.10g}')


def compare(a, b):
    from PIL import ImageChops, ImageStat
    delta = ImageChops.difference(a, b)
    r, g, blue = delta.split()
    count = ImageChops.lighter(r, ImageChops.lighter(g, blue)).histogram()
    return (sum(ImageStat.Stat(delta).mean) / 3, 100 * sum(count[9:]) / sum(count),
            max(abs(x - y) for x, y in zip(ImageStat.Stat(a).mean, ImageStat.Stat(b).mean)))


def check(folder, only, partial=False):
    from PIL import Image
    missed, total = [], 0
    for name, site, positions in cases(only):
        paths = [folder / f'{name}-{i}.png' for i in range(len(positions))]
        if partial and not all(p.is_file() for p in paths):
            continue
        def read(p):
            with Image.open(p) as im:
                if im.size != (1920, 1080):
                    raise ValueError(f'Unexpected plate size in {p}')
                return im.convert('RGB')
        shots = [read(p) for p in paths]
        if len(positions) == 2:
            a = shots[0].crop((480, 270, 1440, 810))
            b = shots[1].reduce(2)
            detail, outliers, tint = compare(a, b)
            light, _, _ = compare(a.reduce(30), b.reduce(30))
            print(f'{name:28} zoom  mean {detail:.2f}  over8 {outliers:.2f}%  tint {tint:.2f}  patches {light:.2f}')
        else:
            before, (delta, outliers, tint), after = [compare(a, b) for a, b in zip(shots, shots[1:])]
            extra = delta - max(before[0], after[0])
            higher = outliers - max(before[1], after[1])
            flag = extra > .25 or higher > 1
            if flag:
                missed.append(name)
            print(f'{name:28} step  mean {before[0]:.3f} {delta:.3f} {after[0]:.3f}  over8 {outliers:.2f}%  tint {tint:.2f}' + ('  inspect' if flag else ''))
        total += 1
    print('Compared', total, 'sets. Unusual steps', len(missed))
    if not total:
        raise SystemExit('No complete sets')
    if not partial and missed:
        raise SystemExit('Inspect ' + ', '.join(missed))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest='mode', required=True)
    generate = modes.add_parser('views')
    test = modes.add_parser('check')
    test.add_argument('folder', type=Path)
    test.add_argument('--partial', action='store_true')
    for mode in (generate, test):
        mode.add_argument('--only', action='append', choices=sorted(SITES))
    request = parser.parse_args()
    if request.mode == 'views':
        views(request.only)
    else:
        check(request.folder, request.only, request.partial)
