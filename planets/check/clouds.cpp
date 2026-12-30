// Offline picture of a block of clouds from simulate/gas_clouds.cpp. Straight light, honest shadows, no added detail.
// clouds block.air eddies.i16 out.ppm <camera x y z in km> <look: compass degrees, up degrees> <angle of view> [wide high]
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
  if (argc < 10) return fprintf(stderr, "clouds block.air eddies.i16 out.ppm x y z compass up angle [wide high] [tiled: the block repeats sideways]\n"), 2;
  const cw::AirBlock block = cw::AirBlock::read(argv[1]); const int64_t n = block.head.cells, m = block.head.layers; const bool tiled = argc > 12; const cw::Eddies eddies = cw::Eddies::read(argv[2]);
  const float dx = float(cw::RADIUS[block.head.planet] * M_PI / 2 / double(uint64_t(256) << block.head.level)), dz = float(block.head.step), floor_ = float(block.head.floor), top = floor_ + float(m) * dz;
  auto turn = [&](float x) { if (!tiled) return x; x = std::fmod(x, float(n)); return x < 0 ? x + float(n) : x; };
  auto air = [&](V p) { return block.at(turn(p.x / dx), turn(p.y / dx), (p.z - floor_) / dz); };
  auto fine = [&](V p, float size) { float x = turn(p.x / dx), y = turn(p.y / dx), z = (p.z - floor_) / dz, v[4]; block.blow(x, y, z, v); block.stir(eddies, x, y, z, v, block.head.time, size); return block.at(turn(x), turn(y), z); };
  // Bricks with cloud in them or beside them; eddies move air by 5 cells at most. Everywhere else a ray takes long steps.
  const int nb = block.nb, mb = block.mb; std::vector<uint8_t> busy(block.place.size());
  for (int k = 0; k < mb; k++) for (int j = 0; j < nb; j++) for (int i = 0; i < nb; i++) if (block.place[size_t((k * nb + j) * nb + i)] >= 0)
    for (int c = 0; c < 27; c++) { int x = i + c % 3 - 1, y = j + c / 3 % 3 - 1, z = std::clamp(k + c / 9 - 1, 0, mb - 1); if (tiled) x = (x + nb) % nb, y = (y + nb) % nb; if (x >= 0 && y >= 0 && x < nb && y < nb) busy[size_t((z * nb + y) * nb + x)] = 1; }
  auto maybe = [&](V p) { float x = turn(p.x / dx), y = turn(p.y / dx), z = (p.z - floor_) / dz; return block.inside(x, y, z) && busy[size_t((int(z) / 8 * nb + int(y) / 8) * nb + int(x) / 8)]; };
  // Shade toward the sun and straight up, on cells twice as wide.
  const int64_t N = n / 2, M = m / 2; std::vector<float> shade(size_t(N * N * M)), roof(shade.size()); const V sun = unit({-0.75f, 0.35f, 0.38f});
  auto read = [&](const std::vector<float>& a, V p) {
    float x = turn(p.x / dx) / 2 - 0.5f, y = turn(p.y / dx) / 2 - 0.5f, z = std::clamp((p.z - floor_) / dz / 2 - 0.5f, 0.f, float(M) - 1.001f); if (!tiled) x = std::clamp(x, 0.f, float(N) - 1.001f), y = std::clamp(y, 0.f, float(N) - 1.001f);
    int64_t i = int64_t(std::floor(x)), j = int64_t(std::floor(y)), k = int64_t(z); float fx = x - float(i), fy = y - float(j), fz = z - float(k), l = 0;
    for (int64_t r = 0; r < 2; r++) for (int64_t s = 0; s < 2; s++) for (int64_t t = 0; t < 2; t++) l += (t ? fx : 1 - fx) * (s ? fy : 1 - fy) * (r ? fz : 1 - fz) * a[size_t(((k + r) * N + ((j + s) & (N - 1))) * N + ((i + t) & (N - 1)))];
    return l;
  };
