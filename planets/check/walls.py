"""Does the land break off somewhere without a cause? walls.py <data>/<planet>/<level> [field]   Prints one line of JSON.
A wall is a cell where the ground steps by more than 9% of the cell's width to the next one while two cells away on both sides it is four times gentler. Mountain fronts and shelf edges have some; a law that switches off at a line makes long ones.
walls: how many; longest: cells in a row, with longitude, latitude and height, the first ones to look at. The new Pelagos at level 3 has 55,187 walls and the longest is 106; before two such lines were found it had 100,527 and 368."""
import json, pathlib, sys
import numpy as np
from scipy.ndimage import label

N = np.array([[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]], float); U = np.array([[0, 1, 0], [0, -1, 0], [-1, 0, 0], [1, 0, 0], [0, 1, 0], [0, 1, 0]], float); V = np.array([[0, 0, 1]] * 4 + [[-1, 0, 0], [1, 0, 0]], float)
folder = pathlib.Path(sys.argv[1]); radius = {'pelagos': 1e7, 'cinder': 1.42e6, 'vesper': 1.4e7, 'glacia': 1.1e7}[folder.parent.name]; h = np.memmap(folder / f'{sys.argv[2] if len(sys.argv) > 2 else "ground_before_rivers"}.f32', np.float32, 'r'); n = int((h.size / 6) ** .5); h = h.reshape(6, n, n); high = .09 * radius * np.pi / 2 / n; many, found = 0, []
for f in range(6):
    wall = np.zeros((n, n), bool)
    for axis in (0, 1):
        step = np.abs(np.diff(h[f], axis=axis, append=np.take(h[f], [-1], axis))); wall |= (step > high) & (np.maximum(np.roll(step, 2, axis), np.roll(step, -2, axis)) < .25 * step)
    many += int(wall.sum()); parts, _ = label(wall, np.ones((3, 3))); size = np.bincount(parts.ravel()); size[0] = 0
    for k in np.argsort(-size)[:8]:
        y, x = np.argwhere(parts == k)[size[k] // 2]; p = N[f] + np.tan(np.pi / 4 * ((x + .5) / n * 2 - 1)) * U[f] + np.tan(np.pi / 4 * ((y + .5) / n * 2 - 1)) * V[f]; p /= np.linalg.norm(p); found.append((int(size[k]), round(float(np.degrees(np.arctan2(p[1], p[0]))), 1), round(float(np.degrees(np.arcsin(p[2]))), 1), int(h[f, y, x])))
print(json.dumps({'walls': many, 'longest': sorted(found, reverse=True)[:8]}))
