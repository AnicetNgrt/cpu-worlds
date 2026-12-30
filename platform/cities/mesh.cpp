// Turns the raw file of dump.cpp into .glb objects and a placement list as contracts/scene.md asks.
// The old cities are made of ten kinds of exact solids, so nearly everything becomes an exact mesh: flat faces stay flat, edges stay sharp,
// and round things get as many sides as the error limit needs. Shells, groins and flares are cut with the Manifold library.
// Usage: mesh RAW FOLDER NAME [error = 0.01]     error: share of a radius a flat side may be off, between 1 and 4 mm
#include <manifold/manifold.h>
#include "../../contracts/pattern.hpp"
#include "../../contracts/room.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
using std::vector;
struct V { double x = 0, y = 0, z = 0; };
static V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static V operator*(V a, double k) { return {a.x * k, a.y * k, a.z * k}; }
static double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static double len(V a) { return std::sqrt(dot(a, a)); }
static V unit(V a) { double l = len(a); return l > 0 ? a * (1 / l) : V{0, 1, 0}; }
struct M { V u{1, 0, 0}, v{0, 1, 0}, w{0, 0, 1}, t; };
static V dir(const M& m, V p) { return m.u * p.x + m.v * p.y + m.w * p.z; }
static V at(const M& m, V p) { return dir(m, p) + m.t; }

static double det(const M& m) { return dot(cross(m.u, m.v), m.w); }

enum Kind { Box, Cylinder, Oval, Loft, Curve, Arch, Groin, Shell, Flare, Tube, Kinds };
static const char* const KIND[Kinds] = {"box", "cylinder", "oval", "loft", "curve", "arch", "groin", "shell", "flare", "tube"};
static const char* const STUFF[] = {"lime", "sand", "dark metal", "rust", "white plaster", "leaf", "coated metal", "hull", "window", "rock", "bark", "paving", "skin", "copper", "ashlar", "ceramic", "timber", "cloth", "bronze", "plaster", "lamp", "shop window", "work window",
  "granite", "ochre plaster", "rose plaster", "pale plaster", "sage plaster", "brick", "concrete", "earth", "clay", "bone", "tuff", "plate", "stone slab", "skin", "skin", "wool", "indigo", "saffron", "olive", "hair", "cast stone", "sinter", "sheet", "sheet", "sheet", "sheet", "sheet",
  "quarry stone", "wall", "wall", "roof tile", "roof slate", "lava stone", "ash brick", "slag", "young lava", "cast basalt", "pale sinter", "envelope"};
// Patterns of the old materials, with the old numbers: stones, joints, and layers of grain {length, height, octaves, colour, relief}. See contracts/pattern.hpp.
// joint: the joint's own colour, mixed with that of the wall by `own`: 1 takes nothing from the wall. upright: rows stand on end, like boards. washed: a coat of paint hides most of the differences.
struct Rows { vector<int> stuff; cw::pattern::Pattern p; float own = 1; bool upright = false, washed = false; };
static cw::pattern::Pattern stones(float w, float h, float uneven, float shift, float joint, float depth, float round, std::array<float, 3> colour, float vary, float warm, vector<cw::pattern::Layer> layer) {
  cw::pattern::Pattern p; p.size[0] = w; p.size[1] = h; p.uneven = uneven; p.shift = shift; p.joint = joint; p.depth = depth; p.round = round; std::copy(colour.begin(), colour.end(), p.joint_colour); p.vary = vary; p.warm = warm; for (auto& l : layer) p.layer[p.layers++] = l; return p; }
template <class F> static cw::pattern::Pattern with(cw::pattern::Pattern p, F f) { f(p); return p; }
static const vector<Rows>& patterns() {
  static const vector<Rows> all = [] { vector<Rows> r; auto also = [](cw::pattern::Pattern p, float odd, float bright, float tilt, float wobble) { p.odd[0] = odd; p.odd[1] = bright; p.tilt = tilt; p.wobble = wobble; return p; };
    r.push_back({{28, 56}, also(stones(.25f, .077f, .035f, .5f, .011f, .0065f, .004f, {.285f, .262f, .225f}, .34f, .10f, {{{.05f, .05f}, 4, .5f, 0}, {{1.4f, 1.4f}, 3, .3f, 0}, {{.012f, .012f}, 2, 0, .0007f}}), .10f, .5f, .016f, .002f), .8f, false, true});
    r.push_back({{14}, also(stones(.95f, .42f, .14f, .5f, .008f, .006f, .006f, {.30f, .28f, .24f}, .34f, .11f, {{{.22f, .22f}, 5, .5f, 0}, {{.4f, .4f}, 3, 0, .0025f}, {{.55f, .34f}, 1, .14f, 0}, {{.42f, 9}, 1, .16f, 0}, {{.012f, .012f}, 2, 0, .0016f}}), 0, 1, .004f, .0015f), .6f});
    r.push_back({{23, 50, 55}, also(stones(.62f, .31f, .42f, .5f, .018f, .016f, .022f, {.30f, .28f, .24f}, .36f, .11f, {{{.24f, .24f}, 4, .5f, .030f}, {{.05f, .05f}, 1, .45f, 0}, {{.005f, .005f}, 1, .5f, .0012f}, {{.42f, 9}, 1, .16f, 0}}), 0, 1, .03f, .009f), .6f});
    r.push_back({{51, 52, 0, 1, 9, 29}, stones(3.1f, .16f, .12f, .37f, .003f, .0016f, .003f, {.24f, .23f, .21f}, .09f, 0, {{{1.3f, 1.3f}, 6, .30f, .003f}, {{.55f, .0045f}, 1, .16f, .0011f}, {{1.4f, .021f}, 1, .13f, .0009f}, {{.42f, 9}, 1, .16f, 0}}), .4f});
    r.push_back({{35, 11}, also(stones(.86f, .62f, .55f, .5f, .007f, .003f, .005f, {.19f, .155f, .10f}, .42f, .13f, {{{1.3f, .9f}, 2, .22f, 0}, {{.045f, .045f}, 1, .10f, .0004f}, {{.011f, .011f}, 2, .30f, .0004f}}), 0, 1, .0036f, .001f)});
    r.push_back({{10, 16}, also(stones(2.7f, .142f, .16f, .41f, .0036f, .010f, .002f, {.05f, .035f, .025f}, .30f, .06f, {{{.55f, .0045f}, 1, 1.1f, .0016f}, {{1.4f, .021f}, 1, .9f, .0013f}, {{.5f, .5f}, 3, .25f, 0}}), 0, 1, .02f, 0), .8f, true});
    r.push_back({{15}, also(stones(.24f, .12f, 0, .5f, .004f, .0022f, .0022f, {.30f, .285f, .25f}, .34f, .20f, {{{.05f, .05f}, 3, .35f, .0004f}}), 0, 1, .012f, 0)});
    r.push_back({{53}, also(stones(.22f, .33f, 0, .5f, .012f, .012f, .010f, {.09f, .06f, .045f}, .30f, .16f, {{{.11f, .11f}, 3, .3f, .001f}, {{2.6f, 3.7f}, 2, .3f, 0}}), 0, 1, .05f, 0), .8f});
    r.push_back({{54}, also(stones(.42f, .27f, .10f, .5f, .010f, .010f, .005f, {.07f, .07f, .07f}, .42f, .16f, {{{.11f, .11f}, 3, .3f, .001f}, {{2.6f, 3.7f}, 2, .3f, 0}}), 0, 1, .05f, 0), .8f});
    r.push_back({{34}, also(stones(1.9f, .96f, 0, .5f, .005f, .0045f, .0035f, {.12f, .115f, .10f}, .13f, .05f, {{{.7f, 1.7f}, 4, .22f, 0}, {{.95f, .5f}, 1, 0, .008f}, {{.06f, .05f}, 3, .2f, .0004f}}), .055f, .7f, .006f, 0), .7f});
    r.push_back({{2, 6, 7}, stones(1.5f, .9f, 0, 0, .007f, .004f, .004f, {.05f, .05f, .05f}, .12f, 0, {{{.7f, .7f}, 4, .12f, 0}, {{.9f, .6f}, 1, 0, .003f}}), .6f});
    r.push_back({{43, 44, 59}, also(stones(2.4f, 1.2f, .05f, .5f, .008f, .006f, .008f, {.2f, .18f, .16f}, .16f, .04f, {{{13, 9}, 6, .42f, 0}, {{.5f, .5f}, 4, 0, .010f}, {{.9f, 38}, 1, .3f, 0}, {{.22f, 17}, 1, .2f, 0}}), 0, 1, .005f, 0), .6f});
    const auto plaster = [](float cloud) { return stones(0, 0, 0, 0, 0, 0, .002f, {}, 0, 0, {{{1.9f, 1.9f}, 6, cloud, 0}, {{.09f, 1.3f}, 1, .05f, 0}, {{.7f, .7f}, 3, 0, .004f}, {{.4f, .016f}, 1, 0, .0005f}, {{.42f, 9}, 1, .14f, 0}, {{.008f, .008f}, 2, .18f, .0009f}}); };
    r.push_back({{4, 19, 24, 25, 26, 27}, plaster(.20f)});
    r.push_back({{30, 31, 32, 33}, also(stones(2.05f, .115f, .16f, .5f, 0, .0035f, .012f, {}, .15f, .16f, {{{2.7f, 2.7f}, 6, .26f, 0}, {{1.1f, 1.1f}, 3, 0, .010f}, {{.02f, .02f}, 3, .24f, .0022f}, {{.42f, 9}, 1, .16f, 0}}), 0, 1, .02f, 0)});
    r.push_back({{3, 13, 18}, stones(0, 0, 0, 0, 0, 0, .002f, {}, 0, 0, {{{.8f, .8f}, 6, .4f, .0008f}, {{.05f, 2.2f}, 1, .15f, 0}})});
    r.push_back({{17, 38, 39, 40, 41}, stones(0, 0, 0, 0, 0, 0, .002f, {}, 0, 0, {{{.12f, .12f}, 4, .3f, 0}, {{1.1f, 1.8f}, 3, .4f, 0}})});
    r.push_back({{45, 46, 47, 48, 49}, with(stones(.836f, 2.35f, 0, 0, .004f, .001f, .002f, {.12f, .11f, .10f}, .16f, .04f, {{{.7f, 1.9f}, 5, .24f, 0}, {{.6f, .6f}, 2, 0, .003f}}), [](auto& p) { p.wave[0] = .076f; p.wave[1] = .018f; }), .6f});
    return r; }();
  return all; }
