#!/usr/bin/env python3
"""Flies test flights with each method on this machine and prints worst and middle CPU-seconds per picture and stage.
Usage: compare.py OUT METHOD[,METHOD] [FLIGHT,FLIGHT...] [PASSES]     METHOD is a program in build/, for example bench-triangles
A VM loses up to a fifth of its time to its neighbours, in bursts. So every flight is flown in PASSES (3) separate runs, methods taking turns, and each
picture keeps its cheapest run. "raw" is the worst picture of any single run. Pictures go to OUT/METHOD/. Results as JSON: OUT/table.json.txt."""
import json, os, statistics, subprocess, sys
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); out, methods = sys.argv[1], sys.argv[2].split(',')
flights = sys.argv[3].split(',') if len(sys.argv) > 3 else [l.split('"')[1] for l in open(f'{here}/test/flights.hpp') if l.startswith('  {"')]
passes = int(sys.argv[4]) if len(sys.argv) > 4 else 3; stages = ('visible', 'refine', 'materials', 'light', 'air', 'final'); table = []
def fly(m, flight, *extra):
    r = subprocess.run([f'{here}/build/{m}', '--scene', f'{here}/build/block/places.json', '--cache', out, '--flight', flight, *extra], capture_output=True, text=True)
    if r.returncode: print(f'{m} {flight} failed ({r.returncode}): {r.stderr.strip()[-200:]}', flush=True); return []
    return [json.loads(l) for l in r.stdout.splitlines() if l.startswith('{')]
for flight in flights:
    runs = {m: [] for m in methods}
    for _ in range(passes):
        for m in methods: runs[m].append(fly(m, flight))
    for m in methods:
        if not all(runs[m]): continue
        best = [min(p, key=lambda q: q['cpu_s']) for p in zip(*runs[m])]; w = max(best, key=lambda p: p['cpu_s'])
        table.append({'flight': flight, 'method': m, 'worst': w['cpu_s'], 'at': w['t'], 'middle': statistics.median(p['cpu_s'] for p in best), 'stages': w['stages'], 'longest_ms': max(p['ms'] for p in best),
                      'raw_worst': max(p['cpu_s'] for r in runs[m] for p in r), 'memory_mb': max(p['memory_mb'] for p in best), 'over_2': sum(p['cpu_s'] > 2 for p in best), 'pictures': len(best)})
        t = table[-1]; print(f'{flight:12} {m:16} worst {t["worst"]:.3f} at {t["at"]:.2f} s, middle {t["middle"]:.3f}, raw {t["raw_worst"]:.3f}, over 2: {t["over_2"]}/{t["pictures"]} | ' + ' '.join(f'{s} {t["stages"][s]:.2f}' for s in stages) + f' | {t["longest_ms"]:.0f} ms, {t["memory_mb"]:.0f} MB', flush=True)
        os.makedirs(f'{out}/{m}', exist_ok=True); fly(m, flight, '--fps', '0.2', '--png', f'{out}/{m}')
json.dump(table, open(f'{out}/table.json.txt', 'w')); print('done')
