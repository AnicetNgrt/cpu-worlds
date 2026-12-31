// Checks a folder of stored tiles against each other: stored <folder>
// Not one number that is none; a border equals the neighbour's cells bit for bit, over the edges of the cube too; a coarse cell is the mean of its four finer ones; what is missing in a fine tile is there in a wider one.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include "../state/tile.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc != 2) return fprintf(stderr, "usage: stored <folder>\n"), 2;
  std::map<std::array<uint32_t, 5>, Tile> tiles; std::vector<std::string> paths; const auto key = [](const TileId& t) { return std::array<uint32_t, 5>{t.planet, t.level, t.face, t.x, t.y}; };
  for (auto& e : std::filesystem::directory_iterator(argv[1])) if (e.path().extension() == ".tile") paths.push_back(e.path());
#pragma omp parallel for schedule(dynamic)
  for (size_t i = 0; i < paths.size(); i++) { Tile t = Tile::read(paths[i]);
#pragma omp critical
    tiles[key(t.id)] = std::move(t); }
  std::vector<const Tile*> all; for (auto& [k, t] : tiles) all.push_back(&t);
  int64_t none = 0, compared = 0, border = 0, corners = 0, averaged = 0, orphans = 0; std::map<L, double> off;  // off: worst difference from the mean of four, in stored steps
#pragma omp parallel for schedule(dynamic) reduction(+ : none, compared, border, corners, averaged, orphans)
  for (size_t i = 0; i < all.size(); i++) { const Tile& t = *all[i]; const int64_t n = int64_t(CELLS) << t.id.level;
    for (const L l : t.layers()) for (int k = 0; k < AREA; k++) none += !std::isfinite(t.get(l, k));
    for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < CELLS + BORDER; x++) { if (x >= 0 && y >= 0 && x < CELLS && y < CELLS) continue;
      const Cell at{t.id.face, int64_t(t.id.x) * CELLS + x, int64_t(t.id.y) * CELLS + y}; if ((at.x < 0 || at.x >= n) && (at.y < 0 || at.y >= n)) { corners++; continue; }
      const Cell c = wrap(n, at); const auto to = tiles.find({t.id.planet, t.id.level, uint32_t(c.face), uint32_t(c.x / CELLS), uint32_t(c.y / CELLS)}); if (to == tiles.end()) continue; const Tile& o = to->second; const int k = Tile::at(x, y), j = Tile::at(int(c.x % CELLS), int(c.y % CELLS));
      for (const L l : t.layers()) if (o.has(l)) compared++, border += l == L::ground ? t.height(k) != o.height(j) : t.get(l, k) != o.get(l, j); }
    if (const auto up = tiles.find(key(t.id.parent())); up != tiles.end()) for (const L l : t.layers()) orphans += !up->second.has(l);
    const Tile* four[4]; bool whole = true; for (uint32_t k = 0; k < 4; k++) { const auto c = tiles.find({t.id.planet, t.id.level + 1u, t.id.face, t.id.x * 2 + k % 2, t.id.y * 2 + k / 2}); whole &= c != tiles.end(); if (whole) four[k] = &c->second; }
    if (whole) for (const L l : t.layers()) if (four[0]->has(l) && std::string(info(l).unit) != "id" && std::string(info(l).unit) != "degrees" && l != L::lake_level) { double worst = 0;
      for (int y = 0; y < CELLS; y++) for (int x = 0; x < CELLS; x++) { const Tile& f = *four[size_t(x >= CELLS / 2) + 2 * size_t(y >= CELLS / 2)]; const int u = 2 * x % CELLS, v = 2 * y % CELLS; double m = 0; for (int k = 0; k < 4; k++) { const int j = Tile::at(u + k % 2, v + k / 2); m += (l == L::ground ? f.height(j) : f.get(l, j)) / 4; }
        worst = std::max(worst, std::fabs(m - (l == L::ground ? t.height(Tile::at(x, y)) : t.get(l, Tile::at(x, y)))) / info(l).scale); averaged++; }
#pragma omp critical
      off[l] = std::max(off[l], worst); }
  }
  int wrong = 0; std::string which; for (auto& [l, worst] : off) if (worst > (info(l).type == Stored::f32 ? 0.0079 : 1.01)) wrong++, which += std::string(" ") + info(l).name + " " + std::to_string(worst);
  printf("%zu tiles: %lld numbers that are none; borders: %lld compared, %lld differ, %lld at corners of the cube have no neighbour; means of four: %lld compared, %d layers off%s; %lld layers without a wider tile\n", tiles.size(), (long long)none, (long long)compared, (long long)border, (long long)corners, (long long)averaged, wrong, which.c_str(), (long long)orphans);
  return tiles.empty() || none || border || wrong || orphans;
}
