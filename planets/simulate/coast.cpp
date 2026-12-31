#include "coast.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <numbers>
#include <string>
namespace cw {
namespace {
constexpr double PI = std::numbers::pi, SEA = 1025, GRAIN = 2650, PORES = 0.4, YEAR = 3.156e7;  // kg/m3, kg/m3, share, s
constexpr int DIRS = 32, STEPS = 512;                                                           // wave directions, a power of two; rows of the depth table
constexpr double DEEPEST = 200, SHALLOW = 0.15;                                                 // m
float wear(float hardness) { return std::pow(10.f, -3 * hardness); }                            // shale 0.35, sandstone 0.03, granite 0.003

// Speeds of a wave of one period, by depth. Rows are even in the square root of the depth, so shallow water is resolved.
struct Speeds {
  float c[STEPS + 1], cg[STEPS + 1], friction[STEPS + 1];  // m/s, m/s, power lost to the bed per unit of power carried, 1/m
  Speeds(double period, double g) {
    double w = 2 * PI / period;
    for (int i = 0; i <= STEPS; i++) {
      double h = std::max(1e-3, DEEPEST * i * i / double(STEPS * STEPS)), k = w * w / g / std::sqrt(std::tanh(w * w * h / g));
      for (int n = 0; n < 20; n++) { double t = std::tanh(k * h), f = g * k * t - w * w, d = g * (t + k * h * (1 - t * t)); k -= f / d; }
      double kh = k * h; c[i] = float(w / k); cg[i] = float(w / k * 0.5 * (1 + (kh > 40 ? 0 : 2 * kh / std::sinh(2 * kh))));
      friction[i] = kh > 40 ? 0 : float(0.067 * w * w / (g * g * std::pow(std::sinh(kh), 2)) / cg[i]);  // JONSWAP bed friction, 0.067 m2/s3
    }
  }
  static int row(float h) { return std::min(STEPS, int(std::sqrt(std::max(h, 0.f) / float(DEEPEST)) * STEPS + 0.5f)); }
};
}  // namespace

Coast::Coast(int nx, int ny, double cell) : nx(nx), ny(ny), cell(cell), gravity(11.7), tide(1.5) {
  for (auto* f : {&rock, &mud, &sand, &hardness, &wave_height, &power, &drift_x, &drift_y, &grain, &notch, &hit, &swash}) f->assign(size_t(nx) * ny, 0.f);
  std::fill(grain.begin(), grain.end(), 0.3f);
}

std::vector<SeaState> sea_climate(double wind_x, double wind_y, double turn, double fetch, double tide, double g) {
  double u = std::hypot(wind_x, wind_y), from = std::atan2(-wind_y, -wind_x);
  std::vector<SeaState> r;
  const double strength[3] = {0.45, 0.75, 1.15}, share[3] = {0.62, 0.32, 0.06}, level[3] = {-0.3, 0.2, 0.5};  // calm, windy, storm with its surge
  for (int d = -2; d <= 2; d++) for (int s = 0; s < 3; s++) {
    double weight = std::exp(-0.5 * d * d); WindSea w = wind_sea(u * strength[s], fetch, g);
    r.push_back({from + d * (0.2 + 0.7 * turn) * 0.6, w.height, w.period, level[s] * tide + 0.1 * w.height, share[s] * weight / 2.4837});
  }
  return r;
}

// Follows wave power along rays. Without losses, energy × speed × group speed stays the same for each direction along a ray (Longuet-Higgins 1957),
// so shoaling and bending need no further terms. Each cell looks back to the line between two cells upwind of it.
void Coast::waves() {
  const int cells = nx * ny; const float rho_g = float(SEA * gravity);
  for (auto* f : {&wave_height, &power, &drift_x, &drift_y, &hit}) std::fill(f->begin(), f->end(), 0.f);
  std::fill(swash.begin(), swash.end(), float(-1e3));
  std::vector<float> z(cells); for (int i = 0; i < cells; i++) z[i] = float(ground(i));
  constexpr int Q = DIRS / 4;  // a quarter of the directions; each quarter has its own block of memory, because each is visited on its own
  auto at = [cells](int i, int d) { return (d / Q * cells + i) * Q + d % Q; };
  float co[DIRS], si[DIRS], len[DIRS], lean[DIRS]; int wide[DIRS];  // direction; cells travelled per step; share of the corner cell; whether x is the long side
  for (int d = 0; d < DIRS; d++) {
    co[d] = float(std::cos((d + 0.5) * 2 * PI / DIRS)), si[d] = float(std::sin((d + 0.5) * 2 * PI / DIRS));
    float ax = std::fabs(co[d]), ay = std::fabs(si[d]); wide[d] = ax > ay; len[d] = 1 / std::max(ax, ay); lean[d] = std::min(ax, ay) * len[d];
  }
  const bool fresh = seas.size() != climate.size(); if (fresh) seas.assign(climate.size(), {});
  #pragma omp parallel for schedule(dynamic, 1)
  for (size_t s = 0; s < climate.size(); s++) {
    const SeaState& w = climate[s]; const Speeds v(w.period, gravity);
    auto& [flux, total, high, out_p, out_x, out_y, out_hit, out_swash] = seas[s];  // the last field is a good first guess for the next
    if (fresh) { flux.assign(size_t(cells) * DIRS, 0.f); for (auto* f : {&total, &high, &out_p, &out_x, &out_y, &out_hit, &out_swash}) f->assign(cells, 0.f); }
    std::vector<float> depth(cells), next(cells); std::vector<short> row(cells);
    for (int i = 0; i < cells; i++) depth[i] = float(w.level) - z[i], row[i] = short(Speeds::row(depth[i]));
    float sea[DIRS], sum = 0;  // the open sea: energy spread as cos^4 of the angle to the wind
    for (int d = 0; d < DIRS; d++) { float a = -(co[d] * float(std::cos(w.from)) + si[d] * float(std::sin(w.from))); sea[d] = a > 0 ? a * a * a * a : 0; sum += sea[d]; }
    const float deep = float(w.height * w.height / 16) * v.c[STEPS] * v.cg[STEPS];  // m2 * m2/s2
    for (float& e : sea) e *= deep / sum;
    auto edge = [&](int x, int y) { return x == 0 || y == 0 || x == nx - 1 || y == ny - 1; };
    for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) if (int i = y * nx + x; edge(x, y) && depth[i] > 8) for (int d = 0; d < DIRS; d++) flux[at(i, d)] = sea[d];
    for (int round = 0; round < (fresh ? 3 : 1); round++) {
      std::fill(out_p.begin(), out_p.end(), 0.f); std::fill(out_x.begin(), out_x.end(), 0.f); std::fill(out_y.begin(), out_y.end(), 0.f); std::fill(out_hit.begin(), out_hit.end(), 0.f);
      std::fill(next.begin(), next.end(), 0.f);
      for (int q = 0; q < 4; q++) {  // directions that travel toward the same corner share one order of visiting
        const int sx = q == 0 || q == 3 ? 1 : -1, sy = q < 2 ? 1 : -1, first = q * Q;
        for (int yy = 1; yy < ny - 1; yy++) for (int xx = 1; xx < nx - 1; xx++) {
          const int x = sx > 0 ? xx : nx - 1 - xx, y = sy > 0 ? yy : ny - 1 - yy, i = y * nx + x, ix = i - sx, iy = i - sy * nx, id = i - sy * nx - sx;
          const bool land = depth[i] < SHALLOW;
          if (land && depth[ix] < SHALLOW && depth[iy] < SHALLOW && depth[id] < SHALLOW) { memset(&flux[at(i, first)], 0, sizeof(float) * Q); continue; }
          const int r = row[i]; const float c = v.c[r], cg = v.cg[r], to_height2 = 16 / (c * cg);
          float bend_x = 0, bend_y = 0, keep = 1;
          if (!land) {
            auto speed = [&](int j) { return depth[j] < SHALLOW ? c : v.c[row[j]]; };
            bend_x = (speed(i + 1) - speed(i - 1)) / (2 * c); bend_y = (speed(i + nx) - speed(i - nx)) / (2 * c);  // per cell
            // breaking: Thornton and Guza 1983, for waves of many heights
            float h = depth[i], rms = std::sqrt(total[i] * to_height2 / 2), over = rms / (0.42f * h), q5 = 1 + over * over;
            float lost = 1.33f * 8 * float(std::sqrt(PI)) * 3 / 16 * rms * rms * rms / (float(w.period) * 0.42f * 0.42f * h * h * h) * (1 - 1 / (q5 * q5 * std::sqrt(q5))) / cg + v.friction[r];
            keep = 1 / (1 + lost * float(cell));
          }
          float in[Q], hits[Q]; const float* f0 = flux.data();
          #pragma omp simd
          for (int n = 0; n < Q; n++) {
            float turn = std::clamp((bend_x * si[first + n] - bend_y * co[first + n]) * len[first + n], -0.6f, 0.6f) * float(DIRS / (2 * PI));  // how far the ray turned, in directions
            float from = float(first + n + DIRS) - turn; int whole = int(from), d0 = whole & (DIRS - 1), d1 = (whole + 1) & (DIRS - 1); float f = from - float(whole), t = lean[first + n]; const int side = wide[first + n] ? ix : iy;
            float near = (1 - t) * ((1 - f) * f0[at(side, d0)] + f * f0[at(side, d1)]), far = t * ((1 - f) * f0[at(id, d0)] + f * f0[at(id, d1)]);
            in[n] = near + far;
          }
          if (land) {
            const float to_power = rho_g / v.c[std::max({row[ix], row[iy], row[id]})]; const bool open_x = depth[ix] >= SHALLOW, open_y = depth[iy] >= SHALLOW;
            for (int n = 0; n < Q; n++) {
              const int d = first + n; hits[n] = in[n] * to_power * ((open_x ? std::fabs(co[d]) : 0) + (open_y ? std::fabs(si[d]) : 0));  // W/m that runs into the shore
              out_hit[i] += hits[n]; out_p[i] += hits[n] / float(cell); out_x[i] += hits[n] / float(cell) * co[d]; out_y[i] += hits[n] / float(cell) * si[d];
            }
            memset(&flux[at(i, first)], 0, sizeof(float) * Q); continue;
          }
          const float to_loss = (1 - keep) * rho_g / (c * float(cell)); float left = 0, p = 0, px = 0, py = 0; float* own = &flux[at(i, first)];
          #pragma omp simd reduction(+ : left, p, px, py)
          for (int n = 0; n < Q; n++) {
            float e = in[n] * to_loss / len[first + n]; own[n] = in[n] * keep; left += own[n]; p += e; px += e * co[first + n]; py += e * si[first + n];
          }
          next[i] += left; out_p[i] += p; out_x[i] += px; out_y[i] += py;
        }
      }
      total.swap(next);
    }
    // highest wash on a beach face of slope 0.08 (Stockdon and others 2006), from the waves of the open sea
    const float l0 = float(gravity * w.period * w.period / (2 * PI)), b = 0.08f, root = std::sqrt(float(w.height) * l0), wash = 1.1f * (0.35f * b * root + 0.5f * root * std::sqrt(0.563f * b * b + 0.004f));
    const float open = 0.3f * rho_g / 16 * float(w.height * w.height) * v.cg[STEPS] / float(cell);
    for (int i = 0; i < cells; i++) high[i] = 4 * std::sqrt(total[i] / (v.c[row[i]] * v.cg[row[i]])), out_swash[i] = out_p[i] > 0 ? float(w.level) + wash * std::sqrt(std::min(1.f, out_p[i] / open)) : -1e3f;
  }
  #pragma omp parallel for
  for (int i = 0; i < cells; i++) for (size_t s = 0; s < seas.size(); s++) {
    const Sea& o = seas[s]; const float share = float(climate[s].share);
    wave_height[i] += share * o.high[i]; power[i] += share * o.p[i]; drift_x[i] += share * o.x[i]; drift_y[i] += share * o.y[i]; hit[i] += share * o.hit[i]; swash[i] = std::max(swash[i], o.swash[i]);
  }
}

