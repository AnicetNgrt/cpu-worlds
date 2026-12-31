#!/usr/bin/env python3
"""cloud_globe.py IN OUT: IN-<face>.air and IN-shapes.bin, a planet's weather and the shapes of its clouds (contracts/ready-tiles.md), as the one file that planets/simulate/cloud-globe.hpp maps.
Takes the coarsest ring, adds one column round every face from its neighbours, and halves it for eyes further away."""
import sys, struct, numpy as np
src, out = sys.argv[1:3]; RADIUS = 10007790.  # the sea of Pelagos
N = np.array([[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1]], float)
U = np.array([[0,1,0],[0,-1,0],[-1,0,0],[1,0,0],[0,1,0],[0,1,0]], float)
V = np.array([[0,0,1],[0,0,1],[0,0,1],[0,0,1],[-1,0,0],[1,0,0]], float)
AXIS = np.array([.4300017810761546, -.793849441986747, -.4300017810761546]); SIDE = np.cross([0,1,0], AXIS); SIDE /= np.linalg.norm(SIDE); THIRD = np.cross(AXIS, SIDE)
def read(path):
    f = open(path, 'rb'); h = struct.unpack('<8s4B3Id3ff4f', f.read(64)); assert h[0] == b'CWAIR006', path
    rings = [struct.unpack('<4I2i4f', f.read(40)) for _ in range(h[4])]; f.read(rings[h[6]][1] ** 2 * h[5]); best = None
    for r in rings:
        n, m = r[1] // 8, (r[2] + 7) // 8
        b = np.frombuffer(f.read(n * n * m * 12), dtype=[('place', '<i4'), ('rest', 'V8')])['place'].reshape(m, n, n)
        c = np.frombuffer(f.read(r[3] * 2000), dtype=[('t', 'i1'), ('l', 'u1')]).reshape(-1, 10, 10, 10)
        if best is None or r[8] > best[0][8]: best = (r, b, c)
    r, b, c = best; n, m = b.shape[1], b.shape[0]; T = np.full((m * 8, n * 8, n * 8), -127, np.int8); L = np.full(T.shape, 128, np.uint8)
    z, y, x = np.nonzero(b >= 0); p = b[z, y, x]
    t = T.reshape(m, 8, n, 8, n, 8); l = L.reshape(m, 8, n, 8, n, 8)
    t[z, :, y, :, x, :] = c['t'][p][:, 1:9, 1:9, 1:9]; l[z, :, y, :, x, :] = c['l'][p][:, 1:9, 1:9, 1:9]
    return r, T.transpose(1, 2, 0).astype(np.float32), L.transpose(1, 2, 0).astype(np.float32)
faces = [read(f'{src}-{k}.air') for k in range(6)]; ring = faces[0][0]; most = max(f[0][9] for f in faces); layers = faces[0][1].shape[2]
T = np.stack([f[1] * np.sqrt(f[0][9] / most) for f in faces]); L = np.stack([f[2] for f in faces]); n = T.shape[1]
def border(a):  # one more column on every side: what the neighbouring face has there
    n = a.shape[1]; o = np.zeros((6, n + 2, n + 2) + a.shape[3:], np.float32); o[:, 1:-1, 1:-1] = a
    i = np.arange(-1, n + 1); q = np.pi / 4
    for f in range(6):
        for ys, xs in ((np.full(n + 2, -1), i), (np.full(n + 2, n), i), (i, np.full(n + 2, -1)), (i, np.full(n + 2, n))):
            d = N[f] + U[f] * np.tan(q * ((2 * xs + 1) / n - 1))[:, None] + V[f] * np.tan(q * ((2 * ys + 1) / n - 1))[:, None]
            k = np.abs(d).argmax(1); g = 2 * k + (d[np.arange(n + 2), k] < 0); w = (d * N[g]).sum(1)
            x = np.clip((np.arctan((d * U[g]).sum(1) / w) / q + 1) * n / 2 - .5, 0, n - 1); y = np.clip((np.arctan((d * V[g]).sum(1) / w) / q + 1) * n / 2 - .5, 0, n - 1)
            x0 = np.minimum(x.astype(int), n - 2); y0 = np.minimum(y.astype(int), n - 2); fx, fy = x - x0, y - y0
            if a.ndim == 4: fx, fy = fx[:, None], fy[:, None]
            o[f, ys + 1, xs + 1] = (a[g, y0, x0] * (1 - fx) + a[g, y0, x0 + 1] * fx) * (1 - fy) + (a[g, y0 + 1, x0] * (1 - fx) + a[g, y0 + 1, x0 + 1] * fx) * fy
    return o
