// All lamps and glowing surfaces of the world in one tree. Places in space keep a short list of what lights them: single lamps nearby, sums of many far away.
#pragma once
#include "walk.hpp"
namespace cw::tri {
struct Glow { F3 at, power, aim; float radius, inner, outer; int place, left, right; bool shines; };  // power: lumens per colour. outer -2: a shining surface. left < 0: a single one. shines: a surface whose light its own object already stores
struct LampList { std::vector<float> x, y, z, r, g, b, ax, ay, az, inner, scale, soft; std::vector<int> place; std::vector<char> shines; int count = 0; V3 center; };
struct Lamps {
  std::vector<Glow> all; std::vector<int> tops; V3 center{}; Cache<LampList> cells; F3 far_at{}; float far_radius = 0;
  void open(const World& w) {
    if (w.built.empty()) return; center = w.built[0].at; all.clear(); tops.clear();
    for (size_t p = 0; p < w.built.size(); p++) {
      for (bool shines : {false, true}) {
      const Instance& n = w.built[p]; std::vector<int> items;
      for (auto& l : n.model->lamps) { if ((l.cos_outer < -1.5f) != shines) continue; auto turn = [&](F3 v) { return F3{dot(n.row[0], v), dot(n.row[1], v), dot(n.row[2], v)}; }; float m = std::max({l.color.x, l.color.y, l.color.z, 1e-6f}); items.push_back(int(all.size())); all.push_back({narrow(n.at - center) + turn(l.at), l.color * (l.lumens / m), dot(l.aim, l.aim) > 0 ? unit(turn(l.aim)) : F3{}, 0.1f, l.cos_inner, l.cos_outer, int(p), -1, -1, shines}); }
      if (items.empty()) continue;
      std::function<int(int, int)> join = [&](int a, int b) -> int {
        if (b - a == 1) return items[a]; std::vector<std::pair<int, int>> runs; divide(items, a, b, (b - a + 1) / 2, 0.5f, [&](int i) { return all[i].at; }, runs); int l = join(runs[0].first, runs[0].second), r = join(runs[1].first, runs[1].second); Glow g{}; const Glow &x = all[l], &y = all[r]; g.power = x.power + y.power; float px = x.power.x + x.power.y + x.power.z, py = y.power.x + y.power.y + y.power.z, k = 1 / std::max(px + py, 1e-9f);
        g.at = x.at * (px * k) + y.at * (py * k); auto reach = [&](const Glow& q) { F3 d = q.at - g.at; return std::sqrt(dot(d, d)) + q.radius; }; g.radius = std::max(reach(x), reach(y)); g.place = x.place; g.shines = x.shines; g.left = l; g.right = r; g.inner = 1; g.outer = -1; all.push_back(g); return int(all.size()) - 1; };
      tops.push_back(join(0, int(items.size())));
      }
    }
    std::vector<Ball> b; for (int t : tops) b.push_back({all[t].at, all[t].radius}); if (b.empty()) return; Ball q = around(b); far_at = q.at; far_radius = q.r;
  }
  std::unique_ptr<LampList> list(V3 at, float size) const {
    auto out = std::make_unique<LampList>(); LampList& l = *out; l.center = at; F3 c = narrow(at - center); float reach = size * 0.87f; constexpr size_t MOST = 96;
    // Starts with whole objects and keeps splitting the group whose size matters most, so a full list is coarser but never loses light.
    struct Pick { float e, split; int i; }; std::vector<Pick> picks; auto later = [](const Pick& a, const Pick& b) { return a.split < b.split || (a.split == b.split && a.i > b.i); };
    auto add = [&](int i) {
      const Glow& g = all[i]; F3 d = g.at - c; float far = std::sqrt(dot(d, d)), near = std::max(far - reach - g.radius, 0.5f), e = std::max({g.power.x, g.power.y, g.power.z}) / 12.57f / (near * near); if (e < 0.0015f) return;
      if (g.left < 0 && g.outer > -1.5f && dot(g.aim, g.aim) > 0 && far > reach * 1.02f) { float cs = -dot(g.aim, d) / far, sn = std::sqrt(std::max(0.f, 1 - cs * cs)), a = std::min(1.f, reach / far), ca = std::sqrt(1 - a * a); if (cs * ca + sn * a < g.outer && cs < ca) return; }
      picks.push_back({e, g.left >= 0 && g.radius > (far - reach) * 0.22f ? e * std::min(g.radius / std::max(far - reach, 1.f), 4.f) : 0, i}); std::push_heap(picks.begin(), picks.end(), later);
    };
    for (int t : tops) add(t);
    while (!picks.empty() && picks[0].split > 0 && picks.size() < MOST) { int i = picks[0].i; std::pop_heap(picks.begin(), picks.end(), later); picks.pop_back(); add(all[i].left); add(all[i].right); }
    for (auto& p : picks) { const Glow& g = all[p.i]; F3 d = g.at - c; bool cone = g.left < 0 && dot(g.aim, g.aim) > 0; float share = cone ? (g.outer < -1.5f ? 0.25f : (1 - 0.5f * (g.inner + g.outer)) / 2) : 1, k = 1 / (12.566f * share);
      l.x.push_back(d.x); l.y.push_back(d.y); l.z.push_back(d.z); l.r.push_back(g.power.x * k); l.g.push_back(g.power.y * k); l.b.push_back(g.power.z * k); l.ax.push_back(g.aim.x); l.ay.push_back(g.aim.y); l.az.push_back(g.aim.z); l.place.push_back(g.place); l.shines.push_back(g.shines); l.soft.push_back(g.radius * g.radius + 0.04f);
      if (!cone) l.inner.push_back(1), l.scale.push_back(0); else if (g.outer < -1.5f) l.inner.push_back(0), l.scale.push_back(1); else l.inner.push_back(g.outer), l.scale.push_back(1 / std::max(g.inner - g.outer, 1e-3f)); }
    l.count = int(l.x.size()); return out;
  }
};
}  // namespace cw::tri
