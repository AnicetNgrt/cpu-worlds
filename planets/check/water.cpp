// Pictures and speed of the water. water <out.ppm> <eye height m> <distance to shore m> <look down 0-1> <time s> [wave height m] [period s] [wind m/s] [sun height degrees]
// A made-up beach: Dean's profile and a curved shore, looking at the land. Without arguments: speed on one core.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include "../materials/water.hpp"
using namespace cw; using namespace cw::water; using namespace cw::material::detail;
namespace {
constexpr float DEAN = 0.115f, FACE = 0.09f;
float shoreline(float x) { return 60 * std::sin(x / 310) + 25 * std::sin(x / 97); }
struct Bed { float depth, time, slope; };
Bed bed(float out) {  // distance from the shore line toward the sea, m
  if (out < 0) return {std::max(out * FACE, -4.f), 0, FACE};
  float d = std::min(DEAN * std::pow(out + 0.5f, 0.667f), 30.f);
  return {d, out / std::sqrt(11.7f * DEAN) * 1.5f / std::pow(out + 0.5f, 0.333f), FACE};
}
}  // namespace
int main(int argc, char** argv) {
  auto arg = [&](int i, double d) { return argc > i ? atof(argv[i]) : d; };
  const float tall = float(arg(6, 1.2)), seconds = float(arg(7, 8)), wind = float(arg(8, 7));
  const V3 m = unit({0.7, 0.3, 0.4}); const V3 e = unit({-m.y, m.x, 0}), n = cross(m, e); const double half = 0.5 * 4000 / 10e6;
  V3 corners[4]; Weather w[4]; for (int q = 0; q < 4; q++) corners[q] = unit(m + e * (q % 2 ? half : -half) + n * (q / 2 ? half : -half)), w[q] = {tall, seconds, 0.3f * wind, 0.95f * wind};
  auto t0 = std::chrono::steady_clock::now(); Sea sea(10e6, 11.7, corners, w); double made = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
  if (argc < 6) {
    printf("%zu waves, tile made in %.0f us\n", sea.count(), made);
    for (float pixel : {0.01f, 0.1f, 1.f, 10.f, 100.f}) {
      std::vector<Spot> spots(64); std::vector<Look> looks(64); Moment now = sea.at(1000, pixel);
      for (size_t i = 0; i < 64; i++) for (int l = 0; l < LANES; l++) { Spot& s = spots[i]; if (!l) s = Spot{}; s.x[l] = float(rand() % 1000) * pixel; s.y[l] = float(rand() % 1000) * pixel; s.u[l] = s.v[l] = 0.5f; s.pixel[l] = pixel; s.depth[l] = i % 2 ? 50.f : 2.f; s.wave_height[l] = tall; s.shore_time[l] = 20; s.shore_time_y[l] = 0.2f; s.beach[l] = 0.09f; }
      double best = 1e9; for (int r = 0; r < 100; r++) { auto t = std::chrono::steady_clock::now(); for (int i = 0; i < 64; i++) { sea.look(now, spots[i], looks[i]); asm volatile("" : : "r"(looks.data()) : "memory"); } best = std::min(best, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t).count() / (64 * LANES)); }
      printf("pixel %6.2f m: %.1f ns per pixel\n", pixel, best);
    }
    double a = 0, b = 0, sum = 0; Moment now = sea.at(0, 0.01f); Spot s{}; Look l;  // the height and slope that come out, against those asked for
    for (int i = 0; i < 20000; i++) { for (int k = 0; k < LANES; k++) s.x[k] = float(rand() % 3000 - 1500), s.y[k] = float(rand() % 3000 - 1500), s.depth[k] = 100, s.wave_height[k] = tall, s.u[k] = s.v[k] = 0.5f, s.pixel[k] = 0.01f; sea.look(now, s, l); for (int k = 0; k < LANES; k++) a += l.height[k] * l.height[k], b += l.slope_x[k] * l.slope_x[k] + l.slope_y[k] * l.slope_y[k], sum += l.foam[k]; }
    printf("height %.2f m asked, %.2f m found; slope variance %.4f, Cox and Munk %.4f; foam %.4f, Monahan %.4f\n", tall, 4 * std::sqrt(a / 320000), b / 320000, 0.003 + 0.00512 * wind, sum / 320000, 3.84e-6 * std::pow(wind, 3.41));
    return 0;
  }
  const int W = 1280, H = 720; const float eye = float(arg(2, 2)), away = float(arg(3, 60)), down = float(arg(4, 0.2)), sun_up = float(arg(9, 35) * M_PI / 180); const double time = arg(5, 0);
  const float sun[3] = {std::cos(sun_up) * 0.5f, std::cos(sun_up) * 0.866f, std::sin(sun_up)}; const float day = std::clamp(sun[2] * 3, 0.02f, 1.f);
  std::vector<unsigned char> image(W * H * 3); Moment now = sea.at(time, 0.002f);
  #pragma omp parallel for schedule(dynamic, 4)
  for (int py = 0; py < H; py++) for (int px = 0; px < W; px += LANES) {
    Spot s{}; Look l; F dx, dy, dz, t, g;  // rays; the surface is first met as a plane, then moved by its height
    for (int k = 0; k < LANES; k++) { float a = (px + k + 0.5f - W / 2) / (W / 2) * 0.62f, b = (H / 2 - py - 0.5f) / (W / 2) * 0.62f - down, len = std::sqrt(1 + a * a + b * b); dx[k] = a / len; dy[k] = 1 / len; dz[k] = b / len; }
    const I sky = (dz > -1e-3f);
    auto meet = [&](F at) {  // height of the ray above the water or the beach
      s.x = at * dx; s.y = at * dy - away; s.pixel = hi(at * (0.62f / (W / 2)), f(0.002f));
      for (int k = 0; k < LANES; k++) { float out = -(s.y[k] - shoreline(s.x[k])); Bed b = bed(out); s.depth[k] = b.depth; s.shore_time[k] = b.time; float d = (bed(out + 0.5f).time - bed(out - 0.5f).time); s.shore_time_y[k] = -d; s.shore_time_x[k] = d * (shoreline(s.x[k] + 0.5f) - shoreline(s.x[k] - 0.5f)); s.u[k] = s.x[k] / 4000 + 0.5f; s.v[k] = s.y[k] / 4000 + 0.5f; }
      s.wave_height = lo(f(tall), 0.6f * hi(s.depth, f(0.35f))); s.beach = f(FACE); s.plankton = f(0.8f); s.sediment = 0.3f + 3 * exp(s.depth * -0.7f);
      sea.look(now, s, l); g = l.depth > 0.002f ? l.height : hi(0 - s.depth, f(0)); return eye + at * dz - g;
    };
    F near = hi((eye - 3 * tall) / hi(0 - dz, f(1e-3f)), f(0.2f)), step_by = f(0), far = near; I hit = I{};  // march to the first crossing, then halve
    for (int n = 0; n < 260; n++) { F gap = meet(far); hit |= gap < 0; bool all = true; for (int k = 0; k < LANES; k++) all &= hit[k] || sky[k] || far[k] > 15000; if (all) break; step_by = hi(gap * 0.6f, far * 0.004f) + 0.02f; near = hit ? near : far; far = hit ? far : far + step_by; }
    for (int n = 0; n < 9; n++) { t = 0.5f * (near + far); F gap = meet(t); near = gap < 0 ? near : t; far = gap < 0 ? t : far; }
    t = far; s.pixel = s.pixel / root(root(hi(0 - dz, f(0.02f)))); sea.look(now, s, l);
    const F dry = l.depth > 0.002f ? f(0) : f(1); F nx = l.slope_x * -1, ny = l.slope_y * -1, len = root(nx * nx + ny * ny + 1); nx = nx / len * (1 - dry); ny = ny / len * (1 - dry) - 0.09f * dry; F nz = 1 / len;
    const F cosine = hi(0 - (dx * nx + dy * ny + dz * nz), f(0.02f)), shine = mirrored(cosine, l.slope_variance), rz = dz + 2 * cosine * nz, rx = dx + 2 * cosine * nx, ry = dy + 2 * cosine * ny;
    auto sky_of = [&](F z, int c) { const float zenith[3] = {0.12f, 0.27f, 0.62f}, rim[3] = {0.60f, 0.72f, 0.86f}; F u = exp2(hi(z, f(0)) * -6); return (zenith[c] + (rim[c] - zenith[c]) * u) * day; };
    const F wetness = step(s.depth, -0.9f, -0.3f), hx = rx * 0 + sun[0] - dx, hy = sun[1] - dy, hz = sun[2] - dz, hl = root(hx * hx + hy * hy + hz * hz), hn = (hx * nx + hy * ny + hz * nz) / hl, spread2 = l.slope_variance + 0.0004f, tan2 = 1 / hi(hn * hn, f(0.01f)) - 1;
    const F glint = exp(tan2 / spread2 * -1) / (3.14159f * spread2 * hi(hn * hn * hn * hn, f(0.01f)) * 4 * hi(cosine, f(0.1f)) * hi(nz, f(0.2f))) * 0.03f * 3.0f * day;
    const Colour sand{mix(f(0.42f), f(0.2f), wetness), mix(f(0.35f), f(0.155f), wetness), mix(f(0.25f), f(0.10f), wetness)}, under = below(l, sand); (void)ry;
    const F lit = (0.35f + 0.9f * hi(nx * sun[0] + ny * sun[1] + nz * sun[2], f(0))) * day;
    for (int c = 0; c < 3; c++) {
      const F u = c == 0 ? under.red : c == 1 ? under.green : under.blue, own = c == 0 ? sand.red : c == 1 ? sand.green : sand.blue;
      F v = u * (1 - shine) * day * 1.1f + sky_of(rz, c) * shine + glint * (1 - l.foam); v = mix(v, FOAM[c] * lit, l.foam); v = mix(v, own * lit, dry); const F haze = 1 - exp(t * (-1 / 15000.f)); v = mix(v, sky_of(f(0), c), haze); v = sky ? sky_of(dz, c) : v;
      for (int k = 0; k < LANES && px + k < W; k++) image[(py * W + px + k) * 3 + c] = (unsigned char)(255 * std::pow(std::clamp(1 - std::exp(-1.6f * v[k]), 0.f, 1.f), 1 / 2.2f));
    }
  }
  FILE* o = fopen(argv[1], "wb"); fprintf(o, "P6 %d %d 255\n", W, H); fwrite(image.data(), 1, image.size(), o); fclose(o);
}
