// Furnished homes by rules: who lives there, how rich, how tidy, which climate, which trade, which hour.
// Input is a list of clear floor rectangles (Floor); output are bodies, lamps and places for people in each rectangle's own frame:
// middle of the floor = 0, x and z along its sides, y up. Everything stands on the floor or hangs from the ceiling in the middle;
// nothing is fixed to walls, because the list doesn't say where they are. Nothing but lamp, fan and flue is higher than 1.9 m.
// Same arithmetic rules as open-rooms.hpp (its basic types are used, not its rooms). Build with -ffp-contract=off.
#ifndef CIV_HOME_ROOMS      // a guard by name: the same file may lie in the kit and beside the homes
#define CIV_HOME_ROOMS
#include <cstdlib>
#include "open-rooms.hpp"
#include <string>

namespace civ::home_rooms {
using open_rooms::Body; using open_rooms::Lamp; using open_rooms::V3; using open_rooms::Dice; using open_rooms::Shape; using open_rooms::Stuff;
using open_rooms::Shown; using open_rooms::Frame; using open_rooms::Rect; using open_rooms::hits; using open_rooms::mag;
using S = Shape; using M = Stuff;
constexpr Shown DAY = Shown::Open, NIGHT = Shown::Closed, EVER = Shown::Always;   // fold-away things differ between day and night

struct Floor {                    // sides: 0 -z, 1 +x, 2 +z, 3 -x; -1 none
    std::string use; float hx = 1, hz = 1, high = 2.6f; int door = 0, window = -1; float su = 9, sv = 9; int stoveSide = -1;
    float y = 0, yaw = 0, x = 0, z = 0, flueTop = 0;
};
enum class Job : uint8_t { Casting, Shipbreaking, Gardening, Herding };      // Herding: herders and craftsmen of a cold, dry mountain pass
struct Life {
    uint64_t street = 1; uint32_t place = 0; Job job = Job::Casting;
    float mean = 10, dry = .5f;                 // yearly mean in degrees C; 0 wet .. 1 dry
    float wealth = .5f, tidy = .5f, dusk = 21.5f;
    float evening = 0;                          // the hour meals and bedtimes hang on; 0: as dusk. Where it gets dark at another hour than people live by, dusk says when lamps are needed and this says when people sleep
    float eve() const { return evening > 0 ? evening : dusk; }
    int adults = 2, children = 1, old = 0;
    int people() const { return adults + children + old; }
};
enum class Kind : uint8_t { BoxBed, Bed, Bunk, Cot, StringBed, Hammock, WallBed, BenchBed, Bedroll, TileStove, IronStove, Range, SmallRange, Hob,
    Worktop, WaterJars, Washstand, Tub, Shower, Privy, Table, FoldTable, LowTable, Chest, Wardrobe, Shelf, Lockers, SeedDrawers, CoatStand, BootRack,
    DryingRack, Fuel, RopeBench, SalvageBench, PottingBench, ToolRack, Desk, Loom, Armchair, FleeceBench, LongChair, ToyBox, PlayMat, FloorLamp, Books, Screen, Baskets, Count };
inline const char* const KINDS[] = {"box bed", "bed", "bunk", "cot", "string bed", "hammock", "wall bed", "bench bed", "bedroll", "tiled stove", "iron stove", "range", "small range", "hob",
    "worktop", "water jars", "washstand", "tub", "shower", "privy", "table", "folding table", "low table", "chest", "wardrobe", "shelf", "lockers", "seed drawers", "coat stand", "boot rack",
    "drying rack", "fuel", "rope bench", "salvage bench", "potting bench", "tool rack", "desk", "loom", "armchair", "fleece bench", "long chair", "toy box", "play mat", "floor lamp", "books", "screen", "baskets"};
enum class Doing : uint8_t { Sleep, Eat, Cook, Work, Rest, Play, Away };
struct Spot { int room; V3 at; Doing doing; };
struct Piece { Kind kind; Rect day, night; Rect front; bool anySide, byNight; Rect end[2]; bool ends; };   // front: where one stands to use it
struct Room { std::vector<Body> bodies; std::vector<Lamp> lamps; std::vector<Piece> pieces; float lux = 0; bool skipped = false; int trade = 0; };      // trade: 1 a shop, 2 a tap room; no household things in there, lamps by opening hours
struct Home { std::vector<Room> rooms; std::vector<Spot> spots; std::vector<int> bedOf; std::vector<std::string> unmet; int stoves = 0; };

struct Want { float w, d, nw = 0, nd = 0; bool tall = false, end = false, any = false, window = false, byNight = false; float front = .6f; float ends = 0; };   // ends > 0: one of its two ends must be free to walk to, over this depth from the wall
struct At { Frame f; bool end = false; };

struct Maker {
    const Life& c; const std::vector<Floor>& floors; Home& home; Dice d; int climate;   // 0 cold, 1 mild, 2 hot
    float untidy, pal[3]; M timber, soft, frame; int now = 0;

    Room& room() { return home.rooms[size_t(now)]; }
    const Floor& floor() const { return floors[size_t(now)]; }
    // ---- bodies: u along the side, v into the room
    void put(const Frame& f, S s, M m, float u, float y, float v, float hu, float hy, float hv, float tint = .5f, Shown w = EVER, float turn = 0) {
        const bool side = f.turn == 1 || f.turn == 2;
        if (side && s == S::CylX) s = S::CylZ; else if (side && s == S::CylZ) s = S::CylX;
        room().bodies.push_back({open_rooms::Builder::map(f, u, y, v), side ? V3{hv, hy, hu} : V3{hu, hy, hv}, turn, tint, s, m, w, uint8_t(room().pieces.size())});
    }
    void box(const Frame& f, M m, float u, float y, float v, float hu, float hy, float hv, float t = .5f, Shown w = EVER) { put(f, S::Box, m, u, y, v, hu, hy, hv, t, w); }
    void post(const Frame& f, M m, float u, float y, float v, float r, float hy, float t = .5f, Shown w = EVER) { put(f, S::CylY, m, u, y, v, r, hy, r, t, w); }
    void ball(const Frame& f, M m, float u, float y, float v, float r, float t = .5f, Shown w = EVER) { put(f, S::Ball, m, u, y, v, r, r, r, t, w); }
    float shade(int i) { const float t = pal[i] + d.r(-.05f, .05f); return t < 0 ? 0 : t > 1 ? 1 : t; }
    float any() { return d.u(); }

    // ---- finding a place
    static bool in(const Rect& r, float x, float z) { return x > r.x0 && x < r.x1 && z > r.z0 && z < r.z1; }
    static Rect wide(const Rect& r, float g) { return {r.x0 - g, r.x1 + g, r.z0 - g, r.z1 + g}; }
    int entry() const { const Floor& f = floor(); return f.door >= 0 ? f.door : f.window >= 0 ? (f.window + 2) % 4 : 0; }
    // Can every piece be used, coming from the door side? 10 cm steps, a person 60 cm wide. By night only beds and what is needed at night.
    bool walkable(bool night) {
        const Floor& f = floor(); constexpr float G = .1f, R = .30f, OUT = .5f; const int e = entry();
        const float x0 = -f.hx - (e == 3 ? OUT : 0), x1 = f.hx + (e == 1 ? OUT : 0), z0 = -f.hz - (e == 0 ? OUT : 0), z1 = f.hz + (e == 2 ? OUT : 0);
        const int X = int((x1 - x0) / G) + 1, Z = int((z1 - z0) / G) + 1; std::vector<char> state(size_t(X * Z), 0); std::vector<int> go;
        const auto px = [&](int i) { return x0 + G * float(i); }; const auto pz = [&](int k) { return z0 + G * float(k); };
        std::vector<Rect> solid; for (const Piece& p : room().pieces) { const Rect& r = night ? p.night : p.day; if (r.x1 > r.x0) solid.push_back(wide(r, R - .02f)); }
        const auto open = [&](int i, int k) { const float x = px(i), z = pz(k); if (x < x0 + (e == 3 ? 0 : .2f) || x > x1 - (e == 1 ? 0 : .2f) || z < z0 + (e == 0 ? 0 : .2f) || z > z1 - (e == 2 ? 0 : .2f)) return false;
            for (const Rect& r : solid) if (in(r, x, z)) return false;
            return true; };
        const auto add = [&](int i, int k) { if (i < 0 || k < 0 || i >= X || k >= Z) return; char& s = state[size_t(k * X + i)]; if (s) return; s = open(i, k) ? 1 : 2; if (s == 1) go.push_back(k * X + i); };
        for (int k = 0; k < Z; ++k) for (int i = 0; i < X; ++i) { const float x = px(i), z = pz(k); if (e == 0 ? z < -f.hz - .15f : e == 1 ? x > f.hx + .15f : e == 2 ? z > f.hz + .15f : x < -f.hx - .15f) add(i, k); }
        while (!go.empty()) { const int q = go.back(); go.pop_back(); const int i = q % X, k = q / X; add(i + 1, k); add(i - 1, k); add(i, k + 1); add(i, k - 1); }
        for (const Piece& p : room().pieces) { if (night && !p.byNight) continue; const Rect r = p.anySide ? wide(night ? p.night : p.day, .45f) : wide(p.front, .02f); bool ok = false;
            for (int k = 0; k < Z && !ok; ++k) for (int i = 0; i < X && !ok; ++i) ok = state[size_t(k * X + i)] == 1 && in(r, px(i), pz(k));
            if (!ok) return false;
            if (p.ends && !night) { bool in2 = false; for (const Rect& e2 : p.end) for (int k = 0; k < Z && !in2; ++k) for (int i = 0; i < X && !in2; ++i) in2 = state[size_t(k * X + i)] == 1 && in(e2, px(i), pz(k)); if (!in2) return false; } }
        static const bool ways = [] { const char* q = std::getenv("PERI_HOME_WAYS"); return q && *q == '1'; }();      // put-homeways.py
        if (ways && !noPocket(night)) return false;
        return true;
    }
    // The walking player: every spot where he fits must be joined to the door side by spots where he fits. A little less than his .65 m, so a room is refused rather than a trap let through; steps of 10 cm.
    bool noPocket(bool night) {
        const Floor& f = floor(); constexpr float G = .1f; const int e = entry(); constexpr float widths[3] = {.45f, .55f, .65f};
        for (const float W : widths) {
            const float in_ = std::min(W, std::min(f.hx, f.hz) - .05f); const float x0 = -f.hx + (e == 3 ? 0 : in_), x1 = f.hx - (e == 1 ? 0 : in_), z0 = -f.hz + (e == 0 ? 0 : in_), z1 = f.hz - (e == 2 ? 0 : in_); if (x1 <= x0 || z1 <= z0) continue;
            const int X = int((x1 - x0) / G) + 1, Z = int((z1 - z0) / G) + 1; std::vector<char> state(size_t(X * Z), 0); std::vector<int> go;
            for (int k = 0; k < Z; ++k) for (int i = 0; i < X; ++i) { const float x = x0 + G * float(i), z = z0 + G * float(k); bool free = true; for (const Piece& p : room().pieces) { const Rect& r = night ? p.night : p.day; if (r.x1 > r.x0 && in(wide(r, W), x, z)) { free = false; break; } } state[size_t(k * X + i)] = free ? 1 : 0; }
            const auto add = [&](int i, int k) { if (i < 0 || k < 0 || i >= X || k >= Z) return; char& s = state[size_t(k * X + i)]; if (s == 1) { s = 2; go.push_back(k * X + i); } };
            if (e == 0 || e == 2) for (int i = 0; i < X; ++i) add(i, e == 0 ? 0 : Z - 1); else for (int k = 0; k < Z; ++k) add(e == 3 ? 0 : X - 1, k);
            while (!go.empty()) { const int q = go.back(); go.pop_back(); const int i = q % X, k = q / X; add(i + 1, k); add(i - 1, k); add(i, k + 1); add(i, k - 1); }
            for (char q : state) if (q == 1) return false;
        }
        return true;
    }
    static Frame frameAt(const Floor& f, int side, float along) {       // along: position on that side in room coordinates
        return side == 2 ? Frame{along, f.hz, 0} : side == 3 ? Frame{-f.hx, along, 1} : side == 1 ? Frame{f.hx, along, 2} : Frame{along, -f.hz, 3};
    }
    bool settle(Kind kind, const Want& w, const Frame& f, bool end) {
        const float a = end ? w.d : w.w, b = end ? w.w : w.d; const float na = w.nd > 0 ? (end ? w.nd : w.nw) : a, nb = w.nd > 0 ? (end ? w.nw : w.nd) : b;
        const float stand = kind == Kind::Loom || kind == Kind::RopeBench || kind == Kind::SalvageBench || kind == Kind::PottingBench ? a / 6 : a / 2;      // one works at the middle of a bench, a free corner is not enough
        const Rect day = open_rooms::Builder::rect(f, -a / 2, a / 2, 0, b), night = open_rooms::Builder::rect(f, -na / 2, na / 2, 0, nb), front = open_rooms::Builder::rect(f, -stand, stand, b, b + w.front);
        const Floor& q = floor();
        for (const Rect& r : {day, night}) if (r.x0 < -q.hx - .002f || r.x1 > q.hx + .002f || r.z0 < -q.hz - .002f || r.z1 > q.hz + .002f) return false;
        for (const Piece& p : room().pieces) if (hits(day, p.day) || hits(night, p.night)) return false;
        room().pieces.push_back({kind, day, night, front, w.any || end, w.byNight, {open_rooms::Builder::rect(f, -a / 2 - .45f, -a / 2, 0, w.ends), open_rooms::Builder::rect(f, a / 2, a / 2 + .45f, 0, w.ends)}, w.ends > 0});
        if (walkable(false) && walkable(true)) return true;
        room().pieces.pop_back(); return false;
    }
    bool find(Kind kind, const Want& w, At& out) {
        const Floor& f = floor(); const int first = d.n(4), ends = w.end ? 2 : 1; const float loose = d.u(); const bool endFirst = d.odds(.35f);
        for (int e = 0; e < ends; ++e) for (int pass = w.window && f.window >= 0 ? 0 : 1; pass < 2; ++pass) for (int k = 0; k < 4; ++k) {
            const bool end = ends == 2 && ((e == 1) != endFirst); const int side = pass == 0 ? f.window : (first + k) % 4;
            if (pass == 0 && k) break;
            if (side == entry() || (w.tall && side == f.window)) continue;
            const float a = end ? w.d : w.w, na = w.nd > 0 ? (end ? w.nd : w.nw) : a, half = (a > na ? a : na) / 2, len = side % 2 ? f.hz : f.hx;
            if (len < half) continue;
            std::vector<float> at; const float lo = -len + half, hi = len - half;
            if (d.odds(.5f)) { at.push_back(lo); at.push_back(hi); } else { at.push_back(hi); at.push_back(lo); }
            if (c.tidy < .35f) at.insert(at.begin(), lo + (hi - lo) * loose);
            for (const Piece& p : room().pieces) for (const Rect& r : {p.day, p.night}) { const float r0 = side % 2 ? r.z0 : r.x0, r1 = side % 2 ? r.z1 : r.x1; const float gap = .03f + .06f * untidy; at.push_back(r0 - half - gap); at.push_back(r1 + half + gap); }
            at.push_back(lo + (hi - lo) * .5f); at.push_back(lo + (hi - lo) * loose);
            for (float t : at) { if (t < lo - .001f || t > hi + .001f) continue; const Frame g = frameAt(f, side, t); if (settle(kind, w, g, end)) { out = {g, end}; return true; } }
        }
        return false;
    }
    void spot(const Frame& f, float u, float y, float v, Doing what) { home.spots.push_back({now, open_rooms::Builder::map(f, u, y, v), what}); }

