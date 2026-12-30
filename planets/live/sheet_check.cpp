// Reads a sheet (PERI_LAND) as the game does and compares it with the plain layers it was made from: sheet_check <latitude> <longitude> <cells> <cell in m> <folder>, for the widest square
#include <cstdio>
#include <random>
#include "squares.hpp"
#include "core.h"
#include "terrain.hpp"
#include "land-sheet.hpp"
using namespace peri;
static std::vector<float> plain(const std::string& path) { std::vector<float> v; if (FILE* f = fopen(path.c_str(), "rb")) { fseek(f, 0, SEEK_END); v.resize(size_t(ftell(f)) / 4); rewind(f); if (fread(v.data(), 4, v.size(), f) != v.size()) v.clear(); fclose(f); } return v; }
int main(int argc, char** argv) {
  if (argc < 6 || !landsheet::on()) return fprintf(stderr, "usage: PERI_LAND=file sheet_check <latitude> <longitude> <cells> <cell in m> <folder>\n"), 2;
  const auto s = cw::live::square(atof(argv[1]), atof(argv[2]), atoi(argv[3]), atof(argv[4])); const auto ground = plain(std::string(argv[5]) + "/ground.f32"); if (ground.size() != size_t(s.n) * s.n) return fprintf(stderr, "no ground\n"), 1;
  std::mt19937_64 dice(1); std::uniform_real_distribution<double> any(0, 1); std::normal_distribution<double> bell; const auto one = [](F v) { alignas(64) float t[16]; _mm512_store_ps(t, v.v); return double(t[0]); };
  double worst = 0; for (int k = 0; k < 20000; k++) { const int x = s.n / 16 + int(any(dice) * s.n * 7 / 8), y = s.n / 16 + int(any(dice) * s.n * 7 / 8); double p[3], in; s.point(x, y, p); if (landsheet::active.count > 1) continue; const double h = landsheet::height(p[0], p[1], p[2], in); if (in > .001) worst = std::max(worst, std::fabs(h - ground[size_t(y) * s.n + x])); }
  printf("ground at the middle of cells: off by %.4f m at most\n", worst); bool good = worst < .02;
  for (double reach : {1., 1e2, 1e4, 1e5}) {
    double off = 0, slope = 0, share = 0; for (int e = 0; e < 3000; e++) {
      double c[3], in, there; s.point(s.n * (.1 + .8 * any(dice)), s.n * (.1 + .8 * any(dice)), c); landsheet::Eye eye; eye.init(c[0], c[1], c[2]); float q[3]; double p[3], t = 0; for (int j = 0; j < 3; j++) p[j] = c[j] + reach * bell(dice), t += p[j] * p[j]; for (int j = 0; j < 3; j++) q[j] = float(p[j] * 1e7 / std::sqrt(t) - c[j]), p[j] = c[j] + q[j];
      const auto here = eye.at(V(F(q[0]), F(q[1]), F(q[2])), F(0.f)); V g(0.f); const double h = one(here.height<true>(g)); there = landsheet::height(p[0], p[1], p[2], in); if (in < .01) continue;
      off = std::max(off, std::fabs(there - eye.own - h)), share = std::max(share, std::fabs(in - one(here.inside))); const double by[3] = {one(g.x), one(g.y), one(g.z)}; for (int j = 0; j < 3; j++) { double a[3] = {p[0], p[1], p[2]}, b[3] = {p[0], p[1], p[2]}, no; a[j] += 1, b[j] -= 1; slope = std::max(slope, std::fabs((landsheet::height(a[0], a[1], a[2], no) - landsheet::height(b[0], b[1], b[2], no)) / 2 - by[j])); }
    }
    printf("rays to %.0f m from the eye: ground off by %.4f m, slope by %.5f, share of the sheet by %.5f\n", reach, off, slope, share); good &= off < .1 && slope < .05 && share < .01;
  }
  // The new land fades into the old one over kilometres. A sudden change of its share is a wall in the ground.
  double jump = 0, where[2] = {}; for (int line = 0; line < 24; line++) { const double turn = (line + any(dice)) * M_PI / 12, far = s.n * .5 * 1.42, step = 5 / s.cell; double before = 1;
    for (double r = 0; r < far; r += step) { const double x = s.n * .5 + r * std::cos(turn), y = s.n * .5 + r * std::sin(turn); if (std::max(std::fabs(x - s.n * .5), std::fabs(y - s.n * .5)) > s.n * .5) break;
      double p[3], in; s.point(x, y, p); landsheet::height(p[0], p[1], p[2], in); const double free = erosion::free(p[0], p[1], p[2]); if (free > .999 && std::fabs(in - before) > jump) jump = std::fabs(in - before), where[0] = x, where[1] = y; if (free > .999) before = in; } }
  printf("24 lines from the middle to the edge: the share of the sheet changes by %.5f in 5 m at most, at cell %.0f %.0f\n", jump, where[0], where[1]); good &= jump < .01;
  const double c[3] = {s.c[0] * 1e7, s.c[1] * 1e7, s.c[2] * 1e7}; landsheet::Eye eye; eye.init(c[0], c[1], c[2]);
  for (float wide : {0.f, 100.f, 1000.f, 10000.f, 100000.f}) { const auto here = eye.at(V(0.f), F(wide)); printf("middle, %.0f m wide:", wide); for (int l = 1; l < landsheet::LAYERS; l++) if (here.has(landsheet::Layer(l))) { if (l == landsheet::rock || l == landsheet::plant) printf(" %d=kind %d (%.2f)", l, _mm_cvtsi128_si32(_mm512_castsi512_si128(here.id(landsheet::Layer(l)).kind)), one(here.id(landsheet::Layer(l)).share)); else if (l == 1) { V g(0.f); printf(" ground=%.2f", eye.own + one(here.height<false>(g))); } else printf(" %d=%.4g", l, one(here(landsheet::Layer(l)))); } puts(""); }
  return puts(good ? "good" : "BAD"), !good;
}
