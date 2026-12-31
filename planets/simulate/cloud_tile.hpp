// A simulated tile of clouds whose sides are joined, made ready for drawing: finer cells with eddies, wider cells for afar, light, bricks. Used by ready_air.cpp (rings round a place) and globe_air.cpp (a whole planet).
#pragma once
#include "heaps.hpp"
#include "../state/ready_air.hpp"
namespace cw {
// One ring while it is made: n x n columns of m layers. (x, y): its first cell, counted in its own cells from the corner of the region. A tile starts at 0 and repeats.
struct Field { int64_t n, m; double wide, step; int64_t x = 0, y = 0; std::vector<float> thick = {}, sun = {}; size_t at(int64_t i, int64_t j, int64_t k) const { return size_t((k * n + (j & (n - 1))) * n + (i & (n - 1))); } void room() { thick.resize(size_t(n * n * m)); sun.resize(thick.size()); } };

// Cells twice as wide, and `tall` times as high. A column lets through the same share of light from above as its four finer columns do on average:
// with the plain mean, a tenth of the sky full of thick heaps would hide nearly everything below. Sunlight is the mean over what holds cloud. Clear air is 0 here:
// how far it is from cloud only shapes edges finer than a cell, and in wide cells it would eat the thin mean of small heaps.
inline Field wider(const Field& a, int tall) {
  Field b{a.n / 2, a.m / tall, a.wide * 2, a.step * tall}; b.room();
#pragma omp parallel for
  for (int64_t j = 0; j < b.n; j++) for (int64_t i = 0; i < b.n; i++) {
    double pass = 0, sum = 0; for (int c = 0; c < 4; c++) { double t = 0; for (int64_t k = 0; k < a.m; k++) t += std::max(a.thick[a.at(2 * i + c % 2, 2 * j + c / 2, k)], 0.f) * a.step; pass += std::exp(-t) / 4; sum += t / 4; }
    const double less = sum > 1e-6 ? -std::log(std::max(pass, 1e-30)) / sum : 1;
    for (int64_t k = 0; k < b.m; k++) {
      double thick = 0, light = 0; const double part = 1.0 / (4 * tall);
      for (int c = 0; c < 4 * tall; c++) { const size_t q = a.at(2 * i + c % 2, 2 * j + c / 2 % 2, tall * k + c / 4); const double e = a.thick[q]; thick += std::max(e, 0.0) * part; light += std::max(e, 0.0) * part * std::exp(-a.sun[q] / 8); }
      const size_t o = b.at(i, j, k); b.thick[o] = float(thick * less);
      if (thick > 1e-9) b.sun[o] = float(-8 * std::log(light / thick)); else { double s = 0; for (int c = 0; c < 4 * tall; c++) s += std::exp(-a.sun[a.at(2 * i + c % 2, 2 * j + c / 2 % 2, tall * k + c / 4)] / 8) * part; b.sun[o] = float(-8 * std::log(s)); }
    }
  }
  return b;
}
// The simulated tile. above: how many metres each bit of air is above the height where its own damp turns into drops, below 0 while clear.
// Rising by a metre adds one to it, whatever the air. So it runs evenly through the layers, and moved air makes flat floors and round tops by itself.
struct Source { int64_t n, m; double wide, step; std::vector<float> above, turns, reach; std::vector<double> drops, damp, clear; float wind[3]; double floor; size_t at(int64_t i, int64_t j, int64_t k) const { return size_t((k * n + (j & (n - 1))) * n + (i & (n - 1))); } };
// Light lost per m in cloud = 1.5 x water (kg/m3) / (density of water x radius of the drops). 70 drops in each cm3 as over open sea, and air that rose unmixed from the floor of the clouds sets their size.
// Where dry air mixes in, whole drops vanish and the rest keep their size, so cloud thins evenly to nothing at its edge.
inline double clearness(double risen) { return 1.5 / (1000 * std::cbrt(3 * risen / (4 * M_PI * 1000 * 7e7))); }  // risen: water of unmixed air at this height, kg/m3
inline float opaque(const Source& a, float above, double height) { const size_t k = size_t(std::clamp<int64_t>(int64_t(height / a.step), 0, a.m - 1)); return float(above * a.clear[k] * (above > 0 ? a.drops : a.damp)[k]); }
// Air at one place of the tile, in metres above its own condensation level: the mean over a cell `across` tile cells wide and `up` high. The tile ends at its own cells; below them the air goes on turning. Each fine cell asks where its air was one turn ago:
// the eddies come from a simulated cube of turbulence, as strong as the shear and the lift of the place make them, ride on the mean wind of the clouds and live as long as their size lets them.
// Not on the wind of each cell: a difference of 2 m/s would tear the pattern apart within minutes.
inline float turned(const Source& a, const Eddies& eddies, double time, double x, double y, double z, double across, double up) {  // x, y, z in cells of the tile
  // Smooth curve through 27 cells.
  auto smooth = [&](const std::vector<float>& v, double X, double Y, double Z) {
    const int64_t i = int64_t(std::floor(X)), j = int64_t(std::floor(Y)), k = int64_t(std::floor(Z)); float u[3], w[3], h[3], s = 0; AirBlock::curve(float(X - double(i) - 0.5), u); AirBlock::curve(float(Y - double(j) - 0.5), w); AirBlock::curve(float(Z - double(k) - 0.5), h);
    for (int64_t r = 0; r < 3; r++) for (int64_t q = 0; q < 3; q++) for (int64_t p = 0; p < 3; p++) s += h[r] * w[q] * u[p] * v[a.at(i + p - 1, j + q - 1, std::clamp<int64_t>(k + r - 1, 0, a.m - 1))];
    return s;
  };
  // The mean of 27 points: one turn folds the air so much that two neighbour cells come from places far apart, and a single point would draw the grid as a comb.
  // They reach a little into the neighbour cells, so a sheet thinner than a cell lies softly over two layers and does not break into lines.
  const float t = smooth(a.turns, x, y, z); float e = 0;
  for (int q = 0; q < 27; q++) {
    const double X = x + 0.75 * across * (q % 3 - 1), Y = y + 0.75 * across * (q / 3 % 3 - 1), Z = z + 0.75 * up * (q / 9 - 1), here = std::clamp(Z, 0.0, double(a.m)); const float own = smooth(a.above, X, Y, here);
    if (t < 0.02f) { e += own; continue; }
    const float from[3] = {float(X * a.wide), float(Y * a.wide), float(Z * a.step)}; float p[3] = {from[0], from[1], from[2]}; eddies.back(p, a.wind, time, float(6 * a.wide), float(across * a.wide / 3), t); const double low = std::clamp(p[2] / a.step, 0.0, double(a.m));
    e += 0.5f * own + 0.5f * (smooth(a.above, X + (p[0] - from[0]) / a.wide, Y + (p[1] - from[1]) / a.wide, low) + float((here - low) * a.step));  // eddies also mix: half of the air is what they bring, half is what was here. So scraps in dry air fade away and floors stay level
  }
  return e / 27;
}
// get(i, j, k): the finished cell, asked for one cell past every side
template <class Get> ReadyAir::Ring pack(const Field& a, int level, const float* wind, Get get) {
  ReadyAir::Ring r; r.head = {uint32_t(level), uint32_t(a.n), uint32_t(a.m), 0, int32_t(a.x), int32_t(a.y), 0, float(a.step), float(a.wide), 0}; const int64_t n = a.n / 8, m = (a.m + 7) / 8; r.bricks.resize(size_t(n * n * m));
  for (int64_t z = 0; z < m; z++) for (int64_t y = 0; y < n; y++) for (int64_t x = 0; x < n; x++) {
    ReadyBrick& b = r.bricks[size_t((z * n + y) * n + x)]; b = {-1, {}, 0, 255, {}}; ReadyCell cell[ReadyAir::VOLUME]; int8_t most = -127; size_t o = 0;
    for (int64_t k = -1; k < 9; k++) for (int64_t j = -1; j < 9; j++) for (int64_t i = -1; i < 9; i++) { cell[o] = get(8 * x + i, 8 * y + j, std::clamp<int64_t>(8 * z + k, 0, a.m - 1)); most = std::max(most, cell[o++].thick); }
    for (int v = 0; v < 3; v++) b.wind[v] = int8_t(std::lround(2 * wind[v]));
    if (most > 0) b.place = int32_t(r.head.bricks++), b.most = uint8_t(most), b.next = 0, r.cells.insert(r.cells.end(), cell, cell + ReadyAir::VOLUME);
  }
  for (int d = 1; d < 255; d++) {  // rings of bricks round the cloud, one after the other
    bool any = false; for (int64_t z = 0; z < m; z++) for (int64_t y = 0; y < n; y++) for (int64_t x = 0; x < n; x++) { ReadyBrick& b = r.bricks[size_t((z * n + y) * n + x)]; if (b.next != 255) continue;
      for (int c = 0; c < 27 && b.next == 255; c++) { const int64_t q = z + c / 9 - 1; if (q >= 0 && q < m && r.bricks[size_t((q * n + (y + c / 3 % 3 - 1 + n) % n) * n + (x + c % 3 - 1 + n) % n)].next == d - 1) b.next = uint8_t(d), any = true; } }
    if (!any) break;
  }
  // A ring ends at its sides: no step leads over them.
  for (int64_t z = 0; z < m; z++) for (int64_t y = 0; y < n; y++) for (int64_t x = 0; x < n; x++) { uint8_t& next = r.bricks[size_t((z * n + y) * n + x)].next; next = uint8_t(std::min<int64_t>(next, std::max<int64_t>(1, std::min({x, y, n - 1 - x, n - 1 - y})))); }
  return r;
}
// Sunlight in bricks with cloud and the ones round them, the rest is never looked at. beyond(i, j, k): cloud between the middle of a cell and the sun.
template <class Beyond> void light(Field& g, Beyond beyond) {
  const int64_t n = g.n / 8, m = g.m / 8; std::vector<uint8_t> cloud(size_t(n * n * m));
#pragma omp parallel for
  for (int64_t z = 0; z < m; z++) for (int64_t o = 0; o < 512 * n * n; o++) if (g.thick[size_t(z * 512 * n * n + o)] > 0) cloud[size_t((z * n + o / (8 * n) % (8 * n) / 8) * n + o % (8 * n) / 8)] = 1;
#pragma omp parallel for collapse(3) schedule(dynamic)
  for (int64_t z = 0; z < m; z++) for (int64_t y = 0; y < n; y++) for (int64_t x = 0; x < n; x++) {
    bool any = false; for (int c = 0; c < 27; c++) { const int64_t q = z + c / 9 - 1; any |= q >= 0 && q < m && cloud[size_t((q * n + (y + c / 3 % 3 - 1 + n) % n) * n + (x + c % 3 - 1 + n) % n)]; }
    if (any) for (int64_t k = 8 * z; k < 8 * z + 8; k++) for (int64_t j = 8 * y; j < 8 * y + 8; j++) for (int64_t i = 8 * x; i < 8 * x + 8; i++) g.sun[g.at(i, j, k)] = float(beyond(i, j, k));
  }
}
inline Source read_tile(const Sky& sky, const std::string& folder, int minute) {
  CloudBlock c = read_state(sky, folder, minute); for (int v = 0; v < c.kinds; v++) c.borders(c.now[v], v == W);
  int64_t top = 0; for (int64_t k = 0; k < c.m; k++) for (int64_t a = c.at(0, 0, k); a < c.at(0, 0, k) + c.sheet - 6 * c.line; a++) if (c.now[CLOUD][size_t(a)] > 1e-6f) { top = k; break; }
  Source a{c.n, std::min((top + 32) / 32 * 32, c.m / 32 * 32), c.dx, c.dz, {}, {}, {}, {}, {}, {}, {}, 0}; const size_t all = size_t(a.n * a.n * a.m); a.above.resize(all); a.turns.resize(all);
  for (int64_t k = 0; k < a.m; k++) {  // what a metre of rising adds: clear air cools and can hold less, in cloud the new drops warm it again
    const double lim = c.saturated(k, c.T0[k]), T = c.T0[k], up = c.saturated(k + 1, T / c.pi[k] * c.pi[k + 1]); a.damp.push_back((lim - up) / c.dz * c.rho[k]);
    a.drops.push_back(a.damp.back() / (1 + lim * sky.latent * sky.latent / 462 / sky.cp / (T * T)));
  }
  double drift[3] = {}, sum = 0; std::vector<double> full(size_t(a.m));
  for (int64_t k = 0; k < a.m; k++) for (int64_t j = 0; j < a.n; j++) for (int64_t i = 0; i < a.n; i++) {
    const size_t o = a.at(i, j, k); const int64_t q = c.at(i, j, k); const double T = c.T0[k] + c.now[HEAT][q] * c.pi[k], drops = c.now[CLOUD][q];
    a.above[o] = float(drops > 1e-7 ? drops * c.rho[k] / a.drops[size_t(k)] : std::min(0.0, (c.now[VAPOUR][q] - c.saturated(k, T)) * c.rho[k] / a.damp[size_t(k)])); a.turns[o] = k ? c.turn(c.unrest(i, j, k)) : 0;
    if (drops > 1e-7) full[size_t(k)]++, sum += drops, drift[0] += drops * c.now[U][q], drift[1] += drops * c.now[V][q];
  }
  a.wind[0] = float(drift[0] / sum + sky.along); a.wind[1] = float(drift[1] / sum); a.wind[2] = 0;
  const double most = *std::max_element(full.begin(), full.end()); int64_t foot = 0; while (full[size_t(foot)] < 0.2 * most) foot++; a.floor = double(foot) * a.step;  // the layer where most clouds have their floor
  for (int64_t k = 0; k < a.m; k++) a.clear.push_back(clearness(a.drops[size_t(k)] * std::max(double(k - foot) * a.step, 100.0)));
  // The strength of eddies six cells wide cannot jump from one cell to the next, or it would tear the cloud: a mean over their own size, along x, y and up, twice.
  // Weighted with the strength itself, so calm air beside a cloud does not quiet its edge.
  auto spread = [&](std::vector<float>& v) {
    for (int pass = 0; pass < 6; pass++) {
      const std::vector<float> from = v;
#pragma omp parallel for
      for (int64_t k = 0; k < a.m; k++) for (int64_t j = 0; j < a.n; j++) for (int64_t i = 0; i < a.n; i++) { float t = 0; for (int64_t d = -2; d <= 2; d++) t += pass % 3 == 2 ? from[a.at(i, j, std::clamp<int64_t>(k + d, 0, a.m - 1))] : from[pass % 3 ? a.at(i, j + d, k) : a.at(i + d, j, k)]; v[a.at(i, j, k)] = t / 5; }
    }
  };
  std::vector<float> square = a.turns; for (float& t : square) t *= t;
  spread(square); spread(a.turns); for (size_t q = 0; q < square.size(); q++) a.turns[q] = square[q] / (a.turns[q] + 0.01f);
  // The best air that eddies can bring: they carry it by half their cube at most, 3 cells.
  a.reach = a.above;
  for (int axis = 0; axis < 3; axis++) {
    const std::vector<float> from = a.reach; const int64_t far = axis == 2 ? int64_t(std::ceil(3 * a.wide / a.step)) : 3;
#pragma omp parallel for
    for (int64_t k = 0; k < a.m; k++) for (int64_t j = 0; j < a.n; j++) for (int64_t i = 0; i < a.n; i++) { float best = -1e9f; for (int64_t d = -far; d <= far; d++) best = std::max(best, from[axis == 2 ? a.at(i, j, std::clamp<int64_t>(k + d, 0, a.m - 1)) : axis ? a.at(i, j + d, k) : a.at(i + d, j, k)]); a.reach[a.at(i, j, k)] = best; }
  }
  return a;
}
constexpr double COVERS[] = {0, 0.01, 0.03, 0.07, 0.13, 0.21, 0.31, 0.43, 0.56, 0.7, 0.84, 0.97};
// The tile in wider cells, lit and made wider at twelve covers. A wide cell takes what lies between the two nearest ones.
struct Tables {
  std::vector<float> top, best, lifts; std::vector<std::vector<Field>> wides; Field tile;  // top: the best air of each column, m above its condensation level; best: the same, highest first; wides[cover][steps wider - 1]; tile: the air itself
  double lift(double cover) const { return -best[size_t(std::clamp(cover, 0.0, 0.999) * double(best.size()))]; }  // m, so that this share of the sky holds cloud
  Tables(const Source& a, const Eddies& eddies, double time, const double* sun) : tile{a.n, a.m, a.wide, a.step} {
    tile.room();
#pragma omp parallel for collapse(2) schedule(dynamic)
    for (int64_t j = 0; j < a.n; j++) for (int64_t i = 0; i < a.n; i++) for (int64_t k = 0; k < a.m; k++) tile.thick[tile.at(i, j, k)] = turned(a, eddies, time, double(i) + 0.5, double(j) + 0.5, double(k) + 0.5, 1, 1);
    // With a lift of -best[c] the first c of all columns hold cloud.
    top.assign(size_t(a.n * a.n), -1e9f); for (size_t q = 0; q < tile.thick.size(); q++) top[q % top.size()] = std::max(top[q % top.size()], tile.thick[q]);
    best = top; std::sort(best.begin(), best.end(), std::greater<float>());
    // Wider cells: the same tile, lit and made wider at twelve covers. A wide cell takes what lies between the two nearest ones.
    for (double c : COVERS) {
      lifts.push_back(lift(c)); Field f{a.n, a.m, a.wide, a.step}; f.room();
#pragma omp parallel for
      for (int64_t k = 0; k < f.m; k++) for (int64_t q = 0; q < f.n * f.n; q++) f.thick[size_t(k * f.n * f.n + q)] = opaque(a, tile.thick[size_t(k * f.n * f.n + q)] + lifts.back(), (double(k) + 0.5) * f.step);
      const double leg = 0.5 * f.step / sun[2];
      light(f, [&](int64_t i, int64_t j, int64_t k) { double t = 0; for (double s = 0.5 * leg;; s += leg) { const int64_t K = int64_t(double(k) + 0.5 + s * sun[2] / f.step); if (K >= f.m) return t; t += std::max(f.thick[f.at(int64_t(std::floor(double(i) + 0.5 + s * sun[0] / f.wide)), int64_t(std::floor(double(j) + 0.5 + s * sun[1] / f.wide)), K)], 0.f) * leg; } });
      wides.emplace_back(); while (f.n > 4) { f = wider(f, f.m % 16 == 0 && 2 * f.wide >= 4 * f.step ? 2 : 1); wides.back().push_back(f); }
    }
  }
  // The two covers round a lift, and how far it lies towards the second.
  int between(float up, float& part) const { int c = 0; while (c + 2 < int(lifts.size()) && lifts[size_t(c + 1)] < up) c++; part = std::clamp((up - lifts[size_t(c)]) / (lifts[size_t(c + 1)] - lifts[size_t(c)]), 0.f, 1.f); return c; }
};
}  // namespace cw
