// The big shape of a world without plates, whose heat comes up through volcanoes (facts: erupts()). A law on pieces (world/piece.hpp); every cell is worked out by itself, so all levels and windows show the same land.
//   1. Hot rock rises from deep below in few places, a few of them far stronger than the rest. Each lifts a swell 1,000 to 4,000 km wide; one that died leaves a sunken middle inside a ring.
//   2. Over a strong rise the crust tears in three arms. An arm runs on toward the next rise, for thousands of km: a rift with faulted steps, high shoulders and a floor of blocks.
//   3. Between the rises the crust is pressed together: belts of long low ridges, and in few places whole blocks of the crust tilted up along one fault, the highest mountains of such a world (as on Io, Schenk and Bulmer 1998).
//      The crust between is broken into old blocks that jostle each other: ridges or cracks along their borders, long low ridges across them.
//   4. Old light crust that floats never sinks back: high plateaus with steep edges, pressed and torn in two directions (as the tesserae of Venus, Hansen 1997).
//   5. Volcanoes stand on the rises and along the rifts. Few are large: how many are wider than w falls as w^-1.8. A wide one presses the crust down and stands in its own moat. Where a store of melt ran empty its roof fell in.
//   6. Lava runs to the low ground and levels it.
// Writes ground_before_lava (m over the mean), crack_direction, uplift (m that hot rock or a push raised), plateau (0 to 1: old floating crust) and the lists volcanoes.txt: x y z, m high, m wide, m3 of lava a year; rifts.txt: line number, x y z, m wide.
#include "hot_crust.hpp"
#include <fstream>
#include <unordered_map>
#include "plates.hpp"
namespace cw {
using namespace drift;
namespace {
struct Rise { V3 at; double wide, tall, force, dead; };      // wide: m from the middle; force: 0 to 1; dead: 1 where the middle has sunk
struct Knot { V3 at; int line, k; double wide, deep, along; };  // a rift or a belt of ridges is a line of knots 40 km apart; wide: half its width; along: m from its beginning
struct Block { V3 at, east, north; double wide, tall; int id; };
struct Ring { V3 at; double wide, tall, sunk; int id; };
struct Shield { V3 at, east, north; double wide, tall, pit, lava; int id, pits; double flat, steep, arms, worn; };  // pit: m, its largest sunken roof; flat: part of its width that is a level top; steep: under 1 a dome with a steep edge, over 1 a wide low sheet; arms: how far lava ran out along cracks; worn: 0 to 1
struct Pit { V3 at, east, north; double wide, deep; int id; };
struct Peak { V3 at, east, north; double half, thick, tall; int id; };  // half: half its length

struct Hot {
  double R, high; Grid g; std::vector<Rise> rises; std::vector<std::vector<Knot>> rifts, belts;
  template <class T> struct Near { std::vector<std::vector<T>> in; };
  Near<Knot> rift, belt; Near<Block> blocks; Near<Ring> rings; Near<Shield> shields; Near<Pit> pits; Near<Peak> peaks; std::vector<Shield> all;
  static Grid coarse(Planet p) { Grid g(p, 0); g.n = 64; g.cells = 6 * 64 * 64; return g; }
  size_t cell(V3 m) const { const FacePoint f = locate(m); auto i = [&](double a) { return std::clamp<int64_t>(int64_t((a + 1) * .5 * double(g.n)), 0, g.n - 1); }; return size_t(g.index({f.face, i(f.a), i(f.b)})); }
  template <class T> void put(Near<T>& to, const T& v, double reach) { const double far = reach / R + .02; for (int64_t c = 0; c < g.cells; c++) if (dot(g.middle(c), v.at) > std::cos(std::min(3.1, far))) to.in[size_t(c)].push_back(v); }
  V3 bend(V3 d, int seed, double wide) const { return wander(d, seed, wide * RADIUS[PELAGOS] / R); }  // wide in m on this world
  double far(V3 a, V3 b) const { return std::acos(std::clamp(dot(a, b), -1., 1.)) * R; }
  static V3 any(int seed, int64_t k) { V3 v{chance(seed, k), chance(seed + 1, k), chance(seed + 2, k)}; for (int t = 1; length(v) > 1 || length(v) < .05; t++) v = {chance(seed, k, t), chance(seed + 1, k, t), chance(seed + 2, k, t)}; return unit(v); }
  static V3 heading(V3 m, double turn) { return Grid::east(m) * std::cos(turn) + Grid::north(m) * std::sin(turn); }
  V3 go(V3 m, V3 way, double metres) const { return unit(m + way * std::tan(metres / R)); }

