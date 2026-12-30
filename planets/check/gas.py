"""Pictures of the gas planet from its fields. gas.py <data> <level> out.png [real_map.jpg real_ringed_planet.jpg]
Top: the whole planet as a map, and a real one (same projection) when given. Below: the globe with its rings (when <data>/rings.f32 is there), beside a real one when given, then three globes.
Colour comes from the cloud decks and the haze, not from a colour table."""
import os, sys
import numpy as np
from PIL import Image
from globe import cells

# Share of light sent back, for red, green, blue.
DEEP = np.array([0.50, 0.36, 0.23])          # ammonium hydrosulphide deck with sulphur, seen through clear air
ICE = np.array([0.93, 0.90, 0.84])           # ammonia ice, slightly dirty
HAZE = np.array([0.10, 0.42, 1.05])          # optical depth of the sun-made brown haze (after Carlson 2016)
RING = 18.75 / 16, 500 / 16e6                 # inner edge and step of rings.f32, in planet radii
COVER = 1.04e-3                              # m2 of shade per kg of ring ice, see simulate/rings.hpp


def colour(ice, haze):
    t = 0.25 * 36 * np.clip(ice, 0, 1) ** 1.5       # optical depth times share scattered backward
    a = (t / (2 + t))[..., None] * ICE
    a = a + (1 - a) ** 2 * DEEP / (1 - a * DEEP)    # light that goes down, off the lower deck and up again
    return a * np.exp(-1.6 * np.clip(haze, 0, 1)[..., None] * HAZE)


def picture(rgb):
    return np.uint8(255 * np.clip(rgb * 1.08, 0, 1) ** (1 / 2.2))


def map_of(shade, wide):
    lon, lat = np.meshgrid((np.arange(wide) + .5) / wide * 2 * np.pi, np.pi / 2 - (np.arange(wide // 2) + .5) / (wide // 2) * np.pi)
    return shade(np.stack([np.cos(lat) * np.cos(lon), np.cos(lat) * np.sin(lon), np.sin(lat)], -1))


def globe(shade, lon, lat, wide, high, reach, sun, ring=None):
    """reach: half the picture's height in planet radii. sun: right, up, toward us."""
    x, y = np.meshgrid(((np.arange(wide) + .5) / wide * 2 - 1) * reach * wide / high, -((np.arange(high) + .5) / high * 2 - 1) * reach)
    r2 = x * x + y * y; on = r2 < 1; z = np.sqrt(np.where(on, 1 - r2, 0))
    lo, la = np.radians([lon, lat]); out = np.array([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)]); east = np.array([-np.sin(lo), np.cos(lo), 0]); up = np.cross(out, east)
    place = lambda depth: x[..., None] * east + y[..., None] * up + depth[..., None] * out
    sun = sun[0] * east + sun[1] * up + sun[2] * out; sun = sun / np.linalg.norm(sun)
    d = place(z); d /= np.maximum(np.linalg.norm(d, axis=-1, keepdims=True), 1e-9); m0 = np.clip(d @ sun, 0, 1)
    light = m0 ** 0.95 * np.clip(z, 1e-3, 1) ** -0.05            # Minnaert's law, k = 0.95 as measured on Jupiter
    pic = np.where(on[..., None], shade(d), 0)
    if ring is not None:
        pixel = 2 * reach / high; wide_mean = np.convolve(ring, np.ones(k := max(1, int(pixel / RING[1]))) / k, 'same')
        thick = lambda p: np.interp(np.linalg.norm(p, axis=-1), RING[0] + RING[1] * np.arange(len(ring)), wide_mean, 0, 0) * COVER
        t = -d[..., 2] / sun[2]; light = light * np.where(t > 0, np.exp(-thick(d + t[..., None] * sun) / abs(sun[2])), 1)
    pic = pic * light[..., None]
    if ring is not None:
        s = -y * up[2] / out[2]; p = place(s); tau = thick(p); toward = p @ sun
        lit = np.where((toward < 0) & (np.linalg.norm(p - toward[..., None] * sun, axis=-1) < 1), 0, 1)
        m, n = abs(out[2]), abs(sun[2]); same = out[2] * sun[2] > 0
        back = m / (m + n) * (1 - np.exp(-tau * (1 / m + 1 / n))) if same else m / abs(m - n + 1e-9) * abs(np.exp(-tau / m) - np.exp(-tau / n))
        dirt = np.exp(-60 / np.maximum(tau / COVER, 1))[..., None]     # the same dust on less ice is darker (Cuzzi and Estrada 1998)
        see = np.where((s > z) | ~on, 1, 0)[..., None]
        glow = 1.25 * (back * lit)[..., None] * (dirt * np.array([0.86, 0.78, 0.66]) + (1 - dirt) * np.array([0.34, 0.27, 0.21]))
        pic = pic * (1 - see * (1 - np.exp(-tau / m))[..., None]) + see * glow
    return pic


if __name__ == '__main__':
    data, level, out = sys.argv[1:4]; n = 256 << int(level)
    f = {k: np.array(np.memmap(f'{data}/aurelia/{level}/gas_{k}.f32', '<f4', 'r')) for k in ('ice', 'haze')}
    ring = np.fromfile(f'{data}/rings.f32', '<f4') if os.path.exists(f'{data}/rings.f32') else None
    def shade(d):
        c = cells(d, n); return colour(f['ice'][c], f['haze'][c])
    wide = min(4 * n, 3600) // 6 * 6; third = wide // 3
    rows = [picture(map_of(shade, wide))]
    if len(sys.argv) > 4:
        rows.append(np.asarray(Image.open(sys.argv[4]).convert('RGB').resize((wide, wide // 2), Image.LANCZOS)))
    high = wide // 4; ours = picture(globe(shade, 40, 14, wide // 2, high, 1.45, (0.6, 0.35, 1), ring)); real = np.zeros_like(ours)
    if len(sys.argv) > 5:
        pic = Image.open(sys.argv[5]).convert('RGB'); pic.thumbnail((wide // 2, high), Image.LANCZOS); y, x = (high - pic.height) // 2, (wide // 2 - pic.width) // 2; real[y:y + pic.height, x:x + pic.width] = np.asarray(pic)
    rows.append(np.hstack([ours, real]))
    rows.append(np.hstack([picture(globe(shade, *v, third, third, 1.05, (0.35, 0.15, 1))) for v in ((0, 5), (140, -25), (0, 88))]))
    Image.fromarray(np.vstack(rows)).save(out)
