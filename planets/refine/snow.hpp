// Where snow lies, at one scale. The same rule runs at every level: a level takes the drift of its parent, moves the snow
// that its own finer ground lets it move, and hands it on. What a ridge of 2 km does is settled at coarse levels, a gully at fine ones.
//   1. Snow deeper than a slope can hold slides down until the ground, or the pile in front of it, is flatter than 15 degrees.
//   2. Wind takes snow from windward sides and bumps and drops it in lee sides and hollows, until hollows are full.
//   3. A year of snowfall, warmth and sun decides what is left on the day shown.
// No chance enters. Formulas, sources and checks: rules/pelagos.md, "Snow".
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "../state/tile.hpp"
namespace cw::snow {
inline constexpr int REACH = 3;            // cells of ground needed around a cell to know its snow
inline constexpr int STEPS = 16;           // steps in a year
inline float& date() { static float day = 0.44f; return day; }  // the day shown, as a share of the year since midwinter in the north: early June. Set before first use
inline constexpr float PACKED = 350;       // kg/m3, winter snow after wind and weight
inline constexpr float GRAVITY[PLANETS] = {11.7f, 0, 0, 0, 11.1f};  // m/s2; only where snow falls
inline constexpr float GRIP = 1480, REST = 0.577f;  // Pa and tan 30 degrees: with these a slope holds what Bernhardt and Schulz (2010) measured
inline constexpr float STOP = 0.268f;      // tan 15 degrees: snow that slides comes to rest on ground flatter than this

// How one step along x and y of the window runs over the ground, in metres.
struct Frame { float xe, xn, ye, yn; };

struct Window {
  int w, h; float gravity;
  const float *ground, *warmth, *swing, *rain;  // m, K, K, mm/year. The warmth must be that of the cell's own height.
  const float *wind_e, *wind_n, *wind_turn;     // m/s, m/s, 0-1
  const float* latitude;                        // radians
  const Frame* frame;                           // one for each cell
};

// Sunlight on a slope over a day, as k0 + n·k + n·K·n: the first three terms of the clipped cosine, summed over the sun's path.
struct Sun {
  static constexpr int ROWS = 65;
  float k[ROWS][7][STEPS];  // for the latitude rows: 1, n, u, ee, nn, uu, nu of the ground's normal (east, north, up)
  explicit Sun(double solar, double tilt) {
    for (int r = 0; r < ROWS; r++) for (int s = 0; s < STEPS; s++) {
      double lat = (r / double(ROWS - 1) - 0.5) * M_PI, dec = -tilt * std::cos(2 * M_PI * when(s)), sum[7] = {};
      for (int h = 0; h < 48; h++) {
        double a = (h + 0.5) / 48 * 2 * M_PI, e = -std::cos(dec) * std::sin(a);
        double n = std::cos(lat) * std::sin(dec) - std::sin(lat) * std::cos(dec) * std::cos(a), u = std::sin(lat) * std::sin(dec) + std::cos(lat) * std::cos(dec) * std::cos(a);
        if (u <= 0.01) continue;
        double beam = solar / 48 * 0.6 * std::pow(0.75, 1 / u), sky = 0.35 * beam * u;  // 0.6: clouds
        double t[7] = {beam * 3 / 32 + sky / 2, beam * n / 2, beam * u / 2 + sky / 2, beam * e * e * 15 / 32, beam * n * n * 15 / 32, beam * u * u * 15 / 32, beam * n * u * 15 / 16};
        for (int i = 0; i < 7; i++) sum[i] += t[i];
      }
      for (int i = 0; i < 7; i++) k[r][i][s] = float(sum[i]);
    }
  }
  static double when(int s) { return date() + (s + 0.5) / STEPS; }  // the year that ends on the day shown
};
inline Sun& sun() { static Sun s(1340, 24 * M_PI / 180); return s; }  // W/m2 above the air, and how far the planet leans. Another planet or time: sun() = Sun(...)
inline float& days() { static float n = 380; return n; }               // in a year

inline float above(float t, float spread) { return 0.5f * (1 + t / std::sqrt(t * t + spread * spread)); }          // share of days above 0

// Air through the year. In the south the seasons are half a year apart; the change between the halves is gradual.
struct Seasons {
  std::array<float, STEPS> wave; int since[2];  // since: the first step after the warmest one, north and south
  Seasons() {
    for (int s = 0; s < STEPS; s++) wave[s] = float(-std::cos(2 * M_PI * (Sun::when(s) - 0.07)));  // warmest 25 days after midsummer
    since[0] = int(std::max_element(wave.begin(), wave.end()) - wave.begin()) % (STEPS - 1); since[1] = int(std::min_element(wave.begin(), wave.end()) - wave.begin()) % (STEPS - 1);  // midsummer today: the snow of the whole year
  }
};
inline const Seasons& seasons() { static const Seasons s; return s; }
inline float limit(float v, float low, float high) { return v < low ? low : v > high ? high : v; }
inline float raise(float v) { v = 1 + v / 64; v *= v; v *= v; v *= v; v *= v; v *= v; return v * v; }  // e^v within 5% for |v| < 2.5, and it lets the compiler work on 16 cells at once
inline float half(float latitude) { return std::clamp(latitude * 6, -1.0f, 1.0f); }

// drift: on entry the parent's drift carried down, on exit this level's. 1 = as much snow as fell, 3 = three times as much.
// Valid for cells at least REACH from the edge of the window. slides: how many cells a slide can run; more than 1 only for simulations that have no edge.
inline void settle(const Window& in, std::vector<float>& drift, int slides = 1) {
  const int w = in.w, h = in.h, n = w * h;
  std::vector<float> fall(n), z(n), gx(n), gy(n), pull(n), share(n), next(n), dry(n), moves(n);
  const Seasons& year = seasons();
#pragma omp parallel for
  for (int i = 0; i < n; i++) {  // depth of the snow that fell since the last height of summer, packed
    float t = in.warmth[i] - 274.15f, a = in.swing[i] * half(in.latitude[i]), cold = 0, frozen = 0; const int first = year.since[in.latitude[i] < 0];
    for (int s = first; s < STEPS; s++) { float c = 1 - above(t + a * year.wave[s], 5); cold += c; frozen += c * (1 - above(t + 5 + a * year.wave[s], 4)); }
    dry[i] = frozen / (cold + 1e-6f);  // share of the snow that falls below -4 degrees; wetter snow sticks and the wind cannot move it
    fall[i] = std::max(in.rain[i] * cold / STEPS / PACKED, 1e-3f);
    z[i] = in.ground[i] + drift[i] * fall[i];
  }
  const auto slopes = [&] {  // of the snow's surface, toward east and north
#pragma omp parallel for
    for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) {
      int i = y * w + x; const Frame& f = in.frame[i];
      float dx = (z[i + 1] - z[i - 1]) / 2, dy = (z[i + w] - z[i - w]) / 2, det = f.xe * f.yn - f.xn * f.ye;
      gx[i] = (dx * f.yn - dy * f.xn) / det; gy[i] = (dy * f.xe - dx * f.ye) / det;
    }
  };
  slopes(); next = drift;
  std::vector<float> &over = share, &down = pull, fallen(n);  // fallen: metres that slid into this cell
  for (int pass = 0; pass < slides; pass++) {
#pragma omp parallel for
    for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) {
      int i = y * w + x; float g2 = gx[i] * gx[i] + gy[i] * gy[i], load = PACKED * in.gravity * (std::sqrt(g2) - REST) / std::sqrt(1 + g2);
      over[i] = down[i] = 0;
      if (load <= 0 && fallen[i] <= 0) continue;
      float drop = 0; for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) if (a | b) { float d = std::max(0.0f, z[i] - z[i + b * w + a]) / (a && b ? 2 : 1); down[i] += d; drop = std::max(drop, d * (a && b ? 1.414f : 1)); }
      const float cell = std::sqrt(std::fabs(in.frame[i].xe * in.frame[i].yn - in.frame[i].xn * in.frame[i].ye));
      // Snow that lay breaks off only as far as it levels the step below it (down is about 3 such steps). Snow that has slid goes on until its pile is flat enough.
      over[i] = std::max(load > 0 ? std::min(next[i] * fall[i] - GRIP / load, down[i] / 12) : 0, std::min(fallen[i], (drop - STOP * cell) / 2));
      over[i] = std::max(0.0f, over[i]);
    }
    std::vector<float> before = next; double moved = 0;
