// The surface and colour of sea, lakes and surf, as a pure function of place, time, pixel size and state. 16 spots at a time.
//   Sea sea(corners of a tile, weather there)   once for each tile
//   Moment now = sea.at(time, pixel)            once for each tile and picture
//   sea.look(now, spots, look)                  for every 16 pixels
// Rules and sources: ../rules/pelagos.md, "Coasts and water". The chance in it is the phase of each wave, as in a real sea.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "../state/sphere.hpp"
#include "material.hpp"
namespace cw::water {
using material::F; using material::I; using material::LANES;

struct Weather { float wave_height, wave_period, wind_e, wind_n; };  // significant height m, peak period s, wind at 10 m in m/s: layers wave_height, wave_period, wind_e, wind_n

struct Spot {
  F x, y;               // place in the tile's flat axes, m from its middle
  F u, v;               // the same, 0-1 from the first corner to the last
  F pixel;              // width of the pixel on the water, m
  F depth;              // still water above the ground, m. Negative on the dry beach
  F wave_height;        // here, m: smaller behind a headland than at the corners
  F shore_time;         // s a wave needs from here to the shore; and how it changes along x and y, s/m
  F shore_time_x, shore_time_y;
  F beach;              // slope of the beach at the water line, m/m
  F sediment, plankton; // g/m3 of mud, mg/m3 of chlorophyll
};
struct Look {
  F height;             // of the surface above still water, m. On the beach: of the wash above the still water line
  F depth;              // water above the ground now, m; 0 where the beach is dry at this moment
  F slope_x, slope_y;   // of the surface
  F slope_variance;     // mean squared slope of the waves smaller than the pixel, both directions together
  F foam;               // share of the surface under foam, 0-1
  F absorb_red, absorb_green, absorb_blue;     // 1/m
  F scatter_red, scatter_green, scatter_blue;  // back toward the light, 1/m
};
struct Colour { F red, green, blue; };

namespace detail {
using namespace material::detail;
#if defined(__AVX512F__)
CW_IN F mad(F a, F b, F c) { return _mm512_fmadd_ps(a, b, c); }
CW_IN F nearest(F v) { return _mm512_roundscale_ps(v, 8); }
#else
CW_IN F mad(F a, F b, F c) { for (int i = 0; i < LANES; i++) a[i] = std::fma(a[i], b[i], c[i]); return a; }
CW_IN F nearest(F v) { for (int i = 0; i < LANES; i++) v[i] = std::nearbyint(v[i]); return v; }
#endif
CW_IN void turn(F t, F& c, F& s) {  // cosine and sine of t turns, error under 5e-5
  t -= nearest(t); const F q = t * t;
  c = mad(mad(mad(mad(f(45.64645289f), q, f(-82.40350284f)), q, f(64.67342439f)), q, f(-19.73104139f)), q, f(0.99995979f));
  s = t * mad(mad(mad(mad(f(32.78134376f), q, f(-74.47797496f)), q, f(81.36681021f)), q, f(-41.33121399f)), q, f(6.28305579f));
}
CW_IN F angle(F c, F s) {  // in turns, -0.5 to 0.5
  const F ac = c < 0 ? -c : c, as = s < 0 ? -s : s, big = hi(ac, as) + 1e-20f, q = lo(ac, as) / big, z = q * q;
  F a = q * mad(mad(mad(f(-0.0464964749f), z, f(0.15931422f)), z, f(-0.327622764f)), z, f(1.f)) * 0.159154943f;
  a = as > ac ? 0.25f - a : a; a = c < 0 ? 0.5f - a : a; return s < 0 ? -a : a;
}
inline constexpr double TAU = 6.283185307179586, TENSION = 7.2e-5;  // surface tension / density, m3/s2
inline constexpr double LONGEST = 800;  // m
inline constexpr int OCTAVES = 15, LONG_OCTAVES = 7, PER_LONG = 48, PER_SHORT = 28, SHORE = 20;  // from 800 m to 2.4 cm; the first seven are over 6 m

// Energy of a wind sea by frequency, any scale (JONSWAP).
inline double jonswap(double f, double peak) {
  if (f < 0.4 * peak) return 0;
  double r = f / peak, w = r < 1 ? 0.07 : 0.09;
  return std::pow(r, -5) * std::exp(-1.25 * std::pow(r, -4)) * std::pow(3.3, std::exp(-(r - 1) * (r - 1) / (2 * w * w)));
}
// Share of energy by direction: narrow at the peak, wide for short waves (Hasselmann and others 1980). Integral over all directions is 1 within 4%.
inline double spread(double cosine, double r) {  // r: frequency / peak frequency
  double s = r < 1 ? 6.97 * std::pow(r, 4.06) : 9.77 * std::pow(r, -2.33); s = std::max(s, 2.0);
  return std::pow(std::max(0.0, 0.5 * (1 + cosine)), s) * std::sqrt(s + 0.27) / 3.5449;
}
}  // namespace detail

struct Moment { float pixel; std::vector<float> phase, shore; };  // where each wave is now at the middle of the tile, in turns

class Sea {
 public:
  V3 middle, ex, ey;  // middle of the tile, m from the planet's centre, and its flat axes
  // corners: unit vectors of the tile's corners (x y) = (0 0) (1 0) (0 1) (1 1), and the weather there. Neighbours share corners, so waves run on across tiles.
  Sea(double radius, double gravity, const V3 corners[4], const Weather weather[4]);
  Moment at(double time, float pixel) const;  // time in s; pixel: the smallest in the tile, m
  void look(const Moment& now, const Spot& s, Look& out) const;
  size_t count() const { return waves.size() + shore.size(); }
 private:
  struct Blend { float c, u, v, uv; F at(F x, F y, F xy) const { using namespace detail; return mad(xy, f(uv), mad(y, f(v), mad(x, f(u), f(c)))); } };  // between the four corners
  struct Wave { float kx, ky, ux, uy, k; Blend a; double frequency, start; };  // turns per m; direction; rad/m; height m (for a sea of height 1 at the shore); turns per s; turns
  std::vector<Wave> waves, shore; int first[detail::OCTAVES + 1];
  Blend slopes[detail::OCTAVES], height, wind, period; float gravity;
};

inline Sea::Sea(double radius, double g, const V3 c[4], const Weather w[4]) : gravity(float(g)) {
  using namespace detail;
  const V3 m = unit(c[0] + c[1] + c[2] + c[3]), along = c[1] + c[3] - c[0] - c[2];
  middle = m * radius; ex = unit(along - m * dot(along, m)); ey = cross(m, ex);
  auto blend = [](const double v[4]) { return Blend{float(v[0]), float(v[1] - v[0]), float(v[2] - v[0]), float(v[0] - v[1] - v[2] + v[3])}; };
  V3 toward[4]; double peak[4], speed[4], tall[4], seconds[4];
  for (int q = 0; q < 4; q++) {
    const double r = std::max(1e-9, std::hypot(c[q].x, c[q].y)); const V3 e{-c[q].y / r, c[q].x / r, 0}, v = e * w[q].wind_e + cross(c[q], e) * w[q].wind_n + e * 1e-6;
    toward[q] = unit(v); speed[q] = length(v); tall[q] = w[q].wave_height; seconds[q] = std::max(0.5f, w[q].wave_period); peak[q] = 1 / seconds[q];
  }
  height = blend(tall); wind = blend(speed); period = blend(seconds);

  // The planet is cut into fields 245 km wide, each with its own waves. Along a border both sets run, together with the energy of one.
  struct Field { V3 centre, ex, ey; uint64_t seed; double share[4]; }; std::vector<Field> fields;
  constexpr int FIELDS = 64; constexpr double BAND = 0.02;
  const FacePoint at = locate(m); const int64_t x0 = std::clamp<int64_t>(int64_t((at.a + 1) * FIELDS / 2), 0, FIELDS - 1), y0 = std::clamp<int64_t>(int64_t((at.b + 1) * FIELDS / 2), 0, FIELDS - 1);
  for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
    const int64_t fx = x0 + dx, fy = y0 + dy; if ((fx < 0 || fx >= FIELDS) && (fy < 0 || fy >= FIELDS)) continue;
    const Cell cell = wrap(FIELDS, {at.face, fx, fy}); Field f; double any = 0;
    f.centre = cell_direction(FIELDS, cell); f.ex = unit(cross({0.36, 0.48, 0.8}, f.centre)); f.ey = cross(f.centre, f.ex); f.seed = mix(uint64_t(cell.face) << 40 | uint64_t(cell.y) << 20 | uint64_t(cell.x));
    for (int q = 0; q < 4; q++) {
      const double n = dot(c[q], FACE_N[at.face]), a = (std::atan(dot(c[q], FACE_U[at.face]) / n) * 4 / M_PI + 1) * FIELDS / 2, b = (std::atan(dot(c[q], FACE_V[at.face]) / n) * 4 / M_PI + 1) * FIELDS / 2;
      auto ramp = [&](double d) { double t = std::clamp(d / BAND * 0.5 + 0.5, 0.0, 1.0); return t * t * (3 - 2 * t); };
      f.share[q] = std::sqrt(ramp(a - fx) * ramp(fx + 1 - a) * ramp(b - fy) * ramp(fy + 1 - b)); any += f.share[q];
    }
    if (any > 0) fields.push_back(f);
  }

