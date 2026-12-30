// Air: scattering of sunlight by gas and haze, from tables. After Bruneton and Neyret 2008 and Hillaire 2020.
#include "inside.hpp"
namespace cw {
namespace {
constexpr int SUNS = 128, DARK = 40, HEIGHTS = 48;          // `through`: entries, of which below the horizon
constexpr int LIGHT_HEIGHTS = 12, GLOW_SIDES = 16, GLOW_UPS = 32, GLOW_SUNS = 48, GLOW_DARK = 16;
constexpr int SIDES = 32, HALF = 64, FAR = 17, FINE = 3;    // `view`: HALF entries each below and above the horizon; FINE steps per distance
F16 sun_index(F16 sun, F16 horizon, int n, int dark) {
  F16 d = sun - horizon;
  return pick(d < 0.f, mad(sqrt(clamp(d * (-1 / 0.35f), 0.f, 1.f)), F16(float(-dark)), F16(float(dark))), mad(sqrt(clamp(d / (F16(1.f) - horizon), 0.f, 1.f)), F16(float(n - 1 - dark)), F16(float(dark))));
}
float sun_at(int i, float horizon, int n, int dark) { float a = i < dark ? float(dark - i) / dark : float(i - dark) / (n - 1 - dark); return i < dark ? horizon - 0.35f * a * a : horizon + (1 - horizon) * a * a; }
F16 horizon_at(F16 h, float R) { h = max(h, 0.f); return -sqrt(h * (h + 2 * R)) / (h + R); }
// How far along a path of length 1 the part w lies. bend 0: dense at the start, 0.5: even, 1: dense at the end.
F16 along(F16 w, F16 bend) { F16 b = bend * 2.f; return w * mad(F16(1.f) - b, w, b); }
F16 along_inverse(F16 s, F16 bend) { F16 b = bend * 2.f; return s * 2.f / max(b + sqrt(max(b * b + (F16(1.f) - b) * s * 4.f, 0.f)), 1e-20f); }
struct Matter { F16 thin, haze, absorb; };
Matter matter(const Gas& g, F16 h) { h = max(h, 0.f); return {exp(h * (-1 / g.thin_scale)), exp(h * (-1 / g.haze_scale)), max(F16(1.f) - abs(h - g.absorb_at) * (1 / g.absorb_wide), 0.f)}; }
F16 fading(const Gas& g, const Matter& m, int c) { return mad(m.thin, g.thin[c], mad(m.haze, g.haze[c] + g.haze_dark[c], m.absorb * g.absorb[c])); }

struct Path { F16 start, length, bend; M16 ground; };
// The part of a ray inside the air. mu: sine of its height above the level at the start.
Path path(const AirState& s, float h, float r, F16 mu) {
  F16 rm = mu * r, low = F16(h * (2 * s.R + h)), high = F16((h - s.span) * (2 * s.R + h + s.span)), a = rm * rm; Path p;
  p.ground = (mu < 0.f) & (a > low);
  F16 root = sqrt(max(a - high, 0.f)), down = low / max(sqrt(max(a - low, 0.f)) - rm, 1e-3f), out = root - rm;
  p.start = h > s.span ? max(-rm - root, 0.f) : F16(0.f);
  p.length = max(pick(p.ground, down, out) - p.start, 1.f); if (h > s.span) p.length = pick((a > high) & (mu < 0.f), p.length, F16(1.f));
  float high_up = std::max(h, 0.f) / (std::max(h, 0.f) + 10000); p.bend = pick(p.ground, F16(high_up), F16(0.5f * high_up)); return p;
}
struct Glow { F16 even[3], haze[3], left[3]; };  // light with the gas's own directions in it; light from haze before its directions; light let through
template <class Each> void march(const AirState& s, float h, float r, F16 mu, float sun, F16 toward, const Path& p, int slices, int fine, bool again, Each each) {
  Glow g; for (int c = 0; c < 3; c++) g.even[c] = g.haze[c] = 0.f, g.left[c] = 1.f;
  F16 phase = F16(0.0596831f) * (F16(1.f) + toward * toward); each(0, g);
  for (int i = 0; i < slices * fine; i++) {
    float n = 1.f / float(slices * fine); F16 a = along(i * n, p.bend), b = along((i + 1) * n, p.bend), t = p.start + p.length * (a + b) * 0.5f, step = p.length * (b - a);
    F16 q = t * (mu * (2 * r) + t), far = sqrt(max(F16(r * r) + q, 1.f)), here = q / (far + r) + h, row[16];
    s.sun_row((t * toward + r * sun) / far, here, row); Matter m = matter(s.gas, here);
    for (int c = 0; c < 3; c++) {
      F16 thin = m.thin * s.gas.thin[c], haze = m.haze * s.gas.haze[c], fade = max(fading(s.gas, m, c), 1e-14f), left = exp(-fade * step), sum = g.left[c] * (F16(1.f) - left) / fade * (SUNLIGHT[c] * s.gas.sun);
      g.even[c] = mad(sum, mad(thin * phase, row[c], (thin + haze) * (again ? row[3 + c] : F16(0.f))), g.even[c]);
      g.haze[c] = mad(sum, haze * row[c], g.haze[c]); g.left[c] = g.left[c] * left;
    }
    if ((i + 1) % fine == 0) each((i + 1) / fine, g);
  }
}
void store(Rows& rows, int lane_step, size_t first, const Glow& g) {  // 16 lanes into 16 rows, `lane_step` rows apart
  __m512 in[16]; F16 out[16]; for (int c = 0; c < 3; c++) in[c] = g.even[c].v, in[3 + c] = g.haze[c].v, in[6 + c] = g.left[c].v; for (int c = 9; c < 16; c++) in[c] = _mm512_setzero_ps();
  turn(in, out); for (int i = 0; i < 16; i++) rows.rows[first + size_t(i) * lane_step] = out[i];
}
F16 cos_side(float nx) { F16 u = (to_float(STEPS)) * (1 / nx); return F16(1.f) - u * u * 2.f; }
}  // namespace

void AirState::sun_row(F16 sun_height, F16 h, F16 out[16]) const {
  through.read(sun_index(sun_height, horizon_at(h, R), SUNS, DARK), sqrt(clamp(h * (1 / span), 0.f, 1.f)) * float(HEIGHTS - 1), 0.f, out);
}
void AirState::light_row(F16 sun_height, F16 h, F16 out[16]) const { light.read(sun_index(sun_height, horizon_at(h, R), SUNS, DARK), sqrt(clamp(h * (1 / span), 0.f, 1.f)) * float(LIGHT_HEIGHTS - 1), 0.f, out); }
void AirState::air_row(F16 dx, F16 dy, F16 dz, F16 distance, F16 out[16]) const {
  F16 mu = mad(dx, up.x, mad(dy, up.y, dz * up.z)), flat = sqrt(max(F16(1.f) - mu * mu, 1e-12f)), c = mad(dx, side.x, mad(dy, side.y, dz * side.z)) / flat;
  Path p = path(*this, h, r, mu); F16 v = pick(p.ground, F16(float(HALF - 1)) - sqrt(clamp((F16(horizon) - mu) / (horizon + 1), 0.f, 1.f)) * float(HALF - 1), F16(float(HALF)) + sqrt(clamp((mu - horizon) / (highest - horizon), 0.f, 1.f)) * float(HALF - 1));
  F16 s = clamp((distance - p.start) / p.length, 0.f, 1.f), i = min(floor(along_inverse(s, p.bend) * float(FAR - 1)), float(FAR - 2)), a = along(i * (1.f / (FAR - 1)), p.bend), b = along((i + 1.f) * (1.f / (FAR - 1)), p.bend);
  view.read(sqrt(clamp((F16(1.f) - c) * 0.5f, 0.f, 1.f)) * float(SIDES - 1), v, pick(distance < 0.f, F16(float(FAR - 1)), i + clamp((s - a) / (b - a), 0.f, 1.f)), out);
}

void Air::open(int planet, Pool& pool) {
  state = std::make_shared<AirState>(); AirState& s = *state; s.planet = planet; s.gas = GAS[planet]; s.R = float(RADIUS[planet]); s.span = std::max(s.gas.top, 1000.f); s.clouds.open(planet, pool); s.waves.open(planet);
  if (s.gas.top == 0) s.gas.thin_scale = s.gas.haze_scale = 1;
  s.through.size(SUNS, HEIGHTS);
  auto height = [&](int j, int n) { float a = float(j) / float(n - 1); return s.span * a * a; };
  pool.run(HEIGHTS, AIR, [&](int j, int, Costs&) {  // sunlight left
    float h = height(j, HEIGHTS), r = s.R + h, horizon = -std::sqrt(h * (h + 2 * s.R)) / r;
    for (int i = 0; i < SUNS; i++) {
      float sun = sun_at(i, horizon, SUNS, DARK), mu = std::max(sun, horizon + 1e-6f), length = std::sqrt(std::max(0.f, r * r * mu * mu + (s.span - h) * (2 * s.R + s.span + h))) - r * mu; F16 sum[3] = {0.f, 0.f, 0.f};
      const int N = 96; F16 bend = 0.f; if (mu < 0) bend = 0.5f;
      for (int k = 0; k < N; k += 16) {
        F16 w = (to_float(STEPS) + float(k)) * (1.f / N), a = along(w, bend), b = along(w + 1.f / N, bend), t = (a + b) * 0.5f * length, q = t * (t + 2 * r * mu), here = q / (sqrt(F16(r * r) + q) + r) + h; Matter m = matter(s.gas, here);
        for (int c = 0; c < 3; c++) sum[c] = mad(fading(s.gas, m, c), (b - a) * length, sum[c]);
      }
      float seen = std::clamp((sun - horizon) / (2 * SUN_RADIUS) + 0.5f, 0.f, 1.f); seen = seen * seen * (3 - 2 * seen); alignas(64) float row[16] = {};
      for (int c = 0; c < 3; c++) row[c] = s.gas.top > 0 ? seen * std::exp(-_mm512_reduce_add_ps(sum[c].v)) : seen;
      s.through.at(i, j) = F16::load(row);
    }
  });
  Rows again = s.through;
  if (s.gas.top > 0) pool.run(HEIGHTS, AIR, [&](int j, int, Costs&) {  // light scattered more than once, taken as the same from all sides
    float h = height(j, HEIGHTS), r = s.R + h, horizon = -std::sqrt(h * (h + 2 * s.R)) / r;
    for (int i = 0; i < SUNS; i++) {
      float sun = sun_at(i, horizon, SUNS, DARK), flat = std::sqrt(std::max(0.f, 1 - sun * sun)), light[3] = {}, share[3] = {};
      for (int k = 0; k < 8; k++) {
        float mu = (k + 0.5f) / 4 - 1; F16 around; { alignas(64) float a[16]; for (int l = 0; l < 16; l++) a[l] = float(std::cos((l + 0.5) * M_PI / 16)); around = F16::load(a); }
        F16 toward = around * (std::sqrt(1 - mu * mu) * flat) + mu * sun; Path p = path(s, h, r, mu); F16 left[3] = {1.f, 1.f, 1.f}, L[3] = {0.f, 0.f, 0.f}, S[3] = {0.f, 0.f, 0.f}; const int N = 20;
        for (int n = 0; n <= N; n++) {
          bool end = n == N; F16 a = along(float(n) / N, p.bend), b = along(float(n + 1) / N, p.bend), t = p.start + p.length * (end ? F16(1.f) : (a + b) * 0.5f), step = p.length * (b - a), q = t * (2 * r * mu + t), far = sqrt(F16(r * r) + q), here = q / (far + r) + h, row[16], high = (t * toward + r * sun) / far;
          s.sun_row(high, here, row); Matter m = matter(s.gas, here);
          for (int c = 0; c < 3; c++) {
            if (end) { L[c] = pick(p.ground, mad(left[c] * row[c], max(high, 0.f) * (s.gas.ground[c] / float(M_PI)), L[c]), L[c]); continue; }
            F16 fade = max(fading(s.gas, m, c), 1e-14f), gone = exp(-fade * step), sum = left[c] * (F16(1.f) - gone) / fade * mad(m.thin, s.gas.thin[c], m.haze * s.gas.haze[c]);
            L[c] = mad(sum, row[c] * (0.25f / float(M_PI)), L[c]); S[c] = S[c] + sum; left[c] = left[c] * gone;
          }
        }
        for (int c = 0; c < 3; c++) light[c] += _mm512_reduce_add_ps(L[c].v) / 128, share[c] += _mm512_reduce_add_ps(S[c].v) / 128;
      }
      alignas(64) float row[16]; s.through.at(i, j).store(row); for (int c = 0; c < 3; c++) row[3 + c] = light[c] / (1 - std::min(share[c], 0.98f)); again.at(i, j) = F16::load(row);
    }
  });
  s.through = again;
  s.glow.size(GLOW_SIDES, GLOW_UPS, GLOW_SUNS); s.light.size(SUNS, LIGHT_HEIGHTS);
  if (s.gas.top == 0) return;
  pool.run(GLOW_SUNS, AIR, [&](int k, int, Costs&) {
    float sun = sun_at(k, 0, GLOW_SUNS, GLOW_DARK), flat = std::sqrt(1 - sun * sun);
    for (int j = 0; j < GLOW_UPS; j++) {
      float a = float(j) / (GLOW_UPS - 1), mu = a * a; F16 toward = cos_side(GLOW_SIDES - 1) * (std::sqrt(1 - mu * mu) * flat) + mu * sun; Path p = path(s, 2, s.R + 2, mu);
      march(s, 2, s.R + 2, mu, sun, toward, p, 1, 40, true, [&](int i, const Glow& g) { if (i) store(s.glow, 1, size_t(k * GLOW_UPS + j) * GLOW_SIDES, g); });
    }
  });
  pool.run(SUNS, AIR, [&](int i, int, Costs&) {
    for (int j = 0; j < LIGHT_HEIGHTS; j++) {
      float h = height(j, LIGHT_HEIGHTS), r = s.R + h, sun = sun_at(i, -std::sqrt(h * (h + 2 * s.R)) / r, SUNS, DARK), flat = std::sqrt(std::max(0.f, 1 - sun * sun)); alignas(64) float row[16] = {};
      const int UPS = 24; alignas(64) float a[16]; for (int l = 0; l < 16; l++) a[l] = float(std::cos((l + 0.5) * M_PI / 16)); F16 around = F16::load(a);
      for (int k = 0; k < UPS; k++) {  // even in the square root of the height, because most light is near the horizon
        float w = (k + 0.5f) / UPS, mu = w * w, area = 2 * w / UPS * float(2 * M_PI) / 16, out = std::sqrt(1 - mu * mu); F16 toward = around * (out * flat) + mu * sun, phase = haze_phase(toward, s.gas.haze_forward);
        march(s, h, r, mu, sun, toward, path(s, h, r, mu), 1, 24, true, [&](int n, const Glow& g) {
          if (n) for (int c = 0; c < 3; c++) { F16 L = mad(g.haze[c], phase, g.even[c]) * area; row[c] += _mm512_reduce_add_ps(L.v) * 0.25f * float(M_PI) / float(M_PI); row[3 + c] += _mm512_reduce_add_ps((L * around).v) * out * 0.5f; row[6 + c] += _mm512_reduce_add_ps(L.v) * mu * 0.5f; }
        });
      }
      s.light.at(i, j) = F16::load(row);
    }
  });
}

void Air::begin(const View& v, Pool& pool) {
  AirState& s = *state; s.camera = v.camera; s.up = narrow(unit(v.camera.at)); s.sun = narrow(unit(v.sun)); s.hour = v.hour; s.pixel = float(v.camera.pixel());
  double r = length(v.camera.at); s.h = std::max(float(r - RADIUS[s.planet]), 0.5f); s.r = s.R + s.h; s.sun_up = dot(s.up, s.sun);
  F3 side = s.sun - s.up * s.sun_up; s.side = dot(side, side) > 1e-10f ? unit(side) : unit(cross(s.up, F3{0.3f, 0.5f, 0.8f}));
  s.horizon = -std::sqrt(s.h * (s.h + 2 * s.R)) / s.r; double t = (RADIUS[s.planet] + s.span) / r; s.highest = t >= 1 ? 1 : float(-std::sqrt(1 - t * t)); s.highest = std::max(s.highest, s.horizon + 1e-5f);
  s.clouds.begin(s); s.waves.begin(s); if (s.gas.top == 0) return;
  if (s.view.rows.empty()) s.view.size(SIDES, 2 * HALF, FAR);
  float flat = std::sqrt(std::max(0.f, 1 - s.sun_up * s.sun_up));
  pool.run(2 * HALF, AIR, [&](int j, int, Costs&) {
    float a = j < HALF ? float(HALF - 1 - j) / (HALF - 1) : float(j - HALF) / (HALF - 1), mu = j < HALF ? s.horizon - a * a * (s.horizon + 1) : s.horizon + a * a * (s.highest - s.horizon);
    if (j == HALF - 1) mu -= 1e-6f; if (j == HALF) mu += 1e-6f;
    Path p = path(s, s.h, s.r, mu); if ((p.ground != 0) != (j < HALF)) p = path(s, s.h, s.r, mu + (j < HALF ? -1e-5f : 1e-5f));
    for (int i = 0; i < SIDES; i += 16) {
      F16 u = (to_float(STEPS) + float(i)) * (1.f / (SIDES - 1)), toward = (F16(1.f) - u * u * 2.f) * (std::sqrt(std::max(0.f, 1 - mu * mu)) * flat) + mu * s.sun_up;
      march(s, s.h, s.r, mu, s.sun_up, toward, p, FAR - 1, FINE, true, [&](int n, const Glow& g) { store(s.view, 1, (size_t(n) * 2 * HALF + j) * SIDES + i, g); });
    }
  });
}

Rgb16 Air::sun(F16 x, F16 y, F16 z) const {
  const AirState& s = *state; Spot p = s.spot(x, y, z); F16 row[16]; s.sun_row(p.sun, p.h, row);
  F16 k = s.clouds.shade(s, x, y, z, sqrt(mad(x, x, mad(y, y, z * z))) * s.pixel) * s.gas.sun; return {row[0] * k * SUNLIGHT[0], row[1] * k * SUNLIGHT[1], row[2] * k * SUNLIGHT[2]};
}
Rgb16 Air::sky(F16 x, F16 y, F16 z, F16 nx, F16 ny, F16 nz) const {
  const AirState& s = *state; Spot p = s.spot(x, y, z); F16 row[16], out[3], lift = dot(V16{nx, ny, nz}, p.up), side = (mad(nx, s.sun.x, mad(ny, s.sun.y, nz * s.sun.z)) - lift * p.sun) / sqrt(max(F16(1.f) - p.sun * p.sun, 1e-6f));
  s.light_row(p.sun, p.h, row);
  F16 cover = s.clouds.cover(x, y, z), sunny[16]; s.sun_row(p.sun, p.h, sunny);  // clouds hide blue sky and hand on white light
  for (int c = 0; c < 3; c++) {
    F16 clear = max(mad(row[3 + c], side, mad(row[6 + c], lift, row[c])), 0.f) + mad(lift, 0.5f, 0.5f) * (s.gas.top > 0 ? NIGHT[c] * float(M_PI) : NIGHT[c]);
    out[c] = mix(clear, clear * 0.4f + sunny[c] * max(p.sun, 0.f) * mad(lift, 0.5f, 0.5f) * (0.22f * SUNLIGHT[c] * s.gas.sun), cover);
  }
  return {out[0], out[1], out[2]};
}

namespace {
// Stars: one in each cell of a cube around the sky, drawn as a spot a little wider than a pixel so it keeps its light.
void stars(const AirState& s, F16 dx, F16 dy, F16 dz, F16 out[3]) {
  const int N = 40; double turn = (s.hour - 12) * 0.26179938779914943654; float co = float(std::cos(turn)), si = float(std::sin(turn));
  F16 x = dx * co - dy * si, y = dx * si + dy * co, z = dz, ax = abs(x), ay = abs(y), az = abs(z); M16 mx = (ax >= ay) & (ax >= az), my = ~mx & (ay >= az);
  F16 n = pick(mx, x, pick(my, y, z)), k = F16(1.f) / abs(n), a = pick(mx, y, x) * k, b = pick(M16(mx | my), z, y) * k, i = clamp(floor((a + 1.f) * (N / 2.f)), 0.f, N - 1.f), j = clamp(floor((b + 1.f) * (N / 2.f)), 0.f, N - 1.f);
  I16 h = (to_int(i) + to_int(j) * I16(N) + pick(mx, I16(0), pick(my, I16(N * N), I16(2 * N * N))) + pick(n < 0.f, I16(3 * N * N), I16(0))) * I16(0x2127599b); h = (h ^ (h >> 15)) * I16(0x2c1b3c6d); h = (h ^ (h >> 12)) * I16(0x297a2d39); h = h ^ (h >> 15);
  I16 g = (h ^ I16(0x5bd1e995)) * I16(0x2c1b3c6d); g = g ^ (g >> 14);
  auto part = [](I16 v, int shift) { return (to_float((v >> shift) & I16(1023)) + 0.5f) * (1 / 1024.f); };
  F16 pa = (i + 0.12f + part(h, 0) * 0.76f) * (2.f / N) - 1.f, pb = (j + 0.12f + part(h, 10) * 0.76f) * (2.f / N) - 1.f, da = pa - a, db = pb - b, len = F16(1.f) / (a * a + b * b + 1.f), along = (da * a + db * b), d2 = (da * da + db * db - along * along * len) * len;
  float wide = std::max(0.62f * s.pixel, 2e-5f); F16 u = (to_float((g >> 8) & I16(0xffff)) + 0.5f) * (1 / 65536.f), lux = pow(u, -0.8f) * 6.4e-9f, light = lux * exp(d2 * (-0.5f / (wide * wide))) * (1 / (2 * float(M_PI) * wide * wide)), warm = part(g, 0);
  out[0] = light * mad(warm, 0.6f, 0.75f); out[1] = light; out[2] = light * mad(warm, -0.7f, 1.35f);
}
}  // namespace

Rgb16 Air::beyond(F16 dx, F16 dy, F16 dz, F16 px, F16 py) const {
  const AirState& s = *state; F16 out[3] = {0.f, 0.f, 0.f}, left[3] = {1.f, 1.f, 1.f}, mu = mad(dx, s.up.x, mad(dy, s.up.y, dz * s.up.z)); M16 open = mu > s.horizon;
  if (s.gas.top > 0) {
    F16 row[16]; s.air_row(dx, dy, dz, -1.f, row); F16 phase = haze_phase(mad(dx, s.sun.x, mad(dy, s.sun.y, dz * s.sun.z)), s.gas.haze_forward); M16 hit = mu < s.highest;
    for (int c = 0; c < 3; c++) out[c] = pick(hit, mad(row[3 + c], phase, row[c]), 0.f), left[c] = pick(hit, row[6 + c], 1.f);
  }
  if (_mm512_reduce_max_ps(out[1].v) < 40 && open) { F16 star[3]; stars(s, dx, dy, dz, star); for (int c = 0; c < 3; c++) out[c] = pick(open, mad(star[c], left[c], out[c] + left[c] * NIGHT[c]), out[c]); }
  F16 ex = dx - s.sun.x, ey = dy - s.sun.y, ez = dz - s.sun.z, d = sqrt(mad(ex, ex, mad(ey, ey, ez * ez))); float edge = std::max(s.pixel, SUN_RADIUS * 0.02f); M16 disc = (d < SUN_RADIUS + edge) & open;
  if (disc) { F16 q = min(d * (1 / SUN_RADIUS), 1.f), dim = mad(sqrt(max(F16(1.f) - q * q, 0.f)), 0.6f, 0.4f) * 1.25f * clamp((F16(SUN_RADIUS) - d) * (1 / edge) + 0.5f, 0.f, 1.f) * (1 / (float(M_PI) * SUN_RADIUS * SUN_RADIUS)); for (int c = 0; c < 3; c++) out[c] = pick(disc, mad(dim * left[c], SUNLIGHT[c] * s.gas.sun, out[c]), out[c]); }
  if (s.clouds.any) { Haul h = s.clouds.pixels(s, px, py); for (int c = 0; c < 3; c++) out[c] = mad(out[c], h.left, h.light[c]); }
  return {out[0], out[1], out[2]};
}
Rgb16 Air::mirror(F16 x, F16 y, F16 z, F16 dx, F16 dy, F16 dz, F16 rough) const {
  const AirState& s = *state; if (s.gas.top == 0) return {NIGHT[0], NIGHT[1], NIGHT[2]};
  Spot p = s.spot(x, y, z); F16 mu = max(dot(V16{dx, dy, dz}, p.up), 0.f), toward = mad(dx, s.sun.x, mad(dy, s.sun.y, dz * s.sun.z)), c = (toward - mu * p.sun) / sqrt(max((F16(1.f) - mu * mu) * (F16(1.f) - p.sun * p.sun), 1e-9f)), row[16];
  s.glow.read(sqrt(clamp((F16(1.f) - c) * 0.5f, 0.f, 1.f)) * float(GLOW_SIDES - 1), sqrt(mu) * float(GLOW_UPS - 1), sun_index(p.sun, 0.f, GLOW_SUNS, GLOW_DARK), row);
  F16 phase = haze_phase(toward, (F16(1.f) - rough * 0.6f) * s.gas.haze_forward), out[3]; for (int k = 0; k < 3; k++) out[k] = mad(row[3 + k], phase, row[k]) + NIGHT[k];
  if (s.clouds.any) {
    Veil v = s.clouds.veil(x, y, z, {dx, dy, dz}, p.h, mu, rough + 0.02f); F16 light[16], sunny[16], near = v.share * smooth(0.01f, 0.12f, mu); s.light_row(p.sun, p.h, light); s.sun_row(p.sun, p.h, sunny);
    F16 bright = mad(haze_phase(toward, 0.6f), 0.5f, 0.05f) * (F16(1.f) - v.share * 0.5f); for (int k = 0; k < 3; k++) out[k] = mix(out[k], sunny[k] * bright * (SUNLIGHT[k] * s.gas.sun) + light[k] * 0.35f + out[k] * 0.25f, near);
  }
  return {out[0], out[1], out[2]};
}
M16 Air::hidden(F16 x, F16 y, F16 z, F16 px, F16 py) const {
  const AirState& s = *state; if (!s.clouds.any) return 0; M16 low = s.spot(x, y, z).h < s.clouds.kind.low; if (!low) return 0;
  Haul h = s.clouds.pixels(s, px, py); return low & (h.left <= 0.f) & (mad(x, x, mad(y, y, z * z)) > h.back * h.back);
}
void Air::between(F16 x, F16 y, F16 z, F16 px, F16 py, Rgb16& seen) const {
  const AirState& s = *state; if (s.gas.top == 0) return;
  F16 d = sqrt(max(mad(x, x, mad(y, y, z * z)), 1e-12f)), k = F16(1.f) / d, dx = x * k, dy = y * k, dz = z * k, row[16]; s.air_row(dx, dy, dz, d, row);
  F16 phase = haze_phase(mad(dx, s.sun.x, mad(dy, s.sun.y, dz * s.sun.z)), s.gas.haze_forward);
  seen.r = mad(seen.r, row[6], mad(row[3], phase, row[0])); seen.g = mad(seen.g, row[7], mad(row[4], phase, row[1])); seen.b = mad(seen.b, row[8], mad(row[5], phase, row[2]));
  if (!s.clouds.any) return;
  Haul h = s.clouds.pixels(s, px, py); F16 high = s.spot(x, y, z).h; M16 low = high < s.clouds.kind.low;
  M16 none = (d <= h.front) | (low & M16(s.h < s.clouds.kind.low ? 0xffff : 0)), part = ~none & ~low & (d < h.back);  // a point below the clouds has all of them in front, or none
  if (part) { Haul p = s.clouds.march(s, {dx, dy, dz}, 0.f, d, s.pixel * 2); for (int c = 0; c < 3; c++) h.light[c] = pick(part, p.light[c], h.light[c]); h.left = pick(part, p.left, h.left); }
  h.left = pick(none, F16(1.f), h.left); for (auto& l : h.light) l = pick(none, F16(0.f), l);
  seen = {mad(seen.r, h.left, h.light[0]), mad(seen.g, h.left, h.light[1]), mad(seen.b, h.left, h.light[2])};
}
}  // namespace cw
