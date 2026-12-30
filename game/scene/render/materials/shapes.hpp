// Small shapes on the ground: single stones, broken rock, blocks between cracks, mud plates, crystals.
// Everything is a thing with its own place, size and turn, found from the place in planet axes, so it is the same from every tile and machine.
// Things of one class live in square cells of 2^k metres. A thing never reaches further than half a cell, so 4 cells are enough. Plates look at 9.
#pragma once
#include "vector.hpp"
namespace cw::material::detail {
// Two flat directions on the ground and a lattice of whole numbers laid on it. The lattice is a turned copy of the planet axes with whole
// coefficients (1/32), so its cells are exact and have no seams between tiles. It is the same for about 1,000 km, then turns with the planet.
// On cliffs it stands upright and faces one of 8 compass directions. Close to a switch `sure` falls from 1 to 0.5: there look() draws the ground
// on both lattices (other = the second one) and lets the higher shape win.
struct Turned { I u, v; F fu, fv, m11, m12, m21, m22, back; };  // back: 1 / determinant of m
struct Frame {
  Turned turned[5];            // the lattice in five turns, see place()
  I u, v; F fu, fv;            // place on the lattice: 1/2048 m and rest
  F uu, vu, vv;                // true metres on the ground = (uu * du, vu * du + vv * dv)
  F lean;                      // lattice area for each true area
  F sure;                      // see above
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
// The lattice for things of 2^k metres. Each size has its own turn, so that no direction stands out.
inline constexpr int TURN_A[5] = {31, 26, 17, 7, -5}, TURN_B[5] = {8, 19, 27, 31, 32};
CW_IN void turn_all(Frame& g, F back) {
  for (int t = 0; t < 5; t++) {
    const int a = TURN_A[t], b = TURN_B[t]; Turned& q = g.turned[t]; F fu = float(a) * g.fu + float(b) * g.fv, fv = float(a) * g.fv - float(b) * g.fu, wu = whole(fu), wv = whole(fv);
    q.u = g.u * a + g.v * b + __builtin_convertvector(wu, I); q.v = g.v * a - g.u * b + __builtin_convertvector(wv, I); q.fu = fu - wu; q.fv = fv - wv;
    const float l = 32 / float(a * a + b * b), c = float(a) * l, d = float(b) * l; q.m11 = g.uu * c; q.m12 = g.uu * -d; q.m21 = g.vu * c + g.vv * d; q.m22 = g.vv * c - g.vu * d; q.back = back * (float(a * a + b * b) * (1 / 1024.f));  // back to the frame
  }
}
CW_IN Frame make_frame(I x, I y, I z, F fx, F fy, F fz, V n, V up, bool other) {
  up = unit({nearest(up.x * 8), nearest(up.y * 8), nearest(up.z * 8)});
  V a = unit(choose(size(up.z) > 0.95f, V{f(0), f(1), f(0)}, V{-up.y, up.x, f(0)})), b = turned(up, a);
  F steep = along(n, up), closest = f(9); I cliff = steep < 0.6f;
  if (any(steep < 0.65f)) {
    F ha = along(n, a), hb = along(n, b), hl = 1 / root(ha * ha + hb * hb + 1e-9f);
    ha *= hl; hb *= hl; F qa = nearest(ha * 1.2f), qb = nearest(hb * 1.2f);
    F to_cliff = size(steep - 0.6f) * 25, to_a = cliff ? size(size(ha) - 0.41667f) * 20 : f(9), to_b = cliff ? size(size(hb) - 0.41667f) * 20 : f(9); closest = lo(to_cliff, lo(to_a, to_b));
    if (other) {
      I flip = to_cliff <= closest, flip_a = ~flip & (to_a <= closest), flip_b = ~flip & ~flip_a; cliff ^= flip;
      qa = flip_a ? (qa != 0 ? f(0) : ha < 0 ? f(-1) : f(1)) : qa; qb = flip_b ? (qb != 0 ? f(0) : hb < 0 ? f(-1) : f(1)) : qb;
    }
    V face = plus(sized(a, qa), sized(b, qb));
    a = choose(cliff, unit(turned(up, face)), a); b = choose(cliff, up, b);
  }
  a = sized(a, f(32)); b = sized(b, f(32)); a = {nearest(a.x), nearest(a.y), nearest(a.z)}; b = {nearest(b.x), nearest(b.y), nearest(b.z)};
  Frame g; g.sure = lo(0.5f + 0.5f * closest, f(1)); auto to_int = [](F v) { return __builtin_convertvector(v, I); }; V rest{fx, fy, fz};
  F ru = along(a, rest), rv = along(b, rest), wu = whole(ru), wv = whole(rv); g.fu = ru - wu; g.fv = rv - wv;
  g.u = (I)((U)x * (U)to_int(a.x) + (U)y * (U)to_int(a.y) + (U)z * (U)to_int(a.z) + (U)to_int(wu)); g.v = (I)((U)x * (U)to_int(b.x) + (U)y * (U)to_int(b.y) + (U)z * (U)to_int(b.z) + (U)to_int(wv));
  a = sized(a, f(1 / 32.f)); b = sized(b, f(1 / 32.f));
  V t1 = unit(plus(a, sized(n, -along(n, a)))), t2 = turned(n, t1);
  g.uu = 1 / along(a, t1); g.vv = 1 / along(b, t2); g.vu = -along(b, t1) * g.uu * g.vv; g.lean = size(along(a, t1) * along(b, t2));
  g.ax = t1.x; g.ay = t1.y; g.az = t1.z; g.bx = t2.x; g.by = t2.y; g.bz = t2.z; turn_all(g, along(a, t1) * along(b, t2)); return g;
}
struct Place { I u, v; F du, dv, m11, m12, m21, m22, back; };  // cell, place inside it 0-1, and (du, dv) in cells -> flat place in cells
CW_IN Place place(const Frame& g, int k) {
  const Turned& t = g.turned[(k + 20) % 5]; const int s = k + 16, mask = (1 << s) - 1; const float m = 1 / float(1 << s);
  return {t.u >> s, t.v >> s, (real(t.u & mask) + t.fu) * m, (real(t.v & mask) + t.fv) * m, t.m11, t.m12, t.m21, t.m22, t.back};
}
// Straight along the frame, and 2^more times as tall where `tall`: columns on a cliff, ridges of bark.
CW_IN Place upright(const Frame& g, int k, I tall, int more = 3) {
  const int s = k + 11; I sv = I{} + s + (tall & more), mask = ((I{} + 1) << sv) - 1; const float m = 1 / float(1 << s);
  return {g.u >> s, g.v >> sv, (real(g.u & ((1 << s) - 1)) + g.fu) * m, (real(g.v & mask) + g.fv) * (tall ? f(m / float(1 << more)) : f(m)), g.uu, f(0), g.vu, g.vv, f(0)};
}
CW_IN U shuffle(U h) { h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; return h ^ (h >> 15); }
inline constexpr uint32_t STEP_U = 0x9e3779b1u, STEP_V = 0x85ebca77u;  // the name of the cell (u + a, v + b) is shuffle(key + a * STEP_U + b * STEP_V)
CW_IN U key_of(I u, I v, uint32_t seed) { return (U)u * STEP_U + (U)v * STEP_V + seed; }
CW_IN F byte(U h, int n) {  // 0-1
  return n == 3 ? mad(real((I)(h >> 24)), f(1 / 256.f), f(1 / 512.f)) : mad(real((I)(h & (255u << (8 * n)))), f(1 / float(256u << (8 * n))), f(1 / 512.f));
}

CW_IN float cell_size(int k) { return k >= 0 ? float(1 << k) : 1 / float(1 << -k); }
// The broken surface of all sizes up to some size: slope, height, and a push sideways, in m. Every larger thing is drawn at the pushed place,
// so its edges are as ragged as the surface is.
struct Rough { F s1, s2, height, p1, p2; };
CW_IN void settle(Place& q) {  // back into its cell after a push of less than one cell
  I du = q.du >= 1 ? I{} + 1 : q.du < 0 ? I{} - 1 : I{}, dv = q.dv >= 1 ? I{} + 1 : q.dv < 0 ? I{} - 1 : I{};
  q.u += du; q.v += dv; q.du -= real(du); q.dv -= real(dv);
}
// The same place, pushed sideways by a slow, smooth amount, so that outlines are not straight or perfectly round, and by the broken surface.
CW_IN Place bent(Place q, int k, float push, uint32_t seed, const Rough& r) {
  const float per = 1 / cell_size(k); F a = q.du * q.du * (3 - 2 * q.du), b = q.dv * q.dv * (3 - 2 * q.dv); seed ^= 0x5bd1e995u;
  U key = key_of(q.u, q.v, seed), h00 = shuffle(key), h10 = shuffle(key + STEP_U), h01 = shuffle(key + STEP_V), h11 = shuffle(key + STEP_U + STEP_V);
  auto push_by = [&](int n) { return (mix(mix(byte(h00, n), byte(h10, n), a), mix(byte(h01, n), byte(h11, n), a), b) - 0.5f) * (2 * push); };
  q.du += push_by(0) + r.p1 * per; q.dv += push_by(1) + r.p2 * per; settle(q); return q;
}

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

struct Stones { F mask, height, slope1, slope2, tone, hue, lot, seam; };  // seam: 1 where it touches the next stone
struct Shadow { F x[4], y[4], z[4], sx[4], sy[4], low[4]; F top; };  // to cast shadows afterwards; z is huge where there is no stone
// filled: how many of the cells hold a stone, 0-1.
CW_IN Stones stones(const Frame& g, int k, F filled, F roundness, F pixel, F s1, F s2, const Rough& ragged, Shadow& shadow) {
  const uint32_t seed = (uint32_t(k) * 0x6c8e9cf5u + 17); const float c = cell_size(k);
  Place q = place(g, k); q.du += ragged.p1 * (1 / c); q.dv += ragged.p2 * (1 / c); settle(q); I left = q.du < 0.5f, below = q.dv < 0.5f;  // -1 where true
  U key = key_of(q.u + left, q.v + below, seed); F u0 = left ? q.du + 1 : q.du, v0 = below ? q.dv + 1 : q.dv;
  U names[4]; I here[4], some{}; for (int n = 0; n < 4; n++) { names[n] = shuffle(key + (n & 1) * STEP_U + (n >> 1) * STEP_V); here[n] = byte(next(names[n]) ^ names[n], 2) * 0.996f < filled; some |= here[n]; }
  if (!any(some)) { for (int n = 0; n < 4; n++) shadow.z[n] = f(1e3f), shadow.x[n] = shadow.y[n] = shadow.sx[n] = shadow.sy[n] = f(0), shadow.low[n] = f(1); shadow.top = f(-1); return Stones{}; }
  // The one on top, roughly.
  F best = f(-1e9f), second = best, X{}, Y{}, ia{}, ib{}, flat{}, sunk{}, tx{}, ty{}; U h{}; shadow.top = f(-1);
  for (int n = 0; n < 4; n++) {
    U a = names[n], b = next(a);
    F du = u0 - float(n & 1) - byte(a, 0), dv = v0 - float(n >> 1) - byte(a, 1);  // in cells
    F p1 = mad(q.m11, du, q.m12 * dv), p2 = mad(q.m21, du, q.m22 * dv); I turn = (I)(b >> 27);
    F nx = pick(TURNS.x, turn), ny = pick(TURNS.y, turn), na = 2 + 2 * byte(a, 2), nb = na * (1 + 0.55f * byte(b, 0)), r1 = byte(a, 2), r2 = byte(b, 1), nf = (0.49f + 0.26f * r2) * (0.49f - 0.25f * r1);  // turned to its long side, how many times smaller than a cell each way, and how flat
    F Xn = mad(p1, nx, p2 * ny) * na, Yn = mad(p2, nx, -p1 * ny) * nb, deep = mad(byte(a, 3), 0.4f * byte(b, 2), f(0.05f)), rise = (1 - deep - mad(Xn, Xn, Yn * Yn)) * nf;
    I there = here[n]; rise = there ? rise : f(-1e9f);
    shadow.x[n] = Xn; shadow.y[n] = Yn; shadow.z[n] = there ? deep : f(1e3f); shadow.sx[n] = mad(s1, nx, s2 * ny) * na * nf; shadow.sy[n] = mad(s2, nx, -s1 * ny) * nb * nf; shadow.low[n] = (2.04f + r2 * (0.30f * r2 - 1.00f)) * (2.04f + r1 * (0.67f + 1.46f * r1));
    I in = rise > best; second = in ? best : hi(second, rise); best = in ? rise : best; X = in ? Xn : X; Y = in ? Yn : Y; ia = in ? na : ia; ib = in ? nb : ib; flat = in ? nf : flat; sunk = in ? deep : sunk; tx = in ? nx : tx; ty = in ? ny : ty; h = in ? b : h;
    shadow.top = in ? f(float(n)) : shadow.top;
  }
  if (!any(best > -0.1f)) return Stones{};  // all pixels lie between stones
  // Its shape. Broken stone: a top and six breaks, some steep, some cutting far across the top. Worn stone: a dome.
  U h2 = next(h), h3 = next(h2), h4 = next(h3);
  F zx = (byte(h2, 0) - 0.5f) * 0.9f, zy = (byte(h2, 1) - 0.5f) * 0.9f, z = 0.72f + zx * X + zy * Y;
  auto side = [&](float ex, float ey, F one, F two) {
    F t = X * ex + Y * ey; I minus = t < 0; F r = minus ? one : two, foot = r * 7, reach = 0.75f + 2.6f * r * r; foot = 0.78f + 0.2f * (foot - whole(foot));
    F w = reach * (foot - size(t)); reach = minus ? -reach : reach; I in = w < z; z = in ? w : z; zx = in ? -ex * reach : zx; zy = in ? -ey * reach : zy;
  };
  side(1, 0, byte(h3, 0), byte(h3, 1)); side(0.42f, 0.907f, byte(h3, 2), byte(h3, 3)); side(-0.6f, 0.8f, byte(h4, 0), byte(h4, 1));
  Y *= 1 + (byte(h2, 2) - 0.5f) * 0.7f * X;  // worn stones are eggs
  F m = X * X + Y * Y, dome = root(hi(1 - m, f(0.004f))), id = 1 / dome;
  // Metres to the outline, for a soft edge: of the breaks, and of the dome.
  F fx = zx * ia, fy = zy * ib, to_break = (z - sunk) * c / (root(fx * fx + fy * fy) + 0.2f); fx = X * ia; fy = Y * ib;
  F edge = mix(to_break, (1 - sunk * sunk - m) * c * 0.5f / root(fx * fx + fy * fy + 0.05f), roundness);
  z = mix(z, m < 1 ? dome : 1 - m, roundness); zx = mix(zx, -X * id, roundness); zy = mix(zy, -Y * id, roundness);
  F d1 = zx * ia * flat, d2 = zy * ib * flat, steep = root(d1 * d1 + d2 * d2) + 0.3f, limit = lo(f(1), 2.5f / steep);
  Stones r; r.slope1 = (d1 * tx - d2 * ty) * limit; r.slope2 = (d1 * ty + d2 * tx) * limit;
  F tall = (z - sunk) * flat * c; r.mask = best > -1e8f ? clamp(edge / pixel + 0.40f, 0, 1) : f(0); r.height = hi(tall, f(0));
  r.tone = byte(h4, 2) * 2 - 1; r.hue = byte(h4, 3) * 2 - 1; r.lot = byte(h, 3); r.seam = 1 - step((best - second) * c / (0.012f * c + 0.5f * pixel), 0, 1); return r;
}
// Light from the sun that reaches a point `height` metres above the ground, past the stones of one class. tall: square of their size, 0-1.
CW_IN F past_stones(const Shadow& s, int k, F height, I own, F tall) {
  const float ic = 1 / cell_size(k); F most = f(-1);
  for (int n = 0; n < 4; n++) {
    F Z = height * ic * s.low[n] + s.z[n], b = mad(s.x[n], s.sx[n], mad(s.y[n], s.sy[n], Z)), d = mad(s.sx[n], s.sx[n], mad(s.sy[n], s.sy[n], f(1))), c = mad(s.x[n], s.x[n], mad(s.y[n], s.y[n], mad(Z, Z, -tall)));
    F cut = b * b - d * c; cut = own & (s.top == float(n)) ? f(-1) : cut; most = b < 0 ? hi(most, cut) : most;
  }
  return 1 - step(most, 0, 0.16f);
}

// Plates of a broken surface: the pieces of rock between joints and old breaks, mud between drying cracks, crystals.
struct Plates {
  F edge;               // to the nearest border, in cells
  F to1, to2;           // direction toward the neighbour
  F a, b, c, other;     // four numbers of this plate, 0-1; the first number of the neighbour
};
CW_IN Plates plates(Place at, int k, int salt, const Rough& ragged) {
  const uint32_t seed = (uint32_t(k) * 0x6c8e9cf5u + salt);
  Place q = bent(at, k, 0.22f, seed, ragged); F m1 = f(1e9f), m2 = f(1e9f), x1 = f(0), y1 = f(0), x2 = f(0), y2 = f(0); U n1{}, n2{};
  U key = key_of(q.u, q.v, seed);
  for (int n = 0; n < 9; n++) {
    U h = shuffle(key + uint32_t(n % 3 - 1) * STEP_U + uint32_t(n / 3 - 1) * STEP_V);
    F du = q.du - float(n % 3 - 1) - byte(h, 0), dv = q.dv - float(n / 3 - 1) - byte(h, 1);
    F p1 = mad(q.m11, du, q.m12 * dv), p2 = mad(q.m21, du, q.m22 * dv), m = mad(p1, p1, p2 * p2);  // squared distance
    I in = m < m1, closer = m < m2;
    m2 = in ? m1 : closer ? m : m2; x2 = in ? x1 : closer ? p1 : x2; y2 = in ? y1 : closer ? p2 : y2; n2 = in ? n1 : closer ? h : n2;
    m1 = in ? m : m1; x1 = in ? p1 : x1; y1 = in ? p2 : y1; n1 = in ? h : n1;
  }
  // Distance to the border: how much further the second middle is, by how fast that changes.
  F gx = x1 - x2, gy = y1 - y2;
  Plates r; F il = 1 / root(gx * gx + gy * gy + 1e-4f); r.to1 = gx * il; r.to2 = gy * il; r.edge = (m2 - m1) * 0.5f * il; r.a = byte(n1, 2); r.b = byte(n1, 3); r.c = byte(next(n1), 3); r.other = byte(n2, 2);
  return r;
}
// Blocks between two sets of straight joints. The older set runs on, the younger one ends at it. On a cliff the lattice stands upright,
// so joints run plumb and level there; upward: the plumb set is the older one.
CW_IN Plates blocks(Place at, int k, bool upward, int salt, const Rough& ragged) {
  const uint32_t seed = (uint32_t(k) * 0x6c8e9cf5u + salt); const Place q = bent(at, k, 0.15f, seed, ragged);
  auto name = [](I cell, int n, U key) { return shuffle(((U)cell + uint32_t(n)) * STEP_U + key); };
  struct Between { F back, on; };  // to the joint behind and the joint ahead, in cells: joints stand 0.1 to 1.9 cells apart
  auto between = [&](I& cell, F rest, U key) {
    const F joint = byte(name(cell, 0, key), 0) * 0.9f; const I before = rest < joint;
    const Between r{before ? rest + 1 - byte(name(cell, -1, key), 0) * 0.9f : rest - joint, before ? joint - rest : 1 + byte(name(cell, 1, key), 0) * 0.9f - rest}; cell += before; return r;
  };
  I older = upward ? q.u : q.v, younger = upward ? q.v : q.u; const U all = U{} + seed;
  const Between p = between(older, upward ? q.du : q.dv, all); const U row = name(older, 0, all); F along_row = (upward ? q.dv : q.du) + (byte(row, 2) - 0.5f) * 0.9f * p.back;  // the younger joints slant, each row its own way
  const I next_cell = along_row >= 1 ? I{} + 1 : along_row < 0 ? I{} - 1 : I{}; younger += next_cell; along_row -= real(next_cell); const Between o = between(younger, along_row, row); const U own = name(younger, 0, row);
  const F area = size(q.m11 * q.m22 - q.m12 * q.m21), lu = 1 / root(q.m12 * q.m12 + q.m22 * q.m22), lv = 1 / root(q.m11 * q.m11 + q.m21 * q.m21);
  const F far_p = lo(p.back, p.on) * area * (upward ? lu : lv), far_o = lo(o.back, o.on) * area * (upward ? lv : lu); const I at_older = far_p < far_o, back = at_older ? (I)(p.back < p.on) : (I)(o.back < o.on), across_u = upward ? at_older : ~at_older;
  const F way = back ? f(-1) : f(1), a = byte(own, 1);
  return {at_older ? far_p : far_o, way * (across_u ? q.m22 * lu : -q.m21 * lv), way * (across_u ? -q.m12 * lu : q.m11 * lv), a, byte(own, 2), byte(own, 3),
          at_older ? a + byte(back ? name(older, -1, all) : name(older, 1, all), 1) - byte(row, 1) : byte(back ? name(younger, -1, row) : name(younger, 1, row), 1)};
}
// Facets: a broken surface is made of small faces of every size. Real breaks are rough at all scales with the same law
// (height grows with size^0.8, Bouchaud 1997), so slopes grow slowly toward small sizes. Height, slope and push for a cell of 1.
// The faces are triangles with nearly equal sides: the lattice with every second column moved by half a cell. Squares would show their right angles.
CW_IN Rough facets(const Frame& g, int k, const Rough& finer) {
  const uint32_t seed = (uint32_t(k) * 0x6c8e9cf5u + 0x2f1b); const float per = 1 / cell_size(k); Place q = place(g, k); q.dv += 0.5f * (q.du + real(q.u & 1)); q.v += q.u >> 1;
  q.du += finer.p1 * per; q.dv += finer.p2 * per; settle(q);
  const I low = q.du > q.dv; const U key = key_of(q.u, q.v, seed), n0 = shuffle(key), n1 = shuffle(key + (low ? U{} + STEP_U : U{} + STEP_V)), n2 = shuffle(key + STEP_U + STEP_V);  // corners: one shared, one of this triangle, the far one
  auto at = [&](F c0, F c1, F c2, F& hu, F& hv) { hu = low ? c1 - c0 : c2 - c1; hv = low ? c2 - c1 : c1 - c0; return c0 + hu * q.du + hv * q.dv; };
  Rough r; F hu, hv, u, v; r.height = at(byte(n0, 2), byte(n1, 2), byte(n2, 2), hu, hv) - 0.5f; hu += 0.5f * hv; r.s1 = (hu * q.m22 - hv * q.m21) * q.back; r.s2 = (hv * q.m11 - hu * q.m12) * q.back;
  r.p1 = at(byte(n0, 1), byte(n1, 1), byte(n2, 1), u, v) - 0.5f; r.p2 = r.height; return r;
}
// One round thing in each cell, too far apart to touch: gas holes, lichens, drops, sparkling crystals. Cheap: one cell is enough.
struct Round { F far, x, y, chance, kind; U name; };  // far: 0 middle, 1 border, more outside; x, y: place inside it; chance and kind: two numbers of the thing, 0-1
inline constexpr float ROUND_SHARE = 0.1395f;       // of the ground when every cell has one: the mean of pi r^2
CW_IN Round rounds(const Frame& g, int k, uint32_t salt, const Rough& ragged) {
  const float per = 1 / cell_size(k); Place q = place(g, k); q.du += ragged.p1 * per; q.dv += ragged.p2 * per; settle(q);
  U a = shuffle(key_of(q.u, q.v, uint32_t(k) * 0x6c8e9cf5u + salt)), b = next(a); F r = byte(a, 3); r = 0.10f + 0.28f * r * r; const F room = 0.98f - 2 * r;
  F du = (q.du - r - 0.01f - room * byte(a, 0)) / r, dv = (q.dv - r - 0.01f - room * byte(a, 1)) / r;
  return {root(du * du + dv * dv), q.m11 * du + q.m12 * dv, q.m21 * du + q.m22 * dv, byte(a, 2), byte(b, 3), b};
}
// Layers: rock splits along them, so worn ground is a stair and cliffs are ribbed. `at` counts layers upward, `slope` is how fast the ground crosses them, `blur` how many
// layers one pixel crosses. Gives how much steeper the ground is here than its mean, tone, and how the edge of the layer above stands out. mean of `steeper` is 0.
struct Layers { F steeper, tone, hard; };
CW_IN Layers layers(F at, F slope, F blur, I rock, uint32_t salt) {
  const F index = whole(at), part = at - index; const I n = __builtin_convertvector(index, I); const U one = shuffle(key_of(n, rock, salt)), up = shuffle(key_of(n + 1, rock, salt));
  const F a = byte(one, 0) - 0.5f, wide = clamp(slope * (0.35f + 0.7f * byte(one, 1)), 0.05f, 0.5f), soft = 1 / hi(blur, f(0.02f));  // the riser takes this share of the layer: on gentle ground it is narrow
  const F riser = lo(clamp((part - 1 + wide) * soft + 0.5f, 0, 1), clamp((1 - part) * soft + 0.5f, 0, 1));
  return {riser / wide - 1, byte(one, 2) - 0.5f, (byte(up, 0) - 0.5f - a) * step(part, 0.7f, 1)};
}
// Wind ripples: patches of even waves across the wind, each with its own place and phase. Where two patches meet, crests join or end, as in real sand.
struct Ripples { F height, slope; };  // for waves 1 m apart; the slope is along the wind
CW_IN Ripples ripples(const Frame& g, int k, F w1, F w2, F per_wave) {  // w1, w2: where the wind blows to; per_wave: cells of 2^k m in one wave
  const uint32_t seed = (uint32_t(k) * 0x6c8e9cf5u + 91); Place q = place(g, k); I left = q.du < 0.5f, below = q.dv < 0.5f; U key = key_of(q.u + left, q.v + below, seed);
  F u0 = left ? q.du + 1 : q.du, v0 = below ? q.dv + 1 : q.dv, co = f(0), si = f(0);
  for (int n = 0; n < 4; n++) {
    U h = shuffle(key + (n & 1) * STEP_U + (n >> 1) * STEP_V); F du = u0 - float(n & 1) - byte(h, 0), dv = v0 - float(n >> 1) - byte(h, 1), p1 = mad(q.m11, du, q.m12 * dv), p2 = mad(q.m21, du, q.m22 * dv);
    F lean = (byte(h, 3) - 0.5f) * 0.35f, t = (p1 * (w1 - lean * w2) + p2 * (w2 + lean * w1)) / per_wave + byte(h, 2), m = hi(1 - (p1 * p1 + p2 * p2) * 0.8f, f(0)); m = m * m;
    auto wave = [](F x) { x = x - whole(x + 0.5f); F y = x * (8 - 16 * size(x)); return y * (0.775f + 0.225f * size(y)); };  // sine of whole turns
    co += m * wave(t + 0.25f); si += m * wave(t);
  }
  F strong = root(co * co + si * si) + 1e-3f; co = co / strong; si = si / strong; strong = step(strong, 0, 0.35f);
  // Long gentle side toward the wind, short steep side behind the crest.
  Ripples r; r.height = strong * (co + 0.25f * (2 * si * co)) * 0.04f; r.slope = strong * (0.5f * (co * co - si * si) - si) * (0.04f * 6.2832f); return r;
}
}  // namespace cw::material::detail
