// Lays land out as cause tiles (contracts/ready-tiles.md). A layer is a field of the same name (state/layers.def); every one that the World has is taken.
// tiles whole <data> <planet> <level> <folder>                                     a World's level and all wider ones
// tiles piece <data> <planet> <level> <face> <x> <y> <bits> <piece> <folder>        only the cells whose `piece` is this number; `known` is 0 in the rest of a tile
// tiles join <data> <planet> <level> <folder of folders> <folder>                  puts the tiles of all pieces together, then all wider levels. A cell that two pieces hold is that of the smaller number; one that nobody holds is read smoothly from the World's next coarser level
// Wider tiles hold the means of the finer cells, of a kind the most common one. Where no finer tile is, they are the World's own cells of that level. A tile of open sea holds only ground and water, and above the World's finest level there are none.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <set>
#include <unordered_map>
#include "piece.hpp"
using namespace cw; namespace fs = std::filesystem;
constexpr double FINE = 128;  // steps in a metre, for layers stored as floats, so that they pack well
constexpr int RING = CELLS * CELLS - (CELLS - 2 * BORDER) * (CELLS - 2 * BORDER);  // cells of a tile that its neighbours have in their border
static Planet planet_of(const char* name) { for (int p = 0; p < PLANETS; p++) if (std::string(name) == NAME[p]) return Planet(p); throw std::runtime_error(std::string("no planet ") + name); }
static std::string title(const TileId& t) { return std::string(NAME[t.planet]) + "-" + std::to_string(t.face) + "-" + std::to_string(t.level) + "-" + std::to_string(t.x) + "-" + std::to_string(t.y) + ".tile"; }
static bool taken(const LayerInfo& l) { return l.id != L::known; }
static void put(Tile& t, const LayerInfo& l, int c, double v) { if (!std::isfinite(v)) throw std::runtime_error(std::string(l.name) + " is not a number in " + title(t.id)); t.set(l.id, c, l.type == Stored::f32 ? std::round(v * FINE) / FINE : v); }

// Every layer that a World has, read at any level not finer than its own
class Land {
 public:
  Land(const std::string& data, Planet planet, int finest) {
    for (int l = finest; l >= 0; l--) if (fs::exists(data + "/" + NAME[planet] + "/" + std::to_string(l))) { World& w = *worlds.emplace_back(std::make_unique<World>(data, planet, l)); for (auto& i : LAYERS) if (taken(i) && w.has(i.name)) has[&i].push_back({&w.grid, w.field(i.name)}), top = std::max(top, l); }
    if (!has.count(&info(L::ground))) throw std::runtime_error("no level of the World has ground");
  }
  int top = -1;  // the finest level that has anything
  std::vector<const LayerInfo*> layers() const { std::vector<const LayerInfo*> r; for (auto& [i, v] : has) r.push_back(i); return r; }
  float at(const LayerInfo* l, int level, Cell c) const { for (auto& [g, v] : has.at(l)) if (g->level <= level) return finer(*g, v, c, level - g->level, is_kind(l->name)); const auto& [g, v] = has.at(l).back(); const int64_t wide = g->n / (int64_t(CELLS) << level); return v[size_t(g->index({c.face, c.x * wide + wide / 2, c.y * wide + wide / 2}))]; }  // only finer levels have it: the cell in the middle
 private:
  struct Level { const Grid* grid; std::span<const float> v; }; std::vector<std::unique_ptr<World>> worlds; std::map<const LayerInfo*, std::vector<Level>> has;  // finest first
};
static Cell cell_of(const Grid& g, const TileId& t, int x, int y) { return wrap(g.n, {t.face, int64_t(t.x) * CELLS + x, int64_t(t.y) * CELLS + y}); }
// Fills cells of a tile from the World; `want` says which
template <class Want> static void lay(Tile& t, const Land& land, const Grid& g, const LayerInfo* l, const Want& want) { for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < CELLS + BORDER; x++) if (const int c = Tile::at(x, y); want(x, y, c)) put(t, *l, c, land.at(l, g.level, cell_of(g, t.id, x, y))); }
static bool open_sea(const Tile& t) { for (int c = 0; c < AREA; c++) if (t.get(L::ground, c) > 0) return false; return true; }
static void write(Tile& t, const std::string& folder) { for (int c = 0; c < AREA; c++) t.set(L::known, c, 1); t.write(folder + "/" + title(t.id)); }
static Tile only_sea(const Tile& t) { Tile s; s.id = t.id; for (const L l : {L::ground, L::water}) for (int c = 0; c < AREA; c++) s.set(l, c, t.get(l, c)); return s; }

