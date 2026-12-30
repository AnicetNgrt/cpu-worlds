// Measures the averages that material.hpp uses for shapes too small to see, and compares them with the numbers written there.
// Then checks that no ground changes colour (by 6%) or brightness (by 25%) with the size of the pixel, on pixels spread over 1 km2.
#include <cstdio>
#include "grounds.hpp"
using namespace cw::material; using namespace cw::material::detail;
static int bad = 0;
static void compare(const char* what, double measured, double written, double within = 0.05) {
  const bool fine = std::abs(measured - written) <= within * std::abs(written) + 0.001; bad += !fine;
  printf("%-34s measured %.4f  written %.4f  %s\n", what, measured, written, fine ? "ok" : "WRONG");
}
struct Mean { double colour[3] = {}, light[4] = {}, slope = 0; };
static Mean mean_of(const char* name, float pixel) {
  double c0 = 0, c1 = 0, c2 = 0, l0 = 0, l1 = 0, l2 = 0, sky = 0, slope = 0; const int N = pixel > 100 ? 1 : 4000; const float high[3] = {1.2f, 0.7f, 0.35f};
#pragma omp parallel for reduction(+ : c0, c1, c2, l0, l1, l2, sky, slope)
  for (int n = 0; n < N; n++) for (int h = 0; h < 3; h++) {
    Spot s{}; ground(name, s); s.pixel += pixel; const float sx = std::cos(high[h]) * 0.8f, sy = std::cos(high[h]) * 0.6f, sz = std::sin(high[h]);
    for (int i = 0; i < LANES; i++) { U r = shuffle(U{} + uint32_t(n * 64 + i * 4) * 0x9e3779b1u), q = next(r); s.x[i] = int(r[0] >> 6); s.y[i] = int(q[0] >> 6); s.fx[i] = float(r[0] & 63) / 64; s.fy[i] = float(q[0] & 63) / 64; }
    if (s.bed_thickness[0] != 0) for (int i = 0; i < LANES; i++) s.bed_height[i] += float(s.x[i] & 4095) / 64;  // another layer for every pixel
    s.nz += 1.f; s.uz += 1.f; s.sx += sx; s.sy += sy; s.sz += sz; Look l; look(s, l);
    for (int i = 0; i < LANES; i++) {
      const double sun = std::max(0.f, l.nx[i] * sx + l.ny[i] * sy + l.nz[i] * sz) / sz * l.sunlit[i]; (h == 0 ? l0 : h == 1 ? l1 : l2) += sun;
      if (h == 0) { c0 += l.red[i]; c1 += l.green[i]; c2 += l.blue[i]; sky += (0.5 + 0.5 * l.nz[i]) * l.open[i]; slope += 1 / (l.nz[i] * l.nz[i]) - 1 + l.slope_variance[i]; }
    }
  }
  const double k = 1. / (N * LANES); return {{c0 * k, c1 * k, c2 * k}, {l0 * k, l1 * k, l2 * k, sky * k}, slope * k};
}
static void same_at_every_size() {
  printf("\nagainst 300 m pixels: green; sunlight on it with the sun at 69, 40 and 20 degrees; light from the sky; slope variance\n%-14s", ""); const float pixels[] = {0.0003f, 0.003f, 0.03f, 0.3f}; for (float p : pixels) printf("%18g m               ", double(p)); puts("");
  for (const char* name : GROUNDS) {
    const Mean far = mean_of(name, 300); printf("%-14s", name);
    for (float p : pixels) {
      const Mean m = mean_of(name, p); const double g = m.colour[1] / far.colour[1]; bool fine = std::abs(g - 1) < 0.06; printf("%5.2f |", g);
      for (int h = 0; h < 4; h++) { const double l = m.light[h] / far.light[h]; fine &= std::abs(l - 1) < 0.25; printf("%5.2f", l); }
      printf(" |%5.2f%s ", m.slope, fine ? "  " : " !"); bad += !fine;
    }
    printf("| %.2f, light %.2f %.2f %.2f sky %.2f\n", far.slope, far.light[0], far.light[1], far.light[2], far.light[3]);
  }
}
int main() {
  const int N = 1500; const Rough none{}; const V up{f(0), f(0), f(1)}; const F pixel = f(1e-4f);
  double face = 0, ledge = 0, ripple = 0, half = 0, lava = 0, cover[2] = {}, slope[2] = {};
#pragma omp parallel for reduction(+ : face, ledge, ripple, half, lava, cover[:2], slope[:2])
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x += LANES) {
    I px{}, py = I{} + y * 23; for (int i = 0; i < LANES; i++) px[i] = (x + i) * 23;  // 0.36 m apart, so every pixel falls on another thing
    const Frame g = make_frame(px, py, I{}, f(0.3f), f(0.6f), f(0), up, up, false);
    const Rough r = facets(g, -4, none); const Ledges l = ledges(g, -3, f(0), f(1), f(0), f(LEDGE_DROP), none); const Ripples w = ripples(g, -1, f(1), f(0), f(0.2f));
    Shadow shadow; Stones s[2]; for (int n = 0; n < 2; n++) s[n] = stones(g, -4, f(1), f(float(n)), pixel, f(0), f(0), none, shadow);
    const Stones few = stones(g, -4, f(0.5f), f(0.5f), pixel, f(0), f(0), none, shadow);
    const F seam = 1 - step(plates(g, -1, f(0), f(1), f(0), 61, none).edge, 0, 0.09f);
    for (int i = 0; i < LANES; i++) {
      half += few.mask[i]; lava += seam[i];
      face += r.s1[i] * r.s1[i] + r.s2[i] * r.s2[i]; ledge += l.slope1[i] * l.slope1[i] + l.slope2[i] * l.slope2[i]; ripple += w.slope[i] * w.slope[i];
      for (int n = 0; n < 2; n++) { cover[n] += s[n].mask[i]; slope[n] += s[n].mask[i] * (s[n].slope1[i] * s[n].slope1[i] + s[n].slope2[i] * s[n].slope2[i]); }
    }
  }
  const double count = double(N / LANES * LANES + (N % LANES ? LANES : 0)) * N;
  compare("slope of faces", face / count, FACET_SLOPE); compare("slope of ledges", ledge / count, LEDGE_SLOPE); compare("slope of ripples", ripple / count, RIPPLE_SLOPE);
  compare("open share of lava", lava / count, LAVA_OPEN);
  compare("ground hidden, broken stones", -std::log(1 - cover[0] / count), packing(f(0))[0]); compare("ground hidden, round stones", -std::log(1 - cover[1] / count), packing(f(1))[0]);
  compare("half as many stones", -std::log(1 - half / count), packing(f(0.5f))[0] * 0.5, 0.08);
  compare("slope of broken stones", slope[0] / cover[0], stone_slope(f(0))[0]); compare("slope of round stones", slope[1] / cover[1], stone_slope(f(1))[0]);
  same_at_every_size(); if (bad) printf("%d numbers are off\n", bad);
  return bad != 0;
}