    // ---- beds. a along the bed (head at -), b across
    void bedParts(const At& p, float len, float wid, float base, int sleepers, bool warm, Shown w, float b0 = 0) {
        const auto part = [&](S s, M m, float a, float y, float b, float ha, float hy, float hb, float t) { if (p.end) put(p.f, s == S::CylX ? S::CylZ : s, m, b, y, len / 2 + a, hb, hy, ha, t, w); else put(p.f, s, m, a, y, b0 + wid / 2 + b, ha, hy, hb, t, w); };
        const float t = shade(0), q = warm ? .075f : .02f;
        part(S::Box, warm ? M::Wool : M::Cloth, 0, base + .06f, 0, len / 2 - .05f, .06f, wid / 2 - .04f, .8f);
        const float low = len / 2 - .06f, slip = untidy * d.r(0.f, .25f);
        part(S::Box, warm ? M::Wool : M::Cloth, .22f + slip / 2, base + .12f + q, 0, low - .24f - slip / 2, q, wid / 2 - .015f, t);
        if (warm) part(S::CylZ, M::Wool, -.05f + slip, base + .12f + 2 * q, 0, .06f, .06f, wid / 2 - .03f, shade(1));   // fold turned back
        for (int i = 0; i < sleepers; ++i) { const float b = sleepers == 1 ? 0 : (i ? .25f : -.25f) * wid; part(S::Box, M::Cloth, -len / 2 + .24f, base + .17f, b, .15f, .05f, sleepers == 1 ? wid * .36f : wid * .2f, .85f);
            const V3 at = p.end ? open_rooms::Builder::map(p.f, b, base + .15f, len / 2) : open_rooms::Builder::map(p.f, 0, base + .15f, b0 + wid / 2 + b); home.spots.push_back({now, at, Doing::Sleep}); }
    }
    bool boxBed(int n) {                                                      // wooden cupboard to sleep in: keeps the warmth of the sleepers
        const float len = 2.06f, wid = n == 2 ? 1.36f : 1.0f, h = d.r(1.74f, 1.86f); At p; if (!find(Kind::BoxBed, {len, wid, 0, 0, true, false, false, false, true}, p)) return false;
        const float t = any(); box(p.f, timber, 0, .19f, wid / 2 - .01f, len / 2 - .03f, .19f, wid / 2 - .01f, t);
        for (int e : {-1, 1}) box(p.f, timber, float(e) * (len / 2 - .015f), h / 2, wid / 2, .015f, h / 2, wid / 2, t);
        box(p.f, timber, 0, h / 2, .012f, len / 2 - .03f, h / 2, .012f, t * .9f); box(p.f, timber, 0, h - .015f, wid / 2, len / 2, .015f, wid / 2, t);
        box(p.f, timber, 0, h - .12f, wid - .012f, len / 2 - .03f, .09f, .012f, any());
        const int drawers = 2 + d.n(2); for (int i = 0; i < drawers; ++i) { const float u = ((float(i) + .5f) / float(drawers) - .5f) * (len - .1f); box(p.f, timber, u, .19f, wid - .006f, (len - .1f) / float(drawers) / 2 - .02f, .13f, .006f, t * .8f); }
        for (int e : {-1, 1}) { const int folds = 2 + d.n(3); for (int i = 0; i < folds; ++i) post(p.f, soft, float(e) * (len / 2 - .07f - .055f * float(i)), (h - .2f + .42f) / 2, wid - .05f - (i & 1 ? .015f : 0.f), .032f, (h - .2f - .42f) / 2, shade(1)); }
        bedParts({p.f, false}, len - .06f, wid - .06f, .38f, n, true, EVER, .03f); return true;
    }
    bool bed(int n, bool child) {
        const float len = child ? 1.5f : 1.98f, wid = n == 2 ? 1.32f : child ? .68f : .86f; At p; if (!find(child ? Kind::Cot : Kind::Bed, {len, wid, 0, 0, false, true, true, false, true}, p)) return false;
        const float base = child ? .26f : d.r(.28f, .40f), t = any(); const float hu = p.end ? wid / 2 : len / 2, hv = p.end ? len / 2 : wid / 2;
        const int style = d.n(3);
        if (style == 0) box(p.f, timber, 0, base / 2, hv, hu - .02f, base / 2, hv - .02f, t);
        else { box(p.f, frame, 0, base - .05f, hv, hu - .01f, .05f, hv - .01f, t); for (int i = 0; i < 4; ++i) post(p.f, frame, (i & 1 ? 1.f : -1.f) * (hu - .05f), (base - .1f) / 2, i & 2 ? 2 * hv - .05f : .05f, .025f, (base - .1f) / 2, t); }
        const float hh = d.r(.7f, 1.05f); if (p.end) box(p.f, style == 1 ? frame : timber, 0, hh / 2, .015f, hu, hh / 2, .015f, t); else box(p.f, style == 1 ? frame : timber, -hu + .015f, hh / 2, hv, .015f, hh / 2, hv, t);
        bedParts(p, len, wid, base, n, climate == 0, EVER); return true;
    }
    bool bunk() {
        const float len = 1.95f, wid = .82f; At p; if (!find(Kind::Bunk, {len, wid, 0, 0, true, false, false, false, true}, p)) return false;
        const float t = any(); for (int i = 0; i < 4; ++i) box(p.f, frame, (i & 1 ? 1.f : -1.f) * (len / 2 - .03f), .85f, i & 2 ? wid - .03f : .03f, .03f, .85f, .03f, t);
        for (float y : {.30f, 1.18f}) { box(p.f, frame, 0, y - .04f, wid / 2, len / 2 - .06f, .04f, wid / 2, t); bedParts({p.f, false}, len, wid, y, 1, climate == 0, EVER); }
        box(p.f, frame, .2f, 1.45f, wid - .015f, len / 2 - .26f, .03f, .015f, t); const float side = d.odds(.5f) ? 1.f : -1.f;
        for (int e : {0, 1}) box(p.f, frame, side * (len / 2 - .12f - .3f * float(e)), .75f, wid - .012f, .015f, .7f, .012f, t);
        for (int i = 0; i < 4; ++i) box(p.f, frame, side * (len / 2 - .27f), .28f + .3f * float(i), wid - .012f, .14f, .015f, .012f, t);
        return true;
    }
    bool stringBed(int n) {                                                   // cords in a light frame: air from below; net tied up above it
        const float len = 1.96f, wid = n == 2 ? 1.28f : .82f; At p; if (!find(Kind::StringBed, {len, wid, 0, 0, true, true, true, true, true}, p)) return false;
        const float hu = p.end ? wid / 2 : len / 2, hv = p.end ? len / 2 : wid / 2, t = any(); const float h = d.r(1.72f, 1.86f); const bool net = d.odds(.75f);
        for (int i = 0; i < 4; ++i) { const float hy = net ? h / 2 : .22f; post(p.f, frame, (i & 1 ? 1.f : -1.f) * (hu - .03f), hy, i & 2 ? 2 * hv - .03f : .03f, .02f, hy, t); }
        for (int e : {-1, 1}) { put(p.f, S::CylX, frame, 0, .36f, hv + float(e) * (hv - .03f), hu - .03f, .024f, .024f, t); put(p.f, S::CylZ, frame, float(e) * (hu - .03f), .36f, hv, .024f, .024f, hv - .03f, t); }
        box(p.f, M::Rope, 0, .36f, hv, hu - .05f, .008f, hv - .05f, .7f);
        if (net) { for (int e : {-1, 1}) put(p.f, S::CylX, frame, 0, h - .02f, hv + float(e) * (hv - .03f), hu - .03f, .012f, .012f, t); put(p.f, S::CylX, M::Cloth, 0, h - .09f, .06f, hu - .06f, .055f, .055f, .9f); }
        bedParts(p, len, wid, .36f, n, false, EVER); return true;
    }
    bool hammock() {                                                          // hangs in its own stand; by day rolled up to one side
        At p; if (!find(Kind::Hammock, {2.3f, .42f, 2.3f, .86f, false, false, false, true, true}, p)) return false;
        const float t = shade(0), k = any(); for (int e : {-1, 1}) { box(p.f, frame, float(e) * 1.1f, .025f, .21f, .03f, .025f, .2f, k); post(p.f, frame, float(e) * 1.1f, .60f, .2f, .028f, .56f, k); }
        box(p.f, frame, 0, .025f, .2f, 1.07f, .02f, .025f, k); put(p.f, S::CylX, M::Cloth, 0, 1.08f, .2f, 1.08f, .06f, .06f, t, DAY);
        for (int i = 0; i < 7; ++i) { const float u = -.93f + .31f * float(i), s = u / 1.09f; box(p.f, M::Cloth, u, .50f + .55f * s * s, .43f, .165f, .10f, i == 0 || i == 6 ? .2f : .36f, t, NIGHT); }
        spot(p.f, 0, .62f, .43f, Doing::Sleep); return true;
    }
    bool wallBed(int n) {                                                     // stands in a flat cupboard by day
        const float len = 2.04f, wid = n == 2 ? 1.36f : .9f, dc = .40f, h = d.r(1.6f, 1.84f); At p; if (!find(Kind::WallBed, {len, dc, len, dc + wid, true, false, false, false, true}, p)) return false;
        const float t = any(); for (int e : {-1, 1}) box(p.f, timber, float(e) * (len / 2 - .02f), h / 2, dc / 2, .02f, h / 2, dc / 2, t);
        box(p.f, timber, 0, h - .02f, dc / 2, len / 2 - .04f, .02f, dc / 2, t); box(p.f, timber, 0, h / 2, .01f, len / 2 - .04f, h / 2, .01f, t);
        const float up = h - .06f; box(p.f, timber, 0, .04f + up / 2 - .02f, dc - .02f, len / 2 - .045f, up / 2 - .02f, .02f, t * .9f, DAY);
        for (int e : {-1, 1}) box(p.f, M::Brass, float(e) * .25f, 1.1f, dc - .002f, .05f, .012f, .008f, .5f, DAY);
        box(p.f, M::Wool, 0, .06f + up / 2 - .04f, dc / 2, len / 2 - .1f, up / 2 - .08f, .09f, shade(0), DAY);
        box(p.f, timber, 0, .33f, dc + wid / 2 - .02f, len / 2 - .045f, .03f, wid / 2 - .0f, t * .9f, NIGHT); for (int e : {-1, 1}) box(p.f, timber, float(e) * (len / 2 - .12f), .15f, dc + wid - .08f, .03f, .15f, .03f, t, NIGHT);
        const int shelf = 2 + d.n(3); (void)shelf; bedParts({p.f, false}, len - .08f, wid - .02f, .36f, n, false, NIGHT, dc); return true;
    }
    bool benchBed() {                                                         // bench with drawers by day, bed by night
        const float len = d.r(1.92f, 2.02f), wid = .72f; At p; if (!find(Kind::BenchBed, {len, wid, 0, 0, false, false, false, true, true}, p)) return false;
        const float t = any(); box(p.f, timber, 0, .18f, wid / 2 - .01f, len / 2, .18f, wid / 2 - .01f, t); const int dr = 2 + d.n(2);
        for (int i = 0; i < dr; ++i) { const float u = ((float(i) + .5f) / float(dr) - .5f) * len; box(p.f, timber, u, .18f, wid - .01f, len / float(dr) / 2 - .02f, .13f, .008f, t * .8f); ball(p.f, M::Brass, u, .18f, wid + .005f, .016f); }
        box(p.f, M::Cloth, 0, .41f, wid / 2, len / 2 - .02f, .05f, wid / 2 - .02f, shade(0), DAY); const int cu = 2 + d.n(3);
        for (int i = 0; i < cu; ++i) { const float u = ((float(i) + .5f) / float(cu) - .5f) * len * .94f; box(p.f, M::Cloth, u, .63f, .11f, len / float(cu) * .42f, .17f, .07f, shade(1 + (i & 1)), DAY); }
        bedParts({p.f, false}, len, wid, .36f, 1, false, NIGHT); for (int i = 0; i < 2; ++i) spot(p.f, i ? .45f : -.45f, .46f, .42f, Doing::Rest);
        return true;
    }
    bool bedroll() {                                                          // last way out: rolled up by day
        At p; if (!find(Kind::Bedroll, {.8f, .30f, .8f, 1.9f, false, false, true, false, true}, p)) return false;
        put(p.f, S::CylX, soft, 0, .13f, .15f, .36f, .13f, .13f, shade(0), DAY); for (int e : {-1, 1}) put(p.f, S::CylX, M::Leather, float(e) * .2f, .134f, .15f, .015f, .134f, .134f, .3f, DAY);
        bedParts({p.f, true}, 1.9f, .76f, 0, 1, climate == 0, NIGHT); return true;
    }

