// The water level of every lake of the live land, from rain against evaporation. lakes <places> <out>
// The live lake map fills every hollow to its brim, whatever the climate. Here a lake keeps its brim only if it gets more water than its surface loses.
// Otherwise it sinks until the two are equal, or it is dry. The ground stays. <places>: "x y z radius" in m, a lake beside one keeps its level.
// Built inside the game's scene folder. Reads the same data files as the game (PERI_CRUST, PERI_RIVERS and so on).
#include <fstream>
#include "core.h"
#include "terrain.hpp"
#include "rainfall.hpp"
#include <algorithm>
#include <cstdio>
#include <numeric>
#include <omp.h>
#include <queue>
#include <vector>
using namespace peri::geo;
struct P { double x, y, z; };
static int n, width;
static P unfold(double u, double v) {  // from the flat map to the unit sphere; u, v outside -1..1 come back over the fold
  if (std::abs(u) > 1) u = (u < 0 ? -2 : 2) - u, v = -v;
  if (std::abs(v) > 1) v = (v < 0 ? -2 : 2) - v, u = -u;
  double b = 1 - std::abs(u) - std::abs(v), a = u, c = v;
  if (b < 0) a = (u < 0 ? -1 : 1) * (1 - std::abs(v)), c = (v < 0 ? -1 : 1) * (1 - std::abs(u));
  const double r = 1 / std::sqrt(a * a + b * b + c * c); return {a * r, b * r, c * r};
}
static P at(double i, double j) { return unfold((i - .5) * 2 / n - 1, (j - .5) * 2 / n - 1); }  // a corner of the map
static int home(int k) {  // the inner corner that a corner on the rim repeats
  int i = k % width, j = k / width; if (i > 0 && j > 0 && i <= n && j <= n) return k;
  if (i < 1 || i > n) i = i < 1 ? 1 - i : 2 * n + 1 - i, j = n + 1 - j;
  if (j < 1 || j > n) j = j < 1 ? 1 - j : 2 * n + 1 - j, i = n + 1 - i;
  return std::clamp(j, 1, n) * width + std::clamp(i, 1, n);
}
struct Air { double rain, loss, runoff; };  // metres a year: rain, evaporation from open water, what the land lets run off
static Air air(P p) {
  const auto& map = climate::annual(); const float fx = map.width * (.5 + std::atan2(p.x, p.z) / (2 * M_PI)), fy = (map.height - 1) * (.5 + std::atan2(p.y, std::hypot(p.x, p.z)) / M_PI);
  const auto s = map.at(std::clamp(fx, 0.f, float(map.width)), std::clamp(fy, 0.f, float(map.height - 1)));
  const double rain = 2.4 * std::pow(double(s.rain), 1.5), loss = .25 + 1.5 * s.temperature, d = loss / std::max(rain, 1e-3);  // d: dryness
  return {rain, loss, rain * (1 - std::sqrt(d * std::tanh(1 / d) * (1 - std::exp(-d))))};  // Budyko: how much of the rain a land gives back to the air
}
int main(int argc, char** argv) {
  if (argc < 3) return 2;
  const auto& chart = peri::plates::pelagos(); if (!chart.channels) return 1;
  n = chart.header->n; width = n + 2; const int all = width * width; const uint32_t mark = basin::mark; const uint32_t* map = chart.channels;
  std::vector<std::array<double, 4>> places; { std::ifstream f(argv[1]); double a, b, c, r; while (f >> a >> b >> c >> r) { const double k = 1 / std::sqrt(a * a + b * b + c * c); places.push_back({a * k, b * k, c * k, r}); } }
  for (const auto& q : basin::shorePlaces) { const double k = 1 / std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]); places.push_back({q[0] * k, q[1] * k, q[2] * k, q[3]}); }
  // Lakes: wet corners that touch and share one level
  std::vector<int> root(all); std::iota(root.begin(), root.end(), 0);
  auto find = [&](int k) { while (root[k] != k) k = root[k] = root[root[k]]; return k; };
  auto join = [&](int a, int b) { if ((map[a] & mark) && (map[b] & mark) && (map[a] & 32767) == (map[b] & 32767)) { a = find(a), b = find(b); root[std::max(a, b)] = std::min(a, b); } };
  for (int j = 0; j < width; j++) for (int i = 0; i < width; i++) { const int k = j * width + i; if (!(map[k] & mark)) continue; join(k, home(k)); for (int e = 0; e < 4; e++) { const int x = i + (e == 0 ? 1 : e - 2), y = j + (e > 0); if (x >= 0 && x < width && y < width) join(k, y * width + x); } }
  std::vector<int> lake(all, -1); int count = 0;
  for (int k = 0; k < all; k++) if (map[k] & mark) { const int r = find(k); if (r == k) lake[k] = count++; else lake[k] = lake[r]; }
  struct Lake { double brim = 0, area = 0, in = 0, now = 0, level = 0, left = 0, drought = 0; bool kept = false, through = false; int cells = 0; P where{}; std::vector<std::pair<float, float>> bed; };
  std::vector<Lake> lakes(count);
  // The bed of each lake every 700 m or so
  const int fine = std::max(1, int(3e7 / n / 700)); std::vector<int> cells;
  for (int j = 0; j <= n; j++) for (int i = 0; i <= n; i++) { const int k = j * width + i; if ((map[k] | map[k + 1] | map[k + width] | map[k + width + 1]) & mark) cells.push_back(k); }
  printf("%d lakes, %zu cells, bed %d x %d in a cell\n", count, cells.size(), fine, fine); fflush(stdout);
  auto owner = [&](int k) { for (int q : {k, k + 1, k + width, k + width + 1}) if (map[q] & mark) return lake[q]; return -1; };
