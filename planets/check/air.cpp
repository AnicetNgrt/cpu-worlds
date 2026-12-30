// Checks the promises of state/air.hpp and measures what one sample costs. air [block.air later.air eddies.i16]: with real blocks instead of a test cloud.
#include <chrono>
#include <cstdlib>
#include "../state/air.hpp"
using namespace cw;
int main(int argc, char** argv) {
  int bad = 0; auto check = [&](bool ok, const char* what) { printf("%s %s\n", ok ? "ok  " : "BAD ", what); bad += !ok; };
  auto make = [](int level, int shift, double time) {  // a round cloud, 20 km across, drifting at 40 m/s
    AirHead h; h.planet = AURELIA; h.face = 2; h.level = uint8_t(level); h.kinds = 1 << DROPS | 1 << AMMONIA_ICE; h.x = (20u * 256) << shift; h.y = (30u * 256) << shift; h.layers = 64; h.floor = -30e3; h.step = 1000; h.time = time;
    AirBlock b; double cell = RADIUS[AURELIA] * 1.5707963 / double(256u << level);
    b.fill(h, [&](int k, int x, int y, int z) { double X = x * cell - 60e3 - 40 * time, Y = y * cell - 60e3, Z = z * 1000. - 30e3, r = std::sqrt(X * X + Y * Y + Z * Z); return float((k == DROPS ? 2e-3 : 1e-3) * std::clamp((10e3 - r) / 4e3, 0., 1.)); }, [](int, int, int, float* v) { v[0] = 40; v[1] = v[2] = v[3] = 0; });
    return b;
  };
  AirBlock a = argc > 2 ? AirBlock::read(argv[1]) : make(6, 0, 0), b = argc > 2 ? AirBlock::read(argv[2]) : make(6, 0, 600), c = make(7, 1, 0), d = make(7, 1, 600);
  if (argc <= 2) {
    const char* tmp = "/tmp/check.air"; a.write(tmp); AirBlock r = AirBlock::read(tmp); remove(tmp); check(r.dense == a.dense && r.place == a.place && r.wind == a.wind, "a block written and read is the same");
    double cell = RADIUS[AURELIA] * 1.5707963 / (256 << 6); auto spot = [&](double x, double z) { int64_t n = 256 << 6; return direction(2, 2 * (20 * 256 + x / cell) / n - 1, 2 * (30 * 256 + 60e3 / cell) / n - 1) * (RADIUS[AURELIA] + z); };
    AirPair p{&a, &b}; check(std::fabs(p.sample(spot(60e3, 0), 0).all() - 3e-3f) < 3e-4f, "the middle of the cloud is as thick as it should be");
    check(p.sample(spot(60e3 + 40 * 300, 0), 300).all() > 2.5e-3f, "half way in time the cloud is half way, whole, not two faded ones"); check(p.sample(spot(90e3, 0), 0).all() == 0, "clear air is clear");
    float most = 0; for (double x = 45e3; x < 85e3; x += 37) most = std::max(most, std::fabs(p.sample(spot(x + 1, 0), 300).all() - p.sample(spot(x, 0), 300).all())); check(most < 3e-5f, "no steps between bricks");
  }
  AirPair pair{&a, &b}, fine{&c, &d}; AirStack stack{{pair, fine}}; std::vector<V3> at; const int64_t n = int64_t(256) << a.head.level; uint64_t h = 1; auto chance = [&] { h = h * 6364136223846793005ull + 1442695040888963407ull; return double(h >> 32) / 4294967296.0; };
  for (int ray = 0; ray < 20000; ray++) {  // rays through the block, as a picture would ask
    V3 s = direction(a.head.face, 2 * (a.head.x + chance() * a.head.cells) / double(n) - 1, 2 * (a.head.y + chance() * a.head.cells) / double(n) - 1) * (RADIUS[a.head.planet] + a.head.floor + a.head.layers * a.head.step);
    V3 go = unit(unit(s) * -1 + V3{chance() - .5, chance() - .5, chance() - .5}); for (int k = 0; k < 100; k++) at.push_back(s + go * (k * a.head.step * a.head.layers / 80));
  }
  auto time = [&](const char* what, auto f) { double s = 0; auto t0 = std::chrono::steady_clock::now(); for (auto& p : at) s += double(f(p).all()); printf("%-42s %5.0f ns  (sum %.3g)\n", what, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 1e9 / double(at.size()), s); };
  time("one block, place already in cells", [&](V3 p) { return a.at(float(std::fabs(p.x) * 1e-4) - floorf(float(std::fabs(p.x) * 1e-4) / 256) * 256, 100, 30); });
  time("one block, from a position", [&](V3 p) { float x, y, z; return a.locate_cell(p, x, y, z) ? a.at(x, y, z) : Air{}; });
  time("between two moments", [&](V3 p) { return pair.sample(p, a.head.time + 200); }); if (argc <= 2) time("between two moments and two sizes", [&](V3 p) { return stack.sample(p, 200, 1100); });
  if (argc > 3) { const Eddies e = Eddies::read(argv[3]); pair.eddies = &e; for (double size : {500., 50., 1.}) { char what[64]; snprintf(what, sizeof what, "with eddies down to %.0f m", size); time(what, [&](V3 p) { return pair.sample(p, a.head.time + 200, size); }); } }
  printf("%u of %zu bricks hold something, %.1f MB\n", a.head.blocks, a.place.size(), double(a.dense.size()) / 1e6); return bad != 0;
}
