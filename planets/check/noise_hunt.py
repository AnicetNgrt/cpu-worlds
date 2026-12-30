"""Noise hunt: grows the same planet twice, from two different starting disturbances, and compares. History must change, texture must not.
noise_hunt.py <planet> <level> <folder for both> "<command>"      the command runs in a copy of planets/ and writes its World into $DATA; example:
noise_hunt.py pelagos 2 ~/hunt "make build/pelagos && build/pelagos \\$DATA 2"
Needs numpy and `make build/laws`."""
import concurrent.futures as pool, json, os, pathlib, shutil, subprocess, sys
import numpy as np
HERE = pathlib.Path(__file__).parent
sys.path[:0] = [str(HERE), str(HERE.parent / 'state')]
from laws import ANYWHERE, RIVERS, run
from spots import spots
from tile import PLANETS
SEED = 'inline uint64_t mix(uint64_t h) { '  # all chance goes through it: disturbances, and when and where impacts fall


def grow(folder, shift, command):
    code = folder / 'planets'; shutil.rmtree(code, ignore_errors=True); shutil.copytree(HERE.parent, code, ignore=shutil.ignore_patterns('build', '__pycache__'))
    f = code / 'state/sphere.hpp'; text = f.read_text()
    if SEED not in text:
        sys.exit('mix() has changed: teach noise_hunt.py how to shift it')
    f.write_text(text.replace(SEED, f'{SEED}h += {shift}ull; '))
    (folder / 'data').mkdir(exist_ok=True); log = folder / 'log'
    if subprocess.run(command, shell=True, cwd=code, env=os.environ | {'DATA': str(folder / 'data')}, stdout=log.open('w'), stderr=subprocess.STDOUT).returncode:
        sys.exit(f'failed, see {log}')


def main(planet, level, folder, command):
    folders = [pathlib.Path(folder) / n for n in ('one', 'two')]
    for f, shift in zip(folders, (0, 1000003)):
        f.mkdir(parents=True, exist_ok=True); grow(f, shift, command)
    n = 256 << int(level); a, b = (np.memmap(f / 'data' / planet / level / 'ground.f32', '<f4', 'r', shape=(6, n, n)) for f in folders); alike = {}; before = None
    for k in [n // 8 >> i for i in range(12) if n // 8 >> i >= 1]:  # how alike are both worlds in shapes of k cells, larger shapes taken away
        p, q = (np.asarray(v).reshape(6, n // k, k, n // k, k).mean((2, 4)) for v in (a, b)); one, two = p, q
        if before is not None:
            one, two = (v - np.repeat(np.repeat(w, 2, 1), 2, 2) for v, w in zip((p, q), before))
        before = p, q; alike[k] = round(float(np.corrcoef(one.ravel(), two.ravel())[0, 1]), 3)
    print('alike, by size of shape in cells (1 is the same, 0 is another history):', alike)
    cell = np.pi / 2 * PLANETS[planet] / n; worlds = []
    for f in folders:
        where = spots(f / 'data', planet, level)
        with pool.ThreadPoolExecutor(4) as t:
            rows = [r[0] for r in t.map(lambda p: run('patch', planet, f / 'data', level, '-', *p, cell), where.values())]
        worlds.append({k: [r[k] for r in rows if r.get(k, -999) != -999] for k in {**ANYWHERE, **RIVERS}})
    print(f"{'texture':22}{'one':>10}{'two':>10}   difference in spreads")
    for k in worlds[0]:
        x, y = (np.array(w[k]) for w in worlds)
        if len(x) > 2 and len(y) > 2:
            print(f'{k:22}{np.median(x):10.4g}{np.median(y):10.4g}   {abs(np.median(x) - np.median(y)) / max(1e-9, np.concatenate([x, y]).std()):.2f}')
    finest, largest = alike[min(alike)], alike[max(alike)]
    print('History changes.' if largest < 0.5 else 'The large shapes stay the same: they are given, not grown.', '' if finest < 0.5 else 'The finest shapes stay the same.')


if __name__ == '__main__':
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    main(*sys.argv[1:])
