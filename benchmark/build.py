#!/usr/bin/env python3
"""build.py OUT   links the game's own objects, as game/build.py makes them for the players, with player.cpp instead of the
worker's way in. OUT gets the program and the settings that players have."""
import concurrent.futures as cf, glob, json, os, shutil, sys, threading

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, f'{TOP}/game')
import build as game


def count(file, of):
    """The file says how many objects are there, those of the scene's parts among them. The keeper's log shows it."""
    one, lock, made = game.make_object, threading.Lock(), [0]

    def say():
        with open(file, 'w') as f:
            f.write(f'{made[0]} of {of} objects')

    def counted(*args):
        got = one(*args)
        with lock:
            made[0] += 1
            say()
        return got
    say()
    game.make_object = counted


def main(out):
    os.makedirs(out, exist_ok=True)
    for d in ('objects', 'work'):
        os.makedirs(f'{game.OUT}/{d}', exist_ok=True)
    s = {n: v for n, v in game.steps().items() if n not in ('entry', 'draw')}
    s['player'] = game.player()
    count(f'{out}.made', len(s) + 1 + len(glob.glob(f'{TOP}/game/scene/parts/*.cpp')))
    jobs = min(os.cpu_count(), int(os.sysconf('SC_PHYS_PAGES') * os.sysconf('SC_PAGE_SIZE') / 2.5e9))
    with cf.ThreadPoolExecutor(jobs) as pool:
        objects = {name: path for name, path, _ in pool.map(lambda n: game.build(n, s[n]), sorted(s, key=lambda n: n not in ('scene', 'core')))}
    t = game.load('places/places.json')
    game.link(objects, [p['name'] for p in t['places']] + ['places-' + c['source'][:-4] for c in t['controls']], 'player', 'player')
    shutil.move(f'{game.OUT}/player', f'{out}/player')
    shutil.copy(f'{TOP}/game/settings/worker.json', out)


main(os.path.abspath(sys.argv[1]))
