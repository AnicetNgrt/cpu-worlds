"""Do the pieces of a World fit together? joins.py <data>/<planet>/<level> [field ...]
Height: the step from one cell to the next across the edge of two pieces, beside the steps two cells further in on both sides. The same size means nobody sees the edge.
Water: what runs from a cell of one piece to a cell of another, and how much of it the other one knew of. Lost water means a river that ends at an edge: `leaks` has each pair of pieces with its m3/s and the cell where most of it goes, lost_share is all of it against what reaches the sea.
Every other field that is named: `seams` has those whose mean step across the edges is more than 1.5 times that inside and more than a hundredth of the spread of the field."""
import json, pathlib, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

DX, DY = (1, 1, 0, -1, -1, -1, 0, 1), (0, 1, 1, 1, 0, -1, -1, -1)  # as Grid::DX and DY

def main(folder, *names):
    folder = pathlib.Path(folder); n = 256 << int(folder.name)
    get = lambda name: np.memmap(folder / f'{name}.f32', '<f4', 'r').reshape(6, n, n); piece = get('piece')
    ground, flow, way = get('ground'), get('discharge'), get('drains_to'); edge, inside, places = [], [], []; sent = known = sea = 0.0; worst = []
    for f in range(6):
        p = np.asarray(piece[f])
        if not p.any(): continue
        g = np.asarray(ground[f])
        for axis in (0, 1):
            low, high = (p[:-1], p[1:]) if axis == 0 else (p[:, :-1], p[:, 1:]); y, x = np.nonzero((low != high) & (low > 0) & (high > 0))
            z = [g[(np.clip(y + i, 0, n - 1), x) if axis == 0 else (y, np.clip(x + i, 0, n - 1))] for i in range(-2, 4)]; land = np.min(z, axis=0) > 0
            places.append(np.array([((f * n + (np.clip(y + i, 0, n - 1) if axis == 0 else y)) * n + (x if axis == 0 else np.clip(x + i, 0, n - 1)))[land] for i in range(-2, 4)]))
            edge.append(np.abs(z[3] - z[2])[land]); inside.append((np.abs(z[1] - z[0]) + np.abs(z[5] - z[4]))[land] / 2)
        q, d = np.asarray(flow[f]), np.asarray(way[f]); y, x = np.nonzero((q > 1) & (d < 8)); k = d[y, x].astype(int); v, u = y + np.array(DY)[k], x + np.array(DX)[k]; ok = (v >= 0) & (u >= 0) & (v < n) & (u < n); y, x, v, u = y[ok], x[ok], v[ok], u[ok]
        ends = (q[y, x] > 0) & (g[v, u] <= 0) & (g[y, x] > 0); sea += float(q[y, x][ends].sum())
        a, b = p[y, x], p[v, u]; over = (a != b) & (a > 0) & (b > 0) & (g[v, u] > 0); qa, qb = q[y[over], x[over]], q[v[over], u[over]]
        sent += float(qa.sum()); known += float(qa[qb >= 0.999 * qa].sum()); worst += [(float(l), int(a[over][i]), int(b[over][i]), f, int(x[over][i]), int(y[over][i])) for i, l in enumerate(np.where(qb >= 0.999 * qa, 0, qa)) if l > 0]
    edge, inside = np.concatenate(edge), np.concatenate(inside); rank = lambda v: [round(float(np.percentile(v, k)), 1) for k in (50, 95, 99.9)]; leaks = {}
    for l, a, b, *cell in sorted(worst, reverse=True): leaks.setdefault(f'{a} to {b}', [0.0, cell])[0] += l
    places = np.concatenate(places, 1); seams = {}
    def seam(name):
        h = np.memmap(folder / f'{name}.f32', '<f4', 'r'); v = np.asarray(h[places.ravel()], np.float64).reshape(places.shape); return float(np.abs(v[3] - v[2]).mean()), float((np.abs(v[1] - v[0]) + np.abs(v[5] - v[4])).mean() / 2), float(np.asarray(h[::997], np.float64).std())
    with ThreadPoolExecutor(8) as pool:
        for name, (across, beside, spread) in zip(names, pool.map(seam, names)):
            if across > 1.5 * beside and across > 0.01 * spread: seams[name] = [float(f'{across:.3g}'), float(f'{beside:.3g}')]
    print(json.dumps(dict(seams=seams, edge_cells=len(edge), step_at_edge=rank(edge), step_inside=rank(inside), crosses_m3s=round(sent), lost_m3s=round(sent - known), sea_m3s=round(sea), lost_share=round((sent - known) / max(sea, 1), 5), leaks={k: [round(w), *c] for k, (w, c) in sorted(leaks.items(), key=lambda t: -t[1][0]) if w >= 1})))

if __name__ == '__main__': main(*sys.argv[1:])
