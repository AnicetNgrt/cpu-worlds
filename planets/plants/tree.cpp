#include "tree.hpp"
#include <algorithm>
namespace cw::plants {
namespace {
constexpr float GOLDEN = 2.39996323f;
struct Bud { int node; F3 dir; uint8_t order; bool awake; uint8_t age; float saved; };  // saved: growth gathered so far, in units
// Shadow of leaves on a coarse grid. Every leafy unit shades a widening pyramid below it.
struct Shadow {
  static constexpr int DEPTH = 5; static constexpr float SIZE = 0.4f;
  int n, h; std::vector<float> s;
  Shadow(float tall) : n(int(tall * 1.1f / SIZE) + 12), h(int(tall * 1.2f / SIZE) + 12), s(size_t(n) * n * h) {}
  float* cell(int x, int y, int z) { return x < 0 || y < 0 || z < 0 || x >= n || y >= n || z >= h ? nullptr : &s[(size_t(z) * n + y) * n + x]; }
  int col(float v) const { return int(std::floor(v / SIZE)) + n / 2; }
  void add(F3 p, float amount) {
    int x = col(p.x), y = col(p.y), z = int(p.z / SIZE);
    for (int q = 0; q <= DEPTH; q++, amount *= 0.6f) for (int v = y - q; v <= y + q; v++) for (int u = x - q; u <= x + q; u++) if (float* c = cell(u, v, z - q)) *c += amount / (q ? 1 + q * 0.5f : 1);
  }
  float at(F3 p) { float* c = cell(col(p.x), col(p.y), int(p.z / SIZE)); return c ? *c : 0; }
  F3 lighter(F3 p) {  // direction in which it gets lighter
    float a = SIZE; F3 g{at(p - F3{a, 0, 0}) - at(p + F3{a, 0, 0}), at(p - F3{0, a, 0}) - at(p + F3{0, a, 0}), at(p - F3{0, 0, a}) - at(p + F3{0, 0, a})};
    float l = length(g); return l > 1e-6f ? g * (1 / std::max(l, 0.3f)) : F3{};
  }
};
}  // namespace

Tree grow(const Species& k, uint64_t seed, int years, Site site) {
  Tree t{&k, years, seed, {}}; auto& w = t.wood;
  uint64_t count = 0; auto small = [&] { return float(disturbance(seed, 0, int64_t(count++), 7)); };
  w.push_back({{0, 0, 0}, 0, -1, 0, 0, 1, 255});
  std::vector<Bud> buds, next;
  for (int i = 0; i < k.stems; i++) { float out = i ? 0.75f * std::sqrt(float(i) / k.stems) : 0, round = i * GOLDEN + 0.5f * small(); buds.push_back({0, unit({out * std::cos(round) + 0.04f * small(), out * std::sin(round) + 0.04f * small(), 1}), uint8_t(i > 0), true, 0, 0}); }
  std::vector<float> gained, kept(1, 0.f); std::vector<int> leafy, size, place; Shadow shadow(site.tallest);
  float top = 0;
  for (int year = 1; year <= years; year++) {
    std::fill(shadow.s.begin(), shadow.s.end(), 0.f);
    for (auto& n : w) if (year - n.born <= k.leaf_years) shadow.add(n.at, k.shade);
    // In a wood the neighbours are as tall as this tree: they shade from the side, more with depth and with distance from the trunk.
    auto light = [&](F3 p) { float side = site.crowd * std::max(0.f, top - p.z) * (0.10f + 0.12f * std::hypot(p.x, p.y)); return std::exp(-0.5f * std::max(0.f, shadow.at(p) - k.shade) - side); };
    // Every branch lives from its own leaves (Sprugel and others 1991). When they get too little light, or animals reach them, it is lost. The trunk keeps the wood that fed it.
    size_t n = w.size(); gained.assign(n, 0); leafy.assign(n, 0); size.assign(n, 1); place.assign(n, 0); int alive = 0;
    for (size_t i = n; i-- > 0;) {
      if (year - w[i].born <= k.leaf_years) gained[i] += light(w[i].at), leafy[i]++;
      if (i) gained[w[i].parent] += gained[i], leafy[w[i].parent] += leafy[i], size[w[i].parent] += size[i];
    }
    for (size_t i = 0; i < n; i++) {
      bool gone = i && place[w[i].parent] < 0, lost = !gone && i && !w[i].main && year - w[i].born > 2 && (gained[i] < k.shed * leafy[i] || !leafy[i] || w[i].at.z < k.eaten);
      if (lost) kept[place[w[i].parent]] += 0.5f * std::pow(float(size[i]), 0.8f) * std::pow(k.tip, k.pipe);
      place[i] = gone || lost ? -1 : alive++;
    }
    for (size_t i = 0; i < n; i++) if (place[i] >= 0) { Node m = w[i]; if (i) m.parent = place[m.parent]; w[place[i]] = m; kept[place[i]] = kept[i]; }
    w.resize(alive); kept.resize(alive); next.clear();
    float tired = std::max(0.f, 1 - top / site.tallest);  // water reaches the top with more and more effort
    for (Bud d : buds) {
      d.node = place[d.node]; if (d.node < 0) continue;
      float lit = light(w[d.node].at); d.age++;
      d.saved += lit * (d.order ? k.branch * (0.35f + 0.65f * tired) * std::pow(0.85f, float(d.order - 1)) : tired) * (d.awake ? k.most : k.side * k.most) * (1 + 0.2f * small());
      int units = std::min(k.most, int(d.saved));
      if (units < 1) { if (d.awake || (d.age < 8 && lit > k.shed)) next.push_back(d); continue; }
      d.saved -= units; int node = d.node; F3 dir = d.dir;
      for (int u = 0; u < units; u++) {
        F3 p = w[node].at; dir = unit(dir + shadow.lighter(p) * k.turn + F3{0, 0, k.up[std::min<int>(d.order, 2)]} + F3{small(), small(), small()} * (d.order ? k.wander : 0.6f * k.wander));
        if (d.order && dir.z > 0) dir = unit({dir.x, dir.y, dir.z * (1 - k.roof * std::clamp(8 * p.z / site.tallest - 6.6f, 0.f, 1.f))});
        p = p + dir * k.step; if (d.order && p.z < k.eaten * (1.2f + 0.6f * small())) { units = 0; break; }
        w.push_back({p, 0, node, uint16_t(year), d.order, uint8_t(u || d.awake), 255}); kept.push_back(0); node = int(w.size()) - 1; top = std::max(top, p.z);
        bool end = u == units - 1; int sides = k.whorl ? (end ? (d.order ? 2 : k.whorl) : 2) : 1; F3 a = aside(dir), c = cross(dir, a);
        for (int b = 0; b < sides; b++) {
          float round = k.whorl && end ? 6.2831853f * b / sides + year * GOLDEN : (node + b) * GOLDEN; F3 out = a * std::cos(round) + c * std::sin(round);
          if (d.order && k.flat > 0) { F3 level = unit(cross({0, 0, 1}, dir)) * ((node + b) & 1 ? 1.f : -1.f); out = unit(out * (1 - k.flat) + level * k.flat); }
          float open = (k.angle + 8 * small()) * 0.01745329f; next.push_back({node, unit(dir * std::cos(open) + out * std::sin(open)), uint8_t(std::min(d.order + 1, 7)), false, 0, 0});
        }
      }
      if (units) next.push_back({node, dir, d.order, true, 0, d.saved});
    }
    buds.swap(next);
  }
  std::fill(shadow.s.begin(), shadow.s.end(), 0.f); for (auto& n : w) if (years - n.born < k.leaf_years) shadow.add(n.at, k.shade);
  // 166 of 255: rays from the leaves of five kinds of trees see 0.65 of what this shade alone would leave open.
  for (auto& n : w) n.open = uint8_t(166 * std::exp(-0.5f * std::max(0.f, shadow.at(n.at) - k.shade) - site.crowd * std::max(0.f, top - n.at.z) * 0.06f));
  // Thickness from the pipe model: a branch is as thick as all the twigs it feeds or ever fed.
  size_t n = w.size(); float tip = std::pow(k.tip, k.pipe); std::vector<float> area(kept.begin(), kept.end()), mass(n, 0.f); std::vector<F3> centre(n);
  std::vector<uint8_t> child(n, 0); for (size_t i = 1; i < n; i++) child[w[i].parent] = 1;
  for (size_t i = n; i-- > 0;) { if (!child[i]) area[i] += tip; w[i].radius = std::pow(area[i], 1 / k.pipe); if (i) area[w[i].parent] += area[i]; }
  // Branches bend under their own weight: turn = moment x length / (stiffness x r^4 pi/4), with green wood of 9 GPa and 900 kg/m3.
  // New wood sets in the bent shape and carries the later weight, so the bend is less than for a rod that is loaded at once: chosen 2.5 times less.
  for (size_t i = n; i-- > 1;) {
    F3 a = w[w[i].parent].at, b = w[i].at; float m = 3.14159f * w[i].radius * w[i].radius * length(b - a) * 900 + (years - w[i].born < k.leaf_years ? 0.02f : 0);
    centre[i] = centre[i] + (a + b) * (m / 2); mass[i] += m; centre[w[i].parent] = centre[w[i].parent] + centre[i]; mass[w[i].parent] += mass[i];
  }
  std::vector<F3> from(n); for (size_t i = 0; i < n; i++) from[i] = w[i].at;
  struct Turn { F3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}; }; std::vector<Turn> r(n);
  for (size_t i = 1; i < n; i++) {
    int p = w[i].parent; Turn m = r[p]; F3 way = from[i] - from[p];
    if (w[i].order) {
      F3 arm = centre[i] * (1 / mass[i]) - from[p]; float reach = std::hypot(arm.x, arm.y), stiff = 2.5f * 9e9f * 0.7854f * std::pow(w[i].radius, 4.f), angle = std::min(0.12f, mass[i] * 11.7f * reach * length(way) / stiff);
      F3 now = unit(m.x * way.x + m.y * way.y + m.z * way.z), axis = cross(now, {0, 0, -1}); float s = length(axis);
      if (s > 1e-3f) { axis = axis * (1 / s); angle = std::min(angle, std::asin(std::min(1.f, s)) * 0.5f); m = {turn(m.x, axis, angle), turn(m.y, axis, angle), turn(m.z, axis, angle)}; }
    }
    r[i] = m; w[i].at = w[p].at + m.x * way.x + m.y * way.y + m.z * way.z; w[i].at.z = std::max(w[i].at.z, 0.05f);
  }
  return t;
}

