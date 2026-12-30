// Runs the ice alone.
// ice region <ground.f32> <n> <cell> <latitude> <warmth at 0 m, C> <swing> <rain at 0 m> <rain per km> <wind east> <wind north> <out> [colder years hurry]...
// ice world <data> <level> <years>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "ice.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc == 5 && !strcmp(argv[1], "world")) { World w(argv[2], PELAGOS, atoi(argv[3])); ice_sheets(w, atof(argv[4])); return 0; }
  if (argc < 13 || strcmp(argv[1], "region")) return 2;
  const int n = atoi(argv[3]); const float cell = float(atof(argv[4])); auto arg = [&](int k) { return float(atof(argv[k])); };
  std::vector<float> ground(size_t(n) * n); FILE* f = fopen(argv[2], "rb"); if (!f || fread(ground.data(), 4, ground.size(), f) != ground.size()) return 1; fclose(f);
  ice::Sheet s(n, cell, 9.81f);
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    int i = s.at(0, x, y); float z = ground[y * n + x]; s.bed[i] = z; s.air.height[i] = z; s.air.warmth[i] = 273.15f + arg(6) - ice::LAPSE * z; s.air.swing[i] = arg(7);
    s.air.rain[i] = arg(8) + arg(9) * std::max(0.0f, z) / 1000; s.air.wind_e[i] = arg(10); s.air.wind_n[i] = arg(11); s.air.wind_turn[i] = 0.4f; s.air.latitude[i] = arg(5) * float(M_PI) / 180;
  }
  auto t = std::chrono::steady_clock::now();
  for (int k = 13; k + 2 < argc; k += 3) {
    const double years = arg(k + 1); const int parts = std::max(1, int(years / 100));
    for (int p = 0; p < parts; p++) { s.weather(arg(k)); s.run(years / parts, arg(k + 2)); }
    double volume = 0, covered = 0, thick = 0, worn = 0, load = 0, rest = 0;
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { int i = s.at(0, x, y); volume += s.ice[i]; covered += s.ice[i] > 5; thick = std::max(thick, double(s.ice[i])); worn += s.worn[i]; load += s.load[i]; rest += s.loose[i]; }
    const double a = double(cell) * cell;
    printf("%.0f K colder, %.0f years: ice on %.1f%%, %.1f km3, thickest %.0f m. Rock worn %.2f km3 = on ice %.2f + moraine %.2f + rivers %.2f. Snow %.0f km3, melt %.0f, solver error %.1f. %.1f s\n", arg(k), years, 100 * covered / n / n, volume * a / 1e9, thick, worn * a / 1e9, load * a / 1e9, rest * a / 1e9, s.gone_to_rivers / 1e9, s.fallen / 1e9, s.melted / 1e9, s.drifted / 1e9,
           std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count());
  }
  s.finish();
  auto save = [&](const char* name, const std::vector<float>& v) { FILE* o = fopen((std::string(argv[12]) + "-" + name + ".f32").c_str(), "wb"); if (!o) return; for (int y = 0; y < n; y++) fwrite(&v[s.at(0, 0, y)], 4, n, o); fclose(o); };
  save("ground", s.bed); save("ice", s.ice); save("loose", s.loose); save("load", s.load); save("speed_e", s.speed_e); save("speed_n", s.speed_n); save("crevasse", s.crevasse); save("crevasse_direction", s.crevasse_direction); save("gain", s.gain); save("worn", s.worn);
}
