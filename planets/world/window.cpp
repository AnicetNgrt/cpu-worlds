// Carries fields of a piece from one machine to another, only the cells of its window.
// window cut <data> <planet> <level> <face> <x> <y> <bits> <file> [<piece>:<piece>,…] <field>...     window paste <data> <file> [number of the piece]
// 7:2,5 means: the window is that of piece 7, and the rivers of the pieces 2 and 5, done before, run into it. Their water, load and area where they come in are put in as inflow, inflow_load, inflow_area.
// Pasted with a number: only cells where the field `piece` holds it; with `middle`: only the middle half of the window. Raw numbers, bit for bit; the store itself holds tiles (contracts/ready-tiles.md).
#include <cstdio>
#include <cstdlib>
#include "piece.hpp"
#include "../simulate/river_rules.hpp"
using namespace cw;
struct Head { char magic[8] = {'C', 'W', 'P', 'I', 'E', 'C', 'E', '1'}; int32_t planet = 0, level = 0, face = 0, bits = 0; int64_t x = 0, y = 0; int32_t fields = 0, zero = 0; };
static std::map<std::string, Floats> arrive(Piece& p, float me, char* list) {
  std::vector<float> before; for (char* w = strtok(list, ","); w; w = strtok(nullptr, ",")) before.push_back(float(atof(w)));
  const Floats &own = p.in("piece"), &way = p.in("drains_to"), &flow = p.in("discharge"), &area = p.in("catchment"), &mud = p.in("sediment"); Floats water(size_t(p.cells)), load = water, land = water; int64_t near[8];
  for (int64_t i = 0; i < p.cells; i++) { const size_t k = size_t(i); if (p.part[k] == NOTHING || own[k] == me || way[k] >= 8 || flow[k] <= 0 || std::find(before.begin(), before.end(), own[k]) == before.end()) continue;
    const int64_t to = p.grid.neighbour(p.at(i), int(way[k])); p.near(i, near); for (int64_t j : near) if (j >= 0 && p.at(j) == to && own[size_t(j)] == me) { const double q = double(flow[k]) * river::YEAR; water[size_t(j)] += float(q), land[size_t(j)] += std::exp2(area[k]), load[size_t(j)] += float(std::exp2(double(mud[k])) * q / (river::STONE * 1000)); } }
  return {{"inflow", water}, {"inflow_load", load}, {"inflow_area", land}};
}
int main(int argc, char** argv) try {
  const std::string what = argc > 1 ? argv[1] : "";
  if (what == "cut" && argc > 10) {
    Head h; while (h.planet < PLANETS && std::string(argv[3]) != NAME[h.planet]) h.planet++; if (h.planet == PLANETS) throw std::runtime_error("no such planet");
    h.level = atoi(argv[4]), h.face = atoi(argv[5]), h.x = atoll(argv[6]), h.y = atoll(argv[7]), h.bits = atoi(argv[8]);
    Piece p(argv[2], Planet(h.planet), h.level, {h.face, h.x, h.y}, h.bits); const std::string part = std::string(argv[9]) + ".part"; FILE* f = fopen(part.c_str(), "wb"); if (!f) throw std::runtime_error("cannot write " + part);
    int first = 10; std::map<std::string, Floats> come; if (char* list = strchr(argv[10], ':')) first = 11, come = arrive(p, float(atof(argv[10])), list + 1); h.fields = argc - first + int(come.size());
    bool ok = fwrite(&h, sizeof h, 1, f) == 1; const auto put = [&](const char* title, const Floats& v) { char name[32]{}; snprintf(name, sizeof name, "%s", title); ok &= fwrite(name, sizeof name, 1, f) == 1 && fwrite(v.data(), 4, v.size(), f) == v.size(); };
    for (int k = first; k < argc; k++) put(argv[k], p.in(argv[k]));
    for (auto& [name, v] : come) put(name.c_str(), v);
    if (fclose(f) || !ok || std::rename(part.c_str(), argv[9])) throw std::runtime_error("cannot write " + part);
    return 0;
  }
  if (what == "paste" && (argc == 4 || argc == 5)) {
    FILE* f = fopen(argv[3], "rb"); Head h, good; if (!f || fread(&h, sizeof h, 1, f) != 1 || memcmp(h.magic, good.magic, 8)) throw std::runtime_error(std::string("not a piece: ") + argv[3]);
    Piece p(argv[2], Planet(h.planet), h.level, {h.face, h.x, h.y}, h.bits); World w(argv[2], Planet(h.planet), h.level); const bool middle = argc == 5 && std::string(argv[4]) == "middle", numbered = argc == 5 && !middle; const float me = numbered ? float(atof(argv[4])) : 0; if (middle) p.keep_middle();
    const Floats own = numbered ? p.in("piece") : Floats(size_t(p.cells), 0.f);
    std::vector<std::pair<std::string, Floats>> all; for (int k = 0; k < h.fields; k++) { char name[32]; Floats v(static_cast<size_t>(p.cells)); if (fread(name, sizeof name, 1, f) != 1 || fread(v.data(), 4, v.size(), f) != v.size()) throw std::runtime_error(std::string("cut short: ") + argv[3]); name[31] = 0; all.push_back({name, std::move(v)}); }
    fclose(f);  // read whole before anything is written
    for (auto& [name, v] : all) { auto to = w.field(name);
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < p.cells; i++) if (p.part[size_t(i)] == MINE && own[size_t(i)] == me) to[size_t(p.at(i))] = v[size_t(i)]; }
    return 0;
  }
  return fprintf(stderr, "usage: window cut <data> <planet> <level> <face> <x> <y> <bits> <file> <field>...\n       window paste <data> <file> [piece]\n"), 2;
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
