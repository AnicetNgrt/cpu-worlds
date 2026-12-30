// Clouds as volumes: round bumps carved into weather, marched from the camera, coarsely where the sky is smooth and per pixel at edges.
#include "inside.hpp"
namespace cw {
namespace {
constexpr int SIDE3 = 128, ROW = SIDE3 + 2, MAP = 768, MAP_ROW = MAP + 2;
constexpr float LUMP[4] = {9.f, 1.f, 0.19f, 0.033f};  // widths of the four sizes of bumps, as a share of CloudKind::size
const V3 AXES[3] = {{0.36, 0.48, -0.8}, {-0.8, 0.6, 0}, {0.48, 0.64, 0.6}};  // the noise is turned so its grid never lines up with a face of the planet
F3 noise_axes(V3 v) { return {float(dot(AXES[0], v)), float(dot(AXES[1], v)), float(dot(AXES[2], v))}; }
V3 turn_z(V3 v, double a) { double c = std::cos(a), s = std::sin(a); return {c * v.x + s * v.y, c * v.y - s * v.x, v.z}; }
F16 read_bumps(const uint16_t* p, F16 x, F16 y, F16 z) {
  F16 ix = floor(x), iy = floor(y), iz = floor(z), fx = x - ix, fy = y - iy, fz = z - iz; I16 m = SIDE3 - 1, X = to_int(ix) & m, Y = to_int(iy) & m, Z = to_int(iz) & m, Y1 = (Y + 1) & m, Z1 = (Z + 1) & m;
  auto row = [&](I16 b, I16 c) { I16 v = _mm512_i32gather_epi32((X + I16(ROW) * (b + (c << 7))).v, p, 2); F16 lo = to_float(v & I16(0xffff)), hi = to_float(v >> 16); return mix(lo, hi, fx); };
  return mix(mix(row(Y, Z), row(Y1, Z), fy), mix(row(Y, Z1), row(Y1, Z1), fy), fz) * (1 / 65535.f);
}
Weather read_weather(const uint32_t* map, V16 d) {
  F16 ax = abs(d.x), ay = abs(d.y), az = abs(d.z); M16 mx = (ax >= ay) & (ax >= az), my = ~mx & (ay >= az); F16 n = pick(mx, d.x, pick(my, d.y, d.z)), k = F16(1.f) / abs(n), a = pick(mx, d.y, d.x) * k, b = pick(M16(mx | my), d.z, d.y) * k;
  F16 x = (a + 1.f) * (MAP / 2.f) + 0.5f, y = (b + 1.f) * (MAP / 2.f) + 0.5f, ix = min(floor(x), float(MAP)), iy = min(floor(y), float(MAP)), fx = x - ix, fy = y - iy; I16 face = pick(mx, I16(0), pick(my, I16(2), I16(4))) + pick(n < 0.f, I16(1), I16(0)), at = (face * I16(MAP_ROW) + to_int(iy)) * I16(MAP_ROW) + to_int(ix);
  I16 v[4]; for (int i = 0; i < 4; i++) v[i] = gather(reinterpret_cast<const int*>(map), at + I16((i & 1) + (i >> 1) * MAP_ROW));
  auto part = [&](int shift, int bits) { auto c = [&](int i) { return to_float((v[i] >> shift) & I16((1 << bits) - 1)); }; return mix(mix(c(0), c(1), fx), mix(c(2), c(3), fx), fy) * (1 / float((1 << bits) - 1)); };
  return {part(0, 12), part(12, 10), part(22, 10)};
}
F16 bigger(F16 w, float lump) { return clamp((w * (1 / lump) - 0.12f) * 2.6f, 0.f, 1.f); }  // 0: these bumps are much larger than w; 1: smaller, so only their average counts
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
        sum = mad(sqrt(best), -(o == 0 ? 0.62f : o == 1 ? 0.26f : 0.12f), sum);
      }
      sum.store(&raw[(size_t(z) * N + y) * N + x]);
    }
  });
  std::vector<float> sorted(raw); std::sort(sorted.begin(), sorted.end()); std::vector<float> step(1025); for (int i = 0; i <= 1024; i++) step[i] = sorted[std::min(sorted.size() - 1, sorted.size() * i / 1024)];
  bumps.assign(size_t(N) * N * ROW + 32, 0);
  pool.run(N, AIR, [&](int z, int, Costs&) { for (int y = 0; y < N; y++) for (int x = 0; x < ROW; x++) {  // evenly spread, so a share of cover is a threshold
    float v = raw[(size_t(z) * N + y) * N + x % N]; int i = int(std::upper_bound(step.begin(), step.end(), v) - step.begin()) - 1; i = std::clamp(i, 0, 1023); float w = step[i + 1] > step[i] ? (v - step[i]) / (step[i + 1] - step[i]) : 0; bumps[(size_t(z) * N + y) * ROW + x] = uint16_t(std::clamp((i + w) / 1024, 0.f, 1.f) * 65535);
  } });
  map.assign(size_t(6) * MAP_ROW * MAP_ROW + 16, 0);
  pool.run(6 * MAP_ROW, AIR, [&](int j, int, Costs&) {
    int f = j / MAP_ROW, y = j % MAP_ROW; float sign = f & 1 ? -1.f : 1.f, b = (y - 0.5f) * 2 / MAP - 1;
    for (int x = 0; x < MAP_ROW; x += 16) {
      F16 a = (to_float(STEPS) + (x - 0.5f)) * (2.f / MAP) - 1.f; V16 d = unit(f < 2 ? V16{sign, a, b} : f < 4 ? V16{a, sign, b} : V16{a, b, sign}); Weather w = weather(kind, d);
      I16 v = to_int(w.cover * 4095.f + 0.5f) | to_int(clamp(w.base, 0.f, 1.f) * 1023.f + 0.5f) << 12 | to_int(clamp(w.top, 0.f, 1.f) * 1023.f + 0.5f) << 22; int n = std::min(16, MAP_ROW - x); _mm512_mask_storeu_epi32(&map[size_t(j) * MAP_ROW + x], M16((1 << n) - 1), v.v);
    }
  });
  node_done = std::vector<std::atomic<uint8_t>>(NODES_X * NODES_Y); cell_done = std::vector<std::atomic<uint8_t>>(CELLS_X * CELLS_Y); nodes.resize(size_t(NODES_X) * NODES_Y * 16 * 6); cells.resize(size_t(CELLS_X) * CELLS_Y * 64 + 16); fronts.resize(size_t(CELLS_X) * CELLS_Y * 2 + 16);
}

