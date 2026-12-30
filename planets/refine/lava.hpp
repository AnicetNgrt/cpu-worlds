// Lava flows too small for the stored tiles of Vesper, made on demand: every flow is built of smaller lobes that run in its own direction,
// and they of smaller ones, down to the last cell. Nothing but the place decides, so neighbours and finer tiles agree. Rules: rules/vesper.md.
#pragma once
#include <algorithm>
#include <vector>
#include "craters.hpp"
namespace cw {
namespace lobe {
constexpr int B = 16, BB = B * B, M = (SIDE + B - 1) / B * B, MM = M * M;  // cells of one block; cells made on each side of a tile
constexpr double BUCKET = 5000, REACH = 27e3; constexpr int EACH = 5;  // m between the sources of flows, this many in each square; longest flow
constexpr float SMALLER = 3.5f, FINEST = 3.5f;                   // a lobe is made of lobes this many times narrower; cells across the smallest lobe drawn
constexpr float THICK = 0.2f;                                    // thickness = 0.2 * sqrt(width): 9 m for 2 km, 2 m for 100 m, 0.2 m for a toe. 1.8 times thinner than on Earth
struct Chance { uint64_t h; float operator()() { h += 0x9e3779b97f4a7c15ull; return float(mix(h) >> 40) * 0x1p-24f; } };
struct Lobe { uint64_t id = 0; float rank, wide, len, bend, phase, thick, channel, left, right, u0, v0, c, s; };  // rank: 0 the oldest, 1 the newest. It lies between left and right of its axis, and starts at u0, v0 of the lobe that carries it
inline bool older(const Lobe* a, const Lobe* b) { return a->rank != b->rank ? a->rank < b->rank : a->id < b->id; }
inline float wave(float x) { x = x * 0.15915494f; x -= std::floor(x + 0.5f); return x * (8 - 16 * std::fabs(x)); }  // close to a sine
inline Lobe born(uint64_t id, float wide, float longest) {
  Chance r{id}; Lobe l{}; l.id = id; l.rank = r(); l.wide = wide; l.len = std::min(wide * (longest * (0.5f + 0.5f * r())), float(REACH)); l.bend = 0.35f * wide * (r() * 2 - 1); l.phase = 6.2832f * r();
  const float b = wave(l.phase), side = 0.76f * wide; l.left = std::min(l.bend * (-1 - b), l.bend * (1 - b)) - side; l.right = std::max(l.bend * (-1 - b), l.bend * (1 - b)) + side;
  l.thick = THICK * std::sqrt(wide) * (0.7f + 0.6f * r()); l.channel = wide > 15 && r() < 0.6f ? 0.8f : 0; return l;
}
inline float usual(float wide) { return 1.3f * THICK * std::sqrt(wide); }  // mean height of the lobes that lie on each other
inline float grown(float wide, float cell) { return std::clamp((wide / cell - FINEST) / FINEST, 0.f, 1.f); }
inline float rounded(float x, uint32_t seed) {                   // a row of round fronts of different size, with sharp gaps between them
  float i = std::floor(x), f = 2 * (x - i) - 1; uint32_t h = (uint32_t(int32_t(i)) + seed) * 0x9e3779b1u; h = (h ^ h >> 15) * 0x85ebca77u; f *= f; return (0.4f + 0.6f * float(h >> 8) * 0x1p-24f) * (1 - f * f) - 0.5f;
}
struct Place { float u[BB], v[BB]; };
struct Layer { float u[BB], v[BB], z[BB], q[BB]; int32_t in[BB]; };  // place inside the newest lobe, m; height, m; 0 at its edge, 1 inside; which lobe

// Lays one lobe over what is there, on the cells where `mine` is set.
inline void lay(const Lobe& l, int number, const Place& at, const float* slope, const int32_t* mine, float cell, int cells, Layer& n) {
  const float half = l.wide / 2, ramp = 1.6f * l.thick + cell, len = l.len, per = 1 / len, bend0 = wave(l.phase), pace = 1 / (0.9f * l.wide), open = 1 / std::min(1.5f * l.wide, 0.4f * l.len), *u = at.u, *v = at.v; const uint32_t seed = uint32_t(l.id);
  float s[BB], side[BB], a[BB], calm[BB], most = -1e30f, least = 1e30f;
#pragma omp simd reduction(max : most) reduction(min : least)
  for (int i = 0; i < cells; i++) {
    float t = u[i] * per, off = v[i] - l.bend * (wave(u[i] * pace + l.phase) - bend0), w = std::fabs(off), k = std::clamp((t - 0.7f) * 3.3333333f, 0.f, 0.9999f), round = std::sqrt(1 - k * k), grow = std::sqrt(std::clamp(u[i] * open, 0.f, 1.f));
    float lean = std::min(1.f, half * k * 3.3333333f * per / round), edge = std::min((half * round * grow - w) / std::sqrt(1 + lean * lean), std::min(len - u[i], u[i])); s[i] = edge; side[i] = w; calm[i] = grow * grow; a[i] = (off > 0 ? 1.f : -1.f) * (len - u[i] + w);
    most = std::max(most, edge); least = std::min(least, edge);
  }
  const float uneven = 0.2f * l.wide; if (most + uneven < -0.5f * cell) return;
  if (least - uneven < std::max(ramp, 0.25f * l.wide)) {         // its edge is a row of smaller fronts, and theirs again. Deep inside this changes nothing
    float size = 0.9f * l.wide; uint32_t salt = seed;
    for (; size > 2 * cell; size /= SMALLER, salt = salt * 0x2545f491u + 77) {
      const float step = 1 / size, tall = 0.28f * size * std::min(1.f, (size / cell - 2) * 0.25f);  // new detail grows in over the levels
#pragma omp simd
      for (int i = 0; i < cells; i++) s[i] += tall * calm[i] * rounded(a[i] * step, salt);
    }
  }
  float *z = n.z, *nq = n.q, *nu = n.u, *nv = n.v; int32_t* in = n.in; const float thick = l.thick, channel = l.channel, per_wide = 1 / l.wide, per_ramp = 1 / ramp;
#pragma omp simd
  for (int i = 0; i < cells; i++) {
    const int on = int(mine[i] != 0) & int(s[i] > -0.5f * cell);
    float q = std::clamp((s[i] + 0.5f * cell) * per_ramp, 0.f, 1.f), start = std::clamp(u[i] * per_wide * 0.6666667f, 0.f, 1.f), run = std::clamp((slope[i] - 0.015f) * 25, 0.f, 1.f) * channel, x = side[i] * per_wide * 4;
    float bed = std::max(0.f, 1 - x * x) * std::clamp((0.8f - u[i] * per) * 5, 0.f, 1.f), top = thick * std::sqrt(q * (2 - q)) * (1 - run * bed) * start, fill = 0.75f * std::clamp(s[i] * per_wide * 4, 0.f, 1.f) * start;
    z[i] = on ? z[i] * (1 - fill) + top : z[i]; nq[i] = on ? q : nq[i]; nu[i] = on ? u[i] : nu[i]; nv[i] = on ? v[i] : nv[i]; in[i] = on ? number : in[i];
  }
}

// The lobes that one lobe carries, on a net along its own axes. Made when first asked for.
struct Family {
  Lobe parent; float wide = 0, longest, along, across, most, u0 = 1e30f, u1 = -1e30f, v0 = 1e30f, v1 = -1e30f; int64_t i0, i1, j0, j1; int first; bool floor;  // u0 ... v1: part of it that is seen
  Family(const Lobe& p, float w) : parent(p), wide(w), longest(w < 5 ? 3 : 4.5f), along(0.32f * w * longest), across(w), most(1.5f * w * longest), floor(p.len > 1e29f) {}
  int64_t low_i(float u) const { return int64_t(std::floor((u - most - wide) / along)) - 1; } int64_t high_i(float u) const { return int64_t(std::floor((u + 2.1f * wide) / along)); }
  int64_t low_j(float v) const { return int64_t(std::floor((v - 0.9f * most) / across - 2.3f)) - 1; } int64_t high_j(float v) const { return int64_t(std::floor((v + 0.9f * most) / across + 2.3f)); }
  void make(int64_t i, int64_t j, Lobe& l) const {
    uint64_t id = mix(mix(parent.id ^ uint64_t(i) * 0x9e3779b97f4a7c15ull) ^ uint64_t(j) * 0xc2b2ae3d27d4eb4full); Chance q{id ^ 0x5bd1e995}; l = born(id, wide * (0.65f + 0.85f * q()), longest); l.u0 = (float(i) + q()) * along; l.v0 = (float(j) + q()) * across;
    const float side = floor ? 0 : std::clamp(2 * l.v0 / parent.wide, -1.f, 1.f), angle = side * 0.5f * (0.3f + 0.7f * std::clamp(l.u0 / parent.len, 0.f, 1.f)) + (q() - 0.5f) * (wide < 5 ? 1.2f : 0.8f); l.c = std::cos(angle); l.s = std::sin(angle);  // it spreads toward the edges
  }
};
}  // namespace lobe

// The step inside refine() on Vesper. It makes these layers itself. The land under the flows goes down from tile to tile in its own layer,
// and every level lays the flows on it anew: so no coarse edge stays behind under a sharp one.
inline bool lava_makes(L l) { return l == L::ground || l == L::surface_age || l == L::lava_bed || l == L::lava_age; }
inline void lava(const Tile& parent, int qx, int qy, Tile& child) {
  using namespace lobe; using crater::H; using crater::OUT;
  const double size = child.id.cell_size(), radius = RADIUS[VESPER]; const float cell = float(size); const int face = child.id.face;
  const int64_t n = int64_t(CELLS) << child.id.level, gx = int64_t(child.id.x) * CELLS - BORDER, gy = int64_t(child.id.y) * CELLS - BORDER; const int px = BORDER / 2 - OUT / 2 + qx * CELLS / 2, py = BORDER / 2 - OUT / 2 + qy * CELLS / 2;
  static thread_local std::vector<float> wide(H * H), east(MM), north(MM), slope(MM), z(MM), edge(MM), younger(MM), u(MM), v(MM), deep(AREA); static thread_local std::vector<int32_t> in(MM); static thread_local std::vector<Lobe> now, next; static thread_local std::vector<int> family;
  auto bring = [&](L l, L other, float unit, float* to) { const L from = parent.has(l) ? l : other; for (int y = 0; y < H; y++) for (int x = 0; x < H; x++) wide[y * H + x] = crater::snap(float(parent.get(from, (py + y) * SIDE + px + x)), unit); crater::smooth_up(wide, to, unit); };
  const float unit = child.id.level < 10 ? 0x1p-10f : 0x1p-12f; float* bed = child.raw<float>(L::lava_bed); bring(L::lava_bed, L::ground, unit, bed); bring(L::lava_age, L::surface_age, 0x1p-11f, deep.data());
  std::fill(z.begin(), z.end(), 0.f); std::fill(younger.begin(), younger.end(), 0.f);
  const float *le = child.raw<float>(L::lava_e), *ln = child.raw<float>(L::lava_n);
  if (cell * FINEST < 5600) {
    std::fill(edge.begin(), edge.end(), 1.f); std::vector<V3> at(MM), along(MM); double tx[M], ty[M]; for (int i = 0; i < M; i++) tx[i] = std::tan(0.78539816339744830962 * ((2 * (gx + i) + 1) / double(n) - 1)), ty[i] = std::tan(0.78539816339744830962 * ((2 * (gy + i) + 1) / double(n) - 1));
    for (int y = 0; y < M; y++) for (int x = 0; x < M; x++) { int i = y * M + x, k = std::min(y, SIDE - 1) * SIDE + std::min(x, SIDE - 1);
      V3 p = cw::unit(FACE_N[face] + FACE_U[face] * tx[x] + FACE_V[face] * ty[y]), e = Grid::east(p), d = e * double(le[k]) + cross(p, e) * double(ln[k]); double steep = length(d); at[i] = p; along[i] = steep > 1e-12 ? d * (1 / steep) : e; slope[i] = float(steep); }
    // The flows: 700 m to 5.6 km wide. Their sources lie on a net over the whole planet.
    const int64_t nb = std::llround(radius * 1.5707963267948966 / BUCKET); const double per = double(nb) / double(n), pad = 1.45 * (REACH + 8e3) / BUCKET;
    const int64_t bx0 = int64_t(std::floor(gx * per - pad)), by0 = int64_t(std::floor(gy * per - pad)), bx1 = int64_t(std::floor((gx + M) * per + pad)), by1 = int64_t(std::floor((gy + M) * per + pad)), bw = bx1 - bx0 + 1;
    now.assign(size_t(bw * (by1 - by0 + 1) * EACH), Lobe()); std::vector<V3> source(now.size());
    for (int64_t j = by0; j <= by1; j++) for (int64_t i = bx0; i <= bx1; i++) { Cell c = wrap(nb, {face, i, j});
      for (int k = 0; k < EACH; k++) { uint64_t id = mix(mix(mix(0x1a7a + uint64_t(c.face) * EACH + k) ^ uint64_t(c.x)) ^ uint64_t(c.y) * 0x9e3779b97f4a7c15ull); Chance r{id ^ 0x5bd1e995}; double a = c.x + r(), b = c.y + r(); size_t q = size_t(((j - by0) * bw + i - bx0) * EACH + k);
        now[q] = born(id, k ? 700 * std::exp2(3 * r() * r()) : 5600, 9); if (!k) now[q].rank *= 0.2f; source[q] = direction(c.face, 2 * a / nb - 1, 2 * b / nb - 1); } }
    std::vector<std::pair<const Lobe*, int>> over; auto order = [](const auto& a, const auto& b) { return older(a.first, b.first); };
    Layer f; Place p; float sl[BB]; int32_t mine[BB];
    for (int by = 0; by < M; by += B) for (int bx = 0; bx < M; bx += B) {
      auto cell_of = [&](int i) { return (by + i / B) * M + bx + i % B; }; const V3 middle = at[cell_of(BB / 2 + B / 2)]; V3 mean{0, 0, 0}; double far = 0, turn = 0;
      for (int i = 0; i < BB; i++) mean = mean + along[cell_of(i)], sl[i] = slope[cell_of(i)], mine[i] = 1;
      mean = cw::unit(mean + Grid::east(middle) * 1e-9); for (int i = 0; i < BB; i++) far = std::max(far, length(at[cell_of(i)] - middle) * radius), turn = std::max(turn, length(along[cell_of(i)] - mean));
      over.clear(); const double reach = (REACH + 8e3 + far) * 1.45 / BUCKET, mx = (gx + bx + B / 2) * per, my = (gy + by + B / 2) * per;
      for (int64_t y = std::max(by0, int64_t(my - reach) - 1); y <= std::min(by1, int64_t(my + reach)); y++) for (int64_t x = std::max(bx0, int64_t(mx - reach) - 1); x <= std::min(bx1, int64_t(mx + reach)); x++) for (int k = 0; k < EACH; k++) {
        const size_t q = size_t(((y - by0) * bw + x - bx0) * EACH + k); const Lobe& l = now[q]; if (l.wide < FINEST * cell) continue;
        V3 d = (middle - source[q]) * radius; double away = length(d), slack = far + away * turn + 1.5 * l.wide + cell, a = dot(d, mean); if (away > l.len + slack || a < -slack || a > l.len + slack || away * away - a * a > slack * slack) continue;
        over.push_back({&l, int(q)}); }
      std::sort(over.begin(), over.end(), order); over.erase(std::unique(over.begin(), over.end(), [](const auto& a, const auto& b) { return a.first->id == b.first->id; }), over.end());
      std::fill_n(f.z, BB, 0.f); std::fill_n(f.q, BB, 0.f); std::fill_n(f.in, BB, -1);
      for (auto [l, q] : over) { for (int i = 0; i < BB; i++) { int k = cell_of(i); V3 d = (at[k] - source[size_t(q)]) * radius; p.u[i] = float(dot(d, along[k])); p.v[i] = float(dot(d, cross(at[k], along[k]))); } lay(*l, q, p, sl, mine, cell, BB, f); }
      for (int i = 0; i < BB; i++) { int k = cell_of(i); z[k] = f.z[i]; edge[k] = f.q[i]; in[k] = f.in[i]; u[k] = f.u[i]; v[k] = f.v[i]; if (f.in[i] >= 0) younger[k] = 3.5f * now[size_t(f.in[i])].rank - 1; }
    }
    // The lobes of the flows, and theirs again.
    for (int depth = 1; depth < 12; depth++) {
      static thread_local std::vector<Family> all; all.clear(); family.assign(now.size(), -1); next.clear();
      for (int i = 0; i < MM; i++) if (in[i] >= 0) { int& k = family[size_t(in[i])]; const Lobe& l = now[size_t(in[i])]; if (k == -1) { if (l.wide / SMALLER * 0.65f < FINEST * cell) k = -2; else k = int(all.size()), all.emplace_back(l, l.wide / SMALLER); }
        if (k < 0) in[i] = -1; else { Family& w = all[size_t(k)]; w.u0 = std::min(w.u0, u[i]); w.u1 = std::max(w.u1, u[i]); w.v0 = std::min(w.v0, v[i]); w.v1 = std::max(w.v1, v[i]); in[i] = k; } }
      if (all.empty()) break;
      size_t count = 0; for (Family& w : all) { w.i0 = w.low_i(w.u0); w.i1 = w.high_i(w.u1); w.j0 = w.low_j(w.v0); w.j1 = w.high_j(w.v1); w.first = int(count); count += size_t((w.i1 - w.i0 + 1) * (w.j1 - w.j0 + 1)) + 1; }
      next.assign(count, Lobe()); for (Family& w : all) { Lobe& rest = next[size_t(w.first)]; rest = w.parent; rest.id = mix(w.parent.id ^ 0xf100f); rest.wide = w.wide; rest.len = 1e30f; }  // between the lobes the older lava goes on
      const int b = all[0].wide < 32 * cell ? B / 2 : B, cells = b * b;  // small blocks for small lobes
      for (int by = 0; by < M; by += b) for (int bx = 0; bx < M; bx += b) {
        auto cell_of = [&](int i) { return (by + i / b) * M + bx + i % b; }; int who[BB], groups[BB], count = 0; Place here;
        for (int i = 0; i < cells; i++) { int k = cell_of(i); here.u[i] = u[k]; here.v[i] = v[k]; sl[i] = slope[k]; who[i] = in[k]; f.z[i] = 0; f.q[i] = 1; f.in[i] = -1; f.u[i] = u[k]; f.v[i] = v[k]; if (who[i] >= 0 && std::find(groups, groups + count, who[i]) == groups + count) groups[count++] = who[i]; }
        for (int g = 0; g < count; g++) { const Family& w = all[size_t(groups[g])]; float u0 = 1e30f, u1 = -1e30f, v0 = 1e30f, v1 = -1e30f;
          for (int i = 0; i < cells; i++) if ((mine[i] = who[i] == groups[g])) u0 = std::min(u0, here.u[i]), u1 = std::max(u1, here.u[i]), v0 = std::min(v0, here.v[i]), v1 = std::max(v1, here.v[i]), f.in[i] = w.first;
          const float uc = (u0 + u1) / 2, vc = (v0 + v1) / 2, hu = (u1 - u0) / 2, hv = (v1 - v0) / 2; over.clear();
          for (int64_t j = w.low_j(v0); j <= w.high_j(v1); j++) for (int64_t i = w.low_i(u0); i <= w.high_i(u1); i++) { const size_t q = size_t(w.first + 1 + (j - w.j0) * (w.i1 - w.i0 + 1) + i - w.i0); Lobe& l = next[q]; if (!l.id) w.make(i, j, l);
            const float du = uc - l.u0, dv = vc - l.v0, a = du * l.c + dv * l.s, c = dv * l.c - du * l.s; const float ra = hu * std::fabs(l.c) + hv * std::fabs(l.s) + cell, rc = hu * std::fabs(l.s) + hv * std::fabs(l.c) + cell; if (a < -ra - 0.3f * l.wide || a > l.len + ra + 0.3f * l.wide || c < l.left - rc || c > l.right + rc) continue;
            over.push_back({&l, int(q)}); }
          std::sort(over.begin(), over.end(), order);
          for (auto [l, q] : over) {
#pragma omp simd
            for (int i = 0; i < cells; i++) { float du = here.u[i] - l->u0, dv = here.v[i] - l->v0; p.u[i] = du * l->c + dv * l->s; p.v[i] = dv * l->c - du * l->s; }
            lay(*l, q, p, sl, mine, cell, cells, f); }
          const float mean = usual(w.wide), share = grown(w.wide * 0.65f, cell); for (int i = 0; i < cells; i++) if (mine[i]) f.z[i] = (f.z[i] - mean) * share;
        }
        for (int i = 0; i < cells; i++) { int k = cell_of(i); z[k] += f.z[i] * edge[k]; edge[k] *= f.q[i]; u[k] = f.u[i]; v[k] = f.v[i]; in[k] = f.in[i]; }
      }
      now.swap(next);
    }
  }
  float* ground = child.raw<float>(L::ground); uint16_t* clock = child.raw<uint16_t>(L::lava_age); uint8_t* age = child.raw<uint8_t>(L::surface_age); const float share = grown(1500, cell), mean = share * usual(1500);
  for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) { int i = y * SIDE + x, k = y * M + x;
    ground[i] = bed[i] + crater::snap((share * z[k] - mean) * std::clamp(0.012f / (slope[k] + 0.004f), 0.35f, 1.6f), unit);  // thinner where it is steep
    clock[i] = uint16_t(std::clamp(deep[i], 0.f, 31.f) * 2048 + 0.5f); age[i] = uint8_t(std::clamp(deep[i] - share * younger[k], 0.f, 31.f) * 8 + 0.5f); }  // log2 of years: the newest flow of a place is much younger than its oldest
}
}  // namespace cw
