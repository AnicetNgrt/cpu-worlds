// Puts land in squares onto the cube grid as cause tiles (contracts/ready-tiles.md): what the simulations know of the land, before any rule of looks.
// causes <out folder> <latitude> <longitude> <cells across> <cell in m> <folder> [the same five for a finer square inside, ...]
//
// Levels: each square is laid out at the level whose cells are nearest to its own. Every level between and above is the true mean of the finer one, down to the level whose tile is as wide as the widest square.
// Layers: a layer stands in the tiles down to the finest square that has it. A tile without it: read the next wider tile, as for a place without a tile.
// `known`: how far this land counts against older land. Where it is 0, also beyond the square, a cell says nothing.
// Directions turn from the axes of the square to true east and north. Paths of rivers (drains_to, river_x, river_y, river_height) belong to their own grid and stay out.
#include <chrono>
#include <map>
#include <set>
#include "frame.hpp"
#include "layers.hpp"
#include "../state/tile.hpp"
using namespace cw::live; using cw::V3;
constexpr int CELLS = cw::CELLS, EDGE = cw::BORDER; constexpr double FINE = 128;  // FINE: steps in a metre, for layers stored as floats; so they pack to a quarter
struct Window {  // cells of one level on one face, with a margin
  int square, face, level; int64_t x0, y0, w, h; std::vector<float> v;
  std::vector<double> tx, ty;  // tangents of the middles of the columns and rows, for cells on the face itself
  int64_t n() const { return int64_t(CELLS) << level; }
  bool holds(int64_t x, int64_t y) const { return x >= x0 && y >= y0 && x < x0 + w && y < y0 + h; }
  float& at(int64_t x, int64_t y) { return v[size_t((y - y0) * w + x - x0)]; }
};
enum Turn { PLAIN, NEAREST, STILL, EAST, NORTH, ANGLE };  // how a layer is read between cells and averaged: number, kind, level of a lake, part of a vector, line without a head in degrees
Turn turn(const Def& d) {
  if (d.unit == "id") return NEAREST;
  if (d.number == int(cw::L::lake_level)) return STILL;
  if (d.unit == "degrees") return ANGLE;
  return d.name.ends_with("_e") ? EAST : d.name.ends_with("_n") ? NORTH : PLAIN;
}
float mean(const float* c, Turn how) {
  if (how == NEAREST) { int most = 0; float o = 0; for (int i = 0; i < 4; i++) { int same = 0; for (int j = 0; j < 4; j++) same += c[j] == c[i]; if (same > most) most = same, o = c[i]; } return o; }
  if (how == STILL) { float o = 0; int many = 0; for (int i = 0; i < 4; i++) if (c[i] > 0) o += c[i], many++; return many ? o / float(many) : 0; }
  if (how == ANGLE) { double x = 0, y = 0; for (int i = 0; i < 4; i++) x += std::cos(c[i] * M_PI / 90), y += std::sin(c[i] * M_PI / 90); const double a = std::atan2(y, x) * 90 / M_PI; return float(a < 0 ? a + 180 : a); }
  return (c[0] + c[1] + c[2] + c[3]) / 4;
}
int main(int argc, char** argv) try {
  if (argc < 7 || (argc - 2) % 5) return fprintf(stderr, "usage: causes <out folder> <latitude> <longitude> <cells> <cell in m> <folder> [...]\n"), 2;
  const auto start = std::chrono::steady_clock::now(); const std::string out = argv[1]; std::filesystem::create_directories(out);
  std::vector<Square> list; std::vector<std::string> folders; for (int k = 0; k < (argc - 2) / 5; k++) { char** a = argv + 2 + 5 * k; list.push_back(square(atof(a[0]), atof(a[1]), atoi(a[2]), atof(a[3]))), folders.push_back(a[4]); }
  const double whole = RADIUS * M_PI / 2 / CELLS; std::vector<int> level; std::vector<size_t> fine(list.size());  // fine: the squares, finest first
  for (const auto& s : list) level.push_back(int(std::lround(std::log2(whole / s.cell))));
  for (size_t k = 0; k < fine.size(); k++) fine[k] = k;
  std::ranges::stable_sort(fine, [&](size_t a, size_t b) { return list[a].cell < list[b].cell; });
  const int least = int(std::ceil(std::log2(whole * CELLS / (list[fine.back()].n * list[fine.back()].cell)) - 1e-9));
  // The windows of each square: from its own level to the next wider square's, over all tiles of that level that it touches.
  std::map<int, std::vector<Window>, std::greater<>> levels;
  for (const size_t k : fine) {
    const Square& s = list[k]; int until = least; for (const size_t j : fine) if (level[j] < level[k]) until = std::max(until, level[j]);
    struct Range { int64_t x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1; }; std::map<int, Range> faces; const int64_t tiles = int64_t(1) << until;
    for (int y = 0; y <= 256; y++) for (int x = 0; x <= 256; x++) {
      double p[3]; s.point(x * s.n / 256. - .5, y * s.n / 256. - .5, p); const auto q = cw::locate(cw::unit(from_game({p[0], p[1], p[2]}))); auto& r = faces[q.face];
      const int64_t a = std::clamp(int64_t((q.a + 1) / 2 * double(tiles)), int64_t(0), tiles - 1), b = std::clamp(int64_t((q.b + 1) / 2 * double(tiles)), int64_t(0), tiles - 1); r.x0 = std::min(r.x0, a), r.x1 = std::max(r.x1, a), r.y0 = std::min(r.y0, b), r.y1 = std::max(r.y1, b);
    }
    for (const auto& [face, r] : faces) for (int l = level[k]; l > until || l == least; l--) { if (l < least) break;
      const int64_t t = int64_t(CELLS) << (l - until), m = int64_t(EDGE) << (l - until); levels[l].push_back({int(k), face, l, r.x0 * t - m, r.y0 * t - m, (r.x1 - r.x0 + 1) * t + 2 * m, (r.y1 - r.y0 + 1) * t + 2 * m, {}, {}, {}}); }
  }
  for (auto& [l, windows] : levels) for (Window& w : windows) {
    const auto tangents = [&](int64_t from, int64_t count) { std::vector<double> t; for (int64_t i = from; i < from + count; i++) t.push_back(std::tan(M_PI / 4 * ((2 * i + 1) / double(w.n()) - 1))); return t; };
    w.tx = tangents(w.x0, w.w), w.ty = tangents(w.y0, w.h);
  }
  const auto place_of = [&](const Window& w, int64_t x, int64_t y) {
    if (w.holds(x, y) && x >= 0 && y >= 0 && x < w.n() && y < w.n()) return cw::live::to_game(cw::unit(cw::FACE_N[w.face] + cw::FACE_U[w.face] * w.tx[size_t(x - w.x0)] + cw::FACE_V[w.face] * w.ty[size_t(y - w.y0)]));
    return cw::live::to_game(cw::cell_direction(w.n(), cw::wrap(w.n(), {w.face, x, y}))); };
  std::map<std::array<int64_t, 4>, cw::Tile> tiles; Layers ground = read_layer(list, folders, int(cw::L::ground)), water = read_layer(list, folders, int(cw::L::water)), share(list.size()), height(list.size());
  for (size_t k = 0; k < list.size(); k++) if (!water[k].empty() && ground[k].size() == water[k].size()) { auto still = water[k]; for (size_t i = 0; i < still.size(); i++) if (ground[k][i] + still[i] < 0.01f) still[i] = 0; lakes(ground[k], still, side(still), share[k], height[k]); }  // the sea is no lake
  std::vector<int> numbers{int(cw::L::water)}; numbers.insert(numbers.end(), std::begin(CARRIED), std::end(CARRIED));  // the game draws the sea itself, so the sheet does without water; makers of tiles need it
  for (const int number : numbers) {
    const Def& d = def(number); const Turn how = turn(d); Layers all, other;
    if (number == int(cw::L::known)) { all.resize(list.size()); const size_t k = fine.back(); if (!ground[k].empty()) all[k] = known(ground[k], side(ground[k]), list[k].n * list[k].cell / side(ground[k]), std::min(side(ground[k]), 256)); }
    else all = number == int(cw::L::ground) ? ground : number == int(cw::L::water) ? water : number == int(cw::L::lake) ? share : number == int(cw::L::lake_level) ? height : read_layer(list, folders, number);
    if (how == EAST || how == NORTH) other = read_layer(list, folders, ::number(std::string(d.name.substr(0, d.name.size() - 1)) + (how == EAST ? "n" : "e")));
    int first = -1; for (const size_t k : fine) if (!all[k].empty()) { first = level[k]; break; } if (first < 0) continue;
    const double steps = d.type == "u8" ? 255 : d.type == "i8" ? 127 : d.type == "u16" ? 65535 : 32767; const bool free = d.type == "f32"; const float high = free ? 1e30f : float(steps * d.scale + d.offset), low = free ? -1e30f : d.type[0] == 'u' ? float(d.offset) : float(-(steps + 1) * d.scale + d.offset);  // what a tile can hold: cut before the means, not after
    const auto sample = [&](V3 p) -> float {  // from the finest square that holds this place and has the layer; beyond all of them the widest one's edge
      size_t from = list.size(); double at[2]{};
      for (const size_t k : fine) { if (all[k].empty()) continue; const Square& s = list[k]; from = k; at[0] = at[1] = 0; const double c[3] = {p.x * RADIUS, p.y * RADIUS, p.z * RADIUS}; for (int i = 0; i < 3; i++) at[0] += c[i] * s.e[size_t(i)], at[1] += c[i] * s.f[size_t(i)]; if (std::max(std::fabs(at[0]), std::fabs(at[1])) <= s.n * s.cell / 2) break; }
      const Square& s = list[from]; const auto& v = all[from]; const int m = side(v); const double cell = s.n * s.cell / m, a = std::clamp(at[0] / cell + .5 * m - .5, -.5, m - .5), b = std::clamp(at[1] / cell + .5 * m - .5, -.5, m - .5);
      if (number == int(cw::L::known) && std::max(std::fabs(at[0]), std::fabs(at[1])) > s.n * s.cell / 2) return 0;
      const auto nearest = [&] { return v[size_t(std::clamp(int(std::lround(b)), 0, m - 1)) * m + std::clamp(int(std::lround(a)), 0, m - 1)]; };
      if (how == NEAREST || how == STILL) return nearest();
      if (how == PLAIN) return float(between(v, m, a, b));
      const V3 e{s.e[0], s.e[1], s.e[2]}, f{s.f[0], s.f[1], s.f[2]}, east = cw::unit(cw::cross(AXIS, p)), north = cw::cross(p, east);
      if (how == ANGLE) { const double t = nearest() * M_PI / 180; const V3 q = e * std::cos(t) + f * std::sin(t); const double o = std::atan2(cw::dot(q, north), cw::dot(q, east)) * 180 / M_PI; return float(o < 0 ? o + 180 : o); }
      const double g = between(v, m, a, b), h = between(other[from], m, a, b); const V3 q = how == EAST ? e * g + f * h : e * h + f * g; return float(cw::dot(q, how == EAST ? east : north));
    };
    for (auto& [l, windows] : levels) { if (l > first) continue;
      for (Window& w : windows) { w.v.resize(size_t(w.w * w.h)); const auto finer = levels.find(l + 1);
#pragma omp parallel for schedule(dynamic, 16)
        for (int64_t y = w.y0; y < w.y0 + w.h; y++) for (int64_t x = w.x0; x < w.x0 + w.w; x++) {
          bool made = false;
          if (finer != levels.end() && l < first) for (Window& g : finer->second) if (g.face == w.face && g.holds(2 * x, 2 * y) && g.holds(2 * x + 1, 2 * y + 1)) { const float c[4] = {g.at(2 * x, 2 * y), g.at(2 * x + 1, 2 * y), g.at(2 * x, 2 * y + 1), g.at(2 * x + 1, 2 * y + 1)}; w.at(x, y) = mean(c, how), made = true; break; }
          if (!made) w.at(x, y) = std::clamp(sample(place_of(w, x, y)), low, high);
        }
      }
    }
    std::vector<std::pair<cw::Tile*, Window*>> fresh;
    for (auto& [l, windows] : levels) if (l <= first) for (Window& w : windows)
      for (int64_t ty = std::max(int64_t(0), (w.y0 + CELLS - 1) / CELLS); (ty + 1) * CELLS + EDGE <= w.y0 + w.h; ty++) for (int64_t tx = std::max(int64_t(0), (w.x0 + CELLS - 1) / CELLS); (tx + 1) * CELLS + EDGE <= w.x0 + w.w; tx++) {
        if (tx * CELLS - EDGE < w.x0 || ty * CELLS - EDGE < w.y0) continue;
        auto& t = tiles[{l, w.face, tx, ty}]; if (t.has(cw::L(number))) continue;
        t.id = {cw::PELAGOS, uint8_t(w.face), uint8_t(l), uint32_t(tx), uint32_t(ty)}, t.raw<char>(cw::L(number)), fresh.push_back({&t, &w});
      }
#pragma omp parallel for schedule(dynamic)
    for (size_t k = 0; k < fresh.size(); k++) {
      auto& [t, w] = fresh[k]; const int64_t x0 = int64_t(t->id.x) * CELLS, y0 = int64_t(t->id.y) * CELLS; double base = 0;
      if (number == int(cw::L::ground)) { float low = 1e30f; for (int y = -EDGE; y < CELLS + EDGE; y++) for (int x = -EDGE; x < CELLS + EDGE; x++) low = std::min(low, w->at(x0 + x, y0 + y)); t->base = base = std::floor(low); }
      for (int y = -EDGE; y < CELLS + EDGE; y++) for (int x = -EDGE; x < CELLS + EDGE; x++) { const double v = w->at(x0 + x, y0 + y); t->set(cw::L(number), cw::Tile::at(x, y), (d.type == "f32" ? std::nearbyint(v * FINE) / FINE : v) - base); }
    }
    for (auto& [l, windows] : levels) for (Window& w : windows) w.v = {};
  }
  // Tiles that lie wholly where nothing is known say nothing: left out.
  std::map<int64_t, std::array<double, 3>> sums; std::vector<const cw::Tile*> todo;
  for (auto& [id, t] : tiles) {
    bool any = false; const Window w{0, int(id[1]), int(id[0]), 0, 0, 0, 0, {}, {}, {}}; const Square& s = list[fine.back()];
    for (int y = 0; y <= 16 && !any; y++) for (int x = 0; x <= 16 && !any; x++) { const V3 p = place_of(w, id[2] * CELLS + std::min(CELLS - 1, x * CELLS / 16), id[3] * CELLS + std::min(CELLS - 1, y * CELLS / 16)); const double a = (p.x * s.e[0] + p.y * s.e[1] + p.z * s.e[2]) * RADIUS, b = (p.x * s.f[0] + p.y * s.f[1] + p.z * s.f[2]) * RADIUS; any = std::max(std::fabs(a), std::fabs(b)) < s.n * s.cell / 2; }
    if (any) todo.push_back(&t);
  }
#pragma omp parallel for schedule(dynamic)
  for (size_t i = 0; i < todo.size(); i++) { const auto& t = *todo[i]; char name[96]; snprintf(name, sizeof name, "/%s-%d-%d-%u-%u.tile", cw::NAME[t.id.planet], t.id.face, t.id.level, t.id.x, t.id.y); t.write(out + name); }
  for (const auto* t : todo) { auto& s = sums[t->id.level]; s[0]++; double bytes = 0; for (const auto l : t->layers()) bytes += cw::STORED_BYTES[int(cw::info(l).type)]; s[1] = std::max(s[1], bytes); s[2] = std::max(s[2], double(t->layers().size())); }
  for (const auto& [l, s] : sums) printf("level %lld, cells of %.1f m: %.0f tiles, up to %.0f layers, %.0f bytes a cell\n", (long long)l, whole / double(1ll << l), s[0], s[2], s[1]);
  return printf("%zu tiles, %.0f s\n", todo.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()), 0;
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
