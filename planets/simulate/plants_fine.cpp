#include "plants_fine.hpp"
#include <algorithm>
#include <cmath>
namespace cw {
namespace life {
Cover grow(const Land& land) {
  const int n = land.n; const float cell = land.cell; const size_t all = size_t(n) * n; const Sun& sun = land.sun;
  const auto &ground = land.ground, &rain = land.rain, &warmth = land.warmth, &swing = land.swing, &light = land.light, &water = land.water, &wet = land.wet, &shore = land.shore, &wash = land.wash, &loose = land.loose, &grain = land.grain, &worn = land.worn, &up = land.up, &flow_e = land.flow_e, &flow_n = land.flow_n, &ice = land.ice, &snow = land.snow, &density = land.density;
  auto at = [](const std::vector<float>& f, size_t i, float other) { return f.empty() ? other : f[i]; };
  auto bank = [](float river) { return 60 + 120 * std::sqrt(river); };  // m of ground whose roots reach the water of a river of so many m3/s
  std::vector<float> beside_river(flow_e.empty() ? 0 : all);  // the greatest river whose bank reaches this cell
  std::vector<float> washed(flow_e.empty() ? 0 : all);        // share of the cell that floods turn over each year. Bed 10 m wide for the root of 1 m3/s, twice that where it rolls gravel
  if (!flow_e.empty()) for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const size_t i = size_t(y) * n + x; const float river = float(std::hypot(flow_e[i], flow_n[i]) * cell); if (river < 1e-4f) continue;
    const int far = std::min(12, int(0.5 * bank(river) / cell));
    for (int b = std::max(0, y - far); b <= std::min(n - 1, y + far); b++) for (int a = std::max(0, x - far); a <= std::min(n - 1, x + far); a++) if ((a - x) * (a - x) + (b - y) * (b - y) <= far * far) { float& r = beside_river[size_t(b) * n + a]; r = std::max(r, river); }
    const float half = 5 * std::sqrt(river) * (1 + step(at(worn, i, 0), 0.2f, 0.6f) * step(at(grain, i, 0), 0, 3)); const int wide = int(half / cell + 0.5);
    for (int b = std::max(0, y - wide); b <= std::min(n - 1, y + wide); b++) for (int a = std::max(0, x - wide); a <= std::min(n - 1, x + wide); a++) {
      const float here = a == x && b == y ? std::min(1.f, 2 * half / float(cell)) : std::clamp(half / float(cell) + 0.5f - float(std::hypot(a - x, b - y)), 0.f, 1.f); float& w = washed[size_t(b) * n + a]; w = std::max(w, here);
    }
  }
  auto grade = [&](size_t i) { const size_t x = i % n, l = i - (x > 0), r = i + (x + 1 < size_t(n)), a = i >= size_t(n) ? i - n : i, b = i + n < all ? i + n : i;
    return float(std::hypot((ground[r] - ground[l]) / (cell * std::max<size_t>(1, r - l)), (ground[b] - ground[a]) / (cell * std::max<size_t>(1, (b - a) / n)))); };
  // Deep snow slides off slopes of 29 to 48 degrees, runs down the gullies and breaks what stands there. slides: m of such slope above a place, by the way the snow takes.
  std::vector<float> slides(snow.empty() ? 0 : all);
  if (!snow.empty()) {
    std::vector<uint32_t> order; for (size_t i = 0; i < all; i++) if (ground[i] > 0 && snow[i] > 0.3f) order.push_back(uint32_t(i)); std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return ground[a] != ground[b] ? ground[a] > ground[b] : a < b; });
    for (const uint32_t i : order) {
      const int x = int(i % n), y = int(i / n); if (x < 1 || y < 1 || x > n - 2 || y > n - 2) continue;
      const float slope = grade(i); slides[i] += float(cell) * step(snow[i], 0.5f, 1.5f) * step(slope, 0.5f, 0.62f) * (1 - step(slope, 1.f, 1.25f));
      // To every lower neighbour, more to the steeper: down one of eight directions the slides would clear straight stripes, side by side like the teeth of a comb.
      float share[9] = {}, sum = 0; for (int k = 0; k < 9; k++) if (const int a = k % 3 - 1, b = k / 3 - 1; a || b) { const float f = std::max(0.f, (ground[i] - ground[i + int64_t(b) * n + a]) / (a && b ? 1.4142f : 1.f)); sum += share[k] = f * f; }
      if (sum > 0) { const float goes = slides[i] * std::exp(-float(cell) * (0.0007f + 0.02f * (1 - step(slope, 0.17f, 0.45f)))) / sum; for (int k = 0; k < 9; k++) if (share[k] > 0) slides[i + int64_t(k / 3 - 1) * n + k % 3 - 1] += goes * share[k]; }      // it loses mass on the way and stops where the ground is gentle
    }
  }
  constexpr int LAYERS = 10; Cover made; std::vector<float>* out[LAYERS] = {&made.plant, &made.cover, &made.trees, &made.height, &made.health, &made.age, &made.soil, &made.lichen, &made.needles, &made.shrubs}; for (auto* v : out) v->assign(all, 0);
  std::vector<int> grows(static_cast<size_t>(n)); std::vector<Stand> rows(static_cast<size_t>(n));  // sums row by row, so that they do not hang on the number of threads
