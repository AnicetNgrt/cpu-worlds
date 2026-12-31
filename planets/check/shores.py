"""How straight are the shores of a world? shores.py <data>/<planet>/<level> [field]   Prints one line of JSON; ends with 1 if `fault` is over 30.
On cells of 15 km. straight: shore that leaves a line by less than 14 km over 100 km. comb: straight shore with two or more others in the same direction (16 degrees) beside it within 250 km.
corners: two straight arms of 80 km at a right angle. `fault` is the number of shore cells in combs; the old coast map of Pelagos has 33 and the comb at 40.6 S 155.5 W is in it."""
import json, pathlib, sys
import numpy as np
from scipy.ndimage import label
from scipy.spatial import cKDTree

KM = 1e4  # the radius of Pelagos; on other worlds the lengths above are shares of the globe
folder = pathlib.Path(sys.argv[1]); h = np.memmap(folder / f'{sys.argv[2] if len(sys.argv) > 2 else "ground_before_rivers"}.f32', np.float32, 'r'); n = int((h.size / 6) ** .5); h = h.reshape(6, n, n); k = n // 1024
if k < 1: sys.exit('level 2 at least')
rough = np.stack([sum(np.asarray(f[j::k, i::k], np.float64) for j in range(k) for i in range(k)) / k ** 2 for f in h]); n = 1024
N = np.array([[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]], float); U = np.array([[0, 1, 0], [0, -1, 0], [-1, 0, 0], [1, 0, 0], [0, 1, 0], [0, 1, 0]], float); V = np.array([[0, 0, 1]] * 4 + [[-1, 0, 0], [1, 0, 0]], float)
u, v = np.meshgrid(*[np.tan(np.pi / 4 * ((np.arange(n) + .5) / n * 2 - 1))] * 2); shore, at = [], []
for f in range(6):
    land = rough[f] > 0
    for turn in range(2):  # islands and lakes of up to 40 cells do not count
        l, _ = label(land); small = np.bincount(l.ravel())[l] <= 40; land = ~(land & ~small)
    e = np.zeros_like(land); e[1:-1, 1:-1] = land[1:-1, 1:-1] & ~(land[:-2, 1:-1] & land[2:, 1:-1] & land[1:-1, :-2] & land[1:-1, 2:])
    p = N[f] + u[e][:, None] * U[f] + v[e][:, None] * V[f]; at.append(p / np.linalg.norm(p, axis=1)[:, None])
p = np.concatenate(at) * KM; tree = cKDTree(p); way = np.zeros_like(p); straight = np.zeros(len(p), bool); corners = 0
for i, near in enumerate(tree.query_ball_point(p, 60)):
    if len(near) < 9: continue
    r = p[near] - p[i]; m = r - r.mean(0); axes = np.linalg.svd(m, full_matrices=False)[2]
    if np.abs(m @ axes[1]).max() < 14 and np.ptp(m @ axes[0]) > 100: straight[i], way[i] = True, axes[0]; continue
    far = np.linalg.norm(r, axis=1); e = r[far > 35]
    if len(e) < 5: continue
    e = e / np.linalg.norm(e, axis=1)[:, None]; one = e @ e[0] > .93
    if one.all(): continue
    a, b = (x / np.linalg.norm(x) for x in (e[one].mean(0), e[~one].mean(0)))
    if (e[~one] @ b).min() > .93 and abs(a @ b) < .26: corners += max(np.linalg.norm(np.cross(r[(far > 5) & (r @ x > .7 * far)], x), axis=1).max(initial=0) for x in (a, b)) < 11
comb = np.zeros(len(p), bool)
for i, near in zip(np.flatnonzero(straight), tree.query_ball_point(p[straight], 250)):
    near = np.array(near); near = near[straight[near]]; near = near[np.abs(way[near] @ way[i]) > .96]; r = p[near] - p[i]
    beside = np.sort((r @ np.cross(p[i] / KM, way[i]))[np.abs(r @ way[i]) < 60]); comb[i] = (np.diff(beside) > 18).sum() >= 2
places = [[round(float(np.degrees(np.arctan2(q[1], q[0])))), round(float(np.degrees(np.arcsin(q[2] / KM))))] for q in p[comb]]
print(json.dumps({'shore': len(p), 'straight': round(float(straight.mean()), 4), 'corners': int(corners), 'fault': int(comb.sum()), 'at': sorted(set(map(tuple, places)))[:12]})); sys.exit(int(comb.sum() > 30))
