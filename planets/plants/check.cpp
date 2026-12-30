// Checks the promises of plants/ and measures their cost on one core. Usage: plants-check
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include "grass.hpp"
#include "tree.hpp"
using namespace cw::plants;
int bad = 0;
#define EXPECT(ok, ...) do { if (!(ok)) { bad++; printf("WRONG: " __VA_ARGS__); puts(""); } } while (0)
double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
double leaf_area(const Mesh& m) { double a = 0; for (size_t i = 0; i < m.part.size(); i++) if (m.part[i] != BARK) { F3 p = m.at[m.index[3 * i]]; a += 0.5 * length(cross(m.at[m.index[3 * i + 1]] - p, m.at[m.index[3 * i + 2]] - p)); } return a; }
bool same(const Blade& a, const Blade& b) { return a.length == b.length && a.width == b.width && a.round == b.round && a.lean == b.lean && a.bend == b.bend && a.fresh == b.fresh && a.stalk == b.stalk; }
Meadow slope(int64_t x, int64_t) { Meadow m; m.water = 0.2f + 0.6f * float((x % 64 + 64) % 64) / 64; return m; }
int main() {
  constexpr int N = 32; auto whole = grass(1, 2, 1000, 2000, N, slope); size_t found = 0, parts = 0;
  for (int q = 0; q < 4; q++) {  // four small squares must give the same blades as the large one
    int ox = (q & 1) * N / 2, oy = (q >> 1) * N / 2; size_t i = 0; auto part = grass(1, 2, 1000 + ox, 2000 + oy, N / 2, slope); parts += part.size();
    for (auto& b : part) { while (i < whole.size() && !same(whole[i], b)) i++; if (i < whole.size() && std::fabs(whole[i].foot.x - ox * TUFT - b.foot.x) < 1e-5f && std::fabs(whole[i].foot.y - oy * TUFT - b.foot.y) < 1e-5f) found++, i++; }
  }
  EXPECT(parts == whole.size() && found == parts, "grass: %zu of %zu blades agree between squares, the large square has %zu", found, parts, whole.size());
  double t0 = seconds(); size_t blades = 0, triangles = 0; double square = N * N * TUFT * TUFT; Mesh fine; int runs = 10;
  for (int r = 0; r < runs; r++) blades += grass(1, 2, r * N, 0, N, slope).size();
  double t1 = seconds();
  for (int r = 0; r < runs; r++) fine = shape(whole, 1, 5), triangles += fine.part.size();
  double t2 = seconds();
  printf("grass: %.0f blades per m2, %zu bytes each, %.0f ns to grow, %.0f ns to shape, %.0f triangles per m2, %.2f ms per m2\n", whole.size() / square, sizeof(Blade), (t1 - t0) * 1e9 / blades, (t2 - t1) * 1e9 / (whole.size() * runs), triangles / runs / square, (t2 - t0) * 1e3 / runs / square);
  double area = leaf_area(fine); for (float keep : {0.3f, 0.1f, 0.03f}) { double a = leaf_area(shape(whole, keep, 3)) / area; printf("  %.0f%% of the blades: %.1f%% of the area\n", keep * 100, a * 100); EXPECT(a > 0.9 && a < 1.1, "grass changes its area"); }
  for (auto& k : TREES) {
    double g0 = seconds(); Tree t = grow(k, 5, 50, {}); double g1 = seconds(); Tree again = grow(k, 5, 50, {});
    EXPECT(t.wood.size() == again.wood.size() && !memcmp(&t.wood.back().at, &again.wood.back().at, sizeof(F3)), "%s grows differently the second time", k.name);
    for (size_t i = 1; i < t.wood.size(); i++) if (t.wood[i].parent < 0 || size_t(t.wood[i].parent) >= i || !(t.wood[i].radius > 0) || t.wood[i].radius > t.wood[t.wood[i].parent].radius * 1.001f || !std::isfinite(length(t.wood[i].at))) { EXPECT(false, "%s: wood piece %zu", k.name, i); break; }
    double s0 = seconds(); float most = k.leaf == NEEDLES ? 0.04f : 1; Mesh m = shape(t, most, 0); double s1 = seconds(); double full = leaf_area(m);
    printf("%s, 50 years: %zu wood pieces, %zu bytes, %.0f ms to grow; %zu triangles, %.0f ns each to shape; %.0f m2 of leaves\n", k.name, t.wood.size(), t.wood.size() * sizeof(Node), (g1 - g0) * 1e3, m.part.size(), (s1 - s0) * 1e9 / m.part.size(), full);
    for (float keep : {0.3f, 0.1f, 0.03f, 0.01f}) { s0 = seconds(); Mesh c = shape(t, most * keep, 0.002f / std::sqrt(keep)); s1 = seconds(); double a = leaf_area(c) / full; printf("  %.0f%% of the leaves: %zu triangles, %.1f ms, %.1f%% of the area\n", keep * 100, c.part.size(), (s1 - s0) * 1e3, a * 100); EXPECT(a > 0.95 && a < 1.05, "%s changes its leaf area", k.name); }
  }
  printf("%d problems\n", bad); return bad > 0;
}
