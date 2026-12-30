// The history of the plates. Each plate keeps its rock in its own turning frame, so nothing is smeared by moving.
// Rules, formulas and sources: rules/pelagos.md, "Crust and rock".
#include "crust.hpp"
#include <omp.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <numeric>
#include <set>
#include "crust.break.hpp"
#include "crust.layers.hpp"
#include "crust.mantle.hpp"
namespace cw {
namespace {
constexpr double YEAR = 3.15576e7;
// Metres a year that rain and rivers take from ground at mean height h: 0.06 mm for each km on old low land, and up to 13 times
// as much where high ground is cut into steep valleys (river basins measured by Pinet and Souriau 1988).
inline double worn_away(double h) { return h / 16e6 * (1 + std::min(12.0, h * h / 2.25e6)); }
struct M3 { V3 a, b, c; };  // rows
V3 operator*(const M3& m, V3 v) { return {dot(m.a, v), dot(m.b, v), dot(m.c, v)}; }
V3 back(const M3& m, V3 v) { return m.a * v.x + m.b * v.y + m.c * v.z; }
M3 turned(const M3& m, V3 w) {  // m after a turn of |w| radians around w
  double t = length(w); if (t < 1e-15) return m;
  V3 k = w * (1 / t); double c = std::cos(t), s = std::sin(t);
  auto col = [&](V3 v) { return v * c + cross(k, v) * s + k * (dot(k, v) * (1 - c)); };
  V3 x = unit(col({m.a.x, m.b.x, m.c.x})), y = col({m.a.y, m.b.y, m.c.y}); y = unit(y - x * dot(x, y)); V3 z = cross(x, y);
  return {{x.x, y.x, z.x}, {x.y, y.y, z.y}, {x.z, y.z, z.z}};
}

// One column of rock. crust 0 means empty. Lengths in m, times in years since the start.
struct Rock {
  float crust = 0, cover = 0;    // crystalline crust, and sediment on top
  float born = 0, belt = 0;      // when the crust formed; when it was last heated, folded or built up
  float light = 0;               // share of continental rock
  float fold = 0, fc = 0, fs = 0;// total shortening, and its direction (cos and sin of twice the angle in the plate's frame)
  float worn = 0, lift = 0;      // rock removed from the top; present thickening, m/year
  float laid = 0;                // when the present sediment began to gather
};
constexpr int B = 16;  // cells are kept in blocks of B x B
struct Block { std::array<Rock, B * B> rock; std::array<bool, B * B> inner; };

struct Plate {
  int id = 0; M3 frame{}; V3 speed{0, 0, 0}; std::vector<std::unique_ptr<Block>> blocks;
};

// A push of rock: taken from one plate, given to another at a place on the globe.
struct Event { int from, to; Rock rock; V3 place; double area; };

class History {
 public:
  History(const CrustRules& rules, double radius, int level) : R(rules), radius(radius), fine(256, radius), coarse(64, radius), mantle({radius, rules.core, rules.gravity}, rules.seed), round_(coarse.size()) {
    set_level(level); const int m = coarse.n;
    for (size_t i = 0; i < round_.size(); i++) for (int e = 0; e < 8; e++) { Cell k = wrap(m, {int(i / size_t(m) / size_t(m)), int64_t(i) % m + Grid::DX[e], int64_t(i) / m % m + Grid::DY[e]}); round_[i][size_t(e)] = int((k.face * m + k.y) * m + k.x); }
  }
  void run(World&, const std::vector<std::pair<int, double>>& plan);

 private:
  CrustRules R; double radius; Sheet fine, coarse; Mantle mantle; std::vector<std::array<int, 8>> round_;  // the 8 neighbours of each coarse cell
  int64_t n = 0; double cell = 0; std::vector<Plate> plates; int next_id = 0;
  double now = 0, sea = 0; struct { double arcs = 0, shells = 0, sunk = 0, dived = 0, mud = 0, worn = 0, basalt = 0; } sum;  // m3 of continental rock: made by arcs, settled from the sea, lost as dense roots, dived, dived as mud; moved by rivers; and basalt that turned to mud
  struct Vent { int64_t plate; V3 place; double fed, volume; }; std::vector<Vent> vents;  // volcanoes of the arcs, in the frame of their plate; when last fed, and with how much in this step
  std::vector<std::pair<int, int>> openings;  // breaks that have not moved yet
  std::vector<float> seas;  // the height of the sea every 10 million years
  std::vector<std::pair<V3, double>> hang;                                                  // where slabs hang now, and their weight in N
  std::vector<int> top; std::vector<float> dry, light, strength;  // the globe as seen from above, on the fine sheet
  struct Contact { double length = 0; M3 link{}; }; std::map<std::pair<int, int>, Contact> contacts; std::map<int, V3> pull;
  std::map<std::pair<int, int>, std::vector<float>> ruling;  // which plate rides on top, for each pair and coarse cell: 1 the first, -1 the second

  void set_level(int level) { n = int64_t(256) << level; cell = M_PI / 2 / double(n) * radius; }
  Rock* find(const Plate& p, int64_t i) const { int64_t x = i % n, y = i / n % n, f = i / (n * n), m = n / B; Block* b = p.blocks[size_t((f * m + y / B) * m + x / B)].get(); if (!b) return nullptr; Rock* r = &b->rock[size_t(y % B * B + x % B)]; return r->crust > 0 ? r : nullptr; }
  int64_t where(const Plate& p, V3 world) const { FacePoint f = locate(back(p.frame, world)); auto c = [&](double a) { return std::clamp(int64_t((a + 1) / 2 * double(n)), int64_t(0), n - 1); }; return (f.face * n + c(f.b)) * n + c(f.a); }
  bool inner(const Plate& p, int64_t i) const { int64_t x = i % n, y = i / n % n, f = i / (n * n), m = n / B; return p.blocks[size_t((f * m + y / B) * m + x / B)]->inner[size_t(y % B * B + x % B)]; }
  Rock& make(Plate& p, int64_t i) { int64_t x = i % n, y = i / n % n, f = i / (n * n), m = n / B; auto& b = p.blocks[size_t((f * m + y / B) * m + x / B)]; if (!b) b = std::make_unique<Block>(); return b->rock[size_t(y % B * B + x % B)]; }
  int64_t cell_of(int64_t block, int k) const { int64_t m = n / B, f = block / (m * m), y = block / m % m, x = block % m; return (f * n + y * B + k / B) * n + x * B + k % B; }
  V3 middle(int64_t i) const { return cell_direction(n, {int(i / (n * n)), i % n, i / n % n}); }
  int64_t beside(int64_t i, int k) const { int64_t x = i % n + Grid::DX[k], y = i / n % n + Grid::DY[k], f = i / (n * n); if (x < 0 || y < 0 || x >= n || y >= n) { Cell c = wrap(n, {int(f), x, y}); return (c.face * n + c.y) * n + c.x; } return (f * n + y) * n + x; }
  double area_of(int64_t i) const { const double q = M_PI / 4; double a = std::tan(q * ((2 * (i % n) + 1) / double(n) - 1)), b = std::tan(q * ((2 * (i / n % n) + 1) / double(n) - 1)), w = 2 * q / double(n) * radius; return w * w * (1 + a * a) * (1 + b * b) / std::pow(1 + a * a + b * b, 1.5); }

  // How hot the young planet still was: 1 now, 2 at the start.
  double vigour() const { return 1 + std::exp2(-now / 1.0e9); }
  double floor_thickness() const { return 7000 * 9.81 / R.gravity * vigour(); }  // melt under a ridge starts at a pressure, so its depth and the crust go as 1/gravity
  double thickest() const { return 36e3 + (5000 * 9.81 / R.gravity - 1800) * R.mantle / (R.mantle - R.crust); }  // Tibet stands 5 km high on Earth; rock of the same strength holds less under more gravity. Fresh belts are hot and float 1.8 km higher
  // Height a column would float at without water, from ridge rock with no crust, m.
  double floating(const Rock& r) const {
    double t = (now - r.born) / 1e6, cold = t < 70 ? 241 * std::sqrt(std::max(t, 0.0)) : 2683 - 2202 * std::exp(-t / 62.8), root = 1800 * (1 - std::exp(-(now - r.belt) / 150e6));
    return r.crust * (R.mantle - R.crust) / R.mantle + r.cover * (R.mantle - R.sediment) / R.mantle - (r.light * root + (1 - r.light) * cold);
  }
  double height(double dry_height) const { double h = dry_height - sea; return h > 0 ? h : h * R.mantle / (R.mantle - R.sea); }  // water presses the floor down

