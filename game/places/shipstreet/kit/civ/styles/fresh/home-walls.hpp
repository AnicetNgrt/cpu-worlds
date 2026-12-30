// What one sees of a home from the street: linings on the room walls (lime, clay, wood, tiles, cloth by people and purse) and things right behind the window
// (a deep sill board with plants, jars, books; things hung from its head). Found from the house's bodies: a lining lies only where a flat upright wall is and free air before it.
// Included by home-put.hpp. Only + - * / sqrt decide; build with -ffp-contract=off.
#pragma once
#include "sure.hpp"
#include "home-rooms.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>
namespace civ::home_rooms {
struct Lining { int low, high, rail; double upTo; };                // two materials, the strip between them, its height
inline Lining liningOf(const Life& c, Dice& d, bool wet) {           // one choice per home; wet: where one cooks or washes
    const int cold = c.mean < 6 ? 0 : c.mean > 23 ? 2 : 1; const bool rich = c.wealth > .6f, poor = c.wealth < .3f; const int k = d.n(4);
    if (wet && !poor) { static const int T[3][4] = {{Clay, Ceramic, Olive, Brick}, {Clay, Sage, Ceramic, Ochre}, {Indigo, Sage, Ceramic, Rose}}; return {T[cold][k], cold == 2 ? int(Lime) : int(Ochre), Timber, 1.3}; }
    if (cold == 0) { if (rich) { static const int U[4] = {Wool, Indigo, Saffron, Olive}; return {Timber, U[k], Bark, 1.2}; } if (poor) { static const int U[4] = {Clay, Ochre, Wool, Clay}; return {U[k], U[k], Timber, 9}; } static const int U[4] = {Ochre, Clay, Wool, Rose}; return {Timber, U[k], Timber, 1.}; }
    if (cold == 2) { if (rich) { static const int U[4] = {Rose, Ochre, Sage, Lime}; return {Bark, U[k], Bronze, .9}; } if (poor) { static const int U[4] = {Rust, Ochre, Bark, Indigo}; return {U[k], Ochre, Timber, 1.4}; } static const int L[4] = {Indigo, Sage, Rust, Olive}, U[4] = {Ochre, Rose, Lime, Ochre}; return {L[k], U[k], Timber, 1.1}; }
    if (rich) { static const int U[4] = {Sage, Ochre, Rose, Olive}; return {Bark, U[k], Bark, 1.}; } if (poor) { static const int U[4] = {Clay, Earth, Ochre, Clay}; return {U[k], U[k], Timber, 9}; } static const int U[4] = {Clay, Ochre, Sage, Ochre}; return {Timber, U[k], Timber, .9};
}
struct Walls { size_t panels = 0, sills = 0, things = 0; double area = 0; };

struct Near {                                                        // the bodies that can touch a given region
    std::vector<const Solid*> q; std::vector<P> r;
    void take(const std::vector<Solid>& all, const std::vector<P>& reach, size_t count, P mid, P half) { q.clear(); r.clear(); for (size_t i = 0; i < count; ++i) { const P d = all[i].c - mid; if (std::abs(d.x) <= reach[i].x + half.x && std::abs(d.y) <= reach[i].y + half.y && std::abs(d.z) <= reach[i].z + half.z) { q.push_back(&all[i]); r.push_back(reach[i]); } } }
    const Solid* at(P p) const { for (size_t i = 0; i < q.size(); ++i) { const P d = p - q[i]->c; if (std::abs(d.x) <= r[i].x && std::abs(d.y) <= r[i].y && std::abs(d.z) <= r[i].z && within(*q[i], p)) return q[i]; } return nullptr; }
};
inline Solid board(P c, P X, P Z, P h, int mat) { Solid s; s.kind = civ::Box; s.c = c; s.u = X; s.v = P{0, 1, 0}; s.w = Z; s.h = h; s.mat = mat; return s; }

// One room: from its standing place out to the four walls; a wall is lined in rectangles of cells of 5 cm.
inline void lineRoom(std::vector<Solid>& out, Walls& sum, const std::vector<Solid>& all, const std::vector<P>& reach, size_t count, P at, double yaw, const Lining& l) {
    constexpr double G = .05, T = .006; const P X{sure::cos(yaw), 0, -sure::sin(yaw)}, Z{sure::sin(yaw), 0, sure::cos(yaw)}; Near n; n.take(all, reach, count, at + P{0, 1.6, 0}, {7, 1.7, 7});
    for (int e = 0; e < 4; ++e) { const P N = e == 0 ? Z * -1. : e == 1 ? X : e == 2 ? Z : X * -1., A = e % 2 ? Z : X;
        std::vector<double> found; std::vector<std::pair<double, double>> seed; std::vector<double> along{0.}; for (int s : {-1, 1}) for (double t = .3; t < 5; t += .3) { if (n.at(at + A * (s * t) + P{0, 1.7, 0}) || n.at(at + A * (s * (t - .15)) + P{0, 1.7, 0})) break; along.push_back(s * t); }      // as far as one sees along the wall
        for (double t : along) for (double y : {.5, 1.3, 1.9}) { const P o = at + A * t + P{0, y, 0}; if (n.at(o)) continue; for (double d = .1; d < 6; d += .1) if (n.at(o + N * d)) { double a = d - .1, b = d; for (int i = 0; i < 8; ++i) { const double m = (a + b) / 2; (n.at(o + N * m) ? b : a) = m; } found.push_back(b); seed.push_back({b, t}); break; } }
        std::sort(found.begin(), found.end()); std::vector<double> planes; for (double d : found) if (planes.empty() || d - planes.back() > .04) planes.push_back(d);
        for (double D : planes) { const int W = 220, H = 62; std::vector<char> ok(size_t(W * H), 0); Near w; w.take(all, reach, count, at + N * D + P{0, 1.55, 0}, {std::abs(A.x) * 5.5 + .1, 1.6, std::abs(A.z) * 5.5 + .1});
            std::vector<P> hung_; for (const Solid& s : out) hung_.push_back(s.reach()); Near lined_; lined_.take(out, hung_, out.size(), at + N * D + P{0, 1.55, 0}, {std::abs(A.x) * 5.5 + .1, 1.6, std::abs(A.z) * 5.5 + .1});      // what another room of this house has lined already: one wall, one lining
            const auto spot = [&](int i, int k, double d) { return at + A * ((i - W / 2 + .5) * G) + P{0, .03 + (k + .5) * G, 0} + N * d; };
            std::vector<char> done(size_t(W), 0); for (const auto& s0 : seed) if (std::abs(s0.first - D) <= .04) for (int way : {-1, 1}) for (int i = W / 2 + int(std::floor(s0.second / G)) - (way < 0); i >= 0 && i < W && !done[size_t(i)]; i += way) { bool air = false; for (int k : {10, 26, 36}) air |= !w.at(spot(i, k, D - .10)); if (!air) break; done[size_t(i)] = 1;      // behind a partition another room begins
                for (int k = 0; k < H; ++k) { if (w.at(spot(i, k, D - .012)) || w.at(spot(i, k, D - .05)) || lined_.at(spot(i, k, D - .003)) || lined_.at(spot(i, k, D - .010))) continue; const Solid* s = w.at(spot(i, k, D + .012)); ok[size_t(k * W + i)] = s && s->mat != Pane && s->mat != civ::Lamp && s->s[7] != glass::MARK; } }
            // largest rectangles first, until what is left is too small
            for (int round = 0; round < 24; ++round) { std::vector<int> up(size_t(W), 0); int best = 0, b[4] = {0, 0, 0, 0}; for (int k = 0; k < H; ++k) { for (int i = 0; i < W; ++i) up[size_t(i)] = ok[size_t(k * W + i)] ? up[size_t(i)] + 1 : 0; for (int i = 0; i < W; ++i) { int m = up[size_t(i)]; for (int j = i; j < W && m >= 4; ++j) { m = std::min(m, up[size_t(j)]); if (m >= 4 && j - i >= 3 && m * (j - i + 1) > best) { best = m * (j - i + 1); b[0] = i; b[1] = j; b[2] = k - m + 1; b[3] = k; } } } }
                if (best < 24) break; for (int k = b[2]; k <= b[3]; ++k) for (int i = b[0]; i <= b[1]; ++i) ok[size_t(k * W + i)] = 0;
                const double u = ((b[0] + b[1] + 1) / 2. - W / 2) * G, hu = (b[1] - b[0] + 1) * G / 2, y0 = .03 + b[2] * G, y1 = .03 + (b[3] + 1) * G; const auto panel = [&](double a, double c, int mat, double thick) { if (c - a < .02) return; out.push_back(board(at + A * u + P{0, (a + c) / 2, 0} + N * (D - thick), A, N, {hu, (c - a) / 2, thick}, mat)); ++sum.panels; sum.area += 2 * hu * (c - a); };
                if (l.upTo > y1 || l.upTo < y0) panel(y0, y1, l.upTo > y1 ? l.low : l.high, T); else { panel(y0, l.upTo - .03, l.low, T); panel(l.upTo - .03, l.upTo + .03, l.rail, T * 2); panel(l.upTo + .03, y1, l.high, T); } } } }
}
inline bool sillPlants() { static const bool on = [] { const char* p = std::getenv("PERI_CIV_SILLPLANTS"); return !(p && *p == '0'); }(); return on; }
inline bool sillPots() { static const bool on = [] { const char* p = std::getenv("PERI_CIV_SILLPOTS"); return !(p && *p == '0'); }(); return on; }      // 0: no pot without a plant
// Behind one window: sill board on two brackets with things on it, and something hung from the head. in: from the glass into the room, side: along the window.
inline void sillThings(std::vector<Solid>& out, Walls& sum, const std::vector<Solid>& all, const std::vector<P>& reach, size_t count, P mid, P in, P side, double wide, double tall, double floor, const Life& c, Dice& d) {
    Near n; n.take(all, reach, count, mid + in * .3, {std::abs(side.x) * wide / 2 + .8, tall / 2 + .5, std::abs(side.z) * wide / 2 + .8}); const P Y{0, 1, 0}; const int climate = c.mean < 6 ? 0 : c.mean > 23 ? 2 : 1;
    const double sill = mid.y - tall / 2; if (sill < floor + .35 || sill > floor + 1.5) return; const auto at = [&](double u, double y, double v) { return P{mid.x, y, mid.z} + side * u + in * v; };
    double wall = -1; for (double v = .03; v < .45; v += .01) if (!n.at(at(0, sill - .12, v))) { wall = v; break; }      // inner face of the wall under the window
    if (wall < 0) return; const double deep = .20, y = sill + .012, half = wide / 2 - .03; const auto put = [&](int k, P p, P u, P v, P w, P h, int mat) { Solid s; s.kind = std::int16_t(k); s.c = p; s.u = u; s.v = v; s.w = w; s.h = h; s.mat = mat; out.push_back(s); ++sum.things; };
    for (double u : {-half + .02, 0., half - .02}) for (double v : {wall + .03, wall + deep - .02}) if (n.at(at(u, y, v)) || n.at(at(u, y + .15, v))) return;
    if (const char* tr = std::getenv("PERI_CIV_SILLTROUGH"); tr && *tr) { double tx = 0, tz = 0; bool room_ = half > .28; const double far_ = .36;
        for (double u = -half + .02; room_ && u < half; u += .08) for (double v = wall + .02; room_ && v < wall + far_ + .01; v += .05) for (double e : {.0, .12, .24, .36}) if (n.at(at(u, y + e, v))) { room_ = false; break; }
        const double l = std::min(half - .04, .55), h = .11, v0 = wall + .18, top_ = y + .014 + 2 * h;
        if (*tr == 's') { const P s = at(0, top_ - .03, v0); if (room_) std::fprintf(stderr, "SILLTROUGH window %.4f %.4f soil %.4f %.4f %.4f side %.6f %.6f in %.6f %.6f half %.3f head %.3f\n", mid.x, mid.z, s.x, s.y, s.z, side.x, side.z, in.x, in.z, l - .02, mid.y + tall / 2 - s.y); }
        else if (room_ && std::sscanf(tr, "%lf %lf", &tx, &tz) == 2 && std::abs(mid.x - tx) + std::abs(mid.z - tz) < .05) {
            out.push_back(board(at(0, y, wall + far_ / 2), side, in, {half, .014, far_ / 2}, Timber)); for (double e : {-.7, .7}) out.push_back(board(at(e * half, y - .09, wall + .13), side, in, {.018, .076, .125}, Dark)); ++sum.sills;
            for (double e : {-1., 1.}) { put(civ::Box, at(0, y + .014 + h, v0 + e * .163), side, Y, in, {l, h, .012}, Timber); put(civ::Box, at(e * (l - .012), y + .014 + h, v0), side, Y, in, {.012, h, .151}, Timber); }
            put(civ::Box, at(0, y + .014 + h - .015, v0), side, Y, in, {l - .024, h - .015, .151}, Earth); return; } }
    out.push_back(board(at(0, y, wall + deep / 2), side, in, {half, .014, deep / 2}, c.wealth > .5f ? Bark : Timber)); for (double e : {-.7, .7}) out.push_back(board(at(e * half, y - .07, wall + .06), side, in, {.015, .056, .055}, Dark)); ++sum.sills;
    const auto pot = [&](double u, double v, double r) { const double h = r * 1.5; static const int M[4] = {Clay, Clay, Ceramic, Indigo}; const size_t none_ = out.size(), before_ = sum.things; put(Cylinder, at(u, y + .014 + h / 2, v), side, Y, in, {r, h / 2, r}, M[d.n(4)]); const size_t bare_ = out.size(), things_ = sum.things; const double q = d.r(.10f, .24f); const int stems = 1 + d.n(3); double a = d.u(), b = d.u();
        const int kind = d.n(3); for (int i = 0; i < stems + 2; ++i) { a = d.u(); b = d.u(); const double side_ = (a - .5) * (kind == 2 ? 3.4 : 2.2) * r, rise_ = kind == 2 ? q * (.5 - .9 * b) : q * (.5 + .5 * b), fore = (d.u() - .5) * r * 1.8; const P f = at(u + side_ * .25, y + h, v + fore * .3), e_ = at(u + side_, y + .014 + h + rise_, v + fore); const P w = (e_ - f).unit(); P s = P{w.y, -w.x, 0}; s = s.size() > .1 ? s.unit() : side; const P z{s.y * w.z - s.z * w.y, s.z * w.x - s.x * w.z, s.x * w.y - s.y * w.x}; put(Cylinder, (e_ + f) * .5, s, w, z, {.0025, (e_ - f).size() / 2, .0025}, Olive);
            const int leaves = 2 + d.n(2); for (int j = 0; j < leaves; ++j) { const double g = .25 + .75 * (j + 1.) / leaves, l = d.r(.022f, .042f) * (kind == 1 ? .7 : 1); const double o = (j & 1 ? 1. : -1.) * l * .8; const P c_ = f + (e_ - f) * g + s * o; put(Oval, c_, (s * (j & 1 ? 1. : -1.) + w * .5).unit(), (w - s * ((j & 1 ? 1. : -1.) * .5)).unit(), z, {l, l * .42, .0035 + .004 * b}, j == leaves - 1 && kind == 1 && i % 2 ? (d.odds(.5f) ? Rose : Saffron) : Olive); } } if (!sillPlants()) { out.resize(sillPots() ? bare_ : none_); sum.things = sillPots() ? things_ : before_; } };
    // a third of the sills stay empty, a third hold one to three things standing together, only the rest are used all along
    const float full_ = d.u(); const double from_ = d.u(), long_ = d.r(.12f, .5f); double u0 = -half + .09, u1 = half - .07; if (full_ < .35f) u1 = u0; else if (full_ < .72f) { u0 += from_ * std::max(0., u1 - u0 - long_); u1 = std::min(u1, u0 + long_); }
    for (double u = u0; u < u1;) { const float q = d.u(); const double v = wall + deep * .55; if (q < .28f) { u += .16 + .15 * d.u(); continue; }      // a sill is never full
        if (q < .55f) { const double r = d.r(.05f, .08f); pot(u, v, r); u += 2 * r + .10; }
        else if (q < .72f) { const double h = d.r(.05f, .11f), r = d.r(.03f, .05f); static const int M[5] = {Ceramic, Olive, Copper, Clay, Indigo}; put(Cylinder, at(u, y + .014 + h, v), side, Y, in, {r, h, r}, M[d.n(5)]); put(Cylinder, at(u, y + .014 + 2 * h + .012, v), side, Y, in, {r * .8, .012, r * .8}, Bark); u += 2 * r + .05; }
        else if (q < .88f) { static const int M[6] = {Indigo, Rust, Olive, Saffron, Bark, Bone}; for (int i = 0, m = 3 + d.n(5); i < m && u < half - .04; ++i) { const double t = d.r(.010f, .022f), h = d.r(.08f, .12f); put(civ::Box, at(u + t, y + .014 + h, v), side, Y, in, {t - .001, h, .07}, M[d.n(6)]); u += 2 * t; } u += .06; }
        else { const double w = d.r(.05f, .09f); put(civ::Box, at(u, y + .054, v), side, Y, in, {w, .04, .06}, climate == 2 ? Rust : Timber); put(Oval, at(u, y + .10, v), side, Y, in, {w * .8, .03, .05}, climate == 0 ? Wool : Saffron); u += 2 * w + .05; } }
    // hung from the head: herbs in the hills, wool in the cold, floats and dried fish by the shore
    const double head = mid.y + tall / 2 - .03; const int many = int(wide / .5); for (int i = 0; i < many; ++i) { if (d.odds(.45f)) continue; const double u = -half + (i + .3 + .4 * d.u()) * 2 * half / many, l = d.r(.08f, .2f), v = wall + .06; if (tall < .9 || n.at(at(u, head - l, v)) || !n.at(at(u, head + .10, v))) continue;
        put(Cylinder, at(u, head + .02 - l / 2, v), side, Y, in, {.003, l / 2 + .02, .003}, Wool); const double r = d.r(.035f, .06f); if (climate == 2) { if (d.odds(.5f)) put(Oval, at(u, head - l - r, v), side, Y, in, {r, r, r}, d.odds(.5f) ? Olive : Indigo); else for (int k = 0; k < 3; ++k) put(Oval, at(u + (k - 1) * .035, head - l - .07, v), side, Y, in, {.014, .075, .008}, Plate); } else { put(Oval, at(u, head - l - .07, v), side, Y, in, {r * .8, .085, r * .6}, climate == 0 ? (d.odds(.5f) ? Wool : Saffron) : (d.odds(.7f) ? Olive : Saffron)); } }
}
// Painted and stained furniture instead of one pale metal or one pale board for a whole street.
inline int homeMat(open_rooms::Stuff s, float t, const Life& c, int fallback) {
    using S = open_rooms::Stuff; const int pick = int((t * 7 + c.place * 3 + c.street) * 1.) % 4; const int climate = c.mean < 6 ? 0 : c.mean > 23 ? 2 : 1;
    if (s == S::Metal) { static const int M[3][4] = {{Dark, Copper, Dark, Rust}, {Olive, Dark, Copper, Rust}, {Rust, Indigo, Bark, Olive}}; return M[climate][pick]; }
    if (s == S::Board) { static const int M[3][4] = {{Bark, Timber, Rust, Timber}, {Timber, Bark, Olive, Timber}, {Timber, Indigo, Ochre, Bark}}; return M[climate][pick]; }
    if (s == S::Enamel && fallback == Hull) return climate == 2 ? Sage : Bone; return fallback;
}
}  // namespace civ::home_rooms
