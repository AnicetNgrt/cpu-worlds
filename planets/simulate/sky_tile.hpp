// One simulated kind of sky as drawing reads it: how thick the cloud is in each cell, and the light inside, followed photon by photon for 25 places of the sun.
// Written by sky_tile.cpp, read by check/sky_view.cpp and by the game. The sides are joined.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
namespace cw {
struct SkyTile {
  static constexpr int SUNS = 25, LIGHTS = 3 * SUNS + 2, WIDER = 4;  // suns: straight up, then 8 directions round at each of three heights. Three numbers for each: straight light, young light, old light; then light of the whole sky and of the ground
  static constexpr double HEIGHTS[3] = {50, 22, 6};             // degrees
  struct Head { char magic[8] = {'C', 'W', 'S', 'K', 'Y', '0', '0', '1'}; int32_t n = 0, m = 0, wider = WIDER, rainy = 0; float wide = 0, step = 0, floor = 0, most = 0, wind[2] = {}, cover = 0, base = 0, top = 0; } head;
  std::vector<int8_t> thick, rain;  // n x n x m: light lost per metre = most * (v / 127)^2; below 0 clear air, the further from cloud the lower. rain: what falls, the same with a hundredth of most
  std::vector<uint8_t> light;      // (n / wider)^2 x (m / wider) x LIGHTS. straight: 255 e^(-t / 8). The others: 100 is the light of the sun itself, or of an even white sky or ground
  int64_t at(int64_t x, int64_t y, int64_t z) const { const int64_t w = head.n - 1; return (z * head.n + (y & w)) * head.n + (x & w); }
  static void sun(int s, double* d) { if (!s) { d[0] = d[1] = 0; d[2] = 1; return; } const double e = HEIGHTS[(s - 1) / 8] * M_PI / 180, a = (s - 1) % 8 * M_PI / 4; d[0] = std::cos(e) * std::cos(a); d[1] = std::cos(e) * std::sin(a); d[2] = std::sin(e); }
  // Which stored suns stand round this one, and how much each counts.
  static void suns(const double* d, int* s, float* w) {
    const double e = std::asin(std::min(std::max(d[2], -1.0), 1.0)) * 180 / M_PI, a = (std::atan2(d[1], d[0]) / (M_PI / 4)) + 8; const int i = int(a) & 7, j = (i + 1) & 7; const double f = a - std::floor(a); int r = 0; while (r < 2 && e < HEIGHTS[r]) r++; if (e < HEIGHTS[2]) r = 3;
    const double hi = r ? HEIGHTS[r - 1] : 90, lo = r < 3 ? HEIGHTS[r] : HEIGHTS[2], u = hi > lo ? std::min(std::max((hi - e) / (hi - lo), 0.0), 1.0) : 0; const int low = std::min(r, 2), high = r - 1;
    s[0] = high < 0 ? 0 : 1 + high * 8 + i; s[1] = high < 0 ? 0 : 1 + high * 8 + j; s[2] = 1 + low * 8 + i; s[3] = 1 + low * 8 + j; w[0] = float((1 - u) * (1 - f)); w[1] = float((1 - u) * f); w[2] = float(u * (1 - f)); w[3] = float(u * f);
  }
  void write(const std::string& path) const { FILE* f = fopen(path.c_str(), "wb"); if (!f || fwrite(&head, sizeof head, 1, f) != 1 || fwrite(thick.data(), 1, thick.size(), f) != thick.size() || fwrite(rain.data(), 1, rain.size(), f) != rain.size() || fwrite(light.data(), 1, light.size(), f) != light.size() || fclose(f)) throw std::runtime_error("cannot write " + path); }
  static SkyTile read(const std::string& path) {
    SkyTile t; FILE* f = fopen(path.c_str(), "rb"); if (!f || fread(&t.head, sizeof t.head, 1, f) != 1 || memcmp(t.head.magic, "CWSKY001", 8)) throw std::runtime_error("no sky: " + path);
    const size_t n = size_t(t.head.n), m = size_t(t.head.m), k = size_t(t.head.wider); t.thick.resize(n * n * m); t.rain.resize(t.head.rainy ? n * n * m : 0); t.light.resize(n / k * (n / k) * (m / k) * LIGHTS);
    if (fread(t.thick.data(), 1, t.thick.size(), f) != t.thick.size() || fread(t.rain.data(), 1, t.rain.size(), f) != t.rain.size() || fread(t.light.data(), 1, t.light.size(), f) != t.light.size()) throw std::runtime_error("short sky: " + path);
    fclose(f); return t;
  }
};
}  // namespace cw
