// One tile to a child twice as fine. The parent's river tree goes on as lines with exact places; the valleys on both sides
// of each line, and the ridges where two valleys meet, follow from the lines. Then every parent cell gets its average back.
// Reach: exactly the 8 border cells. Neighbours agree bit for bit because places are measured from the middle of a cell, never from the
// tile, and heights are whole numbers of steps, so their differences do not depend on the base of the tile.
#include "refine.hpp"
#include "craters.hpp"
#include "lava.hpp"
#include "plants.hpp"
#include "shore.hpp"
#include <limits>
#include <type_traits>
#include "../simulate/river_rules.hpp"
#include "rock.hpp"
namespace cw {
namespace {
constexpr int P = CELLS / 2 + 2 * BORDER, C = 2 * P, PP = P * P, CC = C * C;  // side of the parent's part used, and of the child with its margin
constexpr int END = 8;                                                      // receiver: the water stays here
constexpr int DX[9] = {1, 1, 0, -1, -1, -1, 0, 1, 0}, DY[9] = {0, 1, 1, 1, 0, -1, -1, -1, 0};
constexpr float REST = float(river::REST);
constexpr float VALLEY_START = 4;      // hill sizes, side of the square of ground that must gather before water cuts a valley (creep fills smaller ones)
constexpr float GULLY = 0.5f;           // slope across the sides of a small new valley, as a share of the tilt of the land
constexpr float TRUNK = 4;             // parent cells of ground, from which on the depth of a stream tells the slope of its valley sides
constexpr float PULL = 0.25f;          // how far the land beside a stream may move to its known height, as a share of the fall over a cell of its sides
constexpr float KEEP = 0.35f;          // how much less of the correction to the average goes to a stream bed than to the land beside it
constexpr float RIDGE = 1.25f;         // child cells from a line to the ridge beside it, when all lines cut
constexpr float FLOOR = 0.6f;           // child cells, half width of the flat floor of a small stream. Narrower ones show as rows of beads
constexpr float WANDER = 0.1f;         // child cells, disturbance of a line
using F = std::vector<float>; using I = std::vector<int>;

float clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
float step(int level) { return level < 10 ? 0x1p-10f : 0x1p-12f; }  // m, smallest difference in height
float round_to(float v, float step) { return std::nearbyint(v / step) * step; }
bool whole(L l) { return l == L::rock || l == L::plant || l == L::cause || l == L::cause2 || l == L::crack_direction; }

// The least bent surface with the same averages: a stiff plate that also follows curved slopes exactly. It treats all directions alike; a
// product of two curves along x and y leaves stairs on diagonal slopes. Share of each neighbour in the child at the corner of low x and
// low y; the other children are mirrored. Reach 2. Every parent cell keeps its average exactly.
constexpr float PLATE[5][5] = {
  {0.0158859f, -0.0168425f, -0.0547048f, 0.0300999f, -0.0062387f},
  {-0.0168425f, 0.0426452f, 0.2132831f, -0.0501007f, -0.0003846f},
  {-0.0547048f, 0.2132831f, 0, -0.2132831f, 0.0547048f},
  {0.0300999f, -0.0501007f, -0.2132831f, 0.0575561f, -0.0128728f},
  {-0.0062387f, -0.0003846f, 0.0547048f, -0.0128728f, -0.0034084f}};
constexpr float SMALL_PLATE[3][3] = {{-0.0297987f, 0.1797545f, -0.0249558f}, {0.1797545f, 0, -0.1797545f}, {-0.0249558f, -0.1797545f, 0.0797103f}};  // reach 1
template <int R> void bend(const float (&w)[2 * R + 1][2 * R + 1], const float* p, float* c, int lo, int hi, float step) {
  float d[3][P];
  for (int y = lo; y < hi; y++) {
    const float* q = p + y * P; for (auto& row : d) std::fill(row, row + P, 0.0f);
    for (int v = -R; v <= R; v++) for (int u = -R; u <= R; u++) if (u || v) {
      const float *n = q + v * P + u, a = w[R + v][R + u], b = w[R + v][R - u], e = w[R - v][R + u];
      for (int x = lo; x < hi; x++) { float f = n[x] - q[x]; d[0][x] += a * f; d[1][x] += b * f; d[2][x] += e * f; }
    }
    float *top = c + 2 * y * C, *low = top + C;
    for (int x = lo; x < hi; x++) {
      float f = round_to(d[0][x], step), g = round_to(d[1][x], step), h = round_to(d[2][x], step);
      top[2 * x] = q[x] + f; top[2 * x + 1] = q[x] + g; low[2 * x] = q[x] + h; low[2 * x + 1] = q[x] - (f + g + h);
    }
  }
}
// A quicker one for everything that is not a height: a curve through 4 points along x, then along y. Reach 1.
void spread(const float* p, float* c, int lo, int hi, float step) {
  auto half_change = [step](const float* q, int k) { return round_to((q[k] - q[-k]) * 0.125f, step); };
  static thread_local F half(P * C);
  for (int y = lo - 1; y < hi + 1; y++) for (int x = lo; x < hi; x++) { const float* q = p + y * P + x; float d = half_change(q, 1); half[y * C + 2 * x] = *q - d; half[y * C + 2 * x + 1] = *q + d; }
  for (int y = lo; y < hi; y++) for (int x = 2 * lo; x < 2 * hi; x++) { const float* q = &half[y * C + x]; float d = half_change(q, C); c[2 * y * C + x] = *q - d; c[(2 * y + 1) * C + x] = *q + d; }
}

// One layer of the part of the parent, as plain numbers, and one layer of the child back in its stored form.
template <class F1> void as_stored(Stored type, F1 f) {
  switch (type) { case Stored::f32: f(float()); break; case Stored::u8: f(uint8_t()); break; case Stored::i8: f(int8_t()); break; case Stored::u16: f(uint16_t()); break; case Stored::i16: f(int16_t()); break; }
}
void load(const Tile& t, L l, int x0, int y0, float* out) {
  const LayerInfo& f = info(l); const float scale = float(f.scale), offset = float(f.offset);
  as_stored(f.type, [&](auto kind) { const auto* in = t.raw<decltype(kind)>(l); for (int y = 0; y < P; y++) { const auto* a = in + (y0 + y) * SIDE + x0; float* b = out + y * P; for (int x = 0; x < P; x++) b[x] = float(a[x]) * scale + offset; } });
}
void store(Tile& t, L l, const float* in, bool amount) {
  const LayerInfo& f = info(l); const float scale = float(1 / f.scale), offset = float(f.offset), low = amount ? 0 : -1e30f;
  as_stored(f.type, [&](auto kind) {
    using T = decltype(kind); T* out = t.raw<T>(l); float lo = -1e30f, hi = 1e30f; if constexpr (!std::is_same_v<T, float>) lo = std::numeric_limits<T>::min(), hi = std::numeric_limits<T>::max();
    for (int y = 0; y < SIDE; y++) { const float* a = in + (y + BORDER) * C + BORDER; T* b = out + y * SIDE; for (int x = 0; x < SIDE; x++) { float v = (std::max(a[x], low) - offset) * scale; if constexpr (!std::is_same_v<T, float>) v = std::nearbyint(v); b[x] = T(std::min(std::max(v, lo), hi)); } }
  });
}

// Takes the average of each parent cell out of a change, smoothly, and keeps away from river beds: the land beside them makes up for it.
// What is left can be added to the land without moving any average.
template <int R> void keep_average(const float (&plate)[2 * R + 1][2 * R + 1], F& change, const F* hold, float step) {
  static thread_local F mean(PP), low(CC), part(PP); auto weight = [&](int i) { return hold ? 1 - KEEP * (*hold)[i] : 1.0f; };
  auto average = [&](int y, int x) { const float* a = &change[2 * y * C + 2 * x]; return (a[0] + a[1] + a[C] + a[C + 1]) * 0.25f; };
  for (int y = 4 - R; y < P - 4 + R; y++) for (int x = 4 - R; x < P - 4 + R; x++) { int i = 2 * y * C + 2 * x; part[y * P + x] = (weight(i) + weight(i + 1) + weight(i + C) + weight(i + C + 1)) * 0.25f; mean[y * P + x] = average(y, x) / part[y * P + x]; }
  bend<R>(plate, mean.data(), low.data(), 4, P - 4, 0x1p-20f);
  for (int y = 8; y < C - 8; y++) for (int x = 8; x < C - 8; x++) change[y * C + x] -= low[y * C + x] * weight(y * C + x);
  for (int y = 4; y < P - 4; y++) for (int x = 4; x < P - 4; x++) {  // the little that is left
    int i = 2 * y * C + 2 * x; float rest = average(y, x) / part[y * P + x]; for (int k : {i, i + 1, i + C, i + C + 1}) change[k] = round_to(change[k] - rest * weight(k), step);
  }
}

struct Lines {  // one for each child cell: where its water line starts, measured from the middle of the cell in child cells, and where it goes
  F x, y, height, area, start, floor; I to;
  Lines() : x(CC), y(CC), height(CC), area(CC), start(CC), floor(CC), to(CC) {}
};
struct Parent {
  F ground, x, y, height, area, side, start; I to;  // side: slope of the valley sides. start: ground that must gather before water cuts a valley, m2
  Parent() : ground(PP), x(PP), y(PP), height(PP), area(PP), side(PP), start(PP), to(PP) {}
};

// The river tree of the child. A parent cell's four children leave through one of them, into a child of the cell its parent drains into.
void grow(const Parent& p, const float* ground, float cell, float step, int64_t gx, int64_t gy, int level, Lines& c) {
  struct Way { int out, in; float ox, oy, oh, ix, iy, ih; };  // out: last child of this cell on the line. in: first child of the next cell
  static thread_local std::vector<Way> ways(PP); static thread_local F best(CC), jx(CC), jy(CC);
  for (int y = 0; y < C; y++) {
    uint64_t row = mix(uint64_t(gy + y) + (uint64_t(level) << 40));
    for (int x = 0; x < C; x++) { uint64_t h = mix(row ^ uint64_t(gx + x) * 0x9e3779b97f4a7c15ull); jx[y * C + x] = float(int32_t(h)) * 0x1p-31f; jy[y * C + x] = float(int32_t(h >> 32)) * 0x1p-31f; }
  }
  std::fill(best.begin(), best.end(), 0.0f);
  for (int y = 0; y < P; y++) for (int x = 0; x < P; x++) {
    int i = y * P + x, k = p.to[i]; Way& w = ways[i]; w.out = (2 * y + (p.y[i] >= 0)) * C + 2 * x + (p.x[i] >= 0); w.in = -1;
    if (k == END || x + DX[k] < 0 || x + DX[k] >= P || y + DY[k] < 0 || y + DY[k] >= P) continue;
    int j = i + DY[k] * P + DX[k];
    float ax = 2 * p.x[i], ay = 2 * p.y[i], vx = 2 * (DX[k] + p.x[j]) - ax, vy = 2 * (DY[k] + p.y[j]) - ay, vv = vx * vx + vy * vy;  // from the middle of the parent cell, in child cells
    auto side = [&](float at, float from, float v, float u, float start) { return start + v * ((at - from) / u) >= 0 ? 0.5f : -0.5f; };
    float ox, oy, ix, iy;  // middles of the two children, from the middle of the parent cell
    if (!DY[k]) { ox = DX[k] * 0.5f; ix = DX[k] * 1.5f; oy = side(ox, ax, vy, vx, ay); iy = side(ix, ax, vy, vx, ay); }
    else if (!DX[k]) { oy = DY[k] * 0.5f; iy = DY[k] * 1.5f; ox = side(oy, ay, vx, vy, ax); ix = side(iy, ay, vx, vy, ax); }
    else { ox = DX[k] * 0.5f; oy = DY[k] * 0.5f; ix = DX[k] * 1.5f; iy = DY[k] * 1.5f; }
    w.out = (2 * y + (oy > 0)) * C + 2 * x + (ox > 0); w.in = w.out + int(iy - oy) * C + int(ix - ox);
    float to = clamp(((ox - ax) * vx + (oy - ay) * vy) / vv, 0.05f, 0.9f), ti = clamp(((ix - ax) * vx + (iy - ay) * vy) / vv, to + 0.05f, 0.95f), fall = std::min(p.height[j] - p.height[i], 0.0f);
    w.ox = clamp(ax + vx * to - ox + WANDER * jx[w.out], -0.45f, 0.45f); w.oy = clamp(ay + vy * to - oy + WANDER * jy[w.out], -0.45f, 0.45f); w.oh = p.height[i] + round_to(fall * to, step);
    w.ix = clamp(ax + vx * ti - ix + WANDER * jx[w.in], -0.45f, 0.45f); w.iy = clamp(ay + vy * ti - iy + WANDER * jy[w.in], -0.45f, 0.45f); w.ih = p.height[i] + round_to(fall * ti, step);
  }
  for (int y = 0; y < P; y++) for (int x = 0; x < P; x++) {  // lines that come in; the largest one decides the place
    int i = y * P + x; const Way& w = ways[i]; if (w.in < 0) continue;
    float a = p.area[i];
    if (best[w.in] == 0) c.height[w.in] = w.ih, c.area[w.in] = 0;
    c.height[w.in] = std::min(c.height[w.in], w.ih); c.area[w.in] += a;
    if (a > best[w.in]) best[w.in] = a, c.x[w.in] = w.ix, c.y[w.in] = w.iy;
  }
  for (int y = 1; y < P - 1; y++) for (int x = 1; x < P - 1; x++) {
    int i = y * P + x; const Way& w = ways[i]; const int a = w.out, first = 2 * y * C + 2 * x, four[4] = {first, first + 1, first + C, first + C + 1};
    float own = p.area[i]; for (int k = 0; k < 8; k++) { int j = i + DY[k] * P + DX[k]; if (p.to[j] != END && j + DY[p.to[j]] * P + DX[p.to[j]] == i) own -= p.area[j]; }
    own = clamp(own, 2 * cell * cell, 6 * cell * cell) * 0.25f;  // of a great river too little precision is left to tell
    const float *g = &p.ground[i], tx = (g[1] - g[-1]) * 0.5f, ty = (g[P] - g[-P]) * 0.5f, steep = p.side[i];  // tilt of the land, m per parent cell
    for (int j : four) { c.area[j] = (best[j] > 0 ? c.area[j] : 0) + own; c.start[j] = p.start[i]; c.to[j] = -1; }
    // The line goes from where it comes in straight to where it leaves, and no longer through the parent's point: corners get rounder at every step.
    if (w.in < 0) c.x[a] = 2 * p.x[i] - (p.x[i] >= 0 ? 0.5f : -0.5f), c.y[a] = 2 * p.y[i] - (p.y[i] >= 0 ? 0.5f : -0.5f), c.height[a] = p.height[i], c.to[a] = a;
    else c.x[a] = w.ox, c.y[a] = w.oy, c.height[a] = w.oh, c.to[a] = w.in;
    auto middle = [&](int j, float& mx, float& my) { mx = (j & 1 ? 0.5f : -0.5f) + c.x[j]; my = (j / C & 1 ? 0.5f : -0.5f) + c.y[j]; };
    auto apart = [&](int j, int k) { float ax, ay, bx, by; middle(j, ax, ay); middle(k, bx, by); return std::max(std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by)), 0.2f); };
    int rest[3], n = 0;
    for (int j : four) if (j != a) {
      if (best[j] > 0) c.to[j] = a;
      else { c.x[j] = 0.42f * jx[j]; c.y[j] = 0.42f * jy[j]; rest[n++] = j; }
    }
    for (int s = 1; s < n; s++) for (int t = s; t && ground[rest[t]] < ground[rest[t - 1]]; t--) std::swap(rest[t], rest[t - 1]);
    for (int s = 0; s < n; s++) {  // new side streams, the lowest first: down the steepest way
      int j = rest[s], to = a; float most = -1e9f;
      for (int k : four) if (c.to[k] >= 0) { float fall = (ground[j] - ground[k]) / apart(j, k); if (k == a) fall += 0.1f * steep; if (fall > most) most = fall, to = k; }
      c.to[j] = to; float d = apart(j, to) * cell, above = ground[j] - c.height[to] + 0.5f * (tx * c.x[j] + ty * c.y[j]);
      c.height[j] = c.height[to] + round_to(clamp(above - 0.25f * steep * cell, 0.02f * steep * d, steep * d), step);
    }
    for (int s = n - 1; s >= 0; s--) c.area[c.to[rest[s]]] += c.area[rest[s]];  // the highest first
    c.area[a] = p.area[i];
  }
}