    // ---- fire. The flue goes up to the ceiling above the given stove place.
    bool atStove(Kind kind, float w, float depth, Frame& f) {
        const Floor& q = floor(); if (q.stoveSide < 0 || q.su > 8 || q.flueTop < 1.9f || q.stoveSide == entry()) return false;
        const float along = q.stoveSide % 2 ? q.sv : q.su, len = q.stoveSide % 2 ? q.hz : q.hx; if (len < w / 2) return false;
        const float t = along < -len + w / 2 ? -len + w / 2 : along > len - w / 2 ? len - w / 2 : along;
        f = frameAt(q, q.stoveSide, t); return settle(kind, {w, depth}, f, false);
    }
    void flue(const Frame& f, float top) {                                    // stands exactly where the list measured the ceiling
        const Floor& q = floor(); const Frame g = frameAt(q, q.stoveSide, q.stoveSide % 2 ? q.sv : q.su); (void)f;
        post(g, M::Iron, 0, (top + q.flueTop) / 2, .30f, .055f, (q.flueTop - top) / 2, .2f); post(g, M::Iron, 0, top + .03f, .30f, .075f, .03f, .2f); ++home.stoves;
    }
    bool stove(bool tiled) {
        Frame f; const float w = tiled ? d.r(.8f, .95f) : .56f; if (!atStove(tiled ? Kind::TileStove : Kind::IronStove, w, .62f, f)) return false;
        const float t = shade(2);
        if (tiled) { const float h = d.r(1.2f, 1.6f); box(f, M::Ceramic, 0, .25f, .31f, w / 2, .25f, .30f, t); box(f, M::Ceramic, 0, (.5f + h) / 2, .28f, w / 2 - .07f, (h - .5f) / 2, .24f, t);
            const int rows = 3 + d.n(2); for (int i = 1; i < rows; ++i) box(f, M::Ceramic, 0, .5f + (h - .5f) * float(i) / float(rows), .28f, w / 2 - .06f, .012f, .25f, t * .7f);
            box(f, M::Ceramic, 0, h + .02f, .28f, w / 2 - .04f, .025f, .27f, t * .8f); box(f, M::Iron, 0, .27f, .612f, .11f, .10f, .006f, .15f); box(f, M::Ember, 0, .24f, .619f, .07f, .03f, .001f); flue(f, h + .045f); }
        else { const float h = d.r(.7f, .95f); box(f, M::Stone, 0, .012f, .31f, .28f, .012f, .30f, any()); post(f, M::Iron, 0, .07f, .30f, .14f, .046f, .2f); post(f, M::Iron, 0, (.116f + h) / 2, .30f, .18f, (h - .116f) / 2, t * .4f);
            box(f, M::Iron, 0, .36f, .485f, .09f, .09f, .008f, .15f); box(f, M::Ember, 0, .33f, .494f, .06f, .03f, .001f); post(f, M::Iron, 0, h + .01f, .30f, .195f, .01f, .2f); post(f, M::Enamel, .12f, h + .09f, .40f, .06f, .07f, shade(1)); flue(f, h + .02f); }
        return true;
    }
    void pots(const Frame& f, float y, float u0, float u1, float v, int n) {
        for (int i = 0; i < n; ++i) { const float u = u0 + (u1 - u0) * (float(i) + .5f) / float(n); const float r = d.r(.07f, .12f); const float hy = d.r(.05f, .09f); const bool lid = d.odds(.6f); const M m = d.odds(.5f) ? M::Enamel : M::Metal;
            post(f, m, u, y + hy, v, r, hy, shade(2)); if (lid) { post(f, m, u, y + 2 * hy + .008f, v, r * .96f, .008f, shade(2)); ball(f, M::Iron, u, y + 2 * hy + .028f, v, .014f); } }
    }
    bool cooker() {
        Frame f; const float t = shade(2);
        if (climate < 2) {
            const bool big = climate == 0; const float w = big ? d.r(.85f, 1.05f) : d.r(.56f, .7f);
            if (!atStove(big ? Kind::Range : Kind::SmallRange, w, .62f, f) && !atStove(big ? Kind::Range : Kind::SmallRange, .56f, .62f, f)) return false;
            const float hw = room().pieces.back().day.x1 - room().pieces.back().day.x0, hz = room().pieces.back().day.z1 - room().pieces.back().day.z0, hu = (f.turn == 1 || f.turn == 2 ? hz : hw) / 2;
            box(f, big ? M::Iron : M::Ceramic, 0, .42f, .31f, hu, .42f, .30f, big ? .2f : t); box(f, M::Iron, 0, .85f, .31f, hu, .012f, .305f, .15f);
            box(f, M::Iron, -hu * .5f, .52f, .612f, hu * .36f, .13f, .006f, .3f); box(f, M::Ember, -hu * .5f, .27f, .613f, hu * .3f, .03f, .002f); put(f, S::CylX, M::Brass, 0, .76f, .616f, hu * .9f, .009f, .009f);
            pots(f, .862f, .02f, hu, .44f, big ? 2 : 1); flue(f, .862f); spot(f, 0, 0, .95f, Doing::Cook); return true;
        }
        At p; const float w = d.r(.9f, 1.2f); if (!find(Kind::Hob, {w, .55f, 0, 0, false, false, false, true}, p) && !find(Kind::Hob, {.7f, .5f, 0, 0, false, false, false, true}, p)) return false;
        const Rect r = room().pieces.back().day; const float hu = (p.f.turn == 1 || p.f.turn == 2 ? r.z1 - r.z0 : r.x1 - r.x0) / 2;   // charcoal pans in a clay bench, by the window, no flue
        box(p.f, M::Clay, 0, .36f, .25f, hu, .36f, .245f, t); box(p.f, M::Ceramic, 0, .735f, .25f, hu, .015f, .25f, shade(1)); const int fires = hu > .42f ? 2 : 1;
        for (int i = 0; i < fires; ++i) { const float u = fires == 1 ? 0 : (i ? .5f : -.5f) * hu; post(p.f, M::Iron, u, .77f, .25f, .13f, .02f, .2f); post(p.f, M::Ember, u, .791f, .25f, .09f, .002f); }
        pots(p.f, .79f, -hu, hu, .25f, fires); spot(p.f, 0, 0, .85f, Doing::Cook); return true;
    }
    bool worktop(float w) {
        At p; if (!find(Kind::Worktop, {w, .56f, 0, 0, false, false, false, true}, p)) return false; const float t = any(), h = .86f;
        box(p.f, climate == 2 ? M::Metal : timber, 0, h + .015f, .28f, w / 2, .02f, .28f, t); for (int e : {-1, 1}) box(p.f, timber, float(e) * (w / 2 - .02f), h / 2, .27f, .02f, h / 2, .26f, t);
        if (climate == 2) box(p.f, M::Rope, 0, .3f, .27f, w / 2 - .04f, .012f, .24f, .6f);
        else { const int n = w > .9f ? 2 : 1; for (int i = 0; i < n; ++i) { const float u = n == 1 ? 0 : (i ? .25f : -.25f) * (w - .06f); box(p.f, timber, u, h / 2 + .02f, .535f, (w - .06f) / float(n) / 2 - .012f, h / 2 - .05f, .012f, t * .85f); ball(p.f, M::Brass, u + .1f, .6f, .555f, .014f); } }
        const float s = d.odds(.5f) ? 1.f : -1.f; post(p.f, M::Enamel, s * (w / 2 - .2f), h + .07f, .28f, .15f, .035f, shade(1)); const int jars = 2 + d.n(4);
        for (int i = 0; i < jars; ++i) { const float r = d.r(.03f, .055f); const float hy = d.r(.05f, .12f); const float u = -s * (w / 2 - .07f) + s * (w - .5f) * (float(i) + .3f) / float(jars); const M m1 = d.odds(.5f) ? M::Ceramic : M::Glass; post(p.f, m1, u, h + .035f + hy, .09f, r, hy, any()); }      // one roll a call: C++ leaves the order of arguments open
        box(p.f, M::Wood, -s * .12f * w, h + .047f, .38f, .13f, .012f, .09f, any()); return true;
    }
    bool jars() { At p; const int n = 2 + d.n(2); const float w = .4f * float(n); if (!find(Kind::WaterJars, {w, .42f}, p)) return false;
        for (int i = 0; i < n; ++i) { const float u = (float(i) - float(n - 1) / 2) * .4f; const float hy = d.r(.18f, .27f); const float t = shade(2); post(p.f, M::Clay, u, .04f, .21f, .11f, .04f, t); post(p.f, M::Clay, u, .08f + hy, .21f, .17f, hy, t); post(p.f, M::Clay, u, .10f + 2 * hy, .21f, .09f, .03f, t); post(p.f, M::Wood, u, .14f + 2 * hy, .21f, .10f, .012f, any()); }
        return true; }

