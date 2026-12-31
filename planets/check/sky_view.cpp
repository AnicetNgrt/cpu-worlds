// Pictures of simulated skies (simulate/sky_tile.hpp) from any height, over a plain sea or land. The game reads the same files by the same rules.
// sky_view tile.sky out.ppm <eye: x y km, z m> <look: compass, up, degrees> <angle of view> <sun: compass, up> <wide> <high> [land]
// The tile is repeated side by side, so a wide view shows it many times: judge single clouds here, the whole sky in the game.
#include <algorithm>
#include <cstdlib>
#include <memory>
#include "../simulate/sky_tile.hpp"
using namespace cw;
struct V { float x, y, z; };
static V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } static V operator*(V a, float s) { return {a.x * s, a.y * s, a.z * s}; } static V operator*(V a, V b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; } static V unit(V a) { return a * (1 / std::sqrt(dot(a, a))); } static V mix(V a, V b, float t) { return a * (1 - t) + b * t; }
static float turn(float g, float mu) { return (1 - g * g) / std::pow(1 + g * g - 2 * g * mu, 1.5f); }
struct Level { int n, m; float wide, step; std::vector<int8_t> thick, rain; std::vector<uint8_t> full; };  // full: a brick of 8 x 8 x 8 cells or a neighbour holds cloud
int main(int argc, char** argv) {
  if (argc < 13) return fprintf(stderr, "sky_view tile.sky out.ppm x y z compass up angle sun_compass sun_up wide high [land]\n"), 2;
  const SkyTile t = SkyTile::read(argv[1]); const auto& h = t.head; const bool land = argc > 13; const int wide = atoi(argv[11]), high = atoi(argv[12]); const float R = 1e7f, most = h.most;
  std::vector<Level> levels; levels.push_back({h.n, h.m, h.wide, h.step, t.thick, t.rain, {}});
  while (levels.back().n > 32 && levels.back().m >= 4) {  // wider cells let the same share of light through as their finer ones
    const Level& a = levels.back(); Level b{a.n / 2, a.m / 2, a.wide * 2, a.step * 2, {}, {}, {}}; b.thick.resize(size_t(b.n) * size_t(b.n * b.m)); if (!a.rain.empty()) b.rain.resize(b.thick.size());
#pragma omp parallel for
    for (int z = 0; z < b.m; z++) for (int y = 0; y < b.n; y++) for (int x = 0; x < b.n; x++) for (int r = 0; r < (a.rain.empty() ? 1 : 2); r++) {
      float s = 0, less = 0; for (int e = 0; e < 8; e++) { const float v = (r ? a.rain : a.thick)[(size_t(2 * z + (e >> 2)) * size_t(a.n) + size_t(2 * y + (e >> 1 & 1))) * size_t(a.n) + size_t(2 * x + (e & 1))]; if (v > 0) s += v * v / 8; else less += v / 8; }
      (r ? b.rain : b.thick)[(size_t(z) * size_t(b.n) + size_t(y)) * size_t(b.n) + size_t(x)] = int8_t(s > 0 ? std::lround(std::sqrt(s)) : std::lround(less));
    }
    levels.push_back(std::move(b));
  }
  for (auto& l : levels) {
    const int N = l.n / 8, M = (l.m + 7) / 8; std::vector<uint8_t> own(size_t(N * N * M), 0); l.full.assign(own.size(), 0);
    for (int z = 0; z < l.m; z++) for (int y = 0; y < l.n; y++) for (int x = 0; x < l.n; x++) { const size_t a = (size_t(z) * size_t(l.n) + size_t(y)) * size_t(l.n) + size_t(x); if (l.thick[a] > 0 || (!l.rain.empty() && l.rain[a] > 2)) own[size_t((z / 8 * N + y / 8) * N + x / 8)] = 1; }
    for (int z = 0; z < M; z++) for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) for (int e = 0; e < 27; e++) { const int w = z + e / 9 - 1; if (w >= 0 && w < M) l.full[size_t((z * N + y) * N + x)] |= own[size_t((w * N + ((y + e / 3 % 3 - 1) & (N - 1))) * N + ((x + e % 3 - 1) & (N - 1)))]; }
  }
  auto look = [](const Level& l, const std::vector<int8_t>& all, V p, float floor) {  // smooth read; p in m
    const float X = p.x / l.wide - .5f, Y = p.y / l.wide - .5f, Z = std::clamp((p.z - floor) / l.step - .5f, -1.f, float(l.m)); const float fx = std::floor(X), fy = std::floor(Y), fz = std::floor(Z), u = X - fx, v = Y - fy, w = Z - fz; const int x = int(fx), y = int(fy), z = int(fz), k = l.n - 1; float s = 0;
    for (int e = 0; e < 8; e++) { const int c = z + (e >> 2); const float q = (e & 1 ? u : 1 - u) * (e & 2 ? v : 1 - v) * (e & 4 ? w : 1 - w); s += q * (c < 0 || c >= l.m ? -60.f : float(all[(size_t(c) * size_t(l.n) + size_t((y + (e >> 1 & 1)) & k)) * size_t(l.n) + size_t((x + (e & 1)) & k)])); } return s;
  };
  const float rad = float(M_PI) / 180, az = float(atof(argv[6])) * rad, el = float(atof(argv[7])) * rad, tan_ = std::tan(float(atof(argv[8])) * rad / 2), sa = float(atof(argv[9])) * rad, se = float(atof(argv[10])) * rad;
  const V eye{float(atof(argv[3])) * 1e3f, float(atof(argv[4])) * 1e3f, float(atof(argv[5]))}, sun{std::sin(sa) * std::cos(se), std::cos(sa) * std::cos(se), std::sin(se)}, ahead{std::sin(az) * std::cos(el), std::cos(az) * std::cos(el), std::sin(el)}, right{std::cos(az), -std::sin(az), 0}, up{-std::sin(az) * std::sin(el), -std::cos(az) * std::sin(el), std::cos(el)};
  int s4[4]; float w4[4]; { const double d[3] = {sun.x, sun.y, sun.z}; SkyTile::suns(d, s4, w4); }
  const int K = h.wider, N = h.n / K, M = h.m / K; const float Kw = float(K) * h.wide, Kz = float(K) * h.step, top = h.floor + float(h.m) * h.step;
  struct Lit { float straight, young, old, sky, ground; };
  auto light = [&](V p) {
    const float X = p.x / Kw - .5f, Y = p.y / Kw - .5f, Z = std::clamp((p.z - h.floor) / Kz - .5f, 0.f, float(M) - 1.001f); const float fx = std::floor(X), fy = std::floor(Y), fz = std::floor(Z), u = X - fx, v = Y - fy, w = Z - fz; float o[5] = {};
    for (int e = 0; e < 8; e++) { const uint8_t* c = &t.light[((size_t(fz) + size_t(e >> 2)) * size_t(N * N) + size_t(((int(fy) + (e >> 1 & 1)) & (N - 1)) * N + ((int(fx) + (e & 1)) & (N - 1)))) * SkyTile::LIGHTS]; const float q = (e & 1 ? u : 1 - u) * (e & 2 ? v : 1 - v) * (e & 4 ? w : 1 - w); for (int i = 0; i < 4; i++) for (int j = 0; j < 3; j++) o[j] += q * w4[i] * float(c[3 * s4[i] + j]); o[3] += q * float(c[3 * SkyTile::SUNS]); o[4] += q * float(c[3 * SkyTile::SUNS + 1]); }
    return Lit{o[0] / 255, o[1] / 100, o[2] / 100, o[3] / 100, o[4] / 100};
  };
  // Sunlight through the air, bluer sky the higher.
  const float air = 1 / (sun.z + .15f * std::pow(std::max(3.9f + std::asin(sun.z) / rad, .1f), -1.25f)); const V white{std::exp(-.045f * air) * 3.3f, std::exp(-.10f * air) * 3.25f, std::exp(-.22f * air) * 3.3f};
  auto heaven = [&](V d) { const float c = std::clamp(d.z, 0.f, 1.f), q = std::exp(-5.5f * c), mu = dot(d, sun), day = std::clamp(sun.z * 2.2f + .12f, 0.f, 1.f); V s = mix(V{.085f, .19f, .44f}, V{.42f, .56f, .72f}, q) * (day * (.75f + .3f * mu * mu)); return s + white * (.012f * turn(.76f, mu) * (.3f + q)); };
  const V dome = mix(V{.13f, .24f, .46f}, V{.28f, .36f, .46f}, .3f) * std::clamp(sun.z * 2.2f + .12f, 0.f, 1.f), floor_ = land ? V{.075f, .085f, .040f} : V{.012f, .026f, .040f}; const V bounce = floor_ * (white * (sun.z * (1 - h.cover * .6f)) + dome * 3.14f) * (1 / 3.14159f);
  std::vector<float> pic(size_t(3 * wide * high)); int64_t steps = 0;
