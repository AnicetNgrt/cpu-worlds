// Method B: one tree of bricks for ground, trees, grass and city. See walk.hpp for how it is seen and tree.hpp for what it is.
#include <unordered_map>
#include "../air/air.hpp"
#include "city.hpp"
namespace cw {
using namespace vox;
namespace {
inline F3 turned(const V3* axis, V3 p) { return {float(dot(axis[0], p)), float(dot(axis[1], p)), float(dot(axis[2], p))}; }
// Light falling on a surface whose bricks look many ways: mean normal m (its length says how much they agree) against direction l.
inline F16 lit(F16 e, F16 agree) { return (e + sqrt(mad(e, e, (F16(1.f) - agree) * 0.25f))) * 0.5f; }
struct Layer { F16 base[3], rough, n[3], open, weight, t, sunny, leaf, emit[3], metal, wet, depth; };
inline void turn16(const __m512* in, F16* out) {  // 16 looks to 16 numbers of each kind
  __m512 a[16], b[16];
  for (int i = 0; i < 16; i += 2) a[i] = _mm512_unpacklo_ps(in[i], in[i + 1]), a[i + 1] = _mm512_unpackhi_ps(in[i], in[i + 1]);
  auto pd = [](__m512 x) { return _mm512_castps_pd(x); }; auto ps = [](__m512d x) { return _mm512_castpd_ps(x); };
  for (int i = 0; i < 16; i += 4) b[i] = ps(_mm512_unpacklo_pd(pd(a[i]), pd(a[i + 2]))), b[i + 1] = ps(_mm512_unpackhi_pd(pd(a[i]), pd(a[i + 2]))), b[i + 2] = ps(_mm512_unpacklo_pd(pd(a[i + 1]), pd(a[i + 3]))), b[i + 3] = ps(_mm512_unpackhi_pd(pd(a[i + 1]), pd(a[i + 3])));
  for (int i = 0; i < 4; i++) {
    __m512 p = _mm512_shuffle_f32x4(b[i], b[i + 4], 0x88), q = _mm512_shuffle_f32x4(b[i + 8], b[i + 12], 0x88), r = _mm512_shuffle_f32x4(b[i], b[i + 4], 0xdd), s = _mm512_shuffle_f32x4(b[i + 8], b[i + 12], 0xdd);
    out[i] = _mm512_shuffle_f32x4(p, q, 0x88); out[i + 8] = _mm512_shuffle_f32x4(p, q, 0xdd); out[i + 4] = _mm512_shuffle_f32x4(r, s, 0x88); out[i + 12] = _mm512_shuffle_f32x4(r, s, 0xdd);
  }
}
// Four numbers of a small picture, between cells and between two sizes of it.
struct Texels { F16 v[4]; };
inline Texels bytes_of(I16 w) { Texels t; for (int k = 0; k < 4; k++) t.v[k] = to_float((w >> (k * 8)) & I16(255)) * (1 / 255.f); return t; }
inline Texels halves_of(I16 w) { Texels t; t.v[0] = F16(_mm512_cvtepi32_ps(_mm512_srai_epi32(_mm512_slli_epi32(w.v, 16), 16))) * (1 / 2048.f); t.v[1] = F16(_mm512_cvtepi32_ps(_mm512_srai_epi32(w.v, 16))) * (1 / 2048.f); t.v[2] = t.v[3] = 0.f; return t; }
struct Spot { I16 at[2]; I16 side[2]; F16 fx[2], fy[2], blend; };
inline Spot spot(const Ground& g, F16 u, F16 v, F16 size) {
  Spot s; F16 m = clamp(size, 0.f, MIPS - 1.001f), f = floor(m); s.blend = m - f; I16 lo = to_int(f); const I16 starts = _mm512_castsi256_si512(_mm256_setr_epi32(g.start[0], g.start[1], g.start[2], g.start[3], g.start[4], g.start[5], 0, 0)), sides = _mm512_castsi256_si512(_mm256_setr_epi32(g.side[0], g.side[1], g.side[2], g.side[3], g.side[4], g.side[5], 0, 0));
  for (int k = 0; k < 2; k++) {
    I16 l = lo + I16(k); F16 scale = _mm512_scalef_ps(_mm512_set1_ps(1), _mm512_sub_ps(_mm512_setzero_ps(), to_float(l).v)); I16 side = _mm512_permutexvar_epi32(l.v, sides.v); F16 last = to_float(side) - 1.001f, x = min(max(mad(u, scale, 0.5f), 0.f), last), y = min(max(mad(v, scale, 0.5f), 0.f), last), ix = floor(x), iy = floor(y);
    s.fx[k] = x - ix; s.fy[k] = y - iy; s.side[k] = side; s.at[k] = I16(_mm512_permutexvar_epi32(l.v, starts.v)) + to_int(iy) * side + to_int(ix);
  }
  return s;
}
template <class Read> Texels read(const std::vector<uint32_t>& p, const Spot& s, const Read& of) {
  Texels r[2]; const int* w = reinterpret_cast<const int*>(p.data());
  for (int k = 0; k < 2; k++) { Texels a = of(gather(w, s.at[k])), b = of(gather(w + 1, s.at[k])), c = of(gather(w, s.at[k] + s.side[k])), d = of(gather(w + 1, s.at[k] + s.side[k])); for (int i = 0; i < 4; i++) r[k].v[i] = mix(mix(a.v[i], b.v[i], s.fx[k]), mix(c.v[i], d.v[i], s.fx[k]), s.fy[k]); }
  for (int i = 0; i < 4; i++) r[0].v[i] = mix(r[0].v[i], r[1].v[i], s.blend); return r[0];
}
inline F16 read(const std::vector<float>& p, const Spot& s) { F16 r[2]; for (int k = 0; k < 2; k++) { const float* w = p.data(); r[k] = mix(mix(gather(w, s.at[k]), gather(w + 1, s.at[k]), s.fx[k]), mix(gather(w, s.at[k] + s.side[k]), gather(w + 1, s.at[k] + s.side[k]), s.fx[k]), s.fy[k]); } return mix(r[0], r[1], s.blend); }
}  // namespace

struct Voxels : Method {
  Standin* world = nullptr; Plants plants; Cover cover; Air air; std::vector<std::shared_ptr<City>> cities; std::vector<Placement> places;
  template <class T> struct Kept { std::shared_ptr<T> what; uint64_t used; };
  std::unordered_map<uint64_t, Kept<Ground>> grounds; std::unordered_map<uint64_t, Kept<Woods>> woods; uint64_t pictures = 0;
  std::vector<std::unique_ptr<Walk<false>>> eyes; std::vector<std::unique_ptr<Walk<true>>> suns;
  World roots; std::vector<std::vector<float>> leans; std::vector<std::shared_ptr<Ground>> shown; std::vector<std::shared_ptr<Woods>> standing;

