// The climate of one square of land, on the square's own heights: region_climate <data> <level> <folder> <latitude> <longitude> <cell m> [ice]
// Reads <folder>/ground.f32 and the months that live_climate left in <data>. Writes the layers of climate as plain rows, see rules/region-climate.md.
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <vector>
#include "../simulate/climate.hpp"
#include "frame.hpp"
#include "slope_sun.hpp"
using namespace cw;
namespace {
using Row = std::vector<float>;
constexpr int MONTHS = 12, WIDE = 160;  // a rough grid twice as wide as the square, for all that comes from the planet
struct Region {
  live::Square s; int n; double cell; Row ground; std::string folder;
  V3 at(double x, double y) const { double p[3]; s.point(x, y, p); return unit(V3{p[0], p[1], p[2]}); }
  void write(const char* name, const Row& v) const { std::ofstream(folder + "/" + name + ".f32", std::ios::binary).write(reinterpret_cast<const char*>(v.data()), std::streamsize(v.size() * 4)); }
};
struct Rough {  // from the rough grid to a place given in cells of the square
  Row v = Row(size_t(WIDE) * WIDE); double n;
  float at(double x, double y) const {
    const double k = WIDE / (2 * n), u = std::clamp((x + 0.5 * n) * k - 0.5, 0.0, WIDE - 1.001), w = std::clamp((y + 0.5 * n) * k - 0.5, 0.0, WIDE - 1.001); const int i = int(u), j = int(w); const double a = u - i, b = w - j; const float* p = &v[size_t(j) * WIDE + size_t(i)];
    return float((1 - b) * ((1 - a) * p[0] + a * p[1]) + b * ((1 - a) * p[WIDE] + a * p[WIDE + 1])); }
};
template <class Read> Rough rough(const Region& r, const World& w, double reach, Read read) {  // mean of the planet's cells around, weighed by distance (m)
  Rough o; o.n = r.n;
#pragma omp parallel for schedule(dynamic, 4)
  for (int j = 0; j < WIDE; j++) for (int i = 0; i < WIDE; i++) {
    const double x = (i + 0.5) / WIDE * 2 * r.n - 0.5 * r.n, y = (j + 0.5) / WIDE * 2 * r.n - 0.5 * r.n; double sum = 0, all = 0;
    for (int a = -6; a <= 6; a++) for (int b = -6; b <= 6; b++) { const double u = a / 3.0, v = b / 3.0, g = std::exp(-(u * u + v * v) / 2); const V3 d = live::from_game(r.at(x + u * reach / r.cell, y + v * reach / r.cell)); const FacePoint p = locate(d); auto k = [&](double c) { return std::clamp(int64_t((c + 1) / 2 * double(w.grid.n)), int64_t(0), w.grid.n - 1); }; sum += g * read(w.grid.index({p.face, k(p.a), k(p.b)}), d); all += g; }
    o.v[size_t(j) * WIDE + size_t(i)] = float(sum / all);
  }
  return o;
}
void blur(Row& a, int n, int reach) {  // three running means are close to a bell curve
  Row b(a.size());
  for (int turn = 0; turn < 6; turn++) {
#pragma omp parallel for schedule(static)
    for (int y = 0; y < n; y++) { double sum = 0; auto v = [&](int x) { return double(a[size_t(y) * n + size_t(std::clamp(x, 0, n - 1))]); }; for (int x = -reach; x <= reach; x++) sum += v(x); for (int x = 0; x < n; x++) { b[size_t(x) * n + size_t(y)] = float(sum / (2 * reach + 1)); sum += v(x + reach + 1) - v(x - reach); } }
    a.swap(b);
  }
}
// Rain of one storm wind. Air as full of water as it can be climbs, loses what it cannot hold, and comes down dry (Smith and Evans 2007).
// Cloud needs time to become drops and drops to fall (Smith and Barstad 2004: 1000 s each). A slow wind goes round a high range instead of over it.
struct Storm { double e, n, share, fall; };  // m/s, part of the storms, kg/m2/s that falls on flat land
void rain_of(const Storm& w, const Row& h, const Row& top, const Rough& warm, const Region& r, int n, int step, Row& out) {
  const double speed = std::hypot(w.e, w.n), cell = r.cell * step; const bool across = std::fabs(w.e) > std::fabs(w.n); const double along = across ? w.e : w.n, side = (across ? w.n : w.e) / std::fabs(along), ds = cell * std::sqrt(1 + side * side);
  const double full = 0.9, holds = 2500, grow = 1 - std::exp(-ds / (speed * 3e4)), drop = 1 - std::exp(-ds / (speed * 2000)), dry = 1 - std::exp(-ds / (speed * 1500));
  Row water(n), cloud(n), water2(n), cloud2(n);
  for (int k = 0; k < n; k++) {
    const int a = along > 0 ? k : n - 1 - k;
    for (int b = 0; b < n; b++) {
      const size_t o = across ? size_t(b) * n + size_t(a) : size_t(a) * n + size_t(b); const double x = (across ? a : b) * step - 0.5 * r.n, y = (across ? b : a) * step - 0.5 * r.n, t = warm.at(x, y) - 273.15;
      const double most = 611 * std::exp(17.27 * t / (t + 237.3)) / (461.5 * (t + 273.15)) * holds * std::exp(-double(h[o]) / holds);
      double q = full * most, c = 0;
      if (k) { const double p = std::clamp(b - side, 0.0, n - 1.001); const int i = int(p); const double f = p - i; q = (1 - f) * water[i] + f * water[i + 1]; c = (1 - f) * cloud[i] + f * cloud[i + 1]; }
      q += (full * most - q) * grow; if (q > most) { c += (q - most) * std::min(1.0, 1.2 * speed / (0.007 * std::max(200.0, double(top[o])))); q = most; }
      const double damp = q / most, falls = c * drop, lost = std::min(c - falls, (c - falls) * dry * (1 - damp)); c -= falls + lost; q += lost;
      out[o] += float(w.share * (w.fall * std::min(1.1, std::pow(damp / full, 3)) + falls * speed / ds)); water2[b] = float(q); cloud2[b] = float(c);
    }
    water.swap(water2); cloud.swap(cloud2);
  }
}
}  // namespace
int main(int argc, char** argv) {
  if (argc < 7) return 2;
  World w(argv[1], PELAGOS, atoi(argv[2])); const ClimateRules rules = live::climate_rules(argc > 7); Region r; r.folder = argv[3]; r.cell = atof(argv[6]);
  { std::ifstream f(r.folder + "/ground.f32", std::ios::binary | std::ios::ate); const size_t count = size_t(f.tellg()) / 4; r.ground.resize(count); f.seekg(0); f.read(reinterpret_cast<char*>(r.ground.data()), std::streamsize(count * 4)); r.n = int(std::lround(std::sqrt(double(count)))); if (!f || size_t(r.n) * r.n != count) { fprintf(stderr, "no square ground.f32\n"); return 1; } }
  r.s = live::square(atof(argv[4]), atof(argv[5]), r.n, r.cell); const int n = r.n; const size_t cells = size_t(n) * n;
  const V3 ax{r.s.e[0], r.s.e[1], r.s.e[2]}, ay{r.s.f[0], r.s.f[1], r.s.f[2]};
  auto ground = w.field("ground"), light = w.field("sunlight");
  std::vector<Rough> warm, wet, we, wn, sq, mid, high;
  for (int m = 1; m <= MONTHS; m++) {
    auto name = [&](const char* s) { return w.field(s + std::to_string(m)); }; auto t = name("warmth_"), p = name("rain_"), e = name("wind_e_"), v = name("wind_n_"), s = name("wind_square_"), low = name("air_2500_"), far = name("air_5000_");
    auto blow = [&](int64_t c, V3 d, V3 a) { return dot(live::to_game(Grid::east(d) * e[c] + Grid::north(d) * v[c]), a); };
    // The planet run knows only whole land or whole sea 490 km wide. Air of the one reaches some 100 km into the other.
    warm.push_back(rough(r, w, 100e3, [&](int64_t c, V3) { return t[c] + 0.006 * std::max(0.f, ground[c]); })); mid.push_back(rough(r, w, 100e3, [&](int64_t c, V3) { return low[c]; })); high.push_back(rough(r, w, 100e3, [&](int64_t c, V3) { return far[c]; }));
    wet.push_back(rough(r, w, 150e3, [&](int64_t c, V3) { return p[c]; }));
    we.push_back(rough(r, w, 25e3, [&](int64_t c, V3 d) { return blow(c, d, ax); })); wn.push_back(rough(r, w, 25e3, [&](int64_t c, V3 d) { return blow(c, d, ay); })); sq.push_back(rough(r, w, 25e3, [&](int64_t c, V3) { return s[c]; }));
  }
  const Rough shine = rough(r, w, 60e3, [&](int64_t c, V3) { return light[c]; }), old = rough(r, w, 10e3, [&](int64_t c, V3) { return std::max(0.f, ground[c]); });
  // Rain, on a grid twice as wide so that the storm has its weather before it comes in
  const int step = std::max(1, n / 512), big = 2 * n / step; Row hill(size_t(big) * big), top;
#pragma omp parallel for schedule(static)
  for (int y = 0; y < big; y++) for (int x = 0; x < big; x++) { const int u = x * step - n / 2, v = y * step - n / 2; const bool in = u >= 0 && v >= 0 && u < n && v < n; const int a = std::clamp(u, 0, n - 1), b = std::clamp(v, 0, n - 1); const float edge = std::max(0.f, r.ground[size_t(b) * n + a]);
    hill[size_t(y) * big + x] = in ? edge : float(std::max(0.0, old.at(u, v) + (edge - old.at(a, b)) * std::exp(-std::hypot(u - a, v - b) * r.cell / 40e3))); }  // outside goes over to the planet's land
  { top = hill; const int reach = int(30e3 / (r.cell * step)); Row b(top.size()); for (int turn = 0; turn < 2; turn++) {
#pragma omp parallel for schedule(static)
      for (int y = 0; y < big; y++) for (int x = 0; x < big; x++) { float m = 0; for (int k = std::max(0, x - reach); k <= std::min(big - 1, x + reach); k++) m = std::max(m, top[size_t(y) * big + k]); b[size_t(x) * big + y] = m; }
      top.swap(b); } }
  blur(hill, big, std::max(1, int(1500 / (r.cell * step))));
  std::vector<Row> rain(MONTHS, Row(cells)); double flat = 0, all = 0;
#pragma omp parallel for schedule(dynamic, 1)
  for (int m = 0; m < MONTHS; m++) {
    Row sum(hill.size()); const double fall = 1.5 / 3600, e = 2 * we[m].at(n / 2, n / 2), v = 2 * wn[m].at(n / 2, n / 2);  // it rains 1.5 mm an hour on flat land; storms blow twice as fast as the ground wind, from every side round it
    for (int k = 0; k < 16; k++) rain_of({e + 8 * std::cos(M_PI / 8 * (k + 0.3)), v + 8 * std::sin(M_PI / 8 * (k + 0.3)), 1 / 16., fall}, hill, top, warm[m], r, big, step, sum);
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const double a = double(x + n / 2) / step, b = double(y + n / 2) / step; const int i = std::min(big - 2, int(a)), j = std::min(big - 2, int(b)); const double f = a - i, g = b - j; const float* p = &sum[size_t(j) * big + i];
      rain[m][size_t(y) * n + x] = float(((1 - g) * ((1 - f) * p[0] + f * p[1]) + g * ((1 - f) * p[big] + f * p[big + 1])) / fall * wet[m].at(x, y)); }
  }
  for (int m = 0; m < MONTHS; m++) for (size_t c = 0; c < cells; c += 7) flat += wet[m].at(double(c % n), double(c / n)), all += rain[m][c];
  // Sunlight on the slope, with the shade of the land around
  const live::SlopeSun path(r.s, rules); double level = 0; for (double l : path.level) level += l; constexpr int AROUND = 32; std::vector<Row> edge(AROUND, Row(cells));
