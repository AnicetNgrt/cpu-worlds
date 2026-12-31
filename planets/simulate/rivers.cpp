#include "rivers.hpp"
#include <unordered_map>
#include <unordered_set>
#include <omp.h>
#include <algorithm>
#include <bit>
#include <chrono>
#include <complex>
#include <cstdio>
#include <memory>
#include <parallel/algorithm>
#include <queue>
#include <tuple>
#include <type_traits>
#include <vector>
#include "river_rules.hpp"
namespace cw {
namespace {
using namespace river;
using Floats = std::vector<float>;
using I = uint32_t;
constexpr I NONE = ~0u;
constexpr double NO_LAKE = -1e9;
constexpr double CORNER = 0.945;  // neighbours across a corner are met too often on this mesh. With this, water on planes tilted any way runs true on average
constexpr size_t SMALL = 30'000;  // cells that one thread does faster than several can agree on

struct Shape {  // neighbours and distances of the cells of a whole level, or of a square piece of it
  Grid g; bool whole, flat, level_ground = false; Cell corner; int bits; int64_t rows, cells; std::vector<float> px, py, pz, area;
  explicit Shape(Grid grid) : Shape(grid, {0, 0, 0}, 8 + grid.level, 6 * grid.n) {}
  Shape(Grid grid, Cell from, int side_bits) : Shape(grid, from, side_bits, int64_t(1) << side_bits) {}
  Shape(double cell, int side_bits) : g(PELAGOS, 0), whole(false), flat(true), level_ground(true), corner{0, 0, 0}, bits(side_bits), rows(int64_t(1) << side_bits), cells(rows << side_bits), px(cells), py(cells), pz(cells), area(cells, float(cell * cell)) {  // a plain square, y north. The planet is flat there
    g.n = std::llround(1.5707963 * g.radius / cell);
    each([&](I i) { const int64_t x = i & (rows - 1), y = i >> bits; px[i] = float((double(x) + 0.5 + 0.4 * disturbance(101, 0, x, y)) * cell / g.radius), py[i] = float((double(y) + 0.5 + 0.4 * disturbance(201, 0, x, y)) * cell / g.radius); });
  }
  V3 east(I i) const { return level_ground ? V3{1, 0, 0} : Grid::east({px[i], py[i], pz[i]}); }
  V3 north(I i) const { return level_ground ? V3{0, 1, 0} : Grid::north({px[i], py[i], pz[i]}); }
  double dice(uint64_t seed, I i) const { if (level_ground) return disturbance(seed, 0, i & (rows - 1), i >> bits); const Cell c = g.cell(at(i)); return disturbance(seed + uint64_t(g.level), c.face, c.x, c.y); }  // belongs to the cell of the globe
  std::pair<double, double> eastward(I i, double x, double y) const {  // metres to the east and north of a way in cells along the rows and across them
    if (level_ground) return {x * std::sqrt(double(area[i])), y * std::sqrt(double(area[i]))};
    const int64_t last = (int64_t(1) << bits) - 1, u = i & last, v = (i >> bits) & last, face = (i >> bits) - v; auto mid = [&](int64_t a, int64_t b) { return g.middle(at(I((face + b) << bits | a))); };
    if (none(u, v)) return {0, 0};
    const int64_t u0 = u && !none(u - 1, v) ? u - 1 : u, u1 = u < last && !none(u + 1, v) ? u + 1 : u, v0 = v && !none(u, v - 1) ? v - 1 : v, v1 = v < last && !none(u, v + 1) ? v + 1 : v; if (u0 == u1 || v0 == v1) return {0, 0};
    const V3 way = (mid(u1, v) - mid(u0, v)) * (x / double(u1 - u0)) + (mid(u, v1) - mid(u, v0)) * (y / double(v1 - v0)); return {dot(way, east(i)) * g.radius, dot(way, north(i)) * g.radius};
  }
  std::pair<double, double> across(I i, V3 way) const {  // the part of a way that lies along the ground, as metres along the rows of cells and across them. The same place moves the same way on every face
    const int64_t last = (int64_t(1) << bits) - 1, u = i & last, v = (i >> bits) & last, face = (i >> bits) - v; auto mid = [&](int64_t a, int64_t b) { return g.middle(at(I((face + b) << bits | a))); };
    if (none(u, v)) return {0, 0};
    const int64_t u0 = u && !none(u - 1, v) ? u - 1 : u, u1 = u < last && !none(u + 1, v) ? u + 1 : u, v0 = v && !none(u, v - 1) ? v - 1 : v, v1 = v < last && !none(u, v + 1) ? v + 1 : v; if (u0 == u1 || v0 == v1) return {0, 0};
    const V3 x = (mid(u1, v) - mid(u0, v)) * (1 / double(u1 - u0)), y = (mid(u, v1) - mid(u, v0)) * (1 / double(v1 - v0)); const double xx = dot(x, x), xy = dot(x, y), yy = dot(y, y), all = xx * yy - xy * xy, a = dot(way, x), b = dot(way, y), cell = 1.5707963 / double(g.n);
    return all > 0.01 * xx * yy ? std::pair{(a * yy - b * xy) / all * cell, (b * xx - a * xy) / all * cell} : std::pair{0.0, 0.0};
  }
  V3 to_middle(I i) const {  // from the point of a cell to its middle, in radii
    if (level_ground) return {-0.4 * disturbance(101, 0, i & (rows - 1), i >> bits) * std::sqrt(double(area[i])) / g.radius, -0.4 * disturbance(201, 0, i & (rows - 1), i >> bits) * std::sqrt(double(area[i])) / g.radius, 0};
    return g.middle(at(i)) - g.point(at(i));
  }
  bool none(int64_t u, int64_t v) const { if (whole || flat) return false; u += corner.x, v += corner.y; return (u < 0 || u >= g.n) && (v < 0 || v >= g.n); }  // round a corner of the cube a square has no land of its own
  int64_t at(I i) const { return whole ? int64_t(i) : g.index(wrap(g.n, {corner.face, corner.x + int64_t(i & ((I(1) << bits) - 1)), corner.y + int64_t(i >> bits)})); }  // number of the cell in the grid
  double patch(I i, double size, int seed = 401) const {  // -1 to 1, soft patches of this size in metres, each kind turned its own way so that no edges line up
    const double k = g.radius / size, turn = 1 + 2.4 * std::log2(size) + 0.7 * seed, cx = std::cos(turn) * k, cy = std::sin(turn) * k, x = cx * px[i] - cy * py[i], y = cy * px[i] + cx * py[i], z = pz[i] * k; const int64_t a = int64_t(std::floor(x)), b = int64_t(std::floor(y)), c = int64_t(std::floor(z)); double v = 0;
    for (int q = 0; q < 8; q++) { auto w = [](double t, int up) { t = t * t * (3 - 2 * t); return up ? t : 1 - t; }; v += w(x - double(a), q & 1) * w(y - double(b), q >> 1 & 1) * w(z - double(c), q >> 2) * disturbance(uint64_t(seed), c + (q >> 2), a + (q & 1), b + (q >> 1 & 1)); }
    return v;
  }
  double run(I a, I b) const { double x = double(px[a]) - px[b], y = double(py[a]) - py[b], z = double(pz[a]) - pz[b]; return g.radius * std::sqrt(x * x + y * y + z * z); }
 private:
  Shape(Grid grid, Cell from, int side_bits, int64_t all_rows) : g(grid), whole(all_rows == 6 * grid.n), flat((from.x >= 0 && from.x + (int64_t(1) << side_bits) <= grid.n) || (from.y >= 0 && from.y + (int64_t(1) << side_bits) <= grid.n)), corner(from), bits(side_bits), rows(all_rows), cells(rows << bits), px(cells), py(cells), pz(cells), area(cells) {
#pragma omp parallel for
    for (int64_t k = 0; k < cells; k++) { I i = I(k); int64_t c = at(i); V3 p = g.point(c); px[i] = float(p.x), py[i] = float(p.y), pz[i] = float(p.z), area[i] = float(g.area(c)); }
  }
 public:
  void near(I i, I* to) const {  // the 8 neighbours; 0, 2, 4 and 6 share a side with it. One named twice at a cube corner becomes NONE
    int64_t n = int64_t(1) << bits, x = i & (n - 1), y = (i >> bits) & (n - 1);
    if (!whole && !flat) {
      const bool here = none(x, y);
      for (int k = 0; k < 8; k++) { int64_t u = x + Grid::DX[k], v = y + Grid::DY[k]; to[k] = here || u < 0 || v < 0 || u >= n || v >= n || none(u, v) ? NONE : I(v * n + u); } return;
    }
    if (x > 0 && y > 0 && x < n - 1 && y < n - 1) { for (int k = 0; k < 8; k++) to[k] = I(i + Grid::DY[k] * n + Grid::DX[k]); return; }
    if (!whole) { for (int k = 0; k < 8; k++) { int64_t u = x + Grid::DX[k], v = y + Grid::DY[k]; to[k] = u < 0 || v < 0 || u >= n || v >= n ? NONE : I(v * n + u); } return; }
    for (int k = 0; k < 8; k++) to[k] = I(g.neighbour(i, k));
    for (int k = 1; k < 8; k += 2) for (int j = 0; j < 8; j++) if (j != k && to[j] == to[k]) to[k] = NONE;
  }
  template <class F> void each(F f) const {
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < cells; i++) f(I(i));
  }
  template <class F> double total(F f) const {  // the same sum for any number of threads
    std::vector<double> part(rows);
#pragma omp parallel for schedule(static)
    for (int64_t r = 0; r < rows; r++) { double s = 0; for (int64_t i = r << bits; i < (r + 1) << bits; i++) s += f(I(i)); part[r] = s; }
    double s = 0; for (double p : part) s += p; return s;
  }
};

// Cells sorted so that each comes after the one it drains into, layer by layer; the donors of a cell lie side by side.
struct Order {
  std::vector<I> cell, parent, first; std::vector<size_t> layer;  // donors of p: first[p] .. first[p + 1]
  size_t size() const { return cell.size(); }
  void build(const Shape& s, const std::vector<I>& to, std::vector<I> roots) {
    cell = std::move(roots); parent.assign(cell.size(), NONE); first.clear(); layer = {0, cell.size()};
    std::vector<std::vector<I>> found(omp_get_max_threads()), counts(found.size());
    for (size_t a = 0, b = cell.size(); a < b;) {
      int teams = b - a < SMALL ? 1 : int(found.size());
#pragma omp parallel num_threads(teams)
      {
        int t = omp_get_thread_num(); auto& f = found[t]; auto& c = counts[t]; f.clear(), c.clear(); I nb[8];
        for (size_t p = a + (b - a) * t / teams, e = a + (b - a) * (t + 1) / teams; p < e; p++) {
          I i = cell[p]; size_t had = f.size(); s.near(i, nb);
          for (I j : nb) if (j != NONE && to[j] == i && j != i) f.push_back(j);
          c.push_back(I(f.size() - had));
        }
      }
      for (int t = 0; t < teams; t++) { size_t k = 0; for (I c : counts[t]) { first.push_back(I(cell.size() + k)); parent.insert(parent.end(), c, I(first.size() - 1)); k += c; } cell.insert(cell.end(), found[t].begin(), found[t].end()); }
      a = b, b = cell.size(); if (b > a) layer.push_back(b);
    }
    first.push_back(I(cell.size()));
  }
  template <class F> void down(F f) const { for (size_t l = 0; l + 1 < layer.size(); l++) span(layer[l], layer[l + 1], f); }  // from the mouths up into the hills
  template <class F> void up(F f) const { for (size_t l = layer.size() - 1; l-- > 0;) span(layer[l], layer[l + 1], f); }      // the way the water runs
  template <class F> static void span(size_t a, size_t b, F f) {
#pragma omp parallel for schedule(static) if (b - a > SMALL)
    for (size_t p = a; p < b; p++) f(p);
  }
};

// Values of the next finer level: 9, 3, 3 and 1 parts of the four nearest parents, over cube edges too.
Floats finer(const Grid& g, const Floats& v) {
  Grid f(g.planet, g.level + 1); Floats r(size_t(f.cells));
#pragma omp parallel for
  for (int64_t i = 0; i < f.cells; i++) {
    Cell c = f.cell(i); int64_t x = c.x / 2, y = c.y / 2, sx = c.x & 1 ? 1 : -1, sy = c.y & 1 ? 1 : -1;
    auto at = [&](int64_t u, int64_t w) { return double(v[size_t(g.index(wrap(g.n, {c.face, u, w})))]); };
    r[size_t(i)] = float((9 * at(x, y) + 3 * (at(x + sx, y) + at(x, y + sy)) + at(x + sx, y + sy)) / 16);
  }
  return r;
}
Floats coarser(const Grid& g, const Floats& v) {  // mean of four
  Grid c(g.planet, g.level - 1); Floats r(size_t(c.cells));
#pragma omp parallel for
  for (int64_t i = 0; i < c.cells; i++) { Cell q = c.cell(i); int64_t k = g.index({q.face, q.x * 2, q.y * 2}); r[size_t(i)] = float((double(v[k]) + v[k + 1] + v[k + g.n] + v[k + g.n + 1]) / 4); }
  return r;
}

// Solves matrix * x = right side for a symmetric matrix by conjugate gradients, real or complex. diagonal: that of the matrix.
template <class T, class Matrix> std::vector<T> solve(const Shape& s, const std::vector<T>& right, const std::vector<T>& diagonal, Matrix matrix) {
  size_t n = right.size(); std::vector<T> x(n), r = right, h(n), p(n), q(n); using D = std::conditional_t<std::is_same_v<T, float>, double, std::complex<double>>;
  auto product = [&](const std::vector<T>& a, const std::vector<T>& b) {
    double re = s.total([&](I i) { return double(std::real(a[i] * b[i])); });
    if constexpr (std::is_same_v<T, float>) return re; else return D(re, s.total([&](I i) { return double(std::imag(a[i] * b[i])); }));
  };
  s.each([&](I i) { p[i] = h[i] = r[i] / diagonal[i]; });
  D rh = product(r, h); double goal = 2e-3 * std::sqrt(std::abs(rh));
  for (int k = 0; k < 150 && goal > 0; k++) {
    s.each([&](I i) { q[i] = matrix(p, i); });
    T a = T(rh / product(p, q)); s.each([&](I i) { x[i] += a * p[i], r[i] -= a * q[i], h[i] = r[i] / diagonal[i]; });
    D next = product(r, h); if (std::sqrt(std::abs(next)) < goal) break;
    T b = T(next / rh); rh = next; s.each([&](I i) { p[i] = h[i] + b * p[i]; });
  }
  return x;
}
// How far the crust sinks under `weight` (metres of mantle). (reach^4 * laplace^2 + 1) sink = weight, written as one complex
// equation of second order whose imaginary part is the answer.
Floats bend(const Shape& s, const Floats& weight, double gravity) {
  using C = std::complex<float>; size_t n = weight.size(); float l2 = float(bend_reach(gravity) * bend_reach(gravity)); std::vector<C> right(n), diagonal(n);
  s.each([&](I i) { right[i] = weight[i] * s.area[i], diagonal[i] = C(-4 * l2, -s.area[i]); });
  auto x = solve(s, right, diagonal, [&](const std::vector<C>& v, I i) { I nb[8]; s.near(i, nb); C t = diagonal[i] * v[i]; for (int k = 0; k < 8; k += 2) t += l2 * v[nb[k]]; return t; });
  Floats out(n); s.each([&](I i) { out[i] = x[i].imag(); }); return out;
}
// Where a load poured into the sea settles, m3 for each cell. sea: share of the cell under water. take: how readily the load settles there.
Floats cloud(const Shape& s, const Floats& load, const Floats& sea, const Floats& take) {
  float l2 = float(SHELF_RUN * SHELF_RUN); Floats diagonal(load.size());
  auto open = [&](I i, I j) { return l2 * std::min(sea[i], sea[j]); };
  s.each([&](I i) { I nb[8]; s.near(i, nb); float d = std::max(take[i], 0.005f) * s.area[i]; for (int k = 0; k < 8; k += 2) d += open(i, nb[k]); diagonal[i] = d; });
  Floats x = solve(s, load, diagonal, [&](const Floats& v, I i) { I nb[8]; s.near(i, nb); float t = diagonal[i] * v[i]; for (int k = 0; k < 8; k += 2) t -= open(i, nb[k]) * v[nb[k]]; return t; });
  s.each([&](I i) { x[i] = std::max(0.f, x[i] * std::max(take[i], 0.005f) * s.area[i]); });
  double want = s.total([&](I i) { return double(load[i]); }), have = s.total([&](I i) { return double(x[i]); }); if (have > 0) s.each([&](I i) { x[i] *= float(want / have); });
  return x;
}

struct Books { double worn = 0, on_land = 0, in_sea = 0; };  // m3

struct Land {
  Shape s; double gravity, runoff_mean = 1; Books books;
  Floats z, loose, hard, uplift, runoff, load, lake;  // load: m3/year arriving from upstream. lake: water level above the cell
  Floats cut_, laid_, slid_;                          // m, moved here lately
  Floats sinks;                                       // m/year that the river cuts down here, over the last fifty thousand years or so
  std::vector<uint8_t> sea;                           // 1 sea, 2 ground that keeps its height and takes all water that reaches it
  std::vector<I> to, label; Order order; Floats flow;  // flow: m3/year, in the order of `order`
  std::vector<double> waiting;                        // m3 of load that reached the sea or found no room yet
  Floats off;                                         // m from the shore, 1e9 beyond the shelf
  Floats before = Floats(cells());                    // m3 settled in the sea in this step
  Floats inflow, brought, upstream;                   // m3/year of water, m3/year of sand and mud and m2 of land that come in from beyond the edge of a square, or empty
  Floats rock, stack, solid, broken, weak;            // rock: hardness of today's surface. stack: place of height 0 in the pile of beds, m, or empty. solid: 1 where the rock is the same at any depth. broken: strength that cracks have left of the bed there. weak: the same of a hillside
  Floats sound;                                       // how much steeper than usual the hillsides stand here, where the rock has few cracks
  std::vector<Bed> beds;                              // the pile, from below
  Floats drained;                                     // m2 upstream, in order
  Floats storm, wash;                                 // m/year that runs off hills in short storms, also where the ground drinks it further down. wash: m3/year that cuts, in order
  Floats thirst;                                      // m/year that a lake here loses to the air beyond what rains on it
  double wetter = 1;                                  // how much further its rivers fill a lake now than today: the land was shaped in its wettest times
  struct Bowl { I end; float rim; size_t from, to; }; std::vector<Bowl> bowls; std::vector<I> floor;  // closed basins: their end, and their cells from the lowest up
  std::vector<uint8_t> side;                          // of a piece of a world: 1 its own land, 3 its own shelf, 2 land of a piece that its rivers may run into and the shelf that is nobody's, 0 all other. Empty: all is one land
  Floats held;                                        // m, height of ground that stays while water, mud and lakes pass over it, 1e9 where it may move. Empty: all may
  std::vector<I> course, goes;                        // rivers that keep their way because places live from them: their cells from the springs down, and of each cell the next one. A cell without one names itself. Empty: none
  Floats still;                                       // z if no water had moved anything since the crust last bent
  Land(Shape shape, double gravity) : s(std::move(shape)), gravity(gravity) {}
  size_t cells() const { return size_t(s.cells); }
  bool stays(I i) const { return !held.empty() && held[i] < 1e9f; }
  void hold() {
    if (held.empty()) return;
    s.each([&](I i) { if (stays(i)) z[i] = held[i]; });
    // An old river leaves the ground that stays at the height of its bed there, and what lies lower comes nearer only slowly: its floor falls gently at first and then ever more
    struct From { float bed, far; double least() const { return double(bed) - double(far) * far / OLD_RIVER_EASE; } }; std::unordered_map<I, From> from;
    for (const I i : course) {
      if (stays(i)) from[i] = {held[i], 0};
      const auto here = from.find(i); if (here == from.end() || sea[i]) continue; const From f = here->second; const double least = f.least(); if (least <= 0) continue;
      if (!stays(i) && own(i)) z[i] = std::max(z[i], float(least));
      if (const I j = goes[i]; j != i) if (const From next{f.bed, f.far + float(s.run(i, j))}; !from.contains(j) || from[j].least() < next.least()) from[j] = next;
    }
  }
  void take_course(const Floats& next) {
    course.clear(), goes.clear(); if (next.empty()) return;
    goes.resize(cells()); std::vector<I> above(cells()); for (I i = 0; i < cells(); i++) if ((goes[i] = std::bit_cast<I>(next[i])) != i) above[goes[i]]++;
    for (I i = 0; i < cells(); i++) if (goes[i] != i && !above[i]) course.push_back(i);
    for (size_t k = 0; k < course.size(); k++) if (const I j = goes[course[k]]; j != course[k] && !--above[j]) course.push_back(j);
  }
  // Such a river is older than the ranges in its way: where the land rose slowly it cut down as fast. Its floor falls from the spring to the end, but never below the bed at a place further down. It does not cut through more than OLD_RIVER_CUT
  void cut_course(bool tell = false) {
    if (course.empty()) return;
    std::unordered_map<I, float> least, floor, most; double deepest = 0, over = 0; size_t cut = 0, left = 0;  // most: the deepest cut on this stretch
    for (size_t k = course.size(); k-- > 0;) { const I i = course[k], j = goes[i]; least[i] = stays(i) ? held[i] : j == i || sea[i] ? -1e9f : least[j] + float(OLD_RIVER_FALL * s.run(i, j)), floor[i] = z[i], most[i] = 0; }
    for (const I i : course) { float& f = floor[i]; f = std::min(z[i], std::max(f, least[i])); most[i] = f < z[i] ? std::max(z[i] - f, most[i]) : 0; if (const I j = goes[i]; j != i) floor[j] = std::min(floor[j], f - float(OLD_RIVER_FALL * s.run(i, j))), most[j] = std::max(most[j], most[i]); }
    for (size_t k = course.size(); k-- > 0;) if (const I i = course[k], j = goes[i]; j != i && floor[i] < z[i] && floor[j] < z[j]) most[i] = std::max(most[i], most[j]);
    for (const I i : course) if (!sea[i] && !stays(i) && own(i) && floor[i] < z[i]) { if (most[i] > OLD_RIVER_CUT) { left++, over = std::max(over, double(most[i])); continue; } cut++, deepest = std::max(deepest, double(z[i] - floor[i])), z[i] = std::max(0.5f, floor[i]); }
    if (tell) printf("  old rivers: %zu cells, %zu cut in, %.0f m at most; %zu left where a range stands %.0f m above them\n", course.size(), cut, deepest, left, over);
  }
  // Where the new land gives such a river hardly any water it has lost its head, and it begins further down
  void lose_heads() {
    if (course.empty()) return;
    const Floats high = z; cut_course(), drain(), gather_flow(); z = high; std::vector<uint8_t> fed(cells()); Floats has(cells()); for (size_t p = 0; p < order.size(); p++) has[order.cell[p]] = float(flow[p] / YEAR);
    std::erase_if(course, [&](I i) { const I j = goes[i]; if (!fed[i] && has[i] < OLD_RIVER_LEAST) { goes[i] = i; return true; } fed[j] = 1; return false; });
  }
  void keep_course() {  // it fills the small hollows of its bed
    for (size_t k = course.size(); k-- > 0;) if (const I i = course[k], j = goes[i]; j != i && !sea[i] && !stays(i) && own(i) && z[i] <= top(j) && z[i] > top(j) - OLD_RIVER_FILL) z[i] = float(top(j)) + 0.01f;
  }
  // The river of a place left it at the height of its bed when the place was built: from each hollow there it runs over where a lake would, and has cut its way down on to lower land
  void open_ways(const Floats& moves) {
    drain(); if (held.empty()) return;
    const auto near_place = [&](I i) { return moves[i] * PLACE_SIDE < 1; }; const Floats today = lake; drain(true);
    std::vector<I> pits; for (I i = 0; i < cells(); i++) if (near_place(i) && own(i) && !sea[i] && lake[i] > z[i]) { I nb[8]; s.near(i, nb); bool lowest = true; for (I j : nb) lowest &= j == NONE || top(j) > z[i] || (top(j) == z[i] && j > i); if (lowest) pits.push_back(i); }
    std::sort(pits.begin(), pits.end(), [&](I a, I b) { return std::tie(z[a], a) < std::tie(z[b], b); });
    for (const I pit : pits) {
      float bed = z[pit]; for (I i = pit; to[i] != i;) {
        const I j = to[i]; bed = std::max(0.1f, bed - float(2e-5 * s.run(i, j))), i = j; if (sea[i] || (!near_place(i) && std::max(z[i], today[i]) < bed)) break;
        if (z[i] > bed) { if (stays(i)) bed = z[i]; else z[i] = bed; }
      }
    }
    drain();
  }

