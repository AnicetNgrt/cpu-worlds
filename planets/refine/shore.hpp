// The strip between deep water and the soil, as one profile: bars, trough, beach face, crest, dune and grass on sand; platform and cliff on rock.
// It is a function of the distance to the still water line, which the simulation in simulate/coast.cpp stores as a smooth layer.
// Every level draws the same profile averaged over its own cells, so a child adds only what its parent was too coarse to show.
// All of it works on 16 cells at once; rows are multiples of 16 long. Rules and sources: rules/pelagos.md, "Coasts and water".
#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include "../materials/vector.hpp"
#include "../state/tile.hpp"
namespace cw::shore {
using namespace material; using namespace material::detail;
inline constexpr float REACH = 1500;  // m from the water line; beyond it nothing here applies

// What the rule reads: the layers of these names.
inline constexpr int FIELDS = 6;
struct Row { const float *distance, *wash, *beach, *cliff, *tide, *hardness; int n; };
CW_IN F at(const float* p, int i) { F v; __builtin_memcpy(&v, p + i, sizeof v); return v; }
CW_IN void put(float* p, int i, F v) { __builtin_memcpy(p + i, &v, sizeof v); }

inline float ramp(float v, float a, float b) { float t = std::clamp((v - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
CW_IN F ramp(F v, F a, F b) { F t = clamp((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
CW_IN F hill(F v) { F t = hi(1 - 0.25f * v * v, f(0)); t *= t; return t * t; }  // close to exp(-v * v), but it ends at 2

// Sand. At sea Dean's curve with two bars where storm and usual waves break; on land the beach face up to the crest, then a dune that wind built from the dry sand.
struct Beach {
  static constexpr float A = 0.115f, FACE = 0.075f, FROM = 1.0682f, START = 0.12017f;  // Dean's factor for 0.3 mm sand, m^(1/3); slope of the face; where Dean's curve is as steep as the face, m; its depth there
  F wash, bar, crest, foot, dune;  // reach of the waves, m; distances from the water line in m: outer bar; on land beach crest, dune foot, dune top
  CW_IN explicit Beach(F reach) { wash = hi(reach, f(0.3f)); F q = 0.9f / A * wash; bar = q * root(q); crest = wash / FACE; foot = crest + 12 + 5 * wash; dune = foot + 6 * wash; }
  CW_IN F dune_height(F x) const { const F d = x - dune; return 1.3f * wash * hill(d / (wash * (d < 0 ? f(3.3f) : f(9)))) * ramp(x, crest, dune); }  // steep toward the sea, gentle behind; it ends in the land
  CW_IN F height(F s) const {
    const F q = s / bar, x = -s, rise = FACE * x, flat = wash - 0.012f * lo(hi(x - crest, f(0)), foot - crest);
    const F sea = START - A * exp2(log2(hi(s, f(0)) + FROM) * (2 / 3.f)) + wash * (0.20f * hill((q - 1) * 6.25f) - 0.12f * hill((q - 0.70f) * 6.25f) + 0.10f * hill((q - 0.32f) * 17.4f) - 0.07f * hill((q - 0.198f) * 17.4f));
    return s > 0 ? sea : 0.5f * (rise + flat - root((rise - flat) * (rise - flat) + 0.02f)) + dune_height(x);  // round crest
  }
};

// Rock. A platform near low water, then a cliff as steep as its rock can stand. The steps of its layers come from rock.hpp.
struct Cliff {
  F low, steep, top;
  CW_IN Cliff(F cliff, F tide, F hardness) : low(-0.3f * tide), steep(0.8f + 5 * hardness * hardness), top(hi(cliff, f(0.5f))) {}
  CW_IN F height(F s) const {
    const F up = low - steep * s, round = 0.05f * top;
    return up > low ? 0.5f * (up + top - root((up - top) * (up - top) + round * round)) : low - clamp(0.02f * s, 0, 8);
  }
};

inline int samples(float width) { return width > 2 ? 4 : 1; }  // below 2 m a cell is finer than anything in the profile

// Height of the profile above still water, averaged over a cell `width` metres wide. `dune` gets the share of the dune in it: sand from the wind, which a simulation of waves does not know.
inline void height(const Row& r, float width, float* out, float* dune = nullptr) {
  const int N = samples(width); const float part = 1.f / float(N);
  for (int i = 0; i < r.n; i += LANES) {
    const F s0 = at(r.distance, i), near = 1 - step(size(s0), 0.6f * REACH, REACH), sand = clamp(at(r.beach, i), 0, 1), rock = 1 - sand; F sum{}, blown{};
    if (any(near > 0)) for (int n = 0; n < N; n++) {
      const F s = s0 + width * ((float(n) + 0.5f) * part - 0.5f);
      if (any(sand > 0)) { const Beach b(at(r.wash, i)); sum += sand * hi(b.height(s), f(-40)); if (dune) blown += sand * b.dune_height(-s); }
      if (any(rock > 0)) sum += rock * Cliff(at(r.cliff, i), at(r.tide, i), at(r.hardness, i)).height(s);
    }
    put(out, i, sum * part * near); if (dune) put(dune, i, blown * part * near);
  }
}

template <class T> struct Sixteen { typedef T type __attribute__((vector_size(LANES * sizeof(T)))); };
// Changes one row of a layer: change(cell, value) gives the new value.
template <class G> void each(Tile& t, L l, int start, int n, G change) {
  const LayerInfo& about = info(l); const float scale = float(about.scale), per = float(1 / about.scale), offset = float(about.offset);
  auto work = [&](auto kind) {
    using T = decltype(kind); T* v = t.raw<T>(l) + start; using Few = typename Sixteen<T>::type;
    for (int i = 0; i < n; i += LANES) {
      Few few; __builtin_memcpy(&few, v + i, sizeof few); F now = change(i, __builtin_convertvector(few, F) * scale + offset);
      if constexpr (std::is_same_v<T, float>) few = now; else few = __builtin_convertvector(__builtin_convertvector(whole(clamp((now - offset) * per, std::numeric_limits<T>::min(), std::numeric_limits<T>::max()) + 0.5f), I), Few);
      __builtin_memcpy(v + i, &few, sizeof few);
    }
  };
  switch (about.type) { case Stored::f32: work(float()); break; case Stored::u8: work(uint8_t()); break; case Stored::i8: work(int8_t()); break; case Stored::u16: work(uint16_t()); break; case Stored::i16: work(int16_t()); break; }
}

// `finer`: the cells come from a parent that this rule has dressed already, so bare rock only moves what is left to its place.
// Gives a row of cells what lies on the ground here. Each value changes over the width that made it: wash, wind and years without waves. The ground must be final.
inline void dress(Tile& t, int start, const Row& r, float width, bool finer) {
  thread_local std::vector<float> v; const int n = r.n, N = samples(width); const float part = 1.f / float(N), base = float(t.base); v.resize(size_t(n) * 8);
  float *share = v.data(), *wet = share + n, *grain = wet + n, *loose = grain + n, *plants = loose + n, *soil = plants + n, *kept = soil + n, *height = kept + n; const float* ground = t.raw<float>(L::ground) + start;
  bool touched = false;
  for (int i = 0; i < n; i += LANES) {
    const Beach b(at(r.wash, i)); const Cliff c(at(r.cliff, i), at(r.tide, i), at(r.hardness, i)); const F here = at(ground, i) + base, sand = clamp(at(r.beach, i), 0, 1), high = 0.5f * at(r.tide, i), behind = b.dune + 25 + 12 * b.wash, rocky = hi(c.top / c.steep, 6 * b.wash);
    F sum[6] = {}; put(height, i, here); touched |= any(size(at(r.distance, i)) < REACH);
    for (int k = 0; k < N; k++) {
      const F s = at(r.distance, i) + width * ((float(k) + 0.5f) * part - 0.5f), x = -s, z = N > 1 ? b.height(s) : here, old = ramp(x, b.dune, behind);
      sum[0] += sand * (s > 0 ? 1 - step(s, 0.5f * REACH, REACH) : 1 - old);  // soil takes over behind the dune
      sum[1] += s > 0 ? f(1) : 0.04f + 0.96f * (1 - ramp(z, high * 0.6f, high + 0.55f * b.wash)) * (1 - ramp(x, 0.7f * b.crest, b.foot));  // no wave gets past the crest
      sum[2] += -1.7f + 1.2f * hill(s / (0.4f * b.crest)) - 0.6f * ramp(x, b.crest, b.foot) - 1.6f * ramp(s, b.bar, 6 * b.bar);  // coarse where waves break on the beach, fine in dunes and deep water
      sum[3] += 2 + 1.3f * b.wash * ramp(x, b.crest, b.dune); sum[4] += 0.75f * ramp(x, b.foot - 3, b.dune + 8); sum[5] += 0.12f * old;
    }
    for (int k = 0; k < 6; k++) put(share + k * n, i, sum[k] * part);
    auto covered = [&](float wide) { F all{}; for (int k = 0; k < 4; k++) { const F s = at(r.distance, i) + wide * (float(k) * 0.25f - 0.375f); all += 0.25f * (s > 0 ? step(s, 60, 400) : ramp(-s, rocky * 0.8f, rocky * 1.3f + 1)); } return 1 - (1 - sand) * (1 - all); };
    const F now = covered(width); put(kept, i, finer ? lo(now / hi(covered(2 * width), f(0.02f)), f(4)) : now);
  }
  if (!touched) return;
  auto give = [&](L l, const float* to) { each(t, l, start, n, [=](int i, F now) { return mix(now, at(to, i), at(share, i)); }); };
  auto same = [&](L l, float to) { each(t, l, start, n, [=](int i, F now) { return mix(now, f(to), at(share, i)); }); };
  auto keep = [&](L l, const float* to) { each(t, l, start, n, [=](int i, F now) { return mix(now, at(to, i), at(share, i)) * at(kept, i); }); };  // waves and falling rock keep the cliff bare
  give(L::wetness, wet); give(L::grain, grain); keep(L::loose, loose); keep(L::soil, soil); keep(L::cover, plants); same(L::sorting, 0.9f); same(L::roundness, 0.8f); same(L::plant_height, -1.5f); same(L::lichen, 0);
  const float* d = r.distance;
  each(t, L::plant, start, n, [=](int i, F now) { return at(share, i) > 0.5f ? (at(d, i) > 0 ? f(0) : f(14)) : now; });
  each(t, L::cause, start, n, [=](int i, F now) { const F s = at(d, i); return at(share, i) > 0.5f ? (s > 400 ? f(15) : s < -60 ? f(13) : f(12)) : size(s) < 60 ? f(11) : now; });  // sea floor, wind, beach; waves
  each(t, L::cause2, start, n, [=](int i, F now) { return at(share, i) > 0.5f ? f(11) : now; });
}
}  // namespace cw::shore
