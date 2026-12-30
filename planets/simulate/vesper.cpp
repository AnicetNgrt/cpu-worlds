// The whole planet Vesper. vesper <data> <level>   Rules and sources: rules/vesper.md
// Hot rock rises in the mantle, streams of melt above it meet and merge on their way up, feed volcanoes, and lava covers the globe flow by flow.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include "../state/tile.hpp"
#include "../state/world.hpp"
#include "lava.hpp"
using namespace cw;
namespace {
const LavaRules RULES;
constexpr double LAVA_PER_YEAR = 0.0030, ERAS = 12, ERA = 150, PARTS = 24;  // m; how many; m of new lava in one, planet mean; steps in one
constexpr double WHOLE = 2500e3, DEEP = 450e3, PULL = 8;           // m, reach of the pull of rising rock: in the whole mantle, and in the hot layer below the crust; its strength. Above 4 a layer breaks up
constexpr double MEETING[] = {16e3, 24e3, 36e3, 54e3, 80e3, 120e3, 180e3};  // m, how far apart streams of melt still draw each other in, from deep to shallow
constexpr double UNIT = 500e3, SPIN_UP = 8;                          // years in one unit of time of the hot layer; units that pass before the lava we see
constexpr double DRAG = 0.05;                                      // speed of the crust against that of the hot layer below
constexpr double CRUST = 11e3, RENEW = 3.8e6;                      // m; years until crust has been buried and melted again
constexpr double SWELL = 350, WIDE_SWELL = 900;                    // m the ground stands higher where hot rock rises with strength 1: from the hot layer, from the whole mantle
constexpr double BREAK = 0.006, SQUEEZED = 2.5, SLIP = 0.004, SCARP = 2500, HOLDS = 5000;  // strain that breaks the crust; times more to break it by squeezing; slip of a fault / its length; m, highest step of one break; deepest or highest that the crust can hold
constexpr double FREEZES = 0.03e9;                                  // m3 a year: a smaller stream freezes on its way through the cold crust
constexpr double WARM_WAY = 0.5;                                   // share of its melt that an old feeder keeps drawing to itself
constexpr double STEADY = 0.3e9, FLOW = 6e9, FLOOD = 1.5;          // m3 a year that keeps a feeder warm; m3 of one eruption from it; a weaker stream finds its way frozen, waits, and floods: volume goes with 1 / melt^FLOOD
constexpr double FRONT = 6000, NEAR = 25e3, FARTHEST = 100e3;      // Pa, strength of a flow at rest; m from the store to its vents: warm feeder, frozen feeder

double seconds() { static auto start = std::chrono::steady_clock::now(); return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); }

// A hot layer that feeds rising streams. The layer thickens by heating until it is full; streams draw it in, meet and merge; new ones start
// where it has grown thick again. heat: thickness of the layer. rise: how strongly rock rises. Times and lengths in units of the layer.
struct Rising {
  Grid g; std::vector<float> heat, rise, room, a, b; std::vector<int32_t> next; std::vector<float> side; double dt;
  static Grid coarse(int n) { Grid g(VESPER, 0); g.n = n; g.cells = int64_t(6) * n * n; return g; }
  Rising(int n, double reach) : g(coarse(n)), heat(g.cells), rise(g.cells, 1), room(g.cells, 1), a(g.cells), b(g.cells), next(g.cells * 4), side(g.cells * 4) {
    double least = 1e30;
#pragma omp parallel for reduction(min : least)
    for (int64_t i = 0; i < g.cells; i++) { V3 m = g.middle(i); double area = g.area(i); Cell c = g.cell(i); heat[i] = float(1 + 0.01 * disturbance(31 + g.n, c.face, c.x, c.y));
      for (int k = 0; k < 4; k++) { int64_t j = g.neighbour(i, 2 * k); double w = 0.5 * (std::sqrt(area) + std::sqrt(g.area(j))) / (length(g.middle(j) - m) * g.radius) * reach * reach / area; next[i * 4 + k] = int32_t(j); side[i * 4 + k] = float(w); least = std::min(least, 1 / w); } }
    dt = 0.12 * least; 
  }
  void run(double time) {
    for (double t = 0; t < time; t += dt) {
      const float d = float(dt), pull = float(PULL);
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < g.cells; i++) {
        float h = heat[i], r = rise[i], dh = h * (1 - h / room[i]), dr = h - r;
        for (int k = 0; k < 4; k++) { int32_t j = next[i * 4 + k]; float w = side[i * 4 + k], up = rise[j] - r; dr += w * up; dh += w * (heat[j] - h - pull * (up > 0 ? h * up : heat[j] * up)); }
        a[i] = std::max(h + d * dh, 0.f); b[i] = r + d * dr;
      }
      heat.swap(a); rise.swap(b);
    }
  }
};