static const Rows* rows_of(int stuff) { for (const Rows& r : patterns()) if (std::find(r.stuff.begin(), r.stuff.end(), stuff) != r.stuff.end()) return &r; return nullptr; }

struct Look { float colour[3], rough, metal, evening[3], late[3]; int32_t seen; };
struct Solid { int32_t kind, mat, stuff; V c, u, v, w, h; double k[8]; Look look; };
struct Child { int32_t to; M m; size_t tone = 0; };
struct Shape { int32_t part; uint32_t stuffs; double count; vector<Solid> solid; vector<Child> child; double scale = 0; };
struct Lamp { float at[3], power[3], size, aim[3], edge, full; };
struct Tone { float colour[3]; };                                                                     // of one stuff in one copy of a shape
struct Bar { float x0, x1, y0, y1; };
struct Pane { V mid, right, up, out, frame_mid; double half[2], thick; int32_t room, frame, frame_mat; float at[2], scale[2], curtain[2], cloth[3], through; uint8_t change[6][4]; int32_t changes; Look look; };      // one sheet of glass, as in dump.cpp
struct Room { double w, h, d; struct Light { V at; double r, flux; V tint; int32_t group; }; vector<Light> light; vector<Solid> solid; };

// ---- one solid as a closed mesh in its own unit box. Corners: position in the unit box, normal in the unit box (a gradient: it still has to be scaled)
struct Tri { V p[3], n[3]; };
using Mesh = vector<Tri>;
static double share = .01;
static int sides(double r) { double e = std::clamp(share * r, .001, .004); return r <= e ? 6 : std::clamp(int(std::ceil(M_PI / std::acos(1 - e / r))), 6, 256); }
static void quad(Mesh& m, V a, V b, V c, V d, V na, V nb, V nc, V nd) { m.push_back({{a, b, c}, {na, nb, nc}}); m.push_back({{a, c, d}, {na, nc, nd}}); }

