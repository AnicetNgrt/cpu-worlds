// The strip between deep water and the soil, as one profile: bars, trough, beach face, crest, dune and grass on sand; platform and cliff on rock.
// It is a function of the distance to the still water line. planets/ draws it into the cells of the land, the game below the cells, so a beach is the same from far and from near.
// Rules and sources: planets/rules/pelagos.md, "Coasts and water".
#pragma once
#include "vector.hpp"
#include <algorithm>
namespace cw::shore {
using namespace material; using namespace material::detail;
inline constexpr float REACH = 600;   // m from the water line; beyond it nothing here applies
inline float ramp(float v, float a, float b) { float t = std::clamp((v - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
CW_IN F ramp(F v, F a, F b) { F t = clamp((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
CW_IN F hill(F v) { F t = hi(1 - 0.25f * v * v, f(0)); t *= t; return t * t; }  // close to exp(-v * v), but it ends at 2

// Sand. At sea Dean's curve with two bars where storm and usual waves break; on land the beach face up to the crest, then a dune that wind built from the dry sand.
struct Beach {
  static constexpr float A = 0.115f, FACE = 0.075f, FROM = 1.0682f, START = 0.12017f;  // Dean's factor for 0.3 mm sand, m^(1/3); slope of the face; where Dean's curve is as steep as the face, m; its depth there
  F wash, bar, crest, foot, dune;  // reach of the waves, m; distances from the water line in m: outer bar; on land beach crest, dune foot, dune top
  CW_IN explicit Beach(F reach) { wash = hi(reach, f(0.3f)); F q = 0.9f / A * wash; bar = q * root(q); crest = wash / FACE; foot = crest + 12 + 5 * wash; dune = foot + 6 * wash; }
  CW_IN F dune_height(F x) const { const F d = x - dune; return 1.3f * wash * hill(d / (wash * (d < 0 ? f(3.3f) : f(9)))) * ramp(x, crest, dune); }  // steep toward the sea, gentle behind; it ends in the land
  CW_IN F height(F s, bool dunes = true) const {
    const F q = s / bar, x = -s, rise = FACE * x, flat = wash - 0.012f * lo(hi(x - crest, f(0)), foot - crest);
    const F sea = START - A * exp2(log2(hi(s, f(0)) + FROM) * (2 / 3.f)) + wash * (0.20f * hill((q - 1) * 6.25f) - 0.12f * hill((q - 0.70f) * 6.25f) + 0.10f * hill((q - 0.32f) * 17.4f) - 0.07f * hill((q - 0.198f) * 17.4f));
    return s > 0 ? sea : 0.5f * (rise + flat - root((rise - flat) * (rise - flat) + 0.02f)) + (dunes ? dune_height(x) : f(0));  // round crest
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

// Sand and rock together. On low land the beach and its dunes run on into the soil. In front of a cliff higher than the waves reach there is a beach as wide as its share of sand, or none.
struct Shore {
  Beach b; Cliff c; F sand, flood, high, width;  // 0-1; m, high water; 0-1, a real cliff; m, of the beach in front of it
  CW_IN Shore(F wash, F share, F cliff, F tide, F hardness) : b(wash), c(cliff, tide, hardness), sand(clamp(share, 0, 1)), flood(0.5f * tide), high(ramp(c.top, b.wash, 3 * b.wash)), width(sand * b.foot) {}
  CW_IN F height(F s) const {
    F low{}, tall{}; const F shelf = hi(b.height(s, false), f(-40));
    if (any(high < 1)) low = sand * (shelf + b.dune_height(-s)) + (1 - sand) * c.height(s);
    if (any(high > 0)) tall = s > 0 ? sand * shelf + (1 - sand) * c.height(s) : hi(width > 1 ? shelf : f(-40), c.height(s + width));
    return high >= 1 ? tall : high > 0 ? mix(low, tall, high) : low;  // never touches a side that was not computed: the result must not depend on the cells beside it
  }
  CW_IN F sandy(F s) const {  // 0-1, how much of the ground here is sand of the beach. Soil takes over behind the dune
    const F x = -s; return s > 0 ? sand * (1 - step(s, 0.5f * REACH, REACH)) : mix(sand * (1 - ramp(x, b.dune, b.dune + 25 + 12 * b.wash)), 1 - ramp(x, width - 2, width), high);
  }
  // What lies on the beach at a spot `z` above still water: each value changes over the width that made it, by wash, wind and years without waves.
  struct Cover { F wet, grain, loose, soil, plants; };
  CW_IN Cover cover(F s, F z) const {
    const F x = -s; const auto wet = 0.04f + 0.96f * (1 - ramp(z, flood * 0.6f, flood + 0.55f * b.wash)) * (1 - ramp(x, 0.7f * b.crest, b.foot));  // no wave gets past the crest
    return {s > 0 ? f(1) : wet, -1.7f + 1.2f * hill(s / (0.4f * b.crest)) - 0.6f * ramp(x, b.crest, b.foot) - 1.6f * ramp(s, b.bar, 6 * b.bar),  // coarse where waves break on the beach, fine in dunes and deep water
            2 + 1.3f * b.wash * ramp(x, b.crest, b.dune), 0.12f * ramp(x, b.dune, b.dune + 25 + 12 * b.wash), 0.75f * ramp(x, b.foot - 3, b.dune + 8)};
  }
};
}  // namespace cw::shore
