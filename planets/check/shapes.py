"""Bare grey land, ours beside a real range, to be judged blind by its shape alone. Needs numpy, scipy, rasterio, Pillow. Runs on a VM.
shapes.py OURS.f32 SIDE CELL WIDTH OUT KEY [COUNT [OLD_KEYS...]]    OURS: a square of heights in metres, CELL metres a cell. WIDTH: metres across each picture. OLD_KEYS: take the real places of earlier tests, each once
shapes.py numbers OURS.f32 SIDE CELL WIDTH    the numbers alone, for 24 such places of ours and 48 real ones. Ends with 1 if ours are outside what real land has
Both have the same cells, light and size, are turned and mirrored by chance, and are alike in relief and in their share of flat ground, so that neither gives the answer away. Shapes under four cells are taken out of both, so that sharpness and the faint grid of the maps do not either. Slopes are not matched, only printed, from the land before smoothing. KEY says on which side ours is.
Real land, see docs/THIRD-PARTY.md: Copernicus GLO-30 for cells of 60 m and more, the USGS 10 m land for finer ones."""
import heapq, json, math, os, pathlib, random, sys
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor
import numpy as np
import rasterio
from PIL import Image
from rasterio.enums import Resampling
from rasterio.transform import from_origin
from rasterio.vrt import WarpedVRT
from scipy.ndimage import gaussian_filter, maximum_filter

os.environ.update(GDAL_DISABLE_READDIR_ON_OPEN='EMPTY_DIR', AWS_NO_SIGN_REQUEST='YES', GDAL_HTTP_MAX_RETRY='4', GDAL_HTTP_TIMEOUT='60')
WIDE = {  # south, north, west, east: dry or young ranges, as beside the gulf
    'Andes of Mendoza': (-34, -31, -70.6, -69.2), 'Andes of Copiapo': (-29.5, -27, -70, -69), 'Southern Alps': (-44.4, -43, 169.2, 171.4),
    'Hajar': (22.9, 23.6, 56.8, 58.6), 'High Atlas': (30.8, 31.8, -8.6, -6), 'Alborz': (35.9, 36.5, 50.6, 53), 'Tian Shan': (41.4, 42.6, 77, 80), 'Hindu Kush': (35, 36.5, 69.5, 72.5)}
FINE = {  # wild land, so without roads, mines and dams
    'Sierra Nevada': (36.4, 37.2, -118.7, -118.35), 'Panamint': (36, 36.6, -117.2, -117), 'Sangre de Cristo': (37.75, 38.2, -105.7, -105.45), 'North Cascades': (48.5, 48.95, -121.5, -120.9), 'Wind River': (42.8, 43.4, -109.8, -109.4),
    'Teton': (43.6, 43.95, -110.9, -110.75), 'Olympic': (47.6, 47.9, -123.7, -123.25), 'San Juan': (37.45, 37.7, -107.7, -107.1), 'Salmon River': (44.6, 45.4, -115.2, -114.7), 'Ruby': (40.45, 40.75, -115.5, -115.3)}
SHOWN = 960
chance = random.SystemRandom()


def real(lat, lon, n, cell):
    out = np.full((n, n), np.nan, 'f4')
    half, where = n * cell / 2, f'+proj=aeqd +lat_0={lat} +lon_0={lon} +datum=WGS84'
    dy = half * 1.5 / 111000
    dx = dy / math.cos(math.radians(lat))
    for la in range(math.floor(lat - dy), math.floor(lat + dy) + 1):
        for lo in range(math.floor(lon - dx), math.floor(lon + dx) + 1):
            if RANGES is WIDE:
                t = f"Copernicus_DSM_COG_10_{'N' if la >= 0 else 'S'}{abs(la):02d}_00_{'E' if lo >= 0 else 'W'}{abs(lo):03d}_00_DEM"
                t = f'copernicus-dem-30m.s3.amazonaws.com/{t}/{t}.tif'
            else:
                t = f'n{la + 1:02d}w{-lo:03d}'  # named by the north-west corner
                t = f'prd-tnm.s3.amazonaws.com/StagedProducts/Elevation/13/TIFF/current/{t}/USGS_13_{t}.tif'
            try:
                with rasterio.open(f'/vsicurl/https://{t}') as d, WarpedVRT(d, crs=where, transform=from_origin(-half, half, cell, cell), width=n, height=n, resampling=Resampling.average, nodata=-9999) as v:
                    a = v.read(1)
            except rasterio.errors.RasterioIOError:
                continue
            fresh = (a > -9000) & np.isnan(out)
            out[fresh] = a[fresh]
    return out


