// Rock that rots where it stands: under warm, wet and gentle land it is soft for many metres, on steep or cold or dry land hardly at all. See run_piece.hpp
// Water and warmth work downward from the surface, ever slower the deeper they get; rivers and slopes take the top away. Where both are as fast the depth stays: DEEP * log(1 + rot / loss).
// rot: chemical wear rises with the water that runs through (West 2005) and with warmth, 60 kJ/mol for granite (White and Blum 1995). loss: from the height differences within 10 km (Montgomery and Brandon 2002).
#include "run_piece.hpp"
using namespace cw;
constexpr double ROT = 5e-5, DEEP = 15;                  // m/year at 25 C under 1 m of runoff, bare rock; m over which it slows by e
constexpr double LEAST = 1e-5, RISE = 2.5e-7, MOST = 1500;  // m/year lost from flat land; for each m of height within REACH; m that slides cannot stand above
constexpr double REACH = 10'000;                         // m
void decay(Piece& p, const Facts&) {
  const Floats &ground = p.in("ground"), &warmth = p.in("warmth"), &runoff = p.in("runoff"), &hard = p.in("hardness"), &water = p.in("water"); auto &loose = p.out("loose"), &grain = p.out("grain");
  const double cell = 1.5707963 * p.grid.radius / double(p.grid.n); const int rings = std::max(1, int(std::lround(REACH / 2 / cell))); const double part = std::min(1.0, std::pow(REACH / ((2 * rings + 1) * cell), 0.7));  // height differences grow slower than the width they are taken over
  Floats low(ground.size()), high(ground.size()); for (size_t i = 0; i < ground.size(); i++) low[i] = high[i] = std::max(0.f, ground[i]);  // the sea is as good as flat
  for (int k = 0; k < rings; k++) {
    const Floats under = low, over = high;
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < p.cells; i++) { int64_t to[8]; p.near(i, to); for (const int64_t j : to) if (j >= 0) low[size_t(i)] = std::min(low[size_t(i)], under[size_t(j)]), high[size_t(i)] = std::max(high[size_t(i)], over[size_t(j)]); }
  }
#pragma omp parallel for schedule(static)
  for (size_t i = 0; i < loose.size(); i++) {
    if (water[i] > 0.5f) continue;
    const double rises = std::min(0.95 * MOST, (high[i] - low[i]) * part), loss = LEAST + RISE * rises / (1 - rises * rises / (MOST * MOST));
    const double rot = ROT * std::pow(std::max(0.f, runoff[i]), 0.65) * std::exp(-7217 * (1 / std::max(200.f, warmth[i]) - 1 / 298.15)) * 2 * (1 - std::clamp(hard[i], 0.f, 1.f));  // quartzite hardly rots, shale fast
    const double deep = DEEP * std::log(1 + rot / loss); if (deep <= loose[i]) continue;
    grain[i] += float((-4 - 3 * rot / (rot + 1e-5) - grain[i]) * (1 - loose[i] / deep)), loose[i] = float(deep);  // log2 mm: loam where it is cool, clay where it is warm and wet
  }
}
int main(int argc, char** argv) { return run_piece(argc, argv, decay); }
