// Glaciers and snow on one square of new land, whose rows run along its own north. Reads what crust, climate and rivers left in a folder, writes its own layers to FOLDER/ice.
// gulf-ice glaciers FOLDER LATITUDE LONGITUDE CELLS CELL_M     what the ice ages did: ground, loose, moraine, ice that is left
// gulf-ice snow FOLDER LATITUDE LONGITUDE CELLS CELL_M DAY     DAY: of the snow shown, as a share of the year since midwinter
// Then the same five for each wider square round this one, the finest first. A layer that FOLDER lacks comes from them: the climate, and the snow that wider shapes have moved.
// Layers: planets/state/layers.def, as plain rows of NAME.f32 (values) or NAME.u8 (stored form)
#include <sys/stat.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include "../simulate/ice.hpp"
#include "frame.hpp"
#include "squares.hpp"
using namespace cw;
using Field = std::vector<float>;
struct Part { std::string folder; live::Square square; };
static Part own; static std::vector<Part> wider; static std::string folder; static int cells; static double cell;
static const LayerInfo& layer(const std::string& name) { for (auto& l : LAYERS) if (name == l.name) return l; throw std::runtime_error("no layer " + name); }

static bool load(const std::string& path, const std::string& name, Field& v) {
  if (FILE* f = fopen((path + "/" + name + ".f32").c_str(), "rb")) { bool ok = fread(v.data(), 4, v.size(), f) == v.size(); fclose(f); if (!ok) throw std::runtime_error("too short: " + name); return true; }
  FILE* f = fopen((path + "/" + name + ".u8").c_str(), "rb"); if (!f) return false;
  std::vector<uint8_t> b(v.size()); bool ok = fread(b.data(), 1, b.size(), f) == b.size(); fclose(f); if (!ok) throw std::runtime_error("too short: " + name);
  for (size_t i = 0; i < v.size(); i++) v[i] = float(b[i] * layer(name).scale + layer(name).offset);
  return true;
}
static std::array<float, 4> curve(float t) { return {(((2 - t) * t - 1) * t) / 2, ((3 * t - 5) * t * t + 2) / 2, (((4 - 3 * t) * t + 1) * t) / 2, (t - 1) * t * t / 2}; }
static bool load_wider(const std::string& name, Field& v, const std::string& beside = "") {  // a smooth curve through the cells of the wider square
  const live::Square& a = own.square; live::Square b{}; Field w;
  for (const Part& p : wider) { w.resize(size_t(p.square.n) * p.square.n); if ((beside.empty() || load(p.folder, beside, w)) && load(p.folder, name, w)) { b = p.square; break; } }
  if (!b.n) return false;
#pragma omp parallel for
  for (int y = 0; y < a.n; y++) for (int x = 0; x < a.n; x++) {
    double p[3], u = 0, q = 0; a.point(x, y, p); for (int k = 0; k < 3; k++) u += p[k] * b.e[k], q += p[k] * b.f[k];
    u = std::clamp(u / b.cell + 0.5 * b.n - 0.5, 1.0, b.n - 2.001); q = std::clamp(q / b.cell + 0.5 * b.n - 0.5, 1.0, b.n - 2.001); const int i = int(u), j = int(q); const auto wx = curve(float(u - i)), wy = curve(float(q - j));
    float s = 0; for (int m = 0; m < 4; m++) for (int l = 0; l < 4; l++) s += wx[l] * wy[m] * w[size_t(j + m - 1) * b.n + i + l - 1]; v[size_t(y) * a.n + x] = s;
  }
  return true;
}
static Field read(const std::string& name, float missing = NAN) {
  Field v(size_t(cells) * cells, missing);
  if (!load(folder, name, v) && !load_wider(name, v) && std::isnan(missing)) throw std::runtime_error("missing layer " + name);
  return v;
}
static void write(const std::string& name, const Field& v) {
  FILE* f = fopen((folder + "/ice/" + name + ".f32").c_str(), "wb"); if (!f || fwrite(v.data(), 4, v.size(), f) != v.size() || fclose(f)) throw std::runtime_error("cannot write " + name);
}
static Field shrink(const Field& v, int n, int k) {  // means over k x k cells
  const int m = n / k; Field out(size_t(m) * m);
#pragma omp parallel for
  for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) { double s = 0; for (int b = 0; b < k; b++) for (int a = 0; a < k; a++) s += v[size_t(y * k + b) * n + x * k + a]; out[size_t(y) * m + x] = float(s / k / k); }
  return out;
}
static Field grow(const Field& v, int m, int k) {  // a smooth curve through the coarse cells
  if (k == 1) return v;
  const int n = m * k; Field out(size_t(n) * n); std::vector<std::array<float, 4>> w(k); std::vector<int> first(k);
  for (int a = 0; a < k; a++) { float t = (a + 0.5f) / k - 0.5f; first[a] = t < 0 ? -2 : -1; w[a] = curve(t - std::floor(t)); }
  auto at = [&](int x, int y) { return v[size_t(std::clamp(y, 0, m - 1)) * m + std::clamp(x, 0, m - 1)]; };
#pragma omp parallel for
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const int p = x / k + first[x % k], q = y / k + first[y % k]; float s = 0; for (int b = 0; b < 4; b++) for (int a = 0; a < 4; a++) s += w[x % k][a] * w[y % k][b] * at(p + a, q + b); out[size_t(y) * n + x] = s; }
  return out;
}

