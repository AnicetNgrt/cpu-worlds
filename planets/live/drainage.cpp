// The live game's ready-made river pages (PERI_DRAINAGE_ARCHIVE), solved again with the game's own solver after its ground or rivers changed.
// 1. With the old PERI_CRUST, PERI_RIVERS and so on:  live_drainage <archive> <again>
// 2. With the new ones:                               live_drainage <archive> <new archive> <again>
// PERI_DRAINAGE_ARCHIVE is empty both times. A page that comes out as in `again` lies on land that did not change: it keeps its old
// bits, also where the archive was made by an older solver.
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>
#include "core.h"
#include "terrain.hpp"
int main(int argc, char** argv) {
  using namespace peri::geo::hydro; namespace store = drainageStorage; if (argc < 3 || drainageArchive.header) return 2;
  auto read = [](const char* name) { std::ifstream in(name, std::ios::binary); return std::vector<char>((std::istreambuf_iterator<char>(in)), {}); };
  const std::vector<char> old = read(argv[1]), again = argc > 3 ? read(argv[3]) : old;
  const auto& was = *reinterpret_cast<const store::Header*>(old.data()); if (old.size() < sizeof was || was.length() != old.size()) { fprintf(stderr, "not an archive\n"); return 1; }
  const auto* page = reinterpret_cast<const store::Entry*>(&was + 1); const auto* second = reinterpret_cast<const store::Entry*>(again.data() + sizeof was); const auto* kept = reinterpret_cast<const store::Record*>(page + was.tiles); const int64_t n = was.tiles; if (again.size() < was.start()) return 1; std::vector<std::vector<store::Record>> arcs(static_cast<size_t>(n));
  if (argc > 3 && was.revision != PERI_WATERSHED_REV) return fprintf(stderr, "solver changed, rebuild the archive without an old comparison\n"), 1;
  auto pick = [](uint32_t x) { int v = 0; for (int b = 0; b < 13; b++) v |= int(x >> 2 * b & 1) << b; return v - 4096; };
#pragma omp parallel for schedule(dynamic, 16)
  for (int64_t k = 0; k < n; k++) { const uint32_t c = page[k].key; const auto t = std::make_unique<Tile>(Key{int(c >> 26), pick(c), pick(c >> 1)}, true); for (const Arc& a : t->arcs) arcs[size_t(k)].push_back(store::Record::freeze(a)); }
  std::vector<store::Entry> list; std::vector<store::Record> all; int64_t same = 0;
  for (int64_t k = 0; k < n; k++) { auto& r = arcs[size_t(k)]; if (r.size() == second[k].count && store::check(r.data(), r.size() * sizeof r[0]) == second[k].crc) r.assign(kept + page[k].first, kept + page[k].first + page[k].count);
    const store::Entry e{page[k].key, uint32_t(all.size()), uint32_t(r.size()), store::check(r.data(), r.size() * sizeof r[0])}; same += e.count == page[k].count && e.crc == page[k].crc; list.push_back(e); all.insert(all.end(), r.begin(), r.end()); }
  auto now = store::Header::current(trunks::atlas.data); now.tiles = uint32_t(n), now.records = uint32_t(all.size()), now.directory = store::check(list.data(), list.size() * sizeof list[0]);
  std::ofstream out(argv[2], std::ios::binary); out.write(reinterpret_cast<const char*>(&now), sizeof now); out.write(reinterpret_cast<const char*>(list.data()), std::streamsize(list.size() * sizeof list[0])); out.write(reinterpret_cast<const char*>(all.data()), std::streamsize(all.size() * sizeof all[0]));
  printf("%lld pages, %lld the same to the bit, %zu arcs (before %u)\n", static_cast<long long>(n), static_cast<long long>(same), all.size(), was.records); return out.flush() ? 0 : 1;
}
