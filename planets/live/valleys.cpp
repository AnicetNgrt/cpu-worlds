// Real valleys for the whole live Pelagos: valleys <places> <folder> <first level> <last level> <out>
// Takes the live land as it is, lets rivers.cpp run on it square by square and writes what changed as a Relief file (valley-file.hpp).
// The first level (3.8 km cells at 4) runs for 10 million years, each finer one goes on from it for 2 more. Work files of each level stay in <folder> and are used again.
// The sea, lakes with water, big rivers, places and the solved squares of the game keep their ground: the new valleys end at them.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>
#include <omp.h>
#include "balance.hpp"
#include "terrain.hpp"
#include "valley-file.hpp"
#include "../simulate/rivers.hpp"
using namespace cw;
namespace game = peri::geo;
using Floats = std::vector<float>;
constexpr double R = 1e7, SEA = 7790, WAY_OUT = 40'000;  // m
constexpr int RAMP = 96, MARGIN = 100;  // cells: the band in which two squares are mixed, how far they overlap at least
static double smooth(double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); }
static double clock_() { static const auto t = std::chrono::steady_clock::now(); return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); }
static double noise(int seed, V3 p) {  // smooth, -1..1, one step for each unit of p
  const int64_t x = int64_t(std::floor(p.x)), y = int64_t(std::floor(p.y)), z = int64_t(std::floor(p.z)); const double a = smooth(p.x - double(x)), b = smooth(p.y - double(y)), c = smooth(p.z - double(z)); double s = 0;
  for (int k = 0; k < 8; k++) s += (k & 1 ? a : 1 - a) * (k & 2 ? b : 1 - b) * (k & 4 ? c : 1 - c) * disturbance(uint64_t(seed) + 1000 * uint64_t(z + (k >> 2) + 100000), 0, x + (k & 1), y + (k >> 1 & 1));
  return s;
}
struct Places { std::vector<std::array<double, 4>> at; double free(V3 d, double margin = 4000) const { double w = 1; for (const auto& q : at) { const double x = d.x - q[0], y = d.y - q[1], z = d.z - q[2], r2 = x * x + y * y + z * z, far = (q[3] + margin + WAY_OUT) / R; if (r2 < far * far) w = std::min(w, smooth((std::sqrt(r2) * R - q[3] - margin) / WAY_OUT)); } return w; } };

// ground: the mean of a cell, m above the sea. low: its lowest point. keep: 1 where the ground must stay.
static void look(World& w) {
  if (w.has("low")) return;
  const Grid& g = w.grid; auto ground = w.field("ground"), keep = w.field("keep"); const int fine = g.level < 6 ? 3 : 2; std::vector<uint8_t> river(size_t(g.cells));
  if (const auto* a = game::hydro::trunks::atlas.data) {
    using namespace game::hydro;
#pragma omp parallel for schedule(dynamic, 256)
    for (int r = 0; r < trunks::regions; r++) for (unsigned t = a[r]; t < a[r + 1]; t += trunks::words) {
      const int f = r / (trunks::pitch * trunks::pitch); double p[3], u = ((r % trunks::pitch) * 256 + int(a[t] & 255) - cells + .5) * span, v = ((r / trunks::pitch % trunks::pitch) * 256 + int(a[t] >> 8 & 255) - cells + .5) * span;
      u /= std::sqrt(scaleFace * scaleFace - u * u), v /= std::sqrt(scaleFace * scaleFace - v * v); const double s = 1 / std::sqrt(1 + u * u + v * v); p[(f / 2 + 1) % 3] = u * s, p[(f / 2 + 2) % 3] = v * s, p[f / 2] = f & 1 ? -s : s;
      const FacePoint at = locate({p[0], p[1], p[2]}); auto cell = [&](double c) { return std::clamp<int64_t>(int64_t((c + 1) / 2 * double(g.n)), 0, g.n - 1); };
#pragma omp atomic write
      river[size_t(g.index({at.face, cell(at.a), cell(at.b)}))] = 1;
    }
  }
  std::vector<float> lowest(size_t(g.cells));
#pragma omp parallel for schedule(dynamic, 1)
  for (int64_t row = 0; row < 6 * g.n; row++) for (int64_t i = row * g.n; i < (row + 1) * g.n; i++) {
    const Cell c = g.cell(i); double sum = 0, low = 1e9; int n = 0; bool stay = river[size_t(i)];
    auto one = [&](double a, double b) {
      const V3 d = direction(c.face, 2 * (double(c.x) + a) / double(g.n) - 1, 2 * (double(c.y) + b) / double(g.n) - 1) * R; const double h = game::hydro::datum<true>(d.x, d.y, d.z) - SEA; sum += h, low = std::min(low, h), n++;
      if (h > 0 && !stay) { const auto pool = game::basin::get(d.x, d.y, d.z, game::lithosphere::steer(d.x, d.y, d.z)); stay = pool.coverage > .15 && pool.level > 0; }
    };
    one(.5, .5); if (low > -800) for (int k = 0; k < fine * fine; k++) if (2 * (k % fine) + 1 != fine || 2 * (k / fine) + 1 != fine) one((k % fine + .5) / fine, (k / fine + .5) / fine);
    const V3 d = g.middle(i); if (sum > 0 && !stay && peri::ranges::enabled()) stay = peri::ranges::inside(0, d.x * R, d.y * R, d.z * R) > 0;
    ground[size_t(i)] = float(sum / n), lowest[size_t(i)] = float(low), keep[size_t(i)] = stay;
  }
  std::vector<uint8_t> coast(size_t(g.cells));
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < g.cells; i++) { bool sea = lowest[size_t(i)] <= 0; for (int k = 0; k < 8; k++) sea |= ground[size_t(g.neighbour(i, k))] <= 0; coast[size_t(i)] = sea; }
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < g.cells; i++) if (coast[size_t(i)]) keep[size_t(i)] = 1;
  auto low = w.field("low"); std::copy(lowest.begin(), lowest.end(), low.begin());
}

