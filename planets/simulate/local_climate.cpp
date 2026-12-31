// The climate on the heights of a finer level: rain shadow, height, wind on crests, sun on slopes, cold air in basins. rules/local-climate.md says why.
#include "local_climate.hpp"
#include <array>
#include "climate.hpp"
#include "runs_off.hpp"
namespace cw {
namespace {
using Row = Floats;
constexpr int MONTHS = 12, WAYS = 16, AROUND = 32, ROUGH = 256, BLOCK = 32;
const double TAU = 2 * M_PI;
double cold_share(double t, double spread) { return 0.5 * std::erfc(t / (spread * M_SQRT2)); }  // part of the time below 0 C when single days differ by `spread`
double step(double x) { x = std::clamp(x, 0.0, 1.0); return x * x * (3 - 2 * x); }

// Places every few cells, for all that comes from the coarse planet run. Between them it is blended.
struct Frame {
  int n; double k;
  explicit Frame(int cells) : n(cells), k(double(ROUGH - 1) / (cells - 1)) {}
  struct Spot { int at; float w[4]; };
  Spot spot(int x, int y) const { const double u = x * k, v = y * k; const int i = std::min(ROUGH - 2, int(u)), j = std::min(ROUGH - 2, int(v)); const float a = float(u - i), b = float(v - j); return {j * ROUGH + i, {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b}}; }
  static float read(const Row& v, const Spot& s) { const float* p = &v[size_t(s.at)]; return s.w[0] * p[0] + s.w[1] * p[1] + s.w[2] * p[ROUGH] + s.w[3] * p[ROUGH + 1]; }
};
struct Turn { double xe, xn, ye, yn, area; };  // metres east and north for one cell along x and along y

void blur(Row& a, int n, int reach) {  // three running means are close to a bell curve
  Row b(a.size());
  for (int turn = 0; turn < 6; turn++) {
#pragma omp parallel for schedule(static)
    for (int y = 0; y < n; y++) {
      double sum = 0; auto v = [&](int x) { return double(a[size_t(y) * n + size_t(std::clamp(x, 0, n - 1))]); };
      for (int x = -reach; x <= reach; x++) sum += v(x);
      for (int x = 0; x < n; x++) { b[size_t(x) * n + size_t(y)] = float(sum / (2 * reach + 1)); sum += v(x + reach + 1) - v(x - reach); }
    }
    a.swap(b);
  }
}
void highest(Row& a, int n, int reach) {
  Row b(a.size());
  for (int turn = 0; turn < 2; turn++) {
#pragma omp parallel for schedule(static)
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { float m = 0; for (int k = std::max(0, x - reach); k <= std::min(n - 1, x + reach); k++) m = std::max(m, a[size_t(y) * n + size_t(k)]); b[size_t(x) * n + size_t(y)] = m; }
    a.swap(b);
  }
}
}  // namespace

void local_climate(Piece& p, const Facts& f) {
  const ClimateRules r = climate_rules(f); const int n = int(p.side); const size_t cells = size_t(n) * n; const Frame frame(n); constexpr size_t NODES = size_t(ROUGH) * ROUGH;
  const double radius = p.grid.radius, cell = M_PI / 2 / double(p.grid.n) * radius, dry_fall = r.gravity / r.heat, plain = 0.56 * dry_fall, crest = 0.41 * dry_fall;  // K/m: ground of a plain that lies high, and of a mountain in the free air
  const bool wet_world = f.blows() && f.sea > 0, settled = wet_world && p.grid.level > 5;  // the rain shadow is worked out at level 5 and only read below it
  const Row& ground = p.in("ground"); Row high(cells);
#pragma omp parallel for
  for (size_t c = 0; c < cells; c++) high[c] = std::max(0.f, ground[c]);

  // The months of the planet run round each rough place. That run knows whole land or whole sea a few hundred kilometres wide: air of the one reaches some 100 km into the other.
  enum { WARM, RAIN, EAST, NORTH, SQUARE, MID, TOP, KINDS };
  const char* names[KINDS] = {"warmth_", "rain_", "wind_e_", "wind_n_", "wind_square_", "air_2500_", "air_5000_"}; const double reach[KINDS] = {100e3, 150e3, 25e3, 25e3, 25e3, 100e3, 100e3};
  std::vector<Row> month[KINDS]; for (auto& kind : month) kind.assign(MONTHS, Row(NODES));
  std::vector<Turn> turn(NODES); Row latitude(NODES), shine(NODES), base(NODES);
  {
    std::vector<Piece::Far> from[KINDS]; for (int k = 0; k < KINDS; k++) for (int m = 1; m <= MONTHS; m++) from[k].push_back(p.far(names[k] + std::to_string(m)));
    const int run = from[WARM][0].grid.level; const Piece::Far light = p.far("sunlight", run), land = p.far("ground", run);  // the months hold at the height of the land of their own level
#pragma omp parallel for schedule(dynamic, 2)
    for (int j = 0; j < ROUGH; j++) for (int i = 0; i < ROUGH; i++) {
      const size_t o = size_t(j) * ROUGH + size_t(i); const int x = std::clamp(int(std::lround(i / frame.k)), 0, n - 1), y = std::clamp(int(std::lround(j / frame.k)), 0, n - 1);
      const V3 d = p.middle(size_t(y) * n + size_t(x)), e = Grid::east(d), v = Grid::north(d); latitude[o] = float(Grid::latitude(d));
      const int x0 = std::max(0, x - 1), x1 = std::min(n - 1, x + 1), y0 = std::max(0, y - 1), y1 = std::min(n - 1, y + 1);
      const V3 a = (p.middle(size_t(y) * n + size_t(x1)) - p.middle(size_t(y) * n + size_t(x0))) * (radius / (x1 - x0)), b = (p.middle(size_t(y1) * n + size_t(x)) - p.middle(size_t(y0) * n + size_t(x))) * (radius / (y1 - y0));
      turn[o] = {dot(a, e), dot(a, v), dot(b, e), dot(b, v), 0}; turn[o].area = turn[o].xe * turn[o].yn - turn[o].xn * turn[o].ye;
      if (!(turn[o].area > 0.2 * cell * cell)) turn[o] = {cell, 0, 0, cell, cell * cell};  // round a corner of the cube there are no such cells
      double last = -1; std::array<int64_t, 169> near; std::array<double, 169> share;
      double sunny = 0, lies = 0;
      for (int kind : {EAST, NORTH, SQUARE, WARM, MID, TOP, RAIN}) {
        if (reach[kind] != last) {
          last = reach[kind]; double all = 0;
          for (int q = 0; q < 169; q++) { const double s = (q % 13 - 6) / 3.0, t = (q / 13 - 6) / 3.0; const V3 at = unit(d * radius + e * (s * last) + v * (t * last)); near[size_t(q)] = land.cell(at); all += share[size_t(q)] = std::exp(-(s * s + t * t) / 2); }
          for (double& s : share) s /= all;
        }
        for (int m = 0; m < MONTHS; m++) { double sum = 0; for (size_t q = 0; q < 169; q++) sum += share[q] * (from[kind][size_t(m)].v[size_t(near[q])] + (kind == WARM ? 0.0060 * std::max(0.f, land.v[size_t(near[q])]) : 0)); month[kind][size_t(m)][o] = float(sum); }
        if (kind == WARM) for (size_t q = 0; q < 169; q++) sunny += share[q] * light.v[size_t(near[q])], lies += share[q] * std::max(0.f, land.v[size_t(near[q])]);
      }
      shine[o] = float(sunny); base[o] = float(lies);
    }
  }

  // Rain. Air as full of water as it can be climbs, loses what it cannot hold, and comes down dry (Smith and Evans 2007). Cloud needs time to become drops and drops to fall
  // (Smith and Barstad 2004: 1000 s each). A slow wind goes round a high range instead of over it. Worked out for 16 winds of the grid; the months say how much each of them counts.
  Row rain(cells, 1.f);
  if (wet_world && !settled) {
    constexpr double SPEED = 12, FALL = 1.5 / 3600, HOLDS = 2500, FULL = 0.85, SHARE = 0.5;  // m/s; kg/m2/s on flat land; m of height that halve the water in the air, nearly; share of what it can hold in a storm; share of the water squeezed out over a rise that becomes rain
    std::vector<Row> weight(WAYS, Row(NODES)); Row annual(NODES);
#pragma omp parallel for schedule(static)
    for (size_t o = 0; o < NODES; o++) {
      double all = 1e-9, mean = 0; double got[WAYS] = {};
      for (size_t m = 0; m < MONTHS; m++) {
        const double fall = month[RAIN][m][o], e = 2 * month[EAST][m][o], v = 2 * month[NORTH][m][o]; mean += month[WARM][m][o] / MONTHS;  // storms blow twice as fast as the ground wind, and from every side round it
        for (int k = 0; k < 16; k++) {
          const double a = e + 8 * std::cos(TAU / 16 * (k + 0.3)), b = v + 8 * std::sin(TAU / 16 * (k + 0.3)); const Turn& t = turn[o];
          const double x = (a * t.yn - b * t.ye) / t.area, y = (b * t.xe - a * t.xn) / t.area, way = std::atan2(y, x) / TAU * WAYS + WAYS; const int i = int(way); const double f = way - i, w = fall * std::hypot(a, b);
          got[i % WAYS] += (1 - f) * w; got[(i + 1) % WAYS] += f * w; all += w;
        }
      }
      annual[o] = float(mean); for (size_t k = 0; k < WAYS; k++) weight[k][o] = float(got[k] / all);
    }
    Row hill = high, top = high; highest(top, n, std::max(1, int(30e3 / cell))); if (cell < 1500) blur(hill, n, int(1500 / cell));
    std::fill(rain.begin(), rain.end(), 0.f); std::vector<Row> parts(WAYS);
#pragma omp parallel for schedule(dynamic, 1)
    for (int way = 0; way < WAYS; way++) {
      Row& out = parts[size_t(way)]; out.resize(cells); const double dx = std::cos(TAU * way / WAYS), dy = std::sin(TAU * way / WAYS); const bool across = std::fabs(dx) > std::fabs(dy) + 1e-9; const double along = across ? dx : dy, side = (across ? dy : dx) / std::fabs(along);
      Row water = Row(size_t(n)), cloud = water, water2 = water, cloud2 = water;
      for (int k = 0; k < n; k++) {
        const int a = along > 0 ? k : n - 1 - k;
        for (int b = 0; b < n; b++) {
          const int x = across ? a : b, y = across ? b : a; const size_t c = size_t(y) * n + size_t(x); const Frame::Spot s = frame.spot(x, y); const Turn& g = turn[size_t(s.at)];
          const double sx = across ? 1 : side, sy = across ? side : 1, ds = std::hypot(g.xe * sx + g.ye * sy, g.xn * sx + g.yn * sy), t = Frame::read(annual, s);
          const double grow = 1 - std::exp(-ds / (SPEED * 3e4)), drop = 1 - std::exp(-ds / (SPEED * 2000)), dry = 1 - std::exp(-ds / (SPEED * 1500));
          const double most = 610.78 * std::exp(r.latent / r.vapour * (1 / r.freezing - 1 / t)) / (r.vapour * t) * HOLDS * std::exp(-double(hill[c]) / HOLDS); double q = FULL * most, w = 0;
          if (k) { const double u = std::clamp(b - side, 0.0, n - 1.001); const size_t i = size_t(u); const double f = u - double(i); q = (1 - f) * water[i] + f * water[i + 1]; w = (1 - f) * cloud[i] + f * cloud[i + 1]; }
          q += (FULL * most - q) * grow; if (q > most) { w += SHARE * (q - most) * std::min(1.0, 1.2 * SPEED / (0.007 * std::max(200.0, double(top[c])))); q = most; }
          const double damp = q / most, falls = w * drop, lost = std::min(w - falls, (w - falls) * dry * (1 - damp)); w -= falls + lost; q += lost;
          out[c] = Frame::read(weight[size_t(way)], s) * float(std::min(1.1, std::pow(damp / FULL, 1.5)) + falls * SPEED / ds / FALL); water2[size_t(b)] = float(q); cloud2[size_t(b)] = float(w);
        }
        water.swap(water2); cloud.swap(cloud2);
      }
    }
#pragma omp parallel for schedule(static)
    for (size_t c = 0; c < cells; c++) for (const Row& q : parts) rain[c] += q[c];
    parts.clear();
    Row wide = rain; blur(wide, n, std::max(1, int(100e3 / cell)));  // the planet run already knows how much falls over some 300 km: here it is only shared out
#pragma omp parallel for schedule(static)
    for (size_t c = 0; c < cells; c++) rain[c] /= std::max(0.2f, wide[c]);
  }

  // What the wind does in a year at each rough place: the wind of the dry months, the fastest 2 hours of a hundred, how much it turns, and the wind that moves snow, for four strengths of the ground's help
  constexpr float HELP[4] = {0.6f, 1.f, 1.5f, 2.2f};
  Row dry_e(NODES), dry_n(NODES), fast_e(NODES), fast_n(NODES), turns(NODES), fall(NODES), season(NODES), daily[MONTHS]; Row snow_e[4], snow_n[4], snow_share[4]; for (int k = 0; k < 4; k++) snow_e[k].resize(NODES), snow_n[k].resize(NODES), snow_share[k].resize(NODES);
  for (Row& d : daily) d.resize(NODES);
#pragma omp parallel for schedule(dynamic, 64)
  for (size_t o = 0; o < NODES; o++) {
    double e[MONTHS], v[MONTHS], sd[MONTHS], cold[MONTHS], mean = 1e-9, lean = 0, dries = 0, snows = 1e-6;
    for (size_t m = 0; m < MONTHS; m++) {
      e[m] = month[EAST][m][o]; v[m] = month[NORTH][m][o]; sd[m] = std::sqrt(std::max(0.0, (month[SQUARE][m][o] - e[m] * e[m] - v[m] * v[m]) / 2) + 2.2 * 2.2);  // the planet run sees no weather smaller than some 500 km
      mean += month[RAIN][m][o] / MONTHS; lean -= month[RAIN][m][o] * 2 / MONTHS * std::cos(TAU * (double(m) - 0.7) / 12); cold[m] = cold_share(month[WARM][m][o] - plain * base[o] - r.freezing, 4); snows += cold[m];
    }
    fall[o] = float(mean); season[o] = float(std::clamp((latitude[o] > 0 ? 1 : -1) * lean / mean, -1.0, 1.0));
    for (size_t m = 0; m < MONTHS; m++) { const double w = std::max(0.02, 1 - month[RAIN][m][o] / mean); dries += w; dry_e[o] += float(w * e[m]); dry_n[o] += float(w * v[m]); }
    dry_e[o] /= float(dries); dry_n[o] /= float(dries);
    float bin[64] = {}, bx[64] = {}, by[64] = {}; double fe = 0, fn = 0, ff = 1e-9;
    for (int k = 0; k < 24; k++) {
      const double co = std::cos(TAU / 24 * k), si = std::sin(TAU / 24 * k);
      for (int j = 0; j < 12; j++) {
        const double u = (j + 0.5) / 12 * 3.6, q = u * std::exp(-u * u / 2) * 0.3 / 24;
        for (size_t m = 0; m < MONTHS; m++) {
          const double a = e[m] + sd[m] * u * co, b = v[m] + sd[m] * u * si, s = std::sqrt(a * a + b * b); const int i = std::min(63, int(s * 2)); const float w = float(q / MONTHS);
          bin[i] += w; bx[i] += w * float(a); by[i] += w * float(b); fe += w * a * s; fn += w * b * s; ff += w * s * s;
          const double part = q * cold[m] / snows; for (int h = 0; h < 4; h++) if (HELP[h] * s > 5) snow_share[h][o] += float(part), snow_e[h][o] += float(part * HELP[h] * a), snow_n[h][o] += float(part * HELP[h] * b);  // only wind over 5 m/s moves snow
        }
      }
    }
    double got = 0, a = 0, b = 0, s = 0; for (int i = 63; i >= 0 && got < 0.02; i--) { got += bin[i]; a += bx[i]; b += by[i]; s += bin[i] * (i + 0.5) / 2; }
    const double l = std::max(1e-9, std::hypot(a, b)), f = s / std::max(1e-9, got); fast_e[o] = float(a / l * f); fast_n[o] = float(b / l * f); turns[o] = float(1 - std::min(1.0, std::hypot(fe, fn) / ff));
    for (size_t m = 0; m < MONTHS; m++) { const double la = latitude[o], d = std::asin(-std::sin(r.tilt * M_PI / 180) * std::cos(M_PI / 6 * (double(m) + 0.83))), h = std::acos(std::clamp(-std::tan(la) * std::tan(d), -1.0, 1.0)); daily[m][o] = float(r.sunlight / M_PI * std::max(0.0, h * std::sin(la) * std::sin(d) + std::cos(la) * std::cos(d) * std::sin(h))); }  // W/m2 above the air
  }

  // How high the land round a cell stands, seen from it
  std::vector<Row> edge(AROUND, Row(cells)); Row pool(cells);
#pragma omp parallel for schedule(dynamic, 16)
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const size_t c = size_t(y) * n + size_t(x); const float h = high[c]; if (ground[c] <= 0) continue; float rim[AROUND];
    for (int k = 0; k < AROUND; k++) {
      const double dx = std::cos(TAU * k / AROUND), dy = std::sin(TAU * k / AROUND); float t = 0, up = 0;
      for (double d = 1; d * cell < 6e4; d = d * 1.15 + 0.7) { const int u = int(std::lround(x + d * dx)), v = int(std::lround(y + d * dy)); if (u < 0 || v < 0 || u >= n || v >= n) break; const double far = d * cell; const float rise = high[size_t(v) * n + size_t(u)] - h; t = std::max(t, float((rise - far * far / (2 * radius)) / far)); if (far < 2.5e4) up = std::max(up, rise); }
      edge[size_t(k)][c] = t; rim[k] = up;
    }
    std::nth_element(rim, rim + AROUND / 4, rim + AROUND); pool[c] = rim[AROUND / 4];  // m of land that hold cold air in on three sides of four
  }

