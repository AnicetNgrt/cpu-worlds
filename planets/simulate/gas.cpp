#include "gas.hpp"
#include <chrono>
#include <cstdio>
#include "gas_deep.hpp"
namespace cw {
namespace {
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
    for (auto& a : P) fill(*s, a);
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
void spread(const vector<float>& wide, int64_t n, vector<float>& fine, int64_t ratio) {
  if (ratio == 1) { fine = wide; return; }
  const int64_t W = n + 2 * H, m = n * ratio, M = m + 2 * H; fine.resize(6 * M * M);
  struct Tap { int64_t at; float w[4]; }; vector<Tap> tap(M);
  for (int64_t i = 0; i < M; i++) {
    double x = (double(i - H) + 0.5) / double(ratio) - 0.5 + H, t = x - std::floor(x); tap[i].at = int64_t(std::floor(x)) - 1;
    const double w[4] = {t * (-0.5 + t * (1 - 0.5 * t)), 1 + t * t * (-2.5 + 1.5 * t), t * (0.5 + t * (2 - 1.5 * t)), t * t * (-0.5 + 0.5 * t)}; for (int k = 0; k < 4; k++) tap[i].w[k] = float(w[k]);
  }
#pragma omp parallel for collapse(2) schedule(dynamic, 16)
  for (int f = 0; f < 6; f++) for (int64_t j = 0; j < M; j++) {
    vector<float> row(W); const Tap& v = tap[j]; const float* q = &wide[(f * W + v.at) * W]; float* o = &fine[(f * M + j) * M];
#pragma omp simd
    for (int64_t i = 0; i < W; i++) row[i] = v.w[0] * q[i] + v.w[1] * q[W + i] + v.w[2] * q[2 * W + i] + v.w[3] * q[3 * W + i];
    for (int64_t i = 0; i < M; i++) { const Tap& u = tap[i]; const float* r = &row[u.at]; o[i] = u.w[0] * r[0] + u.w[1] * r[1] + u.w[2] * r[2] + u.w[3] * r[3]; }
  }
}

enum { ICE = 4, HAZE, FUEL };
constexpr const char* TOP[] = {"gas_thick", "gas_x", "gas_y", "gas_z", "gas_ice", "gas_haze", "gas_fuel"};

// Fields of a world, on cells as wide as the simulation's: spread on saving, averaged on loading.
void load(vector<float>& p, int64_t n, World& w, const char* name) {
  const int64_t r = w.grid.n / n, W = n + 2 * H; auto a = w.field(name);
#pragma omp parallel for
  for (int64_t k = 0; k < 6 * n; k++) for (int64_t i = 0; i < n; i++) { float s = 0; for (int64_t y = 0; y < r; y++) for (int64_t x = 0; x < r; x++) s += a[(k * r + y) * w.grid.n + i * r + x]; p[(k / n * W + k % n + H) * W + H + i] = s / float(r * r); }
}
void save(const Shape& s, vector<float>& p, World& w, const char* name) {
  const int64_t n = w.grid.n, M = n + 2 * H; vector<float> fine; fill(s, p); spread(p, s.n, fine, n / s.n); auto a = w.field(name);
#pragma omp parallel for
  for (int64_t k = 0; k < 6 * n; k++) std::copy_n(&fine[(k / n * M + k % n + H) * M + H], n, &a[k * n]);
}

struct Storm { V3 at; double age, fuel; };
struct Storms {
  const GasRules& R; double radius, day, heat = 0; int64_t born = 0; vector<Storm> now;
  Storms(const GasRules& r, double radius_) : R(r), radius(radius_), day(2 * 3.14159265358979 / r.spin) {}
  // Calls f(cell with border, distance / reach) for the cells around a point.
  template <class F> void around(const Shape& s, V3 c, double reach, F f) const {
    for (int k = 0; k < 6; k++) {
      double d = dot(c, FACE_N[k]); if (d < 0.3) continue;
      const double n = double(s.n), r = reach / radius / Q * n / 2 * 1.5 + 1, x = (std::atan(dot(c, FACE_U[k]) / d) / Q + 1) * n / 2, y = (std::atan(dot(c, FACE_V[k]) / d) / Q + 1) * n / 2;
      for (int64_t j = std::max<int64_t>(0, int64_t(y - r)); j < std::min<int64_t>(s.n, int64_t(y + r) + 1); j++)
        for (int64_t i = std::max<int64_t>(0, int64_t(x - r)); i < std::min<int64_t>(s.n, int64_t(x + r) + 1); i++) { double q = length(s.dir(k, i, j) - c) * radius / reach; if (q < 1) f((k * s.W + j + H) * s.W + H + i, q); }
    }
  }
  // How the storms draw the deep air together: air rises in the middle and sinks around it, in equal amounts. A storm stirs, it does not pump.
  void stir(const Deep& d, vector<float>& draw) const {
    draw.assign(d.spin.size(), 0); const double reach = std::max(2 * R.storm_radius, 5 * 2 * Q * radius / double(d.n)), rate = R.hurry * R.storm_deep / (R.storm_time * day);
    for (auto& s : now) around(*d.s, s.at, reach, [&](int64_t a, double q) { draw[a] += float(rate * s.fuel * reach * reach / 16 * std::pow(1 - q * q, 4)); });
  }
  void pass(double dt) { for (auto& s : now) s.age += dt; std::erase_if(now, [&](const Storm& s) { return s.age > R.storm_time * day; }); }
  // Inner heat pays for every storm, so only so many can start. The most charged places go first: charge(cell with border) above 0 is ready.
  template <class F> void start(const Shape& s, double dt, F charge) {
    const int64_t n = s.n, many = n / std::max<int64_t>(2, int64_t(1.5 * R.storm_radius / (radius * 2 * Q / double(n)))); vector<Storm> found(6 * many * many);
#pragma omp parallel for schedule(static)
    for (int64_t k = 0; k < 6 * many * many; k++) {
      int f = int(k / (many * many)); int64_t bi = k % many, bj = k / many % many; float best = 0; int64_t x = 0, y = 0;
      for (int64_t j = bj * n / many; j < (bj + 1) * n / many; j++) for (int64_t i = bi * n / many; i < (bi + 1) * n / many; i++) { float v = charge((f * s.W + j + H) * s.W + H + i); if (v > best) best = v, x = i, y = j; }
      if (best > 0) found[k] = {s.dir(f, x, y), 0, best};
    }
    const double reach = 2.3 * R.storm_radius; heat = std::min(heat + dt / day / R.charge * 4 * 3.14159265358979 * radius * radius / (reach * reach), 20.0);
    std::erase_if(found, [](const Storm& a) { return a.fuel <= 0; }); std::sort(found.begin(), found.end(), [](const Storm& a, const Storm& b) { return a.fuel > b.fuel; });
    for (auto& f : found) {
      if (heat < 1) break;
      bool free = true; for (auto& o : now) if (length(o.at - f.at) * radius < 2 * R.storm_radius) { free = false; break; }
      if (free) now.push_back({f.at, 0, 1}), born++, heat--;
    }
  }
};

// Mean eastward wind in 256 rings of equal area, and all the energy.
struct Winds {
  vector<double> east = vector<double>(256), area = vector<double>(256); double all = 0;
  template <class F> Winds(const Shape& s, F wind) {
    double total = 0; for (int f = 0; f < 6; f++) for (int64_t j = 0; j < s.n; j++) for (int64_t i = 0; i < s.n; i++) { V3 d = s.dir(f, i, j), v = wind(f, i, j); double a = 1 / s.inv[j * s.n + i]; int b = std::clamp(int((d.z + 1) * 128), 0, 255); east[b] += a * dot(v, Grid::east(d)); area[b] += a; all += a * dot(v, v); total += a; }
    for (int b = 0; b < 256; b++) east[b] /= area[b], area[b] /= total; all /= total;
  }
  void print(const char* name) const {
    double z = 0, last = 0, lo = 0, hi = 0; int jets = 0; for (int b = 0; b < 256; b++) { double u = east[b]; z += area[b] * u * u; lo = std::min(lo, u); hi = std::max(hi, u); if (std::fabs(u) > 2) { if (u > 0 && last <= 0) jets++; last = u; } }
    printf("  %s %5.1f m/s, bands %5.1f..%5.1f, share of bands %.2f, eastward jets %d", name, std::sqrt(all), lo, hi, z / std::max(all, 1e-9), jets);
  }
};
}  // namespace

void gas_spin_up(World& base, const GasRules& R, double rotations) {
  Deep deep(256, base.grid.radius, R.spin); Storms storms(R, base.grid.radius); const Shape& s = *deep.s; const double day = storms.day, cell = base.grid.radius * 2 * Q / 256 / std::sqrt(2.0);
  vector<float> fuel(deep.spin.size()), stir; if (base.has("gas_deep_spin")) { load(deep.spin, 256, base, "gas_deep_spin"); load(fuel, 256, base, "gas_fuel"); }
  else
    for (int f = 0; f < 6; f++) for (int64_t j = 0; j < 256; j++) for (int64_t i = 0; i < 256; i++) fuel[(f * deep.W + j + H) * deep.W + H + i] = float(0.9 + 1e-3 * disturbance(1, f, i, j));
  auto clock = std::chrono::steady_clock::now(); double time = 0, end = rotations * day, next = 0; deep.wind(8);
  while (time < end) {
    const double dt = std::min({0.7 * cell / std::max(deep.fastest(), 1.0), day / 12, end - time}); storms.stir(deep, stir); deep.step(dt, stir, 1 / (R.drag * day), {&fuel}); time += dt;
    for (auto& t : storms.now) { FacePoint p = locate(t.at); int64_t i = std::clamp<int64_t>(int64_t((p.a + 1) * 128), 0, 255), j = std::clamp<int64_t>(int64_t((p.b + 1) * 128), 0, 255); t.at = unit(t.at + deep.blow(p.face, i, j) * (dt / base.grid.radius)); storms.around(s, t.at, 2 * R.storm_radius, [&](int64_t a, double q) { double w = 1 - q * q; fuel[a] *= float(std::exp(-4 * w * w * dt / (R.storm_time * day))); }); }
    storms.pass(dt); const float charge = float(dt / day / R.charge), full = float(4 * R.spin * R.spin);
#pragma omp parallel for
    for (int64_t a = 0; a < int64_t(fuel.size()); a++) fuel[a] += charge * (0.8f + 0.4f * deep.planet[a] * deep.planet[a] / full);  // more inner heat escapes near the poles, as on Jupiter
    storms.start(s, dt, [&](int64_t a) { return fuel[a] - 1; });
    if (time >= next || time >= end) {
      printf("rotation %7.1f", time / day); Winds(s, [&](int f, int64_t i, int64_t j) { return deep.blow(f, i, j); }).print("deep"); printf("  storms %zu  %.0f s\n", storms.now.size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - clock).count()); fflush(stdout);
      next = time + std::max(day, end / 40); save(s, deep.spin, base, "gas_deep_spin"); save(s, fuel, base, "gas_fuel");
    }
  }
}

