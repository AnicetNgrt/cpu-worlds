// Checks the promises of plants/ and measures their cost on one core. Usage: plants-check
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include "grass.hpp"
#include "stand.hpp"
#include "wind.hpp"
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
  Land mixed_land; auto land = [&](int64_t x, int64_t y) { Land l = mixed_land; l.community = x + y / 2 > 1100 ? 3 : 2; l.trees = 0.2f + 0.7f * float(y & 255) / 256; l.age = float(20 + (x & 255)); return l; };
  auto large = stand(7, 1, 960, 1024, 4 * GROUP, land); size_t alike = 0, all = 0;
  for (int q = 0; q < 16; q++) for (auto& t : stand(7, 1, 960 + q % 4 * GROUP, 1024 + q / 4 * GROUP, GROUP, land)) {
    all++; for (auto& o : large) if (o.seed == t.seed && o.life == t.life && o.years == t.years) { alike += o.height == t.height && o.trunk == t.trunk && o.crown == t.crown && o.crowd == t.crowd && o.kind == t.kind && std::fabs(o.x - q % 4 * GROUP - t.x) < 1e-4f && std::fabs(o.y - q / 4 * GROUP - t.y) < 1e-4f; break; }
  }
  EXPECT(all == large.size() && alike == all, "stand: %zu of %zu trees agree between squares, the large square has %zu", alike, all, large.size());
  printf("stand: %zu trees, each %zu bytes, the same in 16 small squares as in a large one\n", all, sizeof(Stem));
  printf("  tree cover asked and found, 6 hectares each:");
  for (float want : {0.05f, 0.2f, 0.4f, 0.6f, 0.8f, 0.95f}) for (uint8_t community : {uint8_t(2), uint8_t(7)}) {
    constexpr int M = 2 * GROUP, FINE = 4; std::vector<bool> hidden(M * FINE * M * FINE); size_t have = 0; for (auto& t : stand(3, 0, 6400, 6400, M, [&](int64_t, int64_t) { return Land{community, want, 18, 150, 0.4f}; })) if (t.life == ALIVE) {
      float r = t.crown / PLACE * FINE, cx = t.x * FINE, cy = t.y * FINE; for (int y = int(std::ceil(cy - r)); y <= cy + r; y++) for (int x = int(std::ceil(cx - r)); x <= cx + r; x++) if ((x - cx) * (x - cx) + (y - cy) * (y - cy) < r * r) { auto c = hidden[size_t((y + M * FINE) % (M * FINE)) * M * FINE + size_t((x + M * FINE) % (M * FINE))]; have += !c; c = true; } }
    float found = float(have) / float(hidden.size()); printf(" %.2f %.3f", want, found); EXPECT(std::fabs(found - want) < 0.03f, "tree cover %.3f instead of %.2f", found, want); }
  // A dense young wood thins itself out: mean volume goes with number^-1.5 (Yoda and others 1963).
  printf("\n  self-thinning, trees per hectare and mean m3:"); double sx = 0, sy = 0, sxx = 0, sxy = 0; int points = 0;
  for (float age : {30.f, 45.f, 60.f, 80.f, 110.f, 150.f}) { double count = 0, volume = 0; for (auto& t : stand(3, 0, 6400, 6400, 2 * GROUP, [&](int64_t, int64_t) { return Land{2, 0.9f, 30 * (1 - std::exp(-age / 38)), age, 0.4f}; })) if (t.life == ALIVE && t.height > 1.3f) count++, volume += 0.45 * 3.1416 * t.trunk * t.trunk * t.height;
    double ha = std::pow(2 * GROUP * PLACE, 2) / 1e4, x = std::log(count / ha), y = std::log(volume / count); printf(" %.0f %.3f,", count / ha, volume / count); sx += x; sy += y; sxx += x * x; sxy += x * y; points++; }
  double slope_ = (points * sxy - sx * sy) / (points * sxx - sx * sx); printf(" slope %.2f (nature -1.5)\n", slope_); EXPECT(slope_ < -1.2 && slope_ > -1.9, "self-thinning slope %.2f", slope_);
  for (uint8_t community : {uint8_t(2), uint8_t(3), uint8_t(7), uint8_t(8)}) { double s0 = seconds(); size_t n = 0; for (int r = 0; r < 4; r++) n += stand(r, 0, 0, 6400, 2 * GROUP, [&](int64_t, int64_t) { return Land{community, community == 7 ? 0.2f : 0.85f, 24, 200, 0.4f}; }).size(); double t = seconds() - s0;
    printf("  community %d: %.1f ms per hectare, %.1f us per tree\n", community, t * 1e3 / (4 * std::pow(2 * GROUP * PLACE, 2) / 1e4), t * 1e6 / double(n)); }
  double all_gusts = 0, square_gusts = 0, together = 0, alone = 0; constexpr int G = 200000; double w0 = seconds();
  for (int i = 0; i < G; i++) { double x = rank(i, 5) * 1024, y = rank(i, 6) * 1024, t = rank(i, 7) * 3600; float a = gust(x, y, t, 6, 2); all_gusts += a; square_gusts += (a - 1) * (a - 1); together += (a - 1) * (gust(x + 12, y + 4, t + 2, 6, 2) - 1); alone += (a - 1) * (gust(x, y, t + 2, 6, 2) - 1); }
  double w1 = seconds(); EXPECT(std::fabs(gust(5, 7, 33, 6, 2) - gust(5 + 1024, 7 - 2048, 33, 6, 2)) < 1e-5f, "wind does not join itself"); EXPECT(together / square_gusts > 0.85, "gusts do not travel with the wind");
  printf("wind: mean %.3f, spread %.2f, %.2f alike after 2 s when moving along, %.2f in place; %.0f ns each\n", all_gusts / G, std::sqrt(square_gusts / G), together / square_gusts, alone / square_gusts, (w1 - w0) * 1e9 / (3 * G));
  printf("%d problems\n", bad); return bad > 0;
}
