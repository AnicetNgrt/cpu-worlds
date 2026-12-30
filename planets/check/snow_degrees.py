"""Measures how many degrees shade, slope, faces and hollows are worth to snow, and scores the snow of the live game (game/scene/render/snow.hpp) with it.
snow_degrees.py <folder filled by snow_real.py>
Fit on the Alps only, 61 x 61 km at 30 m. The Eiger, 8 x 8 km from 2 m ground, is the test. Only the line itself moves with the date."""
import pathlib, re, sys
import numpy as np

DATA = pathlib.Path(sys.argv[1]); DATES = '0.342', '0.438', '0.501'
RULE = {k: float(v) for k, v in re.findall(r'constexpr float (\w+)=([\d.]+)f;', (pathlib.Path(__file__).parents[2] / 'game/scene/render/snow.hpp').read_text())}


def blur(a, step):
    for axis in (0, 1):
        p = np.pad(a, [(2 * step,) * 2 if i == axis else (0, 0) for i in (0, 1)], mode='reflect'); n = np.arange(a.shape[axis])
        a = sum(k / 16 * np.take(p, n + j * step, axis=axis) for j, k in enumerate((1, 4, 6, 4, 1)))
    return a


def ground(area, n, cell, k):  # at the size of the satellite's cells, in degrees or for one unit of each cause
    fine = np.fromfile(DATA / f'{area}.f32', '<f4').reshape(n, n); m = n // k; c = cell * k; box = lambda a: a.reshape(m, k, m, k).mean((1, 3))
    gy, gx = np.gradient(fine, cell); slope = box(np.hypot(gx, gy)); z = box(fine); gy, gx = np.gradient(z, c); wide = blur(blur(z, 1), 2)
    bend = sum(np.roll(wide, s, a) for s in (1, -1) for a in (0, 1)) - 4 * wide; bend[[0, -1]] = 0; bend[:, [0, -1]] = 0
    fy, fx = np.gradient(blur(wide, 4), c)
    return z, slope, {'cold': z * RULE['LAPSE'], 'SUN': -gy / np.sqrt(1 + gx * gx + gy * gy), 'STEEP': -np.minimum(slope, 2), 'FACE': -np.clip((np.hypot(fx, fy) - 0.8) / 0.9, 0, 1), 'BEND': np.clip(bend / c / c, -0.0115, 0.0115)}


def truth(area, date, z):
    green, infra = (np.load(DATA / f'{area}-{date}-{b}.npy').astype(float) for b in ('B03', 'B11'))
    return (green > 0) & (infra > 0) & (z > 600), ((green - infra) / (green + infra + 1e-9) > 0.4) & (green > 900)


def score(z, ok, real, white):  # cells that agree; and the agreement inside bands of 100 m, where height no longer helps
    parts = []; band = (z / 100).astype(int)[ok]
    for v in (real[ok] - 0.0, white[ok] - 0.0): parts.append(v - (np.bincount(band, v) / np.maximum(np.bincount(band), 1))[band])
    a, b = parts; return f'{100 * (real == white)[ok].mean():.0f}% {(a * b).sum() / np.sqrt((a * a).sum() * (b * b).sum() + 1e-9):.2f}'


AREAS = {'alps': ground('alps', 2048, 30, 1), 'eiger': ground('eiger', 4000, 2, 8)}; NAMES = list(AREAS['alps'][2]); rows, white = [], []; pick = np.random.default_rng(1)
for i, date in enumerate(DATES):
    z, _, cause = AREAS['alps']; ok, real = truth('alps', date, z); at = pick.choice(np.flatnonzero(ok), 60000); one = np.zeros((len(at), 3)); one[:, i] = 1
    rows.append(np.c_[np.array([cause[k].ravel()[at] for k in NAMES]).T, one]); white.append(real.ravel()[at])
x, y = np.concatenate(rows), np.concatenate(white) - 0.0; size = np.abs(x).max(0); x /= size; w = np.zeros(x.shape[1])
for _ in range(25): p = 1 / (1 + np.exp(-np.clip(x @ w, -30, 30))); w += np.linalg.solve((x * (p * (1 - p))[:, None]).T @ x + 0.01 * np.eye(len(w)), x.T @ (y - p))
w /= size; fit = {k: w[i] / w[0] for i, k in enumerate(NAMES)}; print('degrees fitted on the Alps:', ' '.join(f'{k} {v:.1f} (game {RULE[k]:g})' for k, v in fit.items() if k in RULE))
for area, (z, slope, cause) in AREAS.items():
    for name, by in ('the game', {'cold': 1, **RULE}), ('the fit', fit):
        left = sum(by[k] * v for k, v in cause.items()); left = np.where(slope > RULE['SLIDES'], left - 99, left); out = []
        for date in DATES: ok, real = truth(area, date, z); out.append(score(z, ok, real, left > np.quantile(left[ok], 1 - real[ok].mean())))
        print(f'{area:6}{name:9} same cells and pattern on the three dates:', ', '.join(out))
