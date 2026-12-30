// Shops in the running engine: which front is open at this hour, its lamps, its shutter, its dust. Goes into civ-city.cpp by put-hours.py.
// The house kit holds the room and, right before it in the same list of copies, the rails the shutter runs in (ShopFronts::rails). From these two this file finds every front.
// Hours count on after midnight (26 = 2 in the morning). Every front has its own minute, taken from its place on the planet's chart, so that a street goes dark one by one.
#pragma once
#include "sure.hpp"
#include "civ-form.hpp"
#include "civ/structure/house_at.hpp"
#include "civ/structure/glass-shop.hpp"
#if __has_include("civ/styles/fresh/home-put.hpp")
#include "civ/styles/fresh/home-put.hpp"
#else
#include "civ/structure/home-put.hpp"
#endif
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <unordered_map>
#include <vector>
namespace civcity::shops {
namespace sure = civ::sure;
struct Front {
    P at, u, v, w;                    // the room's own axes in the city's chart, with the kit's stretch: at + u x + v y + w z (x along the front, z inwards)
    P gate, gu, gv, gw;               // the same for the rails: 3 m between their outer edges, 2.76 m high
    int trade = 0; bool empty = false; float open = 0, close = 0, clean = 0, dust = 0, signLeft = 1; int face = 0; bool glass = false; unsigned seed = 0; civ::open_rooms::Desk desk;
    std::vector<int> lamp;            // its lamps in Place::lamps
    double reach = 0;                 // no part of the room is farther from its middle
    P middle() const { return at + v * 1.45 + w * 1.7; }
};
inline double count(double hour) { return hour < 4 ? hour + 24 : hour; }
inline bool isOpen(const Front& f, double hour) { const double h = count(hour); return !f.empty && h >= f.open && h < f.close; }
inline bool cleaning(const Front& f, double hour) { const double h = count(hour); return !f.empty && h >= f.close && h < f.close + f.clean; }
inline bool lampOn(const Front& f, size_t which, double hour) { const double h = count(hour); if (f.empty) return false; return (h >= f.open - .4 && h < f.close) || (cleaning(f, hour) && which == 0); }
// 0: shutter up, 1: down. It takes 25 seconds; whoever tidies up leaves a hand's breadth open.
inline double shutter(const Front& f, double hour) {
    if (f.glass) return 0; if (f.empty) return 1; const double h = count(hour), run = 25 / 3600.; double s = h < f.open - .1 ? 1 : h < f.open - .1 + run ? 1 - (h - f.open + .1) / run : h < f.close ? 0 : h < f.close + run ? (h - f.close) / run : 1;
    if (cleaning(f, hour)) s = std::min(s, .95); return s;
}
// Kind of lane, until the plan says it for every lot: PERI_CIV_LANE = 0 market, 1 main street (usual), 2 plain, 3 poor
inline civ::open_rooms::Lane lane() { static const int n = [] { const char* p = std::getenv("PERI_CIV_LANE"); return p ? std::clamp(std::atoi(p), 0, 3) : 1; }(); return civ::open_rooms::Lane(n); }
// Lamps outside keep hours too when PERI_CIV_DOORHOURS=1 (off: they burn from dusk to morning as before).
inline bool doorHours() { static const bool on = [] { const char* p = std::getenv("PERI_CIV_DOORHOURS"); return p && *p == '1'; }(); return on; }
struct List {
    std::vector<Front> all; std::vector<int> ofLamp; std::vector<int> dusty; struct Upper { P at, u, v, w; double reach, from, to; }; std::vector<Upper> upper; std::vector<int> ofRoom, ofOuter;
    // A lamp at a house door or under a shop's awning. front >= 0: it follows that shop, on until half an hour after closing. Else a dwelling: to = when it goes out, 99 = burns all night.
    struct Outer { P at; double r; int front; double to; unsigned seed; }; std::vector<Outer> outer; std::vector<P> doors;
    // A lamp in a furnished home: burns between times[0] and times[1], times[2] and times[3] ... (hours counted 4 .. 28, from home_rooms::switches). Found from the parts that home_rooms::bulbsNote() named.
    struct HomeLamp { P at; double r; const std::vector<float>* times; float own; unsigned home; bool bed; float wake = 0; };      // wake: this lamp burns on until then, because somebody in this home is up
     std::vector<HomeLamp> homes; std::unordered_map<std::uint64_t, std::vector<int>> homeCell; std::vector<P> spot; std::vector<int> ofHome;
    static constexpr double CELL = 4;
    static std::uint64_t cellOf(long x, long y, long z) { return (std::uint64_t(x + 1048576) << 42) ^ (std::uint64_t(y + 1048576) << 21) ^ std::uint64_t(z + 1048576); }
    static long step(double v) { return long(std::floor(v / CELL)); }
    //      // upper: real rooms of the upper storeys with the hours of their lamps; ofRoom: per lamp its room. ofLamp: per lamp of the place its front, -1 for street and house lamps
    // Which things may contain a point: each lies in every cell its ball touches, in the order of its number, so one look into one cell gives the same answer as going through all of them.
    struct Grid { std::unordered_map<std::uint64_t, std::vector<int>> cell;
        void put(P m, double r, int i) { r += .01; for (long x = step(m.x - r); x <= step(m.x + r); ++x) for (long y = step(m.y - r); y <= step(m.y + r); ++y) for (long z = step(m.z - r); z <= step(m.z + r); ++z) cell[cellOf(x, y, z)].push_back(i); }
        const std::vector<int>& of(P p) const { static const std::vector<int> none; const auto c = cell.find(cellOf(step(p.x), step(p.y), step(p.z))); return c == cell.end() ? none : c->second; } };
    Grid fronts, gates, rooms_, outers;
    void grids() { fronts = gates = rooms_ = outers = Grid{}; for (size_t i = 0; i < all.size(); ++i) { fronts.put(all[i].middle(), all[i].reach, int(i)); gates.put(all[i].gate + all[i].gv * 1.9, 3.5, int(i)); } for (size_t i = 0; i < upper.size(); ++i) rooms_.put(upper[i].at + upper[i].v * 1.45, upper[i].reach, int(i)); for (size_t i = 0; i < outer.size(); ++i) outers.put(outer[i].at, outer[i].r, int(i)); }
    // after the town is built; lampsOf() walks the same tree in the same order, so ofLamp is filled there through at()
    template <class Kit> void find(const Kit& kit, int which, P at, P u, P v, P w, int deep = 0) {
        const auto& part = kit.lib.f.part[size_t(which)]; const auto turn = [&](P e) { return u * e.x + v * e.y + w * e.z; };
        const size_t shops0 = all.size(), rooms0 = upper.size(), outer0 = outer.size(); bool isHouse = false;
        for (size_t i = 0; i < part.copy.size(); ++i) { const auto& c = part.copy[i]; const P a = at + turn(c.at), cu = turn(c.u * c.sx), cv = turn(c.v * c.sy), cw = turn(c.w * c.sz);
            const int face = kit.lib.shops.railsOf(c.part);
            if (face >= 0 && i + 1 < part.copy.size()) { const auto& r = part.copy[i + 1]; const auto* k = kit.lib.shops.known(r.part);
                if (k) { Front f; f.gate = a; f.gu = cu; f.gv = cv; f.gw = cw; f.at = at + turn(r.at); f.u = turn(r.u * r.sx); f.v = turn(r.v * r.sy); f.w = turn(r.w * r.sz); f.trade = k->trade; f.empty = k->empty; f.face = face; f.desk = k->desk; f.dust = k->dust; f.signLeft = k->signLeft; f.seed = r.seed;
                    { namespace o = civ::open_rooms; o::Cause c; c.street = f.seed; c.use = o::TRADES[f.trade].use; c.small = face > 0; c.lane = c.small ? o::Lane::Poor : lane(); o::Room r; r.trade = f.trade; if (!f.empty) o::hours(c, r); f.open = r.open; f.close = r.close; f.clean = r.clean; }      // every front its own minute, by the rules of its lane
                    f.reach = std::sqrt(1.6 * 1.6 * f.u.dot(f.u) + 1.6 * 1.6 * f.v.dot(f.v) + 1.6 * 1.6 * f.w.dot(f.w)); if (f.empty) dusty.push_back(int(all.size())); all.push_back(f); } }
            if (kit.lib.shops.up.known.count(c.part)) { Upper r{a, cu, cv, cw, 0, 0, 0}; const unsigned s = (c.seed + 1) * 2654435761u ^ unsigned(int(a.x * 13) * 73856093) ^ unsigned(int(a.y * 13) * 19349663) ^ unsigned(int(a.z * 13) * 83492791); const double p = (s >> 8 & 1023) / 1023., q = (s >> 18 & 1023) / 1023.; r.reach = std::sqrt(2.4 * cu.dot(cu) + 2.4 * cv.dot(cv) + 3.2 * cw.dot(cw)) + .1; r.from = 17 + 2.4 * p; r.to = bedtime(q); upper.push_back(r); }      // lit from dusk until people go to bed
            const int kind = outside(kit, c.part); if (kind) { isHouse = true; for (const auto& s : kit.lib.f.part[size_t(c.part)].solid) if (s.mat == civ::Lamp) outer.push_back({a + cu * s.c.x + cv * s.c.y + cw * s.c.z, 1.6 * std::max({s.h.x, s.h.y, s.h.z}) + .02, kind == 2 ? -2 : -1, 99, hash(a)}); }
            if (const auto g = civ::glassShops().find(c.part); g != civ::glassShops().end()) { const civ::GlassShop& s = g->second; const auto in = [&](P e) { return cu * e.x + cv * e.y + cw * e.z; }; Front f; f.glass = true; f.trade = s.trade; f.seed = s.seed; f.desk = s.desk; f.open = s.open; f.close = s.close;      // a shop behind panes: no rails and no shutter; its gate is the street door
                f.gate = a + in(s.at + s.X * s.door); f.gu = in(s.X); f.gv = in({0, 1, 0}); f.gw = in(s.Z); f.at = a + in(s.at + s.X * ((s.x0 + s.x1) / 2)); f.u = in(s.X) * ((s.x1 - s.x0) / 3); f.v = in({0, 1, 0}) * (s.high / 2.95); f.w = in(s.Z) * (2 / 3.);
                { const float p = float(3 / (s.x1 - s.x0)), q = 1.5f; auto& d = f.desk; d.at.x = (d.at.x - float((s.x0 + s.x1) / 2)) * p; d.at.z *= q; (d.dx != 0 ? d.depth : d.w) *= p; (d.dx != 0 ? d.w : d.depth) *= q; }      // the desk in this front's stretched axes, as for the others
                f.reach = std::sqrt(1.6 * 1.6 * f.u.dot(f.u) + 1.6 * 1.6 * f.v.dot(f.v) + 1.8 * 1.8 * f.w.dot(f.w)); all.push_back(f); }
            if (const auto g = civ::home_rooms::bulbs().find(c.part); g != civ::home_rooms::bulbs().end()) for (const auto& b : g->second) { const P q = a + cu * b.at.x + cv * b.at.y + cw * b.at.z; const unsigned s = hash(a) ^ unsigned(b.home + 1) * 2654435761u;      // the same house may stand twice: its place moves a home's hours by up to 45 minutes either way, all rooms alike, so the order within a home stays
                homeCell[cellOf(step(q.x), step(q.y), step(q.z))].push_back(int(homes.size())); homes.push_back({q, b.r, &b.times, float(((s >> 12 & 4095) / 4095. - .5) * 1.5), s, b.bed}); }
            if (deep < 12) find(kit, c.part, a, cu, cv, cw, deep + 1); }
        if (isHouse && !deep) { for (Outer& o : outer) if (o.to > 90) { o.front = -1; o.to = bedtime((o.seed >> 18 & 1023) / 1023.); } }      // a door that hangs on the city itself: a home's hour. Never all lamps against all shops of the city
        else if (isHouse) for (size_t i = (together(rooms0), outer0); i < outer.size(); ++i) { Outer& o = outer[i];      // all of one house, so shops and rooms found since then are its own
            double least = o.front == -2 ? 4 : 3.2; o.front = -1; least *= least; for (size_t k = shops0; k < all.size(); ++k) { const P d = o.at - (all[k].gate + all[k].gv * .8); const double q = d.dot(d); if (!all[k].empty && q < least) { least = q; o.front = int(k); } }
            if (o.front >= 0) { o.to = 0; continue; } if (upper.size() > rooms0) { double last = 0; for (size_t k = rooms0; k < upper.size(); ++k) last = std::max(last, upper[k].to); o.to = last > 0 ? last : bedtime((o.seed >> 18 & 1023) / 1023.); } else o.to = bedtime((o.seed >> 18 & 1023) / 1023.);      // the home's own hour, by the same rule as its rooms
            }
    }
    // When a home's room goes dark, q 0..1: as home-rooms.hpp has it (dusk 21.5): children's hour for 15 in 100, 22.6 to 23.8 for most, one in twelve stays up until 0.2 to 4.5.
    static bool ownHours() { static const bool on = [] { const char* q = std::getenv("PERI_CIV_BEDTIMES"); return q && *q && *q != '0'; }(); return on; }
    static double sleeps(double q) { return q < .2 ? 20.5 + 1.5 * q / .2 : q < .88 ? 22. + 2.5 * (q - .2) / .68 : q < .96 ? 24.5 + 1.3 * (q - .88) / .08 : 25.8 + 3 * (q - .96) / .04; }
    // The rooms of one house, found since `first`: neighbours on a storey (within 5.2 m) make a home of one to three rooms.
    void together(size_t first) { if (!ownHours()) return; std::vector<char> had(upper.size() - first, 0);
        for (size_t a = first; a < upper.size(); ++a) if (!had[a - first]) { std::vector<size_t> home{a}; had[a - first] = 1; const unsigned s = hash(upper[a].at), z = s * 2246822519u ^ (s >> 13); const auto r = [&](int k) { unsigned e = (z + unsigned(k) * 0x9e3779b9u) * 3266489917u; e ^= e >> 15; e *= 668265263u; return (e >> 12) / 1048575.; };
            const size_t most = 1 + size_t(r(0) * 2.999); for (size_t b = a + 1; b < upper.size() && home.size() < most; ++b) if (!had[b - first]) { const P d = upper[b].at - upper[home.back()].at; if (std::abs(d.y) < .6 && d.dot(d) < 5.2 * 5.2) { home.push_back(b); had[b - first] = 1; } }
            const double from = 17 + 2.4 * r(1), bed = sleeps(r(2)); const bool out = r(3) < .1;
            for (size_t k = 0; k < home.size(); ++k) { Upper& u = upper[home[k]]; const double e = r(4 + int(k)), g = r(8 + int(k)); if (out) { u.from = u.to = 0; continue; }
                if (k == 0) { u.from = from; u.to = bed - .15 * e; } else if (k == 1) { u.from = from + .3 * g; u.to = std::max(from + .8, std::min(19.8 + 3 * e, bed - .2)); } else { u.from = bed - .25 - .6 * g; u.to = std::min(27.9, bed + .1 + .35 * e); } } } }
    static double bedtime(double q) { return q < .15 ? 21.0 + 4 * q : q < .92 ? 22.6 + 1.2 * (q - .15) / .77 : 24.2 + 4.3 * (q - .92) / .08; }
    static unsigned hash(P a) { return (unsigned(int(a.x * 13) * 73856093) ^ unsigned(int(a.y * 13) * 19349663) ^ unsigned(int(a.z * 13) * 83492791)) * 2654435761u; }
    template <class Kit> static int outside(const Kit& kit, int p) {      // 1: a house door with its lamp, 2: goods and awning before a shop, 0: neither
        for (const auto* k : {&kit.kit.old, &kit.kit.late}) for (int l : k->leaf) if (l == p) return 1;
        for (const auto& s : kit.lib.shops.stands) for (int l : s) if (l == p) return 2; return 0; }
    // Some lamps must burn all night: taken in a fixed order, homes first, every lamp that has none of these within 7.5 m becomes one; all others keep hours. So no outside lamp is farther than 7.5 m from one, night after night the same.
    void nightLamps(double apart = 7.5) { std::vector<int> order; for (size_t i = 0; i < outer.size(); ++i) order.push_back(int(i)); std::sort(order.begin(), order.end(), [&](int a, int b) { const Outer &p = outer[size_t(a)], &q = outer[size_t(b)]; const bool x = p.front < 0, y = q.front < 0; return x != y ? x : p.seed != q.seed ? p.seed < q.seed : a < b; });
        Grid kept; for (int i : order) { Outer& o = outer[size_t(i)]; bool near_ = false; for (int k : kept.of(o.at)) { const P d = outer[size_t(k)].at - o.at; near_ |= d.dot(d) < apart * apart; } if (!near_) { kept.put(o.at, apart, i); o.front = -1; o.to = 99; } } }
    int outerAt(P p) const { for (int i : outers.of(p)) { const P d = p - outer[size_t(i)].at; if (d.dot(d) < outer[size_t(i)].r * outer[size_t(i)].r) return i; } return -1; }
    // after dark only; lamps this list doesn't know (gates, stairs, street) always burn
    bool outerOn(int i, double hour) const { if (i < 0 || !doorHours()) return true; const Outer& o = outer[size_t(i)]; if (o.to > 90) return true; const double h = count(hour); if (o.front < 0) return h >= 12 && h < o.to; const Front& f = all[size_t(o.front)]; return h >= f.open - .4 && h < f.close + .5; }
    bool within(const Front& f, P p, double more = .06) const { const P d = p - f.at; const double x = d.dot(f.u) / f.u.dot(f.u), y = d.dot(f.v) / f.v.dot(f.v), z = d.dot(f.w) / f.w.dot(f.w); return std::abs(x) < 1.5 + more && y > -more && y < 2.95 + more && z > .4 - more && z < 3 + more; }
    int roomAt(P p) const { for (int i : rooms_.of(p)) { const Upper& r = upper[size_t(i)]; const P d = p - (r.at + r.v * 1.45); if (d.dot(d) < r.reach * r.reach && std::abs(d.dot(r.u) / r.u.dot(r.u)) < 1.56 && std::abs(d.dot(r.v) / r.v.dot(r.v)) < 1.5 && std::abs(d.dot(r.w) / r.w.dot(r.w)) < 1.8) return int(i); } return -1; }
    bool upperOn(int i, double hour) const { const double h = count(hour); return h >= upper[size_t(i)].from && h < upper[size_t(i)].to; }
    int at(P p) const { for (int i : fronts.of(p)) { const Front& f = all[size_t(i)]; const P d = p - f.middle(); if (d.dot(d) < f.reach * f.reach && within(f, p)) return i; } return -1; }
    // the front a sign belongs to: the nearest within r metres of the middle of its opening; -1 none
    int near(P p, double r = 3.5) const { int best = -1; r = std::min(r, 3.5); double least = r * r; for (int i : gates.of(p)) { const Front& f = all[size_t(i)]; const P d = p - (f.gate + f.gv * 1.9); const double q = d.dot(d); if (q < least) { least = q; best = i; } } return best; }      // r at most 3.5, as the grid is made
    int homeAt(P p) const { if (homes.empty()) return -1; for (int e = 0; e < 27; ++e) { const auto c = homeCell.find(cellOf(step(p.x + (e % 3 - 1) * .4), step(p.y + (e / 3 % 3 - 1) * .4), step(p.z + (e / 9 - 1) * .4))); if (c == homeCell.end()) continue; for (int i : c->second) { const HomeLamp& l = homes[size_t(i)]; const P d = p - l.at; if (d.dot(d) < l.r * l.r) return i; } } return -1; }
    static double round_(double h) { while (h >= 28) h -= 24; while (h < 4) h += 24; return h; }      // the day as a circle, 4 .. 28
    // Homes switch only every 3 minutes of the game: with tens of thousands of lamps one of them turns at almost every instant, and each time all lists of lamps are made again.
    static constexpr double STEPS = 20; static double held(double h) { return std::floor(h * STEPS) / STEPS; } static double next(double t) { return std::ceil(t * STEPS) / STEPS; }
    static float roomReach() { static const float r = [] { const char* p = std::getenv("PERI_CIV_ROOMREACH"); return p ? float(std::atof(p)) : 12.f; }(); return r; }      // metres a lamp in a home reaches (60 for others): its room and the paving before the window; the light fades over the last third
    static double wakeFrom(const HomeLamp& l) { return 21.4 + .8 * (l.home >> 20 & 255) / 255.; }
    double homeStrength(int i, double hour) const { const HomeLamp& l = homes[size_t(i)]; const double h = round_(held(hour)); if (l.wake && ((h >= wakeFrom(l) && h < l.wake) || h + 24 < l.wake)) return 1; const double x = round_(h - l.own); for (size_t k = 0; k + 1 < l.times->size(); k += 2) if (x >= (*l.times)[k] && x < (*l.times)[k + 1]) return 1; return 0; }
    // For the light: 0 .. 1 for lamp i of Place::lamps. All of these only read, so any number of threads may ask at once; they depend on place, seed and game time alone.
    double strength(size_t lamp, double hour) const { return lamp < ofHome.size() && ofHome[lamp] >= 0 ? homeStrength(ofHome[lamp], hour) : burns(lamp, hour) ? 1. : 0.; }
    bool in(size_t i, P lo, P hi) const { const P& p = spot[i]; return p.x >= lo.x && p.y >= lo.y && p.z >= lo.z && p.x <= hi.x && p.y <= hi.y && p.z <= hi.z; }
    std::uint64_t lampState(P lo, P hi, double hour) const { std::uint64_t s = 0x9e3779b97f4a7c15ull; for (size_t i = 0; i < spot.size(); ++i) if (in(i, lo, hi) && burns(i, hour)) { std::uint64_t h = (i + 1) * 0xbf58476d1ce4e5b9ull; h ^= h >> 29; h *= 0x94d049bb133111ebull; s ^= h ^ (h >> 32); } return s; }      // changes when a lamp in the region switches
    // The lamps whose state at `to` differs from that at `from`, going forward in time, also past midnight: only lamps with a switch time in between are asked.
    void switched(double from, double to, std::vector<int>& out) const { const double a = count(from), b = count(to); const size_t first = out.size(); const auto part = [&](double lo, double hi) { for (auto i = std::upper_bound(day.begin(), day.end(), std::pair<double, int>{lo, 1 << 30}); i != day.end() && i->first <= hi; ++i) out.push_back(i->second); };
        if (b >= a) part(a, b); else { part(a, 28); for (size_t i = 0; i < spot.size(); ++i) if (burns(i, 27.9999 - 24) != burns(i, 4)) out.push_back(int(i)); part(3.9, b); }
        std::sort(out.begin() + long(first), out.end()); out.erase(std::unique(out.begin() + long(first), out.end()), out.end()); out.erase(std::remove_if(out.begin() + long(first), out.end(), [&](int i) { return burns(size_t(i), from) == burns(size_t(i), to); }), out.end()); }
    std::vector<int> changed(double from, double to) const { std::vector<int> q; switched(from, to, q); return q; }
    std::vector<std::pair<double, int>> day;      // every switch of the day in order of time
    template <class Take> void timesOf(size_t i, Take take) const { if (i < ofHome.size() && ofHome[i] >= 0) { const HomeLamp& l = homes[size_t(ofHome[i])]; for (float t : *l.times) take(next(round_(t + l.own))); if (l.wake) { take(next(wakeFrom(l))); take(next(round_(l.wake))); } } else if (ofRoom[i] >= 0) { take(upper[size_t(ofRoom[i])].from); take(upper[size_t(ofRoom[i])].to); } else if (ofOuter[i] >= 0) { const Outer& o = outer[size_t(ofOuter[i])]; if (o.front >= 0) { take(all[size_t(o.front)].open - .4); take(all[size_t(o.front)].close + .5); } else if (o.to < 90) { take(12.); take(o.to); } } else if (ofLamp[i] >= 0) { const Front& f = all[size_t(ofLamp[i])]; take(f.open - .4); take(double(f.close)); take(double(f.close) + f.clean); } }
    double nextSwitch(P lo, P hi, double hour) const { const double now = count(hour); double next = 28; const auto take = [&](double t) { if (t > now + 1e-9 && t < next) next = t; };      // hours counted 4 .. 28; 28 = ask again then
        for (size_t i = 0; i < spot.size(); ++i) if (in(i, lo, hi)) timesOf(i, take); return next; }
    // In every group of about twenty neighbouring homes somebody is up at night: ill, with a baby, on a shift, reading. One lamp by a bed or a seat burns on, in one of three until morning (6:18), else until 1:30 to 4.
    void wakes() { std::vector<std::pair<unsigned, std::vector<int>>> group; for (size_t i = 0; i < homes.size(); ++i) { if (group.empty() || group.back().first != homes[i].home) group.push_back({homes[i].home, {}}); group.back().second.push_back(int(i)); }
        for (size_t a = 0; a < group.size(); a += 20) { const size_t n = std::min<size_t>(20, group.size() - a); const unsigned q = hash(homes[size_t(group[a].second[0])].at); if (n < 20 && (q >> 7) % 20 >= n) continue; const auto& g = group[a + (q >> 9) % n].second; int best = g[0]; for (int i : g) if (homes[size_t(i)].bed) { best = i; break; } homes[size_t(best)].wake = (q >> 15) % 3 == 0 ? 30.3f : 25.5f + 2.5f * float(q >> 17 & 255) / 255.f; } }
    void lamps(const std::vector<P>& where) { grids(); nightLamps(); wakes(); spot = where; ofHome.clear(); for (const P& p : where) ofHome.push_back(homeAt(p)); ofLamp.clear(); ofRoom.clear(); ofOuter.clear(); for (const P& p : where) { const int i = at(p); ofRoom.push_back(i < 0 ? roomAt(p) : -1); ofOuter.push_back(i < 0 && ofRoom.back() < 0 ? outerAt(p) : -1); ofLamp.push_back(i); if (i >= 0) all[size_t(i)].lamp.push_back(int(ofLamp.size()) - 1); } day.clear(); for (size_t i = 0; i < spot.size(); ++i) timesOf(i, [&](double v) { double q = v; while (q >= 28) q -= 24; day.push_back({q, int(i)}); }); std::sort(day.begin(), day.end()); }
    bool burns(size_t lamp, double hour) const { if (lamp < ofHome.size() && ofHome[lamp] >= 0) return homeStrength(ofHome[lamp], hour) > 0; if (lamp < ofRoom.size() && ofRoom[lamp] >= 0) return upperOn(ofRoom[lamp], hour); if (lamp < ofOuter.size() && ofOuter[lamp] >= 0) return outerOn(ofOuter[lamp], hour); if (lamp >= ofLamp.size() || ofLamp[lamp] < 0) return true; const Front& f = all[size_t(ofLamp[lamp])]; const size_t which = size_t(std::find(f.lamp.begin(), f.lamp.end(), int(lamp)) - f.lamp.begin()); return lampOn(f, which, hour); }
    bool byDay(P p, double hour) const { return at(p) >= 0 && burnsAt(p, hour); }
    bool burnsAt(P p, double hour) const { if (const int k = homeAt(p); k >= 0) return homeStrength(k, hour) > 0; const int i = at(p); if (i < 0) { const int r = roomAt(p); return r < 0 ? outerOn(outerAt(p), hour) : upperOn(r, hour); } const Front& f = all[size_t(i)]; for (size_t k = 0; k < f.lamp.size(); ++k) if (lampOn(f, k, hour)) return true; return false; }      // tidying: all of its lamps look lit, only one gives light; nobody sees in then
    // Dust on what lies level in an empty room: 0..1
    double dustAt(P p, P up) const { if (up.y < .15) return 0; for (int i : fronts.of(p)) { const Front& f = all[size_t(i)]; if (!f.empty) continue; const P d = p - f.middle(); if (d.dot(d) < f.reach * f.reach && within(f, p)) return f.dust * std::min(1., (up.y - .15) / .55); } return 0; }
};
// The moving part. Axes: x along the front, y up, z inwards, metres (the kit's stretch is already in the sizes). Origin: middle of the sill.
struct Shutter final : Form {
    double hw, top, foot, down; int kind; P paint; double x0, x1, y0, y1;      // kind 0: steel slats, 1: boards on a tackle, 2: canvas; x0..y1: the opening it closes
    static constexpr double Z = .024;
    Shutter(const Front& f, double hour) {
        const double w = std::sqrt(f.gu.dot(f.gu)), h = std::sqrt(f.gv.dot(f.gv)); const double open[3][4] = {{-1.42, 1.42, .03, 2.62}, {-.75, .75, 1.02, 2.05}, {.28, 1.22, .04, 2.10}};      // as in ShopFronts::makeRails
        const double* o = open[std::clamp(f.face, 0, 2)]; x0 = o[0] * w; x1 = o[1] * w; y0 = o[2] * h; y1 = o[3] * h; hw = (x1 - x0) / 2; top = y1; foot = y0; const unsigned s = f.seed * 2654435761u; kind = f.face == 0 ? (s >> 8) % 5 < 3 ? 0 : 1 : 1;
        static const P colours[6] = {{.30, .31, .32}, {.20, .27, .29}, {.33, .26, .17}, {.24, .29, .22}, {.36, .33, .28}, {.29, .17, .13}}; const double age = .8 + .4 * ((s >> 16) & 255) / 255.; paint = (kind == 1 ? P{.25, .16, .09} : colours[(s >> 12) % 6]) * age;
        down = shutter(f, hour) * (top - foot); lo = {x0, top - down - .01, -Z - .01}; hi = {x1, top + .01, Z + .01};
    }
    bool shown() const { return down > .02; }
    bool trace(P o, P d, double from, double far, double pixel, FormHit& h) const override {
        const double b = top - down; double t0 = from, t1 = far; int axis = -1; const double lo_[3] = {x0, b, -Z}, hi_[3] = {x1, top, Z}, p[3] = {o.x, o.y, o.z}, q[3] = {d.x, d.y, d.z};
        for (int i = 0; i < 3; ++i) { if (std::abs(q[i]) < 1e-12) { if (p[i] < lo_[i] || p[i] > hi_[i]) return false; continue; } double a = (lo_[i] - p[i]) / q[i], c = (hi_[i] - p[i]) / q[i]; if (a > c) std::swap(a, c); if (a > t0) { t0 = a; axis = i; } t1 = std::min(t1, c); }
        if (t0 > t1 || axis < 0) return false;
        h = FormHit{}; h.t = t0; P n{0, 0, 0}; (axis == 0 ? n.x : axis == 1 ? n.y : n.z) = q[axis] > 0 ? -1 : 1; h.flat = h.normal = n; h.colour = paint; h.rough = kind == 0 ? .45 : .75; h.metal = 0;
        if (axis == 2) { const P s = o + d * t0; const double wide = std::max(1e-4, t0 * pixel), step = kind == 0 ? .085 : .165, along = kind == 0 ? top - s.y : s.x - x0, at = along / step - std::floor(along / step);      // slats lie, boards stand
            const double fade = std::clamp(1.5 - wide / (.25 * step), 0., 1.), g = std::clamp(1 - std::min(at, 1 - at) * step / std::max(kind == 0 ? .012 : .005, wide), 0., 1.);
            const double one = std::floor(along / step), r = one * 12.9898 - std::floor(one * 12.9898 / 6.2831853) * 6.2831853, tone = 1 + (kind == 0 ? .05 : .22) * (r / 3.14159265 - 1) * fade;
            h.colour = h.colour * (tone * (1 - .72 * g * fade));
            if (kind == 0) { const double slope = (at - .5) * .7 * fade; h.normal = P{0, slope, n.z}.unit(); }
            const double low = std::clamp(1 - (s.y - foot) / .35, 0., 1.); h.colour = h.colour * (1 - .35 * low * low);      // splashes at the foot
            if (s.y < b + .06) { h.colour = P{.16, .15, .14}; h.rough = .5; } }      // the rail at its lower edge
        return true;
    }
};
// A shop's sign while the shop is shut: the same thing with its light off. It is no glow::Bright, so it throws no light and shines in no air.
struct Dark final : Form {
    std::shared_ptr<const Form> of; explicit Dark(std::shared_ptr<const Form> f) : of(std::move(f)) { lo = of->lo; hi = of->hi; }
    bool trace(P o, P d, double from, double far, double pixel, FormHit& h) const override { if (!of->trace(o, d, from, far, pixel, h)) return false; h.glow = {0, 0, 0}; return true; }
    bool blocks(P o, P d, double from, double far, double pixel) const override { return of->blocks(o, d, from, far, pixel); }
    const civ::Tree* solids()const override{return of->solids();}bool others(P o,P d,double from,double far)const override{return of->others(o,d,from,far);}unsigned long long othersNear(P o,P d,double far,double r)const override{return of->othersNear(o,d,far,r);}bool othersOf(unsigned long long parts,P o,P d,double from,double far)const override{return of->othersOf(parts,o,d,from,far);}
};
// Where a front's shutter stands now: a roller stays in its rails, a door leaf turns on its hinge out over the boards beside it.
struct Stands { std::shared_ptr<const Shutter> form; P at; double c, s; };
inline Stands stands(const Front& f, double hour) {
    const double k = 1 / std::sqrt(f.gu.dot(f.gu)); Stands r{nullptr, f.gate, f.gu.x * k, -f.gu.z * k};
    if (f.face != 2) { auto m = std::make_shared<Shutter>(f, hour); if (m->shown()) r.form = std::move(m); return r; }
    Front shut = f; shut.empty = true; auto m = std::make_shared<Shutter>(shut, hour); const double hinge = m->x0, a = (1 - shutter(f, hour)) * 2.95; m->x1 -= m->x0; m->x0 = 0; m->hi.x = m->x1; m->lo.x = 0;
    r.at = f.gate + f.gu * (k * hinge) - f.gw * (.05 / std::sqrt(f.gw.dot(f.gw))); const double c = r.c, q = r.s; r.c = c * sure::cos(a) - q * sure::sin(a); r.s = q * sure::cos(a) + c * sure::sin(a); r.form = std::move(m); return r;
}
// For a store of lamp light (ac1fd94e49f5e7997): everything a shutter can ever cover, as one cuboid in the city's own metres, and its state as a whole number.
// The search for lamps leaves these bodies out: every one of them is a shops::Shutter among the forms, nothing else is (isShutter). A front behind panes has no shutter: none = true.
struct Swept { P c, h; double cosTurn = 1, sinTurn = 0; bool none = false; };      // the cuboid's own x axis in the city: {cosTurn, 0, -sinTurn}, its z axis: {sinTurn, 0, cosTurn}
inline bool isShutter(const Form* f) { return dynamic_cast<const Shutter*>(f) != nullptr; }
inline Swept swept(const Front& f) {
    Swept r; if (f.glass) { r.none = true; return r; } Front shut = f; shut.empty = true; const Shutter m(shut, 12); const double k = 1 / std::sqrt(f.gu.dot(f.gu)); const P x = f.gu * k, z = f.gw * (1 / std::sqrt(f.gw.dot(f.gw))); r.cosTurn = x.x; r.sinTurn = -x.z; constexpr double more = .02;
    if (f.face != 2) { r.c = f.gate + x * ((m.x0 + m.x1) / 2) + P{0, (m.y0 + m.y1) / 2, 0}; r.h = {(m.x1 - m.x0) / 2 + more, (m.y1 - m.y0) / 2 + more, Shutter::Z + more}; return r; }
    const double wide = m.x1 - m.x0; r.c = f.gate + x * m.x0 - z * (.05 + wide / 2) + P{0, (m.y0 + m.y1) / 2, 0}; r.h = {wide + Shutter::Z + more, (m.y1 - m.y0) / 2 + more, wide / 2 + Shutter::Z + more}; return r;      // a door leaf: the half circle round its hinge, in front of the wall
}
// Thousandths of the way down. Changes only while the shutter moves: 25 seconds of GAME time, which are 0.14 s of real time at 494 s a day.
inline int shutterState(const Front& f, double hour) { return int(std::lround(shutter(f, hour) * 1000)); }
}  // namespace civcity::shops