  struct Job { size_t p, b; };                 // one block of one plate
  std::vector<Job> jobs() const { std::vector<Job> v; for (size_t p = 0; p < plates.size(); p++) for (size_t b = 0; b < plates[p].blocks.size(); b++) if (plates[p].blocks[b]) v.push_back({p, b}); return v; }
  std::vector<std::vector<char>> reach() const;  // for each plate, the blocks that hold rock or lie beside one that does
  void look();                 // refreshes top, dry, light, strength and the sea
  void inner_flags();
  std::vector<std::vector<float>> regional() const;  // mean floating height of each plate within some 300 km, on the coarse sheet
  int coarse_cell(V3 d) const { FacePoint f = locate(d); int m = coarse.n; auto c = [&](double a) { return std::clamp(int((a + 1) / 2 * m), 0, m - 1); }; return (f.face * m + c(f.b)) * m + c(f.a); }
  void spread(std::vector<float>& sum, std::vector<float>& share, int rounds) const;
  void begin();                // the first shell and its first breaks
  void meet(double years);     // where plates overlap, the heavier one dives or both crumple
  std::map<std::array<int, 3>, double> room_at;  // in this step: how far from a front the first room was found
  double plough(Plate& p, V3 from, V3 way, double start, double volume, double light, double most, double scale, double years);
  double pile(Plate& p, V3 top, double wide, double volume, double light, double most, double years);  // lays rock down as a cone; returns what found room
  void erupt(double years);    // what the vents of the arcs were fed in this step
  void open(double years);     // where plates part, new sea floor or stretched continent
  void offset(int a, int b);   // a new opening breaks into straight ridges across the motion, joined by faults along it
  bool hidden(const std::vector<size_t>& others, V3 d, double high) const { for (size_t q : others) if (const Rock* r = find(plates[q], where(plates[q], d))) if (floating(*r) > high) return true; return false; }
  std::vector<size_t> beside_plates(const std::vector<std::vector<char>>& touch, size_t p, V3 d) const { std::vector<size_t> v; const int64_t m = n / B; for (size_t q = 0; q < plates.size(); q++) if (q != p) { int64_t o = where(plates[q], d); if (touch[q][size_t((o / (n * n) * m + o / n % n / B) * m + o % n / B)]) v.push_back(q); } return v; }
  void wear(double years);     // rain and rivers, coarsely: worn off high ground, laid down in low ground
  void hot_spots(double years);
  double drive(double most);   // turns the plates for at most this many years; returns how long
  void rearrange();            // breaks and welds
  void weld(int a, int b);
  void part();                 // pieces of a plate that no longer touch go their own way
  void refine();
  void write(World&);
  void save(const std::string& path) const;  // the whole state, so a run can go on later
 public:
  void load(const std::string& path);
};

std::vector<std::vector<char>> History::reach() const {
  const int64_t m = n / B; std::vector<std::vector<char>> out(plates.size());
#pragma omp parallel for schedule(dynamic)
  for (size_t p = 0; p < plates.size(); p++) { out[p].resize(plates[p].blocks.size()); for (size_t b = 0; b < out[p].size(); b++) if (plates[p].blocks[b]) { int64_t i = int64_t(b); out[p][b] = 1; for (int e = 0; e < 8; e++) { Cell c = wrap(m, {int(i / (m * m)), i % m + Grid::DX[e], i / m % m + Grid::DY[e]}); out[p][size_t((c.face * m + c.y) * m + c.x)] = 1; } } }
  return out;
}

void History::inner_flags() {
  const auto all = jobs();
#pragma omp parallel for schedule(dynamic, 16)
  for (size_t j = 0; j < all.size(); j++) for (int k = 0; k < B * B; k++) {
    auto [p, b] = all[j]; Block* block = plates[p].blocks[b].get(); bool in = block->rock[k].crust > 0; int64_t i = cell_of(int64_t(b), k);
    for (int e = 0; in && e < 8; e++) in = find(plates[p], beside(i, e)) != nullptr;
    block->inner[k] = in;
  }
}

// Averages with the neighbours, only where there is something to average.
void History::spread(std::vector<float>& sum, std::vector<float>& share, int rounds) const {
  std::vector<float> a(sum.size()), b(sum.size());
  for (int r = 0; r < rounds; r++) {
    for (size_t i = 0; i < sum.size(); i++) { a[i] = 2 * sum[i]; b[i] = 2 * share[i]; for (int e = 0; e < 8; e++) { size_t o = size_t(round_[i][size_t(e)]); float w = e % 2 ? 0.5f : 1; a[i] += w * sum[o]; b[i] += w * share[o]; } a[i] /= 8; b[i] /= 8; }
    sum.swap(a); share.swap(b);
  }
}

std::vector<std::vector<float>> History::regional() const {
  std::vector<std::vector<float>> out(plates.size());
#pragma omp parallel for schedule(dynamic)
  for (size_t p = 0; p < plates.size(); p++) {
    std::vector<float> sum(coarse.size()), share(coarse.size());
    for (size_t b = 0; b < plates[p].blocks.size(); b++) if (auto& block = plates[p].blocks[b]) for (int k = 0; k < B * B; k += 5) if (const Rock& r = block->rock[size_t(k)]; r.crust > 0) { size_t c = size_t(coarse_cell(plates[p].frame * middle(cell_of(int64_t(b), k)))); sum[c] += float(floating(r)); share[c] += 1; }
    spread(sum, share, 3); for (size_t i = 0; i < sum.size(); i++) sum[i] = share[i] > 0 ? sum[i] / share[i] : -1e5f;
    out[p] = std::move(sum);
  }
  return out;
}

void History::look() {
  const size_t c = fine.size(); top.assign(c, -1); dry.assign(c, 0); light.assign(c, 0); strength.assign(c, 0);
#pragma omp parallel for schedule(dynamic, 1024)
  for (size_t i = 0; i < c; i++) {
    double best = -1e9;
    for (size_t p = 0; p < plates.size(); p++) if (const Rock* r = find(plates[p], where(plates[p], fine.d[i]))) if (double h = floating(*r); h > best) {
      best = h; top[i] = int(p); dry[i] = float(h); light[i] = r->light * float(std::min(1.0, r->crust / 25e3));
      double t = (now - r->born) / 1e6, rest = (now - r->belt) / 1e6;  // cold sea floor is strong; old quiet continents are strongest, their seams weak
      strength[i] = float((1 - light[i]) * 9e12 * std::min(1.0, std::sqrt(t / 80)) + light[i] * (4e12 + 10e12 * (1 - std::exp(-rest / 600)))) / float(vigour() * vigour()) + 3e11f;  // strength goes as the square of the cold lid's thickness, thinner on the hot young planet
    }
  }
  std::vector<size_t> bare; for (size_t i = 0; i < c; i++) if (top[i] < 0) bare.push_back(i);
  while (!bare.empty()) {  // slivers that no plate covers yet belong to a neighbour
    std::vector<size_t> left; std::vector<std::pair<size_t, size_t>> fill; const int m = fine.n; auto id = [&](Cell k) { return size_t((k.face * m + k.y) * m + k.x); };
    for (size_t i : bare) { size_t o = i; Cell k{int(i / size_t(m) / size_t(m)), int64_t(i) % m, int64_t(i) / m % m}; for (int e = 0; e < 8 && o == i; e++) if (size_t j = id(wrap(m, {k.face, k.x + Grid::DX[e], k.y + Grid::DY[e]})); top[j] >= 0) o = j; if (o == i) left.push_back(i); else fill.push_back({i, o}); }
    for (auto [i, o] : fill) top[i] = top[o], dry[i] = dry[o], light[i] = light[o], strength[i] = strength[o];
    bare = std::move(left);
  }
  std::vector<int> number(plates.size()); for (int t : top) number[size_t(t)] = 1;  // a plate that has been swallowed whole is gone
  int kept = 0; for (size_t p = 0; p < number.size(); p++) { if (!number[p]) { number[p] = -1; continue; } if (size_t(kept) != p) plates[size_t(kept)] = std::move(plates[p]); number[p] = kept++; }
  plates.resize(size_t(kept)); for (int& t : top) t = number[size_t(t)];
  double all = 0; for (double a : fine.area) all += a;
  double lo = -20000, hi = 20000;
  for (int k = 0; k < 40; k++) { sea = (lo + hi) / 2; double v = 0; for (size_t i = 0; i < c; i++) v += std::max(0.0, -height(dry[i])) * fine.area[i]; (v > R.water * all ? hi : lo) = sea; }
}

void History::begin() {
  std::vector<float> none(Mantle::POINTS); std::vector<V3> flow;
  for (double t = 0; t < 150e6;) {  // the shell is still soft: heat rises and sinks until cells of flow have formed
    flow = mantle.free_flow(); double most = 0; for (V3 v : flow) most = std::max(most, length(v));
    double dt = std::min(2e6, 3e5 / std::max(most, 1e-9)); mantle.step(dt, 0, flow, none); t += dt;
  }
  Plate p{next_id++, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 0, 0}, {}}; p.blocks.resize(size_t(6 * (n / B) * (n / B)));
  Rock first; first.crust = float(floor_thickness()); first.born = -80e6f; first.belt = -80e6f;
  for (auto& b : p.blocks) { b = std::make_unique<Block>(); b->rock.fill(first); }
  plates.push_back(std::move(p)); look();
}

// Puts rock into plate p, starting `start` metres along `way` and going on until all of it has found room. Thickness can only grow
// to what the rock can carry, less near the edge: a wedge in front, then a high plain that widens.
double History::plough(Plate& p, V3 from, V3 way, double start, double volume, double light, double most, double scale, double years) {
  const V3 aside = cross(from, way); double left = volume; int misses = -int(5e5 / cell);  // the front itself may have just been cleared
  const std::array<int, 3> front{p.id, coarse_cell(from), int(most)}; const auto known = room_at.find(front); bool first = known == room_at.end();
  for (double s = first ? start : std::max(start, start + std::floor((known->second - 3e5 - start) / cell) * cell); left > 0 && s < start + 3e6 && misses < 4; s += cell) {
    int64_t i = 0; Rock* r = nullptr;  // rock also gives way sideways, to where the pile is lowest
    for (double t : {0.0, -4e4, 4e4, -8e4, 8e4}) if (int64_t o = where(p, unit(from + way * (s / radius) + aside * (t / radius))); Rock* v = find(p, o)) if (!r || v->crust < r->crust) i = o, r = v;
    if (!r) { misses++; continue; } misses = std::max(misses, 0);
    double a = area_of(i), room = (std::min(most, 30e3 + (thickest() - 30e3) * (1 - std::exp(-(s - start + cell) / scale))) - r->crust) * a, put = std::clamp(room, 0.0, left);
    if (put <= 0) continue;
    if (first) room_at[front] = s, first = false;
    double h = put / a; r->light = float((r->light * r->crust + h * light) / (r->crust + h)); r->crust += float(h); r->lift += float(h / years * 0.3); r->belt += float((now - r->belt) * std::min(1.0, h / 3000));
    V3 d = middle(i), w = back(p.frame, way); double angle = std::atan2(dot(w, Grid::north(d)), dot(w, Grid::east(d))), q = h / r->crust; r->fold += float(q); r->fc += float(q * std::cos(2 * angle)); r->fs += float(q * std::sin(2 * angle));
    left -= put;
  }
  return volume - left;
}

double History::pile(Plate& p, V3 top_, double wide, double volume, double light, double most, double years) {
  V3 e = Grid::east(top_), o = cross(top_, e); const double step = 0.7 * cell; const int s = int(2.2 * wide / step) + 1; std::vector<std::pair<int64_t, double>> spots; double sum = 0, put = 0;
  for (int a = -s; a <= s; a++) for (int b = -s; b <= s; b++) if (std::hypot(a, b) * step < 2.2 * wide + 0.5 * cell) spots.push_back({where(p, unit(top_ + e * (a * step / radius) + o * (b * step / radius))), 0});
  std::sort(spots.begin(), spots.end()); spots.erase(std::unique(spots.begin(), spots.end()), spots.end());
  for (auto& [i, w] : spots) if (find(p, i)) { double q = length(p.frame * middle(i) - top_) * radius; w = std::exp(-q * q / (2 * wide * wide)); sum += w * area_of(i); }
  for (auto [i, w] : spots) if (Rock* r = find(p, i)) {
    double h = std::min(volume * w / sum, most - r->crust); if (h <= 0) continue;
    r->light = float((r->light * r->crust + h * light) / (r->crust + h)); r->crust += float(h); r->lift += float(h / years * 0.3); r->belt += float((now - r->belt) * std::min(1.0, h / 3000)); put += h * area_of(i);
  }
  return put;
}

// Melt from a diving slab does not rise everywhere: it gathers from some 40 km around into a vent that is already hot. So an arc is a
// row of volcanoes, which merge as they grow. A vent that has moved away from the melt goes cold.
void History::erupt(double years) {
  std::erase_if(vents, [&](const Vent& v) { return now - v.fed > 5e6; });
  std::vector<double> made(plates.size());
#pragma omp parallel for schedule(dynamic, 1)
  for (size_t k = 0; k < plates.size(); k++) for (Vent& v : vents) if (v.volume > 0 && v.plate == plates[k].id) {
    Plate& p = plates[k]; double left = v.volume; const double most = 40e3;  // the roots of volcanic arcs are dense and drop off early
    for (double wide = std::max(15e3, 0.5 * cell); left > 0.01 * v.volume && wide < 200e3; wide *= 2) left -= pile(p, p.frame * v.place, wide, left, 1, most, years);
    made[k] += v.volume - left; v.volume = 0;
  }
  for (double m : made) sum.arcs += m;
}

void History::meet(double years) {
  inner_flags(); const size_t P = plates.size(); const auto all = jobs(); const auto touch = reach(); std::vector<std::vector<Event>> found(all.size()); const auto mean = regional();
  std::vector<const float*> rule(P * P, nullptr); for (size_t p = 0; p < P; p++) for (size_t q = 0; q < P; q++) if (auto it = ruling.find(std::minmax(plates[p].id, plates[q].id)); it != ruling.end()) rule[p * P + q] = it->second.data();
#pragma omp parallel for schedule(dynamic, 16)
    for (size_t j = 0; j < all.size(); j++) {
      auto [p, b] = all[j]; Block* block = plates[p].blocks[b].get(); const V3 centre = plates[p].frame * middle(cell_of(int64_t(b), B * B / 2 + B / 2)); std::vector<size_t> others; const int64_t m = n / B;
      for (size_t q = 0; q < P; q++) if (q != p) { int64_t o = where(plates[q], centre); if (touch[q][size_t((o / (n * n) * m + o / n % n / B) * m + o % n / B)]) others.push_back(q); }
      if (others.empty()) continue;
      for (int k = 0; k < B * B; k++) if (const Rock& r = block->rock[k]; r.crust > 0) {
        V3 d = plates[p].frame * middle(cell_of(int64_t(b), k)); int place = -1;
        for (size_t q : others) {
          int64_t o = where(plates[q], d); const Rock* s = find(plates[q], o); if (!s || !(block->inner[k] || inner(plates[q], o))) continue;
          if (place < 0) place = coarse_cell(d);
          double lead = mean[p][size_t(place)] - mean[q][size_t(place)]; if (auto* l = rule[p * P + q]) lead += 1500 * l[place] * (plates[p].id < plates[q].id ? 1 : -1);  // a slab that hangs down keeps the side
          if (lead < 0 || (lead == 0 && p < q)) { found[j].push_back({int(p), int(q), r, d, area_of(cell_of(int64_t(b), k))}); break; }
        }
      }
    }
  room_at.clear(); std::map<std::pair<int, int>, std::vector<int>> vents_in; for (size_t t = 0; t < vents.size(); t++) vents_in[{int(vents[t].plate), coarse_cell(vents[t].place)}].push_back(int(t));
  std::erase_if(hang, [](auto& h) { return (h.second *= 0.7) < 1e15; });
  std::map<std::pair<int, int>, Contact> seen; for (auto& [k, v] : pull) v = v * 0.7;
  std::map<std::pair<int, int>, std::pair<std::vector<float>, std::vector<float>>> says;
  for (auto& list : found) for (Event& e : list) { int a = plates[size_t(e.from)].id, b = plates[size_t(e.to)].id; auto& [sum, share] = says[std::minmax(a, b)]; if (sum.empty()) sum.resize(coarse.size()), share.resize(coarse.size()); size_t c = size_t(coarse_cell(e.place)); sum[c] += b < a ? 1 : -1; share[c] += 1; }
  for (auto it = ruling.begin(); it != ruling.end();) { bool a = false, b = false; for (Plate& p : plates) a |= p.id == it->first.first, b |= p.id == it->first.second; it = a && b ? std::next(it) : ruling.erase(it); }
  for (auto& [k, v] : says) { spread(v.first, v.second, 3); auto& o = ruling[k]; o.resize(coarse.size()); for (size_t i = 0; i < o.size(); i++) o[i] = v.second[i] > 0 ? 0.6f * o[i] + 0.4f * v.first[i] / v.second[i] : 0.98f * o[i]; }
  for (auto& list : found) for (Event& e : list) { Rock* r = find(plates[size_t(e.from)], where(plates[size_t(e.from)], e.place)); if (r) r->crust = 0; }
  for (auto& list : found) for (Event& e : list) {
    Plate &a = plates[size_t(e.from)], &b = plates[size_t(e.to)]; V3 v = cross(a.speed - b.speed, e.place) * radius; double speed = length(v); if (speed < 1e-4) v = Grid::east(e.place), speed = 1e-4;
    V3 way = v * (1 / speed); double border = e.area / (speed * years); border = std::min(border, 3 * cell);
    if (e.rock.crust > 14e3 && e.rock.light > 0.3) {  // too light to dive: both sides crumple
      double volume = (e.rock.crust + e.rock.cover) * e.area, kind = (e.rock.crust * e.rock.light + e.rock.cover) / (e.rock.crust + e.rock.cover); double held = plough(a, e.place, way * -1, cell, 0.35 * volume, kind, thickest(), 350e3, years); held += plough(b, e.place, way, 0, volume - held, kind, thickest(), 200e3, years);
      if (double left = 1 - held / volume; left > 0) {  // no room: this rock slides under the other plate and stays there, as India does under Tibet
        Rock& r = make(a, where(a, e.place)); r = e.rock; r.crust *= float(left); r.cover *= float(left); if (r.crust < 1000) sum.sunk += r.crust * r.light * e.area, r.crust = 0;
      }
      // full plains cannot take more: they jam, and the plates must stop or go elsewhere
      auto key = std::minmax(a.id, b.id); Contact& c = seen[key]; double k = 1.2e13 * (1 + 30 * (1 - held / volume)) / (speed + 5e-3) * border * radius * radius; V3 d = e.place;
      c.length += border; c.link.a = c.link.a + V3{1 - d.x * d.x, -d.x * d.y, -d.x * d.z} * k; c.link.b = c.link.b + V3{-d.x * d.y, 1 - d.y * d.y, -d.y * d.z} * k; c.link.c = c.link.c + V3{-d.x * d.z, -d.y * d.z, 1 - d.z * d.z} * k;
    } else {  // it dives. Mud is scraped off, water from the slab melts the mantle where the slab is deep enough, and its weight pulls the plate
      double deep = 100e3 * 9.81 / R.gravity, start = 60e3 + deep;  // slabs dive at about 45 degrees after a gentle bend
      const double down = std::min(1000.0, double(e.rock.cover)), scraped = e.rock.cover - down;  // the lowest mud slips under, a thicker pile is scraped off into a low wedge, as long as that has room (von Huene and Scholl 1991)
      const double kept = scraped > 0 ? plough(b, e.place, way, 0, scraped * e.area, 1, 25e3, 200e3, years) : 0;
      sum.dived += e.rock.crust * e.rock.light * e.area; sum.mud += e.rock.cover * e.area - kept;
      for (int k = 0; k < 3; k++) for (double s = start + 30e3 * k; s < start + 200e3; s += cell) {
        V3 up = unit(e.place + way * (s / radius)); if (!find(b, where(b, up))) continue;
        V3 at = back(b.frame, up); const int home = coarse_cell(at); int best = -1; double near = 40e3 / radius;
        for (int g = -1; g < 8; g++) if (auto it = vents_in.find({b.id, g < 0 ? home : round_[size_t(home)][size_t(g)]}); it != vents_in.end()) for (int t : it->second) if (double far = length(vents[size_t(t)].place - at); far < near) near = far, best = t;
        if (best < 0) best = int(vents.size()), vents.push_back({b.id, at, now, 0}), vents_in[{b.id, home}].push_back(best);
        vents[size_t(best)].fed = now; vents[size_t(best)].volume += 600 * vigour() * e.area; break;
      }
      double old = std::max(0.0, (now - e.rock.born) / 80e6); hang.push_back({e.place, 0.3 * 2.5e12 * std::min(1.2, std::sqrt(old)) * border}); V3& t = pull[a.id]; t = t + cross(e.place, way) * (0.3 * 5e12 * std::min(1.2, std::sqrt(old)) * border * radius);
    }
  }
  for (auto& [k, c] : contacts) { c.length *= 0.7; c.link = {c.link.a * 0.7, c.link.b * 0.7, c.link.c * 0.7}; }
  for (auto& [k, c] : seen) { Contact& o = contacts[k]; o.length += 0.3 * c.length; o.link = {o.link.a + c.link.a * 0.3, o.link.b + c.link.b * 0.3, o.link.c + c.link.c * 0.3}; }
}

// The gap between two plates is shared along the line on which they part: each gets the half nearer to its own edge, and every cell
// knows when the ridge passed it, so nothing depends on the size of a cell or of a time step.
void History::open(double years) {
  const size_t P = plates.size(); const auto all = jobs(); const auto touch = reach(); std::vector<std::vector<int64_t>> edge(P); std::vector<std::vector<int64_t>> parts(all.size());
#pragma omp parallel for schedule(dynamic, 16)
  for (size_t j = 0; j < all.size(); j++) for (int k = 0; k < B * B; k++) if (auto [p, b] = all[j]; plates[p].blocks[b]->rock[size_t(k)].crust > 0) {
    int64_t i = cell_of(int64_t(b), k); for (int e = 0; e < 8; e += 2) if (!find(plates[p], beside(i, e))) { parts[j].push_back(i); break; } }
  for (size_t j = 0; j < all.size(); j++) edge[all[j].p].insert(edge[all[j].p].end(), parts[j].begin(), parts[j].end());
  struct Fresh { int64_t cell, from; V3 way; Rock rock; }; std::vector<std::vector<Fresh>> fresh(P); const int FAR = 12; constexpr double NECK = 150e3;
#pragma omp parallel for schedule(dynamic, 1)
  for (size_t p = 0; p < P; p++) {
    const Plate& mine = plates[p]; std::set<int64_t> seen; std::vector<std::pair<int64_t, int64_t>> list; for (int64_t i : edge[p]) list.push_back({i, i});
    for (size_t k = 0; k < list.size(); k++) for (int e = 0; e < 8; e += 2) {
      auto [i, from] = list[k]; int64_t o = beside(i, e); if (find(mine, o) || !seen.insert(o).second) continue;
      V3 d = mine.frame * middle(o); const auto others = beside_plates(touch, p, d); auto other = [&](V3 x) { for (size_t q : others) if (find(plates[q], where(plates[q], x))) return int(q); return -1; };
      if (other(d) >= 0) continue;
      V3 a = Grid::east(d), b = cross(d, a); int q = -1, to_me = FAR, to_other = FAR;  // the nearest rock on each side
      for (int r = 1; r < FAR && (q < 0 || to_me == FAR); r++) for (int g = 0; g < 16; g++) { V3 x = unit(d + (a * std::cos(g * M_PI / 8) + b * std::sin(g * M_PI / 8)) * (r * cell / radius)); if (to_me == FAR && find(mine, where(mine, x))) to_me = r; if (q < 0) if ((q = other(x)) >= 0) to_other = r; }
      Fresh f{o, from, {0, 0, 0}, {}}; double age = 0, gone = cell; bool own = to_me <= to_other;
      if (q >= 0) {
        V3 v = cross(mine.speed - plates[size_t(q)].speed, d) * radius; double speed = length(v); f.way = speed > 0 ? v * (1 / speed) : v; double x = -1, y = -1;
        for (double s = cell / 2; s < FAR * cell && x < 0; s += cell / 2) if (find(mine, where(mine, unit(d + f.way * (s / radius))))) x = s, f.from = where(mine, unit(d + f.way * (s / radius)));
        for (double s = cell / 2; s < FAR * cell && y < 0; s += cell / 2) if (other(unit(d - f.way * (s / radius))) >= 0) y = s;
        if (x > 0 && y > 0 && speed > 1e-4) own = x <= y + cell / 2, age = std::clamp((y - x) / speed, 0.0, 20e6), gone = x;
      }
      if (!own) continue;
      const Rock& s = *find(mine, f.from); f.rock.born = f.rock.belt = float(now - age); f.rock.crust = float(floor_thickness());
      if (s.light > 0.3 && s.crust > 9e3) { double thin = std::exp(-gone / NECK); f.rock = s; f.rock.crust *= float(thin); f.rock.cover *= float(thin); f.rock.lift = 0; f.rock.belt = float(now); }  // a continent stretches before it parts
      else f.way = {0, 0, 0};
      fresh[p].push_back(f); list.push_back({o, f.from});
    }
  }
  for (size_t p = 0; p < P; p++) {
    for (Fresh& f : fresh[p]) if (dot(f.way, f.way) > 0) {  // the stretched rock comes from the neck: the last 150 km of the continent grow thin
      Plate& mine = plates[p]; V3 d = mine.frame * middle(f.cell); double need = (f.rock.crust + f.rock.cover) * area_of(f.cell), have = 0; std::vector<std::pair<Rock*, double>> neck;
      for (double s = 0; s < 3 * NECK; s += cell) { int64_t i = where(mine, unit(d + f.way * (s / radius))); if (Rock* r = find(mine, i); r && r->crust > 6e3 && r->light > 0.3) { double w = std::exp(-s / NECK) * (r->crust - 6e3); have += w * area_of(i); neck.push_back({r, w}); } }
      double share = have > 0 ? std::min(0.5, need / have) : 0; for (auto [r, w] : neck) { double off = share * w; r->belt += float((now - r->belt) * std::min(1.0, 3 * off / r->crust)); r->crust -= float(off); r->lift -= float(off / years * 0.3); }
      double got = share * have / need; f.rock.crust *= float(got); f.rock.cover *= float(got); double more = floor_thickness() - f.rock.crust; if (more > 0) f.rock.light *= float(f.rock.crust / floor_thickness()), f.rock.crust += float(more);  // melt fills what is left
    }
    for (Fresh& f : fresh[p]) make(plates[p], f.cell) = f.rock;
  }
}

// The shortest way for two plates to part is straight across their motion. A break that runs aslant falls apart into such pieces, joined
// by faults along the motion. Sea floor on both sides of a fault differs in age, so it leaves a step: a fracture zone.
void History::offset(int a, int b) {
  size_t p = plates.size(), q = p; for (size_t k = 0; k < plates.size(); k++) { if (plates[k].id == a) p = k; if (plates[k].id == b) q = k; }
  if (p == plates.size() || q == plates.size()) return;
  const V3 w = plates[q].speed - plates[p].speed; if (length(w) * radius < 1e-4) return;
  const V3 pole = unit(w), e = unit(std::fabs(pole.z) < 0.9 ? cross(pole, V3{0, 0, 1}) : cross(pole, V3{1, 0, 0})), f = cross(pole, e); constexpr double WIDE = 150e3;
  struct Piece { double at, reach; }; std::map<int, std::vector<Piece>> pieces; std::map<int, std::vector<std::pair<double, int>>> points;
  auto angle = [&](V3 d) { return std::atan2(dot(d, f), dot(d, e)); }; auto band = [&](V3 d) { return int(std::acos(std::clamp(dot(d, pole), -1.0, 1.0)) * radius / WIDE); };
  auto apart = [](double x, double y) { return std::remainder(x - y, 2 * M_PI); };
  for (size_t i = 0; i < fine.size(); i++) for (int j : {fine.xp[i], fine.yp[i]}) { size_t s = size_t(top[i]), t = size_t(top[size_t(j)]); if (!((s == p && t == q) || (s == q && t == p))) continue;
      double x = angle(fine.d[i]), y = angle(fine.d[size_t(j)]), over = apart(y, x) * (t == q ? 1 : -1); V3 m = unit(fine.d[i] + fine.d[size_t(j)]); points[band(m)].push_back({angle(m), over > 0 ? 1 : -1}); }
  for (auto& [k, list] : points) {
    std::sort(list.begin(), list.end()); const double across = radius * std::sin((k + 0.5) * WIDE / radius); if (across < 3e5) continue;
    for (size_t i = 0; i < list.size();) {
      size_t j = i; double sum_ = 0; int way = 0; while (j < list.size() && (j == i || (list[j].first - list[j - 1].first) * across < 3e5)) sum_ += list[j].first, way += list[j].second, j++;
      Piece x{sum_ / double(j - i), (list[j - 1].first - list[i].first) / 2 + 1e5 / across}; i = j; if (way <= 0) continue;  // here the plates close in
      if (auto before = pieces.find(k - 1); before != pieces.end()) for (const Piece& y : before->second) if (std::fabs(apart(x.at, y.at)) * across < 60e3) { x.at = y.at; break; }  // straight on
      pieces[k].push_back(x);
    }
  }
  for (auto [from, to] : {std::pair{p, q}, std::pair{q, p}}) for (size_t k = 0; k < plates[from].blocks.size(); k++) if (auto& block = plates[from].blocks[k]) for (int c = 0; c < B * B; c++) if (Rock& r = block->rock[size_t(c)]; r.crust > 0) {
          int64_t i = cell_of(int64_t(k), c); V3 d = plates[from].frame * middle(i); auto it = pieces.find(band(d)); if (it == pieces.end()) continue;
          for (const Piece& x : it->second) if (double t = apart(angle(d), x.at); std::fabs(t) < x.reach && (t > 0 ? q : p) == to && !find(plates[to], i)) { make(plates[to], i) = r; r.crust = 0; break; } }
}

void History::wear(double years) {
  // Coarse rivers on the sheet of 245 km cells: which basins and shelves the worn rock fills, up to what level, and what goes far out.
  const Sheet& g = coarse; const int f = fine.n / g.n, m = g.n; const size_t c = g.size(); std::vector<float> z(c), share(c), level(c, -100), dust(c); std::vector<double> size(c), load(c), sea_room(c), pit_room(c);
  const double wet_fill = (R.mantle - R.sea) / (R.mantle - R.sediment), dry_fill = R.mantle / (R.mantle - R.sediment);  // mud needed for each metre that the ground rises
  auto up = [&](size_t i) { size_t w = size_t(fine.n), x = i % w / size_t(f), y = i / w % w / size_t(f); return (i / w / w * size_t(m) + y) * size_t(m) + x; };
  for (size_t i = 0; i < fine.size(); i++) { size_t o = up(i); double h = height(dry[i]); z[o] += float(h * fine.area[i]); size[o] += fine.area[i]; sea_room[o] += std::max(0.0, -100 - h) * fine.area[i] * wet_fill; if (h > 0) load[o] += worn_away(h) * years * fine.area[i]; }
  for (size_t i = 0; i < c; i++) z[i] /= float(size[i]);
  for (size_t i = 0; i < fine.size(); i++) { size_t o = up(i); pit_room[o] += std::max(0.0, z[o] - height(dry[i])) * fine.area[i] * dry_fill; }
  std::vector<int> order(c); std::iota(order.begin(), order.end(), 0); std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return z[size_t(a)] > z[size_t(b)]; });
  double far = 0, wet = 0;
  for (int i_ : order) {
    size_t i = size_t(i_); double left = load[i]; if (left <= 0) continue;
    int down = -1; double best = 0;
    for (int o : round_[i]) { double s = (z[i] - z[size_t(o)]) / length(g.d[size_t(o)] - g.d[i]); if (s > best) best = s, down = o; }
    bool lake = down < 0 && z[i] > 0; double room = lake ? pit_room[i] : sea_room[i] * (z[i] > -1000 ? 1 : 0.35); if (lake) level[i] = z[i];
    double put = std::min(left, room); if (room > 0) share[i] = float(put / (lake ? pit_room[i] : sea_room[i])); left -= put;
    if (down >= 0) load[size_t(down)] += left; else far += left;
  }
  for (auto* v : {&share, &level}) { std::vector<float> one(c, 1); spread(*v, one, 2); }  // fans and lakes have no corners
  for (size_t i = 0; i < c; i++) if (z[i] < -1000) wet += size[i];
  for (size_t i = 0; i < c; i++) if (z[i] < -1000) dust[i] = float(far / std::max(wet, 1.0));
  const float shells = float(2e-6 * years); sum.shells += 2e-6 * years * wet;  // tiny shells settle in the open sea, 2 m per million years
  auto at = [&](const std::vector<float>& v, V3 d) { FacePoint q = locate(d); double x = (q.a + 1) / 2 * m - 0.5, y = (q.b + 1) / 2 * m - 0.5; int64_t x0 = int64_t(std::floor(x)), y0 = int64_t(std::floor(y)); double u = x - double(x0), w = y - double(y0);
    auto v1 = [&](int64_t a, int64_t b) { Cell k = wrap(m, {q.face, a, b}); return double(v[size_t((k.face * m + k.y) * m + k.x)]); }; return (1 - w) * ((1 - u) * v1(x0, y0) + u * v1(x0 + 1, y0)) + w * ((1 - u) * v1(x0, y0 + 1) + u * v1(x0 + 1, y0 + 1)); };
  struct Change { float crust = 0, light = 0, off = 0, mud = 0, rain = 0; }; const auto all = jobs(); const auto touch = reach(); std::vector<std::array<Change, B * B>> change(all.size()); std::vector<std::array<double, 3>> moved(all.size()); const double thick = thickest();