at, parts, pos = [], [], 4096
def add(b):
    global pos
    at.append(pos); parts.append(b); pos += len(b); pad = -pos % 4096; parts.append(b'\0' * pad); pos += pad
loss = np.maximum(T, 0) ** 2 * (most / 16129); depth = loss.sum(3) * ring[7]
t, l, levels = T, L, 4
for k in range(levels):
    tb, lb = border(t), border(l); o = np.empty(tb.shape + (2,), np.uint8); o[..., 0] = np.clip(np.rint(tb), -127, 127).astype(np.int8).view(np.uint8); o[..., 1] = np.clip(np.rint(lb), 0, 255); add(o.tobytes())
    if k + 1 < levels:  # the mean of what is lost, and the light of the thicker cells
        h = t.shape[1] // 2; e = np.maximum(t, 0) ** 2; s = lambda a: a.reshape(6, h, 2, h, 2, layers).mean((2, 4)); w = s(e); u = s(t)
        l = np.where(w > 0, s(l * e) / np.maximum(w, 1e-9), s(l)); t = np.where(w > 0, np.sqrt(w), u)
shadow = pos; add(np.clip(np.rint(255 * np.exp(-border(depth) / 8)), 1, 255).astype(np.uint8).tobytes())
R = RADIUS * 1e-6
f = open(src + '-shapes.bin', 'rb'); get = lambda t, *n: np.frombuffer(f.read(int(np.prod(n)) * np.dtype(t).itemsize), t).reshape(n)
magic, L_, W, S, STEPS, PIECES, COLUMNS, period = get('<u4', 8); assert magic == 0x31485343 and S == 512 and STEPS == 64 and COLUMNS == n, 'other shapes than the game reads'
kinds = int(L_) + 1; lost = get('<f4', L_); tiles, F, B = [], [], []
for w in range(W): tiles.append(get('u1', kinds, S >> w, S >> w)); F.append(get('<f4', kinds, 64, 64)); B.append(get('<f4', kinds, 64, 64))
P, Q = (get('u1', 6, PIECES + 2, PIECES + 2, 8)[:, 1:-1, 1:-1] for _ in range(2)); cover = get('u1', 6, n + 2, n + 2); assert not f.read(1)
def around(P):  # the squares beyond the edge: the neighbour's piece, its middle as seen on this face
    n = P.shape[1]; i = np.arange(-1, n + 1); q = np.pi / 4; o = np.zeros((6, n + 2, n + 2, 8), np.uint8); o[:, 1:-1, 1:-1] = P; mid = P[..., :2].view(np.int8) * (.35 / 127)
    for f in range(6):
        for ys, xs in ((np.full(n + 2, -1), i), (np.full(n + 2, n), i), (i, np.full(n + 2, -1)), (i, np.full(n + 2, n))):
            d = N[f] + U[f] * np.tan(q * ((2 * xs + 1) / n - 1))[:, None] + V[f] * np.tan(q * ((2 * ys + 1) / n - 1))[:, None]
            k = np.abs(d).argmax(1); g = 2 * k + (d[np.arange(n + 2), k] < 0); w = (d * N[g]).sum(1)
            x = np.clip(((np.arctan((d * U[g]).sum(1) / w) / q + 1) * n / 2).astype(int), 0, n - 1); y = np.clip(((np.arctan((d * V[g]).sum(1) / w) / q + 1) * n / 2).astype(int), 0, n - 1)
            m = N[g] + U[g] * np.tan(q * ((2 * (x + mid[g, y, x, 0]) + 1) / n - 1))[:, None] + V[g] * np.tan(q * ((2 * (y + mid[g, y, x, 1]) + 1) / n - 1))[:, None]
            w = (m * N[f]).sum(1); mx = (np.arctan((m * U[f]).sum(1) / w) / q + 1) * n / 2 - .5 - xs; my = (np.arctan((m * V[f]).sum(1) / w) / q + 1) * n / 2 - .5 - ys
            e = P[g, y, x].copy(); e[:, 0] = np.clip(np.rint(mx * 127 / .35), -127, 127).astype(np.int8).view(np.uint8); e[:, 1] = np.clip(np.rint(my * 127 / .35), -127, 127).astype(np.int8).view(np.uint8); o[f, ys + 1, xs + 1] = e
    return o
