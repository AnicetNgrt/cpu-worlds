// Draws plants with a small path tracer, to judge their shape and to measure them. Not the engine.
// Values of species.def can be tried without building again.
// draw <what> <seed> <out.ppm> [rays per pixel] [age] [crowd] [picture height] [name=value ...]     what: a tree of species.def, or grass, or grass_wide
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string_view>
#include "../materials/table.hpp"
#include "grass.hpp"
#include "stand.hpp"
using namespace cw::plants;
namespace {
struct Box { F3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
  void add(F3 p) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)}; }
  void add(const Box& b) { add(b.lo); add(b.hi); }
  float area() const { F3 d = hi - lo; return d.x < 0 ? 0 : d.x * d.y + d.y * d.z + d.z * d.x; } };
struct Knot { Box box; int first, count; };  // count 0: children at first and first + 1
struct Ray { F3 at, way, one; };
float &axis_of(F3& v, int a) { return a == 0 ? v.x : a == 1 ? v.y : v.z; }
struct Tree3 {  // boxes around things, split where it costs least
  std::vector<Knot> knots; std::vector<int> order;
  void build(const std::vector<Box>& boxes) {
    order.resize(boxes.size()); for (size_t i = 0; i < order.size(); i++) order[i] = int(i);
    knots.assign(1, {}); knots.reserve(boxes.size() * 2 + 2); std::vector<int> open{0}; knots[0] = {{}, 0, int(order.size())}; for (auto& b : boxes) knots[0].box.add(b);
    while (!open.empty()) {
      int k = open.back(); open.pop_back(); int first = knots[k].first, count = knots[k].count; if (count <= 3) continue;
      Box mid; for (int i = first; i < first + count; i++) mid.add((boxes[order[i]].lo + boxes[order[i]].hi) * 0.5f);
      float best = 1e30f; int ba = -1, bs = 0; constexpr int B = 16; F3 lo = mid.lo, size = mid.hi - mid.lo;
      auto bin = [&](int i, int a) { F3 c = (boxes[i].lo + boxes[i].hi) * 0.5f - lo; return std::min(B - 1, int(axis_of(c, a) / axis_of(size, a) * B)); };
      for (int a = 0; a < 3; a++) { if (axis_of(size, a) < 1e-9f) continue; Box b[B], l, r; int n[B] = {}, left = 0; float ra[B];
        for (int i = first; i < first + count; i++) { int s = bin(order[i], a); b[s].add(boxes[order[i]]); n[s]++; }
        for (int s = B - 1; s > 0; s--) { r.add(b[s]); ra[s] = r.area(); }
        for (int s = 1; s < B; s++) { l.add(b[s - 1]); left += n[s - 1]; float c = l.area() * left + ra[s] * (count - left); if (left && left < count && c < best) best = c, ba = a, bs = s; } }
      int m = ba < 0 ? first + count / 2 : int(std::partition(order.begin() + first, order.begin() + first + count, [&](int i) { return bin(i, ba) < bs; }) - order.begin());
      int c = int(knots.size()); knots.push_back({{}, first, m - first}); knots.push_back({{}, m, first + count - m}); knots[k].first = c; knots[k].count = 0;
      for (int s = 0; s < 2; s++) { for (int i = knots[c + s].first; i < knots[c + s].first + knots[c + s].count; i++) knots[c + s].box.add(boxes[order[i]]); open.push_back(c + s); }
    }
  }
  template <class Try> void walk(const Ray& r, float& far, Try&& test) const {
    auto enter = [&](const Box& b) { float t0 = 0, t1 = far; for (int a = 0; a < 3; a++) { float o = (&r.at.x)[a], i = (&r.one.x)[a], p = ((&b.lo.x)[a] - o) * i, q = ((&b.hi.x)[a] - o) * i; t0 = std::max(t0, std::min(p, q)); t1 = std::min(t1, std::max(p, q)); } return t0 <= t1 ? t0 : 1e30f; };
    if (order.empty()) return; int stack[96], n = 0; if (enter(knots[0].box) < far) stack[n++] = 0;
    while (n) { const Knot& k = knots[stack[--n]];
      if (k.count) { for (int i = 0; i < k.count; i++) if (test(order[k.first + i])) return; continue; }
      float a = enter(knots[k.first].box), b = enter(knots[k.first + 1].box); int near = a <= b ? 0 : 1; if (std::max(a, b) < far) stack[n++] = k.first + 1 - near; if (std::min(a, b) < far) stack[n++] = k.first + near; }
  }
};
struct Model { Mesh m; Tree3 tree; const Species* kind = nullptr;
  void ready() { std::vector<Box> b(m.part.size()); for (size_t i = 0; i < b.size(); i++) for (int k = 0; k < 3; k++) b[i].add(m.at[m.index[3 * i + k]]); tree.build(b); } };
