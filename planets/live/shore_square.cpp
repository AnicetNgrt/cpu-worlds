// The shore of a square of new land: waves, cliffs, sand carried along the coast, then beach, bars and cliff face in the cells themselves.
// shore_square <folder> <cells across> <cell in m> <years> <fetch in km> <swell in m> <its period in s> <where it comes from, degrees clockwise from north> [most cells for the waves, 1024]
// Swell: the long waves of storms far out at sea. They come in through the openings of a gulf whatever the wind does there.
// The folder holds plain rows, <layer>.f32 in the unit of state/layers.def or <layer>.u8 as stored there.
// Reads ground; wind_strong_e and wind_strong_n (or wind_e and wind_n); uses hardness, loose, wind_turn, water if they are there.
// Rivers (catchment, discharge, drains_to and, if there, river_x, river_y, river_height, flow_e, flow_n) are led on across the new land.
// Writes them, ground, loose, water (the depth of the sea over the new floor), wave_height, wave_period, tide, and what finer levels need to draw the shore: shore, shore_time, wash, beach, cliff. The ground as it came stays in ground_before_coasts.f32.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>
#include "../refine/shore.hpp"
#include "../simulate/coast.hpp"
using namespace cw;
using Floats = std::vector<float>;
static std::string folder; static int n;
template <class T> static bool raw(const std::string& name, std::vector<T>& v) {
  FILE* f = fopen((folder + "/" + name).c_str(), "rb"); if (!f) return false;
  v.resize(size_t(n) * n); const bool ok = fread(v.data(), sizeof(T), v.size(), f) == v.size() && fgetc(f) == EOF; fclose(f); if (!ok) throw std::runtime_error(name + ": not " + std::to_string(n) + " x " + std::to_string(n)); return true;
}
static bool load(L l, Floats& v) {
  const LayerInfo& a = info(l); const std::string name = a.name; if (raw(name + ".f32", v)) return true;
  std::vector<uint8_t> s; if (a.type != Stored::u8 || !raw(name + ".u8", s)) return false; v.resize(s.size()); for (size_t i = 0; i < s.size(); i++) v[i] = float(s[i] * a.scale + a.offset); return true;
}
static void save(const std::string& name, const void* p, size_t bytes) { FILE* f = fopen((folder + "/" + name).c_str(), "wb"); if (!f || fwrite(p, 1, bytes, f) != bytes || fclose(f)) throw std::runtime_error("cannot write " + name); }
static void store(L l, const Floats& v) {
  const LayerInfo& a = info(l); if (a.type != Stored::u8) return save(std::string(a.name) + ".f32", v.data(), v.size() * 4);
  std::vector<uint8_t> s(v.size()); for (size_t i = 0; i < v.size(); i++) s[i] = uint8_t(std::clamp(std::nearbyint((v[i] - a.offset) / a.scale), 0.0, 255.0)); save(std::string(a.name) + ".u8", s.data(), s.size());
}
static Floats rough(const Floats& v, int f) {  // means over f x f cells
  const int m = n / f; Floats r(size_t(m) * m);
#pragma omp parallel for
  for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) { double s = 0; for (int b = 0; b < f; b++) for (int a = 0; a < f; a++) s += v[size_t(y * f + b) * n + x * f + a]; r[size_t(y) * m + x] = float(s / (f * f)); }
  return r;
}
static Floats fine(const Floats& v, int f) {  // back to the cells, by a smooth curve that never overshoots (quadratic B-spline)
  if (f == 1) return v;
  const int m = n / f; Floats r(size_t(n) * n);
#pragma omp parallel for
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    const float u = (x + 0.5f) / f, w = (y + 0.5f) / f; const int i = int(u), j = int(w); const float a = u - i - 0.5f, b = w - j - 0.5f;
    const float wx[3] = {(0.5f - a) * (0.5f - a) / 2, 0.75f - a * a, (0.5f + a) * (0.5f + a) / 2}, wy[3] = {(0.5f - b) * (0.5f - b) / 2, 0.75f - b * b, (0.5f + b) * (0.5f + b) / 2}; float s = 0;
    for (int q = 0; q < 3; q++) for (int p = 0; p < 3; p++) s += wx[p] * wy[q] * v[size_t(std::clamp(j + q - 1, 0, m - 1)) * m + std::clamp(i + p - 1, 0, m - 1)];
    r[size_t(y) * n + x] = s;
  }
  return r;
}
// How much the land rises within 750 m, m, in cells of 512 m. Rivers and waves lay their sand and mud down flat, so hills beside the sea are rock that has outlasted both, and they keep their capes and coves (Selby 1980: slopes stand as steep as their rock is firm).
static Floats relief(const Floats& ground, float cell) {
  const int f = std::max(1, int(512 / cell)), m = n / f; Floats low(size_t(m) * m), high(low.size()), r(low.size());
#pragma omp parallel for
  for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) { float a = 1e9f, b = 0; for (int v = 0; v < f; v++) for (int u = 0; u < f; u++) { const float g = std::max(0.f, ground[size_t(y * f + v) * n + x * f + u]); a = std::min(a, g), b = std::max(b, g); } low[size_t(y) * m + x] = a, high[size_t(y) * m + x] = b; }