  Hot(Planet planet, const Facts& f) : R(RADIUS[planet]), high((f.mantle - f.lava) / f.lava * 35e3), g(coarse(planet)) {  // high: m, melt from 35 km below stands no higher (Eaton and Murata 1960)
    for (auto* n : {&rift, &belt}) n->in.resize(size_t(g.cells));
    blocks.in.resize(size_t(g.cells)), rings.in.resize(size_t(g.cells)), shields.in.resize(size_t(g.cells)), pits.in.resize(size_t(g.cells)), peaks.in.resize(size_t(g.cells));
    const double globe = 4 * M_PI * R * R; const int many = int(globe / std::pow(12 * f.hot_layer, 2));  // each rise draws in the hot layer from some twelve times its depth
    for (int k = 0; k < many; k++) {  // the strongest first; the next one takes the place that is farthest from what the others draw in
      V3 best{}; double most = -1; for (int t = 0; t < 9; t++) { const V3 m = any(1000, k * 16 + t); double room = 1e9; for (auto& r : rises) room = std::min(room, far(m, r.at) / (r.wide + 6e5)); if (room > most) most = room, best = m; }
      const double force = std::pow(1 + k / 3.5, -.75) * (1 + .3 * chance(1003, k)), dead = k > 5 && chance(1004, k) > .35 ? .5 + .5 * chance(1005, k) * chance(1005, k) : 0; rises.push_back({best, 1.9e6 * std::sqrt(force) * (1 + .3 * chance(1006, k)), 3600 * force * (1 - .4 * dead), std::min(1., force), dead}); }
    // Rifts
    auto walk = [&](V3 m, V3 way, double length_, double wide, double deep, int id, bool tears, std::vector<std::vector<Knot>>& lines) {
      std::vector<Knot> line; for (int k = 0; double(k) * 4e4 < length_; k++) {
        const double u = double(k) * 4e4 / length_; line.push_back({m, int(lines.size()), k, wide * (1 - .55 * u) * (1 + .25 * bend(m, 70, 7e5).x), deep * step(1, .75, u) * (.75 + .5 * bend(m, 71, 5e5).y), double(k) * 4e4});
        bool met = false; for (auto& l : lines) for (auto& q : l) met |= k > 12 && dot(q.at, m) > std::cos(1.3e5 / R); if (met) break;
        double turn = .02 * bend(m, 72 + id % 3, 1.6e6).x + .07 * bend(m, 76, 3e5).y; V3 pull{0, 0, 0}; for (auto& r : rises) if (const double d = far(m, r.at); tears ? d > 1.2e6 && d < 7e6 : d < 3e6) pull = pull + unit(r.at - m) * (r.force / (d * 1e-6)) * (tears ? 1 : -1);
        way = way - m * dot(way, m); const V3 side = cross(m, way); turn += .022 * std::clamp(dot(pull, side), -1., 1.); way = unit(way * std::cos(turn) + side * std::sin(turn)); m = go(m, way, 4e4); way = unit(way - m * dot(way, m)); }
      lines.push_back(line); };
    for (int k = 0; k < std::min(26, many); k++) { const Rise& r = rises[size_t(k)]; const int arms = k < 12 ? 3 : 2; const double first = M_PI * chance(1010, k);
      for (int a = 0; a < arms; a++) { const int id = k * 4 + a; const double turn = first + 2 * M_PI * a / arms + .4 * chance(1011, id), size = std::pow(r.force, .4) * (1 + .4 * chance(1012, id)); const V3 way = heading(r.at, turn); walk(go(r.at, way, 5e4 + 2e4 * a), way, 1.05e7 * size * (a ? .6 : 1), 1.2e5 * size, 3200 * size, id, true, rifts); } }
    // Belts of ridges: far from the rises, round them
    for (int k = 0; k < 46; k++) { V3 best{}; double most = -1; for (int t = 0; t < 12; t++) { const V3 m = any(1020, k * 16 + t); double room = 1e9; for (auto& r : rises) room = std::min(room, far(m, r.at) / (r.wide + 4e5)); for (auto& l : belts) for (auto& q : l) room = std::min(room, far(m, q.at) / 1.3e6); if (room > most) most = room, best = m; }
      V3 from{0, 0, 0}; for (auto& r : rises) from = from + unit(r.at - best) * (r.force / std::pow(far(best, r.at) * 1e-6, 2)); const V3 way = unit(cross(best, from)); walk(best, way, 4.2e6 * std::exp(.6 * chance(1023, k)), 1.7e5 * std::exp(.5 * chance(1024, k)), 700 * std::exp(.4 * chance(1025, k)), k, false, belts); }
    for (auto& l : rifts) for (auto& q : l) put(rift, q, 7e5);
    for (auto& l : belts) for (auto& q : l) put(belt, q, 5e5);
    auto faces = [&](V3 m, double turn) { const V3 e = heading(m, turn); return std::pair{e, cross(m, e)}; };
    // Plateaus of old light crust
    for (int k = 0; k < 60; k++) { V3 best{}; double most = -1; for (int t = 0; t < 5; t++) { const V3 m = any(1030, k * 16 + t); double room = 1e9; for (auto& r : rises) room = std::min(room, far(m, r.at) / (r.wide * r.force + 3e5)); if (room > most) most = room, best = m; }
      const auto [e, n] = faces(best, M_PI * chance(1033, k)); const double size = std::pow(1 + k / 4., -.5); put(blocks, Block{best, e, n, 1.9e6 * size * (1 + .2 * chance(1034, k)), 1100 + 1300 * size, k}, 2.4e6 * size + 3e5); }
    // Rings: small hot drops that rose, spread and sank again. Most along the rifts
    for (int k = 0; k < 170; k++) { V3 m = any(1040, k); if (chance(1043, k) > -.3) { const auto& l = rifts[size_t((.5 + .5 * chance(1044, k)) * double(rifts.size() - 1))]; const Knot& q = l[size_t((.5 + .5 * chance(1045, k)) * double(l.size() - 1))]; m = go(q.at, heading(q.at, M_PI * chance(1046, k)), 3e5 * (1 + chance(1047, k))); }
      const double wide = std::min(6.5e5, 9e4 * std::pow(.5 + .5 * chance(1048, k) + .02, -.45)); put(rings, Ring{m, wide, 500 + 500 * (1 + chance(1049, k)) * std::sqrt(wide / 2e5), chance(1050, k), k}, 1.6 * wide + 5e4); }
    // Volcanoes
    auto shield = [&](V3 m, V3 along, int id, double luck, double fed, int kin) {  // luck: 0 to 1, small is a large one; kin: neighbours fed by one store of melt are mostly of one kind
      const double wide = std::min(4.2e5, 3.2e4 * std::pow(luck + .012, -1 / 1.8) * std::pow(fed, .35)), tall = std::min(high, high * 1.05 * (1 - std::exp(-wide / 1.1e5)) * (.8 + .3 * chance(1060, id))); const V3 e = unit(along - m * dot(along, m));
      Shield s{m, e, cross(m, e), wide, tall * (.85 + .25 * chance(1079, id)), wide * (.08 + .06 * chance(1061, id)) + 2e3, fed * wide, id, 1 + int(1.99 * std::fabs(chance(1061, id, 1))), 0, 1 + .2 * chance(1079, id, 1), .8 + .3 * chance(1079, id, 2), 0};
      const double kind = .5 + .5 * (chance(1078, id) > .3 ? chance(1077, id) : chance(1077, -1 - kin)), much = .5 + .5 * chance(1078, id, 1);
      if (kind < .3 && wide < 7e4) s.wide *= .6, s.tall = std::min(high, 500 + (.012 + .02 * much) * wide), s.flat = .45 + .25 * much, s.steep = .5, s.arms = 0, s.pit *= .4, s.pits = much > .5;  // stiff melt: a dome like a cake
      else if (kind < .55) s.tall *= .35 + .3 * much, s.steep = 1.5 + .5 * much, s.arms = 1.2, s.pit *= .7;  // thin melt: wide and low, with long arms
      else if (kind < .75) s.tall *= .6 + .25 * much, s.flat = .16 + .3 * much, s.pit = .92 * s.flat * wide, s.worn = .4 + .6 * much, s.pits = 1 + (much > .6);  // old: its top fell in, its foot is ragged
      all.push_back(s); put(shields, s, 2.1 * wide + 2e4); };
    int id = 0; auto luck = [&] { return .5 + .5 * chance(1062, id); };
    for (size_t k = 0; k < rises.size(); k++) { const Rise& r = rises[k]; const int n = int(8 + 60 * r.force * (1 - .5 * r.dead)); for (int i = 0; i < n; i++, id++) { const double d = r.wide * .75 * std::sqrt(.5 + .5 * chance(1063, id)) * (.7 + .3 * chance(1064, id)), a = M_PI * chance(1065, id); shield(go(r.at, heading(r.at, a), d), heading(r.at, a), id, luck(), .6 + 2.2 * r.force, int(k)); } }
    for (auto& l : rifts) for (size_t i = 2; i + 2 < l.size(); i += 2, id++) { if (chance(1066, id) < .1) continue; const V3 along = unit(l[i + 1].at - l[i].at), side = cross(l[i].at, along); shield(go(l[i].at, side, l[i].wide * 1.9 * chance(1067, id)), along, id, luck(), .5 + l[i].deep / 3000, 1000 + l[i].line * 64 + int(i / 16)); }
    for (int k = 0; k < 3000; k++, id++) { V3 m = any(1070, k / 14 * 14); m = go(m, heading(m, M_PI * chance(1074, k)), 5.5e5 * std::exp(.7 * chance(1075, k / 14)) * std::pow(.5 + .5 * chance(1076, k), k % 14 ? .8 : 0)); shield(m, heading(m, M_PI * chance(1073, k)), id, k % 14 ? .2 + .8 * luck() : .03 + .5 * luck(), .35, 100000 + k / 14); }
    double fed = 0; for (auto& s : all) fed += s.lava; for (auto& s : all) s.lava *= .6 * f.lava_per_year * globe / fed;  // the other 0.4 comes out of cracks in the plains
    // Sunken roofs, beside the volcanoes; uneven, some grown together
    for (int k = 0; k < 330; k++) { const Shield& s = all[size_t((.5 + .5 * chance(1080, k)) * double(all.size() - 1))]; const V3 m = go(s.at, heading(s.at, M_PI * chance(1081, k)), s.wide * (.7 + .8 * (1 + chance(1082, k)))); const double wide = std::min(1.1e5, 1.5e4 * std::pow(.5 + .5 * chance(1083, k) + .015, -.5)); const auto [e, n] = faces(m, M_PI * chance(1084, k)); put(pits, Pit{m, e, n, wide, 500 + 1500 * std::sqrt(wide / 1.1e5) * (1 + .4 * chance(1085, k)), k}, 2 * wide); }
    // Tilted blocks: along the pressed belts
    for (int k = 0; k < 130; k++) { const auto& l = belts[size_t((.5 + .5 * chance(1090, k)) * double(belts.size() - 1))]; const size_t i = size_t((.5 + .5 * chance(1091, k)) * double(l.size() - 2)); const V3 along = unit(l[i + 1].at - l[i].at), m = go(l[i].at, cross(l[i].at, along), 2.2e5 * chance(1092, k)); const double turn = .5 * chance(1093, k), size = std::pow(.5 + .5 * chance(1094, k) + .02, -.3); const V3 e = unit(along - m * dot(along, m)) , n = cross(m, e), a = e * std::cos(turn) + n * std::sin(turn);
      const double half = std::min(1.9e5, 5.2e4 * size * (1 + .3 * chance(1095, k))); put(peaks, Peak{m, a, cross(m, a), half, half * (.42 + .12 * chance(1096, k)), std::min(9500., 2700 * size * (1 + .35 * chance(1097, k))), k}, 2.2 * half); }
  }

