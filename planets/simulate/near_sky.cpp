// near_sky <out.bin> <weather, 16 fields of 6 x 1024 x 1024 bytes> <second of the weather> <name=tile.sky> ...
// Puts simulated tiles and the weather into the one file that the game reads: near_sky.hpp. Where, how much and what kind come from the clouds seen from space (PERI_CLOUD_GLOBE); the bytes are the weather from which those were made, for winds, rain and heights finer than their layers.
#include "near_volume.hpp"
#include "globe_weather.hpp"
int main(int argc, char** argv) {
  if (argc < 5) return fprintf(stderr, "near_sky out.bin weather.u8 second name=tile.sky ...\n"), 2;
  constexpr int64_t N = 1024; NearHead head; head.weather = int32_t(N); head.time = atof(argv[3]); std::vector<uint8_t> w(size_t(16 * 6 * N * N)); { FILE* f = fopen(argv[2], "rb"); if (!f || fread(w.data(), 1, w.size(), f) != w.size()) return fprintf(stderr, "no weather\n"), 1; fclose(f); }
  Out out{fopen(argv[1], "wb")}; if (!out.f) return perror(argv[1]), 1; out.put(&head, sizeof head); out.even(); head.kinds = KINDS_; std::vector<double> look[16]; double thick[16] = {};
  for (int a = 4; a < argc; a++) {
    const std::string s = argv[a]; const size_t e = s.find('='); int id = 0; while (id < KINDS_ && s.substr(0, e) != NAMES[id]) id++; if (id == KINDS_) return fprintf(stderr, "no such kind: %s\n", argv[a]), 2;
    packVolume(out, head, id, SkyTile::read(s.substr(e + 1)), look[id], thick[id]);
  }
  // Which sky stands where, for each cell of the weather.
  const auto globe = globe_weather(N); auto raw = [&](int f, int64_t c) { return double(w[size_t(f * 6 * N * N + c)]); }; std::vector<NearPlace> map(size_t(6 * N * N)); int64_t many[16] = {}, high[16] = {}; double wrong = 0, apart = 0, mean = 0;
#pragma omp parallel for reduction(+ : many, high, wrong, apart, mean)
  for (int64_t c = 0; c < 6 * N * N; c++) {
    const GlobeSky& g = globe[size_t(c)]; const double base = raw(1, c) * 40, deep = std::max(raw(2, c) * 40 - base, 0.0), rain = std::pow(raw(14, c) / 16, 2), hb = raw(5, c) * 80, ht = raw(6, c) * 80; mean += g.low; apart += std::fabs(g.low - raw(0, c) / 255);
    // Deep and raining: storms. Deep: towers. Else as seen from space: closed cells, streets, open cells or heaps, or what comes next where a kind cannot cover so much.
    const double want = g.low; int k = NONE; const bool storm = rain > .5 && deep > 3000 && g.high > .4 && hb < 5700 && head.kind[STORM].n;
    // Open cells look like this from space; near by they are the swelling heaps of their rims where the air is deep, else heaps and streets, and only where those cannot cover enough the cells of their own block.
    double best = 9; const int heaps = base > 900 ? FAIR : TRADE, big = deep > 1800 ? TOWERS : heaps; const int from[4] = {heaps, big, CLOSED, STREETS}; const int line[7] = {storm ? STORM : NONE, deep > 2500 && rain > .12 ? TOWERS : NONE, from[g.kind & 3], heaps, STREETS, OPEN, CLOSED};
    if (want > .004) for (int e = 0; e < 7 && best > .03; e++) if (line[e] != NONE && head.kind[line[e]].n) { const double lacks = std::max(0.0, want - look[line[e]][COVERS]); if (lacks < best - .02) best = lacks, k = line[e]; }
    wrong += best < 9 ? best : want;
    int h = NONE; if (g.high > .004) {  // over a storm too: its anvil passes into the veil of the cells beside it
      h = hb < 7000 && ht < 9000 && head.kind[LAYER].n ? LAYER : ICE; if (!head.kind[h].n) h = NONE; }
    NearPlace p{}; p.kind = uint8_t(k | h << 4); p.cover = uint8_t(std::lround(255 * want)); p.base = uint8_t(std::max(raw(1, c), k == CLOSED || k == OPEN ? 7.0 : 12.0));  // the air under a heap is stirred, so its base is never on the ground
    auto way = [](double e, double n) { return int(std::lround(std::atan2(n, e) * 8 / M_PI)) & 15; }; p.turn = uint8_t(way(raw(10, c) - raw(8, c), raw(11, c) - raw(9, c)) | way(raw(12, c) - 128, raw(13, c) - 128) << 4); p.high_cover = uint8_t(std::lround(255 * g.high)); p.high_base = uint8_t(raw(5, c));
    // The same tile lies differently in each cell: sheets by quarters of a circle, heaps close to the wind, streets along it.
    const int toss = int(disturbance(17, 0, int(c % N), int(c / N)) * 1e4) & 1023; int low = p.turn & 15; if (k == CLOSED || k == OPEN) low = toss % 4 * 4; else if (k != STREETS) low = (low + toss % 3 + 15) & 15; p.turn = uint8_t(low | (p.turn & 0xf0));
    p.stretch = uint8_t(std::clamp(k == NONE ? 1.0 : deep / std::max<double>(head.kind[k].high, 1), .5, 1.6) * 64); p.high_thick = h == NONE ? uint8_t(128) : uint8_t(std::clamp(128 + 32 * std::log2(std::max(g.icy, .1f) / thick[h]), 64.0, 255.0)); for (int i = 0; i < 4; i++) p.wind[i] = int8_t(std::clamp(raw(i < 2 ? 8 + i : 10 + i, c) - 128, -127.0, 127.0)); map[size_t(c)] = p; many[k]++; high[h]++;
  }
  printf("low clouds cover %.3f of the ground, the weather's bytes differ from that by %.3f, the tiles miss %.3f\n", mean / double(6 * N * N), apart / double(6 * N * N), wrong / double(6 * N * N));
  for (int k = 0; k < 16; k++) if (many[k] + high[k]) printf("%s: low %.1f %%, high %.1f %% of the planet\n", k < KINDS_ ? NAMES[k] : "none", 100.0 * double(many[k]) / double(6 * N * N), 100.0 * double(high[k]) / double(6 * N * N));
  out.even(); head.map = out.at; out.put(map.data(), map.size() * sizeof(NearPlace)); head.bytes = out.at; fseek(out.f, 0, SEEK_SET); if (fwrite(&head, sizeof head, 1, out.f) != 1 || fclose(out.f)) return perror(argv[1]), 1; printf("%.0f MB\n", double(head.bytes) / 1e6);
}