struct Climate { Field warmth, swing, rain, wind_e, wind_n; };  // K, K, mm/year, and the part of the wind that moves snow, m/s toward the true east and north
struct Land { Field ground, loose, hardness, wind_turn; Climate today, cold; };
struct Place { std::vector<snow::Frame> frame; Field latitude; };  // the square's axes against the true east and north, with `edge` more cells on each side
static Place place(const live::Square& s, int edge) {
  const int w = s.n + 2 * edge; Place out{std::vector<snow::Frame>(size_t(w) * w), Field(size_t(w) * w)};
#pragma omp parallel for
  for (int y = 0; y < w; y++) for (int x = 0; x < w; x++) {
    double p[3]; s.point(x - edge, y - edge, p); const V3 d = unit(live::from_game({p[0], p[1], p[2]})), e = live::from_game({s.e[0], s.e[1], s.e[2]}), f = live::from_game({s.f[0], s.f[1], s.f[2]}), east = Grid::east(d), north = Grid::north(d);
    out.frame[size_t(y) * w + x] = {float(s.cell * dot(e, east)), float(s.cell * dot(e, north)), float(s.cell * dot(f, east)), float(s.cell * dot(f, north))}; out.latitude[size_t(y) * w + x] = float(Grid::latitude(d));
  }
  return out;
}

static double square_lat, square_lon; static const ClimateRules sky = live::climate_rules(); static std::chrono::steady_clock::time_point start;
static double clock_now() { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); }

// The climate of today, or of the ice age with the layers ice_*, on the true axes and at the heights of this square's own ground.
static Climate climate(const Land& l, const std::string& when) {
  Climate c{read(when + "warmth"), read(when + "warmth_swing"), read(when + "rain"), read(when + "wind_snow_e"), read(when + "wind_snow_n")}; const Field share = read(when + "wind_snow_share");
  if (Field wide(share.size()), here(share.size()); !load(folder, when + "warmth", here) && load_wider("ground", wide, when + "warmth"))  // a wider square's warmth is that of its own heights
    for (size_t i = 0; i < wide.size(); i++) c.warmth[i] -= ice::LAPSE * (std::max(0.0f, l.ground[i]) - std::max(0.0f, wide[i]));
  const Place at = place(live::square(square_lat, square_lon, cells, cell), 0);
#pragma omp parallel for
  for (size_t i = 0; i < share.size(); i++) {
    // Snow moves only in the hours over 5 m/s: where these are half of the season, the wind has moved all it can. Winds are given along the square's rows and columns, the sun follows the planet's spin.
    const float v = std::hypot(c.wind_e[i], c.wind_n[i]), k = float((v > 4 ? (4 + (v - 4) * std::min(1.0f, 2 * share[i])) / v : 1) / cell), e = c.wind_e[i] * k, n = c.wind_n[i] * k; const snow::Frame& f = at.frame[i];
    c.wind_e[i] = e * f.xe + n * f.ye; c.wind_n[i] = e * f.xn + n * f.yn;
  }
  return c;
}