// The crust rides on the hot layer: away from rising rock, toward sinking rock. It thins and thickens on the way.
struct Drag {
  const Grid& g; std::vector<float> crust; std::vector<std::array<float, 6>> strain;  // m; how fast it stretches, as a tensor in space: xx yy zz xy xz yz, per unit of time
  explicit Drag(const Grid& g) : g(g), crust(g.cells, float(CRUST)), strain(g.cells) {}
  void run(const std::vector<float>& rise, double time) {
    std::vector<V3> speed(g.cells); std::vector<float> to(g.cells);
    auto each = [&](int64_t i, auto f) { V3 m = g.middle(i); for (int k = 0; k < 8; k++) { int64_t j = g.neighbour(i, k); V3 d = g.middle(j) - m; d = (d - m * dot(d, m)) * (g.radius / DEEP); f(j, d * (0.25 / dot(d, d))); } };
#pragma omp parallel for
    for (int64_t i = 0; i < g.cells; i++) { V3 s{0, 0, 0}; each(i, [&](int64_t j, V3 d) { s = s - d * (DRAG * (rise[j] - rise[i])); }); speed[i] = s; }
#pragma omp parallel for
    for (int64_t i = 0; i < g.cells; i++) { double t[6] = {}, grow = 0; V3 u = speed[i];
      each(i, [&](int64_t j, V3 d) { V3 v = speed[j] - u; t[0] += v.x * d.x; t[1] += v.y * d.y; t[2] += v.z * d.z; t[3] += (v.x * d.y + v.y * d.x) / 2; t[4] += (v.x * d.z + v.z * d.x) / 2; t[5] += (v.y * d.z + v.z * d.y) / 2; if (dot(u, d) < 0) grow -= 2 * dot(u, d) * (crust[j] - crust[i]); });
      double spread = t[0] + t[1] + t[2]; for (int k = 0; k < 6; k++) strain[i][k] = float(t[k]);
      to[i] = float(crust[i] + time * (grow - crust[i] * spread + (CRUST - crust[i]) * UNIT / RENEW)); }
    crust.swap(to);
  }
};

// Value of a field of the coarse grid at a place, smooth between its cells.
template <class F> void between(const Grid& c, V3 d, F f) {
  FacePoint p = locate(d); double x = (p.a + 1) * c.n / 2 - 0.5, y = (p.b + 1) * c.n / 2 - 0.5, fx = std::floor(x), fy = std::floor(y);
  for (int k = 0; k < 4; k++) f(c.index(wrap(c.n, {p.face, int64_t(fx) + k % 2, int64_t(fy) + k / 2})), (k % 2 ? x - fx : 1 - x + fx) * (k / 2 ? y - fy : 1 - y + fy));
}
int64_t cell_at(const Grid& g, V3 d) { FacePoint p = locate(d); auto c = [&](double a) { return std::clamp(int64_t((a + 1) * g.n / 2), int64_t(0), g.n - 1); }; return g.index({p.face, c(p.a), c(p.b)}); }

struct Store { int64_t cell; double melt, share, size, full; };  // melt: m3 a year; share of the planet's melt; m3 of one eruption; m3 that wait now

