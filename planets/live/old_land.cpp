// What the law of rock (simulate/bedrock.cpp) keeps of today's Pelagos: live_old_land <places.txt> <data>   Needs the game's maps, named as in its settings.
// Writes into <data>/pelagos: plates.txt (middle and turn), places.txt (middle, m around it, the height that the crust has to meet: the fifth number of the line, or without one the mean of the ground 1 to 7 km around), and at level 4 the fields old_coast (m to the coast, below 0 in the sea), old_land (the same without small islands and inner seas) and old_high (m, the land over some 70 km). All in the frame whose z is the axis the world turns round.
#include <fstream>
#include <sstream>
#include "today.hpp"
#include "plates.hpp"
#include <queue>
using namespace cw; using namespace cw::live;
constexpr double R = RADIUS[PELAGOS], SMALL = 5e10, INNER = 2.5e12;  // m2: islands smaller than this go, except those with a place on them, and seas inside the land; the law makes its own
int main(int argc, char** argv) {
  if (argc != 3) return fprintf(stderr, "usage: live_old_land <places.txt> <data>\n"), 2;
  World w(argv[2], PELAGOS, 4); const Grid& g = w.grid; const std::string to = std::string(argv[2]) + "/pelagos/"; const size_t all = size_t(g.cells); auto coast = w.field("old_coast"), land = w.field("old_land"), high = w.field("old_high");
  { std::ofstream f(to + "plates.txt"); f.precision(17); for (const Plate& p : plates()) { const V3 m = from_game(p.middle), t = from_game(p.turn); f << m.x << ' ' << m.y << ' ' << m.z << ' ' << t.x << ' ' << t.y << ' ' << t.z << '\n'; } }
  std::vector<V3> places; { std::ifstream f(argv[1]); std::ofstream o(to + "places.txt"); o.precision(12); std::string line; while (std::getline(f, line)) { std::istringstream l(line); double x, y, z, wide, high; if (!(l >> x >> y >> z >> wide) || wide > 1e5) continue;  // land that was made anew and is made again
      const V3 m = from_game(unit({x, y, z})), e = Grid::east(m), q = Grid::north(m); if (!(l >> high)) { high = 0; for (int k = 0; k < 24; k++) { const double a = M_PI / 4 * k, far = (wide + 1e3 + 3e3 * (k / 8)) / R; high += today(to_game(unit(m + e * (far * std::cos(a)) + q * (far * std::sin(a))))) / 24; } }
      places.push_back(m), o << m.x << ' ' << m.y << ' ' << m.z << ' ' << wide << ' ' << high << '\n'; } }
  if (places.size() < 100) return fprintf(stderr, "too few places\n"), 1;
  std::vector<float> now(all);
#pragma omp parallel for schedule(dynamic, 1024)
  for (size_t p = 0; p < all; p++) now[p] = float(today(to_game(g.middle(int64_t(p)))));
  std::vector<char> sea(all); std::vector<int64_t> list; auto spread = [&](auto may) { for (size_t n = 0; n < list.size(); n++) for (int k = 0; k < 8; k++) may(size_t(g.neighbour(list[n], k))); };
  for (size_t p = 0; p < all; p++) if (now[p] < -1000) sea[p] = 1, list.push_back(int64_t(p));
  spread([&](size_t q) { if (!sea[q] && now[q] < 0) sea[q] = 1, list.push_back(int64_t(q)); });  // hollows on land are left for the rivers
  std::vector<char> seen = sea, home(all); auto cell = [&](V3 m) { const FacePoint f = locate(m); auto i = [&](double a) { return std::clamp<int64_t>(int64_t((a + 1) * .5 * double(g.n)), 0, g.n - 1); }; return size_t(g.index({f.face, i(f.a), i(f.b)})); }; for (V3 m : places) home[cell(m)] = 1;
  using Next = std::pair<float, int64_t>; constexpr float FAR = 3e5; std::vector<float> away(all, FAR); std::vector<int64_t> from(all, -1); std::priority_queue<Next, std::vector<Next>, std::greater<>> next;
  auto shore = [&](std::span<float> to) { std::fill(away.begin(), away.end(), FAR);
  for (size_t p = 0; p < all; p++) for (int k = 0; k < 8; k++) if (sea[size_t(g.neighbour(int64_t(p), k))] != sea[p]) { away[p] = 0, from[p] = int64_t(p), next.push({0, int64_t(p)}); break; }
  while (!next.empty()) { const auto [f, p] = next.top(); next.pop(); if (f > away[size_t(p)]) continue; for (int k = 0; k < 8; k++) { const size_t q = size_t(g.neighbour(p, k)); const float far = float(length(g.middle(int64_t(q)) - g.middle(from[size_t(p)])) * R); if (far < away[q] - 1) away[q] = far, from[q] = from[size_t(p)], next.push({far, int64_t(q)}); } }
    for (size_t p = 0; p < all; p++) to[p] = sea[p] ? -away[p] : away[p]; };
  shore(coast); int gone = 0, filled = 0; for (size_t p = 0; p < all; p++) if (!seen[p]) { list = {int64_t(p)}, seen[p] = 1; spread([&](size_t q) { if (!seen[q]) seen[q] = 1, list.push_back(int64_t(q)); }); double area = 0; bool stays = false; for (int64_t q : list) area += g.area(q), stays |= home[size_t(q)]; if (area < SMALL && !stays) { gone++; for (int64_t q : list) sea[size_t(q)] = 1; } }
  std::fill(seen.begin(), seen.end(), 0); for (size_t p = 0; p < all; p++) if (sea[p] && !seen[p]) { list = {int64_t(p)}, seen[p] = 1; spread([&](size_t q) { if (sea[q] && !seen[q]) seen[q] = 1, list.push_back(int64_t(q)); }); double area = 0; for (int64_t q : list) area += g.area(q); if (area < INNER) { filled++; for (int64_t q : list) sea[size_t(q)] = 0; } }
  shore(land);
  for (size_t p = 0; p < all; p++) now[p] = sea[p] ? 0 : std::max(0.f, now[p]);
  // The bell of 55 km, on the cells themselves
  std::vector<float> b(all); for (int r = 0; r < 420; r++) {
#pragma omp parallel for
    for (size_t p = 0; p < all; p++) { double s = 4 * now[p]; for (int k = 0; k < 8; k++) s += now[size_t(g.neighbour(int64_t(p), k))] * (k % 2 ? 1 : 2); b[p] = float(s / 16); }
    now.swap(b); }
  // The broad ground falls to the sea from everywhere: only a cause may make a hollow, and those come later.
  std::fill(seen.begin(), seen.end(), 0); for (size_t p = 0; p < all; p++) if (sea[p]) seen[p] = 1, next.push({now[p], int64_t(p)});
  while (!next.empty()) { const int64_t p = next.top().second; next.pop(); for (int k = 0; k < 8; k++) if (const size_t q = size_t(g.neighbour(p, k)); !seen[q]) seen[q] = 1, now[q] = std::max(now[q], now[size_t(p)] + float(1.5e-4 * R * length(g.middle(p) - g.middle(int64_t(q))))), next.push({now[q], int64_t(q)}); }
  for (size_t p = 0; p < all; p++) high[p] = std::round(now[p]), coast[p] = 32 * std::round(coast[p] / 32), land[p] = 32 * std::round(land[p] / 32);  // every VM gets these fields: rounded, they pack to a quarter
  printf("%zu places, %d small islands left out, %d inner seas filled\n", places.size(), gone, filled);
}