#pragma omp parallel for schedule(dynamic, 1)
  for (int k = 0; k < AROUND; k++) { const double dx = std::cos(2 * M_PI * k / AROUND), dy = std::sin(2 * M_PI * k / AROUND);
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const float h = std::max(0.f, r.ground[size_t(y) * n + x]); float t = 0; for (double d = 1; d * r.cell < 6e4; d = d * 1.15 + 0.7) { const int u = int(std::lround(x + d * dx)), v = int(std::lround(y + d * dy)); if (u < 0 || v < 0 || u >= n || v >= n) break; t = std::max(t, float((r.ground[size_t(v) * n + u] - h - d * d * r.cell * r.cell / (2 * live::RADIUS)) / (d * r.cell))); } edge[k][size_t(y) * n + x] = t; } }
  // Everything that is decided cell by cell
  std::vector<int> dry; { std::vector<double> p(MONTHS); double mean = 0; for (int m = 0; m < MONTHS; m++) mean += (p[m] = wet[m].at(n / 2, n / 2)) / MONTHS; for (int m = 0; m < MONTHS; m++) if (p[m] < mean / 2) dry.push_back(m); }
  Row warmth(cells), swing(cells), yearly(cells), sun(cells), be(cells), bn(cells), se(cells), sn(cells), turn(cells), frozen(cells), left(cells), thirst(cells), bare(cells), melt(cells), late(cells), de(cells), dn(cells), often(cells); std::vector<Row> month_e(MONTHS, Row(cells)), month_n(MONTHS, Row(cells));
  Row wide(r.ground); for (float& h : wide) h = std::max(0.f, h);
  Row near = wide, around = wide; blur(near, n, std::max(1, int(1000 / r.cell))); blur(around, n, std::max(1, int(20e3 / r.cell)));