// Waves undercut the rock they reach. The cliff falls, part of it stays as sand and shields the foot until it is carried away. Under water the bed is worn down slowly.
void Coast::cut(double years) {
  const float low = float(-0.4 * tide), area = float(cell * cell); double cut = 0, made = 0, washed = 0;
  #pragma omp parallel for reduction(+ : cut, made, washed)
  for (int y = 1; y < ny - 1; y++) for (int x = 1; x < nx - 1; x++) {
    int i = y * nx + x; if (power[i] <= 0) continue;
    float before = rock[i], w = wear(hardness[i]);
    if (rock[i] > low + 0.05f) {
      float rate = 1.0f * hit[i] / 10'000 * w * std::exp(-sand[i] / 1.5f);  // m/year: 1 m for the softest clay under 10 kW per metre of shore
      notch[i] = std::min(1.f, notch[i] + rate * float(years / cell)); rock[i] = top[i] + (low - top[i]) * notch[i];
    } else rock[i] -= 3.4e-4f * power[i] * w * std::exp(-(sand[i] + mud[i]) / 0.5f) * float(years);
    if (mud[i] > 0) { float m = std::min(mud[i], 2e-3f * power[i] * std::exp(-sand[i] / 0.3f) * float(years)); mud[i] -= m; washed += m * area; }
    float gone = before - rock[i], sandy = 0.15f + 0.45f * std::min(1.f, hardness[i] * 1.5f);  // clay rocks leave little sand
    sand[i] += gone * sandy; cut += gone * area; made += gone * sandy * area;
  }
  moved.cut += cut; moved.to_sand += made; moved.to_mud += cut - made; moved.washed_out += washed;
}

