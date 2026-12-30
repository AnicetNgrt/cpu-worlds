// Clouds of Aurelia in depth. Science: rules/aurelia.md.
// gas_clouds start <folder> <cells along a side> <layers> <tile level> <minutes> <shear in m/s>
// gas_clouds finer <parent folder> <minute> <x> <y> <folder> <minutes>: cells half as wide, over 128 x 128 cells of the parent from (x, y)
#include "cloud_block.hpp"
using namespace cw;
// Warm air cools along the dry line through 165 K at 1 bar, and bends to 105 K at the top.
static const Sky SKY{AURELIA, 7.78, 3436, 11450, 3.08e-4, 1e5, -225e3, 375e3, [](double lnp) { double a = 165 * std::exp(0.30 * lnp); return std::pow(std::pow(a, 6) + std::pow(104.0, 6), 1 / 6.0); }, 0.037, 7.44, 2.5e6, 1e-4, 3e-6, -37e3, true};
// The moment before the outbreak: damp air below, held down by its own weight under air that has cooled for decades.
static void start(CloudBlock& b) {
  for (int64_t k = 0; k < b.m; k++) b.wind[size_t(k)] = b.shear * std::tanh((b.height(k) + 40e3) / 90e3);
  // Stand-in until the globe gives it: the lid is weakest along a bent front.
  auto hump = [&](int64_t i, int64_t j) { double x = 2 * M_PI * double(i) / double(b.n), y = 2 * M_PI * double(j) / double(b.n), d = std::sin(0.5 * (y - 0.9 * std::sin(x) - 0.4 * std::sin(2 * x + 1) - M_PI)); return std::exp(-d * d * 30) * (0.75 + 0.25 * std::cos(x - 2)); };
  b.each([&](int64_t i, int64_t j, int64_t k, int64_t a) {
    const double z = b.height(k), wet = SKY.wet; const bool low = z < -198e3; const double cold = low ? 0 : -(8.0 + 2.0 * hump(i, j)) * std::clamp((20e3 - z) / 100e3, 0.0, 1.0), T = b.T0[k] + cold * b.pi[k];
    b.now[HEAT][a] = float(cold + 0.05 * disturbance(7, int(k), i, j)); b.now[U][a] = float(b.wind[k]);
    b.now[VAPOUR][a] = float(low ? wet : std::min(wet * 0.25, 0.5 * b.saturated(k, T))); b.now[NH3][a] = float(std::min(4.9e-3, 0.5 * b.frost(k, T))); b.now[NH4SH][a] = float(T > 232 ? 3e-3 : 0);
  });
}
int main(int argc, char** argv) {
  const std::string what = argc > 1 ? argv[1] : "";
  if (argc != 8 || (what != "finer" && what != "start")) return fprintf(stderr, "gas_clouds start <folder> <cells> <layers> <level> <minutes> <shear>\ngas_clouds finer <parent folder> <minute> <x> <y> <folder> <minutes>\n"), 2;
  if (what == "start") {
    const int n = atoi(argv[3]), level = atoi(argv[5]); const uint32_t corner = (128u << level) - uint32_t(n) / 2; CloudBlock b(SKY, n, atoi(argv[4]), level, corner, corner, atof(argv[7])); start(b); run_clouds(b, nullptr, argv[2], 0, atof(argv[6]));
  } else {
    WideClouds wide(SKY, argv[2], atoi(argv[3]), atoi(argv[4]), atoi(argv[5])); const CloudBlock& p = wide.a;
    CloudBlock b(SKY, 256, p.m * 2, p.level + 1, (p.x0 + uint32_t(wide.x)) * 2, (p.y0 + uint32_t(wide.y)) * 2, p.shear); wide.pull(b, atoi(argv[3]) * 60, true); run_clouds(b, &wide, argv[6], atoi(argv[3]), atof(argv[7]));
  }
}
