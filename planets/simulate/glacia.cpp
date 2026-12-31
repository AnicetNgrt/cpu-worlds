// Glacia: an ocean under a moving shell of ice. Rules, numbers and sources: rules/glacia.md.
// glacia <data> <level>
#include <omp.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <optional>
#include "globe.hpp"
#include "ice_plates.hpp"
namespace cw {
namespace {
constexpr double G = 11.1, YEAR = 3.156e7;
constexpr float OCEAN = 9000, SEA_ICE = 262, FREEBOARD = 0.115f;   // m, K, share of the shell above the water
constexpr float ROCK_HEAT = 0.028f, TIDE_HEAT = 0.010f;            // W/m2
constexpr float SPREAD = 1.2e6f;                                    // m2/year: only the warm lowest third of the shell gives way
constexpr float COLUMN_HEAT = 0.75f, CURRENT = 1.6e5f;                 // W/m2 over a column of common strength; m that the water goes while it gives 2% of its heat away
constexpr float FROST = 0.0040f;                                     // m of ice a year for each Pa that the air holds more than the ice gives off, at 10 m/s of wind
constexpr float CARRIES = 0.6f;                                     // m2 of ice a year for each (m/s)^3 of wind: a million kg over each metre at 12 m/s, as on the coast of Antarctica
constexpr float MELTS = 0.103f;                                    // m of ice a year for each W/m2
constexpr double DRAG = 1e5;                                      // Pa: what the foot of resting ice holds
constexpr float LENS = 0.050f;                                     // W/m2 from below: a pocket of water forms inside the shell and its lid breaks up
constexpr float STIFF = 4.3e-22f;                                  // Glen's A of ice at 192 K, 1/(Pa3 year)
constexpr float TIDE = 11.7e3f, SLIP = 1.4f, SWELL = 4e4f;         // Pa: daily tide; steady pull of the bulge on the slipping shell, in tides; thickening
constexpr float STRENGTH = 1.5e5f, RUNS = 1.0e5f;                  // Pa: a crack starts; a crack keeps running
constexpr double TURN = 5e5;                                       // years for the shell to slip once round
constexpr float EPOCH = 12000; constexpr int EPOCHS = 20;           // years

// A double ridge: the tide keeps its crack open in the middle and presses ice out on both sides.
float wide_of(float height) { return height < 15 ? 20 * height : 300 + 13.3f * (height - 15); }  // m, foot to foot
// Height across a double ridge, 0 to 1. x: distance from the crack over half the width. The tide keeps the crack open in the middle and presses ice out on both sides.
float across(float x) { x = std::fabs(x); if (x >= 1) return 0; float s = x < 0.4f ? x / 0.4f : (1 - x) / 0.6f; s = s * s * (3 - 2 * s); return x < 0.4f ? 0.35f + 0.65f * s : s; }
// The same, seen by cells of a certain width: too narrow for them it is one soft hump, with the same amount of ice.
float seen(float metres, float wide, float cell) {
  const float w = std::max(wide, 3 * cell), x = std::fabs(2 * metres / w), hump = x < 1 ? 0.57f * wide / w * (1 + std::cos(3.14159265f * x)) : 0, both = std::clamp(wide / (4 * cell) - 1, 0.0f, 1.0f);
  return both > 0 ? hump + (across(2 * metres / wide) - hump) * both : hump;
}

V3 turned(V3 p, V3 axis, double angle) { return p * std::cos(angle) + cross(axis, p) * std::sin(angle) + axis * (dot(axis, p) * (1 - std::cos(angle))); }
double vapour(double k) { return std::exp(9.550426 - 5723.265 / k + 3.53068 * std::log(k) - 0.00728332 * k); }  // Pa over ice, Murphy and Koop 2005

// The rock under the ocean. The hot layer at the bottom of the rock thickens until it lets go in a column; the column drains the
// layer round it and builds volcanoes on the crust drifting over it, until it has used its heat up.
struct Volcano { V3 at; float height, age, heat; int born; };  // age in million years since its last lava; heat in m of lava in the last million years
struct Column { V3 at; double left; float power; int born; };
struct Floor { std::vector<Volcano> volcanoes, floods; std::vector<Column> hot; F layer; int columns = 0; };  // floods: wide low shields of the first ten million years of a column
double apart(V3 a, V3 b) { return std::acos(std::clamp(dot(a, b), -1.0, 1.0)); }
Floor grow_floor(Planet p) {
  Globe c(p, 0); Floor out; F layer(c.size()); const double R = c.g.radius, reach = 1.5e6 / R;
  std::vector<Column> columns; const int cells = int(c.g.cells);
  c.each([&](int i, int64_t k) { layer[i] = float(0.5 + 0.02 * disturbance(11, int(k / c.n / c.n), k % c.n, k / c.n % c.n)); });
  std::vector<int> all(cells); for (int k = 0; k < cells; k++) all[k] = c.at(k);
  const int STEPS = 900;  // of a million years
  V3 axis = unit({0.3, 0.2, 1}); std::vector<Volcano>& v = out.volcanoes;
  for (int s = 0; s < STEPS; s++) {
    for (int i : all) layer[i] += 0.0025f;
    for (;;) {  // the thickest spot lets go first
      int best = all[0]; for (int i : all) if (layer[i] > layer[best]) best = i;
      if (layer[best] < 1) break;
      double heat = 0; for (int i : all) { double d = apart(c.mid[i], c.mid[best]); if (d < 2 * reach) { double part = std::exp(-d * d / (reach * reach)); heat += layer[i] * part * c.area[i]; layer[i] -= float(layer[i] * part); } }
      columns.push_back({c.mid[best], 60 + 60 * heat / 7e12, float(heat / 7e12), s}); out.columns++;
    }
    // Columns pull each other in and join, the strong ones from further away. That leaves few and uneven ones.
    for (size_t a = 0; a < columns.size(); a++) for (size_t b = 0; b < columns.size(); b++) if (a != b && columns[a].left > 0 && columns[b].left > 0) {
      Column &p = columns[a], &q = columns[b]; double d = apart(p.at, q.at); if (d > 4 * reach) continue;
      if (d < 0.15 * reach) { if (p.power < q.power) continue; p.left = (p.left * p.power + q.left * q.power) / (p.power + q.power); p.power += q.power; q.left = -1; continue; }
      p.at = unit(p.at + (q.at - p.at) * (0.008 * q.power / (1 + p.power) * (reach / d) * (reach / d)));
    }
    // The crust turns as one plate, 3 cm a year, round an axis that wanders because the columns push it.
    V3 push{0, 0, 0}; for (auto& k : columns) push = push + k.at * (k.power * 0.002); axis = unit(axis + push);
    for (auto& k : v) k.at = turned(k.at, axis, 0.03e6 / R), k.age++, k.heat *= 0.4f;
    for (auto& f : out.floods) f.at = turned(f.at, axis, 0.03e6 / R), f.age++;
    // Lava comes up where the way from the column is short and little weighs on it. A tall volcano closes its own vents, so the next one starts beside it.
    for (auto& k : columns) {
      k.left--;
      auto erupt = [&](std::vector<Volcano>& v, double far, double wide, float tall, float lava, double same) {
        std::vector<Volcano*> by; for (size_t q = v.size(); q-- && v[q].born > s - 40;) if (length(v[q].at - k.at) < 2 * far / R) by.push_back(&v[q]);  // older ones have drifted out of reach
        auto cost = [&](V3 p) { double w = length(p - k.at) * R / far; for (auto* q : by) { double d = length(p - q->at) * R / wide; w += q->height / tall * std::exp(-d * d); } return w; };
        V3 e = Grid::east(k.at), n = Grid::north(k.at), at = k.at; double low = cost(at), turn = 2.4 * double(v.size());
        for (int ring = 1; ring <= 6; ring++) for (int a = 0; a < 9; a++) { double way = turn + ring + a * M_PI / 4.5; V3 q = unit(k.at + (e * std::cos(way) + n * std::sin(way)) * (ring * far / 6 / R)); if (double w = cost(q); w < low) low = w, at = q; }
        Volcano* near = nullptr; double best = same / R; for (auto* q : by) if (double d = length(q->at - at); d < best) best = d, near = q;
        if (near) near->height += lava, near->age = 0, near->heat += lava; else v.push_back({at, lava, 0, lava, s});
      };
      const float strong = std::sqrt(k.power);
      if (s - k.born < 10) for (int n = 0; n < 6; n++) erupt(out.floods, 7e5 * strong, 2e5, 1500, 1500, 5e4);
      erupt(v, 1.4e5, 6e4, 11000, 3600 * strong, 3e4);
    }
    std::erase_if(columns, [](const Column& k) { return k.left < 0; });
  }
  c.close(layer); for (int pass = 0; pass < 6; pass++) { const F old = layer; c.each([&](int i, int64_t) { layer[i] = 0.4f * old[i] + 0.15f * (old[i - 1] + old[i + 1] + old[i - c.W] + old[i + c.W]); }); c.close(layer); }
  out.hot = columns; out.layer = layer; return out;
}

// Heat that reaches the shell. The rock gives more where the hot layer at its foot is thick, and most over a hot column. Warm water rises there and is carried away: the turning
// planet lets it only stream round what is warm and along the circles of latitude, in belts of opposite ways, until after some years it has given its heat to the ice.
F warm_water(const Globe& w, const Floor& floor) {
  const Globe deep(w.g.planet, 0); const double R = w.g.radius; const size_t M = w.size(); F from(M, 0), heat(M), wide(M), go[3] = {F(M), F(M), F(M)};
  w.each([&](int i, int64_t) { from[i] = ROCK_HEAT * (0.1f + 1.0f * deep.read(floor.layer, w.mid[i])); for (auto& k : floor.hot) { const double d = apart(w.mid[i], k.at) * R; if (d < 1.6e6) from[i] += float(COLUMN_HEAT * k.power * std::exp(-d * d / (2 * 2.2e5 * 2.2e5))); } });
  for (auto& v : floor.volcanoes) if (v.heat > 100) w.around(v.at, 2e5, [&](int i, double d) { from[i] += float(v.heat / 2600 * 0.9 * std::exp(-d * d / (2 * 4.5e4 * 4.5e4))); });  // hot water over the young ones
  w.close(from); heat = from;
  for (int step = 0; step < 160; step++) {
    if (step % 5 == 0) {
      wide = heat; for (int pass = 0; pass < 40; pass++) { w.close(wide); const F was = wide; w.each([&](int i, int64_t) { wide[i] = 0.2f * (was[i] + was[i - 1] + was[i + 1] + was[i - w.W] + was[i + w.W]); }); } w.close(wide);  // water streams round warm places that are wider than its own eddies
      w.each([&](int i, int64_t) { float a, b; w.slope(wide, i, a, b); const double z = w.mid[i].z, lon = std::atan2(w.mid[i].y, w.mid[i].x), lat = std::asin(z), bent = lat + std::cos(lat) * (0.07 * std::sin(3 * lon + 1) + 0.05 * std::sin(5 * lon + 9 * z)); // slow waves, as long as the planet allows, bend the belts
        const double swirl = CURRENT * 1.2e7 * std::tanh(5 * z); const V3 way = Grid::east(w.mid[i]) * (CURRENT * std::cos(lat) * std::cos(9 * bent) - swirl * b) + Grid::north(w.mid[i]) * (swirl * a); go[0][i] = float(way.x), go[1][i] = float(way.y), go[2][i] = float(way.z); });
      for (F& v : go) w.close(v);
    }
    F next(M); w.each([&](int i, int64_t) { V3 p = w.mid[i]; for (int h = 0; h < 4; h++) { const V3 q = unit(p), way{w.read(go[0], q), w.read(go[1], q), w.read(go[2], q)}; const double far = length(way); p = unit(p - way * (0.25 / R * std::min(1.0, 4e5 / std::max(far, 1.0)))); } next[i] = w.read(heat, p) * 0.98f + from[i] * 0.02f; });
    w.close(next); heat = next;
  }
  return heat;
}
// 2 and 3. Air and shell shape each other: high ice is cold and gains, salty ice is dark, warm and loses.
struct Shell {
  const Globe& c; const double R, cell; float shift = 0;
  F base, bed, vent, under, warmth, gain, damp, source, keep, spread, thick, give, east, north, salt, wake, stones, rock, pit, relic, warm, white, tall, wind_e, wind_n, flux_e, flux_n, old;  // under: W/m2 out of the water; vent: more from young volcanoes. white: how much of the ground snow covers. It throws the light back and stays cold, so it catches more frost; bare ice is dark, warm and loses more. tall: ridges on the shell
  double mean(const F& v) const { double s = 0, a = 0; for (int64_t k = 0; k < c.g.cells; k++) { int i = c.at(k); s += double(v[i]) * c.area[i]; a += c.area[i]; } return s / a; }
  float high(int i) const { return rock[i] > 0 ? bed[i] : std::max(thick[i] * FREEBOARD, bed[i] + thick[i]); }
  // Starts from what wider cells have settled to, if there are any.
  Shell(const Globe& globe, const Floor& floor, const Globe& w, const F& water, const Shell* wider) : c(globe), R(globe.g.radius), cell(R * M_PI / 2 / globe.n) {
    const size_t N = c.size(); for (F* v : {&base, &bed, &vent, &under, &warmth, &gain, &damp, &source, &keep, &spread, &thick, &give, &east, &north, &salt, &wake, &stones, &rock, &pit, &relic, &warm, &white, &tall, &wind_e, &wind_n, &flux_e, &flux_n, &old}) v->assign(N, 0);
    c.each([&](int i, int64_t) { under[i] = w.read(water, c.mid[i]); });
  for (auto& f : floor.floods) c.around(f.at, 2.4e5, [&](int i, double d) { base[i] += float(f.height * std::exp(-f.age / 300) * (1 - d / 2.4e5)); });
  bed = base;
  for (auto& v : floor.volcanoes) {
    const float h = v.height - 350 * std::sqrt(v.age); if (h > 500) c.around(v.at, h / 0.1 + cell, [&](int i, double d) { bed[i] = std::max(bed[i], base[i] + h - float(d) * 0.1f); });
    if (v.heat > 100) c.around(v.at, 1.6e5, [&](int i, double d) { vent[i] += float(v.heat / 2600 * 0.22 * std::exp(-d * d / (2 * 3.6e4 * 3.6e4))); });
  }
  shift = float(mean(bed)) + OCEAN; c.each([&](int i, int64_t) { bed[i] -= shift; }); c.close(bed);

    if (!wider) { std::fill(damp.begin(), damp.end(), 0.1f); std::fill(white.begin(), white.end(), 0.5f); std::fill(thick.begin(), thick.end(), 4500.f); }
    else c.each([&](int i, int64_t) { const V3 p = c.mid[i]; const Globe& o = wider->c; damp[i] = o.read(wider->damp, p); white[i] = o.read(wider->white, p); salt[i] = o.read(wider->salt, p); thick[i] = std::max(600.f, o.read(wider->thick, p)); });
    c.each([&](int i, int64_t) { rock[i] = bed[i] > thick[i] * FREEBOARD; });
  }
  // Wind and the snow it carries. Belts of easterlies and westerlies blow along the circles of latitude; cold heavy air drains off the high ice and turns aside as the planet turns.
  // It carries snow as the cube of its speed. Where it speeds up, down the edges of the high ice, it strips the ground to blue ice; where it slows down, in hollows and behind ridges, the snow comes to rest.
  void drift() {
    F h(c.size()); c.each([&](int i, int64_t) { h[i] = high(i) + tall[i]; }); c.close(h); for (int pass = 0; pass < 2; pass++) { old = h; c.each([&](int i, int64_t) { h[i] = 0.4f * old[i] + 0.15f * (old[i - 1] + old[i + 1] + old[i - c.W] + old[i + c.W]); }); c.close(h); }
    c.each([&](int i, int64_t) {
      const double lat = std::asin(c.mid[i].z), turn = 0.8 * std::tanh(4 * c.mid[i].z), belts = -5.5 * std::cos(6 * lat); float a, b; c.slope(h, i, a, b); const double steep = std::hypot(a, b), k = -9 * std::tanh(steep / 4e-4) / std::max(steep, 1e-9);
      wind_e[i] = float(belts + k * (a * std::cos(turn) + b * std::sin(turn))); wind_n[i] = float(0.25 * belts * std::tanh(4 * lat) + k * (b * std::cos(turn) - a * std::sin(turn)));
      const float v = std::hypot(wind_e[i], wind_n[i]), q = CARRIES * v * v; flux_e[i] = q * wind_e[i]; flux_n[i] = q * wind_n[i];
    });
    c.close(wind_e); c.close(wind_n); c.close(flux_e); c.close(flux_n);
    c.each([&](int i, int64_t) { float ee, en, ne, nn; c.slope(flux_e, i, ee, en); c.slope(flux_n, i, ne, nn); const double lat = std::asin(c.mid[i].z); gain[i] += std::clamp(-(ee + nn - flux_n[i] * float(std::tan(std::clamp(lat, -1.5, 1.5)) / R)), -0.004f, 0.004f); });
  }
  void settle(int rounds) {
  const Grid& g = c.g; const size_t N = c.size(); for (int round = 0; round < rounds; round++) {
    // Vapour leaves warm ice, spreads and freezes out where it is cold.
    c.each([&](int i, int64_t) { double z = c.mid[i].z; warmth[i] = float(204 - 32 * z * z - 0.0107 * (high(i) - 500) + 5 * salt[i] - 7 * (white[i] - 0.5)); source[i] = float(vapour(warmth[i])); keep[i] = 1; spread[i] = 4e12f; });
    c.close(spread); c.balance(damp, spread, keep, source);
    c.each([&](int i, int64_t) { gain[i] = FROST * (damp[i] - source[i]); });
    drift(); c.each([&](int i, int64_t) { white[i] = std::clamp(0.5f + gain[i] / 0.0006f, 0.0f, 1.0f); });
    // Heat from below thins the shell, frost and loss at the top feed and eat it, and it flows from where it is thick to where it is thin. Heat gets through thin ice faster, so each of the three steps goes on from the last.
    c.each([&](int i, int64_t) { V3 m = c.mid[i]; warm[i] = under[i] + TIDE_HEAT * float(0.4 + 1.2 * m.z * m.z + 0.35 * m.y * m.y); });
    for (int step = 0; step < 2; step++) {
      c.each([&](int i, int64_t) {
        const float leads = 567 * std::log(SEA_ICE / warmth[i]), h = std::clamp(thick[i], 600.f, 14000.f), rests = std::clamp((h * (1 - FREEBOARD) + bed[i]) / 500, 0.0f, 1.0f); rock[i] = bed[i] > h * FREEBOARD;  // it rests on the floor where the water is shallower than the ice is deep
        spread[i] = rock[i] > 0 ? 0 : SPREAD * std::min(2.0f, h * h / 2e7f) * (1 - 0.97f * rests); keep[i] = h * h / (leads * MELTS); give[i] = gain[i] + (2 * leads / h - warm[i]) * MELTS; thick[i] = h;
      });
      c.close(spread); c.close(thick); c.close(rock); old = thick; c.balance(thick, spread, keep, give);
      c.each([&](int i, int64_t) { thick[i] = std::clamp(thick[i], old[i] / 2, old[i] * 2); }); c.close(thick);
    }
    c.each([&](int i, int64_t) { const float leads = 567 * std::log(SEA_ICE / warmth[i]); thick[i] = std::max(thick[i], 300.0f); pit[i] = thick[i] - leads / (leads / thick[i] + vent[i]); float e, n; c.slope(thick, i, e, n); east[i] = -spread[i] * e / thick[i]; north[i] = -spread[i] * n / thick[i]; });
    // Where the ice of each place came from: what it lost on the way, and the rock it passed.
    c.each([&](int i, int64_t) {
      V3 p = c.mid[i]; double years = 0, lost = 0; double snowed = 0; bool bare = true; wake[i] = 1e9f; stones[i] = 0; relic[i] = 0;
      for (int s = 0; s < 400 && years < 2e6; s++) {
        int j = c.find(p); if (rock[j] > 0) { wake[i] = float(years); break; }
        if (rock[j - 1] + rock[j + 1] + rock[j - c.W] + rock[j + c.W] > 0) stones[i] = std::max(stones[i], float(std::exp(-years / 5e5 - snowed)));
        relic[i] = std::max(relic[i], std::clamp((vent[j] + warm[j]) / LENS - 1, 0.0f, 1.0f) * float(std::exp(-snowed / 4 - years / 1e6)));
        bare = bare && gain[j] < 0; double fast = std::hypot(east[j], north[j]), t = std::min(0.9 * cell / std::max(fast, 1e-3), 1e5); if (bare) lost -= gain[j] * t; else snowed += std::max(0.0f, gain[j]) * t;
        p = unit(p - (Grid::east(p) * east[j] + Grid::north(p) * north[j]) * (t / R)); years += t;
      }
      salt[i] = float(1 - std::exp(-lost / 1500));
    });
    for (F* v : {&salt, &relic, &stones}) for (int pass = 0; pass < 3; pass++) {  // streaks spread a little to the sides on their way
      c.close(*v); old = *v; c.each([&](int i, int64_t) { (*v)[i] = 0.4f * old[i] + 0.15f * (old[i - 1] + old[i + 1] + old[i - c.W] + old[i + c.W]); });
    }
    // A floating shell has no hold on the water, so it fills a pit only as fast as it stretches: 0.03 m a year for each metre, against 0.04 of melting over a vent. Behind rock the water lies open and freezes again: thickness grows as the root of the time.
    c.each([&](int i, int64_t) { if (rock[i] == 0) thick[i] = std::min(std::max(thick[i] - 0.7f * pit[i], 300.0f), std::max(150.0f, std::sqrt(37.5f * wake[i]))); if (round < rounds - 1 && rock[i] == 0) thick[i] = std::max(thick[i], 600.f); });
    // Ice that rests on rock slides off until its foot can hold it: 1 bar of drag lets the surface rise as the root of the way to open water.
    std::vector<int> foot(N, -1), dry; for (int64_t k = 0; k < g.cells; k++) { int i = c.at(k); if (thick[i] * (1 - FREEBOARD) + bed[i] < 0) foot[i] = i; else dry.push_back(i); }
    auto far = [&](int i, int j) { return length(c.mid[i] - c.mid[j]) * R; };
    for (bool more = true; more;) {
      more = false; for (auto [to, from] : c.rim) foot[to] = foot[from];
      std::vector<int> next(dry.size());
#pragma omp parallel for reduction(|| : more)
      for (size_t k = 0; k < dry.size(); k++) { int i = dry[k], best = foot[i]; for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) if (int j = foot[i + b * c.W + a]; j >= 0 && (best < 0 || far(i, j) < far(i, best))) best = j; next[k] = best; more = more || best != foot[i]; }
      for (size_t k = 0; k < dry.size(); k++) foot[dry[k]] = next[k];
    }
    for (int i : dry) {
      const int j = foot[i]; const double way = std::max(0.0, far(i, j) - cell / 2); thick[i] = std::min(thick[i], thick[j] * FREEBOARD + float(std::sqrt(2 * DRAG * way / (917 * G))) - bed[i]); rock[i] = thick[i] < 20; if (rock[i] > 0) thick[i] = 0;
    }
    c.close(rock); c.close(thick); c.close(east); c.close(north);
  }
  }
};
// The shell, seen from far enough for cracks: the same cracks whatever the level of the world.
using Stress = Tensor;
struct Crack { int first, count; float born; };
struct Work { float open = 0, closed = 0, slid = 0, last = 0; };  // m that the sides of a crack have parted, been pressed together and slid; year of the shell when it moved last
struct Cracks { std::vector<Crack> all; std::vector<V3> nodes; std::vector<Work> work; std::vector<Stress> rate, stress; F east, north; };  // nodes: every 4 km, carried along by the ice
float principal(const Stress& s) { return (s.ee + s.nn) / 2 + std::hypot((s.ee - s.nn) / 2, s.en); }

constexpr double GRIP = 1.5e6;      // m: how far the warm flow under the stiff ice can drag a plate along before its stress has built up
constexpr float THROUGH = 5e5f;     // m: a crack this long cuts the whole shell and lets go of both sides
constexpr float HEALS = 6e4f;       // years after which a crack that no longer moves holds again
Cracks crack(const Globe& c, const F& thick, const F& east, const F& north, const F& rock) {
  const Grid& g = c.g; const double R = g.radius, cell = R * M_PI / 2 / c.n, step = 4000 / R; const size_t N = c.size();  // step: an hour's run
  Cracks out; auto& nodes = out.nodes; auto& work = out.work; std::vector<Stress> rate(N, Stress{3e-8f, 0, 0}), steady(N), eased(N), torn(N); F ea = east, no = north;
    Plates plates(c); std::vector<Plates::P3> flow(plates.corner.size()); std::vector<Plates::Law> laws(size_t(g.cells));
  { F share(flow.size()); plates.gather([&](int64_t i, int) { const V3 m = c.mid[c.at(i)], w = Grid::east(m) * east[c.at(i)] + Grid::north(m) * north[c.at(i)]; const double a = c.area[c.at(i)]; return Plates::small(w * a); }, [&](int k, Plates::P3 s) { const float a = 1 / (4 * plates.ground[k]); flow[k] = {s.x * a, s.y * a, s.z * a}; }); plates.v = flow; }
  auto size_of = [](const Stress& e) { return std::max(3e-9f, std::sqrt(e.ee * e.ee + e.nn * e.nn + e.ee * e.nn + e.en * e.en)); };  // 1/year
  const double common = std::cbrt(3e-7 / STIFF) / 3e-7 * 4500, hold = 4 * common / (GRIP * GRIP);
  // The plates move: what is whole stays stiff, what is torn gives way.
  auto move = [&](int most) {
    int steps = 0;
    for (int again = 0; again < 2; again++) {
      c.each([&](int i, int64_t k) { const float e = size_of(rate[i]); const Stress whole = {torn[i].ee, torn[i].nn, torn[i].en}; laws[size_t(k)] = Plates::law(rock[i] > 0.5f ? float(common * 30) : std::cbrt(e / STIFF) / e * std::max(thick[i], 500.f), whole); });
      steps += plates.settle(laws, float(hold), flow, most);
      c.each([&](int i, int64_t k) { const Stress e = plates.strain(plates.v, k); rate[i] = e; });
    }
    c.each([&](int i, int64_t k) {
      const Stress& e = rate[i]; const Plates::Law& l = laws[size_t(k)]; const float h = 1 / std::max(thick[i], 500.f); steady[i] = {(l.a * e.ee + l.d * e.nn + l.e * 2 * e.en) * h, (l.d * e.ee + l.b * e.nn + l.f * 2 * e.en) * h, (l.e * e.ee + l.f * e.nn + l.c * 2 * e.en) * h};
      const int f = int(k / c.n / c.n), y = int(k / c.n % c.n), x = int(k % c.n); V3 w{0, 0, 0}; for (int q : {plates.node(f, x, y), plates.node(f, x + 1, y), plates.node(f, x, y + 1), plates.node(f, x + 1, y + 1)}) w = w + V3{plates.v[q].x, plates.v[q].y, plates.v[q].z} * 0.25;
      ea[i] = float(dot(w, Grid::east(c.mid[i]))); no[i] = float(dot(w, Grid::north(c.mid[i])));
    });
    return steps;
  };
  // Every crack weakens the cells that it runs through, square to itself.
  auto tear = [&](double now) {
    std::fill(torn.begin(), torn.end(), Stress{}); const double wide = 0.75 * cell;
    for (const Crack& q : out.all) {
      const float cut = std::min(1.f, q.count * 4000 / THROUGH); if (cut < 0.3f) continue;
      const int stride = std::max(1, int(cell / 2 / 4000));
      for (int s = q.first; s + stride < q.first + q.count; s += stride) {
        const V3 p = nodes[size_t(s)], d = nodes[size_t(s + stride)] - p; if (length(d) == 0) continue;
        const float hold = cut * float(std::exp(-(now - work[size_t(s)].last) / HEALS)); if (hold < 0.02f) continue; const V3 x = cross(p, unit(d));
        c.around(p, 2 * wide, [&](int i, double m) { const float a = float(dot(x, Grid::east(c.mid[i]))), b = float(dot(x, Grid::north(c.mid[i]))), w = hold * float(std::exp(-m * m / (wide * wide)) * stride * 4000 / (wide * 1.77245)); Stress& t = torn[i]; t.ee += w * a * a; t.nn += w * b * b; t.en += w * a * b; });
      }
    }
  };
  { const double t0 = omp_get_wtime(); const int steps = move(400); printf("  plates begin: %d steps, %.1f s\n", steps, omp_get_wtime() - t0); }
  auto pull = [&](V3 p, int i, double day, double slip, float& tension, V3& along) {  // greatest tension and the direction square to it
    V3 e = Grid::east(p), n = Grid::north(p); double cs = std::cos(slip), sn = std::sin(slip); auto seen = [&](V3 v) { return V3{cs * v.x - sn * v.y, sn * v.x + cs * v.y, v.z}; };
    V3 a = seen(e), b = seen(n), q = seen(p); double cd = std::cos(day), sd = 3 * std::sin(day) + 3 * SLIP;
    auto form = [&](V3 u, V3 v) { return cd * (3 * u.x * v.x - 1.5 * u.y * v.y - 1.5 * u.z * v.z) + sd * (u.x * v.y + u.y * v.x); };
    double w = form(q, q); const Stress& s = steady[i]; double ee = TIDE * (2 * form(a, a) + 3 * w) + s.ee + SWELL, nn = TIDE * (2 * form(b, b) + 3 * w) + s.nn + SWELL, en = TIDE * 2 * form(a, b) + s.en;
    double angle = std::atan2(2 * en, ee - nn) / 2, ce = std::cos(angle), se = std::sin(angle); const Stress& r = eased[i];
    tension = float(((ee + nn) / 2 + std::hypot((ee - nn) / 2, en)) * (1 - std::min(1.0, ce * ce * r.ee + se * se * r.nn + 2 * ce * se * r.en))); along = n * ce - e * se;
  };
  // A crack through the shell takes the tension off its sides, as far away as a tenth of its length.
  auto ease = [&](int first, int count) {
    const double reach = std::max(3.0 * thick[c.find(nodes[size_t(first)])], 0.1 * 4000 * count), wide = std::hypot(reach, cell / 2); const int stride = std::max(1, int(wide / 8000));
    for (int s = first; s + stride < first + count; s += stride) {
      V3 p = nodes[size_t(s)], d = nodes[size_t(s + stride)] - p; if (length(d) == 0) continue;
      V3 across = cross(p, unit(d)); float a = float(dot(across, Grid::east(p))), b = float(dot(across, Grid::north(p)));
      c.around(p, 2 * wide, [&](int i, double m) { float w = float(std::exp(-m * m / (wide * wide)) * stride * 4000 / (wide * 1.77245)); Stress& r = eased[i]; r.ee += w * a * a; r.nn += w * b * b; r.en += w * a * b; });
    }
  };
  for (int epoch = 0; epoch < EPOCHS; epoch++) {
    const double slip = 2 * M_PI * epoch * EPOCH / TURN;
    // Old cracks freeze shut and hold again; all lines move on.
    c.each([&](int i, int64_t) { eased[i].ee *= 0.8f; eased[i].nn *= 0.8f; eased[i].en *= 0.8f; });
#pragma omp parallel for
    for (size_t k = 0; k < nodes.size(); k++) for (int h = 0; h < 4; h++) { V3& p = nodes[k]; int i = c.find(p); p = unit(p + (Grid::east(p) * ea[i] + Grid::north(p) * no[i]) * (EPOCH / 4 / R)); }
    F most(N, 0); auto strength = [&](int64_t k) { return STRENGTH * float(1 + 0.03 * disturbance(77, int(k / c.n / c.n), k % c.n, k / c.n % c.n)); };
    c.each([&](int i, int64_t k) { if (rock[i] > 0.5f) return; for (int d = 0; d < 8; d++) { float t; V3 a; pull(c.mid[i], i, d * M_PI / 4, slip, t, a); most[i] = std::max(most[i], t); } most[i] -= strength(k); });
    std::vector<int64_t> starts; for (int64_t k = 0; k < g.cells; k++) if (most[c.at(k)] > 0) starts.push_back(k);
    std::sort(starts.begin(), starts.end(), [&](int64_t a, int64_t b) { float x = most[c.at(a)], y = most[c.at(b)]; return x != y ? x > y : a < b; });
    for (int64_t k : starts) {
      int i = c.at(k); double day = 0; float t = 0, best = 0; V3 along, way{};
      for (int d = 0; d < 8; d++) { pull(g.point(k), i, d * M_PI / 4, slip, t, along); if (t > best) best = t, day = d * M_PI / 4, way = along; }
      if (best < strength(k)) continue;
      std::vector<V3> path[2];
      for (int side = 0; side < 2; side++) {
        V3 p = g.point(k), last = way * (side ? -1 : 1); double clock = day; int rest = 0;
        for (int s = 0; s < 900 && rest < 19; s++, clock += 2 * M_PI / 19) {
          int j = c.find(p); if (rock[j] > 0.5f) break;
          pull(p, j, clock, slip, t, along);
          if (t < RUNS) { rest++; continue; }  // it waits for the next tide
          rest = 0; if (dot(along, last) < 0) along = along * -1; if (dot(along, last) < 0.3) along = last;
          p = unit(p + along * step); last = unit(along - p * dot(along, p)); path[side].push_back(p);
        }
      }
      if (path[0].size() + path[1].size() < 8) { for (int s : {-1, 1}) nodes.push_back(unit(g.point(k) + way * (s * step))); ease(int(nodes.size()) - 2, 2); nodes.resize(nodes.size() - 2); continue; }
      Crack q{int(nodes.size()), 0, float(epoch)}; for (size_t s = path[1].size(); s--;) nodes.push_back(path[1][s]); nodes.push_back(g.point(k)); for (V3 p : path[0]) nodes.push_back(p);
      q.count = int(nodes.size()) - q.first; out.all.push_back(q); ease(q.first, q.count);
    }
    // The cracks of this time let the plates move, and the plates open, close and shift the cracks.
    const double now = (epoch + 1) * EPOCH; work.resize(nodes.size(), {0, 0, 0, float(now)}); tear(now); const double t0 = omp_get_wtime(); const int steps = move(50); const double settled = omp_get_wtime() - t0; double most_open = 0, most_closed = 0;
#pragma omp parallel for schedule(dynamic, 256) reduction(max : most_open, most_closed)
    for (size_t k = 0; k < out.all.size(); k++) {
      const Crack& q = out.all[k]; const float cut = std::min(1.f, q.count * 4000 / THROUGH); if (cut < 0.3f) continue;
      for (int s = q.first; s < q.first + q.count; s++) {
        const V3 p = nodes[size_t(s)], d = nodes[size_t(std::min(s + 1, q.first + q.count - 1))] - nodes[size_t(std::max(s - 1, q.first))]; if (length(d) == 0) continue;
        const int i = c.find(p); const V3 u = unit(d), x = cross(p, u), e = Grid::east(p), o = Grid::north(p); const double xe = dot(x, e), xn = dot(x, o), ue = dot(u, e), un = dot(u, o); const Stress &t = torn[i], &r = rate[i]; Work& w = work[size_t(s)];
        const double all = xe * xe * t.ee + xn * xn * t.nn + 2 * xe * xn * t.en; if (all <= 0) continue;
        const double own = std::min(1.0, cut * std::exp(-(now - w.last) / HEALS) / all) * cell * 1.33 * EPOCH;  // its share of what the cell gives way, in m
        const double part = (xe * xe * r.ee + xn * xn * r.nn + 2 * xe * xn * r.en) * own, slide = 2 * (xe * ue * r.ee + xn * un * r.nn + (xe * un + xn * ue) * r.en) * own;
        (part > 0 ? w.open : w.closed) += float(std::fabs(part)); w.slid += float(slide); if (std::fabs(part) + std::fabs(slide) > 60) w.last = float(now); most_open = std::max(most_open, double(w.open)); most_closed = std::max(most_closed, double(w.closed));
      }
    }
    if (epoch % 4 == 3) printf("  year %.0f: %zu cracks, plates settled in %d steps and %.1f s, opened up to %.1f km, closed up to %.1f km\n", now, out.all.size(), steps, settled, most_open / 1e3, most_closed / 1e3);
  }
  out.rate = rate; out.stress = steady; out.east = ea; out.north = no; return out;
}
}  // namespace