  auto put = [&](const char* s) -> Row& { return p.out(s); };
  Row &warmth = put("warmth"), &swing = put("warmth_swing"), &yearly = put("rain"), &when = put("rain_swing"), &sun = put("sunlight"), &we = put("wind_e"), &wn = put("wind_n"), &se = put("wind_strong_e"), &sn = put("wind_strong_n"), &turning = put("wind_turn"), &de = put("wind_snow_e"), &dn = put("wind_snow_n"), &often = put("wind_snow_share"), &frozen = put("frozen_days"), &left = put("snow_left"), &melt = put("melt_sun"), &wants = put("evaporation"), &runs = put("runs_off"), &bare = put("sand_dryness");
  Row near = high, around = high; blur(near, n, std::max(1, int(1000 / cell))); blur(around, n, std::max(1, int(20e3 / cell)));
#pragma omp parallel for schedule(dynamic, 1)
  for (int by = 0; by < n; by += BLOCK) for (int bx = 0; bx < n; bx += BLOCK) {
    // The way of the sun, once for each block: a direction, and which of the 32 looks around it belongs to
    struct Ray { float e, n, z; int look; }; std::vector<Ray> sky[MONTHS]; double level[MONTHS] = {}, whole = 1e-9;
    { const Frame::Spot s = frame.spot(std::min(n - 1, bx + BLOCK / 2), std::min(n - 1, by + BLOCK / 2)); const double la = Frame::read(latitude, s); const Turn& t = turn[size_t(s.at)];
      for (int m = 0; m < MONTHS; m++) for (int k = 0; k < 48; k++) {
        const double d = std::asin(-std::sin(r.tilt * M_PI / 180) * std::cos(M_PI / 6 * (m + 0.83))), h = TAU * (k + 0.5) / 48, e = -std::cos(d) * std::sin(h), v = std::sin(d) * std::cos(la) - std::cos(d) * std::sin(la) * std::cos(h), z = std::sin(d) * std::sin(la) + std::cos(d) * std::cos(la) * std::cos(h);
        if (z > 0.01) { const double x = (e * t.yn - v * t.ye) / t.area, y = (v * t.xe - e * t.xn) / t.area; sky[m].push_back({float(e), float(v), float(z), (int(std::lround(std::atan2(y, x) / TAU * AROUND)) + AROUND) % AROUND}); level[m] += z; whole += z; }
      } }
    for (int y = by; y < std::min(n, by + BLOCK); y++) for (int x = bx; x < std::min(n, bx + BLOCK); x++) {
      const size_t c = size_t(y) * n + size_t(x); if (p.part[c] == NOTHING) continue;
      const Frame::Spot s = frame.spot(x, y); const auto get = [&](const Row& v) { return double(Frame::read(v, s)); }; const Turn& t = turn[size_t(s.at)]; const double h = high[c], la = get(latitude);
      const int x0 = std::max(0, x - 1), x1 = std::min(n - 1, x + 1), y0 = std::max(0, y - 1), y1 = std::min(n - 1, y + 1);
      const double ax = (high[size_t(y) * n + size_t(x1)] - high[size_t(y) * n + size_t(x0)]) / double(x1 - x0), ay = (high[size_t(y1) * n + size_t(x)] - high[size_t(y0) * n + size_t(x)]) / double(y1 - y0);
      const double ge = (ax * t.yn - ay * t.xn) / t.area, gn = (ay * t.xe - ax * t.ye) / t.area, upright = 1 / std::sqrt(1 + ge * ge + gn * gn);  // rise per metre east and north
      const double stands = 1 - std::exp(-std::max(0.0, h - around[c]) / 700), part = r.year / 86400 / MONTHS, still = step(pool[c] / 400.0); double T[MONTHS], bright[MONTHS], light[MONTHS], hot = -1e9, chill = 1e9, mean = 0, lit = 0, days = 0, thaw = 0;
      for (int m = 0; m < MONTHS; m++) {
        double a = 0; for (const Ray& q : sky[m]) if (q.z > edge[size_t(q.look)][c] * std::sqrt(q.e * q.e + q.n * q.n)) a += std::max(0.0, upright * (q.z - ge * q.e - gn * q.n));
        bright[m] = level[m] > 0 ? a / level[m] : 1; light[m] = get(shine) * MONTHS * (0.35 * level[m] + 0.65 * a) / whole; lit += a;
        // A crest stands in the free air, which changes little between seasons; a plain has the warmth of its own ground
        const double flat = get(month[WARM][size_t(m)]), mid = get(month[MID][size_t(m)]), top = get(month[TOP][size_t(m)]); T[m] = (1 - stands) * (flat - plain * h) + stands * std::min(flat - crest * h, mid + (top - mid) * (h - 2500) / 2500) - r.freezing;
        T[m] -= 5 * still * step(1 - daily[m][size_t(s.at)] / 280.0);  // where the sun is low, cold air runs down and stays in the basins
        hot = std::max(hot, T[m]); chill = std::min(chill, T[m]); mean += T[m] / MONTHS; days += part * cold_share(T[m], 4); if (T[m] > 0) thaw += a;
      }
      warmth[c] = float(mean + r.freezing); swing[c] = float((hot - chill) / 2); frozen[c] = float(days); sun[c] = float(get(shine) * (0.35 + 0.65 * lit / whole)); melt[c] = float(get(shine) * thaw / whole * r.year / 1e6);
      const double wet = !wet_world ? 0 : settled ? double(yearly[c]) : get(fall) * rain[c], share = wet / std::max(1e-9, get(fall)); yearly[c] = float(wet); when[c] = float(get(season));
      // Wind: faster on ridges and on slopes that face it, slower in hollows and behind (Liston and Elder 2006), faster with height
      const double curve = std::clamp((h - near[c]) / 200, -0.5, 0.5), thin = 1 + 0.25 * std::min(5.0, near[c] / 1000.0); const auto help = [&](double e, double v) { const double l = std::hypot(e, v); return thin * (1 + 0.5 * curve + (l > 0 ? std::clamp((ge * e + gn * v) / l, -0.4, 0.4) : 0)); };
      { const double e = get(dry_e), v = get(dry_n), f = help(e, v); we[c] = float(e * f); wn[c] = float(v * f); } { const double e = get(fast_e), v = get(fast_n), f = help(e, v); se[c] = float(e * f); sn[c] = float(v * f); } turning[c] = float(get(turns));
      { const double f = std::clamp(help(get(snow_e[1]), get(snow_n[1])), double(HELP[0]), double(HELP[3]) - 1e-6); const int k = f < HELP[1] ? 0 : f < HELP[2] ? 1 : 2; const double u = (f - HELP[k]) / (HELP[k + 1] - HELP[k]); const auto at = [&](const Row* v) { return (1 - u) * get(v[k]) + u * get(v[k + 1]); }; const double q = at(snow_share); often[c] = float(q); de[c] = q > 1e-4 ? float(at(snow_e) / q) : 0; dn[c] = q > 1e-4 ? float(at(snow_n) / q) : 0; }
      if (!wet_world) continue;
      double falls[MONTHS]; for (int m = 0; m < MONTHS; m++) falls[m] = get(month[RAIN][size_t(m)]) * share;
      double lifts[MONTHS]; for (int m = 0; m < MONTHS; m++) lifts[m] = lifted(T[m], light[m], r);
      const SnowYear snow = snow_year(T, falls, bright, r.year / 86400); left[c] = float(snow.kept), runs[c] = float(runs_off(snow, T, lifts, r.year / 86400)); wants[c] = cw::thirst(warmth[c], swing[c], sun[c], float(la), r); const double q = std::clamp((0.40 - 0.4 * wet / wants[c]) / 0.35, 0.0, 1.0); bare[c] = float(q * q * (3 - 2 * q));
    }
  }
}
}  // namespace cw
