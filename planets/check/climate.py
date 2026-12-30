"""The climate rules tried on the real Earth, where the answer is known. Needs numpy, scipy, netCDF4, gdal, pillow.
climate.py land <ref> <data> <level>      real heights as ground, water, ice of the planet earth
climate.py compare <ref> <data> <level> out.png    numbers, and maps: ours left, measured right
<ref>: etopo.nc (ETOPO 2022, 60 s), wc/ (WorldClim 2.1, 10 min), precip/uwnd.10m/vwnd.10m/air.2m .mon.ltm.1991-2020.nc (NOAA PSL)"""
import pathlib, sys
import numpy as np
sys.path.insert(0, str(pathlib.Path(__file__).parent))
from globe import N, U, V, cells


def middles(n):
    """Latitude and longitude in degrees of every cell of a planet, and its area on a unit sphere."""
    t = np.tan(((np.arange(n) * 2 + 1) / n - 1) * np.pi / 4); b, a = np.meshgrid(t, t, indexing='ij')
    d = np.concatenate([(N[f] + a[..., None] * U[f] + b[..., None] * V[f]).reshape(-1, 3) for f in range(6)]); size = ((1 + a * a) * (1 + b * b) / (1 + a * a + b * b) ** 1.5).ravel()
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    return np.degrees(np.arcsin(d[:, 2])), np.degrees(np.arctan2(d[:, 1], d[:, 0])), np.tile(size, 6)


def pick(grid, lats, lon0, lat, lon):
    """Bilinear reading of grid[lat, lon]; lats ascending, longitudes evenly spaced from lon0."""
    y = np.interp(lat, lats, np.arange(len(lats))); x = (lon - lon0) % 360 / 360 * grid.shape[1]
    j, i = np.minimum(y.astype(int), len(lats) - 2), x.astype(int); fy, fx = y - j, x - i; i %= grid.shape[1]; e = (i + 1) % grid.shape[1]
    return (1 - fy) * ((1 - fx) * grid[j, i] + fx * grid[j, e]) + fy * ((1 - fx) * grid[j + 1, i] + fx * grid[j + 1, e])


