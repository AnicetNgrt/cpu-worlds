// A square piece of the ring as single blocks of ice: they pull on each other, bump, and gather into clumps that shear away.
// ring_blocks <out.blocks> <distance from the planet in km> <kg/m2> <side in m> <smallest block radius in m> <orbits> [start]
// start: a number; another one gives another piece of the same ring
// Hill's equations: x outward, y forward, z up. The piece is joined to copies of itself that slide past at the speed of the ring's shear.
// Out: 6 doubles (side, turn rate, slide of the outer copy in m, kg/m2, distance, blocks), then x y z radius (float) for every block.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../state/sphere.hpp"
#include "fft.hpp"
#include "rings.hpp"
using std::vector;
struct Block { float x, y, z, u, v, w, r, m; };
int main(int argc, char** argv) {
  if (argc != 7 && argc != 8) return fprintf(stderr, "ring_blocks <out> <km from the planet> <kg/m2> <side m> <smallest m> <orbits> [start]\n"), 2;
  cw::Rings ring; const double place = atof(argv[2]) * 1e3, sheet = atof(argv[3]), side = atof(argv[4]), small = atof(argv[5]), orbits = atof(argv[6]), big = 4, shift = argc > 7 ? atof(argv[7]) : 0, W = ring.turn(place), PI = cw::Rings::PI;
  // Sizes fall as size^-3. Blocks under `small` are too many to follow one by one; their share of the mass is left out here and drawn as dust between the blocks.
  const double heavy = 4 / 3. * PI * ring.ice, share = (big - small) / (big - ring.smallest), many = sheet * share * side * side / (heavy * (big - small)); const int64_t n = int64_t(many / 2 * (1 / (small * small) - 1 / (big * big)));
  vector<Block> b(n), sorted(n); const double clump = 4 * PI * PI * cw::Rings::G * sheet / (W * W);
  for (int64_t i = 0; i < n; i++) {
    double q = (double(i) + 0.5) / double(n), r = 1 / std::sqrt(1 / (small * small) - q * (1 / (small * small) - 1 / (big * big))), g = 0.7548776662466927, h = 0.5698402909980532;  // sizes in order, places spread evenly
    const int start = int(shift); auto part = [](double a) { return a - std::floor(a); }; b[i] = {float(side * part(0.5 + g * double(i) + 0.37 * shift)), float(side * part(0.5 + h * double(i))), float(6 * cw::disturbance(5, start, i, 1)), 0, 0, 0, float(r), float(heavy * r * r * r)};
    b[i].v = float(-1.5 * W * (b[i].x - side / 2)); b[i].u = float(0.002 * cw::disturbance(5, start, i, 2)); b[i].w = float(0.002 * cw::disturbance(5, start, i, 3));
  }
  const int grid = 1 << int(std::ceil(std::log2(side / 3))); const double wide = side / grid; cw::Fft fft(grid); const int64_t gg = int64_t(grid) * grid;
  const int cells = int(side / 2.0); const double cw_ = side / cells;  // blocks under 1 m radius live in cells of 2 m; the few bigger ones look further
  vector<int32_t> first(int64_t(cells) * cells + 1), order(n); vector<float> ax(n), ay(n), az(n), px(gg), py(gg), qx(gg), qy(gg);
  const double dt = 2 * PI / W / 4000, stiff = std::pow(PI / (8 * dt), 2), bounce = 0.4, loss = -2 * std::log(bounce) / (8 * dt); const int64_t steps = int64_t(orbits * 4000);
  auto clock = std::chrono::steady_clock::now(); double time = 0;
  for (int64_t s = 0; s <= steps; s++) {
    const double slide = std::fmod(1.5 * W * side * time, side), lean = 1.5 * W * std::remainder(time, 1 / (1.5 * W));  // how far the outer copy has slipped back; tilt of the grid
    // Sort into cells. Order inside a cell follows the block number, so the result does not depend on threads.
    std::fill(first.begin(), first.end(), 0); vector<int32_t> cell(n);
#pragma omp parallel for
    for (int64_t i = 0; i < n; i++) cell[i] = int32_t(std::min(cells - 1, int(b[i].y / cw_)) * cells + std::min(cells - 1, int(b[i].x / cw_)));
    for (int64_t i = 0; i < n; i++) first[cell[i] + 1]++;
    for (size_t c = 1; c < first.size(); c++) first[c] += first[c - 1];
    { vector<int32_t> next(first.begin(), first.end() - 1); for (int64_t i = 0; i < n; i++) order[next[cell[i]]++] = int32_t(i); }
#pragma omp parallel for
    for (int64_t i = 0; i < n; i++) sorted[i] = b[order[i]];
    b.swap(sorted);
    vector<float> largest(cells * int64_t(cells), 0);
#pragma omp parallel for
    for (int64_t c = 0; c < int64_t(largest.size()); c++) for (int32_t i = first[c]; i < first[c + 1]; i++) largest[c] = std::max(largest[c], b[i].r);
    // Pull of the whole sheet: mass on a grid that leans with the shear, Fourier transform, 2 pi G / k for a thin sheet, back.
    std::fill(px.begin(), px.end(), 0); std::fill(py.begin(), py.end(), 0);
    auto spot = [&](const Block& a, int& i, int& j, float& fx, float& fy) { double x = a.x / wide - 0.5, y = (a.y + lean * a.x) / wide - 0.5, X = std::floor(x), Y = std::floor(y); fx = float(x - X); fy = float(y - Y); i = int(X) & (grid - 1); j = int(Y) & (grid - 1); };
    for (int64_t k = 0; k < n; k++) { int i, j; float fx, fy; spot(b[k], i, j, fx, fy); int i1 = (i + 1) & (grid - 1), j1 = (j + 1) & (grid - 1); float m = b[k].m; px[int64_t(j) * grid + i] += m * (1 - fx) * (1 - fy); px[int64_t(j) * grid + i1] += m * fx * (1 - fy); px[int64_t(j1) * grid + i] += m * (1 - fx) * fy; px[int64_t(j1) * grid + i1] += m * fx * fy; }
    auto both = [&](vector<float>& re, vector<float>& im, bool back) {
      auto pass = [&] {
#pragma omp parallel for
        for (int part = 0; part < 16; part++) { int64_t w = grid / 16; vector<float> x(w * grid), y(w * grid); for (int64_t j = 0; j < grid; j++) for (int64_t i = 0; i < w; i++) x[j * w + i] = re[j * grid + part * w + i], y[j * w + i] = im[j * grid + part * w + i]; fft.run(x.data(), y.data(), w, back); for (int64_t j = 0; j < grid; j++) for (int64_t i = 0; i < w; i++) re[j * grid + part * w + i] = x[j * w + i], im[j * grid + part * w + i] = y[j * w + i]; }
      };
      auto flip = [&](vector<float>& a) { for (int64_t j = 0; j < grid; j++) for (int64_t i = 0; i < j; i++) std::swap(a[j * grid + i], a[i * grid + j]); };
      pass(); flip(re); flip(im); pass(); flip(re); flip(im);
    };
    both(px, py, false);
#pragma omp parallel for
    for (int64_t j = 0; j < grid; j++) for (int64_t i = 0; i < grid; i++) {
      double ky = 2 * PI / side * double(j < grid / 2 ? j : j - grid), kx = 2 * PI / side * double(i < grid / 2 ? i : i - grid) + lean * ky, k = std::hypot(kx, ky); int64_t c = j * grid + i;
      double p = k > 0 ? 2 * PI * cw::Rings::G / k * std::exp(-k * 2.5) / (wide * wide * double(gg)) : 0, re = px[c] * p, im = py[c] * p;  // the sheet is about 5 m thick
      // force = gradient of p: i k. Both parts in one complex transform.
      px[c] = float(-kx * im - ky * re); py[c] = float(kx * re - ky * im);
    }
    both(px, py, true);
#pragma omp parallel for schedule(dynamic, 2048)
    for (int64_t k = 0; k < n; k++) {
      int i, j; float fx, fy; const Block& a = b[k]; spot(a, i, j, fx, fy); int i1 = (i + 1) & (grid - 1), j1 = (j + 1) & (grid - 1);
      auto read = [&](const vector<float>& p) { return (1 - fy) * ((1 - fx) * p[int64_t(j) * grid + i] + fx * p[int64_t(j) * grid + i1]) + fy * ((1 - fx) * p[int64_t(j1) * grid + i] + fx * p[int64_t(j1) * grid + i1]); };
      double Fx = read(px), Fy = read(py), Fz = 0;
      // Bumps: a spring that gives back 40% of the speed.
      int ci = std::min(cells - 1, int(a.x / cw_)), cj = std::min(cells - 1, int(a.y / cw_)), far = std::max(1, int(std::ceil((a.r + 1) / cw_)));
      auto touch = [&](int64_t c, float ox, float oy, float ov) { for (int32_t q = first[c]; q < first[c + 1]; q++) if (q != k) {
        const Block& o = b[q]; float dx = a.x - o.x - ox, dy = a.y - o.y - oy, dz = a.z - o.z, R = a.r + o.r, d2 = dx * dx + dy * dy + dz * dz; if (d2 >= R * R || d2 <= 0) continue;
        float d = std::sqrt(d2), nx = dx / d, ny = dy / d, nz = dz / d, vn = (a.u - o.u) * nx + (a.v - o.v - ov) * ny + (a.w - o.w) * nz, f = o.m / (a.m + o.m) * std::max(0.f, float(stiff) * (R - d) - float(loss) * vn); Fx += f * nx; Fy += f * ny; Fz += f * nz; } };
      const int reach = cells;  // cells within `far` always; further ones only when a big block may stick out of them
      for (int e = -3; e <= 3; e++) for (int g = -3; g <= 3; g++) {
        int x = ci + g, turn = x < 0 ? -1 : x >= reach ? 1 : 0; float ox = float(turn * side), ov = float(-1.5 * W * side * turn); double Y = double(cj + e) * cw_; if (turn) Y += turn * slide;  // the outer copy lags by `slide`
        int y0 = int(std::floor(Y / cw_)); int xx = x - turn * cells;
        for (int t = 0; t <= (turn ? 1 : 0); t++) { int y = y0 + t, wrap = y < 0 ? -1 : y >= cells ? 1 : 0; if (y < -cells || y >= 2 * cells) wrap = int(std::floor(double(y) / cells)); y -= wrap * cells; int64_t c = int64_t(y) * cells + xx;
          if (std::max(std::abs(e), std::abs(g)) > far && (std::max(std::abs(e), std::abs(g)) - 1) * cw_ > a.r + largest[c]) continue;
          touch(c, ox, float(wrap * side - turn * slide), ov); }
      }
      ax[k] = float(Fx); ay[k] = float(Fy); az[k] = float(Fz);
    }
#pragma omp parallel for
    for (int64_t k = 0; k < n; k++) {  // turn and shear exactly enough: the magnetic-like step of Boris
      Block& a = b[k]; double X = a.x - side / 2, h = dt / 2, u = a.u + h * (ax[k] + 3 * W * W * X), v = a.v + h * ay[k], t = W * dt, c = (1 - t * t) / (1 + t * t), d = 2 * t / (1 + t * t), u2 = c * u + d * v, v2 = c * v - d * u;
      a.u = float(u2 + h * (ax[k] + 3 * W * W * X)); a.v = float(v2 + h * ay[k]); a.w += float(dt * (az[k] - W * W * a.z)); double x = a.x + dt * a.u, y = a.y + dt * a.v; a.z += float(dt * a.w);
      double slide2 = std::fmod(1.5 * W * side * (time + dt), side); if (x < 0) x += side, y -= slide2, a.v -= float(1.5 * W * side); else if (x >= side) x -= side, y += slide2, a.v += float(1.5 * W * side);
      y -= side * std::floor(y / side); a.x = std::min(float(x), std::nextafter(float(side), 0.f)); a.y = std::min(float(y), std::nextafter(float(side), 0.f));
    }
    time += dt;
    if (s % std::max<int64_t>(1, steps / 12) == 0) {
      double z2 = 0, c2 = 0, m = 0, d2 = 0; vector<double> box(size_t(std::pow(int(side / 8), 2)), 0); int nb = int(side / 8);
      for (auto& a : b) { double vy = a.v + 1.5 * W * (a.x - side / 2); m += a.m; z2 += a.m * a.z * a.z; c2 += a.m * (a.u * a.u + vy * vy); box[size_t(std::min(nb - 1, int(a.y / 8)) * nb + std::min(nb - 1, int(a.x / 8)))] += a.m; }
      double mean = m / double(box.size()); for (double x : box) d2 += (x / mean - 1) * (x / mean - 1);
      printf("orbit %5.2f  %lld blocks  thickness %.1f m  random speed %.2f mm/s  unevenness over 8 m %.2f  expected clump spacing %.0f m  %.0f s\n", time * W / 2 / PI, (long long)n, std::sqrt(12 * z2 / m), 1e3 * std::sqrt(c2 / m), std::sqrt(d2 / double(box.size())), clump, std::chrono::duration<double>(std::chrono::steady_clock::now() - clock).count()); fflush(stdout);
    }
  }
  FILE* f = fopen(argv[1], "wb"); if (!f) return perror(argv[1]), 1;
  double head[6] = {side, W, std::fmod(1.5 * W * side * time, side), sheet, place, double(n)}; fwrite(head, 8, 6, f); for (auto& a : b) { float q[4] = {a.x, a.y, a.z, a.r}; fwrite(q, 4, 4, f); } fclose(f);
}
