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
#include "crust.break.hpp"
#include "crust.layers.hpp"
#include "crust.mantle.hpp"
namespace cw {
namespace {
constexpr double YEAR = 3.15576e7;
// Metres a year that rain and rivers take from ground at height h: 0.17 mm at 5 km as in high mountains, 0.007 mm at 1 km as on old shields.
inline double worn_away(double h) { return h * std::min(1.5, h / 5000) / 30e6; }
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
  double now = 0, sea = 0; struct { double arcs = 0, shells = 0, sunk = 0, dived = 0, mud = 0, worn = 0; } sum;  // m3 of continental rock: made by arcs, settled from the sea, lost as dense roots, dived, dived as mud; and moved by rivers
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
  double plough(Plate& p, V3 from, V3 way, double start, double volume, double light, bool volcanic, double scale, double years);
  void open();                 // where plates part, new sea floor or stretched continent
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
double History::plough(Plate& p, V3 from, V3 way, double start, double volume, double light, bool volcanic, double scale, double years) {
  double left = volume; const double most = volcanic ? 40e3 : thickest();  // the roots of volcanic arcs are dense and drop off early
  int misses = -int(5e5 / cell);  // the front itself may have just been cleared
  for (double s = start; left > 0 && s < start + (volcanic ? 5e5 : 3e6) && misses < 4; s += cell) {
    V3 at = unit(from + way * (s / radius)); int64_t i = where(p, at); Rock* r = find(p, i); if (!r) { misses++; continue; } misses = std::max(misses, 0);
    double a = area_of(i), room = (30e3 + (most - 30e3) * (1 - std::exp(-(s - start + cell) / scale)) - r->crust) * a, put = std::clamp(room, 0.0, left);
    if (put <= 0) continue;
    double h = put / a; r->light = float((r->light * r->crust + h * light) / (r->crust + h)); r->crust += float(h); r->lift += float(h / years * 0.3); r->belt += float((now - r->belt) * std::min(1.0, h / 3000));
    if (!volcanic) { V3 d = middle(i), w = back(p.frame, way); double angle = std::atan2(dot(w, Grid::north(d)), dot(w, Grid::east(d))); double q = h / r->crust; r->fold += float(q); r->fc += float(q * std::cos(2 * angle)); r->fs += float(q * std::sin(2 * angle)); }
    left -= put;
  }
  return volume - left;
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
      double volume = (e.rock.crust + e.rock.cover) * e.area, kind = (e.rock.crust * e.rock.light + e.rock.cover) / (e.rock.crust + e.rock.cover); double held = plough(a, e.place, way * -1, cell, 0.35 * volume, kind, false, 350e3, years); held += plough(b, e.place, way, 0, volume - held, kind, false, 200e3, years);
      if (double left = 1 - held / volume; left > 0) {  // no room: this rock slides under the other plate and stays there, as India does under Tibet
        Rock& r = make(a, where(a, e.place)); r = e.rock; r.crust *= float(left); r.cover *= float(left); if (r.crust < 1000) sum.sunk += r.crust * r.light * e.area, r.crust = 0;
      }
      // full plains cannot take more: they jam, and the plates must stop or go elsewhere
      auto key = std::minmax(a.id, b.id); Contact& c = seen[key]; double k = 1.2e13 * (1 + 30 * (1 - held / volume)) / (speed + 5e-3) * border * radius * radius; V3 d = e.place;
      c.length += border; c.link.a = c.link.a + V3{1 - d.x * d.x, -d.x * d.y, -d.x * d.z} * k; c.link.b = c.link.b + V3{-d.x * d.y, 1 - d.y * d.y, -d.y * d.z} * k; c.link.c = c.link.c + V3{-d.x * d.z, -d.y * d.z, 1 - d.z * d.z} * k;
    } else {  // it dives. Mud is scraped off, water from the slab melts the mantle where the slab is deep enough, and its weight pulls the plate
      double deep = 100e3 * 9.81 / R.gravity, start = 60e3 + deep;  // slabs dive at about 45 degrees after a gentle bend
      if (e.rock.cover > 0) plough(b, e.place, way, 0, 0.5 * e.rock.cover * e.area, 1, false, 200e3, years);
      sum.dived += e.rock.crust * e.rock.light * e.area; sum.mud += 0.5 * e.rock.cover * e.area;
      for (int k = 0; k < 3; k++) sum.arcs += plough(b, e.place, way, start + 30e3 * k, 600 * vigour() * e.area, 1, true, 100e3, years);
      double old = std::max(0.0, (now - e.rock.born) / 80e6); hang.push_back({e.place, 0.3 * 2.5e12 * std::min(1.2, std::sqrt(old)) * border}); V3& t = pull[a.id]; t = t + cross(e.place, way) * (0.3 * 5e12 * std::min(1.2, std::sqrt(old)) * border * radius);
    }
  }
  for (auto& [k, c] : contacts) { c.length *= 0.7; c.link = {c.link.a * 0.7, c.link.b * 0.7, c.link.c * 0.7}; }
  for (auto& [k, c] : seen) { Contact& o = contacts[k]; o.length += 0.3 * c.length; o.link = {o.link.a + c.link.a * 0.3, o.link.b + c.link.b * 0.3, o.link.c + c.link.c * 0.3}; }
}

