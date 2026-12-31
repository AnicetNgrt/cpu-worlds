"""Hill-shaded map of the stored tiles of one level, laid side by side as they lie on their face of the cube.
map.py folder level out.png [layer]   Without a layer: the land in its own colours. With one: that layer, from dark (least) to bright (most), over the shaded land.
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

if __name__ == '__main__': main(*sys.argv[1:])
