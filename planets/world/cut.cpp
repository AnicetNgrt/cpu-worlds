// Cuts the land of a globe into pieces for its rivers: cut <data> <planet> <coarse level> <fine level> <list> <ground>
// A piece is a set of whole catchments of the coarse level that fits a window of 4096 x 4096 fine cells. A catchment that is too large, or that lies round a corner of the cube, is cut at a river cell:
// its upper part is a piece of its own, runs first, and hands its water to the lower one. Reads drains_to and the ground that these rivers left, a field by the name <ground>. Writes the field `piece` (0: open sea) and the list: number face x y bits [numbers before it].
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <set>
#include "piece.hpp"
using namespace cw;
constexpr int BITS = 12, STEP = 32, SHORE = 3, EDGE = 48;  // cells of a window: 2^BITS; its corner is a multiple of STEP fine cells; coarse cells of sea beyond the shore that a piece keeps; fine cells of its neighbours' land that a piece also works out, so that both cut the same slopes at their edge
struct Box { int16_t x0 = 1, y0 = 0, x1 = 0, y1 = 0; bool none() const { return x0 > x1; } };  // coarse cells as one face counts them, also over its edges. none: cannot be laid on that face
static Box both(Box a, Box b) { return a.none() || b.none() ? Box{} : Box{std::min(a.x0, b.x0), std::min(a.y0, b.y0), std::max(a.x1, b.x1), std::max(a.y1, b.y1)}; }
class Unfold {  // the place of a cell as another face counts it
 public:
  explicit Unfold(int64_t n) : n(n) {
    for (int f = 0; f < 6; f++) for (int s = 0; s < 4; s++) {
      const auto at = [&](int64_t out, int64_t along) { return wrap(n, s == 0 ? Cell{f, -1 - out, along} : s == 1 ? Cell{f, n + out, along} : s == 2 ? Cell{f, along, -1 - out} : Cell{f, along, n + out}); };
      const Cell o = at(0, 0), a = at(0, 1), q = at(1, 0); side[f][o.face] = {s, o, a.x - o.x, a.y - o.y, q.x - o.x, q.y - o.y};
    }
  }
  bool operator()(int face, Cell c, int64_t& x, int64_t& y) const {
    if (c.face == face) return x = c.x, y = c.y, true;
    const Side& t = side[face][c.face]; if (t.s < 0) return false;
    const int64_t dx = c.x - t.o.x, dy = c.y - t.o.y, along = dx * t.ax + dy * t.ay, out = dx * t.qx + dy * t.qy;
    x = t.s == 0 ? -1 - out : t.s == 1 ? n + out : along, y = t.s == 2 ? -1 - out : t.s == 3 ? n + out : along; return true;
  }
 private:
  struct Side { int s = -1; Cell o{}; int64_t ax = 0, ay = 0, qx = 0, qy = 0; }; int64_t n; Side side[6][6];
};
int main(int argc, char** argv) try {
  if (argc != 7) return fprintf(stderr, "usage: cut <data> <planet> <coarse level> <fine level> <list> <ground>\n"), 2;
  const auto begun = std::chrono::steady_clock::now(); int planet = 0; while (planet < PLANETS && std::string(argv[2]) != NAME[planet]) planet++; if (planet == PLANETS) throw std::runtime_error("no such planet");
  const int fine = atoi(argv[4]), down = fine - atoi(argv[3]); if (down < 1 || down > 6) throw std::runtime_error("the fine level must be 1 to 6 finer");
  World w(argv[1], Planet(planet), atoi(argv[3])); const Grid& g = w.grid; if (!w.has("drains_to") || !w.has(argv[6])) throw std::runtime_error("no drains_to or ground at the coarse level");
  const auto way = w.field("drains_to"), ground = w.field(argv[6]); auto piece = w.field("cutting"); const Unfold unfold(g.n); const int64_t step = std::max(1, STEP >> down), window = (int64_t(1) << BITS) >> down, margin = std::max<int64_t>(SHORE, (EDGE >> down) + 1), widest = window - 2 * margin - step;
  std::vector<int32_t> number(size_t(g.cells), -1); std::vector<int64_t> cell; for (int64_t i = 0; i < g.cells; i++) if (ground[size_t(i)] > 0) number[size_t(i)] = int32_t(cell.size()), cell.push_back(i);
  const size_t land = cell.size(); std::vector<int32_t> to(land, -1), left(land);  // the land cell it drains to; -1: the sea, or a hollow without a way out
  for (size_t k = 0; k < land; k++) { const int d = int(way[size_t(cell[k])]); if (d >= 0 && d < 8) to[k] = number[size_t(g.neighbour(cell[k], d))]; if (to[k] >= 0) left[size_t(to[k])]++; }
  std::vector<int32_t> first(land + 1), donors; for (size_t k = 0; k < land; k++) first[k + 1] = first[k] + left[k]; donors.resize(size_t(first[land])); { auto at = first; for (size_t k = 0; k < land; k++) if (to[k] >= 0) donors[size_t(at[size_t(to[k])]++)] = int32_t(k); }
  std::vector<int32_t> order; order.reserve(land); for (size_t k = 0; k < land; k++) if (!left[k]) order.push_back(int32_t(k));
  for (size_t p = 0; p < order.size(); p++) if (const int32_t r = to[size_t(order[p])]; r >= 0 && !--left[size_t(r)]) order.push_back(r);
  if (order.size() != land) throw std::runtime_error("the rivers run in circles: " + std::to_string(land - order.size()) + " cells");
  // From the springs down: the box of all land above a cell, on each face. Where no face can hold it, the largest arm is cut off.
  std::vector<std::array<Box, 6>> box(land); std::vector<double> area(land); std::vector<uint8_t> root(land); size_t cuts = 0;
  const auto fits = [&](const std::array<Box, 6>& b) { return std::any_of(b.begin(), b.end(), [&](Box q) { return !q.none() && q.x1 - q.x0 < widest && q.y1 - q.y0 < widest; }); };
  for (const int32_t i : order) { const size_t k = size_t(i); const Cell c = g.cell(cell[k]); std::array<Box, 6> own; for (int f = 0; f < 6; f++) { int64_t x, y; if (unfold(f, c, x, y) && x >= -g.n / 2 && y >= -g.n / 2 && x < g.n * 3 / 2 && y < g.n * 3 / 2) own[size_t(f)] = {int16_t(x), int16_t(y), int16_t(x), int16_t(y)}; }
    std::vector<int32_t> arms(donors.begin() + first[k], donors.begin() + first[k + 1]); std::ranges::sort(arms, [&](int32_t a, int32_t b) { return area[size_t(a)] != area[size_t(b)] ? area[size_t(a)] < area[size_t(b)] : a < b; });
    while (true) { auto all = own; double sum = g.area(cell[k]);
      for (const int32_t a : arms) { const Cell d = g.cell(cell[size_t(a)]); sum += area[size_t(a)]; for (int f = 0; f < 6; f++) { int64_t x, y; const Box q = own[size_t(f)]; const bool next = !q.none() && unfold(f, d, x, y) && std::llabs(x - q.x0) <= 1 && std::llabs(y - q.y0) <= 1; all[size_t(f)] = next ? both(all[size_t(f)], box[size_t(a)][size_t(f)]) : Box{}; } }  // round a corner two neighbours are apart on one of the faces
      if (arms.empty() || fits(all)) { box[k] = all, area[k] = sum; break; }
      root[size_t(arms.back())] = 1, arms.pop_back(), cuts++; }
    if (to[k] < 0) root[k] = 1; }
  // Every part gets a window: the largest first, and whole catchments that lie in the same window join it.
  std::vector<int32_t> roots, owner(land, -1); for (size_t k = 0; k < land; k++) if (root[k]) roots.push_back(int32_t(k)); std::ranges::stable_sort(roots, [&](int32_t a, int32_t b) { return area[size_t(a)] > area[size_t(b)]; });
  std::vector<uint8_t> joined(land), feeds(land), fed(land); for (const int32_t r : roots) if (to[size_t(r)] >= 0) feeds[size_t(r)] = 1;
  std::vector<int32_t> top(land, -1); for (auto p = order.rbegin(); p != order.rend(); p++) { const size_t k = size_t(*p); top[k] = root[k] ? *p : top[size_t(to[k])]; } for (const int32_t r : roots) if (feeds[size_t(r)]) fed[size_t(top[size_t(to[size_t(r)])])] = 1;  // fed: a cut river runs into it
  struct Made { int face; int64_t x, y; double area; std::set<int> before; }; std::vector<Made> made;
  for (size_t a = 0; a < roots.size(); a++) { const size_t r = size_t(roots[a]); if (joined[r]) continue; int face = -1, small = 1 << 30; for (int f = 0; f < 6; f++) if (const Box b = box[r][size_t(f)]; !b.none()) if (const int size = std::max(b.x1 - b.x0, b.y1 - b.y0); size < small) small = size, face = f;
    if (face < 0 || small >= widest) throw std::runtime_error("a catchment fits no window");
    const Box b = box[r][size_t(face)]; const auto corner = [&](int low, int high) { const int64_t c = (low + high + 1) / 2 - window / 2; return (c >= 0 ? c : c - step + 1) / step * step; };
    Made m{face, corner(b.x0, b.x1), corner(b.y0, b.y1), 0, {}}; const int id = int(made.size());
    for (size_t q = a; q < roots.size(); q++) { const size_t s = size_t(roots[q]); if (joined[s] || (q != a && (feeds[s] || fed[s]))) continue; const Box c = box[s][size_t(face)]; if (c.none() || c.x0 < m.x + margin || c.y0 < m.y + margin || c.x1 >= m.x + window - margin || c.y1 >= m.y + window - margin) { if (q == a) throw std::runtime_error("a catchment lies outside its own window"); continue; } joined[s] = 1, owner[s] = id, m.area += area[s]; }
    made.push_back(m); }
  for (const int32_t r : roots) if (feeds[size_t(r)]) made[size_t(owner[size_t(top[size_t(to[size_t(r)])])])].before.insert(owner[size_t(r)]);
  // Upper pieces first, large ones first
  std::vector<int> depth(made.size(), -1); const auto deep = [&](auto& self, int i) -> int { int& d = depth[size_t(i)]; if (d == -2) throw std::runtime_error("two pieces wait for each other"); if (d >= 0) return d; d = -2; int most = 0; for (int b : made[size_t(i)].before) most = std::max(most, self(self, b) + 1); return depth[size_t(i)] = most; };
  std::vector<int> sorted(made.size()), id(made.size()); std::iota(sorted.begin(), sorted.end(), 0); for (int i : sorted) deep(deep, i); std::ranges::stable_sort(sorted, [&](int a, int b) { return depth[size_t(a)] != depth[size_t(b)] ? depth[size_t(a)] < depth[size_t(b)] : made[size_t(a)].area > made[size_t(b)].area; }); for (size_t i = 0; i < sorted.size(); i++) id[size_t(sorted[i])] = int(i) + 1;
#pragma omp parallel for
  for (int64_t i = 0; i < g.cells; i++) piece[size_t(i)] = number[size_t(i)] < 0 ? 0.f : float(id[size_t(owner[size_t(top[size_t(number[size_t(i)])])])]);
  // The shore moves: some sea belongs to the land beside it, and there to the largest river, so that no neighbour's new land closes its mouth
  std::vector<double> river(size_t(g.cells)); for (size_t k = 0; k < land; k++) river[size_t(cell[k])] = area[k];
  for (int ring = 0; ring < SHORE - 1; ring++) { std::vector<std::pair<int64_t, int64_t>> more; for (int64_t i = 0; i < g.cells; i++) if (piece[size_t(i)] == 0) { int64_t best = -1; for (int k = 0; k < 8; k++) if (const int64_t j = g.neighbour(i, k); piece[size_t(j)] > 0 && (best < 0 || river[size_t(j)] > river[size_t(best)] || (river[size_t(j)] == river[size_t(best)] && j < best))) best = j; if (best >= 0) more.push_back({i, best}); } for (auto [i, j] : more) piece[size_t(i)] = piece[size_t(j)], river[size_t(i)] = river[size_t(j)]; }
  FILE* f = fopen(argv[5], "w"); if (!f) throw std::runtime_error("cannot write the list"); double all = 0, most = 0;
  for (int i : sorted) { const Made& m = made[size_t(i)]; fprintf(f, "%d %d %lld %lld %d", id[size_t(i)], m.face, (long long)(m.x << down), (long long)(m.y << down), BITS); char mark = ' '; for (int b : m.before) fprintf(f, "%c%d", mark, id[size_t(b)]), mark = ','; fputc('\n', f); all += m.area, most = std::max(most, m.area); }
  if (fclose(f)) throw std::runtime_error("cannot write the list");
  const double full = double(int64_t(1) << 2 * BITS) * g.area(g.cells / 12) / double(int64_t(1) << 2 * down);
  return printf("%zu pieces of 4096 x 4096 cells at level %d for %.1f million km2 of land, largest %.2f, on average %.0f%% of a window; rivers cut at %zu places, at most %d pieces one after the other; %.0f s\n", made.size(), fine, all / 1e12, most / 1e12, 100 * all / full / double(made.size()), cuts, 1 + *std::ranges::max_element(depth), std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count()), 0;
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
