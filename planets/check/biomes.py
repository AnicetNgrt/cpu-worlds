"""The plants of a whole planet as a satellite sees them in summer, beside Earth. Needs numpy, pillow and scipy. No game in it: only climate, the plant rule and measured colours.
biomes.py fit <folder with earth.in and earth.out of plants/earth.py> <Blue Marble of July, 5400 x 2700> colours.json    what each kind of plant and bare ground looks like from space
biomes.py map <data> <planet> <level> <program plants/earth> colours.json out.png [Blue Marble]                       two sides of our globe, and two of Earth below"""
import json, pathlib, subprocess, sys, tempfile
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
sys.path.insert(0, str(pathlib.Path(__file__).parent)); sys.path.insert(0, str(pathlib.Path(__file__).parents[1] / 'state'))
from globe import cells
from tile import PLANETS
Image.MAX_IMAGE_PIXELS = None
NAMES = 'needle birch broad evergreen dry_tree hard_shrub cool_grass hot_grass cold_shrub moss desert_bush bare_dry bare_damp bare_cold red_soil'.split()
linear = lambda a: np.where(a < .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4)
screen = lambda b: np.where(b < .0031308, b * 12.92, 1.055 * np.maximum(b, 1e-9) ** (1 / 2.4) - .055)


def rust(h, land, step, warmth, rain):
    """Iron reddens ground that has lain still for long in warm air, where some rain falls: driest sand stays pale, and so do young mountains and what they shed.
    The spread of heights within some 150 km says how still the ground is."""
    near = lambda a: gaussian_filter(np.where(land, a, 0.), 1.5e5 / step) / np.maximum(gaussian_filter(land * 1., 1.5e5 / step), 1e-3)
    spread = np.sqrt(np.maximum(near(h * h) - near(h) ** 2, 0))
    return (np.clip(1.6 - spread / 200, 0, 1) * np.clip((warmth - 287) / 7, 0, 1) * np.clip((rain - 60) / 180, 0, 1))[land]


def shares(place, out, red):
    """What a satellite sees of a place: crowns first, low plants between them, then bare ground, dry, damp, frozen or red."""
    used, kind = out[:, 1], out[:, 3:]
    crowns = kind[:, :5] * [1, 1, 1, 1, .45]; tree = np.minimum(crowns.sum(1), 1); crowns *= (tree / np.maximum(crowns.sum(1), 1e-6))[:, None]
    low = kind[:, 5:].sum(1); seen = (1 - tree) * np.minimum(low, 1); low = kind[:, 5:] * (seen / np.maximum(low, 1e-6))[:, None]
    bare = np.clip(1 - tree - seen, 0, 1); dry = np.clip(1 - 2.5 * used, 0, 1); cold = np.clip((271.15 - place[:, 0]) / 8, 0, 1)
    x = np.column_stack([crowns, low, bare * dry * (1 - cold), bare * (1 - dry) * (1 - cold), bare * cold]); soil = x[:, 10:13] * red[:, None] * [.5, 1, 1]; x[:, 10:13] -= soil
    return np.column_stack([x, soil.sum(1)])


def white(place, month):
    """Share of the ground under snow in a month, 0 is midwinter of the northern half: what falls while it freezes against what thaws, 4 mm for each day and degree. Second: how far snow outlives the summer and turns to ice."""
    warmth, swing, rain, wave = place[:, 0] - 273.15, place[:, 1], place[:, 2] / 12, place[:, 9]; days = 386 / 12; pack = np.zeros(len(place)); least = None
    for m in range(24):
        c = np.cos(2 * np.pi * (m - .7) / 12); t = warmth - swing * c; fall = rain * (1 - wave * c)
        for part in (-3, 0, 3):      # days warmer and colder than the month's mean
            pack += np.where(t + part < 0, fall, 0) / 3; pack = np.maximum(pack - np.maximum(t + part, 0) * 4 * days / 3, 0)
        if m >= 12:
            least = pack if least is None else np.minimum(least, pack)
            south = (m - 12 + 6) % 12; seen = pack if m - 12 == month else (np.zeros(len(place)) if m == 12 else seen); other = pack if south == month else (np.zeros(len(place)) if m == 12 else other)
    now = np.where(place[:, 4] >= 0, seen, other); return now / (now + 15), np.clip(least / 60, 0, 1)


def fit(folder, marble, to):
    from scipy.optimize import nnls
    d = pathlib.Path(folder); place = np.fromfile(d / 'earth.in', '<f4').reshape(-1, 11); out = np.fromfile(d / 'earth.out', '<f4').reshape(len(place), -1)
    h = np.load(d / 'height.npy'); land = h > -9000; rows, cols = land.shape; full = np.zeros((2, rows, cols)); full[:, land] = place[:, [0, 2]].T
    y = linear(np.asarray(Image.open(marble).convert('RGB').resize((cols, rows), Image.BOX)) / 255)[land]
    # A kind that Earth has little of keeps near the colour of its nearest relative.
    guess = linear(np.array([(24, 44, 14), (40, 56, 26), (37, 52, 27), (36, 50, 28), (72, 76, 40), (86, 80, 54), (92, 86, 53), (110, 98, 58), (80, 80, 62), (88, 88, 70), (150, 126, 92), (190, 158, 118), (100, 90, 64), (125, 120, 110), (160, 100, 60)]) / 255)
    x = shares(place, out, rust(h, land, 2.0e7 / rows, *full)); ok = (y.min(1) < .35) & (np.abs(place[:, 4]) < 1.2); w = np.cos(place[ok, 4]) ** .5; hold = np.sqrt(.04 * (w ** 2).sum())
    a = np.vstack([x[ok] * w[:, None], hold * np.eye(len(NAMES))]); c = np.array([nnls(a, np.append(y[ok, k] * w, hold * guess[:, k]))[0] for k in range(3)]).T
    e = x[ok] @ c - y[ok]; print('explained of the differences between places, red green blue:', (1 - (e ** 2).sum(0) / ((y[ok] - y[ok].mean(0)) ** 2).sum(0)).round(2))
    for n, q, s in zip(NAMES, c, x[ok].mean(0)): print(f'{n:12} {100 * s:4.0f}% of the land', (255 * screen(q)).round().astype(int))
    json.dump(dict(zip(NAMES, c.tolist())), open(to, 'w'), indent=1)


