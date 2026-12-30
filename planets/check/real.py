"""Measured land in our own format, so that one renderer and one set of laws reads both. Needs numpy, scipy, GDAL and curl. Runs on a VM.
real.py world <earth|moon|mars> <level> <data>            the whole planet as a World field `ground`
real.py tiles <place> <out folder>                         a place of places.json: its tiles at every level its sources reach
real.py list                                               the places
Downloads go to $REAL (default ~/ref/raw). Sources and licences: docs/THIRD-PARTY.md."""
import concurrent.futures as pool, functools, json, math, os, pathlib, struct, subprocess, sys, urllib.parse
import numpy as np
from osgeo import gdal, osr
from scipy.ndimage import map_coordinates
HERE = pathlib.Path(__file__).parent
sys.path[:0] = [str(HERE.parent / 'state'), str(HERE)]
from tile import BORDER, CELLS, PLANETS, SIDE
from globe import N, U, V, cells
RAW = pathlib.Path(os.environ.get('REAL', pathlib.Path.home() / 'ref/raw'))
MOSAIC = {'moon': 'https://asc-pds-services.s3.us-west-2.amazonaws.com/mosaic/Lunar_LRO_LOLA_Global_LDEM_118m_Mar2014.tif',
          'mars': 'https://asc-pds-services.s3.us-west-2.amazonaws.com/mosaic/Mars_MGS_MOLA_DEM_mosaic_global_463m.tif'}
gdal.UseExceptions()
for k, v in {'GDAL_DISABLE_READDIR_ON_OPEN': 'EMPTY_DIR', 'GDAL_HTTP_MAX_RETRY': '4', 'GDAL_HTTP_MULTIRANGE': 'YES', 'GDAL_CACHEMAX': '2048'}.items():
    gdal.SetConfigOption(k, v)


def fetch(url, path):
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        part = path.with_suffix(f'.{os.getpid()}.part')
        if subprocess.run(['curl', '-sfL', '--retry', '4', '-o', part, url]).returncode:
            return None
        part.rename(path)
    return path


def directions(face, x0, y0, side, n):
    a = np.tan(((np.arange(side) + x0) * 2 + 1 - n) / n * np.pi / 4)
    b = np.tan(((np.arange(side) + y0) * 2 + 1 - n) / n * np.pi / 4)
    d = N[face] + a[None, :, None] * U[face] + b[:, None, None] * V[face]
    return d / np.linalg.norm(d, axis=-1, keepdims=True)


def degrees(d):
    return np.degrees(np.arctan2(d[..., 1], d[..., 0])), np.degrees(np.arcsin(np.clip(d[..., 2], -1, 1)))


