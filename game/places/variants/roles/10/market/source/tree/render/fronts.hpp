#pragma once
// What a house shows to the street, by purpose and culture: awnings, shop counters, workshop porches, tea house verandas, colonnades, balconies, screened bays, shutters, hoists, signs.
// It is put before a wall that already stands; the wall, its openings and the rooms behind stay as they are. So it works for every kit of houses.
// One line of the file PERI_CIV_FRONTS (written by front-maker.cpp, which measures the finished town with rays):
//   x y z spin  width height  out  floor  tilt  base house  kind culture seed  N  { type x0 x1 y0 y1 } x N
//   foot of the wall in the middle, front to -z as everywhere; out: how far it may reach over the street, floor: how far things may stand on it; base: height of the ground storey, house: number shared by all units of one house, so that its upper storeys belong together; tilt: rise of the street per metre of x; type 0 an opening of the wall, 1 something already hangs or stands there, 2 shallow relief (shutters, sills), which a balcony may cover but a new shutter may not
// Kinds: 0 home, 1 shop, 2 workshop, 3 tea house, 4 hall, 5 inn, 6 store.   Cultures: 1..8 of structure/CULTURES.md.
#include "house_at.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>
namespace civ::fronts {
#if __has_include("civ/structure/sure.hpp")
inline constexpr int Tile_ = RoofTile; inline double cos_(double a) { return sure::cos(a); } inline double sin_(double a) { return sure::sin(a); }
#else                                                                       // an older kit: no roof tiles of its own
inline constexpr int Tile_ = Clay; inline double cos_(double a) { return std::cos(a); } inline double sin_(double a) { return std::sin(a); }
#endif
// The place's one building colour (civ/colour, PERI_CIV_TONE), when the town's source has it: material names are roles there. How bright a material comes out on this house, so that a sign can be read.
#ifdef FRONTS_TONE
inline bool toned() { return building::here().on; }
inline double bright(int m, unsigned house) { if (building::partOf(m) < 0) return m == Dark || m == Hull || m == Rust || m == SheetSlate || m == SheetRed || m == Copper ? .1 : .45; const auto c = building::dressed(building::old(m), m, house, 0u); return .2126 * c.x + .7152 * c.y + .0722 * c.z; }
#else
inline bool toned() { return false; }
inline double bright(int, unsigned) { return .3; }
#endif
enum Kind { Home, Shop, Workshop, Tea, Hall, Inn, Store, Kinds };
struct Area { int type; double x0, x1, y0, y1; double w() const { return x1 - x0; } double x() const { return (x0 + x1) / 2; } };
struct Line { P at; double spin = 0, W = 6, H = 6, out = 1.2, floor = 1.2; int kind = 0, culture = 1; unsigned seed = 1; double tilt = 0, base = 2.6; unsigned house = 1; bool deck = false; std::vector<Area> on; };      // deck: kind + 10 in the file, a house on an upper deck
// How a culture builds: post and trim, boards, cloths, metal, roofing; the form of a roof over the street; the form of a rail
struct Ways { int post, trim, board, cloth[3], metal, roof, hood, rail; int coat[4]; };      // coat: what a storey may be faced with
inline const Ways& ways(int c) {
    static const Ways all[9] = { {},
        {Granite, Quarry, Timber, {Wool, Indigo, Bone}, Dark, Granite, 5, 5, {Granite, White, Quarry, Pale}},                // 1 monolith: slabs on corbels, parapets of stone
        {Timber, Bark, Timber, {Olive, Bone, Saffron}, Bronze, Tile_, 1, 0, {Timber, Sage, Ochre, Bark}},             // 2 terrace gardeners: tiled roofs on brackets, turned rails
        {Plate, Dark, SheetSlate, {SheetRed, SheetOchre, Indigo}, Hull, Plate, 7, 3, {SheetRed, SheetOchre, SheetSlate, Plate}},       // 3 stack: folded sheets, frames, upright boards
        {Lime, White, Bark, {Saffron, Coat, Indigo}, Bronze, Ceramic, 2, 2, {White, Rose, Ceramic, Ochre}},                // 4 arch and vault: deep arches, screens
        {Bark, Bone, Timber, {Saffron, Bone, Coat}, Dark, Timber, 3, 4, {Timber, Saffron, Bone, Bark}},                     // 5 cable and mast: sails on leaning masts, ropes
        {Copper, Bronze, Ceramic, {Indigo, Bone, Olive}, Copper, Copper, 4, 1, {Ceramic, Copper, Pale, Sage}},             // 6 ring and disc: round hoods, rings
        {Tuff, Clay, Bark, {Clay, Saffron, Wool}, Bronze, Tile_, 0, 5, {Clay, Tuff, Rose, Ochre}},                      // 7 rock carvers: heavy frames, striped cloth
        {Hull, Rust, Timber, {Coat, Bone, Indigo}, Rust, Hull, 6, 6, {Hull, SheetSlate, Rust, Timber}} };                     // 8 shipwrights: ribs and plates
    return all[c < 1 || c > 8 ? 1 : c];
}
struct Front {
    Build b; Dice d; const Line& l; const Ways& s; double W, H, out; std::vector<Area> low, high;
    int cloth_, cloth2_;
    explicit Front(const Line& q) : d(uint64_t(q.seed) * 2654435761u + 5077), l(q), s(ways(q.culture)), W(q.W / 2), H(q.H), out(q.out) {
        const int k = int(q.seed % 3); cloth_ = s.cloth[k]; cloth2_ = s.cloth[(k + 1 + q.seed / 3 % 2) % 3];
        for (const Area& a : l.on) if (!a.type) (a.y0 < 1.3 ? low : high).push_back(a);
    }
    // A storey faced anew: boards, plates, tiles or a coat of plaster, 2 to 4 cm before the wall, round every opening and everything that hangs there
    void face(double y0, double y1, int m) {
        // where windows, piers and reliefs leave only strips of wall, new plaster would stand there like cut-out boards: such a storey keeps its stone
        int all = 0, open = 0, held = 0; for (int i = 0; i < 32; ++i) for (int j = 0; j < 16; ++j) { const double x = -W + 2 * W * (i + .5) / 32, y = y0 + (y1 - y0) * (j + .5) / 16; bool o = false, h = false; for (const Area& a : l.on) if (x > a.x0 - .04 && x < a.x1 + .04 && y > a.y0 - .04 && y < a.y1 + .04) (a.type ? h : o) = true; ++all; if (o) ++open; else if (h) ++held; }
        const int left = all - open - held; if (left < .35 * all || left < .65 * (all - open)) return;
        std::vector<double> xs{-W, W}; for (const Area& a : l.on) for (double x : {a.x0 - .04, a.x1 + .04}) if (x > -W + .02 && x < W - .02) xs.push_back(x); std::sort(xs.begin(), xs.end()); const bool boards = m == Timber || m == Bark || m == Saffron, plates = m == Plate || m == Hull || m == Rust || m == Copper || (m >= Sheet && m <= SheetBare), tiles = m == Ceramic; const double t = boards ? .032 : plates ? .02 : .028, wide = l.deck ? boards || plates ? 1.1 : 99 : boards ? .19 : plates ? .9 : tiles ? .6 : 99;
        for (size_t i = 1; i < xs.size(); ++i) { const double a = xs[i - 1], c = xs[i], m_ = (a + c) / 2; if (c - a < .015) continue; std::vector<std::array<double, 2>> cut; for (const Area& q : l.on) if (q.x0 - .04 < m_ && q.x1 + .04 > m_) cut.push_back({q.y0 - .04, q.y1 + .04}); std::sort(cut.begin(), cut.end()); double y = y0; cut.push_back({y1, y1});
            for (const auto& q : cut) { const double e = std::min(q[0], y1); if (e - y > .03) { const int n = std::max(1, int((c - a) / wide + .5)); for (int k = 0; k < n; ++k) { const double u = a + (c - a) * k / n, v = a + (c - a) * (k + 1) / n, g = n > 1 ? .004 : 0, deep = t + (boards || plates ? d.of(-.004, .004) : 0); b.box(u + g, v - g, y, e, -deep, .01, m); } if (plates && c - a > .5) for (double h = y + .3; h < e - .1; h += 1.1) b.box(a, c, h - .02, h + .02, -t - .014, .0, s.metal); } y = std::max(y, q[1]); if (y >= y1) break; } }
    }
    // Upper storeys as a frame of beams with a filling
    void timbered(double y0, double y1) { const int n = std::max(2, int(2 * W / 1.25)); const auto beam = [&](double a, double c, double p, double q) { if (clear(std::max(a, -W), std::min(c, W), p, q, true)) b.box(a, c, p, q, -.075, .01, s.post); }; for (double y = y0; y < y1 - .3; y += 2.9) { for (int i = 0; i < n; ++i) { const double a = -W + 2 * W * i / n; beam(a, a + 2 * W / n, y, y + .17); beam(a, a + .15, y + .17, std::min(y + 2.9, y1)); if (i % 2 == int(l.seed % 2) && clear(a + .15, a + 2 * W / n, y + .17, std::min(y + 2.6, y1), true)) { const double h = std::min(2.6, y1 - y) - .17; const P p{a + .2, y + .2, -.03}, q{a + 2 * W / n - .05, y + .17 + h, -.03}; b.rod(p, q, .055, s.post); } } } }
    // ---- what the wall offers
    bool clear(double x0, double x1, double y0, double y1, bool openings = false, bool relief = false) const {
        if (x0 < -W || x1 > W || y1 > H) return false;
        for (const Area& a : l.on) if ((a.type == 1 || (a.type == 2 && relief) || (a.type == 0 && openings)) && a.x1 > x0 && a.x0 < x1 && a.y1 > y0 && a.y0 < y1) return false;
        return true;
    }
    // Before a door 1.9 m stay free, however narrow it is: a walker needs 1.7 m (travel/walkable)
    bool doorway(double x, double half) const { for (const Area& a : low) if (a.y0 < .45 && a.y1 > 1.7 && std::abs(x - a.x()) < half + std::max(a.w() / 2 + .1, .95)) return true; return false; }
    bool wayIn(double x, double r) const { for (const Area& a : low) if (a.y0 < .45 && x > a.x0 - r && x < a.x1 + r) return true; return false; }
    // ---- helpers
    void lean(double x0, double x1, double ya, double za, double yb, double zb, double t, int m) {                              // a slab from (ya, za) to (yb, zb)
        const P w = P{0, yb - ya, zb - za}; Solid& q = b.put(Box, {(x0 + x1) / 2, (ya + yb) / 2, (za + zb) / 2}, {(x1 - x0) / 2, t / 2, w.size() / 2}, m); q.w = b.turn(w.unit()); q.v = q.w.cross(q.u); }
    void bracket(double x, double y, double z, int m) {                                                                        // carries what reaches out to z at height y
        const double k = std::min(.7, -z * .8);
        if (l.culture == 1 || l.culture == 7) for (int i = 0; i < 3; ++i) b.box(x - .10, x + .10, y - .16 * (i + 1), y - .16 * i, z * (.85 - .27 * i), .06, m);
        else if (l.culture == 4 || l.culture == 6) { b.tube({x, y - k, -.02}, {x, y - .04, -.02}, {x, y - .04, z * .85}, .032, m); b.ring(x, z * .25, y - .30, y - .27, .09, .09, .02, m); }
        else { b.rod({x, y - k, .0}, {x, y - .03, z * .85}, .038, m); b.box(x - .045, x + .045, y - k - .12, y, -.05, .03, m); }
    }
    void rail(double x0, double x1, double y, double z, bool ends) {
        const double h = .98; const auto run = [&](double a, double c, double za, double zc) {                                 // from (a, za) to (c, zc)
            const double L = std::hypot(c - a, zc - za); const auto at = [&](double t, double up) { return P{a + (c - a) * t, y + up, za + (zc - za) * t}; }; const bool side = std::abs(c - a) < 1e-6;
            const auto plate = [&](double y0, double y1, double t, int m) { side ? b.box(a - t, a + t, y + y0, y + y1, std::min(za, zc), std::max(za, zc), m) : b.box(a, c, y + y0, y + y1, za - t, za + t, m); };
            const int n = std::max(1, int(L / 1.1 + .5)); const int mt = s.rail == 5 ? s.trim : s.rail == 3 || s.rail == 6 || s.rail == 1 ? s.metal : s.post;
            for (int i = 0; i <= n; ++i) b.rod(at(double(i) / n, 0), at(double(i) / n, h), s.rail == 5 ? .07 : .034, mt); plate(h - .02, h + .035, s.rail == 5 ? .10 : .04, mt);
            switch (s.rail) {
            case 0: plate(.10, .14, .025, mt); for (int i = 1, m = std::max(2, int(L / (l.deck ? .22 : .14))); i < m; ++i) { const P p = at(double(i) / m, 0); b.rod(p + P{0, .12, 0}, p + P{0, h, 0}, .013, mt); b.put(Oval, p + P{0, .42, 0}, {.026, .11, .026}, mt); } break;
            case 1: for (int j = 0; j < 2; ++j) plate(.3 + .3 * j, .32 + .3 * j, .012, mt); for (int i = 0, m = std::max(1, int(L / .55)); i < m; ++i) { const P p = at((i + .5) / m, .5); Solid& q = b.put(Arch, p, {.21, .21, .014}, mt); const double k[8] = {0, 0, .86, .86, 0, 0, 1, 1}; std::copy(k, k + 8, q.s); if (side) { q.u = b.turn({0, 0, 1}); q.w = b.turn({1, 0, 0}); } } break;
            case 2: { plate(.08, .13, .03, mt); const int m = std::max(2, int(L / (l.deck ? .40 : .22))); for (int i = 0; i < m; ++i) { b.rod(at(double(i) / m, .12), at((i + 1.) / m, h), .012, mt); b.rod(at((i + 1.) / m, .12), at(double(i) / m, h), .012, mt); } break; }
            case 3: for (int j = 0; j < 3; ++j) plate(.2 + .24 * j, .215 + .24 * j, .008, mt); for (int i = 0; i < n; ++i) if (d.odds(.5)) { const P p = at((i + .5) / n, .5); if (!side) b.box(p.x - .42, p.x + .42, y + .08, y + .92, z - .055, z - .045, d.odds(.5) ? s.board : cloth_); } break;
            case 4: for (int j = 0; j < 4; ++j) { const double u = .2 + .2 * j; for (int i = 0; i < n; ++i) { const P p = at(double(i) / n, u), e = at((i + 1.) / n, u); b.tube(p, (p + e) * .5 - P{0, .07, 0}, e, .012, Bone); } } break;
            case 5: for (int i = 0; i < n; ++i) { const double t0 = (i + .09) / n, t1 = (i + .91) / n; const P p = at(t0, 0), e = at(t1, 0); const double k = d.of(.52, .74); side ? b.box(a - .05, a + .05, y, y + k, std::min(p.z, e.z), std::max(p.z, e.z), s.trim) : b.box(p.x, e.x, y, y + k, z - .05, z + .05, s.trim); } break;
            default: plate(.06, .72, .012, s.roof); for (int i = 0; i < n; ++i) { const P p = at((i + .5) / n, .4); if (!side) { Solid& q = b.put(Cylinder, p, {.13, .022, .13}, s.metal); q.v = b.turn({0, 0, 1}); q.u = b.turn({1, 0, 0}); q.w = b.turn({0, -1, 0}); } } }
        };
        run(x0, x1, z, z); if (ends) { run(x0, x0, z, 0); run(x1, x1, z, 0); }
    }
    void floor(double x0, double x1, double y, double deep) {
        if (s.rail == 5) b.box(x0, x1, y - .16, y, -deep, .04, s.post); else { const int n = std::max(2, int(deep / .16)); for (int i = 0; i < n; ++i) b.box(x0, x1, y - .045, y, -deep * (i + 1) / n + .004, -deep * i / n, s.board); for (double x : {x0 + .1, (x0 + x1) / 2, x1 - .1}) b.box(x - .045, x + .045, y - .17, y - .045, -deep, .04, s.post); b.box(x0, x1, y - .19, y - .02, -deep - .035, -deep, s.trim); }
        const int n = std::max(2, int((x1 - x0) / 1.5) + 1); for (int i = 0; i < n; ++i) bracket(x0 + .1 + (x1 - x0 - .2) * i / (n - 1), y - .15, -deep, s.rail == 5 ? s.trim : s.post);
    }
    void balcony(double x0, double x1, double y, double deep) { floor(x0, x1, y, deep); rail(x0, x1, y, -deep + .05, true); }
    // Cloth between two rods: strips that hang through; top and bottom given at both ends, so that it can be a plain awning or a twisted sail
    void cloth(double x0, double x1, double ya0, double ya1, double yb0, double yb1, double za, double zb0, double zb1, double sag, int m1, int m2, bool fringe) {
        const int n = std::max(3, int((x1 - x0) / .27)); for (int i = 0; i < n; ++i) { const double t = (i + .5) / n, a = x0 + (x1 - x0) * i / n, c = x0 + (x1 - x0) * (i + 1) / n, ya = ya0 + (ya1 - ya0) * t, yb = yb0 + (yb1 - yb0) * t, zb = zb0 + (zb1 - zb0) * t; const int m = i / 2 % 2 ? m2 : m1; P p{0, ya, za};
            for (int j = 1; j <= 4; ++j) { const double u = j / 4.; const P q{0, ya + (yb - ya) * u - sag * 4 * u * (1 - u), za + (zb - za) * u}; lean(a, c + .002, p.y, p.z, q.y, q.z, .008, m); p = q; }
            if (fringe) b.box(a, c - .006, yb - (i % 2 ? .20 : .16), yb, zb - .006, zb + .004, m); }
    }
    // A roof over the street, from x0 to x1, its upper edge at height y on the wall
    void hood(double x0, double x1, double y, double deep) {
        const double mid = (x0 + x1) / 2, w = x1 - x0; const int n = std::max(2, int(w / 1.5) + 1);
        switch (s.hood) {
        case 0: { cloth(x0, x1, y, y, y - .5, y - .5, -.02, -deep, -deep, .07, cloth_, cloth2_, true); b.rod({x0 - .06, y - .49, -deep}, {x1 + .06, y - .49, -deep}, .022, s.board); b.rod({x0, y + .01, -.03}, {x1, y + .01, -.03}, .02, s.board); for (int i = 0; i < n; ++i) { const double x = x0 + w * i / (n - 1); b.rod({x, y - .85, .02}, {x, y - .5, -deep}, .018, s.metal); } break; }
        case 1: { const double drop = .38 * deep + .1; for (int i = 0; i < n; ++i) bracket(x0 + .12 + (w - .24) * i / (n - 1), y - drop * .55, -deep, s.post); for (int i = 0, m = std::max(3, int(w / .5)); i <= m; ++i) lean(x0 + (w - .07) * i / m, x0 + (w - .07) * i / m + .07, y - .05, 0, y - drop - .05, -deep, .08, s.post);
            lean(x0 - .07, x1 + .07, y - .009, 0, y - .009 - drop, -deep, .014, s.board);      // HOODSHEET   boards under the tiles
            const int rows = std::max(3, int(deep / .26)); for (int j = 0; j < rows; ++j) { const double u = double(j) / rows, e = (j + 1.25) / rows; for (int i = 0, m = std::max(3, int(w / .24)); i < m; ++i) { const double j_ = d.of(-.006, .006); lean(x0 - .08 + (w + .16) * i / m + .004, x0 - .08 + (w + .16) * (i + 1) / m - .004, y + .015 - drop * u + j_, -deep * u, y + .035 - drop * e + j_, -deep * e - .02, .018, s.roof); } } b.box(x0 - .1, x1 + .1, y + .0, y + .09, -.09, .02, s.trim); break; }
        case 2: { const double r = std::min(w / 2 - .12, 1.7), spring = std::max(1.6, y - .25 - r * .8); for (int i = 0; i < 3; ++i) { const double k = deep * (.42 - .13 * i), R = r + .02 + .10 * (2 - i); b.arch(mid, -k, spring, y + .12 * i, w / 2 - .06 * i, std::min(.10, k), R, std::min(R * .8, y - spring - .06), Kit::Round, i % 2 ? s.trim : s.post); }
            for (int e : {-1, 1}) { const double x = mid + e * (w / 2 - .11); b.box(x - .13, x + .13, .0, .35, -deep * .55, .02, s.trim); b.drum(x, -deep * .36, .35, spring, .075, .075, s.post); b.box(x - .12, x + .12, spring - .10, spring + .02, -deep * .52, .02, s.trim); } b.box(x0, x1, y + .10, y + .24, -deep * .6, .02, s.trim); break; }
        case 3: { const double up = .55 + .2 * d.of(0, 1); const int e = d.odds(.5) ? 1 : -1; const double ya = e > 0 ? y : y + up, yb = e > 0 ? y + up : y; cloth(x0, x1, ya, yb, y - .45, y - .25, -.03, -deep, -deep * .92, .13, cloth_, cloth_, false);
            for (int k : {0, 1}) { const double x = k ? x1 : x0; const P top{x + (k ? .12 : -.12), k ? y - .2 : y - .4, -(k ? deep * .95 : deep) - .06}; b.rod({x, y - 1.3, .0}, top, .034, s.post); b.rod(top, {x, k ? yb + .5 : ya + .5, .0}, .007, s.metal); b.put(Oval, top, {.05, .05, .05}, s.metal); } break; }
        case 4: { const double r = std::min(w / 2, 1.5); b.dome(mid, .0, y - .45, y, std::min(r, deep * 1.05), .45, .05, s.roof); const double R = std::min(r, deep * 1.05); b.ring(mid, 0, y - .5, y - .43, R + .03, R + .03, .07, s.trim); for (double a : {.5, 1.05, 1.57, 2.09, 2.64}) b.tube({mid + std::cos(a) * R, y - .45, -std::sin(a) * R}, {mid + std::cos(a) * R * .9, y - .04, -std::sin(a) * R * .9}, {mid, y + .02, 0}, .018, s.metal); if (w > 2.4 * R) for (int e : {-1, 1}) { b.rod({mid + e * R, y - .47, -.05}, {mid + e * (w / 2), y - .47, -.05}, .03, s.metal); } break; }
        case 5: { b.box(x0, x1, y - .24, y, -deep, .05, s.roof); b.box(x0 + .06, x1 - .06, y - .32, y - .24, -deep + .10, .05, s.trim); for (int i = 0; i < n; ++i) bracket(x0 + .22 + (w - .44) * i / (n - 1), y - .32, -deep, s.trim); break; }
        case 6: { const int m = std::max(2, int(w / .8)); for (int i = 0; i < m; ++i) { const double a = x0 + w * i / m, c = x0 + w * (i + 1) / m; lean(a, c - .012, y, 0, y - .05, -deep * .55, .02, s.roof); lean(a, c - .012, y - .05, -deep * .55, y - .32, -deep, .02, i % 3 == 1 ? int(s.metal) : s.roof); for (double t : {.15, .4}) for (double q : {.12, .5, .88}) b.put(Oval, {a + (c - a) * q, y - .05 * t + .012, -deep * t}, {.018, .012, .018}, s.metal); }
            for (int i = 0; i <= m; ++i) { const double x = x0 + w * i / m; b.tube({x, y - .75, .0}, {x, y - .10, -.12}, {x, y - .31, -deep}, .032, s.metal); } b.rod({x0, y - .33, -deep}, {x1, y - .33, -deep}, .03, s.metal); break; }
        default: { lean(x0, x1, y - .06, 0, y + .06, -deep, .05, s.roof); b.box(x0, x1, y - .10, y + .16, -deep - .03, -deep, cloth_); for (int i = 0; i < n; ++i) { const double x = x0 + w * i / (n - 1); b.rod({x, y + .85, .0}, {x, y + .08, -deep * .9}, .012, s.metal); } for (double z : {.35, .7}) b.rod({x0 + .1, y - .10, -deep * z}, {x1 - .1, y - .10, -deep * z}, .025, s.metal); } }
    }
    void shutters(const Area& a) {
        const double w = std::clamp(a.w() / 2, .28, .62), h = a.y1 - a.y0; const int m = toned() ? int(Coat) : l.seed % 3 == 0 ? cloth_ : s.board; for (int e : {-1, 1}) { const double x0 = e > 0 ? a.x1 + .05 : a.x0 - .05 - w, x1 = x0 + w; if (!clear(x0, x1, a.y0, a.y1, true, true)) continue;
            b.box(x0, x1, a.y0, a.y0 + .07, -.055, .0, m); b.box(x0, x1, a.y1 - .07, a.y1, -.055, .0, m); for (double x : {x0, x1 - .06}) b.box(x, x + .06, a.y0, a.y1, -.055, .0, m); const int n = std::max(4, int(h / .13)); for (int i = 0; i < n; ++i) { const double y = a.y0 + .07 + (h - .14) * (i + .5) / n; lean(x0 + .06, x1 - .06, y + .035, -.012, y - .035, -.045, .012, m); } b.rod({x0 + w / 2, a.y0 + .1, -.07}, {x0 + w / 2, a.y0 + .3, -.07}, .008, s.metal); }
    }
    void frame(const Area& a) {                                                                                               // a stone or timber frame, a sill, a small hood: in relief, not painted
        const double t = .11; const bool side = clear(a.x0 - .2, a.x1 + .2, a.y0 - .1, a.y1 + .05, false, true); if (!side) return; for (int e : {-1, 1}) { const double x = e > 0 ? a.x1 : a.x0 - t; b.box(x, x + t, a.y0, a.y1, -.06, .02, s.trim); } b.box(a.x0 - t - .05, a.x1 + t + .05, a.y0 - .10, a.y0, -.15, .02, s.trim);
        if (l.culture == 4 || l.culture == 6) b.arch(a.x(), -.03, a.y1 - .02, a.y1 + .16 + a.w() * .22, a.w() / 2 + t, .045, a.w() / 2, a.w() * .22, Kit::Round, s.trim); else { b.box(a.x0 - t, a.x1 + t, a.y1, a.y1 + .12, -.08, .02, s.trim); b.box(a.x0 - t - .06, a.x1 + t + .06, a.y1 + .12, a.y1 + .17, -.17, .02, s.trim); }
    }
    // A closed bay before a window: frame, screens of crossed laths, its own small roof. One sees out, hardly in.
    void bay(const Area& a, double deep) {
        const double x0 = a.x0 - .22, x1 = a.x1 + .22, y0 = a.y0 - .35, y1 = a.y1 + .15; for (double x : {x0, x1 - .07}) for (double z : {-deep, -.07}) b.box(x, x + .07, y0, y1, z, z + .07, s.post); b.box(x0 - .03, x1 + .03, y0 - .10, y0, -deep - .03, .02, s.post); b.box(x0 - .05, x1 + .05, y1, y1 + .08, -deep - .05, .02, s.post);
        lean(x0 - .1, x1 + .1, y1 + .42, .0, y1 + .10, -deep - .14, .03, s.roof); for (double x : {x0 + .12, x1 - .12}) bracket(x, y0 - .10, -deep, s.post); const double mid = y0 + (y1 - y0) * .36; b.box(x0, x1, mid - .03, mid + .03, -deep - .01, -deep + .05, s.post); b.box(x0 + .07, x1 - .07, y0, mid - .03, -deep + .015, -deep + .035, s.board);
        const int nx = std::max(4, int((x1 - x0) / .11)), ny = std::max(4, int((y1 - mid) / .11)); for (int i = 1; i < nx; ++i) { const double x = x0 + (x1 - x0) * i / nx; b.box(x - .009, x + .009, mid, y1, -deep + .012, -deep + .026, s.board); } for (int j = 1; j < ny; ++j) { const double y = mid + (y1 - mid) * j / ny; b.box(x0, x1, y - .009, y + .009, -deep + .026, -deep + .040, s.board); for (double x : {x0 + .02, x1 - .04}) b.box(x, x + .02, y - .009, y + .009, -deep, .0, s.board); }
        for (double x : {x0 + .02, x1 - .04}) b.box(x, x + .02, y0, mid, -deep, .0, s.board);
    }
    // ---- what stands and hangs there
    void crate(double x, double z, double y, double w) { b.box(x - w, x + w, y, y + .03, z - .2, z + .2, Timber); for (int e : {-1, 1}) { for (double q : {.05, .15}) b.box(x - w, x + w, y + q, y + q + .07, z + e * .2 - .012, z + e * .2 + .012, Timber); b.box(x + e * w - .012, x + e * w + .012, y + .04, y + .22, z - .2, z + .2, Timber); }
        const int pick = int(d.of(0, 4.99)); const int m = toned() ? std::initializer_list<int>{SheetOchre, SheetRed, Rust, SheetOchre, SheetRed}.begin()[pick] : std::initializer_list<int>{Saffron, Olive, Coat, Clay, Bone}.begin()[pick]; const double r = d.of(.035, .055); for (double i = -w + r + .02; i < w - r; i += 2 * r) for (double j = -.16; j < .17; j += 2 * r) b.put(Oval, {x + i + d.of(-.01, .01), y + .17 + d.of(0, .03), z + j}, {r, r * .9, r}, m); }
    void pot(double x, double z, double y, double r, int m) { b.put(Oval, {x, y + r * 1.05, z}, {r, r * 1.05, r}, m); b.ring(x, z, y + r * 1.9, y + r * 2.25, r * .6, r * .6, r * .16, m); }
    void bench(double x, double z, double w) { b.box(x - w, x + w, .40, .45, z - .17, z + .17, s.board); for (int e : {-1, 1}) b.box(x + e * (w - .15) - .04, x + e * (w - .15) + .04, 0, .40, z - .14, z + .14, s.post); }
    void lantern(double x, double y, double z) { b.rod({x, y, z}, {x, y - .16, z}, .006, s.metal); b.drum(x, z, y - .20, y - .16, .085, .085, s.metal); b.put(Oval, {x, y - .29, z}, {.055, .08, .055}, Lamp); for (int i = 0; i < 4; ++i) { const double a = i * M_PI / 2 + .4; b.rod({x + .075 * std::cos(a), y - .18, z + .075 * std::sin(a)}, {x + .075 * std::cos(a), y - .39, z + .075 * std::sin(a)}, .005, s.metal); } b.drum(x, z, y - .41, y - .385, .085, .085, s.metal); }
    // The sign of a trade hangs across the street line: a body, not letters
    void sign(double x, double y) {
        const double z = -std::clamp(out * .6, .48, .75), c = y - .52; b.rod({x, y, .03}, {x, y, z - .42}, .02, s.metal); b.tube({x, y - .5, .0}, {x, y - .1, -.05}, {x, y - .02, z}, .013, s.metal); for (int e : {-1, 1}) b.rod({x, y, z + e * .24}, {x, y - .16, z + e * .24}, .007, s.metal); const int shape = l.culture % 3, ground = shape == 2 ? cloth_ : toned() ? int(Coat) : l.seed % 2 ? s.board : s.coat[l.seed % 4];
        if (shape == 0) { disc({x, c, z}, .37, .025, ground); disc({x, c, z}, .39, .012, s.metal); } else if (shape == 1) { b.box(x - .022, x + .022, c - .36, c + .36, z - .34, z + .34, ground); for (int e : {-1, 1}) b.box(x - .03, x + .03, c + e * .36 - .02, c + e * .36 + .02, z - .36, z + .36, s.metal); } else { b.box(x - .018, x + .018, c - .36, c + .36, z - .29, z + .29, ground); b.box(x - .03, x + .03, c - .42, c - .36, z - .33, z + .33, s.trim); }
        const bool dark = toned() ? bright(ground, l.house) < .22 : ground == Timber || ground == Bark || ground == Indigo || ground == Rust || ground == SheetSlate || ground == Coat || ground == SheetRed || ground == Copper; const int m = dark ? toned() ? int(Ceramic) : int(Bone) : int(Dark); const int what = l.kind == Tea ? 1 : l.kind == Workshop ? 2 + int(l.seed / 7 % 2) : l.kind == Inn ? 6 : l.kind == Store ? 7 : (l.seed / 7) % 3 == 0 ? 0 : (l.seed / 7) % 3 == 1 ? 4 : 5;
        for (int e : {-1, 1}) { const double q = x + e * .035; switch (what) {
            case 0: b.put(Oval, {q, c - .02, z}, {.03, .13, .24}, m); for (int i = -1; i < 2; ++i) b.rod({q + e * .03, c + .05, z + i * .1 - .03}, {q + e * .03, c - .06, z + i * .1 + .03}, .012, ground); break;      // a loaf
            case 1: b.put(Oval, {q, c - .06, z}, {.03, .16, .18}, m); b.rod({q, c - .02, z + .14}, {q, c + .12, z + .28}, .024, m); b.tube({q, c + .04, z - .16}, {q, c - .02, z - .36}, {q, c - .14, z - .14}, .018, m); b.put(Oval, {q, c + .13, z}, {.03, .035, .05}, m); break;      // a pot
            case 2: b.box(q - .02, q + .02, c - .27, c + .14, z - .025, z + .025, m); b.box(q - .03, q + .03, c + .10, c + .24, z - .17, z + .17, m); break;      // a hammer
            case 3: { Solid& w = b.put(Arch, {q, c, z}, {.25, .25, .02}, m); w.u = b.turn({0, 0, 1}); w.w = b.turn({1, 0, 0}); const double k[8] = {0, 0, .78, .78, 0, 0, 1, 1}; std::copy(k, k + 8, w.s); for (int i = 0; i < 3; ++i) { const double a = i * M_PI / 3; b.rod({q, c - .21 * std::sin(a), z - .21 * std::cos(a)}, {q, c + .21 * std::sin(a), z + .21 * std::cos(a)}, .018, m); } break; }      // a wheel
            case 4: b.put(Oval, {q, c, z - .04}, {.03, .10, .21}, m); { Solid& w = b.put(Box, {q, c, z + .2}, {.02, .075, .075}, m); w.v = b.turn(P{0, .7071, .7071}); w.w = w.u.cross(w.v); } break;      // a fish
            case 5: b.box(q - .02, q + .02, c - .2, c + .12, z - .13, z + .13, m); for (int k : {-1, 1}) b.rod({q, c + .08, z + k * .1}, {q, c - .08, z + k * .27}, .045, m); break;      // a coat
            case 6: b.put(Oval, {q, c, z}, {.03, .22, .22}, m); b.put(Oval, {q + e * .012, c + .05, z + .09}, {.035, .19, .19}, ground); break;      // a moon
            default: b.put(Oval, {q, c - .06, z}, {.03, .19, .17}, m); b.put(Oval, {q, c + .17, z}, {.03, .06, .07}, m); } }      // a sack
    }
    void disc(P c, double r, double t, int m) { Solid& q = b.put(Cylinder, c, {r, t, r}, m); q.v = b.turn({1, 0, 0}); q.u = b.turn({0, 1, 0}); q.w = q.u.cross(q.v); }
    void banner(double x, double y, double tall, int m) { b.rod({x, y, .03}, {x, y + .12, -.62}, .016, s.post); const int n = 5; for (int i = 0; i < n; ++i) { const double z = -.10 - .095 * i, o = (i % 2 ? .012 : -.012); b.box(x + o - .005, x + o + .005, y - tall - (i == 2 ? .16 : i % 4 ? .08 : 0), y + .03 + .018 * i, z - .098, z, i == 2 ? cloth2_ : m); } }
    void hoist(double x, double y) { b.box(x - .08, x + .08, y, y + .18, -std::min(1.25, out + .1), .06, s.post); b.rod({x, y - .55, .0}, {x, y, -.75}, .045, s.post); const double z = -std::min(1.1, out - .02); Solid& q = b.put(Cylinder, {x, y - .16, z}, {.11, .035, .11}, s.metal); q.v = b.turn({1, 0, 0}); q.u = b.turn({0, 1, 0}); q.w = q.u.cross(q.v); bool over = false; for (const Area& a : low) over |= a.x0 < x + .5 && a.x1 > x - .2; const double down = over ? y - 1.1 : std::max(2.6, y - 2.4); b.rod({x, y - .1, z - .1}, {x, down, z - .1}, .011, Wool); b.put(Oval, {x, down - .05, z - .1}, {.05, .08, .05}, s.metal); if (!over) b.rod({x + .02, y - .1, z + .1}, {x + .3, 1.1, -.04}, .011, Wool); }      // no rope before a window or a door
    void timber(double x0, double x1) { for (int j = 0; j < 4; ++j) for (int i = 0; i < 4 - j; ++i) { const double z = -.10 - .15 * i - .07 * j, y = .07 + .125 * j; Solid& q = b.put(Cylinder, {(x0 + x1) / 2 + d.of(-.08, .08), y, z}, {.068, (x1 - x0) / 2, .068}, d.odds(.5) ? Timber : Bark); q.v = b.turn({1, 0, 0}); q.u = b.turn({0, 1, 0}); q.w = q.u.cross(q.v); } }
    void wheel(double x, double r) { Solid& q = b.put(Arch, {x, r * .97, -.16}, {r, r, .03}, Timber); q.v = b.turn(P{0, 1, .22}.unit()); q.w = q.u.cross(q.v); const double k[8] = {0, 0, .84, .84, 0, 0, 1, 1}; std::copy(k, k + 8, q.s); const P c{x, r * .97, -.16}; for (int i = 0; i < 5; ++i) { const double a = i * M_PI / 5; const P e = P{std::cos(a), std::sin(a) * .976, std::sin(a) * .215} * (r * .86); b.rod(c - e, c + e, .018, Timber); } b.put(Oval, c, {.07, .07, .06}, Dark); }
    void anvil(double x, double z) { b.drum(x, z, 0, .5, .19, .19, Bark); b.box(x - .07, x + .07, .5, .62, z - .06, z + .06, Dark); b.box(x - .22, x + .16, .62, .72, z - .065, z + .065, Dark); b.put(Oval, {x + .2, .68, z}, {.12, .035, .045}, Dark); }
    void barrel(double x, double z, double y = 0) { b.drum(x, z, y, y + .72, .215, .215, Timber); b.drum(x, z, y + .14, y + .58, .245, .245, Timber); for (double q : {.10, .20, .50, .60}) b.ring(x, z, y + q, y + q + .035, .25, .25, .02, Dark); }
    void sack(double x, double z, double y = 0) { b.put(Oval, {x, y + .22, z}, {.23, .24, .19}, Wool); b.put(Oval, {x + d.of(-.03, .03), y + .47, z}, {.09, .07, .08}, Wool); }
    // Goods and things along the foot of the wall, never before a way in. what(x) puts one, takes `wide` metres
    template <class F> int along(double wide, int most, F what) { int n = 0; if (l.floor < .5) return 0; for (double x = -W + wide / 2 + .15 + d.of(0, .5); x < W - wide / 2 - .1 && n < most;) if (!wayIn(x, wide / 2 + .18) && !doorway(x, wide / 2) && clear(x - wide / 2, x + wide / 2, .1, .9)) { const P was = b.at; b.at.y += l.tilt * x; what(x); b.at = was; ++n; x += wide + d.of(.1, .7); } else x += .2; return n; }
    double ground() const { return std::max(l.base, 2.75); }        // 2.6 m stay free below cloths and beams (travel/walkable)        // over the heads and over the openings of the ground floor
    bool stands(double z) const { return l.floor + .05 >= z; }
    void posts(double y, double z, double gap, double r) { const int n = std::max(1, int(2 * W / gap + .5)); for (int i = 0; i <= n; ++i) { double x = -W + .14 + (2 * W - .28) * i / n; for (int k = 0; k < 14 && doorway(x, r); ++k) x += (i * 2 <= n ? -1 : 1) * .15; if (std::abs(x) > W - .1 || doorway(x, r)) continue; column(x, z, y, r); } }
    void column(double x, double z, double y, double r) { const P was = b.at; b.at.y += l.tilt * x; column_(x, z, y - l.tilt * x, r); b.at = was; }
    void column_(double x, double z, double y, double r) {
        const int c = l.culture; if (c == 1 || c == 7) { b.loft(-.3, .30, {x, z, r * 1.5, r * 1.5, .02}, {x, z, r * 1.35, r * 1.35, .02}, s.trim); b.loft(.30, y - .22, {x, z, r * 1.2, r * 1.2, .03}, {x, z, r, r, .03}, s.post); b.box(x - r * 1.5, x + r * 1.5, y - .22, y, z - r * 1.5, z + r * 1.5, s.trim); }
        else if (c == 4 || c == 6) { b.drum(x, z, -.3, .16, r * 1.7, r * 1.7, s.trim); b.ring(x, z, .16, .24, r * 1.4, r * 1.4, r * .5, s.trim); b.drum(x, z, .16, y - .2, r, r, s.post); b.flare(x, z, y - .34, y - .05, r, r * 1.9, r * 1.9, false, s.trim); b.box(x - r * 1.9, x + r * 1.9, y - .05, y, z - r * 1.9, z + r * 1.9, s.trim); }
        else { const double k = r * .75; b.box(x - k * 1.6, x + k * 1.6, -.3, .14, z - k * 1.6, z + k * 1.6, c == 3 || c == 8 ? int(Concrete) : int(Granite)); b.box(x - k, x + k, .14, y, z - k, z + k, s.post); for (int e : {-1, 1}) { b.rod({x, y - .5, z}, {x + e * .4, y - .02, z}, k * .5, s.post); } }
    }
    void cornice(double y) { const int n = std::max(4, int(2 * W / .42)); b.box(-W, W, y - .12, y, -.20, .03, s.trim); b.box(-W, W, y, y + .10, -.30, .03, s.trim); for (int i = 0; i < n; ++i) { const double x = -W + 2 * W * (i + .5) / n; b.box(x - .06, x + .06, y - .28, y - .12, -.17, .03, s.trim); } }
    // ---- a whole front
    // One plan for all units of a house, so that its storeys belong together: 0 one balcony, 1 a stack of them over each other, 2 a gallery along whole storeys, 3 screened bays in turn, 4 a small roof over every window
    void upper(double chance) {
        if (high.empty()) return; Dice h(uint64_t(l.house) * 6151u + 17); const bool built = h.of(0, 1) < chance; const int plan = int(h.of(0, 4.99)), odd = int(h.of(0, 1.99)); const bool shut = h.odds(.62), framed = h.odds(.6); const double deep = std::min(out, .95);
        std::vector<Area> v; for (const Area& a : high) if (a.y0 >= 2.2 && a.w() <= 4.6 && a.w() > .4 && a.y1 - a.y0 > .6) v.push_back(a); if (v.empty()) return; std::sort(v.begin(), v.end(), [](const Area& a, const Area& b_) { return a.y0 != b_.y0 ? a.y0 < b_.y0 : a.x0 < b_.x0; });
        std::vector<int> storey(v.size()), place(v.size()); int s_ = 0; for (size_t i = 0; i < v.size(); ++i) { if (i && v[i].y0 - v[i - 1].y0 > .8) ++s_; storey[i] = s_; } for (size_t i = 0; i < v.size(); ++i) for (size_t k = 0; k < v.size(); ++k) place[i] += storey[k] == storey[i] && v[k].x0 < v[i].x0;
        size_t best = 0; const auto worth = [&](const Area& a) { return a.w() - std::abs(a.x()) * .12 - (a.y0 > 6 ? .5 : 0); }; for (size_t i = 0; i < v.size(); ++i) if (worth(v[i]) > worth(v[best])) best = i;
        std::vector<char> done(v.size()); if (built && deep > .5) {
            if (plan == 2) for (int k = 0; k <= s_; ++k) { if (k % 2 != odd && s_ > 1) continue; double y = 1e9, top = 0; for (size_t i = 0; i < v.size(); ++i) if (storey[i] == k) { y = std::min(y, v[i].y0); top = std::max(top, v[i].y1); } y = std::max(2.9, y - .5); if (top - y < 1.4 || !clear(-W + .04, W - .04, y - .25, y + 1)) continue; balcony(-W + .04, W - .04, y, deep); if (k == s_ && clear(-W + .04, W - .04, top + .1, std::min(H, top + .6))) hood(-W + .04, W - .04, std::min(H, top + .6), deep * .9); for (size_t i = 0; i < v.size(); ++i) if (storey[i] == k) done[i] = 1; }
            else for (size_t i = 0; i < v.size(); ++i) { const Area& a = v[i]; const bool stack = std::abs(a.x() - v[best].x()) < .35; if (plan == 0 ? i != best : plan == 1 ? !stack : plan == 3 ? (storey[i] + place[i]) % 2 != odd : false) continue;
                if (plan == 3) { if (a.w() < 2.4 && a.y0 > 2.9 && clear(a.x0 - .3, a.x1 + .3, a.y0 - .45, std::min(H, a.y1 + .5))) { bay(a, std::min(deep, .62)); done[i] = 1; } continue; }
                if (plan == 4) { if (clear(a.x0 - .25, a.x1 + .25, a.y1 - .1, std::min(H, a.y1 + .4))) hood(a.x0 - .25, a.x1 + .25, std::min(H, a.y1 + .4), std::min(deep, .7)); continue; }
                const double y = std::max(2.9, a.y0 - .5), x0 = std::max(-W + .05, a.x0 - .55), x1 = std::min(W - .05, a.x1 + .55); if (y <= a.y0 + .1 && clear(x0, x1, y - .3, y + 1)) { balcony(x0, x1, y, deep); frame(a); done[i] = 1; if (h.odds(.35)) hood(a.x0 - .3, a.x1 + .3, std::min(H, a.y1 + .55), deep * .8); } } }
        for (size_t i = 0; i < v.size(); ++i) if (!done[i]) { if (framed) frame(v[i]); if (shut && !(built && plan == 4)) shutters(v[i]); }
    }
    // A wall without a door or window is no shop: a pile of timber or a bench and pots against it, or nothing. No stall: a cloth on poles before a blank wall belongs to nobody.
    void bare() { if (l.floor <= .5 || !d.odds(.6)) return; if (d.odds(.4)) along(1.9, 1, [&](double x) { timber(x - .9, x + .9); }); else sideThings(); }
    void sideThings() { if (d.odds(.5)) along(1.3, 1, [&](double x) { bench(x, -.24, .6); }); if (d.odds(.6)) along(.6, 2, [&](double x) { pot(x, -.24, 0, d.of(.13, .2), d.odds(.5) ? Tile_ : s.trim); }); }
    void make() {
        if (low.empty()) { bare(); upper(.75); return; }        // nothing to go in by: no awning, no shop face, no trade sign
        const double y = ground(), top = y + .55, deep = std::clamp(out, .4, 1.9); const auto pair = [&](double& x0, double& x1) { x0 = 1e9; x1 = -1e9; for (const Area& a : low) if (a.w() > .7) { x0 = std::min(x0, a.x0); x1 = std::max(x1, a.x1); } if (x1 < x0) { x0 = -1; x1 = 1; } x0 = std::max(-W + .1, x0 - .35); x1 = std::min(W - .1, x1 + .35); if (x1 - x0 < 2.2) { const double m = (x0 + x1) / 2; x0 = std::max(-W + .1, m - 1.1); x1 = std::min(W - .1, m + 1.1); } };
        double x0, x1; pair(x0, x1); const bool room = clear(x0, x1, y + .05, top + .02); const double hang = std::min(top, 3.7); const auto signAt = [&](double yy) { for (double x : {x1 + .15, x0 - .15, W - .3, -W + .3}) if (clear(x - .1, x + .1, yy - .7, yy + .1, true)) { sign(x, yy); return; } };
        // what the wall is faced with: by purpose, never needed, about two houses of three
        { const int m = s.coat[l.seed % 4], other = s.coat[l.house / 3 % 4]; const double q = d.of(0, 1); Dice h(uint64_t(l.house) * 7919u + 3); const double u = h.of(0, 1); const bool frame_ = l.culture == 2 || l.culture == 5 || l.culture == 8;
            if (l.kind == Shop || l.kind == Tea || (l.kind == Workshop && q < .6) || (l.kind == Store && q < .5) || (l.kind == Home && q < .4)) face(.0, top + .02, m); if (u < .9 && H > top + 1.5) { face(top + .12, H, frame_ && u < .4 ? s.coat[1] : other); if (frame_ && u < .4) timbered(top + .14, H); } if (u < .9 || l.kind == Shop || l.kind == Tea) b.box(-W, W, top + .02, top + .12, -.08, .01, s.trim); }
        switch (l.kind) {
        case Shop: if (room) hood(x0, x1, top, deep); signAt(hang + .1); along(1.0, 2 + int(l.seed % 3), [&](double x) { const double w = .42; b.box(x - w - .05, x + w + .05, .52, .57, -.56, -.06, s.board); for (int e : {-1, 1}) for (double z : {-.52, -.12}) b.box(x + e * w - .025, x + e * w + .025, 0, .52, z - .025, z + .025, s.post); crate(x, -.31, .57, w - .04); if (d.odds(.6)) crate(x, -.31, .04, w - .08); }); upper(.75); break;
        case Workshop: if (room && deep > .9 && stands(deep)) { posts(top - .5, -deep + .12, 2.6, .10); b.box(-W + .05, W - .05, top - .5, top - .32, -deep + .04, -deep + .20, s.post); lean(-W, W, top + .1, 0, top - .28, -deep - .12, .05, l.culture == 5 ? int(Timber) : s.roof); for (int i = 0, n = std::max(3, int(2 * W / .8)); i <= n; ++i) { const double x = -W + .06 + (2 * W - .12) * i / n; lean(x - .04, x + .04, top + .03, 0, top - .34, -deep - .05, .09, s.post); } } else if (room) hood(x0, x1, top, deep);
            along(1.9, 1, [&](double x) { timber(x - .9, x + .9); }); along(.9, 1, [&](double x) { l.seed % 2 ? wheel(x, .42) : anvil(x, -.4); }); along(.55, 2, [&](double x) { barrel(x, -.3); }); if (H > 5.5) hoist(clear(-W + .4, -W + .8, H - 1.4, H - .6, true) ? -W + .6 : W - .6, H - .9); signAt(hang); upper(.75); break;
        case Tea: if (room && deep > .85 && stands(deep)) { posts(top - .42, -deep + .10, 2.3, .075); b.box(-W + .05, W - .05, top - .42, top - .28, -deep + .04, -deep + .16, s.post); const double keep = out; hood(-W + .05, W - .05, top, deep + .1); (void)keep; const int n = std::max(2, int(2 * W / 2.3)); for (int i = 0; i < n; ++i) { const double x = -W + 2 * W * (i + .5) / n; if (i % 2 == 0) lantern(x, top - .43, -deep + .10); if (!wayIn(x, .9) && d.odds(.6)) { for (int k = 0; k < 7; ++k) b.box(x - .55 + .18 * k, x - .53 + .18 * k, .1, 1.05, -deep + .09, -deep + .11, s.board); for (double q : {.1, .55, 1.02}) b.box(x - .62, x + .62, q, q + .035, -deep + .085, -deep + .115, s.post); } } } else if (room) hood(x0, x1, top, deep);
            along(1.5, 3, [&](double x) { bench(x, -.24, .62); if (deep > 1.0) { b.drum(x, -.74, .0, .44, .05, .05, s.post); b.drum(x, -.74, .44, .48, .27, .27, s.board); pot(x + .06, -.72, .48, .06, Ceramic); for (int i = 0; i < 2; ++i) b.drum(x - .12 + .08 * i, -.78 + .12 * i, .48, .53, .028, .028, Bone); } }); signAt(hang + .2); upper(.75); break;
        case Hall: { const double up = std::min(H - .35, std::max(y + 1.6, H * .92)); if (deep > .7 && room && stands(deep)) { posts(top + .1, -deep + .22, 2.4, .17); b.box(-W, W, top + .1, top + .42, -deep, .03, s.trim); b.box(-W - .0, W, top + .42, top + .54, -deep - .12, .03, s.post); if (H - top > 2.4) { rail(-W + .08, W - .08, top + .54, -deep + .08, true); } }
            const int n = std::max(2, int(2 * W / 2.6)); for (int i = 0; i <= n; ++i) { const double x = -W + .17 + (2 * W - .34) * i / n; if (!clear(x - .16, x + .16, .1, up, true)) continue; b.box(x - .16, x + .16, 0, up, -.12, .02, s.trim); b.box(x - .22, x + .22, up - .22, up, -.17, .02, s.post); b.box(x - .22, x + .22, 0, .5, -.17, .02, s.post); if (up - top > 2.6 && i % 2) banner(x, up - .6, std::min(2.4, up - top - 1.1), cloth_); } cornice(up + .12); for (const Area& a : high) if (a.w() < 3) frame(a); break; }
        case Inn: { const double g = std::max(2.75, y + .32); if (clear(-W + .1, W - .1, g - .2, g + 1.05) && deep > .7) { if (stands(deep)) posts(g - .17, -deep + .08, 2.7, .08); floor(-W + .06, W - .06, g, deep); rail(-W + .06, W - .06, g, -deep + .05, true); if (H - g > 2.9) { double t = g + 2.45; for (const Area& a : high) if (a.y0 < g + 2) t = std::max(t, a.y1 + .3); if (clear(-W + .1, W - .1, t - .1, t + .3)) { for (int i = 0, n = std::max(1, int(2 * W / 2.7 + .5)); i <= n; ++i) { const double x = -W + .14 + (2 * W - .28) * i / n; b.box(x - .04, x + .04, g, t - .35, -deep + .04, -deep + .12, s.post); } hood(-W + .02, W - .02, t + .15, deep + .12); } } for (int i = 0; i < 2; ++i) lantern(i ? W - .5 : -W + .5, g - .18, -deep * .6); } else { if (room) hood(x0, x1, top, deep); upper(.75); } for (const Area& a : high) if (a.y0 > g + 2.6 && a.w() < 3) { frame(a); shutters(a); } sideThings(); signAt(hang); break; }
        case Store: if (H > 5) hoist(high.empty() ? 0 : high[l.seed % high.size()].x(), H - .8); if (room) hood(x0, x1, top, std::min(deep, .9)); along(.75, 3, [&](double x) { if (d.odds(.5)) { sack(x - .17, -.24); sack(x + .22, -.27); if (d.odds(.5)) sack(x, -.25, .40); } else { barrel(x, -.29); if (d.odds(.4)) barrel(x + .02, -.29, .72); } }); upper(.75); break;
        default: if (room && d.odds(.7)) { const Area* door = nullptr; for (const Area& a : low) if (a.y0 < .45 && (!door || a.w() < door->w())) door = &a; if (door) { const double w = std::min(door->w() / 2 + .35, 1.5); hood(std::max(-W, door->x() - w), std::min(W, door->x() + w), std::min(top, door->y1 + .5), std::min(deep, .8)); } } for (const Area& a : low) if (a.y0 > .45 && a.w() < 2) { frame(a); shutters(a); } sideThings(); upper(.75);
        }
    }
};
// Everything of one file, one stored part per line. Without PERI_CIV_FRONTS nothing is made and nothing is drawn differently.
inline int put(HouseKit& kit, std::vector<Copy>& to) {
    const char* name = std::getenv("PERI_CIV_FRONTS"); if (!name || !*name || (*name == '0' && !name[1])) return 0; std::FILE* f = std::fopen(name, "r"); if (!f) { std::fprintf(stderr, "fronts: cannot open %s\n", name); std::exit(9); }
    static char t[65536]; int n = 0; size_t solids = 0; std::unordered_map<std::string, int> known; while (std::fgets(t, sizeof t, f)) { if (*t == '#' || *t == '\n') continue; Line l; int used = 0, many = 0; if (std::sscanf(t, "%lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %u %d %d %u %d%n", &l.at.x, &l.at.y, &l.at.z, &l.spin, &l.W, &l.H, &l.out, &l.floor, &l.tilt, &l.base, &l.house, &l.kind, &l.culture, &l.seed, &many, &used) != 15) { std::fprintf(stderr, "fronts: bad line %s", t); std::exit(9); }
        l.deck = l.kind > 9; l.kind %= 10; const char* p = t + used; for (int i = 0; i < many; ++i) { Area a; int k = 0; if (std::sscanf(p, "%d %lf %lf %lf %lf%n", &a.type, &a.x0, &a.x1, &a.y0, &a.y1, &k) != 5) break; p += k; l.on.push_back(a); }
        // equal fronts on the decks are one stored part
        std::string same; if (l.deck) { const char* s_ = t; for (int k = 0; k < 4 && s_; ++k) { s_ = std::strchr(s_, ' '); if (s_) ++s_; } if (s_) same = s_; } int part = -1; if (!same.empty()) { const auto had = known.find(same); if (had != known.end()) part = had->second; }
        if (part < 0) { Front q(l); q.make(); Part made = q.b.take(); if (made.solid.empty()) continue; solids += made.solid.size(); part = kit.lib.f.add(std::move(made)); if (!same.empty()) known.emplace(same, part); } Copy c; c.part = part; const double k = cos_(l.spin), s = sin_(l.spin); c.at = l.at; c.u = {k, 0, -s}; c.v = {0, 1, 0}; c.w = {s, 0, k}; c.sx = c.sy = c.sz = 1; c.seed = l.seed; c.house = toned() ? l.house : 0x20000000u | (l.seed * 2u + 1u); to.push_back(c); ++n; }
    std::fclose(f); std::fprintf(stderr, "fronts: %d fronts, %zu bodies, %zu different ones on the decks\n", n, solids, known.size()); return n;
}
}
