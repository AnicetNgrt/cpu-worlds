// Craters too small for the stored tiles of Cinder, made on demand from the impact list. Rules: rules/cinder.md.
#pragma once
#include "../simulate/impacts.hpp"
#include "../state/tile.hpp"
#include "../state/world.hpp"
namespace cw {
inline constexpr int STORED_CRATERS = 12;  // craters from 2^12 m on are in the stored tiles, with peaks, terraces and floors
// A window of cells of one face, at most 1024 wide. height in metres; since = log2 of u since the stored ground formed; dust_age = log2 of
// years since the top dust was fresh, large craters in it before, all after; rocky = 0-1, share of blocks from a young crater; solid = 1 on a block.
struct Ground { int face; int64_t n, x, y; int w, h; float *height, *since, *dust_age, *rocky, *solid; };
// Depth of the dust and rubble that small impacts made: 5 m on lava of 3.5 thousand million years, 16 m in old highlands (McKay 1991).
inline float rubble(float since) { return 5 * std::exp2(0.3f * (since + 7.7f)); }
// What lies on top. The middle grain of old dust is 0.06 mm (Apollo samples); blanket of a young crater is coarse.
inline float grain_of(float rocky) { return -4 + 6 * rocky; }  // log2 mm
inline float loose_of(float since, float rocky, float solid) { return rubble(since) * (1 - 0.6f * rocky) * (1 - solid); }

namespace crater {
// All impacts that reach the window, of width 2^size to 2^(size+1) m.
inline void gather(const Ground& g, int size, std::vector<Impact>& list, double radii = ImpactLaws::REACH) {
  const ImpactLaws& laws = ImpactLaws::get(); const double cell = RADIUS[CINDER] * 1.5707963267948966 / double(g.n);
  const int64_t nb = laws.buckets(size); const double per = double(nb) / double(g.n), pad = radii * std::ldexp(1.0, size) / (0.7 * cell); std::vector<std::array<int64_t, 3>> seen;
  const bool edge = g.x < pad || g.y < pad || g.x + g.w + pad > double(g.n) || g.y + g.h + pad > double(g.n); const int64_t more = edge ? int64_t(2 * pad * per) + 1 : 0;  // beyond a cube edge the rows bend away
  const int64_t x0 = int64_t(std::floor((g.x - pad) * per)), x1 = int64_t(std::floor((g.x + g.w + pad) * per)), y0 = int64_t(std::floor((g.y - pad) * per)), y1 = int64_t(std::floor((g.y + g.h + pad) * per));
  for (int64_t by = y0 - more; by <= y1 + more; by++)
    for (int64_t bx = x0 - more; bx <= x1 + more; bx++) {
      bool ox = bx < 0 || bx >= nb, oy = by < 0 || by >= nb; if ((ox && oy) || (!ox && !oy && (bx < x0 || bx > x1 || by < y0 || by > y1))) continue;
      Cell b = wrap(nb, {g.face, bx, by});
      if (ox || oy) { std::array<int64_t, 3> key{b.face, b.x, b.y}; if (std::find(seen.begin(), seen.end(), key) != seen.end()) continue; seen.push_back(key); }
      laws.bucket(size, b.face, b.x, b.y, [&](const Impact& i) { if (i.d > 0.7 * cell) list.push_back(i); });  // the hole and the rim of a smaller one cancel out
    }
}
// Rock thrown out by a crater over 16 km wide lands in clumps and digs clusters and chains of its own, from 1.7 to 7 radii away. The largest are
// 0.05 D wide (Singer 2020: 4 to 6%); each half size is eight times as many, down to an eighth. Which directions get more is chance, set by the first cracks in the rock.
// Calls made(crater) for those from `small` to `large` m wide that land closer than `half` m to `at`.
template <class F> void thrown(const Impact& p, V3 at, double half, double small, double large, F&& made) {
  constexpr int RINGS = 9, TURNS = 72; constexpr double PI = 3.14159265358979323846; const ImpactLaws& laws = ImpactLaws::get();
  const V3 c = p.at(), e = Grid::east(c), n = Grid::north(c); const double r = p.d / 2, radius = RADIUS[CINDER], most = 0.05 * p.d; if (most < small || most / 8 > large || length(at - c) * radius > 7.2 * r + half) return;
  auto place = [&](double s, double a) { double q = s * r / radius; return unit(c * std::cos(q) + (e * std::cos(a) + n * std::sin(a)) * std::sin(q)); };
  for (int ring = 0; ring < RINGS; ring++) for (int turn = 0; turn < TURNS; turn++) {
    uint64_t h = mix(mix(p.id ^ uint64_t(ring * TURNS + turn + 1) * 0x9e3779b97f4a7c15ull)); auto chance = [&] { h += 0x9e3779b97f4a7c15ull; return double(mix(h) >> 11) * 0x1p-53; };
    const double low = 1.7 * std::exp(ring * 0.155), away = low * (1 + 0.16 * chance()), angle = 2 * PI * (turn + chance()) / TURNS; if (length(place(away, angle) - at) * radius > 0.4 * low * r + half) continue;
    const double mean = 59 * std::pow(chance(), 4.0) * std::exp(-0.35 * ring);  // most patches are poor, a few are crowded; 2,800 in all, 5 of them of the largest size
    for (double t = -std::log(1 - chance()); t < mean; t -= std::log(1 - chance())) {
      double d = most / 8 / std::cbrt(1 - chance() * (1 - 1 / 512.0)), along = 0.13 * (chance() + chance() - 1), side = 0.035 * (chance() + chance() - 1); uint64_t id = mix(h); if (d < small || d >= large) continue;
      double worn = laws.hold(d) * laws.wear(d) * p.u * 4 / (d * d); FacePoint f = locate(place(away * (1 + along), angle + side)); const double q = PI / 4;
      made(Impact{f.face, f.a, f.b, std::tan(q * f.a), std::tan(q * f.b), float(d), p.u * (1 - 0x1p-20f), float(worn), 0.55f, id});
    }
  }
}
inline void gather_thrown(const Ground& g, double cell, std::vector<Impact>& list) {
  std::vector<Impact> parents; for (int size = 14; size < ImpactLaws::LAST; size++) gather(g, size, parents, 7);
  const V3 at = cell_direction(g.n, {g.face, g.x + g.w / 2, g.y + g.h / 2});
  for (const Impact& p : parents) thrown(p, at, 0.75 * cell * std::max(g.w, g.h), 0.7 * cell, std::ldexp(1.0, STORED_CRATERS), [&](const Impact& i) { if (i.worn < ImpactLaws::GONE) list.push_back(i); });
}

// A young crater that dug through the rubble into rock, and threw blocks. Half are gone after 60 million years, nearly all after 300 (Basilevsky 2013).
struct Quarry { double cx, cy, E, F, G, r; float left; };  // left: share of its blocks not yet worn away
inline constexpr float BLOCKS_HALF = 5e-5f;  // u
// Blocks are there when the hole reached through the rubble into rock (a hole is a tenth to a fifth as deep as wide); x: distance in radii.
inline float blocks_at(float x, float d, float since) { return std::clamp(d / (10 * rubble(since)) - 1, 0.f, 1.f) * (x < 1 ? 0.35f + 0.65f * x * x : 1 / (x * x * x)) * std::min(1.f, 4 - std::min(x, 4.f)); }

// Single blocks, 0.25 to 16 m: broken along flat faces, half sunk. The largest is 0.25 D^(2/3) m (Moore 1971), and each size covers the same area.
inline void add_blocks(Ground& g, const std::vector<Quarry>& from) {
  const float* since = g.since; std::vector<float> top(size_t(g.w) * g.h);  // blocks that touch do not pile up
  const double cell = RADIUS[CINDER] * 1.5707963267948966 / double(g.n);
  for (int size = std::max(-2, int(std::ceil(std::log2(0.4 * cell)))); size <= 3 && !from.empty(); size++) {
    const double small = std::ldexp(1.0, size); const int64_t nb = int64_t(RADIUS[CINDER] * 1.5707963267948966 / (16 * small)); const double per = double(nb) / double(g.n), pad = 2 * small / cell;
    for (int64_t by = std::max(int64_t(0), int64_t(std::floor((g.y - pad) * per))); by <= std::min(nb - 1, int64_t((g.y + g.h + pad) * per)); by++)
      for (int64_t bx = std::max(int64_t(0), int64_t(std::floor((g.x - pad) * per))); bx <= std::min(nb - 1, int64_t((g.x + g.w + pad) * per)); bx++) {
        uint64_t h = mix(mix(mix(0xB10C5 + uint64_t(size + 8) * 8 + uint64_t(g.face)) ^ uint64_t(bx)) ^ uint64_t(by) * 0x9e3779b97f4a7c15ull);
        auto chance = [&] { h += 0x9e3779b97f4a7c15ull; return float(mix(h) >> 40) * 0x1p-24f; };
        for (int k = 0; k < 6; k++) {
          double x = (bx + chance()) / per, y = (by + chance()) / per; float need = chance(), a = float(small) * std::exp2(chance()) / 2, here = 0; uint64_t shape = mix(h);
          const float age = since[size_t(std::clamp(int64_t(y) - g.y, int64_t(0), int64_t(g.h - 1))) * g.w + size_t(std::clamp(int64_t(x) - g.x, int64_t(0), int64_t(g.w - 1)))];
          for (const Quarry& q : from) {
            double dx = x - q.cx, dy = y - q.cy, r = std::sqrt(q.E * dx * dx + q.F * dx * dy + q.G * dy * dy) / q.r;
            if (r < 4 && 2 * a < 0.25 * std::pow(2 * q.r, 0.667)) here = std::max(here, q.left * blocks_at(float(r), float(2 * q.r), age));
          }
          if (need >= here) continue;
          h = shape; float nx[7], ny[7], nd[7], phase = chance();  // faces: z < nd - nx x - ny y, in half widths
          for (int f = 0; f < 7; f++) { float tilt = f ? 0.9f + 0.45f * chance() : 0.35f * chance(), turn = 6.2832f * (phase + (f + 0.6f * chance()) / 6), far = f ? 0.75f + 0.25f * chance() : 0.5f + 0.4f * chance(), c = 1 / std::cos(tilt); nx[f] = std::cos(turn) * std::sin(tilt) * c, ny[f] = std::sin(turn) * std::sin(tilt) * c, nd[f] = far * c; }
          const float sunk = 0.2f + 0.45f * chance(), unit = float(cell / a); const int fine = unit > 1.2f ? 4 : unit > 0.3f ? 2 : 1, reach = int(1.5 / unit) + 1, ix = int(std::floor(x - g.x)), iy = int(std::floor(y - g.y));
          for (int v = std::max(0, iy - reach); v <= std::min(g.h - 1, iy + reach); v++) for (int u = std::max(0, ix - reach); u <= std::min(g.w - 1, ix + reach); u++) {
            float sum = 0; int hit = 0;  // the average over the cell, from fine points when the block is small
            for (int k = 0; k < fine * fine; k++) {
              float px = float(g.x + u + (k % fine + 0.5) / fine - x) * unit, py = float(g.y + v + (k / fine + 0.5) / fine - y) * unit, z = 9; for (int f = 0; f < 7; f++) z = std::min(z, nd[f] - nx[f] * px - ny[f] * py);
              if (z > sunk) sum += z - sunk, hit++;
            }
            if (hit) { size_t i = size_t(v) * g.w + u; float share = 1.f / float(fine * fine); top[i] = std::max(top[i], sum * share * a); g.solid[i] = std::max(g.solid[i], float(hit) * share); }
          }
        }
      }
  }
  if (!from.empty()) for (size_t i = 0; i < top.size(); i++) g.height[i] += top[i];
}
}  // namespace crater

// Adds craters from 2^small to 2^(large+1) m wide. own: from this size on also those of single impacts, not only of thrown rock.
inline void add_craters(Ground& g, int small, int large, int own) {
  constexpr float STEPS = ImpactLaws::STEPS, END = ImpactLaws::WIDTH - 2;
  const ImpactLaws& laws = ImpactLaws::get(); const double cell = RADIUS[CINDER] * 1.5707963267948966 / double(g.n); const size_t area = size_t(g.w) * g.h;
  std::vector<Impact> list; for (int size = own; size < STORED_CRATERS; size++) crater::gather(g, size, list);
  crater::gather_thrown(g, cell, list);
  std::sort(list.begin(), list.end(), [](const Impact& a, const Impact& b) { return a.u != b.u ? a.u > b.u : a.id < b.id; });  // oldest first
  std::vector<float> layer(area * (large - small + 1));  // heights by size: a crater wipes out what is smaller than itself, not the hills it stands on
  std::vector<float> host(g.since, g.since + area), sharp(area);  // where the stored ground changes age over some distance, craters fade over that distance
  for (int y = 0; y < g.h; y++) for (int x = 0; x < g.w; x++) {
    int l = std::max(x - 1, 0), r = std::min(x + 1, g.w - 1), b = std::max(y - 1, 0), t = std::min(y + 1, g.h - 1);
    float dx = host[size_t(y) * g.w + r] - host[size_t(y) * g.w + l], dy = host[size_t(t) * g.w + x] - host[size_t(b) * g.w + x]; sharp[size_t(y) * g.w + x] = float(2 * cell) / (std::sqrt(dx * dx + dy * dy) + 1e-6f);
  }
  std::vector<crater::Quarry> quarries;
  ImpactLaws::Profile p;
  for (const Impact& i : list) {
    double ta = i.ta, tb = i.tb, a = i.a, b = i.b;
    if (i.face != g.face) {  // seen from this face, beyond its edge
      V3 at = i.at(); double up = dot(at, FACE_N[g.face]); if (up < 0.1) continue;
      ta = dot(at, FACE_U[g.face]) / up, tb = dot(at, FACE_V[g.face]) / up, a = std::atan(ta) * 1.27323954473516268615, b = std::atan(tb) * 1.27323954473516268615;
    }
    const double cx = (a + 1) * g.n / 2, cy = (b + 1) * g.n / 2;
    double r = i.d / 2, da = cell * (1 + ta * ta), db = cell * (1 + tb * tb), rho = 1 + ta * ta + tb * tb;  // metres per cell on the curved face
    double E = da * da * (1 + tb * tb) / (rho * rho), G = db * db * (1 + ta * ta) / (rho * rho), F = -da * db * ta * tb / (rho * rho), det = E * G - F * F;
    const double old = i.worn, soft = 0.7 + 2 * std::sqrt(old), edge = 1.2 + soft / 2;  // it covers all inside, half at 1.2 radii; an old edge is worn wide
    const float e = float(E), f = float(2 * F), gg = float(G), scale = float(STEPS / r), age = std::log2(std::max(i.u, 1e-12f)), rim = float(edge * STEPS), slope = float(1 / (soft * STEPS));
    auto rows = [&](double far, auto&& line) {  // calls line(y, first x, last x, dy) for the part of the window closer than `far` metres
      double hx = far * std::sqrt(G / det), hy = far * std::sqrt(E / det);
      auto within = [](double at, int64_t start, int low, int high) { return int(std::clamp(int64_t(at) - start, int64_t(low), int64_t(high))); };
      int x0 = within(std::ceil(cx - hx - 0.5), g.x, 0, g.w), x1 = within(std::floor(cx + hx - 0.5), g.x, -1, g.w - 1), y0 = within(std::ceil(cy - hy - 0.5), g.y, 0, g.h), y1 = within(std::floor(cy + hy - 0.5), g.y, -1, g.h - 1);
      if (x0 <= x1) for (int y = y0; y <= y1; y++) line(y, x0, x1, float(g.y + y + 0.5 - cy));
    };
    const double middle = cx - 0.5; const int size = std::max(small, std::ilogb(i.d));  // one rounding only, or neighbours would differ in the last bit
    if (size > small) rows(edge * r, [&](int y, int x0, int x1, float dy) {
      float keep[1024], *rocky = g.rocky + size_t(y) * g.w;
#pragma omp simd
      for (int x = x0; x <= x1; x++) {
        float dx = float(double(g.x + x) - middle), s = std::sqrt(std::max(0.f, e * dx * dx + f * dx * dy + gg * dy * dy)) * scale, c = std::clamp((rim - s) * slope, 0.f, 1.f); c *= c * (3 - 2 * c);
        keep[x] = 1 - c; rocky[x] *= 1 - c;
      }
      for (int k = small; k <= std::min(size, large); k++) {
        float* h = &layer[(k - small) * area + size_t(y) * g.w];
#pragma omp simd
        for (int x = x0; x <= x1; x++) h[x] *= keep[x];
      }
    });
    // Fresh ground around a young crater is bright; a crater under 8 m only turns over old dust. Blocks come out where it reached rock.
    const float bright = i.depth < 1 ? 0 : std::clamp((i.d - 8) / 40, 0.f, 1.f), left = i.d > 50 ? std::max(0.f, std::exp2(-i.u / crater::BLOCKS_HALF) - 0.03f) : 0;
    if (bright > 0 && i.u < 8.4e-4f) {
      const float years = years_of(age); if (left > 0) quarries.push_back({cx, cy, E, 2 * F, G, r, left});
      rows(4 * r, [&](int y, int x0, int x1, float dy) {
        float *dust = g.dust_age + size_t(y) * g.w, *rocky = g.rocky + size_t(y) * g.w; const float* born = &host[size_t(y) * g.w];
        for (int x = x0; x <= x1; x++) {
          float dx = float(double(g.x + x) - middle), s = std::sqrt(std::max(0.f, e * dx * dx + f * dx * dy + gg * dy * dy)) * scale / STEPS, c = std::clamp((4 - s) / 3, 0.f, 1.f); c *= c;
          dust[x] -= std::max(0.f, dust[x] - years) * c * bright; if (left > 0) rocky[x] = std::max(rocky[x], left * crater::blocks_at(s, i.d, born[x]));
        }
      });
    }
    if (size > large) continue;
    const ImpactLaws::Worn w = laws.worn(old + cell * cell / 24 / (r * r)); const float tall = float(r * i.depth), per_r = float(1 / r);
    auto stamp = [&](auto&& bowl) {
      rows(ImpactLaws::REACH * r, [&](int y, int x0, int x1, float dy) {
        float* h = &layer[(size - small) * area + size_t(y) * g.w]; const float *born = &host[size_t(y) * g.w], *fade = &sharp[size_t(y) * g.w];
#pragma omp simd
        for (int x = x0; x <= x1; x++) {
          float dx = float(double(g.x + x) - middle), s = std::min(std::sqrt(std::max(0.f, e * dx * dx + f * dx * dy + gg * dy * dy)) * scale, END); int j = int(s);
          h[x] += bowl(j, s - float(j)) * tall * std::clamp((born[x] - age) * std::min(16.f, fade[x] * per_r), 0.f, 1.f);
        }
      });
    };
    if (r > 3 * cell) {  // many cells: blend the two rows once
      for (int j = 0; j < ImpactLaws::WIDTH; j++) p[j] = w.a[j] + (w.b[j] - w.a[j]) * w.f;
      stamp([prof = p.data()](int j, float t) { return prof[j] + (prof[j + 1] - prof[j]) * t; });
    } else stamp([w](int j, float t) { float a = w.a[j] + (w.b[j] - w.a[j]) * w.f, b = w.a[j + 1] + (w.b[j + 1] - w.a[j + 1]) * w.f; return a + (b - a) * t; });
  }
  for (int k = 0; k <= large - small; k++) for (size_t i = 0; i < area; i++) g.height[i] += layer[k * area + i];
  crater::add_blocks(g, quarries);
}

namespace crater {
inline constexpr int OUT = 4, W = SIDE + 2 * OUT, H = W / 2;  // the child with 4 more cells on each side, and the parent cells under it
inline float up(const float* p, int w, int x, int y) { int i = y / 2 * w + x / 2, sx = x & 1 ? 1 : -1, sy = y & 1 ? w : -w; return (9 * p[i] + 3 * (p[i + sx] + p[i + sy]) + p[i + sx + sy]) * 0.0625f; }
// Smooth child heights whose averages are exactly the parent's: average-interpolating subdivision of order 5 (Donoho 1993), along x, then y.
// Any jump left at a cell's edge would stay for ever as a straight line on the ground. This leaves none.
inline float snap(float v, float unit) { return std::nearbyint(v / unit) * unit; }  // heights count in whole steps, so the land is the same from any base
inline void smooth_up(const std::vector<float>& p, float* child, float unit) {
  constexpr float A = 22.f / 128, B = 3.f / 128; std::vector<float> t(H * SIDE);
  for (int y = 0; y < H; y++) for (int x = 0; x < SIDE / 2; x++) {
    const float* c = &p[y * H + x + OUT / 2]; float d = snap(A * (c[1] - c[-1]) - B * (c[2] - c[-2]), unit); t[y * SIDE + 2 * x] = c[0] - d; t[y * SIDE + 2 * x + 1] = c[0] + d;
  }
  for (int y = 0; y < SIDE / 2; y++) for (int x = 0; x < SIDE; x++) {
    const float* c = &t[(y + OUT / 2) * SIDE + x]; float d = snap(A * (c[SIDE] - c[-SIDE]) - B * (c[2 * SIDE] - c[-2 * SIDE]), unit); child[2 * y * SIDE + x] = c[0] - d; child[(2 * y + 1) * SIDE + x] = c[0] + d;
  }
}
}  // namespace crater

// The step inside refine() on Cinder. It makes these layers itself.
inline bool made_here(L l) { return l == L::ground || l == L::surface_age || l == L::grain || l == L::loose; }
inline void craters(const Tile& parent, int qx, int qy, Tile& child) {
  using namespace crater;
  const double cell = child.id.cell_size(); const int64_t n = int64_t(CELLS) << child.id.level;
  const int large = std::min(STORED_CRATERS - 1, int(std::floor(std::log2(64 * cell)))), small = std::max(ImpactLaws::FIRST, int(std::floor(std::log2(cell))) - 1);
  constexpr int M = W + 2;  // one cell more on each side, for the slopes of `since`
  std::vector<float> height(M * M), since(M * M), dust_age(M * M), rocky(M * M), solid(M * M), clock((H + 2) * (H + 2)), below(H * H);
  const int px = BORDER / 2 - OUT / 2 - 1 + qx * CELLS / 2, py = BORDER / 2 - OUT / 2 - 1 + qy * CELLS / 2;  // parent cell of clock[0], border included
  auto bring = [&](const auto* from, float scale, float offset, std::vector<float>& to) {
    for (int y = 0; y < H + 2; y++) for (int x = 0; x < H + 2; x++) clock[y * (H + 2) + x] = from[(py + y) * SIDE + px + x] * scale + offset;
    for (int y = 0; y < M; y++) for (int x = 0; x < M; x++) to[y * M + x] = up(clock.data(), H + 2, x + 1, y + 1);
  };
  bring(parent.raw<uint16_t>(L::impacts), 0.0005f, -32, since); bring(parent.raw<uint8_t>(L::dust_age), 0.125f, 0, dust_age);
  Ground g{child.id.face, n, int64_t(child.id.x) * CELLS - BORDER - OUT - 1, int64_t(child.id.y) * CELLS - BORDER - OUT - 1, M, M, height.data(), since.data(), dust_age.data(), rocky.data(), solid.data()};
  add_craters(g, small, large, small);
  uint8_t *age = child.raw<uint8_t>(L::surface_age), *grain = child.raw<uint8_t>(L::grain); float* loose = child.raw<float>(L::loose);
  for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
    int i = (y + OUT + 1) * M + x + OUT + 1, c = y * SIDE + x;
    age[c] = uint8_t(dust_age[i] * 8 + 0.5f); grain[c] = uint8_t((grain_of(rocky[i]) + 14) * 12.8f + 0.5f); loose[c] = loose_of(since[i], rocky[i], solid[i]);
  }
  // The parent holds these craters blurred. Take them out of it, bring the rest down smoothly, and put them in sharp.
  const float* wide = parent.raw<float>(L::ground); float* ground = child.raw<float>(L::ground); const float unit = child.id.level < 10 ? 0x1p-10f : 0x1p-12f;
  for (int y = 0; y < H; y++) for (int x = 0; x < H; x++) { int i = (2 * y + 1) * M + 2 * x + 1; below[y * H + x] = snap(wide[(py + 1 + y) * SIDE + px + 1 + x], unit) - snap((height[i] + height[i + 1] + height[i + M] + height[i + M + 1]) * 0.25f, unit); }
  smooth_up(below, ground, unit);
  for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) ground[y * SIDE + x] += snap(height[(y + OUT + 1) * M + x + OUT + 1], unit);
}
}  // namespace cw