// change: new height minus ground, before the places are taken out.
static void run(World& w, World* rough, const Places& places) {
  if (w.has("change")) return;
  const Grid& g = w.grid; auto ground = w.field("ground"), keep = w.field("keep"); std::span<float> before; if (rough) before = rough->field("change");
  const int BITS = g.level < 5 ? 10 : 11, SIDE = 1 << BITS;  // cells along a square: the smaller they are, the more threads fit into the memory of a core, but the more land is done twice
  const int many = int((g.n + SIDE - 2 * MARGIN - 1) / (SIDE - 2 * MARGIN)); const double core = double(g.n) / many;
  struct Square { Cell corner; int64_t land; }; std::vector<Square> squares;
  for (int f = 0; f < 6; f++) for (int b = 0; b < many; b++) for (int a = 0; a < many; a++) squares.push_back({{f, int64_t(std::floor((a + .5) * core)) - SIDE / 2, int64_t(std::floor((b + .5) * core)) - SIDE / 2}, 0});
#pragma omp parallel for schedule(dynamic, 1)
  for (Square& q : squares) for (int64_t i = 0; i < int64_t(SIDE) * SIDE; i += 5) q.land += ground[size_t(g.index(wrap(g.n, {q.corner.face, q.corner.x + i % SIDE, q.corner.y + i / SIDE})))] > 0;
  std::erase_if(squares, [](const Square& q) { return q.land == 0; }); std::sort(squares.begin(), squares.end(), [](const Square& a, const Square& b) { return a.land > b.land; });
  Floats sum(size_t(g.cells)), weight(size_t(g.cells)); size_t done = 0; const double from = clock_(); const int threads = omp_get_max_threads();
#pragma omp parallel for schedule(dynamic, 1)
  for (size_t k = 0; k < squares.size(); k++) {
    omp_set_num_threads(1);  // one square, one thread
    const Square& q = squares[k]; const size_t n = size_t(SIDE) * SIDE; Floats h(n), hard(n), runoff(n), start(rough ? n : 0); std::vector<uint8_t> stay(n); std::vector<int64_t> at(n, -1);
    for (int64_t i = 0; i < int64_t(n); i++) {
      const Cell c{q.corner.face, q.corner.x + i % SIDE, q.corner.y + i / SIDE}; const int64_t j = g.index(wrap(g.n, c)); const V3 d = g.middle(j); h[size_t(i)] = ground[size_t(j)];
      const bool round = (c.x < 0 || c.x >= g.n) && (c.y < 0 || c.y >= g.n); if (!round) at[size_t(i)] = j;  // round a corner of the cube there is no land to go on to
      if (h[size_t(i)] <= 0) { if (rough) start[size_t(i)] = h[size_t(i)]; continue; }
      stay[size_t(i)] = round || keep[size_t(j)] > 0 || places.free(d) <= 0; runoff[size_t(i)] = float(std::max(.01, live::air(d.x, d.y, d.z).runoff));
      hard[size_t(i)] = float(std::clamp(.5 + .25 * noise(1, d * (R / 90'000)) + .15 * noise(2, d * (R / 22'000)), .1, .9));
      if (rough) {  // the rougher result, 9 3 3 1 of its four nearest cells
        const Cell o = g.cell(j); const Grid& r = rough->grid; const int64_t x = o.x / 2, y = o.y / 2, sx = o.x & 1 ? 1 : -1, sy = o.y & 1 ? 1 : -1; auto v = [&](int64_t a, int64_t b) { return double(before[size_t(r.index(wrap(r.n, {o.face, a, b})))]); };
        start[size_t(i)] = float(std::max(1.0, h[size_t(i)] + (9 * v(x, y) + 3 * (v(x + sx, y) + v(x, y + sy)) + v(x + sx, y + sy)) / 16));
      }
    }
    ValleyRules rules; if (rough) rules.years = 2e6, rules.steps = 16; else rules.steps = 50;
    const Valley v = valleys(g, q.corner, BITS, h, stay, hard, runoff, rules, start); const double guard = (SIDE - core) / 2 - RAMP / 2.;
#pragma omp critical
    {
      for (size_t i = 0; i < n; i++) if (!std::isfinite(v.ground[i])) { fprintf(stderr, "not a number on face %d at %lld, %lld. Nothing is written\n", q.corner.face, (long long)(q.corner.x + int64_t(i) % SIDE), (long long)(q.corner.y + int64_t(i) / SIDE)); exit(1); }
      for (int64_t i = 0; i < int64_t(n); i++) if (at[size_t(i)] >= 0 && h[size_t(i)] > 0) {
        const double x = double(i % SIDE), y = double(i / SIDE); auto in = [&](double a) { return smooth((std::min(a, SIDE - 1 - a) - guard) / RAMP); }; const float s = float(in(x) * in(y));
        if (s > 0) sum[size_t(at[size_t(i)])] += s * (v.ground[size_t(i)] - h[size_t(i)]), weight[size_t(at[size_t(i)])] += s;
      }
      if (++done % size_t(threads) == 0 || done == squares.size()) printf("  %zu of %zu squares, %.0f s\n", done, squares.size(), clock_() - from), fflush(stdout);
    }
  }
  omp_set_num_threads(threads);
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < g.cells; i++) if (weight[size_t(i)] > 0) sum[size_t(i)] /= weight[size_t(i)];
  auto change = w.field("change"); std::copy(sum.begin(), sum.end(), change.begin());
}

