#!/usr/bin/env python3
"""Is it a soup of grain, is it too smooth, and what is false inside a pixel? For our pictures and for photographs, a second a picture. Needs numpy, scipy, Pillow.

  grain.py look PICTURES...               one line each, and the middle of all. A folder stands for its pictures
  grain.py pair BEFORE AFTER              two folders with the same names: what changed, largest first
  grain.py large VIEWS CAMERAS            prints the same views 3 times as large, for game/draw/draw.py. VIEWS: a list with cameras, as points.py writes it. CAMERAS: a folder for them
  grain.py false PICTURES LARGE           two folders: what a pixel shows against the mean of the nine that it covers

soup      % of the patches that are nothing but noise: small, middle and large shapes do not lie at the same spots (join), no stroke is rare (rare), the contrast is spread evenly (even).
          Sky is noise too when it has any, so look where it lies. A photograph with its phases by chance has 90 % and more, a true one 0 to 3 %
1-3 ...   contrast of shapes so many pixels wide, in % of the brightness, middle of the patches
sharp     contrast at 1-3 against that at 4-10 pixels. Photographs 1 to 2.2; under .8 it is blurred, whatever the subject
false     % of the brightness: detail that the mean of the pixel does not have. It crawls when the camera moves. 0 is right, and what a picture has of true detail stands beside it
Compare only pictures of the same kind of ground from the same distance. Pictures are brought to 1280 wide; leave enlarged photographs out."""
import json, pathlib, sys
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

Image.MAX_IMAGE_PIXELS = None
M, WIDE, SIGMA = 128, 1280, (1, 2, 4, 8, 16)      # a patch, a picture, where one size of shapes ends and the next begins


def light(p):
    return ((np.asarray(p, np.float32) / 255) ** 2.2) @ np.array((.2126, .7152, .0722), np.float32)


def load(f):
    p = Image.open(f).convert('RGB')
    return light(p if p.width == WIDE else p.resize((WIDE, round(p.height * WIDE / p.width)), Image.LANCZOS))


def together(a, b):
    a, b = a - a.mean(), b - b.mean()
    return float((a * b).sum() / np.sqrt((a * a).sum() * (b * b).sum() + 1e-9))


