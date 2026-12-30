"""Picks places to judge from the fields of a World, by what lies there, never by hand. Needs numpy.
spots.py <data> <planet> <level>      prints JSON: {"mountains": [latitude, longitude], ...} and five places drawn by lot on land"""
import json, pathlib, sys
import numpy as np
HERE = pathlib.Path(__file__).parent
sys.path[:0] = [str(HERE.parent / 'state'), str(HERE)]
from globe import N, U, V


def spots(data, planet, level, many=1):
    """With `many` above 1: a list of that many places for each name."""
    n = 256 << int(level); folder = pathlib.Path(data) / planet / str(level); k = max(4, n // 512); m = n // k

    def blocks(name, how=np.mean):  # one number for each k x k cells
        f = folder / f'{name}.f32'
        if not f.exists():
            return None
        a = np.memmap(f, '<f4', 'r', shape=(6, n, n))
        return np.concatenate([how(np.asarray(a[i]).reshape(m, k, m, k), axis=(1, 3))[None] for i in range(6)])
    z, rough = blocks('ground'), blocks('ground', np.std)
    water = blocks('water', lambda a, axis: (a > 0).mean(axis))
    if water is None:
        water = blocks('ground', lambda a, axis: (a <= 0).mean(axis)) if planet in ('pelagos', 'earth') else np.zeros_like(z)
    land = water < 0.05; near = np.zeros_like(land)
    for s in (-2, 0, 2):
        for t in (-2, 0, 2):
            near |= np.roll(water, (s, t), (1, 2)) > 0.5
    found = {}

    def pick(name, score, where, part=0.995):  # high on the scale, but not the record
        if score is None or where.sum() < 20:
            return
        s = np.where(where, score, -np.inf); order = np.argsort(s, axis=None); count = int(where.sum())
        if many == 1:
            found[name] = place(order[-1 - int((1 - part) * count)])
        else:  # by lot around that mark, which lies in the middle of the ranks drawn from
            found[name] = [place(i) for i in np.random.default_rng(len(found)).choice(order[-1 - min(count - 1, int(2 * (1 - part) * count) + many):], many, replace=False)]

    def place(i):
        f, y, x = np.unravel_index(int(i), z.shape); a, b = (np.tan(((2 * v + 1) / m - 1) * np.pi / 4) for v in (x, y))
        d = N[f] + a * U[f] + b * V[f]; d /= np.linalg.norm(d)
        return [round(float(np.degrees(np.arcsin(d[2]))), 4), round(float(np.degrees(np.arctan2(d[1], d[0]))), 4)]
    pick('mountains', rough, land); pick('hills', rough, land, 0.7); pick('plain', -rough, land, 0.9)
    pick('coast', rough, (water > 0.3) & (water < 0.7), 0.6)
    pick('river', blocks('discharge', np.max), land & ~near, 0.999)
    for name, field in (('dunes', 'sand'), ('ice', 'ice'), ('snow', 'snow'), ('wet', 'rain')):
        f = blocks(field)
        if f is not None and f.max() > 0:
            pick(name, f, land & (f > 0), 0.9)
    f = blocks('rain')
    if f is not None:
        pick('dry', -f, land, 0.95)
    f = blocks('cause', lambda a, axis: (a == 2).mean(axis))
    if f is not None:
        pick('volcano', f * rough, land & (f > 0.3), 0.9)
    lot = np.random.default_rng(7).permutation(np.flatnonzero(land))[:5]
    return found if many > 1 else found | {f'lot{i + 1}': place(c) for i, c in enumerate(lot)}


if __name__ == '__main__':
    print(json.dumps(spots(*sys.argv[1:4])))
