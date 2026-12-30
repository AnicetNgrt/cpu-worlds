// Finds and draws everything one square can see, nearest first. The same walk serves the camera and the shadow pages.
#pragma once
#include <algorithm>
#include "ground.hpp"
#include "plants.hpp"
namespace cw::tri {
// How far trees and blades reach, in metres for an eye with 935 pixels per unit (60 degrees); zooming in carries them farther.
inline constexpr float TREE_RANGE = 2600, TREE_FADE = 700, GRASS_RANGE = 170, GRASS_FADE = 90, PLAIN_SCALE = 935, TREE_TEXELS = 0.2f;  // shadow pages with fewer pixels per metre hold no trees
struct Instance { V3 at; F3 row[3]; float scale; const Model* model; float sway, turn; F3 up; int place; };  // row: model axes to planet axes, with scale. place: -1 for plants
struct Grove { std::vector<Instance> trees; F3 at; V3 center; float radius; struct Part { F3 at; float radius; int from, to; }; std::vector<Part> parts; };
struct World {
  Standin* planet = nullptr; Cache<Skin> skins; Cache<Grove> groves; std::vector<Instance> built; std::vector<Model> models; std::vector<Model> trees; int body = PELAGOS;
  struct Root { V3 at; float r; int face, cx, cy; }; std::vector<Root> roots;
  const Skin* skin(TileId id, Costs& c, int back) { return skins.get(key_of(id), [&] { c.enter(REFINE); auto s = make_skin(*planet, id); c.enter(back); return s; }); }
  const Grove* grove(int face, uint32_t x, uint32_t y, Costs& c, int back) {
    TileId id{uint8_t(body), uint8_t(face), 16, x, y};
    return groves.get(key_of(id), [&] {
      c.enter(REFINE); auto g = std::make_unique<Grove>(); auto list = planet->trees(id); std::sort(list.begin(), list.end(), [](const Tree& a, const Tree& b) { return std::make_pair(a.at.y, a.at.z) < std::make_pair(b.at.y, b.at.z); }); if (list.empty()) { c.enter(back); g->radius = -1; return g; }
      V3 lo = list[0].at, hi = lo; for (auto& t : list) { lo = {std::min(lo.x, t.at.x), std::min(lo.y, t.at.y), std::min(lo.z, t.at.z)}; hi = {std::max(hi.x, t.at.x), std::max(hi.y, t.at.y), std::max(hi.z, t.at.z)}; } g->center = (lo + hi) * 0.5;
      std::vector<int> items(list.size()); for (size_t i = 0; i < items.size(); i++) items[i] = int(i); std::vector<std::pair<int, int>> runs; divide(items, 0, int(items.size()), 24, 0.5f, [&](int i) { return narrow(list[i].at - g->center); }, runs); std::vector<Ball> all;
      for (auto [a, b] : runs) {
        std::vector<Ball> balls; int from = int(g->trees.size());
        for (int i = a; i < b; i++) {
          const Tree& t = list[items[i]]; uint64_t h = mix(uint64_t(std::llround(t.at.y * 64)) * 31 ^ uint64_t(std::llround(t.at.z * 64))); Instance n{}; n.model = &trees[(t.kind ? 1 : 0) * 3 + h % 3]; n.at = t.at; n.scale = t.height / TREE; n.sway = 1; n.turn = float(h >> 20 & 1023) / 1024; n.place = -1;
          V3 up = unit(t.at), e = unit(cross(V3{0, 0, 1}, up + V3{1e-9, 0, 0})), o = cross(up, e), x = e * std::cos(t.turn) + o * std::sin(t.turn), z = cross(x, up); n.up = narrow(up);
          n.row[0] = F3{float(x.x), float(up.x), float(z.x)} * n.scale; n.row[1] = F3{float(x.y), float(up.y), float(z.y)} * n.scale; n.row[2] = F3{float(x.z), float(up.z), float(z.z)} * n.scale;
          F3 m = n.model->at; balls.push_back({narrow(t.at - g->center) + F3{dot(n.row[0], m), dot(n.row[1], m), dot(n.row[2], m)}, (n.model->radius + 0.3f) * n.scale}); g->trees.push_back(n);
        }
        Ball q = around(balls); g->parts.push_back({q.at, q.r, from, int(g->trees.size())}); all.push_back(q);
      }
      Ball q = around(all); g->at = q.at; g->radius = q.r; c.enter(back); return g;
    });
  }
  void open_roots(Costs& c) { for (int f = 0; f < 6; f++) { const Skin* s = skin({uint8_t(body), uint8_t(f), 0, 0, 0}, c, REFINE); for (int y = 0; y < CHUNKS; y++) for (int x = 0; x < CHUNKS; x++) { auto& b = s->bound[y * CHUNKS + x]; roots.push_back({s->center + V3{b.at.x, b.at.y, b.at.z}, b.radius + 9000, f, x, y}); } } }
};
enum Kind : uint8_t { GROUND, BUILT, LEAF, BLADE };
struct Drawn { Kind kind; uint8_t place; int first; const Skin* skin; const Cluster* cluster; const Model* model; const Instance* what; int tris; };  // tris: where a blade's corners lie in Walk::tris
struct Look3 { F3 row[3]; F3 move; };  // model axes to view space
struct Walk {
  Square square; Arena arena; std::vector<Drawn> drawn; World* world = nullptr; Eye eye; float reach = 1, tree_range = 0, tree_fade = 0, grass_range = 0, grass_fade = 0, limit = 0.7f; double time = 0; float px0 = 0, py0 = 0; Costs* costs = nullptr; int stage = VISIBLE; std::vector<int> tris;
  struct Item { float w; int kind; const void* a; int b, c, d; }; std::vector<Item> heap; std::vector<Look3> looks;
  struct Tally { uint64_t chunks = 0, clusters = 0, triangles = 0, blades = 0, items = 0, trees = 0; } tally;
  void push(Item i) { heap.push_back(i); std::push_heap(heap.begin(), heap.end(), [](const Item& a, const Item& b) { return a.w < b.w; }); }
  // Is any part of this ball inside the square and not hidden? Gives its nearest w.
  float lx, ly, hx, hy, ln, lm, hn, hm;  // side planes
  bool sees(F3 c, float r, float& w) {
    if (eye.parallel) {
      float s = eye.scale, x = square.cx + c.x * s, y = square.cy + c.y * s, q = r * s; w = r - c.z; if (x + q < 0 || x - q > N || y + q < 0 || y - q > N) return false;
      return !square.hidden(std::max(0, int(x - q)), std::max(0, int(y - q)), std::min(N - 1, int(x + q)), std::min(N - 1, int(y + q)), w);
    }
    if (c.z + r < NEAR || (c.x - lx * c.z) * ln < -r || (hx * c.z - c.x) * hn < -r || (c.y - ly * c.z) * lm < -r || (hy * c.z - c.y) * hm < -r) return false;
    float z = c.z - r; if (z <= r * 0.25f + NEAR) { w = z > NEAR ? 1 / z : 1 / NEAR; return !square.hidden(0, 0, N - 1, N - 1, w); }
    w = 1 / z; float i = 1 / c.z, tx = c.x * i, ty = c.y * i, q = eye.scale * r * w * std::sqrt(1 + tx * tx + ty * ty) + 1, x = square.cx + eye.scale * tx, y = square.cy + eye.scale * ty;
    int x0 = std::max(0, int(std::max(x - q, 0.f))), x1 = std::min(N - 1, int(std::min(x + q, float(N)))), y0 = std::max(0, int(std::max(y - q, 0.f))), y1 = std::min(N - 1, int(std::min(y + q, float(N)))); if (x0 > x1 || y0 > y1) return false;
    return !square.hidden(x0, y0, x1, y1, w);
  }
  float on_screen(float size, F3 c, float r) const { return eye.parallel ? size * eye.scale : size * eye.scale / std::max(std::sqrt(dot(c, c)) - r, NEAR); }
  F3 view(V3 p) const { return eye.turn(narrow(p - eye.at)); }
  void start(World& w, const Eye& e, float axis_x, float axis_y, float allowed, double t, Costs& c, int s) {
    world = &w; eye = e; reach = e.scale / PLAIN_SCALE; tree_range = TREE_RANGE * reach; tree_fade = TREE_FADE * reach; grass_range = GRASS_RANGE * reach; grass_fade = GRASS_FADE * reach; limit = allowed; time = t; costs = &c; stage = s; square.start(eye, axis_x, axis_y); arena.used = 0; drawn.clear(); { V3 up = unit(e.at + V3{1e-9, 0, 0}), east = unit(cross(V3{0, 0, 1}, up)); breeze = eye.turn(narrow(east * 0.93 + cross(up, east) * 0.36)); } heap.clear(); looks.clear(); looks.reserve(65536);
    lx = -axis_x / e.scale; hx = (N - axis_x) / e.scale; ly = -axis_y / e.scale; hy = (N - axis_y) / e.scale; ln = 1 / std::sqrt(1 + lx * lx); hn = 1 / std::sqrt(1 + hx * hx); lm = 1 / std::sqrt(1 + ly * ly); hm = 1 / std::sqrt(1 + hy * hy);
  }
  // A place is below the horizon when the smooth ball of the planet covers it.
  bool sunk(V3 p, float r) const { if (eye.parallel) return false; const double R = RADIUS[world->body] - 12000 * (length(eye.at) > RADIUS[world->body] + 40000); double a = length(eye.at), b = length(p) + r; if (a <= R) return false; double d = length(p - eye.at) - r; return b > R ? d > std::sqrt(a * a - R * R) + std::sqrt(b * b - R * R) : d > std::sqrt(a * a - R * R); }
  void run() {
    for (auto& r : world->roots) { F3 c = view(r.at); float w; if (!sunk(r.at, r.r) && sees(c, r.r, w)) push({w, 0, nullptr, 0, r.face << 28 | r.cx, r.cy}); }
    for (auto& b : world->built) { F3 c = view(b.at + V3{dot(b.row[0], b.model->at), dot(b.row[1], b.model->at), dot(b.row[2], b.model->at)}); float w, r = b.model->radius * b.scale; if (sees(c, r, w)) plant(b, w); }
    while (!heap.empty()) {
      std::pop_heap(heap.begin(), heap.end(), [](const Item& a, const Item& b) { return a.w < b.w; }); Item i = heap.back(); heap.pop_back(); tally.items++;
      if (i.kind == 0) ground(i); else if (i.kind == 1) node(i); else if (i.kind == 2) cluster(i); else grove(i);
    }
  }
  void plant(const Instance& n, float w) { Look3 l; F3 rows[3] = {eye.right, eye.down, eye.ahead}; for (int k = 0; k < 3; k++) l.row[k] = n.row[0] * rows[k].x + n.row[1] * rows[k].y + n.row[2] * rows[k].z; l.move = view(n.at); looks.push_back(l); push({w, 1, &n, int(looks.size()) - 1, 0, 0}); }
  static F3 put(const Look3& l, F3 p) { return F3{dot(l.row[0], p), dot(l.row[1], p), dot(l.row[2], p)} + l.move; }
  void node(const Item& it) {
    const Instance& n = *static_cast<const Instance*>(it.a); const Wide& w = n.model->nodes[it.c ? it.c - 1 : int(n.model->nodes.size()) - 1]; const Look3& l = looks[it.b]; M16 on = M16((1u << w.count) - 1);
    auto turn = [&](const float* x, const float* y, const float* z, F16& a, F16& b, F16& c) { F16 X = F16::load(x), Y = F16::load(y), Z = F16::load(z); a = mad(X, l.row[0].x, mad(Y, l.row[0].y, mad(Z, l.row[0].z, l.move.x))); b = mad(X, l.row[1].x, mad(Y, l.row[1].y, mad(Z, l.row[1].z, l.move.y))); c = mad(X, l.row[2].x, mad(Y, l.row[2].y, mad(Z, l.row[2].z, l.move.z))); };
    F16 x, y, z, r = F16::load(w.r) * n.scale + (n.sway > 0 ? 0.25f * n.scale : 0.f), k = eye.scale * n.scale;
    if (eye.parallel) on &= F16::load(w.error) * k > limit;
    else { turn(w.ex, w.ey, w.ez, x, y, z); F16 d = max(sqrt(x * x + y * y + z * z) - F16::load(w.er) * n.scale, NEAR); on &= F16::load(w.error) * k > d * limit; }
    if (!on) return;
    turn(w.x, w.y, w.z, x, y, z); if (!eye.parallel) on &= ((x - z * lx) * ln >= -r) & ((z * hx - x) * hn >= -r) & ((y - z * ly) * lm >= -r) & ((z * hy - y) * hm >= -r) & ((z + r) >= NEAR);
    alignas(64) float X[16], Y[16], Z[16], Q[16]; x.store(X); y.store(Y); z.store(Z); r.store(Q);
    for (; on; on &= on - 1) {
      int i = __builtin_ctz(on); float near; if (w.child[i] < 0) { const Cluster& c = n.model->clusters[~w.child[i]]; if (c.own_error > 0 && on_screen(c.own_error * n.scale, put(l, c.own_at), c.own_radius * n.scale) > limit) continue; }
      if (!sees({X[i], Y[i], Z[i]}, Q[i], near)) continue;
      push({near, w.child[i] < 0 ? 2 : 1, it.a, it.b, w.child[i] < 0 ? ~w.child[i] : w.child[i] + 1, 0});
    }
  }
  void cluster(const Item& it) {
    const Instance& n = *static_cast<const Instance*>(it.a); const Cluster& c = n.model->clusters[it.c]; const Look3& l = looks[it.b]; float w;
    if (!sees(put(l, c.at), (c.radius + (n.sway > 0 ? 0.25f : 0)) * n.scale, w)) return;
    arena.need(272); int first = arena.used; const float *x = &n.model->x[c.v0], *y = &n.model->y[c.v0], *z = &n.model->z[c.v0]; F3 bend{}; if (n.sway > 0 && !eye.parallel) { F3 v = Standin::wind(n.at, time); float s = float(std::sin(time * 1.7 + n.turn * 6.28) * 0.4 + 0.6); bend = eye.turn(v * (0.0011f * n.scale * s)); }
    for (int i = 0; i < c.verts; i += 16) {
      F16 X = F16::load(x + i), Y = F16::load(y + i), Z = F16::load(z + i), h = max(Y, 0.f); h = h * h * 0.12f;
      mad(X, l.row[0].x, mad(Y, l.row[0].y, mad(Z, l.row[0].z, mad(h, bend.x, l.move.x)))).store(&arena.x[first + i]); mad(X, l.row[1].x, mad(Y, l.row[1].y, mad(Z, l.row[1].z, mad(h, bend.y, l.move.y)))).store(&arena.y[first + i]);
      mad(X, l.row[2].x, mad(Y, l.row[2].y, mad(Z, l.row[2].z, mad(h, bend.z, l.move.z)))).store(&arena.z[first + i]);
    }
    tally.clusters++; tally.triangles += c.tris;
    if (square.draw(arena, first, c.verts, &n.model->corners[c.t0], c.tris, uint32_t(drawn.size()) << 8, c.two_sided)) { arena.used += (c.verts + 15) & ~15; drawn.push_back({n.place < 0 ? LEAF : BUILT, uint8_t(n.place < 0 ? 255 : n.place), first, nullptr, &c, n.model, &n, 0}); }
  }
  void grove(const Item& it) {
    const Grove& g = *static_cast<const Grove*>(it.a); float w; if (it.b < 0) { for (size_t p = 0; p < g.parts.size(); p++) if (sees(view(g.center) + eye.turn(g.parts[p].at), g.parts[p].radius, w)) push({w, 3, it.a, int(p), 0, 0}); return; }
    const auto& p = g.parts[it.b]; if (!sees(view(g.center) + eye.turn(p.at), p.radius, w)) return;
    for (int i = p.from; i < p.to; i++) {
      const Instance& n = g.trees[i]; F3 c = view(n.at) + eye.turn(F3{dot(n.row[0], n.model->at), dot(n.row[1], n.model->at), dot(n.row[2], n.model->at)}); float d = tree_distance(n.at); if (d > tree_range - tree_fade * n.turn) continue;
      if (sees(c, (n.model->radius + 0.3f) * n.scale, w)) tally.trees++, plant(n, w);
    }
  }
  F3 breeze{};  // where the wind bends grass, in view space
  float tree_distance(V3 p) const { return eye.parallel ? 0 : float(length(p - eye.at)); }
  void ground(const Item& it) {
    int L = it.b, face = it.c >> 28 & 7, cx = it.c & 0xfffffff, cy = it.d; TileId id{uint8_t(world->body), uint8_t(face), uint8_t(L), uint32_t(cx) / CHUNKS, uint32_t(cy) / CHUNKS}; const Skin* s = world->skin(id, *costs, stage);
    int ix = cx % CHUNKS, iy = cy % CHUNKS; const Bound& b = s->bound[iy * CHUNKS + ix]; F3 base = view(s->center), c = base + eye.turn(b.at); float w; if (!sees(c, b.radius + (b.canopy ? 10 : 0) + b.error * 2, w)) return;
    float side = s->cell * CHUNK, away = std::max(std::sqrt(dot(c, c)) - b.radius, 0.f);
    if (L == 11 && (eye.parallel ? eye.scale > TREE_TEXELS : away < tree_range)) { const Grove* g = world->grove(face, uint32_t(cx), uint32_t(cy), *costs, stage); if (g->radius > 0 && sees(view(g->center) + eye.turn(g->at), g->radius, w)) push({w, 3, g, -1, 0, 0}); }
    bool blades = !eye.parallel && b.grass > 8 && away < grass_range, deeper = L < FINEST && (on_screen(b.error, c, b.radius) > limit || (L < 11 && (eye.parallel ? eye.scale > TREE_TEXELS : away < tree_range)) || (blades && side > std::max(4.f, away * 0.3f)));
    const int k0 = (iy * CORNERS + ix) * CHUNK;
    if (deeper) {
      for (int q = 0; q < 4; q++) {
        int ox = (q & 1) * 4, oy = (q >> 1) * 4; F3 mid{}, p[9]; for (int i = 0; i < 9; i++) { int k = k0 + (oy + i / 3 * 2) * CORNERS + ox + i % 3 * 2; p[i] = {s->x[k], s->y[k], s->z[k]}; mid = mid + p[i] * (1 / 9.f); } float r = 0; for (F3 v : p) { v = v - mid; r = std::max(r, dot(v, v)); }
        r = std::sqrt(r) + b.error * 2 + (L <= 11 ? 25 : 1.5f); if (sees(base + eye.turn(mid), r, w)) push({w, 0, nullptr, L + 1, face << 28 | (cx * 2 + (q & 1)), cy * 2 + (q >> 1)});
      }
      return;
    }
    arena.need(128); int first = arena.used; float *X = &arena.x[first], *Y = &arena.y[first], *Z = &arena.z[first], *U = &arena.u[first], *V = &arena.v[first]; F3 up = eye.turn(s->up), &r0 = eye.right, &r1 = eye.down, &r2 = eye.ahead; const M16 nine = 0x1ff; bool raise = !eye.parallel && b.canopy && away + 2 * b.radius > tree_range - tree_fade;
    for (int j = 0; j <= CHUNK; j++) {
      int k = k0 + j * CORNERS; F16 x = F16::load(&s->x[k]), y = F16::load(&s->y[k]), z = F16::load(&s->z[k]), a = mad(x, r0.x, mad(y, r0.y, mad(z, r0.z, base.x))), e = mad(x, r1.x, mad(y, r1.y, mad(z, r1.z, base.y))), d = mad(x, r2.x, mad(y, r2.y, mad(z, r2.z, base.z)));
      if (raise) { F16 t = clamp((sqrt(a * a + e * e + d * d) - (tree_range - tree_fade)) * (1 / tree_fade), 0.f, 1.f) * F16::load(&s->tall[k]) * 0.85f; a = mad(t, up.x, a); e = mad(t, up.y, e); d = mad(t, up.z, d); }
      _mm512_mask_storeu_ps(X + j * 9, nine, a.v); _mm512_mask_storeu_ps(Y + j * 9, nine, e.v); _mm512_mask_storeu_ps(Z + j * 9, nine, d.v); _mm512_mask_storeu_ps(U + j * 9, nine, (to_float(STEPS) + float(ix * CHUNK)).v); _mm512_mask_storeu_ps(V + j * 9, nine, _mm512_set1_ps(float(iy * CHUNK + j)));
    }
    bool under = false; for (auto& m : world->built) { V3 q = s->center + V3{b.at.x, b.at.y, b.at.z} - m.at; under |= length(q) < m.model->radius * m.scale * 1.1 + b.radius; }
    if (under) for (int i = 0; i < 81; i++) { float t = 0.04f + b.error; X[i] -= up.x * t; Y[i] -= up.y * t; Z[i] -= up.z * t; }  // the ground gives way under built things that lie on it
    float drop = b.error * 3 + (eye.parallel ? 1 / eye.scale : away / eye.scale) * 2 + (raise ? 3 : 0); for (int i = 0; i < 36; i++) { int a = SHAPE.edge[i], t = 81 + i; X[t] = X[a] - up.x * drop; Y[t] = Y[a] - up.y * drop; Z[t] = Z[a] - up.z * drop; U[t] = U[a]; V[t] = V[a]; }
    tally.chunks++; tally.triangles += 192; bool any = square.draw(arena, first, 117, SHAPE.corners, 192, uint32_t(drawn.size()) << 8, false); if (any || blades) { arena.used += 128; if (any) drawn.push_back({GROUND, 255, first, s, nullptr, nullptr, nullptr, 0}); }
    if (blades) grass(s, first, L, cx, cy, ix * CHUNK, iy * CHUNK, 0, 0, 8.f, up);
  }
  // Blades of grass stand on the corners just drawn. Every blade has a fixed place and rank; far away only low ranks remain, wider, so the cover stays the same.
  // Ranks come in five grids, each half as dense along each side; the finest is 256 blades per side of a finest cluster.
  static constexpr int GRIDS = 5, BLADE_LEVEL = FINEST + 3;
  void grass(const Skin* s, int first, int L, int cx, int cy, int ix, int iy, float u0, float v0, float size, F3 up) {
    auto foot = [&](float u, float v) { int i = std::min(int(u), 7), j = std::min(int(v), 7), a = first + j * 9 + i; float p = u - i, q = v - j; auto m = [&](const float* k) { return (k[a] * (1 - p) + k[a + 1] * p) * (1 - q) + (k[a + 9] * (1 - p) + k[a + 10] * p) * q; }; return F3{m(arena.x.data()), m(arena.y.data()), m(arena.z.data())}; };
    float side = size * s->cell; F3 root = foot(u0 + size / 2, v0 + size / 2), mid = root + up * 0.24f + breeze * 0.12f; float w, h = side * 0.72f + 0.26f; if (!sees(mid, std::sqrt(h * h + 0.09f), w)) return; float away = std::max(std::sqrt(dot(root, root)) - side * 0.72f, 0.05f); if (away > grass_range) return;
    float share = std::min(0.7f, 1.9f * reach / away); int J = 0; while (J < GRIDS - 1 && share < std::pow(0.25f, float(J + 1))) J++;  // grids finer than J hold no blade here
    float cells = std::ldexp(size, BLADE_LEVEL - L - J); if (cells > 8.5f) { size *= 0.5f; float du[4] = {0, size, 0, size}, dv[4] = {0, 0, size, size}; int order[4] = {0, 1, 2, 3}; float z[4]; for (int i = 0; i < 4; i++) { F3 p = foot(u0 + du[i] + size / 2, v0 + dv[i] + size / 2); z[i] = dot(p, p); } std::sort(order, order + 4, [&](int a, int b) { return z[a] < z[b]; }); for (int i : order) grass(s, first, L, cx, cy, ix, iy, u0 + du[i], v0 + dv[i], size, up); return; }
    // The corners of this patch in units of the finest grid.
    for (int j = J; j < GRIDS; j++) {
      float span = std::ldexp(size, BLADE_LEVEL - L - j); int n = std::max(1, int(span + 0.5f)); int64_t gx = int64_t(std::floor(std::ldexp(double(cx) * CHUNK + u0, BLADE_LEVEL - L - j) + 1e-6)), gy = int64_t(std::floor(std::ldexp(double(cy) * CHUNK + v0, BLADE_LEVEL - L - j) + 1e-6));
      if (span < 0.9f) { uint64_t h = mix(uint64_t(gx) * 0x9e3779b97f4a7c15ull ^ uint64_t(gy) ^ uint64_t(j) << 58); int m = int(1 / span + 0.5f); double fx = std::ldexp(double(cx) * CHUNK + u0, BLADE_LEVEL - L - j) - double(gx), fy = std::ldexp(double(cy) * CHUNK + v0, BLADE_LEVEL - L - j) - double(gy); if (int(fx * m + 0.5) != int(h % m) || int(fy * m + 0.5) != int(h / 64 % m)) continue; }
      blades(s, first, u0, v0, size / n, n, gx, gy, j, ix, iy, up);
    }
  }
  void blades(const Skin* s, int first, float u0, float v0, float step, int n, int64_t gx, int64_t gy, int grid, int ix, int iy, F3 up) {
    int total = n * n; V3 top{s->up.x + 1e-9, s->up.y, s->up.z}, east = unit(cross(V3{0, 0, 1}, top)); F3 e = eye.turn(narrow(east)), no = eye.turn(narrow(cross(top, east)));
    for (int b = 0; b < total; b += 16) {
      I16 k = STEPS + I16(b); M16 on = _mm512_cmplt_epi32_mask(k.v, _mm512_set1_epi32(total)); I16 row = _mm512_cvttps_epi32((to_float(k) * (1.f / n) + 1e-4f).v), col = k - row * I16(n);
      I16 h = (col + I16(int(uint32_t(gx)))) * I16(0x8da6b343) ^ (row + I16(int(uint32_t(gy)))) * I16(0xd8163841) ^ I16(int((grid + 1) * 0x9e3779b9u)); h = (h ^ (h >> 15)) * I16(0x2c1b3c6d); h = (h ^ (h >> 12)) * I16(0x297a2d39); h = h ^ (h >> 15); I16 g = (h ^ I16(0x5bd1e995)) * I16(0x2c1b3c6d); g = g ^ (g >> 14);
      auto bits = [](I16 v, int s) { return to_float((v >> s) & I16(1023)) * (1 / 1023.f); };
      F16 u = F16(u0) + (to_float(col) + bits(h, 0)) * step, v = F16(v0) + (to_float(row) + bits(h, 10)) * step, rank = to_float((h >> 20) & I16(1023)) * (1 / 1024.f);
      I16 i = _mm512_min_epi32(to_int(max(u, 0.f)).v, _mm512_set1_epi32(7)), j = _mm512_min_epi32(to_int(max(v, 0.f)).v, _mm512_set1_epi32(7)), a = I16(first) + j * I16(9) + i; F16 p = u - to_float(i), q = v - to_float(j);
      auto lerp = [&](const float* f) { F16 f0 = gather(f, a), f1 = gather(f + 1, a), f2 = gather(f + 9, a), f3 = gather(f + 10, a); return mix(mix(f0, f1, p), mix(f2, f3, p), q); }; F16 x = lerp(arena.x.data()), y = lerp(arena.y.data()), z = lerp(arena.z.data());
      I16 tex = (I16(iy + BORDER) + j) * I16(SIDE) + I16(ix + BORDER) + i, more = gather(reinterpret_cast<const int*>(s->more.data()), tex); F16 cover = to_float(more & I16(0xf8)) * (1 / 248.f), dry = to_float(more & I16(7)) * (1 / 7.f);
      F16 d = sqrt(x * x + y * y + z * z), share = min(F16(1.9f * reach) / max(d, 0.1f), 0.7f), full = std::pow(0.25f, float(grid));
      // Grids coarser than this one hold a third as many blades together; this grid gives what is missing.
      F16 have = full * (1 / 3.f), want = max(share * (4 / 3.f) - have * (grid == GRIDS - 1 ? 0.f : 1.f), 0.f) / full; F16 grown = clamp((want - rank) * 6.f, 0.f, 1.f); on &= grown > 0.02f; F16 chance = bits(g, 0); on &= chance < cover * 1.05f; on &= d < grass_range; if (!on) continue;
      F16 fade = clamp((F16(grass_range) - d) * (1 / grass_fade), 0.f, 1.f), tall = (mad(bits(g, 10), 0.24f, 0.24f) + dry * 0.10f) * mix(0.45f, 1.f, cover) * fade * mix(0.35f, 1.f, grown), wide = min(F16(0.0042f) / share, 0.16f) * mix(0.4f, 1.f, grown);
      F16 turn = bits(g, 20) * 6.2831853f; alignas(64) float T[16], S[16], C[16]; turn.store(T); for (int l = 0; l < 16; l++) S[l] = std::sin(T[l]), C[l] = std::cos(T[l]); F16 sn = F16::load(S), cs = F16::load(C);
      F16 E = (to_float(I16(int(uint32_t(gx)) & 0xffffff) + col) + 0.5f) * float(s->cell * step), Nn = (to_float(I16(int(uint32_t(gy)) & 0xffffff) + row) + 0.5f) * float(s->cell * step); float t = float(std::fmod(time, 4096.0));
      auto wave = [](F16 x) { F16 f = x * 0.15915494f; f = f - floor(f) - 0.5f; F16 q = f * (F16(8.f) - abs(f) * 16.f); return -q; };  // a parabola close to a sine
      F16 gust = wave(E * 0.105f - Nn * 0.04f - t * 0.55f * 3 + wave(Nn * 0.065f) * 1.3f) * wave(Nn * 0.085f + E * 0.03f - t * 0.69f), flutter = wave(F16(t * 7.1f) + bits(g, 4) * 40.f) * 0.10f, push = mad(gust, 0.30f, 0.34f) + flutter * (gust + 1.2f);
      F16 lean = mad(bits(h, 5), 0.45f, 0.12f), le = cs * lean + push * 0.93f, ln_ = sn * lean + push * 0.36f, l2 = le * le + ln_ * ln_, rise = F16(1.f) / sqrt(l2 + 1.f);  // horizontal way of the tip for each metre up
      F16 tipx = (F16(up.x) + le * e.x + ln_ * no.x) * rise * tall, tipy = (F16(up.y) + le * e.y + ln_ * no.y) * rise * tall, tipz = (F16(up.z) + le * e.z + ln_ * no.z) * rise * tall;
      F16 sx = F16(e.x) * -sn + F16(no.x) * cs, sy = F16(e.y) * -sn + F16(no.y) * cs, sz = F16(e.z) * -sn + F16(no.z) * cs;  // across the blade
      { F16 cxx = tipy * z - tipz * y, cyy = tipz * x - tipx * z, czz = tipx * y - tipy * x, len = F16(1.f) / max(sqrt(cxx * cxx + cyy * cyy + czz * czz), 1e-9f), f = clamp((d - 2.f) * (0.10f / reach), 0.f, 0.75f); cxx = cxx * len; cyy = cyy * len; czz = czz * len; F16 same = pick((cxx * sx + cyy * sy + czz * sz) < 0.f, F16(-1.f), F16(1.f)); sx = mix(sx, cxx * same, f); sy = mix(sy, cyy * same, f); sz = mix(sz, czz * same, f); }
      if (!eye.parallel) {  // blades that miss the square go before they become triangles
        F16 x1 = x + tipx * 1.0f, y1 = y + tipy, z1 = z + tipz, x2 = x + F16(up.x) * tall, y2 = y + F16(up.y) * tall, z2 = z + F16(up.z) * tall, pad = wide + 0.01f; auto off = [&](F16 a, F16 b, F16 c) { return M16((a < -pad) & (b < -pad) & (c < -pad)); };
        on &= ~(off((x - z * lx) * ln, (x1 - z1 * lx) * ln, (x2 - z2 * lx) * ln) | off((z * hx - x) * hn, (z1 * hx - x1) * hn, (z2 * hx - x2) * hn) | off((y - z * ly) * lm, (y1 - z1 * ly) * lm, (y2 - z2 * ly) * lm) | off((z * hy - y) * hm, (z1 * hy - y1) * hm, (z2 * hy - y2) * hm)); if (!on) continue;
      }
      F16 hw = wide * 0.5f; int parts = square_blade_parts(d, on); int per = parts * 2 + 1;  // rings of two corners, then the tip
      arena.need(16 * 8 + 32); const int f0 = arena.used; F16 mark = floor(bits(g, 15) * 255.f) + dry * 0.99f;  // corners lie ring by ring, 16 blades side by side
      auto ring = [&](int r, float t1, F16 half, bool two) {
        F16 k1 = tall * (2 * t1 * (1 - t1) * 0.62f), bx = mad(tipx, t1 * t1, F16(up.x) * k1), by = mad(tipy, t1 * t1, F16(up.y) * k1), bz = mad(tipz, t1 * t1, F16(up.z) * k1);
        for (int side = 0; side < (two ? 2 : 1); side++) { F16 o = two ? (side ? half : -half) : F16(0.f); int q = f0 + (r * 2 + side) * 16; (x + bx + sx * o).store(&arena.x[q]); (y + by + sy * o).store(&arena.y[q]); (z + bz + sz * o).store(&arena.z[q]); F16(t1).store(&arena.u[q]); mark.store(&arena.v[q]); }
      };
      if (parts == 1) ring(0, 0, hw, true), ring(1, 1, hw, false); else if (parts == 2) ring(0, 0, hw, true), ring(1, 0.55f, hw * 0.8f, true), ring(2, 1, hw, false); else ring(0, 0, hw * 0.9f, true), ring(1, 0.36f, hw, true), ring(2, 0.72f, hw * 0.68f, true), ring(3, 1, hw, false);
      uint32_t corners[96]; int count = 0, name = int(drawn.size());
      for (M16 m = on; m; m &= m - 1) { int l = __builtin_ctz(m); auto at = [&](int r, int side) { return uint32_t((r * 2 + side) * 16 + l); }; for (int r = 0; r + 1 < parts; r++) corners[count++] = at(r, 0) | at(r, 1) << 8 | at(r + 1, 1) << 16, corners[count++] = at(r, 0) | at(r + 1, 1) << 8 | at(r + 1, 0) << 16; corners[count++] = at(parts - 1, 0) | at(parts - 1, 1) << 8 | at(parts, 0) << 16; }
      tally.blades += __builtin_popcount(on); tally.triangles += count; int kept = int(tris.size()); int real = count; while (count % 16) corners[count++] = 0;
      if (square.draw(arena, f0, per * 16, corners, real, uint32_t(name) << 8, true)) { tris.insert(tris.end(), reinterpret_cast<int*>(corners), reinterpret_cast<int*>(corners) + count); arena.used += (per * 16 + 15) & ~15; drawn.push_back({BLADE, 255, f0, s, nullptr, nullptr, nullptr, kept}); }
    }
  }
  int square_blade_parts(F16 d, M16 on) const { float near = _mm512_mask_reduce_min_ps(on, d.v) * 1000 / eye.scale; return near < 4.5f ? 3 : near < 16 ? 2 : 1; }
};
}  // namespace cw::tri
