// Natural coasts for the live Pelagos. coast <places.txt> <out folder>
// Reads the game's own data files (PERI_CRUST, PERI_RIVERS, PERI_BIOSPHERE, PERI_VOIDS) and writes them again with new coasts:
//   1. Continents tore apart along faults: their sides are offset in steps along the motion of the plates.
//   2. Rivers cut the land behind the coast down to the slope that carries their load: steep for a brook, flat for a great river.
//   3. The sea rose since the ice melted, and drowned the lower valleys: bays, capes, islands.
//   4. Waves and mud levelled the drowned side of the continents: a shelf, some 100 m deep, then the slope to the deep sea.
//   5. Where sea floor dives under sea floor, a chain of volcanoes stands behind the trench.
// The spots of places.py keep their ground, with 51 km around them, and so do lakes that lie mostly inland. Rivers follow the new ground.
#include <fstream>
#include "core.h"
#include "terrain.hpp"
#include "../state/sphere.hpp"
#include "land.hpp"
#include <chrono>
#include <filesystem>
#include <map>
#include <numeric>
#include <queue>
#include <string>
#include <vector>
using cw::V3; namespace lith = peri::geo::lithosphere; namespace tr = peri::geo::hydro::trunks;
namespace {
constexpr double RADIUS = 1e7;
const int N = int(peri::plates::pelagos().header->n); const size_t CELLS = size_t(N) * size_t(N);
struct Clock { std::chrono::steady_clock::time_point t = std::chrono::steady_clock::now(); void say(const char* what) { printf("%6.1f s  %s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(), what); fflush(stdout); } } clock_;

// The chart of the crust map: a square folded over the sphere, see plate-store.hpp.
int64_t fold(int64_t i, int64_t j) { if (i < 0 || i >= N) i = i < 0 ? -1 - i : 2 * N - 1 - i, j = N - 1 - j; if (j < 0 || j >= N) j = j < 0 ? -1 - j : 2 * N - 1 - j, i = N - 1 - i; return j * N + i; }
V3 place(double i, double j) { double u = (i + .5) * 2 / N - 1, v = (j + .5) * 2 / N - 1, y = 1 - std::fabs(u) - std::fabs(v), x = u, z = v; if (y < 0) x = (u < 0 ? -1 : 1) * (1 - std::fabs(v)), z = (v < 0 ? -1 : 1) * (1 - std::fabs(u)); return cw::unit({x, y, z}); }
void spot(V3 d, double& i, double& j) { double r = 1 / (std::fabs(d.x) + std::fabs(d.y) + std::fabs(d.z)), f = std::max(0., -d.y); i = (1 + (d.x + (d.x < 0 ? -f : f)) * r) * .5 * N - .5; j = (1 + (d.z + (d.z < 0 ? -f : f)) * r) * .5 * N - .5; }
size_t node(V3 d) { double i, j; spot(d, i, j); return size_t(fold(int64_t(std::floor(i + .5)), int64_t(std::floor(j + .5)))); }
constexpr int DI[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DJ[8] = {0, 1, 1, 1, 0, -1, -1, -1};
size_t beside(size_t p, int k) { return size_t(fold(int64_t(p) % N + DI[k], int64_t(p) / N + DJ[k])); }
double step(double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0., 1.); return x * x * (3 - 2 * x); }
double chance(int seed, int64_t a, int64_t b = 0) { return cw::disturbance(uint64_t(seed), 0, a, b); }

// --- 1. The plates of lithosphere.hpp: middle and turning of each.
struct Plate { V3 middle, turn; };
const std::vector<Plate>& plates() { static const std::vector<Plate> all = [] { std::vector<Plate> v; for (auto& k : lith::knots) v.push_back({cw::unit({double(k[0]), double(k[1]), double(k[2])}), V3{double(k[3]), double(k[4]), double(k[5])} * (1 / 4096.)}); return v; }(); return all; }
struct Border { double away, closing; int here, there; V3 to; };  // metres to the nearest border, speed at which the plates close in on each other there, way to it
Border border(V3 d) {
  Border b{1e9, 0, 0, 0, {}}; const auto& P = plates(); double best = -2; for (size_t k = 0; k < P.size(); k++) if (double s = dot(d, P[k].middle); s > best) best = s, b.here = int(k);
  for (size_t k = 0; k < P.size(); k++) if (int(k) != b.here) { V3 n = P[k].middle - P[size_t(b.here)].middle; double away = (best - dot(d, P[k].middle)) / length(n) * RADIUS; if (away < b.away) b.away = away, b.there = int(k), b.to = cw::unit(n - d * dot(n, d)); }
  b.closing = dot(cross(P[size_t(b.here)].turn - P[size_t(b.there)].turn, d), b.to); return b;
}
// How far the ground at d was moved when the continents tore: each strip along the motion of two plates broke at its own weak spot.
V3 torn(V3 d) {
  const auto& P = plates(); V3 sum{0, 0, 0}; double best = -2; size_t here = 0; for (size_t k = 0; k < P.size(); k++) if (double s = dot(d, P[k].middle); s > best) best = s, here = k;
  for (size_t k = 0; k < P.size(); k++) if (k != here) {
    double away = (best - dot(d, P[k].middle)) / length(P[k].middle - P[here].middle) * RADIUS, w = std::exp(-away * away / 4.9e11); if (w < 1e-3) continue;
    const size_t a = std::min(k, here), b = std::max(k, here); const V3 axis = cw::unit(P[a].turn - P[b].turn); const double at = std::acos(std::clamp(dot(d, axis), -1., 1.)) * RADIUS / 1.7e5; const int64_t s = int64_t(std::floor(at)); const int seed = int(a * 64 + b);
    double before = chance(seed, s - 1), mine = chance(seed, s), left = .5 * chance(seed + 5000, s), shift = mine + (before - mine) * (1 - step(left + .47, left + .56, at - double(s)));  // the strips differ in width
    sum = sum + cross(axis, d) * (w * shift * 1.5e5 / RADIUS);
  }
  return sum;
}

// --- 2. and 3. Where water runs, and the ground it leaves.
struct Water { std::vector<int32_t> down; std::vector<int32_t> order; };  // the next cell on the way to the sea; cells from the sea upward
Water route(const std::vector<float>& z, const std::vector<char>& land) {
  Water w{std::vector<int32_t>(CELLS, -1), {}}; std::vector<std::vector<int32_t>> shelf(24000); std::vector<char> seen(CELLS); int low = 0;  // buckets of half a metre: the same order on every machine
  auto put = [&](size_t p, float h) { int b = std::clamp(int(h * 2) + 2000, low, 23999); shelf[size_t(b)].push_back(int32_t(p)); seen[p] = 1; };
  for (size_t p = 0; p < CELLS; p++) if (!land[p]) { seen[p] = 1; for (int k = 0; k < 8; k++) if (land[beside(p, k)]) { put(p, 0); break; } }
  for (; low < 24000; low++) for (size_t n = 0; n < shelf[size_t(low)].size(); n++) { size_t p = size_t(shelf[size_t(low)][n]); if (land[p]) w.order.push_back(int32_t(p));
      for (int k = 0; k < 8; k++) if (size_t q = beside(p, k); !seen[q]) w.down[q] = int32_t(p), put(q, z[q]); }
  return w;
}
// The crust is not equally strong everywhere, so a border wanders. This is the only chance in it: a smooth push, the same on every machine.
V3 wander(V3 d, int seed, double wide) {  // smooth, each part between -1 and 1
    V3 sum{0, 0, 0}; const V3 q = d * (RADIUS / wide) + V3{17.3 * seed, 5.1 * seed, 9.7 * seed}; const int64_t i = int64_t(std::floor(q.x)), j = int64_t(std::floor(q.y)), k = int64_t(std::floor(q.z)); const double u = step(0, 1, q.x - double(i)), v = step(0, 1, q.y - double(j)), w = step(0, 1, q.z - double(k));
    for (int c = 0; c < 8; c++) { const int a = c & 1, b = c >> 1 & 1, e = c >> 2; const double share = (a ? u : 1 - u) * (b ? v : 1 - v) * (e ? w : 1 - w); const int64_t n = (k + e) * 4096 + j + b; sum = sum + V3{chance(900 + seed, i + a, n), chance(920 + seed, i + a, n), chance(940 + seed, i + a, n)} * share; }
  return sum;
}
V3 uneven(V3 d) {
  V3 sum{0, 0, 0}; double wide = 1.5e6, far = 2.9e5; for (int o = 0; o < 6; o++, wide *= .47, far *= .55) sum = sum + wander(d, o, wide) * far;
  return (sum - d * dot(sum, d)) * (1 / RADIUS);
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  const std::string out = argv[2]; const auto& map = peri::plates::pelagos(); const int W = N + 2;
  auto disk = [](const char* setting) { std::ifstream f(getenv(setting), std::ios::binary); std::vector<uint32_t> data(size_t(std::filesystem::file_size(getenv(setting)) / 4)); f.read(reinterpret_cast<char*>(data.data()), std::streamsize(data.size() * 4)); return data; };
  const std::vector<uint32_t> crust_file = disk("PERI_CRUST"); const uint32_t* bed = crust_file.data() + 32; const uint32_t* lakes = bed + map.header->cells;  // as on disk: in memory the game has added the lands of PERI_RANGES
  auto word = [&](size_t p) { return (p / size_t(N) + 1) * size_t(W) + p % size_t(N) + 1; };
  std::vector<V3> at(CELLS); std::vector<float> area(CELLS), whole(CELLS), ridge(CELLS), big(CELLS), plain(CELLS), was(CELLS), closing(CELLS), away(CELLS); std::vector<char> upper(CELLS);
  double mean = 0; for (int k = 3; k <= 8; k++) mean += peri::geo::band_mean(k) * peri::geo::amplitude(0, k);
#pragma omp parallel for schedule(dynamic, 4096)
  for (size_t p = 0; p < CELLS; p++) {
    const V3 d = at[p] = place(double(p % size_t(N)), double(p / size_t(N))); const double s = std::fabs(d.x) + std::fabs(d.y) + std::fabs(d.z); area[p] = float(4 * RADIUS * RADIUS * s * s * s / double(CELLS));
    const auto g = peri::geo::layers_at(d.x, d.y, d.z, 8); const auto q = lith::read(bed[word(p)], 24); whole[p] = float(g.whole), ridge[p] = float(g.ridge), was[p] = float(g.whole + q.h + (q.r - 1) * g.ridge);
    const V3 way = uneven(d), e = cw::unit(d + torn(d) + way), f = cw::unit(d + way); big[p] = float(peri::geo::elevation(e.x, e.y, e.z)); plain[p] = float(peri::geo::elevation(d.x, d.y, d.z)); const Border b = border(f); closing[p] = float(b.closing), away[p] = float(b.away), upper[p] = b.here < b.there;  // one plate dives, the other carries the fire
  }
  clock_.say("the old ground, and the continents torn along their faults");

  // The rivers of the game, piece by piece, and the same from the springs down.
  namespace hydro = peri::geo::hydro; struct Piece { V3 at; float flux; int32_t down; }; const uint32_t* net = tr::atlas.data; const size_t count = (net[tr::regions] - net[0]) / tr::words; std::vector<Piece> pieces(count); std::vector<int32_t> springs;
#pragma omp parallel for schedule(dynamic, 64)
  for (int r = 0; r < tr::regions; r++) for (unsigned k = net[r]; k < net[r + 1]; k += tr::words) { int f = r / (tr::pitch * tr::pitch), i = (r % tr::pitch) * 256 + int(net[k] & 255) - hydro::cells, j = (r / tr::pitch % tr::pitch) * 256 + int(net[k] >> 8 & 255) - hydro::cells; const tr::Gauge g(f, i, j, k); const int way = net[k] >> 16 & 15;
      Piece& t = pieces[(k - net[0]) / tr::words]; t = {cw::unit({g.p[0], g.p[1], g.p[2]}), float(g.flux), -1}; if (way < 8) { i += tr::dx[way], j += tr::dy[way]; hydro::fold(f, i, j); t.down = int32_t((tr::atlas.find(f, i, j) - net[0]) / tr::words); } }
  { std::vector<int32_t> feeds(count); for (const Piece& t : pieces) if (t.down >= 0) feeds[size_t(t.down)]++; for (size_t k = 0; k < count; k++) if (!feeds[k]) springs.push_back(int32_t(k)); for (size_t k = 0; k < springs.size(); k++) if (int32_t q = pieces[size_t(springs[k])].down; q >= 0 && !--feeds[size_t(q)]) springs.push_back(q); }

  // Places and lakes that must stay.
  std::vector<float> free(CELLS, 1); { std::ifstream f(argv[1]); std::string line; double x, y, z, wide; std::vector<V3> all; std::vector<double> keep; while (f >> x >> y >> z >> wide) all.push_back(cw::unit({x, y, z})), keep.push_back(wide + 51e3); for (auto& s : lith::soundings) all.push_back(cw::unit({double(s[0]), double(s[1]), double(s[2])}));
    keep.resize(all.size(), 56e3); for (auto& r : peri::ranges::active.list) if (r.body == 0) all.push_back({r.c[0], r.c[1], r.c[2]}), keep.push_back(r.half * 1.42 + 20e3);  // land made square by square
    if (all.size() < 100) { fprintf(stderr, "too few places\n"); return 1; }
#pragma omp parallel for schedule(dynamic, 4096)
    for (size_t p = 0; p < CELLS; p++) for (size_t k = 0; k < all.size(); k++) if (double far = length(at[p] - all[k]) * RADIUS; far < keep[k] + 54e3) free[p] = std::min(free[p], float(step(keep[k], keep[k] + 54e3, far))); }
  auto lake = [&](size_t p) { return (lakes[word(p)] >> 18 & 1) != 0; };

  // The coast of the big shapes, how far each cell is from it, and the ground that water starts to cut.
  std::vector<char> land(CELLS); std::vector<float> inland(CELLS, 1e9f), z(CELLS), river(CELLS, 1);
  for (size_t p = 0; p < CELLS; p++) land[p] = big[p] > 0;
  { std::priority_queue<std::pair<float, int32_t>, std::vector<std::pair<float, int32_t>>, std::greater<>> next; for (size_t p = 0; p < CELLS; p++) if (!land[p] || plain[p] <= 0) for (int k = 0; k < 8; k++) if (size_t q = beside(p, k); land[q] && plain[q] > 0) { inland[p] = 0, next.push({0, int32_t(p)}); break; }
    while (!next.empty()) { auto [far, p] = next.top(); next.pop(); if (far > inland[size_t(p)] || far > 260e3) continue; for (int k = 0; k < 8; k++) { size_t q = beside(size_t(p), k); float f = far + float(length(at[q] - at[size_t(p)]) * RADIUS); if (land[q] && plain[q] > 0 && f < inland[q]) inland[q] = f, next.push({f, int32_t(q)}); } } }
  auto old = [&](size_t p) { return std::min((land[p] && plain[p] > 0 ? step(50e3, 150e3, inland[p]) : 0) + 1 - double(free[p]), 1.); };  // share of the old ground
  for (const Piece& t : pieces) river[node(t.at)] = std::max(river[node(t.at)], t.flux);
#pragma omp parallel for
  for (size_t p = 0; p < CELLS; p++) { double o = old(p); z[p] = float(big[p] * (1 - o) + was[p] * o); if (land[p]) z[p] = std::max(z[p], 1.f) + float(8 * chance(77, int64_t(p))); if (river[p] > 1) z[p] -= 120; }
  clock_.say("where the coast lies");
  std::vector<float> cut = z; for (int round = 0; round < 5; round++) {
    const Water w = route(cut, land); std::vector<double> rain(CELLS); for (size_t p = 0; p < CELLS; p++) rain[p] = area[p]; for (size_t n = w.order.size(); n-- > 0;) { size_t p = size_t(w.order[n]); if (w.down[p] >= 0) rain[size_t(w.down[p])] += rain[p]; }
    for (int32_t p_ : w.order) { size_t p = size_t(p_); if (w.down[p] < 0) continue; size_t q = size_t(w.down[p]); double run = length(at[p] - at[q]) * RADIUS, base = land[q] ? cut[q] : 0, graded = base + run * std::min(.12, 85 * std::pow(rain[p], -.45)); if (old(p) < .999) cut[p] = float(std::max(std::min(double(z[p]), graded), old(p) < .5 ? base + .2 : -1e9)); }
  }
  clock_.say("rivers cut the land behind the coast");
  // The sea rises; valleys that it reaches become bays. Then the shelf.
  constexpr double RISE = 95; std::vector<float> now(CELLS), change(CELLS); std::vector<char> wet(CELLS);
  { std::vector<int32_t> list; for (size_t p = 0; p < CELLS; p++) if (!land[p]) wet[p] = 1, list.push_back(int32_t(p)); for (size_t n = 0; n < list.size(); n++) for (int k = 0; k < 8; k += 2) if (size_t q = beside(size_t(list[n]), k); !wet[q] && old(q) < .5 && cut[q] < RISE) wet[q] = 1, list.push_back(int32_t(q)); }
  for (int round = 0; round < 2; round++) { std::vector<char> next = wet;  // waves close holes and take single rocks away
#pragma omp parallel for
    for (size_t p = 0; p < CELLS; p++) { if (old(p) >= .5) continue; int n = 0; for (int k = 0; k < 8; k++) n += wet[beside(p, k)]; if (n >= 6) next[p] = 1; if (n <= 2) next[p] = 0; }
    wet = next; }
#pragma omp parallel for
  for (size_t p = 0; p < CELLS; p++) {
    double h, c = 1;
    if (land[p] || !wet[p]) { h = land[p] ? cut[p] - RISE : 5; if (wet[p]) h = std::clamp(.6 * h, -50., -18.); else { int shore = 0; for (int k = 0; k < 8; k++) shore += wet[beside(p, k)]; h = std::max(h, shore ? 28. : 36.); } c = land[p] ? 1 - old(p) : double(free[p]); }
    else { double t = -big[p], narrow = 1 - .75 * step(.05, .6, closing[p]) * (1 - step(3e5, 6e5, away[p])), edge = 1300 * narrow; h = t < edge ? -18 - 120 * t / edge : -138 - (t - edge) * (edge + 900 - 138) / 900; if (t > edge + 900) h = -t; c = free[p] * (1 - step(edge + 900, edge + 2200, t)); }
    now[p] = float(h); change[p] = float(c);
  }
  auto ground = [&](size_t p) { return now[p] * change[p] + was[p] * (1 - change[p]); };
  auto open_sea = [&] { std::vector<char> sea(CELLS); std::vector<int32_t> list; for (size_t p = 0; p < CELLS; p++) if (ground(p) < -2500) sea[p] = 1, list.push_back(int32_t(p)); for (size_t n = 0; n < list.size(); n++) for (int k = 0; k < 8; k++) if (size_t q = beside(size_t(list[n]), k); !sea[q] && ground(q) < 0) sea[q] = 1, list.push_back(int32_t(q)); return sea; };  // not the beds of lakes
  std::vector<char> sea = open_sea();
  { std::vector<float> lost(count); for (int32_t k : springs) { const Piece& t = pieces[size_t(k)]; const size_t p = node(t.at); if (!sea[p] && lost[size_t(k)] <= .5f * t.flux) continue; if (t.down >= 0) lost[size_t(t.down)] += t.flux; if (now[p] > -12 && change[p] > .5) now[p] = -12, change[p] = std::max(change[p], free[p]); } }  // a river that has met the sea does not come out of it again
  size_t inlets = 0; for (size_t k = 0; k < count; k++) if (size_t p = node(pieces[k].at); pieces[k].down < 0 && !sea[p] && change[p] > 0 && !(net[net[0] + k * tr::words] >> 20 & 1)) {  // a coast that moved out leaves the river an inlet
      std::map<size_t, size_t> from{{p, p}}; std::vector<size_t> list{p}; size_t end = CELLS; for (size_t n = 0; n < list.size() && n < 20000 && end == CELLS; n++) for (int e = 0; e < 8; e++) if (size_t q = beside(list[n], e); from.emplace(q, list[n]).second) { list.push_back(q); if (sea[q]) { end = q; break; } }
      if (end == CELLS) continue; inlets++; for (size_t q = from[end];; q = from[q]) { if (free[q] > .5) now[q] = std::min(now[q], -12.f), change[q] = std::max(change[q], free[q]); if (q == p) break; } }
  printf("%zu inlets for rivers\n", inlets);
  clock_.say("the sea rises and levels its shelf");
  // --- 5. Chains of volcanoes.
#pragma omp parallel for schedule(dynamic, 4096)
  for (size_t p = 0; p < CELLS; p++) if (upper[p] && closing[p] > .15 && away[p] < 3.2e5 && !land[p] && big[p] < -500) {  // the ridge of old lava they stand on, under water
      const double s = step(-.55, .6, wander(at[p], 11, 6e5).x), wide = 32e3 + 40e3 * s, x = (away[p] - 1.75e5) / wide, h = -2300 + (1000 + 1200 * s) * std::exp(-x * x) * step(.15, .5, closing[p]); if (h < std::max(now[p], -2200.f)) continue;
      const double c = free[p] * step(-2200, -1500, h); if (c <= 0) continue; now[p] = float(h * c + (1 - c) * (now[p] * change[p] + was[p] * (1 - change[p]))), change[p] = std::max(change[p], float(c)); }
  struct Cone { V3 d; double wide, high, turn, arm[3]; }; std::vector<Cone> cones;
#pragma omp parallel
  { std::vector<Cone> mine;
#pragma omp for schedule(static)
    for (int64_t c = 0; c < 400000; c++) {  // points spread evenly over the sphere, 56 km apart
      const double up = 1 - (2 * double(c) + 1) / 4e5, turn = double(c) * 2.399963229728653, flat = std::sqrt(1 - up * up); V3 d{flat * std::cos(turn), up, flat * std::sin(turn)}; const Border b = border(cw::unit(d + uneven(d)));
      const double size = .5 * (chance(31, c) + 1); if (b.closing < .2 || b.here > b.there || b.away < 1.3e5 || b.away > 2.1e5 || big[node(d)] > -700) continue;
      mine.push_back({d, 12e3 + 16e3 * size * size, 700 + 3200 * size * .5 * (chance(32, c) + 1), M_PI * chance(33, c), {.6 + .5 * chance(34, c), .6 + .5 * chance(35, c), .6 + .5 * chance(36, c)}}); }
#pragma omp critical
    cones.insert(cones.end(), mine.begin(), mine.end()); }
  std::sort(cones.begin(), cones.end(), [](const Cone& a, const Cone& b) { return a.d.y != b.d.y ? a.d.y > b.d.y : a.d.x > b.d.x; });
  // Lava comes up along three cracks that run out from the top, so a volcano has three ridges and not a round foot (Fiske and Jackson 1972).
  for (const Cone& c : cones) { double i, j; spot(c.d, i, j); const V3 east = cw::unit({c.d.z, 0, -c.d.x}), north = cw::cross(c.d, east); for (int64_t v = -30; v <= 30; v++) for (int64_t u = -30; u <= 30; u++) { size_t p = size_t(fold(int64_t(i) + u, int64_t(j) + v)); const V3 to = at[p] - c.d; const double far = length(to) * RADIUS; if (far > 110e3 || land[p]) continue;
      double longer = 1; for (int k = 0; k < 3; k++) { const double off = std::remainder(std::atan2(cw::dot(to, north), cw::dot(to, east)) - c.turn - k * 2 * M_PI / 3, 2 * M_PI) / .4; longer += c.arm[k] * std::exp(-off * off); }
      double foot = std::min(double(was[p]), 0.) * (1 - change[p]) + now[p] * change[p], h = std::max(foot, -1500.) + c.high * std::exp(-far / (c.wide * longer * .75)) - 21 * std::max(0., far - 5e4) / 1e3; if (h > foot && h > (change[p] > 0 ? now[p] : -1e9)) now[p] = float(h), change[p] = std::max(change[p], float(free[p] * (1 - step(60e3, 110e3, far)))); } }
  printf("%zu volcanoes in chains\n", cones.size());

  // A lake that lies mostly on old ground stays with the ground around it; the others are gone.
  std::vector<char> gone(CELLS); { std::vector<char> seen(CELLS); size_t kept = 0, lost = 0; for (size_t s = 0; s < CELLS; s++) if (lake(s) && !seen[s]) { std::vector<size_t> all{s}; seen[s] = 1; float most = 0; for (size_t n = 0; n < all.size(); n++) { most = std::max(most, change[all[n]]); for (int k = 0; k < 8; k++) if (size_t q = beside(all[n], k); lake(q) && !seen[q]) seen[q] = 1, all.push_back(q); }
        float least = 1; for (size_t p : all) least = std::min(least, free[p]);
        if (most > .45f && least > .999f) { lost++; for (size_t p : all) gone[p] = 1, change[p] = 1; } else if (most > 0) { kept++; for (size_t p : all) for (int64_t v = -6; v <= 6; v++) for (int64_t u = -6; u <= 6; u++) { size_t q = size_t(fold(int64_t(p) % N + u, int64_t(p) / N + v)); change[q] = std::min(change[q], float(step(2, 6.5, std::sqrt(double(u * u + v * v))))); } } }
    printf("lakes near the coast: %zu stay, %zu gone\n", kept, lost); }

  sea = open_sea();
  // The share of the old waves that the ground keeps. They are up to some 2.5 km high, so on low land and in shallow water they would reach through the surface and strew ponds and islets: sand and mud lie smooth there, out to the edge of the shelf. In steps, as the map holds it.
  auto waves = [](double h) { return float(h > 0 ? std::floor(80 * std::min(h / 3600, .9)) / 80 : h < -400 ? 1 / 80. : 0); };
  // The new crust map. h and r make: ground = height + r * (old waves - their mean).
  std::vector<int> high(CELLS); std::vector<uint32_t> fresh(bed, bed + 2 * map.header->cells); std::vector<char> touched(CELLS); size_t most = 0;
#pragma omp parallel for reduction(+ : most)
  for (size_t p = 0; p < CELLS; p++) { const auto q = lith::read(bed[word(p)], 24); high[p] = int(q.h); if (change[p] <= 0) continue; const double c = change[p], g = (whole[p] - ridge[p] + q.h + q.r * mean) * (1 - c) + c * now[p], r = std::round(80 * (q.r + (waves(g) - q.r) * step(0, .4, c))) / 80, h = g - whole[p] + ridge[p] - r * mean;
    if (std::fabs(h) > 8190) most++; high[p] = std::clamp(int(std::lround(h)), -8192, 8191); touched[p] = 1; fresh[word(p)] = (fresh[word(p)] & 0x80ffc000u) | uint32_t(high[p] + 8192) | uint32_t(std::clamp(int(std::lround(r * 80)), 0, 127)) << 24; }
#pragma omp parallel for
  for (size_t p = 0; p < CELLS; p++) { if (!touched[p]) continue; const int64_t i = int64_t(p) % N, j = int64_t(p) / N; auto lean = [&](int di, int dj) { double s = .5 * (high[size_t(fold(i + di, j + dj))] - high[size_t(fold(i - di, j - dj))]); return uint32_t(std::clamp(int(std::lround(s / 24)), -15, 15) + 16); };
    uint32_t& w = fresh[word(p)]; w = (w & 0xff003fffu) | lean(1, 0) << 14 | lean(0, 1) << 19; }
  // The second plane holds what the soil rule reads: height over the sea in thirds of a metre, water that runs there, rain. New land gets its own height and the rain of the nearest old land; land that sank gets nothing.
  std::vector<int32_t> from(CELLS, -1); { std::vector<int32_t> list; for (size_t p = 0; p < CELLS; p++) if (was[p] > 5 && !lake(p)) from[p] = int32_t(p), list.push_back(int32_t(p)); for (size_t k = 0; k < list.size(); k++) for (int e = 0; e < 8; e++) if (size_t q = beside(size_t(list[k]), e); from[q] < 0) from[q] = from[size_t(list[k])], list.push_back(int32_t(q)); }
  // New land gets the plants that stand behind the old coast, as far from it as the new land lies before it.
  auto behind = [&](size_t p) { const size_t q = node(cw::unit(at[size_t(from[p])] * 2 - at[p])); return was[q] > 5 && !lake(q) ? q : size_t(from[p]); };
  {    size_t raised = 0; for (size_t p = 0; p < CELLS; p++) if (touched[p] && (!lake(p) || gone[p])) { const double h = whole[p] + high[p] + (((fresh[word(p)] >> 24) & 127) / 80. - 1) * ridge[p]; uint32_t& w = fresh[map.header->cells + word(p)]; if (sea[p] || h <= 0) { w = 0; continue; } const bool old_land = was[p] > 5 && !lake(p); raised += !old_land; w = ((old_land ? w : lakes[word(size_t(from[p]))]) & 0xfff80000u) | uint32_t(std::clamp(int(std::lround(3 * h)), 3, 32767)); }
    printf("height and rain for the soil of %zu cells of new land\n", raised); }
  // the margin of the chart: heights as beyond the fold, slopes turned round
  for (int64_t t = -1; t <= N; t++) for (auto [i, j] : {std::pair<int64_t, int64_t>{t, -1}, {t, N}, {-1, t}, {N, t}}) { const size_t p = size_t(fold(i, j)), here = size_t((j + 1) * W + i + 1); uint32_t w = fresh[word(p)]; const bool corner = (i < 0 || i >= N) && (j < 0 || j >= N);
      auto turn = [](uint32_t s) { return s ? 32 - s : 31u; }; if (!corner) w = (w & 0xff003fffu) | turn(w >> 14 & 31) << 14 | turn(w >> 19 & 31) << 19; if (!touched[p]) continue; fresh[here] = w; fresh[map.header->cells + here] = fresh[map.header->cells + word(p)]; }
  double before = 0, after = 0, all = 0, shelf_was = 0, shelf = 0, moved = 0; for (size_t p = 0; p < CELLS; p++) { double a = area[p], q = whole[p] + high[p] + (((fresh[word(p)] >> 24) & 127) / 80. - 1) * ridge[p]; all += a; if (was[p] > 0) before += a; if (q > 0) after += a; if (was[p] <= 0 && was[p] > -200) shelf_was += a; if (q <= 0 && q > -200) shelf += a; if (touched[p]) moved += a; }
  printf("land %.1f%% -> %.1f%%, sea less than 200 m deep %.1f%% -> %.1f%%, ground touched on %.1f%%, %zu heights out of range\n", 100 * before / all, 100 * after / all, 100 * shelf_was / all, 100 * shelf / all, 100 * moved / all, most);
  auto header = *map.header; header.check = peri::plates::check(fresh.data(), fresh.size());
  auto save = [&](const char* name, std::initializer_list<std::pair<const void*, size_t>> parts) { std::ofstream f(out + "/" + name, std::ios::binary); for (auto [p, n] : parts) f.write(static_cast<const char*>(p), std::streamsize(n)); if (!f.flush()) { fprintf(stderr, "cannot write %s\n", name); exit(1); } };
  save("pelagos.pcr", {{&header, sizeof header}, {fresh.data(), fresh.size() * 4}}); clock_.say("pelagos.pcr");
  auto load = [&](const char* setting, int index) { auto data = disk(setting); if (data[size_t(index)] != map.header->check) { fprintf(stderr, "%s was not made for this crust\n", setting); exit(1); } data[size_t(index)] = header.check; return data; };
  auto put = [&](const char* name, const std::vector<uint32_t>& data) { save(name, {{data.data(), data.size() * 4}}); };
  put("pelagos.pcv", load("PERI_VOIDS", 13));
  { std::ifstream in(getenv("PERI_ISLES")); std::ofstream of(out + "/pelagos.isles"); std::string line; size_t dropped = 0, all_ = 0; double x, y, z; while (std::getline(in, line)) { if (std::sscanf(line.c_str(), "%lf %lf %lf", &x, &y, &z) == 3) { all_++; const size_t p = node(cw::unit({x, y, z})); if (change[p] > 0 && !sea[p]) { dropped++; continue; } } of << line << '\n'; } printf("islands of the warm sea: %zu of %zu now lie on land and are left out\n", dropped, all_); }

  { auto life = load("PERI_BIOSPHERE", 12); const int n = int(life[3]), wide = n + 2, by = N / n; const size_t cells = size_t(n) * size_t(n), all_ = size_t(wide) * size_t(wide); std::vector<int32_t> near(cells, -1), list; std::vector<char> up(cells), whole_land(cells);
    // At start the game plants the lands of PERI_RANGES with the mean of all older land. Written down here, those plants and the ground under them stay when the other land changes.
    { const uint32_t* grown = reinterpret_cast<const uint32_t*>(peri::biosphere::active.header) + 32; size_t kept = 0; for (size_t k = 0; k < all_; k++) if (!(life[32 + k] | life[32 + all_ + k]) && (grown[k] | grown[all_ + k])) { kept++; for (size_t layer = 0; layer < life[6]; layer++) life[32 + layer * all_ + k] = grown[layer * all_ + k]; } printf("plants of the game's own new lands: %zu cells\n", kept); }
    for (size_t c = 0; c < cells; c++) { const size_t i = c % size_t(n) * size_t(by), j = c / size_t(n) * size_t(by); bool was_land = true; for (int b = 0; b < by * by; b++) { size_t p = (j + size_t(b / by)) * size_t(N) + i + size_t(b % by); was_land &= was[p] > 5; up[c] |= touched[p] && now[p] > -60; } if (was_land) near[c] = int32_t(c), whole_land[c] = 1, list.push_back(int32_t(c)); }
    auto bend = [&](int64_t i, int64_t j) { if (i < 0 || i >= n) i = i < 0 ? -1 - i : 2 * n - 1 - i, j = n - 1 - j; if (j < 0 || j >= n) j = j < 0 ? -1 - j : 2 * n - 1 - j, i = n - 1 - i; return size_t(j * n + i); };
    for (size_t k = 0; k < list.size(); k++) for (int e = 0; e < 8; e++) if (size_t q = bend(list[k] % n + DI[e], list[k] / n + DJ[e]); near[q] < 0) near[q] = near[size_t(list[k])], list.push_back(int32_t(q));
    for (size_t c = 0; c < cells; c++) if (up[c] && !whole_land[c]) { const size_t q = behind((c / size_t(n) * size_t(by) + size_t(by / 2)) * size_t(N) + c % size_t(n) * size_t(by) + size_t(by / 2)), b = q / size_t(N) / size_t(by) * size_t(n) + q % size_t(N) / size_t(by); if (whole_land[b]) near[c] = int32_t(b); }
    const std::vector<uint32_t> old_life = life; uint32_t* plane = life.data() + 32; size_t given = 0; for (size_t layer = 0; layer < life[6]; layer++) for (int64_t j = -1; j <= n; j++) for (int64_t i = -1; i <= n; i++) { size_t c = bend(i, j); if (!up[c] || whole_land[c]) continue; given++; plane[layer * all_ + size_t((j + 1) * wide + i + 1)] = old_life[32 + layer * all_ + (size_t(near[c]) / size_t(n) + 1) * size_t(wide) + size_t(near[c]) % size_t(n) + 1]; }
    life[10] = peri::plates::check(plane, life.size() - 32); put("pelagos.pve", life); printf("plants for %zu cells of new land\n", given / life[6]); }

  // Rivers: they follow the ground, end where the sea now begins, and never run uphill.
  { auto file = load("PERI_RIVERS", 8); const uint32_t* a = net; const size_t n = count; struct Reach { double h, rise; float lost; char moved, sea; }; std::vector<Reach> reach(n);
    auto crust = [&](const uint32_t* t, V3 d) { double i, j; spot(d, i, j); i += 1, j += 1; const size_t x = size_t(i), y = size_t(j); const uint32_t* q = t + y * size_t(W) + x; return lith::hermite<false>(i - double(x), j - double(y), lith::read(q[0], 24), lith::read(q[1], 24), lith::read(q[W], 24), lith::read(q[W + 1], 24)); };
#pragma omp parallel for schedule(dynamic, 4096)
    for (size_t m = 0; m < n; m++) { Reach& t = reach[m]; const uint32_t* w = a + a[0] + m * tr::words; const V3 d = pieces[m].at; const double h = w[1] / 1024.; t = {h, 0, 0, 0, 0}; const auto was_ = crust(bed, d), now_ = crust(fresh.data(), d); if (was_.h == now_.h && was_.r == now_.r) continue;
      const auto l = peri::geo::layers_at(d.x, d.y, d.z, 8); const double ground = l.whole + now_.h + (now_.r - 1) * l.ridge; t.moved = 1; t.rise = now_.h - was_.h + (now_.r - was_.r) * l.ridge; const size_t p = node(d); bool shore = sea[p]; for (int k = 0; k < 8; k++) shore |= sea[beside(p, k)] != 0; t.sea = ground < -2 && shore; const bool dry = w[0] >> 20 & 1 && gone[node(d)]; t.h = std::max(0., dry ? ground - 6 : std::min(h + t.rise, ground + 3)); if (dry) t.sea |= 2; }
    const std::vector<int32_t>& order = springs;
    std::vector<char> keep(n, 1), mouth(n); for (int32_t k : order) { Reach& t = reach[size_t(k)]; const int32_t down = pieces[size_t(k)].down; if (t.lost > .5f * pieces[size_t(k)].flux) t.sea |= 1; if (t.sea & 1) { keep[size_t(k)] = 0; t.h = 0; if (down >= 0) reach[size_t(down)].lost += pieces[size_t(k)].flux; continue; } if (down >= 0 && reach[size_t(down)].moved) reach[size_t(down)].h = std::min(reach[size_t(down)].h, t.h); }
    for (size_t k = 0; k < n; k++) if (int32_t q = pieces[k].down; keep[k] && !(reach[k].sea & 1) && q >= 0 && reach[size_t(q)].sea & 1) mouth[size_t(q)] = keep[size_t(q)] = 1;
    for (size_t k = order.size(); k-- > 0;) if (Reach& t = reach[size_t(order[k])]; t.moved && !(t.sea & 1) && pieces[size_t(order[k])].down >= 0) t.h = std::max(t.h, reach[size_t(pieces[size_t(order[k])].down)].h);
    std::vector<uint32_t> body(size_t(tr::regions) + 1), bends; std::vector<uint32_t> turn; size_t stranded = 0, moved_ = 0, ends = 0; double deep = 0;
    for (int r = 0; r < tr::regions; r++) { body[size_t(r)] = uint32_t(body.size()); for (unsigned k = a[r]; k < a[r + 1]; k += tr::words) { const size_t m = (k - a[0]) / tr::words; if (!keep[m]) continue; const Reach& t = reach[m]; uint32_t w[6]; std::copy(a + k, a + k + 6, w);
          if (t.moved) { moved_++; deep = std::max(deep, std::fabs(t.rise)); w[1] = uint32_t(std::lround(t.h * 1024)); w[3] = (w[3] & 0xffff0000u) | uint32_t(std::clamp(std::lround((w[3] & 65535) + 3 * (t.h - double(a[k + 1]) / 1024)), 0l, 65535l)); if (t.sea & 2) w[0] &= ~(1u << 20); }
          if (mouth[m]) w[0] = (w[0] & ~(15u << 16)) | 8u << 16, ends++; if ((w[0] >> 16 & 15) == 8 && t.moved && !(t.sea & 1)) stranded++;
          turn.push_back(mouth[m] ? 0 : tr::atlas.control(k)); body.insert(body.end(), w, w + 6); } }
    body[size_t(tr::regions)] = uint32_t(body.size()); const size_t left = turn.size(), blocks = (left + 31) / 32; bends.resize(2 * blocks); for (size_t b = 0; b < blocks; b++) { bends[2 * b] = uint32_t(bends.size()); for (size_t k = b * 32; k < std::min(left, b * 32 + 32); k++) if (turn[k]) bends[2 * b + 1] |= 1u << (k & 31), bends.push_back(turn[k]); }
    file.resize(32); file[1] = 2, file[7] = uint32_t(body.size()), file[10] = peri::plates::check(body.data(), body.size()), file[12] = uint32_t(left), file[20] = uint32_t(bends.size()), file[21] = peri::plates::check(bends.data(), bends.size()); file.insert(file.end(), body.begin(), body.end()); file.insert(file.end(), bends.begin(), bends.end()); put("pelagos.rov", file);
    printf("rivers: %zu of %zu pieces left, %zu moved, %zu new mouths, %zu end on land\n", left, n, moved_, ends, stranded); }
}
