// The big shape of a region of the live Pelagos and the rock below it. fold_belt <latitude> <longitude> <km wide> <latitude> <longitude> <cells> <cell m> <out folder> [<cut folder> <cut folder of the region>]
// The first three name the region whose history is worked out, the next four the grid to write: every grid inside one region shows the same land.
// The game's land has high ground but no history. Here the same high ground is a mountain belt that was pushed together:
//   1. The front of the belt is where the high land falls to the sea. It is not one wall: each stretch rode its own way, and rivers leave between two stretches.
//   2. The layers buckle: from tiny differences, the wavelength that a stack of hard beds likes best grows (Biot 1961; Swift & Hohenberg 1977).
//   3. The pile breaks: faults dip inland, the land behind each one rode up over the land before it. Each has a length and dies out at its ends.
//      Because the push came at a slant, the belt broke into blocks in echelon with gravel troughs between them. Two bodies of granite froze below, volcanoes stand behind.
//   4. Rain on the steep sea side took most rock away there, so the oldest and deepest rock is at the front.
//   5. What was taken away lies before the front: gravel at the foot, then sand, then clay toward the sea. Inland the beds are nearly flat.
// The beds are a surface in space; which rock shows is where the ground cuts them. With two folders from the rivers given (the grid that is asked for: ground, and if there loose, shift_e and shift_n; the region on its 512 m grid: ground and catchment), the rock is written for the ground they cut. What rivers laid down hides the rock on plains and valley floors.
// Writes layers of state/layers.def: ground (shapes wider than about 15 km), rock, hardness, bed_e, bed_n, bed_thickness, bed_height, crack_direction, crack_spacing. And buried: m of loose gravel, sand and mud over the rock.
#include <fstream>
#include "core.h"
#include "terrain.hpp"
#include "../state/sphere.hpp"
#include "land.hpp"
#include "squares.hpp"
#include <algorithm>
#include <filesystem>
#include <queue>
#include <string>
#include <vector>
using Field = std::vector<float>;
namespace {
int N; double cell;  // the work grid, with a margin so that nothing stops at the edge of the region
double step(double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0., 1.); return x * x * (3 - 2 * x); }
double chance(int seed, int64_t a) { return cw::disturbance(uint64_t(seed), 0, a, 0); }  // -1 to 1
template <class F> void each(F f) {
#pragma omp parallel for schedule(static)
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) f(size_t(y) * size_t(N) + size_t(x), x, y);
}
Field smooth(Field a, double sigma) {  // three box means make a bell of this width
  const int r = std::max(1, int(std::lround(std::sqrt(4 * sigma * sigma / (cell * cell) + 1) / 2))); Field b(a.size());
  for (int round = 0; round < 3; round++) for (int way = 0; way < 2; way++) {
#pragma omp parallel for
    for (int line = 0; line < N; line++) { auto at = [&](int k) { k = std::clamp(k, 0, N - 1); return size_t(way ? k * int64_t(N) + line : line * int64_t(N) + k); }; double sum = 0; for (int k = -r; k <= r; k++) sum += a[at(k)]; for (int k = 0; k < N; k++) { b[at(k)] = float(sum / (2 * r + 1)); sum += a[at(k + r + 1)] - a[at(k - r)]; } }
    a.swap(b); }
  return a;
}
Field distance(const std::vector<char>& from, std::vector<int32_t>* nearest = nullptr) {  // metres to the nearest marked cell
  Field far(from.size(), 1e9f); std::vector<int32_t> who(from.size(), -1); std::priority_queue<std::pair<float, int32_t>, std::vector<std::pair<float, int32_t>>, std::greater<>> next;
  for (size_t p = 0; p < from.size(); p++) if (from[p]) far[p] = 0, who[p] = int32_t(p), next.push({0, int32_t(p)});
  while (!next.empty()) { auto [f, p] = next.top(); next.pop(); if (f > far[size_t(p)]) continue; const int x = p % N, y = p / N, o = who[size_t(p)]; for (int k = 0; k < 9; k++) { const int a = x + k % 3 - 1, b = y + k / 3 - 1; if (k == 4 || a < 0 || b < 0 || a >= N || b >= N) continue; const float g = float(std::hypot(a - o % N, b - o / N) * cell); const size_t q = size_t(b) * size_t(N) + size_t(a); if (g < far[q] - 1e-3f) far[q] = g, who[q] = o, next.push({g, int32_t(q)}); } }
  if (nearest) *nearest = who; return far;
}
// The stack of layers, from the bottom up. thick: of the whole unit, bed: of one layer in it, both m.
struct Unit { int rock; double thick, bed; };
constexpr Unit STACK[] = {{3, 1e9, 40}, {4, 2600, 3}, {21, 500, 8}, {5, 1500, .4}, {10, 420, 2.5}, {7, 700, .25}, {8, 650, 1.8}, {7, 260, .3}, {6, 380, 1.2}, {7, 150, .2}, {8, 210, 1}, {7, 340, .2}, {6, 260, 2}, {7, 190, .25}, {6, 520, 1.5}, {9, 1e9, 2.5}};  // gneiss, schist, marble, slate, quartzite, shale, limestone ...
constexpr double BASE = -4600;  // the top of the gneiss, m under the foot of the quartzite
struct Bed { int rock; double thick; };
Bed bed_at(double s) { double foot = BASE; if (s < foot) return {STACK[0].rock, STACK[0].bed}; size_t k = 1; while (s >= foot + STACK[k].thick) foot += STACK[k++].thick; return {STACK[k].rock, STACK[k].bed}; }
}  // namespace

