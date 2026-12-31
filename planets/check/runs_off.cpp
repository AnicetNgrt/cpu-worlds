// What runs off by simulate/runs_off.hpp for places on Earth: runs_off <in> <out>. See runs_off.py
// In: for each place 26 floats: latitude in degrees, sunlight W/m2, 12 warmths C, 12 rains mm, January first. Out: runoff mm a year.
#include <cstdio>
#include <vector>
#include "../simulate/climate.hpp"
#include "../simulate/runs_off.hpp"
using namespace cw;
int main(int argc, char** argv) {
  FILE* f = argc == 3 ? fopen(argv[1], "rb") : nullptr; if (!f) return fprintf(stderr, "usage: runs_off <in> <out>\n"), 2;
  fseek(f, 0, SEEK_END); std::vector<float> in(size_t(ftell(f)) / 4), out(in.size() / 26); rewind(f); if (fread(in.data(), 4, in.size(), f) != in.size()) return 1; fclose(f);
  const ClimateRules r = climate_rules(facts(EARTH));
#pragma omp parallel for schedule(static)
  for (size_t i = 0; i < out.size(); i++) {
    const float* p = &in[i * 26]; const double la = p[0] * M_PI / 180; double warmth[12], rain[12], level[12], light[12], lifts[12], mean = 1e-6;
    for (int m = 0; m < 12; m++) { const double d = -r.tilt * M_PI / 180 * std::cos(M_PI / 6 * (m + 0.83)), h = std::acos(std::clamp(-std::tan(std::clamp(la, -1.5, 1.5)) * std::tan(d), -1.0, 1.0)); light[m] = std::max(0.0, h * std::sin(la) * std::sin(d) + std::cos(la) * std::cos(d) * std::sin(h)); mean += light[m] / 12; }
    for (int m = 0; m < 12; m++) warmth[m] = p[2 + m], rain[m] = 12 * p[14 + m], level[m] = 1, lifts[m] = lifted(warmth[m], p[1] * light[m] / mean, r);
    out[i] = float(runs_off(snow_year(warmth, rain, level, r.year / 86400), warmth, lifts, r.year / 86400));
  }
  f = fopen(argv[2], "wb"); return !f || fwrite(out.data(), 4, out.size(), f) != out.size() || fclose(f);
}
