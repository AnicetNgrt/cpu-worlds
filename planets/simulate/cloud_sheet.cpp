// One simulated tile of low cloud (heaps.cpp) boiled down for the planet seen from far (cloud_sheet.hpp).
// cloud_sheet <kind> <folder> <minute> <eddies.i16> <out>
#include "cloud_sheet.hpp"
#include "heaps.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc != 6) return fprintf(stderr, "cloud_sheet <kind> <folder> <minute> <eddies.i16> <out>\n"), 2;
  const double height = 40 * M_PI / 180, flat[3] = {std::cos(height), 0, std::sin(height)}; const int minute = atoi(argv[3]); const Source a = read_tile(kind_of(argv[1]).sky, argv[2], minute); const Tables t(a, Eddies::read(argv[4]), minute * 60, flat);
  Sheet s; s.width = double(a.n) * a.wide; s.floor = a.floor; s.drift = std::atan2(a.wind[1], a.wind[0]); s.shapes = shapes(a, t);
  for (const auto& wides : t.wides) {
    const Field& w = wides[size_t(std::lround(std::log2(960 / a.wide))) - 1]; const size_t n = size_t(w.n * w.n); s.step = w.step; Mean m; m.thick = m.seen = m.light = std::vector<double>(size_t(w.m)); double pass = 0, back = 0;
    for (size_t q = 0; q < n; q++) { double over = 0; for (size_t k = size_t(w.m); k--;) { const double b = w.thick[k * n + q] * w.step, e = std::exp(-over) / double(n); m.thick[k] += b / double(n); m.seen[k] += b * e; m.light[k] += b * e * std::exp(-w.sun[k * n + q] / 8); over += b; } m.all += over / double(n); pass += std::exp(-over) / double(n); back += over / (over + 8) / double(n); }
    for (double& e : m.thick) e *= -std::log(pass) / std::max(m.all, 1e-9);
    m.bright = 8 * back / (1 - back); s.means.push_back(std::move(m));
  }
  s.write(argv[5]); printf("%s: %.1f km wide, floor at %.0f m, optical thickness %.1f under a full sky\n", argv[1], s.width / 1e3, s.floor, s.means.back().all);
}