def land(ref, data, level):
    import netCDF4
    n = 256 << level; z = np.asarray(netCDF4.Dataset(f'{ref}/etopo.nc')['z'][:], np.float32); k = max(1, int(round(90 / n * 60)) // 2)
    if k > 1: z = z[:z.shape[0] // k * k, :z.shape[1] // k * k].reshape(z.shape[0] // k, k, z.shape[1] // k, k).mean((1, 3))
    lat, lon, _ = middles(n); h = pick(z, -90 + 180 * (np.arange(z.shape[0]) + 0.5) / z.shape[0], -180 + 180 / z.shape[1], lat, lon)
    cold = (h > 0) & ((lat < -63) | ((lat > 60) & (lat < 83) & (lon > -58) & (lon < -22) & (h > 700)))
    out = pathlib.Path(data, 'earth', str(level)); out.mkdir(parents=True, exist_ok=True)
    for name, v in (('ground', h), ('water', np.maximum(0, -h)), ('ice', np.zeros_like(h))): v.astype('<f4').tofile(out / f'{name}.f32')
    np.where(cold, 60, 0).astype('<f4').tofile(out / 'ice.f32')


def worldclim(ref, kind):
    from osgeo import gdal
    gdal.UseExceptions()
    a = np.stack([gdal.Open(f'{ref}/wc/wc2.1_10m_{kind}_{m:02d}.tif').ReadAsArray() for m in range(1, 13)]).astype(float)[:, ::-1]
    return np.where(a < -1e4, np.nan, a)


def compare(ref, data, level, out):
    import netCDF4
    from PIL import Image
    n = 256 << level; lat, lon, size = middles(n); ours = lambda name: np.fromfile(f'{data}/earth/{level}/{name}.f32', '<f4').astype(float)
    wc = -90 + 180 * (np.arange(1080) + 0.5) / 1080; nc = lambda f, v: netCDF4.Dataset(f'{ref}/{f}.mon.ltm.1991-2020.nc')[v]
    def noaa(f, v):
        d = netCDF4.Dataset(f'{ref}/{f}.mon.ltm.1991-2020.nc'); la, a = np.asarray(d['lat'][:]), np.asarray(d[v][:], float); s = np.argsort(la)
        return lambda months: pick(a[months].mean(0)[s], la[s], float(d['lon'][0]), lat, lon)
    warm, wet = worldclim(ref, 'tavg'), worldclim(ref, 'prec'); at = lambda g: pick(g, wc, -180 + 180 / 2160, lat, lon)
    rows, year = [], range(12)
    def line(name, a, b, on):
        on = on & np.isfinite(a) & np.isfinite(b); w = size[on] / size[on].sum(); a, b = a[on], b[on]; ma, mb = (w * a).sum(), (w * b).sum(); c = (w * (a - ma) * (b - mb)).sum() / np.sqrt((w * (a - ma) ** 2).sum() * (w * (b - mb) ** 2).sum())
        print(f'{name:34s} ours {ma:8.1f}   measured {mb:8.1f}   correlation {c:.3f}   typical error {np.sqrt((w * (a - b) ** 2).sum()):.1f}')
    T, R = ours('warmth') - 273.15, ours('rain'); t, p = at(warm.mean(0)), at(wet.sum(0)); on = np.isfinite(p) & (lat > -60); everywhere = np.ones(len(lat), bool); sea = ours('water') > 0
    line('warmth on land, C', T, t, on); line('half swing of the year, K', ours('warmth_swing'), at((warm.max(0) - warm.min(0)) / 2), on)
    line('rain on land, mm/year', R, p, on); line('  its square root', np.sqrt(R), np.sqrt(np.maximum(p, 0)), on)
    air, rain, ue, vn = noaa('air.2m', 'air'), noaa('precip', 'precip'), noaa('uwnd.10m', 'uwnd'), noaa('vwnd.10m', 'vwnd')
    line('warmth everywhere, C', T, air(list(year)) - 273.15, everywhere); line('rain everywhere, mm/year', R, rain(list(year)) * 365.25, everywhere)
    for name, months in (('January', [0]), ('July', [6])):
        line(f'rain {name}, land, mm/month', ours(f'rain_{months[0] + 1}') / 12, at(wet[months[0]]), on)
        line(f'wind to the east {name}, sea', ours(f'wind_e_{months[0] + 1}'), ue(months), sea); line(f'wind to the north {name}, sea', ours(f'wind_n_{months[0] + 1}'), vn(months), sea)
    # maps
    W, H = 1000, 500; lo, la = np.meshgrid((np.arange(W) + 0.5) / W * 360 - 180, 90 - (np.arange(H) + 0.5) / H * 180); a, b = np.radians(lo), np.radians(la)
    c = cells(np.stack([np.cos(b) * np.cos(a), np.cos(b) * np.sin(a), np.sin(b)], -1), n); shore = np.abs(np.diff(sea[c].astype(int), axis=1, prepend=0)) + np.abs(np.diff(sea[c].astype(int), axis=0, prepend=0)) > 0
    from matplotlib import colormaps
    for x, y, lo_, hi, m in ((T, air(list(year)) - 273.15, -40, 35, 'turbo'), (R ** 0.5, np.maximum(0, rain(list(year)) * 365.25) ** 0.5, 0, 60, 'YlGnBu'), (np.where(sea, np.nan, R) ** 0.5, p ** 0.5, 0, 60, 'YlGnBu'), (ours('wind_e_1'), ue([0]), -10, 10, 'RdBu_r'), (ours('wind_e_7'), ue([6]), -10, 10, 'RdBu_r')):
        pics = [np.uint8(255 * colormaps[m](np.clip((v[c] - lo_) / (hi - lo_), 0, 1))[..., :3]) for v in (x, y)]
        for q, v in zip(pics, (x, y)): q[~np.isfinite(v[c])] = 90; q[shore] = 0
        rows.append(np.hstack(pics))
    Image.fromarray(np.vstack(rows)).save(out)


if __name__ == '__main__':
    kind, ref, data, level, *rest = sys.argv[1:]
    land(ref, data, int(level)) if kind == 'land' else compare(ref, data, int(level), *rest)
