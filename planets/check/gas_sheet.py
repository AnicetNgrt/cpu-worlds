"""The first moment of the clouds of Aurelia for the live game as a picture: gas_sheet.py aurelia.film out.png
Top left ice, top right haze, bottom left turning, bottom right cloud height. Below: the tint the game makes of them (convection.hpp, gas.tint)."""
import sys
import numpy as np
from PIL import Image
s = np.fromfile(sys.argv[1], np.uint8, 4096 * 2048 * 4, offset=16).reshape(2048, 4096, 4)[::-2, ::2].astype(np.float32) / 255
print('mean', s.mean((0, 1)).round(3), 'spread', s.std((0, 1)).round(3))
half = [np.uint8(255 * s[::2, ::2, k]) for k in range(4)]
tint = np.clip(0.49 + 0.88 * (s[..., 0] - .5) - 0.57 * (s[..., 1] - .5) + 0.23 * (2 * s[..., 3] - 1) + 0.137 * (2 * s[..., 2] - 1), 0, 1)
Image.fromarray(np.vstack([np.hstack(half[:2]), np.hstack(half[2:]), np.uint8(255 * tint)])).save(sys.argv[2])
