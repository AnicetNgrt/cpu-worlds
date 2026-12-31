// Whole fields of a globe: globe facts <planet>                                     what follows from its line in worlds.def
//                         globe finer <data> <planet> <level> <field>...           from the finest coarser level that has it, smoothly
//                         globe coarser <data> <planet> <from> <to> <field>...     the mean over the cells inside; kinds take the most common
//                         globe change <data> <planet> <from> <to> <before> <after> <field>   field at level `to` += what changed at the coarser level `from`, smoothly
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
    const int from = atoi(argv[4]), down = from - atoi(argv[5]); if (down < 1) throw std::runtime_error("that is not coarser"); World a(argv[2], planet(3), from), b(argv[2], planet(3), from - down); const int64_t q = int64_t(1) << down;
    for (int k = 6; k < argc; k++) { if (!a.has(argv[k])) throw std::runtime_error(std::string("there is no ") + argv[k]); const auto in = a.field(argv[k]); auto out = b.field(argv[k]); const bool kind = is_kind(argv[k]);
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < b.grid.cells; i++) { const Cell c = b.grid.cell(i); double sum = 0; std::map<float, int> many; for (int64_t v = 0; v < q; v++) for (int64_t u = 0; u < q; u++) { const float z = in[size_t(a.grid.index({c.face, c.x * q + u, c.y * q + v}))]; if (kind) many[z]++; else sum += z; }
        if (kind) out[size_t(i)] = std::max_element(many.begin(), many.end(), [](auto& l, auto& r) { return l.second < r.second; })->first; else out[size_t(i)] = float(sum / double(q * q)); } }
    return 0;
  }
  if (what == "change" && argc == 9) {
    const int from = atoi(argv[4]), to = atoi(argv[5]), bits = std::min(12, 8 + to); if (from >= to) throw std::runtime_error("the change must come from a coarser level"); const int64_t side = int64_t(1) << bits, count = (int64_t(256) << to) / side; const std::string step = std::string(argv[8]) + "@change";
    World wide(argv[2], planet(3), from); for (int k : {6, 7}) if (!wide.has(argv[k])) throw std::runtime_error(std::string("there is no ") + argv[k]);
    { const auto a = wide.field(argv[6]), b = wide.field(argv[7]); auto d = wide.field(step); for (size_t i = 0; i < d.size(); i++) d[i] = b[i] - a[i]; }
    for (int f = 0; f < 6; f++) for (int64_t y = 0; y < count; y++) for (int64_t x = 0; x < count; x++) { Piece p(argv[2], planet(3), to, {f, x * side, y * side}, bits); const Floats& d = p.in(step); Floats& z = p.out(argv[8]); for (size_t i = 0; i < z.size(); i++) z[i] += d[i]; p.keep(); }
    return std::filesystem::remove(wide.path(step)), 0;
  }
  if (what == "sea" && argc == 5) { World w(argv[2], planet(3), atoi(argv[4])); if (!w.has("ground_start")) throw std::runtime_error("there is no ground_start"); const auto a = w.field("ground_start"); auto b = w.field("ground"), c = w.field("water"); w.field("ice");
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < w.grid.cells; i++) b[size_t(i)] = a[size_t(i)], c[size_t(i)] = std::max(0.f, -a[size_t(i)]);
    return 0; }
  return fprintf(stderr, "usage: globe facts <planet> | finer <data> <planet> <level> <field>... | coarser <data> <planet> <from> <to> <field>... | change <data> <planet> <from> <to> <before> <after> <field> | sea <data> <planet> <level>\n"), 2;
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
