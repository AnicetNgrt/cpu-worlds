// Furnished open ground floors: shop, workshop, tea house, store. Stands alone: no kit, no engine.
// Room: x along the front, y up, z inwards, street at z = 0. Filled: x +-1.45, y 0..2.9, z .5..2.95.
// Everything follows from Cause; the hour changes only lamps, people and bodies marked Open/Closed.
// Only + - * / and sqrt, and every draw in its own statement, so that all compilers agree
// (build with -ffp-contract=off).
#ifndef CIV_OPEN_ROOMS      // a guard by name: the same file may lie in the kit and beside the homes
#define CIV_OPEN_ROOMS
#include <cmath>
#include <cstdint>
#include <vector>

namespace civ::open_rooms {

constexpr float X1 = 1.45f, Y1 = 2.9f, Z0 = .5f, Z1 = 2.95f;
constexpr int BODIES_MOST = 230;

enum class Use : uint8_t { Shop, Workshop, Tea, Store };
enum class Shape : uint8_t { Box, CylX, CylY, CylZ, Ball };
enum class Stuff : uint8_t { Wood, DarkWood, Board, Metal, Iron, Brass, Enamel, Ceramic, Glass, Cloth, Wool, Leather,
    Paper, Straw, Bread, Fruit, Root, Leaf, Fish, Wax, Stone, Peat, Log, Coal, Sack, Ember, LampGlass, Rope, Ice, Clay };
enum class Shown : uint8_t { Always, Open, Closed };
enum class Pose : uint8_t { Serve, Work, Sit, Warm };
enum class Why : uint8_t { InUse, Died, Moved, Damage, Rebuild };         // why a room stands empty
enum class Lane : uint8_t { Market, Main, Plain, Poor };   // Poor: poor lanes and courtyards
enum class Face : uint8_t { Wide, Hatch, Door };           // how the front opens: all of it, a window one is served through, one door in a boarded front

struct V3 { float x, y, z; };
struct Body {            // half sizes in h, also for cylinders and balls; turn = sine of a small turn about y (boxes only)
    V3 c, h; float turn, tint; Shape shape; Stuff stuff; Shown shown; uint8_t piece;
};
struct Lamp { V3 at; float lumens, radius, rgb[3]; bool shaded, night; };   // night: the one left on after closing
struct Person { V3 at; float dx, dz; Pose pose; float from, to; };
struct Desk { bool there = false; V3 at{0, 0, 0}; float dx = 0, dz = -1, w = 0, depth = 0, h = 0, behind = 0; };   // the counter: middle at floor height, where the keeper looks, sizes. The middle .4 m of its top stays clear
struct Cause {
    uint64_t street = 1;  // seed of the street
    uint32_t place = 0;   // number of the open front along the street: neighbours differ by one
    Use use = Use::Shop;
    float wealth = .5f, tidy = .5f, cold = .7f, wood = .5f;   // wood: how easily firewood is had here
    float dusk = 21.5f;   // local hour of dusk
    Lane lane = Lane::Plain;
    bool small = false;                     // a small thing of a poor lane, see smallThing(); its use comes from smallUse()
    bool rebuilt = false;                   // the whole house is being rebuilt: all its fronts stand empty together. Set by whoever plans the houses
};
struct Room {
    std::vector<Body> bodies; std::vector<Lamp> lamps; std::vector<Person> people;
    int trade = 0, layout = 0, fuel = -1; bool stove = false, stoveWanted = false, curtain = false;
    float lux = 0, open = 0, close = 0;   // lux: target on a plane at .9 m; hours after midnight count on: 26 = 2 in the morning
    Why why = Why::InUse;                   // not InUse: empty, never lit, nobody in it but a builder by day; trade is then the one it had before
    Face face = Face::Wide; Desk desk;
    float dust = 0, signLeft = 1;           // dust 0..1 on everything level; how much of the old sign is left
    bool empty() const { return why != Why::InUse; }
    bool evening = false; float clean = 0;  // evening: open after dusk; clean: hours of tidying by one lamp behind the shutter after closing, mostly 0
};

struct Dice {
    uint64_t s;
    uint32_t next() { s += 0x9E3779B97F4A7C15ull; uint64_t z = s; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return uint32_t((z ^ (z >> 31)) >> 32); }
    float u() { return float(next() >> 8) * (1.f / 16777216.f); }
    float r(float a, float b) { return a + (b - a) * u(); }
    int n(int k) { return int((uint64_t(next()) * uint64_t(k)) >> 32); }
    bool odds(float p) { return u() < p; }
};
inline Dice dice(const Cause& c, uint32_t purpose) {
    Dice d{c.street * 0x9E3779B97F4A7C15ull ^ (uint64_t(c.place) << 20) ^ (uint64_t(c.use) << 12) ^ purpose};
    d.next(); return d;
}

// ---- trades ---------------------------------------------------------------------------------------------
struct Good { Shape shape; Stuff stuff; float hu, hy, hv; int stack; };   // CylX here means along the shelf, CylZ into it
struct Trade { const char* name; Use use; float coldFit, rich, from, to; Good good[4]; Stuff hang; };
using S = Shape; using M = Stuff;
inline const Trade TRADES[] = {
 {"bakery",      Use::Shop, .2f,.4f, 5.f,15.f,{{S::Box,M::Bread,.13f,.06f,.08f,2},{S::Ball,M::Bread,.07f,.07f,.07f,1},{S::CylZ,M::Bread,.04f,.04f,.16f,3},{S::Box,M::Paper,.09f,.05f,.08f,2}},M::Straw},
 {"greengrocer", Use::Shop,-.4f,.5f, 7.f,18.f,{{S::Ball,M::Root,.055f,.055f,.055f,1},{S::Ball,M::Fruit,.045f,.045f,.045f,1},{S::Ball,M::Leaf,.085f,.085f,.085f,1},{S::CylY,M::Glass,.05f,.08f,.05f,1}},M::Leaf},
 {"cloth",       Use::Shop, .5f,.8f, 9.f,18.f,{{S::CylZ,M::Cloth,.06f,.06f,.15f,3},{S::Box,M::Wool,.16f,.04f,.13f,4},{S::Box,M::Cloth,.14f,.03f,.12f,5},{S::CylY,M::Rope,.035f,.05f,.035f,1}},M::Wool},
 {"ironmonger",  Use::Shop, .2f,.4f, 8.f,18.f,{{S::CylY,M::Metal,.09f,.08f,.09f,2},{S::Box,M::Iron,.12f,.05f,.09f,2},{S::CylY,M::Enamel,.11f,.07f,.11f,2},{S::Box,M::Paper,.07f,.05f,.09f,3}},M::Metal},
 {"lamps, oil",  Use::Shop, .3f,.6f, 9.f,19.f,{{S::CylY,M::Brass,.05f,.12f,.05f,1},{S::Ball,M::Glass,.07f,.07f,.07f,1},{S::CylY,M::Wax,.025f,.10f,.025f,1},{S::CylY,M::Metal,.08f,.13f,.08f,1}},M::Brass},
 {"books",       Use::Shop, .1f,.9f,10.f,19.f,{{S::Box,M::Paper,.020f,.11f,.08f,1},{S::Box,M::Leather,.026f,.125f,.09f,1},{S::Box,M::Paper,.10f,.02f,.13f,5},{S::CylX,M::Paper,.15f,.03f,.03f,2}},M::Paper},
 {"dried fish",  Use::Shop, .9f,.2f, 6.f,17.f,{{S::Box,M::Fish,.15f,.025f,.07f,4},{S::CylY,M::Glass,.055f,.09f,.055f,1},{S::Box,M::Wood,.14f,.06f,.12f,1},{S::CylY,M::Metal,.045f,.045f,.045f,3}},M::Fish},
 {"pottery",     Use::Shop,-.1f,.6f, 9.f,18.f,{{S::CylY,M::Ceramic,.08f,.05f,.08f,3},{S::Ball,M::Clay,.09f,.09f,.09f,1},{S::CylY,M::Ceramic,.045f,.06f,.045f,1},{S::CylY,M::Clay,.12f,.015f,.12f,6}},M::Ceramic},
 {"tea, herbs",  Use::Shop, .5f,.7f, 9.f,19.f,{{S::CylY,M::Metal,.06f,.09f,.06f,2},{S::Box,M::Paper,.06f,.07f,.05f,2},{S::CylY,M::Glass,.055f,.10f,.055f,1},{S::Box,M::DarkWood,.10f,.07f,.10f,2}},M::Leaf},
 {"boots, coats",Use::Shop, .9f,.6f, 9.f,18.f,{{S::Box,M::Leather,.055f,.13f,.12f,1},{S::Box,M::Paper,.09f,.055f,.14f,4},{S::Box,M::Wool,.14f,.05f,.12f,3},{S::Box,M::Leather,.10f,.025f,.07f,3}},M::Wool},

 {"carpenter",   Use::Workshop, .2f,.4f, 7.f,18.f,{{S::Box,M::Wood,.20f,.03f,.06f,3},{S::Box,M::DarkWood,.06f,.05f,.10f,1},{S::CylY,M::Metal,.045f,.06f,.045f,1},{S::Box,M::Wood,.05f,.13f,.05f,1}},M::Wood},
 {"smith",       Use::Workshop, .4f,.3f, 7.f,18.f,{{S::Box,M::Iron,.18f,.025f,.04f,3},{S::CylY,M::Iron,.08f,.02f,.08f,4},{S::CylX,M::Iron,.18f,.02f,.02f,2},{S::Box,M::Metal,.06f,.05f,.06f,1}},M::Iron},
 {"tailor",      Use::Workshop, .6f,.7f, 8.f,19.f,{{S::CylZ,M::Cloth,.06f,.06f,.15f,3},{S::Box,M::Wool,.15f,.035f,.12f,4},{S::CylY,M::Rope,.025f,.04f,.025f,1},{S::Box,M::Paper,.12f,.015f,.10f,3}},M::Wool},
 {"cobbler",     Use::Workshop, .8f,.3f, 8.f,19.f,{{S::Box,M::Leather,.055f,.12f,.12f,1},{S::Box,M::Wood,.045f,.06f,.12f,1},{S::CylX,M::Leather,.13f,.05f,.05f,2},{S::CylY,M::Metal,.035f,.045f,.035f,1}},M::Leather},
 {"engines",     Use::Workshop, .3f,.6f, 7.f,19.f,{{S::Box,M::Metal,.10f,.09f,.10f,1},{S::CylY,M::Metal,.07f,.11f,.07f,1},{S::CylZ,M::Iron,.08f,.08f,.10f,1},{S::Box,M::Enamel,.14f,.07f,.11f,2}},M::Rope},
 {"potter",      Use::Workshop,-.1f,.5f, 8.f,18.f,{{S::CylY,M::Clay,.08f,.10f,.08f,1},{S::Ball,M::Clay,.08f,.08f,.08f,1},{S::CylY,M::Clay,.11f,.02f,.11f,4},{S::Box,M::Clay,.10f,.07f,.10f,1}},M::Cloth},
 {"baskets",     Use::Workshop, .2f,.2f, 8.f,18.f,{{S::CylY,M::Straw,.12f,.09f,.12f,2},{S::CylX,M::Straw,.20f,.04f,.04f,3},{S::Ball,M::Straw,.10f,.10f,.10f,1},{S::Box,M::Straw,.15f,.07f,.11f,2}},M::Straw},
 {"instruments", Use::Workshop, .0f,.9f, 9.f,19.f,{{S::Box,M::DarkWood,.09f,.16f,.04f,1},{S::CylY,M::Brass,.06f,.12f,.06f,1},{S::Box,M::Wood,.14f,.025f,.10f,4},{S::CylY,M::Glass,.03f,.05f,.03f,1}},M::DarkWood},

 {"soup",        Use::Tea, .9f,.3f, 9.f,22.f,{{S::CylY,M::Ceramic,.075f,.035f,.075f,4},{S::CylY,M::Metal,.12f,.11f,.12f,1},{S::CylY,M::Glass,.045f,.08f,.045f,1},{S::Ball,M::Root,.05f,.05f,.05f,1}},M::Root},
 {"tea",         Use::Tea, .5f,.7f, 9.f,22.f,{{S::CylY,M::Ceramic,.035f,.035f,.035f,2},{S::CylY,M::Metal,.055f,.09f,.055f,2},{S::Ball,M::Ceramic,.08f,.08f,.08f,1},{S::Box,M::Paper,.06f,.06f,.05f,2}},M::Leaf},
 {"bakehouse",   Use::Tea, .3f,.5f, 6.f,19.f,{{S::Box,M::Bread,.13f,.055f,.08f,2},{S::CylY,M::Ceramic,.09f,.012f,.09f,6},{S::Ball,M::Bread,.055f,.055f,.055f,1},{S::CylY,M::Glass,.05f,.09f,.05f,1}},M::Straw},
 {"games",       Use::Tea, .4f,.4f,12.f,23.f,{{S::CylY,M::Glass,.035f,.11f,.035f,1},{S::Box,M::DarkWood,.14f,.03f,.14f,3},{S::CylY,M::Ceramic,.04f,.045f,.04f,1},{S::Box,M::Paper,.05f,.02f,.07f,3}},M::Cloth},

 {"fuel",        Use::Store, .9f,.2f, 7.f,17.f,{{S::CylZ,M::Log,.06f,.06f,.16f,4},{S::Box,M::Peat,.12f,.05f,.07f,4},{S::CylY,M::Metal,.09f,.15f,.09f,1},{S::Box,M::Sack,.16f,.10f,.13f,2}},M::Rope},
 {"grain",       Use::Store, .1f,.4f, 7.f,17.f,{{S::Box,M::Sack,.17f,.09f,.14f,3},{S::CylY,M::Straw,.12f,.09f,.12f,1},{S::Box,M::Wood,.15f,.10f,.13f,2},{S::CylY,M::Ceramic,.09f,.14f,.09f,1}},M::Straw},
 {"barrels",     Use::Store, .3f,.5f, 8.f,17.f,{{S::CylZ,M::Wood,.11f,.11f,.16f,1},{S::CylY,M::Glass,.04f,.13f,.04f,1},{S::CylY,M::Ceramic,.08f,.13f,.08f,1},{S::Box,M::Wood,.14f,.09f,.12f,2}},M::Rope},
 {"rope, nets",  Use::Store, .5f,.3f, 7.f,17.f,{{S::CylY,M::Rope,.13f,.05f,.13f,3},{S::Ball,M::Glass,.08f,.08f,.08f,1},{S::Box,M::Cloth,.17f,.05f,.13f,3},{S::CylY,M::Metal,.09f,.10f,.09f,1}},M::Rope},
 {"fish, ice",   Use::Store, .7f,.4f, 5.f,15.f,{{S::Box,M::Ice,.16f,.09f,.12f,2},{S::Box,M::Fish,.15f,.03f,.08f,3},{S::Box,M::Wood,.17f,.07f,.13f,3},{S::CylY,M::Metal,.10f,.10f,.10f,1}},M::Fish},
 {"freight",     Use::Store, .2f,.6f, 6.f,19.f,{{S::Box,M::Board,.16f,.12f,.13f,2},{S::Box,M::Paper,.10f,.07f,.10f,2},{S::Box,M::Metal,.18f,.10f,.13f,2},{S::CylY,M::Board,.05f,.17f,.05f,1}},M::Rope},
};
constexpr int TRADE_COUNT = int(sizeof(TRADES) / sizeof(TRADES[0]));

// Neighbours of the same use take trades from two different halves of the list, so they never share one.
inline int pickTrade(const Cause& c) {
    if (c.small && c.use != Use::Workshop) { static constexpr int FOOD[2] = {18, 20}, KIOSK[4] = {0, 4, 6, 8}; Dice k = dice(c, 8); return c.use == Use::Tea ? FOOD[c.place & 1] : KIOSK[(c.place & 1) + 2 * uint32_t(k.n(2))]; }   // soup, bakehouse; bakery, lamps, dried fish, tea
    float w[TRADE_COUNT], sum = 0; int inUse = 0;
    for (int i = 0; i < TRADE_COUNT; ++i) {
        w[i] = 0;
        if (TRADES[i].use != c.use) continue;
        if (((inUse++) & 1) != int(c.place & 1)) continue;
        const float away = c.wealth - TRADES[i].rich;
        const float cold = 1 + TRADES[i].coldFit * (2 * c.cold - .6f);
        w[i] = (cold < .15f ? .15f : cold) / (1 + 5 * away * away);
        sum += w[i];
    }
    Dice d = dice(c, 1); float at = d.u() * sum; int last = 0;
    for (int i = 0; i < TRADE_COUNT; ++i) if (w[i] > 0) { last = i; at -= w[i]; if (at < 0) return i; }
    return last;
}

// ---- building -------------------------------------------------------------------------------------------
struct Frame { float x, z; int turn; };   // turn 0: back wall, 1: left wall, 2: right wall, 3: facing inwards
struct Rect { float x0, x1, z0, z1; };
struct Spot { Frame f; float u0, u1, y, v, hv, free; float rank; Shown shown; };
inline bool hits(const Rect& a, const Rect& b) { return a.x0 < b.x1 - .001f && b.x0 < a.x1 - .001f && a.z0 < b.z1 - .001f && b.z0 < a.z1 - .001f; }
inline float mag(float v) { return v < 0 ? -v : v; }
inline V3 reach(const Body& b) {          // half size of the upright box around a body
    if (b.shape != Shape::Box || b.turn == 0) return b.h;
    const float s = mag(b.turn), c = std::sqrt(1 - s * s);
    return {b.h.x * c + b.h.z * s, b.h.y, b.h.x * s + b.h.z * c};
}

struct Builder {
    const Cause& c; const Trade& t; Room& room; Dice d;
    std::vector<Rect> taken, access; std::vector<Spot> spots;
    float front = Z0; uint8_t piece = 0; Shown shown = Shown::Always; float untidy, stock; Stuff timber;

