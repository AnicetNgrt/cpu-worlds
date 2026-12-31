// Measure the reference climate with the same beam integration as the atlas packer.
#include "core.h"
#include "simd.hpp"
#include "daylight.hpp"
#include <atomic>
#include <memory>
#include <mutex>
#include <sched.h>
#include <vector>
#include <stdexcept>
#include <string>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
namespace peri {
#include "airbank.hpp"
#include "cloud-globe.hpp"
#include "cloud-globe-read.hpp"
}
#include "globe_weather.hpp"
#include "../state/sphere.hpp"
std::vector<cw::GlobeSky> cw::globe_weather(int64_t N) {
  using namespace peri; if (!cloudglobe::globe().data) throw std::runtime_error("PERI_CLOUD_GLOBE is not set");
  std::vector<GlobeSky> all(size_t(6 * N * N)); const auto& a = cloudglobe::globe().head.axes;
  // Looks straight down at 6 x 6 places of the cell, as the game does from 65 km. What they meet above and below 5 km counts apart.
  constexpr int E = 6; constexpr float R = 10.00779f, eye = .065f, half = .005f;
#pragma omp parallel for schedule(dynamic, 64)
  for (int64_t p = 0; p < 6 * N * N; p += 16) {
    alignas(64) float x[16], y[16], z[16];
    auto stand = [&](double u, double v) {
      for (int i = 0; i < 16; i++) { const int64_t c = std::min(p + i, 6 * N * N - 1); const V3 d = direction(int(c / (N * N)), 2 * (double(c % N) + u) / double(N) - 1, 2 * (double(c / N % N) + v) / double(N) - 1); x[i] = float(d.x * a[0][0] + d.y * a[1][0] + d.z * a[2][0]); y[i] = float(d.x * a[0][1] + d.y * a[1][1] + d.z * a[2][1]); z[i] = float(d.x * a[0][2] + d.y * a[1][2] + d.z * a[2][2]); }
      return V(F(_mm512_load_ps(x)), F(_mm512_load_ps(y)), F(_mm512_load_ps(z)));
    };
    for (int q = 0; q < E * E; q++) {
      const V d = stand((q % E + .5) / E, (q / E + .5) / E); auto clear = [&](float from, float to, float* o) { _mm512_storeu_ps(o, cloudglobe::look(d * (R + eye), V(0) - d, d, F(from), F(to), F(.0011f)).clear.v); };
      float high[16], low[16]; clear(0, eye - half, high); clear(eye - half, eye, low);
      for (int i = 0; i < 16 && p + i < 6 * N * N; i++) { GlobeSky& g = all[size_t(p + i)]; if (high[i] < .8f) g.high += 1.f / (E * E), g.icy -= std::log(std::max(high[i], 3e-4f)) / (E * E); if (low[i] < .8f) g.low += 1.f / (E * E); }
    }
    alignas(64) int kind[16]; _mm512_store_si512(kind, cloudglobe::kind(stand(.5, .5))); for (int i = 0; i < 16 && p + i < 6 * N * N; i++) { GlobeSky& g = all[size_t(p + i)]; g.kind = kind[i]; if (g.high > 0) g.icy /= g.high; }
  }
  return all;
}
