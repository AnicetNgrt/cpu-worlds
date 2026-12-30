// Glacia: an ocean under a moving shell of ice. Rules, numbers and sources: rules/glacia.md.
// glacia <data> <level>
#include <omp.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include "../state/tile.hpp"
#include "../state/world.hpp"
namespace cw {
namespace {
constexpr double G = 11.1, YEAR = 3.156e7;
constexpr float OCEAN = 9000, SEA_ICE = 262, FREEBOARD = 0.115f;   // m, K, share of the shell above the water
constexpr float ROCK_HEAT = 0.028f, TIDE_HEAT = 0.010f;            // W/m2
constexpr float SPREAD = 2.5e7f, SETTLE = 6e5f;                    // m2/year; years in which freezing below brings the shell back to its thickness
constexpr float STIFF = 4.3e-22f;                                  // Glen's A of ice at 192 K, 1/(Pa3 year)
constexpr float TIDE = 11.7e3f, SLIP = 1.4f, SWELL = 4e4f;         // Pa: daily tide; steady pull of the bulge on the slipping shell, in tides; thickening
constexpr float STRENGTH = 1.5e5f, RUNS = 1.0e5f;                  // Pa: a crack starts; a crack keeps running
constexpr double TURN = 5e5;                                       // years for the shell to slip once round
constexpr float EPOCH = 5000; constexpr int EPOCHS = 20;           // years

using F = std::vector<float>;

// Values with a rim of one cell round each face, for sums over neighbours.
struct Globe {
  struct Border { float across; V3 lean; };
  Grid g; int n, W; std::vector<std::pair<int, int>> rim; std::vector<Border> bx, by; std::vector<float> area; std::vector<V3> mid;
  explicit Globe(Planet p, int level) : g(p, level), n(int(g.n)), W(n + 2), bx(size()), by(size()), area(size()), mid(size()) {
    for (int f = 0; f < 6; f++) for (int y = -1; y <= n; y++) for (int x = -1; x <= n; x++) if (x < 0 || y < 0 || x == n || y == n) { Cell c = wrap(n, {f, x, y}); rim.push_back({at(f, x, y), at(c.face, int(c.x), int(c.y))}); }
#pragma omp parallel for
    for (int64_t i = 0; i < g.cells; i++) { mid[at(i)] = g.middle(i); area[at(i)] = float(g.area(i)); }
    for (auto [to, from] : rim) mid[to] = mid[from], area[to] = area[from];
    each([&](int i, int64_t) { bx[i] = border(i, 1, W); by[i] = border(i, W, 1); });
    for (int f = 0; f < 6; f++) for (int k = 0; k < n; k++) { int a = at(f, n, k), b = at(f, k, n); bx[a] = border(a, 1, W); by[b] = border(b, W, 1); }
  }
  size_t size() const { return size_t(6) * W * W; }
  int at(int f, int x, int y) const { return (f * W + y + 1) * W + x + 1; }
  int at(int64_t i) const { return at(int(i / n / n), int(i % n), int(i / n % n)); }
  // The border between cell i and the one before it along x or y. Flow through it = across * (v[i] - v[j]) + lean * slope of v.
  // Near cube edges cells are slanted: there the line between two middles does not cross their border squarely, and `lean` makes up for it.
  Border border(int i, int step, int beside) const {
    const int j = i - step; V3 d = mid[i] - mid[j], t = (mid[i + beside] - mid[i - beside] + mid[j + beside] - mid[j - beside]) * 0.25, up = unit(mid[i] + mid[j]);
    double far = length(d), wide = length(t); V3 way = d * (1 / far), n = unit(cross(t, up)); double square = dot(way, n); if (square < 0) n = n * -1, square = -square;
    square = std::max(square, 0.5); return {float(wide / (far * square)), (n - way * (1 / square)) * (wide * g.radius)};
  }
  template <class F> void each(F f) const {
#pragma omp parallel for
    for (int r = 0; r < 6 * n; r++) for (int x = 0; x < n; x++) f(at(r / n, x, r % n), int64_t(r) * n + x);
  }
  void close(std::vector<float>& v) const { for (auto [to, from] : rim) v[to] = v[from]; }
  int find(V3 d) const { FacePoint p = locate(d); auto k = [&](double a) { return std::clamp(int((a + 1) * n / 2), 0, n - 1); }; return at(p.face, k(p.a), k(p.b)); }
  // Slope toward east and north, from the four neighbours. Works at cube edges too, because it uses the true places of the cells.
  void slope(const std::vector<float>& v, int i, float& e, float& no) const {
    V3 east = Grid::east(mid[i]), north = Grid::north(mid[i]); double a = 0, b = 0, c = 0, p = 0, q = 0;
    for (int j : {i - 1, i + 1, i - W, i + W}) { V3 d = mid[j] - mid[i]; double x = dot(d, east) * g.radius, y = dot(d, north) * g.radius, h = v[j] - v[i]; a += x * x; b += x * y; c += y * y; p += x * h; q += y * h; }
    double det = a * c - b * b; e = float((p * c - q * b) / det); no = float((q * a - p * b) / det);
  }
  F coarser(const Globe& c, const F& v) const { F out(c.size()); c.each([&](int i, int64_t k) { int f = int(k / c.n / c.n), x = int(k % c.n) * 2, y = int(k / c.n % c.n) * 2; out[i] = (v[at(f, x, y)] + v[at(f, x + 1, y)] + v[at(f, x, y + 1)] + v[at(f, x + 1, y + 1)]) / 4; }); c.close(out); return out; }
  // Solves v / keep - div(spread * grad v) = give, m and years. `spread` may differ from cell to cell; a border takes the harmonic mean.
  void balance(std::vector<float>& v, const std::vector<float>& spread, const std::vector<float>& keep, const std::vector<float>& give, int sweeps) const {
    if (g.level > 0) {  // first guess from a planet with a quarter of the cells
      Globe c(g.planet, g.level - 1); F u = coarser(c, v); c.balance(u, coarser(c, spread), coarser(c, keep), coarser(c, give), sweeps * 2);
      each([&](int i, int64_t k) { v[i] = u[c.at(int(k / n / n), int(k % n) / 2, int(k / n % n) / 2)]; });
    }
    std::vector<float> x(size()), y(size()), one(size()), known(size()); auto mean = [](float a, float b) { return a + b > 0 ? 2 * a * b / (a + b) : 0; };
#pragma omp parallel for
    for (size_t i = size_t(W); i < size(); i++) x[i] = bx[i].across * mean(spread[i], spread[i - 1]), y[i] = by[i].across * mean(spread[i], spread[i - W]);
    each([&](int i, int64_t) { one[i] = 1 / (area[i] / keep[i] + x[i] + x[i + 1] + y[i] + y[i + W]); });
    std::vector<V3> way(size());
    for (int round = 0; round < 4; round++) {
      close(v); each([&](int i, int64_t) { float e, no; slope(v, i, e, no); way[i] = Grid::east(mid[i]) * e + Grid::north(mid[i]) * no; });
      for (auto [to, from] : rim) way[to] = way[from];
      each([&](int i, int64_t) {
        auto lean = [&](const Border& b, int k, float spread_there) { return spread_there * dot(b.lean, (way[i] + way[k]) * 0.5); };
        known[i] = area[i] * give[i] - float(lean(bx[i], i - 1, mean(spread[i], spread[i - 1])) - lean(bx[i + 1], i + 1, mean(spread[i], spread[i + 1])) + lean(by[i], i - W, mean(spread[i], spread[i - W])) - lean(by[i + W], i + W, mean(spread[i], spread[i + W])));
      });
      // Across a cube edge the chessboard does not continue, so there the step is not overshot.
      for (int s = 0; s < 2 * sweeps; s++) {
        close(v); const float push = s < 2 * sweeps - 10 ? 1.95f : 1;
#pragma omp parallel for
        for (int r = 0; r < 6 * n; r++) { int row = at(r / n, 0, r % n); for (int i = row + (r % n + s) % 2; i < row + n; i += 2) v[i] += (r % n == 0 || r % n == n - 1 || i == row || i == row + n - 1 ? 1 : push) * ((known[i] + x[i] * v[i - 1] + x[i + 1] * v[i + 1] + y[i] * v[i - W] + y[i + W] * v[i + W]) * one[i] - v[i]); }
      }
    }
    close(v);
  }
};

V3 turned(V3 p, V3 axis, double angle) { return p * std::cos(angle) + cross(axis, p) * std::sin(angle) + axis * (dot(axis, p) * (1 - std::cos(angle))); }
double vapour(double k) { return std::exp(9.550426 - 5723.265 / k + 3.53068 * std::log(k) - 0.00728332 * k); }  // Pa over ice, Murphy and Koop 2005

// The rock under the ocean. The hot layer at the bottom of the rock thickens until it lets go in a column; the column drains the
// layer round it and builds volcanoes on the crust drifting over it, until it has used its heat up.
struct Volcano { V3 at; float height, age; };
struct Column { V3 at; double left; float power; };
struct Floor { std::vector<Volcano> volcanoes; std::vector<std::pair<V3, float>> heads; std::vector<Column> hot; };  // heads: place and age (million years) of the floods with which columns begin
Floor grow_floor(Planet p) {
  Globe c(p, 0); Floor out; F layer(c.size()); 
  std::vector<Column> columns; const int cells = int(c.g.cells); const double reach = 1.5e6 / c.g.radius;
  c.each([&](int i, int64_t k) { layer[i] = float(0.5 + 0.02 * disturbance(11, int(k / c.n / c.n), k % c.n, k / c.n % c.n)); });
  std::vector<int> all(cells); for (int k = 0; k < cells; k++) all[k] = c.at(k);
  const int STEPS = 900; const double MYR = 1.0;  // one step is a million years
  V3 axis = unit({0.3, 0.2, 1}); std::vector<Volcano>& v = out.volcanoes;
  for (int s = 0; s < STEPS; s++) {
    for (int i : all) layer[i] += float(0.0025 * MYR);
    for (;;) {  // the thickest spot lets go first
      int best = all[0]; for (int i : all) if (layer[i] > layer[best]) best = i;
      if (layer[best] < 1) break;
      double heat = 0; for (int i : all) { double d = std::acos(std::clamp(dot(c.mid[i], c.mid[best]), -1.0, 1.0)); if (d < 2 * reach) { double part = std::exp(-d * d / (reach * reach)); heat += layer[i] * part * c.area[i]; layer[i] -= float(layer[i] * part); } }
      columns.push_back({c.mid[best], 60 + 60 * heat / 7e12, float(heat / 7e12)}); out.heads.push_back({c.mid[best], float((STEPS - s) * MYR)});
    }
    // Columns pull each other in and join, the strong ones from further away. That leaves few and uneven ones.
    for (size_t a = 0; a < columns.size(); a++) for (size_t b = 0; b < columns.size(); b++) if (a != b && columns[a].left > 0 && columns[b].left > 0) {
      Column &p = columns[a], &q = columns[b]; double d = std::acos(std::clamp(dot(p.at, q.at), -1.0, 1.0)); if (d > 4 * reach) continue;
      if (d < 0.15 * reach) { if (p.power < q.power) continue; p.left = (p.left * p.power + q.left * q.power) / (p.power + q.power); p.power += q.power; q.left = -1; continue; }
      p.at = unit(p.at + (q.at - p.at) * (0.008 * MYR * q.power / (1 + p.power) * (reach / d) * (reach / d)));
    }
    // The crust turns as one plate, 3 cm a year, round an axis that wanders because the columns push it.
    V3 push{0, 0, 0}; for (auto& k : columns) push = push + k.at * (k.power * 0.002); axis = unit(axis + push);
    const double angle = 0.03e6 * MYR / c.g.radius;
    for (auto& k : v) k.at = turned(k.at, axis, angle), k.age += float(MYR);
    for (auto& h : out.heads) h.first = turned(h.first, axis, angle);
    for (auto& k : columns) { k.left -= MYR; if (k.left < 0) continue; float grown = float(1800 * k.power * MYR);  // m of height each step
      Volcano* near = nullptr; double best = 80e3 / c.g.radius; for (auto& q : v) if (q.age < 30) { double d = std::acos(std::clamp(dot(q.at, k.at), -1.0, 1.0)); if (d < best) best = d, near = &q; }
      if (near) near->height += grown * float(1 - near->height / 12500); else v.push_back({k.at, 2000 + grown, 0}); }
    std::erase_if(columns, [](const Column& k) { return k.left < 0; });
  }
  for (auto& k : columns) out.hot.push_back(k);
  return out;
}

struct Crack { int first, count; float born; };
struct Stress { float ee, nn, en; };
}  // namespace

void glacia(World& world) {
  const auto begin = std::chrono::steady_clock::now(); auto took = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count(); };
  setvbuf(stdout, nullptr, _IOLBF, 0);
  const Globe c(world.grid.planet, world.grid.level); const Grid& g = c.g; const double R = g.radius, cell = R * M_PI / 2 / c.n; const size_t N = c.size();
  auto save = [&](const char* name, const F& v) { auto f = world.field(name); c.each([&](int i, int64_t k) { f[size_t(k)] = v[i]; }); };
  auto mean = [&](const F& v) { double s = 0, a = 0; for (int64_t k = 0; k < g.cells; k++) { int i = c.at(k); s += double(v[i]) * c.area[i]; a += c.area[i]; } return s / a; };