void gas_oval(World& base, const GasRules& R) {
  const double a = R.oval_latitude * 3.14159265358979 / 180, rate = 2 * R.oval_wind / R.oval_radius * std::exp(0.5); const V3 at{std::cos(a), 0, std::sin(a)}; auto spin = base.field("gas_deep_spin"); double sum = 0;
  // A round storm with wind rising to its rim and falling outside, and no spin in total.
  for (int64_t c = 0; c < base.grid.cells; c++) { const V3 d = base.grid.middle(c); const double q = length(d - at) * base.grid.radius / R.oval_radius; if (dot(d, at) > 0) spin[c] -= float(rate * (1 - 0.5 * q * q) * std::exp(-0.5 * q * q)); sum += spin[c]; }
  for (float& s : spin) s -= float(sum / double(base.grid.cells));
}

void gas(World& world, World& base, const GasRules& R, double rotations) {
  const int64_t n = world.grid.n; const double radius = world.grid.radius; Storms storms(R, radius); const double day = storms.day;
  auto shape = std::make_shared<Shape>(n, radius); Layer<3> top(shape, R.wave, R.spin); Deep deep(256, radius, R.spin); if (base.has("gas_deep_spin")) load(deep.spin, 256, base, "gas_deep_spin"); deep.wind(8);
  // Friction slows the winds above the clouds, so air rises slowly where the deep air turns against the planet and sinks where it turns with it.
  vector<float> lift, rise(deep.spin.size());
  auto under = [&] {
    deep.pressure(); spread(deep.press, deep.n, top.hill, n / deep.n); const double f2 = 4 * R.spin * R.spin;
#pragma omp parallel for
    for (int64_t a = 0; a < int64_t(rise.size()); a++) rise[a] = float(-R.lift * deep.spin[a] * deep.planet[a] / (deep.planet[a] * deep.planet[a] + 0.02 * f2));
    fill(*deep.s, rise); spread(rise, deep.n, lift, n / deep.n);
  };
  under();
  // Thick layer: its top is high and cold, ammonia freezes. Thin layer: the air sank and warmed, the ice is gone. Fresh air also thins the brown haze.
  auto ice = [&](int64_t p) { return std::clamp(0.5f + 1.1f * (top.P[0][p] - 1) + lift[p], 0.f, 1.f); };
  auto haze = [&](int64_t p, float sin2) { return std::sqrt(1 - sin2) * std::clamp(0.6f - lift[p], 0.1f, 1.f); };
  auto slant = [&](int f, int64_t i, int64_t j) { double z = shape->dir(f, i, j).z; return float(z * z); };
  if (world.has(TOP[0])) for (int v = 0; v < 7; v++) load(top.P[v], n, world, TOP[v]);
  else {  // the cloud layer starts even, moving with the deep air
    vector<float> v[3], fine; for (auto& a : v) a.assign(deep.spin.size(), 0);
    for (int f = 0; f < 6; f++) for (int64_t j = 0; j < deep.n; j++) for (int64_t i = 0; i < deep.n; i++) { V3 u = deep.blow(f, i, j); int64_t a = (f * deep.W + j + H) * deep.W + H + i; v[0][a] = float(u.x); v[1][a] = float(u.y); v[2][a] = float(u.z); }
    for (int k = 0; k < 3; k++) { fill(*deep.s, v[k]); spread(v[k], deep.n, top.P[1 + k], n / deep.n); }
    if (base.has("gas_fuel")) load(top.P[FUEL], n, base, "gas_fuel");
    std::fill(top.P[0].begin(), top.P[0].end(), 1.f); top.each([&](int f, int64_t i, int64_t j, int64_t p, int64_t) { top.P[ICE][p] = ice(p); top.P[HAZE][p] = haze(p, slant(f, i, j)); });
  }
  const double cell = radius * 2 * Q / double(n) / std::sqrt(2.0), cell2 = cell * double(n) / double(deep.n); vector<float> stir;
  double time = 0, end = rotations * day, next = 0, behind = 0, fast = top.fastest(), fast2 = deep.fastest(); auto clock = std::chrono::steady_clock::now();
  while (time < end) {
    const double dt = std::min(0.7 * cell / (R.wave * 1.5 + fast), end - time), most = std::min(0.7 * cell2 / std::max(fast2, 1.0), day / 24); behind += dt;
    if (behind > most / 2) { storms.stir(deep, stir); deep.step(behind, stir, 1 / (R.drag * day)); behind = 0; fast2 = deep.fastest(); under(); }
    top.step(dt); time += dt;
    // Storms rise. They carry air, fresh ice and momentum of the place they stand in, and use up its warm damp air.
#pragma omp parallel for schedule(dynamic)
    for (size_t k = 0; k < storms.now.size(); k++) {
      Storm& s = storms.now[k]; double part = dt / (R.storm_time * day) * s.fuel; V3 go{0, 0, 0}; double sum = 0;
      storms.around(*shape, s.at, 2 * R.storm_radius, [&](int64_t a, double q) {
        double w = (1 - q * q) * (1 - q * q); float dh = float(R.storm_mass * part * w), h = top.P[0][a], m = 1 / (h + dh);
#pragma omp atomic
        top.P[0][a] += dh;
        top.P[ICE][a] = (top.P[ICE][a] * h + dh) * m; top.P[HAZE][a] *= h * m; top.P[FUEL][a] *= float(1 - 4 * w * dt / (R.storm_time * day));
        go = go + V3{top.P[1][a], top.P[2][a], top.P[3][a]} * w; sum += w;
      });
      if (sum > 0) s.at = unit(s.at + go * (dt / sum / radius));
    }
    storms.pass(dt); double mass = 0;
#pragma omp parallel for collapse(2) reduction(+ : mass)
    for (int f = 0; f < 6; f++) for (int64_t j = 0; j < n; j++) for (int64_t i = 0; i < n; i++) mass += top.P[0][f * top.W * top.W + top.at(i, j)] / shape->inv[j * n + i];
    mass /= 4 * 3.14159265358979 * radius * radius;
    const float cool = float(dt / day / R.cooling), snow = float(dt / day / R.snowfall), sun = float(dt / day / R.sunburn), charge = float(dt / day / R.charge), over = float(1 - mass);
    top.each([&](int f, int64_t i, int64_t j, int64_t p, int64_t) {
      float h = top.P[0][p]; double ta = shape->tm[i + H], tb = shape->tm[j + H]; const V3 &N = FACE_N[f], &A = FACE_U[f], &B = FACE_V[f];
      float r2 = float(1 + ta * ta + tb * tb), z = float(N.z + A.z * ta + B.z * tb), sin2 = z * z / r2;
      top.P[0][p] = h + cool * (1 - h) + over;
      top.P[ICE][p] += snow * (ice(p) - top.P[ICE][p]); top.P[HAZE][p] += sun * (haze(p, sin2) - top.P[HAZE][p]);
      top.P[FUEL][p] += charge * (0.8f + 0.4f * sin2);  // more inner heat escapes near the poles, as on Jupiter
    });
    storms.start(*shape, dt, [&](int64_t a) { return top.P[FUEL][a] - (0.6f + 0.4f * top.P[0][a]); });  // a thick cold lid holds storms back
    fast = top.fastest();
    if (time >= next || time >= end) {
      printf("rotation %7.2f", time / day); Winds(*shape, [&](int f, int64_t i, int64_t j) { int64_t p = f * top.W * top.W + top.at(i, j); return V3{top.P[1][p], top.P[2][p], top.P[3][p]}; }).print("clouds"); Winds(*deep.s, [&](int f, int64_t i, int64_t j) { return deep.blow(f, i, j); }).print("deep");
      printf("  storms %zu  fastest %.0f  mass %+.0e  %.0f s\n", storms.now.size(), fast, mass - 1, std::chrono::duration<double>(std::chrono::steady_clock::now() - clock).count()); fflush(stdout);
      next = time + std::max(day / 4, end / 40); for (int v = 0; v < 7; v++) save(*shape, top.P[v], world, TOP[v]); save(*deep.s, deep.spin, base, "gas_deep_spin");
    }
  }
}

