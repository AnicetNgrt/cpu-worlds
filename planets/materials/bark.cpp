// Draws a trunk, standing, lit from the left: bark <oak|pine|birch|twig> <pixel in m> <side in pixels> <out.f32>. Prints the mean colour and the time for a pixel.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "bark.hpp"
using namespace cw::material;
int main(int n, char** a) {
  if (n != 5) return 2;
  auto is = [&](const char* w) { return !strcmp(a[1], w); }; const float pixel = float(atof(a[2])); const int side = atoi(a[3]) / 16 * 16; std::vector<float> out(size_t(side) * side * 3); double mean = 0, all = 0; long count = 0;
  const BarkKind kind = is("pine") ? SCALY : is("birch") ? SMOOTH : FURROWED; const float radius = is("twig") ? 0.012f : is("birch") ? 0.12f : 0.3f, colour[3][3] = {{.16f, .115f, .075f}, {.20f, .12f, .075f}, {.42f, .38f, .33f}};
  auto t = std::chrono::steady_clock::now();
  for (int y = 0; y < side; y++) for (int x = 0; x < side; x += LANES) {
    Bark s{}; s.pixel += pixel; s.radius += radius; s.red += colour[kind][0]; s.green += colour[kind][1]; s.blue += colour[kind][2]; float c[16], e[16];
    for (int i = 0; i < LANES; i++) { e[i] = (x + i - side / 2) * pixel / radius; c[i] = std::sqrt(std::max(0.f, 1 - e[i] * e[i])); s.turn[i] = std::atan2(e[i], -c[i]) / 6.2832f; s.along[i] = 3 + (side - y) * pixel; }  // the seam of the bark faces us
    BarkLook l; bark(s, kind, l);
    for (int i = 0; i < LANES; i++) if (std::abs(e[i]) < 1) {
      const float nx = e[i] - l.slope_around[i] * -c[i] * -1, nz = c[i] - l.slope_around[i] * -e[i] * -1 * -1, ny = -l.slope_along[i], il = 1 / std::sqrt(nx * nx + ny * ny + nz * nz), sun = std::max(0.f, (nx * -0.55f + ny * 0.45f + nz * 0.70f) * il), sky = 0.5f + 0.5f * ny * il;
      const float rgb[3] = {l.red[i], l.green[i], l.blue[i]}, light[3] = {1.f, .93f, .82f}, blue[3] = {.16f, .21f, .30f}; for (int k = 0; k < 3; k++) out[(size_t(y) * side + x + i) * 3 + k] = rgb[k] * l.open[i] * (light[k] * sun + blue[k] * sky);
      mean += l.green[i] * l.open[i]; all += l.green[i]; count++;
    }
  }
  const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t).count() / (double(side) * side);
  printf("%-6s %8.4f m  green %.4f, times open %.4f  %.0f ns per pixel with the light\n", a[1], pixel, all / count, mean / count, ns); FILE* f = fopen(a[4], "wb"); if (!f) return 1; fwrite(out.data(), 4, out.size(), f); fclose(f);
}
