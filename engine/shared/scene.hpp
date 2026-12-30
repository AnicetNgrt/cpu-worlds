// Built things as they arrive: contracts/scene.md. One reader for .glb objects and for the placement list. Nothing here is specific to a method.
#pragma once
#include <cctype>
#include <cstdlib>
#include <map>
#include <memory>
#include "core.hpp"
namespace cw {
struct Material { F3 base{0.5f, 0.5f, 0.5f}; float rough = 0.8f, metal = 0; F3 emit{}; bool two_sided = false; };  // emit in cd/m2
struct Mesh { std::vector<F3> at, normal; std::vector<uint32_t> index; std::vector<uint16_t> material; };              // one material per triangle
struct Lamp { F3 at, color{1, 1, 1}; float lumens = 0; F3 aim{}; float cos_inner = 1, cos_outer = -1; };                // aim 0: every direction
struct Part { int mesh; F3 row[3]; F3 move; };                                                                        // rotation and scale, then move
struct Object { std::vector<Mesh> meshes; std::vector<Material> materials; std::vector<Part> parts; std::vector<Lamp> lamps; };
struct Placement { std::string id; int object, planet; V3 at; double rot[4]; float on_from, on_until; };              // hours when lamps are on
struct Scene { std::vector<std::string> names; std::vector<Object> objects; std::vector<Placement> places; };

// A small JSON reader: enough for glTF and our lists.
struct Json {
  enum Kind { NONE, NUMBER, TEXT, LIST, MAP } kind = NONE;
  double number = 0; std::string text; std::vector<Json> list; std::map<std::string, Json> map;
  bool has(const char* k) const { return map.count(k); }
  const Json& operator[](const char* k) const { static const Json none; auto i = map.find(k); return i == map.end() ? none : i->second; }
  const Json& operator[](size_t i) const { if (i >= list.size()) throw std::runtime_error("json: index"); return list[i]; }
  const Json& operator[](int i) const { return (*this)[size_t(i)]; }
  double num(double other) const { return kind == NUMBER ? number : other; }
  static Json parse(const std::string& s) { size_t i = 0; Json j = value(s, i, 0); space(s, i); if (i != s.size()) throw std::runtime_error("json: extra text"); return j; }
 private:
  static void space(const std::string& s, size_t& i) { while (i < s.size() && (isspace((unsigned char)s[i]) || !s[i])) i++; }
  static Json value(const std::string& s, size_t& i, int depth) {
    if (depth > 64) throw std::runtime_error("json: too deep");
    space(s, i); Json j; if (i >= s.size()) throw std::runtime_error("json: ends early");
    if (s[i] == '{' || s[i] == '[') {
      bool map = s[i] == '{'; char end = map ? '}' : ']'; j.kind = map ? MAP : LIST; i++; space(s, i);
      while (i < s.size() && s[i] != end) {
        if (map) { Json k = value(s, i, depth + 1); space(s, i); if (k.kind != TEXT || i >= s.size() || s[i++] != ':') throw std::runtime_error("json: key"); j.map[k.text] = value(s, i, depth + 1); }
        else j.list.push_back(value(s, i, depth + 1));
        space(s, i); if (i < s.size() && s[i] == ',') { i++; space(s, i); } else if (i >= s.size() || s[i] != end) throw std::runtime_error("json: comma");
      }
      if (i++ >= s.size()) throw std::runtime_error("json: ends early");
    } else if (s[i] == '"') {
      j.kind = TEXT; for (i++; i < s.size() && s[i] != '"'; i++) { if (s[i] == '\\' && ++i >= s.size()) break; j.text += s[i]; }
      if (i++ >= s.size()) throw std::runtime_error("json: ends early");
    } else if (s.compare(i, 4, "true") == 0) { j.kind = NUMBER; j.number = 1; i += 4; }
    else if (s.compare(i, 5, "false") == 0) { j.kind = NUMBER; i += 5; }
    else if (s.compare(i, 4, "null") == 0) i += 4;
    else { char* e; j.kind = NUMBER; j.number = strtod(s.c_str() + i, &e); size_t n = e - s.c_str(); if (n == i) throw std::runtime_error("json: value"); i = n; }
    return j;
  }
};
inline std::string read_file(const std::string& path) {
  FILE* f = fopen(path.c_str(), "rb"); if (!f) throw std::runtime_error("cannot read " + path);
  std::string s; char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f))) s.append(b, n); fclose(f); return s;
}
inline Object read_glb(const std::string& path) {
  std::string s = read_file(path); auto fail = [&](const char* why) { throw std::runtime_error(path + ": " + why); };
  auto u32 = [&](size_t i) { uint32_t v; if (i + 4 > s.size()) fail("short"); memcpy(&v, s.data() + i, 4); return v; };
  if (s.size() < 20 || s.compare(0, 4, "glTF") || u32(4) != 2) fail("not a glTF 2.0 binary");
  size_t text = u32(12); if (20 + text + 8 > s.size()) fail("short");
  Json g = Json::parse(s.substr(20, text)); size_t bin = 20 + text + 8;
  // An accessor as rows of `n` floats, or as indices.
  auto accessor = [&](int id, int n, auto put) {
    const Json &a = g["accessors"][id], &v = g["bufferViews"][size_t(a["bufferView"].num(-1))];
    int type = int(a["componentType"].num(0)), size = type == 5126 || type == 5125 ? 4 : type == 5123 ? 2 : 1;
    size_t count = size_t(a["count"].num(0)), start = bin + size_t(v["byteOffset"].num(0) + a["byteOffset"].num(0)), step = size_t(v["byteStride"].num(size * n));
    if (count && (start > s.size() || (count - 1) * step + size * n > s.size() - start)) fail("accessor outside the file");
    for (size_t i = 0; i < count; i++) put(s.data() + start + i * step, type);
  };
  Object o;
  for (auto& m : g["materials"].list) {
    Material q; auto& p = m["pbrMetallicRoughness"]; auto &c = p["baseColorFactor"], &e = m["emissiveFactor"];
    if (c.list.size() >= 3) q.base = {float(c[0].number), float(c[1].number), float(c[2].number)}; else q.base = {1, 1, 1};
    q.rough = float(p["roughnessFactor"].num(1)); q.metal = float(p["metallicFactor"].num(1)); q.two_sided = m["doubleSided"].num(0);
    float k = float(m["extensions"]["KHR_materials_emissive_strength"]["emissiveStrength"].num(1));
    if (e.list.size() == 3) q.emit = F3{float(e[0].number), float(e[1].number), float(e[2].number)} * k;
    o.materials.push_back(q);
  }
  if (o.materials.empty()) o.materials.push_back({});
  for (auto& m : g["meshes"].list) {
    Mesh q;
    for (auto& p : m["primitives"].list) {
      if (p["mode"].num(4) != 4) fail("only triangles, please");
      auto& at = p["attributes"]; uint32_t first = uint32_t(q.at.size()); if (!at.has("POSITION")) fail("a mesh without positions");
      auto row = [](std::vector<F3>& to) { return [&to](const char* b, int) { F3 v; memcpy(&v, b, 12); to.push_back(v); }; };
      accessor(int(at["POSITION"].number), 3, row(q.at)); if (at.has("NORMAL")) accessor(int(at["NORMAL"].number), 3, row(q.normal));
      size_t from = q.index.size();
      if (p.has("indices")) accessor(int(p["indices"].number), 1, [&](const char* b, int type) { uint32_t i = 0; memcpy(&i, b, type == 5125 ? 4 : type == 5123 ? 2 : 1); q.index.push_back(first + i); });
      else for (uint32_t i = first; i < q.at.size(); i++) q.index.push_back(i);
      for (size_t i = from; i < q.index.size(); i++) if (q.index[i] >= q.at.size()) fail("an index outside its mesh");
      size_t material = size_t(p["material"].num(0)); if (material >= o.materials.size()) fail("a missing material");
      q.material.resize(q.index.size() / 3, uint16_t(material));
      if (q.normal.size() < q.at.size()) {  // flat normals when the file has none
        q.normal.resize(q.at.size()); for (size_t i = from; i + 2 < q.index.size(); i += 3) { uint32_t* t = &q.index[i]; F3 n = unit(cross(q.at[t[1]] - q.at[t[0]], q.at[t[2]] - q.at[t[0]])); q.normal[t[0]] = q.normal[t[1]] = q.normal[t[2]] = n; }
      }
    }
    o.meshes.push_back(std::move(q));
  }
  struct At { V3 r[3], t; };
  auto apply = [](const At& a, V3 p) { return V3{dot(a.r[0], p), dot(a.r[1], p), dot(a.r[2], p)}; };
  std::function<void(size_t, const At&, int)> walk = [&](size_t id, const At& up, int depth) {
    if (depth > 64) fail("nodes too deep");
    const Json& n = g["nodes"][id]; At a{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 0, 0}};
    if (n.has("matrix")) { auto& m = n["matrix"]; for (int r = 0; r < 3; r++) a.r[r] = {m[r].number, m[4 + r].number, m[8 + r].number}; a.t = {m[12].number, m[13].number, m[14].number}; }
    else {
      auto &t = n["translation"], &q = n["rotation"], &k = n["scale"]; double x = 0, y = 0, z = 0, w = 1; V3 s{1, 1, 1};
      if (q.list.size() == 4) x = q[0].number, y = q[1].number, z = q[2].number, w = q[3].number;
      if (k.list.size() == 3) s = {k[0].number, k[1].number, k[2].number};
      if (t.list.size() == 3) a.t = {t[0].number, t[1].number, t[2].number};
      a.r[0] = {(1 - 2 * (y * y + z * z)) * s.x, 2 * (x * y - z * w) * s.y, 2 * (x * z + y * w) * s.z};
      a.r[1] = {2 * (x * y + z * w) * s.x, (1 - 2 * (x * x + z * z)) * s.y, 2 * (y * z - x * w) * s.z};
      a.r[2] = {2 * (x * z - y * w) * s.x, 2 * (y * z + x * w) * s.y, (1 - 2 * (x * x + y * y)) * s.z};
    }
    At b; V3 c[3] = {{a.r[0].x, a.r[1].x, a.r[2].x}, {a.r[0].y, a.r[1].y, a.r[2].y}, {a.r[0].z, a.r[1].z, a.r[2].z}};
    for (int r = 0; r < 3; r++) b.r[r] = {dot(up.r[r], c[0]), dot(up.r[r], c[1]), dot(up.r[r], c[2])};
    b.t = apply(up, a.t) + up.t;
    if (n.has("mesh")) { size_t m = size_t(n["mesh"].number); if (m >= o.meshes.size()) fail("a missing mesh"); o.parts.push_back({int(m), {narrow(b.r[0]), narrow(b.r[1]), narrow(b.r[2])}, narrow(b.t)}); }
    const Json& light = n["extensions"]["KHR_lights_punctual"];
    if (light.has("light")) {  // glTF lamps shine along -Z of their node, intensity in candela
      const Json& l = g["extensions"]["KHR_lights_punctual"]["lights"][size_t(light["light"].number)]; Lamp q; q.at = narrow(b.t); auto& c = l["color"];
      if (c.list.size() == 3) q.color = {float(c[0].number), float(c[1].number), float(c[2].number)};
      double share = 1; if (l["type"].text == "spot") { q.aim = unit(narrow(apply(b, {0, 0, -1}))); q.cos_inner = float(std::cos(l["spot"]["innerConeAngle"].num(0))); q.cos_outer = float(std::cos(l["spot"]["outerConeAngle"].num(0.7853981634))); share = (1 - 0.5 * (q.cos_inner + q.cos_outer)) / 2; }
      q.lumens = float(l["intensity"].num(1) * 4 * M_PI * share); o.lamps.push_back(q);
    }
    for (auto& c : n["children"].list) walk(size_t(c.number), b, depth + 1);
  };
  const Json& scene = g["scenes"][size_t(g["scene"].num(0))];
  for (auto& n : scene["nodes"].list) walk(size_t(n.number), At{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 0, 0}}, 0);
  return o;
}
// The placement list, see contracts/scene.md. Object files are looked up beside it.
inline Scene read_scene(const std::string& path) {
  Json j = Json::parse(read_file(path)); std::string folder = path.substr(0, path.find_last_of('/') + 1); Scene s; std::map<std::string, int> known;
  for (auto& p : j["places"].list) {
    std::string file = p["object"].text; if (!known.count(file)) { known[file] = int(s.objects.size()); s.names.push_back(file); s.objects.push_back(read_glb(folder + file)); }
    Placement q; q.id = p["id"].text; q.object = known[file]; q.planet = -1; for (int i = 0; i < PLANETS; i++) if (p["planet"].text == NAME[i]) q.planet = i;
    if (q.planet < 0) throw std::runtime_error(path + ": unknown planet in " + q.id);
    q.at = {p["position"][0].number, p["position"][1].number, p["position"][2].number}; for (int i = 0; i < 4; i++) q.rot[i] = p["rotation"][i].number;
    auto& h = p["lamps_on"]; q.on_from = h.list.size() == 2 ? float(h[0].number) : 18.f; q.on_until = h.list.size() == 2 ? float(h[1].number) : 6.f; s.places.push_back(q);
  }
  return s;
}
}  // namespace cw
