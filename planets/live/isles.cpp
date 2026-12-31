// Islands of the open sea for the live Pelagos. isles <places.txt> <old list> <out folder>
// Reads PERI_CRUST and writes two files that render/isles.hpp draws. pelagos.isles, one line each: x y z, radius of the reef or shore, height, share of the radius that is mountain, seed, warmth of the sea.
// pelagos.island: the ground of each island as ../simulate/island.hpp has grown it. Format: struct Grown in render/isles.hpp.
//   1. Plumes of hot rock stand still in the mantle, far from the slabs that sink and cool it. Plates slide over them; now and then a plate turns, and then every track on it bends.
//   2. The melt comes in bursts. It feeds the volcanoes near the plume; what they cannot take breaks a new way up where the plate is least pressed down by the older ones. So two or three strands form, at uneven distances.
//   3. A volcano is worn down by rain and sinks with the cooling plate. In warm water coral grows up as fast as that: first a fringe, then a barrier with a lagoon, then a ring. Where the sea was too cold on the way, or fell too often, the bank drowns and nothing is left to see.
// Islands that a place of places.py stands on or looks at stay as they were.
#include <fstream>
#include <filesystem>
#include "core.h"
#include "terrain.hpp"
#include "../state/sphere.hpp"
#include "land.hpp"
#include "frame.hpp"
#include "../simulate/island.hpp"
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>
using cw::V3; namespace lith = peri::geo::lithosphere;
namespace {
constexpr double RADIUS = 1e7, KM = 1e3, PACE = .005;  // a plate with a turning of 1 moves 5 cm a year: 0.005 radians in a million years
const int N = int(peri::plates::pelagos().header->n), W = N + 2;
double step(double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0., 1.); return x * x * (3 - 2 * x); }
double chance(int seed, int64_t a, int64_t b = 0) { return cw::disturbance(uint64_t(seed), 0, a, b); }  // -1 to 1
double part(int seed, int64_t a, int64_t b = 0) { return .5 * (chance(seed, a, b) + 1); }
V3 turned(V3 d, V3 axis, double angle) { return d * std::cos(angle) + cross(axis, d) * std::sin(angle) + axis * (dot(axis, d) * (1 - std::cos(angle))); }
double apart(V3 a, V3 b) { return length(a - b) * RADIUS; }

struct Plate { V3 middle, turn; };
const std::vector<Plate>& plates() { static const std::vector<Plate> all = [] { std::vector<Plate> v; for (auto& k : lith::knots) v.push_back({cw::unit({double(k[0]), double(k[1]), double(k[2])}), V3{double(k[3]), double(k[4]), double(k[5])} * (1 / 4096.)}); return v; }(); return all; }
size_t over(V3 d) { size_t here = 0; double best = -2; for (size_t k = 0; k < plates().size(); k++) if (double s = dot(d, plates()[k].middle); s > best) best = s, here = k; return here; }
double slab(V3 d) {  // how near and how fast plates close in: there cold slabs sink
  const auto& P = plates(); const size_t here = over(d); double most = 0;
  for (size_t k = 0; k < P.size(); k++) if (k != here) { const V3 n = P[k].middle - P[here].middle; const double away = (dot(d, P[here].middle) - dot(d, P[k].middle)) / length(n) * RADIUS; const V3 to = cw::unit(n - d * dot(n, d)); most = std::max(most, dot(cross(P[here].turn - P[k].turn, d), to) * std::exp(-away / 6e5)); }
  return most;
}
// The ground of the live game with its shapes over 50 km, m over the sea.
double ground(V3 d) {
  double r = 1 / (std::fabs(d.x) + std::fabs(d.y) + std::fabs(d.z)), f = std::max(0., -d.y), i = (1 + (d.x + (d.x < 0 ? -f : f)) * r) * .5 * N - .5, j = (1 + (d.z + (d.z < 0 ? -f : f)) * r) * .5 * N - .5;
  const int x = std::clamp(int(std::floor(i + .5)), 0, N - 1), y = std::clamp(int(std::floor(j + .5)), 0, N - 1); const auto* map = &peri::plates::pelagos(); const auto g = peri::geo::layers_at(d.x, d.y, d.z, 8);
  const auto q = lith::read(map->bed[size_t(y + 1) * size_t(W) + size_t(x) + 1], 24); return g.whole + q.h + (q.r - 1) * g.ridge;
}
V3 toward(V3 d, double angle, double far) { const V3 east = cw::unit({d.z, 0, -d.x}), north = cross(d, east); return cw::unit(d + (east * std::cos(angle) + north * std::sin(angle)) * (far / RADIUS)); }
// Warmth of the sea over the year, C. Along the west side of an ocean a warm current comes from the equator, along its east side a cold one and water from the deep. Latitudes of the planet's own axis.
struct Sea {
  std::vector<char> land; static constexpr int H = 360, L = 720;
  Sea() : land(H * L) {
#pragma omp parallel for schedule(dynamic)
    for (int i = 0; i < H * L; i++) { const double a = ((i / L + .5) / H - .5) * M_PI, b = ((i % L + .5) / L * 2 - 1) * M_PI; land[size_t(i)] = ground(cw::live::to_game({std::cos(a) * std::cos(b), std::cos(a) * std::sin(b), std::sin(a)})) > 0; }
  }
  double at(V3 game) const {
    static const auto mean = cw::live::climate_rules().known_sea; const V3 d = cw::live::from_game(game);
    const double lat = std::asin(std::clamp(d.z, -1., 1.)), q = 16 * d.z * d.z; const size_t k = size_t(std::min(int(q), 15)); const double t = mean[k] + (mean[k + 1] - mean[k]) * (q - double(k));
    const int row = std::clamp(int((lat / M_PI + .5) * H), 0, H - 1), col = std::clamp(int((std::atan2(d.y, d.x) / (2 * M_PI) + .5) * L), 0, L - 1); const double cell = 2 * M_PI / L * std::cos(lat) * RADIUS; double coast[2] = {1e8, 1e8};  // to the east, to the west
    for (int s = 0; s < 2; s++) for (int n = 1; n < L / 2; n++) if (land[size_t(row * L + ((col + (s ? -n : n)) % L + L) % L)]) { coast[s] = n * cell; break; }
    const double belt = step(.05, .3, std::fabs(lat)) * step(1., .6, std::fabs(lat)); return t + belt * (2.2 * std::exp(-coast[1] / 1.2e6) - 3.6 * std::exp(-coast[0] / 9e5));
  }
};
struct Isle { V3 at; cw::island::Life life; double warm, wide; bool coral; };
struct Volcano { V3 at; double volume, last, most; };  // km3, million years ago, km3 that its cracks can carry up
}  // namespace

