// Clouds, haze, snow and rain as volumes, for every planet with air. One block of air stands on one tile of the ground grid.
// File and meaning: contracts/planet-state.md. Ask with sample(position, time, size); a block never needs its neighbours.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
#include "sphere.hpp"
namespace cw {
// What floats in the air. Extinction in 1/m: light left after s metres is exp(-extinction * s).
enum Floating : uint8_t { DROPS, ICE_CRYSTALS, FALLING, AMMONIA_ICE, SULPHIDE, HAZE_FILM, FLOATING };  // liquid, ice, snow and rain, ammonia ice, brown ammonium hydrosulphide, brown haze or dust
struct Air { float part[FLOATING]; float all() const { float s = 0; for (float p : part) s += p; return s; } };

struct AirHead {
  char magic[8] = {'C', 'W', 'A', 'I', 'R', '0', '0', '1'};
  uint8_t planet = 0, face = 0, level = 0, kinds = 0; uint32_t x = 0, y = 0;  // the ground tile it stands on; kinds: bit k is set when kind k is stored
  uint32_t cells = 256, layers = 0, blocks = 0;                                // blocks: how many bricks hold something
  double floor = 0, step = 0, time = 0;                                        // m above the planet's radius, m per layer, s
};
static_assert(sizeof(AirHead) == 56);

// Bricks of 8 x 8 x 8 cells, stored with one more cell on the far sides, so 9 x 9 x 9: a sample reads one brick only.
// Most air is clear and costs one look-up. Wind lies in the same bricks and carries the clouds between two moments.
class AirBlock {
 public:
  static constexpr int B = 8, S = 9, VOLUME = S * S * S;
  AirHead head; int nb = 0, mb = 0, count = 0; std::vector<uint8_t> kind;
  std::vector<int32_t> place;       // brick number, or -1 for clear air
  std::vector<uint8_t> dense;       // bricks * kinds * 729, log scale: extinction = 2^(v / 12 - 21), 0 is none
  std::vector<int8_t> wind;         // bricks * 3, m/s along x, y and up, in steps of 2: mean of the brick
  static float open(int v) { return v ? std::exp2(float(v) / 12.f - 21.f) : 0.f; }
  static uint8_t close(float e) { return e < 6e-7f ? 0 : uint8_t(std::clamp(std::lround(12 * (std::log2(e) + 21)), 1l, 255l)); }

