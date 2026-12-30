"""Bare grey picture of a height field. Used for our land and for real land alike, so the two can be compared.
shade.py tile out.png    shade.py folder out.png (all tiles side by side)"""
import pathlib, sys
import numpy as np
from PIL import Image


def shade(height, cell, sun=(-1, 1, 1.0)):
    """height[y, x] in metres, y toward north. Sun from the north-west at 35 degrees. Returns uint8 with north up."""
    gy, gx = np.gradient(np.asarray(height, float), cell)
    s = np.array(sun, float); s /= np.linalg.norm(s)
    light = np.clip((-gx * s[0] - gy * s[1] + s[2]) / np.sqrt(gx * gx + gy * gy + 1), 0, 1)
    sky = 1 / np.sqrt(gx * gx + gy * gy + 1)
    return np.uint8(255 * np.clip(0.85 * light + 0.15 * sky, 0, 1) ** (1 / 1.8))[::-1]


if __name__ == '__main__':
    sys.path.insert(0, str(pathlib.Path(__file__).parents[1] / 'state'))
    from tile import Tile
    src = pathlib.Path(sys.argv[1])
    tiles = [src] if src.is_file() else sorted(src.glob('*.tile'), key=lambda p: int(p.name.split('-')[2]))
    pics = [shade((t := Tile(p)).inside('ground') + t.base, t.cell_size) for p in tiles]
    cols = min(4, len(pics)); rows = -(-len(pics) // cols)
    sheet = np.zeros((rows * 260, cols * 260), np.uint8)
    for i, p in enumerate(pics):
        r, c = divmod(i, cols); sheet[r * 260:r * 260 + 256, c * 260:c * 260 + 256] = p
    Image.fromarray(sheet).save(sys.argv[2])
