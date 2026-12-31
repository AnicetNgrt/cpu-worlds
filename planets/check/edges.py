"""Does any law leave a line along the edges of the cube? edges.py <data>/<planet>/<level> [field ...]   All fields if none is named. A line of JSON for each field that shows one; ends with 1 then. On land only.
Along each of the 24 sides, in stretches of 32 cells: how far the row of cells at the edge lies above or below the middle of the rows on both sides of it, against how far the ten rows further in do so on the same land. Hills that end at the edge are no line: the land just beyond the edge counts too when it is the rougher one.
Told are stretches where it is more than LIMIT times as far and more than SEEN of the spread of the whole field, if LEAST of them lie on one side of a face. Chance does that at single stretches, a law that treats the edge in another way along many or in a row.
[face, side, first cell, times, amount]: side 0 and 1 are the ends of x, 2 and 3 those of y; the amount is in the unit of the field."""
import json, pathlib, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

N = np.array([[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]], float); U = np.array([[0, 1, 0], [0, -1, 0], [-1, 0, 0], [1, 0, 0], [0, 1, 0], [0, 1, 0]], float); V = np.array([[0, 0, 1]] * 4 + [[-1, 0, 0], [1, 0, 0]], float)
LONG, LIMIT, LEAST, SEEN, OUT = 32, 8, 3, 0.02, 4  # OUT: rows looked at on the next face
KINDS = {'piece', 'drains_to', 'rock', 'old_rock', 'plant', 'cause', 'cause2', 'crack_direction', 'crevasse_direction', 'hardness', 'bed_thickness', 'crack_spacing'}  # numbers without an order, and what only follows the kind of rock


def cells(n, f, side, k):  # the row k cells inside an edge, all along; k below 0: on the next face
    t = np.arange(n) + .5; k = 0 * t + k + .5; x, y = {0: (k, t), 1: (n - k, t), 2: (t, k), 3: (t, n - k)}[side]
    if k[0] > 0: return (f * n + y.astype(np.int64)) * n + x.astype(np.int64)
    d = N[f] + np.tan(np.pi / 4 * (x / n * 2 - 1))[:, None] * U[f] + np.tan(np.pi / 4 * (y / n * 2 - 1))[:, None] * V[f]; g = np.argmax(d @ N.T, -1); w = (d * N[g]).sum(-1)
    at = lambda A: np.clip(((np.arctan((d * A[g]).sum(-1) / w) * 4 / np.pi + 1) / 2 * n).astype(np.int64), 0, n - 1); return (g * n + at(V)) * n + at(U)


def lines(h, n, places, land):
    found = []; some = np.asarray(h[::97], np.float64); spread = some[some != 0].std() if (some != 0).any() else 1
    for (f, side), at in places.items():
        v = np.array([h[a] for a in at], np.float64); over = v[1:-1] - (v[:-2] + v[2:]) / 2; part = np.median(over[:, :n // LONG * LONG].reshape(len(over), -1, LONG), -1)  # the middle one of 32, so that a single cliff does not count
        part = part[OUT - 1:]; each = np.abs(over[:, :n // LONG * LONG]).reshape(len(over), -1, LONG).mean(2); rough = np.maximum(each[OUT + 1:].mean(0), each[:OUT - 2].mean(0)); inside = np.sqrt((part[2:] ** 2).mean(0)); times = np.abs(part[0]) / (inside + 0.1 * rough + 1e-12); far = np.flatnonzero((times > LIMIT) & (np.abs(part[0]) > SEEN * spread) & land[f, side])
        if len(far) >= LEAST: worst = far[np.argmax(times[far])]; found.append([f, side, int(worst * LONG), round(float(times[worst]), 1), float(f'{part[0][worst]:.3g}'), len(far)])
    return found


def look(name):
    h = np.memmap(folder / f'{name}.f32', '<f4', 'r'); return lines(h, n, places, land)


folder = pathlib.Path(sys.argv[1]); n = 256 << int(folder.name); names = [f for f in sys.argv[2:] or sorted(p.stem for p in folder.glob('*.f32') if '@' not in p.name and p.stat().st_size == 24 * n * n) if f not in KINDS]; bad = False
places = {(f, side): [cells(n, f, side, k) for k in range(-OUT, 13)] for f in range(6) for side in range(4)}
ground = np.memmap(folder / 'ground.f32', '<f4', 'r'); land = {k: (np.stack([ground[a] for a in at]) > 0).all(0)[:n // LONG * LONG].reshape(-1, LONG).mean(1) > .5 for k, at in places.items()}
with ThreadPoolExecutor(8) as pool:
    for name, found in zip(names, pool.map(look, names)):
        if found: bad = True; print(json.dumps({'field': name, 'lines': found}))
sys.exit(int(bad))