struct Report { std::chrono::steady_clock::time_point begun = std::chrono::steady_clock::now(); void say(int level, size_t tiles, int64_t sea, const std::string& more) { printf("%zu tiles of level %d, %lld of them open sea%s, %.0f s so far\n", tiles, level, (long long)sea, more.c_str(), std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count()); fflush(stdout); } } report;
static std::vector<TileId> all_tiles(Planet planet, int level) { std::vector<TileId> r; const uint32_t m = 1u << level; for (uint8_t f = 0; f < 6; f++) for (uint32_t y = 0; y < m; y++) for (uint32_t x = 0; x < m; x++) r.push_back({uint8_t(planet), f, uint8_t(level), x, y});
  return r; }

// All levels wider than `level`, whose tiles lie in the folder
static void wider(const Land& land, Planet planet, int level, const std::string& folder) {
  static const auto ring = [] { std::vector<int> r(size_t(CELLS * CELLS), -1); int k = 0; for (int y = 0; y < CELLS; y++) for (int x = 0; x < CELLS; x++) if (x < BORDER || y < BORDER || x >= CELLS - BORDER || y >= CELLS - BORDER) r[size_t(y * CELLS + x)] = k++; return r; }();
  const auto layers = land.layers();
  for (level--; level >= 0; level--) {
    const Grid g(planet, level); std::vector<TileId> tiles; if (level <= land.top) tiles = all_tiles(planet, level); else { std::set<std::string> seen; for (const TileId& t : all_tiles(planet, level)) for (uint32_t k = 0; k < 4; k++) if (fs::exists(folder + "/" + title({t.planet, t.face, uint8_t(level + 1), t.x * 2 + (k & 1), t.y * 2 + (k >> 1)}))) { tiles.push_back(t); break; } }
    const uint32_t m = 1u << level; const auto number = [&](const Cell& c) { return size_t((c.face * int64_t(m) + c.y / CELLS) * m + c.x / CELLS); }; std::vector<std::vector<float>> rings(size_t(6) * m * m); std::atomic<int64_t> sea = 0;
    const auto of = [&](const TileId& t) { return folder + "/" + title(t); };
    // The inside of each tile, and what its neighbours need of it
#pragma omp parallel for schedule(dynamic, 1)
    for (size_t i = 0; i < tiles.size(); i++) { Tile t; t.id = tiles[i]; std::map<L, std::vector<uint8_t>> filled;
      for (const LayerInfo* l : layers) t.raw<unsigned char>(l->id), filled[l->id].assign(size_t(AREA), 0);
      for (uint32_t k = 0; k < 4; k++) { const std::string path = of({t.id.planet, t.id.face, uint8_t(level + 1), t.id.x * 2 + (k & 1), t.id.y * 2 + (k >> 1)}); if (!fs::exists(path)) continue; const Tile fine = Tile::read(path); const int x0 = int(k & 1) * CELLS / 2, y0 = int(k >> 1) * CELLS / 2;
        for (const LayerInfo* l : layers) { if (!fine.has(l->id)) continue; const bool kind = is_kind(l->name); auto& yes = filled[l->id];
          for (int y = 0; y < CELLS / 2; y++) for (int x = 0; x < CELLS / 2; x++) { double v[4]; for (int q = 0; q < 4; q++) v[q] = fine.get(l->id, Tile::at(2 * x + (q & 1), 2 * y + (q >> 1)));
            double mean = (v[0] + v[1] + v[2] + v[3]) / 4; if (kind) { int most = 0; for (int a = 0; a < 4; a++) { int same = 0; for (int b = 0; b < 4; b++) same += v[a] == v[b]; if (same > most || (same == most && v[a] < mean)) most = same, mean = v[a]; } }
            const int c = Tile::at(x0 + x, y0 + y); put(t, *l, c, mean), yes[size_t(c)] = 1; } } }
      auto& mine = rings[number({t.id.face, int64_t(t.id.x) * CELLS, int64_t(t.id.y) * CELLS})]; mine.resize(size_t(RING) * layers.size());
      for (size_t n = 0; n < layers.size(); n++) { const auto& yes = filled[layers[n]->id]; lay(t, land, g, layers[n], [&](int x, int y, int c) { return x >= 0 && y >= 0 && x < CELLS && y < CELLS && !yes[size_t(c)]; }); for (int y = 0; y < CELLS; y++) for (int x = 0; x < CELLS; x++) if (const int r = ring[size_t(y * CELLS + x)]; r >= 0) mine[n * RING + size_t(r)] = float(t.get(layers[n]->id, Tile::at(x, y))); }
      t.write(of(t.id) + ".part"); }
#pragma omp parallel for schedule(dynamic, 1)
    for (size_t i = 0; i < tiles.size(); i++) { const std::string path = of(tiles[i]); Tile t = Tile::read(path + ".part"); fs::remove(path + ".part");
      for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < CELLS + BORDER; x++) { if (x >= 0 && y >= 0 && x < CELLS && y < CELLS) continue; const Cell c = cell_of(g, t.id, x, y); const auto& r = rings[number(c)]; const int at = ring[size_t(c.y % CELLS * CELLS + c.x % CELLS)];
        for (size_t n = 0; n < layers.size(); n++) put(t, *layers[n], Tile::at(x, y), r.empty() ? land.at(layers[n], level, c) : r[n * RING + size_t(at)]); }
      if (t.has(L::water) && open_sea(t)) t = only_sea(t), sea++;
      write(t, folder);
    }
    report.say(level, tiles.size(), sea, "");
  }
}

