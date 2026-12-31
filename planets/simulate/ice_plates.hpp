// A thin stiff shell that lies on a slow flow and is dragged along by it. Where it is whole it moves in one piece, so what the flow stretches or presses
// together gathers in the cracks: they open, close and slide. Plates are not given, they are what the cracks leave between them.
// Elements are the cells of a globe, velocities stand on their corners. Forces: the stress of the cells round a corner, and the drag of the flow.
#pragma once
#include <array>
#include <unordered_map>
#include "globe.hpp"
namespace cw {
struct Tensor { float ee = 0, nn = 0, en = 0; };
struct Plates {
  struct P3 { float x = 0, y = 0, z = 0; };
  struct Cell { P3 e, n; float ax, bx, ay, by, area; };  // east and north; slope of a value = ax * (v0 - v2) + bx * (v1 - v3) toward east, the same with ay, by toward north
  const Globe& c; int n, W; double R; std::vector<V3> corner; std::vector<Cell> cell; F ground; std::vector<std::array<int, 3>> same; std::vector<P3> v;  // v: m/year at the corners
  int node(int f, int x, int y) const { return (f * W + y) * W + x; }
  static P3 small(V3 a) { return {float(a.x), float(a.y), float(a.z)}; }
  explicit Plates(const Globe& globe) : c(globe), n(globe.n), W(globe.n + 1), R(globe.g.radius), corner(size_t(6) * W * W), cell(size_t(6) * n * n), ground(corner.size(), 0), v(corner.size()) {
#pragma omp parallel for
    for (int r = 0; r < 6 * W; r++) for (int x = 0; x < W; x++) corner[size_t(r) * W + x] = direction(r / W, 2.0 * x / n - 1, 2.0 * (r % W) / n - 1);
#pragma omp parallel for
    for (int r = 0; r < 6 * n; r++) for (int x = 0; x < n; x++) {
      const int f = r / n, y = r % n; const V3 p[4] = {corner[node(f, x, y)], corner[node(f, x + 1, y)], corner[node(f, x + 1, y + 1)], corner[node(f, x, y + 1)]}, mid = unit(p[0] + p[1] + p[2] + p[3]), e = Grid::east(mid), no = Grid::north(mid);
      double u[4], w[4]; for (int k = 0; k < 4; k++) u[k] = dot(p[k], e) * R, w[k] = dot(p[k], no) * R;
      const double twice = (u[2] - u[0]) * (w[3] - w[1]) - (u[3] - u[1]) * (w[2] - w[0]);
      cell[size_t(r) * n + x] = {small(e), small(no), float((w[1] - w[3]) / twice), float((w[2] - w[0]) / twice), float((u[3] - u[1]) / twice), float((u[0] - u[2]) / twice), float(std::fabs(twice) / 2)};
    }
    std::unordered_map<int64_t, std::vector<int>> met;  // corners on the edges of the cube belong to two or three faces
    for (int f = 0; f < 6; f++) for (int y = 0; y < W; y++) for (int x = 0; x < W; x += (y == 0 || y == n) ? 1 : n) { V3 p = corner[node(f, x, y)]; auto q = [&](double a) { return int64_t(std::llround((a + 1) * 5e5)); }; met[q(p.x) << 42 | q(p.y) << 21 | q(p.z)].push_back(node(f, x, y)); }
    for (auto& [key, k] : met) if (k.size() > 1) same.push_back({k[0], k[1], k.size() > 2 ? k[2] : -1});
    std::sort(same.begin(), same.end());
    gather([&](int64_t i, int) { return P3{cell[i].area / 4, 0, 0}; }, [&](int k, P3 a) { ground[k] = a.x; });
  }
  template <class G> void rows(int count, G g) const {
#pragma omp parallel for schedule(static)
    for (int r = 0; r < count; r++) g(r);
  }
  // take(cell, which of its corners) summed over the cells round each corner.
  template <class T, class S> void gather(T take, S set) const {
    std::vector<P3> sum(corner.size());
    rows(6 * W, [&](int r) { const int f = r / W, y = r % W; for (int x = 0; x < W; x++) { P3 s; for (int k = 0; k < 4; k++) { const int a = x - (k == 1 || k == 2), b = y - (k > 1); if (a < 0 || b < 0 || a >= n || b >= n) continue; P3 t = take((int64_t(f) * n + b) * n + a, k); s.x += t.x, s.y += t.y, s.z += t.z; } sum[size_t(r) * W + x] = s; } });
    for (auto& k : same) { P3 s; for (int i : k) if (i >= 0) s.x += sum[i].x, s.y += sum[i].y, s.z += sum[i].z; for (int i : k) if (i >= 0) sum[i] = s; }
    rows(6 * W, [&](int r) { for (int x = 0; x < W; x++) set(r * W + x, sum[size_t(r) * W + x]); });
  }
  struct Pull { float e[4], n[4]; };
  Pull along(const std::vector<P3>& w, int64_t i) const {
    const int f = int(i / n / n), y = int(i / n % n), x = int(i % n), k[4] = {node(f, x, y), node(f, x + 1, y), node(f, x + 1, y + 1), node(f, x, y + 1)}; const Cell& q = cell[i]; Pull u;
    for (int s = 0; s < 4; s++) { const P3& p = w[k[s]]; u.e[s] = p.x * q.e.x + p.y * q.e.y + p.z * q.e.z; u.n[s] = p.x * q.n.x + p.y * q.n.y + p.z * q.n.z; }
    return u;
  }
  Tensor strain(const std::vector<P3>& w, int64_t i) const {  // 1/year
    const Pull u = along(w, i); const Cell& q = cell[i]; const float e0 = u.e[0] - u.e[2], e1 = u.e[1] - u.e[3], n0 = u.n[0] - u.n[2], n1 = u.n[1] - u.n[3];
    return {q.ax * e0 + q.bx * e1, q.ay * n0 + q.by * n1, 0.5f * (q.ay * e0 + q.by * e1 + q.ax * n0 + q.bx * n1)};
  }
  // How a cell answers to being strained: stress times thickness = law * (ee, nn, 2 en).
  struct Law { float a, b, c, d, e, f; };  // ee-ee, nn-nn, shear-shear, ee-nn, ee-shear, nn-shear
  // stiff: viscosity times thickness, Pa m year. torn: sum of crack * its normal squared; a cell with 1 has given up 97% of its hold square to the crack.
  static Law law(float stiff, Tensor torn) {
    const double top = (torn.ee + torn.nn) / 2 + std::hypot((torn.ee - torn.nn) / 2, torn.en), k = 1 / (1.03 - std::min(1.0, top)), g = 0.5 / stiff;
    const double p = torn.ee * k * std::min(1.0, 1 / std::max(top, 1e-9)), q = torn.nn * k * std::min(1.0, 1 / std::max(top, 1e-9)), r = torn.en * k * std::min(1.0, 1 / std::max(top, 1e-9));
    // strain (ee, nn, 2 en) = m * stress (ee, nn, en): a whole sheet stretches by (2 ee - nn) / 3, a crack adds its own opening and sliding
    const double m00 = g * (2 / 3. + p), m11 = g * (2 / 3. + q), m22 = g * (2 + p + q), m01 = -g / 3, m02 = g * r, m12 = g * r;
    const double c00 = m11 * m22 - m12 * m12, c01 = m02 * m12 - m01 * m22, c02 = m01 * m12 - m02 * m11, det = 1 / (m00 * c00 + m01 * c01 + m02 * c02);
    return {float(c00 * det), float((m00 * m22 - m02 * m02) * det), float((m00 * m11 - m01 * m01) * det), float(c01 * det), float(c02 * det), float((m01 * m02 - m00 * m12) * det)};
  }
  // Finds the motion in which the stress of the sheet and the drag of the flow under it are in balance. hold: Pa year / m. flow: m/year at the corners. Returns the steps it took.
  int settle(const std::vector<Law>& laws, float hold, const std::vector<P3>& flow, int most) {
    const size_t N = corner.size(); std::vector<P3> left(N), go(N), there(N); F one(N);
    struct Out { float ee, nn, en, he, hn; }; std::vector<Out> out(cell.size()); std::vector<double> part(size_t(6) * W);
    auto apply = [&](const std::vector<P3>& w, std::vector<P3>& to) {
      rows(6 * n, [&](int r) { for (int64_t i = int64_t(r) * n, e = i + n; i < e; i++) {
        const Pull u = along(w, i); const Cell& q = cell[i]; const Law& l = laws[i]; const float e0 = u.e[0] - u.e[2], e1 = u.e[1] - u.e[3], n0 = u.n[0] - u.n[2], n1 = u.n[1] - u.n[3];
        const float ee = q.ax * e0 + q.bx * e1, nn = q.ay * n0 + q.by * n1, en = q.ay * e0 + q.by * e1 + q.ax * n0 + q.bx * n1, soft = 0.02f * (l.a + l.b);
        out[i] = {q.area * (l.a * ee + l.d * nn + l.e * en), q.area * (l.d * ee + l.b * nn + l.f * en), q.area * (l.e * ee + l.f * nn + l.c * en), soft * (u.e[0] - u.e[1] + u.e[2] - u.e[3]), soft * (u.n[0] - u.n[1] + u.n[2] - u.n[3])};
      } });
      gather([&](int64_t i, int k) { const Cell& q = cell[i]; const Out& o = out[i]; const float gx = k == 0 ? q.ax : k == 1 ? q.bx : k == 2 ? -q.ax : -q.bx, gy = k == 0 ? q.ay : k == 1 ? q.by : k == 2 ? -q.ay : -q.by, s = k & 1 ? -1.f : 1.f;
        const float fe = gx * o.ee + gy * o.en + s * o.he, fn = gx * o.en + gy * o.nn + s * o.hn; return P3{fe * q.e.x + fn * q.n.x, fe * q.e.y + fn * q.n.y, fe * q.e.z + fn * q.n.z}; },
        [&](int k, P3 f) { const float d = hold * ground[k]; to[k] = {f.x + d * w[k].x, f.y + d * w[k].y, f.z + d * w[k].z}; });
    };
    F share(N, 1); for (auto& k : same) for (int i : k) if (i >= 0) share[i] = k[2] >= 0 ? 1 / 3.f : 0.5f;  // a corner on an edge counts once
    auto sum = [&](auto f) { rows(6 * W, [&](int r) { double s = 0; for (int k = r * W, e = k + W; k < e; k++) s += share[k] * f(k); part[r] = s; }); double s = 0; for (double p : part) s += p; return s; };
    gather([&](int64_t i, int k) { const Cell& q = cell[i]; const Law& l = laws[i]; const float gx = k & 1 ? q.bx : q.ax, gy = k & 1 ? q.by : q.ay; return P3{q.area * ((gx * gx + gy * gy) * 0.5f * (l.a + l.b + 2 * l.c)) + 0.02f * (l.a + l.b), 0, 0}; }, [&](int k, P3 a) { one[k] = 1 / (a.x + hold * ground[k]); });
    apply(v, there); auto dotted = [](const P3& a, const P3& b) { return double(a.x) * b.x + double(a.y) * b.y + double(a.z) * b.z; };
    double size = sum([&](int k) { const float d = hold * ground[k]; left[k] = {d * flow[k].x - there[k].x, d * flow[k].y - there[k].y, d * flow[k].z - there[k].z}; go[k] = {left[k].x * one[k], left[k].y * one[k], left[k].z * one[k]}; return dotted(left[k], go[k]); });
    const double goal = 1e-5 * sum([&](int k) { const float d = hold * ground[k]; return double(d) * d * one[k] * dotted(flow[k], flow[k]); }); int s = 0;
    for (; s < most && size > goal; s++) {
      apply(go, there); const float far = float(size / sum([&](int k) { return dotted(go[k], there[k]); }));
      const double next = sum([&](int k) { v[k] = {v[k].x + far * go[k].x, v[k].y + far * go[k].y, v[k].z + far * go[k].z}; left[k] = {left[k].x - far * there[k].x, left[k].y - far * there[k].y, left[k].z - far * there[k].z}; return dotted(left[k], left[k]) * one[k]; });
      const float on = float(next / size); size = next; rows(6 * W, [&](int r) { for (int k = r * W, e = k + W; k < e; k++) go[k] = {left[k].x * one[k] + on * go[k].x, left[k].y * one[k] + on * go[k].y, left[k].z * one[k] + on * go[k].z}; });
    }
    return s;
  }
};
}  // namespace cw
