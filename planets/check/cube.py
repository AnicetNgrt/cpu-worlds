"""Does the grid of a world show? cube.py <data>/<planet>/<level> <field>...   Prints a line of JSON for each field; ends with 1 if a seam shows.
A world is six squares. At points on the 12 edges between them, and close to each of the 8 corners, a plane is laid through the cells on this side and another through those on the other side: `step` is how far apart they are in height at the edge, `bend` how much their slopes differ.
The numbers say at which share of the points it is more than at a cut 8 cells further in, on the same land: 0.5 is no seam, 1 is a seam everywhere. A cliff that lies there by chance touches few points. Limits: 0.55 for all edges together, 0.75 for one corner."""
import json, pathlib, sys
import numpy as np

N = np.array([[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]], float); U = np.array([[0, 1, 0], [0, -1, 0], [-1, 0, 0], [1, 0, 0], [0, 1, 0], [0, 1, 0]], float); V = np.array([[0, 0, 1]] * 4 + [[-1, 0, 0], [1, 0, 0]], float)
if len(sys.argv) < 3: sys.exit('Name at least one field. Nothing was checked.')
folder = pathlib.Path(sys.argv[1]); bad = False


def point(f, x, y, n):  # x and y in cells, the middle of the first at 0.5
    d = N[f] + np.tan(np.pi / 4 * (x / n * 2 - 1))[..., None] * U[f] + np.tan(np.pi / 4 * (y / n * 2 - 1))[..., None] * V[f]; return d / np.linalg.norm(d, axis=-1, keepdims=True)


def cell(d, n):
    f = np.argmax(d @ N.T, -1); w = (d * N[f]).sum(-1); at = lambda A: np.clip(((np.arctan((d * A[f]).sum(-1) / w) * 4 / np.pi + 1) / 2 * n).astype(np.int64), 0, n - 1); return f, at(U), at(V)


def cut(h, f, side, t, deep, n):  # step and bend at places t along a line `deep` cells inside an edge
    line = {0: (t, 0 * t + deep), 1: (t, 0 * t + n - deep), 2: (0 * t + deep, t), 3: (0 * t + n - deep, t)}[side]; more = {0: (0, 1), 1: (0, -1), 2: (1, 0), 3: (-1, 0)}[side]
    o = point(f, *line, n); inward = point(f, line[0] + more[0], line[1] + more[1], n) - o; size = np.linalg.norm(inward, axis=-1, keepdims=True); inward /= size; along = np.cross(o, inward); planes = []
    for way in (1, -1):  # 4 x 5 places on each side, half a cell to three and a half away; each stands for the cell it falls in, at the true middle of that cell
        a, b = (q.ravel() for q in np.meshgrid(np.arange(4) + .5, np.arange(5) - 2.)); d = o[:, None] + (inward[:, None] * (way * a)[None, :, None] + along[:, None] * b[None, :, None]) * size[:, None]; g, x, y = cell(d, n); m = point(g, x + .5, y + .5, n) - o[:, None]
        A = np.stack([np.ones(m.shape[:2]), (m * inward[:, None]).sum(-1) / size, (m * along[:, None]).sum(-1) / size], -1); v = np.asarray(h[((g * n + y) * n + x).ravel()], np.float64).reshape(g.shape); planes.append(np.einsum('kij,kj->ki', np.linalg.pinv(A), v))
    d = planes[0] - planes[1]; return np.abs(d[:, 0]), np.hypot(d[:, 1], d[:, 2])


for name in sys.argv[2:]:
    h = np.memmap(folder / f'{name}.f32', np.float32, 'r'); n = int((h.size / 6) ** .5); edges, corner = [], {}; close = np.arange(4, 200) + .5
    for f in range(6):
        for side in range(4):
            t = np.linspace(200, n - 200, 1500); edges.append([cut(h, f, side, t, deep, n) for deep in (0, 8)])
            for end in (0, n):
                t = np.abs(end - close); at = point(f, *[np.array(float(q)) for q in {0: (end, 0), 1: (end, n), 2: (0, end), 3: (n, end)}[side]], n); corner.setdefault(''.join('-+'[int(q > 0)] for q in at), []).append([cut(h, f, side, t, deep, n) for deep in (0, 8)])
    def share(pairs, k):
        a, b = (np.concatenate([p[i][k] for p in pairs]) for i in (0, 1)); real = np.maximum(a, b) > 1e-3 * (a.mean() + b.mean()) + 1e-9; return round(float((a > b)[real].mean()), 3) if real.sum() > 60 else .5
    line = {'field': name, 'step': share(edges, 0), 'bend': share(edges, 1), 'corners': {k: [share(v, 0), share(v, 1)] for k, v in sorted(corner.items())}}
    seam = max(line['step'], line['bend']) > .55 or max(max(v) for v in line['corners'].values()) > .75; bad |= seam; print(json.dumps({**line, 'seam': bool(seam)}))
sys.exit(int(bad))
