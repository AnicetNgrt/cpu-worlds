// The scattered light in a world's air, as the game reads it (game/scene/render/irradiance-data.hpp and GLACIA_LIGHT, GLACIA_REFLECTION in game/core/src/haze.rt).
// air-light <world>            for pelagos, vesper and glacia: the four parts of the light and the three of the ground's return, packed
// air-light <world> <file>     also how far they are from the numbers in <file>, for a check of this program
// The air follows from the facts in worlds.def: its pressure, warmth, gas and gravity say how much of it stands over a square metre and how fast it thins upwards.
// A beam is scattered by the molecules (Rayleigh) and once more, order after order, in a round shell of air. Lengths in 1000 km.
#include <omp.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "../world/facts.hpp"
namespace {
using C = std::array<double, 3>;
constexpr int NX = 49, NY = 25;
struct Air { double radius, cap, high, low; C ray, dust, ozone, sent; double ahead; };  // high, low: metres over which gas and dust thin to 1/e; sent: share of the light it meets that dust sends on; ahead: mean cosine of the angle by which it turns it
double sun_of(int i) { const double x = i / 48.0; if (x >= 0.375) { const double b = (x - 0.375) * 1.78 / 0.625 + 0.11; return (b * b - 0.0121) / 3.56; } const double a = (0.375 - x) * 1.62 / 0.375 + 0.19; return -(a * a - 0.0361) / 12.96; }
double slot(double s) { return 48 * std::clamp(s >= 0 ? 0.375 + 0.625 / 1.78 * (std::sqrt(0.0121 + 3.56 * s) - 0.11) : 0.375 - 0.375 / 1.62 * (std::sqrt(0.0361 - 12.96 * s) - 0.19), 0.0, 1.0); }
struct Table { std::vector<C> v = std::vector<C>(NX * NY); };
C mix(const Table& t, double h, double s, double cap) {
  const double x = slot(s), y = 24 * std::sqrt(std::clamp(h / cap, 0.0, 1.0)); const int i = std::min(int(x), NX - 2), j = std::min(int(y), NY - 2); const double u = x - i, w = y - j; C out;
  for (int c = 0; c < 3; c++) out[c] = (t.v[j * NX + i][c] * (1 - u) + t.v[j * NX + i + 1][c] * u) * (1 - w) + (t.v[(j + 1) * NX + i][c] * (1 - u) + t.v[(j + 1) * NX + i + 1][c] * u) * w;
  return out;
}
struct Solver {
  Air a; static constexpr int SX = 1200, SY = 80; std::vector<C> beam = std::vector<C>((SX + 1) * (SY + 1));  // what is left of the sun: by the sine of its height, denser at the horizon, and by height
  double gas(double h) const { return std::exp(-h / a.high); }
  double dust(double h) const { return a.low > 0 ? std::exp(-h / a.low) : 0; }
  static double ozone(double h) { return std::max(0.0, 1 - std::abs(h - 0.025) / 0.015); }
  C lost(double h) const { C e; for (int c = 0; c < 3; c++) e[c] = a.ray[c] * gas(h) + a.dust[c] * dust(h) + a.ozone[c] * ozone(h); return e; }
  // Way from height h along a line that rises with cosine m, to the ground or out of the air.
  double end(double h, double m, bool& ground) const {
    const double r = a.radius + h, k = r * m, low = k * k - (r * r - a.radius * a.radius); ground = m < 0 && low >= 0; if (ground) return -k - std::sqrt(low);
    const double top = a.radius + a.cap; return -k + std::sqrt(std::max(0.0, k * k + top * top - r * r));
  }
  double height(double h, double m, double s) const { const double r = a.radius + h; return std::max(0.0, std::sqrt(r * r + 2 * r * m * s + s * s) - a.radius); }
  // Places along a line, dense where it runs deepest.
  template <class Do> void walk(double h, double m, double far, int n, Do f) const {
    const double deep = std::clamp(-(a.radius + h) * m, 0.0, far), one = deep, two = far - deep; const int k = one > 0 ? std::max(2, int(n * std::sqrt(one) / (std::sqrt(one) + std::sqrt(two)))) : 0;
    for (int i = 0; i < n; i++) { double p, q; if (i < k) { p = 1 - double(i) / k, q = 1 - double(i + 1) / k; f(one - one * (p * p + q * q) / 2, one * (p * p - q * q)); } else { p = double(i - k) / (n - k), q = double(i + 1 - k) / (n - k); f(deep + two * (p * p + q * q) / 2, two * (q * q - p * p)); } }
  }
  static double wide(double t) { return t * std::abs(t); }
  explicit Solver(const Air& air) : a(air) {
#pragma omp parallel for schedule(dynamic)
    for (int j = 0; j <= SY; j++) for (int i = 0; i <= SX; i++) {
      const double h = a.cap * std::pow(double(j) / SY, 2), dip = -std::sqrt(std::max(0.0, 1 - std::pow(a.radius / (a.radius + h), 2))); C sum{}; constexpr int DISC = 9;
      for (int d = 0; d < DISC; d++) {
        const double x = (d + 0.5) / DISC * 2 - 1, m = std::clamp(dip + wide(2.0 * i / SX - 1) * (1 - dip) + 0.0055 * x, -1.0, 1.0); bool ground; const double far = end(h, m, ground); if (ground) continue;
        C t{}; walk(h, m, far, 96, [&](double s, double ds) { const C e = lost(height(h, m, s)); for (int c = 0; c < 3; c++) t[c] += e[c] * ds; });
        for (int c = 0; c < 3; c++) sum[c] += std::exp(-t[c]) * std::sqrt(1 - x * x) ;
      }
      double all = 0; for (int d = 0; d < DISC; d++) { const double x = (d + 0.5) / DISC * 2 - 1; all += std::sqrt(1 - x * x); }
      for (double& c : sum) c /= all;
      beam[j * (SX + 1) + i] = sum;
    }
  }
  C sun(double h, double m) const {
    const double dip = -std::sqrt(std::max(0.0, 1 - std::pow(a.radius / (a.radius + h), 2))), q = (m - dip) / (1 - dip); if (q < -0.3) return {};
    const double x = SX / 2.0 * (1 + (q < 0 ? -std::sqrt(-q) : std::sqrt(q))), y = SY * std::sqrt(std::clamp(h / a.cap, 0.0, 1.0)); const int i = std::clamp(int(x), 0, SX - 1), j = std::min(int(y), SY - 1); const double u = std::clamp(x - i, 0.0, 1.0), v = y - j; C out;
    for (int c = 0; c < 3; c++) out[c] = (beam[j * (SX + 1) + i][c] * (1 - u) + beam[j * (SX + 1) + i + 1][c] * u) * (1 - v) + (beam[(j + 1) * (SX + 1) + i][c] * (1 - u) + beam[(j + 1) * (SX + 1) + i + 1][c] * u) * v;
    return out;
  }
  // All light that arrives at height h where the sun stands at s, if every bit of air sends on source(height, sun there, cosine to the sun). Mean over all ways, on a face turned up, on one turned down, and, a quarter of it, sideways towards the sun.
  template <class Source, class Ground> std::array<C, 4> gather(double h, double s, Source source, Ground ground) const {
    std::array<C, 4> out{}; const double dip = -std::sqrt(std::max(0.0, 1 - std::pow(a.radius / (a.radius + h), 2))), side = std::sqrt(std::max(0.0, 1 - s * s)); constexpr int UP = 28, ROUND = 16, STEPS = 40;
    for (int half = 0; half < 2; half++) for (int i = 0; i < UP; i++) {
      const double p = double(i) / UP, q = double(i + 1) / UP, room = half ? 1 + dip : 1 - dip, m = dip + (half ? -1 : 1) * room * (p * p + p * q + q * q) / 3 * 1.0, dm = room * (q * q - p * p) * 0.5 * 2; const double sine = std::sqrt(std::max(0.0, 1 - m * m));
      bool hits; const double far = end(h, m, hits);
      for (int k = 0; k < ROUND; k++) {
        const double turn = (k + 0.5) / ROUND * M_PI, c = m * s + sine * side * std::cos(turn); C through{0, 0, 0}, light{};
        walk(h, m, far, STEPS, [&](double t, double ds) {
          const double z = height(h, m, t), up = std::clamp(((a.radius + h) * s + t * c) / (a.radius + z), -1.0, 1.0); const C e = lost(z), from = source(z, up, c);
          for (int b = 0; b < 3; b++) { const double x = e[b] * ds; light[b] += std::exp(-through[b]) * from[b] * ds * (x > 1e-6 ? (1 - std::exp(-x)) / x : 1); through[b] += x; }
        });
        if (hits) { const double g = ground(); for (int b = 0; b < 3; b++) light[b] += g * std::exp(-through[b]); }
        const double w = dm / ROUND;  // of a half turn; both halves are alike. The mean is over 4 pi, faces take 1/pi of the light times 2 pi
        for (int b = 0; b < 3; b++) { out[0][b] += light[b] * w / 2; (m > 0 ? out[1] : out[2])[b] += light[b] * w * 2 * std::abs(m); out[3][b] += light[b] * w / 2 * sine * std::cos(turn); }
      }
    }
    return out;
  }
  static double molecules(double c) { return 0.75 * (1 + c * c); }
  double crystals(double c) const { const double x = 1 + a.ahead * a.ahead - 2 * a.ahead * c; return (1 - a.ahead * a.ahead) / (x * std::sqrt(x)); }
  C sends(double z) const { C e; for (int b = 0; b < 3; b++) e[b] = a.ray[b] * gas(z) + a.sent[b] * a.dust[b] * dust(z); return e; }
  void solve(std::vector<uint32_t>& light, std::vector<uint32_t>& back) const {
    Table all, last; std::array<Table, 4> sum; const auto dark = [] { return 0.0; };
    for (int order = 0; order < 14; order++) {
      Table next;
#pragma omp parallel for collapse(2) schedule(dynamic)
      for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++) {
        const double h = a.cap * std::pow(j / 24.0, 2), s = sun_of(i);
        const auto got = order ? gather(h, s, [&](double z, double up, double) { C e = sends(z); const C m = mix(last, z, up, a.cap); for (int b = 0; b < 3; b++) e[b] *= m[b]; return e; }, dark)
                               : gather(h, s, [&](double z, double up, double c) { const C t = sun(z, up); C e; for (int b = 0; b < 3; b++) e[b] = 0.25 * t[b] * (a.ray[b] * gas(z) * molecules(c) + a.sent[b] * a.dust[b] * dust(z) * crystals(c)); return e; }, dark);
        next.v[j * NX + i] = got[0]; for (int k = 0; k < 4; k++) for (int b = 0; b < 3; b++) sum[k].v[j * NX + i][b] += got[k][b];
      }
      last = next;
    }
    for (int k = 0; k < 4; k++) for (const C& v : sum[k].v) { uint32_t w = 0; for (int b = 0; b < 3; b++) w |= uint32_t(std::clamp(std::lround(k == 3 ? 512 + 8192 * v[b] : 1023 * std::sqrt(2 * std::max(0.0, v[b]))), 0l, 1023l)) << 10 * b; light.push_back(w); }
    // An evenly bright ground, seen through the air and thrown back by it.
    std::array<std::array<C, NY>, 3> part{}; std::array<C, NY> was{};
    for (int order = 0; order < 14; order++) {
      std::array<C, NY> next{};
#pragma omp parallel for schedule(dynamic)
      for (int j = 0; j < NY; j++) {
        const auto got = gather(a.cap * std::pow(j / 24.0, 2), 0, [&](double z, double, double) { C e = sends(z); if (!order) return C{}; const double y = 24 * std::sqrt(std::clamp(z / a.cap, 0.0, 1.0)); const int q = std::min(int(y), NY - 2); for (int b = 0; b < 3; b++) e[b] *= was[q][b] + (was[q + 1][b] - was[q][b]) * (y - q); return e; }, [&] { return order ? 0.0 : 1.0; });
        next[j] = got[0]; for (int k = 0; k < 3; k++) for (int b = 0; b < 3; b++) part[k][j][b] += got[k][b];
      }
      was = next;
    }
    for (int k = 0; k < 3; k++) for (const C& v : part[k]) { uint32_t w = 0; for (int b = 0; b < 3; b++) w |= uint32_t(std::clamp(std::lround(1023 * std::sqrt(std::max(0.0, v[b]))), 0l, 1023l)) << 10 * b; back.push_back(w); }
  }
};
}  // namespace
int main(int argc, char** argv) {
  if (argc < 2) return fprintf(stderr, "usage: air-light <world> [irradiance-data.hpp]\n"), 2;
  // Where the game's tables of a world begin and end: the ground it measures from and the top of its air, 1000 km.
  struct Known { const char* name; cw::Planet world; const char* part; double radius, cap; };
  static constexpr Known KNOWN[] = {{"pelagos", cw::PELAGOS, "p0", 10.00779, 0.13521}, {"vesper", cw::VESPER, "p3", 14.00772, 0.13528}, {"glacia", cw::GLACIA, "p4", 11.00741, 0.13559}};
  const Known* known = nullptr; for (const Known& k : KNOWN) if (!strcmp(k.name, argv[1])) known = &k;
  if (!known) return fprintf(stderr, "no air is stored for %s\n", argv[1]), 2;
  const cw::Facts& f = cw::facts(known->world); const std::string part = known->part;
  // Molecules in a cubic metre at the ground, against the air for which these three numbers hold (Bucholtz 1995: 1013 hPa, 15 C).
  const double much = f.scatters * f.pressure / (1.380649e-23 * f.warmth) / 2.5469e25; constexpr double RAY[] = {5.802, 13.558, 33.1};
  Air air{known->radius, known->cap, f.gas * f.warmth / f.gravity * 1e-6, f.dust.height * 1e-6, {}, {}, {}, f.dust.sends, f.dust.ahead};
  for (int c = 0; c < 3; c++) air.ray[c] = RAY[c] * much, air.dust[c] = air.low > 0 ? f.dust.depth[c] / air.low : 0, air.ozone[c] = f.ozone[c] / 0.015;
  printf("// thins to 1/e over %.5f; ray {%.4f,%.4f,%.4f}\n", air.high, air.ray[0], air.ray[1], air.ray[2]);
  fprintf(stderr, "the air thins to 1/e over %.2f km and takes %.4f %.4f %.4f of the light straight down\n", air.high * 1e3, 1 - std::exp(-air.ray[0] * air.high), 1 - std::exp(-air.ray[1] * air.high), 1 - std::exp(-air.ray[2] * air.high));
  std::vector<uint32_t> light, back; Solver(air).solve(light, back);
  auto print = [&](const char* what, const std::vector<uint32_t>& v) { printf("alignas(64) inline constexpr unsigned %s[]={", what); for (size_t k = 0; k < v.size(); k++) printf("%s%uu%s", k % 12 ? "" : "\n    ", v[k], k + 1 < v.size() ? "," : "\n};\n"); };
  print("light", light); print("reflection", back);
  if (argc > 2) {
    std::ifstream in(argv[2]); std::string text((std::istreambuf_iterator<char>(in)), {}); size_t at = text.find("namespace " + part);
    for (const auto* v : {&light, &back}) {
      at = text.find("[]={", at) + 4; double worst[4] = {}, mean[4] = {}, size[4] = {}; const size_t plane = v == &light ? NX * NY : NY; const char* c = text.c_str() + at;
      for (size_t k = 0; k < v->size(); k++) { char* next; const uint32_t old = uint32_t(strtoul(c, &next, 10)); c = next + 2; while (*c && !isdigit(*c) && *c != '}') c++; for (int b = 0; b < 3; b++) { const double p = ((*v)[k] >> 10 * b) & 1023, q = (old >> 10 * b) & 1023; const size_t z = k / plane; mean[z] += std::abs(p - q); size[z] += v == &light && z == 3 ? std::abs(q - 512) : q; worst[z] = std::max(worst[z], std::abs(p - q)); } }
      for (size_t z = 0; z < v->size() / plane; z++) fprintf(stderr, "%s %zu: mean step %.1f of 1023, farthest %.0f, the mean itself %.1f\n", v == &light ? "light" : "reflection", z, mean[z] / double(plane * 3), worst[z], size[z] / double(plane * 3));
    }
  }
}
