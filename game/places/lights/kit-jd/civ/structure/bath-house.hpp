// The public bath of the gorge city, on lot 14967 of plan b10i-gorge1 (32 x 24 m, its own square before the door). `piece bath x y z spin 1 SEED`.
// Own axes: middle of the lot = 0, floor = 0, front (door, square) at z = -12, hill at z = +12, x right. Everything is a body; every lamp is a thing one can see.
//   front row  z -12 .. -5.2   changing room (x < -3.4), entrance with the desk, tea room (x > 3.4)
//   middle     z -5.2 .. 12    the great pool under a dome: ring of windows and a round lantern give the light from above
//   x < -8.8                   hot room and boiler, joined to the tower (lot 14968) which is chimney and water tower
//   x > 8.8                    wash room with tubs and tap wall
// How it stands: masonry walls .7 to .9 m, dome on a square slab ring carried by eight piers. Cold town (yearly mean 1.7 degrees): double doors with a curtain, small windows to the hill, warm masonry benches.
#pragma once
#include "sure.hpp"
#include "bodies.hpp"
#include "civ-glass.hpp"
#include "house_at.hpp"
#include <cstdio>
#include <cstdlib>
namespace civ {
struct BathHouse {
    Kit k; Dice d; bool dark; int lamps = 0;
    BathHouse(unsigned seed, bool dark_) : d(seed), dark(dark_) {}
    static constexpr double F = -12, B = 12, W = 16, IN = -5.2, H = 5.2, TOP = 7.4;       // front, back, half width, line between front row and halls, height of the low rooms, springing of the dome

    void pane(double x0, double x1, double y0, double y1, double z0, double z1) { k.box(x0, x1, y0, y1, z0, z1, Pane); k.all.back().s[7] = glass::MARK; }
    void lamp(double x, double y, double z, double top, double r = .075, double shade = .24) {      // hanging: rod, shade, bulb; it burns when it is dark
        k.drum(x, z, y + r + .06, top, .012, .012, Dark); k.drum(x, z, y + r + .02, y + r + .05, shade, shade, Copper); k.put(Oval, {x, y, z}, {r, r, r}, dark ? int(Lamp) : int(Ceramic)); ++lamps;
    }
    void wallLamp(double x, double y, double z, double nx, double nz) { k.put(Box, {x + nx * .02, y, z + nz * .02}, {.05 + .0 * nz, .07, .05}, Bronze); k.rod({x, y, z}, {x + nx * .18, y + .05, z + nz * .18}, .012, Bronze); k.put(Oval, {x + nx * .2, y + .13, z + nz * .2}, {.06, .06, .06}, dark ? int(Lamp) : int(Ceramic)); ++lamps; }
    // a wall along x (or z) with openings {from, to, sill, head, kind}: 0 open, 1 clear window with frame
    struct Gap { double a, b, y0, y1; int kind; };
    void wall(bool alongX, double at, double thick, double a, double b, double y0, double y1, int mat, std::vector<Gap> gaps) {
        const auto put = [&](double p, double q, double lo, double hi, double t0, double t1, int m) { if (alongX) k.box(p, q, lo, hi, at + t0, at + t1, m); else k.box(at + t0, at + t1, lo, hi, p, q, m); }; const double t = thick / 2;
        std::sort(gaps.begin(), gaps.end(), [](const Gap& p, const Gap& q) { return p.a < q.a; }); double from = a;
        for (const Gap& g : gaps) { put(from, g.a, y0, y1, -t, t, mat); put(g.a, g.b, y0, g.y0, -t, t, mat); put(g.a, g.b, g.y1, y1, -t, t, mat); from = g.b;
            put(g.a - .12, g.b + .12, g.y1, g.y1 + .22, -t - .03, t + .03, Granite); if (g.y0 > y0 + .1) put(g.a - .1, g.b + .1, g.y0 - .09, g.y0, -t - .06, t + .06, Granite);
            if (g.kind == 1) { if (alongX) pane(g.a, g.b, g.y0, g.y1, at - .008, at + .008); else pane(at - .008, at + .008, g.y0, g.y1, g.a, g.b); for (double e : {g.a, g.b}) put(e - .04, e + .04, g.y0, g.y1, -.05, .05, Timber); put(g.a, g.b, g.y0, g.y0 + .06, -.05, .05, Timber); put(g.a, g.b, g.y1 - .06, g.y1, -.05, .05, Timber); const int n = std::max(1, int((g.b - g.a) / .75)); for (int i = 1; i < n; ++i) { const double u = g.a + (g.b - g.a) * i / n; put(u - .02, u + .02, g.y0, g.y1, -.03, .03, Timber); } if (g.y1 - g.y0 > 1.5) put(g.a, g.b, g.y0 + (g.y1 - g.y0) * .68 - .02, g.y0 + (g.y1 - g.y0) * .68 + .02, -.03, .03, Timber); } }
        put(from, b, y0, y1, -t, t, mat);
    }
    // tiles: single ones, a few newer, a few gone; plane at x or z = at, facing n
    void tiles(bool alongX, double at, double n, double a, double b, double y0, double y1, int one, int two, std::vector<Gap> gaps = {}) {
        const double g = .30; const int I = int((b - a) / g), J = int((y1 - y0) / g); const double gx = (b - a) / I, gy = (y1 - y0) / J;
        for (int i = 0; i < I; ++i) for (int j = 0; j < J; ++j) { const double p = a + i * gx, q = y0 + j * gy; bool hole = false; for (const Gap& w : gaps) hole |= p < w.b + .13 && p + gx > w.a - .13 && q < w.y1 + .23 && q + gy > w.y0 - .1; const double r = d.of(0, 1); if (hole || r < .012) continue; const bool band = j == J - 1 || j == J - 4 || (i + j) % 7 == 0; const int m = r > .97 ? int(Bone) : band ? two : one; const double t = .010 + .003 * r;
            if (alongX) k.box(p + .004, p + gx - .004, q + .004, q + gy - .004, n > 0 ? at : at - t, n > 0 ? at + t : at, m); else k.box(n > 0 ? at : at - t, n > 0 ? at + t : at, q + .004, q + gy - .004, p + .004, p + gx - .004, m); }
    }
    void floorSlabs(double x0, double x1, double z0, double z1, double y, double g, int one, int two) { const int I = std::max(1, int((x1 - x0) / g)), J = std::max(1, int((z1 - z0) / g)); const double a = (x1 - x0) / I, b = (z1 - z0) / J; for (int i = 0; i < I; ++i) for (int j = 0; j < J; ++j) { const double worn_ = d.of(0, .003); const bool other_ = (i + j) % 2 && d.odds(.92); k.box(x0 + i * a + .003, x0 + (i + 1) * a - .003, y - .05, y - worn_, z0 + j * b + .003, z0 + (j + 1) * b - .003, other_ ? two : one); } }

