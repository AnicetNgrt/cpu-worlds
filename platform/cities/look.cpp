// A small ray caster to look at exported objects: sun with hard shadows, even sky with nearby darkening, and the lamps themselves at night. For comparing with pictures of the old game, not for speed.
// Usage: look FOLDER/places.json OUT.png  ex ey ez  tx ty tz  tan_half_height  sun_x sun_y sun_z  day|night|shape  [exposure]
// Eye, target and sun in the objects' own axes: metres, y up. shape: every triangle gets a colour of its own.
#include "../../engine/shared/picture.hpp"
#include "../../engine/shared/scene.hpp"
#include <algorithm>
#include <array>
#include <numeric>
using namespace cw;
// Rows of stones on a material, and where each corner of a mesh lies along them: extras.courses and TEXCOORD_0 in contracts/scene.md
struct Courses { bool on = false; float w = 1, h = 1, uneven = 0, shift = 0, joint = 0, depth = 0, vary = 0, dark = 1; };
struct Rows { std::vector<Courses> material; std::vector<std::vector<std::array<float, 2>>> mesh; };
static Rows read_rows(const std::string& path) {
  const std::string s = read_file(path); uint32_t text; memcpy(&text, s.data() + 12, 4); const Json g = Json::parse(s.substr(20, text)); const char* bin = s.data() + 28 + text; Rows r;
  for (auto& m : g["materials"].list) { const Json& c = m["extras"]["courses"]; Courses q; if (c.has("size")) { auto f = [&](const char* k, double other) { return float(c[k].num(other)); }; q = {true, float(c["size"][0].number), float(c["size"][1].number), f("uneven", 0), f("shift", 0), f("joint", 0), f("depth", 0), f("vary", 0), f("joint_shade", 1)}; } r.material.push_back(q); }
  for (auto& m : g["meshes"].list) { auto& to = r.mesh.emplace_back(); for (auto& p : m["primitives"].list) { const Json& at = p["attributes"]; const size_t from = to.size(); to.resize(from + size_t(g["accessors"][size_t(at["POSITION"].number)]["count"].number)); if (at.has("TEXCOORD_0")) memcpy(&to[from], bin + size_t(g["bufferViews"][size_t(g["accessors"][size_t(at["TEXCOORD_0"].number)]["bufferView"].number)]["byteOffset"].number), (to.size() - from) * 8); } }
  return r;
}
static float chance(int a, int b, uint32_t c) { uint32_t h = uint32_t(a) * 0x9e3779b1u ^ uint32_t(b) * 0x85ebca6bu ^ c * 0xc2b2ae35u; h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15; return float(h >> 8) / 16777216.f; }
// Which stone lies at x, y, and how far away the nearest joint is, with its direction
struct Stone { float shade, edge, dx, dy; };
static Stone stone(const Courses& c, float x, float y) {
  auto line = [&](int j) { return (j + c.uneven * .8f * (chance(j, 31, 5) - .5f)) * c.h; }; int j = int(std::floor(y / c.h)); if (y < line(j)) j--; else if (y >= line(j + 1)) j++; const float at = x / c.w - c.shift * j - (c.uneven > 0 ? chance(j, 7, 5) : 0);
  auto post = [&](int i) { return i + c.uneven * .8f * (chance(i, j, 6) - .5f); }; int i = int(std::floor(at)); if (at < post(i)) i--; else if (at >= post(i + 1)) i++; const float l = (at - post(i)) * c.w, r = (post(i + 1) - at) * c.w, b = y - line(j), t = line(j + 1) - y, m = std::min({l, r, b, t});
  return {1 + c.vary * (chance(i, j, 7) - .5f), m, m == l ? -1.f : m == r ? 1.f : 0.f, m == b ? -1.f : m == t ? 1.f : 0.f};
}
struct Bounds { float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
  void add(F3 p) { const float v[3] = {p.x, p.y, p.z}; for (int i = 0; i < 3; i++) lo[i] = std::min(lo[i], v[i]), hi[i] = std::max(hi[i], v[i]); } void add(const Bounds& b) { add(F3{b.lo[0], b.lo[1], b.lo[2]}); add(F3{b.hi[0], b.hi[1], b.hi[2]}); }
  float area() const { float x = hi[0] - lo[0], y = hi[1] - lo[1], z = hi[2] - lo[2]; return x < 0 ? 0 : x * y + y * z + z * x; } };
