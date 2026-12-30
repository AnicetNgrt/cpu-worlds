// What one sees of an upper room from the street below: a hanging lamp, a wall cupboard and a picture, placed where the lines of sight from the street really end.
// PERI_CIV_KEELROOM=1 switches it on, without it nothing is added. Three eyes stand 7 m before the window and 3 m below it; their rays go through the window into the furnished room.
// Works for upright walls and for the leaning ones under a keel or roof. Included by home-put.hpp after home-walls.hpp. Only + - * / sqrt decide; build with -ffp-contract=off.
#pragma once
#include "sure.hpp"
#include "steps.hpp"
#include "home-walls.hpp"
#include "civ-curtain.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
namespace civ::home_rooms {
inline bool streetView() { static const bool on = [] { const char* p = std::getenv("PERI_CIV_KEELROOM"); return p && *p == '1'; }(); return on; }
struct Seen { P at, in, side; double wide, tall; size_t home, room; };      // one window of an upper room
struct Shown3 { bool lamp = false, own = false, cupboard = false, picture = false; P bulb; double r = 0; };
// Foot and head of every flight of the house being furnished: nothing is hung where somebody walks up. Set by moveIn().
inline const std::vector<P>*& flightsNow() { static thread_local const std::vector<P>* q = nullptr; return q; }
inline bool onStair(P c, double wide) { const auto* s = flightsNow(); if (!s) return false; for (size_t i = 0; i + 1 < s->size(); i += 2) { const P a = (*s)[i], b = (*s)[i + 1]; if (c.y < a.y - .2 || c.y > b.y + 2.3) continue; const double dx = b.x - a.x, dz = b.z - a.z, l = dx * dx + dz * dz, t = l > 0 ? std::clamp(((c.x - a.x) * dx + (c.z - a.z) * dz) / l, 0., 1.) : 0; if (sure::hypot(c.x - a.x - dx * t, c.z - a.z - dz * t) < .75 + wide) return true; } return false; }
struct Street {
    struct Ray { P o, d; double t; }; std::vector<Ray> ray; Near n; Forest f; int id = 0, lost = 0, shut = 0; mutable int no[8] = {}; const Seen& w; double floor; std::vector<Solid>& out; Dice& d;
    Street(const Seen& w_, double floor_, const std::vector<Solid>& all, const std::vector<P>& reach, std::vector<Solid>& out_, Dice& d_) : w(w_), floor(floor_), out(out_), d(d_) {
        n.take(all, reach, all.size(), w.at + w.in * 3.9 + P{0, 1.2, 0}, {std::abs(w.in.x) * 4.2 + std::abs(w.side.x) * 4, 3.4, std::abs(w.in.z) * 4.2 + std::abs(w.side.z) * 4});
        Part p_; for (const Solid* s : n.q) p_.solid.push_back(*s); id = f.add(std::move(p_));
        for (int e = -1; e <= 1; ++e) { const P eye = w.at - w.in * 7 + w.side * (2.2 * e) + P{0, -3, 0};
            for (int i = -5; i <= 5; ++i) for (int k = -3; k <= 3; ++k) { const P p = w.at + w.side * (w.wide * .5 * i / 5.6) + P{0, w.tall * .5 * k / 3.6, 0}, q = (p - eye).unit(); const double along = q.dot(w.in), l = march(p, q, .12 / along, 7.6 / along); lost += l < 0; shut += l >= 0 && l <= .5; if (l > .5) ray.push_back({p, q, l}); } }
    }
    // why a window got nothing: PERI_HOME_SAY=1
    void say() const { if (!std::getenv("PERI_HOME_SAY")) return; int close = 0; double far = 0; for (const Ray& r : ray) { close += r.t < 1; far = std::max(far, r.t); } std::fprintf(stderr, "  sight: %zu of 231 rays reach the room, %d hit nothing, %d stop at the window; walls: %d uneven, %d too tight, %d good; pictures: %d uneven, %d open behind, %d too tight, %d good; %d end within 1 m, farthest %.2f; window %.2f x %.2f, %.2f over the floor; bodies near %zu\n", ray.size(), lost, shut, no[0], no[1], no[2], no[3], no[4], no[5], no[6], close, far, w.wide, w.tall, w.at.y - floor, n.q.size()); }
    // Exact, as the picture itself: steps would jump through a skin of 3 cm. Panes let the look through where glass is true
    double march(P o, P q, double from, double to, bool glass = true) const { for (int turn = 0; turn < 6 && from < to; ++turn) { Found g; g.t = to - from; if (!f.trace(id, o + q * from, q, 1e-4, g)) return -1; if (!(glass && g.what && g.what->mat == Pane)) return from + g.t; from += g.t + .002; } return -1; }
    bool empty(P c, P u, P v, P z, P h) const { const int a = std::max(1, int(h.x / .07)), b = std::max(1, int(h.y / .07)), e = std::max(1, int(h.z / .07)); for (int i = -a; i <= a; ++i) for (int j = -b; j <= b; ++j) for (int k = -e; k <= e; ++k) if (n.at(c + u * (h.x * i / a) + v * (h.y * j / b) + z * (h.z * k / e))) return false; return true; }
    int sees(P c, P u, P v, P z, P h) const { int sum = 0; for (const Ray& r : ray) { double a = 0, b = r.t + .05; const P o = c - r.o; for (int k = 0; k < 3; ++k) { const P x = k == 0 ? u : k == 1 ? v : z; const double s = k == 0 ? h.x : k == 1 ? h.y : h.z, g = x.dot(r.d), f = x.dot(o); if (std::abs(g) < 1e-9) { if (std::abs(f) > s) b = -1; continue; } const double p = (f - s) / g, q = (f + s) / g; a = std::max(a, std::min(p, q)); b = std::min(b, std::max(p, q)); } sum += b > a; } return sum; }
    void add(int kind, P c, P u, P v, P z, P h, int mat) { Solid s; s.kind = std::int16_t(kind); s.c = c; s.u = u; s.v = v; s.w = z; s.h = h; s.mat = mat; out.push_back(s); }
    // The wall round a point: how far it lies along N at five places. False where it is no even surface (door, beam, corner).
    struct Wall { double mid, lean, slant, least, most, uneven; };      // ribs and lapped plates: uneven by some centimetres
    bool wall(P h, P N, P A, double a, double b, Wall& r) const { double t[3][3]; r.least = 1e9; r.most = -1e9; for (int i = -1; i <= 1; ++i) for (int k = -1; k <= 1; ++k) { const P o = h - N * .55 + A * (a * i) + P{0, b * k, 0}; if (n.at(o)) return false; const double l = march(o, N, 0, 1.1, false); if (l < 0) return false; t[i + 1][k + 1] = l - .55; r.least = std::min(r.least, l - .55); r.most = std::max(r.most, l - .55); }
        r.mid = t[1][1]; r.lean = (t[1][2] - t[1][0]) / (2 * b); r.slant = (t[2][1] - t[0][1]) / (2 * a); r.uneven = 0; for (int i = -1; i <= 1; ++i) for (int k = -1; k <= 1; ++k) r.uneven = std::max(r.uneven, std::abs(t[i + 1][k + 1] - r.mid - r.lean * b * k - r.slant * a * i)); return true; }
    bool lamp(double lm, Shown3& s) {      // hung a little behind the window, where the middle eye looks through its upper half; the cord goes up to the real ceiling
        const double r = std::sqrt(lm / (39.48 * 2500.)); int best = 0; P at_, top_;
        for (double in = .8; in < 2.3; in += .15) for (int i = -2; i <= 2; ++i) for (int k = -1; k <= 2; ++k) { const P p = w.at + w.side * (w.wide * .16 * i) + w.in * in + P{0, w.tall * .16 * k + 3. / 7 * in, 0}; if (p.y < floor + 1.85) continue; const double up = march(p + P{0, r + .05, 0}, {0, 1, 0}, 0, 4, false); if (up < .06) continue;
            if (!empty(p, w.side, {0, 1, 0}, w.in, {.17, .12, .17})) continue; const int q = sees(p, w.side, {0, 1, 0}, w.in, {.10, .08, .10}); if (q > best) { best = q; at_ = p; top_ = p + P{0, r + .05 + up, 0}; } }
        if (best < 3) return false; const P Y{0, 1, 0}; Solid b; b.kind = Oval; b.c = at_; b.u = w.side; b.v = Y; b.w = w.in; b.h = {r, r, r}; b.mat = civ::Lamp; out.push_back(b); const double c0 = at_.y + r + .02;
        add(Cylinder, {at_.x, c0, at_.z}, w.side, Y, w.in, {.13, .012, .13}, d.odds(.5f) ? int(Copper) : int(Olive)); add(Cylinder, {at_.x, c0 + .03, at_.z}, w.side, Y, w.in, {.04, .02, .04}, Dark); add(Cylinder, {at_.x, (c0 + .04 + top_.y) / 2, at_.z}, w.side, Y, w.in, {.005, (top_.y - c0 - .04) / 2, .005}, Dark); s.bulb = at_; s.r = 1.3 * r + .01; return true;
    }
    template <class F> void walls(F f) const { for (size_t i = 0; i < ray.size(); ++i) { const P h = ray[i].o + ray[i].d * ray[i].t; if (h.y < floor + 1.2) continue; for (int e = 0; e < 3; ++e) { const P N = e == 0 ? w.in : w.side * (e == 1 ? 1. : -1.); f(h, N, e == 0 ? w.side : w.in); } } }
    bool cupboard() { return cupboard(1) || cupboard(.75); }
    bool picture() { return picture(1) || picture(.65); }
    bool cupboard(double size) {      // upright, its back against the wall; under a leaning wall the upper edge touches it
        const double a = size * d.r(.32f, .42f), b = size * d.r(.26f, .34f), deep = d.r(.12f, .15f); int best = 0; P at_, N_, A_; const P Y{0, 1, 0};
        walls([&](P h, P N, P A) { Wall q; if (!wall(h, N, A, a, b, q) || q.uneven > .16 || std::abs(q.slant) > .12 || q.most - q.least > .42) { ++no[0]; return; } const P c = h + N * (q.least - .006 - deep); if (onStair(c, .15) || c.y - b < floor + 1.15 || !empty(c - N * .01, A, Y, N, {a, b, deep - .004}) || !empty(c - N * (deep + .25), A, Y, N, {a * .8, b * .8, .2})) { ++no[1]; return; } ++no[2]; const int g = sees(c, A, Y, N, {a, b, deep}); if (g > best) { best = g; at_ = c; N_ = N; A_ = A; } });
        if (best < 4) return false; const int body = d.odds(.5f) ? int(Bark) : int(Timber), door = d.odds(.4f) ? int(Sage) : d.odds(.5f) ? int(Indigo) : int(Ochre); add(civ::Box, at_, A_, Y, N_, {a, b, deep}, body); add(civ::Box, at_ + P{0, b + .012, 0} - N_ * .01, A_, Y, N_, {a + .02, .012, deep + .01}, body);
        const P f = at_ - N_ * (deep + .009); for (double e : {-1., 1.}) { add(civ::Box, f + A_ * (e * a / 2), A_, Y, N_, {a / 2 - .008, b - .012, .009}, door); add(civ::Box, f + A_ * (e * a / 2) - N_ * .010, A_, Y, N_, {a / 2 - .055, b - .06, .004}, body); add(Oval, f + A_ * (e * .03) - N_ * .018, A_, Y, N_, {.011, .011, .011}, Copper); }
        double u = -a + .08; const P top = at_ + P{0, b + .024, 0}; for (int i = 0; i < 3; ++i) { const double r = d.r(.04f, .07f), k = d.r(.05f, .10f); u += r + d.r(.02f, .14f); if (u + r > a - .02) break; static const int M[4] = {Clay, Ceramic, Copper, Olive}; const P c = top + A_ * u + P{0, k, 0}; const int m = M[d.n(4)]; if (empty(c, A_, Y, N_, {r, k, r})) add(Cylinder, c, A_, Y, N_, {r, k, r}, m); u += r; }
        return true;
    }
    bool picture(double size) {      // lies flat on the wall, also on a leaning one
        const double a = size * d.r(.24f, .36f), b = size * d.r(.19f, .27f); int best = 0; P at_, u_, v_, z_;
        walls([&](P h, P N, P A) { if (h.y - b < floor + 1.25 || onStair(h, .05)) return; Wall q; if (!wall(h, N, A, a, b, q) || q.uneven > .12 || std::abs(q.lean) > .9 || std::abs(q.slant) > .3) { ++no[3]; return; } const P u = (A + N * q.slant).unit(), v = (P{0, 1, 0} + N * q.lean).unit(); P z = u.cross(v).unit(); if (z.dot(N) < 0) z = z * -1.; const P v2 = z.cross(u).unit() * (z.cross(u).y < 0 ? -1. : 1.); double most = 0; const P c0 = h + N * q.mid; for (int i = -2; i <= 2; ++i) for (int k = -2; k <= 2; ++k) { const P o = c0 + u * (a * i / 2.) + v2 * (b * k / 2.) - z * .13; const double l = march(o, z, 0, .34, false); if (l < 0) { ++no[4]; return; } most = std::max(most, .13 - l); } const P c = c0 - z * (most + .012); if (!empty(c - z * .02, u, v2, z, {a, b, .015}) || !empty(c - z * .2, u, v2, z, {a * .8, b * .8, .12})) { ++no[5]; return; } ++no[6]; const int g = sees(c, u, v2, z, {a, b, .03}); if (g > best) { best = g; at_ = c; u_ = u; v_ = v2; z_ = z; } });
        if (best < 3) return false; const int frame = d.odds(.5f) ? int(Bark) : int(Copper); add(civ::Box, at_, u_, v_, z_, {a, b, .010}, frame); const double x = a - .035, y = b - .035, sea = y * d.r(-.5f, .1f); const auto layer = [&](double y0, double y1, double x0, double x1, double up, int m) { add(civ::Box, at_ + u_ * ((x0 + x1) / 2) + v_ * ((y0 + y1) / 2) - z_ * up, u_, v_, z_, {(x1 - x0) / 2, (y1 - y0) / 2, .0015}, m); };
        layer(-y, y, -x, x, .0110, Bone); const double e = .02; layer(sea, y - e, -x + e, x - e, .0125, d.odds(.5f) ? int(Saffron) : int(Rose)); layer(-y + e, sea, -x + e, x - e, .0125, Indigo); const double s = x * d.r(-.5f, .4f), k = y * .22; layer(sea - k * .6, sea + k * .2, s - k * 1.6, s + k * 1.6, .0140, Dark); layer(sea + k * .2, std::min(y - e - .01, sea + k * 2.6), s - k * .1, s + k * .9, .0140, Wool); return true;
    }
};
}  // namespace civ::home_rooms