    // ---- traces of people
    void towel(double x, double y, double z, bool alongX, int mat) { const int n = 5; for (int i = 0; i < n; ++i) { const double u = (i - 2) * .075, o = i % 2 ? .012 : -.012, l = .30 + .02 * (i % 3); if (alongX) k.drum(x + u, z + o, y - 2 * l, y, .042, .018, mat); else k.drum(x + o, z + u, y - 2 * l, y, .018, .042, mat); } }
    void clogs(double x, double y, double z, double turn) { for (int e : {-1, 1}) { k.put(Box, {x + e * .06, y + .025, z}, {.042, .018, .12}, Timber, turn); k.put(Box, {x + e * .06, y + .06, z - .03}, {.044, .022, .03}, Bark, turn); } }
    void bucket(double x, double y, double z) { const double r = .15; k.drum(x, z, y, y + .26, r, r, Timber); for (double q : {.05, .2}) k.drum(x, z, y + q, y + q + .02, r + .006, r + .006, Dark); k.drum(x, z, y + .26, y + .262, r - .02, r - .02, Dark); k.tube({x - r, y + .25, z}, {x, y + .62, z}, {x + r, y + .25, z}, .008, Dark); }
    void stool(double x, double y, double z) { k.box(x - .19, x + .19, y + .27, y + .31, z - .14, z + .14, Timber); for (int a : {-1, 1}) for (int b : {-1, 1}) k.box(x + a * .15 - .02, x + a * .15 + .02, y, y + .27, z + b * .10 - .02, z + b * .10 + .02, Timber); }
    void bench(double x0, double x1, double y, double z0, double z1, int mat) { const int n = 4; for (int i = 0; i < n; ++i) k.box(x0, x1, y + .42, y + .455, z0 + (z1 - z0) * i / n + .006, z0 + (z1 - z0) * (i + 1) / n - .006, mat); const int legs = std::max(2, int((x1 - x0) / 1.4) + 1); for (int i = 0; i < legs; ++i) { const double x = x0 + .1 + (x1 - x0 - .2) * i / (legs - 1); k.box(x - .03, x + .03, y, y + .42, z0 + .03, z1 - .03, mat); } }
    void bather(double x, double y, double z) { const double w = d.of(.12, .17); k.box(x - w, x + w, y, y + .05, z - .12, z + .12, d.odds(.5) ? int(Wool) : int(Indigo)); k.box(x - w * .9, x + w * .9, y + .05, y + .09, z - .11, z + .11, d.odds(.5) ? int(Saffron) : int(Olive)); if (d.odds(.5)) k.put(Oval, {x, y + .13, z}, {.10, .05, .09}, d.odds(.5) ? int(Coat) : int(Wool)); }      // a folded heap of clothes with a cap on it

