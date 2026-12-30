// Openings for a bare wall, calculated when a ray meets it: storeys, loggias, windows, doors, stairwells, pipe shafts, with quiet wall between.
// Pure calculation: no files, no memory between calls, nothing stored, the same on every machine. Everything lies BEHIND the face, the block keeps its outline.
//   Front f{W, H, seed, hour, dark, wall};  see(f, x, y, d, px)   x along, y up from the lower left corner, d.z > 0 into the wall; px: width of a pixel there in m
//   leaves(f, x, y, z, d)   does a ray from a point z metres behind the face (as see() returned it) get out? for sun, sky and lamps; d.z < 0
//   lit(seed, hour, dark)   the hours of one room
// Light in the engine's unit: 1 = 250 lux on a white surface. `light` is added as the point's own light, `colour` meets the light from outside.
// By a5fb789b64c73818d for the ark (a61a9040274ba32fd). Test: lit-opening-check.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>
namespace lit_opening {
template <class P> struct Hit { P normal, colour, light; double rough = .7; int what = 0; double z = 0; };      // what: 0 wall, 1 reveal, 2 frame, 3 room seen through glass, 4 curtain, 5 far form, 6 loggia, 7 door, 8 pipe; z: metres behind the face, so the ray is longer by z / d.z
struct Cell { double w, h, u0, u1, v0, v1, deep, lumen, tone; int cloth; bool on; std::uint64_t s; double see[4] = {-1e9, 1e9, -1e9, 1e9}; };      // see: part of the window that is seen past a loggia's edges      // cloth: 0 none, 1 half drawn, 2 drawn
inline std::uint64_t mixed(std::uint64_t x) { x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ull; x ^= x >> 27; x *= 0x94d049bb133111ebull; return x ^ (x >> 31); }
inline double part(std::uint64_t s, int k) { return double(mixed(s + std::uint64_t(k + 1) * 0x9E3779B97F4A7C15ull) >> 11) * 0x1p-53; }
inline double ease(double a, double b, double x) { x = std::clamp((x - a) / (b - a), 0., 1.); return x * x * (3 - 2 * x); }
constexpr double Wall = .35, Pane = .20, Bar = .07, Globe = .16, White = .62;      // m; White: mean reflectance of the room

// Does the room's lamp burn? Shares are my assumption, as for the homes: three rooms in five are used in the evening and go dark between 20.5 and 25.5 h, three in a hundred burn all night, some wake early.
inline bool lit(std::uint64_t s, double hour, bool dark) {
    if (!dark) return false;
    const double q = part(s, 1), t = hour < 12 ? hour + 24 : hour;
    if (t < 17.1 + 1.7 * part(s, 71) || t > 30.6 + 1.9 * part(s, 72)) return false;      // 17: nightfall at this place, 32.6: daylight again (living::hour); nobody at the same moment as his neighbour
    if (q < .03) return true;
    if (q < .63 && t < 20.5 + 5 * part(s, 2)) return true;
    return part(s, 3) < .35 && t > 29 + 1.6 * part(s, 4);
}
inline bool paneTone() { static const bool on = [] { const char* q = std::getenv("PERI_CIV_PANETONE"); return q && std::atoi(q) > 0; }(); return on; }
inline Cell room(double w, double h, double deep, std::uint64_t s, double hour, bool dark) {      // a window with the room behind it
    Cell c; c.w = w; c.h = h; c.s = s; const double side = w * (.12 + .10 * part(s, 5)); c.u0 = side; c.u1 = w - side; c.v0 = h * (part(s, 6) < .25 ? .06 : .28); c.v1 = h * .88;
    c.deep = deep; c.lumen = (700 + 900 * part(s, 7)) * std::max(1., w * h / 11); c.tone = part(s, 8);
    const double q = part(s, 9); c.cloth = q < .55 ? 0 : q < .80 ? 1 : 2; c.on = lit(s, hour, dark);
    if (paneTone() && dark) { const double r = part(s, 61), v = part(s, 62); c.lumen *= r < .34 ? .10 + .14 * v : r < .66 ? .30 + .25 * v : r < .92 ? .60 + .35 * v : 1.1; c.tone = r < .34 ? -1 + .5 * v : r < .66 ? .3 : r < .92 ? .8 : .99; const double k = part(s, 63); c.cloth = k < .36 ? 0 : k < .68 ? 1 : 2; }
    return c;
}
inline bool paneDay() { static const bool on = [] { const char* q = std::getenv("PERI_CIV_PANEDAY"); return q && std::atoi(q) > 0; }(); return on; }
template <class P> P tint(double tone) { if (tone < 0) return tone < -.75 ? P{1.52, .89, .30} : P{1.38, .93, .44}; if (paneDay()) return tone < .7 ? P{1.22, .97, .62} : tone < .98 ? P{1.12, .99, .78} : P{1.02, 1.00, .94}; return tone < .7 ? P{1.22, .97, .62} : tone < .9 ? P{1.12, .99, .78} : P{.94, 1.01, 1.12}; }      // luminance about 1
// A stairwell: one in eight burns all night on every floor. Elsewhere the lamp of a floor burns while people come and go: seldom more than one floor in three, late at night hardly any.
// Every floor keeps its state for 1.5 h (half a minute of play) and changes at its own moment, so nothing twinkles.
inline bool stairLit(std::uint64_t whole, std::uint64_t floor_, double hour, bool dark) {
    const double t = hour < 12 ? hour + 24 : hour; if (!dark || t < 17.1 + .9 * part(floor_, 71) || t > 31.6 + .9 * part(floor_, 72)) return false; if (part(whole, 39) < .12) return true; const double busy = t < 21 ? .34 : t < 25 ? .34 - .075 * (t - 21) : t < 28.5 ? .04 : .2;
    return part(mixed(floor_) + std::uint64_t(std::floor(t / 1.5 + part(floor_, 50))), 51) < busy;
}
// Room surface light without the lamp's own disc: lux / 250 on a point p with normal n (axes: x along the wall, y up, z into the house).
template <class P> double shine(const Cell& c, P p, P n, const P* box, int boxes) {
    const P l{c.w / 2, c.h - .75, (Wall + c.deep) / 2}, d{l.x - p.x, l.y - p.y, l.z - p.z}; const double r2 = std::max(.05, d.x * d.x + d.y * d.y + d.z * d.z), r = std::sqrt(r2), cs = (d.x * n.x + d.y * n.y + d.z * n.z) / r;
    const double z = c.deep - Wall, all = 2 * (c.w * c.h + c.w * z + c.h * z); double e = c.lumen * White / (all * (1 - White));
    if (cs > 0) { bool shut = false; for (int k = 0; k < boxes && !shut; ++k) { double in = .02, out = .98; const P &a = box[2 * k], &b = box[2 * k + 1]; const double o[3] = {p.x, p.y, p.z}, v[3] = {d.x, d.y, d.z}, lo[3] = {a.x, a.y, a.z}, hi[3] = {b.x, b.y, b.z};
            for (int q = 0; q < 3; ++q) { const double w = 1 / (std::abs(v[q]) < 1e-12 ? 1e-12 : v[q]), s = (lo[q] - o[q]) * w, t = (hi[q] - o[q]) * w; in = std::max(in, std::min(s, t)); out = std::min(out, std::max(s, t)); } shut = in < out; }
        if (!shut) e += c.lumen / (4 * M_PI) * cs / r2; }
    return e / 250;
}
// Share of the visible pane that is frame: seen at an angle, the reveal already hides one side of it.
template <class P> double barsOf(const Cell& c, P d) {
    const double ix = d.x / d.z * Pane, iy = d.y / d.z * Pane, a0 = std::max(c.u0, c.see[0] + ix) + (c.see[0] + ix > c.u0 ? 0 : std::max(0., ix)), a1 = std::min(c.u1, c.see[1] + ix) + (c.see[1] + ix < c.u1 ? 0 : std::min(0., ix)), b0 = std::max(c.v0, c.see[2] + iy) + (c.see[2] + iy > c.v0 ? 0 : std::max(0., iy)), b1 = std::min(c.v1, c.see[3] + iy) + (c.see[3] + iy < c.v1 ? 0 : std::min(0., iy)); if (a1 <= a0 || b1 <= b0) return 0;
    double w = std::min(a1, c.u1 - Bar) - std::max(a0, c.u0 + Bar); const double h = std::min(b1, c.v1 - Bar) - std::max(b0, c.v0 + Bar), m = (c.u0 + c.u1) / 2; if (c.u1 - c.u0 > 1.5) w -= std::max(0., std::min(a1, m + Bar / 2) - std::max(a0, m - Bar / 2)); return std::clamp(1 - std::max(0., w) * std::max(0., h) / ((a1 - a0) * (b1 - b0)), 0., 1.);
}
// One ray into one cell. x, y: where it meets the face, d: direction with d.z > 0 into the house. lampToo: with the lamp's own bright globe.
template <class P> Hit<P> look(const Cell& c, double x, double y, P d, P wall, bool lampToo = true, double px = 0) {
    Hit<P> o; const P warm = tint<P>(c.tone); const auto tone = [&](double r, double g, double b, double e) { return P{r * e * warm.x, g * e * warm.y, b * e * warm.z}; };
    if (x < c.u0 || x > c.u1 || y < c.v0 || y > c.v1) { o.normal = {0, 0, -1}; o.colour = wall; return o; }
    const double ix = d.x / d.z, iy = d.y / d.z; const auto side = [&](double z, P& n) { const double X = x + ix * z, Y = y + iy * z; if (X < c.u0) n = {1, 0, 0}; else if (X > c.u1) n = {-1, 0, 0}; else if (Y < c.v0) n = {0, 1, 0}; else if (Y > c.v1) n = {0, -1, 0}; else return false; return true; };
    P n; if (side(Pane, n)) { o.normal = n; o.colour = wall; o.what = 1; o.z = Pane; const auto cut = [&](double k, double a, double lo, double hi) { if (std::abs(k) > 1e-9) { const double z = ((k < 0 ? lo : hi) - a) / k; if (z > 0) o.z = std::min(o.z, z); } }; cut(ix, x, c.u0, c.u1); cut(iy, y, c.v0, c.v1); o.z = std::max(0., o.z - .002); return o; }
    o.z = Pane;
    const double blur = ease(.04, .16, px), gw = c.u1 - c.u0, bars = px > .04 ? barsOf(c, d) : 0, frame = .10 + .22 * part(c.s, 10); const P wood{frame, frame * .95, frame * .88};      // bars finer than a pixel become their mean
    if (blur < 1 && lampToo) { const double X = x + ix * Pane, Y = y + iy * Pane, m = (c.u0 + c.u1) / 2; if (X < c.u0 + Bar || X > c.u1 - Bar || Y < c.v0 + Bar || Y > c.v1 - Bar || (gw > 1.5 && std::abs(X - m) < Bar / 2)) {
            o.normal = {0, 0, -1}; o.colour = wood; o.rough = .5; o.what = 2; if (!(blur > 0)) return o; const Hit<P> r = look(c, x, y, d, wall, true, 1.); const auto f = [&](P u, P v) { return P{u.x + (v.x - u.x) * blur, u.y + (v.y - u.y) * blur, u.z + (v.z - u.z) * blur}; }; o.colour = f(o.colour, r.colour); o.light = f(o.light, r.light); return o; } }
    o.normal = {0, 0, -1}; const double thin = blur * bars; o.colour = {.013 + (wood.x - .013) * thin, .013 + (wood.y - .013) * thin, .014 + (wood.z - .014) * thin}; o.rough = .08 + .4 * thin; o.what = 3;
    if (!c.on) {
        if (!paneDay()) return o; Cell day = c; day.on = true; day.lumen = 2500 * std::max(1., c.w * c.h / 11); day.tone = 0; const Hit<P> r = look(day, x, y, d, wall, false, px); if (r.what != 3 && r.what != 4) return o;
        const P w = tint<P>(0); const double k = (r.what == 4 ? 3. : .24) * (1 - thin); o.colour = {o.colour.x + std::min(.6, k * r.light.x / w.x), o.colour.y + std::min(.6, k * r.light.y / w.y), o.colour.z + std::min(.6, k * r.light.z / w.z)}; return o; }      // dark glass; the engine's mirror of the sky comes from its roughness
    const double clear = .88 * (lampToo ? 1 - thin : 1); const P none[2] = {};
    if (side(Wall, n)) { const P p{std::clamp(x + ix * Wall, c.u0, c.u1), std::clamp(y + iy * Wall, c.v0, c.v1), Wall}; o.light = tone(.7, .68, .64, clear * .5 * shine(c, p, n, none, 0)); return o; }
    const double X = x + ix * (Wall - .03), open = c.cloth == 2 ? -1 : c.cloth ? c.u0 + (c.u1 - c.u0) * (.35 + .3 * part(c.s, 11)) : 1e9; const bool left = part(c.s, 12) < .5;
    if (c.cloth && (c.cloth == 2 || (left ? X < c.u0 + c.u1 - open : X > open))) {      // cloth: lets a third of the light behind it through, folds darker
        const double fold = .5 + .5 * std::sin(X * 2 * M_PI / .17 + 5 * part(c.s, 13)), k = part(c.s, 14); const P p{X, y + iy * Wall, Wall}; const double e = clear * .34 * (.72 + .56 * fold) * shine(c, p, P{0, 0, 1}, none, 0);
        o.light = k < .5 ? tone(.95, .86, .70, e) : k < .8 ? tone(.92, .72, .52, e) : tone(.74, .82, .80, e); o.what = 4; return o; }
    // the room: walls, floor, ceiling, then furniture and lamp in front of them
    const double q[6] = {part(c.s, 15), part(c.s, 16), part(c.s, 17), part(c.s, 18), part(c.s, 19), part(c.s, 20)}, top = c.h - .22, back = c.deep;
    const double tw = std::min(.45 * c.w, 1.5), tx = .1 + q[0] * std::max(.05, c.w - tw - .2), sw = std::min(.4 * c.w, 1.1), sx = q[1] < .5 ? .05 : c.w - sw - .05, mz = (Wall + back) / 2;
    const P box[6] = {{tx, .70, mz - .2}, {tx + tw, .75, std::min(back - .1, mz + .5)}, {sx, 0, back - .42}, {sx + sw, std::min(top - .3, 1.3 + .9 * q[2]), back}, {c.w * q[3] * .5, 0, Wall + .1}, {c.w * q[3] * .5 + .55, .82 + .2 * q[4], Wall + .55}};
    const P s{x, y, 0}; double t = 1e30; P p, col; int hit = 0;
    const auto plane = [&](double z, P m, P k) { if (z > 0 && z < t) { t = z; n = m; col = k; } };
    const P paint = q[5] < .4 ? P{.74, .70, .62} : q[5] < .7 ? P{.70, .62, .50} : P{.60, .66, .64}, ground = q[4] < .5 ? P{.34, .24, .16} : P{.42, .38, .33};
    plane(back / d.z, {0, 0, -1}, paint); if (d.x < 0) plane((.05 - s.x) / d.x, {1, 0, 0}, paint); else if (d.x > 0) plane((c.w - .05 - s.x) / d.x, {-1, 0, 0}, paint);
    if (d.y < 0) plane((.04 - s.y) / d.y, {0, 1, 0}, ground); else if (d.y > 0) plane((top - s.y) / d.y, {0, -1, 0}, {.80, .78, .74});
    for (int k = 0; k < 3; ++k) { double in = 0, out = t; int ax = -1; const double o3[3] = {s.x, s.y, s.z}, v3[3] = {d.x, d.y, d.z}, lo[3] = {box[2 * k].x, box[2 * k].y, box[2 * k].z}, hi[3] = {box[2 * k + 1].x, box[2 * k + 1].y, box[2 * k + 1].z};
        for (int a = 0; a < 3; ++a) { const double w = 1 / (std::abs(v3[a]) < 1e-12 ? 1e-12 : v3[a]), A = (lo[a] - o3[a]) * w, B = (hi[a] - o3[a]) * w; if (std::min(A, B) > in) in = std::min(A, B), ax = a; out = std::min(out, std::max(A, B)); }
        if (ax >= 0 && in < out) { t = in; hit = k + 1; n = {ax == 0 ? (d.x > 0 ? -1. : 1.) : 0, ax == 1 ? (d.y > 0 ? -1. : 1.) : 0, ax == 2 ? -1. : 0}; col = k == 0 ? P{.40, .27, .16} : k == 1 ? (q[2] < .5 ? P{.30, .20, .13} : P{.52, .47, .38}) : (q[3] < .5 ? P{.46, .18, .13} : P{.20, .28, .30}); } }
    if (lampToo && px < .14) { const P l{c.w / 2 - s.x, c.h - .75 - s.y, (Wall + back) / 2 - s.z}; const double b = (l.x * d.x + l.y * d.y + l.z * d.z), m = l.x * l.x + l.y * l.y + l.z * l.z - b * b; if (m < Globe * Globe && b < t) { o.light = tone(1, 1, 1, clear * c.lumen / (4 * M_PI * Globe * Globe) / 250); return o; } }
    p = {s.x + d.x * t, s.y + d.y * t, s.z + d.z * t}; (void)hit; o.light = tone(col.x, col.y, col.z, clear * shine(c, p, n, box, 3)); return o;
}
// The lamp's bright globe spread evenly over the glass that shows the room, for pixels too wide for it: 21 points of its disc (turned from room to room, for the lamp often hangs behind a bar) and 16 of the glass, each hidden or not. No grain, no memory.
// open(x, y): is this point of the window's plane seen at all (a parapet or the edge of a loggia may stand before it)?
template <class P, class Open> double globe(const Cell& c, P d, const Open& open) {
    if (!c.on || c.cloth == 2) return 0; const double z = (Wall + c.deep) / 2, x = c.w / 2 - d.x / d.z * z, y = c.h - .75 - d.y / d.z * z, e = .88 * c.lumen / (4 * M_PI * Globe * Globe) / 250, k = std::hypot(d.x, d.y), ux = k > 1e-9 ? d.x / k : 1, uy = k > 1e-9 ? d.y / k : 0; int seen = 0, glass = 0;
    const double turn = 2 * M_PI * part(c.s, 21), start = part(c.s, 22), side = part(c.s, 23); for (int i = 0; i < 21; ++i) { const double r = Globe * .999 * std::sqrt((i + start) / 21), w = turn + i * 2.399963, s = r * std::cos(w) / d.z, b = r * std::sin(w), X = x + ux * s - uy * b, Y = y + uy * s + ux * b; if (!open(X, Y)) continue; const auto h = look(c, X, Y, d, P{}, true, 0); seen += h.what == 3 && h.light.y > .97 * e * tint<P>(c.tone).y; }
    if (!seen) return 0;
    for (int i = 0; i < 16; ++i) { const double X = c.u0 + (c.u1 - c.u0) * std::fmod(side + (i + 1) * .7548776662466927, 1.), Y = c.v0 + (c.v1 - c.v0) * (i + .5) / 16; glass += open(X, Y) && look(c, X, Y, d, P{}, true, .2).what == 3; }
    return e * seen / 21. * M_PI * Globe * Globe / d.z / ((c.u1 - c.u0) * (c.v1 - c.v0) * std::max(1, glass) / 16);
}
template <class P> P blend(P u, P v, double k) { return {u.x + (v.x - u.x) * k, u.y + (v.y - u.y) * k, u.z + (v.z - u.z) * k}; }
template <class P> Hit<P> pane(const Cell& c, double x, double y, P d, P wall, double px, double spread) {      // spread: from globe(), used from px .06 m on
    Hit<P> o = look(c, x, y, d, wall, true, px); const double soft = ease(.06, .14, px), bars = ease(.04, .16, px); if (!c.on || !(soft > 0) || (o.what != 3 && o.what != 2)) return o;
    const double b = barsOf(c, d), g = spread * soft / (1 - b + b * bars) * (o.what == 2 ? bars : 1); const P w = tint<P>(c.tone);
    if (o.what == 3) o.light = blend(o.light, look(c, x, y, d, wall, true, std::max(px, .14)).light, soft); o.light = {o.light.x + g * w.x, o.light.y + g * w.y, o.light.z + g * w.z}; return o;
}

// ---- the front: which opening stands where
struct Front { double W, H; std::uint64_t seed; double hour; bool dark; bool all = false; };      // all: every lamp on, whatever the hour
enum Kind { Quiet, Window, Loggia, Door, Stairs, Shaft };
struct Place { Kind kind = Quiet; double x = 0, y = 0, w = 1, h = 3.2, recess = 0; std::uint64_t s = 0, whole = 0; };
inline bool houseFront(double W) { static const bool on = [] { const char* q = std::getenv("PERI_CIV_HOUSEFRONT"); return q && std::atoi(q) > 0; }(); return on && W < 18; }
inline bool fullFront() { static const bool on = [] { const char* q = std::getenv("PERI_CIV_HOUSEFRONT"); return q && std::atoi(q) > 1; }(); return on; }      // put-balconylight.py
inline Place place(const Front& f, double x, double y) {
    const bool own = houseFront(f.W);
    Place p; const double n = std::max(1., std::round(f.W / 30)), wide = f.W / n; const auto edge = [&](double i) { return i <= 0 ? 0. : i >= n ? f.W : (i + .4 * (part(f.seed, 100 + int(i)) - .5)) * wide; };
    double i = std::clamp(std::floor(x / wide), 0., n - 1); if (x < edge(i)) --i; else if (x >= edge(i + 1)) ++i; i = std::clamp(i, 0., n - 1); const double a = edge(i), b = edge(i + 1); const std::uint64_t s = mixed(f.seed ^ (std::uint64_t(i + 1) << 32));
    const double ns = std::max(1., std::round(f.H / 3.2)); p.h = f.H / ns; const double j = std::clamp(std::floor(y / p.h), 0., ns - 1); p.y = y - j * p.h; p.x = x - a; p.w = b - a; p.s = p.whole = s; if (p.h < 2.3) return p;
    const double use = part(s, 1), gap = own ? std::min(.12 * (b - a), .5 + .9 * part(s, 2)) : std::min(.2 * (b - a), 1.2 + 2.4 * part(s, 2));
    if (p.x < gap || p.x > b - a - gap) { if (part(s, 3) < .45 && gap > 1.3 && p.x < gap) { const double w = .9, at = (gap - w) / 2; if (p.x > at && p.x < at + w) { p.kind = Shaft; p.x -= at; p.w = w; p.y = y; p.h = f.H; p.recess = .5; } } return p; }
    const bool loggias = use < .46, quiet = use > (own ? fullFront() ? 2. : .95 : .80); const double bay = loggias ? 3.7 + 1.8 * part(s, 4) : own ? 2.2 + 1.0 * part(s, 4) : 2.9 + 1.1 * part(s, 4), all = b - a - 2 * gap, nb = std::max(1., std::floor(all / bay)); p.w = all / nb; const double k = std::clamp(std::floor((p.x - gap) / p.w), 0., nb - 1); p.x -= gap + k * p.w; p.s = mixed(s ^ (std::uint64_t(j + 1) << 20) ^ std::uint64_t(k + 1)); if (p.w < 1.6) return p;
    if (nb > 3 && part(s, 38) < .4 && k == std::floor(nb * (.04 + .92 * part(s, 5)))) { p.kind = Stairs; return p; }      // the other stairs lie inside the block
    if (j == 0 && ns > 1) { p.kind = part(p.s, 30) < .3 ? Door : quiet || part(p.s, 30) > (own ? .90 : .75) ? Quiet : Window; return p; }
    if (quiet) { p.kind = part(p.s, 31) < .14 ? Window : Quiet; return p; }
    if (part(s, 40 + int(j)) < (own ? fullFront() ? -1. : .03 : .12)) return p;      // a storey without openings
    p.kind = part(p.s, 31) < (own && fullFront() ? .04 : .08) ? Quiet : loggias ? Loggia : Window; if (p.kind == Loggia) p.recess = 1.5 + part(s, 6); return p;
}
struct Gap { double u0, u1, v0, v1; };
inline Gap gap(const Place& p) { return p.kind == Loggia ? Gap{.16, p.w - .16, .0, p.h - .28} : p.kind == Shaft ? Gap{0, p.w, 0, p.h} : p.kind == Door ? Gap{p.w / 2 - .6, p.w / 2 + .6, .0, 2.25} : Gap{0, 0, 0, 0}; }
constexpr double Rail = 1.05, Thick = .12, Sill = .35;      // Sill: depth of a door in its wall
inline Cell behind(const Front& f, const Place& p) {
    if (p.kind == Loggia) { Cell c = room(p.w - .32, p.h - .28, 4.2, p.s, f.hour, f.dark); c.u0 = .25; c.u1 = c.w - .5; c.v0 = part(p.s, 6) < .7 ? .08 : .8; c.v1 = c.h - .35; if (f.all) c.on = true; return c; }
    Cell c = room(p.w, p.h, 4.2, p.s, f.hour, f.dark); if (p.kind == Stairs) { const double half = .26 + .3 * part(p.whole, 41); c.u0 = p.w / 2 - half; c.u1 = p.w / 2 + half; c.v0 = (.2 + .3 * part(p.whole, 42)) * p.h; c.cloth = 0; c.on = stairLit(p.whole, p.s, f.hour, f.dark); c.lumen = 260 + 260 * part(p.whole, 43); c.tone = part(p.whole, 44); c.deep = 2.8; } if (f.all) c.on = true; return c;
}
template <class P> Cell seen(const Front& f, const Place& p, P d) {
    Cell c = behind(f, p); if (p.kind != Loggia) return c; const Gap g = gap(p); const double ix = d.x / d.z * p.recess, iy = d.y / d.z * p.recess, low = part(p.s, 32) < .5 ? std::max(Rail, Rail - d.y / d.z * Thick) : g.v0;
    c.see[0] = g.u0 + ix - .16; c.see[1] = g.u1 + ix - .16; c.see[2] = low + iy; c.see[3] = g.v1 + iy; return c;
}
template <class P> double globeOf(const Front& f, const Place& p, P d) {      // for the opening at p: the lamp spread over the glass one can see
    if (p.kind != Window && p.kind != Stairs && p.kind != Loggia) return 0; const Cell c = seen(f, p, d); if (p.kind != Loggia) return globe(c, d, [](double, double) { return true; });
    const Gap g = gap(p); const double ix = d.x / d.z, iy = d.y / d.z; const bool slab = part(p.s, 32) < .5; return globe(c, d, [&](double X, double Y) { const double x = X + .16 - ix * p.recess, y = Y - iy * p.recess; return x > g.u0 && x < g.u1 && y > g.v0 && y < g.v1 && !(slab && (y < Rail || y + iy * Thick < Rail)); });
}
template <class P> Hit<P> sharp(const Front& f, const Place& p, double x, double y, P d, P wall, double px, double spread = 0) {
    Hit<P> o; o.normal = {0, 0, -1}; o.colour = wall; if (p.kind == Quiet) return o; if (p.kind == Window || p.kind == Stairs) return pane(behind(f, p), x, y, d, wall, px, spread);
    const Gap g = gap(p); if (x < g.u0 || x > g.u1 || y < g.v0 || y > g.v1) return o;
    const double ix = d.x / d.z, iy = d.y / d.z, deep = p.kind == Door ? Sill : p.recess; double z = deep; P n{0, 0, -1};
    const auto cut = [&](double k, double a, double lo, double hi, P l, P h) { if (std::abs(k) < 1e-9) return; const double q = ((k < 0 ? lo : hi) - a) / k; if (q >= 0 && q < z) z = q, n = k < 0 ? l : h; }; cut(ix, x, g.u0, g.u1, {1, 0, 0}, {-1, 0, 0}); cut(iy, y, g.v0, g.v1, {0, 1, 0}, {0, -1, 0});
    if (p.kind == Loggia) {      // parapet first: a slab in half of them, bars in the others
        const bool slab = part(p.s, 32) < .5; const double k = part(p.s, 33); const P paint = slab ? wall : k < .5 ? P{.12, .11, .10} : P{.30, .24, .16};
        const auto rod = [&](double q) { const double X = x + ix * q; return std::fmod(X, .13) < .022; };
        if (y < Rail && (slab || y > Rail - .05 || (px < .06 && rod(0)))) { o.colour = paint; if (y < Rail) return o; }
        if (slab && iy < 0) { const double q = (Rail - y) / iy; if (q > 0 && q < Thick) { o.normal = {0, 1, 0}; o.z = std::max(0., q - .002); return o; } }
        if (n.z < 0) { const Cell c = px > .04 ? seen(f, p, d) : behind(f, p); const auto r = pane(c, x + ix * deep - .16, y + iy * deep, d, wall, px, spread); o = r; o.z += deep; if (!slab && px >= .06 && y < Rail) { const double q = .17 * ease(.06, .1, px); o.colour = blend(o.colour, paint, q); o.light = blend(o.light, P{}, q); } return o; }
        o.normal = n; o.what = 6; o.z = std::max(0., z - .002); const Cell c = behind(f, p); if (c.on) { double e = c.lumen * (c.cloth == 2 ? .02 : .06) / 22 / 250;
            if (fullFront()) { const double q = std::max(.01, deep - z), X = x + ix * z - .16, Y = y + iy * z; const auto far = [&](double a) { return q / std::sqrt(q * q + a * a); }; const auto along = [&](double u) { return u / std::sqrt(q * q + u * u); }; double F;
                if (n.y != 0) { const double a = n.y < 0 ? std::max(0., Y - c.v1) : std::max(0., c.v0 - Y), b = n.y < 0 ? Y - c.v0 : c.v1 - Y; F = .5 * (far(a) - far(std::max(a, b))) * .5 * std::max(0., along(X - c.u0) + along(c.u1 - X)); }
                else { const double a = n.x > 0 ? std::max(0., c.u0 - X) : std::max(0., X - c.u1), b = n.x > 0 ? c.u1 - X : X - c.u0; F = .5 * (far(a) - far(std::max(a, b))) * .5 * std::max(0., along(Y - c.v0) + along(c.v1 - Y)); }
                e *= F / .22; } const P w = tint<P>(c.tone); o.light = {wall.x * e * w.x, wall.y * e * w.y, wall.z * e * w.z}; } return o; }
    o.normal = n; o.what = n.z < 0 && p.kind == Door ? 7 : 1; o.z = std::max(0., z - .002);
    if (o.what == 7) { const double k = part(p.s, 34), v = std::fmod(x + ix * deep, .15) < .008 && px < .02 ? .6 : 1; const P c = k < .4 ? P{.26, .17, .10} : k < .7 ? P{.13, .20, .21} : P{.34, .13, .09}; o.colour = {c.x * v, c.y * v, c.z * v}; o.rough = .5; }
    if (p.kind == Shaft) { const double r = .11 + .05 * part(p.s, 35); for (int i = 0; i < 2; ++i) { const double cx = i ? .64 : .27, cz = .24, a = ix * ix + 1, b = (x - cx) * ix - cz, c = (x - cx) * (x - cx) + cz * cz - r * r, q = b * b - a * c; if (q > 0) { const double s = (-b - std::sqrt(q)) / a; if (s > 0 && s < z) { z = s; o.normal = {(x - cx + ix * s) / r, 0, (s - cz) / r}; o.z = std::max(0., s - .002); o.what = 8; o.rough = .45; o.colour = i ? P{.42, .20, .12} : P{.30, .32, .31}; } } } }
    return o;
}
inline bool farLit() { static const int on = [] { const char* q = std::getenv("PERI_CIV_FARLIT"); return q ? std::atoi(q) : 0; }(); return on == 1 || (on == 2 && civcity::waterRay); }
// What one lit opening shows on the whole, seen along a slope of a fixed grid: depends on the opening alone, so it does not matter who asks first. what 0: mean light over its cell (green, before the lamp's tint: x and z follow it), 1: globeOf.
struct Kept { std::uint64_t key = 0; float v[3] = {0, 0, 0}; };
template <class P> P keptLight(const Front& f, const Place& p, P d, int what) {
    static thread_local std::vector<Kept> table(1 << 14); const auto grid = [](double q) { return std::clamp(std::round(q / .35), -16., 16.); }; const double gx = grid(d.x / d.z), gy = grid(d.y / d.z);
    const std::uint64_t key = mixed(p.s ^ mixed(std::uint64_t(int(gx) + 64) << 20 | std::uint64_t(int(gy) + 64) << 8 | std::uint64_t(what + 1))) | 1; Kept& k = table[size_t(key >> 40) & (table.size() - 1)];
    if (k.key != key) { const double l = 1 / std::sqrt(1 + .1225 * (gx * gx + gy * gy)); const P e{gx * .35 * l, gy * .35 * l, l}; const double spread = globeOf(f, p, e); P sum{};
        if (what) sum = {spread, 0, 0}; else { constexpr int N = 20; const double turn = part(p.s, 36), rise = part(p.s, 37); for (int i = 0; i < N; ++i) { const auto q = sharp(f, p, p.w * std::fmod(turn + (i + 1) * .7548776662466927, 1.), p.h * (i + rise) / N, e, P{}, .3, spread); sum = {sum.x + q.light.x / N, sum.y + q.light.y / N, sum.z + q.light.z / N}; } }
        k = {key, {float(sum.x), float(sum.y), float(sum.z)}}; }
    return {k.v[0], k.v[1], k.v[2]};
}
inline bool shines(const Front& f, const Place& p) { return (p.kind == Window || p.kind == Loggia || p.kind == Stairs) && behind(f, p).on; }
// Mean light of the wall over the pixel's box: up to 1 m by 16 looks, wider by the openings and the share of each that lies in the box, over 24 of them slowly into the mean of the front.
template <class P> P over(const Front& f, double x, double y, P d, double px, P wall) {
    const double sx = d.x / std::max(.15, d.z), sy = d.y / std::max(.15, d.z), hx = .5 * px * std::sqrt(1 + sx * sx), hy = .5 * px * std::sqrt(1 + sy * sy), x0 = std::clamp(x - hx, 0., f.W), x1 = std::clamp(x + hx, 0., f.W), y0 = std::clamp(y - hy, 0., f.H), y1 = std::clamp(y + hy, 0., f.H), area = (x1 - x0) * (y1 - y0); P o{}; if (!f.dark || !(area > 1e-9)) return o;
    const auto add = [](P& u, P v, double k) { u = {u.x + v.x * k, u.y + v.y * k, u.z + v.z * k}; }; const double coarse = ease(1., 1.8, std::sqrt(4 * hx * hy));
    if (coarse < 1) { P sum{}; std::uint64_t last = 0; double spread = 0; bool on = false; for (int i = 0; i < 16; ++i) { const Place p = place(f, x0 + (x1 - x0) * (i / 4 + .5) / 4, y0 + (y1 - y0) * (i % 4 + .5) / 4); if (p.s != last || !i) { last = p.s; on = shines(f, p); spread = on ? keptLight(f, p, d, 1).x : 0; } if (on) add(sum, sharp(f, p, p.x, p.y, d, wall, std::max(px, .2), spread).light, 1 / 16.); } if (!(coarse > 0)) return sum; add(o, sum, 1 - coarse); }
    const double cells = area / 13, whole = ease(16, 32, cells); P sum{};
    if (whole < 1) { const double n = std::max(1., std::round(f.W / 30)), wide = f.W / n, ns = std::max(1., std::round(f.H / 3.2)), h = f.H / ns; const auto edge = [&](double i) { return i <= 0 ? 0. : i >= n ? f.W : (i + .4 * (part(f.seed, 100 + int(i)) - .5)) * wide; };
        for (double i = std::max(0., std::floor(x0 / wide) - 1); i < n && edge(i) < x1; ++i) { const double a = edge(i), b = edge(i + 1); if (b <= x0) continue; const std::uint64_t s = mixed(f.seed ^ (std::uint64_t(i + 1) << 32)); const double use = part(s, 1), gap_ = std::min(.2 * (b - a), 1.2 + 2.4 * part(s, 2)), bay = use < .46 ? 3.7 + 1.8 * part(s, 4) : 2.9 + 1.1 * part(s, 4), all = b - a - 2 * gap_, nb = std::max(1., std::floor(all / bay)), w = all / nb; if (h < 2.3 || w < 1.6) continue;
            for (double k = std::max(0., std::floor((x0 - a - gap_) / w)); k < nb && a + gap_ + k * w < x1; ++k) { const double u0 = a + gap_ + k * w, cx = std::min(x1, u0 + w) - std::max(x0, u0); if (!(cx > 0)) continue;
                for (double j = std::floor(y0 / h); j < ns && j * h < y1; ++j) { const double cy = std::min(y1, (j + 1) * h) - std::max(y0, j * h); if (!(cy > 0)) continue; const Place p = place(f, u0 + w / 2, (j + .5) * h); if (shines(f, p)) add(sum, keptLight(f, p, d, 0), cx * cy / area); } } } }
    if (whole > 0) { P far{}; for (int i = 0; i < 24; ++i) { const Place p = place(f, f.W * std::fmod(part(f.seed, 90) + (i + 1) * .7548776662466927, 1.), f.H * (i + part(f.seed, 91)) / 24); if (shines(f, p)) add(far, keptLight(f, p, d, 0), 1 / 24.); } sum = blend(sum, far, whole); }
    add(o, sum, coarse); return o;
}
template <class P> Hit<P> seeOne(const Front& f, double x, double y, P d, double px, P wall, bool noLight);
template <class P> Hit<P> see(const Front& f, double x, double y, P d, double px, P wall) {
    const double k = farLit() && f.dark ? ease(.25, .5, px) : 0; Hit<P> o = seeOne(f, x, y, d, px, wall, k >= 1); if (!(k > 0)) return o; d.z = std::max(.02, d.z); o.light = blend(o.light, over(f, x, y, d, px, wall), k); return o;
}
template <class P> Hit<P> seeOne(const Front& f_, double x, double y, P d, double px, P wall, bool noLight) {
    Front f = f_; if (noLight) f.dark = false;      // the light comes from over(); the rooms' colours do not hang on it
    d.z = std::max(.02, d.z); Hit<P> o; o.normal = {0, 0, -1}; o.colour = wall; const Place p = place(f, x, y); const double far = ease(.7, 1.8, px); if (p.kind == Quiet) return o;
    const double spread = px > .06 ? globeOf(f, p, d) : 0; if (far < 1) o = sharp(f, p, p.x, p.y, d, wall, px, spread); if (!(far > 0)) return o;
    // the opening as a whole: its mean light and mean colour at the face
    P light{}, colour{}; constexpr int N = 40; const double turn = part(p.s, 36), rise = part(p.s, 37); for (int i = 0; i < N; ++i) { const double a = p.w * std::fmod(turn + (i + 1) * .7548776662466927, 1.), b = p.h * (i + rise) / N; const auto q = sharp(f, p, a, b, d, wall, .3, spread); const double k = q.z > .02 ? .45 : 1; light = {light.x + q.light.x / N, light.y + q.light.y / N, light.z + q.light.z / N}; colour = {colour.x + q.colour.x * k / N, colour.y + q.colour.y * k / N, colour.z + q.colour.z * k / N}; }      // .45: what sun and sky leave in a recess (my estimate)
    o.colour = blend(o.colour, colour, far); o.light = blend(o.light, light, far); o.z *= 1 - far; o.rough += (.7 - o.rough) * far; o.what = 5; if (far > .5) o.normal = {0, 0, -1}; return o;
}
// From a point at depth z (as see() gave it) towards d (d.z < 0: outwards): is the way to the face free?
template <class P> bool leaves(const Front& f, double x, double y, double z, P d) {
    if (z < .004) return d.z < 0; if (d.z > -1e-6) return false; const Place p = place(f, x, y); if (p.kind == Quiet) return true; const double X = p.x - d.x / d.z * z, Y = p.y - d.y / d.z * z; const auto in = [](const Gap& g, double a, double b) { return a > g.u0 - .003 && a < g.u1 + .003 && b > g.v0 - .003 && b < g.v1 + .003; };
    if (p.kind == Window || p.kind == Stairs) { const Cell c = behind(f, p); return in({c.u0, c.u1, c.v0, c.v1}, X, Y); }
    if (!in(gap(p), X, Y)) return false; if (p.kind != Loggia) return true; if (z > p.recess + .004) { const Cell c = behind(f, p); const double q = z - p.recess; if (!in({c.u0, c.u1, c.v0, c.v1}, p.x - d.x / d.z * q - .16, p.y - d.y / d.z * q)) return false; }
    return !(part(p.s, 32) < .5 && Y < Rail);
}
}