void glacia(World& world) {
  const auto begin = std::chrono::steady_clock::now(); auto took = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count(); };
  setvbuf(stdout, nullptr, _IOLBF, 0);
  const Globe c(world.grid.planet, world.grid.level); const Grid& g = c.g; const double R = g.radius, cell = R * M_PI / 2 / c.n; const size_t N = c.size();
  auto save = [&](const char* name, const F& v) { auto f = world.field(name); c.each([&](int i, int64_t k) { f[size_t(k)] = v[i]; }); };

  // 1. Rock floor, height above the water level.
  const Floor floor = grow_floor(g.planet); const Globe near(g.planet, 1), sea(g.planet, 2); const F water = warm_water(sea, floor);
  std::optional<Shell> wide; if (g.level > 1) wide.emplace(near, floor, sea, water, nullptr), wide->settle(5), printf("wide cells settled, shell %.0f m on average. %.1f s\n", wide->mean(wide->thick), took());
  Shell shell(c, floor, sea, water, wide ? &*wide : nullptr); wide.reset();
  auto& [c_, R_, cell_, shift, base, bed, vent, under, warmth, gain, damp, source, keep, spread, thick, give, east, north, salt, wake, stones, rock, pit, relic, warm, white, tall, wind_e, wind_n, flux_e, flux_n, old] = shell;
  int near_top = 0, over = 0; for (auto& v : floor.volcanoes) { float top = base[c.find(v.at)] - shift + v.height - 350 * std::sqrt(v.age); near_top += top > -4000; over += top > 500; }
  printf("floor: %d columns began, %zu are hot, %zu volcanoes, %d reach the shell, %d the light. %.1f s\n", floor.columns, floor.hot.size(), floor.volcanoes.size(), near_top, over, took());

  shell.settle(g.level > 1 ? 1 : 5); double islands = shell.mean(rock); F top(N);
  printf("level %d: rock on %.3f%% of the planet, shell %.0f m on average. %.1f s\n", g.level, 100 * islands, shell.mean(thick), took());

  // 4. Cracks.
  const int far = std::min(g.level, 1); F th = thick, ea = east, no = north, ro = rock;
  std::optional<Globe> held; const Globe* w = &c; for (int l = g.level - 1; l >= far; l--) { Globe q(g.planet, l); th = w->coarser(q, th); ea = w->coarser(q, ea); no = w->coarser(q, no); ro = w->coarser(q, ro); held.emplace(std::move(q)); w = &*held; }
  const Cracks cracks = crack(*w, th, ea, no, ro);
  auto from = [&](const auto& v, int i) { return v[w->find(c.mid[i])]; };  // what the plates know at a cell
  int longest = 0; for (auto& q : cracks.all) longest = std::max(longest, q.count);
  printf("  %zu cracks, %.1f million km, the longest %d km. %.1f s\n", cracks.all.size(), cracks.nodes.size() * 4e-6, longest * 4, took());

  // 5. The surface. A ridge grows for 10,000 years; then snow buries it or the dry wind takes it away.
  F line(N, 0), line_e(N, 0), line_n(N, 0), line_way(N, 0), line_wide(N, 0), age(N, EPOCHS * EPOCH), cause(N), snow(N, 0), belt(N, 0), belt_way(N, 0), band(N, 0), band_age(N, 1e9f), stain(N, 0), swept(N, 0), rank(N, 0), crevasse(N, 0), split(N, 0), loose(N, 0), grain(N, 0), chaos(N, 0), kind(N);
  std::ofstream lines(world.path("lines"), std::ios::binary);  // each piece of a line that still shows: where it is, its crack, height, width, dirt
  for (auto& q : cracks.all) {
    const float now = EPOCHS * EPOCH, years = now - q.born * EPOCH, reach = float(q.count) * 4000;
    for (int s = q.first; s + 1 < q.first + q.count; s++) {
      V3 a = cracks.nodes[size_t(s)], b = cracks.nodes[size_t(s) + 1], d = b - a; double len = length(d) * R; if (len == 0 || len > 60000) continue;
      const int i0 = c.find(a); if (rock[i0] > 0) continue; V3 u = unit(d), x = cross(a, u);
      const float ends = float(std::min(1.0, 0.2 + std::min(s - q.first, q.first + q.count - 1 - s) * 4000.0 / (reach * 0.15))), bury = gain[i0] > 0 ? gain[i0] : -0.3f * gain[i0];
      const float grown = 150 * (1 - std::exp(-years / 10000)) * std::min(1.0f, reach / 1.2e6f), left = grown * ends - bury * std::max(0.0f, years - 10000);
      // Where the plates part, new ice fills the gap from the middle: the youngest and thinnest lies there. Where they are pressed together the shell folds, as wide as it takes to shorten it by a tenth, and piles up in a belt.
      const Work& done = cracks.work[size_t(s)]; const float open = std::min(done.open * ends, 60000.0f), closed = done.closed * ends;
      if (open > 600 || closed > 250) {
        const float half = std::clamp(5 * closed, 6000.0f, 60000.0f); const int parts = 1 + int(len / cell * 1.5), sides = int(std::max(open / 2, closed > 250 ? half : 0.f) / cell) + 1;
        for (int m = 0; m < parts; m++) for (int k = -sides; k <= sides; k++) {
          const int i = c.find(unit(a + d * ((m + 0.5) / parts) + x * (k * cell / R))); if (rock[i] > 0) continue; const float off = float(std::fabs(dot(a - c.mid[i], x)) * R);
          if (closed > 250) { const float t = std::clamp(1 - off / half, 0.0f, 1.0f), much = t * t * (3 - 2 * t) * std::min(1.0f, closed / (0.2f * half)); if (much > belt[i]) { belt[i] = much; V3 e = Grid::east(c.mid[i]), n = Grid::north(c.mid[i]); belt_way[i] = float(std::fmod(std::atan2(dot(u, n), dot(u, e)) * 180 / M_PI + 360, 180.0)); } tall[i] = std::max(tall[i], 0.5f * std::min(1.0f, closed / 12000) * thick[i] * FREEBOARD * 1.5f * t * t * (3 - 2 * t)); }
          const float share = std::clamp((open / 2 + float(cell) / 2 - off) / float(cell), 0.0f, std::min(1.0f, open / float(cell)));
          if (open > 600 && share > band[i]) { band[i] = share; if (share > 0.5f) band_age[i] = std::max(500.0f, years * std::min(1.0f, 2 * off / open)); }
        }
      }
      if (left < 5 && open < 1000) continue;
      const float ridge = wide_of(std::max(left, 0.0f)), wide = ridge + open;
      // Brine comes up where the sides of a crack move: when plates part, press and slide, and each day when the tide opens it and shuts it. A long crack gives way more to the tide and works longer. After that frost and snow cover the stain.
      const float worked = std::min(1.0f, (done.open + done.closed + 0.5f * std::fabs(done.slid)) / 2500), tide = std::pow(std::min(1.0f, reach / 3.5e6f), 1.5f), idle = std::max(0.0f, now - std::max(done.last, q.born * float(EPOCH) + 20000 + 120000 * tide));
      const float dirt = ends * std::min(1.0f, 0.8f * tide * std::min(1.0f, years / 10000) + 0.9f * worked) * std::exp(-idle * (std::max(0.0f, gain[i0]) / 6 + 1 / 40000.0f));
      const float piece[] = {float(a.x), float(a.y), float(a.z), float(b.x), float(b.y), float(b.z), float(&q - cracks.all.data()), reach, std::max(left, 0.0f), wide, dirt}; lines.write(reinterpret_cast<const char*>(piece), sizeof piece);
      const int parts = 1 + int(len / cell * 1.5), sides = int((wide / 2 + 4000) / cell);
      for (int m = 0; m < parts; m++) for (int k = -sides; k <= sides; k++) {
        V3 p = unit(a + d * ((m + 0.5) / parts) + x * (k * cell / R)); int i = c.find(p); if (rock[i] > 0) continue;
        double off = dot(a - c.mid[i], x) * R, share = std::clamp((wide / 2 + cell / 2 - std::fabs(off)) / std::min(double(wide), cell), 0.0, std::min(1.0, wide / cell)), stained = std::clamp((wide / 2 + 4000 + cell / 2 - std::fabs(off)) / std::min(wide + 8000.0, cell), 0.0, std::min(1.0, (wide + 8000) / cell));
        stain[i] = std::max(stain[i], dirt * float(stained)); if (open > 1000 && share > 0.5) age[i] = std::min(age[i], years / 2);
        if (k) continue;
        tall[i] = std::max(tall[i], std::max(left, 0.0f) * seen(float(off), ridge, float(cell))); swept[i] = std::max(swept[i], float(share) * std::min(1.0f, left / 60));
        if (left > 5 && grown > rank[i]) {  // where two share a cell the greater crack is kept all along, so its line never jumps
          rank[i] = grown; V3 e = Grid::east(c.mid[i]), n = Grid::north(c.mid[i]); V3 to = x * off; double way = std::atan2(dot(u, n), dot(u, e)) * 180 / M_PI; line[i] = left; line_e[i] = float(dot(to, e)); line_n[i] = float(dot(to, n)); line_wide[i] = wide; line_way[i] = float(way < 0 ? way + 180 : way); }
      }
    }
  }
  c.each([&](int i, int64_t) {  // young ice in the bands: its thickness grows as the root of its age
    if (rock[i] > 0 || band[i] <= 0) return;
    const float young = std::min(thick[i], std::sqrt(37.5f * std::max(band_age[i], 500.0f))); thick[i] += (young - thick[i]) * std::min(1.0f, band[i] * 1.2f); if (band[i] > 0.5f) age[i] = std::min(age[i], band_age[i]);
  });
  { const F before = gain; c.each([&](int i, int64_t) { gain[i] = FROST * (damp[i] - source[i]); }); shell.drift(); c.each([&](int i, int64_t) { gain[i] = 0.5f * (gain[i] + before[i]); }); }  // the wind over the land as the plates have left it
  c.each([&](int i, int64_t) {
    const bool land = rock[i] > 0; const Stress t = from(cracks.stress, i); const float tension = principal(t) + 6 * TIDE;
    top[i] = shell.high(i); cause[i] = land ? 2 : 18; kind[i] = land ? 2 : gain[i] < 0 ? 19 : 18;
    snow[i] = std::clamp(gain[i] * std::min({3e4f, land ? 1e9f : wake[i], band[i] > 0.5f ? band_age[i] : 1e9f}), 0.0f, 60.0f) * std::pow(1 - 0.95f * std::clamp(swept[i], 0.0f, 1.0f), 4.0f);
    if (land) { thick[i] = 0; salt[i] = 0; return; }
    if (tension > 1e5f) crevasse[i] = std::min(60.0f, 2 * tension / (917 * float(G))), split[i] = std::fmod(float(std::atan2(2 * t.en, t.ee - t.nn) * 90 / M_PI) + 270, 180.0f);
    const float broken = std::clamp((vent[i] + warm[i]) / LENS - 1, 0.0f, 1.0f); if (broken > 0.5f || wake[i] < 6e4f) cause[i] = 19, age[i] = std::min({age[i], wake[i] + 10, broken > 0.5f ? 3000.0f : 1e9f});
    stain[i] = std::max(stain[i], 0.6f * relic[i]); snow[i] *= 1 - 0.95f * broken; chaos[i] = relic[i];
    top[i] += tall[i]; thick[i] += tall[i];
    if (gain[i] < 0) loose[i] = 0.15f * stones[i], grain[i] = 5;
    // Over warm water the shell is thin and full of pockets of brine, which its slow stirring brings up: old spots, one beside the other, darken the whole region.
    const float seeps = std::clamp((warm[i] + vent[i] - 0.032f) / 0.030f, 0.0f, 1.0f); salt[i] = std::max({salt[i] * 0.7f, stain[i], 0.7f * seeps * seeps * (3 - 2 * seeps)}); });
  // Ridges run across the way in which the shell is squeezed.
  F strike(N, 0); c.each([&](int i, int64_t) { const Stress e = from(cracks.rate, i); strike[i] = belt[i] > 0.1f ? belt_way[i] : float(std::fmod(std::atan2(2 * e.en, e.ee - e.nn) * 90 / M_PI + 180, 180.0)); });
  // What stands in the way of the wind keeps a tail of snow behind it, up to 300 km long, and is swept bare in front.
  F lee(N, 0);
  c.each([&](int i, int64_t) {
    if (rock[i] > 0) return;
    V3 p = c.mid[i]; const double hop = 0.7 * cell; float best = 0;
    for (double way = hop; way < 3e5; way += hop) { const int at = c.find(p); const double u = wind_e[at], v = wind_n[at], k = hop / R / std::max(1.0, std::hypot(u, v)); p = unit(p - (Grid::east(p) * u + Grid::north(p) * v) * k); const int j = c.find(p); const float over = (tall[j] + (rock[j] > 0 ? 400.f : 0.f)) - tall[i]; best = std::max(best, std::clamp(over / 120, 0.0f, 1.0f) * float(1 - way / 3e5)); }
    lee[i] = best;
  });
  c.each([&](int i, int64_t) { if (rock[i] == 0) snow[i] = std::min(60.0f, snow[i] + 14 * lee[i] * (1 - std::clamp(tall[i] / 120, 0.0f, 1.0f))); });
  c.each([&](int i, int64_t) { age[i] = std::log2(std::max(age[i], 1.0f)); top[i] -= thick[i]; });
  save("ground", top); save("ice", thick); save("ground_start", bed); save("warmth", warmth); save("snow", snow); save("ice_flow_e", east); save("ice_flow_n", north); save("rock", kind); save("cause", cause); save("surface_age", age); save("gain", gain); save("sulphur", salt); save("loose", loose); save("grain", grain); save("crevasse", crevasse); save("crevasse_direction", split);
  save("line_height", line); save("line_e", line_e); save("line_n", line_n); save("line_width", line_wide); save("chaos", chaos); save("heat", warm); save("belt", belt); save("strike", strike); save("band", band); save("lee", lee); save("crack_direction", line_way);
  double fastest = 0, bands = 0, belts = 0, broke = 0; for (int64_t k = 0; k < g.cells; k++) { int i = c.at(k); fastest = std::max(fastest, double(std::hypot(east[i], north[i]))); bands += band[i] > 0.5f; belts += belt[i] > 0.3f; broke += chaos[i] > 0.3f; }
  printf("  flow up to %.1f m/year, loss %.1f mm/year at most, gain %.1f at most, balance of both %.3f mm/year, bands in %.1f%% of the cells, belts of ridges in %.1f%%, broken %.1f%%. %.1f s\n", fastest, -1e3 * *std::min_element(gain.begin(), gain.end()), 1e3 * *std::max_element(gain.begin(), gain.end()), 1e3 * shell.mean(gain), 100 * bands / g.cells, 100 * belts / g.cells, 100 * broke / g.cells, took());
}
}  // namespace cw

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  cw::World world(argv[1], cw::GLACIA, atoi(argv[2])); cw::glacia(world);
}
