// Trees as models: wood is simplified like any built thing; leaves are thinned out, half as many and larger each time, so a crown keeps its cover.
#pragma once
#include "model.hpp"
namespace cw::tri {
inline constexpr float TREE = 10;  // models are 10 m tall
struct Dice { uint64_t s; float operator()() { s = mix(s + 0x9e3779b97f4a7c15ull); return float(s >> 40) / float(1 << 24); } float operator()(float a, float b) { return a + (b - a) * (*this)(); } };
inline void tube(std::vector<Face>& out, F3 a, F3 b, float ra, float rb, int sides, F3 color, float sky) {
  F3 d = unit(b - a), u = unit(cross(d, std::fabs(d.y) < 0.9f ? F3{0, 1, 0} : F3{1, 0, 0})), v = cross(d, u);
  for (int i = 0; i < sides; i++) {
    float p = 6.2831853f * i / sides, q = 6.2831853f * (i + 1) / sides; F3 n0 = u * std::cos(p) + v * std::sin(p), n1 = u * std::cos(q) + v * std::sin(q);
    Face f{}; f.color = color; f.rough = 0.9f; f.open = 1; for (int k = 0; k < 3; k++) f.sky[k] = sky, f.lamp[k] = 1;
    auto put = [&](F3 x, F3 y, F3 z, F3 nx, F3 ny, F3 nz) { f.p[0] = x; f.p[1] = y; f.p[2] = z; for (F3& w : f.p) w = {std::round(w.x * 1024) / 1024, std::round(w.y * 1024) / 1024, std::round(w.z * 1024) / 1024}; f.n[0] = nx; f.n[1] = ny; f.n[2] = nz; if (area_of(f) > 1e-7f) out.push_back(f); };
    F3 a0 = a + n0 * ra, a1 = a + n1 * ra, b0 = b + n0 * rb, b1 = b + n1 * rb; put(a0, a1, b1, n0, n1, n1); put(a0, b1, b0, n0, n1, n0);
  }
}
struct Leaf { F3 at, along, side, normal, color; float size, sky, slim; F3 out; };  // out: away from the crown's inside
inline void put_leaf(std::vector<Face>& out, const Leaf& l) {
  const float slim = l.slim; F3 a = l.at - l.along * l.size, c = l.at + l.along * l.size, b = l.at + l.side * (l.size * slim), d = l.at - l.side * (l.size * slim); Face f{}; f.color = l.color; f.rough = 0.55f; f.open = 1; f.leaf = 1; for (int k = 0; k < 3; k++) f.n[k] = l.normal, f.sky[k] = l.sky, f.lamp[k] = 1;
  if (l.size > 0.3f) { F3 low = l.at - l.along * (l.size * 0.67f); f.p[0] = l.at + l.along * (l.size * 1.33f); f.p[1] = low - l.side * (l.size * slim); f.p[2] = low + l.side * (l.size * slim); if (dot(cross(f.p[1] - f.p[0], f.p[2] - f.p[0]), l.out) < 0) std::swap(f.p[1], f.p[2]); out.push_back(f); return; }  // far leaves: one triangle of the same area
  f.p[0] = a; f.p[1] = b; f.p[2] = c; out.push_back(f); f.p[1] = c; f.p[2] = d; out.push_back(f);
}
inline Model grow(int kind, int variant, Pool& pool) {
  Dice r{uint64_t(kind * 100 + variant + 1)}; std::vector<Face> wood; std::vector<Leaf> leaves; const int COUNT = 64 << 9; struct Puff { F3 at; float r; }; std::vector<Puff> puffs; F3 bark = kind ? F3{.10f, .065f, .045f} : F3{.16f, .125f, .095f}; F3 lean{r(-.4f, .4f), 0, r(-.4f, .4f)};
  auto trunk = [&](float t) { return F3{lean.x * t * t, t * (kind ? 9.8f : 7.5f), lean.z * t * t}; }; for (int i = 0; i < 8; i++) { float t = i / 8.f, u = (i + 1) / 8.f; auto rad = [&](float q) { return (kind ? 0.16f : 0.19f) * (1 - 0.88f * q) + 0.10f * std::exp(-q * 22); }; tube(wood, trunk(t) - F3{0, i ? 0 : 0.3f, 0}, trunk(u), rad(t), rad(u), 9, bark, 0.6f); }
  if (kind == 0) {
    for (int i = 0; i < 46; i++) {
      float t = 0.30f + 0.70f * (i + r()) / 46, turn = i * 2.39996f + r(-.4f, .4f), wide = 3.5f * std::sqrt(std::max(0.05f, 1 - std::pow((t - 0.52f) / 0.56f, 2.f))) * r(.75f, 1.1f); F3 a = trunk(t * 0.92f), out{std::cos(turn), 0, std::sin(turn)}, b = a + out * (wide * 0.55f) + F3{0, wide * r(.25f, .5f), 0}, c = b + out * (wide * 0.45f) + F3{0, wide * r(.05f, .3f), 0};
      tube(wood, a, b, 0.065f * (1.2f - t), 0.035f * (1.2f - t), 5, bark, 0.4f); tube(wood, b, c, 0.035f * (1.2f - t), 0.01f, 4, bark, 0.5f);
      puffs.push_back({c, r(.65f, 1.05f)}); puffs.push_back({b + F3{r(-.5f, .5f), r(.1f, .6f), r(-.5f, .5f)}, r(.55f, .9f)}); for (int k = 0; k < 2; k++) { F3 e = c + F3{r(-.9f, .9f), r(-.3f, .8f), r(-.9f, .9f)}; tube(wood, b, e, 0.02f, 0.006f, 3, bark, 0.5f); puffs.push_back({e, r(.45f, .8f)}); }
    }
    F3 mid{lean.x * .5f, 6.0f, lean.z * .5f};
    for (int i = 0; i < COUNT; i++) {
      auto& p = puffs[size_t(r() * puffs.size()) % puffs.size()]; F3 d = unit(F3{r(-1, 1), r(-.8f, 1), r(-1, 1)}); float k = std::pow(r(), 0.45f); F3 at = p.at + d * (p.r * k), out = at - mid; out.y *= 0.8f; float deep = std::clamp(std::sqrt(dot(out, out)) / 3.9f, 0.f, 1.f);
      F3 along = unit(d + F3{r(-1, 1), r(-1.2f, .5f), r(-1, 1)}), side = unit(cross(along, unit(F3{r(-1, 1), r(-1, 1), r(-1, 1)}))); F3 n = unit(unit(out) * 0.8f + d * 0.9f + F3{r(-.5f, .5f), r(-.2f, .8f), r(-.5f, .5f)}); float tone = r(.75f, 1.2f), warm = r(.8f, 1.25f);
      leaves.push_back({at, along, side, n, F3{.085f * warm, .150f, .034f} * tone, r(.055f, .085f), std::clamp((0.16f + 0.84f * deep * deep) * (0.62f + 0.38f * k) * (0.75f + 0.25f * d.y), 0.05f, 1.f), 0.62f, unit(unit(out) + d * 0.5f)});
    }
  } else {
    const int RINGS = 26; for (int i = 0; i < RINGS; i++) { float t = 0.10f + 0.88f * i / RINGS, wide = 2.3f * std::pow(1 - t, 0.85f) + 0.12f; int n = 5 + int(r() * 3); for (int k = 0; k < n; k++) {
      float turn = 6.2831853f * (k + r(-.25f, .25f)) / n + i * 1.1f, w = wide * r(.75f, 1.1f); F3 a = trunk(t), b = a + F3{std::cos(turn) * w, -0.22f * w + 0.05f * w * w, std::sin(turn) * w}; tube(wood, a, b, 0.028f * (1.15f - t), 0.006f, 3, bark, 0.3f); puffs.push_back({a, 0}); puffs.push_back({b, w}); } }
    std::vector<float> sum; float all = 0; for (size_t i = 0; i < puffs.size(); i += 2) sum.push_back(all += puffs[i + 1].r * (0.5f + puffs[i + 1].r));
    for (int i = 0; i < COUNT; i++) {
      size_t q = std::lower_bound(sum.begin(), sum.end(), r() * all) - sum.begin(); q = std::min(q, sum.size() - 1); F3 a = puffs[q * 2].at, b = puffs[q * 2 + 1].at, d = b - a; float w = puffs[q * 2 + 1].r, k = std::sqrt(r(.02f, 1.f)); F3 flat = unit(cross(d, F3{0, 1, 0})); float off = r(-1, 1) * 0.30f * w * (1.15f - k); F3 at = a + d * k + flat * off + F3{0, -std::fabs(off) * 0.35f + r(-.06f, .05f), 0};
      F3 along = unit(d * (1 / w) + flat * (off > 0 ? .8f : -.8f) + F3{0, r(-.45f, .15f), 0}), side = unit(cross(along, unit(F3{r(-.6f, .6f), 1, r(-.6f, .6f)}))); F3 n = unit(F3{at.x, 0, at.z} * 0.45f + F3{r(-.4f, .4f), r(.4f, 1.f), r(-.4f, .4f)}); float tone = r(.7f, 1.2f);
      leaves.push_back({at, along, side, n, F3{.038f, .075f, .030f} * tone, r(.07f, .11f), std::clamp(0.12f + 0.88f * k * k, 0.05f, 1.f), 0.30f, unit(unit(F3{at.x, 0, at.z}) + F3{0, 0.5f, 0})});
    }
  }
  Builder b; simplify_all(b, std::move(wood), pool); for (auto& c : b.model.clusters) c.up_error = std::min(c.up_error, 0.3f), c.up_radius = std::min(c.up_radius, 12.f);  // wood thinner than a pixel is left out
  std::vector<int> items(leaves.size()); for (size_t i = 0; i < items.size(); i++) items[i] = int(i); std::vector<std::pair<int, int>> runs; divide(items, 0, COUNT, 64, 0.5f, [&](int i) { return leaves[i].at; }, runs);
  struct Bunch { std::vector<Leaf> leaves; Builder::Work w; }; auto add = [&](Bunch& u, bool first) { u.w.faces.clear(); for (auto& l : u.leaves) put_leaf(u.w.faces, l); float least = 1e9f; for (auto& l : u.leaves) least = std::min(least, l.size); u.w.ball = Builder::ball_of(u.w.faces); if (first) u.w.own = u.w.ball, u.w.error = 0; b.add(u.w, least < 0.5f); };
  std::vector<Bunch> now; for (auto [p, q] : runs) { Bunch u; for (int i = p; i < q; i++) u.leaves.push_back(leaves[items[i]]); add(u, true); now.push_back(std::move(u)); }
  while (now.size() > 1 || now[0].leaves.size() > 28) {  // divide() keeps neighbours next to each other, so pairs are near
    std::vector<Bunch> next; bool one = now.size() == 1;
    for (size_t i = 0; i < now.size(); i += 2) {
      Bunch u; std::vector<Leaf> both = now[i].leaves; std::vector<Ball> balls{now[i].w.own, now[i].w.ball}; float error = now[i].w.error; if (!one && i + 1 < now.size()) { auto& o = now[i + 1]; both.insert(both.end(), o.leaves.begin(), o.leaves.end()); balls.push_back(o.w.own); balls.push_back(o.w.ball); error = std::max(error, o.w.error); }
      Dice pickr{mix(i * 7919 + both.size() + size_t(error * 1e6f))}; for (size_t k = 0; k + 1 < both.size(); k += 2) { size_t c = k + (both[k + 1].sky + pickr(-.3f, .3f) > both[k].sky); Leaf l = both[c], o = both[c ^ 1]; l.sky = (l.sky + o.sky) * 0.5f; l.color = (l.color + o.color) * 0.5f; l.normal = unit(l.normal + o.normal); l.out = unit(l.out + o.out);
        // Far leaves become scales that lie on the crown and close it: broader, turned outward, with less area lost behind each other.
        float slim = std::min(l.slim * 1.15f, 0.7f); l.size = std::sqrt((l.size * l.size * l.slim + o.size * o.size * o.slim) * 0.93f / slim); l.slim = slim; F3 along = unit(l.along - l.out * (dot(l.along, l.out) * 0.15f)); l.side = l.side - l.out * (dot(l.side, l.out) * 0.15f); l.side = unit(l.side - along * dot(l.side, along)); l.along = along; u.leaves.push_back(l); }
      float size = 0; for (auto& l : u.leaves) size = std::max(size, l.size); Ball ball = around(balls); error = std::max(error * 1.05f, size * 0.26f); b.replaced_by(now[i].w, ball, error); if (!one && i + 1 < now.size()) b.replaced_by(now[i + 1].w, ball, error); u.w.own = ball; u.w.error = error; add(u, false); next.push_back(std::move(u));
    }
    now = std::move(next);
  }
  b.finish(); return std::move(b.model);
}
}  // namespace cw::tri
