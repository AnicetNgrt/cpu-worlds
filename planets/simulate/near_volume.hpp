// Shared by the first atlas build and by cloud volumes added to a forecast.
// Write the same density, rain, occupancy and sunlight hierarchy in both.
#pragma once
#include <algorithm>
#include <map>
#include <numeric>
#include "../state/sphere.hpp"
#include "near_sky.hpp"
#include "sky_tile.hpp"
using namespace cw;
enum { TRADE, FAIR, STREETS, TOWERS, STORM, CLOSED, OPEN, LAYER, ICE, KINDS_, NONE = 15 };
static const char* NAMES[] = {"trade", "fair", "streets", "towers", "storm", "closed", "open", "layer", "ice"};
struct Out { FILE* f; int64_t at = 0; void put(const void* p, size_t n) { if (fwrite(p, 1, n, f) != n) { perror("near_sky"); exit(1); } at += int64_t(n); } void even() { static const char zero[4096] = {}; if (at % 4096) put(zero, size_t(4096 - at % 4096)); } };
// Which columns belong to one cloud: every column goes up to the thicker neighbour; hills whose saddle is higher than half of the lower one are one cloud.
static std::vector<uint8_t> clouds(const SkyTile& t, const NearKind& k, bool mixedLayer = false) {
  const int N = k.N, w = N - 1, W = t.head.wider; std::vector<float> deep(size_t(N * N), 0.f), top(deep.size(), 0.f);
  for (int z = 0; z < t.head.m; z++) for (int y = 0; y < t.head.n; y++) for (int x = 0; x < t.head.n; x++) { const float v = float(t.thick[t.at(x, y, z)]); if (v <= 0) continue; const size_t c = size_t(y / W * N + x / W); deep[c] += v * v / 16129 * k.most * k.step / float(W * W); top[c] = std::max(top[c], (float(z) + 1) * k.step + k.floor); }
  std::vector<int> order(deep.size()), own(deep.size(), -1), up(deep.size()); std::iota(order.begin(), order.end(), 0); std::iota(up.begin(), up.end(), 0); std::sort(order.begin(), order.end(), [&](int a, int b) { return deep[size_t(a)] != deep[size_t(b)] ? deep[size_t(a)] > deep[size_t(b)] : a < b; });
  auto root = [&](int c) { while (up[size_t(c)] != c) c = up[size_t(c)] = up[size_t(up[size_t(c)])]; return c; };
  auto near = [&](int c, int e) { static const int X[8] = {1, -1, 0, 0, 1, 1, -1, -1}, Y[8] = {0, 0, 1, -1, 1, -1, 1, -1}; return ((c / N + Y[e]) & w) * N + ((c % N + X[e]) & w); };
  for (int c : order) { if (deep[size_t(c)] < .05f) break; int best = -1; for (int e = 0; e < 8; e++) { const int q = near(c, e); if (own[size_t(q)] < 0) continue; const int r = root(own[size_t(q)]); if (best < 0) best = r; else if (r != best) { const int low = deep[size_t(r)] < deep[size_t(best)] ? r : best, hi = low == r ? best : r; if (deep[size_t(c)] > .5f * deep[size_t(low)] || deep[size_t(low)] < 1) up[size_t(low)] = hi; best = hi; } } own[size_t(c)] = best < 0 ? c : best; }
  struct Cloud { double x = 0, y = 0, weight = 0; int many = 0; float top = 0; }; std::map<int, Cloud> all;
  auto off = [&](int a, int b) { return ((a - b + N / 2) & w) - N / 2; };
  for (int c : order) if (own[size_t(c)] >= 0) { const int r = own[size_t(c)] = root(own[size_t(c)]); Cloud& q = all[r]; const double d = deep[size_t(c)]; q.x += d * off(c % N, r % N); q.y += d * off(c / N, r / N); q.weight += d; q.many++; q.top = std::max(q.top, top[size_t(c)]); }
  // At low cover a single size ranking retains the same few largest
  // thermals in every weather square. Thin each octave of cloud area
  // independently instead. Within an octave, the thickest cores survive
  // drying longest. The retained share is measured by area, not count.
  std::vector<std::pair<double, int>> line;
  double covered=0;
  if (mixedLayer) {
    std::map<int, std::vector<int>> groups;
    for (const auto& [r,q] : all) groups[int(std::log2(q.many))].push_back(r);
    for (auto& [size,group] : groups) {
      std::sort(group.begin(),group.end(),[&](int a,int b) {
        return deep[a]!=deep[b] ? deep[a]<deep[b] : a<b;
      });
      double area=0, below=0;
      for (int r:group) area+=all[r].many;
      for (int r:group) {
        const double a=all[r].many;
        line.emplace_back((below+.5*a)/area,r);
        below+=a;
      }
      covered+=area;
    }
  } else {
    for (const auto& [r,q]:all) {
      line.emplace_back(std::log(double(q.many))+1.2*disturbance(9,0,r%N,r/N),r);
      covered+=q.many;
    }
  }
  std::sort(line.rbegin(),line.rend());
  std::map<int,uint8_t> rank;
  double sum=0;
  for (const auto& [s,r]:line) {
    rank[r]=uint8_t(std::min(254.0,255*(sum+.5*all[r].many)/covered));
    sum+=all[r].many;
  }
  // Where most of the sky is covered there are no single clouds: the thinnest places clear first.
  if (k.cover > .6f) {
    std::vector<float> soft(deep.size()); auto at = [&](int x, int y) { return std::min(deep[size_t((y & w) * N + (x & w))], 200.f); };
    for (int c = 0; c < N * N; c++) { float s = 0, g = 0; for (int y = -3; y <= 3; y++) for (int x = -3; x <= 3; x++) { const float q = std::exp(-float(x * x + y * y) / 5); s += q * std::log(1 + at(c % N + x, c / N + y)); g += q; } soft[size_t(c)] = s / g; }
    std::sort(order.begin(), order.end(), [&](int a, int b) { return soft[size_t(a)] != soft[size_t(b)] ? soft[size_t(a)] > soft[size_t(b)] : a < b; }); std::vector<uint8_t> out(size_t(4 * N * N), 0);
    for (size_t e = 0; e < order.size(); e++) out[size_t(4 * order[e] + 2)] = uint8_t(255 * e / order.size()), out[size_t(4 * order[e] + 3)] = 255;
    printf(" a sheet,"); return out;
  }
  // Clear air goes with the nearest cloud.
  std::vector<int> edge; for (int c = 0; c < N * N; c++) if (own[size_t(c)] >= 0) edge.push_back(c); for (size_t e = 0; e < edge.size(); e++) for (int d = 0; d < 8; d++) { const int q = near(edge[e], d); if (own[size_t(q)] < 0) own[size_t(q)] = own[size_t(edge[e])], edge.push_back(q); }
  std::vector<uint8_t> out(size_t(4 * N * N), 0); const int far = std::max(1, N / 254 + 1);
  for (int c = 0; c < N * N && !all.empty(); c++) { const int r = own[size_t(c)]; const Cloud& q = all[r]; const int mx = r % N + int(std::lround(q.x / q.weight)), my = r / N + int(std::lround(q.y / q.weight)); out[size_t(4 * c)] = uint8_t(int8_t(std::clamp(off(mx, c % N) / far, -127, 127))); out[size_t(4 * c + 1)] = uint8_t(int8_t(std::clamp(off(my, c / N) / far, -127, 127))); out[size_t(4 * c + 2)] = rank[r]; out[size_t(4 * c + 3)] = uint8_t(std::clamp(std::ceil(255 * q.top / k.high), 0.f, 255.f)); }
  printf(" %zu clouds,", all.size()); return out;
}
// The smallest whirls: the part of a tile with the most cloud edges, less its own mean over 7 cells, mirrored so that it repeats.
static std::vector<int8_t> eddies(const SkyTile& t) {
  constexpr int H = EDDY / 2, R = 3; const int n = t.head.n, m = t.head.m; int bx = 0, by = 0, bz = 0; int64_t best = -1;
  for (int z = 0; z + H <= m; z += 8) for (int y = 0; y < n; y += 32) for (int x = 0; x < n; x += 32) { int64_t c = 0; for (int q = 0; q < H * H * H; q += 7) { const int v = t.thick[t.at(x + q % H, y + q / H % H, z + q / H / H)]; c += v > -30 && v < 110; } if (c > best) best = c, bx = x, by = y, bz = z; }
  if (best < 0) throw std::runtime_error("the tile of the eddies is too low");
  std::vector<float> f(size_t(H * H * H)); double sum = 0, square = 0; auto v = [&](int x, int y, int z) { return std::max(float(t.thick[t.at(bx + x, by + y, bz + std::clamp(z, 0, H - 1))]), -40.f); };
#pragma omp parallel for reduction(+ : sum, square)
  for (int q = 0; q < H * H * H; q++) { const int x = q % H, y = q / H % H, z = q / H / H; float mean = 0; for (int c = -R; c <= R; c++) for (int b = -R; b <= R; b++) for (int a = -R; a <= R; a++) mean += v(x + a, y + b, z + c); f[size_t(q)] = v(x, y, z) - mean / float((2 * R + 1) * (2 * R + 1) * (2 * R + 1)); sum += f[size_t(q)]; square += f[size_t(q)] * f[size_t(q)]; }
  const float mean = float(sum / (H * H * H)), size = 40 / std::sqrt(float(square / (H * H * H)) - mean * mean); std::vector<int8_t> out(size_t(EDDY * EDDY * EDDY)); auto fold = [](int a) { return a < H ? a : EDDY - 1 - a; };
  for (int z = 0; z < EDDY; z++) for (int y = 0; y < EDDY; y++) for (int x = 0; x < EDDY; x++) out[size_t((z * EDDY + y) * EDDY + x)] = int8_t(std::clamp(std::lround((f[size_t((fold(z) * H + fold(y)) * H + fold(x))] - mean) * size), -127l, 127l));
  printf("eddies: %.0f %% of the block near an edge\n", 700.0 * double(best) / (H * H * H)); return out;
}
// How much of the ground a look from above finds covered, for 65 covers from 0 to twice that of the tile, by the rule with which the game takes clouds away (gone() in near-sky-read.hpp).
constexpr int COVERS = 64;
static std::vector<double> seen(const SkyTile& t, const NearKind& k, const std::vector<uint8_t>& columns, double& deep) {  // deep: optical depth of the tile where it covers the ground, 8 at most
  const int W = t.head.wider; std::vector<double> alone(COVERS + 1, 0.0);
#pragma omp parallel for schedule(dynamic)
  for (int c = 1; c <= COVERS; c++) {
    const float cover = 2 * float(c) / COVERS; int64_t many = 0, all = 0;
    for (int y = 0; y < t.head.n; y += 2) for (int x = 0; x < t.head.n; x += 2) {
      const float rank = float(columns[size_t(4 * (y / W * k.N + x / W) + 2)]) / 255, less = cover < 1 ? std::max(0.f, rank + .06f - cover) * 700 : std::max(-24.f, (1 - cover) * 24); float depth = 0;
      for (int z = 0; z < t.head.m && depth < .2231f; z++) { float v = float(t.thick[t.at(x, y, z)]); if (v <= -float(EDGE)) continue; v -= less; if (v > 0) v += 16 * std::min(1.f, v * .25f), depth += v * v / 16129 * k.most * k.step; }
      all++; many += depth >= .2231f;
    }
    alone[size_t(c)] = double(many) / double(all);
  }
  double sum = 0; int64_t many = 0;
#pragma omp parallel for reduction(+ : sum, many)
  for (int q = 0; q < t.head.n * t.head.n; q += 7) { double d = 0; for (int z = 0; z < t.head.m; z++) { double v = t.thick[t.at(q % t.head.n, q / t.head.n, z)]; if (v > 0) v += 16 * std::min(1.0, v * .25), d += v * v / 16129 * k.most * k.step; } if (d >= .2231) sum += std::min(d, 8.0), many++; }
  deep = many ? sum / double(many) : 1; for (size_t c = 1; c < alone.size(); c++) alone[c] = std::max(alone[c], alone[c - 1]); return alone;
}