#pragma omp parallel for collapse(2) schedule(dynamic, 8)
  for (int64_t j = 0; j < N; j++) for (int64_t i = 0; i < N; i++) { float up = 0; for (int64_t k = M - 1; k >= 0; k--) {
    const V p{float(2 * i + 1) * dx, float(2 * j + 1) * dx, floor_ + float(2 * k + 1) * dz}; float d = 0, s = 0.5f * dx; const size_t c = size_t((k * N + j) * N + i);
    for (int q = 0; q < 90 && d < 60; q++) { V a = p + sun * s; if (a.z > top) break; float w = 0.8f * dx * (1 + 0.04f * float(q)); d += air(a).all() * w; s += w; }
    shade[c] = d; up += air(p).all() * 2 * dz; roof[c] = up; } }
  const int wide = argc > 10 ? atoi(argv[10]) : 1280, high = argc > 11 ? atoi(argv[11]) : 720; V eye{float(atof(argv[4]) * 1e3), float(atof(argv[5]) * 1e3), float(atof(argv[6]) * 1e3)};
  float az = float(atof(argv[7]) * M_PI / 180), el = float(atof(argv[8]) * M_PI / 180), tan_ = std::tan(float(atof(argv[9]) * M_PI / 360));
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
      V p = eye + d * t; const float size = t * 2 * tan_ / float(high); const bool cloudy = maybe(p); float w = cloudy ? std::clamp(2 * size, 4.f, 0.3f * dx) : 3 * dx; if (p.z < floor_ || p.z > top + 1) break;
      const cw::Air here = cloudy ? fine(p, size) : cw::Air{}; const float e = here.all(); V blue = V{0.75e-7f, 1.8e-7f, 4.2e-7f} * (std::exp(-p.z / 72e3f) * w); float o = e * w;
      if (o > 0.7f) w *= 0.7f / o, w = std::max(w, size), o = e * w;
      float sh = 0; if (e > 1e-6f) { float a = 0, l = std::max(2 * size, 10.f); while (a < 2.5f * dx && sh < 20) sh += fine(p + sun * (a + 0.5f * l), std::max(size, 0.3f * l)).all() * l, a += l, l *= 1.7f; sh += read(shade, p + sun * a); } else sh = read(shade, p);
      float rf = read(roof, p), br = here.part[cw::SULPHIDE] / std::max(e, 1e-12f);
      V tint{1 - 0.10f * br, 1 - 0.32f * br, 1 - 0.55f * br};
      // Light that bounced many times gets deeper into the cloud than straight light (after Wrenninge 2013).
      float in = 0.25f * (p1 * std::exp(-sh) + 0.55f * p2 * std::exp(-0.25f * sh) + 0.6f * std::exp(-0.05f * sh)), sky = 0.16f / (1 + 0.12f * rf);
      V glow = mul(V{3.6f, 3.35f, 2.95f} * in + V{0.55f, 0.75f, 1.05f} * sky, tint) * (1 - std::exp(-o)) + mul(blue, V{3.6f, 3.35f, 2.95f}) * (0.2f * (1 + mu * mu) * std::exp(-0.1f * sh));
      light = light + mul(see, glow); see = mul(see, V{std::exp(-o - blue.x), std::exp(-o - blue.y), std::exp(-o - blue.z)}); t += w;
    }
    V sky{0.02f, 0.03f, 0.05f}; if (d.z < 0) sky = {0.10f, 0.07f, 0.05f}; light = light + mul(see, sky);
    float c[3] = {light.x, light.y, light.z}; for (int k = 0; k < 3; k++) { float v = 0.75f * c[k]; v = v * (2.51f * v + 0.03f) / (v * (2.43f * v + 0.59f) + 0.14f); pic[size_t(3 * (y * wide + x) + k)] = uint8_t(255 * std::pow(std::clamp(v, 0.f, 1.f), 1 / 2.2f)); }
  }
  FILE* f = fopen(argv[3], "wb"); fprintf(f, "P6 %d %d 255\n", wide, high); fwrite(pic.data(), 1, pic.size(), f); fclose(f);
}
