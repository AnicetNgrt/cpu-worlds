// Reads cause tiles as the game does (game/scene/render/land-world.hpp) and checks them.
// PERI_WORLD=folder [PERI_LAND=sheet] tiles_check [latitude longitude metres: a square of this width to stay inside]
// Rays against feet, slopes against differences, no step along lines at any width; and, where the sheet has the same land, tiles against squares.
#include <cmath>
#include <cstdio>
#include <random>
#include "core.h"
#include "terrain.hpp"
namespace peri { using namespace std; }
#include "frame.hpp"
#include "squares.hpp"
using namespace peri; namespace land = peri::landsheet; using cw::V3;
static float one(F a) { return _mm512_cvtss_f32(a.v); }
static double at(std::vector<double>& v, double q) { if (v.empty()) return 0; std::sort(v.begin(), v.end()); return v[size_t(q * double(v.size() - 1))]; }
int main(int argc, char** argv) {
  if (!land::world.on()) return fprintf(stderr, "usage: PERI_WORLD=folder [PERI_LAND=sheet] tiles_check [latitude longitude metres]\n"), 2;
  std::mt19937_64 dice(7); std::uniform_real_distribution<double> any(-1, 1); std::normal_distribution<double> ball; const double R = land::World::RADIUS;
  printf("%zu tiles, levels %d to %d\n", land::world.nodes.size(), land::world.coarsest, land::world.finest);
  const bool part = argc > 3; const auto s = part ? cw::live::square(atof(argv[1]), atof(argv[2]), 2, atof(argv[3])) : cw::live::square(0, 0, 2, 1);
  const auto place = [&](double* c) { if (part) s.point(any(dice) + .5, any(dice) + .5, c); else { V3 d = cw::unit({ball(dice), ball(dice), ball(dice)}); c[0] = d.x * R, c[1] = d.y * R, c[2] = d.z * R; } };
  std::vector<double> feet, lean, step[6]; size_t inside = 0, all = 0; constexpr int N = 20000;
  for (int k = 0; k < N; k++) {
    double c[3], in; place(c); const V3 n = cw::unit({c[0], c[1], c[2]}); land::Eye eye; eye.init(c[0], c[1], c[2]); all++; if (eye.inside < .999) continue; inside++;
    const V3 w = cw::unit(cross(n, cw::unit({any(dice), any(dice), any(dice)}))); const double far = std::exp2(any(dice) * 9 + 9); const V3 q = cw::unit(n * R + w * far) * R, d = q - n * R;  // 1 m to 260 km away
    const double foot = land::height(q.x, q.y, q.z, in); if (in > .999) {
      const V p{F(float(d.x)), F(float(d.y)), F(float(d.z))}; const auto here = eye.at(p, F(0.f)); V g(0.f); const double h = double(one(here.height<true>(g))) + double(float(eye.own)); feet.push_back(std::fabs(h - foot));
      const V3 e = cw::unit(cross(cw::unit(q), w)); const double t = .25 * here.cell().v[0]; double there[2]; for (int m = 0; m < 2; m++) { const V3 z = cw::unit(q + e * (m ? t : -t)) * R; double i; there[m] = land::height(z.x, z.y, z.z, i); }
      const double rise = (there[1] - there[0]) / (2 * t), told = one(g.x) * e.x + one(g.y) * e.y + one(g.z) * e.z; lean.push_back(std::fabs(rise - told));
    }
    // A line of 16 points through the place, each a thousandth of the ray's width from the next: nothing may jump.
    for (int m = 0; m < 6; m++) {
      const double wide = std::pow(10., m), gap = 1e-3 * std::max(wide, double(eye.at(V(0.f), F(float(wide))).cell().v[0])); alignas(64) float l[3][16]; for (int i = 0; i < 16; i++) { const V3 z = d + w * (gap * i); l[0][i] = float(z.x), l[1][i] = float(z.y), l[2][i] = float(z.z); }
      const auto here = eye.at(V(F(_mm512_load_ps(l[0])), F(_mm512_load_ps(l[1])), F(_mm512_load_ps(l[2]))), F(float(wide))); if (peri::any(here.inside < .999f)) continue;
      V g(0.f); const F h = here.height<true>(g); alignas(64) float z[16], sl[16]; _mm512_store_ps(z, h.v); _mm512_store_ps(sl, sqrtF(dot(g, g)).v); double most = 0; for (int i = 1; i < 16; i++) most = std::max(most, std::fabs(double(z[i]) - z[i - 1]) - 2 * gap * std::max(sl[i], sl[i - 1]) - far * 3e-7); step[m].push_back(most);
    }
  }
  printf("%zu of %zu places lie in the known land\n", inside, all);
  printf("ray against foot, 1 m to 260 km away: middle %.4f m, 99%% %.4f, most %.3f\n", at(feet, .5), at(feet, .99), at(feet, 1)); const bool good = at(feet, .99) < .05;
  printf("slope against the difference of heights: middle %.5f, 99%% %.5f, most %.3f\n", at(lean, .5), at(lean, .99), at(lean, 1));
  for (int m = 0; m < 6; m++) printf("steps, rays of %g m: 99%% %.4f m, 99.9%% %.4f, most %.3f\n", std::pow(10., m), at(step[m], .99), at(step[m], .999), at(step[m], 1));
  if (land::active.count) {
    printf("tiles against squares, mean difference and the squares' own spread:\n");
    for (float wide : {0.f, 60.f, 500.f, 4000.f}) for (int l : {1, 10, 20, 24, 40, 50, 61, 66, 96, 97, 98}) {
      double sum = 0, mean = 0, two = 0; int many = 0;
      for (int k = 0; k < 4000; k++) {
        double c[3]; place(c); land::Eye eye; eye.init(c[0], c[1], c[2]); auto a = eye.at(V(0.f), F(wide)); if (!a.count || eye.inside < .999) continue; a.leaves = 0; auto b = a; b.count = 0; const F left = eye.tiles(b, V(0.f), peri::Mask(0xffff)); if (one(left) > .001f) continue; b.first = F(0.f), b.below = F(1.f);
        if (!a.has(land::Layer(l)) || !b.has(land::Layer(l))) continue; V g(0.f); double x, y;
        if (l == 1) x = one(a.height<false>(g)), y = one(b.height<false>(g)); else if (l == 10) x = 0, y = _mm512_cvtsi512_si32(a.id(land::Layer(l)).kind) != _mm512_cvtsi512_si32(b.id(land::Layer(l)).kind); else x = one(a(land::Layer(l))), y = one(b(land::Layer(l)));
        if (l == 1) x += eye.own, y += eye.own; many++, sum += std::fabs(x - y), mean += x, two += x * x;
      }
      if (many) printf("%5.0f m, layer %3d: %9.4f of %9.4f\n", wide, l, sum / many, std::sqrt(std::max(0., two / many - mean / many * mean / many)));
    }
  }
  puts(good ? "good" : "NOT good"); return !good;
}
