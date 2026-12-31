// The climate of a coarser level on finer ground. See run_piece.hpp
// A regional climate knows the air over cells of 2 km. Below that only the height of the ground changes it: a valley is warmer and drier than its rims. So each field is read smoothly from the coarser level, and corrected by how it changes with height
// among the 25 cells round it (Daly et al. 1994, PRISM). Where the land is too flat to tell, warmth falls by 6.5 K a km (the standard air) and the rest stays. Every cell stands alone, so pieces fit together.
#include "run_piece.hpp"
using namespace cw;
void fine_climate(Piece& p, const Facts& f) {
  constexpr double FLAT = 100; const Floats& ground = p.in("ground");  // m, heights that differ less than this say nothing
  const int from = p.level_of("climate_ground", p.grid.level - 1), up = p.grid.level - from; Piece wide(p.data, p.grid.planet, from, {p.corner.face, p.corner.x >> up, p.corner.y >> up}, p.bits - up); const Floats& before = wide.in("climate_ground"); const Floats known = p.read("climate_ground", from);  // the ground that the climate knew
  const auto lay = [&](const Floats& v) { wide.out("climate_step") = v, wide.keep(); return p.read("climate_step", from); };
  for (const char* name : {"warmth", "warmth_swing", "rain", "sunlight", "wind_e", "wind_n", "wind_turn", "frozen_days", "evaporation", "runs_off"}) {
    if (!wide.has(name)) continue;
    const Floats& v = wide.in(name); const double usual = std::string(name) == "warmth" ? -0.0065 * f.gravity / 9.81 : 0; Floats slope(v.size()), low(v.size()), high(v.size()); const int n = int(wide.side);
#pragma omp parallel for schedule(static)
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { double h = 0, z = 0, hh = 0, hz = 0, many = 0, least = 1e30, most = -1e30, lowest = 1e30, highest = 0;
      for (int b = std::max(0, y - 2); b <= std::min(n - 1, y + 2); b++) for (int a = std::max(0, x - 2); a <= std::min(n - 1, x + 2); a++) { const size_t k = size_t(b * n + a); const double g = std::max(0.f, before[k]), q = v[k]; lowest = std::min(lowest, g), highest = std::max(highest, g), many++, h += g, z += q, hh += g * g, hz += g * q, least = std::min(least, q), most = std::max(most, q); }
      const size_t i = size_t(y * n + x); const double tells = std::clamp((highest - lowest - FLAT) / FLAT, 0.0, 1.0); slope[i] = float(usual + tells * ((hz / many - h * z / many / many) / std::max(1.0, hh / many - h * h / many / many) - usual)), low[i] = float(least), high[i] = float(most); }
    const Floats smooth = p.read(name, from), rise = lay(slope), least = lay(low), most = lay(high); Floats& to = p.out(name);
#pragma omp parallel for schedule(static)
    for (size_t i = 0; i < to.size(); i++) { const double more = double(rise[i]) * (double(std::max(0.f, ground[i])) - std::max(0.f, known[i])), room = usual ? 1e9 : double(most[i]) - least[i], now = smooth[i] + std::clamp(more, -room, room); to[i] = float(least[i] >= 0 ? std::max(0.0, now) : now); }
  }
}
int main(int argc, char** argv) { return run_piece(argc, argv, fine_climate); }