    // ---- water
    bool wash() {
        At p; const float t = shade(1);
        if (climate == 2) { if (!find(Kind::Shower, {.86f, .86f, 0, 0, true, false, false, false, true}, p)) return false;      // tray, bucket on a stand, half screen
            box(p.f, M::Ceramic, 0, .03f, .43f, .42f, .03f, .42f, t); for (int e : {-1, 1}) post(p.f, frame, float(e) * .40f, .93f, .03f, .018f, .93f, .4f); put(p.f, S::CylX, frame, 0, 1.84f, .03f, .42f, .015f, .015f, .4f); post(p.f, M::Metal, 0, 1.66f, .14f, .11f, .12f, .6f); box(p.f, frame, 0, 1.53f, .12f, .38f, .012f, .1f, .4f); box(p.f, M::Metal, 0, 1.5f, .14f, .04f, .02f, .04f, .6f);
            const float e = d.odds(.5f) ? 1.f : -1.f; for (int i = 0; i < 5; ++i) box(p.f, M::Wood, e * .41f, .5f + .22f * float(i), .44f, .008f, .07f, .38f, any()); return true; }
        const bool tub = c.wealth > .45f && d.odds(climate == 0 ? .75f : .4f);
        if (tub && find(Kind::Tub, {1.15f, .72f, 0, 0, false, false, false, false, true}, p)) { const M m = climate == 0 ? M::Wood : M::Enamel; for (int e : {-1, 1}) { box(p.f, m, 0, .30f, .36f + float(e) * .33f, .56f, .30f, .02f, t); box(p.f, m, float(e) * .54f, .30f, .36f, .02f, .30f, .31f, t); }
            box(p.f, M::Glass, 0, .36f, .36f, .52f, .02f, .31f, .5f); box(p.f, m, 0, .04f, .36f, .52f, .04f, .31f, t); if (m == M::Wood) for (float y : {.12f, .5f}) for (int e : {0, 1}) box(p.f, M::Iron, 0, y, e ? .714f : .006f, .565f, .018f, .005f, .3f);
            box(p.f, M::Wood, .1f, .615f, .36f, .06f, .014f, .34f, any()); return true; }
        if (!find(Kind::Washstand, {.62f, .46f, 0, 0, false, false, false, false, true}, p)) return false;
        box(p.f, timber, 0, .76f, .23f, .30f, .015f, .22f, any()); for (int i = 0; i < 4; ++i) box(p.f, timber, i & 1 ? .27f : -.27f, .37f, i & 2 ? .42f : .04f, .018f, .37f, .018f, .4f); post(p.f, M::Ceramic, -.08f, .82f, .24f, .15f, .045f, t); post(p.f, M::Ceramic, .20f, .87f, .17f, .055f, .095f, t);
        for (int e : {-1, 1}) box(p.f, timber, float(e) * .27f, 1.13f, .03f, .012f, .355f, .012f, .4f); box(p.f, M::Glass, 0, 1.22f, .03f, .256f, .22f, .006f, .5f); put(p.f, S::CylX, timber, 0, .55f, .43f, .27f, .01f, .01f, .4f); box(p.f, M::Cloth, .05f, .40f, .43f, .13f, .15f, .014f, shade(0)); post(p.f, M::Enamel, 0, .13f, .22f, .13f, .13f, shade(2)); return true;
    }
    bool privy() { At p; if (!find(Kind::Privy, {.62f, .60f, 0, 0, true, false, false, false, true}, p)) return false; const float t = any(); box(p.f, timber, 0, .21f, .28f, .26f, .21f, .26f, t); post(p.f, timber, 0, .435f, .29f, .19f, .013f, t * .8f);
        const float h = d.r(1.5f, 1.8f); for (int e : {-1, 1}) { box(p.f, climate == 2 ? M::Straw : timber, float(e) * .30f, h / 2, .30f, .01f, h / 2, .29f, any()); } box(p.f, timber, 0, h - .02f, .02f, .30f, .02f, .02f, t); post(p.f, M::Metal, .19f, .47f, .10f, .05f, .05f, .6f); return true; }

    // ---- eating
    void stool(const Frame& f, float u, float v, bool back) {
        const float t = any(), h = .45f; const int k = climate == 0 && d.odds(.6f) ? 1 : 0; box(f, timber, u, h - .02f, v, .18f, .02f, .17f, t); for (int i = 0; i < 4; ++i) box(f, timber, u + (i & 1 ? .15f : -.15f), (h - .04f) / 2, v + (i & 2 ? .14f : -.14f), .016f, (h - .04f) / 2, .016f, t);
        if (back) { box(f, timber, u, .80f, v + .16f, .18f, .08f, .012f, t); for (int e : {-1, 1}) box(f, timber, u + float(e) * .16f, .62f, v + .16f, .014f, .18f, .012f, t); }
        if (k) box(f, M::Wool, u, h + .018f, v, .17f, .018f, .16f, shade(1)); spot(f, u, h, v, Doing::Eat);
    }
    void laid(const Frame& f, float w, float y, float v, float half, int n, Shown s = EVER) {
        const int k = 1 + d.n(n > 3 ? 3 : n); for (int i = 0; i < k; ++i) { const float u = ((float(i) + .5f) / float(k) - .5f) * (w - .24f); const float r = d.r(.035f, .085f); const float z = d.r(-.45f, .45f) * half; const M m = d.odds(.75f) ? M::Ceramic : M::Wood; post(f, m, u, y + r * .4f, v + z, r, r * .4f, shade(2), s); }
        if (d.odds(.4f)) { const float u = d.r(-.2f, .2f) * w; ball(f, climate == 2 ? M::Fruit : M::Bread, u, y + .05f, v, .05f, any(), s); }
    }
    bool table(int n) {
        At p; const bool back = c.wealth > .5f;
        if (climate == 2 && d.odds(.7f)) {                                    // low table, mats and cushions on the floor
            for (int k = n > 6 ? 6 : n; k >= 1; k = k > 2 ? k - 2 : k - 1) { const float w = k > 4 ? 1.9f : k > 2 ? 1.5f : 1.1f, q = k > 2 ? 1.55f : 1.05f; if (!find(Kind::LowTable, {w, q, 0, 0, false, true, true}, p)) continue;
                const float hu = (p.end ? q : w) / 2, dv = p.end ? w : q; box(p.f, M::Straw, 0, .006f, dv / 2, hu, .006f, dv / 2, shade(0)); const float tu = k > 2 || !p.end ? hu - .42f : .24f, tv = k > 2 || p.end ? dv / 2 - .42f : .24f;
                box(p.f, timber, 0, .32f, dv / 2, tu, .018f, tv, any()); for (int e : {-1, 1}) box(p.f, timber, float(e) * tu * .7f, .156f, dv / 2, .025f, .146f, tv * .8f, .4f); laid(p.f, 2 * tu, .338f, dv / 2, tv, k);
                for (int i = 0; i < k; ++i) { float u, v; if (k <= 2) { const float s = i ? 1.f : -1.f; u = p.end ? 0 : s * (hu - .22f); v = p.end ? dv / 2 + s * (dv / 2 - .22f) : dv / 2; } else { const int row = (k + 1) / 2, j = i % row; const int in = i < row ? row : k - row; u = ((float(j) + .5f) / float(in) - .5f) * 2 * (hu - .1f); v = i < row ? .22f : dv - .22f; }
                    const float r = d.r(.17f, .2f); post(p.f, M::Cloth, u, .055f, v, r, .043f, shade(i % 3)); spot(p.f, u, .10f, v, Doing::Eat); }
                return true; } }
        if (n >= 4) for (float w : {1.7f, 1.3f}) { if (!find(Kind::Table, {w, 1.5f, 0, 0, false, false, true, false, false, .6f, .5f}, p)) continue;   // bench at the wall, table, stools in front
            const float t = any(); box(p.f, timber, 0, .43f, .19f, w / 2, .02f, .18f, t); for (int e : {-1, 1}) box(p.f, timber, float(e) * (w / 2 - .12f), .205f, .19f, .025f, .205f, .15f, t); box(p.f, timber, 0, .72f, .73f, w / 2, .02f, .33f, t); for (int e : {-1, 1}) box(p.f, timber, float(e) * (w / 2 - .2f), .35f, .73f, .03f, .35f, .24f, t);
            const int a = int(w / .55f); for (int i = 0; i < a; ++i) { const float u = ((float(i) + .5f) / float(a) - .5f) * w; spot(p.f, u, .45f, .20f, Doing::Eat); if (climate == 0) box(p.f, M::Wool, u, .465f, .19f, .19f, .015f, .16f, shade(i % 3)); } laid(p.f, w, .74f, .73f, .3f, 4);
            const int left = n - a < a ? n - a : a; for (int i = 0; i < left; ++i) stool(p.f, ((float(i) + .5f) / float(left) - .5f) * w, 1.29f, back); return true; }
        const bool folds = climate == 1 && d.odds(.75f);
        for (int k = n > 3 ? 3 : n; k >= 1; --k) { const float w = k == 1 ? .62f : .55f * float(k) + .08f;
            if (folds && find(Kind::FoldTable, {w, 1.12f, w, .26f, false}, p)) {   // flat cupboard with a leaf; by night leaf down, stools pushed away on top
                const float t = any(); box(p.f, timber, 0, .37f, .12f, w / 2, .37f, .11f, t); box(p.f, timber, 0, .755f, .12f, w / 2, .015f, .12f, t); box(p.f, timber, 0, .755f, .49f, w / 2, .015f, .25f, t, DAY); box(p.f, timber, w * .3f, .37f, .68f, .02f, .37f, .02f, t, DAY); box(p.f, timber, 0, .50f, .245f, w / 2, .24f, .012f, t, NIGHT); laid(p.f, w, .77f, .45f, .2f, k, DAY);
                for (int i = 0; i < k; ++i) { const float u = ((float(i) + .5f) / float(k) - .5f) * w; const size_t from = room().bodies.size(); stool(p.f, u, .94f, false); for (size_t q = from; q < room().bodies.size(); ++q) room().bodies[q].shown = DAY; post(p.f, timber, u, .80f, .12f, .10f, .03f, any(), NIGHT); }
                return true; }
            if (find(Kind::Table, {w, 1.12f}, p)) { const float t = any(); box(p.f, timber, 0, .72f, .33f, w / 2, .02f, .33f, t); for (int i = 0; i < 4; ++i) box(p.f, timber, (i & 1 ? 1.f : -1.f) * (w / 2 - .04f), .35f, i & 2 ? .60f : .06f, .025f, .35f, .025f, t); laid(p.f, w, .74f, .33f, .28f, k); for (int i = 0; i < k; ++i) stool(p.f, ((float(i) + .5f) / float(k) - .5f) * w, .91f, back); return true; } }
        return false;
    }

