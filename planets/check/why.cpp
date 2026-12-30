// The "why" page: click a spot on a picture and read what is there and what made it, at every level from the whole planet down.
// why <planet> <data or -> <level of the World> <tiles or -> <folder of draw> <out folder>
// Reads the .spots files that draw left beside its pictures. Writes one .state file for each; why.py makes the page from them.
// .state: for each level that a picture needs, the cells it needs with all their layers. Little-endian:
//   u32 pixels, u32 layers, u32 levels, u32 numbers of the layers; then for each level: u32 level, u32 cells, i32 cell of each pixel (-1 none), f32 cells x layers
#include <cstring>
#include "land.hpp"
using namespace cw;
int main(int argc, char** argv) {
  int planet = 0; while (argc == 7 && planet < PLANETS && strcmp(NAME[planet], argv[1])) planet++;
  if (argc != 7 || planet == PLANETS) return fprintf(stderr, "usage: see the top of why.cpp\n"), 2;
  auto folder = [&](int i) { return strcmp(argv[i], "-") ? std::string(argv[i]) : std::string(); }; Land land(Planet(planet), folder(2), atoi(argv[3]), folder(4)); std::filesystem::create_directories(argv[6]);
  struct Place { double x, y, z; float height; int32_t level; };
  for (auto& e : std::filesystem::directory_iterator(argv[5])) if (e.path().extension() == ".spots") {
    std::vector<Place> places(std::filesystem::file_size(e.path()) / sizeof(Place)); FILE* f = fopen(e.path().c_str(), "rb"); if (!f || fread(places.data(), sizeof(Place), places.size(), f) != places.size()) return 1; fclose(f);
    int deepest = -1; for (auto& p : places) deepest = std::max(deepest, p.level); if (deepest < 0) continue;
    std::vector<const LayerInfo*> seen; for (auto& l : LAYERS) for (auto& q : places) if (q.level >= 0) { double x, y; if (land.under(land.spot({q.x, q.y, q.z}, q.level), q.level, x, y).tile.has(l.id)) { seen.push_back(&l); break; } }
    std::vector<char> out; auto put = [&](const void* p, size_t n) { out.insert(out.end(), static_cast<const char*>(p), static_cast<const char*>(p) + n); }; auto number = [&](uint32_t v) { put(&v, 4); };
    number(uint32_t(places.size())), number(uint32_t(seen.size())), number(uint32_t(deepest + 1)); for (auto* l : seen) number(uint32_t(l->id));
    for (int level = 0; level <= deepest; level++) {
      std::unordered_map<uint64_t, int32_t> known; std::vector<int32_t> cell(places.size(), -1); std::vector<float> values;
      for (size_t i = 0; i < places.size(); i++) if (auto& p = places[i]; p.level >= level) {
        double x, y; const Spot s = land.spot({p.x, p.y, p.z}, level); const Node& n = land.under(s, level, x, y); const int c = Tile::at(int(std::floor(x + 0.5)), int(std::floor(y + 0.5)));
        auto [it, fresh] = known.try_emplace(uint64_t(n.tile.id.face) << 60 | uint64_t(uint32_t(int64_t(std::floor(s.x + 0.5)))) << 30 | uint64_t(int64_t(std::floor(s.y + 0.5))), int32_t(known.size())); cell[i] = it->second;
        if (fresh) for (auto* l : seen) {
          float v = n.tile.has(l->id) ? float(l->id == L::ground ? n.tile.height(c) : n.tile.get(l->id, c)) : NAN; uint32_t b; memcpy(&b, &v, 4); b &= 0xfffff000; memcpy(&v, &b, 4); values.push_back(v);  // 1 in 4000 is close enough, and packs small
        }
      }
      number(uint32_t(level)), number(uint32_t(known.size())); put(cell.data(), cell.size() * 4), put(values.data(), values.size() * 4);
    }
    f = fopen((std::string(argv[6]) + "/" + e.path().stem().string() + ".state").c_str(), "wb"); if (!f || fwrite(out.data(), 1, out.size(), f) != out.size()) return 1; fclose(f);
  }
}