  void start(const AirHead& h) {
    head = h; nb = int(h.cells) / B; mb = (int(h.layers) + B - 1) / B; kind.clear();
    for (uint8_t k = 0; k < FLOATING; k++) if (h.kinds >> k & 1) kind.push_back(k);
    count = int(kind.size()); place.assign(size_t(nb * nb * mb), -1);
    q_ = 4 / 3.14159265358979323846; n_ = double(uint64_t(h.cells) << h.level) / 2; ox_ = double(h.x) * h.cells; oy_ = double(h.y) * h.cells; radius_ = RADIUS[h.planet] + h.floor;
  }
  // get(kind, x, y, layer) -> extinction, valid from 0 to cells and layers (one past the end); blow(x, y, layer, v) fills v[3]
  template <class Get, class Blow> void fill(const AirHead& h, Get get, Blow blow) {
    start(h); std::vector<uint8_t> one(size_t(count * VOLUME)); dense.clear(); wind.clear(); head.blocks = 0;
    for (int bz = 0; bz < mb; bz++) for (int by = 0; by < nb; by++) for (int bx = 0; bx < nb; bx++) {
      bool any = false; size_t o = 0;
      for (int c = 0; c < count; c++) for (int z = 0; z < S; z++) for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) any |= (one[o++] = close(get(kind[size_t(c)], bx * B + x, by * B + y, bz * B + z))) != 0;
      if (!any) continue;
      place[size_t((bz * nb + by) * nb + bx)] = int32_t(head.blocks++); dense.insert(dense.end(), one.begin(), one.end());
      float v[3]; blow(bx * B + B / 2, by * B + B / 2, bz * B + B / 2, v); for (float a : v) wind.push_back(int8_t(std::clamp(std::lround(a / 2), -127l, 127l)));
    }
  }
  // Position in cells. False when the point lies outside this block.
  bool locate_cell(V3 p, float& x, float& y, float& z) const {
    double r = length(p); FacePoint f = locate(p); if (f.face != head.face) return false;
    x = float((f.a + 1) * n_ - ox_); y = float((f.b + 1) * n_ - oy_); z = float((r - radius_) / head.step); return inside(x, y, z);
  }
  bool inside(float x, float y, float z) const { return x >= 0 && y >= 0 && z >= 0 && x < float(head.cells) && y < float(head.cells) && z < float(head.layers); }
  // Smooth between the 8 cells around. Cells count from their corner, values sit at whole numbers.
  Air at(float x, float y, float z) const {
    Air a{}; if (!inside(x, y, z)) return a;
    int i = int(x), j = int(y), k = int(z); int32_t b = place[size_t(((k / B) * nb + j / B) * nb + i / B)]; if (b < 0) return a;
    x -= float(i); y -= float(j); z -= float(k); const uint8_t* q = &dense[size_t(b) * size_t(count * VOLUME) + size_t(((k % B) * S + j % B) * S + i % B)];
    for (int c = 0; c < count; c++, q += VOLUME) {
      auto edge = [&](int o) { float l = table()[q[o]], r = table()[q[o + 1]]; return l + x * (r - l); };
      float l = edge(0), m = edge(S), n = edge(S * S), o = edge(S * S + S); l += y * (m - l); n += y * (o - n); a.part[kind[size_t(c)]] = l + z * (n - l);
    }
    return a;
  }
  void blow(float x, float y, float z, float* v) const {  // cells per second
    v[0] = v[1] = v[2] = 0; if (!inside(x, y, z)) return;
    int32_t b = place[size_t(((int(z) / B) * nb + int(y) / B) * nb + int(x) / B)]; if (b < 0) return;
    float s = float(2 * n_ * q_ / 2 / radius_); v[0] = float(wind[size_t(3 * b)]) * 2 * s; v[1] = float(wind[size_t(3 * b + 1)]) * 2 * s; v[2] = float(wind[size_t(3 * b + 2)]) * 2 / float(head.step);
  }
  void write(const std::string& path) const {
    FILE* f = fopen(path.c_str(), "wb"); if (!f) throw std::runtime_error("cannot write " + path);
    bool ok = fwrite(&head, sizeof head, 1, f) == 1 && fwrite(place.data(), 4, place.size(), f) == place.size() && fwrite(wind.data(), 1, wind.size(), f) == wind.size() && fwrite(dense.data(), 1, dense.size(), f) == dense.size();
    if (fclose(f) || !ok) throw std::runtime_error("cannot write " + path);
  }
  static AirBlock read(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb"); if (!f) throw std::runtime_error("cannot read " + path);
    AirBlock a; AirHead h; bool ok = fread(&h, sizeof h, 1, f) == 1 && !memcmp(h.magic, "CWAIR001", 8) && h.planet < PLANETS && h.face < 6 && h.level < 24 && h.cells && h.cells <= 1024 && h.cells % B == 0 && h.layers && h.layers <= 4096 && h.kinds && h.kinds < 1 << FLOATING && h.step > 0;
    if (ok) {
      a.start(h); ok = h.blocks <= a.place.size(); if (ok) { a.wind.resize(size_t(h.blocks) * 3); a.dense.resize(size_t(h.blocks) * size_t(a.count * VOLUME)); }
      ok = ok && fread(a.place.data(), 4, a.place.size(), f) == a.place.size() && fread(a.wind.data(), 1, a.wind.size(), f) == a.wind.size() && fread(a.dense.data(), 1, a.dense.size(), f) == a.dense.size();
      for (int32_t b : a.place) ok = ok && b < int64_t(h.blocks);
    }
    fclose(f); if (!ok) throw std::runtime_error("not an air block: " + path);
    return a;
  }
 private:
  double q_ = 0, n_ = 0, ox_ = 0, oy_ = 0, radius_ = 0;
  static const float* table() { static const auto t = [] { std::vector<float> a(256); for (int i = 0; i < 256; i++) a[size_t(i)] = open(i); return a; }(); return t.data(); }
};

// Two moments of the same air. Between them the clouds ride on their own wind, so they move and change instead of fading in place.
struct AirPair {
  const AirBlock *from, *to;
  Air sample(V3 p, double time) const {
    float x, y, z; if (!from->locate_cell(p, x, y, z)) return {};
    const double span = to->head.time - from->head.time; const float w = float(std::clamp((time - from->head.time) / span, 0.0, 1.0)), back = w * float(span), on = (1 - w) * float(span);
    float v[3], u[3]; from->blow(x, y, z, v); to->blow(x, y, z, u); for (int i = 0; i < 3; i++) v[i] = v[i] + w * (u[i] - v[i]);
    Air a = from->at(x - v[0] * back, y - v[1] * back, z - v[2] * back), b = to->at(x + v[0] * on, y + v[1] * on, z + v[2] * on);
    for (int i = 0; i < FLOATING; i++) a.part[i] += w * (b.part[i] - a.part[i]);
    return a;
  }
};

// All sizes of one place, coarse to fine: level l + 1 has cells half as wide. A sample reads the level whose cells are as wide as the sample,
// mixed with the next one, so that nothing pops while zooming.
struct AirStack {
  std::vector<AirPair> level;  // level[0] is the widest
  Air sample(V3 p, double time, double size) const {
    const AirHead& h = level[0].from->head; double wide = RADIUS[h.planet] * 1.57079632679489661923 / double(uint64_t(h.cells) << h.level);
    float f = std::clamp(float(std::log2(wide / std::max(size, 1e-3))), 0.f, float(level.size() - 1)); int i = int(f); f -= float(i); Air a = level[size_t(i)].sample(p, time);
    if (f > 0.01f) { Air b = level[size_t(i) + 1].sample(p, time); for (int k = 0; k < FLOATING; k++) a.part[k] += f * (b.part[k] - a.part[k]); }
    return a;
  }
};
}  // namespace cw
