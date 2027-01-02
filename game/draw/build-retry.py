#!/usr/bin/env python3
"""Build a reader for a recorded flight using the game's own objects.
Run on the build VM with CPUW_BUILD pointing at a separate output directory.
Its objects/ may be a symlink to the build cache."""
import concurrent.futures as cf
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build as game


def main():
    if Path('~/cpuw/machines.json').expanduser().exists():
        sys.exit('Use the build VM')
    out = Path(game.OUT)
    for folder in ('work', 'objects'):
        (out / folder).mkdir(parents=True, exist_ok=True)
    t = game.load('places/places.json')
    order = [p['name'] for p in t['places']] + ['places-' + c['source'][:-4] for c in t['controls']]
    steps = game.steps()
    _, command, _ = game.player()
    files = {**game.worker(), 'server/player.cpp': 'draw/retry.cpp'}
    steps['retry'] = files, command, lambda d: game.run(command, d)
    wanted = ['retry', 'scene', 'core', 'traffic', 'cable', *order]
    with cf.ThreadPoolExecutor(min(4, game.JOBS)) as pool:
        objects = {n: p for n, p, _ in pool.map(lambda n: game.build(n, steps[n]), wanted)}
    game.link(objects, order, 'retry', 'retry')
    print(out / 'retry')


if __name__ == '__main__':
    main()
