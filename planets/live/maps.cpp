// From our climate to the two maps the live game reads: its yearly rain (yearly-rain.hpp) and its plants (life-store.hpp).
// live_maps <data> <level> <out folder> [the game's life.pve of today, the lines of places.py]   With them the plants stand on every ground that has plants there, also where a newer coast has land and our climate still has deep sea, the plants of today stay round every place that must keep its ground, and so does the line of the sea ice.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>
#include "../simulate/plants.hpp"
#include "../world/facts.hpp"
#include "frame.hpp"
using namespace cw;
namespace {
constexpr int W = 384, H = 193, R = 2560, N = 2048;  // where mud is routed; yearly rain and plants, on an unfolded octahedron with one cell more all round
float unit_step(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
uint32_t byte(float x) { return uint32_t(255 * std::clamp(x, 0.f, 1.f) + 0.5f); }
uint32_t pack(float a, float b, float c, float d) { return byte(a) | byte(b) << 8 | byte(c) << 16 | byte(d) << 24; }
uint32_t check(const uint32_t* w, size_t n) { uint32_t c = 0x811c9dc5; for (size_t i = 0; i < n; i++) c = (c ^ w[i]) * 0x01000193; return c; }
V3 corner(int x, int y, int n) {  // of an octahedron n cells wide, in the game's axes
  double u = (x - 0.5) / (n / 2.) - 1, v = (y - 0.5) / (n / 2.) - 1;
  auto fold = [](double& a, double& b, double lim) { if (std::fabs(a) > lim) { a = (a > 0 ? 2 : -2) - a; b = -b; } }; fold(u, v, 1); fold(v, u, 1);
  double up = 1 - std::fabs(u) - std::fabs(v), a = u, c = v; if (up < 0) { a = (1 - std::fabs(v)) * (u < 0 ? -1 : 1); c = (1 - std::fabs(u)) * (v < 0 ? -1 : 1); }
  return unit(V3{a, up, c});
}
// Smooth chance from -1 to 1 with lumps of this many metres, the same on every machine.
double lumps(const V3& d, double metres) {
  const double p[3] = {d.x * 1e7 / metres, d.y * 1e7 / metres, d.z * 1e7 / metres}; double sum = 0; int64_t at[3]; double f[3];
  for (int k = 0; k < 3; k++) at[k] = int64_t(std::floor(p[k])), f[k] = unit_step(float(p[k] - double(at[k])));
  for (int c = 0; c < 8; c++) { uint32_t h = 0x9e3779b9u; double w = 1; for (int k = 0; k < 3; k++) { const int up = c >> k & 1; h = (h ^ uint32_t(at[k] + up)) * 0x85ebca6bu; h ^= h >> 15; w *= up ? f[k] : 1 - f[k]; } sum += w * (double(h) / 2147483648. - 1); }
  return sum;
}
struct Fields {
  World& w; const Grid& g; std::span<float> ground, water, warmth, swing, rain, season, runoff, sun, frozen, clouds, east, north, sand, fines, flow;
  explicit Fields(World& x) : w(x), g(x.grid) { const char* n[] = {"ground", "water", "warmth", "warmth_swing", "rain", "rain_swing", "runoff", "sunlight", "frozen_days", "cloudiness", "wind_e", "wind_n", "sand", "sand_fines", "sand_flow"}; std::span<float>* f[] = {&ground, &water, &warmth, &swing, &rain, &season, &runoff, &sun, &frozen, &clouds, &east, &north, &sand, &fines, &flow}; for (int i = 0; i < 15; i++) *f[i] = w.field(n[i]); }
  int64_t cell(V3 game) const { const FacePoint p = locate(live::from_game(game)); auto k = [&](double a) { return std::clamp(int64_t((a + 1) / 2 * double(g.n)), int64_t(0), g.n - 1); }; return g.index({p.face, k(p.a), k(p.b)}); }
  bool sea(int64_t c) const { return water[c] > 1 && ground[c] < 0; }
  float level_warmth(int64_t c) const { return warmth[c] + 0.00553f * std::max(0.f, ground[c]); }  // brought down to the sea
};
struct Bed { std::vector<float> metres, fines, flow; };
// Where sand lies. The old map gives how much there is around; the squares it came in are gone after spreading, and dry ground and hollows decide the rest.
Bed settle(const Fields& f, const std::vector<float>& want) {
  const Grid& g = f.g; const size_t n = size_t(g.cells); auto spread = [&](std::vector<float>& v, int steps) {  // about 11 km times the root of the steps
    std::vector<float> next(n);
    for (int s = 0; s < steps; s++) {
#pragma omp parallel for schedule(static)
      for (int64_t c = 0; c < g.cells; c++) { float sum = 4 * v[size_t(c)]; for (int k = 0; k < 8; k++) sum += (k & 1 ? 1.f : 2.f) * v[size_t(g.neighbour(c, k))]; next[size_t(c)] = sum / 16; }
      v.swap(next); } };
  std::vector<float> depth(f.sand.begin(), f.sand.end()), fine(n), flow(n), high(n), pull(n), fall(n), dry(n);
  for (size_t c = 0; c < n; c++) fine[c] = depth[c] * f.fines[c], flow[c] = depth[c] * f.flow[c], high[c] = std::max(0.f, f.ground[c]);
  for (auto* v : {&depth, &fine, &flow}) spread(*v, 24);
  spread(high, 24); const std::vector<float> top = high; spread(high, 400);  // basins some 100 km wide, not single hollows
  for (size_t c = 0; c < n; c++) pull[c] = std::exp(-std::clamp((top[c] - high[c]) / 400, -1.2f, 3.f)), fall[c] = depth[c] * pull[c];
  std::vector<float> stock = depth; spread(stock, 200); spread(fall, 200);
  for (size_t c = 0; c < n; c++) { const double x = std::clamp((0.40 - 0.4 * f.rain[c] / std::max(1.f, want[c])) / 0.35, 0.0, 1.0); dry[c] = f.sea(int64_t(c)) ? 0 : float(x * x * (3 - 2 * x)); }  // dryness of ground that is all sand, as in yearly-rain.hpp
  spread(dry, 16); Bed b{std::vector<float>(n), std::vector<float>(n), std::vector<float>(n)}; double before = 0, after = 0, volume[2] = {0, 0};
  for (size_t c = 0; c < n; c++) {
    const float all = depth[c] * pull[c] * std::min(4.f, stock[c] / std::max(1e-3f, fall[c])) * dry[c], part = 1 / std::max(1e-4f, depth[c]); b.metres[c] = std::max(0.f, all - 0.05f); b.fines[c] = fine[c] * part; b.flow[c] = flow[c] * part;
    volume[0] += g.area(int64_t(c)) * f.sand[c] * !f.sea(int64_t(c)); volume[1] += g.area(int64_t(c)) * b.metres[c];
  }
  for (size_t c = 0; c < n; c++) { b.metres[c] *= float(volume[0] / volume[1]); const double a = g.area(int64_t(c)); before += a * (f.sand[c] > 0.3f && !f.sea(int64_t(c))); after += a * (b.metres[c] > 0.3f); }  // wind and rivers took it from wet land to dry, none was lost
  printf("sand deeper than 0.3 m: %.2f million km2, was %.2f\n", after / 1e12, before / 1e12); return b;
}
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
  std::vector<float> wants(size_t(f.g.cells));
#pragma omp parallel for schedule(static)
  for (int64_t c = 0; c < f.g.cells; c++) wants[size_t(c)] = live::thirst(f.warmth[c], f.swing[c], f.sun[c], float(Grid::latitude(f.g.middle(c))), rules);
  const Bed bed = settle(f, wants);
  const size_t row = R + 2; std::vector<uint32_t> file(32 + 3 * row * row, 0); file[0] = 0x4e494152; file[1] = 2; file[2] = R; double sums[4] = {0, 0, 0, 0};
#pragma omp parallel for schedule(dynamic, 1024) reduction(+ : sums)
  for (size_t i = 0; i < row * row; i++) {
    const V3 d = corner(int(i % row), int(i / row), R); const int64_t c = f.cell(d); const float want = wants[size_t(c)];
    const double x = W * (0.5 + std::atan2(d.x, d.z) / (2 * M_PI)), y = (H - 1) * (0.5 + std::asin(std::clamp(d.y, -1.0, 1.0)) / M_PI), fx = x - std::floor(x), fy = y - std::floor(y); const int x0 = int(std::floor(x)), y0 = int(y);
    const double dirt = (1 - fy) * ((1 - fx) * mud[at(x0, y0)] + fx * mud[at(x0 + 1, y0)]) + fy * ((1 - fx) * mud[at(x0, y0 + 1)] + fx * mud[at(x0 + 1, y0 + 1)]);
    file[32 + i] = uint32_t(std::clamp(f.rain[c], 0.f, 65535.f) + 0.5f) | uint32_t(std::min(want, 65535.f) + 0.5f) << 16;
    file[32 + row * row + i] = uint32_t(std::clamp(2 * (f.level_warmth(c) - 273.15f + 64) + 0.5f, 0.f, 255.f)) | byte(float(dirt)) << 8 | byte(f.clouds[c]) << 16 | byte(unit_step(bed.metres[size_t(c)] / 2)) << 24;
    file[32 + 2 * row * row + i] = uint32_t(std::min(65535.f, 4096 * std::sqrt(bed.metres[size_t(c)]) + 0.5f)) | byte(bed.fines[size_t(c)]) << 16 | byte(bed.flow[size_t(c)]) << 24;
    if (!f.sea(c)) { sums[0]++; sums[1] += f.rain[c]; sums[2] += want; sums[3] += f.rain[c] < 0.2f * want; }
  }
  printf("land: rain %.0f mm, open water would lose %.0f mm, desert %.0f%%\n", sums[1] / sums[0], sums[2] / sums[0], 100 * sums[3] / sums[0]);
  std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(file.data()), std::streamsize(file.size() * 4));
}
void plants(const Fields& f, const ClimateRules& rules, const std::string& path, const char* today, const char* places) {
  const uint32_t row = N + 2, cells = row * row; std::vector<uint32_t> file(32 + 3 * size_t(cells), 0); uint32_t* head = file.data(); uint32_t *trees = head + 32, *herbs = trees + cells, *regime = herbs + cells;
  std::vector<uint32_t> now; if (today) { now.resize(file.size()); std::ifstream in(today, std::ios::binary); if (!in.read(reinterpret_cast<char*>(now.data()), std::streamsize(now.size() * 4)) || now[3] != N) throw std::runtime_error("cannot read today's plants"); }
  std::vector<V3> kept; if (places) { std::ifstream in(places); double x, y, z, wide; while (in >> x >> y >> z >> wide) if (wide < 1e5) kept.push_back(unit(V3{x, y, z})); if (kept.empty()) throw std::runtime_error("cannot read the places"); }  // a wider one is land that is made anew
  const life::Sun sun{float(rules.tilt * M_PI / 180), float(rules.year / 86400), float(rules.pressure), life::thrift(facts(PELAGOS).carbon)}; double all[11] = {0};
#pragma omp parallel for schedule(dynamic, 16) reduction(+ : all)
  for (uint32_t i = 0; i < cells; i++) {
    const V3 d = corner(int(i % row), int(i / row), N); const int64_t c = f.cell(d); if (today ? !(now[32 + i] | now[32 + cells + i]) && (now[32 + 2 * size_t(cells) + i] & 255) == 255 : f.ground[c] <= -200 && f.sea(c)) { regime[i] = pack(1, 0, 0, f.frozen[c] / sun.year_days); continue; }  // shallow sea gets the plants of its shore: the true shore is finer than this map
    double tilt = 0; for (int k = 0; k < 8; k += 2) tilt = std::max<double>(tilt, std::fabs(f.ground[f.g.neighbour(c, k)] - f.ground[c]) / (M_PI / 2 / double(f.g.n) * f.g.radius));
    // Rain runs off heights and gathers in valleys, and deep or stony ground keeps more or less of it: woods reach into dry land along the low ground and thin into groves at their edge.
    float dale = -f.ground[c]; for (int k = 0; k < 8; k++) { int64_t far = c; for (int s = 0; s < 3; s++) far = f.g.neighbour(far, k); dale += std::max(0.f, f.ground[far]) / 8; }
    const float kept_rain = f.rain[c] * float(std::exp(0.35 * dale / (std::fabs(dale) + 120) + 0.45 * (0.5 * lumps(d, 60e3) + 0.8 * lumps(d, 22e3) + 0.8 * lumps(d, 9e3))));
    // Dry trees take the water of more than twice the ground under their crowns; grass stands between them. Dead stalks and litter hide ground too, so thin grass covers more than its living share.
    // Ice in the ground lets nothing sink away, and wind gathers snow in the hollows of cold land.
    const life::Place p{f.warmth[c], f.swing[c], kept_rain, f.sun[c], float(Grid::latitude(live::from_game(d))), 0.7f, float(tilt), 0.3f * unit_step((270 - f.warmth[c]) / 7), 0, f.season[c], 0.6f * kept_rain}; const life::Climate k = life::year(p, sun); float used; const life::Stand s = life::mixed(p, sun, used);
    const float* q = s.share; float t[4] = {q[life::needle], q[life::birch] + q[life::broad], q[life::evergreen], 0.45f * q[life::dry_tree]}, tree = t[0] + t[1] + t[2] + t[3], fit = tree > 0.97f ? 0.97f / tree : 1; for (float& x : t) x *= fit; tree *= fit;
    const float marsh = 0.45f * unit_step((k.spare - 250) / 900) * unit_step((0.006f - float(tilt)) / 0.005f), open = 1 - tree; float h[4] = {(q[life::cool_grass] + q[life::hot_grass]) + 0.5f * q[life::dry_tree], q[life::cold_shrub] + q[life::moss], q[life::hard_shrub] + q[life::desert_bush], 0}, low = h[0] + h[1] + h[2]; const float keep = open * std::min(1.f, std::pow(std::max(low, 1e-6f), -0.4f)); h[3] = marsh * (h[0] + h[1]) * keep; h[0] *= keep * (1 - marsh); h[1] *= keep * (1 - marsh); h[2] *= keep;
    trees[i] = pack(t[0], t[1], t[2], t[3]); herbs[i] = pack(h[0], h[1], h[2], h[3]); regime[i] = pack(used * (1 - 0.5f * k.dry_season), 1 - used, k.dry_season, f.frozen[c] / sun.year_days);
    double nearest = -1; for (const V3& k : kept) nearest = std::max(nearest, dot(k, d));
    const double away = std::sqrt(std::max(0., 2 - 2 * nearest)) * f.g.radius, near = 1.15 * (1 - (away - 15e3) / 145e3);  // the first 15 km stay whole, from there groves of it thin out over 160 km: a round wood would show from space
    const float old = kept.empty() || away > 160e3 ? 0 : away < 15e3 ? 1 : unit_step(float((near - 0.5 - 0.5 * (0.5 * lumps(d, 70e3) + 0.6 * lumps(d, 26e3) + 0.4 * lumps(d, 11e3))) / 0.2));
    if (old > 0)
      for (const size_t at : {size_t(i), size_t(cells) + i, 2 * size_t(cells) + i}) { uint32_t both = 0; for (int b = 0; b < 32; b += 8) { const float a = float(file[32 + at] >> b & 255), o = float(now[32 + at] >> b & 255); both |= uint32_t(a + (o - a) * old + 0.5f) << b; } file[32 + at] = both; }
    if (!f.sea(c)) { const double b[11] = {1, t[0], t[1], t[2], t[3], h[0], h[1], h[2], h[3], used, f.frozen[c] / sun.year_days}; for (int j = 0; j < 11; j++) all[j] += b[j]; }
  }
  printf("land: conifer %.3f deciduous %.3f humid %.3f savanna %.3f grass %.3f tundra %.3f scrub %.3f sedges %.3f, water used %.2f, frozen %.2f\n", all[1] / all[0], all[2] / all[0], all[3] / all[0], all[4] / all[0], all[5] / all[0], all[6] / all[0], all[7] / all[0], all[8] / all[0], all[9] / all[0], all[10] / all[0]);
  // Warmth at the height of the sea along the latitude: 17 knots, even in the square of its sine.
  double sum[17] = {0}, size[17] = {0}; for (int64_t c = 0; c < f.g.cells; c++) { const double z = f.g.middle(c).z, u = 16 * z * z, a = f.g.area(c); const int k = std::min(15, int(u)); const double w[2] = {1 - (u - k), u - k}; for (int j = 0; j < 2; j++) sum[k + j] += a * w[j] * w[j] * f.level_warmth(c), size[k + j] += a * w[j] * w[j]; }
  const uint32_t first[12] = {0x31455650, 1, 0, N, 10000000, 7790, 3, cells, 0, 0, 0, 7704}; std::copy(first, first + 12, head); if (today) head[12] = now[12];
  head[13] = 0x3259454c; double last = 1e9; printf("warmth at the sea by latitude:"); for (int k = 0; k < 17; k++) { last = std::min(last, sum[k] / size[k] - 273.15); head[14 + k] = uint32_t(std::lround(64000 + 1000 * last)); printf(" %.1f", last); } printf("\n");
  if (today) std::copy(now.begin() + 13, now.begin() + 32, head + 13); else head[31] = check(head + 13, 18); head[10] = check(head + 32, 3 * size_t(cells)); std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(head), std::streamsize(file.size() * 4));
}
}  // namespace
int main(int argc, char** argv) {
  if (argc < 4) return 2;
  World world(argv[1], PELAGOS, atoi(argv[2])); const Fields f(world); const ClimateRules rules = live::climate_rules(); const std::string out = argv[3];
  yearly(f, rules, out + "/pelagos.rain"); plants(f, rules, out + "/life.pve", argc > 4 ? argv[4] : nullptr, argc > 5 ? argv[5] : nullptr);
}
