// Furnished shops behind the open fronts of the house kit, instead of its four bare rooms. put-shops.py wires it into a copy of the kit.
// One set of rooms for the whole library: every trade in several versions, each an ordinary part, placed as a copy. Lamps are the kit's Lamp bodies, so the
// engine finds and lights them like all others (its lamp surface is 2,500 cd/m2; these lamps are sized for 7,000, so today they give about a third of the wanted light).
// Right before each room the kit places the rails of its shutter (rails[face]). The engine (civ-shops.hpp) finds a front by this pair and reads its hours, trade and dust from
// known(): the shutter itself moves, so it is no part of the house. Tight lanes, where the kit had only shut gates, get small things in one bay of ten: a window, a door.
#ifndef CIV_SHOP_FRONTS      // a guard by name: the same file may lie in the kit and beside the homes
#define CIV_SHOP_FRONTS
#include "open-rooms.hpp"
#include "upstairs.hpp"
#include <cstdlib>
#include <map>
namespace civ {
struct ShopFronts {
    // The switch for all rooms (shops, rooms upstairs, homes, bath house, hours): PERI_CIV_ROOMS=1. Without it nothing of it is made and the houses are those of the bare kit.
    static bool on() { static const bool o = [] { const char* p = std::getenv("PERI_CIV_ROOMS"); return p && *p == '1'; }(); return o; }
    static constexpr int VERSIONS = 6, SPARE = 2, SMALLS = 5;                            // SPARE: empty rooms per use
    std::vector<int> part[open_rooms::TRADE_COUNT], spare[4];
    int made = 0;                                                             // parts added to the library
    struct Known { int trade; bool empty; float open, close, clean, dust, signLeft; int face; open_rooms::Desk desk; };
    std::map<int, Known> all; std::vector<int> small[4]; std::vector<int> stands[open_rooms::TRADE_COUNT]; int rails[3] = {-1, -1, -1};
    Upstairs up;
    const Known* known(int p) const { const auto i = all.find(p); return i == all.end() ? nullptr : &i->second; }
    int railsOf(int p) const { for (int i = 0; i < 3; ++i) if (rails[i] == p && p >= 0) return i; return -1; }