static void glaciers(Land& l) {
  // Glaciers, on cells of 512 m or a 256th of the square at first, then on finer ones down to 64 m: ice is hundreds of metres thick and shapes nothing finer.
  // Ice settles in 1,000 years and valleys take 100,000, so the wear of 100 years is done in one. The finest cells also see the thaw after the last cold time.
  // A planet's lean swings over 100,000 years. Ice grows when it leans little, for then the summers are cool; today's melt all snow. cold: 1 is the climate of the layers ice_*, 0 is today's.
  // Those layers were read one year after the change, while snow and sea ice still grew. EVEN is the rest of the way.
  struct Time { float cold; int parts; double years, hurry; };
  const std::vector<Time> cold{{1, 16, 125, 2}}, sharpen{{1, 8, 125, 2}}, thaw{{1, 12, 125, 120}, {.65f, 3, 100, 5}, {.3f, 3, 100, 5}, {0, 5, 100, 1}}; constexpr float LEAN = 24, EVEN = 3;  // degrees, K
  int finest = 1, widest = 1; while (cell * finest < 64) finest *= 2;
  while (cell * widest < 512 && cells / widest > 256) widest *= 2;
  Field change(l.ground.size(), 0), thick = change, top = l.ground, moraine = change, flow_e = change, flow_n = change, cracks = change, turned = change;
  std::array<int, 3> box{0, 0, cells};  // the part of the square where ice can stand: corner and width, in cells of the square
  for (int k = std::max(widest, finest); k >= finest; k /= 2) {
    const int n = box[2] / k; ice::Sheet s(n, float(cell * k), snow::GRAVITY[PELAGOS]); const int bx = box[0] / k, by = box[1] / k, w = cells / k;
    const Place whole = place(live::square(square_lat, square_lon, w, cell * k), 0); const Field start = shrink(l.ground, cells, k), changed = shrink(change, cells, k), surface = shrink(top, cells, k), before = shrink(thick, cells, k);
    auto put = [&](Field& to, const Field& from) { for (int y = 0; y < n; y++) std::copy_n(&from[size_t(y + by) * w + bx], n, &to[size_t(s.at(0, 0, y))]); };
    for (int y = -2; y < n + 2; y++) for (int x = -2; x < n + 2; x++) s.frame[size_t(s.at(0, x, y))] = whole.frame[size_t(std::clamp(y + by, 0, w - 1)) * w + std::clamp(x + bx, 0, w - 1)];
    put(s.air.latitude, whole.latitude); put(s.air.height, start); put(s.loose, shrink(l.loose, cells, k)); put(s.hardness, shrink(l.hardness, cells, k)); put(s.air.wind_turn, shrink(l.wind_turn, cells, k));
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const int i = s.at(0, x, y); const size_t j = size_t(y + by) * w + x + bx; s.bed[i] = start[j] + changed[j]; s.ice[i] = before[j] > 5 ? std::max(0.0f, surface[j] - s.bed[i]) : 0; }
    const Field old_loose = s.loose;
    std::vector<Time> times = k == widest ? cold : k == finest ? thaw : sharpen; if (k == widest && k == finest) times.insert(times.end(), thaw.begin() + 1, thaw.end());
    for (const Time& t : times) {
      const double lean = sky.tilt + t.cold * (LEAN - sky.tilt); snow::sun() = snow::Sun(sky.sunlight, lean * M_PI / 180);
      auto mixed = [&](Field& to, const Field& a, const Field& b) { Field v = shrink(a, cells, k); const Field c = shrink(b, cells, k); for (size_t i = 0; i < v.size(); i++) v[i] += t.cold * (c[i] - v[i]); put(to, v); };
      mixed(s.air.warmth, l.today.warmth, l.cold.warmth); mixed(s.air.swing, l.today.swing, l.cold.swing); mixed(s.air.rain, l.today.rain, l.cold.rain); mixed(s.air.wind_e, l.today.wind_e, l.cold.wind_e); mixed(s.air.wind_n, l.today.wind_n, l.cold.wind_n);
      for (int p = 0; p < t.parts; p++) { s.weather(EVEN * t.cold); s.run(t.years, t.hurry); s.calve(); }
      double volume = 0, covered = 0, worn = 0, most = 0; for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const int i = s.at(0, x, y); volume += s.ice[i]; covered += s.ice[i] > 5; worn += s.worn[i]; most = std::max(most, double(s.ice[i])); }
      const double a = cell * k * cell * k / 1e9; printf("cells of %.0f m, %.2f of the ice age, leaning %.0f degrees: ice on %.0f km2, %.0f km3, thickest %.0f m; rock worn %.0f km3; solver error %.1f%% of the snow; %.0f s\n", cell * k, t.cold, lean, covered * a * 1e3, volume * a, most, worn * a, 100 * s.drifted / s.fallen, clock_now()); fflush(stdout);
    }
    s.finish(); Field d(size_t(w) * w, 0), h = start, m = d, i0 = d, e0 = d, n0 = d, c0 = d, t0 = d; int low[2] = {w, w}, high[2] = {0, 0};
    for (size_t j = 0; j < h.size(); j++) h[j] += changed[j];
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
      const int i = s.at(0, x, y); const size_t j = size_t(y + by) * w + x + bx; d[j] = s.bed[i] - start[j]; h[j] = s.bed[i] + s.ice[i]; i0[j] = s.ice[i]; m[j] = s.loose[i] - old_loose[i]; const snow::Frame& f = s.frame[i]; const float size = float(cell * k); c0[j] = s.crevasse[i];
      e0[j] = (s.speed_e[i] * f.xe + s.speed_n[i] * f.xn) / size; n0[j] = (s.speed_e[i] * f.ye + s.speed_n[i] * f.yn) / size; t0[j] = std::fmod(s.crevasse_direction[i] - std::atan2(f.xn, f.xe) * 57.29578f + 720, 180.0f);
      if (std::fabs(d[j]) > 1) low[0] = std::min(low[0], x + bx), low[1] = std::min(low[1], y + by), high[0] = std::max(high[0], x + bx), high[1] = std::max(high[1], y + by);
    }
    change = grow(d, w, k); top = grow(h, w, k); thick = grow(i0, w, k); moraine = grow(m, w, k); flow_e = grow(e0, w, k); flow_n = grow(n0, w, k); cracks = grow(c0, w, k); turned = grow(t0, w, k);
    const int edge = std::max(8, int(4000 / cell / k)), wide = std::min(w, (std::max(high[0] - low[0], high[1] - low[1]) + 2 * edge) / 8 * 8 + 8); if (wide <= 0 || high[0] < low[0]) break;
    box = {std::clamp(low[0] - edge, 0, w - wide) * k, std::clamp(low[1] - edge, 0, w - wide) * k, wide * k};
  }
  Field ice(l.ground.size()), carved = change;
