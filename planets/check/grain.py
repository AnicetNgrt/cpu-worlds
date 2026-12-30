"""Is it a soup of grain? How the contrast inside one material is shared out between small and large shapes, for our pictures and for photographs. Needs numpy, scipy, Pillow.
grain.py PICTURES...              one line each: % of the contrast in shapes 1-3, 3-10, 10-30 and 30-100 pixels wide, contrast in % of the brightness, number of patches, and where the grainiest lies
grain.py flicker LIST TURN A B     what else changes when only the camera turns, in % of the contrast. Folder A: the views of LIST (live-views.txt says how a line looks), folder B: the same with TURN more degrees
                                  in the column TURN_DEG, 0.2 is good, but not the views with the height "own", whose angle is not in the list. Both are first turned by calculation to the camera half way between, so the stretching at the edges does not count
grain.py photo-flicker PHOTOS...  the same for photographs, shrunk to half or less, twice with a shift between: the floor, what a good camera shows
Patches are 256 pixels wide, as many as have one even mean colour, no white or black, and any contrast at all, so sky, borders and shadow edges stay out. A shape is half a wave.
Pictures wider than 1920 are shrunk to 1920 by area. Narrower ones are left alone. Leave enlarged photographs out, they have no grain to count. Nothing is sharpened."""
import pathlib, sys
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates

M, WIDTHS = 256, (1, 3, 10, 30, 100)
HALF = .55  # tangent of half the height of the picture, as the game has it
fy, fx = np.fft.fftfreq(M)[:, None], np.fft.fftfreq(M)[None]
WAVE = .5 / np.maximum(np.hypot(fy, fx), 1e-9)  # pixels, half a wave
WINDOW = np.hanning(M)[:, None] * np.hanning(M)
y, x = np.mgrid[:M, :M] / M - .5


def load(f):
    p = Image.open(f).convert('RGB')
    return p.resize((1920, round(p.height * 1920 / p.width)), Image.BOX) if p.width > 1920 else p


def level(g):  # without mean and tilt
    g = g - g.mean()
    return g - (g * x).sum() / (x * x).sum() * x - (g * y).sum() / (y * y).sum() * y