  // 1. Rock floor, height above the water level.
  Floor floor = grow_floor(g.planet); F bed(N, 0), hot(N, 0);
  auto near = [&](V3 p, double metres, auto f) {  // calls f(cell, distance in m, direction) for the cells within reach
    int i0 = c.find(p); std::vector<int> open{i0}, seen{i0};
    while (!open.empty()) { std::vector<int> next; for (int i : open) for (int j : {i - 1, i + 1, i - c.W, i + c.W}) { int q = c.find(c.mid[j]); if (std::find(seen.begin(), seen.end(), q) == seen.end() && std::acos(std::clamp(dot(c.mid[q], p), -1.0, 1.0)) * R < metres) seen.push_back(q), next.push_back(q); } open = next; }
    for (int i : seen) f(i, std::acos(std::clamp(dot(c.mid[i], p), -1.0, 1.0)) * R);
  };
  c.each([&](int i, int64_t) { for (auto& [p, age] : floor.heads) { double d = std::acos(std::clamp(dot(c.mid[i], p), -1.0, 1.0)) * R, r = 1.1e6; if (d < r) bed[i] += float(5500 * std::pow(1 - d * d / (r * r), 1.5) * std::exp(-age / 300)); }
    for (auto& k : floor.hot) { double d = std::acos(std::clamp(dot(c.mid[i], k.at), -1.0, 1.0)) * R; hot[i] += float(0.35 * k.power * std::exp(-d * d / (2 * 9e4 * 9e4)) + 0.012 * k.power * std::exp(-d * d / (2 * 5e5 * 5e5))); } });
  int islands = 0;
  for (auto& v : floor.volcanoes) { float h = v.height - 350 * std::sqrt(v.age); if (h > 500) near(v.at, h / 0.1, [&](int i, double d) { float t = h - float(d) * 0.1f; if (t > 0) bed[i] = std::max(bed[i], bed[i] * 0.4f + t); }); }
  double shift = mean(bed) + OCEAN; for (float& b : bed) b -= float(shift);
  c.close(bed); c.close(hot);
  printf("floor: %zu columns began, %zu are hot, %zu volcanoes. %.1f s\n", floor.heads.size(), floor.hot.size(), floor.volcanoes.size(), took());

