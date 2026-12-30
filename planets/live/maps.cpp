// From our climate to the two maps the live game reads: its yearly rain (yearly-rain.hpp) and its plants (life-store.hpp).
// live_maps <data> <level> <out folder> [crust file]
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>
#include "../simulate/plants.hpp"
#include "frame.hpp"
using namespace cw;
namespace {
constexpr int W = 384, H = 193, R = 2560, N = 2048;  // where mud is routed; yearly rain and plants, on an unfolded octahedron with one cell more all round
float unit_step(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
uint32_t byte(float x) { return uint32_t(255 * std::clamp(x, 0.f, 1.f) + 0.5f); }
uint32_t pack(float a, float b, float c, float d) { return byte(a) | byte(b) << 8 | byte(c) << 16 | byte(d) << 24; }
uint32_t check(const uint32_t* w, size_t n) { uint32_t c = 0x811c9dc5; for (size_t i = 0; i < n; i++) c = (c ^ w[i]) * 0x01000193; return c; }
// Water the sunlight could lift in a year, mm (Priestley and Taylor 1972), month by month: a leaning planet dries in summer.
float thirst(float warmth, float swing, float sunlight, float latitude, const ClimateRules& r) {
  const double la = std::fabs(latitude), tilt = r.tilt * M_PI / 180; double light[12], mean = 1e-6, sum = 0;
  for (int m = 0; m < 12; m++) { const double d = -tilt * std::cos(M_PI / 6 * m), h = std::acos(std::clamp(-std::tan(std::min(la, 1.5)) * std::tan(d), -1.0, 1.0)); light[m] = std::max(0.0, h * std::sin(la) * std::sin(d) + std::cos(la) * std::cos(d) * std::sin(h)); mean += light[m] / 12; }
  for (int m = 0; m < 12; m++) {
    const double t = warmth - 273.15 - swing * std::cos(M_PI / 6 * (m - 0.7)), rise = 2.503e6 * std::exp(17.27 * t / (t + 237.3)) / ((t + 237.3) * (t + 237.3)), share = rise / (rise + 66 * r.pressure / 1.013e5);
    if (t > -5) sum += 1.26 * share * std::max(0.0, 0.8 * sunlight * light[m] / mean - 0.6 * (107 - t)) * r.year / 12 / 2.45e6;  // light kept, less the heat a half clear sky lets out
  }
  return float(std::max(20.0, sum));
}
V3 corner(int x, int y, int n) {  // of an octahedron n cells wide, in the game's axes
  double u = (x - 0.5) / (n / 2.) - 1, v = (y - 0.5) / (n / 2.) - 1;
  auto fold = [](double& a, double& b, double lim) { if (std::fabs(a) > lim) { a = (a > 0 ? 2 : -2) - a; b = -b; } }; fold(u, v, 1); fold(v, u, 1);
  double up = 1 - std::fabs(u) - std::fabs(v), a = u, c = v; if (up < 0) { a = (1 - std::fabs(v)) * (u < 0 ? -1 : 1); c = (1 - std::fabs(u)) * (v < 0 ? -1 : 1); }
  return unit(V3{a, up, c});
}
struct Fields {
  World& w; const Grid& g; std::span<float> ground, water, warmth, swing, rain, season, runoff, sun, frozen, clouds, east, north, sand;
  explicit Fields(World& x) : w(x), g(x.grid) { const char* n[] = {"ground", "water", "warmth", "warmth_swing", "rain", "rain_swing", "runoff", "sunlight", "frozen_days", "cloudiness", "wind_e", "wind_n", "sand"}; std::span<float>* f[] = {&ground, &water, &warmth, &swing, &rain, &season, &runoff, &sun, &frozen, &clouds, &east, &north, &sand}; for (int i = 0; i < 13; i++) *f[i] = w.field(n[i]); }
  int64_t cell(V3 game) const { const FacePoint p = locate(live::from_game(game)); auto k = [&](double a) { return std::clamp(int64_t((a + 1) / 2 * double(g.n)), int64_t(0), g.n - 1); }; return g.index({p.face, k(p.a), k(p.b)}); }
  bool sea(int64_t c) const { return water[c] > 1 && ground[c] < 0; }
  float level_warmth(int64_t c) const { return warmth[c] + 0.00553f * std::max(0.f, ground[c]); }  // brought down to the sea
};
void yearly(const Fields& f, const ClimateRules& rules, const std::string& path) {
  const size_t count = size_t(W) * H; std::vector<float> size(count, 0), land(count, 0), high(count, 0), run(count, 0), e(count, 0), n(count, 0);
  auto at = [&](int x, int y) { return size_t(std::clamp(y, 0, H - 1)) * W + size_t((x % W + W) % W); };
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const size_t o = at(x, y);  // sixteen looks into each cell
    for (int a = 0; a < 4; a++) for (int b = 0; b < 4; b++) {
      const double lo = M_PI * (2 * (x + (a - 1.5) / 4) / W - 1), la = std::clamp(M_PI * ((y + (b - 1.5) / 4) / (H - 1) - 0.5), -M_PI / 2, M_PI / 2); const V3 d = {std::sin(lo) * std::cos(la), std::sin(la), std::cos(lo) * std::cos(la)}; const int64_t c = f.cell(d);
      const V3 up = live::from_game(d), blow = live::to_game(Grid::east(up) * f.east[c] + Grid::north(up) * f.north[c]), side = {std::cos(lo), 0, -std::sin(lo)};
      size[o]++; land[o] += !f.sea(c); high[o] += f.ground[c]; run[o] += f.runoff[c]; e[o] += float(dot(blow, side)); n[o] += float(dot(blow, cross(d, side)));
    } }
  for (auto* v : {&land, &high, &run, &e, &n}) for (size_t o = 0; o < count; o++) (*v)[o] /= size[o];
  // Mud: rivers carry it down the steepest of eight ways, and the sea spreads it along the wind.
  std::vector<float> mud(count), next(count), load(count); std::vector<int64_t> down(count, -1);
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const size_t o = at(x, y); float best = 0;
    if (high[o] > 0) for (int u = -1; u <= 1; u++) for (int v = -1; v <= 1; v++) if (u || v) { float s = 0.001f * (high[o] - high[at(x + u, y + v)]) * (u && v ? 0.7071f : 1); if (s > best) best = s, down[o] = int64_t(at(x + u, y + v)); }
    mud[o] = load[o] = 0.13f * std::min(1.5f, run[o]) * land[o] * (0.32f + std::min(1.f, 1.63f * best)); }
  for (int step = 0; step < 9; step++) { next = load; for (size_t o = 0; o < count; o++) if (down[o] >= 0) next[size_t(down[o])] += 0.742f * mud[o]; mud.swap(next); }
  for (float& m : mud) m = std::min(1.f, 4.29f * m);
  load = mud;
  for (int step = 0; step < 7; step++) { for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const size_t o = at(x, y); const float all = std::max(0.1f, std::fabs(e[o]) + std::fabs(n[o])), a = 0.8f * std::fabs(e[o]) / all;
      next[o] = std::max(load[o], 0.76f * (a * mud[at(x + (e[o] > 0 ? -1 : 1), y)] + (0.8f - a) * mud[at(x, y + (n[o] > 0 ? -1 : 1))] + 0.2f * mud[o])); } mud.swap(next); }
  const size_t row = R + 2; std::vector<uint32_t> file(32 + 2 * row * row, 0); file[0] = 0x4e494152; file[1] = 1; file[2] = R; double sums[4] = {0, 0, 0, 0};
