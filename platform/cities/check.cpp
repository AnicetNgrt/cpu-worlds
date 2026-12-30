// Reads exported objects back with the engine's own reader and checks what the engine relies on. Usage: check FOLDER/places.json
// Every surface closed: each edge is used as often in one direction as in the other. Every body turned outward: positive volume. Normals on the side of their triangle.
// Patterns keep the material's mean colour. Windows, rooms and other colours of copies point to something that is there.
#include "extras.hpp"
#include <algorithm>
#include <chrono>
#include <numeric>
#include <unordered_map>
using namespace cw;
int main(int argc, char** arg) try {
  if (argc != 2) return fprintf(stderr, "usage: check FOLDER/places.json\n"), 2;
  Scene s = read_scene(arg[1]); int bad = 0; const std::string path = arg[1], folder = path.substr(0, path.find_last_of('/') + 1), text = read_file(path); const Json list = Json::parse(text); size_t rooms = 0;
  if (list.has("rooms")) { s.names.push_back(list["rooms"].text); s.objects.push_back(read_glb(folder + s.names.back())); rooms = read_extras(folder + s.names.back(), s.objects.back()).rooms.size(); if (s.objects.back().parts.size() != rooms) bad++, printf("rooms: %zu listed, %zu there\n", rooms, s.objects.back().parts.size()); }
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
    // Extras. The mean of a pattern over some square metres against the material's colour, as a share of it.
    const Extras e = read_extras(folder + s.names[o], q); size_t lost = 0, windows = 0, painted = 0, patterns = 0; double off = 0, ns = 0; if (e.part.size() != q.parts.size()) lost++;
    for (auto& p : e.part) { if (p.window >= 0) windows++, lost += size_t(p.window) >= e.window.size(); if (!p.colours.empty()) painted++; for (int c : p.colours) lost += c < 0 || size_t(c) >= q.materials.size(); } for (auto& w : e.window) lost += w.room >= rooms || !w.changes || w.changes > 6;
    for (size_t i = 0; i < e.material.size(); i++) if (e.material[i].first && patterns++ % (e.material.size() / 40 + 1) == 0) { const F3 b = q.materials[i].base; const float mean[3] = {b.x, b.y, b.z}; const auto& p = e.material[i].second; double sum[3] = {}; constexpr int N = 40000; const auto from = std::chrono::steady_clock::now();
        for (int k = 0; k < N; k++) { const auto c = pattern::look(p, mean, float(std::fmod(k * 0.7548776662, 1) * 60), float(std::fmod(k * 0.5698402910, 1) * 60), .002f); for (int j = 0; j < 3; j++) sum[j] += c.colour[j]; } ns = std::max(ns, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - from).count() / N); for (int j = 0; j < 3; j++) off = std::max(off, std::fabs(sum[j] / N / std::max(mean[j], .02f) - 1)); }
    const bool fails = open || inward || against || mirrored || lost || off > .05; bad += fails;
    printf("%s: %s. %zu triangles, %zu bodies, %zu open edges in %zu meshes, %zu bodies inside out, %zu normals on the wrong side, %zu mirrored parts, %zu slivers, %zu lamps (%zu spots, %.0f lumens), %zu shining of %zu materials, %zu patterns (mean off by at most %.1f%%, at most %.0f ns a look), %zu copies in other colours, %zu windows, %zu wrong links\n", s.names[o].c_str(), fails ? "FAILS" : "good", triangles, bodies, open, meshes_open, inward, against, mirrored, thin, q.lamps.size(), spots, lumens, shining, q.materials.size(), patterns, off * 100, ns, painted, windows, lost);
  }
  return bad ? 1 : 0;
} catch (const std::exception& e) { fprintf(stderr, "%s\n", e.what()); return 1; }
