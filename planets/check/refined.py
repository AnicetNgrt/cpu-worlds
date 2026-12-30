"""Real land beside the same land made coarse and refined again (from check/refined.cpp). Needs numpy and pillow.
refined.py <cell in metres> <folder> [picture.png] [cells across]     numbers for both, and a picture: real left, refined right"""
import pathlib, sys
import numpy as np
from PIL import Image
from shade import shade


def added(z):
    """What the last halving of the cells added: the size of it in m, and how much of it sits in few places (3 is spread evenly, like noise)."""
    n = z.shape[0] // 4 * 4; z = z[:n, :n]; half = lambda a: (a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2]) / 4
    p = half(z); d = [np.roll(p, -k, a) - np.roll(p, k, a) for a in (0, 1) for k in (1,)]; smooth = np.repeat(np.repeat(p, 2, 0), 2, 1); sign = np.tile([-0.125, 0.125], n // 2)
    smooth += np.repeat(np.repeat(d[0], 2, 0), 2, 1) * sign[:, None] + np.repeat(np.repeat(d[1], 2, 0), 2, 1) * sign; new = (z - smooth)[8:-8, 8:-8]
    return new.std(), ((new / new.std()) ** 4).mean(), p


def numbers(z, cell):
    gy, gx = np.gradient(z, cell); slope = np.hypot(gx, gy); out = {}
    for q in (10, 50, 90, 99): out[f'slope {q}%'] = np.percentile(slope, q)
    bend = (z[1:-1, 2:] + z[1:-1, :-2] + z[2:, 1:-1] + z[:-2, 1:-1] - 4 * z[1:-1, 1:-1]) / cell
    for q in (1, 10, 90, 99): out[f'bend {q}%'] = np.percentile(bend, q)          # valleys are positive, ridges negative
    n = z.shape[0]; w = np.hanning(n); f = np.abs(np.fft.fftshift(np.fft.fft2((z - z.mean()) * w * w[:, None]))) ** 2
    k = np.arange(n) - n // 2; r = np.hypot(k, k[:, None])
    for waves in (32, 16, 8, 4): on = (r > n / waves / 1.41) & (r < n / waves * 1.41); out[f'waves of {waves} cells, m'] = np.sqrt(f[on].sum()) / n / n / 0.375
    p = z
    for k in range(4): size, few, q = added(p); out[f'added at {cell * 2 ** k:.3g} m cells, m'] = size; out[f'in few places at {cell * 2 ** k:.3g} m'] = few; p = q
    # Share of the ground whose slope faces along the grid (within 11 degrees of x, y or a diagonal), against 1 for no preference
    turn = np.arctan2(gy, gx)[slope > np.percentile(slope, 30)]; off = np.abs((turn * 4 / np.pi + 0.5) % 1 - 0.5)
    out['along the grid'] = (off < 0.25).mean() / 0.5
    return out


if __name__ == '__main__':
    cell, folder = float(sys.argv[1]), pathlib.Path(sys.argv[2])
    a, b = (np.fromfile(folder / f, '<f4').astype(float) for f in ('real.f32', 'made.f32')); n = int(a.size ** 0.5); a, b = a.reshape(n, n), b.reshape(n, n)
    m = slice(max(0, n // 2 - 1024), n // 2 + 1024); x, y = numbers(a[m, m], cell), numbers(b[m, m], cell); print(f'{folder.name}, cells of {cell:.3g} m'); print(f"{'':>24} {'real':>9} {'refined':>9}")
    for k in x: print(f'{k:>24} {x[k]:9.3g} {y[k]:9.3g}')
    if len(sys.argv) > 3:
        c = int(sys.argv[4]) if len(sys.argv) > 4 else 768; s = slice((n - c) // 2, (n + c) // 2)
        Image.fromarray(np.hstack([shade(a, cell)[s, s], np.zeros((c, 8), np.uint8), shade(b, cell)[s, s]])).save(sys.argv[3])
