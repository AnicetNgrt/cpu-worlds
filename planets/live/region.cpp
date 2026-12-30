// Step 3 of a region of the live land: valleys, floodplains, deltas. region <folder> <latitude> <longitude> <cells across> <cell in m> <places>
// Reads <folder>/ground_before_rivers.f32 (m above the sea) and, when they are there, hardness (.f32 or .u8), buried.f32 (m of loose material over the rock), rain.f32 and
// evaporation.f32 (mm a year). Without them the rock is even and bare, and rain and thirst come from the game's own map. Writes the layers of state/layers.def that rivers make,
// in their units, as floats. What is not a number is never written.
// With <folder> <latitude> <longitude> <cells across> <cell in m> of a finished larger region it goes on from there: that region's ground, loose material and climate, and
// the rivers that come in over the edge. The square is that of squares.hpp. <places>: "x y z radius" in m; they keep their ground, with 40 km to get there.
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "balance.hpp"
#include "squares.hpp"
#include "terrain.hpp"
#include "../simulate/rivers.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc < 7) return fprintf(stderr, "usage: region <folder> <latitude> <longitude> <cells across> <cell in m> <places> [million years] [smooth in m] [the larger region: folder latitude longitude cells cell]\n"), 2;
  const std::string folder = std::string(argv[1]) + "/"; const int n = atoi(argv[4]); int bits = 0; while (1 << bits < n) bits++; const double cell = atof(argv[5]); const live::Square square = live::square(atof(argv[2]), atof(argv[3]), n, cell); const size_t all = size_t(n) * n;
  auto load = [](const std::string& path, size_t many) { std::vector<float> v; if (FILE* f = fopen((path + ".f32").c_str(), "rb")) { v.resize(many); if (fread(v.data(), 4, many, f) != many) throw std::runtime_error("short file " + path); fclose(f); }
    else if (FILE* f = fopen((path + ".u8").c_str(), "rb")) { std::vector<uint8_t> b(many); if (fread(b.data(), 1, many, f) != many) throw std::runtime_error("short file " + path); fclose(f); v.resize(many); for (size_t i = 0; i < many; i++) v[i] = b[i] / 255.f; }
    return v; };
  if (1 << bits != n) return fprintf(stderr, "needs a power of two cells across\n"), 1;
  Fields f; const bool inside = argc > 13; const live::Square large = inside ? live::square(atof(argv[10]), atof(argv[11]), atoi(argv[12]), atof(argv[13])) : square; const int many = large.n; const std::string from = inside ? std::string(argv[9]) + "/" : folder;
  auto find = [](const live::Square& s, const double* p, double& x, double& y) { x = y = 0; for (int k = 0; k < 3; k++) x += p[k] * s.e[k], y += p[k] * s.f[k]; x = x / s.cell + 0.5 * s.n - 0.5, y = y / s.cell + 0.5 * s.n - 0.5; };  // cells, as point() takes them
  std::vector<std::array<double, 4>> places; { FILE* p = fopen(argv[6], "r"); std::array<double, 4> q; while (p && fscanf(p, "%lf %lf %lf %lf", &q[0], &q[1], &q[2], &q[3]) == 4) { const double r = 1 / std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]); places.push_back({q[0] * r, q[1] * r, q[2] * r, q[3]}); } if (p) fclose(p); }
  if (places.empty()) return fprintf(stderr, "no places\n"), 1;
  // Straight valleys of the larger region are a trace of its cells: here the land is bent a little, not at the edge, the sea or a place. shift: m to the east and north
  std::vector<float> free(all), &east = f["shift_e"], &north = f["shift_n"]; east.resize(all), north.resize(all); const std::vector<float> above = inside ? load(from + "ground", size_t(many) * many) : std::vector<float>();
  auto soft = [](double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); };
  auto patch = [&](int seed, const double* p, double size) {  // -1 to 1
    double v = 0, w[3]; int64_t c[3]; for (int k = 0; k < 3; k++) { const double t = p[k] / size; c[k] = int64_t(std::floor(t)), w[k] = soft(t - double(c[k])); }
    for (int q = 0; q < 8; q++) v += (q & 1 ? w[0] : 1 - w[0]) * (q & 2 ? w[1] : 1 - w[1]) * (q & 4 ? w[2] : 1 - w[2]) * disturbance(uint64_t(seed), int(c[2] + (q >> 2)), c[0] + (q & 1), c[1] + (q >> 1 & 1)); return v; };