#pragma omp parallel for
  for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) { float a = 1e9f, b = 0; for (int v = -1; v < 2; v++) for (int u = -1; u < 2; u++) { const size_t j = size_t(std::clamp(y + v, 0, m - 1)) * m + std::clamp(x + u, 0, m - 1); a = std::min(a, low[j]), b = std::max(b, high[j]); } r[size_t(y) * m + x] = b - a; }
  return r;
}
// Square of the distance to the nearest zero, along one line of cells (Felzenszwalb and Huttenlocher 2012)
static void nearest(float* v, int count, int step) {
  thread_local std::vector<float> f; thread_local std::vector<int> at; thread_local std::vector<float> from; f.resize(size_t(count)), at.resize(size_t(count)), from.resize(size_t(count) + 1); int k = -1;
  for (int q = 0; q < count; q++) {
    f[q] = v[size_t(q) * step]; if (f[q] > 1e11f) continue;
    float s = -1e12f; while (k >= 0) { s = ((f[q] + float(q) * q) - (f[at[k]] + float(at[k]) * at[k])) / float(2 * (q - at[k])); if (s > from[k]) break; k--; }
    k++; at[k] = q, from[k] = k ? s : -1e12f;
  }
  if (k < 0) return;
  from[k + 1] = 1e12f; for (int q = 0, i = 0; q < count; q++) { while (from[i + 1] < float(q)) i++; v[size_t(q) * step] = float(q - at[i]) * float(q - at[i]) + f[at[i]]; }
}
// Distance to the nearest cell where `open` is true, in m.
template <class Open> static Floats distance(float cell, Open open) {
  Floats d(size_t(n) * n); for (size_t i = 0; i < d.size(); i++) d[i] = open(i) ? 0.f : 1e12f;
#pragma omp parallel for
  for (int y = 0; y < n; y++) nearest(&d[size_t(y) * n], n, 1);
#pragma omp parallel for
  for (int x = 0; x < n; x++) nearest(&d[size_t(x)], n, n);
#pragma omp parallel for
  for (size_t i = 0; i < d.size(); i++) d[i] = std::max(0.f, std::sqrt(d[i]) - 0.5f) * cell;
  return d;
}
// The shelf in front of a coast: what its rivers brought in the two million years of the ice ages, spread by the waves. Dean's curve as far out as that much fills, at most to 130 m,
// where the sea stood in the ice ages; then the slope into the deep, 1 in 25. Farther out it follows the coast in wider and wider curves.
static double shelf(Floats& ground, float cell, double supply) {
  const Floats exact = distance(cell, [&](size_t i) { return ground[i] >= 0; }); Floats way = exact;
  for (int f = 2, k = 1; n / f >= 16 && f * cell < 13e3f; f *= 2, k++) {  // smooth over a third of the distance
    const Floats wide = fine(rough(exact, f), f);
#pragma omp parallel for
    for (size_t i = 0; i < way.size(); i++) { const float level = std::log2(std::max(1.f, exact[i] / (3 * cell))) - float(k - 1); if (level > 0) way[i] += (wide[i] - way[i]) * std::min(1.f, level); }
  }
  const auto floor = [](float way, float end) { return way < end ? -0.12f * std::pow(way, 2 / 3.f) : -0.12f * std::pow(end, 2 / 3.f) - 0.04f * (way - end); };
  float low = 200, high = 35'657;
  for (int k = 0; k < 14; k++) {
    const float end = std::sqrt(low * high); double need = 0;
#pragma omp parallel for reduction(+ : need)
    for (int y = 0; y < n; y += 4) for (int x = 0; x < n; x += 4) if (const size_t i = size_t(y) * n + x; exact[i] > 0) need += std::max(0.f, floor(way[i], end) - ground[i]);
    (need * 16 * cell * cell > supply ? high : low) = end;
  }
#pragma omp parallel for
  for (size_t i = 0; i < way.size(); i++) if (exact[i] > 0) { const float a = ground[i], b = floor(way[i], low), soft = 0.15f * std::min(-b, 100.f), near = std::max(0.f, 1 - std::fabs(a - b) / soft); ground[i] = std::max(a, b) + 0.25f * soft * near * near; }
  return low;
}
// Rivers cross the new land to the new shore. They wind as rivers on flat land do: the heading swings around the way to the sea as a sine of the distance travelled, one swing in 11 widths (Langbein and Leopold 1966).
struct Rivers { Floats area, flow, to, x, y, bed, east, north; };  // catchment, discharge, drains_to, river_x, river_y, river_height, flow_e, flow_n
static int extend(Rivers& r, Floats& ground, const Floats& came, const Coast& d, const std::vector<size_t>& ends, float cell) {
  const Floats way = distance(cell, [&](size_t i) { return d.shore[i] > 0; }); std::vector<char> river(ground.size(), 0); int count = 0;
  for (size_t from : ends) {
    if (way[from] <= cell || river[from]) continue;
    const float q = std::max(0.f, r.flow[from]), width = 8 * std::sqrt(q) + 1, depth = 0.4f * std::pow(q + 0.1f, 0.4f), swing = std::max(11 * width, 8 * cell); float x = float(from % n) + 0.5f, y = float(from / n) + 0.5f, went = 0; std::vector<size_t> path{from}; const float phase = float(from % 628) * 0.01f;
    while (path.size() < 4000) {
      const int a = int(x), b = int(y); if (a < 4 || b < 4 || a > n - 5 || b > n - 5) break;
      const size_t i = size_t(b) * n + a; const float gx = way[i - 4] - way[i + 4], gy = way[i - 4 * size_t(n)] - way[i + 4 * size_t(n)], turn = std::atan2(gy, gx) + (way[i] > swing / 2 ? 1.f : 2 * way[i] / swing) * std::sin(went * 6.2832f / swing + phase);
      x += 0.25f * std::cos(turn), y += 0.25f * std::sin(turn), went += 0.25f * cell; const size_t j = size_t(int(y)) * n + int(x); if (j == path.back()) continue;
      path.push_back(j); if (d.shore[j] > 0 || river[j]) break;
    }
    const float top = std::max(0.f, std::min(came[from], ground[from])), share = std::min(1.f, width / cell); const int wide = int(width / cell / 2);
    for (size_t k = 0; k + 1 < path.size(); k++) {
      const size_t i = path[k], j = path[k + 1]; if (river[i]) break;
      static const int side[3][3] = {{5, 6, 7}, {4, 8, 0}, {3, 2, 1}}; const int dx = int(j % n) - int(i % n), dy = int(j / n) - int(i / n); const float bed = top * (1 - float(k) / float(path.size())) - depth;
      river[i] = 1, r.area[i] = std::max(r.area[i], r.area[from]), r.flow[i] = std::max(r.flow[i], q), r.to[i] = float(side[dy + 1][dx + 1]), r.x[i] = r.y[i] = 0, r.bed[i] = bed, r.east[i] = q / cell * float(dx), r.north[i] = q / cell * float(dy);
      for (int v = -wide; v <= wide; v++) for (int u = -wide; u <= wide; u++) if (u * u + v * v <= wide * wide) { float& g = ground[size_t(long(i) + v * long(n) + u)]; g = std::min(g, g + (bed - g) * share); }
    }
    count++;
  }
  return count;
}
// Lagoons. The mud under a coastal plain packs together, here by a tenth of its thickness; firm land goes on under it with 1 in 50 (both chosen).
// Waves keep the ridge of the beach up, and rivers the ground beside them with new mud. What sinks between the two fills with water, a little above the sea: rain and spray come in, and the sand of the ridge lets it out slowly.
static void sink(Floats& ground, const Floats& came, const Floats& shore, const Floats& hard, const Floats& area, float cell) {
  const bool rivers = !area.empty(); const auto from = [&](float least) { return distance(cell, [&](size_t i) { return rivers && ground[i] > 0 && area[i] > least; }); };
  const Floats firm = distance(cell, [&](size_t i) { return came[i] > 9 || (came[i] > 0 && hard[i] > 0.4f); }), large = from(27), small = from(23);  // rivers of 134 and of 8 km2
#pragma omp parallel for
  for (size_t i = 0; i < ground.size(); i++) {
    const float a = large[i] / 700, b = small[i] / 200, kept = std::max(std::exp(-a * a), std::exp(-b * b));
    ground[i] -= 0.1f * std::min(30.f, firm[i] / 50) * (1 - kept) * shore::ramp(-shore[i], 250, 700) * (1 - shore::ramp(ground[i], 2.5f, 6));
  }
}
int main(int argc, char** argv) try {
  if (argc < 9) return fprintf(stderr, "usage: shore_square <folder> <cells> <cell m> <years> <fetch km> <swell m> <s> <from> [most cells]\n"), 2;
  folder = argv[1], n = atoi(argv[2]); const double cell = atof(argv[3]), years = atof(argv[4]), fetch = atof(argv[5]) * 1000, swell = atof(argv[6]), long_ = atof(argv[7]), from = (90 - atof(argv[8])) * 0.017453292519943295; const int most = argc > 9 ? atoi(argv[9]) : 1024; const size_t all = size_t(n) * n;
  Floats ground, loose, hard, east, north, turns, water;
  if (!raw("ground_before_coasts.f32", ground) && !load(L::ground, ground)) throw std::runtime_error("no ground");  // a second run starts from the same land
  if (!load(L::loose, loose)) loose.assign(all, 0.f);
  if (!load(L::hardness, hard)) hard.assign(all, 0.5f);
  if ((!raw("wind_strong_e.f32", east) || !raw("wind_strong_n.f32", north)) && (!load(L::wind_e, east) || !load(L::wind_n, north))) throw std::runtime_error("no wind");  // storms make the shore, not the mean wind
  if (!load(L::wind_turn, turns)) turns.assign(all, 0.3f);
  Rivers r; const bool rivers = load(L::catchment, r.area) && raw("discharge.f32", r.flow) && load(L::drains_to, r.to), wet = load(L::water, water);
  if (rivers) for (auto [l, v] : {std::pair{L::river_x, &r.x}, {L::river_y, &r.y}, {L::river_height, &r.bed}, {L::flow_e, &r.east}, {L::flow_n, &r.north}}) if (!load(l, *v)) v->assign(all, 0.f);
  double e = 0, w = 0, turn = 0, sea = 0;
  for (size_t i = 0; i < all; i++) if (ground[i] < 0) e += east[i], w += north[i], turn += turns[i], sea++;
  if (!sea) return puts("no sea here"), 0;

  int f = 1; while (n / f > most) f *= 2;
  const int m = n / f; const double wide = cell * f; Coast c(m, m, wide); c.tide = 1.2; double supply = 0; std::vector<size_t> ends;
  if (rivers) {  // where a river meets the sea it leaves 50 m3 for each km2 of its land and year: a third of what rivers in dry mountains carry (Milliman and Syvitski 1992)
    std::vector<char> taken(size_t(m) * m, 0);
    for (int y = 2; y < n - 2; y++) for (int x = 2; x < n - 2; x++) {
      const size_t i = size_t(y) * n + x; if (ground[i] < 0 || ground[i] > 10 || r.area[i] < 24) continue;
      static const int right[9] = {1, 1, 0, -1, -1, -1, 0, 1, 0}, up[9] = {0, 1, 1, 1, 0, -1, -1, -1, 0}; const int to = std::clamp(int(r.to[i]), 0, 8); const size_t j = size_t(y + up[to]) * n + x + right[to];
      if (j == i || ground[j] < 0 || r.area[j] < r.area[i] - 0.01f) ends.push_back(i);  // on low land its bed is lost in a plain or in the sea
    }
    std::sort(ends.begin(), ends.end(), [&](size_t a, size_t b) { return r.area[a] != r.area[b] ? r.area[a] > r.area[b] : a < b; });
    for (size_t i : ends) {  // the largest first; its arms are not counted again
      const int x = int(i % n) / f, y = int(i / n) / f; if (r.area[i] < 27 || taken[size_t(y) * m + x]) continue;
      const double load = 50 * std::exp2(double(r.area[i])) * 1e-6; const int near = std::max(1, int(std::sqrt(load) * 3 / wide)); c.mouths.push_back({y * m + x, load}); supply += load;
      for (int b = std::max(0, y - near); b <= std::min(m - 1, y + near); b++) for (int a = std::max(0, x - near); a <= std::min(m - 1, x + near); a++) taken[size_t(b) * m + a] = 1;
    }
    printf("%zu river mouths leave %.2f million m3 of sand and mud a year\n", c.mouths.size(), supply * 1e-6);
  }
  const Floats came = ground; if (n * cell > 100e3) printf("shelf %.1f km wide\n", 1e-3 * shelf(ground, float(cell), supply * 2e6));  // a smaller square has the shelf of the larger one it was cut from
  const int F = std::max(1, int(512 / cell)), M = n / F;
  { const int k = std::max(1, int(512 / wide)); const Floats z = rough(ground, f), l = rough(loose, f), h = rough(hard, f), firm = relief(ground, float(cell)); for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) {
      const size_t i = size_t(y) * m + x; const auto at = [&](int a, int b) { return z[size_t(std::clamp(y + b, 0, m - 1)) * m + std::clamp(x + a, 0, m - 1)]; };
      const float slope = std::hypot(at(k, 0) - at(-k, 0), at(0, k) - at(0, -k)) / float(2 * k * wide), swept = 4 * shore::ramp(z[i], -40, -20) * (1 - shore::ramp(z[i], 0.5f, 3)) * (1 - shore::ramp(slope, 0.02f, 0.08f));  // while the sea rose after the ice age its waves drove a sheet of sand before them; it lies on gentle floors
      const float take = std::max(z[i] < 20 ? std::min(l[i], 30.f) : 0.f, swept); c.sand[i] = take, c.rock[i] = z[i] - take, c.hardness[i] = std::max(h[i], 0.55f * shore::ramp(firm[size_t((y * f + f / 2) / F) * M + (x * f + f / 2) / F], 3, 20)); } }
  Floats before(c.rock.size()), had = c.sand; for (size_t i = 0; i < before.size(); i++) before[i] = float(c.ground(int(i)));
  c.climate = sea_climate(e / sea, w / sea, turn / sea, fetch, c.tide, c.gravity);
  if (swell > 0) {  // the wind has half the year, swell the other half: mostly low, a few days three times as high
    for (auto& s : c.climate) s.share *= 0.5;
    const double high[3] = {0.7, 1.4, 2.8}, share[3] = {0.35, 0.13, 0.02}, level[3] = {-0.25, 0.2, 0.55}; for (int k = 0; k < 3; k++) c.climate.push_back({from, swell * high[k], long_ * (0.9 + 0.1 * high[k]), level[k] * c.tide, share[k]});
  }
  double calm = 0, period = 0; for (const auto& s : c.climate) calm += s.share * s.height, period += s.share * s.period;
  printf("wind %.1f east %.1f north m/s, mean waves %.1f m %.1f s, waves on %d x %d cells of %.0f m\n", e / sea, w / sea, calm, period, m, m, wide);
  c.run(years);
  double laid = 0; for (const auto& mouth : c.mouths) laid += mouth.load * years; printf("cut %.0f, became sand %.0f, mud %.0f; rivers left %.0f, waves washed out %.0f (million m3)\n", c.moved.cut * 1e-6, c.moved.to_sand * 1e-6, c.moved.to_mud * 1e-6, laid * 1e-6, c.moved.washed_out * 1e-6);

  // The cells themselves: the change, then the line, then the profile of beach or cliff along it.
  Floats change(before.size()), more(before.size()), high(before.size()); for (size_t i = 0; i < before.size(); i++) change[i] = float(c.ground(int(i))) - before[i], more[i] = c.sand[i] + c.mud[i] - had[i], high[i] = std::max(c.swash[i], 0.f);
  // Where waves work they smooth the land down to the cells: there the worked shore itself counts, elsewhere only what it changed, on top of the finer ground.
  Floats worked(before.size()), after(before.size()); for (size_t i = 0; i < before.size(); i++) { const float g = after[i] = before[i] + change[i]; worked[i] = std::max(g > -60 && g < 4 && c.shore[i] > -1.5f * float(wide) ? 1.f : 0.f, std::min(1.f, 2 * std::fabs(change[i]))) * (1 - shore::ramp(c.hardness[i], 0.2f, 0.4f)); }  // firm headlands stay as rough as they are
  if (f > 1) { worked = fine(worked, f), after = fine(after, f); }
  { const Floats firm = fine(c.hardness, f); for (size_t i = 0; i < all; i++) hard[i] = std::max(hard[i], firm[i]); }
  change = fine(change, f), more = fine(more, f); Coast d(n, n, cell); d.tide = c.tide;
  d.swash = fine(high, f); { const Floats s = fine(c.sand, f); for (size_t i = 0; i < all; i++) d.sand[i] = std::max(0.f, s[i]), d.rock[i] = f > 1 ? ground[i] + change[i] + (after[i] - ground[i] - change[i]) * worked[i] - d.sand[i] : ground[i] + change[i] - d.sand[i]; }
  d.outline();
  const Floats waves = fine(c.wave_height, f); Floats result(all), tides(all, float(c.tide)), plain(all), wash = fine(c.wash, f), beach = fine(c.beach, f);
  if (f > 1) for (size_t i = 0; i < all; i++) { d.wash[i] = std::max(0.3f, wash[i]); d.beach[i] = std::max(d.beach[i], beach[i]); }  // how high waves wash is a thing of the coarse cells that carried them
  for (size_t i = 0; i < all; i++) result[i] = d.rock[i] + d.sand[i], loose[i] = std::max(0.f, loose[i] + more[i]);
  if (cell <= shore::WIDEST) {
#pragma omp parallel for
    for (int y = 0; y < n; y++) {
      const size_t row = size_t(y) * n; shore::height({&d.shore[row], &d.wash[row], &d.beach[row], &d.cliff[row], &tides[row], &hard[row], n}, float(cell), &plain[row]);
      for (size_t i = row; i < row + size_t(n); i++) {
        const float s = d.shore[i], far = s > 0 ? shore::ramp(s, 200, shore::REACH) : shore::ramp(-s, 150, 500), river = std::max(wet && ground[i] > 0 ? shore::ramp(water[i], 0.1f, 0.6f) : 0.f, rivers && ground[i] > 0 ? shore::ramp(r.area[i], 26, 28) : 0.f);
        const float keep = std::fabs(s) >= shore::REACH ? 1.f : std::max(far, river), now = plain[i] + (result[i] - plain[i]) * keep; loose[i] = std::max(loose[i] + std::max(0.f, now - result[i]), d.beach[i] * 3 * (1 - keep)); result[i] = now;
      }
    }
  }
  if (n * cell > 100e3) sink(result, came, d.shore, hard, r.area, float(cell));  // a smaller square is cut from the larger one
  if (rivers) {
    printf("%d rivers cross new land\n", extend(r, result, came, d, ends, float(cell)));
    for (auto [l, v] : {std::pair{L::catchment, &r.area}, {L::drains_to, &r.to}, {L::river_x, &r.x}, {L::river_y, &r.y}, {L::river_height, &r.bed}, {L::flow_e, &r.east}, {L::flow_n, &r.north}}) save(std::string(info(l).name) + ".f32", v->data(), all * 4);
    save("discharge.f32", r.flow.data(), all * 4);
  }
  if (FILE* old = fopen((folder + "/ground_before_coasts.f32").c_str(), "rb")) fclose(old); else save("ground_before_coasts.f32", came.data(), all * 4);
  if (!wet) water.assign(all, 0.f);
  const float still = 0.3f, back = std::max(40.f, 1.5f * float(cell)); size_t lagoon = 0;
  for (size_t i = 0; i < all; i++) if (d.shore[i] < -back && result[i] < still) water[i] = still - result[i], lagoon++; else if (came[i] < 0 || result[i] < 0) water[i] = std::max(0.f, -result[i]);
  printf("lagoons and ponds behind the beach: %.0f km2\n", double(lagoon) * cell * cell * 1e-6);
  store(L::ground, result), store(L::loose, loose), store(L::water, water), store(L::wave_height, waves), store(L::wave_period, Floats(all, float(period))), store(L::tide, tides);
  store(L::shore, d.shore), store(L::shore_time, d.shore_time), store(L::wash, d.wash), store(L::beach, d.beach), store(L::cliff, d.cliff);
  double sandy = 0, line = 0; for (size_t i = 0; i < all; i++) if (std::fabs(d.shore[i]) < cell) line++, sandy += d.beach[i];
  printf("shore of about %.0f km, %.0f%% of it sand\n", line * cell / 2000, 100 * sandy / std::max(1.0, line));
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
