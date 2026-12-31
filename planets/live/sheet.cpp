// Writes the sheet that tells the game what a land is (PERI_LAND, format: game/scene/render/land-sheet.hpp) from the plain layers of a region.
// sheet <out> <latitude> <longitude> <cells across> <cell in m> <folder> [the same five for a finer square inside, ...]
// Folders and layers: layers.hpp.
#include <map>
#include <numeric>
#include "layers.hpp"
#include "core.h"
#include "terrain.hpp"
#include "land-sheet.hpp"
using namespace cw::live; namespace sheet = peri::landsheet;
#define SAME(name) static_assert(number(#name) == sheet::name, "land-sheet.hpp and layers.def disagree");
SAME(ground) SAME(water) SAME(ice) SAME(lake) SAME(lake_level) SAME(known) SAME(bed_start) SAME(rock) SAME(hardness) SAME(bed_e) SAME(bed_n) SAME(bed_thickness) SAME(bed_height) SAME(crack_direction) SAME(crack_spacing) SAME(loose) SAME(grain) SAME(sorting) SAME(roundness) SAME(soil) SAME(dust)
SAME(catchment) SAME(wetness) SAME(tide) SAME(snow) SAME(snow_density) SAME(snow_age) SAME(snow_drift) SAME(warmth) SAME(warmth_swing) SAME(rain) SAME(wind_e) SAME(wind_n)
SAME(plant) SAME(cover) SAME(plant_height) SAME(plant_health) SAME(lichen) SAME(tree_cover) SAME(needle_share) SAME(shrub_share) SAME(sand) SAME(sand_grass) SAME(shore) SAME(wash) SAME(beach) SAME(cliff) SAME(red) SAME(green) SAME(blue)
static_assert(CORE == sheet::CORE);
constexpr int SLOW[] = {12, 13, 17, 36, 41, 42, 50, 51, 52, 53, 54, 93, 94, 95};  // these change little from cell to cell: half as many cells each way
// Rivers as lines: one smooth curve through the points where the water runs (river_x, river_y), each cell one piece of it from halfway to its donor to halfway to the cell it drains to.
// The water falls along it and never rises. How it bends, how far it is braided and how far it is from its mouth shape its bed and banks. A tile of 2 x 2 cells lists the pieces that reach it, in metres from its own middle. Read by game/scene/render/land-river.hpp.
struct River { std::vector<uint32_t> tiles; std::vector<float> pieces; double kilometres = 0; };
River river(const Square& s, const std::string& folder, const std::vector<float>& ground, const std::vector<float>& share, const std::vector<float>& level) {
  River out; const int n = s.n; const size_t all = size_t(n) * n; if (ground.size() != all || s.cell > 200) return out;  // wider cells know valleys, not rivers
  const auto field = [&](const char* name) { std::vector<float> v; if (std::filesystem::exists(folder + "/" + name + ".f32")) v = load<float>(folder + "/" + name + ".f32"); if (v.size() != all) v.clear(); return v; };
  std::vector<float> flow = field("discharge"), way = field("drains_to"), dx = field("river_x"), dy = field("river_y"), bed = field("river_height"); constexpr int X[8] = {1, 1, 0, -1, -1, -1, 0, 1}, Y[8] = {0, 1, 1, 1, 0, -1, -1, -1};
  if (flow.empty() || way.empty()) {
    const auto e = field("flow_e"), f = field("flow_n"); if (e.empty() || f.empty()) return out; flow.resize(all), way.resize(all);
#pragma omp parallel for
    for (size_t i = 0; i < all; i++) flow[i] = float(std::hypot(e[i], f[i]) * s.cell), way[i] = float(int(std::lround(std::atan2(f[i], e[i]) / 0.7853981633974483) + 8) % 8);
  }
  const auto wide = [&](size_t i) { return 4.5 * std::sqrt(std::max(0.f, flow[i])); };  // m, of a river at its mean flow
  const auto depth = [&](size_t i) { return .3 * std::pow(double(std::max(0.f, flow[i])), .36); };
  const auto next = [&](size_t i) -> int64_t { const int k = int(way[i]); if (k < 0 || k > 7) return -1; const int x = int(i % n) + X[k], y = int(i / n) + Y[k]; return x < 0 || y < 0 || x >= n || y >= n ? -1 : int64_t(y) * n + x; };
  const auto lake = [&](size_t i) { return !share.empty() && share[i] > 0; }; const double least = std::max(.6, s.cell / 40);
  const auto inner = [&](size_t i) { const int x = int(i % n), y = int(i / n); return (std::min({x, y, n - 1 - x, n - 1 - y}) + .5) / n; };
  std::vector<uint8_t> runs(all), donors(all); std::vector<float> high(all, 1e9f); std::vector<size_t> order;
#pragma omp parallel for
  for (size_t i = 0; i < all; i++) runs[i] = inner(i) >= sheet::OWN && wide(i) >= least && ground[i] > -20;
  for (size_t i = 0; i < all; i++) if (runs[i]) if (const auto k = next(i); k >= 0 && runs[size_t(k)]) donors[size_t(k)]++;
  for (size_t i = 0; i < all; i++) if (runs[i] && !donors[i]) order.push_back(i);
  std::vector<std::vector<uint32_t>> list(size_t(n / 2) * (n / 2)); std::vector<std::array<double, sheet::PIECE>> pieces; std::vector<uint8_t> left = donors;
  for (size_t at = 0; at < order.size(); at++) if (const auto k = next(order[at]); k >= 0 && runs[size_t(k)] && !--left[size_t(k)]) order.push_back(size_t(k));  // from the springs down: every donor comes before the cell it drains to
  std::vector<std::array<float, 2>> spot(all); std::vector<int32_t> main(all, -1);  // in cells from the corner; the donor that brings the most water
  for (const size_t i : order) { spot[i] = {float(i % n) + .5f + (dx.empty() ? 0 : dx[i]), float(i / n) + .5f + (dy.empty() ? 0 : dy[i])}; if (const auto k = next(i); k >= 0) if (auto& m = main[size_t(k)]; m < 0 || flow[i] > flow[size_t(m)]) m = int32_t(i); }
  const auto under = [&](double x, double y) { return between(ground, n, x - .5, y - .5); };
  for (int pass = 0; pass < 10; pass++) {  // the way from cell to cell is a stair: water runs in bends, along the lowest ground there; the last passes only smooth
    const auto was = spot;
#pragma omp parallel for
    for (size_t at = 0; at < order.size(); at++) if (const size_t i = order[at]; main[i] >= 0) if (const auto k = next(i); k >= 0 && runs[size_t(k)]) {
      const auto &a = was[size_t(main[i])], &c = was[size_t(k)]; const double x = .5 * was[i][0] + .25 * (a[0] + c[0]), y = .5 * was[i][1] + .25 * (a[1] + c[1]), ax = c[1] - a[1], ay = a[0] - c[0], w = .3 / std::max(1e-3, std::hypot(ax, ay));
      const double low = under(x - ax * w, y - ay * w), here = under(x, y), high = under(x + ax * w, y + ay * w), step = pass > 6 || (here <= low && here <= high) ? 0 : low < high ? -w : w;
      const double bx = i % n + .5, by = double(i / n) + .5; spot[i] = {float(std::clamp(x + ax * step, bx - 1, bx + 1)), float(std::clamp(y + ay * step, by - 1, by + 1))};
    }
  }
  for (const size_t i : order) {  // the water: never over the ground that it runs on, and never up
    const float top = float(under(spot[i][0], spot[i][1]) - .3); high[i] = std::max(0.f, std::min(high[i], lake(i) ? level[i] : bed.empty() || inner(i) < .1 ? top : std::min(top, float(bed[i] + depth(i)))));
    if (const auto k = next(i); k >= 0 && runs[size_t(k)]) high[size_t(k)] = std::min(high[size_t(k)], high[i]);
  }
  // How sharp the river turns (its width over the radius, 1 is a sharp bend to the right), as a mean over its last and next cells. How far it is braided: too steep for its size to keep one bed (Leopold and Wolman 1957; the
  // flow that shapes a bed is about four times the mean), too gentle for a torrent, and with a flat valley floor to spread over. How many of its own widths lie between a cell and the mouth.
  std::vector<std::array<float, 2>> form(all); std::vector<double> up(all);
  for (const size_t i : order) if (const auto k = next(i); main[i] >= 0 && k >= 0 && runs[size_t(k)]) {
    const auto &a = spot[size_t(main[i])], &p = spot[i], &c = spot[size_t(k)]; const double ax = p[0] - a[0], ay = p[1] - a[1], bx = c[0] - p[0], by = c[1] - p[1], cx = c[0] - a[0], cy = c[1] - a[1], la = std::hypot(ax, ay), lb = std::hypot(bx, by), lc = std::hypot(cx, cy);
    if (std::min({la, lb, lc}) < .05) continue;
    const double w = wide(i) / s.cell, fall = (high[size_t(main[i])] - high[size_t(k)]) / ((la + lb) * s.cell), away = std::max(1., 2.5 * w), rise = (std::max(0., under(p[0] - cy / lc * away, p[1] + cx / lc * away) - high[i]) + std::max(0., under(p[0] + cy / lc * away, p[1] - cx / lc * away) - high[i])) / (2 * away * s.cell);
    const auto step = [](double from, double to, double x) { const double t = std::clamp((x - from) / (to - from), 0., 1.); return t * t * (3 - 2 * t); };
    form[i] = {float(-3.5 * w * 2 * (ax * by - ay * bx) / (la * lb * lc)), float(step(1, 3, fall / (.0125 * std::pow(4. * flow[i], -.44))) * step(.05, .025, fall) * step(.12, .04, rise) * step(3, 6, wide(i)))};
  }
  for (int pass = 0; pass < 6; pass++) { const auto was = form; for (const size_t i : order) if (const auto k = next(i); main[i] >= 0 && k >= 0 && runs[size_t(k)]) for (size_t d = 0; d < 2; d++) form[i][d] = .5f * was[i][d] + .25f * (was[size_t(main[i])][d] + was[size_t(k)][d]); }
  for (size_t at = order.size(); at--;) if (const size_t i = order[at]; true) if (const auto k = next(i); k >= 0 && runs[size_t(k)]) up[i] = up[size_t(k)] + std::hypot(spot[i][0] - spot[size_t(k)][0], spot[i][1] - spot[size_t(k)][1]) * s.cell / wide(i);
  const auto point = [&](size_t i, double* p) { p[0] = spot[i][0], p[1] = spot[i][1]; };
  const auto piece = [&](int64_t from, size_t i, int64_t to) {
    double p[2], a[2], c[2]; point(i, p), point(from < 0 ? i : size_t(from), a), point(to < 0 || !runs[size_t(to)] ? i : size_t(to), c); const auto h = [&](int64_t j) { return double(high[j < 0 || high[size_t(j)] > 1e8f ? i : size_t(j)]); };  // a cell without a river of its own: level from here on
    const double deep = depth(i), w = wide(i), reach = .375 * 2 + .75 * std::max(w, from < 0 ? 0 : wide(size_t(from))) / s.cell * (1 + 1.8 * std::max({form[i][1], form[from < 0 ? i : size_t(from)][1], form[to < 0 || !runs[size_t(to)] ? i : size_t(to)][1]})); std::array<double, sheet::PIECE> q{}; for (int d = 0; d < 2; d++) q[size_t(d)] = (a[d] + p[d]) / 2, q[size_t(2 + d)] = p[d], q[size_t(4 + d)] = (c[d] + p[d]) / 2;
    const auto joint = [&](double x, double y, double above, double below) { return std::max(below, std::min((above + below) / 2, under(x, y) - .1)); };  // not over the ground between two cells either
    q[6] = joint(q[0], q[1], h(from), h(int64_t(i))), q[7] = h(int64_t(i)), q[8] = joint(q[4], q[5], h(int64_t(i)), h(to)), q[9] = from < 0 ? 0 : wide(size_t(from)) / 2, q[10] = w / 2, q[11] = from < 0 ? 0 : depth(size_t(from)), q[12] = deep;
    const auto over = [&](double x, double y, double water) { return between(ground, n, x - .5, y - .5) - water - .1 - .5 * deep; }; q[13] = over(q[0], q[1], q[6]), q[15] = over(q[4], q[5], q[8]);  // how far the ground on the line stands over its bank
    q[14] = 2 * over((q[0] + 2 * q[2] + q[4]) / 4, (q[1] + 2 * q[3] + q[5]) / 4, (q[6] + 2 * q[7] + q[8]) / 4) - (q[13] + q[15]) / 2; const size_t f = from < 0 ? i : size_t(from), g = to < 0 || !runs[size_t(to)] ? i : size_t(to);
    q[16] = (form[f][0] + form[i][0]) / 2, q[17] = form[i][0], q[18] = (form[i][0] + form[g][0]) / 2, q[19] = (form[f][1] + form[i][1]) / 2, q[20] = (form[i][1] + form[g][1]) / 2, q[21] = (up[f] + up[i]) / 2, q[22] = (up[i] + up[g]) / 2;
    const auto id = uint32_t(pieces.size()); pieces.push_back(q);
    out.kilometres += (std::hypot(q[2] - q[0], q[3] - q[1]) + std::hypot(q[4] - q[2], q[5] - q[3])) * s.cell / 1000;
    const auto span = [&](int d) { return std::pair(int(std::floor((std::min({q[size_t(d)], q[size_t(2 + d)], q[size_t(4 + d)]}) - reach) / 2)), int(std::floor((std::max({q[size_t(d)], q[size_t(2 + d)], q[size_t(4 + d)]}) + reach) / 2))); }; const auto [x0, x1] = span(0); const auto [y0, y1] = span(1);
    for (int y = std::max(0, y0); y <= std::min(n / 2 - 1, y1); y++) for (int x = std::max(0, x0); x <= std::min(n / 2 - 1, x1); x++) list[size_t(y) * (n / 2) + x].push_back(id);
  };
  for (const size_t i : order) if (!lake(i)) {
    const int64_t to = next(i); bool any = false; const int x = int(i % n), y = int(i / n);
    for (int k = 0; k < 8; k++) { const int a = x - X[k], b = y - Y[k]; if (a < 0 || b < 0 || a >= n || b >= n) continue; const size_t j = size_t(b) * n + a; if (runs[j] && int(way[j]) == k) piece(int64_t(j), i, to), any = true; }
    if (!any) piece(-1, i, to);
  }
  out.tiles.resize(list.size()); size_t most = 0;
  for (size_t t = 0; t < list.size(); t++) {
    auto& l = list[t]; most = std::max(most, l.size()); if (l.size() > 31) std::nth_element(l.begin(), l.begin() + 31, l.end(), [&](uint32_t a, uint32_t b) { return pieces[a][10] > pieces[b][10]; }), l.resize(31);  // the widest ones
    out.tiles[t] = uint32_t(out.pieces.size() / sheet::PIECE) << 5 | uint32_t(l.size()); const double mx = double(t % size_t(n / 2)) * 2 + 1, my = double(t / size_t(n / 2)) * 2 + 1;
    for (const uint32_t id : l) for (int k = 0; k < sheet::PIECE; k++) { const double v = pieces[id][size_t(k)]; out.pieces.push_back(float(k < 6 ? (v - (k & 1 ? my : mx)) * s.cell : v)); }
  }
  const auto cut = std::ranges::count_if(pieces, [](const auto& q) { return std::max(q[13], q[15]) > 5; }), over = std::ranges::count_if(pieces, [](const auto& q) { return std::min(q[13], q[15]) < -2; });
  printf("%s: %.0f km of rivers in %zu pieces, at most %zu in a tile. %.2f%% cut more than 5 m into the ground, %.2f%% stand more than 2 m over it\n", folder.c_str(), out.kilometres, pieces.size(), most, 100. * cut / pieces.size(), 100. * over / pieces.size()); return out;
}
int main(int argc, char** argv) try {
  if (argc < 7 || (argc - 2) % 5) return fprintf(stderr, "usage: sheet <out> <latitude> <longitude> <cells> <cell in m> <folder> [...]\n"), 2;
  std::vector<uint32_t> head(16); std::string part = std::string(argv[1]) + ".part", body = part + ".data"; FILE* data = fopen(body.c_str(), "wb"); if (!data) throw std::runtime_error("cannot write"); uint64_t at = 0;
  const auto put = [&](const void* p, size_t bytes) { if (fwrite(p, 1, bytes, data) != bytes) throw std::runtime_error("cannot write"); at += bytes; };
  const auto align = [&](size_t to) { static const char zero[4096]{}; put(zero, (to - at % to) % to); };
  const int squares = (argc - 2) / 5; head[0] = sheet::MAGIC, head[1] = sheet::VERSION, head[2] = uint32_t(squares);
  std::vector<std::vector<sheet::Row>> each(static_cast<size_t>(squares)); std::vector<Square> list; for (int k = 0; k < squares; k++) { char** a = argv + 2 + 5 * k; list.push_back(square(atof(a[0]), atof(a[1]), atoi(a[2]), atof(a[3]))); }
  const auto file = [&](int k, const Def& d) { return std::string(argv[6 + 5 * k]) + "/" + std::string(d.name); };
  std::vector<std::string> folders; for (int k = 0; k < squares; k++) folders.push_back(argv[6 + 5 * k]);
  const auto read = [&](int number) { return read_layer(list, folders, number); };
  Layers ground = read(sheet::ground), water = read(sheet::water), share(list.size()), level(list.size());
  for (size_t k = 0; k < list.size(); k++) if (!water[k].empty() && ground[k].size() == water[k].size()) {
    sea(ground[k], water[k], side(water[k]));  // the game draws the sea itself: here only lakes and rivers
    lakes(ground[k], water[k], side(water[k]), share[k], level[k]);
  }
  for (int k = 0; k < squares; k++) if (const River r = river(list[size_t(k)], argv[6 + 5 * k], ground[size_t(k)], share[size_t(k)], level[size_t(k)]); !r.pieces.empty()) {
    align(4096); sheet::Row row{}; row.layer = sheet::river_lines, row.type = sheet::LINES, row.n = uint32_t(list[size_t(k)].n / 2), row.levels = 1, row.scale = float(2 * list[size_t(k)].cell), row.offset = float(list[size_t(k)].cell), row.at = at;
    put(r.tiles.data(), r.tiles.size() * 4), align(64), row.start[1] = at - row.at, put(r.pieces.data(), r.pieces.size() * 4), row.start[2] = at - row.at; each[size_t(k)].push_back(row);
  }
  const std::vector<float> widest = ground[0];
  for (const int number : CARRIED) {
    const Def& d = def(number); const bool kind = d.unit == "id"; const Mean how = kind ? KIND : number == sheet::lake_level ? LEVEL : MEAN; Layers all;
    if (number == sheet::ground) all.swap(ground); else if (number == sheet::lake) all.swap(share); else if (number == sheet::lake_level) all.swap(level);
    else if (number == sheet::known) { all.resize(list.size()); if (!widest.empty()) all[0] = known(widest, list[0].n, list[0].cell, std::min(list[0].n, 256)); }
    else if (number == sheet::bed_start) { all = read(sheet::bed_height); for (auto& v : all) if (v.size() == widest.size()) for (size_t i = 0; i < v.size(); i++) v[i] = widest[i] - v[i]; else v.clear(); }  // smooth where the ground is rough, so it holds between the cells
    else all = read(number);
    for (int k = 0; k < squares; k++) {
      std::vector<float>& v = all[size_t(k)]; if (v.empty()) continue;
      if (std::ranges::count(SLOW, number)) v = halved(v, side(v), how);
      const std::string name = file(k, d); const int n = side(v); const auto [least, most] = std::minmax_element(v.begin(), v.end()); const float low = *least, high = *most;
      sheet::Row r{}; r.layer = uint32_t(number), r.n = uint32_t(n), r.scale = float(d.scale), r.offset = float(d.offset); r.type = number == 1 ? sheet::F32 : d.type == "u8" ? sheet::U8 : d.type == "i8" ? sheet::I8 : d.type == "u16" ? sheet::U16 : sheet::I16;
      if (kind) r.type = sheet::U8, r.scale = 1, r.offset = 0;
      if (d.type == "f32" && number != 1) r.offset = (low + high) / 2, r.scale = std::max(1e-6f, (high - low) / 65000);  // whole steps over the range that is there
      if (number == 1) {
#pragma omp parallel for
        for (int y = 0; y < n; y++) solve(&v[size_t(y) * n], n, 1);
#pragma omp parallel for
        for (int x = 0; x < n; x++) solve(&v[x], n, n);
      }
      align(4096); r.at = at;
      for (int m = n; m >= 4 && r.levels < uint32_t(sheet::LEVELS); m /= 2) {
        r.start[r.levels++] = at - r.at; const double lo = r.type == sheet::U8 || r.type == sheet::U16 ? 0 : r.type == sheet::I8 ? -128 : -32768, hi = r.type == sheet::U8 ? 255 : r.type == sheet::I8 ? 127 : r.type == sheet::U16 ? 65535 : 32767;
        const auto whole = [&](float x) { return std::clamp(std::round((double(x) - r.offset) / r.scale), lo, hi); };
        if (r.type == sheet::F32) put(v.data(), v.size() * 4);
        else if (r.type <= sheet::I8) { std::vector<uint8_t> b(v.size()); for (size_t i = 0; i < v.size(); i++) b[i] = uint8_t(int(whole(v[i]))); put(b.data(), b.size()); }
        else { std::vector<uint16_t> b(v.size()); for (size_t i = 0; i < v.size(); i++) b[i] = uint16_t(int(whole(v[i]))); put(b.data(), b.size() * 2); }
        align(64); v = halved(v, m, how);
      }
      each[size_t(k)].push_back(r); printf("%s: %d x %d, %.4g to %.4g %s\n", name.c_str(), n, n, low, high, std::string(d.unit).c_str());
    }
  }
  std::vector<sheet::Row> rows;
  for (int k = 0; k < squares; k++) {
    const Square& s = list[size_t(k)]; std::vector<uint32_t> w(32); w[0] = uint32_t(s.n), w[1] = uint32_t(rows.size()), w[2] = uint32_t(each[size_t(k)].size()); rows.insert(rows.end(), each[size_t(k)].begin(), each[size_t(k)].end());
    const double g[10] = {s.cell, s.c[0], s.c[1], s.c[2], s.e[0], s.e[1], s.e[2], s.f[0], s.f[1], s.f[2]}; std::memcpy(&w[4], g, sizeof g); head.insert(head.end(), w.begin(), w.end());
  }
  align(4096); if (fclose(data)) throw std::runtime_error("cannot write"); head[3] = uint32_t(rows.size());
  const size_t front = head.size() * 4 + rows.size() * sizeof(sheet::Row), begin = (front + 4095) / 4096 * 4096; for (auto& r : rows) r.at += begin;
  std::vector<char> top(begin); std::memcpy(top.data(), head.data(), head.size() * 4), std::memcpy(top.data() + head.size() * 4, rows.data(), rows.size() * sizeof(sheet::Row));
  FILE *out = fopen(part.c_str(), "wb"), *in = fopen(body.c_str(), "rb"); if (!out || !in || fwrite(top.data(), 1, begin, out) != begin) throw std::runtime_error("cannot write");
  std::vector<char> block(1 << 24); for (size_t got; (got = fread(block.data(), 1, block.size(), in)) > 0;) if (fwrite(block.data(), 1, got, out) != got) throw std::runtime_error("cannot write");
  if (fclose(out) || fclose(in) || std::rename(part.c_str(), argv[1])) throw std::runtime_error("cannot write"); std::remove(body.c_str());
  return printf("%s: %d squares, %zu layers, %.0f MB\n", argv[1], squares, rows.size(), double(begin + at) / 1e6), 0;
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
