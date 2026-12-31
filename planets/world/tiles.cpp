// Lays fields of a World out as cause tiles (contracts/ready-tiles.md), of this level and of all wider ones: tiles <data> <planet> <level> <folder> <field>...
// A layer is a field of the same name (state/layers.def). Wider tiles hold the means of the finer cells; a field that only a coarser level has begins there. A tile of open sea holds only ground and water.
// `known` is 1: the whole world is made, no older land shows through.
#include <atomic>
#include <chrono>
#include "piece.hpp"
using namespace cw;
constexpr double FINE = 128;  // steps in a metre, for layers stored as floats, so that they pack well
int main(int argc, char** argv) try {
  if (argc < 6) return fprintf(stderr, "usage: tiles <data> <planet> <level> <folder> <field>...\n"), 2;
  int planet = 0; while (planet < PLANETS && std::string(argv[2]) != NAME[planet]) planet++; if (planet == PLANETS) throw std::runtime_error(std::string("no planet ") + argv[2]);
  const auto start = std::chrono::steady_clock::now(); const int finest = atoi(argv[3]); const std::string out = argv[4]; std::filesystem::create_directories(out);
  struct Layer { const LayerInfo* info; std::vector<float> own; std::span<const float> v; }; std::map<std::string, Layer> layers; std::string left;
  std::vector<std::unique_ptr<World>> worlds;  // the fields stay open until the end
  for (int level = finest; level >= 0; level--) {
    World& w = *worlds.emplace_back(std::make_unique<World>(argv[1], Planet(planet), level)); const Grid& g = w.grid; const int64_t count = g.n / CELLS; std::atomic<int64_t> sea = 0, bad = 0, bytes = 0;
    for (auto& [name, l] : layers) { std::vector<float> wide(size_t(g.cells)); shrink(Grid(Planet(planet), level + 1), l.v, g, wide, is_kind(name)); l.own = std::move(wide), l.v = l.own; }
    for (int k = 5; k < argc; k++) { const std::string name = argv[k]; const auto l = std::find_if(std::begin(LAYERS), std::end(LAYERS), [&](auto& i) { return name == i.name; }); if (l == std::end(LAYERS)) throw std::runtime_error("layers.def has no " + name); if (!layers.count(name) && w.has(name)) layers[name] = {l, {}, w.field(name)}; }
    if (!layers.count("ground")) throw std::runtime_error("the World must have ground at the finest level");
    const bool wet = layers.count("water"); const auto ground = layers["ground"].v;
#pragma omp parallel for schedule(dynamic, 4)
    for (int64_t i = 0; i < 6 * count * count; i++) {
      Tile t; t.id = {uint8_t(planet), uint8_t(i / count / count), uint8_t(level), uint32_t(i % count), uint32_t(i / count % count)}; std::vector<int64_t> cell(size_t(AREA), 0); bool land = !wet;
      for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < CELLS + BORDER; x++) { const int64_t c = g.index(wrap(g.n, {t.id.face, int64_t(t.id.x) * CELLS + x, int64_t(t.id.y) * CELLS + y})); cell[size_t(Tile::at(x, y))] = c, land |= ground[size_t(c)] > 0; }
      for (auto& [name, l] : layers) { const L id = l.info->id; if (!land && id != L::ground && id != L::water) continue;
        t.raw<unsigned char>(id); for (int c = 0; c < AREA; c++) { const double v = l.v[size_t(cell[size_t(c)])]; if (!std::isfinite(v)) bad++; t.set(id, c, l.info->type == Stored::f32 ? std::round(v * FINE) / FINE : v); } }
      for (int c = 0; c < AREA; c++) t.set(L::known, c, 1);
      const std::string path = out + "/" + NAME[planet] + "-" + std::to_string(t.id.face) + "-" + std::to_string(t.id.level) + "-" + std::to_string(t.id.x) + "-" + std::to_string(t.id.y) + ".tile"; t.write(path); sea += !land, bytes += int64_t(std::filesystem::file_size(path));
    }
    if (bad) throw std::runtime_error(std::to_string(bad) + " values are not numbers");
    printf("%lld tiles of level %d, %lld of them open sea, %zu layers, %.2f GB, %.0f s so far\n", (long long)(6 * count * count), level, (long long)sea, layers.size(), double(bytes) / 1e9, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()); fflush(stdout);
  }
  for (int k = 5; k < argc; k++) if (!layers.count(argv[k])) left += std::string(" ") + argv[k];
  return left.empty() ? 0 : (printf("no law has made:%s\n", left.c_str()), 0);
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
