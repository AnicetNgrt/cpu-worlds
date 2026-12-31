// The big shape of the whole live Pelagos and the rock below it, before rivers. live_bedrock <places.txt> <data> <level> [<face> <x> <y> <bits> <out folder>]
// Without a square of cells it makes the whole planet. Every point is worked out by itself, so all levels and squares show the same land.
// Coasts stay where they are, and the ground stays round the places of places.txt. The rest is the history of the plates:
//   1. Each border of two plates that close in on each other pushed up a belt of mountains; where they part, the land sank between two shoulders.
//   2. The plates were elsewhere before. Turned back by what they moved, they give the older borders: worn belts inside today's continents.
//   3. In a belt the pile of beds breaks into sheets that ride up on each other, each with a long fold on top (Dahlstrom 1970). They lie as far apart as the pile is thick.
//   4. Deep below the crust breaks too. Between blocks in echelon lie troughs of gravel. Granite froze below the highest blocks, volcanoes stand some 170 km behind the border.
//   5. Land that no border ever reached is an old shield: worn down to gneiss, schist and granite. Between shields and belts the beds lie nearly flat.
// The layers are a surface in space, `stack`: the height of the foot of the quartzite. Rock at any height h is beds::at(h - stack), see state/beds.hpp.
// Writes ground_before_rivers, uplift (m the plates raised here), rock, hardness, bed_e, bed_n, bed_height, bed_thickness, crack_direction, crack_spacing, buried (m of loose gravel, sand and mud), stack, broken (rock crushed by a fault, 0 to 1).
#include <fstream>
#include "core.h"
#include "terrain.hpp"
#include "../state/beds.hpp"
#include "frame.hpp"
#include "land.hpp"
#include "plates.hpp"
#include "../world/piece.hpp"
#include <atomic>
#include <chrono>
#include <queue>
using namespace cw; using namespace cw::live;
namespace {
constexpr double R = RADIUS[PELAGOS];
struct Clock { std::chrono::steady_clock::time_point t = std::chrono::steady_clock::now(); void say(const char* what) { printf("%6.1f s  %s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(), what); fflush(stdout); } } clock_;

// --- Maps of the whole planet, read as a smooth curve through their cells.
struct Map { Grid g; std::vector<float> v; explicit Map(int level) : g(PELAGOS, level), v(size_t(g.cells)) {} };
double between(const Grid& g, const float* v, V3 d) {
  const FacePoint f = locate(d); const double x = (f.a + 1) * .5 * double(g.n) - .5, y = (f.b + 1) * .5 * double(g.n) - .5; const int64_t i = int64_t(std::floor(x)), j = int64_t(std::floor(y)); double wx[4], wy[4], sum = 0;
  auto weigh = [](double a, double* w) { const double b = 1 - a; w[0] = b * b * b / 6, w[3] = a * a * a / 6, w[1] = 2. / 3 - a * a * (2 - a) / 2, w[2] = 2. / 3 - b * b * (2 - b) / 2; }; weigh(x - double(i), wx), weigh(y - double(j), wy);
  const bool inside = i > 0 && j > 0 && i < g.n - 2 && j < g.n - 2;
  for (int m = 0; m < 16; m++) { const Cell c{f.face, i + m % 4 - 1, j + m / 4 - 1}; sum += wx[m % 4] * wy[m / 4] * v[g.index(inside ? c : wrap(g.n, c))]; }
  return sum;
}
double between(const Map& m, V3 d) { return between(m.g, m.v.data(), d); }
Map halved(const Map& a) {
  Map b(a.g.level - 1);
#pragma omp parallel for
  for (int64_t p = 0; p < b.g.cells; p++) { const Cell c = b.g.cell(p); double s = 0; for (int k = 0; k < 4; k++) s += a.v[size_t(a.g.index({c.face, 2 * c.x + (k & 1), 2 * c.y + (k >> 1)}))]; b.v[size_t(p)] = float(s / 4); }
  return b;
}
Map smooth(const Map& from, double sigma) {  // on cells about as wide as the bell is
  Map a = from; double wide = R * M_PI / 2 / double(a.g.n);
  while (a.g.level > 0 && wide < .7 * sigma) a = halved(a), wide *= 2;
  const int rounds = std::max(0, int(std::lround(2 * (sigma * sigma / wide / wide - 1. / 3)))); Map b = a;
  for (int r = 0; r < rounds; r++) {
#pragma omp parallel for
    for (int64_t p = 0; p < a.g.cells; p++) { double s = 4 * a.v[size_t(p)]; for (int k = 0; k < 8; k++) s += a.v[size_t(a.g.neighbour(p, k))] * (k % 2 ? 1 : 2); b.v[size_t(p)] = float(s / 16); }
    a.v.swap(b.v); }
  return a;
}

// --- Borders of plates, today and before. The unit of time is that of Plate::turn: at 1, a plate went about a radius.
V3 turned(V3 d, V3 turn, double time) { const double l = length(turn), a = l * time; const V3 k = turn * (1 / l); return d * std::cos(a) + cross(k, d) * std::sin(a) + k * (dot(k, d) * (1 - std::cos(a))); }
constexpr double AGO[] = {0, .09, .2}, LEFT[] = {1, .45, .25};  // the times that are looked at, and the share of the height that wear has left
struct Border { double s, t, closing, real; int seed; V3 up; double steep; };  // m behind the front on the side that rides up, m along it, speed of closing, 0 to 1 how much it is a border here, way up the belt, growth of s for each m on the ground
struct Where { Border b[24]; int many = 0; double quiet = 1e9; };  // quiet: m to the nearest border that ever pushed or tore here
Where history(V3 d0) {
  const V3 side_ = unit(std::fabs(d0.z) < .7 ? cross(d0, V3{0, 0, 1}) : cross(d0, V3{1, 0, 0})), other_ = cross(d0, side_);
  static const std::vector<std::vector<Plate>> then = [] { std::vector<std::vector<Plate>> v; for (double ago : AGO) { v.push_back(plates()); for (Plate& p : v.back()) p.middle = turned(p.middle, p.turn, -ago); } return v; }();
  Where w; const auto& now = then[0]; const auto pushed = [](V3 d) { return unit(d + uneven(d, .25)); };  // a belt is too stiff for the small bends of its border
  const V3 even = pushed(d0), ea = (pushed(unit(d0 + side_ * 1.5e-3)) - even) * (1 / 1.5e-3), eb = (pushed(unit(d0 + other_ * 1.5e-3)) - even) * (1 / 1.5e-3); size_t here = 0; for (size_t k = 1; k < now.size(); k++) if (dot(even, now[k].middle) > dot(even, now[here].middle)) here = k;
  double edge = 1e9; for (int e = 0; e < 3; e++) {
    const auto& P = then[size_t(e)]; const V3 d = turned(even, now[here].turn, -AGO[e]); double score[64]; for (size_t k = 0; k < P.size(); k++) score[k] = dot(d, P[k].middle);
    for (size_t k = 0; k < P.size(); k++) { if (k == here) continue; const V3 n = P[k].middle - P[here].middle; const double away = (score[here] - score[k]) / length(n) * R; if (!e) edge = std::min(edge, away); if (std::fabs(away) > 1.4e6 || w.many == 24) continue;
      double other = -2; for (size_t q = 0; q < P.size(); q++) if (q != k && q != here) other = std::max(other, score[q]); const double real = step(-7e4, 5e4, (std::max(score[k], std::min(score[here], score[k] + 1e-9)) - other) * R); if (real <= 0) continue;
      const V3 to = unit(n - d * dot(n, d)); const double closing = dot(cross(P[here].turn - P[k].turn, d), to); if (std::fabs(closing) > .08) w.quiet = std::min(w.quiet, std::fabs(away) + 1e6 * (1 - real));
      if (std::fabs(away) > (!e && closing < 0 ? 1.3e6 : 6.6e5)) continue; const size_t a = std::min(k, here), b = std::max(k, here); const V3 axis = unit(P[b].middle - P[a].middle), mid = unit(P[a].middle + P[b].middle), side = cross(axis, mid);
      const V3 back = turned(to, now[here].turn, AGO[e]);
      const double up = here < k ? 1 : -1; w.b[w.many++] = {away * up, std::atan2(dot(d, side), dot(d, mid)) * R, closing, real * LEFT[e] * (e ? step(0, 4e4, edge) : 1), int(e * 4096 + a * 64 + b), back * -up, std::clamp(std::hypot(dot(back, ea), dot(back, eb)), .45, 2.2)}; } }
  return w;
}

// --- What the borders did at one point.
constexpr double HIGH = 1.1;  // closing faster than this, crust piles up behind the belt faster than it can spread
// A pile of beds that is pushed over a weak layer breaks into sheets, one behind the other as far apart as the pile is thick, wider toward the plain where the weak layer lies deeper.
// Each sheet has its length, bows and dies out at both ends, and the next begins beside it. It rides up along its fault and bends into one long fold on top, steep in front. Where it moved little, the fault stays below and only the fold shows.
struct Sheets { double fold = 0, ride = 0, near = 0; };  // -.5 to 1; m the beds were lifted; how close a fault is
Sheets sheets(double s, double t, int seed, double pile) {
  Sheets z; const double usual = 9e3 * pile, row = s > 0 ? s / usual : -std::log(1 - .1 * s / usual) / .1, wide = usual + .1 * std::max(0., -s); double sum = 0; const int64_t first = int64_t(std::floor(row)) - 4;
  for (int64_t j = first; j < first + 7; j++) { const double base = t / 7e4 - .5 * double(j & 1), slip = j > 0 ? 2300 * std::exp(-double(j) / 4) : j ? 1100 * std::exp(double(j) / 2.5) : 3000; const int64_t mid = int64_t(std::floor(base)); if (j < -7 || j > 22) continue;
    for (int64_t i = mid - 1; i <= mid + 2; i++) { const int id = seed + 50; const int64_t me = i * 64 + j; if (j && chance(id, me) < -.6) continue;
      const double a = ((base - double(i) - .28 * chance(id + 1, me)) * 7e4) / (4.6e4 + 2.4e4 * chance(id + 2, me)), way = 1 - a * a; if (way <= 0) continue;
      const double x = (row - double(j) - .3 * chance(id + 3, me) - .25 * a * chance(id + 4, me) - .3 * a * a * chance(id + 5, me)) * wide, size = .68 + .32 * chance(id + 6, me), moved = slip * size * std::sqrt(way), open = step(450, 1000, moved), blur = 60 + 2.6e3 * (1 - open);
      const double over = step(-blur, blur, x); z.ride += moved * (over * std::exp(-std::max(0., x) / 1.7e4) - .22 * (1 - over) * std::exp(std::min(0., x) / 5e3)); z.near = std::max(z.near, open * moved / 3000 * std::exp(-std::fabs(x) / 1.5e3));
      const double y = x / wide - .28; sum += std::pow(size * std::pow(way, .7) * std::exp(-std::pow(y / (y < 0 ? .23 : .37), 2)), 4); } }
  z.fold = 1.5 * std::pow(sum, .25) - .5; return z;
}
struct Shape { double uplift = 0, stack = 0, broken = 0, cone = 0, trough = 0, push = 0, gravel = 0, rift = 0, roof = -1e5, high = 0, swell = 0, amp = 0, fold = 0, floor = 0; V3 up{0, 0, 0}; };  // high: a plateau behind the belt; swell: how the old land bulges; amp: how tall folds are; fold: -.5 in a trough to 1 on a crest; floor: what the plates did to the sea floor
Shape shape(V3 d, const Where& w, double lands) {  // lands: share of land over some 300 km
  Shape z; const double soft = wander(d, 30, 4.5e4).x, thick = wander(d, 31, 6e4).x, pile = 1 + .15 * wander(d, 32, 1.6e5).x;
  double press[24], most = 0, folded = 0; for (int n = 0; n < w.many; n++) { const Border& q = w.b[n]; press[n] = step(.04, .55, q.closing) * q.real * std::exp(-std::pow(std::max({0., q.s - 2.5e5, -6e4 - q.s}) / 1e5, 2)); most = std::max(most, press[n]); }
  for (int n = 0; n < w.many; n++) {
    const Border& q = w.b[n]; const double t = q.t; const int seed = q.seed * 128;
    if (const double part = step(.03, .5, -q.closing) * q.real; part > 0) {  // plates part: the middle sinks along faults, hot rock lifts both shoulders. The deep side changes from stretch to stretch, and between two of them a bar of rock is left
      const double at = t / 1.1e5 + .2 * soft, on = at - std::floor(at), deep = part * (.35 + .65 * step(0, .16, on) * step(1, .84, on)) * (.75 + .25 * chance(seed, int64_t(std::floor(at)))), side = chance(seed + 1, int64_t(std::floor(at))) > 0 ? 1 : -1, half = 1.9e4 + 7e3 * chance(seed + 2, int64_t(std::floor(at))) * step(0, .3, on) * step(1, .7, on), across = side * q.s / half + .25 * soft, far = std::fabs(across);
      z.rift += part * 750 * step(.85, 1.15, far) * std::exp(-std::max(0., far - 1.1) * half / 6e4) * (across > 0 ? 1 : .55) - deep * step(1.12, .95, far) * (500 + 450 * std::clamp(across, -1., 1.)); z.broken = std::max(z.broken, part * std::exp(-std::fabs(far - 1.03) * half / 1.5e3)); z.stack += part * (700 * step(.9, 1.15, far) * std::exp(-std::max(0., far - 1.1) * half / 6e4) - 900 * step(1.12, .95, far)); }
    if (q.closing < 0 && seed < 4096 * 128) {  // new sea floor is hot and stands high, a swell of a thousand kilometres. Its middle line is cut into pieces that lie beside each other, and the cuts stay in the floor as scars
      const double at = t / 3.1e5 + .3 * chance(seed + 90, int64_t(std::floor(t / 3.1e5 + .5))), away = std::fabs(q.s - 1.1e5 * chance(seed + 91, int64_t(std::floor(at)))); z.floor += step(0, .3, -q.closing) * q.real * (2700 * std::exp(-std::pow(away / 4.6e5, 1.25)) - 700 * std::exp(-std::pow(away / 1.8e4, 2))); }
    const double b = step(.04, .55, q.closing) * q.real * step(.25, .7, press[n] / std::max(1e-9, most)) * (.3 + .85 * step(-.55, .1, wander(d, 40, 7e5).x)), all = b / std::max(.01, q.real) * std::min(1., q.real / LEFT[seed / 128 / 4096]); if (b <= 0) continue;  // where an old belt lies under a stronger one, the stronger one made the land
    // Sea floor dives under land in a narrow belt. Where two lands meet, both crumple, the wider the faster they close in.
    const double both = step(.55, .95, lands), belt = (1 + both * (.7 + 1.1 * step(.3, 1.2, q.closing))) * (1 + .65 * wander(d, 41, 4.5e5).x);
    if (seed < 4096 * 128) z.floor += b * (2300 * (.6 + .5 * wander(d, 43, 3.2e5).x) * std::exp(-std::pow((q.s - 1.75e5) / (7.5e4 * (1 + .5 * wander(d, 44, 5e5).x)), 2)) * step(3e4, 1.2e5, q.s) - 2000 * std::exp(-std::pow((q.s + 1.5e4) / 5.5e4, 2)));  // a trench, and the broad ridge that carries the islands
    double s = (q.s - 3.5e4) / belt, shift = 0, high = 1, low = 0; const int64_t k = int64_t(std::floor(t / 5e4));  // the front breaks into stretches of some 50 km; each came forward its own way, and between two of them the land is low and a river comes out
    for (int64_t i = k - 1; i <= k + 2; i++) { const double at = double(i) * 5e4 + 1.7e4 * chance(seed + 1, i), now = step(at - 1.6e4, at + 1.6e4, t); if (i == k - 1) shift = chance(seed + 2, i), high = chance(seed + 3, i); else shift += now * (chance(seed + 2, i) - shift), high += now * (chance(seed + 3, i) - high); low = std::max(low, std::exp(-std::pow((t - at) / 9.5e3, 2)) * (.65 + .35 * chance(seed + 4, i))); }
    s -= 1.1e4 / belt * shift * std::exp(-std::max(0., s) / 5e4); const double gap = low * std::exp(-std::max(0., s) / 3e4);
    // Blocks in echelon, row behind row some 35 km apart, each turned a little from the belt and overlapping the next. A wide belt has more rows, with basins between them. Highest a third of the way in.
    // Some belts fork: a branch leaves the front and dies out some hundred kilometres on.
    const double on = t / 1.5e6 + .4 * chance(seed + 92, 0) - std::floor(t / 1.5e6 + .4 * chance(seed + 92, 0)), branch = chance(seed + 93, int64_t(std::floor(t / 1.5e6 + .4 * chance(seed + 92, 0)))) > -.3 ? 3.4e5 * step(0, .75, on) : 0, stays_ = step(1, .7, on);
    const double deep = s * belt, massif = .5 + .62 * step(-.45, .45, wander(d, 45, 2.7e5).x); double sum = 0; auto profile = [](double x) { return 3150 * step(-3e4, 4.4e4, x) * std::exp(-std::pow(std::max(0., x - 4.4e4) / 5.6e4, 2)); };
    for (int64_t row = std::max<int64_t>(0, int64_t(std::floor((deep - 1.7e4) / 3.5e4)) - 1), end = row + 3; row <= end; row++) for (int64_t i = int64_t(std::floor(t / 5.4e4 - .5 * double(row % 2))) - 1, last = i + 3; i <= last; i++) {
      const int id = seed + 10; const int64_t me = i * 64 + row; const double mid = 1.7e4 + 3.5e4 * double(row) + 7e3 * chance(id + 3, me), top = std::max(profile(mid / belt), branch > 0 ? .8 * stays_ * profile((mid - branch) / belt * 1.5) : 0.) * massif * (1 + (.16 + .22 * both) * chance(id + 6, me)); if (top < 60) continue;
      const double half = 3.3e4 + 1.2e4 * chance(id, me), turn = .27 + .12 * chance(id + 1, me), dt = t - (double(i) + .5 + .5 * double(row % 2) + .22 * chance(id + 2, me)) * 5.4e4, ds = deep - mid, a = (dt * std::cos(turn) + ds * std::sin(turn)) / half; if (std::fabs(a) > 1.4) continue;
      const double c = (ds * std::cos(turn) - dt * std::sin(turn) + 5e3 * soft) / (1.05e4 + 3e3 * chance(id + 4, me)), peak = .45 * chance(id + 5, me), way = (a - peak) / (a > peak ? 1 - peak : 1 + peak);  // the outer side is a fault and steep, the other side leans
      sum += std::pow(top * (.42 + .58 * std::exp(-2.2 * way * way)) * step(1.3, .8, std::fabs(a)) * std::exp(-std::pow(std::fabs(c / (c < 0 ? .75 : 1.25)), 2.2)), 4);
      if (top > 2300 && chance(id + 7, me) > .25) { const double e = (a - peak) * half / 2.3e4, f = c * 1.05e4 / 1.35e4, g = e * e + f * f; if (g < 6) z.roof = std::max(z.roof, top * b + 500 - 2600 * g + 500 * soft); } }  // a body of granite
    const double row = std::pow(sum, .25) * (1 - .8 * gap) * (.9 + .1 * high);
    const Sheets rows = sheets(s + 2.5e3 * soft, t, seed, pile);
    if (seed < 4096 * 128) for (int64_t i = int64_t(std::floor(t / 7e4)) - 1, last = i + 2; i <= last; i++) {  // a volcano, where the plate that dives is deep enough to melt
      const double r = std::hypot(t - (double(i) + .5 + .3 * chance(seed + 80, i)) * 7e4, (s - 1.45e5 - 1.4e4 * chance(seed + 81, i)) * belt / q.steep) / (8.5e3 + 3e3 * chance(seed + 82, i)) * (1 + .3 * soft), top = b * (1 - .85 * both) * (2100 + 700 * chance(seed + 83, i)); if (r < 3) z.cone += top * (std::exp(-1.6 * r) - std::exp(-4.8)) * step(3, 2, r) - .28 * top * std::exp(-std::pow(r / .11, 2)); }
    const double lifted = step(-6e3, 1.4e4, s) * step(6.4e5, 5.4e5, q.s); z.uplift += b * (row + 500 * std::exp(-std::pow((s - 6e4) / 7e4, 2))) * lifted;
    z.stack += all * (4300 * std::exp(-std::pow((s - 3.2e4) / (s < 3.2e4 ? 2.6e4 : 7e4), 2)) + .8 * rows.ride) + 2.3 * b * row; z.broken = std::max(z.broken, all * rows.near);
    z.trough = std::max(z.trough, b * step(5e3, 1.4e4, s) * step(1.5e5, 1.2e5, s) * step(900, 350, row)); z.gravel += b * (s < 0 ? (.3 + .7 * low) * std::exp(s / 5e4) : 0);
    // Toward the plain the folds get lower and lie further apart, and where a fault tears the belt from side to side they end.
    double torn = 0; for (int64_t i = k - 1; i <= k + 2; i++) torn = std::max(torn, step(-.3, .5, chance(seed + 5, i)) * std::exp(-std::pow((t - double(i) * 5e4 - 1.7e4 * chance(seed + 1, i) - .25 * s) / 5e3, 2)));
    const double out = std::max(0., -s) / std::min(1., q.steep) / 8.5e4, amp = std::min(1., 1.7 * all) * step(1.9e5, 6e4, s) * std::pow(std::max(0., 1 - out), 1.6) * (1 - .8 * torn); z.push = std::max(z.push, all * step(1.9e5, 6e4, s) * step(1, .75, out)), z.amp = std::max(z.amp, amp), z.fold += amp * amp * rows.fold, folded += amp;
    z.high = std::max(z.high, q.real * step(HIGH - .2, HIGH + .2, q.closing) * step(5e4, 1.4e5, s) * step(5.8e5 + 9e4 * soft, 3.6e5, s) * (seed < 4096 * 128)); z.up = z.up + q.up * all;
  }
  z.fold /= std::max(1e-9, folded) * std::max(1e-9, z.amp);
  const double shield = step(3e5, 7e5, w.quiet), swell = wander(unit(d + wander(d, 42, 3.6e5) * (2.2e5 / R)), 33, 9e5).x;  // no belt ever stood here: where the old rock bulges, wear took all that lay on it; in the hollows between, the beds lie flat
  z.swell = shield * swell + (1 - shield) * .35 * swell + .12 * wander(d, 34, 2.2e5).x;
  z.stack += -1250 + shield * (3600 + 6500 * swell) + (1 - shield) * 1000 * swell + 420 * wander(d, 34, 2.2e5).x + 330 * thick + 150 * soft + 90 * wander(d, 39, 1.7e4).x;
  if (const double melt = wander(unit(d + wander(d, 37, 9e4) * (6e4 / R)), 35, 2.1e5).x + .3 * swell + .2 * soft + .1 * wander(d, 38, 1.6e4).x; melt > .42) z.roof = std::max(z.roof, shield * 4000 * (melt - .42) - 60);  // granite in the old shields
  if (length(z.up) > 1e-6) z.up = unit(z.up);
  return z;
}
double today(V3 d, int last) { const auto q = peri::geo::layers_at(d.x, d.y, d.z, last); return q.whole + lith::adjust(R * d.x, R * d.y, R * d.z, q.ridge); }

// Wear since: it came from above and stopped where a bed is hard enough for how far it stands out. So hard rock makes ridges, steps and the flat tops of table land, shale the low ground between them.
double worn(double h, double foot, bool granite, double relief) {
  auto stays = [&](double z) { double hard = 0; for (int k = -2; k <= 2; k++) hard += granite ? .95 : beds::at(z - foot + 18 * k).hard(); return z <= h + relief * (hard / 5 - .42); };
  double top = h + .6 * relief; while (!stays(top) && top > h - .4 * relief) top -= 12;
  double low = top, high = top + 12; for (int k = 0; k < 5; k++) { const double mid = .5 * (low + high); (stays(mid) ? low : high) = mid; } return low;
}
struct Broad { Map wide, jut, shore, open, deep, basin, isle, foot; };  // how high today's land lies over some 70 km; share of sea over 12 and 130 km; m to the sea; the sea floor over 45 and 220 km; share of land over 9 and 35 km
Broad broad() {
  // Today's land in broad strokes, on cells of 3.8 km: how high it lies over some 10 and 70 km, where the sea is, and how far it is.
  Map now(4);
#pragma omp parallel for schedule(dynamic, 1024)
  for (int64_t p = 0; p < now.g.cells; p++) now.v[size_t(p)] = float(today(to_game(now.g.middle(p)), 4));
  std::vector<char> sea(now.v.size()); { std::vector<int32_t> list; for (size_t p = 0; p < sea.size(); p++) if (now.v[p] < -1000) sea[p] = 1, list.push_back(int32_t(p)); for (size_t n = 0; n < list.size(); n++) for (int k = 0; k < 8; k++) if (const size_t q = size_t(now.g.neighbour(list[n], k)); !sea[q] && now.v[q] < 0) sea[q] = 1, list.push_back(int32_t(q)); }  // hollows on land are left for the rivers
  Map shore(4); { std::fill(shore.v.begin(), shore.v.end(), 3e5f); std::vector<int32_t> from(sea.size(), -1); std::priority_queue<std::pair<float, int32_t>, std::vector<std::pair<float, int32_t>>, std::greater<>> next;
    for (size_t p = 0; p < sea.size(); p++) if (!sea[p]) for (int k = 0; k < 8; k++) if (const size_t q = size_t(now.g.neighbour(int64_t(p), k)); sea[q] && from[q] < 0) from[q] = int32_t(q), next.push({0, int32_t(q)});
    for (size_t p = 0; p < sea.size(); p++) if (sea[p]) shore.v[p] = 0;
    while (!next.empty()) { const auto [f, p] = next.top(); next.pop(); if (f > shore.v[size_t(p)]) continue; for (int k = 0; k < 8; k++) { const size_t q = size_t(now.g.neighbour(p, k)); if (sea[q]) continue; const float far = float(length(now.g.middle(int64_t(q)) - now.g.middle(from[size_t(p)])) * R); if (far < shore.v[q] - 1) shore.v[q] = far, from[q] = from[size_t(p)], next.push({far, int32_t(q)}); } } }
  Map dry = now, open(4); for (size_t p = 0; p < sea.size(); p++) dry.v[p] = std::max(0.f, now.v[p]), open.v[p] = sea[p];
  Map wide = smooth(dry, 5.5e4); const Map jut = smooth(open, 1.2e4);
  // The broad ground falls to the sea from everywhere: only a cause may make a hollow, and those come later.
  { Map water = open; while (water.g.level > wide.g.level) water = halved(water); std::priority_queue<std::pair<float, int64_t>, std::vector<std::pair<float, int64_t>>, std::greater<>> next; std::vector<char> seen(wide.v.size()); for (int64_t p = 0; p < wide.g.cells; p++) if (water.v[size_t(p)] > .5) seen[size_t(p)] = 1, next.push({wide.v[size_t(p)], p});
    while (!next.empty()) { const int64_t p = next.top().second; next.pop(); for (int k = 0; k < 8; k++) if (const int64_t q = wide.g.neighbour(p, k); !seen[size_t(q)]) seen[size_t(q)] = 1, wide.v[size_t(q)] = std::max(wide.v[size_t(q)], wide.v[size_t(p)] + float(1.5e-4 * R * length(wide.g.middle(p) - wide.g.middle(q)))), next.push({wide.v[size_t(q)], q}); } }
  Map floor = now, land = open; for (size_t p = 0; p < sea.size(); p++) floor.v[p] = std::min(now.v[p], -200.f), land.v[p] = 1 - open.v[p];
  return {std::move(wide), jut, std::move(shore), smooth(open, 1.3e5), smooth(now, 4.5e4), smooth(floor, 2.2e5), smooth(land, 9e3), smooth(land, 3.5e4)};
}

// --- The law
struct Ground { Shape z; double base, foot, h, inland, old; bool wet; };  // base: the broad land without belts; foot: height of the foot of the quartzite; old: the ground of today; inland: m from the sea
Ground bare(V3 m, const Broad& b, double cell) {
  const V3 d = to_game(m); Ground g; const Shape& z = g.z = shape(d, history(d), 1 - between(b.open, m)); g.z.fold *= z.amp * std::clamp(1.6 - cell / 4.8e3, 0., 1.);  // cells of 8 km cannot show folds of 9 km
  g.base = 2000 * std::tanh(std::max(0., between(b.wide, m)) / 2100) * (1 + .45 * z.swell) + 2300 * z.high, g.foot = .75 * g.base + z.stack + 1250 * z.fold; return g;
}
void raise(Ground& g, V3 m, const Broad& b, int last) {
  const Shape& z = g.z; const V3 d = to_game(m); g.old = today(d, last), g.inland = between(b.shore, m), g.wet = g.old < 0 && between(b.jut, m) > .02 && g.inland < 1.2e4;
  double h = g.base + z.uplift + z.rift + 180 * z.fold + std::max(0., z.cone); h = std::max(h, 24 + 90 * step(0, 1.5e5, g.inland));
  if (!g.wet) { h = worn(h, g.foot, h < g.base + z.roof, 520 * step(0, 450, h)), g.h = std::max(1., std::min(h, 3 + .3 * g.inland)); return; }  // behind the coast of today the land may rise at 17 degrees
  // The sea floor keeps today's shelves and the feet of its islands; far from land it has the shape that the plates gave it, and islands stand on a broad base.
  const double sea = step(.78, .95, between(b.open, m)); double floor = std::min(-450., between(b.deep, m) * (1 - sea) + sea * (between(b.basin, m) + z.floor)); floor += sea * step(.002, .1, between(b.foot, m)) * std::max(0., -800 - floor);
  g.h = g.old + step(-100, -350, g.old) * std::max(step(.12, .01, between(b.isle, m)), step(-1200, -2500, g.old)) * (floor - g.old);
}

// Fields of volcanoes: along rifts, behind the border where sea floor dives, and here and there on old land. Melt comes up through cracks that open along the push, so vents stand in rows. From a vent lava runs down the ground as it lies, spreads where that is flat, and later flows lie on earlier ones.
struct Vent { V3 at; double tall, wide; }; struct Flow { int id; V3 at; double thick, wide; };
int64_t cell_of(const Grid& g, V3 m) { const FacePoint f = locate(m); auto i = [&](double a) { return std::clamp<int64_t>(int64_t((a + 1) * .5 * double(g.n)), 0, g.n - 1); }; return g.index({f.face, i(f.a), i(f.b)}); }
struct Lava { Grid g{PELAGOS, 1}; std::vector<std::vector<Vent>> vents; std::vector<std::vector<Flow>> flows; double at(V3 m, double cell) const {  // m of lava and ash on the ground
    double cones = 0, sheet = 0; const int64_t p = cell_of(g, m); int last = -1; double best = 0;
    for (const Vent& v : vents[size_t(p)]) { const double wide = std::max(v.wide, .8 * cell), r = length(m - v.at) * R / wide; if (r < 1) cones = std::max(cones, v.tall * std::pow(v.wide / wide, 2) * (std::min(1 - r, .8) - (cell < 500 && r < .2 ? .2 - r : 0))); }
    for (const Flow& f : flows[size_t(p)]) { if (f.id != last) sheet += best, best = 0, last = f.id; const double r = length(m - f.at) * R / std::max(f.wide, .8 * cell); if (r < 1) best = std::max(best, f.thick * std::sqrt(1 - r * r)); }
    return cones + sheet + best; } };
Lava lava(const Broad& b) {
  Lava l; l.vents.resize(size_t(l.g.cells)), l.flows.resize(size_t(l.g.cells)); struct Field { V3 at, along; int64_t p; }; std::vector<Field> fields; const Grid c(PELAGOS, 0);
#pragma omp parallel for schedule(dynamic, 256)
  for (int64_t p = 0; p < c.cells; p++) { const V3 m = c.middle(p); if (between(b.jut, m) > .3) continue; const double luck = .5 + .5 * chance(970, p); if (luck > .012) continue; const Where w = history(to_game(m)); double often = .0006; V3 along = unit(Grid::east(m) + Grid::north(m) * (3 * chance(971, p)));
    for (int n = 0; n < w.many; n++) { const Border& q = w.b[n]; if (q.seed >= 4096 || q.real < .5) continue; const V3 up = from_game(q.up); if (q.closing < -.2 && std::fabs(q.s) < 8e4) often = .012, along = cross(m, up); if (q.closing > .3 && q.s > 1.5e5 && q.s < 3e5) often = .008, along = up; }
    if (luck < often) {
#pragma omp critical
      fields.push_back({m, unit(along), p}); } }
  std::sort(fields.begin(), fields.end(), [](const Field& x, const Field& y) { return x.p < y.p; }); std::vector<std::vector<Vent>> vents(fields.size()); std::vector<std::vector<Flow>> flows(fields.size());
#pragma omp parallel for schedule(dynamic, 1)
  for (size_t n = 0; n < fields.size(); n++) { const Field& f = fields[n]; const V3 side = cross(f.at, f.along); const int cracks = 5 + int(3 * chance(972, f.p)), one = int(n) * 256; int me = 0; const double size = 1 + .5 * chance(973, f.p);
    auto height = [&](V3 m) { Ground g = bare(m, b, 2e3); raise(g, m, b, 4); return g.wet ? -1. : g.h; };
    for (int k = 0; k < cracks; k++) { const int64_t id = f.p * 16 + k; const double x0 = 3e4 * size * chance(974, id), y0 = 2.2e4 * size * chance(975, id), turn = .25 * chance(976, id), long_ = (1.4e4 + 9e3 * chance(977, id)) * size, age = .5 + .5 * chance(978, id);  // 1: so old that wear took most of it
      double t = -long_; for (int v = 0; t < long_ && me < 250; v++, me++) { const int64_t who = id * 64 + v; t += 3.2e3 + 2.2e3 * chance(979, who); const double tall = 230 * std::exp(.7 * chance(980, who)) * (1 - .6 * age); V3 m = unit(f.at + (f.along * (x0 + t) + side * (y0 + t * turn + 500 * chance(981, who))) * (1 / R)); if (height(m) < 0) continue;
        vents[n].push_back({m, tall, tall * (3.2 + 2.5 * age)}); if (chance(982, who) < -.1) continue;
        const double reach = 1.4e4 * std::exp(1.1 * chance(983, who)), thick = (34 + 22 * chance(984, who)) * (1 - .5 * age); double went = 0, spread = 700, now = height(m); V3 way{0, 0, 0};
        while (went < reach) { const V3 e = Grid::east(m), q = Grid::north(m); const double s = 1.6e3 / R; V3 fall = (e * (height(unit(m - e * s)) - height(unit(m + e * s))) + q * (height(unit(m - q * s)) - height(unit(m + q * s)))) * (1 / 3.2e3); const double steep = length(fall); way = way * .5 + fall * (1 / std::max(1e-4, steep)) + (e * chance(985, who * 64, int64_t(went)) + q * chance(986, who * 64, int64_t(went))) * .35; way = way * (1 / std::max(1e-6, length(way)));
          const V3 next = unit(m + way * (700 / R)); const double then = height(next); spread += .3 * (700 + 1800 * step(.03, .004, steep) - spread); if (then < 0) break; flows[n].push_back({one + me, m, thick, spread * step(-.15, .1, 1 - went / reach)}); if (then > now + 25) { flows[n].back().wide *= 1.7; break; } m = next, now = then, went += 700; } } } }
  size_t many = 0, runs = 0; auto put = [&](auto& to, auto& v) { int64_t near[9]; near[0] = cell_of(l.g, v.at); for (int k = 0; k < 8; k++) near[k + 1] = l.g.neighbour(near[0], k); std::sort(near, near + 9); for (int k = 0; k < 9; k++) if (!k || near[k] != near[k - 1]) to[size_t(near[k])].push_back(v); };  // squares of 30 km: no vent or piece of a flow is wider
  for (size_t n = 0; n < fields.size(); n++) { for (auto& v : vents[n]) put(l.vents, v), many++; for (auto& v : flows[n]) put(l.flows, v), runs++; } printf("%zu fields of volcanoes, %zu vents, %.0f km of lava flows\n", fields.size(), many, .7 * double(runs)); return l;
}

// A place keeps its ground. The land round it is lifted or lowered as a whole to meet it, and keeps its own shapes.
struct Place { V3 at; double wide, lift = 0; };  // at: in the game's axes
void lift(std::vector<Place>& places, const Broad& b) {
#pragma omp parallel for schedule(dynamic, 1)
  for (size_t n = 0; n < places.size(); n++) { Place& p = places[n]; const V3 c = from_game(p.at), e = Grid::east(c), q = Grid::north(c); double sum = 0, dry = 0; for (int k = 0; k < 24; k++) { const double a = M_PI / 4 * k, far = (p.wide + 3e3 * (1 + k / 8)) / R; const V3 m = unit(c + e * (far * std::cos(a)) + q * (far * std::sin(a))); Ground g = bare(m, b, 2e3); raise(g, m, b, 4); if (!g.wet) sum += std::max(1., g.old) - g.h, dry++; } p.lift = dry ? sum / dry : 0; }
}

void bedrock(Piece& w, const Broad& b, const Lava& flows, const std::vector<Place>& places) {
  const Grid& g = w.grid; const double cell = R * M_PI / 2 / double(g.n);
  Floats &ground = w.out("ground_before_rivers"), &uplift = w.out("uplift"), &stack = w.out("stack"), &broken = w.out("broken"), &rock = w.out("rock"), &hardness = w.out("hardness"), &bed_e = w.out("bed_e"), &bed_n = w.out("bed_n"), &bed_height = w.out("bed_height"), &bed_thickness = w.out("bed_thickness"), &crack_direction = w.out("crack_direction"), &crack_spacing = w.out("crack_spacing"), &buried = w.out("buried");
  auto round_ = [](double v, double parts) { return std::round(v * parts) / parts; };  // no finer than it is known, so that the files are small
#pragma omp parallel for schedule(dynamic, 256)
  for (int64_t k = 0; k < w.cells; k++) {
    if (w.part[size_t(k)] == NOTHING) continue; const size_t p = size_t(k);
    const V3 m = w.middle(k), d = to_game(m); Ground here = bare(m, b, cell); raise(here, m, b, g.level > 5 ? 8 : 5); const auto& [z, base, foot, h0, inland, old, wet] = here;
    double h = h0, keep = 0, sum = 0, all = 0; for (const Place& q : places) if (const double far = length(d - q.at) * R; far < q.wide + 6e4) { const double a = step(q.wide + 6e4, q.wide + 5e3, far); sum += a * a * q.lift, all += a, keep = std::max(keep, step(q.wide + 5e3, q.wide, far)); }
    const double melt = wet ? 0 : flows.at(m, cell); if (!wet) h = std::max(1., h + sum / std::max(1e-9, all) + melt); if (keep > 0 && !wet) h += keep * (std::max(1., today(d, 4)) - h);
    const double crushed = std::min(1., z.broken); ground[p] = float(round_(h, h < -300 ? 1 / 16. : g.level > 6 ? 8 : 2)), uplift[p] = float(round_(z.uplift + z.rift + 2300 * z.high + std::max(0., z.cone), 2)), stack[p] = float(h < -300 ? 0 : round_(foot, 2)), broken[p] = float(round_(crushed, 64)), bed_height[p] = ground[p] - stack[p];
    const double plain = step(260, 90, h) * step(2.2e5, 3e4, inland) * 140 - 40, fan = 2200 * z.gravel * step(900, 300, h) - 60, cover = wet ? 60 : melt > 5 ? 0 : -200 * step(.54, .64, between(b.jut, m)) + std::max({plain, fan, 400 * z.trough - 100}); const bool fill = cover > 0;  // land that juts out into the sea is still there because it is rock: waves took the clay
    const beds::Bed q = wet && h < -2500 ? beds::Bed{2, 6} : fill ? beds::Bed{7, .3} : z.cone > 25 || melt > 5 ? beds::Bed{11, 6} : h < base + z.roof ? beds::Bed{1, 12} : beds::at(h - foot);
    rock[p] = float(q.rock), hardness[p] = float(round_(q.hard() * (fill ? 1 : 1 - .55 * crushed), 255)), bed_thickness[p] = float(round_(std::log2(q.thick), 64)), crack_spacing[p] = float(round_(std::log2(q.thick * .8 * (1 - .7 * crushed)), 64)), buried[p] = float(round_(fill ? 1.5 + std::min(cover, 115.) : 1.5, 2));
    // How the beds lean, east and north: across one cell, 1 km at least.
    const V3 e = Grid::east(m), n = Grid::north(m); const double run = std::max(1e3, cell) / R; double slope[2]; for (int t = 0; t < 2; t++) slope[t] = (bare(unit(m + (t ? n : e) * run), b, cell).foot - foot) / (run * R);
    bed_e[p] = fill ? 0 : float(round_(slope[0], 512)), bed_n[p] = fill ? 0 : float(round_(slope[1], 512));
    const V3 up = from_game(z.up); crack_direction[p] = float(std::fmod(std::atan2(dot(up, n), dot(up, e)) * 57.29577951308232 + 12 * z.fold + 720, 180)); crack_direction[p] = std::round(crack_direction[p]);  // open along the push
  }
}
}  // namespace

int main(int argc, char** argv) {
  if (argc != 4 && argc != 9) return 2;
  const std::string data = argv[2]; const int level = atoi(argv[3]);
  std::vector<Place> places; { std::ifstream f(argv[1]); double x, y, z, wide; while (f >> x >> y >> z >> wide) places.push_back({unit({x, y, z}), wide}); if (places.size() < 100) { fprintf(stderr, "too few places\n"); return 1; } }
  const Broad b = broad(); clock_.say("today's land in broad strokes");
  // What the motion of the plates asks for on today's land
  { const Grid g(PELAGOS, 2); std::map<int, double> rifts, high; for (int64_t p = 0; p < g.cells; p++) { const V3 m = g.middle(p); if (between(b.jut, m) > .5) continue; const V3 d = to_game(m); const Where w = history(d); for (int n = 0; n < w.many; n++) { const Border& q = w.b[n]; if (q.seed >= 4096 || q.real < .5) continue; if (q.closing < -.25 && std::fabs(q.s) < 1.5e4) rifts[q.seed] += g.area(p) / 3e4; if (q.closing > HIGH && q.s > 1.4e5 && q.s < 3.6e5) high[q.seed] += g.area(p); } }
    int r = 0, h = 0; double long_ = 0, wide = 0; for (auto [k, l] : rifts) if (l > 2e5) r++, long_ += l; for (auto [k, a] : high) if (a > 5e10) h++, wide += a; printf("on land: %d rifts, %.0f km together; %d plateaus behind a belt, %.2f million km2\n", r, long_ / 1e3, h, wide / 1e12); }
  lift(places, b), clock_.say("the ground round the places"); const Lava flows = lava(b); clock_.say("lava");
  double land = 0, all = 0, most = -1e9, sum = 0, low = 0; std::vector<double> kinds(24);
  auto count = [&](Piece& p) { const Floats &h = p.in("ground_before_rivers"), &rock = p.in("rock"), &buried = p.in("buried"); for (int64_t k = 0; k < p.cells; k++) { if (p.part[size_t(k)] == NOTHING) continue; const double a = p.area(k), z = h[size_t(k)]; all += a; if (z <= 0) continue; land += a, sum += a * z, most = std::max(most, z), kinds[size_t(rock[size_t(k)])] += a; if (buried[size_t(k)] > 2) low += a; } };
  if (argc == 4) for (int face = 0; face < 6; face++) { Piece p(data, PELAGOS, level, {face, 0, 0}, 8 + level); bedrock(p, b, flows, places), p.keep(), count(p), clock_.say("one face of the cube"); }
  else { Piece p(data, PELAGOS, level, {atoi(argv[4]), atoll(argv[5]), atoll(argv[6])}, atoi(argv[7])); bedrock(p, b, flows, places), count(p), clock_.say("the square"); const std::string out = argv[8]; std::filesystem::create_directories(out);
    for (const std::string& name : p.outputs()) { std::ofstream f(out + "/" + name + ".f32", std::ios::binary); f.write(reinterpret_cast<const char*>(p.in(name).data()), std::streamsize(p.cells * 4)); if (!f.flush()) return 1; } }
  printf("land %.1f%%, mean %.0f m, highest %.0f m, %.0f%% of it under gravel, sand or mud\n", 100 * land / all, sum / land, most, 100 * low / land); for (size_t k = 0; k < 24; k++) if (kinds[k] > 0) printf("  rock %zu: %.1f%% of the land\n", k, 100 * kinds[k] / land);
}
