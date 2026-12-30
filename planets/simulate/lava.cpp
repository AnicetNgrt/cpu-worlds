#include "lava.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <utility>
namespace cw {
namespace {
constexpr double PI = 3.14159265358979323846;
inline float exp_fast(float v) {  // within 0.2%, and the same on every machine
  v = std::clamp(v * 1.442695f, -60.f, 60.f); float f = std::floor(v), t = v - f;
  return std::bit_cast<float>(int32_t(f + 127) << 23) * (1 + t * (0.695556f + t * (0.226173f + t * 0.0781455f)));
}
std::vector<float> doubled(const std::vector<float>& p, int n, bool smooth) {  // twice as fine; smooth keeps the mean of every old cell
  std::vector<float> c(size_t(4) * n * n);
#pragma omp parallel for
  for (int y = 0; y < 2 * n; y++) for (int x = 0; x < 2 * n; x++) {
    int px = x / 2, py = y / 2; auto at = [&](int i, int j) { return p[size_t(std::clamp(j, 0, n - 1)) * n + std::clamp(i, 0, n - 1)]; };
    float dx = (at(px + 1, py) - at(px - 1, py)) / 8, dy = (at(px, py + 1) - at(px, py - 1)) / 8;
    c[size_t(y) * 2 * n + x] = at(px, py) + (smooth ? (x & 1 ? dx : -dx) + (y & 1 ? dy : -dy) : 0); }
  return c;
}
template <class T> std::vector<T> part(const std::vector<T>& f, int n, int x, int y, int m) {  // m x m cells from (x, y)
  std::vector<T> c(size_t(m) * m); for (int j = 0; j < m; j++) std::copy_n(&f[size_t(y + j) * n + x], m, &c[size_t(j) * m]);
  return c;
}
}  // namespace

void Ground::crop(int x, int y, int m) {
  for (auto* f : {&height, &first, &loose, &thick, &born, &way_x, &way_y}) *f = part(*f, n, x, y, m);
  cause = part(cause, n, x, y, m); n = m;
}
void Volcano::crop(int n, int x, int y) { stress = part(stress, n, x, y, g.n); hot = part(hot, n, x, y, g.n); x0 -= x * g.cell; y0 -= y * g.cell; size(); }

void Ground::refine() {
  for (auto* f : {&height, &first}) *f = doubled(*f, n, true);
  for (auto* f : {&loose, &thick, &born, &way_x, &way_y}) *f = doubled(*f, n, false);
  std::vector<uint8_t> c(size_t(4) * n * n); for (int i = 0; i < 4 * n * n; i++) c[i] = cause[size_t(i / (2 * n) / 2) * n + i % (2 * n) / 2];
  cause = c; n *= 2; cell /= 2;
}

Ground::Ground(int n, double cell) : n(n), cell(cell) {
  for (auto* f : {&height, &first, &loose, &thick, &born, &way_x, &way_y}) f->assign(size_t(n) * n, 0);
  cause.assign(size_t(n) * n, 0);
}

Volcano::Volcano(Ground& ground, const LavaRules& rules, double x, double y) : x0(x), y0(y), g(ground), r(rules) {
  stress.assign(size_t(g.n) * g.n, 0); hot = stress; size();
  pressure = g.height[size_t(y / g.cell) * g.n + size_t(x / g.cell)];
}

// How the crust bends under a load of one newton at distance d: the Hankel integral of 1 / (D k^4 + density g).
Crust::Crust(Ground& ground, const LavaRules& rules) : g(ground), r(rules), step(std::max(1, int(std::lround(4000 / g.cell)))), blocks((g.n + step - 1) / step), sunk(blocks * blocks) {
  double D = r.young * std::pow(r.stiff, 3) / (12 * (1 - 0.0625)), w = step * g.cell, top = 8 * std::pow(r.mantle * r.gravity / D, 0.25);
  bend.resize(2 * blocks);
#pragma omp parallel for
  for (size_t i = 0; i < bend.size(); i++) for (int j = 0; j < 4000; j++) {
    double k = (j + 0.5) * top / 4000; bend[i] += k * std::cyl_bessel_j(0, k * i * w) / (D * std::pow(k, 4) + r.mantle * r.gravity) * top / 4000 / (2 * PI);
  }
}
void Crust::sink() {
  const int n = g.n; std::vector<double> load(blocks * blocks); step = (n + blocks - 1) / blocks;
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) load[j / step * blocks + i / step] += g.height[j * n + i] - g.first[j * n + i];
  double newton = r.rock * r.gravity * g.cell * g.cell; std::vector<float> now(blocks * blocks), change = now;
#pragma omp parallel for
  for (int q = 0; q < blocks * blocks; q++) { double s = 0;
    for (int p = 0; p < blocks * blocks; p++) { double d = std::hypot(q % blocks - p % blocks, q / blocks - p / blocks); int k = int(d); s += load[p] * newton * (bend[k] + (bend[k + 1] - bend[k]) * (d - k)); }
    now[q] = float(s); change[q] = now[q] - sunk[q]; }
  auto spline = [&](double x, double y) { double sum = 0; int i = int(std::floor(x)), j = int(std::floor(y)); x -= i; y -= j;
    auto w = [](double t, int k) { double u = 1 - t; return k == 0 ? u * u * u / 6 : k == 1 ? (3 * t * t * t - 6 * t * t + 4) / 6 : k == 2 ? (3 * u * u * u - 6 * u * u + 4) / 6 : t * t * t / 6; };
    for (int b = 0; b < 4; b++) for (int a = 0; a < 4; a++) sum += w(x, a) * w(y, b) * change[std::clamp(j + b - 1, 0, blocks - 1) * blocks + std::clamp(i + a - 1, 0, blocks - 1)];
    return float(sum); };
#pragma omp parallel for
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { float d = spline((i + 0.5) / step - 0.5, (j + 0.5) / step - 0.5); g.height[j * n + i] -= d; g.first[j * n + i] -= d; }
  sunk = now;
}