// Change of the land beside the lines. Along a line lies the flat floor of the river at the height of the line; from its edge the land rises to
// both sides until two valleys meet in a ridge. side: slope of the valley sides around the cell. hold: how much a place belongs to a river
// bed, 0 to 1; there the height is known and must not be moved later.
void carve(const Lines& c, const float* ground, const float* side, float cell, float* out, float* hold) {
  static thread_local F vx(CC), vy(CC), per(CC), fall(CC), share(CC), grows(CC);
  const int lo = BORDER - 2, hi = C - BORDER + 2;
  for (int y = lo - 3; y < hi + 3; y++) for (int x = lo - 3; x < hi + 3; x++) {
    int i = y * C + x, j = c.to[i], dx = j % C - x, dy = j / C - y;
    vx[i] = dx + c.x[j] - c.x[i]; vy[i] = dy + c.y[j] - c.y[i]; per[i] = 1 / std::max(vx[i] * vx[i] + vy[i] * vy[i], 1e-6f); fall[i] = c.height[j] - c.height[i];
    float r = c.area[i] / c.start[i], t = clamp((r - 0.5f) / (r + 0.5f) * 1.5f, 0.0f, 1.0f); // 0 up to half the start of a valley, 1 from 2.5 times
    share[i] = t * t * (3 - 2 * t);
  }
  for (int y = lo - 2; y < hi + 2; y++) for (int x = lo - 2; x < hi + 2; x++) { int i = y * C + x; grows[i] = share[c.to[i]] - share[i]; }  // a valley begins shallow
  for (int y = lo; y < hi; y++) {
    float* o = out + y * C; const float *g = ground + y * C, *s = side + y * C; float deep[C], bed[C], sum[C], h[C];
    for (int x = lo; x < hi; x++) deep[x] = bed[x] = sum[x] = h[x] = 0;
    for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
      const int d = (y + dy) * C + dx; const float *px = &c.x[d], *py = &c.y[d], *ph = &c.height[d], *pw = &c.floor[d], *ux = &vx[d], *uy = &vy[d], *pp = &per[d], *pf = &fall[d], *ps = &share[d], *pg = &grows[d];
      for (int x = lo; x < hi; x++) {
        float ax = -dx - px[x], ay = -dy - py[x], t = (ax * ux[x] + ay * uy[x]) * pp[x]; t = t < 0 ? 0 : t; t = t > 1 ? 1 : t;
        float ex = ax - ux[x] * t, ey = ay - uy[x] * t, q = ex * ex + ey * ey, cut = ps[x] + pg[x] * t, r = std::sqrt(q) - pw[x]; r = r < 0 ? 0 : r;
        float v = cut * (r - RIDGE); deep[x] = v < deep[x] ? v : deep[x];
        float close = 1 - r; close = close < 0 ? 0 : close; float k = cut * close * close;
        bed[x] += k * k * ((ph[x] - g[x]) + pf[x] * t + s[x] * cell * r); sum[x] += k * k; h[x] = k > h[x] ? k : h[x];
      }
    }
    for (int x = lo; x < hi; x++) { float v = deep[x] * s[x] * cell, far = PULL * s[x] * cell, b = clamp(bed[x] / (sum[x] + 1e-12f), v - far, v + far); o[x] = v + h[x] * (b - v); hold[y * C + x] = h[x]; }
  }
}
// Water of the child. Its surface is smooth, not its depth: lakes and the sea stay flat, and the finer ground decides where they end.
// A dry cell beside water could be reached by it, but never higher than the ground it has on average.
void flood(const float* ground, const float* water, const float* fine, float* out) {
  constexpr float NONE = -1e30f; static thread_local F top(PP);
  for (int y = 1; y < P - 1; y++) for (int x = 1; x < P - 1; x++) {
    const int i = y * P + x; float t = NONE; if (water[i] > 0) { top[i] = ground[i] + water[i]; continue; }
    for (int d = 0; d < 8; d++) { const int j = i + DY[d] * P + DX[d]; if (water[j] > 0) t = std::max(t, ground[j] + water[j]); }
    top[i] = std::min(t, ground[i]);
  }
  for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
    const int cx = x + BORDER, cy = y + BORDER, i = cy / 2 * P + cx / 2, u = cx & 1 ? 1 : -1, v = cy & 1 ? P : -P; float sum = 0, all = 0;
    auto add = [&](int j, float w) { if (top[j] > NONE) sum += w * (top[j] - top[i]), all += w; };
    if (top[i] > NONE) add(i, 9), add(i + u, 3), add(i + v, 3), add(i + u + v, 1);
    out[y * SIDE + x] = all > 0 ? std::max(0.0f, top[i] + sum / all - fine[y * SIDE + x]) : 0;
  }
}
// A parent cell that lies whole on one side of the water line has all its children there: the shape inside it shrinks until none crosses sea level.
void keep_dry(const F& shores, const float* ground, const float* water, float base, float unit, float* fine) {
  for (int y = 0; y < SIDE; y += 2) for (int x = 0; x < SIDE; x += 2) {
    const int k = y * SIDE + x, c = (y + BORDER) * C + x + BORDER, i = (y + BORDER) / 2 * P + (x + BORDER) / 2, four[4] = {k, k + 1, k + SIDE, k + SIDE + 1}; const float mean = ground[i] + base, *d = &shores[c];
    if (std::fabs(d[0]) >= shore::REACH || (mean < 0 && !(water[i] > 0))) continue;
    const float side = mean < 0 ? -1.0f : 1.0f; if (d[0] * side > 0 || d[1] * side > 0 || d[C] * side > 0 || d[C + 1] * side > 0) continue;
    float least = 1e30f; for (int j : four) least = std::min(least, side * (fine[j] + base)); const float all = side * mean, floor = 0.25f * all; if (least >= floor) continue;
    const float share = (all - floor) / (all - least); float sum = 0;
    for (int n = 0; n < 3; n++) { fine[four[n]] = ground[i] + round_to((fine[four[n]] - ground[i]) * share, unit); sum += fine[four[n]] - ground[i]; }
    fine[four[3]] = ground[i] - sum;
  }
}
shore::Row shore_row(const F& all, int y, int x, int n) { const float* a = &all[size_t(y) * C + x]; return {a, a + CC, a + 2 * CC, a + 3 * CC, a + 4 * CC, a + 5 * CC, n}; }
// Finds the line between land and sea in the parent's ground and carries what waves do there to the child: `all` gets the layers that shore.hpp reads.
// Close to the line the distance is measured anew at every level, farther away it is the one of the coarser levels. Below 50 m the line only moves half
// way to the measured place, so that it stays a smooth curve and never takes the shape of the cells. False: no shore is near.
bool find_shore(const Tile& parent, int x0, int y0, float cell, const float* ground, const float* water, F& all, F& room, Tile& child) {
  if (!parent.has(L::wash)) return false;
  static thread_local F z(PP), d(PP), p(PP), q(PP); const float base = float(parent.base); int wet = 0;
  for (int i = 0; i < PP; i++) { const float g = ground[i] + base; const bool sea = water[i] > 0 && std::fabs(g + water[i]) < 0.5f; wet += sea; z[i] = sea ? std::min(g, -0.01f) : std::max(g, 0.01f); }
  auto carry = [&](const F& from, int field) { bend<1>(SMALL_PLATE, from.data(), &all[size_t(field) * CC], 3, P - 3, 0x1p-20f); };
  if (parent.has(L::shore)) load(parent, L::shore, x0, y0, p.data()); else for (int i = 0; i < PP; i++) p[i] = z[i] < 0 ? 4 * cell : -4 * cell;  // two cells or more
  bool near = false; if (wet && wet < PP) shore::trace<P>(z.data(), d.data()); else for (int i = 0; i < PP; i++) d[i] = wet ? 2 : -2;
  for (int y = 2; y < P - 2; y++) for (int x = 2; x < P - 2; x++) { const int i = y * P + x; const float anew = (cell > 50 ? 1 : 0.5f) * (1 - shore::ramp(std::fabs(d[i]), 1, 2)); p[i] += (2 * cell * d[i] - p[i]) * anew; near |= std::fabs(p[i]) < shore::REACH; }
  static thread_local F far(PP); far = p; carry(p, 0);
  for (int y = 3; y < P - 3; y++) for (int x = 3; x < P - 3; x++) if (const float v = p[y * P + x]; std::fabs(v) >= shore::REACH) {  // out of reach together with its parent, so that every tile agrees where the shore ends
    float* a = &all[size_t(2 * y) * C + 2 * x]; for (int k : {0, 1, C, C + 1}) a[k] = std::copysign(std::max(std::fabs(a[k]), shore::REACH), v);
  }
  store(child, L::shore, all.data(), false);
  if (cell > shore::WIDEST ? !wet || wet == PP : !near) return false;
  auto take = [&](L l, F& into) { if (parent.has(l)) load(parent, l, x0, y0, into.data()); else std::fill(into.begin(), into.end(), 0.0f); };
  static thread_local F sand(PP), cliff(PP); take(L::beach, sand); take(L::cliff, cliff);
  if (cell > 50) {  // bays keep their sand and headlands lose it, at every size
    for (int y = 2; y < P - 2; y++) for (int x = 2; x < P - 2; x++) { int land = 0; for (int v = -2; v <= 2; v++) for (int u = -2; u <= 2; u++) land += z[(y + v) * P + x + u] > 0; q[y * P + x] = clamp(sand[y * P + x] + 1.2f * (land / 25.0f - 0.5f) * (1 - shore::ramp(std::fabs(d[y * P + x]), 1, 2)), 0, 1); }
    sand.swap(q);
  }
  take(L::wash, p); carry(p, 1);
  if (cell <= shore::WIDEST && 2 * cell > shore::WIDEST) {  // the waves have cut a step into the hillside: as high as the hill was where they stand now. The beach covers a low one
    take(L::hardness, q); static thread_local F wave(PP), period(PP); take(L::wave_height, wave); take(L::wave_period, period);
    for (int y = 2; y < P - 2; y++) for (int x = 2; x < P - 2; x++) {
      const int i = y * P + x; cliff[i] = shore::cut_back(wave[i], period[i], q[i]) * std::hypot(z[i + 2] - z[i - 2], z[i + 2 * P] - z[i - 2 * P]) / (8 * cell); sand[i] = 1 - (1 - sand[i]) * shore::ramp(cliff[i], 0.5f * p[i], p[i]);
    }
  }
  carry(sand, 2); store(child, L::beach, &all[2 * size_t(CC)], true); carry(cliff, 3); store(child, L::cliff, &all[3 * size_t(CC)], true);
  if (cell > shore::WIDEST) return false;
  take(L::tide, p); carry(p, 4); take(L::hardness, p); carry(p, 5);
  for (int y = 2; y < P - 2; y++) for (int x = 2; x < P - 2; x++) { int same = 0; for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) same += (z[(y + v) * P + x + u] < 0) == (z[y * P + x] < 0); room[y * P + x] = shore::fade(far[y * P + x]) * clamp((same - 2) / 3.0f, 0, 1); }  // islands and pools of one or two cells have no room for a whole shore yet
  return near;
}
}  // namespace