  static uint64_t key(TileId i) { return uint64_t(i.face) << 61 | uint64_t(i.level) << 56 | uint64_t(i.x) << 28 | i.y; }
  size_t memory() const override { size_t n = plants.bytes(); for (auto& g : grounds) n += g.second.what->bytes(); for (auto& w : woods) n += w.second.what->tree.bytes(); for (auto& c : cities) n += c->bytes(); return n; }
  void open(Standin& w, const Scene& scene, const std::string&, Pool& pool) override {
    auto now = [] { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }; double t0 = now(); auto say = [&](const char* what) { if (getenv("VX")) fprintf(stderr, "%s %.2f s\n", what, now() - t0); };
    world = &w; pool.run(12, REFINE, [&](int i, int, Costs&) { plants.grow_one(i); }); cover = {plants.grass[0]->look, plants.broad[0]->look, plants.needle[0]->look}; say("plants");
    for (auto& o : scene.objects) cities.push_back(make_city(o, pool)); say("cities"); places = scene.places; air.open(PELAGOS, pool); say("air");
    for (int i = 0; i < pool.size(); i++) { eyes.push_back(std::make_unique<Walk<false>>()); suns.push_back(std::make_unique<Walk<true>>()); for (int k = 0; k < 4; k++) eyes[i]->meadow[k] = suns[i]->meadow[k] = plants.grass[k].get(); }
  }

