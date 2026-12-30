// Clouds, haze, snow and rain as volumes, for every planet with air. A block of air stands on the cells of the ground grid.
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
  char magic[8] = {'C', 'W', 'A', 'I', 'R', '0', '0', '3'};
  uint8_t planet = 0, face = 0, level = 0, kinds = 0; uint32_t x = 0, y = 0;  // x, y: its first cell on the ground grid of that level; kinds: bit k is set when kind k is stored
  uint32_t cells = 256, layers = 0, blocks = 0;                                // blocks: how many bricks hold something
  double floor = 0, step = 0, time = 0;                                        // m above the planet's radius, m per layer, s
};
static_assert(sizeof(AirHead) == 56);

// All motion too small for the cells of a block, from a simulated cube of turbulence (simulate/eddies.cpp): where each bit of air was one turn earlier.
// The cube is used at sizes 12 times smaller and smaller, down to the size of the sample. Turbulence does the same at every size.
struct Eddies {
  static constexpr int N = 128; std::vector<int16_t> moved;
  static Eddies read(const std::string& path) {
    Eddies e; e.moved.resize(size_t(3) * N * N * N); FILE* f = fopen(path.c_str(), "rb"); bool ok = f && fread(e.moved.data(), 2, e.moved.size(), f) == e.moved.size(); if (f) fclose(f);
    if (!ok) throw std::runtime_error("not a cube of eddies: " + path);
    return e;
  }
  // Moves a point (m) back to where its air came from. widest: cube width for the largest eddies; amount: 0 for calm air, 1 for one full turn.
  // The pattern drifts with the wind (m/s). The widest eddies live 300 s, smaller ones shorter as size^(2/3); an old one fades out while the next one grows.
  void back(float* p, const float* wind, double time, float widest, float size, float amount) const {
    float wide = widest; while (wide > 24 * size) wide /= 12;  // the smallest first: they ride on the larger ones
    for (; wide < widest * 1.01f; wide *= 12) {
      const float fade = amount * std::clamp(wide / (4 * size) - 1, 0.f, 1.f); if (fade <= 0) continue;
      const double life = 300 * std::cbrt(double(wide / widest) * double(wide / widest)); float m[3] = {};
      for (int twin = 0; twin < 2; twin++) {
        const double turn = time / life + 0.5 * twin, born = std::floor(turn); const float age = float(turn - born), old = float((age - 0.5) * life), w = std::sin(age * 3.14159265f);
        float at[3]; for (int v = 0; v < 3; v++) { const double shift = (born + 0.5 * twin) * 0.6180339887498949 * (v + 1); at[v] = (p[v] - wind[v] * old) / wide + float(shift - std::floor(shift)); }  // another part of the cube every life
        add(at, w * w, m);
      }
      for (int v = 0; v < 3; v++) p[v] += m[v] * (fade * wide / 32767);
    }
  }
 private:
  void add(const float* at, float weight, float* m) const {  // at: in cube widths
    int a[3][2]; float t[3]; for (int v = 0; v < 3; v++) { const float x = at[v] * N, f = std::floor(x); t[v] = x - f; const int i = int(f) & (N - 1); a[v][0] = i; a[v][1] = (i + 1) & (N - 1); }
    for (int c = 0; c < 8; c++) {
      const int X = c & 1, Y = c >> 1 & 1, Z = c >> 2; const float w = weight * (X ? t[0] : 1 - t[0]) * (Y ? t[1] : 1 - t[1]) * (Z ? t[2] : 1 - t[2]);
      const int16_t* q = &moved[size_t(((a[2][Z] * N + a[1][Y]) * N + a[0][X]) * 3)]; for (int v = 0; v < 3; v++) m[v] += w * float(q[v]);
    }
  }
};

// Bricks of 8 x 8 x 8 cells, stored with one more cell on every side, so 10 x 10 x 10: a sample reads one brick only.
// Most air is clear and costs one look-up. Wind lies in the same bricks and carries the clouds between two moments.
class AirBlock {
 public:
  static constexpr int B = 8, S = 10, VOLUME = S * S * S;
  AirHead head; int nb = 0, mb = 0, count = 0; std::vector<uint8_t> kind;
  std::vector<int32_t> place;       // brick number, or -1 for clear air
  // bricks * 1000 cells * kinds. Above 0: extinction = (v / 120)^4. Below 0: clear air, and how far it is from making cloud, on the same scale.
  // So the edge of a cloud is where the smooth curve crosses 0, anywhere between two cells, and not a row of cells.
  std::vector<int8_t> dense;
  std::vector<int8_t> wind;         // for every brick, also clear ones, 4 numbers in its middle: m/s along x, y and up in steps of 2, and how much eddies too small for the cells have stirred the air, 100 for one turn
  static float open(float v) { if (v <= 0) return 0; v *= v * (1 / 14400.f); return v * v; }
  static int8_t close(float e) { float v = 120 * std::sqrt(std::sqrt(std::fabs(e))); return int8_t(std::copysign(std::min(std::round(v), 127.f), e)); }

