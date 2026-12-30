#include "ice.hpp"
#include <omp.h>
#include <cstdio>
#include "river_rules.hpp"
namespace cw::ice {
template <class F> void Sheet::each(F f) const {
#pragma omp parallel for schedule(static)
  for (int r = 0; r < faces * n; r++) { int row = at(r / n, 0, r % n); for (int x = 0; x < n; x++) f(row + x); }
}

// The same, but only where ice stands or can form, and a little round it.
template <class F> void Sheet::busy(F f) const {
#pragma omp parallel for schedule(dynamic, 16) num_threads(workers)
  for (int r = 0; r < faces * n; r++) { const int row = at(r / n, 0, r % n); for (int x = spans[r].first; x < spans[r].second; x++) f(row + x); }
}

// Finds those parts of the rows. Ice moves on by one cell in a step at most, so they hold for `steps` steps.
void Sheet::find_spans(int steps) {
  const int reach = steps + 2; std::vector<std::pair<int, int>> own(faces * n);
  if (planet) { spans.assign(faces * n, {0, n}); workers = omp_get_max_threads(); return; }
  spans = own;
#pragma omp parallel for
  for (int y = 0; y < n; y++) { const int row = at(0, 0, y); int a = n, b = 0; for (int x = 0; x < n; x++) if (ice[row + x] > 0 || gain[row + x] > 0) a = std::min(a, x), b = x + 1; own[y] = {a, b}; }
  for (int y = 0; y < n; y++) {
    int a = n, b = 0; for (int k = std::max(0, y - reach); k <= std::min(n - 1, y + reach); k++) if (own[k].second) a = std::min(a, own[k].first), b = std::max(b, own[k].second);
    if (b) spans[y] = {std::max(0, a - reach) & ~1, std::min(n, b + reach)};
  }
  size_t cells = 0; for (auto [a, b] : spans) cells += b - a;
  workers = std::clamp(int(cells / 8000), 1, omp_get_max_threads());
  each([&](int i) { surface[i] = bed[i] + ice[i]; next_load[i] = 0; share[i] = 0; give[i] = 1; });
  for (auto* v : {&qx, &qy, &kx, &ky}) std::fill(v->begin(), v->end(), 0.0f);
}

void Sheet::allocate() {
  W = n + 4; size = size_t(faces) * W * W;
  omp_set_num_threads(std::clamp(int(size / 60000), 1, omp_get_num_procs()));  // more threads than this wait for each other longer than they work
  for (auto* v : {&bed, &ice, &loose, &load, &gain, &soaked, &slide, &speed_e, &speed_n, &crevasse, &crevasse_direction, &worn, &xx, &xy, &yy, &area, &qx, &qy, &kx, &ky, &surface, &thaw, &dropped, &next_ice, &next_load, &share, &give, &cut}) v->assign(size, 0);
  hardness.assign(size, 0.5f); frame.resize(size);
  for (auto* v : {&air.warmth, &air.swing, &air.rain, &air.wind_e, &air.wind_n, &air.wind_turn, &air.latitude, &air.height}) v->assign(size, 0);
}

static void shape(const snow::Frame& f, float& xx, float& xy, float& yy, float& area) {
  float gxx = f.xe * f.xe + f.xn * f.xn, gyy = f.ye * f.ye + f.yn * f.yn, gxy = f.xe * f.ye + f.xn * f.yn;
  area = std::fabs(f.xe * f.yn - f.xn * f.ye); xx = gyy / area; yy = gxx / area; xy = -gxy / area;
}

Sheet::Sheet(int size_, float cell_, float g) : faces(1), n(size_), gravity(g), cell(cell_), planet(false) {
  allocate();
  for (size_t i = 0; i < size; i++) { frame[i] = {cell, 0, 0, cell}; shape(frame[i], xx[i], xy[i], yy[i], area[i]); }
  for (int y = -2; y < n + 2; y++) for (int x = -2; x < n + 2; x++) if (x < 0 || y < 0 || x >= n || y >= n)
    rim.push_back({at(0, x, y), at(0, std::clamp(x, 0, n - 1), std::clamp(y, 0, n - 1))});
}

Sheet::Sheet(const Grid& grid) : faces(6), n(int(grid.n)), gravity(snow::GRAVITY[grid.planet]), cell(float(grid.radius * M_PI / 2 / double(grid.n))), planet(true) {
  allocate();
  const double q = M_PI / 4;
#pragma omp parallel for
  for (int f = 0; f < 6; f++) for (int y = -2; y < n + 2; y++) for (int x = -2; x < n + 2; x++) {
    double tx = std::tan(q * ((2 * x + 1.0) / n - 1)), ty = std::tan(q * ((2 * y + 1.0) / n - 1)); V3 U = FACE_U[f], V = FACE_V[f], v = FACE_N[f] + U * tx + V * ty;
    double r = 1 / length(v), step = grid.radius * 2 * q / n * r; V3 d = v * r, e = Grid::east(d), no = Grid::north(d); int i = at(f, x, y);
    double sx = step * (1 + tx * tx), sy = step * (1 + ty * ty);
    frame[i] = {float(sx * dot(U, e)), float(sx * dot(U, no)), float(sy * dot(V, e)), float(sy * dot(V, no))};
    shape(frame[i], xx[i], xy[i], yy[i], area[i]); air.latitude[i] = float(Grid::latitude(d));
  }
  for (int f = 0; f < 6; f++) for (int y = -2; y < n + 2; y++) for (int x = -2; x < n + 2; x++) if (x < 0 || y < 0 || x >= n || y >= n) {
    Cell c = wrap(n, {f, x, y}); rim.push_back({at(f, x, y), at(c.face, int(c.x), int(c.y))}); }
}

void Sheet::copy_rim(std::vector<float>& v) const { for (auto [to, from] : rim) v[to] = v[from]; }

void Sheet::weather(float colder) {
  chill = colder;
  each([&](int i) { surface[i] = bed[i] + ice[i]; }); copy_rim(surface);
  std::vector<float> warm(size), drift(size, 1), out;
  each([&](int i) { warm[i] = air.warmth[i] - colder - LAPSE * (surface[i] - air.height[i]); });
  for (auto* v : {&warm, &air.swing, &air.rain, &air.wind_e, &air.wind_n, &air.wind_turn, &air.latitude}) copy_rim(*v);
  snow::Window in{W, W * faces, gravity, surface.data(), warm.data(), air.swing.data(), air.rain.data(), air.wind_e.data(), air.wind_n.data(), air.wind_turn.data(), air.latitude.data(), frame.data()};
  if (cell < 1000) snow::settle(in, drift, 4);  // wind and slides feed the hollows under ridges: that is where a glacier starts
  snow::yearly(in, drift, gain, soaked);
}

void Sheet::flow() {
  busy([&](int i) { surface[i] = bed[i] + ice[i]; }); copy_rim(surface); copy_rim(ice);
  if (!planet) for (auto [to, from] : rim) ice[to] = 0, surface[to] = bed[from];  // ice that reaches the edge of a region leaves it
  const float weight = DENSITY * gravity;
#pragma omp parallel for schedule(dynamic, 16) num_threads(workers)
  for (int r = 0; r < faces * n; r++) {
    int f = r / n, y = r % n;
    for (int side = 0; side < (y == n - 1 ? 3 : 2); side++) {  // 0: between x - 1 and x, 1: between y - 1 and y, 2: the last row's far side
      const int step = side ? W : 1, across = side ? 1 : W; std::vector<float>&q = side ? qy : qx, &lead = side ? ky : kx; const auto& straight = side ? yy : xx;
      const int row = at(f, 0, y) + (side == 2 ? W : 0), end = row + spans[r].second + (side ? 0 : 1);
      if (spans[r].second) for (int i = row + spans[r].first; i < end; i++) {
        const int j = i - step; const float past = lead[i]; q[i] = lead[i] = 0;
        if (ice[i] + ice[j] <= 0) continue;
        const float s = surface[i] - surface[j], t = (surface[i + across] - surface[i - across] + surface[j + across] - surface[j - across]) / 4;
        const float c = (straight[i] + straight[j]) / 2, k = (xy[i] + xy[j]) / 2, a = (area[i] + area[j]) / 2, b = side ? (xx[i] + xx[j]) / 2 : (yy[i] + yy[j]) / 2;
        const float steep = std::min(1.0f, std::sqrt((c * s * s + 2 * k * s * t + b * t * t) / a)), source = s > 0 ? ice[i] : ice[j], thick = std::min(source, (ice[i] + ice[j]) / 2 + 0.25f * source);
        // Walls hold the ice: a parabolic valley as wide as it is deep carries a third of the pull on its bed.
        const float hollow = std::max(0.0f, (bed[i + 2 * across] + bed[i - 2 * across] + bed[j + 2 * across] + bed[j - 2 * across] - 2 * bed[i] - 2 * bed[j]) / (8 * a));
        const float hold = 1 / (1 + thick * hollow), pull = weight * thick * steep * hold;
        // Volume through the side for each metre of width and unit of slope: Glen's law integrated over the depth, and sliding on a thawed bed.
        const float wet = (thaw[i] + thaw[j]) / 2;
        const float d = std::min(FASTEST * thick / (steep + 1e-6f), weight * thick * hold * (0.4f * SOFTNESS * pull * pull * thick * thick * (0.1f + 0.9f * wet) + SLIDING * pull * thick * wet));
        lead[i] = past > 0 ? (past + d * c) / 2 : d * c; q[i] = -d * k * t;  // half of the last step's, or the flow swings back and forth
      }
    }
  }
}

// One row of the solver below, 16 cells at once. A black cell reads only white ones, which keep their value.
static void relax(int n, int W, int white, float push, float left, float right, float* s, const float* x, const float* y, const float* known, const float* one, const float* floor) {
  const float *up = s - W, *down = s + W, *y2 = y + W;
#pragma GCC ivdep
  for (int i = 0; i < n; i++) {
    const float want = (known[i] + x[i] * s[i - 1] + x[i + 1] * s[i + 1] + y[i] * up[i] + y2[i] * down[i]) * one[i], next = s[i] + (i == 0 ? left : i == n - 1 ? right : push) * (want - s[i]), top = next > floor[i] ? next : floor[i];
    s[i] = (i & 1) == white ? top : s[i];
  }
}

// The surface at the end of a step of dt years: what flows in and out follows that surface itself, and it never lies below the bed.
// Gauss-Seidel on a chessboard, overshooting by 1.6 at first; the last sweeps do not, which wipes out the chessboard itself.
void Sheet::settle_surface(float dt) {
  busy([&](int i) {
    give[i] = 1 / (area[i] / dt + kx[i] + kx[i + 1] + ky[i] + ky[i + W]);
    dropped[i] = area[i] / dt * (surface[i] + gain[i] * dt) + qx[i] - qx[i + 1] + qy[i] - qy[i + W];
  });
  for (int sweep = 0; sweep < 2 * SWEEPS; sweep++) {
    const float push = sweep < 2 * SWEEPS - 12 ? 1.6f : 1;
#pragma omp parallel for schedule(static) num_threads(workers)
    for (int r = 0; r < faces * n; r++) {
      const auto [a, b] = spans[r]; if (b <= a) continue;
      const int row = at(r / n, 0, r % n) + a, white = (r % n + sweep) % 2;
      const float edge = planet ? 1 : push;  // across a cube edge the chessboard does not continue, so there the step is not overshot
      const float inner = r % n == 0 || r % n == n - 1 ? edge : push;
      relax(b - a, W, white, inner, a ? inner : edge, b < n ? inner : edge, &surface[row], &kx[row], &ky[row], &dropped[row], &give[row], &bed[row]);
    }
    if (planet) copy_rim(surface);
  }
#pragma omp parallel for num_threads(workers)
  for (int r = 0; r < faces * n; r++) {
    const int row = at(r / n, 0, r % n), from = row + spans[r].first, to = row + spans[r].second; if (to <= from) continue;
    for (int i = from; i <= to; i++) qx[i] -= kx[i] * (surface[i] - surface[i - 1]);
    for (int i = from; i < to; i++) { qy[i] -= ky[i] * (surface[i] - surface[i - W]); if (r % n == n - 1) qy[i + W] -= ky[i + W] * (surface[i + W] - surface[i]); }
  }
}

void Sheet::run(double years, double hurry) {
  // Bed temperature: the air above, the heat of summer water that freezes in the snow, and the heat of the ground kept in by the ice, 2.4 K for each 100 m, up to melting. `thaw` is the thawed share.
  double left = years, since = 0, grinding = hurry > 0 ? years / std::max(1.0, std::ceil(years / 50)) : years;
  for (int step = 0; left > 1e-6; step++) {
    if (step % 16 == 0 || since == 0) find_spans(16), step = 0;
    if (since == 0) { each([&](int i) { float t = air.warmth[i] - 273.15f - LAPSE * (bed[i] + ice[i] - air.height[i]) - chill + REFREEZE * soaked[i] + 0.024f * ice[i]; thaw[i] = std::clamp(1 + t / 4, 0.0f, 1.0f); }); copy_rim(thaw); copy_rim(bed); }
    float dt = float(std::min({cell / 250.0, left, grinding - since}));
    flow(); settle_surface(dt);
    // No cell gives more ice than it has and gets. Then the load travels with the ice; `next_load` holds it as a share of that ice.
    busy([&](int i) {
      const float a = qx[i], b = -qx[i + 1], c = qy[i], d = -qy[i + W], in = std::max(0.0f, a) + std::max(0.0f, b) + std::max(0.0f, c) + std::max(0.0f, d), out = in - (a + b + c + d);
      const float have = ice[i] * area[i] + in * dt; give[i] = out * dt > have ? have / (out * dt) : 1; next_load[i] = have > 0.001f * area[i] ? load[i] * area[i] / have : 0;
    });
    copy_rim(give); copy_rim(next_load); std::swap(next_load, share);
    double snowed = 0, thawed = 0, rivers = 0, error = 0;
#pragma omp parallel for reduction(+ : snowed, thawed, rivers, error) num_threads(workers)
    for (int r = 0; r < faces * n; r++) {
      const int row = at(r / n, 0, r % n);
      for (int i = row + spans[r].first; i < row + spans[r].second; i++) {
        float in = 0, carried = 0;
        auto side = [&](float q, int j) { const int from = q > 0 ? j : i; q *= give[from]; in += q; carried += q * share[from]; };
        side(qx[i], i - 1); side(-qx[i + 1], i + 1); side(qy[i], i - W); side(-qy[i + W], i + W);
        // The solved surface is the new ice. What the sides brought differs from it by the error of the solver, which is summed up in `drifted`.
        const float melts = std::max(0.0f, -gain[i] * dt), after = std::max(0.0f, surface[i] - bed[i]), before = after + melts, stones = std::max(0.0f, load[i] + carried * dt / area[i]);
        error += (after - std::max(0.0f, ice[i] + in * dt / area[i] + gain[i] * dt)) * area[i];
        const float lost = after < 0.01f ? stones : stones * melts / before;
        next_ice[i] = after; next_load[i] = stones - lost; dropped[i] = lost;
        (gain[i] > 0 ? snowed : thawed) += gain[i] > 0 ? gain[i] * dt * area[i] : std::max(0.0f, ice[i] + in * dt / area[i] - after) * area[i]; rivers += lost * (1 - STAYS) * area[i];
      }
    }
    busy([&](int i) { ice[i] = next_ice[i]; load[i] = next_load[i]; bed[i] += dropped[i] * STAYS; loose[i] += dropped[i] * STAYS; });
    fallen += snowed; melted += thawed; gone_to_rivers += rivers; drifted += error; since += dt; left -= dt;
    if (since > grinding - 1e-6) { grind(since * hurry); crumble(); since = 0; }
  }
}

// Pull on the bed and the two parts of the speed at cell i. Slope from the neighbours on both sides.
struct Sheet::Motion { float east, north, pull, bed, top, wears; };
Sheet::Motion Sheet::motion(int i) const {
  const snow::Frame& f = frame[i]; const float dx = (surface[i + 1] - surface[i - 1]) / 2, dy = (surface[i + W] - surface[i - W]) / 2, det = f.xe * f.yn - f.xn * f.ye;
  const float e = (dx * f.yn - dy * f.xn) / det, no = (dy * f.xe - dx * f.ye) / det, slope = std::sqrt(e * e + no * no) + 1e-9f, thick = ice[i];
  const float hollow = std::max(0.0f, (bed[i + 2] + bed[i - 2] + bed[i + 2 * W] + bed[i - 2 * W] - 4 * bed[i]) / (4 * area[i]));
  const float pull = DENSITY * gravity * thick * std::min(1.0f, slope) / (1 + thick * hollow);
  const float bx = (bed[i + 1] - bed[i - 1]) / 2, by = (bed[i + W] - bed[i - W]) / 2, climb = -((bx * f.yn - by * f.xn) * e + (by * f.xe - bx * f.ye) * no) / det / slope;
  return {-e / slope, -no / slope, pull, std::min(FASTEST, SLIDING * pull * pull * thaw[i]), std::min(FASTEST, 0.5f * SOFTNESS * (0.1f + 0.9f * thaw[i]) * pull * pull * pull * thick), std::clamp(2 * (CLIMBS - climb / slope), 0.0f, 1.0f)};
}

void Sheet::grind(double years) {
  each([&](int i) { surface[i] = bed[i] + ice[i]; }); copy_rim(surface); copy_rim(bed);
  each([&](int i) {
    const Motion m = motion(i); slide[i] = ice[i] > 1 ? m.bed * std::sqrt(m.wears) : 0;
  });
  for (int pass = std::min(12, int(2 * REACHES * REACHES / cell / cell + 0.5f)); pass > 0; pass--) {
    copy_rim(slide);
    each([&](int i) {
      if (ice[i] <= 1) { give[i] = 0; return; }
      float sum = 0, all = 0; for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) { const int j = i + b * W + a; if (ice[j] > 1) { const float k = (a ? 1 : 2) * (b ? 1 : 2); sum += k * slide[j]; all += k; } }
      give[i] = sum / all;
    });
    std::swap(slide, give);
  }
  each([&](int i) {
    // Loose stones go ten times faster than rock.
    float can = std::min(5.0, WEAR * slide[i] * slide[i] * years), soft = std::min(loose[i], 10 * can), rock = (can - soft / 10) * std::exp(-2.37f * (hardness[i] - 0.5f));
    dropped[i] = soft + rock; loose[i] -= soft; load[i] += soft + rock; worn[i] += rock;
  });
  each([&](int i) { bed[i] -= dropped[i]; });
}