int main(int argc, char** argv) {
  if (argc < 4) return 2;
  const Sea sea;
  std::vector<V3> places; { std::ifstream f(argv[1]); double x, y, z, wide; while (f >> x >> y >> z >> wide) places.push_back(cw::unit({x, y, z})); } if (places.size() < 100) { fprintf(stderr, "too few places\n"); return 1; }
  std::ofstream out(std::string(argv[3]) + "/pelagos.isles"); out << "# islands of the open sea, made by planets/live/isles.cpp\n";
  std::vector<std::pair<V3, double>> kept; { std::ifstream f(argv[2]); std::string line; double x, y, z, R; while (std::getline(f, line)) if (std::sscanf(line.c_str(), "%lf %lf %lf %lf", &x, &y, &z, &R) == 4 && line[0] != '#') { const V3 d = cw::unit({x, y, z}); for (V3 p : places) if (apart(p, d) < 2.2 * R + 9e3) { kept.push_back({d, R}); out << line << '\n'; break; } } }

  // Plumes: 2.5 times the surface of the Earth, and as many for each area: some 110. One after the other where the mantle is least cooled and no other is near.
  std::vector<V3> plumes; for (int k = 0; k < 110; k++) { V3 best{}; double most = -1e9; for (int c = 0; c < 400; c++) { const double up = chance(1, k, c), turn = M_PI * chance(2, k, c), flat = std::sqrt(1 - up * up); const V3 d{flat * std::cos(turn), up, flat * std::sin(turn)}; double near = 4e6; for (V3 p : plumes) near = std::min(near, apart(p, d)); if (double s = std::min(near, 2.2e6) / 1e6 - 2.5 * slab(d) + .5 * chance(3, k, c); s > most) most = s, best = d; } plumes.push_back(best); }
  struct Part { V3 at; double top, slope, age, shore, warm; bool coral; uint64_t seed; }; std::vector<std::vector<std::vector<Part>>> found(plumes.size());
#pragma omp parallel for schedule(dynamic)
  for (size_t k = 0; k < plumes.size(); k++) {
    const V3 hot = plumes[k]; const size_t plate = over(hot); const V3 now = plates()[plate].turn; const int64_t id = int64_t(k);
    // The plate changed its way when its neighbours did: twice, by 25 to 75 degrees. All tracks on one plate bend at the same time.
    const double t1 = 14 + 22 * part(11, int64_t(plate)), t2 = t1 + 18 + 22 * part(12, int64_t(plate)); const V3 mid = plates()[plate].middle; const auto swing = [&](int s) { const double c = chance(s, int64_t(plate)); return (c < 0 ? -1 : 1) * (.45 + .85 * std::fabs(c)); };
    const V3 once = turned(now, mid, swing(13)) * (.75 + .5 * part(14, int64_t(plate))), first = turned(once, mid, swing(15)) * (.75 + .5 * part(16, int64_t(plate)));
    const auto moved = [&](V3 d, V3 turn, double t) { const double s = length(turn); return s < 1e-9 ? d : turned(d, turn * (1 / s), s * PACE * t); };
    const auto track = [&](double t) { V3 d = hot; if (t > t2) d = moved(d, first, t - t2); if (t > t1) d = moved(d, once, std::min(t, t2) - t1); return moved(d, now, std::min(t, t1)); };  // the spot of today's plate that lay over the plume t million years ago
    const double strength = 7e3 * std::exp(1.15 * std::sqrt(-2 * std::log(part(17, id) * .98 + .01)) * std::cos(2 * M_PI * part(18, id))), start = 25 + 75 * part(19, id);  // km3 in a million years; Hawaii today 100,000 and more
    std::vector<Volcano> all; double pool = 0, burst = 0; int64_t tick = 0; constexpr double DT = .05;
    for (double t = start; t > 0; t -= DT, tick++) {
      burst += -burst * DT / 2.5 + .95 * std::sqrt(3 * 2 * DT / 2.5) * chance(20, id, tick); const V3 here = track(t); if (over(here) != plate) continue;  // that piece of the plate has gone down since
      double melt = strength * std::exp(burst - .45) * DT, take = 0; std::vector<double> share(all.size()); for (size_t v = 0; v < all.size(); v++) if (double far = apart(all[v].at, here) / KM; far < 90) take += share[v] = std::exp(-far * far / (2 * 27 * 27)) * step(all[v].most, .6 * all[v].most, all[v].volume);
      const double used = std::min(1., take); for (size_t v = 0; v < all.size(); v++) if (share[v] > .01) all[v].volume += melt * used * share[v] / take, all[v].last = t; pool += melt * (1 - used);
      const double opens = 500 + 2200 * part(21, id, int64_t(all.size())); if (pool < opens) continue; V3 best = here; double least = 1e30;
      for (int c = 0; c < 48; c++) { const V3 d = toward(here, M_PI * chance(22, id, tick * 64 + c), (6 + 44 * part(23, id, tick * 64 + c)) * KM); double press = apart(d, here) / KM / 40 + .5 * part(24, id, tick * 64 + c); for (const Volcano& v : all) if (double far = apart(v.at, d) / KM; far < 250) press += v.volume / 5e3 * std::exp(-far / 26); if (press < least) least = press, best = d; }
      const int64_t n = int64_t(all.size()); all.push_back({best, pool, t, 9e3 * std::exp(.85 * std::sqrt(-2 * std::log(part(25, id, n) * .98 + .01)) * std::cos(2 * M_PI * part(26, id, n)))}); pool = 0;
    }
    std::vector<Part> seen; for (size_t v = 0; v < all.size(); v++) {  // which of them stand over the sea, or have a reef that does
      const Volcano& q = all[v]; const int64_t w = int64_t(v); const double deep = -ground(q.at); if (deep < 1500) continue; const double age = q.last, below = .88 * deep, tall = 1e3 * std::cbrt(3 * q.volume * .17 * .17 / M_PI), top = std::min(tall - below, 4300.); if (top < 40) continue;
      bool coral = true; double cold = 0; for (double t = age; t >= 0; t -= .5) { cold = sea.at(moved(moved(moved(q.at, now, -std::min(t, t1)), once, -std::clamp(t - t1, 0., t2 - t1)), first, -std::max(0., t - t2))) < 21.5 ? cold + .5 : 0; if (cold > 1.5) coral = false; }
      if (age > 4 && part(33, id, w) < 1 - std::exp(-age / 55)) coral = false;  // the sea fell and rose too fast once
      const double slope = .11 + .07 * part(31, id, w); if (!coral && (cw::island::sunk(age) + 60 * age > top || age > 9)) continue; seen.push_back({q.at, top, slope, age, std::min(top / slope, 34e3), sea.at(q.at), coral, uint64_t(k * 4096 + v)}); }
    std::vector<int> group(seen.size(), -1); for (size_t a = 0; a < seen.size(); a++) { if (group[a] >= 0) continue; std::vector<size_t> all_{a}; group[a] = int(a); for (size_t m = 0; m < all_.size(); m++) for (size_t b = 0; b < seen.size(); b++) if (group[b] < 0 && apart(seen[b].at, seen[a].at) < 75e3 && apart(seen[b].at, seen[all_[m]].at) < .95 * (seen[b].shore + seen[all_[m]].shore)) group[b] = int(a), all_.push_back(b);  // what touches is one island
      std::vector<Part> one; for (size_t m : all_) one.push_back(seen[m]); std::stable_sort(one.begin(), one.end(), [](const Part& x, const Part& y) { return x.age > y.age; }); found[k].push_back(one); }
  }
  std::vector<Isle> made; for (auto& f : found) for (auto& g : f) {
    Isle q{}; V3 mid{0, 0, 0}; double sum = 0; for (const Part& p : g) mid = mid + p.at * (p.shore * p.shore), sum += p.shore * p.shore; q.at = cw::unit(mid * (1 / sum)); const V3 east = cw::unit({q.at.z, 0, -q.at.x}), north = cross(q.at, east); double reach = 0; q.coral = false;
    for (const Part& p : g) { const double x = dot(p.at - q.at, east) * RADIUS, y = dot(p.at - q.at, north) * RADIUS; q.life.vents.push_back({x, y, p.top, p.slope, p.age, p.seed}); reach = std::max(reach, std::hypot(x, y) + 1.75 * p.shore + 1500); q.coral |= p.coral && p.age > .5; }
    q.warm = sea.at(q.at); q.wide = reach; q.life.seed = g[0].seed; const V3 d = cw::live::from_game(q.at); const double lat = std::asin(std::clamp(d.z, -1., 1.)), way = std::fabs(lat) < .52 ? -1 : 1;  // trade winds blow to the west and to the equator, the others back
    const V3 e = cw::live::to_game(cw::Grid::east(d)), n = cw::live::to_game(cw::Grid::north(d)), w = e * (way * 1.) + n * (way * (lat > 0 ? .45 : -.45)); q.life.wind_e = dot(w, east), q.life.wind_n = dot(w, north); q.life.rain = .5 + 2.2 * std::exp(-lat * lat / .02) + 1.3 * std::exp(-std::pow((std::fabs(lat) - .85) / .25, 2)) + .5 * part(41, int64_t(g[0].seed)); q.life.reef = q.coral;
    q.life.cell = std::max(45., 2 * reach / 312); q.life.n = int(2 * reach / q.life.cell); made.push_back(q); }
  std::stable_sort(made.begin(), made.end(), [](const Isle& a, const Isle& b) { return a.wide > b.wide; });
  std::vector<Isle> last; for (const Isle& q : made) { const double R = q.wide / 1.75; bool room = q.at.y < .9999; for (const auto& [d, r] : kept) room &= apart(d, q.at) > 1.5 * (R + r) + 3e3; for (V3 p : places) room &= apart(p, q.at) > 2.2 * R + 30e3; for (const Isle& o : last) room &= apart(o.at, q.at) > .97 * (o.wide / 1.75 + R) + 700; for (int a = 0; a < 8 && room; a++) room &= ground(toward(q.at, a * M_PI / 4, 1.5 * R + 3e3)) < -300; if (room) last.push_back(q); }

  // Each one lives its life; then the empty sea round it is cut away.
  struct Grown { uint32_t seed; int32_t left, low, wide, tall; float cell, pass[6], wind[2]; uint32_t from; }; std::vector<Grown> head(last.size()); std::vector<std::vector<uint32_t>> body(last.size()); std::vector<std::string> lines(last.size()); std::vector<double> high(last.size()), radius(last.size());
#pragma omp parallel for schedule(dynamic)
  for (size_t k = 0; k < last.size(); k++) {
    const Isle& q = last[k]; const int n = q.life.n; const auto o = cw::island::live(q.life); double top = 0; for (float v : o.h) top = std::max(top, double(v)); if (o.reach < 350) continue; high[k] = top, radius[k] = o.reach;
    const bool dry = top > 4; int a = n, b = n, c = -1, d = -1; for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) if (o.edge[size_t(y * n + x)] < 450) a = std::min(a, x), b = std::min(b, y), c = std::max(c, x), d = std::max(d, y);
    Grown& g = head[k]; g.seed = uint32_t(cw::island::part(q.life.seed, 60) * 2e9) / 2 * 2 + (top > 4); g.left = a, g.low = b, g.wide = c - a + 1, g.tall = d - b + 1; g.cell = float(q.life.cell); for (int m = 0; m < 6; m++) g.pass[m] = o.pass[m / 2][m % 2]; const double w = std::hypot(q.life.wind_e, q.life.wind_n); g.wind[0] = float(q.life.wind_e / w), g.wind[1] = float(q.life.wind_n / w);
    const float x0 = float((a - .5 * (n - 1)) * q.life.cell), y0 = float((b - .5 * (n - 1)) * q.life.cell); std::memcpy(&g.left, &x0, 4), std::memcpy(&g.low, &y0, 4);
    // The land in full, its height by the square root; the reef, the rain and the lava change slowly and lie in cells twice as wide. A ring has no land.
    const auto cell = [&](int i, int j) { return size_t(std::min(b + j, n - 1) * n + std::min(a + i, n - 1)); }; const auto s16 = [](double v) { return uint32_t(uint16_t(int16_t(std::clamp(std::lround(v), -32767l, 32767l)))); };
    if (dry) for (int j = 0; j < g.tall; j++) for (int i = 0; i < g.wide; i++) { const size_t p = cell(i, j); body[k].push_back(s16(o.shore[p]) | uint32_t(std::lround(4095 * std::sqrt(std::clamp(double(o.h[p]), 0., 6000.) / 6000))) << 16 | uint32_t(std::lround(15 * o.wet[p])) << 28); }
    for (int j = 0; j < g.tall / 2 + 1; j++) for (int i = 0; i < g.wide / 2 + 1; i++) { const size_t p = cell(2 * i, 2 * j); body[k].push_back(s16(o.edge[p]) | uint32_t(std::lround(std::min(255.f, 32 * o.rain[p]))) << 16 | uint32_t(std::lround(255 * (q.life.vents.back().age < .8 ? o.lava[p] : 0.))) << 24); }
    char line[200]; std::snprintf(line, sizeof line, "%.9f %.9f %.9f %.0f %.0f %.3f %u %.1f", q.at.x, q.at.y, q.at.z, o.reach, top > 4 ? top : 0, top > 4 ? .9 : 0, g.seed, q.coral ? std::max(q.warm, 21.6) : std::min(q.warm, 20.9)); lines[k] = line;
  }
  std::vector<uint32_t> file(16), index; uint32_t total = 0, at = 0; for (auto& b : body) total += !b.empty(); at = 16 + total * 16; for (size_t k = 0; k < last.size(); k++) if (!body[k].empty()) { head[k].from = at; at += uint32_t(body[k].size()); static_assert(sizeof(Grown) == 64 - 4 * 1 || sizeof(Grown) <= 64); uint32_t w[16]{}; std::memcpy(w, &head[k], sizeof(Grown)); index.insert(index.end(), w, w + 16); out << lines[k] << '\n'; }
  file[0] = 0x444c5349, file[1] = 2, file[2] = total, file[3] = at; std::ofstream land(std::string(argv[3]) + "/pelagos.island", std::ios::binary); const auto put = [&](const std::vector<uint32_t>& v) { land.write(reinterpret_cast<const char*>(v.data()), std::streamsize(v.size() * 4)); }; put(file), put(index); for (auto& b : body) put(b);
  // For the maker of the ground below the sea: x y z (z along the axis the world turns round), million years since the last lava, radius m, height m, kind, coral.
  std::ofstream list(std::string(argv[3]) + "/islands.txt"); for (size_t k = 0; k < last.size(); k++) if (!body[k].empty()) { const V3 d = cw::live::from_game(last[k].at); const double age = last[k].life.vents.back().age; char line[200]; std::snprintf(line, sizeof line, "%.9f %.9f %.9f %.2f %.0f %.0f %s %d\n", d.x, d.y, d.z, age, radius[k], high[k], high[k] <= 4 ? "ring" : age < 1.5 ? "young" : last[k].coral ? "worn" : "bare", int(last[k].coral)); list << line; }
  for (const auto& [at_, r] : kept) { const V3 d = cw::live::from_game(at_); char line[200]; std::snprintf(line, sizeof line, "%.9f %.9f %.9f -1 %.0f 0 kept 1\n", d.x, d.y, d.z, r); list << line; }
  int rings = 0, lagoon = 0, bare = 0, joined = 0; for (size_t k = 0; k < last.size(); k++) if (!body[k].empty()) joined += last[k].life.vents.size() > 1, (high[k] <= 4 ? rings : last[k].coral ? lagoon : bare)++;
  printf("%zu plumes, %zu islands kept for places, %u new: %d rings, %d high with a reef, %d high without, %d of several volcanoes; %.0f MB\n", plumes.size(), kept.size(), total, rings, lagoon, bare, joined, at * 4e-6); return out.flush() && land.flush() && list.flush() ? 0 : 1;
}
