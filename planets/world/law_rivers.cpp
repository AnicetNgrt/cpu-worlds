// Rivers on a piece or a whole globe. See run_piece.hpp
#include "../simulate/rivers.hpp"
#include "run_piece.hpp"
using namespace cw;
// Rain runs down, cuts valleys, lays its load down in plains, lakes and the sea. Goes on from the finest coarser level that has rivers; without one it starts from the big shape of the land.
void run_rivers(Piece& p, const Facts& f) {
  const size_t all = size_t(p.cells); const double cell = 1.5707963 * p.grid.radius / double(p.grid.n); Fields v; const Floats &start = p.in("ground_start"), &open = p.in("free", 1);
  v["ground"] = start; for (const char* name : {"runoff", "thirst", "storm", "hardness"}) v[name] = p.in(name); v["buried"] = p.in("buried", 0); if (p.has("stack")) v["stack"] = p.in("stack");
  auto& keep = v["keep"]; keep.resize(all); for (size_t i = 0; i < all; i++) keep[i] = p.part[i] == NOTHING || p.part[i] == LOOK || open[i] <= 0; v["shift_e"].assign(all, 0), v["shift_n"].assign(all, 0);
  for (const char* name : {"inflow", "inflow_load", "inflow_area"}) if (p.has(name)) v[name] = p.in(name);
  if (const int from = p.level_of("shift_e", p.grid.level - 1); from >= 0) {
    const int up = p.grid.level - from; Piece wide(p.data, p.grid.planet, from, {p.corner.face, p.corner.x >> up, p.corner.y >> up}, p.bits - up);
    for (auto [to, name] : {std::pair{"start", "ground"}, {"start_loose", "loose"}, {"start_shift_e", "shift_e"}, {"start_shift_n", "shift_n"}}) v[to] = wide.in(name);
    const auto& z = v["start"]; for (size_t i = 0; i < all; i++) if (keep[i] > 0 && open[i] > 0) { const int64_t k = int64_t(i), row = k / p.side; v["ground"][i] = z[size_t((p.whole ? row / p.side * wide.side * wide.side : 0) + (row % p.side >> up) * wide.side + (k % p.side >> up))]; }  // another piece's land
  }
  ValleyRules rules; rules.gravity = f.gravity, rules.push = 1.25e-3, rules.years = 3e6, rules.widest = std::max(2 * cell, 7600.0), rules.smooth = rules.country = 120'000; cw::rivers(v, {p.bits, cell, &p.grid, p.corner, p.whole}, rules);
  auto& ground = v["ground"]; for (size_t i = 0; i < all; i++) ground[i] = start[i] + (ground[i] - start[i]) * open[i];
  auto &to = p.out("drains_to"); const auto& receiver = v["receiver"];  // on the face that owns the cell
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < p.cells; i++) { const int64_t r = std::bit_cast<uint32_t>(receiver[size_t(i)]); int k = 8; if (r != i && p.at(i) >= 0 && r < p.cells) for (k = 0; k < 8 && p.grid.neighbour(p.at(i), k) != p.at(r);) k++; to[size_t(i)] = float(k); }
  for (const char* name : {"ground", "water", "flow_e", "flow_n", "catchment", "wetness", "loose", "grain", "roundness", "sorting", "sediment", "discharge", "river_height", "shift_e", "shift_n"}) p.out(name) = std::move(v[name]);
}
int main(int argc, char** argv) { return run_piece(argc, argv, run_rivers); }