    // ---- storing
    void goods(const Frame& f, float u0, float u1, float y, float v, float hv, float free, int most) {
        float u = u0; for (int i = 0; i < most; ++i) { const int k = d.n(6); const float hu = k == 0 ? d.r(.015f, .03f) : d.r(.05f, .13f); float hy = d.r(.05f, .13f); if (2 * hy > free) hy = free / 2; const float gap = d.r(.005f, .08f); if (u + 2 * hu > u1) break;
            const float t = shade(i % 3), w = hv < hu ? hv : hu; if (k == 0) for (int j = 0; j < 3 && u + 2 * hu <= u1; ++j) { box(f, M::Paper, u + hu, y + hy, v, hu * .95f, hy, hv * .8f, any()); u += 2 * hu; }
            else if (k == 1) { box(f, climate == 0 ? M::Wool : M::Cloth, u + hu, y + hy * .7f, v, hu, hy * .7f, hv * .9f, t); u += 2 * hu; } else if (k == 2) { box(f, M::Straw, u + hu, y + hy, v, hu, hy, hv * .9f, any()); u += 2 * hu; }
            else if (k == 3) { ball(f, M::Ceramic, u + w, y + (w < hy ? w : hy), v, w < hy ? w : hy, t); u += 2 * w; } else { post(f, k == 4 ? M::Ceramic : M::Glass, u + w, y + hy, v, w * .8f, hy, t); u += 2 * w; }
            u += gap; }
    }
    bool shelf(Kind kind, float w, float h) { At p; const float q = kind == Kind::Books ? .28f : .34f; if (!find(kind, {w, q, 0, 0, h > 1.3f}, p)) return false; const float t = any(); const bool metal = climate == 2;
        for (int e : {-1, 1}) { if (metal) for (float v : {.02f, q - .02f}) box(p.f, frame, float(e) * (w / 2 - .015f), h / 2, v, .015f, h / 2, .015f, t); else box(p.f, timber, float(e) * (w / 2 - .015f), h / 2, q / 2, .015f, h / 2, q / 2, t); }
        const int n = h > 1.3f ? 4 + d.n(2) : 3; const float step = (h - .1f) / float(n); for (int i = 0; i <= n; ++i) box(p.f, metal ? frame : timber, 0, .088f + step * float(i), q / 2, w / 2 - .03f, .012f, q / 2, t);
        for (int i = 0; i < n; ++i) { const float y = .1f + step * float(i); if (kind == Kind::Books) { float u = -w / 2 + .05f; const int groups = 1 + d.n(3); for (int g = 0; g < groups; ++g) { const float hu = d.r(.06f, .16f); const float hy = d.r(.08f, .12f); const float gap = d.r(0.f, .12f); if (u + 2 * hu > w / 2 - .04f) break; const float fit = 2 * hy > step - .03f ? (step - .03f) / 2 : hy; const M m1 = d.odds(.6f) ? M::Paper : M::Leather; box(p.f, m1, u + hu, y + fit, .15f, hu, fit, .09f, any()); u += 2 * hu + gap; } } else goods(p.f, -w / 2 + .04f, w / 2 - .04f, y, q / 2, q / 2 - .03f, step - .03f, 4); }
        return true; }
    bool wardrobe(float w) { At p; if (!find(Kind::Wardrobe, {w, .56f, 0, 0, true}, p)) return false; const float h = d.r(1.65f, 1.86f), t = any(); box(p.f, timber, 0, h / 2, .27f, w / 2, h / 2, .265f, t); const int n = w > .7f ? 2 : 1; const float ft = shade(0) * .5f + t * .5f;
        for (int i = 0; i < n; ++i) { const float u = n == 1 ? 0 : (i ? .25f : -.25f) * w; box(p.f, timber, u, h / 2 + .02f, .543f, w / float(n) / 2 - .015f, h / 2 - .06f, .008f, ft); box(p.f, M::Brass, u + (i ? -.12f : .12f) * w, h * .5f, .555f, .008f, .05f, .005f); } box(p.f, timber, 0, h + .012f, .28f, w / 2 + .0f, .012f, .28f, t * .8f); return true; }
    bool chest(float w) { At p; if (!find(Kind::Chest, {w, .46f}, p)) return false; const float h = d.r(.40f, .52f), t = any(); box(p.f, timber, 0, h / 2, .23f, w / 2 - .01f, h / 2, .22f, t); box(p.f, timber, 0, h + .02f, .23f, w / 2, .02f, .23f, t * .85f); for (int e : {-1, 1}) box(p.f, M::Iron, float(e) * w * .3f, h / 2 + .02f, .453f, .02f, h / 2, .004f, .3f); box(p.f, M::Iron, 0, h - .06f, .455f, .035f, .045f, .005f, .3f);
        if (d.odds(.6f)) { box(p.f, soft, 0, h + .065f, .23f, w / 2 - .06f, .025f, .19f, shade(0)); spot(p.f, 0, h + .09f, .24f, Doing::Rest); } else goods(p.f, -w / 2 + .05f, w / 2 - .05f, h + .04f, .23f, .16f, .25f, 3); return true; }
    bool lockers() { At p; const int n = 2 + d.n(3); const float w = .34f * float(n); if (!find(Kind::Lockers, {w, .46f, 0, 0, true}, p)) return false; const float h = d.r(1.5f, 1.82f); box(p.f, M::Metal, 0, h / 2, .22f, w / 2, h / 2, .22f, .4f);      // taken from ships
        for (int i = 0; i < n; ++i) { const float u = (float(i) - float(n - 1) / 2) * .34f; box(p.f, M::Metal, u, h / 2 + .02f, .444f, .155f, h / 2 - .05f, .006f, shade(i % 3)); for (int j = 0; j < 3; ++j) box(p.f, M::Iron, u, h - .18f - .04f * float(j), .452f, .08f, .006f, .003f, .2f); box(p.f, M::Iron, u + .11f, h * .5f, .455f, .01f, .04f, .006f, .3f); } return true; }
    bool seedDrawers() { At p; const int a = 3 + d.n(3), b = 4 + d.n(3); const float w = .2f * float(a) + .06f, h = .19f * float(b) + .08f; if (!find(Kind::SeedDrawers, {w, .38f}, p)) return false; const float t = any(); box(p.f, timber, 0, h / 2, .18f, w / 2, h / 2, .18f, t);
        for (int i = 0; i < a; ++i) for (int j = 0; j < b; ++j) { const float out = d.odds(.08f + .1f * untidy) ? .01f : 0.f; box(p.f, M::Wood, (float(i) - float(a - 1) / 2) * .2f, .13f + .19f * float(j), .366f + out / 2, .088f, .08f, .006f + out / 2, any()); } goods(p.f, -w / 2 + .04f, w / 2 - .04f, h, .18f, .13f, .2f, 4); return true; }
    bool coats() { At p; const float w = d.r(.7f, 1.1f); if (!find(Kind::CoatStand, {w, .42f, 0, 0, true}, p)) return false; const float t = any(); for (int e : {-1, 1}) { box(p.f, timber, float(e) * (w / 2 - .02f), .88f, .21f, .02f, .86f, .02f, t); box(p.f, timber, float(e) * (w / 2 - .02f), .02f, .21f, .02f, .02f, .2f, t); } put(p.f, S::CylX, timber, 0, 1.72f, .21f, w / 2, .018f, .018f, t);
        const int n = 2 + d.n(c.people() > 4 ? 5 : 3); const float q = (w - .1f) / float(n); for (int i = 0; i < n; ++i) { const float l = d.r(.35f, .6f); box(p.f, climate == 0 ? M::Wool : M::Cloth, -w / 2 + .05f + q * (float(i) + .5f), 1.7f - l, .21f, q * .44f, l, climate == 0 ? .16f : .11f, shade(i % 3)); } return true; }
    bool boots() { At p; const int n = 2 + d.n(3); const float w = .24f * float(n) + .06f; if (!find(Kind::BootRack, {w, .36f}, p)) return false; const float t = any(); for (float y : {.07f, .40f}) box(p.f, timber, 0, y, .18f, w / 2 - .02f, .012f, .17f, t); for (int e : {-1, 1}) box(p.f, timber, float(e) * (w / 2 - .01f), .22f, .18f, .01f, .22f, .17f, t);
        for (int i = 0; i < n; ++i) for (int e : {-1, 1}) { const float u = (float(i) - float(n - 1) / 2) * .24f + float(e) * .05f; const float hy = d.r(.09f, .14f); box(p.f, M::Leather, u, .115f, .20f, .04f, .033f, .13f, .3f); box(p.f, M::Leather, u, .082f + hy, .12f, .036f, hy, .05f, .3f); } if (d.odds(.6f)) box(p.f, M::Wool, 0, .45f, .18f, w / 2 - .05f, .038f, .14f, shade(1)); return true; }
    bool drying() { At p; const float w = d.r(.8f, 1.2f), h = d.r(1.2f, 1.6f); if (!find(Kind::DryingRack, {w, .45f, 0, 0, true}, p)) return false; for (int e : {-1, 1}) { box(p.f, timber, float(e) * (w / 2 - .015f), h / 2, .22f, .015f, h / 2, .015f, .5f); box(p.f, timber, float(e) * (w / 2 - .015f), .015f, .22f, .015f, .015f, .21f, .5f); }
        for (int j = 0; j < 3; ++j) { const float v = .09f + .13f * float(j), y = h - .05f - .12f * float(j); put(p.f, S::CylX, timber, 0, y, .22f, w / 2, .01f, .01f, .5f); (void)v; } const int n = 2 + d.n(3); for (int i = 0; i < n; ++i) { const float l = d.r(.2f, .42f); const int j = i % 3; const float y = h - .05f - .12f * float(j); const float u = ((float(i) + .5f) / float(n) - .5f) * (w - .15f); box(p.f, climate == 0 ? M::Wool : M::Cloth, u, y - l, .22f, (w - .2f) / float(n) / 2, l, .012f, shade(i % 3)); } return true; }
    bool fuel() { At p; const float w = d.r(.5f, .8f), h = d.r(.4f, .6f); if (!find(Kind::Fuel, {w, .42f}, p)) return false; const float t = any(); box(p.f, timber, 0, h / 2, .41f, w / 2, h / 2, .01f, t); for (int e : {-1, 1}) box(p.f, timber, float(e) * (w / 2 - .01f), h / 2, .20f, .01f, h / 2, .20f, t);
        const M m = c.dry > .6f ? M::Peat : M::Log; box(p.f, m, 0, h * .42f, .20f, w / 2 - .02f, h * .42f, .19f, .2f); const int n = 4 + d.n(4); for (int i = 0; i < n; ++i) { const float u = ((float(i) + .5f) / float(n) - .5f) * (w - .14f); const float v = d.r(.09f, .3f); if (m == M::Log) put(p.f, S::CylZ, M::Log, u, h * .84f + .035f, .2f, .035f, .035f, .16f, any()); else { const float t1 = any(); put(p.f, S::Box, M::Peat, u, h * .84f + .025f, v, .04f, .025f, .06f, t1, EVER, d.r(-.3f, .3f)); } }
        return true; }