// One moment for the live game, format in game/scene/render/advection.hpp. Longitude from -180 to 180 degrees, latitude from south to north, middles of cells.
void gas_frame(World& w, const GasRules& R, FILE* file) {
  const Shape s(w.grid.n, w.grid.radius); vector<float> f[7]; for (int v = 0; v < 7; v++) f[v].resize(6 * s.W * s.W), load(f[v], s.n, w, TOP[v]), fill(s, f[v]);
  vector<float> spin(f[0].size()); const int64_t W = s.W, n = s.n;
#pragma omp parallel for collapse(2)
  for (int k = 0; k < 6; k++)
    for (int64_t j = 0; j < n; j++)
      for (int64_t i = 0; i < n; i++) {  // turning of the air: wind along the four walls, divided by the area
        const int64_t c = (k * W + j + H) * W + H + i; auto wind = [&](int64_t a) { return V3{0.5 * (f[1][c] + f[1][a]), 0.5 * (f[2][c] + f[2][a]), 0.5 * (f[3][c] + f[3][a])}; };
        auto corner = [&](int x, int y) { return unit(FACE_N[k] + FACE_U[k] * s.te[i + x] + FACE_V[k] * s.te[j + y]); }; const V3 a = corner(0, 0), b = corner(1, 0), d = corner(1, 1), e = corner(0, 1);
        spin[c] = float(s.R * s.inv[j * n + i] * (dot(wind(c - W), b - a) + dot(wind(c + 1), d - b) + dot(wind(c + W), e - d) + dot(wind(c - 1), a - e)));
      }
  fill(s, spin); const double pi = 3.14159265358979;
  auto chart = [&](int64_t wide, auto put) {
#pragma omp parallel for
    for (int64_t j = 0; j < wide / 2; j++) for (int64_t i = 0; i < wide; i++) {
      const double east = (double(i) + 0.5) / double(wide) * 2 * pi - pi, north = (double(j) + 0.5) / double(wide) * 2 * pi - pi / 2; const FacePoint p = locate({std::cos(north) * std::cos(east), std::cos(north) * std::sin(east), std::sin(north)});
      const double x = (p.a + 1) * double(n) / 2 - 0.5 + H, y = (p.b + 1) * double(n) / 2 - 0.5 + H; const int64_t X = int64_t(x), Y = int64_t(y), c = (p.face * W + Y) * W + X; const float u = float(x - double(X)), v = float(y - double(Y));
      put(j * wide + i, east, north, [&](const vector<float>& a) { return (1 - v) * ((1 - u) * a[c] + u * a[c + 1]) + v * ((1 - u) * a[c + W] + u * a[c + W + 1]); });
    }
  };
  auto byte = [](float q) { return uint32_t(std::clamp(q, 0.f, 1.f) * 255 + 0.5f); }; auto save = [&](const auto& a) { if (fwrite(a.data(), sizeof(a[0]), a.size(), file) != a.size()) throw std::runtime_error("cannot write the film"); };
  int64_t wide = 4096; vector<uint32_t> sheet(size_t(wide * wide / 2));  // in the ranges the game's colours were made for
  chart(wide, [&](int64_t o, double, double, auto read) { sheet[o] = byte(1.15f * read(f[ICE]) - 0.19f) | byte(1.1f * read(f[HAZE]) + 0.19f) << 8 | byte(0.5f + 0.5f * read(spin) / float(R.spin)) << 16 | byte(2.4f * (read(f[0]) - 1) + 0.32f) << 24; });
  for (; wide >= 512; wide /= 2) {  // then half as fine, three times
    save(sheet); vector<uint32_t> half(sheet.size() / 4); const int64_t m = wide / 2;
    for (int64_t j = 0; j < m / 2; j++) for (int64_t i = 0; i < m; i++) for (int v = 0; v < 32; v += 8) { const int64_t c = 2 * (j * wide + i); half[j * m + i] |= (((sheet[c] >> v & 255) + (sheet[c + 1] >> v & 255) + (sheet[c + wide] >> v & 255) + (sheet[c + wide + 1] >> v & 255) + 2) / 4) << v; }
    sheet.swap(half);
  }
  vector<uint16_t> wind(2 * 1024 * 512); auto word = [](double v) { return uint16_t(std::lround(std::clamp(v * 64, -32767., 32767.)) + 32768); };
  chart(1024, [&](int64_t o, double east, double north, auto read) {
    const V3 u{read(f[1]), read(f[2]), read(f[3])}, e{-std::sin(east), std::cos(east), 0}, up{-std::sin(north) * std::cos(east), -std::sin(north) * std::sin(east), std::cos(north)};
    wind[2 * o] = word(dot(u, e)), wind[2 * o + 1] = word(dot(u, up));
  });
  save(wind);
}

void gas_finer(World& from, World& to) {
  const Shape s(from.grid.n, from.grid.radius); vector<float> a(6 * s.W * s.W);
  for (auto* name : TOP) { load(a, s.n, from, name); save(s, a, to, name); }
}
}  // namespace cw
