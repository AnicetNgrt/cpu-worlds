// A piece of a world: a square window of the cube grid that one law works on at a time, with the fields that lie on it.
// A law is   void law(Piece& p, const Facts& f)   and reads p.in("rain"), writes p.out("ground"). It gets the same bytes on every machine.
//
// Frame: that of state/sphere.hpp, z is the axis the world turns around. The game's own axes differ on Pelagos: live/frame.hpp turns between them.
// Cells: 2^bits a side, rows along x; cell i is x = i % side, y = i / side. The window may reach over an edge of its face. With the face -1 the piece is the whole globe: six faces, one after the other.
// Cells are not square: ask point(), area(), near(), east(), north().
// Water: a piece is a set of whole catchments of the coarser level, so its edge is sea or watershed and nothing is mixed. A river cut in two leaves the upper piece where it enters the lower one.
// Other laws: they also work on a strip beyond their edge, as wide as they reach, and the strips are mixed afterwards. A law that moves ground hands over the change.
#pragma once
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "../state/tile.hpp"
#include "../state/world.hpp"
#include "facts.hpp"
namespace cw {
using Floats = std::vector<float>;
enum Part : uint8_t { LOOK, MINE, STRIP, NOTHING };  // only to look at: another piece's ground, as the coarser level has it. Mine. Mine to work on, another piece's to keep. Round a corner of the cube: no such land

// A field may be missing at a level; the finest coarser one is then read. How a name is read between cells: a kind (rock, plant) takes the nearest.
inline bool is_kind(const std::string& name) { for (auto& l : LAYERS) if (name == l.name) return std::string(l.unit) == "id"; return name == "receiver" || name == "drains_to" || name == "piece" || name == "cutting"; }

// A field of a whole globe on wider cells: the mean of the cells inside; of a kind the most common one. The same level: a copy
inline void shrink(const Grid& a, std::span<const float> in, const Grid& b, std::span<float> out, bool kind) {
  const int64_t q = a.n / b.n;
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < b.cells; i++) { const Cell c = b.cell(i); double sum = 0; std::map<float, int> many; for (int64_t v = 0; v < q; v++) for (int64_t u = 0; u < q; u++) { const float z = in[size_t(a.index({c.face, c.x * q + u, c.y * q + v}))]; if (kind) many[z]++; else sum += z; }
    out[size_t(i)] = kind ? std::max_element(many.begin(), many.end(), [](auto& l, auto& r) { return l.second < r.second; })->first : float(sum / double(q * q)); }
}

// A field `down` levels coarser at this cell: smoothly through the four rows and columns round it, never beyond the four cells beside it; of a kind the cell it lies in
inline float finer(const Grid& g, std::span<const float> f, Cell c, int down, bool kind) {
  if (!down || kind) return f[size_t(g.index({c.face, c.x >> down, c.y >> down}))];
  const auto curve = [](double t, double* k) { k[0] = t * (-0.5 + t * (1 - 0.5 * t)), k[1] = 1 + t * t * (-2.5 + 1.5 * t), k[2] = t * (0.5 + t * (2 - 1.5 * t)), k[3] = t * t * (-0.5 + 0.5 * t); };
  const double wide = double(int64_t(1) << down), x = (double(c.x) + 0.5) / wide - 0.5, y = (double(c.y) + 0.5) / wide - 0.5; const int64_t a = int64_t(std::floor(x)), b = int64_t(std::floor(y)); double kx[4], ky[4], sum = 0, least = 1e30, most = -1e30; curve(x - double(a), kx), curve(y - double(b), ky);
  for (int r = 0; r < 4; r++) for (int q = 0; q < 4; q++) { const double z = f[size_t(g.index(wrap(g.n, {c.face, a + q - 1, b + r - 1})))]; sum += kx[q] * ky[r] * z; if (r % 3 && q % 3) least = std::min(least, z), most = std::max(most, z); }
  return float(std::clamp(sum, least, most));
}

