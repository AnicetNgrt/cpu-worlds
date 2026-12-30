#include "gas.hpp"
#include <omp.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>
namespace cw {
namespace {
constexpr int H = 3;  // border cells
constexpr double Q = 0.78539816339744830962;
using std::vector;

struct Shape {  // lengths and directions of the cells; the same on all six faces
  int64_t n, W; double R; vector<double> tm, te; vector<float> lx, inv;  // tangents at middles and edges, edge length over..., 1 / area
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

// Shallow water with T things carried along. Fields: thickness, velocity x y z, then what is carried, per unit of mass.
// Finite volumes, fifth order toward the wind, three-stage Runge-Kutta. Velocity is a vector in space, so cube edges need no special case.
template <int T> struct Layer {
  static constexpr int NV = 4 + T;
  std::shared_ptr<Shape> s; double c2, spin; int64_t n, W;
  vector<float> P[NV], U0[NV], K[NV];  // P has borders
  vector<float> hill;                  // pressure from the layer below, with borders; empty when there is none
  vector<float> edge[6][4];            // fluxes on the cube edges, shared by the two faces: (NV + 1) x n
  Layer(std::shared_ptr<Shape> shape, double wave, double spin_) : s(shape), c2(wave * wave), spin(spin_), n(shape->n), W(shape->W) {
    for (int v = 0; v < NV; v++) { P[v].assign(6 * W * W, 0); U0[v].assign(6 * n * n, 0); K[v].assign(6 * n * n, 0); }
    for (auto& f : edge) for (auto& e : f) e.resize((NV + 1) * n);
  }
  float* face(int v, int f) { return P[v].data() + f * W * W; }
  int64_t at(int64_t i, int64_t j) const { return (j + H) * W + i + H; }
  void fill(vector<float>& a) {
#pragma omp parallel for
    for (int f = 0; f < 6; f++) for (auto& g : s->ghosts[f]) {
      const float* p = a.data() + g.face * W * W; float v = 0;
      for (int m = 0; m < 4; m++) v += g.w[m] * p[g.from[m]];
      a[f * W * W + g.to] = v;
    }
  }
  // Fluxes through m edges. S: step across the edge. Z: step along the row of edges.
  static void sides(const float* q, int64_t S, int64_t Z, int64_t m, bool calm, float* L, float* R) {
#pragma omp simd
    for (int64_t i = 0; i < m; i++) {
      float a = q[i * Z - 3 * S], b = q[i * Z - 2 * S], c = q[i * Z - S], d = q[i * Z], e = q[i * Z + S], f = q[i * Z + 2 * S];
      L[i] = (2 * a - 13 * b + 47 * c + 27 * d - 3 * e) * (1 / 60.f); R[i] = (2 * f - 13 * e + 47 * d + 27 * c - 3 * b) * (1 / 60.f);
    }
    if (!calm) return;
    auto least = [](float x, float y) { return std::max(0.f, std::min(x, y)) + std::min(0.f, std::max(x, y)); };  // the smaller of two changes, 0 when they disagree
#pragma omp simd
    for (int64_t i = 0; i < m; i++) {  // no overshoot (after Suresh and Huynh 1997)
      float b = q[i * Z - 2 * S], c = q[i * Z - S], d = q[i * Z], e = q[i * Z + S], x = c + least(d - c, 4 * (c - b)), y = d + least(c - d, 4 * (d - e));
      L[i] = std::min(std::max(L[i], std::min(c, x)), std::max(c, x)); R[i] = std::min(std::max(R[i], std::min(d, y)), std::max(d, y));
    }
  }
  struct Row { const float *x, *y, *z; int64_t step; };  // direction across each edge; step 0: the same for all
  void flux(const float* const* p, int64_t S, int64_t Z, int64_t m, Row across, float* const* F, const float* hl, float* work) const {
    const float g = float(c2); float *L[NV], *R[NV];
    for (int v = 0; v < NV; v++) { L[v] = work + 2 * v * m; R[v] = L[v] + m; if (Z == 1) sides(p[v], S, 1, m, v == 0 || v >= 4, L[v], R[v]); else sides(p[v], S, Z, m, v == 0 || v >= 4, L[v], R[v]); }
    const float *h0 = L[0], *h1 = R[0], *x0 = L[1], *x1 = R[1], *y0 = L[2], *y1 = R[2], *z0 = L[3], *z1 = R[3]; float *mass = F[0], *press = F[NV];
    auto wind = [&](const float* nx, const float* ny, const float* nz, int64_t t) {
#pragma omp simd
      for (int64_t i = 0; i < m; i++) {
        float a = nx[i * t], b = ny[i * t], d = nz[i * t], ul = x0[i] * a + y0[i] * b + z0[i] * d, ur = x1[i] * a + y1[i] * b + z1[i] * d, h = 0.5f * (h0[i] + h1[i]), c = std::sqrt(g * h);
        float pl = 0.5f * g * h0[i] * h0[i], pr = 0.5f * g * h1[i] * h1[i], u = 0.5f * (ul + ur) - 0.5f * (pr - pl) / (h * c);
        press[i] = 0.5f * (pl + pr) - 0.5f * h * c * (ur - ul); mass[i] = u * (u > 0 ? h0[i] : h1[i]);
      }
    };
    if (across.step) wind(across.x, across.y, across.z, 1); else wind(across.x, across.y, across.z, 0);
    for (int v = 1; v < NV; v++) {
      const float *l = L[v], *r = R[v]; float* f = F[v];
#pragma omp simd
      for (int64_t i = 0; i < m; i++) f[i] = mass[i] * (mass[i] > 0 ? l[i] : r[i]);
    }
    if (hl) { float* f = F[NV + 1]; const float* q = hl;
#pragma omp simd
      for (int64_t i = 0; i < m; i++) f[i] = (7 * (q[i * Z - S] + q[i * Z]) - q[i * Z - 2 * S] - q[i * Z + S]) * (1 / 12.f);
    }
  }
  struct N3 { float x, y, z; };
  N3 across(int f, bool y, double t) const { V3 v = unit((y ? FACE_V[f] : FACE_U[f]) - FACE_N[f] * t); return {float(v.x), float(v.y), float(v.z)}; }
  void edges() {
#pragma omp parallel for collapse(2)
    for (int f = 0; f < 6; f++) for (int side = 0; side < 4; side++) {
      const float* p[NV]; float* F[NV + 2]; bool y = side > 1; int64_t start = at(side == 1 ? n : 0, side == 3 ? n : 0);
      for (int v = 0; v < NV; v++) p[v] = face(v, f) + start;
      for (int v = 0; v <= NV; v++) F[v] = edge[f][side].data() + v * n;
      N3 q = across(f, y, side & 1 ? 1 : -1);
      vector<float> work(2 * NV * n); flux(p, y ? W : 1, y ? 1 : W, n, {&q.x, &q.y, &q.z, 0}, F, nullptr, work.data());
    }
    for (int f = 0; f < 6; f++) for (int side = 0; side < 4; side++) {
      V3 out = (side > 1 ? FACE_V[f] : FACE_U[f]) * (side & 1 ? 1 : -1); int g = 0; while (dot(FACE_N[g], out) < 0.5) g++;
      if (g < f) continue;
      double au = dot(FACE_U[g], FACE_N[f]), av = dot(FACE_V[g], FACE_N[f]); int other = std::fabs(au) > 0.5 ? (au > 0) : 2 + (av > 0);
      V3 run = side > 1 ? FACE_U[f] : FACE_V[f], run2 = other > 1 ? FACE_U[g] : FACE_V[g]; bool turned = dot(run, run2) < 0;
      float sign = (side & 1) == (other & 1) ? -1.f : 1.f;
      for (int v = 0; v <= NV; v++) for (int64_t i = 0; i < n; i++) {
        float &a = edge[f][side][v * n + i], &b = edge[g][other][v * n + (turned ? n - 1 - i : i)], sg = v == NV ? 1.f : sign;
        a = 0.5f * (a + sg * b); b = sg * a;
      }
    }
  }
  void slopes() {  // K = change per second of thickness, momentum and carried mass
    for (auto& a : P) fill(a);
    edges();
#pragma omp parallel
    {
      vector<float> bx((NV + 2) * (n + 1)), by((NV + 2) * n), bt((NV + 2) * n); float *FX[NV + 2], *FD[NV + 2], *FU[NV + 2];
      for (int v = 0; v < NV + 2; v++) FX[v] = &bx[v * (n + 1)], FD[v] = &by[v * n], FU[v] = &bt[v * n];
      vector<float> nx(n + 1), ny(n + 1), nz(n + 1), work(2 * NV * (n + 1)), side(2 * n);
#pragma omp for collapse(2) schedule(dynamic)
      for (int f = 0; f < 6; f++) for (int64_t block = 0; block < 32; block++) {
        int64_t j0 = block * n / 32, j1 = (block + 1) * n / 32; const float* hl = hill.empty() ? nullptr : hill.data() + f * W * W;
        for (int64_t i = 0; i <= n; i++) { N3 q = across(f, false, s->te[i]); nx[i] = q.x; ny[i] = q.y; nz[i] = q.z; }
        auto rowflux = [&](int64_t j, float** F) {
          const float* p[NV]; for (int v = 0; v < NV; v++) p[v] = face(v, f) + at(0, j);
          N3 q = across(f, true, s->te[j]);
          flux(p, W, 1, n, {&q.x, &q.y, &q.z, 0}, F, hl ? hl + at(0, j) : nullptr, work.data());
          if (j == 0 || j == n) for (int v = 0; v <= NV; v++) std::copy_n(&edge[f][j ? 3 : 2][v * n], n, F[v]);
        };
        rowflux(j0, FD);
        for (int64_t j = j0; j < j1; j++) {
          rowflux(j + 1, FU);
          const float* p[NV]; for (int v = 0; v < NV; v++) p[v] = face(v, f) + at(0, j);
          flux(p, 1, 1, n + 1, {nx.data(), ny.data(), nz.data(), 1}, FX, hl ? hl + at(0, j) : nullptr, work.data());
          for (int v = 0; v <= NV; v++) FX[v][0] = edge[f][0][v * n + j], FX[v][n] = edge[f][1][v * n + j];
          N3 d = across(f, true, s->te[j]), u = across(f, true, s->te[j + 1]);
          const float *lx = &s->lx[j * (n + 1)], *inv = &s->inv[j * n]; float* k[NV]; for (int v = 0; v < NV; v++) k[v] = &K[v][(f * n + j) * n];
          const float g = float(c2), w2 = float(2 * spin); V3 N = FACE_N[f] + FACE_V[f] * s->tm[j + H], A = FACE_U[f]; const double* tm = &s->tm[H]; const float* L = s->lx.data();
          float *low = side.data(), *high = low + n; for (int64_t i = 0; i < n; i++) low[i] = L[i * (n + 1) + j], high[i] = L[i * (n + 1) + j + 1];
          const float *ax = nx.data(), *ay = ny.data(), *az = nz.data(), *h0 = hl ? hl + at(0, j) : nullptr;
          for (int v = 0; v < NV; v++) {
            const float *x = FX[v], *b = FD[v], *t = FU[v]; float* o = k[v];
#pragma omp simd
            for (int64_t i = 0; i < n; i++) o[i] = (x[i] * lx[i] - x[i + 1] * lx[i + 1] + b[i] * low[i] - t[i] * high[i]) * inv[i];
          }
          const float *q0 = p[0], *q1 = p[1], *q2 = p[2], *q3 = p[3], *px = FX[NV], *pb = FD[NV], *pt = FU[NV], *hx = FX[NV + 1], *hb = FD[NV + 1], *ht = FU[NV + 1]; float *k1 = k[1], *k2 = k[2], *k3 = k[3];
#pragma omp simd
          for (int64_t i = 0; i < n; i++) {
            float e = lx[i + 1] * inv[i], w = lx[i] * inv[i], up = high[i] * inv[i], dn = low[i] * inv[i];
            float h = q0[i], pc = 0.5f * g * h * h, pe = px[i + 1] - pc, pw = px[i] - pc, pu = pt[i] - pc, pd = pb[i] - pc;
            if (h0) { float c = h0[i]; pe += h * (hx[i + 1] - c); pw += h * (hx[i] - c); pu += h * (ht[i] - c); pd += h * (hb[i] - c); }
            pe *= e; pw *= w; pu *= up; pd *= dn;
            float t = float(tm[i]), X = float(N.x) + float(A.x) * t, Y = float(N.y) + float(A.y) * t, Z = float(N.z) + float(A.z) * t, r = 1 / std::sqrt(X * X + Y * Y + Z * Z); X *= r; Y *= r; Z *= r;
            float cor = w2 * Z * h, vx = q1[i], vy = q2[i], vz = q3[i];
            k1[i] += pw * ax[i] - pe * ax[i + 1] + pd * d.x - pu * u.x - cor * (Y * vz - Z * vy);
            k2[i] += pw * ay[i] - pe * ay[i + 1] + pd * d.y - pu * u.y - cor * (Z * vx - X * vz);
            k3[i] += pw * az[i] - pe * az[i + 1] + pd * d.z - pu * u.z - cor * (X * vy - Y * vx);
          }
          for (int v = 0; v < NV + 2; v++) std::swap(FD[v], FU[v]);
        }
      }
    }
  }
  void step(double dt) {
    static constexpr float A[3] = {1, 0.25f, 2 / 3.f};
    for (int stage = 0; stage < 3; stage++) {
      if (stage == 0) each([&](int, int64_t, int64_t, int64_t a, int64_t b) { float h = P[0][a]; U0[0][b] = h; for (int v = 1; v < NV; v++) U0[v][b] = h * P[v][a]; });
      slopes();
      const float a = A[stage], d = float(dt) * a;
      each([&](int f, int64_t i, int64_t j, int64_t p, int64_t q) {
        float h0 = P[0][p], h = std::max((1 - a) * U0[0][q] + a * h0 + d * K[0][q], 1e-3f), r = 1 / h, u[NV]; P[0][p] = h;
        for (int v = 1; v < NV; v++) u[v] = ((1 - a) * U0[v][q] + a * h0 * P[v][p] + d * K[v][q]) * r;
        double ta = s->tm[i + H], tb = s->tm[j + H]; const V3 &N = FACE_N[f], &A2 = FACE_U[f], &B = FACE_V[f];
        float X = float(N.x + A2.x * ta + B.x * tb), Y = float(N.y + A2.y * ta + B.y * tb), Z = float(N.z + A2.z * ta + B.z * tb), m = (u[1] * X + u[2] * Y + u[3] * Z) / (X * X + Y * Y + Z * Z);
        P[1][p] = u[1] - m * X; P[2][p] = u[2] - m * Y; P[3][p] = u[3] - m * Z; for (int v = 4; v < NV; v++) P[v][p] = u[v];
      });
    }
  }
  template <class F> void each(F f) {  // f(face, i, j, cell with border, cell without)
#pragma omp parallel for collapse(2) schedule(dynamic, 16)
    for (int k = 0; k < 6; k++) for (int64_t j = 0; j < n; j++) {
      int64_t a = k * W * W + at(0, j), b = (k * n + j) * n;
#pragma omp simd
      for (int64_t i = 0; i < n; i++) f(k, i, j, a + i, b + i);
    }
  }
  double fastest() {
    double m = 0;
#pragma omp parallel for reduction(max : m)
    for (int64_t a = 0; a < int64_t(P[0].size()); a++) m = std::max<double>(m, P[1][a] * P[1][a] + P[2][a] * P[2][a] + P[3][a] * P[3][a]);
    return std::sqrt(m);
  }
};

// Reads a field of wide cells (borders filled) on cells `ratio` times narrower, borders included. Cubic, so that no edges of the wide cells remain.
void spread(vector<float>& wide, int64_t n, vector<float>& fine, int64_t ratio) {
  const int64_t W = n + 2 * H, m = n * ratio, M = m + 2 * H; fine.resize(6 * M * M);
  struct Tap { int64_t at; float w[4]; }; vector<Tap> tap(M);
  for (int64_t i = 0; i < M; i++) {
    double x = (double(i - H) + 0.5) / double(ratio) - 0.5 + H, t = x - std::floor(x); tap[i].at = int64_t(std::floor(x)) - 1;
    const double w[4] = {t * (-0.5 + t * (1 - 0.5 * t)), 1 + t * t * (-2.5 + 1.5 * t), t * (0.5 + t * (2 - 1.5 * t)), t * t * (-0.5 + 0.5 * t)}; for (int k = 0; k < 4; k++) tap[i].w[k] = float(w[k]);
  }
  for (int f = 0; f < 6; f++) for (int64_t j = 0; j < H; j++) for (int64_t i = 0; i < H; i++) for (int c = 0; c < 4; c++)  // the corners of the border belong to no face: nearest inside value
    wide[f * W * W + (c & 2 ? n + H + j : j) * W + (c & 1 ? n + H + i : i)] = wide[f * W * W + (c & 2 ? n + H - 1 : H) * W + (c & 1 ? n + H - 1 : H)];
#pragma omp parallel for collapse(2) schedule(dynamic, 16)
  for (int f = 0; f < 6; f++) for (int64_t j = 0; j < M; j++) {
    vector<float> row(W); const Tap& v = tap[j]; const float* q = &wide[(f * W + v.at) * W]; float* o = &fine[(f * M + j) * M];
#pragma omp simd
    for (int64_t i = 0; i < W; i++) row[i] = v.w[0] * q[i] + v.w[1] * q[W + i] + v.w[2] * q[2 * W + i] + v.w[3] * q[3 * W + i];
    for (int64_t i = 0; i < M; i++) { const Tap& u = tap[i]; const float* r = &row[u.at]; o[i] = u.w[0] * r[0] + u.w[1] * r[1] + u.w[2] * r[2] + u.w[3] * r[3]; }
  }
}

struct Storm { V3 at; double age, fuel; };
enum { ICE = 4, HAZE, FUEL };
constexpr const char* TOP[] = {"gas_thick", "gas_x", "gas_y", "gas_z", "gas_ice", "gas_haze", "gas_fuel"};
constexpr const char* DEEP[] = {"gas_deep_thick", "gas_deep_x", "gas_deep_y", "gas_deep_z"};

// Calls f(cell with border, distance / radius) for the cells of a layer around a point.
template <int T, class F> void around(Layer<T>& l, V3 c, double radius, F f) {
  for (int k = 0; k < 6; k++) {
    double d = dot(c, FACE_N[k]); if (d < 0.3) continue;
    double r = radius / l.s->R / Q * l.n / 2 * 1.5 + 1, x = (std::atan(dot(c, FACE_U[k]) / d) / Q + 1) * l.n / 2, y = (std::atan(dot(c, FACE_V[k]) / d) / Q + 1) * l.n / 2;
    for (int64_t j = std::max<int64_t>(0, int64_t(y - r)); j < std::min<int64_t>(l.n, int64_t(y + r) + 1); j++)
      for (int64_t i = std::max<int64_t>(0, int64_t(x - r)); i < std::min<int64_t>(l.n, int64_t(x + r) + 1); i++) {
        double q = length(l.s->dir(k, i, j) - c) * l.s->R / radius;
        if (q < 1) f(k * l.W * l.W + l.at(i, j), q);
      }
  }
}
// A layer may be wider than the world it is kept in: it is spread on saving, and averaged on loading.
template <int T> void load(Layer<T>& l, World& w, const char* const* names) {
  const int64_t r = w.grid.n / l.n;
  for (int v = 0; v < 4 + T; v++) { auto a = w.field(names[v]); l.each([&, v](int f, int64_t i, int64_t j, int64_t p, int64_t) { float s = 0; for (int64_t y = 0; y < r; y++) for (int64_t x = 0; x < r; x++) s += a[(f * w.grid.n + j * r + y) * w.grid.n + i * r + x]; l.P[v][p] = s / float(r * r); }); }
}
template <int T> void save(Layer<T>& l, World& w, const char* const* names) {
  const int64_t n = w.grid.n, M = n + 2 * H; vector<float> fine;
  for (int v = 0; v < 4 + T; v++) {
    l.fill(l.P[v]); spread(l.P[v], l.n, fine, n / l.n); auto a = w.field(names[v]);
#pragma omp parallel for
    for (int64_t k = 0; k < 6 * n; k++) std::copy_n(&fine[(k / n * M + k % n + H) * M + H], n, &a[k * n]);
  }
}
}  // namespace

void gas(World& world, World& base, const GasRules& R, double rotations) {
  const int64_t n = world.grid.n; const double day = 2 * 3.14159265358979 / R.spin, radius = world.grid.radius;
  auto shape = std::make_shared<Shape>(n, radius);
  // The deep air is smooth and its waves are fast: wide cells are enough and save most of the time.
  auto shape2 = std::make_shared<Shape>(world.grid.level ? 256 : 128, radius); Layer<3> top(shape, R.wave, R.spin); Layer<0> deep(shape2, R.wave_deep, R.spin);
  if (world.has(TOP[0])) { load(top, world, TOP); load(deep, base, DEEP); }
  else {
    top.each([&](int f, int64_t i, int64_t j, int64_t p, int64_t) { top.P[0][p] = 1; top.P[ICE][p] = 0.5f; top.P[FUEL][p] = float(0.9 + 1e-3 * disturbance(1, f, i, j)); });
    std::fill(deep.P[0].begin(), deep.P[0].end(), 1.f);
  }
  top.hill.assign(top.P[0].size(), 0);
  const double cell = radius * 2 * Q / n / std::sqrt(2.0), cell2 = cell * double(n) / double(deep.n);
  vector<Storm> storms; double time = 0, end = rotations * day, next = 0, heat = 0, behind = 0; int64_t steps = 0, born = 0; auto clock = std::chrono::steady_clock::now(); double fast = top.fastest(), fast2 = deep.fastest();
  while (time < end) {
    double dt = std::min(0.7 * cell / (R.wave * 1.5 + fast), end - time), most = 0.72 * cell2 / (R.wave_deep + fast2);
    if (behind + dt > 0.5 * most) {  // the deep air catches up
      behind += dt; int parts = int(std::ceil(behind / most)); for (int k = 0; k < parts; k++) deep.step(behind / parts);
      behind = 0; deep.fill(deep.P[0]); spread(deep.P[0], deep.n, top.hill, n / deep.n); const float c2 = float(R.wave_deep * R.wave_deep);
#pragma omp parallel for
      for (int64_t a = 0; a < int64_t(top.hill.size()); a++) top.hill[a] = c2 * (top.hill[a] - 1);
    } else behind += dt;
    top.step(dt); time += dt; steps++;
    // Storms rise. They carry air, fresh ice and momentum of the place they stand in, and use up its warm damp air.
#pragma omp parallel for schedule(dynamic)
    for (size_t k = 0; k < storms.size(); k++) {
      Storm& s = storms[k]; double part = dt / (R.storm_time * day) * s.fuel; V3 go{0, 0, 0}; double sum = 0;
      around(top, s.at, 2 * R.storm_radius, [&](int64_t a, double q) {
        double w = (1 - q * q) * (1 - q * q); float dh = float(R.storm_mass * part * w), h = top.P[0][a], m = 1 / (h + dh);
#pragma omp atomic
        top.P[0][a] += dh;
        top.P[ICE][a] = (top.P[ICE][a] * h + dh) * m; top.P[HAZE][a] *= h * m; top.P[FUEL][a] *= float(1 - 4 * w * dt / (R.storm_time * day));
        go = go + V3{top.P[1][a], top.P[2][a], top.P[3][a]} * w; sum += w;
      });
      // In the deep, air rises in the middle and sinks around it, in equal amounts: a storm stirs, it does not pump air from pole to pole.
      around(deep, s.at, std::max(2 * R.storm_radius, 5 * 2 * Q * radius / double(deep.n)), [&](int64_t a, double q) {
        double w = (1 - q * q) * (1 - q * q) * (1 - 4 * q * q);
#pragma omp atomic
        deep.P[0][a] -= float(R.hurry * R.storm_deep * part * w);
      });
      if (sum > 0) s.at = unit(s.at + go * (dt / sum / radius));
      s.age += dt;
    }
    std::erase_if(storms, [&](const Storm& s) { return s.age > R.storm_time * day; });
    // Slow changes, and the search for the next storms: the most charged cell of every block of about one anvil.
    double m1 = 0, m2 = 0;
#pragma omp parallel for collapse(2) reduction(+ : m1, m2)
    for (int f = 0; f < 6; f++) for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) { double a = 1 / shape->inv[j * n + i]; int64_t p = f * top.W * top.W + top.at(i, j); m1 += a * top.P[0][p]; }
#pragma omp parallel for collapse(2) reduction(+ : m2)
    for (int f = 0; f < 6; f++) for (int64_t j = 0; j < deep.n; j++) for (int64_t i = 0; i < deep.n; i++) m2 += deep.P[0][f * deep.W * deep.W + deep.at(i, j)] / shape2->inv[j * deep.n + i];
    const double all = 4 * 3.14159265358979 * radius * radius; m1 /= all; m2 /= all;
    const float cool = float(dt / day / R.cooling), drag = float(dt / day / R.drag), snow = float(dt / day / R.snowfall), sun = float(dt / day / R.sunburn), charge = float(dt / day / R.charge), over1 = float(1 - m1), over2 = float(1 - m2);
    top.each([&](int f, int64_t i, int64_t j, int64_t p, int64_t) {
      float h = top.P[0][p]; double ta = shape->tm[i + H], tb = shape->tm[j + H]; const V3 &N = FACE_N[f], &A = FACE_U[f], &B = FACE_V[f];
      float r2 = float(1 + ta * ta + tb * tb), z = float(N.z + A.z * ta + B.z * tb), sin2 = z * z / r2;
      top.P[0][p] = h + cool * (1 - h) + over1;
      // Thick layer: its top is high and cold, ammonia freezes. Thin layer: the air sank and warmed, the ice is gone.
      float want = std::min(std::max(0.5f + 1.1f * (h - 1), 0.f), 1.f);
      top.P[ICE][p] += snow * (want - top.P[ICE][p]);
      top.P[HAZE][p] += sun * std::sqrt(1 - sin2) * (1 - top.P[HAZE][p]);
      top.P[FUEL][p] += charge * (0.8f + 0.4f * sin2);  // more inner heat escapes near the poles, as on Jupiter
    });
    deep.each([&](int, int64_t, int64_t, int64_t p, int64_t) { deep.P[0][p] += drag * (1 - deep.P[0][p]) + over2; for (int v = 1; v < 4; v++) deep.P[v][p] *= 1 - drag; });
    const int64_t block = std::max<int64_t>(2, int64_t(1.5 * R.storm_radius / (radius * 2 * Q / n))), many = n / block; vector<Storm> found(6 * many * many);
#pragma omp parallel for schedule(static)
    for (int64_t k = 0; k < 6 * many * many; k++) {
      int f = int(k / (many * many)); int64_t bi = k % many, bj = k / many % many; float best = 0; int64_t x = 0, y = 0;
      for (int64_t j = bj * n / many; j < (bj + 1) * n / many; j++) for (int64_t i = bi * n / many; i < (bi + 1) * n / many; i++) {
        int64_t p = f * top.W * top.W + top.at(i, j); float v = top.P[FUEL][p] - (0.6f + 0.4f * top.P[0][p]);  // a thick cold lid holds storms back
        if (v > best) best = v, x = i, y = j;
      }
      if (best > 0) found[k] = {shape->dir(f, x, y), 0, best};
    }
    // Inner heat pays for every storm, so only so many can start. The most charged places go first.
    const double reach = 2.3 * R.storm_radius; heat = std::min(heat + dt / day / R.charge * all / (reach * reach), 20.0);
    std::erase_if(found, [](const Storm& s) { return s.fuel <= 0; });
    std::sort(found.begin(), found.end(), [](const Storm& a, const Storm& b) { return a.fuel > b.fuel; });
    for (auto& s : found) {
      if (heat < 1) break;
      bool free = true; for (auto& o : storms) if (length(o.at - s.at) * radius < 2 * R.storm_radius) { free = false; break; }
      if (free) storms.push_back({s.at, 0, 1}), born++, heat--;
    }
    fast = top.fastest(); fast2 = deep.fastest();
    if (time >= next || time >= end) {
      double e1 = 0, e2 = 0, z2 = 0; int64_t bands = 256; vector<double> zu(bands), zd(bands), zw(bands), zv(bands);
      auto sum = [&](auto& l, vector<double>& u, vector<double>& w, double& e) { for (int f = 0; f < 6; f++) for (int64_t j = 0; j < l.n; j++) for (int64_t i = 0; i < l.n; i++) {
        V3 d = l.s->dir(f, i, j); int64_t p = f * l.W * l.W + l.at(i, j); double a = 1 / l.s->inv[j * l.n + i] / all; V3 v{l.P[1][p], l.P[2][p], l.P[3][p]};
        int b = std::clamp(int((d.z + 1) * double(bands) / 2), 0, int(bands) - 1); u[b] += a * dot(v, Grid::east(d)); w[b] += a; e += a * dot(v, v);
      } };
      sum(top, zu, zw, e1); sum(deep, zd, zv, e2);
      double lo = 0, hi = 0; int turns = 0; double last = 0; for (int b = 0; b < bands; b++) { double u = zd[b] / zv[b]; z2 += zv[b] * u * u; lo = std::min(lo, zu[b] / zw[b]); hi = std::max(hi, zu[b] / zw[b]); if (std::fabs(u) > 1) { if (u * last < 0) turns++; last = u; } }
      printf("rotation %7.1f  top %5.1f m/s rms %5.1f max, zonal %6.1f..%5.1f  deep %5.1f rms, zonal share %.2f, changes of side %d  storms %zu born %lld  mass %+.1e %+.1e  %.0f s\n", time / day, std::sqrt(e1), fast, lo, hi, std::sqrt(e2), z2 / std::max(e2, 1e-9), turns, storms.size(), (long long)born, m1 - 1, m2 - 1, std::chrono::duration<double>(std::chrono::steady_clock::now() - clock).count()); fflush(stdout);
      next = time + std::max(day, end / 40); save(top, world, TOP); save(deep, base, DEEP);
    }
  }
}

void gas_finer(World& from, World& to) {
  Layer<3> l(std::make_shared<Shape>(from.grid.n, from.grid.radius), 1, 1); load(l, from, TOP); save(l, to, TOP);
}
}  // namespace cw
