"""Measures the clumps in a piece of ring from simulate/ring_blocks.cpp: distance between them and how far they trail.
ring_clumps.py in.blocks"""
import sys
import numpy as np

raw = np.fromfile(sys.argv[1], '<f8', 6); side, turn, slide, sheet, place, _ = raw
b = np.fromfile(sys.argv[1], '<f4', offset=48).reshape(-1, 4); n = 256
mass, _, _ = np.histogram2d(b[:, 1], b[:, 0], n, [[0, side]] * 2, weights=np.minimum(b[:, 3], 1) ** 2)   # shade, not mass: a few big blocks would hide the pattern
wave = np.hanning(n); s = np.abs(np.fft.fft2((mass / mass.mean() - 1) * np.outer(wave, wave))) ** 2
k = np.fft.fftfreq(n, side / n) * 2 * np.pi; ky, kx = np.meshgrid(k, k, indexing='ij'); size = np.hypot(kx, ky)
want = 4 * np.pi ** 2 * 6.674e-11 * sheet / turn ** 2
use = (size > 2 * np.pi / (2.5 * want)) & (size < 2 * np.pi / (0.3 * want)); level = np.median(s[(size > 4 * np.pi / (0.3 * want)) & (size < 6 * np.pi / (0.3 * want))]) / np.log(2); s = np.where(use, np.maximum(s - level, 0), 0)  # without the grain of single blocks
# Mean direction of the pattern from the second moments: the waves point across the clumps.
a = 0.5 * np.arctan2(2 * (s * kx * ky).sum(), (s * (kx ** 2 - ky ** 2)).sum())
print(f'clumps every {2 * np.pi / ((s * size).sum() / s.sum()):.0f} m on average, theory for the fastest growing {want:.0f} m')
print(f'they trail by {abs(np.degrees(a)):.0f} degrees from the direction of flight ({"trailing" if a > 0 else "leading"}), Saturn and simulations by others: 15 to 28')
print(f'thickest place against the mean, over {side / 32:.0f} m: {mass.reshape(32, n // 32, 32, n // 32).sum((1, 3)).max() / mass.sum() * 1024:.1f} times the shade')
