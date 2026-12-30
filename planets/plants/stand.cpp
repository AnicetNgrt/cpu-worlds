#include "stand.hpp"
#include <algorithm>
#include <bit>
namespace cw::plants {
namespace {
struct Living { float tallest, crown, slow, old, shade, needs, early, wet, homes[16]; };
constexpr Living LIVING[] = {
#define LIVES(species, ...) {__VA_ARGS__},
#include "stands.def"
#undef LIVES
};
constexpr int KINDS = sizeof LIVING / sizeof LIVING[0], STEPS = 7; static_assert(KINDS == sizeof TREES / sizeof TREES[0]);
constexpr float YEARS = 25;                                          // of one step
constexpr float WIDEST[STEPS] = {2, 3.2f, 4.5f, 5.8f, 7, 7, 7};       // m, no tree takes ground farther out than this
constexpr float CLOSED = 0.9f;                                       // tree cover of a wood where trees lack only light, not water
constexpr int window(int k) { return int(2 * WIDEST[k] / PLACE) + 2; }  // places
constexpr int margin(int k) { int m = 0; for (; k < STEPS; k++) m += window(k); return m; }
float chance(uint64_t h, int k) { return float(mix(h + uint64_t(k) * 0x9e3779b97f4a7c15ull) >> 40) * 0x1p-24f; }
float grown(float years, float slow) { return 1 - std::exp(-years / slow); }
float smooth(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
struct Place {
  uint64_t h; float x, y, trees, top, age, spread, luck;             // part of a place, the same, 0-1, m, years, wider hold on dry ground, speed of growth
  float years = 0, height = 0, zone = 0, vigor = 1; uint8_t kind = 0; bool alive = false;
};
}  // namespace
float tallest(int kind) { return LIVING[kind].tallest; }
std::vector<Stem> stand(uint64_t seed, int face, int64_t x0, int64_t y0, int n, const std::function<Land(int64_t, int64_t)>& land) {
  const int M = margin(0), W = n + 2 * M; const int64_t faces = int64_t(256) << STAND_LEVEL;
  std::vector<Place> all(size_t(W) * W); std::vector<uint64_t> row(size_t(W) * (W / 64 + 2), 0); const int words = W / 64 + 2; std::vector<Stem> out; std::vector<float> cover(size_t(n) * n);
  auto mark = [&](int x, int y, bool on) { uint64_t& w = row[size_t(y) * words + (x >> 6)]; w = on ? w | 1ull << (x & 63) : w & ~(1ull << (x & 63)); };
  for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) {
    Place& p = all[size_t(y) * W + x]; const int64_t gx = x0 - M + x, gy = y0 - M + y; const Cell c = wrap(faces, {face, gx, gy});
    p.h = mix(mix(seed * 0x9e3779b97f4a7c15ull + uint64_t(c.face) + 1) ^ uint64_t(c.x)) ^ uint64_t(c.y) * 0xbf58476d1ce4e5b9ull; p.x = chance(p.h, 0); p.y = chance(p.h, 1);
    const Land l = land(gx, gy); if (x >= M && y >= M && x < M + n && y < M + n) cover[size_t(y - M) * n + x - M] = l.trees;
    p.trees = l.trees; p.top = l.height; p.age = l.age; p.luck = 0.75f + 0.5f * chance(p.h, 2); if (l.trees < 0.01f) { p.trees = 0; continue; }
    p.spread = std::sqrt(std::max(1.f, CLOSED / l.trees));
    // The seed comes from a mother up to 30 m away and most often close, so woods mix where they meet.
    const float far = 16 * chance(p.h, 3) * chance(p.h, 4), way = 6.2831853f * chance(p.h, 5); const Land m = land(gx + int64_t(std::lround(far * std::cos(way))), gy + int64_t(std::lround(far * std::sin(way))));
    float sum = 0, share[KINDS]; for (int k = 0; k < KINDS; k++) sum += share[k] = LIVING[k].homes[m.community] * (1 - (1 - LIVING[k].wet) * smooth((l.wetness - 0.55f) * 3));
    if (sum <= 0) { p.trees = 0; continue; }
    float pick = chance(p.h, 6) * sum; int k = 0; while (k < KINDS - 1 && (pick -= share[k]) >= 0) k++;
    p.kind = uint8_t(k); p.top = std::min(p.top, LIVING[k].tallest); const float r = LIVING[k].crown * p.top;
    p.trees = -std::log(1 - std::min(l.trees, 0.98f)) * PLACE * PLACE / (3.1416f * r * r) * (1 + 30 * l.trees * l.trees * l.trees);  // share of places with a seed: enough crowns for the cover, and in woods many more, that thin out
  }
  std::vector<int> live; std::vector<float> light;
  for (int k = 0; k < STEPS; k++) {
    const int edge = M - margin(k), reach = window(k); const float left = (STEPS - 1 - k) * YEARS;  // left: years from the end of this step to today
    live.clear();
    for (int y = edge; y < W - edge; y++) for (int x = edge; x < W - edge; x++) {
      const int i = y * W + x; Place& p = all[i]; if (p.trees <= 0 || p.age <= left) continue;
      const Living& q = LIVING[p.kind]; const float years = std::min(YEARS, p.age - left); const bool first = !p.alive && p.age - left <= YEARS;
      if (!p.alive) { if (chance(p.h, 10 + k) > std::min(1.f, p.trees) * (first ? 0.4f + 0.6f * q.early : 0.5f - 0.4f * q.early)) continue; p.alive = true; p.years = 0; mark(x, y, true); }
      p.years += years * p.luck * p.vigor; 
      p.height = std::max(0.3f, p.top * (0.92f + 0.16f * p.luck) * grown(p.years, q.slow) / grown(p.age, q.slow));
      p.zone = std::min(WIDEST[k], 0.85f * q.crown * p.height * p.spread + 0.3f); live.push_back(i);
    }
    light.assign(live.size(), 1);
    for (size_t a = 0; a < live.size(); a++) {
      const int i = live[a], x = i % W, y = i / W; const Place& p = all[i]; float dark = 0; if (x < edge + reach || y < edge + reach || x >= W - edge - reach || y >= W - edge - reach) continue;
      for (int v = y - reach; v <= y + reach; v++) {
        const int from = x - reach; const uint64_t* r = &row[size_t(v) * words + (from >> 6)]; const int s = from & 63; uint64_t bits = r[0] >> s | (s ? r[1] << (64 - s) : 0); bits &= (2ull << (2 * reach)) - 1;
        for (; bits; bits &= bits - 1) {
          const int j = v * W + from + std::countr_zero(bits); const Place& o = all[j]; const float dx = (float(j % W - x) + (o.x - p.x)) * PLACE, dy = (float(v - y) + (o.y - p.y)) * PLACE,  // never from the corner of the square
            d2 = dx * dx + dy * dy, sum = p.zone + o.zone; if (d2 >= sum * sum || j == i) continue;
          const float small = std::min(p.zone, o.zone), in = smooth((sum - std::sqrt(d2)) / (2 * small)) * (small * small) / (p.zone * p.zone);
          dark += in * LIVING[o.kind].shade * smooth((o.height / p.height - 0.85f) * 3);  // who is taller takes the light
        }
      }
      light[a] = std::max(0.f, 1 - dark);
    }
    for (size_t a = 0; a < live.size(); a++) {
      const int i = live[a], x = i % W, y = i / W; Place& p = all[i]; const Living& q = LIVING[p.kind]; p.vigor = light[a]; const float full = p.age - left, age = p.years / q.old;
      const bool dies = chance(p.h, 90 + k) < 0.75f * smooth(1.5f - p.vigor / q.needs) || chance(p.h, 30 + k) < 0.06f * std::min(1.f, full / YEARS) + 0.5f * age * age; if (!dies) continue;
      const float dead = left + YEARS * chance(p.h, 50 + k), rots = 1.2f * p.height; p.alive = false; mark(x, y, false);
      if (p.height > 8 && dead < rots && x >= M && y >= M && x < M + n && y < M + n) out.push_back({float(x - M) + p.x, float(y - M) + p.y, p.kind, chance(p.h, 70 + k) * 25 > dead ? SNAG : LOG, p.height, 0, 0.0065f * std::pow(p.height, 1.2f), dead, 1, uint32_t(p.h >> 32)});
      p.vigor = 1;
    }
  }
  // Crowns widen or narrow a little, the same for a whole group of places, until they hide as much ground as the coarser level says.
  std::vector<uint8_t> hidden(GROUP * GROUP); std::vector<const Place*> of;
  for (int gy = M; gy < M + n; gy += GROUP) for (int gx = M; gx < M + n; gx += GROUP) {
    const size_t from = out.size(); of.clear(); float want = 0; for (int y = gy; y < gy + GROUP; y++) for (int x = gx; x < gx + GROUP; x++) want += cover[size_t(y - M) * n + x - M];
    for (int y = gy; y < gy + GROUP; y++) for (int x = gx; x < gx + GROUP; x++) {
      const Place& p = all[size_t(y) * W + x]; if (!p.alive) continue; const float crowd = std::clamp((1 - p.vigor) * 1.6f, 0.f, 1.f); of.push_back(&p);
      out.push_back({float(x - M) + p.x, float(y - M) + p.y, p.kind, ALIVE, p.height, LIVING[p.kind].crown * p.height * (1 - 0.3f * crowd), 0.0065f * std::pow(p.height, 1.2f) * (1.3f - 0.5f * crowd), p.years, crowd, uint32_t(p.h >> 32)});
    }
    for (int turn = 0; turn < 3; turn++) {
      std::fill(hidden.begin(), hidden.end(), 0); int have = 0;
      for (size_t i = from; i < out.size(); i++) {  // what leaves the group on one side counts on the other
        const float r = out[i].crown / PLACE, cx = float((of[i - from] - all.data()) % W - gx) + of[i - from]->x, cy = float((of[i - from] - all.data()) / W - gy) + of[i - from]->y;
        for (int y = int(std::ceil(cy - r)); y <= cy + r; y++) for (int x = int(std::ceil(cx - r)); x <= cx + r; x++) if ((x - cx) * (x - cx) + (y - cy) * (y - cy) < r * r) { uint8_t& c = hidden[size_t(y & (GROUP - 1)) * GROUP + (x & (GROUP - 1))]; have += !c; c = 1; }
      }
      if (have == 0 || want <= 0) break;
      const float all_of = GROUP * GROUP, scale = std::sqrt(std::log(1 - std::min(want / all_of, 0.98f)) / std::log(1 - std::min(have / all_of, 0.98f))); for (size_t i = from; i < out.size(); i++) out[i].crown *= std::clamp(scale, 0.8f, 1.25f);
    }
  }
  return out;
}
}  // namespace cw::plants
