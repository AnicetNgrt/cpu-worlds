// Clouds over the sea of Pelagos, each kind in its own air (heaps.hpp). The method: cloud_block.hpp. Science: rules/pelagos.md.
// The sides are joined, so one field can stand beside itself, and the weather can carry it anywhere.
// heaps <kind> start <folder> <cells along a side> <layers> <tile level> <minutes>
// heaps <kind> finer <parent folder> <minute> <folder> <layers> <minutes>: the whole field again in cells half as wide, going on from there
#include "heaps.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc != 8 || (std::string(argv[2]) != "start" && std::string(argv[2]) != "finer" && std::string(argv[2]) != "on")) return fprintf(stderr, "heaps <kind> start <folder> <cells> <layers> <level> <minutes>\nheaps <kind> finer <parent folder> <minute> <folder> <layers> <minutes>\n"), 2;
  const Kind& kind = kind_of(argv[1]); auto blow = [&](CloudBlock& b) { for (int64_t k = 0; k < b.m; k++) b.wind[size_t(k)] = kind.wind(b.height(k)) - kind.sky.along; };
  if (std::string(argv[2]) == "finer") {
    const int minute = atoi(argv[4]); WideClouds wide(kind.sky, argv[3], minute, 0, 0); const CloudBlock& p = wide.a;
    CloudBlock b(kind.sky, p.n * 2, atoi(argv[6]), p.level + 1, p.x0 * 2, p.y0 * 2, p.shear); wide.pull(b, minute * 60, true); blow(b); run_clouds(b, nullptr, argv[5], minute, atof(argv[7])); return 0;
  }
  if (std::string(argv[2]) == "on") { const int minute = atoi(argv[4]); CloudBlock b = read_state(kind.sky, argv[3], minute); blow(b); run_clouds(b, nullptr, argv[5], minute, atof(argv[7])); return 0; }
  CloudBlock b(kind.sky, atoi(argv[4]), atoi(argv[5]), atoi(argv[6]), 0, 0, 0); blow(b);
  b.each([&](int64_t i, int64_t j, int64_t k, int64_t a) {
    const double e = earthly(std::log(b.p0[k] / 1e5)); b.now[U][a] = float(b.wind[k]); b.now[VAPOUR][a] = float(kind.damp(e)); if (kind.sky.drops > 0) b.now[COUNT][a] = float(kind.sky.drops); if (b.height(k) < 700) b.now[HEAT][a] = float(0.1 * disturbance(7, int(k), i, j));
  });
  run_clouds(b, nullptr, argv[3], 0, atof(argv[7]));
}