static void write(World& w, const Places& places, uint32_t land, const char* path) {
  using live::Relief; const Grid& g = w.grid; auto ground = w.field("ground"), keep = w.field("keep"), low = w.field("low"), change = w.field("change"); Floats value(size_t(g.cells));
  // The cubic reads up to two cells in each direction. At most four cell widths of arc
  // separate those coefficients from a protected point. Leave room beyond that for the
  // inverse spline's tail, or a steep bank outside a town can raise one of its streets.
  const double cell = R * (M_PI / 2) / double(g.n), guard = std::max(4000., 4 * cell);
  std::vector<double> part(size_t(6 * g.n) * 4);
#pragma omp parallel for schedule(dynamic, 4)
  for (int64_t row = 0; row < 6 * g.n; row++) for (int64_t i = row * g.n; i < (row + 1) * g.n; i++) {
    if (ground[size_t(i)] <= 0 || keep[size_t(i)] > 0) continue;
    const V3 d = g.middle(i); const double corner = std::sqrt(std::max(0.0, 2 - 2 * (std::fabs(d.x) + std::fabs(d.y) + std::fabs(d.z)) / std::sqrt(3.0))) * R;  // metres to the nearest corner of the cube: no square reaches round it
    double lowest = low[size_t(i)]; for (int k = 0; k < 8; k++) lowest = std::min(lowest, double(low[size_t(g.neighbour(i, k))]));
    value[size_t(i)] = float(std::max(change[size_t(i)] * places.free(d, guard + 4 * cell) * smooth(corner / WAY_OUT - .25), std::min(0.0, 2 - lowest)));  // new land never sinks below the sea
    double* p = &part[size_t(row) * 4]; const double a = g.area(i); p[0] += a, p[1] += a * ground[size_t(i)], p[2] += a * value[size_t(i)], p[3] += a * std::fabs(value[size_t(i)]);
  }
  for (size_t i = 0; i < value.size(); i++) if (!(std::fabs(value[i]) < 8000)) throw std::runtime_error("level " + std::to_string(g.level) + ": a change of " + std::to_string(value[i]) + " m at cell " + std::to_string(i) + ". Nothing is written");  // also catches what is not a number
  double t[4]{}; for (size_t k = 0; k < part.size(); k++) t[k % 4] += part[k];
  printf("level %d: %.1f million km2 of free land, mean height %.0f m, now %+.1f m, changed by %.0f m on average\n", g.level, t[0] / 1e12, t[1] / t[0], t[2] / t[0], t[3] / t[0]);
  // From values to coefficients: the inverse of (1 4 1) / 6 along x, then along y, on each face with a border from its neighbours
  Floats top(size_t(g.cells)); constexpr int B = 16; const int64_t wide = g.n + 2 * B;
#pragma omp parallel for schedule(dynamic, 1)
  for (int f = 0; f < 6; f++) {
    Floats a(size_t(wide * wide)), b(a.size()); double k[B]; for (int i = 0; i < B; i++) k[i] = std::sqrt(3.0) * std::pow(std::sqrt(3.0) - 2, i);
    for (int64_t y = 0; y < wide; y++) for (int64_t x = 0; x < wide; x++) a[size_t(y * wide + x)] = value[size_t(g.index(wrap(g.n, {f, x - B, y - B})))];
    auto pass = [&](const Floats& in, Floats& out, int64_t step) { for (int64_t y = 0; y < wide; y++) for (int64_t x = 0; x < wide; x++) { const int64_t c = y * wide + x, p = step == 1 ? x : y; double s = k[0] * in[size_t(c)]; for (int i = 1; i < B; i++) if (p >= i && p + i < wide) s += k[i] * (double(in[size_t(c - i * step)]) + in[size_t(c + i * step)]); out[size_t(c)] = float(s); } };
    pass(a, b, 1), pass(b, a, wide);
    for (int64_t y = 0; y < g.n; y++) for (int64_t x = 0; x < g.n; x++) { const int64_t i = g.index({f, x, y}); top[size_t(i)] = places.free(g.middle(i), guard) <= 0 ? 0 : a[size_t((y + B) * wide + x + B)]; }  // the curve swings on for some cells; under places it is exactly 0
  }
  // Inverting the spline can put a coefficient outside the range of the heights.
  // Round the unit up in binary fractions. All coarser coefficients are means of four.
  float largest = 0;
#pragma omp parallel for reduction(max : largest) schedule(static)
  for (int64_t i = 0; i < g.cells; i++) largest = std::max(largest, std::fabs(top[size_t(i)]));
  const float UNIT = std::max(.25f, std::ceil(largest * 64 / 32766) / 64);
  std::vector<uint32_t> index; std::vector<int16_t> data; Floats now = std::move(top); int levels = 0; uint32_t count = 0;
  for (int l = g.level; l >= 0; l--, levels++) {
    const Grid m(PELAGOS, l); const int side = Relief::tiles(l); std::vector<std::vector<int16_t>> tile(size_t(6) * size_t(side * side));
#pragma omp parallel for schedule(dynamic, 8)
    for (size_t k = 0; k < tile.size(); k++) {
      std::vector<int16_t> q(size_t(Relief::WIDE * Relief::WIDE)); bool any = false; const int tx = int(k) % side, ty = int(k) / side % side, f = int(k) / (side * side);
      for (int y = 0; y < Relief::WIDE; y++) for (int x = 0; x < Relief::WIDE; x++) { const int v = std::clamp(int(std::lround(now[size_t(m.index(wrap(m.n, {f, int64_t(tx) * Relief::SIDE + x - Relief::BORDER, int64_t(ty) * Relief::SIDE + y - Relief::BORDER})))] / UNIT)), -32768, 32767); q[size_t(y * Relief::WIDE + x)] = int16_t(v), any |= v != 0; }
      if (any) tile[k] = std::move(q);
    }
    for (auto& q : tile) { index.push_back(q.empty() ? 0 : ++count); data.insert(data.end(), q.begin(), q.end()); }
    if (l) { const Grid c(PELAGOS, l - 1); Floats r(size_t(c.cells));
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < c.cells; i++) { const Cell q = c.cell(i); const int64_t k = m.index({q.face, q.x * 2, q.y * 2}); r[size_t(i)] = (now[size_t(k)] + now[size_t(k + 1)] + now[size_t(k + m.n)] + now[size_t(k + m.n + 1)]) / 4; }
      now = std::move(r); }
  }
  Relief::Head head{Relief::MAGIC, Relief::VERSION, land, Relief::check(index.data(), index.size()), uint32_t(g.level), uint32_t(levels), count, uint32_t((sizeof(Relief::Head) + index.size() * 4 + 4095) / 4096 * 4096), UNIT, {}};
  std::vector<char> file(head.data + data.size() * 2); std::memcpy(file.data(), &head, sizeof head), std::memcpy(file.data() + sizeof head, index.data(), index.size() * 4), std::memcpy(file.data() + head.data, data.data(), data.size() * 2);
  FILE* f = fopen(path, "wb"); if (!f || fwrite(file.data(), 1, file.size(), f) != file.size() || fclose(f)) throw std::runtime_error("cannot write the relief file");
  Relief r; if (!r.open(file.data(), file.size(), land)) throw std::runtime_error("the relief file does not open");

  double worst = 0, edge = 0, kept = 0;  // read back: the middle of a cell gives its value, both faces agree on their edge, places stay
