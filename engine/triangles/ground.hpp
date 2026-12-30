// Planet tiles made ready for drawing: corner positions for triangles, and a texture of filtered surface values. One Skin per tile of the contract.
// Clusters of 8 x 8 cells form a quadtree over all levels; each knows how far it may lie from the truth.
#pragma once
#include <condition_variable>
#include <memory>
#include <unordered_map>
#include "../test/standin.hpp"
#include "raster.hpp"
namespace cw::tri {
inline thread_local Costs* meter = nullptr;  // of this thread, so that waiting is never counted as work
// Things that are pure functions of their key, made by whoever needs them first. Others wait, so nothing is made twice.
template <class T> struct Cache {
  struct Entry { std::unique_ptr<T> value; std::atomic<bool> ready{false}; std::atomic<uint32_t> used{0}; };
  struct Shard { std::mutex m; std::condition_variable c; std::unordered_map<uint64_t, std::unique_ptr<Entry>> map; };
  Shard shards[64]; static uint32_t next() { static std::atomic<uint32_t> n{1}; return n++; } std::atomic<uint32_t> now{next()}; std::atomic<int> made{0};
  template <class Make> const T* get(uint64_t key, Make&& make) {  // a thread remembers what it asked for lately in this picture
    struct Memo { uint64_t key; uint32_t now; const T* value; }; static thread_local Memo memo[256] = {}; Memo& q = memo[(key ^ key >> 29 ^ key >> 47) & 255]; const uint32_t t = now.load(std::memory_order_relaxed);
    if (q.key == key && q.now == t) return q.value; const T* v = find(key, make); q = {key, t, v}; return v;
  }
  template <class Make> const T* find(uint64_t key, Make&& make) {
    Shard& s = shards[mix(key) & 63]; Entry* e; bool mine = false;
    { std::lock_guard l(s.m); auto& p = s.map[key]; if (!p) p = std::make_unique<Entry>(), mine = true; e = p.get(); }
    if (e->used.load(std::memory_order_relaxed) != now) e->used = now.load();
    if (mine) { e->value = make(); made++; { std::lock_guard l(s.m); e->ready = true; } s.c.notify_all(); }
    else if (!e->ready.load(std::memory_order_acquire)) { int stage = meter ? meter->now : -1; if (meter) meter->enter(-1); { std::unique_lock l(s.m); s.c.wait(l, [&] { return e->ready.load(); }); } if (meter) meter->enter(stage); }
    return e->value.get();
  }
  void clear() { now = next(); for (auto& s : shards) s.map.clear(); }
  size_t count() { size_t n = 0; for (auto& s : shards) n += s.map.size(); return n; }
  void trim(size_t most) {  // between pictures: forget what was not used for longest
    now = next(); made = 0; size_t n = count(); if (n <= most) return;
    std::vector<uint32_t> ages; for (auto& s : shards) for (auto& [k, e] : s.map) ages.push_back(e->used);
    size_t drop = n - most * 7 / 8; std::nth_element(ages.begin(), ages.begin() + drop, ages.end()); uint32_t limit = std::min(ages[drop], now - 1);
    for (auto& s : shards) std::erase_if(s.map, [&](auto& p) { return p.second->used < limit; });
  }
};
inline constexpr int FINEST = 18, CHUNK = 8, CHUNKS = CELLS / CHUNK, CORNERS = CELLS + 1;
inline uint64_t key_of(TileId t) { return uint64_t(t.planet) << 60 ^ uint64_t(t.face) << 57 ^ uint64_t(t.level) << 52 ^ uint64_t(t.x) << 26 ^ t.y; }
struct Bound { F3 at; float radius, error; uint8_t grass, canopy, water; };
struct Skin {
  TileId id; V3 center; F3 up; float cell;
  std::vector<float> x, y, z, tall;       // CORNERS x CORNERS, metres from `center`; tall: mean height of trees there
  std::vector<uint32_t> color, normal, more;  // SIDE x SIDE: sqrt rgb + roughness; normal 11 11 10; grass 8, trees 8, water depth 16 (signed square root)
  Bound bound[CHUNKS * CHUNKS];
  size_t bytes() const { return sizeof *this + (x.size() * 4 + color.size() * 3) * 4; }
};
inline F3 from_srgbish(float r, float g, float b) { return {r, g, b}; }
struct Look { F3 color; float rough; };
inline Look rock_look(int rock) {
  static const F3 c[24] = {{.30f,.29f,.27f},{.36f,.33f,.30f},{.12f,.12f,.125f},{.32f,.30f,.28f},{.22f,.22f,.21f},{.14f,.15f,.17f},{.45f,.32f,.20f},{.20f,.18f,.17f},{.50f,.48f,.42f},{.36f,.31f,.26f},{.55f,.52f,.48f},{.24f,.22f,.21f},
    {.11f,.11f,.10f},{.17f,.19f,.12f},{.38f,.34f,.29f},{.03f,.03f,.035f},{.55f,.55f,.54f},{.28f,.26f,.25f},{.70f,.78f,.85f},{.70f,.70f,.68f},{.70f,.62f,.12f},{.70f,.69f,.67f},{.78f,.77f,.73f},{.80f,.78f,.76f}};
  return {c[rock < 24 ? rock : 0], 0.85f};
}
inline constexpr F3 SOIL{.115f, .080f, .052f}, SAND{.44f, .37f, .26f}, GRASS{.085f, .135f, .030f}, WOOD{.040f, .068f, .018f}, SNOW{.86f, .88f, .90f};
// Smooth bumps in space for natural variety, -1 .. 1, 16 at a time. Coordinates already divided by the wavelength.
inline F16 bumps(__m512d xa, __m512d xb, __m512d ya, __m512d yb, __m512d za, __m512d zb, int seed) {
  auto split = [](__m512d a, __m512d b, I16& c, F16& f) { __m512d fa = _mm512_floor_pd(a), fb = _mm512_floor_pd(b); c = _mm512_inserti64x4(_mm512_castsi256_si512(_mm512_cvtpd_epi32(fa)), _mm512_cvtpd_epi32(fb), 1); f = _mm512_insertf32x8(_mm512_castps256_ps512(_mm512_cvtpd_ps(_mm512_sub_pd(a, fa))), _mm512_cvtpd_ps(_mm512_sub_pd(b, fb)), 1); };
  I16 cx, cy, cz; F16 fx, fy, fz; split(xa, xb, cx, fx); split(ya, yb, cy, fy); split(za, zb, cz, fz); auto s = [](F16 t) { return t * t * (F16(3.f) - t * 2.f); }; fx = s(fx); fy = s(fy); fz = s(fz);
  auto at = [&](int a, int b, int c) { I16 h = (cx + I16(a)) * I16(0x8da6b343) ^ (cy + I16(b)) * I16(0xd8163841) ^ (cz + I16(c)) * I16(0xcb1ab31f) ^ I16(seed * 0x9e3779b9); h = (h ^ (h >> 15)) * I16(0x2c1b3c6d); h = h ^ (h >> 13); return mad(to_float(h & I16(0xffff)), 2 / 65535.f, -1.f); };
  return mix(mix(mix(at(0, 0, 0), at(1, 0, 0), fx), mix(at(0, 1, 0), at(1, 1, 0), fx), fy), mix(mix(at(0, 0, 1), at(1, 0, 1), fx), mix(at(0, 1, 1), at(1, 1, 1), fx), fy), fz);
}
inline V3 face_direction(int face, double a, double b) { return direction(face, a, b); }
inline std::unique_ptr<Skin> make_skin(Standin& world, TileId id) {
  auto tile = world.tile(id); const Tile& t = *tile; auto s = std::make_unique<Skin>(); s->id = id; const double R = RADIUS[id.planet], n = 256.0 * double(1u << id.level), q = 0.78539816339744830962; s->cell = float(id.cell_size());
  const float *ground = t.raw<float>(L::ground), *water = t.raw<float>(L::water); std::vector<float> top(AREA); for (int i = 0; i < AREA; i++) top[i] = ground[i] + (water ? std::max(water[i], 0.f) : 0.f);
  auto layer = [&](L l) { return t.raw<uint8_t>(l); }; const uint8_t *rock = layer(L::rock), *plant = layer(L::plant), *cover = layer(L::cover), *wet = layer(L::wetness); const float* loose = t.raw<float>(L::loose); const uint16_t* snow = t.raw<uint16_t>(L::snow);
  static const std::vector<uint8_t> zeros(AREA * 4, 0); auto none = [&](auto*& p) { if (!p) p = reinterpret_cast<std::remove_reference_t<decltype(p)>>(zeros.data()); }; none(rock); none(plant); none(cover); none(wet); none(loose); none(snow);
  double ta[CORNERS], tb[CORNERS], ca[SIDE], cb[SIDE]; for (int i = 0; i < CORNERS; i++) ta[i] = std::tan(q * (2.0 * (double(id.x) * 256 + i) / n - 1)), tb[i] = std::tan(q * (2.0 * (double(id.y) * 256 + i) / n - 1));
  for (int i = 0; i < SIDE; i++) ca[i] = std::tan(q * ((2.0 * (double(id.x) * 256 + i - BORDER) + 1) / n - 1)), cb[i] = std::tan(q * ((2.0 * (double(id.y) * 256 + i - BORDER) + 1) / n - 1));
  const V3 fn = FACE_N[id.face], fu = FACE_U[id.face], fv = FACE_V[id.face]; V3 mid = unit(fn + fu * ta[128] + fv * tb[128]); s->center = mid * (R + t.base); s->up = narrow(mid);
  for (auto* v : {&s->x, &s->y, &s->z, &s->tall}) v->resize(CORNERS * CORNERS + 16);
  auto wood = [&](int c) { return plant[c] == 2 || plant[c] == 3 || plant[c] == 4 || plant[c] == 8 || plant[c] == 13; }; std::vector<float> h(CORNERS * CORNERS);
  for (int j = 0; j < CORNERS; j++) for (int i = 0; i < CORNERS; i++) {
    int c = (j + BORDER) * SIDE + i + BORDER, k = j * CORNERS + i; double H = t.base + 0.25 * (double(top[c]) + top[c - 1] + top[c - SIDE] + top[c - SIDE - 1]); h[k] = float(H - t.base);
    s->tall[k] = 0.25f * 9 / 255 * (wood(c) * cover[c] + wood(c - 1) * cover[c - 1] + wood(c - SIDE) * cover[c - SIDE] + wood(c - SIDE - 1) * cover[c - SIDE - 1]);
    double x = fn.x + fu.x * ta[i] + fv.x * tb[j], y = fn.y + fu.y * ta[i] + fv.y * tb[j], z = fn.z + fu.z * ta[i] + fv.z * tb[j], l = (R + H) / std::sqrt(x * x + y * y + z * z);
    s->x[k] = float(x * l - s->center.x); s->y[k] = float(y * l - s->center.y); s->z[k] = float(z * l - s->center.z);
  }
  const float bow = float(double(s->cell) * s->cell / (8 * R));
  for (int cy = 0; cy < CHUNKS; cy++) for (int cx = 0; cx < CHUNKS; cx++) {
    Bound& b = s->bound[cy * CHUNKS + cx]; int k0 = (cy * CORNERS + cx) * CHUNK; F3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f}; float bend = 0; int g = 0, w = 0, d = 0;
    for (int j = 0; j <= CHUNK; j++) for (int i = 0; i <= CHUNK; i++) {
      int k = k0 + j * CORNERS + i; F3 p{s->x[k], s->y[k], s->z[k]}; lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
      if (i > 0 && i < CHUNK) bend = std::max(bend, std::fabs(h[k - 1] - 2 * h[k] + h[k + 1])); if (j > 0 && j < CHUNK) bend = std::max(bend, std::fabs(h[k - CORNERS] - 2 * h[k] + h[k + CORNERS]));
      int c = (cy * CHUNK + j + BORDER) * SIDE + cx * CHUNK + i + BORDER; if (wood(c)) w = std::max(w, int(cover[c])); else g = std::max(g, int(cover[c])); d |= water && water[c] > 0;
    }
    b.at = (lo + hi) * 0.5f; b.radius = 0; for (int j = 0; j <= CHUNK; j++) for (int i = 0; i <= CHUNK; i++) { int k = k0 + j * CORNERS + i; F3 p = F3{s->x[k], s->y[k], s->z[k]} - b.at; b.radius = std::max(b.radius, dot(p, p)); }
    b.radius = std::sqrt(b.radius); b.error = bend * 0.45f + bow; b.grass = uint8_t(g); b.canopy = uint8_t(w); b.water = uint8_t(d);
  }
  s->color.resize(AREA + 16); s->normal.resize(AREA + 16); s->more.resize(AREA + 16);
  static const float WAVES[4] = {2.3f, 13, 71, 900}; const V3 east0 = unit(cross(V3{0, 0, 1}, mid + V3{1e-9, 0, 0})), north0 = cross(mid, east0); (void)north0; (void)east0;
  for (int j = 0; j < SIDE; j++) {
    alignas(64) double X[SIDE + 16] = {}, Y[SIDE + 16] = {}, Z[SIDE + 16] = {}; alignas(64) float v[4][SIDE + 16] = {};
    for (int i = 0; i < SIDE; i++) { double x = fn.x + fu.x * ca[i] + fv.x * cb[j], y = fn.y + fu.y * ca[i] + fv.y * cb[j], z = fn.z + fu.z * ca[i] + fv.z * cb[j], l = 1 / std::sqrt(x * x + y * y + z * z); X[i] = x * l; Y[i] = y * l; Z[i] = z * l; }
    for (int o = 0; o < 4; o++) { float fade = std::clamp(WAVES[o] / s->cell * 0.5f - 1, 0.f, 1.f); if (fade <= 0) continue; __m512d k = _mm512_set1_pd(R / WAVES[o]);
      for (int i = 0; i < SIDE; i += 16) { auto L8 = [&](const double* p) { return _mm512_mul_pd(_mm512_loadu_pd(p), k); }; (bumps(L8(X + i), L8(X + i + 8), L8(Y + i), L8(Y + i + 8), L8(Z + i), L8(Z + i + 8), 91 + o) * fade).store(v[o] + i); } }
    for (int i = 0; i < SIDE; i++) {
      int c = j * SIDE + i, l = c - (i > 0), r = c + (i < SIDE - 1), d = c - (j > 0 ? SIDE : 0), u = c + (j < SIDE - 1 ? SIDE : 0);
      // Slope along the two grid directions, turned into a normal in the planet's axes.
      F3 up{float(X[i]), float(Y[i]), float(Z[i])}; double len = std::sqrt(1 / (1 + ca[i] * ca[i] + cb[j] * cb[j])); double su = q * (1 + ca[i] * ca[i]) * len, sv = q * (1 + cb[j] * cb[j]) * len;
      F3 gu = narrow(fu) , gv = narrow(fv); gu = (gu - up * dot(gu, up)) * float(su); gv = (gv - up * dot(gv, up)) * float(sv);  // metres per unit of a and b, divided by R
      float step = float(2.0 / n * R), hu = (top[r] - top[l]) / (step * (r - l)), hv = (top[u] - top[d]) / (step * ((u - d) / SIDE));
      // gradient = combination g with g . gu = hu and g . gv = hv
      float a = dot(gu, gu), b = dot(gu, gv), e = dot(gv, gv), det = 1 / (a * e - b * b); F3 grad = gu * ((hu * e - hv * b) * det) + gv * ((hv * a - hu * b) * det); F3 N = unit(up - grad);
      float green = cover[c] / 255.f, tone = 1 + 0.10f * v[0][i] + 0.10f * v[1][i] + 0.10f * v[2][i], dry = std::clamp(0.35f + 0.5f * v[2][i] + 0.35f * v[1][i] + 0.4f * v[3][i], 0.f, 1.f), W = wet[c] / 255.f;
      Look bare = rock_look(rock[c]); float soft = std::clamp(loose[c] * 0.8f, 0.f, 1.f); bool sandy = cover[c] == 0 && soft > 0; F3 low = sandy ? SAND : SOIL; F3 col = bare.color * (1 - soft) + low * soft; float rough = 0.9f;
      col = col * (1 - 0.55f * std::clamp((W - 0.3f) * 1.6f, 0.f, 1.f)); rough -= 0.45f * std::clamp((W - 0.5f) * 2, 0.f, 1.f);
      col = col * tone; float sn = std::clamp(snow[c] * 0.001f * 5, 0.f, 1.f); col = col * (1 - sn) + SNOW * sn; rough = rough * (1 - sn) + 0.75f * sn; green *= 1 - sn;
      bool trees = wood(c); auto pack = [](float x) { return uint32_t(std::clamp(std::sqrt(std::max(x, 0.f)) * 255 + 0.5f, 0.f, 255.f)); };
      s->color[c] = pack(col.x) | pack(col.y) << 8 | pack(col.z) << 16 | uint32_t(rough * 255) << 24;
      s->normal[c] = uint32_t((N.x * 0.5f + 0.5f) * 2047 + 0.5f) | uint32_t((N.y * 0.5f + 0.5f) * 2047 + 0.5f) << 11 | uint32_t((N.z * 0.5f + 0.5f) * 1023 + 0.5f) << 22;
      float depth = water && water[c] > 0 ? water[c] : -float(std::min(std::max(t.base + ground[c], 0.0), 8000.0)); if (water && water[c] <= 0 && depth > -0.0f) depth = -0.01f;
      int code = int(std::sqrt(std::fabs(depth)) * 300) * (depth < 0 ? -1 : 1); uint32_t grass = trees ? uint32_t(cover[c] * 0.45f) : uint32_t(green * 255);
      // the low 3 bits of grass carry how dry it is
      s->more[c] = (grass & 0xf8) | uint32_t(dry * 7 + 0.5f) | uint32_t(trees ? cover[c] : 0) << 8 | uint32_t(std::clamp(code, -32000, 32000) + 32768) << 16;
    }
  }
  return s;
}
// Corner numbers of a cluster: 9 x 9 points, then a skirt of 4 x 9 points hanging from the border, which closes gaps to coarser neighbours.
struct ChunkShape {
  uint32_t corners[208]; int count = 0; uint8_t edge[36];
  ChunkShape() {
    auto add = [&](int a, int b, int c) { corners[count++] = uint32_t(a | b << 8 | c << 16); };
    for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) { int a = j * 9 + i; if ((i ^ j) & 1) add(a, a + 1, a + 9), add(a + 1, a + 10, a + 9); else add(a, a + 1, a + 10), add(a, a + 10, a + 9); }
    for (int i = 0; i < 9; i++) edge[i] = uint8_t(i), edge[9 + i] = uint8_t(i * 9 + 8), edge[18 + i] = uint8_t(80 - i), edge[27 + i] = uint8_t((8 - i) * 9);
    for (int e = 0; e < 4; e++) for (int i = 0; i < 8; i++) { int a = edge[e * 9 + i], b = edge[e * 9 + i + 1], s = 81 + e * 9 + i; add(a, s, b); add(s, s + 1, b); }
    while (count % 16) corners[count++] = 0;
  }
};
inline const ChunkShape SHAPE;
}  // namespace cw::tri