#pragma omp parallel for
  for (size_t i = 0; i < ice.size(); i++) {
    l.ground[i] += change[i]; moraine[i] = moraine[i] > 0.3f ? moraine[i] : 0; carved[i] -= moraine[i]; l.loose[i] = std::max(0.0f, l.loose[i] + moraine[i]);
    ice[i] = thick[i] > 2 ? std::max(0.0f, top[i] - l.ground[i]) : 0;
  }
  write("ground", l.ground); write("loose", l.loose); write("ice_carve", carved); write("ice", ice); write("moraine", moraine); write("ice_flow_e", flow_e); write("ice_flow_n", flow_n); write("crevasse", cracks); write("crevasse_direction", turned);
}

static void snow_of(Land& l, float day) {
  snow::date() = day; snow::sun() = snow::Sun(sky.sunlight, sky.tilt * M_PI / 180);
  // Snow, from the widest shapes to the finest: each scale hands on what its wind and slides have moved.
  const Field ice = read("ice", 0); Field all = l.ground; for (size_t i = 0; i < all.size(); i++) all[i] += ice[i];
  Field drift; int from = 1; while (from < 32 && cell * from < 2000 && cells / from > 256) from *= 2;
  if (cell * from < 2000 && !wider.empty()) {  // too small a square for the widest shapes: go on from the snow of the square round it
    Field moved(l.ground.size()); if (load_wider("snow_drift", moved)) { from = std::clamp(int(wider[0].square.cell / cell) / 2, 1, 32); drift = shrink(moved, cells, from); }
  }
  for (int q = from; q >= 1; q /= 2) {
    const int m = cells / q; const Place here = place(live::square(square_lat, square_lon, m, cell * q), 0); if (drift.empty()) drift.assign(size_t(m) * m, 1.0f); else if (drift.size() < size_t(m) * m) drift = grow(drift, m / 2, 2);
     for (float& v : drift) v = std::max(v, 0.0f);
    const Field ground = shrink(all, cells, q), w = shrink(l.today.warmth, cells, q), a = shrink(l.today.swing, cells, q), r = shrink(l.today.rain, cells, q), e = shrink(l.today.wind_e, cells, q), no = shrink(l.today.wind_n, cells, q), t = shrink(l.wind_turn, cells, q);
    const snow::Window in{m, m, snow::GRAVITY[PELAGOS], ground.data(), w.data(), a.data(), r.data(), e.data(), no.data(), t.data(), here.latitude.data(), here.frame.data()};
    snow::settle(in, drift, std::max(4, int(3000 / (cell * q))));  // slides run up to 3 km
    if (q > 1) continue;
    Field depth, density, age; snow::melt(in, drift, depth, density, age); double white = 0, high = 0; for (float v : depth) white += v > 0.05f;
    for (float& v : depth) v = std::min(v, 60.0f), high = std::max(high, double(v));  // the sheet keeps up to 65 m
    printf("snow on %.0f km2, deepest %.1f m; %.0f s\n", white * cell * cell / 1e6, high, clock_now()); write("snow", depth); write("snow_density", density); write("snow_age", age); write("snow_drift", drift);
  }
}