def patches(a):
    """Corner and brightness of every patch of one material."""
    grey = a @ (.299, .587, .114)
    smooth = np.stack([gaussian_filter(a[..., c], 20) for c in range(3)], -1)
    for i in range(0, a.shape[0] - M + 1, M // 2):
        for j in range(0, a.shape[1] - M + 1, M // 2):
            here = np.s_[i:i + M, j:j + M]; g = grey[here]
            if smooth[here].std((0, 1)).max() < 20 and ((g < 6) | (g > 249)).mean() < .02 and level(g).std() > 2: yield i, j, g


def shares(g):
    power = np.abs(np.fft.fft2(level(g) * WINDOW)) ** 2
    parts = np.array([power[(WAVE >= a) & (WAVE < b)].sum() for a, b in zip((0, *WIDTHS[1:]), WIDTHS[1:])])
    return 100 * parts / parts.sum()


def order(g):
    """How uneven the grain is spread over the patch, and how rare its strong strokes are: 0 and 3 for pure chance, more where edges and calm ground alternate.
    Then in % how far slopes of 5 to 30 pixels keep one direction with their neighbours, as ridges, valleys and dunes do."""
    fine = g - gaussian_filter(g, 1.5); local = np.sqrt(gaussian_filter(fine * fine, 5))[16:-16, 16:-16]
    gy, gx = np.gradient(gaussian_filter(g, 2)); a, b, c = (gaussian_filter(v, 8)[16:-16, 16:-16] for v in (gx * gx, gy * gy, gx * gy))
    return np.log(local + .05).std(), (fine ** 4).mean() / (fine ** 2).mean() ** 2, 100 * np.sqrt((a - b) ** 2 + 4 * c * c).mean() / (a + b).mean()


def grain(f):
    p = load(f); found = [((*shares(g), *order(g)), 100 * level(g).std() / g.mean(), (j, i)) for i, j, g in patches(np.asarray(p, float))]
    if not found: return f, None
    s = np.array([v[0] for v in found]); worst = found[int(s[:, 0].argmax())]
    return f, np.median(s, 0), float(np.median([v[1] for v in found])), len(found), worst[2], float(worst[0][0])


def moved(a, b):
    """Rows and columns by which b lies further than a, to a part of a pixel."""
    A, B = (np.fft.fft2(level(gaussian_filter(v, 1.5)) * WINDOW) for v in (a, b)); cross = A.conj() * B
    c = np.fft.ifft2(cross / (np.abs(cross) + 1e-9 * np.abs(cross).max())).real; i, j = np.unravel_index(c.argmax(), c.shape)
    at = np.array([i, j], float); at -= M * (at > M / 2); near = np.hypot(fy, fx) < .12; weight = np.abs(cross) * near
    for _ in range(4):  # the slope of the phase says the rest
        phase = np.angle(cross * np.exp(2j * np.pi * (fy * at[0] + fx * at[1])))
        k = np.stack(np.broadcast_arrays(fy, fx), -1).reshape(-1, 2) * 2 * np.pi; w = weight.ravel()
        at -= np.linalg.lstsq((k * w[:, None]).T @ k, (k * w[:, None]).T @ phase.ravel(), rcond=None)[0]
    return at


def change(a, b):
    """% of the contrast that is new in b after b is laid on a."""
    at = moved(a, b)
    if np.hypot(*at) > 24: return
    half = np.exp(1j * np.pi * (fy * at[0] + fx * at[1])); c, d = np.fft.ifft2(np.fft.fft2(level(a)) / half).real, np.fft.ifft2(np.fft.fft2(level(b)) * half).real
    inner = np.s_[32:-32, 32:-32]
    return 100 * (c - d)[inner].std() / np.hypot(c[inner].std(), d[inner].std()) * 2 ** .5


def turned(a, down, turn):
    """The picture that a camera sees that turned by so much round the vertical. down, turn: radians."""
    h, w = a.shape; far = h / 2 / HALF; y, x = np.mgrid[:h, :w].astype(float); x = (x - (w - 1) / 2) / far; y = ((h - 1) / 2 - y) / far
    c, s = np.cos(down), np.sin(down); ahead, high = c + y * s, y * c - s
    ahead, x = ahead * np.cos(turn) - x * np.sin(turn), ahead * np.sin(turn) + x * np.cos(turn)
    deep = ahead * c - high * s
    return map_coordinates(a, [(h - 1) / 2 - (ahead * s + high * c) / deep * far, x / deep * far + (w - 1) / 2], order=5, mode='nearest')


def flicker(job):
    f, g, down, turn = job; a, b = (np.asarray(load(p), float) for p in (f, g)); grey = np.array((.299, .587, .114))
    u, v = min(((turned(a @ grey, down, way * turn / 2), turned(b @ grey, down, -way * turn / 2)) for way in (1, -1)), key=lambda q: (q[0] - q[1])[80:-80, 80:-80].std())
    found = []
    for i, j, _ in patches(a):
        if min(i, j) < 8 or i + M + 8 > a.shape[0] or j + M + 8 > a.shape[1]: continue  # the edge is only in one of them
        p, q = (level(k[i:i + M, j:j + M]) for k in (u, v)); found.append(100 * (p - q).std() / np.hypot(p.std(), q.std()) * 2 ** .5)
    return f, float(np.median(found)) if found else None, float(np.percentile(found, 90)) if found else None, len(found)


def photo_flicker(f):
    p = Image.open(f).convert('RGB'); k = max(2, p.width / 1920); w, h = int((p.width - 8 * k) / k), int((p.height - 8 * k) / k)
    a, b = (np.asarray(p.resize((w, h), Image.BOX, box=(s * k, s * k, (s + w) * k, (s + h) * k)), float) for s in (0, 3.37))
    found = [v for i, j, g in patches(a) if (v := change(g, (b @ (.299, .587, .114))[i:i + M, j:j + M])) is not None]
    return f, float(np.median(found)) if found else None, float(np.percentile(found, 90)) if found else None, len(found)


if __name__ == '__main__':
    if len(sys.argv) < 2: sys.exit(__doc__)
    way, rest = sys.argv[1], sys.argv[2:]
    with ProcessPoolExecutor() as pool:
        if way in ('flicker', 'photo-flicker'):
            if way == 'flicker':
                lines = (l.split() for l in open(rest[0]) if l.strip() and l[0] != '#'); a, b = (pathlib.Path(f) for f in rest[2:4])
                rest = [(str(a / f'{l[0]}.png'), str(b / f'{l[0]}.png'), np.radians(float(l[4])), np.radians(float(rest[1]))) for l in lines if (a / f'{l[0]}.png').exists() and (b / f'{l[0]}.png').exists()]
            for f, middle, bad, count in pool.map(flicker if way == 'flicker' else photo_flicker, rest):
                print(f'{f:56}' + (f'changes {middle:5.1f} %   worst tenth of the patches over {bad:5.1f} %   {count} patches' if middle is not None else 'no patch of one material, or too small'))
        else:
            print(f"{'':56}{'1-3':>6}{'3-10':>6}{'10-30':>6}{'30-100':>7}  uneven  rare  lines   contrast  patches  grainiest")
            for f, *r in pool.map(grain, sys.argv[1:]):
                if r[0] is None: print(f'{f:56}no patch of one material'); continue
                s, contrast, count, (j, i), most = r
                print(f'{f:56}{s[0]:6.1f}{s[1]:6.1f}{s[2]:6.1f}{s[3]:7.1f}{s[4]:8.2f}{s[5]:6.1f}{s[6]:7.1f}   {contrast:6.1f} %  {count:5}    {most:.0f} at {j},{i}')