    static V3 map(const Frame& f, float u, float y, float v) {
        if (f.turn == 0) return {f.x + u, y, f.z - v};
        if (f.turn == 1) return {f.x + v, y, f.z + u};
        if (f.turn == 2) return {f.x - v, y, f.z - u};
        return {f.x - u, y, f.z + v};
    }
    static Rect rect(const Frame& f, float u0, float u1, float v0, float v1) {
        const V3 a = map(f, u0, 0, v0), b = map(f, u1, 0, v1);
        return {a.x < b.x ? a.x : b.x, a.x < b.x ? b.x : a.x, a.z < b.z ? a.z : b.z, a.z < b.z ? b.z : a.z};
    }
    void add(const Frame& f, Shape s, Stuff m, float u, float y, float v, float hu, float hy, float hv, float tint, float turn = 0) {
        const bool side = f.turn == 1 || f.turn == 2;
        if (side && s == Shape::CylX) s = Shape::CylZ; else if (side && s == Shape::CylZ) s = Shape::CylX;
        room.bodies.push_back({map(f, u, y, v), side ? V3{hv, hy, hu} : V3{hu, hy, hv}, turn, tint, s, m, shown, piece});
    }
    void box(const Frame& f, Stuff m, float u, float y, float v, float hu, float hy, float hv, float tint = .5f) { add(f, Shape::Box, m, u, y, v, hu, hy, hv, tint); }
    void post(const Frame& f, Stuff m, float u, float y, float v, float r, float hy, float tint = .5f) { add(f, Shape::CylY, m, u, y, v, r, hy, r, tint); }

    bool inside(const Rect& r) const { return r.x0 >= -X1 - .001f && r.x1 <= X1 + .001f && r.z0 >= front - .001f && r.z1 <= Z1 + .001f; }
    bool allowed(const Rect& r, const Rect& way) const {
        const Rect entrance{-.36f, .36f, Z0, 1.05f};
        if (!inside(r) || hits(r, entrance)) return false;
        for (const Rect& o : taken) if (hits(r, o) || hits(way, o)) return false;
        for (const Rect& o : access) if (hits(r, o)) return false;
        return true;
    }
    void take(const Frame& f, float w, float depth, float way) {
        taken.push_back(rect(f, -w / 2, w / 2, 0, depth));
        if (way > 0) access.push_back(rect(f, -w / 2, w / 2, depth, depth + way));
    }
    // Finds a place against a wall. walls: bits 1 back, 2 left, 4 right.
    bool against(int walls, float w, float depth, float way, Frame& out) {
        const int first = d.n(3); const float start = d.u();
        for (int k = 0; k < 3; ++k) {
            const int wall = (first + k) % 3;
            if (!(walls & (1 << wall))) continue;
            const float lo = wall ? front + w / 2 : -X1 + w / 2, hi = wall ? Z1 - w / 2 : X1 - w / 2;
            if (hi < lo) continue;
            for (int i = 0; i < 24; ++i) {
                float a = start + float(i) / 24.f; if (a >= 1) a -= 1;
                float at = lo + (hi - lo) * a;
                if (i == 0 && c.tidy > .4f) at = start < .5f ? lo : hi;      // tidy people use the corner
                const Frame f = wall == 0 ? Frame{at, Z1, 0} : wall == 1 ? Frame{-X1, at, 1} : Frame{X1, at, 2};
                if (!allowed(rect(f, -w / 2, w / 2, 0, depth), rect(f, -w / 2, w / 2, depth, depth + way))) continue;
                take(f, w, depth, way); out = f; ++piece; return true;
            }
        }
        return false;
    }
    bool freeAir(V3 at, V3 h) const {
        if (mag(at.x) + h.x > X1 + .001f || at.y - h.y < 0 || at.y + h.y > Y1 + .001f || at.z - h.z < Z0 - .001f || at.z + h.z > Z1 + .001f) return false;
        for (const Body& b : room.bodies) {
            const V3 r = reach(b);
            if (mag(b.c.x - at.x) < r.x + h.x && mag(b.c.y - at.y) < r.y + h.y && mag(b.c.z - at.z) < r.z + h.z) return false;
        }
        return true;
    }
    float tint() { return d.u(); }

