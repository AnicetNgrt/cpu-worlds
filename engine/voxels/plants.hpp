// Trees and grass as polygons, grown once at open() and turned into bricks like everything else.
#pragma once
#include "tree.hpp"
namespace cw::vox {
struct Chance { uint64_t s; float operator()() { s = cw::mix(s + 0x9e3779b97f4a7c15ull); return float(s >> 40) * 0x1p-24f; } float between(float a, float b) { return a + (b - a) * (*this)(); } };
inline Look surface(F3 base, float rough, float leaf = 0) { Look l; l.v[BASE] = base.x; l.v[BASE + 1] = base.y; l.v[BASE + 2] = base.z; l.v[ROUGH] = rough; l.v[SUNNY] = 1; l.v[LEAF] = leaf; return l; }
inline constexpr float GRASS_SIDE = 1.92f, GRASS_HEIGHT = 0.42f, BROAD_HEIGHT = 11, NEEDLE_HEIGHT = 14;
// A square of meadow, 1.92 m wide: curved blades in random order, so any first part of them is an even, thinner meadow.
struct Meadow {
  static constexpr int BLADES = 768;
  alignas(64) float x[BLADES], y[BLADES], high[BLADES], bend_x[BLADES], bend_y[BLADES], wide[BLADES], side_x[BLADES], side_y[BLADES]; uint8_t tint[BLADES]; Look looks[5];  // the last look is the meadow from afar
  void grow(uint64_t seed) {
    Chance r{seed}; const int N = 28; std::vector<std::pair<float, int>> order; for (int i = 0; i < N * N; i++) order.push_back({r(), i}); std::sort(order.begin(), order.end());
    for (int k = 0; k < BLADES; k++) {
      int i = order[k].second; x[k] = ((i % N + r()) / N - 0.5f) * GRASS_SIDE; y[k] = ((i / N + r()) / N - 0.5f) * GRASS_SIDE; high[k] = GRASS_HEIGHT * r.between(0.5f, 1.05f); float turn = r() * 6.2832f, lean = high[k] * r.between(0.12f, 0.75f), face = turn + r.between(0.7f, 2.4f);
      bend_x[k] = std::cos(turn) * lean; bend_y[k] = std::sin(turn) * lean; wide[k] = r.between(0.0035f, 0.0062f); side_x[k] = std::cos(face); side_y[k] = std::sin(face); tint[k] = r() < 0.07f ? 3 : uint8_t(r() * 3);
    }
    const F3 c[4] = {{0.12f, 0.205f, 0.042f}, {0.15f, 0.235f, 0.052f}, {0.095f, 0.18f, 0.038f}, {0.30f, 0.26f, 0.12f}}; F16 sum = 0.f; for (int i = 0; i < 4; i++) looks[i] = surface(c[i], 0.45f, 1), sum = sum + looks[i].load() * (i < 3 ? 0.31f : 0.07f); sum.store(looks[4].v); looks[4].v[OPEN] = 0.75f;
  }
};
struct Plants {
  static constexpr int KINDS = 4;
  Meadow grass[KINDS]; std::shared_ptr<Tree> broad[KINDS], needle[KINDS];
  void grow_one(int i) { int k = i % KINDS; if (i < KINDS) grass[k].grow(100 + k); else if (i < 2 * KINDS) broad[k] = broadleaf(200 + k); else needle[k] = conifer(300 + k); }  // 3 * KINDS of them
  size_t bytes() const { size_t n = 0; for (int i = 0; i < KINDS; i++) n += sizeof(Meadow) + broad[i]->bytes() + needle[i]->bytes(); return n; }
 private:
  // A tree of two trees: solid wood and two-sided leaves.
  static std::shared_ptr<Tree> pair(std::shared_ptr<Tree> a, std::shared_ptr<Tree> b) {
    auto t = std::make_shared<Tree>(); t->materials = a->materials; size_t shift = t->materials.size(); t->materials.insert(t->materials.end(), b->materials.begin(), b->materials.end());
    size_t root = new_node(*t); Brick both[2]; int slot = 0;
    for (Tree* s : {a.get(), b.get()}) {
      size_t n = t->nodes.size(), p = t->polygons.size(); auto move = [&](uint32_t c) { uint32_t k = c >> 29; return k == INNER ? c + uint32_t(n) : k == POLYGONS ? c + uint32_t(p) : c; };
      for (auto q : s->nodes) { for (auto& c : q.child) c = move(c); t->nodes.push_back(q); } t->looks.insert(t->looks.end(), s->looks.begin(), s->looks.end());
      for (auto q : s->polygons) { if (slot) for (auto& l : q.look) l = uint16_t(l + shift); t->polygons.push_back(q); }
      Brick& r = both[slot]; r.box = s->box; r.look = s->look; std::copy(s->cover, s->cover + 3, r.area); r.weight = r.area[0] + r.area[1] + r.area[2]; r.size = s->size; r.child = child_of(INNER, n, s->solid); put(*t, root, slot++, r);
    }
    crown(*t, join(both, 2)); return t;
  }
  static void stick(std::vector<Flat>& out, F3 a, F3 b, float ra, float rb, int sides) {
    F3 d = unit(b - a), u = unit(cross(d, std::fabs(d.z) < 0.9f ? F3{0, 0, 1} : F3{1, 0, 0})), v = cross(d, u); auto ring = [&](F3 p, float r, int i) { float w = 6.2831853f * i / sides; return p + u * (std::cos(w) * r) + v * (std::sin(w) * r); };
    for (int i = 0; i < sides; i++) { F3 p = ring(a, ra, i), q = ring(a, ra, i + 1), r = ring(b, rb, i + 1), s = ring(b, rb, i), n = unit(cross(q - p, s - p)); out.push_back({{p, q, r, s}, n, 0.7f, 0}); }
  }
  static void leaf(std::vector<Flat>& out, F3 at, F3 along, F3 side, float l, float w, F3 outward, float open, int material) {
    F3 a = at, b = at + along * (l * 0.45f) + side * w, c = at + along * l, d = at + along * (l * 0.45f) - side * w, n = unit(cross(b - a, d - a)); if (dot(n, outward) < 0) n = n * -1; n = unit(n * 0.6f + outward * 0.6f);
    out.push_back({{a, b, c, d}, n, open, uint16_t(material)});
  }
  static std::shared_ptr<Tree> broadleaf(uint64_t seed) {
    Chance r{seed}; std::vector<Flat> wood, leaves; const F3 heart{0, 0, BROAD_HEIGHT * 0.64f}; const float wide = BROAD_HEIGHT * 0.36f, tall = BROAD_HEIGHT * 0.37f;
    auto depth = [&](F3 p) { F3 q{(p.x - heart.x) / wide, (p.y - heart.y) / wide, (p.z - heart.z) / tall}; return std::sqrt(dot(q, q)); };
    std::function<void(F3, F3, float, float, int)> branch = [&](F3 a, F3 d, float l, float thick, int level) {
      F3 p = a; const int parts = level == 0 ? 5 : 3; float w = thick;
      for (int i = 0; i < parts; i++) { d = unit(d + F3{r.between(-1, 1), r.between(-1, 1), r.between(-0.5f, 1.f)} * (level == 0 ? 0.07f : 0.16f)); F3 q = p + d * (l / parts); float e = w * (level == 0 ? 0.88f : 0.8f); stick(wood, p, q, w * (level == 0 && i == 0 ? 1.35f : 1.f), e, level == 0 ? 14 : level == 1 ? 7 : level == 2 ? 5 : 3); p = q; w = e;
        if (level >= 1 && level < 4 && i + 1 < parts) { F3 u = unit(cross(d, F3{r.between(-1, 1), r.between(-1, 1), r.between(-1, 1)})); branch(p, unit(d * 0.6f + u * 0.8f), l * r.between(0.45f, 0.65f), w * 0.55f, level + 1); } }
      if (level == 4) { for (int k = 0; k < 20; k++) {
          F3 at = a + (p - a) * r.between(0.1f, 1.1f) + F3{r.between(-1, 1), r.between(-1, 1), r.between(-1, 1)} * 0.13f, f = unit(F3{r.between(-1, 1), r.between(-1, 1), r.between(-0.9f, 0.4f)}), s = unit(cross(f, F3{r.between(-1, 1), r.between(-1, 1), r.between(-1, 1)}));
          F3 o = unit(F3{at.x / wide, at.y / wide, (at.z - heart.z) / tall + 0.25f}); float k2 = std::clamp(depth(at), 0.f, 1.f); leaf(leaves, at, f, s, r.between(0.17f, 0.27f), r.between(0.055f, 0.085f), o, 0.2f + 0.75f * k2 * k2 * (0.65f + 0.35f * o.z), int(r() * 4)); }
        return; }
      int n = level == 0 ? 7 : 3; float spin = r() * 6.28f; F3 u = unit(cross(d, std::fabs(d.x) < 0.8f ? F3{1, 0, 0} : F3{0, 1, 0})), v = cross(d, u);
      for (int i = 0; i < n; i++) { float t = spin + 2.399963f * i, tilt = level == 0 ? 0.35f + 0.13f * i : r.between(0.35f, 0.75f); F3 to = unit(d * std::cos(tilt) + (u * std::cos(t) + v * std::sin(t)) * std::sin(tilt)); if (level == 0 && i == 0) to = d; branch(p, to, level == 0 ? BROAD_HEIGHT * r.between(0.26f, 0.36f) : l * r.between(0.5f, 0.7f), w * (level == 0 ? 0.55f : 0.65f), level + 1); }
    };
    branch({0, 0, -0.3f}, {0, 0, 1}, BROAD_HEIGHT * 0.3f, 0.17f, 0);
    return pair(tree_of(wood, {surface({0.13f, 0.10f, 0.075f}, 0.9f)}, false), tree_of(leaves, {surface({0.085f, 0.155f, 0.032f}, 0.5f, 1), surface({0.105f, 0.18f, 0.036f}, 0.5f, 1), surface({0.07f, 0.135f, 0.03f}, 0.5f, 1), surface({0.13f, 0.19f, 0.04f}, 0.5f, 1)}, true));
  }
  static std::shared_ptr<Tree> conifer(uint64_t seed) {
    Chance r{seed}; std::vector<Flat> wood, leaves; const float H = NEEDLE_HEIGHT; stick(wood, {0, 0, -0.3f}, {0, 0, H * 0.5f}, 0.19f, 0.11f, 12); stick(wood, {0, 0, H * 0.5f}, {0, 0, H}, 0.11f, 0.01f, 6);
    for (float z = H * 0.1f; z < H * 0.985f; z += r.between(0.24f, 0.38f)) {
      float reach = 0.25f + (H - z) * 0.215f * std::min(1.f, 0.55f + z / (H * 0.45f)); int n = 5 + int(r() * 3); float spin = r() * 6.28f;
      for (int i = 0; i < n; i++) {
        float t = spin + 6.2832f * (i + r.between(-0.2f, 0.2f)) / n, l = reach * r.between(0.75f, 1.1f), up = 0.35f - 0.55f * (1 - z / H); F3 d{std::cos(t), std::sin(t), 0}, s{-d.y, d.x, 0}; auto at = [&](float q) { return F3{0, 0, z} + d * (l * q) + F3{0, 0, l * (up * q - 0.28f * q * q)}; };
        stick(wood, at(0), at(0.9f), 0.022f, 0.004f, 3);
        for (float q = 0.12f; q < 1; q += 0.1f / l) for (int k = -1; k <= 1; k += 2) {
          float w = std::min(l * 0.42f, 0.55f) * (1.05f - q) + 0.08f; F3 p = at(q), f = unit(s * float(k) + d * r.between(0.5f, 0.9f) + F3{0, 0, r.between(-0.35f, 0.05f)}), side = unit(cross(f, F3{r.between(-0.5f, 0.5f), r.between(-0.5f, 0.5f), 1})), o = unit(d * (0.4f + q) + F3{0, 0, 0.7f});
          leaf(leaves, p, f, side, w * 1.15f, 0.075f, o, 0.15f + 0.75f * q * q * (0.5f + 0.5f * z / H), int(r() * 3));
        }
      }
    }
    return pair(tree_of(wood, {surface({0.12f, 0.085f, 0.06f}, 0.9f)}, false), tree_of(leaves, {surface({0.04f, 0.085f, 0.034f}, 0.55f, 0.6f), surface({0.05f, 0.1f, 0.038f}, 0.55f, 0.6f), surface({0.033f, 0.072f, 0.032f}, 0.55f, 0.6f)}, true));
  }
};
}  // namespace cw::vox
