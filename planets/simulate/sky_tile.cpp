// sky_tile [--cells] <kind> <state folder> <minute> <out.sky> [photons for each column of light, 400]
// Makes a tile for drawing (sky_tile.hpp) from a grown sky (skies.cpp).
#include "skies.hpp"
#include "sky_tile.hpp"
#include "ice_settling.hpp"
using namespace cw;
struct Dice { uint64_t s; float operator()() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return float((s >> 40) + 1) * (1.f / 16777217.f); } };
int main(int argc, char** argv) {
  const bool cells=argc>1 && std::string(argv[1])=="--cells";
  if(cells){ --argc;++argv; }
  if (argc < 5) return fprintf(stderr, "sky_tile [--cells] <kind> <folder> <minute> <out.sky> [photons]\n"), 2;
  const std::string profile = argv[1];
  const bool cirrus = profile == "cirrus" || profile == "streak";
  if(cells&&!cirrus)return fprintf(stderr,"--cells requires an ice settling profile\n"), 2;
  const Kind& kind = kind_of(profile); const Sky sky = sky_of(kind); auto b = std::make_unique<CloudBlock>(read_state(sky, argv[2], atoi(argv[3]))); const double photons = argc > 5 ? atof(argv[5]) : 400;
  SkyTile t; auto& h = t.head; const int64_t n = b->n, k = h.wider; h.wide = float(b->dx); h.step = float(b->dz); h.floor = float(kind.bottom);
  // Light lost per metre. Drops: 70 in each cm3, so thicker cloud has larger ones. Ice: plates that act as grains of 35 um. Clear air: what it lacks to make cloud, as a number below 0.
  const bool ice = kind.bottom > 5000; const float least = ice ? 4e-5f : .002f;  // clouds of ice: what falls is the cloud
  auto loss = [&](int64_t i, int64_t j, int64_t l) {
    const int64_t a = b->at(i, j, l); const float T = float(b->T0[l] + b->now[HEAT][a] * b->pi[l]), rho = float(b->rho[l]), c = b->now[CLOUD][a] + (ice ? .6f * b->now[SNOW][a] : 0.f), lack = std::min(b->now[VAPOUR][a] - b->saturated(l, T), 0.f), liquid = std::clamp((T - 240) / 20, 0.f, 1.f);
    if (c < (ice ? 2e-7f : 1e-6f)) { const float g = rho * -lack * 1e3f; return (ice ? -.004f : -.02f) * g; }  // 1 g/m3 short of cloud: as far below 0 as thin cloud is above
    const float g = rho * c, r = 1.1f * std::cbrt(3 * g / (4 * float(M_PI) * 1000 * 70e6f)); return 1.5f * g * (liquid / (1000 * std::max(r, 3e-6f)) + (1 - liquid) / (920 * 35e-6f));
  };
  auto falls = [&](int64_t i, int64_t j, int64_t l) { if (ice) return 0.f; const float g = float(b->rho[l]) * b->now[SNOW][b->at(i, j, l)]; return b->T0[l] > 273 ? 1.5f * g / (1000 * 4e-4f) : 1.5f * g / (200 * 3e-4f); };
  int64_t m = 1; float most = 1e-4f, wet = 0; std::vector<uint8_t> has(size_t(n * n), 0); std::vector<int64_t> layers(size_t(b->m), 0);
  // Give each horizontal column to one thread. Several heights can
  // contain cloud in that column, so accumulate the layer counts separately.
  auto* atLevel = layers.data();
  const int64_t levels = b->m;
#pragma omp parallel for reduction(max : most, wet) reduction(+ : atLevel[:levels])
  for (int64_t j = 0; j < n; j++) for (int64_t l = 0; l < levels; l++) for (int64_t i = 0; i < n; i++) {
    const float e = loss(i, j, l);
    if (e > least) {
      atLevel[l]++;
      has[size_t(j * n + i)] = 1;
    }
    most = std::max(most, e);
    wet = std::max(wet, falls(i, j, l));
  }
  int64_t first = b->m, seen = 0; for (int64_t l = 0; l < b->m; l++) if (layers[size_t(l)] > n * n / 20000) first = std::min(first, l), m = l + 1; for (uint8_t e : has) seen += e;
  if (first == b->m) return fprintf(stderr, "no resolved cloud in %s\n", argv[1]), 1;
  h.n = int32_t(n); h.m = int32_t(std::min((m + 2 + k - 1) / k * k, b->m / k * k)); m = h.m; h.most = std::min(most, .3f); h.rainy = wet > .0005f; h.cover = float(seen) / float(n * n); h.base = float(b->height(first)); h.top = float(b->height(m - 1)); h.wind[0] = float(b->wind[first] + kind.along);
  if(cirrus){
    // Falling crystals have tails above and below the source. Keep all
    // simulated levels until transport has finished.
    if(h.rainy || b->m%k) throw std::runtime_error("invalid ice grid");
    h.m=int32_t(b->m); m=h.m;
  }
  t.thick.resize(size_t(n * n * m)); t.rain.resize(h.rainy ? t.thick.size() : 0); std::vector<float> e(t.thick.size());
#pragma omp parallel for collapse(2)
  for (int64_t l = 0; l < m; l++) for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) {
    const int64_t a = t.at(i, j, l); const float v = loss(i, j, l); t.thick[a] = int8_t(std::copysign(std::min(std::round(127 * std::sqrt(std::fabs(v) / h.most)), 127.f), v)); e[a] = std::max(v, 0.f);
    if (h.rainy) { const float r = falls(i, j, l); t.rain[a] = int8_t(std::min(std::round(127 * std::sqrt(r / (h.most * .01f))), 127.f)); e[a] += r; }
  }
  if(cirrus){
    disperse(*b,t,e,profile=="cirrus"||cells);
    trimIce(t,e);
    m=h.m;
  }
  b.reset(); printf("cover %.2f, base %.0f m, top %.0f m, thickest %.3f per m, rain %.4f\n", h.cover, h.base, h.top, most, wet); fflush(stdout);
  // The light: photons go straight until they meet a drop, turn as large drops turn light, and go on until they leave through the top or the floor.
  const int64_t N = n / k, M = m / k; std::vector<float> peak(size_t(N * N * M), 0.f), all(peak.size(), 0.f);
