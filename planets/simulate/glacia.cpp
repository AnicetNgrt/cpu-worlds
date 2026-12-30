// Glacia: an ocean under a moving shell of ice. Rules, numbers and sources: rules/glacia.md.
// glacia <data> <level>
#include <omp.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <optional>
#include "../state/tile.hpp"
#include "../state/world.hpp"
namespace cw {
namespace {
constexpr double G = 11.1, YEAR = 3.156e7;
constexpr float OCEAN = 9000, SEA_ICE = 262, FREEBOARD = 0.115f;   // m, K, share of the shell above the water
constexpr float ROCK_HEAT = 0.028f, TIDE_HEAT = 0.010f;            // W/m2
constexpr float SPREAD = 2.5e7f;                                   // m2/year
constexpr float MELTS = 0.103f;                                    // m of ice a year for each W/m2
constexpr double DRAG = 1e5;                                      // Pa: what the foot of resting ice holds
constexpr float LENS = 0.1f;                                       // W/m2 from a hot vent: a pocket of water forms inside the shell and its lid breaks up
constexpr float STIFF = 4.3e-22f;                                  // Glen's A of ice at 192 K, 1/(Pa3 year)
constexpr float TIDE = 11.7e3f, SLIP = 1.4f, SWELL = 4e4f;         // Pa: daily tide; steady pull of the bulge on the slipping shell, in tides; thickening
constexpr float STRENGTH = 1.5e5f, RUNS = 1.0e5f;                  // Pa: a crack starts; a crack keeps running
constexpr double TURN = 5e5;                                       // years for the shell to slip once round
constexpr float EPOCH = 5000; constexpr int EPOCHS = 20;           // years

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

// A double ridge: the tide keeps its crack open in the middle and presses ice out on both sides.
float wide_of(float height) { return height < 15 ? 20 * height : 300 + 13.3f * (height - 15); }  // m, foot to foot
// Height across a double ridge, 0 to 1. x: distance from the crack over half the width. The tide keeps the crack open in the middle and presses ice out on both sides.
float across(float x) { x = std::fabs(x); if (x >= 1) return 0; float s = x < 0.4f ? x / 0.4f : (1 - x) / 0.6f; s = s * s * (3 - 2 * s); return x < 0.4f ? 0.35f + 0.65f * s : s; }
// The same, seen by cells of a certain width: too narrow for them it is one soft hump, with the same amount of ice.
float seen(float metres, float wide, float cell) {
  const float w = std::max(wide, 3 * cell), x = std::fabs(2 * metres / w), hump = x < 1 ? 0.57f * wide / w * (1 + std::cos(3.14159265f * x)) : 0, both = std::clamp(wide / (4 * cell) - 1, 0.0f, 1.0f);
  return both > 0 ? hump + (across(2 * metres / wide) - hump) * both : hump;
}

V3 turned(V3 p, V3 axis, double angle) { return p * std::cos(angle) + cross(axis, p) * std::sin(angle) + axis * (dot(axis, p) * (1 - std::cos(angle))); }
double vapour(double k) { return std::exp(9.550426 - 5723.265 / k + 3.53068 * std::log(k) - 0.00728332 * k); }  // Pa over ice, Murphy and Koop 2005

// The rock under the ocean. The hot layer at the bottom of the rock thickens until it lets go in a column; the column drains the
// layer round it and builds volcanoes on the crust drifting over it, until it has used its heat up.
struct Volcano { V3 at; float height, age, heat; int born; };  // age in million years since its last lava; heat in m of lava in the last million years
struct Column { V3 at; double left; float power; int born; };
struct Floor { std::vector<Volcano> volcanoes, floods; std::vector<Column> hot; int columns = 0; };  // floods: wide low shields of the first ten million years of a column
double apart(V3 a, V3 b) { return std::acos(std::clamp(dot(a, b), -1.0, 1.0)); }
Floor grow_floor(Planet p) {
  Globe c(p, 0); Floor out; F layer(c.size()); const double R = c.g.radius, reach = 1.5e6 / R;
  std::vector<Column> columns; const int cells = int(c.g.cells);
  c.each([&](int i, int64_t k) { layer[i] = float(0.5 + 0.02 * disturbance(11, int(k / c.n / c.n), k % c.n, k / c.n % c.n)); });
  std::vector<int> all(cells); for (int k = 0; k < cells; k++) all[k] = c.at(k);
  const int STEPS = 900;  // of a million years
  V3 axis = unit({0.3, 0.2, 1}); std::vector<Volcano>& v = out.volcanoes;
  for (int s = 0; s < STEPS; s++) {
    for (int i : all) layer[i] += 0.0025f;
    for (;;) {  // the thickest spot lets go first
      int best = all[0]; for (int i : all) if (layer[i] > layer[best]) best = i;
      if (layer[best] < 1) break;
      double heat = 0; for (int i : all) { double d = apart(c.mid[i], c.mid[best]); if (d < 2 * reach) { double part = std::exp(-d * d / (reach * reach)); heat += layer[i] * part * c.area[i]; layer[i] -= float(layer[i] * part); } }
      columns.push_back({c.mid[best], 60 + 60 * heat / 7e12, float(heat / 7e12), s}); out.columns++;
    }
    // Columns pull each other in and join, the strong ones from further away. That leaves few and uneven ones.
    for (size_t a = 0; a < columns.size(); a++) for (size_t b = 0; b < columns.size(); b++) if (a != b && columns[a].left > 0 && columns[b].left > 0) {
      Column &p = columns[a], &q = columns[b]; double d = apart(p.at, q.at); if (d > 4 * reach) continue;
      if (d < 0.15 * reach) { if (p.power < q.power) continue; p.left = (p.left * p.power + q.left * q.power) / (p.power + q.power); p.power += q.power; q.left = -1; continue; }
      p.at = unit(p.at + (q.at - p.at) * (0.008 * q.power / (1 + p.power) * (reach / d) * (reach / d)));
    }
    // The crust turns as one plate, 3 cm a year, round an axis that wanders because the columns push it.
    V3 push{0, 0, 0}; for (auto& k : columns) push = push + k.at * (k.power * 0.002); axis = unit(axis + push);
    for (auto& k : v) k.at = turned(k.at, axis, 0.03e6 / R), k.age++, k.heat *= 0.4f;
    for (auto& f : out.floods) f.at = turned(f.at, axis, 0.03e6 / R), f.age++;
    // Lava comes up where the way from the column is short and little weighs on it. A tall volcano closes its own vents, so the next one starts beside it.
    for (auto& k : columns) {
      k.left--;
      auto erupt = [&](std::vector<Volcano>& v, double far, double wide, float tall, float lava, double same) {
        std::vector<Volcano*> by; for (size_t q = v.size(); q-- && v[q].born > s - 40;) if (length(v[q].at - k.at) < 2 * far / R) by.push_back(&v[q]);  // older ones have drifted out of reach
        auto cost = [&](V3 p) { double w = length(p - k.at) * R / far; for (auto* q : by) { double d = length(p - q->at) * R / wide; w += q->height / tall * std::exp(-d * d); } return w; };
        V3 e = Grid::east(k.at), n = Grid::north(k.at), at = k.at; double low = cost(at), turn = 2.4 * double(v.size());
        for (int ring = 1; ring <= 6; ring++) for (int a = 0; a < 9; a++) { double way = turn + ring + a * M_PI / 4.5; V3 q = unit(k.at + (e * std::cos(way) + n * std::sin(way)) * (ring * far / 6 / R)); if (double w = cost(q); w < low) low = w, at = q; }
        Volcano* near = nullptr; double best = same / R; for (auto* q : by) if (double d = length(q->at - at); d < best) best = d, near = q;
        if (near) near->height += lava, near->age = 0, near->heat += lava; else v.push_back({at, lava, 0, lava, s});
      };
      const float strong = std::sqrt(k.power);
      if (s - k.born < 10) for (int n = 0; n < 6; n++) erupt(out.floods, 7e5 * strong, 2e5, 1500, 1500, 5e4);
      erupt(v, 1.4e5, 6e4, 11000, 3600 * strong, 3e4);
    }
    std::erase_if(columns, [](const Column& k) { return k.left < 0; });
  }
  out.hot = columns; return out;
}

// The shell, seen from far enough for cracks: the same cracks whatever the level of the world.
struct Stress { float ee, nn, en; };
struct Crack { int first, count; float born; };
struct Cracks { std::vector<Crack> all; std::vector<V3> nodes; };  // nodes: every 4 km, carried along by the ice
float principal(const Stress& s) { return (s.ee + s.nn) / 2 + std::hypot((s.ee - s.nn) / 2, s.en); }

// What the flow pulls apart, 1/year, and the stress that takes, Pa, by Glen's law.
void pulled(const Globe& c, const F& east, const F& north, std::vector<Stress>& rate, std::vector<Stress>& stress) {
  c.each([&](int i, int64_t) {
    float ee, en, ne, nn; c.slope(east, i, ee, en); c.slope(north, i, ne, nn); float shear = (en + ne) / 2, size = std::sqrt(ee * ee + nn * nn + ee * nn + shear * shear) + 1e-12f, s = std::cbrt(size / STIFF) / size;
    rate[i] = {ee, nn, shear}; stress[i] = {s * (2 * ee + nn), s * (2 * nn + ee), s * shear};
  });
}

Cracks crack(const Globe& c, const F& thick, const F& east, const F& north, const F& rock) {
  const Grid& g = c.g; const double R = g.radius, cell = R * M_PI / 2 / c.n, step = 4000 / R; const size_t N = c.size();  // step: an hour's run
  Cracks out; auto& nodes = out.nodes; std::vector<Stress> rate(N), steady(N), eased(N, {0, 0, 0}); pulled(c, east, north, rate, steady);
  auto pull = [&](V3 p, int i, double day, double slip, float& tension, V3& along) {  // greatest tension and the direction square to it
    V3 e = Grid::east(p), n = Grid::north(p); double cs = std::cos(slip), sn = std::sin(slip); auto seen = [&](V3 v) { return V3{cs * v.x - sn * v.y, sn * v.x + cs * v.y, v.z}; };
    V3 a = seen(e), b = seen(n), q = seen(p); double cd = std::cos(day), sd = 3 * std::sin(day) + 3 * SLIP;
    auto form = [&](V3 u, V3 v) { return cd * (3 * u.x * v.x - 1.5 * u.y * v.y - 1.5 * u.z * v.z) + sd * (u.x * v.y + u.y * v.x); };
    double w = form(q, q); const Stress& s = steady[i]; double ee = TIDE * (2 * form(a, a) + 3 * w) + s.ee + SWELL, nn = TIDE * (2 * form(b, b) + 3 * w) + s.nn + SWELL, en = TIDE * 2 * form(a, b) + s.en;
    double angle = std::atan2(2 * en, ee - nn) / 2, ce = std::cos(angle), se = std::sin(angle); const Stress& r = eased[i];
    tension = float(((ee + nn) / 2 + std::hypot((ee - nn) / 2, en)) * (1 - std::min(1.0, ce * ce * r.ee + se * se * r.nn + 2 * ce * se * r.en))); along = n * ce - e * se;
  };
  // A crack through the shell takes the tension off its sides, as far away as a tenth of its length.
  auto ease = [&](int first, int count) {
    const double reach = std::max(3.0 * thick[c.find(nodes[size_t(first)])], 0.1 * 4000 * count), wide = std::hypot(reach, cell / 2); const int stride = std::max(1, int(wide / 8000));
    for (int s = first; s + stride < first + count; s += stride) {
      V3 p = nodes[size_t(s)], d = nodes[size_t(s + stride)] - p; if (length(d) == 0) continue;
      V3 across = cross(p, unit(d)); float a = float(dot(across, Grid::east(p))), b = float(dot(across, Grid::north(p)));
      c.around(p, 2 * wide, [&](int i, double m) { float w = float(std::exp(-m * m / (wide * wide)) * stride * 4000 / (wide * 1.77245)); Stress& r = eased[i]; r.ee += w * a * a; r.nn += w * b * b; r.en += w * a * b; });
    }
  };
  for (int epoch = 0; epoch < EPOCHS; epoch++) {
    const double slip = 2 * M_PI * epoch * EPOCH / TURN;
    // Old cracks freeze shut and hold again; all lines move on.
    c.each([&](int i, int64_t) { eased[i].ee *= 0.8f; eased[i].nn *= 0.8f; eased[i].en *= 0.8f; });
#pragma omp parallel for
    for (size_t k = 0; k < nodes.size(); k++) for (int h = 0; h < 4; h++) { V3& p = nodes[k]; int i = c.find(p); p = unit(p + (Grid::east(p) * east[i] + Grid::north(p) * north[i]) * (EPOCH / 4 / R)); }
    F most(N, 0); auto strength = [&](int64_t k) { return STRENGTH * float(1 + 0.03 * disturbance(77, int(k / c.n / c.n), k % c.n, k / c.n % c.n)); };
    c.each([&](int i, int64_t k) { if (rock[i] > 0.5f) return; for (int d = 0; d < 8; d++) { float t; V3 a; pull(c.mid[i], i, d * M_PI / 4, slip, t, a); most[i] = std::max(most[i], t); } most[i] -= strength(k); });
    std::vector<int64_t> starts; for (int64_t k = 0; k < g.cells; k++) if (most[c.at(k)] > 0) starts.push_back(k);
    std::sort(starts.begin(), starts.end(), [&](int64_t a, int64_t b) { float x = most[c.at(a)], y = most[c.at(b)]; return x != y ? x > y : a < b; });
    for (int64_t k : starts) {
      int i = c.at(k); double day = 0; float t = 0, best = 0; V3 along, way{};
      for (int d = 0; d < 8; d++) { pull(g.point(k), i, d * M_PI / 4, slip, t, along); if (t > best) best = t, day = d * M_PI / 4, way = along; }
      if (best < strength(k)) continue;
      std::vector<V3> path[2];
      for (int side = 0; side < 2; side++) {
        V3 p = g.point(k), last = way * (side ? -1 : 1); double clock = day; int rest = 0;
        for (int s = 0; s < 900 && rest < 19; s++, clock += 2 * M_PI / 19) {
          int j = c.find(p); if (rock[j] > 0.5f) break;
          pull(p, j, clock, slip, t, along);
          if (t < RUNS) { rest++; continue; }  // it waits for the next tide
          rest = 0; if (dot(along, last) < 0) along = along * -1; if (dot(along, last) < 0.3) along = last;
          p = unit(p + along * step); last = unit(along - p * dot(along, p)); path[side].push_back(p);
        }
      }
      if (path[0].size() + path[1].size() < 8) { for (int s : {-1, 1}) nodes.push_back(unit(g.point(k) + way * (s * step))); ease(int(nodes.size()) - 2, 2); nodes.resize(nodes.size() - 2); continue; }
      Crack q{int(nodes.size()), 0, float(epoch)}; for (size_t s = path[1].size(); s--;) nodes.push_back(path[1][s]); nodes.push_back(g.point(k)); for (V3 p : path[0]) nodes.push_back(p);
      q.count = int(nodes.size()) - q.first; out.all.push_back(q); ease(q.first, q.count);
    }
  }
  return out;
}
}  // namespace

void glacia(World& world) {
  const auto begin = std::chrono::steady_clock::now(); auto took = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count(); };
  setvbuf(stdout, nullptr, _IOLBF, 0);
  const Globe c(world.grid.planet, world.grid.level); const Grid& g = c.g; const double R = g.radius, cell = R * M_PI / 2 / c.n; const size_t N = c.size();
  auto save = [&](const char* name, const F& v) { auto f = world.field(name); c.each([&](int i, int64_t k) { f[size_t(k)] = v[i]; }); };
  auto mean = [&](const F& v) { double s = 0, a = 0; for (int64_t k = 0; k < g.cells; k++) { int i = c.at(k); s += double(v[i]) * c.area[i]; a += c.area[i]; } return s / a; };

