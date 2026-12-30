// Our valleys and mountains over a whole planet of the live game: one file that is added to its land. This header is the format.
// Made by valleys.cpp, read by the game's picture and gateway. C++17, needs nothing else.
//
// The value is new height minus the live height averaged over a cell. It is 0 on the sea, on lakes and rivers and on the ground of places.
// Six faces of a cube, each 256 << level cells along a side, in equal steps of angle: a point p on face f lies at
//   x = (atan(dot(p, U[f]) / dot(p, N[f])) * 4 / pi + 1) / 2 * n, the same with V for y. Cell (i, j) covers i..i+1, j..j+1, its number sits in the middle.
// The numbers are coefficients of a uniform cubic B-spline. For the finest level it runs through the cells' values. Each next level holds
// the means of 2 x 2 coefficients, for rays wider than a cell: choose the level from the footprint and mix two of them.
// Tiles are SIDE cells along a side and carry BORDER more on each side, so all 4 x 4 numbers of a point lie in its own tile.
// Over the edge of a face the border holds the neighbour's numbers of the same row: both faces give the same height on the edge.
//
// File, all 32-bit words little-endian: Head; then for each level, the finest first, tiles(level)^2 * 6 words (face, then y, then x):
// 0 = nothing changes in this tile, otherwise the number of the tile, from 1; then zeros up to Head.data bytes; then the tiles, WIDE * WIDE int16 each, rows along x.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
namespace cw::live {
struct Relief {
  static constexpr uint32_t MAGIC = 0x464c4552, VERSION = 1;  // "RELF"
  static constexpr int SIDE = 128, BORDER = 2, WIDE = SIDE + 2 * BORDER;
  struct Head { uint32_t magic, version, land, check, level, levels, tiles, data; float unit; uint32_t zero[7]; };  // land: `check` of the PERI_CRUST file it was made for. check: FNV-1a over the index words. unit: metres in one step
  static constexpr double N[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}, U[6][3] = {{0, 1, 0}, {0, -1, 0}, {-1, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 1, 0}}, V[6][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
  const Head* head = nullptr; const uint32_t* index[16]{}; const int16_t* data = nullptr;  // index[k]: k levels above the finest

  static int tiles(int level) { return (256 << level) / SIDE; }
  static uint32_t check(const uint32_t* w, size_t n) { uint32_t h = 2166136261u; for (size_t i = 0; i < n; i++) h = (h ^ w[i]) * 16777619u; return h; }
  bool open(const void* file, size_t bytes, uint32_t land) {  // false: not a file of this version for this land
    const Head* h = static_cast<const Head*>(file);
    if (bytes < sizeof(Head) || h->magic != MAGIC || h->version != VERSION || h->land != land || h->level > 8 || h->levels < 1 || h->levels > h->level + 1 || bytes < h->data + size_t(h->tiles) * WIDE * WIDE * 2) return false;
    const uint32_t* w = reinterpret_cast<const uint32_t*>(h + 1); size_t all = 0;
    for (int k = 0; k < int(h->levels); k++) index[k] = w + all, all += size_t(6) * tiles(int(h->level) - k) * tiles(int(h->level) - k);
    if (sizeof(Head) + all * 4 > h->data || check(w, all) != h->check) return false;
    head = h, data = reinterpret_cast<const int16_t*>(static_cast<const char*>(file) + h->data); return true;
  }
  // Metres to add to the land in direction p (any length), k levels above the finest. The plain version: a fast one must give the same.
  double add(const double p[3], int k) const {
    const double x = std::fabs(p[0]), y = std::fabs(p[1]), z = std::fabs(p[2]);
    const int f = x >= y && x >= z ? (p[0] > 0 ? 0 : 1) : y >= z ? (p[1] > 0 ? 2 : 3) : (p[2] > 0 ? 4 : 5), n = 256 << (int(head->level) - k), t = n / SIDE;
    auto dot = [&](const double* a) { return p[0] * a[0] + p[1] * a[1] + p[2] * a[2]; };
    auto cell = [&](const double* a) { return (std::atan(dot(a) / dot(N[f])) * 1.27323954473516268615 + 1) / 2 * n; };
    auto clamp = [&](int i) { return i < 0 ? 0 : i >= n ? n - 1 : i; };
    const double u = cell(U[f]), v = cell(V[f]); const int tx = clamp(int(u)) / SIDE, ty = clamp(int(v)) / SIDE;
    const uint32_t tile = index[k][(f * t + ty) * t + tx]; if (!tile) return 0;
    const double su = u - .5 - tx * SIDE + BORDER, sv = v - .5 - ty * SIDE + BORDER; const int i = int(su), j = int(sv);
    auto weights = [](double s, double w[4]) { const double r = 1 - s; w[0] = r * r * r / 6, w[1] = (4 - 6 * s * s + 3 * s * s * s) / 6, w[2] = (4 - 6 * r * r + 3 * r * r * r) / 6, w[3] = s * s * s / 6; };
    double a[4], b[4], sum = 0; weights(su - i, a), weights(sv - j, b); const int16_t* q = data + size_t(tile - 1) * WIDE * WIDE + (j - 1) * WIDE + i - 1;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) sum += b[r] * a[c] * q[r * WIDE + c];
    return sum * head->unit;
  }
};
}  // namespace cw::live
