#include "crust.layers.hpp"
#include <algorithm>
#include <array>
#include <numeric>
namespace cw {
namespace {
struct Kind { double density, hardness; };
constexpr Kind KIND[] = {
#define ROCK(number, name, density, hardness, strength) {density, hardness},
#include "../state/rocks.def"
#undef ROCK
};
// How far a thin elastic plate sinks at distance x (in bending lengths) from a point load: 1/(1 + k^4) turned back into space.
std::vector<float> dent(int steps, double reach) {
  std::vector<float> w(size_t(steps) + 1);
#pragma omp parallel for
  for (int i = 0; i <= steps; i++) { double x = reach * i / steps, s = 0; const double dk = 0.01; for (int j = 0; j < 4000; j++) { double k = (j + 0.5) * dk; s += k * std::cyl_bessel_j(0, k * x) / (1 + k * k * k * k) * dk; } w[size_t(i)] = float(s); }
  return w;
}
}  // namespace

// Floating alone would give every column its own height. A real plate is stiff: it carries small loads, sinks around big ones, and a slab
// that hangs on its edge bends it down into a trench with a low swell in front.
void bend(World& w, const CrustRules& R, const Columns& c) {
  const Grid& g = w.grid; const Grid s(g.planet, std::min(g.level, 1)); const int64_t f = g.n / s.n;
  auto ground = w.field("ground_start"), crust = w.field("crust"), part = w.field("continent"), age = w.field("crust_age");
  std::vector<double> size(size_t(s.cells)), root(size), stiff(size), pull(size);
#pragma omp parallel for
  for (int64_t i = 0; i < s.cells; i++) { int64_t x = i % s.n, y = i / s.n % s.n, face = i / (s.n * s.n); double k = 1.0 / double(f * f);
    for (int64_t b = 0; b < f; b++) for (int64_t a = 0; a < f; a++) { size_t j = size_t(g.index({int(face), x * f + a, y * f + b}));
        // lava poured on sea floor lies on the plate; the roots of arcs and continents grew from below and float
        root[size_t(i)] += k * R.crust / R.mantle * std::max(0.f, 1 - part[j] / 0.3f) * std::max(0.f, crust[j] - 6000);
        // stiff thickness: sea floor down to 450 degrees; old quiet continents 60 km, fresh hot belts 12 km (Watts 2001)
        double sea_floor = 4200 * std::sqrt(std::clamp(age[j] / 1e6, 1.0, 90.0)), land = 12e3 + 48e3 * (1 - std::exp(-c.quiet[j] / 400e6)); stiff[size_t(i)] += k * (part[j] * land + (1 - part[j]) * sea_floor); } }
  constexpr int STEPS = 400; constexpr double REACH = 6; static const auto shape = dent(STEPS, REACH); std::vector<float> change(size_t(s.cells));
#pragma omp parallel for schedule(dynamic, 1024)
  for (int64_t i = 0; i < s.cells; i++) {
    double rigid = 7e10 * std::pow(stiff[size_t(i)], 3) / (12 * (1 - 0.0625)), lift = (R.mantle - (ground[size_t(g.index({s.cell(i).face, s.cell(i).x * f, s.cell(i).y * f}))] < 0 ? R.sea : 0)) * R.gravity, length_ = std::pow(rigid / lift, 0.25);
    V3 d = s.middle(i); Cell m = s.cell(i); int64_t r = std::min<int64_t>(int64_t(std::ceil(4.5 * length_ / (0.7 * s.radius * M_PI / 2 / double(s.n)))), 24); double sum = 0, all = 0, drag = 0;
    for (int64_t b = -r; b <= r; b++) for (int64_t a = -r; a <= r; a++) { int64_t o = s.index(wrap(s.n, {m.face, m.x + a, m.y + b})); double x = length(s.middle(o) - d) * s.radius / length_; if (x >= REACH - 0.02) continue;
        double q = x / REACH * STEPS; int k = int(q); double v = shape[size_t(k)] + (q - k) * (shape[size_t(k) + 1] - shape[size_t(k)]); v *= s.area(o); sum += v * root[size_t(o)]; drag += v * pull[size_t(o)]; all += v; }
    // the edge of the plate is broken, so it sinks twice as far as an unbroken one
    change[size_t(i)] = float(root[size_t(i)] - sum / all - 2 * drag / all / lift);
  }
#pragma omp parallel for
  for (int64_t i = 0; i < g.cells; i++) { FacePoint p = locate(g.middle(i)); double x = (p.a + 1) / 2 * double(s.n) - 0.5, y = (p.b + 1) / 2 * double(s.n) - 0.5; int64_t a = int64_t(std::floor(x)), b = int64_t(std::floor(y)); double u = x - double(a), v = y - double(b);
    auto at = [&](int64_t X, int64_t Y) { return double(change[size_t(s.index(wrap(s.n, {p.face, X, Y})))]); };
    ground[size_t(i)] += float((1 - v) * ((1 - u) * at(a, b) + u * at(a + 1, b)) + v * ((1 - u) * at(a, b + 1) + u * at(a + 1, b + 1))); }
}

void layers(World& w, const CrustRules&, const Columns& c) {
  const Grid& g = w.grid; const size_t cells = size_t(g.cells); const double step = g.radius * M_PI / 2 / double(g.n);
  auto ground = w.field("ground_start"), part = w.field("continent"), rock = w.field("rock"), hard = w.field("hardness"), old = w.field("rock_age");
  auto bed_e = w.field("bed_e"), bed_n = w.field("bed_n"), thick = w.field("bed_thickness"), height = w.field("bed_height"), crack = w.field("crack_direction"), gap = w.field("crack_spacing");
  // Folding. Layers squeezed from the side buckle, and one width grows fastest: about 2 pi (stiff / 6 soft)^(1/3) times the thickness
  // of the stiff layers (Biot 1961). Some 4 km of rock 20 times stiffer than what is below: 38 km. It grows from a tiny disturbance.
  const double width = 38e3; std::vector<float> fold(cells);
  if (width > 6 * step) {
    std::vector<float> dx(cells), dy(cells), z(cells), y(cells); const double l2 = std::pow(width / (2 * M_PI) / step, 2), dt = std::min(0.2, 1.6 / std::pow(4 * l2 + 1, 2) * 4);
#pragma omp parallel for
    for (size_t i = 0; i < cells; i++) {  // squeeze direction in steps of the grid
      double e = c.along_e[i], n = c.along_n[i]; V3 d = g.middle(int64_t(i)); double t = 0.5 * std::atan2(n, e); V3 s = Grid::east(d) * std::cos(t) + Grid::north(d) * std::sin(t); Cell k = g.cell(int64_t(i));
      double u = dot(s, FACE_U[k.face]), v = dot(s, FACE_V[k.face]), a = dot(d, FACE_N[k.face]); u -= dot(d, FACE_U[k.face]) / a * dot(s, FACE_N[k.face]); v -= dot(d, FACE_V[k.face]) / a * dot(s, FACE_N[k.face]); double l = std::hypot(u, v);
      dx[i] = float(u / l); dy[i] = float(v / l); z[i] = float(1e-3 * disturbance(7, k.face, k.x, k.y));
    }
    auto pass = [&](const std::vector<float>& from, std::vector<float>& to, auto finish) {
#pragma omp parallel for
      for (size_t i = 0; i < cells; i++) { if (std::hypot(c.along_e[i], c.along_n[i]) < 0.03f) { to[i] = 0; continue; }
        float v[8]; for (int k = 0; k < 8; k++) v[k] = from[size_t(g.neighbour(int64_t(i), k))]; float a = dx[i], b = dy[i], m = from[i];
        float across = a * a * (v[0] + v[4] - 2 * m) + b * b * (v[2] + v[6] - 2 * m) + 0.5f * a * b * (v[1] + v[5] - v[3] - v[7]), all = v[0] + v[2] + v[4] + v[6] - 4 * m; to[i] = finish(i, m, across, all - across); } };
    for (int k = 0; k < int(30 / dt); k++) {
      pass(z, y, [&](size_t, float m, float across, float) { return m + float(l2) * across; });
      auto was = z;
      pass(y, z, [&](size_t i, float m, float across, float) { float o = was[i]; return o + float(dt) * (0.6f * o - (m + float(l2) * across) - o * o * o); });
      pass(z, y, [&](size_t, float m, float, float along) { return m + 0.1f * along; }); z.swap(y);
    }
#pragma omp parallel for
    for (size_t i = 0; i < cells; i++) fold[i] = float(z[i] * std::min(3000.0, width / M_PI * std::sqrt(0.2 * std::hypot(c.along_e[i], c.along_n[i]))));  // a bed bent into waves this high has shortened by this much
  }
  // The stack: the middle of the sediment pile was level when it was laid down; folds and the sinking basin bent it since.
  std::vector<float> level(cells);
#pragma omp parallel for
  for (size_t i = 0; i < cells; i++) {
    double left = std::exp(-c.worn[i] / 3000.0); ground[i] += float(0.5 * fold[i] * left * part[i]);  // the tops of the folds are worn, more so where much rock is gone
    level[i] = float(ground[i] - c.cover[i] - 0.5 * fold[i] * left * part[i] + fold[i]);
  }
#pragma omp parallel for
  for (size_t i = 0; i < cells; i++) {
    V3 d = g.middle(int64_t(i)), e = Grid::east(d), n = Grid::north(d); double gg[5] = {};  // slope of the bed, from the eight neighbours
    for (int k = 0; k < 8; k++) { size_t o = size_t(g.neighbour(int64_t(i), k)); V3 q = (g.middle(int64_t(o)) - d) * g.radius; double a = dot(q, e), b = dot(q, n), h = level[o] - level[i]; gg[0] += a * a; gg[1] += a * b; gg[2] += b * b; gg[3] += a * h; gg[4] += b * h; }
    double det = gg[0] * gg[2] - gg[1] * gg[1]; bed_e[i] = float(std::clamp((gg[2] * gg[3] - gg[1] * gg[4]) / det, -0.99, 0.99)); bed_n[i] = float(std::clamp((gg[0] * gg[4] - gg[1] * gg[3]) / det, -0.99, 0.99));
    double up = ground[i] - level[i], pile = c.cover[i]; height[i] = float(up); int k = int(rock[i]); double fresh = 0;
    if (part[i] > 0.4 && pile > 300) {  // which rock: how deep the water was when this layer was laid down
      double share = std::clamp(up / std::max(pile, 1.0), 0.0, 1.0), when = c.start[i] + (c.now - c.start[i]) * share; size_t a = size_t(std::clamp(when / 10e6, 0.0, double(c.sea.size() - 1)));
      double deep = c.sea[a] - c.sea.back() - (ground[i] - (1 - share) * 0.15 * pile); bool warm = std::fabs(d.z) < 0.6;
      k = deep < -300 ? 9 : deep < 20 ? 6 : deep < 150 ? (warm ? 8 : 6) : deep < 400 && warm ? 8 : 7; fresh = c.now - when;
      if (std::hypot(c.along_e[i], c.along_n[i]) > 0.6 && c.worn[i] > 4000) k = k == 6 ? 10 : k == 8 ? 21 : k == 7 ? 5 : k;  // buried and squeezed: sandstone turns to quartzite, lime to marble, mud to slate
    }
    rock[i] = float(k); hard[i] = float(KIND[k].hardness); if (fresh > 0) old[i] = float(std::log2(std::max(1e4, fresh)));
    // thickness of one bed, m: muds are thin, shallow sands and limes thicker, lava as thick as one flow; deep rock comes in sheets
    double bed = k == 7 || k == 5 ? 0.15 : k == 6 || k == 10 ? 1 : k == 8 || k == 21 ? 0.8 : k == 9 ? 2 : k == 2 ? 6 : k == 11 ? 4 : k == 4 ? 0.3 : 3; thick[i] = float(std::log2(bed));
    gap[i] = float(std::log2(bed * (k == 7 || k == 5 ? 0.7 : 1.1)));  // cracks stand about as far apart as the bed is thick (Bai and Pollard 2000)
    double squeeze = std::hypot(c.along_e[i], c.along_n[i]), t = 0.5 * std::atan2(c.along_n[i], c.along_e[i]);  // cracks open along the squeeze
    if (squeeze < 0.03) t = std::atan2(bed_n[i], bed_e[i]);  // elsewhere across the slope of the basin
    t = t * 180 / M_PI; crack[i] = float(t - 180 * std::floor(t / 180));
  }
}
}  // namespace cw