def nature(h, cell):  # relief, share of flat ground; None where there is a hole, sea or a plain
    if np.isnan(h).any() or (h <= 1).mean() > .02: return
    relief, flat = float(np.ptp(np.percentile(h, (5, 95)))), float((slopes(h, cell) < 3).mean())
    return (relief, flat) if relief > WIDTH / 100 and flat < .5 else None


def alike(a, b):
    return b and max(a[0] / b[0], b[0] / a[0]) < 1.4 and abs(a[1] - b[1]) < .12


def anywhere():
    for _ in range(300):
        name = chance.choice(list(RANGES)); s, t, w, e = RANGES[name]
        yield name, round(chance.uniform(s, t), 3), round(chance.uniform(w, e), 3)


def known():
    return chance.sample(old, len(old))


def pair(job):
    i, (y, x), ours_left = job
    a = np.array(ours[y:y + n, x:x + n])
    rough, whole = nature(a[::4, ::4], 4 * cell), nature(a, cell)
    for name, lat, lon in known() if old else anywhere():
        if (not rough or alike(rough, nature(real(lat, lon, n // 4, 4 * cell), 4 * cell))) and alike(whole, nature(b := real(lat, lon, n, cell), cell)) and (name, lat, lon) not in used: used.add((name, lat, lon)); break
    else:
        return print(i, 'nothing real is like it', whole, flush=True)
    sheet = Image.new('L', (2 * SHOWN + 16, SHOWN), 255)
    for h, left in ((a, ours_left), (b, not ours_left)):
        sheet.paste(picture(turned(h), cell), (0 if left else SHOWN + 16, 0))
    sheet.save(out / f'{i:02d}.jpg', quality=93)
    row = {who: {'relief m': round(nature(h, cell)[0]), 'flat': round(nature(h, cell)[1], 2), **{k: round(v, 3) for k, v in job.result().items()}} for who, h, job in [(who, h, crunch.submit(numbers, h, cell)) for who, h in (('ours', a), ('real', b))]}
    print(i, name, row, flush=True)
    return f'{i:02d}', {'ours': 'left' if ours_left else 'right', 'ours from cell': [int(x), int(y)], 'range': f'{name} {lat},{lon}', 'numbers': row}


def slopes(h, cell):
    y, x = np.gradient(h, cell)
    return np.degrees(np.arctan(np.hypot(x, y)))


def picture(h, cell):
    k, h = SHOWN / len(h), gaussian_filter(h, 1.5)
    h = np.asarray(Image.fromarray(h.astype('f4')).resize((SHOWN, SHOWN), Image.BICUBIC))
    y, x = np.gradient(h, cell / k)
    sun = (-.61, -.61, .5)  # low light from the upper left
    lit = (-x * sun[0] - y * sun[1] + sun[2]) / np.sqrt(x * x + y * y + 1)
    return Image.fromarray((255 * np.clip(.06 + .88 * np.clip(lit, 0, 1), 0, 1) ** (1 / 1.8)).astype('u1'))


def flow(h):
    """Where the water of each cell of a square runs when hollows fill up first: the height it rises to, the next cell, cells from the edge inwards, and how many cells drain through each."""
    m = len(h); low, full, into, order = h.ravel().tolist(), [None] * (m * m), [-1] * (m * m), []
    todo = [(low[i], i) for i in range(m * m) if i % m in (0, m - 1) or i // m in (0, m - 1)]
    for z, i in todo: full[i] = z
    heapq.heapify(todo)
    while todo:
        z, i = heapq.heappop(todo); order.append(i)
        for j in (i - 1, i + 1, i - m, i + m, i - m - 1, i - m + 1, i + m - 1, i + m + 1):
            if 0 <= j < m * m and abs(j % m - i % m) < 2 and full[j] is None: full[j] = max(low[j], z); into[j] = i; heapq.heappush(todo, (full[j], j))
    drains = [1] * (m * m)
    for i in reversed(order):
        if into[i] >= 0: drains[into[i]] += drains[i]
    return full, into, order, drains


def longest_valley(h, cell):
    """Km of the longest way of water that no hollow deeper than a fiftieth of the relief breaks. Counted where at least a thousandth of the square drains."""
    m = len(h) // 2; h = h.reshape(m, 2, m, 2).mean((1, 3)); limit = np.ptp(np.percentile(h, (5, 95))) / 50
    low, (full, into, order, drains), way = h.ravel().tolist(), flow(h), [0.] * (m * m)
    for i in order:
        if into[i] >= 0 and full[i] - low[i] <= limit: way[i] = way[into[i]] + (1 if abs(i - into[i]) in (1, m) else math.sqrt(2))
    return max(w for w, d in zip(way, drains) if d >= m * m / 1000) * 2 * cell / 1000


def relief_by_size(h, cell):
    """How the slope is shared out between shapes of each width, in %, of all from 3 to 400 cells wide."""
    m = len(h); y, x = np.mgrid[:m, :m]; plane = np.c_[y.ravel(), x.ravel(), np.ones(m * m)]
    level = h - (plane @ np.linalg.lstsq(plane, h.ravel(), rcond=None)[0]).reshape(m, m)
    per = np.hypot(np.fft.fftfreq(m)[:, None], np.fft.fftfreq(m)[None])  # waves in a cell
    power = np.abs(np.fft.fft2(level * np.hanning(m)[:, None] * np.hanning(m))) ** 2 * per ** 2
    whole = power[(per > 1 / 400) & (per < .32)].sum()
    return {f'% of slope in {w * cell:g}-{2 * w * cell:g} m': float(100 * power[(per < 1 / w) & (per >= .5 / w)].sum() / whole) for w in (3.125, 6.25, 12.5, 25, 50)}


def lines(h, cell):
    """Streams and crests, on the land as the pictures show it. A bend is the height missing to the ground four cells around, as a share of the mean slope."""
    s, m, edge = gaussian_filter(h, 1.5), len(h), slice(24, -24)
    y, x = np.gradient(s, cell); steep = np.hypot(x, y).mean()
    (yy, yx), (_, xx) = np.gradient(y, cell), np.gradient(x, cell)
    along = x * x + y * y + 1e-9; hollow = (xx * y * y - 2 * yx * x * y + yy * x * x) / (along * np.sqrt(1 + along)) * cell  # how sharply the contour lines turn
    streams, crests = (np.array(flow(g)[3]).reshape(m, m)[edge, edge] >= least for g, least in ((s, 200), (-s, 400)))
    soft = gaussian_filter(h, 2); bend = ((sum(np.roll(soft, 4 * t, a) for t in (1, -1) for a in (0, 1)) / 4 - soft) / (4 * cell) / steep)[edge, edge]
    fine = gaussian_filter(h, 1.5) - gaussian_filter(h, 6); fy, fx = np.gradient(fine)
    return {'streams, km in a km2': float(streams.mean() * 1.2 / cell * 1000), 'share of streams in a groove': float((maximum_filter(hollow, 3)[edge, edge] > .064)[streams].mean()),
            'bend of crests': float(np.median(-bend[crests])), 'bend of stream beds': float(np.median(bend[streams])), 'bend anywhere': float(np.abs(bend).mean()),
            'slopes along the 8 grid ways': float((np.cos(8 * np.arctan2(fy, fx)) * (fx * fx + fy * fy)).sum() / (fx * fx + fy * fy).sum())}  # 0 where no way is preferred


def numbers(h, cell):
    h = h.astype('f8'); s, inner = slopes(h, cell), h[1:-1, 1:-1]
    off = inner - (h[:-2, 1:-1] + h[2:, 1:-1] + h[1:-1, :-2] + h[1:-1, 2:]) / 4
    floor = (s < 5) & (h < gaussian_filter(h, len(h) / 16))  # nearly flat and lower than the land around it
    return {'share of flat valley floor': float(floor.mean()), 'longest unbroken valley, km': longest_valley(h, cell), 'mean slope': float(s.mean()), 'steepest twentieth': float(np.percentile(s, 95)), 'share of 40 to 46 degrees': float(((s > 40) & (s < 46)).mean()), 'share over 50 degrees': float((s > 50).mean()),
            'rough from cell to cell': float(np.abs(off).mean() / cell / np.tan(np.radians(s)).mean()), **relief_by_size(h, cell), **lines(h, cell)}  # rough: height of a cell against its four neighbours, as a share of the slope


def compare(places):
    def one(_):
        while True:
            s, t, w, e = RANGES[chance.choice(list(RANGES))]
            if nature(h := real(chance.uniform(s, t), chance.uniform(w, e), n, cell), cell): return h
    with ThreadPoolExecutor(8) as pool: there = list(pool.map(one, range(48)))
    here, wrong = [np.array(ours[y:y + n, x:x + n]) for y, x in chance.sample(places, min(len(places), 24))], 0
    with ProcessPoolExecutor() as pool: here, there = (list(pool.map(numbers, squares, [cell] * len(squares))) for squares in (here, there))
    print(f'{len(here)} places of ours, {len(there)} real ones, {WIDTH / 1000:g} km wide, {cell:g} m a cell. BROKEN: our middle is outside nine in ten real places. off: outside nine in ten middles of {len(here)} real places')
    for k in here[0]:
        a, b = np.median([v[k] for v in here]), np.array([v[k] for v in there]); lo, hi = np.percentile(b, (5, 95))
        few, many = np.percentile(np.median(np.random.default_rng(1).choice(b, (2000, len(here))), 1), (5, 95)); bad = not lo <= a <= hi; wrong += bad
        print(f"{'BROKEN' if bad else 'fine' if few <= a <= many else 'off':8}{k:32}ours {a:7.3f}   real {np.median(b):7.3f}, middles {few:.3f} to {many:.3f}, places {lo:.3f} to {hi:.3f}")
    return wrong > 0


def turned(h):
    h = np.rot90(h, chance.randrange(4))
    return h[:, ::-1] if chance.random() < .5 else h


if __name__ == '__main__':
    alone = sys.argv[1:2] == ['numbers']
    if len(sys.argv) < (6 if alone else 7): sys.exit(__doc__)
    path, side, cell, WIDTH = sys.argv[1 + alone:5 + alone]
    side, cell, WIDTH = int(side), float(cell), float(WIDTH)
    ours, n, RANGES = np.memmap(path, '<f4', 'r').reshape(side, side), round(WIDTH / cell), WIDE if cell >= 60 else FINE
    spots = [(y, x) for y in range(n // 4, side - n - n // 4 + 1, n // 2) for x in range(n // 4, side - n - n // 4 + 1, n // 2) if nature(np.array(ours[y:y + n, x:x + n]), cell)]
    if alone: sys.exit(compare(spots))
    out, key, count = pathlib.Path(sys.argv[5]), pathlib.Path(sys.argv[6]), int(sys.argv[7]) if len(sys.argv) > 7 else 12
    out.mkdir(parents=True, exist_ok=True)
    old, used = [(name, *map(float, at.split(','))) for f in sys.argv[8:] for r in json.loads(pathlib.Path(f).read_text()).values() for name, at in [r['range'].rsplit(' ', 1)]], set()
    chance.shuffle(spots)
    apart = []
    for y, x in spots:
        if all(abs(y - a) >= n or abs(x - b) >= n for a, b in apart): apart.append((y, x))
    apart += [p for p in spots if p not in apart]  # then those that share up to half of their land with another
    with ProcessPoolExecutor() as crunch, ThreadPoolExecutor(8) as pool: found = dict(filter(None, pool.map(pair, zip(range(1, count + 1), apart, chance.sample(([True, False] * count)[:count], count)))))
    key.write_text(json.dumps(found, indent=1))
    print(f'{len(found)} sheets of {WIDTH / 1000:g} km, from {len(spots)} places of ours')
