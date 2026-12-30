"""The rule for sand seas tried on the real Earth, where they are known. Needs numpy, scipy, netCDF4, gdal, pillow, matplotlib.
wind.py land <ref> <data> <level>            after `real.py world earth <level> <data>`: adds sea, ice, and measured rain, warmth, sunlight and winds
wind.py compare <data> <level> out.png       after `wind <data> earth <level>`: how many real sand seas are found, and a map
<ref>: wc/ (WorldClim 2.1, 10 min), noaa/uwnd.nc and vwnd.nc (10 m wind by month, NOAA PSL). Rivers of Earth are not simulated: flat ground gets river-laid cover, steep ground none."""
import pathlib, sys
import numpy as np
sys.path.insert(0, str(pathlib.Path(__file__).parent))
from climate import middles, pick, worldclim
from globe import cells

# Middle of the larger active sand seas, longitude and latitude (Lancaster 1995; Sun and Muhs 2007)
SEAS = {'Rub al Khali': (50, 19.5), 'An Nafud': (41, 28.3), 'Grand Erg Oriental': (7.5, 31), 'Grand Erg Occidental': (1, 30.6), 'Erg Chech': (-3, 25), 'Iguidi': (-6, 26.5), 'Murzuq': (13, 25), 'Ubari': (12.5, 27.2),
        'Great Sand Sea': (26, 27), 'Selima': (28, 21.5), 'Fachi-Bilma': (13, 17.5), 'Azaouad': (-3, 19), 'Trarza': (-14.5, 18.5), 'Namib': (15.3, -24.5), 'Taklamakan': (83, 39), 'Badain Jaran': (102, 40), 'Karakum': (60, 39.5),
        'Kyzylkum': (64, 42), 'Registan': (65, 30.5), 'Lut': (59.7, 30.3), 'Thar': (71, 27), 'Simpson': (137, -25), 'Great Sandy': (124, -20.5), 'Gran Desierto': (-114, 32), 'Wahiba': (58.8, 22)}


def land(ref, data, level):
    import netCDF4
    n = 256 << level; lat, lon, _ = middles(n); out = pathlib.Path(data, 'earth', str(level)); h = np.fromfile(out / 'ground.f32', '<f4'); wc = -90 + 180 * (np.arange(1080) + 0.5) / 1080
    at = lambda g, empty: pick(np.where(np.isfinite(g), g, empty), wc, -180 + 180 / 2160, lat, lon)
    save = lambda name, v: np.asarray(v, '<f4').tofile(out / f'{name}.f32')
    save('warmth', at(np.nanmean(worldclim(ref, 'tavg'), 0), 10) + 273.15); save('rain', at(worldclim(ref, 'prec').sum(0), 1000)); save('sunlight', at(worldclim(ref, 'srad').mean(0), 15000) / 86.4)
    for m in range(12):
        part = []
        for f in ('uwnd', 'vwnd'):
            d = netCDF4.Dataset(f'{ref}/noaa/{f}.nc'); la = np.asarray(d['lat'][:]); s = np.argsort(la); part.append(pick(np.asarray(d[f][m], float)[s], la[s], float(d['lon'][0]), lat, lon))
        save(f'wind_e_{m + 1}', part[0]); save(f'wind_n_{m + 1}', part[1])
    save('water', np.maximum(0, -h)); save('ice', 60. * ((h > 0) & ((lat < -63) | ((lat > 60) & (lat < 83) & (lon > -58) & (lon < -22) & (h > 700)))))
    gy, gx = np.gradient(h.reshape(6, n, n), 1.0, axis=(1, 2)); slope = np.hypot(gx, gy) / (6.371e6 * np.pi / 2 / n)
    save('loose', 20 * np.clip(1 - slope / 0.006, 0, 1).ravel())
    for name in ('discharge', 'grain', 'sorting', 'roundness', 'cause', 'cause2', 'cause_share'): save(name, np.zeros(6 * n * n))


def compare(data, level, out):
    from PIL import Image, ImageDraw
    from matplotlib import colormaps
    n = 256 << level; read = lambda f: np.fromfile(f'{data}/earth/{level}/{f}.f32', '<f4'); sand, water, drift, h = read('sand'), read('water'), read('drift'), read('ground'); lat, lon, size = middles(n); dry = water <= 0.5
    unit = lambda lo, la: np.stack([np.cos(np.radians(la)) * np.cos(np.radians(lo)), np.cos(np.radians(la)) * np.sin(np.radians(lo)), np.sin(np.radians(la))], -1)
    d = unit(lon, lat).astype(np.float32); found = 0; ring = np.zeros(len(sand), bool); core = ring.copy()
    for name, (lo, la) in SEAS.items():
        near = (d @ unit(lo, la).astype(np.float32) > np.cos(100 / 6371)) & dry; ring |= d @ unit(lo, la).astype(np.float32) > np.cos(300 / 6371); share = (sand[near] > 3).mean(); found += share > 0.3; core |= near
        print(f'{name:22s} sand over 3 m on {100 * share:3.0f}% of the ground within 100 km, {sand[near].mean():5.1f} m, winds carry {drift[near].mean():4.0f} m2 a year')
    sea = (sand > 3) & dry; print(f'found {found} of {len(SEAS)}. Sand seas cover {100 * size[sea].sum() / size[dry].sum():.1f}% of the land (Earth about 5%); {100 * size[sea & ring].sum() / size[sea].sum():.0f}% of that lies within 300 km of these places, which are {100 * size[ring & dry].sum() / size[dry].sum():.0f}% of the land')
    rest = dry & (drift > 5) & ~ring; mean = lambda m: (sand[m] * size[m]).sum() / size[m].sum(); print(f'sand at the middle of real sand seas {mean(core):.1f} m, on all other ground open to the wind {mean(rest):.1f} m: {mean(core) / mean(rest):.1f} times')
    W, H = 1800, 750; lo, la = np.meshgrid((np.arange(W) + 0.5) / W * 360 - 180, 60 - (np.arange(H) + 0.5) / H * 150 * 0.8); c = cells(unit(lo, la), n)
    im = np.where(dry[c][..., None], 0.75 - 0.3 * np.clip(h[c][..., None] / 4000, 0, 1), 0.3) * np.ones(3); s = np.clip(sand[c] / 30, 0, 1)[..., None]; im = np.where((sand[c] > 1)[..., None], colormaps['YlOrRd'](0.25 + 0.75 * s[..., 0])[..., :3], im)
    im = Image.fromarray(np.uint8(255 * im)); pen = ImageDraw.Draw(im)
    for lo, la in SEAS.values(): x, y = (lo + 180) / 360 * W, (60 - la) / 120 * H; pen.ellipse([x - 7, y - 7, x + 7, y + 7], outline=(0, 60, 255), width=2)
    im.save(out)


if __name__ == '__main__':
    if sys.argv[1] == 'land': land(sys.argv[2], sys.argv[3], int(sys.argv[4]))
    else: compare(sys.argv[2], int(sys.argv[3]), sys.argv[4])
