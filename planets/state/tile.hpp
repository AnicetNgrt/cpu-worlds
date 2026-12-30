// A tile: 256 x 256 cells plus a border of 8, any set of layers. Reader and writer. File format: contracts/planet-state.md.
#pragma once
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
#include "sphere.hpp"
namespace cw {
inline constexpr int CELLS = 256, BORDER = 8, SIDE = CELLS + 2 * BORDER, AREA = SIDE * SIDE;
enum class Stored : uint8_t { f32, u8, i8, u16, i16 };
inline constexpr int STORED_BYTES[] = {4, 1, 1, 2, 2};
enum class L : uint16_t {
#define LAYER(number, name, type, scale, offset, unit, ...) name = number,
#include "layers.def"
#undef LAYER
};
struct LayerInfo { L id; const char* name; Stored type; double scale, offset; const char* unit; };
inline constexpr LayerInfo LAYERS[] = {
#define LAYER(number, name, type, scale, offset, unit, ...) {L::name, #name, Stored::type, scale, offset, #unit},
#include "layers.def"
#undef LAYER
};
inline const LayerInfo& info(L id) { for (auto& l : LAYERS) if (l.id == id) return l; throw std::runtime_error("unknown layer"); }

struct TileId {
  uint8_t planet = 0, face = 0, level = 0; uint32_t x = 0, y = 0;
  bool operator==(const TileId&) const = default;
  TileId parent() const { return {planet, face, uint8_t(level - 1), x / 2, y / 2}; }
  double cell_size() const { return RADIUS[planet] * 1.57079632679489661923 / (256.0 * double(1u << level)); }  // at the middle of a face
};

// Rows go from small y to large y. Cell (0,0) is the first inside cell; the border runs from -8 to 263.
class Tile {
 public:
  TileId id; double base = 0;  // metres above the planet's radius, added to `ground`
  static int at(int x, int y) { return (y + BORDER) * SIDE + x + BORDER; }
  bool has(L l) const { return find(l) >= 0; }
  template <class T> T* raw(L l) {  // adds the layer, zeroed, when missing
    int i = find(l);
    if (i < 0) { i = int(data.size()); data.push_back({l, std::vector<unsigned char>(size_t(AREA) * STORED_BYTES[int(info(l).type)])}); }
    return reinterpret_cast<T*>(data[i].bytes.data());
  }
  template <class T> const T* raw(L l) const { int i = find(l); return i < 0 ? nullptr : reinterpret_cast<const T*>(data[i].bytes.data()); }
  double get(L l, int cell) const {
    const LayerInfo& f = info(l); int i = find(l); if (i < 0) return 0;
    const unsigned char* p = data[i].bytes.data() + size_t(cell) * STORED_BYTES[int(f.type)]; double v = 0;
    switch (f.type) {
      case Stored::f32: { float q; memcpy(&q, p, 4); v = q; break; }
      case Stored::u8: v = *p; break;
      case Stored::i8: v = *reinterpret_cast<const int8_t*>(p); break;
      case Stored::u16: { uint16_t q; memcpy(&q, p, 2); v = q; break; }
      case Stored::i16: { int16_t q; memcpy(&q, p, 2); v = q; break; }
    }
    return v * f.scale + f.offset;
  }
  void set(L l, int cell, double value) {
    const LayerInfo& f = info(l); unsigned char* p = raw<unsigned char>(l) + size_t(cell) * STORED_BYTES[int(f.type)];
    double v = (value - f.offset) / f.scale; auto fit = [&](double lo, double hi) { return std::lround(v < lo ? lo : v > hi ? hi : v); };
    switch (f.type) {
      case Stored::f32: { float q = float(v); memcpy(p, &q, 4); break; }
      case Stored::u8: *p = uint8_t(fit(0, 255)); break;
      case Stored::i8: *reinterpret_cast<int8_t*>(p) = int8_t(fit(-128, 127)); break;
      case Stored::u16: { uint16_t q = uint16_t(fit(0, 65535)); memcpy(p, &q, 2); break; }
      case Stored::i16: { int16_t q = int16_t(fit(-32768, 32767)); memcpy(p, &q, 2); break; }
    }
  }
  double height(int cell) const { return base + get(L::ground, cell); }  // metres above the planet's radius
  std::vector<L> layers() const { std::vector<L> r; for (auto& d : data) r.push_back(d.id); return r; }
  void write(const std::string& path) const;
  static Tile read(const std::string& path);
 private:
  struct Data { L id; std::vector<unsigned char> bytes; };
  std::vector<Data> data;
  int find(L l) const { for (size_t i = 0; i < data.size(); i++) if (data[i].id == l) return int(i); return -1; }
};

struct TileHead { char magic[8]; uint8_t planet, face, level, zero; uint32_t x, y; uint16_t cells, border; double base; uint32_t layers, first; };
struct TileEntry { uint16_t id; uint8_t type, zero[5]; double scale, offset; uint64_t start; };
static_assert(sizeof(TileHead) == 40 && sizeof(TileEntry) == 32);

inline void Tile::write(const std::string& path) const {
  FILE* f = fopen(path.c_str(), "wb"); if (!f) throw std::runtime_error("cannot write " + path);
  auto round64 = [](uint64_t v) { return (v + 63) / 64 * 64; };
  uint64_t start = round64(sizeof(TileHead) + data.size() * sizeof(TileEntry));
  TileHead h{{'C', 'W', 'T', 'I', 'L', 'E', '0', '1'}, id.planet, id.face, id.level, 0, id.x, id.y, CELLS, BORDER, base, uint32_t(data.size()), uint32_t(start)};
  std::vector<unsigned char> out(start); memcpy(out.data(), &h, sizeof h);
  for (size_t i = 0; i < data.size(); i++) {
    const LayerInfo& l = info(data[i].id); TileEntry e{uint16_t(l.id), uint8_t(l.type), {}, l.scale, l.offset, out.size()};
    memcpy(out.data() + sizeof h + i * sizeof e, &e, sizeof e);
    out.insert(out.end(), data[i].bytes.begin(), data[i].bytes.end()); out.resize(round64(out.size()));
  }
  bool ok = fwrite(out.data(), 1, out.size(), f) == out.size(); if (fclose(f) || !ok) throw std::runtime_error("cannot write " + path);
}
inline Tile Tile::read(const std::string& path) {
  FILE* f = fopen(path.c_str(), "rb"); if (!f) throw std::runtime_error("cannot read " + path);
  std::vector<unsigned char> in; unsigned char buffer[65536]; size_t n;
  while ((n = fread(buffer, 1, sizeof buffer, f))) in.insert(in.end(), buffer, buffer + n);
  fclose(f);
  TileHead h; if (in.size() < sizeof h) throw std::runtime_error("short tile " + path);
  memcpy(&h, in.data(), sizeof h);
  if (memcmp(h.magic, "CWTILE01", 8) || h.cells != CELLS || h.border != BORDER) throw std::runtime_error("not a version 1 tile: " + path);
  Tile t; t.id = {h.planet, h.face, h.level, h.x, h.y}; t.base = h.base;
  for (uint32_t i = 0; i < h.layers; i++) {
    TileEntry e; if (sizeof h + (i + 1) * sizeof e > in.size()) throw std::runtime_error("short tile " + path);
    memcpy(&e, in.data() + sizeof h + i * sizeof e, sizeof e);
    const LayerInfo* l = nullptr; for (auto& k : LAYERS) if (uint16_t(k.id) == e.id) l = &k;
    if (!l) continue;  // a newer layer: skip it
    size_t bytes = size_t(AREA) * STORED_BYTES[int(l->type)];
    if (e.start > in.size() || bytes > in.size() - e.start) throw std::runtime_error("short tile " + path);
    memcpy(t.raw<unsigned char>(l->id), in.data() + e.start, bytes);
  }
  return t;
}
}  // namespace cw