// Walls that the ice has cut too steep fall down, onto the ice or onto the ground below. Land that no ice has touched keeps the slopes that rivers gave it.
void Sheet::crumble() {
  if (cell > 1000) return;
  each([&](int i) { if (ice[i] > 5) cut[i] = 1; }); copy_rim(cut);
  for (int pass = 0; pass < 4; pass++) {
    copy_rim(bed); copy_rim(loose);
    each([&](int i) {
      float sum = 0;
      for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) if (a | b) {
        const int j = i + b * W + a, high = bed[i] > bed[j] ? i : j; const float over = std::fabs(bed[i] - bed[j]) - float(river::rest_slope(hardness[high], loose[high])) * cell * (a && b ? 1.4142f : 1);
        if (over > 0 && (cut[i] > 0 || cut[j] > 0)) sum += high == i ? -0.1f * over : 0.1f * over;
      }
      dropped[i] = sum;
    });
    each([&](int i) {
      float d = dropped[i]; if (d < 0) cut[i] = 1;
      if (d > 0 && ice[i] > 5) load[i] += d; else { bed[i] += d; worn[i] += std::max(0.0f, -d - loose[i]); loose[i] = std::max(0.0f, loose[i] + d); }
    });
  }
}

// Ice too thin to stand on the sea floor floats off and breaks into bergs. Sea level is height 0.
void Sheet::calve() {
  each([&](int i) { if (bed[i] < 0 && ice[i] * DENSITY < -bed[i] * 1028) ice[i] = 0; });
}