#pragma omp parallel for schedule(dynamic, 16)
  for (size_t j = 0; j < all.size(); j++) {
    auto [p, b] = all[j]; const Block* block = plates[p].blocks[b].get(); const auto others = beside_plates(touch, p, plates[p].frame * middle(cell_of(int64_t(b), B * B / 2 + B / 2)));
    for (int k = 0; k < B * B; k++) { const Rock& r = block->rock[size_t(k)]; if (r.crust <= 0) continue; Change& x = change[j][size_t(k)]; int64_t i = cell_of(int64_t(b), k); double gain = 0, kind = 0;
      // deep crust creeps from thick to thin places, the faster the thicker and hotter it is
      for (int e = 0; e < 8; e++) if (const Rock* o = find(plates[p], beside(i, e))) { double h = 0.5 * (r.crust + o->crust) / thick, q = std::min(0.1, 1.0e-3 * 1e6 * std::pow(h, 6) * years / (cell * cell)) * (e % 2 ? 0.5 : 1) * 0.66, dh = q * (o->crust - r.crust); gain += dh; kind += dh * (dh > 0 ? o->light : r.light); }
      x.crust = float(gain); x.light = float(kind); double high = floating(r); V3 d = plates[p].frame * middle(i); if (hidden(others, d, high)) continue;  // under another plate no rain falls
      double h = height(high), a = area_of(i); if (h > 0) x.off = float(std::min(h, worn_away(h) * years));
      double room = at(level, d) - h; if (room > 0) x.mud = float(at(share, d) * room * (h > 0 ? dry_fill : wet_fill));
      x.rain = float(at(dust, d)); x.mud += x.rain; if (h < -1000) x.rain = shells; else x.rain = 0;
      moved[j][0] += x.off * a; moved[j][1] += x.mud * a; moved[j][2] += std::max(0.f, x.off - r.cover) * (1 - r.light) * a; }
  }
  double worn = 0, laid = 0; for (auto& v : moved) worn += v[0], laid += v[1], sum.basalt += v[2];
  const float even = float(laid > 0 ? worn / laid : 0); sum.worn += worn;  // all that is worn off is laid down somewhere