#pragma omp parallel for
  for (size_t i = 0; i < all; i++) {
    double p[3], d[3], x, y, w = 1; const double a = double(i % size_t(n)), b = double(i / size_t(n)); square.point(a, b, p); for (int k = 0; k < 3; k++) d[k] = p[k] / live::RADIUS;
    for (const auto& q : places) { const double far = std::sqrt((d[0] - q[0]) * (d[0] - q[0]) + (d[1] - q[1]) * (d[1] - q[1]) + (d[2] - q[2]) * (d[2] - q[2])) * live::RADIUS; w = std::min(w, soft((far - q[3] - 4000) / 40'000)); }
    free[i] = float(w); if (!inside) continue;
    find(large, p, x, y); const double h = above[size_t(std::clamp(int(y + 0.5), 0, many - 1)) * many + size_t(std::clamp(int(x + 0.5), 0, many - 1))], wide = 18 * large.cell, fine = 7 * large.cell;
    w *= soft((h - 20) / 180) * soft(std::min({a, b, n - 1 - a, n - 1 - b}) * cell / wide); east[i] = float(w * (wide * patch(501, p, wide) + fine * patch(502, p, fine)) / 8), north[i] = float(w * (wide * patch(503, p, wide) + fine * patch(504, p, fine)) / 8);
  }
  auto read = [&](const char* name, const char* theirs) {  // from this folder, else from the larger region through a smooth curve
    std::vector<float> v = load(folder + name, all); if (!v.empty() || !inside) return v;
    const std::vector<float> w = load(from + theirs, size_t(many) * many); if (w.empty()) return v;
    v.resize(all);
#pragma omp parallel for
    for (size_t i = 0; i < all; i++) {
      double p[3], x, y; square.point(double(i % size_t(n)), double(i / size_t(n)), p); find(large, p, x, y); x += east[i] / large.cell, y += north[i] / large.cell; x = std::clamp(x, 1.0, many - 3.0), y = std::clamp(y, 1.0, many - 3.0); const int a = int(x), b = int(y); double sum = 0, least = 1e30, most = -1e30;
      auto curve = [](double t, double* k) { k[0] = t * (-0.5 + t * (1 - 0.5 * t)), k[1] = 1 + t * t * (-2.5 + 1.5 * t), k[2] = t * (0.5 + t * (2 - 1.5 * t)), k[3] = t * t * (-0.5 + 0.5 * t); }; double kx[4], ky[4]; curve(x - a, kx), curve(y - b, ky);
      for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) { const double h = w[size_t(b + r - 1) * many + size_t(a + c - 1)]; sum += kx[c] * ky[r] * h; if (r % 3 && c % 3) least = std::min(least, h), most = std::max(most, h); }
      v[i] = float(std::clamp(sum, least, most));
    }
    return v; };
  f["ground"] = read("ground_before_rivers", "ground"); if (f["ground"].empty()) return fprintf(stderr, "needs ground_before_rivers.f32\n"), 1;
  f["hardness"] = read("hardness", "hardness"); if (f["hardness"].empty()) f["hardness"].assign(all, 0.5f);
  f["buried"] = read("buried", "loose"); if (f["buried"].empty()) f["buried"].assign(all, 0);
  const auto rain = read("rain", "rain"), air = read("evaporation", "evaporation"); auto& start = f["ground"]; std::vector<float> &keep = f["keep"], &storm = f["storm"], &runoff = f["runoff"], &thirst = f["thirst"]; storm.resize(all), keep.resize(all), runoff.resize(all), thirst.resize(all);
  if (inside) {  // where a river of the larger region crosses the edge
    auto &water = f["inflow"], &mud = f["inflow_load"], &land = f["inflow_area"]; water.resize(all), mud.resize(all), land.resize(all);
    const size_t cells = size_t(many) * many; const auto to = load(from + "drains_to", cells), flow = load(from + "discharge", cells), carried = load(from + "sediment", cells), area = load(from + "catchment", cells), high = load(from + "ground", cells);
    if (to.empty() || flow.empty() || carried.empty() || area.empty()) return fprintf(stderr, "the larger region has no rivers\n"), 1;
    auto place = [&](size_t i, double& x, double& y) { double p[3]; large.point(double(i % size_t(many)), double(i / size_t(many)), p); find(square, p, x, y); return x >= 0 && y >= 0 && x <= n - 1 && y <= n - 1; };
    int rivers = 0; const int reach = int(large.cell / cell);
    for (size_t i = 0; i < cells; i++) if (to[i] < 8 && high[i] > 0) {
      const size_t j = i + size_t(Grid::DY[int(to[i])] * many + Grid::DX[int(to[i])]); double x, y; if (j >= cells || place(i, x, y) || !place(j, x, y)) continue;
      const int a = std::clamp(int(x), reach + 2, n - reach - 3), b = std::clamp(int(y), reach + 2, n - reach - 3); size_t low = size_t(b) * n + a;  // the bed: the lowest cell near
      for (int r = -reach; r <= reach; r++) for (int c = -reach; c <= reach; c++) if (const size_t k = size_t(b + r) * n + size_t(a + c); start[k] < start[low]) low = k;
      const double year = 31'557'600, v = flow[i] * year; water[low] += float(v), mud[low] += float(v * std::exp2(carried[i]) / 2.7e6), land[low] += std::exp2(area[i]), rivers += flow[i] > 1;
    }
    printf("%d rivers of more than 1 m3/s come in\n", rivers);
  }
#pragma omp parallel for
  for (size_t i = 0; i < all; i++) {
    double p[3]; square.point(double(i % size_t(n)), double(i / size_t(n)), p); if (start[i] <= 0) start[i] = std::min(-1.f, float(peri::geo::hydro::datum<true>(p[0], p[1], p[2]) - 7790));  // the game gives the water, here the floor counts
    for (double& v : p) v /= live::RADIUS;
    const auto map = live::air(p[0], p[1], p[2]); const double r = rain.empty() ? map.rain : rain[i] / 1000, e = air.empty() ? map.loss : air[i] / 1000;
    runoff[i] = float(std::max(1e-3, peri::rain::runoff(r * 1000, e * 1000) / 1000)), thirst[i] = float(e - r); keep[i] = free[i] <= 0; storm[i] = float(r * (0.15 + 0.6 * soft((0.65 - r / std::max(0.05, e)) / 0.45)));  // bare ground sheds more than half of a storm
  }
  ValleyRules rules; rules.gravity = 9.80665, rules.years = argc > 7 ? atof(argv[7]) * 1e6 : 10e6, rules.smooth = argc > 8 ? atof(argv[8]) : 0; if (inside) rules.widest = large.cell / 1.5, rules.country = 10'000, rules.steps = 40;
  const auto old = start; f["ground_before_rivers"] = old; rivers(f, bits, cell, rules); auto& ground = start; double land = 0, before = 0, after = 0, moved = 0, top = 0, wet = 0; std::vector<double> flow;
  for (size_t i = 0; i < all; i++) { ground[i] = old[i] + (ground[i] - old[i]) * free[i]; if (ground[i] > 0) land++, before += old[i], after += ground[i], moved += std::fabs(ground[i] - old[i]), top = std::max(top, double(ground[i])), wet += f["water"][i] > 0, flow.push_back(f["discharge"][i]); }
  std::sort(flow.begin(), flow.end()); printf("land %.0f%%, mean height %.0f m before and %.0f m now, highest %.0f m, changed by %.0f m on average, lakes %.1f%%. Largest river %.0f m3/s\n", 100 * land / double(all), before / land, after / land, top, moved / land, 100 * wet / land, flow.empty() ? 0 : flow.back());
  const auto& receiver = f["receiver"]; auto &rx = f["river_x"], &ry = f["river_y"], &rh = f["river_height"], &to = f["drains_to"]; for (auto* v : {&rx, &ry, &rh, &to}) v->resize(all);
#pragma omp parallel for
  for (size_t i = 0; i < all; i++) {
    const int64_t x = int64_t(i % size_t(n)), y = int64_t(i / size_t(n)), r = std::bit_cast<uint32_t>(receiver[i]); int d = 0; while (d < 8 && i + size_t(Grid::DY[d] * n + Grid::DX[d]) != size_t(r)) d++;
    rx[i] = float(0.4 * disturbance(101, 0, x, y)), ry[i] = float(0.4 * disturbance(201, 0, x, y)), rh[i] = old[i] + (rh[i] - old[i]) * free[i], to[i] = float(d);
  }
  const char* const names[] = {"ground_before_rivers", "ground", "water", "flow_e", "flow_n", "catchment", "wetness", "loose", "grain", "roundness", "sorting", "sediment", "discharge", "river_x", "river_y", "river_height", "drains_to", "shift_e", "shift_n"};
  for (const char* name : names) { const auto& v = f[name]; if (v.size() != all) return fprintf(stderr, "%s has %zu cells instead of %zu\n", name, v.size(), all), 1; for (size_t i = 0; i < all; i++) if (!std::isfinite(v[i])) return fprintf(stderr, "%s is not a number at %zu, %zu. Nothing is written\n", name, i % size_t(n), i / size_t(n)), 1; }
  for (const char* name : names) { FILE* o = fopen((folder + name + ".f32").c_str(), "wb"); if (!o || fwrite(f[name].data(), 4, all, o) != all || fclose(o)) return fprintf(stderr, "cannot write %s\n", name), 1; }
}
