// The life of one volcanic island in deep water, on a square of N x N cells. Nothing here is drawn from a noise pattern: the outline comes from lava flows, the valleys from its rain, the reef from its first shore.
//   shield: thousands of flows from the cracks of the top run down and pile up.  collapse: a flank slides into the sea and leaves a wall.
//   water: streams cut with the rain that the wind brings, most on the side it comes from; slopes steeper than rock can stand slide.
//   sinking: the plate cools, the sea climbs into the valleys.  waves: cut a cliff where no reef breaks them.  coral: stands on the shore of its first days and grows up as the rock goes down.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <queue>
#include <vector>
#include "../state/sphere.hpp"
#include "river_rules.hpp"
namespace cw::island {
struct Vent { double x, y, top, slope, age; uint64_t seed; };  // m east and north of the middle; m over the sea when its last great flows ended; mean slope of the shield; million years since then
struct Life {
  uint64_t seed; std::vector<Vent> vents;  // the oldest first
  double wind_e, wind_n, rain;             // where the wind blows to; m of rain a year at sea
  bool reef; double cell; int n;           // n x n cells of that size
};
inline double sunk(double age) { return 345 * (std::sqrt(25 + age) - 5); }  // m that a plate warmed by the plume goes down in so many million years
struct Land { std::vector<float> h, edge, shore, wet, rain, lava; float pass[3][2]; double reach; };  // m over the sea; m outside the reef's edge; m inside the shore of the mountain; size of the stream, 0 to 1; m of rain a year; how young the lava is, 0 to 1; ways to the three great mouths
inline double part(uint64_t seed, int64_t a, int64_t b = 0) { return .5 * (disturbance(seed, 5, a, b) + 1); }
inline double sq(double x) { return x * x; }
inline double ease(double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0., 1.); return x * x * (3 - 2 * x); }
constexpr int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

// Distance in m from every cell to the line where `in` changes; positive outside. Each cell hands on the point of the line that is nearest to it, so that the lines of equal distance are round.
inline std::vector<float> distance(const std::vector<float>& level, int n, double cell) {  // level > 0 is inside; the line is placed between the cells
  std::vector<float> d(level.size(), 1e9f), px(level.size()), py(level.size()); const auto at = [&](int x, int y) { return size_t(y) * size_t(n) + size_t(x); };
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) for (int k = 0; k < 8; k += 2) { const int a = x + DX[k], b = y + DY[k]; if (a < 0 || b < 0 || a >= n || b >= n) continue; const float p = level[at(x, y)], q = level[at(a, b)]; if ((p > 0) != (q > 0)) if (const float t = p / (p - q); t < d[at(x, y)]) d[at(x, y)] = t, px[at(x, y)] = float(x) + t * float(DX[k]), py[at(x, y)] = float(y) + t * float(DY[k]); }
  for (int s = 0; s < 4; s++) for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { const int x = s & 1 ? n - 1 - i : i, y = s & 2 ? n - 1 - j : j, v = s & 1 ? 1 : -1, w = s & 2 ? 1 : -1; const size_t p = at(x, y);
        const auto look = [&](int a, int b) { if (a < 0 || b < 0 || a >= n || b >= n) return; const size_t q = at(a, b); if (d[q] > 1e8f) return; if (const float far = std::hypot(px[q] - float(x), py[q] - float(y)); far < d[p]) d[p] = far, px[p] = px[q], py[p] = py[q]; }; look(x + v, y); look(x, y + w); look(x + v, y + w); look(x - v, y + w); }
  for (size_t k = 0; k < d.size(); k++) d[k] *= float(level[k] > 0 ? -cell : cell);
  return d;
}