  // 1. Rock floor, height above the water level.
  Floor floor = grow_floor(g.planet); F base(N, 0), bed(N), hot(N, 0), vent(N, 0);  // hot: W/m2 from the wide swell over a column. vent: from its young volcanoes
  c.each([&](int i, int64_t) { for (auto& k : floor.hot) { double d = apart(c.mid[i], k.at) * R; hot[i] += float(0.012 * std::sqrt(k.power) * std::exp(-d * d / (2 * 4e5 * 4e5))); } });
  for (auto& f : floor.floods) c.around(f.at, 2.4e5, [&](int i, double d) { base[i] += float(f.height * std::exp(-f.age / 300) * (1 - d / 2.4e5)); });
  bed = base;
  for (auto& v : floor.volcanoes) {
    const float h = v.height - 350 * std::sqrt(v.age); if (h > 500) c.around(v.at, h / 0.1 + cell, [&](int i, double d) { bed[i] = std::max(bed[i], base[i] + h - float(d) * 0.1f); });
    if (v.heat > 100) c.around(v.at, 2e5, [&](int i, double d) { vent[i] += float(v.heat / 2600 * 0.35 * std::exp(-d * d / (2 * 4.5e4 * 4.5e4))); });
  }
  const float shift = float(mean(bed)) + OCEAN; c.each([&](int i, int64_t) { bed[i] -= shift; }); c.close(bed);
  int near_top = 0, over = 0; for (auto& v : floor.volcanoes) { float top = base[c.find(v.at)] - shift + v.height - 350 * std::sqrt(v.age); near_top += top > -4000; over += top > 500; }
  printf("floor: %d columns began, %zu are hot, %zu volcanoes, %d reach the shell, %d the light. %.1f s\n", floor.columns, floor.hot.size(), floor.volcanoes.size(), near_top, over, took());

