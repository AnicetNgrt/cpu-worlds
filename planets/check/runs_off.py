"""Runoff of simulate/runs_off.hpp beside the gauged rivers of the Earth. Needs numpy, scipy, tifffile, imagecodecs and `make build/runs_off`.
runs_off.py <ref> [Turc]     measured rain, warmth and sun in, runoff out: land by warmth and rain beside GRUN (fitted to it), then 670 rivers of the USA (CAMELS, not used for the fit). With Turc: his formula instead of ours
<ref>: folders w_prec, w_tavg, w_srad, w_elev with the 10 minute maps of WorldClim 2.1, grun.nc (Ghiggi and others 2019), camels_clim.txt, camels_hydro.txt, camels_topo.txt (Addor and others 2017)"""
import csv, glob, pathlib, subprocess, sys, tempfile, warnings
import numpy as np
import tifffile
from scipy.io import netcdf_file
warnings.simplefilter('ignore')


def maps(ref, name):
    a = np.stack([tifffile.imread(f).astype(np.float32) for f in sorted(glob.glob(f'{ref}/w_{name}/*.tif'))]); a[(a < -1e4) | (a > 6e4)] = np.nan
    return a


def ours(places, turc):
    if turc:
        T, P = places[:, 2:14].mean(1), places[:, 14:].sum(1); most = 300 + 25 * T + 0.05 * T ** 3
        return np.where(P / most > 0.316, P - P / np.sqrt(0.9 + (P / most) ** 2), 0)
    with tempfile.TemporaryDirectory() as t:
        np.asarray(places, '<f4').tofile(f'{t}/in'); subprocess.run([pathlib.Path(__file__).parents[1] / 'build/runs_off', f'{t}/in', f'{t}/out'], check=True)
        return np.fromfile(f'{t}/out', '<f4')


def globe(ref, turc):
    half = lambda a: np.nanmean(a.reshape(len(a), 360, 3, 720, 3), (2, 4)); T, P, S = half(maps(ref, 'tavg')), half(maps(ref, 'prec')), half(maps(ref, 'srad')) * 1000 / 86400
    f = netcdf_file(f'{ref}/grun.nc', mmap=True).variables; q = np.array(f['Runoff'][828:1188], np.float32); q[(q > 1e10) | (q < -1)] = np.nan; Q = q.mean(0) * 365.25; Q = Q if f['Y'][0] > f['Y'][-1] else Q[::-1]  # 1971 to 2000
    lat = np.repeat((89.75 - 0.5 * np.arange(360))[:, None], 720, 1); year, warm = P.sum(0), T.mean(0)
    ok = np.isfinite(year + warm + S.mean(0) + Q) & ~((warm < -10) & (year > 450)) & (Q < 3 * year + 50)  # ice sheets, and where the gauges of rain say nothing
    o = ours(np.concatenate([lat[ok][:, None], S.mean(0)[ok][:, None], T[:, ok].T, P[:, ok].T], 1), turc); q, p, t, w = Q[ok], year[ok], warm[ok], np.cos(np.radians(lat[ok]))
    print(f'land of the Earth, {ok.sum()} squares of half a degree: ours {(o * w).sum() / (q * w).sum():.2f} of what is measured, usual error of the root {np.sqrt(np.average((np.sqrt(np.maximum(o, 0)) - np.sqrt(np.maximum(q, 0))) ** 2, weights=w)):.2f}')
    print('  warmth C     rain mm   squares   share that runs off: measured, ours')
    for a, b in ((-30, -10), (-10, -5), (-5, 0), (0, 5), (5, 10), (10, 20), (20, 28), (28, 40)):
        for c, d in ((0, 250), (250, 500), (500, 1000), (1000, 2000), (2000, 9000)):
            s = (t >= a) & (t < b) & (p >= c) & (p < d); part = lambda x: (x * w)[s].sum() / (p * w)[s].sum()
            if s.sum() > 150: print(f'{a:4d} to {b:3d} {c:5d} to {d:4d} {s.sum():8d}   {part(q):.2f}  {part(o):.2f}')


def rivers(ref, turc):
    clim, flow, land = ({r['gauge_id']: r for r in csv.DictReader(open(f'{ref}/camels_{n}.txt'), delimiter=';')} for n in ('clim', 'hydro', 'topo'))
    t, p, s, z = (maps(ref, n) for n in ('tavg', 'prec', 'srad', 'elev')); places, q = [], []
    for k in clim:
        try: seen, rain, la, lo, high = float(flow[k]['q_mean']) * 365.25, float(clim[k]['p_mean']) * 365.25, *(float(land[k][x]) for x in ('gauge_lat', 'gauge_lon', 'elev_mean'))
        except ValueError: continue
        i, j = int((90 - la) * 6), int((lo + 180) * 6); one = np.r_[la, s[:, i, j].mean() * 1000 / 86400, t[:, i, j] - 6.5e-3 * (high - z[0, i, j]), p[:, i, j] * rain / p[:, i, j].sum()]
        if np.isfinite(one).all(): places.append(one), q.append(seen)
    places, q = np.array(places), np.array(q); o, warm, rain = ours(places, turc), places[:, 2:14].mean(1), places[:, 14:].sum(1); off = np.exp(np.abs(np.log((o + 5) / (q + 5))))
    for name, s in ('all', q > -1), ('rain under 500 mm', rain < 500), ('under 5 C', warm < 5), ('under 5 C and 700 mm', (warm < 5) & (rain < 700)), ('over 1200 mm', rain > 1200), ('over 15 C', warm > 15):
        print(f'rivers of the USA, {name:21s} {s.sum():4d}   measured {q[s].mean():4.0f} mm   ours {o[s].sum() / q[s].sum():.2f} of it, half of them within a factor of {np.median(off[s]):.2f}')


if __name__ == '__main__':
    globe(sys.argv[1], len(sys.argv) > 2); rivers(sys.argv[1], len(sys.argv) > 2)
