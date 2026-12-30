// Clouds as volumes: round bumps carved into weather, marched from the camera, coarsely where the sky is smooth and per pixel at edges.
#include "inside.hpp"
namespace cw {
namespace {
constexpr int SIDE3 = 64, MAP = 768, MAP_ROW = MAP + 2;
// Widths of the sizes of bumps, as a share of CloudKind::size. The ground plan of clouds comes from the first three, their skin from the next two, thin ice clouds from the last two.
enum Scale { FIELD, GROUP, SINGLE, KNOB, CURL, ICE, HAIR };
constexpr float LUMP[SCALES] = {38.f, 8.7f, 1.f, 0.3f, 0.05f, 31.f, 5.3f}, ALONG[SCALES] = {1, 1, 0, 0, 0, 7, 9};  // ALONG: stretched along the wind; 0 never, 1 as the planet's
constexpr float FIELD_SHARE = 0.55f, GROUP_SHARE = 0.48f, SINGLE_SHARE = 0.56f, STREET = 0.22f, STREET_WIDE = 2.6f, BEND = 0.12f, KNOBS = 0.11f, CURLS = 0.03f;  // BEND: how far wind carries north, as a share of the planet's radius
const V3 AXES[3] = {{0.36, 0.48, -0.8}, {-0.8, 0.6, 0}, {0.48, 0.64, 0.6}};  // the noise is turned so its grid never lines up with a face of the planet
V3 noise_up_double(V3 v) { return {dot(AXES[0], v), dot(AXES[1], v), dot(AXES[2], v)}; }
F3 noise_axes(V3 v) { return {float(dot(AXES[0], v)), float(dot(AXES[1], v)), float(dot(AXES[2], v))}; }
V3 turn_z(V3 v, double a) { double c = std::cos(a), s = std::sin(a); return {c * v.x + s * v.y, c * v.y - s * v.x, v.z}; }
// Each number holds four neighbours along x and y, 8 bits each. Rays of one block mostly read next to each other: then a box of 4 x 4 x 3 numbers holds them all.
F16 read_bumps(const uint32_t* p, F16 x, F16 y, F16 z) {
  F16 ix = floor(x), iy = floor(y), iz = floor(z), fx = x - ix, fy = y - iy, fz = z - iz; I16 X = to_int(ix), Y = to_int(iy), Z = to_int(iz), low = I16(255), near, far; const int m = SIDE3 - 1;
  int x0 = _mm512_reduce_min_epi32(X.v), y0 = _mm512_reduce_min_epi32(Y.v), z0 = _mm512_reduce_min_epi32(Z.v); I16 dx = X - I16(x0), dy = Y - I16(y0), dz = Z - I16(z0); x0 &= m;
  if (_mm512_test_epi32_mask((dx | dy | (dz << 1)).v, _mm512_set1_epi32(~3)) == 0 && x0 < SIDE3 - 3) {
    auto sheet = [&](int k) { const uint32_t* q = p + (((z0 + k) & m) << 12) + x0; auto row = [&](int j) { return _mm_loadu_si128(reinterpret_cast<const __m128i*>(q + (((y0 + j) & m) << 6))); };
      return _mm512_inserti32x4(_mm512_inserti32x4(_mm512_inserti32x4(_mm512_castsi128_si512(row(0)), row(1), 1), row(2), 2), row(3), 3); };
    __m512i a = sheet(0), b = sheet(1), c = sheet(2), at = (dx + (dy << 2) + (dz << 4)).v; near = _mm512_permutex2var_epi32(a, at, b); far = _mm512_permutex2var_epi32(b, at, c);
  } else { I16 w = m, at = (X & w) + ((Y & w) << 6); near = gather(reinterpret_cast<const int*>(p), at + ((Z & w) << 12)); far = gather(reinterpret_cast<const int*>(p), at + (((Z + 1) & w) << 12)); }
  auto blend = [&](I16 v) { return mix(mix(to_float(v & low), to_float((v >> 8) & low), fx), mix(to_float((v >> 16) & low), to_float(v >> 24), fx), fy); };
  return mix(blend(near), blend(far), fz) * (1 / 255.f);
}
Weather read_weather(const uint32_t* map, V16 d) {
  F16 ax = abs(d.x), ay = abs(d.y), az = abs(d.z); M16 mx = (ax >= ay) & (ax >= az), my = ~mx & (ay >= az); F16 n = pick(mx, d.x, pick(my, d.y, d.z)), k = F16(1.f) / abs(n), a = pick(mx, d.y, d.x) * k, b = pick(M16(mx | my), d.z, d.y) * k;
  F16 x = (a + 1.f) * (MAP / 2.f) + 0.5f, y = (b + 1.f) * (MAP / 2.f) + 0.5f, ix = min(floor(x), float(MAP)), iy = min(floor(y), float(MAP)), fx = x - ix, fy = y - iy; I16 face = pick(mx, I16(0), pick(my, I16(2), I16(4))) + pick(n < 0.f, I16(1), I16(0)), at = ((face * I16(MAP_ROW) + to_int(iy)) * I16(MAP_ROW) + to_int(ix)) << 1;
  I16 v[8]; for (int i = 0; i < 8; i++) v[i] = gather(reinterpret_cast<const int*>(map), at + I16((i & 1) * 2 + (i >> 1 & 1) * 2 * MAP_ROW + (i >> 2)));
  auto part = [&](int word, int shift, int bits) { auto c = [&](int i) { return to_float((v[word * 4 + i] >> shift) & I16((1 << bits) - 1)); }; return mix(mix(c(0), c(1), fx), mix(c(2), c(3), fx), fy) * (1 / float((1 << bits) - 1)); };
  return {part(0, 0, 10) * 2.f - 1.f, part(0, 10, 6) * 0.25f, part(0, 16, 10), part(0, 26, 6), part(1, 12, 8), part(1, 0, 12) * 2.f - 1.f, part(1, 20, 8)};
}
F16 bigger(F16 w, float lump) { return clamp((w * (1 / lump) - 0.12f) * 2.6f, 0.f, 1.f); }  // 0: these bumps are much larger than w; 1: smaller, so only their average counts
// A block of numbers spread evenly over 0 to 1, so a share of cover is a threshold; packed with neighbours for read_bumps.
std::vector<uint32_t> spread_evenly(const std::vector<float>& raw, Pool& pool) {
  const int N = SIDE3; std::vector<float> sorted(raw), step(1025); std::sort(sorted.begin(), sorted.end()); for (int i = 0; i <= 1024; i++) step[i] = sorted[std::min(sorted.size() - 1, sorted.size() * i / 1024)];
  std::vector<uint8_t> even(raw.size()); std::vector<uint32_t> out(raw.size());
  pool.run(N, AIR, [&](int z, int, Costs&) { for (int i = z * N * N; i < (z + 1) * N * N; i++) {
    int k = std::clamp(int(std::upper_bound(step.begin(), step.end(), raw[i]) - step.begin()) - 1, 0, 1023); float w = step[k + 1] > step[k] ? (raw[i] - step[k]) / (step[k + 1] - step[k]) : 0; even[i] = uint8_t(std::clamp((k + w) / 1024, 0.f, 1.f) * 255 + 0.5f);
  } });
  for (int i = 0; i < N * N * N; i++) { int right = (i & ~(N - 1)) | ((i + 1) & (N - 1)), up = N * N - 1, a = (i & ~up) | ((i + N) & up), b = (right & ~up) | ((right + N) & up); out[i] = even[i] | even[right] << 8 | even[a] << 16 | uint32_t(even[b]) << 24; }
  return out;
}
}  // namespace

void Clouds::open(int planet, Pool& pool) {
  kind = CLOUDS[planet]; R = float(RADIUS[planet]); any = kind.high > 0; if (!any) return;
  std::vector<float> raw(SIDE3 * SIDE3 * SIDE3); const int N = SIDE3;
  auto hash = [](int x, int y, int z, int s) { uint32_t h = uint32_t(x) * 0x8da6b343u ^ uint32_t(y) * 0xd8163841u ^ uint32_t(z) * 0xcb1ab31fu ^ uint32_t(s) * 0x9e3779b9u; h = (h ^ (h >> 15)) * 0x2c1b3c6du; h = (h ^ (h >> 12)) * 0x297a2d39u; return h ^ (h >> 15); };
  std::vector<F3> points[3]; for (int o = 0; o < 3; o++) { int n = 4 << o; points[o].resize(n * n * n); for (int i = 0; i < n * n * n; i++) { uint32_t h = hash(i, 1, 2, o); points[o][i] = {(h & 1023) / 1023.f, (h >> 10 & 1023) / 1023.f, (h >> 20 & 1023) / 1023.f}; } }
  pool.run(N, AIR, [&](int z, int, Costs&) {
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x += 16) {
      F16 sum = 0.f, X = (to_float(STEPS) + float(x)) * (1.f / N);
      for (int o = 0; o < 3; o++) {  // the nearest of scattered points gives round bumps
        int n = 4 << o; F16 best = 4.f, px = X * float(n), cell = floor(px), fx = px - cell; float py = float(y) * n / N, pz = float(z) * n / N; int cy = int(py), cz = int(pz);
        for (int c = -1; c < 2; c++) for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) {
          I16 i = ((to_int(cell) + I16(a + n)) & I16(n - 1)) + I16((((cz + c + n) % n) * n + (cy + b + n) % n) * n), i3 = i * I16(3); const float* p = &points[o][0].x;
          F16 dx = gather(p, i3) + float(a) - fx, dy = gather(p, i3 + I16(1)) + (cy + b - py), dz = gather(p, i3 + I16(2)) + (cz + c - pz); best = min(best, mad(dx, dx, mad(dy, dy, dz * dz)));
        }
        sum = mad(sqrt(best), -(o == 0 ? 0.5f : o == 1 ? 0.3f : 0.2f), sum);
      }
      sum.store(&raw[(size_t(z) * N + y) * N + x]);
    }
  });
  bumps = spread_evenly(raw, pool);
  auto wave = [&](int x, int y, int z, int n, int o) { uint32_t h = hash(x & (n - 1), y & (n - 1), z & (n - 1), 9 + o); return F3{(h & 1023) / 511.5f - 1, (h >> 10 & 1023) / 511.5f - 1, (h >> 20 & 1023) / 511.5f - 1}; };
  pool.run(N, AIR, [&](int z, int, Costs&) { for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {  // and drifts without any roundness, four sizes in one
    float sum = 0; for (int o = 0; o < 4; o++) { int n = 4 << o; float px = float(x) * n / N, py = float(y) * n / N, pz = float(z) * n / N; int cx = int(px), cy = int(py), cz = int(pz); float f[3] = {px - cx, py - cy, pz - cz}, e[3]; for (int i = 0; i < 3; i++) e[i] = f[i] * f[i] * f[i] * (f[i] * (f[i] * 6 - 15) + 10);
      float v = 0; for (int i = 0; i < 8; i++) { int a = i & 1, b = i >> 1 & 1, c = i >> 2; v += dot(wave(cx + a, cy + b, cz + c, n, o), F3{f[0] - a, f[1] - b, f[2] - c}) * (a ? e[0] : 1 - e[0]) * (b ? e[1] : 1 - e[1]) * (c ? e[2] : 1 - e[2]); } sum += v * std::pow(0.62f, float(o)); }
    raw[(size_t(z) * N + y) * N + x] = sum;
  } });
  drifts = spread_evenly(raw, pool);
  map.assign(size_t(12) * MAP_ROW * MAP_ROW + 16, 0);
  pool.run(6 * MAP_ROW, AIR, [&](int j, int, Costs&) {
    int f = j / MAP_ROW, y = j % MAP_ROW; float sign = f & 1 ? -1.f : 1.f, b = (y - 0.5f) * 2 / MAP - 1;
    for (int x = 0; x < MAP_ROW; x += 16) {
      F16 a = (to_float(STEPS) + (x - 0.5f)) * (2.f / MAP) - 1.f; V16 d = unit(f < 2 ? V16{sign, a, b} : f < 4 ? V16{a, sign, b} : V16{a, b, sign}); Weather w = weather(kind, d);
      auto put = [](F16 v, int bits, int shift) { return to_int(clamp(v, 0.f, 1.f) * float((1 << bits) - 1) + 0.5f) << shift; };
      alignas(64) uint32_t one[16], two[16]; (put(w.cover * 0.5f + 0.5f, 10, 0) | put(w.base * 4.f, 6, 10) | put(w.top, 10, 16) | put(w.deck, 6, 26)).store(one); (put(w.bend * 0.5f + 0.5f, 12, 0) | put(w.street, 8, 12) | put(w.veil, 8, 20)).store(two);
      for (int i = 0; i < std::min(16, MAP_ROW - x); i++) { uint32_t* to = &map[(size_t(j) * MAP_ROW + x + i) * 2]; to[0] = one[i]; to[1] = two[i]; }
    }
  });
  for (int l = 0; l < 2; l++) { Grid& g = grids[l]; g.step = CELL >> l; g.nx = WIDTH / g.step / 4 + 1; g.ny = HEIGHT / g.step / 4 + 1; g.done = std::vector<std::atomic<uint8_t>>(g.nx * g.ny); g.nodes.resize(size_t(g.nx) * g.ny * 96); }
  cell_done = std::vector<std::atomic<uint8_t>>(CELLS_X * CELLS_Y); cells.resize(size_t(CELLS_X) * CELLS_Y * 64 + 16); fronts.resize(size_t(CELLS_X) * CELLS_Y * 2 + 16);
}

