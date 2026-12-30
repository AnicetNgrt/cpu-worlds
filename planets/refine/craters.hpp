// Craters too small for the stored tiles of Cinder, made on demand from the impact list. Rules: rules/cinder.md.
#pragma once
#include "../simulate/impacts.hpp"
#include "../state/tile.hpp"
namespace cw {
inline constexpr int STORED_CRATERS = 12;  // craters from 2^12 m on are in the stored tiles, with peaks, terraces and floors
// A window of cells of one face, at most 1024 wide. height in metres. since = log2 of u since the stored ground formed; comes back with
// the small craters in it.
struct Ground { int face; int64_t n, x, y; int w, h; float *height, *since; };

namespace crater {
// All impacts that reach the window, of width 2^size to 2^(size+1) m.
inline void gather(const Ground& g, int size, std::vector<Impact>& list) {
  const ImpactLaws& laws = ImpactLaws::get(); const double cell = RADIUS[CINDER] * 1.5707963267948966 / double(g.n);
  const int64_t nb = laws.buckets(size); const double per = double(nb) / double(g.n), pad = ImpactLaws::REACH * std::ldexp(1.0, size) / (0.7 * cell); std::vector<std::array<int64_t, 3>> seen;
  for (int64_t by = int64_t(std::floor((g.y - pad) * per)); by <= int64_t(std::floor((g.y + g.h + pad) * per)); by++)
    for (int64_t bx = int64_t(std::floor((g.x - pad) * per)); bx <= int64_t(std::floor((g.x + g.w + pad) * per)); bx++) {
      bool ox = bx < 0 || bx >= nb, oy = by < 0 || by >= nb; if (ox && oy) continue;
      Cell b = wrap(nb, {g.face, bx, by});
      if (ox || oy) { std::array<int64_t, 3> key{b.face, b.x, b.y}; if (std::find(seen.begin(), seen.end(), key) != seen.end()) continue; seen.push_back(key); }
      laws.bucket(size, b.face, b.x, b.y, [&](const Impact& i) { list.push_back(i); });
    }
}
}  // namespace crater

// Adds craters from 2^small to 2^(large+1) m wide.
inline void add_craters(Ground& g, int small, int large) {
  constexpr float STEPS = ImpactLaws::STEPS, END = ImpactLaws::WIDTH - 2;
  const ImpactLaws& laws = ImpactLaws::get(); const double cell = RADIUS[CINDER] * 1.5707963267948966 / double(g.n); const size_t area = size_t(g.w) * g.h;
  std::vector<Impact> list; for (int size = small; size < STORED_CRATERS; size++) crater::gather(g, size, list);
  std::sort(list.begin(), list.end(), [](const Impact& a, const Impact& b) { return a.u != b.u ? a.u > b.u : a.id < b.id; });  // oldest first
  std::vector<float> layer(area * (large - small + 1));  // heights by size: a crater wipes out what is smaller than itself, not the hills it stands on
  std::vector<float> host(g.since, g.since + area), sharp(area);  // where the stored ground changes age over some distance, craters fade over that distance
  for (int y = 0; y < g.h; y++) for (int x = 0; x < g.w; x++) {
    int l = std::max(x - 1, 0), r = std::min(x + 1, g.w - 1), b = std::max(y - 1, 0), t = std::min(y + 1, g.h - 1);
    float dx = host[size_t(y) * g.w + r] - host[size_t(y) * g.w + l], dy = host[size_t(t) * g.w + x] - host[size_t(b) * g.w + x]; sharp[size_t(y) * g.w + x] = float(2 * cell) / (std::sqrt(dx * dx + dy * dy) + 1e-6f);
  }
  ImpactLaws::Profile p;
  for (const Impact& i : list) {
    double up = dot(i.at, FACE_N[g.face]); if (up < 0.1) continue;
    double ta = dot(i.at, FACE_U[g.face]) / up, tb = dot(i.at, FACE_V[g.face]) / up, cx = (std::atan(ta) * 1.27323954473516268615 + 1) * g.n / 2, cy = (std::atan(tb) * 1.27323954473516268615 + 1) * g.n / 2;
    double r = i.d / 2, da = cell * (1 + ta * ta), db = cell * (1 + tb * tb), rho = 1 + ta * ta + tb * tb;  // metres per cell on the curved face
    double E = da * da * (1 + tb * tb) / (rho * rho), G = db * db * (1 + ta * ta) / (rho * rho), F = -da * db * ta * tb / (rho * rho), det = E * G - F * F;
    const double old = laws.wear(i.d) * i.u / (r * r), soft = 0.7 + 2 * std::sqrt(old), edge = 1.2 + soft / 2;  // it covers all inside, half at 1.2 radii; an old edge is worn wide
    const float e = float(E), f = float(2 * F), gg = float(G), scale = float(STEPS / r), age = std::log2(std::max(i.u, 1e-12f)), rim = float(edge * STEPS), slope = float(1 / (soft * STEPS));
    auto rows = [&](double far, auto&& line) {  // calls line(y, first x, last x, dy) for the part of the window closer than `far` metres
      double hx = far * std::sqrt(G / det), hy = far * std::sqrt(E / det);
      int x0 = int(std::clamp(std::ceil(cx - hx - 0.5 - g.x), 0.0, double(g.w))), x1 = int(std::clamp(std::floor(cx + hx - 0.5 - g.x), -1.0, g.w - 1.0)), y0 = int(std::clamp(std::ceil(cy - hy - 0.5 - g.y), 0.0, double(g.h))), y1 = int(std::clamp(std::floor(cy + hy - 0.5 - g.y), -1.0, g.h - 1.0));
      if (x0 <= x1) for (int y = y0; y <= y1; y++) line(y, x0, x1, float(g.y + y + 0.5 - cy));
    };
    const double left = g.x + 0.5 - cx; const int size = std::ilogb(i.d);
    rows(edge * r, [&](int y, int x0, int x1, float dy) {
      float* since = g.since + size_t(y) * g.w; float keep[1024];
#pragma omp simd
      for (int x = x0; x <= x1; x++) {
        float dx = float(left + x), s = std::sqrt(std::max(0.f, e * dx * dx + f * dx * dy + gg * dy * dy)) * scale, c = std::clamp((rim - s) * slope, 0.f, 1.f); c *= c * (3 - 2 * c);
        keep[x] = 1 - c; since[x] -= std::max(0.f, since[x] - age) * c;
      }
      for (int k = small; k <= std::min(size, large); k++) {
        float* h = &layer[(k - small) * area + size_t(y) * g.w];
#pragma omp simd
        for (int x = x0; x <= x1; x++) h[x] *= keep[x];
      }
    });
    if (size > large) continue;
    laws.worn(old + cell * cell / 24 / (r * r), p); const float *prof = p.data(), tall = float(r * i.depth), per_r = float(1 / r);
    rows(ImpactLaws::REACH * r, [&](int y, int x0, int x1, float dy) {
      float* h = &layer[(size - small) * area + size_t(y) * g.w]; const float *born = &host[size_t(y) * g.w], *fade = &sharp[size_t(y) * g.w];
#pragma omp simd
      for (int x = x0; x <= x1; x++) {
        float dx = float(left + x), s = std::min(std::sqrt(std::max(0.f, e * dx * dx + f * dx * dy + gg * dy * dy)) * scale, END); int j = int(s);
        h[x] += (prof[j] + (prof[j + 1] - prof[j]) * (s - float(j))) * tall * std::clamp((born[x] - age) * std::min(16.f, fade[x] * per_r), 0.f, 1.f);
      }
    });
  }
  for (int k = 0; k <= large - small; k++) for (size_t i = 0; i < area; i++) g.height[i] += layer[k * area + i];
}

namespace crater {
inline constexpr int OUT = 4, W = SIDE + 2 * OUT, H = W / 2;  // the child with 4 more cells on each side, and the parent cells under it
inline float up(const float* p, int w, int x, int y) { int i = y / 2 * w + x / 2, sx = x & 1 ? 1 : -1, sy = y & 1 ? w : -w; return (9 * p[i] + 3 * (p[i + sx] + p[i + sy]) + p[i + sx + sy]) * 0.0625f; }
// Smooth child heights whose averages are exactly the parent's: average-interpolating subdivision of order 5 (Donoho 1993), along x, then y.
// Any jump left at a cell's edge would stay for ever as a straight line on the ground. This leaves none.
inline void smooth_up(const std::vector<float>& p, float* child) {
  constexpr float A = 22.f / 128, B = 3.f / 128; std::vector<float> t(H * SIDE);
  for (int y = 0; y < H; y++) for (int x = 0; x < SIDE / 2; x++) {
    const float* c = &p[y * H + x + OUT / 2]; float d = A * (c[1] - c[-1]) - B * (c[2] - c[-2]); t[y * SIDE + 2 * x] = c[0] - d; t[y * SIDE + 2 * x + 1] = c[0] + d;
  }
  for (int y = 0; y < SIDE / 2; y++) for (int x = 0; x < SIDE; x++) {
    const float* c = &t[(y + OUT / 2) * SIDE + x]; float d = A * (c[SIDE] - c[-SIDE]) - B * (c[2 * SIDE] - c[-2 * SIDE]); child[2 * y * SIDE + x] = c[0] - d; child[(2 * y + 1) * SIDE + x] = c[0] + d;
  }
}
}  // namespace crater

// The step inside refine() on Cinder.
inline void craters(const Tile& parent, int qx, int qy, Tile& child) {
  using namespace crater;
  const double cell = child.id.cell_size(); const int64_t n = int64_t(CELLS) << child.id.level;
  const int large = std::min(STORED_CRATERS - 1, int(std::floor(std::log2(64 * cell)))), small = std::max(ImpactLaws::FIRST, int(std::floor(std::log2(cell))) - 1);
  constexpr int M = W + 2;  // one cell more on each side, for the slopes of `since`
  std::vector<float> height(M * M), since(M * M), clock((H + 2) * (H + 2)), below(H * H);
  const int px = BORDER / 2 - OUT / 2 - 1 + qx * CELLS / 2, py = BORDER / 2 - OUT / 2 - 1 + qy * CELLS / 2;  // parent cell of clock[0], border included
  for (int y = 0; y < H + 2; y++) for (int x = 0; x < H + 2; x++) clock[y * (H + 2) + x] = float(parent.get(L::impacts, (py + y) * SIDE + px + x));
  for (int y = 0; y < M; y++) for (int x = 0; x < M; x++) since[y * M + x] = up(clock.data(), H + 2, x + 1, y + 1);
  Ground g{child.id.face, n, int64_t(child.id.x) * CELLS - BORDER - OUT - 1, int64_t(child.id.y) * CELLS - BORDER - OUT - 1, M, M, height.data(), since.data()};
  auto keep = [&](L l, auto value) { for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) child.set(l, y * SIDE + x, value(since[(y + OUT + 1) * M + x + OUT + 1])); };
  add_craters(g, small, large);
  keep(L::surface_age, [](float s) { return years_of(s); });
  // The parent holds these craters blurred. Take them out of it, bring the rest down smoothly, and put them in sharp.
  const float* wide = parent.raw<float>(L::ground); float* ground = child.raw<float>(L::ground);
  for (int y = 0; y < H; y++) for (int x = 0; x < H; x++) { int i = (2 * y + 1) * M + 2 * x + 1; below[y * H + x] = wide[(py + 1 + y) * SIDE + px + 1 + x] - (height[i] + height[i + 1] + height[i + M] + height[i + M + 1]) * 0.25f; }
  smooth_up(below, ground);
  for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) ground[y * SIDE + x] += height[(y + OUT + 1) * M + x + OUT + 1];
}
}  // namespace cw