  void flood_sea(bool first) {  // the sea reaches every cell below its level that touches it
    if (first) { sea.assign(cells(), 0); s.each([&](I i) { sea[i] = z[i] < -1500; }); }
    s.each([&](I i) { if (sea[i] == 1 && z[i] > 0) sea[i] = 0; });
    std::vector<I> edge;
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < s.cells; i++) if (!sea[i] && z[i] <= 0) {
      I nb[8]; s.near(I(i), nb); bool wet = false; for (I j : nb) wet |= j != NONE && sea[j] && z[j] <= 0;
      if (wet)
#pragma omp critical
        edge.push_back(I(i));
    }
    for (I i : edge) sea[i] = 1;
    while (!edge.empty()) { I i = edge.back(), nb[8]; edge.pop_back(); s.near(i, nb); for (I j : nb) if (j != NONE && !sea[j] && z[j] <= 0) { sea[j] = 1; edge.push_back(j); } }
  }
  // May water run from i to j? The border of a piece is a watershed; only the rivers that it was cut at cross it, from the upper piece into the lower one
  bool own(I i) const { return side.empty() || side[i] & 1; }
  bool may(I i, I j) const { return side.empty() || sea[j] == 1 || (own(i) ? side[j] != 0 : side[j] != 1 && (side[j] != 3 || side[i] == 2)); }
  double top(I i) const { return sea[i] == 1 ? 0.0 : double(z[i]); }

  std::vector<I> mouths() const {  // sea cells that touch land, and land cells without a way down
    std::vector<I> r;
#pragma omp parallel
    {
      std::vector<I> mine;
#pragma omp for schedule(static) nowait
      for (int64_t i = 0; i < s.cells; i++) {
        if (!sea[i]) { if (to[i] == I(i)) mine.push_back(I(i)); continue; }
        I nb[8]; s.near(I(i), nb); for (I j : nb) if (j != NONE && !sea[j]) { mine.push_back(I(i)); break; }
      }
#pragma omp critical
      r.insert(r.end(), mine.begin(), mine.end());
    }
    std::sort(r.begin(), r.end()); return r;
  }