// Sand moves with the power that breaking waves lose. Along the shore this is the CERC rule (Komar and Inman 1970): underwater weight carried = 0.77 × the push along the shore.
// Across the shore, waves push sand up and its weight pulls it back, so that a beach settles into Dean's shape: depth = A × distance^(2/3).
void Coast::carry(double years) {
  const int cells = nx * ny; const float per_push = float(0.77 * YEAR / ((GRAIN - SEA) * gravity * (1 - PORES)));  // m2/year of sand for each W/m2
  const double dt = 0.02 * std::max(1.0, cell / 64); const float settle_speed = float(0.2 * cell * cell / dt);
  std::vector<float> z(cells), smooth(cells), other(cells), lx(cells), ly(cells), nx_(cells), ny_(cells), k(cells), fx(cells), fy(cells);
  for (int i = 0; i < cells; i++) z[i] = smooth[i] = float(ground(i));
  auto blur = [&](std::vector<float>& f, int times) {
    for (int n = 0; n < times; n++) {
      #pragma omp parallel for
      for (int y = 1; y < ny - 1; y++) for (int x = 1; x < nx - 1; x++) { int i = y * nx + x; other[i] = 0.25f * f[i] + 0.125f * (f[i - 1] + f[i + 1] + f[i - nx] + f[i + nx]) + 0.0625f * (f[i - nx - 1] + f[i - nx + 1] + f[i + nx - 1] + f[i + nx + 1]); }
      for (int y = 1; y < ny - 1; y++) memcpy(&f[y * nx + 1], &other[y * nx + 1], sizeof(float) * (nx - 2));
    }
  };
  for (float& h : smooth) h = std::min(h, 3.f);  // the shape of the shore, not of the hills behind it
  blur(smooth, 4);
  std::vector<float> px = drift_x, py = drift_y, p = power; blur(px, 2); blur(py, 2); blur(p, 2);  // sand and currents need some way to stop
  #pragma omp parallel for
  for (int y = 1; y < ny - 1; y++) for (int x = 1; x < nx - 1; x++) {
    int i = y * nx + x; if (p[i] < 0.3f) continue;
    float gx = smooth[i + 1] - smooth[i - 1], gy = smooth[i + nx] - smooth[i - nx], g = std::sqrt(gx * gx + gy * gy) + 1e-6f; gx /= g; gy /= g;
    float across = px[i] * gx + py[i] * gy; k[i] = settle_speed * p[i] / (p[i] + 1);
    lx[i] = per_push * (px[i] - across * gx); ly[i] = per_push * (py[i] - across * gy);
    float d = grain[i] * 1e-3f, fall = 1.65f * float(gravity) * d * d / (18e-6f + std::sqrt(0.75f * 0.4f * 1.65f * float(gravity) * d * d * d));  // m/s, Ferguson and Church 2004
    float a = 0.067f * std::pow(100 * fall, 0.44f), h = std::max(0.3f, 0.5f - z[i]), steep = std::min(0.09f, 0.667f * a * std::sqrt(a) / std::sqrt(h));
    float push = across / p[i]; nx_[i] = k[i] * steep * push * gx; ny_[i] = k[i] * steep * push * gy;
  }
  blur(k, 1);
  for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) if (x < 3 || y < 3 || x > nx - 4 || y > ny - 4) k[y * nx + x] = 0;  // nothing passes the edge of the map
  struct Run { int y, from, to; }; std::vector<Run> runs;  // the stretches of each row where waves reach the bed
  for (int y = 1; y < ny - 2; y++) for (int x = 1; x < nx - 2; x++) {
    auto active = [&](int x) { int i = y * nx + x; return k[i] + k[i + 1] + k[i + nx] + k[i - 1] + k[i - nx] > 0; };
    if (!active(x)) continue;
    int from = x; while (x < nx - 2 && active(x) && x - from < 128) x++;
    runs.push_back({y, from, x}); x--;
  }
  const int steps = int(std::ceil(years / dt)), count = int(runs.size()); const float move = float(years / steps / cell), per_cell = 1 / float(cell);
  auto face = [&](int i, int j, float along, float across) {  // m2/year of sand from cell i to cell j
    float ki = k[i] > 0 && k[j] > 0 ? 0.5f * (k[i] + k[j]) : 0, q = along + across - ki * (z[j] - z[i]) * per_cell;
    bool on = q > 0; float have = on ? sand[i] : sand[j], from = on ? z[i] : z[j], to = on ? z[j] : z[i];
    float room = to < from - 0.01f ? 1.f : std::clamp((std::max(swash[i], swash[j]) - to) * 1.5f, 0.f, 1.f), most = 0.2f * have / move;
    return ki > 0 ? std::clamp(q * std::min(1.f, have * 2) * room, -most, most) : 0.f;
  };
  #pragma omp parallel
  for (int n = 0; n < steps; n++) {
    #pragma omp for schedule(static)
    for (int r = 0; r < count; r++) {
      #pragma omp simd
      for (int x = runs[r].from; x < runs[r].to; x++) {
        const int i = runs[r].y * nx + x;
        fx[i] = face(i, i + 1, 0.5f * (lx[i] + lx[i + 1]), 0.5f * (nx_[i] + nx_[i + 1])); fy[i] = face(i, i + nx, 0.5f * (ly[i] + ly[i + nx]), 0.5f * (ny_[i] + ny_[i + nx]));
      }
    }
    #pragma omp for schedule(static)
    for (int r = 0; r < count; r++) {
      #pragma omp simd
      for (int x = runs[r].from; x < runs[r].to; x++) {
        const int i = runs[r].y * nx + x; float dz = (fx[i - 1] - fx[i] + fy[i - nx] - fy[i]) * move; sand[i] += dz; z[i] += dz;
      }
    }
  }
}

