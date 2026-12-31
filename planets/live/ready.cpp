// Ready ground tiles (contracts/ready-tiles.md): what drawing needs of a square of land, worked out once by the game's own rules. Reads the land sheet PERI_LAND and the game's data files.
// ready <folder> <latitude> <longitude> <cells across> <cell in m> [finest level]     tiles that cover this square, and every coarser level that still lies all in the known land
// ready check <folder>
// Each cell is worked out at 4 x 4 points and then averaged: the mean of the result, not the result of means. A coarser cell is the mean of its four, or worked out in the same way where they do not exist.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include "core.h"
#include "terrain.hpp"
namespace peri { using namespace std; }
#include "simd.hpp"
#include "frame.hpp"
#include "squares.hpp"
#include "../state/tile.hpp"
using cw::V3; using cw::L; using peri::V; using peri::F;
constexpr double R = cw::live::RADIUS; constexpr int BLOCK = 16, EDGE = cw::BORDER;
enum Value { ground, lowest, highest, slope_e, slope_n, ee, nn, en, red, green, blue, rough, wetness, water, depth, snowy, snow, cover, trees, open_sky, sky_e, sky_n, inside, VALUES };
struct Level {  // all cells of one level that are needed, with the borders of the outer tiles
  int level = 0, face = 0; int64_t x0 = 0, y0 = 0; int w = 0, h = 0; std::vector<float> v[VALUES]; std::vector<uint8_t> plant, made;  // made: from the four finer cells
  size_t at(int x, int y) const { return size_t(y) * w + x; }
  double side() const { return double(256ll << level); }
  double cell() const { return R * 1.57079632679489661923 / side(); }
  V3 point(double x, double y) const { return cw::live::to_game(cw::direction(face, 2 * (x0 + x) / side() - 1, 2 * (y0 + y) / side() - 1)); }  // in cells from the corner; the game's axes, length 1
};
struct Sides { V3 up, e, n; };
static Sides sides(V3 up) { const V3 e = unit(cross(cw::live::AXIS, up)); return {up, e, cross(up, e)}; }
static double sum(F a) { return _mm512_reduce_add_ps(a.v); }
static F lanes(const float* p) { return F(_mm512_loadu_ps(p)); }

