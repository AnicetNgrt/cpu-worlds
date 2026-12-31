"""Hill-shaded map of land on its face of the cube.
map.py folder level out.png [layer]         the stored tiles of one level, side by side
map.py folder face x y side out.png [layer] a square of a World, folder <data>/<planet>/<level>; what lies beyond the face is cut off
Without a layer: the land in its own colours where they are known, else by height. With one: that layer, from dark (least) to bright (most), over the shaded land.
Needs numpy and Pillow. North is not up in general: x and y are those of the face."""
import pathlib, re, sys
import numpy as np
from PIL import Image
sys.path.insert(0, str(pathlib.Path(__file__).parents[1] / 'state'))
from tile import Tile

MOST = 2048  # pixels along the longer side

def wider(folder, tile, name):
    """The layer from the finest wider tile that has it, cut to this tile."""
    face, level, x, y = tile.face, tile.level, tile.x, tile.y
    for up in range(1, level + 1):
        path = next(iter(folder.glob(f'*-{face}-{level - up}-{x >> up}-{y >> up}.tile')), None)
        if path is None or name not in (t := Tile(path)).raw: continue
        side = 256 >> up; u, v = (x & (1 << up) - 1) * 256 >> up, (y & (1 << up) - 1) * 256 >> up
        part = t.inside(name)[v:v + max(side, 1), u:u + max(side, 1)]
        return np.repeat(np.repeat(part, 256 // part.shape[0], 0), 256 // part.shape[1], 1)
    return np.zeros((256, 256))

def main(folder, level, out, layer=None):
    folder = pathlib.Path(folder); paths = [p for p in folder.glob('*.tile') if p.name.split('-')[2] == str(level)]
    faces = [p.name.split('-')[1] for p in paths]; face = max(set(faces), key=faces.count)
    at = {(int(p.name.split('-')[3]), int(re.split(r'[-.]', p.name)[4])): p for p in paths if p.name.split('-')[1] == face}
    x0, y0 = min(x for x, _ in at), min(y for _, y in at); w, h = max(x for x, _ in at) - x0 + 1, max(y for _, y in at) - y0 + 1
    step = 1
    while max(w, h) * 256 // step > MOST: step *= 2
    side = 256 // step; picture = np.zeros((h * side, w * side, 3), np.uint8)
    def small(a): return a.reshape(side, step, side, step).mean((1, 3))
    grey, seen, least, most = {}, {}, np.inf, -np.inf
    for (x, y), p in at.items():
        t = Tile(p); z = t['ground'] + t.base; gy, gx = np.gradient(z, t.cell_size); gx, gy = gx[8:264, 8:264], gy[8:264, 8:264]
        light = np.clip((gx * .57 + gy * -.57 + .59) / np.sqrt(gx * gx + gy * gy + 1), 0, 1)
        get = lambda name: t.inside(name) if name in t.raw else wider(folder, t, name)
        if layer: value = small(get(layer)); seen[x, y] = value; least, most = min(least, value.min()), max(most, value.max()); grey[x, y] = small(light)
        else:
            sea = small(((get('water') > .2)).astype(float))[..., None]; land = np.stack([small(get(c)) for c in ('red', 'green', 'blue')], -1) * (small(light) * 1.7)[..., None]
            picture[(h - 1 - (y - y0)) * side:(h - (y - y0)) * side, (x - x0) * side:(x - x0 + 1) * side] = np.uint8(255 * np.clip(land * (1 - sea) + sea * np.array([.02, .07, .14]), 0, 1) ** (1 / 2.2))[::-1]
    for (x, y), value in seen.items():
        v = (value - least) / max(most - least, 1e-9); c = np.stack([v, v ** .7 * .9, .35 + .5 * (1 - v)], -1) * (.35 + .65 * grey[x, y])[..., None]
        picture[(h - 1 - (y - y0)) * side:(h - (y - y0)) * side, (x - x0) * side:(x - x0 + 1) * side] = np.uint8(255 * np.clip(c, 0, 1))[::-1]
    Image.fromarray(picture).save(out); print(f'{out}: level {level}, face {face}, {len(at)} tiles, {w * 256} x {h * 256} cells, one pixel is {step} cells' + (f'; {layer} from {least:.4g} to {most:.4g}' if layer else ''))

def world(folder, face, x, y, side, out, layer=None):
    folder = pathlib.Path(folder); face, x, y, side = map(int, (face, x, y, side)); n = 256 << int(folder.name); radius = {'pelagos': 1e7, 'cinder': 1.42e6, 'vesper': 1.4e7, 'glacia': 1.1e7}[folder.parent.name]
    x0, y0, x1, y1 = max(x, 0), max(y, 0), min(x + side, n), min(y + side, n); step = max(1, side // MOST)
    def field(name): return np.asarray(np.memmap(folder / f'{name}.f32', '<f4', 'r', offset=4 * face * n * n, shape=(n, n))[y0:y1, x0:x1], float)
    def small(a): h, w = a.shape[0] // step, a.shape[1] // step; return a[:h * step, :w * step].reshape(h, step, w, step).mean((1, 3))
    z = field('ground'); gy, gx = np.gradient(z, radius * np.pi / 2 / n); steep = np.sqrt(gx * gx + gy * gy + 1); light = small(np.clip((gx * .57 + gy * -.57 + .59) / steep, 0, 1)); high, liquid = small(z), (folder / 'water.f32').exists(); sea = small((z <= 0) & liquid)
    if layer: v = small(field(layer)); least, most = np.percentile(v, (1, 99)); v = np.clip((v - least) / max(most - least, 1e-9), 0, 1); c = np.stack([v, v ** .7 * .9, .35 + .5 * (1 - v)], -1)
    else:
        if not liquid: high = high - np.percentile(high, 5)  # a world without a sea is coloured from its own lowest land
        t = np.clip(high / 3500, 0, 1)[..., None]; low, middle, top = np.array([.30, .34, .20]), np.array([.46, .36, .24]), np.array([.80, .78, .76]); c = np.where(t < .4, low + (middle - low) * t / .4, middle + (top - middle) * (t - .4) / .6)
        if liquid: wet = small((field('water') > .5) & (z > 0))[..., None]; c = c * (1 - wet) + wet * np.array([.10, .25, .45])
    c = c * (light * 1.6)[..., None]; c = c * (1 - sea[..., None]) + sea[..., None] * np.array([.03, .08, .16]) * (1 + np.clip(high, -4000, 0) / 6000)[..., None]
    Image.fromarray(np.uint8(255 * np.clip(c, 0, 1) ** (1 / 1.6))[::-1]).save(out); print(f'{out}: {z.shape[1]} x {z.shape[0]} cells, one pixel is {step} cells, {z.min():.0f} to {z.max():.0f} m')

if __name__ == '__main__': (world if len(sys.argv) > 6 else main)(*sys.argv[1:])