void History::open() {
  const size_t P = plates.size(); const auto all = jobs(); struct Edge { size_t p; int64_t cell; }; std::vector<Edge> edge; std::vector<std::vector<Edge>> parts(all.size());
#pragma omp parallel for schedule(dynamic, 16)
  for (size_t j = 0; j < all.size(); j++) for (int k = 0; k < B * B; k++) if (auto [p, b] = all[j]; plates[p].blocks[b]->rock[size_t(k)].crust > 0) {
    int64_t i = cell_of(int64_t(b), k); for (int e = 0; e < 8; e += 2) if (!find(plates[p], beside(i, e))) { parts[j].push_back({p, i}); break; } }
  for (auto& v : parts) edge.insert(edge.end(), v.begin(), v.end());
  while (!edge.empty()) {  // every plate grows one cell at a time, so new floor is shared evenly
    std::vector<std::array<char, 4>> grow(edge.size()); std::vector<Edge> next;
#pragma omp parallel for schedule(dynamic, 256)
    for (size_t j = 0; j < edge.size(); j++) for (int e = 0; e < 4; e++) { auto [p, i] = edge[j]; int64_t o = beside(i, 2 * e); if (find(plates[p], o)) continue;
        V3 d = plates[p].frame * middle(o); bool taken = false; for (size_t q = 0; q < P && !taken; q++) if (q != p) taken = find(plates[q], where(plates[q], d)); grow[j][size_t(e)] = !taken; }
    for (size_t j = 0; j < edge.size(); j++) for (int e = 0; e < 4; e++) if (grow[j][size_t(e)]) {
      auto [p, i] = edge[j]; int64_t o = beside(i, 2 * e); if (find(plates[p], o)) continue;
      Rock &r = make(plates[p], o), &s = *find(plates[p], i); next.push_back({p, o});
      r = Rock{}; r.born = float(now); r.belt = float(now);
      if (s.light > 0.3 && s.crust > 12e3) { r = s; r.crust = s.crust = s.crust / 2; r.cover = s.cover = s.cover / 2; r.lift = s.lift = 0; r.belt = s.belt = float(now); }  // a continent stretches before it parts
      else r.crust = float(floor_thickness());
    }
    edge = std::move(next);
  }
}