// Convex body from planes n.p <= d
static Mesh convex(const vector<std::pair<V, double>>& plane) {
  vector<V> corner; auto known = [&](V p) { for (size_t i = 0; i < corner.size(); i++) if (len(corner[i] - p) < 1e-7) return int(i); corner.push_back(p); return int(corner.size()) - 1; };
  const size_t n = plane.size(); vector<vector<int>> on(n);
  for (size_t a = 0; a < n; a++) for (size_t b = a + 1; b < n; b++) for (size_t c = b + 1; c < n; c++) {
    V A = plane[a].first, B = plane[b].first, C = plane[c].first; double d = dot(A, cross(B, C)); if (std::fabs(d) < 1e-12) continue;
    V p = (cross(B, C) * plane[a].second + cross(C, A) * plane[b].second + cross(A, B) * plane[c].second) * (1 / d);
    bool in = true; for (auto& q : plane) if (dot(q.first, p) > q.second + 1e-7 * std::max(1., len(q.first))) { in = false; break; }
    if (in) { int i = known(p); for (size_t j : {a, b, c}) if (std::find(on[j].begin(), on[j].end(), i) == on[j].end()) on[j].push_back(i); }
  }
  Mesh m; vector<vector<int>> done;
  for (size_t a = 0; a < n; a++) {
    vector<int> ring; for (size_t i = 0; i < corner.size(); i++) if (std::fabs(dot(plane[a].first, corner[i]) - plane[a].second) < 2e-7 * std::max(1., len(plane[a].first))) ring.push_back(int(i));
    if (ring.size() < 3) continue; vector<int> same = ring; std::sort(same.begin(), same.end()); if (std::find(done.begin(), done.end(), same) != done.end()) continue; done.push_back(same);
    V mid, N = unit(plane[a].first); for (int i : ring) mid = mid + corner[i] * (1. / ring.size()); V x = unit(corner[ring[0]] - mid), y = cross(N, x);
    std::sort(ring.begin(), ring.end(), [&](int i, int j) { V p = corner[i] - mid, q = corner[j] - mid; return std::atan2(dot(p, y), dot(p, x)) < std::atan2(dot(q, y), dot(q, x)); });
    for (size_t i = 1; i + 1 < ring.size(); i++) m.push_back({{corner[ring[0]], corner[ring[i]], corner[ring[i + 1]]}, {N, N, N}});
  }
  return m;
}
static Mesh box() { return convex({{{1, 0, 0}, 1}, {{-1, 0, 0}, 1}, {{0, 1, 0}, 1}, {{0, -1, 0}, 1}, {{0, 0, 1}, 1}, {{0, 0, -1}, 1}}); }
static Mesh loft(const double* k) {
  vector<std::pair<V, double>> p = {{{0, 1, 0}, 1}, {{0, -1, 0}, 1}};
  for (int i : {-1, 1}) { p.push_back({{double(i), -k[2] - k[4] * i, 0}, k[0]}); p.push_back({{0, -k[3] - k[5] * i, double(i)}, k[1]});
    if (k[6] > 0 || k[7] != 0) for (int j : {-1, 1}) p.push_back({{double(i), -k[2] - k[3] + k[7] - k[4] * i - k[5] * j, double(j)}, k[0] + k[1] - k[6]}); }
  return convex(p);
}
// A body of rings around the y axis. Every ring: middle, two half axes. A ring without size is a pole. smooth: normals follow `grad`
static Mesh rings(const vector<std::array<V, 3>>& r, int n, const std::function<V(V)>& grad) {
  Mesh m; auto pole = [](const std::array<V, 3>& q) { return len(q[1]) + len(q[2]) < 1e-9; };
  auto p = [&](size_t i, int j) { if (pole(r[i])) return r[i][0]; double a = 2 * M_PI * (j % n) / n; return r[i][0] + r[i][1] * std::cos(a) + r[i][2] * std::sin(a); };
  for (size_t i = 0; i + 1 < r.size(); i++) for (int j = 0; j < n; j++) {
    V a = p(i, j), b = p(i, j + 1), c = p(i + 1, j + 1), d = p(i + 1, j);
    if (pole(r[i])) m.push_back({{a, d, c}, {grad((d + c) * .5), grad(d), grad(c)}}); else if (pole(r[i + 1])) m.push_back({{a, c, b}, {grad(a), grad((a + b) * .5), grad(b)}});
    else { m.push_back({{a, d, c}, {grad(a), grad(d), grad(c)}}); m.push_back({{a, c, b}, {grad(a), grad(c), grad(b)}}); }
  }
  for (size_t e : {size_t(0), r.size() - 1}) if (!pole(r[e])) for (int j = 1; j + 1 < n; j++) { V N{0, e ? 1. : -1., 0}; if (e) m.push_back({{p(e, 0), p(e, j + 1), p(e, j)}, {N, N, N}}); else m.push_back({{p(e, 0), p(e, j), p(e, j + 1)}, {N, N, N}}); }
  return m;
}
static Mesh cylinder(V h) { return rings({{V{0, -1, 0}, V{1, 0, 0}, V{0, 0, 1}}, {V{0, 1, 0}, V{1, 0, 0}, V{0, 0, 1}}}, sides(std::max(h.x, h.z)), [](V p) { return V{p.x, 0, p.z}; }); }
static Mesh oval(V h) {
  int n = (sides(std::max({h.x, h.y, h.z})) + 3) / 4 * 4; vector<std::array<V, 3>> r;
  for (int i = 0; i <= n / 2; i++) { double a = M_PI * i / (n / 2) - M_PI / 2, c = i == 0 || i == n / 2 ? 0 : std::cos(a); r.push_back({V{0, i == 0 ? -1. : i == n / 2 ? 1. : std::sin(a), 0}, V{c, 0, 0}, V{0, 0, c}}); }
  return rings(r, n, [](V p) { return p; });
}
// Round body with R(y)^2 = k6 + y (k2 - k3 y), leaning by k4, k5
static V curve_grad(const double* k, V p) { double x = (p.x - p.y * k[4]) * k[0], z = (p.z - p.y * k[5]) * k[1]; return {x * k[0], k[3] * p.y - .5 * k[2] - (k[4] * x * k[0] + k[5] * z * k[1]), z * k[1]}; }
static Mesh curve(const double* k, V h) {
  auto square = [&](double y) { return k[6] + y * (k[2] - k[3] * y); }; double from = -1, to = 1; const double big = std::max(h.x / std::fabs(k[0]), h.z / std::fabs(k[1]));
  auto root = [&](double in, double out) { for (int i = 0; i < 100; i++) { double m = (in + out) / 2; (square(m) > 0 ? in : out) = m; } return in; };
  double in = k[3] > 0 ? std::clamp(k[2] / (2 * k[3]), -1., 1.) : square(1) > square(-1) ? 1 : -1; if (!(square(in) > 0)) return {};
  bool low = square(-1) <= 1e-12, high = square(1) <= 1e-12; if (low) from = root(in, -1); if (high) to = root(in, 1);
  // Steps along the profile, even in angle, halved until each flat piece is within the limit.
  auto radius = [&](double y) { return std::sqrt(std::max(0., square(y))); }; vector<double> y{from};
  std::function<void(double, double, int)> split = [&](double a, double b, int depth) {
    double ra = (a == from && low) ? 0 : radius(a), rb = (b == to && high) ? 0 : radius(b), worst = 0; for (double t : {.25, .5, .75}) { double yy = a + (b - a) * t, line = ra + (rb - ra) * t; double slope = std::hypot((rb - ra) * big, (b - a) * h.y); worst = std::max(worst, std::fabs(radius(yy) - line) * big * (b - a) * h.y / std::max(1e-12, slope)); }
    double e = std::clamp(share * big * radius(in), .001, .004); if (worst > e && depth < 9) { double m = (a + b) / 2; if (ra == 0) m = a + (b - a) * .25; else if (rb == 0) m = b - (b - a) * .25; split(a, m, depth + 1); split(m, b, depth + 1); } else y.push_back(b);
  };
  if (in > from + 1e-9 && in < to - 1e-9) { split(from, in, 0); split(in, to, 0); } else split(from, to, 0);
  double most = 0; for (double q : y) most = std::max(most, radius(q)); vector<std::array<V, 3>> r;
  for (size_t i = 0; i < y.size(); i++) { double R = (i == 0 && low) || (i + 1 == y.size() && high) ? 0 : radius(y[i]); r.push_back({V{k[4] * y[i], y[i], k[5] * y[i]}, V{R / k[0], 0, 0}, V{0, 0, R / k[1]}}); }
  Mesh m = rings(r, sides(big * most), [&](V p) { return curve_grad(k, p); }); if (k[0] * k[1] < 0) for (auto& t : m) std::swap(t.p[1], t.p[2]), std::swap(t.n[1], t.n[2]); return m;
}
// Box, or a slice of an ellipse, less an opening. Both run along z, so the outline is cut into upright strips.
static Mesh arch(const double* k, V h) {
  struct Cut { double lo, hi, a, b; bool open; }; const bool outer = k[6] > 0, rise = !outer && k[5] > 0, point = !outer && !rise && k[4] > 0;
  auto root = [](double v) { return std::sqrt(std::max(0., v)); };
  auto cut = [&](double x) { Cut c{-1, 1, 0, 0, false};
    if (outer) { double s = k[7] * root(1 - (x - k[4]) * (x - k[4]) / (k[6] * k[6])); c.lo = std::max(-1., k[5] - s); c.hi = std::max(c.lo, std::min(1., k[5] + s)); }
    double g = (x - k[0]) / k[2];
    if (rise) { c.a = -1; c.b = k[1] + k[3] * (1 - g * g); } else { double d = point ? std::max(std::fabs(x - k[0] - k[4]), std::fabs(x - k[0] + k[4])) / k[2] : std::fabs(g), s = k[3] * root(1 - d * d); c.a = k[1] - s; c.b = d < 1 ? k[1] + s : c.a; }
    c.a = std::clamp(c.a, c.lo, c.hi); c.b = std::clamp(c.b, c.a, c.hi); c.open = c.b > c.a + 1e-5; if (!c.open) c.b = c.a; return c; };
  // Where strips must end: steps along both curves, their ends, and where they meet the box or each other.
  double left = -1, right = 1; if (outer) left = std::max(-1., k[4] - k[6]), right = std::min(1., k[4] + k[6]); vector<double> x{left, right};
  int n = sides(std::max(k[2] * h.x, k[3] * h.y)); const double half = point ? k[2] - k[4] : rise ? k[2] * std::sqrt(std::max(0., 1 + (k[1] + 1) / k[3])) : k[2];
  if (half > 0) for (int i = 0; i <= n; i++) { if (rise) x.push_back(k[0] + half * (2. * i / n - 1)); else for (double c : point ? vector<double>{k[0] - k[4], k[0] + k[4]} : vector<double>{k[0]}) { double q = c + k[2] * std::cos(M_PI * i / n); if (std::fabs(q - k[0]) <= half + 1e-12) x.push_back(q); } }
  x.push_back(k[0]); if (outer) { int o = sides(std::max(k[6] * h.x, k[7] * h.y)); for (int i = 0; i <= o; i++) x.push_back(k[4] + k[6] * std::cos(M_PI * i / o)); }
  auto tidy = [&] { std::sort(x.begin(), x.end()); vector<double> y; for (double q : x) if (q >= left && q <= right && (y.empty() || q - y.back() > 1e-7)) y.push_back(q); if (right - y.back() > 0) y.back() = right; x = y; }; tidy();
  vector<double> more; for (size_t i = 0; i + 1 < x.size(); i++) for (int what = 0; what < 6; what++) {      // a clamp starts or ends inside the strip
    auto on = [&](double q) { Cut c = cut(q); switch (what) { case 0: return c.lo <= -1; case 1: return c.hi >= 1; case 2: return c.a <= c.lo; case 3: return c.b >= c.hi; case 4: return c.open; default: return c.hi > c.lo; } };
    double a = x[i], b = x[i + 1]; bool A = on(a + 1e-9), B = on(b - 1e-9); if (A == B) continue; for (int s = 0; s < 40; s++) { double m = (a + b) / 2; (on(m) == A ? a : b) = m; } more.push_back(a); }
  x.insert(x.end(), more.begin(), more.end()); tidy();
  Mesh m; const V X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
  auto slope = [&](double cx, double cy, double rx, double ry, V p) { return V{(p.x - cx) / (rx * rx), (p.y - cy) / (ry * ry), 0}; };
  auto inner = [&](V p) { if (rise) return V{(p.x - k[0]) * -2 / (k[2] * k[2]), -1 / k[3], 0}; double c = point ? (p.x < k[0] ? k[0] + k[4] : k[0] - k[4]) : k[0]; return slope(c, k[1], k[2], k[3], p) * -1; };
  auto skin = [&](V p, bool top, bool in) { if (in) return inner(p); if (outer && std::fabs(p.y) < 1 - 1e-7) return slope(k[4], k[5], k[6], k[7], p); return top ? Y : Y * -1; };
  enum { Out, In, None };      // which surface bounds a strip: the outer one, the opening, or none because the next strip goes on
  auto strip = [&](double x0, double x1, double a0, double b0, double a1, double b1, int low, int high) {
    if (b0 - a0 < 1e-9 && b1 - a1 < 1e-9) return; V p[4] = {{x0, a0, 0}, {x1, a1, 0}, {x1, b1, 0}, {x0, b0, 0}};
    auto side = [&](V a, V b, V na, V nb) { if (len(b - a) < 1e-9) return; quad(m, a - Z, a + Z, b + Z, b - Z, na, na, nb, nb); };
    for (double z : {-1., 1.}) for (int t : {0, 1}) { V a = p[0], b = p[t + 1], c = p[t + 2]; if (len(cross(b - a, c - a)) < 1e-12) continue; a.z = b.z = c.z = z; if (z < 0) std::swap(b, c); m.push_back({{a, b, c}, {Z * z, Z * z, Z * z}}); }
    if (low != None) side(p[1], p[0], skin(p[1], false, low == In), skin(p[0], false, low == In)); if (high != None) side(p[3], p[2], skin(p[3], true, high == In), skin(p[2], true, high == In));
  };
  auto wall = [&](double q, double a, double b, double s) { if (b - a < 1e-9) return; V l{q, a, 0}, t{q, b, 0}; if (s > 0) quad(m, l + Z, l - Z, t - Z, t + Z, X, X, X, X); else quad(m, l - Z, l + Z, t + Z, t - Z, X * -1, X * -1, X * -1, X * -1); };
  for (size_t i = 0; i + 1 < x.size(); i++) {
    Cut a = cut(x[i]), b = cut(x[i + 1]), mid = cut((x[i] + x[i + 1]) / 2);
    const bool floor = std::max(a.a - a.lo, b.a - b.lo) < 1e-9, roof = std::max(a.hi - a.b, b.hi - b.b) < 1e-9;      // one half may be missing: then the other carries the outer face
    strip(x[i], x[i + 1], a.lo, a.a, b.lo, b.a, Out, mid.open ? In : roof ? Out : None); strip(x[i], x[i + 1], a.b, a.hi, b.b, b.hi, mid.open ? In : floor ? Out : None, Out);
    for (int e : {0, 1}) { if (e ? i + 2 < x.size() : i > 0) continue; const Cut& c = e ? b : a; wall(x[i + e], c.lo, c.a, e ? 1 : -1); wall(x[i + e], c.b, c.hi, e ? 1 : -1); }
  }
  return m;
}
static Mesh tube(const double* k, V h) {   // metres from the middle, brought into the unit box
  const double R = k[6]; int n = sides(R); auto point = [&](double t) { double s = 1 - t; return V{s * s * k[0] + 2 * s * t * k[2] + t * t * k[4], s * s * k[1] + 2 * s * t * k[3] + t * t * k[5], 0}; };
  auto way = [&](double t) { return unit({(1 - t) * (k[2] - k[0]) + t * (k[4] - k[2]), (1 - t) * (k[3] - k[1]) + t * (k[5] - k[3]), 0}); };
  double bend = std::hypot(k[0] - 2 * k[2] + k[4], k[1] - 2 * k[3] + k[5]) / 4; int steps = std::clamp(int(std::ceil(std::sqrt(bend / std::clamp(share * R, .001, .004)))), 1, 64), cap = std::max(2, n / 4);
  vector<std::pair<V, std::pair<V, double>>> ring;   // middle, side direction, radius
  for (int i = 0; i <= cap; i++) { double a = M_PI / 2 * i / cap; V d = way(0); ring.push_back({point(0) - d * (R * std::cos(a)), {V{-d.y, d.x, 0}, i ? R * std::sin(a) : 0}}); }
  for (int i = 1; i < steps; i++) { V d = way(double(i) / steps); ring.push_back({point(double(i) / steps), {V{-d.y, d.x, 0}, R}}); }
  for (int i = 0; i <= cap; i++) { double a = M_PI / 2 * i / cap; V d = way(1); ring.push_back({point(1) + d * (R * std::sin(a)), {V{-d.y, d.x, 0}, i < cap ? R * std::cos(a) : 0}}); }
  vector<std::array<V, 3>> r; for (auto& q : ring) r.push_back({q.first, q.second.first * -q.second.second, V{0, 0, q.second.second}});
  auto grad = [&](V p) { double t = 0, best = 1e30; for (int i = 0; i <= 64; i++) if (double d = len(p - point(i / 64.)); d < best) best = d, t = i / 64.;
    for (double step = 1 / 64.; step > 1e-9; step *= .5) for (double q : {std::max(0., t - step), std::min(1., t + step)}) if (double d = len(p - point(q)); d < best) best = d, t = q; return p - point(t); };
  Mesh m = rings(r, n, grad);
  for (auto& t : m) for (int i = 0; i < 3; i++) t.p[i] = {t.p[i].x / h.x, t.p[i].y / h.y, t.p[i].z / h.z}, t.n[i] = {t.n[i].x * h.x, t.n[i].y * h.y, t.n[i].z * h.z};
  return m;
}
// Hollow kinds. Each corner's normal comes from the surface its triangle lies on.
struct Surface { std::function<double(V)> value; std::function<V(V)> grad; };   // value: 0 on it, about a distance
static Mesh cut(const Solid& s) {
  using manifold::Manifold; using manifold::vec3; const double* k = s.k; const V h = s.h; vector<Surface> on;
  auto ball = [&](V c, V r) { on.push_back({[=](V p) { V q{r.x > 0 ? (p.x - c.x) / r.x : 0, r.y > 0 ? (p.y - c.y) / r.y : 0, r.z > 0 ? (p.z - c.z) / r.z : 0}; return len(q) - 1; }, [=](V p) { return V{r.x > 0 ? (p.x - c.x) / (r.x * r.x) : 0, r.y > 0 ? (p.y - c.y) / (r.y * r.y) : 0, r.z > 0 ? (p.z - c.z) / (r.z * r.z) : 0}; }}); };
  auto solid = [&](const Mesh& m) { manifold::MeshGL g; g.numProp = 3; std::map<std::array<float, 3>, uint32_t> id; for (auto& t : m) { uint32_t i[3]; for (int c = 0; c < 3; c++) { std::array<float, 3> p{float(t.p[c].x), float(t.p[c].y), float(t.p[c].z)}; auto [q, fresh] = id.insert({p, uint32_t(id.size())}); if (fresh) for (float e : p) g.vertProperties.push_back(e); i[c] = q->second; } if (i[0] != i[1] && i[1] != i[2] && i[0] != i[2]) for (uint32_t q : i) g.triVerts.push_back(q); } return Manifold(g); };
  Manifold body = Manifold::Cube(vec3(2.), true);
  if (s.kind == Shell) {
    if (k[5] > 0) { auto past = [](double end) { return end < 1.0001 ? 1.01 : 1.; };      // a side of the box that only touches the ellipse must not cut slivers off it
      const double x = past(k[5]), z = past(k[7]), low = -past(k[6] - k[4]), high = past(k[6] + k[4]); body = Manifold::Cube(vec3(2 * x, high - low, 2 * z)).Translate(vec3(-x, low, -z)); ball({0, k[4], 0}, {k[5], k[6], k[7]}); body = body ^ solid(oval({h.x * k[5], h.y * k[6], h.z * k[7]})).Scale(vec3(k[5], k[6], k[7])).Translate(vec3(0, k[4], 0)); }
    ball({0, k[0], 0}, {k[1], k[2], k[3]}); body = body - solid(oval({h.x * k[1], h.y * k[2], h.z * k[3]})).Scale(vec3(k[1], k[2], k[3])).Translate(vec3(0, k[0], 0));
  } else if (s.kind == Groin) {
    auto barrel = [&](double r) { return solid(cylinder({r, 1, r})); };      // lies along y; turned below
    ball({k[0], k[1], 0}, {k[2], k[3], 0}); body = body - barrel(std::max(h.x * k[2], h.y * k[3])).Rotate(90).Scale(vec3(k[2], k[3], 1.5)).Translate(vec3(k[0], k[1], 0));
    ball({0, k[5], k[4]}, {0, k[7], k[6]}); body = body - barrel(std::max(h.z * k[6], h.y * k[7])).Rotate(0, 0, 90).Scale(vec3(1.5, k[7], k[6])).Translate(vec3(0, k[5], k[4]));
  } else {
    on.push_back({[=](V p) { double x = (p.x - p.y * k[4]) * k[0], z = (p.z - p.y * k[5]) * k[1]; return std::sqrt(x * x + z * z) - std::sqrt(std::max(0., k[6] + p.y * (k[2] - k[3] * p.y))); }, [=](V p) { return curve_grad(k, p); }}); body = body ^ solid(curve(k, h));
  }
  if (body.Status() != Manifold::Error::NoError) throw std::runtime_error("cutting a " + std::string(KIND[s.kind]) + " failed");
  manifold::MeshGL64 g = body.AsOriginal().Simplify(1e-4).GetMeshGL64(); Mesh m;
  for (size_t t = 0; t + 2 < g.triVerts.size(); t += 3) {
    Tri q; for (int c = 0; c < 3; c++) { size_t i = g.triVerts[t + c] * g.numProp; q.p[c] = {g.vertProperties[i], g.vertProperties[i + 1], g.vertProperties[i + 2]}; }
    V N = cross(q.p[1] - q.p[0], q.p[2] - q.p[0]); if (!(len(N) > 0)) continue; N = unit(N); int axis = -1; for (int a = 0; a < 3; a++) { double v[3]; for (int c = 0; c < 3; c++) v[c] = a == 0 ? q.p[c].x : a == 1 ? q.p[c].y : q.p[c].z; if (std::fabs(v[0] - v[1]) < 1e-6 && std::fabs(v[0] - v[2]) < 1e-6 && std::fabs(std::fabs(v[0]) - 1) < 1e-6) axis = a; }
    const Surface* best = nullptr; double least = 1e30; if (axis < 0) for (auto& o : on) { double v = 0; for (V p : q.p) v += std::fabs(o.value(p)); if (v < least) least = v, best = &o; }
    for (int c = 0; c < 3; c++) { V e = best ? unit(best->grad(q.p[c])) : N; if (best && dot(e, N) < 0) e = e * -1; q.n[c] = e; } m.push_back(q);
  }
  return m;
}
static Mesh mesh_of(const Solid& s, double scale) {
  const V h = s.h * scale; switch (s.kind) { case Box: return box(); case Cylinder: return cylinder(h); case Oval: return oval(h); case Loft: return loft(s.k); case Curve: return curve(s.k, h); case Arch: return arch(s.k, h);
    case Tube: { Solid q = s; for (int i = 0; i < 7; i++) q.k[i] *= scale; return tube(q.k, h); } case Shell: case Groin: case Flare: { Solid q = s; q.h = h; return cut(q); } } throw std::runtime_error("unknown kind of solid");
}
// How far the mesh is off the true surface, in metres: corners, middles of edges and middles of triangles, by the solid's own formula and its slope.
static double off(const Solid& s, const Mesh& m, double scale) {
  const double* k = s.k; const V h = s.h * scale; auto side = [&](double f, V g) { V r{g.x / h.x, g.y / h.y, g.z / h.z}; double l = len(r); return l > 0 ? std::fabs(f) / l : 0; };
  auto quadric = [&](V p, V c, V r) { V q{r.x > 0 ? (p.x - c.x) / r.x : 0, r.y > 0 ? (p.y - c.y) / r.y : 0, r.z > 0 ? (p.z - c.z) / r.z : 0}; return side((dot(q, q) - 1) / 2, {r.x > 0 ? q.x / r.x : 0, r.y > 0 ? q.y / r.y : 0, r.z > 0 ? q.z / r.z : 0}); };
  auto plane = [&](V p) { return std::min({std::fabs(std::fabs(p.x) - 1) * h.x, std::fabs(std::fabs(p.y) - 1) * h.y, std::fabs(std::fabs(p.z) - 1) * h.z}); };
  auto round = [&](V p) { double x = (p.x - p.y * k[4]) * k[0], z = (p.z - p.y * k[5]) * k[1]; return side((x * x + z * z - k[6] - p.y * (k[2] - k[3] * p.y)) / 2, curve_grad(k, p)); };
  auto far = [&](V p) -> double { switch (s.kind) {
    case Cylinder: return std::min(std::fabs(std::fabs(p.y) - 1) * h.y, quadric(p, {}, {1, 0, 1})); case Oval: return quadric(p, {}, {1, 1, 1}); case Curve: return std::min(std::fabs(std::fabs(p.y) - 1) * h.y, round(p)); case Flare: return std::min(plane(p), round(p));
    case Shell: { double d = std::min(plane(p), quadric(p, {0, k[0], 0}, {k[1], k[2], k[3]})); return k[5] > 0 ? std::min(d, quadric(p, {0, k[4], 0}, {k[5], k[6], k[7]})) : d; }
    case Groin: return std::min({plane(p), quadric(p, {k[0], k[1], 0}, {k[2], k[3], 0}), quadric(p, {0, k[5], k[4]}, {0, k[7], k[6]})});
    case Arch: { double d = plane(p); if (k[6] > 0) return std::min({d, quadric(p, {k[0], k[1], 0}, {k[2], k[3], 0}), quadric(p, {k[4], k[5], 0}, {k[6], k[7], 0})}); if (k[5] > 0) { double g = (p.x - k[0]) / k[2]; return std::min(d, side(g * g + (p.y - k[1]) / k[3] - 1, {2 * g / k[2], 1 / k[3], 0})); } return std::min({d, quadric(p, {k[0] - k[4], k[1], 0}, {k[2], k[3], 0}), quadric(p, {k[0] + k[4], k[1], 0}, {k[2], k[3], 0})}); }
    default: return 0; } };
  double most = 0; if (s.kind == Box || s.kind == Loft || s.kind == Tube) return 0;
  for (auto& t : m) for (V p : {t.p[0], (t.p[0] + t.p[1]) * .5, (t.p[1] + t.p[2]) * .5, (t.p[2] + t.p[0]) * .5, (t.p[0] + t.p[1] + t.p[2]) * (1 / 3.)}) most = std::max(most, far(p)); return most;
}

