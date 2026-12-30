"""How wiggly is a shore? Box counts of the line where the open sea meets land. Real shores worked by waves lie near dimension 1.0 to 1.1,
hills that were only flooded near 1.2 to 1.4. Needs numpy and scipy.
shore.py cell_m name=file.npy ...    heights from sea level, file .npy (square) or raw float32 (square)"""
import sys
import numpy as np
from scipy.ndimage import label


def shore(z):
    """Cells of the open sea that touch land. The open sea is the largest body of water."""
    water, count = label(z < 0)
    sea = water == np.argmax(np.bincount(water.ravel())[1:]) + 1
    near = np.zeros_like(sea); land = ~(z < 0)
    near[1:] |= land[:-1]; near[:-1] |= land[1:]; near[:, 1:] |= land[:, :-1]; near[:, :-1] |= land[:, 1:]
    near[[0, 1, 2, -1, -2, -3]] = False; near[:, [0, 1, 2, -1, -2, -3]] = False
    return sea & near


def measure(z, cell):
    s = shore(z); n = s.shape[0] // 64 * 64; s = s[:n, :n]
    size = np.array([1, 2, 4, 8, 16, 32]); boxes = np.array([s.reshape(n // k, k, n // k, k).any((1, 3)).sum() for k in size])
    steps = np.log(boxes[:-1] / boxes[1:]) / np.log(2)
    return dict(length_km=boxes[0] * cell / 1000, small=steps[:2].mean(), large=steps[2:].mean())


if __name__ == '__main__':
    cell = float(sys.argv[1])
    for a in sys.argv[2:]:
        name, path = a.split('=')
        z = np.load(path) if path.endswith('.npy') else np.fromfile(path, '<f4')
        m = measure(z.reshape(int(round(z.size ** 0.5)), -1), cell)
        print(f"{name:>16}  shore {m['length_km']:7.1f} km   dimension {m['small']:.2f} below {4 * cell:.0f} m, {m['large']:.2f} up to {32 * cell / 1000:.1f} km")
