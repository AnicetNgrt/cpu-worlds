"""Single specks of land or water in pictures from high up: patches under 4 pixels, seen between bigger ones. Needs numpy, scipy, Pillow.
specks.py PICTURES...   one line each: how many specks of land, of water, and how many there are for each 1000 pixels of shore.
Water is told from land by colour alone, bluer than it is red and green. Clouds, haze and the dark side count as neither, and nothing beside them is counted."""
import sys
import numpy as np
from PIL import Image
from scipy.ndimage import binary_dilation, label


def specks(a):
    r, g, b = a.astype(float).transpose(2, 0, 1)
    cloud = (np.minimum(np.minimum(r, g), b) > 135) | (r + g + b < 60)
    water = (b > 1.25 * r) & (b > 1.08 * g)
    counts = []
    for kind in (~water, water):
        parts, _ = label(kind & ~cloud, np.ones((3, 3)))
        size = np.bincount(parts.ravel())
        small = size < 4; small[0] = False
        near, _ = label(small[parts]); hit = np.unique(near[binary_dilation(cloud, iterations=2) & (near > 0)])
        counts.append(near.max() - len(hit))
    shore = (water[1:] != water[:-1])[:, 1:] | (water[:, 1:] != water[:, :-1])[1:]
    return *counts, int((shore & ~binary_dilation(cloud, iterations=2)[1:, 1:]).sum())


if __name__ == '__main__':
    if len(sys.argv) < 2: sys.exit(__doc__)
    for f in sys.argv[1:]:
        land, water, shore = specks(np.asarray(Image.open(f).convert('RGB')))
        print(f'{f:60} land {land:5}  water {water:5}  shore {shore:6} pixels  {1000 * (land + water) / max(shore, 1):6.1f} specks for 1000 of them')