def shrink(a, k):  # mean of k x k
    h, w = a.shape[0] // k * k, a.shape[1] // k * k
    return a[:h, :w].reshape(h // k, k, w // k, k).mean((1, 3))


def bilinear(a, x, y, k=1):  # x and y in pixels of the picture before shrink(k), corner of the first pixel at 0
    if k > 1:
        a = shrink(a, k)
    return map_coordinates(a, [y / k - 0.5, x / k - 0.5], order=1, mode='nearest')


def earth_web(lon, lat, cell):
    """Terrain Tiles: every place, sea floor too."""
    z = min(14, max(5, math.ceil(math.log2(40075016 * math.cos(math.radians(min(80, np.abs(lat).mean()))) / 512 / cell))))
    size = 512 << z
    x = (lon + 180) / 360 * size
    y = (1 - np.arcsinh(np.tan(np.radians(np.clip(lat, -85.05, 85.05)))) / np.pi) / 2 * size
    y = np.clip(y, 0.5, size - 0.5)
    if x.max() - x.min() > size / 2:
        x = np.where(x < size / 2, x + size, x)
    x0, x1, y0, y1 = int(x.min() // 512), int((x.max() + 1) // 512), int(max(0, y.min() - 1) // 512), int(min(size - 1, y.max() + 1) // 512)
    big = np.full(((y1 - y0 + 1) * 512, (x1 - x0 + 1) * 512), np.nan, np.float32)

    def one(i, j):
        w = i % (1 << z)
        p = fetch(f'https://elevation-tiles-prod.s3.amazonaws.com/geotiff/{z}/{w}/{j}.tif', RAW / f'z{z}' / f'{w}-{j}.tif')
        if p:
            v = gdal.Open(str(p)).ReadAsArray().astype(np.float32); v[v < -12000] = np.nan
            big[(j - y0) * 512:(j - y0 + 1) * 512, (i - x0) * 512:(i - x0 + 1) * 512] = v
    with pool.ThreadPoolExecutor(16) as p:
        list(p.map(lambda q: one(*q), [(i, j) for i in range(x0, x1 + 1) for j in range(y0, y1 + 1)]))
    k = max(1, round(cell / (40075016 * math.cos(math.radians(np.abs(lat).mean())) / size)))
    return bilinear(big, x - x0 * 512, y - y0 * 512, k)


@functools.lru_cache(512)
def opened(url):
    try:
        return gdal.Open(url)
    except RuntimeError:
        return None


def raster(url, lon, lat, cell, ball=None):
    """Any file GDAL reads. Places it does not cover become nan."""
    d = opened(url)
    if d is None:
        return np.full(lon.shape, np.nan)
    g, ref = d.GetGeoTransform(), d.GetSpatialRef().Clone()
    ref.SetAxisMappingStrategy(osr.OAMS_TRADITIONAL_GIS_ORDER)
    deg = ref.CloneGeogCS(); deg.SetAxisMappingStrategy(osr.OAMS_TRADITIONAL_GIS_ORDER)
    q = np.array(osr.CoordinateTransformation(deg, ref).TransformPoints(np.stack([lon.ravel(), lat.ravel()], 1)))
    x, y = ((q[:, i].reshape(lon.shape) - g[3 * i]) / g[1 + 4 * i] for i in (0, 1))
    metre = abs(g[1]) * (111320 if ref.IsGeographic() else 1)
    inside = (x >= 0) & (y >= 0) & (x < d.RasterXSize) & (y < d.RasterYSize)
    if not inside.any():
        return np.full(lon.shape, np.nan)
    k = max(1, int(cell / metre))
    x0, y0 = (max(0, int(v[inside].min()) - 2 * k) for v in (x, y))
    w, h = min(d.RasterXSize, int(x[inside].max()) + 2 * k + 1) - x0, min(d.RasterYSize, int(y[inside].max()) + 2 * k + 1) - y0
    band = d.GetRasterBand(1)
    bw, bh = max(1, w // k), max(1, h // k)
    v = band.ReadAsArray(x0, y0, w, h, bw, bh, resample_alg=gdal.GRIORA_Average if k > 1 else gdal.GRIORA_NearestNeighbour).astype(np.float32)
    if band.GetNoDataValue() is not None:
        v[v == np.float32(band.GetNoDataValue())] = np.nan
    v[(v < -12000) | (v > 30000)] = np.nan
    v = v * (band.GetScale() or 1) + (band.GetOffset() or 0)
    out = map_coordinates(v, [(y - y0) * bh / h - 0.5, (x - x0) * bw / w - 0.5], order=1, mode='nearest')
    return np.where(inside, out, np.nan)


def copernicus(lon, lat, cell):
    out = np.full(lon.shape, np.nan)
    for a in range(math.floor(lat.min()), math.floor(lat.max()) + 1):
        for o in range(math.floor(lon.min()), math.floor(lon.max()) + 1):
            name = f"Copernicus_DSM_COG_10_{'NS'[a < 0]}{abs(a):02d}_00_{'EW'[o < 0]}{abs(o):03d}_00_DEM"
            v = raster(f'/vsicurl/https://copernicus-dem-30m.s3.amazonaws.com/{name}/{name}.tif', lon, lat, cell)
            out = np.where(np.isnan(out), v, out)
    return out


def height(place, d, cell):
    """Finest source first. Holes are filled by the next one."""
    lon, lat = degrees(d)
    if place['planet'] != 'earth':
        out = np.full(lon.shape, np.nan)
        for s in place.get('fine', []):
            if cell > s['metres'] * 0.6 and cell < s.get('to', s['metres'] * 40):
                out = np.where(np.isnan(out), raster(s['url'], lon, lat, cell) + s.get('add', 0), out)
        return np.where(np.isnan(out), raster(str(RAW / f"{place['planet']}.tif"), lon, lat, cell), out) if np.isnan(out).any() else out
    out = np.full(lon.shape, np.nan)
    for s in place.get('fine', []):
        if cell > s['metres'] * 0.6 and cell < s.get('to', s['metres'] * 40) and np.isnan(out).any():
            out = np.where(np.isnan(out), raster(s['url'], lon, lat, cell) + s.get('add', 0), out)
    if np.isnan(out).any() and 17 < cell < 90:
        v = copernicus(lon, lat, cell)
        if (v <= 0).any():  # it holds no sea floor
            v = np.where(v <= 0, np.minimum(earth_web(lon, lat, cell), 0), v)
        out = np.where(np.isnan(out), v, out)
    if np.isnan(out).any():
        out = np.where(np.isnan(out), earth_web(lon, lat, cell), out)
    return out


def write_tile(path, planet, face, level, x, y, layers):
    """layers: {number: (stored type, scale, offset, array 272 x 272 already as stored)}"""
    base = 0.0
    if 1 in layers:
        kind, s, o, g = layers[1]
        base = math.floor(float(np.nanmin(g))); layers = {**layers, 1: (kind, s, o, (g - base).astype('<f4'))}
    up = lambda v: (v + 63) // 64 * 64
    start = up(40 + 32 * len(layers)); heads, body, at = b'', b'', start
    for number, (kind, scale, offset, a) in layers.items():
        heads += struct.pack('<HB5xddQ', number, kind, scale, offset, at)
        raw = a.tobytes(); raw += bytes(up(len(raw)) - len(raw)); body += raw; at += len(raw)
    head = struct.pack('<8s4BIIHHdII', b'CWTILE01', list(PLANETS).index(planet), face, level, 0, x, y, CELLS, BORDER, base, len(layers), start)
    pathlib.Path(path).write_bytes((head + heads).ljust(start, b'\0') + body)


def tiles(place, out):
    planet, out = place['planet'], pathlib.Path(out); out.mkdir(parents=True, exist_ok=True)
    la, lo = np.radians(place['at']); spot = np.array([math.cos(la) * math.cos(lo), math.cos(la) * math.sin(lo), math.sin(la)])
    if 'usgs' in place:  # lidar on 1 m cells, found by place
        b = [place['at'][1] - 0.03, place['at'][0] - 0.03, place['at'][1] + 0.03, place['at'][0] + 0.03]
        q = 'https://tnmaccess.nationalmap.gov/api/v1/products?max=40&datasets=' + urllib.parse.quote('Digital Elevation Model (DEM) 1 meter') + '&bbox=' + ','.join(map(str, b))
        found = json.loads(fetch(q, RAW / 'usgs' / ('%.3f_%.3f.json' % tuple(place['at']))).read_text())['items']
        place['fine'] = [{'url': '/vsicurl/' + i['downloadURL'], 'metres': 1} for i in found if place['usgs'] in i['downloadURL']]
    for s in place.get('fine', []):  # one download, not thousands of small reads
        if s['url'].startswith('https://'):
            s['url'] = str(fetch(s['url'], RAW / 'fine' / s['url'].rsplit('/', 1)[1]) or sys.exit(f"no answer from {s['url']}"))
    finest = min([s['metres'] for s in place.get('fine', [])] + [{'earth': 28, 'moon': 118, 'mars': 463}[planet]])
    jobs = []
    for level in range(5, 19):
        cell = PLANETS[planet] * math.pi / 2 / (CELLS << level)
        if cell < finest * 0.6:
            break
        n = CELLS << level; c = int(cells(spot, n)); face, cy, cx = c // (n * n), c // n % n, c % n; m = 1 << level
        for ty in range(max(0, cy // 256 - 2), min(m, cy // 256 + 3)):
            for tx in range(max(0, cx // 256 - 2), min(m, cx // 256 + 3)):
                jobs.append((face, level, tx, ty, n, cell))

    with pool.ProcessPoolExecutor(16) as p:
        holes = sum(f.result() for f in [p.submit(one_job, place, str(out), j) for j in jobs])
    print(f'{len(jobs) - holes} tiles, levels 5 to {jobs[-1][1]}, {holes} left out because of holes')


def one_job(place, out, job):
    face, level, tx, ty, n, cell = job; planet = place['planet']
    z = height(place, directions(face, tx * 256 - BORDER, ty * 256 - BORDER, SIDE, n), cell)
    if np.isnan(z).any():
        return 1
    write_tile(f'{out}/{planet}-{face}-{level}-{tx}-{ty}.tile', planet, face, level, tx, ty, {1: (0, 1.0, 0.0, z)})
    return 0


def world(planet, level, data):
    n = 256 << level; folder = pathlib.Path(data) / planet / str(level); folder.mkdir(parents=True, exist_ok=True)
    cell = PLANETS[planet] * math.pi / 2 / n
    if planet == 'earth':
        big = np.full((16384, 16384), np.nan, np.float32)
        with pool.ThreadPoolExecutor(16) as p:
            def one(q):
                i, j = q; f = fetch(f'https://elevation-tiles-prod.s3.amazonaws.com/geotiff/5/{i}/{j}.tif', RAW / 'z5' / f'{i}-{j}.tif')
                v = gdal.Open(str(f)).ReadAsArray().astype(np.float32); v[v < -12000] = 0; big[j * 512:j * 512 + 512, i * 512:i * 512 + 512] = v
            list(p.map(one, [(i, j) for i in range(32) for j in range(32)]))
    else:
        d = gdal.Open(str(fetch(MOSAIC[planet], RAW / f'{planet}.tif'))); k = max(1, int(cell / (2 * math.pi * PLANETS[planet] / d.RasterXSize)))
        big = d.ReadAsArray(buf_xsize=d.RasterXSize // k, buf_ysize=d.RasterYSize // k, resample_alg=gdal.GRIORA_Average).astype(np.float32) * (d.GetRasterBand(1).GetScale() or 1)
    h, w = big.shape; big = np.concatenate([big, big[:, :8]], 1)  # wraps around
    f = np.memmap(folder / 'ground.f32', '<f4', 'w+', shape=(6, n, n))

    def strip(q):
        face, y0 = q; b = np.tan(((np.arange(256) + y0) * 2 + 1 - n) / n * np.pi / 4); a = np.tan((np.arange(n) * 2 + 1 - n) / n * np.pi / 4)
        v = N[face] + a[None, :, None] * U[face] + b[:, None, None] * V[face]; lon, lat = degrees(v / np.linalg.norm(v, axis=-1, keepdims=True))
        x = (lon + 180) / 360 * w
        y = (1 - np.arcsinh(np.tan(np.radians(np.clip(lat, -85.05, 85.05)))) / np.pi) / 2 * h if planet == 'earth' else (90 - lat) / 180 * h
        f[face, y0:y0 + 256] = map_coordinates(big, [np.clip(y - 0.5, 0, h - 1), x - 0.5], order=1, mode='nearest')
    with pool.ThreadPoolExecutor(16) as p:
        list(p.map(strip, [(i, y) for i in range(6) for y in range(0, n, 256)]))
    print(f'{planet} level {level}: cells of {cell:.0f} m, {f.min():.0f} to {f.max():.0f} m')


if __name__ == '__main__':
    places = json.loads((HERE / 'places.json').read_text())
    what, *rest = sys.argv[1:] or ['']
    if what == 'world' and len(rest) == 3:
        world(rest[0], int(rest[1]), rest[2])
    elif what == 'tiles' and len(rest) == 2:
        tiles(places[rest[0]], rest[1])
    elif what == 'list':
        for k, v in places.items():
            print(f"{k:24} {v['planet']:6} {v['kind']:22} {v['at'][0]:9.4f} {v['at'][1]:9.4f}")
    else:
        sys.exit(__doc__)
