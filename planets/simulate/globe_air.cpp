// Finished air (state/ready_air.hpp) of a whole planet at one moment, from the weather and the simulated tiles (weather_clouds.hpp).
// globe_air <sheets of heaps, torn sheets, narrow closed cells, rings and five ages of the deck> <world> <weather.u8> <steps of thickness> <level> <out>: writes <out>-shapes.bin, the shapes of the clouds (contracts/ready-tiles.md), and <out>-<face>.air, the weather alone, each with its rings from 15 km cells down to `level`, every ring the true mean of the next.
#include "weather_clouds.hpp"
using namespace cw;
constexpr float MOST = 0.03f; static_assert(LAYERS == ReadyAir::B);  // light lost per metre in the thickest cell
int main(int argc, char** argv) {
  if (argc != WeatherClouds::LOW + 6) return fprintf(stderr, "globe_air <heaps> <torn> <closed> <rings> <deck> <deck> <deck> <deck> <deck> <world> <weather.u8> <steps of thickness> <level> <out>\n"), 2;
  const double el = 40 * M_PI / 180; const WeatherClouds sky(argv + 1); char** rest = argv + WeatherClouds::LOW; const int level = atoi(rest[4]); const double R = sky.R;
  if (FILE* f = fopen((std::string(rest[5]) + "-shapes.bin").c_str(), "wb"); f) {
    std::vector<std::vector<Shape>> s; for (const Sheet& k : sky.kinds) s.push_back(k.shapes); { auto sheets = ice(s[3], sky.kinds[3].width); s.push_back(std::move(sheets)); }
    const uint32_t head[8] = {0x31485343, WeatherClouds::LOW, WIDER, SIDE, STEPS, PIECES, N, uint32_t(std::lround(sky.kinds[0].width))}; fwrite(head, 4, 8, f); for (int k = 0; k < WeatherClouds::LOW; k++) { const float lost = float(1 / WeatherClouds::BAND); fwrite(&lost, 4, 1, f); }  // 0x31485343: CSH1
    for (int w = 0; w < WIDER; w++) { for (auto& k : s) fwrite(k[size_t(w)].rank.data(), 1, k[size_t(w)].rank.size(), f); for (auto& k : s) fwrite(k[size_t(w)].deep.data(), 4, k[size_t(w)].deep.size(), f); for (auto& k : s) fwrite(k[size_t(w)].bright.data(), 4, k[size_t(w)].bright.size(), f); }
    auto edged = [&](int64_t n, const auto& v) { for (int i = 0; i < 6; i++) for (int64_t y = -1; y <= n; y++) for (int64_t x = -1; x <= n; x++) { const Cell c = wrap(n, {i, x, y}); fwrite(&v[size_t((c.face * n + c.y) * n + c.x)], sizeof v[0], 1, f); } };
    std::vector<uint8_t> cover(size_t(6 * N * N));
#pragma omp parallel for schedule(dynamic, 4096)
    for (int64_t o = 0; o < 6 * N * N; o++) cover[size_t(o)] = uint8_t(std::lround(255 * sky.deck(0, cell_direction(N, {int(o / (N * N)), o % N, o / N % N})).cover));
    edged(PIECES, sky.seeds); edged(PIECES, sky.ice_seeds); edged(N, cover);
    if (fclose(f)) throw std::runtime_error("cannot write the shapes");
  }
  const int64_t n = 256ll << level; std::vector<std::vector<std::vector<ReadyCell>>> made(size_t(level - 1)); for (auto& m : made) m.resize(6);
  for (int f = 0; f < 6; f++) {
    Field g{n, LAYERS, M_PI / 2 * R / double(n), STEP}; g.room(); std::vector<float> glow(g.thick.size()), back(size_t(n * n)); constexpr int S = 2;
#pragma omp parallel for schedule(dynamic, 8)
    for (int64_t y = 0; y < n; y++) for (int64_t x = 0; x < n; x++) {  // the mean of 4 points. A column lets through as much light as they do on average, and sends back as much
      Column sum; double pass = 0, all = 0, weights = 0;
      for (int s = 0; s < S * S; s++) {
        const double u = (s % S + 0.5) / S - 0.5, v = (s / S + 0.5) / S - 0.5, w = 1; const Column c = sky.column(direction(f, 2 * (double(x) + 0.5 + u) / double(n) - 1, 2 * (double(y) + 0.5 + v) / double(n) - 1)); double t = 0;
        for (int k = 0; k < LAYERS; k++) sum.thick[k] += w * c.thick[k], sum.seen[k] += w * c.seen[k], sum.light[k] += w * c.light[k], t += c.thick[k];
        pass += w * std::exp(-t); all += w * t; sum.back += w * c.back; weights += w;
      }
      const double less = all > 1e-6 ? -std::log(std::max(pass / weights, 1e-30)) / (all / weights) : 1; back[size_t(y * n + x)] = float(sum.back / weights);
      for (int k = 0; k < LAYERS; k++) { const size_t o = g.at(x, y, k); g.thick[o] = float(sum.thick[k] / weights * less / STEP); glow[o] = float(sum.seen[k] > 1e-9 ? sum.light[k] / sum.seen[k] : 1); }
    }
    // Light as under a sun straight above. So it says only how much a cloud sends back, at any time of day; the way of the real sun and the relief of the tops belong to the drawing.
#pragma omp parallel for schedule(dynamic, 8)
    for (int64_t q = 0; q < n * n; q++) {
      double under = 0, over = 0; for (int k = 0; k < LAYERS; k++) under += g.thick[size_t(k * n * n + q)] * STEP;
      for (int k = LAYERS - 1; k >= 0; k--) {
        const size_t o = size_t(k * n * n + q); const double own = g.thick[o] * STEP, seen = own > 1e-3 ? 1 - own / std::expm1(own) : own / 2;  // seen: how deep one looks into the cell from above
        g.sun[o] = float(seen + over - 8 * std::log(std::max(glow[o], 1e-6f)) * std::sin(el) - 4 * std::log(turned_light(over, under, back[size_t(q)]))); over += own; under -= own;
      }
    }
    for (int l = level; l >= 2; l--) { auto& m = made[size_t(l - 2)][size_t(f)]; m.resize(g.thick.size()); for (size_t q = 0; q < m.size(); q++) m[q] = {ReadyAir::close(g.thick[q], MOST), ReadyAir::close_light(g.sun[q])}; if (l > 2) g = wider(g, 1); }
  }
  for (int f = 0; f < 6; f++) {
    ReadyAir out; out.head.planet = sky.planet; out.head.face = uint8_t(f); double size = 0, cloudy = 0;
    for (int l = 2; l <= level; l++) {
      const int64_t c = 256ll << l; const Field shape{c, LAYERS, M_PI / 2 * R / double(c), STEP}; const auto& m = made[size_t(l - 2)]; const float still[3] = {0, 0, 0};
      out.rings.push_back(pack(shape, l, still, [&](int64_t i, int64_t j, int64_t k) { const Cell w = wrap(c, {f, i, j}); return m[size_t(w.face)][size_t((k * c + w.y) * c + w.x)]; })); out.rings.back().head.most = MOST; const auto& q = out.rings.back(); size += double(q.cells.size() * 2 + q.bricks.size() * 12) / 1e6; cloudy = double(q.head.bricks) / double(q.bricks.size());
    }
    out.head.rings = uint8_t(out.rings.size()); out.write(std::string(rest[5]) + "-" + std::to_string(f) + ".air"); printf("face %d: %.0f %% of the finest bricks hold cloud, %.0f MB\n", f, 100 * cloudy, size);
  }
}