    // -- furniture: u along the wall, v out of it
    void shelf(const Frame& f, float w, float h, float depth, int boards, float from) {
        const float k = tint();
        const bool posts = d.odds(.75f - .5f * c.wealth);                     // open ends: the goods show from the side
        for (int i = 0; i < 2; ++i) {
            const float u = (i ? 1.f : -1.f) * (w / 2 - .015f);
            if (!posts) { box(f, timber, u, h / 2, depth / 2, .015f, h / 2, depth / 2, k); continue; }
            box(f, timber, u, h / 2, .02f, .015f, h / 2, .02f, k); box(f, timber, u, h / 2, depth - .02f, .015f, h / 2, .02f, k);
        }
        if (c.wealth > .55f) box(f, timber, 0, h / 2, .008f, w / 2 - .03f, h / 2, .008f, k * .8f);
        const float step = (h - from) / float(boards);
        for (int i = 0; i < boards; ++i) {
            const float y = from + step * float(i);
            box(f, timber, 0, y - .012f, depth / 2 + .008f, w / 2 - .03f, .012f, depth / 2 - .008f, k);
            const float off = mag(y - 1.4f);
            spots.push_back({f, -w / 2 + .04f, w / 2 - .04f, y, depth / 2 + .01f, depth / 2 - .02f, step - .04f, off, Shown::Always});
        }
        box(f, timber, 0, h - .012f, depth / 2 + .008f, w / 2 - .03f, .012f, depth / 2 - .008f, k);
    }
    void counter(const Frame& f, float w, float depth, float h) {
        const float k = tint();
        box(f, timber, 0, h - .02f, depth / 2, w / 2, .02f, depth / 2, k);
        box(f, timber, 0, (h - .04f) / 2, depth - .05f, w / 2 - .04f, (h - .04f) / 2, .015f, k * .85f);
        box(f, timber, -w / 2 + .055f, (h - .04f) / 2, depth / 2 - .035f, .015f, (h - .04f) / 2, depth / 2 - .035f, k);
        box(f, timber, w / 2 - .055f, (h - .04f) / 2, depth / 2 - .035f, .015f, (h - .04f) / 2, depth / 2 - .035f, k);
        const float side = d.odds(.5f) ? -1.f : 1.f;
        if (c.wealth > .35f) {                                              // scales or a till
            box(f, Stuff::Metal, side * (w / 2 - .16f), h + .07f, depth / 2, .10f, .07f, .09f, tint());
            post(f, Stuff::Brass, side * (w / 2 - .16f), h + .16f, depth / 2, .075f, .02f, tint());
        } else post(f, Stuff::Ceramic, side * (w / 2 - .12f), h + .03f, depth / 2, .07f, .03f, tint());
        const float a = side < 0 ? -w / 2 + .32f : -w / 2 + .05f, b = side < 0 ? w / 2 - .05f : w / 2 - .32f;
        spots.push_back({f, a, -.2f, h, depth / 2 + .05f, depth / 2 - .08f, .3f, -.2f, Shown::Open});       // between them things are handed over
        spots.push_back({f, .2f, b, h, depth / 2 + .05f, depth / 2 - .08f, .3f, -.2f, Shown::Open});
        const V3 m = map(f, 0, 0, depth / 2), q = map(f, 0, 0, depth); room.desk = {true, m, (q.x - m.x) * 2 / depth, (q.z - m.z) * 2 / depth, w, depth, h};
    }
    void trays(const Frame& f, float w, int steps) {                        // stepped display of goods
        const float k = tint();
        for (int i = 0; i < steps; ++i) {
            const float y = .35f + .24f * float(i), v = .16f + .27f * float(steps - 1 - i);
            box(f, timber, 0, (y - .02f) / 2, v, w / 2, (y - .02f) / 2, .12f, k);
            box(f, Stuff::Board, 0, y + .025f, v + .128f, w / 2, .045f, .008f, tint());
            spots.push_back({f, -w / 2 + .03f, w / 2 - .03f, y - .02f, v, .10f, .26f, -.5f + .1f * float(i), Shown::Always});
        }
    }
    void crate(const Frame& f, float u, float v, float y, float hu, float hy, float hv) {
        const float k = tint();
        box(f, Stuff::Board, u, y + hy, v, hu, hy, hv, k);
        box(f, Stuff::DarkWood, u, y + hy, v + hv + .006f, hu, .018f, .006f, k);
    }
    void barrel(const Frame& f, float u, float v, float r, float hy) {
        const float k = tint();
        post(f, Stuff::Wood, u, hy, v, r, hy, k);
        post(f, Stuff::Iron, u, hy * .45f, v, r + .006f, .018f, .3f);
        post(f, Stuff::Iron, u, hy * 1.6f, v, r + .006f, .018f, .3f);
    }
    void sack(const Frame& f, float u, float v, float r, float hy, bool openTop) {
        const float k = tint();
        post(f, Stuff::Sack, u, hy, v, r, hy, k);
        if (openTop) add(f, Shape::Ball, t.good[0].stuff == Stuff::Sack ? Stuff::Straw : Stuff::Root, u, hy * 2 - r * .35f, v, r * .8f, r * .8f, r * .8f, tint());
        else add(f, Shape::Ball, Stuff::Sack, u, hy * 2, v, r * .75f, r * .75f, r * .75f, k);
    }
    void stool(const Frame& f, float u, float v, float h, float r) {
        const float k = tint();
        post(f, timber, u, h - .02f, v, r, .02f, k);
        if (c.wealth > .6f) { post(f, Stuff::Iron, u, (h - .04f) / 2, v, .025f, (h - .04f) / 2, .3f); post(f, Stuff::Iron, u, .012f, v, r * .8f, .012f, .3f); return; }
        for (int i = 0; i < 3; ++i) post(f, timber, u + r * .6f * (i == 0 ? 0.f : i == 1 ? -1.f : 1.f), (h - .04f) / 2, v + r * .6f * (i == 0 ? 1.f : -.6f), .016f, (h - .04f) / 2, k);
    }

