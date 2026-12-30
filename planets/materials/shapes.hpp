// Small shapes on the ground: single stones, broken rock, blocks between cracks, mud plates, crystals.
// Everything is a thing with its own place, size and turn, found from the place in planet axes, so it is the same from every tile and machine.
// Things of one class live in square cells of 2^k metres. A thing never reaches further than half a cell, so 4 cells are enough. Plates look at 9.
#pragma once
#include "vector.hpp"
namespace cw::material::detail {
// Two flat directions on the ground and a lattice of whole numbers laid on it. The lattice is a turned copy of the planet axes with whole
// coefficients (1/32), so its cells are exact and have no seams between tiles. It is the same for about 1,000 km, then turns with the planet.
// On cliffs it stands upright and faces one of 8 compass directions.
struct Frame {
  I u, v; F fu, fv;            // place on the lattice: 1/2048 m and rest
  F uu, vu, vv;                // true metres on the ground = (uu * du, vu * du + vv * dv)
  F lean;                      // lattice area for each true area
  F ax, ay, az, bx, by, bz;    // the two flat directions, in planet axes
};
struct V { F x, y, z; };
CW_IN F along(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
CW_IN V turned(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }  // cross product
CW_IN V sized(V a, F s) { return {a.x * s, a.y * s, a.z * s}; }
CW_IN V plus(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
CW_IN V unit(V a) { return sized(a, 1 / root(along(a, a) + 1e-12f)); }
CW_IN V choose(I c, V a, V b) { return {c ? a.x : b.x, c ? a.y : b.y, c ? a.z : b.z}; }
CW_IN F nearest(F v) { return whole(v + 0.5f); }
CW_IN Frame make_frame(I x, I y, I z, F fx, F fy, F fz, V n, V up) {
  up = unit({nearest(up.x * 8), nearest(up.y * 8), nearest(up.z * 8)});
  V a = unit(choose(size(up.z) > 0.95f, V{f(0), f(1), f(0)}, V{-up.y, up.x, f(0)})), b = turned(up, a);
  F steep = along(n, up), ha = along(n, a), hb = along(n, b), hl = 1 / root(ha * ha + hb * hb + 1e-9f); I cliff = steep < 0.6f;
  V face = plus(sized(a, nearest(ha * hl * 1.2f)), sized(b, nearest(hb * hl * 1.2f)));
  a = choose(cliff, unit(turned(up, face)), a); b = choose(cliff, up, b);
  a = sized(a, f(32)); b = sized(b, f(32)); a = {nearest(a.x), nearest(a.y), nearest(a.z)}; b = {nearest(b.x), nearest(b.y), nearest(b.z)};
  Frame g; auto to_int = [](F v) { return __builtin_convertvector(v, I); }; V rest{fx, fy, fz};
  F ru = along(a, rest), rv = along(b, rest), wu = whole(ru), wv = whole(rv); g.fu = ru - wu; g.fv = rv - wv;
  g.u = (I)((U)x * (U)to_int(a.x) + (U)y * (U)to_int(a.y) + (U)z * (U)to_int(a.z) + (U)to_int(wu)); g.v = (I)((U)x * (U)to_int(b.x) + (U)y * (U)to_int(b.y) + (U)z * (U)to_int(b.z) + (U)to_int(wv));
  a = sized(a, f(1 / 32.f)); b = sized(b, f(1 / 32.f));
  V t1 = unit(plus(a, sized(n, -along(n, a)))), t2 = turned(n, t1);
  g.uu = 1 / along(a, t1); g.vv = 1 / along(b, t2); g.vu = -along(b, t1) * g.uu * g.vv; g.lean = size(along(a, t1) * along(b, t2));
  g.ax = t1.x; g.ay = t1.y; g.az = t1.z; g.bx = t2.x; g.by = t2.y; g.bz = t2.z; return g;
}
// The lattice for things of 2^k metres. Each size has its own turn, so that no direction stands out.
struct Place { I u, v; F du, dv, m11, m12, m21, m22; };  // cell, place inside it 0-1, and (du, dv) in cells -> flat place in cells
CW_IN Place place(const Frame& g, int k) {
  static constexpr int A[5] = {31, 26, 17, 7, -5}, B[5] = {8, 19, 27, 31, 32}; const int t = (k + 20) % 5, a = A[t], b = B[t], s = k + 16;
  F fu = float(a) * g.fu + float(b) * g.fv, fv = float(a) * g.fv - float(b) * g.fu, wu = whole(fu), wv = whole(fv); Place q;
  I u = g.u * a + g.v * b + __builtin_convertvector(wu, I), v = g.v * a - g.u * b + __builtin_convertvector(wv, I);
  const float m = 1 / float(1 << s); const int mask = (1 << s) - 1;
  q.u = u >> s; q.v = v >> s; q.du = (real(u & mask) + (fu - wu)) * m; q.dv = (real(v & mask) + (fv - wv)) * m;
  const float l = 32 / float(a * a + b * b), c = float(a) * l, d = float(b) * l;  // back to the frame
  q.m11 = g.uu * c; q.m12 = g.uu * -d; q.m21 = g.vu * c + g.vv * d; q.m22 = g.vv * c - g.vu * d; return q;
}
CW_IN U shuffle(U h) { h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; return h ^ (h >> 15); }
inline constexpr uint32_t STEP_U = 0x9e3779b1u, STEP_V = 0x85ebca77u;  // the name of the cell (u + a, v + b) is shuffle(key + a * STEP_U + b * STEP_V)
CW_IN U key_of(I u, I v, uint32_t seed) { return (U)u * STEP_U + (U)v * STEP_V + seed; }
CW_IN F byte(U h, int n) {  // 0-1
  return n == 3 ? mad(real((I)(h >> 24)), f(1 / 256.f), f(1 / 512.f)) : mad(real((I)(h & (255u << (8 * n)))), f(1 / float(256u << (8 * n))), f(1 / 512.f));
}

// The same place, pushed sideways by a slow, smooth amount, so that outlines are not straight or perfectly round.
CW_IN Place bent(const Frame& g, int k, float push, uint32_t seed) {
  Place q = place(g, k); F a = q.du * q.du * (3 - 2 * q.du), b = q.dv * q.dv * (3 - 2 * q.dv); seed ^= 0x5bd1e995u;
  U key = key_of(q.u, q.v, seed), h00 = shuffle(key), h10 = shuffle(key + STEP_U), h01 = shuffle(key + STEP_V), h11 = shuffle(key + STEP_U + STEP_V);
  auto push_by = [&](int n) { return (mix(mix(byte(h00, n), byte(h10, n), a), mix(byte(h01, n), byte(h11, n), a), b) - 0.5f) * (2 * push); };
  q.du += push_by(0); q.dv += push_by(1);
  I du = q.du >= 1 ? I{} + 1 : q.du < 0 ? I{} - 1 : I{}, dv = q.dv >= 1 ? I{} + 1 : q.dv < 0 ? I{} - 1 : I{};
  q.u += du; q.v += dv; q.du -= real(du); q.dv -= real(dv); return q;
}
CW_IN float cell_size(int k) { return k >= 0 ? float(1 << k) : 1 / float(1 << -k); }

// How well a thing can be seen that is this many pixels wide.
CW_IN F visible(F pixels) { return step(pixels, 2, 5); }

// 32 directions around the circle.
struct Turns { float x[32], y[32]; };
constexpr Turns make_turns() {  // by turning one step at a time
  Turns t{}; double x = 1, y = 0; const double c = 0.98078528040323043, s = 0.19509032201612825;
  for (int i = 0; i < 32; i++) { t.x[i] = float(x); t.y[i] = float(y); double n = x * c - y * s; y = x * s + y * c; x = n; }
  return t;
}
inline constexpr Turns TURNS = make_turns();
CW_IN U next(U h) { return (h ^ (h >> 13)) * 0x5bd1e995u; }

struct Stones { F mask, height, slope1, slope2, tone, hue, lot; };
struct Shadow { F x[4], y[4], z[4], sx[4], sy[4], sz[4]; F top; };  // to cast shadows afterwards; z is huge where there is no stone
// filled: how many of the cells hold a stone, 0-1.
CW_IN Stones stones(const Frame& g, int k, F filled, F roundness, F pixel, F s1, F s2, Shadow& shadow) {
  const uint32_t seed = uint32_t(k * 0x6c8e9cf5 + 17); const float c = cell_size(k);
  Place q = bent(g, k, 0.16f, seed); I left = q.du < 0.5f, below = q.dv < 0.5f;  // -1 where true
  U key = key_of(q.u + left, q.v + below, seed); F u0 = left ? q.du + 1 : q.du, v0 = below ? q.dv + 1 : q.dv;
  U names[4]; I here[4], some{}; for (int n = 0; n < 4; n++) { names[n] = shuffle(key + (n & 1) * STEP_U + (n >> 1) * STEP_V); here[n] = byte(next(names[n]) ^ names[n], 2) * 0.996f < filled; some |= here[n]; }
  if (!any(some)) { for (int n = 0; n < 4; n++) shadow.z[n] = f(1e3f), shadow.x[n] = shadow.y[n] = shadow.sx[n] = shadow.sy[n] = f(0), shadow.sz[n] = f(1); shadow.top = f(-1); return Stones{}; }
  // The one on top, roughly.
  F best = f(-1e9f), X{}, Y{}, ia{}, ib{}, flat{}, sunk{}, tx{}, ty{}; U h{}; shadow.top = f(-1);
  for (int n = 0; n < 4; n++) {
    U a = names[n], b = next(a);
    F du = u0 - float(n & 1) - byte(a, 0), dv = v0 - float(n >> 1) - byte(a, 1);  // in cells
    F p1 = mad(q.m11, du, q.m12 * dv), p2 = mad(q.m21, du, q.m22 * dv); I turn = (I)(b >> 27);
    F nx = pick(TURNS.x, turn), ny = pick(TURNS.y, turn), na = 2 + 0.95f * byte(a, 2), nb = na * (1 + 0.55f * byte(b, 0)), nf = (0.085f + 0.045f * byte(b, 1)) * (4.94f - na);
    F Xn = mad(p1, nx, p2 * ny) * na, Yn = mad(p2, nx, -p1 * ny) * nb, deep = mad(byte(a, 3), 0.4f * byte(b, 2), f(0.05f)), rise = (1 - deep - mad(Xn, Xn, Yn * Yn)) * nf;
    I there = here[n]; rise = there ? rise : f(-1e9f);
    shadow.x[n] = Xn; shadow.y[n] = Yn; shadow.z[n] = there ? deep : f(1e3f); shadow.sx[n] = mad(s1, nx, s2 * ny) * na * nf; shadow.sy[n] = mad(s2, nx, -s1 * ny) * nb * nf; shadow.sz[n] = nf;
    I in = rise > best; best = in ? rise : best; X = in ? Xn : X; Y = in ? Yn : Y; ia = in ? na : ia; ib = in ? nb : ib; flat = in ? nf : flat; sunk = in ? deep : sunk; tx = in ? nx : tx; ty = in ? ny : ty; h = in ? b : h;
    shadow.top = in ? f(float(n)) : shadow.top;
  }
  // Its shape. Broken stone: a leaning top and six sides. Worn stone: a dome.
  U h2 = next(h), h3 = next(h2), h4 = next(h3);
  F z = 0.72f + (byte(h2, 0) - 0.5f) * X + (byte(h2, 1) - 0.5f) * Y, zx = byte(h2, 0) - 0.5f, zy = byte(h2, 1) - 0.5f;
  auto side = [&](float ex, float ey, F one, F two) {
    F t = X * ex + Y * ey; I minus = t < 0; F reach = 2.05f + 1.15f * (minus ? one : two); reach = minus ? -reach : reach; F w = 1.9f - t * reach; I in = w < z;
    z = in ? w : z; zx = in ? -ex * reach : zx; zy = in ? -ey * reach : zy;
  };
  side(1, 0, byte(h3, 0), byte(h3, 1)); side(0.42f, 0.907f, byte(h3, 2), byte(h3, 3)); side(-0.6f, 0.8f, byte(h4, 0), byte(h4, 1));
  F m = X * X + Y * Y, dome = root(hi(1 - m, f(0.004f))), id = 1 / dome;
  z = mix(z, m < 1 ? dome : 1 - m, roundness); zx = mix(zx, -X * id, roundness); zy = mix(zy, -Y * id, roundness);
  F d1 = zx * ia * flat, d2 = zy * ib * flat, steep = root(d1 * d1 + d2 * d2) + 0.3f, limit = lo(f(1), 2.5f / steep);
  Stones r; r.slope1 = (d1 * tx - d2 * ty) * limit; r.slope2 = (d1 * ty + d2 * tx) * limit;
  F tall = best > -1e8f ? (z - sunk) * flat * c : f(-1e3f); r.mask = clamp(tall / (steep * pixel) + 0.5f, 0, 1); r.height = hi(tall, f(0));
  r.tone = byte(h4, 2) * 2 - 1; r.hue = byte(h4, 3) * 2 - 1; r.lot = byte(h, 3); return r;
}
// Light from the sun that reaches a point `height` metres above the ground, past the stones of one class.
CW_IN F past_stones(const Shadow& s, int k, F height, I own) {
  const float ic = 1 / cell_size(k); F most = f(-1);
  for (int n = 0; n < 4; n++) {
    F Z = height * ic / s.sz[n] + s.z[n], b = mad(s.x[n], s.sx[n], mad(s.y[n], s.sy[n], Z)), d = mad(s.sx[n], s.sx[n], mad(s.sy[n], s.sy[n], f(1))), c = mad(s.x[n], s.x[n], mad(s.y[n], s.y[n], mad(Z, Z, f(-0.88f))));
    F cut = (b * b - d * c) / d; cut = own & (s.top == float(n)) ? f(-1) : cut; most = b < 0 ? hi(most, cut) : most;
  }
  return 1 - step(most, 0, 0.12f);
}

// Plates of a broken surface: the pieces of rock between joints and old breaks, mud between drying cracks, crystals.
// square: 1 blocks along the main crack direction (d1, d2), 0 any direction.
struct Plates {
  F edge;               // to the nearest border, in cells
  F to1, to2;           // direction toward the neighbour
  F a, b, c, other;     // four numbers of this plate, 0-1; the first number of the neighbour
};
CW_IN Plates plates(const Frame& g, int k, F square, F d1, F d2, int salt) {
  const uint32_t seed = uint32_t(k * 0x6c8e9cf5 + salt);
  Place q = bent(g, k, 0.22f, seed); F m1 = f(1e9f), m2 = f(1e9f), x1 = f(0), y1 = f(0), x2 = f(0), y2 = f(0); U n1{}, n2{};
  U key = key_of(q.u, q.v, seed);
  for (int n = 0; n < 9; n++) {
    U h = shuffle(key + uint32_t(n % 3 - 1) * STEP_U + uint32_t(n / 3 - 1) * STEP_V);
    F du = q.du - float(n % 3 - 1) - byte(h, 0), dv = q.dv - float(n / 3 - 1) - byte(h, 1);
    F p1 = mad(q.m11, du, q.m12 * dv), p2 = mad(q.m21, du, q.m22 * dv), X = mad(p1, d1, p2 * d2), Y = mad(p2, d1, -p1 * d2) * 1.35f; X = X * X; Y = Y * Y;
    F m = mix(mad(p1, p1, p2 * p2), hi(X, Y), square);  // squared distance
    I in = m < m1, closer = m < m2;
    m2 = in ? m1 : closer ? m : m2; x2 = in ? x1 : closer ? p1 : x2; y2 = in ? y1 : closer ? p2 : y2; n2 = in ? n1 : closer ? h : n2;
    m1 = in ? m : m1; x1 = in ? p1 : x1; y1 = in ? p2 : y1; n1 = in ? h : n1;
  }
  Plates r; F tx = x1 - x2, ty = y1 - y2, il = 1 / root(tx * tx + ty * ty + 1e-4f); r.to1 = tx * il; r.to2 = ty * il;
  r.edge = (m2 - m1) * 0.5f * il; r.a = byte(n1, 2); r.b = byte(n1, 3); r.c = byte(next(n1), 3); r.other = byte(n2, 2);
  return r;
}
// Facets: a broken surface is made of small flat faces of every size. Real breaks are rough at all scales with the same law
// (height grows with size^0.8, Bouchaud 1997), so slopes grow slowly toward small sizes. Height and slope for a cell of 1.
struct Facets { F height, slope1, slope2; };
CW_IN Facets facets(const Frame& g, int k) {
  const uint32_t seed = uint32_t(k * 0x6c8e9cf5 + 0x2f1b); Place q = bent(g, k, 0.3f, seed);
  U key = key_of(q.u, q.v, seed); F h00 = byte(shuffle(key), 2), h10 = byte(shuffle(key + STEP_U), 2), h01 = byte(shuffle(key + STEP_V), 2), h11 = byte(shuffle(key + STEP_U + STEP_V), 2);
  // Two triangles, split along the flatter diagonal.
  I one = size(h00 - h11) < size(h10 - h01), low = one ? q.du > q.dv : q.du + q.dv > 1;
  F hu = (one ? low : ~low) ? h10 - h00 : h11 - h01, hv = low ? h11 - h10 : h01 - h00;
  F at = one ? h00 + hu * q.du + hv * q.dv : low ? h11 + hu * (q.du - 1) + hv * (q.dv - 1) : h00 + hu * q.du + hv * q.dv;
  Facets r; F det = 1 / (q.m11 * q.m22 - q.m12 * q.m21); r.height = at - 0.5f; r.slope1 = (hu * q.m22 - hv * q.m21) * det; r.slope2 = (hv * q.m11 - hu * q.m12) * det; return r;
}
// Ledges: plates of broken rock lie at different heights and lean a little; between them stands a steep face.
struct Ledges { F height, slope1, slope2, tone, stain; };
CW_IN Ledges ledges(const Frame& g, int k, F square, F d1, F d2, F drop) {  // drop: greatest step, in cells
  Plates t = plates(g, k, square, d1, d2, 31);
  F rise = t.other - t.a; rise = rise * rise * rise * drop; F wide = size(rise) * 0.35f, face = clamp((wide - t.edge) * 40 + 0.5f, 0, 1), steep = (rise < 0 ? f(-1.4f) : f(1.4f));
  Ledges r; r.slope1 = mix((t.b - 0.5f) * drop * 0.6f, steep * t.to1, face); r.slope2 = mix((t.c - 0.5f) * drop * 0.6f, steep * t.to2, face);
  r.height = (t.a - 0.5f) * drop; r.tone = t.b * 2 - 1; r.stain = t.c * 2 - 1; return r;
}
}  // namespace cw::material::detail