void History::wear(double years) {
  // Coarse rivers on the sheet of 120 km cells: where the worn rock goes.
  const Sheet& g = coarse; const int f = fine.n / g.n; const size_t c = g.size(); std::vector<float> z(c), load(c), laid(c); std::vector<double> size(c);
  for (size_t i = 0; i < fine.size(); i++) { size_t m = size_t(fine.n), x = i % m / size_t(f), y = i / m % m / size_t(f), o = (i / m / m * size_t(g.n) + y) * size_t(g.n) + x; double h = height(dry[i]); z[o] += float(h * fine.area[i]); size[o] += fine.area[i]; if (h > 0) { load[o] += float(worn_away(h) * years * fine.area[i]); sum.worn += worn_away(h) * years * fine.area[i]; } }
  for (size_t i = 0; i < c; i++) z[i] /= float(size[i]);
  std::vector<int> order(c); std::iota(order.begin(), order.end(), 0); std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return z[size_t(a)] > z[size_t(b)]; });
  const int m = g.n; const double fill = (R.mantle - R.sea) / (R.mantle - R.sediment); double far = 0;  // mud needed for each metre of water it replaces
  auto id = [&](Cell k) { return int((k.face * m + k.y) * m + k.x); };
  for (int i : order) {
    double left = load[size_t(i)]; if (left <= 0) continue;
    int down = -1; double best = 0;
    for (int o : round_[size_t(i)]) { double s = (z[size_t(i)] - z[size_t(o)]) / length(g.d[size_t(o)] - g.d[size_t(i)]); if (s > best) best = s, down = o; }
    double room = z[size_t(i)] < -120 ? (-120 - z[size_t(i)]) * fill * size[size_t(i)] : down < 0 ? 500 * size[size_t(i)] : 0, put = std::min(left, down < 0 ? room : 0.35 * room);
    laid[size_t(i)] = float(put / size[size_t(i)]); left -= put; if (left <= 0) continue;
    if (down >= 0) load[size_t(down)] += float(left); else far += left;
  }
  double wet = 0; for (size_t i = 0; i < c; i++) if (z[i] < -1000) wet += size[i];
  for (size_t i = 0; i < c; i++) if (z[i] < -1000) laid[i] += float(far / std::max(wet, 1.0) + 2e-6 * years);  // the finest mud and shells settle everywhere, 2 m per million years
  sum.shells += 2e-6 * years * wet;
  auto at = [&](V3 d) { FacePoint q = locate(d); double x = (q.a + 1) / 2 * m - 0.5, y = (q.b + 1) / 2 * m - 0.5; int64_t x0 = int64_t(std::floor(x)), y0 = int64_t(std::floor(y)); double u = x - double(x0), v = y - double(y0);
    auto v1 = [&](int64_t a, int64_t b) { return double(laid[size_t(id(wrap(m, {q.face, a, b})))]); }; return (1 - v) * ((1 - u) * v1(x0, y0) + u * v1(x0 + 1, y0)) + v * ((1 - u) * v1(x0, y0 + 1) + u * v1(x0 + 1, y0 + 1)); };
  const auto all = jobs(); std::vector<std::array<float, 3 * B * B>> flow(all.size());
  const double thick = thickest();
#pragma omp parallel for schedule(dynamic, 16)
  for (size_t j = 0; j < all.size(); j++) {  // deep crust creeps from thick to thin places, the faster the thicker and hotter it is
    auto [p, b] = all[j]; const Block* block = plates[p].blocks[b].get();
    for (int k = 0; k < B * B; k++) { flow[j][size_t(3 * k)] = flow[j][size_t(3 * k + 1)] = flow[j][size_t(3 * k + 2)] = 0; const Rock& r = block->rock[k]; if (r.crust <= 0) continue; int64_t i = cell_of(int64_t(b), k);
      for (int e = 0; e < 8; e++) if (const Rock* o = find(plates[p], beside(i, e))) { double h = 0.5 * (r.crust + o->crust) / thick, q = std::min(0.1, 1.0e-3 * 1e6 * std::pow(h, 6) * years / (cell * cell)) * (e % 2 ? 0.5 : 1) * 0.66, dh = q * (o->crust - r.crust);
        flow[j][size_t(3 * k)] += float(dh); if (dh > 0) flow[j][size_t(3 * k + 1)] += float(dh * o->light), flow[j][size_t(3 * k + 2)] += float(dh); else flow[j][size_t(3 * k + 1)] += float(dh * r.light), flow[j][size_t(3 * k + 2)] += float(dh); } }
  }