#pragma omp parallel for schedule(dynamic, 8)
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const size_t i = size_t(y) * n + x;
    if (at(water, i, ground[i] < 0 ? 1.f : 0.f) > 0.3f || at(ice, i, 0) > 1 || (land.wanted && !land.wanted(i))) continue;
    const float slope = grade(i);
    const float gather = up.empty() ? 0 : step(0.1f * (std::log(2.f) * up[i] - std::log(float(cell) * std::max(slope, 1e-4f))) - 0.5f, 0.2f, 1);  // water gathers where much land drains through gentle ground (Beven and Kirkby 1979)
    // Where nothing was laid down, rock itself rots into about a metre of soil if the slope lets it lie, slower in the cold.
    // Sand and gravel keep 40% of the water that loam keeps for roots (FAO), so they work like less depth. Sand from 0.09 mm, all sand at half a millimetre.
    const float depth = std::max(at(loose, i, 0) * (1 - 0.6f * step(at(grain, i, -9), -3.5f, -1.f)), 1.1f * (1 - step(slope, 0.42f, 1.08f)) * (0.15f + 0.85f * step(warmth[i], 268, 284)));
    const float latitude = land.latitude(i);
    // Growth waits until the snow has melted: 4.5 mm of water for each day and degree above 0. season: days above 5 degrees after that.
    float melt = snow.empty() ? 0 : snow[i] * (density.empty() ? 350 : density[i]) / 4.5f, season = 0;
    for (int k = 0; k < 24; k++) { const float t = warmth[i] - 273.15f - at(swing, i, 8) * std::cos(0.2618f * (k + 0.5f)), days = sun.year_days / 24; if (melt > 0) melt -= std::max(0.f, t) * days; else season += t > 5 ? days : 0; }
    // Wood needs ground to hold in, a season of three to four months (Koerner and Paulsen 2004), and peace from sliding snow. Over 40 degrees there is rock.
    // Where floods turn the gravel over each year there is no soil and next to nothing grows.
    // On a beach grass begins at the foot of the dunes, behind the reach of the waves.
    const float reach = at(wash, i, 0), foot = shore.empty() || reach <= 0 ? 1 : step((-shore[i] - reach / 0.075f - 12 - 5 * reach) / float(cell), -0.5f, 0.5f);
    const float still = foot * (1 - 0.95f * at(washed, i, 0)), wood = still * step(season, 75, 135) * (1 - step(slope, 0.7f, 1.f)) * (slides.empty() ? 1 : 1 - step(slides[i], 120, 450)), low = still * step(season, 15, 60) * (1 - step(slope, 0.85f, 1.4f));
    // A cell is not even: ridges are dry and thin of soil, hollows gather both. Rain is much the same on all of them, a fifth more or less; soil differs more. Seven such parts make edges that thin out as real ones do.
    constexpr int PARTS = 7; static constexpr float PART[PARTS] = {0.04f, 0.11f, 0.22f, 0.26f, 0.22f, 0.11f, 0.04f}, AWAY[PARTS] = {-2.1f, -1.35f, -0.65f, 0, 0.65f, 1.35f, 2.1f}; const float uneven = float(0.05 * std::log2(cell / 4)), rains = std::min(uneven, 0.2f), soils = 2 * std::min(uneven, 0.3f);
    // Beside a river roots drink what it carries, up to a fifth of it, over a strip that widens with the river. Elsewhere there is only the rain. Where no river is known, a hollow gathers at most the rain of twice its own ground.
    const float river = flow_e.empty() ? 0 : beside_river[i], strip = flow_e.empty() ? 1 : river > 0 ? std::min(1.f, bank(river) / float(cell)) : 0; float wetter = 1;
    Stand mean{}; Climate usual{}; Place at_mean{}; float sum[7] = {0};
    for (int part = 0; part < PARTS; part++) {
      const float more = std::exp(rains * AWAY[part]), deeper = std::exp(soils * AWAY[part]); wetter -= PART[part]; const float beside = std::clamp((strip - wetter) / PART[part], 0.f, 1.f), supply = flow_e.empty() ? 2 * rain[i] : beside * 0.2f * river * land.year / (cell * std::max(bank(river), cell)) * 1000;
      const Place place{warmth[i], at(swing, i, 8), rain[i] * more, at(light, i, 220), latitude, depth * deeper, slope, std::min(1.f, std::max(at(wet, i, 0), gather) * more), 0, 0, supply};
      Climate c = year(place, sun);
      Stand s = settled(c); const float roots = wood * step(place.depth, 0.08f, 0.55f); const float bed = 0.2f + 0.8f * step(place.depth, 0.03f, 0.3f); float gone = 0;
      for (int k = 0; k < KINDS; k++) if (KIND_LIST[k].tallest > 5) gone += s.share[k] * (1 - roots), s.share[k] *= roots; else s.share[k] *= low * bed;
      s.share[cool_grass] += 0.4f * low * bed * gone; s.share[cold_shrub] += 0.15f * low * bed * gone; const float rate = fire_rate(s, c), age = std::min(200.f, 1 / std::max(rate, 1e-3f)); const Seen v = seen(s, c, age);
      const float values[7] = {v.cover, v.trees, std::log2(std::max(v.height, 0.02f)), v.health, std::log2(std::max(age, 1.f)), humus(s, c, place, age), step(c.used, 0.15f, 0.7f) * (1 - std::exp(-age / 120)) * step(warmth[i], 250, 262)};
      for (int k = 0; k < 7; k++) sum[k] += PART[part] * values[k]; for (int k = 0; k < KINDS; k++) mean.share[k] += PART[part] * s.share[k];
      if (part == PARTS / 2) usual = c, at_mean = place;
    }
    const auto& m = mean.share; const float leaves = m[birch] + m[broad] + m[evergreen] + 0.45f * m[dry_tree], shrubs = m[hard_shrub] + m[cold_shrub] + m[desert_bush], blades = m[cool_grass] + m[hot_grass] + m[moss];
    const float values[LAYERS] = {float(name(mean, usual, at_mean)), sum[0], sum[1], sum[2], sum[3], sum[4], sum[5], sum[6], m[needle] / std::max(1e-4f, m[needle] + leaves), shrubs / std::max(1e-4f, shrubs + blades)};
    for (int k = 0; k < LAYERS; k++) (*out[k])[i] = values[k];
    grows[size_t(y)]++; for (int k = 0; k < KINDS; k++) rows[size_t(y)].share[k] += m[k];
  }
  for (int y = 0; y < n; y++) { made.land += grows[size_t(y)]; for (int k = 0; k < KINDS; k++) made.shares[k] += rows[size_t(y)].share[k]; }
  return made;
}
}  // namespace life

