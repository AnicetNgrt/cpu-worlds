// Offline picture of a piece of the ring from simulate/ring_blocks.cpp, laid side by side with its sliding copies. Blocks are drawn as balls.
// ring_view in.blocks out.ppm <camera x y z in m> <compass> <up> <angle of view> [wide high]
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>
struct V { double x, y, z; };
static V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } static V operator*(V a, double s) { return {a.x * s, a.y * s, a.z * s}; } static V operator-(V a, V b) { return a + b * -1; }
static double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; } static V unit(V a) { return a * (1 / std::sqrt(dot(a, a))); }
int main(int argc, char** argv) {
  if (argc < 9) return fprintf(stderr, "ring_view in.blocks out.ppm x y z compass up angle [wide high]\n"), 2;
  FILE* f = fopen(argv[1], "rb"); double h[6]; if (!f || fread(h, 8, 6, f) != 6) return perror(argv[1]), 1;
  const double side = h[0], slide = h[2]; std::vector<float> b(size_t(h[5]) * 4); if (fread(b.data(), 4, b.size(), f) != b.size()) return 1; fclose(f);
  // Flat cells of 2 m; every block is listed in all cells it touches.
  const int n = int(side / 2); const double cell = side / n; std::vector<std::vector<int32_t>> in(size_t(n) * n); double top = 0;
  for (size_t i = 0; i < b.size() / 4; i++) { double x = b[4 * i], y = b[4 * i + 1], r = b[4 * i + 3]; top = std::max(top, std::fabs(b[4 * i + 2]) + r); for (int q = int(std::floor((y - r) / cell)); q <= int((y + r) / cell); q++) for (int p = int(std::floor((x - r) / cell)); p <= int((x + r) / cell); p++) if (p >= 0 && p < n) in[size_t((q % n + n) % n) * n + p].push_back(int32_t(i)); }
  auto hit = [&](V o, V d, double most, V& normal) {  // walks the cells along the ray
    double t = 0; if (std::fabs(o.z) > top) { if (o.z * d.z >= 0) return -1.0; t = (std::fabs(o.z) - top) / std::fabs(d.z); }
    double end = std::min(most, d.z > 0 ? (top - o.z) / d.z : d.z < 0 ? (-top - o.z) / d.z : most), flat = std::hypot(d.x, d.y), step = flat > 0 ? 0.7 * cell / flat : 1e9;
    for (int k = 0; k < 6000 && t < end; k++, t += step) {
      V p = o + d * (t + 0.35 * step); double turn = std::floor(p.x / side), sx = turn * side, y = p.y + turn * slide, sy = std::floor(y / side) * side; int i = std::min(n - 1, int((p.x - sx) / cell)), j = std::min(n - 1, int((y - sy) / cell)); double best = 1e30; int32_t who = -1; V c{};
      for (int32_t q : in[size_t(j) * n + i]) { double wrap = std::remainder(b[4 * q + 1] - (y - sy), side); V m{b[4 * q] + sx, p.y + wrap, b[4 * q + 2]}, l = m - o; double a = dot(l, d), r = b[4 * q + 3], u = r * r - dot(l, l) + a * a; if (u > 0) { double s = a - std::sqrt(u); if (s > 1e-3 && s < best) best = s, who = q, c = m; } }
      if (who >= 0 && best < most && best < t + 3 * step) { normal = unit(o + d * best - c); return best; }
    }
    return -1.0;
  };
  const int wide = argc > 9 ? atoi(argv[9]) : 1280, high = argc > 10 ? atoi(argv[10]) : 720; V eye{atof(argv[3]), atof(argv[4]), atof(argv[5])}; double az = atof(argv[6]) * M_PI / 180, el = atof(argv[7]) * M_PI / 180, ta = std::tan(atof(argv[8]) * M_PI / 360);
  V ahead{std::sin(az) * std::cos(el), std::cos(az) * std::cos(el), std::sin(el)}, right{std::cos(az), -std::sin(az), 0}, up{-std::sin(az) * std::sin(el), -std::cos(az) * std::sin(el), std::cos(el)}, sun = unit({-0.8, 0.3, 0.4}); std::vector<uint8_t> pic(size_t(3) * wide * high);
#pragma omp parallel for schedule(dynamic, 4)
  for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++) {
    double sum = 0; for (int s = 0; s < 4; s++) {
      V d = unit(ahead + right * ((2 * (x + .25 + .5 * (s & 1)) / wide - 1) * ta * wide / high) + up * ((1 - 2 * (y + .25 + .5 * (s >> 1)) / high) * ta)), m, q; double t = hit(eye, d, 2e4, m);
      if (t > 0) { double c = std::max(0.0, dot(m, sun)); if (c > 0 && hit(eye + d * t + m * 0.01, sun, 400, q) > 0) c = 0; sum += 0.75 * c + 0.03; }  // a little light from the other blocks
    }
    double v = std::pow(std::min(1.0, sum / 4 * 1.2), 1 / 2.2); uint8_t* o = &pic[size_t(3) * (size_t(y) * wide + x)]; o[0] = uint8_t(255 * v); o[1] = uint8_t(250 * v); o[2] = uint8_t(238 * v);
  }
  f = fopen(argv[2], "wb"); fprintf(f, "P6 %d %d 255\n", wide, high); fwrite(pic.data(), 1, pic.size(), f); fclose(f);
}
