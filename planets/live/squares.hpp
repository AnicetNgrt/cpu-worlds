// Squares of stored land for the live game: the file named by PERI_RANGES, read by the game's ranges.hpp. The game adds them to its own land.
// A square holds heights as whole steps: coefficients of a smooth curve (cubic B-spline) through them, then their means over 2 x 2, 4 x 4 cells ...
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
namespace cw::live {
inline constexpr double RADIUS = 1e7;  // m, the game's Pelagos at height 0
inline constexpr uint32_t MAGIC = 0x31474e52, REFINED = 3;  // REFINED: kind of a square made by region.cpp. 0 mountains, 1 canyons and 2 ice are the game's own
struct Square {
  int body = 0, n = 0; double cell = 0; std::array<double, 3> c{}, e{}, f{};  // c: middle, e and f: its axes, unit vectors
  void point(double x, double y, double* out) const {  // cells from the corner, to a point on the sphere
    double u = (x + 0.5 - 0.5 * n) * cell, v = (y + 0.5 - 0.5 * n) * cell, up = std::sqrt(RADIUS * RADIUS - u * u - v * v); for (int k = 0; k < 3; k++) out[k] = c[k] * up + e[k] * u + f[k] * v;
  }
};
inline Square square(double latitude, double longitude, int n, double cell) {  // degrees; y is the game's axis
  const double q = 0.017453292519943295, a = latitude * q, b = longitude * q; Square s; s.n = n; s.cell = cell;
  s.c = {std::cos(a) * std::cos(b), std::sin(a), std::cos(a) * std::sin(b)}; s.e = {-std::sin(b), 0, std::cos(b)}; s.f = {-std::sin(a) * std::cos(b), std::cos(a), -std::sin(a) * std::sin(b)}; return s;
}
inline void solve(float* a, int n, int step) {  // from heights to the coefficients whose curve passes through them
  constexpr double z = -0.26794919243112270; double c = 0, power = 1; for (int k = 0; k < 28 && k < n; k++) c += power * a[size_t(k) * step], power *= z;  // the row is taken as mirrored at its ends
  a[0] = float(6 * c); double last = 6 * c; for (int k = 1; k < n; k++) a[size_t(k) * step] = float(last = 6.0 * a[size_t(k) * step] + z * last);
  last = z / (z * z - 1) * (last + z * a[size_t(n - 2) * step]); a[size_t(n - 1) * step] = float(last); for (int k = n - 2; k >= 0; k--) a[size_t(k) * step] = float(last = z * (last - a[size_t(k) * step]));
}
using Words = std::vector<uint32_t>;
inline Words record(const Square& s, std::vector<float> height, Words& data) {  // height: n x n, m, 0 at the edge. Returns the head of the square, without the place of its data
  const int n = s.n; float most = 0;
#pragma omp parallel for
  for (int y = 0; y < n; y++) solve(&height[size_t(y) * n], n, 1);
#pragma omp parallel for
  for (int x = 0; x < n; x++) solve(&height[x], n, n);
  for (float v : height) most = std::max(most, std::fabs(v));
  const double step = std::max(0.01, std::ceil(double(most) / 32) / 1000); Words head(32); int levels = 1; while (levels < 13 && n >> levels >= 4 && (n >> (levels - 1)) % 2 == 0) levels++;
  std::vector<int16_t> all; all.reserve(size_t(n) * n * 4 / 3 + 64);
  for (int l = 0, m = n; l < levels; l++, m /= 2) {
    for (float v : height) all.push_back(int16_t(std::lround(v / step)));
    std::vector<float> half(size_t(m / 2) * (m / 2)); for (int y = 0; y < m / 2; y++) for (int x = 0; x < m / 2; x++) { const float* p = &height[size_t(2 * y) * m + 2 * x]; half[size_t(y) * (m / 2) + x] = (p[0] + p[1] + p[m] + p[m + 1]) / 4; }
    height.swap(half);
  }
  if (all.size() % 2) all.push_back(0);
  data.resize(all.size() / 2); std::memcpy(data.data(), all.data(), all.size() * 2);
  const double d[11] = {s.cell, step, s.c[0], s.c[1], s.c[2], s.e[0], s.e[1], s.e[2], s.f[0], s.f[1], s.f[2]};
  head[0] = uint32_t(s.body), head[1] = uint32_t(n), head[2] = uint32_t(levels), head[27] = REFINED; std::memcpy(&head[4], d, sizeof d); return head;
}
inline Words read(const std::string& path) {
  FILE* f = fopen(path.c_str(), "rb"); if (!f) throw std::runtime_error("cannot read " + path);
  fseek(f, 0, SEEK_END); Words w(size_t(ftell(f)) / 4); rewind(f); bool ok = fread(w.data(), 4, w.size(), f) == w.size(); fclose(f);
  if (!ok || w.size() < 16 || w[0] != MAGIC || w[1] != 1 || w.size() < 16 + size_t(w[2]) * 32) throw std::runtime_error("not a file of squares: " + path);
  return w;
}
inline void write(const std::string& path, const Words& old, const Words& head, const Words& data) {  // the squares of `old` (may be empty) as they are, then one more
  const uint32_t count = old.empty() ? 0 : old[2]; const size_t heads = 16 + size_t(count) * 32; Words w(16); w[0] = MAGIC, w[1] = 1, w[2] = count + 1;
  if (count) w.insert(w.end(), old.begin() + 16, old.begin() + heads);
  for (uint32_t k = 0; k < count; k++) w[16 + k * 32 + 3] += 32;
  w.insert(w.end(), head.begin(), head.end()); if (count) w.insert(w.end(), old.begin() + heads, old.end());
  w[heads + 3] = uint32_t(w.size()); w.insert(w.end(), data.begin(), data.end());
  uint32_t sum = 0x811c9dc5u; for (size_t i = 4; i < w.size(); i++) sum = (sum ^ w[i]) * 0x01000193u;
  w[3] = sum; const std::string part = path + ".part"; FILE* f = fopen(part.c_str(), "wb");  // a file in use is never written into
  if (!f || fwrite(w.data(), 4, w.size(), f) != w.size() || fclose(f) || std::rename(part.c_str(), path.c_str())) throw std::runtime_error("cannot write " + path);
}
}  // namespace cw::live
