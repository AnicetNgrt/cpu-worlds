// Laws of impacts on Cinder and the list of all its impacts, made on demand for any place and size. Rules: rules/cinder.md.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "../world/facts.hpp"
namespace cw {
class World;
// Time is counted as u: craters over 1 km made per km2 since then.
inline double impacts_since(double gyr) { return 5.44e-14 * (std::exp(6.93 * gyr) - 1) + 8.38e-4 * gyr; }
inline double age_of(double u) {  // thousand million years
  double lo = 0, hi = 5; for (int i = 0; i < 50; i++) { double m = (lo + hi) / 2; (impacts_since(m) < u ? lo : hi) = m; }
  return lo;
}

inline float years_of(float since) {  // log2 of years, from log2 of u; a table, because every cell asks
  static const std::vector<float> table = [] { std::vector<float> t(513); for (int i = 0; i < 513; i++) t[i] = float(std::log2(std::max(1.0, 1e9 * age_of(std::exp2(i / 16.0 - 32))))); return t; }();
  float x = std::clamp((since + 32) * 16, 0.f, 511.f); int i = int(x); return table[i] + (table[i + 1] - table[i]) * (x - i);
}

// Where on which face (a, b: tangents across the face), width in m, when, wear so far (s), depth against a normal fresh crater.
struct Impact { int face; double a, b, ta, tb; float d, u, worn, depth; uint64_t id; V3 at() const { return unit(FACE_N[face] + FACE_U[face] * ta + FACE_V[face] * tb); } };

class ImpactLaws {
 public:
  static constexpr int FIRST = -4, LAST = 20;  // sizes from 2^-4 m to 2^21 m in steps of a factor of two
  static constexpr double MOON_G = 1.62, CRUST = 0.24, GONE = 0.72;
  static constexpr int REACH = 4, STEPS = 64, WIDTH = REACH * STEPS + 2, ROWS = 24;  // a crater ends at 4 radii
  using Profile = std::array<float, WIDTH>;  // height / radius at r = i / 64 radii
  static const ImpactLaws& get() { static const ImpactLaws laws; return laws; }

  static double lunar_size(double d) { static const double heavy = facts(CINDER).gravity / MOON_G; return d / 1000 * heavy; }  // km
  double made(double d) const {  // craters wider than d metres, per m2 and u
    double x = std::log10(d / 1000 / WIDER), q = std::clamp(x, -2.0, LIMIT), v = 0; for (int i = 11; i > 0; i--) v = (v + A[i]) * q;
    return std::pow(10.0, v + slope(q) * (x - q)) * 1e-6;
  }
  double wear(double d) const { return at(k, d); }           // m2 per u
  double life(double d) const { return std::min(CRUST, GONE * d * d / 4 / wear(d)); }  // u until it is gone

  // A crater dug through the dust into rock keeps its shape longer: the same wear, but less of it gets into the walls. All of it below 30 m, 0.4 from 200 m on (chosen, by the slopes of the Moon).
  static double hold(double d) { double x = std::clamp(std::log(d / 30) / std::log(200.0 / 30), 0.0, 1.0); return 1 - 0.6 * x * x * (3 - 2 * x); }

  // Every impact of size step `o` that can still be seen, inside bucket (x, y) of a face.
  int64_t buckets(int o) const { return std::max(int64_t(1), int64_t(RADIUS[CINDER] * 1.5707963267948966 / (8 * std::ldexp(1.0, o)))); }
  template <class F> void bucket(int o, int face, int64_t x, int64_t y, F&& give) const {
    const Size& z = sizes[o - FIRST]; const double n = double(buckets(o)), mean = z.count / (n * n);
    uint64_t h = mix(mix(mix(mix(0xC1DE5 + uint64_t(o + 64)) ^ uint64_t(face)) ^ uint64_t(x)) ^ uint64_t(y) * 0x9e3779b97f4a7c15ull);
    auto chance = [&] { h += 0x9e3779b97f4a7c15ull; return double(mix(h) >> 11) * 0x1p-53; };
    for (double t = -std::log(1 - chance()); t < mean; t -= std::log(1 - chance())) {  // a Poisson process
      double fa = chance(), fb = chance(), q = chance(), when = chance(), keep = chance(), speed = chance(); uint64_t id = mix(h);
      double wide = -std::log2(1 - q * z.share) / z.slope, k = z.wear * std::exp2(z.wear_slope * wide), d = z.d * std::exp2(wide), u = when * z.newest, worn = 4 * k * u / (d * d);
      if (worn > GONE) continue;
      worn *= hold(d);
      double a = 2 * (x + fa) / n - 1, b = 2 * (y + fb) / n - 1, ta = std::tan(a * 0.78539816339744830962), tb = std::tan(b * 0.78539816339744830962), l = 1 + ta * ta + tb * tb;
      if (keep * l * std::sqrt(l) > (1 + ta * ta) * (1 + tb * tb)) continue;  // cells of a face differ in area
      give(Impact{face, a, b, ta, tb, float(d), float(u), float(worn), d < 600 && speed < 0.5 ? 0.6f : 1.0f, id});  // thrown rock lands slowly and digs a shallower hole
    }
  }