#pragma omp parallel for schedule(dynamic, 16)
  for (size_t j = 0; j < all.size(); j++) for (int k = 0; k < B * B; k++) {
    Rock& r = plates[all[j].p].blocks[all[j].b]->rock[size_t(k)]; if (r.crust <= 0) continue; const Change& x = change[j][size_t(k)];
    float before = r.crust; r.crust = std::max(500.f, r.crust + x.crust); r.light = std::clamp((r.light * before + x.light) / r.crust, 0.f, 1.f); r.lift *= 0.7f;
    float mud = std::min(x.off, r.cover); r.cover -= mud; r.crust -= x.off - mud; r.worn += x.off - mud;
    if (r.cover < 1) r.laid = float(now);
    r.cover += x.mud * even + x.rain;
  }
}
void History::hot_spots(double years) {  // where a plume of hot rock comes up, lava breaks through whatever plate lies above
  int level = 0; while (radius - mantle.r[size_t(level)] > 500e3) level++;
  const int W = Mantle::NLON, H = Mantle::NLAT; const float* t = &mantle.heat[size_t(level) * Mantle::POINTS]; double mean = 0, share = 0; for (int i = 0; i < H * W; i++) mean += t[i] * mantle.weight[size_t(i / W)], share += mantle.weight[size_t(i / W)]; mean /= share;
  for (int i = 2; i < H - 2; i++) for (int j = 0; j < W; j++) {
    float v = t[i * W + j]; double extra = v - mean; if (extra < 200 || t[i * W + j - 8 * Mantle::POINTS] - mean < 100) continue; bool peak = true;
    for (int a = -2; a <= 2 && peak; a++) for (int b = -2; b <= 2; b++) if ((a || b) && t[(i + a) * W + (j + b + W) % W] >= v) { peak = false; break; }
    if (!peak) continue;
    V3 d = mantle.dir[size_t(i * W + j)]; double wide = 60e3, volume = 1.2e5 * 1e9 * extra / 300 * years / 1e6;  // Hawaii: about 0.1 km3 a year
    for (Plate& p : plates) if (find(p, where(p, d))) {
      V3 v = cross(p.speed, d) * years; int parts = 1 + int(length(v) * radius / (cell / 2));  // the plate slid over the plume during this step
      for (int part = 0; part < parts; part++) {
        V3 c = unit(d + v * ((part + 0.5) / parts)); pile(p, c, wide, volume / parts, 0, 25e3, years);
      }
      break;
    }
  }
}