#pragma omp parallel
  {
    std::vector<std::pair<int, std::pair<float, float>>> mine;
#pragma omp for schedule(dynamic, 64)
    for (size_t c = 0; c < cells.size(); c++) {
      const int k = cells[c], i = k % width, j = k / width;
      for (int b = 0; b < fine; b++) for (int a = 0; a < fine; a++) {
        const double x = i + (a + .5) / fine, y = j + (b + .5) / fine; if (x < .5 || y < .5 || x > n + .5 || y > n + .5) continue;
        const P p = at(x, y); if (basin::get(p.x * 1e7, p.y * 1e7, p.z * 1e7, lithosphere::steer(p.x * 1e7, p.y * 1e7, p.z * 1e7)).coverage < .15) continue;
        const double s = std::abs(p.x) + std::abs(p.y) + std::abs(p.z), area = std::pow(2. / n / fine, 2) * s * s * s * 1e14 / 1e6;  // km2
        mine.push_back({owner(k), {float(hydro::datum<true>(p.x * 1e7, p.y * 1e7, p.z * 1e7) - 7790), float(area)}});
      }
    }
#pragma omp critical
    for (auto& [l, q] : mine) lakes[l].bed.push_back(q);
  }
  for (int k = 0; k < all; k++) if (lake[k] >= 0) {
    Lake& l = lakes[lake[k]]; const P p = at(k % width, k / width); l.brim = (map[k] & 32767) / 3.; l.where = p; l.cells++; l.drought += climate::annual().drought({float(p.x), float(p.y), float(p.z)});
    for (const auto& q : places) { const double x = p.x - q[0], y = p.y - q[1], z = p.z - q[2], reach = (q[3] + 12000 + 8.5e7 / n) / 1e7; if (x * x + y * y + z * z < reach * reach) l.kept = true; }
  }
#pragma omp parallel for schedule(dynamic, 8)
  for (int k = 0; k < count; k++) { Lake& l = lakes[k]; std::sort(l.bed.begin(), l.bed.end()); l.drought /= l.cells; for (auto& q : l.bed) if (q.first < l.brim) l.area += q.second; }
  // Where the water runs: from every corner to the lowest way out, down to the sea
  std::vector<float> ground(all);
