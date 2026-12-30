// Furnished homes in the houses of styles/fresh: takes a finished block, finds which rooms belong together, moves a household in and adds its things as ordinary bodies.
// Later the same for kit k7, which hands on the same records (rooms, doors, steps, floors). Include after fresh/door.hpp and shop-fronts.hpp.
#pragma once
#include "sure.hpp"
#include "steps.hpp"
#include "home-rooms.hpp"
#include "shop-fronts.hpp"
#include "civ-glass.hpp"
#include "civ-curtain.hpp"
#include "home-walls.hpp"
#include "street-view.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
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
struct Moved { std::vector<Bulb> bulb; std::vector<Household> all; size_t bodies = 0, lamps = 0, lit = 0, windows = 0, drawn = 0, gone = 0; Walls walls; };

// The last word on everything put into a house: nothing of it may lie in the open air. A place is outdoors when a ray finds the sky from it past the bare house (panes closed) and no spot of any
// room sees it, because a wall stands between. Panels on walls go when a good part of them is outdoors, any other thing when one corner is. Works for square and round rooms alike. Returns how many went.
template <class Floors> size_t keepIndoors(std::vector<Solid>& all, size_t bodies, const Floors& found) {
    Forest f; Part p; p.solid.assign(all.begin(), all.begin() + long(bodies)); const int id = f.add(std::move(p)); struct Seat { P at; double low, high; }; std::vector<Seat> seats;
    for (const auto& r : found) { if (r.hx <= 0) continue; const P X{sure::cos(r.yaw), 0, -sure::sin(r.yaw)}, Z{sure::sin(r.yaw), 0, sure::cos(r.yaw)}; for (double y : {1.2, 2.}) for (int i = -1; i <= 1; ++i) for (int k = -1; k <= 1; ++k) { if (y > r.high - .1) continue; seats.push_back({r.at + X * (i * .75 * r.hx) + Z * (k * .75 * r.hz) + P{0, y, 0}, r.at.y - .6, r.at.y + r.high + .9}); } }
    std::vector<P> ways; for (int i = 0; i < 22; ++i) { const double y = -.15 + 1.1 * (i + .5) / 22, a = i * 2.39996323, r = std::sqrt(1 - y * y); ways.push_back({r * sure::cos(a), y, r * sure::sin(a)}); }
    size_t last = 0;      // the spot that saw the point before most likely sees this one too
    const auto outdoors = [&](P q) {
        const auto seen = [&](const Seat& s) { if (q.y < s.low || q.y > s.high) return false; const P d = q - s.at; const double l = d.size(); if (l > 9) return false; Found g; g.t = l - .004; return l < .01 || !f.trace(id, s.at, d * (1 / l), 1e-4, g, true); };
        if (last < seats.size() && seen(seats[last])) return false; for (size_t i = 0; i < seats.size(); ++i) if (i != last && seen(seats[i])) { last = i; return false; }
        for (const P& d : ways) { Found g; g.t = 30; if (!f.trace(id, q, d, 1e-4, g, true)) return true; } return false; };
    std::vector<P> far_(bodies); for (size_t i = 0; i < bodies; ++i) far_[i] = all[i].reach(); std::vector<size_t> close;
    const auto within_ = [&](P q) { for (size_t i : close) { const Solid& s = all[i]; const P r = far_[i]; if (std::abs(q.x - s.c.x) <= r.x && std::abs(q.y - s.c.y) <= r.y && std::abs(q.z - s.c.z) <= r.z && within(s, q)) return true; } return false; };
    size_t gone = 0, to = bodies; for (size_t i = bodies; i < all.size(); ++i) { const Solid s = all[i]; { const P r = s.reach(); close.clear(); for (size_t j = 0; j < bodies; ++j) { const P d = all[j].c - s.c; if (std::abs(d.x) <= far_[j].x + r.x + .01 && std::abs(d.y) <= far_[j].y + r.y + .01 && std::abs(d.z) <= far_[j].z + r.z + .01) close.push_back(j); } } const double thin = std::min({s.h.x, s.h.y, s.h.z}); int n = 0, bad = 0;
        const int a = std::clamp(int(std::ceil(s.h.x / .15)), 1, 14), b = std::clamp(int(std::ceil(s.h.y / .15)), 1, 14), c = std::clamp(int(std::ceil(s.h.z / .15)), 1, 14); const double k = s.kind == civ::Box ? 1 : .72;      // round things reach less far into their corners
        for (int x = -a; x <= a; ++x) for (int y = -b; y <= b; ++y) for (int z = -c; z <= c; ++z) { if (std::abs(x) != a && std::abs(y) != b && std::abs(z) != c) continue; const P q = s.c + s.u * (k * (s.h.x + .003) * x / a) + s.v * (k * (s.h.y + .003) * y / b) + s.w * (k * (s.h.z + .003) * z / c); ++n; if (!within_(q) && outdoors(q)) ++bad; }
        const bool panel = s.kind == civ::Box && thin < .013 && s.h.x * s.h.y * s.h.z / thin > .01; if (panel ? bad * 10 > n : bad > 0) { ++gone; if (std::getenv("PERI_HOME_SAY")) std::fprintf(stderr, "GONE kind %d mat %d at %.2f %.2f %.2f half %.3f %.3f %.3f  %d of %d places\n", int(s.kind), s.mat, s.c.x, s.c.y, s.c.z, s.h.x, s.h.y, s.h.z, bad, n); continue; } all[to++] = s; }
    all.resize(to); return gone;
}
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
// Colour of a home's lamps, 0 yellow-white .. 1 deep orange, below 0 towards cool white. Homes differ, cool ones among them
inline double homeTone(Dice& d) { const float k = d.u(); return k < .3f ? d.r(-1.4f, -.7f) : k < .6f ? d.r(-.4f, .2f) : d.r(.3f, 1.f); }
inline Life household(Job job, uint64_t street, uint32_t place, float area) {      // as in home-check.cpp: about 4.5 m2 of clear floor a head, at most seven (my assumption)
    Life c; if (static const float dark = [] { const char* p = std::getenv("PERI_HOME_DUSK"); return p ? float(std::atof(p)) : 0.f; }(); dark > 0) { c.evening = c.dusk; c.dusk = dark; }      // local hour at which it gets dark in this place; meals and bedtimes stay
    c.street = street; c.place = place; c.job = job; c.mean = job == Job::Casting ? -1.f : job == Job::Shipbreaking ? 30.f : job == Job::Herding ? 1.f : 14.f; c.dry = job == Job::Casting || job == Job::Herding ? .9f : job == Job::Shipbreaking ? .3f : .5f;
    Dice d{c.street * 131 + c.place * 7}; d.next(); c.wealth = d.r(.1f, .95f); c.tidy = d.r(.1f, .95f); const int most = std::max(1, std::min(7, int(area / 4.5f)));
    c.adults = 1 + d.n(2); c.children = d.n(4); c.old = d.odds(.35f) ? 1 + d.n(2) : 0; while (c.people() > most && c.people() > 1) { if (c.children) --c.children; else if (c.old) --c.old; else --c.adults; } return c;
}
// The body of one lamp of a home (roomlamps.py). s: a ball with its colour already set; more: its hood. Same lumens for every body: a larger one is less bright.
inline void lampBody(Solid& s, uint64_t home, uint64_t room, std::vector<Solid>& more) {
    Dice e{home * 5923 + room * 769 + 41}; e.next(); const float form = e.u(), strong = e.u(), cloth = e.u(); const bool stands = s.h.x < .07; const double r0 = std::max({s.h.x, s.h.y, s.h.z}), power = strong < .25f ? .8 : strong < .65f ? .42 : .2; const int hood_ = cloth < .35f ? int(Rust) : cloth < .7f ? int(Dark) : int(Bone);
    const auto body = [&](double x, double y) { const double was = 4 * M_PI * r0 * r0, xy = std::pow(x * y, 1.6), now = 4 * M_PI * std::pow((2 * xy + std::pow(x * x, 1.6)) / 3, 1 / 1.6), k = power * was / now; s.h = {x, y, x}; for (int i = 0; i < 3; ++i) s.s[i] *= k; };
    const auto ring = [&](double y0, double y1, double r, int m) { Solid q; q.kind = Cylinder; q.u = s.u; q.v = s.v; q.w = s.w; q.c = s.c + s.v * ((y0 + y1) / 2); q.h = {r, (y1 - y0) / 2, r}; q.mat = m; more.push_back(q); };
    if (stands) { if (form < .5f) body(r0 * 1.7, r0 * 1.35); else { body(r0 * .8, r0 * .8); for (int i = 0; i < 3; ++i) ring(r0 * (.35 + .5 * i), r0 * (.36 + .5 * (i + 1)), r0 * (2.6 - .5 * i), cloth < .6f ? int(Wool) : int(Bone)); } return; }
    if (form < .07f) { body(r0 * 1.5, r0 * 1.5); return; }                 // milk glass
    if (form < .28f) { const double x = r0 * 2.3; body(x, r0 * 1.7); for (double y : {-.55, 0., .55}) ring(r0 * 1.7 * y - .004, r0 * 1.7 * y + .004, x * std::sqrt(1 - y * y) + .004, Bark); return; }      // paper lantern on hoops
    if (form < .90f) { const double b = std::min(.062, r0 * .72); body(b, b); const bool flat_ = form < .58f; const int n = 5; for (int i = 0; i < n; ++i) { const double y = b * .15 + (flat_ ? .016 : .030) * i, w = b + (flat_ ? .19 : .125) * (1 - double(i) / n); ring(y, y + (flat_ ? .0165 : .0305), w, hood_); } return; }      // under a hood: flat dish or deep cone; the bulb looks out below
    body(r0 * .9, r0 * .9); for (int i = 0; i < 3; ++i) s.s[i] *= .6;      // a small weak one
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
                if (s.mat == civ::Lamp) { bool sleeps_ = false; for (const Spot& e : q.home.spots) sleeps_ |= e.room == int(r) && e.doing == Doing::Sleep; Dice tone{q.life.street * 769 + q.life.place * 3571}; tone.next(); const double own = homeTone(tone); curtain::colour(s, own + (sleeps_ ? .4 : 0)); std::vector<Solid> hood; const P at_ = s.c; lampBody(s, q.life.street * 769 + q.life.place * 3571, r * 31 + uint64_t(std::llround(std::abs(at_.x) * 20 + std::abs(at_.z) * 7)), hood); if (live && !m.bulb.empty()) m.bulb.back().r = 1.3 * std::max({s.h.x, s.h.y, s.h.z}) + .01; for (const Solid& g : hood) h.b.all.push_back(g); m.bodies += hood.size(); }
                h.b.all.push_back(s); ++m.bodies; } } }
    // linings on the walls: one choice per home, another where it cooks or washes; cellars stay as built
    { std::vector<Solid> lined; for (size_t k = 0; k < m.all.size(); ++k) { const Household& q = m.all[k]; if (q.floors.empty() || q.cellars()) continue; Dice d{q.life.street * 613 + q.life.place * 389}; d.next(); const Lining dry = liningOf(q.life, d, false), wet = liningOf(q.life, d, true);
        for (size_t r = 0; r < q.floors.size(); ++r) { bool cook = false; for (const Piece& p : q.home.rooms[r].pieces) cook |= p.kind >= Kind::Range && p.kind <= Kind::Worktop; lineRoom(lined, m.walls, h.b.all, reach, bodies, h.rooms[size_t(q.rooms[r])].at, h.rooms[size_t(q.rooms[r])].yaw, cook ? wet : dry); } } h.b.all.insert(h.b.all.end(), lined.begin(), lined.end()); m.bodies += lined.size(); }
    // curtains, inside every glazed window of a furnished room: one cloth per household; drawn at night where people sleep, else mostly pushed aside
    const std::vector<int> CLOTH{Wool, Wool, Saffron, Wool, Olive, Saffron, Wool, Indigo};      // mostly pale and warm, so that lamp light through them stays warm      // not Cloth: that one takes another colour for every body; not Coat: the engine takes it for painted metal; not Bone: plaster
    // sloping windows in a roof or hull: a plain cloth blind close under the glass, or one looks through the house into the sky
    for (const auto& w : h.open) { if (w.w < .3 || w.h < .3 || std::abs(w.out.y) <= .12 || std::abs(w.out.y) > .98) continue; bool glazed = false; for (size_t i = 0; i < bodies && !glazed; ++i) { const Solid& q = h.b.all[i]; glazed = q.s[7] == glass::MARK && (q.c - w.at).size() < .3; } if (!glazed) continue;
        const P n = w.out.unit(), u = P{n.z, 0, -n.x}.unit(), v = n.cross(u).unit(); Dice d{uint64_t(street) * 977 + uint64_t(std::abs(w.at.y) * 10)}; d.next(); Solid c; c.kind = civ::Box; c.mat = CLOTH[size_t(d.n(int(CLOTH.size())))]; c.c = w.at - n * .165; c.u = u; c.v = v; c.w = u.cross(v); c.h = {w.w / 2 + .02, w.h / 2 + .02, .0014}; c.s[0] = c.s[1] = 0; c.s[7] = curtain::MARK; h.b.all.push_back(c); ++m.bodies; ++m.drawn; }
    std::vector<Seen> seen_;
    int number = 0;
    for (const auto& w : h.open) { ++number; if (w.w < .6 || w.h < .6 || std::abs(w.out.y) > .12) continue; bool glazed = false; for (size_t i = 0; i < bodies && !glazed; ++i) { const Solid& q = h.b.all[i]; glazed = q.s[7] == glass::MARK && (q.c - w.at).size() < .3; } if (!glazed) continue;
        size_t home_ = 0, room_ = 0; double least = 1e9; for (size_t k = 0; k < m.all.size(); ++k) for (size_t r = 0; r < of[k].size(); ++r) { const auto& f = found[of[k][r]]; if (w.at.y < f.at.y || w.at.y > f.at.y + 3.2) continue; const P X{sure::cos(f.yaw), 0, -sure::sin(f.yaw)}, Z{sure::sin(f.yaw), 0, sure::cos(f.yaw)}, d = w.at - f.at; const double q = sure::hypot(std::max(0., std::abs(d.dot(X)) - f.hx), std::max(0., std::abs(d.dot(Z)) - f.hz)); if (q >= least || q > 2.4) continue; bool sees = q < 1.1; for (double in_ : {.35, 1.5, -1.5}) { if (sees) break; sees = true; const P a0 = w.at + (w.out * -1.) * .35 * (in_ < 0 ? -1. : 1.); P a = w.at + (w.out * -1.) * in_; P b = f.at; b.y = w.at.y; if (in_ != .35) for (int i = 0; i <= 8 && sees; ++i) sees = !full(a0 + (a - a0) * (i / 8.)); for (int i = 0; i <= 20 && sees; ++i) sees = !full(a + (b - a) * (i / 20.)); } if (sees) { least = q; home_ = k; room_ = r; } }
        if (least > 2.4) continue; const Household& q = m.all[home_]; if (q.cellars()) continue; const auto& f = found[of[home_][room_]]; P in = w.out * -1.; in.y = 0; in = in.unit(); if (in.dot(f.at - w.at) < 0) in = in * -1.; const P side{in.z, 0, -in.x};
        if (streetView()) seen_.push_back({w.at, in, side, w.w, w.h, home_, room_});
        Dice d{q.life.street * 977 + q.life.place * 131}; d.next(); const int cloth = CLOTH[size_t(d.n(int(CLOTH.size())))]; { std::vector<Solid> sill; Dice s{q.life.street * 433 + uint64_t(number) * 6151}; s.next(); sillThings(sill, m.walls, h.b.all, reach, bodies, w.at, in, side, w.w, w.h, f.at.y, q.life, s); h.b.all.insert(h.b.all.end(), sill.begin(), sill.end()); m.bodies += sill.size(); } Dice e{q.life.street * 577 + uint64_t(number) * 7919}; e.next(); const bool street_ = w.at.y < f.at.y + 3 && f.at.y < 1.2, none = e.odds(street_ ? .06f : .34f - .14f * q.life.wealth); const float draws = e.u(), share = e.r(.10f, .26f) * (street_ ? 1.6f : 1.f), lean = e.r(.35f, 1.f), way_ = e.u(), half_ = e.u(); if (none) continue;      // some windows have none; the two sides are never pushed back alike
        bool sleeps = false; for (int b : q.home.bedOf) if (b >= 0) sleeps |= q.home.spots[size_t(b)].room == int(room_); const bool shut = night ? sleeps && draws < .85f : t > 20.5f && draws < (sleeps ? .5f : .15f);
        double top = w.at.y + w.h / 2 + .07; const double down = w.at.y - w.h / 2 - .08, half = w.w / 2 + .04, r = .032; std::vector<size_t> by; for (size_t i = 0; i < h.b.all.size(); ++i) { const P z = h.b.all[i].reach(), g = h.b.all[i].c - w.at; if (std::abs(g.x) < z.x + half + .7 && std::abs(g.y) < z.y + w.h / 2 + .7 && std::abs(g.z) < z.z + half + .7) by.push_back(i); }
        const auto hits = [&](P p) { for (size_t i : by) { const Solid& b = h.b.all[i]; const P z = b.reach(); if (std::abs(p.x - b.c.x) <= z.x && std::abs(p.y - b.c.y) <= z.y && std::abs(p.z - b.c.z) <= z.z && within(b, p)) return true; } return false; };
        const auto clear_ = [&](double from, double v0, double v1) { for (double v = v0; v < v1; v += .03) { bool free_ = true; std::vector<size_t> at_;      // only what can reach this plane at all: the same answer, far fewer questions
            for (size_t i : by) { const Solid& b = h.b.all[i]; const P z = b.reach(), g = b.c - w.at; if (std::abs(g.dot(in) - v) <= std::abs(in.x) * z.x + std::abs(in.z) * z.z + .031 && std::abs(g.dot(side)) <= std::abs(side.x) * z.x + std::abs(side.z) * z.z + half + .001 && b.c.y + z.y >= from && b.c.y - z.y <= top) at_.push_back(i); }
            const auto hits = [&](P p) { for (size_t i : at_) { const Solid& b = h.b.all[i]; const P z = b.reach(); if (std::abs(p.x - b.c.x) <= z.x && std::abs(p.y - b.c.y) <= z.y && std::abs(p.z - b.c.z) <= z.z && within(b, p)) return true; } return false; };
            if (!at_.empty()) for (double y = from + .015; y < top && free_; y += .015) for (int i = -10; i <= 10 && free_; ++i) for (double e_ : {-.03, 0., .03}) { P p = w.at + in * (v + e_) + side * (half * i / 10.4); p.y = y; if (hits(p)) { free_ = false; break; } } if (free_) return v; } return -1.; };
        double low = down, away = clear_(low, .22, .41); if (away < 0) away = clear_(low, .07, .20); for (double up_ = .27; away < 0 && top - (down + up_) > .45; up_ += .15) { low = down + up_; away = clear_(low, .22, .41); if (away < 0) away = clear_(low, .07, .20); }
        if (away < 0) continue;      // clear of all furniture, or no curtain at all: first the whole length inside the sill, then close to the glass, then shorter, ending above what stands there. Never deeper than 40 cm, or furniture would stand between glass and cloth
        { const double higher = top + .45 * away; bool free_ = true; for (double y = top; y < higher + .03 && free_; y += .02) for (int i = -4; i <= 4 && free_; ++i) { P p = w.at + in * away + side * (half * i / 4.); p.y = y; free_ = !hits(p); } if (free_) top = higher; }      // seen from below, no gap between lintel and rail
        const P rail = w.at + in * away;      // clear of the sill board, its pots and books: a strip that touched one was left out, and the cloth looked like slats
        std::vector<Solid> hung; Solid bar; bar.kind = Cylinder; bar.mat = Dark; bar.c = {rail.x, top, rail.z}; bar.u = {0, 1, 0}; bar.v = side; bar.w = in; bar.h = {.011, half + .05, .011}; hung.push_back(bar);
        // Folds: a wave of six narrow pieces each, every fold a little different. The pieces carry their bend (civ-curtain.hpp), so the light runs round the fold instead of breaking at every piece.
        (void)r; const double long_ = shut ? .150 : .098, deep_ = shut ? .015 : .024, turn_ = 2 * 3.14159265358979; int fold_ = 0;
        for (double u0 = -half; u0 < half - .02; ++fold_) { const double a_ = e.r(.62f, 1.45f), b_ = e.r(.55f, 1.3f); const double l = std::min(long_ * a_, half - u0), A = deep_ * b_; const double mid = u0 + l / 2; u0 += l; const double near_ = 2 * share * (way_ < .5f ? lean : 1), over_ = 2 * share * (way_ < .5f ? 1 : lean) + (half_ < .28f ? .55 : 0); if (!shut && mid > -half * (1 - near_) && mid < half * (1 - over_)) continue;
            const auto at = [&](double k) { return P{0, 0, 0} + side * (mid - l / 2 + l * k) + in * (A * sure::sin(turn_ * k)); }; const auto bend = [&](double k) { return sure::atan2(A * turn_ / l * sure::cos(turn_ * k), 1.); };
            for (int i = 0; i < 6; ++i) { const double k0 = i / 6., k1 = (i + 1) / 6.; const P p0 = at(k0), p1 = at(k1), along = (p1 - p0).unit(); const double lies = sure::atan2(along.dot(in), along.dot(side)); Solid c; c.kind = civ::Box; c.mat = cloth; c.c = P{rail.x, (top + low) / 2, rail.z} + (p0 + p1) * .5; c.u = along; c.v = {0, 1, 0}; c.w = along.cross(P{0, 1, 0}); c.h = {(p1 - p0).size() / 2 + .0025, (top - low) / 2, .0014};
                c.s[0] = bend(k0) - lies; c.s[1] = bend(k1) - lies; c.s[2] = -lies; c.s[7] = curtain::MARK; if (hits(c.c) || hits(c.c + P{0, (top - low) * .4, 0}) || hits(c.c - P{0, (top - low) * .4, 0})) continue; hung.push_back(c); } }
        if (hung.size() < 3) continue; ++m.windows; m.drawn += shut; m.bodies += hung.size(); h.b.all.insert(h.b.all.end(), hung.begin(), hung.end()); }
    // what one sees from the street below: street-view.hpp. One lamp and one cupboard a room, a picture for each window
    flightsNow() = &h.steps; if (streetView() && !seen_.empty()) { double low = 1e9; for (const auto& f : found) if (f.hx > 0) low = std::min(low, f.at.y); std::vector<std::pair<size_t, size_t>> lamp_, board_;
        for (const Seen& w : seen_) { const auto& f = found[of[w.home][w.room]]; if (f.at.y < low + 1.6 || w.at.y < low + 2.6) continue; const Household& q = m.all[w.home]; const std::pair<size_t, size_t> me{w.home, w.room}; Dice d{q.life.street * 1373 + q.life.place * 353 + uint64_t(std::llround(std::abs(w.at.x) * 50)) * 6007 + uint64_t(std::llround(std::abs(w.at.z) * 50)) * 9173}; d.next();
            std::vector<P> far_; for (const Solid& s : h.b.all) far_.push_back(s.reach()); std::vector<Solid> more; Shown3 is;
            const auto take_ = [&] { for (const Solid& s : more) { h.b.all.push_back(s); far_.push_back(s.reach()); } m.bodies += more.size(); more.clear(); };
            if (std::count(lamp_.begin(), lamp_.end(), me) == 0) { Street v(w, f.at.y, h.b.all, far_, more, d); const P X{sure::cos(f.yaw), 0, -sure::sin(f.yaw)}, Z{sure::sin(f.yaw), 0, sure::cos(f.yaw)}; bool has = false; for (const Lamp& l : q.home.rooms[w.room].lamps) has |= v.sees(f.at + X * l.at.x + P{0, l.at.y, 0} + Z * l.at.z, w.side, {0, 1, 0}, w.in, {.08, .08, .08}) > 2;      // the room's own lamp is in sight already
                is.own = has; if (has) lamp_.push_back(me); else if (v.lamp(d.r(220.f, 380.f), is)) { is.lamp = true; lamp_.push_back(me); const bool on = lit(q.life, q.home, int(w.room), hour); ++m.lamps; m.lit += on; bool sleeps = false; for (const Spot& e : q.home.spots) sleeps |= e.room == int(w.room) && e.doing == Doing::Sleep;
                std::vector<Solid> hood_; for (Solid& s : more) if (s.mat == civ::Lamp) { if (live) m.bulb.push_back({s.c, is.r, int(w.home), int(w.room), switches(q.life, q.home, int(w.room)), sleeps}); else if (!on) s.mat = civ::Ceramic; if (s.mat == civ::Lamp) { Dice tone{q.life.street * 769 + q.life.place * 3571}; tone.next(); const double own = homeTone(tone); curtain::colour(s, own + (sleeps ? .4 : 0)); lampBody(s, q.life.street * 769 + q.life.place * 3571, w.room * 31 + 7, hood_); if (live && !m.bulb.empty()) m.bulb.back().r = 1.3 * std::max({s.h.x, s.h.y, s.h.z}) + .01; } } more.insert(more.end(), hood_.begin(), hood_.end()); } take_(); }
            if (std::count(board_.begin(), board_.end(), me) == 0) { Street v(w, f.at.y, h.b.all, far_, more, d); if (v.cupboard()) { is.cupboard = true; board_.push_back(me); } take_(); }
            { Street v(w, f.at.y, h.b.all, far_, more, d); is.picture = v.picture(); v.say(); take_(); }
            std::fprintf(stderr, "PERI_CIV: street view, window at %.1f %.1f %.1f of %s: lamp %d%s, cupboard %d, picture %d\n", w.at.x, w.at.y, w.at.z, q.floors[w.room].use.c_str(), is.lamp, is.own ? " (its own is in sight)" : "", is.cupboard, is.picture); } }
    flightsNow() = nullptr; m.gone = keepIndoors(h.b.all, bodies, found); m.bodies -= std::min(m.bodies, m.gone);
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