double stream_depth(double slope, double flow, double hardness, double cell, double runoff, double gravity) {
  double wear = river::wear(hardness, gravity), speed = wear * std::sqrt(flow) * slope, length = 0.5 * VALLEY_START * river::hill_size(wear, runoff);
  double y = speed * length / (river::CREEP * river::REST), x = y > 1e-9 ? (std::sqrt(1 + 4 * y * y) - 1) / (2 * y) : 0;  // solves creep(x * REST) = speed * length
  return 0.25 * cell * x * river::REST;
}

Tile refine(const Tile& parent, int qx, int qy) {
  Tile child;
  child.id = {parent.id.planet, parent.id.face, uint8_t(parent.id.level + 1), parent.id.x * 2 + qx, parent.id.y * 2 + qy};
  child.base = parent.base;
  const float cell = float(child.id.cell_size()); const int x0 = qx * CELLS / 2, y0 = qy * CELLS / 2;
  static thread_local F p(PP), c(CC);
  for (L l : parent.layers()) {
    if (l == L::ground || l == L::water || l == L::drains_to || l == L::river_x || l == L::river_y || l == L::river_height || l == L::catchment || l == L::bed_height || l == L::ledge) continue;
    if (child.id.planet == CINDER && made_here(l)) continue;
    if (child.id.planet == VESPER && lava_makes(l)) continue;
    if (whole(l)) {
      const uint8_t* a = parent.raw<uint8_t>(l); uint8_t* b = child.raw<uint8_t>(l);
      for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) b[y * SIDE + x] = a[(y0 + (y + BORDER) / 2) * SIDE + x0 + (x + BORDER) / 2];
      continue;
    }
    load(parent, l, x0, y0, p.data());
    if (l == L::shore) bend<1>(SMALL_PLATE, p.data(), c.data(), 4, P - 4, 0x1p-20f); else spread(p.data(), c.data(), 4, P - 4, 0x1p-20f);
    bool amount = info(l).offset == 0 && info(l).type != Stored::i8 && l != L::flow_e && l != L::flow_n && l != L::bed_height && l != L::shore && l != L::lava_e && l != L::lava_n;
    store(child, l, c.data(), amount);
  }
  if (child.id.planet == CINDER) { craters(parent, qx, qy, child); return child; }  // no water: the impacts make the shape
  if (child.id.planet == VESPER) { lava(parent, qx, qy, child); return child; }  // flow on flow
  static thread_local Parent r; static thread_local Lines lines; static thread_local F smooth(CC), change(CC), hold(CC); const float unit = step(child.id.level);
  static thread_local F hardness(PP), to(PP), loose(PP), water(PP), covered(CC); const bool known = parent.has(L::drains_to);
  auto read = [&](L l, F& into, float missing) { if (parent.has(l)) load(parent, l, x0, y0, into.data()); else std::fill(into.begin(), into.end(), missing); };
  read(L::ground, r.ground, 0); read(L::catchment, r.area, 0); read(L::river_x, r.x, 0); read(L::river_y, r.y, 0); read(L::river_height, r.height, 0); read(L::hardness, hardness, 0.5f); read(L::drains_to, to, END); read(L::water, water, 0); read(L::loose, loose, 0);
  float size[256]; for (int h = 0; h < 256; h++) size[h] = VALLEY_START * float(river::hill_size(river::wear(h / 255.0, 9.81), 1));
  for (int i = 0; i < PP; i++) {
    r.to[i] = int(to[i]); r.ground[i] = round_to(r.ground[i], unit); r.height[i] = known ? round_to(r.height[i], unit) : r.ground[i]; r.area[i] = std::exp2(r.area[i]);
    float s = size[int(hardness[i] * 255 + 0.5f)]; r.start[i] = water[i] > 0 ? 1e30f : s * s;  // under water nothing is cut
  }
  static thread_local F shores(size_t(CC) * shore::FIELDS), room(PP); const bool coast = find_shore(parent, x0, y0, cell, r.ground.data(), water.data(), shores, room, child);
  for (int y = 1; y < P - 1; y++) for (int x = 1; x < P - 1; x++) {  // a V-shaped valley holds a quarter of its width times the slope of its sides
    int i = y * P + x; const float *g = &r.ground[i], tx = (g[1] - g[-1]) * 0.5f, ty = (g[P] - g[-P]) * 0.5f, tilt = (tx * tx + ty * ty) / (4 * cell * cell);
    // Tilt and sides together stay under the slope the ground can hold. A small stream cuts a side valley about half as steep across as the land is
    // tilted, so flat land stays flat; the walls of a large one can be anything its depth asks for.
    const float slope = std::sqrt(tilt), holds = REST + 0.7f * hardness[i] * std::exp(-0.5f * loose[i]), most = std::sqrt(std::max(holds * holds - tilt, 0.25f * tilt)), big = clamp((r.area[i] / (4 * cell * cell) - 1) / TRUNK, 0.0f, 1.0f);
    r.side[i] = clamp(2 / cell * (*g - r.height[i] + tx * r.x[i] + ty * r.y[i]), GULLY * slope, slope + big * std::max(most - slope, 0.0f)); r.side[i] = std::min(r.side[i], most);
    r.start[i] *= clamp(0.1225f / (tilt + 1e-6f), 1.0f, 4.0f);  // steeper water cuts with less of it: area times slope squared decides (Montgomery and Dietrich 1992)
  }
  bend<2>(PLATE, r.ground.data(), smooth.data(), 2, P - 2, unit);
  grow(r, smooth.data(), cell, unit, int64_t(child.id.x) * CELLS - 2 * BORDER, int64_t(child.id.y) * CELLS - 2 * BORDER, child.id.level, lines);
  spread(r.side.data(), c.data(), 3, P - 3, 0x1p-20f);
  const float wet = float(river::width(0.4 / river::YEAR, 11.7)) / cell * 0.5f;  // half width of the bed in cells for 1 m2 with 0.4 m of runoff
  for (int i = 0; i < CC; i++) lines.floor[i] = std::min(std::max(std::sqrt(lines.area[i]) * wet, FLOOR), 1.4f);
  carve(lines, smooth.data(), c.data(), cell, change.data(), hold.data());
  static thread_local F firm(CC), strip(CC);  // firm: 1 on rock and soil. In sand rain sinks away, so no stream cuts it, and it has no hard layers
  if (coast) {  // the profile of the shore at the width of these cells, less its average over each parent cell
    for (int y = 4; y < C - 4; y++) { const shore::Row v = shore_row(shores, y, 0, C); shore::height(v, cell, &strip[y * C]); shore::sandy(v, &firm[y * C]); }
    keep_average<1>(SMALL_PLATE, strip, nullptr, unit);
    for (int y = 6; y < C - 6; y++) for (int x = 6; x < C - 6; x++) { const int i = y * C + x; firm[i] = std::fabs(shores[i]) < shore::REACH ? 1 - firm[i] : 1; change[i] *= firm[i]; }
  }
  static thread_local F bed(CC), won(CC), ledges(CC), thick(CC); const bool layered = parent.has(L::bed_height) && parent.has(L::bed_thickness);
  if (layered) {  // steep in hard layers, gentle in soft ones
    static thread_local F q(PP); load(parent, L::bed_height, x0, y0, p.data()); read(L::ledge, q, 0); for (int i = 0; i < PP; i++) p[i] = round_to(p[i], unit), q[i] = round_to(q[i], unit);
    bend<2>(PLATE, p.data(), bed.data(), 2, P - 2, unit); bend<2>(PLATE, q.data(), won.data(), 2, P - 2, unit);
    static thread_local F tilt(PP), steep(CC); for (int i = 0; i < PP; i++) q[i] = p[i] - q[i];  // slope of the plain hillside, measured over 3 cells
    for (int y = 1; y < P - 1; y++) for (int x = 1; x < P - 1; x++) {
      const float* a = &q[y * P + x]; float dx = 2 * (a[1] - a[-1]) + (a[P + 1] - a[P - 1]) + (a[-P + 1] - a[-P - 1]), dy = 2 * (a[P] - a[-P]) + (a[P + 1] - a[-P + 1]) + (a[P - 1] - a[-P - 1]);
      tilt[y * P + x] = std::sqrt(dx * dx + dy * dy) / (16 * cell);
    }
    spread(tilt.data(), steep.data(), 2, P - 2, 0x1p-20f);
    read(L::bed_thickness, p, 0); spread(p.data(), thick.data(), 2, P - 2, 0x1p-20f); spread(loose.data(), covered.data(), 2, P - 2, 0x1p-20f);
    for (int y = 4; y < C - 4; y++) for (int x = 4; x < C - 4; x++) {
      int i = y * C + x;
      ledges[i] = rock::ledge(bed[i] - won[i], thick[i], std::max(steep[i], 0.0f), cell, covered[i]) - won[i];
    }
  }
  static thread_local F raw(CC); raw = change; if (layered) for (int i = 0; i < CC; i++) raw[i] += ledges[i];  // for the plants: before the average is taken out it is right within 2 cells of the child
  keep_average<1>(SMALL_PLATE, change, &hold, unit);
  if (layered) keep_average<2>(PLATE, ledges, nullptr, unit);
  if (coast) for (int y = 8; y < C - 8; y += 2) for (int x = 8; x < C - 8; x += 2) {  // one weight for all four children, and what rounding leaves goes to the last
    const int four[4] = {y * C + x, y * C + x + 1, y * C + C + x, y * C + C + x + 1}; const float w = room[y / 2 * P + x / 2], rock = (firm[four[0]] + firm[four[1]] + firm[four[2]] + firm[four[3]]) * 0.25f;
    auto part = [&](const F& of, float weight, int n) { return n < 3 ? round_to(of[four[n]] * weight, unit) : -(round_to(of[four[0]] * weight, unit) + round_to(of[four[1]] * weight, unit) + round_to(of[four[2]] * weight, unit)); };
    if (w > 0) for (int n = 0; n < 4; n++) change[four[n]] += part(strip, w, n);
    if (layered && rock < 1) { const float last = part(ledges, rock, 3); for (int n = 0; n < 3; n++) ledges[four[n]] = part(ledges, rock, n); ledges[four[3]] = last; }  // sand has no hard layers
  }
  float* ground = child.raw<float>(L::ground);
  for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) { int i = (y + BORDER) * C + x + BORDER; ground[y * SIDE + x] = smooth[i] + change[i] + (layered ? ledges[i] : 0); won[i] += ledges[i]; }
  if (coast) keep_dry(shores, r.ground.data(), water.data(), float(child.base), unit, ground);
  if (layered) { float* to = child.raw<float>(L::bed_height); for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) { int i = (y + BORDER) * C + x + BORDER; to[y * SIDE + x] = bed[i] + (ground[y * SIDE + x] - smooth[i]); }
    store(child, L::ledge, won.data(), false); }
  if (parent.has(L::water)) flood(r.ground.data(), water.data(), ground, child.raw<float>(L::water));
  if (known) for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
    int i = (y + BORDER) * C + x + BORDER, j = y * SIDE + x, d = lines.to[i] - i, to = 0; while (DY[to] * C + DX[to] != d) to++;
    child.set(L::drains_to, j, to); child.set(L::river_x, j, lines.x[i]); child.set(L::river_y, j, lines.y[i]); child.set(L::river_height, j, lines.height[i]); child.set(L::catchment, j, std::log2(double(lines.area[i])));
  }
  green::refine_plants(parent, qx, qy, child, smooth.data(), raw.data(), lines.area.data());
  if (coast) for (int y = 0; y < SIDE; y++) shore::dress(child, y * SIDE, shore_row(shores, y + BORDER, BORDER, SIDE), cell, 2 * cell <= shore::WIDEST);
  return child;
}
}  // namespace cw