  // 2. Air. Vapour leaves warm ice, spreads and freezes out where it is cold.
  F warmth(N), gain(N), damp(N), source(N), keep(N), spread(N);
  c.each([&](int i, int64_t) { double z = c.mid[i].z; warmth[i] = float(204 - 32 * z * z - 0.0107 * std::max(0.0f, bed[i])); source[i] = float(vapour(warmth[i])); keep[i] = 1; spread[i] = 4e12f; damp[i] = 0.1f; });
  c.close(spread); c.close(damp); c.balance(damp, spread, keep, source, 40);
  c.each([&](int i, int64_t) { gain[i] = 0.05f * (damp[i] - source[i]); });

  // 3. The shell: heat sets its thickness, gain and loss make it flow, rock stops it.
  F thick(N), give(N), east(N), north(N);
  c.each([&](int i, int64_t) {
    V3 m = c.mid[i]; float heat = ROCK_HEAT + hot[i] + TIDE_HEAT * float(0.4 + 1.2 * m.z * m.z + 0.35 * m.y * m.y), still = 567 / heat * std::log(SEA_ICE / warmth[i]);
    // Rock reaches the shell where the water is shallower than the ice is deep.
    float water = -bed[i], rests = std::clamp((still * (1 - FREEBOARD) - water) / 500, 0.0f, 1.0f); spread[i] = bed[i] > still * FREEBOARD ? 0 : SPREAD * (1 - 0.97f * rests);
    thick[i] = still; keep[i] = SETTLE; give[i] = still / SETTLE + gain[i];
  });
  c.close(spread); c.close(thick); c.balance(thick, spread, keep, give, 40);
  c.each([&](int i, int64_t) { thick[i] = std::max(thick[i], 200.0f); float e, n; c.slope(thick, i, e, n); east[i] = -spread[i] * e / thick[i]; north[i] = -spread[i] * n / thick[i]; });
  c.close(thick); c.close(east); c.close(north);
  for (int64_t k = 0; k < g.cells; k++) islands += spread[c.at(k)] == 0;
  printf("level %d: %zu volcanoes, %zu hot spots, rock on %.2f%% of the cells, shell %.0f m on average. %.1f s\n", g.level, floor.volcanoes.size(), floor.hot.size(), 100.0 * islands / g.cells, mean(thick), took());