// Mud settles where the water is calm and builds flats up to high water, where salt plants hold it. Rivers and falling cliffs bring it.
void Coast::settle(double years) {
  const float high = float(0.45 * tide); const int cells = nx * ny;
  #pragma omp parallel for
  for (int i = 0; i < cells; i++) {
    float h = high - float(ground(i)); if (h <= 0 || h > 60) continue;
    mud[i] += std::min(h, 2.5e-3f * float(years) * std::exp(-wave_height[i] / 0.08f) * std::min(1.f, h / 2));
  }
}

// Ground that waves have made steeper than its rock can bear slides: 27 degrees for clay, 75 for the hardest rock. A slope that already stood steeper stays.
void Coast::slide() {
  const float area = float(cell * cell);
  for (int pass = 0; pass < 4; pass++) for (int y = 1; y < ny - 1; y++) for (int x = 1; x < nx - 1; x++) {
    int i = y * nx + x; if (rock[i] < 1) continue;
    float steep = 0.5f + 3.2f * hardness[i] * hardness[i];
    for (int j : {i - 1, i + 1, i - nx, i + nx}) {
      float over = float(ground(i) - ground(j)) - std::max(steep * float(cell), stood[i] - stood[j]); if (over <= 0) continue;
      float m = std::min(over * 0.25f, rock[i]), keep = 0.15f + 0.45f * std::min(1.f, hardness[i] * 1.5f);
      rock[i] -= m; top[i] = notch[i] < 0.99f ? (rock[i] + float(0.4 * tide) * notch[i]) / (1 - notch[i]) : rock[i]; sand[j] += m * keep;
      moved.cut += m * area; moved.to_sand += m * keep * area; moved.to_mud += m * (1 - keep) * area;
    }
  }
}