#pragma omp parallel for schedule(dynamic, 16)
  for (size_t j = 0; j < all.size(); j++) {
    auto [p, b] = all[j]; Block* block = plates[p].blocks[b].get();
    for (int k = 0; k < B * B; k++) { Rock& r = block->rock[k]; if (r.crust <= 0) continue;
      float before = r.crust; r.crust = std::max(500.f, r.crust + flow[j][size_t(3 * k)]); r.light = std::clamp((r.light * before + flow[j][size_t(3 * k + 1)]) / r.crust, 0.f, 1.f); r.lift *= 0.7f;
      double h = height(floating(r));
      if (h > 0) { float off = float(std::min(h, worn_away(h) * years)), mud = std::min(off, r.cover); r.cover -= mud; r.crust -= off - mud; r.worn += off - mud; }
      if (r.cover < 1) r.laid = float(now);
      r.cover += float(at(plates[p].frame * middle(cell_of(int64_t(b), k)))); }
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
        V3 c = unit(d + v * ((part + 0.5) / parts)), e = Grid::east(c), o = cross(c, e); int s = std::max(1, int(2 * wide / cell)); double sum = 0; std::vector<std::pair<int64_t, double>> spots;
        for (int a = -s; a <= s; a++) for (int b = -s; b <= s; b++) { double q = std::hypot(a, b) * cell; int64_t k = where(p, unit(c + e * (a * cell / radius) + o * (b * cell / radius))); if (find(p, k)) { double w = std::exp(-q * q / (2 * wide * wide)); spots.push_back({k, w}); sum += w; } }
        for (auto [k, w] : spots) { Rock* r = find(p, k); r->crust = std::min(r->crust + float(volume / parts * w / sum / (cell * cell)), std::max(r->crust, 25e3f)); }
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
      plates.push_back(std::move(q)); broke = true;
      if (!kept) { plates[p].blocks = std::move(plates.back().blocks); plates.pop_back(); }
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

void History::refine() {
  const int64_t old = n; n *= 2; cell /= 2;
  for (Plate& p : plates) { std::vector<std::unique_ptr<Block>> now_(size_t(6 * (n / B) * (n / B))); const int64_t m = n / B, w = old / B;
#pragma omp parallel for schedule(dynamic, 16)
    for (int64_t k = 0; k < 6 * m * m; k++) { int64_t f = k / (m * m), y = k / m % m, x = k % m; const Block* o = p.blocks[size_t((f * w + y / 2) * w + x / 2)].get(); if (!o) continue;
      auto b = std::make_unique<Block>(); bool any = false; for (int c = 0; c < B * B; c++) { b->rock[c] = o->rock[size_t(((y % 2) * B + c / B) / 2 * B + ((x % 2) * B + c % B) / 2)]; any |= b->rock[c].crust > 0; }
      if (any) now_[size_t(k)] = std::move(b); }
    p.blocks = std::move(now_); }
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
  std::ofstream f(path, std::ios::binary); std::vector<double> head{double(n), now, sea, double(next_id), double(plates.size())}; put(f, head); put(f, mantle.heat); put(f, seas); put(f, hang);
  for (const Plate& p : plates) {
    std::vector<int> id{p.id}, used; std::vector<M3> frame{p.frame}; std::vector<V3> speed{p.speed}; std::vector<std::array<Rock, B * B>> rock;
    for (size_t b = 0; b < p.blocks.size(); b++) if (p.blocks[b]) used.push_back(int(b)), rock.push_back(p.blocks[b]->rock);
    put(f, id); put(f, frame); put(f, speed); put(f, used); put(f, rock);
  }
  if (!f) throw std::runtime_error("cannot write " + path);
}
void History::load(const std::string& path) {  // what hangs on the borders is felt again after a few steps
  std::ifstream f(path, std::ios::binary); std::vector<double> head; get(f, head); if (!f) throw std::runtime_error("cannot read " + path);
  n = int64_t(head[0]); cell = M_PI / 2 / double(n) * radius; now = head[1]; sea = head[2]; next_id = int(head[3]); get(f, mantle.heat); get(f, seas); get(f, hang); plates.resize(size_t(head[4]));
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
    double dt = drive(2e6); now += dt; meet(dt); open(); hot_spots(dt); look(); wear(dt); step++;
    if (step % 200 == 0) write(w);  // so a long run can be watched
    if (step % 50 == 0) {
      double rock = 0; for (Plate& p : plates) for (size_t b = 0; b < p.blocks.size(); b++) if (p.blocks[b]) for (int k = 0; k < B * B; k++) if (const Rock& r = p.blocks[b]->rock[size_t(k)]; r.crust > 0) rock += (double(r.crust) * r.light + r.cover) * area_of(cell_of(int64_t(b), k)) / 1e18;  // thousand million km3
      double land = 0, all = 0, cont = 0, fast = 0, high = -1e9; for (size_t i = 0; i < top.size(); i++) { double a = fine.area[i], h = height(dry[i]); V3 v = cross(plates[size_t(top[i])].speed, fine.d[i]) * radius; all += a; land += a * (h > 0); cont += a * (light[i] > 0.5); fast += a * dot(v, v); high = std::max(high, h); }
      printf("%5.0f s  %6.0f Myr  %2zu plates  %4.1f cm/yr  continent %4.1f%%  land %4.1f%%  highest %5.0f m  rock %4.1f: arcs +%.1f, shells +%.1f, sunk %.1f, dived %.1f, as mud %.1f, worn %.1f\n", omp_get_wtime() - start, now / 1e6, plates.size(), 100 * std::sqrt(fast / all), 100 * cont / all, 100 * land / all, high, rock, sum.arcs / 1e18, sum.shells / 1e18, sum.sunk / 1e18, sum.dived / 1e18, sum.mud / 1e18, sum.worn / 1e18); fflush(stdout);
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
