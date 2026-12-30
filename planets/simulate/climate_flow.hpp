// Rotating flow of a layered atmosphere on a sphere: the primitive equations, solved with spherical harmonics.
// Hoskins and Simmons 1975 (equations, semi-implicit step), Simmons and Burridge 1981 (layers). Harmonics know no grid direction.
#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>
namespace cw {
using Vec = std::vector<double>;
using Row = std::vector<float>;  // the transforms work in 32 bits, the state is kept in 64

struct Flow {
  int M, nlat, nlon, L; double a, omega, R, kappa, dt;                    // largest wave number, grid, layers, radius, spin, gas, step
  static constexpr double WARM = 300;                                     // K, reference for the implicit part
  Vec mu, weight, half, mid, thick, lnr, alpha;                           // sine of latitude and its weight; layer edges, middles, thickness
  Vec now, old, hills;                                                    // spectral state: [mode][field][re, im], fields: spin, spread, warmth, log pressure
  Vec U, V, T, lnp, rise;                                                 // on the grid [lat][lon][layer]: wind × cos(latitude), temperature, log pressure, sigma speed at lower edges
  Vec turn;                                                               // cosines and sines for the Fourier transform
  double damping = 8640;                                                  // s, life of the smallest wave
  double mean_lnp = 0;

  Flow(int waves, int layers, double radius, double spin, double gas, double kap, double step)
      : M(waves), nlat(2), L(layers), a(radius), omega(spin), R(gas), kappa(kap), dt(step) {
    while (nlat < (3 * M + 1) / 2) nlat *= 2;
    nlon = 2 * nlat; NF = 3 * L + 1; KP = 5 * L + 3; KP += KP & 1; KF = 6 * L + 1; KF += KF & 1;
    turn.resize(nlon); for (int p = 0; p < nlon / 2; p++) { turn[2 * p] = std::cos(2 * M_PI * p / nlon); turn[2 * p + 1] = std::sin(2 * M_PI * p / nlon); }
    gauss(); layers_(); legendre(); implicit();
    now.assign(size_t(modes) * NF * 2, 0); old = now; hills.assign(size_t(modes) * 2, 0);
    size_t g = size_t(nlat) * nlon; U.assign(g * L, 0); V = T = rise = U; lnp.assign(g, 0);
    in.assign(size_t(nlat) * (M + 1) * 2 * KP, 0); back.assign(size_t(nlat) * (M + 1) * 2 * KF, 0);
  }
  size_t at(int j, int i) const { return size_t(j) * nlon + i; }
  int mode(int m, int n) const { return first[m] + n - m; }

  // tend(j, i, dU, dV, dT): adds what the column physics does, in units per second (wind × cos latitude).
  using Physics = std::function<void(int, int, double*, double*, double*)>;

  void start(const Vec& height, double gravity, double warmth, double pressure, const std::function<double(int, int)>& poke) {
    Vec f(size_t(nlat) * nlon); hills = spectral([&](int j, int i) { return height[at(j, i)] * gravity; });
    for (int m = 0; m <= M; m++) for (int n = m; n <= M; n++) { double s = std::exp(-6 * std::pow(double(n) / M, 4)); hills[2 * mode(m, n)] *= s; hills[2 * mode(m, n) + 1] *= s; }
    Vec p = spectral([&](int j, int i) { return std::log(pressure) - height[at(j, i)] * gravity / (R * warmth); });
    Vec t = spectral([&](int j, int i) { return poke(j, i); });
    std::fill(now.begin(), now.end(), 0);
    for (int s = 0; s < modes; s++) for (int c = 0; c < 2; c++) {
      now[(size_t(s) * NF + 3 * L) * 2 + c] = p[2 * s + c];
      for (int k = 0; k < L; k++) now[(size_t(s) * NF + 2 * L + k) * 2 + c] = t[2 * s + c] + (s == 0 && c == 0 ? (warmth - WARM) * std::sqrt(2.0) : 0);
    }
    old = now;
  }
  void ground(const Vec& height, double gravity) {  // the land changed: keep the air, move the pressure with the hills
    Vec was = hills; hills = spectral([&](int j, int i) { return height[at(j, i)] * gravity; });
    for (int m = 0; m <= M; m++) for (int n = m; n <= M; n++) for (int c = 0; c < 2; c++) {
      size_t s = mode(m, n); double& h = hills[2 * s + c]; h *= std::exp(-6 * std::pow(double(n) / M, 4));
      for (Vec* x : {&now, &old}) (*x)[(s * NF + 3 * L) * 2 + c] -= (h - was[2 * s + c]) / (R * 270);
    }
  }
  void take(const Flow& o) {  // the same air on another number of waves
    std::fill(now.begin(), now.end(), 0); old = now; std::fill(hills.begin(), hills.end(), 0);
    for (int m = 0; m <= std::min(M, o.M); m++) for (int n = m; n <= std::min(M, o.M); n++) {
      const size_t a = size_t(mode(m, n)), b = size_t(o.mode(m, n)); for (int c = 0; c < 2 * NF; c++) { now[a * 2 * NF + c] = o.now[b * 2 * NF + c]; old[a * 2 * NF + c] = o.now[b * 2 * NF + c]; } for (int c = 0; c < 2; c++) hills[2 * a + c] = o.hills[2 * b + c]; }
    mean_lnp = o.mean_lnp;
  }
  Vec smooth_hills(double gravity) { Vec g(size_t(nlat) * nlon); grid(hills, g); for (double& x : g) x /= gravity; return g; }

