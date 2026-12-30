// What every part of the engine shares: small vectors, the camera, stage costs, threads.
#pragma once
#include <pthread.h>
#include <time.h>
#include <x86intrin.h>
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>
#include "../../planets/state/tile.hpp"
namespace cw {
struct F3 { float x = 0, y = 0, z = 0; };
inline F3 operator+(F3 a, F3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline F3 operator-(F3 a, F3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline F3 operator*(F3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(F3 a, F3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline F3 cross(F3 a, F3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline F3 unit(F3 a) { float l = std::sqrt(dot(a, a)); return l > 0 ? a * (1 / l) : a; }
inline F3 narrow(V3 a) { return {float(a.x), float(a.y), float(a.z)}; }

inline constexpr int WIDTH = 1920, HEIGHT = 1080;
struct Rect { int x0, y0, x1, y1; };  // x1, y1 not included

// Same picture for the same Camera on any machine. World positions are 64-bit metres from the planet's centre.
struct Camera {
  V3 at{};                      // eye
  V3 right{}, up{}, back{};     // unit axes; the camera looks along -back
  double fov_y = 1;             // radians
  double time = 0;              // game time in seconds
  int planet = PELAGOS;
  double pixel() const { return 2 * std::tan(fov_y / 2) / HEIGHT; }  // size of a pixel at distance 1
  F3 ray(float px, float py) const {  // through the picture at pixel coordinates (centres at .5), not normalised, length 1 along the view
    double k = pixel(), a = (px - WIDTH / 2.0) * k, b = (HEIGHT / 2.0 - py) * k;
    return narrow(right * a + up * b - back);
  }
};

// CPU time per stage, as in contracts/frame.md. One per thread; add them up at the end of the picture.
enum Stage { VISIBLE, REFINE, MATERIALS, LIGHT, AIR, FINAL, STAGES };
inline constexpr const char* STAGE_NAME[STAGES] = {"visible", "refine", "materials", "light", "air", "final"};
struct alignas(64) Costs {
  uint64_t ticks[STAGES] = {};
  uint64_t since = 0; int now = -1;
  void enter(int stage) { uint64_t t = __rdtsc(); if (now >= 0) ticks[now] += t - since; since = t; now = stage; }  // -1: idle
};
inline double tick_seconds() {  // measured once
  static const double s = [] {
    timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); uint64_t t = __rdtsc();
    do clock_gettime(CLOCK_MONOTONIC, &b); while ((b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec) < 2e7);
    return ((b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) * 1e-9) / double(__rdtsc() - t);
  }();
  return s;
}

// One thread per core, pinned. run() gives every index to exactly one thread and returns when all are done.
class Pool {
 public:
  explicit Pool(int n = int(std::thread::hardware_concurrency())) : costs(n) {
    for (int t = 0; t < n; t++) {
      threads.emplace_back([this, t] { loop(t); });
      cpu_set_t set; CPU_ZERO(&set); CPU_SET(t % std::thread::hardware_concurrency(), &set);
      pthread_setaffinity_np(threads.back().native_handle(), sizeof set, &set);
    }
  }
  ~Pool() { { std::lock_guard l(m); stop = true; round++; } wake.notify_all(); for (auto& t : threads) t.join(); }
  int size() const { return int(threads.size()); }
  // work(index, thread, costs). The stage is set to `stage` before each index; work may change it.
  void run(int count, int stage, const std::function<void(int, int, Costs&)>& work) {
    std::unique_lock l(m); job = &work; job_stage = stage; next = 0; total = count; busy = size(); round++;
    wake.notify_all(); done.wait(l, [&] { return busy == 0; });
  }
  std::vector<Costs> costs;
  std::vector<uint64_t> per_tile;  // set its size to the number of tiles before drawing: every run() with that many indexes adds the ticks of each. Splitting needs it
  std::vector<double> take_seconds() {  // per stage, summed over threads, then reset
    std::vector<double> s(STAGES); for (auto& c : costs) { for (int i = 0; i < STAGES; i++) s[i] += c.ticks[i] * tick_seconds(); c = {}; } return s;
  }
 private:
  void loop(int t) {
    uint64_t seen = 0;
    for (;;) {
      { std::unique_lock l(m); wake.wait(l, [&] { return round != seen; }); seen = round; if (stop) return; }
      for (int i; (i = next.fetch_add(1)) < total;) {
        costs[t].enter(job_stage); uint64_t from = costs[t].since; (*job)(i, t, costs[t]);
        if (per_tile.size() == size_t(total)) per_tile[size_t(i)] += __rdtsc() - from;
      }
      costs[t].enter(-1);
      { std::lock_guard l(m); if (--busy == 0) done.notify_one(); }
    }
  }
  std::vector<std::thread> threads; std::mutex m; std::condition_variable wake, done;
  const std::function<void(int, int, Costs&)>* job = nullptr; int job_stage = 0, total = 0, busy = 0; std::atomic<int> next{0}; uint64_t round = 0; bool stop = false;
};
}  // namespace cw