// The still water line as a smooth distance, with the travel time of waves and the height of the cliff carried outward from the nearest point of the line.
void Coast::outline() {
  const int cells = nx * ny; const float far = 1e9f, reach = std::max(3000.f, float(6 * cell)); std::vector<float> z(cells); std::vector<char> sea(cells); std::vector<int> open;
  for (int i = 0; i < cells; i++) { z[i] = float(ground(i)); int x = i % nx, y = i / nx; if ((x == 0 || y == 0 || x == nx - 1 || y == ny - 1) && z[i] < -8) sea[i] = 1, open.push_back(i); }
  while (!open.empty()) { int i = open.back(), x = i % nx, y = i / nx; open.pop_back(); for (int k = 0; k < 4; k++) { int u = x + (k == 0) - (k == 1), v = y + (k == 2) - (k == 3), j = v * nx + u; if (u >= 0 && v >= 0 && u < nx && v < ny && !sea[j] && z[j] < 0) sea[j] = 1, open.push_back(j); } }
  shore.assign(cells, far); shore_time.assign(cells, far); for (auto* f : {&cliff, &wash, &beach}) f->assign(cells, 0); std::vector<float> speed(cells);
  for (int i = 0; i < cells; i++) speed[i] = std::min(12.f, std::sqrt(float(gravity) * std::max(0.3f, -z[i])));
  for (int y = 1; y < ny - 1; y++) for (int x = 1; x < nx - 1; x++) {  // cells beside the line: how far it is, by the heights on both sides
    int i = y * nx + x; float sum = 0; bool beside = false;
    for (int axis : {1, nx}) { float best = far; for (int j : {i - axis, i + axis}) if (sea[j] != sea[i]) { float a = std::fabs(z[i]), b = std::fabs(z[j]); a = std::min(a, 4.f), b = std::min(b, 4.f); best = std::min(best, float(cell) * a / (a + b + 1e-3f)), beside = true; } if (best < far) sum += 1 / (best * best + 1e-2f); }
    if (!beside) continue;
    shore[i] = 1 / std::sqrt(sum); shore_time[i] = shore[i] / speed[i]; float loose = 0; int count = 0;
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int j = i + dy * nx + dx; if (!sea[j]) cliff[i] = std::max(cliff[i], z[j]); wash[i] = std::max(wash[i], swash[j]); if (std::fabs(z[j]) < 4) loose += sand[j], count++; }
    beach[i] = count ? std::clamp((loose / count - 0.3f) / 1.5f, 0.f, 1.f) : 0; wash[i] = std::max(wash[i], 0.3f);
  }
  const std::vector<float> given = shore;
  for (int round = 0; round < 2; round++) for (int q = 0; q < 4; q++) for (int yy = 0; yy < ny; yy++) for (int xx = 0; xx < nx; xx++) {  // fast sweeping, Zhao 2005
    const int x = q & 1 ? nx - 1 - xx : xx, y = q & 2 ? ny - 1 - yy : yy, i = y * nx + x; if (given[i] < far) continue;
    auto side = [&](const std::vector<float>& f, int a, int b, bool ia, bool ib) { float u = ia && sea[a] == sea[i] ? f[a] : far, v = ib && sea[b] == sea[i] ? f[b] : far; return std::min(u, v); };
    auto solve = [&](std::vector<float>& f, float cost) {
      float a = side(f, i - 1, i + 1, x > 0, x < nx - 1), b = side(f, i - nx, i + nx, y > 0, y < ny - 1), lo = std::min(a, b), hi = std::max(a, b); if (lo >= far) return false;
      float t = hi - lo >= cost ? lo + cost : 0.5f * (a + b + std::sqrt(2 * cost * cost - (a - b) * (a - b))); if (t >= f[i]) return false; f[i] = t; return true;
    };
    if (solve(shore, float(cell))) { int from = -1; for (int j : {x > 0 ? i - 1 : i, x < nx - 1 ? i + 1 : i, y > 0 ? i - nx : i, y < ny - 1 ? i + nx : i}) if (j != i && sea[j] == sea[i] && (from < 0 || shore[j] < shore[from])) from = j; if (from >= 0) for (auto* f : {&cliff, &wash, &beach}) (*f)[i] = (*f)[from]; }
    if (sea[i]) solve(shore_time, float(cell) / speed[i]);
  }
  for (int i = 0; i < cells; i++) shore[i] = std::min(shore[i], reach) * (sea[i] ? 1 : -1), shore_time[i] = sea[i] ? std::min(shore_time[i], 1300.f) : 0;
  std::vector<float> other(cells);
  for (auto* f : {&shore, &shore, &shore_time, &cliff, &cliff, &cliff, &wash, &wash, &wash, &beach, &beach, &beach}) {  // the grid's own steps are not part of the shore
    other = *f; for (int y = 1; y < ny - 1; y++) for (int x = 1; x < nx - 1; x++) { int i = y * nx + x; const auto& v = other; (*f)[i] = 0.25f * v[i] + 0.125f * (v[i - 1] + v[i + 1] + v[i - nx] + v[i + nx]) + 0.0625f * (v[i - nx - 1] + v[i - nx + 1] + v[i + nx - 1] + v[i + nx + 1]); }
  }
}