class Piece {
 public:
  std::string data; Grid grid; Cell corner; bool whole; int bits; int64_t side, cells; std::vector<uint8_t> part; bool strips = false;  // strips: also writes what it worked out on the strip, for the next laws on the same machine
  Piece(std::string data, Planet planet, int level, Cell corner, int bits)
      : data(std::move(data)), grid(planet, level), corner(corner.face < 0 ? Cell{-1, 0, 0} : corner), whole(corner.face < 0), bits(whole ? 8 + level : bits), side(int64_t(1) << this->bits), cells(side * side * (whole ? 6 : 1)), part(size_t(cells), MINE), globe(size_t(cells)) {
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < cells; i++) {
      if (whole) { globe[size_t(i)] = i; continue; }
      const Cell c{corner.face, corner.x + i % side, corner.y + i / side}; const bool none = (c.x < 0 || c.x >= grid.n) && (c.y < 0 || c.y >= grid.n);
      globe[size_t(i)] = none ? -1 : grid.index(wrap(grid.n, c)); if (none) part[size_t(i)] = NOTHING;
    }
  }
  int64_t at(int64_t i) const { return globe[size_t(i)]; }      // number of the cell on the globe, -1 for no land
  V3 middle(int64_t i) const { return grid.middle(owner(i)); }  // unit vectors; east and north as the world turns
  V3 point(int64_t i) const { return grid.point(owner(i)); }
  V3 east(int64_t i) const { return Grid::east(middle(i)); }
  V3 north(int64_t i) const { return Grid::north(middle(i)); }
  double area(int64_t i) const { return grid.area(owner(i)); }  // m2
  double latitude(int64_t i) const { return Grid::latitude(middle(i)); }
  double run(int64_t i, int64_t j) const { return length(point(i) - point(j)) * grid.radius; }  // m
  double chance(uint64_t seed, int64_t i) const { const Cell c = grid.cell(owner(i)); return disturbance(seed, c.face, c.x, c.y); }  // -1 to 1, of the place and not of the window
  void near(int64_t i, int64_t* to) const {  // the 8 neighbours in the order of Grid::DX, -1 where there is none
    if (whole) { for (int k = 0; k < 8; k++) to[k] = grid.neighbour(i, k); return; }
    const int64_t x = i % side, y = i / side;
    for (int k = 0; k < 8; k++) { const int64_t u = x + Grid::DX[k], v = y + Grid::DY[k]; const int64_t j = v * side + u; to[k] = u < 0 || v < 0 || u >= side || v >= side || part[size_t(j)] == NOTHING || part[size_t(i)] == NOTHING ? -1 : j; }
  }
  bool has(const std::string& name) { return fields.count(name) || level_of(name, grid.level) >= 0; }
  int level_of(const std::string& name, int finest) const { for (int l = finest; l >= 0; l--) if (std::filesystem::exists(data + "/" + NAME[grid.planet] + "/" + std::to_string(l) + "/" + name + ".f32")) return l; return -1; }  // the finest level that has it, -1: none
  // A field on these cells: from this level, else smoothly from the finest coarser one. Written ones are read back as they are now.
  const Floats& in(const std::string& name) {
    if (auto f = fields.find(name); f != fields.end()) return f->second;
    const int level = from(name); if (level < 0) throw std::runtime_error("this piece needs " + name);
    return fields[name] = read(name, level);
  }
  const Floats& in(const std::string& name, float missing) { if (!has(name)) fields[name].assign(size_t(cells), missing); return in(name); }
  Floats& out(const std::string& name) { auto& f = fields[name]; if (f.empty()) f = from(name) >= 0 ? read(name, from(name)) : Floats(size_t(cells)); written[name] = true; return f; }
  // A field of the finest level that has it, not finer than `level`, as it lies on the whole globe: to look further than the window
  struct Far { Grid grid; std::span<const float> v; int64_t cell(V3 d) const { const FacePoint q = locate(d); const auto k = [&](double c) { return std::clamp(int64_t((c + 1) / 2 * double(grid.n)), int64_t(0), grid.n - 1); }; return grid.index({q.face, k(q.a), k(q.b)}); } };
  Far far(const std::string& name, int level = 99) { for (int l = std::min(level, grid.level); l >= 0; l--) if (l <= from(name) && world(l).has(name)) return {world(l).grid, world(l).field(name)}; throw std::runtime_error("no level has " + name); }
  // The window of the next coarser level, twice as wide in metres for the same number of cells
  Piece& parent() {
    if (!coarser) { const auto half = [&](int64_t a) { return a / 2 - (a < 0 && a % 2) - side / 4; }; coarser = std::make_unique<Piece>(data, grid.planet, grid.level - 1, Cell{corner.face, half(corner.x), half(corner.y)}, bits); }
    return *coarser;
  }
  const Floats& parent(const std::string& name) { return parent().in(name); }
  std::vector<std::string> outputs() const { std::vector<std::string> r; for (auto& [name, yes] : written) r.push_back(name); return r; }
  // The field of one level on these cells
  Floats read(const std::string& name, int level) {
    Floats v(static_cast<size_t>(cells)); World& w = world(level); const auto f = w.field(name); const int down = grid.level - level; const bool kind = is_kind(name);
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < cells; i++) v[size_t(i)] = finer(w.grid, f, grid.cell(owner(i)), down, kind);  // on the face that owns the cell, so that every window gets the same bytes
    return v;
  }
  void keep_middle() {  // a quarter of the window on each side is only its strip
    for (int64_t i = 0; i < cells; i++) if (const int64_t x = i % side, y = i / side, q = side / 4; part[size_t(i)] == MINE && (x < q || y < q || x >= side - q || y >= side - q)) part[size_t(i)] = STRIP;
  }
  void keep() {  // writes the cells that are mine
    for (auto& [name, yes] : written) { auto to = world(grid.level).field(name); const Floats& f = fields[name];
      if (name == "piece") if (const auto one = std::ranges::find(part, MINE); one != part.end()) for (int64_t i = 0; i < cells; i++) if (part[size_t(i)] == LOOK && to[size_t(at(i))] == f[size_t(one - part.begin())]) to[size_t(at(i))] = 0;  // land that the law gave to a neighbour
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < cells; i++) if (part[size_t(i)] == MINE || (strips && part[size_t(i)] == STRIP)) to[size_t(at(i))] = f[size_t(i)]; }
  }

 private:
  std::vector<int64_t> globe; std::map<std::string, Floats> fields; std::map<std::string, bool> written; std::map<int, std::unique_ptr<World>> worlds; std::unique_ptr<Piece> coarser;
  World& world(int level) { auto& w = worlds[level]; if (!w) w = std::make_unique<World>(data, grid.planet, level); return *w; }
  int64_t owner(int64_t i) const { return at(i) >= 0 ? at(i) : grid.index(wrap(grid.n, {corner.face, corner.x + i % side, corner.y + i / side})); }
  int from(const std::string& name) const { return level_of(name, grid.level); }
};
}  // namespace cw
