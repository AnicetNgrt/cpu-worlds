// The long lines of Glacia for the live game (PERI_GLACIA_LINES): where cracks worked, they left ridges and dirty bands.
// glacia_lines <lines of the simulation> <new file>
// The planet is an octahedron folded open into n x n cells, as in PERI_GLACIA. A cell holds its two longest lines, each in one word: where the line
// comes in and where it leaves (64 places on each side of the cell, so it meets itself in the next cell), its width, dirt and height.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <vector>
#include "../state/world.hpp"
using namespace cw;
namespace {
constexpr int N = 2048, WIDE = N + 2;
struct Piece { float a[3], b[3], crack, reach, height, width, dirt; };
struct Spot { int i, j; double x, y; };
struct Mark { uint32_t cell; float reach; uint32_t crack, word; };
Spot spot(V3 p) {  // the game turns around y, the simulation around z
  const double k = 1 / (std::abs(p.x) + std::abs(p.y) + std::abs(p.z)); double u = p.x * k, v = p.y * k;
  if (p.z < 0) { const double w = u; u = std::copysign(1 - std::abs(v), w); v = std::copysign(1 - std::abs(w), v); }
  const double x = (u + 1) * N / 2, y = (v + 1) * N / 2; const int i = std::clamp(int(x), 0, N - 1), j = std::clamp(int(y), 0, N - 1);
  return {i, j, x - i, y - j};
}
uint32_t border(const Spot& s) {  // sides 0 to 3: low y, high x, high y, low x
  const double gap[] = {s.y, 1 - s.x, 1 - s.y, s.x}; const int side = int(std::min_element(gap, gap + 4) - gap);
  return uint32_t(side << 6 | std::clamp(int((side % 2 ? s.y : s.x) * 64), 0, 63));
}
}  // namespace
int main(int argc, char** argv) {
  if (argc != 3) return fprintf(stderr, "usage: glacia_lines <lines of the simulation> <new file>\n"), 2;
  std::ifstream in(argv[1], std::ios::binary | std::ios::ate); std::vector<Piece> pieces(size_t(in ? int64_t(in.tellg()) : 0) / sizeof(Piece)); in.seekg(0);
  if (pieces.empty() || !in.read(reinterpret_cast<char*>(pieces.data()), std::streamsize(pieces.size() * sizeof(Piece)))) return fprintf(stderr, "no lines in %s\n", argv[1]), 1;
  std::vector<Mark> marks; int64_t enter = -1; float crack = -1; V3 last{};
  // A tip that no tide pulls straight any more curls up on the spot. Real ones join a neighbour there, so the curl is cut off.
  constexpr size_t RUN = 25; std::vector<char> curls(pieces.size()); std::vector<float> fade(pieces.size());  // 100 km
  auto joined = [&](size_t k) { const Piece &p = pieces[k - 1], &q = pieces[k]; return p.crack == q.crack && length(V3{q.a[0] - p.b[0], q.a[1] - p.b[1], q.a[2] - p.b[2]}) < 1e-6; };
  for (size_t k = 0; k + RUN <= pieces.size(); k++) {
    const Piece &p = pieces[k], &q = pieces[k + RUN - 1]; if (p.crack != q.crack) continue;
    double way = 0; for (size_t m = k; m < k + RUN; m++) way += length(V3{pieces[m].b[0] - pieces[m].a[0], pieces[m].b[1] - pieces[m].a[1], pieces[m].b[2] - pieces[m].a[2]});
    if (length(V3{q.b[0] - p.a[0], q.b[1] - p.a[1], q.b[2] - p.a[2]}) < 0.7 * way) std::fill_n(curls.begin() + int64_t(k), RUN, 1);
  }
  for (size_t from = 0, to; from < pieces.size(); from = to) {  // what is left runs out thin over 100 km at both ends
    for (to = from + 1; to < pieces.size() && curls[to] == curls[from] && joined(to); to++) {}
    if (!curls[from] && to - from >= RUN) for (size_t k = from; k < to; k++) fade[k] = std::min(1.f, float(std::min(k - from, to - 1 - k) + 1) / RUN);
  }
  for (const Piece& p : pieces) {
    const float thin = fade[size_t(&p - pieces.data())]; if (!thin) { enter = -1; continue; }
    const V3 a{p.a[0], p.a[1], p.a[2]}, b{p.b[0], p.b[1], p.b[2]}; if (p.crack != crack || length(a - last) > 1e-6) enter = -1;
    crack = p.crack; last = b;
    auto at = [&](double t) { return spot(a + (b - a) * t); };
    const auto level = [](double x, double top) { return uint32_t(std::clamp(std::lround(x), 0l, std::lround(top))); };
    const float dirt = std::max(p.dirt, std::min(1.f, p.height / 80) * std::min(1.f, p.reach / 1.5e6f));  // the wind keeps a ridge bare as long as it stands, and its brine shows
    const uint32_t looks = level(std::sqrt(2 * std::max(p.width * thin - 100, 0.f)), 255) << 16 | level(dirt * thin * 15, 15) << 24 | level(p.height * thin / 10, 15) << 28;
    double t = 0; Spot here = at(0);
    for (int s = 1; s <= 32; s++) {
      const double to = s / 32.0; Spot next = at(to); if (next.i == here.i && next.j == here.j) { t = to; continue; }
      double lo = t, hi = to; for (int k = 0; k < 40; k++) { const double m = (lo + hi) / 2; const Spot q = at(m); (q.i == here.i && q.j == here.j ? lo : hi) = m; }
      const uint32_t out = border(at(lo)); if (enter >= 0 && uint32_t(enter) != out) marks.push_back({uint32_t(here.j * N + here.i), p.reach, uint32_t(p.crack), uint32_t(enter) | out << 8 | looks});
      here = at(hi); enter = border(here); t = hi; if (next.i != here.i || next.j != here.j) s--;  // it cut a corner: once more from there
    }
  }
  std::sort(marks.begin(), marks.end(), [](const Mark& a, const Mark& b) { return a.cell != b.cell ? a.cell < b.cell : a.reach != b.reach ? a.reach > b.reach : a.crack != b.crack ? a.crack < b.crack : a.word < b.word; });
  std::vector<uint32_t> map(32 + size_t(WIDE) * WIDE * 2); size_t kept = 0, cells = 0;
  for (size_t k = 0; k < marks.size(); k++) {
    const size_t c = marks[k].cell; uint32_t* to = &map[32 + 2 * ((c / N + 1) * WIDE + c % N + 1)]; const int slot = !to[0] ? 0 : !to[1] ? 1 : -1;
    if (slot >= 0) to[slot] = marks[k].word, kept++, cells += !slot;
  }
  for (int k = 0; k < WIDE; k++) for (auto [i, j] : {std::pair{0, k}, {WIDE - 1, k}, {k, 0}, {k, WIDE - 1}}) {  // the outer rows repeat the cells across the fold, turned half round
    int a = i - 1, b = j - 1; if (a < 0 || a >= N) a = a < 0 ? 0 : N - 1, b = N - 1 - b; if (b < 0 || b >= N) b = b < 0 ? 0 : N - 1, a = N - 1 - a;
    if (a < 0 || a >= N || b < 0 || b >= N) continue;
    for (int s = 0; s < 2; s++) if (uint32_t w = map[32 + 2 * (size_t(b + 1) * WIDE + a + 1) + s]) { auto turn = [](uint32_t p) { return (p ^ 128) >> 6 << 6 | (63 - (p & 63)); }; map[32 + 2 * (size_t(j) * WIDE + i) + s] = (w & 0xffff0000) | turn(w & 255) | turn(w >> 8 & 255) << 8; }
  }
  uint32_t sum = 0x811c9dc5; for (size_t k = 32; k < map.size(); k++) sum = (sum ^ map[k]) * 0x01000193;
  const uint32_t head[] = {0x4e494c47, 1, uint32_t(N), uint32_t(WIDE), uint32_t(map.size()), sum}; std::copy(std::begin(head), std::end(head), map.begin());
  std::ofstream out(argv[2], std::ios::binary); if (!out.write(reinterpret_cast<const char*>(map.data()), std::streamsize(map.size() * 4))) return perror(argv[2]), 1;
  printf("%zu pieces, %zu crossings of a cell, %zu kept, lines in %.0f%% of the cells\n", pieces.size(), marks.size(), kept, 100.0 * double(cells) / N / N);
}
