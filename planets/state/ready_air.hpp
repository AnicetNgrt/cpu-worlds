// Finished air for drawing: how thick the cloud is and how much sunlight arrives, in cells, ready to read. One read per step, nothing is worked out in a pixel.
// Contract: contracts/ready-tiles.md. A file holds the same air several times, each ring in wider cells than the one before.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
namespace cw {
struct ReadyHead {
  char magic[8] = {'C', 'W', 'A', 'I', 'R', '0', '0', '6'};
  uint8_t planet = 0, face = 0, joined = 0, rings = 0;                  // joined: 1 when the sides of the ring under the shadow map and of all wider ones fit together left to right and front to back
  uint32_t shadows = 0, shadow_ring = 0, none = 0;                      // how many heights the shadow map has, and on the columns of which ring it lies
  double time = 0;                                                      // s
  float sun[3] = {0, 0, 1}, sun_moves = 0;                              // where the light comes from: along x, along y, up; degrees until the next moment
  float shadow_at[4] = {0, 0, 0, 0};                                    // m, heights of the shadow map
};
struct ReadyRing {
  uint32_t level = 0, cells = 0, layers = 0, bricks = 0;                // level of the ground grid, columns along a side, layers, how many bricks hold cloud
  int32_t x = 0, y = 0;                                                 // its first cell on the ground grid of that level
  float floor = 0, step = 0, wide = 0, most = 0.25f;                   // m above the sea, m per layer, m per cell; light lost per metre of the thickest cell this ring can hold
};
struct ReadyBrick { int32_t place; int8_t wind[4]; uint8_t most, next, none[2]; };  // place: or -1 for clear air; wind: half metres a second along x, y, up; most: thickest cell; next: bricks to the nearest one with cloud, up to 255
static_assert(sizeof(ReadyHead) == 64 && sizeof(ReadyRing) == 40 && sizeof(ReadyBrick) == 12);
struct ReadyCell { int8_t thick; uint8_t light; };
// thick: light lost per metre is most * (thick / 127)^2, most stands in the head of the ring; below 0 the air is clear, and the number says how far it is from cloud.
// light: b = light / 255 is how well a place is lit: b^8 of the straight sunlight arrives, and b^2 of the light that has turned many times.
struct ReadyAir {
  static constexpr int B = 8, S = 10, VOLUME = S * S * S;  // bricks of 8 x 8 x 8 cells with one more cell on every side
  struct Ring { ReadyRing head; std::vector<ReadyBrick> bricks; std::vector<ReadyCell> cells; };
  ReadyHead head; std::vector<Ring> rings; std::vector<uint8_t> shadow;  // shadow: 255 is full sun; cells x cells x shadows
  static int8_t close(float e, float most) { return int8_t(std::copysign(std::min(std::round(127 * std::sqrt(std::fabs(e) / most)), 127.f), e)); }
  static float open(float v, float most) { return v <= 0 ? 0 : v * v * most * (1 / 16129.f); }
  static float open_light(float b) { return -8 * std::log(std::max(b, 0.5f) / 255); }
  static uint8_t close_light(float t) { return uint8_t(std::lround(255 * std::exp(-t / 8))); }
  void write(const std::string& path) const {
    FILE* f = fopen(path.c_str(), "wb"); if (!f) throw std::runtime_error("cannot write " + path);
    auto put = [&](const void* p, size_t n) { if (fwrite(p, 1, n, f) != n) throw std::runtime_error("cannot write " + path); };
    put(&head, sizeof head); for (auto& r : rings) put(&r.head, sizeof r.head); put(shadow.data(), shadow.size());
    for (auto& r : rings) put(r.bricks.data(), r.bricks.size() * sizeof(ReadyBrick)), put(r.cells.data(), r.cells.size() * sizeof(ReadyCell));
    if (fclose(f)) throw std::runtime_error("cannot write " + path);
  }
  static ReadyAir read(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb"); if (!f) throw std::runtime_error("cannot read " + path);
    auto get = [&](void* p, size_t n) { if (fread(p, 1, n, f) != n) throw std::runtime_error("short file " + path); };
    ReadyAir a; get(&a.head, sizeof a.head); if (memcmp(a.head.magic, "CWAIR006", 8)) throw std::runtime_error("not finished air: " + path);
    a.rings.resize(a.head.rings); for (auto& r : a.rings) get(&r.head, sizeof r.head);
    a.shadow.resize(size_t(a.rings[a.head.shadow_ring].head.cells) * a.rings[a.head.shadow_ring].head.cells * a.head.shadows); get(a.shadow.data(), a.shadow.size());
    for (auto& r : a.rings) { const size_t n = r.head.cells / B, m = (r.head.layers + B - 1) / B; r.bricks.resize(n * n * m); r.cells.resize(size_t(r.head.bricks) * VOLUME); get(r.bricks.data(), r.bricks.size() * sizeof(ReadyBrick)); get(r.cells.data(), r.cells.size() * sizeof(ReadyCell)); }
    fclose(f); return a;
  }
};
}  // namespace cw
