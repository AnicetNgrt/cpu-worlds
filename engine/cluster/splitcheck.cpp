// How well and how fast the picture is split, without any network: balance, time, stability, for 1 to 100 VMs, resting and turning.
#include <cstdio>
#include "split.hpp"
#include "wire.hpp"
using namespace cw;
static float heat(float x, float y) { auto spot = [&](float a, float b, float r, float h) { float d = (x - a) * (x - a) + (y - b) * (y - b); return h * std::exp(-d / (r * r)); }; return 0.3f + spot(500, 300, 120, 8) + spot(1500, 800, 200, 4) + spot(1200, 200, 60, 12) + 0.5f * std::sin(x * 0.02f) * std::sin(y * 0.03f) + 0.5f; }
int main() {
  for (int n : {1, 2, 5, 10, 20, 40, 100}) for (int turning = 0; turning < 2; turning++) {
    Regions r; std::vector<int> before(GRID, -1); double worst = 0, mean = 0, slowest = 0, time = 0, moved = 0, edge = 0; int count = 0;
    for (int k = 0; k < 200; k++) {
      Cells c(GRID); double sum = 0; for (int i = 0; i < GRID; i++) { Rect q = cell_rect(i); uint32_t h = uint32_t(i * 977 + k * 131071) * 0x9e3779b9u; c[size_t(i)] = heat(float(q.x0) + float(turning * k) * 6, float(q.y0)) * (1 + 0.04f * (float(h >> 24) / 128 - 1)); sum += c[size_t(i)]; }
      std::vector<double> can(size_t(n), 1.0 / n); double a = now_s(); auto tiles = cut(c, float(sum / (n * 8 * 6))); r.give(tiles, can); double t = now_s() - a; if (k < 10) { before = r.owner; continue; }
      std::vector<double> load(static_cast<size_t>(n)); for (auto& q : tiles) load[size_t(q.owner)] += q.cost; double w = *std::max_element(load.begin(), load.end()) * n / sum; int change = 0, border = 0; for (int i = 0; i < GRID; i++) { change += r.owner[size_t(i)] != before[size_t(i)]; border += (i % ACROSS + 1 < ACROSS && r.owner[size_t(i)] != r.owner[size_t(i + 1)]) + (i + ACROSS < GRID && r.owner[size_t(i)] != r.owner[size_t(i + ACROSS)]); }
      before = r.owner; worst = std::max(worst, w); mean += w; slowest = std::max(slowest, t); time += t; moved += change; edge += border; count++;
    }
    double ideal = 2 * std::sqrt(double(GRID) * n);  // length of the borders if every region were a square
    printf("%3d VMs %-7s fullest VM over its share: %.3f, at worst %.3f | %.2f ms, at worst %.2f | cells that change VM per picture %.1f%% | border %.2f of squares\n", n, turning ? "turning" : "resting", mean / count, worst, time / count * 1e3, slowest * 1e3, 100 * moved / count / GRID, n > 1 ? edge / count / ideal : 0);
  }
}
