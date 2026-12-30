#include "../state/world.hpp"
#include "impacts.hpp"
#include <cstdio>
#include <functional>
#include "../refine/craters.hpp"
namespace cw {
namespace {
constexpr double PI = 3.14159265358979323846;
constexpr double SHRINK = 0.045;  // lava loses this share of its depth as it cools and its gas holes close, so buried rims show through
constexpr int BLOCK = 64, TURN = 720;  // cells along a block, steps around a rim

// One large crater ready to be drawn: height / radius from the middle out, changed around the rim.
struct Shape {
  ImpactLaws::Profile profile; double r, flat, terrace; bool complex; int steps;
  std::array<float, TURN + 1> wide, slide, spray, ray;   // rim position, terrace shift, blanket thickness and bright rays by direction
  struct Block { double x, y, high, base; }; std::vector<Block> blocks;  // the peak, the ring and the broken rim, in radii
  static constexpr int BINS = 40; std::vector<std::vector<Block>> bin{BINS * BINS};  // the blocks that reach each part of a square 1.4 radii to each side
  static int part(double x) { return std::clamp(int((x + 1.4) / 2.8 * BINS), 0, BINS - 1); }
  explicit Shape(const Impact& i) : profile(ImpactLaws::fresh(i.d)), r(i.d / 2) {
    uint64_t h = i.id; auto chance = [&] { h += 0x9e3779b97f4a7c15ull; return double(mix(h) >> 11) * 0x1p-53; };
    const double de = ImpactLaws::lunar_size(i.d); complex = de > 14; flat = de < 10.9 ? 0.05 : std::min(0.75, 0.187 * std::pow(de, 0.249));
    steps = std::clamp(int(std::lround(1 + de / 25)), 2, 5); terrace = 0.85 * std::clamp((260 - de) / 100, 0.0, 1.0);  // hot rock under a basin flows instead
    auto waves = [&](std::array<float, TURN + 1>& t, int from, int to, double size, double fall) {  // slides start at chance places of the wall
      t.fill(0); double sum = 0; for (int m = from; m <= to; m++) sum += std::pow(double(from) / m, 2 * fall) / 2;
      for (int m = from; m <= to; m++) { double a = size / std::sqrt(sum) * std::pow(double(from) / m, fall), p = 2 * PI * chance(); for (int k = 0; k <= TURN; k++) t[k] += float(a * std::cos(m * 2 * PI * k / TURN + p)); }
    };
    waves(wide, 2, complex ? 30 : 9, de > 200 ? 0.045 : complex ? 0.03 : 0.012, de > 200 ? 1.3 : 0.8); waves(slide, 1, 14, 1.3, 0.5); waves(spray, 5, 90, 0.35, 0.35); waves(ray, 3, 60, 1, 0.3);
    auto block = [&](double at, double angle, double high, double slope) { blocks.push_back({at * std::cos(angle), at * std::sin(angle), high, high / slope}); };
    const double ring = 0.14 * std::pow(de, 1.21) / de, km = 1000 / r;
    if (de > 200) {  // a ring of mountains, and broken blocks of crust along the rim
      for (int k = 0; k < 400; k++) { double at = 0.72 + 0.5 * chance(); block(at, 2 * PI * chance(), km * (0.3 + 1.7 * chance() * chance()) * std::exp(-12 * (at - 1) * (at - 1)), 0.2 + 0.2 * chance()); }
      int n = 26; for (int k = 0; k < n; k++) block(ring * (0.93 + 0.14 * chance()), 2 * PI * (k + 0.9 * chance()) / n, km * std::min(2.2, 0.7 + de / 400) * (0.5 + 0.7 * chance()), 0.22);
    }
    else if (de > 20) { int n = 4 + int(5 * chance()); double high = 0.032 * std::pow(de, 0.9) * km; for (int k = 0; k < n; k++) block(0.13 * std::sqrt(chance()), 2 * PI * chance(), high * (k ? 0.35 + 0.6 * chance() : 1), 0.38); }
    for (auto& b : blocks) for (int v = part(b.y - b.base); v <= part(b.y + b.base); v++) for (int u = part(b.x - b.base); u <= part(b.x + b.base); u++) bin[v * BINS + u].push_back(b);
  }
  static float turn(const std::array<float, TURN + 1>& t, double k) { int i = int(k); return t[i] + (t[i + 1] - t[i]) * float(k - i); }
  // Fresh dust: whole blanket to 2 radii, then rays, thinner and more broken with distance (Oberbeck 1975). 0-1.
  double fresh(double x, double y, double s) const {
    if (s < 2) return 1;
    double k = std::clamp((std::atan2(y, x) / (2 * PI) + 0.5) * TURN, 0.0, TURN - 1e-6), far = std::log2(s / 2), t = turn(ray, k), clumps = 0.65 + 0.35 * std::sin(9 * far + 5 * turn(slide, k));
    return std::clamp(1 - far / 2.6, 0.0, 1.0) * std::clamp(1 - far * 2 + 2 * std::max(0.0, t - 0.25 * far) * clumps, 0.0, 1.0);
  }
  // x, y in radii. Gives height / radius.
  double height(double x, double y, double s) const {
    double k = (std::atan2(y, x) / (2 * PI) + 0.5) * TURN; k = std::clamp(k, 0.0, TURN - 1e-6);
    double near = std::clamp(s * 2 - 0.4, 0.0, 1.0), q = s / (1 + near * turn(wide, k));
    if (terrace > 0 && complex && q > flat && q < 1) {  // the wall slid down in steps
      double t = (q - flat) / (1 - flat), a = 2 * PI * steps; t += terrace / a * (std::sin(a * t + turn(slide, k)) - std::sin(double(turn(slide, k)))) * std::min(1.0, 4 * (1 - t)); q = flat + std::clamp(t, 0.0, 1.0) * (1 - flat);
    }
    double j = std::min(q * ImpactLaws::STEPS, ImpactLaws::WIDTH - 1.001); int i = int(j); double z = profile[i] + (profile[i + 1] - profile[i]) * (j - i);
    if (q > 1) z *= 1 + std::clamp(q - 1, 0.0, 1.0) * std::max(-0.9f, turn(spray, k));
    if (s < 1.4) { double m = 0; for (auto& b : bin[part(y) * BINS + part(x)]) { double u = std::hypot(x - b.x, y - b.y) / b.base; if (u < 1) m = std::max(m, b.high * (1 - u) * (1 + 0.5 * u)); } z += m; }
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
  for (int64_t i = 0; i < g.cells; i++) ground[i] = 0, since[i] = float(std::log2(ImpactLaws::CRUST)), rock[i] = 16, dust[i] = years_of(since[i]), sorting[i] = 0.1f, roundness[i] = 0.1f;

  std::vector<uint8_t> thin(size_t(g.cells));  // crust broken by a basin: lava finds its way up here

  std::vector<Impact> list;
#pragma omp parallel for schedule(dynamic) collapse(2)
  for (int size = STORED_CRATERS; size < ImpactLaws::LAST; size++) for (int f = 0; f < 6; f++) {
    std::vector<Impact> own; int64_t n = laws.buckets(size); for (int64_t y = 0; y < n; y++) for (int64_t x = 0; x < n; x++) laws.bucket(size, f, x, y, [&](const Impact& i) { own.push_back(i); });
#pragma omp critical
    list.insert(list.end(), own.begin(), own.end());
  }
  std::sort(list.begin(), list.end(), [](const Impact& a, const Impact& b) { return a.u != b.u ? a.u > b.u : a.id < b.id; });
  float widest = 0; for (auto& i : list) widest = std::max(widest, i.d);
  printf("%zu impacts over %.1f km, the widest %.0f km\n", list.size(), std::ldexp(1.0, STORED_CRATERS) / 1000, widest / 1000);
  auto reach = [](const Impact& i) { return i.u < 8.4e-4 ? 12.0 : double(ImpactLaws::REACH); };  // rays fade in a thousand million years
  std::vector<std::vector<int>> touch(list.size());
#pragma omp parallel for schedule(dynamic, 64)
  for (size_t k = 0; k < list.size(); k++) touch[k] = planet.touching(list[k].at(), reach(list[k]) * list[k].d / 2);

  auto strike = [&](size_t k) {
    const Impact& im = list[k]; const Shape shape(im); const V3 c = im.at(), e = Grid::east(c), n = Grid::north(c); const std::vector<int>& blocks = touch[k]; const double unit_r = g.radius / shape.r; const float age = std::log2(im.u);
    const bool many = blocks.size() > 200;
    auto each = [&](double far, auto&& f) {  // every cell closer than `far` radii: number, x, y, distance
      const double limit = 2 * std::sin(std::min(far / unit_r, PI) / 2);
#pragma omp parallel for schedule(dynamic, 16) if (many)
      for (size_t b = 0; b < blocks.size(); b++) planet.cells(blocks[b], [&](int64_t i) {
        double dx = planet.at[i][0] - c.x, dy = planet.at[i][1] - c.y, dz = planet.at[i][2] - c.z, chord = std::sqrt(dx * dx + dy * dy + dz * dz); if (chord >= limit) return;
        double s = 2 * std::asin(std::min(1.0, chord / 2)), x = dx * e.x + dy * e.y + dz * e.z, y = dx * n.x + dy * n.y + dz * n.z, t = std::hypot(x, y); s *= unit_r; double q = t > 0 ? s / t : 0; f(i, x * q, y * q, s);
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
    each(ImpactLaws::REACH, [&](int64_t i, double x, double y, double s) {
      double gone = std::clamp((1.35 - s) / 0.5, 0.0, 1.0); gone *= gone * (3 - 2 * gone);  // what stood here is dug out or shaken down
      double old = ground[i]; ground[i] = float(old + gone * (mid + tx * x + ty * y - old) + relax * shape.r * shape.height(x, y, s));
      double c = std::clamp((1.8 - s) / 0.9, 0.0, 1.0); float cover = float(c * c * (3 - 2 * c)); since[i] -= std::max(0.f, since[i] - age) * cover;
      if (im.d > 2e5 && s < 0.8) thin[i] = 1;
      if (im.u >= 8.4e-4) dust[i] -= std::max(0.f, dust[i] - years_of(age)) * cover;
    });
    if (im.u < 8.4e-4) each(12, [&](int64_t i, double x, double y, double s) { dust[i] -= std::max(0.f, dust[i] - years_of(age)) * float(shape.fresh(x, y, s)); });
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
  auto wear = [&](double u) {  // small impacts level the ground a little, everywhere the same
    double amount = laws.wear(8 * cell) * u / (cell * cell); int passes = std::max(1, int(std::ceil(amount / 0.2))); float a = float(amount / passes);
    for (int p = 0; p < passes; p++) {
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < g.cells; i++) other[i] = ground[i] + a * (ground[g.neighbour(i, 0)] + ground[g.neighbour(i, 2)] + ground[g.neighbour(i, 4)] + ground[g.neighbour(i, 6)] - 4 * ground[i]);
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < g.cells; i++) ground[i] = other[i];
    }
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
    Ground w{f, g.n, tx * 256, ty * 256, 256, 256, h.data(), s.data(), d.data(), r.data(), solid.data()}; add_craters(w, small, STORED_CRATERS - 1);
    for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) {
      size_t i = at(y) + x; int c = y * 256 + x; ground[i] += h[c], surface[i] = d[c], grain[i] = grain_of(r[c]), loose[i] = loose_of(s[c], r[c], 0);
    }
  }
}
}  // namespace cw