  // The camera as numbers for this picture.
  struct Eye { V3 at; F3 x, y, z; float pixel; };  // x, y: per pixel right and down, z ahead
  static bool inside(const Eye& c, F3 m, float r) {  // a ball against the picture's edges
    float t = dot(c.z, m), x = std::fabs(dot(c.x, m)), y = std::fabs(dot(c.y, m)), w = WIDTH / 2 * c.pixel, h = HEIGHT / 2 * c.pixel; return t > -r && x - w * t < r * std::sqrt(1 + w * w) && y - h * t < r * std::sqrt(1 + h * h);
  }
  // Chooses the tiles of this picture: cells about as large as a pixel. Out of sight they may be 8 times coarser; they only throw shadows.
  void choose(const Eye& eye, Pool& pool) {
    const double R = RADIUS[PELAGOS], far = length(eye.at), high = std::max(far - R, 0.5), edge = std::sqrt(high * (2 * R + high)); V3 up = eye.at * (1 / far);
    std::vector<TileId> front, next; for (uint8_t f = 0; f < 6; f++) front.push_back({PELAGOS, f, 0, 0, 0}); shown.clear(); standing.clear(); std::vector<TileId> wood;
    while (!front.empty()) {
      std::vector<TileId> miss; for (auto& i : front) if (!grounds.count(key(i))) miss.push_back(i);
      std::vector<std::shared_ptr<Ground>> made(miss.size()); pool.run(int(miss.size()), REFINE, [&](int i, int, Costs&) { made[i] = make_ground(*world->tile(miss[i]), cover); });
      for (size_t i = 0; i < miss.size(); i++) grounds[key(miss[i])] = {made[i], 0}; next.clear();
      for (auto& i : front) {
        auto& k = grounds[key(i)]; k.used = pictures; const Ground& g = *k.what; V3 to = g.middle - eye.at; F3 c = turned(g.axis, eye.at - g.middle), m = g.tree.box.middle(), h = g.tree.box.half();
        F3 d{std::max(0.f, std::fabs(c.x - m.x) - h.x), std::max(0.f, std::fabs(c.y - m.y) - h.y), std::max(0.f, std::fabs(c.z - m.z) - h.z)}; float near = length3(d), ball = length3(h);
        if (near > edge + std::sqrt(2 * R * std::max(0.f, g.high)) + 1) continue;
        V3 mid = to + g.axis[0] * m.x + g.axis[1] * m.y + g.axis[2] * m.z; bool see = inside(eye, narrow(mid), ball); float cells = float(i.cell_size()) / (std::max(near, 1e-3f) * eye.pixel); (void)up;
        if (i.level < FINEST && (i.level < 2 || cells > (see ? 1.f : near < 3000 ? 6.f : 24.f))) { for (uint32_t q = 0; q < 4; q++) next.push_back({i.planet, i.face, uint8_t(i.level + 1), i.x * 2 + q % 2, i.y * 2 + q / 2}); continue; }
        if (!see && near > 30000) continue;
        shown.push_back(k.what); if (i.level < TREES_FROM || (!see && near > 400)) continue;
        if (i.level >= 16) { TileId t = i; while (t.level > 16) t = t.parent(); if (std::find(wood.begin(), wood.end(), t) == wood.end()) wood.push_back(t); }
        else { uint32_t n = 1u << (16 - i.level); for (uint32_t y = 0; y < n; y++) for (uint32_t x = 0; x < n; x++) wood.push_back({i.planet, i.face, 16, i.x * n + x, i.y * n + y}); }
      }
      front = next;
    }
    std::vector<TileId> miss; for (auto& i : wood) if (!woods.count(key(i))) miss.push_back(i);
    std::vector<std::shared_ptr<Woods>> made(miss.size()); pool.run(int(miss.size()), REFINE, [&](int i, int, Costs&) { made[i] = make_woods(*world, miss[i], plants); });
    for (size_t i = 0; i < miss.size(); i++) woods[key(miss[i])] = {made[i], 0};
    for (auto& i : wood) { auto& k = woods[key(i)]; k.used = pictures; if (!k.what->tree.instances.empty()) standing.push_back(k.what); }
    auto forget = [&](auto& map, size_t most) { if (map.size() <= most) return; std::vector<std::pair<uint64_t, uint64_t>> old; for (auto& k : map) if (k.second.used != pictures) old.push_back({k.second.used, k.first}); std::sort(old.begin(), old.end()); for (size_t i = 0; i < old.size() && map.size() > most; i++) map.erase(old[i].second); };
    forget(grounds, 500); forget(woods, 1500);
  }
  // Puts everything of this picture into one tree, relative to the camera.
  void gather_roots(const View& v, const Eye& eye, Pool& pool) {
    roots.tree = vox::Tree{}; roots.winds.clear(); roots.seeds.clear(); roots.glow.clear(); std::vector<Brick> bricks; struct Blow { V3 middle, axis[3]; float side; int n; }; std::vector<Blow> blows;
    auto add = [&](const vox::Tree& t, V3 middle, const V3* a, uint64_t seed, float glow, float side, int grid, bool always) {
      V3 o = middle - eye.at; Instance in{{float(a[0].x), float(a[1].x), float(a[2].x), float(o.x), float(a[0].y), float(a[1].y), float(a[2].y), float(o.y), float(a[0].z), float(a[1].z), float(a[2].z), float(o.z)}, &t, 1, {1, 1, 1}};
      Brick b = brick_of(in, roots.tree.instances.size()); if (always) b.size = 1e18f; bricks.push_back(b); roots.tree.instances.push_back(in); roots.seeds.push_back(seed); roots.glow.push_back(glow); bool near = grid && length(o) < 600 + side; roots.winds.push_back({nullptr, near ? grid : 0, side}); blows.push_back({middle, {a[0], a[1], a[2]}, side, near ? grid : 0});
    };
    for (auto& g : shown) add(g->tree, g->middle, g->axis, key(g->id), 1, float(g->id.cell_size() * 256), g->grassy ? 32 : 0, true);
    for (auto& w : standing) add(w->tree, w->middle, w->axis, 0, 1, float(RADIUS[PELAGOS] * M_PI / 2 / 65536), 24, false);
    for (auto& p : places) {
      double x = p.rot[0], y = p.rot[1], z = p.rot[2], w = p.rot[3]; V3 a[3] = {{1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)}, {2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w)}, {2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)}};
      bool on = p.on_from <= p.on_until ? v.hour >= p.on_from && v.hour < p.on_until : v.hour >= p.on_from || v.hour < p.on_until; add(cities[p.object]->tree, p.at, a, 0, on ? 1 : 0, 0, 0, false);
    }
    leans.assign(blows.size(), {});
    pool.run(int(blows.size()), VISIBLE, [&](int i, int, Costs&) {
      auto& b = blows[i]; if (!b.n) return; leans[i].resize(b.n * b.n * 2);
      for (int k = 0; k < b.n * b.n; k++) { V3 p = b.middle + b.axis[0] * (((k % b.n + 0.5) / b.n - 0.5) * b.side) + b.axis[1] * (((k / b.n + 0.5) / b.n - 0.5) * b.side); F3 w = Standin::wind(p, v.camera.time), l = turned(b.axis, V3{w.x, w.y, w.z}); float flutter = float(std::sin(v.camera.time * 5.3 + k * 1.7) * 0.012); leans[i][k * 2] = l.x * 0.07f + flutter; leans[i][k * 2 + 1] = l.y * 0.07f - flutter; }
    });
    for (size_t i = 0; i < blows.size(); i++) if (blows[i].n) roots.winds[i].lean = reinterpret_cast<const float(*)[2]>(leans[i].data());
    std::vector<Box> boxes; for (auto& b : bricks) boxes.push_back(b.box); grow(roots.tree, boxes, 1, [&](const std::vector<int>& order, int from, int) { return bricks[order[from]]; });
    roots.grass_until = float(TileId{PELAGOS, 0, FINEST, 0, 0}.cell_size()) / eye.pixel * 0.9f; roots.grass_from = roots.grass_until * 0.45f;
  }

  void draw(const View& v, const std::vector<Rect>& tiles, Picture& out, Pool& pool) override {
    pictures++; const Camera& c = v.camera; Eye eye{c.at, narrow(c.right), narrow(c.up * -1), narrow(c.back * -1), float(c.pixel())};
    air.begin(v, pool); choose(eye, pool); gather_roots(v, eye, pool);
    struct Job { int x, y; Rect part; }; std::vector<Job> jobs;  // the picture's own squares of 64 pixels
    for (auto& t : tiles) for (int y = t.y0 / 64 * 64; y < t.y1; y += 64) for (int x = t.x0 / 64 * 64; x < t.x1; x += 64) jobs.push_back({x, y, {std::max(x, t.x0), std::max(y, t.y0), std::min(x + 64, t.x1), std::min(y + 64, t.y1)}});
    F3 l = narrow(v.sun), lu = unit(cross(l, std::fabs(l.z) < 0.9f ? F3{0, 0, 1} : F3{1, 0, 0})), lv = cross(l, lu);
    pool.run(int(jobs.size()), VISIBLE, [&](int k, int th, Costs& costs) {
      const Job& j = jobs[k]; alignas(64) float r[64 * 64], g[64 * 64], b[64 * 64]; Painter p{*this, eye, *eyes[th], *suns[th], costs, l, lu, lv};
      for (int y = j.part.y0 / 4 * 4; y < j.part.y1; y += 4) for (int x = j.part.x0 / 4 * 4; x < j.part.x1; x += 4) {
        Rgb16 c = p.packet(x, y); alignas(64) float q[3][16]; c.r.store(q[0]); c.g.store(q[1]); c.b.store(q[2]);
        for (int i = 0; i < 4 && y + i < j.y + 64; i++) { int o = (y + i - j.y) * 64 + x - j.x; memcpy(r + o, q[0] + i * 4, 16); memcpy(g + o, q[1] + i * 4, 16); memcpy(b + o, q[2] + i * 4, 16); }
      }
      if (getenv("VX")) { static std::atomic<long> eb, ep, sb, sp, n; eb += eyes[th]->bricks; ep += eyes[th]->parts; sb += suns[th]->bricks; sp += suns[th]->parts; eyes[th]->bricks = eyes[th]->parts = suns[th]->bricks = suns[th]->parts = 0; if (++n % 510 == 0) fprintf(stderr, "bricks %ld parts %ld sun bricks %ld parts %ld grounds %zu woods %zu\n", eb.exchange(0) / 130560, ep.exchange(0) / 130560, sb.exchange(0) / 130560, sp.exchange(0) / 130560, shown.size(), standing.size()); }
      costs.enter(FINAL); int o = (j.part.y0 - j.y) * 64 + j.part.x0 - j.x; finish(out, j.part, r + o, g + o, b + o, 64, v.exposure);
    });
  }

  struct Painter {
    Voxels& m; const Eye& eye; Walk<false>& w; Walk<true>& s; Costs& costs; F3 l, lu, lv;
    Rgb16 packet(int x, int y) {
      costs.enter(VISIBLE); float cx = float(x + 2 - WIDTH / 2), cy = float(y + 2 - HEIGHT / 2), k = 1 / eye.pixel; w.world = &m.roots; w.pixel = eye.pixel; w.limit = 1; w.camera_begin();
      Frame& f = w.frames[w.frame_count++]; f.rows = _mm512_setr_ps(eye.x.x * k - cx * eye.z.x, eye.x.y * k - cx * eye.z.y, eye.x.z * k - cx * eye.z.z, 0, eye.y.x * k - cy * eye.z.x, eye.y.y * k - cy * eye.z.y, eye.y.z * k - cy * eye.z.z, 0, eye.z.x, eye.z.y, eye.z.z, 0, 0, 0, 0, 0);
      f.turn[0] = _mm_setr_ps(1, 0, 0, 0); f.turn[1] = _mm_setr_ps(0, 1, 0, 0); f.turn[2] = _mm_setr_ps(0, 0, 1, 0); f.tint = _mm512_set1_ps(1); f.tree = &m.roots.tree; f.wind = nullptr; f.scale = 1; f.seed = 0;
      w.node(0, 0); w.run();
      // What the samples hit, joined per pixel.
      struct Land { int frame; F16 weight, t; }; Land land[24]; int lands = 0; F16 open = w.left; M16 any = 0;
      for (int q = 0; q < 4; q++) any |= w.near[q] > 0.f;
      any &= w.left > 0.002f; F16 nearest = max(max(w.near[0], w.near[1]), max(w.near[2], w.near[3])); w.first = min(w.first, pick(any, F16(1.f) / max(nearest, 1e-30f), 1e30f));
      if (any) for (int h = 0; h < w.hit_count; h++) {
        F16 n = 0.f, z = 0.f; for (int q = 0; q < 4; q++) { M16 is = (w.who[q] == I16(h)) & any; n = _mm512_mask_add_ps(n.v, is, n.v, _mm512_set1_ps(1)); z = _mm512_mask_add_ps(z.v, is, z.v, w.near[q].v); }
        M16 on = n > 0.f; if (!on) continue; F16 weight = n * 0.25f * w.left, t = pick(on, n / max(z, 1e-30f), 0.f); open = open - weight; const Hit& hit = w.hits[h];
        if (hit.ground) { if (lands < 24) land[lands++] = {hit.frame, weight, t}; continue; }
        alignas(64) float look[16]; memcpy(look, hit.look, 64); look[NORMAL] = hit.normal.x; look[NORMAL + 1] = hit.normal.y; look[NORMAL + 2] = hit.normal.z; look[OPEN] = hit.open; w.add(on, weight, t, w.shown(w.frames[hit.frame], look));
      }
      open = max(open, 0.f); F16 qx = PX + cx, qy = PY + cy, dx = mad(qx, eye.x.x * eye.pixel, mad(qy, eye.y.x * eye.pixel, eye.z.x)), dy = mad(qx, eye.x.y * eye.pixel, mad(qy, eye.y.y * eye.pixel, eye.z.y)), dz = mad(qx, eye.x.z * eye.pixel, mad(qy, eye.y.z * eye.pixel, eye.z.z));
      costs.enter(MATERIALS); Layer a[2]; for (int q = 0; q < 2; q++) { F16 o[16]; turn16(w.sum[q], o); memcpy(static_cast<void*>(&a[q]), o, sizeof o); a[q].wet = a[q].depth = 0.f; }
      for (int q = 0; q < lands; q++) soil(land[q].frame, land[q].weight, land[q].t, dx, dy, dz, a);
      Rgb16 c{0.f, 0.f, 0.f}; costs.enter(AIR); F16 long_ = sqrt(mad(dx, dx, mad(dy, dy, dz * dz))), inv = F16(1.f) / long_;
      if (M16(open > 0.004f)) { Rgb16 q = m.air.beyond(dx * inv, dy * inv, dz * inv, qx + WIDTH / 2.f, qy + HEIGHT / 2.f); c = {q.r * open, q.g * open, q.b * open}; }
      for (auto& q : a) if (M16 on = q.weight > 0.002f) shade(q, on, dx, dy, dz, inv, qx + WIDTH / 2.f, qy + HEIGHT / 2.f, c);
      return c;
    }
    void soil(int frame, F16 weight, F16 t, F16 dx, F16 dy, F16 dz, Layer* a) {
      const Frame& f = w.frames[frame]; const Ground& g = *f.tree->ground; const Instance& in = instance_of(f); const float* m4 = in.m; F16 px = dx * t - m4[3], py = dy * t - m4[7], pz = dz * t - m4[11];
      auto back = [&](int k) { return mad(px, m4[k], mad(py, m4[4 + k], pz * m4[8 + k])); }; F16 u, v; g.cells(back(0), back(1), back(2), u, v); const float cell = float(g.id.cell_size()); F16 size = log2(max(t * (eye.pixel / cell * 1.4f), 0.01f)); Spot s = spot(g, u, v, size);
      Texels col = read(g.color, s, bytes_of), slope = read(g.slope, s, halves_of), more = read(g.extra, s, bytes_of);
      F3 e0{m4[0], m4[4], m4[8]}, e1{m4[1], m4[5], m4[9]}, up{m4[2], m4[6], m4[10]}; const float bend = 1 / float(RADIUS[PELAGOS]); F16 lx = back(0) * bend, ly = back(1) * bend, sx = lx - slope.v[0], sy = ly - slope.v[1], n = F16(1.f) / sqrt(mad(sx, sx, mad(sy, sy, 1.f))), wet = 0.f, depth = 0.f;
      if (g.wet) { depth = read(g.depth, s); F16 edge = max(t * eye.pixel * 0.05f, 0.004f); wet = clamp(depth / edge + 0.5f, 0.f, 1.f); depth = max(depth, 0.f); }
      F16 leaf = more.v[2], agree = n * mix(1.f, 0.6f, leaf), under = 1.f; if (g.grassy) { F16 stand = clamp((F16(m.roots.grass_until) - t) * (1 / (m.roots.grass_until - m.roots.grass_from)), 0.f, 1.f); under = F16(1.f) - stand * col.v[3] * 0.75f; }
      M16 behind = t > w.first * 1.08f + 0.2f;
      for (int k = 0; k < 2; k++) {
        F16 q = pick(k ? behind : M16(~behind), weight, 0.f); Layer& o = a[k]; if (!M16(q > 0.f)) continue; for (int i = 0; i < 3; i++) o.base[i] = mad(col.v[i] * col.v[i], q, o.base[i]); o.rough = mad(more.v[1], q, o.rough);
        F16 e = agree * q; o.n[0] = mad(mad(sx, e0.x, mad(sy, e1.x, up.x)), e, o.n[0]); o.n[1] = mad(mad(sx, e0.y, mad(sy, e1.y, up.y)), e, o.n[1]); o.n[2] = mad(mad(sx, e0.z, mad(sy, e1.z, up.z)), e, o.n[2]);
        o.open = mad(more.v[0] * under, q, o.open); o.weight = o.weight + q; o.t = mad(t, q, o.t); o.sunny = mad(under, q, o.sunny); o.leaf = mad(leaf, q, o.leaf); o.wet = mad(wet, q, o.wet); o.depth = mad(depth, q, o.depth);
      }
    }
    const Instance& instance_of(const Frame& f) const { return m.roots.tree.instances[f.root]; }
    // Share of the sun that reaches 16 points. Points far apart go in separate bundles, so a bundle never sweeps more than it needs.
    F16 sunshine(F16 x, F16 y, F16 z, F16 foot, M16 on) {
      F16 X = mad(x, lu.x, mad(y, lu.y, z * lu.z)), Y = mad(x, lv.x, mad(y, lv.y, z * lv.z)), Z = mad(x, l.x, mad(y, l.y, z * l.z)), result = 0.f; alignas(64) float fx[16], fy[16], ff[16]; X.store(fx); Y.store(fy); foot.store(ff);
      while (on) {
        int q = __builtin_ctz(on); F16 reach = ff[q] * 10; M16 group = on & (abs(X - fx[q]) < reach) & (abs(Y - fy[q]) < reach) & (foot < ff[q] * 1.6f); on &= ~group;
        auto lo = [&](F16 v) { return _mm512_mask_reduce_min_ps(group, v.v); }; auto hi = [&](F16 v) { return _mm512_mask_reduce_max_ps(group, v.v); };
        float x0 = lo(X), x1 = hi(X), y0 = lo(Y), y1 = hi(Y), mx = (x0 + x1) / 2, my = (y0 + y1) / 2, fp = lo(foot); s.world = &m.roots; s.sun_begin(); s.want = group; s.pixel = fp; s.limit = 1.5f; s.px = X - mx; s.py = Y - my; s.start = Z + foot * 1.5f; s.begin = lo(s.start); s.hx = (x1 - x0) / 2 + fp * 0.5f; s.hy = (y1 - y0) / 2 + fp * 0.5f;
        Frame& f = s.frames[s.frame_count++]; f.rows = _mm512_setr_ps(lu.x, lu.y, lu.z, -mx, lv.x, lv.y, lv.z, -my, l.x, l.y, l.z, 0, 0, 0, 0, 0); f.turn[0] = f.turn[1] = f.turn[2] = _mm_setzero_ps(); f.tint = _mm512_set1_ps(1); f.tree = &m.roots.tree; f.wind = nullptr; f.scale = 1; f.seed = 0;
        s.node(0, 0); s.run(); F16 open = 0.f; for (auto b : s.blocked) open = _mm512_mask_add_ps(open.v, M16(~b), open.v, _mm512_set1_ps(0.25f)); result = pick(group, open * s.left, result);
      }
      return result;
    }
    void shade(Layer& a, M16 on, F16 dx, F16 dy, F16 dz, F16 inv, F16 qx, F16 qy, Rgb16& out) {
      costs.enter(LIGHT); F16 k = F16(1.f) / max(a.weight, 1e-6f); for (F16* p : {&a.base[0], &a.base[1], &a.base[2], &a.rough, &a.n[0], &a.n[1], &a.n[2], &a.open, &a.t, &a.sunny, &a.leaf, &a.emit[0], &a.emit[1], &a.emit[2], &a.metal, &a.wet, &a.depth}) *p = *p * k;
      F16 x = dx * a.t, y = dy * a.t, z = dz * a.t, agree = sqrt(mad(a.n[0], a.n[0], mad(a.n[1], a.n[1], a.n[2] * a.n[2]))), ni = F16(1.f) / max(agree, 1e-4f), nx = a.n[0] * ni, ny = a.n[1] * ni, nz = a.n[2] * ni; agree = min(agree, 1.f);
      F16 e = mad(a.n[0], l.x, mad(a.n[1], l.y, a.n[2] * l.z)), front = lit(e, agree), back = lit(-e, agree) * a.leaf; Rgb16 sun = m.air.sun(x, y, z), sky = m.air.sky(x, y, z, nx, ny, nz); F16 foot = a.t * eye.pixel;
      M16 need = on & ((front + back) > 0.01f) & (sun.g > 0.5f); F16 shine = 0.f; if (need) shine = pick(need, sunshine(mad(nx, foot * 1.5f, x), mad(ny, foot * 1.5f, y), mad(nz, foot * 1.5f, z), foot, need), 0.f) * a.sunny;
      costs.enter(MATERIALS); const float pi = 0.31830989f; F16 vx = -dx * inv, vy = -dy * inv, vz = -dz * inv, dull = (F16(1.f) - a.metal) * pi; Rgb16 c;
      F16* s3[3] = {&sun.r, &sun.g, &sun.b}; F16* k3[3] = {&sky.r, &sky.g, &sky.b}; F16* c3[3] = {&c.r, &c.g, &c.b}; F3 up = narrow(unit(eye.at)); F16 down = mad(mad(nx, up.x, mad(ny, up.y, nz * up.z)), -0.5f, 0.5f), direct = mad(back, 0.7f, front) * shine;
      for (int i = 0; i < 3; i++) { F16 round = mad(a.open, 0.35f, 0.15f) * down * (*s3[i] * 0.10f + *k3[i] * 0.25f); *c3[i] = a.base[i] * dull * (*s3[i] * direct + *k3[i] * a.open + round); }
      M16 gloss = on & ((a.rough < 0.62f) | (a.metal > 0.05f)) & (a.leaf < 0.5f);
      if (gloss) {
        F16 nv = max(mad(nx, vx, mad(ny, vy, nz * vz)), 0.02f), rough = max(max(a.rough, 0.05f), (F16(1.f) - agree) * 0.8f), a2 = rough * rough * rough * rough, hx = vx + l.x, hy = vy + l.y, hz = vz + l.z, hi = F16(1.f) / sqrt(max(mad(hx, hx, mad(hy, hy, hz * hz)), 1e-6f)), nh = max(mad(nx, hx, mad(ny, hy, nz * hz)) * hi, 0.f), nl = max(e * ni, 0.f), d = mad(nh * nh, a2 - 1.f, 1.f), D = a2 * pi / max(d * d, 1e-9f), f5 = F16(1.f) - nv; f5 = f5 * f5 * (f5 * f5) * f5;
        F16 rx = nx * nv * 2.f - vx, ry = ny * nv * 2.f - vy, rz = nz * nv * 2.f - vz; costs.enter(AIR); Rgb16 mir = m.air.mirror(x, y, z, rx, ry, rz, rough); costs.enter(MATERIALS); F16 vis = F16(0.25f) / max(nl * nv + 0.1f, 0.1f); F16* m3[3] = {&mir.r, &mir.g, &mir.b};
        for (int i = 0; i < 3; i++) { F16 f0 = mix(0.04f, a.base[i], a.metal), F = f0 + (F16(1.f) - f0) * f5 * (F16(1.f) - rough); *c3[i] = *c3[i] + pick(gloss, F * (*m3[i] * a.open + *s3[i] * (D * vis * nl * shine)), 0.f); }
      }
      for (int i = 0; i < 3; i++) *c3[i] = *c3[i] + a.emit[i];
      costs.enter(AIR);
      if (M16 sea = on & (a.wet > 0.01f)) { Rgb16 q = m.air.water(x, y, z, a.depth, 5.f, 2.f, foot, c, shine, {0.f, 0.f, 0.f}); F16 h = pick(sea, a.wet, 0.f); c = {mix(c.r, q.r, h), mix(c.g, q.g, h), mix(c.b, q.b, h)}; }
      m.air.between(x, y, z, qx, qy, c); F16 q = pick(on, a.weight, 0.f); out.r = mad(c.r, q, out.r); out.g = mad(c.g, q, out.g); out.b = mad(c.b, q, out.b);
    }
  };
};
Method* make_method() { return new Voxels; }
}  // namespace cw
