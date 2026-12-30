// Clear window glass before real rooms. The kit's Pane shows an invented room; where a room is furnished its panes leave the house's part and stand in a layer of their own
// that only the eye's ray asks. So lamps, daylight and shadows go through, and the eye sees what is really there, dimmed and mirrored by two faces of glass.
#ifndef CIV_CLEAR_GLASS
#define CIV_CLEAR_GLASS
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <utility>
#include <vector>
namespace civ::glass {
constexpr double MARK = -77;                                                  // in Solid::s[7] of a pane before a furnished room (home-put.hpp sets it)
inline std::map<int, int>& layer() { static std::map<int, int> all; return all; }      // part of a house -> part with its glass
inline bool bodies() { static const bool v = [] { const char* e = std::getenv("PERI_CIV_GLASSBODY"); return e && *e == '1'; }(); return v; }      // the run that writes the walls: panes stay where people meet them
template <class Solids, class Part> Part take(Solids& all) {                  // before the house becomes a part: takes the marked panes out
    Part g; if (bodies()) { for (auto& q : all) if (q.s[7] == MARK) q.s[7] = 0; return g; } Solids rest; rest.reserve(all.size()); for (auto& q : all) if (q.s[7] == MARK) { q.s[7] = 0; g.solid.push_back(q); } else rest.push_back(q); if (!g.solid.empty()) all = std::move(rest); return g;
}
// All glass of a place as one part; -1 without any. Walks the same tree as lampsOf().
template <class Kit, class V, class Copy> void gather(const Kit& kit, int which, V at, V u, V v, V w, std::vector<Copy>& out, int deep = 0) {
    const auto turn = [&](V e) { return u * e.x + v * e.y + w * e.z; };
    if (const auto i = layer().find(which); i != layer().end() && i->second >= 0) { Copy c; c.part = i->second; c.at = at; c.sx = u.size(); c.sy = v.size(); c.sz = w.size(); c.u = u * (1 / c.sx); c.v = v * (1 / c.sy); c.w = w * (1 / c.sz); out.push_back(c); }
    if (deep < 12) for (const Copy& c : kit.lib.f.part[size_t(which)].copy) gather<Kit, V, Copy>(kit, c.part, at + turn(c.at), turn(c.u * c.sx), turn(c.v * c.sy), turn(c.w * c.sz), out, deep + 1);
}
inline double through(double cosine) { const double c = std::min(1., std::abs(cosine)), m = 1 - c; return 1 - (.08 + .92 * m * m * m * m * m); }      // as civ-city.cpp has it for its own panes
}  // namespace civ::glass
#endif