#pragma omp parallel for reduction(max : worst, edge, kept) schedule(static)
  for (int64_t i = 0; i < g.cells; i += 97) { const V3 d = g.middle(i); const double p[3] = {d.x, d.y, d.z}; const double v = r.add(p, 0); worst = std::max(worst, std::fabs(v - value[size_t(i)])); if (places.free(d) <= 0) kept = std::max(kept, std::fabs(v)); }
#pragma omp parallel for reduction(max : edge) schedule(static)
  for (int k = 0; k < 1'200'000; k++) { const V3 a = direction(k % 6, k / 6 % 2 ? 1 - 1e-9 : -1 + 1e-9, k * 1.6e-6 - .96), b = direction(k % 6, k / 6 % 2 ? 1 + 1e-9 : -1 - 1e-9, k * 1.6e-6 - .96); const double p[3] = {a.x, a.y, a.z}, q[3] = {b.x, b.y, b.z}; edge = std::max(edge, std::fabs(r.add(p, 0) - r.add(q, 0))); }
  printf("%s: %.0f MB, %u tiles. Read back: cells off by %.2f m at most, the two sides of a cube edge by %.3f m, ground of places %.2f m\n", path, double(file.size()) / 1e6, count, worst, edge, kept);
}

int main(int argc, char** argv) {
  if (argc < 6) return fprintf(stderr, "usage: valleys <places> <folder> <first level> <last level> <out>\n"), 2;
  const auto& chart = peri::plates::pelagos(); if (!chart.header) return fprintf(stderr, "PERI_CRUST is missing\n"), 1;
  Places places; { FILE* f = fopen(argv[1], "r"); std::array<double, 4> q; while (f && fscanf(f, "%lf %lf %lf %lf", &q[0], &q[1], &q[2], &q[3]) == 4) { const double k = 1 / std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]); places.at.push_back({q[0] * k, q[1] * k, q[2] * k, q[3]}); } if (f) fclose(f); }
  if (places.at.empty()) return fprintf(stderr, "no places\n"), 1;
  std::unique_ptr<World> rough;
  for (int l = atoi(argv[3]); l <= atoi(argv[4]); l++) {
    auto w = std::make_unique<World>(argv[2], PELAGOS, l); clock_(); look(*w); printf("level %d: land read, %.0f s\n", l, clock_()), fflush(stdout); run(*w, rough.get(), places); printf("level %d: valleys, %.0f s\n", l, clock_()), fflush(stdout); rough = std::move(w);
  }
  write(*rough, places, chart.header->check, argv[5]);
}