  // Every land cell gets the neighbour its water runs to. Hollows overflow at their lowest pass, found on the graph of basins.
  void drain(bool all_spill = false) {
    bowls.clear(), floor.clear(); to.resize(cells()); label.resize(cells()); lake.assign(cells(), float(NO_LAKE));
    s.each([&](I i) {
      to[i] = i; if (sea[i]) return;
      I nb[8]; s.near(i, nb); double best = 0;
      for (int k = 0; k < 8; k++) if (I j = nb[k]; j != NONE && may(i, j)) { double fall = z[i] - top(j); if (fall > 0 && (fall *= (k & 1 ? CORNER : 1) / s.run(i, j)) > best) best = fall, to[i] = j; }
    });
    for (const I i : course) if (const I j = goes[i]; j != i && !sea[i] && may(i, j) && top(j) <= z[i]) to[i] = j;
    std::vector<I> roots = mouths(); order.build(s, to, roots);
    std::vector<I> pit{NONE}, mark(order.size());
    for (size_t p = 0; p < order.layer[1]; p++) if (I i = order.cell[p]; sea[i]) mark[p] = 0; else mark[p] = I(pit.size()), pit.push_back(i);
    if (pit.size() == 1) return;
    s.each([&](I i) { if (sea[i]) label[i] = 0; });
    order.down([&](size_t p) { if (order.parent[p] != NONE) mark[p] = mark[order.parent[p]]; label[order.cell[p]] = mark[p]; });
    struct Pass { I a, b, open; float h; I i, j; bool operator<(const Pass& o) const { return std::tie(a, b, open, h, i, j) < std::tie(o.a, o.b, o.open, o.h, o.i, o.j); } };  // open: 1 water may run from a to b, 2 from b to a; 4 and 8: the same, but over the border of the piece, only for a hollow without any other way out
    const auto leaves = [&](I i, I j) { return !side.empty() && !may(i, j) && own(i) == own(pit[label[i]]) && side[i] != 0; };
    const auto spills = [&](I i, I j) { return side.empty() || (may(i, j) && own(i) == own(pit[label[i]])); };  // the way from the bottom to the pass must not cross a border either
    std::vector<Pass> pass;
#pragma omp parallel
    {
      std::vector<Pass> mine;
#pragma omp for schedule(static) nowait
      for (int64_t c = 0; c < s.cells; c++) {
        I i = I(c), nb[8]; if (sea[i]) continue; s.near(i, nb);
        for (I j : nb) if (j != NONE && (j > i || sea[j]) && label[i] != label[j]) { float h = float(std::max(top(i), top(j))); const I there = !label[i] ? 0 : spills(i, j) ? 1 : leaves(i, j) ? 4 : 0, back = !label[j] ? 0 : spills(j, i) ? 1 : leaves(j, i) ? 4 : 0; if (label[i] < label[j]) mine.push_back({label[i], label[j], there | back << 1, h, i, j}); else mine.push_back({label[j], label[i], back | there << 1, h, j, i}); }
      }
#pragma omp critical
      pass.insert(pass.end(), mine.begin(), mine.end());
    }
    __gnu_parallel::sort(pass.begin(), pass.end());
    pass.erase(std::unique(pass.begin(), pass.end(), [](const Pass& x, const Pass& y) { return x.a == y.a && x.b == y.b && x.open == y.open; }), pass.end());
    std::vector<I> at(pit.size() + 1), edges(pass.size() * 2);
    for (auto& p : pass) at[p.a]++, at[p.b]++;
    I sum = 0; for (I& a : at) { I c = a; a = sum; sum += c; }
    { std::vector<I> fill = at; for (I e = 0; e < pass.size(); e++) edges[fill[pass[e].a]++] = e, edges[fill[pass[e].b]++] = e; }
    using Q = std::pair<float, uint64_t>; std::priority_queue<Q, std::vector<Q>, std::greater<>> open;  // height, then edge and side
    std::vector<float> level(pit.size(), float(NO_LAKE)); std::vector<I> way(pit.size(), NONE); std::vector<uint8_t> done(pit.size()); std::vector<I> reached;
    I ways = 1;  // 1: only allowed ones, 5: over the border too
    auto reach = [&](I b) { done[b] = 1; for (I k = at[b]; k < at[b + 1]; k++) { const Pass& p = pass[edges[k]]; I o = p.a == b ? p.b : p.a; if (!done[o] && (p.open & (o == p.a ? ways : ways << 1))) open.push({p.h, uint64_t(edges[k]) << 1 | (o == p.b)}); } };
    auto spread = [&] { while (!open.empty()) { auto [h, e] = open.top(); open.pop(); const Pass& p = pass[e >> 1]; I b = e & 1 ? p.b : p.a, from = e & 1 ? p.a : p.b; if (done[b]) continue; way[b] = I(e >> 1); level[b] = std::max(h, level[from]); reached.push_back(b); reach(b); } };
    reach(0); spread();
    if (!side.empty()) { ways = 5; for (I b = 0; b < pit.size(); b++) if (done[b]) reach(b); spread(); }
    std::vector<I> shut; for (I b = 1; b < pit.size(); b++) if (!done[b]) shut.push_back(b);
    std::sort(shut.begin(), shut.end(), [&](I a, I b) { return std::tie(z[pit[a]], a) < std::tie(z[pit[b]], b); });
    for (I low : shut) {  // land that no sea can be reached from: the lowest hollow keeps the water
      if (done[low]) continue;
      float rim = 1e9f; for (I k = at[low]; k < at[low + 1]; k++) rim = std::min(rim, pass[edges[k]].h);
      if (rim < 1e9f) level[low] = rim, reached.push_back(low);
      reach(low), spread();
    }
    if (!all_spill) dry_up(pit, level, reached, [&](I b) { const Pass& p = pass[way[b]]; return p.a == b ? p.b : p.a; }, [&](I b) { return pass[way[b]].h; }, way);
#pragma omp parallel for schedule(dynamic, 256)
    for (I b = 1; b < pit.size(); b++) if (way[b] != NONE) {  // turn the path from the pass to the bottom around
      const Pass& p = pass[way[b]]; I c = p.a == b ? p.i : p.j, next = p.a == b ? p.j : p.i;
      for (;;) { I old = to[c]; to[c] = next; if (c == pit[b]) break; next = c, c = old; }
    }
    s.each([&](I i) { if (!sea[i] && label[i] && z[i] < level[label[i]]) lake[i] = level[label[i]]; });
    order.build(s, to, mouths());
  }

