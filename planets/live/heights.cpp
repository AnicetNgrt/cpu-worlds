// Asks the live game for the height of its ground, with its own code. Built in the game's scene folder. Reads the game's data files.
// heights <latitude> <longitude> <cells across> <cell in m> <out.f32> [every]     a square, m over the sea, floats; every: only each so many cells
// heights lakes <latitude> <longitude> <cells across> <cell in m> <out.f32>            the same square: 1 where a lake stands
// heights pick <cells across> <cell in m> < "latitude longitude" lines                 what lies in squares there: heights, water, distance to the next place
// heights rays [latitude longitude cells cell]                                                   do rays and feet agree on the ground?
// heights points <list> <out.f64>                                                  points as three doubles, answers as doubles in m: for exact comparison
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include "core.h"
#include "terrain.hpp"
namespace peri { using namespace std; }
#include "simd.hpp"
#include "ranges.hpp"
#include "erosion.hpp"
#include "craters.hpp"
#include "dunes.hpp"
#include "squares.hpp"
static double height(const double* p) {
  static thread_local auto frame = std::make_unique<peri::geo::Frame>(); const double k = 10.0178 / std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
  frame->init(0, p[0] * k, p[1] * k, p[2] * k); return frame->scalarHeight * 1e6;
}
// How far the ground under a ray lies from the ground under a foot, over random points: near the places and on all land
static void rays(const cw::live::Square* in = nullptr) {  // in: only from this square
  using namespace peri;
  std::vector<double> gap; double worst[7]{}; uint64_t seed = 7; auto draw = [&] { seed = seed * 6364136223846793005ull + 1442695040888963407ull; return double(seed >> 11) / 9007199254740992.0; };
  std::vector<std::array<double, 5>> at(20000); for (auto& a : at) for (double& v : a) v = draw();
#pragma omp parallel for schedule(dynamic, 16)
  for (size_t i = 0; i < at.size(); i++) {
    static thread_local auto frame = std::make_unique<peri::geo::Frame>(); const auto& a = at[i]; double y = 2 * a[0] - 1, r = std::sqrt(1 - y * y), t = 6.283185307 * a[1], c[3] = {r * std::cos(t), y, r * std::sin(t)};
    if (in) { in->point(a[0] * in->n, a[1] * in->n, c); for (double& v : c) v /= 1e7; y = c[1], r = std::sqrt(1 - y * y), t = std::atan2(c[2], c[0]); }
    double u[3] = {-std::sin(t), 0, std::cos(t)}, w[3] = {-y * std::cos(t), r, -y * std::sin(t)}, far = 2 * std::pow(1000, a[2]), q = 6.283185307 * a[3], p[3], b[3], l = 0;
    for (int k = 0; k < 3; k++) p[k] = far * (std::cos(q) * u[k] + std::sin(q) * w[k]), b[k] = c[k] * 1e7 + p[k], l += b[k] * b[k];
    l = std::sqrt(l); for (int k = 0; k < 3; k++) b[k] /= l, p[k] = b[k] * 1e7 - c[k] * 1e7;
    const double there = height(b), here = height(c); if (here < 7795 || there < 7795) continue;
    frame->init(0, c[0] * 10.0178, c[1] * 10.0178, c[2] * 10.0178);
    const auto s = peri::geo::evaluate<false>(*frame, V(Vec{float(p[0]), float(p[1]), float(p[2])}), F(float(far)), F(0.01f)); const double d = std::fabs(double(s.bed.v[0]) - (there - here));
#pragma omp critical
    { gap.push_back(d); if (d > worst[0]) worst[0] = d, worst[1] = std::asin(y) * 57.29577951, worst[2] = std::atan2(c[2], c[0]) * 57.29577951, worst[3] = far, worst[4] = here - 7790, worst[5] = there - 7790, worst[6] = frame->landSheet.inside; }
  }
  std::sort(gap.begin(), gap.end()); printf("%zu pairs of points on land, 2 m to 2 km apart: gap of ray and foot middle %.4f, 90%% %.4f, 99%% %.4f, most %.3f m\n", gap.size(), gap[gap.size() / 2], gap[gap.size() * 9 / 10], gap[gap.size() * 99 / 100], gap.back());
  printf("the widest gap: from %.5f,%.5f over %.0f m, feet at %.2f and %.2f m, share of the sheet %.3f\n", worst[1], worst[2], worst[3], worst[4], worst[5], worst[6]);
}
// 1 where a lake stands, with its shore up to 10 m above the water
static bool lake(const double* p) { static thread_local peri::geo::Frame frame; const double k = 10.0178e-7; frame.init(0, p[0] * k, p[1] * k, p[2] * k); return frame.lakeStage > 0 && frame.scalarHeight * 1e6 - 7790 < frame.lakeStage + 10; }
int main(int argc, char** argv) {
  if (!peri::plates::pelagos().bed) return fprintf(stderr, "PERI_CRUST is not set\n"), 1;
  if (argc == 2 && !std::strcmp(argv[1], "rays")) return rays(), 0;
  if (argc == 6 && !std::strcmp(argv[1], "rays")) { const auto s = cw::live::square(atof(argv[2]), atof(argv[3]), atoi(argv[4]), atof(argv[5])); return rays(&s), 0; }
  if (argc == 4 && !std::strcmp(argv[1], "points")) {
    FILE* f = fopen(argv[2], "rb"); if (!f) return 1; std::vector<std::array<double, 3>> at; std::array<double, 3> p; while (fread(&p, 24, 1, f) == 1) at.push_back(p); fclose(f); std::vector<double> out(at.size());
#pragma omp parallel for schedule(dynamic, 64)
    for (size_t i = 0; i < at.size(); i++) out[i] = height(at[i].data());
    f = fopen(argv[3], "wb"); return !f || fwrite(out.data(), 8, out.size(), f) != out.size() || fclose(f);
  }
  if (argc == 4 && !std::strcmp(argv[1], "pick")) {
    std::vector<std::array<double, 2>> at; double a, b; while (scanf("%lf %lf", &a, &b) == 2) at.push_back({a, b}); std::vector<std::string> out(at.size());
#pragma omp parallel for schedule(dynamic)
    for (size_t i = 0; i < at.size(); i++) {
      constexpr int M = 24; const auto s = cw::live::square(at[i][0], at[i][1], atoi(argv[2]), atof(argv[3])); auto frame = std::make_unique<peri::geo::Frame>(); std::vector<double> h; int wet = 0; double deepest = 0, near = 1e9, taken = 0;
      for (int k = 0; k < M * M; k++) { double p[3]; s.point((k % M + 0.5) * s.n / M, (k / M + 0.5) * s.n / M, p); const double q = 10.0178e-7; frame->init(0, p[0] * q, p[1] * q, p[2] * q);
        h.push_back(frame->scalarHeight * 1e6 - 7790); wet += frame->riverWet > 0.5; deepest = std::max(deepest, double(frame->riverDepth)); taken = std::max(taken, peri::ranges::inside(0, p[0], p[1], p[2])); }
      for (const auto& q : peri::erosion::PLACE) { double r = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]), d = 0; for (int k = 0; k < 3; k++) d += std::pow(q[k] / r - s.c[k], 2); near = std::min(near, std::sqrt(d) * 1e7 - q[3]); }
      std::sort(h.begin(), h.end()); char line[200]; snprintf(line, sizeof line, "%8.3f %8.3f lowest %6.0f middle %6.0f highest %6.0f wet %4.1f%% deepest %5.1f place %5.0f km%s", at[i][0], at[i][1], h[0], h[h.size() / 2], h.back(), 100.0 * wet / h.size(), deepest, near / 1000, taken > 0 ? " TAKEN" : ""); out[i] = line;
    }
    for (auto& l : out) puts(l.c_str()); return 0;
  }
  const bool lakes = argc == 7 && !std::strcmp(argv[1], "lakes"); if (lakes) argv++, argc--;
  if (argc < 6) return fprintf(stderr, "see the top of heights.cpp\n"), 2;
  const auto s = cw::live::square(atof(argv[1]), atof(argv[2]), atoi(argv[3]), atof(argv[4])); const int each = argc > 6 ? atoi(argv[6]) : 1, m = s.n / each; std::vector<float> out(size_t(m) * m);
#pragma omp parallel for schedule(dynamic)
  for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) { double p[3]; s.point((x + 0.5) * each - 0.5, (y + 0.5) * each - 0.5, p); out[size_t(y) * m + x] = lakes ? float(lake(p)) : float(height(p) - 7790); }
  FILE* f = fopen(argv[5], "wb"); return !f || fwrite(out.data(), 4, out.size(), f) != out.size() || fclose(f);
}
