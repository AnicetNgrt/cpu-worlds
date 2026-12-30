// Where a rigid shell breaks. One rule makes the first plates, later rifts, new trenches, and the welding of plates:
// the shell moves in the way that costs least. Cost = rubbing between plate and mantle flow, c/2 · (flow - plate speed)², plus
// tearing along plate borders, strength · slip. This is plastic limit analysis: the cheapest cut is the one that yields (Strang 1983).
// The cut is found with the stress inside the sheet as the second unknown, never above the strength (Chambolle and Pock 2011).
#pragma once
#include <algorithm>
#include <vector>
#include "../state/sphere.hpp"
namespace cw {
struct Sheet {  // the whole sphere as n x n cells per face, with slopes measured in true distances, so cuts do not follow the grid
  int n; double radius, step; std::vector<V3> d, ax, ay; std::vector<int> xp, yp; std::vector<double> area;
  Sheet(int n_, double radius_) : n(n_), radius(radius_), step(M_PI / 2 / n_ * radius_) {
    size_t c = size_t(6) * n * n; d.resize(c); ax.resize(c); ay.resize(c); xp.resize(c); yp.resize(c); area.resize(c);
    auto id = [&](Cell k) { return int((k.face * n + k.y) * n + k.x); };
#pragma omp parallel for
    for (size_t i = 0; i < c; i++) {
      Cell k{int(i / n / n), int64_t(i % n), int64_t(i / n % n)}; d[i] = cell_direction(n, k);
      xp[i] = id(wrap(n, {k.face, k.x + 1, k.y})); yp[i] = id(wrap(n, {k.face, k.x, k.y + 1}));
      V3 e = cell_direction(n, wrap(n, {k.face, k.x + 1, k.y})) - d[i], f = cell_direction(n, wrap(n, {k.face, k.x, k.y + 1})) - d[i];
      e = (e - d[i] * dot(e, d[i])) * radius; f = (f - d[i] * dot(f, d[i])) * radius;
      double ee = dot(e, e), ff = dot(f, f), ef = dot(e, f), det = ee * ff - ef * ef;
      ax[i] = (e * ff - f * ef) * (1 / det); ay[i] = (f * ee - e * ef) * (1 / det); area[i] = std::sqrt(det);
    }
  }
  size_t size() const { return d.size(); }
};

// The turning speed that follows a flow best, for cells weighted by w.
struct Fit {
  double m[6] = {}, b[3] = {}, all = 0;
  void add(V3 d, V3 u, double w) { all += w * dot(u, u); m[0] += w * (1 - d.x * d.x); m[1] -= w * d.x * d.y; m[2] -= w * d.x * d.z; m[3] += w * (1 - d.y * d.y); m[4] -= w * d.y * d.z; m[5] += w * (1 - d.z * d.z); V3 c = cross(d, u); b[0] += w * c.x; b[1] += w * c.y; b[2] += w * c.z; }
  Fit operator+(const Fit& o) const { Fit f = *this; for (int i = 0; i < 6; i++) f.m[i] += o.m[i]; for (int i = 0; i < 3; i++) f.b[i] += o.b[i]; f.all += o.all; return f; }
  double miss(double radius) const {  // sum of w (flow - speed)^2 at the best turn
    V3 t = turn(radius) * radius; return std::max(0.0, all - t.x * b[0] - t.y * b[1] - t.z * b[2]);
  }
  V3 turn(double radius) const {
    double a = m[0], p = m[1], q = m[2], c = m[3], s = m[4], f = m[5], A = c * f - s * s, B = q * s - p * f, C = p * s - q * c, det = a * A + p * B + q * C;
    if (std::fabs(det) < 1e-12 * std::pow(a + c + f, 3)) return {0, 0, 0};
    double D = a * f - q * q, E = p * q - a * s, F = a * c - p * p;
    return V3{A * b[0] + B * b[1] + C * b[2], B * b[0] + D * b[1] + E * b[2], C * b[0] + E * b[1] + F * b[2]} * (1 / (det * radius));
  }
};

struct Cut { double before = 0, after = 0; std::vector<float> side; };  // costs in W; side 0..1, the border lies at 0.5

// Cheapest cut of the cells `in` (list) in two rigid parts, from a first guess in cut.side. Only cells of `work` may change side. strength in N/m, flow in m/year, rub in Pa·year/m.
inline void improve(const Sheet& g, const std::vector<int>& in, const std::vector<char>& member, const std::vector<V3>& flow, const std::vector<float>& strength, double rub, int rounds, int passes, Cut& cut, const std::vector<int>& work) {
  std::vector<float>& u = cut.side; std::vector<float> old(g.size()), ahead(g.size()), push(g.size()); std::vector<V3> p(g.size(), V3{0, 0, 0}); std::vector<double> w(g.size()), away(g.size());
  Fit all; for (int i : in) all.add(g.d[i], flow[i], g.area[i]);
  V3 one = all.turn(g.radius); cut.before = 0;
  for (int i : in) { V3 v = flow[i] - cross(one, g.d[i]) * g.radius; cut.before += rub / 2 * dot(v, v) * g.area[i]; }
  for (int round = 0; round <= rounds; round++) {
    Fit a, b; for (int i : in) { a.add(g.d[i], flow[i], g.area[i] * u[i]); b.add(g.d[i], flow[i], g.area[i] * (1 - u[i])); }
    V3 wa = a.turn(g.radius), wb = b.turn(g.radius); double mean = 0, whole = 0;
    for (int i : in) {
      V3 ra = flow[i] - cross(wa, g.d[i]) * g.radius, rb = flow[i] - cross(wb, g.d[i]) * g.radius;
      push[i] = float(rub / 2 * (dot(ra, ra) - dot(rb, rb))); w[i] = strength[i] * length(cross(wa - wb, g.d[i])) * g.radius; mean += w[i] * g.area[i]; whole += g.area[i];
    }
    mean = std::max(mean / whole, 1e-6);
    auto slope = [&](const std::vector<float>& f, int i) { V3 s{0, 0, 0}; if (int j = g.xp[i]; member[j]) s = s + g.ax[i] * (f[j] - f[i]); if (int j = g.yp[i]; member[j]) s = s + g.ay[i] * (f[j] - f[i]); return s; };
    if (round == rounds) {
      cut.after = 0;
      for (int i : in) { V3 ra = flow[i] - cross(wa, g.d[i]) * g.radius, rb = flow[i] - cross(wb, g.d[i]) * g.radius; cut.after += g.area[i] * (rub / 2 * (u[i] * dot(ra, ra) + (1 - u[i]) * dot(rb, rb)) + w[i] * length(slope(u, i))); }
      return;
    }
    const double big = std::sqrt(12.0) / g.step, up = mean / big, down = 1 / (mean * big);
    for (int i : in) ahead[i] = u[i];
    for (int pass = 0; pass < passes; pass++) {
      for (int i : work) away[i] = 0, away[size_t(g.xp[i])] = 0, away[size_t(g.yp[i])] = 0;
      for (int i : work) {
        V3 q = p[i] + slope(ahead, i) * up; double s = length(q); if (s > w[i]) q = q * (w[i] / s); p[i] = q;
        if (int j = g.xp[i]; member[j]) { double f = dot(g.ax[i], q) * g.area[i]; away[j] += f; away[i] -= f; }
        if (int j = g.yp[i]; member[j]) { double f = dot(g.ay[i], q) * g.area[i]; away[j] += f; away[i] -= f; }
      }
      for (int i : work) { float o = u[i]; u[i] = float(std::clamp(o - down * (push[i] + away[i] / g.area[i]), 0.0, 1.0)); ahead[i] = 2 * u[i] - o; }
    }
  }
}

inline void soften(const Sheet& g, std::vector<float>& v, int rounds) {
  for (int k = 0; k < rounds; k++) {
    std::vector<float> sum(g.size()), n(g.size()); for (size_t i = 0; i < sum.size(); i++) { sum[i] += 2 * v[i]; n[i] += 2; for (int j : {g.xp[i], g.yp[i]}) sum[i] += v[size_t(j)], n[i]++, sum[size_t(j)] += v[i], n[size_t(j)]++; }
    for (size_t i = 0; i < sum.size(); i++) v[i] = sum[i] / n[i];
  }
}

// Tries to break one plate. `plate` holds the plate number of each fine cell. Coarse search from six halves, then the best one in full detail.
inline Cut break_plate(const Sheet& fine, const Sheet& coarse, const std::vector<int>& plate, int which, const std::vector<V3>& flow, const std::vector<float>& strength, double rub) {
  const int f = fine.n / coarse.n; std::vector<int> count(coarse.size()); std::vector<V3> cf(coarse.size(), V3{0, 0, 0}); std::vector<float> cs(coarse.size());
  std::vector<int> in, cin; std::vector<char> member(fine.size()), cm(coarse.size());
  auto up = [&](int i) { int n = fine.n, x = i % n / f, y = i / n % n / f; return (i / n / n * coarse.n + y) * coarse.n + x; };
  for (size_t i = 0; i < fine.size(); i++) if (plate[i] == which) { in.push_back(int(i)); member[i] = 1; int c = up(int(i)); count[c]++; cf[c] = cf[c] + flow[i]; cs[c] += strength[i]; }
  V3 mid{0, 0, 0};
  for (size_t c = 0; c < coarse.size(); c++) if (count[c] * 2 >= f * f) { cm[c] = 1; cin.push_back(int(c)); cf[c] = cf[c] * (1.0 / count[c]); cs[c] /= float(count[c]); mid = mid + coarse.d[c] * coarse.area[c]; }
  Cut best; if (cin.size() < 24) return best;
  mid = length(mid) > 0 ? unit(mid) : V3{0, 0, 1}; V3 a = unit(std::fabs(mid.z) < 0.9 ? cross(mid, V3{0, 0, 1}) : cross(mid, V3{1, 0, 0})), b = cross(mid, a);
  Cut tries[6];
#pragma omp taskloop shared(tries, coarse, cin, cm, cf, cs) grainsize(1)
  for (int s = 0; s < 6; s++) {
    Cut& c = tries[s]; c.side.assign(coarse.size(), 0); V3 n = a * std::cos(M_PI * s / 6) + b * std::sin(M_PI * s / 6);
    for (int i : cin) c.side[i] = dot(coarse.d[i], n) > 0;
    improve(coarse, cin, cm, cf, cs, rub, 6, 80, c, cin);
  }
  for (Cut& c : tries) if (best.side.empty() || c.after < best.after) best = c;
  if (best.after >= 0.9 * best.before) return best;
  std::vector<char> known = cm;  // coarse cells that the plate only touches go with their neighbours
  for (int k = 0; k < 6; k++) { auto was = known; std::vector<float> sum(coarse.size()), n(coarse.size()); for (size_t i = 0; i < known.size(); i++) for (int j : {coarse.xp[i], coarse.yp[i]}) { if (was[i] && !was[j]) sum[j] += best.side[i], n[j]++; if (was[j] && !was[i]) sum[i] += best.side[j], n[i]++; }
    for (size_t i = 0; i < known.size(); i++) if (n[i] > 0) best.side[i] = sum[i] / n[i], known[i] = 1; }
  soften(coarse, best.side, 10);  // the coarse border runs in steps of 245 km; round it before looking closer
  Cut full; full.side.resize(fine.size()); for (size_t i = 0; i < fine.size(); i++) {  // also around the plate, for its edges hidden under others
    const int m = coarse.n; FacePoint q = locate(fine.d[i]); double x = (q.a + 1) / 2 * m - 0.5, y = (q.b + 1) / 2 * m - 0.5; int64_t a0 = int64_t(std::floor(x)), b0 = int64_t(std::floor(y)); double s = 0;
    for (int e = 0; e < 4; e++) { Cell k = wrap(m, {q.face, a0 + e % 2, b0 + e / 2}); s += (e % 2 ? x - double(a0) : 1 - x + double(a0)) * (e / 2 ? y - double(b0) : 1 - y + double(b0)) * best.side[size_t((k.face * m + k.y) * m + k.x)]; }
    full.side[i] = s > 0.5;
  }
  std::vector<char> close(coarse.size()); std::vector<int> work;  // some 600 km on both sides of the coarse cut
  for (int i : cin) for (int j : {coarse.xp[i], coarse.yp[i]}) if (cm[j] && (best.side[i] > 0.5f) != (best.side[j] > 0.5f)) close[i] = close[j] = 1;
  for (int k = 0; k < 4; k++) { auto was = close; for (size_t i = 0; i < close.size(); i++) for (int j : {coarse.xp[i], coarse.yp[i]}) if (was[i] || was[j]) close[i] = close[j] = 1; }
  for (int i : in) if (close[up(i)]) work.push_back(i);
  improve(fine, in, member, flow, strength, rub, 2, 200, full, work);
  soften(fine, full.side, 3);  // the line runs between the cells, not along their sides
  return full;
}
}  // namespace cw