    // ---- working at home
    void benchTop(const Frame& f, M m, float w, float depth, float h) { const float t = any(); box(f, m, 0, h - .03f, depth / 2, w / 2, .03f, depth / 2, t); for (int i = 0; i < 4; ++i) box(f, m == M::Wood ? M::Wood : frame, (i & 1 ? 1.f : -1.f) * (w / 2 - .05f), (h - .06f) / 2, i & 2 ? depth - .05f : .05f, .03f, (h - .06f) / 2, .03f, t); box(f, m, 0, .2f, depth / 2, w / 2 - .08f, .012f, depth / 2 - .06f, t); spot(f, 0, 0, depth + .3f, Doing::Work); }
    bool work(float w) {
        At p; const float q = .58f; const float s = d.odds(.5f) ? 1.f : -1.f; const Kind k = c.job == Job::Casting ? Kind::RopeBench : c.job == Job::Shipbreaking ? Kind::SalvageBench : c.job == Job::Herding ? Kind::FleeceBench : Kind::PottingBench; if (!find(k, {w, q, 0, 0, false, false, false, true}, p)) return false; const float h = .84f;
        if (k == Kind::RopeBench) { benchTop(p.f, M::Wood, w, q, h); post(p.f, M::Rope, s * w * .27f, h + .05f, .27f, .17f, .05f, .3f); post(p.f, M::Rope, s * w * .27f, h + .13f, .27f, .13f, .03f, .4f); put(p.f, S::CylX, M::Brass, -s * w * .2f, h + .05f, .3f, w * .16f, .05f, .05f); for (int e : {-1, 1}) put(p.f, S::CylX, M::Iron, -s * w * .2f + float(e) * w * .2f, h + .05f, .3f, w * .05f, .02f, .02f);
            const int n = 2 + d.n(3); for (int i = 0; i < n; ++i) { const float u = ((float(i) + .5f) / float(n) - .5f) * (w - .3f); const float hy = d.r(.07f, .14f); box(p.f, M::Stone, u, .212f + hy, .28f, (w - .3f) / float(n) * .4f, hy, .14f, any()); } }
        else if (k == Kind::SalvageBench) { benchTop(p.f, M::Metal, w, q, h); const int n = 2 + d.n(2); for (int i = 0; i < n; ++i) box(p.f, M::Metal, s * w * .24f, h + .012f + .024f * float(i), .27f, w * .2f - .01f * float(i), .011f, .2f - .01f * float(i), shade(i % 3)); post(p.f, M::Brass, -s * w * .22f, h + .06f, .25f, .05f, .06f); put(p.f, S::CylZ, M::Iron, -s * w * .22f, h + .19f, .25f, .11f, .11f, .012f, .7f); post(p.f, M::Brass, -s * w * .22f, h + .125f, .25f, .015f, .02f);
            for (int i = 0; i < 2; ++i) put(p.f, S::CylX, M::Iron, 0, .26f + .1f * float(i), .22f + .08f * float(i), w * .36f, .045f, .045f, any()); }
        else { benchTop(p.f, M::Wood, w, q, h); box(p.f, M::Board, s * w * .22f, h + .05f, .28f, w * .22f, .05f, .2f, any()); box(p.f, M::Peat, s * w * .22f, h + .085f, .28f, w * .22f - .015f, .025f, .185f, .3f); const int n = 2 + d.n(4); for (int i = 0; i < n; ++i) { const float r = d.r(.045f, .075f); const int up = 1 + d.n(3); const float u = -s * w * .08f - s * w * .38f * (float(i) + .4f) / float(n); for (int j = 0; j < up; ++j) post(p.f, M::Clay, u, h + r * .9f + .05f * float(j), i & 1 ? .16f : .40f, r, r * .9f, any()); }
            for (int i = 0; i < 3; ++i) post(p.f, M::Clay, (float(i) - 1) * w * .27f, .212f + .1f, .28f, .11f, .1f, any()); }
        return true;
    }
    bool toolRack() { At p; const float w = d.r(.6f, 1.f); if (!find(Kind::ToolRack, {w, .3f, 0, 0, true}, p)) return false; for (int e : {-1, 1}) box(p.f, timber, float(e) * (w / 2 - .02f), .7f, .1f, .02f, .7f, .02f, .4f); for (float y : {.35f, 1.25f}) box(p.f, timber, 0, y, .1f, w / 2, .025f, .02f, .4f); const int n = 3 + d.n(4); for (int i = 0; i < n; ++i) { const float u = ((float(i) + .5f) / float(n) - .5f) * (w - .1f); const float hy = d.r(.6f, .85f); const bool wide = d.odds(.6f); post(p.f, M::Wood, u, hy + .1f, .145f, .015f, hy, any()); box(p.f, M::Iron, u, .11f, .15f, wide ? .05f : .02f, .11f, .012f, any()); } return true; }
    bool desk(bool child) { At p; const float w = child ? .7f : d.r(.8f, 1.1f), h = child ? .58f : .74f; if (!find(Kind::Desk, {w, .98f, 0, 0, false, false, false, true}, p)) return false; const float t = any(); box(p.f, timber, 0, h - .015f, .26f, w / 2, .015f, .26f, t); for (int e : {-1, 1}) box(p.f, timber, float(e) * (w / 2 - .02f), (h - .03f) / 2, .26f, .02f, (h - .03f) / 2, .24f, t); const int n = 1 + d.n(3); for (int i = 0; i < n; ++i) { const float hy = d.r(.01f, .04f); const float v = d.r(.18f, .32f); box(p.f, M::Paper, ((float(i) + .5f) / float(n) - .5f) * (w - .3f), h + hy, v, .09f, hy, .12f, any()); }
        const size_t from = home.spots.size(); stool(p.f, 0, .76f, !child); home.spots[from].doing = child ? Doing::Play : Doing::Work; tableLamp(p.f, w / 2 - .1f, h, .1f); return true; }
    bool loom() { At p; if (!find(Kind::Loom, {1.15f, .62f, 0, 0, true}, p)) return false; const float t = any(); for (int i = 0; i < 4; ++i) box(p.f, timber, i & 1 ? .54f : -.54f, i & 2 ? .45f : .8f, i & 2 ? .58f : .04f, .03f, i & 2 ? .45f : .8f, .03f, t); for (int e : {0, 1}) put(p.f, S::CylX, timber, 0, e ? .85f : 1.5f, e ? .58f : .04f, .52f, .04f, .04f, t); for (int e : {-1, 1}) box(p.f, timber, float(e) * .54f, .8f, .31f, .025f, .03f, .24f, t); const float a = shade(0), b = shade(1); for (int i = 0; i < 6; ++i) box(p.f, soft, 0, .72f + .15f * float(i), .055f, .42f, .07f, .006f, i & 1 ? a : b); spot(p.f, 0, 0, .9f, Doing::Work); return true; }

    // ---- sitting, children, old people
    bool armchair() { At p; if (!find(Kind::Armchair, {.74f, .78f, 0, 0, false}, p)) return false; const float t = shade(0); const M m = c.wealth > .6f ? M::Leather : soft; box(p.f, m, 0, .22f, .42f, .27f, .22f, .34f, t); box(p.f, m, 0, .52f, .10f, .27f, .52f, .10f, t); for (int e : {-1, 1}) box(p.f, m, float(e) * .32f, .30f, .40f, .05f, .30f, .36f, t); box(p.f, m, 0, .48f, .46f, .26f, .045f, .28f, t * .9f); if (climate == 0) box(p.f, M::Wool, .32f, .615f, .45f, .06f, .015f, .2f, shade(1)); spot(p.f, 0, .52f, .42f, Doing::Rest); return true; }
    bool fleece() { At p; const float w = d.r(.9f, 1.5f); if (!find(Kind::FleeceBench, {w, .46f}, p)) return false; const float t = any(); box(p.f, timber, 0, .39f, .23f, w / 2, .025f, .22f, t); for (int e : {-1, 1}) box(p.f, timber, float(e) * (w / 2 - .1f), .18f, .23f, .03f, .18f, .18f, t); const int n = w > 1.2f ? 2 : 1; for (int i = 0; i < n; ++i) { const float u = n == 1 ? 0 : (i ? .25f : -.25f) * w; box(p.f, M::Wool, u, .45f, .23f, w / float(n) * .4f, .035f, .20f, shade(i)); spot(p.f, u, .48f, .24f, Doing::Rest); } return true; }
    bool longChair() { At p; if (!find(Kind::LongChair, {.64f, 1.35f, 0, 0, false, false, true, true}, p)) return false; const float t = any(); for (int e : {-1, 1}) { put(p.f, S::CylZ, frame, float(e) * .29f, .33f, .72f, .02f, .02f, .58f, t); for (float v : {.2f, 1.2f}) post(p.f, frame, float(e) * .29f, .165f, v, .018f, .165f, t); } const float q = shade(0); for (int i = 0; i < 4; ++i) box(p.f, M::Cloth, 0, i ? .35f : .56f, i ? .42f + .26f * float(i - 1) + .13f : .20f, .27f, i ? .012f : .23f, i ? .125f : .04f, q); for (int e : {-1, 1}) post(p.f, frame, float(e) * .27f, .56f, .20f, .015f, .24f, t); spot(p.f, 0, .37f, .7f, Doing::Rest); return true; }
    bool toys() { At p; if (!find(Kind::ToyBox, {.62f, .42f}, p)) return false; const float t = any(); box(p.f, M::Board, 0, .15f, .20f, .30f, .15f, .19f, t); const int n = 3 + d.n(4); for (int i = 0; i < n; ++i) { const float u = ((float(i) + .5f) / float(n) - .5f) * .5f; const float r = d.r(.03f, .06f); const float v = d.r(.1f, .3f); if (d.odds(.5f)) ball(p.f, M::Cloth, u, .3f + r * .8f, v, r, any()); else box(p.f, M::Wood, u, .3f + r * .7f, v, r * .7f, r * .7f, r * .7f, any()); } return true; }
    bool playMat() { At p; const float w = d.r(.9f, 1.3f); if (!find(Kind::PlayMat, {w, .9f, 0, 0, false, false, true}, p)) return false; const float t = shade(0); box(p.f, soft, 0, .01f, .45f, w / 2, .01f, .44f, t); const int n = 4 + d.n(6); for (int i = 0; i < n; ++i) { const float u = d.r(-.42f, .42f) * w; const float v = d.r(.1f, .8f); const float r = d.r(.02f, .045f); const float t1 = any(); put(p.f, S::Box, M::Wood, u, .02f + r, v, r, r, r, t1, EVER, d.r(-.6f, .6f)); } spot(p.f, 0, .02f, .45f, Doing::Play); return true; }
    bool screen() { At p; const int n = 3 + d.n(2); const float w = .42f * float(n), h = d.r(1.4f, 1.75f); if (!find(Kind::Screen, {w, .22f, 0, 0, true}, p)) return false; const float t = any(); for (int i = 0; i < n; ++i) { const float u = (float(i) - float(n - 1) / 2) * .42f; const float s = i & 1 ? 1.f : -1.f; put(p.f, S::Box, M::Straw, u, h / 2 + .03f, .11f, .19f, h / 2 - .05f, .008f, t, EVER, s * .22f); for (int e : {-1, 1}) box(p.f, frame, u + float(e) * .195f, h / 2, .11f - s * float(e) * .035f, .012f, h / 2, .012f, .4f); } return true; }
    bool baskets() { At p; const int n = 1 + d.n(3); const float w = .42f * float(n); if (!find(Kind::Baskets, {w, .42f}, p)) return false; for (int i = 0; i < n; ++i) { const float hy = d.r(.14f, .28f); const float u = (float(i) - float(n - 1) / 2) * .42f; post(p.f, M::Straw, u, hy, .21f, .185f, hy, any()); ball(p.f, soft, u, 2 * hy - .04f, .21f, .15f, shade(i % 3)); } return true; }

