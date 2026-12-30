// The strip between deep water and the soil, as one profile: bars, trough, beach face, crest, dune and grass on sand; platform and cliff on rock.
// It is a function of the distance to the still water line. refine() finds that line in the ground of every level; how high waves wash and
// where sand gathers come from simulate/coast.cpp.
// Every level draws the same profile averaged over its own cells, so a child adds only what its parent was too coarse to show.
// All of it works on 16 cells at once; rows are multiples of 16 long. Rules and sources: rules/pelagos.md, "Coasts and water".
#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include "../../game/scene/render/materials/strand.hpp"
#include "../state/tile.hpp"
namespace cw::shore {
// What the rule reads: the layers of these names.
inline constexpr int FIELDS = 6;
struct Row { const float *distance, *wash, *beach, *cliff, *tide, *hardness; int n; };
CW_IN F at(const float* p, int i) { F v; __builtin_memcpy(&v, p + i, sizeof v); return v; }
CW_IN void put(float* p, int i, F v) { __builtin_memcpy(p + i, &v, sizeof v); }

CW_IN Shore read(const Row& r, int i) { return {at(r.wash, i), at(r.beach, i), at(r.cliff, i), at(r.tide, i), at(r.hardness, i)}; }
inline float fade(float distance) { return 1 - ramp(std::fabs(distance), 0.6f * REACH, REACH); }

inline constexpr float WIDEST = 250;  // m, cells wider than this cannot show a shore
inline int samples(float width) { return width > 100 ? 8 : width > 2 ? 4 : 1; }  // below 2 m a cell is finer than anything in the profile

// Height of the profile above still water, averaged over a cell `width` metres wide. It holds within REACH and must be faded out there. `dune` gets the share of the dune in it: sand from the wind, which a simulation of waves does not know.
inline void height(const Row& r, float width, float* out, float* dune = nullptr) {
  const int N = samples(width); const float part = 1.f / float(N);
  for (int i = 0; i < r.n; i += LANES) {
    const F s0 = at(r.distance, i); F sum{}, blown{};
    if (any(size(s0) < REACH + 6 * width)) { const Shore v = read(r, i); for (int n = 0; n < N; n++) { const F s = s0 + width * ((float(n) + 0.5f) * part - 0.5f); sum += v.height(s); if (dune) blown += v.sand * (1 - v.high) * v.b.dune_height(-s); } }
    put(out, i, size(s0) < REACH + 6 * width ? sum * part : f(0)); if (dune) put(dune, i, blown * part);
  }
}
inline void sandy(const Row& r, float* out) { for (int i = 0; i < r.n; i += LANES) put(out, i, read(r, i).sandy(at(r.distance, i))); }

// Distance to the line where `z` changes its sign, in cells, for a square of P x P cells: exact up to 2, never more. Same sign as -z: positive at sea.
// The line is straight inside each square between four middles. Cells closer than 2 to the edge stay unset.
template <int P> void trace(const float* z, float* out) {
  static thread_local std::vector<float> ends(P * P * 8); constexpr float FAR = 1e3f; const auto part = [&](int k) { return &ends[size_t(k * P * P)]; };
  for (int y = 0; y < P - 1; y++) for (int x = 0; x < P - 1; x++) {
    const int i = y * P + x; const float a = z[i], b = z[i + 1], c = z[i + P], d = z[i + P + 1]; float px[4], py[4]; int n = 0;
    auto cross = [&](float from, float to, float x0, float y0, float x1, float y1) { if ((from < 0) != (to < 0)) { const float t = from / (from - to); px[n] = x0 + (x1 - x0) * t, py[n++] = y0 + (y1 - y0) * t; } };
    cross(a, b, 0, 0, 1, 0); cross(b, d, 1, 0, 1, 1); cross(d, c, 1, 1, 0, 1); cross(c, a, 0, 1, 0, 0);
    for (int k = 0; k < 2; k++) { const bool line = 2 * k < n; part(4 * k)[i] = line ? px[2 * k] : FAR; part(4 * k + 1)[i] = line ? py[2 * k] : FAR; part(4 * k + 2)[i] = line ? px[2 * k + 1] : FAR; part(4 * k + 3)[i] = line ? py[2 * k + 1] : FAR; }
  }
  for (int y = 2; y < P - 2; y++) for (int x = 2; x < P - 2; x += LANES) {
    const int first = std::min(x, P - 2 - LANES), i = y * P + first; F best = f(4);  // squared
    for (int v = -2; v < 2; v++) for (int u = -2; u < 2; u++) for (int k = 0; k < 2; k++) {
      const int j = i + v * P + u; const F ax = at(part(4 * k), j) + float(u), ay = at(part(4 * k + 1), j) + float(v), bx = at(part(4 * k + 2), j) + float(u) - ax, by = at(part(4 * k + 3), j) + float(v) - ay;
      const F t = clamp(-(ax * bx + ay * by) / (bx * bx + by * by + 1e-12f), 0, 1), ex = ax + bx * t, ey = ay + by * t; best = lo(best, ex * ex + ey * ey);
    }
    const F here = at(z, i), away = root(best); put(out, i, here < 0 ? away : -away);
  }
}

// How far waves have cut into the land since the sea stands here, m: 6,000 years, slower as the platform in front grows wide.
inline float cut_back(float wave, float period, float hardness) { const float power = 0.6f * wave * wave * period; return 300 * (1 - std::exp(-2 * power * std::pow(10.f, -3 * hardness))); }  // power in kW/m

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
    const Shore v = read(r, i); const Beach& b = v.b; const F here = at(ground, i) + base, sand = v.sand, rocky = hi(v.c.top / v.c.steep, 6 * b.wash);
    const auto inside = size(at(r.distance, i)) < REACH; F sum[6] = {}; put(height, i, here); touched |= any(inside);
    for (int k = 0; k < N; k++) {
      const F s = at(r.distance, i) + width * ((float(k) + 0.5f) * part - 0.5f), z = N > 1 ? b.height(s, false) : here;
      sum[0] += v.sandy(s);
      const Shore::Cover on = v.cover(s, z); sum[1] += on.wet, sum[2] += on.grain, sum[3] += on.loose, sum[4] += on.plants, sum[5] += on.soil;
    }
    sum[0] = inside ? sum[0] : f(0); for (int k = 0; k < 6; k++) put(share + k * n, i, sum[k] * part);
    auto covered = [&](float wide) {  // share of the ground that is not bare rock
      F all{}; for (int k = 0; k < 4; k++) { const F s = at(r.distance, i) + wide * (float(k) * 0.25f - 0.375f), x = -s, back = ramp(x - v.width, rocky * 0.8f, rocky * 1.3f + 1); all += 0.25f * (s > 0 ? 1 - (1 - sand) * (1 - step(s, 60, 400)) : mix(1 - (1 - sand) * (1 - back), x < v.width ? f(1) : back, v.high)); }
      return all;
    };
    const F now = covered(width); put(kept, i, !inside ? f(1) : finer ? lo(now / hi(covered(2 * width), f(0.02f)), f(4)) : now);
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
