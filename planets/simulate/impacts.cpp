#include "../state/world.hpp"
#include "impacts.hpp"
#include <cstdio>
#include <functional>
#include "../refine/craters.hpp"
namespace cw {
namespace {
constexpr double PI = 3.14159265358979323846;
constexpr double SHRINK = 0.045;  // lava loses this share of its depth as it cools and its gas holes close, so buried rims show through
constexpr double ROCK = 0.25;  // solid rock under the dust wears this much slower: old crater rims of our Moon are round over 1 km, not 2.5
constexpr int BLOCK = 64, TURN = 720;  // cells along a block, steps around a rim

// One large crater ready to be drawn: the mean profile, broken by single events at chance places. Lengths in radii.
struct Shape {
  static constexpr int BINS = 40; static constexpr double FAR = 12;  // the blanket reaches 12 radii
  int rows = 0, cols = 0;                                        // its table: rows from the rim out, columns around
  ImpactLaws::Profile profile; double r, flat, narrow = 1; V3 way{1, 0, 0}; bool complex;  // narrow: how much longer than wide, along `way`
  std::array<float, TURN + 1> wide;                              // where the rim stands, by direction
  struct Slide { double angle, half, at, thick, drop; }; std::vector<Slide> slides;  // a slice of the wall that slid down whole. at: 0 at its foot, 1 at the rim
  struct Block { double x, y, high, base, c, s, thin; }; std::vector<Block> blocks;  // the peak, the ring, the broken rim, rubble at the foot of the wall
  std::vector<std::vector<Block>> bin{BINS * BINS};              // the blocks that reach each part of a square 1.4 radii to each side
  std::vector<float> blanket;                                    // what landed there against the mean of its distance
  static int part(double x) { return std::clamp(int((x + 1.4) / 2.8 * BINS), 0, BINS - 1); }
  static double around(double x, double y) { return std::clamp((std::atan2(y, x) / (2 * PI) + 0.5) * TURN, 0.0, TURN - 1e-6); }
  static double apart(double a, double b) { return std::remainder(a - b, 2 * PI); }