    void stove(const Frame& f, int kind) {
        const float v = .28f, k = tint(); room.stove = true;
        const float top = kind == 0 ? .78f : kind == 1 ? .92f : 1.15f;
        box(f, Stuff::Stone, 0, .015f, .30f, .30f, .015f, .30f, tint());     // hearth plate
        if (kind == 0) { for (int i = 0; i < 4; ++i) post(f, Stuff::Iron, i & 1 ? .14f : -.14f, .09f, i & 2 ? v - .12f : v + .12f, .016f, .06f, .2f);
            box(f, Stuff::Iron, 0, .455f, v, .20f, .305f, .17f, k); }
        else if (kind == 1) { post(f, Stuff::Iron, 0, .07f, v, .15f, .04f, .2f); post(f, Stuff::Iron, 0, .505f, v, .19f, .395f, k); }
        else box(f, Stuff::Ceramic, 0, .58f, v, .24f, .55f, .20f, k);         // tiled stove
        const float face = kind == 0 ? v + .17f : kind == 1 ? v + .19f : v + .20f;
        box(f, Stuff::Iron, 0, .42f, face + .008f, .105f, .10f, .008f, .15f);
        box(f, Stuff::Ember, 0, .40f, face + .018f, .07f, .035f, .002f, .5f);
        box(f, Stuff::Iron, 0, top + .01f, v, kind == 1 ? .15f : .21f, .01f, .17f, .2f);
        post(f, Stuff::Iron, -.05f, (top + .02f + Y1) / 2, v - .08f, .055f, (Y1 - top - .02f) / 2, .25f);  // flue to the ceiling
        post(f, Stuff::Iron, -.05f, Y1 - .02f, v - .08f, .085f, .02f, .25f);
        if (kind != 2 || c.use == Use::Tea) {                                 // kettle
            const float s = c.use == Use::Tea ? .085f : .065f;
            post(f, c.wealth > .6f ? Stuff::Brass : Stuff::Enamel, .09f, top + .02f + s, v + .06f, s, s, tint());
            post(f, Stuff::Iron, .09f, top + .02f + 2 * s + .01f, v + .06f, s * .5f, .01f, .2f);
        }
    }
    void smallStove(const Frame& f) {                                         // for tight rooms: a narrow iron cylinder
        const float v = .22f, k = tint(), top = d.r(.62f, .85f); room.stove = true;
        box(f, Stuff::Stone, 0, .012f, v, .21f, .012f, .22f, tint());
        post(f, Stuff::Iron, 0, .06f, v, .11f, .04f, .2f); post(f, Stuff::Iron, 0, (.10f + top) / 2, v, .14f, (top - .10f) / 2, k);
        box(f, Stuff::Iron, 0, .34f, v + .146f, .075f, .075f, .008f, .15f); box(f, Stuff::Ember, 0, .32f, v + .156f, .05f, .025f, .002f, .5f);
        post(f, Stuff::Iron, 0, top + .01f, v, .15f, .01f, .2f);
        post(f, Stuff::Iron, -.03f, (top + .02f + Y1) / 2, v - .06f, .045f, (Y1 - top - .02f) / 2, .25f);
        post(f, Stuff::Enamel, .065f, top + .075f, v + .05f, .055f, .055f, tint());
    }
    // 0 split logs, 1 peat, 2 briquettes in a bunker, 3 coal sacks
    void fuel(const Frame& f, float w, int kind, float depth) {
        room.fuel = kind;
        if (kind == 0) {
            const float r = .052f; const int across = int((w - .06f) / (2 * r)); const int high = 2 + d.n(4);
            box(f, Stuff::Iron, -w / 2 + .012f, .35f, depth / 2, .012f, .35f, .02f, .2f);
            box(f, Stuff::Iron, w / 2 - .012f, .35f, depth / 2, .012f, .35f, .02f, .2f);
            for (int j = 0; j < high; ++j) for (int i = 0; i < across; ++i) {
                if (j == high - 1 && !d.odds(.55f)) continue;
                const float s = d.r(.90f, 1.f); const float out = d.r(0.f, .03f) * untidy;
                add(f, Shape::CylZ, Stuff::Log, -float(across - 1) * r + 2 * r * float(i), r + float(j) * 2 * r * .99f, depth / 2 + out, r, r, (depth / 2 - .04f) * s, tint());
            }
        } else if (kind == 1) {
            const int across = int(w / .19f), high = 3 + d.n(4);
            for (int j = 0; j < high; ++j) for (int i = 0; i < across; ++i) {
                if (j == high - 1 && !d.odds(.6f)) continue;
                const float turn = (d.u() - .5f) * .3f * untidy;
                add(f, Shape::Box, Stuff::Peat, -float(across - 1) * .095f + .19f * float(i), .05f + .1f * float(j), depth / 2, .082f, .05f, depth / 2 - .06f, tint(), turn);
            }
        } else if (kind == 2) {
            const float k = tint(), h = d.r(.35f, .6f);
            box(f, timber, 0, h / 2, depth - .012f, w / 2, h / 2, .012f, k);
            box(f, timber, -w / 2 + .012f, h / 2, depth / 2 - .012f, .012f, h / 2, depth / 2 - .012f, k);
            box(f, timber, w / 2 - .012f, h / 2, depth / 2 - .012f, .012f, h / 2, depth / 2 - .012f, k);
            box(f, Stuff::Peat, 0, h * .44f, depth / 2 - .012f, w / 2 - .024f, h * .44f, depth / 2 - .012f, .2f);
            const int loose = 3 + d.n(4);
            for (int i = 0; i < loose; ++i) { const float u = (float(i) + .5f) / float(loose) - .5f; const float v = d.r(.35f, .65f); const float turn = d.r(-.5f, .5f);
                add(f, Shape::Box, Stuff::Peat, u * (w - .16f), h * .88f + .025f, depth * v, .05f, .025f, .035f, tint(), turn); }
        } else {
            const int n = w > .55f ? 2 : 1;
            for (int i = 0; i < n; ++i) { const float hy = d.r(.2f, .28f); sack(f, (float(i) - float(n - 1) / 2) * .28f, depth / 2, .13f, hy, false); }
            post(f, Stuff::Metal, 0, .11f, depth + .1f, .09f, .11f, tint());  // coal scuttle
            add(f, Shape::Ball, Stuff::Coal, 0, .2f, depth + .1f, .07f, .07f, .07f, .2f);
        }
    }
    void table(const Frame& f, float w, float depth, float h) {
        const float k = tint();
        box(f, timber, 0, h - .018f, depth / 2, w / 2, .018f, depth / 2, k);
        for (int i = 0; i < 4; ++i) box(f, timber, (i & 1 ? 1.f : -1.f) * (w / 2 - .035f), (h - .036f) / 2, i & 2 ? depth - .035f : .035f, .02f, (h - .036f) / 2, .02f, k);
    }
    void served(const Frame& f, float w, float depth, float h) {              // what stands on a guest table
        const int cups = 1 + d.n(3);
        for (int i = 0; i < cups; ++i) {
            const float u = ((float(i) + .5f) / float(cups) - .5f) * (w - .22f); const float v = d.r(.22f, .42f) * depth; const float r = d.r(.03f, .07f);
            post(f, Stuff::Ceramic, u, h + r * .5f, v, r, r * .5f, tint());
        }
        if (d.odds(.6f)) { const float u = d.r(-.25f, .25f) * w; add(f, Shape::Ball, c.wealth > .6f ? Stuff::Ceramic : Stuff::Enamel, u, h + .065f, depth * .76f, .065f, .065f, .065f, tint()); }
    }
    void bench(const Frame& f, float w, float depth) {
        const float h = .86f, k = tint();
        box(f, Stuff::Wood, 0, h - .035f, depth / 2, w / 2, .035f, depth / 2, k);
        for (int i = 0; i < 4; ++i) box(f, Stuff::Wood, (i & 1 ? 1.f : -1.f) * (w / 2 - .06f), (h - .07f) / 2, i & 2 ? depth - .06f : .06f, .04f, (h - .07f) / 2, .04f, k);
        box(f, Stuff::Wood, 0, .22f, depth / 2, w / 2 - .1f, .012f, depth / 2 - .06f, k * .8f);
        post(f, Stuff::Iron, w / 2 - .14f, h + .07f, depth - .12f, .055f, .07f, .2f);
        box(f, Stuff::Iron, w / 2 - .14f, h + .15f, depth - .12f, .08f, .035f, .045f, .3f);
        spots.push_back({f, -w / 2 + .04f, w / 2 - .27f, h, depth / 2, depth / 2 - .06f, .34f, -.6f, Shown::Open});
        spots.push_back({f, -w / 2 + .12f, w / 2 - .12f, .232f, depth / 2, depth / 2 - .08f, .45f, .9f, Shown::Always});
        box(f, timber, 0, 1.55f, .01f, w / 2 - .05f, .28f, .01f, k * .7f);    // tool board on the wall
        const int tools = 5 + d.n(5); const float pitch = (w - .2f) / float(tools);
        for (int i = 0; i < tools; ++i) {
            if (d.odds(.35f * untidy)) continue;
            const float u = -w / 2 + .1f + pitch * (float(i) + .5f); const float l = d.r(.07f, .17f); const bool iron = d.odds(.5f);
            box(f, iron ? Stuff::Metal : Stuff::Wood, u, 1.72f - l, .032f, .011f, l, .012f, tint());
            if (d.odds(.6f)) box(f, Stuff::Iron, u, 1.72f - 2 * l, .034f, pitch * .3f, .018f, .014f, tint());
        }
    }
    // The large thing that shows the trade at first sight.
    bool centrepiece() {
        Frame f; const float side = d.odds(.5f) ? 1.f : -1.f;
        switch (room.trade) {
        case 10: if (!against(6, 1.1f, .30f, .3f, f)) return false;           // timber leaning on the wall
            for (int i = 0; i < 6; ++i) { const float h = d.r(.85f, 1.35f); box(f, Stuff::Wood, -.45f + .18f * float(i), h, .05f + .035f * float(i % 3), .07f, h, .016f, tint()); } return true;
        case 11: if (!against(6, .6f, .6f, .35f, f)) return false;            // anvil on its block
            post(f, Stuff::Log, 0, .28f, .3f, .19f, .28f, tint()); box(f, Stuff::Iron, 0, .62f, .3f, .09f, .06f, .07f, .3f);
            box(f, Stuff::Iron, 0, .72f, .3f, .2f, .04f, .075f, .3f); add(f, Shape::CylX, Stuff::Iron, side * .23f, .72f, .3f, .06f, .03f, .03f, .3f); return true;
        case 12: if (!against(7, .9f, .5f, .4f, f)) return false;             // sewing machine
            table(f, .9f, .5f, .74f); box(f, Stuff::Iron, side * .12f, .77f, .25f, .2f, .03f, .08f, .1f); box(f, Stuff::Iron, side * .26f, .9f, .25f, .035f, .10f, .05f, .1f);
            box(f, Stuff::Iron, side * .1f, 1.0f, .25f, .195f, .035f, .04f, .1f); add(f, Shape::CylX, Stuff::Metal, side * .315f, .93f, .25f, .02f, .07f, .07f, .5f);
            box(f, Stuff::Cloth, side * -.2f, .76f, .27f, .1f, .02f, .16f, tint()); return true;
        case 13: if (!against(7, .5f, .45f, .4f, f)) return false;            // last on a post
            post(f, Stuff::Wood, 0, .3f, .22f, .05f, .3f, tint()); box(f, Stuff::Iron, 0, .64f, .22f, .035f, .04f, .12f, .3f); post(f, Stuff::Wood, 0, .02f, .22f, .18f, .02f, .4f); return true;
        case 14: if (!against(6, .8f, .6f, .35f, f)) return false;            // engine on a stand
            box(f, Stuff::Iron, 0, .05f, .3f, .36f, .05f, .26f, .2f); box(f, Stuff::Enamel, 0, .38f, .3f, .24f, .28f, .19f, tint());
            for (int i = 0; i < 3; ++i) post(f, Stuff::Metal, -.15f + .15f * float(i), .74f, .3f, .055f, .08f, .6f);
            add(f, Shape::CylX, Stuff::Iron, side * .28f, .4f, .3f, .04f, .16f, .16f, .3f); return true;
        case 15: if (!against(6, .62f, .62f, .35f, f)) return false;          // potter's wheel
            box(f, Stuff::Wood, 0, .25f, .3f, .29f, .25f, .29f, tint()); post(f, Stuff::Metal, 0, .53f, .3f, .17f, .03f, .5f);
            post(f, Stuff::Clay, 0, .62f, .3f, .09f, .06f, .5f); post(f, Stuff::Clay, 0, .73f, .3f, .07f, .05f, .5f); return true;
        case 16: if (!against(6, .7f, .5f, .35f, f)) return false;            // bundles of willow
            for (int i = 0; i < 5; ++i) { const float h = d.r(.5f, .85f); post(f, Stuff::Straw, -.24f + .12f * float(i), h, i & 1 ? .16f : .32f, .055f, h, tint()); } return true;
        case 17: if (!against(6, .6f, .5f, .35f, f)) return false;            // cello-like body on a stand
            box(f, Stuff::DarkWood, 0, .02f, .22f, .22f, .02f, .18f, .4f); add(f, Shape::Box, Stuff::DarkWood, 0, .42f, .22f, .2f, .38f, .08f, tint());
            box(f, Stuff::DarkWood, 0, 1.05f, .22f, .025f, .25f, .03f, .3f); return true;
        case 0: if (!against(7, .9f, .5f, .3f, f)) return false;              // baker's rack with full trays
            for (int i = 0; i < 2; ++i) box(f, Stuff::Metal, i ? .43f : -.43f, .8f, .25f, .012f, .8f, .22f, .6f);
            for (int i = 0; i < 4; ++i) { const float y = .4f + .33f * float(i); box(f, Stuff::Metal, 0, y, .25f, .42f, .01f, .23f, .5f); spots.push_back({f, -.4f, .4f, y + .01f, .25f, .2f, .26f, mag(y - 1.4f) - .3f, Shown::Open}); } return true;
        case 2: case 9: { if (!against(7, 1.0f, .5f, .3f, f)) return false;   // rail with clothes
            post(f, Stuff::Metal, -.48f, .8f, .25f, .014f, .8f, .5f); post(f, Stuff::Metal, .48f, .8f, .25f, .014f, .8f, .5f); add(f, Shape::CylX, Stuff::Metal, 0, 1.59f, .25f, .48f, .012f, .012f, .5f);
            box(f, Stuff::Iron, 0, .012f, .25f, .49f, .012f, .16f, .3f); const int n = 5 + d.n(5); const float p = .88f / float(n);
            for (int i = 0; i < n; ++i) { const float l = d.r(.3f, .58f); const float hv = d.r(.15f, .2f); const bool wool = d.odds(.2f + .7f * c.cold);
                box(f, wool ? Stuff::Wool : Stuff::Cloth, -.44f + p * (float(i) + .5f), 1.58f - l, .25f, p * .42f, l, hv, tint()); } return true; }
        default: break;
        }
        return false;
    }

