#include "coasts.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include "coast.hpp"
namespace cw {
namespace {
constexpr int DIRS = 16; constexpr float PI = std::numbers::pi_v<float>;
float ramp(float v, float a, float b) { const float t = std::clamp((v - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
float lies(float v) { return std::isfinite(v) ? v : 0.f; }

// Waves. Their energy (height squared) grows in a line with the way the wind has blown over water, up to the full sea of that wind; what is left of a stronger wind far away dies out over 3,000 km.
// One sweep over the window for each direction: a cell looks back to the line between the two cells upwind of it. Land stops waves, and shallow water holds no more than half its depth.
struct Sea { Floats height, period; };
Sea waves(Piece& p, const Facts& f, const Floats& ground, float cell) {
  const int64_t n = p.side; const float g = float(f.gravity); const Floats &we = p.in("wind_e"), &wn = p.in("wind_n"), &turn = p.in("wind_turn", 0.4f);
  Piece* wide = p.grid.level > 0 && p.parent().has("wave_height") ? &p.parent() : nullptr; const Floats* rim = wide ? &p.in("wave_height") : nullptr;
  Floats speed(ground.size()), blows(ground.size());  // strongest usual wind, and where it goes, counted on the window from +x to +y
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < p.cells; i++) {
    const int64_t x = i % n, a = x ? i - 1 : i, b = x < n - 1 ? i + 1 : i; const V3 run = p.middle(b) - p.middle(a), east = p.east(i), north = p.north(i);
    speed[size_t(i)] = std::hypot(we[size_t(i)], wn[size_t(i)]), blows[size_t(i)] = std::atan2(wn[size_t(i)], we[size_t(i)]) - float(std::atan2(dot(run, north), dot(run, east)));
  }
  Sea sea{Floats(ground.size()), Floats(ground.size())}; Floats& swell = sea.period;
  constexpr int TOGETHER = 4; std::vector<Floats> had(TOGETHER, Floats(ground.size())), far(TOGETHER, Floats(ground.size()));
  for (int first = 0; first < DIRS; first += TOGETHER) {
#pragma omp parallel for schedule(static, 1)
    for (int k = 0; k < TOGETHER; k++) {
      const float to = (float(first + k) + 0.5f) * 2 * PI / DIRS, c = std::cos(to), s = std::sin(to), ax = std::fabs(c), ay = std::fabs(s), lean = std::min(ax, ay) / std::max(ax, ay), way = cell / std::max(ax, ay), left = std::exp(-way / 3e6f);
      const int64_t dx = c > 0 ? -1 : 1, dy = s > 0 ? -1 : 1; const bool flat = ax > ay; Floats &e = had[size_t(k)], &old = far[size_t(k)];
      for (int64_t v = 0; v < n; v++) for (int64_t u = 0; u < n; u++) {
        const int64_t x = dx < 0 ? u : n - 1 - u, y = dy < 0 ? v : n - 1 - v, i = y * n + x; e[size_t(i)] = old[size_t(i)] = 0;
        const float z = ground[size_t(i)]; if (!(z < 0) || p.part[size_t(i)] == NOTHING) continue;
        const float wind = speed[size_t(i)], spread = 0.35f + turn[size_t(i)], off = std::remainder(blows[size_t(i)] - to, 2 * PI) / spread, share = std::exp(-0.5f * off * off) * 2 * PI / DIRS / (spread * 2.5066f), full = 0.243f * wind * wind / g;
        const float most = share * full * full, grows = share * 2.56e-6f * wind * wind / g * way; float came, swum;  // 0.0016 squared: JONSWAP
        if (x + dx < 0 || x + dx >= n || y + dy < 0 || y + dy >= n) came = rim ? (*rim)[size_t(i)] * (*rim)[size_t(i)] / DIRS : most, swum = rim ? 0.5f * came : 0;
        else { const int64_t a = flat ? i + dx : i + dy * n, b = i + dx + dy * n; came = e[size_t(a)] + (e[size_t(b)] - e[size_t(a)]) * lean, swum = old[size_t(a)] + (old[size_t(b)] - old[size_t(a)]) * lean; }
        const float now = came < most ? std::min(came + grows, most) : most + (came - most) * left, deep = 0.25f * z * z;
        e[size_t(i)] = std::min(now, deep), old[size_t(i)] = std::min(std::max(swum * left, now - most), e[size_t(i)]);
      }
    }
#pragma omp parallel for schedule(static)
    for (int64_t i = 0; i < p.cells; i++) for (int k = 0; k < TOGETHER; k++) sea.height[size_t(i)] += had[size_t(k)][size_t(i)], swell[size_t(i)] += far[size_t(k)][size_t(i)];
  }
  // Young waves are short and steep, 1 in 25; swell from far is long, 1 in 80. The heights are those of the strongest usual wind: over the year waves are half as high.
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < p.cells; i++) if (const float e = sea.height[size_t(i)]; e > 0) {
    const float old = std::min(1.f, swell[size_t(i)] / e), h = std::min(std::sqrt(e), -0.5f * ground[size_t(i)]), steep = 0.04f + (0.0125f - 0.04f) * old;
    sea.height[size_t(i)] = 0.5f * h, sea.period[size_t(i)] = std::sqrt(2 * PI * h / (g * steep));
  }
  return sea;
}
// Spreads what a shore cell has along the shore, and keeps the sum: `rounds` steps of one cell. Waves carry sand on, but not over land or through deep water.
void along(Piece& p, const std::vector<int64_t>& line, Floats& v, int rounds) {
  std::vector<int64_t> place(size_t(p.cells), -1); for (size_t k = 0; k < line.size(); k++) place[size_t(line[k])] = int64_t(k);
  std::vector<std::array<int64_t, 8>> next(line.size()); std::vector<float> many(line.size(), 0), now(line.size()), then(line.size());
#pragma omp parallel for schedule(static)
  for (size_t k = 0; k < line.size(); k++) { int64_t to[8]; p.near(line[k], to); now[k] = v[size_t(line[k])]; for (int q = 0; q < 8; q++) { next[k][size_t(q)] = to[q] < 0 ? -1 : place[size_t(to[q])]; many[k] += next[k][size_t(q)] >= 0; } }
  for (int r = 0; r < rounds; r++, now.swap(then))
#pragma omp parallel for schedule(static)
    for (size_t k = 0; k < line.size(); k++) { float gets = now[k]; for (int64_t j : next[k]) if (j >= 0) gets += (now[size_t(j)] - now[k]) / (1 + std::max(many[k], many[size_t(j)])); then[k] = gets; }
  for (size_t k = 0; k < line.size(); k++) v[size_t(line[k])] = now[k];
}
}  // namespace

void coasts(Piece& p, const Facts& f) {
  if (!f.rains()) return;  // no open sea
  const Floats ground = p.in("ground"); const int64_t n = p.side; const float cell = float(1.5707963267948966 * p.grid.radius / double(p.grid.n)), g = float(f.gravity);
  Sea sea = waves(p, f, ground, cell);
  // Distance to the water line, by the heights on both sides of it.
  Coast line(int(n), int(n), cell); line.gravity = f.gravity;
#pragma omp parallel for schedule(static)
  for (int64_t i = 0; i < p.cells; i++) line.rock[size_t(i)] = p.part[size_t(i)] == NOTHING ? 1.f : ground[size_t(i)];
  line.outline();
  // Shore cells: land and sea beside the line. Each takes the waves of the open water within three cells: beside the line the cell itself is too shallow to know them.
  std::vector<int64_t> shore; for (int64_t i = 0; i < p.cells; i++) if (std::fabs(line.shore[size_t(i)]) < 1.5f * cell && p.part[size_t(i)] != NOTHING) shore.push_back(i);
  const Floats& hard = p.in("hardness", 0.5f); const bool rivers = p.has("discharge"), areas = p.has("catchment"); const Floats *flow = rivers ? &p.in("discharge") : nullptr, *area = areas ? &p.in("catchment") : nullptr;
  Floats high(size_t(p.cells)), period(size_t(p.cells)), rise(size_t(p.cells)), sand(size_t(p.cells)), tide(size_t(p.cells), 0.f);
#pragma omp parallel for schedule(static)
  for (size_t k = 0; k < shore.size(); k++) {
    const int64_t i = shore[k], x = i % n, y = i / n; float e = 0, t = 0, up = 0, w = 0, land = 0;
    for (int64_t v = std::max<int64_t>(0, y - 3); v <= std::min(n - 1, y + 3); v++) for (int64_t u = std::max<int64_t>(0, x - 3); u <= std::min(n - 1, x + 3); u++) {
      const size_t j = size_t(v * n + u); const float z = lies(ground[j]), q = 1 / (1.f + float((u - x) * (u - x) + (v - y) * (v - y)));
      if (z < 0 && sea.height[j] > 0) { const float open = q * std::min(1.f, -z / 20); e += open * sea.height[j] * sea.height[j], t += open * sea.period[j], w += open; }
      else if (z >= 0) up += q * z, land += q;
    }
    high[size_t(i)] = w > 0 ? std::sqrt(e / w) : 0.1f, period[size_t(i)] = w > 0 ? t / w : 2.f, rise[size_t(i)] = land > 0 ? up / land : 0;
    // Sand in m3 a year for a metre of shore: from rivers, 50 m3 for each km2 of their land, a third of it sand; and from the cliffs themselves, more the softer their rock and the higher they stand.
    const float power = 0.6f * high[size_t(i)] * high[size_t(i)] * period[size_t(i)], z = ground[size_t(i)];
    const float river = z >= -20 && z < 60 ? (areas && (*area)[size_t(i)] > 23 ? 17e-6f * std::exp2((*area)[size_t(i)]) : rivers ? 17e-6f * 60e6f * std::max(0.f, (*flow)[size_t(i)]) : 0.f) : 0.f;  // without the size of its land: 1 m3/s of water from 60 km2
    sand[size_t(i)] = std::min(river, 20e6f) / cell + 0.3f * std::min(40.f, rise[size_t(i)] * 0.2f) * power / 10 * std::pow(10.f, -3 * hard[size_t(i)]);
  }
  along(p, shore, sand, int(std::clamp(80e3f / cell, 4.f, 60.f)) * 8);
  const int most = int(200e3f / cell);  // a shelf wider than this has no more to say
#pragma omp parallel for schedule(dynamic, 256)
  for (size_t k = 0; k < shore.size(); k++) {
    // Tide: 0.6 m in the open ocean; a shelf that it needs a quarter of its period to cross doubles it and more.
    const int64_t i = shore[k], x = i % n, y = i / n; float edge = 1e9f;
    for (int d = 0; d < 8; d++) for (int s = 1; s <= most; s++) { const int64_t u = x + s * Grid::DX[d], v = y + s * Grid::DY[d]; if (u < 0 || v < 0 || u >= n || v >= n) break; if (ground[size_t(v * n + u)] < -200) { edge = std::min(edge, float(s) * (d % 2 ? 1.4142f : 1.f) * cell); break; } }
    const float half = float(f.day) / 2, quarter = std::sqrt(g * 60) * half / 4, part = std::min(1.f, edge / quarter);
    tide[size_t(i)] = 0.6f / std::max(0.15f, std::cos(0.5f * PI * part));
  }
  { Floats &h = p.out("wave_height"), &t = p.out("wave_period"), &d = p.out("shore"), &r = p.out("tide"), &w = p.out("wash"), &b = p.out("beach"), &c = p.out("cliff");
    h = sea.height, t = sea.period, d = line.shore; for (auto* v : {&r, &w, &b, &c}) std::fill(v->begin(), v->end(), 0.f);
#pragma omp parallel for schedule(static)
    for (size_t k = 0; k < shore.size(); k++) {
      const size_t i = size_t(shore[k]); const float a = high[i], l = g * period[i] * period[i] / (2 * PI);
      w[i] = std::max(0.3f, 1.1f * (0.35f * 0.075f + 0.5f * std::sqrt(0.563f * 0.075f * 0.075f + 0.004f)) * std::sqrt(2 * a * l));  // highest wash in a storm of twice the usual height: Stockdon and others 2006, on a beach of 7.5%
      c[i] = std::max(0.f, rise[i]);
      const float power = 0.6f * a * a * period[i], firm = ramp(rise[i], 25, 120) * (0.5f + 0.5f * hard[i]);  // steep land keeps no room for a beach
      b[i] = ramp(std::log10((sand[i] + 0.02f) / (0.05f + 0.2f * power)), -0.9f, 0.6f) * (1 - 0.85f * firm);  // what comes against what the waves can carry off
      r[i] = tide[i];
    }
    // Three rings of cells round the shore know its values too, so that a smooth reading between cells never meets one without them.
    std::vector<char> known(size_t(p.cells), 0); for (int64_t i : shore) known[size_t(i)] = 1;
    for (int ring = 0; ring < 3; ring++) { const auto was = known;
#pragma omp parallel for schedule(static)
      for (int64_t i = 0; i < p.cells; i++) if (!was[size_t(i)] && std::fabs(line.shore[size_t(i)]) < 6 * cell) {
        int64_t to[8]; p.near(i, to); float sum[4] = {}; int count = 0; Floats* all[4] = {&r, &w, &b, &c};
        for (int64_t j : to) if (j >= 0 && was[size_t(j)]) { count++; for (int q = 0; q < 4; q++) sum[q] += (*all[q])[size_t(j)]; }
        if (count) { known[size_t(i)] = 1; for (int q = 0; q < 4; q++) (*all[q])[size_t(i)] = sum[q] / float(count); }
      }
    }
  }
}
}  // namespace cw