  Shape(const Impact& i, double cell) : profile(ImpactLaws::fresh(i.d)), r(i.d / 2) {
    uint64_t h = i.id; auto chance = [&] { h += 0x9e3779b97f4a7c15ull; return double(mix(h) >> 11) * 0x1p-53; };
    const double de = ImpactLaws::lunar_size(i.d); complex = de > 14; flat = de < 10.9 ? 0.05 : std::min(0.75, 0.187 * std::pow(de, 0.249));
    // An angle of fall has the chance sin(2 a). Below 15 degrees, one in 15, the hole gets long: twice as long as wide at 5 degrees (Bottke 2000).
    if (const double fall = std::asin(std::sqrt(chance())) * 180 / PI, a = 2 * PI * chance(); fall < 15) narrow = 1 + std::min(1.0, (15 - fall) / 10), way = {std::cos(a), std::sin(a), 0};
    // The rim broke away in bites, each deepest in its middle: the outline gets corners between them.
    wide.fill(0); double mean = 0;
    for (int k = 0, n = de > 200 ? 26 : complex ? 16 : 7; k < n; k++) { double at = 2 * PI * (k + chance()) / n, half = 0.2 + 0.4 * chance(), deep = (de > 200 ? 0.2 : complex ? 0.09 : 0.03) * chance(); for (int j = 0; j <= TURN; j++) { double u = apart(2 * PI * j / TURN, at) / half; if (u * u < 1) wide[j] = std::max(wide[j], float(deep * (1 - u * u))); } }
    for (int j = 0; j < TURN; j++) mean += wide[j] / TURN;
    for (float& w : wide) w -= float(mean);
    if (complex && de < 200) for (int k = 0, n = std::clamp(int(16 + de / 10), 18, 34); k < n; k++) {
      double at = 1.04 - 0.85 * k / n * (0.75 + 0.25 * chance()), size = std::pow(chance(), 1.3);  // from the rim down
      slides.push_back({2 * PI * chance() - PI, 0.10 + 0.75 * size, at, (0.16 + 0.24 * chance()) * std::min(1.0, 0.55 + 12 / de), 0.3 + 0.5 * chance()});
    }
    auto block = [&](double at, double angle, double high, double slope) { double a = PI * chance(); blocks.push_back({at * std::cos(angle), at * std::sin(angle), high, high / slope, std::cos(a), std::sin(a), 1 + 1.2 * chance()}); };
    const double ring = 0.14 * std::pow(de, 1.21) / de, km = 1000 / r, wall = 1 - flat;
    if (de > 200) {  // a ring of mountains, and broken blocks of crust along the rim
      for (int k = 0; k < 2400; k++) { double at = 0.62 + 0.68 * chance(); block(at, 2 * PI * chance(), km * (0.15 + 3.2 * std::pow(chance(), 5)) * std::exp(-10 * (at - 1) * (at - 1)), 0.16 + 0.24 * chance()); }
      for (int k = 0; k < 160; k++) block(ring * (0.9 + 0.2 * chance()), 2 * PI * chance(), km * std::min(2.2, 0.7 + de / 400) * (0.15 + 1.05 * std::pow(chance(), 2)), 0.25 + 0.15 * chance());
    } else if (de > 20) {  // rock that sprang up in the middle stands as a heap of broken pieces
      double high = 0.032 * std::pow(de, 0.9) * km, lean = PI * chance();
      for (int k = 0; k < 90; k++) { double q = 0.15 * std::sqrt(-std::log(1 - 0.98 * chance())), a = 2 * PI * chance(), x = q * std::cos(a), y = 0.55 * q * std::sin(a); block(std::hypot(x, y), std::atan2(y, x) + lean, high * std::exp(-q * q / 0.03) * (k < 3 ? 1 : 0.25 + 0.7 * chance()), 0.35 + 0.25 * chance()); }
    }
    if (complex) for (int k = 0; k < 22; k++) {  // each large slide spills a tongue of rubble over the floor
      double at = flat - 0.3 * wall * chance() * chance() + 0.35 * wall * chance(), angle = 2 * PI * chance(), wide = 0.03 + 0.12 * chance(), high = -0.07 * profile[0] * chance();
      for (int j = 0; j < 45; j++) block(at + wide * (chance() + chance() - 1), angle + wide / at * (chance() + chance() - 1) * 1.6, high * std::pow(chance(), 2), 0.18 + 0.2 * chance());
    }
    for (auto& b : blocks) for (int v = part(b.y - b.base); v <= part(b.y + b.base); v++) for (int u = part(b.x - b.base); u <= part(b.x + b.base); u++) bin[v * BINS + u].push_back(b);
    if (complex && r > 10 * cell) lay(chance);  // the largest clumps are a twentieth of the radius
  }
  // The blanket lands in clumps: round heaps near the rim, then long streaks along the way they flew; far out only a few jets reach (Oberbeck 1975).
  template <class C> void lay(C&& chance) {
    const double finer = std::cbrt(std::max(1.0, r / 20000)); rows = int(180 * finer), cols = int(720 * finer);  // larger impacts break rock into relatively smaller pieces (Singer 2020)
    blanket.assign(size_t(rows) * cols, 0.f); const double step = std::log(FAR) / rows, turn = 2 * PI / cols; struct Jet { double angle, spread, reach; }; std::vector<Jet> jets;
    for (int k = 0, n = 30 + int(30 * chance()); k < n; k++) jets.push_back({2 * PI * chance(), 0.006 + 0.03 * chance() * chance(), 2 * std::pow(FAR / 2, std::pow(chance(), 1.6))});
    for (int k = 0, count = int(12000 * finer * finer); k < count; k++) {
      double out = -0.05 + (std::log(FAR) + 0.05) * std::pow(chance(), 1.5), angle = 2 * PI * chance(), far = std::exp(out), size = std::min(0.05, 0.006 / std::sqrt(1 - 0.985 * chance())) / (1 + 0.15 * far) / finer, length = size * (1 + 4 * std::clamp((far - 1.1) / 0.9, 0.0, 1.0)), aside = chance() + chance() + chance() - 1.5;
      if (chance() < 0.9 * std::clamp((far - 1.6) / 1.6, 0.0, 1.0)) { const Jet& j = jets[size_t(chance() * double(jets.size()))]; if (far > j.reach) continue; angle = j.angle + aside * j.spread; }
      const int up = int(2 * length / step) + 1, side = int(2 * size / turn) + 1, r0 = int(out / step), c0 = int(angle / turn);
      for (int v = std::max(0, r0 - up); v <= std::min(rows - 1, r0 + up); v++) for (int u = -side; u <= side; u++) {
        double p = (v * step - out) / (2 * length), q = u * turn / (2 * size), w = 1 - p * p - q * q; if (w > 0) blanket[size_t(v) * cols + size_t((c0 + u + 2 * cols) % cols)] += float(w * w * std::sqrt(size));
      }
    }
    for (int v = 0; v < rows; v++) { float* row = &blanket[size_t(v) * cols]; double sum = 1e-9; for (int u = 0; u < cols; u++) sum += row[u]; for (int u = 0; u < cols; u++) row[u] *= float(cols / sum); }
  }
  double landed(double k, double s) const {  // 1 is the mean of that distance
    if (blanket.empty()) return 1;
    k *= double(cols) / TURN; double v = std::clamp(std::log(std::max(s, 1.0)) / std::log(FAR) * rows, 0.0, rows - 1.001); int j = int(v), i = std::min(int(k), cols - 1), n = (i + 1) % cols; float t = float(k - i), w = float(v - j); const float *a = &blanket[size_t(j) * cols], *b = a + cols;
    return (a[i] + (a[n] - a[i]) * t) * (1 - w) + (b[i] + (b[n] - b[i]) * t) * w;
  }
  // Fresh dust, 0-1: all of the blanket near the rim, then only where clumps landed.
  double fresh(double x, double y, double s) const {
    if (s < 1.4) return 1;
    double far = std::log(s / 1.4) / std::log(FAR / 1.4); return std::clamp((1 - far) * 1.6, 0.0, 1.0) * std::clamp(landed(around(x, y), s) * (0.8 - 0.65 * far) + 1 - 4 * far, 0.0, 1.0);
  }
  double height(double x, double y, double s) const {  // height / radius
    const double k = around(x, y); int e = int(k); const double near = std::pow(std::min(s, 1.0), 3); double q = s / (1 + near * (wide[e] + (wide[e + 1] - wide[e]) * (k - e)));
    if (complex && q > flat && q < 1.02) {  // the top of a slide is level: its outer edge went down, its foot moved in
      double t = (q - flat) / (1 - flat), angle = k * 2 * PI / TURN - PI;
      for (auto& l : slides) {
        double u = apart(angle, l.angle) / l.half; if (u * u >= 1) continue;
        double middle = l.at - l.thick * (0.5 + 0.7 * u * u), v = std::fabs(t - middle) / (0.5 * l.thick); if (v >= 1) continue;
        double hold = std::min(1.0, (1 - v) / 0.35) * std::min(1.0, 3 * (1 - u * u)); t += (middle - t) * hold * l.drop;
      }
      q = flat + std::max(t, 0.0) * (1 - flat);
    }
    double j = std::min(q * ImpactLaws::STEPS, ImpactLaws::WIDTH - 1.001); int i = int(j); double z = profile[i] + (profile[i + 1] - profile[i]) * (j - i);
    if (q > 1) z *= 1 + std::min(0.4, 0.4 * (q - 1)) * (std::min(landed(k, s), 4.0) - 1);
    if (s < 1.4) { double m = 0; for (auto& b : bin[part(y) * BINS + part(x)]) { double dx = x - b.x, dy = y - b.y, u = std::hypot(dx * b.c + dy * b.s, (dy * b.c - dx * b.s) * b.thin) / b.base; if (u < 1) m = std::max(m, b.high * (1 - u)); } z += m; }
    return z;
  }
};

struct Planet3 {  // positions of all cells, and blocks of cells with their middle and size
  const Grid& g; std::vector<std::array<float, 3>> at; int64_t per, count; std::vector<V3> middle; std::vector<float> size;
  explicit Planet3(const Grid& grid) : g(grid), at(size_t(grid.cells)), per(grid.n / BLOCK), count(6 * per * per), middle(size_t(count)), size(size_t(count)) {
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < g.cells; i++) { V3 d = g.middle(i); at[i] = {float(d.x), float(d.y), float(d.z)}; }
#pragma omp parallel for schedule(static)
    for (int64_t b = 0; b < count; b++) {
      int f = int(b / (per * per)); int64_t x = b % per * BLOCK, y = b / per % per * BLOCK; auto corner = [&](int64_t u, int64_t v) { return direction(f, 2.0 * u / g.n - 1, 2.0 * v / g.n - 1); };
      middle[b] = corner(x + BLOCK / 2, y + BLOCK / 2); double far = 0; for (int k = 0; k < 4; k++) far = std::max(far, length(corner(x + k % 2 * BLOCK, y + k / 2 * BLOCK) - middle[b])); size[b] = float(far);
    }
  }
  template <class F> void cells(int64_t b, F&& f) const { int64_t s = (b / (per * per) * g.n + b / per % per * BLOCK) * g.n + b % per * BLOCK; for (int y = 0; y < BLOCK; y++) for (int x = 0; x < BLOCK; x++) f(s + y * g.n + x); }
  std::vector<int> touching(V3 c, double metres) const { std::vector<int> r; for (int64_t b = 0; b < count; b++) if (length(middle[b] - c) < metres / g.radius + size[b]) r.push_back(int(b)); return r; }
};

// The first crust froze thinner on the side that its planet warmed, and slow currents below left swells. It floats on the mantle: 10 km less crust stands
// 1.8 km lower. On our Moon that is 1.9 km between the middle of its shape and of its mass, and it is why the lava came up on one side.
float first_crust(V3 d, V3 faces) {
  constexpr double LEAN = 1900, SWELL = 900; constexpr int SWELLS = 40;
  static const auto swells = [] {
    std::array<std::array<double, 5>, SWELLS> all; uint64_t h = 0xC2057; auto chance = [&] { h += 0x9e3779b97f4a7c15ull; return double(mix(h) >> 11) * 0x1p-53; };
    for (auto& s : all) { double z = 2 * chance() - 1, a = 2 * PI * chance(), r = std::sqrt(1 - z * z), wide = 0.18 + 0.5 * chance(); s = {r * std::cos(a), r * std::sin(a), z, 1 / (wide * wide), (2 * chance() - 1) * SWELL * wide / 0.4}; }
    return all;
  }();
  double h = -LEAN * dot(d, faces); for (auto& s : swells) h += s[4] * std::exp(-2 * (1 - (d.x * s[0] + d.y * s[1] + d.z * s[2])) * s[3]);
  return float(h);
}

double total(const Grid& g, std::span<const float> h) {
  double sum = 0;
#pragma omp parallel for reduction(+ : sum)
  for (int64_t i = 0; i < g.cells; i++) sum += h[i] * g.area(i);
  return sum;
}
}  // namespace