class Vesper {
 public:
  World& w; const Grid& g; std::span<float> ground, age, vent; std::vector<float> squeeze, load, stretch, press, cracked, broken, warm, base; std::vector<Store> stores; std::vector<int64_t> near; double year = 0, lost = 0, laid = 0;
  explicit Vesper(World& w) : w(w), g(w.grid), ground(w.field("ground")), age(w.field("born")), vent(w.field("vent")), squeeze(g.cells), load(g.cells), stretch(g.cells), press(g.cells), cracked(g.cells), broken(g.cells), warm(g.cells), base(g.cells) {}
  // Streams of melt draw each other in with a pull of melt / distance^2. The smaller one bends toward the larger one and joins it.
  void find_stores(const Rising& deep) {
    Grid m(VESPER, std::min(g.level, 3)); std::vector<float> melt(m.cells), richness(m.cells); std::vector<int32_t> to(m.cells), end(m.cells); const double cell = m.radius * 1.5708 / m.n; double all = 0;
#pragma omp parallel for
    for (int64_t i = 0; i < m.cells; i++) {
      double sum = 0; between(deep.g, m.middle(i), [&](int64_t j, double w) { sum += deep.rise[j] * w; });
      Cell c = m.cell(i); richness[i] = float(0.1 + sum * sum); melt[i] = float(m.area(i) * 1e-6 * richness[i] * (1 + 3 * std::min(cracked[g.n == m.n ? i : cell_at(g, m.middle(i))], 1.f)) * (1 + 0.05 * disturbance(41, c.face, c.x, c.y))); }
    double fresh = 0; for (float v : melt) fresh += v;
    for (auto& s : stores) melt[cell_at(m, g.middle(s.cell))] += float(WARM_WAY * s.share * fresh);
    for (double meeting : MEETING) {  // rich melt opens wider ways and gathers from farther off
#pragma omp parallel for schedule(dynamic, 8192)
      for (int64_t i = 0; i < m.cells; i++) { to[i] = int32_t(i); if (melt[i] <= 0) continue;
        const double reach = meeting * std::clamp(std::sqrt(double(richness[i])), 0.5, 2.5); const int r = std::max(1, int(reach / cell)); Cell c = m.cell(i); double most = melt[i] / (0.36 * reach * reach);  // how strongly it goes straight on
        for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) { int d = x * x + y * y; if (!d || d > r * r) continue;
          int64_t j = c.x + x >= 0 && c.y + y >= 0 && c.x + x < m.n && c.y + y < m.n ? i + y * m.n + x : m.index(wrap(m.n, {c.face, c.x + x, c.y + y}));
          if (melt[j] < melt[i] || (melt[j] == melt[i] && j <= i)) continue;
          double pull = melt[j] / (d * cell * cell); if (pull > most) most = pull, to[i] = int32_t(j); } }
#pragma omp parallel for schedule(dynamic, 8192)
      for (int64_t i = 0; i < m.cells; i++) { int32_t j = int32_t(i); while (to[j] != j) j = to[j]; end[i] = j; }
      for (int64_t i = 0; i < m.cells; i++) if (end[i] != i) melt[end[i]] += melt[i];
      for (int64_t i = 0; i < m.cells; i++) if (end[i] != i) melt[i] = 0; }
    const double scale = LAVA_PER_YEAR * 4 * M_PI * g.radius * g.radius; double total = 0; for (float v : melt) total += v;
    for (float& v : melt) if (v / total * scale < FREEZES * std::max(1.0, 0.2 / richness[&v - melt.data()])) v = 0;
    stores.clear(); for (float v : melt) all += v;
    for (int64_t i = 0; i < m.cells; i++) if (melt[i] > 0) { double each = melt[i] / all * scale, size = FLOW * std::pow(std::max(STEADY / each, 1.0), FLOOD); stores.push_back({cell_at(g, m.point(i)), each, melt[i] / all, size, size * std::fmod(0.61803398875 * double(stores.size()), 1)}); }  // volcanoes do not keep time with each other
    std::vector<double> size; for (auto& s : stores) size.push_back(s.melt / 1e9); std::sort(size.begin(), size.end()); size_t n = size.size();
    printf("  melt of a volcano, km3 a year: middle %.4f, 1 in 10 %.4f, 1 in 100 %.3f, largest %.2f\n", size[n / 2], size[n * 9 / 10], size[n * 99 / 100], size[n - 1]);
  }
  // One eruption: out where the way is easiest, then downhill. In each cell lava stays as thick as its strength holds on that slope.
  void erupt(const Store& s, double volume, double when, double& off) {
    const double cell = std::sqrt(g.area(s.cell)), reach = std::max(1.0, std::min(NEAR * std::sqrt(std::max(STEADY / s.melt, 1.0)), FARTHEST) / cell); Cell c = g.cell(s.cell); int r = int(reach); int64_t at = s.cell; float least = 1e30f;
    for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) if (x * x + y * y <= r * r) { int64_t j = g.index(wrap(g.n, {c.face, c.x + x, c.y + y})); float need = ground[j] + squeeze[j] + float(RULES.dyke_loss * 0.5 * std::sqrt(double(x * x + y * y)) * cell); squeeze[j] *= 0.9f; if (need < least) least = need, at = j; }
    squeeze[at] += float(2 * RULES.tear); warm[at] += 0.1f; vent[at] = float(when); double left = volume; int64_t turns = s.cell + int64_t(when);
    for (int step = 0; step < 160 && left > 0; step++) {
      float best = 0, sum = 0, share[8]; int64_t to = at, next[8]; float low = 1e30f; V3 here = g.middle(at);
      for (int k = 0; k < 8; k++) { int64_t j = next[k] = g.neighbour(at, k); low = std::min(low, ground[j]); float fall = std::max((ground[at] - ground[j]) / float(length(g.middle(j) - here) * g.radius), 0.f); best = std::max(best, fall); share[k] = fall * fall * fall; sum += share[k]; }
      if (sum > 0) { float pick = float(std::fmod((++turns) * 0.61803398875, 1)) * sum; for (int k = 0; k < 8; k++) if (share[k] > 0) { to = next[k]; if ((pick -= share[k]) <= 0) break; } }  // all ways down in turn, the steepest most often: no way of the grid is preferred
      double area = g.area(at), thick = std::clamp(FRONT / (RULES.rock * RULES.gravity * std::max(double(best), 1e-4)), 1.0, 25.0); if (to == at) thick = std::max(low - ground[at], 0.f) + 2;  // a hollow fills up
      thick = std::min(thick, left / area); ground[at] += float(thick); load[at] += float(thick); left -= thick * area; age[at] = float(when);
      if (to != at) at = to;
    }
    off += left;
  }
  // Volcanoes far enough apart erupt at the same time. The result does not depend on the number of threads.
  void lava(double metres) {
    const int side = 64, far = 4; const int64_t blocks = g.n / side; std::vector<std::vector<int32_t>> in(6 * blocks * blocks); double start = year, years = metres / LAVA_PER_YEAR;
    for (size_t k = 0; k < stores.size(); k++) { Cell c = g.cell(stores[k].cell); in[(c.face * blocks + c.y / side) * blocks + c.x / side].push_back(int32_t(k)); }
    double off = 0, sum = 0;
    for (int face = 0; face < 6; face++) for (int colour = 0; colour < far * far; colour++) {
      std::vector<int64_t> now; for (int64_t y = colour / far; y < blocks; y += far) for (int64_t x = colour % far; x < blocks; x += far) now.push_back((face * blocks + y) * blocks + x);
#pragma omp parallel for schedule(dynamic) reduction(+ : off, sum)
      for (size_t q = 0; q < now.size(); q++) for (int32_t k : in[now[q]]) {
        Store& s = stores[k]; const double before = s.full; s.full += s.melt * years;
        for (int e = 1; s.full >= s.size; e++, s.full -= s.size, sum += s.size) erupt(s, s.size, start + (e * s.size - before) / s.melt, off); }
    }
    year += years; lost += off; laid += sum;
  }
  // Slow relief: thick crust floats high, and hot rising rock lifts the ground.
  void lift(const Rising& whole, const Rising& deep, const Drag& drag) {
#pragma omp parallel for
    for (int64_t i = 0; i < g.cells; i++) { double h = 0; between(deep.g, g.middle(i), [&](int64_t j, double w) { h += w * ((1 - RULES.rock / RULES.mantle) * (drag.crust[j] - CRUST) + SWELL * std::min(deep.rise[j], 5.f)); }); between(whole.g, g.middle(i), [&](int64_t j, double w) { h += w * WIDE_SWELL * std::min(whole.rise[j], 3.f); }); ground[i] += float(h) - base[i]; base[i] = float(h); }
  }
  // The crust stretches and shortens until it breaks. A fault runs on as long as the crust ahead is strained, moves in proportion to its length,
  // and takes the strain off the crust beside it. Stretched crust drops into rifts, shortened crust climbs into ridges.
  void faults(const Drag& drag, double time) {
    std::vector<int64_t> start[2];
#pragma omp parallel for
    for (int64_t i = 0; i < g.cells; i++) { double most, least; V3 along; axes(drag, g.middle(i), most, least, along); stretch[i] += float(std::max(most, 0.0) * time); press[i] += float(std::max(-least, 0.0) * time); cracked[i] *= 0.7f; broken[i] *= 0.85f; warm[i] *= 0.7f; }
    for (int kind = 0; kind < 2; kind++) { auto& f = kind ? press : stretch;
#pragma omp parallel
      { std::vector<int64_t> mine;
#pragma omp for schedule(static)
        for (int64_t i = 0; i < g.cells; i++) { Cell c = g.cell(i); if (strained(f, i) < 1 + 0.1 * disturbance(51 + kind, c.face, c.x, c.y)) continue; bool top = true; for (int k = 0; k < 8 && top; k++) top = strained(f, g.neighbour(i, k)) <= strained(f, i); if (top) mine.push_back(i); }
#pragma omp critical
        start[kind].insert(start[kind].end(), mine.begin(), mine.end()); }
      std::sort(start[kind].begin(), start[kind].end(), [&](int64_t a, int64_t b) { return f[a] > f[b] || (f[a] == f[b] && a < b); });
      int64_t count = 0; double longest = 0; for (int64_t i : start[kind]) if (strained(f, i) >= 0.9) { longest = std::max(longest, fault(drag, i, kind)); count++; }
      printf("  %lld %s, longest %.0f km\n", (long long)count, kind ? "ridges" : "rifts", longest / 1000); }
  }
  // Strongest and weakest stretching at a place, and the direction square to the strongest.
  void axes(const Drag& drag, V3 at, double& most, double& least, V3& along) const {
    double t[6] = {}; between(drag.g, at, [&](int64_t j, double w) { for (int k = 0; k < 6; k++) t[k] += w * drag.strain[j][k]; });
    V3 e = Grid::east(at), n = Grid::north(at); auto put = [&](V3 a, V3 b) { return t[0] * a.x * b.x + t[1] * a.y * b.y + t[2] * a.z * b.z + t[3] * (a.x * b.y + a.y * b.x) + t[4] * (a.x * b.z + a.z * b.x) + t[5] * (a.y * b.z + a.z * b.y); };
    double ee = put(e, e), nn = put(n, n), en = put(e, n), half = std::hypot((ee - nn) / 2, en), turn = 0.5 * std::atan2(en, (ee - nn) / 2); most = (ee + nn) / 2 + half; least = (ee + nn) / 2 - half; along = n * std::cos(turn) - e * std::sin(turn);
  }
  // Strain against strength. Old volcanoes and older faults have warmed and cracked the crust.
  float strained(const std::vector<float>& f, int64_t i) const { return f[i] / float(&f == &press ? BREAK * SQUEEZED : BREAK) * (1 + 0.5f * std::min(warm[i], 1.f) + 1.2f * broken[i]); }
  double fault(const Drag& drag, int64_t start, int kind) {
    auto& f = kind ? press : stretch; const double cell = g.radius * 1.5708 / g.n, step = 0.7 * cell; std::vector<V3> line[2];
    for (int side = 0; side < 2; side++) { V3 at = g.middle(start), before{0, 0, 0};
      for (int k = 0; k < 600; k++) {
        double most, least; V3 along; axes(drag, at, most, least, along); if (kind) along = cross(at, along);  // ridges run square to the strongest shortening
        if (k == 0) before = along * (side ? -1.0 : 1.0);
        if (dot(along, before) < 0) along = along * -1.0;
        along = unit(along * 0.7 + before); V3 aside = cross(at, along), best = along; float weakest = -1;  // it turns toward the weakest crust ahead
        for (double turn : {0.0, 0.25, -0.25, 0.5, -0.5}) { V3 way = along * std::cos(turn) + aside * std::sin(turn); float s = strained(f, cell_at(g, unit(at + way * (3 * cell / g.radius)))) * float(1 - 0.2 * std::fabs(turn)); if (s > weakest) weakest = s, best = way; }
        if (weakest < 0.55) break;
        before = best; at = unit(at + best * (step / g.radius)); line[side].push_back(at); } }
    std::vector<V3> path(line[1].rbegin(), line[1].rend()); path.push_back(g.middle(start)); path.insert(path.end(), line[0].begin(), line[0].end());
    const double length_m = path.size() * step, slip = std::min(SLIP * length_m, SCARP), shadow = std::max(2.5 * RULES.stiff, 0.12 * length_m), wide = 4 * RULES.stiff, reach = std::min(std::max(shadow * 1.5, 80e3), 400e3); const int r = int(reach / cell) + 1;
    near.clear();
    for (size_t k = 0; k < path.size(); k += std::max(1, r / 4)) { Cell c = g.cell(cell_at(g, path[k])); for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) near.push_back(g.index(wrap(g.n, {c.face, c.x + x, c.y + y}))); }
    std::sort(near.begin(), near.end()); near.erase(std::unique(near.begin(), near.end()), near.end());
    for (int64_t i : near) { V3 m = g.middle(i); double best = 1e30; int at = 0;
      for (int k = 0; k < int(path.size()); k += 4) { V3 d = path[k] - m; double q = dot(d, d); if (q < best) best = q, at = k; }
      for (int k = std::max(0, at - 4); k <= std::min(int(path.size()) - 1, at + 4); k++) { V3 d = path[k] - m; double q = dot(d, d); if (q < best) best = q, at = k; }
      double d = std::sqrt(best) * g.radius; if (d > reach) continue; double u = 2.0 * at / std::max<size_t>(path.size() - 1, 1) - 1, move = slip * (1 - u * u);
      V3 a = path[std::max(0, at - 1)], b = path[std::min(int(path.size()) - 1, at + 1)]; double s = dot(cross(m, unit(b - a + m * 1e-12)), path[at] - m) > 0 ? d : -d, h;
      if (kind) { double wall = std::clamp(s / std::max(1.5 * cell, 4e3) + 0.5, 0.0, 1.0); wall *= wall * (3 - 2 * wall); h = wall * std::exp(-std::max(s, 0.0) / 40e3) - (1 - wall) * 0.25 * std::exp(std::min(s, 0.0) / 20e3); } else { double wall = std::clamp((d - wide / 2) / std::max(1.5 * cell, 4e3) + 0.5, 0.0, 1.0); wall *= wall * (3 - 2 * wall); h = -1 + wall * (1 + 0.3 * std::exp(-std::max(d - wide / 2, 0.0) / 25e3)); }
      if (const double now = ground[i] - base[i]; now * h > 0) h *= std::max(0.0, 1 - std::fabs(now) / HOLDS);
      ground[i] += float(move * h); if (!kind && d < wide) cracked[i] = std::max(cracked[i], float(move / 500));
      if (d < wide / 2) broken[i] = 1;
      f[i] *= float(1 - std::exp(-d * d / (shadow * shadow))); }
    return length_m;
  }
  // The crust bends down under new lava, spread over its bending length, and floats 17% of it.
  void sink() {
    double mean = 0, cell = g.radius * 1.5708 / g.n; int passes = std::max(1, int(2 * 20e3 * 20e3 / (cell * cell) / 0.5)); std::vector<float> to(g.cells);
#pragma omp parallel for reduction(+ : mean)
    for (int64_t i = 0; i < g.cells; i++) mean += load[i] * g.area(i);
    mean /= 4 * M_PI * g.radius * g.radius;
    std::vector<float> f(load);
    for (int p = 0; p < passes; p++) {
#pragma omp parallel for
      for (int64_t i = 0; i < g.cells; i++) { float s = 0; for (int k = 0; k < 8; k += 2) s += f[g.neighbour(i, k)]; to[i] = 0.5f * f[i] + 0.125f * s; }
      f.swap(to); }
    const float share = float(RULES.rock / RULES.mantle);
#pragma omp parallel for
    for (int64_t i = 0; i < g.cells; i++) ground[i] -= float(mean) + share * (f[i] - float(mean)), load[i] = 0;
  }
};
}  // namespace

