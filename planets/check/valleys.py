"""Shape of valleys across their run. V-shaped river valleys have an exponent near 1, glacier troughs 1.5 to 2.5 (Svensson 1959; Harbor 1992).
valleys.py <cell m> <n> <where.f32> <ground.f32>...   where: ground lost to ice in m; the profiles cross its deepest 400 lines"""
import sys
import numpy as np
from scipy.ndimage import gaussian_filter, map_coordinates

cell, n = float(sys.argv[1]), int(sys.argv[2])
read = lambda p: np.fromfile(p, '<f4').reshape(n, n).astype(float)
worn = gaussian_filter(read(sys.argv[3]), 1); gy, gx = np.gradient(gaussian_filter(worn, 3))
hxx, hxy, hyy = np.gradient(gx, axis=1), np.gradient(gx, axis=0), np.gradient(gy, axis=0)
turn = 0.5 * np.arctan2(2 * hxy, hxx - hyy) + np.pi / 2  # across the trough: where the wear bends most
inside = np.zeros((n, n), bool); inside[20:-20, 20:-20] = True
local = worn >= np.max([np.roll(worn, (a, b), (0, 1)) for a in (-1, 0, 1) for b in (-1, 0, 1)], 0) * 0.98
spots = np.argwhere(inside & local & (worn > 60)); spots = spots[np.argsort(-worn[tuple(spots.T)])][:400]
steps = np.arange(-12, 12.01, 0.5)
for path in sys.argv[4:]:
    z, powers, wide = read(path), [], []
    for y, x in spots:
        c, s = np.cos(turn[y, x]), np.sin(turn[y, x]); p = map_coordinates(z, [y + s * steps, x + c * steps], order=1); low = np.argmin(p[12:-12]) + 12
        for side in (p[low:], p[low::-1]):
            top = np.argmax(np.diff(side) < -5) or len(side) - 1; h = side[1:top + 1] - side[0]; d = np.arange(1, top + 1) * 0.5 * cell
            if top >= 6 and h[-1] > 150:
                ok = h > 3; powers.append(np.polyfit(np.log(d[ok]), np.log(h[ok]), 1)[0]) if ok.sum() > 4 else None; wide.append(d[np.argmax(h > 100)] if (h > 100).any() else np.nan)
    print(f'{path}: {len(powers)} valley sides, exponent {np.median(powers):.2f} (middle half {np.percentile(powers, 25):.2f} to {np.percentile(powers, 75):.2f}), half width 100 m above the floor {np.nanmedian(wide):.0f} m')