  void step(const Physics& tend) {
    synthesis();
    Vec row_p(nlat), row_w(nlat);
#pragma omp parallel
    {
      Row re(size_t(nlon) * std::max(KP, KF) / 2), im(re.size()), g(size_t(nlon) * std::max(KP, KF)), t1(re.size()), t2(re.size()), out(size_t(nlon) * KF);
      Vec S(L), Dp(L), G(L), Up(L), dU(L), dV(L), dT(L);
#pragma omp for schedule(static)
      for (int j = 0; j < nlat; j++) {
        to_grid(j, KP, g, re, im, t1, t2);
        double c2 = 1 - mu[j] * mu[j], f = 2 * omega * mu[j], sum = 0;
        std::fill(out.begin(), out.end(), 0);
        for (int i = 0; i < nlon; i++) {
          const float *x = &g[size_t(i) * KP], *u = x, *v = x + L, *spin = x + 2 * L + 3, *D = spin + L, *t = D + L;
          double pm = x[2 * L], pl = x[2 * L + 1], s = 0; float* o = &out[size_t(i) * KF]; size_t c = at(j, i);
          for (int k = 0; k < L; k++) { G[k] = (u[k] * pl + v[k] * pm) / (a * c2); Dp[k] = D[k] + G[k]; S[k] = s += Dp[k] * thick[k]; }
          for (int k = 0; k < L; k++) Up[k] = k + 1 < L ? half[k + 1] * s - S[k] : 0;
          std::fill(dU.begin(), dU.end(), 0); std::fill(dV.begin(), dV.end(), 0); std::fill(dT.begin(), dT.end(), 0);
          tend(j, i, dU.data(), dV.data(), dT.data());  // sees the grid values of the step before
          for (int k = 0; k < L; k++) {
            auto lift = [&](const float* q) { return ((k + 1 < L ? Up[k] * (q[k + 1] - q[k]) : 0) + (k ? Up[k - 1] * (q[k] - q[k - 1]) : 0)) / (2 * thick[k]); };
            double w = G[k] - (lnr[k] * (k ? S[k - 1] : 0) + alpha[k] * Dp[k] * thick[k]) / thick[k];
            o[k] = v[k] * (spin[k] + f) - lift(u) - R * t[k] * pl / a + dU[k];
            o[L + k] = -u[k] * (spin[k] + f) - lift(v) - R * t[k] * pm / a + dV[k];
            o[2 * L + k] = u[k] * t[k]; o[3 * L + k] = v[k] * t[k];
            o[4 * L + k] = t[k] * D[k] - lift(t) + kappa * (t[k] + WARM) * w + dT[k];
            o[5 * L + k] = (u[k] * u[k] + v[k] * v[k]) / (2 * c2);
          }
          o[6 * L] = -s; sum += std::exp(x[2 * L + 2]);
          for (int k = 0; k < L; k++) { size_t q = c * L + k; U[q] = u[k]; V[q] = v[k]; T[q] = t[k] + WARM; rise[q] = Up[k]; }
          lnp[c] = x[2 * L + 2];
        }
        row_p[j] = sum / nlon * weight[j] / 2;
        std::copy(out.begin(), out.end(), g.begin()); to_waves(j, KF, g, re, im, t1, t2);
      }
    }
    double p = 0; for (double r : row_p) p += r;  // the air must not leak
    if (mean_lnp == 0) mean_lnp = std::log(p);
    analysis_and_step((mean_lnp - std::log(p)) * std::sqrt(2.0) * 2 * dt / 86400);
  }

