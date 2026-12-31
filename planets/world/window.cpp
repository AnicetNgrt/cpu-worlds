// Carries fields of a piece from one machine to another, only the cells of its window.
// window cut <data> <planet> <level> <face> <x> <y> <bits> <file> [<piece>:<pieces before>:<pieces after> | mine:<piece> | rim:<piece>] <field>...     window paste <data> <file> [middle | <piece>[:<pieces before>]]
// A field ground=ground@before is read from ground@before and carried as ground.
// 7:2,5:9 means: the window is that of piece 7 of the cutting (cut.cpp); pieces 2 and 5 were done before and their rivers run into it, piece 9 waits for it. Put in besides:
//   piece     the cutting's numbers; the law gives each fine cell its owner and hands `piece` back
//   before    1 a piece done before this one, -1 one that waits for it, 0 all else
//   done      the finished ground of the pieces before, 1e9 elsewhere
//   inflow, inflow_load, inflow_area   water, load and area where their rivers come in
// Of the other fields only the cells within 128 of the piece are sent, the rest is 0 and costs nothing on the way; ground_start is sent whole. `mine:7` or `mine:middle` sends only the piece's own cells: for the way back. `rim:7`: of these only the ones within 64 cells of land or sea that is not its own, all that the other pieces must know.
// Pasted with a number: only cells where the piece's own field `piece` holds it; with `middle`: only the middle half of the window. Raw numbers, bit for bit; the store itself holds tiles (contracts/ready-tiles.md).
#include <cstdio>
#include <cstdlib>
#include "piece.hpp"
#include "../simulate/river_rules.hpp"
using namespace cw;
struct Head { char magic[8] = {'C', 'W', 'P', 'I', 'E', 'C', 'E', '1'}; int32_t planet = 0, level = 0, face = 0, bits = 0; int64_t x = 0, y = 0; int32_t fields = 0, zero = 0; };
static std::vector<float> numbers(std::string list) { std::vector<float> v; for (char* w = strtok(list.data(), ","); w; w = strtok(nullptr, ",")) v.push_back(float(atof(w))); return v; }
static std::map<std::string, Floats> neighbours(Piece& p, const std::string& words) {
  const size_t a = words.find(':'), b = words.find(':', a + 1); const float me = float(atof(words.c_str())); const auto before = numbers(words.substr(a + 1, b - a - 1)), after = numbers(words.substr(b + 1)); const auto among = [](const std::vector<float>& v, float q) { return std::find(v.begin(), v.end(), q) != v.end(); };
  const Floats &cut = p.in("cutting"), &own = p.in("piece"), &ground = p.in("ground"), &bed = p.in("river_height"); const size_t all = size_t(p.cells); std::map<std::string, Floats> r{{"piece", cut}, {"before", Floats(all)}, {"done", Floats(all, 1e9f)}};
  for (size_t i = 0; i < all; i++) { r["before"][i] = among(before, cut[i]) ? 1.f : among(after, cut[i]) ? -1.f : 0.f; if (among(before, own[i])) r["done"][i] = std::min(ground[i], bed[i]); }
  if (before.empty()) return r;
  const Floats &way = p.in("drains_to"), &flow = p.in("discharge"), &area = p.in("catchment"), &mud = p.in("sediment"); Floats water(all), load = water, land = water; int64_t near[8];
  for (int64_t i = 0; i < p.cells; i++) { const size_t k = size_t(i); if (p.part[k] == NOTHING || way[k] >= 8 || flow[k] <= 0 || !among(before, own[k])) continue;
    const int64_t to = p.grid.neighbour(p.at(i), int(way[k])); p.near(i, near); for (int64_t j : near) if (j >= 0 && p.at(j) == to && (own[size_t(j)] == me ? ground[size_t(j)] > 0 : own[size_t(j)] == 0 && cut[size_t(j)] == me)) { const double q = double(flow[k]) * river::YEAR; water[size_t(j)] += float(q), land[size_t(j)] += std::exp2(area[k]), load[size_t(j)] += float(std::exp2(double(mud[k])) * q / (river::STONE * 1000)); } }
  r["inflow"] = water, r["inflow_load"] = load, r["inflow_area"] = land; return r;
}
static void only(Piece& p, const std::string& words, std::vector<uint8_t>& sent) {  // which cells are worth sending
  const bool rim = words.starts_with("rim:"), back = rim || words.starts_with("mine:"); const float me = float(atof(words.c_str() + (rim ? 4 : back ? 5 : 0))); const int64_t n = p.side; sent.assign(size_t(p.cells), 1);
  if (words == "mine:middle") { p.keep_middle(); for (size_t i = 0; i < sent.size(); i++) sent[i] = p.part[i] == MINE; return; }
  const auto near = [&](int64_t far) { for (int turn = 0; turn < 2; turn++) { std::vector<uint8_t> wide(sent.size());  // all cells within `far` of one that is sent
#pragma omp parallel for schedule(static)
    for (int64_t y = 0; y < n; y++) { int64_t last = -1000; for (int64_t x = 0; x < n + far; x++) { if (x < n && sent[size_t(y * n + x)]) last = x; if (x >= far && last >= x - 2 * far) wide[size_t((x - far) * n + y)] = 1; } }
    sent.swap(wide); } };
  const Floats& own = p.in(back ? "piece" : "cutting"); for (size_t i = 0; i < sent.size(); i++) sent[i] = (own[i] == me) != rim;
  if (rim) { near(64); for (size_t i = 0; i < sent.size(); i++) sent[i] = sent[i] && own[i] == me; } else if (!back) near(128);
}
int main(int argc, char** argv) try {
  const std::string what = argc > 1 ? argv[1] : "";
  if (what == "cut" && argc > 9) {
    Head h; while (h.planet < PLANETS && std::string(argv[3]) != NAME[h.planet]) h.planet++; if (h.planet == PLANETS) throw std::runtime_error("no such planet");
    h.level = atoi(argv[4]), h.face = atoi(argv[5]), h.x = atoll(argv[6]), h.y = atoll(argv[7]), h.bits = atoi(argv[8]);
    Piece p(argv[2], Planet(h.planet), h.level, {h.face, h.x, h.y}, h.bits); const std::string part = std::string(argv[9]) + ".part"; FILE* f = fopen(part.c_str(), "wb"); if (!f) throw std::runtime_error("cannot write " + part);
    int first = 10; std::map<std::string, Floats> come; std::vector<uint8_t> sent; const std::string who = argc > 10 ? argv[10] : "";
    if (who.find(':') != who.npos) { first = 11; if (!who.starts_with("mine:") && !who.starts_with("rim:")) come = neighbours(p, who); only(p, who, sent); } h.fields = argc - first + int(come.size());
    bool ok = fwrite(&h, sizeof h, 1, f) == 1; const auto put = [&](const char* title, Floats v) { if (!sent.empty() && strcmp(title, "ground_start") && !come.count(title)) for (size_t i = 0; i < sent.size(); i++) if (!sent[i]) v[i] = 0; char name[32]{}; snprintf(name, sizeof name, "%s", title); ok &= fwrite(name, sizeof name, 1, f) == 1 && fwrite(v.data(), 4, v.size(), f) == v.size(); };
    for (int k = first; k < argc; k++) { const std::string word = argv[k]; const size_t is = word.find('='); put(word.substr(0, is).c_str(), p.in(is == word.npos ? word : word.substr(is + 1))); }
    for (auto& [name, v] : come) put(name.c_str(), v);
    if (fclose(f) || !ok || std::rename(part.c_str(), argv[9])) throw std::runtime_error("cannot write " + part);
    return 0;
  }
  if (what == "paste" && (argc == 4 || argc == 5)) {
    FILE* f = fopen(argv[3], "rb"); Head h, good; if (!f || fread(&h, sizeof h, 1, f) != 1 || memcmp(h.magic, good.magic, 8)) throw std::runtime_error(std::string("not a piece: ") + argv[3]);
    Piece p(argv[2], Planet(h.planet), h.level, {h.face, h.x, h.y}, h.bits); World w(argv[2], Planet(h.planet), h.level); const bool middle = argc == 5 && std::string(argv[4]) == "middle", numbered = argc == 5 && !middle; const float me = numbered ? float(atof(argv[4])) : 0; const std::string who = numbered ? argv[4] : ""; const auto before = numbers(who.find(':') == who.npos ? "" : who.substr(who.find(':') + 1)); if (middle) p.keep_middle();
    std::vector<std::pair<std::string, Floats>> all; for (int k = 0; k < h.fields; k++) { char name[32]; Floats v(static_cast<size_t>(p.cells)); if (fread(name, sizeof name, 1, f) != 1 || fread(v.data(), 4, v.size(), f) != v.size()) throw std::runtime_error(std::string("cut short: ") + argv[3]); name[31] = 0; all.push_back({name, std::move(v)}); }
    fclose(f);  // read whole before anything is written
    Floats own(numbered ? 0 : size_t(p.cells), 0.f); if (numbered) for (auto& [name, v] : all) if (name == "piece") own = v; if (own.empty()) throw std::runtime_error(std::string("no field piece in ") + argv[3]);
    if (numbered) { auto owner = w.field("piece"); for (int64_t i = 0; i < p.cells; i++) if (p.part[size_t(i)] == MINE) { float &now = owner[size_t(p.at(i))], &mine = own[size_t(i)]; if (mine == me && std::ranges::count(before, now)) mine = 0; if (now == me) now = 0; } }  // a cell that two pieces hold stays with the one that came first, and what this one held before and holds no more belongs to nobody
    for (auto& [name, v] : all) { auto to = w.field(name);
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < p.cells; i++) if (p.part[size_t(i)] == MINE && own[size_t(i)] == me) to[size_t(p.at(i))] = v[size_t(i)]; }
    return 0;
  }
  return fprintf(stderr, "usage: window cut <data> <planet> <level> <face> <x> <y> <bits> <file> <field>...\n       window paste <data> <file> [middle | <piece>[:<pieces before>]]\n"), 2;
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
