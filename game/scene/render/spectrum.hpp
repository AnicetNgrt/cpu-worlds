#pragma once
#include "fieldspec.hpp"
#include "footprint.hpp"
#include <array>
#include <algorithm>
namespace peri::geo {
// These are moments of a suffix of the actual warped stack. Height and
// reflectance have nonzero means. Sum columns before taking a variance,
// since the daughters sample the displaced lattice of their parents.
struct Spectrum {
    float mean,heightVariance,slopeVariance,pigmentVariance,veinMean,veinVariance,rockMean;
    float grainMean,sedimentMean,weatherMean;
};
struct Loss {
    float height,removedHeight,slope,removedSlope;
};
struct Population {
    static constexpr int worlds=sizeof(planets)/sizeof(planets[0]);
    using Row=std::array<Spectrum,octaves>;
    std::array<Row,worlds> body;
    Row continent;
    std::array<Loss,octaves> loss;
    float ripple;
};
IN_FRAME Population measureStrata();
inline const Population layersByArea=measureStrata();
inline const auto& spectra=layersByArea.body;

namespace minerals {
inline float curve(float a,float b,float x){
    const float t=std::clamp((x-a)*(1.f/(b-a)),0.f,1.f);
    return t*t*(3.f-2.f*t);
}
inline F curve(float a,float b,F x){return smooth(a,b,x);}

constexpr float carrier(int k){return k==11?.817f:1.f;}
constexpr float loss(int k){return k==11?.75f:1.f;}
constexpr bool carries(int kind){return (kind<9||kind>=15)&&kind!=3&&kind!=4;}
constexpr bool exposed(int id,int k){return !(id==2&&k>=9);}
constexpr float grainWeight(int k){return k<=7?.41f:.38f;}
constexpr float sedimentWeight(int k){return (k&1?-1.f:1.f)*(k>8?.25f:.31f);}
constexpr float age(int k){return k>=6?.281f:.121f;}
template<class T> inline T pigment(T grain,T sediment){return grain*.783f+sediment*.41f;}
template<class T> inline T worn(T tint){return (tint*tint-.1368f)*2.71f+tint*.51f;}

// Feed this in *physical* band order, including a parent even when its
// own energy will be attenuated. The vein belongs to the daughter.
template<class T> struct Bedding {
    T prior=0,older=0;
    template<class Receive> void add(int id,int k,int kind,T tint,Receive receive){
        if(k<4||!carries(kind))return;
        if((id==3||id==4)&&(k==6||k==8||k==11||k==13||k==15)){
            T stress=tint*.42f+prior*.72f+older*.23f;
            receive(curve(.19f,.56f,stress)*curve(-.36f,.42f,tint-.58f*older));
        }
        older=prior;prior=tint;
    }
};
}
// Telescoping differences of cumulative moments retain full energy as
// the geometric, normal and pigment filters select different bands.
struct Missing {
    F height=0,slope=0,pigment=0,vein=0,spread=0,rock=0;
    F prevHeight=1,prevSlope=1,prevPigment=1,prevCoverage=1;
    F grain=0,sediment=0,weather=0;
    inline void add(const Spectrum& s,F heightWeight,F normalWeight,F colorWeight,bool volcanic){
        F h=sq(heightWeight),n=sq(normalWeight),c=sq(colorWeight);
        F dc=prevPigment-c;
        height=height+(prevHeight-h)*s.heightVariance;
        slope=slope+(prevSlope-n)*s.slopeVariance;
        pigment=pigment+dc*s.pigmentVariance;
        // First moments lose a fraction of amplitude, second moments
        // lose a fraction of power. Do not square a coverage.
        const F omitted=prevCoverage-colorWeight;
        grain=grain+omitted*s.grainMean;
        sediment=sediment+omitted*s.sedimentMean;
        weather=weather+omitted*s.weatherMean;
        prevCoverage=colorWeight;
        rock=rock+dc*s.rockMean;
        if(volcanic){
            vein=vein+dc*s.veinMean;
            spread=spread+dc*s.veinVariance;
        }
        prevHeight=h;prevSlope=n;prevPigment=c;
    }
};
}
