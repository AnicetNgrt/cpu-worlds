// Grows one kind of sky (skies.hpp) in a block whose sides are joined, first in wide cells, then the whole block again in cells half as wide.
// skies [--airmass|--waves] <kind> start <folder> <cells along a side> <layers> <tile level> <minutes>
// skies <kind> eddy <folder> <minute>     continues the same grid through another minute of turbulent mixing
// skies [--airmass|--waves] <kind> finer <folder> <minute> <layers> <minutes>     goes on from state-<minute>.raw; writes into the folder of its own level
// --airmass before the kind selects broad-spectrum forcing for the
// mixed layer, storms and falling ice. Keep it through every refinement.
// --waves also excites the new band of resolved internal waves when
// doubling the horizontal grid in a stratified column.
#include <memory>
#include <sys/stat.h>
#include "sky_forcing.hpp"
using namespace cw;
static void run(CloudBlock& b, const Kind& kind, const std::string& folder, double from, double minutes,
                bool start, bool distributed, bool waves=false) {
  const SkyForcing forcing(b,kind.name,start,distributed);
  if(waves&&!start)airmass::waves(b);
  mkdir(folder.c_str(), 0755); double t = from * 60, next = t; const double end = t + minutes * 60; auto clock = std::chrono::steady_clock::now(); b.project();
  while (true) {
    if (t >= next - 1e-6) { b.report(t, std::chrono::duration<double>(std::chrono::steady_clock::now() - clock).count()); next += 300; }
    if (t >= end - 1e-6) break;
    const double dt = std::min({15.0, 1.1 / std::max(b.fastest(), 1e-9), next - t, end - t}); b.step(dt); forcing.flux(b, t + .5 * dt, dt); t += dt;
  }
  const std::string path = folder + "/state-" + std::to_string(int(t / 60 + .5)) + ".raw"; FILE* f = fopen(path.c_str(), "wb"); if (!f) { perror(path.c_str()); exit(1); }
  const double head[7] = {double(b.n), double(b.m), double(b.level), 0, 0, 0, t}; bool ok = fwrite(head, 8, 7, f) == 7; for (int v = 0; v < b.kinds; v++) ok &= fwrite(b.now[v].data(), 4, b.now[v].size(), f) == b.now[v].size(); if (fclose(f) || !ok) { fprintf(stderr, "cannot write %s\n", path.c_str()); exit(1); }
  printf("%s\n", path.c_str());
}
int main(int argc, char** argv) {
  const bool waves=argc>1 && std::string(argv[1])=="--waves";
  const bool distributed=waves||(argc>1 && std::string(argv[1])=="--airmass");
  if(distributed){ --argc; ++argv; }
  const std::string how = argc > 2 ? argv[2] : ""; if (!(how == "start" && argc == 8) && !(how == "finer" && argc == 7) && !(how == "eddy" && argc == 5)) return fprintf(stderr, "skies [--airmass|--waves] <kind> start <folder> <cells> <layers> <level> <minutes>\nskies [--airmass|--waves] <kind> finer <folder> <minute> <layers> <minutes>\nskies <kind> eddy <folder> <minute>\n"), 2;
  const std::string profile = argv[1];
  if(distributed && profile!="gaps" && profile!="squall" && profile!="streak")
    return fprintf(stderr,"Air-mass forcing needs a gaps, squall or streak profile\n"), 2;
  const Kind& kind = kind_of(profile); const Sky sky = sky_of(kind); const std::string folder = argv[3];
  if (how == "eddy") {
    if (profile != "land" && profile != "marine")
      return fprintf(stderr, "eddy requires a boundary layer\n"), 2;
    const int minute = atoi(argv[4]);
    auto b = read_state(sky, folder, minute);
    blow(b, kind);
    reconstruct(b);
    run(b, kind, folder, minute, 1, false, distributed);
    return 0;
  }
  if (how == "finer") {
    const int minute = atoi(argv[4]); auto a = std::make_unique<CloudBlock>(read_state(sky, folder, minute)); for (int v = 0; v < a->kinds; v++) a->borders(a->now[v], v == W);
    CloudBlock b(sky, a->n * 2, atoi(argv[5]), a->level + 1, 0, 0, 0); blow(b, kind);
#pragma omp parallel for collapse(2) schedule(dynamic, 2)
    for (int v = 0; v < b.kinds; v++) for (int64_t k = 0; k < b.m; k++) for (int64_t j = 0; j < b.n; j++) for (int64_t i = 0; i < b.n; i++) {
      // Middles of fine cells lie a quarter of a wide cell off; winds live on walls.
      const double X = (double(i) + (v == U ? 0 : .5)) / 2 - (v == U ? 0 : .5), Y = (double(j) + (v == V ? 0 : .5)) / 2 - (v == V ? 0 : .5), Z = std::max(0.0, (double(k) + (v == W ? 0 : .5)) * double(a->m) / double(b.m) - (v == W ? 0 : .5));
      const int64_t p = int64_t(std::floor(X)), q = int64_t(std::floor(Y)), r = std::min(int64_t(Z), a->m - 2), o = a->at(p, q, r); const float x = float(X - double(p)), y = float(Y - double(q)), z = float(Z - double(r)); float s = 0;
      for (int e = 0; e < 8; e++) s += (e & 1 ? x : 1 - x) * (e & 2 ? y : 1 - y) * (e & 4 ? z : 1 - z) * a->now[v][o + (e & 1) + (e & 2 ? a->line : 0) + (e & 4 ? a->sheet : 0)];
      b.now[v][b.at(i, j, k)] = s;
    }
    a.reset(); run(b, kind, folder + "-" + std::to_string(b.level), minute, atof(argv[6]), false, distributed, waves); return 0;
  }
  CloudBlock b(sky, atoi(argv[4]), atoi(argv[5]), atoi(argv[6]), 0, 0, 0); blow(b, kind);
  // Lumps of warm air: one in each square of 40 km, off its middle.
  struct Lump { double x, y; }; std::vector<Lump> lumps; const double wide = double(b.n) * b.dx; const int many = kind.lumps > 0 ? std::max(1, int(wide / 40e3)) : 0;
  for (int y = 0; y < many; y++) for (int x = 0; x < many; x++) lumps.push_back({(x + .5 + .35 * disturbance(3, 0, x, y)) * wide / many, (y + .5 + .35 * disturbance(4, 0, x, y)) * wide / many});
  b.each([&](int64_t i, int64_t j, int64_t k, int64_t a) {
    const double e = earthly(std::log(b.p0[k] / 1e5)), h = b.height(k); double q = kind.damp.at(e); if (kind.share) q = std::min(q * b.saturated(k, b.T0[k]), kind.most_damp);
    b.now[U][a] = float(b.wind[k]); b.now[V][a] = float(kind.sideways * std::min(h / 2000, 1.0) * (kind.share ? 1 : .5)); b.now[VAPOUR][a] = float(q); if (profile != "streak" && h - kind.bottom < 1700) b.now[HEAT][a] = float(.1 * disturbance(7, int(k), i, j));
    for (auto& l : lumps) { double dx = std::fabs((double(i) + .5) * b.dx - l.x), dy = std::fabs((double(j) + .5) * b.dx - l.y); dx = std::min(dx, wide - dx); dy = std::min(dy, wide - dy); const double r = std::sqrt((dx * dx + dy * dy) / 25e6 + std::pow((h - kind.lumps_z) / 1200, 2)); if (r < 1) b.now[HEAT][a] += float(kind.lumps * std::pow(std::cos(r * M_PI / 2), 2)); }
  });
  run(b, kind, folder, 0, atof(argv[7]), true, distributed);
}
