// The clouds of a whole planet at one moment: the weather says where, how much, how high and how thick, the simulated sheets (cloud_sheet.hpp) give the shapes. Used by globe_air.cpp.
// The weather: planets/live/decks.py, 16 fields of 6 faces of 1024 x 1024 cells, one byte each: cover, base, top and optical thickness of the low deck, the same of the high deck (above 5 km), winds east and north at the base and at the top of the low deck and in the high one, rain, lid.
#pragma once
#include <cstring>
#include "cloud_sheet.hpp"
namespace cw {
constexpr int64_t N = 1024, PIECES = N / 4;  // cells of the weather along an edge of a face, and pieces of the simulated tiles: 61 km wide, or the cells and streets of the clouds, up to 40 km, would be cut to crumbs
constexpr double STEP = 2000; constexpr int LAYERS = 8;  // layers of the finished air of a whole planet, m each
struct Decks {
  double fine; std::vector<uint8_t> v; Decks(const char* path, double steps) : fine(steps), v(size_t(16 * 6 * N * N)) { FILE* f = fopen(path, "rb"); if (!f || fread(v.data(), 1, v.size(), f) != v.size()) throw std::runtime_error("no weather in this file"); fclose(f); }
  double raw(int field, size_t c) const { return v[size_t(field) * size_t(6 * N * N) + c]; }
  double cover(int deck, size_t c) const { return raw(4 * deck, c) / 255; }
  double base(int deck, size_t c) const { return raw(4 * deck + 1, c) * (deck ? 80 : 40); }
  double top(int deck, size_t c) const { return raw(4 * deck + 2, c) * (deck ? 80 : 40); }
  double thick(int deck, size_t c) const { const double b = raw(4 * deck + 3, c) / fine; return b * b; }
  double rain(size_t c) const { const double b = raw(14, c) / fine; return b * b; }  // mm/h
  V3 wind(int deck, size_t c, V3 east, V3 north) const { const int f = deck ? 12 : 8; return east * ((raw(f, c) - 128) / 2) + north * ((raw(f + 1, c) - 128) / 2); }  // m/s
};
inline size_t index(Cell c) { return size_t((c.face * N + c.y) * N + c.x); }
inline V3 eastward(V3 p) { return std::fabs(p.z) < 0.9999 ? unit(cross({0, 0, 1}, p)) : V3{1, 0, 0}; }
inline size_t cell_of(int64_t n, V3 p) { const FacePoint q = locate(p); return size_t((q.face * n + std::min(int64_t((q.b + 1) * double(n) / 2), n - 1)) * n + std::min(int64_t((q.a + 1) * double(n) / 2), n - 1)); }
inline double soft(double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0.0, 1.0); return x * x * (3 - 2 * x); }
struct Column { double thick[LAYERS] = {}, seen[LAYERS] = {}, light[LAYERS] = {}, back = 0; };  // back: the share of the sunlight that all of it sends back up; optical thickness of each layer; the part of it that shows from above; e^(-t/8) times that, t the heaps between it and the sun
struct WeatherClouds {
  const Planet planet; const double R = RADIUS[planet]; const Decks decks;
  static constexpr int AGES = 5, LOW = 4 + AGES;
  static constexpr double BAND = 12000;  // m: where two pieces of a tile meet, they flow into each other over this far to each side, about the size of a cell
  // Which low clouds stand here, together 1: single heaps where little of the sky is covered. Elsewhere a deep layer is one deck at some age: closed when young, then drizzle takes its drops and it rains itself open, so the less of the sky is covered, the older it is; with rain and gaps also rings. A shallow layer is closed in narrow cells where nearly all is covered, and torn else or where the wind is strong, for wind rolls a shallow layer up along itself.
  struct Shares { double of[LOW]; };
  static Shares shares(double cover, double top, double wind, double rain) {  // top in m, rain in mm/h
    const double cells = soft(0.02, 0.15, cover), deep = soft(500, 1500, top), whole = soft(0.55, 0.85, cover), calm = 1 - soft(7, 13, wind) * (1 - deep), ring = 0.5 * (1 - whole) * soft(0, 0.02, rain) * calm, rest = cells * (1 - ring);
    Shares o{{1 - cells, rest * (1 - deep) * (1 - whole * calm), rest * (1 - deep) * whole * calm, cells * ring}};
    const double age = std::clamp((0.95 - cover) / 0.6, 0.0, 1.0) * (AGES - 1); const int young = std::min(int(age), AGES - 2); o.of[4 + young] = rest * deep * (young + 1 - age); o.of[5 + young] = rest * deep * (age - young); return o;
  }
  Shares shares(V3 p, double cover, double top) const { const V3 east = eastward(p); double fast = 0, rain = 0; if (cover > 0) smooth(N, p, [&](size_t q, double w) { fast += w * length(decks.wind(0, q, east, cross(p, east))); rain += w * decks.rain(q); }); return shares(cover, top, fast, rain); }
  std::vector<Sheet> kinds;
  // The tile is shown in pieces, each round a middle of its own, turned with its wind. So nothing repeats
  struct Seed { int8_t x, y; uint8_t at_x, at_y, turn, kind, cover; int8_t speed; };  // as drawing reads it: middle, 127 for 0.35 of its width; place in the tile, 256 for all of it; turn, 256 for a circle; cover of the high deck, 255 for all of the sky, for pieces of ice; m/s, how fast the wind carries the clouds along x of the tile
  std::vector<Seed> seeds, ice_seeds;
  template <class Take> static void smooth(int64_t n, V3 p, Take take) { const FacePoint at = locate(p); const double X = (at.a + 1) * double(n) / 2, Y = (at.b + 1) * double(n) / 2; const int64_t x = std::min(int64_t(X), n - 1), y = std::min(int64_t(Y), n - 1); float u[3], v[3]; AirBlock::curve(float(X - double(x) - 0.5), u); AirBlock::curve(float(Y - double(y) - 0.5), v); for (int c = 0; c < 9; c++) { const Cell m = wrap(n, {at.face, x + c % 3 - 1, y + c / 3 - 1}); take(size_t((m.face * n + m.y) * n + m.x), u[c % 3] * v[c / 3]); } }  // the 9 cells round a point of a map with n cells along an edge, and how much each counts
  static Planet named(const char* name) { for (int k = 0; k < PLANETS; k++) if (!strcmp(name, NAME[k])) return Planet(k); throw std::runtime_error(std::string("no world of this name: ") + name); }
  explicit WeatherClouds(char** from) : planet(named(from[LOW])), decks(from[LOW + 1], atof(from[LOW + 2])) {  // from: the sheets of heaps, torn sheets, narrow closed cells, rings and the ages of the deck, the youngest first, world, weather, steps of a thickness of 1 in it (decks.py prints them)
    for (int k = 0; k < LOW; k++) { kinds.push_back(Sheet::read(from[k])); if (std::fabs(kinds[size_t(k)].width - kinds[0].width) > 1) throw std::runtime_error("sheets of different width"); }
    constexpr int64_t P = PIECES; seeds.resize(size_t(6 * P * P));
#pragma omp parallel for collapse(2)
    for (int f = 0; f < 6; f++) for (int64_t y = 0; y < P; y++) for (int64_t x = 0; x < P; x++) {
      const size_t c = size_t((f * P + y) * P + x); auto chance = [&](uint64_t s) { return disturbance(s, f, x, y); }; const int8_t across = int8_t(std::lround(127 * chance(1))), up = int8_t(std::lround(127 * chance(2)));
      const V3 d = direction(f, (2 * (double(x) + 0.5 + 0.35 * across / 127)) / double(P) - 1, (2 * (double(y) + 0.5 + 0.35 * up / 127)) / double(P) - 1), east = eastward(d), north = cross(d, east), wind = decks.wind(0, cell_of(N, d), east, north);
      const Decked low = deck(0, d); const Shares some = shares(d, low.cover, low.top); double left = 0.5 + 0.5 * chance(5); int kind = 0; while (kind < LOW - 1 && (left -= some.of[kind]) > 0) kind++;
      const int back = kind > 3 && chance(10) > 0 ? -1 : 1;  // half of the pieces of a deck stand the other way round
      seeds[c] = {across, up, uint8_t(int(128 + 128 * chance(3))), uint8_t(int(128 + 128 * chance(4))), uint8_t(std::lround((std::atan2(dot(wind, north), dot(wind, east)) - kinds[size_t(kind)].drift) * 128 / M_PI + (back < 0 ? 128 : 0)) & 255), uint8_t(kind), 0, int8_t(std::lround(back * length(wind) * std::cos(kinds[size_t(kind)].drift)))};
    }
    // The shapes inside sheets of ice: as wide, turned with the high wind.
    constexpr int64_t H = PIECES; ice_seeds.resize(size_t(6 * H * H));
#pragma omp parallel for schedule(dynamic, 4096)
    for (int64_t o = 0; o < 6 * H * H; o++) {
      const int f = int(o / (H * H)); const int64_t x = o % H, y = o / H % H; const V3 p = cell_direction(H, {f, x, y}), east = eastward(p), wind = decks.wind(1, cell_of(N, p), east, cross(p, east)); auto chance = [&](uint64_t s) { return disturbance(s, f, x, y); };
      ice_seeds[size_t(o)] = {int8_t(std::lround(127 * chance(6))), int8_t(std::lround(127 * chance(7))), uint8_t(int(128 + 128 * chance(8))), uint8_t(int(128 + 128 * chance(9))), uint8_t(std::lround(std::atan2(dot(wind, cross(p, east)), dot(wind, east)) * 128 / M_PI) & 255), LOW, uint8_t(std::lround(255 * deck(1, p).cover)), int8_t(std::lround(length(wind)))};
    }
  }
  struct Decked { double cover = 0, base = 0, top = 0, thick = 0; };
  Decked deck(int d, V3 p) const {  // the weather above one point
    Decked h; smooth(N, p, [&](size_t q, double w) { const double c = w * decks.cover(d, q); h.cover += c; h.base += c * decks.base(d, q); h.top += c * decks.top(d, q); h.thick += c * decks.thick(d, q); });
    if (h.cover < 0.004) return Decked{};
    h.base /= h.cover; h.top /= h.cover; h.thick /= h.cover; return h.cover * h.thick < 0.02 ? Decked{} : h;  // thinner sends back less than 0.3 % of the light: nobody sees it
  }
  Column column(V3 p) const {  // all cloud above one point in the layers of a whole planet, without the shapes: those come from the sheets at every distance
    Column out; Decked low = deck(0, p), high = deck(1, p); double extra = 0, bright = 0; low.top = std::max(low.top, low.base + 200);
    const Shares some = shares(p, low.cover, low.top);
    for (int k = 0; k < LOW && low.cover > 0; k++) {
      const double share = some.of[k]; if (share <= 0) continue;
      const Sheet& kind = kinds[size_t(k)]; size_t t = 0; while (t + 2 < std::size(COVERS) && COVERS[t + 1] < low.cover) t++; const double part = std::clamp((low.cover - COVERS[t]) / (COVERS[t + 1] - COVERS[t]), 0.0, 1.0); const Mean &a = kind.means[t], &b = kind.means[t + 1]; const double usual = a.all * (1 - part) + b.all * part, less = std::clamp(low.cover * low.thick / std::max(usual, 1e-3), 0.15, 1.0), up = std::clamp(low.base - kind.floor, -kind.floor, 4000.0), step = kind.step;
      for (size_t q = 0; q < a.thick.size(); q++) { const int l = std::clamp(int(((double(q) + 0.5) * step + up) / STEP), 0, LAYERS - 1); auto mix = [&](const std::vector<double> Mean::*v) { return share * less * ((a.*v)[q] * (1 - part) + (b.*v)[q] * part); }; out.thick[l] += mix(&Mean::thick); out.seen[l] += mix(&Mean::seen); out.light[l] += mix(&Mean::light); }
      bright += share * less * (a.bright * (1 - part) + b.bright * part); extra += share * soft(0.5, 0.9, low.cover) * std::max(low.cover * low.thick - usual, 0.0);
    }
    // A sheet of ice with holes smaller than a weather cell hides less than an even one and sends back less.
    auto sheet = [&](const Decked& d, double t, double cover) { const double high = std::max(d.top, d.base + 200), even = -std::log(1 - cover + cover * std::exp(-t)); for (int k = 0; k < LAYERS; k++) { const double b = even * std::max(0.0, std::min(high, (k + 1) * STEP) - std::max(d.base, k * STEP)) / (high - d.base), show = 1 - std::exp(-b); out.thick[k] += b; out.seen[k] += show; out.light[k] += show; } };
    if (extra > 0) sheet(low, extra, 1);
    const double under = (bright + extra) / (bright + extra + 8), over = high.cover * high.thick / (high.thick + 8); if (high.cover > 0) sheet(high, high.thick, std::min(high.cover, 0.9999));
    out.back = over + (1 - over) * (1 - over) * under / (1 - over * under);
    return out;
  }
};
// How bright drops must be, 0 to 1, for light that turns many times. A cloud of optical thickness t sends the share t / (t + 8) back up (two-stream, forward share 0.86: 2 / (0.14 x 1.73) = 8) and lets the rest out below, and in between it changes evenly.
// Divided by how much it hides. So a thin sheet is grey from above, and only a thick cloud is white. back: that share, for a column with `over` thickness above the place and `under` below.
inline double turned_light(double over, double under, double back) { const double all = std::max(over + under, 1e-3), up = std::clamp(back / -std::expm1(-all), 0.02, 1.0); return up + (1 - 2 * up) * over / all; }
}  // namespace cw
