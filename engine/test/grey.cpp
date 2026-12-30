// The simplest method: marches the ground of the stand-in and shades it grey. Checks the test world, not speed.
#include "../shared/method.hpp"
namespace cw {
struct Grey : Method {
  Standin* world = nullptr;
  void open(Standin& w, const Scene&, const std::string&, Pool&) override { world = &w; }
  size_t memory() const override { return 0; }
  int square() const override { return 32; }
  void draw(const View& v, const std::vector<Rect>& tiles, Picture& out, Pool& pool) override {
    pool.run(int(tiles.size()), VISIBLE, [&](int k, int, Costs& costs) {
      Rect t = tiles[k]; alignas(64) float r[64 * 64], g[64 * 64], b[64 * 64]; const double R = RADIUS[PELAGOS];
      for (int y = t.y0; y < t.y1; y += 4) for (int x = t.x0; x < t.x1; x += 4) {
        F3 q = v.camera.ray(x + 2.f, y + 2.f); V3 d = unit(V3{q.x, q.y, q.z}); double s = 0.1, light = 3000; V3 c{0.3, 0.5, 1};
        for (int i = 0; i < 160 && s < 5e7; i++) {
          V3 p = v.camera.at + d * s; double a = length(p); V3 u = p * (1 / a); if (a > R + 9000) { double B = dot(p, d), D = B * B - a * a + (R + 9000) * (R + 9000); if (B > 0 || D < 0) break; s += std::max(1.0, -B - std::sqrt(D)); continue; }
          double h = world->height(u), over = a - R - std::max(h, 0.0); if (over < 0.002 * s) { double e = std::max(0.3, s * 0.004); V3 east = unit(V3{-u.y, u.x, 0}), north = cross(u, east); auto at = [&](V3 w) { return std::max(0.0, world->height(unit(u + w * (e / R)))); }; double z = at(u * 0); V3 n = unit(u - east * ((at(east) - z) / e) - north * ((at(north) - z) / e)); light = 300 + 20000 * std::max(0.0, dot(n, v.sun)); c = h < 0 ? V3{0.05, 0.12, 0.2} : h > 1700 ? V3{0.8, 0.8, 0.8} : V3{0.2, 0.3, 0.1}; break; }
          s += std::max(0.05, over * 0.5);
        }
        for (int j = 0; j < 4 && y + j < t.y1; j++) for (int i = 0; i < 4; i++) { int o = (y + j - t.y0) * 64 + x + i - t.x0; r[o] = float(c.x * light); g[o] = float(c.y * light); b[o] = float(c.z * light); }
      }
      costs.enter(FINAL); finish(out, t, r, g, b, 64, v.exposure);
    });
  }
};
Method* make_method() { return new Grey; }
}  // namespace cw
