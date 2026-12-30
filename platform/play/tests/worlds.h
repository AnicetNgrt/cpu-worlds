// Small worlds with exact answers: open ground, hills, boxes, thin walls, stairs, caves, floors that move, water.
#pragma once
#include <random>
#include "../vec.h"
namespace play {
struct Hit { double d; Vec n; uint32_t kind; Vec v; double bed = 0; CpuwAnswer answer(uint32_t id) const { return {id, kind, d, {n.x, n.y, n.z}, {float(v.x), float(v.y), float(v.z)}, float(bed)}; } };  // local: x east, y up, z south
struct Box { Vec c, h; Vec swing; double pace = 0, phase = 0; Vec at(double t) const { return c + swing * std::sin(pace * t + phase); } Vec speed(double t) const { return swing * (pace * std::cos(pace * t + phase)); } };
struct Pipe { Vec a, b; double r; };

struct World {
  enum Kind { SPHERE, HILLS, BOXES, WALLS, STAIRS, CAVES, MOVING, WATER, KINDS };
  static constexpr const char* NAMES[] = {"bare sphere", "hills", "boxes", "thin walls", "stairs", "caves", "moving floors", "water"};
  Kind kind; int planet; double radius; Vec up, east, north; std::vector<Box> boxes; std::vector<Pipe> pipes; double wave[6][4], ground = 0; Vec start;

