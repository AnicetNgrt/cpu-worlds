#pragma once
#include "../core.h"
#include <algorithm>
// One measure for everything that is drawn, left out or made coarser because of its size: pixels of this picture. Distance, zoom and
// picture height are all in it, so no limit needs metres, a body or a place. Metres everywhere here; away: straight from the eye to the middle of the thing.
namespace peri::screen {
// All components use the same camera footprint. The old diagnostic
// selector had different definitions in the scene and in place code.
// This helper also covers code compiled separately from the scene.
inline constexpr bool by(const char*){return true;}
// Radius in pixels of a thing whose outline has the radius half.
inline double radius(const Camera& c,double half,double away){return half*c.h*.5/(std::max(away,1e-9)*double(c.tanHalf));}
// Any length in pixels: a height, a width, a wave.
inline double pixels(const Camera& c,double size,double away){return radius(c,size,away);}
// Metres that one pixel covers at this distance.
inline double metres(const Camera& c,double away){return std::max(away,1e-9)*2.*double(c.tanHalf)/c.h;}
// 0 at `from` pixels and below, 1 at `to` and above, without a corner. Every hand-over uses a range, never one number.
inline float share(double px,double from,double to){const double x=std::clamp((px-from)/(to-from),0.,1.);return float(x*x*(3.-2.*x));}
}
