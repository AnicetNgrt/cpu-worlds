// Draws a patch of ground seen from straight above, or a ball of it seen from the side, under a low sun and a blue sky, in linear light.
// patch <ground> <pixel in m> <side in pixels> <out.f32> [ball]
// Prints the mean colour, and what the coarse rule says it should be.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "grounds.hpp"
using namespace cw::material;
int main(int n, char** a) {
  if (n != 5 && n != 6) return 2;
  const bool ball = n == 6;
  const float pixel = float(atof(a[2])); const int side = atoi(a[3]) / 16 * 16; Spot base{}; if (!ground(a[1], base)) { fprintf(stderr, "no ground %s\n", a[1]); return 2; }
  // A spot on Pelagos at 41 degrees north, so that no planet axis is straight up.
  const double lat = 0.72, lon = 0.5, up[3] = {cos(lat) * cos(lon), cos(lat) * sin(lon), sin(lat)}, east[3] = {-sin(lon), cos(lon), 0}, north[3] = {-sin(lat) * cos(lon), -sin(lat) * sin(lon), cos(lat)};
  const double high = 38 / 57.3, az = 2.3, sun[3] = {cos(high) * cos(az), cos(high) * sin(az), sin(high)};
  std::vector<float> out(size_t(side) * side * 3); double mean[6] = {}, tilt = 0, dark = 0;
#pragma omp parallel for reduction(+ : mean[:6], tilt, dark) schedule(dynamic, 8)
  for (int y = 0; y < side; y++) for (int x = 0; x < side; x += 16) {
    Spot s = base; Look l; int empty = 0;
    for (int i = 0; i < 16; i++) {
      double e = (x + i - side / 2) * double(pixel), t = (side / 2 - y) * double(pixel), h = 0, p[3], normal[3] = {up[0], up[1], up[2]};
      if (ball) {  // the camera looks north and 30 degrees down
        const double r = side * 0.49 * pixel, a = e / r, b = t / r, c = sqrt(std::max(0., 1 - a * a - b * b)); e = a * r; t = (b * 0.5 - c * 0.866) * r; h = (b * 0.866 + c * 0.5) * r;
        for (int k = 0; k < 3; k++) normal[k] = (e * east[k] + t * north[k] + h * up[k]) / r;
        if (a * a + b * b > 1) empty |= 1 << i;
      }
      for (int c = 0; c < 3; c++) p[c] = ((1.0e7 + h) * up[c] + e * east[c] + t * north[c]) * 64;
      if (base.bed_thickness[0] != 0) s.bed_height[i] = float(base.bed_height[0] + h + 0.1 * e);
      s.x[i] = int(floor(p[0])); s.y[i] = int(floor(p[1])); s.z[i] = int(floor(p[2])); s.fx[i] = float(p[0] - floor(p[0])); s.fy[i] = float(p[1] - floor(p[1])); s.fz[i] = float(p[2] - floor(p[2]));
      s.ux[i] = float(up[0]); s.uy[i] = float(up[1]); s.uz[i] = float(up[2]); s.nx[i] = float(normal[0]); s.ny[i] = float(normal[1]); s.nz[i] = float(normal[2]); s.pixel[i] = pixel;
      double d[3]; for (int c = 0; c < 3; c++) d[c] = sun[0] * east[c] + sun[1] * north[c] + sun[2] * up[c];
      s.sx[i] = float(d[0]); s.sy[i] = float(d[1]); s.sz[i] = float(d[2]);
    }
    look(s, l);
    for (int i = 0; i < 16; i++) if (!(empty >> i & 1)) {
      double c = std::max(0.f, l.nx[i] * s.sx[i] + l.ny[i] * s.sy[i] + l.nz[i] * s.sz[i]) * l.sunlit[i], u = l.nx[i] * up[0] + l.ny[i] * up[1] + l.nz[i] * up[2];
      double sky = (0.5 + 0.5 * u) * l.open[i]; const float colour[3] = {l.red[i], l.green[i], l.blue[i]}, glow[3] = {l.glow_red[i], l.glow_green[i], l.glow_blue[i]};
      const double sunlight[3] = {1.0, 0.93, 0.82}, skylight[3] = {0.16, 0.21, 0.30};
      double h[3], hl = 0; for (int k = 0; k < 3; k++) { h[k] = up[k] + (k == 0 ? s.sx[i] : k == 1 ? s.sy[i] : s.sz[i]); hl += h[k] * h[k]; } hl = sqrt(hl);
      double nh = std::max(0., (l.nx[i] * h[0] + l.ny[i] * h[1] + l.nz[i] * h[2]) / hl), a2 = pow(std::max(0.05f, l.roughness[i]), 4) , q = nh * nh * (a2 - 1) + 1, shine = l.mirror[i] * a2 / (q * q) * 0.25 * c;
      for (int k = 0; k < 3; k++) { double v = colour[k] * (sunlight[k] * c + skylight[k] * sky) + shine * sunlight[k] + glow[k] * 1e-4; out[(size_t(y) * side + x + i) * 3 + k] = float(v); mean[k] += colour[k]; mean[3 + k] += v; }
      tilt += 1 / (u * u) - 1 + l.slope_variance[i]; dark += 1 - l.sunlit[i];
    }
  }
  const double count = double(side) * side; Spot far = base; far.pixel += 1000.f; far.nz += 1.f; far.uz += 1.f; Look l; look(far, l);
  printf("%-14s %8.4f m  colour %.4f %.4f %.4f  coarse %.4f %.4f %.4f  light %.4f  slope variance %.3f coarse %.3f  shadow %.2f\n", a[1], pixel, mean[0] / count, mean[1] / count, mean[2] / count, l.red[0], l.green[0], l.blue[0], mean[4] / count, tilt / count, l.slope_variance[0], dark / count);
  FILE* f = fopen(a[4], "wb"); if (!f) return 1; fwrite(out.data(), 4, out.size(), f); fclose(f);
}
