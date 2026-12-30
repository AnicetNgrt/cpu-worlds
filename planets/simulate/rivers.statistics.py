"""Shape of a river network in numbers, for our worlds and for real land alike. Needs numpy.
rivers.statistics.py <data> <planet> <level>   Real land: put its heights in ground_start, no uplift, and run rivers for 0 years.
Real basins: Hack 0.5 to 0.7, branching 3 to 5, length ratio 1.5 to 3, area ratio 3 to 6, concavity 0.4 to 0.6."""
import pathlib, sys
import numpy as np
sys.path.insert(0, str(pathlib.Path(__file__).parents[1] / 'state'))
from tile import PLANETS


def main():
    data, planet, level = sys.argv[1:4]
    n = 256 << int(level); cell = np.pi / 2 * PLANETS[planet] / n
    f = lambda k, t='<f4': np.fromfile(f'{data}/{planet}/{level}/{k}.f32', t)
    z, water, to, area = f('ground'), f('water'), f('receiver', '<u4').astype(np.int64), f('catchment')
    land = np.flatnonzero(area > 0); a = 2.0 ** area; me = np.arange(z.size)
    order = land[np.argsort(area[land], kind='stable')]  # upstream first
    flows = to[land] != land

    # direction over 6 and 24 cells downstream, inside one face, against the axes of the grid
    big = land[a[land] > 20 * cell ** 2]; far = big
    for steps in range(1, 25):
        far = to[far]
        if steps not in (6, 24): continue
        on = far // (n * n) == big // (n * n); s, e = big[on], far[on]; dx, dy = e % n - s % n, e // n % n - s // n % n
        t = np.arctan2(dy, dx)[np.hypot(dx, dy) > steps / 2]
        print(f'lean of rivers toward the grid over {steps} cells (0 none, 1 all, below 0 away from it): its 4 sides {np.cos(4 * t).mean():.3f}, its 8 ways {np.cos(8 * t).mean():.3f}')

    # branching: Strahler numbers, in layers from the springs down
    rank = np.ones(z.size, np.int8); long = np.zeros(z.size); left = np.bincount(to[land][flows], minlength=z.size); top = np.zeros(z.size, np.int8); twice = np.zeros(z.size, bool)
    now = land[left[land] == 0]; is_land = np.zeros(z.size, bool); is_land[land] = True
    while now.size:
        rank[now] = np.where(top[now] == 0, 1, top[now] + twice[now]); d = to[now]; go = (d != now) & is_land[d]; s, d = now[go], d[go]
        for v in range(1, 15):
            q = d[rank[s] == v]; u, c = np.unique(q, return_counts=True); up = v > top[u]; same = v == top[u]
            twice[u[up]] = c[up] > 1; twice[u[same]] = True; top[u[up]] = v
        np.maximum.at(long, d, long[s] + cell * 1.2); np.subtract.at(left, d, 1); u = np.unique(d); now = u[left[u] == 0]
    ends = land[~is_land[to[land]] | (to[land] == land) | (rank[to[land]] > rank[land])]  # last cell of each stream
    count = [(rank[ends] == v).sum() for v in range(1, 15)]; mean_a = [a[ends[rank[ends] == v]].mean() if count[v - 1] else 0 for v in range(1, 15)]; mean_l = [long[ends[rank[ends] == v]].mean() if count[v - 1] else 0 for v in range(1, 15)]
    use = [v for v in range(1, 9) if count[v] > 20]
    ratio = lambda k: np.exp(np.mean([np.log(k[v] / k[v - 1]) for v in use]))
    print(f'branching {1 / ratio(count):.2f}, area ratio {ratio(mean_a):.2f}, length ratio {ratio(mean_l):.2f}, streams {count[:9]}')

    mouth = land[(~is_land[to[land]]) & (a[land] > 50 * cell ** 2)]
    print(f'Hack: length = c * area ^ {np.polyfit(np.log(a[mouth]), np.log(long[mouth]), 1)[0]:.3f}, {mouth.size} basins')
    level_ = z + water; s = land[flows]; s = s[(water[s] == 0) & is_land[to[s]]]
    # the straight way between two cells is about 1.15 cells
    fall = np.maximum(level_[s] - level_[to[s]], 0) / (1.15 * cell); edges = np.arange(np.log2(2 * cell ** 2), np.log2(3000 * cell ** 2)); high = z[s] > 500
    mid = [(e, np.log2(max(np.mean(fall[high & (area[s] >= e) & (area[s] < e + 1)]), 1e-9))) for e in edges if (high & (area[s] >= e) & (area[s] < e + 1)).sum() > 100]
    print(f'concavity above 500 m: {-np.polyfit(*zip(*mid), 1)[0]:.3f}' if len(mid) > 2 else 'concavity: too little high land')
    h = z[land]; print('height of land at 10, 50, 90, 99, 100%:', *np.percentile(h, [10, 50, 90, 99, 100]).round(), 'm. lakes', f'{(water[land] > 0.5).mean():.4f} of land')


main()
