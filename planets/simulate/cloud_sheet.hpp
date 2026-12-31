// One kind of low cloud boiled down to what the planet seen from far needs: a small file, made by cloud_sheet.cpp beside the simulated tile, read by weather_clouds.hpp.
#pragma once
#include <functional>
#include <numeric>
#include "cloud_tile.hpp"
namespace cw {
// The shapes for drawing from far: the tile as ranks, and what a rank means under a cover.
// Rank of a column: the share of the tile that has better air, so it holds cloud where its rank is below the cover. deep: thickness of such a column for that of the weather; bright: the same for the light byte.
// The same for columns 2, 4 ... 64 times as wide, each with its own ranks and meanings: a mean of ranks would lose small clouds.
constexpr int SIDE = 512, STEPS = 64, WIDER = 7;
struct Shape { std::vector<uint8_t> rank; std::vector<float> deep, bright; };
struct Mean { std::vector<double> thick, seen, light; double all = 0, bright = 0; };  // of the whole tile at one cover, clear sky counted in. thick: of each layer, together they let through what the tile does; seen, light: as in Column (weather_clouds.hpp); all: the plain mean; bright: thickness of an even sheet that sends back as much
struct Sheet {
  double width = 0, step = 0, floor = 0, drift = 0; std::vector<Mean> means; std::vector<Shape> shapes;  // m; m of a layer; m, where most clouds have their floor; radians, the way its wind blows
  // Reads or writes everything in the same order.
  void each(std::function<void(void*, size_t)> f) {
    uint64_t layers = means.empty() ? 0 : means[0].thick.size(); f(&width, 8); f(&step, 8); f(&floor, 8); f(&drift, 8); f(&layers, 8); means.resize(std::size(COVERS)); shapes.resize(WIDER);
    for (Mean& m : means) { for (auto* v : {&m.thick, &m.seen, &m.light}) v->resize(layers), f(v->data(), 8 * layers); f(&m.all, 8); f(&m.bright, 8); }
    for (int w = 0; w < WIDER; w++) { Shape& s = shapes[size_t(w)]; s.rank.resize(size_t(SIDE >> w) * size_t(SIDE >> w)); f(s.rank.data(), s.rank.size()); for (auto* v : {&s.deep, &s.bright}) v->resize(size_t(STEPS * STEPS)), f(v->data(), 4 * v->size()); }
  }
  static Sheet read(const std::string& path) { Sheet s; FILE* f = fopen(path.c_str(), "rb"); if (!f) throw std::runtime_error("cannot read " + path); s.each([&](void* p, size_t n) { if (n && fread(p, 1, n, f) != n) throw std::runtime_error("short file " + path); }); fclose(f); return s; }
  void write(const std::string& path) { FILE* f = fopen(path.c_str(), "wb"); if (!f) throw std::runtime_error("cannot write " + path); each([&](void* p, size_t n) { if (n && fwrite(p, 1, n, f) != n) throw std::runtime_error("cannot write " + path); }); if (fclose(f)) throw std::runtime_error("cannot write " + path); }
};
inline std::vector<Shape> shapes(const Source& a, const Tables& t) {
  const int64_t n = a.n; std::vector<Shape> out(WIDER); std::vector<std::vector<uint8_t>> own(WIDER);  // own: the rank of each simulated column's wide column, in STEPS steps
  for (int w = 0; w < WIDER; w++) {
    const int64_t side = SIDE >> w; std::vector<float> air(size_t(side * side)); const int64_t part = std::max<int64_t>(n / side, 1), sub = std::max<int64_t>(side / n, 1);  // a wide column is the mean of part x part simulated ones, or a smooth curve between them
#pragma omp parallel for
    for (int64_t q = 0; q < side * side; q++) {
      const int64_t x = q % side, y = q / side; double sum = 0;
      if (sub > 1) { const double X = (double(x) + 0.5) / double(sub) - 0.5, Y = (double(y) + 0.5) / double(sub) - 0.5; const int64_t i = int64_t(std::floor(X)), j = int64_t(std::floor(Y)); const double u = X - double(i), v = Y - double(j); for (int e = 0; e < 4; e++) sum += (e & 1 ? u : 1 - u) * (e & 2 ? v : 1 - v) * t.top[a.at(i + (e & 1), j + (e >> 1), 0)]; }
      else for (int64_t e = 0; e < part * part; e++) sum += t.top[a.at(x * part + e % part, y * part + e / part, 0)] / double(part * part);
      air[size_t(q)] = float(sum);
    }
    std::vector<float> sorted = air; std::sort(sorted.begin(), sorted.end(), std::greater<float>()); auto rank = [&](float e) { return double(std::lower_bound(sorted.begin(), sorted.end(), e, std::greater<float>()) - sorted.begin()) / double(sorted.size()); };
    out[size_t(w)] = {std::vector<uint8_t>(air.size()), std::vector<float>(size_t(STEPS * STEPS)), std::vector<float>(size_t(STEPS * STEPS))}; own[size_t(w)].resize(size_t(n * n));
#pragma omp parallel for
    for (size_t q = 0; q < air.size(); q++) out[size_t(w)].rank[q] = uint8_t(256 * rank(air[q]));
    for (int64_t q = 0; q < n * n; q++) own[size_t(w)][size_t(q)] = uint8_t(rank(sub > 1 ? t.top[size_t(q)] : air[size_t(q / n / part * side + q % n / part)]) * STEPS * 0.999999);
  }
#pragma omp parallel for schedule(dynamic)
  for (int c = 0; c < STEPS; c++) {
    const float lift = float(t.lift(std::min((c + 0.5) / STEPS, 0.97))); std::vector<double> pass(size_t(WIDER * STEPS)), back(pass.size()), many(pass.size()); double through = 0, sent = 0;
    for (size_t q = 0; q < size_t(n * n); q++) {
      double deep = 0; for (int64_t k = 0; k < a.m; k++) deep += std::max(opaque(a, t.tile.thick[size_t(k * n * n) + q] + lift, (double(k) + 0.5) * a.step), 0.f) * a.step;
      const double p = std::exp(-deep), b = deep / (deep + 8); through += p; sent += b; for (int w = 0; w < WIDER; w++) { const size_t o = size_t(w * STEPS + own[size_t(w)][q]); pass[o] += p; back[o] += b; many[o]++; }
    }
    through = std::min(through / double(n * n), 1 - 1e-6); sent = std::max(sent / double(n * n), 1e-7);
    for (int w = 0; w < WIDER; w++) for (int r = 0; r < STEPS; r++) {
      const size_t o = size_t(w * STEPS + r), at = size_t(c * STEPS + r); const double p = std::min(many[o] > 0 ? pass[o] / many[o] : 1, 1 - 1e-6), b = std::max(many[o] > 0 ? back[o] / many[o] : 0, 1e-7);
      out[size_t(w)].deep[at] = float(std::log(p) / std::log(through)); out[size_t(w)].bright[at] = float(std::sqrt(b / (1 - p) * (1 - through) / sent));
    }
  }
  return out;
}
// The same for sheets of ice, which seldom break up: falling ice is drawn out along the wind, x in this tile. Patches of the simulated cells, 480 m to 31 km wide; twice as wide lasts 2^(2/3) times as long and differs nearly twice as much: fine fibres are faint. The tile holds the logarithm of the thickness itself, 0 to 255 for 3 usual deviations below to 3 above, so that four pieces can be added. The widest lasts half an hour in a wind that changes by 10 m/s on the way down. Calm and rough places alternate, 30 km wide.
inline std::vector<Shape> ice(const std::vector<Shape>& cells, double wide_tile) {
  constexpr int64_t n = SIDE; std::vector<float> sum(size_t(n * n)), low(sum.size()), wider, rough; for (size_t q = 0; q < low.size(); q++) low[q] = -float(cells[0].rank[q]);
  auto mean = [&](std::vector<float> v, int64_t wide) { for (int pass = 0; pass < 4; pass++) { const std::vector<float> from = v; for (int64_t q = 0; q < n * n; q++) { float t = 0; for (int64_t d = 0; d < wide; d++) { const int64_t e = d - (pass / 2 ? (wide - 1) / 2 : wide / 2); t += from[size_t(pass % 2 ? ((q / n + e) & (n - 1)) * n + q % n : q / n * n + ((q % n + e) & (n - 1)))]; } v[size_t(q)] = t / float(wide); } } return v; };
  rough = mean(low, 128); { double square = 0, all = 0; for (float e : rough) all += e; for (float& e : rough) e -= float(all / double(n * n)), square += double(e) * e; for (float& e : rough) e = std::exp(0.4f * e / float(std::sqrt(square / double(n * n)))); }
  for (int64_t wide = 2; wide <= 128; wide *= 2) {
    wider = mean(low, wide); std::vector<float> band(low.size()); double square = 0; const double size = double(wide) / 128, lasts = std::cbrt(size * size) * 16000 / (wide_tile / double(n)); const float keep = float(std::exp(-1 / lasts));  // lasts: columns that the wind draws it out
    for (int64_t y = 0; y < n; y++) { float t = 0; for (int64_t x = 0; x < 3 * n; x++) { const size_t q = size_t(y * n + (x & (n - 1))); t = keep * t + (1 - keep) * (low[q] - wider[q]); band[q] = t; } }
    for (float e : band) square += double(e) * e;
    const float much = float(std::pow(size, 0.85) / std::sqrt(square / double(n * n))); for (size_t q = 0; q < sum.size(); q++) sum[q] += much * band[q] * rough[q];
    low = wider;
  }
  // The simulated cells have a few very thick spots, one in each piece of the tile would stand out as a grid. So the order of thickness is theirs, its spread that of a bell curve.
  { std::vector<uint32_t> order(sum.size()); std::iota(order.begin(), order.end(), 0u); std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return sum[a] < sum[b] || (sum[a] == sum[b] && a < b); });
    for (size_t q = 0; q < order.size(); q++) { const double p = (double(q) + 0.5) / double(order.size()), t = std::sqrt(-2 * std::log(std::min(p, 1 - p))), far = t - (2.30753 + 0.27061 * t) / (1 + 0.99229 * t + 0.04481 * t * t); sum[order[q]] = float(p < 0.5 ? -far : far); } }
  std::vector<Shape> out(WIDER); std::vector<float> air = sum;
  for (int w = 0; w < WIDER; w++) {
    const int64_t side = SIDE >> w; if (w) { std::vector<float> half(size_t(side * side)); for (int64_t q = 0; q < side * side; q++) { const int64_t x = q % side * 2, y = q / side * 2; half[size_t(q)] = (air[size_t(y * 2 * side + x)] + air[size_t(y * 2 * side + x + 1)] + air[size_t((y + 1) * 2 * side + x)] + air[size_t((y + 1) * 2 * side + x + 1)]) / 4; } air = half; }
    double all = 0; for (float e : sum) all += double(e) * e; const double usual = std::sqrt(all / double(sum.size()));
    out[size_t(w)] = {std::vector<uint8_t>(air.size()), std::vector<float>(size_t(STEPS * STEPS)), std::vector<float>(size_t(STEPS * STEPS))};
    for (size_t q = 0; q < air.size(); q++) out[size_t(w)].rank[q] = uint8_t(std::lround(std::clamp(127.5 - 42.5 * air[q] / usual, 0.0, 255.0)));
    auto bright = [](double t) { return t / (t + 8) / (1 - std::exp(-t)); };
    for (int c = 0; c < STEPS; c++) for (int r = 0; r < STEPS; r++) { const double deep = std::exp(0.11 * (1.5 - 0.5 * (c + 0.5) / STEPS) * (3 - 6 * (r + 0.5) / STEPS) - 0.01); out[size_t(w)].deep[size_t(c * STEPS + r)] = float(deep); out[size_t(w)].bright[size_t(c * STEPS + r)] = float(std::sqrt(bright(4 * deep) / bright(4))); }  // thin sheets differ more. 4: a usual thickness of ice
  }
  return out;
}
}  // namespace cw