  // 2 and 3. Air and shell shape each other: high ice is cold and gains, salty ice is dark, warm and loses.
  F warmth(N), gain(N), damp(N, 0.1f), source(N), keep(N), spread(N), thick(N, 4500), give(N), east(N), north(N), salt(N, 0), wake(N), stones(N), rock(N), top(N), pit(N), relic(N), old;
  auto high = [&](int i) { return rock[i] > 0 ? bed[i] : std::max(thick[i] * FREEBOARD, bed[i] + thick[i]); };
  c.each([&](int i, int64_t) { rock[i] = bed[i] > 4500 * FREEBOARD; });
  for (int round = 0; round < 3; round++) {
    // Vapour leaves warm ice, spreads and freezes out where it is cold.
    c.each([&](int i, int64_t) { double z = c.mid[i].z; warmth[i] = float(204 - 32 * z * z - 0.0107 * (high(i) - 500) + 5 * salt[i]); source[i] = float(vapour(warmth[i])); keep[i] = 1; spread[i] = 4e12f; });
    c.close(spread); c.balance(damp, spread, keep, source);
    c.each([&](int i, int64_t) { gain[i] = 0.022f * (damp[i] - source[i]); });
    // Heat sets the thickness of the shell, gain and loss make it flow, rock stops it.
    c.each([&](int i, int64_t) {
      V3 m = c.mid[i]; float heat = ROCK_HEAT + hot[i] + TIDE_HEAT * float(0.4 + 1.2 * m.z * m.z + 0.35 * m.y * m.y), still = 567 / heat * std::log(SEA_ICE / warmth[i]);
      float rests = std::clamp((still * (1 - FREEBOARD) + bed[i]) / 500, 0.0f, 1.0f); rock[i] = bed[i] > still * FREEBOARD;  // it rests on the floor where the water is shallower than the ice is deep
      spread[i] = rock[i] > 0 ? 0 : SPREAD * std::min(1.0f, thick[i] * thick[i] / 2e7f) * (1 - 0.97f * rests); thick[i] = still; keep[i] = still / (heat * MELTS); give[i] = still / keep[i] + gain[i]; pit[i] = still - 567 / (heat + vent[i]) * std::log(SEA_ICE / warmth[i]);
    });
    c.close(spread); c.close(thick); c.close(rock); c.balance(thick, spread, keep, give);
    c.each([&](int i, int64_t) { thick[i] = std::max(thick[i], 300.0f); float e, n; c.slope(thick, i, e, n); east[i] = -spread[i] * e / thick[i]; north[i] = -spread[i] * n / thick[i]; });
    // Where the ice of each place came from: what it lost on the way, and the rock it passed.
    c.each([&](int i, int64_t) {
      V3 p = c.mid[i]; double years = 0, lost = 0; double snowed = 0; bool bare = true; wake[i] = 1e9f; stones[i] = 0; relic[i] = 0;
      for (int s = 0; s < 400 && years < 2e6; s++) {
        int j = c.find(p); if (rock[j] > 0) { wake[i] = float(years); break; }
        if (rock[j - 1] + rock[j + 1] + rock[j - c.W] + rock[j + c.W] > 0) stones[i] = std::max(stones[i], float(std::exp(-years / 5e5 - snowed)));
        relic[i] = std::max(relic[i], std::clamp(vent[j] / LENS - 1, 0.0f, 1.0f) * float(std::exp(-snowed / 4 - years / 1e6)));
        bare = bare && gain[j] < 0; double fast = std::hypot(east[j], north[j]), t = std::min(0.9 * cell / std::max(fast, 1e-3), 1e5); if (bare) lost -= gain[j] * t; else snowed += std::max(0.0f, gain[j]) * t;
        p = unit(p - (Grid::east(p) * east[j] + Grid::north(p) * north[j]) * (t / R)); years += t;
      }
      salt[i] = float(1 - std::exp(-lost / 1500));
    });
    for (F* v : {&salt, &relic, &stones}) for (int pass = 0; pass < 3; pass++) {  // streaks spread a little to the sides on their way
      c.close(*v); old = *v; c.each([&](int i, int64_t) { (*v)[i] = 0.4f * old[i] + 0.15f * (old[i - 1] + old[i + 1] + old[i - c.W] + old[i + c.W]); });
    }
    // A floating shell has no hold on the water, so it fills a pit only as fast as it stretches: 0.03 m a year for each metre, against 0.04 of melting over a vent. Behind rock the water lies open and freezes again: thickness grows as the root of the time.
    c.each([&](int i, int64_t) { if (rock[i] == 0) thick[i] = std::min(std::max(thick[i] - 0.7f * pit[i], 300.0f), std::max(150.0f, std::sqrt(37.5f * wake[i]))); });
    // Ice that rests on rock slides off until its foot can hold it: 1 bar of drag lets the surface rise as the root of the way to open water.
    std::vector<int> foot(N, -1), dry; for (int64_t k = 0; k < g.cells; k++) { int i = c.at(k); if (thick[i] * (1 - FREEBOARD) + bed[i] < 0) foot[i] = i; else dry.push_back(i); }
    auto far = [&](int i, int j) { return length(c.mid[i] - c.mid[j]) * R; };
    for (bool more = true; more;) {
      more = false; for (auto [to, from] : c.rim) foot[to] = foot[from];
      std::vector<int> next(dry.size());
#pragma omp parallel for reduction(|| : more)
      for (size_t k = 0; k < dry.size(); k++) { int i = dry[k], best = foot[i]; for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) if (int j = foot[i + b * c.W + a]; j >= 0 && (best < 0 || far(i, j) < far(i, best))) best = j; next[k] = best; more = more || best != foot[i]; }
      for (size_t k = 0; k < dry.size(); k++) foot[dry[k]] = next[k];
    }
    for (int i : dry) {
      const int j = foot[i]; const double way = std::max(0.0, far(i, j) - cell / 2); thick[i] = std::min(thick[i], thick[j] * FREEBOARD + float(std::sqrt(2 * DRAG * way / (917 * G))) - bed[i]); rock[i] = thick[i] < 20; if (rock[i] > 0) thick[i] = 0;
    }
    c.close(rock); c.close(thick); c.close(east); c.close(north);
  }
  double islands = mean(rock);
  printf("level %d: rock on %.3f%% of the planet, shell %.0f m on average. %.1f s\n", g.level, 100 * islands, mean(thick), took());

  // 4. Cracks.
  const int far = std::min(g.level, 2); F th = thick, ea = east, no = north, ro = rock; std::vector<Stress> rate(N), stress(N); pulled(c, east, north, rate, stress);
  std::optional<Globe> held; const Globe* w = &c; for (int l = g.level - 1; l >= far; l--) { Globe q(g.planet, l); th = w->coarser(q, th); ea = w->coarser(q, ea); no = w->coarser(q, no); ro = w->coarser(q, ro); held.emplace(std::move(q)); w = &*held; }
  const Cracks cracks = crack(*w, th, ea, no, ro);
  int longest = 0; for (auto& q : cracks.all) longest = std::max(longest, q.count);
  printf("  %zu cracks, %.1f million km, the longest %d km. %.1f s\n", cracks.all.size(), cracks.nodes.size() * 4e-6, longest * 4, took());

  // 5. The surface. A ridge grows for 10,000 years; then snow buries it or the dry wind takes it away.
  F line(N, 0), line_e(N, 0), line_n(N, 0), line_way(N, 0), line_wide(N, 0), age(N, EPOCHS * EPOCH), cause(N), snow(N, 0), tall(N, 0), stain(N, 0), swept(N, 0), rank(N, 0), crevasse(N, 0), split(N, 0), loose(N, 0), grain(N, 0), chaos(N, 0), kind(N);
  std::ofstream lines(world.path("lines"), std::ios::binary);  // each piece of a line that still shows: where it is, its crack, height, width, dirt
  for (auto& q : cracks.all) {
    const float years = (EPOCHS - q.born) * EPOCH, reach = float(q.count) * 4000;
    for (int s = q.first; s + 1 < q.first + q.count; s++) {
      V3 a = cracks.nodes[size_t(s)], b = cracks.nodes[size_t(s) + 1], d = b - a; double len = length(d) * R; if (len == 0 || len > 60000) continue;
      const int i0 = c.find(a); if (rock[i0] > 0) continue; V3 u = unit(d), x = cross(a, u); float xe = float(dot(x, Grid::east(a))), xn = float(dot(x, Grid::north(a)));
      const float ends = float(std::min(1.0, 0.2 + std::min(s - q.first, q.first + q.count - 1 - s) * 4000.0 / (reach * 0.15))), bury = gain[i0] > 0 ? gain[i0] : -0.3f * gain[i0];
      const float grown = 150 * (1 - std::exp(-years / 10000)) * std::min(1.0f, reach / 1.2e6f), left = grown * ends - bury * std::max(0.0f, years - 10000);
      // Where the flow pulls the sides apart, new ice fills the gap. A crack takes up the stretch of the ice it relieves.
      const float open = std::clamp((rate[i0].ee * xe * xe + rate[i0].nn * xn * xn + 2 * rate[i0].en * xe * xn) * years * reach * 0.1f * ends, 0.0f, 30000.0f);
      if (left < 5 && open < 1000) continue;
      const float ridge = wide_of(std::max(left, 0.0f)), wide = ridge + open, dirt = 0.7f * ends * std::min(1.0f, reach / 8e5f) * (gain[i0] > 0 ? std::exp(-gain[i0] * std::max(0.0f, years - 10000) / 4) : 1);  // the working crack presses brine out, 4 km to both sides. Snow buries it later
      const float piece[] = {float(a.x), float(a.y), float(a.z), float(b.x), float(b.y), float(b.z), float(&q - cracks.all.data()), reach, std::max(left, 0.0f), wide, dirt}; lines.write(reinterpret_cast<const char*>(piece), sizeof piece);
      const int parts = 1 + int(len / cell * 1.5), sides = int((wide / 2 + 4000) / cell);
      for (int m = 0; m < parts; m++) for (int k = -sides; k <= sides; k++) {
        V3 p = unit(a + d * ((m + 0.5) / parts) + x * (k * cell / R)); int i = c.find(p); if (rock[i] > 0) continue;
        double off = dot(a - c.mid[i], x) * R, share = std::clamp((wide / 2 + cell / 2 - std::fabs(off)) / std::min(double(wide), cell), 0.0, std::min(1.0, wide / cell)), stained = std::clamp((wide / 2 + 4000 + cell / 2 - std::fabs(off)) / std::min(wide + 8000.0, cell), 0.0, std::min(1.0, (wide + 8000) / cell));
        stain[i] = std::max(stain[i], dirt * float(stained)); if (open > 1000 && share > 0.5) age[i] = std::min(age[i], years / 2);
        if (k) continue;
        tall[i] = std::max(tall[i], std::max(left, 0.0f) * seen(float(off), ridge, float(cell))); swept[i] = std::max(swept[i], float(share) * std::min(1.0f, left / 60));
        if (left > 5 && grown > rank[i]) {  // where two share a cell the greater crack is kept all along, so its line never jumps
          rank[i] = grown; V3 e = Grid::east(c.mid[i]), n = Grid::north(c.mid[i]); V3 to = x * off; double way = std::atan2(dot(u, n), dot(u, e)) * 180 / M_PI; line[i] = left; line_e[i] = float(dot(to, e)); line_n[i] = float(dot(to, n)); line_wide[i] = wide; line_way[i] = float(way < 0 ? way + 180 : way); }
      }
    }
  }
  c.each([&](int i, int64_t) {
    const bool land = rock[i] > 0; const float tension = principal(stress[i]) + 6 * TIDE; const Stress& t = stress[i];
    top[i] = high(i); snow[i] = std::clamp(gain[i] * std::min(3e4f, land ? 1e9f : wake[i]), 0.0f, 60.0f) * std::pow(1 - 0.95f * std::clamp(swept[i], 0.0f, 1.0f), 4.0f); cause[i] = land ? 2 : 18; kind[i] = land ? 2 : gain[i] < 0 ? 19 : 18;
    if (land) { thick[i] = 0; salt[i] = 0; return; }
    if (tension > 1e5f) crevasse[i] = std::min(60.0f, 2 * tension / (917 * float(G))), split[i] = std::fmod(float(std::atan2(2 * t.en, t.ee - t.nn) * 90 / M_PI) + 270, 180.0f);
    // Ice pressed against rock is thrown up; thin ice over hot water melts from inside and freezes again.
    const float squeeze = (t.ee + t.nn) / 2 - std::hypot((t.ee - t.nn) / 2, t.en); tall[i] += std::clamp((-squeeze - 1.5e5f) / 1e5f, 0.0f, 1.0f) * 60;
    const float broken = std::clamp(vent[i] / LENS - 1, 0.0f, 1.0f); if (broken > 0.5f || wake[i] < 6e4f) cause[i] = 19, age[i] = std::min({age[i], wake[i] + 10, broken > 0.5f ? 3000.0f : 1e9f});
    stain[i] = std::max(stain[i], 0.6f * relic[i]); snow[i] *= 1 - 0.95f * broken; chaos[i] = relic[i];
    top[i] += tall[i]; thick[i] += tall[i];
    if (gain[i] < 0) loose[i] = 0.15f * stones[i], grain[i] = 5;
    salt[i] = std::max(salt[i] * 0.7f, stain[i]); });
  c.each([&](int i, int64_t) { age[i] = std::log2(std::max(age[i], 1.0f)); top[i] -= thick[i]; });
  save("ground", top); save("ice", thick); save("ground_start", bed); save("warmth", warmth); save("snow", snow); save("ice_flow_e", east); save("ice_flow_n", north); save("rock", kind); save("cause", cause); save("surface_age", age); save("gain", gain); save("sulphur", salt); save("loose", loose); save("grain", grain); save("crevasse", crevasse); save("crevasse_direction", split);
  save("line_height", line); save("line_e", line_e); save("line_n", line_n); save("line_width", line_wide); save("chaos", chaos); save("crack_direction", line_way);
  double fastest = 0, bands = 0; for (int64_t k = 0; k < g.cells; k++) { int i = c.at(k); fastest = std::max(fastest, double(std::hypot(east[i], north[i]))); bands += line_wide[i] > 3000; }
  printf("  flow up to %.1f m/year, loss %.1f mm/year at most, gain %.1f at most, balance of both %.3f mm/year, bands over 3 km wide in %.1f%% of the cells. %.1f s\n", fastest, -1e3 * *std::min_element(gain.begin(), gain.end()), 1e3 * *std::max_element(gain.begin(), gain.end()), 1e3 * mean(gain), 100 * bands / g.cells, took());
}
}  // namespace cw

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  cw::World world(argv[1], cw::GLACIA, atoi(argv[2])); cw::glacia(world);
}