  // Rows of long ridges beside each other. The skin that was bent is not equally thick everywhere: each stretch has its own spacing, and its ridges die out between those of the next. Most are low. s across, t along, in m. 0 to 1
  static double ridges(double s, double t, double apart, double long_, int seed, double steep = .5) {
    const int64_t mid = int64_t(std::floor(t / long_)); double top = 0;
    for (int64_t i = mid - 1; i <= mid + 2; i++) { const double own = apart * std::exp(.45 * chance(seed + 5, i)), across = s / own + chance(seed + 6, i); const int64_t row = int64_t(std::floor(across)); for (int64_t j = row - 1; j <= row + 2; j++) { const int64_t me = i * 4096 + j; const double a = (t / long_ - double(i) - .5 * double(j & 1) - .3 * chance(seed, me)) / (.7 + .35 * chance(seed + 1, me)), way = 1 - a * a; if (way <= 0) continue;
      const double x = across - double(j) - .3 * chance(seed + 2, me) - .3 * a * chance(seed + 3, me), w = x < 0 ? .5 * steep : .5; top = std::max(top, way * (.25 + .75 * std::pow(.5 + .5 * chance(seed + 4, me), 1.3)) * std::max(0., 1 - std::fabs(x) / w)); } }
    return top; }
  // The crust is broken into old blocks that jostle each other without ever sinking (Byrne 2021), 800 to 5,000 km wide: many small ones have long grown together. Each stands higher or lower, was pressed from its own side, and at its borders ridges were pushed up or the ground cracked open.
  struct Slab { int id = 0; double border = 1e9, tall = 0, turn = 0, clear = 0; int other = 0; V3 to{0, 0, 0}; };  // border: m to the nearest other one; clear: 0 where a third one is as near, so that what runs along a border dies out before the corner
  static V3 seat(int64_t x, int64_t y, int64_t c, int seed) { const int64_t n = y * 65536 + c; return {double(x) + .5 + .46 * chance(seed, x, n), double(y) + .5 + .46 * chance(seed + 1, x, n), double(c) + .5 + .46 * chance(seed + 2, x, n)}; }
  static int name(int64_t x, int64_t y, int64_t c) { return int((x * 73856093 ^ y * 19349663 ^ c * 83492791) & 0xffffff); }
  static int nearest(V3 q, int seed) { const int64_t x = int64_t(std::floor(q.x)), y = int64_t(std::floor(q.y)), c = int64_t(std::floor(q.z)); double least = 1e9; int id = 0; for (int k = 0; k < 27; k++) { const int64_t i = x + k % 3 - 1, j = y + k / 3 % 3 - 1, l = c + k / 9 - 1; const V3 to = q - seat(i, j, l, seed); if (const double d = dot(to, to); d < least) least = d, id = name(i, j, l); } return id; }
  Slab slab(V3 m) const {
    static thread_local std::unordered_map<int64_t, int> grown;
    const double wide = 9.5e5; const V3 q = m * (R / wide); const int64_t x = int64_t(std::floor(q.x)), y = int64_t(std::floor(q.y)), c = int64_t(std::floor(q.z)); double far_[27], least = 1e9; V3 mid[27]; int id[27];
    for (int k = 0; k < 27; k++) { const int64_t i = x + k % 3 - 1, j = y + k / 3 % 3 - 1, l = c + k / 9 - 1; mid[k] = seat(i, j, l, 1130); const int own = name(i, j, l); const int64_t key = ((i + 4096) << 26) + ((j + 4096) << 13) + l + 4096; auto it = grown.find(key); if (it == grown.end()) it = grown.emplace(key, chance(1133, own) > .1 ? own : nearest(mid[k] * (wide / 3.4e6), 1126) + (1 << 24)).first; id[k] = it->second; const V3 to = q - mid[k]; far_[k] = dot(to, to); least = std::min(least, far_[k]); }
    // Each block is the sum of its cells, so its outline has no corners
    int who[27], n = 0; double sum[27] = {}, all = 0; V3 heart[27] = {}; Slab s;
    for (int k = 0; k < 27; k++) { const double share = std::exp((least - far_[k]) * 5), sharp = std::exp((least - far_[k]) * 9); all += sharp, s.tall += sharp * chance(1135, id[k]); int g = 0; while (g < n && who[g] != id[k]) g++; if (g == n) who[n++] = id[k]; sum[g] += share, heart[g] = heart[g] + mid[k] * share; }
    int own = 0, next = -1; for (int g = 1; g < n; g++) if (sum[g] > sum[own]) own = g;
    for (int g = 0; g < n; g++) if (g != own && (next < 0 || sum[g] > sum[next])) next = g;
    double third = 1e-9; for (int g = 0; g < n; g++) if (g != own && g != next) third = std::max(third, sum[g]);
    s.id = who[own], s.turn = M_PI * chance(1134, s.id);
    if (next >= 0) { const V3 to = heart[next] * (1 / sum[next]) - heart[own] * (1 / sum[own]); s.other = who[next], s.to = unit(to), s.border = std::log(sum[own] / sum[next]) / (10 * length(to)) * wide, s.clear = step(.03, .3, std::log(sum[next] / third) / 5); }
    s.tall /= all; return s; }
  struct Along { double s = 1e9, t = 0, wide = 1, deep = 0; int line = -1; V3 way{0, 0, 0}; };
  // The nearest point of each line near m, best first
  void lines(const Near<Knot>& from, const std::vector<std::vector<Knot>>& lines_, V3 m, std::vector<Along>& out) const {
    out.clear(); const Knot* best = nullptr; double least = 1e9; auto close = [&] { if (!best) return; const auto& l = lines_[size_t(best->line)]; const size_t k = size_t(best->k); Along a; double d2 = 1e30;
        for (size_t i = k ? k - 1 : 0; i < std::min(l.size() - 1, k + 1); i++) { const V3 p = l[i].at, q = l[i + 1].at - p; const double u = std::clamp(dot(m - p, q) / dot(q, q), 0., 1.); const V3 to = m - (p + q * u); if (const double e = dot(to, to); e < d2) { d2 = e; const V3 way = unit(q); a = {std::sqrt(e) * R * (dot(cross(p, way), to) > 0 ? 1 : -1), l[i].along + u * 4e4, l[i].wide + u * (l[i + 1].wide - l[i].wide), l[i].deep + u * (l[i + 1].deep - l[i].deep), best->line, way}; } }
        if (d2 < 1e29) out.push_back(a);
        best = nullptr, least = 1e9; };
    int now = -1; for (const Knot& q : from.in[cell(m)]) { if (q.line != now) close(), now = q.line; const V3 to = q.at - m; if (const double d = dot(to, to); d < least) least = d, best = &q; } close(); }