int main(int argc, char** argv) try {
  const std::string what = argc > 1 ? argv[1] : "";
  if (what == "whole" && argc == 6) {
    const Planet planet = planet_of(argv[3]); const int level = atoi(argv[4]); const std::string folder = argv[5]; fs::create_directories(folder); const Land land(argv[2], planet, level); const Grid g(planet, level); const auto tiles = all_tiles(planet, level); const auto layers = land.layers(); std::atomic<int64_t> sea = 0;
#pragma omp parallel for schedule(dynamic, 4)
    for (size_t i = 0; i < tiles.size(); i++) { Tile t; t.id = tiles[i]; const auto every = [](int, int, int) { return true; }; const bool wet = std::ranges::count(layers, &info(L::water)); lay(t, land, g, &info(L::ground), every); const bool only = wet && open_sea(t); sea += only; for (const LayerInfo* l : layers) if (l->id != L::ground && (!only || l->id == L::water)) lay(t, land, g, l, every); write(t, folder); }
    return report.say(level, tiles.size(), sea, ", " + std::to_string(layers.size()) + " layers"), wider(land, planet, level, folder), 0;
  }
  if (what == "piece" && argc == 11) {
    const Planet planet = planet_of(argv[3]); Piece p(argv[2], planet, atoi(argv[4]), {atoi(argv[5]), atoll(argv[6]), atoll(argv[7])}, atoi(argv[8])); const float me = float(atof(argv[9])); const std::string folder = argv[10]; fs::create_directories(folder); const Grid& g = p.grid; const Floats own = p.in("piece");
    std::set<std::tuple<int, int64_t, int64_t>> found; std::unordered_map<int64_t, int64_t> over; std::tuple<int, int64_t, int64_t> last{-1, 0, 0};  // over: my cells on other faces of the cube
    for (int64_t i = 0; i < p.cells; i++) { if (own[size_t(i)] != me || p.part[size_t(i)] == NOTHING) continue; const Cell c = g.cell(p.at(i)); if (c.face != p.corner.face) over[p.at(i)] = i;
      const int64_t x = c.x % CELLS, y = c.y % CELLS; if (std::tuple t{c.face, c.x / CELLS, c.y / CELLS}; t != last) found.insert(last = t);
      if (x < BORDER || y < BORDER || x >= CELLS - BORDER || y >= CELLS - BORDER) for (int k = 0; k < 8; k++) { const Cell d = wrap(g.n, {c.face, c.x + Grid::DX[k] * BORDER, c.y + Grid::DY[k] * BORDER}); found.insert({d.face, d.x / CELLS, d.y / CELLS}); } }
    std::vector<std::pair<const LayerInfo*, const Floats*>> layers; for (auto& i : LAYERS) if (taken(i) && p.has(i.name)) layers.push_back({&i, &p.in(i.name)}); const std::vector tiles(found.begin(), found.end()); std::atomic<int64_t> cells = 0;
#pragma omp parallel for schedule(dynamic, 1)
    for (size_t n = 0; n < tiles.size(); n++) { const auto [f, tx, ty] = tiles[n]; Tile t; t.id = {uint8_t(planet), uint8_t(f), uint8_t(g.level), uint32_t(tx), uint32_t(ty)}; std::vector<int64_t> from(size_t(AREA), -1); int64_t many = 0, inside = 0;
      for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < CELLS + BORDER; x++) { const Cell c = cell_of(g, t.id, x, y); int64_t i = -1; if (c.face == p.corner.face) { const int64_t u = c.x - p.corner.x, v = c.y - p.corner.y; if (u >= 0 && v >= 0 && u < p.side && v < p.side) i = v * p.side + u; } else if (const auto o = over.find(g.index(c)); o != over.end()) i = o->second;
        if (i >= 0 && own[size_t(i)] == me && p.part[size_t(i)] != NOTHING) from[size_t(Tile::at(x, y))] = i, many++, inside += x >= 0 && y >= 0 && x < CELLS && y < CELLS; }
      if (!many) continue;
      cells += inside; for (int c = 0; c < AREA; c++) t.set(L::known, c, from[size_t(c)] >= 0);
      for (auto [l, v] : layers) { t.raw<unsigned char>(l->id); for (int c = 0; c < AREA; c++) if (from[size_t(c)] >= 0) put(t, *l, c, (*v)[size_t(from[size_t(c)])]);
        }
      t.write(folder + "/" + title(t.id)); }
    return report.say(g.level, tiles.size(), 0, ", " + std::to_string(cells) + " cells of this piece, " + std::to_string(layers.size()) + " layers"), 0;
  }
  if (what == "join" && argc == 7) {
    const Planet planet = planet_of(argv[3]); const int level = atoi(argv[4]); const std::string folder = argv[6]; fs::create_directories(folder); const Land land(argv[2], planet, level - 1); const Grid g(planet, level); std::map<std::string, std::vector<int>> parts; std::atomic<int64_t> twice = 0, gaps = 0;
    for (auto& piece : fs::directory_iterator(argv[5])) for (auto& t : fs::directory_iterator(piece.path())) parts[t.path().filename()].push_back(std::stoi(piece.path().filename())); 
    std::vector<std::pair<std::string, std::vector<int>>> list(parts.begin(), parts.end()); for (auto& [name, from] : list) std::ranges::sort(from);
#pragma omp parallel for schedule(dynamic, 1)
    for (size_t i = 0; i < list.size(); i++) { Tile t; std::vector<uint8_t> have(static_cast<size_t>(AREA)); std::vector<const LayerInfo*> layers = land.layers(); const auto inside = [](int c) { const int x = c % SIDE - BORDER, y = c / SIDE - BORDER; return x >= 0 && y >= 0 && x < CELLS && y < CELLS; };
      for (const int n : list[i].second) { const Tile q = Tile::read(std::string(argv[5]) + "/" + std::to_string(n) + "/" + list[i].first); t.id = q.id; std::vector<int> cells; for (int c = 0; c < AREA; c++) if (q.get(L::known, c) > 0.5) { if (have[size_t(c)]) twice += inside(c); else have[size_t(c)] = 1, cells.push_back(c); }
        for (const L l : q.layers()) if (l != L::known) { const size_t bytes = size_t(STORED_BYTES[int(info(l).type)]); auto* to = t.raw<unsigned char>(l); const auto* from = q.raw<unsigned char>(l); for (const int c : cells) std::copy_n(from + size_t(c) * bytes, bytes, to + size_t(c) * bytes); if (std::ranges::count(layers, &info(l)) == 0) layers.push_back(&info(l)); } }
      for (const LayerInfo* l : land.layers()) lay(t, land, g, l, [&](int, int, int c) { return !have[size_t(c)]; });
      for (int c = 0; c < AREA; c++) gaps += !have[size_t(c)] && inside(c) && t.get(L::ground, c) > 0;
      write(t, folder); }
    return report.say(level, list.size(), 0, ", " + std::to_string(twice) + " cells that two pieces hold, " + std::to_string(gaps) + " land cells that nobody holds"), wider(land, planet, level, folder), 0;
  }
  return fprintf(stderr, "usage: tiles whole <data> <planet> <level> <folder> | piece <data> <planet> <level> <face> <x> <y> <bits> <piece> <folder> | join <data> <planet> <level> <folder of folders> <folder>\n"), 2;
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