  World(Kind k, int planet, double radius, std::mt19937_64& g) : kind(k), planet(planet), radius(radius) {
    auto r = [&](double a, double b) { return std::uniform_real_distribution<>(a, b)(g); };
    up = unit(Vec{r(-1, 1), r(-1, 1), r(-1, 1)}); east = east_of(up); north = cross(up, east); start = {0, 1.7, 0};
    for (auto& w : wave) { double l = r(4, 60), a = r(0, 2 * PI); w[0] = 2 * PI / l * std::cos(a); w[1] = 2 * PI / l * std::sin(a); w[2] = r(0, 2 * PI); w[3] = l * r(0.01, 0.05); }
    if (kind == BOXES) for (int i = 0; i < 24; i++) { Vec h{r(.1, 4), r(.05, 5), r(.1, 4)}; boxes.push_back({{r(-14, 14), h.y * r(0, 2), r(-14, 14)}, h, {}}); }
    if (kind == WALLS) for (int i = 0; i < 24; i++) { bool x = r(0, 1) < .5; boxes.push_back({{std::round(r(-6, 6)) * 1.5, r(0, 3), std::round(r(-6, 6)) * 1.5}, {x ? .01 : r(.5, 3), r(.5, 3), x ? r(.5, 3) : .01}, {}}); }
    if (kind == STAIRS) for (int i = 0; i < 16; i++) { double s = r(.1, .25); for (int j = 0; j < 1; j++) boxes.push_back({{0, s * (i + 1) / 2, -1.5 - .3 * i - 1.5}, {1.5, s * (i + 1) / 2, .15 + 1.5 * (i == 15)}, {}}); }
    if (kind == STAIRS) { double s = r(.1, .25); for (int i = 0; i < 16; i++) boxes[i].h.y = boxes[i].c.y = s * (i + 1) / 2, boxes[i].c.z = -2 - .3 * i; }
    if (kind == CAVES) { Vec a{0, 1, 0}; for (int i = 0; i < 14; i++) { Vec b = a + Vec{r(-5, 5), i < 3 ? r(-4, -1) : r(-2, 1.5), r(-5, 5)}; b.y = std::min(b.y, 0.); pipes.push_back({a, b, r(.9, 2.2)}); a = r(0, 1) < .3 ? a : b; } }
    if (kind == MOVING) for (int i = 0; i < 8; i++) { bool lift = r(0, 1) < .4; double x = i * 5 - 17.5;
        boxes.push_back({{x, lift ? 3. : r(0, 2), r(-3, 3)}, {2, .15, 2}, lift ? Vec{0, 2.9, 0} : Vec{r(-1, 1) * 6, 0, r(-1, 1) * 6}, r(.2, .8), r(0, 6)}); }
    if (kind == WATER) {  // islands, shallows and sea, with blocks on the bottom that may stand out
      ground = -std::exp(r(-1, 3)); for (int i = 0; i < 12; i++) { Vec h{r(.1, 3), r(.05, 3), r(.1, 3)}, c{r(-12, 12), 0, r(-12, 12)}; c.y = hill(c.x, c.z) + h.y * r(0, 2); boxes.push_back({c, h, {}}); }
    }
    do start = {r(-10, 10), kind == WATER ? r(ground, 6) : r(1.8, 6), r(-10, 10)}; while (kind != CAVES && hit(start, 0, false).d < .4);
    if (kind == CAVES) { auto& p = pipes[size_t(r(0, 13.99))]; start = p.a + (p.b - p.a) * r(0, 1); }
  }
  double hill(double x, double z) const { double y = ground; for (auto& w : wave) y += w[3] * std::sin(w[0] * x + w[1] * z + w[2]); return y; }
  Hit hit(Vec p, double t, bool water = true) const {  // water: as the engine answers. Without: how far it is to something solid
    Hit h{p.y, {0, 1, 0}, 1, {}};
    if (kind == HILLS || kind == WATER) {
      Vec q{p.x, hill(p.x, p.z), p.z}, n{0, 1, 0}; double dy = p.y - q.y;
      for (int i = 0; i < 12; i++) {  // slide to the nearest point
        n = {0, 1, 0}; for (auto& w : wave) { double k = w[3] * std::cos(w[0] * q.x + w[1] * q.z + w[2]); n.x -= k * w[0]; n.z -= k * w[1]; }
        n = unit(n); Vec off = without(p - q, n); q.x += .6 * off.x; q.z += .6 * off.z; q.y = hill(q.x, q.z);
      }
      double d = length(p - q); h = {std::min(d, std::fabs(dy)) * (dy < 0 ? -1 : 1), n, 1, {}};
      if (dy > 6) h.d = std::min(h.d, dy * .7);
    }
    if (kind == CAVES) for (auto& c : pipes) {
        Vec ab = c.b - c.a, q = c.a + ab * std::clamp(dot(p - c.a, ab) / dot(ab, ab), 0., 1.); double l = length(p - q);
        if (c.r - l > h.d) h = {c.r - l, l > 1e-9 ? (q - p) * (1 / l) : Vec{0, 1, 0}, 1, {}};
      }
    for (auto& b : boxes) {
      Vec q = p - b.at(t), a{std::fabs(q.x) - b.h.x, std::fabs(q.y) - b.h.y, std::fabs(q.z) - b.h.z}, n; double d;
      auto sign = [](double v) { return v < 0 ? -1. : 1.; };
      if (a.x <= 0 && a.y <= 0 && a.z <= 0) { d = std::max({a.x, a.y, a.z}); n = d == a.x ? Vec{sign(q.x), 0, 0} : d == a.y ? Vec{0, sign(q.y), 0} : Vec{0, 0, sign(q.z)}; }
      else { Vec o{std::max(a.x, 0.) * sign(q.x), std::max(a.y, 0.) * sign(q.y), std::max(a.z, 0.) * sign(q.z)}; d = length(o); n = o * (1 / d); }
      if (d < h.d) h = {d, n, b.pace ? 4u : 3u, b.speed(t)};
    }
    if (kind == WATER && water) {
      double under = hill(p.x, p.z);
      for (auto& b : boxes) if (double top = b.c.y + b.h.y; std::fabs(p.x - b.c.x) < b.h.x && std::fabs(p.z - b.c.z) < b.h.z && top <= p.y) under = std::max(under, top);
      if (under < 0 && p.y > under) h.bed = p.y - under;
      if (p.y > 0 && p.y < h.d) h.d = p.y, h.n = {0, 1, 0}, h.kind = 2;
    }
    return h;
  }
  Vec local(Vec p) const { double r = length(p); return {dot(p, east) * radius / r, r - radius, -dot(p, north) * radius / r}; }
  Vec out(Vec v) const { return east * v.x + up * v.y - north * v.z; }   // a direction
  Vec place(Vec l) const { return unit(up * radius + out({l.x, 0, l.z})) * (radius + l.y); }
  Hit ask(Vec p, double t, bool water = true) const { Hit h = hit(local(p), t, water); h.n = out(h.n); h.v = out(h.v); return h; }
  std::vector<Mover> movers(double t) const {
    std::vector<Mover> m; uint32_t id = 1000;
    for (auto& b : boxes) if (b.pace) {
      Vec c = place(b.at(t)), v = out(b.speed(t)); Mover o{}; o.body = {id++, 9, {c.x, c.y, c.z}, {0, 0, 0, 1}, {float(v.x), float(v.y), float(v.z)}, 0}; o.radius = float(length(b.h)); o.planet = planet; m.push_back(o);
    }
    return m;
  }
};
}  // namespace play