#pragma omp parallel for schedule(dynamic, 4)
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const size_t c = size_t(y) * n + x; const double h = wide[c]; const int x0 = std::max(0, x - 1), x1 = std::min(n - 1, x + 1), y0 = std::max(0, y - 1), y1 = std::min(n - 1, y + 1);
    const double gx = (wide[size_t(y) * n + x1] - wide[size_t(y) * n + x0]) / ((x1 - x0) * r.cell), gy = (wide[size_t(y1) * n + x] - wide[size_t(y0) * n + x]) / ((y1 - y0) * r.cell);
    double T[MONTHS], hot = -1e9, cold = 1e9, mean = 0, fall = 0, lit = 0, days = 0, thaw = 0, bright[MONTHS]; const double stands = 1 - std::exp(-std::max(0.0, h - around[c]) / 700); const double part = rules.year / 86400 / MONTHS;
    for (int m = 0; m < MONTHS; m++) {
      { // a crest stands in the free air, which changes little between seasons; a plain has the warmth of its own ground
        const double a = mid[m].at(x, y), b = high[m].at(x, y); T[m] = (1 - stands) * (warm[m].at(x, y) - 0.0055 * h) + stands * std::min(warm[m].at(x, y) - 0.0040 * h, a + (b - a) * (h - 2500) / 2500) - 273.15; }
      hot = std::max(hot, T[m]); cold = std::min(cold, T[m]); mean += T[m] / MONTHS; fall += rain[m][c] / MONTHS; days += part * 0.5 * std::erfc(T[m] / (4 * M_SQRT2));
      const double s = path.sum(gx, gy, m, [&](const live::SlopeSun::Ray& q) { return q.z > edge[size_t(std::lround(std::atan2(q.y, q.x) / (2 * M_PI) * AROUND) + AROUND) % AROUND][c] * std::hypot(q.x, q.y); }); lit += s; bright[m] = s / path.level[m]; if (T[m] > 0) thaw += s;
    }
    // Wind: faster on ridges and on slopes that face it, slower in hollows and behind (Liston and Elder 2006), faster with height
    const double curve = std::clamp((h - near[c]) / 200, -0.5, 0.5), high = 1 + 0.25 * std::min(5.0, near[c] / 1000.0);
    auto terrain = [&](double e, double v) { const double s = std::hypot(e, v); return s > 0 ? high * (1 + 0.5 * curve + std::clamp((gx * e + gy * v) / s, -0.4, 0.4)) : high; };
    double E = 0, V = 0; for (int m = 0; m < MONTHS; m++) { const double e = we[m].at(x, y), v = wn[m].at(x, y), f = terrain(e, v); month_e[m][c] = float(e * f); month_n[m][c] = float(v * f); }
    for (int m : dry) E += month_e[m][c] / double(dry.size()), V += month_n[m][c] / double(dry.size());
    // The fastest 2 hours of a hundred: each month's winds are a round cloud about its mean
    { double e[MONTHS], v[MONTHS], sd[MONTHS], fe = 0, fv = 0, ff = 0; for (int m = 0; m < MONTHS; m++) { e[m] = we[m].at(x, y); v[m] = wn[m].at(x, y); sd[m] = std::sqrt(std::max(0.0, (sq[m].at(x, y) - e[m] * e[m] - v[m] * v[m]) / 2) + 2.2 * 2.2); }  // the run sees no weather smaller than 490 km
      float bin[64] = {}, bx[64] = {}, by[64] = {};
      for (int m = 0; m < MONTHS; m++) for (int k = 0; k < 24; k++) for (int j = 0; j < 12; j++) { const double u = (j + 0.5) / 12 * 3.6, p = u * std::exp(-u * u / 2) * 0.3 / 24 / MONTHS, a = e[m] + sd[m] * u * std::cos(M_PI / 12 * k), b = v[m] + sd[m] * u * std::sin(M_PI / 12 * k), s = std::hypot(a, b); const int i = std::min(63, int(s * 2)); bin[i] += float(p); bx[i] += float(p * a); by[i] += float(p * b); fe += p * a * s; fv += p * b * s; ff += p * s * s; }
      double got = 0, a = 0, b = 0, s = 0; for (int i = 63; i >= 0 && got < 0.02; i--) { got += bin[i]; a += bx[i]; b += by[i]; s += bin[i] * (i + 0.5) / 2; } const double l = std::max(1e-9, std::hypot(a, b)), f = terrain(a, b) * s / std::max(1e-9, got); se[c] = float(a / l * f); sn[c] = float(b / l * f); turn[c] = float(1 - std::min(1.0, std::hypot(fe, fv) / ff));
      double p = 0, de_ = 0, dn_ = 0, fast = 0, every = 0;  // the hours over 5 m/s of the snow months 11 to 3: only they move snow
      for (int m : {10, 11, 0, 1, 2}) for (int k = 0; k < 24; k++) for (int j = 0; j < 12; j++) { const double u = (j + 0.5) / 12 * 3.6, q = u * std::exp(-u * u / 2), a1 = e[m] + sd[m] * u * std::cos(M_PI / 12 * k), b1 = v[m] + sd[m] * u * std::sin(M_PI / 12 * k), f1 = terrain(a1, b1), s1 = f1 * std::hypot(a1, b1); every += q; if (s1 > 5) p += q, de_ += q * f1 * a1, dn_ += q * f1 * b1, fast += q * s1; }
      if (p > 0) { const double l1 = std::max(1e-9, std::hypot(de_, dn_)); de[c] = float(de_ / l1 * fast / p); dn[c] = float(dn_ / l1 * fast / p); often[c] = float(p / every); } }
    // Snow: what falls below 1 C stays, and each degree above 0 melts 4.5 mm a day on level ground, more in the sun
    double snow = 0, kept = 0; for (int year = 0; year < 3; year++) { const double before = snow; for (int m = 0; m < MONTHS; m++) { const double sd = 4, z = (T[m] - 1) / sd, u = T[m] / sd, warmer = sd * (std::exp(-u * u / 2) / std::sqrt(2 * M_PI) + u * 0.5 * std::erfc(-u / M_SQRT2)); snow = std::max(0.0, snow + rain[m][c] / MONTHS * 0.5 * std::erfc(z / M_SQRT2) - 4.5 * warmer * part * (0.4 + 0.6 * bright[m])); if (m == 1) late[c] = float(snow); } kept = snow - before; }
    warmth[c] = float(mean + 273.15); swing[c] = float((hot - cold) / 2); yearly[c] = float(fall); sun[c] = float(shine.at(x, y) * (0.35 + 0.65 * lit / level)); be[c] = float(E); bn[c] = float(V); frozen[c] = float(days); melt[c] = float(shine.at(x, y) * thaw / level * rules.year / 1e6); left[c] = float(kept);
    thirst[c] = live::thirst(warmth[c], swing[c], sun[c], float(path.latitude), rules); const double t = std::clamp((0.40 - 0.4 * fall / thirst[c]) / 0.35, 0.0, 1.0); bare[c] = float(t * t * (3 - 2 * t));
  }
  r.write("warmth", warmth); r.write("warmth_swing", swing); r.write("rain", yearly); r.write("sunlight", sun); r.write("wind_e", be); r.write("wind_n", bn); r.write("wind_strong_e", se); r.write("wind_strong_n", sn); r.write("wind_turn", turn); r.write("frozen_days", frozen); r.write("snow_left", left); r.write("melt_sun", melt); r.write("snow_02", late); r.write("wind_snow_e", de); r.write("wind_snow_n", dn); r.write("wind_snow_share", often); r.write("evaporation", thirst); r.write("sand_dryness", bare);
  for (int m = 0; m < MONTHS; m++) { char s[32]; snprintf(s, sizeof s, "wind_e_%02d", m + 1); r.write(s, month_e[m]); snprintf(s, sizeof s, "wind_n_%02d", m + 1); r.write(s, month_n[m]); snprintf(s, sizeof s, "rain_%02d", m + 1); r.write(s, rain[m]); }
  // What to tell the others
  { size_t c = 0; for (size_t k = 0; k < cells; k++) if (std::fabs(r.ground[k] - 5500) < std::fabs(r.ground[c] - 5500)) c = k;  // snow by month at one cell near 5500 m
    printf("%.0f m, %.1f C a year. Month: warmth C, rain and snow mm\n", r.ground[c], warmth[c] - 273.15); const double stands = 1 - std::exp(-std::max(0.0, double(wide[c] - around[c])) / 700); const int x = int(c % size_t(n)), y = int(c / size_t(n));
    for (int m = 0; m < MONTHS; m++) printf("%2d: %5.1f %4.0f\n", m + 1, (1 - stands) * (warm[m].at(x, y) - 0.0055 * wide[c]) + stands * (mid[m].at(x, y) + (high[m].at(x, y) - mid[m].at(x, y)) * (wide[c] - 2500) / 2500) - 273.15, rain[m][c] / 12); }
  printf("rain: %.0f mm a year with the range, %.0f without; dry months:", all / (12. * double(cells / 7 + 1)), flat / (12. * double(cells / 7 + 1))); for (int m : dry) printf(" %d", m + 1); printf("\n");
  double land = 0, arid = 0, hyper = 0; for (size_t c = 0; c < cells; c++) if (r.ground[c] > 0) land++, arid += yearly[c] < 0.2f * thirst[c], hyper += yearly[c] < 0.05f * thirst[c]; printf("land that is desert (rain below a fifth of thirst): %.1f%%, true sand desert (below a twentieth) %.1f%%\n", 100 * arid / land, 100 * hyper / land);
  for (int side = 0; side < 2; side++) for (int k = 0; k < 14; k++) {  // the front of the range is where more rain falls than on flat land
    double on = 0, of = 0, q = 0, t = 0, d = 0; for (size_t c = 0; c < cells; c++) if (r.ground[c] > 0 && int(r.ground[c] / 500) == k && (yearly[c] < 1.3f * flat / (12. * double(cells / 7 + 1))) == bool(side)) of++, on += left[c] > 1, q += yearly[c], t += warmth[c] - 273.15, d += swing[c];
    if (of > 50) printf("%s %5d m: snow all year on %3.0f%%, rain %4.0f mm, %5.1f C +- %.1f\n", side ? "dry" : "wet", k * 500, 100 * on / of, q / of, t / of, d / of); }
}