int main(int argc, char** argv) {
  if (argc != 3 || atoi(argv[2]) < 2) return fprintf(stderr, "usage: vesper <data> <level>\n"), 2;
  World world(argv[1], VESPER, atoi(argv[2])); const Grid& g = world.grid; seconds();
  Rising whole(40, WHOLE), deep(200, DEEP); whole.run(25);
  for (int64_t i = 0; i < deep.g.cells; i++) { deep.room[i] = 0.15f; between(whole.g, deep.g.middle(i), [&](int64_t j, double w) { deep.room[i] += float(0.85 * w * whole.rise[j]); }); }  // the hot layer is fed from below
  deep.run(30); Vesper v(world); Drag drag(deep.g); for (int k = 0; k < 200; k++) deep.run(SPIN_UP / 200), drag.run(deep.rise, SPIN_UP / 200);
  printf("mantle: %.0f s, crust %.1f to %.1f km\n", seconds(), *std::min_element(drag.crust.begin(), drag.crust.end()) / 1000, *std::max_element(drag.crust.begin(), drag.crust.end()) / 1000);
  std::fill(v.ground.begin(), v.ground.end(), 0.f); std::fill(v.vent.begin(), v.vent.end(), 0.f); std::fill(v.age.begin(), v.age.end(), 0.f);
  for (int era = 0; era < ERAS; era++) {
    const double time = ERA / LAVA_PER_YEAR / UNIT; deep.run(time); drag.run(deep.rise, time); v.lift(whole, deep, drag); v.faults(drag, time); v.find_stores(deep);
    for (int part = 0; part < PARTS; part++) v.lava(ERA / PARTS), v.sink();
    double low = 1e9, high = -1e9; for (float h : v.ground) low = std::min(low, double(h)), high = std::max(high, double(h));
    printf("era %d: %zu volcanoes, ground %.0f to %.0f m, %.4f of the lava ran too far, %.0f s\n", era + 1, v.stores.size(), low, high, v.lost / v.laid, seconds()); fflush(stdout);
  }
  { FILE* f = fopen((std::string(argv[1]) + "/vesper/" + argv[2] + "/stores.csv").c_str(), "w"); if (!f) return perror("stores.csv"), 1;  // the volcanoes of the last era, for pictures from close by
    for (auto& s : v.stores) fprintf(f, "%lld,%.6g\n", (long long)s.cell, s.melt);
    fclose(f); }
  std::vector<float> sorted(v.ground.begin(), v.ground.end()); std::sort(sorted.begin(), sorted.end()); auto part = [&](double q) { return double(sorted[size_t(q * (sorted.size() - 1))]); };
  printf("ground: 1 in 100 below %.0f m, middle %.0f m, 1 in 100 above %.0f m\n", part(0.01), part(0.5), part(0.99));
  auto age = world.field("surface_age"), rock = world.field("rock"), cause = world.field("cause"), heat = world.field("heat"), sulphur = world.field("sulphur"), glass = world.field("melt"), hard = world.field("hardness"), supply = world.field("supply"), run_e = world.field("lava_e"), run_n = world.field("lava_n");
  std::vector<float> wide(v.ground.begin(), v.ground.end()), to(g.cells);  // the way lava runs: down the slope of the land, not of one cell
  for (int pass = 0; pass < 3; pass++) {
#pragma omp parallel for
    for (int64_t i = 0; i < g.cells; i++) { float s = 4 * wide[i]; for (int k = 0; k < 8; k++) s += wide[g.neighbour(i, k)] * (k % 2 ? 1 : 2); to[i] = s / 16; }
    wide.swap(to); }
#pragma omp parallel for
  for (int64_t i = 0; i < g.cells; i++) {
    double years = std::max(v.year - v.age[i], 0.02), quiet = v.year - v.vent[i], crust = std::sqrt(RULES.crusting * years * 3.156e7);  // m of skin on the last flow
    double out = RULES.conduct * (RULES.hot - RULES.air) / crust, warm = std::pow(std::pow(RULES.air, 4) + out / 5.67e-8, 0.25);
    V3 m = g.middle(i), east = Grid::east(m), north = Grid::north(m), down{0, 0, 0}; for (int k = 0; k < 8; k++) { int64_t j = g.neighbour(i, k); V3 d = (g.middle(j) - m) * g.radius; down = down - d * (0.25 * (wide[j] - wide[i]) / dot(d, d)); }
    run_e[i] = float(dot(down, east)); run_n[i] = float(dot(down, north));
    age[i] = float(std::log2(std::max(years, 1.0))); rock[i] = 2; cause[i] = 2; hard[i] = 0.75f; heat[i] = float(warm);
    glass[i] = float(std::exp(-years / 3000));  // acid rain eats glass first
    sulphur[i] = v.vent[i] > 0 && warm < 388 ? float(std::exp(-quiet / 2000)) : 0.f; supply[i] = deep.rise[deep.g.index([&] { FacePoint p = locate(g.middle(i)); return Cell{p.face, std::min(deep.g.n - 1, int64_t((p.a + 1) * deep.g.n / 2)), std::min(deep.g.n - 1, int64_t((p.b + 1) * deep.g.n / 2))}; }())];
  }
  printf("done: %.0f s, %.0f years of lava\n", seconds(), v.year);
}