    // ---- light: a ceiling lamp in the middle of the rectangle, small lamps where people sit
    static float bulb(float lm) { return std::sqrt(lm / (39.48f * 2500.f)); }      // 2,500 cd/m2 is what the engine gives every lamp body (Place::shining); with 6,500 here every lamp gave only 38 % of its lumens
    void lamp(V3 at, float lm, float r, bool shaded) { room().lamps.push_back({at, lm, r, {1, climate == 2 ? .72f : .62f, climate == 2 ? .44f : .30f}, shaded, false}); }
    void tableLamp(const Frame& f, float u, float y, float v) { const float lm = d.r(220.f, 420.f), r = bulb(lm); post(f, M::Brass, u, y + .012f, v, .06f, .012f); post(f, M::Brass, u, y + .13f, v, .009f, .11f); ball(f, M::LampGlass, u, y + .24f + r, v, r); post(f, soft, u, y + .24f + 2 * r + .015f, v, .09f, .015f, shade(0)); lamp(open_rooms::Builder::map(f, u, y + .24f + r, v), lm, r, false); }
    bool floorLamp() { At p; if (!find(Kind::FloorLamp, {.34f, .34f, 0, 0, true}, p)) return false; const float lm = d.r(450.f, 900.f), r = bulb(lm), h = d.r(1.3f, 1.55f); post(p.f, M::Iron, 0, .015f, .17f, .14f, .015f, .3f); post(p.f, M::Iron, 0, h / 2, .17f, .012f, h / 2, .3f); ball(p.f, M::LampGlass, 0, h + r, .17f, r); post(p.f, soft, 0, h + 2 * r + .015f, .17f, .15f, .015f, shade(1)); lamp(open_rooms::Builder::map(p.f, 0, h + r, .17f), lm, r, false); return true; }
    float mean(const Room& q, bool ceilingOnly) const {                       // lux at .8 m, direct without shadows plus an even rest (reflectance .4)
        const Floor& f = floor(); float sum = 0, flux = 0; int n = 0; for (size_t i = ceilingOnly ? q.lamps.size() - 1 : 0; i < q.lamps.size(); ++i) flux += q.lamps[i].lumens;
        for (int a = 0; a < 5; ++a) for (int b = 0; b < 5; ++b) { const float x = f.hx * (-.8f + .4f * float(a)), z = f.hz * (-.8f + .4f * float(b)); ++n; for (size_t i = ceilingOnly ? q.lamps.size() - 1 : 0; i < q.lamps.size(); ++i) { const Lamp& l = q.lamps[i]; const float dx = x - l.at.x, dz = z - l.at.z, dy = l.at.y - .8f; if (dy < .1f) continue; const float e = dx * dx + dy * dy + dz * dz; sum += l.lumens / 12.5664f * dy / (e * std::sqrt(e)); } }
        const float w = 2 * f.hx + .8f, l = 2 * f.hz + .8f, all = 2 * (w * l + (w + l) * f.high); return sum / float(n) + flux * .4f / (all * .6f);
    }
    void ceiling(float lux) {
        const Floor& f = floor(); room().lux = lux; const float drop = f.high > 2.6f ? f.high - 2.2f : .35f, y = f.high - drop; const Frame g{0, 0, 0}; lamp({0, y, 0}, 1, .05f, false); Lamp& l = room().lamps.back();
        float lm = lux / mean(room(), true); if (lm > 3000) lm = 3000;      /* a globe of 35 cm; brighter would be a balloon */ l.lumens = lm; const float r = bulb(lm); l.radius = r; l.at.y = y; ball(g, M::LampGlass, 0, y, 0, r); post(g, M::Brass, 0, y + r + .015f, 0, .03f, .02f); post(g, M::Iron, 0, (y + r + .03f + f.high) / 2, 0, .007f, (f.high - y - r - .03f) / 2, .2f); post(g, M::Iron, 0, f.high - .012f, 0, .05f, .012f, .2f);
        const int style = climate == 0 ? 0 : climate == 1 ? 1 : 2; if (style == 0) post(g, M::Enamel, 0, y + r + .012f, 0, r * .42f, .014f, shade(2)); else if (style == 1) post(g, M::Straw, 0, y + r + .012f, 0, r * .45f, .016f, any());
        else if (f.high > 2.55f) { const float least = f.hx < f.hz ? f.hx : f.hz, blade = least < .68f ? least - .06f : .62f; box(g, M::Wood, 0, f.high - .14f, 0, blade, .008f, .065f, any()); box(g, M::Wood, 0, f.high - .158f, 0, .065f, .008f, blade, any()); post(g, M::Metal, 0, f.high - .15f, 0, .07f, .04f, .5f); }   // fan above the lamp
    }

    // ---- which room for what
    float likes(int i, int what) const {                                      // 0 cook 1 sleep 2 wash 3 eat 4 store 5 work 6 sit
        const Floor& f = floors[size_t(i)]; const std::string& u = f.use; const float area = 4 * f.hx * f.hz; const bool up = f.y > 1.6f; const auto is = [&](const char* n) { return u == n; };
        static const float T[9][7] = {{9, 1, 4, 6, 3, 2, 2}, {1, 2, 6, 3, 7, 6, 3}, {2, 4, 1, 8, 4, 5, 9}, {0, 9, 3, 1, 5, 1, 2}, {0, 8, 3, 2, 5, 4, 5}, {6, 4, 3, 7, 4, 6, 6}, {8, 3, 2, 8, 3, 3, 7}, {5, 3, 8, 2, 7, 7, 1}, {0, 9, 2, 1, 4, 2, 4}};
        const int row = is("kitchen") ? 0 : is("hall") ? 1 : is("living") || is("corner_room") ? 2 : is("sleeping") ? 3 : is("under_the_crown") || is("under_the_keel") || is("upper_hull") ? 4 : is("below_deck") ? 5 : is("front_room") ? 6 : is("back_room") ? 7 : is("upper_room") || is("bow_room") ? 8 : -1;
        if (row >= 0) return T[row][what] + (area > 12 ? .5f : 0);
        static const float D[7] = {8, 2, 4, 8, 4, 5, 5}, U[7] = {1, 8, 5, 1, 5, 2, 4}; return (up ? U : D)[what];      // nameless rooms: living below, sleeping above
    }
    template <class F> bool give(int what, F make) {
        std::vector<std::pair<float, int>> order; for (size_t i = 0; i < floors.size(); ++i) { const float n = d.r(0.f, 2.6f); if (!home.rooms[i].skipped && !home.rooms[i].trade) order.push_back({likes(int(i), what) + n, int(i)}); }
        for (size_t i = 1; i < order.size(); ++i) for (size_t j = i; j > 0 && order[j].first > order[j - 1].first; --j) std::swap(order[j], order[j - 1]);
        for (const auto& o : order) { now = o.second; if (make()) return true; }
        return false;
    }
    void need(const char* what, bool ok) { if (!ok) home.unmet.push_back(what); }
    size_t sleepers() const { size_t n = 0; for (const Spot& s : home.spots) n += s.doing == Doing::Sleep; return n; }

