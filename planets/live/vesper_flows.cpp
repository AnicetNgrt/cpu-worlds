// The lava flows of Vesper for the live game (PERI_VESPER_FLOWS): which flow lies on top at each place, how old it is and the way it ran.
// vesper_flows <new file> [cells across the map]     Reads the game's own ground of Vesper, and from its map where melt rises and how fresh the land is.
// Rules: rules/vesper.md, "In the live game". The ground stays as it is: what the flows pile up only leads the next flows around them.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <vector>
#include "core.h"
#include "terrain.hpp"
#include "vesper.hpp"
#include "old_sheets.hpp"
using namespace live;
namespace {
constexpr double OLDEST = 1.5e6, YEARS = 60000, PER_YEAR = 0.0030, BEFORE = 0.05, STRENGTH = 6000, WEIGHT = 2700 * 11.35;  // how far back; since when lava comes out where it does today; m, planet mean since then, and how much of that before; Pa, strength of a flow at rest; N/m3
constexpr double APART = 200e3, SMALLEST = 1e10, LARGEST = 3e13;                         // m between volcanoes; m3 of one eruption
constexpr float STEER = 900;                                                            // how much a slope leads the lava: 1 in 900 makes the way down e times easier
constexpr double GLOWS = 24.5;                                                        // years after which half of a flow of this size is dark, as in game/scene/render/flows.hpp
constexpr int BLOCKS = 16, SLICES = 110;
double seconds() { static auto start = std::chrono::steady_clock::now(); return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); }

struct Dice { uint64_t s; double operator()() { s = s * 6364136223846793005ull + 1442695040888963407ull; uint64_t x = s ^ s >> 32; x *= 0xd6e8feb86659fd93ull; return double((x ^ x >> 32) >> 11) * 0x1p-53; } };

struct Map {  // the planet as an octahedron folded open into n x n cells, as in PERI_VESPER
  int n; explicit Map(int n) : n(n) {}
  size_t index(int i, int j) const { if (i < 0 || i >= n) i = i < 0 ? -1 - i : 2 * n - 1 - i, j = n - 1 - j; if (j < 0 || j >= n) j = j < 0 ? -1 - j : 2 * n - 1 - j, i = n - 1 - i; return size_t(j) * n + i; }
  size_t next(size_t c, int k) const { static const int X[] = {1, 1, 0, -1, -1, -1, 0, 1}, Y[] = {0, 1, 1, 1, 0, -1, -1, -1}; return index(int(c % n) + X[k], int(c / n) + Y[k]); }
  cw::V3 middle(size_t c) const { return point((2 * double(c % n) + 1) / n - 1, (2 * double(c / n) + 1) / n - 1); }
  static cw::V3 point(double u, double v) { double y = 1 - std::abs(u) - std::abs(v), x = u, z = v; if (y < 0) x = std::copysign(1 - std::abs(v), u), z = std::copysign(1 - std::abs(u), v); const double r = std::sqrt(x * x + y * y + z * z); return {x / r, y / r, z / r}; }
  size_t at(cw::V3 d) const { const double s = 1 / (std::abs(d.x) + std::abs(d.y) + std::abs(d.z)), f = std::max(0.0, -d.y); return index(std::clamp(int((1 + (d.x + std::copysign(f, d.x)) * s) * n / 2), 0, n - 1), std::clamp(int((1 + (d.z + std::copysign(f, d.z)) * s) * n / 2), 0, n - 1)); }
};
struct Old {  // the game's map of the wide land
  Map m{2048}; std::vector<uint32_t> words;
  explicit Old(const char* path) { std::ifstream f(path, std::ios::binary | std::ios::ate); if (!f) throw std::runtime_error("PERI_VESPER is not set"); words.resize(size_t(f.tellg()) / 4); f.seekg(0); f.read(reinterpret_cast<char*>(words.data()), std::streamsize(words.size() * 4)); m = Map(int(words[4])); }
  double height(size_t c) const { return (int(words[32 + (c / m.n + 1) * (m.n + 2) + c % m.n + 1] & 65535) - 32768) * 0.25; }  // m
  double paint(size_t c, int which) const { const size_t w = size_t(m.n) + 2; return (words[32 + w * w * (1 + which / 4) + (c / m.n + 1) * w + c % m.n + 1] >> 8 * (which % 4) & 255) / 255.0; }  // 0 to 3: thickness, broken banks, buried, recent; 4 to 7: melt below, vents, overflow, rubble
};
struct Volcano { cw::V3 at, along; double melt, size, full, reach; };  // melt: m3 a year; size: m3 of one eruption; reach: m of its rift to either side
struct Cell { float born = -1, laid = 0; uint32_t flow = 0; uint8_t way = 0; };
}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return fprintf(stderr, "usage: vesper_flows <new file> [cells across]\n"), 2;
  const Map m(argc > 2 ? atoi(argv[2]) : 8192); const size_t cells = size_t(m.n) * m.n; const Old old(getenv("PERI_VESPER")); seconds();
  std::vector<float> ground(cells); std::vector<Cell> top(cells); std::vector<uint8_t> tone(cells);