  void start(const AirHead& h) {
    head = h; nb = int(h.cells) / B; mb = (int(h.layers) + B - 1) / B; kind.clear();
    for (uint8_t k = 0; k < FLOATING; k++) if (h.kinds >> k & 1) kind.push_back(k);
    count = int(kind.size()); place.assign(size_t(nb * nb * mb), -1); wind.assign(place.size() * 4, 0);
    q_ = 4 / 3.14159265358979323846; n_ = double(uint64_t(256) << h.level) / 2; ox_ = h.x; oy_ = h.y; radius_ = RADIUS[h.planet] + h.floor;
  }
  // get(kind, x, y, layer) -> extinction, or below 0 what is missing until cloud forms; asked from -1 to cells and layers, one past each end; blow(x, y, layer, v) fills v[4]
  template <class Get, class Blow> void fill(const AirHead& h, Get get, Blow blow) {
    start(h); std::vector<int8_t> one(size_t(count * VOLUME)); dense.clear(); head.blocks = 0;
    for (int bz = 0; bz < mb; bz++) for (int by = 0; by < nb; by++) for (int bx = 0; bx < nb; bx++) {
      bool any = false; size_t o = 0; const size_t brick = size_t((bz * nb + by) * nb + bx);
      float v[4]; blow(bx * B + B / 2, by * B + B / 2, bz * B + B / 2, v); for (size_t i = 0; i < 4; i++) wind[brick * 4 + i] = int8_t(std::clamp(std::lround(i < 3 ? v[i] / 2 : v[i] * 100), -127l, 127l));
      for (int z = 0; z < S; z++) for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) for (int c = 0; c < count; c++) any |= (one[o++] = close(get(kind[size_t(c)], bx * B + x - 1, by * B + y - 1, bz * B + z - 1))) > 0;
      if (!any) continue;
      place[brick] = int32_t(head.blocks++); dense.insert(dense.end(), one.begin(), one.end());
    }
    dense.resize(dense.size() + 8);
  }
  // Position in cells. False when the point lies outside this block.
  bool locate_cell(V3 p, float& x, float& y, float& z) const {
    double r = length(p); FacePoint f = locate(p); if (f.face != head.face) return false;
    x = float((f.a + 1) * n_ - ox_); y = float((f.b + 1) * n_ - oy_); z = float((r - radius_) / head.step); return inside(x, y, z);
  }
  bool inside(float x, float y, float z) const { return x >= 0 && y >= 0 && z >= 0 && x < float(head.cells) && y < float(head.cells) && z < float(head.layers); }
  // A smooth curve through the 27 cells around. Straight lines between cells would show every layer as a stripe in the shading.
  Air at(float x, float y, float z) const {
    Air a{}; if (!inside(x, y, z)) return a;
    const int i = std::min(int(x + 0.5f), int(head.cells) - 1), j = std::min(int(y + 0.5f), int(head.cells) - 1), k = std::min(int(z + 0.5f), int(head.layers) - 1); const int32_t b = place[size_t(((k / B) * nb + j / B) * nb + i / B)]; if (b < 0) return a;
    float u[3], v[3], w[3]; curve(x - float(i), u); curve(y - float(j), v); curve(z - float(k), w);
    const int8_t* q = &dense[(size_t(b) * VOLUME + size_t(((k % B) * S + j % B) * S + i % B)) * size_t(count)]; float l[8] = {};
    for (int r = 0; r < 3; r++) for (int s = 0; s < 3; s++) for (int t = 0; t < 3; t++) {
      const int8_t* c = q + ((r * S + s) * S + t) * count; const float h = w[r] * v[s] * u[t];
#pragma omp simd
      for (int o = 0; o < 8; o++) l[o] += h * float(c[o]);  // eight at once; what lies beyond `count` is not used
    }
    for (int c = 0; c < count; c++) a.part[kind[size_t(c)]] = open(l[c]);
    return a;
  }
  Air cell(int i, int j, int k) const {  // the stored value itself
    Air a{}; const int32_t b = place[size_t(((k / B) * nb + j / B) * nb + i / B)]; if (b < 0) return a;
    for (int c = 0; c < count; c++) a.part[kind[size_t(c)]] = open(float(dense[(size_t(b) * VOLUME + size_t(((k % B + 1) * S + j % B + 1) * S + i % B + 1)) * size_t(count) + size_t(c)]));
    return a;
  }
  static void curve(float t, float* w) { t = std::min(t, 0.5f); w[0] = 0.5f * (0.5f - t) * (0.5f - t); w[1] = 0.75f - t * t; w[2] = 0.5f * (0.5f + t) * (0.5f + t); }
  // Wind in cells per second, and in v[3] the turns of the small eddies.
  void blow(float x, float y, float z, float* v) const {
    v[0] = v[1] = v[2] = v[3] = 0; if (!inside(x, y, z)) return; int a[3][2]; float t[3]; const float at[3] = {x, y, z}; const int last[3] = {nb - 1, nb - 1, mb - 1};
    for (int i = 0; i < 3; i++) { float q = std::clamp(at[i] / B - 0.5f, 0.f, float(last[i])); a[i][0] = int(q); a[i][1] = std::min(int(q) + 1, last[i]); t[i] = q - float(a[i][0]); }
    for (int c = 0; c < 8; c++) { const int X = c & 1, Y = c >> 1 & 1, Z = c >> 2; const float w = (X ? t[0] : 1 - t[0]) * (Y ? t[1] : 1 - t[1]) * (Z ? t[2] : 1 - t[2]); const int8_t* q = &wind[size_t((a[2][Z] * nb + a[1][Y]) * nb + a[0][X]) * 4];
#pragma omp simd
      for (int i = 0; i < 4; i++) v[i] += w * float(q[i]); }
    v[0] *= 2 / wide(); v[1] *= 2 / wide(); v[2] *= 2 / float(head.step); v[3] *= 0.01f;
  }
  float wide() const { return float(radius_ / (n_ * q_)); }  // m, width of a cell in the middle of a face
  // Moves a place (in cells) back along the eddies that the cells are too wide for. size: of the sample, in m; v: from blow().
  void stir(const Eddies& e, float& x, float& y, float& z, const float* v, double time, float size) const {
    if (v[3] < 0.02f) return;
    const float w = wide(), h = float(head.step), widest = 12 * w, wind[3] = {v[0] * w, v[1] * w, v[2] * h};
    float p[3] = {float(std::fmod(ox_ + double(x), 12)) * w, float(std::fmod(oy_ + double(y), 12)) * w, z * h}; const float q[3] = {p[0], p[1], p[2]};
    e.back(p, wind, time, widest, size, v[3]); x += (p[0] - q[0]) / w; y += (p[1] - q[1]) / w; z += (p[2] - q[2]) / h;
  }
  void write(const std::string& path) const {
    FILE* f = fopen(path.c_str(), "wb"); if (!f) throw std::runtime_error("cannot write " + path);
    bool ok = fwrite(&head, sizeof head, 1, f) == 1 && fwrite(place.data(), 4, place.size(), f) == place.size() && fwrite(wind.data(), 1, wind.size(), f) == wind.size() && fwrite(dense.data(), 1, dense.size(), f) == dense.size();
    if (fclose(f) || !ok) throw std::runtime_error("cannot write " + path);
  }
  static AirBlock read(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb"); if (!f) throw std::runtime_error("cannot read " + path);
    AirBlock a; AirHead h; bool ok = fread(&h, sizeof h, 1, f) == 1 && !memcmp(h.magic, "CWAIR003", 8) && h.planet < PLANETS && h.face < 6 && h.level < 24 && h.cells && h.cells <= 1024 && h.cells % B == 0 && h.layers && h.layers <= 4096 && h.kinds && h.kinds < 1 << FLOATING && h.step > 0;
    if (ok) {
      a.start(h); ok = h.blocks <= a.place.size(); if (ok) { a.dense.resize(size_t(h.blocks) * size_t(a.count * VOLUME) + 8); }
      ok = ok && fread(a.place.data(), 4, a.place.size(), f) == a.place.size() && fread(a.wind.data(), 1, a.wind.size(), f) == a.wind.size() && fread(a.dense.data(), 1, a.dense.size(), f) == a.dense.size();
      for (int32_t b : a.place) ok = ok && b < int64_t(h.blocks);
    }
    fclose(f); if (!ok) throw std::runtime_error("not an air block: " + path);
    return a;
  }
 private:
  double q_ = 0, n_ = 0, ox_ = 0, oy_ = 0, radius_ = 0;
};

