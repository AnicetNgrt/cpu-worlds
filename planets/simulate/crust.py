"""Looks at simulated crust: a map of the whole planet beside Earth, and the numbers that must agree with physics.
crust.py <data> <level> out.png [earth.tif]     earth.tif: ETOPO 2022 bedrock, 60 arc-seconds, from NOAA"""
import pathlib, sys
import numpy as np
from PIL import Image
sys.path.insert(0, str(pathlib.Path(__file__).parents[1] / 'check'))
import globe

W, H = 1600, 800
RELIEF = np.array([[-11000, 8, 16, 48], [-6000, 18, 44, 92], [-4000, 38, 82, 140], [-2500, 78, 130, 180], [-200, 150, 196, 216], [-1, 180, 214, 222],
                   [0, 92, 128, 78], [400, 132, 150, 92], [1200, 176, 164, 112], [2500, 150, 118, 84], [4000, 190, 180, 174], [7000, 250, 250, 250]], float)
ROCKS = np.zeros((256, 3), np.uint8)
ROCKS[1:12] = [[230, 120, 130], [70, 70, 100], [190, 90, 160], [120, 150, 110], [90, 110, 130], [235, 200, 110], [140, 120, 90], [150, 210, 230], [200, 150, 80], [255, 255, 255], [200, 70, 50]]


def equal_area(field, n):  # every pixel shows the same area
    y, x = np.mgrid[0:H, 0:W]; z = 1 - 2 * (y + .5) / H; lon = (x + .5) / W * 2 * np.pi - np.pi; c = np.sqrt(1 - z * z)
    return field[globe.cells(np.stack([c * np.cos(lon), c * np.sin(lon), z], -1), n)]


def relief(h):
    rgb = np.stack([np.interp(h, RELIEF[:, 0], RELIEF[:, i]) for i in (1, 2, 3)], -1); gy, gx = np.gradient(h)
    return np.uint8(np.clip(rgb * np.clip(1 + 9e-4 * (gx + gy), .55, 1.4)[..., None], 0, 255))


def ramp(v, lo, hi):
    t = np.clip((v - lo) / (hi - lo), 0, 1); return np.uint8(255 * np.stack([t ** .6, t ** 1.3, .35 + .3 * np.sin(3 * t)], -1))


def spread(curves):  # how much of each planet lies at each height
    import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
    fig, ax = plt.subplots(figsize=(W / 100, H / 100), dpi=100)
    for name, h, share, colour in curves:
        bars, edge = np.histogram(h, np.arange(-10000, 9001, 200), weights=share); ax.plot((edge[1:] + edge[:-1]) / 2, 100 * bars, color=colour, lw=3)
        at = np.argmax(bars * (edge[1:] > 0) if name == 'Earth' else bars * (edge[1:] <= 0)); ax.annotate(name, (edge[at] + 100, 100 * bars[at]), (8, 8), textcoords='offset points', color=colour, fontsize=20)
    ax.axvline(0, color='#999', lw=1); ax.set_xlabel('height above the sea, m', fontsize=16); ax.set_ylabel('% of the planet per 200 m', fontsize=16); ax.set_ylim(0); ax.tick_params(labelsize=14); ax.spines[['top', 'right']].set_visible(False)
    fig.tight_layout(); fig.canvas.draw(); out = np.asarray(fig.canvas.buffer_rgba())[..., :3].copy(); plt.close(fig); return out


def heights(name, h, share):
    land = h > 0; print(f'{name}: land {100 * share[land].sum():.1f}%, mean {(h * share)[land].sum() / share[land].sum():.0f} m, {100 * share[h > 1000].sum() / share[land].sum():.0f}% of it above 1 km and {100 * share[h > 2000].sum() / share[land].sum():.0f}% above 2 km, sea {-(h * share)[~land].sum() / share[~land].sum():.0f} m, highest {h.max():.0f}, deepest {h.min():.0f}')
    bars, edge = np.histogram(h, np.arange(-10000, 8001, 500), weights=share); print('  share of the planet per 500 m:', ' '.join(f'{int(e)}:{100 * b:.1f}' for e, b in zip(edge, bars) if b > 5e-4))


if __name__ == '__main__':
    data, level, out, *earth = sys.argv[1:]; n = 256 << int(level)
    field = lambda f: np.fromfile(f'{data}/pelagos/{level}/{f}.f32', '<f4')
    q = np.tan(np.pi / 4 * ((2 * np.arange(n) + 1) / n - 1)); share = (1 + q[None] ** 2) * (1 + q[:, None] ** 2) / (1 + q[None] ** 2 + q[:, None] ** 2) ** 1.5; share = np.tile(share.ravel() / share.sum() / 6, 6)
    h, light, age, crust = (field(f) for f in ('ground_start', 'continent', 'crust_age', 'crust'))
    heights('Pelagos', h, share)
    for a, b in ((0, 5), (5, 20), (20, 40), (40, 70), (70, 100), (100, 150), (150, 250)):
        m = (light < .05) & (age >= a * 1e6) & (age < b * 1e6) & (crust < 9000)
        if m.any(): t = (a + b) / 2; print(f'  sea floor {a}-{b} million years: {100 * share[m].sum():.1f}% of the planet, depth {-(h * share)[m].sum() / share[m].sum():.0f} m')
    old = np.where(equal_area(light, n) > .5, 1, equal_area(age, n) / 2.5e8)
    rows = [np.hstack([relief(equal_area(h, n)), ramp(old, 0, 1)]), np.hstack([ramp(np.log10(np.maximum(1e-7, equal_area(field('uplift'), n))), -6, -2.7), ROCKS[equal_area(field('rock'), n).astype(int)]])]
    if earth:
        from osgeo import gdal
        e = gdal.Open(earth[0]).ReadAsArray(buf_xsize=5400, buf_ysize=2700).astype(float); lat = np.pi / 2 - (np.arange(2700) + .5) / 2700 * np.pi
        es = np.repeat(np.cos(lat) / np.cos(lat).sum() / 5400, 5400); heights('Earth', e.ravel(), es)
        y = np.clip(((np.pi / 2 - np.arcsin(1 - 2 * (np.arange(H) + .5) / H)) / np.pi * 2700).astype(int), 0, 2699); x = ((np.arange(W) + .5) / W * 5400).astype(int)
        rows.insert(0, np.hstack([relief(e[np.ix_(y, x)]), spread([('Earth', e.ravel(), es, '#2a78b8'), ('Pelagos', h, share, '#d0552b')])]))
    Image.fromarray(np.vstack(rows)).save(out)
