#include "grass.hpp"
#include <algorithm>
namespace cw::plants {
namespace {
constexpr int ROUNDS = 8, REACH = 2, EDGE = ROUNDS * REACH;  // each round looks REACH tufts away, so an edge of EDGE makes neighbours agree
struct Tuft { float x, y, r, most; };  // x, y: place inside its own square of TUFT, m, so that it does not depend on who asks
}  // namespace
std::vector<Blade> grass(uint64_t seed, int face, int64_t x0, int64_t y0, int n, const std::function<Meadow(int64_t, int64_t)>& state) {
  int side = n + 2 * EDGE; std::vector<Tuft> now(size_t(side) * side), next;
  for (int j = 0; j < side; j++) for (int i = 0; i < side; i++) {
    int64_t gx = x0 + i - EDGE, gy = y0 + j - EDGE; auto d = [&](int k) { return float(disturbance(seed + k, face, gx, gy)); };
    const Meadow m = state(gx, gy);
    now[j * side + i] = {(0.5f + 0.5f * d(0)) * TUFT, (0.5f + 0.5f * d(1)) * TUFT, d(2) < 2 * m.cover - 1 ? 0.012f * (1 + 0.5f * d(3)) : 0, 0.07f + 0.13f * m.water * std::min(1.f, m.soil / 0.3f)};
  }
  for (int round = 0; round < ROUNDS; round++) {  // each plant widens where the ground is free; where two meet, the larger takes most
    next = now;
    for (int j = REACH; j < side - REACH; j++) for (int i = REACH; i < side - REACH; i++) {
      Tuft& t = next[j * side + i]; const Tuft& a = now[j * side + i]; if (a.r <= 0) continue;
      float lost = 0;
      for (int v = -REACH; v <= REACH; v++) for (int u = -REACH; u <= REACH; u++) if (u || v) {
        const Tuft& b = now[(j + v) * side + i + u]; if (b.r <= 0) continue;
        float dx = u * TUFT + (b.x - a.x), dy = v * TUFT + (b.y - a.y), gap = std::sqrt(dx * dx + dy * dy), over = a.r + b.r - gap; if (over <= 0) continue;
        lost += std::min(1.f, over / (2 * a.r)) * (b.r * b.r * b.r) / (a.r * a.r * a.r + b.r * b.r * b.r);
      }
      float r = a.r * (1 + 0.55f * (1 - a.r / a.most) - 0.75f * lost); t.r = r < 0.008f ? 0 : r;
    }
    now.swap(next);
  }
  std::vector<Blade> out;
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
    const Tuft& t = now[(j + EDGE) * side + i + EDGE]; if (t.r <= 0) continue;
    const Meadow m = state(x0 + i, y0 + j); uint64_t id = mix(seed ^ uint64_t(x0 + i) * 0x9e3779b97f4a7c15ull ^ uint64_t(y0 + j)) + face; float vigour = t.r / t.most;
    int count = int(9000 * 3.14159f * t.r * t.r * (0.6f + 0.4f * m.water)) + 3, stalks = vigour > 0.6f ? int(count * 0.02f) : 0; float turned = 6.28f * rank(id, 1);
    for (int b = 0; b < count; b++) {  // new shoots appear around the middle, each a golden angle from the last
      float f = std::sqrt((b + 0.5f) / count), round = turned + b * 2.39996323f, some = rank(id, b + 10), other = rank(id, b + 90000); bool stalk = b < stalks;
      Blade q; q.foot = {i * TUFT + (t.x + std::cos(round) * f * t.r), j * TUFT + (t.y + std::sin(round) * f * t.r), 0};
      q.length = m.height * (0.45f + 0.55f * vigour) * (stalk ? 1.35f + 0.3f * some : (1.05f - 0.45f * f * f) * (0.65f + 0.5f * some)); q.width = stalk ? 0.0016f : 0.0035f + 0.0025f * other;
      q.round = round + (other - 0.5f) * 1.8f; q.lean = (stalk ? 0.05f : 0.10f) + 0.55f * f * (0.5f + some * 0.6f);
      q.bend = stalk ? 0.3f + 0.9f * other : std::min(2.1f, 2.6f * q.length * q.length / (m.height * 0.45f + 0.05f) * (0.6f + 0.8f * other));  // longer blades hang over
      bool dry = rank(id, b + 50000) > 0.55f + 0.45f * m.health; q.fresh = uint8_t(dry ? 10 + 60 * some : 130 + 120 * m.health * (0.6f + 0.4f * some)); q.stalk = stalk; out.push_back(q);
    }
  }
  return out;
}
namespace {
struct Curve {  // the bent middle line of a blade; stalks bend mostly near the top, where the seeds pull
  static constexpr int N = 8; F3 p[N + 1], d[N + 1];
  explicit Curve(const Blade& b) {
    F3 out{std::cos(b.round), std::sin(b.round), 0}; float step = b.length / N; p[0] = b.foot;
    for (int i = 0; i <= N; i++) { float g = float(i) / N, tilt = b.lean + b.bend * (b.stalk ? g * g * g : g * std::sqrt(g)); d[i] = out * std::sin(tilt) + F3{0, 0, std::cos(tilt)}; if (i) p[i] = p[i - 1] + (d[i - 1] + d[i]) * (0.5f * step); }
  }
  F3 at(float f, F3* dir) const { float g = f * N; int i = std::min(int(g), N - 1); g -= i; *dir = unit(d[i] * (1 - g) + d[i + 1] * g); return p[i] * (1 - g) + p[i + 1] * g; }
};
void ear(Mesh& m, const Curve& line, const Blade& b, uint64_t id) {  // seeds on short side stems along the top quarter, wider below, hanging outward
  int count = 26 + int(16 * rank(id, 1)); float open = 0.4f + 0.8f * rank(id, 2);
  for (int e = 0; e < count; e++) {
    float up = (e + 0.5f) / count, a = e * 2.39996323f, some = rank(id, e + 3); F3 dir, p = line.at(0.72f + 0.28f * up, &dir), s = aside(dir), o = s * std::cos(a) + cross(dir, s) * std::sin(a);
    F3 way = unit(dir + o * open + F3{0, 0, -0.25f}), q = p + way * (0.035f * (1.05f - up) * (0.3f + some)), n = unit(way + F3{0, 0, -0.35f}), w = unit(cross(n, o)); float l = 0.0085f, h = 0.0012f; F3 belly = q + n * (l * 0.4f), face = cross(w, n);
    uint32_t g = m.point(q, o); m.point(belly + w * h, unit(o + w)); m.point(belly - w * h, unit(o - w)); m.point(q + n * l, o); m.point(belly + face * h, face); uint8_t v = uint8_t(b.fresh * (0.5f + 0.5f * some));
    m.triangle(g, g + 1, g + 4, EAR, v); m.triangle(g, g + 4, g + 2, EAR, v); m.triangle(g + 1, g + 3, g + 4, EAR, v); m.triangle(g + 4, g + 3, g + 2, EAR, v);
    if (q.z > 0) { uint32_t t = m.point(p + s * 0.0002f, o); m.point(p - s * 0.0002f, o); m.point(q, o); m.triangle(t, t + 1, t + 2, STRAW, v); }
  }
}
}  // namespace
Mesh shape(const std::vector<Blade>& blades, float keep, int parts) {
  Mesh m; float wider = 1 / keep; size_t n = size_t(blades.size() * keep); m.at.reserve(n * (2 * parts + 6)); m.normal.reserve(n * (2 * parts + 6)); m.index.reserve(n * (6 * parts + 12)); m.part.reserve(n * (2 * parts + 4)); m.amount.reserve(n * (2 * parts + 4));
  float top = 0.01f; for (auto& b : blades) top += b.length / float(blades.size());
  for (size_t i = 0; i < blades.size(); i++) {
    const Blade& b = blades[i]; if (rank(i, 5) >= keep) continue;
    const Curve line(b); F3 wide{-std::sin(b.round), std::cos(b.round), 0}, dir, p; float half = b.width * 0.5f * wider; uint32_t last = 0;
    for (int s = 0; s <= parts; s++) {
      float f = float(s) / parts; p = line.at(f, &dir); F3 face = cross(dir, wide); m.open = uint8_t(255 * std::exp(-1.5f * std::max(0.f, 1 - p.z / top)));
      uint32_t v;
      if (s < parts) { F3 w = wide * (half * (b.stalk ? 1 : std::sqrt(1 - f * f * 0.9f))); v = m.point(p - w, unit(face - wide * 0.45f)); m.point(p + w, unit(face + wide * 0.45f)); }
      else v = m.point(p, face);
      Part part = b.stalk ? STRAW : BLADE;
      if (s && s < parts) { m.triangle(last, last + 1, v + 1, part, b.fresh); m.triangle(last, v + 1, v, part, b.fresh); } else if (s) m.triangle(last, last + 1, v, part, b.fresh);
      last = v;
    }
    if (b.stalk) ear(m, line, b, uint64_t(i));
  }
  return m;
}
}  // namespace cw::plants