// Two moments of the same air. Between them the clouds ride on their own wind, so they move and change instead of fading in place.
struct AirPair {
  const AirBlock *from, *to; const Eddies* eddies = nullptr;  // without eddies: only what the cells hold
  Air sample(V3 p, double time, double size = 0) const {
    float x, y, z; if (!from->locate_cell(p, x, y, z)) return {};
    const double span = to->head.time - from->head.time; const float w = float(std::clamp((time - from->head.time) / span, 0.0, 1.0)), back = w * float(span), on = (1 - w) * float(span);
    float v[4], u[4]; from->blow(x, y, z, v); to->blow(x, y, z, u); for (int i = 0; i < 4; i++) v[i] += w * (u[i] - v[i]);
    if (eddies) from->stir(*eddies, x, y, z, v, time, float(std::max(size, 0.1)));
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
    const AirHead& h = level[0].from->head; double wide = RADIUS[h.planet] * 1.57079632679489661923 / double(uint64_t(256) << h.level);
    float f = std::clamp(float(std::log2(wide / std::max(size, 1e-3))), 0.f, float(level.size() - 1)); int i = int(f); f -= float(i); Air a = level[size_t(i)].sample(p, time, size);
    if (f > 0.01f) { Air b = level[size_t(i) + 1].sample(p, time, size); for (int k = 0; k < FLOATING; k++) a.part[k] += f * (b.part[k] - a.part[k]); }
    return a;
  }
};
}  // namespace cw