int main(int argc, char** argv) {
  if (argc < 9) return 2;
  const double out_cell = atof(argv[7]); const int n = atoi(argv[6]); const std::string out = argv[8]; std::filesystem::create_directories(out);
  auto game = [&](const cw::live::Square& grid, int x, int y) { double d[3]; grid.point(x, y, d); for (double& v : d) v /= cw::live::RADIUS; const auto g = peri::geo::layers_at(d[0], d[1], d[2], 8); return float(g.whole + peri::geo::lithosphere::adjust(1e7 * d[0], 1e7 * d[1], 1e7 * d[2], g.ridge)); };
  // The history is worked out on one grid of 512 m for every size of cell, with a margin so that nothing stops at the edge of the region.
  cell = 512; const int rim = 236; N = int(std::lround(atof(argv[3]) * 1e3 / cell)) + 2 * rim; const size_t all = size_t(N) * size_t(N); const auto grid = cw::live::square(atof(argv[1]), atof(argv[2]), N, cell);
  Field today(all); each([&](size_t p, int x, int y) { today[p] = game(grid, x, y); });

  // The sea is what is joined to deep water; hollows on land are left for the rivers.
  std::vector<char> sea(all); { std::vector<int32_t> list; for (size_t p = 0; p < all; p++) if (today[p] < -40) sea[p] = 1, list.push_back(int32_t(p)); for (size_t k = 0; k < list.size(); k++) { const int x = list[k] % N, y = list[k] / N; for (int e = 0; e < 4; e++) { const int a = x + (e == 0) - (e == 1), b = y + (e == 2) - (e == 3); if (a < 0 || b < 0 || a >= N || b >= N) continue; const size_t q = size_t(b) * size_t(N) + size_t(a); if (!sea[q] && today[q] < 0) sea[q] = 1, list.push_back(int32_t(q)); } }
    std::vector<char> seen(all); for (size_t s = 0; s < all; s++) if (sea[s] && !seen[s]) { std::vector<int32_t> pool{int32_t(s)}; seen[s] = 1; bool open = false; for (size_t k = 0; k < pool.size(); k++) { const int x = pool[k] % N, y = pool[k] / N; for (int e = 0; e < 4; e++) { const int a = x + (e == 0) - (e == 1), b = y + (e == 2) - (e == 3); if (a < 0 || b < 0 || a >= N || b >= N) { open = true; continue; } const size_t q = size_t(b) * size_t(N) + size_t(a); if (sea[q] && !seen[q]) seen[q] = 1, pool.push_back(int32_t(q)); } } if (!open && double(pool.size()) * cell * cell < 4e9) for (int32_t p : pool) sea[size_t(p)] = 0; } }
  const Field to_sea = distance(sea);
  Field dry(all); for (size_t p = 0; p < all; p++) dry[p] = std::max(0.f, today[p]); const Field low = smooth(dry, 9e3), wide = smooth(dry, 2.8e4);

  // 1. The front, how far inland of it each point lies (s), and how far along it (t).
  std::vector<char> high(all), front(all); for (size_t p = 0; p < all; p++) high[p] = wide[p] > 1100 && !sea[p]; for (int y = 1; y < N - 1; y++) for (int x = 1; x < N - 1; x++) { const size_t p = size_t(y) * size_t(N) + size_t(x); if (high[p] && !(high[p - 1] && high[p + 1] && high[p - size_t(N)] && high[p + size_t(N)])) front[p] = 1; }
  std::vector<int32_t> foot_of; Field inland = distance(front, &foot_of), belt(all, 1), along(all); if (foot_of[0] < 0) { fprintf(stderr, "no high ground here\n"); return 1; }
  for (size_t p = 0; p < all; p++) belt[p] = float(step(1.5e5, 6e4, to_sea[size_t(foot_of[p])])); belt = smooth(belt, 2e4);  // only a side that faces the sea was pushed
  { Field walk(all, -1); double start = 0; for (size_t s = 0; s < all; s++) if (front[s] && walk[s] < 0) for (int round = 0; round < 2; round++) {  // from any cell to the far end, then from that end along the whole front
        static std::vector<int32_t> line; const size_t from = round ? size_t(line.back()) : s; for (int32_t p : line) if (round) walk[size_t(p)] = -1; line.assign(1, int32_t(from)); walk[from] = float(start);
        for (size_t k = 0; k < line.size(); k++) for (int e = 0; e < 9; e++) { const size_t q = size_t(line[k] + (e / 3 - 1) * N + e % 3 - 1); if (front[q] && walk[q] < 0) walk[q] = walk[size_t(line[k])] + float(cell * (e % 2 ? 1 : 1.32)), line.push_back(int32_t(q)); }
        if (round) start = walk[size_t(line.back())] + 5e5, line.clear(); }
    for (size_t p = 0; p < all; p++) along[p] = walk[size_t(foot_of[p])]; along = smooth(along, 5e3); }
  for (size_t p = 0; p < all; p++) if (!high[p]) inland[p] = -inland[p]; inland = smooth(inland, 7e3);
  // Way across the belt; the belt bends, so this turns along it.
  Field across_x(all), across_y(all); { const Field g = smooth(inland, 1e4); each([&](size_t p, int x, int y) { const size_t w = size_t(N); const double a = g[x < N - 1 ? p + 1 : p] - g[x ? p - 1 : p], b = g[y < N - 1 ? p + w : p] - g[y ? p - w : p], l = std::max(1e-6, std::hypot(a, b)); across_x[p] = float(a / l), across_y[p] = float(b / l); }); }

  auto weak = [&](int seed, double wide_) { Field f(all); each([&](size_t p, int x, int y) { f[p] = float(chance(seed, int64_t(std::floor((x - N / 2) * cell / 2048)) * 100003 + int64_t(std::floor((y - N / 2) * cell / 2048)))); }); f = smooth(f, wide_); double sum = 0; for (float a : f) sum += a * a; const float scale = float(1 / std::sqrt(sum / double(all))); for (float& a : f) a *= scale; return f; };  // the crust is not equally strong everywhere: smooth, about 1 large
  const Field soft = weak(42, 1.3e4), thick = weak(43, 1.7e4);
  // The front breaks into stretches some 50 km long. Each came forward its own way and carries its own height; between two of them the land is low and a river comes out.
  Field gap(all), height(all); each([&](size_t p, int, int) { const double t = along[p]; double shift = 0, high_ = 1, low_ = 0; const int64_t k = int64_t(std::floor(t / 5e4)); for (int64_t i = k - 1; i <= k + 2; i++) { const double at = i * 5e4 + 1.7e4 * chance(81, i), now = step(at - 7e3, at + 7e3, t); if (i == k - 1) shift = chance(82, i), high_ = chance(83, i); else shift += now * (chance(82, i) - shift), high_ += now * (chance(83, i) - high_); low_ = std::max(low_, std::exp(-std::pow((t - at) / 9.5e3, 2)) * (.65 + .35 * chance(84, i))); }
    gap[p] = float(low_ * belt[p]), height[p] = float(high_); inland[p] -= float(belt[p] * 1.5e4 * shift * std::exp(-std::max(0., double(inland[p])) / 5e4)); });
  gap = smooth(gap, 1500), height = smooth(height, 4e3), inland = smooth(inland, 1500);

  // 2. Buckling. u: height of a folded layer, 1 is a full fold. Along the belt folds stay long, but they end and others begin. Solved on its own grid, some seven cells to a fold.
  Field folds = smooth(belt, 4.5e4), u(all); for (float& f : folds) f = std::min(1.f, 1.7f * f); {  // the push reached far to both sides of the belt
    const double wave = 1.05e4, wide_cell = 1500, h = 2 * M_PI * wide_cell / wave, stiff = .22; const int M = int(N * cell / wide_cell); const size_t W = size_t(M); Field a(W * W), b(W * W), c(W * W), ex(W * W), ey(W * W), push(W * W), size(W * W);
    for (int y = 0; y < M; y++) for (int x = 0; x < M; x++) { const size_t q = size_t(y) * W + size_t(x), p = size_t(std::min(N - 1., (y + .5) * wide_cell / cell)) * size_t(N) + size_t(std::min(N - 1., (x + .5) * wide_cell / cell)); const double s = inland[p]; a[q] = float(.3 * chance(41, int64_t(q))), ex[q] = across_x[p], ey[q] = across_y[p], push[q] = float(folds[p] * (1.0 + .75 * soft[p]) * step(-3.5e4, 5e3, s) * (1 - step(6e4, 1.9e5, s)) - .3), size[q] = float(std::clamp(std::exp(.62 * thick[p]), .42, 2.6)); }  // strongest at the front, dying out inland
    const double dt = 1.6 / (std::pow(1 - 4 * 2.6 / (h * h), 2) + 21 * stiff / (h * h)); const int rounds = int(16 / dt);
    auto curve = [&](const Field& f, size_t p, bool across) { const double m = f[p], xx = f[p + 1] + f[p - 1] - 2 * m, yy = f[p + W] + f[p - W] - 2 * m, xy = .25 * (f[p + W + 1] + f[p - W - 1] - f[p + W - 1] - f[p - W + 1]), i = ex[p], j = ey[p]; return (across ? i * i * xx + 2 * i * j * xy + j * j * yy : j * j * xx - 2 * i * j * xy + i * i * yy) * size[p] / (h * h); };  // size: thick layers make wide folds
    for (int t = 0; t < rounds; t++) {
#pragma omp parallel for
      for (int y = 1; y < M - 1; y++) for (int x = 1; x < M - 1; x++) { const size_t p = size_t(y) * W + size_t(x); b[p] = float(a[p] + curve(a, p, true)); }
#pragma omp parallel for
      for (int y = 1; y < M - 1; y++) for (int x = 1; x < M - 1; x++) { const size_t p = size_t(y) * W + size_t(x); c[p] = float(a[p] + dt * (push[p] * a[p] - b[p] - curve(b, p, true) + stiff * curve(a, p, false) - a[p] * a[p] * a[p])); }
      a.swap(c); }
    for (int y = 0; y < M; y++) cw::live::solve(&a[size_t(y) * W], M, 1); for (int x = 0; x < M; x++) cw::live::solve(&a[size_t(x)], M, M);  // a smooth curve through the cells
    each([&](size_t p, int x, int y) { const double i = std::clamp((x + .5) * cell / wide_cell - .5, 1., M - 3.), j = std::clamp((y + .5) * cell / wide_cell - .5, 1., M - 3.); const int I = int(i), J = int(j); auto weigh = [](double f, double* w) { const double g = 1 - f; w[0] = g * g * g / 6, w[3] = f * f * f / 6, w[1] = 2. / 3 - f * f * (2 - f) / 2, w[2] = 2. / 3 - g * g * (2 - g) / 2; }; double wx[4], wy[4], sum = 0; weigh(i - I, wx), weigh(j - J, wy); for (int m = 0; m < 16; m++) sum += wx[m % 4] * wy[m / 4] * a[size_t(J + m / 4 - 1) * W + size_t(I + m % 4 - 1)]; u[p] = float(sum); });
    const Field even = u; each([&](size_t p, int x, int y) { const double lean = 1100 * folds[p] * even[p] / cell; const int i = std::clamp(int(std::lround(x + lean * across_x[p])), 0, N - 1), j = std::clamp(int(std::lround(y + lean * across_y[p])), 0, N - 1); u[p] = even[size_t(j) * size_t(N) + size_t(i)]; }); u = smooth(u, 600); }  // the push came from the sea, so folds lean over inland: one side steep, one gentle

  // 3. Faults: a new one breaks where the last sheet became too long to push. Rock behind it rode up.
  Field ride(all), broken(all); each([&](size_t p, int, int) {
    const double s = inland[p], t = along[p]; double sum = 0, near = 0, at = 0; const int64_t here = int64_t(std::floor(t / 6e4)); for (int k = 0; k < 9; k++) {
      for (int64_t part = here - 2; part <= here + 2; part++) { const double length_ = 5.5e4 + 2.5e4 * chance(51 + k, part), middle = (double(part) + .5) * 6e4 + 2.2e4 * chance(61 + k, part), way = (t - middle) / length_; if (std::fabs(way) >= 1) continue;
        const double throw_ = (k ? 2300. * std::exp(-k / 3.5) : 3000.) * std::sqrt(1 - way * way), d = s - at - (k ? 4e3 * chance(71 + k, part) : 0) - 2.5e3 * way * way;
        sum += belt[p] * (d > 0 ? throw_ * std::exp(-d / 1.7e4) : -.22 * throw_ * std::exp(d / 5e3)); near = std::max(near, belt[p] * throw_ / 3000 * std::exp(-std::fabs(d) / 1.5e3)); }
      at += 1.05e4 + 2.4e3 * k; }
    ride[p] = float(sum), broken[p] = float(near); });
  ride = smooth(ride, 700);

  // 4. The plates meet at a slant, so the belt did not rise as one wall: it broke into blocks in echelon, row behind row, each turned a little from the belt and overlapping the next by a third. Each has its own highest part. Between them lie long troughs that filled with gravel.
  struct Block { double x, y, e, n, length, width, height, peak; };  // middle in cells, way along it, half its length and width in m, height in m over the troughs, where along it the highest part is
  std::vector<Block> blocks; Field uplift(all); {
    constexpr double ROW[][2] = {{1.7e4, 2500}, {5e4, 3150}, {8.6e4, 1900}, {1.2e5, 1000}};  // m behind the front, height
    for (int row = 0; row < 4; row++) { std::vector<std::pair<float, int32_t>> line; for (size_t p = 0; p < all; p++) if (std::fabs(inland[p] - ROW[row][0]) < 400 && belt[p] > .35 && !sea[p]) line.push_back({along[p], int32_t(p)}); std::sort(line.begin(), line.end());
      const size_t first = blocks.size(); double skip = row % 2 ? 3e4 : 0; const double start = line.empty() ? 0 : line[0].first; for (auto [t, p] : line) { if (t < start + skip) continue; const int64_t id = int64_t(blocks.size()) + 1; const size_t q = size_t(p); const double x = p % N, y = p / N, half = 3.3e4 + 1.2e4 * chance(91, id);
        bool room = true; for (size_t k = first; k < blocks.size(); k++) room &= std::hypot(x - blocks[k].x, y - blocks[k].y) * cell > .72 * (half + blocks[k].length); if (!room) continue;
        const double turn = .27 + .12 * chance(92, id), e = -across_y[q], n_ = across_x[q]; blocks.push_back({x, y, e * std::cos(turn) - n_ * std::sin(turn), e * std::sin(turn) + n_ * std::cos(turn), half, (1.05e4 + 3e3 * chance(93, id)) * (row == 3 ? .8 : 1), ROW[row][1] * (1 + .16 * chance(94, id)) * belt[q], .45 * chance(95, id)}); } }
    each([&](size_t p, int x, int y) { double sum = 0; const double bend = 2.6e3 * soft[p]; for (const Block& b : blocks) { const double dx = (x - b.x) * cell, dy = (y - b.y) * cell, a = (dx * b.e + dy * b.n) / b.length; if (std::fabs(a) > 1.5) continue; const double c = (dx * b.n - dy * b.e + bend) / b.width;  // the sea side is a fault and steep, the other side leans
        const double way = (a - b.peak) / (a > b.peak ? 1 - b.peak : 1 + b.peak), crest = b.height * (.42 + .58 * std::exp(-2.2 * way * way)) * step(1.3, .8, std::fabs(a)); sum += std::pow(crest * std::exp(-std::pow(std::fabs(c / (c < 0 ? .75 : 1.25)), 2.2)), 4); }
      uplift[p] = float(std::pow(sum, .25)); });
    uplift = smooth(uplift, 1500); }

  // 5. The ground. Along the belt, the peaks are high where they are high today.
  Field top(all); { Field peak(all); for (size_t p = 0; p < all; p++) peak[p] = std::max(0.f, low[p] - wide[p]); top = smooth(peak, 3e4); }
  // Mud and gravel spread like heat, so the plain between the range and the sea, and the sea floor, are smooth in every direction: solved, not measured from the shore.
  Field plain(all); { std::vector<char> held(all); each([&](size_t p, int x, int y) { bool edge = false; for (int k = 0; k < 4; k++) { const int a = std::clamp(x + (k == 0) - (k == 1), 0, N - 1), c = std::clamp(y + (k == 2) - (k == 3), 0, N - 1); edge |= sea[size_t(c) * size_t(N) + size_t(a)] != sea[p]; }
      if (edge) held[p] = 1, plain[p] = sea[p] ? -2.f : 2.f; else if (!sea[p] && inland[p] > 0) held[p] = 1, plain[p] = 330 + 260 * gap[p]; });
    const double far = std::pow(9e4 / cell, 2), rain = 5e-8 * cell * cell, over = 1.985; for (int round = 0; round < 1500; round++) for (int half = 0; half < 2; half++) {
#pragma omp parallel for
      for (int y = 0; y < N; y++) for (int x = (y + half) % 2; x < N; x += 2) { const size_t p = size_t(y) * size_t(N) + size_t(x); if (held[p]) continue; const double sum = plain[x ? p - 1 : p + 1] + plain[x < N - 1 ? p + 1 : p - 1] + plain[y ? p - size_t(N) : p + size_t(N)] + plain[y < N - 1 ? p + size_t(N) : p - size_t(N)];
        const double next = sea[p] ? (sum - 620 / far) / (4 + 1 / far) : (sum + rain) / 4; plain[p] += float(over * (next - plain[p])); } } }
  // Molten rock rose behind the front. Two bodies of it froze below the highest blocks as granite; where it broke through, volcanoes stand on the high land behind the range.
  struct Body { double x, y, size, top; }; std::vector<Body> granite, volcanoes; Field cone(all); {
    std::vector<const Block*> order; for (const Block& b : blocks) if (b.x > rim && b.y > rim && b.x < N - rim && b.y < N - rim) order.push_back(&b); std::sort(order.begin(), order.end(), [](const Block* a, const Block* b) { return a->height > b->height; });
    for (const Block* b : order) { bool room = granite.size() < 2; for (const Body& g : granite) room &= std::hypot(g.x - b->x, g.y - b->y) * cell > 1.2e5; if (room) granite.push_back({b->x + b->e * b->peak * b->length / cell, b->y + b->n * b->peak * b->length / cell, 1.35e4 + 2.5e3 * chance(97, int64_t(granite.size())), 0}); }
    for (int64_t t = 0; t < 4000; t++) { const int x = int((.5 + .5 * chance(98, t)) * (N - 1)), y = int((.5 + .5 * chance(99, t)) * (N - 1)); const size_t p = size_t(y) * size_t(N) + size_t(x); if (belt[p] < .5 || inland[p] < 1.42e5 || inland[p] > 1.7e5) continue; bool room = true; for (const Body& v : volcanoes) room &= std::hypot(v.x - x, v.y - y) * cell > 4.5e4; if (room) volcanoes.push_back({double(x), double(y), 8.5e3 + 3e3 * chance(96, t), 2100 + 700 * chance(95, t)}); }
    each([&](size_t p, int x, int y) { for (const Body& v : volcanoes) { const double f = std::hypot(x - v.x, y - v.y) * cell / v.size * (1 + .2 * soft[p]); if (f < 3) cone[p] += float(v.top * (std::exp(-1.6 * f) - std::exp(-4.8)) * step(3, 2, f) - .28 * v.top * std::exp(-std::pow(f / .11, 2))); } }); }
  Field shape(all), datum(all), trough(all); each([&](size_t p, int, int) {
    const double s = inland[p], b = belt[p], up = step(-6e3 - 5.5e4 * (1 - b), 1.4e4 + 5.5e4 * (1 - b), s), river = gap[p] * std::exp(-std::max(0., s) / 3e4), plateau = 2000 * std::tanh(wide[p] / 2100) * (1 - .3 * river);
    uplift[p] *= float((1 - .8 * river) * (.9 + .1 * height[p]) + b * .0006 * top[p]);
    shape[p] = sea[p] ? plain[p] : float(plain[p] * (1 - up) + (plateau + uplift[p]) * up + 150 * u[p] * up * folds[p] + std::max(0.f, cone[p]));
    // Height of the foot of the quartzite. Far from the belt it hardly leans; in the belt it was carried up, most in the blocks, and most of what lay on it is gone.
    datum[p] = float(-1250 - .0035 * std::max(0., s) + b * (4300 * std::exp(-std::pow((s - 3.2e4) / (s < 3.2e4 ? 2.6e4 : 7e4), 2)) + .8 * ride[p]) + folds[p] * (1250 * u[p] + 260 * thick[p]) + 2.3 * uplift[p]);
    trough[p] = float(b * step(5e3, 1.4e4, s) * step(1.5e5, 1.2e5, s) * step(900, 350, uplift[p])); });

  Field roof(all, -1e5f); each([&](size_t p, int x, int y) { for (const Body& g : granite) { const double e = (x - g.x) * cell, n_ = (y - g.y) * cell, a = (e * across_x[p] + n_ * across_y[p]) / g.size, b = (-e * across_y[p] + n_ * across_x[p]) / (1.7 * g.size), f = a * a + b * b; if (f < 6) roof[p] = std::max(roof[p], float(shape[size_t(g.y) * size_t(N) + size_t(g.x)] + 500 - 2600 * f + 350 * soft[p])); } }); roof = smooth(roof, 1200);

  // The layers for the region itself, on the grid that was asked for.
  const auto target = cw::live::square(atof(argv[4]), atof(argv[5]), n, out_cell); const size_t cells = size_t(n) * size_t(n);
  auto between = [&](const Field& f, double x, double y) {  // a smooth curve through the coarse cells, without edges between them
    x = std::clamp(x, 1., N - 3.), y = std::clamp(y, 1., N - 3.); const int i = int(x), j = int(y); double wx[4], wy[4], sum = 0; auto weigh = [](double a, double* w) { const double b = 1 - a; w[0] = b * b * b / 6, w[3] = a * a * a / 6, w[1] = 2. / 3 - a * a * (2 - a) / 2, w[2] = 2. / 3 - b * b * (2 - b) / 2; }; weigh(x - i, wx), weigh(y - j, wy);
    for (int m = 0; m < 16; m++) sum += wx[m % 4] * wy[m / 4] * f[size_t(j + m / 4 - 1) * size_t(N) + size_t(i + m % 4 - 1)]; return sum; };
  const bool cut = argc > 10; auto read = [&](int folder, const char* name, size_t many, bool must) { Field f(many); const std::string path = std::string(argv[folder]) + "/" + name; if (!must && !std::filesystem::exists(path)) return Field(); std::ifstream in(path, std::ios::binary); if (!in.read(reinterpret_cast<char*>(f.data()), std::streamsize(many * 4))) { fprintf(stderr, "cannot read %s\n", path.c_str()); exit(1); } return f; };
  Field shift_e, shift_n, loose; if (cut) shift_e = read(9, "shift_e.f32", cells, false), shift_n = read(9, "shift_n.f32", cells, false), loose = read(9, "loose.f32", cells, false); if (shift_e.empty() || shift_n.empty()) shift_e.clear(), shift_n.clear();  // m; the finer grid took its ground from the point p + shift of the region
  auto coarse = [&](size_t p, double& x, double& y) { double d[3]; target.point(double(p % size_t(n)), double(p / size_t(n)), d); x = (d[0] * grid.e[0] + d[1] * grid.e[1] + d[2] * grid.e[2] + (shift_e.empty() ? 0 : shift_e[p])) / cell + .5 * N - .5, y = (d[0] * grid.f[0] + d[1] * grid.f[1] + d[2] * grid.f[2] + (shift_n.empty() ? 0 : shift_n[p])) / cell + .5 * N - .5; };
  Field ground(cells); if (cut) ground = read(9, "ground.f32", cells, true); else {
#pragma omp parallel for schedule(dynamic, 4096)
    for (size_t p = 0; p < cells; p++) { double x, y; coarse(p, x, y); const size_t q = size_t(y + .5) * size_t(N) + size_t(x + .5); const bool wet = game(target, int(p % size_t(n)), int(p / size_t(n))) < 0 && (sea[q] || sea[q + 1] || sea[q - 1] || sea[q + size_t(N)] || sea[q - size_t(N)]); const double h = between(shape, x, y);
      ground[p] = float(wet ? std::min(-1., h) : std::max(1., std::min(h, 3 + .3 * between(to_sea, x, y)))); } }  // the coast of today; behind it the land may rise at 17 degrees

  // Gravel, sand and clay that the rivers carried out of the range: much where a great river comes out, less the further they went. Solved like the plain.
  Field feed(all); each([&](size_t p, int, int) { feed[p] = .3f + .7f * gap[p]; });
  Field floor(all), flat(all); if (cut) { const int M = N - 2 * rim; const Field water = read(10, "catchment.f32", size_t(M) * size_t(M), true), land = read(10, "ground.f32", size_t(M) * size_t(M), true); Field most(all); for (int y = 0; y < M; y++) for (int x = 0; x < M; x++) most[size_t(y + rim) * size_t(N) + size_t(x + rim)] = water[size_t(y) * size_t(M) + size_t(x)];
    for (size_t p = 0; p < all; p++) feed[p] = float(std::min(1.3, .75 * std::pow(std::exp2(double(most[p])) / 1e9, .3)));  // 1000 km2 of mountains feed a fan of the usual size
    Field widest(all); const int reach = 5; for (int y = reach; y < N - reach; y++) for (int x = reach; x < N - reach; x++) { float best = 0; for (int b = -reach; b <= reach; b++) for (int a = -reach; a <= reach; a++) if (a * a + b * b <= reach * reach) best = std::max(best, feed[size_t(y + b) * size_t(N) + size_t(x + a)]); widest[size_t(y) * size_t(N) + size_t(x)] = best; } feed = smooth(widest, 1200);
    // Valley floors and plains: a smooth surface through the lowest ground of each kilometre and a half, flat where it leans less than about a degree.
    Field low_(all); for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { float least = 1e9f; for (int k = 0; k < 9; k++) least = std::min(least, land[size_t(std::clamp(y - rim + k / 3 - 1, 0, M - 1)) * size_t(M) + size_t(std::clamp(x - rim + k % 3 - 1, 0, M - 1))]); low_[size_t(y) * size_t(N) + size_t(x)] = least; } floor = smooth(low_, 900);
    each([&](size_t p, int x, int y) { const size_t w = size_t(N); const double a = floor[x < N - 1 ? p + 1 : p] - floor[x ? p - 1 : p], b = floor[y < N - 1 ? p + w : p] - floor[y ? p - w : p]; flat[p] = float(step(.035, .012, std::hypot(a, b) / (2 * cell))); }); }
  auto spread = [&](double far_) { Field f(all); std::vector<char> held(all); for (size_t p = 0; p < all; p++) if (sea[p]) held[p] = 1; else if (inland[p] > 0) held[p] = 1, f[p] = feed[p] * belt[p];
    const double lose = std::pow(cell / far_, 2); for (int round = 0; round < 400; round++) for (int half = 0; half < 2; half++) {
#pragma omp parallel for
      for (int y = 1; y < N - 1; y++) for (int x = 1 + (y + half) % 2; x < N - 1; x += 2) { const size_t p = size_t(y) * size_t(N) + size_t(x); if (!held[p]) f[p] += float(1.9 * ((f[p - 1] + f[p + 1] + f[p - size_t(N)] + f[p + size_t(N)]) / (4 + lose) - f[p])); } }
    return f; };
  const Field gravel = spread(1.4e4), sand = spread(9e4);
  auto store = [&](const char* name, auto value, auto kind) { using T = decltype(kind); std::vector<T> a(cells);
#pragma omp parallel for
    for (size_t p = 0; p < cells; p++) { double x, y; coarse(p, x, y); a[p] = T(value(p, x, y)); } std::ofstream f(out + "/" + name, std::ios::binary); f.write(reinterpret_cast<const char*>(a.data()), std::streamsize(cells * sizeof(T))); if (!f.flush()) exit(1); return a; };
  // m of young ground. After the rivers: what they left, and up to 25 m over the floor of a wide valley; a hill that stands out of it shows its rock, so the edge follows the ground. Before them: the plain at the foot of the range.
  Field open(all); for (size_t p = 0; p < all; p++) open[p] = sea[p]; open = smooth(open, 1.2e4);  // land that juts out into the sea is still there because it is rock: waves took the clay
  auto cover = [&](size_t p, double x, double y) { return ground[p] < 0 ? 60. : -200 * step(.54, .64, between(open, x, y)) + (cut ? std::max(loose.empty() ? 0. : loose[p] - 4., 25 * between(flat, x, y) - std::max(0., ground[p] - between(floor, x, y))) : between(inland, x, y) > 0 ? 400 * between(trough, x, y) - 100 : 2200 * std::max(0., between(sand, x, y)) - 60); };
  auto fill = [&](size_t p, double x, double y) { return cover(p, x, y) > 0; };
  auto rock_at = [&](size_t p, double x, double y) -> Bed { return fill(p, x, y) ? Bed{7, .3} : between(cone, x, y) > 25 ? Bed{11, 6} : ground[p] < between(roof, x, y) ? Bed{1, 12} : bed_at(ground[p] - between(datum, x, y)); };
  auto slope = [&](double x, double y, double dx, double dy) { return (between(datum, x + dx, y + dy) - between(datum, x - dx, y - dy)) / (2 * cell); };
  if (!cut) store("ground.f32", [&](size_t p, double, double) { return ground[p]; }, float());
  store("bed_height.f32", [&](size_t p, double x, double y) { return ground[p] - between(datum, x, y); }, float());
  const auto rocks = store("rock.u8", [&](size_t p, double x, double y) { return rock_at(p, x, y).rock; }, uint8_t());
  static const double hard[] = {.5, .95, .8, .85, .4, .3, .5, .06, .7, .4, 1., .75, .85, .7, .15, .6, .8, .35, .1, .08, .1, .45, .1, .04};  // how a river feels them: shale gives way some 15 times as fast as quartzite
  store("hardness.u8", [&](size_t p, double x, double y) { return std::lround(255 * hard[rock_at(p, x, y).rock] * (fill(p, x, y) ? 1 : 1 - .55 * between(broken, x, y))); }, uint8_t());  // broken rock along a fault is weak
  store("bed_e.f32", [&](size_t p, double x, double y) { return fill(p, x, y) ? 0. : slope(x, y, 1, 0); }, float()); store("bed_n.f32", [&](size_t p, double x, double y) { return fill(p, x, y) ? 0. : slope(x, y, 0, 1); }, float());
  store("bed_thickness.f32", [&](size_t p, double x, double y) { return std::log2(rock_at(p, x, y).thick); }, float());
  store("crack_direction.u8", [&](size_t, double x, double y) { return std::lround(std::fmod(std::atan2(between(across_y, x, y), between(across_x, x, y)) * 57.29577951308232 + 12 * between(u, x, y) + 720, 180) / .703125); }, uint8_t());  // open along the push
  store("crack_spacing.f32", [&](size_t p, double x, double y) { return std::log2(rock_at(p, x, y).thick * .8 * (1 - .7 * between(broken, x, y))); }, float());
  store("buried.f32", [&](size_t p, double x, double y) { return ground[p] < 0 ? 60. : fill(p, x, y) ? 1.5 + (cut || between(inland, x, y) > 0 ? cover(p, x, y) : std::min(cover(p, x, y), 25 + 90 * std::max(0., between(gravel, x, y)))) : 1.5; }, float());
  double most = -1e9, least = 1e9; size_t under = 0; std::vector<size_t> kinds(24); for (size_t p = 0; p < cells; p++) { most = std::max(most, double(ground[p])), least = std::min(least, double(ground[p])); if (ground[p] < 0) under++; else kinds[rocks[p]]++; }
  printf("%zu blocks, %zu bodies of granite, %zu volcanoes\n", blocks.size(), granite.size(), volcanoes.size()); printf("ground %.0f to %.0f m, sea on %.1f%%\n", least, most, 100. * double(under) / double(cells)); for (size_t k = 0; k < 24; k++) if (kinds[k]) printf("  rock %zu: %.1f%% of the land\n", k, 100. * double(kinds[k]) / double(cells - under));
}