void Clouds::begin(const AirState& s) {
  if (!any) return;
  turn = std::fmod(s.camera.time * kind.wind / R, 2 * M_PI); V3 at = turn_z(s.camera.at, turn); h = s.h; r = s.r; up = s.up; toward = s.sun;
  V3 a[3]; for (int i = 0; i < 3; i++) { V3 e{i == 0 ? 1. : 0., i == 1 ? 1. : 0., i == 2 ? 1. : 0.}; a[i] = turn_z(e, turn); F3 n = noise_axes(a[i]); for (int k = 0; k < 3; k++) axes[k][i] = k == 0 ? n.x : k == 1 ? n.y : n.z; }
  { V3 u = noise_up_double(unit(at)); upward = narrow(u); }
  co = float(std::cos(turn)); si = float(std::sin(turn));
  for (int k = 0; k < SCALES; k++) {
    double tile = double(LUMP[k]) * kind.size * 4; along[k] = ALONG[k] == 1 ? kind.streak : ALONG[k] == 0 ? 1 : ALONG[k]; scale[k] = float(SIDE3 / tile); V3 a = at; a.z *= along[k];
    for (int i = 0; i < 3; i++) { double q = dot(AXES[i], a) / tile + 0.37 * k; shift[k][i] = float((q - std::floor(q)) * SIDE3); }
  }
  { double q = at.z / (STREET_WIDE * kind.size); street_shift = float(q - std::floor(q)); }
  for (auto& g : grids) for (auto& d : g.done) d.store(0, std::memory_order_relaxed); for (auto& d : cell_done) d.store(0, std::memory_order_relaxed);
}