Mesh shape(const Tree& t, float keep, float thinnest) {
  const Species& k = *t.kind; const auto& w = t.wood; Mesh m; std::vector<uint32_t> ring(w.size()); std::vector<uint8_t> sides(w.size()); std::vector<F3> across(w.size());
  auto circle = [&](F3 at, F3 dir, F3 side, float r, int n) { F3 up = cross(dir, side); uint32_t first = uint32_t(m.at.size()); for (int i = 0; i < n; i++) { float a = 6.2831853f * i / n; F3 o = side * std::cos(a) + up * std::sin(a); m.point(at + o * r, o); } return first; };
  for (size_t i = 1; i < w.size(); i++) {
    const Node &b = w[i], &a = w[b.parent]; F3 dir = unit(b.at - a.at), side = across[b.parent]; side = side - dir * dot(side, dir); side = length(side) > 0.1f ? unit(side) : aside(dir); across[i] = side;
    if (b.radius < thinnest) continue;
    m.open = b.open;
    int n = b.radius > 0.08f ? 14 : b.radius > 0.03f ? 8 : b.radius > 0.008f ? 5 : 3; uint32_t low;
    if (b.main && b.parent && sides[b.parent] == n) low = ring[b.parent];
    else low = circle(a.at, dir, side, b.parent ? std::min(a.radius, b.radius * 1.25f) : b.radius * 1.5f, n);  // a trunk is wider at its foot, where the roots begin
    uint32_t high = circle(b.at, dir, side, b.radius, n); ring[i] = high; sides[i] = uint8_t(n); uint8_t cm = uint8_t(std::min(255.f, b.radius * 1000));
    for (int s = 0; s < n; s++) { uint32_t e = (s + 1) % n; m.triangle(low + s, low + e, high + e, BARK, cm); m.triangle(low + s, high + e, high + s, BARK, cm); }
  }
  float grown = 1 / std::sqrt(keep);  // fewer but larger leaves: the same area
  for (size_t i = 1; i < w.size(); i++) {
    if (t.years - w[i].born >= k.leaf_years) continue;
    F3 a = w[w[i].parent].at, along = w[i].at - a, dir = unit(along), side = across[i], up = cross(dir, side); m.open = w[i].open;
    const int count = int(k.leaves * keep + rank(t.seed, i)), first = int(rank(t.seed ^ i, 0) * k.leaves);  // a coarser tree keeps the first of a fixed order, spread along the shoot
    for (int j = 0; j < count; j++) {
      const int l = (first + j * 1009) % k.leaves;
      float f = (l + 0.5f) / k.leaves, round = (i * 5 + l) * GOLDEN, some = rank(t.seed + i, l + 1000); F3 out = side * std::cos(round) + up * std::sin(round);
      if (k.leaf == NEEDLES) {  // needles stand around the shoot and its short side shoots, turned upward and forward
        int row = l % 7; F3 base = a + along * f, n = dir;
        if (row) { F3 flat = unit(cross({0, 0, 1}, dir)) * (row & 1 ? 1.f : -1.f); n = unit(dir * 0.65f + flat + F3{0, 0, -k.hang}); base = a + along * ((row - 0.5f) / 6) + n * (k.twiglet * f * (0.6f + 0.4f * rank(t.seed + i, row))); }
        F3 s = aside(n), o = s * std::cos(round) + cross(n, s) * std::sin(round), way = unit(o + n * 0.8f + F3{0, 0, 0.35f}), wide = unit(cross(way, n)) * (k.leaf_width * 0.5f * std::pow(keep, -0.7f)), face = unit(cross(wide, way)), tip = base + way * (k.leaf_length * std::pow(keep, -0.3f));
        uint32_t p = m.point(base - wide, face); m.point(base + wide, face); m.point(tip, face); m.triangle(p, p + 1, p + 2, NEEDLE, uint8_t(140 + 110 * some)); continue;
      }
      F3 twig = unit(out + dir * 0.6f + F3{0, 0, -k.hang}), base = a + along * f + twig * (k.twiglet * (0.3f + 0.7f * some));
      F3 n = unit(twig * (1 - k.hang * 0.6f) + F3{0, 0, -k.hang}), face = F3{0, 0, 1} - n * n.z; face = length(face) > 0.15f ? unit(face) : out; face = unit(turn(face, n, (some - 0.5f) * 2.2f));
      F3 wide = cross(n, face); float len = k.leaf_length * grown * (0.7f + 0.5f * some), wd = k.leaf_width * grown * (0.35f + 0.25f * some); uint8_t fresh = uint8_t(150 + 100 * some);
      F3 lift = face * (wd * 0.35f), belly = base + n * (len * 0.42f);  // two halves folded along the middle vein
      F3 left = unit(face + wide * 0.33f), right = unit(face - wide * 0.33f);
      uint32_t p = m.point(base, left); m.point(belly - wide * wd + lift, left); m.point(base + n * len, left); m.point(base, right); m.point(belly + wide * wd + lift, right); m.point(base + n * len, right);
      m.triangle(p, p + 1, p + 2, LEAF, fresh); m.triangle(p + 3, p + 5, p + 4, LEAF, fresh);
    }
  }
  return m;
}
}  // namespace cw::plants