inline Land live(const Life& q) {
  const int n = q.n; const size_t cells = size_t(n) * size_t(n); const double c = q.cell; Land o; o.h.assign(cells, -9000); o.wet.assign(cells, 0); o.lava.assign(cells, 0); std::vector<float>& h = o.h; const auto at = [&](int x, int y) { return size_t(y) * size_t(n) + size_t(x); };
  std::vector<float> coral(cells, -9000), quiet(cells, 1e9f);  // the time, in million years before today, when lava last came here
  // 1. A shield: a core as steep as such lava stands, then the rest of its flows, one after the other.
  const auto erupt = [&](const Vent& q) {
  const auto by = [&](int64_t k, int64_t i = 0) { return part(q.seed, k, i); }; const double mx = .5 * (n - 1) + q.x / c, my = .5 * (n - 1) + q.y / c;
  const double shore = q.top / q.slope; double arm[3], strong[3]; const double first = 2 * M_PI * by(1); for (int k = 0; k < 3; k++) arm[k] = first + (k == 0 ? 0 : k == 1 ? M_PI * (.72 + .4 * by(2)) : M_PI * (1.45 + .25 * by(3))), strong[k] = (k == 2 ? .45 : 1) * (.55 + .45 * by(4, k));
  // Lava comes up along cracks that run out from the top, bend, and lie lower and lower. Round each point of a crack the ground falls away evenly: so each crack makes a rounded lobe, and bays stay between them.
  std::vector<std::array<double, 3>> crest; for (int k = 0; k < 3; k++) { const double far = shore * (.45 + .75 * strong[k]) * (k == 2 ? .6 : 1), low = .16 + .22 * by(5, k); double x = 0, y = 0, way = arm[k]; for (int s = 0; s <= 24; s++) { const double t = s / 24.; crest.push_back({x, y, q.top * (1 - (1 - low) * std::pow(t, .8)) * .86}); way += .10 * disturbance(q.seed, 6, 16 + k, s / 4) + .05 * disturbance(q.seed, 6, 12 + k, 900 + s); x += far / 24 * std::cos(way), y += far / 24 * std::sin(way); } }
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const double u = (x - mx) * c, v = (y - my) * c; double high = -1e9; for (const auto& p : crest) high = std::max(high, p[2] - q.slope * std::sqrt(sq(u - p[0]) + sq(v - p[1]) + sq(.02 * shore)));
      const float z = float((high > 0 ? high : high * 1.6) - 8); if (z > h[at(x, y)]) { h[at(x, y)] = z; if (high > 0) quiet[at(x, y)] = float(q.age), o.lava[at(x, y)] = .3f; } }
  // A flow is a tongue some hundred metres wide. It follows the slope under its whole width, keeps some of its way, slows and thickens where it is flat, and ends when its melt is spent; the next one goes round it.
  const auto tilt = [&](double x, double y, double wide, double& gx, double& gy) { const auto z = [&](double a, double b) { a = std::clamp(a, 0., n - 1.001), b = std::clamp(b, 0., n - 1.001); const int i = int(a), j = int(b); const double u = a - i, v = b - j; return (h[at(i, j)] * (1 - u) + h[at(i + 1, j)] * u) * (1 - v) + (h[at(i, j + 1)] * (1 - u) + h[at(i + 1, j + 1)] * u) * v; };
    gx = (z(x + wide, y) - z(x - wide, y) + .5 * (z(x + wide, y + wide) - z(x - wide, y + wide) + z(x + wide, y - wide) - z(x - wide, y - wide))) / (4 * wide * c), gy = (z(x, y + wide) - z(x, y - wide) + .5 * (z(x + wide, y + wide) - z(x + wide, y - wide) + z(x - wide, y + wide) - z(x - wide, y - wide))) / (4 * wide * c); };
  const int flows = 2600; for (int f = 0; f < flows; f++) {
    double pick = by(10, f) * (strong[0] + strong[1] + strong[2]); int k = 0; while (k < 2 && pick > strong[k]) pick -= strong[k++]; const auto& from = crest[size_t(25 * k + int(24.9 * std::pow(by(11, f), 1.4)))]; const double side = shore * .05 * disturbance(q.seed, 6, 12, f), turn = 2 * M_PI * by(12, f); const bool great = f % 37 == 5;  // now and then a crack stays open for years, and its lava builds a delta into the sea
    double x = mx + (from[0] + side * std::cos(turn)) / c, y = my + (from[1] + side * std::sin(turn)) / c, vx = 0, vy = 0; const double size = by(13, f), wide = std::max(1.1, (.012 + .03 * size * size) * (great ? 2.4 : 1) * shore / c), full = (2 + q.top / 330) * (.5 + size) * (great ? 3 : 1); double melt = shore * (.25 + 1.5 * std::pow(by(15, f), 2)) * (great ? 1.8 : 1); const float young = float(f + 1) / float(flows); const int reach = int(std::ceil(1.9 * wide));
    for (int s = 0; s < 6 * n && melt > 0 && x > 3 && y > 3 && x < n - 4 && y < n - 4; s++) {
      double gx, gy; tilt(x, y, wide, gx, gy); const double fall = std::hypot(gx, gy), go = std::min(1., 12 * fall); vx = .72 * vx - .28 * gx / (fall + 1e-6) + .16 * disturbance(q.seed, 7, f, s), vy = .72 * vy - .28 * gy / (fall + 1e-6) + .16 * disturbance(q.seed, 8, f, s); const double pace = std::hypot(vx, vy) + 1e-6, stride = .8 * wide; x += vx / pace * stride * (.35 + .65 * go), y += vy / pace * stride * (.35 + .65 * go);
      if (x < 1 || y < 1 || x >= n - 1 || y >= n - 1) break;
      const bool sea = h[at(int(x), int(y))] < 0; const double lay = full * std::clamp(.10 / (fall + .01), .5, 2.2) * (sea ? 2.2 : 1) * .5; melt -= stride * c * (sea ? great ? 1.5 : 4 : 1);
      for (int j = -reach; j <= reach; j++) for (int i = -reach; i <= reach; i++) { const int a = int(x + .5) + i, b = int(y + .5) + j; if (a < 1 || b < 1 || a >= n - 1 || b >= n - 1) continue; const double r = std::hypot(a - x, b - y) / wide, w = r < .8 ? 1 : 1 - ease(.8, 1.9, r); if (w <= 0) continue; h[at(a, b)] += float(lay * w); if (w > .5) o.lava[at(a, b)] = young, quiet[at(a, b)] = float(q.age); }
    }
  }
  // 2. The top sinks in when the chamber below it empties; a flank between two cracks slides.
  { const double wide = std::min(.12 * shore, 1500 + 1500 * by(20)), deep = std::min(.12 * q.top, 90 + 260 * by(21)); if (q.top > 500) for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const double r = std::hypot((x - mx) * c * (.85 + .3 * by(22)), (y - my) * c); h[at(x, y)] -= float(deep * (1 - ease(.8, 1.05, r / wide))); } }
  };
  struct Slide { const Vent* from; int k; double at; };
  const auto slide = [&](const Vent& q, int s) { const auto by = [&](int64_t k, int64_t i = 0) { return part(q.seed, k, i); }; const double shore = q.top / q.slope, mx = .5 * (n - 1) + q.x / c, my = .5 * (n - 1) + q.y / c, first = 2 * M_PI * by(1); const double arm[3] = {first, first + M_PI * (.72 + .4 * by(2)), first + M_PI * (1.45 + .25 * by(3))};
    const int k = int(3 * by(24, s)) % 3; const double to = arm[k] + .5 * std::remainder(arm[(k + 1) % 3] - arm[k], 2 * M_PI) + .3 * disturbance(q.seed, 6, 25, s), head = shore * (.12 + .3 * by(26, s)), half = .24 + .3 * by(27, s), floor = q.top * (.10 + .16 * by(28, s));
    for (int k = -2; k <= 2; k++) { const int x = int(mx + 1.35 * shore / c * std::cos(to + .5 * k * half)), y = int(my + 1.35 * shore / c * std::sin(to + .5 * k * half)); if (x < 0 || y < 0 || x >= n || y >= n || h[at(x, y)] > -150) return; }  // it needs the deep sea before it
    const double broad = (.26 + .26 * by(27, s)) * shore;  // a horseshoe: round at its head, open to the sea, with a ragged edge
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const double u = (x - mx) * c, v = (y - my) * c, out = u * std::cos(to) + v * std::sin(to) - head, side = v * std::cos(to) - u * std::sin(to); if (out < -.2 * broad || out > 1.4 * shore) continue; const double wide = broad * (1 + .25 * out / shore), off = std::hypot(side, std::max(0., broad - out)) / wide + .07 * std::sin(out / (.19 * shore) + 6 * by(29, s)) + .05 * std::sin(out / (.071 * shore) + 9 * by(30, s)); if (off > 1.4) continue;
      const double wall = ease(1.3, 1., off), low = floor * (1 - out / ((.5 + .25 * by(31, s)) * shore)); const size_t p = at(x, y); const double lost = (h[p] - low) * wall * ease(1.4 * shore, 1.2 * shore, out); if (lost > 0) h[p] -= float(lost); if (lost > 25) quiet[p] = float(q.age * .5), coral[p] = -9000; } };
  // 3. Rain, streams, slopes, the sinking and the sea, step by step.
  const double begin = q.vents.front().age, active = std::min(begin, 9.); const int steps = int(std::clamp(active * 24, 2., 130.)); const double dt = active * 1e6 / steps;  // after 9 million years little rock is left over the water
  std::vector<float> rain(cells, 1); std::vector<Slide> slides; for (const Vent& v : q.vents) for (int k = 0, m = v.top < 700 ? 0 : int(2.6 * part(v.seed, 23)); k < m; k++) slides.push_back({&v, k, v.age * (1 - .5 * part(v.seed, 30, k))}); size_t born = 0; std::vector<int32_t> down(cells), order; std::vector<double> gather(cells); std::vector<float> worn(cells); std::vector<char> seen(cells); const double strength = std::hypot(q.wind_e, q.wind_n) + 1e-9, we = q.wind_e / strength, wn = q.wind_n / strength;
  const auto rains = [&] { double most = 1; for (float v : h) most = std::max(most, double(v)); const int far = std::max(2, int(3000 / c)); for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const auto z = [&](int s) { const int a = std::clamp(int(std::lround(x + we * s)), 0, n - 1), b = std::clamp(int(std::lround(y + wn * s)), 0, n - 1); return std::max(0.f, h[at(a, b)]); };
      const double lift = (z(far) - z(-far)) / (2 * far * c), up = std::max(0., double(h[at(x, y)])); double hidden = 0; for (int s = 2 * far; s <= 8 * far; s += far) hidden = std::max(hidden, z(-s) - up); rain[at(x, y)] = float(std::clamp(q.rain * (1 + 9 * std::max(0., lift) + up / 2500) * (1 - .8 * ease(100, 1300, hidden)) * (1 - .6 * ease(2300, 3400, up)), .15 * q.rain, 9.)); } };
  const auto route = [&] { std::fill(seen.begin(), seen.end(), 0); order.clear(); std::priority_queue<std::pair<float, int32_t>, std::vector<std::pair<float, int32_t>>, std::greater<>> next;
    for (size_t p = 0; p < cells; p++) { const int x = int(p % size_t(n)), y = int(p / size_t(n)); down[p] = -1; if (h[p] > 0 && x && y && x < n - 1 && y < n - 1) continue; seen[p] = 1; for (int e = 0; e < 8; e++) { const int a = x + DX[e], b = y + DY[e]; if (a >= 0 && b >= 0 && a < n && b < n && h[at(a, b)] > 0) { next.push({0.f, int32_t(p)}); break; } } }
    while (!next.empty()) { const auto [z, p] = next.top(); next.pop(); if (h[size_t(p)] > 0) order.push_back(p); const int x = p % n, y = p / n; for (int e = 0; e < 8; e++) { const int a = x + DX[e], b = y + DY[e]; if (a < 0 || b < 0 || a >= n || b >= n || seen[at(a, b)]) continue; const size_t g = at(a, b); seen[g] = 1; down[g] = p; h[g] = std::max(h[g], z + .02f); next.push({h[g] + float(.9 * c * .01 * part(q.seed, 900, int64_t(g))), int32_t(g)}); } } };
  // Water takes the steepest way. On open slopes, where it is a film, it runs down the true slope: of the two cells beside that way now one gets it, now the other.
  const auto steepest = [&](int64_t turn) { for (int32_t p : order) { const int x = p % n, y = p / n; if (!x || !y || x == n - 1 || y == n - 1) continue; const auto z = [&](int e) { return std::max(0.f, h[at(x + DX[e & 7], y + DY[e & 7])]); }; const double here = h[size_t(p)]; double most = 0; int best = -1; for (int e = 0; e < 8; e++) if (const double s = (here - z(e)) / (e & 1 ? M_SQRT2 : 1); s > most) most = s, best = e; if (best < 0) continue;
      if (gather[size_t(p)] < 1.5e6) { const double gx = z(0) - z(4) + .5 * (z(1) + z(7) - z(3) - z(5)), gy = z(2) - z(6) + .5 * (z(1) + z(3) - z(5) - z(7)), way = std::atan2(-gy, -gx) / (M_PI / 4) + 8; const int e = int(way), one = e & 7, two = (e + 1) & 7, pick = part(q.seed, 901 + turn, p) < way - e ? two : one; if (z(pick) < here) best = pick; }
      down[size_t(p)] = int32_t(at(x + DX[best], y + DY[best])); } std::sort(order.begin(), order.end(), [&](int32_t a, int32_t b) { return h[size_t(a)] != h[size_t(b)] ? h[size_t(a)] < h[size_t(b)] : a < b; }); };

  // Some lavas are dense and stand, others are cinders and rotten: the great valleys go where the rock is weak. The rules of the rivers: river_rules.hpp.
  std::vector<float> hard(cells); { const auto patch = [&](double x, double y, int64_t k) { const double i = std::floor(x), j = std::floor(y), u = ease(0, 1, x - i), v = ease(0, 1, y - j); const auto z = [&](int a, int b) { return disturbance(q.seed, 7, k, int64_t(i + a) * 65537 + int64_t(j + b)); }; return (z(0, 0) * (1 - u) + z(1, 0) * u) * (1 - v) + (z(0, 1) * (1 - u) + z(1, 1) * u) * v; };
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const double u = x * c, v = y * c; hard[at(x, y)] = float(std::clamp(.92 + .42 * patch(u / 7400, v / 7400, 1) + .26 * patch(u / 2300 + .37, v / 2300 + .71, 2), .3, 1.25)); } }
  for (int s = 0; s < steps; s++) {
    const double before = begin - active * s / steps, now = before - active / steps;
    bool grown = false; while (born < q.vents.size() && (q.vents[born].age >= now || s == steps - 1)) erupt(q.vents[born++]), grown = true; for (Slide& w : slides) if (w.from && before <= w.at && w.from < q.vents.data() + born) slide(*w.from, w.k), w.from = nullptr, grown = true;
    if (grown || s % 6 == 5) rains(); route(); steepest(s); for (int32_t p : order) gather[size_t(p)] = c * c * rain[size_t(p)] * (.06 + .6 * ease(0, 1.4, quiet[size_t(p)] - now)); for (size_t k = order.size(); k-- > 0;) if (int32_t g = down[size_t(order[k])]; g >= 0 && h[size_t(g)] > 0) gather[size_t(g)] += gather[size_t(order[k])];  // young lava is full of cracks, most rain sinks in
    for (int32_t p_ : order) { const size_t p = size_t(p_), g = size_t(std::max(0, down[p])); if (down[p] < 0) continue; const bool slant = (p_ % n != down[p] % n) && (p_ / n != down[p] / n); const double run = c * (slant ? M_SQRT2 : 1), base = std::max(0.f, h[g]); h[p] = float(std::min(double(h[p]), river::cut(h[p], base, run, river::wear(hard[p], 11.7) * river::bundled(gather[p], hard[p]), gather[p], dt, 0, river::rest_slope(hard[p], 0, run) * river::gully_rest(gather[p] / rain[p], c * c)))); }
    { worn = h; const double k = std::min(.2, .012 * dt / (c * c)); for (int y = 1; y < n - 1; y++) for (int x = 1; x < n - 1; x++) if (const size_t p = at(x, y); worn[p] > 0) h[p] += float(k * (worn[p - 1] + worn[p + 1] + worn[p - size_t(n)] + worn[p + size_t(n)] - 4 * worn[p])); }
    const float sink = float(sunk(begin - now) - sunk(begin - before)); for (float& v : h) v -= sink;
    if (q.reef) for (size_t p = 0; p < cells; p++) if (quiet[p] < 1e8f && quiet[p] - now > .4) coral[p] = std::max(coral[p], h[p] + 14); else if (coral[p] > -8000 && quiet[p] >= now && quiet[p] < before) coral[p] = -9000;  // coral keeps up with the sinking rock where it once stood in the light
    { const double bite = 330 * dt / 1e6; worn = h; for (int y = 2; y < n - 2; y++) for (int x = 2; x < n - 2; x++) if (const size_t p = at(x, y); worn[p] > 0 && coral[p] < 0) { double open = 0; for (int e = 0; e < 8; e++) if (const size_t g = at(x + 2 * DX[e], y + 2 * DY[e]); worn[at(x + DX[e], y + DY[e])] <= 0 && worn[g] <= 0 && coral[g] < 0) open += .3 + .7 * std::max(0., -(DX[e] * we + DY[e] * wn) / (e & 1 ? M_SQRT2 : 1)); if (open > 0) h[p] = float(std::max(-7., h[p] - bite / c * std::min(open, 2.) * 260)); } }
  }
  { const float sink = float(sunk(begin) - sunk(active)); for (float& v : h) v -= sink; }
  route(); steepest(-1); for (int32_t p : order) gather[size_t(p)] = c * c * rain[size_t(p)]; for (size_t k = order.size(); k-- > 0;) if (int32_t g = down[size_t(order[k])]; g >= 0 && h[size_t(g)] > 0) gather[size_t(g)] += gather[size_t(order[k])];
  for (size_t p = 0; p < cells; p++) o.wet[p] = h[p] > 0 ? float(std::clamp(std::log10(std::max(1., gather[p] / 2e5)) / 3.5, 0., 1.)) : 0;
  // 4. Where great valleys met the first shore the water was fresh and full of mud: no coral, and there the passes stay.
  { struct Mouth { double water, u, v; }; std::vector<Mouth> m; for (int32_t p : order) if (down[size_t(p)] >= 0 && h[size_t(down[size_t(p)])] <= 0) m.push_back({gather[size_t(p)], (p % n - .5 * (n - 1)), (p / n - .5 * (n - 1))}); std::sort(m.begin(), m.end(), [](const Mouth& a, const Mouth& b) { return a.water > b.water; }); int have = 0;
    for (const Mouth& a : m) { if (have == 3) break; const double r = std::hypot(a.u, a.v) + 1e-9; bool far = true; for (int k = 0; k < have; k++) far &= (a.u * o.pass[k][0] + a.v * o.pass[k][1]) / r < .77; if (far) o.pass[have][0] = float(a.u / r), o.pass[have][1] = float(a.v / r), have++; }
    for (; have < 3; have++) { const double lee = std::atan2(wn, we) + (have - 1) * 1.1 + .7 * disturbance(q.seed, 6, 40, have); o.pass[have][0] = float(std::cos(lee)), o.pass[have][1] = float(std::sin(lee)); } }
  std::vector<float> in(h); for (float& v : in) v -= .01f; o.shore = distance(in, n, c); for (float& v : o.shore) v = -v;
  { const std::vector<float> was = coral; for (int y = 1; y < n - 1; y++) for (int x = 1; x < n - 1; x++) { int same = 0; for (int e = 0; e < 8; e++) same += (was[at(x + DX[e], y + DY[e])] > 0) == (was[at(x, y)] > 0); if (same < 4) coral[at(x, y)] = was[at(x, y)] > 0 ? -1.f : 1.f; }
    // Coral mud fills every hollow that has no wide way to the open sea: it is lagoon.
    std::vector<char> shut(cells), open_(cells); for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { char near = 0; for (int b = -3; b <= 3; b++) for (int a = -3; a <= 3; a++) if (a * a + b * b < 12 && x + a >= 0 && y + b >= 0 && x + a < n && y + b < n) near |= coral[at(x + a, y + b)] > 0 || h[at(x + a, y + b)] > 0; shut[at(x, y)] = near; }
    std::vector<size_t> way; const auto flood = [&](size_t p) { if (!shut[p] && !open_[p]) open_[p] = 1, way.push_back(p); }; for (int k = 0; k < n; k++) flood(at(k, 0)), flood(at(k, n - 1)), flood(at(0, k)), flood(at(n - 1, k));
    while (!way.empty()) { const size_t p = way.back(); way.pop_back(); const int x = int(p % size_t(n)), y = int(p / size_t(n)); if (x) flood(p - 1); if (y) flood(p - size_t(n)); if (x < n - 1) flood(p + 1); if (y < n - 1) flood(p + size_t(n)); }
    if (*std::max_element(coral.begin(), coral.end()) > 0) for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) if (const size_t p = at(x, y); coral[p] <= 0 && h[p] <= 0) { char sea = 0; for (int b = -3; b <= 3 && !sea; b++) for (int a = -3; a <= 3; a++) if (a * a + b * b < 12 && x + a >= 0 && y + b >= 0 && x + a < n && y + b < n) sea |= open_[at(x + a, y + b)]; if (!sea) coral[p] = 1; }
    for (float& v : coral) v = std::clamp(v, -40.f, 40.f); }
  o.edge = o.shore; for (float& v : o.edge) v = -v; if (q.reef && *std::max_element(coral.begin(), coral.end()) > 0) { const std::vector<float> e = distance(coral, n, c); for (size_t p = 0; p < cells; p++) o.edge[p] = std::min(o.edge[p], e[p]); }
  rains(); o.rain = rain;
  o.reach = 0; for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) if (o.edge[at(x, y)] < 0) o.reach = std::max(o.reach, std::hypot(x - .5 * (n - 1), y - .5 * (n - 1)) * c);
  return o;
}
}  // namespace cw::island
