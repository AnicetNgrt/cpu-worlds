// Curtains of the furnished homes: narrow pieces that carry their bend, so a fold is shaded round, and the lamp behind them shines through.
// A piece: Box, s[7] = MARK, s[0] and s[1]: angle between the cloth and the piece at its -u and +u end, about its own upright axis.
// The kit's own curtains let .22 of the light through, dyed by the cloth; the same number here. put-curtain.py brings it into civ-city.cpp.
#pragma once
#ifndef CIV_CURTAIN_HPP      // engine and house kit each hold a copy of this file
#define CIV_CURTAIN_HPP
#if __has_include("civ/structure/sure.hpp")
#include "civ/structure/sure.hpp"
#else
#include "sure.hpp"
#endif
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>
namespace civ::curtain {
inline constexpr double MARK = 5127.5, THROUGH = .22;
template <class Body> bool is(const Body& s) { return s && s->s[7] == MARK; }      // a pointer or the slim store's handle
// The normal of the bent cloth where the piece was hit; ln: normal of the flat piece, both in the part's axes.
inline double fade(double px) { const double q = std::clamp((px - .008) / .020, 0., 1.); return q * q * (3 - 2 * q); }      // 0: every fold is seen, 1: one even cloth
template <class P, class Solid> P whole(const Solid& s) { return s.w * sure::cos(s.s[2]) - s.u * sure::sin(s.s[2]); }
template <class Solid, class P> P round(const Solid& s, P local, P ln, double px = 0) {      // curtfold.py: px = size of a pixel there in metres; s[2] = angle of the whole cloth to this piece
    if (std::abs(ln.dot(s.w)) < .5) return ln; const double k = std::clamp((local - s.c).dot(s.u) / s.h.x * .5 + .5, 0., 1.), far = fade(px), bend = s.s[0] + (s.s[1] - s.s[0]) * k, a = bend + (s.s[2] - bend) * far, side = ln.dot(s.w) > 0 ? 1 : -1;
    return (s.w * sure::cos(a) - s.u * sure::sin(a)) * side;      // the cloth runs along u cos a + w sin a (w = u x up points into the room), so this stands square on it
}
// A lamp of a home carries its own colour: s[7] = LAMP, s[0..2] = colour of brightness 1.
inline constexpr double LAMP = 5128.5;
template <class Solid> bool lampMark(const Solid& s) { return s.s[7] == LAMP; }
// warm 0..1: from a yellow-white kitchen globe to a deep orange bedside lamp
template <class Solid> void colour(Solid& s, double warm) { const double r = 1, g = .74 - .17 * warm, b = .44 - .19 * warm, l = .2126 * r + .7152 * g + .0722 * b; s.s[0] = r / l; s.s[1] = g / l; s.s[2] = b / l; s.s[7] = LAMP; }
// Lamps by cells of 6 m, made once when the place is loaded.
struct Lamps {
    static constexpr double cell = 6; std::unordered_map<std::uint64_t, std::vector<int>> at;
    static long of(double v) { return long(std::floor(v / cell)); }
    static std::uint64_t key(long x, long y, long z) { return std::uint64_t(x & 0x1fffff) << 42 | std::uint64_t(y & 0x1fffff) << 21 | std::uint64_t(z & 0x1fffff); }
    template <class Spots> void make(const Spots& all) { at.clear(); for (size_t i = 0; i < all.size(); ++i) at[key(of(all[i].at[0]), of(all[i].at[1]), of(all[i].at[2]))].push_back(int(i)); }
    // Light that comes through at p from the lamps behind it (n points to the eye's side), 1 = 250 lux on white. on(i): does lamp i burn; free(from, to): nothing in between. At most the 4 strongest are asked for their way.
    template <class Spots, class P, class On, class Free> P behind(const Spots& all, P p, P n, const On& on, const Free& free) const {
        struct One { double e; int i; } best[4]; int m = 0;
        for (long x = of(p.x - 5); x <= of(p.x + 5); ++x) for (long y = of(p.y - 3); y <= of(p.y + 3); ++y) for (long z = of(p.z - 5); z <= of(p.z + 5); ++z) { const auto c = at.find(key(x, y, z)); if (c == at.end()) continue;
            for (int i : c->second) { const auto& l = all[size_t(i)]; if (l.edge > -1) continue; const P d = P{l.at[0], l.at[1], l.at[2]} - p; const double r2 = d.dot(d), c_ = -d.dot(n); if (c_ <= 0 || r2 > 25 || !on(i)) continue; const double e = c_ / std::sqrt(r2) / std::max(r2, .01) * (l.power[0] + l.power[1] + l.power[2]);
                int k = m < 4 ? m++ : 4; while (k > 0 && (best[k - 1].e < e || (best[k - 1].e == e && best[k - 1].i > i))) { if (k < 4) best[k] = best[k - 1]; --k; } if (k < 4) best[k] = {e, i}; } }
        P sum{0, 0, 0}; for (int k = 0; k < m; ++k) { const auto& l = all[size_t(best[k].i)]; const P to{l.at[0], l.at[1], l.at[2]}, d = to - p; const double r = d.size(); if (!free(p - n * .006, d * (1 / r), r - l.size - .02)) continue; const double e = -d.dot(n) / r / std::max(r * r, .01); sum = sum + P{l.power[0], l.power[1], l.power[2]} * e; }
        return sum;
    }
};
}  // namespace civ::curtain
#endif