double History::drive(double most) {
  const size_t P = plates.size(); std::vector<std::vector<float>> shares(P, std::vector<float>(Mantle::POINTS)); std::vector<float> all(Mantle::POINTS), thick(Mantle::POINTS);
  for (size_t i = 0; i < fine.size(); i++) { size_t q = size_t(mantle.point(fine.d[i])); float a = float(fine.area[i]); shares[size_t(top[i])][q] += a; all[q] += a; thick[q] += a * light[i]; }
  for (int i = 0; i < Mantle::NLAT; i++) for (int j = 0; j < Mantle::NLON; j++) { size_t q = size_t(i * Mantle::NLON + j); if (all[q] > 0) { for (auto& s : shares) s[q] /= all[q]; thick[q] /= all[q]; } else shares[size_t(top[size_t([&] { FacePoint f = locate(mantle.dir[q]); int m = fine.n; auto c = [&](double a) { return std::clamp(int((a + 1) / 2 * m), 0, m - 1); }; return (f.face * m + c(f.b)) * m + c(f.a); }())])][q] = 1; }
  std::vector<double> force(3 * P), link(9 * P * P); std::map<int, size_t> of; for (size_t p = 0; p < P; p++) of[plates[p].id] = p;
  for (auto& [id, t] : pull) if (of.count(id)) { size_t p = of[id]; force[3 * p] = t.x; force[3 * p + 1] = t.y; force[3 * p + 2] = t.z; }
  for (auto& [k, c] : contacts) if (of.count(k.first) && of.count(k.second)) { size_t a = of[k.first], b = of[k.second]; const V3 row[3] = {c.link.a, c.link.b, c.link.c};
      for (size_t i = 0; i < 3; i++) for (size_t j = 0; j < 3; j++) { double v = j == 0 ? row[i].x : j == 1 ? row[i].y : row[i].z; link[(3 * a + i) * 3 * P + 3 * a + j] += v; link[(3 * b + i) * 3 * P + 3 * b + j] += v; link[(3 * a + i) * 3 * P + 3 * b + j] -= v; link[(3 * b + i) * 3 * P + 3 * a + j] -= v; } }
  auto w = mantle.plate_speeds(shares, force, link);
  double fastest = 1e-9; for (size_t p = 0; p < P; p++) plates[p].speed = w[p];
  for (auto [a, b] : openings) offset(a, b);
  openings.clear();
  for (size_t i = 0; i < top.size(); i++) fastest = std::max(fastest, length(cross(w[size_t(top[i])], fine.d[i])) * radius);
  const double years = std::min(most, 4 * cell / fastest);
  std::vector<V3> v(Mantle::POINTS, V3{0, 0, 0}); for (size_t p = 0; p < P; p++) for (size_t i = 0; i < v.size(); i++) if (shares[p][i] > 0) v[i] = v[i] + cross(w[p], mantle.dir[i]) * (radius * shares[p][i]);
  mantle.step(years, now, v, thick);
  for (Plate& p : plates) p.frame = turned(p.frame, p.speed * years);
  return years;
}