// Colours were sampled at a few points of patterned surfaces, so alike ones differ a little. Looks of one stuff closer than a step the eye hardly sees become one.
// What no ray ever met gets the mean look of its stuff.
static void tidy(vector<std::pair<int, Look*>>& all) {
  struct Heap { double sum[11] = {}, n = 0; vector<Look*> who; }; std::map<int, vector<Heap>> by; std::map<int, Heap> mean;
  auto value = [](const Look& l, int i) { return double(i < 3 ? l.colour[i] : i == 3 ? l.rough : i == 4 ? l.metal : i < 8 ? l.evening[i - 5] : l.late[i - 8]); };
  auto near = [&](const Heap& h, const Look& l) { double d = 0; for (int i = 0; i < 3; i++) { double e = std::sqrt(std::max(0., h.sum[i] / h.n)) - std::sqrt(std::max(0.f, l.colour[i])); d += e * e; } for (int i : {3, 4}) { double e = .3 * (h.sum[i] / h.n - value(l, i)); d += e * e; }
    for (int i = 5; i < 11; i++) { double e = .15 * std::log((h.sum[i] / h.n + 3) / (value(l, i) + 3)); d += e * e; } return d; };
  auto add = [&](Heap& h, Look* l) { for (int i = 0; i < 11; i++) h.sum[i] += value(*l, i); h.n++; h.who.push_back(l); };
  for (auto& [mat, l] : all) if (l->seen) { auto& heaps = by[mat]; Heap* best = nullptr; double least = .035 * .035; for (Heap& h : heaps) if (double d = near(h, *l); d < least) least = d, best = &h; if (!best) best = &heaps.emplace_back(); add(*best, l); add(mean[mat], l); }
  auto give = [](const Heap& h, Look& l) { if (!h.n) { for (float& c : l.colour) c = .3f; l.rough = .8f; return; } for (int i = 0; i < 3; i++) l.colour[i] = float(h.sum[i] / h.n), l.evening[i] = float(h.sum[5 + i] / h.n), l.late[i] = float(h.sum[8 + i] / h.n); l.rough = float(h.sum[3] / h.n); l.metal = float(h.sum[4] / h.n); };
  for (auto& [mat, l] : all) if (!l->seen) give(mean[mat], *l);
  for (auto& [mat, heaps] : by) for (Heap& h : heaps) for (Look* l : h.who) give(h, *l);
}

