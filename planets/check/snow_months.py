"""Snow on the land of the Earth, month by month, ours beside what satellites and ships saw (NOAA IMS charts, north of 25 degrees). Needs numpy, gdal, netCDF4.
snow_months.py months <ref> <data> <level>     measured warmth and rain (WorldClim) as months of the planet earth. Then: build/snow_year earth <data> <level>
snow_months.py compare <ref> <data> <level>    share of land under snow, by latitude. Snow counts where it covers half the ground
<ref>/snow: ims<year><day>_*.asc.gz for the middle of the months, imslat_24km.bin.gz, from noaadata.apps.nsidc.org/NOAA/G02156. The rest of <ref> as in climate.py"""
import gzip, pathlib, sys
import numpy as np
sys.path.insert(0, str(pathlib.Path(__file__).parent))
from climate import land, middles, pick, worldclim
BANDS = ((25, 35), (35, 45), (45, 55), (55, 65), (65, 75), (75, 84))
DAYS = (15, 46, 74, 105, 135, 166, 196, 227, 258, 288, 319, 349)


def months(ref, data, level):
    land(ref, data, level); n = 256 << level; lat, lon, _ = middles(n); wl = -90 + 180 * (np.arange(1080) + 0.5) / 1080; out = pathlib.Path(data, 'earth', str(level))
    for kind, name, scale, add in (('tavg', 'warmth', 1, 273.15), ('prec', 'rain', 12, 0)):
        for m, g in enumerate(worldclim(ref, kind), 1): (pick(g, wl, -180 + 180 / 2160, lat, lon) * scale + add).astype('<f4').tofile(out / f'{name}_{m}.f32')


def charts(ref):
    folder = pathlib.Path(ref, 'snow'); lat = np.frombuffer(gzip.open(folder / 'imslat_24km.bin.gz').read(), '<f4').reshape(1024, 1024); seen = {}
    for f in sorted(folder.glob('ims2*.asc.gz')):
        rows = [r for r in gzip.open(f, 'rt').read().split('\n') if len(r) == 1024 and r.isdigit()]
        if len(rows) == 1024: seen.setdefault(DAYS.index(min(DAYS, key=lambda d: abs(d - int(f.name[7:10])))), []).append(np.frombuffer(''.join(rows).encode(), np.uint8).reshape(1024, 1024) - 48)
    return lat, seen


def compare(ref, data, level):
    n = 256 << level; lat, lon, size = middles(n); field = lambda s: np.fromfile(f'{data}/earth/{level}/{s}.f32', '<f4'); known = np.isfinite(field('warmth_1')) & np.isfinite(field('rain_1')) & (field('ground') > 0); chart_lat, seen = charts(ref); off = []
    print('share of land under snow, ours / measured, %'); print('month ' + ''.join(f'{a:6d}-{b:<5d}' for a, b in BANDS))
    for m in range(12):
        cover = np.nan_to_num(field(f'snow_share_{m + 1}')) > 0.5; line = f'{m + 1:5d} '
        for a, b in BANDS:
            on = known & (lat >= a) & (lat < b); ours = 100 * size[on & cover].sum() / size[on].sum(); c = [q[(chart_lat >= a) & (chart_lat < b)] for q in seen[m]]; real = 100 * np.mean([(q == 4).sum() / ((q == 2) | (q == 4)).sum() for q in c]); off.append(ours - real); line += f'{ours:6.0f}/{real:<5.0f}'
        print(line)
    print(f'off by {np.mean(np.abs(off)):.1f} on the mean, {np.mean(off):+.1f} with sign')


if __name__ == '__main__':
    {'months': months, 'compare': compare}[sys.argv[1]](sys.argv[2], sys.argv[3], int(sys.argv[4]))
