"""Pictures of a whole planet field. Needs numpy and pillow.
globe.py <data> <planet> <level> <field> out.png [low high]   four views of the globe; ground is shaded grey, the floor of a sea darker"""
import pathlib, sys
import numpy as np
from PIL import Image
sys.path.insert(0, str(pathlib.Path(__file__).parents[1] / 'state'))
from tile import PLANETS

N = np.array([[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]], float)
U = np.array([[0, 1, 0], [0, -1, 0], [-1, 0, 0], [1, 0, 0], [0, 1, 0], [0, 1, 0]], float)
V = np.array([[0, 0, 1], [0, 0, 1], [0, 0, 1], [0, 0, 1], [-1, 0, 0], [1, 0, 0]], float)


def cells(d, n):
    """Cell numbers under unit vectors d[..., 3]."""
    a = np.abs(d); k = np.argmax(a, -1)
    f = 2 * k + (np.take_along_axis(d, k[..., None], -1)[..., 0] < 0)
    m = (d * N[f]).sum(-1)
    x, y = (np.clip(((np.arctan((d * A[f]).sum(-1) / m) * 4 / np.pi + 1) * n / 2).astype(int), 0, n - 1) for A in (U, V))
    return (f * n + y) * n + x


def view(field, n, lon, lat, size, radius, grey, dry):
    s = (np.arange(size) + 0.5) / size * 2 - 1
    x, y = np.meshgrid(s, -s); r2 = x * x + y * y; on = r2 < 1; z = np.sqrt(np.where(on, 1 - r2, 1))
    lo, la = np.radians([lon, lat])
    out = np.array([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)]); east = np.array([-np.sin(lo), np.cos(lo), 0]); up = np.cross(out, east)
    d = x[..., None] * east + y[..., None] * up + z[..., None] * out
    v = np.where(on, field[cells(d / np.linalg.norm(d, axis=-1, keepdims=True), n)], np.nan)
    if grey:  # steepened, or nothing would show from space
        step = 2 * radius / size; gy, gx = np.gradient(np.nan_to_num(v), step); k = min(25, 1 / max(1e-9, np.percentile(np.hypot(gx, gy)[on], 90)))
        lit = np.clip((k * (gx + gy) + 1) / np.sqrt((k * gx) ** 2 + (k * gy) ** 2 + 1) / 1.6, 0, 1)
        v = np.where(on, lit * np.where((v > 0) | dry, 1.0, 0.45), np.nan)
    return v


if __name__ == '__main__':
    data, planet, level, name, out, *lim = sys.argv[1:]
    n = 256 << int(level); field = np.memmap(f'{data}/{planet}/{level}/{name}.f32', '<f4', 'r'); grey = name == 'ground' and not lim; dry = not pathlib.Path(f'{data}/{planet}/{level}/water.f32').exists()
    rows = [np.hstack([view(field, n, lon, lat, 900, PLANETS[planet], grey, dry) for lon, lat in pair]) for pair in (((0, 15), (120, 15)), ((240, 15), (0, 90)))]
    v = np.vstack(rows)
    lo, hi = map(float, lim) if lim else ((0, 1) if grey else np.nanpercentile(v, [1, 99]))
    Image.fromarray(np.uint8(np.nan_to_num(255 * np.clip((v - lo) / max(hi - lo, 1e-30), 0, 1)))).save(out)