#pragma omp parallel for schedule(dynamic, 1024) reduction(+ : sums)
  for (size_t i = 0; i < row * row; i++) {
    const V3 d = corner(int(i % row), int(i / row), R); const int64_t c = f.cell(d); const float want = thirst(f.warmth[c], f.swing[c], f.sun[c], float(Grid::latitude(live::from_game(d))), rules);
    const double x = W * (0.5 + std::atan2(d.x, d.z) / (2 * M_PI)), y = (H - 1) * (0.5 + std::asin(std::clamp(d.y, -1.0, 1.0)) / M_PI), fx = x - std::floor(x), fy = y - std::floor(y); const int x0 = int(std::floor(x)), y0 = int(y);
    const double dirt = (1 - fy) * ((1 - fx) * mud[at(x0, y0)] + fx * mud[at(x0 + 1, y0)]) + fy * ((1 - fx) * mud[at(x0, y0 + 1)] + fx * mud[at(x0 + 1, y0 + 1)]);
    file[32 + i] = uint32_t(std::clamp(f.rain[c], 0.f, 65535.f) + 0.5f) | uint32_t(std::min(want, 65535.f) + 0.5f) << 16;
    file[32 + row * row + i] = uint32_t(std::clamp(2 * (f.level_warmth(c) - 273.15f + 64) + 0.5f, 0.f, 255.f)) | byte(float(dirt)) << 8 | byte(f.clouds[c]) << 16 | byte(unit_step(f.sand[c] / 2)) << 24;
    if (!f.sea(c)) { sums[0]++; sums[1] += f.rain[c]; sums[2] += want; sums[3] += f.rain[c] < 0.2f * want; }
  }
  printf("land: rain %.0f mm, open water would lose %.0f mm, desert %.0f%%\n", sums[1] / sums[0], sums[2] / sums[0], 100 * sums[3] / sums[0]);
  std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(file.data()), std::streamsize(file.size() * 4));
}
void plants(const Fields& f, const ClimateRules& rules, const std::string& path, const char* crust) {
  const uint32_t row = N + 2, cells = row * row; std::vector<uint32_t> file(32 + 3 * size_t(cells), 0); uint32_t* head = file.data(); uint32_t *trees = head + 32, *herbs = trees + cells, *regime = herbs + cells;
  const life::Sun sun{float(rules.tilt * M_PI / 180), float(rules.year / 86400), float(rules.pressure)}; double all[11] = {0};
#pragma omp parallel for schedule(dynamic, 16) reduction(+ : all)
  for (uint32_t i = 0; i < cells; i++) {
    const V3 d = corner(int(i % row), int(i / row), N); const int64_t c = f.cell(d); if (f.ground[c] <= -200 && f.sea(c)) { regime[i] = pack(1, 0, 0, f.frozen[c] / sun.year_days); continue; }  // shallow sea gets the plants of its shore: the true shore is finer than this map
    double tilt = 0; for (int k = 0; k < 8; k += 2) tilt = std::max<double>(tilt, std::fabs(f.ground[f.g.neighbour(c, k)] - f.ground[c]) / (M_PI / 2 / double(f.g.n) * f.g.radius));
    const life::Place p{f.warmth[c], f.swing[c], f.rain[c], f.sun[c], float(Grid::latitude(live::from_game(d))), 0.7f, float(tilt), 0, 0, f.season[c]}; const life::Climate k = life::year(p, sun); const life::Stand s = life::settled(k);
    const float* q = s.share; float t[4] = {q[life::needle], q[life::birch] + q[life::broad], q[life::evergreen], q[life::dry_tree]}, tree = t[0] + t[1] + t[2] + t[3], fit = tree > 0.97f ? 0.97f / tree : 1; for (float& x : t) x *= fit; tree *= fit;
    const float marsh = 0.45f * unit_step((k.spare - 250) / 900) * unit_step((0.006f - float(tilt)) / 0.005f), open = 1 - tree; float h[4] = {(q[life::cool_grass] + q[life::hot_grass]), q[life::cold_shrub] + q[life::moss], q[life::hard_shrub] + q[life::desert_bush], 0}, low = h[0] + h[1] + h[2]; const float keep = open * std::min(1.f, 1 / std::max(low, 1e-6f)); h[3] = marsh * (h[0] + h[1]) * keep; h[0] *= keep * (1 - marsh); h[1] *= keep * (1 - marsh); h[2] *= keep;
    trees[i] = pack(t[0], t[1], t[2], t[3]); herbs[i] = pack(h[0], h[1], h[2], h[3]); regime[i] = pack(k.used * (1 - 0.5f * k.dry_season), 1 - k.used, k.dry_season, f.frozen[c] / sun.year_days);
    if (!f.sea(c)) { const double b[11] = {1, t[0], t[1], t[2], t[3], h[0], h[1], h[2], h[3], k.used, f.frozen[c] / sun.year_days}; for (int j = 0; j < 11; j++) all[j] += b[j]; }
  }
  printf("land: conifer %.3f deciduous %.3f humid %.3f savanna %.3f grass %.3f tundra %.3f scrub %.3f sedges %.3f, water used %.2f, frozen %.2f\n", all[1] / all[0], all[2] / all[0], all[3] / all[0], all[4] / all[0], all[5] / all[0], all[6] / all[0], all[7] / all[0], all[8] / all[0], all[9] / all[0], all[10] / all[0]);
  // Warmth at the height of the sea along the latitude: 17 knots, even in the square of its sine.
  double sum[17] = {0}, size[17] = {0}; for (int64_t c = 0; c < f.g.cells; c++) { const double z = f.g.middle(c).z, u = 16 * z * z, a = f.g.area(c); const int k = std::min(15, int(u)); const double w[2] = {1 - (u - k), u - k}; for (int j = 0; j < 2; j++) sum[k + j] += a * w[j] * w[j] * f.level_warmth(c), size[k + j] += a * w[j] * w[j]; }
  const uint32_t first[12] = {0x31455650, 1, 0, N, 10000000, 7790, 3, cells, 0, 0, 0, 7704}; std::copy(first, first + 12, head); if (crust) { uint32_t h[32]; std::ifstream in(crust, std::ios::binary); if (!in.read(reinterpret_cast<char*>(h), 128)) throw std::runtime_error("cannot read the crust file"); head[12] = h[10]; }
  head[13] = 0x3259454c; double last = 1e9; printf("warmth at the sea by latitude:"); for (int k = 0; k < 17; k++) { last = std::min(last, sum[k] / size[k] - 273.15); head[14 + k] = uint32_t(std::lround(64000 + 1000 * last)); printf(" %.1f", last); } printf("\n");
  head[31] = check(head + 13, 18); head[10] = check(head + 32, 3 * size_t(cells)); std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(head), std::streamsize(file.size() * 4));
}
}  // namespace
int main(int argc, char** argv) {
  if (argc < 4) return 2;
  World world(argv[1], PELAGOS, atoi(argv[2])); const Fields f(world); const ClimateRules rules = live::climate_rules(); const std::string out = argv[3];
  yearly(f, rules, out + "/pelagos.rain"); plants(f, rules, out + "/life.pve", argc > 4 ? argv[4] : nullptr);
}
