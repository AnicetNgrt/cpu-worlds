// two_skies [places] [weather.u8] compares vertical cover in the atlas with the climate used for packing.
#include "core.h"
#include "simd.hpp"
#include "daylight.hpp"
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <random>
#include <sched.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
namespace peri {
#include "airbank.hpp"
#include "near-sky.hpp"
#include "../simulate/cloud-globe.hpp"
namespace pelagic {
#include "radial.hpp"
}
// This tool compares the climate in the two packed files without any running weather.
namespace nearsky { inline void condensed(I,double,F& low,F& high){low=high=F(1.f);} }
#include "near-sky-read.hpp"
#include "../simulate/cloud-globe-read.hpp"
}
using namespace peri;
// Cover of a square: all cloud that takes a fifth of the light, and of it the thick, of optical depth 3 and more, through which no ground is seen.
struct Cover { double all = 0, thick = 0; void add(double part, double depth) { if (depth >= .2231) all += part; if (depth >= 3) thick += part; } };
int main(int argc, char** argv) {
  const int places = argc > 1 ? atoi(argv[1]) : 200; const double time = nearsky::sky().head.time; if (!nearsky::there() || !cloudglobe::globe().data) return fprintf(stderr, "PERI_NEAR_SKY and PERI_CLOUD_GLOBE\n"), 1;
  constexpr int64_t N = 1024, CELLS = 6 * N * N; std::vector<uint8_t> w; if (argc > 2) { w.resize(size_t(8 * CELLS)); FILE* f = fopen(argv[2], "rb"); if (!f || fread(w.data(), 1, w.size(), f) != w.size()) return fprintf(stderr, "no weather\n"), 1; fclose(f); }
  std::mt19937 dice(7); std::normal_distribution<float> n; std::vector<V> p; for (int i = 0; i < places; i++) { float q[3], r = 0; for (float& v : q) v = n(dice), r += v * v; r = 1 / std::sqrt(r); p.push_back(V(q[0] * r, q[1] * r, q[2] * r)); }
  std::vector<std::array<Cover, 3>> got(p.size());  // stored, from space, near by
#pragma omp parallel for schedule(dynamic)
  for (int i = 0; i < places; i++) {
    const V up = p[size_t(i)], side = norm(cross(up, V(.3f, .5f, .81f))), other = cross(up, side); constexpr int E = 128; constexpr double part = 1. / (E * E); auto& o = got[size_t(i)];
    const auto& axes = nearsky::Sky::axes(); const V sun = norm(up * F(1.7f) + norm(axes.pole - up * dot(axes.pole, up)));  // equal elevation for all samples
    for (int q = 0; q < E * E; q += 16) {
      alignas(64) float a[16], b[16]; for (int k = 0; k < 16; k++) a[k] = (float((q + k) % E) + .5f) / E - .5f, b[k] = (float((q + k) / E) + .5f) / E - .5f; const V d = norm(up + side * (F(_mm512_load_ps(a)) * .006f) + other * (F(_mm512_load_ps(b)) * .006f));
      const F at[1] = {F(.055f)}; F rows[nearsky::fields]; nearsky::look(d * 10.06279f, F(.06279f), V(0) - d, sun, F(.0011f), time, at, rows, 0);
      _mm512_store_ps(a, cloudglobe::look(d * 10.07279f, V(0) - d, up, F(0), F(.065f), F(.0011f)).clear.v); _mm512_store_ps(b, rows[4].v); for (int k = 0; k < 16; k++) o[1].add(part, -std::log(std::max(a[k], 1e-9f))), o[2].add(part, -std::log(std::max(b[k], 1e-9f)));
      if (w.empty()) continue;
      alignas(64) float x[16], y[16], z[16]; _mm512_store_ps(x, dot(d, axes.side).v); _mm512_store_ps(y, dot(d, axes.third).v); _mm512_store_ps(z, dot(d, axes.pole).v);
      for (int k = 0; k < 16; k++) {  // decks lie over each other by chance; inside its cover a deck is even
        const auto l = nearsky::cube::locate({x[k], y[k], z[k]}); const size_t c = size_t((l.face * N + std::clamp<int64_t>(int64_t((l.b + 1) * .5 * N), 0, N - 1)) * N + std::clamp<int64_t>(int64_t((l.a + 1) * .5 * N), 0, N - 1));
        const double low = w[c] / 255., high = w[size_t(4 * CELLS) + c] / 255., t = std::pow(w[size_t(3 * CELLS) + c] / 16., 2), u = std::pow(w[size_t(7 * CELLS) + c] / 16., 2); o[0].add(part * low * high, t + u); o[0].add(part * low * (1 - high), t); o[0].add(part * (1 - low) * high, u);
      }
    }
  }
  const char* names[3] = {"stored", "reference climate", "cloud atlas"}; const int first = w.empty() ? 1 : 0; for (int i = 0; i < std::min(places, 40); i++) { for (int k = first; k < 3; k++) printf("%s %.2f thick %.2f%s", names[k], got[size_t(i)][size_t(k)].all, got[size_t(i)][size_t(k)].thick, k < 2 ? ", " : "\n"); }
  for (int k = first; k < 3; k++) {
    double all = 0, thick = 0, apart = 0, off = 0, many = 0; for (const auto& g : got) { all += g[size_t(k)].all / places; thick += g[size_t(k)].thick / places; const double e = g[size_t(k)].all - g[size_t(first)].all; apart += std::fabs(e) / places; off += std::fabs(g[size_t(k)].thick - g[size_t(first)].thick) / places; many += std::fabs(e) > .05 ? 1. / places : 0; }
    printf("%s: cover %.3f, thin %.3f, thick %.3f; apart from %s by %.3f and %.3f of thick, share of places more than 5 of 100 apart: %.2f\n", names[k], all, all - thick, thick, names[first], apart, off, many);
  }
  for (int e = 0; e < 5; e++) { printf("where %s has %d to %d of 100:", names[first], e * 20, e * 20 + 20); double sum[3] = {}, thick[3] = {}; int many = 0; for (const auto& g : got) if (std::min(int(g[size_t(first)].all * 5), 4) == e) { many++; for (int k = 0; k < 3; k++) sum[k] += g[size_t(k)].all, thick[k] += g[size_t(k)].thick; } for (int k = first; k < 3; k++) printf(" %s %.2f, thick %.2f;", names[k], sum[k] / std::max(many, 1), thick[k] / std::max(many, 1)); printf(" %d places\n", many); }
}
