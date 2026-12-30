// Pieces shared by the two layers of a gas planet's air: the shape of the cells, and the deep air.
#pragma once
#include <omp.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>
#include "../state/sphere.hpp"
namespace cw {
using std::vector;
constexpr int H = 3;  // border cells
constexpr double Q = 0.78539816339744830962;

struct Shape {  // lengths and directions of the cells; the same on all six faces
  int64_t n, W; double R; vector<double> tm, te; vector<float> lx, inv;  // tangents at middles and edges, edge length, 1 / area
  struct Ghost { int64_t to; int64_t from[4]; float w[4]; int face; };
  vector<Ghost> ghosts[6];
  Shape(int64_t n_, double R_) : n(n_), W(n_ + 2 * H), R(R_), tm(W), te(n_ + 1), lx((n_ + 1) * n_), inv(n_ * n_) {
    for (int64_t i = 0; i < W; i++) tm[i] = std::tan(Q * ((2 * (i - H) + 1) / double(n) - 1));
    for (int64_t i = 0; i <= n; i++) te[i] = std::tan(Q * (2 * i / double(n) - 1));
    // Solid angle of the corner piece of the face from the middle to (a, b), so that all areas add up exactly.
    auto solid = [](double a, double b) { return std::atan(a * b / std::sqrt(1 + a * a + b * b)); };
#pragma omp parallel for
    for (int64_t j = 0; j < n; j++) {
      for (int64_t i = 0; i <= n; i++) { double s = std::sqrt(1 + te[i] * te[i]); lx[j * (n + 1) + i] = float(R * (std::atan(te[j + 1] / s) - std::atan(te[j] / s))); }
      for (int64_t i = 0; i < n; i++) inv[j * n + i] = float(1 / (R * R * (solid(te[i + 1], te[j + 1]) - solid(te[i], te[j + 1]) - solid(te[i + 1], te[j]) + solid(te[i], te[j]))));
    }
    for (int f = 0; f < 6; f++) for (int side = 0; side < 4; side++) for (int k = 0; k < H; k++) for (int64_t t = 0; t < n; t++) {
      int64_t x = side == 0 ? -1 - k : side == 1 ? n + k : t, y = side == 2 ? -1 - k : side == 3 ? n + k : t;
      FacePoint p = locate(direction(f, (2 * x + 1) / double(n) - 1, (2 * y + 1) / double(n) - 1));
      double u = (p.a + 1) * n / 2 - 0.5, v = (p.b + 1) * n / 2 - 0.5;  // one of them is a whole number
      bool along_u = std::fabs(u - std::round(u)) > std::fabs(v - std::round(v)) || (std::fabs(FACE_U[p.face].x * FACE_N[f].x + FACE_U[p.face].y * FACE_N[f].y + FACE_U[p.face].z * FACE_N[f].z) < 0.5);
      double s = along_u ? u : v; int64_t o = int64_t(std::round(along_u ? v : u)), b = std::clamp<int64_t>(int64_t(std::floor(s)) - 1, 0, n - 4);
      Ghost g; g.face = p.face; g.to = (y + H) * W + x + H; double q = s - b;
      for (int m = 0; m < 4; m++) {
        double w = 1; for (int l = 0; l < 4; l++) if (l != m) w *= (q - l) / (m - l);
        g.w[m] = float(w); g.from[m] = along_u ? (o + H) * W + b + m + H : (b + m + H) * W + o + H;
      }
      ghosts[f].push_back(g);
    }
  }
  V3 dir(int f, int64_t i, int64_t j) const { return unit(FACE_N[f] + FACE_U[f] * tm[i + H] + FACE_V[f] * tm[j + H]); }
};

// Borders of a field with borders, from the faces next to it.
inline void fill(const Shape& s, vector<float>& a) {
#pragma omp parallel for schedule(dynamic, 1)
  for (int f = 0; f < 6; f++) {
    float* face = &a[f * s.W * s.W];
    for (auto& g : s.ghosts[f]) { const float* p = a.data() + g.face * s.W * s.W; float v = 0; for (int m = 0; m < 4; m++) v += g.w[m] * p[g.from[m]]; face[g.to] = v; }
    for (int64_t j = 0; j < H; j++) for (int64_t i = 0; i < H; i++) for (int c = 0; c < 4; c++) {  // the corners of the border belong to no face: mean of the two sides
      int64_t x = c & 1 ? s.n + H + i : H - 1 - i, y = c & 2 ? s.n + H + j : H - 1 - j, in_x = c & 1 ? s.n + H - 1 - j : H + j, in_y = c & 2 ? s.n + H - 1 - i : H + i;
      face[y * s.W + x] = 0.5f * (face[y * s.W + in_x] + face[in_y * s.W + x]);
    }
  }
}

// The deep air: thousands of km thick, so its surface cannot move and only its spin counts.
//   d(spin)/dt + wind . grad(spin + f) = storms - drag,   wind = k x grad(stream),   div grad stream = spin
// No sound and no surface waves, so steps follow the wind and are 40 times longer than in shallow water.
struct Deep {
  struct Level { std::shared_ptr<Shape> s; vector<float> p, r, kx, cx, ky, cy; };  // stream, right side, how easily it flows through the walls
  vector<Level> grid; std::shared_ptr<Shape> s; int64_t n, W; double R, turn;
  vector<float> spin, planet, stream, old, push, press;
  Deep(int64_t n_, double radius, double turn_) : n(n_), W(n_ + 2 * H), R(radius), turn(turn_) {
    for (int64_t k = n; k >= 4; k /= 2) {
      Level l; l.s = std::make_shared<Shape>(k, R); const int64_t w = k + 1; l.p.assign(6 * l.s->W * l.s->W, 0); l.r.assign(6 * k * k, 0); l.kx.resize(w * k); l.cx.resize(w * k);
      for (int64_t j = 0; j < k; j++) for (int64_t i = 0; i <= k; i++) { double X = l.s->te[i], Y = l.s->tm[j + H], q = std::sqrt(1 + X * X + Y * Y); l.kx[j * w + i] = float((1 + Y * Y) / q); l.cx[j * w + i] = float(X * Y / q / 4); }
      grid.push_back(std::move(l));
    }
    s = grid[0].s; const size_t all = size_t(6 * W * W); spin.assign(all, 0); planet.assign(all, 0); stream.assign(all, 0); old = push = press = stream;
    for (int f = 0; f < 6; f++) for (int64_t j = 0; j < W; j++) for (int64_t i = 0; i < W; i++) planet[(f * W + j) * W + i] = float(2 * turn * unit(FACE_N[f] + FACE_U[f] * s->tm[i] + FACE_V[f] * s->tm[j]).z);
  }
  int64_t at(int64_t i, int64_t j) const { return (j + H) * W + i + H; }
  // Net flow of grad(p) out of a cell; `weight` multiplies the walls. The grid lines are not square to each other, hence the cross terms c.
  template <class F> static void flows(const Level& l, const vector<float>& p, const float* weight, F out) {
    const Shape& s = *l.s; const int64_t n = s.n, W = s.W, w = n + 1;
#pragma omp parallel for collapse(2) schedule(static)
    for (int f = 0; f < 6; f++) for (int64_t j = 0; j < n; j++) {
      const float *q = &p[(f * W + j + H) * W + H], *g = weight ? &weight[(f * W + j + H) * W + H] : nullptr, *kx = &l.kx[j * w], *cx = &l.cx[j * w];
#pragma omp simd
      for (int64_t i = 0; i < n; i++) {
        auto x = [&](int64_t e) { float v = kx[e] * (q[e] - q[e - 1]) + cx[e] * (q[e + W] + q[e - 1 + W] - q[e - W] - q[e - 1 - W]); return g ? v * 0.5f * (g[e] + g[e - 1]) : v; };
        auto y = [&](int64_t e) { int64_t o = e * W; float v = l.kx[i * w + j + e] * (q[i + o] - q[i + o - W]) + l.cx[i * w + j + e] * (q[i + o + 1] + q[i + o - W + 1] - q[i + o - 1] - q[i + o - W - 1]); return g ? v * 0.5f * (g[i + o] + g[i + o - W]) : v; };
        out(f, i, j, x(i + 1) - x(i) + y(1) - y(0), kx[i] + kx[i + 1] + l.kx[i * w + j] + l.kx[i * w + j + 1]);
      }
    }
  }
  static void even(const Shape& s, vector<float>& r) { double m = 0; for (float v : r) m += v; const float q = float(m / double(r.size())); for (float& v : r) v -= q; (void)s; }
  void smooth(Level& l, int times) {
    static thread_local vector<float> d; vector<float>& e = d; e.resize(l.r.size()); float* D = e.data(); const int64_t n = l.s->n, W = l.s->W;
    for (int t = 0; t < times; t++) {
      fill(*l.s, l.p); flows(l, l.p, nullptr, [&, D](int f, int64_t i, int64_t j, float v, float k) { int64_t c = (f * n + j) * n + i; D[c] = 0.8f * (v - l.r[c]) / k; });
#pragma omp parallel for
      for (int64_t k = 0; k < 6 * n; k++) { float* q = &l.p[(k / n * W + k % n + H) * W + H]; for (int64_t i = 0; i < n; i++) q[i] += D[k * n + i]; }
    }
  }
  void cycle(size_t k) {  // multigrid: what is slow to settle on fine cells settles fast on wide ones
    Level& l = grid[k]; if (k + 1 == grid.size()) { even(*l.s, l.r); smooth(l, 40); return; }
    smooth(l, 2); Level& c = grid[k + 1]; const int64_t n = l.s->n, W = l.s->W, m = n / 2, M = c.s->W; vector<float> left(l.r.size()); fill(*l.s, l.p);
    flows(l, l.p, nullptr, [&](int f, int64_t i, int64_t j, float v, float) { int64_t a = (f * n + j) * n + i; left[a] = l.r[a] - v; });
#pragma omp parallel for
    for (int64_t q = 0; q < 6 * m; q++) for (int64_t i = 0; i < m; i++) { int64_t a = (q / m * n + q % m * 2) * n + 2 * i; c.r[q * m + i] = left[a] + left[a + 1] + left[a + n] + left[a + n + 1]; }
    std::fill(c.p.begin(), c.p.end(), 0.f); cycle(k + 1); fill(*c.s, c.p);
#pragma omp parallel for
    for (int64_t q = 0; q < 6 * n; q++) { int64_t j = q % n, y = j / 2 + H, e = j & 1 ? M : -M; const float* b = &c.p[(q / n * M + y) * M + H]; float* a = &l.p[(q / n * W + j + H) * W + H];
      for (int64_t i = 0; i < n; i++) { int64_t x = i / 2, d = i & 1 ? 1 : -1; a[i] += (9 * b[x] + 3 * b[x + d] + 3 * b[x + e] + b[x + d + e]) / 16; } }
    smooth(l, 2);
  }
  // Solves div grad p = r * area, starting from the last answer.
  void solve(vector<float>& p, int cycles) { grid[0].p.swap(p); even(*s, grid[0].r); for (int k = 0; k < cycles; k++) cycle(0); grid[0].p.swap(p); fill(*s, p); }
  void wind(int cycles) {
#pragma omp parallel for
    for (int64_t q = 0; q < 6 * n; q++) for (int64_t i = 0; i < n; i++) grid[0].r[q * n + i] = spin[q / n * W * W + at(i, q % n)] / s->inv[q % n * n + i];
    solve(stream, cycles);
  }
  // Adds what the wind brings of `a` + `b` to `out`. The wind comes from `stream`.
  void carry(vector<float>& a, const vector<float>& b, vector<float>& out) {
    fill(*s, a);
#pragma omp parallel
    {
      vector<float> fx(n + 1), y0(n), y1(n), corner(2 * (n + 1));
      auto carried = [](const float* q, const float* g, int64_t S, float c) {
        float a = q[-3 * S] + g[-3 * S], b = q[-2 * S] + g[-2 * S], d = q[-S] + g[-S], e = q[0] + g[0], f = q[S] + g[S], h = q[2 * S] + g[2 * S];
        return c > 0 ? c * (2 * a - 13 * b + 47 * d + 27 * e - 3 * f) * (1 / 60.f) : c * (2 * h - 13 * f + 47 * e + 27 * d - 3 * b) * (1 / 60.f); };
#pragma omp for collapse(2) schedule(static)
      for (int f = 0; f < 6; f++) for (int64_t j = 0; j < n; j++) {
        const float *p = &stream[f * W * W + at(0, j)], *q = &a[f * W * W + at(0, j)], *g = &b[f * W * W + at(0, j)]; float* o = &out[f * W * W + at(0, j)];
        // Stream at the corners of the cells. Air through a wall is the difference between its two ends, so what flows in flows out, exactly.
        auto end = [&](int64_t i, int64_t up) { const float* c = p + i + up * W; return 0.25f * (c[0] + c[-1] + c[-W] + c[-W - 1]); };
#pragma omp simd
        for (int64_t i = 0; i <= n; i++) corner[i] = end(i, 0), corner[n + 1 + i] = end(i, 1);
        const float *c0 = corner.data(), *c1 = c0 + n + 1;
#pragma omp simd
        for (int64_t i = 0; i <= n; i++) fx[i] = carried(q + i, g + i, 1, c0[i] - c1[i]);
#pragma omp simd
        for (int64_t i = 0; i < n; i++) y0[i] = carried(q + i, g + i, W, c0[i + 1] - c0[i]), y1[i] = carried(q + i + W, g + i + W, W, c1[i + 1] - c1[i]);
        const float* inv = &s->inv[j * n];
#pragma omp simd
        for (int64_t i = 0; i < n; i++) o[i] += (fx[i] - fx[i + 1] + y0[i] - y1[i]) * inv[i];
      }
    }
  }
  // draw: storms draw the deep air together with the wind grad(draw), in m2/s. riders: things that drift along.
  void step(double dt, vector<float>& draw, double drag, vector<vector<float>*> riders = {}) {
    static constexpr float A[3] = {1, 0.25f, 2 / 3.f}; const vector<float> none(riders.empty() ? 0 : spin.size(), 0); old = spin; vector<vector<float>> was; for (auto* r : riders) was.push_back(*r);
    fill(*s, draw); vector<float> whole(spin.size());
    auto mix = [&](float a, vector<float>& now, const vector<float>& before, float k) {
#pragma omp parallel for
      for (int64_t c = 0; c < int64_t(now.size()); c++) now[c] = (1 - a) * before[c] + a * (now[c] + float(dt) * (push[c] - k * now[c]));
    };
    for (float a : A) {
      wind(2);
      for (size_t i = 0; i < riders.size(); i++) { std::fill(push.begin(), push.end(), 0.f); carry(*riders[i], none, push); mix(a, *riders[i], was[i], 0); }
      // Air that is drawn together keeps its turning motion and spins faster, like a skater; what one place gains another loses.
      fill(*s, spin); for (size_t c = 0; c < whole.size(); c++) whole[c] = spin[c] + planet[c];
      flows(grid[0], draw, whole.data(), [&](int f, int64_t i, int64_t j, float v, float) { push[f * W * W + at(i, j)] = -v * s->inv[j * n + i]; });
      carry(spin, planet, push); mix(a, spin, old, float(drag));
    }
  }
  double fastest() const {  // m/s
    double m = 0;
#pragma omp parallel for reduction(max : m) collapse(2)
    for (int f = 0; f < 6; f++) for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) { V3 v = blow(f, i, j); m = std::max(m, dot(v, v)); }
    return std::sqrt(m);
  }
  V3 blow(int f, int64_t i, int64_t j) const {  // m/s at the middle of a cell
    const float* p = &stream[f * W * W + at(i, j)]; const double X = s->tm[i + H], Y = s->tm[j + H], q = 1 + X * X + Y * Y, h = 2 * Q / double(n) * R; const V3 d = unit(FACE_N[f] + FACE_U[f] * X + FACE_V[f] * Y);
    // grad p from its slopes along x and y: the two directions that are square to the grid lines.
    const V3 gx = (FACE_U[f] - FACE_N[f] * X) * (std::sqrt(q) / (1 + X * X)), gy = (FACE_V[f] - FACE_N[f] * Y) * (std::sqrt(q) / (1 + Y * Y));
    return cross(d, gx * (0.5 * (p[1] - p[-1]) / h) + gy * (0.5 * (p[W] - p[-W]) / h));
  }
  // Pressure / density that belongs to this wind (m2/s2): div grad (press + wind^2 / 2) = div((spin + f) grad stream).
  void pressure() {
    wind(3); fill(*s, spin); vector<float> whole(spin.size());
#pragma omp parallel for
    for (int64_t c = 0; c < int64_t(whole.size()); c++) whole[c] = spin[c] + planet[c];
    flows(grid[0], stream, whole.data(), [&](int f, int64_t i, int64_t j, float v, float) { grid[0].r[(f * n + j) * n + i] = v; });
    static vector<float> head; if (head.empty()) head.assign(spin.size(), 0); solve(head, 4);
#pragma omp parallel for collapse(2)
    for (int f = 0; f < 6; f++) for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) { V3 v = blow(f, i, j); int64_t c = f * W * W + at(i, j); press[c] = float(head[c] - 0.5 * dot(v, v)); }
    fill(*s, press);
  }
};
}  // namespace cw