namespace {
V16 to_noise(const Clouds& c, V16 p) { auto& m = c.axes; return {mad(p.x, m[0][0], mad(p.y, m[0][1], p.z * m[0][2])), mad(p.x, m[1][0], mad(p.y, m[1][1], p.z * m[1][2])), mad(p.x, m[2][0], mad(p.y, m[2][1], p.z * m[2][2]))}; }
F16 bump(const Clouds& c, int k, V16 q, F16 width) {  // q: metres from the camera in the noise's axes
  F16 blur = bigger(width, LUMP[k] * c.kind.size); if (M16(~(blur < 1.f)) == 0xffff) return 0.5f;
  bool round = k == KNOB || k == CURL; return mix(read_bumps(round ? c.bumps.data() : c.drifts.data(), mad(q.x, c.scale[k], c.shift[k][0]), mad(q.y, c.scale[k], c.shift[k][1]), mad(q.z, c.scale[k], c.shift[k][2])), 0.5f, blur);
}
// The weather map, with heights in metres and bend in metres. p: metres from the camera in the planet's axes.
Weather wide_weather(const Clouds& c, V16 p) {
  V16 a{p.x + c.up.x * c.r, p.y + c.up.y * c.r, p.z + c.up.z * c.r}; Weather w = read_weather(c.map.data(), {a.x * c.co + a.y * c.si, a.y * c.co - a.x * c.si, a.z}); float span = c.kind.high - c.kind.low;
  w.top = max(w.top, w.base + 0.03f) * span + c.kind.low; w.base = w.base * span + c.kind.low; w.bend = w.bend * (BEND * c.R); return w;
}
V16 drawn_out(const Clouds& c, int k, V16 p, F16 bend) { return to_noise(c, {p.x, p.y, p.z * c.along[k] + bend}); }
// The same with fields and groups of clouds in its cover.
Weather weather_at(const Clouds& c, V16 p, F16 width) {
  Weather w = wide_weather(c, p); if (!(w.cover > -0.62f)) return w;
  w.cover = w.cover + (bump(c, FIELD, drawn_out(c, FIELD, p, w.bend), width) - 0.5f) * FIELD_SHARE + (bump(c, GROUP, drawn_out(c, GROUP, p, w.bend), width) - 0.5f) * GROUP_SHARE; return w;
}
// Above 0 inside a cloud: how far the ground plan is above what this height asks for, so wide clouds grow tall, all from one flat base.
// `level` is the height between base and top. `most`: the same without the quick rise at base and ceiling, for safe steps.
F16 shape(const Clouds& c, const Weather& w, V16 q, F16 pz, F16 height, F16 width, F16& level, F16* most = nullptr) {
  F16 l = (height - w.base) / (w.top - w.base); level = clamp(l, 0.f, 1.f); F16 k = height / (height + c.R); V16 foot{q.x - (q.x + c.upward.x * c.r) * k, q.y - (q.y + c.upward.y * c.r) * k, q.z - (q.z + c.upward.z * c.r) * k};  // straight below, on the ground
  F16 plan = mad(bump(c, SINGLE, foot, width) - 0.5f, SINGLE_SHARE, w.cover), wide = STREET_WIDE * c.kind.size, turns = (pz + w.bend) * (F16(1.f) / wide) + c.street_shift; turns = turns - floor(turns); turns = abs(turns - 0.5f) * 4.f - 1.f;
  plan = mad(w.street * STREET * (F16(1.f) - bigger(width, STREET_WIDE)), turns, plan);
  F16 storm = clamp((w.top - w.base) * (1 / (c.kind.high - c.kind.low)) * 2.2f - 1.f, 0.f, 1.f), body = plan - level * mad(level, 0.55f, 0.3f) * mix(1.f, 0.16f, w.deck) + storm * smooth(0.7f, 0.93f, level) * 0.3f;  // the tallest spread out where they can rise no further
  if (most) *most = body; return body * min(min(level * 14.f, (F16(1.f) - level) * 9.f), 1.f);
}
// The share of sky covered where single clouds, groups or fields are smaller than `width`, from what is left of the plan.
F16 share_of(const Clouds& c, const Weather& w, F16 width) {
  F16 a = bigger(width, c.kind.size) * SINGLE_SHARE, b = bigger(width, LUMP[GROUP] * c.kind.size) * GROUP_SHARE, d = bigger(width, LUMP[FIELD] * c.kind.size) * FIELD_SHARE, wide = sqrt(a * a + b * b + d * d) * 0.55f + 0.02f; return smooth(-wide, wide, w.cover);
}
// How dense the cloud is, 0 to 1. Clouds smaller than `width` become a veil that lets through as much light as the gaps between them would.
F16 dense(const Clouds& c, const Weather& w, F16 edge, F16 level, F16 width) {
  F16 b = bigger(width, c.kind.size), sharp = clamp(edge * F16(30.f), 0.f, 1.f); if (!(b > 0.f)) return sharp;
  F16 veil = log2(max(F16(1.f) - share_of(c, w, width) * 0.95f, 1e-3f)) * -1.05f / ((w.top - w.base) * c.kind.thick) * min(level * 14.f, 1.f) * (F16(1.f) - level * level); return mix(sharp, veil, b);
}
// The skin: knobs that billow on top; near the base the same turned inside out, torn into wisps.
F16 skin(const Clouds& c, int k, V16 q, F16 level, F16 width) { F16 b = bump(c, k, q, width); return mix(F16(1.f) - b, b, smooth(0.06f, 0.3f, level)); }
}  // namespace

