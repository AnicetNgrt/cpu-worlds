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
  static std::shared_ptr<Tree> grown(const std::vector<Flat>& all, const std::vector<Look>& looks) { auto t = tree_of(all, looks); t->soft = 2.5f; return t; }
  static Look dark(F3 base) { Look l = surface(base, 0.9f, 0.5f); l.v[SUNNY] = 0.35f; return l; }
  static float length3(F3 a) { return std::sqrt(dot(a, a)); }
  static void stick(std::vector<Flat>& out, F3 a, F3 b, float ra, float rb, int sides) {
    F3 d = unit(b - a), u = unit(cross(d, std::fabs(d.z) < 0.9f ? F3{0, 0, 1} : F3{1, 0, 0})), v = cross(d, u); auto ring = [&](F3 p, float r, int i) { float w = 6.2831853f * i / sides; return p + u * (std::cos(w) * r) + v * (std::sin(w) * r); };
    for (int i = 0; i < sides; i++) { if (length3(b - a) < 1e-4f) return; F3 p = ring(a, ra, i), q = ring(a, ra, i + 1), r = ring(b, rb, i + 1), s = ring(b, rb, i), n = unit(cross(q - p, s - p)); out.push_back({{p, q, r, s}, n, 0.7f, 0}); }
  }
  // The dark inside of a clump of leaves: solid, so nothing behind it has to be looked at. Seen only through gaps between the leaves.
  static void core(std::vector<Flat>& out, F3 c, float wide, float tall, Chance& r) {
    const int N = 5; float turn = r() * 6.28f; auto at = [&](int i, int j) { float a = turn + 6.2831853f * i / N, b = (j - 1.5f) * 0.95f; return c + F3{std::cos(a) * std::cos(b) * wide, std::sin(a) * std::cos(b) * wide, std::sin(b) * tall}; };
    for (int j = 0; j < 3; j++) for (int i = 0; i < N; i++) { Flat f{{at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)}, {}, 0.22f, 1}; f.normal = unit(cross(f.v[2] - f.v[0], f.v[3] - f.v[1])); out.push_back(f); }
    for (int j = 0; j < 4; j += 3) for (int i = 1; i + 1 < N; i += 2) { Flat f{{at(0, j), at(i, j), at(i + 1, j), at(std::min(i + 2, N - 1), j)}, {0, 0, j ? 1.f : -1.f}, 0.22f, 1}; if (!j) std::swap(f.v[1], f.v[3]); if (length3(f.v[2] - f.v[3]) < 1e-6f || length3(f.v[1] - f.v[2]) < 1e-6f) f = {{f.v[0], f.v[1], f.v[2], f.v[2]}, f.normal, f.open, 1}; out.push_back(f); }
  }
  static void leaf(std::vector<Flat>& out, F3 at, F3 along, F3 side, float l, float w, F3 outward, float open, int material) {
    F3 a = at, b = at + along * (l * 0.45f) + side * w, c = at + along * l, d = at + along * (l * 0.45f) - side * w, n = unit(cross(b - a, d - a)); if (dot(n, outward) < 0) n = n * -1; n = unit(n * 0.6f + outward * 0.6f);
    out.push_back({{a, b, c, d}, n, open, uint16_t(material + 2), true});
  }
  // A trunk, limbs, and clumps of leaves near the outside of the crown, each held by its own branch.
  static std::shared_ptr<Tree> broadleaf(uint64_t seed) {
    Chance r{seed}; std::vector<Flat> wood; const F3 heart{0, 0, BROAD_HEIGHT * 0.63f}; const float wide = BROAD_HEIGHT * 0.33f, tall = BROAD_HEIGHT * 0.34f;
    auto bough = [&](F3 a, F3 b, float ra, float rb, int parts, int sides, float bend) { F3 d = b - a, side = unit(F3{r.between(-1, 1), r.between(-1, 1), r.between(-0.2f, 1)}); float l = length3(d); F3 p = a; for (int i = 1; i <= parts; i++) { float q = float(i) / parts; F3 n = a + d * q + side * (bend * l * 4 * q * (1 - q)); stick(wood, p, n, ra + (rb - ra) * (i - 1) / parts, ra + (rb - ra) * q, sides); p = n; } };
    const float lean_x = r.between(-0.5f, 0.5f), lean_y = r.between(-0.5f, 0.5f), fork = BROAD_HEIGHT * r.between(0.24f, 0.32f); F3 top{lean_x, lean_y, BROAD_HEIGHT * 0.72f}, neck{lean_x * 0.3f, lean_y * 0.3f, fork}; bough({0, 0, -0.3f}, neck, 0.24f, 0.16f, 4, 14, 0.02f); bough(neck, top, 0.16f, 0.05f, 4, 9, 0.04f);
    std::vector<F3> limbs{top}; for (int i = 0; i < 9; i++) { float t = 2.399963f * i + r(), q = 0.45f + 0.15f * r(), z = heart.z - tall * 0.5f + tall * 0.13f * i; F3 e{std::cos(t) * wide * q, std::sin(t) * wide * q, z}, from = neck + (top - neck) * (0.08f * i); bough(from, e, 0.09f, 0.045f, 3, 7, 0.08f); limbs.push_back(e); }
    // The outline is a lumpy egg, wider below.
    float lump[4]; for (float& l : lump) l = r() * 6.28f; const int CLUMPS = 210;
    for (int i = 0; i < CLUMPS; i++) {
      float z = 1 - 2 * (i + 0.5f) / CLUMPS, t = 2.399963f * i + r.between(-0.3f, 0.3f), flat = std::sqrt(1 - z * z), out = 1 + 0.13f * std::sin(3 * t + lump[0]) + 0.1f * std::sin(5 * z + lump[1]) + 0.08f * std::sin(2 * t + 4 * z + lump[2]), depth = i % 6 == 0 ? r.between(0.45f, 0.7f) : r.between(0.84f, 1.02f); if (z < -0.75f) depth *= 0.8f;
      F3 o{flat * std::cos(t), flat * std::sin(t), z}, c = heart + F3{lean_x + o.x * wide * out * depth, lean_y + o.y * wide * out * depth, o.z * tall * out * depth}; const F3* near = &limbs[0]; for (auto& l : limbs) if (length3(l - c) < length3(*near - c)) near = &l; bough(*near, c, 0.03f, 0.008f, 2, 4, 0.1f);
      const float size = r.between(0.42f, 0.72f); core(wood, c, size * 0.68f, size * 0.5f, r); const int n = int(130 * size), tone = int(r() * 4);
      for (int k = 0; k < n; k++) {
        float v = 1 - 2 * r(), w = r() * 6.2832f, h = std::sqrt(1 - v * v); F3 d{h * std::cos(w), h * std::sin(w), v}, at = c + F3{d.x, d.y, d.z * 0.75f} * (size * r.between(0.7f, 1.05f)), side = unit(cross(d, F3{r.between(-1, 1), r.between(-1, 1), r.between(-1, 1)})), along = unit(cross(side, d) + d * r.between(-0.5f, 0.5f) + F3{0, 0, -0.3f});
        F3 shape = unit(unit(d * 0.7f + o) + F3{0, 0, 0.25f}); float inner = 0.5f + 0.5f * dot(d, o), open = (0.3f + 0.7f * inner) * (0.55f + 0.45f * (0.5f + 0.5f * z)) * std::min(1.f, depth); leaf(wood, at, along, unit(cross(d, along)), r.between(0.17f, 0.27f), r.between(0.055f, 0.085f), shape, open, r() < 0.6f ? tone : int(r() * 4));
      }
    }
    return grown(wood, {surface({0.13f, 0.10f, 0.075f}, 0.9f), dark({0.05f, 0.095f, 0.02f}), surface({0.085f, 0.155f, 0.032f}, 0.5f, 1), surface({0.105f, 0.18f, 0.036f}, 0.5f, 1), surface({0.07f, 0.135f, 0.03f}, 0.5f, 1), surface({0.13f, 0.19f, 0.04f}, 0.5f, 1)});
  }
  static std::shared_ptr<Tree> conifer(uint64_t seed) {
    Chance r{seed}; std::vector<Flat> wood; const float H = NEEDLE_HEIGHT; stick(wood, {0, 0, -0.3f}, {0, 0, H * 0.5f}, 0.19f, 0.11f, 12); stick(wood, {0, 0, H * 0.5f}, {0, 0, H}, 0.11f, 0.01f, 6);
    auto cone = [&](float z) { return 0.5f * (0.25f + (H - z) * 0.215f * std::min(1.f, 0.55f + z / (H * 0.45f))); };
    for (int k = 0; k < 9; k++) { float z0 = H * (0.12f + 0.095f * k), z1 = z0 + H * 0.095f; const int N = 7; for (int i = 0; i < N; i++) { auto at = [&](int j, float z, float s) { float a = 6.2831853f * j / N + k; return F3{std::cos(a) * s, std::sin(a) * s, z}; }; Flat f{{at(i, z0, cone(z0)), at(i + 1, z0, cone(z0)), at(i + 1, z1, cone(z1) * 0.7f), at(i, z1, cone(z1) * 0.7f)}, {}, 0.2f, 1}; f.normal = unit(cross(f.v[2] - f.v[0], f.v[3] - f.v[1])); wood.push_back(f); } }
    for (float z = H * 0.1f; z < H * 0.985f; z += r.between(0.24f, 0.38f)) {
      float reach = 0.25f + (H - z) * 0.215f * std::min(1.f, 0.55f + z / (H * 0.45f)); int n = 5 + int(r() * 3); float spin = r() * 6.28f;
      for (int i = 0; i < n; i++) {
        float t = spin + 6.2832f * (i + r.between(-0.2f, 0.2f)) / n, l = reach * r.between(0.75f, 1.1f), up = 0.35f - 0.55f * (1 - z / H); F3 d{std::cos(t), std::sin(t), 0}, s{-d.y, d.x, 0}; auto at = [&](float q) { return F3{0, 0, z} + d * (l * q) + F3{0, 0, l * (up * q - 0.28f * q * q)}; };
        stick(wood, at(0), at(0.9f), 0.022f, 0.004f, 3);
        for (float q = 0.12f; q < 1; q += 0.1f / l) for (int k = -1; k <= 1; k += 2) {
          float w = std::min(l * 0.42f, 0.55f) * (1.05f - q) + 0.08f; F3 p = at(q), f = unit(s * float(k) + d * r.between(0.5f, 0.9f) + F3{0, 0, r.between(-0.35f, 0.05f)}), side = unit(cross(f, F3{r.between(-0.5f, 0.5f), r.between(-0.5f, 0.5f), 1})), o = unit(d * (0.4f + q) + F3{0, 0, 0.7f});
          leaf(wood, p, f, side, w * 1.15f, 0.075f, o, 0.15f + 0.75f * q * q * (0.5f + 0.5f * z / H), int(r() * 3));
        }
      }
    }
    return grown(wood, {surface({0.12f, 0.085f, 0.06f}, 0.9f), dark({0.024f, 0.05f, 0.021f}), surface({0.04f, 0.085f, 0.034f}, 0.55f, 0.6f), surface({0.05f, 0.1f, 0.038f}, 0.55f, 0.6f), surface({0.033f, 0.072f, 0.032f}, 0.55f, 0.6f)});
  }
};
}  // namespace cw::vox
