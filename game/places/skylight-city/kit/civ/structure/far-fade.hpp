#pragma once
#include <algorithm>
// How much of a small thing's own detail is still drawn at this distance: 1 = all of it, from 2 pixels up; 0 = only its mean, at 1 pixel and below; soft in between.
// side: narrower visible side in metres; distance in metres; pixel: width of a pixel at 1 m (the engine's r.pixel). Same result in every picture and with every compiler.
// Used for windows by day and night (houses) and for the light of lit windows (distant lights), so both change over at the same distance.
namespace civ::farfade {
inline double detail(double side,double distance,double pixel){
    const double w=distance*pixel;if(!(w>0))return 1;
    const double x=std::clamp(side/w-1,0.,1.);return x*x*(3-2*x);
}
}
