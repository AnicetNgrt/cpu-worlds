// Clouds of Aurelia in depth. Science: rules/aurelia.md.
// gas_clouds start <globe data> <globe level> <folder> <cells along a side> <layers> <tile level> <minutes>: where the globe is most ready for an outbreak
// gas_clouds finer <parent folder> <minute> <x> <y> <folder> <minutes>: cells half as wide, over 128 x 128 cells of the parent from (x, y)
#include "cloud_block.hpp"
#include "gas_deep.hpp"
#include "../state/world.hpp"
using namespace cw;
// Warm air cools along the dry line through 165 K at 1 bar, and bends to 105 K at the top.
static const Sky SKY{AURELIA, 7.78, 3436, 11450, 2 * M_PI / 28800, 0, 1e5, -225e3, 375e3, [](double lnp) { double a = 165 * std::exp(0.30 * lnp); return std::pow(std::pow(a, 6) + std::pow(104.0, 6), 1 / 6.0); }, 0.037, 7.44, 2.5e6, 1e-4, 3e-6, -37e3, true};
// What the globe says about one place: how ready it is for an outbreak (1 is ready), and the wind of the clouds and of the deep air.
struct Globe {
  World fine, base; Deep deep; std::span<float> fuel, thick;
  Globe(const char* data, int level) : fine(data, AURELIA, level), base(data, AURELIA, 0), deep(256, base.grid.radius, SKY.spin), fuel(fine.field("gas_fuel")), thick(fine.field("gas_thick")) { auto s = base.field("gas_deep_spin"); for (int64_t k = 0; k < 6 * 256; k++) std::copy_n(&s[k * 256], 256, &deep.spin[size_t((k / 256 * deep.W + k % 256 + H) * deep.W + H)]); deep.wind(12); }
  double ready(int64_t c) const { return fuel[c] / (0.6 + 0.4 * thick[c]); }
  // Smooth between the cells of the globe; x and y in cells, inside one face.
  double ready(int f, double x, double y) const {
    const int64_t n = fine.grid.n, i = int64_t(std::floor(x)), j = int64_t(std::floor(y)); double s = 0; float w[3], v[3]; AirBlock::curve(float(x - 0.5 - double(i)), w); AirBlock::curve(float(y - 0.5 - double(j)), v);
    for (int b = 0; b < 3; b++) for (int a = 0; a < 3; a++) s += w[a] * v[b] * ready((f * n + std::clamp<int64_t>(j + b - 1, 0, n - 1)) * n + std::clamp<int64_t>(i + a - 1, 0, n - 1));
    return s;
  }
};
int main(int argc, char** argv) {
  const std::string what = argc > 1 ? argv[1] : "";
  if (!(what == "start" && argc == 9) && !(what == "finer" && argc == 8)) return fprintf(stderr, "gas_clouds start <globe data> <globe level> <folder> <cells> <layers> <level> <minutes>\ngas_clouds finer <parent folder> <minute> <x> <y> <folder> <minutes>\n"), 2;
  if (what == "finer") {
    WideClouds wide(SKY, argv[2], atoi(argv[3]), atoi(argv[4]), atoi(argv[5])); const CloudBlock& p = wide.a;
    CloudBlock b(SKY, 256, p.m * 2, p.level + 1, (p.x0 + uint32_t(wide.x)) * 2, (p.y0 + uint32_t(wide.y)) * 2, p.shear); wide.pull(b, atoi(argv[3]) * 60, true); run_clouds(b, &wide, argv[6], atoi(argv[3]), atof(argv[7])); return 0;
  }
  const int n = atoi(argv[5]), level = atoi(argv[7]); Globe globe(argv[2], atoi(argv[3])); const int64_t N = globe.fine.grid.n; const double ratio = double(uint64_t(256) << level) / double(N), half = n / ratio / 2;
  int64_t best = -1; double most = 0; const int64_t rim = int64_t(half) + 1;  // the whole block has to fit on one face
  for (int64_t c = 0; c < 6 * N * N; c++) { const int64_t i = c % N, j = c / N % N; if (std::min({i, j, N - 1 - i, N - 1 - j}) >= rim && globe.ready(c) > most) most = globe.ready(c), best = c; }
  const int f = int(best / (N * N)); const int64_t i = best % N, j = best / N % N; const V3 up = globe.fine.grid.middle(best);
  // Wind of the clouds against the deep air, along x of the block: the shear from the floor to the top.
  auto X = globe.fine.field("gas_x"), Y = globe.fine.field("gas_y"), Z = globe.fine.field("gas_z"); const V3 slip = V3{X[best], Y[best], Z[best]} - globe.deep.blow(f, i * 256 / N, j * 256 / N), east = unit(FACE_U[f] - up * dot(FACE_U[f], up)); const double shear = dot(slip, east);
  Sky sky = SKY; sky.turn = 2 * SKY.spin * up.z; const uint32_t x0 = uint32_t(double(i) * ratio) - uint32_t(n) / 2, y0 = uint32_t(double(j) * ratio) - uint32_t(n) / 2;
  printf("latitude %.0f, readiness %.2f, shear %.1f m/s\n", std::asin(up.z) * 180 / M_PI, most, shear); CloudBlock b(sky, n, atoi(argv[6]), level, x0, y0, shear); b.face = f;
  for (int64_t k = 0; k < b.m; k++) b.wind[size_t(k)] = shear * std::tanh((b.height(k) + 40e3) / 90e3);
  // The moment before the outbreak: damp air below, held down by its own weight under air that has cooled for decades, 10 K where the globe is ready.
  std::vector<double> lid(size_t(n) * size_t(n)); 
#pragma omp parallel for
  for (int64_t c = 0; c < int64_t(n) * n; c++) {  // the block repeats sideways, so its outer eighth goes over into the mean
    const double x = double(c % n) + 0.5, y = double(c / n) + 0.5, in = std::min({x, y, n - x, n - y}) / (n / 8.0), s = in < 1 ? in * in * (3 - 2 * in) : 1; lid[size_t(c)] = 10 * (0.8 * most + s * (globe.ready(f, (x0 + x) / ratio, (y0 + y) / ratio) - 0.8 * most));
  }
  b.each([&](int64_t i, int64_t j, int64_t k, int64_t a) {
    const double z = b.height(k), wet = sky.wet; const bool low = z < -198e3; const double cold = low ? 0 : -lid[size_t(j * n + i)] * std::clamp((20e3 - z) / 100e3, 0.0, 1.0), T = b.T0[k] + cold * b.pi[k];
    b.now[HEAT][a] = float(cold + 0.05 * disturbance(7, int(k), i, j)); b.now[U][a] = float(b.wind[k]);
    b.now[VAPOUR][a] = float(low ? wet : std::min(wet * 0.25, 0.5 * b.saturated(k, T))); b.now[NH3][a] = float(std::min(4.9e-3, 0.5 * b.frost(k, T))); b.now[NH4SH][a] = float(T > 232 ? 3e-3 : 0);
  });
  run_clouds(b, nullptr, argv[4], 0, atof(argv[8]));
}
