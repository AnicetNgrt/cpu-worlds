// What we know about empty space. Every answer "the nearest surface is d metres from p" means: the ball of radius d
// around p is empty. A player may only be inside such balls, so late or missing answers can stop it, never let it through.
#pragma once
#include <array>
#include "vec.h"
namespace play {
struct Ball {
  Vec p, n;          // the asked point, and the way out from the nearest surface
  double d = 0, t = 0;
  double closing = 0;  // m/s: how fast something that moves could shrink it
  Vec speed;         // of the surface, when it moves: the ball goes with it
  uint32_t kind = 0; // as in CpuwAnswer
  // Water never stops anybody. An answer "water, d metres" only says that nothing solid is nearer than d.
  double bed = 0;    // metres from p down to the ground under water, 0: no water here
  double level = 0;  // the water's surface as metres from the planet's centre, 0: not seen
  Vec flow;          // speed of the water
  Vec centre(double now) const { return p + speed * (now - t); }
  double free(double now) const { return d - closing * std::fabs(now - t); }
  double height(Vec q, double now) const {  // distance from q to the nearest surface, taken as flat
    Vec c = q - centre(now); double l = length(c); if (kind == 2) return d - l;
    return std::clamp(d + dot(n, c), d - l, d + l);
  }
};
struct Air {
  std::array<Ball, 96> balls; size_t next = 0, count = 0;
  void add(const Ball& b) {  // where nothing moves, in place of an older answer from almost the same spot. Else of the oldest
    if (b.closing == 0 && length(b.speed) == 0) for (Ball& o : std::span(balls.data(), count)) if (Vec c = o.p - b.p; dot(c, c) < 1e-4 * o.d * o.d && o.t <= b.t && o.closing == 0) { o = b; return; }
    balls[next] = b; next = (next + 1) % balls.size(); if (count < balls.size()) count++;
  }
  void clear() { next = count = 0; }
  std::span<const Ball> all() const { return {balls.data(), count}; }

  struct Way { double length; const Ball* last; bool inside; };
  // How far a ball of radius r can go from `from` along `dir` through space known to be empty, at most `want`.
  // Such a ball may dip into water, or nobody could get out of a puddle.
  // Not strict: do not count what moving things could have done since the answer.
  Way way(Vec from, Vec dir, double want, double r, double now, bool strict = true) const {
    struct Near { Vec c; double r2; const Ball* b; }; std::array<Near, 96> near; size_t n = 0;
    for (const Ball& b : all()) {
      double f = (strict ? b.free(now) : b.d) - (b.kind == 2 ? std::min(r, 0.03) : r); if (f <= 0) continue;
      Vec c = from - b.centre(now); double reach = f + want;
      if (dot(c, c) < reach * reach) near[n++] = {c, f * f * (1 + 1e-9), &b};
    }
    Way w{0, nullptr, false};
    for (int step = 0; step < 64; step++) {
      double best = w.length; const Ball* by = nullptr;
      for (size_t i = 0; i < n; i++) {
        Vec c = near[i].c + dir * w.length; double cc = dot(c, c); if (cc > near[i].r2) continue;
        w.inside = true;
        double along = dot(c, dir), out = w.length - along + std::sqrt(along * along + near[i].r2 - cc);
        if (out > best) best = out, by = near[i].b;
      }
      if (by) w.last = by;
      if (best >= want) { w.length = want; return w; }
      if (best - w.length < 1e-5 + 1e-4 * want) { w.length = best; return w; }
      w.length = best * (1 - 1e-12);
    }
    return w;
  }
  bool tells(const Ball& b, Vec q, double now) const { return length(q - b.centre(now)) < 0.6 * std::fabs(b.d) + 0.02 + length(b.speed) * std::fabs(now - b.t); }  // is its surface flat enough from q
  // The surface that leaves least room at q, among those seen from close by and just now.
  const Ball* tightest(Vec q, double now) const {
    const Ball* best = nullptr; double least = INFINITY;
    for (const Ball& b : all()) {
      if (b.kind == 2 || std::fabs(now - b.t) > 0.15 || !tells(b, q, now)) continue;
      if (double h = b.height(q, now); h < least) least = h, best = &b;
    }
    return best;
  }
  const Ball* water(Vec q, double now, bool surface) const {  // the closest answer that knows about water, or about its surface
    const Ball* best = nullptr; double least = INFINITY; Vec u = unit(q);
    for (const Ball& b : all()) {
      if (surface && b.level == 0) continue;
      Vec c = q - b.p; double off = length(without(c, u)) + 0.02 * std::fabs(dot(c, u)) + 2 * std::fabs(now - b.t); if (off < least) least = off, best = &b;
    }
    return best;
  }
  const Ball* nearest(Vec q, double now) const {  // the answer that says most about q
    const Ball* best = nullptr; double least = INFINITY;
    for (const Ball& b : all()) {
      double c = length(q - b.centre(now)) / (std::fabs(b.d) + 0.05) + 0.2 * std::fabs(now - b.t); if (c < least) least = c, best = &b;
    }
    return best;
  }
  double room(Vec q, double now) const {  // metres from q to the nearest solid, as far as known. Close to water only the empty balls tell
    const Ball* b = nearest(q, now); if (!b) return 0;
    double most = b->height(q, now); if (b->kind == 2) for (const Ball& o : all()) most = std::max(most, o.d - length(q - o.centre(now)));
    return std::max(most, 0.);
  }
};
}  // namespace play