#pragma omp parallel for reduction(+ : moved)
    for (int y = 2; y < h - 2; y++) for (int x = 2; x < w - 2; x++) {
      int i = y * w + x; float got = 0;
      for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) { int j = i + b * w + a; if ((a | b) && over[j] > 0) got += over[j] * std::max(0.0f, z[j] - z[i]) / (a && b ? 2 : 1) / down[j]; }
      next[i] = before[i] + (got - over[i]) / fall[i]; fallen[i] = std::max(0.0f, fallen[i] - over[i]) + got; moved += got;
    }
    if (pass + 1 == slides || moved < 1e-4 * n) break;
#pragma omp parallel for
    for (int i = 0; i < n; i++) z[i] = in.ground[i] + next[i] * fall[i];
    slopes();
  }
  constexpr float K[3] = {0.25f, 0.5f, 0.25f}; const std::vector<float> top = z; std::vector<float>& gust = z;
#pragma omp parallel for
  for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) {
    int i = y * w + x; const Frame& f = in.frame[i];
    float mean = 0; for (int b = 0; b < 3; b++) for (int a = 0; a < 3; a++) mean += K[a] * K[b] * top[i + (b - 1) * w + a - 1];
    float cell = std::sqrt(std::fabs(f.xe * f.yn - f.xn * f.ye)), speed = std::sqrt(in.wind_e[i] * in.wind_e[i] + in.wind_n[i] * in.wind_n[i]) + 1e-3f;
    float lee = -(gx[i] * in.wind_e[i] + gy[i] * in.wind_n[i]) / speed * (1 - in.wind_turn[i]);
    // Speed over a hill rises with its steepness and falls behind it, and snow moved goes with the 4th power of speed (Liston and Elder 2006).
    // Small shapes are filled only until the snow is level: never more than cell / depth.
    float deep = cell / (drift[i] * fall[i] + 0.01f);
    const float hollow = (mean - top[i]) / cell * limit(deep, 0, 6.8f * std::sqrt(std::max(1.0f, cell / 16)));
    const float sheltered = limit(lee, -1, 1) * limit(deep, 0, 1.2f) + hollow / (1 + std::fabs(hollow));
    pull[i] = raise(sheltered); gust[i] = speed * (1 - limit(sheltered, -1, 1) / 2);  // over a crest the wind is up to half as fast again
  }