void Sheet::finish() {
  each([&](int i) { surface[i] = bed[i] + ice[i]; }); copy_rim(surface); copy_rim(bed);
  each([&](int i) { Motion m = motion(i); float v = ice[i] > 1 ? m.bed + m.top : 0; slide[i] = ice[i] > 1 ? m.bed : 0; speed_e[i] = v * m.east; speed_n[i] = v * m.north; });
  copy_rim(speed_e); copy_rim(speed_n);
  each([&](int i) {
    crevasse[i] = 0; if (ice[i] < 10) return;
    const snow::Frame& f = frame[i]; const float det = f.xe * f.yn - f.xn * f.ye;
    auto change = [&](const std::vector<float>& v, float& e, float& no) { float dx = (v[i + 1] - v[i - 1]) / 2, dy = (v[i + W] - v[i - W]) / 2; e = (dx * f.yn - dy * f.xn) / det; no = (dy * f.xe - dx * f.ye) / det; };
    float ee, en, ne, nn; change(speed_e, ee, en); change(speed_n, ne, nn);
    const float mean = (ee + nn) / 2, a = (ee - nn) / 2, b = (en + ne) / 2, stretch = mean + std::sqrt(a * a + b * b);
    if (stretch <= 0) return;
    const float tension = std::cbrt(stretch / SOFTNESS);  // Pa; ice breaks above about 1 bar, and the crack goes down until the weight closes it (Nye 1955)
    if (tension < 1e5f) return;
    crevasse[i] = std::min(ice[i], 2 * tension / (DENSITY * gravity)); float turn = std::atan2(b, a) / 2 * 57.29578f + 90; crevasse_direction[i] = turn < 0 ? turn + 180 : turn >= 180 ? turn - 180 : turn;
  });
}
}  // namespace cw::ice

