// Reads exported objects back with the engine's own reader and checks what the engine relies on. Usage: check FOLDER/places.json
// Every surface closed: each edge is used as often in one direction as in the other. Every body turned outward: positive volume. Normals on the side of their triangle.
#include "../../engine/shared/scene.hpp"
#include <algorithm>
#include <numeric>
#include <unordered_map>
using namespace cw;
int main(int argc, char** arg) try {
  if (argc != 2) return fprintf(stderr, "usage: check FOLDER/places.json\n"), 2;
  Scene s = read_scene(arg[1]); int bad = 0;
  for (size_t o = 0; o < s.objects.size(); o++) {
    size_t triangles = 0, open = 0, meshes_open = 0, inward = 0, bodies = 0, against = 0, mirrored = 0, thin = 0; const Object& q = s.objects[o];
    for (const Mesh& m : q.meshes) {
      std::map<std::array<float, 3>, uint32_t> known; std::vector<uint32_t> weld(m.at.size()); for (size_t i = 0; i < weld.size(); i++) weld[i] = known.insert({{m.at[i].x + 0.f, m.at[i].y + 0.f, m.at[i].z + 0.f}, uint32_t(known.size())}).first->second;
      std::unordered_map<uint64_t, int> edge; std::vector<uint32_t> group(known.size()); std::iota(group.begin(), group.end(), 0); auto root = [&](uint32_t i) { while (group[i] != i) i = group[i] = group[group[i]]; return i; };
      for (size_t t = 0; t + 2 < m.index.size(); t += 3, triangles++) {
        uint32_t v[3]; for (int c = 0; c < 3; c++) v[c] = weld[m.index[t + c]];
        for (int c = 0; c < 3; c++) { uint32_t a = v[c], b = v[(c + 1) % 3]; if (a < b) edge[uint64_t(a) << 32 | b]++; else edge[uint64_t(b) << 32 | a]--; group[root(a)] = root(b); }
        F3 n = cross(m.at[m.index[t + 1]] - m.at[m.index[t]], m.at[m.index[t + 2]] - m.at[m.index[t]]); if (dot(n, n) < 1e-20f) { thin++; continue; } n = unit(n); for (int c = 0; c < 3; c++) against += dot(n, m.normal[m.index[t + c]]) < 0;
      }
      std::map<uint32_t, double> volume; for (size_t t = 0; t + 2 < m.index.size(); t += 3) { const F3 &a = m.at[m.index[t]], &b = m.at[m.index[t + 1]], &c = m.at[m.index[t + 2]]; const F3& z = m.at[0]; auto w = [&](const F3& p) { return V3{double(p.x) - z.x, double(p.y) - z.y, double(p.z) - z.z}; }; volume[root(weld[m.index[t]])] += dot(w(a), cross(w(b), w(c))) / 6; }
      size_t here = 0; for (auto& [e, n] : edge) here += n != 0; open += here; meshes_open += here > 0; bodies += volume.size(); for (auto& [g, v] : volume) inward += v < 0;
    }
    for (const Part& p : q.parts) mirrored += dot(cross(p.row[0], p.row[1]), p.row[2]) <= 0;
    size_t spots = 0; double lumens = 0; for (const Lamp& l : q.lamps) spots += dot(l.aim, l.aim) > 0, lumens += l.lumens;
    size_t shining = 0; for (const Material& m : q.materials) shining += std::max({m.emit.x, m.emit.y, m.emit.z}) > 0;
    const bool fails = open || inward || against || mirrored; bad += fails;
    printf("%s: %s. %zu triangles, %zu bodies, %zu open edges in %zu meshes, %zu bodies inside out, %zu normals on the wrong side, %zu mirrored parts, %zu slivers, %zu lamps (%zu spots, %.0f lumens), %zu shining of %zu materials\n", s.names[o].c_str(), fails ? "FAILS" : "good", triangles, bodies, open, meshes_open, inward, against, mirrored, thin, q.lamps.size(), spots, lumens, shining, q.materials.size());
  }
  return bad ? 1 : 0;
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
