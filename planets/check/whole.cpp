// Is a globe whole? whole <data> <planet> <level>   One line of JSON. Needs a World that has rivers.
// rivers_lost: rivers of 1 m3/s or more that end on dry land although their water does not sink or dry up there, or whose next cell carries less than nine tenths of them and is no lake: how many, their m3/s, the worst place (face, x, y).
// river_mouths: rivers of 1 m3/s or more that reach the sea, and those that end in a lake or a dry basin.
// step_at_face, step_inside: height from cell to cell in m, across the edges of the cube and beside them: half of all, 95 and 99.9 of 100. The same size means that nobody sees the edge.
#include <cstdio>
#include "../world/piece.hpp"
using namespace cw;
int main(int argc, char** argv) try {
  if (argc != 4) return fprintf(stderr, "usage: whole <data> <planet> <level>\n"), 2;
  int planet = 0; while (planet < PLANETS && std::string(argv[2]) != NAME[planet]) planet++; if (planet == PLANETS) throw std::runtime_error("no such planet");
  World w(argv[1], Planet(planet), atoi(argv[3])); const Grid& g = w.grid; for (const char* f : {"ground", "discharge", "drains_to", "water", "thirst"}) if (!w.has(f)) throw std::runtime_error(std::string("there is no ") + f);
  const auto ground = w.field("ground"), flow = w.field("discharge"), way = w.field("drains_to"), water = w.field("water"), thirst = w.field("thirst");
  int64_t lost = 0, sea = 0, ends = 0; double gone = 0, to_sea = 0, to_ends = 0; std::pair<float, int64_t> worst{0, 0};
#pragma omp parallel
  { std::pair<float, int64_t> mine{0, 0};
#pragma omp for schedule(static) reduction(+ : lost, sea, ends, gone, to_sea, to_ends)
    for (int64_t i = 0; i < g.cells; i++) { const float q = flow[size_t(i)]; if (q < 1 || ground[size_t(i)] <= 0) continue; const int k = int(way[size_t(i)]); const int64_t to = k < 8 ? g.neighbour(i, k) : -1;
      if (to >= 0 && ground[size_t(to)] <= 0) { sea++, to_sea += q; continue; }
      const bool lake = water[size_t(i)] > 0.01f || (to >= 0 && water[size_t(to)] > 0.01f); if (to < 0 && (lake || thirst[size_t(i)] > 0)) { ends++, to_ends += q; continue; }
      if (to >= 0 && (lake || flow[size_t(to)] >= 0.9f * q)) continue;
      lost++, gone += q, mine = std::max(mine, {q, i}); }
#pragma omp critical
    worst = std::max(worst, mine); }
  std::vector<float> edge, inside; const int64_t n = g.n;
  for (int f = 0; f < 6; f++) for (int s = 0; s < 4; s++) for (int64_t a = 0; a < n; a++) { const auto at = [&](int64_t in) { const Cell c = wrap(n, s == 0 ? Cell{f, in, a} : s == 1 ? Cell{f, n - 1 - in, a} : s == 2 ? Cell{f, a, in} : Cell{f, a, n - 1 - in}); return ground[size_t(g.index(c))]; };
      if (std::min({at(-3), at(-2), at(-1), at(0), at(1), at(2)}) > 0) edge.push_back(std::fabs(at(0) - at(-1))), inside.push_back((std::fabs(at(1) - at(2)) + std::fabs(at(-2) - at(-3))) / 2); }
  const auto show = [](std::vector<float>& v) { std::ranges::sort(v); std::string r = "["; for (double p : {.5, .95, .999}) { char t[32]; snprintf(t, sizeof t, "%s%.1f", r.size() > 1 ? ", " : "", v.empty() ? 0.0 : double(v[size_t(p * double(v.size() - 1))])); r += t; } return r + "]"; };
  const Cell c = g.cell(worst.second); printf("{\"rivers_lost\": %lld, \"lost_m3s\": %.0f, \"worst\": [%.0f, %d, %lld, %lld], \"river_mouths\": [%lld, %lld], \"to_sea_m3s\": %.0f, \"to_ends_m3s\": %.0f, \"step_at_face\": %s, \"step_inside\": %s}\n", (long long)lost, gone, double(worst.first), c.face, (long long)c.x, (long long)c.y, (long long)sea, (long long)ends, to_sea, to_ends, show(edge).c_str(), show(inside).c_str());
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
