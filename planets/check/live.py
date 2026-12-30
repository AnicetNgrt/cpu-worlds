"""Judge a change to the live game's nature. The pictures come from game/draw/draw.py. Needs pillow and numpy.
live.py distances [gulf] > views.txt   24 distances, 30 cm to 30,000 km of ground across, straight down, at one or two places of each planet, or in the gulf
live.py compare BEFORE AFTER       two folders of the same views, each with the lines draw.py printed in numbers.txt: most changed first, with CPU-seconds"""
import json, pathlib, sys
from concurrent.futures import ThreadPoolExecutor

WIDTHS = [.3, .67, 1.5, 3.3, 7.4, 16, 37, 82, 180, 405, 900, 2e3, 4.5e3, 1e4, 2.2e4, 5e4, 1.1e5, 2.45e5, 5.5e5, 1.2e6, 2.7e6, 6e6, 1.35e7, 3e7]
PLACES = [('hills', 0, 'waterfall', 10e6), ('lake', 0, 'lake-shore', 10e6), ('cinder', 2, '10,30', 1.42e6), ('vesper', 3, '12,40', 14e6), ('glacia', 4, '-30,60', 11e6), ('aurelia', 1, '20,0', 16e6)]

GULF = [('peak', 0, '-24.8472,18.08', 10e6), ('valley', 0, '-24.6467,17.9032', 10e6), ('beach', 0, '-25.87,17.0201', 10e6), ('dunes', 0, '-25.9,17.2', 10e6), ('old-dunes', 0, 'dune-field', 10e6)]


def distances(places):
    for name, planet, place, radius in places:
        for i, w in enumerate(WIDTHS, 1):
            if w < radius * 3.2 and (planet != 1 or w > 1e5):  # Aurelia has no ground
                print(f'{name}-{i:02d} {planet} {place} {max(w / 1.956, .4):.2f} 90 0 {40 if w > 2e6 else 28} 960 540')


def costs(folder):  # the last drawing of each view: the first one also fills memory
    lines = [json.loads(x) for x in (folder / 'numbers.txt').read_text().splitlines() if '"name"' in x]
    return {x['name']: x['cpu_s'] if x['ok'] else float('nan') for x in lines}


def compare(before, after):
    import numpy as np
    from PIL import Image
    a, b = costs(before), costs(after)
    names = [n for n in b if n in a]
    def change(n):
        p, q = (np.asarray(Image.open(d / f'{n}.png').convert('RGB'), float) for d in (before, after))
        d = abs(p - q).max(2)
        return d.mean(), (d > 8).mean() * 100
    with ThreadPoolExecutor(8) as pool: found = dict(zip(names, pool.map(change, names)))
    print(f'{len(names)} views, CPU-seconds {sum(a[n] for n in names):.1f} -> {sum(b[n] for n in names):.1f}')
    for n in sorted(names, key=lambda n: -found[n][0]):
        print(f'{n:24s} mean change {found[n][0]:5.1f} of 255, {found[n][1]:5.1f}% of the pixels by more than 8, CPU-seconds {a[n]:5.2f} -> {b[n]:5.2f}')


if __name__ == '__main__':
    if sys.argv[1:2] == ['distances']: distances(GULF if sys.argv[2:] == ['gulf'] else PLACES)
    elif len(sys.argv) == 4 and sys.argv[1] == 'compare': compare(*map(pathlib.Path, sys.argv[2:]))
    else: sys.exit(__doc__)