// ---- glTF
struct Glb {
  std::string bin, views, accessors, meshes, nodes, materials, lights; int view = 0, accessor = 0, mesh = 0, node = 0, light = 0, material = 0; std::map<std::array<int, 12>, int> known; struct Kept { Look look; int mat, rows; }; vector<Kept> kept; std::string extras; vector<int> top; size_t stored = 0, drawn = 0, shared = 0;
  static void join(std::string& to, const std::string& s) { if (!to.empty()) to += ','; to += s; }
  static std::string num(double v) { char b[32]; snprintf(b, sizeof b, "%.9g", v); return b; }
  static std::string list(const vector<double>& v) { std::string s = "["; for (size_t i = 0; i < v.size(); i++) s += (i ? "," : "") + num(v[i]); return s + "]"; }
  // Colours are rounded to steps too small to see, so that one kind of wall is one material and not a thousand.
  int material_of(const Look& l, int mat, const float* glow, bool lamp_body, int rows = 0) {      // rows: 0 plain, 1 grain only, 2 with stones
    std::array<int, 12> k{}; for (int i = 0; i < 3; i++) k[i] = int(std::lround(std::sqrt(std::clamp(l.colour[i], 0.f, 1.f)) * 128)); k[3] = int(std::lround(l.rough * 16)); k[4] = int(std::lround(l.metal * 8)); double most = glow ? std::max({glow[0], glow[1], glow[2]}) : 0; if (most > .5) { k[5] = 1 + int(std::lround(std::log(most) * 5)); for (int i = 0; i < 3; i++) k[6 + i] = int(std::lround(glow[i] / most * 16)); } k[9] = mat; k[10] = lamp_body; k[11] = rows;
    auto [q, fresh] = known.insert({k, material}); if (!fresh) return q->second; kept.push_back({l, mat, rows});
    std::string s = "{\"name\":\"" + std::string(mat >= 0 && mat < int(std::size(STUFF)) ? STUFF[mat] : "other") + "\",\"pbrMetallicRoughness\":{\"baseColorFactor\":" + list({k[0] * k[0] / 16384., k[1] * k[1] / 16384., k[2] * k[2] / 16384., 1}) + ",\"roughnessFactor\":" + num(std::clamp(k[3] / 16., .03, 1.)) + ",\"metallicFactor\":" + num(k[4] / 8.) + "}";
    if (k[5]) s += ",\"emissiveFactor\":" + list({k[6] / 16., k[7] / 16., k[8] / 16.}) + ",\"extensions\":{\"KHR_materials_emissive_strength\":{\"emissiveStrength\":" + num(std::exp((k[5] - 1) / 5.)) + "}}"; if (lamp_body) s += ",\"extras\":{\"light_in_lamps\":true}";
    if (rows) { const Rows& r = *rows_of(mat); cw::pattern::Pattern p = r.p; const double base[3] = {k[0] * k[0] / 16384., k[1] * k[1] / 16384., k[2] * k[2] / 16384.}; const bool washed = r.washed && base[0] < 2 * base[2]; uint32_t seed = 7; for (int q : k) seed = seed * 31 + uint32_t(q);
      std::string e = "\"seed\":" + std::to_string(seed % 9973); auto one = [&](const char* n, double v, double usual) { if (v != usual) e += ",\"" + std::string(n) + "\":" + num(v); };
      if (rows == 2) { e += ",\"size\":" + list({p.size[0], p.size[1]}); one("uneven", p.uneven, 0); one("shift", p.shift, 0); one("joint", p.joint, 0); one("depth", p.depth, 0); one("round", p.round, .002f); one("wobble", p.wobble, 0); one("vary", p.vary * (washed ? .3 : 1), 0); one("warm", washed ? 0 : p.warm, 0); one("tilt", p.tilt, 0); if (p.odd[0] > 0) e += ",\"odd\":" + list({p.odd[0], washed ? .93 : p.odd[1]});
        if (p.joint > 0) { vector<double> j; for (int c = 0; c < 3; c++) j.push_back(washed ? base[c] * .86 : r.own * p.joint_colour[c] + (1 - r.own) * base[c]); if (r.own < 1) for (double& c : j) c *= .85; e += ",\"joint_colour\":" + list(j); }
        if (p.wave[0] > 0) e += ",\"wave\":" + list({p.wave[0], p.wave[1]}); }
      std::string layers; for (int i = 0; i < p.layers; i++) { const auto& l = p.layer[i]; join(layers, list({l.size[0], l.size[1], double(l.octaves), l.colour * (washed ? .5 : 1), l.relief})); } if (!layers.empty()) e += ",\"layers\":[" + layers + "]"; s += ",\"extras\":{\"pattern\":{" + e + "}}"; }
    join(materials, s + "}"); return material++;
  }
  int add_view(const void* p, size_t n) { while (bin.size() % 4) bin += '\0'; join(views, "{\"buffer\":0,\"byteOffset\":" + std::to_string(bin.size()) + ",\"byteLength\":" + std::to_string(n) + "}"); bin.append(static_cast<const char*>(p), n); return view++; }
  struct Out { vector<float> at, normal, along; vector<uint32_t> index; std::map<std::array<float, 8>, uint32_t> known; bool rows = false; };
  static void corner(Out& o, V p, V n, double a = 0, double b = 0) { std::array<float, 8> k{float(p.x), float(p.y), float(p.z), float(n.x), float(n.y), float(n.z), float(a), float(b)}; for (float& e : k) if (e == 0) e = 0; auto [q, fresh] = o.known.insert({k, uint32_t(o.at.size() / 3)}); if (fresh) for (int i = 0; i < 3; i++) o.at.push_back(k[i]), o.normal.push_back(k[3 + i]); if (fresh && o.rows) o.along.push_back(k[6]), o.along.push_back(k[7]); o.index.push_back(q->second); }
  // Keys of `by`: material * 128 + stuff + 1, so that every part of a mesh is of one stuff and can take another colour in another copy.
  static int key_of(int material, int stuff) { return material * 128 + stuff + 1; }
  int add_mesh(std::map<int, Out>& by, size_t& triangles, vector<int>* prims = nullptr) {
    std::string prim; triangles = 0; for (auto& [m, o] : by) { if (o.index.empty()) continue; double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30}; for (size_t i = 0; i < o.at.size(); i++) lo[i % 3] = std::min(lo[i % 3], double(o.at[i])), hi[i % 3] = std::max(hi[i % 3], double(o.at[i]));
      const std::string n = std::to_string(o.at.size() / 3); join(accessors, "{\"bufferView\":" + std::to_string(add_view(o.at.data(), o.at.size() * 4)) + ",\"componentType\":5126,\"count\":" + n + ",\"type\":\"VEC3\",\"min\":" + list({lo[0], lo[1], lo[2]}) + ",\"max\":" + list({hi[0], hi[1], hi[2]}) + "}"); join(accessors, "{\"bufferView\":" + std::to_string(add_view(o.normal.data(), o.normal.size() * 4)) + ",\"componentType\":5126,\"count\":" + n + ",\"type\":\"VEC3\"}");
      if (o.at.size() / 3 < 65536) { vector<uint16_t> small(o.index.begin(), o.index.end()); add_view(small.data(), small.size() * 2); } else add_view(o.index.data(), o.index.size() * 4);
      join(accessors, "{\"bufferView\":" + std::to_string(view - 1) + ",\"componentType\":" + (o.at.size() / 3 < 65536 ? "5123" : "5125") + ",\"count\":" + std::to_string(o.index.size()) + ",\"type\":\"SCALAR\"}");
      if (prims) prims->push_back(m); join(prim, "{\"attributes\":{\"POSITION\":" + std::to_string(accessor) + ",\"NORMAL\":" + std::to_string(accessor + 1) + (o.rows ? ",\"TEXCOORD_0\":" + std::to_string(accessor + 3) : "") + "},\"indices\":" + std::to_string(accessor + 2) + ",\"material\":" + std::to_string(m / 128) + "}"); accessor += 3; if (o.rows) { join(accessors, "{\"bufferView\":" + std::to_string(add_view(o.along.data(), o.along.size() * 4)) + ",\"componentType\":5126,\"count\":" + n + ",\"type\":\"VEC2\"}"); accessor++; } triangles += o.index.size() / 3; }
    if (prim.empty()) return -1; join(meshes, "{\"primitives\":[" + prim + "]}"); stored += triangles; return mesh++;
  }
  int add_node(const std::string& s) { join(nodes, "{" + s + "}"); return node++; }
  // The same mesh in the colours of another copy: one material for each of its parts, or nothing if they are the first copy's.
  std::string recolour(const vector<int>& prims, const Tone* mine, const Tone* first) {
    bool other = false; vector<double> to; for (int p : prims) { int m = p / 128; const int stuff = p % 128 - 1; if (stuff >= 0 && mine != first) { Kept k = kept[size_t(m)]; double far = 0; for (int c = 0; c < 3; c++) { const double a = mine[stuff].colour[c], b = first[stuff].colour[c]; if (!(a > 0 && b > 0)) { far = 0; break; } far = std::max(far, std::fabs(std::sqrt(a) - std::sqrt(b))); const double v = std::round(std::sqrt(std::clamp(k.look.colour[c] * a / b, .01, .9)) * 48) / 48; k.look.colour[c] = float(v * v); }
        if (far > .03) { m = material_of(k.look, k.mat, nullptr, false, k.rows); other = true; } } to.push_back(m); }
    return other ? ",\"extras\":{\"materials\":" + list(to) + "}" : ""; }
  static std::string matrix(const M& m) { return "\"matrix\":" + list({m.u.x, m.u.y, m.u.z, 0, m.v.x, m.v.y, m.v.z, 0, m.w.x, m.w.y, m.w.z, 0, m.t.x, m.t.y, m.t.z, 1}); }
  void lamp(V p, V aim, const float* power, double edge, double full) {
    double most = std::max({power[0], power[1], power[2]}); if (!(most > 0)) return; const bool spot = edge > -.99 && len(aim) > 0; std::string s = "{\"type\":\"" + std::string(spot ? "spot" : "point") + "\",\"color\":" + list({power[0] / most, power[1] / most, power[2] / most}) + ",\"intensity\":" + num(most * 250);
    if (spot) s += ",\"spot\":{\"innerConeAngle\":" + num(std::acos(std::clamp(full, 0.001, 1.))) + ",\"outerConeAngle\":" + num(std::acos(std::clamp(edge, 0., .999))) + "}"; join(lights, s + "}"); V z = spot ? unit(aim) * -1 : V{0, 0, 1}, x = unit(cross(std::fabs(z.y) < .9 ? V{0, 1, 0} : V{1, 0, 0}, z));
    top.push_back(add_node(matrix({x, cross(z, x), z, p}) + ",\"extensions\":{\"KHR_lights_punctual\":{\"light\":" + std::to_string(light++) + "}}"));
  }
  size_t write(const std::string& path) {
    while (bin.size() % 4) bin += '\0'; std::string roots; for (int i : top) join(roots, std::to_string(i));
    std::string j = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"cpu-worlds cities\"},\"extensionsUsed\":[\"KHR_lights_punctual\",\"KHR_materials_emissive_strength\"],\"scene\":0,\"scenes\":[{\"nodes\":[" + roots + "]}],\"nodes\":[" + nodes + "],\"meshes\":[" + meshes + "],\"materials\":[" + materials + "],\"accessors\":[" + accessors + "],\"bufferViews\":[" + views + "],\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) + "}]";
    if (!extras.empty()) j += ",\"extras\":{" + extras + "}"; if (light) j += ",\"extensions\":{\"KHR_lights_punctual\":{\"lights\":[" + lights + "]}}"; j += "}"; while (j.size() % 4) j += ' ';
    FILE* f = fopen(path.c_str(), "wb"); if (!f) throw std::runtime_error("cannot write " + path); auto u = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; if (28 + j.size() + bin.size() > 0xffffffffu) throw std::runtime_error(path + ": over 4 GB"); fwrite("glTF", 4, 1, f); u(2); u(uint32_t(28 + j.size() + bin.size())); u(uint32_t(j.size())); fwrite("JSON", 4, 1, f); fwrite(j.data(), 1, j.size(), f); u(uint32_t(bin.size())); fwrite("BIN\0", 4, 1, f); fwrite(bin.data(), 1, bin.size(), f); if (fclose(f)) throw std::runtime_error("cannot write " + path); return 28 + j.size() + bin.size();
  }
};