void plants_fine(Piece& p, const Facts& f) {
  if (!f.life || !f.rains()) return;
  life::Land land; land.n = int(p.side); land.cell = float(1.5707963267948966 * p.grid.radius / double(p.grid.n)); land.year = float(f.year * 86400); land.sun = {float(f.tilt * M_PI / 180), float(f.year), float(f.pressure), life::thrift(f.carbon)};
  land.latitude = [&](size_t i) { return float(p.latitude(int64_t(i))); };
  land.wanted = [&](size_t i) { return p.part[i] == MINE; };
  const std::pair<const char*, std::vector<float>*> fields[] = {{"ground", &land.ground}, {"rain", &land.rain}, {"warmth", &land.warmth}, {"warmth_swing", &land.swing}, {"sunlight", &land.light}, {"water", &land.water}, {"wetness", &land.wet}, {"shore", &land.shore}, {"wash", &land.wash}, {"loose", &land.loose}, {"grain", &land.grain}, {"roundness", &land.worn}, {"catchment", &land.up}, {"flow_e", &land.flow_e}, {"flow_n", &land.flow_n}, {"ice", &land.ice}, {"snow", &land.snow}, {"snow_density", &land.density}};
  for (const auto& [name, to] : fields) if (to == &land.ground || to == &land.rain || to == &land.warmth || p.has(name)) *to = p.in(name);
  life::Cover made = life::grow(land);
  const std::pair<const char*, std::vector<float>*> out[] = {{"plant", &made.plant}, {"cover", &made.cover}, {"tree_cover", &made.trees}, {"plant_height", &made.height}, {"plant_health", &made.health}, {"plant_age", &made.age}, {"soil", &made.soil}, {"lichen", &made.lichen}, {"needle_share", &made.needles}, {"shrub_share", &made.shrubs}};
  for (const auto& [name, from] : out) p.out(name).swap(*from);
}
}  // namespace cw
