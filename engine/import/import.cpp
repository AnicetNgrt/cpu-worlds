// Reads a placement list and its .glb objects, checks them against contracts/scene.md and prints what is inside.
// Usage: import PLACES.json. Exit code 1 and one line per problem if something does not fit.
#include "../shared/scene.hpp"
using namespace cw;
int main(int argc, char** argv) try {
  if (argc != 2) return fprintf(stderr, "usage: import PLACES.json\n"), 2;
  Scene s = read_scene(argv[1]); int bad = 0; auto wrong = [&](const std::string& name, const char* why, size_t n) { if (n) { printf("%s: %zu %s\n", name.c_str(), n, why); bad = 1; } };
  for (size_t i = 0; i < s.objects.size(); i++) {
    const Object& o = s.objects[i]; const std::string& name = s.names[i]; size_t triangles = 0, drawn = 0, flat = 0, shiny = 0; double lumens = 0; F3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
    for (auto& m : o.meshes) { triangles += m.index.size() / 3; for (size_t t = 0; t + 2 < m.index.size(); t += 3) { F3 n = cross(m.at[m.index[t + 1]] - m.at[m.index[t]], m.at[m.index[t + 2]] - m.at[m.index[t]]); flat += !(dot(n, n) > 0); } }
    for (auto& p : o.parts) { drawn += o.meshes[p.mesh].index.size() / 3; for (F3 v : o.meshes[p.mesh].at) { F3 w = F3{dot(p.row[0], v), dot(p.row[1], v), dot(p.row[2], v)} + p.move; lo = {std::min(lo.x, w.x), std::min(lo.y, w.y), std::min(lo.z, w.z)}; hi = {std::max(hi.x, w.x), std::max(hi.y, w.y), std::max(hi.z, w.z)}; } }
    for (auto& m : o.materials) shiny += m.base.x > 1 || m.base.y > 1 || m.base.z > 1 || m.rough < 0 || m.rough > 1;
    for (auto& l : o.lamps) lumens += l.lumens;
    printf("%s: %zu meshes, %zu triangles stored, %zu drawn by %zu parts, %zu materials, %zu lamps with %.0f lumens, %.1f x %.1f x %.1f m\n", name.c_str(), o.meshes.size(), triangles, drawn, o.parts.size(), o.materials.size(), o.lamps.size(), lumens, hi.x - lo.x, hi.y - lo.y, hi.z - lo.z);
    wrong(name, "triangles have no area", flat); wrong(name, "materials are out of range", shiny); wrong(name, "is empty", o.parts.empty()); wrong(name, "coordinates are over 20 km from the origin; split it into more objects", std::max({hi.x, hi.y, hi.z, -lo.x, -lo.y, -lo.z}) > 20000);
  }
  for (auto& p : s.places) { double n = 0; for (double q : p.rot) n += q * q; wrong(p.id, "rotation is not of length 1", std::fabs(n - 1) > 1e-6); }
  printf("%zu placements of %zu objects\n", s.places.size(), s.objects.size());
  return bad;
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