Veil Clouds::veil(F16 x, F16 y, F16 z, V16 d, F16 height, F16 rise, F16 spread) const {
  Weather w = wide_weather(*this, {x, y, z}); F16 wide = share_of(*this, w, 1e9f), t = clamp(((w.base + (w.top - w.base) * 0.15f) - height) / max(rise, 0.02f), 0.f, 6e4f), width = max(t * spread, kind.size * 0.15f), level; V16 p{x + d.x * t, y + d.y * t, z + d.z * t};
  w = weather_at(*this, p, width); F16 f = shape(*this, w, to_noise(*this, p), p.z, w.base + (w.top - w.base) * 0.15f, width, level), b = clamp(bigger(width, kind.size) + 0.3f, 0.f, 1.f);
  return {mix(clamp((f - 0.05f) * 8.f, 0.f, 1.f), share_of(*this, w, width) * 0.8f, b), wide};
}
F16 Clouds::cover(F16 x, F16 y, F16 z) const { return any ? share_of(*this, wide_weather(*this, {x, y, z}), 1e9f) : F16(0.f); }

F16 Clouds::shade(const AirState&, F16 x, F16 y, F16 z, F16 width) const {
  if (!any) return 1.f;
  V16 p{x, y, z}; F16 q = mad(F16(2 * r), dot(p, V16{up.x, up.y, up.z}), dot(p, p)), far = sqrt(max(F16(r * r) + q, 1.f)), height = q / (far + r) + h, rise = mad(x + up.x * r, toward.x, mad(y + up.y * r, toward.y, (z + up.z * r) * toward.z)) / far;
  M16 lit = (rise > -0.02f) & (height < kind.high); if (!lit) return 1.f;
  F16 rm = rise * far, a = rm * rm; auto reach = [&](F16 to) { F16 q = (to - height) * (far * 2.f + to - height); return max(q / max(sqrt(max(a + q, 0.f)) + rm, 1.f), 0.f); };  // how far the sunbeam runs to this height
  const int N = 4; V16 sun{toward.x, toward.y, toward.z}, qs = to_noise(*this, sun), qp = to_noise(*this, p); F16 low = reach(kind.low), sum = 0.f; Weather w = weather_at(*this, p + sun * low, max(width, kind.size * 0.04f)); lit &= w.cover > -(SINGLE_SHARE * 0.5f + STREET); if (!lit) return 1.f;
  F16 from = reach(w.base), step = min(reach(w.top) - from, kind.size * 20) * (1.f / N); if (M16 slant = lit & (step > kind.size * 0.4f)) { Weather v = weather_at(*this, p + sun * (from + step * 1.2f), max(width, kind.size * 0.04f)); w.cover = pick(slant, v.cover, w.cover); }
  width = max(width, max(step * 0.12f, kind.size * 0.04f));
  for (int i = 0; i < N; i++) { F16 t = from + step * (i + 0.4f), qh = t * (rm * 2.f + t), H = qh / (sqrt(far * far + qh) + far) + height, level, f = shape(*this, w, qp + qs * t, p.z + sun.z * t, H, width, level); sum = sum + dense(*this, w, (f - 0.03f) * 0.3f, level, width); }
  return pick(lit, F16(1.f) / mad(sum * step, kind.thick * 0.13f, 1.f), 1.f);  // drops scatter forward, so even a thick cloud hands on some light
}

