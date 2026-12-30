// The ground: contract tiles turned into bricks. The finest bricks are 4 x 4 squares of a height field; colour and slope are small pictures
// with coarser copies, read once per pixel. Water is the same surface with its depth.
#pragma once
#include "../test/standin.hpp"
#include "plants.hpp"
namespace cw::vox {
struct Corners { alignas(64) float v[3][32]; };  // 5 x 5 corners of a finest brick
inline constexpr int FINEST = 18, TREES_FROM = 14, MIPS = 6;  // ground levels: finest used, first with standing trees
struct Ground {
  TileId id; V3 middle, axis[3];                 // east-ish, north-ish, up at the tile's middle, at sea level
  Tree tree; std::vector<Corners> leaves;
  std::vector<uint32_t> color, slope, extra; std::vector<float> depth;  // color: r g b as roots, grass. slope: two halves. extra: open, rough, leaf, wet
  int start[MIPS], side[MIPS]; float low, high; bool wet = false, grassy = false; std::vector<uint8_t> grass;  // per finest brick
  // From a local position to cells.
  float face[3][3], tan_a, tan_b, out, per_turn;
  size_t bytes() const { return tree.bytes() + leaves.size() * sizeof(Corners) + (color.size() + slope.size() + extra.size() + depth.size()) * 4; }
  void cells(F16 x, F16 y, F16 z, F16& u, F16& v) const {
    auto on = [&](int k) { return mad(x, face[k][0], mad(y, face[k][1], z * face[k][2])); }; F16 n = on(2), over = F16(1.f) / (n + out), a = (on(0) - n * tan_a) * over, b = (on(1) - n * tan_b) * over;
    auto turn = [&](F16 d, float t) { return arc(d / mad(d + t, t, 1.f)); };
    u = mad(turn(a, tan_a), per_turn, 128.f); v = mad(turn(b, tan_b), per_turn, 128.f);
  }
  static F16 arc(F16 q) { F16 s = q * q, p = mad(s, 0.0028662257f, -0.0161657367f); for (float k : {0.0429096138f, -0.0752896400f, 0.1065626393f, -0.1420889944f, 0.1999355085f, -0.3333314528f}) p = mad(p, s, k); return mad(p * s, q, q); }
};
inline uint32_t bytes4(float a, float b, float c, float d) { auto q = [](float x) { return uint32_t(std::clamp(x, 0.f, 1.f) * 255 + 0.5f); }; return q(a) | q(b) << 8 | q(c) << 16 | q(d) << 24; }
// What far grass and far forest look like: the looks of the grown plants.
struct Cover { Look grass, broad, needle; };
inline std::shared_ptr<Ground> make_ground(const Tile& t, const Cover& cover) {
  auto g = std::make_shared<Ground>(); g->id = t.id; const double q = 0.78539816339744830962, R = RADIUS[t.id.planet], n = 256.0 * double(1u << t.id.level); const float cell = float(t.id.cell_size());
  double ac = 2 * (t.id.x * 256.0 + 128) / n - 1, bc = 2 * (t.id.y * 256.0 + 128) / n - 1; V3 N = FACE_N[t.id.face], U = FACE_U[t.id.face], V = FACE_V[t.id.face], up = direction(t.id.face, ac, bc);
  g->middle = up * R; g->axis[2] = up; g->axis[0] = unit(U - up * dot(U, up)); g->axis[1] = cross(up, g->axis[0]); g->tan_a = float(std::tan(q * ac)); g->tan_b = float(std::tan(q * bc)); g->out = float(dot(g->middle, N)); g->per_turn = float(n / 2 / q);
  V3 rows[3] = {U, V, N}; for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) g->face[k][j] = float(dot(rows[k], g->axis[j]));
  const float *raw = t.raw<float>(L::ground), *water = t.raw<float>(L::water); auto u8 = [&](L l) { static const std::vector<uint8_t> none(AREA); auto p = t.raw<uint8_t>(l); return p ? p : none.data(); };
  const uint8_t *plant = u8(L::plant), *covered = u8(L::cover), *tall = u8(L::plant_height), *wetness = u8(L::wetness); auto snow = t.raw<uint16_t>(L::snow); const float* loose = t.raw<float>(L::loose);
  const bool far = t.id.level < TREES_FROM; const float canopy = far ? 6.5f : 0.f; auto wood = [&](int c) { return plant[c] >= 2 && plant[c] <= 4 ? covered[c] / 255.f : 0.f; };
  // Corners every second cell.
  const int G = 129; std::vector<float> X(G * G), Y(G * G), Z(G * G); double ta[G], tb[G]; for (int i = 0; i < G; i++) ta[i] = std::tan(q * (2 * (t.id.x * 256.0 + 2 * i + 0.5) / n - 1)), tb[i] = std::tan(q * (2 * (t.id.y * 256.0 + 2 * i + 0.5) / n - 1));
  auto level_at = [&](int c) { return double(raw[c]) + t.base + (water ? water[c] : 0) + canopy * wood(c); }; g->low = 1e30f; g->high = -1e30f;
  auto place = [&](double a, double b, double h, float* p) { V3 w = N + U * a + V * b; w = w * ((R + h) / length(w)) - g->middle; for (int k = 0; k < 3; k++) p[k] = float(dot(w, g->axis[k])); };
  for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) { double h = level_at(Tile::at(2 * i, 2 * j)); g->low = std::min(g->low, float(h)); g->high = std::max(g->high, float(h)); float p[3]; place(ta[i], tb[j], h, p); int o = j * G + i; X[o] = p[0]; Y[o] = p[1]; Z[o] = p[2]; }
  // Finest bricks: 32 x 32 of 4 x 4 squares.
  g->leaves.resize(1024); g->grass.resize(1024); Brick leaf[1024];
  for (int b = 0; b < 1024; b++) {
    int bx = b % 32 * 4, by = b / 32 * 4; Corners& c = g->leaves[b]; float grass = 0; for (int k = 0; k < 32; k++) { int i = std::min(k, 24) % 5, j = std::min(k, 24) / 5, o = (by + j) * G + bx + i; c.v[0][k] = X[o]; c.v[1][k] = Y[o]; c.v[2][k] = Z[o]; leaf[b].box.add(F3{X[o], Y[o], Z[o]}); }
    if (t.id.level == FINEST) { for (int j = 0; j < 8; j += 2) for (int i = 0; i < 8; i += 2) { int o = Tile::at(b % 32 * 8 + i, b / 32 * 8 + j); if (plant[o]) grass += covered[o] / 255.f * std::exp2(tall[o] * 0.0625f - 6) / GRASS_HEIGHT; } grass /= 16; g->grass[b] = uint8_t(std::min(grass, 1.2f) * 200); if (g->grass[b] > 8) { g->grassy = true; leaf[b].box.lo = leaf[b].box.lo - F3{0.35f, 0.35f, 0.1f}; leaf[b].box.hi = leaf[b].box.hi + F3{0.35f, 0.35f, 0.6f}; } }
    leaf[b].child = child_of(GROUND, b, true); leaf[b].size = 1e18f;
  }
  Tree& tr = g->tree; tr.ground = g.get(); tr.solid = true; size_t root = new_node(tr); int slot = 0;
  auto over = [&](const Brick* b, int m, size_t node) { Brick r; for (int i = 0; i < m; i++) { put(tr, node, i, b[i]); r.box.add(b[i].box); } r.size = 1e18f; r.child = child_of(INNER, node, true); return r; };
  for (int k = 0; k < 4; k++) {
    size_t quarter = new_node(tr); Brick mid[16];
    for (int m = 0; m < 16; m++) { Brick low[16]; int x = (k % 2) * 16 + m % 4 * 4, y = k / 2 * 16 + m / 4 * 4; for (int i = 0; i < 16; i++) low[i] = leaf[(y + i / 4) * 32 + x + i % 4]; size_t node = new_node(tr); mid[m] = over(low, 16, node); }
    Brick b = over(mid, 16, quarter); put(tr, root, slot++, b); tr.box.add(b.box);
  }
  // Skirts close the cracks between tiles of different levels.
  const float drop = cell * 3; tr.materials.push_back(Look{});
  for (int s = 0; s < 4; s++) {
    Brick strip[16]; Polygons p; memset(&p, 0, sizeof p); p.two_sided = 0xffff;
    for (int m = 0; m < 16; m++) {
      auto at = [&](int k) { int o = s == 0 ? k : s == 1 ? (G - 1) * G + k : s == 2 ? k * G : k * G + G - 1; return F3{X[o], Y[o], Z[o]}; }; float dip = 0; F3 a = at(m * 8), b = at(m * 8 + 8), d{0, 0, -drop};  // one piece for eight squares: its top edge stays below them
      for (int k = 1; k < 8; k++) dip = std::min(dip, at(m * 8 + k).z - a.z - (b.z - a.z) * k / 8); a.z += dip; b.z += dip; F3 q[4] = {a, b, b + d, a + d}; for (int k = 0; k < 4; k++) p.v[k][0][m] = q[k].x, p.v[k][1][m] = q[k].y, p.v[k][2][m] = q[k].z, strip[m].box.add(q[k]);
      strip[m].child = child_of(POLYGONS, tr.polygons.size(), true); strip[m].size = 1e18f;
    }
    tr.polygons.push_back(p);
    size_t node = new_node(tr); put(tr, root, slot++, over(strip, 16, node)); for (auto& b : strip) tr.box.add(b.box);
  }
  // Small pictures of colour and slope, each with one more cell around it.
  int total = 0; for (int m = 0; m < MIPS; m++) g->side[m] = (256 >> m) + 2, g->start[m] = total, total += g->side[m] * g->side[m];
  const int S = 258; std::vector<float> full(size_t(S) * S * 11); float* f = full.data(); auto root2 = [](float x) { return std::sqrt(std::max(x, 0.f)); };
  const float k1 = 1 / (2 * cell); const Look &gr = cover.grass, &br = cover.broad, &ne = cover.needle;
  for (int j = 0; j < S; j++) for (int i = 0; i < S; i++, f += 11) {
    int c = Tile::at(i - 1, j - 1); float sx = (raw[c + 1] - raw[c - 1]) * k1, sy = (raw[c + SIDE] - raw[c - SIDE]) * k1, steep = std::sqrt(sx * sx + sy * sy), w = wood(c), green = plant[c] ? covered[c] / 255.f * (1 - w) : 0, damp = wetness[c] / 255.f, white = snow ? std::min(1.f, snow[c] * 0.004f) : 0;
    float bare = std::clamp((steep - 0.5f) * 3, 0.f, 1.f), soft = loose ? std::min(1.f, loose[c]) * (1 - bare) : 0; float high = float(raw[c] + t.base);
    F3 rock{0.21f, 0.195f, 0.175f}, sand{0.50f, 0.42f, 0.29f}, base = rock * (1 - soft) + sand * soft; if (high > 6 && !plant[c]) base = rock * (1 - soft * 0.6f) + F3{0.27f, 0.24f, 0.2f} * (soft * 0.6f);
    base = base * (1.05f - 0.55f * damp * damp); float open = 1, rough = 0.95f - 0.4f * std::max(0.f, damp - 0.6f), leafy = 0;
    F3 grass{gr.v[0], gr.v[1], gr.v[2]}, trees = far ? (high > 500 ? F3{ne.v[0], ne.v[1], ne.v[2]} : F3{br.v[0], br.v[1], br.v[2]}) : F3{0.055f, 0.06f, 0.025f}; float g2 = green * (1 - white);
    base = base * (1 - g2) + grass * g2; base = base * (1 - w) + trees * w; open = 1 - w * (far ? 0.35f : 0.6f) - g2 * (1 - gr.v[OPEN]) * 0.6f; leafy = g2 + (far ? w : 0.3f * w); base = base * (1 - white) + F3{0.86f, 0.88f, 0.92f} * white; if (white > 0) rough = 0.7f, leafy *= 1 - white;
    f[0] = base.x; f[1] = base.y; f[2] = base.z; f[3] = green; f[4] = sx; f[5] = sy; f[6] = open; f[7] = rough; f[8] = leafy; f[9] = damp; f[10] = water && water[c] > 0 ? water[c] : -std::max(high, 0.01f); if (water && water[c] > 0) g->wet = true;
  }
  if (g->wet) g->depth.resize(total);
  g->color.resize(total); g->slope.resize(total); g->extra.resize(total); std::vector<float> now = std::move(full);
  for (int m = 0;; m++) {
    int side = g->side[m]; uint32_t *a = &g->color[g->start[m]], *b = &g->slope[g->start[m]], *c = &g->extra[g->start[m]];
    for (int i = 0; i < side * side; i++) { const float* p = &now[size_t(i) * 11]; a[i] = bytes4(root2(p[0]), root2(p[1]), root2(p[2]), p[3]); auto half = [](float x) { return uint32_t(uint16_t(int16_t(std::lround(std::clamp(x, -15.9f, 15.9f) * 2048)))); }; b[i] = half(p[4]) | half(p[5]) << 16; c[i] = bytes4(p[6], p[7], p[8], p[9]); if (g->wet) g->depth[g->start[m] + i] = p[10]; }
    if (m + 1 == MIPS) break;
    int less = g->side[m + 1]; std::vector<float> next(size_t(less) * less * 11);  // cell k of the coarser picture covers cells 2k and 2k+1; the edge repeats what is known
    for (int j = 0; j < less; j++) for (int i = 0; i < less; i++) for (int d = 0; d < 4; d++) { int x = std::clamp(2 * (i - 1) + d % 2 + 1, 0, side - 1), y = std::clamp(2 * (j - 1) + d / 2 + 1, 0, side - 1); for (int k = 0; k < 11; k++) next[(size_t(j) * less + i) * 11 + k] += 0.25f * now[(size_t(y) * side + x) * 11 + k]; }
    now = std::move(next);
  }
  return g;
}
// Trees standing on a tile of level 16.
struct Woods { V3 middle, axis[3]; Tree tree; };
inline std::shared_ptr<Woods> make_woods(const Standin& world, TileId id, const Plants& plants) {
  auto w = std::make_shared<Woods>(); auto list = world.trees(id); const double n = double(1u << id.level); V3 up = direction(id.face, 2 * (id.x + 0.5) / n - 1, 2 * (id.y + 0.5) / n - 1), U = FACE_U[id.face];
  double base = list.empty() ? 0 : length(list[0].at) - RADIUS[id.planet]; w->middle = up * (RADIUS[id.planet] + base); w->axis[2] = up; w->axis[0] = unit(U - up * dot(U, up)); w->axis[1] = cross(up, w->axis[0]);
  for (auto& t : list) {
    V3 p = t.at - w->middle, o{dot(p, w->axis[0]), dot(p, w->axis[1]), dot(p, w->axis[2])}; int k = int(t.turn * 100) % Plants::KINDS; const Tree* tree = (t.kind ? plants.needle : plants.broad)[k].get(); float s = t.height / (t.kind ? NEEDLE_HEIGHT : BROAD_HEIGHT), c = std::cos(t.turn) * s, d = std::sin(t.turn) * s, v = std::fmod(t.turn * 37, 1.f);
    w->tree.instances.push_back({{c, -d, 0, float(o.x), d, c, 0, float(o.y), 0, 0, s, float(o.z)}, tree, s, {0.8f + 0.45f * v, 0.85f + 0.3f * v, 0.8f + 0.3f * (1 - v)}});
  }
  w->tree.soft = plants.broad[0]->soft; if (!list.empty()) grow_instances(w->tree);
  return w;
}
}  // namespace cw::vox