def patches(g):
    """One row a patch: corner, join, rare, even, contrast of five sizes in %."""
    g = np.log(g + .01)
    smooth = [g] + [gaussian_filter(g, s) for s in SIGMA]
    sizes = [a - b for a, b in zip(smooth, smooth[1:])]
    strong = [np.log(gaussian_filter(v * v, 3 * 1.4 ** n) + 1e-7) for n, v in enumerate(sizes[:4])]
    rows = []
    for i in range(0, g.shape[0] - M + 1, M // 2):
        for j in range(0, g.shape[1] - M + 1, M // 2):
            here = np.s_[i:i + M, j:j + M]
            v, e = [s[here] for s in sizes], [s[here] for s in strong]
            c = [100 * float(s.std()) for s in v]
            if g[here].mean() < -4.2 or sum(c[:3]) < 2.5:      # black, or calm: nothing to judge
                continue
            rows.append((i, j, np.mean([together(e[n], e[n + 1]) for n in range(3)]), np.mean([(s ** 4).mean() / (s * s).mean() ** 2 for s in v[:4]]), np.mean([s.std() for s in e]), *c))
    return np.array(rows).reshape(-1, 10)


def noise(r):
    return (r[:, 2] < .68) & (r[:, 3] < 3.6) & (r[:, 4] < .48)


def look(f):
    r = patches(load(f))
    if len(r) < 5:
        return f, None
    c = np.median(r[:, 5:], 0); soup = noise(r); at = r[soup][r[soup][:, 2].argmin()] if soup.any() else None
    return f, [100 * soup.mean(), *(float(np.hypot.reduce(c[k])) for k in (slice(0, 1), slice(1, 3), slice(3, 5))), float(np.median(r[:, 5] / np.maximum(np.hypot(r[:, 6], r[:, 7]), .1))),
               float(np.median(r[:, 2]))], '' if at is None else f'{at[1] * 1.5:.0f},{at[0] * 1.5:.0f}'


def false(job):
    f, g = job
    n, b = (light(Image.open(p).convert('RGB')) for p in (f, g))
    h, w = n.shape; k = b.shape[0] // h; m = 64; rows = []
    b = b[:h * k, :w * k].reshape(h, k, w, k).mean((1, 3))
    d = n - b; d = d - gaussian_filter(d, 4); true = b - gaussian_filter(b, 4)
    for i in range(0, h - m + 1, m):
        for j in range(0, w - m + 1, m):
            here = np.s_[i:i + m, j:j + m]; mean = b[here].mean()
            if mean > .004:
                rows.append((100 * d[here].std() / mean, 100 * true[here].std() / mean, j, i))
    r = np.array(rows).reshape(-1, 4)
    return (f, [*np.percentile(r[:, 0], (50, 90)), np.median(r[:, 1]), *r[r[:, 0].argmax()][[0, 2, 3]]]) if len(r) > 4 else (f, None)


def files(names):
    return [str(q) for p in map(pathlib.Path, names) for q in (sorted(x for x in p.iterdir() if x.suffix in ('.png', '.jpg') and x.stem != 'sheet') if p.is_dir() else [p])]


HEAD = f"{'':34}{'soup':>6}{'1-3':>8}{'4-10':>7}{'11-40':>7}{'sharp':>7}{'join':>6}   noisiest at"
LINE = '{:34}{:5.0f}%{:7.1f}%{:6.1f}%{:6.1f}%{:7.2f}{:6.2f}'


if __name__ == '__main__':
    way, rest = (sys.argv + ['', ''])[1], sys.argv[2:]
    if way not in ('look', 'pair', 'large', 'false') or not rest:
        sys.exit(__doc__)
    if way == 'large':
        out = pathlib.Path(rest[1]).absolute(); out.mkdir(parents=True, exist_ok=True)
        for name, _, camera in (l.split() for l in open(rest[0]) if l.strip() and l[0] != '#'):
            c = json.loads(pathlib.Path(camera).read_text()); w, h = c.get('w', 1920), c.get('h', 1080)
            (out / f'{name}.json').write_text(json.dumps({**c, 'w': 3 * w, 'h': 3 * h})); print(name, 'camera', out / f'{name}.json')
        sys.exit()
    with ProcessPoolExecutor() as pool:
        if way == 'false':
            a, b = map(pathlib.Path, rest)
            print(f"{'':34}{'false':>7}{'worst tenth':>13}{'true':>7}   falsest patch")
            found = [r for r in pool.map(false, [(str(a / p.name), str(p)) for p in sorted(b.glob('*.png')) if (a / p.name).exists()]) if r[1]]
            for f, v in sorted(found, key=lambda r: -r[1][1]):
                print(f'{pathlib.Path(f).stem:34}{v[0]:6.1f}%{v[1]:12.1f}%{v[2]:6.1f}%   {v[3]:.0f}% at {v[4]:.0f},{v[5]:.0f}')
            print('{:34}{:6.1f}%{:12.1f}%{:6.1f}%'.format('middle', *np.median([r[1][:3] for r in found], 0)))
        elif way == 'look':
            print(HEAD); found = [r for r in pool.map(look, files(rest)) if r[1]]
            for f, v, at in sorted(found, key=lambda r: -r[1][0]):
                print(LINE.format(pathlib.Path(f).stem, *v), ' ', at)
            v = np.array([r[1] for r in found]); print(LINE.format(f'middle of {len(v)}, soup is the mean', v[:, 0].mean(), *np.median(v[:, 1:], 0)))
        else:
            a, b = map(pathlib.Path, rest); names = sorted({p.name for p in a.glob('*.png')} & {p.name for p in b.glob('*.png')})
            x, y = (list(pool.map(look, [str(d / n) for n in names])) for d in (a, b)); rows = [(n, p[1], q[1]) for n, p, q in zip(names, x, y) if p[1] and q[1]]
            print(HEAD.rsplit('   ', 1)[0])
            for n, p, q in sorted(rows, key=lambda r: -np.abs(np.log((np.array(r[1]) + 1) / (np.array(r[2]) + 1))).max()):
                print(LINE.format(n[:-4], *p)); print(LINE.format('   after', *q))
            for t, k in (('before', 1), ('after', 2)):
                v = np.array([r[k] for r in rows]); print(LINE.format(f'{t}, middle of {len(rows)}', v[:, 0].mean(), *np.median(v[:, 1:], 0)))