    void shell() {
        const double t = .4; k.box(-W, W, -3.2, -.05, F, B, Granite);      // plinth down to firm ground: the land falls by 1 m along the front
        // the pool is cut out of the plinth by building the floor round it: see pool()
        k.all.pop_back(); const double px = 5.4, pz0 = -.9, pz1 = 7.9; for (auto q : {std::array<double, 4>{-W, -px, F, B}, {px, W, F, B}, {-px, px, F, pz0}, {-px, px, pz1, B}}) k.box(q[0], q[1], -3.2, -.05, q[2], q[3], Granite); k.box(-px, px, -3.2, -1.45, pz0, pz1, Granite);
        // front: door in the middle, tall windows left and right towards the sun
        std::vector<Gap> front{{-1.5, 1.5, 0, 3.3, 0}}; for (double x : {-13.6, -10.6, -7.6}) front.push_back({x, x + 1.7, 1.7, 3.9, 1}); for (double x : {4.6, 7.8, 11.0}) front.push_back({x, x + 2.2, .75, 3.7, 1}); wall(true, F + t, 2 * t, -W, W, -.05, H + .5, Ashlar, front);
        wall(true, B - t, 2 * t, -W, W, -.05, H + .5, Ashlar, {{-13.4, -12.2, 3.6, 4.5, 1}, {11.8, 13.0, 3.6, 4.5, 1}});
        wall(false, -W + t, 2 * t, F + 2 * t, B - 2 * t, -.05, H + .5, Ashlar, {}); wall(false, W - t, 2 * t, F + 2 * t, B - 2 * t, -.05, H + .5, Ashlar, {{-10, -8.2, .9, 3.6, 1}, {-1.5, .1, 2.4, 4.1, 1}, {3.4, 5.0, 2.4, 4.1, 1}});
        // between front row and halls; the way in lies in the middle, so one sees the water from the door
        wall(true, IN, .6, -W + .8, W - .8, 0, H, Lime, {{-1.7, 1.7, 0, 3.4, 0}, {-12.6, -11.4, 0, 2.3, 0}});
        for (double x : {-3.4, 3.4}) wall(false, x, .4, F + .8, IN - .3, 0, H, Lime, {{-9.6, -8.2, 0, 2.5, 0}});
        for (double x : {-8.8, 8.8}) wall(false, x, .7, IN + .3, B - .8, 0, TOP, Lime, {{-3.6, -2.3, 0, 2.5, 0}, {8.2, 9.5, 0, 2.5, 0}});
        wall(true, IN, .6, -8.8, 8.8, H, TOP, Lime, {}); wall(true, B - .4, .8, -9.15, 9.15, H + .5, TOP, Ashlar, {});
        // low roofs: beams, boards, turf-brown gravel, parapet
        const auto roof = [&](double x0, double x1, double z0, double z1) { k.box(x0, x1, H, H + .12, z0, z1, Timber); for (double x = x0 + .5; x < x1 - .2; x += 1.1) k.box(x - .09, x + .09, H - .26, H, z0, z1, Bark); k.box(x0, x1, H + .12, H + .34, z0, z1, Slab); }; roof(-W + .8, W - .8, F + .8, IN - .3); roof(-W + .8, -9.15, IN + .3, B - .8); roof(9.15, W - .8, IN + .3, B - .8);
        for (double z : {F + .15, B - .15}) k.box(-W, W, H + .5, H + .95, z - .15, z + .15, Granite); for (double x : {-W + .15, W - .15}) k.box(x - .15, x + .15, H + .5, H + .95, F + .3, B - .3, Granite);
        k.box(-W - .1, W + .1, H + .95, H + 1.05, F - .1, F + .42, Granite);
        // porch: two columns, a slab, two steps' width of level stone; doors stand open against the reveals
        for (int e : {-1, 1}) { k.drum(e * 2.3, F - 1.7, 0, .3, .34, .34, Granite); k.drum(e * 2.3, F - 1.7, .3, 3.5, .23, .23, Granite); k.drum(e * 2.3, F - 1.7, 3.5, 3.75, .36, .36, Granite); k.box(e * 2.05 - .55, e * 2.05 + .55, .04, 3.2, F - .11, F - .03, Bark); for (double y : {.5, 1.6, 2.7}) k.box(e * 2.05 - .55, e * 2.05 + .55, y, y + .09, F - .14, F - .11, Dark); k.put(Oval, {e * 1.62, 1.1, F - .17}, {.03, .09, .03}, Bronze); wallLamp(e * 2.85, 2.5, F, 0, -1); }
        k.box(-3, 3, 3.75, 4.05, F - 2.2, F, Granite); k.box(-3.1, 3.1, 4.05, 4.14, F - 2.3, F, Copper); k.box(-3.2, 3.2, -1.6, -.0, F - 2.4, F, Granite);
        // the sign, understood without words: a bowl with three waves of steam in copper
        k.put(Oval, {0, 4.75, F - .06}, {.55, .16, .06}, Copper); k.box(-.58, .58, 4.78, 4.86, F - .12, F - .01, Copper); for (int i : {-1, 0, 1}) { k.tube({i * .26, 4.95, F - .06}, {i * .26 + .22, 5.1, F - .06}, {i * .26, 5.25, F - .06}, .025, Copper); k.tube({i * .26, 5.25, F - .06}, {i * .26 - .22, 5.4, F - .06}, {i * .26, 5.55, F - .06}, .025, Copper); }
    }
    void dome() {
        const double cz = 3.3, R = 7.7;      // hall: x -8.45 .. 8.45, z -4.9 .. 11.2, 16.9 x 16.1 m
        { Solid& s = k.put(Arch, {0, TOP + .35, cz}, {9.1, 8.5, .35}, Lime); s.v = {0, 0, 1}; s.w = {0, 1, 0}; s.s[2] = R / 9.1; s.s[3] = R / 8.5; }      // square slab with the round hole
        for (int i = 0; i < 8; ++i) { const double a = M_PI * (i + .5) / 4, x = sure::cos(a) * (R + .15), z = cz + sure::sin(a) * (R - .1); const double px = std::clamp(x, -8.1, 8.1), pz = std::clamp(z, -4.55, 10.85); k.drum(px, pz, 0, .35, .46, .46, Granite); k.drum(px, pz, .35, TOP - .5, .33, .33, Granite); k.loft(TOP - .5, TOP, {px, pz, .33, .33, .1}, {px, pz, .62, .62, .1}, Granite); }
        // ring of 16 windows between short piers
        const double y0 = TOP + .7, y1 = y0 + 1.7; const int n = 16; for (int i = 0; i < n; ++i) { const double a = 2 * M_PI * (i + .5) / n, b = 2 * M_PI * i / n; k.put(Box, {sure::cos(a) * (R + .25), (y0 + y1) / 2, cz + sure::sin(a) * (R + .25)}, {.28, (y1 - y0) / 2, .52}, Ashlar, -a); const double half = (R + .2) * M_PI / n - .5; k.put(Box, {sure::cos(b) * (R + .2), (y0 + y1) / 2, cz + sure::sin(b) * (R + .2)}, {.008, (y1 - y0) / 2, half}, Pane, -b).s[7] = glass::MARK; for (int e : {-1, 0, 1}) k.put(Box, {sure::cos(b) * (R + .2) - sure::sin(b) * e * half * .5, (y0 + y1) / 2, cz + sure::sin(b) * (R + .2) + sure::cos(b) * e * half * .5}, {.025, (y1 - y0) / 2, .018}, Dark, -b); }
        k.ring(0, cz, y1, y1 + .35, R + .6, R + .6, .75, Granite); k.ring(0, cz, y0 - .06, y0 + .04, R + .62, R + .62, .72, Granite);
        // dome with a round eye, lantern over it; ribs in copper outside, painted plaster inside
        const double s0 = y1 + .35, rise = 4.6, eye = 1.7, top = s0 + rise * std::sqrt(1 - eye * eye / (R * R)); k.dome(0, cz, s0, top, R + .3, rise + .3, .3, Copper); k.dome(0, cz, s0, top - .02, R, rise, .05, Sage);
        k.ring(0, cz, top - .25, top + .15, eye + .3, eye + .3, .3, Granite); for (int i = 0; i < 12; ++i) { const double a = 2 * M_PI * i / 12, b = 2 * M_PI * (i + .5) / 12; k.drum(sure::cos(a) * (eye + .1), cz + sure::sin(a) * (eye + .1), top + .15, top + 1.25, .05, .05, Dark); k.put(Box, {sure::cos(b) * (eye + .1), top + .7, cz + sure::sin(b) * (eye + .1)}, {.006, .55, .42}, Pane, -b).s[7] = glass::MARK; }
        k.ring(0, cz, top + 1.25, top + 1.37, eye + .3, eye + .3, .4, Copper); k.dome(0, cz, top + 1.37, top + 2.1, eye + .3, .8, .06, Copper); k.put(Oval, {0, top + 2.3, cz}, {.16, .28, .16}, Bronze);
        for (int i = 0; i < 16; ++i) { const double a = 2 * M_PI * i / 16; P last; for (int j = 0; j <= 5; ++j) { const double h = j / 5. * .93, r = (R - .03) * std::sqrt(1 - h * h); const P p{sure::cos(a) * r, s0 + rise * h - .02, cz + sure::sin(a) * r}; if (j) k.rod(last, p, .035, Bronze); last = p; } }      // ribs one sees from the water
        // four lamps on long rods from the ring, and lamps on the piers
        for (int i = 0; i < 4; ++i) { const double a = M_PI * (i + .5) / 2, x = sure::cos(a) * 5.4, z = cz + sure::sin(a) * 5.4; lamp(x, 4.2, z, s0 + rise * std::sqrt(1 - 5.4 * 5.4 / (R * R)), .11, .38); }
        for (double z : {-1., 3.3, 7.6}) for (int e : {-1, 1}) wallLamp(e * 8.42, 2.3, z, -e, 0);
    }
    void pool() {
        const double x = 5.4, z0 = -.9, z1 = 7.9, deep = 1.4; floorSlabs(-8.45, -x - .45, -4.9, 11.2, 0, .62, Granite, Slab); floorSlabs(x + .45, 8.45, -4.9, 11.2, 0, .62, Granite, Slab); floorSlabs(-x - .45, x + .45, -4.9, z0 - .45, 0, .62, Granite, Slab); floorSlabs(-x - .45, x + .45, z1 + .45, 11.2, 0, .62, Granite, Slab);
        for (int e : {-1, 1}) { const int n = 9; for (int i = 0; i < n; ++i) { const double a = z0 - .45 + (z1 - z0 + .9) * i / n, b = z0 - .45 + (z1 - z0 + .9) * (i + 1) / n; k.box(e > 0 ? x : -x - .45, e > 0 ? x + .45 : -x, -.12, .06, a + .004, b - .004, Lime); } const int m = 11; for (int i = 0; i < m; ++i) { const double a = -x + 2 * x * i / m, b = -x + 2 * x * (i + 1) / m; k.box(a + .004, b - .004, -.12, .06, e > 0 ? z1 : z0 - .45, e > 0 ? z1 + .45 : z0, Lime); } }
        tiles(false, -x, 1, z0, z1, -deep, -.12, Indigo, Ceramic); tiles(false, x, -1, z0, z1, -deep, -.12, Indigo, Ceramic); tiles(true, z0, 1, -x, x, -deep, -.12, Indigo, Ceramic); tiles(true, z1, -1, -x, x, -deep, -.12, Indigo, Ceramic); floorSlabs(-x, x, z0, z1, -deep, .45, Sage, Ceramic);
        for (int i = 0; i < 4; ++i) k.box(-1.6, 1.6, -deep, -.35 - .27 * i, z0 + .34 * i, z0 + .34 * (i + 1), Lime);      // steps into the water, and a seat of stone all round
        for (int e : {-1, 1}) k.box(e > 0 ? x - .45 : -x, e > 0 ? x : -x + .45, -deep, -.62, z0 + 1.4, z1, Lime); k.box(-x + .45, x - .45, -deep, -.62, z1 - .45, z1, Lime);
        k.box(-x, x, -.30, -.16, z0, z1, Pane);      // water: a thick Pane body
        for (int e : {-1, 1}) k.pipe({{e * 1.75, 0, z0 - .3}, {e * 1.75, .92, z0 - .3}, {e * 1.75, .92, z0 + .9}, {e * 1.75, -.9, z0 + 1.35}}, .022, Bronze, .14);
        k.box(-1.1, 1.1, .0, 1.25, 10.7, 11.2, Lime); k.box(-1.25, 1.25, 1.25, 1.35, 10.6, 11.2, Granite); for (int i : {-1, 0, 1}) { k.put(Oval, {i * .7, .95, 10.66}, {.13, .13, .08}, Bronze); k.pipe({{i * .7, .95, 10.6}, {i * .7, .92, 10.35}, {i * .7, .7, 10.3}}, .028, Bronze, .1); } k.box(-1.2, 1.2, 0, .12, 9.9, 10.7, Granite); k.box(-1.2, 1.2, .12, .42, 9.9, 10.0, Granite);      // hot spring wall with three spouts and a basin
        k.box(-1.1, 1.1, .12, .34, 10.0, 10.7, Pane);
        tiles(true, IN + .3, 1, -8.4, 8.4, .03, 2.13, Olive, Ceramic, {{-1.7, 1.7, 0, 3.4, 0}}); tiles(true, B - .8, -1, -8.4, 8.4, .03, 2.13, Olive, Ceramic); for (int e : {-1, 1}) tiles(false, e * 8.45, -e, -4.85, 11.15, .03, 2.13, Olive, Ceramic, {{-3.6, -2.3, 0, 2.5, 0}, {8.2, 9.5, 0, 2.5, 0}});
        // left behind by people: towels on hooks, clogs in pairs where one steps in, buckets, a wet way to the door
        for (int e : {-1, 1}) { k.box(e * 8.40 - .02, e * 8.40 + .02, 1.76, 1.84, -1.6, 7.6, Bark); for (double z = -1.4; z < 7.5; z += .42) { k.rod({e * 8.38, 1.8, z}, {e * 8.26, 1.83, z}, .010, Bronze); if (d.odds(.45)) { static const int T[6] = {Wool, Indigo, Saffron, Bone, Coat, Olive}; towel(e * 8.27, 1.8, z, false, T[int(d.of(0, 6))]); } } }
        for (int i = 0; i < 9; ++i) { const double x_ = d.of(-.05, .05), z_ = d.of(-.08, .08), t_ = d.of(-.35, .35); clogs(-4.6 + i * .42 + (i > 4 ? 5 : 0) + x_, 0, -1.65 + z_, t_); } for (double z : {.2, 2.6, 6.8}) { bucket(-6.6 + d.of(-.3, .3), 0, z); stool(7.1 + d.of(-.3, .3), 0, z + .6); } for (int e : {-1, 1}) { bench(e * 6.9 - .9, e * 6.9 + .9, 0, 9.9, 10.35, Timber); bather(e * 6.9 + .4, .455, 10.1); }
    }
    void entrance() {
        floorSlabs(-3.2, 3.2, F, IN + .3, 0, .8, Slab, Granite); k.box(-1.45, 1.45, 0, .02, F + 1.1, F + 2.5, Wool);
        k.rod({-1.7, 3.15, F + .95}, {1.7, 3.15, F + .95}, .02, Bronze); for (int e : {-1, 1}) for (int i = 0; i < 6; ++i) k.drum(e * (1.62 - i * .1), F + .95 + (i % 2 ? .03 : -.03), .06, 3.13, .06, .035, i % 3 == 1 ? int(Saffron) : int(Coat));      // draught curtain, pushed aside
        // desk on the right with the till, towels in a rack, a board of tokens
        k.box(1.5, 3.0, 0, 1.0, -8.0, -7.4, Bark); k.box(1.42, 3.08, 1.0, 1.05, -8.1, -7.3, Timber); k.box(2.5, 2.8, 1.05, 1.22, -7.85, -7.6, Bronze); k.put(Oval, {1.75, 1.10, -7.7}, {.05, .05, .05}, Bronze); for (int i = 0; i < 5; ++i) k.box(1.95, 2.3, 1.05 + i * .055, 1.10 + i * .055, -7.9, -7.6, i % 2 ? int(Bone) : int(Indigo));
        for (int j = 0; j < 4; ++j) { k.box(2.86, 3.18, .4 + j * .5, .43 + j * .5, -7.2, -5.6, Timber); for (int i = 0; i < 4; ++i) for (int q = 0; q < 3; ++q) if (d.odds(.75)) k.box(2.9, 3.16, .43 + j * .5 + q * .09, .51 + j * .5 + q * .09, -7.15 + i * .39, -6.83 + i * .39, (i + q) % 3 ? int(Bone) : int(Wool)); } for (double z : {-7.22, -5.58}) k.box(2.86, 3.18, 0, 2.05, z - .02, z + .02, Timber);
        k.box(-3.19, -3.14, 1.2, 2.2, -7.6, -5.8, Bark); for (int i = 0; i < 9; ++i) for (int j = 0; j < 5; ++j) if (d.odds(.7)) k.put(Box, {-3.12, 1.3 + j * .19, -7.5 + i * .2}, {.012, .05, .035}, Bronze);
        bench(-3.1, -1.9, 0, -11.0, -10.55, Timber); for (int i = 0; i < 4; ++i) clogs(-2.9 + i * .3, 0, -10.2, d.of(-.2, .2)); lamp(0, 3.0, -8.6, H - .26, .10, .34); lamp(2.2, 2.2, -7.7, H - .26);
    }
    void changing() {
        const double x0 = -W + .8, x1 = -3.6; floorSlabs(x0, x1, F + .8, IN - .3, 0, .95, Timber, Bark); const int n = 13;      // open lockers along the inner wall, benches in two rows, things of those who are bathing
        for (int i = 0; i <= n; ++i) { const double x = -11.2 + i * .55; if (x > x1 - .1) break; k.box(x - .015, x + .015, 0, 2.1, IN - .85, IN - .3, Timber); if (x + .55 > x1 - .1) break; for (double y : {.08, 1.55, 2.08}) k.box(x, x + .55, y, y + .025, IN - .85, IN - .3, Timber); if (d.odds(.62)) { bather(x + .275, .105, IN - .55); static const int C[5] = {Wool, Coat, Indigo, Bark, Olive}; const int m = C[int(d.of(0, 5))]; for (int q = 0; q < 4; ++q) k.drum(x + .13 + q * .09, IN - .5 + (q % 2 ? .03 : -.03), .55, 1.42, .055, .05, m); k.rod({x, 1.46, IN - .5}, {x + .55, 1.46, IN - .5}, .01, Bronze); } if (d.odds(.5)) k.box(x + .1, x + .42, 1.575, 1.7, IN - .75, IN - .4, d.odds(.5) ? int(Bark) : int(Saffron)); }
        for (double z : {-10.3, -8.1}) { bench(-14.6, -10.2, 0, z, z + .42, Timber); bench(-9.4, -5.2, 0, z, z + .42, Timber); for (int i = 0; i < 6; ++i) { const double x = -14.2 + i * 1.75; if (d.odds(.55)) clogs(x, 0, z - .28, d.of(-.4, .4)); if (d.odds(.4)) bather(x + .3, .455, z + .21); } }
        k.box(x0, x0 + .75, 0, 1.9, -8.6, -7.2, Clay); k.box(x0, x0 + .82, 1.9, 1.98, -8.68, -7.12, Granite); k.box(x0 + .74, x0 + .78, .35, .75, -8.1, -7.7, Dark); k.drum(x0 + .35, -7.9, 1.98, H, .11, .11, Dark);      // tiled stove
        for (double x : {-12.2, -7.2}) lamp(x, 2.7, -9.1, H - .26, .09, .3);
    }
    void tea() {
        const double x0 = 3.6, x1 = W - .8; floorSlabs(x0, x1, F + .8, IN - .3, 0, .95, Timber, Bark);
        k.box(8.6, 12.8, 0, 1.02, -7.1, -6.5, Bark); k.box(8.5, 12.9, 1.02, 1.07, -7.2, -6.4, Copper); k.drum(9.4, -6.75, 1.07, 1.55, .19, .19, Copper); k.put(Oval, {9.4, 1.55, -6.75}, {.19, .1, .19}, Copper); k.drum(9.4, -6.75, 1.62, 1.78, .05, .05, Bronze); k.pipe({{9.4, 1.2, -6.94}, {9.4, 1.2, -7.05}, {9.4, 1.12, -7.07}}, .012, Bronze, .03);
        for (int j = 0; j < 3; ++j) { k.box(8.6, 12.8, 1.35 + j * .45, 1.38 + j * .45, IN - .56, IN - .3, Timber); for (double x = 8.75; x < 12.7; x += d.of(.13, .24)) { static const int M[6] = {Clay, Ceramic, Indigo, Copper, Bone, Olive}; const double r = d.of(.04, .065), h = d.of(.08, .22); k.drum(x, IN - .43, 1.38 + j * .45, 1.38 + j * .45 + h, r, r, M[int(d.of(0, 6))]); } }
        for (int i = 0; i < 6; ++i) { const double x = 10.4 + i * .28; k.drum(x, -6.8 + d.of(-.1, .1), 1.07, 1.14, .035, .035, i % 2 ? int(Bone) : int(Indigo)); }
        for (double x : {5.7, 8.9, 12.1}) { k.box(x - .55, x + .55, .70, .74, -10.6, -9.8, Timber); k.drum(x, -10.2, 0, .7, .06, .06, Dark); k.drum(x, -10.2, 0, .03, .28, .28, Dark); k.drum(x - .2, -10.3, .74, .86, .07, .07, Clay); for (int e : {-1, 1}) { k.drum(x + e * .3, -10.05, .74, .80, .035, .035, Bone); const double cx = x + e * .85; k.box(cx - .2, cx + .2, .43, .46, -10.4, -10.0, Timber); for (int a : {-1, 1}) for (int b : {-1, 1}) k.drum(cx + a * .16, -10.2 + b * .16, 0, .43, .018, .018, Timber); k.box(cx + e * .17, cx + e * .2, .46, .9, -10.4, -10.0, Timber); } lamp(x, 1.95, -10.2, H - .26, .07, .26); }
        for (double x : {4.75, 8.1, 11.6}) { k.drum(x, F + .98, .66, .86, .11, .11, Clay); for (int i = 0; i < 7; ++i) k.rod({x, .86, F + .98}, {x + d.of(-.2, .2), .86 + d.of(.18, .42), F + 1.0 + d.of(-.08, .14)}, .006, Olive); for (int i = 0; i < 9; ++i) k.put(Oval, {x + d.of(-.2, .2), .95 + d.of(.05, .35), F + 1.02 + d.of(-.08, .14)}, {.05, .018, .035}, Olive); } lamp(10.7, 2.3, -6.8, H - .26, .08, .28);
    }
    void sides() {
        // wash room, right: tap wall, tubs of staves, low stools
        floorSlabs(9.15, W - .8, IN + .3, B - .8, 0, .5, Slab, Sage); tiles(false, W - .8, -1, -4.8, 11.1, .03, 1.83, Ceramic, Indigo); tiles(false, 9.15, 1, -4.8, 11.1, .03, 1.83, Ceramic, Indigo, {{-3.6, -2.3, 0, 2.5, 0}, {8.2, 9.5, 0, 2.5, 0}});
        k.box(W - 1.25, W - .8, 0, .5, -4.3, 7.4, Lime); for (int i = 0; i < 9; ++i) { const double z = -3.8 + i * 1.3; k.pipe({{W - .82, 1.0, z}, {W - 1.0, 1.0, z}, {W - 1.05, .82, z}}, .018, Bronze, .05); k.put(Oval, {W - .9, 1.09, z}, {.03, .02, .06}, Bronze); if (i % 2 == 0) stool(W - 1.75, 0, z + .1); else if (d.odds(.7)) bucket(W - 1.05, .5, z + .15); } k.rod({W - .86, 1.0, -4.2}, {W - .86, 1.0, 7.2}, .022, Copper);
        for (double z : {.8, 3.6}) { k.drum(10.35, z, 0, .72, .85, .85, Timber); for (double y : {.12, .55}) k.drum(10.35, z, y, y + .04, .865, .865, Dark); k.drum(10.35, z, .72, .725, .79, .79, Dark); k.drum(10.35, z, .72, .73, .78, .78, Pane); } for (double z : {-1.6, 3.4, 8.2}) lamp(12.2, 2.9, z, H - .26, .09, .3);
        // hot room, left: warm stone steps along the wall, the boiler behind a brick front with its fire door, pipes to the tower
        floorSlabs(-W + .8, -9.15, IN + .3, B - .8, 0, .5, Granite, Slab); tiles(false, -9.15, -1, -4.8, 11.1, .03, 1.83, Clay, Saffron, {{-3.6, -2.3, 0, 2.5, 0}, {8.2, 9.5, 0, 2.5, 0}}); for (int i = 0; i < 3; ++i) k.box(-W + .8, -W + .8 + .6 * (3 - i), .42 * i, .42 * (i + 1), -4.6, 4.2, i == 2 ? int(Timber) : int(Lime)); for (double z : {-3.2, -.6, 2.4}) if (d.odds(.8)) k.box(-W + 1.5, -W + 1.95, .84, .87, z, z + .8, d.odds(.5) ? int(Bone) : int(Indigo));
        k.box(-W + .8, -12.2, 0, 2.6, 5.4, 10.8, Brick); k.box(-W + .8, -12.1, 2.6, 2.72, 5.3, 10.9, Granite); for (double z : {6.6, 9.0}) { k.box(-12.2, -12.12, .55, 1.15, z, z + .7, Dark); k.box(-12.14, -12.09, .62, 1.08, z + .07, z + .63, Rust); k.put(Oval, {-12.06, .85, z + .62}, {.03, .05, .03}, Bronze); } for (double z : {6.2, 7.4, 8.6}) k.pipe({{-13.4, 2.6, z}, {-13.4, 3.9, z}, {-W + .5, 3.9, z}}, .09, Copper, .3);
        for (int i = 0; i < 34; ++i) { const double a_ = d.of(-.03, .03), b_ = d.of(-.03, .03); k.rod({-11.6 + a_, .09 + (i / 9) * .15, 5.5 + (i % 9) * .16}, {-10.9 + b_, .09 + (i / 9) * .15, 5.5 + (i % 9) * .16}, .07, Bark); } for (double z : {-2.2, 2.4, 7.8}) lamp(-11.4, 2.9, z, H - .26, .09, .3);
    }
    // The neighbouring tower (lot 14968, 9.6 x 9.6 m, 28 m): chimney and water tower of the bath
    void tower() { const double x = -20.42, z = 8.47, s = 4.8, y = .09; for (int i = 0; i < 4; ++i) { const double a = s - .25 * i, b = s - .25 * (i + 1); k.loft(y + (i ? 4.6 * i : -3.2), y + 4.6 * (i + 1), {x, z, a, a, .2}, {x, z, b + .08, b + .08, .2}, i ? int(Brick) : int(Ashlar)); k.box(x - a - .02, x + a + .02, y + 4.6 * (i + 1) - .16, y + 4.6 * (i + 1) + .16, z - a - .02, z + a + .02, Granite); for (int e : {-1, 1}) if (i) k.box(x + e * 1.2 - .35, x + e * 1.2 + .35, y + 4.6 * i + 1.4, y + 4.6 * i + 3.0, z - a + .02, z - a + .3, Dark); }
        for (int i = 0; i < 8; ++i) { const double a = 2 * M_PI * i / 8; k.rod({x + sure::cos(a) * 3.3, y + 18.5, z + sure::sin(a) * 3.3}, {x + sure::cos(a) * 3.9, y + 20.4, z + sure::sin(a) * 3.9}, .16, Dark); } k.drum(x, z, y + 20.3, y + 20.5, 4.5, 4.5, Dark); k.drum(x, z, y + 20.5, y + 25.4, 4.2, 4.2, Copper); for (double q : {21., 22.6, 24.2}) k.drum(x, z, y + q, y + q + .08, 4.24, 4.24, Dark); k.loft(y + 25.4, y + 26.8, {x, z, 4.5, 4.5, 1.8}, {x, z, .7, .7, .2}, Copper); k.drum(x, z, y + 26.6, y + 28, .62, .62, Brick); k.drum(x, z, y + 27.85, y + 28, .72, .72, Granite);
        k.rod({x + 4.35, y, z - 4.6}, {x + 4.0, y + 20.4, z - 4.0}, .07, Copper); k.box(x + 4.5, -W + .1, .4, 3.2, z - 1.6, z + 1.6, Brick); }
    void build() { shell(); dome(); pool(); entrance(); changing(); tea(); sides(); tower(); }
};
// The gorge plan (b10i to b17h) has two plain houses on the bath's lots: 0 this is the bath's, 1 the tower's, which the bath brings along, -1 any other. PERI_CIV_ROOMS=1 switches it on, PERI_CIV_BATH=0 leaves only the bath out.
inline int bathLot(P at, double wide, double deep) {
    static const bool on = [] { const char* a = std::getenv("PERI_CIV_ROOMS"); const char* b = std::getenv("PERI_CIV_BATH"); return a && *a == '1' && !(b && *b == '0'); }(); if (!on) return -1;
    const auto is = [&](double x, double y, double z, double w, double d) { return std::abs(at.x - x) < .01 && std::abs(at.y - y) < .01 && std::abs(at.z - z) < .01 && std::abs(wide - w) < .01 && std::abs(deep - d) < .01; };
    return is(790.2592, 2463.8331, -716.9743, 32, 24) ? 0 : is(810.9504, 2463.9220, -709.1263, 9.6, 9.6) ? 1 : -1;
}
inline std::vector<Copy> bathHouse(HouseKit& kit, P at, double spin, double size, unsigned seed) {
    const char* e = std::getenv("PERI_CIV_HOUR"); const double hour = e ? std::atof(e) : 22; BathHouse b(seed, hour >= 20.75 || hour < 1); /* no hour given: with lamps; the engine lets lamps shine only when it is dark */ b.build(); std::vector<Solid> all = std::move(b.k.all);
    const Part panes = glass::take<std::vector<Solid>, Part>(all); std::fprintf(stderr, "PERI_CIV: bath house: %zu bodies, %zu clear panes, %d lamps, %s\n", all.size(), panes.solid.size(), b.lamps, b.dark ? "burning" : "out");
    Build q; q.all = std::move(all); Copy c; c.part = kit.lib.f.add(q.take()); ++kit.lib.later; if (!panes.solid.empty()) { Part g = panes; glass::layer()[c.part] = kit.lib.f.add(std::move(g)); ++kit.lib.later; }      /* later: the numbers of all other houses stay as they are */ const double s = sure::sin(spin), k = sure::cos(spin); c.at = at; c.u = {k, 0, -s}; c.v = {0, 1, 0}; c.w = {s, 0, k}; c.sx = c.sy = c.sz = size; c.seed = seed; c.house = seed | 1u; c.dress = 100; return {c};
}
}  // namespace civ
