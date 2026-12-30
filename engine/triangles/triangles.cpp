// Method A: triangles. Every square of 64 x 64 pixels is drawn alone: walk the detail trees, keep the nearest surface per sample, shade each surface once.
#include <malloc.h>
#include <cstdlib>
#include <numeric>
#include "shade.hpp"
namespace cw {
using namespace tri;
struct Triangles : Method {
  World world; Sky air; Shadows shadows; Lamps lamps; struct Desk { Walk walk, pages; std::vector<Shader::Piece> pieces[4]; }; std::vector<std::unique_ptr<Desk>> desks; bool talk = getenv("TRI_TALK") != nullptr;
  void open(Standin& planet, const Scene& scene, const std::string& cache, Pool& pool) override {
    mallopt(M_MMAP_THRESHOLD, 1 << 30); mallopt(M_TRIM_THRESHOLD, 2147483647); mallopt(M_TOP_PAD, 64 << 20);  // tiles come and go all the time: keep their memory instead of asking the system for zeroed pages again
    world.planet = &planet; world.models.resize(scene.objects.size()); auto name = [&](uint64_t key) { char b[40]; snprintf(b, sizeof b, "/tri-%s-%016llx", key < 5000 ? "tree8" : "city6", (unsigned long long)key); return cache + b; };
    for (size_t i = 0; i < scene.objects.size(); i++) {
      const Object& o = scene.objects[i]; uint64_t key = 5; auto add = [&](const void* p, size_t n) { const unsigned char* b = static_cast<const unsigned char*>(p); for (; n >= 8; n -= 8, b += 8) { uint64_t v; memcpy(&v, b, 8); key = mix(key ^ v) + 1; } for (; n; n--) key = mix(key ^ *b++) + 1; };
      for (auto& m : o.meshes) add(m.at.data(), m.at.size() * 12), add(m.normal.data(), m.normal.size() * 12), add(m.index.data(), m.index.size() * 4), add(m.material.data(), m.material.size() * 2);
      for (auto& p : o.parts) add(&p, sizeof p); for (auto& l : o.lamps) add(&l, sizeof l); for (auto& m : o.materials) { float q[8] = {m.base.x, m.base.y, m.base.z, m.rough, m.metal, m.emit.x, m.emit.y, m.emit.z + m.two_sided}; add(q, sizeof q); }
      if (!world.models[i].load(name(key))) { world.models[i] = build_object(o, pool); world.models[i].save(name(key)); }
    }
    for (int k = 0; k < 6; k++) { world.trees.emplace_back(); if (!world.trees.back().load(name(1000 + k))) { world.trees.back() = grow(k / 3, k % 3, pool); world.trees.back().save(name(1000 + k)); } }
    for (size_t i = 0; i < scene.places.size(); i++) {
      auto& p = scene.places[i]; Instance n{}; n.at = p.at; n.scale = 1; n.model = &world.models[p.object]; n.sway = 0; n.place = int(i); double x = p.rot[0], y = p.rot[1], z = p.rot[2], w = p.rot[3];
      n.row[0] = {float(1 - 2 * (y * y + z * z)), float(2 * (x * y - z * w)), float(2 * (x * z + y * w))}; n.row[1] = {float(2 * (x * y + z * w)), float(1 - 2 * (x * x + z * z)), float(2 * (y * z - x * w))}; n.row[2] = {float(2 * (x * z - y * w)), float(2 * (y * z + x * w)), float(1 - 2 * (x * x + y * y))}; n.up = narrow(unit(p.at)); world.built.push_back(n); hours.push_back({p.on_from, p.on_until});
    }
    lamps.open(world); air.open(world.body, pool); for (int t = 0; t < pool.size(); t++) desks.push_back(std::make_unique<Desk>()); Costs c; world.open_roots(c);
  }
  std::vector<std::pair<float, float>> hours;
  size_t memory() const override { auto* m = const_cast<Triangles*>(this); size_t b = m->world.skins.count() * (sizeof(Skin) + (CORNERS * CORNERS * 4 + AREA * 3) * 4) + m->shadows.pages.count() * sizeof(Page) + desks.size() * 2 * sizeof(Walk); for (auto& o : world.models) b += o.bytes(); for (auto& o : world.trees) b += o.bytes(); return b; }
  void draw(const View& v, const std::vector<Rect>& tiles, Picture& out, Pool& pool) override {
    world.skins.trim(900); world.groves.trim(1200); shadows.pages.trim(1500); lamps.cells.trim(60000); air.begin(v, pool); shadows.begin(v.sun, v.camera.at);
    Eye eye; eye.at = v.camera.at; eye.right = narrow(v.camera.right); eye.down = narrow(v.camera.up * -1); eye.ahead = narrow(v.camera.back * -1); eye.scale = float(1 / v.camera.pixel()); float night = 0; for (auto [a, b] : hours) { bool on = a <= b ? v.hour >= a && v.hour < b : v.hour >= a || v.hour < b; night = std::max(night, on ? 1.f : 0.f); }
    // The eye settles between daylight and the lamps around it. Depends on the view alone.
    float around = 0; if (night > 0 && !lamps.tops.empty()) { auto near = lamps.list(v.camera.at, 8); for (int k = 0; k < near->count; k++) { float d2 = near->x[k] * near->x[k] + near->y[k] * near->y[k] + near->z[k] * near->z[k] + near->soft[k] + 25; around += near->g[k] / d2; } }
    const float exposure = 0.18f / (0.18f / v.exposure * (0.18f / v.exposure > 100 ? 0.55f : 2) + around * 0.035f);
    std::vector<int> squares; for (auto& t : tiles) for (int y = t.y0 / N; y * N < t.y1; y++) for (int x = t.x0 / N; x * N < t.x1; x++) squares.push_back(y << 16 | x); std::sort(squares.begin(), squares.end()); squares.erase(std::unique(squares.begin(), squares.end()), squares.end());
    { std::vector<int> spread; size_t n = squares.size(), step = std::max<size_t>(1, n * 0.381966); while (std::gcd(step, n) != 1) step++; for (size_t i = 0; i < n; i++) spread.push_back(squares[i * step % n]); squares = std::move(spread); }  // far apart, so that threads rarely want the same new tile at once
    std::atomic<uint64_t> pieces{0}; for (auto& d : desks) d->walk.tally = {}, d->pages.tally = {};
    static const int loops = getenv("TRI_LOOP") ? atoi(getenv("TRI_LOOP")) : 1;
    for (int loop = 0; loop < loops; loop++) pool.run(int(squares.size()), VISIBLE, [&](int k, int thread, Costs& costs) {
      meter = &costs; Desk& desk = *desks[thread]; Walk& w = desk.walk; int x0 = (squares[k] & 0xffff) * N, y0 = (squares[k] >> 16) * N; float cx = WIDTH / 2.f - x0, cy = HEIGHT / 2.f - y0; w.tris.clear(); w.start(world, eye, cx, cy, 0.8f, v.camera.time, costs, VISIBLE); w.run();
      for (auto& p : desk.pieces) p.clear(); alignas(64) float light[3][N * N + 16] = {}; alignas(64) int empty[N * N]; int holes = 0; alignas(64) float sx[16], sy[16]; w.square.fx.store(sx); w.square.fy.store(sy); int rows = std::min(N, HEIGHT - y0);
      for (int i = 0; i < rows * N; i++) {
        I16 id = I16::load(w.square.id[i]); M16 left = F16::load(w.square.depth[i]) > NOTHING; if (left != 0xffff) empty[holes++] = i;
        Shader::Piece some[16]; int count = 0;
        while (left) {
          uint32_t name = w.square.id[i][__builtin_ctz(left)]; M16 m = left & (id == I16(int(name))); left &= ~m; int n = __builtin_popcount(m); float px = 0.5f, py = 0.5f; if (m != 0xffff) { px = _mm512_mask_reduce_add_ps(m, w.square.fx.v) / n; py = _mm512_mask_reduce_add_ps(m, w.square.fy.v) / n; }
          some[count++] = {i, name, n / 16.f, (i & 63) + px, (i >> 6) + py};
        }
        // A pixel full of leaves or blades: the three largest stand for all of them, with the same total weight.
        if (count > 3) {
          int best[3] = {-1, -1, -1}, small = 0, kept = 0; float all = 0, taken = 0; auto more = [&](int a, int b) { return b < 0 || some[a].weight > some[b].weight; };
          for (int k = 0; k < count; k++) if (w.drawn[some[k].name >> 8].kind >= LEAF) { all += some[k].weight; small++; if (more(k, best[0])) best[2] = best[1], best[1] = best[0], best[0] = k; else if (more(k, best[1])) best[2] = best[1], best[1] = k; else if (more(k, best[2])) best[2] = k; }
          if (small > 3) { for (int b : best) taken += some[b].weight; for (int k = 0; k < count; k++) { bool leaf = w.drawn[some[k].name >> 8].kind >= LEAF; if (leaf && k != best[0] && k != best[1] && k != best[2]) continue; Shader::Piece p = some[k]; if (leaf) p.weight *= all / taken; some[kept++] = p; } count = kept; }
        }
        for (int k = 0; k < count; k++) desk.pieces[w.drawn[some[k].name >> 8].kind].push_back(some[k]);
      }
      Shader s{}; s.world = &world; s.view = &v; s.air = &air; s.shadows = &shadows; s.lamps = &lamps; s.pages = &desk.pages; s.eye = eye; s.costs = &costs; s.night = night; s.sunny = true;
      for (auto& p : desk.pieces) { pieces += p.size(); for (size_t i = 0; i < p.size(); i += 16) s.shade(w, &p[i], int(std::min<size_t>(16, p.size() - i)), float(x0), float(y0), cx, cy, light[0]); }
      costs.enter(AIR);
      for (int i = 0; i < holes; i += 16) {
        int n = std::min(16, holes - i); alignas(64) float X[16], Y[16], W[16]; for (int j = 0; j < 16; j++) { int p = empty[i + std::min(j, n - 1)]; X[j] = (p & 63) + 0.5f; Y[j] = (p >> 6) + 0.5f; W[j] = __builtin_popcount(M16(F16::load(w.square.depth[p]) <= NOTHING)) / 16.f; }
        F16 a = (F16::load(X) - cx) * (1 / eye.scale), b = (F16::load(Y) - cy) * (1 / eye.scale), l = F16(1.f) / sqrt(a * a + b * b + 1.f); a = a * l; b = b * l; auto dir = [&](float r, float d, float f) { return a * r + b * d + l * f; };
        Rgb16 c = air.beyond(dir(eye.right.x, eye.down.x, eye.ahead.x), dir(eye.right.y, eye.down.y, eye.ahead.y), dir(eye.right.z, eye.down.z, eye.ahead.z), F16::load(X) + float(x0), F16::load(Y) + float(y0)); alignas(64) float R[3][16]; F16 q = F16::load(W); (c.r * q).store(R[0]); (c.g * q).store(R[1]); (c.b * q).store(R[2]);
        for (int j = 0; j < n; j++) for (int e = 0; e < 3; e++) light[e][empty[i + j]] += R[e][j];
      }
      costs.enter(FINAL); finish(out, {x0, y0, x0 + N, std::min(y0 + N, HEIGHT)}, light[0], light[1], light[2], N, exposure);
    });
    if (talk) { Walk::Tally a{}, b{}; for (auto& d : desks) { auto add = [](Walk::Tally& t, const Walk::Tally& s) { t.chunks += s.chunks; t.clusters += s.clusters; t.triangles += s.triangles; t.blades += s.blades; t.items += s.items; t.trees += s.trees; }; add(a, d->walk.tally); add(b, d->pages.tally); }
      fprintf(stderr, "camera: %lu items %lu chunks %lu clusters %.2fM triangles %.2fM blades %lu trees; %.2fM pieces; pages %d: %lu items %lu trees %lu chunks %lu clusters %.2fM triangles; %d new tiles, %d new groves, %d lamp cells\n", a.items, a.chunks, a.clusters, a.triangles / 1e6, a.blades / 1e6, a.trees, pieces / 1e6, shadows.pages.made.load(), b.items, b.trees, b.chunks, b.clusters, b.triangles / 1e6, world.skins.made.load(), world.groves.made.load(), lamps.cells.made.load()); }
  }
};
Method* make_method() { return new Triangles; }
}  // namespace cw