void History::weld(int a, int b) {  // b becomes part of a
  Plate &p = plates[size_t(a)], &q = plates[size_t(b)]; const size_t blocks = p.blocks.size(); std::vector<char> want(blocks);
  for (size_t k = 0; k < blocks; k++) if (q.blocks[k]) for (int c = 0; c < B * B; c += 5) { int64_t i = where(p, q.frame * middle(cell_of(int64_t(k), c))); int64_t m = n / B; want[size_t((i / (n * n) * m + i / n % n / B) * m + i % n / B)] = 1; }
  std::vector<std::unique_ptr<Block>> fresh(blocks);
#pragma omp parallel for schedule(dynamic, 16)
  for (size_t k = 0; k < blocks; k++) if (want[k]) { fresh[k] = std::make_unique<Block>(); bool any = false; for (int c = 0; c < B * B; c++) { int64_t i = cell_of(int64_t(k), c); const Rock* r = find(q, where(q, p.frame * middle(i))); if (!r || (find(p, i) && r->crust * r->light < 8000)) continue; fresh[k]->rock[c] = *r, any = true; } if (!any) fresh[k].reset(); }
  for (size_t k = 0; k < blocks; k++) if (fresh[k]) { if (!p.blocks[k]) p.blocks[k] = std::make_unique<Block>(); for (int c = 0; c < B * B; c++) if (const Rock& r = fresh[k]->rock[c]; r.crust > 0) {
        Rock& o = p.blocks[k]->rock[c]; if (o.crust <= 0) { o = r; continue; }
        // continent hidden below the other one becomes its root, as far as it can carry it
        double add = std::min(double(r.crust), std::max(0.0, thickest() - o.crust)); o.light = float((o.light * o.crust + r.light * add) / (o.crust + add)); o.crust += float(add); o.cover += r.cover; sum.sunk += (r.crust - add) * r.light * area_of(cell_of(int64_t(k), c)); } }
  plates.erase(plates.begin() + b);
}

void History::part() {
  const size_t c = fine.size(); std::vector<int> piece(c, -1); std::vector<double> size; std::vector<int> owner; std::vector<size_t> stack; const int m = fine.n;
  auto beside_ = [&](size_t i, int e) { Cell k = wrap(m, {int(i / size_t(m) / size_t(m)), int64_t(i) % m + Grid::DX[e], int64_t(i) / m % m + Grid::DY[e]}); return size_t((k.face * m + k.y) * m + k.x); };
  for (size_t s = 0; s < c; s++) if (piece[s] < 0) { int id = int(size.size()); size.push_back(0); owner.push_back(top[s]); piece[s] = id; stack.push_back(s);
      while (!stack.empty()) { size_t i = stack.back(); stack.pop_back(); size.back() += fine.area[i]; for (int e = 0; e < 8; e += 2) if (size_t o = beside_(i, e); piece[o] < 0 && top[o] == top[i]) piece[o] = id, stack.push_back(o); } }
  std::vector<int> main_(plates.size(), -1); for (size_t k = 0; k < size.size(); k++) if (int& b = main_[size_t(owner[k])]; b < 0 || size[k] > size[size_t(b)]) b = int(k);
  std::vector<std::map<int, int>> around(size.size()); for (size_t i = 0; i < c; i++) for (int e = 0; e < 8; e += 2) if (size_t o = beside_(i, e); piece[o] != piece[i]) around[size_t(piece[i])][piece[o]]++;
  std::vector<int> go(size.size());  // the plate each piece joins; -1 its own
  for (size_t k = 0; k < size.size(); k++) { go[k] = owner[k]; if (int(k) == main_[size_t(owner[k])]) continue; if (size[k] > 3e12) { go[k] = -1; continue; } int most = 0; for (auto [o, n_] : around[k]) if (int(o) == main_[size_t(owner[size_t(o)])] && n_ > most) most = n_, go[k] = owner[size_t(o)]; }
  const size_t had = plates.size(); auto cell_at = [&](V3 d) { FacePoint f = locate(d); auto q = [&](double a) { return std::clamp(int64_t((a + 1) / 2 * m), int64_t(0), int64_t(m - 1)); }; return size_t((f.face * m + q(f.b)) * m + q(f.a)); };
  std::vector<std::pair<size_t, int>> join;
  for (size_t p = 0; p < had; p++) {
    std::map<int, size_t> to; for (size_t b = 0; b < plates[p].blocks.size(); b++) if (plates[p].blocks[b]) for (int k = 0; k < B * B; k++) { Rock& r = plates[p].blocks[b]->rock[size_t(k)]; if (r.crust <= 0) continue;
          int64_t i = cell_of(int64_t(b), k); size_t w = cell_at(plates[p].frame * middle(i)), q = size_t(piece[w]); for (int e = 0; e < 8 && owner[q] != int(p); e++) q = size_t(piece[beside_(w, e)]);  // hidden under a neighbour: goes with the ground beside it
          if (owner[q] != int(p) || go[q] == int(p)) continue;
          int key = go[q] < 0 ? -1 - int(q) : go[q]; if (!to.count(key)) { Plate n_{next_id++, plates[p].frame, plates[p].speed, {}}; n_.blocks.resize(plates[p].blocks.size()); to[key] = plates.size(); if (key >= 0) join.push_back({plates.size(), key}); plates.push_back(std::move(n_)); }
          make(plates[to[key]], i) = r; r.crust = 0; }
  }
  for (size_t k = join.size(); k-- > 0;) weld(join[k].second, int(join[k].first));  // from the back, so numbers stay right
  look();
}

