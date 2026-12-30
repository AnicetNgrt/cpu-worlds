// A small ray caster to look at exported objects: sun with hard shadows, even sky with nearby darkening, and the lamps themselves at night. For comparing with pictures of the old game, not for speed.
// Usage: look FOLDER/places.json OUT.png  ex ey ez  tx ty tz  tan_half_height  sun_x sun_y sun_z  day|night|shape  [exposure [hour]]
// Eye, target and sun in the objects' own axes: metres, y up. shape: every triangle gets a colour of its own.
#include "../../engine/shared/picture.hpp"
#include "extras.hpp"
#include <algorithm>
#include <array>
#include <numeric>
using namespace cw;
static F3 times(F3 a, F3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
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
struct Placed { const Object* object; const Mesh* mesh; const Tree* tree; const Extras* rows; const Extras::Part* extra; int number; F3 row[3], move, back[3]; };
struct Hit { float t; const Placed* what = nullptr; int triangle = 0; float u = 0, v = 0; };
static F3 by(const F3* m, F3 p) { return {dot(m[0], p), dot(m[1], p), dot(m[2], p)}; }
int main(int argc, char** arg) try {
  if (argc < 14) return fprintf(stderr, "usage: look places.json out.png ex ey ez tx ty tz tan_half_height sun_x sun_y sun_z day|night|shape [exposure]\n"), 2;
  Scene s = read_scene(arg[1]); auto f3 = [&](int i) { return F3{float(atof(arg[i])), float(atof(arg[i + 1])), float(atof(arg[i + 2]))}; }; const F3 eye = f3(3), aim = f3(6), sun = unit(f3(10)); const float tan_half = float(atof(arg[9])); const std::string mode = arg[13]; const bool night = mode == "night", shape = mode == "shape"; const float exposure = argc > 14 ? float(atof(arg[14])) : night ? .1f : 1;
  const std::string folder = std::string(arg[1]).substr(0, std::string(arg[1]).find_last_of('/') + 1); std::vector<Extras> rows; for (size_t i = 0; i < s.names.size(); i++) rows.push_back(read_extras(folder + s.names[i], s.objects[i]));
  // The rooms behind the windows are one more object, drawn only through glass.
  std::vector<Placed> inside; const std::string list = read_file(arg[1]); const Json places = Json::parse(list); const bool rooms = places.has("rooms"); if (rooms) { s.objects.push_back(read_glb(folder + places["rooms"].text)); rows.push_back(read_extras(folder + places["rooms"].text, s.objects.back())); }
  Pool pool; std::vector<std::vector<Tree>> trees(s.objects.size()); std::vector<std::pair<int, int>> job; for (size_t o = 0; o < s.objects.size(); o++) { trees[o].resize(s.objects[o].meshes.size()); for (size_t m = 0; m < trees[o].size(); m++) job.push_back({int(o), int(m)}); }
  pool.run(int(job.size()), 0, [&](int j, int, Costs&) { const Mesh& m = s.objects[job[j].first].meshes[job[j].second]; std::vector<Bounds> b(m.index.size() / 3); for (size_t i = 0; i < m.index.size(); i++) b[i / 3].add(m.at[m.index[i]]); trees[job[j].first][job[j].second].build(b); });
  std::vector<Placed> all; std::vector<Lamp> lamp; auto turn = [](const double* q, V3 p) { V3 u{q[0], q[1], q[2]}, t = cross(u, p) * 2; return p + t * q[3] + cross(u, t); }; const Placement& home = s.places.at(0); const double undo[4] = {-home.rot[0], -home.rot[1], -home.rot[2], home.rot[3]};
  for (const Placement& p : s.places) { auto place = [&](V3 v) { return turn(undo, turn(p.rot, v) + (p.at - home.at)); }; const V3 zero = place({0, 0, 0}); const F3 X = narrow(place({1, 0, 0}) - zero), Y = narrow(place({0, 1, 0}) - zero), Z = narrow(place({0, 0, 1}) - zero), T = narrow(zero); const F3 r[3] = {{X.x, Y.x, Z.x}, {X.y, Y.y, Z.y}, {X.z, Y.z, Z.z}}; const Object& o = s.objects[p.object];
    for (const Part& q : o.parts) { Placed a{&o, &o.meshes[q.mesh], &trees[p.object][q.mesh], &rows[p.object], &rows[p.object].part[size_t(&q - o.parts.data())], q.mesh, {}, by(r, q.move) + T, {}}; const F3 c[3] = {{q.row[0].x, q.row[1].x, q.row[2].x}, {q.row[0].y, q.row[1].y, q.row[2].y}, {q.row[0].z, q.row[1].z, q.row[2].z}}; for (int i = 0; i < 3; i++) a.row[i] = {dot(r[i], c[0]), dot(r[i], c[1]), dot(r[i], c[2])};
      const F3 &A = a.row[0], &B = a.row[1], &C = a.row[2]; const F3 i = cross(B, C), j = cross(C, A), k = cross(A, B); const float d = 1 / dot(A, i); a.back[0] = F3{i.x, j.x, k.x} * d; a.back[1] = F3{i.y, j.y, k.y} * d; a.back[2] = F3{i.z, j.z, k.z} * d; all.push_back(a); }
    for (Lamp l : o.lamps) { l.at = by(r, l.at) + T; l.aim = by(r, l.aim); lamp.push_back(l); } }
  if (rooms) for (const Part& q : s.objects.back().parts) inside.push_back({&s.objects.back(), &s.objects.back().meshes[q.mesh], &trees.back()[q.mesh], &rows.back(), &rows.back().part[size_t(&q - s.objects.back().parts.data())], q.mesh, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {}, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}});
  std::vector<Bounds> b(all.size()); for (size_t i = 0; i < all.size(); i++) { const Bounds& q = all[i].tree->node[0].b; for (int c = 0; c < 8; c++) b[i].add(by(all[i].row, {c & 1 ? q.hi[0] : q.lo[0], c & 2 ? q.hi[1] : q.lo[1], c & 4 ? q.hi[2] : q.lo[2]}) + all[i].move); } Tree top; top.build(b);
  auto meet = [](const Placed& a, F3 o, F3 d, Hit& h, bool any) { const Mesh& m = *a.mesh; const Ray r(by(a.back, o - a.move), by(a.back, d)); a.tree->walk(r, h.t, [&](int t) {
      const F3 &A = m.at[m.index[3 * t]], e = m.at[m.index[3 * t + 1]] - A, f = m.at[m.index[3 * t + 2]] - A, p = cross(r.d, f); const float q = dot(e, p); if (q == 0) return false; const F3 w = r.o - A; const float u = dot(w, p) / q; if (u < 0 || u > 1) return false; const F3 x = cross(w, e); const float v = dot(r.d, x) / q; if (v < 0 || u + v > 1) return false; const float z = dot(f, x) / q; if (z > 0 && z < h.t) { h = {z, &a, t, u, v}; return any; } return false; }); return any && h.what; };
  auto trace = [&](F3 o, F3 d, float far, bool any) { Hit h{far}; top.walk(Ray(o, d), h.t, [&](int i) { return meet(all[i], o, d, h, any); }); return h; };
  auto sky = [&](F3 d) { return night ? F3{.02f, .03f, .06f} : F3{.1f, .2f, .45f} + F3{.2f, .23f, .2f} * std::pow(1 - std::max(0.f, d.y), 3.f); };
  auto any_way = [](F3 n, float z, float w) { const float q = std::sqrt(1 - z); const F3 x = unit(cross(std::fabs(n.y) < .9f ? F3{0, 1, 0} : F3{1, 0, 0}, n)), y = cross(n, x); return x * (q * std::cos(6.2831853f * w)) + y * (q * std::sin(6.2831853f * w)) + n * std::sqrt(z); };
  struct Point { F3 p, flat, n, base, glow; const room::Window* window; bool lamp; };
  auto spot = [&](const Hit& h, F3 at, float pixel) {
    const Mesh& m = *h.what->mesh; const uint32_t* v = &m.index[3 * h.triangle]; const F3 e = m.at[v[1]] - m.at[v[0]], f = m.at[v[2]] - m.at[v[0]]; auto turned = [&](F3 n) { const F3* q = h.what->back; return unit(q[0] * n.x + q[1] * n.y + q[2] * n.z); };
    Point o; o.flat = turned(cross(e, f)); o.n = turned(m.normal[v[0]] * (1 - h.u - h.v) + m.normal[v[1]] * h.u + m.normal[v[2]] * h.v); int id = m.material[h.triangle]; const Extras::Part& extra = *h.what->extra; if (!extra.colours.empty()) id = extra.colours[size_t(std::upper_bound(h.what->rows->first[h.what->number].begin(), h.what->rows->first[h.what->number].end(), h.triangle) - h.what->rows->first[h.what->number].begin())]; const Material& a = h.what->object->materials[id]; o.base = a.base; o.glow = a.emit * (night ? 1.f : 0.f); o.lamp = h.what->rows->in_lamps[size_t(id)]; o.p = at + o.flat * (2e-4f + 2e-6f * h.t); o.window = extra.window >= 0 ? &h.what->rows->window[size_t(extra.window)] : nullptr;
    if (const auto& [on, p] = h.what->rows->material[id]; on) {
      const auto& w = h.what->rows->mesh[h.what->number]; const auto &A = w[v[0]], &B = w[v[1]], &C = w[v[2]]; const float bx = B[0] - A[0], by_ = B[1] - A[1], cx = C[0] - A[0], cy = C[1] - A[1], D = bx * cy - by_ * cx, mean[3] = {a.base.x, a.base.y, a.base.z};
      const pattern::Spot q = pattern::look(p, mean, A[0] + bx * h.u + cx * h.v, A[1] + by_ * h.u + cy * h.v, pixel); o.base = {q.colour[0], q.colour[1], q.colour[2]};
      if (D != 0) { const F3 X = (e * cy - f * by_) * (1 / D), Y = (f * bx - e * cx) * (1 / D); const F3* R = h.what->row; o.n = unit(o.n - unit(by(R, X)) * q.slope[0] - unit(by(R, Y)) * q.slope[1]); } }
    return o; };
  // rough: one lamp, picked by how much it would give. Otherwise every lamp that counts, and one of the weak ones for all of them.
  auto direct = [&](const Point& q, bool rough, auto& some) { F3 in;
    if (!night) { if (dot(q.n, sun) > 0 && dot(q.flat, sun) > 0 && !trace(q.p, sun, 1e5f, true).what) in = F3{1.5f, 1.3f, 1.f} * dot(q.n, sun); return in; }
    struct Gift { const Lamp* l; float e; }; thread_local std::vector<Gift> gift; gift.clear(); float all_ = 0;
    for (const Lamp& l : lamp) { const F3 to = l.at - q.p; const float d2 = dot(to, to); if (l.lumens < .002f * d2) continue; const F3 w = to * (1 / std::sqrt(d2)); const float c = dot(q.n, w); if (c <= 0) continue; const bool spot = dot(l.aim, l.aim) > 0; float cone = 1, share = 1; if (spot) { cone = std::clamp((-dot(w, l.aim) - l.cos_outer) / std::max(1e-4f, l.cos_inner - l.cos_outer), 0.f, 1.f); share = (1 - .5f * (l.cos_inner + l.cos_outer)) / 2; } const float e = l.lumens / (12.566f * share) * cone * c / d2 / 3.14159f; if (e > .001f) gift.push_back({&l, e}), all_ += e; }
    auto free = [&](const Lamp& l) { const F3 to = l.at - q.p; const float dist = std::sqrt(dot(to, to)); return !trace(q.p, to * (1 / dist), dist - .002f, true).what; };
    float weak = 0; if (!rough) for (Gift& g : gift) { if (g.e < .06f * all_) { weak += g.e; continue; } if (free(*g.l)) in = in + g.l->color * g.e; g.e = 0; } else weak = all_;
    if (weak > 0) { float pick = some() * weak; for (Gift& g : gift) if (g.e > 0 && (pick -= g.e) <= 0) { if (free(*g.l)) in = in + g.l->color * weak; break; } }
    return in; };
  // Through the glass: the curtain, or the room with its lamps, the light from outside and the sun's patch on the floor.
  const float bright = night ? 1.f : 1.f / 9000;      // by day the picture's white is far brighter than a lamp's light, here as much as the eye would adapt
  const float hour = argc > 15 ? float(atof(arg[15])) : night ? 22.3f : 10.3f; const F3 outside = night ? F3{.02f, .025f, .04f} : F3{.42f, .42f, .42f};
  auto behind = [&](const Point& q, const Placed& pane, F3 d, F3 light, auto& some) {
    const room::Window& w = *q.window; // The record is in the object's axes: go there by way of the glass itself, whose mesh is a box of size 1.
    const F3 X = unit(F3{pane.row[0].x, pane.row[1].x, pane.row[2].x}), Y = unit(F3{pane.row[0].y, pane.row[1].y, pane.row[2].y}), m = pane.move, N = unit(F3{pane.row[0].z, pane.row[1].z, pane.row[2].z}); room::Window t = w; const F3 mid = m + N * dot(q.p - m, N); auto three = [](float* to, F3 v) { to[0] = v.x; to[1] = v.y; to[2] = v.z; }; three(t.mid, mid); three(t.right, X); three(t.up, Y); three(t.out, N);
    const float at[3] = {q.p.x, q.p.y, q.p.z}, way[3] = {d.x, d.y, d.z}; const room::Behind b = room::look_in(t, at, way, hour); float share[2]; room::lamps(w, hour, share); const Extras::Room& in = rows.back().rooms[w.room]; const Placed& shape_ = inside[w.room]; const Object& o = s.objects.back(); const F3 from{b.from[0], b.from[1], b.from[2]}, go{b.way[0], b.way[1], b.way[2]};
    auto burn = [&](F3 p, F3 n) { F3 sum; float flux = 0; F3 tint; for (size_t i = 0; i < in.lamp.size(); i++) { const Lamp& l = o.lamps[in.from + i]; const float k = share[in.lamp[i].first ? 1 : 0] * l.lumens * bright; if (k <= 0) continue; flux += k; tint = tint + l.color * k; const F3 to = l.at - p; const float d2 = dot(to, to), far = std::sqrt(d2), c = dot(n, to) / far; if (c <= 0) continue; Hit h{far - in.lamp[i].second * 1.1f}; if (h.t > 0 && !meet(shape_, p, to * (1 / far), h, true)) sum = sum + l.color * (k * c / (12.566f * std::max(d2, .01f)) / 3.14159f); }
      const float area = 2 * (in.w * in.h + in.w * in.d + in.h * in.d); return flux > 0 ? sum + tint * (.8f / area / 3.14159f) : sum; };      // the rest comes back from walls that keep about half
    if (b.cloth) return times(light * b.fold + burn(from + go * (.13f / go.z), {0, 0, 1}) * (w.through / 255.f), {b.colour[0], b.colour[1], b.colour[2]});
    Hit h{60}; meet(shape_, from, go, h, false); if (!h.what) return outside * .1f; const Point e = spot(h, from + go * h.t, .005f); if (dot(e.flat, go) > 0) return F3{};
    for (size_t i = 0; i < in.lamp.size(); i++) { const Lamp& l = o.lamps[in.from + i]; const F3 a = e.p - l.at; const float r = in.lamp[i].second; if (dot(a, a) < r * r * 1.3f) return l.color * (share[in.lamp[i].first ? 1 : 0] * l.lumens * bright / (39.48f * r * r)); }
    F3 got = burn(e.p, e.n); const float hx = w.half[0] * std::fabs(w.scale[0]), hy = w.half[1] * w.scale[1]; const F3 spot_{w.at[0] + (some() * 2 - 1) * hx, w.at[1] + (some() * 2 - 1) * hy, 0}, to = spot_ - e.p; const float d2 = std::max(.05f, dot(to, to)), far = std::sqrt(d2), c1 = dot(e.n, to) / far, c2 = -to.z / far;
    if (c1 > 0 && c2 > 0) { Hit k{far * .99f}; if (!meet(shape_, e.p, to * (1 / far), k, true)) got = got + outside * std::min(1.f, c1 * c2 * 4 * hx * hy / (3.14159f * d2)); } got = got + outside * (.25f * hx * hy / (in.w * in.h));
    if (!night) { const F3 g{dot(sun, X) * w.scale[0], dot(sun, Y) * w.scale[1], -dot(sun, N)}; if (g.z < 0 && dot(e.n, unit(g)) > 0) { const float l = e.p.z / -g.z, x = e.p.x + g.x * l - w.at[0], y = e.p.y + g.y * l - w.at[1]; Hit k{l}; if (std::fabs(x) < hx && std::fabs(y) < hy && !meet(shape_, e.p, g, k, true) && !trace(mid + X * (x / w.scale[0]) + Y * (y / w.scale[1]) + N * .002f, sun, 1e5f, true).what) got = got + F3{1.5f, 1.3f, 1.f} * (dot(e.n, unit(g)) * .8f); } }
    return times(got, e.base); };
  const F3 front = unit(aim - eye), right = unit(cross(front, F3{0, 1, 0})), up = cross(right, front); Picture out; constexpr int T = 64; std::vector<Rect> tile; for (int y = 0; y < HEIGHT; y += T) for (int x = 0; x < WIDTH; x += T) tile.push_back({x, y, std::min(x + T, WIDTH), std::min(y + T, HEIGHT)});
  pool.run(int(tile.size()), 0, [&](int k, int, Costs&) { const Rect t = tile[k]; std::vector<float> r(T * T), g(T * T), bl(T * T); uint32_t seed = uint32_t(k) * 2654435761u + 1; auto some = [&] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return float(seed >> 8) / 16777216.f; };
    for (int y = t.y0; y < t.y1; y++) for (int x = t.x0; x < t.x1; x++) { F3 sum; constexpr int N = 3; for (int i = 0; i < N * N; i++) {
      const float px = (x + (i % N + .5f) / N - WIDTH / 2.f) * tan_half / (HEIGHT / 2), py = (HEIGHT / 2.f - y - (i / N + .5f) / N) * tan_half / (HEIGHT / 2); const F3 d = unit(front + right * px + up * py); const Hit h = trace(eye, d, 1e6f, false); if (!h.what) { sum = sum + sky(d); continue; }
      const Point q = spot(h, eye + d * h.t, h.t * tan_half / (HEIGHT / 2) * 1.5f);
      if (shape) { uint32_t c = uint32_t(h.triangle) * 2654435761u ^ uint32_t(h.what - all.data()) * 40503u; c ^= c >> 15; const float l = .35f + .65f * std::fabs(dot(q.n, d)); sum = sum + F3{.3f + (c & 255) / 400.f, .3f + (c >> 8 & 255) / 400.f, .3f + (c >> 16 & 255) / 400.f} * l; continue; }
      if (dot(q.flat, d) > 0) { sum = sum + F3{4, 0, 4}; continue; }     // a back side seen from outside is a mistake: bright pink
      F3 around; constexpr int M = 3; for (int j = 0; j < M; j++) { const F3 o = any_way(q.n, some(), some()); if (dot(o, q.flat) <= 0) continue; const Hit g = trace(q.p, o, 60, false); if (!g.what) { around = around + (night ? sky(o) : F3{.24f, .28f, .36f}); continue; }
        const Point e = spot(g, q.p + o * g.t, .3f); if (dot(e.flat, o) < 0) around = around + (e.lamp ? F3{} : e.glow) + times(direct(e, true, some) + sky({0, 1, 0}) * .35f, e.base); }      // what the things around send on, once
      const F3 light = around * (1.f / M) + direct(q, false, some); if (!q.window || inside.empty()) { sum = sum + q.glow + times(light, q.base); continue; }
      const F3 o = d - q.flat * (2 * dot(d, q.flat)); const Hit g = trace(q.p, o, 1e5f, false); F3 image = sky(o); if (g.what) { const Point e = spot(g, q.p + o * g.t, .02f * g.t); image = e.glow + times(direct(e, true, some) + sky({0, 1, 0}) * .35f, e.base); }
      const float f = room::mirror(-dot(d, q.flat)); sum = sum + image * f + behind(q, *h.what, d, light, some) * (1 - f); }
      const int o = (y - t.y0) * T + x - t.x0; r[o] = sum.x / (N * N); g[o] = sum.y / (N * N); bl[o] = sum.z / (N * N); }
    finish(out, t, r.data(), g.data(), bl.data(), T, exposure); });
  write_png(arg[2], out); return 0;
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