  // Swell and wind sea: energy by frequency and direction, scaled so that the set has the height it should.
  constexpr double GOLDEN = 0.6180339887498949; auto chance = [](uint64_t seed) { return double(mix(seed) >> 12) * 0x1p-52; };
  struct One { int octave; double k, step, frequency, energy[4]; V3 way; const Field* field; double start; }; std::vector<One> set;
  for (const Field& f : fields) {
    const size_t from = set.size(); double sum[4] = {}; int n = 0;
    for (int o = 0; o < OCTAVES; o++) for (int i = 0, per = o < LONG_OCTAVES ? PER_LONG : PER_SHORT; i < per; i++, n++) {
      One r; r.octave = o; r.k = TAU / LONGEST * std::exp2(o + (i + 0.5) / per); r.step = TAU * std::log(2.0) / per; r.frequency = std::sqrt(g * r.k + TENSION * r.k * r.k * r.k) / TAU;
      const double turn = TAU * std::fmod(n * GOLDEN + chance(f.seed), 1.0); r.way = f.ex * std::cos(turn) + f.ey * std::sin(turn); r.field = &f;
      r.start = r.k / TAU * dot(r.way, middle - f.centre * radius) + chance(f.seed + 1 + uint64_t(n));
      for (int q = 0; q < 4; q++) { r.energy[q] = r.step * spread(dot(r.way, toward[q]), r.frequency / peak[q]) * jonswap(r.frequency, peak[q]) * r.frequency; sum[q] += r.energy[q]; }
      set.push_back(r);
    }
    for (size_t i = from; i < set.size(); i++) for (int q = 0; q < 4; q++) set[i].energy[q] *= tall[q] * tall[q] / 16 / std::max(sum[q], 1e-30);
  }
  std::stable_sort(set.begin(), set.end(), [](const One& a, const One& b) { return a.octave < b.octave; });
  double slope[OCTAVES][4] = {}; first[0] = 0; size_t from = 0;
  for (int o = 0; o < OCTAVES; o++) {
    size_t to = from; while (to < set.size() && set[to].octave == o) to++;
    double kept[4] = {}, all[4] = {}; const bool big = o < LONG_OCTAVES; const double count = double(big ? PER_LONG : PER_SHORT);
    auto worth = [&](const One& w, int q) { return w.energy[q] * (big ? 1 : w.k * w.k); };  // long waves keep their height, short ones their slope
    for (size_t i = from; i < to; i++) for (int q = 0; q < 4; q++) {
      // Short waves follow the wind of the moment, not the swell. Their steepness fits the sun glitter counts of Cox and Munk 1954, and none is longer than this wind can raise. No wave is steeper than breaking allows.
      One& w = set[i]; const double ratio = w.frequency / peak[q], area = w.step / (w.k * w.k), fresh = std::clamp((ratio - 1.5) / 2, 0.0, 1.0) * (0.0011 + 0.00062 * speed[q]) * std::exp(-w.k * w.k / 250'000 - 1.25 * std::pow(0.74 * g / (speed[q] * speed[q] * w.k), 2)) * area * spread(dot(w.way, toward[q]), ratio);
      w.energy[q] = std::max(std::min(w.energy[q], 0.012 * area), fresh) * w.field->share[q] * w.field->share[q]; slope[o][q] += w.energy[q] * w.k * w.k; all[q] += worth(w, q);
    }
    auto weak = [&](const One& w) { for (int q = 0; q < 4; q++) if (w.energy[q] * w.k * w.k > std::max(0.25 * slope[o][q] / count, 1e-6)) return false; return true; };  // left out; the others take over its energy
    for (size_t i = from; i < to; i++) if (!weak(set[i])) for (int q = 0; q < 4; q++) kept[q] += worth(set[i], q);
    for (size_t i = from; i < to; i++) if (const One& w = set[i]; !weak(w)) {
      double a[4]; for (int q = 0; q < 4; q++) a[q] = std::sqrt(2 * w.energy[q] * all[q] / std::max(kept[q], 1e-30));
      const double x = dot(w.way, ex), y = dot(w.way, ey); waves.push_back({float(w.k / TAU * x), float(w.k / TAU * y), float(x), float(y), float(w.k), blend(a), w.frequency, w.start});
    }
    first[o + 1] = int(waves.size()); from = to;
  }
  for (int o = 0; o < OCTAVES; o++) slopes[o] = blend(slope[o]);

  // The same sea at the shore: only its periods matter there, because the bottom turns every wave toward the beach. A small tilt along the shore remains.
  for (const Field& f : fields) {
    double e[SHORE][4], sum[4] = {}, hz[SHORE];
    for (int i = 0; i < SHORE; i++) { hz[i] = 0.045 * std::pow(8.0, (i + std::fmod(i * GOLDEN, 1.0)) / SHORE); for (int q = 0; q < 4; q++) sum[q] += e[i][q] = jonswap(hz[i], peak[q]) * hz[i]; }
    for (int i = 0; i < SHORE; i++) {
      double a[4], most = 0; for (int q = 0; q < 4; q++) a[q] = std::sqrt(e[i][q] / std::max(sum[q], 1e-30) / 8) * f.share[q], most = std::max(most, a[q]);
      if (most < 0.01) continue;
      const double turn = TAU * std::fmod(i * GOLDEN + chance(f.seed + 999), 1.0), k = 0.2 * TAU * hz[i] * hz[i] / g; const V3 way = f.ex * (k * std::cos(turn)) + f.ey * (k * std::sin(turn));  // turns per m
      shore.push_back({float(dot(way, ex)), float(dot(way, ey)), 0, 0, 0, blend(a), hz[i], dot(way, middle - f.centre * radius) + chance(f.seed + 1000 + uint64_t(i))});
    }
  }
}

inline Moment Sea::at(double time, float pixel) const {
  Moment n{pixel, {}, {}}; auto now = [&](const Wave& w, double way) { double t = w.start + way * w.frequency * time; return float(t - std::floor(t)); };
  for (const Wave& w : waves) n.phase.push_back(now(w, -1));
  for (const Wave& w : shore) n.shore.push_back(now(w, 1));
  return n;
}

inline void Sea::look(const Moment& now, const Spot& s, Look& out) const {
  using namespace detail;
  const F zero = f(0), one = f(1), uv = s.u * s.v, tall = height.at(s.u, s.v, uv), seconds = period.at(s.u, s.v, uv), breeze = wind.at(s.u, s.v, uv);
  const F h = hi(s.depth, f(0.02f)), long_wave = seconds * seconds * (gravity / float(TAU)), here = s.wave_height / hi(tall, f(0.01f)), wet = step(s.depth, 0, 0.3f);
  const F near = 1 - step(h / long_wave, 0.04f, 0.14f), open = root(1 - near);  // near the shore the second set takes over, with the same energy

  // The open sea: a sum of waves, longest first. c and s of each phase give height, push, slope and bending.
  F high = zero, px = zero, py = zero, sx = zero, sy = zero, bxx = zero, bxy = zero, byy = zero, fine = zero, bend = zero, bend_all = zero, lace = zero, lace_all = zero;
  for (int o = 0; o < OCTAVES; o++) {
    const float size = float(LONGEST * std::exp2(-o - 0.5)), k = float(TAU) / size;
    const F big = step(f(size) / long_wave, 0.03f, 0.12f), shallow = clamp(h * k, 0, 1), share = mix(one, here * open, big) * shallow * wet;  // short waves do not know about the headland
    const F seen = clamp(size / s.pixel * 0.5f - 1, 0, 1), steep = slopes[o].at(s.u, s.v, uv) * share * share, now_seen = share * seen;
    fine += steep * (1 - seen * seen);
    if (size < 2 * now.pixel || first[o] == first[o + 1]) continue;
    const F at_x = s.x + px, at_y = s.y + py; F c1 = zero, x1 = zero, y1 = zero, x2 = zero, y2 = zero, xx = zero, xy = zero, yy = zero;
    for (int i = first[o]; i < first[o + 1]; i++) {
      const Wave& w = waves[i]; F c, n; turn(mad(at_x, f(w.kx), mad(at_y, f(w.ky), f(now.phase[i]))), c, n);
      const F a = w.a.at(s.u, s.v, uv); c *= a; n *= a; const F nx = n * w.ux, ny = n * w.uy, cx = c * (w.k * w.ux), cy = c * (w.k * w.uy);
      c1 += c; x1 += nx; y1 += ny; x2 = mad(nx, f(w.k), x2); y2 = mad(ny, f(w.k), y2); xx = mad(cx, f(w.ux), xx); xy = mad(cx, f(w.uy), xy); yy = mad(cy, f(w.uy), yy);
    }
    high = mad(c1 - (x1 * x2 + y1 * y2) * now_seen, now_seen, high); px = mad(x1, now_seen, px); py = mad(y1, now_seen, py); sx = mad(x2, now_seen, sx); sy = mad(y2, now_seen, sy);
    bxx = mad(xx, now_seen, bxx); bxy = mad(xy, now_seen, bxy); byy = mad(yy, now_seen, byy);
    if (size > 4 && size < 200) bend = mad(xx + yy, now_seen, bend), bend_all += steep * seen * seen;  // waves that can carry a white cap
    if (size > 0.15f && size < 4) lace = mad(xx + yy, now_seen, lace), lace_all += steep * seen * seen;   // waves that tear foam
  }
  // Water moves in circles, so crests are sharper than troughs (Gerstner; equal to Stokes to second order), and short waves ride on the long ones.
  const F mxx = 1 - bxx, myy = 1 - byy, det = hi(mxx * myy - bxy * bxy, f(0.35f));
  F tilt_x = -(myy * sx + bxy * sy) / det, tilt_y = -(mxx * sy + bxy * sx) / det;
  // White caps cover 3.84e-6 × wind^3.41 of the sea (Monahan and O'Muircheartaigh 1980): the sharpest crests get them. Those too small to see are an average.
  const F caps = clamp(3.84e-6f * exp2(3.41f * log2(breeze + 0.1f)), 1e-7f, 0.5f) * wet, limit = root(-2 * 0.693147f * log2(caps + 1e-9f)) - 0.7f, seen_caps = step(bend_all, 0, 0.004f);
  const F sharp = bend / root(bend_all + 1e-9f) - limit, web = lace / root(lace_all + 1e-9f);  // in standard deviations
  out.foam = mix(caps, step(sharp, -0.6f, 0.2f) * step(web + 1.5f * sharp, -0.6f, 0.8f), seen_caps);
  out.depth = hi(s.depth, zero);

  // The shore: crests lie where the time to the beach is equal, stand up, lean forward and break.
  const F swell = s.wave_height * root(near);
  bool any = false; for (int i = 0; i < LANES; i++) any |= swell[i] > 0.01f;
  if (any) {
    F c = zero, n = zero; const F left = hi(s.shore_time, zero);
    for (size_t i = 0; i < shore.size(); i++) {
      const Wave& w = shore[i]; F wc, wn; turn(mad(left, f(float(w.frequency)), mad(s.x, f(w.kx), mad(s.y, f(w.ky), f(now.shore[i])))), wc, wn);
      const F a = w.a.at(s.u, s.v, uv); c = mad(a, wc, c); n = mad(a, wn, n);
    }
    const F size = root(c * c + n * n) + 1e-6f, most = 0.39f * (h + 0.05f), over = size * swell / most, tall_now = size * swell / root(root(1 + over * over * over * over)); c /= size; n /= size;
    // A wave that is peaked (lean 0) or a saw tooth (lean 1): Abreu and others 2010.
    const F lean = step(over, 0.5f, 1.3f) * 0.95f, up = root(1 - lean * lean), r = clamp(tall_now / h * 1.9f, 0, 0.75f), rr = root(1 - r * r), top = c - r * up / (1 + rr), low = 1 - r * (c * up - n * lean);
    const F rise = rr * top / low, steep = rr * (-n * low - top * r * (c * lean + n * up)) / (low * low), hz = 1.1f / seconds;
    const F per_m = root(s.shore_time_x * s.shore_time_x + s.shore_time_y * s.shore_time_y) * hz, seen = clamp(0.5f / (per_m * s.pixel + 1e-6f) - 1, 0, 1) * wet, k = float(TAU) * hz * tall_now;
    high += tall_now * rise * seen; tilt_x += k * steep * s.shore_time_x * seen; tilt_y += k * steep * s.shore_time_y * seen;
    fine += (k * per_m / hz) * (k * per_m / hz) * 0.5f * (1 - seen * seen) * wet;
    const F after = angle(c, n), since = after < 0 ? after + 1 : after, breaking = step(over + 1.2f * step(s.wave_height / h, 0.35f, 0.65f), 0.75f, 1.25f), front = step(after, -0.09f, -0.03f) * (after < 0.05f ? one : zero);
    const F old = exp(since * seconds * -0.3f), torn = step(old * 1.1f + 0.22f * web * step(lace_all, 0, 0.001f), 0.45f, 0.75f);
    out.foam = hi(out.foam, breaking * mix(f(0.35f), hi(front, torn), seen));
    // Wash on the beach: each wave throws a sheet of water up that falls back under gravity. Height from Stockdon and others 2006.
    const F throw_up = root(size * 2 * s.wave_height * long_wave) * hi(s.beach, f(0.02f)), edge = (0.35f + 0.75f * 4 * since * (1 - since)) * throw_up, sheet = edge + s.depth, wash = (sheet > 0 ? sheet : zero) * 0.5f;
    const F on_beach = 1 - step(s.depth, 0, 0.3f); out.depth = hi(out.depth, wash * on_beach);
    high = mix(high, wash - s.depth, on_beach);
    const F lip = wash > 0 ? 1 - step(wash, 0.01f, 0.05f) : zero; out.foam = hi(out.foam, on_beach * (wash > 0 ? hi(lip, torn * 0.8f) : zero));
  }
  out.height = high; out.slope_x = tilt_x; out.slope_y = tilt_y; out.slope_variance = fine;

  // What is in the water. Water itself: Pope and Fry 1997, Morel 1974. Algae and the yellow matter that comes with them: Morel 1988. Mud: Babin and others 2003.
  const F green = s.plankton > 0.01f ? s.plankton : f(0.01f), algae = exp2(0.65f * log2(green)), bits = 0.0045f * algae, yellow = 0.2f * (0.0047f + 0.06f * algae), mud = s.sediment;
  out.absorb_red = 0.27f + 0.009f * algae + yellow * 0.09f + 0.012f * mud; out.absorb_green = 0.057f + 0.008f * algae + yellow * 0.21f + 0.020f * mud; out.absorb_blue = 0.0105f + 0.036f * algae + yellow * 0.70f + 0.040f * mud;
  out.scatter_red = 0.0006f + bits * 0.9f + 0.009f * mud; out.scatter_green = 0.0010f + bits + 0.009f * mud; out.scatter_blue = 0.0020f + bits * 1.18f + 0.009f * mud;
}

// Share of light sent back up through the surface, by the water and by the ground below it. `ground` is the wet ground's own colour.
inline Colour below(const Look& w, Colour ground) {
  using namespace detail;
  auto one = [&](F a, F b, F g) { const F left = exp(-2.3f * (a + b) * w.depth); return 0.54f * (0.33f * b / (a + b) * (1 - left)) + mix(f(0.54f), f(1), left) * g * left; };
  return {one(w.absorb_red, w.scatter_red, ground.red), one(w.absorb_green, w.scatter_green, ground.green), one(w.absorb_blue, w.scatter_blue, ground.blue)};
}
// Share of light mirrored by a rough sea seen at an angle whose cosine is `cosine` (Bruneton and others 2010). A smooth mirror would shine far too much near the horizon.
inline F mirrored(F cosine, F slope_variance) {
  using namespace detail;
  const F rough = root(slope_variance * 0.5f), c = clamp(cosine, 0, 0.9999f);
  return 0.02f + 0.98f * exp2(5 * exp(-2.69f * rough) * log2(1 - c)) / (1 + 22.7f * rough * root(rough));
}
inline constexpr float FOAM[3] = {0.55f, 0.55f, 0.54f};  // share of light fresh foam sends back
}  // namespace cw::water
