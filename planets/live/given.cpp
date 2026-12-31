// What today's game gives the laws to start from, as four fields of a World: given <data> <level> <places>
// live_ground: the live land round the places as a player finds it, with its volcanoes, the beds of its rivers and lakes, mean of four looks into a cell. held: how far it counts, 1 at a place, 0 from 9 km beyond it, soft between; the crust has lifted its land to meet each place. All four are 0 everywhere else and take no room there.
// old_way: the courses of today's rivers that places live from, 1 to 8 the next cell, one more than in drains_to. The river law cuts them into the new land. old_bed: how high they lie on kept ground, m.
// places: lines of x y z in the game's metres and how far around it, see places.py. Needs the game's maps, named as in its settings. No law after this one does; world/law_start.cpp joins the two lands.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <vector>
#include <omp.h>
#include "core.h"
#include "frame.hpp"
#include "terrain.hpp"
namespace peri { using namespace std; }
#include "simd.hpp"
#include "ranges.hpp"
#include "erosion.hpp"
#include "craters.hpp"
#include "dunes.hpp"
#include "../state/world.hpp"
using namespace cw; namespace game = peri::geo;
constexpr double R = 1e7, SEA = 7790, WHOLE = 4000, SOFT = 5000; constexpr int64_t BLOCK = 64; constexpr double AT_RIVER = 10'000; constexpr float LEAST = 5, HOLDS = 30;  // m; cells that are looked at together; m and m3/s: how far at most and how strong at least a river that a place lives from; m3/s, a weaker one is turned aside by land that rises
namespace trunks = game::hydro::trunks;
// Today's rivers as the game stores them: a gauge every 130 to 180 m, each with the way to the next one
// The ground that a player finds today, m over the sea; under water its bed
double today(const V3& at) {
  static thread_local auto frame = std::make_unique<peri::geo::Frame>(); const V3 p = unit(at) * 10.0178; frame->init(0, p.x, p.y, p.z);
  return frame->scalarHeight * 1e6 - SEA - std::max(-double(frame->bedOffset), frame->riverWet > 0.5 ? double(frame->riverDepth) : 0.0);
}
struct Rivers {
  struct Gauge { V3 at; float high, flow; int next, above; };  // above: the strongest gauge that runs into it, -1 at a spring
  std::vector<Gauge> all;
  Rivers() {
    const uint32_t* a = trunks::atlas.data; if (!a) return; constexpr int pitch = trunks::pitch, half = game::hydro::cells; const auto number = [&](unsigned k) { return int((k - a[0]) / trunks::words); }; all.resize(size_t(number(a[trunks::regions])));
#pragma omp parallel for schedule(dynamic, 64)
    for (int j = 0; j < trunks::regions; j++) for (unsigned k = a[j]; k < a[j + 1]; k += trunks::words) {
      int f = j / (pitch * pitch), x = (j % pitch) * 256 + int(a[k] & 255) - half, y = (j / pitch % pitch) * 256 + int(a[k] >> 8 & 255) - half; const trunks::Gauge g(f, x, y, k);
      Gauge& mine = all[size_t(number(k))]; mine = {live::from_game(unit(V3{g.p[0], g.p[1], g.p[2]})), float(g.h), float(g.flux), -1, -1}; const int way = int(a[k] >> 16 & 15); if (way >= 8) continue;
      x += trunks::dx[way], y += trunks::dy[way]; game::hydro::fold(f, x, y); if (const unsigned to = trunks::atlas.find(f, x, y, true)) mine.next = number(to);
    }
    for (int i = 0; i < int(all.size()); i++) if (const int to = all[size_t(i)].next; to >= 0) if (int& best = all[size_t(to)].above; best < 0 || all[size_t(i)].flow > all[size_t(best)].flow) best = i;
  }
  std::vector<int> course(int i) const {  // from where its strongest arm is a river to the sea or the lake where it ends
    std::vector<int> r; for (size_t k = 0; i >= 0 && k < all.size(); k++) r.push_back(i), i = all[size_t(i)].above; std::reverse(r.begin(), r.end()); if (r.empty()) return r;
    const float strong = std::min(float(HOLDS), all[size_t(r.back())].flow / 3); r.erase(r.begin(), std::ranges::find_if(r, [&](int k) { return all[size_t(k)].flow >= strong; }));
    for (int k = all[size_t(r.back())].next; k >= 0 && r.size() < 2 * all.size(); k = all[size_t(k)].next) r.push_back(k);
    return r;
  }
};
int main(int argc, char** argv) {
  if (argc != 4) return fprintf(stderr, "usage: given <data> <level> <places>\n"), 2;
  if (!peri::plates::pelagos().header) return fprintf(stderr, "PERI_CRUST is missing\n"), 1;
  const double begun = omp_get_wtime(); struct Place { V3 at; double wide; }; std::vector<Place> places;
  { FILE* p = fopen(argv[3], "r"); V3 q; double wide; while (p && fscanf(p, "%lf %lf %lf %lf", &q.x, &q.y, &q.z, &wide) == 4) places.push_back({unit(q), wide}); if (p) fclose(p); }
  if (places.empty()) return fprintf(stderr, "no places in %s\n", argv[3]), 1;
  World w(argv[1], PELAGOS, atoi(argv[2])); const Grid& g = w.grid; auto ground = w.field("live_ground"), held = w.field("held"); const int64_t many = g.n / BLOCK; double area = 0;
  const auto soft = [](double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); };
