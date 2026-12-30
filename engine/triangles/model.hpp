// A built or grown thing as a graph of clusters: up to 128 triangles each, from full detail to a handful for the whole thing.
// Groups of neighbouring clusters are simplified together while their shared border stays fixed, so any mix of levels closes without cracks.
#pragma once
#include <array>
#include <string>
#include <unordered_map>
#include "../shared/scene.hpp"
#include "raster.hpp"
namespace cw::tri {
// Everything shading needs to know about one triangle. 12 words, so 16 can be gathered at once.
struct TriInfo { uint32_t normal[3], color, emit, light[3], glow[3], extra; };  // light: sky | lamps << 8 | open to light from behind << 16; extra: metal | leaf << 8 | rough << 16
struct Cluster { uint32_t v0, t0; uint16_t verts, tris; uint32_t two_sided; F3 at; float radius; F3 own_at; float own_radius, own_error; F3 up_at; float up_radius, up_error; };
struct Wide { float x[16], y[16], z[16], r[16], ex[16], ey[16], ez[16], er[16], error[16]; int child[16]; int count, pad[15]; };  // e*: ball and error of the coarser level; child < 0: cluster ~child
struct Model {
  std::vector<float> x, y, z; std::vector<uint32_t> corners; std::vector<TriInfo> info; std::vector<Cluster> clusters; std::vector<Wide> nodes; F3 at; float radius = 0; std::vector<Lamp> lamps; F3 lo, hi;  // lo, hi: its box, found at open()
  size_t bytes() const { return (x.size() * 3 + corners.size()) * 4 + info.size() * sizeof(TriInfo) + clusters.size() * sizeof(Cluster) + nodes.size() * sizeof(Wide); }
  template <class F> void each(F f) { f(x); f(y); f(z); f(corners); f(info); f(clusters); f(nodes); f(lamps); }
  void save(const std::string& path) { std::string part = path + ".part"; FILE* o = fopen(part.c_str(), "wb"); if (!o) return; fwrite(&at, 16, 1, o); each([&](auto& v) { uint64_t n = v.size(); fwrite(&n, 8, 1, o); fwrite(v.data(), sizeof v[0], n, o); }); bool ok = !ferror(o); if (fclose(o) == 0 && ok) rename(part.c_str(), path.c_str()); }
  bool load(const std::string& path) { FILE* i = fopen(path.c_str(), "rb"); if (!i) return false; bool ok = fread(&at, 16, 1, i) == 1; each([&](auto& v) { uint64_t n = 0; ok = ok && fread(&n, 8, 1, i) == 1; if (ok) v.resize(n), ok = fread(v.data(), sizeof v[0], n, i) == n; }); fclose(i); return ok; }
};
inline uint32_t pack_unit(F3 n) { auto q = [](float v, float k) { return uint32_t(std::clamp(v * 0.5f + 0.5f, 0.f, 1.f) * k + 0.5f); }; return q(n.x, 2047) | q(n.y, 2047) << 11 | q(n.z, 1023) << 22; }
inline uint32_t pack_color(F3 c, float a) { auto q = [](float v) { return uint32_t(std::clamp(std::sqrt(std::max(v, 0.f)) * 255 + 0.5f, 0.f, 255.f)); }; return q(c.x) | q(c.y) << 8 | q(c.z) << 16 | uint32_t(std::clamp(a, 0.f, 1.f) * 255 + 0.5f) << 24; }
inline uint32_t pack_light(F3 c) {  // three 9-bit numbers and a shared exponent, up to 65408 x 64
  float m = std::max({c.x, c.y, c.z}); if (!(m > 1e-6f)) return 0; int e; std::frexp(m, &e); e = std::clamp(e, -15, 16); float k = std::ldexp(1.f, 9 - e); auto q = [&](float v) { return uint32_t(std::clamp(v * k, 0.f, 511.f)); };
  return q(c.x) | q(c.y) << 9 | q(c.z) << 18 | uint32_t(e + 15) << 27;
}
struct Face { F3 p[3], n[3], color, emit, glow[3]; float rough, metal, sky[3], lamp[3], open, leaf; };
inline float area_of(const Face& f) { F3 c = cross(f.p[1] - f.p[0], f.p[2] - f.p[0]); return 0.5f * std::sqrt(dot(c, c)); }
inline F3 middle(const Face& f) { return (f.p[0] + f.p[1] + f.p[2]) * (1 / 3.f); }
struct PointKey { int32_t x, y, z; bool operator==(const PointKey&) const = default; };
struct PointHash { size_t operator()(PointKey k) const { return mix(uint64_t(uint32_t(k.x)) << 32 ^ uint64_t(uint32_t(k.y)) << 13 ^ uint32_t(k.z) * 0x9e3779b97f4a7c15ull); } };
inline PointKey key_of(F3 p) { return {int(std::lround(p.x * 1024)), int(std::lround(p.y * 1024)), int(std::lround(p.z * 1024))}; }

// Cuts a list of items into runs of at most `cap` near neighbours. `lean` moves the first cut, so different levels get different borders.
template <class At> void divide(std::vector<int>& items, int from, int to, int cap, float lean, const At& at, std::vector<std::pair<int, int>>& out) {
  int n = to - from; if (n <= cap) { if (n) out.push_back({from, to}); return; }
  F3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f}; for (int i = from; i < to; i++) { F3 p = at(items[i]); lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
  F3 d = hi - lo; int axis = d.x >= d.y && d.x >= d.z ? 0 : d.y >= d.z ? 1 : 2; auto on = [&](int i) { F3 p = at(i); return axis == 0 ? p.x : axis == 1 ? p.y : p.z; };
  int runs = (n + cap - 1) / cap, cut = from + std::clamp(int(runs * lean + 0.5f), 1, runs - 1) * cap;
  std::nth_element(items.begin() + from, items.begin() + cut, items.begin() + to, [&](int a, int b) { float p = on(a), q = on(b); return p < q || (p == q && a < b); });
  divide(items, from, cut, cap, 0.5f, at, out); divide(items, cut, to, cap, 0.5f, at, out);
}
// Rays against a heap of triangles, only used while building.
class Rays {
  struct Node { F3 lo, hi; int left, right; };  // left < 0: leaf ~left
  struct alignas(64) Leaf { float ax[16], ay[16], az[16], bx[16], by[16], bz[16], cx[16], cy[16], cz[16]; int face[16]; };
  std::vector<Node> nodes; std::vector<Leaf> leaves;
 public:
  explicit Rays(const std::vector<Face>& faces) {
    std::vector<int> items(faces.size()); for (size_t i = 0; i < items.size(); i++) items[i] = int(i); std::vector<F3> mid(faces.size()); for (size_t i = 0; i < mid.size(); i++) mid[i] = middle(faces[i]);
    std::function<int(int, int)> build = [&](int from, int to) {
      int me = int(nodes.size()); nodes.push_back({}); Node b{{1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}, 0, 0};
      if (to - from <= 16) {
        Leaf l{}; for (int k = 0; k < 16; k++) l.face[k] = -1;
        for (int k = from; k < to; k++) { const Face& f = faces[items[k]]; int i = k - from; F3 e = f.p[1] - f.p[0], g = f.p[2] - f.p[0]; l.ax[i] = f.p[0].x; l.ay[i] = f.p[0].y; l.az[i] = f.p[0].z; l.bx[i] = e.x; l.by[i] = e.y; l.bz[i] = e.z; l.cx[i] = g.x; l.cy[i] = g.y; l.cz[i] = g.z; l.face[i] = items[k];
          for (F3 p : f.p) b.lo = {std::min(b.lo.x, p.x), std::min(b.lo.y, p.y), std::min(b.lo.z, p.z)}, b.hi = {std::max(b.hi.x, p.x), std::max(b.hi.y, p.y), std::max(b.hi.z, p.z)}; }
        b.left = ~int(leaves.size()); leaves.push_back(l);
      } else {
        F3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f}; for (int i = from; i < to; i++) { F3 p = mid[items[i]]; lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
        F3 d = hi - lo; int axis = d.x >= d.y && d.x >= d.z ? 0 : d.y >= d.z ? 1 : 2, cut = from + ((to - from + 31) / 32) * 16; auto on = [&](int i) { return axis == 0 ? mid[i].x : axis == 1 ? mid[i].y : mid[i].z; };
        std::nth_element(items.begin() + from, items.begin() + cut, items.begin() + to, [&](int p, int q) { return on(p) < on(q) || (on(p) == on(q) && p < q); });
        b.left = build(from, cut); b.right = build(cut, to); const Node &p = nodes[b.left], &q = nodes[b.right];
        b.lo = {std::min(p.lo.x, q.lo.x), std::min(p.lo.y, q.lo.y), std::min(p.lo.z, q.lo.z)}; b.hi = {std::max(p.hi.x, q.hi.x), std::max(p.hi.y, q.hi.y), std::max(p.hi.z, q.hi.z)};
      }
      nodes[me] = b; return me;
    };
    if (!faces.empty()) build(0, int(faces.size()));
  }
  int hit(F3 o, F3 d, float& far, bool any) const {  // nearest triangle, or -1
    if (nodes.empty()) return -1;
    int stack[64], top = 0, found = -1; stack[top++] = 0; F3 inv{1 / (std::fabs(d.x) > 1e-9f ? d.x : 1e-9f), 1 / (std::fabs(d.y) > 1e-9f ? d.y : 1e-9f), 1 / (std::fabs(d.z) > 1e-9f ? d.z : 1e-9f)};
    auto enter = [&](const Node& n) { float ax = (n.lo.x - o.x) * inv.x, bx = (n.hi.x - o.x) * inv.x, ay = (n.lo.y - o.y) * inv.y, by = (n.hi.y - o.y) * inv.y, az = (n.lo.z - o.z) * inv.z, bz = (n.hi.z - o.z) * inv.z;
      float t0 = std::max({std::min(ax, bx), std::min(ay, by), std::min(az, bz), 0.f}), t1 = std::min({std::max(ax, bx), std::max(ay, by), std::max(az, bz), far}); return t0 <= t1 ? t0 : 1e30f; };
    while (top) {
      const Node& n = nodes[stack[--top]];
      if (n.left < 0) {
        const Leaf& l = leaves[~n.left]; F16 bx = F16::load(l.bx), by = F16::load(l.by), bz = F16::load(l.bz), cx = F16::load(l.cx), cy = F16::load(l.cy), cz = F16::load(l.cz), dx = d.x, dy = d.y, dz = d.z;
        F16 px = dy * cz - dz * cy, py = dz * cx - dx * cz, pz = dx * cy - dy * cx, det = bx * px + by * py + bz * pz, inv1 = F16(1.f) / det, tx = F16(o.x) - F16::load(l.ax), ty = F16(o.y) - F16::load(l.ay), tz = F16(o.z) - F16::load(l.az);
        F16 u = (tx * px + ty * py + tz * pz) * inv1, qx = ty * bz - tz * by, qy = tz * bx - tx * bz, qz = tx * by - ty * bx, v = (dx * qx + dy * qy + dz * qz) * inv1, t = (cx * qx + cy * qy + cz * qz) * inv1;
        M16 m = (abs(det) > 1e-12f) & (u >= 0.f) & (v >= 0.f) & ((u + v) <= 1.f) & (t > 1e-3f) & (t < far);
        if (m) { if (any) return 0; float T[16]; t.store(T); for (; m; m &= m - 1) { int i = __builtin_ctz(m); if (T[i] < far) far = T[i], found = l.face[i]; } }
        continue;
      }
      float a = enter(nodes[n.left]), b = enter(nodes[n.right]); int p = n.left, q = n.right; if (a > b) std::swap(a, b), std::swap(p, q);
      if (b < 1e30f) stack[top++] = q; if (a < 1e30f) stack[top++] = p;
    }
    return found;
  }
};
struct Ball { F3 at; float r; };
inline Ball around(const std::vector<Ball>& b) { F3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f}; for (auto& i : b) { lo = {std::min(lo.x, i.at.x - i.r), std::min(lo.y, i.at.y - i.r), std::min(lo.z, i.at.z - i.r)}; hi = {std::max(hi.x, i.at.x + i.r), std::max(hi.y, i.at.y + i.r), std::max(hi.z, i.at.z + i.r)}; } Ball o{(lo + hi) * 0.5f, 0}; for (auto& i : b) { F3 d = i.at - o.at; o.r = std::max(o.r, std::sqrt(dot(d, d)) + i.r); } return o; }
class Builder {
 public:
  Model model; struct Work { std::vector<Face> faces; Ball ball, own; float error; int index = -1; };
  // Adds a cluster to the model. Its coarser replacement is filled in later through `up`.
  void add(Work& w, bool two_sided) {
    Cluster c{}; c.v0 = uint32_t(model.x.size()); c.t0 = uint32_t(model.corners.size()); c.tris = uint16_t(w.faces.size()); c.two_sided = two_sided; std::unordered_map<PointKey, int, PointHash> known; std::vector<F3> verts;
    for (auto& f : w.faces) {
      uint32_t q = 0; for (int k = 0; k < 3; k++) { auto [i, fresh] = known.try_emplace(key_of(f.p[k]), int(verts.size())); if (fresh) verts.push_back(f.p[k]); q |= uint32_t(i->second) << (8 * k); }
      model.corners.push_back(q); TriInfo t{}; for (int k = 0; k < 3; k++) { t.normal[k] = pack_unit(f.n[k]); auto q8 = [](float v) { return uint32_t(std::clamp(v, 0.f, 1.f) * 255 + 0.5f); }; t.light[k] = q8(f.sky[k]) | q8(f.lamp[k]) << 8; t.glow[k] = pack_light(f.glow[k]); }
      t.color = pack_color(f.color, f.rough); t.emit = pack_light(f.emit); t.extra = uint32_t(f.metal * 255 + 0.5f) | uint32_t(f.leaf * 255 + 0.5f) << 8; model.info.push_back(t);
    }
    if (verts.size() > 256) throw std::runtime_error("a cluster with too many corners");
    while (model.corners.size() % 16) model.corners.push_back(0), model.info.push_back({});
    c.verts = uint16_t(verts.size()); while (verts.size() % 16) verts.push_back(verts[0]);
    for (F3 p : verts) model.x.push_back(p.x), model.y.push_back(p.y), model.z.push_back(p.z);
    c.at = w.ball.at; c.radius = w.ball.r; c.own_at = w.own.at; c.own_radius = w.own.r; c.own_error = w.error; c.up_at = w.ball.at; c.up_radius = 1e9f; c.up_error = 1e9f; w.index = int(model.clusters.size()); model.clusters.push_back(c);
  }
  void replaced_by(const Work& w, Ball ball, float error) { Cluster& c = model.clusters[w.index]; c.up_at = ball.at; c.up_radius = ball.r; c.up_error = error; }
  static Ball ball_of(const std::vector<Face>& f) { std::vector<Ball> b; for (auto& i : f) for (F3 p : i.p) b.push_back({p, 0}); return around(b); }
  static std::vector<Work> cut(std::vector<Face>&& faces, float lean) {
    std::vector<int> items(faces.size()); for (size_t i = 0; i < items.size(); i++) items[i] = int(i); std::vector<std::pair<int, int>> runs; divide(items, 0, int(items.size()), 128, lean, [&](int i) { return middle(faces[i]); }, runs);
    std::vector<Work> out; for (size_t r = 0; r < runs.size(); r++) { auto [a, b] = runs[r]; std::unordered_map<PointKey, int, PointHash> seen; for (int i = a; i < b; i++) for (F3 p : faces[items[i]].p) seen[key_of(p)] = 1; if (seen.size() > 250) { runs.push_back({a, (a + b) / 2}); runs.push_back({(a + b) / 2, b}); continue; }
      Work w; for (int i = a; i < b; i++) w.faces.push_back(faces[items[i]]); w.ball = ball_of(w.faces); w.own = w.ball; w.error = 0; out.push_back(std::move(w)); }
    return out;
  }
  // Joins clusters into a tree 16 wide, coarse levels first so that near the root little is touched.
  void finish() {
    std::vector<int> all(model.clusters.size()); for (size_t i = 0; i < all.size(); i++) all[i] = int(i);
    auto level = [&](int i) { return int(std::floor(std::log2(std::max(model.clusters[i].up_error, 1e-4f)))); }; std::stable_sort(all.begin(), all.end(), [&](int a, int b) { return level(a) > level(b); });
    struct Item { Ball ball, up; float error; int child; }; std::vector<Item> tops;
    std::function<Item(std::vector<Item>&, int, int)> join = [&](std::vector<Item>& v, int from, int to) -> Item {
      if (to - from == 1) return v[from];
      std::vector<int> idx; for (int i = from; i < to; i++) idx.push_back(i); std::vector<std::pair<int, int>> runs; int cap = 1; while (cap * 16 < to - from) cap *= 16; divide(idx, 0, int(idx.size()), cap, 0.5f, [&](int i) { return v[i].ball.at; }, runs);
      std::vector<Item> kids, order; for (int i : idx) order.push_back(v[i]); for (auto [a, b] : runs) kids.push_back(join(order, a, b));
      Wide w{}; Item me{}; std::vector<Ball> b, u; w.count = int(kids.size()); if (kids.size() > 16) throw std::runtime_error("too wide");
      for (size_t i = 0; i < kids.size(); i++) { auto& k = kids[i]; w.x[i] = k.ball.at.x; w.y[i] = k.ball.at.y; w.z[i] = k.ball.at.z; w.r[i] = k.ball.r; w.ex[i] = k.up.at.x; w.ey[i] = k.up.at.y; w.ez[i] = k.up.at.z; w.er[i] = k.up.r; w.error[i] = k.error; w.child[i] = k.child; b.push_back(k.ball); u.push_back(k.up); me.error = std::max(me.error, k.error); }
      me.ball = around(b); me.up = around(u); me.child = int(model.nodes.size()); model.nodes.push_back(w); return me;
    };
    for (size_t i = 0; i < all.size();) { size_t j = i; std::vector<Item> v; while (j < all.size() && level(all[j]) == level(all[i])) { Cluster& c = model.clusters[all[j++]]; v.push_back({{c.at, c.radius}, {c.up_at, c.up_radius}, c.up_error, ~int(&c - model.clusters.data())}); } tops.push_back(join(v, 0, int(v.size()))); i = j; }
    while (tops.size() > 1) { size_t n = std::min<size_t>(16, tops.size()); std::vector<Item> last(tops.end() - n, tops.end()); tops.resize(tops.size() - n); tops.push_back(join(last, 0, int(n))); }
    if (tops[0].child < 0) { Wide w{}; w.count = 1; auto& k = tops[0]; w.x[0] = k.ball.at.x; w.y[0] = k.ball.at.y; w.z[0] = k.ball.at.z; w.r[0] = k.ball.r; w.ex[0] = k.up.at.x; w.ey[0] = k.up.at.y; w.ez[0] = k.up.at.z; w.er[0] = k.up.r; w.error[0] = k.error; w.child[0] = k.child; model.nodes.push_back(w); }
    model.at = tops[0].ball.at; model.radius = tops[0].ball.r; for (auto* v : {&model.x, &model.y, &model.z}) v->resize(v->size() + 16);
  }
};
// Fewer triangles for a group: corners within one cube of side s become one corner, except fixed ones. Color, light and emission go to what remains.
inline std::vector<Face> merge_corners(const std::vector<const Face*>& old, float s, const std::unordered_map<PointKey, int, PointHash>& fixed, float& moved) {
  struct Spot { F3 sum{}; float n = 0; bool fixed = false; F3 at; }; std::unordered_map<PointKey, int, PointHash> cells, of; std::vector<Spot> spots;
  auto spot = [&](F3 p) {
    PointKey k = key_of(p); if (auto i = of.find(k); i != of.end()) return i->second;
    int id; if (auto f = fixed.find(k); f != fixed.end() && f->second < 0) { id = int(spots.size()); spots.push_back({p, 1, true, p}); }
    else { auto [i, fresh] = cells.try_emplace(PointKey{int(std::floor(p.x / s)), int(std::floor(p.y / s)), int(std::floor(p.z / s))}, int(spots.size())); id = i->second; if (fresh) spots.push_back({}); spots[id].sum = spots[id].sum + p; spots[id].n++; }
    of[k] = id; return id;
  };
  std::vector<std::array<int, 3>> tri(old.size()); for (size_t i = 0; i < old.size(); i++) for (int k = 0; k < 3; k++) tri[i][k] = spot(old[i]->p[k]);
  for (auto& q : spots) if (!q.fixed) { q.at = q.sum * (1 / q.n); q.at = {std::round(q.at.x * 1024) / 1024, std::round(q.at.y * 1024) / 1024, std::round(q.at.z * 1024) / 1024}; }
  moved = 0; for (auto& [k, id] : of) { F3 d = F3{k.x / 1024.f, k.y / 1024.f, k.z / 1024.f} - spots[id].at; moved = std::max(moved, dot(d, d)); } moved = std::sqrt(moved);
  std::vector<Face> out; std::vector<int> goes(old.size(), -1); std::vector<std::array<int, 3>> made; std::unordered_map<PointKey, int, PointHash> same;
  for (size_t i = 0; i < old.size(); i++) {
    auto t = tri[i]; if (t[0] == t[1] || t[1] == t[2] || t[0] == t[2] || old[i]->open <= 0) continue;
    if (const Face& f = *old[i]; dot(cross(f.p[1] - f.p[0], f.p[2] - f.p[0]), cross(spots[t[1]].at - spots[t[0]].at, spots[t[2]].at - spots[t[0]].at)) < 0) continue;  // folded over: its neighbours cover the place
    while (t[0] > t[1] || t[0] > t[2]) t = {t[1], t[2], t[0]};
    F3 c = cross(spots[t[1]].at - spots[t[0]].at, spots[t[2]].at - spots[t[0]].at); if (dot(c, c) < 1e-9f) continue;
    auto [k, fresh] = same.try_emplace(PointKey{t[0], t[1], t[2]}, int(out.size())); goes[i] = k->second;
    if (fresh) { Face f{}; for (int j = 0; j < 3; j++) f.p[j] = spots[t[j]].at; made.push_back(t); out.push_back(f); }
  }
  if (out.empty()) return out;
  std::vector<F3> mid(out.size()), dir(out.size()); std::vector<float> size(out.size()), weight(out.size(), 0.f); for (size_t i = 0; i < out.size(); i++) { mid[i] = middle(out[i]); dir[i] = unit(cross(out[i].p[1] - out[i].p[0], out[i].p[2] - out[i].p[0])); size[i] = area_of(out[i]); }
  struct Corner { F3 n{}, glow{}; float sky = 0, lamp = 0, w = 0; }; std::vector<std::array<Corner, 3>> corner(out.size()); std::vector<std::vector<int>> at_spot(spots.size()); for (size_t i = 0; i < made.size(); i++) for (int k = 0; k < 3; k++) at_spot[made[i][k]].push_back(int(i * 3 + k));
  for (size_t i = 0; i < old.size(); i++) {
    const Face& f = *old[i]; float a = area_of(f), w = a * f.open; F3 n = unit(f.n[0] + f.n[1] + f.n[2]), m = middle(f); int g = goes[i];
    if (g < 0) { float best = 1e30f; for (size_t j = 0; j < out.size(); j++) { F3 d = mid[j] - m; float v = dot(d, d) + (1 - dot(dir[j], n)) * s * s; if (v < best) best = v, g = int(j); } }
    Face& t = out[g]; t.color = t.color + f.color * w; t.rough += f.rough * w; t.metal += f.metal * w; t.leaf += f.leaf * w; t.open += f.open * w; weight[g] += w; if (f.open > 0) t.emit = t.emit + f.emit * a;
    for (int k = 0; k < 3; k++) for (int c : at_spot[tri[i][k]]) { Corner& q = corner[c / 3][c % 3]; float v = w * (dot(dir[c / 3], f.n[k]) > 0.3f ? 1 : 1e-4f); q.n = q.n + f.n[k] * v; q.glow = q.glow + f.glow[k] * v; q.sky += f.sky[k] * v; q.lamp += f.lamp[k] * v; q.w += v; }
  }
  for (size_t i = 0; i < out.size(); i++) {
    Face& t = out[i]; float k = 1 / std::max(weight[i], 1e-20f); t.color = t.color * k; t.rough *= k; t.metal *= k; t.leaf *= k; t.open = weight[i] > 0 ? std::max(t.open * k, 1e-3f) : 1e-3f; t.emit = t.emit * (1 / size[i]);
    for (int j = 0; j < 3; j++) { Corner& q = corner[i][j]; float c = 1 / std::max(q.w, 1e-20f); t.n[j] = dot(q.n, q.n) > 1e-24f * q.w * q.w && q.w > 0 ? unit(q.n) : dir[i]; t.glow[j] = q.glow * c; t.sky[j] = q.w > 0 ? q.sky * c : 0.5f; t.lamp[j] = q.lamp * c; }
  }
  return out;
}
inline void split_long(const Face& f, float most, std::vector<Face>& out, int depth = 0) {
  float best = most * most; int e = -1; for (int k = 0; k < 3; k++) { F3 d = f.p[(k + 1) % 3] - f.p[k]; if (dot(d, d) > best) best = dot(d, d), e = k; }
  if (e < 0 || depth > 40) { out.push_back(f); return; }
  int a = e, b = (e + 1) % 3; F3 m = (f.p[a] + f.p[b]) * 0.5f, n = unit(f.n[a] + f.n[b]); m = {std::round(m.x * 1024) / 1024, std::round(m.y * 1024) / 1024, std::round(m.z * 1024) / 1024};
  Face l = f, r = f; l.p[b] = m; l.n[b] = n; r.p[a] = m; r.n[a] = n; split_long(l, most, out, depth + 1); split_long(r, most, out, depth + 1);
}
// All coarser levels of a set of triangles, down to a handful.
inline void simplify_all(Builder& b, std::vector<Face>&& faces, Pool& pool) {
  std::vector<Builder::Work> now = Builder::cut(std::move(faces), 0.5f); for (auto& w : now) b.add(w, false);
  for (int level = 0; level < 40; level++) {
    if (now.size() == 1 && now[0].faces.size() <= 24) break;
    std::vector<int> items(now.size()); for (size_t i = 0; i < items.size(); i++) items[i] = int(i); std::vector<std::pair<int, int>> groups; divide(items, 0, int(items.size()), 10, level & 1 ? 0.37f : 0.5f, [&](int i) { return now[i].ball.at; }, groups);
    std::unordered_map<PointKey, int, PointHash> owner; for (size_t g = 0; g < groups.size(); g++) for (int i = groups[g].first; i < groups[g].second; i++) for (auto& f : now[items[i]].faces) for (F3 p : f.p) { auto [k, fresh] = owner.try_emplace(key_of(p), int(g)); if (!fresh && k->second != int(g)) k->second = -1; }
    struct Result { std::vector<Builder::Work> made; Ball ball; float error; }; std::vector<Result> results(groups.size());
    pool.run(int(groups.size()), LIGHT, [&](int g, int, Costs&) {
      std::vector<const Face*> old; std::vector<Ball> balls; float error = 0; for (int i = groups[g].first; i < groups[g].second; i++) { auto& w = now[items[i]]; for (auto& f : w.faces) old.push_back(&f); balls.push_back(w.own); balls.push_back(w.ball); error = std::max(error, w.error); }
      Ball ball = around(balls); float s = std::max(0.05f, error * 1.2f), moved = 0; std::vector<Face> less;
      for (;; s *= 1.3f) { less = merge_corners(old, s, owner, moved); if (less.size() <= old.size() * 0.5f || s > ball.r * 2) break; }
      Result& r = results[g]; r.ball = ball; r.error = std::max(error * 1.05f, error * 0.4f + moved) + 1e-4f;
      if (less.empty()) { const Face* big = old[0]; for (auto* f : old) if (area_of(*f) > area_of(*big)) big = f; less.push_back(*big); }
      r.made = Builder::cut(std::move(less), 0.5f); for (auto& w : r.made) w.own = ball, w.error = r.error;
    });
    std::vector<Builder::Work> next; for (size_t g = 0; g < groups.size(); g++) { for (int i = groups[g].first; i < groups[g].second; i++) b.replaced_by(now[items[i]], results[g].ball, results[g].error); for (auto& w : results[g].made) { b.add(w, true); next.push_back(std::move(w)); } }
    size_t before = 0, after = 0; for (auto& w : now) before += w.faces.size(); for (auto& w : next) after += w.faces.size(); now = std::move(next); if (after >= before) break;
  }
}
inline Model build_object(const Object& o, Pool& pool) {
  std::vector<Face> faces;
  for (auto& part : o.parts) {
    const Mesh& m = o.meshes[part.mesh]; auto turn = [&](F3 p) { return F3{dot(part.row[0], p), dot(part.row[1], p), dot(part.row[2], p)}; }; F3 c0{part.row[0].x, part.row[1].x, part.row[2].x}, c1{part.row[0].y, part.row[1].y, part.row[2].y}, c2{part.row[0].z, part.row[1].z, part.row[2].z};
    F3 k0 = cross(c1, c2), k1 = cross(c2, c0), k2 = cross(c0, c1);  // normals turn with the cofactors, so uneven scale is right
    for (size_t t = 0; t < m.material.size(); t++) {
      Face f{}; const Material& q = o.materials[m.material[t]]; for (int k = 0; k < 3; k++) { uint32_t i = m.index[t * 3 + k]; F3 p = turn(m.at[i]) + part.move, n = m.normal[i]; f.p[k] = {std::round(p.x * 1024) / 1024, std::round(p.y * 1024) / 1024, std::round(p.z * 1024) / 1024}; f.n[k] = unit(k0 * n.x + k1 * n.y + k2 * n.z); f.sky[k] = 1; f.lamp[k] = 1; }
      f.color = q.base; f.rough = q.rough; f.metal = q.metal; f.emit = q.emit; f.open = 1; if (area_of(f) < 1e-7f) continue; split_long(f, 3.5f, faces);
      if (q.two_sided) { Face g = f; std::swap(g.p[1], g.p[2]); std::swap(g.n[1], g.n[2]); for (F3& n : g.n) n = n * -1; split_long(g, 3.5f, faces); }
    }
  }
  // Light that never changes: how much sky each corner sees, what glowing surfaces give it, and which share of the lamps reaches it.
  { Rays rays(faces); struct Light { F3 glow; float sky, lamp, open; }; std::unordered_map<uint64_t, int> known; std::vector<std::pair<F3, F3>> points; std::vector<int> which(faces.size() * 3);
    for (size_t i = 0; i < faces.size(); i++) for (int k = 0; k < 3; k++) { F3 p = faces[i].p[k] * 0.97f + middle(faces[i]) * 0.03f, n = faces[i].n[k]; uint64_t key = mix(PointHash()(key_of(faces[i].p[k])) ^ pack_unit(n)); auto [j, fresh] = known.try_emplace(key, int(points.size())); if (fresh) points.push_back({p, n}); which[i * 3 + k] = j->second; }
    std::vector<Light> light(points.size()); const int STEP = 256, COUNT = 256;
    pool.run(int((points.size() + STEP - 1) / STEP), LIGHT, [&](int job, int, Costs&) {
      for (size_t i = size_t(job) * STEP; i < std::min(points.size(), size_t(job + 1) * STEP); i++) {
        auto [p, n] = points[i]; F3 a = unit(cross(n, std::fabs(n.y) < 0.9f ? F3{0, 1, 0} : F3{1, 0, 0})), b = cross(n, a); p = p + n * 0.004f; F3 glow{}; float up = 0, sky = 0, open = 0; uint64_t h = mix(i + 77);
        for (int r = 0; r < COUNT; r++) {
          float u = (r + float(h >> (r % 4 * 12) & 4095) / 4096) / COUNT, turn = 6.2831853f * (r * 0.61803399f + float(h >> 40 & 4095) / 4096), c = std::sqrt(1 - u), s = std::sqrt(u); F3 d = n * c + a * (s * std::cos(turn)) + b * (s * std::sin(turn)); float far = 300; int f = rays.hit(p, d, far, false);
          if (d.y > 0) up++; if (f < 0) { open++; if (d.y > 0) sky++; } else { const Face& q = faces[f]; if (dot(q.n[0], d) < 0) open += far > 3 ? 1 : far * 0.25f;  /* a back side means we are inside something solid */ if (dot(q.n[0], d) < 0) { float top = std::max({q.emit.x, q.emit.y, q.emit.z}); if (top > 0) glow = glow + q.emit * (std::min(top, 700.f) / top * 3.14159f / COUNT); } }
        }
        float all = 0, seen = 0; for (auto& l : o.lamps) { F3 d = l.at - p; float r2 = dot(d, d); if (r2 > 60 * 60) continue; float r = std::sqrt(r2), c = dot(d, n) / r; if (c <= 0) continue; float e = l.lumens * c / r2; if (dot(l.aim, l.aim) > 0) { float q = -dot(d, l.aim) / r; e *= std::clamp((q - l.cos_outer) / std::max(l.cos_inner - l.cos_outer, 1e-3f), 0.f, 1.f); } if (e < 0.05f) continue; all += e; float far = r - 0.05f; if (rays.hit(p, d * (1 / r), far, true) < 0) seen += e; }
        light[i] = {glow, up > 0 ? sky / up : 0.5f, all > 0 ? seen / all : 1, open / COUNT};
      }
    });
    // Few rays per corner leave noise: light from far surfaces is evened out with neighbours that face the same way.
    { std::unordered_map<PointKey, std::vector<int>, PointHash> cells; const float R = 4; auto cell = [&](F3 p) { return PointKey{int(std::floor(p.x / R)), int(std::floor(p.y / R)), int(std::floor(p.z / R))}; }; for (size_t i = 0; i < points.size(); i++) cells[cell(points[i].first)].push_back(int(i));
      std::vector<F3> even(points.size()); pool.run(int((points.size() + STEP - 1) / STEP), LIGHT, [&](int job, int, Costs&) { for (size_t i = size_t(job) * STEP; i < std::min(points.size(), size_t(job + 1) * STEP); i++) { auto [p, n] = points[i]; PointKey c = cell(p); F3 sum{}; float w = 0;
        for (int z = -1; z <= 1; z++) for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) { auto it = cells.find({c.x + x, c.y + y, c.z + z}); if (it == cells.end()) continue; for (int j : it->second) { F3 d = points[j].first - p; float r = dot(d, d), off = dot(d, n); if (r > R * R || off * off > 0.01f || dot(points[j].second, n) < 0.95f) continue; float q = 1 - r / (R * R); sum = sum + light[j].glow * q; w += q; } }
        even[i] = sum * (1 / std::max(w, 1e-6f)); } }); for (size_t i = 0; i < points.size(); i++) light[i].glow = even[i]; }
    for (size_t i = 0; i < faces.size(); i++) { float w = 0; for (int k = 0; k < 3; k++) { auto& l = light[which[i * 3 + k]]; faces[i].glow[k] = l.glow; faces[i].sky[k] = l.sky; faces[i].lamp[k] = l.lamp; w += l.open / 3; } faces[i].open = w; }
  }
  Builder b; b.model.lamps = o.lamps;
  { // Shining surfaces as lamps for everything outside this object: one per cube of 6 m and main direction.
    struct Sum { F3 at{}, aim{}, power{}; float w = 0; }; std::map<std::array<int, 4>, Sum> cells; for (auto& f : faces) { float top = std::max({f.emit.x, f.emit.y, f.emit.z}); if (top <= 0 || top > 1500 || f.open <= 0) continue; F3 m = middle(f), n = f.n[0]; int d = std::fabs(n.x) > 0.7f ? (n.x > 0 ? 0 : 1) : std::fabs(n.y) > 0.7f ? (n.y > 0 ? 2 : 3) : (n.z > 0 ? 4 : 5); auto& c = cells[{int(std::floor(m.x / 6)), int(std::floor(m.y / 6)), int(std::floor(m.z / 6)), d}]; float w = area_of(f) * top; c.at = c.at + m * w; c.aim = c.aim + n * w; c.power = c.power + f.emit * (area_of(f) * 3.14159f); c.w += w; }
    for (auto& [k, c] : cells) { Lamp l; l.at = c.at * (1 / c.w); l.aim = unit(c.aim); l.cos_inner = 1; l.cos_outer = -2; l.lumens = std::max({c.power.x, c.power.y, c.power.z}); l.color = c.power * (1 / l.lumens); b.model.lamps.push_back(l); }
  }
  simplify_all(b, std::move(faces), pool); b.finish(); return std::move(b.model);
}
}  // namespace cw::tri
