"""Puts pictures of patch.cpp side by side, with a scanned ground in the same light in front if there is one.
sheet.py out.jpg <pixel m> <side px> name.f32[:scan folder/name:width of the scan in m] ..."""
import pathlib, sys
import numpy as np
from PIL import Image, ImageDraw

SUN = np.array([np.cos(.663) * np.cos(2.3), np.cos(.663) * np.sin(2.3), np.sin(.663)])


def scan(path, width, pixel, side):  # albedo and normals of a scan, lit like patch.cpp
    d = Image.open(path + '_diff.jpg').convert('RGB'); n = Image.open(path + '_nor.jpg').convert('RGB')
    part = min(1, side * pixel / width); d, n = (i.crop((0, 0, round(i.width * part), round(i.height * part))) for i in (d, n))
    size = max(1, round(width * part / pixel)); reps = -(-side // size)
    d, n = (np.asarray(i.resize((size, size), Image.BOX if size < i.width else Image.BICUBIC), float) / 255 for i in (d, n))
    d = np.where(d < .04045, d / 12.92, ((d + .055) / 1.055) ** 2.4); n = n * 2 - 1; n /= np.linalg.norm(n, axis=2, keepdims=True)
    light = np.clip(n @ SUN, 0, None)[..., None] * [1, .93, .82] + (.5 + .5 * n[..., 2:]) * [.16, .21, .30]
    return np.tile(d * light, (reps, reps, 1))[:side, :side]


def show(v, gain):
    v = np.clip(v * gain, 0, None); v = v * (1 + v / 9) / (1 + v)
    return Image.fromarray(np.uint8(255 * np.clip(np.where(v < .0031308, v * 12.92, 1.055 * v ** (1 / 2.4) - .055), 0, 1)))


if __name__ == '__main__':
    out, pixel, side = sys.argv[1], float(sys.argv[2]), int(sys.argv[3]); pics = []
    for item in sys.argv[4:]:
        name, *real = item.split(':'); ours = np.fromfile(name, np.float32).reshape(side, side, 3)
        if real:
            pics.append(('scan ' + pathlib.Path(real[0]).name, scan(real[0], float(real[1]), pixel, side)))
        pics.append((pathlib.Path(name).stem, ours))
    cols = min(4, len(pics)); rows = -(-len(pics) // cols); sheet = Image.new('RGB', (cols * (side + 4), rows * (side + 18)))
    for i, (title, v) in enumerate(pics):
        at = (i % cols * (side + 4), i // cols * (side + 18)); sheet.paste(show(v, .55 / max(.12, float(v.mean()))), (at[0], at[1] + 14)); ImageDraw.Draw(sheet).text(at, f'{title}  {pixel * 1000:g} mm per pixel', fill='white')
    sheet.save(out, quality=92)
