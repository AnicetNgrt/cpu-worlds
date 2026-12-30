// The land of one planet at any place and scale. A tile comes from the first that has it: the folder of stored tiles,
// refine() of its parent, or the fields of the World. Safe to use from many threads.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <unordered_map>
#include "../refine/refine.hpp"
#include "../refine/streams.hpp"
#include "../state/world.hpp"
namespace cw {
struct Node {
  Tile tile; std::vector<float> top; std::vector<uint8_t> wet;  // top: ground, ice, snow and water, above tile.base
};
struct Spot { int face; double x, y; };  // place on a face in cells of one level, cell middles at .0

class Land {
 public:
  const Planet planet; const double radius; int finest;
  // `data` and `tiles` may be empty. `level` is the level of the World.
  Land(Planet p, const std::string& data, int level, const std::string& tiles) : planet(p), radius(RADIUS[p]), finest(0) {
    if (!data.empty()) {
      if (!std::filesystem::exists(data + "/" + NAME[p] + "/" + std::to_string(level) + "/ground.f32")) throw std::runtime_error("no ground in " + data);
      world = std::make_unique<World>(data, p, level);
      for (auto& l : LAYERS) if (world->has(l.name)) fields.push_back({l.id, world->field(l.name)});
      for (const char* name : {"receiver", "discharge", "runoff"}) if (world->has(name)) world->field(name);  // opened now, because opening is not safe from many threads
    }
    if (!tiles.empty()) for (auto& e : std::filesystem::directory_iterator(tiles)) {
      std::string name = e.path().filename(); unsigned f, l, x, y; size_t cut = name.find('-');
      if (cut != std::string::npos && name.substr(0, cut) == NAME[p] && sscanf(name.c_str() + cut, "-%u-%u-%u-%u.tile", &f, &l, &x, &y) == 4) stored[key({p, uint8_t(f), uint8_t(l), x, y})] = e.path();
    }
    while (cell(finest) > 0.25) finest++;
  }
  double cell(int level) const { return radius * 1.57079632679489661923 / (256.0 * double(1u << level)); }
  int level_for(double size) const { return std::clamp(int(std::ceil(std::log2(cell(0) / std::max(size, 0.01)))), 0, finest); }  // cells no larger than `size`

  const Node& node(TileId id) {
    uint64_t k = key(id); thread_local std::array<std::pair<uint64_t, const Node*>, 64> last{}; auto& l = last[(k * 0x9e3779b97f4a7c15ull) >> 58];
    if (l.second && l.first == k) return *l.second;
    Slot* s; { Shard& h = shards[(k * 0x9e3779b97f4a7c15ull) >> 56]; std::lock_guard g(h.lock); auto& p = h.map[k]; if (!p) p = std::make_unique<Slot>(); s = p.get(); }
    std::call_once(s->once, [&] { make(id, s->node); });
    l = {k, &s->node}; return s->node;
  }
  Spot spot(V3 d, int level) const { FacePoint p = locate(d); double n = 256.0 * double(1u << level); return {p.face, (p.a + 1) * n / 2 - 0.5, (p.b + 1) * n / 2 - 0.5}; }
  // The tile under a spot and the cell in it: x and y in -0.5 .. 255.5.
  const Node& under(const Spot& s, int level, double& x, double& y) {
    int64_t n = int64_t(256) << level, cx = std::clamp(int64_t(std::floor(s.x + 0.5)), int64_t(0), n - 1), cy = std::clamp(int64_t(std::floor(s.y + 0.5)), int64_t(0), n - 1);
    x = s.x - double(cx & ~255), y = s.y - double(cy & ~255);
    return node({uint8_t(planet), uint8_t(s.face), uint8_t(level), uint32_t(cx >> 8), uint32_t(cy >> 8)});
  }
  double top(V3 d, int level) {  // metres above the radius, straight lines between cell middles
    double x, y; const Node& n = under(spot(d, level), level, x, y);
    double fx = std::floor(x), fy = std::floor(y); x -= fx, y -= fy; const float* p = n.top.data() + Tile::at(int(fx), int(fy));
    return n.tile.base + (1 - y) * ((1 - x) * p[0] + x * p[1]) + y * ((1 - x) * p[SIDE] + x * p[SIDE + 1]);
  }
  bool wet(V3 d, int level) {  // the shore runs where half of the four cells around are water
    double x, y; const Node& n = under(spot(d, level), level, x, y);
    double fx = std::floor(x), fy = std::floor(y); x -= fx, y -= fy; const uint8_t* p = n.wet.data() + Tile::at(int(fx), int(fy));
    return (1 - y) * ((1 - x) * p[0] + x * p[1]) + y * ((1 - x) * p[SIDE] + x * p[SIDE + 1]) > 0.5;
  }
  size_t made() const { return count; }

