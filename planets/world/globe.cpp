// Whole fields of a globe: globe facts <planet>                                     what follows from its line in worlds.def
//                         globe finer <data> <planet> <level> <field>...           from the finest coarser level that has it, smoothly
//                         globe coarser <data> <planet> <from> <to> <field>...     the mean over the cells inside; kinds take the most common
//                         globe from <other data> <data> <planet> <level> <field>...   takes fields that another World has, from its finest level: means, or smoothly between
//                         globe copy <data> <planet> <level> <from> <to>           the same field under another name
//                         globe change <data> <planet> <from> <to> <before> <after> <field>   field at level `to` += what changed at the coarser level `from`, smoothly
//                         globe runoff <data> <planet> <level>                     from rain and evaporation (mm a year): runoff, thirst (what a lake loses beyond its rain) and storm (short floods from hills), m a year
//                         globe sea <data> <planet> <level>                        ground = ground_start, water = how deep it lies under 0, no ice: where the laws start
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include "piece.hpp"
using namespace cw;
int main(int argc, char** argv) try {
  const std::string what = argc > 2 ? argv[1] : ""; const auto planet = [&](int k) { int p = 0; while (p < PLANETS && std::string(argv[k]) != NAME[p]) p++; if (p == PLANETS) throw std::runtime_error(std::string("no planet ") + argv[k]); return Planet(p); };
  if (what == "facts") { const Facts& f = facts(planet(2)); return printf("rains %d\nblows %d\nshell %d\nscarred %d\nerupts %d\nlife %d\nplates %d\nground %d\n", f.rains(), f.blows(), f.shell(), f.scarred(), f.erupts(), f.life, f.plates, !f.no_ground), 0; }
  if (what == "finer" && argc > 5) {
    const int level = atoi(argv[4]), bits = std::min(12, 8 + level); const int64_t side = int64_t(1) << bits, count = (int64_t(256) << level) / side;
    World w(argv[2], planet(3), level); std::vector<int> from; for (int k = 5; k < argc; k++) { Piece p(argv[2], planet(3), level, {0, 0, 0}, 5); from.push_back(p.level_of(argv[k], level - 1)); if (from.back() < 0) throw std::runtime_error(std::string("no coarser level has ") + argv[k]); w.field(argv[k]); }
    for (int f = 0; f < 6; f++) for (int64_t y = 0; y < count; y++) for (int64_t x = 0; x < count; x++) { Piece p(argv[2], planet(3), level, {f, x * side, y * side}, bits);
      for (int k = 5; k < argc; k++) { const Floats v = p.read(argv[k], from[size_t(k - 5)]); auto to = w.field(argv[k]); for (int64_t i = 0; i < p.cells; i++) to[size_t(p.at(i))] = v[size_t(i)]; } }
    return 0;
  }
  if (what == "coarser" && argc > 6) {
    const int from = atoi(argv[4]), to = atoi(argv[5]); if (from <= to) throw std::runtime_error("that is not coarser"); World a(argv[2], planet(3), from), b(argv[2], planet(3), to);
    for (int k = 6; k < argc; k++) { if (!a.has(argv[k])) throw std::runtime_error(std::string("there is no ") + argv[k]); shrink(a.grid, a.field(argv[k]), b.grid, b.field(argv[k]), is_kind(argv[k])); }
    return 0;
  }
  if (what == "from" && argc > 6) {
    const Planet who = planet(4); const int level = atoi(argv[5]); World w(argv[3], who, level); Piece look(argv[2], who, 16, {0, 0, 0}, 0);
    for (int k = 6; k < argc; k++) { const int from = look.level_of(argv[k], 16); if (from < 0) throw std::runtime_error(std::string("the other World has no ") + argv[k]); auto to = w.field(argv[k]);
      if (from < level) { const int bits = std::min(12, 8 + level); const int64_t side = int64_t(1) << bits, count = (int64_t(256) << level) / side; for (int f = 0; f < 6; f++) for (int64_t y = 0; y < count; y++) for (int64_t x = 0; x < count; x++) { Piece p(argv[2], who, level, {f, x * side, y * side}, bits); const Floats v = p.read(argv[k], from); for (int64_t i = 0; i < p.cells; i++) to[size_t(p.at(i))] = v[size_t(i)]; } }
      else { World a(argv[2], who, from); shrink(a.grid, a.field(argv[k]), w.grid, to, is_kind(argv[k])); } }
    return 0;
  }
  if (what == "change" && argc == 9) {
    const int from = atoi(argv[4]), to = atoi(argv[5]), bits = std::min(12, 8 + to); if (from >= to) throw std::runtime_error("the change must come from a coarser level"); const int64_t side = int64_t(1) << bits, count = (int64_t(256) << to) / side; const std::string step = std::string(argv[8]) + "@change";
    World wide(argv[2], planet(3), from); for (int k : {6, 7}) if (!wide.has(argv[k])) throw std::runtime_error(std::string("there is no ") + argv[k]);
    { const auto a = wide.field(argv[6]), b = wide.field(argv[7]); auto d = wide.field(step); for (size_t i = 0; i < d.size(); i++) d[i] = b[i] - a[i]; }
    for (int f = 0; f < 6; f++) for (int64_t y = 0; y < count; y++) for (int64_t x = 0; x < count; x++) { Piece p(argv[2], planet(3), to, {f, x * side, y * side}, bits); const Floats& d = p.in(step); Floats& z = p.out(argv[8]); for (size_t i = 0; i < z.size(); i++) z[i] += d[i]; p.keep(); }
    return std::filesystem::remove(wide.path(step)), 0;
  }
  if (what == "copy" && argc == 7) { World w(argv[2], planet(3), atoi(argv[4])); if (!w.has(argv[5])) throw std::runtime_error(std::string("there is no ") + argv[5]); return shrink(w.grid, w.field(argv[5]), w.grid, w.field(argv[6]), false), 0; }
  if (what == "runoff" && argc == 5) { World w(argv[2], planet(3), atoi(argv[4])); for (const char* f : {"rain", "evaporation"}) if (!w.has(f)) throw std::runtime_error(std::string("there is no ") + f); const auto rain = w.field("rain"), dry = w.field("evaporation"); auto off = w.field("runoff"), thirst = w.field("thirst"), storm = w.field("storm");
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < w.grid.cells; i++) { const size_t k = size_t(i); const double r = std::max(1.f, rain[k]), e = std::max(1.f, dry[k]), d = e / r, t = std::clamp((0.65 - 1 / d) / 0.45, 0.0, 1.0);  // Budyko's curve, as in the game's yearly-rain.hpp
      off[k] = float(std::max(1e-3, r * (1 - std::sqrt(d * std::tanh(1 / d) * (1 - std::exp(-d)))) / 1000)), thirst[k] = float((e - r) / 1000), storm[k] = float(r / 1000 * (0.22 + 0.9 * t * t * (3 - 2 * t))); }
    return 0; }
  if (what == "sea" && argc == 5) { World w(argv[2], planet(3), atoi(argv[4])); if (!w.has("ground_start")) throw std::runtime_error("there is no ground_start"); const auto a = w.field("ground_start"); auto b = w.field("ground"), c = w.field("water"); w.field("ice");
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < w.grid.cells; i++) b[size_t(i)] = a[size_t(i)], c[size_t(i)] = std::max(0.f, -a[size_t(i)]);
    return 0; }
  return fprintf(stderr, "usage: globe facts <planet> | finer <data> <planet> <level> <field>... | coarser <data> <planet> <from> <to> <field>... | from <other data> <data> <planet> <level> <field>... | copy <data> <planet> <level> <from> <to> | change <data> <planet> <from> <to> <before> <after> <field> | runoff <data> <planet> <level> | sea <data> <planet> <level>\n"), 2;
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
