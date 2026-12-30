#include "crust.mantle.hpp"
namespace cw {
namespace {
constexpr double YEAR = 3.15576e7;
// Solves a dense system for several right-hand sides at once. a is n x n, b is n x m, both by rows. The answer replaces b.
void solve(std::vector<double>& a, std::vector<double>& b, int n, int m) {
  for (int c = 0; c < n; c++) {
    int p = c; for (int i = c + 1; i < n; i++) if (std::fabs(a[i * n + c]) > std::fabs(a[p * n + c])) p = i;
    if (p != c) { std::swap_ranges(&a[c * n], &a[c * n] + n, &a[p * n]); std::swap_ranges(&b[c * m], &b[c * m] + m, &b[p * m]); }
    double inv = 1 / a[c * n + c];
    for (int i = c + 1; i < n; i++) if (double f = a[i * n + c] * inv; f != 0) {
      for (int k = c; k < n; k++) a[i * n + k] -= f * a[c * n + k];
      for (int k = 0; k < m; k++) b[i * m + k] -= f * b[c * m + k];
    }
  }
  for (int c = n - 1; c >= 0; c--) for (int k = 0; k < m; k++) {
    double s = b[c * m + k]; for (int j = c + 1; j < n; j++) s -= a[c * n + j] * b[j * m + k];
    b[c * m + k] = s / a[c * n + c];
  }
}
// Rock in pascal-years: a soft layer under the plates, a stiff deep mantle.
double viscosity(double depth) { return (depth < 100e3 ? 3e21 : depth < 400e3 ? 3e20 : depth < 800e3 ? 2e21 : 8e22) / YEAR; }
}  // namespace

Mantle::Mantle(const MantleRules& rules, uint64_t seed) : R(rules) {
  theta.resize(NLAT); weight.resize(NLAT);
  for (int i = 0; i < NLAT; i++) {  // Gauss points
    double x = std::cos(M_PI * (i + 0.75) / (NLAT + 0.5)), d = 0;
    for (int it = 0; it < 50; it++) { double a = 1, b = x; for (int l = 2; l <= NLAT; l++) { double c = ((2 * l - 1) * x * b - (l - 1) * a) / l; a = b; b = c; } d = NLAT * (x * b - a) / (x * x - 1); x -= b / d; }
    theta[i] = std::acos(x); weight[i] = 2 / ((1 - x * x) * d * d);
  }
  for (int i = 0; i < NLAT; i++) for (int j = 0; j < NLON; j++) {
    double p = 2 * M_PI * j / NLON, s = std::sin(theta[i]), c = std::cos(theta[i]);
    dir.push_back({s * std::cos(p), s * std::sin(p), c}); south.push_back({c * std::cos(p), c * std::sin(p), -s}); east.push_back({-std::sin(p), std::cos(p), 0});
  }
  const int T = tri(LMAX, LMAX) + 1;
  P.assign(NLAT * T, 0); Q = P; S = P;
  for (int i = 0; i < NLAT; i++) {
    double x = std::cos(theta[i]), s = std::sin(theta[i]); double* p = &P[i * T];
    p[0] = std::sqrt(1 / (4 * M_PI));
    for (int m = 1; m <= LMAX; m++) p[tri(m, m)] = std::sqrt((2 * m + 1) / (2.0 * m)) * s * p[tri(m - 1, m - 1)];
    for (int m = 0; m <= LMAX; m++) for (int l = m + 1; l <= LMAX; l++) {
      double a = std::sqrt((4.0 * l * l - 1) / (double(l) * l - m * m)), b = l > m + 1 ? std::sqrt(((l - 1.0) * (l - 1) - m * m) / (4.0 * (l - 1) * (l - 1) - 1)) : 0;
      p[tri(l, m)] = a * (x * p[tri(l - 1, m)] - (l > m + 1 ? b * p[tri(l - 2, m)] : 0));
    }
    for (int l = 0; l <= LMAX; l++) for (int m = 0; m <= l; m++) {
      double low = l > m ? std::sqrt((2 * l + 1.0) / (2 * l - 1) * (double(l) * l - m * m)) * p[tri(l - 1, m)] : 0;
      Q[i * T + tri(l, m)] = (l * x * p[tri(l, m)] - low) / s; S[i * T + tri(l, m)] = m * p[tri(l, m)] / s;
    }
    for (int l = 1; l <= LMAX; l++) for (int m = 1; m <= l; m++) for (auto* a : {&P, &Q, &S}) (*a)[i * T + tri(l, m)] *= M_SQRT2;
  }
  cosm.resize((LMAX + 1) * NLON); sinm = cosm;
  for (int m = 0; m <= LMAX; m++) for (int j = 0; j < NLON; j++) cosm[m * NLON + j] = std::cos(2 * M_PI * (m * j % NLON) / NLON), sinm[m * NLON + j] = std::sin(2 * M_PI * (m * j % NLON) / NLON);
  r.resize(NR);
  for (int k = 0; k < NR; k++) { double x = double(k) / (NR - 1), t = 2 * x - 1; r[k] = R.core + (R.radius - R.core) * 0.5 * (1 + std::tanh(1.9 * t) / std::tanh(1.9)); }
  heat.resize(size_t(NR) * POINTS);
  for (int k = 0; k < NR; k++) for (int i = 0; i < POINTS; i++) {
    double up = R.radius - r[k], low = r[k] - R.core;
    heat[size_t(k) * POINTS + i] = float(R.inside - (R.inside - R.surface) * std::erfc(up / 120e3) + (R.bottom - R.inside) * std::erfc(low / 200e3) + (k && k < NR - 1 ? disturbance(seed, 0, i, k) : 0));
  }
  build();
}

void Mantle::build() {
  const int N = 4 * NR, K = NR;
  gu.assign(size_t(LMAX + 1) * K * K, 0); gv = gu; su.assign(size_t(LMAX + 1) * K, 0); sv = su; sw = su; sb = su; vf = su; kp.assign(LMAX + 1, 0); kt = kp;
  const double a = R.radius, e0 = 1e21 / YEAR;  // lengths in planet radii, viscosity in e0, so all numbers are near 1
#pragma omp parallel for schedule(dynamic)
  for (int l = 1; l <= LMAX; l++) {
    double L = l * (l + 1.0);
    for (int slip = 0; slip < 2; slip++) {
      std::vector<double> A(size_t(N) * N), B(size_t(N) * (K + 1)); int row = 0;
      auto put = [&](int k, int v, double x) { A[size_t(row) * N + 4 * k + v] += x; };
      put(0, 0, 1); row++; put(0, 3, 1); row++;  // at the core: nothing passes, nothing rubs
      for (int k = 0; k + 1 < K; k++) {
        double h = (r[k + 1] - r[k]) / a, x = (r[k + 1] + r[k]) / (2 * a), m = viscosity(R.radius - x * a) / e0;
        double M[4][4] = {{-2 / x, L / x, 0, 0}, {-1 / x, 1 / x, 0, 1 / m}, {12 * m / (x * x), -6 * L * m / (x * x), 0, L / x}, {-6 * m / (x * x), 2 * m * (2 * L - 1) / (x * x), -1 / x, -3 / x}};
        for (int e = 0; e < 4; e++, row++) {
          put(k + 1, e, 1); put(k, e, -1);
          for (int v = 0; v < 4; v++) put(k, v, -h / 2 * M[e][v]), put(k + 1, v, -h / 2 * M[e][v]);
          if (e == 2) B[size_t(row) * (K + 1) + k] += h / 2, B[size_t(row) * (K + 1) + k + 1] += h / 2;
        }
      }
      put(K - 1, 0, 1); row++; put(K - 1, slip ? 3 : 1, 1); B[size_t(row) * (K + 1) + K] = 1;
      solve(A, B, N, K + 1);
      auto y = [&](int k, int v, int rhs) { return B[size_t(4 * k + v) * (K + 1) + rhs]; };
      double v1 = a * a / e0, s1 = a;  // back to metres, years, pascals, for a push of 1 N/m3
      if (slip) { for (int j = 0; j < K; j++) vf[l * K + j] = y(K - 1, 1, j) * v1; continue; }
      for (int k = 0; k < K; k++) {
        for (int j = 0; j < K; j++) gu[(size_t(l) * K + k) * K + j] = y(k, 0, j) * v1, gv[(size_t(l) * K + k) * K + j] = y(k, 1, j) * v1;
        su[l * K + k] = y(k, 0, K); sv[l * K + k] = y(k, 1, K); sb[l * K + k] = y(K - 1, 3, k) * s1;
      }
      kp[l] = y(K - 1, 3, K) * e0 / a;
    }
    std::vector<double> A(4 * K * K), B(2 * K); int row = 0;  // sideways twisting, driven only by the plates
    auto put = [&](int k, int v, double x) { A[size_t(row) * 2 * K + 2 * k + v] += x; };
    put(0, 1, 1); row++;
    for (int k = 0; k + 1 < K; k++) {
      double h = (r[k + 1] - r[k]) / a, x = (r[k + 1] + r[k]) / (2 * a), m = viscosity(R.radius - x * a) / e0;
      double M[2][2] = {{1 / x, 1 / m}, {m * (L - 2) / (x * x), -3 / x}};
      for (int e = 0; e < 2; e++, row++) { put(k + 1, e, 1); put(k, e, -1); for (int v = 0; v < 2; v++) put(k, v, -h / 2 * M[e][v]), put(k + 1, v, -h / 2 * M[e][v]); }
    }
    put(K - 1, 0, 1); B[row] = 1; solve(A, B, 2 * K, 1);
    for (int k = 0; k < K; k++) sw[l * K + k] = B[2 * k];
    kt[l] = B[2 * K - 1] * e0 / a;
  }
}

void Mantle::scalar_to(const float* f, double* c) const {
  const int T = tri(LMAX, LMAX) + 1; std::fill(c, c + COEFS, 0.0);
  for (int i = 0; i < NLAT; i++) { double w = weight[i] * 2 * M_PI / NLON; const double* p = &P[i * T];
    for (int m = 0; m <= LMAX; m++) { double a = 0, b = 0; const double *cm = &cosm[m * NLON], *sm = &sinm[m * NLON];
#pragma omp simd reduction(+ : a, b)
      for (int j = 0; j < NLON; j++) a += f[i * NLON + j] * cm[j], b += f[i * NLON + j] * sm[j];
      for (int l = m; l <= LMAX; l++) { double q = w * p[tri(l, m)]; c[at(l, m)] += q * a; if (m) c[at(l, -m)] += q * b; } } }
}

void Mantle::vector_to(const std::vector<V3>& v, double* pol, double* tor) const {
  const int T = tri(LMAX, LMAX) + 1; std::fill(pol, pol + COEFS, 0.0); std::fill(tor, tor + COEFS, 0.0);
  for (int i = 0; i < NLAT; i++) { double w = weight[i] * 2 * M_PI / NLON, s[NLON], e[NLON]; const double *q = &Q[i * T], *g = &S[i * T];
    for (int j = 0; j < NLON; j++) s[j] = dot(v[i * NLON + j], south[i * NLON + j]), e[j] = dot(v[i * NLON + j], east[i * NLON + j]);
    for (int m = 0; m <= LMAX; m++) { double sc = 0, ss = 0, ec = 0, es = 0; const double *cm = &cosm[m * NLON], *sm = &sinm[m * NLON];
#pragma omp simd reduction(+ : sc, ss, ec, es)
      for (int j = 0; j < NLON; j++) sc += s[j] * cm[j], ss += s[j] * sm[j], ec += e[j] * cm[j], es += e[j] * sm[j];
      for (int l = std::max(1, m); l <= LMAX; l++) { double f = w / (l * (l + 1.0)), a = f * q[tri(l, m)], b = f * g[tri(l, m)];
        pol[at(l, m)] += a * sc - b * es; tor[at(l, m)] += b * ss + a * ec;
        if (m) pol[at(l, -m)] += a * ss + b * ec, tor[at(l, -m)] += -b * sc + a * es; } } }
}

void Mantle::flow_from(const double* u, const double* v, const double* w, float* ur, float* us, float* ue) const {
  const int T = tri(LMAX, LMAX) + 1;
  for (int i = 0; i < NLAT; i++) { const double *p = &P[i * T], *q = &Q[i * T], *g = &S[i * T]; double a[3][NLON] = {};
    for (int m = 0; m <= LMAX; m++) { double rc = 0, rs = 0, sc = 0, ss = 0, ec = 0, es = 0;
      for (int l = std::max(1, m); l <= LMAX; l++) { int t = tri(l, m), c = at(l, m), d = at(l, -m);
        rc += p[t] * u[c]; sc += q[t] * v[c]; es -= g[t] * v[c]; ec += q[t] * w[c]; ss += g[t] * w[c];
        if (m) rs += p[t] * u[d], ss += q[t] * v[d], ec += g[t] * v[d], es += q[t] * w[d], sc -= g[t] * w[d]; }
      const double *cm = &cosm[m * NLON], *sm = &sinm[m * NLON];
#pragma omp simd
      for (int j = 0; j < NLON; j++) a[0][j] += rc * cm[j] + rs * sm[j], a[1][j] += sc * cm[j] + ss * sm[j], a[2][j] += ec * cm[j] + es * sm[j]; }
    for (int j = 0; j < NLON; j++) ur[i * NLON + j] = float(a[0][j]), us[i * NLON + j] = float(a[1][j]), ue[i * NLON + j] = float(a[2][j]); }
}

std::vector<double> Mantle::weights() const {
  std::vector<double> c(size_t(NR) * COEFS);
#pragma omp parallel for
  for (int k = 0; k < NR; k++) { scalar_to(&heat[size_t(k) * POINTS], &c[size_t(k) * COEFS]); for (int i = 0; i < COEFS; i++) c[size_t(k) * COEFS + i] *= -R.density * R.expansion * R.gravity; }
  return c;
}

std::vector<V3> Mantle::free_flow() const {
  auto b = weights(); std::vector<double> u(COEFS), v(COEFS), w(COEFS); std::vector<float> ur(POINTS), us(POINTS), ue(POINTS);
  for (int l = 1; l <= LMAX; l++) for (int m = -l; m <= l; m++) for (int k = 0; k < NR; k++) v[at(l, m)] += vf[l * NR + k] * b[size_t(k) * COEFS + at(l, m)];
  flow_from(u.data(), v.data(), w.data(), ur.data(), us.data(), ue.data());
  std::vector<V3> out(POINTS); for (int i = 0; i < POINTS; i++) out[i] = south[i] * us[i] + east[i] * ue[i];
  return out;
}

std::vector<V3> Mantle::plate_speeds(const std::vector<std::vector<float>>& shares, const std::vector<double>& force, const std::vector<double>& link) const {
  const int n = int(shares.size()) * 3; const double a = R.radius;
  std::vector<double> pol(size_t(n) * COEFS), tor(size_t(n) * COEFS), pull(COEFS), A(size_t(n) * n), x(n);
#pragma omp parallel for schedule(dynamic)
  for (int q = 0; q < n; q++) {
    std::vector<V3> v(POINTS); V3 e{double(q % 3 == 0), double(q % 3 == 1), double(q % 3 == 2)};
    for (int i = 0; i < POINTS; i++) v[i] = cross(e, dir[i]) * (a * shares[q / 3][i]);
    vector_to(v, &pol[size_t(q) * COEFS], &tor[size_t(q) * COEFS]);
  }
  auto b = weights();
  for (int l = 1; l <= LMAX; l++) for (int m = -l; m <= l; m++) for (int k = 0; k < NR; k++) pull[at(l, m)] += sb[l * NR + k] * b[size_t(k) * COEFS + at(l, m)];
#pragma omp parallel for schedule(dynamic)
  for (int q = 0; q < n; q++) {  // drag on plate q: what the heavy and light rock pulls, less what the moving plates rub
    for (int l = 1; l <= LMAX; l++) for (int m = -l; m <= l; m++) { int c = at(l, m); double L = l * (l + 1.0) * a * a;
      x[q] -= L * pol[size_t(q) * COEFS + c] * pull[c];
      for (int p = 0; p < n; p++) A[size_t(q) * n + p] += L * (kp[l] * pol[size_t(q) * COEFS + c] * pol[size_t(p) * COEFS + c] + kt[l] * tor[size_t(q) * COEFS + c] * tor[size_t(p) * COEFS + c]); }
    x[q] += force[q];
    for (int p = 0; p < n; p++) A[size_t(q) * n + p] += link[size_t(q) * n + p];
  }
  // A diving slab pulls its plate and pushes the mantle back, so the pushes on all plates together cannot turn the whole shell.
  std::vector<double> bulk(size_t(n) * 3);
  for (int q = 0; q < n; q++) for (int i = 0; i < POINTS; i++) { V3 d = dir[i]; double e[3] = {d.x, d.y, d.z}, w = shares[q / 3][i] * weight[i / NLON] * 2 * M_PI / NLON; for (int c = 0; c < 3; c++) bulk[size_t(q) * 3 + c] += w * ((q % 3 == c) - e[q % 3] * e[c]); }
  for (int q = 0; q < n; q++) for (int p = 0; p < n; p++) for (int c = 0; c < 3; c++) A[size_t(q) * n + p] += 100 * kt[2] * a * a * a * a * bulk[size_t(q) * 3 + c] * bulk[size_t(p) * 3 + c];
  solve(A, x, n, 1);
  std::vector<V3> w; for (int p = 0; p < n; p += 3) w.push_back({x[p], x[p + 1], x[p + 2]});
  return w;
}

void Mantle::step(double years, double age, const std::vector<V3>& surface, const std::vector<float>& continent) {
  auto b = weights(); std::vector<double> pol(COEFS), tor(COEFS); vector_to(surface, pol.data(), tor.data());
  const size_t ALL = size_t(NR) * POINTS; std::vector<float> ur(ALL), us(ALL), ue(ALL), next(ALL);
  auto mean = [&](const std::vector<float>& f) { double s = 0, w = 0; for (int k = 1; k + 1 < NR; k++) { double v = r[k] * r[k] * (r[k + 1] - r[k - 1]); for (int i = 0; i < NLAT; i++) { double t = 0; for (int j = 0; j < NLON; j++) t += f[(size_t(k) * NLAT + i) * NLON + j]; s += v * weight[i] * t; w += v * weight[i] * NLON; } } return s / w; };
#pragma omp parallel for schedule(dynamic)
  for (int k = 0; k < NR; k++) {
    std::vector<double> u(COEFS), v(COEFS), w(COEFS);
    for (int l = 1; l <= LMAX; l++) { const double *G = &gu[(size_t(l) * NR + k) * NR], *H = &gv[(size_t(l) * NR + k) * NR];
      for (int m = -l; m <= l; m++) { int c = at(l, m); double x = su[l * NR + k] * pol[c], y = sv[l * NR + k] * pol[c];
        for (int j = 0; j < NR; j++) x += G[j] * b[size_t(j) * COEFS + c], y += H[j] * b[size_t(j) * COEFS + c];
        u[c] = x; v[c] = y; w[c] = sw[l * NR + k] * tor[c]; } }
    flow_from(u.data(), v.data(), w.data(), &ur[size_t(k) * POINTS], &us[size_t(k) * POINTS], &ue[size_t(k) * POINTS]);
  }
  // Where was this rock `years` ago? Four points in each direction, never beyond the values around the spot.
  const double top = theta[0], gap = (theta[NLAT - 1] - top) / (NLAT - 1);
  auto row = [&](int i) { return i < 0 ? -theta[-1 - i] : i >= NLAT ? 2 * M_PI - theta[2 * NLAT - 1 - i] : theta[i]; };
  auto lagrange = [](double x, const double* n, double* w) { for (int a = 0; a < 4; a++) { w[a] = 1; for (int c = 0; c < 4; c++) if (c != a) w[a] *= (x - n[c]) / (n[a] - n[c]); } };
#pragma omp parallel for schedule(dynamic)
  for (int k = 0; k < NR; k++) for (int i = 0; i < POINTS; i++) {
    size_t c = size_t(k) * POINTS + i;
    if (k == 0 || k == NR - 1) { next[c] = heat[c]; continue; }
    V3 p = dir[i] * (r[k] - ur[c] * years) - (south[i] * us[c] + east[i] * ue[c]) * years; double q = std::clamp(length(p), r[0], r[NR - 1]); V3 d = unit(p);
    double t = std::acos(std::clamp(d.z, -1.0, 1.0)), f = std::atan2(d.y, d.x) / (2 * M_PI) * NLON;
    int kk = int(std::upper_bound(r.begin(), r.end(), q) - r.begin()) - 1; kk = std::clamp(kk, 0, NR - 2); int k0 = std::clamp(kk - 1, 0, NR - 4);
    int ii = int(std::floor((t - top) / gap)); while (row(ii + 1) < t) ii++; while (row(ii) > t) ii--;
    int jj = int(std::floor(f)); double rn[4], tn[4], fn[4] = {-1, 0, 1, 2}, wr[4], wt[4], wf[4];
    for (int a = 0; a < 4; a++) rn[a] = r[k0 + a], tn[a] = row(ii - 1 + a);
    lagrange(q, rn, wr); lagrange(t, tn, wt); lagrange(f - jj, fn, wf);
    double s = 0, lo = 1e30, hi = -1e30;
    for (int a = 0; a < 4; a++) for (int e = 0; e < 4; e++) { int y = ii - 1 + e, turn = 0; if (y < 0) y = -1 - y, turn = NLON / 2; else if (y >= NLAT) y = 2 * NLAT - 1 - y, turn = NLON / 2;
      const float* line = &heat[(size_t(k0 + a) * NLAT + y) * NLON]; double z = 0;
      for (int g = 0; g < 4; g++) { double h = line[((jj - 1 + g + turn) % NLON + NLON) % NLON]; z += wf[g] * h; if ((g == 1 || g == 2) && (e == 1 || e == 2) && (k0 + a == kk || k0 + a == kk + 1)) lo = std::min(lo, h), hi = std::max(hi, h); }
      s += wr[a] * wt[e] * z; }
    next[c] = float(std::clamp(s, lo, hi));
  }
  double lost = mean(heat) - mean(next), warm = R.heating * std::exp2(-age / 2.2e9) * years;
#pragma omp parallel for
  for (int i = 0; i < POINTS; i++) {  // heat led up and down, solved in one go for each column
    double lower[NR], diag[NR], upper[NR], x[NR];
    lower[0] = upper[0] = lower[NR - 1] = upper[NR - 1] = 0; diag[0] = diag[NR - 1] = 1; x[0] = R.bottom; x[NR - 1] = R.surface;
    for (int k = 1; k + 1 < NR; k++) {
      double a = (r[k] + r[k - 1]) / 2, c = (r[k + 1] + r[k]) / 2, v = r[k] * r[k] * (c - a), up = R.conduct * years / v;
      double lead = k == NR - 2 ? 1 - (1 - R.shield) * continent[i] : 1;
      lower[k] = -up * a * a / (r[k] - r[k - 1]); upper[k] = -up * lead * c * c / (r[k + 1] - r[k]); diag[k] = 1 - lower[k] - upper[k];
      x[k] = next[size_t(k) * POINTS + i] + lost + warm;
    }
    for (int k = 1; k < NR; k++) { double f = lower[k] / diag[k - 1]; diag[k] -= f * upper[k - 1]; x[k] -= f * x[k - 1]; }
    for (int k = NR - 1; k >= 0; k--) x[k] = (x[k] - (k + 1 < NR ? upper[k] * x[k + 1] : 0)) / diag[k], heat[size_t(k) * POINTS + i] = float(x[k]);
  }
}
}  // namespace cw