 private:
  struct Slot { std::once_flag once; Node node; };
  struct Shard { std::mutex lock; std::unordered_map<uint64_t, std::unique_ptr<Slot>> map; };
  std::array<Shard, 256> shards; std::unordered_map<uint64_t, std::string> stored; std::atomic<size_t> count = 0;
  std::unique_ptr<World> world; std::vector<std::pair<L, std::span<float>>> fields;
  static uint64_t key(TileId i) { return uint64_t(i.face) << 58 | uint64_t(i.level) << 52 | uint64_t(i.x) << 26 | i.y; }

  void make(TileId id, Node& n) {
    count++;
    if (auto it = stored.find(key(id)); it != stored.end()) n.tile = Tile::read(it->second);
    else if (world && id.level <= world->grid.level) cut(id, n.tile);
    else if (id.level) n.tile = refine(node(id.parent()).tile, id.x & 1, id.y & 1);
    else n.tile.id = id, n.tile.raw<float>(L::ground);  // nothing known here: a smooth ball
    const Tile& t = n.tile; const float *ground = t.raw<float>(L::ground), *water = t.raw<float>(L::water), *ice = t.raw<float>(L::ice); bool snow = t.has(L::snow);
    n.top.resize(AREA); n.wet.resize(AREA);
    for (int i = 0; i < AREA; i++) {
      n.top[i] = ground[i] + (ice ? ice[i] : 0) + (snow ? float(t.get(L::snow, i)) : 0);
      if (water && water[i] > 0) n.top[i] += water[i], n.wet[i] = 1;
    }
  }
  void cut(TileId id, Tile& t) {  // the mean of the World's cells under each cell; for numbers that name a thing, the middle one
    const Grid& g = world->grid; const int s = g.level - id.level, k = 1 << s; const int64_t n = int64_t(256) << id.level; t.id = id;
    for (auto& [l, f] : fields) {
      bool name = l == L::rock || l == L::plant || l == L::cause || l == L::cause2 || l == L::crack_direction;
      for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < CELLS + BORDER; x++) {
        Cell c = wrap(n, {id.face, int64_t(id.x) * CELLS + x, int64_t(id.y) * CELLS + y}); double v = 0;
        if (name) v = f[g.index({c.face, c.x * k + k / 2, c.y * k + k / 2})];
        else { for (int j = 0; j < k; j++) for (int i = 0; i < k; i++) v += f[g.index({c.face, c.x * k + i, c.y * k + j})]; v /= double(k) * k; }
        t.set(l, Tile::at(x, y), v);
      }
    }
    if (planet == PELAGOS && !s) {  // as state/pack.cpp does
      std::vector<int64_t> from(AREA); for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < CELLS + BORDER; x++) from[Tile::at(x, y)] = g.index(wrap(n, {id.face, int64_t(id.x) * CELLS + x, int64_t(id.y) * CELLS + y}));
      t.base = std::floor(*std::min_element(t.raw<float>(L::ground), t.raw<float>(L::ground) + AREA)); for (int i = 0; i < AREA; i++) t.raw<float>(L::ground)[i] -= float(t.base);
      add_streams(*world, from, 11.7, t);
    }
    if ((planet == PELAGOS || planet == EARTH) && !t.has(L::water)) {  // the sea stands at 0 until the World knows its water
      const float* ground = t.raw<float>(L::ground); std::vector<float> deep(AREA); for (int i = 0; i < AREA; i++) deep[i] = std::max(0.f, -ground[i] - float(t.base));
      memcpy(t.raw<float>(L::water), deep.data(), AREA * 4);
    }
  }
};
}  // namespace cw