void Volcano::size() {
  next_a.assign(g.n, 0); next_b = next_a;
  for (auto* f : {&loss, &h, &temp, &crust, &h2, &temp2, &crust2, &qx, &qy, &qp, &qq, &moving, &most}) f->assign(size_t(g.n) * g.n, 0);
}
void Volcano::refine() { int n = g.n / 2; stress = doubled(stress, n, true); hot = doubled(hot, n, true); size(); }

// Every dyke warms the rock along its way. Later dykes lose less there, so old ways are used again.
void Volcano::warm(double x, double y) {
  int n = g.n; double dx = x - x0, dy = y - y0, l2 = dx * dx + dy * dy + 1, wide = std::max(r.dyke_heat, 0.7 * g.cell);
#pragma omp parallel for
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
    double px = (i + 0.5) * g.cell - x0, py = (j + 0.5) * g.cell - y0, t = std::clamp((px * dx + py * dy) / l2, 0.0, 1.0), d2 = (px - t * dx) * (px - t * dx) + (py - t * dy) * (py - t * dy);
    if (d2 < 12 * wide * wide) hot[j * n + i] += float(std::exp(-d2 / (2 * wide * wide))); }
}

// Pressure lost on the way from the store to every place, summed along straight lines through warm and cold rock.
void Volcano::ways() {
  const int n = g.n, turns = 720, far = int(1.5 * n); std::vector<float> ray(size_t(turns) * far);
#pragma omp parallel
  {
#pragma omp for
    for (int q = 0; q < turns; q++) { double c = std::cos(2 * PI * q / turns), s = std::sin(2 * PI * q / turns), across = c * std::sin(r.pull_way) - s * std::cos(r.pull_way), sum = 0;
      for (int k = 0; k < far; k++) { ray[size_t(q) * far + k] = float(sum); int x = std::clamp(int((x0 + c * k * g.cell) / g.cell), 0, n - 1), y = std::clamp(int((y0 + s * k * g.cell) / g.cell), 0, n - 1);
        sum += g.cell * (r.dyke_loss * (1 - (1 - r.worn) * warmth(y * n + x)) + r.pull * across * across); } }
#pragma omp for
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
      double px = (i + 0.5) * g.cell - x0, py = (j + 0.5) * g.cell - y0, q = std::atan2(py, px) / (2 * PI) * turns, k = std::hypot(px, py) / g.cell; if (q < 0) q += turns;
      int q0 = int(q), k0 = std::min(int(k), far - 2); double u = q - q0, v = k - k0; const float *a = &ray[size_t(q0 % turns) * far + k0], *b = &ray[size_t((q0 + 1) % turns) * far + k0];
      loss[j * n + i] = float((a[0] * (1 - v) + a[1] * v) * (1 - u) + (b[0] * (1 - v) + b[1] * v) * u); }
  }
}