  // One quantity between grid and waves, for hills and tests.
  template <class F> Vec spectral(F value) {
    Vec out(size_t(modes) * 2, 0); std::vector<Vec> rows(nlat, Vec(2 * (M + 1), 0.0));
    for (int j = 0; j < nlat; j++) for (int m = 0; m <= M; m++) for (int i = 0; i < nlon; i++) {
      double q = 2 * M_PI * (int64_t(m) * i % nlon) / nlon, x = value(j, i) / nlon; rows[j][2 * m] += x * std::cos(q); rows[j][2 * m + 1] -= x * std::sin(q);
    }
    for (int m = 0; m <= M; m++) for (int n = m; n <= M; n++) for (int j = 0; j < nlat; j++) for (int c = 0; c < 2; c++) out[2 * mode(m, n) + c] += weight[j] * table(P, m, j, n) * rows[j][2 * m + c] * (j < nlat / 2 && ((n - m) & 1) ? -1 : 1);
    return out;
  }
  void grid(const Vec& s, Vec& g) {
#pragma omp parallel for
    for (int j = 0; j < nlat; j++) {
      Vec row(2 * (M + 1), 0.0);
      for (int m = 0; m <= M; m++) for (int n = m; n <= M; n++) for (int c = 0; c < 2; c++) row[2 * m + c] += s[2 * mode(m, n) + c] * table(P, m, j, n) * (j < nlat / 2 && ((n - m) & 1) ? -1 : 1);
      for (int i = 0; i < nlon; i++) { double x = row[0]; for (int m = 1; m <= M; m++) { double q = 2 * M_PI * (int64_t(m) * i % nlon) / nlon; x += 2 * (row[2 * m] * std::cos(q) - row[2 * m + 1] * std::sin(q)); } g[at(j, i)] = x; }
    }
  }

 private:
  int NF, KP, KF, modes = 0; std::vector<int> first; std::vector<size_t> where; Row P, H, in, back; Vec solve, Gm, Hm;
  double eps(int m, int n) const { return std::sqrt((double(n) * n - double(m) * m) / (4.0 * n * n - 1)); }
  double table(const Row& t, int m, int j, int n) const { return t[where[m] + size_t(j < nlat / 2 ? nlat / 2 - 1 - j : j - nlat / 2) * (M - m + 1) + n - m]; }

