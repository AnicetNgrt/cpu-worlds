// Turns what is visible in one square into light: each surface in a pixel once, 16 at a time. Sun shadows come from pages in sun space.
#pragma once
#include "../air/air.hpp"
#include "lamps.hpp"
namespace cw::tri {
using Sky = Air;
// The nearest surface to the sun over 256 x 256 points. A pure function of the world, the sun and the page's place.
struct Page { alignas(64) float near[N * N][16]; };
struct Shadows {
  static constexpr int STEP = 252; static constexpr float FINE = 1 / 64.f;
  Cache<Page> pages; F3 right, down, ahead; V3 r, d, a; V3 eye; uint64_t sun_key = 0;
  void begin(V3 sun, V3 at) { a = sun * -1; r = unit(cross(V3{0.31, 0.17, 0.94}, a)); d = cross(a, r); right = narrow(r); down = narrow(d); ahead = narrow(a); eye = at; uint64_t k[3]; memcpy(k, &sun, 24); uint64_t next = mix(mix(k[0]) ^ mix(k[1] + 1) ^ k[2]); if (next != sun_key) pages.clear(), sun_key = next; }
  const Page* page(int level, int64_t px, int64_t py, int64_t pz, World& w, Walk& walk, Costs& c) {
    uint64_t key = mix(uint64_t(px) * 0x9e3779b97f4a7c15ull ^ mix(uint64_t(py) + 0x1234567)) ^ mix(uint64_t(pz) * 64 + level);
    return pages.get(key, [&] {
      double q = double(FINE) * std::ldexp(1.0, level); Eye e; e.parallel = true; e.right = right; e.down = down; e.ahead = ahead; e.scale = float(1 / (4 * q)); double x = (double(px) * STEP - 2) * q, y = (double(py) * STEP - 2) * q, z = double(pz) * q * 1048576; e.at = r * x + d * y + a * z;
      walk.start(w, e, 0, 0, 0.6f, 0, c, LIGHT); walk.run(); auto p = std::make_unique<Page>(); memcpy(p->near, walk.square.depth, sizeof p->near); return p;
    });
  }
};
struct Batch {  // 16 surfaces ready for light. Directions and positions in the planet's axes, from the camera
  F16 x, y, z, px, py, nx, ny, nz, r, g, b, rough, metal, er, eg, eb, sky, lamp, gr, gg, gb, leaf, width, inside; alignas(64) int place[16]; M16 on; bool ground;
};
struct Shader {
  World* world; Sky* air; Shadows* shadows; Lamps* lamps; Walk* pages; Eye eye; Costs* costs; float night = 0;
  struct Piece { int at; uint32_t name; float weight, px, py; };
  static void flip(I16* m) {  // 16 rows of 16 become 16 columns
    I16 a[16]; for (int i = 0; i < 16; i += 2) a[i] = _mm512_unpacklo_epi32(m[i].v, m[i + 1].v), a[i + 1] = _mm512_unpackhi_epi32(m[i].v, m[i + 1].v);
    for (int i = 0; i < 16; i += 4) for (int k = 0; k < 2; k++) m[i + k * 2] = _mm512_unpacklo_epi64(a[i + k].v, a[i + 2 + k].v), m[i + k * 2 + 1] = _mm512_unpackhi_epi64(a[i + k].v, a[i + 2 + k].v);
    for (int k = 0; k < 4; k++) { I16 p = _mm512_shuffle_i32x4(m[k].v, m[4 + k].v, 0x88), q = _mm512_shuffle_i32x4(m[k].v, m[4 + k].v, 0xdd), r = _mm512_shuffle_i32x4(m[8 + k].v, m[12 + k].v, 0x88), s = _mm512_shuffle_i32x4(m[8 + k].v, m[12 + k].v, 0xdd); a[k] = _mm512_shuffle_i32x4(p.v, r.v, 0x88); a[8 + k] = _mm512_shuffle_i32x4(p.v, r.v, 0xdd); a[4 + k] = _mm512_shuffle_i32x4(q.v, s.v, 0x88); a[12 + k] = _mm512_shuffle_i32x4(q.v, s.v, 0xdd); }
    for (int i = 0; i < 16; i++) m[i] = a[i];
  }
  static F16 unpack(I16 v, int s) { F16 c = to_float((v >> s) & I16(255)) * (1 / 255.f); return c * c; }
  static void unpack_unit(I16 v, F16& x, F16& y, F16& z) { x = mad(to_float(v & I16(2047)), 2 / 2047.f, -1.f); y = mad(to_float((v >> 11) & I16(2047)), 2 / 2047.f, -1.f); z = mad(to_float(v >> 22), 2 / 1023.f, -1.f); }
  static void unpack_light(I16 v, F16& r, F16& g, F16& b) { F16 k = exp2(to_float(v >> 27) - 24.f); r = to_float(v & I16(511)) * k; g = to_float((v >> 9) & I16(511)) * k; b = to_float((v >> 18) & I16(511)) * k; }
  // 0 .. 0.7, smooth over a few tiles or pages, repeating every 64.
  static F16 stagger(F16 x, F16 y) { auto wave = [](F16 a) { a = a - floor(a); a = abs(a - 0.5f) * 2.f; return a * a * mad(a, -2.f, 3.f); }; return (wave(x * (11 / 64.f) + y * (7 / 64.f)) + wave(x * (-5 / 64.f) + y * (13 / 64.f))) * 0.35f; }
  // How much of the sun arrives, 0 .. 1.
  F16 sunlight(const Batch& s, M16 on, F16 nl, F16 more) {
    F16 far = s.width * clamp(nl, 0.15f, 0.7f) * (0.9f / Shadows::FINE); F16 want = max(log2(max(far, 1e-3f)), 0.f), below = floor(want), part = want - below; I16 level = to_int(below); costs->enter(LIGHT);
    { // The finer page serves until its turn comes to be replaced, a different moment from place to place.
      alignas(64) int B[16]; level.store(B); F16 late = 0.f; const Shadows& S = *shadows; for (M16 m = on; m;) { int l = B[__builtin_ctz(m)]; M16 same = m & (level == I16(l)); m &= ~same; double size = double(Shadows::FINE) * std::ldexp(1.0, l) * Shadows::STEP; float k = float(1 / size);
        F16 X = mad(s.x, S.right.x * k, mad(s.y, S.right.y * k, mad(s.z, S.right.z * k, float(std::fmod(dot(S.r, eye.at) / size, 64.0))))), Y = mad(s.x, S.down.x * k, mad(s.y, S.down.y * k, mad(s.z, S.down.z * k, float(std::fmod(dot(S.d, eye.at) / size, 64.0))))); late = pick(same, stagger(X, Y), late); }
      level = pick(M16(part > late), level + I16(1), level); }
    alignas(64) int L[16]; level.store(L); F16 result = 0.f;
    while (on) {
      int l = L[__builtin_ctz(on)]; M16 m = on & (level == I16(l)); on &= ~m; double q = double(Shadows::FINE) * std::ldexp(1.0, l), size = q * Shadows::STEP; const Shadows& S = *shadows;
      double ex = dot(S.r, eye.at) / size, ey = dot(S.d, eye.at) / size, ez = dot(S.a, eye.at) / (q * 1048576), fx = std::floor(ex), fy = std::floor(ey), fz = std::floor(ez); float k = float(1 / size);
      F16 X = mad(s.x, S.right.x * k, mad(s.y, S.right.y * k, mad(s.z, S.right.z * k, float(ex - fx)))), Y = mad(s.x, S.down.x * k, mad(s.y, S.down.y * k, mad(s.z, S.down.z * k, float(ey - fy)))), Z = mad(s.x, S.ahead.x, mad(s.y, S.ahead.y, mad(s.z, S.ahead.z, float((ez - fz) * q * 1048576))));
      F16 IX = floor(X), IY = floor(Y), IZ = floor(Z * float(1 / (q * 1048576))), tx = (X - IX) * float(Shadows::STEP) + 1.5f, ty = (Y - IY) * float(Shadows::STEP) + 1.5f; F16 slope = min(sqrt(max(F16(1.f) - nl * nl, 0.f)) / max(nl, 0.05f), 6.f), w = -(Z - IZ * float(q * 1048576)) + float(q) * (slope * 1.6f + 1.2f) + more;
      alignas(64) int GX[16], GY[16], GZ[16]; to_int(IX).store(GX); to_int(IY).store(GY); to_int(IZ).store(GZ); F16 bx = floor(tx + 0.5f), by = floor(ty + 0.5f), ax = tx - bx, ay = ty - by; auto near = [](F16 f, F16* w) { F16 a = F16(0.5f) - f, b = f + 0.5f; w[0] = a * a * 0.5f; w[1] = F16(0.75f) - f * f; w[2] = b * b * 0.5f; }; F16 U[3], V[3]; near(ax, U); near(ay, V);  // a smooth 3 x 3 filter, about one pixel wide
      I16 cx = to_int(bx), cy = to_int(by);
      while (m) {
        int i = __builtin_ctz(m); M16 same = m & (to_int(IX) == I16(GX[i])) & (to_int(IY) == I16(GY[i])) & (to_int(IZ) == I16(GZ[i])); m &= ~same; const Page* p = shadows->page(l, int64_t(fx) + GX[i], int64_t(fy) + GY[i], int64_t(fz) + GZ[i], *world, *pages, *costs);
        auto tap = [&](I16 u, I16 v) { I16 at = ((v >> 2) * I16(N) + (u >> 2)) * I16(16) + ((v & I16(3)) << 2) + (u & I16(3)); return pick(M16(gather(&p->near[0][0], at) <= w), F16(1.f), F16(0.f)); };
        F16 v = 0.f; for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) v = mad(tap(cx + I16(i - 1), cy + I16(j - 1)), U[i] * V[j], v); result = pick(same, v, result);
      }
    }
    return result;
  }
  // Light of lamps and shining surfaces that is not already stored on the surface itself.
  void lamplight(const Batch& s, M16 on, F16& r, F16& g, F16& b) {
    r = g = b = 0.f; if (lamps->tops.empty() || night <= 0) return; costs->enter(LIGHT);
    F3 to = narrow(eye.at - lamps->center); F16 wx = s.x + to.x, wy = s.y + to.y, wz = s.z + to.z, away = sqrt(s.x * s.x + s.y * s.y + s.z * s.z); F16 ox = wx - lamps->far_at.x, oy = wy - lamps->far_at.y, oz = wz - lamps->far_at.z; on &= sqrt(ox * ox + oy * oy + oz * oz) < F16(lamps->far_radius + 6000.f); if (!on) return;
    F16 rim = max(sqrt(ox * ox + oy * oy + oz * oz) - lamps->far_radius, 0.f); I16 level = _mm512_max_epi32(_mm512_cvttps_epi32(log2(max(max(away * 0.03f, rim * 0.12f), 4.f)).v), _mm512_set1_epi32(2)); alignas(64) int LV[16]; level.store(LV);
    while (on) {
      int i = __builtin_ctz(on), l = LV[i]; float size = std::ldexp(1.f, l), inv = 1 / size; F16 X = floor(mad(s.nx, 0.37f, wx) * inv), Y = floor(mad(s.ny, 0.37f, wy) * inv), Z = floor(mad(s.nz, 0.37f, wz) * inv);  /* a little above the surface: floors like to lie on borders */ alignas(64) float A[16], B[16], C[16]; X.store(A); Y.store(B); Z.store(C); M16 m = on & (level == I16(l)) & _mm512_cmpeq_ps_mask(X.v, F16(A[i]).v) & _mm512_cmpeq_ps_mask(Y.v, F16(B[i]).v) & _mm512_cmpeq_ps_mask(Z.v, F16(C[i]).v); on &= ~m;
      F3 mid = F3{A[i] + 0.5f, B[i] + 0.5f, C[i] + 0.5f} * size; uint64_t key = mix(mix(uint64_t(int64_t(A[i])) * 0x9e3779b97f4a7c15ull ^ uint64_t(int64_t(B[i]))) ^ uint64_t(int64_t(C[i])) * 0xc2b2ae3d27d4eb4full ^ uint64_t(l) << 56);
      const LampList* q = lamps->cells.get(key, [&] { return lamps->list(lamps->center + V3{mid.x, mid.y, mid.z}, size); }); F16 qx = wx - mid.x, qy = wy - mid.y, qz = wz - mid.z, R = 0.f, G = 0.f, Bl = 0.f; I16 place = I16::load(s.place);
      for (int k = 0; k < q->count; k++) {
        F16 dx = F16(q->x[k]) - qx, dy = F16(q->y[k]) - qy, dz = F16(q->z[k]) - qz, d2 = dx * dx + dy * dy + dz * dz + q->soft[k], inv1 = F16(1.f) / sqrt(d2), c = (dx * s.nx + dy * s.ny + dz * s.nz) * inv1; c = mix(max(c, 0.f), mad(c, 0.35f, 0.3f), s.leaf);
        F16 cone = q->scale[k] > 0 ? clamp((-(dx * q->ax[k] + dy * q->ay[k] + dz * q->az[k]) * inv1 - q->inner[k]) * q->scale[k], 0.f, 1.f) : F16(1.f); M16 own = place == I16(q->place[k]);
        F16 e = c * cone * inv1 * inv1 * pick(own, q->shines[k] ? F16(0.8f) - s.inside * 0.8f : mix(0.8f, s.lamp, s.inside), F16(0.8f)); R = mad(e, q->r[k], R); G = mad(e, q->g[k], G); Bl = mad(e, q->b[k], Bl);
      }
      r = pick(m, R, r); g = pick(m, G, g); b = pick(m, Bl, b);
    }
  }
  // Adds all light on 16 surfaces and the air in front of them.
  Rgb16 light(Batch& s, F16 water, F16 depth, F16 hidden_sun, F16 loose) {  // loose: how far this surface may lie from the one the shadow pages know
    costs->enter(LIGHT); F16 sx = shadows->ahead.x * -1, sy = shadows->ahead.y * -1, sz = shadows->ahead.z * -1; F16 nl = s.nx * sx + s.ny * sy + s.nz * sz, thin = s.leaf, front = max(nl, 0.f), back = max(-nl, 0.f), sun = 0.f; M16 wet = water > 0.f;
    { M16 want = s.on & ((nl > 0.f) | (thin > 0.f) | wet); if (want) sun = sunlight(s, want, s.ground ? max(nl, 0.f) : pick(thin > 0.f, 0.7f, abs(nl)), loose) * hidden_sun; }
    F16 lr, lg, lb; lamplight(s, s.on, lr, lg, lb); { F16 k = s.inside * night; lr = mad(s.gr, k, lr); lg = mad(s.gg, k, lg); lb = mad(s.gb, k, lb); }
    Rgb16 S = air->sun(s.x, s.y, s.z), K = air->sky(s.x, s.y, s.z, s.nx, s.ny, s.nz); F16 d = F16(1.f) / max(sqrt(s.x * s.x + s.y * s.y + s.z * s.z), 1e-6f), vx = s.x * d, vy = s.y * d, vz = s.z * d;
    // Light from surfaces around: what hides the sky is itself lit by sky and sun.
    F3 zenith = narrow(unit(eye.at)); float up = std::max(dot(shadows->ahead * -1, zenith), 0.f); F16 around = F16(1.f) - s.sky, bounce = around * 0.20f, below = mad(s.nx * zenith.x + s.ny * zenith.y + s.nz * zenith.z, -0.5f, 0.5f) * s.sky; F16 through = front + thin * mad(back, 1.0f, front * -0.15f);
    auto diffuse = [&](F16 c, F16 sunc, F16 skyc, F16 lamp, F16 tint) { return c * (1 / 3.14159f) * (sunc * sun * mix(front, through * tint, min(thin, 1.f)) + skyc * (s.sky + bounce) + (sunc * (0.7f * up + 0.3f) + skyc) * (around * mad(s.sky, 0.09f, 0.04f)) + (sunc * up + skyc) * (below * 0.18f) + lamp); };
    Rgb16 o; o.r = diffuse(s.r, S.r, K.r, lr, 1.05f); o.g = diffuse(s.g, S.g, K.g, lg, 1.15f); o.b = diffuse(s.b, S.b, K.b, lb, 0.7f);
    // Mirror light: sun as a rough highlight, sky as seen in the surface.
    F16 nv = -(vx * s.nx + vy * s.ny + vz * s.nz), c = max(nv, 0.03f), f = F16(1.f) - min(c, 1.f), f2 = f * f, f5 = f2 * f2 * f, a = max(s.rough * s.rough, 0.004f), a2 = a * a, hx = sx - vx, hy = sy - vy, hz = sz - vz, hl = F16(1.f) / max(sqrt(hx * hx + hy * hy + hz * hz), 1e-6f), nh = clamp((hx * s.nx + hy * s.ny + hz * s.nz) * hl, 0.f, 1.f), dn = nh * nh * (a2 - 1.f) + 1.f, D = min(a2 / (dn * dn * 3.14159f), 2000.f) * 0.25f / (max(c, front) * 0.8f + 0.2f) * sun * front;
    F16 rx = vx + s.nx * c * 2.f, ry = vy + s.ny * c * 2.f, rz = vz + s.nz * c * 2.f; Rgb16 M = air->mirror(s.x, s.y, s.z, rx, ry, rz, s.rough); F16 smooth = F16(1.f) - s.rough, shine = s.sky * mad(smooth, 0.9f, 0.1f);
    auto mirror = [&](F16 base, F16 out, F16 sunc, F16 m, F16 lamp) { F16 f0 = mix(0.04f, base, s.metal), F = mad(max(smooth, f0) - f0, f5, f0); return mad(out, F16(1.f) - s.metal, F * (D * sunc + m * shine + (lamp * 0.32f + (sunc * (0.08f * up) + 0.f) * around) * mad(smooth, 0.8f, 0.2f)) * mix(1.f, 0.25f, min(thin, 1.f))); };
    o.r = mirror(s.r, o.r, S.r, M.r, lr) + s.er; o.g = mirror(s.g, o.g, S.g, M.g, lg) + s.eg; o.b = mirror(s.b, o.b, S.b, M.b, lb) + s.eb;
    costs->enter(AIR); if (wet) { F3 wind = Standin::wind(eye.at, 0); Rgb16 w = air->water(s.x, s.y, s.z, depth, wind.y, wind.z, s.width, o, sun, {lr, lg, lb}); o.r = pick(wet, w.r, o.r); o.g = pick(wet, w.g, o.g); o.b = pick(wet, w.b, o.b); }
    air->between(s.x, s.y, s.z, s.px, s.py, o); return o;
  }
  // Surface values of the ground at level t, blended between the four cells around. Tiles can differ from lane to lane.
  struct Soil { F16 r, g, b, rough, nx, ny, nz, grass, trees, depth, dry; };
  void soil(M16 on, const F16& u, const F16& v, const int* gx, const int* gy, int L, int face, int t, Soil& o) {
    // u, v: cells of the level L tile at gx, gy. The same place in cells of level t:
    alignas(64) int TX[16], TY[16]; const int up = t - L, most = (1 << t) - 1; F16 fu, fv;
    auto place = [&](I16 g, F16 c, F16& f) {
      I16 q; if (up >= 0) { F16 a = c * float(1 << up), w = floor(a * (1.f / CELLS)); q = (g << up) + to_int(w); f = a - w * float(CELLS); } else { f = (to_float(g & I16((1 << -up) - 1)) * float(CELLS) + c) * (1.f / float(1 << -up)); q = g >> -up; M16 over = f >= float(CELLS); q = pick(over, q + I16(1), q); f = pick(over, f - float(CELLS), f); }
      M16 out = I16(most) < q; f = pick(out, CELLS - 0.001f, f); return pick(out, I16(most), q);
    };
    I16 tx = place(I16::load(gx), max(u, 0.f), fu), ty = place(I16::load(gy), max(v, 0.f), fv); tx.store(TX); ty.store(TY); F16 cu = fu + (BORDER - 0.5f), cv = fv + (BORDER - 0.5f), bu = floor(cu), bv = floor(cv), p = cu - bu, q = cv - bv; I16 at = to_int(bv) * I16(SIDE) + to_int(bu);
    while (on) {
      int i = __builtin_ctz(on); M16 m = on & (tx == I16(TX[i])) & (ty == I16(TY[i])); on &= ~m; const Skin* s = world->skin({uint8_t(world->body), uint8_t(face), uint8_t(t), uint32_t(TX[i]), uint32_t(TY[i])}, *costs, MATERIALS); Soil n{}; F16 zero = 0.f; for (F16* f : {&n.r, &n.g, &n.b, &n.rough, &n.nx, &n.ny, &n.nz, &n.grass, &n.trees, &n.depth, &n.dry}) *f = zero;
      const int off[4] = {0, 1, SIDE, SIDE + 1}; F16 w[4] = {(F16(1.f) - p) * (F16(1.f) - q), p * (F16(1.f) - q), (F16(1.f) - p) * q, p * q}; I16 safe = pick(m, at, I16(0));
      for (int c = 0; c < 4; c++) {
        I16 C = gather(reinterpret_cast<const int*>(s->color.data()), safe + I16(off[c])), D = gather(reinterpret_cast<const int*>(s->normal.data()), safe + I16(off[c])), E = gather(reinterpret_cast<const int*>(s->more.data()), safe + I16(off[c])); F16 a, b, e; unpack_unit(D, a, b, e); n.nx = mad(a, w[c], n.nx); n.ny = mad(b, w[c], n.ny); n.nz = mad(e, w[c], n.nz);
        n.r = mad(unpack(C, 0), w[c], n.r); n.g = mad(unpack(C, 8), w[c], n.g); n.b = mad(unpack(C, 16), w[c], n.b); n.rough = mad(to_float(C >> 24) * (1 / 255.f), w[c], n.rough); n.grass = mad(to_float(E & I16(0xf8)) * (1 / 248.f), w[c], n.grass); n.dry = mad(to_float(E & I16(7)) * (1 / 7.f), w[c], n.dry); n.trees = mad(to_float((E >> 8) & I16(255)) * (1 / 255.f), w[c], n.trees);
        F16 z = (to_float(E >> 16) - 32768.f) * (1 / 300.f); n.depth = mad(z * abs(z), w[c], n.depth); }
      o.r = pick(m, n.r, o.r); o.g = pick(m, n.g, o.g); o.b = pick(m, n.b, o.b); o.rough = pick(m, n.rough, o.rough); o.nx = pick(m, n.nx, o.nx); o.ny = pick(m, n.ny, o.ny); o.nz = pick(m, n.nz, o.nz); o.grass = pick(m, n.grass, o.grass); o.trees = pick(m, n.trees, o.trees); o.depth = pick(m, n.depth, o.depth); o.dry = pick(m, n.dry, o.dry);
    }
  }
  // 16 pieces of the same kind (fewer at the end). Writes their light.
  void shade(const Walk& w, const Piece* p, int n, float ox, float oy, float cx, float cy, float* out) {
    costs->enter(MATERIALS); Batch s; s.on = M16((1u << n) - 1); alignas(64) int I[3][16], T[16]; alignas(64) float PX[16], PY[16]; const Arena& A = w.arena; Kind kind = w.drawn[p[0].name >> 8].kind; s.ground = kind == GROUND;
    for (int i = 0; i < 16; i++) {
      const Piece& q = p[i < n ? i : 0]; const Drawn& d = w.drawn[q.name >> 8]; int t = q.name & 255; uint32_t c = d.kind == GROUND ? SHAPE.corners[t] : d.kind == BLADE ? uint32_t(w.tris[d.tris + t]) : d.model->corners[d.cluster->t0 + t];
      for (int k = 0; k < 3; k++) I[k][i] = d.first + int(c >> (8 * k) & 255); T[i] = d.kind == BLADE || d.kind == GROUND ? 0 : int(d.cluster->t0) + t; PX[i] = q.px; PY[i] = q.py; s.place[i] = d.place == 255 ? -1 : d.place;
    }
    I16 i0 = I16::load(I[0]), i1 = I16::load(I[1]), i2 = I16::load(I[2]); auto get = [&](const std::vector<float>& a, I16 i) { return gather(a.data(), i); };
    F16 ax = get(A.x, i0), ay = get(A.y, i0), az = get(A.z, i0), bx = get(A.x, i1) - ax, by = get(A.y, i1) - ay, bz = get(A.z, i1) - az, ex = get(A.x, i2) - ax, ey = get(A.y, i2) - ay, ez = get(A.z, i2) - az, px = F16::load(PX), py = F16::load(PY), rx = (px - cx) * (1 / eye.scale), ry = (py - cy) * (1 / eye.scale);
    F16 mx = by * ez - bz * ey, my = bz * ex - bx * ez, mz = bx * ey - by * ex, m2 = max(mx * mx + my * my + mz * mz, 1e-30f), den = mx * rx + my * ry + mz, z0 = min(az, min(az + bz, az + ez)), z1 = max(az, max(az + bz, az + ez)); F16 z = (mx * ax + my * ay + mz * az) / pick(abs(den) < 1e-30f, 1e-30f, den); z = max(min(z, z1), max(z0, NEAR)); z = pick(_mm512_cmp_ps_mask(z.v, z.v, _CMP_ORD_Q), z, max(z0, NEAR));
    F16 qx = rx * z - ax, qy = ry * z - ay, qz = z - az, inv = F16(1.f) / m2, w1 = clamp(((qy * ez - qz * ey) * mx + (qz * ex - qx * ez) * my + (qx * ey - qy * ex) * mz) * inv, 0.f, 1.f), w2 = clamp(((by * qz - bz * qy) * mx + (bz * qx - bx * qz) * my + (bx * qy - by * qx) * mz) * inv, 0.f, 1.f); w2 = min(w2, F16(1.f) - w1); F16 w0 = F16(1.f) - w1 - w2;
    auto turn = [&](F16 a, F16 b, F16 c, F16& x, F16& y, F16& zz) { x = mad(a, eye.right.x, mad(b, eye.down.x, c * eye.ahead.x)); y = mad(a, eye.right.y, mad(b, eye.down.y, c * eye.ahead.y)); zz = mad(a, eye.right.z, mad(b, eye.down.z, c * eye.ahead.z)); };
    turn(rx * z, ry * z, z, s.x, s.y, s.z); s.px = px + ox; s.py = py + oy; F16 far = sqrt(s.x * s.x + s.y * s.y + s.z * s.z); s.width = far * (1 / eye.scale); F16 zero = 0.f; s.er = s.eg = s.eb = s.gr = s.gg = s.gb = s.metal = s.leaf = zero; s.sky = s.lamp = s.inside = 1.f; F16 water = zero, depth = zero, open = 1.f, loose = zero;
    auto put = [&](const Rgb16& o) { costs->enter(FINAL); alignas(64) float R[3][16]; o.r.store(R[0]); o.g.store(R[1]); o.b.store(R[2]); for (int i = 0; i < n; i++) for (int k = 0; k < 3; k++) out[p[i].at + k * (N * N + 16)] += R[k][i] * p[i].weight; };
    costs->enter(AIR); s.on &= ~air->hidden(s.x, s.y, s.z, s.px, s.py); if (!s.on) { Rgb16 o{0.f, 0.f, 0.f}; air->between(s.x, s.y, s.z, s.px, s.py, o); put(o); return; }  // behind closed cloud
    costs->enter(MATERIALS);
    if (kind == GROUND) {
      F16 u = get(A.u, i0) * w0 + get(A.u, i1) * w1 + get(A.u, i2) * w2, v = get(A.v, i0) * w0 + get(A.v, i1) * w1 + get(A.v, i2) * w2; Soil g{}; for (F16* f : {&g.r, &g.g, &g.b, &g.rough, &g.nx, &g.ny, &g.nz, &g.grass, &g.trees, &g.depth, &g.dry}) *f = zero;
      Soil a = g, b = g; F16 finer = zero; alignas(64) int LV[16], GX[16], GY[16], WANT[16], FC[16]; const float finest = float(RADIUS[world->body] * 1.5707963 / 256); F16 lod = clamp(log2(F16(finest) / (s.width * 1.8f)), 0.f, float(FINEST) - 0.001f), whole = floor(lod), part = lod - whole; to_int(whole).store(WANT);
      for (int i = 0; i < 16; i++) { const Skin* k = w.drawn[p[i < n ? i : 0].name >> 8].skin; LV[i] = k->id.level; GX[i] = int(k->id.x); GY[i] = int(k->id.y); FC[i] = k->id.face; }
      for (M16 m = s.on; m;) { int i = __builtin_ctz(m); M16 same = m & (I16::load(LV) == I16(LV[i])) & (I16::load(WANT) == I16(WANT[i])) & (I16::load(FC) == I16(FC[i])); m &= ~same; soil(same, u, v, GX, GY, LV[i], FC[i], WANT[i], a);
        // The next finer level comes in at a different moment from place to place, so its tiles are not all needed in the same picture.
        float k = std::ldexp(1.f, WANT[i] - LV[i]) / CELLS; auto along = [&](const int* gc, F16 c) { return (to_float(I16::load(gc)) - float(gc[i])) * (k * CELLS) + float(std::fmod(std::ldexp(double(gc[i]), WANT[i] - LV[i]), 64.0)) + c * k; };
        F16 late = stagger(along(GX, u), along(GY, v)), in = clamp((part - late) * 4.f, 0.f, 1.f); M16 more = same & (in > 0.f); finer = pick(same, in, finer); if (more) soil(more, u, v, GX, GY, LV[i], FC[i], WANT[i] + 1, b); }
      auto two = [&](F16 q, F16 r) { return mix(q, r, finer); }; s.r = two(a.r, b.r); s.g = two(a.g, b.g); s.b = two(a.b, b.b); s.rough = two(a.rough, b.rough); s.nx = two(a.nx, b.nx); s.ny = two(a.ny, b.ny); s.nz = two(a.nz, b.nz); F16 grass = two(a.grass, b.grass), trees = two(a.trees, b.trees), dry = two(a.dry, b.dry); depth = max(two(a.depth, b.depth), 0.f); water = pick(depth > 0.f, F16(1.f), F16(0.f));
      // Seen from near, grass is blades and the ground between them is dark; from afar the blades' mean color takes over as they shrink.
      F16 blades = clamp((F16(w.grass_range) - far) * (1 / w.grass_fade), 0.f, 1.f), gr = mad(dry, 0.055f, GRASS.x), gg = mad(dry, 0.030f, GRASS.y), gb = mad(dry, 0.012f, GRASS.z), under = mix(1.f, 0.42f, blades), k = grass * mad(blades, -0.25f, 1.f); s.r = mix(s.r, gr * under, k); s.g = mix(s.g, gg * under, k); s.b = mix(s.b, gb * under, k); s.sky = mad(grass * blades, -0.45f, 1.f); s.rough = mix(s.rough, 0.95f, grass);
      s.leaf = grass * 0.9f; F16 crown = clamp((far - (w.tree_range - w.tree_fade)) * (1 / w.tree_fade), 0.f, 1.f) * trees; F16 tone = mad(dry, 0.7f, 0.55f); s.r = mix(s.r, tone * WOOD.x, crown); s.g = mix(s.g, tone * WOOD.y, crown); s.b = mix(s.b, tone * WOOD.z, crown); s.sky = s.sky * mad(crown, -0.25f, 1.f) * mad(trees * (F16(1.f) - crown), -0.35f, 1.f);
      loose = s.width * 2.f + crown * 6.f; M16 sea = water > 0.f; s.r = pick(sea, SAND.x * 0.8f, s.r); s.g = pick(sea, SAND.y * 0.8f, s.g); s.b = pick(sea, SAND.z * 0.8f, s.b); { F16 vx = s.x + float(eye.at.x), vy = s.y + float(eye.at.y), vz = s.z + float(eye.at.z), l = F16(1.f) / sqrt(vx * vx + vy * vy + vz * vz); s.nx = pick(sea, vx * l, s.nx); s.ny = pick(sea, vy * l, s.ny); s.nz = pick(sea, vz * l, s.nz); }
    } else if (kind == BLADE) {
      F16 h = get(A.u, i0) * w0 + get(A.u, i1) * w1 + get(A.u, i2) * w2, mark = get(A.v, i0), id = floor(mark), dry = (mark - id) * 1.0101f, tone = mad(id, 0.70f / 255, 0.68f); F16 l = F16(1.f) / sqrt(m2); F16 fx = mx * l, fy = my * l, fz = mz * l; F16 flip = pick((fx * rx + fy * ry + fz) > 0.f, F16(-1.f), F16(1.f)); fx = fx * flip; fy = fy * flip; fz = fz * flip;
      // Near the eye a blade is folded along its middle vein: the two halves face apart, the vein is pale.
      F16 close = clamp(F16(1.4f) - far * (0.28f / w.reach), 0.f, 1.f), side = 0.5f, vein = zero; if (close > 0.f) {
        alignas(64) float S[3][16]; for (int i = 0; i < 16; i++) for (int k = 0; k < 3; k++) { int c = (I[k][i] - w.drawn[p[i < n ? i : 0].name >> 8].first) >> 4 & 1; S[k][i] = A.u[I[k][i]] > 0.999f ? 0.5f : float(c); }
        F16 s0 = F16::load(S[0]), s1 = F16::load(S[1]) - s0, s2 = F16::load(S[2]) - s0; side = s0 + s1 * w1 + s2 * w2; F16 gx = (ey * mz - ez * my) * s1 + (my * bz - mz * by) * s2, gy = (ez * mx - ex * mz) * s1 + (mz * bx - mx * bz) * s2, gz = (ex * my - ey * mx) * s1 + (mx * by - my * bx) * s2, q = F16(1.f) / max(sqrt(gx * gx + gy * gy + gz * gz), 1e-20f);
        F16 tilt = clamp((side - 0.5f) * 6.f, -1.f, 1.f) * 0.55f * close; fx = mad(gx, q * tilt, fx); fy = mad(gy, q * tilt, fy); fz = mad(gz, q * tilt, fz); vein = clamp(F16(1.f) - abs(side - 0.5f) * 9.f, 0.f, 1.f) * close; } turn(fx, fy, fz, s.nx, s.ny, s.nz);
      F3 up = narrow(unit(eye.at)); F16 far1 = clamp(far * (1 / (60 * w.reach)), 0.35f, 0.85f); s.nx = mix(s.nx, up.x, far1); s.ny = mix(s.ny, up.y, far1); s.nz = mix(s.nz, up.z, far1);
      s.r = mad(dry, 0.075f, GRASS.x * 1.25f) * tone * mad(h, 0.45f, 0.78f); s.g = mad(dry, 0.045f, GRASS.y * 1.30f) * tone * mad(h, 0.35f, 0.82f); s.b = mad(dry, 0.014f, GRASS.z * 1.15f) * tone; 
      { F16 straw = clamp((id - 236.f) * 0.2f, 0.f, 1.f) * 0.8f, pale = max(vein * 0.45f, h * h * h * 0.30f), base = clamp(F16(1.f) - h * 3.5f, 0.f, 1.f) * 0.5f; straw = max(straw, base * 0.6f); s.r = mix(s.r, 0.23f * tone, straw); s.g = mix(s.g, 0.185f * tone, straw); s.b = mix(s.b, 0.085f * tone, straw); s.r = mad(s.r, pale, s.r); s.g = mad(s.g, pale * 0.8f, s.g); s.b = mad(s.b, pale, s.b); }  // dry blades, pale vein and tip, straw at the foot
      s.rough = 0.5f; s.leaf = 1.f; s.sky = mad(h, 0.78f, 0.22f); open = mad(h, 0.55f, 0.45f);
    } else {
      I16 W[16], M[16]; for (int i = 0; i < 16; i++) { const Drawn& d = w.drawn[p[i < n ? i : 0].name >> 8]; W[i] = _mm512_maskz_loadu_epi32(0x0fff, &d.model->info[T[i]]); M[i] = _mm512_maskz_loadu_epi32(0x01ff, d.what->row); } flip(W); flip(M);
      F16 nx = zero, ny = zero, nz = zero; s.sky = s.lamp = zero; F16 ww[3] = {w0, w1, w2}; for (int k = 0; k < 3; k++) { F16 a, b, c; unpack_unit(W[k], a, b, c); nx = mad(a, ww[k], nx); ny = mad(b, ww[k], ny); nz = mad(c, ww[k], nz); I16 q = W[5 + k]; s.sky = mad(to_float(q & I16(255)) * (1 / 255.f), ww[k], s.sky); s.lamp = mad(to_float((q >> 8) & I16(255)) * (1 / 255.f), ww[k], s.lamp); unpack_light(W[8 + k], a, b, c); s.gr = mad(a, ww[k], s.gr); s.gg = mad(b, ww[k], s.gg); s.gb = mad(c, ww[k], s.gb); }
      auto row = [&](int k) { auto f = [](I16 v) { return F16(_mm512_castsi512_ps(v.v)); }; return f(M[k]) * nx + f(M[k + 1]) * ny + f(M[k + 2]) * nz; }; s.nx = row(0); s.ny = row(3); s.nz = row(6);
      I16 c = W[3], x = W[11]; s.r = unpack(c, 0); s.g = unpack(c, 8); s.b = unpack(c, 16); s.rough = to_float(c >> 24) * (1 / 255.f); s.metal = to_float(x & I16(255)) * (1 / 255.f); s.leaf = to_float((x >> 8) & I16(255)) * (1 / 255.f); unpack_light(W[4], s.er, s.eg, s.eb); s.er = s.er * night; s.eg = s.eg * night; s.eb = s.eb * night;
      if (kind == BUILT) {  // Light stored on an object knows only its own lamps. Toward its edge the list of all lamps takes over, so neighbours meet without a line.
        alignas(64) float LX[16], LZ[16], HX[16], HZ[16], PX_[16], PY_[16], PZ_[16]; for (int i = 0; i < 16; i++) { const Drawn& d = w.drawn[p[i < n ? i : 0].name >> 8]; LX[i] = d.model->lo.x; LZ[i] = d.model->lo.z; HX[i] = d.model->hi.x; HZ[i] = d.model->hi.z; F3 q = narrow(eye.at - d.what->at); PX_[i] = q.x; PY_[i] = q.y; PZ_[i] = q.z; }
        F16 x0 = s.x + F16::load(PX_), y0 = s.y + F16::load(PY_), z0 = s.z + F16::load(PZ_); auto f = [&](int k) { return F16(_mm512_castsi512_ps(M[k].v)); }; F16 lx = f(0) * x0 + f(3) * y0 + f(6) * z0, lz = f(2) * x0 + f(5) * y0 + f(8) * z0, ax0 = F16::load(LX), az0 = F16::load(LZ), ax1 = F16::load(HX), az1 = F16::load(HZ);
        F16 edge = min(min(lx - ax0, ax1 - lx), min(lz - az0, az1 - lz)), band = min(F16(9.f), min(ax1 - ax0, az1 - az0) * 0.1f); s.inside = clamp(edge / max(band, 0.01f), 0.f, 1.f); s.inside = s.inside * s.inside * mad(s.inside, -2.f, 3.f);
      }
      if (kind == LEAF) { F16 t = clamp(s.width * 2.f, 0.f, 1.f) * s.leaf; open = mix(1.f, mad(s.sky, 0.35f, 0.65f), s.leaf) * mix(1.f, 0.72f, t); loose = s.leaf * mad(s.width, 5.f, 0.12f); }
    }
    { F16 l = F16(1.f) / max(sqrt(s.nx * s.nx + s.ny * s.ny + s.nz * s.nz), 1e-6f); s.nx = s.nx * l; s.ny = s.ny * l; s.nz = s.nz * l; }
    put(light(s, water, depth, open, loose));
  }
};
}  // namespace cw::tri