void Clouds::begin(const AirState& s) {
  if (!any) return;
  turn = std::fmod(s.camera.time * kind.wind / R, 2 * M_PI); V3 at = turn_z(s.camera.at, turn); h = s.h; r = s.r; up = s.up; toward = s.sun;
  V3 a[3]; for (int i = 0; i < 3; i++) { V3 e{i == 0 ? 1. : 0., i == 1 ? 1. : 0., i == 2 ? 1. : 0.}; a[i] = turn_z(e, turn); F3 n = noise_axes(a[i]); for (int k = 0; k < 3; k++) axes[k][i] = k == 0 ? n.x : k == 1 ? n.y : n.z; }
  co = float(std::cos(turn)); si = float(std::sin(turn));
  for (int k = 0; k < 4; k++) { double tile = double(LUMP[k]) * kind.size * 4; scale[k] = float(SIDE3 / tile); for (int i = 0; i < 3; i++) { double q = dot(AXES[i], at) / tile + 0.37 * k; shift[k][i] = float((q - std::floor(q)) * SIDE3); } }
  for (auto& d : node_done) d.store(0, std::memory_order_relaxed); for (auto& d : cell_done) d.store(0, std::memory_order_relaxed);
}

namespace {
V16 to_noise(const Clouds& c, V16 p) { auto& m = c.axes; return {mad(p.x, m[0][0], mad(p.y, m[0][1], p.z * m[0][2])), mad(p.x, m[1][0], mad(p.y, m[1][1], p.z * m[1][2])), mad(p.x, m[2][0], mad(p.y, m[2][1], p.z * m[2][2]))}; }
F16 bump(const Clouds& c, int k, V16 q, F16 width) {  // q: metres from the camera in the noise's axes
  F16 blur = bigger(width, LUMP[k] * c.kind.size); if (M16(~(blur < 1.f)) == 0xffff) return 0.5f;
  return mix(read_bumps(c.bumps.data(), mad(q.x, c.scale[k], c.shift[k][0]), mad(q.y, c.scale[k], c.shift[k][1]), mad(q.z, c.scale[k], c.shift[k][2])), 0.5f, blur);
}
Weather weather_at(const Clouds& c, V16 p) {  // p: metres from the camera in the planet's axes
  V16 a{p.x + c.up.x * c.r, p.y + c.up.y * c.r, p.z + c.up.z * c.r}; return read_weather(c.map.data(), {a.x * c.co + a.y * c.si, a.y * c.co - a.x * c.si, a.z});
}
// Above 0 inside a cloud. `level` is the height between base and top.
F16 shape(const Clouds& c, const Weather& w, V16 q, F16 height, F16 width, F16& level) {
  float span = c.kind.high - c.kind.low; F16 base = w.base * span + c.kind.low, top = max(w.top * span + c.kind.low, base + span * 0.08f); level = clamp((height - base) / (top - base), 0.f, 1.f);
  F16 grow = min(level * 14.f, 1.f) * (F16(1.f) - level * level), wide = bump(c, 0, q, width), cover = clamp(w.cover + (wide - 0.5f) * 1.1f * min(w.cover * 3.f, 1.f), 0.f, 1.f);
  return bump(c, 1, q, width) - 1.f + cover * grow;
}
// How dense the cloud is, 0 to 1. Cloud smaller than `width` becomes its average.
F16 dense(const Clouds& c, F16 edge, F16 width) { F16 soft = mix(0.05f, 0.9f, bigger(width, c.kind.size)); return clamp(mad(edge, F16(1.f) / soft, bigger(width, c.kind.size) * 0.5f), 0.f, 1.f); }
}  // namespace

