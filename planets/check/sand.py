"""Measures dune fields, real and simulated alike, and shows them in grey side by side. Needs numpy, scipy and pillow.
sand.py out.png <cell in metres> a.f32 b.f32 [- <cell> c.f32 d.f32 ...]   square fields of float32 heights, rows from south to north; one row of pictures per group
spacing: 1 / median wave number of the height variance. height: 2 sqrt(2) standard deviations. defects: ends of crest lines per length of crest."""
import sys
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd
from shade import shade


def measure(h, cell):
    n = len(h); h = h - np.median(h); h = h - nd.gaussian_filter(h, n / 5, mode='nearest')
    w = np.hanning(n); p = np.abs(np.fft.fft2(h * w[:, None] * w)) ** 2; f = np.fft.fftfreq(n, cell); k = np.hypot(f[:, None], f).ravel(); o = np.argsort(k)
    e = np.cumsum(p.ravel()[o]); spacing = 1 / k[o][np.searchsorted(e, e[-1] / 2)]; small = e[-1] - e[np.searchsorted(k[o], 4 / spacing)]
    gy, gx = np.gradient(h, cell); slope = np.degrees(np.arctan(np.hypot(gx, gy)))
    s = nd.gaussian_filter(h, max(1, spacing / cell / 14)); sy, sx = np.gradient(s); xy, xx = np.gradient(sx); yy, _ = np.gradient(sy)
    a = 0.5 * np.arctan2(2 * xy, xx - yy); m, d = (xx + yy) / 2, np.hypot((xx - yy) / 2, xy); low = m - d; a = a + np.pi / 2  # direction across the crest and the bend there
    c, t = np.cos(a), np.sin(a); y, x = np.mgrid[:n, :n]; side = [nd.map_coordinates(s, [y + q * t, x + q * c], order=1, mode='nearest') for q in (1, -1)]
    crest = (s >= side[0]) & (s >= side[1]) & (low < 0.25 * np.percentile(low, 2)) & (s > nd.gaussian_filter(s, spacing / cell / 2))
    label, count = nd.label(crest, np.ones((3, 3))); size = np.bincount(label.ravel())[1:]; long = size > spacing / cell / 4
    length = size[long].sum() * cell * 1.1; relief = nd.maximum_filter(h, int(spacing / cell)) - nd.minimum_filter(h, int(spacing / cell)); top = relief[(label > 0) & np.r_[False, long][label]]
    return {'spacing m': spacing, 'height m': 2 * np.sqrt(2) * h.std(), 'height / 0.0677 spacing^0.81': 2 * np.sqrt(2) * h.std() / (0.0677 * spacing ** 0.8098),
            'steepest 1% deg': np.percentile(slope, 99), 'median slope deg': np.median(slope), 'share over 28 deg %': 100 * (slope > 28).mean(), 'skew': ((h - h.mean()) ** 3).mean() / h.std() ** 3,
            'crest length / spacing': length / max(1, long.sum()) / spacing, 'defects per spacing of crest': spacing * long.sum() / length, 'spread of heights': top.std() / top.mean(), 'variance in waves under spacing/4 %': 100 * small / e[-1]}


if __name__ == '__main__':
    rows, names, numbers = [], [], []
    for group in ' '.join(sys.argv[2:]).split(' - '):
        cell, *files = group.split(); cell = float(cell); row = []
        for f in files:
            h = np.fromfile(f, '<f4').astype(float); n = int(len(h) ** 0.5); h = h.reshape(n, n); names.append(f.split('/')[-1][:-4]); numbers.append(measure(h, cell))
            im = Image.fromarray(shade(h, cell)[:512, :512]); ImageDraw.Draw(im).text((6, 496), f'{names[-1]}  {512 * cell / 1000:.3g} km', fill=0); row.append(np.array(im)); row.append(np.full((512, 6), 255, np.uint8))
        rows.append(np.hstack(row))
    wide = max(r.shape[1] for r in rows); Image.fromarray(np.vstack([np.pad(r, ((0, 6), (0, wide - r.shape[1])), constant_values=255) for r in rows])).save(sys.argv[1])
    print(' ' * 38 + ''.join(f'{x[:12]:>13}' for x in names))
    for key in numbers[0]:
        print(f'{key:38}' + ''.join(f'{m[key]:13.3g}' for m in numbers))