    // Loose groups for stores and corners
    bool pile() {
        Frame f; const int kind = d.n(4); const float deep = d.r(.38f, .5f);
        if (kind == 0) { if (!against(7, .7f, .45f, .25f, f)) return false; const int n = 2; for (int i = 0; i < n; ++i) { const float hy = d.r(.32f, .42f); barrel(f, i ? .175f : -.175f, .2f, .155f, hy); } }
        else if (kind == 1) { if (!against(7, .62f, deep, .25f, f)) return false; float y = 0; const int n = 2 + d.n(3);
            for (int i = 0; i < n; ++i) { const float hy = d.r(.11f, .19f); const float off = (d.u() - .5f) * .08f * untidy; crate(f, off, deep / 2, y, .25f, hy, deep / 2 - .02f); y += 2 * hy; }
            if (y < 1.5f) spots.push_back({f, -.24f, .24f, y, deep / 2, deep / 2 - .05f, .5f, .3f, Shown::Always}); }
        else if (kind == 2) { if (!against(7, .75f, .42f, .25f, f)) return false; for (int i = 0; i < 3; ++i) { const float r = d.r(.105f, .122f); const float hy = d.r(.16f, .3f); const bool o = d.odds(.5f); sack(f, -.25f + .25f * float(i), .2f, r, hy, o); } }
        else { if (!against(7, .55f, .4f, .25f, f)) return false; const float h = d.r(.35f, .5f); post(f, Stuff::Straw, 0, h / 2, .2f, .18f, h / 2, tint());
            for (int i = 0; i < 4; ++i) { const float l = d.r(.35f, .6f); post(f, t.hang, (i & 1 ? .06f : -.06f), h + l - .1f, i & 2 ? .14f : .26f, .028f, l, tint()); } }
        return true;
    }
    void curtain() {                                                          // heavy, drawn aside behind the opening
        const float rod = 2.58f; const int sides = d.n(3); ++piece; room.curtain = true;
        const bool wool = c.cold > .5f; const float k = tint(); const Frame f{0, Z0 + .06f, 0};
        add(f, Shape::CylX, Stuff::Iron, 0, rod, 0, X1, .014f, .014f, .3f);
        for (int s = 0; s < 2; ++s) {
            if (sides != 2 && sides != s) continue;
            const int folds = 4 + d.n(4); const float r = .034f, end = d.r(.03f, .12f);
            for (int i = 0; i < folds; ++i) {
                const float u = (s ? 1.f : -1.f) * (X1 - .04f - 1.55f * r * float(i)); const float v = i & 1 ? .014f : -.014f; const float lift = d.r(0.f, .02f);
                post(f, wool ? Stuff::Wool : Stuff::Cloth, u, (rod + end + lift) / 2, v, r, (rod - end - lift) / 2, k * (i & 1 ? .85f : 1.f));
            }
        }
    }
    bool goodsAt(V3 at, V3 half) const {
        for (const Spot& s : spots) { const Rect g = rect(s.f, s.u0, s.u1, s.v - s.hv, s.v + s.hv); if (g.x0 < at.x + half.x && g.x1 > at.x - half.x && g.z0 < at.z + half.z && g.z1 > at.z - half.z && s.y < at.y + half.y && s.y + s.free > at.y - half.y) return true; }
        return false;
    }
    // From the lane, which lies lower than the floor, one looks up at the upper half of the walls. So: a board above head height along every free stretch of the back wall
    // and the sides (looking along the lane one sees mostly a side wall) with stock on it, and below it goods on pegs wherever no shelf stands.
    void highWalls() {
        for (int wall = 0; wall < 3; ++wall) {
            const float y = d.r(2.24f, 2.30f), k = tint();
            const float deep = wall ? .22f : .28f, lo = wall ? front + .35f : -X1, hi = wall ? Z1 - .33f : X1; const int cells = int((hi - lo) / .1f + .01f);
            const auto runs = [&](float mid, float hy, float dv, float least, auto make) {      // free stretches between mid - hy and mid + hy
                int from = 0; for (int i = 0; i <= cells; ++i) { bool ok = i < cells; if (ok) { const Frame f = at(wall, lo + .1f * float(i) + .05f); const V3 p = map(f, 0, mid, dv / 2 + .002f), h = wall ? V3{dv / 2, hy, .05f} : V3{.05f, hy, dv / 2}; ok = freeAir(p, h) && !goodsAt(p, h); }
                    if (ok) continue; const float w = .1f * float(i - from); if (w > least) make(at(wall, lo + .1f * float(from) + w / 2), w - .02f); from = i + 1; } };
            runs((y - .08f + Y1) / 2, (Y1 - y + .08f) / 2, deep, .45f, [&](Frame f, float w) { ++piece; box(f, timber, 0, y, deep / 2, w / 2, .014f, deep / 2, k);
                for (int e : {-1, 1}) box(f, Stuff::Iron, float(e) * (w / 2 - .06f), y - .045f, .08f, .012f, .031f, .075f, .3f);
                spots.push_back({f, -w / 2 + .03f, w / 2 - .03f, y + .014f, deep / 2, deep / 2 - .02f, Y1 - y - .06f, wall ? .1f : -.3f, Shown::Always}); });
            runs(1.86f, .28f, .15f, .35f, [&](Frame f, float w) { ++piece; box(f, timber, 0, 2.10f, .012f, w / 2, .03f, .012f, k); const int n = int(w / .17f);
                for (int i = 0; i < n; ++i) { const float l = d.r(.10f, .24f), r = d.r(.035f, .062f), q = d.r(.4f, 1.f), c2 = tint(); const float u = ((float(i) + .5f) / float(n) - .5f) * w; post(f, Stuff::Iron, u, 2.075f, .05f, .006f, .02f, .3f); if (q < .55f - .3f * stock) continue;
                    hung(f, u, 2.06f, .07f, l, r, c2, i); } });
        }
    }
    // One thing on a hook at height y, about 2 l long, no wider than 2 r x 1.3. No two neighbours alike: metal is pans, hoops, tools and chains, the rest bundles, strings of small things, cloth.
    void hung(const Frame& f, float u, float y, float v, float l, float r, float c2, int i) {
        const int kind = (i * 3 + int(c2 * 4)) % 4; const bool hard = t.hang == Stuff::Iron || t.hang == Stuff::Brass || t.hang == Stuff::Metal; const float wide = r * 1.3f;
        if (t.hang == Stuff::Cloth || t.hang == Stuff::Wool || t.hang == Stuff::Leather) { for (int j = -1; j <= 1; ++j) box(f, t.hang, u + float(j) * wide * .62f, y - l + .012f * float(j * j), v + (j ? .008f : -.004f), wide * .33f, l - .012f * float(j * j), .007f, j ? c2 : c2 * .9f); return; }
        if (hard && kind == 0) { post(f, t.hang, u, y - l * .55f, v, .007f, l * .55f, c2); add(f, Shape::CylZ, t.hang, u, y - l * 1.1f - wide, v, wide, wide, .022f, c2); return; }      // pan
        if (hard && kind == 1) { post(f, Stuff::Wood, u, y - l * .8f, v, .013f, l * .8f, c2); box(f, t.hang, u, y - l * 1.6f - .03f, v, wide, .032f, .018f, c2); return; }      // hammer, hoe, axe
        if (hard && kind == 2) { const int n = 4 + int(l * 20); for (int j = 0; j < n; ++j) box(f, t.hang, u, y - (float(j) + .5f) * 2 * l / float(n), v, j & 1 ? .006f : .017f, l / float(n) * 1.15f, j & 1 ? .017f : .006f, c2); return; }      // chain
        if (hard) { post(f, Stuff::Rope, u, y - l * .3f, v, .004f, l * .3f, .4f); for (int j = 0; j < 3; ++j) box(f, t.hang, u + wide * (float(j) - 1) * .6f, y - l * (.6f + .4f) - .02f * float(j), v, wide * .22f, l * .4f, .008f, c2); return; }      // three blades on a string
        if (t.hang == Stuff::Ceramic || kind == 0) { const int n = 3 + int(l * 8); for (int j = 0; j < n; ++j) add(f, Shape::Ball, t.hang, u + (j & 1 ? .3f : -.3f) * r, y - .03f - (float(j) + .5f) * 1.8f * l / float(n), v, r * .8f, r * .8f, r * .8f, c2); post(f, Stuff::Rope, u, y - l * .9f, v, .004f, l * .9f, .4f); return; }      // a string of them
        post(f, Stuff::Rope, u, y - .03f, v, .005f, .03f, .4f); post(f, t.hang, u, y - .06f - l * .2f, v, r * .45f, l * .2f, c2); post(f, t.hang, u, y - .06f - l * .85f, v, r, l * .45f, c2); add(f, Shape::Ball, t.hang, u, y - .06f - l * 1.3f, v, r, l * .25f, r, c2);      // a bundle, tied at the top
    }
    static Frame at(int wall, float along) { return wall == 0 ? Frame{along, Z1, 0} : wall == 1 ? Frame{-X1, along, 1} : Frame{X1, along, 2}; }
    void wallThings() {
        const int n = 2 + d.n(3);
        for (int i = 0; i < n; ++i) {
            const int kind = d.n(4), wall = d.n(3); const float a = d.r(.1f, .9f), y = d.r(1.45f, 2.05f);
            const Frame f = wall == 0 ? Frame{-1.3f + 2.6f * a, Z1, 0} : wall == 1 ? Frame{-X1, .75f + 2.f * a, 1} : Frame{X1, .75f + 2.f * a, 2};
            const V3 at = map(f, 0, y, .06f); const bool side = wall != 0; const float hu = .24f;
            const V3 half = side ? V3{.06f, .42f, hu} : V3{hu, .42f, .06f}; if (!freeAir(at, half)) continue;
            if (goodsAt(at, half)) continue;                                  // the goods come last: keep clear of where they will stand
            ++piece;
            if (kind == 0) { const float h = d.r(.12f, .22f); box(f, Stuff::Paper, 0, y, .004f, h * .75f, h, .004f, tint()); box(f, timber, 0, y + h, .008f, h * .78f, .01f, .008f, tint()); }
            else if (kind == 1) { box(f, timber, 0, y + .3f, .01f, .22f, .03f, .01f, tint()); const int coats = 1 + d.n(2);   // coats on hooks
                for (int j = 0; j < coats; ++j) { const float l = d.r(.25f, .36f); box(f, Stuff::Wool, -.1f + .2f * float(j), y + .3f - l, .055f, .08f, l, .035f, tint()); } }
            else if (kind == 2) { box(f, timber, 0, y, .05f, .22f, .012f, .05f, tint()); spots.push_back({f, -.21f, .21f, y + .012f, .052f, .046f, .28f, .4f, Shown::Always}); }
            else { const V3 h = side ? V3{.02f, .13f, .13f} : V3{.13f, .13f, .02f}; const V3 p = map(f, 0, y, .02f);            // wall clock
                room.bodies.push_back({p, h, 0, tint(), side ? Shape::CylX : Shape::CylZ, Stuff::DarkWood, Shown::Always, piece}); box(f, Stuff::Paper, 0, y, .042f, .075f, .075f, .002f, .9f); }
        }
    }
    void hanging() {                                                          // goods from a pole under the ceiling
        const float z = d.r(1.1f, 2.3f), y = 2.62f; const float x = d.r(-.5f, .5f), half = d.r(.4f, .8f);
        if (!freeAir({x, 2.55f, z}, {half + .02f, .34f, .16f}) || mag(x) + half > X1 - .05f) return;
        ++piece; const Frame f{x, z, 0};
        add(f, Shape::CylX, timber, 0, y, 0, half, .018f, .018f, .4f);
        post(f, Stuff::Rope, -half + .06f, (y + Y1) / 2, 0, .008f, (Y1 - y) / 2, .4f); post(f, Stuff::Rope, half - .06f, (y + Y1) / 2, 0, .008f, (Y1 - y) / 2, .4f);
        const int n = 3 + d.n(5); const float p = (2 * half - .2f) / float(n);
        for (int i = 0; i < n; ++i) {
            if (!d.odds(.45f + .5f * stock)) continue;
            const float l = d.r(.09f, .19f); const float r = d.r(.028f, .055f); const float w = r < p * .45f ? r : p * .45f; const float u = -half + .1f + p * (float(i) + .5f);
            hung(f, u, y - .018f, 0, l, w * .75f, tint(), i);
        }
    }

    void fill(const Spot& s, int most) {
        Dice g{d.s ^ (uint64_t(room.bodies.size()) << 32)}; const Shown was = shown; shown = s.shown; ++piece;
        // Cold places sell less fresh food and more that lasts: with baker and greengrocer that is kind 3.
        const float lasting = room.trade < 2 ? .5f * c.cold : 0.f;
        int kind = g.n(4); float u = s.u0; int made = 0;
        while (made < most) {
            const bool change = g.odds(.12f + .5f * untidy); int other = g.n(4); const bool keeps = g.odds(lasting); if (keeps) other = 3;
            if (change) kind = other;
            const Good& q = TRADES[room.trade].good[kind]; const float k = g.r(.88f, 1.12f);
            float hu = q.hu * k, hy = q.hy * k, hv = q.hv * k;
            const bool wide = q.shape == Shape::CylX || q.shape == Shape::Box;
            if (hv > s.hv) { const float m = s.hv / hv; hv = s.hv; if (!wide && q.shape != Shape::CylZ) { hu *= m; hy *= q.shape == Shape::Ball ? m : 1.f; } if (q.shape == Shape::CylX) hy *= m; }
            if (2 * hy > s.free) { const float m = s.free / (2 * hy); hy *= m; if (q.shape != Shape::Box && q.shape != Shape::CylY) { if (q.shape != Shape::CylX) hu *= m; if (q.shape != Shape::CylZ) hv *= m; } }
            float turn = q.shape == Shape::Box && hu > .05f ? (g.u() - .5f) * .5f * untidy : 0.f;
            if (hv + mag(turn) * hu > s.hv) turn = 0;
            const float wide2 = hu + mag(turn) * hv, room2 = hv + mag(turn) * hu;
            if (u + 2 * wide2 > s.u1) break;
            const float gap = g.r(.004f, .03f) * (.6f + untidy); const bool there = g.odds(.35f + .65f * stock);
            const float v = s.v + (g.u() - .5f) * 2 * (s.hv > room2 ? s.hv - room2 : 0.f) * untidy;
            const float colour = g.u();
            if (there && room2 <= s.hv + .0001f) {
                int high = 1 + g.n(q.stack); while (high > 1 && 2 * hy * float(high) > s.free) --high;
                if (high > 1 && untidy < .45f && q.shape == Shape::Box) { add(s.f, q.shape, q.stuff, u + wide2, s.y + hy * float(high), v, hu, hy * float(high), hv, colour, turn); ++made; }
                else for (int i = 0; i < high && made < most; ++i, ++made) { const float c2 = colour + .1f * float(i); add(s.f, q.shape, q.stuff, u + wide2, s.y + hy * float(2 * i + 1), v, hu, hy, hv, c2 > 1 ? c2 - 1 : c2, turn); }
            }
            u += 2 * wide2 + gap + (there ? 0.f : g.r(0.f, .1f));
        }
        shown = was;
    }

    void person(V3 at, float dx, float dz, Pose p, float from, float to) { room.people.push_back({at, dx, dz, p, from, to}); }