#pragma omp parallel for schedule(dynamic, 16) reduction(+ : area)
  for (int64_t b = 0; b < 6 * many * many; b++) {
    const Cell corner{int(b / many / many), b % many * BLOCK, b / many % many * BLOCK}; const auto at = [&](double x, double y) { return live::to_game(direction(corner.face, 2 * (double(corner.x) + x) / double(g.n) - 1, 2 * (double(corner.y) + y) / double(g.n) - 1)); };
    const V3 middle = at(BLOCK / 2, BLOCK / 2); double reach = 0; for (int k = 0; k < 4; k++) reach = std::max(reach, length(at(double(k & 1) * BLOCK, double(k >> 1) * BLOCK) - middle) * R); std::vector<Place> here; for (const Place& q : places) if (length(q.at - middle) * R < q.wide + WHOLE + SOFT + reach) here.push_back(q);
    if (!here.empty()) for (int64_t y = 0; y < BLOCK; y++) for (int64_t x = 0; x < BLOCK; x++) {
      const V3 d = at(double(x) + .5, double(y) + .5); double open = 1; for (const Place& q : here) open = std::min(open, soft((length(d - q.at) * R - q.wide - WHOLE) / SOFT)); if (open >= 1) continue;
      const int64_t i = g.index({corner.face, corner.x + x, corner.y + y}); double sum = 0; for (int q = 0; q < 4; q++) sum += today(at(double(x) + .25 + .5 * (q & 1), double(y) + .25 + .5 * (q >> 1)));
      ground[size_t(i)] = float(sum / 4), held[size_t(i)] = float(1 - open), area += g.area(i); }
  }
  // A place that stands at a river keeps it: the whole course of today's river goes along, as a way from cell to cell
  auto way = w.field("old_way"); auto bed = w.field("old_bed"); const Rivers rivers; int64_t cells = 0; std::vector<uint8_t> asked(rivers.all.size()); int courses = 0;
  for (const Place& q : places) {
    const V3 here = live::from_game(q.at); int best = -1; for (double far = 2000; best < 0 && far <= std::min(q.wide + WHOLE, AT_RIVER); far += 2000) for (size_t i = 0; i < rivers.all.size(); i++) if (length(rivers.all[i].at - here) * R < far && rivers.all[i].flow >= LEAST && (best < 0 || rivers.all[i].flow > rivers.all[size_t(best)].flow)) best = int(i);  // the strongest close by, or else further out on ground that stays
    if (best < 0 || asked[size_t(best)]) continue;
    const std::vector<int> course = rivers.course(best); std::vector<std::pair<int64_t, float>> line; std::map<int64_t, size_t> seen;
    for (size_t k = 0; k < course.size(); k++) {
      const auto &a = rivers.all[size_t(course[k])], &b = rivers.all[size_t(course[std::min(k + 1, course.size() - 1)])]; asked[size_t(course[k])] = 1; const int parts = 1 + int(length(b.at - a.at) * 4 * double(g.n));
      for (int s = 0; s < parts; s++) { const double t = double(s) / parts; const FacePoint p = locate(unit(a.at + (b.at - a.at) * t)); const auto on = [&](double v) { return std::clamp(int64_t((v + 1) / 2 * double(g.n)), int64_t(0), g.n - 1); }; const int64_t c = g.index({p.face, on(p.a), on(p.b)}); const float high = float(a.high + (b.high - a.high) * t);
        if (const auto old = seen.find(c); old != seen.end()) { while (line.size() > old->second + 1) seen.erase(line.back().first), line.pop_back(); line.back().second = std::min(line.back().second, high); } else seen[c] = line.size(), line.push_back({c, high}); }  // no loops
    }
    const auto& at_place = rivers.all[size_t(best)]; courses++; printf("  river of %.0f m3/s at %.0f m, %.1f km from a place at %.3f %.3f %.3f: %zu cells\n", at_place.flow, at_place.high, length(at_place.at - here) * R / 1000, here.x, here.y, here.z, line.size());
    for (size_t k = 0; k < line.size(); k++) {
      const int64_t c = line[k].first; if (float& low = bed[size_t(c)]; held[size_t(c)] > 0) low = low == 0 || line[k].second < low ? line[k].second == 0 ? 0.01f : line[k].second : low;
      if (way[size_t(c)] > 0) break;  // from here on another place has asked for it
      cells++; if (k + 1 < line.size()) for (int d = 0; d < 8; d++) if (g.neighbour(c, d) == line[k + 1].first) way[size_t(c)] = float(d + 1);
    }
  }
  printf("old rivers: %zu gauges, %d courses, %lld cells\n", rivers.all.size(), courses, static_cast<long long>(cells));
  printf("given: %.2f million km2 round %zu places, %.0f s\n", area / 1e12, places.size(), omp_get_wtime() - begun);
}