int main(int argc, char** argv) try {
  const std::string what = argc > 1 ? argv[1] : ""; if (!(what == "glaciers" && argc >= 7 && argc % 5 == 2) && !(what == "snow" && argc >= 8 && argc % 5 == 3)) { fprintf(stderr, "gulf-ice glaciers|snow FOLDER LATITUDE LONGITUDE CELLS CELL_M [DAY] [the same five for each wider square, the finest first]\n"); return 2; }
  folder = argv[2]; square_lat = atof(argv[3]); square_lon = atof(argv[4]); cells = atoi(argv[5]); cell = atof(argv[6]); start = std::chrono::steady_clock::now(); mkdir((folder + "/ice").c_str(), 0755); snow::days() = float(sky.year / 86400);
  own = {folder, live::square(square_lat, square_lon, cells, cell)}; for (int k = what == "snow" ? 8 : 7; k + 5 <= argc; k += 5) wider.push_back({argv[k], live::square(atof(argv[k + 1]), atof(argv[k + 2]), atoi(argv[k + 3]), atof(argv[k + 4]))});
  Land l{read("ground"), read("loose", 0), read("hardness", 0.5f), read("wind_turn", 0.4f), {}, {}}; l.today = climate(l, ""); if (what == "glaciers") l.cold = climate(l, "ice_");
  if (what == "snow") snow_of(l, float(atof(argv[7]))); else glaciers(l);
  return 0;
} catch (const std::exception& e) { fprintf(stderr, "gulf-ice: %s\n", e.what()); return 1; }