// A dyke from the store to (x, y) squeezes the rock on both sides and pulls at the rock ahead: stress around an open crack.
void Volcano::press(double x, double y) {
  int n = g.n; x += 0.25 * (x - x0), y += 0.25 * (y - y0);  // it runs on under the vent
  double a = std::max(std::hypot(x - x0, y - y0) / 2, 2 * g.cell), mx = (x + x0) / 2, my = (y + y0) / 2, ux = (x - x0) / (2 * a), uy = (y - y0) / (2 * a);
  if (std::hypot(ux, uy) < 0.5) return;  // straight up: no direction
  double soft = std::max(1500.0, 2 * g.cell);
#pragma omp parallel for
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
    double px = (i + 0.5) * g.cell - mx, py = (j + 0.5) * g.cell - my, u = px * ux + py * uy, v = std::fabs(py * ux - px * uy) + soft;
    std::complex<double> z(u, v), s = std::sqrt(z - a) * std::sqrt(z + a), Z = z / s - 1.0, dZ = -a * a / (s * s * s);
    float& now = stress[j * n + i]; now = std::max(now - float(r.squeeze * (Z.real() + v * dZ.imag())), float(-r.tear / 2));  // pulled harder, rock tears and magma fills the gap
  }
}

// Slides what is steeper than `steepest` (a tangent) down to its neighbours, near the given cells.
void Volcano::settle(std::vector<int> cells, double steepest, bool only_loose) {
  const int n = g.n; const float step[8] = {1, 1, 1, 1, 1.4142f, 1.4142f, 1.4142f, 1.4142f}; const int to[8] = {1, -1, n, -n, n + 1, n - 1, 1 - n, -n - 1};
  std::vector<char> in(g.height.size()); for (int i : cells) in[i] = 1;
  for (size_t k = 0; k < cells.size(); k++) for (int q = 0; q < 8; q++) {
    int i = cells[k], j = i + to[q]; if (j < n || j >= n * (n - 1) || j % n < 1 || j % n > n - 2) continue;
    float over = (g.height[i] - g.height[j] - float(steepest * g.cell) * step[q]) / 3; if (only_loose) over = std::min(over, g.loose[i]);
    if (over < 0.3f) continue;
    g.height[i] -= over; g.height[j] += over; g.loose[i] = std::max(0.f, g.loose[i] - over); g.loose[j] += over;
    if (cells.size() < 50 * g.height.size()) { cells.push_back(j); cells.push_back(i); }
  }
}

// When too much magma has left, the hot and broken part of the roof drops into the store like a piston. Its walls crumble.
double Volcano::drop_roof() {
  const int n = g.n; const double area = g.cell * g.cell;
  auto broken = [&](int i) { double d = std::hypot((i % n + 0.5) * g.cell - x0, (i / n + 0.5) * g.cell - y0) / r.store_depth; return warmth(i) * std::exp(-d * d) > r.roof_heat; };
  std::vector<int> part{int(y0 / g.cell) * n + int(x0 / g.cell)}; std::vector<char> in(g.height.size()); in[part[0]] = 1; double mean = 0;
  for (size_t k = 0; k < part.size(); k++) { mean += g.height[part[k]]; for (int d : {1, -1, n, -n}) { int j = part[k] + d; if (!in[j] && broken(j)) in[j] = 1, part.push_back(j); } }
  double missing = mean / part.size() - r.roof - pressure; if (missing <= 0) return 0;
  double fall = missing / (1 + part.size() * area / r.swell), volume = fall * part.size() * area;
  for (int i : part) g.height[i] -= float(fall), g.first[i] -= float(fall);  // the store below gave way: no load was added
  std::vector<int> rim; for (int i : part) for (int d : {1, -1, n, -n}) if (!in[i + d]) rim.push_back(i + d);
  settle(rim, 1.0, false); pressure += volume / r.swell; return volume;
}

