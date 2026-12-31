"""One file of decks of live_weather as plain bytes, and what is in it.   decks.py <file.decks> [<out.u8>]
The other way, bytes that were drawn finer or changed back into the block of clouds that the game reads:   decks.py <clouds.u8> <file.air> <out.air>, rain and snow are those of file.air where these clouds are.
Out: 17 fields in the order of DECKS (simulate/clouds.hpp), each 6 faces of 1024 rows and columns. b/255 for cover, 40 b m for base and top of the low deck and 80 b m of the high one,
(b/16)^2 for thickness and mm/h of rain, (b/64)^2 where the weather has less than 16 of both, as it says when it is read, (b - 128)/2 m/s for winds, b/10 K for the lid, 80 b m for the height over which it snows. Where a cover is 0, base, top and thickness say nothing. Needs numpy and zstd."""
import struct, subprocess, sys
import numpy as np
DECKS = 'low_cover low_base low_top low_thick high_cover high_base high_top high_thick base_east base_north top_east top_north high_east high_north deck_rain deck_lid deck_thaw'.split()


def read(path):
    raw = subprocess.run(['zstd', '-dcq', path], capture_output=True, check=True).stdout; _, n, fields, steps, second = struct.unpack('<IIIId', raw[:24]); at = 32; out = []
    for f in range(fields):
        row = n // (1 if f < 4 else 2 if f < 8 else 4); v = np.cumsum(np.frombuffer(raw, np.uint8, 6 * row * row, at).reshape(-1, row), 1, dtype=np.uint8).reshape(6, row, row)
        at += v.size; k = n // row; v = v.repeat(k, 1).repeat(k, 2) if DECKS[f] in ('high_base', 'high_top') else v  # a height beside clear air says nothing, so it is not mixed
        if v.shape[1] < n:  # the first of every k cells is stored: evenly between them
            for axis in (1, 2): a = np.moveaxis(v, axis, -1).astype(np.float32); w = np.arange(k) / k; b = np.concatenate([a[..., 1:], a[..., -1:]], -1); v = np.moveaxis((a[..., None] * (1 - w) + b[..., None] * w).reshape(*a.shape[:-1], -1), -1, axis)
            v = np.uint8(v + .5)
        out.append(v)
    return second, steps or 16, np.stack(out)


def block(path, old, to):
    from pathlib import Path
    sys.path.insert(0, str(Path(__file__).parent.parent / 'check')); from globe import cells
    W, H, S, HEIGHTS = 640, 320, 7, np.array([0, 640, 1480, 2630, 4170, 6210, 8880, 12400, 17200.])  # as in weather.cpp
    raw = bytearray(subprocess.run(['zstd', '-dcq', old], capture_output=True, check=True).stdout); size = Path(path).stat().st_size // (6 * 1024 * 1024); b = np.memmap(path, np.uint8, 'r').reshape(size, -1); dark = np.zeros((8, H, W), np.float32)
    A = np.array([.4300017810761546, -.793849441986747, -.4300017810761546]); SIDE = np.array([A[2], 0, -A[0]]) / np.hypot(A[0], A[2]); THIRD = np.cross(A, SIDE)  # as in frame.hpp
    la = (np.arange(H) / (H - 1) - .5) * np.pi; lo = (np.arange(W) / W - .5) * 2 * np.pi; la, lo = np.meshgrid(la, lo, indexing='ij')
    d = np.stack([np.cos(la) * np.sin(lo), np.sin(la), np.cos(la) * np.cos(lo)], -1); e = np.stack([np.cos(lo), 0 * lo, -np.sin(lo)], -1); n = np.cross(d, e)
    for j in range(S):
        for i in range(S):
            q = d + e * ((i + .5) / S - .5) * np.pi / H + n * ((j + .5) / S - .5) * np.pi / H; q /= np.linalg.norm(q, axis=-1, keepdims=True); c = cells(np.stack([q @ SIDE, q @ THIRD, q @ A], -1), 1024)
            for deck, metres in ((0, 40), (1, 80)):
                cover, base, top, thick = (b[4 * deck + k][c].astype(np.float32) for k in range(4)); base, top = base * metres, np.maximum(top * metres, base * metres + 100); all = cover / 255 * (thick / 16) ** 2 / (top - base) / S ** 2
                for k in range(8): dark[k] += all * np.clip(np.minimum(top, HEIGHTS[k + 1]) - np.maximum(base, HEIGHTS[k]), 0, None) / (HEIGHTS[k + 1] - HEIGHTS[k])
    # How much of each layer is ice stays as it was there: a thickness of 1 takes 6.67 g/m2 of drops of 10 micrometres, 21.4 of crystals of 35.
    was = np.frombuffer(raw, np.uint8, 2 * dark.size, 32).reshape(2, 8, H, W) / np.float32(255); was = (.63 * was / (1.001 - was)) ** 2 / np.array([6.67, 21.4], np.float32)[:, None, None, None]; both = was.sum(0); usual = was.sum((2, 3), keepdims=True) / both.sum((1, 2))[None, :, None, None]
    grams = dark * np.where(both > 1e-5, was / np.maximum(both, 1e-9), usual) * np.array([6.67, 21.4])[:, None, None, None]
    root = np.sqrt(grams); code = np.uint8(255 * root / (.63 + root) + .5); raw[32:32 + code.size] = code.tobytes()
    above = dark * np.diff(HEIGHTS)[:, None, None]; above = above[::-1].cumsum(0)[::-1]; falls = np.frombuffer(raw, np.uint8, -1, 32 + code.size).reshape(2, 8, H, W) * (above > 3); raw[32 + code.size:] = falls.astype(np.uint8).tobytes()  # rain comes out of clouds
    subprocess.run(['zstd', '-qf', '-19', '-T0', '-o', to], input=bytes(raw), check=True)


def main(path, to=None, out=None):
    if out: return block(path, to, out)
    second, steps, b = read(path); n = b.shape[-1]; x = np.tan(np.pi / 4 * ((np.arange(n) + .5) / n * 2 - 1)); size = np.broadcast_to((1 + x * x) * (1 + x[:, None] ** 2) / (1 + x * x + x[:, None] ** 2) ** 1.5, (6, n, n)); mean = lambda v: float((v * size).sum() / size.sum())
    cover = [b[k] / np.float32(255) for k in (0, 4)]; print(f'second {second:.0f}: under cloud {mean(1 - (1 - cover[0]) * (1 - cover[1])):.3f}, rain {mean((b[14] / steps) ** 2) * 8766:.0f} mm a year, thickness and rain are (b/{steps})^2')
    for name, c, k in (('low', cover[0], 3), ('high', cover[1], 7)): t = (b[k][c > .02] / steps) ** 2; print(f'{name:5} cover {mean(c):.3f}, optical thickness of a tenth, a quarter, half, three quarters, nine tenths:', *np.percentile(t, (10, 25, 50, 75, 90)).round(1 if steps == 16 else 3))
    if to: b.tofile(to)


if __name__ == '__main__': main(*sys.argv[1:])