    void furnish() {
        const float open = room.open, close = room.close; Frame f;
        const bool shopLike = c.use == Use::Shop || c.use == Use::Tea; const float side = d.odds(.5f) ? 1.f : -1.f;
        room.layout = d.n(3); if (c.small) room.layout = 0;                   // who serves through a window stands right behind it
        const bool hung = d.odds(.1f + .9f * c.cold); if (hung) front = Z0 + .13f;   // the curtain keeps its strip
        // 1. the working place
        if (shopLike && room.layout < 2) {
            if (room.layout == 0) {                                           // counter across, shelves behind it
                const float w = d.r(1.45f, 1.9f), depth = d.r(.42f, .52f), z = d.r(1.63f, 1.77f), h = d.r(.88f, .98f);
                const Frame k{side * (X1 - w / 2), z + depth / 2, 0}; ++piece; take(k, w, depth, .44f); counter(k, w, depth, h);
                access.push_back({side > 0 ? -X1 : X1 - .75f, side > 0 ? -X1 + .75f : X1, 1.2f, 2.5f});
                access.push_back({-X1, X1, z + depth / 2, z + depth / 2 + .56f});   // the keeper's way behind the counter, from wall to wall, so that no pile in the corner narrows it
                const float sw = d.r(.9f, 1.3f), sd = d.r(.24f, .30f), sh = d.r(1.7f, 2.15f); const int boards = 3 + d.n(3);
                const Frame b{side * (X1 - sw / 2), Z1, 0}; ++piece; take(b, sw, sd, 0); shelf(b, sw, sh, sd, boards, .38f); room.desk.behind = Z1 - sd - z - depth / 2;      // the keeper needs .55 m
                person({k.x, 0, (z + depth / 2 + Z1 - sd) / 2}, 0, -1, Pose::Serve, open - .4f, close + .4f);
            } else {                                                          // counter along one side
                const float w = d.r(1.2f, 1.5f), depth = .42f, h = d.r(.88f, .98f), zc = Z1 - .1f - w / 2; const int turn = side > 0 ? 2 : 1;
                const float sd = d.r(.22f, .27f); const Frame b{side * X1, zc, turn}; ++piece; take(b, w, sd, 0);
                const float sh = d.r(1.7f, 2.15f); const int boards = 3 + d.n(3); shelf(b, w, sh, sd, boards, .38f);
                const Frame k{side * (X1 - sd - .70f), zc, turn}; ++piece; take(k, w, depth, .44f); counter(k, w, depth, h); room.desk.behind = .70f;      // narrow fronts squeeze this strip
                access.push_back({side > 0 ? X1 - sd - .70f : -X1, side > 0 ? X1 : -X1 + sd + .70f, .85f, Z1});
                access.push_back({side > 0 ? .1f : -X1 + sd, side > 0 ? X1 - sd : -.1f, .75f, zc - w / 2});
                person({side * (X1 - sd - .35f), 0, zc}, -side, 0, Pose::Serve, open - .4f, close + .4f);
                if (c.use == Use::Shop && d.odds(.8f)) {                      // goods across from the counter
                    const int steps = 2 + d.n(2); const float widest = d.r(.7f, 1.2f);
                    for (int s = steps; s >= 1; --s) { const float tw = widest - .1f * float(steps - s); if (against(side > 0 ? 2 : 4, tw, .05f + .27f * float(s), .1f, f)) { trays(f, tw, s); break; } }
                }
            }
        } else if (c.use == Use::Workshop) {
            const float w = d.r(1.2f, 1.75f), depth = d.r(.5f, .62f); const int walls = room.layout == 0 ? 1 : room.layout == 1 ? 2 : 4;
            if (against(walls, w, depth, .55f, f)) { bench(f, w, depth); const V3 p = map(f, 0, 0, depth + .27f), q = map(f, 0, 0, 0); const float dx = q.x - p.x, dz = q.z - p.z, l = std::sqrt(dx * dx + dz * dz);
                person(p, dx / l, dz / l, Pose::Work, open - .2f, close + .3f); }
        } else {
            const float w = d.r(1.0f, 1.5f); const int walls = 1 + d.n(7);
            if (c.use == Use::Store || c.use == Use::Tea) { const float sd = d.r(.30f, .42f), sh = d.r(1.7f, 2.3f); const int boards = 3 + d.n(2);
                if (against(walls, w, sd, .4f, f)) { shelf(f, w, sh, sd, boards, .3f); const V3 p = map(f, 0, 0, sd + .3f), q = map(f, 0, 0, 0); const float dx = q.x - p.x, dz = q.z - p.z, l = std::sqrt(dx * dx + dz * dz); person(p, dx / l, dz / l, Pose::Work, open, c.use == Use::Tea ? close : open + 3); } }
            else { if (against(6, d.r(1.2f, 1.7f), .86f, .3f, f)) trays(f, 1.2f, 3);
                if (against(1, 1.2f, .3f, .35f, f)) { shelf(f, 1.2f, 2.f, .3f, 4, .38f); person(map(f, 0, 0, .55f), 0, -1, Pose::Serve, open - .4f, close + .4f); } }
        }
        // 2. the stove, and its fuel close by
        const float need = c.use == Use::Tea ? .75f + .25f * c.cold : c.use == Use::Store ? c.cold * .45f : .3f + .9f * c.cold;
        room.stoveWanted = d.odds(need);
        if (room.stoveWanted && against(7, .62f, .62f, .3f, f)) {
            int kind = c.wealth > .7f ? 2 : d.n(2); if (c.wealth > .7f && d.odds(.4f)) kind = 0; stove(f, kind);
        } else if (room.stoveWanted && (against(7, .42f, .44f, .25f, f) || against(7, .42f, .44f, .1f, f))) smallStove(f);
        if (room.stove || room.trade == 22) {
            const bool logs = d.odds(c.wood); const int other = 1 + d.n(3); float w = d.r(.4f, .62f); const float most = room.trade == 22 ? 1.1f : w;
            for (w = most; w > .34f; w -= .12f) if (against(7, w, logs || other != 3 ? .36f : .56f, .1f, f)) { fuel(f, w, logs ? 0 : other, .36f); break; }
        }
        // 3. what the trade needs
        centrepiece();
        if (c.use == Use::Tea) {
            const int tables = 1 + d.n(2);
            for (int i = 0; i < tables; ++i) {
                const float w = d.r(.55f, .8f), depth = d.r(.5f, .62f), h = .72f; if (!against(6, w, depth, .42f, f)) continue;
                table(f, w, depth, h); shown = Shown::Open; served(f, w, depth, h); shown = Shown::Always;
                access.pop_back(); taken.push_back(rect(f, -w / 2, w / 2, depth, depth + .4f));
                const int seats = w > .71f ? 2 : 1;
                for (int k = 0; k < seats; ++k) { const float u = seats == 1 ? 0 : (k ? .2f : -.2f); stool(f, u, depth + .2f, .44f, .15f);
                    const V3 p = map(f, u, .44f, depth + .2f), q = map(f, u, 0, 0); const float dx = q.x - p.x, dz = q.z - p.z, l = std::sqrt(dx * dx + dz * dz); const float a = d.r(open + .5f, close - 1.f); const float stay = d.r(.4f, 1.4f);
                    person(p, dx / l, dz / l, Pose::Sit, a, a + stay); }
            }
        }
        const int piles = c.use == Use::Store ? 3 + d.n(3) : d.n(3);
        for (int i = 0; i < piles; ++i) pile();
        if (c.use != Use::Tea && d.odds(.6f)) { const float w = d.r(.55f, .9f), h = d.r(1.2f, 2.1f); if (against(7, w, .28f, .3f, f)) shelf(f, w, h, .28f, h > 1.6f ? 4 : 3, .32f); }
        if (c.use != Use::Tea && d.odds(.4f) && against(7, .36f, .36f, 0, f)) stool(f, 0, .18f, .46f, .15f);
        // 4. cold draughts: curtain, coats, things on walls and under the ceiling
        if (hung) curtain();
#ifndef CIV_BARE_WALLS
        highWalls();
#endif
        wallThings();
        if (d.odds(c.use == Use::Tea ? .35f : .65f)) hanging();
    }

    // What is left in an empty room. Nothing here is lit.
    void deserted() {
        Frame f; const Why why = room.why; const float side = d.odds(.5f) ? 1.f : -1.f;
        if (why != Why::Rebuild) {                                            // the counter, mostly under a cloth
            const float w = d.r(1.2f, 1.7f), depth = d.r(.42f, .5f), h = d.r(.86f, .96f), z = d.r(1.6f, 1.9f), k = tint(); const Frame g{side * (X1 - w / 2), z + depth / 2, 0}; ++piece; take(g, w, depth, .4f);
            box(g, timber, 0, h / 2, depth / 2, w / 2 - .02f, h / 2, depth / 2 - .02f, k);
            if (d.odds(why == Why::Moved ? .5f : .9f)) {
                const float q = tint(); box(g, Stuff::Cloth, 0, h + .008f, depth / 2, w / 2 - .004f, .008f, depth / 2 - .004f, q); const int folds = 5 + d.n(4); const float p = (w - .02f) / float(folds);
                for (int i = 0; i < folds; ++i) { const float drop = d.r(.25f, .7f); box(g, Stuff::Cloth, -w / 2 + .01f + p * (float(i) + .5f), h - drop / 2, depth - (i & 1 ? .013f : .006f), p * .5f, drop / 2, .006f, q * (i & 1 ? .9f : 1.f)); }
                if (why == Why::Died) { const int things = 1 + d.n(3); for (int i = 0; i < things; ++i) { const float r = d.r(.06f, .12f); const float hy = d.r(.05f, .12f); add(g, Shape::CylY, Stuff::Cloth, ((float(i) + .5f) / float(things) - .5f) * (w - .3f), h + .016f + hy, depth / 2, r, hy, r, q); } }   // things under the cloth
            }
        }
        const float sw = d.r(.8f, 1.2f), sh = d.r(1.6f, 2.1f); const int boards = 3 + d.n(2);
        if ((why == Why::Died || d.odds(.5f)) && against(1, sw, .28f, 0, f)) { shelf(f, sw, sh, .28f, boards, .38f); if (why != Why::Died) spots.clear(); }
        if (why == Why::Moved) { if (d.odds(.7f)) pile(); spots.clear(); if (against(6, .3f, .2f, 0, f)) { post(f, Stuff::Wood, 0, .72f, .1f, .013f, .64f, tint()); box(f, Stuff::Straw, 0, .04f, .1f, .13f, .04f, .03f, tint()); } }   // a broom left behind
        if (why == Why::Damage) {
            if (against(6, .9f, .5f, 0, f)) for (int i = 0; i < 9; ++i) { const float hx = d.r(.04f, .11f), hy = d.r(.03f, .08f), hz = d.r(.04f, .09f); const float turn = d.r(-.5f, .5f); add(f, Shape::Box, i % 3 ? Stuff::Stone : Stuff::Clay, -.32f + .16f * float(i % 5), i < 5 ? hy : .05f + hy, i < 5 ? .13f : .32f, hx * .7f, i < 5 ? hy : .05f + hy, hz * .8f, tint(), turn); }
            if (against(6, .7f, .22f, 0, f)) for (int i = 0; i < 4; ++i) { const float h = d.r(.5f, 1.f); box(f, Stuff::Board, -.24f + .16f * float(i), h, .03f + .03f * float(i % 2), .075f, h, .013f, tint()); }   // boards that came down
            if (against(7, .34f, .34f, 0, f)) post(f, Stuff::Metal, 0, .14f, .17f, .13f, .14f, tint());                                                   // bucket under the leak
        }
        if (why == Why::Rebuild) {
            if (against(7, 1.2f, .5f, .3f, f)) { for (int e : {-1, 1}) { box(f, Stuff::Wood, float(e) * .4f, .70f, .25f, .03f, .035f, .24f, tint()); for (int j : {-1, 1}) box(f, Stuff::Wood, float(e) * .4f, .3325f, .25f + .19f * float(j), .025f, .3325f, .025f, tint()); }
                for (int i = 0; i < 3; ++i) box(f, Stuff::Wood, .02f * float(i), .75f + .03f * float(i / 2), .12f + .18f * float(i % 2), .555f, .015f, .08f, tint());
                person(map(f, 0, 0, .72f), 0, 0, Pose::Work, 8, 17); const V3 a = room.people.back().at, b = map(f, 0, 0, 0); const float dx = b.x - a.x, dz = b.z - a.z, l = std::sqrt(dx * dx + dz * dz); room.people.back().dx = dx / l; room.people.back().dz = dz / l; }
            if (against(7, .46f, .12f, 0, f)) { for (int e : {-1, 1}) box(f, Stuff::Wood, float(e) * .2f, 1.15f, .06f, .022f, 1.15f, .03f, .5f); for (int i = 0; i < 8; ++i) box(f, Stuff::Wood, 0, .25f + .27f * float(i), .06f, .178f, .014f, .016f, .5f); }   // ladder
            const int sacks = 2 + d.n(3); if (against(7, .6f, .4f, 0, f)) for (int i = 0; i < sacks; ++i) box(f, Stuff::Sack, i & 1 ? .02f : -.02f, .07f + .14f * float(i), .2f, .27f, .07f, .17f, tint());
            if (against(7, .32f, .32f, 0, f)) post(f, Stuff::Metal, 0, .13f, .16f, .12f, .13f, tint());
        }
        if (why == Why::Died || why == Why::Moved) { ++piece; const int letters = 2 + d.n(6); for (int i = 0; i < letters; ++i) { const float x = d.r(-.8f, .8f), z = d.r(.62f, 1.15f), turn = d.r(-.6f, .6f); if (freeAir({x, .006f, z}, {.13f, .005f, .12f})) add(Frame{x, z, 0}, Shape::Box, Stuff::Paper, 0, .002f, 0, .075f, .002f, .05f, tint(), turn); } }   // letters pushed under the shutter
        if (freeAir({0, 2.55f, 1.65f}, {.07f, .34f, .07f})) { ++piece; const Frame g{0, 1.65f, 0}; post(g, Stuff::Iron, 0, 2.62f, 0, .008f, .28f, .2f); if (why == Why::Died || d.odds(.3f)) add(g, Shape::Ball, Stuff::Glass, 0, 2.285f, 0, .055f, .055f, .055f, .3f); }   // dead lamp, or only its cord
    }