  // Steady stress: what the flow pulls apart, by Glen's law.
  std::vector<Stress> steady(N);
  c.each([&](int i, int64_t) {
    float ee, en, ne, nn; c.slope(east, i, ee, en); c.slope(north, i, ne, nn); float shear = (en + ne) / 2, size = std::sqrt((ee * ee + nn * nn + ee * nn) + shear * shear) + 1e-12f, s = std::cbrt(size / STIFF) / size;
    steady[i] = {s * (2 * ee + nn) + SWELL, s * (2 * nn + ee) + SWELL, s * shear};
  });

  // 4. Cracks. Everything is carried by the flow; the shell as a whole also slips under the bulge.
  std::vector<Crack> cracks; std::vector<V3> nodes; std::vector<Stress> eased(N, {0, 0, 0});
  auto pull = [&](V3 p, int i, double day, double slip, float& tension, V3& along) {  // greatest tension and the direction square to it
    V3 e = Grid::east(p), n = Grid::north(p); double cs = std::cos(slip), sn = std::sin(slip); auto seen = [&](V3 v) { return V3{cs * v.x - sn * v.y, sn * v.x + cs * v.y, v.z}; };
    V3 a = seen(e), b = seen(n), q = seen(p); double cd = std::cos(day), sd = 3 * std::sin(day) + 3 * SLIP;
    auto form = [&](V3 u, V3 v) { return cd * (3 * u.x * v.x - 1.5 * u.y * v.y - 1.5 * u.z * v.z) + sd * (u.x * v.y + u.y * v.x); };
    double w = form(q, q); const Stress& s = steady[i]; double ee = TIDE * (2 * form(a, a) + 3 * w) + s.ee, nn = TIDE * (2 * form(b, b) + 3 * w) + s.nn, en = TIDE * 2 * form(a, b) + s.en;
    double angle = std::atan2(2 * en, ee - nn) / 2, ce = std::cos(angle), se = std::sin(angle); const Stress& r = eased[i];
    tension = float(((ee + nn) / 2 + std::hypot((ee - nn) / 2, en)) * (1 - std::min(1.0, ce * ce * r.ee + se * se * r.nn + 2 * ce * se * r.en))); along = n * ce - e * se;
  };
  const double step = 4000 / R;  // an hour's run
  auto ease = [&](V3 p, V3 along) {  // a crack takes the tension off its sides, over three times the depth of the shell
    int i0 = c.find(p); V3 e = Grid::east(p), n = Grid::north(p), across = cross(p, along); float a = float(dot(across, e)), b = float(dot(across, n)); const double reach = 3 * thick[i0]; int k = 1 + int(reach / cell);
    int f = i0 / (c.W * c.W), y0 = i0 / c.W % c.W - 1, x0 = i0 % c.W - 1;
    for (int y = std::max(0, y0 - k); y <= std::min(c.n - 1, y0 + k); y++) for (int x = std::max(0, x0 - k); x <= std::min(c.n - 1, x0 + k); x++) {
      int i = c.at(f, x, y); double d = dot(c.mid[i] - p, across) * R, l = dot(c.mid[i] - p, along) * R; if (std::fabs(l) > std::max(cell, reach) || std::fabs(d) > 2.5 * reach + cell / 2) continue;
      float w = float(std::exp(-d * d / (reach * reach + cell * cell / 4)) * std::min(1.0, 4000 / std::max(cell, reach))); Stress& s = eased[i]; s.ee += w * a * a; s.nn += w * b * b; s.en += w * a * b;
    }
  };
  for (int epoch = 0; epoch < EPOCHS; epoch++) {
    const double slip = 2 * M_PI * epoch * EPOCH / TURN;
    // Old cracks freeze shut and hold again; all lines move on.
    c.each([&](int i, int64_t) { eased[i].ee *= 0.8f; eased[i].nn *= 0.8f; eased[i].en *= 0.8f; });
#pragma omp parallel for
    for (size_t k = 0; k < nodes.size(); k++) for (int h = 0; h < 4; h++) { V3& p = nodes[k]; int i = c.find(p); p = unit(p + (Grid::east(p) * east[i] + Grid::north(p) * north[i]) * (EPOCH / 4 / R)); }
    F most(N, 0); auto strength = [&](int64_t k) { return STRENGTH * float(1 + 0.03 * disturbance(77, int(k / c.n / c.n), k % c.n, k / c.n % c.n)); };
    c.each([&](int i, int64_t k) { if (spread[i] == 0) return; for (int d = 0; d < 8; d++) { float t; V3 a; pull(c.mid[i], i, d * M_PI / 4, slip, t, a); most[i] = std::max(most[i], t); } most[i] -= strength(k); });
    std::vector<int64_t> starts; for (int64_t k = 0; k < g.cells; k++) if (most[c.at(k)] > 0) starts.push_back(k);
    std::sort(starts.begin(), starts.end(), [&](int64_t a, int64_t b) { float x = most[c.at(a)], y = most[c.at(b)]; return x != y ? x > y : a < b; });
    size_t before = cracks.size();
    for (int64_t k : starts) {
      int i = c.at(k); double day = 0; float t = 0, best = 0; V3 along, way{};
      for (int d = 0; d < 8; d++) { pull(g.point(k), i, d * M_PI / 4, slip, t, along); if (t > best) best = t, day = d * M_PI / 4, way = along; }
      if (best < strength(k)) continue;
      std::vector<V3> path[2];
      for (int side = 0; side < 2; side++) {
        V3 p = g.point(k), last = way * (side ? -1 : 1); double clock = day; int rest = 0;
        for (int s = 0; s < 900 && rest < 19; s++, clock += 2 * M_PI / 19) {
          int j = c.find(p); if (spread[j] == 0) break;
          pull(p, j, clock, slip, t, along);
          if (t < RUNS) { rest++; continue; }  // it waits for the next tide
          rest = 0; if (dot(along, last) < 0) along = along * -1; if (dot(along, last) < 0.3) along = last;
          p = unit(p + along * step); last = unit(along - p * dot(along, p)); path[side].push_back(p);
        }
      }
      if (path[0].size() + path[1].size() < 8) continue;
      Crack q{int(nodes.size()), 0, float(epoch)}; for (size_t s = path[1].size(); s--;) nodes.push_back(path[1][s]); nodes.push_back(g.point(k)); for (V3 p : path[0]) nodes.push_back(p);
      q.count = int(nodes.size()) - q.first; cracks.push_back(q);
      for (int s = q.first; s + 1 < q.first + q.count; s++) { V3 d = nodes[size_t(s) + 1] - nodes[size_t(s)]; if (length(d) > 0) ease(nodes[size_t(s)], unit(d)); }
    }
    printf("  %6.0f years: %zu cracks, %zu new, %.1f million km. %.1f s\n", (epoch + 1) * EPOCH, cracks.size(), cracks.size() - before, nodes.size() * 4e-6, took());
  }