static void packVolume(Out& out, NearHead& head, int id, const SkyTile& t,
                       std::vector<double>& distribution, double& depth, bool mixedLayer = false) {
    const double cell = RADIUS[PELAGOS] * M_PI / 2 / double(head.weather);
    NearKind& k = head.kind[id]; k.n = t.head.n; k.m = t.head.m; k.wide = t.head.wide; k.step = t.head.step; k.floor = t.head.floor - t.head.base; k.most = t.head.most; k.cover = t.head.cover; k.high = t.head.top - t.head.base; if (k.cover > .6f) k.cover = 1; k.span = int32_t(std::lround(double(k.n) * k.wide / cell)); k.N = k.n / t.head.wider; k.M = k.m / t.head.wider;
    printf("%s: %d weather cells wide, cover %.2f,", NAMES[id], k.span, k.cover); std::vector<int8_t> c(t.thick.size() * 2); for (size_t q = 0; q < t.thick.size(); q++) c[2 * q] = t.thick[q], c[2 * q + 1] = t.rain.empty() ? int8_t(0) : t.rain[q];
    int64_t n = k.n, m = k.m; size_t kept = 0;
    for (int l = 0; l < 6 && n >= 16; l++) {
      if (l) {  // wider cells: the mean loss of their eight; clear air stays below 0
        const int64_t p = n / 2, r = std::max<int64_t>((m + 1) / 2, 1); std::vector<int8_t> d(size_t(p * p * r * 2));
#pragma omp parallel for
        for (int64_t q = 0; q < p * p * r; q++) for (int o = 0; o < 2; o++) { float sum = 0, less = 0; for (int g = 0; g < 8; g++) { const int64_t z = std::min(q / p / p * 2 + (g >> 2), m - 1); const float v = float(c[size_t(((z * n + q / p % p * 2 + (g >> 1 & 1)) * n + q % p * 2 + (g & 1)) * 2 + o)]); if (v > 0) sum += v * v / 8; else less += v / 8; } d[size_t(2 * q + o)] = int8_t(std::lround(sum > 0 ? std::sqrt(sum) : less)); }
        c = std::move(d); n = p; m = r;
      }
      const int64_t b = n / 8, h = (m + 7) / 8; std::vector<int32_t> place(size_t(b * b * h), -1000); std::vector<int8_t> cells; int32_t many = 0;
      for (int64_t q = 0; q < b * b * h; q++) {
        int8_t one[1458]; bool any = false; size_t o = 0; for (int z = 0; z < 9; z++) for (int y = 0; y < 9; y++) for (int x = 0; x < 9; x++) { const int64_t X = (q % b * 8 + x) & (n - 1), Y = (q / b % b * 8 + y) & (n - 1), Z = q / b / b * 8 + z; const size_t g = size_t(((std::min(Z, m - 1) * n + Y) * n + X) * 2); one[o] = Z < m ? c[g] : std::min<int8_t>(c[g], -30); one[o + 1] = Z < m ? c[g + 1] : int8_t(0); any |= one[o] > -EDGE || one[o + 1] > 3; o += 2; }
        if (any) place[size_t(q)] = many++, cells.insert(cells.end(), one, one + 1458);
      }
      for (int32_t d = 1; d < 40; d++) { std::vector<int64_t> set; for (int64_t q = 0; q < b * b * h; q++) if (place[size_t(q)] == -1000) { bool by = false; for (int g = 0; g < 27 && !by; g++) { const int64_t Z = q / b / b + g / 9 - 1; if (Z < 0 || Z >= h) continue; const int32_t p = place[size_t((Z * b + ((q / b % b + g / 3 % 3 - 1) & (b - 1))) * b + ((q % b + g % 3 - 1) & (b - 1)))]; by = d == 1 ? p >= 0 : p == 1 - d; } if (by) set.push_back(q); } if (set.empty()) break; for (int64_t q : set) place[size_t(q)] = -d; }
      for (int32_t& p : place) if (p == -1000) p = -40;
      out.even(); k.bricks[l] = out.at; out.put(place.data(), place.size() * 4); out.even(); k.cells[l] = out.at; out.put(cells.data(), cells.size()); kept += cells.size(); k.levels = l + 1;
    }
    if (id == TOWERS) { out.even(); head.eddies = out.at; const auto e = eddies(t); out.put(e.data(), e.size()); }
    out.even(); k.light = out.at; out.put(t.light.data(), t.light.size()); out.even(); k.columns = out.at; const auto col = clouds(t, k, mixedLayer); out.put(col.data(), col.size()); distribution = seen(t, k, col, depth); for (int want = 1, c = 1; want < 256; want++) { while (c < COVERS && distribution[size_t(c)] < want / 255.0) c++; const double a = distribution[size_t(c - 1)], b = distribution[size_t(c)]; k.need[want] = uint8_t(std::lround(255 * (c - 1 + (b > a ? std::clamp((want / 255.0 - a) / (b - a), 0.0, 1.0) : 1)) / COVERS)); } printf(" seen %.2f to %.2f, depth %.1f,", distribution[COVERS / 2], distribution[COVERS], depth); printf(" cells %.0f MB, light %.0f MB\n", double(kept) / 1e6, double(t.light.size()) / 1e6); fflush(stdout);
}