struct Placed { const Model* model; F3 at, x, y, z;  // axes of the plant in the world, as long as its size along them
  Placed(const Model* m, F3 at, float round = 0, float wide = 1, float high = 1, bool lies = false) : model(m), at(at), x(F3{std::cos(round), std::sin(round), 0} * wide), y(lies ? F3{0, 0, wide} : F3{-std::sin(round), std::cos(round), 0} * wide), z(lies ? F3{std::sin(round), -std::cos(round), 0} * high : F3{0, 0, high}) {}
  F3 out(F3 p) const { return x * p.x + y * p.y + z * p.z; }
  F3 in(F3 p) const { return {dot(p, x) / dot(x, x), dot(p, y) / dot(y, y), dot(p, z) / dot(z, z)}; }
  F3 normal(F3 n) const { return unit(x * (n.x / dot(x, x)) + y * (n.y / dot(y, y)) + z * (n.z / dot(z, z))); } };
struct Scene { std::vector<std::unique_ptr<Model>> models; std::vector<Placed> places; Tree3 tree;
  Model& add() { models.push_back(std::make_unique<Model>()); return *models.back(); }
  void ready() { std::vector<Box> b(places.size()); for (size_t i = 0; i < b.size(); i++) { auto& p = places[i]; Box q = p.model->tree.knots[0].box; for (int k = 0; k < 8; k++) b[i].add(p.at + p.out(F3{k & 1 ? q.lo.x : q.hi.x, k & 2 ? q.lo.y : q.hi.y, k & 4 ? q.lo.z : q.hi.z})); } tree.build(b); } };