F16 Clouds::shade(const AirState&, F16 x, F16 y, F16 z, F16 width) const {
  if (!any) return 1.f;
  V16 p{x, y, z}; F16 q = mad(F16(2 * r), dot(p, V16{up.x, up.y, up.z}), dot(p, p)), far = sqrt(max(F16(r * r) + q, 1.f)), height = q / (far + r) + h, rise = mad(x + up.x * r, toward.x, mad(y + up.y * r, toward.y, (z + up.z * r) * toward.z)) / far;
  M16 lit = (rise > -0.02f) & (height < kind.high); if (!lit) return 1.f;
  F16 rm = rise * far, a = rm * rm, low = (F16(kind.low) - height) * (far * 2.f + kind.low - height), high = (F16(kind.high) - height) * (far * 2.f + kind.high - height);
  F16 from = max(low / max(sqrt(max(a + low, 0.f)) + rm, 1.f), 0.f), until = max(high / max(sqrt(max(a + high, 0.f)) + rm, 1.f), 0.f); until = min(until, from + kind.size * 40);
  V16 sun{toward.x, toward.y, toward.z}; Weather w = weather_at(*this, p + sun * ((from + until) * 0.4f)); V16 qs = to_noise(*this, sun), qp = to_noise(*this, p); const int N = 8; F16 step = (until - from) * (1.f / N), sum = 0.f; width = max(width, max(step * 0.12f, kind.size * 0.02f));
  if (M16 clear = w.cover > 0.f; !(clear & lit)) return 1.f;
  for (int i = 0; i < N; i++) { F16 t = from + step * (i + 0.5f), qh = t * (rm * 2.f + t), H = qh / (sqrt(far * far + qh) + far) + height, level, f = shape(*this, w, qp + qs * t, H, width, level); sum = sum + dense(*this, f - 0.11f, width); }
  return pick(lit, exp(min(sum * step, F16(kind.size * 1.2f)) * -kind.thick), 1.f);
}