  // 5. The surface. A ridge grows for 10,000 years; then snow buries it or the dry wind takes it away.
  F top(N), line(N, 0), line_e(N, 0), line_n(N, 0), line_way(N, 0), line_wide(N, 0), age(N), rock(N), cause(N), melt(N, 0), snow(N, 0), tall(N, 0);
  c.each([&](int i, int64_t) { top[i] = spread[i] == 0 ? bed[i] : std::max(thick[i] * FREEBOARD, bed[i] + thick[i]); rock[i] = spread[i] == 0 ? 2 : gain[i] < -0.0005f ? 19 : 18; cause[i] = spread[i] == 0 ? 2 : 18;
    if (thick[i] < 1500 && spread[i] > 0) cause[i] = 19, melt[i] = std::clamp((1500 - thick[i]) / 800, 0.0f, 1.0f);
    snow[i] = gain[i] > 0 ? std::min(60.0f, gain[i] * 3e4f) : 0; });
  F base = top;
  for (auto& q : cracks) {
    const float years = (EPOCHS - q.born) * EPOCH, reach = float(q.count) * 4000;
    for (int s = q.first; s + 1 < q.first + q.count; s++) {
      V3 a = nodes[size_t(s)], b = nodes[size_t(s) + 1], d = b - a; double len = length(d); if (len == 0 || len * R > 20 * cell + 40000) continue;
      const double ends = std::min(s - q.first, q.first + q.count - 1 - s) * 4000.0 / std::max(1.0, reach * 0.15);
      const int i0 = c.find(a); const float grown = 150 * (1 - std::exp(-years / 10000)) * std::min(1.0f, reach / 1.5e6f) * float(std::min(1.0, 0.2 + ends)), left = grown - std::fabs(gain[i0]) * std::max(0.0f, years - 10000) ;
      if (left < 5) continue;
      const float wide = 600 + 10 * left; const int parts = 1 + int(len * R / cell);
      for (int m = 0; m < parts; m++) { V3 p = unit(a + d * ((m + 0.5) / parts)); int i = c.find(p); if (spread[i] == 0) continue;
        tall[i] += left * wide * float(len * R / parts) / c.area[i] * 0.5f;
        if (left > line[i]) { V3 e = Grid::east(c.mid[i]), n = Grid::north(c.mid[i]), u = unit(d); double off = dot(p - c.mid[i], cross(p, u)) * R; V3 x = cross(p, u) * off; line[i] = left; line_e[i] = float(dot(x, e)); line_n[i] = float(dot(x, n)); line_wide[i] = wide; double w = std::atan2(dot(u, n), dot(u, e)) * 180 / M_PI; line_way[i] = float(w < 0 ? w + 180 : w); age[i] = years; } }
    }
  }
  c.each([&](int i, int64_t) { top[i] += std::min(tall[i], 200.0f); if (age[i] == 0) age[i] = EPOCHS * EPOCH; age[i] = std::log2(age[i]); });
  save("ground", top); save("ground_start", bed); save("shell", thick); save("warmth", warmth); save("snow", snow); save("ice_flow_e", east); save("ice_flow_n", north); save("rock", rock); save("cause", cause); save("melt", melt); save("surface_age", age); save("gain", gain);
  save("line_height", line); save("line_e", line_e); save("line_n", line_n); save("line_direction", line_way); save("line_width", line_wide); save("crack_direction", line_way);
  double fastest = 0; c.each([&](int, int64_t) {}); for (int64_t k = 0; k < g.cells; k++) { int i = c.at(k); fastest = std::max(fastest, double(std::hypot(east[i], north[i]))); }
  printf("  flow up to %.1f m/year, loss %.1f mm/year at most, gain %.1f at most. Balance of snow and loss %.2f mm/year. %.1f s\n", fastest, -1e3 * *std::min_element(gain.begin(), gain.end()), 1e3 * *std::max_element(gain.begin(), gain.end()), 1e3 * mean(gain), took());
}
}  // namespace cw

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  cw::World world(argv[1], cw::GLACIA, atoi(argv[2])); cw::glacia(world);
}