  void gauss() {
    mu.resize(nlat); weight.resize(nlat);
    for (int j = 0; j < nlat; j++) {
      double x = -std::cos(M_PI * (j + 0.75) / (nlat + 0.5)), d = 1;
      for (int it = 0; it < 8; it++) { double p0 = 1, p1 = x; for (int n = 2; n <= nlat; n++) { double p = ((2 * n - 1) * x * p1 - (n - 1) * p0) / n; p0 = p1; p1 = p; } d = nlat * (x * p1 - p0) / (x * x - 1); x -= p1 / d; }
      mu[j] = x; weight[j] = 2 / ((1 - x * x) * d * d);
    }
  }
  void layers_() {  // thin near the ground, where the weather meets the land
    half.resize(L + 1); mid.resize(L); thick.resize(L); lnr.resize(L); alpha.resize(L);
    for (int k = 0; k <= L; k++) { double s = double(k) / L; half[k] = s * (0.55 + s * (1.15 - 0.7 * s)); }
    for (int k = 0; k < L; k++) {
      thick[k] = half[k + 1] - half[k]; mid[k] = (half[k + 1] + half[k]) / 2;
      lnr[k] = k ? std::log(half[k + 1] / half[k]) : 0; alpha[k] = k ? 1 - half[k] / thick[k] * lnr[k] : std::log(2.0);
    }
  }
  void legendre() {
    first.resize(M + 1); where.resize(M + 1); size_t size = 0; int h = nlat / 2;
    for (int m = 0; m <= M; m++) { first[m] = modes; modes += M - m + 1; where[m] = size; size += size_t(h) * (M - m + 1); }
    P.resize(size); H.resize(size);
#pragma omp parallel for
    for (int j = 0; j < h; j++) {
      double x = mu[h + j], c = std::sqrt(1 - x * x), pmm = std::sqrt(0.5); Vec p(M + 3);
      for (int m = 0; m <= M; m++) {
        if (m) pmm *= c * std::sqrt((2.0 * m + 1) / (2.0 * m));
        p[0] = pmm; p[1] = x * pmm / eps(m, m + 1);
        for (int n = m + 2; n <= M + 1; n++) p[n - m] = (x * p[n - m - 1] - eps(m, n - 1) * p[n - m - 2]) / eps(m, n);
        for (int n = m; n <= M; n++) { size_t q = where[m] + size_t(j) * (M - m + 1) + n - m; P[q] = float(p[n - m]); H[q] = float(-n * eps(m, n + 1) * p[n - m + 1] + (n > m ? (n + 1) * eps(m, n) * p[n - m - 1] : 0)); }
      }
    }
  }
  void implicit() {
    Gm.assign(L * L, 0); Hm = Gm; solve.assign(size_t(M + 1) * L * L, 0);
    for (int k = 0; k < L; k++) { Gm[k * L + k] = R * alpha[k]; for (int j = k + 1; j < L; j++) Gm[k * L + j] = R * lnr[j];
      Hm[k * L + k] = kappa * WARM * alpha[k]; for (int j = 0; j < k; j++) Hm[k * L + j] = kappa * WARM / thick[k] * lnr[k] * thick[j]; }
    for (int n = 0; n <= M; n++) {
      double c = dt * dt * n * (n + 1) / (a * a); int W = 2 * L; Vec A(size_t(L) * W, 0);
      for (int r = 0; r < L; r++) { for (int q = 0; q < L; q++) { double s = R * WARM * thick[q]; for (int k = 0; k < L; k++) s += Gm[r * L + k] * Hm[k * L + q]; A[r * W + q] = c * s + (r == q); } A[r * W + L + r] = 1; }
      for (int p = 0; p < L; p++) { int b = p; for (int r = p; r < L; r++) if (std::fabs(A[r * W + p]) > std::fabs(A[b * W + p])) b = r;
        for (int q = 0; q < W; q++) std::swap(A[p * W + q], A[b * W + q]);
        double d = A[p * W + p]; for (int q = 0; q < W; q++) A[p * W + q] /= d;
        for (int r = 0; r < L; r++) if (r != p) { double e = A[r * W + p]; for (int q = 0; q < W; q++) A[r * W + q] -= e * A[p * W + q]; } }
      for (int r = 0; r < L; r++) for (int q = 0; q < L; q++) solve[(size_t(n) * L + r) * L + q] = A[r * W + L + q];
    }
  }
  float* waves(int j, int m, int K) { return &(K == KP ? in : back)[(size_t(j) * (M + 1) + m) * 2 * K]; }  // KP and KF are never equal