  // Lakes that lose more to the air than reaches them never overflow: their basin stays closed. pit, level, way: lowest cell, water
  // level and way out of each basin, in the order `reached`, downstream first. next: the basin it spills into. pass: how high its way out is.
  template <class Next, class Height> void dry_up(const std::vector<I>& pit, std::vector<float>& level, const std::vector<I>& reached, Next next, Height pass, std::vector<I>& way) {
    if (thirst.empty()) return;
    std::vector<std::vector<I>> parts{size_t(omp_get_max_threads())};
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < s.cells; i++) if (!sea[i] && label[i] && z[i] < level[label[i]]) parts[size_t(omp_get_thread_num())].push_back(I(i));
    for (auto& p : parts) floor.insert(floor.end(), p.begin(), p.end());
    __gnu_parallel::sort(floor.begin(), floor.end(), [&](I a, I b) { return std::tie(label[a], z[a], a) < std::tie(label[b], z[b], b); });
    std::vector<size_t> at(pit.size() + 1); for (I i : floor) at[label[i] + 1]++; for (size_t b = 1; b < at.size(); b++) at[b] += at[b - 1];
    gather_flow(); std::vector<double> in(pit.size()), basin(pit.size()); for (size_t p = 0; p < order.layer[1]; p++) if (I i = order.cell[p]; !sea[i]) in[label[i]] = flow[p], basin[label[i]] = drained[p];
    std::vector<double> room(pit.size()), wide(pit.size());  // m3 and m2 of each hollow up to its way out, with the smaller ones behind it
    for (size_t k = reached.size(); k-- > 0;) {
      I b = reached[k]; double lost = 0, had = in[b], full = 0; if (way[b] != NONE) {
        const double high = pass(b); for (size_t c = at[b]; c < at[b + 1] && z[floor[c]] < high; c++) room[b] += s.area[floor[c]] * (high - z[floor[c]]), wide[b] += s.area[floor[c]];
        if (const I n = next(b); way[n] != NONE && pass(n) > high) room[n] += room[b] + wide[b] * (pass(n) - high), wide[n] += wide[b];
        if (room[b] < SMALL_LAKE * SHALLOW && !stays(pit[b])) { in[next(b)] += had, basin[next(b)] += basin[b]; continue; }  // full of mud after some thousand years, in dry land too
      }
      size_t c = at[b]; for (; c < at[b + 1] && lost <= had; c++) lost += std::max(0.f, thirst[floor[c]]) * s.area[floor[c]] / wetter, full += s.area[floor[c]];
      if (way[b] != NONE && lost > had && full > WIDEST_END * basin[b]) { in[next(b)] += had, basin[next(b)] += basin[b]; continue; }  // it stood full in wet ages, and its river has cut a way out since
      if (at[b] < at[b + 1] && (lost > had || way[b] == NONE)) { bowls.push_back({pit[b], level[b], at[b], at[b + 1]}); way[b] = NONE, level[b] = z[floor[c - (lost > had && c > at[b] + 1 ? 2 : 1)]]; } else if (way[b] != NONE) in[next(b)] += had - lost, basin[next(b)] += basin[b];
    }
    for (I b : reached) if (way[b] != NONE) level[b] = std::max(pass(b), level[next(b)]);
  }
  // What a river brings to the end of a closed basin fills it flat from the bottom.
  void fill_bowls() {
#pragma omp parallel for schedule(dynamic, 16)
    for (size_t k = 0; k < bowls.size(); k++) {
      const Bowl& b = bowls[k]; double left = waiting[b.end], a = 0; size_t c = b.from; if (left <= 0) continue;
      std::sort(floor.begin() + long(b.from), floor.begin() + long(b.to), [&](I x, I y) { return std::tie(z[x], x) < std::tie(z[y], y); });
      double top = z[floor[c]];
      while (left > 0 && c < b.to) {  // the flat bottom rises to the next higher cell and takes it in
        a += s.area[floor[c++]]; double next = std::max(top, double(c < b.to ? z[floor[c]] : b.rim)), need = a * (next - top);
        if (need > left) top += left / a, left = 0; else top = next, left -= need;
      }
      double laid = 0; for (size_t j = b.from; j < c; j++) { I i = floor[j]; float h = float(std::max(0.0, top - z[i])); z[i] += h, loose[i] += h, laid_[i] += h, before[i] = float(h * s.area[i]), laid += before[i]; }
      waiting[b.end] = std::max(0.0, waiting[b.end] - laid);
    }
    books.on_land += s.total([&](I i) { double v = sea[i] ? 0 : before[i]; if (!sea[i]) before[i] = 0; return v; });
  }

  void gather_flow() {
    flow.resize(order.size()), wash.resize(order.size()), drained.resize(order.size());
    order.up([&](size_t p) {
      I i = order.cell[p]; double q = sea[i] ? 0 : double(runoff[i]) * s.area[i] + (inflow.empty() ? 0 : inflow[i]), a = sea[i] ? 0 : s.area[i] + (upstream.empty() ? 0 : upstream[i]); for (I c = order.first[p]; c < order.first[p + 1]; c++) q += flow[c], a += drained[c];
      flow[p] = float(q), drained[p] = float(a), wash[p] = float(storm.empty() ? q : q + storm[i] * std::min(a, STORM_REACH));
    });
  }

  // Hard and soft beds, each a few cells thick at least: ledges and scarps where the slope cuts across them, long even slopes along them. And landslides: a hillside that gave
  // way lies far below its steepest angle until rivers have cut its foot again.
  void lay_bare(int step, double cell) {
    weak.resize(cells());  // rock with few cracks stands steeper and wears slower than the same bed a hill further on: peaks there, saddles between
    if (sound.empty()) { sound.resize(cells()); s.each([&](I i) { double v = 0; for (const auto& [size, much] : {std::pair{6000, 0.6}, {2000, 0.6}, {600, 0.8}, {200, 0.8}}) if (size > 8 * cell || size > 1000) v += much * s.patch(i, size, 901 + size); sound[i] = float(std::exp(v)); }); }
    s.each([&](I i) {
      const double slid = std::max(std::clamp((s.patch(i, 900, 600 + step) - 0.4) / 0.2, 0.0, 1.0), std::clamp((s.patch(i, 2300, 800 + step) - 0.5) / 0.15, 0.0, 1.0)); weak[i] = float((weak[i] > 0 ? weak[i] + 0.12 * (1 - weak[i]) : 1) * (1 - 0.35 * std::min(1.0, 60 / cell) * slid));
      if (stack.empty()) return;
      const double now = double(stack[i]) + z[i]; double v = 0; for (int k = 0; k < 4; k++) { const double thick = 35 << 2 * k; if (thick < 0.9 * cell) continue; const double t = now / thick; const int64_t n = int64_t(std::floor(t)); v += disturbance(uint64_t(700 + k), 0, n, 0) * std::min(1.0, 6 * std::min(t - double(n), double(n) + 1 - t)); }
      hard[i] = float(std::clamp(0.3 * std::log(sound[i]) + (solid.empty() || solid[i] < 0.5f ? bed_hardness(beds, now, std::min(0.5 * cell, STEP_HIGH)) * broken[i] : rock[i]) + 0.12 * even_in(cell) * v, 0.02, 1.0));
    });
  }

  // A river swings from side to side and cuts the foot of its hills away: wide floors of gravel in soft rock, gorges in hard rock. Only where the floor is wider than a cell.
  // Toward its sides the floor bends up into the wall: fans of side streams and rubble from the slopes lie there, here more, there less. A side valley has a floor of its own size.
  // high, firm: mean height, m, and mean hardness of the land around. Rubble lies only where higher ground stands beside the floor.
  void widen(const Floats& high, const Floats& firm) {
    struct Reach { I i; float far; I from; bool operator<(const Reach& o) const { return std::tie(i, far, from) < std::tie(o.i, o.far, o.from); } };
    std::vector<Reach> open, found; Floats half(cells()), near(cells(), 1e9f); std::vector<I> river(cells(), NONE); const Floats bed = z; std::vector<std::vector<Reach>> part{size_t(omp_get_max_threads())};
    auto collect = [&] { found.clear(); for (auto& p : part) found.insert(found.end(), p.begin(), p.end()), p.clear(); };
    Order::span(0, order.size(), [&](size_t p) { const I i = order.cell[p]; if (sea[i] || drained[p] < 1e6) return; const double w = floor_width(drained[p], firm[i]) / 2 * GORGE / (GORGE + (sinks.empty() ? 0 : sinks[i])) * std::exp(0.6 * s.patch(i, 2600, 78)); if (w * w * 6 > s.area[i]) half[i] = float(w), near[i] = 0, river[i] = i, part[size_t(omp_get_thread_num())].push_back({i, 0, i}); });
    collect(); open.swap(found);
    while (!open.empty()) {  // the nearest river, measured in widths of its floor, handed on from cell to cell. The same for any number of threads
#pragma omp parallel for schedule(static)
      for (size_t k = 0; k < open.size(); k++) {
        const Reach r = open[k]; I nb[8]; s.near(r.i, nb);
        for (I j : nb) if (j != NONE && !sea[j]) if (const float far = float(s.run(r.from, j) / half[r.from] * (1 + 0.45 * s.patch(j, 6 * half[r.from] + 200, 79))); far < 1.7f && std::tie(far, r.from) < std::tie(near[j], river[j])) part[size_t(omp_get_thread_num())].push_back({j, far, r.from});
      }
      collect(); __gnu_parallel::sort(found.begin(), found.end()); found.erase(std::unique(found.begin(), found.end(), [](const Reach& a, const Reach& b) { return a.i == b.i; }), found.end());
#pragma omp parallel for schedule(static)
      for (size_t k = 0; k < found.size(); k++) near[found[k].i] = found[k].far, river[found[k].i] = found[k].from;
      open.swap(found);
    }
    s.each([&](I i) {
      const I from = river[i]; if (from == NONE || from == i) return;
      const double run = s.run(from, i), w = half[from], fan = 0.5 + 0.5 * s.patch(i, 700, 77), side = std::max(0.0, run / w - 0.8 + 0.6 * fan), foot = w * FOOT * (0.6 + 0.8 * fan) * side * side, to_ = bed[from] + FLOOR_SLOPE * run + foot;
      if (z[i] > to_) z[i] = float(to_), loose[i] = std::max(loose[i], 10.f);
      else if (half[i] == 0 && lake[i] <= z[i] && z[i] > bed[from] - 5) { const float more = float(std::clamp(std::min(to_, double(high[i])) - z[i], 0.0, 1e4) * 0.5); z[i] += more, loose[i] += more; }
    });
  }

  // A river has cut through what lies across it: its bed falls all the way, without the steps and flats that slides and mud leave. It is only cut lower, never filled.
  void even_out(double cell) {
    const size_t m = order.size(); std::vector<I> main(m, NONE); Floats h(m), next(m); const auto runs = [&](size_t p) { return order.parent[p] != NONE && !sea[order.cell[p]] && lake[order.cell[p]] <= z[order.cell[p]] && drained[p] > 30 * cell * cell; };
    order.up([&](size_t p) { const I i = order.cell[p]; h[p] = float(std::max(top(i), double(lake[i]))); for (I c = order.first[p]; c < order.first[p + 1]; c++) { if (main[p] == NONE || drained[c] > drained[main[p]]) main[p] = c; if (runs(p) && runs(c)) h[p] = std::min(h[p], h[c]); } });
    order.down([&](size_t p) { if (runs(p)) h[p] = std::max(h[p], h[order.parent[p]]); });  // but not below the water it runs into
    for (int round = 0; round < 60; round++) {
      Order::span(0, m, [&](size_t p) { next[p] = h[p]; const I c = main[p], q = order.parent[p]; if (!runs(p) || c == NONE || !runs(c)) return; const double a = s.run(order.cell[p], order.cell[q]), b = s.run(order.cell[c], order.cell[p]); next[p] = float(std::min(double(h[p]), (h[q] * b + h[c] * a) / (a + b))); });
      h.swap(next);
    }
    Order::span(0, m, [&](size_t p) { if (const I i = order.cell[p]; runs(p) && h[p] < z[i]) { loose[i] = std::max(0.f, loose[i] - (z[i] - h[p])); cut_[i] += z[i] - h[p]; z[i] = h[p]; } });
  }

  // One step of rivers and slopes. Heights are solved for the end of the step, the load they carry in two rounds.
  void wear_down(double years) {
    size_t m = order.size();
    std::vector<float> old(m), now(m), water(m), run(m), speed(m), rest(m), in(m), out(m);
    Order::span(0, m, [&](size_t p) {
      I i = order.cell[p]; old[p] = now[p] = z[i]; water[p] = sea[i] == 1 ? 0 : lake[i]; in[p] = float(load[i] * years);
      run[p] = order.parent[p] == NONE ? 1 : float(s.run(i, order.cell[order.parent[p]]));
      speed[p] = float(wear_covered(hard[i], loose[i], gravity) * bundled(wash[p], hard[i])); rest[p] = float(rest_slope(hard[i], loose[i], run[p]) * (weak.empty() ? 1 : weak[i] * sound[i]) * gully_rest(drained[p], s.area[i]));
    });
    for (int round = 0; round < 2; round++) {
      order.down([&](size_t p) {
        I q = order.parent[p], i = order.cell[p]; if (q == NONE || old[p] < water[p] || stays(i)) return;
        double laid = drop_share(s.area[i], std::max(wash[p], 1.f), runoff_mean) * in[p] / s.area[i];
        now[p] = float(cut(old[p], std::max(now[q], water[q]), run[p], speed[p], std::max(wash[p], 1.f), years, laid, rest[p], fan_slope(drained[p])));
      });
      order.up([&](size_t p) {  // what came in and was not laid down goes on; nothing is lost
        I i = order.cell[p]; double sum = sea[i] ? 0 : waiting[i] + (brought.empty() ? 0 : brought[i] * years); for (I c = order.first[p]; c < order.first[p + 1]; c++) sum += out[c];
        in[p] = float(sum); if (sea[i]) { out[p] = 0; return; }
        double a = s.area[i], most = old[p] + sum / a;
        if (order.parent[p] == NONE) { out[p] = 0; return; }
        if (stays(i)) { out[p] = float(sum); return; }
        if (old[p] < water[p]) now[p] = float(std::min(double(water[p]), most));
        else if (now[p] > most) now[p] = float(most);
        out[p] = float(std::max(0.0, sum + (double(old[p]) - now[p]) * a));
      });
    }
    double worn = 0, laid = 0; sinks.resize(cells()); const float lately = float(1 - std::exp(-years / 5e4));
    Order::span(0, m, [&](size_t p) {
      I i = order.cell[p]; load[i] = float(in[p] / years); if (sea[i]) { waiting[i] += in[p]; return; }
      waiting[i] = order.parent[p] == NONE ? in[p] : 0;
      double d = double(now[p]) - old[p]; z[i] = now[p]; sinks[i] += lately * (float(std::max(0.0, -d) / years) - sinks[i]); loose[i] = float(std::max(0.0, loose[i] + d)); if (d < 0) cut_[i] -= float(d); else laid_[i] += float(d);
    });
    for (size_t p = 0; p < m; p++) { I i = order.cell[p]; if (!sea[i]) { double d = (double(now[p]) - old[p]) * s.area[i]; if (d < 0) worn -= d; else laid += d; } }
    books.worn += worn, books.on_land += laid;
  }

  bool exposed(I i) const { I nb[8]; s.near(i, nb); int dry = 0; for (I j : nb) dry += j != NONE && !sea[j]; return dry <= 1; }  // a lone bank in open water
  // Few neighbours under water: no waves get in.
  bool sheltered(I i) const { I nb[8]; s.near(i, nb); int open = 0; for (I j : nb) open += j != NONE && sea[j]; return open <= 3; }
  // A river stronger than the waves lays its sand down at its mouth, cell after cell outward, until the water is too deep.
  void build_deltas(double years) {
    std::vector<I> mouths; for (I i = 0; i < cells(); i++) if (sea[i]) { if (load[i] > WAVES) mouths.push_back(i); else load[i] = 0; }
    std::sort(mouths.begin(), mouths.end(), [&](I a, I b) { return std::tie(load[b], a) < std::tie(load[a], b); });
    for (I m : mouths) {
      double sand = std::min(waiting[m], DELTA * (double(load[m]) - WAVES) * years), all = sand; load[m] = 0;
      std::unordered_set<I> seen{m}; std::priority_queue<std::pair<float, I>, std::vector<std::pair<float, I>>, std::greater<>> open; open.push({0, m});
      while (sand > 0 && !open.empty() && seen.size() < 40'000) {
        auto [far, i] = open.top(); open.pop(); if (z[i] < -2 * SHELF_EDGE) continue;
        double h = std::min(std::max(0.0, std::max(0.5, 4 - 1.5e-4 * s.run(m, i)) - z[i]), sand / s.area[i]); z[i] += float(h), loose[i] += float(h), laid_[i] += float(h), sand -= h * s.area[i];
        I nb[8]; s.near(i, nb); for (I j : nb) if (j != NONE && sea[j] && seen.insert(j).second) open.push({float(s.run(m, j) * (1 + 0.8 * s.patch(j, 9000)) - 60 * std::min(0.f, z[j])), j});  // arms of the river reach out where the water is shallow
      }
      waiting[m] -= all - sand; books.in_sea += all - sand;
    }
  }
  // The sea takes the load: a strong river first builds land at its mouth, the rest spreads as a cloud and settles where there is
  // room. The cloud is worked out on the grid of `plate`, what settles where on the fine one.
  void fill_sea(double years, const Shape& plate) {
    std::vector<I> ring; off.assign(cells(), 1e9f); Floats room(cells()), poured(cells()), take(cells()), under(cells());
#pragma omp parallel for schedule(static)
    for (int64_t c = 0; c < s.cells; c++) if (sea[c]) {
      I i = I(c), nb[8]; s.near(i, nb); double d = 1e9; for (I j : nb) if (j != NONE && !sea[j]) d = std::min(d, s.run(i, j) / 2);
      if (d == 1e9) continue;
      off[i] = float(d);
#pragma omp critical
      ring.push_back(i);
    }
    for (double cell = 1.57 * s.g.radius / s.g.n, far = 0; !ring.empty() && far < SHELF_EDGE / SHELF_SLOPE; far += cell) {  // distance from the shore, ring by ring
      std::vector<I> next;
#pragma omp parallel
      {
        std::vector<I> mine; I nb[8];
#pragma omp for schedule(static) nowait
        for (size_t k = 0; k < ring.size(); k++) { s.near(ring[k], nb); for (I j : nb) if (j != NONE && sea[j] && off[j] == 1e9f) mine.push_back(j); }
#pragma omp critical
        next.insert(next.end(), mine.begin(), mine.end());
      }
      __gnu_parallel::sort(next.begin(), next.end()); next.erase(std::unique(next.begin(), next.end()), next.end()); std::vector<float> d(next.size());
#pragma omp parallel for
      for (size_t k = 0; k < next.size(); k++) { I nb[8]; s.near(next[k], nb); double best = 1e18; for (I j : nb) if (j != NONE && off[j] < 1e9f) best = std::min(best, off[j] + s.run(next[k], j)); d[k] = float(best); }
#pragma omp parallel for
      for (size_t k = 0; k < next.size(); k++) off[next[k]] = d[k];
      ring.swap(next);
    }
    build_deltas(years);
    s.each([&](I i) {
      if (!sea[i]) return;
      double a = s.area[i], v = waiting[i]; waiting[i] = 0;
      under[i] = 1, poured[i] = float(v / a), room[i] = float(std::max(0.0, shelf_height(off[i]) - z[i])); bool full = room[i] <= 0; if (full) room[i] = std::max(0.f, float(-CALM) - z[i]);
      take[i] = room[i] / (room[i] + 300) * (full ? 0.05f : z[i] > -2 * SHELF_EDGE ? 1 : float(SHELF_RUN * SHELF_RUN / (DEEP_RUN * DEEP_RUN)));
      if (sheltered(i)) room[i] = std::max(0.f, 1 - z[i]), take[i] = 1;  // no waves: mud fills it up to the tide
    });
    Floats load = poured, sum = take, wet = under;
    for (int l = s.g.level; l > plate.g.level; l--) { Grid g(s.g.planet, l); load = coarser(g, load), sum = coarser(g, sum), wet = coarser(g, wet); }
    int up = s.g.level - plate.g.level; int64_t few = int64_t(1) << 2 * up; auto over = [&](I i) { Cell c = s.g.cell(i); return size_t(plate.g.index({c.face, c.x >> up, c.y >> up})); };
    plate.each([&](I i) { load[i] *= plate.area[i]; }); Floats settled = cloud(plate, load, wet, sum);
    s.each([&](I i) {  // shares of one coarse cell go to its fine cells that take load; what finds no room waits where it is
      if (!sea[i]) return;
      size_t c = over(i); double here = double(settled[c]) / few * (sum[c] > 0 ? take[i] / sum[c] : 1 / wet[c]), h = std::min(here / s.area[i], double(room[i]));
      z[i] += float(h), loose[i] += float(h), laid_[i] += float(h); waiting[i] = here - h * s.area[i]; before[i] = float(h * s.area[i]);
    });
    books.in_sea += s.total([&](I i) { double v = sea[i] ? before[i] : 0; before[i] = 0; return v; });
  }

  // Waves plane off what rises into them: loose ground at once, rock slowly. The load goes back into the water.
  void plane(double years) {
    Floats planed(cells());
    s.each([&](I i) {
      before[i] = 0; bool spit = !sea[i] && z[i] < 5 && loose[i] > 5 && exposed(i); if (sea[i] ? z[i] > 0 : !spit) return;  // land that a river has just built stays
      double high = spit ? z[i] + 3 : sheltered(i) ? 0 : z[i] - std::max(shelf_height(off[i]), -CALM), d = std::clamp(high, 0.0, loose[i] + PLANE * years);
      z[i] -= float(d), waiting[i] += d * s.area[i]; before[i] = float(std::max(0.0, d - loose[i]) * s.area[i]); planed[i] = float(d * s.area[i]); loose[i] = std::max(0.f, loose[i] - float(d));
    });
    double rock = s.total([&](I i) { return double(before[i]); }), all = s.total([&](I i) { return double(planed[i]); }); books.worn += rock, books.in_sea -= all - rock;
    s.each([&](I i) { before[i] = 0; });
  }

  // Soil creeps from the crests down: it fills what small water cuts, so the smallest valleys lie some hundred metres apart and not one cell.
  void soak(double years) {
    const int rounds = std::max(1, int(std::ceil(3 * CREEP * years / (s.level_ground ? 1 : 0.7) / s.area[0] / 0.2))); Floats was(cells());
    for (int k = 0; k < rounds; k++) {
      was = z; s.each([&](I i) {
        if (sea[i] || lake[i] > z[i]) return;
        I nb[8]; s.near(i, nb); double v = 0; for (int q = 0; q < 8; q += 2) if (const I j = nb[q]; j != NONE && !sea[j]) v += 0.5 * (creep_speed(hard[i]) + creep_speed(hard[j])) * (double(was[j]) - was[i]);
        const float d = float(v * years / rounds / s.area[i]); z[i] += d, loose[i] = std::max(0.f, loose[i] + d);
      });
    }
  }

  // Too steep ground slides, and waves and slumps smooth the loose sea floor. What leaves one cell enters its neighbour.
  void slide(double years, int passes) {
    Floats was(cells()); double close = 0.1 * s.g.radius * 1.57 / s.g.n, flat = MASSIF * close, still_water = SEA_REST * close;  // no pair of points is closer than a tenth of a cell
    for (int k = 0; k < passes; k++) {
      s.each([&](I i) { was[i] = z[i]; });
      auto give = [&](I i, I j) {  // m3 from i to j, i the higher one
        double h = double(was[i]) - was[j]; if (sea[i] == 2) return 0.0;
        if (sea[i] ? loose[i] <= 0 || (was[i] < -60 && h < still_water) : h < flat) return 0.0;
        double r = s.run(i, j), a = std::min(s.area[i], s.area[j]), v = 0;
        if (sea[i]) { v = std::max(0.0, h - SEA_REST * r) * 0.1 * a; if (was[i] > -60) v += h * a * std::min(0.05, 300 * years / passes / (r * r)); return std::min(v, loose[i] * a / 8); }
        return std::max(0.0, h - rest_slope(hard[i], loose[i], r) * r) * 0.1 * a;
      };
      s.each([&](I i) {
        I nb[8]; s.near(i, nb); double v = 0;
        for (I j : nb) if (j != NONE) { if (was[i] > was[j]) v -= give(i, j); else if (was[j] > was[i]) v += give(j, i); }
        if (v == 0 || sea[i] == 2) return;
        double d = v / s.area[i]; z[i] = float(was[i] + d); slid_[i] += float(std::fabs(d));
      });
      s.each([&](I i) { loose[i] = std::max(0.f, loose[i] + (z[i] - was[i])); });
    }
  }
};