#pragma omp parallel for schedule(dynamic, 1024)
  for (int k = 0; k < all; k++) { if (home(k) != k) continue; const P p = at(k % width, k / width); ground[k] = lake[k] >= 0 ? (map[k] & 32767) / 3.f : float(hydro::datum<false>(p.x * 1e7, p.y * 1e7, p.z * 1e7) - 7790); }
  std::vector<int> down(all, -2), order; order.reserve(all); using Q = std::pair<float, int>; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> heap;
  for (int k = 0; k < all; k++) if (home(k) == k && ground[k] <= 0) down[k] = -1, heap.push({ground[k], k});
  while (!heap.empty()) {
    const auto [h, k] = heap.top(); heap.pop(); order.push_back(k);
    for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) { const int q = home(k + v * width + u); if (down[q] == -2) down[q] = k, heap.push({std::max(h, ground[q]), q}); }
  }
  // The big rivers of the game: the water they bring to a lake, and whether they leave it again
  std::vector<double> river(count);
  if (const auto* a = hydro::trunks::atlas.data) {
    using namespace hydro; auto over = [&](int f, int x, int y) { double p[3], u = (x + .5) * span, v = (y + .5) * span; u /= std::sqrt(scaleFace * scaleFace - u * u), v /= std::sqrt(scaleFace * scaleFace - v * v); const double w = 1 / std::sqrt(1 + u * u + v * v);
      p[(f / 2 + 1) % 3] = u * w, p[(f / 2 + 2) % 3] = v * w, p[f / 2] = f & 1 ? -w : w; if (basin::get(p[0], p[1], p[2], lithosphere::steer(p[0] * 1e7, p[1] * 1e7, p[2] * 1e7)).coverage < .15) return -1;
      const double d = 1 / (std::abs(p[0]) + std::abs(p[1]) + std::abs(p[2])), g = std::max(0., -p[1]); return owner(int((1 + (p[2] + (p[2] < 0 ? -g : g)) * d) * .5 * n + .5) * ::width + int((1 + (p[0] + (p[0] < 0 ? -g : g)) * d) * .5 * n + .5)); };
    for (int r = 0; r < trunks::regions; r++) for (unsigned t = a[r]; t < a[r + 1]; t += trunks::words) {
      const int f = r / (trunks::pitch * trunks::pitch), x = (r % trunks::pitch) * 256 + int(a[t] & 255) - hydro::cells, y = (r / trunks::pitch % trunks::pitch) * 256 + int(a[t] >> 8 & 255) - hydro::cells, to = a[t] >> 16 & 15;
      const int here = over(f, x, y); if (here < 0) continue; river[here] = std::max(river[here], a[t + 2] / 1000. * 3.156e7 / 1e9); if (to < 8 && over(f, x + trunks::dx[to], y + trunks::dy[to]) != here) lakes[here].through = true;
    }
  }
  std::vector<double> flow(all); std::vector<int> open(count); for (int k = 0; k < all; k++) if (lake[k] >= 0 && home(k) == k) open[lake[k]]++;
  double land = 0, rain = 0, runs = 0; for (int k = 0; k < all; k++) if (home(k) == k && ground[k] > 0) { const P p = at(k % width, k / width); const double s = std::abs(p.x) + std::abs(p.y) + std::abs(p.z), a = s * s * s * std::pow(2. / n, 2) * 1e8; const Air w = air(p); land += a, rain += a * w.rain, runs += a * w.runoff; }
  printf("land %.0f km2, rain %.2f m a year, %.2f m runs off (Earth: 0.8 and 0.3)\n", land, rain / land, runs / land);
  std::vector<double> gone(count); int dry = 0, low = 0, full = 0, big = 0;
  for (size_t o = order.size(); o-- > 0;) {
    const int k = order[o]; const P p = at(k % width, k / width); const double s = std::abs(p.x) + std::abs(p.y) + std::abs(p.z), area = std::pow(2. / n, 2) * s * s * s * 1e8; const Air w = air(p); double out = flow[k];  // km3 a year
    if (lake[k] < 0) { if (ground[k] > 0) out += w.runoff * area * 1e-3; }
    else {
      Lake& l = lakes[lake[k]]; l.in += out; gone[lake[k]] += w.loss - w.rain; out = 0; if (--open[lake[k]]) continue;
      l.in = std::max(l.in, river[lake[k]]); const double need = gone[lake[k]] / l.cells, room = need > 0 ? l.in / need * 1e3 : 1e30; l.level = l.brim; l.now = l.area; big += l.through;  // room: the surface in km2 that loses as much as comes in
      if (l.kept || l.through || room >= l.area) { out = std::max(0., l.in - need * l.area * 1e-3); full++; }
      else {
        double a = 0; size_t q = 0; while (q < l.bed.size() && a + l.bed[q].second <= room) a += l.bed[q++].second; const double h = q < l.bed.size() ? l.bed[q].first : l.brim;
        const double bottom = l.bed.empty() ? 1e9 : l.bed[0].first; l.level = std::max(h, bottom < 0 ? 1. : 0.);  // the game has no dry land below its sea
        if (q == 0 && bottom >= 0) l.level = 0, l.now = 0, dry++; else { low++; l.now = 0; for (auto& b : l.bed) if (b.first < l.level) l.now += b.second; }
      }
    }
    if (down[k] >= 0) flow[down[k]] += out;
  }
  // Written for the game: for each wet corner how far the water stands below the brim, in steps (basin::fall); 511 is dry
  std::vector<uint32_t> out; double was = 0, is = 0, wasDry = 0, isDry = 0; int keep = 0;
  for (Lake& l : lakes) { was += l.area, is += l.now, keep += l.kept; if (l.drought > .5) wasDry += l.area, isDry += l.now; }
  for (int k = 0; k < all; k++) if (lake[k] >= 0) { const Lake& l = lakes[lake[k]]; int drop = 0; if (l.level <= 0) drop = basin::empty; else while (drop < 510 && l.brim - basin::fall(drop + 1) >= l.level - .67) drop++; if (drop) out.push_back(uint32_t(k)), out.push_back(drop); }
  uint32_t head[8] = {0x314b414c, 1, chart.header->check, uint32_t(out.size() / 2), peri::plates::check(out.data(), out.size()), 0, 0, 0}; FILE* f = fopen(argv[2], "wb"); fwrite(head, 4, 8, f); fwrite(out.data(), 4, out.size(), f); fclose(f);
  printf("full %d (kept for places %d, a big river leaves %d), lower %d, dry %d; water %.0f -> %.0f km2, in dry land %.0f -> %.0f km2; %zu corners\n", full, keep, big, low, dry, was, is, wasDry, isDry, out.size() / 2);
  for (int pass = 0; pass < 2; pass++) { printf(pass ? "after " : "before"); for (double a = 1; a < 1e6; a *= 4) { int c = 0; for (Lake& l : lakes) { const double v = pass ? l.now : l.area; c += v >= a && v < 4 * a; } printf(" %6.0f:%5d", a, c); } printf("  (lakes by km2, from the number up to 4 times it)\n"); }
  std::vector<double> ratio; for (int k = 0; k < count; k++) if (river[k] > 0) ratio.push_back(lakes[k].in / river[k]); std::sort(ratio.begin(), ratio.end()); if (!ratio.empty()) printf("inflow here / inflow of the game's river: %.2f %.2f %.2f (10, 50, 90%%), %zu lakes\n", ratio[ratio.size() / 10], ratio[ratio.size() / 2], ratio[ratio.size() * 9 / 10], ratio.size());
}
