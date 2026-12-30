#!/usr/bin/env python3
"""Flies all flights with each method on this machine and prints worst and middle CPU-seconds per picture and stage.
Usage: compare.py OUT bench-triangles [bench-voxels ...]     (programs from build/, scene from build/block)
Methods take turns flight by flight, so noise from neighbours on the machine hits all of them alike. Pictures go to OUT/<method>/."""
import json, os, statistics, subprocess, sys
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); out, methods = sys.argv[1], sys.argv[2:]
flights = [l.split('"')[1] for l in open(f'{here}/test/flights.hpp') if l.startswith('  {"')]
rows = {}
for flight in flights:
    for m in methods:
        folder = f'{out}/{m}'; os.makedirs(folder, exist_ok=True); run = [f'{here}/build/{m}', '--scene', f'{here}/build/block/places.json', '--cache', out, '--flight', flight]
        for extra, name in ((['--fps', '24'], 'move'), (['--fps', '0.2', '--png', folder], 'look')):
            r = subprocess.run(run + extra, capture_output=True, text=True)
            if r.returncode: print(f'{m} {flight} {name} failed ({r.returncode}): {r.stderr.strip()[-200:]}'); continue
            open(f'{folder}/{flight}-{name}.json.txt', 'w').write(r.stdout)
            if name == 'move': rows[flight, m] = [json.loads(l) for l in r.stdout.splitlines() if l.startswith('{')]
stages = ('visible', 'refine', 'materials', 'light', 'air', 'final')
print(f'{"flight":12} {"method":16} {"worst":>7} {"middle":>7}  ' + ' '.join(f'{s:>9}' for s in stages) + f' {"longest ms":>10} {"MB":>6}   (stages of the worst picture, CPU-seconds)')
for (flight, m), r in rows.items():
    w = max(r, key=lambda p: p['cpu_s'])
    print(f'{flight:12} {m:16} {w["cpu_s"]:7.3f} {statistics.median(p["cpu_s"] for p in r):7.3f}  ' + ' '.join(f'{w["stages"][s]:9.3f}' for s in stages) + f' {max(p["ms"] for p in r):10.1f} {max(p["memory_mb"] for p in r):6.0f}')
for m in methods:
    a = [max(p['cpu_s'] for p in r) for (f, n), r in rows.items() if n == m]
    if a: print(f'{m}: worst of all flights {max(a):.3f} CPU-seconds, {len(a)} of {len(flights)} flights')
