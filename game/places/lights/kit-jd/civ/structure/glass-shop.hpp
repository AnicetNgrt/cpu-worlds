// A shop behind the big panes of a k7 sun house: its glass porch on the street (2 m deep, record "winter garden") gets goods on steps right behind the glass, goods on a rail
// in the upper panes, shelves on the house wall wherever that is solid, a counter with a keeper's place, lamps. Its windows and door into the house stay free, so the rooms behind are seen as well.
// Uses only the house's own records (rooms, doors, bodies), no numbers of one version. Call after settle() and before h.bare, floors() and moveIn().
// Whoever calls it asks first whether the lot is open to the street (lot use = 1); without such a lot the porch stays a home's winter garden with its plants.
//   const GlassShop s = glassShop(h, seed, hour);   if (s.there) ... s.trade is the trade for the sign; s.keeper, s.look for the person; bodies s.from..s.to of h.b.all are the shop's
#ifndef CIV_GLASS_SHOP      // by name: the file may lie in the kit and in the rooms folder
#define CIV_GLASS_SHOP
#include "sure.hpp"
#include "shop-fronts.hpp"
#include <cstdlib>
#include <cstring>
namespace civ {
struct GlassShop { bool there = false; int trade = -1; const char* name = ""; float open = 0, close = 0; P keeper, look; size_t from = 0, to = 0; int steps = 0, shelves = 0, lamps = 0, lit = 0; double along = 0; P at, X, Z; double x0 = 0, x1 = 0, door = 0, high = 0; open_rooms::Desk desk; unsigned seed = 0; };      // at: outer face of the glass at floor height; X along it, Z inwards
// Which stored part holds such a shop, in the part's own axes: civ-shops.hpp makes a Front of it, so hours, sign and street goods treat it like every other shop. Call glassNote(part, s) once the house is stored.
inline std::map<int, GlassShop>& glassShops() { static std::map<int, GlassShop> all; return all; }
inline void glassNote(int part, const GlassShop& s) { if (s.there) glassShops()[part] = s; }
// The trade alone, for signs: the same answer without a house.
inline open_rooms::Cause glassCause(unsigned seed, int lane) {
    open_rooms::Cause c; c.street = 4711; c.place = seed; c.lane = open_rooms::Lane(lane); c.cold = .85f; c.wood = .3f; open_rooms::Dice d{seed * 0x9E3779B97F4A7C15ull ^ 0x61A5ull}; d.next();
    c.wealth = d.r(.3f, .95f); c.tidy = d.r(.3f, .95f); c.use = d.odds(.75f) ? open_rooms::Use::Shop : open_rooms::Use::Workshop; return c;
}
inline int glassTrade(unsigned seed, int lane) { return open_rooms::pickTrade(glassCause(seed, lane)); }
// Goods seen from a metre away in daylight: metals of several kinds and brown paper, not one pale tin for all.
inline int wareMat(open_rooms::Stuff s, float t) {
    using S = open_rooms::Stuff; const auto one = [&](std::initializer_list<int> l) { return *(l.begin() + std::clamp(int(t * float(l.size())), 0, int(l.size()) - 1)); };
    if (s == S::Metal) return one({Dark, Plate, Copper, Dark, Hull, Rust}); if (s == S::Enamel) return one({Indigo, Olive, Coat, Bone, Dark}); if (s == S::Paper) return one({Wool, Timber, Bone, Bark, Olive}); if (s == S::Iron) return one({Dark, Dark, Rust}); return ShopFronts::mat(s, t);
}
template <class Homes> GlassShop glassShop(Homes& h, unsigned seed, float hour, bool live = false) {      // live: the engine switches the lamps by the hour (civ-shops.hpp), so they are always lamps
    using namespace open_rooms; using open_rooms::Dice; using open_rooms::Room; using open_rooms::Body; using open_rooms::Frame; using open_rooms::Spot; using open_rooms::Cause; using open_rooms::Shape; using open_rooms::Stuff; using open_rooms::Shown; GlassShop s; const char* e_ = std::getenv("PERI_CIV_LANE"); const int lane = e_ ? std::clamp(std::atoi(e_), 0, 3) : 1;
    if (const char* q = std::getenv("PERI_GLASS_SHOP"); (q && q[0] == '0') || !hasFront(4711, Lane(lane), seed)) return s;      // PERI_GLASS_SHOP=0: the porch as it was, for comparison
    // the porch: lowest winter garden with a doorway to the street in its glass
    size_t which = h.rooms.size(); double x0 = 0, x1 = 0; std::vector<double> front, inner; P O, X, Z;
    for (size_t i = 0; i < h.rooms.size(); ++i) {
        const auto& r = h.rooms[i]; if (r.outside || std::strcmp(r.use, "winter garden") || (which < h.rooms.size() && r.at.y >= h.rooms[which].at.y)) continue;
        const P x{sure::cos(r.yaw), 0, -sure::sin(r.yaw)}, z{sure::sin(r.yaw), 0, sure::cos(r.yaw)}, o = r.at - z; std::vector<double> a, b;
        for (const auto& w : h.doors) { const P q = w.at - o; if (std::abs(q.y) > .3 || std::abs(w.n.dot(z)) < .7) continue; const double v = q.dot(z); if (std::abs(v) < .35) a.push_back(q.dot(x)); else if (v > 1.7 && v < 2.8) b.push_back(q.dot(x)); }
        if (a.empty()) continue; which = i; front = a; inner = b; O = o; X = x; Z = z;
    }
    if (which >= h.rooms.size()) return s;
    const auto local = [&](P p) { const P q = p - O; return P{q.dot(X), q.y, q.dot(Z)}; };
    // plants in troughs behind the glass make room for the goods
    std::vector<size_t> gone; for (size_t i = 0; i < h.b.all.size(); ++i) { const Solid& q = h.b.all[i]; const P c = local(q.c); if (c.z > .2 && c.z < .5 && c.y > 0 && c.y < 2 && std::abs(c.x) < 9 && (q.mat == Clay || q.mat == Earth || q.mat == Bark || q.mat == Plate) && q.h.x < .6 && q.h.y < 1 && q.h.z < .6) gone.push_back(i); }
    for (auto& m : h.marks) m.first -= size_t(std::lower_bound(gone.begin(), gone.end(), m.first) - gone.begin());
    for (size_t k = gone.size(); k-- > 0;) h.b.all.erase(h.b.all.begin() + long(gone[k]));
    for (size_t k = h.beds.size(); k-- > 0;) { const P c = local(h.beds[k].at); if (c.z > .2 && c.z < .5 && c.y > 0 && c.y < 2 && std::abs(c.x) < 9) h.beds.erase(h.beds.begin() + long(k)); }
    std::vector<P> reach; for (const Solid& q : h.b.all) reach.push_back(q.reach());
    const auto full = [&](double x, double y, double z) { const P p = O + X * x + P{0, y, 0} + Z * z; for (size_t i = 0; i < reach.size(); ++i) { const Solid& q = h.b.all[i]; const P r = reach[i], d = p - q.c; if (std::abs(d.x) <= r.x && std::abs(d.y) <= r.y && std::abs(d.z) <= r.z && within(q, p)) return true; } return false; };
    while (x0 > -9 && !full(x0 - .05, 1.2, 1.2)) x0 -= .05; while (x1 < 9 && !full(x1 + .05, 1.2, 1.2)) x1 += .05; double high = 1.9; while (high < 4 && !full((x0 + x1) / 2, high + .02, 1.5)) high += .02;
    x0 += .04; x1 -= .04; if (x1 - x0 < 3) return s; s.along = x1 - x0;

    const Cause c = glassCause(seed, lane); Room room; room.trade = pickTrade(c); hours(c, room); Dice g = dice(c, 11);
    Builder w{c, TRADES[room.trade], room, dice(c, 3), {}, {}, {}, 0, 0, Shown::Always, 1 - c.tidy, 0, Stuff::Wood}; w.stock = .5f + .5f * c.wealth; w.timber = g.odds(.5f) ? Stuff::DarkWood : Stuff::Wood;
    const auto clearOf = [](const std::vector<double>& doors, double x, double way) { for (double d : doors) if (std::abs(x - d) < way) return false; return true; };
    const auto runs = [&](double a, double b, auto ok, double least, double most, auto make) { double from = -1e9; for (double x = a;; x += .1) { const bool in = x <= b + 1e-6 && ok(x); if (in) { if (from < -1e8) from = x; } else if (from > -1e8) { const double to = x - .1, l = to - from; if (l > least) { const int n = std::max(1, int(std::ceil(l / most))); for (int i = 0; i < n; ++i) make(from + l * i / n, from + l * (i + 1) / n, i); } from = -1e9; } if (x > b) break; } };
    // steps with goods along the glass, lowest in front; the way in stays free
    runs(x0 + .05, x1 - .05, [&](double x) { return clearOf(front, x, .62); }, .6, 2.1, [&](double a, double b, int) { const int n = 2 + g.n(2); ++w.piece; w.trays(Frame{float((a + b) / 2), .13f + .28f + .27f * float(n - 1), 0}, float(b - a - .04), n); ++s.steps; });
    // a rail behind the upper panes
    const float rail = float(std::min(high - .16, 2.2)); runs(x0 + .1, x1 - .1, [&](double x) { return clearOf(front, x, .7); }, .7, 2.6, [&](double a, double b, int) { ++w.piece; const Frame f{float((a + b) / 2), .34f, 0}; const float l = float(b - a); w.add(f, Shape::CylX, w.timber, 0, rail, 0, l / 2, .014f, .014f, .4f);
        for (int e : {-1, 1}) w.post(f, Stuff::Iron, float(e) * (l / 2 - .05f), (rail + float(high)) / 2, 0, .006f, (float(high) - rail) / 2, .3f); const int n = int(l / .18f); for (int i = 0; i < n; ++i) { const float q = g.u(), l2 = g.r(.11f, .22f), r = g.r(.04f, .065f), t = g.u(); if (q < .15f) continue; w.hung(f, ((float(i) + .5f) / float(n) - .5f) * (l - .12f), rail - .014f, 0, l2, r, t, i); } });
    // shelves on the house wall where it is solid; its windows and door stay free
    const auto solid = [&](double x) { if (!clearOf(inner, x, .56)) return false; for (double y : {.5, 1., 1.5, 1.9}) if (!full(x, y, 2.12)) return false; for (double z : {1.65, 1.78, 1.91}) for (double y : {.3, .9, 1.5, 2.}) if (full(x, y, z)) return false; return true; };
    runs(x0 + .05, x1 - .05, solid, .4, 1.5, [&](double a, double b, int) { ++w.piece; w.shelf(Frame{float((a + b) / 2), 1.92f, 0}, float(b - a), std::min(float(high) - .12f, 2.12f), .28f, 7, .12f); ++s.shelves; });
    // the counter across one end, the keeper between it and the end wall; the end farther from the door
    double door = front[0]; const bool left = door - x0 > x1 - door; const float cx = float(left ? x0 + .98 : x1 - .98); ++w.piece; w.counter(Frame{cx, 1.32f, left ? 1 : 2}, .7f, .46f, .92f); const double kx = left ? x0 + .62 : x1 - .62;
    s.keeper = O + X * kx + Z * 1.32; s.look = X * (left ? 1. : -1.);
    // both end walls, where they are walls and no glass: narrow shelves, and over the steps goods on pegs in two rows
    for (int e : {0, 1}) { const double x = e ? x1 : x0, in = e ? .16 : -.16; bool wall = true; for (double z : {.4, .9, 1.4, 1.8}) for (double y : {.6, 1.2, 1.8}) wall = wall && full(x + in, y, z); if (!wall) continue; const int turn = e ? 2 : 1; const float at = float(e ? x1 - .005 : x0 + .005);
        ++w.piece; w.shelf(Frame{at, 1.32f, turn}, .72f, std::min(float(high) - .12f, 2.12f), .20f, 7, .12f); ++s.shelves;
        for (float y : {2.02f, 1.52f}) { if (y > high - .1) continue; ++w.piece; const Frame f{at, .55f, turn}; w.box(f, w.timber, 0, y + .03f, .012f, .36f, .03f, .012f, .5f); for (int i = 0; i < 4; ++i) { const float l2 = g.r(.10f, .16f), r = g.r(.04f, .06f), q = g.u(); w.post(f, Stuff::Iron, (float(i) - 1.5f) * .17f, y, .05f, .006f, .02f, .3f); w.hung(f, (float(i) - 1.5f) * .17f, y - .015f, .07f, l2, r, q, i); } } }
    std::vector<Spot> spots = w.spots; for (const Spot& q : spots) w.fill(q, std::max(6, int((q.u1 - q.u0) * 13)));

    s.there = true; s.at = O; s.X = X; s.Z = Z; s.x0 = x0; s.x1 = x1; s.door = door; s.high = high; s.seed = seed; s.desk = room.desk; s.trade = room.trade; s.name = TRADES[room.trade].name; s.open = room.open; s.close = room.close; s.from = h.b.all.size(); const auto Y = P{0, 1, 0};
    const auto put = [&](const Body& o, P at) { Solid q; q.c = at + X * o.c.x + Y * o.c.y + Z * o.c.z; q.mat = wareMat(o.stuff, o.tint); const double sn = o.turn, cs = std::sqrt(1 - sn * sn); const P A = X * cs - Z * sn, C = X * sn + Z * cs;
        if (o.shape == Shape::Box) { q.kind = civ::Box; q.u = A; q.v = Y; q.w = C; q.h = {o.h.x, o.h.y, o.h.z}; } else if (o.shape == Shape::Ball) { q.kind = Oval; q.u = X; q.v = Y; q.w = Z; q.h = {o.h.x, o.h.y, o.h.z}; } else if (o.shape == Shape::CylY) { q.kind = Cylinder; q.u = X; q.v = Y; q.w = Z; q.h = {o.h.x, o.h.y, o.h.z}; }
        else if (o.shape == Shape::CylX) { q.kind = Cylinder; q.u = Y * -1.; q.v = X; q.w = Z; q.h = {o.h.y, o.h.x, o.h.z}; } else { q.kind = Cylinder; q.u = X; q.v = Z; q.w = Y * -1.; q.h = {o.h.x, o.h.z, o.h.y}; } h.b.all.push_back(q); };
    // Close behind glass one sees more than a block: pots get a lid with a knob and two ears, parcels and boxes a tie or a lid's edge.
    std::vector<Body> fine; for (const Body& o : room.bodies) { if (o.c.y < .3f) continue; const float k = o.tint; const auto more = [&](Shape s, Stuff m, V3 at, V3 h) { fine.push_back({at, h, 0, k, s, m, Shown::Always, o.piece}); };
        if (o.shape == Shape::CylY && (o.stuff == Stuff::Metal || o.stuff == Stuff::Enamel || o.stuff == Stuff::Ceramic) && o.h.x > .06f && o.h.x < .14f && o.h.y > .035f && o.h.y < .12f) { const float top = o.c.y + o.h.y; more(Shape::CylY, Stuff::Iron, {o.c.x, top + .004f, o.c.z}, {o.h.x * 1.05f, .004f, o.h.z * 1.05f}); more(Shape::Ball, Stuff::Wood, {o.c.x, top + .02f, o.c.z}, {.013f, .012f, .013f}); for (int e : {-1, 1}) more(Shape::Box, Stuff::Iron, {o.c.x + float(e) * (o.h.x + .012f), o.c.y + o.h.y * .5f, o.c.z}, {.014f, .006f, .022f}); }
        else if (o.shape == Shape::Box && o.turn == 0 && (o.stuff == Stuff::Paper || o.stuff == Stuff::Iron || o.stuff == Stuff::Wool || o.stuff == Stuff::Cloth) && o.h.x > .06f && o.h.x < .19f && o.h.y > .02f && o.h.y < .2f && o.h.z > .05f) { if (k < .55f) { more(Shape::Box, Stuff::Rope, o.c, {.005f, o.h.y + .002f, o.h.z + .002f}); more(Shape::Box, Stuff::Rope, o.c, {o.h.x + .002f, o.h.y + .002f, .005f}); } else more(Shape::Box, Stuff::DarkWood, {o.c.x, o.c.y + o.h.y * .72f, o.c.z}, {o.h.x + .003f, .003f, o.h.z + .003f}); } }
    for (const Body& o : room.bodies) put(o, O); for (const Body& o : fine) put(o, O);
    // lamps under the ceiling, one every 2.4 m over the way behind the goods: real bodies, bright only when it is dark and the shop is open
    const float t = hour < 4 ? hour + 24 : hour; const bool on = t >= 21 && t < room.close; const int n = std::max(2, int(s.along / 2.4)); for (int i = 0; i < n; ++i) { const double x = x0 + s.along * (i + .5) / n, y = high - .42; const auto body = [&](Kind k, double y_, P half, int mat) { Solid q; q.kind = k; q.c = O + X * x + Y * y_ + Z * 1.25; q.u = X; q.v = Y; q.w = Z; q.h = half; q.mat = mat; h.b.all.push_back(q); };
        body(Cylinder, (y + .07 + high) / 2, {.007, (high - y - .07) / 2, .007}, Dark); body(Cylinder, y + .075, {.15, .012, .15}, Hull); body(Oval, y, {.05, .06, .05}, on || live ? int(civ::Lamp) : int(Ceramic)); ++s.lamps; s.lit += on; }
    s.to = h.b.all.size(); h.rooms.erase(h.rooms.begin() + long(which)); return s;      // no household furnishes the shop
}
}  // namespace civ
#endif