Haul Clouds::march(const AirState& s, V16 d, F16 from, F16 until, float width) const {
  Haul out; F16 mu = d.x * up.x + d.y * up.y + d.z * up.z, rm = mu * r, a = rm * rm, ground = F16(h * (2 * R + h)), low = F16((h - kind.low) * (2 * R + h + kind.low)), high = F16((h - kind.high) * (2 * R + h + kind.high));
  M16 hits = (mu < 0.f) & (a > ground), under = (mu < 0.f) & (a > low); F16 root = sqrt(max(a - high, 0.f)), low_root = sqrt(max(a - low, 0.f));
  F16 start = h > kind.high ? pick((mu < 0.f) & (a > high), max(-rm - root, 0.f), F16(1e30f)) : F16(0.f), again = low_root - rm;  // again: where the ray rises into the clouds' heights from below
  F16 end = min(until, pick(hits, h > kind.low ? -rm - low_root : F16(0.f), root - rm)); if (h < kind.low) start = max(start, again);
  F16 t = max(from, start); M16 on = t < end, inside = 0, met = 0; out.left = 1.f; out.front = 1e30f; out.back = 0.f; for (auto& l : out.light) l = 0.f;
  if (!on) return out;
  V16 qd = to_noise(*this, d), sun{toward.x, toward.y, toward.z}, qs = to_noise(*this, sun); F16 cosine = dot(d, sun), sum_sun = 0.f, sum_sky = 0.f, sum_ground = 0.f, depth = 0.f, before = -1.f, last = t, thick_before = 0.f; const float size = kind.size, fine = size * 0.02f;
  auto lobe = [&](float g) { F16 b = F16(1 + g * g) - cosine * (2 * g); return F16((1 - g * g) * 0.0795775f) / (b * sqrt(b)); };
  F16 phases[4]; { float g = 1, gain = 1; for (auto& p : phases) { p = (lobe(0.82f * g) * 0.7f + lobe(-0.25f * g) * 0.3f) * gain; g *= 0.5f; gain *= 0.8f; } }
  Weather here{0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f}, next = here, spare = here; F16 here_at = 0.f, next_at = -1e30f, spare_at = -1e30f, tau = 0.f; M16 known = 0; float span = kind.high - kind.low;  // weather is read at stations along the ray and blended between them
  for (int n = 0; n < 400 && on; n++) {
    F16 q = t * (rm * 2.f + t), far = sqrt(F16(r * r) + q), H = q / (far + r) + h, wide = t * width, rise = (rm + t) / far, level; V16 p = d * t;
    F16 least = max(max(wide * 1.5f, t * 0.0025f), clamp(t * 0.03f, size * 0.005f, fine)); least = min(least, max(F16(span * 0.07f) / max(abs(rise), 0.03f), fine));
    M16 gap = on & (H < kind.low) & under; if (h > kind.low && gap) { t = pick(gap, max(again, t + 1.f), t); before = pick(gap, F16(-1.f), before); last = pick(gap, t, last); inside &= ~gap; on &= t < end; continue; }
    F16 blur = max(wide, least * 0.35f);
    if (M16 past = on & (t >= next_at)) {  // stations stand at the same places for every march along a ray; one more than needed is kept, so the 16 rays fetch theirs together
      auto put = [](M16 m, Weather& to, const Weather& w) { to = {pick(m, w.cover, to.cover), pick(m, w.base, to.base), pick(m, w.top, to.top), pick(m, w.deck, to.deck), pick(m, w.street, to.street), pick(m, w.bend, to.bend), 0.f}; };
      auto gap_at = [&](F16 u) { return F16(size * 1.5f) * exp2(max(floor(log2(max(u, 1.f) * (1 / (48 * size)))) + 1.f, 0.f)); };
      M16 ready = past & (spare_at > next_at); put(ready, here, next); put(ready, next, spare); here_at = pick(ready, next_at, here_at); next_at = pick(ready, spare_at, next_at); past = on & (t >= next_at);
      if (past) {
        F16 u = max(t - start, 0.f), g = gap_at(u), a = floor(u / g) * g + start, b = next_at + gap_at(next_at - start + size * 0.1f); M16 jump = past & ~(abs(a - next_at) < 1.f), more = on & ~past & ~(spare_at > next_at);
        put(past, here, next); if (jump) put(jump, here, weather_at(*this, d * a, max(a * width, least * 0.35f)));
        b = pick(past, a + g, b); Weather w = weather_at(*this, d * b, max(b * width, least * 0.35f)); put(past, next, w); put(more, spare, w); spare_at = pick(more, b, spare_at); here_at = pick(past, a, here_at); next_at = pick(past, b, next_at);
      }
    }
    F16 most; auto probe = [&](F16 at, F16 height, F16& f, F16& level, Weather& w) {  // above 0 inside a cloud, with all its small bumps
      F16 a = (at - here_at) / (next_at - here_at); w = {mix(here.cover, next.cover, a), mix(here.base, next.base, a), mix(here.top, next.top, a), mix(here.deck, next.deck, a), mix(here.street, next.street, a), mix(here.bend, next.bend, a), 0.f};
      V16 qp = qd * at; f = shape(*this, w, qp, d.z * at, height, blur, level, &most); M16 thin = on & (f > 0.f) & (f < 0.2f); if (!thin) return f - 0.02f;  // deeper in, small bumps change nothing
      F16 e = f - (F16(1.f) - skin(*this, KNOB, qp, level, blur)) * KNOBS; if (M16 edge = thin & (e < 0.07f)) e = pick(edge, e - (F16(1.f) - skin(*this, CURL, qp, level, blur)) * CURLS, e);
      return pick(thin, e, f - 0.02f);
    };
    F16 f; Weather w; F16 edge = probe(t, H, f, level, w), reach_f = most, thick = dense(*this, w, edge, level, blur); M16 in = on & (thick > 0.f), enter = in & ~inside & (before < 0.f) & (edge > 0.f);
    if (enter) {  // go back to where the edge must be, so steps never show; start inside from there
      F16 lo = last, hi = t, flo = before, fhi = edge;
      for (int i = 0; i < 2 && (enter & (hi - lo > least * 1.3f)); i++) {
        F16 m = mix(lo, hi, clamp(flo / (flo - fhi), 0.05f, 0.95f)), qm = m * (rm * 2.f + m), f2, l2; Weather w2; F16 e = probe(m, qm / (sqrt(F16(r * r) + qm) + r) + h, f2, l2, w2); M16 out_here = e < 0.f;
        M16 more = hi - lo > least * 1.3f, up_to = more & out_here, down_to = more & ~out_here; lo = pick(up_to, m, lo); flo = pick(up_to, e, pick(down_to, flo * 0.6f, flo)); hi = pick(down_to, m, hi); fhi = pick(down_to, e, pick(up_to, fhi * 0.6f, fhi));
      }
      F16 cross = mix(lo, hi, clamp(flo / (flo - fhi), 0.f, 1.f)); out.front = pick(enter & ~met, cross, out.front); last = pick(enter, cross, last); thick_before = pick(enter, 0.f, thick_before); before = pick(enter, F16(1.f), before);
      t = pick(enter, cross + least * 0.6f, t); inside |= enter; known &= ~enter; if ((on & ~enter) == 0) continue;
    }
    F16 part = pick(on & ~enter & (inside | in), t - last, 0.f); M16 lit = on & ~enter & (in | inside); V16 qp = qd * t; M16 near = on & (f > 0.f);
    if (lit) {
      F16 mean = (thick + thick_before) * 0.5f, gone = F16(1.f) - exp(mean * part * -kind.thick), take = pick(lit, out.left * gone, 0.f);
      if (M16 ask = lit & (~known | (out.left > 0.12f))) {  // how much cloud lies toward the sun
        const float reach[2] = {0.16f, 0.62f}; F16 at = 0.f, up_sun = (dot(p, sun) + r * s.sun_up) / far, sum = 0.f;
        for (int i = 0; i < 2; i++) {
          float step = reach[i] * size; at = at + step * 0.4f; F16 l2, b2 = max(blur, step * 0.2f); V16 qq = qp + qs * at;
          F16 g = shape(*this, w, qq, p.z + sun.z * at, H + at * up_sun, b2, l2) - (i == 0 ? (F16(1.f) - skin(*this, KNOB, qq, l2, b2)) * KNOBS + 0.01f : F16(KNOBS * 0.5f)); sum = sum + dense(*this, w, g, l2, b2) * step; at = at + step * 0.6f;
        }
        tau = pick(ask, sum * kind.thick, tau); known |= ask;
      }
      F16 bright = 0.f, k = 1.f; for (auto& p4 : phases) bright = mad(p4, exp(tau * -k), bright), k = k * 0.3f;
      sum_sun = mad(take, bright, sum_sun); sum_sky = mad(take, mad(level, 0.7f, 0.35f), sum_sky); sum_ground = mad(take, (F16(1.f) - level) * 0.5f, sum_ground); depth = mad(take, t, depth); out.left = out.left - take;
      out.front = pick(lit & ~met, min(last, out.front), out.front); out.back = pick(lit, t, out.back); met |= lit;
    }
    F16 skip = pick(near, max(least, -edge * size * 0.12f), max(least, -reach_f * size * 0.25f)), dive = max(least, min(least + thick * (2.f / kind.thick), F16(0.8f / kind.thick) / max(thick, 0.3f)));
    M16 clear = on & (max(here.cover, next.cover) + max(here.street, next.street) * STREET < -SINGLE_SHARE * 0.5f) & (blur < size * 0.4f), over = on & (H > w.top), below = on & (H < w.base);  // nothing before the next station, or before the ray gets down to the tops or up to the bases
    skip = pick(M16(clear | over | below), max(skip, min(pick(clear, F16(1e30f), pick(over, (H - w.top) / max(-rise, 1e-3f), (w.base - H) / max(rise, 1e-3f))), next_at - t + 1.f)), skip);
    M16 go = on & ~enter; last = pick(go, t, last); before = pick(go, pick(in, F16(1.f), min(edge, -1e-3f)), before); thick_before = pick(go, thick, thick_before); inside = (inside & enter) | (in & ~enter); t = pick(go, t + pick(in, dive, skip), t); on &= (t < end) & (out.left > 0.03f);
  }
  if (!met) return out;
  F16 rest = F16(1.f) + clamp((F16(0.06f) - out.left) * (1 / 0.03f), 0.f, 1.f) * out.left / max(F16(1.f) - out.left, 1e-6f), share = (F16(1.f) - out.left) * rest; sum_sun = sum_sun * rest; sum_sky = sum_sky * rest; sum_ground = sum_ground * rest; depth = depth * rest; out.left = F16(1.f) - share;  // nearly closed counts as closed
  F16 k = F16(1.f) / max(share, 1e-6f), mid = depth * k, row[16], light[16], air[16]; V16 p = d * mid; Spot spot = s.spot(p.x, p.y, p.z); s.sun_row(spot.sun, spot.h, row); s.light_row(spot.sun, spot.h, light); s.air_row(d.x, d.y, d.z, mid, air);
  F16 phase = haze_phase(cosine, s.gas.haze_forward);
  for (int c = 0; c < 3; c++) {
    F16 direct = row[c] * SUNLIGHT[c] * s.gas.sun, sky = (light[c] + light[6 + c] * 0.6f) * 0.3183f + NIGHT[c], floor = (direct * max(spot.sun, 0.f) + light[c] + light[6 + c]) * s.gas.ground[c] * 0.3183f;
    out.light[c] = pick(met, mad((sum_sun * direct + sum_sky * sky + sum_ground * floor) * kind.color[c], air[6 + c], mad(air[3 + c], phase, air[c]) * share), 0.f);
  }
  return out;
}