def sight(lon, lat, size):
    s = (np.arange(size) + .5) / size * 2.1 - 1.05; x, y = np.meshgrid(s, -s); r2 = x * x + y * y; on = r2 < 1; z = np.sqrt(np.where(on, 1 - r2, 1)); lo, la = np.radians([lon, lat])
    out = np.array([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)]); east = np.array([-np.sin(lo), np.cos(lo), 0]); up = np.cross(out, east)
    d = x[..., None] * east + y[..., None] * up + z[..., None] * out
    return d / np.linalg.norm(d, axis=-1, keepdims=True), on, z


def globe(data, planet, level, rule, colour, lon, lat, size):
    n = 256 << level; get = lambda k: np.memmap(f'{data}/{planet}/{level}/{k}.f32', '<f4', 'r'); d, on, z = sight(lon, lat, size); at = cells(d, n)
    has = lambda k: pathlib.Path(f'{data}/{planet}/{level}/{k}.f32').exists(); h, water = get('ground')[at], get('water')[at] if has('water') else np.where(get('ground')[at] < 0, 1, 0); land = on & (water < .3) & (h > 0)
    step = 2.1 * PLANETS[planet] / size; gy, gx = np.gradient(np.where(on, np.maximum(h, 0), 0), step); slope = np.hypot(gx, gy)
    zero = np.zeros(at.shape); pick = lambda k, other: get(k)[at] if has(k) else zero + other
    place = np.stack([pick('warmth', 0), pick('warmth_swing', 8), pick('rain', 0), pick('sunlight', 200), np.arcsin(np.clip(d[..., 2], -1, 1)), 1.1 * (1 - np.clip((slope - .1) / .5, 0, 1)), slope, zero, zero, pick('rain_swing', 0), zero + 1e9], -1)[land].astype('<f4')
    with tempfile.TemporaryDirectory() as t:
        place.tofile(f'{t}/in'); subprocess.run([rule, f'{t}/in', f'{t}/out', '41', '386', '1e5'], check=True); out = np.fromfile(f'{t}/out', '<f4').reshape(len(place), -1)
    c = np.array([colour[k] for k in NAMES]); seen = shares(place, out, rust(h, land, step, pick('warmth', 0), pick('rain', 0))); im = np.zeros((*at.shape, 3)); im[land] = seen @ c
    snow, ice = white(place, 6); ice = np.maximum(ice, np.clip((pick('ice', 0)[land] - 5) / 50, 0, 1)); snow = np.maximum(snow * (1 - .7 * seen[:, :4].sum(1)), ice)[:, None]; im[land] = im[land] * (1 - snow) + snow * [.78, .81, .84]
    deep = np.clip(-h / 200, 0, 1)[..., None]; im = np.where((on & ~land)[..., None], np.array([.010, .040, .075]) * (1 - deep) + np.array([.003, .010, .040]) * deep, im)
    k = 12; lit = np.clip((k * (gx + gy) + 1) / np.sqrt((k * gx) ** 2 + (k * gy) ** 2 + 1), .35, 1.5); im = np.where(land[..., None], im * lit[..., None], im)
    w = z[land]; print(f'{lon:4} E {lat:3} N:', ', '.join(f'{a} {100 * s:.0f}%' for a, s in zip(NAMES, (seen * w[:, None]).sum(0) / w.sum()) if s > .005))
    return np.where(on[..., None], im, 0)


def earth(marble, lon, lat, size):
    a = linear(np.asarray(Image.open(marble).convert('RGB')) / 255); d, on, _ = sight(lon, lat, size); rows, cols = a.shape[:2]
    y = np.clip(((.5 - np.arcsin(d[..., 2]) / np.pi) * rows).astype(int), 0, rows - 1); x = ((np.arctan2(d[..., 1], d[..., 0]) / (2 * np.pi) + .5) * cols).astype(int) % cols
    return np.where(on[..., None], a[y, x], 0)


if __name__ == '__main__':
    if sys.argv[1] == 'fit': fit(*sys.argv[2:])
    else:
        data, planet, level, rule, colours, to, *marble = sys.argv[2:]; colour = json.load(open(colours)); views = [(0, 20), (120, 20), (240, 20)]
        rows = [np.hstack([globe(data, planet, int(level), rule, colour, *v, 1000) for v in views])]
        if marble: rows.append(np.hstack([earth(marble[0], *v, 1000) for v in ((20, 10), (-90, 25), (110, 20))]))
        Image.fromarray(np.uint8(255 * np.clip(screen(np.vstack(rows)), 0, 1).round(4))).save(to)