    static int mat(open_rooms::Stuff s, float t) {
        using S = open_rooms::Stuff; const auto one = [&](std::initializer_list<int> l) { const int n = int(l.size()), i = std::min(n - 1, int(t * float(n))); return *(l.begin() + (i < 0 ? 0 : i)); };
        switch (s) {
        case S::Wood: case S::Board: return Timber; case S::DarkWood: case S::Log: return Bark; case S::Metal: return Hull; case S::Iron: case S::Coal: return Dark; case S::Brass: return Bronze;
        case S::Enamel: return one({Hull, Bone, Indigo, Olive}); case S::Ceramic: return one({Bone, Ceramic, Clay}); case S::Glass: return one({Ceramic, Olive}); case S::Cloth: return one({Indigo, Saffron, Wool, Olive, Cloth});
        case S::Wool: return one({Wool, Indigo, Olive, Saffron}); case S::Leather: return one({Bark, Rust}); case S::Paper: return one({Bone, Wool, Bone}); case S::Straw: case S::Bread: return one({Saffron, Timber}); case S::Fruit: return one({Coat, Saffron, Olive});
        case S::Root: return one({Clay, Saffron}); case S::Leaf: return Olive;      // not Leaf: the engine leaves that one out of parts
        case S::Fish: return one({Hull, Plate}); case S::Wax: return Bone; case S::Stone: return Granite; case S::Peat: return Earth; case S::Sack: case S::Rope: return Wool; case S::Ice: return White; case S::Clay: return Clay;
        case S::Ember: return Coat; case S::LampGlass: return Lamp; }
        return Timber;
    }
    static void copy(Build& b, const open_rooms::Room& r) {
        for (const open_rooms::Body& o : r.bodies) {
            if (o.shown == open_rooms::Shown::Closed) continue;
            const P c{o.c.x, o.c.y, o.c.z}; const int m = mat(o.stuff, o.tint);
            switch (o.shape) {
            case open_rooms::Shape::Box: { Solid& q = b.put(Box, c, {o.h.x, o.h.y, o.h.z}, m); if (o.turn != 0) { const double s = o.turn, k = std::sqrt(1 - s * s); q.u = {k, 0, -s}; q.w = {s, 0, k}; } break; }
            case open_rooms::Shape::Ball: b.put(Oval, c, {o.h.x, o.h.y, o.h.z}, m); break;
            case open_rooms::Shape::CylY: b.put(Cylinder, c, {o.h.x, o.h.y, o.h.z}, m); break;
            case open_rooms::Shape::CylX: { Solid& q = b.put(Cylinder, c, {o.h.y, o.h.x, o.h.z}, m); q.v = {1, 0, 0}; q.u = {0, -1, 0}; q.w = {0, 0, 1}; break; }
            case open_rooms::Shape::CylZ: { Solid& q = b.put(Cylinder, c, {o.h.x, o.h.z, o.h.y}, m); q.v = {0, 0, 1}; q.u = {1, 0, 0}; q.w = {0, -1, 0}; break; }
            }
        }
        for (const open_rooms::Person& p : r.people) if (p.pose != open_rooms::Pose::Sit) b.person(p.at.x, p.at.y, p.at.z);      // the kit's stand-ins; off when the engine brings its own people (Kit::people)
    }
    // Walls of a shop in use: boards, or paint on the plaster. It fills the gap the kit leaves beside a room, so shelves stand against something.
    static void lining(Build& b, uint32_t place, float wealth) {
        open_rooms::Dice d{place * 0x9E3779B97F4A7C15ull ^ 0x11A1ull}; d.next(); static constexpr int PAINT[6] = {Olive, Clay, Indigo, Saffron, Clay, Olive}; const float q = d.u(); const int m = q < .5f ? Timber : q < .5f + .15f * (1 - wealth) ? int(Bark) : PAINT[d.n(6)];
        b.box(-1.6, 1.6, .0, 2.9, 2.955, 2.99, m); for (int e : {-1, 1}) b.box(e > 0 ? 1.455 : -1.6, e > 0 ? 1.6 : -1.455, .0, 2.9, -.30, 2.955, m);
        if (m == Timber || m == int(Bark)) { for (int i = 1; i < 12; ++i) b.box(-1.45 + .2417 * i - .004, -1.45 + .2417 * i + .004, 0, 2.9, 2.950, 2.956, Dark); for (int e : {-1, 1}) for (int i = -3; i < 10; ++i) b.box(e * 1.453 - .003, e * 1.453 + .003, 0, 2.9, .5 + .2455 * i - .004, .5 + .2455 * i + .004, Dark); }      // joints between the boards
    }
    template <class Lib> void make(Lib& lib) {                               // the gorge: cold, little firewood
        if (made || !on()) return; const size_t before = lib.f.part.size(); Build b;
        for (int u = 0; u < 4; ++u) for (uint32_t i = 0, full = 0; i < 6000 && !full; ++i) {
            open_rooms::Cause c; c.street = 4711; c.place = i; c.use = open_rooms::Use(u); c.lane = open_rooms::Lane::Main; c.cold = .85f; c.wood = .3f;
            open_rooms::Dice d{c.street * 31 + i * 7 + uint64_t(u)}; d.next(); c.wealth = d.r(.15f, .95f); c.tidy = d.r(.1f, .95f);
            const open_rooms::Room r = open_rooms::make(c); std::vector<int>& to = r.empty() ? spare[u] : part[r.trade];
            if (int(to.size()) < (r.empty() ? SPARE : VERSIONS)) { copy(b, r); if (!r.empty()) { lining(b, c.place * 5 + uint32_t(u), c.wealth); copy(b, open_rooms::doorway(r.trade, uint32_t(part[r.trade].size()))); } to.push_back(lib.f.add(b.take())); note(to.back(), r); }
            full = int(spare[u].size()) >= SPARE; for (int t = 0; t < open_rooms::TRADE_COUNT; ++t) if (open_rooms::TRADES[t].use == c.use) full = full && int(part[t].size()) >= VERSIONS; }
        for (int u = 0; u < 3; ++u) for (uint32_t i = 0; int(small[u].size()) < SMALLS && i < 200; ++i) {      // small things of tight lanes
            open_rooms::Cause c; c.street = 4712; c.place = i; c.use = open_rooms::Use(u); c.lane = open_rooms::Lane::Poor; c.small = true; c.cold = .85f; c.wood = .3f;
            open_rooms::Dice d{c.street * 31 + i * 7 + uint64_t(u)}; d.next(); c.wealth = d.r(.05f, .3f); c.tidy = d.r(.2f, .9f);
            const open_rooms::Room r = open_rooms::make(c); copy(b, r); lining(b, c.place * 5 + uint32_t(u), c.wealth); small[u].push_back(lib.f.add(b.take())); note(small[u].back(), r); }
        for (int t = 0; t < open_rooms::TRADE_COUNT; ++t) for (uint32_t v = 0; v < 2; ++v) { static const bool put_=[]{const char* q=std::getenv("PERI_CIV_WARES");const char* rooms=std::getenv("PERI_CIV_ROOMS");return !(q&&*q=='0')&&rooms&&*rooms=='1';}(); if (!put_) copy(b, open_rooms::outside(t, v)); awning(b, t, v); if (b.all.empty()) b.put(Oval, {0, .001, 0}, {.0004, .0004, .0004}, Dark); stands[t].push_back(lib.f.add(b.take())); }      // goods on the street
        for (int k = 0; k < 3; ++k) { frame(b, k); rails[k] = lib.f.add(b.take()); }
        up.make(lib, [](Build& to, const open_rooms::Room& r) { copy(to, r); });      // real rooms behind some windows of the upper storeys
        made = int(lib.f.part.size() - before); lib.later += made;           // houses keep their own dice
    }
    void note(int p, const open_rooms::Room& r) { all[p] = {r.trade, r.empty(), r.open, r.close, r.clean, r.dust, r.signLeft, int(r.face), r.desk}; }
    // Rails 3 m wide and 2.76 m high, .3 m back in the opening, street at -z; the kit stretches them. Openings as in civ-shops.hpp: 0 all of it, 1 a window to serve through, 2 a door.
    // Over the goods, as the kit had it: cloth before shops and tea houses, sheet metal before workshops and stores, about two fronts in three; before tea houses two of the kit's small lamps under it.
    static void awning(Build& b, int trade, uint32_t v) {
        const int use = int(open_rooms::TRADES[trade].use); if (use != 2 && v == 1 && trade % 3 != 0) return; const double y = 2.95 + .1 * (trade % 3), o = 1.25 + .1 * ((trade + int(v)) % 4);
        if (use == 1 || use == 3) { b.loft(y - .05, y + .06, {0, -o / 2, 1.7, o / 2}, {0, -o / 2, 1.66, o / 2 - .05}, trade & 1 ? Plate : Rust); for (int e : {-1, 1}) b.rod({e * 1.5, y - .05, -o + .1}, {e * 1.5, y - 1.1, 0}, .03, Dark); }
        else { static constexpr int CLOTHS[4] = {Cloth, Indigo, Olive, Saffron}; const int m = CLOTHS[(trade + 2 * int(v)) % 4]; const double l = std::sqrt(o * o + .62 * .62), c = o / l, k = .62 / l; Solid& q = b.put(Box, {0, y - .31, -o / 2}, {1.7, .006, l / 2}, m); q.v = {0, c, -k}; q.w = {0, k, c};
            b.rod({-1.7, y - .62, -o}, {1.7, y - .62, -o}, .03, Bronze); for (int e : {-1, 1}) b.rod({e * 1.6, y - .62, -o}, {e * 1.6, y - .9, 0}, .025, Dark); for (int i = 0; i < 9; ++i) { const double x = -1.7 + .3778 * i; b.box(x + .004, x + .3738, y - .80 - .018 * (i * 5 % 3), y - .61, -o - .036, -o - .030, m); } }
        if (use == 2) for (int e : {-1, 1}) { const P p{e * .8, 2.22, -.75}; const double r = .07, up = y - .62 * .75 / o - .01; b.rod({p.x, p.y + r * 1.8, p.z}, {p.x, up, p.z}, .01, Dark); b.dome(p.x, p.z, p.y - r * .35, p.y + r * 1.45, r * 2.1, r * 1.8, r * .16, e > 0 ? Copper : Clay); b.drum(p.x, p.z, p.y + r * 1.35, p.y + r * 1.9, r * .5, r * .5, Dark); b.put(Oval, p, {r * .85, r, r * .85}, Lamp); }
    }
    static void frame(Build& b, int face) {
        for (int e : {-1, 1}) b.box(e > 0 ? 1.42 : -1.5, e > 0 ? 1.5 : -1.42, 0, 2.76, -.05, .10, face ? Timber : Dark); b.box(-1.5, 1.5, 2.64, 2.76, -.05, .15, face ? Timber : Dark); b.box(-1.5, 1.5, -.05, .025, -.12, .12, Granite);
        if (!face) { for (int e : {-1, 1}) b.box(e > 0 ? 1.385 : -1.42, e > 0 ? 1.42 : -1.385, .03, 2.64, -.045, -.03, Rust); return; }
        const double x0 = face == 1 ? -.75 : .28, x1 = face == 1 ? .75 : 1.22, y0 = face == 1 ? 1.02 : .04, y1 = face == 1 ? 2.05 : 2.10;
        for (int i = 0; i < 16; ++i) { const double a = -1.42 + .1775 * i, c = a + .1745, o = .005 * ((i * 7) % 4) / 3.; const auto board = [&](double p, double q, double lo, double hi) { if (q - p > .01 && hi - lo > .02) b.box(p, q, lo, hi, -.012 - o, .03, Timber); };
            const double l = std::clamp(x0, a, c), r = std::clamp(x1, a, c); board(a, l, .03, 2.64); board(l, r, .03, y0); board(l, r, y1, 2.64); board(r, c, .03, 2.64); }
        for (double y : {.32, 2.36}) b.box(-1.42, 1.42, y - .045, y + .045, .03, .055, Timber);
        for (int e : {-1, 1}) b.box(e > 0 ? x1 : x0 - .06, e > 0 ? x1 + .06 : x0, y0, y1 + .06, -.035, .045, Bark); b.box(x0, x1, y1, y1 + .06, -.035, .045, Bark);
        if (face == 1) { b.box(x0 - .1, x1 + .1, y0 - .05, y0, -.24, .16, Timber); for (int e : {-1, 1}) { b.rod({e * .62, y0 - .04, -.2}, {e * .62, y0 - .34, -.02}, .014, Dark); b.rod({e * .72, y1 + .30, -.03}, {e * .72, y1 + .12, -.42}, .010, Dark); } Solid& q = b.put(Box, {0, y1 + .17, -.24}, {.86, .012, .23}, Rust); q.v = {0, .928, -.371}; q.w = {0, .371, .928}; }      // a board to serve on, a tin roof over it
    }
    int smallAt(uint64_t house, int use, int bay) const { if (use > 2 || small[use].empty()) return -1; open_rooms::Dice d{house * 0x9E3779B97F4A7C15ull ^ 0x5A11ull}; d.next(); return small[use][size_t(d.n(SMALLS) + bay) % small[use].size()]; }
    static bool smallThing(uint64_t house, int bay) { if (!on()) return false; open_rooms::Dice d{house * 0x9E3779B97F4A7C15ull ^ (uint64_t(bay) << 20) ^ 0x5A12ull}; d.next(); return d.odds(.10f); }
    // house: serial number of the house; flat: 0.. along its front; bay: 0.. inside one flat. One flat is one trade, its bays are different versions; flats up to three apart never share a trade.
    struct Pick { int trade = -1, version = 0; bool empty = false; };
    Pick pick(uint64_t house, int use, int flat, int bay) const {
        int first = 0; while (int(open_rooms::TRADES[first].use) != use) ++first; int n = 0; while (first + n < open_rooms::TRADE_COUNT && int(open_rooms::TRADES[first + n].use) == use) ++n;
        open_rooms::Dice d{house * 0x9E3779B97F4A7C15ull ^ 0x540Full}; d.next(); const int a = d.n(n), v = d.n(VERSIONS); open_rooms::Dice e{house * 0x9E3779B97F4A7C15ull ^ (uint64_t(flat) << 24) ^ 0xE3F1ull}; e.next();
        Pick p; p.trade = first + (a + flat) % n; p.version = (v + bay + 2 * flat) % VERSIONS; p.empty = e.odds(1 / 25.f) && !(flat & 1); return p;      // one front in 50 to 25; never two flats side by side
    }
    int goods(uint64_t house, int use, int flat, int bay) const { const Pick p = pick(house, use, flat, bay); return p.empty ? -1 : stands[p.trade][size_t(p.version) % 2]; }      // -1: nothing stands before an empty shop
    int at(uint64_t house, int use, int flat, int bay) const { const Pick p = pick(house, use, flat, bay); const std::vector<int>& s = spare[use]; if (p.empty && !s.empty()) return s[size_t(p.version) % s.size()]; const std::vector<int>& q = part[p.trade]; return q.empty() ? -1 : q[size_t(p.version) % q.size()]; }
};
}  // namespace civ
#endif