// 2: stones and grain, on solids larger than one stone. 1: only grain. 0: nothing, on the smallest things and on bent ones.
// Patterns lie in metres along the surface as in the old game: level on walls, along the longer side on floors.
static int rows_on(const Solid& s, double scale) {
  const Rows* c = rows_of(s.mat); if (!c || s.kind == Tube || s.kind == Oval || s.kind == Curve) return 0; double half[3] = {s.h.x * scale, s.h.y * scale, s.h.z * scale}; std::sort(half, half + 3); if (half[1] <= .02) return 0;
  return c->p.size[0] > 0 && half[1] * 2 > 1.3 * c->p.size[1] && half[2] * 2 > .7 * c->p.size[0] ? 2 : 1;
}
// Turns solids into triangles of an object and keeps count.
struct Count {
  double worst[Kinds] = {}; size_t kind[Kinds] = {}; std::map<std::string, size_t> failed;
  void join(const Count& o) { for (int i = 0; i < Kinds; i++) worst[i] = std::max(worst[i], o.worst[i]), kind[i] += o.kind[i]; for (auto& [w, n] : o.failed) failed[w] += n; }
  // flat: patterns may lie on it. Not on shapes that are stored once and stretched.
  void add(Glb& g, std::map<int, Glb::Out>& by, const Solid& s, double scale, V move, bool flat = true) {
    Mesh m; try { m = mesh_of(s, scale); } catch (const std::exception& e) { failed[e.what()]++; return; } if (m.empty()) { failed["empty " + std::string(KIND[s.kind])]++; return; }
    worst[s.kind] = std::max(worst[s.kind], off(s, m, scale)); kind[s.kind]++;
    const Rows* c = rows_of(s.mat); const int rows = flat ? rows_on(s, scale) : 0;
    const int id = g.material_of(s.look, s.mat, s.look.evening, s.mat == 20, rows); Glb::Out& o = by[Glb::key_of(id, s.stuff)]; o.rows = rows; const V longer = s.h.x * std::hypot(s.u.x, s.u.z) > s.h.z * std::hypot(s.w.x, s.w.z) ? s.u : s.w, level = unit({longer.x, 0, longer.z});
    const M place{s.u * s.h.x, s.v * s.h.y, s.w * s.h.z, s.c - move}, turn{s.u * (1 / s.h.x), s.v * (1 / s.h.y), s.w * (1 / s.h.z), {}}; const bool swap = det(place) < 0;
    for (Tri& t : m) { int k[3] = {0, swap ? 2 : 1, swap ? 1 : 2}; V p[3], N[3]; for (int i = 0; i < 3; i++) p[i] = at(place, t.p[k[i]]), N[i] = unit(dir(turn, t.n[k[i]])); const V face = cross(p[1] - p[0], p[2] - p[0]); for (V& n : N) if (!(dot(n, face) > 0)) n = unit(face); std::array<float, 3> r[3]; for (int i = 0; i < 3; i++) r[i] = {float(p[i].x), float(p[i].y), float(p[i].z)}; if (r[0] == r[1] || r[1] == r[2] || r[0] == r[2]) continue; 
      double a[3] = {}, b[3] = {}; if (rows) {
        const V n = unit(face), top = std::fabs(n.y) > .7 ? cross(level, V{0, 1, 0}) : V{0, 1, 0}, x = unit(cross(top, n)), y = cross(n, x); for (int i = 0; i < 3; i++) { const V q = p[i] + move; a[i] = dot(q, x) * scale; b[i] = dot(q, y) * scale; }
        if (s.kind == Cylinder && std::fabs(t.n[0].y) < .5) for (int i = 0; i < 3; i++) { const V q = t.p[k[i]]; double turn = std::atan2(q.z, q.x); if (i) turn += 2 * M_PI * std::round((a[0] / (s.h.x * scale) - turn) / (2 * M_PI)); a[i] = turn * s.h.x * scale; b[i] = q.y * s.h.y * scale; }
        if (c->upright && std::fabs(n.y) <= .7) for (int i = 0; i < 3; i++) std::swap(a[i], b[i]); }
      for (int i = 0; i < 3; i++) Glb::corner(o, p[i], N[i], a[i], b[i]); }
  }
};

