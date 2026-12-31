// The big shape of a world whose crust moves in plates, and the rock below it, before rivers. A law on pieces (world/piece.hpp); every cell is worked out by itself, so all levels and windows show the same land.
// It starts from <data>/<planet>: plates.txt, places.txt, and at level 4 the fields old_coast, old_land and old_high, broad strokes of the land that stands there; for the live Pelagos live/old_land.cpp writes them. The rest is the history of the plates:
//   1. Each border of two plates that close in on each other pushed up a belt of mountains; where they part, the land sank between two shoulders.
//   2. The plates were elsewhere before. Turned back by what they moved, they give the older borders: worn belts inside today's continents.
//   3. In a belt the pile of beds breaks into sheets that ride up on each other, each with a long fold on top (Dahlstrom 1970). They lie as far apart as the pile is thick, and that changes along the belt.
//   4. Deep below the crust breaks too. Between blocks in echelon lie troughs of gravel. Granite froze below the highest blocks, volcanoes stand some 170 km behind the border.
//   5. Land that no border ever reached is an old shield: worn down to the roots of older belts, strips of gneiss, schist and other rock on edge, and granite. Between shields and belts the beds lie nearly flat.
//   6. Coasts are the edges of blocks that broke when continents tore apart.
// The layers are a surface in space, `stack`: the height of the foot of the quartzite. Rock at any height h is beds::at(h - stack, old_rock), see state/beds.hpp.
// Writes ground_before_rivers, uplift (m the plates raised here), rock, old_rock, hardness, bed_e, bed_n, bed_thickness, crack_direction, crack_spacing, buried (m of loose gravel, sand and mud), stack, broken (rock crushed by a fault, 0 to 1), and the list volcanoes.txt: x y z, m high, m wide, age 0 to 1.
#include "bedrock.hpp"
#include <fstream>
#include <map>
#include "../state/beds.hpp"
#include "plates.hpp"
namespace cw {
using namespace drift;
namespace {
constexpr double R = RADIUS[PELAGOS];  // the only world with plates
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

int64_t cell_of(const Grid& g, V3 m) { const FacePoint f = locate(m); auto i = [&](double a) { return std::clamp<int64_t>(int64_t((a + 1) * .5 * double(g.n)), 0, g.n - 1); }; return g.index({f.face, i(f.a), i(f.b)}); }

// --- Borders of plates, today and before. The unit of time is that of Plate::turn: at 1, a plate went about a radius.
V3 turned(V3 d, V3 turn, double time) { const double l = length(turn), a = l * time; const V3 k = turn * (1 / l); return d * std::cos(a) + cross(k, d) * std::sin(a) + k * (dot(k, d) * (1 - std::cos(a))); }
constexpr int AGES = 8; constexpr double AGO[] = {0, .09, .2, .36, .56, .8, 1.1, 1.5}, LEFT[] = {1, .6, .47, .4, .35, .31, .28, .25};  // the times that are looked at, and the share of the height that wear has left
struct Border { double s, t, closing, real; int seed; V3 up; double steep, spread; };  // m behind the front on the side that rides up, m along it, speed of closing, 0 to 1 how much it is a border here, way up the belt, growth of s for each m on the ground, 0 to 1 how much new sea floor from it comes here
struct Where { Border b[40]; int many = 0; double quiet = 1e9; };  // quiet: m to the nearest border that ever pushed or tore here
// A plate that sinks bends down in bows, like a dented ball, so the front bulges toward the plate that goes down and meets in cusps. Old cold sea floor hangs steeply and gives long deep bows, young floor hardly bends and the front stays nearly straight: the size of the bows is that of the border.
double bow(double t, int seed) {
  const double size = 1.5e6 * std::exp(.95 * chance(seed * 128 + 102, 0)), deep = .07 + .17 * step(-.7, .5, chance(seed * 128 + 103, 0)), x = t / size; const int64_t i = int64_t(std::floor(x)); auto end = [&](int64_t k) { return double(k) + .42 * chance(seed * 128 + 100, k); }; const int64_t k = x < end(i) ? i - 1 : x < end(i + 1) ? i : i + 1;
  const double from = end(k), wide = (end(k + 1) - from) * size, u = 2 * (x - from) * size / wide - 1; return std::min(6e5, deep * (1 + .9 * chance(seed * 128 + 101, k)) * wide) * (1 - u * u);
}
std::vector<Plate> moving;  // today's plates
Where history(V3 d0) {
  const V3 side_ = unit(std::fabs(d0.z) < .7 ? cross(d0, V3{0, 0, 1}) : cross(d0, V3{1, 0, 0})), other_ = cross(d0, side_);
  static const std::vector<std::vector<Plate>> then = [] { std::vector<std::vector<Plate>> v; for (double ago : AGO) { v.push_back(moving); for (Plate& p : v.back()) p.middle = turned(p.middle, p.turn, -ago); } return v; }();
  Where w; const auto& now = then[0]; const auto pushed = [](V3 d) { return unit(d + uneven(d, .25)); };  // a belt is too stiff for the small bends of its border
  const V3 even = pushed(d0), ea = (pushed(unit(d0 + side_ * 1.5e-3)) - even) * (1 / 1.5e-3), eb = (pushed(unit(d0 + other_ * 1.5e-3)) - even) * (1 / 1.5e-3); size_t here = 0; for (size_t k = 1; k < now.size(); k++) if (dot(even, now[k].middle) > dot(even, now[here].middle)) here = k;
  double edge = 1e9, fades = 1; for (int e = 0; e < AGES; e++) {
    const auto& P = then[size_t(e)]; const V3 d = turned(even, now[here].turn, -AGO[e]); double score[64], mine[64], all = 0; for (size_t k = 0; k < P.size(); k++) score[k] = dot(d, P[k].middle);
    // Today's borders of a plate end where the next plate begins: there the borders of both count, so no range breaks off at a line. The older ones are those that this plate brought along.
    const double top = *std::max_element(score, score + P.size()); for (size_t k = 0; k < P.size(); k++) all += mine[k] = e ? k == here : step(-6e4, 0, (score[k] - top) * R);
    if (!e) for (size_t k = 0; k < P.size(); k++) if (k != here) edge = std::min(edge, (score[here] - score[k]) / length(P[k].middle - P[here].middle) * R);
    if (e == 1) fades = step(0, 1.4e5 * (1 + .8 * wander(d0, 72, 2.4e5).x), edge);  // an old belt was torn and worn where today's border cuts it, here more, there less
    for (size_t one = 0; one < P.size(); one++) if (mine[one] > 0) for (size_t k = 0; k < P.size(); k++) { if (k == one || (mine[k] > 0 && k < one)) continue; const size_t a = std::min(one, k), b = std::max(one, k); const double counts = (mine[a] + mine[b]) / all; const V3 n = P[b].middle - P[a].middle; const double s = (score[a] - score[b]) / length(n) * R; if (std::fabs(s) > 1.4e6 || w.many == 40) continue;
      double other = -2; for (size_t q = 0; q < P.size(); q++) if (q != a && q != b) other = std::max(other, score[q]); const double real = counts * step(-7e4, 5e4, (std::min(score[a], score[b]) - other) * R);
      const V3 to = unit(n - d * dot(n, d)); const double closing = dot(cross(P[a].turn - P[b].turn, d), to); double spread = 0; if (!e && closing < 0) { const V3 foot = unit(d + to * (s / R)); double third = -2; for (size_t q = 0; q < P.size(); q++) if (q != a && q != b) third = std::max(third, dot(foot, P[q].middle)); spread = counts * step(-7e4, 5e4, (dot(foot, P[a].middle) - third) * R); }  // sea floor drifts far from the line where it was made, also to where a third plate is nearer than that line
      if (real <= 0 && spread <= 0) continue; if (e < 3 && real > 0) w.quiet = std::min(w.quiet, std::fabs(s) + 1e6 * (1 - real * step(.04, .16, std::fabs(closing)) * (e ? step(0, 2e5, edge) : 1)));
      const V3 axis = unit(n), mid = unit(P[a].middle + P[b].middle), side = cross(axis, mid), back = turned(to, now[here].turn, AGO[e]);
      const double t = std::atan2(dot(d, side), dot(d, mid)) * R; const int seed = int(e * 4096 + a * 64 + b); const double behind = s + step(0, .3, closing) * bow(t, seed); if (e ? behind < -5e5 || behind > 6.6e5 : std::fabs(behind) > 1.3e6) continue;  // farther out nothing is left of it, and it ends softly there
      w.b[w.many++] = {behind, t, closing, real * LEFT[e] * (e ? fades * step(-5e5, -3e5, behind) * step(6.6e5, 4.4e5, behind) : 1), seed, back * -1., std::clamp(std::hypot(dot(back, ea), dot(back, eb)), .45, 2.2), spread}; } }
  return w;
}

// --- What the borders did at one point.
constexpr double HIGH = .9;  // closing faster than this, crust piles up behind the belt faster than it can spread
// A pile of beds that is pushed over a weak layer breaks into sheets, one behind the other as far apart as the pile is thick: wider toward the plain, where the weak layer lies deeper, and wider toward the core, where whole slabs of old rock ride on it.
// The beds are not equally thick along the belt, so every 70 km the sheets have another spacing and start further out or further back. Each sheet has its length, bows and dies out at both ends, and one of its neighbour's sheets takes over. It rides up along its fault and bends into one long fold on top, steep in front. Where it moved little, the fault stays below and only the fold shows.
struct Sheets { double fold = 0, ride = 0, near = 0; };  // -.5 to 1; m the beds were lifted; how close a fault is
Sheets sheets(double s0, double t, int seed, double pile) {
  Sheets z; double sum = 0; const int id = seed + 50; const int64_t mid = int64_t(std::floor(t / 7e4));
  for (int64_t i = mid - 1; i <= mid + 2; i++) { const double usual = 1e4 * pile * std::exp(.5 * chance(id + 7, i)), s = s0 + 9e3 * chance(id + 8, i), spread = s > 0 ? .14 : -.1, row = std::log(1 + spread * s / usual) / spread, wide = usual + spread * s; const int64_t first = int64_t(std::floor(row)) - 3;
    for (int64_t j = std::max<int64_t>(-16, first); j < first + 7 && j < 23; j++) { const int64_t me = i * 64 + j; if (j && chance(id, me) < -.6) continue;
      const double a = (t - (double(i) + .5 * double(j & 1) + .28 * chance(id + 1, me)) * 7e4) / (5.2e4 + 3e4 * chance(id + 2, me)), way = 1 - a * a; if (way <= 0) continue;
      const double slip = j > 0 ? 2300 * std::exp(-double(j) / 4) : j ? 1100 * std::exp(double(j) / 2.5) : 3000, size = .3 + .7 * std::pow(.5 + .5 * chance(id + 6, me), .8);  // most sheets are small, a few carry the range
      const double x = (row - double(j) - .3 * chance(id + 3, me) - .25 * a * chance(id + 4, me) - .3 * a * a * chance(id + 5, me)) * wide, moved = slip * size * std::sqrt(way), open = step(450, 1000, moved), blur = 60 + 2.6e3 * (1 - open);
      const double over = step(-blur, blur, x); z.ride += moved * (over * std::exp(-std::max(0., x) / 1.7e4) - .22 * (1 - over) * std::exp(std::min(0., x) / 5e3)); z.near = std::max(z.near, open * moved / 3000 * std::exp(-std::fabs(x) / 1.5e3));
      const double y = x / wide - .28; sum += std::pow(size * std::min(1.2, std::sqrt(usual / 1e4)) * std::pow(way, .7) * std::exp(-std::pow(y / (y < 0 ? .23 : .37), 2)), 4); } }
  z.fold = 1.5 * std::min(1., std::pow(sum, .25)) - .5; return z;
}
// The old rock under the beds: belts of mountains older than any border we know, worn to their roots. Each part of a continent came with its own direction; what was pressed there stands on edge, in strips of some 3 to 20 km that bend, pinch and swell.
struct Old { int rock = 3; double hard = .85; };
Old old_rock(V3 d) {
  static const std::vector<std::pair<V3, V3>> parts = [] { std::vector<std::pair<V3, V3>> v; for (int k = 0; k < 160; k++) v.push_back({unit(V3{chance(950, k), chance(951, k), chance(952, k)}), unit(V3{chance(953, k), chance(954, k), chance(955, k)})}); return v; }();
  const V3 e = unit(d + wander(d, 46, 4e5) * (1.6e5 / R)); size_t part = 0; for (size_t k = 1; k < parts.size(); k++) if (dot(e, parts[k].first) > dot(e, parts[part].first)) part = k;
  const V3 axis = parts[part].second; const int id = 960 + int(part) * 8; const double along = (dot(d, unit(cross(axis, parts[part].first))) * R + 6e4 * wander(d, 56, 2.5e5).x) / 1.3e5, at = std::floor(along - .5) + 1;  // faults cut across the strips and moved them
  const double slip = chance(id + 5, int64_t(at) - 1) + (chance(id + 5, int64_t(at)) - chance(id + 5, int64_t(at) - 1)) * step(-.03, .03, along - at);
  const double x = (dot(d, axis) * R + 2e5 * wander(d, 47, 4.5e5).x + 8e4 * wander(d, 48, 1.4e5).x + 2.6e4 * wander(d, 49, 4.2e4).x + 2.2e4 * slip) / 9e3; const int64_t i = int64_t(std::floor(x));
  auto kind = [&](int64_t n) { const int64_t belt = int64_t(std::floor(double(n) / 5 + .3 * chance(id, n))); const double main = chance(id + 2, belt), c = chance(id + 1, n) > .45 ? chance(id + 3, n) : main; return c < .05 ? 3 : c < .5 ? 4 : c < .66 ? 2 : c < .8 ? 5 : c < .92 ? 10 : 21; };  // gneiss, schist, dark old lava, slate, quartzite, marble
  const double edge = double(i) + .5 + .42 * chance(id + 4, i), side = x - edge; const int left = kind(i), right = kind(i + 1); return {side < 0 ? left : right, beds::HARD[left] + (beds::HARD[right] - beds::HARD[left]) * step(-.25, .25, side)};
}
struct Shape { double uplift = 0, stack = 0, arch = 0, sink = 0, broken = 0, active = 0, trough = 0, push = 0, gravel = 0, rift = 0, roof = -1e5, high = 0, swell = 0, amp = 0, fold = 0, floor = 0, apron = 0; V3 up{0, 0, 0}; Old old; };  // high: a plateau behind the belt; swell: how the old land bulges; arch: m, wide gentle arches and basins; sink: m that the load of a range pressed the land down before it; active: sea floor dives here; amp: how tall folds are; fold: -.5 in a trough to 1 on a crest; floor: what the plates did to the sea floor; apron: m of what the rivers of a range laid down on the plain before it, a slope of some 300 km
Shape shape(V3 d, const Where& w, double lands) {  // lands: share of land over some 300 km
  Shape z; const double soft = wander(d, 30, 4.5e4).x, thick = wander(d, 31, 6e4).x, pile = 1 + .15 * wander(d, 32, 1.6e5).x;
  // Sea floor dives under land in a narrow belt. Where two lands meet, both crumple, the wider the faster they close in.
  const double both = step(.55, .95, lands), wider = 1 + .65 * wander(d, 41, 4.5e5).x; auto width = [&](const Border& q) { return (1 + both * (1.2 + 2.2 * step(.2, 1., q.closing))) * wider; };
  double press[40], most = 0, folded = 0, young = 0; for (int n = 0; n < w.many; n++) { const Border& q = w.b[n]; press[n] = step(.04, .55, q.closing) * q.real * std::exp(-std::pow(std::max({0., (q.s - 2.5e5) / std::max(1., width(q) / 2), -6e4 - q.s}) / 1e5, 2)); most = std::max(most, press[n]); }
  for (int n = 0; n < w.many; n++) {
    const Border& q = w.b[n]; const double t = q.t; const int seed = q.seed * 128;
    const bool now = seed < 4096 * 128; if (const double part = step(.03, .5, -q.closing) * q.real * (now ? 1 : step(-.1, .3, chance(seed + 6, 0) + .5 * wander(d, 66, 5e5).x)), open = now ? part : .3 * part; part > 0) {  // plates part: the middle sinks along faults, hot rock lifts both shoulders. Most tears of old times gave up on their way, and what they left is filled and worn: the beds show it more than the land. The deep side changes from stretch to stretch, and between two of them a bar of rock is left
      const double at = t / 1.1e5 + .2 * soft, on = at - std::floor(at), deep = part * (.35 + .65 * step(0, .16, on) * step(1, .84, on)) * (.75 + .25 * chance(seed, int64_t(std::floor(at)))), side = chance(seed + 1, int64_t(std::floor(at))) > 0 ? 1 : -1, half = (1.9e4 + 7e3 * chance(seed + 2, int64_t(std::floor(at))) * step(0, .3, on) * step(1, .7, on)) * std::exp(.55 * wander(d, 67, 2.6e5).x + .5 * chance(seed + 7, 0)), across = side * (q.s + 3.4e4 * wander(d, 74, 2.6e5).x + 1.1e4 * wander(d, 75, 7e4).x) / half + .25 * soft, far = std::fabs(across);  // a tear never runs straight
      z.rift += open * 750 * step(.85, 1.15, far) * std::exp(-std::max(0., far - 1.1) * half / 6e4) * (across > 0 ? 1 : .55) - (now ? 1 : .3) * deep * step(1.12, .95, far) * (500 + 450 * std::clamp(across, -1., 1.)); z.broken = std::max(z.broken, part * std::exp(-std::fabs(far - 1.03) * half / 1.5e3)); z.stack += part * (700 * step(.9, 1.15, far) * std::exp(-std::max(0., far - 1.1) * half / 6e4) - 900 * step(1.12, .95, far)); }
    if (q.spread > 0) {  // New sea floor is hot and stands high; it cools and sinks with the root of its age (Parsons and Sclater 1977), so the swell is broad where plates part fast. The line where they part is cut into pieces of 50 to 350 km, each moved to the side; the cuts stay in the floor as steps and troughs far beyond the line
      const double fast = step(.05, .6, -q.closing), reach = 7e5 + 5e5 * fast; auto cut = [&](int64_t i) { return (double(i) + .4 * chance(seed + 90, i)) * 1.8e5; };
      auto line = [&](int64_t i) { const double x = .5 * (cut(i) + cut(i + 1)) / 1.2e6; const int64_t k = int64_t(std::floor(x)); const double on = step(0, 1, x - double(k)); return 2.4e5 * ((1 - on) * chance(seed + 95, k) + on * chance(seed + 95, k + 1)) + 6e4 * chance(seed + 91, i); };
      auto floor_ = [&](double from) { const double away = std::fabs(q.s - from + 3e3 * soft), hill = (q.s - from) / 9e3; const int64_t k = int64_t(std::floor(hill)); const double on = step(0, 1, hill - double(k)); return 2750 * std::max(0., 1 - std::sqrt(away / reach)) - (1 - fast) * 1300 * std::exp(-std::pow(away / 1.3e4, 2)) + 260 * (1 - .6 * fast) * std::exp(-away / 5e5) * ((1 - on) * chance(seed + 96, k) + on * chance(seed + 96, k + 1)); };  // slow ones have a deep valley in the middle, and low hills run beside it for hundreds of km
      int64_t i = int64_t(std::floor(t / 1.8e5)); if (t < cut(i)) i--; else if (t >= cut(i + 1)) i++; const double before = t - cut(i), after = cut(i + 1) - t, gap = std::min(before, after), mine = .5 + .5 * step(0, 6e3, gap), here = line(i), there = line(before < after ? i - 1 : i + 1);
      young = std::max(young, step(0, .2, -q.closing) * q.spread * (mine * floor_(here) + (1 - mine) * floor_(there) - 1000 * std::min(1., std::fabs(here - there) / 6e4) * std::exp(-std::pow(gap / 8e3, 2) - std::fabs(q.s - here) / 7e5))); }
    const double b = step(.04, .55, q.closing) * q.real * step(.1, .8, (press[n] + .06) / (most + .06)) * (.55 + .5 * step(-.5, .2, wander(d, 40, 7e5).x)), all = b / std::max(.01, q.real) * std::min(1., q.real / LEFT[seed / 128 / 4096]);  // where an old belt lies under a stronger one, the stronger one made the land
    const double belt = width(q);
    // Great faults across the belt cut it every 300 km or so. Between two of them the weak layer and the pile are its own: here the front ran far out over the plain, there it hangs back, and the blocks behind it are broad or narrow, high or low.
    struct Part { double share, pitch, out, back, tall; } part[2]; { const double at = t / 3e5; int64_t g = int64_t(std::floor(at)); auto cut = [&](int64_t i) { return double(i) + .3 * chance(seed + 94, i); }; if (at < cut(g)) g--; if (at >= cut(g + 1)) g++; const double on = step(.7 * cut(g) + .3 * cut(g + 1), .3 * cut(g) + .7 * cut(g + 1), at);
      for (int i = 0; i < 2; i++) part[i] = {i ? on : 1 - on, std::exp(.5 * chance(seed + 95, g + i)), chance(seed + 96, g + i), std::exp(.55 * chance(seed + 97, g + i)), 1 + .3 * chance(seed + 98, g + i)}; }
    const double ahead = 3.4e4 * (part[0].share * part[0].out + part[1].share * part[1].out), hills = part[0].share * part[0].back + part[1].share * part[1].back;
    if (seed < 4096 * 128) z.active = std::max(z.active, step(.1, .5, q.closing) * q.real * (1 - both) * std::exp(-std::pow(std::max(0., std::fabs(q.s) - 5e4) / 1.2e5, 2))), z.high = std::max(z.high, q.real * step(HIGH - .2, HIGH + .2, q.closing) * step(5e4, 1.4e5, (q.s - 3.5e4) / std::min(2., belt) + ahead) * step(9e5 + 1.2e5 * soft, 5e5, q.s + 2.4e5 * wander(d, 68, 6e5).x + 9e4 * wander(d, 69, 2.2e5).x));
    if (b <= 0) continue; if (seed < 4096 * 128) z.floor += b * (2300 * (.6 + .5 * wander(d, 43, 3.2e5).x) * (1 + .5 * step(.15, .5, wander(d, 51, 2.2e5).x)) * std::exp(-std::pow((q.s - 1.75e5) / (7.5e4 * (1 + .5 * wander(d, 44, 5e5).x)), 2)) * step(3e4, 1.2e5, q.s) - 2000 * std::exp(-std::pow((q.s + 1.5e4) / 5.5e4, 2)));  // a trench, and the broad ridge that carries the islands
    double s = (q.s - 3.5e4) / belt, shift = 0, high = 1, low = 0; const int64_t k = int64_t(std::floor(t / 5e4));  // the front breaks into stretches of some 50 km; each came forward its own way, and between two of them the land is low and a river comes out
    for (int64_t i = k - 1; i <= k + 2; i++) { const double at = double(i) * 5e4 + 1.7e4 * chance(seed + 1, i), now = step(at - 1.6e4, at + 1.6e4, t); if (i == k - 1) shift = chance(seed + 2, i), high = chance(seed + 3, i); else shift += now * (chance(seed + 2, i) - shift), high += now * (chance(seed + 3, i) - high); low = std::max(low, std::exp(-std::pow((t - at) / 9.5e3, 2)) * (.65 + .35 * chance(seed + 4, i))); }
    s -= 1.1e4 / belt * shift * std::exp(-std::max(0., s) / 5e4);
    s += ahead * std::exp(-std::max(0., s) / 1.5e5); const double gap = low * std::exp(-std::max(0., s) / 3e4);
    // Blocks in echelon, row behind row, each turned a little from the belt and overlapping the next, on a broad swell of crust that thickened. A wide belt has more rows, with basins between them. Highest a third of the way in.
    // Some belts fork: a branch leaves the front and dies out some hundred kilometres on.
    const double on = t / 1.5e6 + .4 * chance(seed + 92, 0) - std::floor(t / 1.5e6 + .4 * chance(seed + 92, 0)), branch = chance(seed + 93, int64_t(std::floor(t / 1.5e6 + .4 * chance(seed + 92, 0)))) > -.3 ? 3.4e5 * step(0, .75, on) + 9e4 * step(0, .4, on) * wander(d, 70, 2.8e5).x : 0, stays_ = step(1, .7, on);
    const double deep = s * belt + 2.2e4 * step(2e4, 9e4, s * belt) * wander(d, 71, 1.7e5).x, massif = .5 + .62 * step(-.45, .45, wander(d, 45, 2.7e5).x); double sum = 0; auto profile = [&](double x) { return 3150 * step(-3e4, 4.4e4, x) * std::exp(-std::pow(std::max(0., x - 4.4e4) / (5.6e4 * hills), 2)); };
    auto crest = [&](double x) { return std::max(profile(x / belt), branch > 0 ? .8 * stays_ * profile((x - branch) / belt * 1.5) : 0.) * massif; };
    for (int g = 0; g < 2; g++) if (const Part& c0 = part[g]; c0.share > .02) { const double pitch = 3.5e4 * c0.pitch, longer = 5.4e4 * c0.pitch; sum += std::pow(.6 * c0.share * c0.tall * crest(deep), 4);
      for (int64_t row = std::max<int64_t>(0, int64_t(std::floor((deep - .5 * pitch) / pitch)) - 1), end = row + 3; row <= end; row++) for (int64_t i = int64_t(std::floor(t / longer - .5 * double(row % 2))) - 1, last = i + 3; i <= last; i++) {
        const int id = seed + 10; const int64_t me = i * 64 + row; const double mid = pitch * (.5 + double(row) + .3 * chance(id + 3, me)), top = c0.share * c0.tall * crest(mid) * (1 + (.16 + .22 * both) * chance(id + 6, me)); if (top < 60) continue;
        const double big = c0.pitch * std::exp(.4 * chance(id + 8, me)), half = (3.3e4 + 1.2e4 * chance(id, me)) * big, turn = .27 + .22 * chance(id + 1, me), dt = t - (double(i) + .5 + .5 * double(row % 2) + .3 * chance(id + 2, me)) * longer, ds = deep - mid, a = (dt * std::cos(turn) + ds * std::sin(turn)) / half; if (std::fabs(a) > 1.4) continue;
        const double c = (ds * std::cos(turn) - dt * std::sin(turn) + 5e3 * soft) / ((1.05e4 + 3e3 * chance(id + 4, me)) * big), peak = .45 * chance(id + 5, me), way = (a - peak) / (a > peak ? 1 - peak : 1 + peak);  // the outer side is a fault and steep, the other side leans
        sum += std::pow(top * (.42 + .58 * std::exp(-2.2 * way * way)) * step(1.3, .8, std::fabs(a)) * std::exp(-std::pow(std::fabs(c / (c < 0 ? .75 : 1.25)), 2.2)), 4);
        if (top > 2300 && chance(id + 7, me) > .25) { const double e = (a - peak) * half / 2.3e4, f = c * 1.05e4 / 1.35e4, r = e * e + f * f; if (r < 6) z.roof = std::max(z.roof, top * b + 500 - 2600 * r + 500 * soft); } } }  // a body of granite
    const double row = std::pow(sum, .25) * (1 - .8 * gap) * (.9 + .1 * high);
    const Sheets rows = sheets(s * belt + 2.5e3 * soft, t, seed, pile);
    const double lifted = step(-6e3, 1.4e4, s) * step(6.4e5, 5.4e5, q.s); z.uplift += b * (row + 500 * std::exp(-std::pow((s - 6e4) / 7e4, 2))) * lifted + b * 520 * std::exp(-std::pow(std::max(0., -s) / (5.5e4 * hills), 1.5)) * step(4e4, 0, s) * (.6 + .4 * high);  // foothills: where the pile slid easily they reach far out, elsewhere the range stands straight on the plain
    z.apron = std::max(z.apron, all * 420 * step(4e4, -2e4, s) * std::exp(std::min(0., s) / 1.7e5));
    z.stack += all * (4300 * std::exp(-std::pow((s - 3.2e4) / (s < 3.2e4 ? 2.6e4 : 7e4), 2)) + .8 * rows.ride) + 2.3 * b * row; z.broken = std::max(z.broken, all * rows.near);
    z.trough = std::max(z.trough, b * step(5e3, 1.4e4, s) * step(1.5e5, 1.1e5, s + 3e4 * thick) * step(900, 350, row)); z.sink = std::max(z.sink, all * 420 * step(2e4, -5e4, q.s) * step(-4.2e5, -9e4, q.s)); z.gravel += b * (s < 0 ? (.3 + .7 * low) * std::exp(s / 5e4) : 0);
    // Toward the plain the folds get lower and lie further apart, and where a fault tears the belt from side to side they end.
    double torn = 0; for (int64_t i = k - 1; i <= k + 2; i++) torn = std::max(torn, step(-.3, .5, chance(seed + 5, i)) * std::exp(-std::pow((t - double(i) * 5e4 - 1.7e4 * chance(seed + 1, i) - .25 * s) / 5e3, 2)));
    const double out = std::max(0., -s) / std::min(1., q.steep) / 8.5e4, amp = std::min(1., 1.7 * all) * step(1.3e5, 3.5e4, s) * std::pow(std::max(0., 1 - out), 1.6) * (1 - .8 * torn); z.push = std::max(z.push, all * step(1.9e5, 6e4, s) * step(1, .75, out)), z.amp = std::max(z.amp, amp), z.fold += amp * amp * rows.fold, folded += amp;
    z.up = z.up + q.up * all;
  }
  z.floor += young; z.fold /= std::max(1e-9, folded) * std::max(1e-9, z.amp);
  const double shield = step(3e5, 7e5, w.quiet), swell = wander(unit(d + wander(d, 42, 3.6e5) * (2.2e5 / R)), 33, 9e5).x;  // no belt ever stood here: where the old rock bulges, wear took all that lay on it; in the hollows between, the beds lie flat
  z.swell = shield * swell + (1 - shield) * .35 * swell + .12 * wander(d, 34, 2.2e5).x;
  // Crust never lies quite still: old blocks far below sag and rise a little for ever, and the beds bend with them.
  z.arch = 130 * wander(d, 60, 4.2e5).x + 85 * wander(d, 61, 2.1e5).x + 52 * wander(d, 62, 1.05e5).x + 26 * wander(d, 63, 6e4).x;
  z.stack += 4 * z.arch - 2 * z.sink - 1250 + shield * (3600 + 6500 * swell) + (1 - shield) * 1000 * swell + 420 * wander(d, 34, 2.2e5).x + 330 * thick + 150 * soft + 90 * wander(d, 39, 1.7e4).x;
  if (const double melt = wander(unit(d + wander(d, 37, 9e4) * (6e4 / R)), 35, 2.1e5).x + .3 * swell + .2 * soft + .1 * wander(d, 38, 1.6e4).x; melt > .42) z.roof = std::max(z.roof, shield * 4000 * (melt - .42) - 60);  // granite in the old shields
  // Salt lies deep under thick beds and is lighter than they are: in some basins it rose in plugs a few km wide and bent the beds up round it.
  if (const double salt = step(.15, .4, wander(d, 50, 5e5).x) * step(-.05, -.25, z.swell) * (1 - std::min(1., 3 * z.push)); salt > 0) { const V3 q = d * (R / 2.6e4); const int64_t x = int64_t(std::floor(q.x)), y = int64_t(std::floor(q.y)), c = int64_t(std::floor(q.z)); for (int k = 0; k < 27; k++) { const int64_t i = x + k % 3 - 1, j = y + k / 3 % 3 - 1, l = c + k / 9 - 1, n = j * 65536 + l; if (chance(988, i, n) > -.4) continue;
    const double wide = 3.4e3 * std::exp(.45 * chance(989, i, n)), r = length(q - V3{double(i) + .5 + .5 * chance(990, i, n), double(j) + .5 + .5 * chance(991, i, n), double(l) + .5 + .5 * chance(992, i, n)}) * 2.6e4 / wide; if (r < 3) z.stack += salt * 1900 * std::exp(-r * r) - salt * 260 * std::exp(-std::pow(r - 1.9, 2) * 3), z.uplift += salt * 70 * std::exp(-r * r); } }
  z.old = old_rock(d);
  if (length(z.up) > 1e-6) z.up = unit(z.up);
  return z;
}
// Wear since: it came from above and stopped where a bed is hard enough for how far it stands out. So hard rock makes ridges, steps and the flat tops of table land, shale the low ground between them.
double worn(double h, double foot, bool granite, double old, double relief) {  // old: hardness of the old rock under the beds
  auto stays = [&](double z) { double hard = 0; for (int k = -2; k <= 2; k++) hard += granite ? .95 : z - foot + 18 * k < beds::OLD ? old : beds::at(z - foot + 18 * k).hard(); return z <= h + relief * (hard / 5 - .42); };
  double top = h + .6 * relief; while (!stays(top) && top > h - .4 * relief) top -= 12;
  double low = top, high = top + 12; for (int k = 0; k < 5; k++) { const double mid = .5 * (low + high); (stays(mid) ? low : high) = mid; } return low;
}
struct Place { V3 at; double wide, stood, lift = 0; };  // built ground stays as it is, and the land comes to meet it: a square of a town, its middle, m round it, its height
struct Broad { Map high, coast, shore, land; std::vector<Place> places; Grid rough{PELAGOS, 0}; std::vector<std::vector<int>> close{};  // close: the places within some 60 km of each of these cells, 61 km wide
  void sort() { close.resize(size_t(rough.cells));
#pragma omp parallel for schedule(dynamic, 4096)
    for (int64_t c = 0; c < rough.cells; c++) { const V3 m = rough.middle(c); for (size_t n = 0; n < places.size(); n++) if (length(m - places[n].at) * R < places[n].wide + 1.2e5) close[size_t(c)].push_back(int(n)); } }
  const std::vector<int>& near(V3 m) const { return close[size_t(cell_of(rough, m))]; } };  // from live/old_land.cpp: how high the land lies over some 70 km; m to the coast of today, below 0 in the sea; the same without small islands and inner seas over 45 km, and over 150 km
double lands(const Broad& b, V3 m) { return step(-1.3e5, 1.3e5, between(b.land, m)); }  // share of land over some 300 km

// The shelf edge broke where continents tore apart: along the rift, and across it where the rift jumped to the side. So a coast is made of blocks, 170, 55 and 18 km wide, that sank or stayed up.
struct Coast { double land, raised; };  // m from the coast, below 0 in the sea; -1 to 1: does the block here stand up. Long after, sand and mud smoothed the shore of an old low margin: only the widest blocks show there
Coast coast(V3 m, const Broad& b, const Shape& z) {
  const double far_ = between(b.shore, m), near = step(2.4e5, 1.3e5, std::fabs(far_)); double at = far_, raised = 0; if (near <= 0) return {at, 0}; double keep = 0; for (int n : b.near(m)) { const Place& p = b.places[size_t(n)]; keep = std::max(keep, step(p.wide + 5e4, p.wide + 8e3, length(m - p.at) * R)); }
  const double fresh = std::max({step(-.1, .35, wander(m, 59, 6.5e5).x), z.active, step(500, 1300, between(b.high, m))}); double wide = 1.7e5; const V3 bent = m + (wander(m, 57, 1.1e5) * 3.6e4 + wander(m, 58, 3.4e4) * 1.2e4) * (1 / R);  // the faults are not straight lines either
  for (int o = 0; o < 3; o++, wide /= 3.1) { const double much = o ? fresh : .45 + .55 * fresh; if (much < .02) break; const V3 q = bent * (R / wide); const int64_t x = int64_t(std::floor(q.x)), y = int64_t(std::floor(q.y)), c = int64_t(std::floor(q.z)); const int id = 700 + 5 * o; double far[27], least = 1e9; V3 mid[27];
    for (int k = 0; k < 27; k++) { const int64_t i = x + k % 3 - 1, j = y + k / 3 % 3 - 1, l = c + k / 9 - 1, n = j * 65536 + l; mid[k] = {double(i) + .5 + .42 * chance(id, i, n), double(j) + .5 + .42 * chance(id + 1, i, n), double(l) + .5 + .42 * chance(id + 2, i, n)}; const V3 to = q - mid[k]; far[k] = dot(to, to), least = std::min(least, far[k]); }
    double sum = 0, all = 0, up = 0; for (int k = 0; k < 27; k++) if (const double share = std::exp((least - far[k]) * 14); share > .01) { const int64_t i = x + k % 3 - 1, n = (y + k / 3 % 3 - 1) * 65536 + c + k / 9 - 1; const double v = chance(id + 3, i, n); all += share, up += share * v, sum += share * ((o ? 0 : .5 * (between(b.shore, unit(mid[k])) - at)) + .3 * wide * v); }
    at += much * sum / all, raised += much * up / all * (o ? .5 : .3); }
  // On an old low margin the sea lies on land that falls 1 m in 240: its shore follows each gentle arch and basin. In the valleys that rivers cut when the sea stood lower lie bays, some with a bar of sand before them, and hard old rock stands out as capes.
  const double low = 1 - .5 * fresh, valley = 1 - std::fabs(wander(m + wander(m, 65, 5e4) * (1.5e4 / R), 64, 8e4).x) / .3; at += low * (240 * z.arch + 1.6e4 * (z.old.hard - .7) * step(-.1, .3, z.swell) - 3e4 * std::max(0., valley) + 7e3);
  at = far_ + near * (at - far_); return {at + keep * (between(b.coast, m) - at), raised * near * (1 - keep)};
}
// --- The law
struct Ground { Shape z; double base = 0, foot = 0, h = 0, inland = 0, raised = 0; };  // base: the broad land without belts; foot: height of the foot of the quartzite; inland: m from the coast
Ground bare(V3 m, const Broad& b, double cell) {
  Ground g; const Shape& z = g.z = shape(m, history(m), lands(b, m)); g.z.fold *= z.amp * std::clamp(1.6 - cell / 4.8e3, 0., 1.);  // cells of 8 km cannot show folds of 9 km
  const double was = 2000 * std::tanh(std::max(0., between(b.high, m)) / 2100) * (1 + .45 * z.swell); g.base = was * (.5 + .5 * step(150, 1900, was)) + (z.apron - z.sink) * step(0, 500, was) + 2300 * z.high, g.foot = .75 * g.base + z.stack + 1250 * z.fold; return g;
}
void raise(Ground& g, V3 m, const Broad& b) {
  const Shape& z = g.z; const Coast c = coast(m, b, z); const double x = -c.land + 6e5 * step(-2e5, -2.95e5, between(b.shore, m)); g.inland = c.land, g.raised = c.raised;  // the map of the shore knows 300 km; beyond them all is far
  g.base += z.arch * step(0, 1.2e5, c.land); const double belt = std::pow(step(-1.2e5, 3e4, c.land), 2) * (z.uplift + 180 * z.fold), old = z.old.hard;  // a range goes on into the sea for a while: its ridges are islands, its valleys straits
  if (x < 0) { g.h = std::max(g.base * step(0, 3.5e4 - 2.6e4 * std::clamp(2 * c.raised, -1., 1.), c.land) + z.rift * step(0, 6e4, c.land), 1 + 23 * step(0, 2e4, c.land) + 90 * step(0, 1.5e5, c.land)) + belt; }
  else {  // The shelf is what the sea covers of the land, and what rivers laid before it: 10 to 50 km where sea floor dives, 30 to 180 km where continents parted long ago, widest in great bays and where ice lay, almost none round islands and capes. Then the slope, cut by canyons, its foot of mud, and the deep sea as the plates shaped it
    double shelf = 9e4, valley = 0; if (x < 1e6) {  // a point asks the shore that lies up the slope from it: so a shelf is as wide as its coast tells, and all points of one canyon come to one place
      const V3 e = Grid::east(m), n = Grid::north(m); const double far = 3e4, here = between(b.shore, m); const V3 up = e * ((between(b.shore, unit(m + e * (far / R))) - here) / far) + n * ((between(b.shore, unit(m + n * (far / R))) - here) / far), top = unit(m + up * (std::max(0., -here) / std::max(.5, length(up)) / R));
      const double bay = std::clamp((between(b.land, top) - between(b.shore, top)) / 4.5e4, -3., .8), quiet = std::clamp(8e4 * std::exp(2.6 * wander(top, 52, 1.5e6).x + 1.4 * wander(top, 53, 5e5).x), 3e4, 2.5e5) * (1 + .6 * step(.76, .9, std::fabs(top.z))), dives = 2.2e4 * std::exp(1.2 * wander(top, 53, 5e5).x);
      const double wide = std::exp((1 - z.active) * std::log(quiet) + z.active * std::log(dives) + bay); shelf = 6e3 + wide / std::cbrt(1 + std::pow(wide / 1.75e5, 3)) * step(1.1e5, 3e4, -between(b.shore, top));  // in the middle between two coasts no way leads to a shore: there is no shelf
      if (x > .5 * shelf && x < shelf + 1.6e5) { const V3 way = top + wander(m, 55, 3e4) * (4e3 / R); for (int i = 0; i < 2; i++) valley += (i ? .4 : 1) * std::pow(std::max(0., 1 - std::fabs(wander(way, 60 + i, i ? 2.4e4 : 7e4).x) / .16), 1.5); shelf -= std::min(.45 * shelf, 2.2e4 * valley); } }
    const double deep = 4800 + 600 * wander(m, 54, 1.1e6).x + 150 * wander(m, 57, 2.6e5).x, down = .72 * step(shelf, shelf + 6.5e4, x) + .28 * (1 - std::exp(-std::max(0., x - shelf - 2e4) / 9e4));
    g.h = -1 - 130 * (1 - std::exp(-x / (.35 * shelf))) + std::min(0., -deep * down + step(shelf, shelf + 1.6e5, x) * z.floor) + belt; }
  if (g.h > 0) {  // how far a hard bed stands out: rivers cut deep only where land was lifted, in ranges and in some high table land; on quiet plains it is a low step
    const double table = step(.05, .4, wander(m, 73, 9e5).x) * step(600, 1200, g.base), deep = std::max({table, step(100, 700, z.uplift), step(500, 1500, z.high * 2300)});
    g.h = std::max(1., worn(g.h, g.foot, g.h < g.base + z.roof, old, (170 + 350 * deep) * step(0, 450, g.h))); }
}

// Fields of volcanoes: along rifts, behind the border where sea floor dives, and here and there on old land. Melt comes up through cracks that open along the push, so vents stand in rows. From a vent lava runs down the ground as it lies, spreads where that is flat, and later flows lie on earlier ones.
struct Vent { V3 at; double tall, wide; }; struct Flow { int id; V3 at; double thick, wide; };
// Where the plate that dives is deep enough to melt, single volcanoes stand at uneven distances, each with its size and age; the old ones are lower and broader. On the sea floor most of them end under water, the others are islands.
struct Volcano { V3 at; double tall, wide, old; };
std::vector<Volcano> volcanoes(const Broad& b) {
  struct Spot { double far = 1e9; V3 at; double strong; }; std::map<std::pair<int, int64_t>, Spot> spots; const Grid c(PELAGOS, 1);
#pragma omp parallel for schedule(dynamic, 1024)
  for (int64_t p = 0; p < c.cells; p++) { const V3 m = c.middle(p); const Where w = history(m); for (int n = 0; n < w.many; n++) { const Border& q = w.b[n]; if (q.seed >= 4096 || q.closing < .12 || q.real < .6 || q.s < 9e4 || q.s > 2.4e5) continue;
    for (int64_t i = int64_t(std::floor(q.t / 4.6e4)) - 1, last = i + 2; i <= last; i++) { if (chance(q.seed * 8 + 1, i) < -.35) continue; const double far = std::hypot(q.t - (double(i) + .5 + .45 * chance(q.seed * 8 + 2, i)) * 4.6e4, q.s - 1.5e5 - 2.4e4 * chance(q.seed * 8 + 3, i)); if (far > 4e4) continue;
#pragma omp critical
      { Spot& s = spots[{q.seed, i}]; if (far < s.far || (far == s.far && p < cell_of(c, s.at))) s = {far, m, step(.12, .5, q.closing)}; } } } }
  std::vector<Volcano> v; for (auto& [key, s] : spots) { const int id = key.first * 8 + 4; const int64_t i = key.second; const double old = .5 + .5 * chance(id, i), size = std::exp(.45 * chance(id + 1, i)), sea = step(5e4, -5e4, between(b.shore, s.at)), both = step(.55, .95, lands(b, s.at)); if (both > .6) continue;
    v.push_back({s.at, s.strong * (1 - both) * size * (1 - .4 * old) * (2500 + 2600 * sea), (8e3 + 8e3 * sea) * std::sqrt(size) * (1 + .6 * old), old}); }
  return v;
}
struct Lava { Grid g{PELAGOS, 1}, h{PELAGOS, 0}; std::vector<Volcano> all; std::vector<std::vector<Volcano>> cones;
  double cone(V3 m) const { double top = 0; for (const Volcano& v : cones[size_t(cell_of(h, m))]) { const V3 to = m - v.at; const double r = length(to) * R / v.wide * (1 + .25 * wander(m, 53, 1.1e4 + .4 * v.wide).x); if (r < 2.7) top += v.tall * ((std::exp(-1.5 * r) - std::exp(-4.05)) * 1.02 - .22 * (1 - v.old) * std::exp(-std::pow(r / .12, 2))); } return top; }
  std::vector<std::vector<Vent>> vents; std::vector<std::vector<Flow>> flows; double at(V3 m, double cell) const {  // m of lava and ash on the ground
    double cones = 0, sheet = 0; const int64_t p = cell_of(g, m); int last = -1; double best = 0;
    for (const Vent& v : vents[size_t(p)]) { const double wide = std::max(v.wide, .8 * cell), r = length(m - v.at) * R / wide; if (r < 1) cones = std::max(cones, v.tall * std::pow(v.wide / wide, 2) * (std::min(1 - r, .8) - (cell < 500 && r < .2 ? .2 - r : 0))); }
    for (const Flow& f : flows[size_t(p)]) { if (f.id != last) sheet += best, best = 0, last = f.id; const double r = length(m - f.at) * R / std::max(f.wide, .8 * cell); if (r < 1) best = std::max(best, f.thick * std::sqrt(1 - r * r)); }
    return cones + sheet + best; } };
Lava lava(const Broad& b) {
  Lava l; l.all = volcanoes(b), l.cones.resize(size_t(l.h.cells)); auto put = [](const Grid& g, auto& to, auto& v) { int64_t near[9]; near[0] = cell_of(g, v.at); for (int k = 0; k < 8; k++) near[k + 1] = g.neighbour(near[0], k); std::sort(near, near + 9); for (int k = 0; k < 9; k++) if (!k || near[k] != near[k - 1]) to[size_t(near[k])].push_back(v); };  // into squares of 61 and 30 km: nothing is wider
  for (auto& v : l.all) put(l.h, l.cones, v);
  l.vents.resize(size_t(l.g.cells)), l.flows.resize(size_t(l.g.cells)); struct Field { V3 at, along; int64_t p; }; std::vector<Field> fields; const Grid c(PELAGOS, 0);
#pragma omp parallel for schedule(dynamic, 256)
  for (int64_t p = 0; p < c.cells; p++) { const V3 m = c.middle(p); if (between(b.shore, m) < 1e4) continue; const double luck = .5 + .5 * chance(970, p); if (luck > .012) continue; const Where w = history(m); double often = .0006; V3 along = unit(Grid::east(m) + Grid::north(m) * (3 * chance(971, p)));
    for (int n = 0; n < w.many; n++) { const Border& q = w.b[n]; if (q.seed >= 4096 || q.real < .5) continue; const V3 up = q.up; if (q.closing < -.2 && std::fabs(q.s) < 8e4) often = .012, along = cross(m, up); if (q.closing > .3 && q.s > 1.5e5 && q.s < 3e5) often = .008, along = up; }
    if (luck < often) {
#pragma omp critical
      fields.push_back({m, unit(along), p}); } }
  std::sort(fields.begin(), fields.end(), [](const Field& x, const Field& y) { return x.p < y.p; }); std::vector<std::vector<Vent>> vents(fields.size()); std::vector<std::vector<Flow>> flows(fields.size());
#pragma omp parallel for schedule(dynamic, 1)
  for (size_t n = 0; n < fields.size(); n++) { const Field& f = fields[n]; const V3 side = cross(f.at, f.along); const int cracks = 5 + int(3 * chance(972, f.p)), one = int(n) * 256; int me = 0; const double size = 1 + .5 * chance(973, f.p);
    auto height = [&](V3 m) { Ground g = bare(m, b, 2e3); raise(g, m, b); return g.h > 0 ? g.h : -1; };
    for (int k = 0; k < cracks; k++) { const int64_t id = f.p * 16 + k; const double x0 = 3e4 * size * chance(974, id), y0 = 2.2e4 * size * chance(975, id), turn = .25 * chance(976, id), long_ = (1.4e4 + 9e3 * chance(977, id)) * size, age = .5 + .5 * chance(978, id);  // 1: so old that wear took most of it
      double t = -long_; for (int v = 0; t < long_ && me < 250; v++, me++) { const int64_t who = id * 64 + v; t += 3.2e3 + 2.2e3 * chance(979, who); const double tall = 230 * std::exp(.7 * chance(980, who)) * (1 - .6 * age); V3 m = unit(f.at + (f.along * (x0 + t) + side * (y0 + t * turn + 500 * chance(981, who))) * (1 / R)); if (height(m) < 0) continue;
        vents[n].push_back({m, tall, tall * (3.2 + 2.5 * age)}); if (chance(982, who) < -.1) continue;
        const double reach = 1.4e4 * std::exp(1.1 * chance(983, who)), thick = (34 + 22 * chance(984, who)) * (1 - .5 * age); double went = 0, spread = 700, now = height(m); V3 way{0, 0, 0};
        while (went < reach) { const V3 e = Grid::east(m), q = Grid::north(m); const double s = 1.6e3 / R; V3 fall = (e * (height(unit(m - e * s)) - height(unit(m + e * s))) + q * (height(unit(m - q * s)) - height(unit(m + q * s)))) * (1 / 3.2e3); const double steep = length(fall); way = way * .5 + fall * (1 / std::max(1e-4, steep)) + (e * chance(985, who * 64, int64_t(went)) + q * chance(986, who * 64, int64_t(went))) * .35; way = way * (1 / std::max(1e-6, length(way)));
          const V3 next = unit(m + way * (700 / R)); const double then = height(next); spread += .3 * (700 + 1800 * step(.03, .004, steep) - spread); if (then < 0) break; flows[n].push_back({one + me, m, thick, spread * step(-.15, .1, 1 - went / reach)}); if (then > now + 25) { flows[n].back().wide *= 1.7; break; } m = next, now = then, went += 700; } } } }
  size_t many = 0, runs = 0;
  for (size_t n = 0; n < fields.size(); n++) { for (auto& v : vents[n]) put(l.g, l.vents, v), many++; for (auto& v : flows[n]) put(l.g, l.flows, v), runs++; } printf("%zu volcanoes on arcs, %zu fields with %zu vents, %.0f km of lava flows\n", l.all.size(), fields.size(), many, .7 * double(runs)); return l;
}

// The land round a town rises or sinks to meet it, over some 60 km, and keeps its own shapes. Of many squares close together the nearest counts most, so each meets its own height. The deep sea keeps nothing.
void lift(Broad& b, const Lava& flows) {
#pragma omp parallel for schedule(dynamic, 1)
  for (size_t n = 0; n < b.places.size(); n++) { Place& p = b.places[n]; if (p.stood < -300) continue; Ground g = bare(p.at, b, 2e3); raise(g, p.at, b); p.lift = p.stood - g.h - flows.cone(p.at) - (g.h > 0 ? flows.at(p.at, 2e3) : 0); }
}
double lifted_at(const Broad& b, V3 m) {
  double sum = 0, all = 1e-30, most = 0; for (int n : b.near(m)) { const Place& p = b.places[size_t(n)]; const double far = std::max(0., length(m - p.at) * R - p.wide), a = step(6e4, 1e3, far), share = a * a / (far * far + 9e4); sum += share * p.lift, all += share, most = std::max(most, a); } return most * sum / all;
}

// What is the same for every piece: read once.
struct Start { Broad b; Lava flows; };
Start start(Piece& p) {
  const std::string from = p.data + "/" + NAME[p.grid.planet]; auto lines = [&](const char* name, int many) { std::vector<std::vector<double>> v; std::ifstream f(from + "/" + name); std::vector<double> l(static_cast<size_t>(many)); while (true) { for (double& x : l) f >> x; if (!f) break; v.push_back(l); } if (v.empty()) throw std::runtime_error(from + "/" + name + " is missing"); return v; };
  for (auto& l : lines("plates.txt", 6)) moving.push_back({{l[0], l[1], l[2]}, {l[3], l[4], l[5]}});
  World old(p.data, p.grid.planet, 4); auto map = [&](const char* name) { if (!old.has(name)) throw std::runtime_error(old.path(name) + " is missing"); const auto f = old.field(name); Map m(4); std::copy(f.begin(), f.end(), m.v.begin()); return m; }; const Map coast = map("old_land");
  Broad b{map("old_high"), map("old_coast"), smooth(coast, 4.5e4), smooth(coast, 1.5e5), {}}; for (auto& l : lines("places.txt", 5)) b.places.push_back({{l[0], l[1], l[2]}, l[3], l[4]});
  b.sort(); Lava flows = lava(b); lift(b, flows); std::ofstream f(from + "/volcanoes.txt"); f.precision(10); for (const Volcano& v : flows.all) f << v.at.x << ' ' << v.at.y << ' ' << v.at.z << ' ' << std::round(v.tall) << ' ' << std::round(v.wide) << ' ' << std::round(100 * v.old) / 100 << '\n';
  return {std::move(b), std::move(flows)};
}
}  // namespace

void bedrock(Piece& w, const Facts&) {
  static const Start s = start(w); const Broad& b = s.b; const Lava& flows = s.flows; const Grid& g = w.grid; const double cell = R * M_PI / 2 / double(g.n); const int fine = std::clamp(int(std::round(cell / 960)), 1, 4);
  Floats &ground = w.out("ground_before_rivers"), &uplift = w.out("uplift"), &stack = w.out("stack"), &broken = w.out("broken"), &rock = w.out("rock"), &hardness = w.out("hardness"), &bed_e = w.out("bed_e"), &bed_n = w.out("bed_n"), &bed_thickness = w.out("bed_thickness"), &old_ = w.out("old_rock"), &crack_direction = w.out("crack_direction"), &crack_spacing = w.out("crack_spacing"), &buried = w.out("buried");
  auto round_ = [](double v, double parts) { return std::round(v * parts) / parts; };  // no finer than it is known, so that the files are small
#pragma omp parallel for schedule(dynamic, 256)
  for (int64_t k = 0; k < w.cells; k++) {
    if (w.part[size_t(k)] == NOTHING) continue; const size_t p = size_t(k);
    const V3 m = w.middle(k); Ground here = bare(m, b, cell / fine); raise(here, m, b);
    // Folds lie some 10 km apart and faults are 2 km wide: a cell of 8 km that asks one point of them makes knobs and dots. So a wide cell keeps the mean of its ground, on its middle's side of the shore.
    auto bed_of = [](const Ground& a) { return a.h < a.base + a.z.roof ? beds::Bed{1, 12} : beds::at(a.h - a.foot, a.z.old.rock); }; beds::Bed most = bed_of(here); double tough = most.hard();
    double lean[2] = {0, 0};  // of the beds, east and north, across one cell, 1 km at least
    if (fine > 1) { double some = 0, h = 0, foot = 0, lifted = 0, crushed = 0, far = 0, hard = 0; int votes[16] = {}; for (int i = 0; i < fine * fine; i++) { const double x = ((i % fine + .5) / fine - .5) * cell, y = ((i / fine + .5) / fine - .5) * cell; const V3 at = unit(m + (w.east(k) * x + w.north(k) * y) * (1 / R)); Ground one = bare(at, b, cell / fine); raise(one, at, b); lean[0] += x * one.foot, lean[1] += y * one.foot, far += x * x; if ((one.h > 0) != (here.h > 0)) continue; some++, h += one.h, foot += one.foot, lifted += one.z.uplift, crushed += std::min(1., one.z.broken); const beds::Bed v = bed_of(one); hard += v.hard(); if (++votes[v.rock & 15] > votes[most.rock & 15]) most = v; }
      lean[0] /= far, lean[1] /= far; if (some) here.h = h / some, here.foot = foot / some, here.z.uplift = lifted / some, here.z.broken = crushed / some, tough = hard / some; }
    else for (int i = 0; i < 2; i++) { const double run = std::max(1e3, cell); lean[i] = (bare(unit(m + (i ? w.north(k) : w.east(k)) * (run / R)), b, cell).foot - here.foot) / run; }
    const auto& [z, base, foot, h0, inland, raised] = here;
    const double lifted = lifted_at(b, m), cone = flows.cone(m); double h = h0 + lifted + cone; const double melt = h > 0 ? flows.at(m, cell) : 0; h += melt; const bool wet = h <= 0, deep = h < -300;
    const double crushed = std::min(1., z.broken); ground[p] = float(round_(h, deep ? 1 / 16. : g.level > 6 ? 8 : 2)), uplift[p] = float(round_(z.uplift + z.rift + 2300 * z.high + cone, deep ? 1 / 16. : 2)), stack[p] = float(deep ? 0 : round_(foot + lifted, 2)), broken[p] = float(deep ? 0 : round_(crushed, 64));
    const double plain = step(260, 90, h) * step(2.2e5, 3e4, inland) * 140 - 40, fan = 2200 * z.gravel * step(900, 300, h) - 60, cover = wet ? 60 : melt > 5 || cone > 60 ? 0 : -200 * step(.08, .4, raised) * step(4e4, 1e4, std::fabs(inland)) + std::max({plain, fan, 400 * z.trough - 100}); const bool fill = cover > 0;  // where a block stands up at the sea, waves took the clay and the rock is bare
    const bool young = cone > 60 || melt > 5; const beds::Bed q = h < -2500 ? beds::Bed{2, 6} : young ? beds::Bed{11, 6} : fill ? beds::Bed{7, .3} : most;
    old_[p] = float(deep ? 0 : z.old.rock), rock[p] = float(q.rock), hardness[p] = float(round_((young || fill || h < -2500 ? q.hard() : tough) * (fill || deep ? 1 : 1 - .55 * crushed), 255)), bed_thickness[p] = float(round_(std::log2(q.thick), 64)), crack_spacing[p] = float(round_(std::log2(q.thick * .8 * (1 - .7 * (deep ? 0 : crushed))), 64)), buried[p] = float(round_(fill ? 1.5 + std::min(cover, 115.) : 1.5, 2));
    if (deep) { bed_e[p] = bed_n[p] = crack_direction[p] = 0; continue; }
    const V3 e = w.east(k), n = w.north(k); bed_e[p] = fill ? 0 : float(round_(lean[0], 512)), bed_n[p] = fill ? 0 : float(round_(lean[1], 512));
    crack_direction[p] = float(std::round(std::fmod(std::atan2(dot(z.up, n), dot(z.up, e)) * 57.29577951308232 + 12 * z.fold + 720, 180)));  // open along the push
  }
}
}  // namespace cw
