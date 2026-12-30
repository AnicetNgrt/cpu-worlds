// A square of refined land for the live game.
// squares empty <latitude> <longitude> <cells across> <cell in m> <old squares or -> <out>          a square of zeros
// squares grow <latitude> <longitude> <cells across> <cell in m> <old heights.f32> <old squares or -> <out> <lakes.f32>   the land itself; heights in m over the sea, lakes from "heights lakes"
#include "../refine/region.hpp"
#include "squares.hpp"
#include <algorithm>
#include <cstdlib>
using namespace cw; using namespace cw::live;
constexpr double FADE = 8000, SHORE = 4000;  // m, over which new land takes over from old: from the edge, and from the shore of a lake, which keeps its bed
constexpr int LAKES = 256;                   // cells across the map of lakes
int main(int argc, char** argv) try {
  const std::string what = argc > 1 ? argv[1] : ""; const bool grown = what == "grow"; if ((!grown && what != "empty") || argc < (grown ? 10 : 8)) return fprintf(stderr, "see the top of squares.cpp\n"), 2;
  const Square s = square(atof(argv[2]), atof(argv[3]), atoi(argv[4]), atof(argv[5])); const int n = s.n; char** rest = argv + (grown ? 7 : 6); const Words old = rest[0][0] == '-' ? Words{} : read(rest[0]);
  std::vector<float> add(size_t(n) * n);
  if (grown) {
    auto load = [](const char* name, size_t count) { std::vector<float> v(count); FILE* f = fopen(name, "rb"); if (!f || fread(v.data(), 4, count, f) != count) throw std::runtime_error(std::string("cannot read ") + name); fclose(f); return v; };
    const auto was = load(argv[6], add.size()), lakes = load(argv[9], LAKES * LAKES); const double wide = n * s.cell / LAKES; std::vector<float> far(lakes.size(), 1e9f);  // m from each cell of that map to the next lake
#pragma omp parallel for
    for (int i = 0; i < LAKES * LAKES; i++) for (int j = 0; j < LAKES * LAKES; j++) if (lakes[j] > 0) far[i] = std::min(far[i], float(std::hypot(i % LAKES - j % LAKES, i / LAKES - j / LAKES) * wide));
    Region r{n, s.cell}; std::vector<float> now = grow(r, was, std::vector<float>(add.size(), 0.6f), 0);
#pragma omp parallel for
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { size_t i = size_t(y) * n + x; const double u = std::clamp((x + 0.5) * LAKES / n - 0.5, 0.0, LAKES - 1.001), v = std::clamp((y + 0.5) * LAKES / n - 0.5, 0.0, LAKES - 1.001), a = u - int(u), b = v - int(v); const float* q = &far[size_t(v) * LAKES + int(u)];
      const double shore = (q[0] * (1 - a) + q[1] * a) * (1 - b) + (q[LAKES] * (1 - a) + q[LAKES + 1] * a) * b, d = std::clamp(std::min((std::min({x, y, n - 1 - x, n - 1 - y}) - 4) * s.cell / FADE, (shore - 2 * wide) / SHORE), 0.0, 1.0); add[i] = float((now[i] - was[i]) * d * d * (3 - 2 * d)); }
  }
  Words data, head = record(s, std::move(add), data); write(rest[1], old, head, data); return 0;
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