int main(int argc, char** arg) try {
  if (argc < 4) return fprintf(stderr, "usage: mesh RAW FOLDER NAME [error]\n"), 2; if (argc > 4) share = atof(arg[4]);
  FILE* f = fopen(arg[1], "rb"); if (!f) throw std::runtime_error("cannot read " + std::string(arg[1])); auto get = [&](auto& v) { if (fread(&v, sizeof v, 1, f) != 1) throw std::runtime_error("the raw file ends early"); }; char magic[8]; get(magic); if (memcmp(magic, "CITYRAW3", 8)) throw std::runtime_error("not a raw city of this version");
  V frame[4]; for (V& v : frame) get(v); uint32_t n; get(n); vector<Shape> shape(n);
  auto get_solid = [&](Solid& q) { get(q.kind); get(q.mat); get(q.stuff); get(q.c); get(q.u); get(q.v); get(q.w); get(q.h); get(q.k); get(q.look); }; auto many = [&](auto& v) { uint32_t n; get(n); v.resize(n); };
  for (Shape& s : shape) { uint32_t a, b; get(s.part); get(a); get(b); get(s.stuffs); get(s.count); s.solid.resize(a); s.child.resize(b); for (Solid& q : s.solid) get_solid(q); for (Child& c : s.child) { get(c.to); get(c.m.t); get(c.m.u); get(c.m.v); get(c.m.w); } }
  uint64_t tones; get(tones); vector<Tone> tone(tones); for (Tone& t : tone) get(t); for (Child& c : shape[0].child) { uint64_t t; get(t); c.tone = t; }
  vector<vector<Bar>> bars; many(bars); for (auto& l : bars) { many(l); for (Bar& e : l) get(e); } vector<Pane> pane; many(pane); for (Pane& p : pane) get(p);
  vector<Room> room; many(room); for (Room& r : room) { get(r.w); get(r.h); get(r.d); many(r.light); for (auto& l : r.light) { get(l.at); get(l.r); get(l.flux); get(l.tint); get(l.group); } many(r.solid); for (Solid& q : r.solid) get_solid(q); }
  vector<Lamp> lamp; many(lamp); for (Lamp& l : lamp) { get(l.at); get(l.power); get(l.size); get(l.aim); get(l.edge); get(l.full); } fclose(f);
  // Where the colours of each shape's first copy lie: its materials have those.
  vector<size_t> origin(shape.size(), size_t(-1)); { std::function<void(int, size_t&)> pass = [&](int i, size_t& at) { if (origin[i] == size_t(-1)) origin[i] = at; at += shape[i].stuffs; for (Child& c : shape[i].child) pass(c.to, at); }; for (Child& c : shape[0].child) { size_t at = c.tone; pass(c.to, at); } }

  { vector<std::pair<int, Look*>> all; for (Shape& q : shape) for (Solid& o : q.solid) all.push_back({o.mat, &o.look}); for (Pane& p : pane) all.push_back({8, &p.look}); tidy(all); all.clear(); for (Room& r : room) for (Solid& o : r.solid) all.push_back({o.mat, &o.look}); tidy(all); }

  // The city is cut into squares of 256 m. Each is an object with its own middle: the middle of the square, at the level where most of its paving lies.
  const double SIDE = 256; auto paved = [](const Solid& s) { return s.mat == 35 || s.mat == 11; }; auto median = [](vector<double>& v) { if (v.empty()) return 0.; std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end()); return v[v.size() / 2]; };
  V lo{1e30, 1e30, 1e30}, hi{-1e30, -1e30, -1e30}; vector<double> level; auto grow = [&](V p) { lo = {std::min(lo.x, p.x), 0, std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), 0, std::max(hi.z, p.z)}; };
  for (Solid& s : shape[0].solid) { grow(s.c); if (paved(s)) level.push_back(s.c.y); } for (Child& c : shape[0].child) { grow(c.m.t); if (level.empty()) level.push_back(c.m.t.y); } if (level.empty()) for (Solid& s : shape[0].solid) level.push_back(s.c.y); const V middle{(lo.x + hi.x) / 2, median(level), (lo.z + hi.z) / 2};
  struct Cell { vector<const Solid*> solid; vector<const Child*> child; vector<const Lamp*> lamp; vector<std::pair<const Pane*, bool>> pane; vector<cw::room::Window> window; }; std::map<std::array<int, 2>, Cell> cells; auto cell = [&](V p) -> Cell& { return cells[{int(std::floor((p.x - middle.x) / SIDE + .5)), int(std::floor((p.z - middle.z) / SIDE + .5))}]; };
  for (Solid& s : shape[0].solid) cell(s.c).solid.push_back(&s); for (Child& c : shape[0].child) cell(c.m.t).child.push_back(&c); for (Lamp& l : lamp) cell({l.at[0], l.at[1], l.at[2]}).lamp.push_back(&l);

  // The largest size at which each shape stands anywhere decides how finely it is rounded.
  vector<int> order; vector<char> seen(shape.size()); std::function<void(int)> walk = [&](int i) { if (seen[i]) return; seen[i] = 1; for (Child& c : shape[i].child) walk(c.to); order.push_back(i); }; walk(0); shape[0].scale = 1;
  for (size_t i = order.size(); i-- > 0;) for (Child& c : shape[order[i]].child) shape[c.to].scale = std::max(shape[c.to].scale, shape[order[i]].scale * std::max({len(c.m.u), len(c.m.v), len(c.m.w)}));

  // Windows: one box for each kind of light, placed as often as needed. Those that go dark before morning are objects of their own, because hours belong to a placement.
  const double off_at[3] = {22.5, 23.75, 25.25}; const Mesh unit_box = box(); size_t lit = 0, all_night = 0, dark = 0; double window_lumens = 0; auto bright = [](const float* q) { return .2126 * q[0] + .7152 * q[1] + .0722 * q[2]; };
  struct Glazing { std::map<int, int> sheet; std::map<std::pair<int, int>, std::pair<int, size_t>> frame; vector<cw::room::Window> window; };
  auto put_pane = [&](Glb& o, Glazing& known, const Pane& p, bool on, V from) {
    const int m = o.material_of(p.look, 8, on ? p.look.evening : nullptr, false); auto q = known.sheet.find(m); if (q == known.sheet.end()) { std::map<int, Glb::Out> by; for (const Tri& t : unit_box) for (int i = 0; i < 3; i++) Glb::corner(by[Glb::key_of(m, -1)], t.p[i], t.n[i]); size_t t; q = known.sheet.insert({m, o.add_mesh(by, t)}).first; }
    M k{p.right * p.half[0], p.up * p.half[1], p.out * p.thick, p.mid - from}; if (det(k) < 0) k.w = k.w * -1; std::string more; o.drawn += 12; o.shared += 12;
    if (p.room >= 0) { more = ",\"extras\":{\"window\":" + std::to_string(known.window.size()) + "}"; cw::room::Window w{}; auto three = [](float* to, V v) { to[0] = float(v.x); to[1] = float(v.y); to[2] = float(v.z); }; three(w.mid, p.mid + p.out * p.thick - from); three(w.right, p.right); three(w.up, p.up); three(w.out, p.out); auto byte = [](double v) { return uint8_t(std::lround(std::clamp(v, 0., 1.) * 255)); };
      for (int i = 0; i < 2; i++) w.half[i] = float(p.half[i]), w.at[i] = p.at[i], w.scale[i] = p.scale[i]; w.room = uint16_t(p.room); w.through = byte(p.through); for (int i = 0; i < 2; i++) w.curtain[i] = byte(p.curtain[i]); for (int i = 0; i < 3; i++) w.cloth[i] = byte(std::sqrt(p.cloth[i])); w.changes = uint8_t(p.changes); memcpy(w.change, p.change, sizeof w.change); known.window.push_back(w); }
    o.top.push_back(o.add_node(Glb::matrix(k) + ",\"mesh\":" + std::to_string(q->second) + more)); };
  // Bars and rims stand 1 cm out from the glass. Windows of one pattern share them.
  auto put_frame = [&](Glb& o, Glazing& known, const Pane& p, V from) {
    if (p.frame < 0) return; auto [q, fresh] = known.frame.insert({{p.frame, p.frame_mat}, {-1, 0}}); if (fresh) { static const std::map<int, std::array<float, 3>> paint = {{4, {.66f, .64f, .585f}}, {16, {.29f, .20f, .13f}}, {2, {.075f, .08f, .085f}}}; Look l{}; const auto c = paint.count(p.frame_mat) ? paint.at(p.frame_mat) : std::array<float, 3>{.25f, .2f, .15f}; std::copy(c.begin(), c.end(), l.colour); l.rough = .6f; l.seen = 1;
      const int m = Glb::key_of(o.material_of(l, p.frame_mat, nullptr, false), -1); std::map<int, Glb::Out> by; for (const Bar& e : bars[size_t(p.frame)]) for (const Tri& t : unit_box) for (int i = 0; i < 3; i++) Glb::corner(by[m], {(e.x0 + e.x1) / 2 + t.p[i].x * (e.x1 - e.x0) / 2, (e.y0 + e.y1) / 2 + t.p[i].y * (e.y1 - e.y0) / 2, .003 + t.p[i].z * .009}, t.n[i]); q->second.first = o.add_mesh(by, q->second.second); }
    if (q->second.first < 0) return; o.drawn += q->second.second; o.shared += q->second.second; o.top.push_back(o.add_node(Glb::matrix({p.right, p.up, p.out, p.frame_mid + p.out * p.thick - from}) + ",\"mesh\":" + std::to_string(q->second.first))); };
  vector<Glb> evening(3); vector<Glazing> evening_known(3);
  auto close = [](Glb& o, const Glazing& known) { if (known.window.empty()) return; const int v = o.add_view(known.window.data(), known.window.size() * sizeof(cw::room::Window)); Glb::join(o.extras, "\"windows\":{\"bufferView\":" + std::to_string(v) + ",\"count\":" + std::to_string(known.window.size()) + "}"); };
  for (Pane& p : pane) { const float* e = p.look.evening; const bool on = bright(e) > .5, stays = on && bright(p.look.late) > .3 * bright(e); uint64_t h = 0; for (double v : {p.mid.x, p.mid.y, p.mid.z}) h = (h ^ uint64_t(int64_t(std::floor(v * 1000 + .5)))) * 0x9e3779b97f4a7c15ull, h ^= h >> 29;
    if (on) { lit++; all_night += stays; window_lumens += M_PI * bright(e) * 4 * p.half[0] * p.half[1]; } else dark++;
    if (on && !stays) { put_pane(evening[(h >> 7) % 3], evening_known[(h >> 7) % 3], p, true, middle); put_frame(evening[(h >> 7) % 3], evening_known[(h >> 7) % 3], p, middle); } else cell(p.mid).pane.push_back({&p, on}); }

  // Until planets give each city its ground: the engine's test site, in the middle of face 0. Up is +X, x is +Y, z is -Z.
  const std::string folder = std::string(arg[2]) + "/", name = arg[3]; std::map<std::string, std::string> places; std::mutex lock; Count sum; size_t bytes = 0, drawn = 0, stored = 0, shared = 0, materials = 0; const double R = 1e7, east = 620, north = -260;
  auto place = [&](Glb& o, const std::string& id, V from, double until) {
    if (!o.node) return; const size_t n = o.write(folder + id + ".glb"); const V d = from - middle; char b[512];
    snprintf(b, sizeof b, "  {\"id\": \"%s\", \"object\": \"%s.glb\", \"planet\": \"pelagos\", \"position\": [%.4f, %.4f, %.4f], \"rotation\": [0.7071067811865476, 0.7071067811865476, 0, 0], \"lamps_on\": [18, %g]}", id.c_str(), id.c_str(), std::sqrt(R * R - east * east - north * north) + 14 + d.y, east + d.x, north - d.z, until);
    std::lock_guard l(lock); places[id] = b; bytes += n; drawn += o.drawn; stored += o.stored; shared += o.shared; materials += o.material; };
  for (int i = 0; i < 3; i++) close(evening[i], evening_known[i]), place(evening[i], name + "-evening-" + std::to_string(i + 1), middle, std::fmod(off_at[i], 24));

  auto make = [&](const std::array<int, 2>& key, const Cell& c) {
    vector<double> level; for (auto* s : c.solid) if (paved(*s)) level.push_back(s->c.y); if (level.empty()) for (auto* q : c.child) level.push_back(q->m.t.y); if (level.empty()) for (auto* s : c.solid) level.push_back(s->c.y); if (level.empty()) for (auto& p : c.pane) level.push_back(p.first->mid.y); if (level.empty()) for (auto* l : c.lamp) level.push_back(l->at[1]);
    const V from{middle.x + key[0] * SIDE, median(level), middle.z + key[1] * SIDE}; Glb g; Count count;
    auto window = [](const Solid& s) { return s.mat == 8 || s.mat == 21 || s.mat == 22; };
    // Round shapes of many triangles that differ only in size, like lamp shades and fruit, are stored once in a box of size 1 and stretched where they stand.
    struct Stored { int mesh = -1; size_t triangles = 0, times = 0; vector<int> prims; }; std::map<std::array<int64_t, 12>, Stored> round;
    auto stretch = [&](const Solid& s, double scale) { const double most = std::max({s.h.x, s.h.y, s.h.z}) * scale; return s.kind != Box && s.kind != Loft && s.kind != Cylinder && s.kind != Tube && most > .02 && rows_on(s, scale) != 2; };
    auto put_round = [&](const Solid& s, double scale, V move, size_t times, const Tone* mine, const Tone* own) {
      const int64_t size = int64_t(std::ceil(std::log(std::max({s.h.x, s.h.y, s.h.z}) * scale) * 4)); const double side = det({s.u, s.v, s.w, {}}) < 0 ? -1 : 1; std::array<int64_t, 12> key{s.kind, int64_t(side), Glb::key_of(g.material_of(s.look, s.mat, s.look.evening, s.mat == 20), s.stuff), size}; for (int i = 0; i < 8; i++) key[4 + i] = std::llround(s.k[i] * 1e5);
      auto [q, fresh] = round.insert({key, {}}); if (fresh) { Solid one = s; one.h = {1, 1, 1}; one.c = {}; one.u = {1, 0, 0}; one.v = {0, 1, 0}; one.w = {0, 0, side}; std::map<int, Glb::Out> by; count.add(g, by, one, std::exp(size / 4.), {}, false); q->second.mesh = g.add_mesh(by, q->second.triangles, &q->second.prims); }
      if (q->second.mesh < 0) return -1; q->second.times += times; return g.add_node(Glb::matrix({s.u * s.h.x, s.v * s.h.y, s.w * (side * s.h.z), s.c - move}) + ",\"mesh\":" + std::to_string(q->second.mesh) + g.recolour(q->second.prims, mine, own)); };
    // Things that stand only once are grouped in squares of 32 m.
    std::map<std::array<int, 2>, vector<const Solid*>> group;
    for (auto* s : c.solid) if (!window(*s)) { if (stretch(*s, 1)) { const int id = put_round(*s, 1, from, 1, nullptr, nullptr); if (id >= 0) g.top.push_back(id); } else group[{int(std::floor((s->c.x - from.x) / 32)), int(std::floor((s->c.z - from.z) / 32))}].push_back(s); }
    for (auto& [at, l] : group) { const V move{from.x + at[0] * 32 + 16, from.y, from.z + at[1] * 32 + 16}; std::map<int, Glb::Out> by; for (auto* s : l) count.add(g, by, *s, 1, move); size_t t; const int id = g.add_mesh(by, t); if (id < 0) continue; g.drawn += t; const V d = move - from; g.top.push_back(g.add_node("\"mesh\":" + std::to_string(id) + ",\"translation\":" + Glb::list({d.x, d.y, d.z}))); }
    // Copies
    std::map<int, Stored> used; std::function<void(int)> tally = [&](int i) { used[i].times++; for (const Child& k : shape[i].child) tally(k.to); }; for (auto* q : c.child) tally(q->to);
    std::map<int, char> made; std::function<int(int, const M&, size_t&)> put = [&](int i, const M& m, size_t& next) {      // next: the colours of this copy, then those of its parts
      const Tone *mine = tone.data() + next, *own = tone.data() + origin[i]; next += shape[i].stuffs;
      Stored& u = used[i]; const double scale = shape[i].scale; const bool apart = u.times < 4;      // in a house that stands here more often, its round things are part of its mesh
      if (made.insert({i, 1}).second) { std::map<int, Glb::Out> by; for (const Solid& s : shape[i].solid) if (!window(s) && !(apart && stretch(s, scale))) count.add(g, by, s, scale, {}); if (!by.empty()) u.mesh = g.add_mesh(by, u.triangles, &u.prims); }
      std::string kids; auto kid = [&](int id) { if (id >= 0) Glb::join(kids, std::to_string(id)); }; for (const Child& k : shape[i].child) kid(put(k.to, k.m, next)); if (apart) for (const Solid& s : shape[i].solid) if (!window(s) && stretch(s, scale)) kid(put_round(s, scale, {}, 1, mine, own));
      if (u.mesh < 0 && kids.empty()) return -1; std::string s = Glb::matrix(m); if (u.mesh >= 0) s += ",\"mesh\":" + std::to_string(u.mesh) + g.recolour(u.prims, mine, own); if (!kids.empty()) s += ",\"children\":[" + kids + "]"; return g.add_node(s); };
    for (auto* q : c.child) { M m = q->m; m.t = m.t - from; size_t next = q->tone; const int id = put(q->to, m, next); if (id >= 0) g.top.push_back(id); }
    auto tell = [&](const Stored& u) { g.drawn += u.times * u.triangles; if (u.times > 1) g.shared += u.times * u.triangles; }; for (auto& [i, u] : used) tell(u); for (auto& [k, u] : round) tell(u);
    // Lamps: just outside the body that shines
    for (auto* l : c.lamp) { const V p{l->at[0], l->at[1], l->at[2]}, aim{l->aim[0], l->aim[1], l->aim[2]}; const bool spot = l->edge > -.99; const V out = spot && len(aim) > 0 ? unit(aim) : V{0, -1, 0}; g.lamp(p + out * (l->size * 1.05 + .01) - from, aim, l->power, l->edge, l->full); }
    Glazing known; for (auto& [p, on] : c.pane) put_pane(g, known, *p, on, from), put_frame(g, known, *p, from); close(g, known);
    char id[32]; snprintf(id, sizeof id, "-%+d%+d", key[0], key[1]); place(g, cells.size() == 1 ? name : name + id, from, 6); std::lock_guard l(lock); sum.join(count); };
  vector<std::pair<std::array<int, 2>, const Cell*>> job; for (auto& [k, c] : cells) job.push_back({k, &c}); std::sort(job.begin(), job.end(), [](auto& a, auto& b) { return a.second->solid.size() + a.second->child.size() * 20 > b.second->solid.size() + b.second->child.size() * 20; });
  std::atomic<size_t> next{0}; std::string wrong; vector<std::thread> pool; for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency()); i++) pool.emplace_back([&] { for (size_t j; (j = next++) < job.size();) try { make(job[j].first, *job[j].second); } catch (const std::exception& e) { std::lock_guard l(lock); wrong = e.what(); } }); for (auto& t : pool) t.join(); if (!wrong.empty()) throw std::runtime_error(wrong);

  // The rooms: one file, room i is mesh i with its lamps; z = 0 is the window wall, z grows inwards.
  if (!room.empty()) { Glb g; Count count; std::string list; int lights = 0; for (const Room& r : room) { std::map<int, Glb::Out> by; for (Solid s : r.solid) { s.stuff = -1; if (s.mat == 20) for (int c = 0; c < 3; c++) s.look.evening[c] = 0; count.add(g, by, s, 1, {}); } size_t t; const int m = g.add_mesh(by, t); g.top.push_back(g.add_node("\"mesh\":" + std::to_string(m))); g.drawn += t;
      std::string group; for (auto& l : r.light) { const float power[3] = {float(l.tint.x * l.flux / (4 * M_PI * 250)), float(l.tint.y * l.flux / (4 * M_PI * 250)), float(l.tint.z * l.flux / (4 * M_PI * 250))}; g.lamp(l.at, {}, power, -1, -1); Glb::join(group, Glb::list({double(l.group), l.r})); lights++; } Glb::join(list, "{\"size\":" + Glb::list({r.w, r.h, r.d}) + ",\"lamps\":[" + group + "]}"); }
    g.extras = "\"rooms\":[" + list + "]"; bytes += g.write(folder + name + "-rooms.glb"); sum.join(count); fprintf(stderr, "%zu rooms, %zu triangles, %d lamps\n", room.size(), g.stored, lights); }

  FILE* out = fopen((folder + "places.json").c_str(), "w"); if (!out) throw std::runtime_error("cannot write places.json"); fprintf(out, "{\"version\": 1, %s\"places\": [\n", room.empty() ? "" : ("\"rooms\": \"" + name + "-rooms.glb\", ").c_str()); bool first = true; for (auto& [id, line] : places) { fprintf(out, "%s%s", first ? "" : ",\n", line.c_str()); first = false; } fputs("\n]}\n", out); if (fclose(out)) throw std::runtime_error("cannot write places.json");
  double lumens = 0; for (Lamp& l : lamp) { const double a = std::clamp(double(l.edge), 0., .999), b = std::clamp(double(l.full), .001, 1.); lumens += 250 * bright(l.power) * 4 * M_PI * (l.edge > -.99 ? (1 - .5 * (a + b)) / 2 : 1); }
  const V home = frame[0] + frame[1] * middle.x + frame[2] * middle.y + frame[3] * middle.z;
  printf("{\"name\": \"%s\", \"old_position\": [%.3f, %.3f, %.3f], \"old_middle\": [%.6f, %.6f, %.6f], \"objects\": %zu, \"triangles_drawn\": %zu, \"triangles_stored\": %zu, \"share_repeated\": %.3f, \"largest_error_mm\": %.2f, \"lamps\": %zu, \"lamp_lumens\": %.0f, \"windows_lit_evening\": %zu, \"windows_lit_all_night\": %zu, \"windows_dark\": %zu, \"window_lumens\": %.0f, \"materials\": %zu, \"megabytes\": %.1f,\n \"solids\": {",
    name.c_str(), home.x, home.y, home.z, middle.x, middle.y, middle.z, places.size(), drawn, stored, double(shared) / std::max<size_t>(1, drawn), *std::max_element(sum.worst, sum.worst + Kinds) * 1000, lamp.size(), lumens, lit, all_night, dark, window_lumens, materials, bytes / 1e6);
  first = true; for (int i = 0; i < Kinds; i++) if (sum.kind[i]) printf("%s\"%s\": [%zu, %.2f]", first ? "" : ", ", KIND[i], sum.kind[i], sum.worst[i] * 1000), first = false; printf("}, \"failed\": {"); first = true; for (auto& [w, c] : sum.failed) printf("%s\"%s\": %zu", first ? "" : ", ", w.c_str(), c), first = false; printf("}}\n");
  return sum.failed.empty() ? 0 : 1;
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
