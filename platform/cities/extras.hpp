// The parts of contracts/scene.md that the engine's reader leaves out: patterns, copies in other colours, windows and rooms.
#pragma once
#include "../../contracts/pattern.hpp"
#include "../../contracts/room.hpp"
#include "../../engine/shared/scene.hpp"
#include <array>
#include <functional>
namespace cw {
struct Extras {
  std::vector<std::pair<bool, pattern::Pattern>> material;     // has it a pattern, and which
  std::vector<char> in_lamps;                                  // the light of this material is already in the lamp list
  std::vector<std::vector<std::array<float, 2>>> mesh;         // TEXCOORD_0 of each corner
  std::vector<std::vector<int>> first;                         // for each mesh, where each of its primitives ends, in triangles
  struct Part { int window = -1; std::vector<int> colours; }; std::vector<Part> part;      // in the order of read_glb: which window it is, and its own materials, one for each primitive
  std::vector<room::Window> window;
  struct Room { std::vector<std::pair<int, float>> lamp; size_t from = 0; float w, h, d; }; std::vector<Room> rooms;      // lamps as group and radius of the body; from: its first lamp in the file
};
inline Extras read_extras(const std::string& path, const Object& o) {
  const std::string s = read_file(path); uint32_t text; memcpy(&text, s.data() + 12, 4); const Json g = Json::parse(s.substr(20, text)); const char* bin = s.data() + 28 + text; Extras r;
  for (auto& m : g["materials"].list) { r.in_lamps.push_back(m["extras"].has("light_in_lamps")); const Json& p = m["extras"]["pattern"]; const F3 b = o.materials[r.material.size()].base; const float mean[3] = {b.x, b.y, b.z}; r.material.push_back({p.kind == Json::MAP, p.kind == Json::MAP ? pattern::read(p, mean) : pattern::Pattern{}}); }
  for (auto& m : g["meshes"].list) { auto& to = r.mesh.emplace_back(); for (auto& p : m["primitives"].list) { const Json& at = p["attributes"]; const size_t from = to.size(); to.resize(from + size_t(g["accessors"][size_t(at["POSITION"].number)]["count"].number)); if (at.has("TEXCOORD_0")) memcpy(&to[from], bin + size_t(g["bufferViews"][size_t(g["accessors"][size_t(at["TEXCOORD_0"].number)]["bufferView"].number)]["byteOffset"].number), (to.size() - from) * 8); } }
  for (auto& m : g["meshes"].list) { auto& to = r.first.emplace_back(); size_t t = 0; for (auto& p : m["primitives"].list) { t += size_t(g["accessors"][size_t(p["indices"].number)]["count"].number) / 3; to.push_back(int(t)); } }
  std::function<void(size_t)> walk = [&](size_t i) { const Json& n = g["nodes"][i]; if (n.has("mesh")) { auto& e = r.part.emplace_back(); e.window = int(n["extras"]["window"].num(-1)); for (auto& c : n["extras"]["materials"].list) e.colours.push_back(int(c.number)); } for (auto& c : n["children"].list) walk(size_t(c.number)); };
  for (auto& n : g["scenes"][0]["nodes"].list) walk(size_t(n.number)); const Json& e = g["extras"];
  if (e.has("windows")) { r.window.resize(size_t(e["windows"]["count"].number)); memcpy(r.window.data(), bin + size_t(g["bufferViews"][size_t(e["windows"]["bufferView"].number)]["byteOffset"].number), r.window.size() * sizeof(room::Window)); }
  size_t from = 0; for (auto& q : e["rooms"].list) { auto& to = r.rooms.emplace_back(); to.from = from; to.w = float(q["size"][0].number); to.h = float(q["size"][1].number); to.d = float(q["size"][2].number); for (auto& l : q["lamps"].list) to.lamp.push_back({int(l[0].number), float(l[1].number)}); from += to.lamp.size(); }
  return r;
}
}