    void furnish() {
        // the same open space may be listed twice: furnish it once
        for (size_t i = 0; i < floors.size(); ++i) for (size_t j = 0; j < i; ++j) { const Floor &a = floors[i], &b = floors[j]; const float dx = a.x - b.x, dz = a.z - b.z; if (home.rooms[j].skipped || mag(a.y - b.y) > .3f) continue; const float ra = a.hx < a.hz ? a.hx : a.hz, rb = b.hx < b.hz ? b.hx : b.hz; const float la = a.hx + a.hz - ra, lb = b.hx + b.hz - rb;
            if (mag(a.yaw - b.yaw) < .01f && mag(a.yaw) < .01f ? mag(dx) < a.hx + b.hx - .02f && mag(dz) < a.hz + b.hz - .02f : dx * dx + dz * dz < (ra + rb) * (ra + rb) * .8f && la + lb > 0) home.rooms[i].skipped = true; }
        for (size_t i = 0; i < floors.size(); ++i) home.rooms[i].trade = floors[i].use == "shop" ? 1 : floors[i].use == "tap_room" || floors[i].use == "tap room" ? 2 : 0;
        const int n = c.people(); const float rich = c.wealth;
        const bool cooks = give(0, [&] { return cooker(); }); need("cooking", cooks); const int kitchen = now;
        if (climate == 0) { const int more = n > 3 || rich > .5f ? 2 : 1; for (int i = 0; i < more; ++i) { const bool tiled = d.odds(.3f + .5f * rich); give(i ? 1 : 6, [&] { return stove(tiled) || stove(false); }); } }
        int adults = c.adults, kids = c.children, old = c.old; bool all = true;
        const auto single = [&] { return give(1, [&] { const bool first = d.odds(.6f); if (climate == 0) return first ? boxBed(1) || bed(1, false) : bed(1, false) || boxBed(1); if (climate == 2) return first ? hammock() || stringBed(1) : stringBed(1) || hammock(); return first ? benchBed() || wallBed(1) : bed(1, false) || benchBed(); }) || give(1, [&] { return bedroll(); }); };
        const auto pair = [&] { return give(1, [&] { const bool first = d.odds(.7f); if (climate == 0) return first ? boxBed(2) || bed(2, false) : bed(2, false) || boxBed(2); if (climate == 2) return stringBed(2); return first ? wallBed(2) || bed(2, false) : bed(2, false) || wallBed(2); }); };
        while (adults >= 2) { if (!pair()) { all &= single(); all &= single(); } adults -= 2; }
        while (old >= 2) { if (!pair()) { all &= single(); all &= single(); } old -= 2; }
        while (adults + old > 0) { all &= single(); if (adults) --adults; else --old; }
        while (kids > 0) { if (kids >= 2 && d.odds(.75f) && give(1, [&] { return bunk(); })) { kids -= 2; continue; } if (d.odds(.5f) && give(1, [&] { return bed(1, true); })) { --kids; continue; } all &= single(); --kids; }
        need("sleeping", all && int(sleepers()) >= n);
        need("washing", give(2, [&] { return wash(); })); need("privy", give(2, [&] { return privy(); }));
        need("eating", give(3, [&] { return table(n); }));
        // store: about one piece for two people, more with wealth
        int store = 1 + (n + 1) / 2 + (rich > .6f ? 1 : 0), stored = 0;
        for (int i = 0; i < store; ++i) { const int k = d.n(3); const float w = d.r(.7f, 1.2f), h = d.r(1.4f, 1.85f); stored += give(4, [&] { const float s = w * .7f; if (climate == 0) return k == 0 ? chest(w) || chest(s) : k == 1 ? wardrobe(w) || chest(s) : shelf(Kind::Shelf, w, h) || shelf(Kind::Shelf, s, h); if (climate == 2) return k == 0 ? lockers() || shelf(Kind::Shelf, s, h) : shelf(Kind::Shelf, w, h) || shelf(Kind::Shelf, s, h); return k == 0 ? seedDrawers() || shelf(Kind::Shelf, s, h) : k == 1 ? shelf(Kind::Shelf, w, h) || shelf(Kind::Shelf, s, h) : chest(w) || chest(s); }); }
        need("storing", stored > 0);
        need("working", give(5, [&] { return work(d.r(1.1f, 1.5f)) || work(.8f); }));
        now = kitchen; if (cooks) { if (!worktop(d.r(.9f, 1.4f))) worktop(.6f); if (climate == 2) jars(); if (climate < 2) fuel(); }
        if (climate == 0) { give(4, [&] { return coats(); }); give(4, [&] { return boots(); }); if (d.odds(.6f)) give(4, [&] { return drying(); }); }
        if (climate == 1) { if (d.odds(.7f)) give(5, [&] { return toolRack(); }); if (d.odds(.4f)) give(4, [&] { return coats(); }); }
        if (climate == 2) { if (d.odds(.6f)) give(1, [&] { return screen(); }); if (d.odds(.6f)) give(6, [&] { return longChair(); }); }
        if (c.old) need("seat for the old", give(6, [&] { return climate == 2 ? longChair() || armchair() || chest(.8f) : armchair() || fleece(); }));
        if (c.children) { need("place to play", give(6, [&] { return playMat() || toys(); })); if (d.odds(.6f)) give(1, [&] { return toys(); }); if (c.children > 1 || d.odds(.4f)) give(6, [&] { return desk(true); }); }
        // what is left over: rooms that are still bare get more of what this climate and purse allow
        for (size_t i = 0; i < floors.size(); ++i) { now = int(i); if (room().skipped || !room().trade) continue; const Floor& f = floor(); const float area = 4 * f.hx * f.hz;      // a shop: goods along the walls, a counter; a tap room: tables and benches, jars
            if (room().trade == 1) { worktop(1.2f) || worktop(.8f); for (int tries = 0; tries < 12; ++tries) { float used = 0; for (const Piece& p : room().pieces) used += (p.day.x1 - p.day.x0) * (p.day.z1 - p.day.z0); if (used > .36f * area) break; const int k = d.n(6); const float w = d.r(.8f, 1.3f), h = d.r(1.4f, 1.9f); if (k == 0) baskets(); else if (k == 1) jars(); else if (k == 2) seedDrawers(); else if (k == 3) chest(w); else shelf(Kind::Shelf, w, h) || shelf(Kind::Shelf, .7f, h); } }
            else { for (int k = 0; k < 3 && float(k) * 5 < area; ++k) table(4); jars(); shelf(Kind::Shelf, .9f, 1.7f); }
            ceiling(room().trade == 1 ? 300.f + 200.f * rich : 150.f); }
        for (size_t i = 0; i < floors.size(); ++i) { now = int(i); if (room().skipped || room().trade) continue; const Floor& f = floor(); const float area = 4 * f.hx * f.hz, want = .20f + .16f * rich + .08f * untidy;
            for (int tries = 0; tries < 14; ++tries) { float used = 0; for (const Piece& p : room().pieces) used += (p.day.x1 - p.day.x0) * (p.day.z1 - p.day.z0); if (used > want * area) break; const int k = d.n(7); const float w = d.r(.6f, 1.2f), h = d.r(.9f, 1.85f);
                if (k == 0) shelf(rich > .4f ? Kind::Books : Kind::Shelf, w, h); else if (k == 1) baskets(); else if (k == 2) { if (rich > .5f && d.odds(.5f)) loom(); else chest(w); } else if (k == 3) { if (climate == 0) fleece(); else if (climate == 2) longChair(); else armchair(); } else if (k == 4) { if (rich > .35f) desk(false); else baskets(); } else if (k == 5) { if (climate == 2) jars(); else if (climate == 1) seedDrawers(); else wardrobe(w); } else shelf(Kind::Shelf, w, h); }
            if ((area > 9 || d.odds(.25f + .3f * rich)) && area > 2.5f) floorLamp(); if (area > 18) floorLamp();
            int beds = 0, cook = 0, job = 0; for (const Piece& p : room().pieces) { beds += p.kind <= Kind::Bedroll; cook += p.kind >= Kind::Range && p.kind <= Kind::Worktop; job += p.kind >= Kind::RopeBench && p.kind <= Kind::PottingBench; }
            if (area > 1.2f) ceiling((cook ? 200.f : job ? 220.f : beds ? 70.f : 110.f) * (.75f + .5f * rich)); }
    }
};

inline Home make(const Life& c, const std::vector<Floor>& floors) {
    Home home; home.rooms.resize(floors.size()); Dice d{c.street * 0x9E3779B97F4A7C15ull ^ (uint64_t(c.place) << 20) ^ (uint64_t(c.job) << 12) ^ 77}; d.next();
    const int climate = c.mean < 6 ? 0 : c.mean > 23 ? 2 : 1; Maker m{c, floors, home, d, climate, 1 - c.tidy, {0, 0, 0}, M::Wood, M::Cloth, M::Wood, 0};
    for (float& p : m.pal) p = m.d.u();
    const bool dark = m.d.odds(.3f + .4f * c.wealth); m.timber = climate == 2 ? (dark ? M::Board : M::Metal) : dark ? M::DarkWood : M::Wood; m.soft = climate == 0 ? M::Wool : M::Cloth; m.frame = climate == 2 ? (m.d.odds(.6f) ? M::Metal : M::Wood) : climate == 0 ? (m.d.odds(.4f) ? M::Iron : m.timber) : m.timber;
    m.furnish(); int bed = 0; for (int i = 0; i < c.people(); ++i) { while (bed < int(home.spots.size()) && home.spots[size_t(bed)].doing != Doing::Sleep) ++bed; home.bedOf.push_back(bed < int(home.spots.size()) ? bed++ : -1); }
    return home;
}

// Where person i is at an hour: an index into spots, or -1 if out of the house. People: adults first, then children, then the old.
inline int whereIs(const Life& c, const Home& h, int i, float hour) {
    Dice d{c.street * 7919 ^ (uint64_t(c.place) << 16) ^ uint64_t(i) * 0x9E3779B97F4A7C15ull}; d.next(); const bool child = i >= c.adults && i < c.adults + c.children, old = i >= c.adults + c.children, hot = c.mean > 23;
    const float j1 = d.r(-.6f, .6f), j2 = d.r(-.7f, .7f), j3 = d.r(-.3f, .3f); const bool home = d.odds(.45f);
    const float bed = (child ? c.eve() - .3f : old ? c.eve() + .3f : c.eve() + 1.7f) + j1, rise = (child ? 7.f : old ? 5.8f : hot ? 5.6f : 6.4f) + j2 * .6f; const float t = hour < 4 ? hour + 24 : hour;
    const auto nth = [&](Doing what, int k) { for (size_t s = 0; s < h.spots.size(); ++s) if (h.spots[s].doing == what && k-- == 0) return int(s); return -1; };
    const int own = h.bedOf[size_t(i)]; if (t >= bed || t < rise) return own;
    const auto seat = [&](int s) { return s >= 0 ? s : own; };
    const float meal = c.eve() - 2 + j3 * .2f; const bool eats = (t > rise + .4f && t < rise + .9f) || (t > 12.4f && t < 13.f) || (t > meal && t < meal + .7f);
    if (i == 0 && ((t > meal - 1 && t <= meal) || (t > 11.6f && t <= 12.4f))) { const int s = nth(Doing::Cook, 0); if (s >= 0) return s; }
    const bool away = !old && t > 8 + j3 && t < (child ? 14.f : 17.5f) + j2 && !(hot && t > 12.3f && t < 15.2f) && (child || !home); if (away) return -1;
    if (eats) return seat(nth(Doing::Eat, i));
    if (hot && t > 13 && t < 15) return own;
    if (child) return seat(nth(Doing::Play, i - c.adults));
    if (!old && t > 8 && t < 17.5f) { const int s = nth(Doing::Work, i); if (s >= 0) return s; }
    const int s = nth(Doing::Rest, i); return s >= 0 ? s : seat(nth(Doing::Eat, i));
}
// A household's own rhythm: most keep the usual hours, some rise early or sit up late, some work at night, some are away, and in one home of forty a lamp burns all night (a sick person, a baby). Shares are my assumption.
enum class Rhythm : uint8_t { Usual, Early, Late, NightShift, Away, AllNight };
inline Rhythm rhythm(const Life& c, float* shift = nullptr) { Dice d{c.street * 2237 ^ (uint64_t(c.place) << 20) ^ 0x5B1Dull}; d.next(); const float q = d.u(), s = d.r(.6f, 1.f); const Rhythm r = q < .70f ? Rhythm::Usual : q < .80f ? Rhythm::Early : q < .90f ? Rhythm::Late : q < .94f && !c.children ? Rhythm::NightShift : q < .965f ? Rhythm::Away : q < .99f ? Rhythm::AllNight : Rhythm::Usual; if (shift) *shift = r == Rhythm::Early ? 1.9f * s : r == Rhythm::Late ? -1.7f * s : 0; return r; }
// A room's lamps burn when it is dark and somebody is awake in it.
inline bool lit(const Life& c, const Home& h, int room, float hour_) {
    if (const int k = h.rooms[size_t(room)].trade) { Dice o{c.street * 4409 ^ (uint64_t(c.place) << 17) ^ uint64_t(room + 1) * 0x9E3779B97F4A7C15ull}; o.next(); const float opens = o.r(-.5f, .3f), shuts = k == 2 ? o.r(2.5f, 5.f) : o.r(.4f, 3.2f), w = hour_ < 4 ? hour_ + 24 : hour_; return w > c.dusk + opens && w < c.eve() + shuts; }      // opening hours after dusk are my assumption
    if (h.rooms.size() > 2) { bool cooks = false; for (const Piece& p : h.rooms[size_t(room)].pieces) cooks |= p.kind >= Kind::Range && p.kind <= Kind::Worktop; Dice n{c.street * 7717 ^ (uint64_t(c.place) << 16) ^ uint64_t(room + 1) * 0x9E3779B97F4A7C15ull}; n.next(); if (!cooks && n.u() < .36f) return false; }      // roomlamps.py: lit from next door only
    float shift = 0; const Rhythm way = rhythm(c, &shift); if (way == Rhythm::Away || !c.people()) return false; float hour = hour_ + shift; if (hour >= 24) hour -= 24; if (hour < 0) hour += 24;
    const float t = hour < 4 ? hour + 24 : hour; Dice d{c.street * 6151 ^ (uint64_t(c.place) << 18) ^ uint64_t(room + 1) * 0x9E3779B97F4A7C15ull}; d.next(); const float own = d.r(-.55f, .45f);
    const float real = hour_ < 4 ? hour_ + 24 : hour_; if (real > 6.5f && real < c.dusk - .3f + own) return false;                     // every room is switched on at its own minute
    Dice e{c.street * 3571 ^ (uint64_t(c.place) << 22) ^ 0x1A7Eull}; e.next(); const float late = e.u(), until = e.r(24.2f, 28.5f);      // in one home of twelve somebody stays up late (my assumption), in the room where they sit or eat
    if (late < 1 / 12.f && c.people() && t > c.dusk && t < until) { int sits = -1; for (const Spot& s : h.spots) if (s.doing == Doing::Rest || (sits < 0 && s.doing == Doing::Eat)) { sits = s.room; if (s.doing == Doing::Rest) break; } if (sits == room) return true; }
    if (way == Rhythm::AllNight && real > c.dusk) for (const Spot& s : h.spots) if (s.doing == Doing::Sleep) { if (s.room == room) return true; break; }
    if (way == Rhythm::NightShift && (real > c.dusk - 1 || real < 5.2f)) return false;
    for (int i = 0; i < c.people(); ++i) { const int s = whereIs(c, h, i, hour); if (s >= 0 && h.spots[size_t(s)].room == room && h.spots[size_t(s)].doing != Doing::Sleep) return true; }
    return false;
}
// The hours at which a room's lamps go on and off, for the running engine: pairs on/off, hours counted 4 .. 28. Found by asking lit() every minute; a game day lasts 494 s, so gaps and flashes under ten game minutes (3.4 s) are closed, and the second comes from the household, so that no two neighbours switch together.
inline std::vector<float> switches(const Life& c, const Home& h, int room) {
    std::vector<float> out; Dice d{c.street * 9181 ^ (uint64_t(c.place) << 19) ^ uint64_t(room + 1) * 0x9E3779B97F4A7C15ull}; d.next(); const float own = d.r(0, 1 / 60.f); bool on = false;
    for (int m = 240; m < 1680; ++m) { const float t = float(m) / 60.f; const bool now = lit(c, h, room, t >= 24 ? t - 24 : t); if (now == on) continue; const float at = t + own; if (!out.empty() && at - out.back() < 10 / 60.f) out.pop_back(); else out.push_back(at); on = now; }
    if (on) out.push_back(28.f); return out;
}
// The same home from far away: lumens burning at this hour, the sum over exactly the rooms lit() switches. A house or a hillside is the sum of its homes.
inline float lumens(const Life& c, const Home& h, float hour) { float sum = 0; for (size_t r = 0; r < h.rooms.size(); ++r) if (!h.rooms[r].skipped && lit(c, h, int(r), hour)) for (const Lamp& l : h.rooms[r].lamps) sum += l.lumens; return sum; }
// Its whole day in steps of five minutes, to store per house: add the curves of the homes in it. curve[int(hour * 12)] equals lumens() at the start of that step.
struct Curve { float at[288] = {}; void add(const Life& c, const Home& h) { for (int i = 0; i < 288; ++i) at[i] += lumens(c, h, float(i) / 12.f); } float operator()(float hour) const { int i = int(hour * 12); return at[i < 0 ? 0 : i > 287 ? 287 : i]; } };
}  // namespace civ::home_rooms
#endif
