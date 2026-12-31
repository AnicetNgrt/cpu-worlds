// The program of a law that works on pieces: law_<law> <data> <planet> <level> <face> <x> <y> <bits> [number of the piece]   A face of -1: the whole globe at once. `middle` for the number: only the middle half of the window, as wide as high, is the piece's own.
// Reads and writes only fields of a World, no data of the game, so any VM can do it. With a number: only cells where the field `piece` holds it are the piece's own.
// Prints a sum for each field it made, over its own cells in their order: two machines did the same if the sums are the same.
// Each law is a program of its own, so that a change in one does not make the others run again.
#pragma once
#include <bit>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <sys/resource.h>
#include "piece.hpp"
namespace cw {
inline int run_piece(int argc, char** argv, void (*law)(Piece&, const Facts&)) try {
  if (argc < 8 || argc > 9) return fprintf(stderr, "usage: %s <data> <planet> <level> <face> <x> <y> <bits> [piece]\n", argv[0]), 2;
  int planet = 0; while (planet < PLANETS && std::string(argv[2]) != NAME[planet]) planet++; if (planet == PLANETS) throw std::runtime_error(std::string("no planet ") + argv[2]);
  const auto start = std::chrono::steady_clock::now(); Piece p(argv[1], Planet(planet), atoi(argv[3]), {atoi(argv[4]), atoll(argv[5]), atoll(argv[6])}, atoi(argv[7]));
  if (argc == 9 && std::string(argv[8]) == "middle") p.keep_middle();
  else if (argc == 9) { const Floats& own = p.in("piece"); const float me = float(atof(argv[8])); for (size_t i = 0; i < own.size(); i++) if (p.part[i] != NOTHING) p.part[i] = own[i] == me ? MINE : LOOK; }
  law(p, facts(Planet(planet)));
  for (const auto& name : p.outputs()) { const Floats& f = p.in(name); uint64_t sum = 0; int64_t bad = 0, first = 0; for (size_t i = 0; i < f.size(); i++) if (p.part[i] == MINE) sum = mix(sum ^ std::bit_cast<uint32_t>(f[i])) + 0x9e3779b97f4a7c15ull, first = bad || std::isfinite(f[i]) ? first : int64_t(i), bad += !std::isfinite(f[i]);
    if (bad) throw std::runtime_error(name + ": " + std::to_string(bad) + " cells are not numbers, the first at " + std::to_string(first % p.side) + ", " + std::to_string(first / p.side) + " of the window. Nothing is written");
    printf("sum %s %016llx\n", name.c_str(), (unsigned long long)sum); }
  p.keep(); struct rusage r; getrusage(RUSAGE_SELF, &r);
  return printf("%.0f s, %.0f CPU seconds, %.1f GB\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(), double(r.ru_utime.tv_sec + r.ru_stime.tv_sec), double(r.ru_maxrss) / 1e6), 0;
} catch (const std::exception& e) { return fprintf(stderr, "%s\n", e.what()), 1; }
}  // namespace cw
