#pragma once
#include "../core.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
// One measure for everything that is drawn, left out or made coarser because of its size: pixels of this picture. Distance, zoom and
// picture height are all in it, so no limit needs metres, a body or a place. Metres everywhere here; away: straight from the eye to the middle of the thing.
namespace peri::screen {
// PERI_BY_PIXEL: unset or 0 = every part as before; 1 = all parts; or a list to find a fault, for example "towns,ships".
// Keep the answer in a static const bool where you ask.
inline bool by(const char* part){
    const char* q=std::getenv("PERI_BY_PIXEL");if(!q||!*q||!std::strcmp(q,"0"))return false;if(!std::strcmp(q,"1"))return true;
    const size_t n=std::strlen(part);for(const char* at=q;*at;){const char* end=std::strchr(at,',');const size_t m=end?size_t(end-at):std::strlen(at);if(m==n&&!std::strncmp(at,part,n))return true;if(!end)break;at=end+1;}
    return false;
}
// Radius in pixels of a thing whose outline has the radius half.
inline double radius(const Camera& c,double half,double away){return half*c.h*.5/(std::max(away,1e-9)*double(c.tanHalf));}
// Any length in pixels: a height, a width, a wave.
inline double pixels(const Camera& c,double size,double away){return radius(c,size,away);}
// Metres that one pixel covers at this distance.
inline double metres(const Camera& c,double away){return std::max(away,1e-9)*2.*double(c.tanHalf)/c.h;}
// 0 at `from` pixels and below, 1 at `to` and above, without a corner. Every hand-over uses a range, never one number.
inline float share(double px,double from,double to){const double x=std::clamp((px-from)/(to-from),0.,1.);return float(x*x*(3.-2.*x));}
}
