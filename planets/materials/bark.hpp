// Bark of a trunk or branch, 16 spots at a time. It tears as the wood inside grows: young stems are smooth, old ones deeply furrowed.
#pragma once
#include "material.hpp"
namespace cw::material {
enum BarkKind { FURROWED, SCALY, SMOOTH };  // oak, willow, spruce trunk; pine, plane; birch, beech
struct Bark {
  F pixel;               // width of the pixel on the bark, m
  F turn, along;         // -0.5 to 0.5 around the stem from any mark, and m along it
  F radius;              // m
  F red, green, blue;    // mean colour, as `bark` in plants/species.def
};
struct BarkLook { F red, green, blue, slope_around, slope_along, height, open, roughness, slope_variance; };  // height in m; open: multiply light from sun and sky by it
namespace detail {
inline void bark_on(const Bark& s, BarkKind kind, bool other, BarkLook& out) {
  const F zero = f(0), one = f(1), per_m = 1 / s.pixel; F turn = s.turn; if (other) turn = turn < 0 ? turn + 1.5f : turn + 0.5f;  // the same bark, cut open on the other side
  Frame g{}; g.sure = g.uu = g.vv = g.lean = one; const F u = turn * s.radius * (6.2832f * 2048) + (other ? 1e5f : 0.f), v = s.along * 2048, wu = whole(u), wv = whole(v);
  g.u = __builtin_convertvector(wu, I); g.v = __builtin_convertvector(wv, I); g.fu = u - wu; g.fv = v - wv; turn_all(g, one);
  Rough r{}; F tone = one, seen = zero, dark = zero, h1 = zero, h2 = zero, height = zero; const F old = step(s.radius, 0.02f, 0.25f), coarse = kind == SMOOTH ? f(0.15f) : 0.25f + 0.5f * old;
  Rough by[8]; by[0] = r;
  for (int n = 0; n < 7; n++) {
    const int k = n - 10; const float c = cell_size(k); const F w = step(c * per_m, 1.5f, 3.5f); if (any(w > 0)) { const Rough h = facets(g, k, r); const F a = w * STEEP[n]; r.s1 += h.s1 * a; r.s2 += h.s2 * a; r.height += h.height * a * c; r.p1 += h.p1 * w * c * 0.45f; r.p2 += h.p2 * w * c * 0.45f; tone *= 1 + 0.25f * h.height * w; }
    seen += STEEP[n] * STEEP[n] * FACET_SLOPE * w * w; by[n + 1] = r;
  }
  h1 = r.s1 * coarse; h2 = r.s2 * coarse; height = r.height * coarse; const F all = LOOSE_FACES * coarse * coarse; seen *= coarse * coarse;
  // Fresh flakes are redder. Ridges or scales get wider as the stem grows, in steps, two sizes at a time.
  const F size_k = clamp(log2(s.radius + 0.002f) * 0.7f - (kind == SCALY ? 2.7f : 2.8f), -9, -3), lower = whole(size_k), next_share = size_k - lower; const bool scaly = kind == SCALY; const float deep = kind == SMOOTH ? 0.f : 1.f, unseen_dark = scaly ? 0.28f : 0.41f, unseen_loss = scaly ? 0.118f : 0.185f; F open = one, hue = zero;
  for (int k = -9; k <= -2; k++) {
    const F part = (lower == float(k) ? 1 - next_share : lower + 1 == float(k) ? next_share : zero) * deep * step(s.radius, 0.01f, 0.05f); if (!any(part > 0)) continue;
    const float c = cell_size(k); const F w = visible(c * per_m); open *= 1 - unseen_loss * part * (1 - w); dark += unseen_dark * part * (1 - w); if (!any(part * w > 0)) continue;
    const Rough& torn = by[std::max(0, std::min(k + 10, 7))]; const Plates t = plates(upright(g, k, I{} - 1, scaly ? 1 : 2), k, 211, torn);
    const float wide = scaly ? 0.13f : 0.26f, high = scaly ? 0.14f : 0.34f; const F x = clamp(t.edge / wide, 0, 1), side = 6 * x * (1 - x) * (high / wide) * part * w, up = x * x * (3 - 2 * x), stretch = f(scaly ? 0.5f : 0.25f);
    h1 += side * t.to1; h2 += side * t.to2 * stretch; height += up * high * c * part * w; dark += (1 - up) * part * w; tone *= 1 + (scaly ? 0.7f : 0.3f) * (t.a - 0.5f) * part * w; hue += (scaly ? 0.6f : 0.15f) * (t.b - 0.5f) * up * part * w; open *= 1 - part * w * (1 - up) * (scaly ? 0.75f : 0.55f);
  }
  if (kind == SMOOTH) {  // breathing pores: short dark lines around the stem
    Frame side = g; side.u = g.v; side.v = g.u; side.fu = g.fv; side.fv = g.fu;
    for (int k = -8; k <= -7; k++) { const F w = visible(cell_size(k) * per_m); if (!any(w > 0)) continue; const Plates t = plates(upright(side, k, I{} - 1), k, 223, by[1]); const F line = step(t.a * t.other, 0.45f, 0.65f) * step(t.edge, 0.2f, 0.08f) * w; tone *= (1 - 0.55f * line) * (1 + 0.06f * line); h1 += t.to2 * line * 0.2f; h2 += t.to1 * line * 0.2f; }
  }
  // Furrows keep their dark cork; the ridges are bleached by the sun.
  const F light = tone * (1 + 0.10f * deep - 0.45f * dark); const Shade soft = shade(all, seen, one);
  out = {s.red * light * (1 + hue), s.green * light * (1 - 0.05f * dark), s.blue * light * (1 - 0.15f * dark) * (1 - hue), h1, h2, height, open * soft.sky, f(0.85f), all - seen};
}
}  // namespace detail
inline void bark(const Bark& s, BarkKind kind, BarkLook& out) {
  using namespace detail; bark_on(s, kind, false, out); const F t = step(size(s.turn), 0.42f, 0.48f); if (!any(t > 0)) return;
  BarkLook b; bark_on(s, kind, true, b); const F w = clamp(t * 3 - 1 + clamp((b.height - out.height) * 60, -1, 1), 0, 1);
  F *to = &out.red, *from = &b.red; for (size_t n = 0; n < sizeof(BarkLook) / sizeof(F); n++) to[n] = mix(to[n], from[n], w);
}
}  // namespace cw::material