// A river fills the sea in front of its mouth up to a plain that falls by 1 in 10,000. When one arm has grown long the river breaks out to another side, so a delta grows in lobes.
// Three parts in ten of what it lays down are sand, on top; the rest is mud (the middle of large deltas).
void Coast::deltas(double years, int turn) {
  std::vector<std::pair<float, int>> open; std::vector<char> seen(mouths.empty() ? 0 : rock.size(), 0); std::vector<int> touched;
  for (const Mouth& m : mouths) {
    double left = m.load * years / (cell * cell); const double side = 2.39996 * turn + m.at; const int mx = m.at % nx, my = m.at / nx;  // the golden angle: never the same side twice
    open.assign(1, {0.f, m.at}); seen[size_t(m.at)] = 1; touched.assign(1, m.at);
    while (!open.empty() && left > 0 && touched.size() < 60'000) {
      std::pop_heap(open.begin(), open.end(), std::greater<>()); const int i = open.back().second; open.pop_back(); const int x = i % nx, y = i / nx; if (x < 2 || y < 2 || x > nx - 3 || y > ny - 3) continue;
      const double way = std::hypot(x - mx, y - my) * cell, fill = std::clamp(0.4 * tide + 0.5 - 1e-4 * way - ground(i), 0.0, left); mud[size_t(i)] += float(0.7 * fill), sand[size_t(i)] += float(0.3 * fill), left -= fill;
      for (int j : {i - 1, i + 1, i - nx, i + nx}) if (!seen[size_t(j)] && ground(j) < 0.4 * tide + 2.5) {  // over its own plain and through low beach ridges
        seen[size_t(j)] = 1; touched.push_back(j); const double u = j % nx - mx, v = j / nx - my, far = std::hypot(u, v);
        open.push_back({float(far * (1 - 0.55 * (u * std::cos(side) + v * std::sin(side)) / std::max(far, 1.0))), j}); std::push_heap(open.begin(), open.end(), std::greater<>());
      }
    }
    for (int i : touched) seen[size_t(i)] = 0;
  }
}

void Coast::run(double years) {
  const double step = 10 * std::max(1.0, cell / 64); outline(); top = rock; stood.resize(rock.size()); for (size_t i = 0; i < stood.size(); i++) stood[i] = float(ground(int(i)));
  std::fill(notch.begin(), notch.end(), 0.f);
  for (double t = 0; t < years; t += step) {
    waves(); cut(step); slide(); carry(step); settle(step);
    deltas(step, int(t / step));
  }
  waves(); outline();
}
}  // namespace cw

