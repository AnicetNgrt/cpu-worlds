// Draws sky, clouds, a flat sea and a plain sphere of ground from the ten flights' cameras, and measures each part of engine/air.
// bench-air [--flight NAME] [--at SECONDS] [--fps 1] [--png FOLDER] [--planet N] [--hour H] [--threads N] [--bright TIMES]
#include <memory>
#include "../test/flights.hpp"
#include "air.hpp"
#include "tables.hpp"
using namespace cw;
enum Timed { BEYOND, BETWEEN, WATER, LIGHT_, HIDDEN, PARTS };
constexpr const char* PART[PARTS] = {"beyond", "between", "water", "sun+sky", "hidden"};
int main(int argc, char** argv) try {
  std::string only, png; double at = -1, fps = 1, hour_set = -1, bright = 1; int planet = PELAGOS, threads = int(std::thread::hardware_concurrency());
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i]; auto next = [&] { if (++i >= argc) throw std::runtime_error(a + " needs a value"); return std::string(argv[i]); };
    if (a == "--flight") only = next(); else if (a == "--at") at = std::stod(next()); else if (a == "--fps") fps = std::stod(next()); else if (a == "--png") png = next(); else if (a == "--planet") planet = std::stoi(next()); else if (a == "--hour") hour_set = std::stod(next()); else if (a == "--bright") bright = std::stod(next()); else if (a == "--threads") threads = std::stoi(next()); else throw std::runtime_error("unknown " + a);
  }
  Pool pool(threads); tick_seconds(); Standin world; Air air; auto now = [] { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; };
  double w = now(); air.open(planet, pool); fprintf(stderr, "open %.0f ms\n", (now() - w) * 1000); pool.take_seconds(); Picture out;
  std::vector<Rect> tiles; for (int y = 0; y < HEIGHT; y += 64) for (int x = 0; x < WIDTH; x += 64) tiles.push_back({x, y, x + 64, std::min(y + 64, HEIGHT)});
  struct alignas(64) Ticks { uint64_t t[PARTS]; long n[PARTS]; }; std::vector<Ticks> ticks(threads); std::vector<double> all; double worst = 0; std::string where;
  for (auto& f : FLIGHTS) {
    if (!only.empty() && only != f.name) continue;
    std::vector<double> costs;
    for (double t = at >= 0 ? at : 0; t <= f.keys.back().t + 1e-9; t += 1 / fps) {
      View v; double hour; v.camera = camera_at(f, t, world, hour); if (hour_set >= 0) hour = hour_set; v.camera.planet = planet; v.hour = float(hour); v.sun = sun_direction(hour); const double R = RADIUS[planet];
      double high = length(v.camera.at) - RADIUS[PELAGOS]; v.camera.at = unit(v.camera.at) * (R + high);
      double lift = dot(v.sun, unit(v.camera.at)), day = std::clamp((lift + 0.12) / 0.32, 0.0, 1.0); v.exposure = float(0.18 / (0.35 * std::pow(9000 / 0.35, day)) * bright);
      double best = 1e9, first = 0, part[PARTS] = {}, share[PARTS] = {};
      for (int k = 0; k < (at >= 0 ? 5 : 1); k++) {
        for (auto& q : ticks) q = {}; air.begin(v, pool); double begin = pool.take_seconds()[AIR]; F3 up = narrow(unit(v.camera.at)); float r = float(length(v.camera.at)), c = float((length(v.camera.at) - R) * (length(v.camera.at) + R));
        F3 to = narrow(v.camera.at * (R / length(v.camera.at)) - V3{R, 0, 0} * (planet == PELAGOS ? 1 : 1));
        pool.run(int(tiles.size()), FINAL, [&](int i, int th, Costs&) {
          Rect q = tiles[i]; alignas(64) float cr[64 * 64], cg[64 * 64], cb[64 * 64]; Ticks& T = ticks[th]; uint64_t tick; auto lap = [&](Timed p, M16 m) { uint64_t e = __rdtsc(); T.t[p] += e - tick; T.n[p] += __builtin_popcount(m); };
          F3 a = v.camera.ray(0.5f, 0.5f), ax = narrow(v.camera.right) * float(v.camera.pixel()), ay = narrow(v.camera.up) * float(-v.camera.pixel());
          for (int y = q.y0; y < q.y1; y++) for (int x = q.x0; x < q.x1; x += 16) {
            F16 px = to_float(STEPS) + float(x), py = float(y); V16 d = unit(V16{px * ax.x + (a.x + ay.x * float(y)), px * ax.y + (a.y + ay.y * float(y)), px * ax.z + (a.z + ay.z * float(y))});
            F16 b = (d.x * up.x + d.y * up.y + d.z * up.z) * r, disc = b * b - c; M16 hit = (b < 0.f) & (disc > 0.f); F16 s = F16(c) / max(sqrt(max(disc, 0.f)) - b, 1e-3f); Rgb16 L{0.f, 0.f, 0.f};
            if (M16(~hit)) { tick = __rdtsc(); L = air.beyond(d.x, d.y, d.z, px + 0.5f, py + 0.5f); lap(BEYOND, ~hit); }
            if (hit) {
              V16 p = d * s; F16 e = p.y + to.y, n = p.z + to.z, shore = F16(-400.f) + F16(90.f) * (exp(-(n * n) * 1e-6f)), off = (shore - e) * 0.045f; M16 sea = hit & (off > 0.f) & M16(planet == PELAGOS ? 0xffff : 0); Rgb16 g{0.f, 0.f, 0.f}; tick = __rdtsc(); M16 seen = hit & ~air.hidden(p.x, p.y, p.z, px + 0.5f, py + 0.5f); lap(HIDDEN, hit); sea &= seen;
              if (seen) {
              float rr = 1 / r; V16 nor = unit(V16{p.x * rr + up.x, p.y * rr + up.y, p.z * rr + up.z}); tick = __rdtsc(); Rgb16 su = air.sun(p.x, p.y, p.z), sk = air.sky(p.x, p.y, p.z, nor.x, nor.y, nor.z); lap(LIGHT_, seen);
              F16 co = max(nor.x * float(v.sun.x) + nor.y * float(v.sun.y) + nor.z * float(v.sun.z), 0.f) * 0.318f; g = {(su.r * co + sk.r * 0.318f) * pick(sea, F16(0.4f), F16(0.10f)), (su.g * co + sk.g * 0.318f) * pick(sea, F16(0.36f), F16(0.13f)), (su.b * co + sk.b * 0.318f) * pick(sea, F16(0.28f), F16(0.05f))};
              if (sea) { tick = __rdtsc(); Rgb16 wa = air.water(p.x, p.y, p.z, min(off, 4000.f), 6.f, 3.f, s * float(v.camera.pixel()), g, 1.f, {0.f, 0.f, 0.f}); lap(WATER, sea); g = {pick(sea, wa.r, g.r), pick(sea, wa.g, g.g), pick(sea, wa.b, g.b)}; }
              }
              tick = __rdtsc(); air.between(p.x, p.y, p.z, px + 0.5f, py + 0.5f, g); lap(BETWEEN, hit); L = {pick(hit, g.r, L.r), pick(hit, g.g, L.g), pick(hit, g.b, L.b)};
            }
            int o = (y - q.y0) * 64 + x - q.x0; L.r.store(cr + o); L.g.store(cg + o); L.b.store(cb + o);
          }
          finish(out, q, cr, cg, cb, 64, v.exposure);
        });
        pool.take_seconds(); double sum = begin, p[PARTS] = {}, n[PARTS] = {}; for (auto& q : ticks) for (int i = 0; i < PARTS; i++) p[i] += q.t[i] * tick_seconds(), n[i] += q.n[i]; for (double q : p) sum += q;
        if (sum < best) { best = sum; first = begin; for (int i = 0; i < PARTS; i++) part[i] = p[i], share[i] = n[i] / (WIDTH * HEIGHT); }
      }
      printf("%-12s %5.2f  total %.4f  begin %.4f", f.name, t, best, first); for (int i = 0; i < PARTS; i++) printf("  %s %.4f (%2.0f%%)", PART[i], part[i], share[i] * 100); printf("\n"); fflush(stdout);
      costs.push_back(best); all.push_back(best); if (best > worst) worst = best, where = std::string(f.name) + " " + std::to_string(t);
      if (!png.empty()) { char name[64]; snprintf(name, sizeof name, "/%s-%05.2f.png", f.name, t); write_png(png + name, out); }
      if (at >= 0) break;
    }
    std::sort(costs.begin(), costs.end()); if (costs.size() > 1) printf("%-12s middle %.4f  worst %.4f\n", f.name, costs[costs.size() / 2], costs.back());
  }
  std::sort(all.begin(), all.end()); if (!all.empty()) printf("all: middle %.4f  worst %.4f at %s\n", all[all.size() / 2], worst, where.c_str());
  return 0;
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