Haul Clouds::march(const AirState& s, V16 d, F16 from, F16 until, float width) const {
  Haul out; F16 mu = d.x * up.x + d.y * up.y + d.z * up.z, rm = mu * r, a = rm * rm, ground = F16(h * (2 * R + h)), low = F16((h - kind.low) * (2 * R + h + kind.low)), high = F16((h - kind.high) * (2 * R + h + kind.high));
  M16 hits = (mu < 0.f) & (a > ground), under = (mu < 0.f) & (a > low); F16 root = sqrt(max(a - high, 0.f)), low_root = sqrt(max(a - low, 0.f));
  F16 start = h > kind.high ? pick((mu < 0.f) & (a > high), max(-rm - root, 0.f), F16(1e30f)) : F16(0.f), again = low_root - rm;  // again: where the ray rises into the clouds' heights from below
  F16 end = min(until, pick(hits, h > kind.low ? -rm - low_root : F16(0.f), root - rm)); if (h < kind.low) start = max(start, again);
  F16 t = max(from, start); M16 on = t < end, inside = 0, met = 0; out.left = 1.f; out.front = 1e30f; out.back = 0.f; for (auto& l : out.light) l = 0.f;
  if (!on) return out;
  V16 qd = to_noise(*this, d), sun{toward.x, toward.y, toward.z}, qs = to_noise(*this, sun); F16 cosine = dot(d, sun), sum_sun = 0.f, sum_sky = 0.f, sum_ground = 0.f, depth = 0.f, before = -1.f, last = t, thick_before = 0.f; const float size = kind.size, fine = size * 0.012f;
  auto lobe = [&](float g) { F16 b = F16(1 + g * g) - cosine * (2 * g); return F16((1 - g * g) * 0.0795775f) / (b * sqrt(b)); };
  F16 phases[4]; { float g = 1, gain = 1; for (auto& p : phases) { p = (lobe(0.82f * g) * 0.7f + lobe(-0.25f * g) * 0.3f) * gain; g *= 0.5f; gain *= 0.72f; } }
  for (int n = 0; n < 160 && on; n++) {
    F16 q = t * (rm * 2.f + t), H = q / (sqrt(F16(r * r) + q) + r) + h, wide = t * width, least = max(wide * 1.5f, max(t * 0.0025f, fine)), level; V16 p = d * t;
    M16 gap = on & (H < kind.low) & under; if (h > kind.low && gap) { t = pick(gap, max(again, t + 1.f), t); before = pick(gap, F16(-1.f), before); last = pick(gap, t, last); inside &= ~gap; on &= t < end; continue; }
    F16 blur = max(wide, least * 0.35f); Weather w = weather_at(*this, p); V16 qp = qd * t; F16 f = shape(*this, w, qp, H, blur, level); M16 near = on & (f > 0.f);
    F16 carve = 0.f; if (near) carve = (F16(1.f) - bump(*this, 2, qp, blur)) * 0.2f + (blur < size * 0.02f ? (F16(1.f) - bump(*this, 3, qp, blur)) * 0.05f : F16(0.025f)); else carve = 0.11f;
    F16 edge = f - carve; edge = pick(near, edge, f - 0.02f); F16 thick = dense(*this, edge, blur); M16 in = on & (thick > 0.f);
    // Coming in: go back to where the edge must be, so steps never show.
    M16 enter = in & ~inside; F16 cross = pick(before < 0.f, mix(last, t, clamp(before / (before - edge - 1e-6f), 0.f, 1.f)), last);
    F16 part = pick(inside, t - last, pick(enter, t - cross, 0.f)); M16 lit = on & (in | inside);
    if (lit) {
      F16 tau = F16(0.f), at = 0.f; const float reach[5] = {0.03f, 0.05f, 0.11f, 0.24f, 0.5f};
      for (int i = 0; i < 5; i++) {
        float step = reach[i] * size; at = at + step * 0.5f; F16 l2, b2 = max(blur, step * 0.3f); V16 qq = qp + qs * at; F16 rise = (dot(p, sun) + r * s.sun_up) / (H + R), g = shape(*this, w, qq, H + at * rise, b2, l2) - (i < 2 ? (F16(1.f) - bump(*this, 2, qq, b2)) * 0.2f : F16(0.1f)) - 0.02f;
        tau = tau + dense(*this, g, b2) * step; at = at + step * 0.5f;
      }
      tau = tau * kind.thick; F16 bright = 0.f, k = 1.f; for (auto& p4 : phases) bright = mad(p4, exp(tau * -k), bright), k = k * 0.32f;
      F16 mean = (thick + thick_before) * 0.5f, gone = F16(1.f) - exp(mean * part * -kind.thick), take = pick(lit, out.left * gone, 0.f);
      sum_sun = mad(take, bright, sum_sun); sum_sky = mad(take, mad(level, 0.65f, 0.25f), sum_sky); sum_ground = mad(take, (F16(1.f) - level) * 0.5f, sum_ground); depth = mad(take, t, depth); out.left = out.left - take;
      out.front = pick(lit & ~met, pick(enter, cross, last), out.front); out.back = pick(lit, t, out.back); met |= lit;
    }
    F16 skip = pick(near, max(least, -edge * size * 0.25f), max(least, -f * size * 0.42f)), dive = max(least, F16(size * 0.02f)) * (F16(1.f) + (F16(1.f) - out.left) * 2.f);
    last = pick(on, t, last); before = pick(on, pick(in, F16(1.f), edge), before); thick_before = pick(on, thick, thick_before); inside = in; t = pick(on, t + pick(in, dive, skip), t); on &= (t < end) & (out.left > 0.012f);
  }
  if (!met) return out;
  F16 share = F16(1.f) - out.left, k = F16(1.f) / max(share, 1e-6f), mid = depth * k, row[16], light[16], air[16]; V16 p = d * mid; Spot spot = s.spot(p.x, p.y, p.z); s.sun_row(spot.sun, spot.h, row); s.light_row(spot.sun, spot.h, light); s.air_row(d.x, d.y, d.z, mid, air);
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
void Clouds::node_block(const AirState& s, int block) const {
  once(const_cast<std::atomic<uint8_t>&>(node_done[block]), [&] {
    F16 px = to_float((STEPS & I16(3)) + I16(block % NODES_X * 4)) * float(CELL), py = to_float((STEPS >> 2) + I16(block / NODES_X * 4)) * float(CELL);
    Haul c = march(s, s.ray(px, py), 0.f, 1e30f, s.pixel * 2); float* to = const_cast<float*>(&nodes[size_t(block) * 96]); for (int i = 0; i < 3; i++) c.light[i].store(to + 16 * i); c.left.store(to + 48); c.front.store(to + 64); c.back.store(to + 80);
  });
}
void Clouds::want(const AirState& s, int cell) const {
  once(const_cast<std::atomic<uint8_t>&>(cell_done[cell]), [&] {
    int x = cell % CELLS_X, y = cell / CELLS_X; float v[4][6], least[6], most[6];
    for (int i = 0; i < 4; i++) { int nx = x + (i & 1), ny = y + (i >> 1), b = (ny >> 2) * NODES_X + (nx >> 2); node_block(s, b); const float* p = &nodes[size_t(b) * 96 + (ny & 3) * 4 + (nx & 3)]; for (int k = 0; k < 6; k++) v[i][k] = p[k * 16]; }
    for (int k = 0; k < 6; k++) least[k] = std::min({v[0][k], v[1][k], v[2][k], v[3][k]}), most[k] = std::max({v[0][k], v[1][k], v[2][k], v[3][k]});
    float* to = const_cast<float*>(&cells[size_t(cell) * 64]); float* f = const_cast<float*>(&fronts[size_t(cell) * 2]); f[0] = least[4]; f[1] = most[5];
    if (most[3] - least[3] > 0.05f || most[1] - least[1] > 0.10f * most[1]) {
      F16 px = to_float((STEPS & I16(3)) + I16(x * CELL)) + 0.5f, py = to_float((STEPS >> 2) + I16(y * CELL)) + 0.5f;
      Haul c = march(s, s.ray(px, py), std::max(least[4] * 0.97f - kind.size * 0.1f, 0.f), 1e30f, s.pixel * 2); for (int i = 0; i < 3; i++) c.light[i].store(to + 16 * i); c.left.store(to + 48); f[0] = std::min(f[0], _mm512_reduce_min_ps(c.front.v)); f[1] = std::max(f[1], _mm512_reduce_max_ps(c.back.v)); return;
    }
    F16 a = to_float(STEPS & I16(3)) * 0.25f + 0.125f, b = to_float(STEPS >> 2) * 0.25f + 0.125f; for (int k = 0; k < 4; k++) mix(mix(F16(v[0][k]), F16(v[1][k]), a), mix(F16(v[2][k]), F16(v[3][k]), a), b).store(to + 16 * k);
  });
}
Haul Clouds::pixels(const AirState& s, F16 px, F16 py) const {
  I16 x = to_int(clamp(px, 0.f, WIDTH - 1.f)), y = to_int(clamp(py, 0.f, HEIGHT - 1.f)), cell = (x >> 2) + (y >> 2) * I16(CELLS_X), at = (cell << 6) + (x & I16(3)) + ((y & I16(3)) << 2); alignas(64) int id[16]; cell.store(id); int last = -1; for (int i : id) if (i != last) want(s, last = i);
  Haul h; for (int k = 0; k < 3; k++) h.light[k] = gather(cells.data(), at + I16(16 * k)); h.left = gather(cells.data(), at + I16(48)); h.front = gather(fronts.data(), cell << 1); h.back = gather(fronts.data() + 1, cell << 1); return h;
}
}  // namespace cw