#ifdef COAST_MAIN
// Works on a block of stored tiles: coast <in> <out> <planet> <face> <level> <x> <y> <tiles along x> <along y> <years> <fetch m>
// Needs ground, hardness, wind_e, wind_n; uses loose, wind_turn and tide. The outermost tiles should lie well away from what matters.
#include "../refine/shore.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc != 12) return fprintf(stderr, "usage: coast <in> <out> <planet> <face> <level> <x> <y> <w> <h> <years> <fetch>\n"), 2;
  int planet = 0; while (planet < PLANETS && std::string(argv[3]) != NAME[planet]) planet++;
  const int face = atoi(argv[4]), level = atoi(argv[5]), x0 = atoi(argv[6]), y0 = atoi(argv[7]), w = atoi(argv[8]), h = atoi(argv[9]), nx = w * CELLS, ny = h * CELLS;
  std::vector<Tile> tiles; auto name = [&](const char* folder, int i) { char s[96]; snprintf(s, sizeof s, "/%s-%d-%d-%d-%d.tile", argv[3], face, level, x0 + i % w, y0 + i / w); return folder + std::string(s); };
  for (int i = 0; i < w * h; i++) tiles.push_back(Tile::read(name(argv[1], i)));
  const double cell = tiles[0].id.cell_size(); Coast c(nx, ny, cell); double wind_e = 0, wind_n = 0, turn = 0, tide = 0, sea = 0;
  auto place = [&](int x, int y, int& t) { t = y / CELLS * w + x / CELLS; return Tile::at(x % CELLS, y % CELLS); };
  std::vector<float> before(size_t(nx) * ny), deep_loose(before.size());
  #pragma omp parallel for reduction(+ : wind_e, wind_n, turn, tide, sea)
  for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) {
    int t, k = place(x, y, t), i = y * nx + x; const Tile& f = tiles[t]; const float z = float(f.height(k)), loose = float(f.get(L::loose, k)), take = z < 20 ? loose : 0;
    before[i] = z; deep_loose[i] = loose - take; c.sand[i] = take; c.rock[i] = z - take; c.hardness[i] = float(f.get(L::hardness, k));
    if (z < 0) wind_e += f.get(L::wind_e, k), wind_n += f.get(L::wind_n, k), turn += f.get(L::wind_turn, k), tide += f.get(L::tide, k), sea++;
  }
  if (!sea) return puts("no sea here"), 0;
  const double n = double(int64_t(256) << level), a = (2 * (x0 + w * 0.5) * CELLS) / n - 1, b = (2 * (y0 + h * 0.5) * CELLS) / n - 1; const V3 m = direction(face, a, b), along = unit(direction(face, a + 1e-5, b) - m);
  const double r = std::hypot(m.x, m.y); const V3 east{-m.y / r, m.x / r, 0}, v = east * (wind_e / sea) + cross(m, east) * (wind_n / sea);
  c.tide = tide / sea; c.climate = sea_climate(dot(v, along), dot(v, cross(m, along)), turn / sea, atof(argv[11]), c.tide, c.gravity);
  double calm = 0, period = 0; for (auto& s : c.climate) calm += s.share * s.height, period += s.share * s.period; printf("mean waves %.1f m, %.1f s, tide %.1f m\n", calm, period, c.tide);
  double had = 0, has = 0; for (float s : c.sand) had += s;
  c.run(atof(argv[10]));
  for (float s : c.sand) has += s;
  // A cell of 60 m holds a cliff or a beach only as an average. Put the average of the smooth shore there, and keep what the simulation knows beyond it.
  std::vector<float> plain(before.size()), rest(before.size()), dune(before.size()); double blown = 0, open_sand = 0;
  std::vector<float> tides(before.size(), float(c.tide));
  auto row = [&](int i, int n) { return shore::Row{&c.shore[i], &c.wash[i], &c.beach[i], &c.cliff[i], &tides[i], &c.hardness[i], n}; };
  #pragma omp parallel for reduction(+ : blown, open_sand)
  for (int y = 0; y < ny; y++) {
    shore::height(row(y * nx, nx), float(cell), &plain[y * nx], &dune[y * nx]);
    for (int i = y * nx; i < (y + 1) * nx; i++) {
      const float near = shore::fade(c.shore[i]); dune[i] *= near; plain[i] = plain[i] * near - dune[i]; rest[i] = (float(c.ground(i)) - plain[i]) * (c.shore[i] > 0 ? 1 - shore::ramp(c.shore[i], 200, shore::REACH) : 1 - shore::ramp(-c.shore[i], 150, 500));
      blown += dune[i]; if (c.shore[i] > 100) open_sand += std::min(c.sand[i], 1.f);
    }
  }
  auto soften = [&](std::vector<float>& f, int passes) { for (; passes; passes--) { const std::vector<float> v = f; for (int y = 1; y < ny - 1; y++) for (int x = 1; x < nx - 1; x++) { int i = y * nx + x; f[i] = 0.25f * v[i] + 0.125f * (v[i - 1] + v[i + 1] + v[i - nx] + v[i + nx]) + 0.0625f * (v[i - nx - 1] + v[i - nx + 1] + v[i + nx - 1] + v[i + nx + 1]); } } };
  std::vector<float> smooth = rest; soften(smooth, 4);
  const float share = float(blown / std::max(open_sand, blown)); double lifted = 0;  // the sand of the dunes comes from the sea floor in front
  for (int i = 0; i < nx * ny; i++) {
    const float change = smooth[i] - rest[i] + dune[i] - (c.shore[i] > 100 ? share * std::min(c.sand[i], 1.f) : 0);
    const float sand = std::max(0.f, c.sand[i] + change); c.rock[i] += c.sand[i] + change - sand; c.sand[i] = sand; lifted += change;
  }
  printf("dunes hold %.1f million m3; smoothing changed the total by %.2f million m3\n", blown * cell * cell * 1e-6, lifted * cell * cell * 1e-6);
  const double area = cell * cell * 1e-6; printf("cut %.1f, became sand %.1f, mud %.1f; sand on the map %.1f -> %.1f (million m3)\n", c.moved.cut * 1e-6, c.moved.to_sand * 1e-6, c.moved.to_mud * 1e-6, had * area, has * area);
  std::vector<float> muddy(before.size()); for (int i = 0; i < nx * ny; i++) muddy[i] = shore::ramp(c.mud[i], 0, 0.5f) * (1 - shore::ramp(c.sand[i], 0.2f, 0.8f));
  soften(muddy, 3);
  #pragma omp parallel for schedule(dynamic)
  for (int t = 0; t < w * h; t++) {
    Tile& f = tiles[t]; std::vector<float> z(AREA); float low = 1e9f;
    auto from = [&](int x, int y) { return std::clamp(t / w * CELLS + y, 0, ny - 1) * nx + std::clamp(t % w * CELLS + x, 0, nx - 1); };
    for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < CELLS + BORDER; x++) low = std::min(low, z[Tile::at(x, y)] = std::nearbyint(float(c.ground(from(x, y))) * 0x1p10f) * 0x1p-10f);  // whole steps, so that every tile knows the same height
    f.base = std::floor(low);
    for (int y = -BORDER; y < CELLS + BORDER; y++) for (int x = -BORDER; x < CELLS + BORDER; x++) {
      const int k = Tile::at(x, y), i = from(x, y); const float moved = z[k] - before[i];
      f.set(L::ground, k, z[k] - f.base); f.set(L::bed_height, k, f.get(L::bed_height, k) + moved); f.set(L::loose, k, c.sand[i] + c.mud[i] + deep_loose[i]);
      if (c.shore[i] > 0 || before[i] < 0) f.set(L::water, k, std::max(0.f, -z[k]));
      auto give = [&](L l, double v, double share) { f.set(l, k, f.get(l, k) + (v - f.get(l, k)) * share); };
      if (before[i] < 0 || std::fabs(moved) > 0.05f) give(L::wetness, 1 - 0.9 * shore::ramp(z[k], 0.2f, 3), 1);  // new land: as wet as it is low
      give(L::grain, -6, muddy[i]), give(L::sorting, 0.6, muddy[i]), give(L::soil, 0.3, muddy[i]), give(L::cover, z[k] > 0 ? 0.9 : 0, muddy[i]);
      if (before[i] < 0 && z[k] > 0) give(L::soil, 0.12, 1 - muddy[i]), give(L::cover, 0.75, 1 - muddy[i]), f.set(L::plant, k, 14), f.set(L::cause, k, 12);  // a plain of sand that the waves built: young soil and dune grass
      if (muddy[i] > 0.5f) f.set(L::cause, k, 5), f.set(L::plant, k, z[k] > 0 ? 11 : 0);
      f.set(L::wave_height, k, c.wave_height[i]); f.set(L::wave_period, k, period); f.set(L::tide, k, c.tide); f.set(L::shore, k, c.shore[i]); f.set(L::shore_time, k, c.shore_time[i]);
      f.set(L::cliff, k, c.cliff[i]); f.set(L::wash, k, c.wash[i]); f.set(L::beach, k, c.beach[i]);
      f.set(L::sediment, k, c.shore[i] > 0 ? std::log2(0.3 + 0.4 * std::min(c.power[i], 50.f)) : -6);  // mud and sand stirred up by breaking waves
    }
    std::vector<float> v(SIDE * shore::FIELDS);
    for (int y = -BORDER; y < CELLS + BORDER; y++) {
      const std::vector<float>* field[] = {&c.shore, &c.wash, &c.beach, &c.cliff, &tides, &c.hardness}; const float* a = v.data();
      for (int l = 0; l < shore::FIELDS; l++) for (int x = 0; x < SIDE; x++) v[l * SIDE + x] = (*field[l])[from(x - BORDER, y)];
      shore::dress(f, Tile::at(-BORDER, y), {a, a + SIDE, a + 2 * SIDE, a + 3 * SIDE, a + 4 * SIDE, a + 5 * SIDE, SIDE}, float(cell), false);
    }
    f.write(name(argv[2], t));
  }
}
#endif
