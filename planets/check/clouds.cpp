// Offline picture of a block of clouds from simulate/gas_clouds.cpp. Straight light, honest shadows, no added detail.
// clouds block.air out.ppm <camera x y z in km> <look: compass degrees, up degrees> <angle of view> [wide high]
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../state/air.hpp"
struct V { float x, y, z; };
static V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } static V operator*(V a, float s) { return {a.x * s, a.y * s, a.z * s}; }
static V mul(V a, V b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; } static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; } static V unit(V a) { return a * (1 / std::sqrt(dot(a, a))); }
int main(int argc, char** argv) {
  if (argc < 9) return fprintf(stderr, "clouds block.air out.ppm x y z compass up angle [wide high]\n"), 2;
  const cw::AirBlock block = cw::AirBlock::read(argv[1]); const int64_t n = block.head.cells, m = block.head.layers;
  const float dx = float(cw::RADIUS[block.head.planet] * M_PI / 2 / double(uint64_t(256) << block.head.level)), dz = float(block.head.step), floor_ = float(block.head.floor), top = floor_ + float(m) * dz;
  // Two fields: extinction, and how much of it is brown sulphide.
  std::vector<float> ext(size_t(n * n * m)), brown(ext.size());
#pragma omp parallel for collapse(2)
  for (int64_t k = 0; k < m; k++) for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) { cw::Air a = block.at(float(i), float(j), float(k)); size_t c = size_t((k * n + j) * n + i); ext[c] = a.all(); brown[c] = a.part[cw::SULPHIDE] / std::max(ext[c], 1e-12f); }
  // Extinction is mixed on a log scale, as in state/air.hpp.
  std::vector<float> logs(ext.size()); for (size_t c = 0; c < ext.size(); c++) logs[c] = std::log2(ext[c] + 1e-7f);
  auto read = [&](const std::vector<float>& a, V p) {
    float x = p.x / dx - 0.5f, y = p.y / dx - 0.5f, z = (p.z - floor_) / dz - 0.5f; if (z < 0 || z >= float(m - 1)) return 0.f;
    float fx = std::floor(x), fy = std::floor(y); int64_t i = int64_t(fx) & (n - 1), j = int64_t(fy) & (n - 1), k = int64_t(z), i1 = (i + 1) & (n - 1), j1 = (j + 1) & (n - 1); x -= fx; y -= fy; z -= float(k);
    auto row = [&](int64_t kk, int64_t jj) { const float* q = &a[(kk * n + jj) * n]; return q[i] + x * (q[i1] - q[i]); };
    float lo = row(k, j) + y * (row(k, j1) - row(k, j)), hi = row(k + 1, j) + y * (row(k + 1, j1) - row(k + 1, j)); return lo + z * (hi - lo);
  };
  auto thick = [&](V p) { return p.z < floor_ + 0.5f * dz || p.z > top - 0.6f * dz ? 0.f : std::max(0.f, std::exp2(read(logs, p)) - 1e-7f); };
  const V sun = unit({-0.75f, 0.35f, 0.38f});
  // Shade toward the sun for every cell, then read with the same smoothness as the clouds.
  std::vector<float> shade(ext.size());
#pragma omp parallel for collapse(2) schedule(dynamic, 8)
  for (int64_t k = 0; k < m; k++) for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) {
    V p{(float(i) + .5f) * dx, (float(j) + .5f) * dx, floor_ + (float(k) + .5f) * dz}; float d = 0, s = 0.5f * dx;
    for (int q = 0; q < 90 && d < 60; q++) { V a = p + sun * s; if (a.z > top) break; float w = 0.7f * dx * (1 + 0.03f * float(q)); d += thick(a) * w; s += w; }
    shade[(k * n + j) * n + i] = d;
  }
  // Share of the open sky seen from each cell: shade straight up, spread out.
  std::vector<float> roof(ext.size());