#pragma omp parallel for
  for (int y = 2; y < h - 2; y++) for (int x = 2; x < w - 2; x++) {
    int i = y * w + x; float sum = 0;
    for (int b = 0; b < 3; b++) for (int a = 0; a < 3; a++) sum += K[a] * K[b] * pull[i + (b - 1) * w + a - 1];
    // Dry snow starts to move at 4 to 5 m/s, 10 m above the ground. moves[] is the part each cell gives to the wind.
    moves[i] = dry[i] * limit((gust[i] - 4) / 12, 0, 0.95f) * next[i] * fall[i]; share[i] = moves[i] / sum;
  }
#pragma omp parallel for
  for (int y = REACH; y < h - REACH; y++) for (int x = REACH; x < w - REACH; x++) {
    int i = y * w + x; float got = 0;
    for (int b = 0; b < 3; b++) for (int a = 0; a < 3; a++) got += K[a] * K[b] * share[i + (b - 1) * w + a - 1];
    drift[i] = next[i] + (got * pull[i] - moves[i]) / fall[i];
  }
}

// Snow that falls and could melt in each step of a year at cell i, mm of water. Ground reach: 1 cell.
struct Year { float falls[STEPS], melts[STEPS]; };
inline Year year_of(const Window& in, int i, float drift) {
  const Seasons& year = seasons(); const Sun& light = sun(); const Frame& f = in.frame[i]; const float* g = in.ground + i; const int w = in.w;
  float dx = (g[1] - g[-1]) / 2, dy = (g[w] - g[-w]) / 2, det = f.xe * f.yn - f.xn * f.ye, ge = (dx * f.yn - dy * f.xn) / det, gn = (dy * f.xe - dx * f.ye) / det;
  float up = 1 / std::sqrt(1 + ge * ge + gn * gn), e = -ge * up, n = -gn * up;
  float at = (in.latitude[i] / float(M_PI) + 0.5f) * (Sun::ROWS - 1); int r = std::clamp(int(at), 0, Sun::ROWS - 2); at -= r;
  float t = in.warmth[i] - 273.15f, a = in.swing[i] * half(in.latitude[i]);
  const auto &p = light.k[r], &q = light.k[r + 1];
  const float c[7] = {1, n, up, e * e, n * n, up * up, n * up}; float shine[STEPS] = {};
  for (int j = 0; j < 7; j++) for (int s = 0; s < STEPS; s++) shine[s] += c[j] * (p[j][s] + (q[j][s] - p[j][s]) * at);
  Year out; const float falls = drift * in.rain[i] / STEPS; const float DAYS = days() / STEPS;
  for (int s = 0; s < STEPS; s++) {
    // mm of water a day (Pellicciotti and others 2005): 1.2 for each degree, 0.226 for each absorbed W/m2 on days above freezing.
    // Cold snow takes in 20% of the sunlight, wet old snow 50%. Counted for each square metre of slope, as is the snow that wind drives onto it.
    float now = t + a * year.wave[s], root = std::sqrt(now * now + 16), warm = 0.5f + 0.5f * now / root;
    out.falls[s] = falls * (1 - above(now - 1, 5));
    out.melts[s] = DAYS * (0.6f * (now + root) + 0.226f * (0.2f + 0.3f * warm) * (shine[s] > 0 ? shine[s] : 0) * warm);
  }
  return out;
}