void History::rearrange() {
  const double rub = 3e20 / YEAR / 300e3;  // stickiness of the soft layer under the plates over its thickness, Pa year/m
  for (auto [p, b] : jobs()) if (std::all_of(plates[p].blocks[b]->rock.begin(), plates[p].blocks[b]->rock.end(), [](const Rock& r) { return r.crust <= 0; })) plates[p].blocks[b].reset();
  look(); part(); auto wild = mantle.free_flow(); std::vector<V3> flow(fine.size());
#pragma omp parallel for
  for (size_t i = 0; i < fine.size(); i++) {  // smooth reading of the flow between its grid points
    V3 d = fine.d[i]; double t = std::acos(std::clamp(d.z, -1.0, 1.0)) / M_PI * Mantle::NLAT - 0.5, p = std::atan2(d.y, d.x) / (2 * M_PI) * Mantle::NLON; int a = std::clamp(int(std::floor(t)), 0, Mantle::NLAT - 2), b = int(std::floor(p)); double u = std::clamp(t - a, 0.0, 1.0), v = p - b;
    auto g = [&](int y, int x) { return wild[size_t(y * Mantle::NLON + (x % Mantle::NLON + Mantle::NLON) % Mantle::NLON)]; };
    V3 s = (g(a, b) * (1 - v) + g(a, b + 1) * v) * (1 - u) + (g(a + 1, b) * (1 - v) + g(a + 1, b + 1) * v) * u; flow[i] = s - d * dot(s, d);
  }
  for (int round = 0; round < (plates.size() == 1 ? 6 : 1); round++) {
    std::vector<Cut> cuts(plates.size()); std::vector<double> size(plates.size()); for (size_t i = 0; i < top.size(); i++) size[size_t(top[i])] += fine.area[i];
#pragma omp parallel for schedule(dynamic)
    for (size_t p = 0; p < plates.size(); p++) if (size[p] > 2e13) cuts[p] = break_plate(fine, coarse, top, int(p), flow, strength, rub);
    size_t had = plates.size(); bool broke = false;
    for (size_t p = 0; p < had; p++) if (Cut& c = cuts[p]; !c.side.empty() && c.side.size() == fine.size() && c.after < 0.9 * c.before) {
      Plate q{next_id++, plates[p].frame, plates[p].speed, {}}; q.blocks.resize(plates[p].blocks.size()); size_t kept = 0, moved = 0;
      auto side = [&](V3 d) { FacePoint f = locate(d); int m = fine.n; double x = (f.a + 1) / 2 * m - 0.5, y = (f.b + 1) / 2 * m - 0.5; int64_t x0 = int64_t(std::floor(x)), y0 = int64_t(std::floor(y)); double s = 0;
        for (int e = 0; e < 4; e++) { int64_t X = x0 + e % 2, Y = y0 + e / 2; double g = std::fabs(e % 2 ? x - double(x0) : 1 - x + double(x0)) * std::fabs(e / 2 ? y - double(y0) : 1 - y + double(y0)); Cell k = wrap(m, {f.face, X, Y}); size_t i = size_t((k.face * m + k.y) * m + k.x); s += g * c.side[i]; } return s > 0.5; };
      for (size_t k = 0; k < q.blocks.size(); k++) if (auto& o = plates[p].blocks[k]) for (int a = 0; a < B * B; a++) if (o->rock[a].crust > 0) { int64_t i = cell_of(int64_t(k), a);
            if (side(q.frame * middle(i))) { make(q, i) = o->rock[a]; o->rock[a].crust = 0; moved++; } else kept++; }
      if (!moved) continue;
      if (!kept) { plates[p].blocks = std::move(q.blocks); continue; }
      openings.push_back({plates[p].id, q.id}); plates.push_back(std::move(q)); broke = true;
    }
    look(); if (!broke) break;
  }
  part();
  for (bool again = true; again && plates.size() > 2;) {  // weld plates that no longer gain from sliding past each other, and lost scraps
    again = false; const size_t P = plates.size(); std::vector<Fit> fit(P); std::vector<double> size(P); std::map<std::pair<int, int>, std::vector<std::pair<int, double>>> border;
    for (size_t i = 0; i < top.size(); i++) { size_t p = size_t(top[i]); fit[p].add(fine.d[i], flow[i], fine.area[i]); size[p] += fine.area[i]; for (int o : {fine.xp[i], fine.yp[i]}) if (top[size_t(o)] != top[i]) border[std::minmax(top[i], top[size_t(o)])].push_back({int(i), fine.step * M_PI / 4}); }
    std::vector<V3> best(P); for (size_t p = 0; p < P; p++) best[p] = fit[p].turn(radius);
    std::map<std::pair<int, int>, double> gain;
    for (auto& [k, list] : border) {
      size_t a = size_t(k.first), b = size_t(k.second); double length_ = 0, slip = 0; for (auto [i, l] : list) length_ += l, slip += l * length(cross(best[a] - best[b], fine.d[size_t(i)])) * radius;
      auto c = contacts.find(std::minmax(plates[a].id, plates[b].id)); double jam = c == contacts.end() ? 0 : std::min(1.0, c->second.length / length_);
      gain[k] = slip * (1e12 + 1.2e13 * jam) - rub / 2 * ((fit[a] + fit[b]).miss(radius) - fit[a].miss(radius) - fit[b].miss(radius));
    }
    std::pair<int, int> pick{-1, -1}; double most = 0;
    for (auto& [k, g] : gain) { double v = g; if (std::min(size[size_t(k.first)], size[size_t(k.second)]) < 4e11) v = 1e30 * double(border[k].size()); if (v > most) most = v, pick = k; }
    if (pick.first >= 0) { int a = pick.first, b = pick.second; if (size[size_t(a)] < size[size_t(b)]) std::swap(a, b); weld(a, b); look(); again = true; }
  }
}

// Twice as many cells along each side. Edges and values are read between the old cells, so no steps are left.
void History::refine() {
  const int64_t old = n, wide = old / B; n *= 2; cell /= 2; const int64_t m = n / B;
  for (Plate& p : plates) {
    auto was = std::move(p.blocks); p.blocks.clear(); p.blocks.resize(size_t(6 * m * m)); std::vector<char> want(size_t(6 * wide * wide));
    auto rock_at = [&](Cell c) -> const Rock* { const Block* b = was[size_t((c.face * wide + c.y / B) * wide + c.x / B)].get(); if (!b) return nullptr; const Rock* r = &b->rock[size_t(c.y % B * B + c.x % B)]; return r->crust > 0 ? r : nullptr; };
    for (int64_t k = 0; k < 6 * wide * wide; k++) if (was[size_t(k)]) for (int e = -1; e < 8; e++) { Cell c{int(k / (wide * wide)), k % wide, k / wide % wide}; if (e >= 0) c = wrap(wide, {c.face, c.x + Grid::DX[e], c.y + Grid::DY[e]}); want[size_t((c.face * wide + c.y) * wide + c.x)] = 1; }
#pragma omp parallel for schedule(dynamic, 16)
    for (int64_t k = 0; k < 6 * m * m; k++) { const int64_t f = k / (m * m), y = k / m % m, x = k % m; if (!want[size_t((f * wide + y / 2) * wide + x / 2)]) continue;
      auto b = std::make_unique<Block>(); bool any = false;
      for (int c = 0; c < B * B; c++) {
        const int64_t X = x * B + c % B, Y = y * B + c / B, sx = X % 2 ? 1 : -1, sy = Y % 2 ? 1 : -1; double full = 0, all = 0; Rock r{}; const Rock* near = nullptr; double most = 0; std::array<double, 10> v{};
        for (int64_t a = -1; a <= 1; a++) for (int64_t e = -1; e <= 1; e++) {  // a smooth hill three cells wide, moved a quarter cell towards the new middle
          auto w1 = [](int64_t q) { return q == 0 ? 0.6875 : q > 0 ? 0.28125 : 0.03125; }; double w = w1(a) * w1(e); all += w; const Rock* o = rock_at(wrap(old, {int(f), X / 2 + a * sx, Y / 2 + e * sy})); if (!o) continue;
          full += w; if (w > most) most = w, near = o; const float q[10] = {o->crust, o->cover, o->born, o->belt, o->light, o->fold, o->fc, o->fs, o->worn, o->laid}; for (size_t t = 0; t < 10; t++) v[t] += w * q[t]; }
        if (full < 0.5 * all) continue;
        for (double& t : v) t /= full;
        r = *near; r.crust = float(v[0]); r.cover = float(v[1]); r.born = float(v[2]); r.belt = float(v[3]); r.light = float(v[4]); r.fold = float(v[5]); r.fc = float(v[6]); r.fs = float(v[7]); r.worn = float(v[8]); r.laid = float(v[9]); b->rock[size_t(c)] = r; any = true;
      }
      if (any) p.blocks[size_t(k)] = std::move(b); }
  }
}

