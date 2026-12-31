// Rivers on a piece or a whole globe. See run_piece.hpp
#include "../simulate/rivers.hpp"
#include "run_piece.hpp"
#include <queue>
using namespace cw;
// Rain runs down, cuts valleys, lays its load down in plains, lakes and the sea. Goes on from the finest coarser level that has rivers; without one it starts from the big shape of the land.
constexpr int STRIP_WIDE = 48;  // cells
constexpr float SHELF = 150;          // m, sea bed that rivers crossed when the sea stood 100 m lower
constexpr float FROZEN_THIRST = 0.1;  // m/year that dry wind takes from ice
void run_rivers(Piece& p, const Facts& f) {
  const size_t all = size_t(p.cells); const double cell = 1.5707963 * p.grid.radius / double(p.grid.n); Fields v; const Floats &start = p.in("ground_start"), &open = p.in("free", 1);
  v["ground"] = start; for (const char* name : {"runoff", "thirst", "storm", "hardness"}) v[name] = p.in(name);
  if (p.has("frozen_days")) { const Floats& frozen = p.in("frozen_days"); for (size_t i = 0; i < all; i++) { const float runs = std::clamp((float(f.year) - frozen[i]) / 30, 0.f, 1.f); v["runoff"][i] *= runs, v["storm"][i] *= runs, v["thirst"][i] = runs * v["thirst"][i] + (1 - runs) * FROZEN_THIRST; } }  // where nothing ever melts no water runs and no lake fills: that land is the ice's
  v["free"] = open, v["buried"] = p.in("buried", 0); if (p.has("stack")) v["stack"] = p.in("stack");
  auto &keep = v["keep"], &other = v["other"]; keep.resize(all), other.resize(all); v["shift_e"].assign(all, 0), v["shift_n"].assign(all, 0);
  // The ground beyond a watershed holds up the crest from the other side. So the piece also works out a strip of its neighbours' land, by the same law from the same start, and drops it at the end
  std::vector<int64_t> rim; std::vector<uint8_t> near(all); for (int64_t i = 0; i < p.cells; i++) if (p.part[size_t(i)] == MINE) near[size_t(i)] = 1, rim.push_back(i);
  for (int ring = 0; ring < STRIP_WIDE; ring++) { std::vector<int64_t> next; int64_t to[8]; for (const int64_t i : rim) { p.near(i, to); for (const int64_t j : to) if (j >= 0 && !near[size_t(j)]) near[size_t(j)] = 1, next.push_back(j); } rim.swap(next); }
  for (size_t i = 0; i < all; i++) { const int64_t x = int64_t(i) % p.side, y = int64_t(i) / p.side; keep[i] = open[i] <= 0; other[i] = !near[i] || (!p.whole && (x == 0 || y == 0 || x == p.side - 1 || y == p.side - 1)); }
  if (p.has("old_way")) {  // courses that rivers keep because places live from them
    const Floats& way = p.in("old_way"); auto& to = v["old_to"]; to.resize(all); v["old_bed"] = p.in("old_bed"); for (float& z : v["old_bed"]) if (z == 0) z = 1e5f; int64_t near[8];
    for (size_t i = 0; i < all; i++) { int64_t next = int64_t(i); if (way[i] > 0 && p.at(next) >= 0) { const int64_t there = p.grid.neighbour(p.at(next), int(way[i]) - 1); p.near(next, near); for (const int64_t d : near) if (d >= 0 && p.at(d) == there) next = d; } to[i] = std::bit_cast<float>(uint32_t(next)); }
  }
  Window window{p.bits, cell, &p.grid, p.corner, p.whole};
  if (std::ranges::count(p.part, LOOK) > 0) { v["piece"] = p.in("piece"); const Floats& before = p.in("before", 0); for (size_t i = 0; i < all; i++) if (const float who = v["piece"][i]; p.part[i] == MINE) window.piece = who; else if (before[i] < 0 && std::ranges::count(window.below, who) == 0) window.below.push_back(who); }
  for (const char* name : {"inflow", "inflow_load", "inflow_area", "done"}) if (p.has(name)) v[name] = p.in(name);
  if (const int from = p.level_of("shift_e", p.grid.level - 1); from >= 0) {
    const int up = p.grid.level - from; Piece wide(p.data, p.grid.planet, from, {p.corner.face, p.corner.x >> up, p.corner.y >> up}, p.bits - up);
    for (auto [to, name] : {std::pair{"start", "ground"}, {"start_loose", "loose"}, {"start_shift_e", "shift_e"}, {"start_shift_n", "shift_n"}}) v[to] = wide.in(name);
    const auto over = [&](size_t i) { const int64_t k = int64_t(i), row = k / p.side; return size_t((p.whole ? row / p.side * wide.side * wide.side : 0) + (row % p.side >> up) * wide.side + (k % p.side >> up)); };
    const Floats& bed = wide.has("river_height") ? wide.in("river_height") : v["start"]; for (size_t i = 0; i < all; i++) if (other[i] > 0 && open[i] > 0) v["ground"][i] = bed[over(i)];  // another piece's land; its rivers keep their beds
    if (wide.has("river_height") && wide.has("catchment")) { const Floats& area = wide.in("catchment"); auto& land = v["start"]; for (size_t i = 0; i < land.size(); i++) if (land[i] > 0 && bed[i] > 0) land[i] += (bed[i] - land[i]) * float(river::stream(std::exp2(double(area[i])), std::sqrt(wide.area(int64_t(i))))); }  // a wide cell holds the mean of a gorge and its rim: here the river goes on from its bed
    if (!p.whole) {
      const Floats &way = wide.in("drains_to"); v["start_flow"] = wide.in("discharge"); auto &to = v["start_to"], &whose = v["start_piece"]; to.assign(size_t(wide.cells), -1), whose.assign(size_t(wide.cells), 0); int64_t near[8];
      for (int64_t c = 0; c < wide.cells; c++) { const size_t k = size_t(c); if (!v["piece"].empty()) whose[k] = v["piece"][size_t((c / wide.side << up) * p.side + (c % wide.side << up))]; if (wide.at(c) < 0 || way[k] >= 8) continue; const int64_t next = wide.grid.neighbour(wide.at(c), int(way[k])); wide.near(c, near); for (const int64_t d : near) if (d >= 0 && wide.at(d) == next) to[k] = float(d); }
      // The sea bed was land when the sea stood lower: it belongs to the piece of the river that reaches it first, and strong rivers go far
      if (!v["piece"].empty()) {
        struct Reach { float late, who, slow; int64_t at; bool operator<(const Reach& o) const { return std::tie(late, who, at) > std::tie(o.late, o.who, o.at); } }; std::priority_queue<Reach> reach; std::vector<float> strongest(whose.size()); std::vector<uint8_t> taken(whose.size()); const Floats &high = v["start"], &flow = v["start_flow"];
        for (size_t c = 0; c < to.size(); c++) if (to[c] >= 0 && high[c] > 0 && flow[c] >= 1) if (const size_t d = size_t(to[c]); high[d] <= 0 && (flow[c] > strongest[d] || (flow[c] == strongest[d] && whose[c] < whose[d]))) strongest[d] = flow[c], whose[d] = whose[c];
        for (size_t d = 0; d < to.size(); d++) if (strongest[d] > 0) reach.push({0, whose[d], 1 / std::sqrt(strongest[d]), int64_t(d)});
        while (!reach.empty()) {
          const Reach r = reach.top(); reach.pop(); if (taken[size_t(r.at)]) continue; taken[size_t(r.at)] = 1, whose[size_t(r.at)] = r.who; wide.near(r.at, near);
          for (int k = 0; k < 8; k++) if (const int64_t d = near[k]; d >= 0 && !taken[size_t(d)] && high[size_t(d)] <= 0 && high[size_t(d)] > -SHELF) reach.push({r.late + (k & 1 ? 1.41f : 1.f) * r.slow, r.who, r.slow, d});
        }
      }
    }
    if (!p.whole && wide.has("discharge") && wide.has("drains_to") && wide.has("catchment") && wide.has("sediment")) {  // and where they run into the strip they bring all their water, or the valleys there would hang too high
      const Floats &flow = wide.in("discharge"), &way = wide.in("drains_to"), &land = wide.in("catchment"), &mud = wide.in("sediment"); auto &water = v["passing"], &load = v["passing_load"], &area = v["passing_area"]; water.assign(all, 0), load.assign(all, 0), area.assign(all, 0); int64_t near[8];
      const auto inside = [&](int64_t c) { return size_t(((c / wide.side << up) + (int64_t(1) << up) / 2) * p.side + (c % wide.side << up) + (int64_t(1) << up) / 2); };
      for (int64_t c = 0; c < wide.cells; c++) { const size_t k = size_t(c), here = inside(c); if (wide.at(c) < 0 || way[k] >= 8 || flow[k] < 1 || other[here] <= 0 || v["start"][k] <= 0) continue; const int64_t to = wide.grid.neighbour(wide.at(c), int(way[k])); wide.near(c, near);
        for (const int64_t d : near) if (d >= 0 && wide.at(d) == to) if (const size_t there = inside(d); other[there] <= 0 && p.part[there] != MINE) { const double q = double(flow[k]) * river::YEAR; water[there] = float(q), area[there] = std::exp2(land[k]), load[there] = float(std::exp2(double(mud[k])) * q / (river::STONE * 1000)); } }
    }
  }
  ValleyRules rules; rules.gravity = f.gravity, rules.push = 1.25e-3, rules.years = 3e6, rules.widest = std::max(2 * cell, 7600.0), rules.smooth = rules.country = 120'000;
  if (p.has("stack") && p.has("rock")) {  // the crust gives the shape of the land and its pile of beds; granite and the like are as hard at any depth
    auto& solid = v["solid"]; solid.resize(all); const Floats& rock = p.in("rock"); for (size_t i = 0; i < all; i++) solid[i] = rock[i] == 1 || rock[i] == 11;
    rules.smooth = 0, rules.country = 20'000, rules.beds = {{-1e9, 0.85}, {-4600, 0.4}, {-2000, 0.45}, {-1500, 0.3}, {0, 1.0}, {420, 0.06}, {1120, 0.7}, {1770, 0.06}, {2030, 0.5}, {2410, 0.06}, {2560, 0.7}, {2770, 0.06}, {3110, 0.5}, {3370, 0.06}, {3560, 0.5}, {4080, 0.4}};
  }
  cw::rivers(v, window, rules);
  auto& mine = p.out("piece"); if (p.whole || v["piece"].empty()) std::ranges::fill(mine, 0.f); else { mine = v["piece"]; for (size_t i = 0; i < all; i++) if (p.part[i] != NOTHING) p.part[i] = mine[i] == window.piece ? MINE : other[i] > 0 ? LOOK : STRIP; p.strips = true; }  // the border has moved with the land
  auto &to = p.out("drains_to"); const auto& receiver = v["receiver"];  // on the face that owns the cell
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < p.cells; i++) { const int64_t r = std::bit_cast<uint32_t>(receiver[size_t(i)]); int k = 8; if (r != i && p.at(i) >= 0 && r < p.cells) for (k = 0; k < 8 && p.grid.neighbour(p.at(i), k) != p.at(r);) k++; to[size_t(i)] = float(k); }
  for (const char* name : {"ground", "water", "flow_e", "flow_n", "catchment", "wetness", "loose", "grain", "roundness", "sorting", "sediment", "discharge", "river_height", "shift_e", "shift_n", "sulphur"}) p.out(name) = std::move(v[name]);
}
int main(int argc, char** argv) { return run_piece(argc, argv, run_rivers); }