piece = pos; add(around(P).tobytes()); piece2 = pos; add(around(Q).tobytes()); covers = pos; add(cover.tobytes() + b'\0' * 4); tile = []
def through(t):  # what a quadratic B-spline must weigh so that it passes through t
    c = .75 + .25 * np.cos(2 * np.pi * np.fft.fftfreq(t.shape[1])); return np.clip(np.rint(np.fft.ifft2(np.fft.fft2(t) / (c[:, None] * c)).real), 0, 255).astype(np.uint8)
for t in tiles:
    m = t.shape[1]; i = np.arange(m + 2) % m; tile.append(pos); add(through(t)[:, i][:, :, i].tobytes() + b'\0' * 4)
def pairs(a, most): v = np.rint(np.clip(a / most, 0, 1) * 65535).astype(np.uint32); return (v | np.concatenate([v[..., 1:], v[..., -1:]], -1) << 16).astype('<u4').tobytes()
F, B = np.stack(F), np.stack(B)
# Ice stands in the share of the ground that the weather gives it, as the low clouds do: where the tile has its thickest, up to that share. A column of the weather holds what lets through as much light
# as its cloud and its gaps together, so the cloud itself is thicker by what the gaps let pass. How thick clouds of this cover are here: `inside`.
share = (np.arange(64) + .5) / 64; high = loss[..., 2:].sum(3) * ring[7]; part = np.repeat(np.repeat(Q[..., 6] / 255., n // PIECES, 1), n // PIECES, 2)
inside = -np.log(np.clip(1 - (1 - np.exp(-high)) / np.maximum(part, .01), 3e-4, 1)); bins = np.minimum((part * 8).astype(int), 7); typical = np.interp(share * 8 - .5, range(8), [max(np.median(inside[(bins == i) & (high > .1)]), .5) if ((bins == i) & (high > .1)).sum() > 99 else 3 for i in range(8)])
for w in range(W):
    t = tiles[w][-1] / 255.
    for i, c in enumerate(share):
        old = F[w, -1, i].copy(); on = np.clip(((np.quantile(t, c) if c < .98 else 2) - share) * 64 / 3 + .5, 0, 1); here = np.interp(t.ravel(), share, old * on)
        F[w, -1, i] = np.minimum(old * on / here[here > .05].mean() * typical[i] / -np.log(1 - c * (1 - np.exp(-typical[i]))), 250)  # above it the steps of what is written get too wide
thickest, brightest = float(F.max()), float(B.max()); form = pos; add(pairs(F, thickest) + pairs(B, brightest) + b'\0' * 256)
fill = lambda v: list(v) + [0] * (8 - len(v))
head = struct.pack('<8s6I4f9f8f11f8QQ2QQ8Q2Q', b'CWGLOBE3', n, layers, levels, PIECES, kinds, W, R, ring[6], ring[7], ring[8], *SIDE, *THIRD, *AXIS, *([most] * 8), (period or 122718) * 1e-6, *fill(lost * 1e6), thickest, brightest, *fill(at[:levels]), shadow, piece, piece2, covers, *fill(tile), form, pos)
body = b''.join(parts)
open(out, 'wb').write(head.ljust(4096, b'\0') + body)
print(n, 'columns,', layers, 'layers of', ring[7], 'm,', ring[8], 'm wide, most', most, 'share with cloud %.2f' % (depth > .1).mean(), 'depth median of cloud %.1f' % np.median(depth[depth > .1]), pos / 1e6, 'MB')