// Spatter lands around the vent and slides until it rests at 33 degrees.
void Volcano::fountain(int cell, double volume) {
  int n = g.n, cx = cell % n, cy = cell / n; double range = r.throw_speed * r.throw_speed / r.gravity, sum = 0; int reach = int(3 * range / g.cell) + 1;
  std::vector<std::pair<int, double>> parts; std::vector<int> cells;
  for (int j = std::max(1, cy - reach); j <= std::min(n - 2, cy + reach); j++) for (int i = std::max(1, cx - reach); i <= std::min(n - 2, cx + reach); i++) {
    double d = std::hypot(i - cx, j - cy) * g.cell / range, w = std::exp(-d * d * 4); if (w > 1e-3) parts.push_back({j * n + i, w}), sum += w; }
  for (auto [i, w] : parts) { float add = float(volume * w / sum / (g.cell * g.cell)); g.height[i] += add; g.loose[i] += add; cells.push_back(i); if (add > 1) g.cause[i] = 2, g.born[i] = float(count); }
  settle(cells, 0.65, true);
}

// Lava runs from the vents until it stands still. A thin sheet with strength: Bingham flow with cooling and a growing crust.
double Volcano::flow(const std::vector<int>& crack, int vent, double volume) {
  const int n = g.n; const double area = g.cell * g.cell, end = 4 * r.outflow, day = 86400;
  std::vector<int> a(n, n), b(n, 0); int y1 = n, y2 = 0;  // cells a..b-1 of a row may hold lava
  auto wake = [&](int i) { int x = i % n, y = i / n; y1 = std::min(y1, y); y2 = std::max(y2, y + 1); a[y] = std::min(a[y], x); b[y] = std::max(b[y], x + 1); };
  for (int i : crack) wake(i);
  wake(vent);
  const float *z = g.height.data(); float *X = qx.data(), *Y = qy.data(), *P = qp.data(), *Q = qq.data(), *M = moving.data(), *D = most.data();
  const float weight = float(r.rock * r.gravity), per = float(1 / g.cell);
  const float r_mix = float(r.mixing), melted = float(r.hot), solid = float(r.solid), air = float(r.air), stiff = float(r.stiffening), runny = float(3 * r.viscosity), strong = float(r.strength), skin = float(r.crust_strength), conduct = float(r.conduct);
  double time = 0, dt = 0;
  for (bool runs = true; runs; time += dt) {
    double rate = volume / r.outflow * std::exp(-time / r.outflow);  // m3/s. Weak flows need fewer steps
    dt = 0.0024 * area * std::clamp(600 / rate, 1.0, 5.0);
    const float cool = float(dt / (r.rock * r.heat)), grow = float(r.crusting * dt), turn = float(dt / g.cell), cap = float(0.13 * area / dt), all = float(0.2 * area / dt);
    float *H = h.data(), *T = temp.data(), *C = crust.data(), *H2 = h2.data(), *T2 = temp2.data(), *C2 = crust2.data();
    if (time < end) {
      double add = volume / area * (std::exp(-time / r.outflow) - std::exp(-(time + dt) / r.outflow)) / (1 - std::exp(-end / r.outflow)), open = std::max(0.0, 1 - time / (2 * day));
      auto pour = [&](int i, float d) { if (d > 0) T[i] = (T[i] * H[i] + melted * d) / (H[i] + d), H[i] += d, C[i] = std::min(C[i], 0.05f); };
      for (int i : crack) pour(i, float(add * open / crack.size()));
      pour(vent, float(add * (1 - open)));
    }
    y1 = std::max(2, y1 - 1); y2 = std::min(n - 2, y2 + 1); bool wide = y2 - y1 > 150;
#pragma omp parallel for schedule(static) if (wide)
    for (int y = y1 - 1; y < y2 + 1; y++) {  // how easily each cell lets lava go: m2/s for a slope of 1
      int from = std::max(1, a[y] - 1), to = std::min(n - 1, b[y] + 1);
#pragma omp simd
      for (int x = from; x < to; x++) {
        int i = y * n + x; auto s = [&](int k) { return z[k] + H[k]; };
        float ue = s(i + n + 1), uw = s(i + n - 1), de = s(i - n + 1), dw = s(i - n - 1), sx = (2 * (s(i + 1) - s(i - 1)) + ue - uw + de - dw) * per * 0.125f, sy = (2 * (s(i + n) - s(i - n)) + ue - de + uw - dw) * per * 0.125f;
        float depth = H[i] - C[i], e = exp_fast(stiff * (melted - T[i])), slope = std::sqrt(sx * sx + sy * sy) + 1e-9f, thick = H[i] + 1e-6f, y = std::min(1.f, (strong * e + skin * C[i] / thick) / (weight * thick * slope));
        float k = std::min(weight * depth * depth * depth / (runny * e) * (1 - 1.5f * y + 0.5f * y * y * y), cap);
        M[i] = depth > 0.02f ? k : 0.f; D[i] = all * std::max(depth, 0.f);
      }
    }
#pragma omp parallel for schedule(static) if (wide)
    for (int y = y1 - 1; y < y2; y++) {
      int from = std::max(1, std::min({a[y], a[y + 1]}) - 2), to = std::min(n - 2, std::max({b[y], b[y + 1]}) + 2);
#pragma omp simd
      for (int x = from; x < to; x++) {
        // Eight ways out, weighted so that a round heap spreads round: 2/3 through the sides, 1/6 over the corners.
        int i = y * n + x; float here = z[i] + H[i];
        auto go = [&](int to, float share) { float d = here - z[to] - H[to]; return share * (d > 0 ? std::min(M[i] * d, D[i]) : std::max(M[to] * d, -D[to])); };
        X[i] = go(i + 1, 0.6666667f * per); Y[i] = go(i + n, 0.6666667f * per); P[i] = go(i + n + 1, 0.1666667f * per); Q[i] = go(i + n - 1, 0.1666667f * per);
      }
    }
#pragma omp parallel for schedule(static) if (wide)
    for (int y = y1 - 1; y < y2 + 1; y++) for (int x = std::max(1, a[y] - 3), to = std::min(n - 2, b[y] + 3); x < to; x++) { int i = y * n + x; M[i] = std::fabs(X[i]) + std::fabs(Y[i]) + std::fabs(P[i]) + std::fabs(Q[i]); }
    float fastest = 0;
#pragma omp parallel for schedule(static) reduction(max : fastest) if (wide)
    for (int y = y1; y < y2; y++) {
      int from = std::max(2, std::min({a[y], a[y - 1], a[y + 1]}) - 1), to = std::min(n - 2, std::max({b[y], b[y - 1], b[y + 1]}) + 1);
#pragma omp simd reduction(max : fastest)
      for (int x = from; x < to; x++) {
        int i = y * n + x; const int from8[8] = {i - 1, i + 1, i - n, i + n, i - n - 1, i + n + 1, i - n + 1, i + n - 1};
        const float gain[8] = {X[i - 1], -X[i], Y[i - n], -Y[i], P[i - n - 1], -P[i], Q[i - n + 1], -Q[i]};
        float leave = 0, in = 0, warm = 0, c = 0;
#pragma GCC unroll 8
        for (int k = 0; k < 8; k++) { float a = std::max(gain[k], 0.f) * turn; int j = from8[k]; leave += a - gain[k] * turn; in += a; warm += a * T[j]; c += a * C[j] / (H[j] + 1e-6f); }
        for (int k = 0; k < 4; k++) { int j = from8[k]; float a = r_mix * std::min(M[i], M[j]) * turn; warm += a * (T[j] - T[i]); c += a * (C[j] / (H[j] + 1e-6f) - C[i] / (H[i] + 1e-6f)); }  // streams side by side mix
        float left = H[i] - leave, now = left + in; warm += left * T[i]; c += left * C[i] / (H[i] + 1e-6f);
        bool lava = now > 1e-4f; float t = lava ? warm / now : 0.f, speed = leave / turn / (now + 0.1f), torn = 0.1f * speed / (speed + 1);  // fast lava tears its skin
        c = std::min(std::sqrt(c * c + grow), now);
        float lost = conduct * (t - air) / (c + 0.01f) + torn * 5.67e-8f * t * t * t * t; t = std::max(t - cool * lost / (now + 0.05f), solid);
        H2[i] = lava ? now : 0.f; T2[i] = lava ? t : 0.f; C2[i] = !lava ? 0.f : t <= solid ? now : c;
        g.way_x[i] += X[i] + 0.7071f * (P[i] - Q[i]); g.way_y[i] += Y[i] + 0.7071f * (P[i] + Q[i]); fastest = std::max(fastest, leave);
      }
    }
    for (int y = y1; y < y2; y++) {  // the rows that hold lava now
      int from = std::max(2, std::min({a[y], a[y - 1], a[y + 1]}) - 1), to = std::min(n - 2, std::max({b[y], b[y - 1], b[y + 1]}) + 1);
      while (from < to && H2[y * n + from] == 0) from++;
      while (to > from && H2[y * n + to - 1] == 0) to--;
      next_a[y] = from < to ? from : n; next_b[y] = from < to ? to : 0;
    }
    int first = n, last = 0;
    for (int y = y1; y < y2; y++) { a[y] = next_a[y], b[y] = next_b[y]; if (b[y]) first = std::min(first, y), last = y + 1; }
    y1 = first; y2 = last;
    h.swap(h2); temp.swap(temp2); crust.swap(crust2);
    runs = time < end || (fastest > 1e-5f * dt && time < end + 60 * day);
  }
  double covered = 0;
  for (int y = std::max(0, y1 - 2); y < std::min(n, y2 + 2); y++) for (int x = 0; x < n; x++) {
    int i = y * n + x; float d = h[i];
    if (d > 0.05f) { g.height[i] += d; g.thick[i] = d; g.born[i] = float(count); g.cause[i] = 2; g.loose[i] = 0; covered += area; }
    h[i] = temp[i] = crust[i] = h2[i] = temp2[i] = crust2[i] = 0; X[i] = Y[i] = P[i] = Q[i] = M[i] = D[i] = 0;
  }
  return covered;
}

