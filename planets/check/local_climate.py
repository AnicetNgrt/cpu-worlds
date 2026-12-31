"""The climate of a world at places chosen by lot, beside measured places of the Earth alike in latitude, height and distance to the sea. Needs numpy, scipy, gdal, netCDF4.
local_climate.py <ref> <data> <planet> <level> [seed]      <ref> as in climate.py
Twenty places on land, five each in the four climates that lie furthest from a dry warm coast: ice cap, rainforest, salt desert, tundra near the sea. On the planet earth each place is held against itself.
Ends with the share of numbers that lie where nine tenths of the like places on Earth lie."""
import pathlib, sys
import numpy as np
from scipy import ndimage
sys.path.insert(0, str(pathlib.Path(__file__).parent))
from climate import middles, pick, worldclim
from globe import N, U, V


def sea_distance(land, lat, wide):
    """km from every point of a map of equal degrees to the nearest sea."""
    km = np.pi / 180 * wide; h, w = land.shape; g = max(1, h // 1080); a = land[::g, ::g]; out = np.zeros(a.shape); cos = np.cos(np.radians(lat[::g])); per = 180 / a.shape[0] * km
    for j in range(a.shape[0]):  # one band at a time, with the width that a degree has there
        lo, hi = max(0, j - 130), min(a.shape[0], j + 131); c = max(0.08, cos[j]); near = int(min(a.shape[1] // 2, 2000 / (per * c)))
        band = np.pad(a[lo:hi], ((0, 0), (near, near)), mode='wrap') if j % 4 == 0 else None
        if band is not None:
            last = ndimage.distance_transform_edt(band, sampling=(per, per * c))[:, near:near + a.shape[1]]; base = lo
        out[j] = last[min(j - base, last.shape[0] - 1)]
    return out, g


def main(ref, data, planet, level, seed=1):
    import netCDF4
    level = int(level); n = 256 << level; radius = {'pelagos': 1e4, 'earth': 6371.0, 'glacia': 1.1e4}[planet]
    # the Earth: twelve months on land every sixth of a degree
    warm, wet = worldclim(ref, 'tavg'), worldclim(ref, 'prec'); wl = -90 + 180 * (np.arange(1080) + 0.5) / 1080
    z = np.asarray(netCDF4.Dataset(f'{ref}/etopo.nc')['z'][:], np.float32); k = z.shape[0] // 1080; z = z[:1080 * k, :2160 * k].reshape(1080, k, 2160, k).mean((1, 3)); far, _ = sea_distance(z > 0, wl, 6371)
    known = np.isfinite(warm).all(0) & np.isfinite(wet).all(0) & (z > 0); real = dict(lat=np.repeat(np.abs(wl)[:, None], 2160, 1)[known], high=z[known], far=far[known], warmth=warm.mean(0)[known], swing=(warm.max(0) - warm.min(0))[known] / 2, rain=wet.sum(0)[known])
    # ours
    f = lambda name: np.memmap(f'{data}/{planet}/{level}/{name}.f32', '<f4', 'r')
    H, W = 1080, 2160; la = -90 + 180 * (np.arange(H) + 0.5) / H; lo = -180 + 360 * (np.arange(W) + 0.5) / W
    a, b = np.radians(lo)[None], np.radians(la)[:, None]; d = np.stack(np.broadcast_arrays(np.cos(b) * np.cos(a), np.cos(b) * np.sin(a), np.sin(b)), -1); from globe import cells; c = cells(d, n)
    ground = np.asarray(f('ground')[c.ravel()]).reshape(H, W); away, _ = sea_distance(ground > 0, la, radius); T, S, R, E = (np.asarray(f(x)[c.ravel()]).reshape(H, W) for x in ('warmth', 'warmth_swing', 'rain', 'evaporation')); T = T - 273.15
    land = ground > 20; hot = T + S; kinds = {'ice cap': hot < 0, 'rainforest': (T - S > 18) & (R > 1800), 'salt desert': (R < 0.08 * E) & (T > 5), 'tundra by the sea': (hot > 0) & (hot < 10) & (away < 150)}
    lots = np.random.default_rng(int(seed)); good = total = 0; weight = np.repeat(np.cos(b), W, 1)
    print(f'{"climate":18s} {"place":>13s} {"height":>6s} {"sea km":>6s} | warmth C (Earth 5-95%)   | half swing K             | rain mm')
    for name, on in kinds.items():
        on = np.flatnonzero((on & land).ravel())
        if not len(on): print(f'{name:18s} none'); continue
        share = weight.ravel()[on]; print(f'{name:18s} {100 * share.sum() / weight.ravel()[land.ravel()].sum():.1f}% of the land')
        for i in lots.choice(on, 5, p=share / share.sum()):
            j, x = divmod(int(i), W); h, q = ground[j, x], away[j, x]; line = f'{"":18s} {la[j]:6.1f} {lo[x]:6.1f} {h:6.0f} {q:6.0f}'
            if planet == 'earth': like = np.array([known[j, x]]); sets = [warm.mean(0)[j, x:x + 1], (warm.max(0) - warm.min(0))[j, x:x + 1] / 2, wet.sum(0)[j, x:x + 1]]
            else: like = (np.abs(real['lat'] - abs(la[j])) < 4) & (np.abs(real['high'] - h) < 150 + 0.15 * h) & (np.abs(np.log((real['far'] + 30) / (q + 30))) < 0.5); sets = [real[s][like] for s in ('warmth', 'swing', 'rain')]
            for v, s, room in ((T[j, x], sets[0], 2), (S[j, x], sets[1], 2), (R[j, x], sets[2], 0)):
                if like.sum() < (1 if planet == 'earth' else 30): line += f' | {v:7.1f} (no like place)  '; continue
                lo_, hi = np.percentile(s, [5, 95]); lo_, hi = (lo_ - room, hi + room) if room else (lo_ * 0.8, hi * 1.25); ok = lo_ <= v <= hi; good += ok; total += 1; line += f' | {v:7.1f} ({lo_:6.0f} to {hi:5.0f}) {" " if ok else "x"}'
            print(line)
    print(f'{good} of {total} numbers lie where the Earth has them')


if __name__ == '__main__':
    main(*sys.argv[1:])