#pragma omp parallel for schedule(dynamic, 4096)
  for (size_t c = 0; c < cells; c++) { static thread_local auto frame = std::make_unique<peri::geo::Frame>(); const cw::V3 d = m.middle(c) * (RADIUS_M * 1e-6 * 1.001); frame->init(BODY, d.x, d.y, d.z); ground[c] = float(frame->scalarHeight * 1e6); tone[c] = uint8_t(std::clamp((peri::geo::igneous::flows::older(*frame) + 1.3f) * (255 / 2.6f) + 0.5f, 0.f, 255.f)); }
  { std::vector<float> to(cells);  // what is narrower than a cell does not lead a flow
    for (int pass = 0; pass < 3; pass++) {
#pragma omp parallel for
      for (size_t c = 0; c < cells; c++) { float s = 4 * ground[c]; for (int k = 0; k < 8; k++) s += ground[m.next(c, k)] * (k % 2 ? 1 : 2); to[c] = s / 16; }
      ground.swap(to); } }
  printf("ground: %.0f to %.0f m, %.0f s\n", *std::min_element(ground.begin(), ground.end()), *std::max_element(ground.begin(), ground.end()), seconds()); fflush(stdout);

  // The crust of Vesper is torn: long troughs with raised shoulders. Where melt rises too, they are the ways out for most of the lava, and between them the land is quiet for thousands of years.
  const Map& w = old.m; const size_t wide = size_t(w.n) * w.n; std::vector<double> want(wide);
  auto blur = [&](std::vector<float> f, int passes) { std::vector<float> to(wide); for (int pass = 0; pass < passes; pass++) {
#pragma omp parallel for
      for (size_t c = 0; c < wide; c++) { float s = 0; for (int k = 0; k < 8; k += 2) s += f[w.next(c, k)]; to[c] = 0.5f * f[c] + 0.125f * s; }
      f.swap(to); } return f; };
  std::vector<float> trough(wide), melt(wide); for (size_t c = 0; c < wide; c++) trough[c] = float(old.height(c)), melt[c] = float(old.paint(c, 5));
  { const auto near = blur(trough, 6), far = blur(trough, 160); melt = blur(melt, 80); for (size_t c = 0; c < wide; c++) trough[c] = std::clamp((far[c] - near[c]) / 400 - 0.4f, 0.f, 1.5f); }
  { std::vector<float> q(melt); std::sort(q.begin(), q.end()); const float middle = q[wide / 2], high = q[wide * 98 / 100]; double all = 0, torn = 0;
    for (size_t c = 0; c < wide; c++) { want[c] = std::exp2(7 * std::min((melt[c] - middle) / (high - middle), 1.2f)); all += want[c]; torn += want[c] * trough[c]; }
    for (size_t c = 0; c < wide; c++) want[c] *= 0.12 + 0.88 * trough[c] * all / torn; }
  std::vector<Volcano> volcanoes; { Dice dice{0x5eed}; std::vector<double> sum(wide); double all = 0; for (size_t c = 0; c < wide; c++) sum[c] = all += std::sqrt(want[c]);
    std::vector<std::vector<int>> near(size_t(64) * 64 * 64); auto box = [&](cw::V3 p, int k) { const double v = k == 0 ? p.x : k == 1 ? p.y : p.z; return std::clamp(int((v + 1) * 32), 0, 63); };
    for (int tries = 0; tries < 400000; tries++) {
      const size_t c = size_t(std::lower_bound(sum.begin(), sum.end(), dice() * all) - sum.begin()); const double a = dice(), b = dice(), pick = dice();
      const cw::V3 p = Map::point(2 * (double(c % w.n) + a) / w.n - 1, 2 * (double(c / w.n) + b) / w.n - 1); bool free = true; const double room = APART * std::clamp(std::pow(want[c], -0.25), 0.8, 3.0) / RADIUS_M;
      for (int z = -1; z < 2 && free; z++) for (int y = -1; y < 2 && free; y++) for (int x = -1; x < 2 && free; x++) { const int i = box(p, 0) + x, j = box(p, 1) + y, k = box(p, 2) + z; if (std::min({i, j, k}) < 0 || std::max({i, j, k}) > 63) continue; for (int q : near[(size_t(k) * 64 + j) * 64 + i]) if (cw::length(volcanoes[q].at - p) < room) { free = false; break; } }
      if (!free) continue;
      near[(size_t(box(p, 2)) * 64 + box(p, 1)) * 64 + box(p, 0)].push_back(int(volcanoes.size()));
      double xx = 0, yy = 0, xy = 0; const cw::V3 e = cw::unit(cw::cross(p, std::abs(p.y) < 0.7 ? cw::V3{0, 1, 0} : cw::V3{1, 0, 0})), f = cw::cross(p, e);  // along the belt: square to where the melt changes most
      for (int j = -4; j < 5; j++) for (int i = -4; i < 5; i++) { auto r = [&](double x, double y) { return double(trough[w.at(cw::unit(p + e * (x * 0.004) + f * (y * 0.004)))]); }; const double gx = r(i + 1, j) - r(i - 1, j), gy = r(i, j + 1) - r(i, j - 1); xx += gx * gx, yy += gy * gy, xy += gx * gy; }
      const double turn = 0.5 * std::atan2(2 * xy, xx - yy) + M_PI / 2 + 0.35 * (dice() - 0.5), belt = std::hypot(xx - yy, 2 * xy) / (xx + yy + 1e-9), share = want[c] * room * room * std::pow(1.02 - pick, -0.9);
      volcanoes.push_back({p, e * std::cos(turn) + f * std::sin(turn), share, 0, dice(), 15e3 + 700e3 * belt * belt * dice()});
    }
    double sumMelt = 0; for (auto& v : volcanoes) sumMelt += v.melt;
    for (auto& v : volcanoes) { v.melt *= PER_YEAR * 4 * M_PI * RADIUS_M * RADIUS_M / sumMelt; v.size = std::clamp(4e11 * std::pow(v.melt / 4e8, 0.25) * std::pow(12.0, dice() + dice() + dice() - 1.2), SMALLEST, LARGEST); v.full = v.full * v.size; } }
  printf("%zu volcanoes, %.0f s\n", volcanoes.size(), seconds()); fflush(stdout);

  // Blocks of one colour lie so far apart that their flows cannot meet, so the result does not depend on the number of threads.
  const int side = m.n / BLOCKS, farthest = side * 7 / 16; std::vector<std::vector<int>> in(BLOCKS * BLOCKS), rounds(20);
  for (size_t k = 0; k < volcanoes.size(); k++) { const size_t c = m.at(volcanoes[k].at); in[c / m.n / side * BLOCKS + c % m.n / side].push_back(int(k)); }
  for (int j = 0; j < BLOCKS; j++) for (int i = 0; i < BLOCKS; i++) { const int L = BLOCKS - 1, edge = j == 0 ? 0 : j == L ? 1 : i == 0 ? 2 : i == L ? 3 : -1, t = edge < 2 ? i : j;
    rounds[size_t(edge < 0 ? j % 2 * 2 + i % 2 : 4 + edge * 4 + std::min(t, L - t) % 2 * 2 + (t > L / 2))].push_back(j * BLOCKS + i); }

  // Lava takes the ground that is easiest to reach: down the slope, seldom across, hardly ever up. So steep land gets long tongues, level land wide sheets.
  struct Front { float cost; uint32_t cell, from; bool operator<(const Front& o) const { return cost > o.cost || (cost == o.cost && cell > o.cell); } };
  auto erupt = [&](const Volcano& v, uint32_t number, float when, std::vector<Front>& heap) {
    Dice dice{number * 0x9e3779b97f4a7c15ull}; double left = v.size; const double open = 6e3 + 0.7 * v.reach * dice(), mid = (v.reach - 0.5 * open) * (dice() * 2 - 1); const size_t home = m.at(v.at);
    heap.clear(); const int mouths = 1 + int(open / 25e3); for (int k = 0; k < mouths; k++) { const uint32_t c = uint32_t(m.at(cw::unit(v.at + v.along * ((mid + open * (dice() + dice() - 1)) / RADIUS_M)))); heap.push_back({float(dice() * 1e4), c, c}); }
    std::make_heap(heap.begin(), heap.end()); const float seed = float(number % 1048573);
    auto rough = [&](size_t c, int wide) { uint64_t h = (uint64_t(c % m.n / wide) << 32 | (c / m.n / wide)) * 0x9e3779b97f4a7c15ull ^ uint64_t(seed) * 0xd6e8feb86659fd93ull; h = (h ^ h >> 29) * 0xbf58476d1ce4e5b9ull; return float(h >> 40) * 0x1p-24f; };
    while (!heap.empty() && left > 0) {
      std::pop_heap(heap.begin(), heap.end()); const Front f = heap.back(); heap.pop_back(); Cell& c = top[f.cell]; if (c.flow == number) continue;
      const cw::V3 here = m.middle(f.cell); const float height = ground[f.cell] + c.laid; float fall = 0; uint8_t way = 0;
      c.flow = number; c.born = when;
      for (int k = 0; k < 8; k++) { const size_t j = m.next(f.cell, k); if (j == f.from) way = uint8_t(k); if (top[j].flow == number) continue;
        const float gap = float(cw::length(m.middle(j) - here) * RADIUS_M), slope = (height - ground[j] - top[j].laid) / gap; fall = std::max(fall, slope);
        heap.push_back({f.cost + gap * std::exp(std::clamp(-slope * STEER, -3.5f, 5.f)) * (0.15f + 0.6f * rough(j, 1) + 1.1f * rough(j, 3) + 2.2f * rough(j, 9) * rough(j, 9)), uint32_t(j), f.cell}); std::push_heap(heap.begin(), heap.end()); }
      const double area = 4 * M_PI * RADIUS_M * RADIUS_M / double(cells), thick = std::min(std::clamp(STRENGTH / (WEIGHT * std::max(double(fall), 1e-4)), 3.0, 14.0), left / area);
      c.laid += float(thick); left -= thick * area; c.way = f.from == f.cell ? 255 : way;  // where it came from
      if (std::abs(int(f.cell % m.n) - int(home % m.n)) > farthest && std::abs(int(f.cell / m.n) - int(home / m.n)) > farthest) break;
    }
  };
  // The mantle turns over in some 100,000 years, so older lava came out elsewhere: spread over all volcanoes. Only a part of it is worked out, since the rest lies buried.
  std::vector<double> even(volcanoes.size()); { double some = 0, all = 0; for (size_t k = 0; k < even.size(); k++) even[k] = std::pow(volcanoes[k].melt, 0.12), some += even[k], all += volcanoes[k].melt; for (double& e : even) e *= BEFORE * all / some; }
  uint32_t eruptions = 0; std::vector<uint32_t> first(volcanoes.size()); std::vector<double> done(volcanoes.size());
  for (int s = 0; s < SLICES; s++) {  // each slice of time is a seventh shorter than the one before, down to the last year
    auto start = [&](int k) { return k == SLICES ? 0.0 : OLDEST * std::pow(0.875, k); }; const double from = start(s), span = from - start(s + 1);
    for (size_t k = 0; k < volcanoes.size(); k++) { auto& v = volcanoes[k]; v.full += (from > YEARS ? even[k] : v.melt) * span; done[k] = std::floor(v.full / v.size); v.full -= done[k] * v.size; first[k] = eruptions; eruptions += uint32_t(done[k]); }
    for (size_t r = 0; r < rounds.size(); r++) {
#pragma omp parallel for schedule(dynamic)
      for (size_t b = 0; b < rounds[r].size(); b++) { static thread_local std::vector<Front> heap; const auto& mine = in[size_t(rounds[r][b])]; double most = 0; for (int k : mine) most = std::max(most, done[size_t(k)]);
        for (int e = 0; e < int(most); e++) for (int k : mine) if (e < int(done[size_t(k)])) erupt(volcanoes[size_t(k)], first[size_t(k)] + uint32_t(e) + 1, float(from - span * (double(r) + e / most) / double(rounds.size())), heap); }
    }
    if (s % 15 == 14) printf("%.0f years ago: %u eruptions, %.0f s\n", start(s + 1), eruptions, seconds()), fflush(stdout);
  }

  // A cell is one word: age (years = 2^(x / 12)), the way it ran (a full turn is 256, from the axis of the cell), a number of its own, the tone of the older sheets there (-1.3 to 1.3).
  // Then the same for cells 2, 4, 8 ... times wider: mean age, share of land that still glows, nothing, mean tone.
  std::vector<uint8_t> age(cells), glow(cells); std::vector<uint32_t> file(32 + cells); size_t bare = 0; std::array<size_t, 11> spread{};