void History::write(World& w) {
  Columns left(w.grid.cells, now); left.sea = seas; left.sea.push_back(float(sea));
  const Grid& g = w.grid; auto ground = w.field("ground_start"), uplift = w.field("uplift"), crust = w.field("crust"), part = w.field("continent"), age = w.field("crust_age"), fold = w.field("fold"), rock = w.field("rock"), old = w.field("rock_age");
#pragma omp parallel for schedule(dynamic, 4096)
  for (int64_t i = 0; i < g.cells; i++) {
    V3 d = g.middle(i); const Plate* p = nullptr; const Rock* near = nullptr; double best = -1e9;
    for (const Plate& q : plates) if (const Rock* r = find(q, where(q, d))) if (double h = floating(*r); h > best) best = h, near = r, p = &q;
    if (!p) { crust[i] = float(floor_thickness()); ground[i] = float(height(crust[i] * (R.mantle - R.crust) / R.mantle)); rock[i] = 2; part[i] = age[i] = fold[i] = uplift[i] = 0; old[i] = float(std::log2(1e4)); continue; }  // a ridge opening right now
    FacePoint f = locate(back(p->frame, d)); double x = (f.a + 1) / 2 * double(n) - 0.5, y = (f.b + 1) / 2 * double(n) - 0.5; int64_t x0 = int64_t(std::floor(x)), y0 = int64_t(std::floor(y)); double sum = 0, h = 0, c = 0, l = 0, fo = 0, li = 0, wo = 0, co = 0, fc = 0, fs = 0;
    for (int e = 0; e < 4; e++) { double k = (e % 2 ? x - double(x0) : 1 - x + double(x0)) * (e / 2 ? y - double(y0) : 1 - y + double(y0)); Cell q = wrap(n, {f.face, x0 + e % 2, y0 + e / 2}); if (const Rock* r = find(*p, (q.face * n + q.y) * n + q.x)) sum += k, h += k * floating(*r), c += k * r->crust, l += k * r->light, fo += k * r->fold, li += k * r->lift, wo += k * r->worn, co += k * r->cover, fc += k * r->fc, fs += k * r->fs; }
    h /= sum; c /= sum; l /= sum; fo /= sum; li /= sum; wo /= sum; co /= sum; h = height(h);
    ground[i] = float(h); crust[i] = float(c); part[i] = float(l); fold[i] = float(fo); age[i] = float(now - near->born);
    double t = std::max(1.0, (now - near->born) / 1e6), raise = (R.mantle - R.crust) / R.mantle * li, wear_ = h > 0 ? worn_away(h) * R.crust / R.mantle : 0, sink = l < 0.5 ? 175e-6 / std::sqrt(t) : 0;
    uplift[i] = float(raise + wear_ - sink);
    double quiet = now - near->belt; int k; size_t o = size_t(i); left.cover[o] = float(co); left.start[o] = near->laid; left.worn[o] = float(wo); left.quiet[o] = float(quiet);
    V3 here = back(p->frame, d), was = p->frame * Grid::east(here); double turn = 2 * std::atan2(dot(was, Grid::north(d)), dot(was, Grid::east(d)));  // the plate has turned since it was squeezed
    left.along_e[o] = float((fc * std::cos(turn) - fs * std::sin(turn)) / sum); left.along_n[o] = float((fc * std::sin(turn) + fs * std::cos(turn)) / sum);
    if (l < 0.4) k = 2;                                                               // sea floor
    else if (co > 300) k = h > 0 ? 6 : std::fabs(d.z) < 0.6 && h > -300 ? 8 : 7;       // sand on land, lime in warm shallows, mud below
    else if (wo < 3000) k = fo > 0.4 ? 5 : 11; else if (wo < 9000) k = fo > 0.4 ? 4 : 1; else k = fo > 0.4 ? 3 : 1;  // the deeper the cut, the hotter the rock once was
    rock[i] = float(k); old[i] = float(std::log2(std::max(1e4, l < 0.4 ? now - near->born : quiet)));
  }
  for (auto& [at, weight] : hang) { FacePoint f = locate(at); auto c = [&](double a) { return std::clamp(int64_t((a + 1) / 2 * double(g.n)), int64_t(0), g.n - 1); }; int64_t k = g.index({f.face, c(f.a), c(f.b)}); left.pull[size_t(k)] += float(weight / g.area(k)); }
  bend(w, R, left); layers(w, R, left);
}

template <class T> void put(std::ofstream& f, const std::vector<T>& v) { size_t n = v.size(); f.write((const char*)&n, 8); f.write((const char*)v.data(), long(n * sizeof(T))); }
template <class T> void get(std::ifstream& f, std::vector<T>& v) { size_t n = 0; f.read((char*)&n, 8); v.resize(n); f.read((char*)v.data(), long(n * sizeof(T))); }
void History::save(const std::string& path) const {
  std::ofstream f(path, std::ios::binary); std::vector<double> head{double(n), now, sea, double(next_id), double(plates.size())}; put(f, head); put(f, mantle.heat); put(f, seas); put(f, hang); put(f, vents);
  for (const Plate& p : plates) {
    std::vector<int> id{p.id}, used; std::vector<M3> frame{p.frame}; std::vector<V3> speed{p.speed}; std::vector<std::array<Rock, B * B>> rock;
    for (size_t b = 0; b < p.blocks.size(); b++) if (p.blocks[b]) used.push_back(int(b)), rock.push_back(p.blocks[b]->rock);
    put(f, id); put(f, frame); put(f, speed); put(f, used); put(f, rock);
  }
  if (!f) throw std::runtime_error("cannot write " + path);
}
void History::load(const std::string& path) {  // what hangs on the borders is felt again after a few steps
  std::ifstream f(path, std::ios::binary); std::vector<double> head; get(f, head); if (!f) throw std::runtime_error("cannot read " + path);
  n = int64_t(head[0]); cell = M_PI / 2 / double(n) * radius; now = head[1]; sea = head[2]; next_id = int(head[3]); get(f, mantle.heat); get(f, seas); get(f, hang); get(f, vents); plates.resize(size_t(head[4]));
  for (Plate& p : plates) {
    std::vector<int> id, used; std::vector<M3> frame; std::vector<V3> speed; std::vector<std::array<Rock, B * B>> rock; get(f, id); get(f, frame); get(f, speed); get(f, used); get(f, rock);
    p.id = id[0]; p.frame = frame[0]; p.speed = speed[0]; p.blocks.clear(); p.blocks.resize(size_t(6 * (n / B) * (n / B))); for (size_t k = 0; k < used.size(); k++) { p.blocks[size_t(used[k])] = std::make_unique<Block>(); p.blocks[size_t(used[k])]->rock = rock[k]; }
  }
}

std::string beside_fields(World& w, const std::string& stage) { return std::filesystem::path(w.path("x")).replace_filename("history-" + stage + ".bin"); }

void History::run(World& w, const std::vector<std::pair<int, double>>& plan) {
  const double start = omp_get_wtime(); if (plates.empty()) begin(); else look();
  double plate_check = now; size_t stage = 0; int step = 0; while (stage < plan.size() && (int64_t(256) << plan[stage].first) != n) stage++;
  while (now < R.age) {
    while (stage + 1 < plan.size() && now >= plan[stage + 1].second) { save(beside_fields(w, std::to_string(plan[stage].first))); stage++; refine(); }
    if (now >= plate_check) { rearrange(); seas.push_back(float(sea)); plate_check = now + 10e6; }
    double dt = drive(2e6); now += dt; meet(dt); erupt(dt); open(dt); hot_spots(dt); look(); wear(dt); step++;
    if (step % 200 == 0) write(w);  // so a long run can be watched
    if (step % 50 == 0) {
      double rock = 0, mud = 0, floor_ = 0; for (Plate& p : plates) for (size_t b = 0; b < p.blocks.size(); b++) if (p.blocks[b]) for (int k = 0; k < B * B; k++) if (const Rock& r = p.blocks[b]->rock[size_t(k)]; r.crust > 0) { double a = area_of(cell_of(int64_t(b), k)); rock += (double(r.crust) * r.light + r.cover) * a / 1e18; if (r.light < 0.3) mud += r.cover * a, floor_ += a; }  // thousand million km3
      double land = 0, all = 0, cont = 0, fast = 0, high = -1e9; for (size_t i = 0; i < top.size(); i++) { double a = fine.area[i], h = height(dry[i]); V3 v = cross(plates[size_t(top[i])].speed, fine.d[i]) * radius; all += a; land += a * (h > 0); cont += a * (light[i] > 0.5); fast += a * dot(v, v); high = std::max(high, h); }
      printf("%5.0f s  %6.0f Myr  %2zu plates  %4.1f cm/yr  continent %4.1f%%  land %4.1f%%  highest %5.0f m  mud at sea %4.0f m  rock %4.1f: arcs +%.1f, shells +%.1f, basalt +%.1f, sunk %.1f, dived %.1f, as mud %.1f, worn %.1f\n", omp_get_wtime() - start, now / 1e6, plates.size(), 100 * std::sqrt(fast / all), 100 * cont / all, 100 * land / all, high, mud / floor_, rock, sum.arcs / 1e18, sum.shells / 1e18, sum.basalt / 1e18, sum.sunk / 1e18, sum.dived / 1e18, sum.mud / 1e18, sum.worn / 1e18); fflush(stdout);
    }
  }
  look(); save(beside_fields(w, "end")); write(w);
}
}  // namespace

void crust(World& w, const CrustRules& rules, const std::string& from) {
  int level = w.grid.level; std::vector<std::pair<int, double>> plan{{0, 0}};  // old times are worn away, so they may be coarse
  for (int l = 1; l <= level; l++) plan.push_back({l, rules.age - 4e8 / (1 << (2 * (l - 1)))});
  History h(rules, w.grid.radius, 0); if (!from.empty()) h.load(from);
  h.run(w, plan);
}
}  // namespace cw

#ifdef CRUST_MAIN
int main(int argc, char** argv) {
  if (argc < 3) return fprintf(stderr, "usage: crust <data> <level> [age in million years] [seed] [saved history to go on from]\n"), 2;
  cw::World w(argv[1], cw::PELAGOS, atoi(argv[2])); cw::CrustRules r; if (argc > 3) r.age = atof(argv[3]) * 1e6; if (argc > 4) r.seed = uint64_t(atoll(argv[4])); cw::crust(w, r, argc > 5 ? argv[5] : "");
}
#endif