// What is left on the day shown: metres of snow, its density in kg/m3 and its age in days.
inline void melt(const Window& in, const std::vector<float>& drift, std::vector<float>& depth, std::vector<float>& density, std::vector<float>& age) {
  depth.assign(size_t(in.w) * in.h, 0); density = age = depth;
#pragma omp parallel for
  for (int y = 1; y < in.h - 1; y++) for (int x = 1; x < in.w - 1; x++) {
    int i = y * in.w + x; Year c = year_of(in, i, drift[i]); float left = 0;
    for (int s = 0; s < STEPS; s++) left = std::max(0.0f, left + c.falls[s] - c.melts[s]);
    if (left < 0.5f) continue;  // less than a millimetre of snow
    float now = in.warmth[i] - 273.15f + in.swing[i] * half(in.latitude[i]) * seasons().wave[STEPS - 1];
    density[i] = PACKED - 100 + 250 * above(now, 4); depth[i] = left / density[i];
    age[i] = std::min(255.0f, 4 / (1 - above(now - 1, 5)));  // a storm every 8 days; only the cold ones bring snow
  }
}

// What a year adds to a glacier or takes from it, metres of ice, and the share of the year's snow that melts. Ground reach: 1 cell. Bare ice is darker than snow and melts 1.4 times faster.
inline void yearly(const Window& in, const std::vector<float>& drift, std::vector<float>& ice, std::vector<float>& soaked) {
  ice.assign(size_t(in.w) * in.h, 0); soaked = ice;
#pragma omp parallel for
  for (int y = 1; y < in.h - 1; y++) for (int x = 1; x < in.w - 1; x++) {
    int i = y * in.w + x; Year c = year_of(in, i, drift[i]); float snow = 0, sun = 0;
    for (int s = 0; s < STEPS; s++) snow += c.falls[s], sun += c.melts[s];
    ice[i] = (snow > sun ? snow - sun : 1.4f * (snow - sun)) / 917; soaked[i] = std::min(1.0f, sun / std::max(snow, 1.0f));
  }
}