namespace cw {
// Ice on a whole planet: grows from nothing at a coarse level, where a step is long, then again at each finer level from the ice of the last.
void ice_sheets(World& world, double years) {
  const Grid& g = world.grid; std::vector<float> older; int before = 0;
  auto coarse = [&](const char* name, int level, float missing) {  // mean over the cells of a coarser level
    const int k = 1 << (g.level - level); const int64_t n = g.n / k; std::vector<float> out(size_t(6 * n * n), missing);
    if (!world.has(name)) return out;
    auto f = world.field(name);
#pragma omp parallel for
    for (int64_t i = 0; i < 6 * n * n; i++) { double sum = 0; const int64_t face = i / (n * n), y = i / n % n, x = i % n; for (int b = 0; b < k; b++) for (int a = 0; a < k; a++) sum += f[size_t((face * g.n + y * k + b) * g.n + x * k + a)]; out[size_t(i)] = float(sum / k / k); }
    return out;
  };
  const float sink = ice::DENSITY / float(river::MANTLE);  // the crust gives way under the ice until it floats on the mantle
  for (int level = std::min(1, g.level); level <= g.level; level++) {
    Grid here(g.planet, level); ice::Sheet s(here); const int n = s.n;
    auto put = [&](std::vector<float>& to, const char* name, float missing) { auto v = coarse(name, level, missing); for (int f = 0; f < 6; f++) for (int y = 0; y < n; y++) std::copy_n(&v[size_t((f * n + y) * n)], n, &to[size_t(s.at(f, 0, y))]); };
    put(s.bed, "ground", 0); put(s.loose, "loose", 0); put(s.hardness, "hardness", 0.5f); put(s.air.warmth, "warmth", 273.15f); put(s.air.swing, "warmth_swing", 0); put(s.air.rain, "rain", 0);
    std::vector<float> old_ice(s.size), dry = s.bed;
    put(old_ice, "ice", 0); for (size_t i = 0; i < s.size; i++) s.bed[i] = dry[i] += sink * old_ice[i];  // ground as it was before earlier ice pressed it down
    s.air.height = s.bed;
    for (int f = 0; f < 6; f++) for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) if (before) { int m = before; old_ice[size_t(s.at(f, x, y))] = older[size_t((f * m + y / 2) * m + x / 2)]; }
    s.ice = old_ice;
    const double span = before ? years / 10 : years; const int parts = before ? 4 : 20;
    for (int p = 0; p < parts; p++) {
      s.calve(); s.weather(0); s.run(span / parts, 0);
      for (size_t i = 0; i < s.size; i++) s.bed[i] += (dry[i] - sink * s.ice[i] - s.bed[i]) * 0.5f;
    }
    s.calve(); before = n; older.assign(size_t(6) * n * n, 0); double volume = 0, covered = 0, all = 0; float thick = 0;
    for (int64_t i = 0; i < here.cells; i++) { float h = s.ice[size_t(s.at(int(i / n / n), int(i % n), int(i / n % n)))]; older[size_t(i)] = h; double a = here.area(i); volume += h * a; covered += h > 10 ? a : 0; all += a; thick = std::max(thick, h); }
    printf("level %d: ice on %.2f%% of the planet, %.2f million km3, thickest %.0f m, solver error %.2f%% of the snow\n", level, 100 * covered / all, volume / 1e15, thick, 100 * s.drifted / s.fallen);
    fflush(stdout);
    if (level < g.level) continue;
    s.finish();
    auto get = [&](const char* name, const std::vector<float>& from) { auto f = world.field(name); for (int face = 0; face < 6; face++) for (int y = 0; y < n; y++) std::copy_n(&from[size_t(s.at(face, 0, y))], n, &f[size_t((face * int64_t(n) + y) * n)]); };
    get("ice", s.ice); get("ice_flow_e", s.speed_e); get("ice_flow_n", s.speed_n); get("ice_slide", s.slide); get("crevasse", s.crevasse); get("crevasse_direction", s.crevasse_direction); get("ground", s.bed);
  }
}
}  // namespace cw