Eruption Volcano::erupt(int number) {
  const int n = g.n; const double cell = g.cell; count = number;
  // The easiest way out. Cold rock is harder to tear, so far eruptions are rare and large.
  ways();
  std::vector<double> best(n, 1e30); std::vector<int> where(n);
#pragma omp parallel for
  for (int j = 2; j < n - 2; j++) for (int i = 2; i < n - 2; i++) { int k = j * n + i;
    double need = g.height[k] + loss[k] + stress[k] + r.tear * (1 + r.cold_tear * (1 - warmth(k))); if (need < best[j]) best[j] = need, where[j] = k; }
  int row = int(std::min_element(best.begin(), best.end()) - best.begin()), vent = where[row];
  double vx = (vent % n + 0.5) * cell, vy = (vent / n + 0.5) * cell, away = std::hypot(vx - x0, vy - y0);
  // New magma arrives until the rock tears. The eruption ends when the store can no longer lift lava to the vent.
  pressure = std::max(pressure, best[row]);
  double volume = std::max(pressure - g.height[vent] - r.worn * loss[vent], 20.0) * r.swell; pressure -= volume / r.swell; erupted += volume;
  // The crack at the surface: up to 4 km long, pointing away from the store. It closes to one vent within two days.
  std::vector<int> crack; double length = std::min(4000.0, 2 * away); int parts = std::max(1, int(length / cell));
  for (int k = 0; k < parts; k++) {
    double s = away > cell ? (k + 0.5 - parts / 2.0) * cell / away : 0; int x = int((vx + s * (vx - x0)) / cell), y = int((vy + s * (vy - y0)) / cell);
    if (x > 2 && y > 2 && x < n - 3 && y < n - 3) crack.push_back(y * n + x); }
  if (crack.empty()) crack.push_back(vent);
  double covered = flow(crack, vent, volume * (1 - r.spatter)); fountain(vent, volume * r.spatter);
  float fade = float(std::exp(-volume / r.forget));
  for (auto& s : stress) s *= fade;
  for (auto& s : hot) s *= fade;
  press(vx, vy); warm(vx, vy); double fallen = drop_roof();
  return {count, vx, vy, volume, away, covered, fallen};
}
}  // namespace cw