  void synthesis() {
#pragma omp parallel for schedule(dynamic)
    for (int m = 0; m <= M; m++) {
      int N = M - m + 1, KH = 2 * L + 1; Row p(size_t(N) * 2 * KP, 0), h(size_t(N) * 2 * KH, 0), b[2] = {Row(2 * KP), Row(2 * KP)};
      for (int n = m; n <= M; n++) {
        const double* s = &now[size_t(mode(m, n)) * NF * 2]; float *x = &p[size_t(n - m) * 2 * KP], *y = &h[size_t(n - m) * 2 * KH]; const double inv = n ? -a / (double(n) * (n + 1)) : 0;
        for (int k = 0; k < L; k++) {
          double zr = s[2 * k] * inv, zi = s[2 * k + 1] * inv, dr = s[2 * (L + k)] * inv, di = s[2 * (L + k) + 1] * inv;
          x[2 * k] = -m * di; x[2 * k + 1] = m * dr; x[2 * (L + k)] = -m * zi; x[2 * (L + k) + 1] = m * zr;
          y[2 * k] = -zr; y[2 * k + 1] = -zi; y[2 * (L + k)] = dr; y[2 * (L + k) + 1] = di;
        }
        double pr = s[6 * L], pi = s[6 * L + 1]; y[4 * L] = pr; y[4 * L + 1] = pi;
        x[4 * L + 2] = -m * pi; x[4 * L + 3] = m * pr; x[4 * L + 4] = pr; x[4 * L + 5] = pi;
        std::copy(s, s + 6 * L, x + 4 * L + 6);
      }
      for (int j = 0; j < nlat / 2; j++) {
        std::fill(b[0].begin(), b[0].end(), 0); std::fill(b[1].begin(), b[1].end(), 0);
        const float *pt = &P[where[m] + size_t(j) * N], *ht = &H[where[m] + size_t(j) * N];
        for (int n = 0; n < N; n++) {
          float *e = b[n & 1].data(), *o = b[~n & 1].data(), pv = pt[n], hv = ht[n]; const float *x = &p[size_t(n) * 2 * KP], *y = &h[size_t(n) * 2 * KH];
          for (int k = 0; k < 2 * KP; k++) e[k] += pv * x[k];
          for (int k = 0; k < 2 * KH; k++) o[k] += hv * y[k];
        }
        float *north = waves(nlat / 2 + j, m, KP), *south = waves(nlat / 2 - 1 - j, m, KP);
        for (int k = 0; k < 2 * KP; k++) { north[k] = b[0][k] + b[1][k]; south[k] = b[0][k] - b[1][k]; }
      }
    }
  }
  // Fourier transform of K/2 complex rows at once; two real rows travel as one complex row.
  void fourier(Row& re, Row& im, Row& tr, Row& ti, int K, int sign) const {
    int B = K / 2;
    for (int len = nlon / 2, stride = 1; len >= 1; len /= 2, stride *= 2) {
      for (int p = 0; p < len; p++) { const float c = float(turn[2 * (p * stride)]), s = float(sign * turn[2 * (p * stride) + 1]);
        for (int q = 0; q < stride; q++) {
          const float *ar = &re[size_t(stride * p + q) * B], *ai = &im[size_t(stride * p + q) * B], *br = &re[size_t(stride * (p + len) + q) * B], *bi = &im[size_t(stride * (p + len) + q) * B];
          float *xr = &tr[size_t(stride * 2 * p + q) * B], *xi = &ti[size_t(stride * 2 * p + q) * B], *yr = xr + size_t(stride) * B, *yi = xi + size_t(stride) * B;
#pragma omp simd
          for (int k = 0; k < B; k++) { float dr = ar[k] - br[k], di = ai[k] - bi[k]; xr[k] = ar[k] + br[k]; xi[k] = ai[k] + bi[k]; yr[k] = dr * c - di * s; yi[k] = dr * s + di * c; }
        } }
      std::swap(re, tr); std::swap(im, ti);
    }
  }
  void to_grid(int j, int K, Row& g, Row& re, Row& im, Row& t1, Row& t2) {
    int B = K / 2; std::fill(re.begin(), re.end(), 0); std::fill(im.begin(), im.end(), 0);
    for (int m = 0; m <= M; m++) { const float* w = waves(j, m, K); for (int k = 0; k < B; k++) {
      float ar = w[4 * k], ai = w[4 * k + 1], br = w[4 * k + 2], bi = w[4 * k + 3]; size_t p = size_t(m) * B + k, q = size_t(nlon - m) * B + k;
      re[p] = ar - bi; im[p] = ai + br; if (m) { re[q] = ar + bi; im[q] = br - ai; } } }
    fourier(re, im, t1, t2, K, 1);
    for (int i = 0; i < nlon; i++) for (int k = 0; k < B; k++) { g[size_t(i) * K + 2 * k] = re[size_t(i) * B + k]; g[size_t(i) * K + 2 * k + 1] = im[size_t(i) * B + k]; }
  }
  void to_waves(int j, int K, Row& g, Row& re, Row& im, Row& t1, Row& t2) {
    int B = K / 2; const float s = float(0.5 / nlon);
    for (int i = 0; i < nlon; i++) for (int k = 0; k < B; k++) { re[size_t(i) * B + k] = g[size_t(i) * K + 2 * k]; im[size_t(i) * B + k] = g[size_t(i) * K + 2 * k + 1]; }
    fourier(re, im, t1, t2, K, -1);
    for (int m = 0; m <= M; m++) { float* w = waves(j, m, K); for (int k = 0; k < B; k++) {
      size_t p = size_t(m) * B + k, q = size_t(m ? nlon - m : 0) * B + k; float pr = re[p], pi = im[p], qr = re[q], qi = im[q];
      w[4 * k] = s * (pr + qr); w[4 * k + 1] = s * (pi - qi); w[4 * k + 2] = s * (pi + qi); w[4 * k + 3] = s * (qr - pr); } }
  }
  void analysis_and_step(double leak) {
#pragma omp parallel for schedule(dynamic)
    for (int m = 0; m <= M; m++) {
      int N = M - m + 1, KA = 4 * L, KB = 2 * L + 1; Row sp(size_t(N) * 2 * (KA + KB), 0), sh(size_t(N) * 2 * KA, 0), f[2] = {Row(2 * (KA + KB)), Row(2 * (KA + KB))};
      for (int j = 0; j < nlat / 2; j++) {
        const float *north = waves(nlat / 2 + j, m, KF), *south = waves(nlat / 2 - 1 - j, m, KF); double w = weight[nlat / 2 + j], x = mu[nlat / 2 + j], wa = w / (a * (1 - x * x));
        for (int k = 0; k < 2 * (KA + KB); k++) { const float q = float(k < 2 * KA ? wa * a : w); f[0][k] = q * (north[k] + south[k]); f[1][k] = q * (north[k] - south[k]); }
        const float *pt = &P[where[m] + size_t(j) * N], *ht = &H[where[m] + size_t(j) * N];
        for (int n = 0; n < N; n++) {
          float *s = &sp[size_t(n) * 2 * (KA + KB)], *h = &sh[size_t(n) * 2 * KA], pv = pt[n], hv = ht[n]; const float *e = f[n & 1].data(), *o = f[~n & 1].data();
          for (int k = 0; k < 2 * (KA + KB); k++) s[k] += pv * e[k];
          for (int k = 0; k < 2 * KA; k++) h[k] += hv * o[k];
        }
      }
      Vec dT(L), dD(L), rhs(L);
      for (int n = m; n <= M; n++) {
        const float *s = &sp[size_t(n - m) * 2 * (KA + KB)], *h = &sh[size_t(n - m) * 2 * KA]; size_t q = size_t(mode(m, n)) * NF * 2;
        double lap = n * (n + 1) / (a * a), fade = 1 / (1 + 2 * dt / damping * std::pow(n * (n + 1.0) / (M * (M + 1.0)), 4)); const double* G = &solve[size_t(n) * L * L];
        for (int c = 0; c < 2; c++) {
          double *x0 = &now[q + c], *xm = &old[q + c]; auto im = [&](int f0, int k) { return double(c ? m * s[2 * (f0 * L + k)] : -m * s[2 * (f0 * L + k) + 1]) / a; }; auto hh = [&](int f0, int k) { return double(h[2 * (f0 * L + k) + c]) / a; };
          double p0 = x0[6 * L], pm = xm[6 * L], Rp = s[2 * (6 * L) + c], dP = pm + dt * Rp - p0; double p1;
          Vec z1(L), t1(L), d1(L);
          for (int k = 0; k < L; k++) {
            double geo = hills[2 * mode(m, n) + c] + R * WARM * p0; for (int j = k; j < L; j++) geo += Gm[k * L + j] * x0[2 * (2 * L + j)];
            double Rz = im(1, k) + hh(0, k), Rd = im(0, k) - hh(1, k) + lap * (s[2 * (5 * L + k) + c] + geo), Rt = -(im(2, k) - hh(3, k)) + s[2 * (4 * L + k) + c];
            z1[k] = (xm[2 * k] + 2 * dt * Rz) * fade; dT[k] = xm[2 * (2 * L + k)] + dt * Rt - x0[2 * (2 * L + k)]; dD[k] = xm[2 * (L + k)] + dt * Rd - x0[2 * (L + k)];
          }
          for (int k = 0; k < L; k++) { double g = R * WARM * dP; for (int j = k; j < L; j++) g += Gm[k * L + j] * dT[j]; rhs[k] = dD[k] + dt * lap * g; }
          double sum = 0;
          for (int k = 0; k < L; k++) { double d = 0; for (int j = 0; j < L; j++) d += G[k * L + j] * rhs[j]; dD[k] = d; sum += thick[k] * d; }
          for (int k = 0; k < L; k++) { double t = dT[k]; for (int j = 0; j <= k; j++) t -= dt * Hm[k * L + j] * dD[j]; t1[k] = (2 * (t + x0[2 * (2 * L + k)]) - xm[2 * (2 * L + k)]) * fade; d1[k] = (2 * (dD[k] + x0[2 * (L + k)]) - xm[2 * (L + k)]) * fade; }
          p1 = 2 * (dP - dt * sum + p0) - pm + (n == 0 && c == 0 ? leak : 0);
          auto pass = [](double& o, double& x, double next) { o = x + 0.04 * (o - 2 * x + next); x = next; };  // Robert's filter against the leapfrog's two histories
          for (int k = 0; k < L; k++) { pass(xm[2 * k], x0[2 * k], z1[k]); pass(xm[2 * (L + k)], x0[2 * (L + k)], d1[k]); pass(xm[2 * (2 * L + k)], x0[2 * (2 * L + k)], t1[k]); }
          pass(xm[6 * L], x0[6 * L], p1);
        }
      }
    }
  }
};
}  // namespace cw
