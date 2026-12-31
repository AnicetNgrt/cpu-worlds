// What of the rain runs off, m a year: runoff; thirst, what a lake loses beyond its rain; storm, short floods from hills. See run_piece.hpp
#include "run_piece.hpp"
using namespace cw;
void runoff(Piece& p, const Facts&) {
  const Floats &rain = p.in("rain"), &dry = p.in("evaporation"); auto &off = p.out("runoff"), &thirst = p.out("thirst"), &storm = p.out("storm");
#pragma omp parallel for schedule(static)
  for (size_t k = 0; k < off.size(); k++) { const double r = std::max(1.f, rain[k]), e = std::max(1.f, dry[k]), d = e / r, t = std::clamp((0.65 - 1 / d) / 0.45, 0.0, 1.0);  // Budyko's curve, as in the game's yearly-rain.hpp
    off[k] = float(std::max(1e-3, r * (1 - std::sqrt(d * std::tanh(1 / d) * (1 - std::exp(-d)))) / 1000)), thirst[k] = float((e - r) / 1000), storm[k] = float(r / 1000 * (0.22 + 0.9 * t * t * (3 - 2 * t))); }
}
int main(int argc, char** argv) { return run_piece(argc, argv, runoff); }
