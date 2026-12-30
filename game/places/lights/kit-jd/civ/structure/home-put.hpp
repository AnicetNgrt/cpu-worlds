// Furnished homes in the houses of styles/fresh: takes a finished block, finds which rooms belong together, moves a household in and adds its things as ordinary bodies.
// Later the same for kit k7, which hands on the same records (rooms, doors, steps, floors). Include after fresh/door.hpp and shop-fronts.hpp.
#pragma once
#include "sure.hpp"
#include "steps.hpp"
#include "home-rooms.hpp"
#include "shop-fronts.hpp"
#include "civ-glass.hpp"
#include "home-walls.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <mutex>
#include <string>
#include <numeric>
namespace civ::home_rooms {
struct Household { bool cellars() const { return !life.people(); } Life life; Home home; std::vector<int> rooms; std::vector<Floor> floors; };      // rooms: index into Homes::rooms, one per floor
struct Bulb { P at; double r; int home, room; std::vector<float> times; bool bed; };      // a lamp and its switch times, in the axes of the house
// Which stored part holds which home lamps. Call bulbsNote(part, moved) once the house is stored; civ-shops.hpp switches them by game time.
inline std::map<int, std::vector<Bulb>>& bulbs() { static std::map<int, std::vector<Bulb>> all; return all; }
struct Moved { std::vector<Bulb> bulb; std::vector<Household> all; size_t bodies = 0, lamps = 0, lit = 0, windows = 0, drawn = 0; Walls walls; };

template <class Homes> std::vector<int> dwellings(const Homes& h) {      // per room of h the number of its home, -1 for what lies outside. Rooms belong together when a doorway, a flight or open floor joins them
    const size_t n = h.rooms.size(), bodies = h.bare ? h.bare : h.b.all.size(); std::vector<int> up(n); std::iota(up.begin(), up.end(), 0); std::vector<P> reach; for (size_t i = 0; i < bodies; ++i) reach.push_back(h.b.all[i].reach());
    const auto root = [&](int i) { while (up[size_t(i)] != i) i = up[size_t(i)]; return i; }; const auto join = [&](int a, int b) {
#ifdef HOME_JOINS
        if (a >= 0 && b >= 0 && root(a) != root(b)) { const P p = h.rooms[size_t(a)].at, q = h.rooms[size_t(b)].at; std::printf("      join %d (%.1f %.1f %.1f) with %d (%.1f %.1f %.1f)\n", a, p.x, p.y, p.z, b, q.x, q.y, q.z); }
#endif
        if (a >= 0 && b >= 0) up[size_t(root(a))] = root(b); };
    const auto clear = [&](P a, P b) { const P mid = (a + b) * .5, half{std::abs(a.x - b.x) / 2, 0, std::abs(a.z - b.z) / 2}; std::vector<size_t> near; for (size_t i = 0; i < bodies; ++i) { const Solid& q = h.b.all[i]; const P e = reach[i]; if (std::abs(q.c.x - mid.x) <= e.x + half.x && std::abs(q.c.z - mid.z) <= e.z + half.z && std::abs(q.c.y - mid.y) <= e.y) near.push_back(i); }
        const P d = b - a; const int k = std::max(1, int(d.size() / .06)); for (int j = 0; j <= k; ++j) { const P p = a + d * (double(j) / k); for (size_t i : near) if (within(h.b.all[i], p)) return false; } return true; };
    const auto at = [&](P p) { int best = -1; double least = 25; for (size_t i = 0; i < n; ++i) { const auto& r = h.rooms[i]; if (r.outside || std::abs(r.at.y - p.y) > .45) continue; const P d = r.at - p; const double q = d.x * d.x + d.z * d.z; if (q >= least) continue; if (!clear(p + P{0, 1.35, 0}, P{r.at.x, p.y + 1.35, r.at.z})) continue; least = q; best = int(i); } return best; };
    for (const auto& w : h.doors) join(at(w.at + w.n * .7), at(w.at - w.n * .7));
    // the flight itself often hides the room from its own foot: then the nearest room of that floor
    const auto nearest = [&](P p) { int best = at(p); if (best >= 0) return best; double least = 25; for (size_t i = 0; i < n; ++i) { const auto& r = h.rooms[i]; if (r.outside || std::abs(r.at.y - p.y) > .45) continue; const P d = r.at - p; const double q = d.x * d.x + d.z * d.z; if (q < least) { least = q; best = int(i); } } return best; };
    const auto open = [&](P p) { for (size_t i = 0; i < bodies; ++i) { const Solid& q = h.b.all[i]; const P e = reach[i]; if (std::abs(q.c.x - p.x) > e.x || std::abs(q.c.z - p.z) > e.z || q.c.y + e.y < p.y + 1.9 || q.c.y - e.y > p.y + 7) continue; for (double y = 1.9; y < 7; y += .1) if (within(q, p + P{0, y, 0})) return false; } return true; };      // no roof: a stair out of doors joins nobody's rooms
    for (size_t i = 0; i + 1 < h.steps.size(); i += 2) { const int a = at(h.steps[i]), b = at(h.steps[i + 1]); if (a >= 0 && b >= 0) join(a, b); else if (!open(h.steps[i]) && !open(h.steps[i + 1])) join(nearest(h.steps[i]), nearest(h.steps[i + 1])); }
    for (size_t i = 0; i < n; ++i) for (size_t j = 0; j < i; ++j) { const auto &a = h.rooms[i], &b = h.rooms[j]; const P d = a.at - b.at; if (a.outside || b.outside || std::abs(d.y) > .3 || sure::hypot(d.x, d.z) > 7 || root(int(i)) == root(int(j))) continue; if (clear(a.at + P{0, 1.35, 0}, b.at + P{0, 1.35, 0})) join(int(i), int(j)); }
    std::vector<int> home(n, -1), number(n, -1); int next = 0; for (size_t i = 0; i < n; ++i) { if (h.rooms[i].outside) continue; int& k = number[size_t(root(int(i)))]; if (k < 0) k = next++; home[i] = k; } return home;
}
inline Life household(Job job, uint64_t street, uint32_t place, float area) {      // as in home-check.cpp: about 4.5 m2 of clear floor a head, at most seven (my assumption)
    Life c; c.street = street; c.place = place; c.job = job; c.mean = job == Job::Casting ? -1.f : job == Job::Shipbreaking ? 30.f : job == Job::Herding ? 1.f : 14.f; c.dry = job == Job::Casting || job == Job::Herding ? .9f : job == Job::Shipbreaking ? .3f : .5f;
    Dice d{c.street * 131 + c.place * 7}; d.next(); c.wealth = d.r(.1f, .95f); c.tidy = d.r(.1f, .95f); const int most = std::max(1, std::min(7, int(area / 4.5f)));
    c.adults = 1 + d.n(2); c.children = d.n(4); c.old = d.odds(.35f) ? 1 + d.n(2) : 0; while (c.people() > most && c.people() > 1) { if (c.children) --c.children; else if (c.old) --c.old; else --c.adults; } return c;
}
// hour: local time the picture is made for: folded beds, and which lamps burn. A part cannot change with the hour; for the running game the lamps go through civ-shops.hpp later.
template <class Homes, class Floors> Moved moveIn(Homes& h, const Floors& found, Job job, uint64_t street, float hour, bool live = false) {      // live: every lamp is a lamp and carries its switch times
    Moved m; const std::vector<int> home = dwellings(h); std::vector<int> indoor; for (size_t i = 0; i < h.rooms.size(); ++i) if (!h.rooms[i].outside) indoor.push_back(int(i)); if (indoor.size() != found.size()) return m;
    const size_t bodies = h.b.all.size(); std::vector<P> reach; for (const Solid& q : h.b.all) reach.push_back(q.reach());
    const auto full = [&](P p) { for (size_t i = 0; i < bodies; ++i) { const Solid& q = h.b.all[i]; const P r = reach[i], e = p - q.c; if (std::abs(e.x) <= r.x && std::abs(e.y) <= r.y && std::abs(e.z) <= r.z && within(q, p)) return true; } return false; };
    int count = 0; for (int k : home) count = std::max(count, k + 1); m.all.resize(size_t(count)); std::vector<std::vector<size_t>> of(static_cast<size_t>(count));
    for (size_t i = 0; i < found.size(); ++i) { const auto& f = found[i]; if (f.hx <= 0) continue; const size_t k = size_t(home[size_t(indoor[i])]); Floor g; g.use = f.use; for (char& c : g.use) if (c == ' ') c = '_';
        const P X{sure::cos(f.yaw), 0, -sure::sin(f.yaw)}, Z{sure::sin(f.yaw), 0, sure::cos(f.yaw)}, d = f.stove - f.at; const auto cut = [](double v) { return float(std::round(v * 1000) / 1000); };
        g.hx = cut(f.hx); g.hz = cut(f.hz); g.high = float(std::round(f.high * 100) / 100); g.door = f.door; g.window = f.window; if (f.hasStove) { g.su = cut(d.dot(X)); g.sv = cut(d.dot(Z)); for (double y = 1.9; y < 6; y += .02) if (full(f.stove + P{0, y, 0})) { g.flueTop = float(y); break; } } g.stoveSide = f.stoveSide; g.y = cut(f.at.y); g.yaw = float(f.yaw); g.x = cut(f.at.x); g.z = cut(f.at.z);
        m.all[k].rooms.push_back(indoor[i]); m.all[k].floors.push_back(g); of[k].push_back(i); }
    for (size_t i = 0; i < bodies; ++i) { Solid& q = h.b.all[i]; if (q.mat == Pane && q.kind == civ::Box && std::min({q.h.x, q.h.y, q.h.z}) < .025) q.s[7] = glass::MARK; }      // window glass; thicker Pane bodies are water
    const float t = hour < 4 ? hour + 24 : hour; const bool night = t > 22.5f || t < 6.5f;
    for (size_t k = 0; k < m.all.size(); ++k) { Household& q = m.all[k]; if (q.floors.empty()) continue; float area = 0; for (const Floor& f : q.floors) area += 4 * f.hx * f.hz; q.life = household(job, street, uint32_t(k), q.floors.size() == 1 ? std::min(area, 13.4f) : area);      // one room: at most two people
        { bool vaults = true; for (const Floor& f : q.floors) vaults &= f.use == "storeroom" || f.use == "workshop" || f.use == "wash_house" || f.use == "cellar"; if (vaults) q.life.adults = q.life.children = q.life.old = 0; }      // a row of cellars belongs to the houses above, nobody sleeps there
        q.home = make(q.life, q.floors);
        for (size_t r = 0; r < q.floors.size(); ++r) { const auto& f = found[of[k][r]]; const P X{sure::cos(f.yaw), 0, -sure::sin(f.yaw)}, Y{0, 1, 0}, Z{sure::sin(f.yaw), 0, sure::cos(f.yaw)}; const bool on = lit(q.life, q.home, int(r), hour); const std::vector<float> times = live ? switches(q.life, q.home, int(r)) : std::vector<float>();
            m.lamps += q.home.rooms[r].lamps.size(); m.lit += on ? q.home.rooms[r].lamps.size() : 0;
            for (const Body& o : q.home.rooms[r].bodies) { if (o.shown != EVER && (o.shown == NIGHT) != night) continue; int mat = homeMat(o.stuff, o.tint, q.life, ShopFronts::mat(o.stuff, o.tint)); if (mat == civ::Lamp) { if (live) m.bulb.push_back({f.at + X * o.c.x + Y * o.c.y + Z * o.c.z, 1.3 * std::max({o.h.x, o.h.y, o.h.z}) + .01, int(k), int(r), times, [&] { for (const Spot& s : q.home.spots) if (s.room == int(r) && s.doing == Doing::Sleep) return true; return false; }()}); else if (!on) mat = civ::Ceramic; }
                Solid s; s.c = f.at + X * o.c.x + Y * o.c.y + Z * o.c.z; s.mat = mat; const double sn = o.turn, cs = std::sqrt(1 - sn * sn); const P A = X * cs - Z * sn, C = X * sn + Z * cs;
                if (o.shape == Shape::Box) { s.kind = civ::Box; s.u = A; s.v = Y; s.w = C; s.h = {o.h.x, o.h.y, o.h.z}; }
                else if (o.shape == Shape::Ball) { s.kind = Oval; s.u = X; s.v = Y; s.w = Z; s.h = {o.h.x, o.h.y, o.h.z}; }
                else if (o.shape == Shape::CylY) { s.kind = Cylinder; s.u = X; s.v = Y; s.w = Z; s.h = {o.h.x, o.h.y, o.h.z}; }
                else if (o.shape == Shape::CylX) { s.kind = Cylinder; s.u = Y * -1.; s.v = X; s.w = Z; s.h = {o.h.y, o.h.x, o.h.z}; }
                else { s.kind = Cylinder; s.u = X; s.v = Z; s.w = Y * -1.; s.h = {o.h.x, o.h.z, o.h.y}; }
                h.b.all.push_back(s); ++m.bodies; } } }
    // linings on the walls: one choice per home, another where it cooks or washes; cellars stay as built
    { std::vector<Solid> lined; for (size_t k = 0; k < m.all.size(); ++k) { const Household& q = m.all[k]; if (q.floors.empty() || q.cellars()) continue; Dice d{q.life.street * 613 + q.life.place * 389}; d.next(); const Lining dry = liningOf(q.life, d, false), wet = liningOf(q.life, d, true);
        for (size_t r = 0; r < q.floors.size(); ++r) { bool cook = false; for (const Piece& p : q.home.rooms[r].pieces) cook |= p.kind >= Kind::Range && p.kind <= Kind::Worktop; lineRoom(lined, m.walls, h.b.all, reach, bodies, h.rooms[size_t(q.rooms[r])].at, h.rooms[size_t(q.rooms[r])].yaw, cook ? wet : dry); } } h.b.all.insert(h.b.all.end(), lined.begin(), lined.end()); m.bodies += lined.size(); }
    // curtains, inside every glazed window of a furnished room: one cloth per household; drawn at night where people sleep, else mostly pushed aside
    const std::vector<int> CLOTH{Wool, Indigo, Saffron, Olive, Bone, Coat};      // not Cloth: that one takes another colour for every body
    int number = 0;
    for (const auto& w : h.open) { ++number; if (w.w < .6 || w.h < .6 || std::abs(w.out.y) > .3) continue; bool glazed = false; for (size_t i = 0; i < bodies && !glazed; ++i) { const Solid& q = h.b.all[i]; glazed = q.s[7] == glass::MARK && (q.c - w.at).size() < .3; } if (!glazed) continue;
        size_t home_ = 0, room_ = 0; double least = 1e9; for (size_t k = 0; k < m.all.size(); ++k) for (size_t r = 0; r < of[k].size(); ++r) { const auto& f = found[of[k][r]]; if (w.at.y < f.at.y || w.at.y > f.at.y + 3.2) continue; const P X{sure::cos(f.yaw), 0, -sure::sin(f.yaw)}, Z{sure::sin(f.yaw), 0, sure::cos(f.yaw)}, d = w.at - f.at; const double q = sure::hypot(std::max(0., std::abs(d.dot(X)) - f.hx), std::max(0., std::abs(d.dot(Z)) - f.hz)); if (q >= least || q > 2.4) continue; bool sees = q < 1.1; if (!sees) { sees = true; P a = w.at + (w.out * -1.) * .35; P b = f.at; a.y = b.y = w.at.y; for (int i = 0; i <= 20 && sees; ++i) sees = !full(a + (b - a) * (i / 20.)); } if (sees) { least = q; home_ = k; room_ = r; } }
        if (least > 2.4) continue; const Household& q = m.all[home_]; if (q.cellars()) continue; const auto& f = found[of[home_][room_]]; P in = w.out * -1.; in.y = 0; in = in.unit(); if (in.dot(f.at - w.at) < 0) in = in * -1.; const P side{in.z, 0, -in.x};
        Dice d{q.life.street * 977 + q.life.place * 131}; d.next(); const int cloth = CLOTH[size_t(d.n(6))]; { std::vector<Solid> sill; Dice s{q.life.street * 433 + uint64_t(number) * 6151}; s.next(); sillThings(sill, m.walls, h.b.all, reach, bodies, w.at, in, side, w.w, w.h, f.at.y, q.life, s); h.b.all.insert(h.b.all.end(), sill.begin(), sill.end()); m.bodies += sill.size(); } Dice e{q.life.street * 577 + uint64_t(number) * 7919}; e.next(); const bool none = e.odds(.22f * (1 - q.life.wealth)); const float draws = e.u(), share = e.r(.13f, .24f); if (none) continue;
        bool sleeps = false; for (int b : q.home.bedOf) if (b >= 0) sleeps |= q.home.spots[size_t(b)].room == int(room_); const bool shut = night ? sleeps && draws < .85f : t > 20.5f && draws < (sleeps ? .5f : .15f);
        const double top = w.at.y + w.h / 2 + .07, low = w.at.y - w.h / 2 - .08, half = w.w / 2 + .04, r = .032; const P rail = w.at + in * .25; const auto hits = [&](P p) { for (size_t i = 0; i < h.b.all.size(); ++i) { const Solid& b = h.b.all[i]; const P z = b.reach(); if (std::abs(p.x - b.c.x) <= z.x && std::abs(p.y - b.c.y) <= z.y && std::abs(p.z - b.c.z) <= z.z && within(b, p)) return true; } return false; };
        std::vector<Solid> hung; Solid bar; bar.kind = Cylinder; bar.mat = Dark; bar.c = {rail.x, top, rail.z}; bar.u = {0, 1, 0}; bar.v = side; bar.w = in; bar.h = {.011, half + .05, .011}; hung.push_back(bar);
        const double pitch = shut ? .062 : .034, lean = shut ? .5 : .82, flat = std::sqrt(1 - lean * lean), wide_ = pitch / flat; (void)r;      // pushed aside the folds stand close and deep, drawn they lie flatter
        const int folds = int(2 * half / pitch); for (int i = 0; i < folds; ++i) { const double u = -half + pitch * (i + .5); if (!shut && std::abs(u) < half * (1 - 2 * share)) continue; const double way = i & 1 ? 1 : -1; Solid c; c.kind = civ::Box; c.mat = cloth; c.c = P{rail.x, (top + low) / 2, rail.z} + side * u; c.u = side * flat + in * (way * lean); c.v = {0, 1, 0}; c.w = in * flat - side * (way * lean); c.h = {wide_ / 2 + .001, (top - low) / 2, .0014}; if (hits(c.c) || hits(c.c + P{0, (top - low) * .4, 0}) || hits(c.c - P{0, (top - low) * .4, 0})) continue; hung.push_back(c); }
        if (hung.size() < 3) continue; ++m.windows; m.drawn += shut; m.bodies += hung.size(); h.b.all.insert(h.b.all.end(), hung.begin(), hung.end()); }
    return m;
}
// Blocks are made on several threads before they get a part: the lamps wait here under the block's name.
inline bool live() { static const bool on = [] { const char* p = std::getenv("PERI_HOME_LIVE"); return p && *p == '1'; }(); return on; }      // off: lamps fixed at PERI_HOME_HOUR, for an engine without put-hours.py
inline std::mutex& stashGate() { static std::mutex m; return m; }
inline std::map<std::string, std::vector<Bulb>>& stash() { static std::map<std::string, std::vector<Bulb>> all; return all; }
inline void keep(const std::string& name, const Moved& m) { const std::lock_guard<std::mutex> hold(stashGate()); stash()[name] = m.bulb; }
inline void bulbsFrom(int part, const std::string& name) { const std::lock_guard<std::mutex> hold(stashGate()); const auto i = stash().find(name); if (i != stash().end() && !i->second.empty()) bulbs()[part] = i->second; }
inline void bulbsNote(int part, const Moved& m) { if (!m.bulb.empty()) bulbs()[part] = m.bulb; }
}  // namespace civ::home_rooms
