// What ice and wind changed on wider cells after the rivers, laid smoothly on this land. See run_piece.hpp
// <field>_later: the coarser level's field after its last law, beside <field>, that after its rivers.
#include "run_piece.hpp"
using namespace cw;
void later(Piece& p, const Facts&) {
  for (const std::string name : {"ground", "loose", "grain", "sorting", "roundness"}) {
    const int from = p.level_of(name + "_later", p.grid.level - 1); if (from < 0) continue;
    const Floats before = p.read(name, from), after = p.read(name + "_later", from); Floats& now = p.out(name); const bool share = name == "sorting" || name == "roundness", depth = name == "loose";
#pragma omp parallel for schedule(static)
    for (size_t i = 0; i < now.size(); i++) { now[i] += after[i] - before[i]; if (share || depth) now[i] = std::clamp(now[i], 0.f, share ? 1.f : 1e9f); }
  }
}
int main(int argc, char** argv) { return run_piece(argc, argv, later); }