// The layers of a tile, as the rule wants them.
struct TileWindow {
  std::vector<float> ground, warmth, swing, rain, wind_e, wind_n, wind_turn, latitude, drift; std::vector<Frame> frame; Window view;
  explicit TileWindow(const Tile& t) : latitude(AREA), frame(AREA) {
    auto get = [&](L l) { std::vector<float> v(AREA); const LayerInfo& f = info(l); int k = 0;
      auto all = [&](auto* p) { if (p) for (k = 0; k < AREA; k++) v[k] = float(p[k] * f.scale + f.offset); };
      switch (f.type) { case Stored::f32: all(t.raw<float>(l)); break; case Stored::u8: all(t.raw<uint8_t>(l)); break; case Stored::i8: all(t.raw<int8_t>(l)); break;
        case Stored::u16: all(t.raw<uint16_t>(l)); break; case Stored::i16: all(t.raw<int16_t>(l)); break; }
      return v; };
    ground = get(L::ground); warmth = get(L::warmth); swing = get(L::warmth_swing); rain = get(L::rain); wind_e = get(L::wind_e); wind_n = get(L::wind_n); wind_turn = get(L::wind_turn);
    drift = t.has(L::snow_drift) ? get(L::snow_drift) : std::vector<float>(AREA, 1.0f);
    const double n = double(int64_t(CELLS) << t.id.level), q = M_PI / 4; double tx[SIDE], ty[SIDE];
    for (int k = 0; k < SIDE; k++) { tx[k] = std::tan(q * ((2 * (int64_t(t.id.x) * CELLS + k - BORDER) + 1) / n - 1)); ty[k] = std::tan(q * ((2 * (int64_t(t.id.y) * CELLS + k - BORDER) + 1) / n - 1)); }
    V3 N = FACE_N[t.id.face], U = FACE_U[t.id.face], V = FACE_V[t.id.face];
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
      V3 v = N + U * tx[x] + V * ty[y]; double r = 1 / length(v), step = RADIUS[t.id.planet] * 2 * q / n * r, sx = step * (1 + tx[x] * tx[x]), sy = step * (1 + ty[y] * ty[y]);
      V3 d = v * r; double flat = std::max(std::sqrt(d.x * d.x + d.y * d.y), 1e-9); V3 east{-d.y / flat, d.x / flat, 0}, north = cross(d, east);
      frame[y * SIDE + x] = {float(sx * dot(U, east)), float(sx * dot(U, north)), float(sy * dot(V, east)), float(sy * dot(V, north))}; latitude[y * SIDE + x] = float(std::atan2(d.z, flat));
    }
    view = {SIDE, SIDE, GRAVITY[t.id.planet], ground.data(), warmth.data(), swing.data(), rain.data(), wind_e.data(), wind_n.data(), wind_turn.data(), latitude.data(), frame.data()};
  }
  TileWindow(const TileWindow&) = delete;
};

// How to use it in refinement:
//   child.snow_drift = smooth_up(settled(parent)); then lay(child).
// A tile carries the drift of its parent, exact in its whole border. Settling needs REACH more cells of ground, so the settled
// drift and the snow are exact in the inner 5 cells of the border: what smooth_up needs for the border of the child.
inline std::vector<float> settled(const Tile& t) { TileWindow in(t); settle(in.view, in.drift); return std::move(in.drift); }

inline void lay(Tile& t) {  // writes snow, snow_density and snow_age
  TileWindow in(t); std::vector<float> depth(AREA), density(AREA), age(AREA);
  float coldest = 1e9f; for (int i = 0; i < AREA; i++) coldest = std::min(coldest, in.warmth[i] - in.swing[i]);
  if (coldest < 273.15f + 12) settle(in.view, in.drift), melt(in.view, in.drift, depth, density, age);
  auto put = [&](auto* to, L l, const std::vector<float>& v) { const float s = float(1 / info(l).scale); for (int i = 0; i < AREA; i++) to[i] = std::remove_pointer_t<decltype(to)>(int(limit(v[i] * s + 0.5f, 0, sizeof *to == 1 ? 255 : 65535))); };
  put(t.raw<uint16_t>(L::snow), L::snow, depth); put(t.raw<uint8_t>(L::snow_density), L::snow_density, density); put(t.raw<uint8_t>(L::snow_age), L::snow_age, age);
}
}  // namespace cw::snow