// Whoever comes first computes; anyone else waits. The result does not depend on who it is.
template <class Work> static void once(std::atomic<uint8_t>& flag, Work work) {
  if (flag.load(std::memory_order_acquire) == 2) return;
  uint8_t none = 0; if (flag.compare_exchange_strong(none, 1)) { work(); flag.store(2, std::memory_order_release); } else while (flag.load(std::memory_order_acquire) != 2) _mm_pause();
}
const float* Clouds::node(const AirState& s, int level, int x, int y) const {
  const Grid& g = grids[level]; int bx = x >> 2, by = y >> 2, block = by * g.nx + bx; float* to = const_cast<float*>(&g.nodes[size_t(block) * 96]);
  once(const_cast<std::atomic<uint8_t>&>(g.done[block]), [&] {
    F16 px = to_float((STEPS & I16(3)) + I16(bx * 4)) * float(g.step), py = to_float((STEPS >> 2) + I16(by * 4)) * float(g.step); float from = 0, until = 1e30f;
    if (level) { float near = 1e30f, far = 0; for (int i = 0; i < 9; i++) { const float* n = node(s, 0, std::min(bx * 2 + i % 3, CELLS_X), std::min(by * 2 + i / 3, CELLS_Y)); near = std::min(near, n[64]); far = std::max(far, n[80]); } span_of(near, far, from, until); }
    Haul c = march(s, s.ray(px, py), from, until, s.pixel * 2); for (int i = 0; i < 3; i++) c.light[i].store(to + 16 * i); c.left.store(to + 48); c.front.store(to + 64); c.back.store(to + 80);
  });
  return to + (y & 3) * 4 + (x & 3);
}
void Clouds::span_of(float near, float far, float& from, float& until) const { from = std::max(near * 0.985f - kind.size * 0.2f, 0.f); until = far * 1.007f + kind.size * 0.2f; }  // where a ray between known ones may find cloud
void Clouds::want(const AirState& s, int cell) const {
  once(const_cast<std::atomic<uint8_t>&>(cell_done[cell]), [&] {
    int x = cell % CELLS_X, y = cell / CELLS_X; alignas(64) float v[6][16]; auto take = [&](int level, int x, int y) { for (int i = 0; i < 9; i++) { const float* p = node(s, level, x + i % 3, y + i / 3); for (int k = 0; k < 6; k++) v[k][i] = p[k * 16]; } };
    // Three by three nodes: where the corners foretell the ones between them, blending is good enough.
    auto miss = [&](int k) { const float* n = v[k]; float a = n[0], b = n[2], c = n[6], d = n[8]; return std::max({std::fabs(n[1] - (a + b) / 2), std::fabs(n[3] - (a + c) / 2), std::fabs(n[5] - (b + d) / 2), std::fabs(n[7] - (c + d) / 2), std::fabs(n[4] - (a + b + c + d) / 4)}); };
    auto edge = [&](int k, bool far) { return far ? *std::max_element(v[k], v[k] + 9) : *std::min_element(v[k], v[k] + 9); };
    float* to = const_cast<float*>(&cells[size_t(cell) * 64]); float* f = const_cast<float*>(&fronts[size_t(cell) * 2]);
    int mx = x & ~1, my = y & ~1; take(0, mx, my); f[0] = edge(4, false); f[1] = edge(5, true); float blur = std::min(f[0] * s.pixel * 2 / kind.size, 2.f); bool fine = miss(3) > 0.04f + blur * 0.05f || miss(1) > 0.07f * edge(1, true);
    if (fine) {
      take(1, x * 2, y * 2); f[0] = std::min(f[0], edge(4, false)); f[1] = std::max(f[1], edge(5, true));
      if (miss(3) > 0.22f + blur * 3.f || miss(1) > (0.3f + blur * 3.f) * edge(1, true)) {
        F16 px = to_float((STEPS & I16(3)) + I16(x * CELL)) + 0.5f, py = to_float((STEPS >> 2) + I16(y * CELL)) + 0.5f; float from, until; span_of(f[0], f[1], from, until);
        Haul c = march(s, s.ray(px, py), from, until, s.pixel * 2); for (int i = 0; i < 3; i++) c.light[i].store(to + 16 * i); c.left.store(to + 48); f[0] = std::min(f[0], _mm512_reduce_min_ps(c.front.v)); f[1] = std::max(f[1], _mm512_reduce_max_ps(c.back.v)); return;
      }
    }
    float scale = fine ? 0.5f : 0.25f; F16 a = (to_float(STEPS & I16(3)) + 0.5f) * scale + (fine ? 0.f : float(x & 1)), b = (to_float(STEPS >> 2) + 0.5f) * scale + (fine ? 0.f : float(y & 1)), p = floor(a), q = floor(b); I16 at = to_int(q) * I16(3) + to_int(p); a = a - p; b = b - q;  // pixels in node steps
    for (int k = 0; k < 4; k++) { __m512 n = _mm512_load_ps(v[k]); auto pull = [&](int d) { return F16(_mm512_permutexvar_ps((at + I16(d)).v, n)); }; mix(mix(pull(0), pull(1), a), mix(pull(3), pull(4), a), b).store(to + 16 * k); }
  });
}
Haul Clouds::pixels(const AirState& s, F16 px, F16 py) const {
  I16 x = to_int(clamp(px, 0.f, WIDTH - 1.f)), y = to_int(clamp(py, 0.f, HEIGHT - 1.f)), cell = (x >> 2) + (y >> 2) * I16(CELLS_X), at = (cell << 6) + (x & I16(3)) + ((y & I16(3)) << 2); alignas(64) int id[16]; cell.store(id); int last = -1; for (int i : id) if (i != last) want(s, last = i);
  Haul h; for (int k = 0; k < 3; k++) h.light[k] = gather(cells.data(), at + I16(16 * k)); h.left = gather(cells.data(), at + I16(48)); h.front = gather(fronts.data(), cell << 1); h.back = gather(fronts.data() + 1, cell << 1); return h;
}
}  // namespace cw