  struct Shape { double h = 0, uplift = 0, plateau = 0; V3 crack{0, 0, 0}; };
  Shape at(V3 m0) const {
    Shape z; const V3 fine = bend(m0, 21, 5.5e4) * 1.1e4 + bend(m0, 22, 1.9e4) * 4e3, broad = bend(m0, 23, 6e5) * 1.1e5 + bend(m0, 24, 1.8e5) * 3.6e4 + fine; const V3 m = unit(m0 + broad * (1 / R)), near = unit(m0 + fine * (1 / R));
    // Rises, and the plains between them
    double lift = 0, ring = 0; const Rise* first = nullptr; double most = 0, second = 0; for (const Rise& r : rises) { const double d = far(m, r.at) / r.wide; if (d > 3) continue; const double pull = r.force * std::exp(-d * d * .5); if (pull > most) second = most, most = pull, first = &r; else second = std::max(second, pull);
      lift += r.tall * (std::exp(-1.6 * d * d) * (1 - 1.35 * r.dead * std::exp(-4 * d * d)) + .25 * std::exp(-.5 * d * d)); ring = std::max(ring, r.dead * std::exp(-std::pow((d - .62) / .13, 2))); }
    double h = lift + 750 * bend(m, 25, 3.2e6).x + 520 * bend(m, 26, 1.3e6).x + 260 * bend(m, 27, 4.8e5).x - 350; z.uplift = lift;
    // Long low ridges run round the rises, where the swell pushes the crust outward
    double rough = 0; if (first) { const V3 out = m - first->at; const double d = far(m, first->at) + 9e4 * bend(m0, 42, 3.8e5).x, a = std::atan2(dot(out, Grid::north(first->at)), dot(out, Grid::east(first->at))), hold = step(0, .12, most - second); rough = hold * step(.35, .8, d / first->wide) * step(-.1, .3, bend(m0, 43, 6e5).x) * ridges(d, a * first->wide * 1.1, 6e4, 2.2e5, 1100, .3); z.crack = unit(cross(near, out)); h += ring * 900 * (.35 + .65 * ridges(d, a * first->wide * .65, 3.4e4, 2.6e5, 1110)); }
    static thread_local std::vector<Along> found;
    // Belts of ridges
    double squeezed = 0; lines(belt, belts, near, found); for (const Along& a : found) { const double x = a.s / a.wide; if (std::fabs(x) > 1.9) continue; const double in = std::exp(-1.4 * std::pow(x, 4)) * step(0, 3e5, a.t); const auto& l = belts[size_t(a.line)]; const double end = step(0, 3e5, l.back().along - a.t), b = in * end; if (b < .01) continue; squeezed = std::max(squeezed, b); h += a.deep * b * (.45 + 1.3 * ridges(a.s + 6e3 * fine.x * 1e-4, a.t, 2.7e4, 2.1e5, 1120 + a.line * 8, .35)); z.crack = a.way; }
    // Old blocks. Between two that were pressed together runs a belt of ridges, between two that parted a bundle of cracks; most borders are only a step
    const V3 loose = unit(m0 + (bend(m0, 51, 1.1e6) * 2e5 + bend(m0, 47, 4e5) * 1.2e5 + bend(m0, 48, 1.2e5) * 3.6e4 + fine) * (1 / R)); const Slab b0 = slab(loose); const int pair = b0.id ^ b0.other; const double kept = step(-.25, .25, bend(m0, 50, 1.9e6).x + .3 * bend(m0, 49, 7e5).z), met = b0.border < 1e8 ? kept * b0.clear * chance(1136, pair) : 0, reach = 6e4 * std::exp(.5 * chance(1137, pair)), beside = std::exp(-std::pow(b0.border / reach, 2)); const V3 across = b0.to * (b0.id < b0.other ? 1 : -1); const double hold_ = b0.id < b0.other ? b0.border : -b0.border;
    h += 420 * b0.tall; const V3 line = unit(cross(near, across));
    auto along = [&](double s, double apart, double long_, int seed, double steep) { double top = 0, all = 0; for (int i = 0; i < 3; i++) { const double way = i == 0 ? line.x : i == 1 ? line.y : line.z, at = i == 0 ? loose.x : i == 1 ? loose.y : loose.z, w = std::pow(way, 6); if (w > .002) top += w * ridges(s, at * R, apart, long_, seed + i * 8, steep); all += w; } return top / all; };  // ridges beside a line that turns: their places along it are read on the axis it runs with
    const V3 own = heading(V3{.36, .48, .8}, b0.turn), other_ = cross(V3{.36, .48, .8}, own); const double u0 = dot(loose, own) * R, v0 = dot(loose, other_) * R;
    const double wrinkled = step(-.1, .5, bend(m0, 49, 7e5).x + .5 * chance(1138, b0.id)) * step(0, 5e4, b0.border), grain = ridges(u0, v0, 4.2e4, 2.6e5, 1140, .3) * wrinkled;
    if (met > .3) h += 1100 * (met - .3) * beside * (.3 + 1.2 * along(hold_, 2.2e4, 1.7e5, 5000, .4)); else if (met < -.4) h -= -1500 * (met + .4) * beside * along(hold_ + 4e3 * fine.y * 1e-4, 1.7e4, 2.1e5, 5030, .8);
    if (beside > .5) z.crack = line; else if (wrinkled > .3) z.crack = other_;
    // Lava ran to the low ground and levelled it: what lies deep is flat, and only the tops of the old ground stand out of it
    const double level = -520 + 130 * bend(m, 28, 2.2e6).y; h += 120 * rough + 210 * grain; if (h < level + 500) { const double x = (h - level) / 500; h = level + 500 * (x < -1 ? .16 * (x + 1) : .25 * (x + 1) * (x + 1) + .16 * std::min(0., x + 1)); }
    // Plateaus
    for (const Block& b : blocks.in[cell(m0)]) { const V3 to = m - b.at; const double x = dot(to, b.east) * R, y = dot(to, b.north) * R, r = [&] { double least = 9; for (int i = 0; i < 5; i++) { const double u = x / b.wide - .55 * chance(1035, b.id, i), v = y / b.wide - .42 * chance(1036, b.id, i), size = .42 + .16 * chance(1037, b.id, i), turn = M_PI * chance(1038, b.id, i); least = std::min(least, 1 + std::hypot(u * std::cos(turn) + v * std::sin(turn), 1.7 * (v * std::cos(turn) - u * std::sin(turn))) - size); } return least; }(), calm = (1 - r) * b.wide + 1.2e5 * bend(m0, 29, 3.2e5).z, inside = (1 - r + .3 * bend(m0, 29, 3.2e5).z + .16 * bend(m0, 44, 1.1e5).z + .06 * bend(m0, 46, 4.5e4).z) * b.wide; if (inside < -9e4) continue; const double up = step(-3e4, 9e4, inside) * (1 - .6 * step(.25, .5, bend(m0, 30, 2.6e5).x) * step(3e5, 0, inside)); if (up <= 0) continue; const int s = 1200 + b.id * 12; const V3 q = near - b.at; const double u = dot(q, b.east) * R, v = dot(q, b.north) * R, w = .6 * u + .8 * v, edge = std::exp(-std::max(0., inside) / 1.3e5);
      const double folds = ridges(calm, u - v, 2.4e4, 1.9e5, s, .5), one = ridges(u, v, 3.6e4, 2.6e5, s + 5, .3), two = ridges(w, .8 * u - .6 * v, 1.9e4, 1.2e5, s + 10, .4), pan = step(.12, .4, bend(m0, 30, 2.6e5).x);
      const double top = b.tall * (.8 + .3 * edge) + 500 * bend(m0, 31, 3.4e5).x + (1 - .85 * pan) * (edge * 1100 * folds + (1 - .6 * edge) * (850 * one - 620 * two)) - pan * 420; h += up * (std::max(0., top - .35 * h)); z.plateau = std::max(z.plateau, up); z.uplift += up * b.tall; if (up > .5) z.crack = b.north; }
    // Rings
    for (const Ring& c : rings.in[cell(m0)]) { const V3 to = m - c.at; const double d = length(to) * R / c.wide * (1 + .16 * bend(m0, 32, .8 * c.wide + 5e4).x); if (d > 1.6) continue; const double a = std::atan2(dot(to, Grid::north(c.at)), dot(to, Grid::east(c.at))), part = .45 + .55 * step(-.5, .4, bend(m0, 33, 1.1 * c.wide).y), gone = 1 - .75 * z.plateau;
      const double rim = std::exp(-std::pow((d - .86) / .13, 2)), moat = std::exp(-std::pow((d - 1.14) / .12, 2)), middle = step(.85, .45, d); h += gone * (c.tall * part * (rim * (.45 + .8 * ridges((d - .4) * c.wide, a * c.wide, 1.5e4 + .05 * c.wide, .9 * c.wide, 1500 + c.id * 6, .5)) - .55 * moat) + (c.sunk > 0 ? -.75 * c.sunk : -.6 * c.sunk) * c.tall * middle); if (rim > .4) z.crack = unit(cross(near, to)); }
    // Rifts: hot rock lifts the shoulders. In stretches some 170 km long one side drops deeper; the deep side changes from one to the next
    double floor = 0, shoulder = 0; lines(rift, rifts, near, found); for (const Along& a : found) { const auto& l = rifts[size_t(a.line)]; const double end = step(0, 5e5, l.back().along - a.t) * step(0, 1.6e5, a.t), at = a.t / 1.7e5; if (std::fabs(a.s) > 5 * a.wide + 1e5 || end <= 0) continue; const int64_t k = int64_t(std::floor(at)); const int s = 2600 + a.line; double side = 0, half = 0; for (int i = 0; i < 2; i++) { const double w = i ? step(.72, 1, at - double(k)) : step(1, .72, at - double(k)); side += w * chance(s, k + i), half += w * (1 + .3 * chance(s + 200, k + i)); }
      // Not one trench but a bundle: the crust gave way along many faults side by side, each some 100 to 300 km long. A main trough wanders from one side of the bundle to the other; where much lava came it is filled again
      double full = 0, off = 0, broad_ = 0; for (int i = 0; i < 2; i++) { const double w = i ? step(.6, 1, at - double(k)) : step(1, .6, at - double(k)); full += w * step(.25, .75, chance(s + 600, k + i)), off += w * chance(s + 800, k + i), broad_ += w * chance(s + 1000, k + i); }
      const double wide = a.wide * half * 1.35, x = a.s / wide, d = std::fabs(x), y = (x - .42 * off - .12 * bend(m0, 34, 2.6e5).x) / (.4 + .12 * broad_), lean = 1 + .4 * std::clamp(side * y * 1.6, -1., 1.), sharp = .03 + 1.6e3 / a.wide; double drop = 0; for (int i = 0; i < 3; i++) { const double where = .98 - .26 * i + .13 * bend(m0, 35 + i, 1.3e5).x; drop += (i ? .27 : .46) * step(where + sharp, where - sharp, std::fabs(y)); }
      const double open = end * a.deep * (1 - .8 * full), splay = ridges(a.s, a.t, 2.6e4, 2.4e5, 3000 + a.line * 6, .3) * step(1.25, .7, d), deep = open * lean * drop * (1 - .25 * splay) + .2 * end * a.deep * splay * (1 - drop);
      if (d < 1.1) z.crack = a.way;
      floor = std::max(floor, deep); const double lean_ = 1 + .45 * side * (x > 0 ? 1 : -1); shoulder = std::max(shoulder, end * .3 * a.deep * lean_ * std::exp(-std::pow(d / 1.7, 2)) * (.75 + .5 * bend(m0, 45, 3e5).x)); }
    h += shoulder - floor;
    // Volcanoes
    double sum = 0, moat = 0, hole = 0; for (const Shield& s : shields.in[cell(m0)]) { const V3 to = near - s.at; const double x = dot(to, s.east) * R / s.wide, y = dot(to, s.north) * R / s.wide, r0 = std::hypot(x, y); if (r0 > 2) continue; double arms = 0; if (s.arms > 0) for (int i = 0; i < 5; i++) { const double way = i < 2 ? M_PI * i + .4 * chance(1064, s.id, i) : M_PI * chance(1064, s.id, i), c = std::max(0., (x * std::cos(way) + y * std::sin(way)) / (r0 + 1e-9)); arms = std::max(arms, (i < 2 ? .6 + .4 * chance(1068, s.id, i) : .9 * chance(1068, s.id, i)) * c * c * c * c * c * c); }
      const double r = r0 / (1 - .14 * s.arms + .4 * s.arms * arms) * (1 + (.04 + .07 * s.arms + .1 * s.worn) * bend(m0, 37, .5 * s.wide + 8e3).x + (.02 + .02 * s.arms + .1 * s.worn) * bend(m0, 52, .16 * s.wide + 4e3).y), up = std::min(1., std::max(0., 1 - r) / (1 - s.flat));
      const double cliff = s.wide > 1.5e5 && chance(1069, s.id) > -.2 ? .16 * step(.93, .87, r) * step(-.4, .3, bend(m0, 38, .8 * s.wide).x) : 0, side = .62 * std::pow(up, 1.25 * s.steep) + .38 * std::pow(up, 3 * s.steep); double pit = 0; for (int i = 0; i < s.pits; i++) { const double off = i ? 1.1 * s.pit : .35 * std::max(0., s.pit - s.flat * s.wide), px = off * chance(1071, s.id, i), py = off * chance(1072, s.id, i), size = s.pit * (i ? .35 + .2 * chance(1072, s.id, i + 8) : 1), d = std::hypot(x * s.wide - px, y * s.wide - py) / size * (1 + .1 * bend(m0, 53, .6 * s.pit + 3e3).x); pit = std::max(pit, (i ? .11 : .075 + .16 * (s.worn > 0)) * step(1.06, .9, d)); }
      sum += std::pow(s.tall * (side * (1 - cliff) + cliff), 3); hole = std::max(hole, s.tall * pit), moat = std::max(moat, .11 * s.tall * step(4e4, 1.3e5, s.wide) * std::exp(-std::pow((r - 1.13) / .16, 2))); }
    h += std::cbrt(sum) - hole - moat;
    // Tilted blocks: one long steep face, behind it a slope with hollows
    for (const Peak& p : peaks.in[cell(m0)]) { const V3 to = near - p.at; const double x = dot(to, p.east) * R / p.half, y = dot(to, p.north) * R / p.thick + .22 * bend(m0, 39, 6e4).x, way = 1 - x * x * (1 + .3 * bend(m0, 40, 5e4).y); if (way <= 0 || y < -.4 || y > 1.7) continue; const double face = step(-.13, .1, y), back = std::pow(std::max(0., 1 - std::max(0., y - .1) / 1.6), 1.35), cut = 1 - .5 * ridges(x * p.half, y * p.thick, 1.6e4, 6e4, 3400 + p.id * 6, .8) * step(.1, .7, y); h += p.tall * std::pow(way, .6) * face * back * cut; z.uplift += p.tall * way * face * back; }
    // Sunken roofs
    for (const Pit& p : pits.in[cell(m0)]) { const V3 to = near - p.at; const double x = dot(to, p.east) * R / p.wide, y = dot(to, p.north) * R / p.wide; double in = 0; for (int i = 0; i < 3; i++) { const double d = std::hypot(x - .8 * (i - 1) * (1 + .3 * chance(1086, p.id, i)), 1.15 * y - .3 * chance(1087, p.id, i)) / (i == 1 ? .8 : .52 + .2 * chance(1088, p.id, i)) * (1 + .12 * bend(m0, 41, .4 * p.wide + 5e3).x); in = std::max(in, (i == 1 ? 1. : .7) * step(1.05, .9, d)); } h -= p.deep * in; }
    z.h = h; return z;
  }
};
}  // namespace

void hot_crust(Piece& w, const Facts& f) {
  static const Hot hot(w.grid.planet, f); Floats &ground = w.out("ground_before_lava"), &uplift = w.out("uplift"), &plateau = w.out("plateau"), &crack = w.out("crack_direction");
#pragma omp parallel for schedule(dynamic, 256)
  for (int64_t k = 0; k < w.cells; k++) { const size_t p = size_t(k); if (w.part[p] == NOTHING) continue; const V3 m = w.middle(k); const Hot::Shape z = hot.at(m); ground[p] = float(std::round(z.h * 2) / 2), uplift[p] = float(std::round(z.uplift)), plateau[p] = float(std::round(z.plateau * 64) / 64), crack[p] = float(std::round(std::fmod(std::atan2(dot(z.crack, Grid::north(m)), dot(z.crack, Grid::east(m))) * 57.29577951308232 + 720, 180))); }
  const std::string to = w.data + "/" + NAME[w.grid.planet]; std::ofstream v(to + "/volcanoes.txt"), r(to + "/rifts.txt"); v.precision(10), r.precision(10);
  for (const Shield& s : hot.all) v << s.at.x << ' ' << s.at.y << ' ' << s.at.z << ' ' << std::round(s.tall) << ' ' << std::round(s.wide) << ' ' << std::round(s.lava) << '\n';
  for (auto& l : hot.rifts) for (auto& q : l) r << q.line << ' ' << q.at.x << ' ' << q.at.y << ' ' << q.at.z << ' ' << std::round(q.wide) << '\n';
}
}  // namespace cw
