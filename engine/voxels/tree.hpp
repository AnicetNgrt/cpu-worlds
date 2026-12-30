// The one structure of this method: a tree of bricks with 16 children each. A brick is a tight box that knows what it looks like from afar:
// colour, mean normal and its spread, openness, light it gives, and how much of its box it covers seen along each axis.
// The finest bricks hold flat polygons, so walls stay flat and edges stay sharp at any distance.
#pragma once
#include <algorithm>
#include <cstring>
#include <memory>
#include "../shared/core.hpp"
#include "../shared/simd.hpp"
namespace cw::vox {
// Numbers of a look. Sixteen, so one instruction adds a weighted look to a pixel.
enum { BASE = 0, ROUGH = 3, NORMAL = 4, OPEN = 7, WEIGHT = 8, DEPTH = 9, SUNNY = 10, LEAF = 11, EMIT = 12, METAL = 15 };
struct alignas(64) Look {
  float v[16] = {};
  F16 load() const { return _mm512_load_ps(v); }
};
// What a child is: 3 bits of kind, SOLID, 28 bits of number.
enum Kind : uint32_t { NONE, INNER, POLYGONS, INSTANCE, GROUND };
inline constexpr uint32_t SOLID = 1u << 28, NUMBER = SOLID - 1;
inline uint32_t child_of(Kind k, size_t n, bool solid) { return uint32_t(k) << 29 | (solid ? SOLID : 0) | uint32_t(n); }
struct alignas(64) Node {
  float c[3][16], e[3][16];  // middle and half size of each child's box
  float a[3][16];            // area covered seen along x, y, z
  float size[16];            // below this size on screen the child is drawn from its look
  uint32_t child[16];
};
struct alignas(64) Polygons {  // up to 16 flat pieces with four corners, one for each child of a node that is one
  float v[4][3][16];           // corner, axis
  float normal[3][16], open[16];
  uint16_t look[16], two_sided;     // two_sided: one bit each
};
struct Tree;
struct Instance { float m[12]; const Tree* tree; float scale; float tint[3]; };  // m: rows of the step from the instance's axes to the tree's axes
struct Box {
  F3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
  void add(F3 p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
  void add(const Box& b) { add(b.lo); add(b.hi); }
  F3 middle() const { return (lo + hi) * 0.5f; }
  F3 half() const { return (hi - lo) * 0.5f; }
  float area() const { F3 d = hi - lo; return d.x < 0 ? 0 : d.x * d.y + d.y * d.z + d.z * d.x; }
};
struct Ground;
struct Tree {
  std::vector<Node> nodes;       // 0 is the root
  std::vector<Look> looks;       // 16 per node
  std::vector<Polygons> polygons;
  std::vector<Look> materials;   // for polygons
  std::vector<Instance> instances;
  Look look; Box box; float cover[3] = {}, size = 0, soft = 1; bool solid = false;  // the whole tree seen as one brick. soft: how much larger than usual its filtered bricks may be
  const Ground* ground = nullptr;
  size_t bytes() const { return nodes.size() * sizeof(Node) + looks.size() * sizeof(Look) + polygons.size() * sizeof(Polygons) + instances.size() * sizeof(Instance); }
};
struct Flat { F3 v[4]; F3 normal; float open = 1; uint16_t material = 0; bool leaf = false; };  // a triangle repeats its last corner. leaf: seen from both sides, may lie at random

// One brick while a tree is being built.
struct Brick { Box box; Look look; float area[3] = {}; float weight = 0; float size = 0; uint32_t child = 0; int material = -1; };

// Joins bricks into what they look like together. Hidden parts (openness 0) do not count.
inline Brick join(const Brick* b, int n) {
  Brick r; F16 sum = 0.f; float weight = 0, light = 0, all = 0; r.material = b[0].material;
  bool solid = true; F3 e{};
  for (int i = 0; i < n; i++) {
    r.box.add(b[i].box); float w = b[i].weight * std::max(b[i].look.v[OPEN], 0.01f); sum = sum + b[i].look.load() * w; weight += w; all += b[i].weight; light += b[i].weight * b[i].look.v[OPEN];
    e = e + F3{b[i].look.v[EMIT], b[i].look.v[EMIT + 1], b[i].look.v[EMIT + 2]} * w;
    if (b[i].material != r.material) r.material = -1; solid = solid && (b[i].child & SOLID);
  }
  (sum * (1 / std::max(weight, 1e-20f))).store(r.look.v); r.look.v[OPEN] = light / std::max(all, 1e-20f); r.weight = all;
  F3 lo = r.box.lo, d = r.box.hi - r.box.lo; float side[3] = {d.x, d.y, d.z}, from[3] = {lo.x, lo.y, lo.z};
  // How much is covered along each axis: draw the children's boxes on a small grid.
  for (int k = 0; k < 3; k++) {
    int u = (k + 1) % 3, v = (k + 2) % 3; const int N = 12; float left[N][N]; for (auto& row : left) std::fill(row, row + N, 1.f);
    float su = std::max(side[u], 1e-6f) / N, sv = std::max(side[v], 1e-6f) / N;
    for (int i = 0; i < n; i++) {
      float blo[3] = {b[i].box.lo.x, b[i].box.lo.y, b[i].box.lo.z}, bhi[3] = {b[i].box.hi.x, b[i].box.hi.y, b[i].box.hi.z};
      float u0 = (blo[u] - from[u]) / su, u1 = (bhi[u] - from[u]) / su, v0 = (blo[v] - from[v]) / sv, v1 = (bhi[v] - from[v]) / sv, box = std::max((bhi[u] - blo[u]) * (bhi[v] - blo[v]), 1e-12f), full = std::min(1.f, b[i].area[k] / box);
      for (int y = std::max(0, int(v0)); y < N && y < v1; y++) for (int x = std::max(0, int(u0)); x < N && x < u1; x++) {
        float share = std::max(0.f, std::min(u1, x + 1.f) - std::max(u0, float(x))) * std::max(0.f, std::min(v1, y + 1.f) - std::max(v0, float(y))) * full;
        left[y][x] = b[i].child & SOLID ? std::max(0.f, left[y][x] - share) : left[y][x] * (1 - share);
      }
    }
    float open = 0; for (auto& row : left) for (float q : row) open += q;
    r.area[k] = (1 - open / (N * N)) * side[u] * side[v];
  }
  std::sort(side, side + 3); r.size = r.material >= 0 && solid ? side[1] : side[2]; r.child = solid ? SOLID : 0;
  return r;
}
inline void put(Tree& t, size_t node, int slot, const Brick& b) {
  Node& n = t.nodes[node]; F3 c = b.box.middle(), e = b.box.half(); float cc[3] = {c.x, c.y, c.z}, ee[3] = {e.x, e.y, e.z};
  for (int k = 0; k < 3; k++) n.c[k][slot] = cc[k], n.e[k][slot] = ee[k] + 1e-6f, n.a[k][slot] = b.area[k];
  n.size[slot] = b.size; n.child[slot] = b.child; t.looks[node * 16 + slot] = b.look;
}
inline size_t new_node(Tree& t) {
  t.nodes.emplace_back(); Node& n = t.nodes.back(); memset(&n, 0, sizeof n); for (auto& c : n.c) std::fill(c, c + 16, 1e18f); std::fill(n.size, n.size + 16, 1e18f); t.looks.resize(t.looks.size() + 16); return t.nodes.size() - 1;
}
inline void crown(Tree& t, const Brick& b) { t.look = b.look; t.box = b.box; std::copy(b.area, b.area + 3, t.cover); t.size = b.size; t.solid = b.child & SOLID; }

// Splits [from, to) in two where it costs least. Returns the middle.
inline int split(std::vector<int>& order, const std::vector<Box>& boxes, int from, int to) {
  Box mid; for (int i = from; i < to; i++) mid.add(boxes[order[i]].middle());
  F3 d = mid.hi - mid.lo; float best = 1e30f, at = 0; int axis = -1; const int BINS = 16;
  auto on = [](F3 p, int k) { return k == 0 ? p.x : k == 1 ? p.y : p.z; };
  for (int k = 0; k < 3; k++) {
    float w = on(d, k), lo = on(mid.lo, k); if (w <= 1e-7f) continue;
    Box bin[BINS]; int count[BINS] = {}; for (int i = from; i < to; i++) { int q = std::min(BINS - 1, int((on(boxes[order[i]].middle(), k) - lo) / w * BINS)); bin[q].add(boxes[order[i]]); count[q]++; }
    float right[BINS]; Box r; int n = 0; for (int q = BINS - 1; q > 0; q--) { r.add(bin[q]); n += count[q]; right[q] = n ? r.area() * n : 0; }
    Box l; n = 0; for (int q = 0; q + 1 < BINS; q++) { l.add(bin[q]); n += count[q]; if (n && n < to - from) { float c = l.area() * n + right[q + 1]; if (c < best) best = c, axis = k, at = lo + w * (q + 1) / BINS; } }
  }
  if (axis < 0) return (from + to) / 2;
  int m = int(std::partition(order.begin() + from, order.begin() + to, [&](int i) { return on(boxes[i].middle(), axis) < at; }) - order.begin());
  return m == from || m == to ? (from + to) / 2 : m;
}
// Builds a tree over anything with boxes. leaf(from, to) makes the brick for the last few things.
template <class Leaf> Brick build(Tree& t, std::vector<int>& order, const std::vector<Box>& boxes, int from, int to, int most, const Leaf& leaf) {
  if (to - from <= most) return leaf(from, to);
  size_t node = new_node(t); std::vector<std::pair<int, int>> parts{{from, to}};
  while (parts.size() < 16) {  // open the largest part
    int pick = -1; float big = -1; for (size_t i = 0; i < parts.size(); i++) if (parts[i].second - parts[i].first > most) { Box b; for (int k = parts[i].first; k < parts[i].second; k++) b.add(boxes[order[k]]); if (b.area() > big) big = b.area(), pick = int(i); }
    if (pick < 0) break;
    auto [a, b] = parts[pick]; int m = split(order, boxes, a, b); parts[pick] = {a, m}; parts.push_back({m, b});
  }
  Brick b[16]; int n = 0; for (auto& p : parts) { b[n] = build(t, order, boxes, p.first, p.second, most, leaf); put(t, node, n, b[n]); n++; }
  Brick r = join(b, n); r.child |= child_of(INNER, node, false); return r;
}
// The root must be node 0: a tree of one leaf still gets a node.
template <class Leaf> void grow(Tree& t, const std::vector<Box>& boxes, int most, const Leaf& leaf) {
  std::vector<int> order(boxes.size()); for (size_t i = 0; i < order.size(); i++) order[i] = int(i);
  if (int(boxes.size()) > most) { crown(t, build(t, order, boxes, 0, int(boxes.size()), most, [&](int a, int b) { return leaf(order, a, b); })); return; }
  size_t n = new_node(t); Brick b = leaf(order, 0, int(boxes.size())); put(t, n, 0, b); crown(t, b);
}
// Long thin pieces are cut, so a brick around a piece of a post is about as thick as the post.
inline void cut(const Flat& f, std::vector<Flat>& out, int depth = 0) {
  auto far = [&](int a, int b) { F3 e = f.v[a] - f.v[b]; return std::sqrt(dot(e, e)); }; float u = std::max(far(0, 1), far(2, 3)), v = std::max(far(1, 2), far(3, 0));
  if (depth > 12 || std::max(u, v) < 8 * std::min(u, v) || std::max(u, v) < 0.3f || far(2, 3) == 0) { out.push_back(f); return; }
  Flat a = f, b = f; if (u > v) { F3 m = (f.v[0] + f.v[1]) * 0.5f, n = (f.v[2] + f.v[3]) * 0.5f; a.v[1] = m; a.v[2] = n; b.v[0] = m; b.v[3] = n; } else { F3 m = (f.v[1] + f.v[2]) * 0.5f, n = (f.v[3] + f.v[0]) * 0.5f; a.v[2] = m; a.v[3] = n; b.v[1] = m; b.v[0] = n; }
  cut(a, out, depth + 1); cut(b, out, depth + 1);
}
inline std::shared_ptr<Tree> tree_of(const std::vector<Flat>& given, const std::vector<Look>& materials) {
  auto t = std::make_shared<Tree>(); t->materials = materials; std::vector<Flat> all; all.reserve(given.size());
  for (auto& g : given) if (g.leaf) all.push_back(g); else cut(g, all);
  std::vector<Box> boxes(all.size()); for (size_t i = 0; i < all.size(); i++) for (F3 p : all[i].v) boxes[i].add(p);
  grow(*t, boxes, 1, [&](const std::vector<int>& order, int from, int) {
    const Flat& q = all[order[from]]; Brick b; b.box = boxes[order[from]]; b.material = q.material; b.look = materials[q.material]; float* l = b.look.v; l[NORMAL] = q.normal.x; l[NORMAL + 1] = q.normal.y; l[NORMAL + 2] = q.normal.z; l[OPEN] = q.open;
    F3 n = cross(q.v[2] - q.v[0], q.v[3] - q.v[1]) * 0.5f; if (dot(q.v[3] - q.v[2], q.v[3] - q.v[2]) == 0) n = cross(q.v[1] - q.v[0], q.v[2] - q.v[0]) * 0.5f; b.weight = std::sqrt(dot(n, n)); b.area[0] = std::fabs(n.x); b.area[1] = std::fabs(n.y); b.area[2] = std::fabs(n.z);
    F3 d = b.box.hi - b.box.lo; float side[3] = {d.x, d.y, d.z}; std::sort(side, side + 3); b.size = q.leaf ? side[2] : side[1]; b.child = child_of(POLYGONS, order[from], !q.leaf); return b;
  });
  for (Node& n : t->nodes) {
    int block = -1; for (int i = 0; i < 16; i++) if (n.child[i] >> 29 == POLYGONS) {
      if (block < 0) { block = int(t->polygons.size()); t->polygons.emplace_back(); memset(&t->polygons.back(), 0, sizeof(Polygons)); }
      const Flat& q = all[n.child[i] & NUMBER]; Polygons& p = t->polygons[block]; for (int k = 0; k < 4; k++) p.v[k][0][i] = q.v[k].x, p.v[k][1][i] = q.v[k].y, p.v[k][2][i] = q.v[k].z; p.normal[0][i] = q.normal.x; p.normal[1][i] = q.normal.y; p.normal[2][i] = q.normal.z; p.open[i] = q.open; p.look[i] = q.material; p.two_sided |= uint16_t(q.leaf << i); n.child[i] = child_of(POLYGONS, block, !q.leaf);
    }
  }
  return t;
}
// A brick for a tree placed by an instance: its box turned, its look turned and tinted.
inline Brick brick_of(const Instance& in, size_t number) {
  const Tree& t = *in.tree; Brick b; F3 c = t.box.middle(), e = t.box.half(); const float* m = in.m;
  F3 mc{m[0] * c.x + m[1] * c.y + m[2] * c.z + m[3], m[4] * c.x + m[5] * c.y + m[6] * c.z + m[7], m[8] * c.x + m[9] * c.y + m[10] * c.z + m[11]};
  auto f = [](float x) { return std::fabs(x); }; F3 me{f(m[0]) * e.x + f(m[1]) * e.y + f(m[2]) * e.z, f(m[4]) * e.x + f(m[5]) * e.y + f(m[6]) * e.z, f(m[8]) * e.x + f(m[9]) * e.y + f(m[10]) * e.z};
  b.box.lo = mc - me; b.box.hi = mc + me; b.look = t.look; const float* n = &t.look.v[NORMAL]; float s = 1 / in.scale;
  for (int k = 0; k < 3; k++) b.look.v[NORMAL + k] = (m[k * 4] * n[0] + m[k * 4 + 1] * n[1] + m[k * 4 + 2] * n[2]) * s, b.look.v[BASE + k] *= in.tint[k];
  float side[3] = {me.x * 2, me.y * 2, me.z * 2}, sum = 0;
  for (int k = 0; k < 3; k++) { float a = 0; for (int j = 0; j < 3; j++) { int u = (j + 1) % 3, v = (j + 2) % 3, p = (k + 1) % 3, q = (k + 2) % 3; a += t.cover[j] * f(m[p * 4 + u] * m[q * 4 + v] - m[p * 4 + v] * m[q * 4 + u]); } b.area[k] = std::min(a, side[(k + 1) % 3] * side[(k + 2) % 3]); sum += b.area[k]; }
  b.weight = sum; b.size = t.size * in.scale; b.child = child_of(INSTANCE, number, t.solid); return b;
}
// A tree over t.instances.
inline void grow_instances(Tree& t) {
  std::vector<Box> boxes(t.instances.size()); std::vector<Brick> bricks(boxes.size()); for (size_t i = 0; i < boxes.size(); i++) bricks[i] = brick_of(t.instances[i], i), boxes[i] = bricks[i].box;
  grow(t, boxes, 1, [&](const std::vector<int>& order, int from, int) { return bricks[order[from]]; });
}
}  // namespace cw::vox