#pragma omp parallel for schedule(dynamic, 2) reduction(+ : steps)
  for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++) {
    const V d = unit(ahead + right * ((2 * (float(x) + .5f) / float(wide) - 1) * tan_ * float(wide) / float(high)) + up * ((1 - 2 * (float(y) + .5f) / float(high)) * tan_)); const float pixel = 2 * tan_ / float(high), mu = dot(d, sun), p0 = turn(.86f, mu) * .97f + .03f, p1 = turn(.55f, mu), p2 = turn(.12f, mu);
    auto place = [&](float s) { V p = eye + d * s; p.z += s * s * (1 - d.z * d.z) / (2 * R); return p; };
    float s = 0, end = 4e5f; { const float a = (1 - d.z * d.z) / (2 * R), b = d.z, c = eye.z, q = b * b - 4 * a * c; if (b < 0 && q > 0) end = std::min(end, 2 * c / (-b + std::sqrt(q))); } const float hit = end;
    float see = 1, mean = 0, seen = 0; V sum{0, 0, 0};
    while (s < end && see > .004f) {
      V p = place(s); const float size = s * pixel; const Level* l = &levels[size_t(std::clamp(int(std::floor(std::log2(std::max(size * 1.4f / h.wide, 1.f)))), 0, int(levels.size()) - 1))]; steps++;
      if (p.z > top) { if (d.z + s * (1 - d.z * d.z) / R >= 0) break; s += std::max((p.z - top) / std::max(-d.z, 1e-3f) * .9f, 20.f); continue; }
      if (p.z < h.floor) { if (d.z + s * (1 - d.z * d.z) / R <= 0 && eye.z < h.floor) { s = end; break; } s += std::max(std::min((h.floor - p.z) / std::max(std::fabs(d.z), 1e-3f) * .9f, 3000.f), 20.f); continue; }
      const int B = l->n / 8; const float bw = 8 * l->wide, bz = 8 * l->step; const int bx = int(std::floor(p.x / bw)), by = int(std::floor(p.y / bw)), bk = std::clamp(int((p.z - h.floor) / bz), 0, (l->m + 7) / 8 - 1);
      if (!l->full[size_t((bk * B + (by & (B - 1))) * B + (bx & (B - 1)))]) {
        auto wall = [](float q, int b, float w, float v) { return std::fabs(v) < 1e-6f ? 1e9f : (float(b + (v > 0)) * w - q) / v; }; s += std::max(std::min({wall(p.x, bx, bw, d.x), wall(p.y, by, bw, d.y), wall(p.z - h.floor, bk, bz, d.z)}), 0.f) + .25f * l->wide; continue;
      }
      const float v = look(*l, l->thick, p, h.floor); const float loss = v > 0 ? most * v * v / 16129 : 0; float wet = 0; if (!l->rain.empty()) { const float r = look(*l, l->rain, p, h.floor); wet = r > 0 ? most * .01f * r * r / 16129 : 0; }
      const float go = std::max(size * .5f, l->wide * (v < -40 ? .9f : v < 0 ? .5f : .4f));
      if (loss + wet > 1e-6f) {
        const V q = place(s + go * .5f); const Lit g = light(q);
        // Straight light: the nearest cloud toward the sun cell by cell, farther cloud from the store of light.
        const float reach = float(K) * h.wide, near[4] = {.08f, .27f, .52f, .85f}, part[4] = {.17f, .21f, .30f, .32f}; float tau = 0; for (int e = 0; e < 4; e++) { const float n = look(*l, l->thick, q + sun * (near[e] * reach), h.floor); if (n > 0) tau += part[e] * reach * most * n * n / 16129; }
        const float far = std::max(light(q + sun * reach).straight, 1e-3f), f2 = far * far, f8 = f2 * f2 * f2 * f2, own = std::exp(-tau), shape = .55f + .45f * std::exp(-.22f * tau) * 1.25f;
        const V glow = white * ((own * f8 * p0 + g.young * p1 * shape + g.old * p2 * (.8f + .2f * shape)) * (1 / 12.566f)) + dome * g.sky + bounce * g.ground;
        const float a = 1 - std::exp(-(loss + wet) * go); sum = sum + glow * (see * a); mean += s * see * a; seen += see * a; see *= 1 - a;
      }
      s += go;
    }
    V back; if (hit < 4e5f) {
      const V g = place(hit); float lit = 1; const V over = g + sun * ((h.base - 60) / std::max(sun.z, .05f)); { const Lit q = light(over); const float a = q.straight * q.straight; lit = a * a * a * a * .92f + .08f; }
      if (land) back = floor_ * (white * (sun.z * lit) + dome * 3.14f) * (1 / 3.14159f); else { const float c = std::fabs(d.z), fres = .02f + .98f * std::pow(1 - c, 5.f); const V m{d.x, d.y, std::max(-d.z, .02f)}; back = floor_ * (white * (sun.z * lit) + dome * 3.14f) * .32f + mix(heaven(m), dome, .4f) * std::min(fres, .5f) + white * (lit * .05f * turn(.9f, dot(m, sun)) * .1f); }
      const float thin = std::min(1.f, 7000 / std::max(eye.z, 1.f)), a = std::exp(-hit * thin / 9e4f); back = back * V{a, std::pow(a, 1.25f), std::pow(a, 1.6f)} + heaven({d.x, d.y, 0}) * (1 - a);
    } else back = heaven(d);
    if (seen > 0) { const float far = mean / seen, thin = std::min(1.f, 7000 / std::max(eye.z, 1.f)), a = std::exp(-far * thin / 1.1e5f); sum = sum * V{a, std::pow(a, 1.25f), std::pow(a, 1.6f)} + heaven(unit({d.x, d.y, .03f})) * ((1 - a) * (1 - see)); }
    const V o = sum + back * see; const size_t c = size_t(3 * (y * wide + x)); pic[c] = o.x; pic[c + 1] = o.y; pic[c + 2] = o.z;
  }
  std::vector<uint8_t> out(pic.size()); for (size_t c = 0; c < pic.size(); c++) { float s = pic[c] * .62f; s = s * (2.51f * s + .03f) / (s * (2.43f * s + .59f) + .14f); out[c] = uint8_t(255 * std::pow(std::clamp(s, 0.f, 1.f), 1 / 2.2f) + .5f); }
  printf("%.1f steps for each pixel\n", double(steps) / double(wide * high)); FILE* f = fopen(argv[2], "wb"); fprintf(f, "P6 %d %d 255\n", wide, high); fwrite(out.data(), 1, out.size(), f); fclose(f);
}