// Values where they are known, elsewhere those of the nearest known places, smoothly.
Floats spread(const Grid& g, Floats v, Floats known) {
  if (g.level == 0) { double sum = 0, all = 1e-9; for (size_t i = 0; i < v.size(); i++) if (known[i] > 0) sum += v[i], all++; for (size_t i = 0; i < v.size(); i++) if (known[i] <= 0) v[i] = float(sum / all); return v; }
  Floats part = v; for (size_t i = 0; i < v.size(); i++) part[i] *= known[i] = known[i] > 0;
  Floats share = coarser(g, known); part = coarser(g, part); for (size_t i = 0; i < part.size(); i++) if (share[i] > 0) part[i] /= share[i];
  Grid c(g.planet, g.level - 1); Floats wide = finer(c, spread(c, std::move(part), std::move(share)));
  for (size_t i = 0; i < v.size(); i++) if (known[i] <= 0) v[i] = wide[i];
  return v;
}
struct Input { Grid g; Floats start, uplift, lift, hard, runoff, thirst; };
// Metres that plates have lifted a cell by the time `left` years remain, out of `lift` in all. Ground that rises fast is young: it
// started only as long ago as it needs to reach today's height at this speed.
double lifted(double lift, double uplift, double left) { return lift > 0 ? std::max(0.0, lift - uplift * left) : 0; }

void settle(Land& land, const Shape& plate, const Floats& lift, double left, double years, int steps) {  // left: years still to go
  const Shape& s = land.s; double dt = years / steps; const int every = 5;
  for (int k = 1; k <= steps; k++) {
    s.each([&](I i) { double u = land.uplift[i], was = std::max(0.0, left - (k - 1) * dt); float d = float(lifted(lift[i], u, std::max(0.0, was - dt)) - lifted(lift[i], u, was)); land.z[i] += d, land.still[i] += d; });
    land.flood_sea(false); land.drain(); land.gather_flow(); land.wear_down(dt); land.fill_bowls(); land.slide(dt, 2);
    if (k % every && k < steps) continue;
    for (int pass = 0; pass < 2; pass++) land.fill_sea(dt * (k % every ? k % every : every), plate);  // what found no room spreads once more
    Floats w(land.cells());
    s.each([&](I i) { w[i] = float((land.z[i] - land.still[i]) * (land.sea[i] ? CRUST - WATER : CRUST) / MANTLE); });
    for (int l = s.g.level; l > plate.g.level; l--) w = coarser(Grid(s.g.planet, l), w);
    w = bend(plate, w, land.gravity);
    for (int l = plate.g.level; l < s.g.level; l++) w = finer(Grid(s.g.planet, l), w);
    s.each([&](I i) { land.z[i] -= w[i]; land.still[i] = land.z[i]; });
    land.plane(dt * every);
  }
}

void rest(Land& land, double years) {  // soil forms and all that is too steep comes down
  land.s.each([&](I i) { if (!land.sea[i]) land.loose[i] = std::max(land.loose[i], float(soil_depth(land.cut_[i] / years))); });
  land.slide(1, 100); land.flood_sea(false); land.drain(); land.gather_flow();
}
template <class Out> void write(Out out, Land& land, double years) {  // out(name): the cells of a field
  const Shape& s = land.s; const Order& o = land.order; size_t m = o.size(); double cell = 1.5707963 * s.g.radius / s.g.n;
  auto runoff = out("runoff"); s.each([&](I i) { if (!land.sea[i]) runoff[i] = land.runoff[i]; });  // land that was sea for the climate
  auto ground = out("ground"), water = out("water"), receiver = out("receiver"), discharge = out("discharge"), catchment = out("catchment"), fe = out("flow_e"), fn = out("flow_n"),
       loose = out("loose"), grain = out("grain"), round = out("roundness"), sorting = out("sorting"), sediment = out("sediment"), wet = out("wetness"), age = out("surface_age"),
       cause = out("cause"), cause2 = out("cause2"), share = out("cause_share");
  Floats area(m), load(m), way(m);  // way: mean metres the load has travelled
  o.up([&](size_t p) {
    I i = o.cell[p]; double a = land.sea[i] ? 0 : s.area[i] + (land.upstream.empty() ? 0 : land.upstream[i]), own = land.sea[i] ? 0 : land.cut_[i] / years * s.area[i] + (land.brought.empty() ? 0 : land.brought[i]), v = own, t = 0;
    for (I c = o.first[p]; c < o.first[p + 1]; c++) { a += area[c], v += load[c]; t += load[c] * (way[c] + s.run(i, o.cell[c])); }
    area[p] = float(a), way[p] = float(v > 0 ? t / v : 0), load[p] = float(std::max(0.0, v - land.laid_[i] / years * (land.sea[i] ? 0 : s.area[i])));
  });
  s.each([&](I i) {
    ground[i] = land.z[i]; water[i] = land.sea[i] ? std::max(0.01f, -land.z[i]) : std::max(0.f, land.lake[i] - land.z[i]); receiver[i] = std::bit_cast<float>(i);
    discharge[i] = fe[i] = fn[i] = catchment[i] = 0; loose[i] = land.loose[i]; double deep = std::clamp(water[i] / 200.0, 0.0, 1.0);
    grain[i] = float(-2 - 6 * deep), round[i] = 0.6f, sorting[i] = float(0.9 - 0.4 * deep), sediment[i] = float(std::log2(2.0) - 3 * deep), wet[i] = 1;
  });
  Order::span(0, m, [&](size_t p) {
    I i = o.cell[p]; if (land.sea[i]) { sediment[i] = std::max(sediment[i], 2.f); return; }
    double q = land.flow[p] / YEAR, w = width(q, land.gravity), d = depth(q, land.gravity), slope = 0, h = land.hard[i];
    discharge[i] = float(q), catchment[i] = std::log2(area[p]);
    if (o.parent[p] != NONE) {
      I j = o.cell[o.parent[p]]; receiver[i] = std::bit_cast<float>(j); double r = s.run(i, j); slope = std::max(0.0, std::max(double(land.z[i]), double(land.lake[i])) - std::max(land.top(j), double(land.lake[j]))) / r;
      V3 a{s.px[i], s.py[i], s.pz[i]}, b{s.px[j], s.py[j], s.pz[j]}, t = unit(b - a); fe[i] = float(q / std::max(cell, w) * dot(t, s.east(i))), fn[i] = float(q / std::max(cell, w) * dot(t, s.north(i)));
    }
    double stone = std::min(moved_stone(d, slope), 0.3 * stone_left(h, way[p]));
    grain[i] = float(std::log2(1000 * (water[i] > 0 ? 1e-5 : std::max(stone, 2e-4)))); round[i] = float(roundness(h, way[p]));
    sorting[i] = float(0.2 + 0.7 * (1 - std::exp(-way[p] / 2e5)));
    sediment[i] = float(std::log2(std::max(0.02, load[p] * STONE * 1000 / std::max(1.f, land.flow[p]))));
    double hill = 10 * hill_size(wear(h, land.gravity), std::max(0.01f, land.runoff[i]));  // rain gathered over a hillside against what 1 m of soil lets through, 3000 m2/year
    const double damp = std::min(1.0, land.runoff[i] * hill / (3000 * std::max(slope, 1e-3))), q1 = land.runoff[i], lost = land.thirst.empty() ? 0 : std::max(0.f, land.thirst[i]);  // hollows keep more than ridges, and the air takes its part first
    wet[i] = float(0.05 + 0.75 * (0.5 + 0.5 * damp) * q1 / (q1 + 0.5 * lost + 0.15));
  });
  Floats high(m), away(m), wide(m);  // ground water: level with the river that the cell drains to, near it only. A strip narrower than the cell wets a part of it
  o.down([&](size_t p) {
    I i = o.cell[p]; const double q = land.flow[p] / YEAR; const bool lake = !land.sea[i] && water[i] > 0; const size_t j = o.parent[p];
    if (land.sea[i] || lake || q > 0.05 || o.parent[p] == NONE) high[p] = float(std::max(land.top(i), double(land.lake[i]))), away[p] = 0, wide[p] = float(land.sea[i] || lake ? 500 : WET_BANK + 0.5 * std::min(plain_width(width(q, land.gravity)), floor_width(area[p], land.hard[i]) * GORGE / (GORGE + (land.sinks.empty() ? 0 : land.sinks[i])))); else high[p] = high[j], away[p] = float(away[j] + s.run(i, o.cell[j])), wide[p] = wide[j];
    if (land.sea[i] || lake) { wet[i] = 1; return; }
    const double far = away[p] / std::max(1.f, wide[p]); wet[i] = std::max(wet[i], float(0.95 * std::min(1.0, 2 * wide[p] / std::sqrt(double(s.area[i]))) * std::exp(-std::max(0.f, land.z[i] - high[p]) / 3 - far * far)));
  });
  // Where the water of a closed basin ends it dries up and leaves its salt; round it lies the clay of the lake that stood there in the wet ages
  auto salt = out("sulphur"); s.each([&](I i) { salt[i] = 0; });
  if (!land.bowls.empty()) {
    std::vector<float> in(land.cells()), from(land.cells()); for (size_t p = 0; p < o.layer[1]; p++) in[o.cell[p]] = land.flow[p], from[o.cell[p]] = area[p];
#pragma omp parallel for schedule(dynamic, 16)
    for (size_t k = 0; k < land.bowls.size(); k++) {
      const Land::Bowl& b = land.bowls[k]; std::vector<I> low(land.floor.begin() + long(b.from), land.floor.begin() + long(b.to)); std::sort(low.begin(), low.end(), [&](I x, I y) { return std::tie(land.z[x], x) < std::tie(land.z[y], y); });
      const double had = std::max(double(in[b.end]), OLD_RUNOFF / OLD_LAKE * from[b.end]); double lost = 0; if (had <= 0) continue;
      for (I i : low) {  // today's water would dry up on a small part; years with much rain spread it wider
        const double r = lost / had, dries = std::max(0.f, land.thirst[i]) * s.area[i], part = std::min(1.0, OLD_LAKE * had / std::max(dries, 1.0)); lost += dries; if (r > OLD_LAKE || land.z[i] > land.z[low[0]] + 15) break;
        salt[i] = float(std::clamp((SALT_PAN - r) / (0.5 * SALT_PAN), 0.0, 1.0) * std::min(1.0, SALT_PAN * had / std::max(dries, 1.0))); if (part < 0.5) continue;  // a hollow much smaller than the cell
        grain[i] = -9, sorting[i] = 0.8f, wet[i] = std::max(wet[i], float(0.9 * std::exp(-r / 2)));
      }
    }
  }
  s.each([&](I i) {
    struct { int id; double much; } by[] = {{1, std::fabs(land.uplift[i])}, {4, land.sea[i] ? 0 : land.cut_[i] / years}, {land.sea[i] && land.z[i] < -30 ? 15 : 5, land.laid_[i] / years}, {6, land.slid_[i] / years}, {land.sea[i] ? 15 : 7, 1e-6}};
    std::stable_sort(std::begin(by), std::end(by), [](auto& a, auto& b) { return a.much > b.much; });
    cause[i] = float(by[0].id), cause2[i] = float(by[1].id), share[i] = float(by[0].much / (by[0].much + by[1].much));
    age[i] = float(std::log2(std::clamp(1 / std::max(1e-9, double(land.cut_[i] + land.laid_[i] + land.slid_[i]) / years), 1.0, 1e9)));
  });
}
// Mean over a square of 2 * reach + 1 cells around each cell, three times: a smooth hill. Zero beyond the edge of a square piece.
void smooth(float* v, int64_t n, int reach) {
  const int64_t block = 32; const double even = 1.0 / (2 * reach + 1);
  for (int k = 0; k < 3; k++) {
#pragma omp parallel for schedule(static)
    for (int64_t y = 0; y < n; y++) {
      std::vector<double> sum(size_t(n) + 1); float* a = &v[size_t(y * n)]; for (int64_t x = 0; x < n; x++) sum[x + 1] = sum[x] + a[x];
      for (int64_t x = 0; x < n; x++) a[x] = float((sum[std::min(n, x + reach + 1)] - sum[std::max<int64_t>(0, x - reach)]) * even);
    }
#pragma omp parallel for schedule(static)
    for (int64_t x = 0; x < n; x += block) {
      const int64_t wide = std::min(block, n - x); std::vector<double> sum(size_t((n + 1) * block)); for (int64_t y = 0; y < n; y++) for (int64_t b = 0; b < wide; b++) sum[(y + 1) * block + b] = sum[y * block + b] + v[size_t(y * n + x + b)];
      for (int64_t y = 0; y < n; y++) { const double *p = &sum[std::min(n, y + reach + 1) * block], *q = &sum[std::max<int64_t>(0, y - reach) * block]; for (int64_t b = 0; b < wide; b++) v[size_t(y * n + x + b)] = float((p[b] - q[b]) * even); }
    }
  }
}
Floats around(const Shape& s, Floats v, int reach) {
  const int64_t n = int64_t(1) << s.bits; if (!s.whole) return smooth(v.data(), n, reach), v;
  Floats r(v.size()); const int64_t rim = std::min<int64_t>(3 * reach, n), m = n + 2 * rim; Floats one(size_t(m * m));
  for (int face = 0; face < 6; face++) {  // each face of the cube with a rim of its neighbours
#pragma omp parallel for schedule(static)
    for (int64_t y = 0; y < m; y++) for (int64_t x = 0; x < m; x++) { const int64_t a = x - rim, b = y - rim; one[size_t(y * m + x)] = (a < 0 || a >= n) && (b < 0 || b >= n) ? 0 : v[size_t(s.g.index(wrap(n, {face, a, b})))]; }
    smooth(one.data(), m, reach);
#pragma omp parallel for schedule(static)
    for (int64_t y = 0; y < n; y++) std::copy_n(&one[size_t((y + rim) * m + rim)], n, &r[size_t((face * n + y) * n)]);
  }
  return r;
}
}  // namespace

