// Checks refine/snow.hpp.
// snow <tile>                                   seams between neighbours, snow balance, time for one tile
// snow <ground.f32> <n> <cell> <levels> <latitude> <date> <out>   lays snow on real elevation, coarse to fine, as refinement does. See snow_real.py
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../refine/refine.hpp"
#include "../refine/snow.hpp"
using namespace cw;
using V = std::vector<float>;
double ms(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); }

// One step finer: 3/4 of the own parent, 1/4 of the next one, along x and y.
template <class At> float finer(At at, int x, int y) { int a = x / 2, b = y / 2, sx = x & 1 ? 1 : -1, sy = y & 1 ? 1 : -1; return (9 * at(a, b) + 3 * (at(a + sx, b) + at(a, b + sy)) + at(a + sx, b + sy)) / 16; }

Tile child(const Tile& parent, const V& drift, int qx, int qy) {
  Tile c = refine(parent, qx, qy); const int x0 = BORDER / 2 + qx * CELLS / 2, y0 = BORDER / 2 + qy * CELLS / 2;
  for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) c.set(L::snow_drift, y * SIDE + x, finer([&](int a, int b) { return drift[(y0 + b) * SIDE + x0 + a]; }, x, y));
  snow::lay(c); return c;
}

int tile(const char* path) {
  Tile p = Tile::read(path); V drift = snow::settled(p); int bad = 0;
  Tile a = child(p, drift, 0, 0), b = child(p, drift, 1, 0), c = child(p, drift, 0, 1); const int R = BORDER - snow::REACH;
  for (L l : {L::snow_drift, L::snow, L::snow_density, L::snow_age}) for (int y = -R; y < CELLS + R; y++) for (int x = -R; x < R; x++)
    bad += a.get(l, Tile::at(CELLS + x, y)) != b.get(l, Tile::at(x, y)), bad += a.get(l, Tile::at(y, CELLS + x)) != c.get(l, Tile::at(y, x));
  printf("cells that differ between neighbours: %d\n", bad);
  // Balance: the same mountains with a flat edge, where nothing can leave.
  Tile m = p; float* g = m.raw<float>(L::ground); double before = 0, after = 0;
  for (int i = 0; i < AREA; i++) { int e = std::min({i % SIDE, i / SIDE, SIDE - 1 - i % SIDE, SIDE - 1 - i / SIDE}); g[i] *= std::min(1.0f, std::max(0, e - 8) / 20.0f); m.set(L::rain, i, 1500); m.set(L::warmth, i, 268); }
  V d = snow::settled(m); for (int y = 8; y < SIDE - 8; y++) for (int x = 8; x < SIDE - 8; x++) before += 1, after += d[y * SIDE + x];
  printf("snow moved but not lost: %.6f of what fell\n", after / before); bad += std::fabs(after / before - 1) > 1e-3;
  auto t = std::chrono::steady_clock::now(); for (int k = 0; k < 20; k++) snow::lay(a);
  printf("one tile: %.1f ms on one core\n", ms(t) / 20); return bad > 0;
}

int main(int argc, char** argv) {
  if (argc == 2) return tile(argv[1]);
  if (argc < 8) return 2;
  const int n = atoi(argv[2]), top = atoi(argv[4]); const float cell = float(atof(argv[3])), latitude = float(atof(argv[5]) * M_PI / 180);
  snow::date() = float(atof(argv[6]));
  std::vector<V> ground(top + 1); ground[0].resize(size_t(n) * n);
  FILE* f = fopen(argv[1], "rb"); if (!f || fread(ground[0].data(), 4, ground[0].size(), f) != ground[0].size()) return 1; fclose(f);
  for (int l = 1; l <= top; l++) { int m = n >> l; V &p = ground[l - 1], &q = ground[l]; q.resize(size_t(m) * m); for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) { int i = 4 * y * m + 2 * x; q[y * m + x] = (p[i] + p[i + 1] + p[i + 2 * m] + p[i + 2 * m + 1]) / 4; } }
  V drift((n >> top) * (n >> top), 1.0f);
  for (int l = top; l >= 0; l--) {
    const int m = n >> l, P = 8, B = l == top ? m : std::min(m, 256); const float s = cell * float(1 << l);
    if (l < top) { V up(size_t(m) * m); const int k = m / 2; auto at = [&](int x, int y) { return drift[std::clamp(y, 0, k - 1) * k + std::clamp(x, 0, k - 1)]; };
      for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) up[y * m + x] = finer(at, x, y);
      drift = up; }
    V out(size_t(m) * m), snow(size_t(m) * m);
#pragma omp parallel for collapse(2) schedule(dynamic)
    for (int by = 0; by < m; by += B) for (int bx = 0; bx < m; bx += B) {
      const int w = std::min(B, m - bx) + 2 * P, h = std::min(B, m - by) + 2 * P, a = w * h;
      // The Bernese Alps: 6.7 degrees at Grindelwald (1,034 m), -7.2 at the Jungfraujoch (3,571 m); wind from the north-west.
      V g(a), warmth(a), swing(a, 8.5f), rain(a), e(a, 9.0f), no(a, -7.0f), turn(a, 0.4f), lat(a, latitude), d(a), depth, density, age; std::vector<snow::Frame> frame(a, {s, 0, 0, s});
      for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int j = std::clamp(by + y - P, 0, m - 1) * m + std::clamp(bx + x - P, 0, m - 1), i = y * w + x; g[i] = ground[l][j]; d[i] = drift[j]; warmth[i] = 285.55f - 0.0055f * g[i]; rain[i] = 1000 + 0.45f * g[i]; }
      snow::Window in{w, h, 9.81f, g.data(), warmth.data(), swing.data(), rain.data(), e.data(), no.data(), turn.data(), lat.data(), frame.data()};
      snow::settle(in, d, l == top ? 6 : 1); snow::melt(in, d, depth, density, age);
      for (int y = P; y < h - P; y++) for (int x = P; x < w - P; x++) { int j = (by + y - P) * m + bx + x - P; out[j] = d[y * w + x]; snow[j] = depth[y * w + x]; }
    }
    drift = out; f = fopen((std::string(argv[7]) + "-" + std::to_string(l) + ".f32").c_str(), "wb"); if (!f) return 1; fwrite(snow.data(), 4, snow.size(), f); fclose(f);
  }
}