    void light() {
        const float w = c.wealth;
        const float lo[4] = {300, 300, 150, 60}, hi[4] = {800, 800, 300, 150}; const int k = int(c.use);
        room.lux = lo[k] + (hi[k] - lo[k]) * w;
        const bool shaded = d.odds(c.use == Use::Tea ? .35f : .6f);
        const float rough = room.lux * (shaded ? 21.f : 36.f), each = 1200 + 2000 * w;   // lumens per lux, from trial runs
        int n = int(rough / each) + 1; if (n > 6) n = 6;
        const bool white = c.use == Use::Workshop || w > .75f;
        const float r = std::sqrt(rough / float(n) / (39.48f * 2500.f));      // 2,500 cd/m2 is what the engine gives every lamp body (Place::shining)
        const float y = d.r(2.15f, 2.3f), slide = d.r(-.08f, .08f), hz = shaded ? r + .09f : r + .02f;
        std::vector<V3> where;
        for (int i = 0; i < n; ++i) {                                         // two rows, sparsest place first
            const float gx = n == 1 ? 0 : n == 2 ? (i ? .55f : -.55f) : (i % ((n + 1) / 2)) * 2.f / float((n + 1) / 2 - 1 ? (n + 1) / 2 - 1 : 1) - 1.f;
            const float gz = n <= 2 ? 1.65f : i < (n + 1) / 2 ? 1.2f : 2.25f; bool found = false; V3 at{};
            for (int tryIt = 0; tryIt < 60 && !found; ++tryIt) {
                const float a = d.r(-1.f, 1.f), b = d.r(-1.f, 1.f), spread = .012f * float(tryIt);
                at = {gx * (n > 2 ? .85f : 1.f) + slide + a * spread, y, gz + b * spread};
                found = freeAir({at.x, (at.y - r + Y1) / 2, at.z}, {hz, (Y1 - at.y + r) / 2, hz});
                for (const V3& o : where) if (mag(o.x - at.x) < 2 * hz + .1f && mag(o.z - at.z) < 2 * hz + .1f) found = false;
            }
            if (found) where.push_back(at);
        }
        for (const V3& at : where) {
            ++piece; const Frame f{at.x, at.z, 0};
            post(f, Stuff::Iron, 0, (at.y + r + Y1) / 2, 0, .008f, (Y1 - at.y - r) / 2, .2f);
            if (shaded) { post(f, Stuff::Enamel, 0, at.y + r * .75f, 0, r + .08f, .012f, tint()); post(f, Stuff::Enamel, 0, at.y + r + .03f, 0, r * .8f, .03f, .4f); }
            else post(f, Stuff::Brass, 0, at.y + r + .012f, 0, .03f, .022f, .5f);
            add(f, Shape::Ball, Stuff::LampGlass, 0, at.y, 0, r, r, r, .5f);
            Lamp l{at, 1, r, {1, white ? .80f : .62f, white ? .58f : .30f}, shaded, false}; room.lamps.push_back(l);
        }
        if (!room.lamps.empty()) room.lamps[size_t(d.n(int(room.lamps.size())))].night = d.odds(.12f + .2f * w);
    }
};

// Mean lux on a plane at .9 m, for the lamps' present lumens. Direct light without shadows of furniture,
// plus one even rest from walls (reflectance .35, open front swallows). Calculated, not measured.
inline float meanLux(const Room& room) {
    float sum = 0, flux = 0;
    for (const Lamp& l : room.lamps) flux += l.lumens * (l.shaded ? .85f : 1.f);
    for (int i = 0; i < 5; ++i) for (int j = 0; j < 5; ++j) {
        const float x = -1.16f + .58f * float(i), z = .745f + .49f * float(j);
        for (const Lamp& l : room.lamps) {
            const float dx = x - l.at.x, dz = z - l.at.z, dy = l.at.y - .9f, q = dx * dx + dy * dy + dz * dz;
            sum += l.lumens * (l.shaded ? .85f / 6.2832f : 1 / 12.5664f) * dy / (q * std::sqrt(q));
        }
    }
    const float walls = 2 * 3.f * 2.9f + 2 * 2.9f * 3.f + 2.9f * 2.9f, all = walls + 2.9f * 2.9f, rho = .35f * walls / all;
    return sum / 25 + flux * rho / (all * (1 - rho));
}

// One place in ten of a poor lane has something small that is still open an hour after dusk: a soup window, a kiosk, a workshop with its door open (ordered).
inline Dice smallDice(uint64_t street, uint32_t place) { Dice d{street * 0x9E3779B97F4A7C15ull ^ (uint64_t(place) << 20) ^ 0x5A11ull}; d.next(); return d; }
inline bool smallThing(uint64_t street, Lane lane, uint32_t place) { if (lane != Lane::Poor) return false; Dice d = smallDice(street, place); return d.odds(.10f); }
inline Use smallUse(uint64_t street, uint32_t place) { Dice d = smallDice(street, place); d.next(); const float u = d.u(); return u < .45f ? Use::Tea : u < .72f ? Use::Shop : Use::Workshop; }
// Is there an open front at all at this place of a lane, or a home? Shares: poor lanes "almost only homes" is ordered, the rest is my assumption.
inline bool hasFront(uint64_t street, Lane lane, uint32_t place) {
    if (smallThing(street, lane, place)) return true;
    static constexpr float SHARE[4] = {.95f, .80f, .35f, .06f};
    Dice d{street * 0x9E3779B97F4A7C15ull ^ (uint64_t(place) << 20) ^ 0xF407ull}; d.next(); return d.odds(SHARE[int(lane)]);
}
// Empty rooms: the same every day, because only street and place decide. A place whose left neighbour also drew "empty" stays in use, so no two
// stand empty side by side; the odds are raised to make up for that. Market lanes: every second lane has none at all.
inline bool drawsEmpty(uint64_t street, Lane lane, uint32_t place) {
    static constexpr float SHARE[4] = {1 / 30.f, 1 / 25.f, 1 / 12.f, 1 / 6.f};
    if (lane == Lane::Market) { Dice s{street * 0x9E3779B97F4A7C15ull ^ 0xE3917ull}; s.next(); if (s.odds(.5f)) return false; }
    Dice d{street * 0x9E3779B97F4A7C15ull ^ (uint64_t(place) << 20) ^ 0xE391ull}; d.next();
    return d.odds((1 - std::sqrt(1 - 4 * SHARE[int(lane)])) / 2);
}
inline Why standsEmpty(const Cause& c) {
    if (c.rebuilt) return Why::Rebuild;
    if (c.small) return Why::InUse;
#ifdef CIV_NO_EMPTY_ROOMS
    return Why::InUse;
#endif
    if (!drawsEmpty(c.street, c.lane, c.place) || (c.place > 0 && drawsEmpty(c.street, c.lane, c.place - 1))) return Why::InUse;
    static constexpr float ODDS[4][3] = {{.25f, .25f, .60f}, {.25f, .45f, .60f}, {.30f, .70f, .85f}, {.25f, .70f, .95f}};   // up to: died, moved, damage; rest rebuilding
    Dice d = dice(c, 5); const float u = d.u(); const float* o = ODDS[int(c.lane)];                                         // nobody moves away from a market lane to a better one
    return u < o[0] ? Why::Died : u < o[1] ? Why::Moved : u < o[2] ? Why::Damage : Why::Rebuild;
}
// Closing time by kind of lane, from dice of its own, so that it never changes a room's furniture.
inline void hours(const Cause& c, Room& room) {
    const Trade& t = TRADES[room.trade]; Dice h = dice(c, 2), e = dice(c, 4);
    const float a = h.r(-.5f, .5f), b = h.r(-.8f, .8f), pick = e.u(), at = e.u(), cleans = e.u(), howLong = e.u();
    room.open = t.from + a; room.close = t.to + b + .8f * (c.dusk - 18.5f);
    const float latest = c.dusk + .3f * (at - .5f); if (room.close > latest) room.close = latest;      // without evening hours: shut by dusk
    static constexpr bool SMALL[10] = {true, true, false, false, true, true, true, true, true, false};  // food and small goods among the shops
    float lo = 0, hi = 0;                                                     // hours after dusk
    if (c.lane == Lane::Market) {
        if (c.use == Use::Tea || (c.use == Use::Shop && SMALL[room.trade])) { lo = 3.8f; hi = 5.6f; }
        else if (c.use == Use::Workshop) { lo = 1; hi = 2; }
        else if (c.use == Use::Shop) { lo = 1.5f; hi = 3; }                   // cloth, ironmonger, boots: my assumption, like the main street
    } else if (c.lane == Lane::Main) {
        if (c.use == Use::Tea) { lo = 3.2f; hi = 4.8f; } else if (c.use == Use::Shop) { lo = 1.3f; hi = 2.7f; }
    } else if (c.small) { lo = 1.1f; hi = c.use == Use::Workshop ? 1.8f : 2.8f; }
    else if (c.lane == Lane::Plain ? pick < .2f : pick < .05f) { lo = 1; hi = 2; }
    if (hi > 0) { room.evening = true; room.close = c.dusk + lo + (hi - lo) * at; if (room.close > 27.4f) room.close = 27.4f;
        if (room.open < room.close - 16) room.open = room.close - 16; }       // who stays late starts later
    room.clean = cleans < .35f ? .25f + .65f * howLong : 0;
}
inline bool shutterDown(const Room& r, float hour) { const float h = hour < 4 ? hour + 24 : hour; if (r.why == Why::Rebuild) return h < 8 || h >= 17; return h < r.open - .1f || h >= r.close; }
inline bool cleaning(const Room& r, float hour) { const float h = hour < 4 ? hour + 24 : hour; return h >= r.close && h < r.close + r.clean; }

inline Room make(const Cause& c) {
    Room room; room.trade = pickTrade(c); const Trade& t = TRADES[room.trade]; Dice h = dice(c, 2);
    room.face = !c.small ? Face::Wide : c.use == Use::Workshop ? Face::Door : Face::Hatch;
    room.why = standsEmpty(c); h.u(); h.u(); hours(c, room);                                             // the first two draws belong to the hours
    Builder w{c, t, room, dice(c, 3), {}, {}, {}, Z0, 0, Shown::Always, 1 - c.tidy, 0, Stuff::Wood};
    w.stock = .35f + .4f * c.wealth + .25f * h.u(); w.timber = h.odds(.25f + .4f * c.wealth) ? Stuff::DarkWood : h.odds(.8f) ? Stuff::Wood : Stuff::Board;
    if (room.empty()) {
        Dice q = dice(c, 6); const float years = q.u(); const float left = q.r(.25f, .75f); room.open = room.close = room.clean = 0; room.evening = false;
        room.dust = room.why == Why::Rebuild ? .3f : .45f + .55f * years; room.signLeft = room.why == Why::Rebuild ? 0 : left;
        w.stock = .1f; w.deserted(); for (size_t i = 0; i < w.spots.size() && i < 3; ++i) w.fill(w.spots[i], 3);
        return room;
    }
    w.furnish(); w.light();
    for (Person& p : room.people) { const float end = p.pose == Pose::Sit ? room.close - .1f : room.close + (room.clean > 0 ? room.clean : .1f); if (p.to > end || (p.pose != Pose::Sit && p.to > room.close)) p.to = end; }
    if (!room.lamps.empty()) { const float now = meanLux(room); for (Lamp& l : room.lamps) l.lumens = room.lux / now; }
    // goods last, eye height and front first, so that the number of bodies stays bounded
    std::vector<Spot>& s = w.spots;
    for (size_t i = 1; i < s.size(); ++i) for (size_t j = i; j > 0 && s[j].rank < s[j - 1].rank; --j) { const Spot x = s[j]; s[j] = s[j - 1]; s[j - 1] = x; }
    const int target = 135 + int(60 * w.stock);
    for (size_t i = 0; i < s.size(); ++i) {
        const int left = target - int(room.bodies.size()), share = left / int(s.size() - i) * 3 / 2;
        const int hard = BODIES_MOST - int(room.bodies.size()); int most = share < 3 ? 3 : share; if (most > hard) most = hard;
        if (most > 0) w.fill(s[i], most);
    }
    return room;
}

// What stands on the street before an open front: the shop's own goods. Origin = middle of the front at street level, street at -z, no deeper than .75 m;
// the middle .6 m stays clear for whoever goes in. Two versions per trade are enough: the rooms behind differ.
inline Room outside(int trade, uint32_t version) {
    Room room; room.trade = trade; const Trade& t = TRADES[trade]; Cause c; c.street = 815; c.place = uint32_t(trade) * 8 + version; c.use = t.use; Dice h = dice(c, 7); c.wealth = h.r(.3f, .8f); c.tidy = h.r(.3f, .9f);
    Builder w{c, t, room, dice(c, 8), {}, {}, {}, Z0, 0, Shown::Always, 1 - c.tidy, .85f, h.odds(.4f) ? Stuff::DarkWood : Stuff::Wood}; Dice& d = w.d;
    const float s = d.odds(.5f) ? 1.f : -1.f; const Frame a{s * .88f, -.05f, 0}, b{s * -.92f, -.05f, 0};      // a: the main thing, up to 1.1 m wide; b: something small
    if (c.use == Use::Tea) {                                                  // a table to sit at, a board with today's dishes
        const float th = d.r(.68f, .74f); w.table(a, .62f, .56f, th); w.served(a, .62f, .56f, th); w.stool(a, -.41f, .30f, .45f, .13f); w.stool(a, .45f, .28f, .45f, .13f);
        const float k = d.u(); w.box(b, w.timber, 0, .48f, .16f, .26f, .42f, .012f, k); w.box(b, Stuff::Iron, 0, .52f, .174f, .22f, .32f, .003f, .1f); for (int e = -1; e <= 1; e += 2) w.box(b, w.timber, float(e) * .235f, .45f, .10f, .02f, .45f, .02f, k);
        for (int i = 0; i < 5; ++i) { const float l = d.r(.08f, .17f); w.box(b, Stuff::Paper, l - .18f, .76f - .11f * float(i), .1785f, l, .010f, .0015f, .9f); }
    } else if (c.use == Use::Store) {
        if (trade == 22) { w.fuel(a, 1.05f, int(version & 1), .42f); w.sack(b, -.16f, .2f, .13f, .24f, false); w.sack(b, .16f, .22f, .125f, .21f, false); }
        else if (trade == 24) { for (int i = 0; i < 3; ++i) { const float hy = d.r(.34f, .42f); w.barrel(a, -.36f + .36f * float(i), .22f, .165f, hy); } w.crate(b, 0, .2f, 0, .24f, .15f, .18f); w.spots.push_back({b, -.22f, .22f, .30f, .2f, .16f, .4f, .1f, Shown::Always}); }
        else { float y = 0; for (int i = 0; i < 2 + int(version & 1); ++i) { const float hy = d.r(.13f, .18f); const float off = d.r(-.02f, .02f); w.crate(a, -.27f + off, .24f, y, .25f, hy, .20f); y += 2 * hy; } w.spots.push_back({a, -.48f, -.06f, y, .24f, .17f, .5f, .1f, Shown::Always});
            const float hy = d.r(.14f, .19f); w.crate(a, .28f, .25f, 0, .25f, hy, .21f); w.spots.push_back({a, .06f, .50f, 2 * hy, .25f, .18f, .5f, .0f, Shown::Always});
            if (trade == 23) { w.sack(b, -.17f, .2f, .13f, .26f, true); w.sack(b, .15f, .2f, .125f, .22f, true); } else w.barrel(b, 0, .2f, .16f, .38f); }
    } else if (trade == 10) {                                                 // carpenter: boards against the wall, a stool just finished, a trestle with work
        for (int i = 0; i < 6; ++i) { const float l = d.r(.8f, 1.15f); w.box(b, Stuff::Wood, -.36f + .14f * float(i), l, .05f + .035f * float(i % 3), .06f, l, .015f, d.u()); }
        w.table(a, 1.05f, .45f, .72f); w.spots.push_back({a, -.48f, .48f, .72f, .22f, .16f, .4f, 0, Shown::Always}); w.stool(a, 0, .22f, .44f, .15f);
    } else if (trade == 11) {                                                 // smith: bars in a barrel, hoops, finished pieces on a low bench
        w.barrel(b, 0, .22f, .18f, .30f); for (int i = 0; i < 7; ++i) { const float u = d.r(-.11f, .11f); const float v = d.r(-.10f, .10f); const float l = d.r(.45f, .65f); w.post(b, Stuff::Iron, u, l + .02f, .22f + v, .011f, l, d.u()); }
        w.table(a, 1.05f, .42f, .52f); w.spots.push_back({a, -.48f, .48f, .52f, .21f, .16f, .5f, 0, Shown::Always}); for (int i = 0; i < 3; ++i) w.post(a, Stuff::Iron, -.32f + .32f * float(i), .03f + .02f * float(i), .21f, .13f, .03f + .02f * float(i), .3f);
    } else if (trade == 14) {                                                 // engines: one on its stand, parts on a crate
        w.box(a, Stuff::Iron, 0, .05f, .28f, .40f, .05f, .24f, .2f); w.box(a, Stuff::Enamel, 0, .36f, .28f, .27f, .26f, .18f, d.u()); for (int i = 0; i < 4; ++i) w.post(a, Stuff::Metal, -.195f + .13f * float(i), .70f, .28f, .048f, .08f, .6f);
        w.add(a, Shape::CylX, Stuff::Iron, s * .31f, .38f, .28f, .04f, .17f, .17f, .3f); w.add(a, Shape::CylX, Stuff::Metal, 0, .30f, .48f, .24f, .022f, .022f, .5f);
        w.crate(b, 0, .22f, 0, .26f, .17f, .19f); w.spots.push_back({b, -.24f, .24f, .34f, .22f, .16f, .4f, 0, Shown::Always});
    } else {                                                                  // everybody else: stepped trays with the goods, and one good in bulk
        const int steps = 2 + int(version & 1); w.trays(a, 1.05f, steps);
        if (d.odds(.5f)) { w.crate(b, 0, .2f, 0, .24f, .14f, .17f); w.spots.push_back({b, -.22f, .22f, .28f, .2f, .15f, .45f, 0, Shown::Always}); } else { w.table(b, .5f, .4f, .6f); w.spots.push_back({b, -.23f, .23f, .6f, .2f, .16f, .45f, 0, Shown::Always}); }
    }
    for (const Spot& q : w.spots) w.fill(q, 22);
    return room;
}

// The deep doorway between shutter and room (z -.30 to .44 in the room's frame, side walls at x = +-1.45): narrow shelves on both sides, goods on a rail above the way in.
// Whoever looks along the lane sees mostly this. All of it lies behind the shutter, so a closed shop shows none of it.
inline Room doorway(int trade, uint32_t version) {
    Room room; room.trade = trade; const Trade& t = TRADES[trade]; Cause c; c.street = 816; c.place = uint32_t(trade) * 8 + version; c.use = t.use; Dice h = dice(c, 7); c.wealth = h.r(.3f, .8f); c.tidy = h.r(.3f, .9f);
    Builder w{c, t, room, dice(c, 8), {}, {}, {}, Z0, 0, Shown::Always, 1 - c.tidy, .9f, h.odds(.4f) ? Stuff::DarkWood : Stuff::Wood}; Dice& d = w.d;
    for (int e = -1; e <= 1; e += 2) { const Frame g{float(e) * X1, .07f, e < 0 ? 1 : 2}; const int rows = 3 + d.n(2); const float k = d.u(), from = d.r(.75f, .95f), step = (2.32f - from) / float(rows);
        for (int j = -1; j <= 1; j += 2) w.box(g, w.timber, float(j) * .345f, 1.16f, .075f, .013f, 1.16f, .075f, k);
        for (int i = 0; i <= rows; ++i) { const float y = from + step * float(i); w.box(g, w.timber, 0, y, .078f, .332f, .011f, .072f, k); if (i < rows) w.spots.push_back({g, -.32f, .32f, y + .011f, .08f, .062f, step - .05f, float(i), Shown::Always}); }
        const Frame q{float(e) * .82f, -.16f, 0}; const float y = d.r(2.28f, 2.36f); w.add(q, Shape::CylX, Stuff::Iron, 0, y, 0, .46f, .011f, .011f, .3f); const int n = 4 + d.n(3);
        for (int j = -1; j <= 1; j += 2) w.post(q, Stuff::Iron, float(j) * .42f, (y + 2.75f) / 2, 0, .006f, (2.75f - y) / 2, .3f);
        for (int i = 0; i < n; ++i) { const float l = d.r(.10f, .24f), r = d.r(.035f, .06f), c2 = d.u(); w.hung(q, ((float(i) + .5f) / float(n) - .5f) * .86f, y - .01f, 0, l, r, c2, i); } }
    for (const Spot& q : w.spots) w.fill(q, 9);
    return room;
}

// What the hour changes. Every room switches at its own minute.
inline bool isOpen(const Room& r, float hour) { const float h = hour < 4 ? hour + 24 : hour; return h >= r.open && h < r.close; }
inline float lampOn(const Room& r, const Lamp& l, float hour, float dusk) {
    const float h = hour < 4 ? hour + 24 : hour;
    if (h >= r.open - .4f && h < r.close) return h < 9.f || h > dusk - 2.f || r.lux > 450 ? 1.f : .5f;
    if (cleaning(r, hour)) return &l == &r.lamps[0] ? 1.f : 0.f;              // seen only as a gap of light at the shutter
    return l.night ? .15f : 0.f;
}
inline bool isThere(const Person& p, float hour) { const float h = hour < 4 ? hour + 24 : hour; return h >= p.from && h < p.to; }

}  // namespace civ::open_rooms
#endif