void rivers(World& world, const RiverRules& rules) {
  auto clock = [t = std::chrono::steady_clock::now()] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); };
  std::vector<Input> in; const Grid& g = world.grid;
  { auto take = [&](const char* f) { if (!world.has(f)) throw std::runtime_error(std::string("rivers needs ") + f); auto v = world.field(f); return Floats(v.begin(), v.end()); };
    in.push_back({g, take("ground_start"), take("uplift"), Floats(size_t(g.cells)), take("hardness"), take("runoff"), {}});
#pragma omp parallel for
    for (int64_t i = 0; i < g.cells; i++) {  // the crust gives today's height: go back to the ground before the last rise. Sea floor and sinking ground stay as they are
      float& z = in[0].start[i]; double u = in[0].uplift[i]; in[0].lift[i] = z <= 0 || u <= 0 ? 0 : float(std::min(u * rules.years, double(z))), z -= in[0].lift[i];
    }
    { Floats known(size_t(g.cells), 1); auto start = world.field("ground_start"); auto water = world.has("water") ? world.field("water") : std::span<float>{};  // the climate has no runoff for sea and lakes, but they may fall dry
      for (size_t i = 0; i < known.size(); i++) known[i] = in[0].runoff[i] > 0 || (start[i] > 0 && (water.empty() || water[i] <= 0));
      in[0].runoff = spread(g, in[0].runoff, known); }
    if (world.has("warmth") && world.has("sunlight") && world.has("rain")) {
      auto warm = world.field("warmth"), sun = world.field("sunlight"), rain = world.field("rain"); Floats& t = in[0].thirst; t.resize(warm.size());
#pragma omp parallel for
      for (size_t i = 0; i < t.size(); i++) t[i] = float(evaporation(warm[i], sun[i]) - rain[i] / 1000);
    } }
  while (in.back().g.level > 1) { const Input& f = in.back(); in.push_back({Grid(g.planet, f.g.level - 1), coarser(f.g, f.start), coarser(f.g, f.uplift), coarser(f.g, f.lift), coarser(f.g, f.hard), coarser(f.g, f.runoff), f.thirst.empty() ? Floats{} : coarser(f.g, f.thirst)}); }
  const int threads = omp_get_max_threads(); int levels = int(in.size()); double years = rules.years * (levels > 1 ? 0.6 : 1), left = rules.years; int steps = 80;
  std::unique_ptr<Land> land; std::unique_ptr<Shape> plate;
  while (!in.empty()) {
    Input now = std::move(in.back()); in.pop_back(); size_t n = size_t(now.g.cells);
    omp_set_num_threads(int(std::clamp<size_t>(n / 400'000, 1, size_t(threads))));  // the result is the same for any number
    auto next = std::make_unique<Land>(Shape(now.g), rules.gravity);
    next->hard = now.hard, next->uplift = now.uplift, next->runoff = now.runoff, next->thirst = now.thirst; next->cut_.assign(n, 0), next->laid_.assign(n, 0), next->slid_.assign(n, 0), next->waiting.assign(n, 0);
    if (!land) next->z = now.start, next->loose.assign(n, 0), next->load.assign(n, 0);
    else {  // the land so far, spread smoothly, with the finer detail of the start where it is not yet buried or worn away
      const Grid& c = land->s.g; Floats smooth = finer(c, coarser(now.g, now.start)), gone = finer(c, land->cut_); next->z = finer(c, land->z); next->loose = finer(c, land->loose); next->load = finer(c, land->load); next->books = land->books;
#pragma omp parallel for
      for (size_t i = 0; i < n; i++) { Cell q = now.g.cell(int64_t(i)); next->waiting[i] = land->waiting[size_t(c.index({q.face, q.x / 2, q.y / 2}))] / 4; }
#pragma omp parallel for
      for (size_t i = 0; i < n; i++) next->z[i] += (now.start[i] - smooth[i]) * std::exp(-(next->loose[i] + gone[i]) / 100), next->load[i] *= 0.25f;
      years = rules.years * 0.4 / (levels - 1), steps = std::max(40, steps * 6 / 10);
    }
    land = std::move(next); land->still = land->z; land->flood_sea(true);
    double rain = land->s.total([&](I i) { return land->sea[i] ? 0.0 : double(land->runoff[i]) * land->s.area[i]; }), dry = land->s.total([&](I i) { return land->sea[i] ? 0.0 : double(land->s.area[i]); });
    land->runoff_mean = dry > 0 ? rain / dry : 1;
    if (now.g.level <= 1) plate = std::make_unique<Shape>(now.g);
    settle(*land, *plate, now.lift, left, years, steps); left -= years;
    double high = 0; for (float z : land->z) high = std::max(high, double(z));
    const Books& b = land->books; double way = land->s.total([&](I i) { return land->waiting[i]; }); printf("level %d: %.1f million years in %d steps, %.0f s so far. Highest %.0f m. Worn %.4g m3, laid down on land %.4g, in the sea %.4g, still on the way %.4g, lost %.2g of it\n", now.g.level, years / 1e6, steps, clock(), high, b.worn, b.on_land, b.in_sea, way, (b.worn - b.on_land - b.in_sea - way) / std::max(1.0, b.worn));
    fflush(stdout);
  }
  rest(*land, years), write([&](const char* name) { return world.field(name); }, *land, years);
}

Valley valleys(const Grid& g, Cell corner, int side_bits, const std::vector<float>& ground, const std::vector<uint8_t>& keep, const std::vector<float>& hardness, const std::vector<float>& runoff, const ValleyRules& rules, const std::vector<float>& start) {
  Land land(Shape(g, corner, side_bits), rules.gravity); const Shape& s = land.s; const size_t n = land.cells(); const int64_t side = int64_t(1) << side_bits;
  land.z = start.empty() ? ground : start, land.hard = hardness, land.runoff = runoff, land.loose.assign(n, 0), land.load.assign(n, 0), land.cut_.assign(n, 0), land.laid_.assign(n, 0), land.slid_.assign(n, 0), land.waiting.assign(n, 0), land.sea.assign(n, 0);
  const int reach = std::max(1, int(rules.country / 2 / (1.5707963 * g.radius / g.n))); const double dt = rules.years / rules.steps;
  std::vector<uint8_t> seen(n);  // low ground is sea when it is wider than the averages below, otherwise a hollow that rivers fill or drain
  for (I start = 0; start < n; start++) if (ground[start] <= 0 && !seen[start]) {
    std::vector<I> part{start}; seen[start] = 1; I nb[8];
    for (size_t k = 0; k < part.size(); k++) { s.near(part[k], nb); for (I j : nb) if (j != NONE && ground[j] <= 0 && !seen[j]) seen[j] = 1, part.push_back(j); }
    if (part.size() > size_t(reach) * reach) for (I i : part) land.sea[i] = 1;
  }
  s.each([&](I i) { if (!land.sea[i] && keep[i]) land.sea[i] = 2; if (land.sea[i]) land.z[i] = ground[i]; });
  Floats free(n), rise(n); s.each([&](I i) { free[i] = land.sea[i] != 1; }); const Floats all = around(s, free, reach);
  auto mean = [&](const Floats& z) { Floats v(n); s.each([&](I i) { v[i] = z[i] * free[i]; }); v = around(s, std::move(v), reach); s.each([&](I i) { v[i] = all[i] > 1e-6f ? v[i] / all[i] : 0; }); return v; };
  const Floats country = mean(ground);
  s.each([&](I i) { int64_t x = i % side, y = i / side; if (!land.sea[i] && (x == 0 || y == 0 || x == side - 1 || y == side - 1)) land.sea[i] = 2, land.z[i] = std::max(1.f, start.empty() ? country[i] : start[i]); });
  double rain = s.total([&](I i) { return double(runoff[i]) * s.area[i]; }); land.runoff_mean = rain / s.total([&](I i) { return double(s.area[i]); });
  for (int k = 0; k < rules.steps; k++) {
    const Floats now = mean(land.z);  // the plates push where the country stands lower than it did
    s.each([&](I i) { rise[i] = float(std::clamp(double(country[i]) - now[i], 0.0, rules.push * dt)); if (!land.sea[i]) land.z[i] += rise[i]; });
    land.drain(), land.gather_flow(), land.wear_down(dt), land.slide(dt, 2);
  }
  land.slide(1, 100), land.drain(), land.gather_flow();
  Valley v; v.ground = land.z, v.water.resize(n), v.loose = land.loose, v.discharge.resize(n), v.catchment.resize(n), v.receiver.resize(n);
  s.each([&](I i) { v.receiver[i] = i, v.water[i] = land.sea[i] == 1 ? -land.z[i] : std::max(0.f, land.lake[i] - land.z[i]); });
  const Order& o = land.order; std::vector<float> area(o.size());
  o.up([&](size_t p) { double a = s.area[o.cell[p]]; for (I c = o.first[p]; c < o.first[p + 1]; c++) a += area[c]; area[p] = float(a); });
  Order::span(0, o.size(), [&](size_t p) { I i = o.cell[p]; v.discharge[i] = float(land.flow[p] / YEAR), v.catchment[i] = area[p]; if (o.parent[p] != NONE) v.receiver[i] = o.cell[o.parent[p]]; });
  return v;
}

// The same course on cells twice as wide: of each the last way out, so that it never runs in a ring. A cell without one names itself
Floats wider_course(const Floats& to, int bits) {
  if (to.empty()) return {};
  const auto next = [&](I i) { return std::bit_cast<I>(to[i]); }; const auto over = [&](I i) { const I side = I(1) << bits, face = i >> 2 * bits, x = i & (side - 1), y = (i >> bits) & (side - 1); return ((face << (bits - 1)) + (y >> 1)) << (bits - 1) | x >> 1; };
  const I n = I(to.size()); std::vector<I> above(n), way; for (I i = 0; i < n; i++) if (next(i) != i) above[next(i)]++;
  for (I i = 0; i < n; i++) if (next(i) != i && !above[i]) way.push_back(i);
  for (size_t k = 0; k < way.size(); k++) if (const I j = next(way[k]); j != way[k] && !--above[j]) way.push_back(j);
  Floats r(n / 4); for (I i = 0; i < n / 4; i++) r[i] = std::bit_cast<float>(i);
  std::vector<uint32_t> left(n), best(n / 4, NONE); for (size_t k = way.size(); k-- > 0;) { const I i = way[k], j = next(i); if (j == i) continue; left[i] = left[j] + 1; if (const I a = over(i), b = over(j); a != b && left[i] < best[a]) best[a] = left[i], r[a] = std::bit_cast<float>(b); }
  return r;
}

void rivers(Fields& fields, const Window& window, const ValleyRules& rules) {
  const int side_bits = window.bits, faces = window.whole ? 6 : 1; const double cell = window.cell;
  auto shape = [&](int bits) { const int up = side_bits - bits; if (!window.globe) return Shape(cell * double(1 << up), bits); if (window.whole) return Shape(Grid(window.globe->planet, window.globe->level - up)); return Shape(Grid(window.globe->planet, window.globe->level - up), {window.corner.face, window.corner.x >> up, window.corner.y >> up}, bits); };
  auto have = [&](const char* name) -> const Floats& { auto f = fields.find(name); if (f == fields.end() || f->second.size() != size_t(faces) << 2 * side_bits) throw std::runtime_error(std::string("rivers needs ") + name); return f->second; };
  struct Step { int bits; double cell; Floats ground, keep, hard, rain, thirst, buried, storm, stack, solid, inflow, brought, upstream, bed, other, moves, course, old_bed, piece, passing, passing_load, passing_area; }; std::vector<Step> in{{side_bits, cell, have("ground"), have("keep"), have("hardness"), have("runoff"), have("thirst"), have("buried"), have("storm"), fields["stack"], fields["solid"], fields["inflow"], fields["inflow_load"], fields["inflow_area"], fields["bed"], fields["other"], fields["free"], fields["old_to"], fields["old_bed"], fields["piece"], fields["passing"], fields["passing_load"], fields["passing_area"]}};
  // Rivers cut their valleys while the sea stood low, and ran on over the shelf. All heights count from that sea until it rises at the end
  const Floats moves = fields["free"]; const bool inner = !in[0].bed.empty(); const float low = inner ? 0 : float(LOW_SEA); Floats begin = fields["start"], done = fields["done"]; for (Floats* f : {&in[0].ground, &in[0].old_bed, &begin, &done}) for (float& z : *f) if (z < 1e9f) z += low;
  for (float& z : in[0].stack) z -= low;
  int first = 0; while (!begin.empty() && size_t(faces) << 2 * first < begin.size()) first++;
  if (first >= side_bits) throw std::runtime_error("rivers: start must have wider cells than the piece");
  while (first ? in.back().bits > first : in.back().cell < rules.widest && in.back().bits > 7) {
    const Step& f = in.back(); const int64_t n = int64_t(1) << f.bits, m = n / 2; auto half = [&](const Floats& v) { Floats r(size_t(faces * m * m)); for (int64_t i = 0; i < faces * m * m; i++) { const size_t k = size_t(i / m * 2 * n + i % m * 2); r[size_t(i)] = float((double(v[k]) + v[k + 1] + v[k + size_t(n)] + v[k + size_t(n) + 1]) / 4); } return r; };
    auto lowest = [&](const Floats& v) { if (v.empty()) return v; Floats r(size_t(faces * m * m)); for (int64_t i = 0; i < faces * m * m; i++) { const size_t k = size_t(i / m * 2 * n + i % m * 2); r[size_t(i)] = std::min({v[k], v[k + 1], v[k + size_t(n)], v[k + size_t(n) + 1]}); } return r; };
    auto first_of = [&](const Floats& v) { if (v.empty()) return v; Floats r(size_t(faces * m * m)); for (int64_t i = 0; i < faces * m * m; i++) r[size_t(i)] = v[size_t(i / m * 2 * n + i % m * 2)]; return r; };
    auto gather = [&](const Floats& v) { if (v.empty()) return v; Floats r = half(v); for (float& x : r) x *= 4; return r; };
    Step c{f.bits - 1, f.cell * 2, half(f.ground), half(f.keep), half(f.hard), half(f.rain), half(f.thirst), half(f.buried), half(f.storm), f.stack.empty() ? f.stack : half(f.stack), f.solid.empty() ? f.solid : half(f.solid), gather(f.inflow), gather(f.brought), gather(f.upstream), lowest(f.bed), f.other.empty() ? f.other : half(f.other), f.moves.empty() ? f.moves : half(f.moves), wider_course(f.course, f.bits), lowest(f.old_bed), first_of(f.piece), gather(f.passing), gather(f.passing_load), gather(f.passing_area)}; in.push_back(std::move(c));
  }
  std::vector<uint8_t> today; std::unique_ptr<Land> land; Floats moved_e, moved_n, piece, since_e, since_n; const double begun = omp_get_wtime(); double years = rules.years; int steps = rules.steps;
  while (!in.empty()) {
    Step now = std::move(in.back()); in.pop_back(); auto next = std::make_unique<Land>(shape(now.bits), rules.gravity); Land& l = *next; const Shape& s = l.s; const size_t n = l.cells(); const int64_t side = int64_t(1) << now.bits;
    if (first && now.bits == first) {  // the land as the coarser level left it
      l.z = begin, l.loose = fields["start_loose"], l.load.assign(n, 0); moved_e.assign(n, 0), moved_n.assign(n, 0); const Floats &e = fields["start_shift_e"], &north = fields["start_shift_n"];
      if (!e.empty()) s.each([&](I i) { const auto [a, c] = s.eastward(i, 1, 0); const auto [b, d] = s.eastward(i, 0, 1); const double all = a * d - b * c; if (!(std::fabs(all) > 0.1 * s.area[i])) return; moved_e[i] = float((d * e[i] - b * north[i]) / all * now.cell), moved_n[i] = float((a * north[i] - c * e[i]) / all * now.cell); });
      piece = now.piece, since_e.assign(n, 0), since_n.assign(n, 0), land = std::move(next), years = rules.years / 5, steps = std::max(10, rules.steps / 3); continue;
    }
    // Straight valleys are a trace of the wide cells: at each finer level the land bends a little, and rock and big shape move along
    Floats fixed = now.keep; if (!now.course.empty()) s.each([&](I i) { if (std::bit_cast<I>(now.course[i]) != i) fixed[i] = 12; });
    const Floats easy = around(s, std::move(fixed), 20); auto bent = [&](I i, int seed) { const double wide = 2 * now.cell; return wide * (1.6 * s.patch(i, 18 * wide, seed) + 1.2 * s.patch(i, 7 * wide, seed + 1) + 0.5 * s.patch(i, 3.3 * wide, seed + 4)); };
    auto at = [&](const Floats& v, int64_t m, I i, double x, double y) {  // v at a place of the face of cell i, x and y in cells of a face m wide
      if (window.whole) { const int64_t a = int64_t(std::floor(x)), b = int64_t(std::floor(y)); const double u = x - double(a), w = y - double(b); const int face = int(int64_t(i) / side / side); auto q = [&](int64_t c, int64_t d) { const Cell e = wrap(m, {face, c, d}); return double(v[size_t((e.face * m + e.y) * m + e.x)]); }; return (1 - w) * ((1 - u) * q(a, b) + u * q(a + 1, b)) + w * ((1 - u) * q(a, b + 1) + u * q(a + 1, b + 1)); }
      x = std::clamp(x, 0.0, m - 1.001), y = std::clamp(y, 0.0, m - 1.001); const int64_t a = int64_t(x), b = int64_t(y); const double u = x - double(a), w = y - double(b); const float* q = &v[size_t(b * m + a)];
      if (!s.flat) {  // round a corner of the cube there is no such land: only the others count
        double sum = 0, all = 1e-9; const int64_t wide = side / m; for (int k = 0; k < 4; k++) if (!s.none((a + (k & 1)) * wide, (b + (k >> 1)) * wide)) { const double much = (k & 1 ? u : 1 - u) * (k >> 1 ? w : 1 - w) + 1e-9; sum += much * q[(k >> 1) * m + (k & 1)], all += much; }
        return sum / all;
      }
      return (1 - w) * ((1 - u) * q[0] + u * q[1]) + w * ((1 - u) * q[m] + u * q[m + 1]); };
    auto soft = [](double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); };
    Floats by_e(n), by_n(n), all_e(n), all_n(n); if (land && !inner) {
      s.each([&](I i) { const double x = double(i & (side - 1)), y = double((i >> now.bits) & (side - 1)), w = soft((now.ground[i] - 20) / 180) * soft(1 - 4 * easy[i]) * soft(std::min({x, y, side - 1 - x, side - 1 - y}) / 8); if (w <= 0) return; const auto [a, b] = s.level_ground ? std::pair{bent(i, 511), bent(i, 513)} : s.across(i, V3{bent(i, 511), bent(i, 513), bent(i, 521)}); by_e[i] = float(w * a), by_n[i] = float(w * b); });
      s.each([&](I i) { const double x = (double(i & (side - 1)) + 0.5 + by_e[i] / now.cell) / 2 - 0.5, y = (double((i >> now.bits) & (side - 1)) + 0.5 + by_n[i] / now.cell) / 2 - 0.5; all_e[i] = float(by_e[i] + at(moved_e, side / 2, i, x, y)), all_n[i] = float(by_n[i] + at(moved_n, side / 2, i, x, y)); });
      auto along = [&](Floats& v) { if (v.empty()) return; Floats r(n); s.each([&](I i) { r[i] = float(at(v, side, i, double(i & (side - 1)) + all_e[i] / now.cell, double((i >> now.bits) & (side - 1)) + all_n[i] / now.cell)); }); v = std::move(r); };
      const Floats flat = now.ground; along(now.ground), along(now.hard), along(now.buried), along(now.stack), along(now.solid); s.each([&](I i) { if (flat[i] <= 0) now.ground[i] = flat[i]; else now.ground[i] = std::max(0.1f, now.ground[i]); });
    }
    moved_e = all_e, moved_n = all_n;
    if (piece.empty()) piece = now.piece;
    else {  // the border of a piece is a crest: it bends with the land, all the way from the wider cells that it was drawn on. A cell belongs where most of the ground it came from does. A river holds its valley open, also where it is no wider than one of those cells
      const Floats &wide = fields["start_piece"], &runs = fields["start_to"], &flow = fields["start_flow"]; const int64_t m = int64_t(1) << first; const double few = double(side / m); piece.assign(n, 0);
      Floats e(n), north(n); s.each([&](I i) { const double x = (double(i & (side - 1)) + 0.5 + by_e[i] / now.cell) / 2 - 0.5, y = (double(i >> now.bits) + 0.5 + by_n[i] / now.cell) / 2 - 0.5; e[i] = float(by_e[i] + at(since_e, side / 2, i, x, y)), north[i] = float(by_n[i] + at(since_n, side / 2, i, x, y)); }); since_e = std::move(e), since_n = std::move(north);
      s.each([&](I i) { const double x = std::clamp((double(i & (side - 1)) + 0.5 + since_e[i] / now.cell) / few - 0.5, 0.0, double(m) - 1.001), y = std::clamp((double(i >> now.bits) + 0.5 + since_n[i] / now.cell) / few - 0.5, 0.0, double(m) - 1.001); const int64_t a = int64_t(x), b = int64_t(y); const double u = x - double(a), w = y - double(b), much[] = {(1 - w) * (1 - u), (1 - w) * u, w * (1 - u), w * u};
        const size_t from[] = {size_t(b * m + a), size_t(b * m + a + 1), size_t(b * m + m + a), size_t(b * m + m + a + 1)}; float of[4]; for (int k = 0; k < 4; k++) of[k] = !s.flat && s.none((a + (k & 1)) * int64_t(few), (b + (k >> 1)) * int64_t(few)) ? -1 : wide[from[k]]; double most = 0;
        for (const float who : of) { double sum = 0; for (int k = 0; k < 4; k++) if (of[k] == who) { sum += much[k]; if (!runs.empty()) for (int q = 0; q < 4; q++) if (q != k && of[q] == who && runs[from[k]] == float(from[q])) sum += 2 * std::min(much[k], much[q]) * std::clamp(std::log10(std::max(1.0, double(flow[from[k]]))) / 3, 0.0, 1.0); } if (sum > most + 1e-9 || (sum > most - 1e-9 && who < piece[i])) most = std::max(most, sum), piece[i] = who; } });
    }
    if (!piece.empty()) { l.side.resize(n); s.each([&](I i) { if (in.empty() && !done.empty() && done[i] < 1e9f && piece[i] == window.piece) piece[i] = -1;  // a finished piece holds this cell already
        l.side[i] = piece[i] == window.piece ? now.ground[i] <= low ? 3 : 1 : piece[i] == 0 || std::ranges::count(window.below, piece[i]) > 0 ? 2 : 0; }); }
    l.wetter = WET_TIMES, l.hard = now.hard, l.runoff = now.rain, l.thirst = now.thirst, l.storm = now.storm, l.inflow = now.inflow, l.brought = now.brought, l.upstream = now.upstream, l.uplift.assign(n, 0), l.load.assign(n, 0), l.loose.assign(n, 0), l.waiting.assign(n, 0), l.cut_.assign(n, 0), l.laid_.assign(n, 0), l.slid_.assign(n, 0), l.sea.assign(n, 0);
    s.each([&](I i) { l.hard[i] = float(std::clamp(l.hard[i] + even_in(now.cell) * (0.15 * s.patch(i, 9 * now.cell) + 0.1 * s.patch(i, 3.3 * now.cell)), 0.02, 0.98)); });  // cracks finer than the map of the rock
    l.rock = l.hard, l.stack = now.stack, l.solid = now.solid, l.beds = rules.beds; if (!l.stack.empty()) { l.broken.resize(n); s.each([&](I i) { l.broken[i] = float(std::clamp(l.rock[i] / bed_hardness(l.beds, double(l.stack[i]) + now.ground[i], std::min(0.5 * now.cell, STEP_HIGH)), 0.45, 1.2)); }); }
    const int reach = std::max(1, int(rules.country / 2 / now.cell)), broad = int(rules.smooth / 2 / now.cell); Floats free(n), rise(n);
    // Sea is low ground that is wide or reaches the edge of the square, everything else is a hollow that water fills or drains
    const auto seas = [&](float level) { std::vector<uint8_t> seen(n), wet(n); for (I a = 0; a < n; a++) if (now.ground[a] <= level && !seen[a]) { std::vector<I> part{a}; seen[a] = 1; I nb[8]; for (size_t k = 0; k < part.size(); k++) { s.near(part[k], nb); for (I j : nb) if (j != NONE && now.ground[j] <= level && !seen[j]) seen[j] = 1, part.push_back(j); } if (double(part.size()) * now.cell * now.cell > INLAND_SEA) for (I i : part) wet[i] = 1; } return wet; };
    l.sea = seas(0); if (in.empty()) today = seas(low);
    s.each([&](I i) { free[i] = l.sea[i] != 1; }); const std::vector<uint8_t> shore = l.sea; const Floats wide = around(s, free, reach), near = broad ? around(s, free, broad) : Floats();
    auto mean = [&](const Floats& z, const Floats& all, int r) { Floats v(n); s.each([&](I i) { v[i] = z[i] * free[i]; }); v = around(s, std::move(v), r); s.each([&](I i) { v[i] = all[i] > 1e-6f ? v[i] / all[i] : 0; }); return v; };
    const Floats country = mean(now.ground, wide, reach);
    if (!land) { l.z = now.ground, l.loose = now.buried; if (broad) { const Floats soft = mean(now.ground, near, broad); s.each([&](I i) { if (free[i] > 0) l.z[i] = std::max(1.f, soft[i]); }); }
      if (!inner) s.each([&](I i) { if (free[i] > 0) l.z[i] = std::max(1.f, l.z[i] + float(std::min(l.z[i], 3000.f) * (0.05 * s.patch(i, std::max(17'000.0, 6 * now.cell)) + 0.03 * s.patch(i, std::max(7000.0, 3 * now.cell))) + 3 * s.dice(301, i))); });  // no land is so even that its rivers run straight. Several cells to a wave: a patch of one cell stays as a lone hill on a dry plain
      if (inner) {  // the slopes of the larger square are too coarse to go on from: low land that rises gently from its main rivers, and water makes the rest
        struct Reach { float far; I i, from; bool operator>(const Reach& o) const { return std::tie(far, i, from) > std::tie(o.far, o.i, o.from); } }; std::priority_queue<Reach, std::vector<Reach>, std::greater<>> open; std::vector<uint8_t> done(n); Floats low(n, 1e9f);
        for (I i = 0; i < n; i++) if (now.bed[i] < 1e9f) open.push({0, i, i});
        while (!open.empty()) { const Reach r = open.top(); open.pop(); if (done[r.i]) continue; done[r.i] = 1, low[r.i] = float(now.bed[r.from] + 0.03 * r.far); I nb[8]; s.near(r.i, nb); for (I j : nb) if (j != NONE && !done[j]) open.push({float(s.run(r.from, j)), j, r.from}); }
        s.each([&](I i) { if (free[i] > 0) l.z[i] = std::max(1.f, std::min(country[i], low[i]) + float(10 * s.dice(301, i))); });
      } }
    else {
      auto fine = [&](const Floats& v) { Floats r(n); s.each([&](I i) { r[i] = float(at(v, side / 2, i, (double(i & (side - 1)) + 0.5 + by_e[i] / now.cell) / 2 - 0.5, (double((i >> now.bits) & (side - 1)) + 0.5 + by_n[i] / now.cell) / 2 - 0.5)); }); return r; };
      // Land that rivers built into the sea ends in a line through the wide cells, not along their sides: where half of the ground around is land
      Floats built(land->cells()), high(land->cells()); land->s.each([&](I i) { I nb[8]; land->s.near(i, nb); double all = 4, dry = land->z[i] > 0 ? 4 : 0, h = dry * land->z[i]; for (int k = 0; k < 8; k++) if (nb[k] != NONE) { const double w = k & 1 ? 1 : 2; all += w; if (land->z[nb[k]] > 0) dry += w, h += w * land->z[nb[k]]; } built[i] = float(dry / all), high[i] = dry > 0 ? float(h / dry) : 1; });
      l.z = fine(land->z), l.loose = fine(land->loose), l.load = fine(land->load), built = fine(built), high = fine(high);
      s.each([&](I i) {
        l.load[i] *= 0.25f; if (l.sea[i] != 1) { if (l.z[i] <= 0) l.z[i] = 1; return; }
        if (built[i] + 0.3 * s.patch(i, 6 * now.cell, 515) + 0.2 * s.patch(i, 2.7 * now.cell, 516) > 0.5) l.sea[i] = 0, l.z[i] = std::max(0.5f, std::min(l.z[i] > 0 ? l.z[i] : high[i], high[i])); else l.z[i] = std::min(now.ground[i], 0.f), l.loose[i] = now.buried[i];
      });
    }
    s.each([&](I i) { const int64_t x = i & (side - 1), y = i >> now.bits; if (!shore[i] && ((moves.empty() && now.keep[i] >= 0.5f) || (!now.other.empty() && now.other[i] >= 0.5f) || (inner && !l.inflow.empty() && (x == 0 || y == 0 || x == side - 1 || y == side - 1)))) l.sea[i] = 2, l.z[i] = now.ground[i]; });  // water leaves a square inside a larger one over its edge
    if (!moves.empty()) { l.held.assign(n, 1e9f); s.each([&](I i) { if (l.sea[i] == 0 && now.keep[i] >= 0.5f) l.held[i] = now.old_bed.empty() ? now.ground[i] : std::min(now.ground[i], now.old_bed[i]); }), l.hold(); }
    const bool finished = in.empty() && !done.empty(); if (finished) s.each([&](I i) { if (done[i] < 1e9f && !l.own(i)) l.sea[i] = done[i] > 0 ? 2 : 1, l.z[i] = done[i]; });  // the pieces before this one lie as they are
    if (!l.side.empty() && !l.inflow.empty()) for (I i = 0; i < n; i++) if (l.inflow[i] > 0 && (!l.own(i) || l.sea[i])) {  // the border lay a little elsewhere on wider cells: the river comes in at the lowest place near by
      const int64_t x = i & (side - 1), y = i >> now.bits; I best = NONE; for (int64_t far = 1; far <= 24 && best == NONE; far++) for (int64_t v = std::max<int64_t>(0, y - far); v <= std::min(side - 1, y + far); v++) for (int64_t u = std::max<int64_t>(0, x - far); u <= std::min(side - 1, x + far); u++) if (const I j = I(v * side + u); std::max(std::llabs(u - x), std::llabs(v - y)) == far && l.own(j) && !l.sea[j] && (best == NONE || l.z[j] < l.z[best])) best = j;
      for (Floats* f : {&l.inflow, &l.brought, &l.upstream}) { if (best != NONE && !in.empty()) (*f)[best] += (*f)[i]; (*f)[i] = 0; }
    }
    if (!now.passing.empty()) {  // rivers of other pieces that come into the strip with all their water, to the lowest place there
      for (Floats* f : {&l.inflow, &l.brought, &l.upstream}) if (f->empty()) f->assign(n, 0);
      for (I i = 0; i < n; i++) if (now.passing[i] > 0) { I best = NONE; const int64_t x = i & (side - 1), y = i >> now.bits, far = 1 + std::llround(4000 / now.cell); for (int64_t v = std::max<int64_t>(0, y - far); v <= std::min(side - 1, y + far); v++) for (int64_t u = std::max<int64_t>(0, x - far); u <= std::min(side - 1, x + far); u++) if (const I j = I(v * side + u); !l.own(j) && !l.sea[j] && (best == NONE || l.z[j] < l.z[best])) best = j;
        if (best != NONE) l.inflow[best] += now.passing[i], l.brought[best] += now.passing_load[i], l.upstream[best] += now.passing_area[i]; }
    }
    l.runoff_mean = LAND_RUNOFF, l.take_course(now.course); const double dt = years / steps;
    for (int k = 0; k < steps; k++) {
      const Floats at = mean(l.z, wide, reach); s.each([&](I i) { rise[i] = l.sea[i] || shore[i] ? 0 : float(std::clamp(double(country[i]) - at[i], 0.0, rules.push * dt)); l.z[i] += rise[i]; l.uplift[i] = float(rise[i] / dt); });
      if (!l.held.empty() && (k == 0 || k == steps / 2)) s.each([&](I i) { if (!l.sea[i]) l.z[i] = std::max(0.5f, now.ground[i] + (l.z[i] - now.ground[i]) * std::min(1.f, PLACE_SIDE * now.moves[i])); }), l.hold();  // round ground that stays the land passes over into the new, and water goes on shaping it
      if (k == 0 || k == steps / 2) l.lose_heads();
      l.keep_course(), l.cut_course(k == 0 || k == steps - 1);  // as fast as the land rises
      l.flood_sea(false); if (k == 0 || k == steps / 2) l.open_ways(now.moves); else l.drain();
      l.gather_flow(); if (k >= steps / 2) l.widen(around(s, l.z, std::max(1, int(300 / now.cell))), around(s, l.hard, std::max(1, int(300 / now.cell))));
      l.hold(), l.lay_bare(k, now.cell);
      l.wear_down(dt), l.fill_bowls(), l.slide(dt, 2), l.soak(dt), l.hold(); if (inner) s.each([&](I i) { if (now.bed[i] < 1e9f && !l.sea[i]) l.z[i] = now.bed[i]; }); s.each([&](I i) { if (l.sea[i]) l.waiting[i] = 0; });  // what builds no delta goes to the deep sea
    }
    printf("  cells of %.0f m, %d steps of %.0f years: %.0f s\n", now.cell, steps, dt, omp_get_wtime() - begun), fflush(stdout);
    land = std::move(next); years = inner ? 0.15 * rules.years : rules.years / 5, steps = std::max(10, rules.steps / 3);
  }
  if (!inner) {  // the sea rises and drowns the mouths of the valleys. Since then rivers fill them with their mud, and the strong ones build land beyond
    Land& l = *land; l.s.each([&](I i) { l.z[i] -= low; if (l.sea[i] == 1 || (today[i] && l.z[i] <= 0)) l.sea[i] = 1; else if (l.sea[i] == 2 && l.z[i] <= 0) l.sea[i] = 1; });
    for (Floats* f : {&done, &l.held}) for (float& z : *f) if (z < 1e9f) z -= low;
    l.flood_sea(false), l.drain(), l.gather_flow(), l.wear_down(SEA_STANDS), l.fill_bowls(), l.build_deltas(SEA_STANDS), l.hold(); l.s.each([&](I i) { if (l.sea[i]) l.waiting[i] = 0; else if (l.stays(i) && l.z[i] <= 0) l.sea[i] = 1; });
  }
  land->wetter = 1; rest(*land, years), land->hold();
  // Mud has filled the small lakes. What is wide or deep stays
  const auto silt_up = [&] { std::vector<uint8_t> seen(land->cells()); Floats far; I nb[8]; auto wet = [&](I i) { return !land->sea[i] && land->lake[i] > land->z[i]; };
    for (I a = 0; a < land->cells(); a++) if (!seen[a] && wet(a)) {
      std::vector<I> pond{a}; seen[a] = 1; double room = 0, wide = 0, mud = 0; for (size_t k = 0; k < pond.size(); k++) { const I i = pond[k]; mud = std::max(mud, double(land->load[i])); wide += land->s.area[i], room += land->s.area[i] * (land->lake[i] - land->z[i]); land->s.near(i, nb); for (I j : nb) if (j != NONE && !seen[j] && wet(j) && land->lake[j] == land->lake[a]) seen[j] = 1, pond.push_back(j); }
      if (wide > 1e8) printf("  lake of %.0f km2, %.0f m deep\n", wide / 1e6, room / wide);
      if (room < std::max(SMALL_LAKE, wide) * SHALLOW || room < mud * LAKE_LIFE) {  // the floor falls a hair's breadth along the way that a winding river takes to the outlet
        using Way = std::pair<float, I>; std::priority_queue<Way, std::vector<Way>, std::greater<>> open; for (I i : pond) if (far.resize(land->cells(), 1e9f); land->to[i] == i || !wet(land->to[i]) || land->lake[land->to[i]] != land->lake[i]) far[i] = 0, open.push({0, i});
        while (!open.empty()) { const auto [run, i] = open.top(); open.pop(); if (run > far[i]) continue; land->s.near(i, nb); for (I j : nb) if (j != NONE && wet(j) && land->lake[j] == land->lake[i]) if (const float to = run + float(land->s.run(i, j) * (1 + 0.9 * land->s.patch(j, 12 * cell, 88))); to < far[j]) far[j] = to, open.push({to, j}); }
        for (I i : pond) land->loose[i] += land->lake[i] - land->z[i], land->z[i] = land->lake[i] + 2e-6f * std::min(far[i], 1e6f);
      }
      else for (size_t k = 0; k < pond.size(); k++) { const I i = pond[k]; const float level = land->lake[a]; land->s.near(i, nb); for (I j : nb) if (j != NONE && !seen[j] && !land->sea[j] && land->to[j] == i && land->z[j] < level + LAKE_SHORE) seen[j] = 1, pond.push_back(j), land->z[j] = std::min(land->z[j], level - 1); }  // waves wash bars and mud banks away: one shore, one sheet of water
    } };
  silt_up(), land->hold();
  if (!done.empty() && !land->inflow.empty()) land->s.each([&](I i) { if (land->inflow[i] <= 0) return; I nb[8]; land->s.near(i, nb); for (I j : nb) if (j != NONE && !land->own(j) && done[j] < 1e9f) land->z[i] = std::min(land->z[i], std::max(done[j], 0.1f)); });  // a river does not come in uphill
  land->drain(), land->gather_flow(), land->even_out(cell), land->widen(around(land->s, land->z, std::max(1, int(300 / cell))), around(land->s, land->hard, std::max(1, int(300 / cell)))), land->slide(1, 30), land->soak(2000);
  if (!moves.empty()) {  // round ground that stays the new land passes over into the old
    const Floats &old = fields["ground"], &bed = fields["old_bed"]; land->s.each([&](I i) { land->held[i] = moves[i] <= 0 && land->sea[i] != 2 ? bed.empty() ? old[i] : std::min(old[i], bed[i]) : 1e9f; if (land->sea[i] == 2 || moves[i] * PLACE_SIDE >= 1) return; land->z[i] = old[i] + (land->z[i] - old[i]) * PLACE_SIDE * moves[i]; if (land->z[i] > 0) land->sea[i] = 0; }); land->flood_sea(false);
    land->lose_heads(), land->cut_course(), land->open_ways(moves), land->slide(1, 30), land->hold(), land->cut_course(true), land->open_ways(moves);
  }
  land->drain(), land->gather_flow();
  silt_up(), land->hold(), land->open_ways(moves), land->gather_flow();  // the floors were dented by their rivers
  fields["piece"] = piece; const Floats given = have("ground");
  write([&](const char* name) { Floats& f = fields[name]; f.resize(land->cells()); return std::span<float>(f); }, *land, years);
  { const Floats &flow = fields["discharge"]; Floats& water = fields["water"]; land->s.each([&](I i) { if (!land->sea[i] && width(flow[i], rules.gravity) > 0.3 * cell) water[i] = std::max(water[i], float(depth(flow[i], rules.gravity))); }); }  // rivers wide enough to be seen
  if (Floats &e = fields["shift_e"], &n = fields["shift_n"]; e.size() == land->cells() && !inner) {  // where the rock of each place comes from in all
    const int64_t side = int64_t(1) << side_bits; const Floats e0 = e, n0 = n; land->s.each([&](I i) { const int64_t x = std::clamp<int64_t>(int64_t(i & (side - 1)) + std::lround(moved_e[i] / cell), 0, side - 1), y = std::clamp<int64_t>(int64_t((i >> side_bits) & (side - 1)) + std::lround(moved_n[i] / cell), 0, side - 1); const size_t k = size_t((int64_t(i >> 2 * side_bits) * side + y) * side + x); const auto [a, b] = land->s.eastward(i, moved_e[i] / cell, moved_n[i] / cell); e[i] = float(a + e0[k]), n[i] = float(b + n0[k]); });
  }
  // The points of the mesh stand up to 0.4 of a cell from the middles of their cells. The river keeps the height of its point, the ground gets that of the middle, on the slope through its neighbours
  Floats& ground = fields["ground"]; fields["river_height"] = ground; { Floats& bed = fields["river_height"]; const Order& o = land->order; o.up([&](size_t p) { const I i = o.cell[p]; if (!land->sea[i] && land->lake[i] <= land->z[i]) for (I c = o.first[p]; c < o.first[p + 1]; c++) if (const I j = o.cell[c]; land->lake[j] <= land->z[j]) bed[i] = std::min(bed[i], bed[j]); }); }  // never up, but for the floor of a lake
  const Floats point = ground; Floats middle = ground; const Shape& s = land->s; const double R = s.g.radius;
  s.each([&](I i) {
    if (land->sea[i] || land->stays(i)) return;
    const V3 e = s.east(i), north = s.north(i); I nb[8]; s.near(i, nb); double xx = 0, xy = 0, yy = 0, xz = 0, yz = 0, low = point[i], high = point[i];
    for (I j : nb) if (j != NONE) { const V3 d{double(s.px[j]) - s.px[i], double(s.py[j]) - s.py[i], double(s.pz[j]) - s.pz[i]}; const double x = dot(d, e) * R, y = dot(d, north) * R, z = double(point[j]) - point[i], w = 1 / (x * x + y * y); xx += w * x * x, xy += w * x * y, yy += w * y * y, xz += w * x * z, yz += w * y * z, low = std::min(low, double(point[j])), high = std::max(high, double(point[j])); }
    const double d = xx * yy - xy * xy; if (d < 1e-6) return;
    const V3 off = s.to_middle(i); const double x = dot(off, e) * R, y = dot(off, north) * R;
    middle[i] = float(std::clamp(point[i] + (x * (xz * yy - yz * xy) + y * (yz * xx - xz * xy)) / d, land->z[i] > 0 ? std::max(low, 0.1) : low, high));
  });
  // A cell holds the mean of its area, not one point of it. Beds of streams stay, but where a cell is wider than a gorge it holds the walls and part of the land above them too. river_height keeps the bed
  const Floats& area = fields["catchment"];
  s.each([&](I i) {
    ground[i] = land->stays(i) ? given[i] : middle[i]; if (land->sea[i] || land->stays(i)) return;
    I nb[8]; s.near(i, nb); double sum = 4 * middle[i], all = 4; for (int k = 0; k < 8; k++) if (nb[k] != NONE && !land->sea[nb[k]]) { const double w = k & 1 ? 1 : 2; sum += w * middle[nb[k]], all += w; }
    const double by_river = stream(std::exp2(double(area[i])), cell); ground[i] += float((sum / all - middle[i]) * (1 - by_river)); if (cell < WIDE_CELL || land->lake[i] > land->z[i]) return;
    double rim = 0, much = 0; for (I j : nb) if (j != NONE && !land->sea[j]) { const double w = 1 - stream(std::exp2(double(area[j])), cell) + 1e-3; rim += w * middle[j], much += w; }
    const double high = much > 0 ? rim / much - middle[i] : 0; if (high <= 0) return;
    const double floor = 0.5 * floor_width(std::exp2(double(area[i])), land->hard[i]) * GORGE / (GORGE + (land->sinks.empty() ? 0 : land->sinks[i])), side = std::max(0.0, 0.5 * cell - floor), steep = REST * 0.9, up = std::min(side, high / steep);  // floor, walls up to the rim, then level land
    ground[i] += float(by_river * (steep * up * up / 2 + high * (side - up)) / (0.5 * cell));
  });
}
}  // namespace cw
