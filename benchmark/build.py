#!/usr/bin/env python3
"""build.py OUT   links the game's own objects, as game/build.py makes them for the players, with player.cpp instead of the
worker's way in. OUT gets the program and the settings that players have."""
import concurrent.futures as cf, json, os, shutil, sys

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, f'{TOP}/game')
import build as game


def main(out):
    os.makedirs(out, exist_ok=True)
    for d in ('objects', 'work'):
        os.makedirs(f'{game.OUT}/{d}', exist_ok=True)
    s = {n: v for n, v in game.steps().items() if n not in ('entry', 'draw')}
    command = [*game.HOST[:1], *game.WORLD, *game.HOST[1:], '-w', '-c', 'server/player.cpp', '-o', 'out.o']
    s['player'] = {**game.tree('worker'), 'server/player.cpp': '../benchmark/player.cpp'}, command, lambda d: game.run(command, d)
    jobs = min(os.cpu_count(), int(os.sysconf('SC_PHYS_PAGES') * os.sysconf('SC_PAGE_SIZE') / 2.5e9))
    with cf.ThreadPoolExecutor(jobs) as pool:
        objects = {name: path for name, path, _ in pool.map(lambda n: game.build(n, s[n]), sorted(s, key=lambda n: n not in ('scene', 'core')))}
    t = game.load('places/places.json')
    game.link(objects, [p['name'] for p in t['places']] + ['places-' + c['source'][:-4] for c in t['controls']], 'player', 'player')
    shutil.move(f'{game.OUT}/player', f'{out}/player')
    shutil.copy(f'{TOP}/game/settings/worker.json', out)


main(os.path.abspath(sys.argv[1]))
