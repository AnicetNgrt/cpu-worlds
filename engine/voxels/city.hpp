// Built objects as bricks: one tree per mesh, shared by all its parts, and one tree over the parts.
#pragma once
#include "../shared/scene.hpp"
#include "walk.hpp"
namespace cw::vox {
struct City { std::vector<std::shared_ptr<Tree>> meshes; Tree tree; size_t bytes() const { size_t n = tree.bytes(); for (auto& m : meshes) if (m) n += m->bytes(); return n; } };
inline float length3(F3 a) { return std::sqrt(dot(a, a)); }
// The mesh as flat pieces after a turn and stretch. Two triangles in one plane that share an edge become one piece.
inline std::vector<Flat> flats(const Mesh& m, const std::vector<bool>& sides, const F3* row) {
  std::vector<Flat> r; auto turn = [&](F3 p) { return row ? F3{dot(row[0], p), dot(row[1], p), dot(row[2], p)} : p; }; auto same = [](F3 a, F3 b) { return dot(a - b, a - b) < 1e-10f; };
  for (size_t i = 0; i + 2 < m.index.size(); i += 3) {
    Flat f; for (int k = 0; k < 3; k++) f.v[k] = turn(m.at[m.index[i + k]]); f.v[3] = f.v[2]; f.normal = unit(cross(f.v[1] - f.v[0], f.v[2] - f.v[0])); f.material = m.material[i / 3]; f.leaf = sides[f.material]; if (dot(f.normal, f.normal) < 0.5f) continue;
    if (i + 5 < m.index.size() && m.material[i / 3 + 1] == f.material) {
      F3 o[3]; for (int k = 0; k < 3; k++) o[k] = turn(m.at[m.index[i + 3 + k]]); bool done = false;
      for (int a = 0; a < 3 && !done; a++) for (int b = 0; b < 3 && !done; b++) if (same(f.v[a], o[(b + 1) % 3]) && same(f.v[(a + 1) % 3], o[b])) {  // the edge a, a+1 with the new corner behind it
        F3 q[4] = {f.v[a], o[(b + 2) % 3], f.v[(a + 1) % 3], f.v[(a + 2) % 3]}; bool good = std::fabs(dot(f.normal, q[1] - q[0])) < 1e-4f; for (int k = 0; k < 4 && good; k++) good = dot(cross(q[(k + 1) % 4] - q[k], q[(k + 2) % 4] - q[(k + 1) % 4]), f.normal) > 1e-9f; if (good) { std::copy(q, q + 4, f.v); done = true; }
      }
      if (done) i += 3;
    }
    r.push_back(f);
  }
  return r;
}
inline std::shared_ptr<City> make_city(const Object& o, Pool& pool) {
  auto c = std::make_shared<City>(); std::vector<Look> looks; std::vector<bool> sides;
  for (auto& m : o.materials) { Look l = surface(m.base, m.rough); l.v[METAL] = m.metal; l.v[EMIT] = m.emit.x; l.v[EMIT + 1] = m.emit.y; l.v[EMIT + 2] = m.emit.z; looks.push_back(l); sides.push_back(m.two_sided); }
  // One set of pieces per mesh; a part stretched unevenly gets its own.
  struct Set { std::vector<Flat> t; std::vector<int> parts; }; std::vector<Set> sets(o.meshes.size()); std::vector<Instance> parts; std::vector<int> set_of;
  for (size_t i = 0; i < o.meshes.size(); i++) sets[i].t = flats(o.meshes[i], sides, nullptr);
  for (auto& p : o.parts) {
    F3 col[3] = {{p.row[0].x, p.row[1].x, p.row[2].x}, {p.row[0].y, p.row[1].y, p.row[2].y}, {p.row[0].z, p.row[1].z, p.row[2].z}}; float a = length3(col[0]), b = length3(col[1]), d = length3(col[2]); Instance in{}; in.tint[0] = in.tint[1] = in.tint[2] = 1; int s = p.mesh;
    if (std::max({a, b, d}) > 1.001f * std::min({a, b, d})) { s = int(sets.size()); sets.push_back({flats(o.meshes[p.mesh], sides, p.row), {}}); in.scale = 1; in.m[0] = in.m[5] = in.m[10] = 1; }
    else { in.scale = a; for (int k = 0; k < 3; k++) in.m[k * 4] = p.row[k].x, in.m[k * 4 + 1] = p.row[k].y, in.m[k * 4 + 2] = p.row[k].z; }
    in.m[3] = p.move.x; in.m[7] = p.move.y; in.m[11] = p.move.z; sets[s].parts.push_back(int(parts.size())); set_of.push_back(s); parts.push_back(in);
  }
  c->meshes.resize(sets.size());
  auto assemble = [&] {
    pool.run(int(sets.size()), VISIBLE, [&](int i, int, Costs&) { if (!sets[i].parts.empty()) c->meshes[i] = tree_of(sets[i].t, looks); });
    c->tree = Tree{}; for (size_t i = 0; i < parts.size(); i++) parts[i].tree = c->meshes[set_of[i]].get(); c->tree.instances = parts; grow_instances(c->tree);
  };
  assemble();
  // How open each piece is: rays from it through the finished object, for a few of its places. What is built in counts for nothing from afar.
  World world; world.tree.instances.push_back({{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}, &c->tree, 1, {1, 1, 1}}); world.winds.push_back({nullptr, 0, 0}); world.seeds.push_back(0); world.glow.push_back(1); grow_instances(world.tree);
  std::vector<std::unique_ptr<Walk<true>>> walks(pool.size()); for (auto& w : walks) w = std::make_unique<Walk<true>>(), w->world = &world, w->limit = 0;
  const int RAYS = 32; std::vector<F3> rays; for (int i = 0; i < RAYS; i++) { float z = 1 - 2 * (i + 0.5f) / RAYS, a = 2.399963f * i, r = std::sqrt(1 - z * z); rays.push_back({r * std::cos(a), r * std::sin(a), z}); }
  pool.run(int(sets.size()), VISIBLE, [&](int i, int th, Costs&) {
    Set& s = sets[i]; if (s.parts.empty()) return; Walk<true>& w = *walks[th]; int n = int(s.t.size()), places = std::min<int>(8, int(s.parts.size())); std::vector<float> open(n), all(n);
    for (int q = 0; q < places; q++) {
      const Instance& in = parts[s.parts[(s.parts.size() - 1) * q / std::max(1, places - 1)]]; auto to = [&](F3 p, float move) { return F3{in.m[0] * p.x + in.m[1] * p.y + in.m[2] * p.z + in.m[3] * move, in.m[4] * p.x + in.m[5] * p.y + in.m[6] * p.z + in.m[7] * move, in.m[8] * p.x + in.m[9] * p.y + in.m[10] * p.z + in.m[11] * move}; };
      for (int f = 0; f < n; f += 4) for (F3 d : rays) {  // four spots on each of four pieces
        F3 u = unit(cross(d, std::fabs(d.z) < 0.9f ? F3{0, 0, 1} : F3{1, 0, 0})), v = cross(d, u); alignas(64) float x[16] = {}, y[16] = {}, z[16] = {}, up[16] = {};
        for (int k = 0; k < 16; k++) { const Flat& t = s.t[std::min(n - 1, f + k / 4)]; static const float at[4][2] = {{0.12f, 0.12f}, {0.8f, 0.1f}, {0.1f, 0.8f}, {0.45f, 0.5f}}; F3 p = t.v[0] + (t.v[1] - t.v[0]) * at[k & 3][0] + (t.v[3] - t.v[0]) * at[k & 3][1], m = unit(to(t.normal, 0)); p = to(p, 1) + m * 0.01f; x[k] = dot(p, u); y[k] = dot(p, v); z[k] = dot(p, d); up[k] = dot(m, d); }
        F16 X = F16::load(x), Y = F16::load(y), Z = F16::load(z); M16 want = F16::load(up) > 0.01f; if (!want) continue; float mx = x[__builtin_ctz(want)], my = y[__builtin_ctz(want)];
        w.px[0] = X - mx; w.py[0] = Y - my; w.start[0] = Z; w.want[0] = want; w.stop = _mm512_reduce_max_ps(Z.v) + 4; w.pixel = 1e-5f; w.sun_begin(1); w.first_frame(u, v, d, mx, my);
        w.node(0, 0, 1); w.run(); for (int k = 0; k < 16; k++) if (f + k / 4 < n && up[k] > 0.01f) { all[f + k / 4] += up[k]; if (!(w.blocked[0][0] >> k & 1)) open[f + k / 4] += up[k]; }
      }
    }
    for (int k = 0; k < n; k++) s.t[k].open = open[k] / std::max(all[k], 1e-6f);
  });
  // What no ray leaves can not be seen from anywhere either.
  pool.run(int(sets.size()), VISIBLE, [&](int i, int, Costs&) { auto& t = sets[i].t; auto end = std::remove_if(t.begin(), t.end(), [](const Flat& f) { return f.open <= 0; }); if (end != t.begin()) t.erase(end, t.end()); });
  assemble(); return c;
}
}  // namespace cw::vox
