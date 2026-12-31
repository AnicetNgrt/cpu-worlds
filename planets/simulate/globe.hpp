// A whole globe of cells for laws that act round it: sums over neighbours, slopes, and slow spreading in balance.
#pragma once
#include <omp.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include "../state/tile.hpp"
#include "../state/world.hpp"
namespace cw {
using F = std::vector<float>;

// Values with a rim of one cell round each face, for sums over neighbours.
struct Globe {
  struct Border { float across, x, y, z; V3 lean() const { return {x, y, z}; } };
  Grid g; int n, W, threads; std::vector<std::pair<int, int>> rim; std::vector<Border> bx, by; std::vector<float> area; std::vector<V3> mid;
  explicit Globe(Planet p, int level) : g(p, level), n(int(g.n)), W(n + 2), threads(std::clamp(int(g.cells / 400000), 1, omp_get_max_threads())), bx(size()), by(size()), area(size()), mid(size()) {
    for (int f = 0; f < 6; f++) for (int y = -1; y <= n; y++) for (int x = -1; x <= n; x++) if (x < 0 || y < 0 || x == n || y == n) { Cell c = wrap(n, {f, x, y}); rim.push_back({at(f, x, y), at(c.face, int(c.x), int(c.y))}); }
#pragma omp parallel for
    for (int64_t i = 0; i < g.cells; i++) { mid[at(i)] = g.middle(i); area[at(i)] = float(g.area(i)); }
    for (auto [to, from] : rim) mid[to] = mid[from], area[to] = area[from];
    #pragma omp parallel for
    for (int r = 0; r < 6 * n; r++) for (int k = 0; k <= n; k++) { const int f = r / n, y = r % n; V3 low = corner(f, k, y); int a = at(f, k, y), b = at(f, y, k); bx[a] = border(a, 1, corner(f, k, y + 1) - low); by[b] = border(b, W, corner(f, y + 1, k) - corner(f, y, k)); }
  }
  size_t size() const { return size_t(6) * W * W; }
  int at(int f, int x, int y) const { return (f * W + y + 1) * W + x + 1; }
  int at(int64_t i) const { return at(int(i / n / n), int(i % n), int(i / n % n)); }
  // The border between cell i and the one before it along x or y. Flow through it = across * (v[i] - v[j]) + lean * slope of v.
  // Near cube edges cells are slanted: there the line between two middles does not cross their border squarely, and `lean` makes up for it.
  V3 corner(int f, int x, int y) const { return direction(f, 2.0 * x / n - 1, 2.0 * y / n - 1); }
  Border border(int i, int step, V3 t) const {  // t: from one end of the border to the other
    const int j = i - step; V3 d = mid[i] - mid[j], up = unit(mid[i] + mid[j]);
    double far = length(d), wide = length(t); V3 way = d * (1 / far), n = unit(cross(t, up)); double square = dot(way, n); if (square < 0) n = n * -1, square = -square;
    square = std::max(square, 0.5); V3 lean = (n - way * (1 / square)) * (wide * g.radius); return {float(wide / (far * square)), float(lean.x), float(lean.y), float(lean.z)};
  }
  template <class F> void each(F f) const {
#pragma omp parallel for schedule(dynamic, 16) num_threads(threads)
    for (int r = 0; r < 6 * n; r++) for (int x = 0; x < n; x++) f(at(r / n, x, r % n), int64_t(r) * n + x);
  }
  void close(std::vector<float>& v) const { for (auto [to, from] : rim) v[to] = v[from]; }
  int find(V3 d) const { FacePoint p = locate(d); auto k = [&](double a) { return std::clamp(int((a + 1) * n / 2), 0, n - 1); }; return at(p.face, k(p.a), k(p.b)); }
  // The value at a point, between the four nearest middles.
  float read(const std::vector<float>& v, V3 d) const {
    const FacePoint p = locate(d); const double x = (p.a + 1) * n / 2 - 0.5, y = (p.b + 1) * n / 2 - 0.5; const int a = std::clamp(int(std::floor(x)), -1, n - 1), b = std::clamp(int(std::floor(y)), -1, n - 1); const float s = float(x - a), t = float(y - b); const int q = at(p.face, a, b);
    return (1 - t) * ((1 - s) * v[q] + s * v[q + 1]) + t * ((1 - s) * v[q + W] + s * v[q + W + 1]);
  }
  // Calls f(cell, metres) for every cell whose middle is within reach of p.
  template <class F> void around(V3 p, double metres, F f) const {
    for (int face = 0; face < 6; face++) {
      V3 out = direction(face, 0, 0), u = direction(face, 1, 0) * M_SQRT2 - out, v = direction(face, 0, 1) * M_SQRT2 - out; double s = dot(p, out); if (s < 0.3) continue;
      double x = (std::atan(dot(p, u) / s) * 4 / M_PI + 1) * n / 2, y = (std::atan(dot(p, v) / s) * 4 / M_PI + 1) * n / 2, k = metres / g.radius * 0.9 * n + 1;
      for (int b = std::max(0, int(y - k)); b < std::min(n, int(y + k) + 1); b++) for (int a = std::max(0, int(x - k)); a < std::min(n, int(x + k) + 1); a++) { int i = at(face, a, b); if (double d = length(mid[i] - p) * g.radius; d < metres) f(i, d); }
    }
  }
  // Slope toward east and north, from the four neighbours. Works at cube edges too, because it uses the true places of the cells.
  void slope(const std::vector<float>& v, int i, float& e, float& no) const {
    V3 east = Grid::east(mid[i]), north = Grid::north(mid[i]); double a = 0, b = 0, c = 0, p = 0, q = 0;
    for (int j : {i - 1, i + 1, i - W, i + W}) { V3 d = mid[j] - mid[i]; double x = dot(d, east) * g.radius, y = dot(d, north) * g.radius, h = v[j] - v[i]; a += x * x; b += x * y; c += y * y; p += x * h; q += y * h; }
    double det = a * c - b * b; e = float((p * c - q * b) / det); no = float((q * a - p * b) / det);
  }
  F coarser(const Globe& c, const F& v) const { F out(c.size()); c.each([&](int i, int64_t k) { int f = int(k / c.n / c.n), x = int(k % c.n) * 2, y = int(k / c.n % c.n) * 2; out[i] = (v[at(f, x, y)] + v[at(f, x + 1, y)] + v[at(f, x, y + 1)] + v[at(f, x + 1, y + 1)]) / 4; }); c.close(out); return out; }
  // Solves v / keep - div(spread * grad v) = give, m and years. `spread` may differ from cell to cell; a border takes the harmonic mean.
  void balance(std::vector<float>& v, const std::vector<float>& spread, const std::vector<float>& keep, const std::vector<float>& give) const {
    const int steps = std::max(8, 128 >> g.level);
    if (g.level > 0) {  // first guess from a planet with a quarter of the cells
      Globe c(g.planet, g.level - 1); F u = coarser(c, v); c.balance(u, coarser(c, spread), coarser(c, keep), coarser(c, give));
      each([&](int i, int64_t k) { v[i] = u[c.at(int(k / n / n), int(k % n) / 2, int(k / n % n) / 2)]; });
    }
    std::vector<float> x(size()), y(size()), one(size()), known(size()), left(size()), go(size()), there(size()); std::vector<double> rows(size_t(6) * n); auto mean = [](float a, float b) { return a + b > 0 ? 2 * a * b / (a + b) : 0; };
#pragma omp parallel for
    for (size_t i = size_t(W); i < size(); i++) x[i] = bx[i].across * mean(spread[i], spread[i - 1]), y[i] = by[i].across * mean(spread[i], spread[i - W]);
    each([&](int i, int64_t) { one[i] = 1 / (area[i] / keep[i] + x[i] + x[i + 1] + y[i] + y[i + W]); });
    std::vector<V3> way(size());
    for (int round = 0; round < (g.level < 2 ? 4 : 2); round++) {  // `lean` lags one round behind
      close(v); each([&](int i, int64_t) { float e, no; slope(v, i, e, no); way[i] = Grid::east(mid[i]) * e + Grid::north(mid[i]) * no; });
      for (auto [to, from] : rim) way[to] = way[from];
      each([&](int i, int64_t) {
        auto lean = [&](const Border& b, int k, float spread_there) { return spread_there * dot(b.lean(), (way[i] + way[k]) * 0.5); };
        known[i] = area[i] * give[i] - float(lean(bx[i], i - 1, mean(spread[i], spread[i - 1])) - lean(bx[i + 1], i + 1, mean(spread[i], spread[i + 1])) + lean(by[i], i - W, mean(spread[i], spread[i - W])) - lean(by[i + W], i + W, mean(spread[i], spread[i + W])));
      });
      // Conjugate gradients. They do not care where one face ends and the next begins.
      auto rowwise = [&](auto f) {  // f(cell) gives a share of a sum; added row by row, so the sum does not depend on the number of threads
#pragma omp parallel for schedule(dynamic, 16) num_threads(threads)
        for (int r = 0; r < 6 * n; r++) { double part = 0; for (int i = at(r / n, 0, r % n), e = i + n; i < e; i++) part += f(i); rows[r] = part; }
        double sum = 0; for (double part : rows) sum += part;
        return sum;
      };
      auto applied = [&](const F& p, int i) { return p[i] / one[i] - x[i] * p[i - 1] - x[i + 1] * p[i + 1] - y[i] * p[i - W] - y[i + W] * p[i + W]; };
      double size = rowwise([&](int i) { left[i] = known[i] - applied(v, i); go[i] = left[i] * one[i]; return double(left[i]) * go[i]; });
      for (int s = 0; s < steps && size > 0; s++) {
        close(go); const float far = float(size / rowwise([&](int i) { there[i] = applied(go, i); return double(go[i]) * there[i]; }));
        const double next = rowwise([&](int i) { v[i] += far * go[i]; left[i] -= far * there[i]; return double(left[i]) * left[i] * one[i]; }); const float on = float(next / size); size = next;
        each([&](int i, int64_t) { go[i] = left[i] * one[i] + on * go[i]; });
      }
    }
    close(v);
  }
};
}  // namespace cw
