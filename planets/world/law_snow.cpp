// The snow that lies on a piece in late winter of the north, the season that the game shows from afar. The rule is that of the tiles, ../refine/snow.hpp. See run_piece.hpp
#include "../refine/snow.hpp"
#include "run_piece.hpp"
using namespace cw;
void lay_snow(Piece& p, const Facts& f) {
  const size_t cells = size_t(p.cells); const int side = int(p.side); snow::sun() = snow::Sun(f.sunlight, f.tilt * M_PI / 180); snow::days() = float(f.year), snow::date() = 0.125f;  // the season of the game's land colours, late winter in the north
  Floats latitude(cells), drift(cells, 1); std::vector<snow::Frame> frame(cells); const float normal = float(M_PI / 2 / double(p.grid.n) * p.grid.radius);
#pragma omp parallel for schedule(static)
  for (size_t i = 0; i < cells; i++) {
    const int64_t c = int64_t(i), x = c % side, y = c / side, a = std::max<int64_t>(x - 1, 0), b = std::min<int64_t>(x + 1, side - 1), l = std::max<int64_t>(y - 1, 0), u = std::min<int64_t>(y + 1, side - 1);
    const V3 d = p.middle(c), e = Grid::east(d), n = Grid::north(d), along = (p.middle(y * side + b) - p.middle(y * side + a)) * (p.grid.radius / double(b - a)), up = (p.middle(u * side + x) - p.middle(l * side + x)) * (p.grid.radius / double(u - l));
    frame[i] = {float(dot(along, e)), float(dot(along, n)), float(dot(up, e)), float(dot(up, n))}; if (!(frame[i].xe * frame[i].yn - frame[i].xn * frame[i].ye > 0.2f * normal * normal)) frame[i] = {normal, 0, 0, normal};  // round a corner of the cube there are no such cells
    latitude[i] = float(Grid::latitude(d));
  }
  const snow::Window in{side, side, float(f.gravity), p.in("ground").data(), p.in("warmth").data(), p.in("warmth_swing").data(), p.in("rain").data(), p.in("wind_e").data(), p.in("wind_n").data(), p.in("wind_turn").data(), latitude.data(), frame.data()};
  Floats depth, density, age; snow::settle(in, drift); snow::melt(in, drift, depth, density, age);
  const Floats &water = p.in("water", 0), &ice = p.in("ice", 0); for (size_t i = 0; i < cells; i++) if (water[i] > 0.5f && ice[i] <= 0) depth[i] = density[i] = age[i] = 0;
  p.out("snow") = std::move(depth), p.out("snow_density") = std::move(density), p.out("snow_age") = std::move(age);
}
int main(int argc, char** argv) { return run_piece(argc, argv, lay_snow); }
