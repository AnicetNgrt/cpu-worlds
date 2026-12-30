#pragma once
// Two bodies must not show the same face: where they do, chance decides which one a ray meets, and it flickers.
// untie() finds faces of one part that lie in one plane, look the same way and overlap, and moves the smaller one 2 mm out. Bodies of placed parts count: there the whole copy moves.
#include "steps.hpp"
#include <algorithm>
#include <cmath>
#include <vector>
namespace civ {
struct Untie {
    struct Face { int axis, sign, own; double at, lo[2], hi[2]; int mat; bool copy; double area() const { return (hi[0] - lo[0]) * (hi[1] - lo[1]); } };
    static double get(const P& p, int i) { return i == 0 ? p.x : i == 1 ? p.y : p.z; }
    static double& ref(P& p, int i) { return i == 0 ? p.x : i == 1 ? p.y : p.z; }
    static void faces(const Solid& s, const P& at, const P& u, const P& v, const P& w, int own, bool copy, std::vector<Face>& out) {      // u, v, w: the copy's axes with their scale
        if ((s.kind != Box && s.kind != Loft && s.kind != Cylinder) || s.mat == Leaf) return; const auto to = [&](P q) { return u * q.x + v * q.y + w * q.z; }; const P c = at + to(s.c), d[3] = {to(s.u) * s.h.x, to(s.v) * s.h.y, to(s.w) * s.h.z}; double r[3]; bool straight = true;
        for (int i = 0; i < 3; ++i) { r[i] = 0; int big = 0; for (int k = 0; k < 3; ++k) { const double e = std::abs(get(d[k], i)); r[i] += e; big += e > 1e-7; } straight &= big == 1; }
        if (!straight || s.kind != Box) {      // turned about the upright, tapered or round: only its flat top counts, with the rectangle round it
            const P up = d[1].unit(); if (up.y < 1 - 1e-9) return; out.push_back({1, 1, own, c.y + std::abs(d[1].y), {c.z - r[2], c.x - r[0]}, {c.z + r[2], c.x + r[0]}, s.mat, copy}); return; }
        for (int i = 0; i < 3; ++i) for (int g : {-1, 1}) { const int p = (i + 1) % 3, q = (i + 2) % 3; out.push_back({i, g, own, get(c, i) + g * r[i], {get(c, p) - r[p], get(c, q) - r[q]}, {get(c, p) + r[p], get(c, q) + r[q]}, s.mat, copy}); }
    }
    static void gather(const Forest& f, int part, P at, P u, P v, P w, int own, std::vector<Face>& out, int depth = 0) {
        const auto to = [&](P q) { return u * q.x + v * q.y + w * q.z; }; for (const Solid& s : f.part[size_t(part)].solid) faces(s, at, u, v, w, own, true, out);
        if (depth < 3) for (const Copy& c : f.part[size_t(part)].copy) gather(f, c.part, at + to(c.at), to(c.u) * c.sx, to(c.v) * c.sy, to(c.w) * c.sz, own, out, depth + 1);
    }
    static int run(const Forest& f, std::vector<Solid>& all, std::vector<Copy>& copies, int rounds = 12) {      // eight rounds for real overlaps, 2 mm each; then four for the hairlines those moves leave, half a millimetre each. So nothing wanders: House::fill must still meet within 12 mm
        int left = 0;
        for (int round = 0; round < rounds; ++round) {
            std::vector<Face> e; for (size_t i = 0; i < all.size(); ++i) faces(all[i], {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, int(i), false, e); for (size_t i = 0; i < copies.size(); ++i) { const Copy& c = copies[i]; gather(f, c.part, c.at, c.u * c.sx, c.v * c.sy, c.w * c.sz, int(i), e); }
            std::sort(e.begin(), e.end(), [](const Face& p, const Face& q) { return p.axis != q.axis ? p.axis < q.axis : p.sign != q.sign ? p.sign < q.sign : p.at != q.at ? p.at < q.at : p.copy != q.copy ? p.copy < q.copy : p.own < q.own; }); left = 0;
            std::vector<char> solid(all.size() * 3, 0), copy(copies.size() * 3, 0);
            for (size_t i = 0; i < e.size(); ++i) for (size_t j = i + 1; j < e.size() && e[j].axis == e[i].axis && e[j].sign == e[i].sign && e[j].at - e[i].at < 4e-4; ++j) {
                if (e[i].copy == e[j].copy && e[i].own == e[j].own) continue; bool over = true; for (int k = 0; k < 2; ++k) over &= std::min(e[i].hi[k], e[j].hi[k]) - std::max(e[i].lo[k], e[j].lo[k]) > (round < 8 ? .004 : 1e-5); if (!over) continue;
                ++left; const Face& s = e[i].copy && e[j].copy ? (e[i].own > e[j].own ? e[i] : e[j]) : e[i].area() < e[j].area() - 1e-9 ? e[i] : e[j];      // two copies: always the later one, else both move and stay together
                const size_t id = size_t(s.own) * 3 + size_t(s.axis); const double by = round < 8 ? .002 + .0006 * (round % 3) : .0005;
                if (s.copy) { if (!copy[id]++) ref(copies[size_t(s.own)].at, s.axis) += s.sign * by; }
                else if (!solid[id]++) { Solid& q = all[size_t(s.own)]; ref(q.c, s.axis) += s.sign * by / 2; for (auto [a, h] : {std::pair<P*, double*>{&q.u, &q.h.x}, {&q.v, &q.h.y}, {&q.w, &q.h.z}}) if (std::abs(get(*a, s.axis)) > .5) *h += by / 2; }
            }
            if (!left) { if (round >= 8) break; round = 7; }
        }
        return left;
    }
};
// Stores a finished part, with no two bodies sharing a visible face.
inline int stow(Forest& f, Build& b) { Untie::run(f, b.all, b.copies); return f.add(b.take()); }
}
