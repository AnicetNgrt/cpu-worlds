// Which dunes stand where on the live Pelagos: live_dunes <data> <level> <beds> <out.dunes> <out.rain>
// The winds of twelve months, wind_e_1 ... wind_n_12 and the mean square of their speed wind_square_1 ..., say how much sand moves and where to, the yearly rain file of maps.cpp (PERI_RAIN) how much lies there. Sand that is wet, frozen or under plants stays still: it is taken out of that file.
// One wind, two or many, little sand or much: each has its own bed, grown by simulate/dune_kinds.cpp. Written: the file PERI_DUNES, see game/scene/render/dune-file.hpp.
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "core.h"
#include "dune-file.hpp"
#include "yearly-rain.hpp"
#include "../simulate/wind.hpp"
#include "frame.hpp"
using namespace cw; namespace game = peri::dunes; namespace depot = peri::dunes::depot;
int main(int argc, char** argv) {
  if (argc < 6) return 2;
  World w(argv[1], PELAGOS, atoi(argv[2])); const Grid& g = w.grid; const std::string beds = argv[3];
  std::vector<std::span<float>> we, wn, square; for (int m = 1; m <= 12; m++) we.push_back(w.field("wind_e_" + std::to_string(m))), wn.push_back(w.field("wind_n_" + std::to_string(m))), square.push_back(w.field("wind_square_" + std::to_string(m)));
  std::vector<WindTable> tables; for (int k = 1; k <= 24; k++) { WindRules rules; rules.gusts = 0.5 * k; tables.emplace_back(rules); }  // m/s that the wind of a month swings about its mean
  std::vector<char> file(depot::bytes); auto& head = *reinterpret_cast<depot::Head*>(file.data()); auto* place = reinterpret_cast<depot::Place*>(&head + 1); auto* to = reinterpret_cast<uint16_t*>(place + depot::stations);
  head.magic = depot::magic, head.version = depot::version, head.steps = depot::steps, head.size = depot::size, head.beds = depot::count;
  double cell_m; { std::ifstream in(beds + "/kinds.txt"); in >> cell_m; for (int k = 0; k < depot::winds; k++) { double turn; in >> turn; for (int a = 0; a < depot::amounts; a++) head.turned[k * depot::amounts + a] = float(turn * M_PI / 180); } if (!in) throw std::runtime_error("no kinds.txt"); }
  std::vector<double> amount(depot::count); std::vector<float> bed(size_t(depot::size) * depot::size);
  for (int k = 0; k < depot::count; k++) {
    std::ifstream in(beds + "/" + std::to_string(k / depot::amounts) + std::to_string(k % depot::amounts) + ".f32", std::ios::binary); if (!in.read(reinterpret_cast<char*>(bed.data()), std::streamsize(bed.size() * 4))) throw std::runtime_error("a bed is missing");
    for (size_t i = 0; i < bed.size(); i++) { amount[size_t(k)] += bed[i] / double(bed.size()); const double h = bed[i] / cell_m * 512 + 0.5; if (h > 65535) throw std::runtime_error("a dune is too high for the file"); to[size_t(k) * bed.size() + i] = uint16_t(h); }
  }
  // What the wind can move of the sand, and the same rain with only that
  using Rain = peri::rain::Map; constexpr int N = Rain::N, R = Rain::W; constexpr size_t cells = size_t(R) * R; std::vector<uint32_t> rain(32 + 3 * cells); double was = 0, is = 0; const auto ground = w.field("ground");
  if (!std::ifstream(std::getenv("PERI_RAIN"), std::ios::binary).read(reinterpret_cast<char*>(rain.data()), std::streamsize(rain.size() * 4))) throw std::runtime_error("cannot read PERI_RAIN");
  // How much of its sand a place gives to the wind. Plants, which cover 40 % where nothing is bare, hold the first metres: thin sand in grass lies still, a deep sea moves. Ice holds what is frozen most of the year. K at the ground. Under half a metre there are no dunes
  const auto step = [](double a, double b, double x) { const double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3 - 2 * t); };
  const auto loose_sand = [&](double lies, double bare, double warmth) { const double loose = (lies * bare - 10 * 0.4 * (1 - bare)) * step(269, 275, warmth); return loose * step(0.3, 0.8, loose); };
  const auto cell = [&](V3 d) { const FacePoint q = locate(d); const auto k = [&](double a) { return std::clamp(int64_t((a + 1) / 2 * double(g.n)), int64_t(0), g.n - 1); }; return size_t(g.index({q.face, k(q.a), k(q.b)})); };
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) {
    const size_t o = size_t(j) * R + size_t(i); const uint32_t water = rain[32 + o]; uint32_t &air = rain[32 + cells + o], &bed = rain[32 + 2 * cells + o]; double d[3]; peri::rain::middle(i, j, d); const double lies = double(bed & 65535) * (bed & 65535) / 16777216;
    const double loose = loose_sand(lies, peri::rain::dryness(water & 65535, water >> 16, 0), 0.5 * (air & 255) - 64 + 273.15 - 0.00553 * std::max(0.f, ground[cell(live::from_game({d[0], d[1], d[2]}))]));
    bed = (bed & ~65535u) | uint32_t(4096 * std::sqrt(loose) + 0.5), air = (air & 0xffffffu) | uint32_t(255 * step(0, 2, loose) + 0.5) << 24, was += lies > 0.3, is += loose > 0.3;
  }
  printf("sand deeper than 0.3 m: %.2f of what it was\n", is / was); std::ofstream(argv[5], std::ios::binary).write(reinterpret_cast<const char*>(rain.data()), std::streamsize(rain.size() * 4));
  // The sand around each station: the mean depth a grain of it lies in, and how fine it is
  std::vector<double> sand(depot::stations), depth(depot::stations), fine(depot::stations);
  for (int k = 0; k < depot::stations; k++) {
    const auto n = game::direction(k), east = game::eastward(n), north = n.perpendicular(east);
    for (int y = -3; y <= 3; y++) for (int x = -3; x <= 3; x++) {
      const auto p = n + east * (x * 1.6e-3) + north * (y * 1.6e-3); const double r = 1 / (std::abs(p.x) + std::abs(p.y) + std::abs(p.z)), f = std::max(0., -p.y), u = (1 + (p.x + (p.x < 0 ? -f : f)) * r) * (.5 * N) + 1, v = (1 + (p.z + (p.z < 0 ? -f : f)) * r) * (.5 * N) + 1;
      const uint32_t bed = rain[32 + 2 * cells + size_t(std::clamp(int(v), 1, N)) * R + size_t(std::clamp(int(u), 1, N))]; const double m = double(bed & 65535) * (bed & 65535) / 16777216; sand[size_t(k)] += m, depth[size_t(k)] += m * m, fine[size_t(k)] += m * (bed >> 16 & 255) / 255;
    }
  }
  double many[depot::count] = {};
  for (int k = 0; k < depot::stations; k++) {
    const auto n = game::direction(k), east = game::eastward(n), north = n.perpendicular(east); const V3 d = live::from_game({n.x, n.y, n.z}); const size_t c = cell(d);
    double all = 0, x = 0, y = 0;
    for (size_t m = 0; m < 12; m++) { const double a = we[m][c], b = wn[m][c], u = std::hypot(a, b) + 1e-9, swing = std::sqrt(std::max(0.0, square[m][c] - u * u) / 2); const auto& table = tables[size_t(std::clamp(std::lround(2 * swing), 1l, 24l)) - 1]; const double one = WindTable::at(table.one, u); all += WindTable::at(table.all, u), x += one * a / u, y += one * b / u; }
    depot::Place& p = place[k]; p.bed = 255; if (!(all > 0)) continue;
    const V3 way = live::to_game(Grid::east(d) * x + Grid::north(d) * y); const double turn = std::atan2(way.x * north.x + way.y * north.y + way.z * north.z, way.x * east.x + way.y * east.y + way.z * east.z), steady = std::hypot(x, y) / all;
    const int wind = steady > 0.8 ? 0 : steady > 0.55 ? 1 : steady > 0.3 ? 2 : 3;  // Fryberger and Dean 1979: ridges across the wind over 0.8, long ridges between, stars under 0.3
    const double lies = sand[size_t(k)] > 0 ? depth[size_t(k)] / sand[size_t(k)] : 0;
    constexpr double MORE[depot::amounts - 1] = {0.6, 1.3, 16}; int a = 0; while (a + 1 < depot::amounts && lies > MORE[a]) a++;
    p.turn = uint16_t(int(std::lround(turn / (2 * M_PI) * 65536)) & 65535), p.bed = uint8_t(wind * depot::amounts + a), p.fines = uint8_t(255 * std::clamp(sand[size_t(k)] > 0 ? fine[size_t(k)] / sand[size_t(k)] : 0.5, 0.0, 1.0) + 0.5);
    p.cell = float(cell_m * std::clamp(lies / amount[p.bed], 0.15, 1.9)); if (lies > 0.3) many[p.bed]++;  // the bed grows or shrinks until its sand is what lies there: little sand, small dunes
  }
  double sum = 0; for (double m : many) sum += m;
  const char* const winds[] = {"one wind", "two winds, near", "two winds, wide", "many winds"}; for (int k = 0; k < depot::winds; k++) { printf("%-16s", winds[k]); for (int a = 0; a < depot::amounts; a++) printf("  %4.1f m: %4.1f %%", amount[size_t(k * depot::amounts + a)], 100 * many[k * depot::amounts + a] / sum); printf("\n"); }
  std::ofstream(argv[4], std::ios::binary).write(file.data(), std::streamsize(file.size()));
}
