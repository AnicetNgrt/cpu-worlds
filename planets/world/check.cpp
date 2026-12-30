// Checks the piece: two windows give the same bytes where they overlap, also over an edge of the cube and at its corner, neighbours agree with the globe, and what is written comes back. world_check <empty folder>
#include <cstdio>
#include "piece.hpp"
using namespace cw;
int main(int argc, char** argv) {
  if (argc != 2) return fprintf(stderr, "usage: world_check <empty folder>\n"), 2;
  { World w(argv[1], PELAGOS, 1); auto h = w.field("ground"), r = w.field("rock"); for (int64_t i = 0; i < w.grid.cells; i++) { const V3 d = w.grid.middle(i); h[size_t(i)] = float(3000 * std::sin(9 * d.x + 4 * d.y) * std::cos(7 * d.z)), r[size_t(i)] = float(i % 7); } }
  int64_t bad = 0, shared = 0, none = 0, lost = 0; const int64_t n = 256 << 3;
  const Cell corners[][2] = {{{0, 300, 700}, {0, 500, 900}}, {{0, -200, 600}, {0, -100, 500}}, {{4, n - 200, n - 150}, {4, n - 300, n - 260}}, {{2, 900, -256}, {2, 1000, -100}}};
  for (auto& c : corners) {
    Piece a(argv[1], PELAGOS, 3, c[0], 9), b(argv[1], PELAGOS, 3, c[1], 9); std::map<int64_t, int64_t> where; for (int64_t i = 0; i < a.cells; i++) if (a.at(i) >= 0) where[a.at(i)] = i;
    for (const char* name : {"ground", "rock"}) { const Floats &p = a.in(name), &q = b.in(name); for (int64_t i = 0; i < b.cells; i++) { none += b.at(i) < 0; if (auto o = where.find(b.at(i)); b.at(i) >= 0 && o != where.end()) shared++, bad += p[size_t(o->second)] != q[size_t(i)]; } }
    for (int64_t i = 0; i < a.cells; i++) if (a.at(i) >= 0) { int64_t to[8]; a.near(i, to); for (int k = 0; k < 8; k++) if (to[k] >= 0) { bool found = false; for (int j = 0; j < 8; j++) found |= a.grid.neighbour(a.at(i), j) == a.at(to[k]); lost += !found; } }
  }
  Piece p(argv[1], PELAGOS, 3, {1, 0, 0}, 8); auto& g = p.out("ground"); for (float& v : g) v += 1; for (int64_t i = 0; i < p.cells; i += 2) p.part[size_t(i)] = STRIP;
  const Floats want = g; p.keep(); World w(argv[1], PELAGOS, 3); auto f = w.field("ground"); int64_t wrong = 0; for (int64_t i = 0; i < p.cells; i++) wrong += f[size_t(p.at(i))] != (i % 2 ? want[size_t(i)] : 0);
  printf("%lld shared cells, %lld differ. %lld cells round a corner of the cube. %lld neighbours that the globe does not know. %lld cells came back wrong\n", (long long)shared, (long long)bad, (long long)none, (long long)lost, (long long)wrong);
  for (int k = 0; k < 5; k++) { const Facts& q = facts(Planet(k)); printf("%s: air %.2f kg/m3; rains %d, blows %d, shell %d, scarred %d, erupts %d\n", NAME[k], q.air(), q.rains(), q.blows(), q.shell(), q.scarred(), q.erupts()); }
  return bad || lost || wrong || !none || !shared;
}