// One cell by the rules of the game: relief with streams, stones and drifts, then the look of its ground.
static void cell(const peri::geo::Frame& f, const V3& eye, Level& a, int x, int y) {
  namespace land = peri::landsheet; float p[3][16]; const size_t i = a.at(x, y);
  for (int k = 0; k < 16; k++) { const V3 q = (a.point(x + (k % 4 + .5) / 4, y + (k / 4 + .5) / 4) - eye) * R; p[0][k] = float(q.x), p[1][k] = float(q.y), p[2][k] = float(q.z); }
  const Sides s = sides(a.point(x + .5, y + .5)); const auto vec = [](V3 q) { return V(Vec{float(q.x), float(q.y), float(q.z)}); }; const V up = vec(s.up), east = vec(s.e), north = vec(s.n), at(lanes(p[0]), lanes(p[1]), lanes(p[2]));
  const F width(float(a.cell() / 4)); const auto g = peri::geo::planetSurface<true, 0>(f, at, F(float(a.cell())), width, F(1.f)); const float over = f.level - 7790.f;
  const V slope = g.bedGradient - up * dot(g.bedGradient, up), face = norm(up - slope); const auto look = peri::geo::landlook::at(f, at, g.raw + over, up, face, up, width, F(0.f), F(1.f), F(0.f), g.bank); const auto here = f.landSheet.at(at, width);
  // The colour of a point wider than the cells of the sheet is stored there. Its small shapes are not: they are asked for at a point that is narrow enough.
  const float narrow = float(peri::landsheet::active.list[here.part[0].square].cell / 2); const auto shape = a.cell() / 4 > narrow ? peri::geo::landlook::at(f, at, g.raw + over, up, face, up, F(narrow), F(0.f), F(1.f), F(0.f), g.bank).bare : look.bare;
  const F e = dot(slope, east) - dot(look.bare.tilt, east), n = dot(slope, north) - dot(look.bare.tilt, north); const auto wet = g.bed > g.raw + .01f; const F one = mask(F(1.f), wet);
  const auto put = [&](Value v, double x) { a.v[v][i] = float(x); }; const auto mean = [&](Value v, F x) { put(v, sum(x) / 16); };
  const double h = sum(g.raw) / 16, me = sum(e) / 16, mn = sum(n) / 16, fine = sum(g.slopeVariance) / 32; const F more = sqrtF(dot(slope, slope)) * (width * .8f) + .3f; const float low = _mm512_reduce_min_ps((g.raw - more).v), high = _mm512_reduce_max_ps(hi(g.raw + more, g.bed).v);  // more: what the slope and the shapes finer than a point do in between
  put(ground, h + over), put(lowest, h - low), put(highest, high - h), put(slope_e, me), put(slope_n, mn), put(ee, sum(e * e) / 16 - me * me + fine), put(nn, sum(n * n) / 16 - mn * mn + fine), put(en, sum(e * n) / 16 - me * mn);
  mean(red, look.bare.colour.x), mean(green, look.bare.colour.y), mean(blue, look.bare.colour.z), mean(rough, shape.rough), mean(open_sky, shape.open), mean(inside, here.inside);
  mean(wetness, here(land::wetness)), mean(water, one), mean(depth, mask(g.bed - g.raw, wet)), mean(snowy, g.snow), mean(snow, here(land::snow)), mean(cover, here(land::cover)), mean(trees, here(land::tree_cover));  // the colour is that of ground and low plants; trees are a share of their own
  int kinds[16]; _mm512_storeu_si512(kinds, here.id(land::plant).kind); int best = 0, most = 0; for (int k : kinds) if (const int c = int(std::count(kinds, kinds + 16, k)); c > most) most = c, best = k; a.plant[i] = uint8_t(best);
}
static void fill(Level& a, const Level* finer) {
  const size_t all = size_t(a.w) * a.h; for (auto& v : a.v) v.resize(all); a.plant.resize(all), a.made.assign(all, 0);
#pragma omp parallel for schedule(dynamic)
  for (int by = 0; by < a.h; by += BLOCK) for (int bx = 0; bx < a.w; bx += BLOCK) {
    static thread_local auto f = std::make_unique<peri::geo::Frame>(); V3 eye{}; bool open = false;
    for (int y = by; y < std::min(by + BLOCK, a.h); y++) for (int x = bx; x < std::min(bx + BLOCK, a.w); x++) {
      const size_t i = a.at(x, y);
      if (finer) if (const int64_t u = 2 * (a.x0 + x) - finer->x0, v = 2 * (a.y0 + y) - finer->y0; u >= 0 && v >= 0 && u + 1 < finer->w && v + 1 < finer->h) {
        const size_t c[4] = {finer->at(int(u), int(v)), finer->at(int(u) + 1, int(v)), finer->at(int(u), int(v) + 1), finer->at(int(u) + 1, int(v) + 1)};
        for (int k = 0; k < VALUES; k++) { double s = 0; for (const size_t j : c) s += finer->v[k][j]; a.v[k][i] = float(s / 4); }
        double low = 0, high = 0, xx = 0, yy = 0, xy = 0; const double h = a.v[ground][i], e = a.v[slope_e][i], n = a.v[slope_n][i];
        for (const size_t j : c) { const double z = finer->v[ground][j] - h, de = finer->v[slope_e][j] - e, dn = finer->v[slope_n][j] - n; low = std::max(low, finer->v[lowest][j] - z), high = std::max(high, finer->v[highest][j] + z), xx += de * de / 4, yy += dn * dn / 4, xy += de * dn / 4; }
        a.v[lowest][i] = float(low), a.v[highest][i] = float(high), a.v[ee][i] += float(xx), a.v[nn][i] += float(yy), a.v[en][i] += float(xy);
        int most = 0; for (const size_t j : c) if (const int m = int(std::count_if(c, c + 4, [&](size_t o) { return finer->plant[o] == finer->plant[j]; })); m > most) most = m, a.plant[i] = finer->plant[j];
        a.made[i] = 1; continue;
      }
      if (!open) { eye = a.point(bx + BLOCK / 2, by + BLOCK / 2), open = true; f->init(0, eye.x * R * 1.00178e-6, eye.y * R * 1.00178e-6, eye.z * R * 1.00178e-6); }
      cell(*f, eye, a, x, y);
    }
  }
}
// How much of the sky a cell sees and where: the horizon in 16 directions, up to 60 km away. A step reads the level whose cells are a third of the way as wide.
static void sky(std::vector<Level>& all, size_t k) {
  Level& a = all[k];
#pragma omp parallel for schedule(dynamic)
  for (int by = 0; by < a.h; by += BLOCK) for (int bx = 0; bx < a.w; bx += BLOCK) {
    const double x = bx + BLOCK / 2, y = by + BLOCK / 2; const Sides s = sides(a.point(x, y)); const V3 u = (a.point(x + 1, y) - a.point(x, y)) * R, v = (a.point(x, y + 1) - a.point(x, y)) * R;
    const double ue = dot(u, s.e), un = dot(u, s.n), ve = dot(v, s.e), vn = dot(v, s.n), q = 1 / (ue * vn - un * ve);
    for (int cy = by; cy < std::min(by + BLOCK, a.h); cy++) for (int cx = bx; cx < std::min(bx + BLOCK, a.w); cx++) {
      const size_t i = a.at(cx, cy); if (a.made[i]) continue;
      const double here = a.v[ground][i] + a.v[depth][i]; double seen = 0, e = 0, n = 0;
      for (int d = 0; d < 16; d++) {
        const double t = (d + .5) * .39269908169872414, ce = std::cos(t), cn = std::sin(t), gx = (ce * vn - cn * ve) * q, gy = (cn * ue - ce * un) * q; double top = 0;
        for (double way = 1.5 * a.cell(); way < 6e4; way *= 1.4) {
          size_t l = k; while (l + 1 < all.size() && all[l + 1].cell() * 3 < way) l++;
          bool found = false; for (; l < all.size() && !found; l++) {
            const Level& b = all[l]; const double r = a.side() / b.side(), px = (a.x0 + cx + .5 + gx * way) / r - b.x0 - .5, py = (a.y0 + cy + .5 + gy * way) / r - b.y0 - .5; const int ix = int(std::floor(px)), iy = int(std::floor(py)); if (ix < 0 || iy < 0 || ix + 1 >= b.w || iy + 1 >= b.h) continue;
            const double fx = px - ix, fy = py - iy; const float* z = &b.v[ground][b.at(ix, iy)]; top = std::max(top, ((z[0] * (1 - fx) + z[1] * fx) * (1 - fy) + (z[b.w] * (1 - fx) + z[b.w + 1] * fx) * fy - here) / way - way / (2 * R)); found = true;
          }
          if (!found) break;
        }
        const double h = std::atan(top), c = std::cos(h); seen += c * c / 16; const double flat = ((1.5707963267948966 - h) / 2 - std::sin(2 * h) / 4) / 16; e += ce * flat, n += cn * flat;
      }
      const double w = 1 / std::sqrt(e * e + n * n + seen * seen / 4); a.v[open_sky][i] *= float(seen), a.v[sky_e][i] = float(e * w), a.v[sky_n][i] = float(n * w);
    }
  }
  if (k) {
    const Level& b = all[k - 1];
#pragma omp parallel for
    for (int y = 0; y < a.h; y++) for (int x = 0; x < a.w; x++) if (const size_t i = a.at(x, y); a.made[i]) for (const Value v : {open_sky, sky_e, sky_n}) { const float* p = &b.v[v][b.at(int(2 * (a.x0 + x) - b.x0), int(2 * (a.y0 + y) - b.y0))]; a.v[v][i] = (p[0] + p[1] + p[b.w] + p[b.w + 1]) / 4; }
  }
}
static cw::Tile tile(const Level& a, int tx, int ty) {
  cw::Tile t; t.id = {cw::PELAGOS, uint8_t(a.face), uint8_t(a.level), uint32_t(tx), uint32_t(ty)}; const int ox = int(tx * 256ll - EDGE - a.x0), oy = int(ty * 256ll - EDGE - a.y0);
  const auto root = [](double v) { return std::sqrt(std::max(0., v)); }; const auto log = [](double v) { return std::ceil((std::log2(std::max(v, 1e-9)) + 6) / .08) * .08 - 6; };  // rounded away from the ground
  for (int y = 0; y < cw::SIDE; y++) for (int x = 0; x < cw::SIDE; x++) {
    const size_t i = a.at(ox + x, oy + y); const int c = y * cw::SIDE + x; const auto v = [&](Value k) { return double(a.v[k][i]); };
    t.set(L::ground, c, v(ground)), t.set(L::lowest, c, log(v(lowest))), t.set(L::highest, c, log(v(highest))), t.set(L::slope_e, c, v(slope_e)), t.set(L::slope_n, c, v(slope_n));
    t.set(L::spread_e, c, root(v(ee))), t.set(L::spread_n, c, root(v(nn))), t.set(L::spread_both, c, v(en) / std::max(1e-9, root(v(ee)) * root(v(nn)))), t.set(L::roughness, c, root(v(rough)));
    t.set(L::root_red, c, root(v(red))), t.set(L::root_green, c, root(v(green))), t.set(L::root_blue, c, root(v(blue))), t.set(L::wetness, c, v(wetness)), t.set(L::water_share, c, v(water)), t.set(L::water_depth, c, v(water) > 0 ? v(depth) / v(water) : 0);
    t.set(L::snow_share, c, v(snowy)), t.set(L::snow, c, v(snow)), t.set(L::cover, c, v(cover)), t.set(L::tree_cover, c, v(trees)), t.set(L::plant, c, a.plant[i]), t.set(L::sky, c, v(open_sky)), t.set(L::sky_e, c, v(sky_e)), t.set(L::sky_n, c, v(sky_n));
  }
  return t;
}
// Reads tiles back: do neighbours agree in their borders, is a coarser cell the mean of its four, and does the game's ground stay between lowest and highest?
static int check(const std::string& folder) {
  std::map<std::array<uint32_t, 3>, cw::Tile> all; for (const auto& f : std::filesystem::directory_iterator(folder)) { auto t = cw::Tile::read(f.path()); const std::array<uint32_t, 3> k{t.id.level, t.id.x, t.id.y}; all.emplace(k, std::move(t)); }
  std::vector<const decltype(all)::value_type*> list; for (const auto& a : all) list.push_back(&a);
  size_t borders = 0, differ = 0, four = 0, points = 0, under = 0, over = 0; double off = 0, colour = 0, most = 0, deepest = 0;
#pragma omp parallel for schedule(dynamic) reduction(+ : borders, differ, four, points, under, over) reduction(max : off, colour, most, deepest)
  for (size_t i = 0; i < list.size(); i++) {
    const auto& [k, t] = *list[i];
    if (const auto o = all.find({k[0], k[1] + 1, k[2]}); o != all.end()) for (const L l : t.layers()) for (int y = -EDGE; y < 256 + EDGE; y++) for (int x = 0; x < 2 * EDGE; x++) borders++, differ += t.get(l, t.at(256 - EDGE + x, y)) != o->second.get(l, t.at(x - EDGE, y));
    if (const auto o = all.find({k[0], k[1], k[2] + 1}); o != all.end()) for (const L l : t.layers()) for (int y = 0; y < 2 * EDGE; y++) for (int x = -EDGE; x < 256 + EDGE; x++) borders++, differ += t.get(l, t.at(x, 256 - EDGE + y)) != o->second.get(l, t.at(x, y - EDGE));
    if (const auto o = all.find({k[0] - 1, k[1] / 2, k[2] / 2}); o != all.end()) for (int y = 0; y < 256; y += 2) for (int x = 0; x < 256; x += 2) {
      const int c = t.at(int(k[1] % 2) * 128 + x / 2, int(k[2] % 2) * 128 + y / 2); double h = 0, r = 0; for (int j = 0; j < 4; j++) h += t.get(L::ground, t.at(x + j % 2, y + j / 2)) / 4, r += std::pow(t.get(L::root_green, t.at(x + j % 2, y + j / 2)), 2) / 4;
      four++, off = std::max(off, std::fabs(h - o->second.get(L::ground, c))), colour = std::max(colour, std::fabs(r - std::pow(o->second.get(L::root_green, c), 2)));
    }
    const double side = double(256ll << k[0]); static thread_local auto f = std::make_unique<peri::geo::Frame>();
    for (int j = 0; j < 2000; j++) {
      const double x = 256 * std::fmod(j * .7548776662466927, 1.), y = 256 * std::fmod(j * .5698402909980532, 1.); const V3 p = cw::live::to_game(cw::direction(t.id.face, 2 * (k[1] * 256. + x) / side - 1, 2 * (k[2] * 256. + y) / side - 1));
      f->init(0, p.x * R * 1.00178e-6, p.y * R * 1.00178e-6, p.z * R * 1.00178e-6); const double h = f->level - 7790.; const int c = t.at(int(x), int(y)); const double low = t.get(L::ground, c) - std::exp2(t.get(L::lowest, c)), high = t.get(L::ground, c) + std::exp2(t.get(L::highest, c)); 
      points++, under += h < low, over += h > high, deepest = std::max(deepest, low - h), most = std::max(most, h - high);
    }
  }
  printf("%zu tiles. %zu values in borders, %zu differ. %zu cells against the mean of their four: height off by %.4f m, green by %.4f at most. The game's ground at %zu points: %zu over the highest, by %.2f m at most, %zu under the lowest, by %.2f m at most\n", all.size(), borders, differ, four, off, colour, points, over, most, under, deepest);
  return differ > 0 || off > .01 || over * 100000 > points;  // under: brooks narrower than a point, cut into the ground
}
int main(int argc, char** argv) try {
  if (argc == 3 && !std::strcmp(argv[1], "check")) return check(argv[2]);
  if (argc < 6) return fprintf(stderr, "usage: ready <folder> <latitude> <longitude> <cells> <cell in m> [finest level]\n"), 2;
  if (!peri::landsheet::on()) return fprintf(stderr, "PERI_LAND is not set\n"), 1;
  const std::string out = argv[1]; std::filesystem::create_directories(out); const auto s = cw::live::square(atof(argv[2]), atof(argv[3]), atoi(argv[4]), atof(argv[5])); int level = argc > 6 ? atoi(argv[6]) : 12;
  int face = -1; double low[2] = {2, 2}, high[2] = {-2, -2};
  for (int k = 0; k <= 64; k++) for (int side = 0; side < 4; side++) {
    const double t = k * s.n / 64., x = side < 2 ? t : side == 2 ? 0 : s.n, y = side >= 2 ? t : side == 0 ? 0 : s.n; double p[3]; s.point(x - .5, y - .5, p); const auto q = cw::locate(cw::live::from_game({p[0], p[1], p[2]}));
    if (face >= 0 && q.face != face) throw std::runtime_error("the square crosses an edge of the cube"); face = q.face; low[0] = std::min(low[0], q.a), high[0] = std::max(high[0], q.a), low[1] = std::min(low[1], q.b), high[1] = std::max(high[1], q.b);
  }
  const auto wanted = [&](const Level& a, int tx, int ty) {  // touches the square, which may lie askew in the grid, and lies all in the known land
    bool touches = a.cell() * 256 > s.n * s.cell;
    for (int k = 0; k < 17 * 17; k++) {
      const V3 p = a.point(tx * 256. + k % 17 * 17 - EDGE - a.x0, ty * 256. + k / 17 * 17 - EDGE - a.y0) * R; const double u = p.x * s.e[0] + p.y * s.e[1] + p.z * s.e[2], v = p.x * s.f[0] + p.y * s.f[1] + p.z * s.f[2];
      double in; peri::landsheet::height(p.x, p.y, p.z, in); if (in < .9999) return false; touches |= std::max(std::fabs(u), std::fabs(v)) < .5 * s.n * s.cell;
    }
    return touches;
  };
  std::vector<Level> all; const auto tileAt = [&](double a) { return int((a + 1) / 2 * (1 << level)); }; int x0 = tileAt(low[0]), x1 = tileAt(high[0]), y0 = tileAt(low[1]), y1 = tileAt(high[1]);
  for (; level >= 0; level--, x0 /= 2, x1 /= 2, y0 /= 2, y1 /= 2) {
    Level a; a.level = level, a.face = face, a.x0 = x0 * 256ll - EDGE, a.y0 = y0 * 256ll - EDGE, a.w = (x1 - x0 + 1) * 256 + 2 * EDGE, a.h = (y1 - y0 + 1) * 256 + 2 * EDGE;
    bool any = false; for (int y = y0; y <= y1 && !any; y++) for (int x = x0; x <= x1 && !any; x++) any = wanted(a, x, y);
    if (!any) break; fill(a, all.empty() ? nullptr : &all.back()); all.push_back(std::move(a));
    fprintf(stderr, "level %d: %d x %d tiles, cells of %.1f m\n", level, x1 - x0 + 1, y1 - y0 + 1, all.back().cell());
  }
  for (size_t k = 0; k < all.size(); k++) sky(all, k);
  size_t count = 0; double bytes = 0;
  for (const Level& a : all) {
    const int nx = (a.w - 2 * EDGE) / 256, ny = (a.h - 2 * EDGE) / 256, fx = int((a.x0 + EDGE) / 256), fy = int((a.y0 + EDGE) / 256);
#pragma omp parallel for collapse(2) reduction(+ : bytes, count)
    for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) if (wanted(a, fx + x, fy + y)) { const std::string path = out + "/pelagos-" + std::to_string(a.face) + "-" + std::to_string(a.level) + "-" + std::to_string(fx + x) + "-" + std::to_string(fy + y) + ".tile"; tile(a, fx + x, fy + y).write(path); bytes += double(std::filesystem::file_size(path)), count++; }
  }
  printf("%zu tiles, %.0f MB\n", count, bytes / 1e6); return 0;
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