#pragma omp parallel for reduction(+ : bare)
  for (size_t c = 0; c < cells; c++) {
    const Cell& t = top[c]; bare += t.born < 0; const double years = t.born < 0 ? OLDEST : std::max(double(t.born), 1.0); age[c] = uint8_t(std::clamp(std::lround(12 * std::log2(years)), 0l, 255l)); glow[c] = uint8_t(255 * std::exp2(-years * years / (GLOWS * GLOWS)));
    const cw::V3 p = m.middle(c), e = cw::unit(cw::cross(p, std::abs(p.y) < 0.7 ? cw::V3{0, 1, 0} : cw::V3{1, 0, 0})), f = cw::cross(p, e); cw::V3 run{0, 0, 0};
    // The way of the lobe: where its own lava went on, and the ways of its neighbours of the same flow, so that a flow bends and does not turn in steps of the map.
    auto add = [&](size_t j, double weight) { const cw::V3 a = m.middle(j); if (top[j].way < 8) run = run + cw::unit(a - m.middle(m.next(j, top[j].way))) * weight; };
    add(c, 2); for (int k = 0; k < 8; k++) if (const size_t j = m.next(c, k); top[j].flow == t.flow) add(j, 1);
    const double turn = std::atan2(cw::dot(run, f), cw::dot(run, e)) / (2 * M_PI); uint32_t id = t.flow * 0x9e3779b1u; id ^= id >> 15;
    file[32 + c] = age[c] | uint32_t(std::lround(turn * 256) & 255) << 8 | (id & 255) << 16 | uint32_t(tone[c]) << 24;
  }
  for (uint8_t a : age) spread[a / 24]++;
  printf("share of the land by age, each step 4 times older:"); for (size_t s : spread) printf(" %.3f", double(s) / double(cells)); printf("; never covered %.4f\n", double(bare) / double(cells));
  for (int n = m.n / 2; n >= 64; n /= 2) {
    std::vector<uint32_t> next(size_t(n) * n);
    for (auto [f, shift] : {std::pair{&age, 0}, {&glow, 8}, {&tone, 24}}) { std::vector<uint8_t> half(next.size());
      for (size_t c = 0; c < half.size(); c++) { const size_t k = c / n * 4 * n + c % n * 2; half[c] = uint8_t(((*f)[k] + (*f)[k + 1] + (*f)[k + 2 * n] + (*f)[k + 2 * n + 1] + 2) / 4); next[c] |= uint32_t(half[c]) << shift; }
      f->swap(half); }
    file.insert(file.end(), next.begin(), next.end());
  }
  uint32_t sum = 0x811c9dc5; for (size_t k = 32; k < file.size(); k++) sum = (sum ^ file[k]) * 0x01000193;
  const uint32_t head[] = {0x574f4c46, 2, uint32_t(m.n), uint32_t(file.size()), sum}; std::copy(std::begin(head), std::end(head), file.begin());
  std::ofstream out(argv[1], std::ios::binary); if (!out.write(reinterpret_cast<const char*>(file.data()), std::streamsize(file.size() * 4))) return perror(argv[1]), 1;
  printf("%u eruptions, %.1f MB, %.0f s\n", eruptions, double(file.size()) * 4e-6, seconds());
}