#pragma omp parallel for
  for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) { float d = 0; for (int64_t k = m - 1; k >= 0; k--) { size_t c = size_t((k * n + j) * n + i); d += ext[c] * dz; roof[c] = d; } }
  const int wide = argc > 9 ? atoi(argv[9]) : 1280, high = argc > 10 ? atoi(argv[10]) : 720; V eye{float(atof(argv[3]) * 1e3), float(atof(argv[4]) * 1e3), float(atof(argv[5]) * 1e3)};
  float az = float(atof(argv[6]) * M_PI / 180), el = float(atof(argv[7]) * M_PI / 180), tan_ = std::tan(float(atof(argv[8]) * M_PI / 360));
  V ahead{std::sin(az) * std::cos(el), std::cos(az) * std::cos(el), std::sin(el)}, right{std::cos(az), -std::sin(az), 0}, up{-std::sin(az) * std::sin(el), -std::cos(az) * std::sin(el), std::cos(el)};
  std::vector<uint8_t> pic(size_t(3 * wide * high));
#pragma omp parallel for schedule(dynamic, 4)
  for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++) {
    V d = unit(ahead + right * ((2 * (float(x) + .5f) / float(wide) - 1) * tan_ * float(wide) / float(high)) + up * ((1 - 2 * (float(y) + .5f) / float(high)) * tan_));
    V see{1, 1, 1}, light{0, 0, 0}; float t = 0, mu = dot(d, sun); if (eye.z > top) { if (d.z >= 0) t = 1e9f; else t = (top - eye.z) / d.z; }
    auto hg = [&](float g) { return (1 - g * g) / std::pow(1 + g * g - 2 * g * mu, 1.5f); };
    const float p1 = 0.7f * hg(0.8f) + 0.3f * hg(-0.2f), p2 = 0.7f * hg(0.4f) + 0.3f * hg(-0.1f);
    // Clear air: hydrogen scatters blue, 1.8e-7 per m in green at 1 bar.
    while (t < 2.5e6f && see.y > 0.004f) {
      V p = eye + d * t; float w = std::max(0.4f * dx, t * 0.004f); if (p.z < floor_ || p.z > top + 1) break;
      float e = thick(p), air = std::exp(-p.z / 72e3f); V blue = V{0.75e-7f, 1.8e-7f, 4.2e-7f} * (air * w); float o = e * w;
      if (o > 0.7f) w *= 0.7f / o, w = std::max(w, 0.08f * dx), o = e * w;
      float sh = 0; const float near = 0.6f * dx; if (e > 1e-6f) { for (int q = 0; q < 5; q++) sh += thick(p + sun * ((float(q) + .5f) * near)) * near; sh += read(shade, p + sun * (5 * near)); } else sh = read(shade, p);
      float rf = read(roof, p), br = read(brown, p);
      V tint{1 - 0.10f * br, 1 - 0.32f * br, 1 - 0.55f * br};
      // Light that bounced many times gets deeper into the cloud than straight light (after Wrenninge 2013).
      float in = 0.25f * (p1 * std::exp(-sh) + 0.55f * p2 * std::exp(-0.25f * sh) + 0.6f * std::exp(-0.05f * sh)), sky = 0.16f / (1 + 0.12f * rf);
      V glow = mul(V{3.6f, 3.35f, 2.95f} * in + V{0.55f, 0.75f, 1.05f} * sky, tint) * (1 - std::exp(-o)) + mul(blue, V{3.6f, 3.35f, 2.95f}) * (0.2f * (1 + mu * mu) * std::exp(-0.1f * sh));
      light = light + mul(see, glow); see = mul(see, V{std::exp(-o - blue.x), std::exp(-o - blue.y), std::exp(-o - blue.z)}); t += w;
    }
    V sky{0.02f, 0.03f, 0.05f}; if (d.z < 0) sky = {0.10f, 0.07f, 0.05f}; light = light + mul(see, sky);
    float c[3] = {light.x, light.y, light.z}; for (int k = 0; k < 3; k++) { float v = 0.75f * c[k]; v = v * (2.51f * v + 0.03f) / (v * (2.43f * v + 0.59f) + 0.14f); pic[size_t(3 * (y * wide + x) + k)] = uint8_t(255 * std::pow(std::clamp(v, 0.f, 1.f), 1 / 2.2f)); }
  }
  FILE* f = fopen(argv[2], "wb"); fprintf(f, "P6 %d %d 255\n", wide, high); fwrite(pic.data(), 1, pic.size(), f); fclose(f);
}