void impacts(World& world, const ImpactRules& rules) {
  const Grid& g = world.grid; const ImpactLaws& laws = ImpactLaws::get(); const Planet3 planet(g); const double cell = g.radius * PI / 2 / double(g.n);
  auto ground = world.field("ground"), since = world.field("impacts"), rock = world.field("rock"), surface = world.field("surface_age"), dust = world.field("dust_age"), loose = world.field("loose"), grain = world.field("grain"), sorting = world.field("sorting"), roundness = world.field("roundness"); std::vector<float> other(size_t(g.cells));
#pragma omp parallel for
  for (int64_t i = 0; i < g.cells; i++) ground[i] = first_crust(g.middle(i), rules.faces), since[i] = float(std::log2(ImpactLaws::CRUST)), rock[i] = 16, dust[i] = years_of(since[i]), sorting[i] = 0.1f, roundness[i] = 0.1f;

  std::vector<uint8_t> thin(size_t(g.cells));  // crust broken by a basin: lava finds its way up here

  std::vector<Impact> list;
#pragma omp parallel for schedule(dynamic) collapse(2)
  for (int size = STORED_CRATERS; size < ImpactLaws::LAST; size++) for (int f = 0; f < 6; f++) {
    std::vector<Impact> own; int64_t n = laws.buckets(size); for (int64_t y = 0; y < n; y++) for (int64_t x = 0; x < n; x++) laws.bucket(size, f, x, y, [&](const Impact& i) { own.push_back(i); });
#pragma omp critical
    list.insert(list.end(), own.begin(), own.end());
  }
  const size_t direct = list.size(); for (size_t k = 0; k < direct; k++) { const Impact p = list[k]; crater::thrown(p, p.at(), 1e9, std::ldexp(1.0, STORED_CRATERS), 1e9, [&](const Impact& i) { list.push_back(i); }); }
  std::sort(list.begin(), list.end(), [](const Impact& a, const Impact& b) { return a.u != b.u ? a.u > b.u : a.id < b.id; });
  float widest = 0; for (auto& i : list) widest = std::max(widest, i.d);
  printf("%zu impacts and %zu craters of thrown rock over %.1f km, the widest %.0f km\n", direct, list.size() - direct, std::ldexp(1.0, STORED_CRATERS) / 1000, widest / 1000);
  auto reach = [](const Impact& i) { return i.u < 8.4e-4 ? 12.0 : double(ImpactLaws::REACH); };  // rays fade in a thousand million years
  std::vector<std::vector<int>> touch(list.size());
#pragma omp parallel for schedule(dynamic, 64)
  for (size_t k = 0; k < list.size(); k++) touch[k] = planet.touching(list[k].at(), reach(list[k]) * list[k].d / 2);

  auto beside = [&](int64_t i, int64_t dx, int64_t dy) {  // the cell dx, dy further, over cube edges too
    const int64_t f = i / (g.n * g.n), y = i / g.n % g.n + dy, x = i % g.n + dx; return x >= 0 && y >= 0 && x < g.n && y < g.n ? i + dy * g.n + dx : g.index(wrap(g.n, {int(f), x, y}));
  };
  // Debris lands at speed and stirs up the ground (Oberbeck 1975). For a moment a layer as thick as the blanket runs like a liquid down to slopes of
  // 1 degree: floors of older craters fill up flat, while high ground loses no more than that layer and keeps its edges.
  std::vector<float> loosened(size_t(g.cells));
  auto surge = [&](size_t k, V3 c, float rim, double unit_r) {
    const int passes = std::min(40, int(0.7 * g.radius / unit_r / cell)); if (passes < 4) return;
    struct Own { int64_t i; float h, a; }; std::vector<Own> own; const std::vector<int>& blocks = touch[k]; const bool many = blocks.size() > 200; const float rest = float(0.0175 * cell);
    for (int b : blocks) planet.cells(b, [&](int64_t i) {
      double s = length(V3{planet.at[i][0], planet.at[i][1], planet.at[i][2]} - c) * unit_r; if (s > 3.9) return;
      own.push_back({i, 0, 0}); loosened[i] = float(rim * std::pow(std::max(s, 1.0), -3) * std::clamp(3 - s, 0.0, 1.0));
    });
    auto run = [&](int64_t from, int64_t to) { return std::min(0.2f * std::max(0.f, ground[from] - ground[to] - rest), 0.25f * loosened[from]); };
    for (int pass = 0; pass < passes; pass++) {
#pragma omp parallel for schedule(static) if (many)
      for (size_t n = 0; n < own.size(); n++) { const int64_t i = own[n].i; float d = 0; for (int64_t j : {beside(i, 1, 0), beside(i, -1, 0), beside(i, 0, 1), beside(i, 0, -1)}) d += run(j, i) - run(i, j); own[n].h = ground[i] + d, own[n].a = std::max(0.f, loosened[i] + d); }
#pragma omp parallel for schedule(static) if (many)
      for (size_t n = 0; n < own.size(); n++) ground[own[n].i] = own[n].h, loosened[own[n].i] = own[n].a;
    }
    for (auto& o : own) loosened[o.i] = 0;
  };
  // Dust darkens and reddens towards an end, by e in 500 million years. Where rays lay out a share of clean dust, the lightness mixes, not the age.
  auto mixed = [](float old, float young, double share) { const double a = std::exp(-std::exp2(old) / 5e8), b = std::exp(-std::exp2(young) / 5e8), m = a + share * std::max(0.0, b - a); return m > 1e-4 ? std::min(old, float(std::log2(-5e8 * std::log(m)))) : old; };
  auto strike = [&](size_t k) {
    const Impact& im = list[k]; const Shape shape(im, cell); const V3 c = im.at(), e = Grid::east(c), n = Grid::north(c); const std::vector<int>& blocks = touch[k]; const double unit_r = g.radius / shape.r; const float age = std::log2(im.u);
    const bool many = blocks.size() > 200, breaks = im.d > 2.5e5 * std::exp2(first_crust(c, rules.faces) / 1000.0);  // the thicker the crust, the wider the basin that lava needs to come up
    auto each = [&](double far, auto&& f) {  // every cell closer than `far` radii: number, x, y, distance
      const double limit = 2 * std::sin(std::min(far / unit_r, PI) / 2);
#pragma omp parallel for schedule(dynamic, 16) if (many)
      for (size_t b = 0; b < blocks.size(); b++) planet.cells(blocks[b], [&](int64_t i) {
        double dx = planet.at[i][0] - c.x, dy = planet.at[i][1] - c.y, dz = planet.at[i][2] - c.z, chord = std::sqrt(dx * dx + dy * dy + dz * dz); if (chord >= limit) return;
        double s = 2 * std::asin(std::min(1.0, chord / 2)), x = dx * e.x + dy * e.y + dz * e.z, y = dx * n.x + dy * n.y + dz * n.z, t = std::hypot(x, y); s *= unit_r; double q = t > 0 ? s / t : 0; x *= q, y *= q;
        if (shape.narrow > 1) { double along = x * shape.way.x + y * shape.way.y, side = (y * shape.way.x - x * shape.way.y) * shape.narrow; x = along * shape.way.x - side * shape.way.y, y = along * shape.way.y + side * shape.way.x, s = std::hypot(along, side); if (s > far) return; }
        f(i, x, y, s);
      });
    };
    double m0 = 0, m1 = 0, m2 = 0, mr = 0;  // the ground before: its middle height and tilt inside 1.2 radii
    if (many) {
#pragma omp parallel for schedule(static) reduction(+ : m0, m1, m2, mr)
      for (size_t b = 0; b < blocks.size(); b++) planet.cells(blocks[b], [&](int64_t i) { V3 d{planet.at[i][0], planet.at[i][1], planet.at[i][2]}; double s = length(d - c) * unit_r; if (s < 1.2) { m0++; mr += ground[i]; m1 += ground[i] * dot(d, e) * unit_r; m2 += ground[i] * dot(d, n) * unit_r; } });
    } else each(1.2, [&](int64_t i, double x, double y, double) { m0++; mr += ground[i]; m1 += ground[i] * x; m2 += ground[i] * y; });
    if (!m0) return;
    const double mid = mr / m0, tx = im.d > 3e5 ? 0 : m1 / m0 / 0.36, ty = im.d > 3e5 ? 0 : m2 / m0 / 0.36;  // the mean of x*x in a disc of 1.2 is 0.36
    const double relax = im.d > 2.5e5 ? 1 - 0.45 * std::clamp(im.u / ImpactLaws::CRUST, 0.0, 1.0) : 1;     // hot young crust let old basins rise back
    const double part = cell * unit_r / g.radius / 2; auto mean = [&](double x, double y, double s) {  // over the cell; one point would turn a cliff into teeth
      if (!shape.complex) return shape.height(x, y, s);
      double sum = 0; for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) { double a = x + u * part, b = y + v * part; sum += (2 - std::abs(u)) * (2 - std::abs(v)) * shape.height(a, b, std::hypot(a, b)); }
      return sum / 16;
    };
    surge(k, c, float(shape.profile[ImpactLaws::STEPS] * shape.r * im.depth), unit_r);
    each(ImpactLaws::REACH, [&](int64_t i, double x, double y, double s) {
      double gone = std::clamp((1.35 - s) / 0.5, 0.0, 1.0); gone *= gone * (3 - 2 * gone);  // what stood here is dug out or shaken down
      double old = ground[i]; ground[i] = float(old + gone * (mid + tx * x + ty * y - old) + relax * im.depth * shape.r * mean(x, y, s));
      double c = std::clamp((1.8 - s) / 0.9, 0.0, 1.0); float cover = float(c * c * (3 - 2 * c)); since[i] -= std::max(0.f, since[i] - age) * cover;
      if (breaks && s < 0.8) thin[i] = 1;
      if (im.u >= 8.4e-4) dust[i] -= std::max(0.f, dust[i] - years_of(age)) * cover;
    });
    if (im.u < 8.4e-4) each(12, [&](int64_t i, double x, double y, double s) { dust[i] = mixed(dust[i], years_of(age), shape.fresh(x, y, s)); });
  };
  auto strike_all = [&](size_t from, size_t to) {  // craters that do not touch are made at the same time; the order of the others stays
    std::vector<int> wave(size_t(planet.count)); std::vector<std::vector<size_t>> waves;
    for (size_t k = from; k < to; k++) { int w = 0; for (int b : touch[k]) w = std::max(w, wave[b]); if (int(waves.size()) <= w) waves.resize(w + 1); waves[w].push_back(k); for (int b : touch[k]) wave[b] = w + 1; }
    for (auto& w : waves) {
      std::vector<size_t> small; for (size_t k : w) if (touch[k].size() > 200) strike(k); else small.push_back(k);
#pragma omp parallel for schedule(dynamic)
      for (size_t k = 0; k < small.size(); k++) strike(small[k]);
    }
  };
  // Small impacts level the ground. Only craters narrower than a shape wear it evenly, so wide shapes also feel craters that leave narrow ones alone.
  auto wear = [&](double u) {
    auto each = [&](std::span<float> to, auto&& f) {
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < g.cells; i++) to[i] = f(i);
    };
    auto around = [&](std::span<const float> h, int64_t i, int far) { return h[beside(i, far, 0)] + h[beside(i, -far, 0)] + h[beside(i, 0, far)] + h[beside(i, 0, -far)]; };
    const double fine = ROCK * laws.wear(2 * cell) * u / (cell * cell), wide = ROCK * laws.wear(8 * cell) * u / (cell * cell) - fine;
    const int passes = std::max(1, int(std::ceil(fine / 0.2))); const float a = float(fine / passes), b = float(wide / 16);
    std::span<float> now = other, low = loosened;
    each(now, [&](int64_t i) { return 0.2f * (ground[i] + around(ground, i, 1)); }); each(low, [&](int64_t i) { return 0.2f * (now[i] + around(now, i, 2)); });
    each(now, [&](int64_t i) { return ground[i] + b * (around(low, i, 4) - 4 * low[i]); }); each(ground, [&](int64_t i) { return now[i]; });
    each(low, [&](int64_t) { return 0.f; });
    for (int p = 0; p < passes; p++) { each(now, [&](int64_t i) { return ground[i] + a * (around(ground, i, 1) - 4 * ground[i]); }); each(ground, [&](int64_t i) { return now[i]; }); }
  };

  struct Stop { double u; const Flood* flood; }; std::vector<Stop> stops; for (int k = 1; k <= 24; k++) stops.push_back({ImpactLaws::CRUST * (1 - k / 24.0), nullptr});
  for (auto& f : rules.floods) stops.push_back({impacts_since(f.age), &f});
  std::sort(stops.begin(), stops.end(), [](const Stop& a, const Stop& b) { return a.u > b.u; });
  double u = ImpactLaws::CRUST; size_t done = 0;
  for (auto& stop : stops) {
    size_t to = done; while (to < list.size() && list[to].u > stop.u) to++;
    strike_all(done, to); wear(u - stop.u); done = to; u = stop.u;
    if (stop.flood) {
      double volume = 0, area = 0; const float age = float(std::log2(stop.u)), level = float(stop.flood->level);
      std::vector<int64_t> front; std::vector<uint8_t> wet(size_t(g.cells)); auto pour = [&](int64_t i) { if (!wet[i] && ground[i] < level) { wet[i] = 1; front.push_back(i); } };
      for (int64_t i = 0; i < g.cells; i++) if (thin[i]) pour(i);  // it rises to one level everywhere, and runs into all lower ground it can reach
      while (!front.empty()) {
        int64_t i = front.back(); front.pop_back(); double a = g.area(i), deep = level - ground[i]; volume += deep * a; area += a; ground[i] = float(level - SHRINK * deep); since[i] = age; dust[i] = years_of(age); rock[i] = 2;
        for (int k = 0; k < 8; k += 2) pour(g.neighbour(i, k));
      }
      printf("lava %.1f Gyr ago: %.1f%% of the moon, %.0f m deep on average\n", stop.flood->age, 100 * area / (4 * PI * g.radius * g.radius), volume / std::max(area, 1.0));
    }
  }
  double before = total(g, ground); printf("mass balance: mean ground %.2f m\n", before / (4 * PI * g.radius * g.radius));

  const int small = int(std::floor(std::log2(cell))) - 1; const int64_t tiles = g.n / 256;  // now the sizes that refinement will draw again, finer
#pragma omp parallel for schedule(dynamic) collapse(3)
  for (int f = 0; f < 6; f++) for (int64_t ty = 0; ty < tiles; ty++) for (int64_t tx = 0; tx < tiles; tx++) {
    std::vector<float> h(256 * 256), s(256 * 256), d(256 * 256), r(256 * 256), solid(256 * 256); auto at = [&](int y) { return size_t((f * g.n + ty * 256 + y) * g.n + tx * 256); };
    for (int y = 0; y < 256; y++) std::copy_n(&since[at(y)], 256, &s[y * 256]), std::copy_n(&dust[at(y)], 256, &d[y * 256]);
    Ground w{f, g.n, tx * 256, ty * 256, 256, 256, h.data(), s.data(), d.data(), r.data(), solid.data()}; add_craters(w, small, STORED_CRATERS - 1, small);
    for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) {
      size_t i = at(y) + x; int c = y * 256 + x; ground[i] += h[c], surface[i] = d[c], grain[i] = grain_of(r[c]), loose[i] = loose_of(s[c], r[c], 0);
    }
  }
}
}  // namespace cw
