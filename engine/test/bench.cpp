// Flies test flights with one method and measures it. One JSON line per picture on standard output.
// bench --scene PLACES.json [--flight NAME] [--at SECONDS] [--from SECONDS] [--to SECONDS] [--fps 24] [--png FOLDER] [--share I/N] [--cold] [--threads N] [--cache FOLDER]
#include <sys/resource.h>
#include <algorithm>
#include "../shared/method.hpp"
#include "../shared/iris.hpp"
#include "flights.hpp"
using namespace cw;
int main(int argc, char** argv) try {
  std::string scene, only, png, cache = "/dev/shm"; double at = -1, from = 0, to = 1e9, fps = 24; int share = 0, shares = 1, threads = int(std::thread::hardware_concurrency()); bool cold = false;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i]; auto next = [&] { if (++i >= argc) throw std::runtime_error(a + " needs a value"); return std::string(argv[i]); };
    if (a == "--scene") scene = next(); else if (a == "--flight") only = next(); else if (a == "--at") at = std::stod(next()); else if (a == "--from") from = std::stod(next()); else if (a == "--to") to = std::stod(next()); else if (a == "--fps") fps = std::stod(next()); else if (a == "--png") png = next();
    else if (a == "--share") { if (sscanf(next().c_str(), "%d/%d", &share, &shares) != 2) throw std::runtime_error("--share I/N"); } else if (a == "--cold") cold = true; else if (a == "--threads") threads = std::stoi(next()); else if (a == "--cache") cache = next(); else throw std::runtime_error("unknown " + a);
  }
  Pool pool(threads); tick_seconds(); Scene city = scene.empty() ? Scene{} : read_scene(scene); std::unique_ptr<Standin> world; std::unique_ptr<Method> method;
  auto open = [&] { method.reset(); world = std::make_unique<Standin>(); method.reset(make_method()); method->open(*world, city, cache, pool); pool.take_seconds(); }; open();
  std::vector<Rect> tiles; int number = 0; for (int y = 0; y < HEIGHT; y += 64) for (int x = 0; x < WIDTH; x += 64) if ((number++ * 7) % shares == share) tiles.push_back({x, y, x + 64, std::min(y + 64, HEIGHT)});
  Picture out; auto cpu = [] { rusage u; getrusage(RUSAGE_SELF, &u); return u.ru_utime.tv_sec + u.ru_stime.tv_sec + (u.ru_utime.tv_usec + u.ru_stime.tv_usec) * 1e-6; };
  auto now = [] { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; };
  for (auto& f : FLIGHTS) {
    if (!only.empty() && only != f.name) continue;
    if (cold) open();
    Iris eye; bool first = true; double end = std::min(to, f.keys.back().t);
    for (double t = at >= 0 ? at : from; t <= end + 1e-9; t += 1 / fps) {
      View v; double hour; v.camera = camera_at(f, t, *world, hour); v.hour = float(hour); v.sun = sun_direction(hour);
      v.exposure = eye.look(out.meter.data(), first ? -1 : 1 / fps);
      if (first) for (int k = 0; k < 2; k++) { method->draw(v, tiles, out, pool); v.exposure = eye.look(out.meter.data(), -1); }  // let the eye settle, not measured
      if (first && cold) open();
      first = false; pool.take_seconds();
      int again = at >= 0 && !cold ? 5 : 1; std::vector<double> best; double wall = 1e9, used = 0;
      for (int k = 0; k < again; k++) { double c = cpu(), w = now(); method->draw(v, tiles, out, pool); w = now() - w; c = cpu() - c; auto s = pool.take_seconds(); if (w < wall) wall = w, used = c, best = s; }
      double sum = 0; printf("{\"flight\":\"%s\",\"t\":%.3f,\"share\":\"%d/%d\",\"ms\":%.2f,\"cpu_s\":%.4f,\"stages\":{", f.name, t, share, shares, wall * 1000, used);
      for (int i = 0; i < STAGES; i++) printf("%s\"%s\":%.4f", i ? "," : "", STAGE_NAME[i], best[i]), sum += best[i];
      printf("},\"stage_sum\":%.4f,\"memory_mb\":%.0f}\n", sum, method->memory() / 1e6); fflush(stdout);
      if (!png.empty()) { char name[64]; snprintf(name, sizeof name, "/%s-%05.2f.png", f.name, t); write_png(png + name, out); }
      if (at >= 0) break;
    }
  }
  return 0;
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