struct Hit { float t = 1e9f; int place = -1, tri = -1; float u, v; };
F3 inverse(F3 d) { auto f = [](float v) { return 1 / (std::fabs(v) < 1e-9f ? 1e-9f : v); }; return {f(d.x), f(d.y), f(d.z)}; }
bool trace(const Scene& s, F3 at, F3 way, Hit& h, bool any) {
  bool found = false; Ray world{at, way, inverse(way)};
  s.tree.walk(world, h.t, [&](int i) {
    const Placed& p = s.places[i]; Ray r{p.in(at - p.at), p.in(way), {}}; r.one = inverse(r.way); const Mesh& m = p.model->m;
    p.model->tree.walk(r, h.t, [&](int t) {
      F3 a = m.at[m.index[3 * t]], e = m.at[m.index[3 * t + 1]] - a, f = m.at[m.index[3 * t + 2]] - a, q = cross(r.way, f); float d = dot(e, q); if (std::fabs(d) < 1e-16f) return false;
      F3 o = r.at - a; float u = dot(o, q) / d; if (u < 0 || u > 1) return false; F3 c = cross(o, e); float v = dot(r.way, c) / d; if (v < 0 || u + v > 1) return false;
      float w = dot(f, c) / d; if (w < 1e-5f || w >= h.t) return false; h = {w, i, t, u, v}; found = true; return any; });
    return any && found; });
  return found;
}
struct Look { F3 back, through; };  // share of light sent back and let through, linear Rec.709. Measured leaves are in materials/table.hpp; that they let through as much as they send back, and yellower, is a stand-in
F3 seen(cw::material::detail::Stuff s) { const float* c = cw::material::detail::STUFF_COLOUR[s]; return {c[0], c[1], c[2]}; }
Look look(Part p, uint8_t amount, const Species* kind) {
  float f = amount / 255.f; auto mixed = [&](F3 a, F3 b) { return a * (1 - f) + b * f; };
  namespace m = cw::material::detail;
  switch (p) {
case BARK: { if (!kind) return {{0.13f, 0.10f, 0.07f}, {}}; const Three& c = amount > 14 ? kind->bark : kind->twig; return {{c[0], c[1], c[2]}, {}}; }
    case LEAF: { F3 c = mixed(seen(m::dry_grass), seen(m::leaf)); return {c, {c.x, c.y * 1.25f, c.z * 0.3f}}; }
    case NEEDLE: { F3 c = mixed(seen(m::dry_grass), seen(m::needle)); return {c * 0.8f, {c.x * 0.2f, c.y * 0.25f, c.z * 0.06f}}; }
    case BLADE: { F3 c = mixed(seen(m::dry_grass), seen(m::grass)); return {c, {c.x * 0.9f, c.y * 1.1f, c.z * 0.3f}}; }
    case STRAW: return {{0.22f, 0.21f, 0.08f}, {0.05f, 0.05f, 0.01f}};
    case EAR: return {mixed({0.36f, 0.24f, 0.13f}, {0.17f, 0.17f, 0.07f}), {0.09f, 0.07f, 0.03f}};
  }
  return {};
}
struct Chance { uint64_t s; float operator()() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return float(s >> 40) * 0x1p-24f; } };
const F3 SUN = unit({-0.55f, -0.45f, 0.62f}); const F3 SUNLIGHT = F3{1.0f, 0.90f, 0.76f} * 5.2f;
F3 times(F3 a, F3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
F3 sky(F3 d) { float h = std::max(0.f, d.z), k = std::exp(-h * 3.5f); return F3{0.20f, 0.38f, 0.80f} * (1 - k) + F3{0.72f, 0.82f, 0.95f} * k; }
F3 around(F3 n, Chance& c) { float a = 6.2831853f * c(), r = c(), q = std::sqrt(r); F3 s = aside(n), t = cross(n, s); return unit(s * (q * std::cos(a)) + t * (q * std::sin(a)) + n * std::sqrt(1 - r)); }
F3 light(const Scene& s, F3 at, F3 way, Chance& c) {
  F3 sum, left{1, 1, 1};
  for (int bounce = 0; bounce < 5; bounce++) {
    Hit h; if (!trace(s, at, way, h, false)) { sum = sum + times(left, sky(way)); break; }
    const Placed& p = s.places[h.place]; const Mesh& m = p.model->m; const uint32_t* i = &m.index[3 * h.tri];
    F3 flat = unit(cross(m.at[i[1]] - m.at[i[0]], m.at[i[2]] - m.at[i[0]])), n = unit(m.normal[i[0]] * (1 - h.u - h.v) + m.normal[i[1]] * h.u + m.normal[i[2]] * h.v); flat = p.normal(flat); n = p.normal(n);
    if (dot(flat, way) > 0) flat = flat * -1;
    if (dot(n, flat) < 0) n = n * -1;
    Look k = look(m.part[h.tri], m.amount[h.tri], p.model->kind); if (p.model == s.models[0].get()) k = {{0.085f, 0.060f, 0.038f}, {}};
    at = at + way * h.t; F3 sun = unit(SUN + F3{c() - 0.5f, c() - 0.5f, c() - 0.5f} * 0.009f); float facing = dot(flat, sun), cosine = std::fabs(dot(n, sun)); F3 lit = facing > 0 ? k.back : k.through;
    if (lit.y > 0) { Hit block; block.t = 1e9f; if (!trace(s, at + flat * (facing > 0 ? 2e-4f : -2e-4f), sun, block, true)) {
      sum = sum + times(times(left, lit), SUNLIGHT) * (cosine * 0.3183f * 3.1416f * 0.5f);
      if (facing > 0 && m.part[h.tri] != BARK) { F3 half = unit(sun - way); float shine = std::pow(std::max(0.f, dot(n, half)), 60.f) * 0.35f; sum = sum + times(left, SUNLIGHT) * (shine * 0.12f); } } }
    float a = k.back.y, b = k.through.y; bool pass = c() * (a + b) < b; F3 weight = pass ? k.through * ((a + b) / b) : k.back * ((a + b) / a); way = around(pass ? n * -1 : n, c); at = at + flat * (dot(way, flat) > 0 ? 2e-4f : -2e-4f); left = times(left, weight);
    float go = std::min(1.f, 4 * std::max({left.x, left.y, left.z})); if (c() >= go) break; left = left * (1 / go);  // weak light ends early, the rest carries its share
  }
  return sum;
}
float tone(float v) { v = v * (2.51f * v + 0.03f) / (v * (2.43f * v + 0.59f) + 0.14f); v = std::clamp(v, 0.f, 1.f); return v <= 0.0031308f ? 12.92f * v : 1.055f * std::pow(v, 1 / 2.4f) - 0.055f; }
void picture(const Scene& s, F3 eye, F3 to, float fov, int W, int H, int rays, const char* path) {
  F3 ahead = unit(to - eye), right = unit(cross(ahead, {0, 0, 1})), up = cross(right, ahead); float k = 2 * std::tan(fov / 2) / H; std::vector<uint8_t> out(size_t(W) * H * 3); std::vector<F3> seen(size_t(W) * H);
#pragma omp parallel for schedule(dynamic, 4)
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { Chance c{(uint64_t(y) * W + x + 1) * 0x9e3779b97f4a7c15ull}; for (int i = 0; i < 4; i++) c(); F3 sum;
    for (int r = 0; r < rays; r++) sum = sum + light(s, eye, unit(ahead + right * ((x + c() - W * 0.5f) * k) + up * ((H * 0.5f - y - c()) * k)), c);
    seen[size_t(y) * W + x] = sum * (1.f / rays); }
  double mean = 0; for (F3 c : seen) mean += std::log(0.02 + c.y); const float open = std::clamp(float(0.33 / std::exp(mean / double(seen.size()))), 0.8f, 6.f);  // the eye opens in the dark of a wood
  for (size_t i = 0; i < seen.size(); i++) for (int k = 0; k < 3; k++) out[3 * i + k] = uint8_t(tone((&seen[i].x)[k] * open) * 255 + 0.5f);
  FILE* f = fopen(path, "wb"); if (!f) { perror(path); exit(1); } fprintf(f, "P6\n%d %d\n255\n", W, H); fwrite(out.data(), 1, out.size(), f); fclose(f);
}
void change(Species& k, std::string_view name, double v) {
  auto put = [&](auto& to) { if constexpr (std::is_arithmetic_v<std::remove_reference_t<decltype(to)>>) to = std::remove_reference_t<decltype(to)>(v); };
#define FIELD(type, field, ...) if (name == #field) put(k.field);
#include "species.def"
#undef FIELD
}
double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
Meadow meadow(int64_t, int64_t) { return {}; }
Meadow lawn(int64_t, int64_t) { return {0.6f, 0.4f, 0.95f, 0.22f, 0.75f}; }
// A wood from stand(): each tree is one of a few grown shapes, turned and stretched to its height and crown.
void wood(Scene& s, uint64_t seed, const char* path, int rays, int H, Land l) {
  constexpr int N = 3 * GROUP, SHAPES = 3; double t0 = seconds(); auto stems = stand(seed, 0, 64000, 64000, N, [&](int64_t, int64_t) { return l; }); double t1 = seconds();
  int alive = 0; for (auto& q : stems) alive += q.life == ALIVE; float side = N * PLACE; printf("wood: %d trees, %.0f per hectare, and %zu dead ones; %.1f ms per hectare\n", alive, alive / (side * side) * 1e4, stems.size() - alive, (t1 - t0) * 1e3 / (side * side) * 1e4);
  struct Shape { Model *green, *dead; float height, crown; }; constexpr int SIZES = 3, KINDS = sizeof TREES / sizeof TREES[0]; const float size[SIZES] = {1, 0.65f, 0.3f}; std::vector<Shape> shapes(size_t(KINDS) * SIZES * SHAPES);
  std::vector<bool> used(KINDS); for (auto& q : stems) used[q.kind] = true;
  for (size_t i = 0; i < shapes.size(); i++) if (used[i / (SIZES * SHAPES)]) shapes[i].green = &s.add(), shapes[i].dead = &s.add();
#pragma omp parallel for schedule(dynamic, 1)
  for (size_t i = 0; i < shapes.size(); i++) if (used[i / (SIZES * SHAPES)]) {
    const Species& k = TREES[i / (SIZES * SHAPES)]; const float h = std::min(l.height, tallest(int(i / (SIZES * SHAPES)))) * size[i / SHAPES % SIZES]; Tree t = grow(k, seed + i, int(8 + h * 2.4f), {h * 1.15f, l.trees * (i / SHAPES % SIZES ? 1 : 0.7f)});
    std::vector<float> out; float top = 0; for (auto& n : t.wood) top = std::max(top, n.at.z), out.push_back(std::hypot(n.at.x, n.at.y)); std::nth_element(out.begin(), out.begin() + out.size() * 97 / 100, out.end());
    shapes[i].height = top; shapes[i].crown = out[out.size() * 97 / 100]; for (Model* m : {shapes[i].green, shapes[i].dead}) m->kind = &k, m->m = shape(t, m == shapes[i].dead ? 0 : k.leaf == NEEDLES ? 0.015f : 0.35f, m == shapes[i].dead ? 0.03f : 0.004f), m->ready();
  }
  const F3 eye{0, -side * 0.42f, 1.7f};
  for (auto& q : stems) {
    F3 at{q.x * PLACE - side / 2, q.y * PLACE - side / 2, 0}; if (length(at - eye) < 1 + q.crown * 0.6f) continue; const float full = std::min(l.height, tallest(q.kind)); int z = q.height > 0.8f * full ? 0 : q.height > 0.45f * full ? 1 : 2; const Shape& m = shapes[(q.kind * SIZES + z) * SHAPES + q.seed % SHAPES];
    float high = q.height / m.height, wide = q.life == ALIVE ? std::clamp(q.crown / m.crown, 0.6f * high, 1.7f * high) : high; s.places.push_back({q.life == ALIVE ? m.green : m.dead, at, float(q.seed % 6283) * 1e-3f, wide, high, q.life == LOG});
  }
  Model* patch[8]; for (auto& p : patch) p = &s.add();
#pragma omp parallel for schedule(dynamic, 1)
  for (int i = 0; i < 8; i++) patch[i]->m = shape(grass(seed, 0, 32 * i, 0, 32, lawn), 0.15f, 3), patch[i]->ready();
  for (int y = -40; y < 40; y++) for (int x = -40; x < 40; x++) s.places.push_back({patch[cw::mix(uint64_t(y * 64 + x)) & 7], {x * 32 * TUFT, y * 32 * TUFT, 0}});
  double t2 = seconds(); s.ready(); double t3 = seconds(); picture(s, eye, {0, 0, l.height * 0.3f}, 0.95f, H * 16 / 9, H, rays, path); printf("%.1f s to grow and shape, %.1f s to sort, %.1f s to draw\n", t2 - t1, t3 - t2, seconds() - t3);
}
}  // namespace
int main(int argc, char** argv) {
  if (argc < 4) return fprintf(stderr, "usage: draw <what> <seed> <out.ppm> [rays per pixel] [age] [crowd] [picture height] [name=value ...]\n"), 2;
  const char* what = argv[1]; uint64_t seed = strtoull(argv[2], nullptr, 10); int rays = argc > 4 ? atoi(argv[4]) : 32, age = argc > 5 ? atoi(argv[5]) : 45; float crowd = argc > 6 ? float(atof(argv[6])) : 0; int H = argc > 7 ? atoi(argv[7]) : 900, W = H * 16 / 9;
  Scene s; Model& ground = s.add(); for (F3 p : {F3{-900, -900, 0}, F3{900, -900, 0}, F3{900, 900, 0}, F3{-900, 900, 0}}) ground.m.point(p, {0}); ground.m.triangle(0, 1, 2, BARK, 0); ground.m.triangle(0, 2, 3, BARK, 0); ground.ready(); s.places.push_back({&ground, {0, 0, 0}});
  if (!strncmp(what, "grass", 5)) {
    constexpr int N = 32; double t0 = seconds(); auto blades = grass(seed, 0, 5000, 7000, N, meadow); double t1 = seconds(); Model& g = s.add(); g.m = shape(blades, 1, 5); double t2 = seconds(); float side = N * TUFT, ground_m2 = side * side;
    printf("grass: %.2f m2, %zu blades (%.0f per m2), %zu triangles, %zu bytes as blades, %zu as triangles; %.0f ns per blade to grow, %.0f to shape, %.2f ms per m2\n", ground_m2, blades.size(), blades.size() / ground_m2, g.m.part.size(), blades.size() * sizeof(Blade), g.m.bytes(), (t1 - t0) * 1e9 / blades.size(), (t2 - t1) * 1e9 / blades.size(), (t2 - t0) * 1e3 / ground_m2);
    g.ready(); bool wide = !strcmp(what, "grass_wide"); int reach = wide ? 8 : 2;
    struct Spot { Model* m; int x, y; }; std::vector<Spot> spots;
    for (int y = wide ? 0 : -1; y < reach; y++) for (int x = -reach; x < reach; x++) { Model* q = x || y ? &s.add() : &g; spots.push_back({q, x, y}); s.places.push_back({q, {x * side, y * side, 0}}); }
#pragma omp parallel for schedule(dynamic, 1)
    for (size_t i = 0; i < spots.size(); i++) if (auto [q, x, y] = spots[i]; q != &g) { q->m = shape(grass(seed, 0, 5000 + x * N, 7000 + y * N, N, meadow), wide ? 0.4f : 1, wide ? 4 : 5); q->ready(); }
    s.ready(); if (wide) picture(s, {1, -1.5f, 1.6f}, {2, 12, 0.2f}, 0.9f, W, H, rays, argv[3]); else picture(s, {1.9f, -1.2f, 0.62f}, {1.95f, 1.2f, 0.50f}, 0.80f, W, H, rays, argv[3]);
    return 0;
  }
  float tall = crowd > 0 ? 26 : 22, trees = 0.8f; for (int i = 8; i < argc; i++) { if (!strncmp(argv[i], "tall=", 5)) tall = float(atof(argv[i] + 5)); if (!strncmp(argv[i], "trees=", 6)) trees = float(atof(argv[i] + 6)); }
  if (!strcmp(what, "wood")) return wood(s, seed, argv[3], rays, H, {uint8_t(crowd), trees, tall, float(age), 0.4f}), 0;
  Species kind{}; const Species* k = &kind; for (auto& t : TREES) if (!strcmp(t.name, what)) kind = t; if (!kind.name) return fprintf(stderr, "no such plant\n"), 2;
  for (int i = 8; i < argc; i++) if (const char* e = strchr(argv[i], '=')) { std::string_view n(argv[i], e - argv[i]); if (n.starts_with("up")) kind.up.v[n[2] - '0'] = float(atof(e + 1)); else change(kind, n, atof(e + 1)); }
  double t0 = seconds(); Tree t = grow(*k, seed, age, {tall, crowd}); double t1 = seconds(); Model& m = s.add(); m.kind = k; m.m = shape(t, k->leaf == NEEDLES ? 0.04f : 1, 0); double t2 = seconds();
  float top = 0, wide = 0, trunk = 0; size_t leaves = 0; double leaf_area = 0; for (auto& n : t.wood) top = std::max(top, n.at.z), wide = std::max(wide, std::hypot(n.at.x, n.at.y)), trunk = std::max(trunk, n.at.z > 1.3f ? n.radius : 0);
  for (size_t i = 0; i < m.m.part.size(); i++) if (m.m.part[i] == LEAF || m.m.part[i] == NEEDLE) { leaves++; F3 a = m.m.at[m.m.index[3 * i]]; leaf_area += 0.5 * length(cross(m.m.at[m.m.index[3 * i + 1]] - a, m.m.at[m.m.index[3 * i + 2]] - a)); }
  printf("%s: %d years, %.1f m tall, %.1f m wide, trunk %.0f cm, %zu wood pieces, %zu leaf triangles, %.0f m2 of leaves (%.1f layers), %zu bytes as wood, %zu as %zu triangles; %.1f ms to grow, %.1f ms to shape (%.0f ns per triangle)\n", k->name, age, top, 2 * wide, trunk * 200, t.wood.size(), leaves, leaf_area, leaf_area / (3.1416 * wide * wide), t.wood.size() * sizeof(Node), m.m.bytes(), m.m.part.size(), (t1 - t0) * 1e3, (t2 - t1) * 1e3, (t2 - t1) * 1e9 / m.m.part.size());
  fflush(stdout); m.ready(); s.places.push_back({&m, {0, 0, 0}});
  s.tree.build({}); s.ready(); double seen_sky[4][2] = {}; Chance dice{seed + 77};  // is `sky` right? Compared with rays, for leaves in four groups from dark to open
  for (int i = 0; i < 4000; i++) { size_t q = size_t(dice() * m.m.part.size()); if (m.m.part[q] == BARK) continue; uint32_t v = m.m.index[3 * q]; int open = 0; for (int r = 0; r < 24; r++) { Hit h; F3 way = around({0, 0, 1}, dice); open += !trace(s, m.m.at[v] + way * 0.02f, way, h, true); }
    int g = m.m.sky[v] / 64; seen_sky[g][0] += open / 24.; seen_sky[g][1]++; }
  printf("sky given and seen by rays:"); for (int g = 0; g < 4; g++) printf(" %.2f %.2f (%.0f leaves),", 0.125 + 0.25 * g, seen_sky[g][0] / std::max(1., seen_sky[g][1]), seen_sky[g][1]); puts("");
  Model* patch[8]; for (auto& p : patch) p = &s.add();
#pragma omp parallel for schedule(dynamic, 1)
  for (int i = 0; i < 8; i++) patch[i]->m = shape(grass(seed, 0, 32 * i, 0, 32, lawn), 0.15f, 3), patch[i]->ready();
  for (int y = -9; y < 9; y++) for (int x = -9; x < 9; x++) s.places.push_back({patch[cw::mix(uint64_t(y * 64 + x)) & 7], {x * 32 * TUFT, y * 32 * TUFT, 0}});
  s.ready(); float d = std::max(top, 2.2f * wide); picture(s, {0, -d * 1.55f, 1.7f}, {0, 0, top * 0.47f}, 0.75f, H * 9 / 11, H, rays, argv[3]);
}