  // A fresh crater, by width. Mass is kept: the blanket's steepness is solved from the hole.
  static Profile fresh(double d) {
    double de = lunar_size(d), deep = 2 * std::min(0.196, 1.044 * std::pow(de, -0.699)), rim = 2 * std::min(0.036, 0.236 * std::pow(de, -0.601));
    double flat = de < 10.9 ? 0.05 : std::min(0.75, 0.187 * std::pow(de, 0.249)), basin = std::min(1.0, 7000 / (deep * d / 2)); deep = (deep - rim) * basin + rim;
    Profile p{}; double hole = 0;
    for (int i = 0; i <= STEPS; i++) {
      double r = double(i) / STEPS, t = std::clamp((r - flat) / (1 - flat), 0.0, 1.0); double bend = de < 10.9 ? 1.6 : 1.3;  // walls of 33 degrees, the angle at which broken rock rests
      p[i] = float(rim - deep + deep * std::pow(t, bend));
    }
    for (int i = 0; i <= STEPS; i++) hole += p[i] * i * (i == STEPS ? 0.5 : 1);
    auto outside = [&](double steep) { double sum = 0; for (int i = STEPS; i < WIDTH; i++) { double r = double(i) / STEPS; sum += rim * blanket(r, steep) * i * (i == STEPS ? 0.5 : 1); } return sum; };
    double lo = 0.5, hi = 12; for (int i = 0; i < 40; i++) { double m = (lo + hi) / 2; (outside(m) > -hole ? lo : hi) = m; }
    for (int i = STEPS; i < WIDTH; i++) p[i] = float(rim * blanket(double(i) / STEPS, lo));
    return p;
  }
  static double blanket(double r, double steep) { double e = std::clamp((REACH - r) / 2, 0.0, 1.0); return std::pow(r, -steep) * e * e * (3 - 2 * e); }

  // Small bowls after wear s = k u / R2; s also holds the averaging over a cell. Falling blocks round even a new rim, over 5% of its radius.
  struct Worn { const float *a, *b; float f; };  // two rows of the table and the share of the second
  Worn worn(double s) const {
    double x = std::clamp((std::log2(s + 1.2e-3) - S0) * 2, 0.0, ROWS - 1.001); int i = int(x); return {bowl[i].data(), bowl[i + 1].data(), float(x - i)};
  }

 private:
  static constexpr double WIDER = 1.048, LIMIT = 2.477121254719662, S0 = -10;
  static constexpr double A[12] = {0, -3.557528, 0.781027, 1.021521, -0.156012, -0.444058, 0.019977, 0.086850, -0.005874, -0.006809, 8.25e-4, 5.54e-5};
  struct Size { double d, count, share, slope, wear, wear_slope, newest; };  // one step of sizes: impacts on a whole face, how sizes and wear change inside it
  std::vector<Size> sizes;
  static constexpr int FINE = 8, SIZES = (LAST + 6 - FIRST) * FINE;
  std::array<double, SIZES> k; std::vector<Profile> bowl;
  static double slope(double x) { double v = 0; for (int i = 11; i > 0; i--) v = v * x + i * A[i]; return v; }
  static double at(const std::array<double, SIZES>& t, double d) {
    double x = std::clamp((std::log2(d) - FIRST + 4) * FINE, 0.0, SIZES - 1.001); int i = int(x); return t[i] * std::pow(t[i + 1] / t[i], x - i);
  }
  ImpactLaws() : bowl(ROWS) {
    double sum = 0, below = made(1e-4);
    for (double x = std::log2(1e-4); auto& v : k) {  // k(D) = C * integral of D^4 dN
      double top = std::log2(std::ldexp(1.0, FIRST - 4)) + double(&v - k.data()) / FINE;
      while (x < top - 1e-9) { double e = std::min(top, x + 0.05), n = made(std::exp2(e)); sum += std::exp2(2 * (x + e)) * (below - n); below = n; x = e; }
      v = sum;
    }
    double c = 5.5e-6 * 3e9 / impacts_since(3) / at(k, 1000); for (double& v : k) v *= c;
    for (int o = FIRST; o <= LAST; o++) {
      double d = std::ldexp(1.0, o), some = made(d), more = made(2 * d), w = RADIUS[CINDER] * 1.5707963267948966, newest = life(2 * d);
      sizes.push_back({d, (some - more) * w * w * newest, 1 - more / some, std::log2(some / more), wear(d), std::log2(wear(2 * d) / wear(d)), newest});
    }
    // Wear of a bowl: diffusion on rings, in units of its radius.
    std::vector<double> h(WIDTH); Profile p = fresh(1000); std::copy(p.begin(), p.end(), h.begin()); double s = 0; const double dx = 1.0 / STEPS, dt = 0.2 * dx * dx;
    for (int row = 0; row < ROWS; row++) {
      double goal = std::exp2(S0 + row / 2.0);
      while (s < goal) {
        double step = std::min(dt, goal - s), in = 0;
        for (int i = 0; i < WIDTH; i++) { double out = i + 1 < WIDTH ? (h[i + 1] - h[i]) * (i + 0.5) : 0, was = in; in = out; h[i] += step / (dx * dx) * (out - was) / (i ? i : 0.125); }
        s += step;
      }
      for (int i = 0; i < WIDTH; i++) { double e = std::clamp((REACH - i * dx) / 1.5, 0.0, 1.0); bowl[row][i] = float(h[i] * e * e * (3 - 2 * e)); }
    }
  }
};

// The history of the moon: every impact too large for refinement, oldest first, with wear and lava between them.
struct Flood { double age, level; };  // thousand million years, metres above the planet's radius
struct ImpactRules { std::vector<Flood> floods; V3 faces; };  // faces: towards its planet, which stands still in its sky
void impacts(World&, const ImpactRules&);  // writes ground, impacts, dust_age, surface_age, rock, loose, grain, sorting, roundness
}  // namespace cw
