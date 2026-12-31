"""How much does rain differ from hill to hill? The Earth as measured, and a world with the law of simulate/local_climate.cpp, both on cells of some 15 km against their mean over 50 km. Needs numpy, scipy, gdal, netCDF4.
uneven_rain.py <ref> <data> <planet> <level>      <ref> as in climate.py. Only land that has rain is counted, so a few windows are enough"""
import pathlib, sys
import numpy as np
from scipy.ndimage import gaussian_filter
sys.path.insert(0, str(pathlib.Path(__file__).parent))
from climate import worldclim
HILLS = [0, 50, 100, 200, 400, 800, 3000]  # m, how far heights stray within 50 km


def split(rain, height, on, reach):
    mean = lambda v: gaussian_filter(v, reach, mode='nearest'); whole = np.maximum(mean(on.astype('f4')), 1e-3); full = on & (whole > .5); off = lambda v: v - mean(v) / whole
    r = off(np.log(np.maximum(rain, 1)) * on); h = off(np.where(on, height, 0)); rough = np.sqrt(np.maximum(mean(h * h * on) / whole, 0))
    return [(r[k], h[k]) for k in (full & (rough >= a) & (rough < b) for a, b in zip(HILLS, HILLS[1:]))]


def show(name, parts):
    print(name)
    for a, b, *all in zip(HILLS, HILLS[1:], *parts):
        r, h = (np.concatenate([p[k] for p in all]) for k in (0, 1))
        if r.size > 200: print(f'  hills {a:4}-{b:4} m: usual factor {np.exp(r.std()):.2f}, one place in a hundred under {np.exp(np.percentile(r, 1)):.2f}, over {np.exp(np.percentile(r, 99)):.2f}; {np.polyfit(h, r, 1)[0] * 1000:+.2f} for 1000 m; {r.size} cells')


def main(ref, data, planet, level):
    import netCDF4
    wet = np.nansum(np.asarray(worldclim(ref, 'prec')), 0); z = np.asarray(netCDF4.Dataset(f'{ref}/etopo.nc')['z'][:], np.float32); k = z.shape[0] // 1080; z = z[:1080 * k, :2160 * k].reshape(1080, k, 2160, k).mean((1, 3)); on = (z > 0) & (wet > 0)
    show('Earth, measured', [split(wet[y:y + 120], z[y:y + 120], on[y:y + 120], (2.7, 2.7 / np.cos(np.radians((y + 60) / 6 - 90)))) for y in range(180, 840, 60)])
    n = 256 << int(level); b = n // 1024; rain, ground = (np.memmap(f'{data}/{planet}/{level}/{s}.f32', '<f4', 'r').reshape(6, n, n) for s in ('rain', 'ground')); parts = []; mean = lambda v: v.reshape(1024, b, 1024, b).mean((1, 3))
    for f in range(6): r, g = np.array(rain[f]), np.array(ground[f]); on = (g > 0) & (r > 0); w = np.maximum(mean(on.astype('f4')), 1e-3); parts.append(split(mean(np.where(on, r, 0)) / w, mean(np.where(on, g, 0)) / w, w > .5, 3.3))
    show(f'{planet}, level {level}', parts)


if __name__ == '__main__': main(*sys.argv[1:])
