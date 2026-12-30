#include "lava.hpp"
#include <algorithm>
#include <cmath>
#include <complex>
#include <queue>
#include <utility>
namespace cw {
namespace {
constexpr double PI = 3.14159265358979323846;
const struct Circle { double c[16], s[16]; Circle() { for (int k = 0; k < 16; k++) c[k] = std::cos(k * PI / 8), s[k] = std::sin(k * PI / 8); } } CIRCLE;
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
  loss.assign(size_t(g.n) * g.n, 0); seen.assign(loss.size(), 0); outlet.assign(loss.size(), 0); filled = outlet;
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

// A hollow fills with a level lake until it spills or the lava ends. Returns the cell where it spills, or -1.
int Volcano::lake(int from, double& left) {
  const int n = g.n; const double area = g.cell * g.cell; auto& z = g.height; using Q = std::pair<float, int>;
  std::priority_queue<Q, std::vector<Q>, std::greater<>> edge; std::vector<int> wet, touched{from}; edge.push({z[from], from}); seen[from] = 1; float level = z[from]; int spill = -1; double room = 0;
  while (!edge.empty()) {
    auto [h, i] = edge.top(); edge.pop(); int x = i % n, y = i / n;
    if (h < level - 0.5f || x < 3 || y < 3 || x > n - 4 || y > n - 4) { spill = i; break; }
    if (h > level) { double more = (h - level) * area * wet.size(); if (room + more > left) break; room += more; level = h; }
    wet.push_back(i);
    for (int d : {1, -1, n, -n}) if (!seen[i + d]) seen[i + d] = 1, touched.push_back(i + d), edge.push({z[i + d], i + d});
  }
  for (int i : touched) seen[i] = 0;
  if (spill < 0) level += float((left - room) / (area * wet.size()));
  for (int i : wet) outlet[i] = spill, filled[i] = count;
  for (int i : wet) if (float add = level - z[i]; add > 0) { left -= add * area; if (g.born[i] != float(count)) g.born[i] = float(count), g.thick[i] = 0, g.way_x[i] = g.way_y[i] = 0, g.loose[i] = 0, g.cause[i] = 2; g.thick[i] += add; z[i] = level; }
  if (spill < 0) left = 0;
  return spill;
}

// A lava field is built lobe by lobe. A lobe runs down the steepest way, as thick as its strength holds on that slope, until its front is too cold.
// Behind it lava stays hot in a covered tube, and breaks out again where it presses hardest: height of the vent - height there - loss on the way.
double Volcano::flow(const std::vector<int>& crack, int vent, double volume) {
  const int n = g.n; const double cell = g.cell, area = cell * cell; float* z = g.height.data(); double covered = 0, left = volume;
  auto height = [&](double x, double y) {
    x = std::clamp(x / cell - 0.5, 0.0, n - 1.001); y = std::clamp(y / cell - 0.5, 0.0, n - 1.001); int i = int(x), j = int(y); double u = x - i, v = y - j; const float* q = z + size_t(j) * n + i;
    return (q[0] * (1 - u) + q[1] * u) * (1 - v) + (q[n] * (1 - u) + q[n + 1] * u) * v; };
  auto inside = [&](double x, double y) { return x > 3 * cell && y > 3 * cell && x < (n - 3) * cell && y < (n - 3) * cell; };
  struct Point { double x, y, far; }; std::vector<Point> tube; bool settled = false;
  const double start = volume / r.outflow;
  for (int lobe = 0; left > 0 && lobe < 200000; lobe++) {
    double rate = std::max(start * left / volume, 5.0), reach = r.reach * std::pow(rate, 0.47);  // m3/s falling with the pressure; Walker's rule for the length
    bool open = left > 0.7 * volume;  // at first the whole crack gives lava, later one vent and its tube
    if (open || !settled || rate > r.roofed) { int i = open ? crack[lobe % crack.size()] : vent; tube.assign(1, {(i % n + 0.5) * cell, (i / n + 0.5) * cell, 0}); settled = !open; }  // strong lava keeps its channel open and starts again from the vent
    else {
      size_t from = 0; double most = -1e30;
      for (size_t k = 0; k < tube.size() && tube[k].far < r.tube_end; k++) { double press = -height(tube[k].x, tube[k].y) - r.tube_loss * tube[k].far; if (press > most) most = press, from = k; }
      tube.resize(from + 1); }
    double x = tube.back().x, y = tube.back().y, far = tube.back().far, ran = 0, dx = 0, dy = 0;
    while (left > 0 && ran < reach) {
      if (int i = int(y / cell) * n + int(x / cell); filled[i] == count && z[outlet[i]] < z[i] + 1) {  // a lake that is full already
        i = outlet[i]; x = (i % n + 0.5) * cell; y = (i / n + 0.5) * cell; far += cell; ran += cell; tube.push_back({x, y, far}); if (!inside(x, y)) break; }
      double look = std::max(1.5 * cell, 150.0), gx = 0, gy = 0, here = height(x, y), lowest = 1e30; int way = 0;
      for (int k = 0; k < 16; k++) { double q = height(x + look * CIRCLE.c[k], y + look * CIRCLE.s[k]); if (q < lowest) lowest = q, way = k; gx += q * CIRCLE.c[k]; gy += q * CIRCLE.s[k]; }
      gx /= 8 * look; gy /= 8 * look; double slope = std::hypot(gx, gy), drop = (here - lowest) / look, step;
      if (drop > 2 * slope) gx = -drop * CIRCLE.c[way], gy = -drop * CIRCLE.s[way], slope = drop;  // from a top or a saddle, out by the lowest side
      double grade = std::max(slope, 1e-3), thick = std::clamp(r.front / (r.rock * r.gravity * grade), 0.7, r.deepest), wide = std::clamp(thick / grade + rate / (2 * thick), 4 * thick, 4000.0);  // two banks and the channel between them
      if (slope > 1e-5) { double ux = -gx / slope, uy = -gy / slope, keep = 0.5; ux += keep * dx; uy += keep * dy; double l = std::hypot(ux, uy) + 1e-9; dx = ux / l; dy = uy / l; }
      if (drop < 1e-5) {
        int i = lake(int(y / cell) * n + int(x / cell), left); if (i < 0) break;
        x = (i % n + 0.5) * cell; y = (i / n + 0.5) * cell; far += look; ran += look; tube.push_back({x, y, far}); if (!inside(x, y)) break;
        continue; }
      step = std::max(0.5 * cell, 0.25 * wide); double stays = std::min(1.0, 0.1 + ran / (0.3 * reach)), give = std::min(left, thick * wide * step * stays);  // near the vent the channel runs empty in the end
      const double radius = std::max(0.5 * wide, 0.8 * cell); int x1 = std::max(1, int((x - radius) / cell)), x2 = std::min(n - 2, int((x + radius) / cell)), y1 = std::max(1, int((y - radius) / cell)), y2 = std::min(n - 2, int((y + radius) / cell));
      double sum = 0; marks.clear(); float low = 1e30f;
      for (int j = y1; j <= y2; j++) for (int i = x1; i <= x2; i++) {
        double px = (i + 0.5) * cell - x, py = (j + 0.5) * cell - y, q = (px * px + py * py) / (radius * radius); if (q >= 1) continue;
        double w = std::sqrt(1 - q); marks.push_back({j * n + i, float(w)}); sum += w; low = std::min(low, z[j * n + i]); }
      if (sum == 0) break;
      // Lava lies level across: hollows under the lobe fill first.
      double level = here + thick, room = 0; for (auto& m : marks) { m.second *= float(std::max(level - z[m.first], 0.1 * thick)); room += m.second; }
      for (auto& m : marks) { float add = float(give / area * m.second / room); int i = m.first; z[i] += add;
        if (g.born[i] != float(count)) g.born[i] = float(count), g.thick[i] = 0, g.way_x[i] = g.way_y[i] = 0, g.loose[i] = 0, g.cause[i] = 2, covered += area;
        g.thick[i] += add; g.way_x[i] += float(dx * add); g.way_y[i] += float(dy * add); }
      left -= give; ran += step; far += step;
      x += dx * step; y += dy * step; if (!inside(x, y)) { left -= thick * wide * std::max(reach - ran, 0.0); break; }  // the rest runs out of the picture
      tube.push_back({x, y, far});
    }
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
