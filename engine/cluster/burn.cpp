// A method for tests: burns a set, uneven amount of work per tile and paints something the measuring program can check.
#include "burn.hpp"
namespace cw {
struct Burn : Method {
  double total = getenv("CPUW_BURN") ? atof(getenv("CPUW_BURN")) : 1;  // CPU-seconds per picture
  void open(Standin&, const Scene&, const std::string&, Pool&) override {}
  size_t memory() const override { return 0; }
  int square() const override { return getenv("CPUW_BURN_64") ? 64 : 32; }
  static double heat(F3 d) { d = unit(d); double a = std::max(0.f, dot(d, unit(F3{0.9f, 0.4f, 0.2f}))), b = std::max(0.f, dot(d, unit(F3{0.5f, -0.3f, 0.8f}))), c = 0.5 + 0.5 * std::sin(d.y * 9) * std::sin(d.z * 11); return 0.25 + 6 * std::pow(a, 40) + 4 * std::pow(b, 90) + c * c; }
  void draw(const View& v, const std::vector<Rect>& tiles, Picture& out, Pool& pool) override {
    pool.run(int(tiles.size()), LIGHT, [&](int k, int, Costs&) {
      Rect t = tiles[k]; double sum = 0; for (int y = t.y0; y < t.y1; y += 8) for (int x = t.x0; x < t.x1; x += 8) sum += heat(v.camera.ray(x + 4.f, y + 4.f)) * 64;
      double steps = total * sum / (WIDTH * HEIGHT) * 2.6e8; volatile double keep; double q = 1.5; for (long i = 0, n = long(steps); i < n; i++) q = q * 0.999999 + 1e-6 / q; keep = q; (void)keep;
      for (int y = t.y0; y < t.y1; y++) burn_row(v.camera.time, y, t.x0, t.x1, out.y() + y * WIDTH + t.x0);
      for (int y = t.y0 / 2; y < t.y1 / 2; y++) { memset(out.u() + y * WIDTH / 2 + t.x0 / 2, burn_tint(v.camera.time, y), size_t(t.x1 - t.x0) / 2); memset(out.v() + y * WIDTH / 2 + t.x0 / 2, 128, size_t(t.x1 - t.x0) / 2); }
      if (out.done) out.done(t);
    });
  }
};
Method* make_method() { return new Burn; }
}  // namespace cw