#pragma omp parallel for collapse(2)
  for (int64_t z = 0; z < M; z++) for (int64_t y = 0; y < N; y++) for (int64_t x = 0; x < N; x++) { const size_t c = size_t((z * N + y) * N + x); for (int64_t q = 0; q < k * k * k; q++) { const float v = e[t.at(x * k + q % k, y * k + q / k % k, z * k + q / k / k)]; peak[c] = std::max(peak[c], v); all[c] += v; } }
  t.light.assign(size_t(N * N * M) * SkyTile::LIGHTS, 0); const double W = double(n) * h.wide, dz = h.step, cell = h.wide * h.wide * dz; const float wx = 1 / h.wide, wz = 1 / h.step;
  for (int s = 0; s < SkyTile::SUNS + 2; s++) {
    double sun[3] = {}; if (s < SkyTile::SUNS) SkyTile::sun(s, sun); const int64_t groups = 1024, each = int64_t(photons * double(N * N) / double(groups)); const double weight = W * W * (s < SkyTile::SUNS ? sun[2] : M_PI) / double(groups * each);
    std::vector<std::vector<float>> tally(size_t(2), std::vector<float>(peak.size(), 0.f));
#pragma omp parallel for schedule(dynamic)
    for (int64_t g = 0; g < groups; g++) {
      Dice dice{uint64_t(g + 1) * 0x9E3779B97F4A7C15ull ^ uint64_t(s + 1) * 0xC2B2AE3D27D4EB4Full}; for (int i = 0; i < 8; i++) dice();
      for (int64_t p = 0; p < each; p++) {
        double x = dice() * W, y = dice() * W, z = s == SkyTile::SUNS + 1 ? 0 : double(m) * dz; float dx, dy, dzz;
        if (s < SkyTile::SUNS) dx = float(-sun[0]), dy = float(-sun[1]), dzz = float(-sun[2]); else { const float c = std::sqrt(dice()), a = 6.2831853f * dice(), q = std::sqrt(1 - c * c); dx = q * std::cos(a); dy = q * std::sin(a); dzz = s == SkyTile::SUNS ? -c : c; }
        int turns = s < SkyTile::SUNS ? 0 : 100;  // light of the sky has no one direction, so all of it is counted
        const double K = double(k) * h.wide, Kz = double(k) * dz;
        for (int step = 0; step < 20000; step++) {
          const int64_t cx = int64_t(std::floor(x / K)), cy = int64_t(std::floor(y / K)), cz = int64_t(std::floor(z / Kz + (dzz < 0 ? -1e-9 : 1e-9))); if (cz < 0 || cz >= M) break; const size_t c = size_t((cz * N + (cy & (N - 1))) * N + (cx & (N - 1)));
          const double out = std::min({std::fabs(dx) < 1e-7f ? 1e9 : (double(cx + (dx > 0)) * K - x) / dx, std::fabs(dy) < 1e-7f ? 1e9 : (double(cy + (dy > 0)) * K - y) / dy, std::fabs(dzz) < 1e-7f ? 1e9 : (double(cz + (dzz > 0)) * Kz - z) / dzz}) + 1e-3;
          const double far = peak[c] > 0 ? -std::log(dice()) / peak[c] : 1e9; if (far >= out) { x += dx * out; y += dy * out; z += dzz * out; continue; }
          x += dx * far; y += dy * far; z += dzz * far; const int64_t l = std::clamp<int64_t>(int64_t(z * wz), 0, m - 1); if (dice() * peak[c] > e[t.at(int64_t(std::floor(x * wx)), int64_t(std::floor(y * wx)), l)]) continue;
          if (turns) {
#pragma omp atomic
            tally[size_t(turns > 5)][c] += 1;
          }
          turns++; const float G = .85f, q = (1 - G * G) / (1 - G + 2 * G * dice()), mu = std::clamp((1 + G * G - q * q) / (2 * G), -1.f, 1.f), si = std::sqrt(1 - mu * mu), a = 6.2831853f * dice(), ca = si * std::cos(a), sa = si * std::sin(a);
          const float sign = std::copysign(1.f, dzz), A = -1 / (sign + dzz), B = dx * dy * A; const float nx = ca * (1 + sign * dx * dx * A) + sa * B + mu * dx, ny = ca * sign * B + sa * (sign + dy * dy * A) + mu * dy, nz = -ca * sign * dx - sa * dy + mu * dzz, r = 1 / std::sqrt(nx * nx + ny * ny + nz * nz); dx = nx * r; dy = ny * r; dzz = nz * r;
        }
      }
    }
    // Light in a cell: collisions there for the loss there. A cell without cloud takes the mean of its neighbours, so that a smooth read near an edge stays right.
    for (int o = 0; o < 2; o++) {
      std::vector<float> now(peak.size()), sure(peak.size()); for (size_t c = 0; c < now.size(); c++) { sure[c] = all[c] * float(cell); now[c] = tally[size_t(o)][c] * float(weight); }
      std::vector<uint8_t> out(peak.size(), 0);
#pragma omp parallel for collapse(2)
      for (int64_t z = 0; z < M; z++) for (int64_t y = 0; y < N; y++) for (int64_t x = 0; x < N; x++) {
        float top = 0, low = 0; for (int r = 0; r < 4 && low < 1e4f; r++) { top = low = 0; for (int64_t w = -r; w <= r; w++) for (int64_t v = -r; v <= r; v++) for (int64_t u = -r; u <= r; u++) { if (z + w < 0 || z + w >= M) continue; const size_t c = size_t(((z + w) * N + ((y + v) & (N - 1))) * N + ((x + u) & (N - 1))); const float f = 1.f / float(1 + 4 * (u * u + v * v + w * w)); top += f * now[c]; low += f * sure[c]; } }
        // Whole light: the sun alone gives 1, an even sky or ground 2 pi.
        const float v = low > 0 ? top / low / (s < SkyTile::SUNS ? 1 : 6.2831853f) : 0; out[size_t((z * N + y) * N + x)] = uint8_t(std::clamp(std::lround(100 * v), 0l, 255l));
      }
      if (s >= SkyTile::SUNS && !o) continue;
      for (size_t c = 0; c < out.size(); c++) t.light[c * SkyTile::LIGHTS + size_t(s < SkyTile::SUNS ? 3 * s + 1 + o : 2 * SkyTile::SUNS + s)] = out[c];
    }
    if (s < SkyTile::SUNS) {  // straight light: the cloud between the middle of a cell and the sun
#pragma omp parallel for collapse(2) schedule(dynamic, 4)
      for (int64_t z = 0; z < M; z++) for (int64_t y = 0; y < N; y++) for (int64_t x = 0; x < N; x++) {
        double px = (double(x) + .5) * double(k), py = (double(y) + .5) * double(k), pz = (double(z) + .5) * double(k), sum = 0; const double go = 1 / std::max({std::fabs(sun[0]) / h.wide, std::fabs(sun[1]) / h.wide, std::fabs(sun[2]) / dz});
        while (true) { px += sun[0] * go / h.wide; py += sun[1] * go / h.wide; pz += sun[2] * go / dz; if (pz >= double(m) || sum * go > 40) break; sum += e[t.at(int64_t(std::floor(px)), int64_t(std::floor(py)), int64_t(pz))]; }
        t.light[size_t((z * N + y) * N + x) * SkyTile::LIGHTS + size_t(3 * s)] = uint8_t(std::lround(255 * std::exp(-sum * go / 8)));
      }
    }
  }
  t.write(argv[4]); printf("%lld x %lld cells of %.0f m, %.0f MB\n", (long long)n, (long long)m, h.wide, double(t.thick.size() + t.rain.size() + t.light.size()) / 1e6);
}