struct Ray { F3 o, d; float inv[3]; Ray(F3 o_, F3 d_) : o(o_), d(d_) { const float v[3] = {d.x, d.y, d.z}; for (int i = 0; i < 3; i++) inv[i] = 1 / (std::fabs(v[i]) > 1e-12f ? v[i] : 1e-12f); } };
struct Tree {
  struct Node { Bounds b; int first, count; }; std::vector<Node> node; std::vector<int> item;
  void build(const std::vector<Bounds>& b) { item.resize(b.size()); std::iota(item.begin(), item.end(), 0); if (!b.empty()) { node.push_back({}); split(b, 0, 0, int(b.size())); } }
  void split(const std::vector<Bounds>& b, int at, int from, int to) {
    Bounds all, mid; for (int i = from; i < to; i++) { const Bounds& q = b[item[i]]; all.add(q); mid.add(F3{q.lo[0] + q.hi[0], q.lo[1] + q.hi[1], q.lo[2] + q.hi[2]}); } node[at] = {all, from, to - from}; if (to - from <= 3) return;
    int axis = 0; for (int i = 1; i < 3; i++) if (mid.hi[i] - mid.lo[i] > mid.hi[axis] - mid.lo[axis]) axis = i; const float lo = mid.lo[axis], wide = mid.hi[axis] - lo; int cut = (from + to) / 2;
    auto bin = [&](int i) { return std::min(15, int((b[i].lo[axis] + b[i].hi[axis] - lo) / wide * 16)); };
    if (wide > 0) { Bounds box[16]; int n[16] = {}; for (int i = from; i < to; i++) { int k = bin(item[i]); box[k].add(b[item[i]]); n[k]++; } float best = 1e38f; int where = 0; for (int k = 1; k < 16; k++) { Bounds l, r; int a = 0, c = 0; for (int i = 0; i < 16; i++) if (n[i]) i < k ? (l.add(box[i]), a += n[i]) : (r.add(box[i]), c += n[i]); if (!a || !c) continue; float cost = l.area() * a + r.area() * c; if (cost < best) best = cost, where = k; }
      if (where) cut = int(std::partition(item.begin() + from, item.begin() + to, [&](int i) { return bin(i) < where; }) - item.begin()); }
    int kids = int(node.size()); node.resize(kids + 2); node[at].first = kids; node[at].count = 0; split(b, kids, from, cut); split(b, kids + 1, cut, to);
  }
  template <class F> void walk(const Ray& r, float& far, F hit) const { if (node.empty()) return; int stack[96], n = 0; stack[n++] = 0; const float o[3] = {r.o.x, r.o.y, r.o.z};
    while (n) { const Node& q = node[stack[--n]]; float a = 0, b = far; for (int i = 0; i < 3; i++) { float x = (q.b.lo[i] - o[i]) * r.inv[i], y = (q.b.hi[i] - o[i]) * r.inv[i]; a = std::max(a, std::min(x, y)); b = std::min(b, std::max(x, y) * 1.000001f); } if (a > b) continue; if (q.count) { for (int i = 0; i < q.count; i++) if (hit(item[q.first + i])) return; } else { stack[n++] = q.first; stack[n++] = q.first + 1; } } }
};
struct Placed { const Object* object; const Mesh* mesh; const Tree* tree; const Rows* rows; int number; F3 row[3], move, back[3]; };
struct Hit { float t; const Placed* what = nullptr; int triangle = 0; float u = 0, v = 0; };
static F3 by(const F3* m, F3 p) { return {dot(m[0], p), dot(m[1], p), dot(m[2], p)}; }
int main(int argc, char** arg) try {
  if (argc < 14) return fprintf(stderr, "usage: look places.json out.png ex ey ez tx ty tz tan_half_height sun_x sun_y sun_z day|night|shape [exposure]\n"), 2;
  Scene s = read_scene(arg[1]); auto f3 = [&](int i) { return F3{float(atof(arg[i])), float(atof(arg[i + 1])), float(atof(arg[i + 2]))}; }; const F3 eye = f3(3), aim = f3(6), sun = unit(f3(10)); const float tan_half = float(atof(arg[9])); const std::string mode = arg[13]; const bool night = mode == "night", shape = mode == "shape"; const float exposure = argc > 14 ? float(atof(arg[14])) : night ? .1f : 1;
  const std::string folder = std::string(arg[1]).substr(0, std::string(arg[1]).find_last_of('/') + 1); std::vector<Rows> rows; for (auto& n : s.names) rows.push_back(read_rows(folder + n));
  Pool pool; std::vector<std::vector<Tree>> trees(s.objects.size()); std::vector<std::pair<int, int>> job; for (size_t o = 0; o < s.objects.size(); o++) { trees[o].resize(s.objects[o].meshes.size()); for (size_t m = 0; m < trees[o].size(); m++) job.push_back({int(o), int(m)}); }
  pool.run(int(job.size()), 0, [&](int j, int, Costs&) { const Mesh& m = s.objects[job[j].first].meshes[job[j].second]; std::vector<Bounds> b(m.index.size() / 3); for (size_t i = 0; i < m.index.size(); i++) b[i / 3].add(m.at[m.index[i]]); trees[job[j].first][job[j].second].build(b); });
  std::vector<Placed> all; std::vector<Lamp> lamp; auto turn = [](const double* q, V3 p) { V3 u{q[0], q[1], q[2]}, t = cross(u, p) * 2; return p + t * q[3] + cross(u, t); }; const Placement& home = s.places.at(0); const double undo[4] = {-home.rot[0], -home.rot[1], -home.rot[2], home.rot[3]};
  for (const Placement& p : s.places) { auto place = [&](V3 v) { return turn(undo, turn(p.rot, v) + (p.at - home.at)); }; const V3 zero = place({0, 0, 0}); const F3 X = narrow(place({1, 0, 0}) - zero), Y = narrow(place({0, 1, 0}) - zero), Z = narrow(place({0, 0, 1}) - zero), T = narrow(zero); const F3 r[3] = {{X.x, Y.x, Z.x}, {X.y, Y.y, Z.y}, {X.z, Y.z, Z.z}}; const Object& o = s.objects[p.object];
    for (const Part& q : o.parts) { Placed a{&o, &o.meshes[q.mesh], &trees[p.object][q.mesh], &rows[p.object], q.mesh, {}, by(r, q.move) + T, {}}; const F3 c[3] = {{q.row[0].x, q.row[1].x, q.row[2].x}, {q.row[0].y, q.row[1].y, q.row[2].y}, {q.row[0].z, q.row[1].z, q.row[2].z}}; for (int i = 0; i < 3; i++) a.row[i] = {dot(r[i], c[0]), dot(r[i], c[1]), dot(r[i], c[2])};
      const F3 &A = a.row[0], &B = a.row[1], &C = a.row[2]; const F3 i = cross(B, C), j = cross(C, A), k = cross(A, B); const float d = 1 / dot(A, i); a.back[0] = F3{i.x, j.x, k.x} * d; a.back[1] = F3{i.y, j.y, k.y} * d; a.back[2] = F3{i.z, j.z, k.z} * d; all.push_back(a); }
    for (Lamp l : o.lamps) { l.at = by(r, l.at) + T; l.aim = by(r, l.aim); lamp.push_back(l); } }
  std::vector<Bounds> b(all.size()); for (size_t i = 0; i < all.size(); i++) { const Bounds& q = all[i].tree->node[0].b; for (int c = 0; c < 8; c++) b[i].add(by(all[i].row, {c & 1 ? q.hi[0] : q.lo[0], c & 2 ? q.hi[1] : q.lo[1], c & 4 ? q.hi[2] : q.lo[2]}) + all[i].move); } Tree top; top.build(b);
  auto trace = [&](F3 o, F3 d, float far, bool any) { Hit h{far}; top.walk(Ray(o, d), h.t, [&](int i) { const Placed& a = all[i]; const Mesh& m = *a.mesh; const Ray r(by(a.back, o - a.move), by(a.back, d)); a.tree->walk(r, h.t, [&](int t) {
      const F3 &A = m.at[m.index[3 * t]], e = m.at[m.index[3 * t + 1]] - A, f = m.at[m.index[3 * t + 2]] - A, p = cross(r.d, f); const float q = dot(e, p); if (q == 0) return false; const F3 w = r.o - A; const float u = dot(w, p) / q; if (u < 0 || u > 1) return false; const F3 x = cross(w, e); const float v = dot(r.d, x) / q; if (v < 0 || u + v > 1) return false; const float z = dot(f, x) / q; if (z > 0 && z < h.t) { h = {z, &a, t, u, v}; return any; } return false; }); return any && h.what; }); return h; };
  const F3 front = unit(aim - eye), right = unit(cross(front, F3{0, 1, 0})), up = cross(right, front); Picture out; constexpr int T = 64; std::vector<Rect> tile; for (int y = 0; y < HEIGHT; y += T) for (int x = 0; x < WIDTH; x += T) tile.push_back({x, y, std::min(x + T, WIDTH), std::min(y + T, HEIGHT)});
  pool.run(int(tile.size()), 0, [&](int k, int, Costs&) { const Rect t = tile[k]; std::vector<float> r(T * T), g(T * T), bl(T * T); uint32_t seed = uint32_t(k) * 2654435761u + 1; auto some = [&] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return float(seed >> 8) / 16777216.f; };
    for (int y = t.y0; y < t.y1; y++) for (int x = t.x0; x < t.x1; x++) { F3 sum; constexpr int N = 3; for (int i = 0; i < N * N; i++) {
      const float px = (x + (i % N + .5f) / N - WIDTH / 2.f) * tan_half / (HEIGHT / 2), py = (HEIGHT / 2.f - y - (i / N + .5f) / N) * tan_half / (HEIGHT / 2); const F3 d = unit(front + right * px + up * py); const Hit h = trace(eye, d, 1e6f, false); if (!h.what) { sum = sum + (night ? F3{.02f, .03f, .06f} : F3{.1f, .2f, .45f} + F3{.2f, .23f, .2f} * std::pow(1 - std::max(0.f, d.y), 3.f)); continue; }
      const Mesh& m = *h.what->mesh; const uint32_t* v = &m.index[3 * h.triangle]; const F3 e = m.at[v[1]] - m.at[v[0]], f = m.at[v[2]] - m.at[v[0]]; auto turned = [&](F3 n) { const F3* q = h.what->back; return unit(q[0] * n.x + q[1] * n.y + q[2] * n.z); };
      const F3 flat = turned(cross(e, f)); F3 n = turned(m.normal[v[0]] * (1 - h.u - h.v) + m.normal[v[1]] * h.u + m.normal[v[2]] * h.v); Material a = h.what->object->materials[m.material[h.triangle]];
      if (const Courses& c = h.what->rows->material[m.material[h.triangle]]; c.on) {
        const auto& w = h.what->rows->mesh[h.what->number]; const auto &A = w[v[0]], &B = w[v[1]], &C = w[v[2]]; const float bx = B[0] - A[0], by_ = B[1] - A[1], cx = C[0] - A[0], cy = C[1] - A[1]; const Stone q = stone(c, A[0] + bx * h.u + cx * h.v, A[1] + by_ * h.u + cy * h.v);
        const float pixel = h.t * tan_half / (HEIGHT / 2) * 1.5f, fine = std::clamp(2 - 4 * pixel / c.h, 0.f, 1.f), joint = std::clamp((c.joint * .5f + pixel * .5f - q.edge) / pixel, 0.f, std::min(1.f, c.joint / pixel)); a.base = a.base * (1 + fine * ((q.shade * (1 + joint * (c.dark - 1))) - 1));
        const float D = bx * cy - by_ * cx, bevel = c.joint + .004f; if (D != 0 && q.edge < bevel && pixel < bevel) { const F3 X = (e * cy - f * by_) * (1 / D), Y = (f * bx - e * cx) * (1 / D); const F3 *R = h.what->row, slope = unit(by(R, X)) * q.dx + unit(by(R, Y)) * q.dy; n = unit(n + slope * std::min(.7f, c.depth / bevel) * fine); } } if (shape) { uint32_t c = uint32_t(h.triangle) * 2654435761u ^ uint32_t(h.what - all.data()) * 40503u; c ^= c >> 15; const float l = .35f + .65f * std::fabs(dot(n, d)); sum = sum + F3{.3f + (c & 255) / 400.f, .3f + (c >> 8 & 255) / 400.f, .3f + (c >> 16 & 255) / 400.f} * l; continue; }
      if (dot(flat, d) > 0) { sum = sum + F3{4, 0, 4}; continue; }     // a back side seen from outside is a mistake: bright pink
      const F3 p = eye + d * h.t + flat * (2e-4f + 2e-6f * h.t); F3 light = a.emit * (night ? 1.f : 0.f);
      F3 in; { int open = 0; constexpr int M = 3; for (int j = 0; j < M; j++) { const float z = some(), w = 6.2831853f * some(), q = std::sqrt(1 - z); const F3 x1 = unit(cross(std::fabs(n.y) < .9f ? F3{0, 1, 0} : F3{1, 0, 0}, n)), y1 = cross(n, x1); const F3 o = x1 * (q * std::cos(w)) + y1 * (q * std::sin(w)) + n * std::sqrt(z); if (dot(o, flat) > 0 && !trace(p, o, 12, true).what) open++; } in = (night ? F3{.02f, .03f, .06f} : F3{.3f, .33f, .38f}) * (.25f + .75f * open / M); }
      if (!night && dot(n, sun) > 0 && !trace(p, sun, 1e5f, true).what) in = in + F3{1.5f, 1.3f, 1.f} * dot(n, sun);
      if (night) for (const Lamp& l : lamp) { const F3 to = l.at - p; const float d2 = dot(to, to), dist = std::sqrt(d2); const F3 w = to * (1 / dist); const float c = dot(n, w); if (c <= 0) continue; const bool spot = dot(l.aim, l.aim) > 0; float cone = 1, share = 1; if (spot) { cone = std::clamp((-dot(w, l.aim) - l.cos_outer) / std::max(1e-4f, l.cos_inner - l.cos_outer), 0.f, 1.f); share = (1 - .5f * (l.cos_inner + l.cos_outer)) / 2; } const float e1 = l.lumens / (12.566f * share) * cone * c / d2 / 3.14159f; if (e1 < .004f || trace(p, w, dist - .002f, true).what) continue; in = in + l.color * e1; }
      sum = sum + light + F3{in.x * a.base.x, in.y * a.base.y, in.z * a.base.z}; }
      const int o = (y - t.y0) * T + x - t.x0; r[o] = sum.x / (N * N); g[o] = sum.y / (N * N); bl[o] = sum.z / (N * N); }
    finish(out, t, r.data(), g.data(), bl.data(), T, exposure); });
  write_png(arg[2], out); return 0;
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
