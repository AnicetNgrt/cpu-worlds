#pragma once
#include "airlight.hpp"
#include "film.hpp"

// A clear-sky photometric reference at a fixed Pelagos datum.
// Both the reference and the low-altitude iris are experimental.
namespace peri::meter {
inline bool twilightEnabled(){
    static const bool enabled=[](){
        const char* e="1";
        const char* m="1";
        return e&&e[0]=='1'&&e[1]==0&&m&&m[0]=='1'&&m[1]==0&&linear();
    }();
    return enabled;
}
struct GroundCard {
    using D=ephemeris::Vector;
    float local=0,sky=0,beam=0;
    // Y of the existing floor (.00021,.00032,.00057). Only the
    // diffuse solar term carries the daylight illuminance scale.
    static constexpr float floor=.000314664f;
    double logScale=0.;
    float active=0;
    float luxPerUnit()const{
        return float(std::exp(logScale));
    }
    // Reserve daylight headroom in proportion to the actual radiance
    // reaching the ground. Leave the calibrated dark limit unchanged.
    float reserve(float old)const{
        const float sensitivity=3.5f*(old-1.f);
        constexpr float room=.09f;
        return local*active*(sensitivity*room)/(room+sensitivity*(sky+beam));
    }
    static GroundCard survey(D up,const ephemeris::Pose& home,ephemeris::Binary binary){
        const double radius=world[0].radius+radiometry::base(0);
        const D eye=home.center+home.local.forward(up)*(radius*1.e6);
        // The flux of the binary already includes mutual transits.
        // A passing moon casts a local shadow. Like terrain and clouds,
        // it must not change the unit used to measure a lamp. FieldLight
        // still measures both individual stellar discs through the full
        // aperture, including shadows cast by other worlds.
        const auto suns=ephemeris::observe({eye,home.local},binary);
        const double mu=up.dot(suns.key),nu=up.dot(suns.amber);
        const radiometry::Coefficients gas(0);
        const V substrate(.087f,.142f,.063f);
        // A scatterer a horizontal distance x from the terminator sees
        // a drop in elevation x*x/(2R). Integrate calibration in stops
        // over one molecular scale height of this grazing column. Sample
        // each half-band at the same four nodes on every SIMD width.
        const auto mix=radiometry::GasPath::mixture(0);
        const double reach=std::sqrt(2.*mix.hm/radius);
        auto band=[&](double cosine){
            F angles=float(cosine);
            const double tangent=std::sqrt(std::max(0.,1.-cosine*cosine));
            for(unsigned k=0;k<8;++k){
                const double a=reach*(double(k)-3.5)*.25;
                angles.v[k]=float(cosine*std::cos(a)+tangent*std::sin(a));
            }
            return angles;
        };
        F key=band(mu),amber=band(nu);
        V normal(0),warm(0);
        if(any((key>0.f)|(amber>0.f))){
            const auto direct=radiometry::solar(0).both(F(0),key,amber);
            normal=direct.key;
            warm=direct.rim;
        }
        F sky(0),beam(0);
        auto sample=[&](F m,V transmission,V spectrum){
            const radiometry::Coefficients::Position pos(gas,0.f,m);
            const V source=gas.lampSource(pos,m,substrate,transmission);
            const V blue=pos.read<1>(gas.a)+pos.reflected<1>(gas.b)*source;
            auto y=[](V x){return .2126f*x.x+.7152f*x.y+.0722f*x.z;};
            sky=sky+y(blue*spectrum);
            beam=beam+y(transmission*spectrum)*hi(0.f,m);
        };
        sample(key,normal,V(1,.944f,.843f)*float(suns.mainFlux));
        sample(amber,warm,V(1.33f,.863f,.527f)*float(.112*suns.amberFlux));
        GroundCard result{};
        for(unsigned k=0;k<8;++k){
            const float E=sky.v[k];
            const float K=(.08f+106500.f*E)/(floor+E);
            result.logScale+=.125*std::log(double(K));
            result.sky+=.125f*E;
            result.beam+=.125f*beam.v[k];
            result.active+=.125f*(E/(E+.25f*floor));
        }
        return result;
    }
};
// One query per city and instant. up is the unit geocentric direction
// of the fixed city centre in Pelagos coordinates. seconds is the raw
// shutter time under the same solar scope as the primary camera.
inline float groundLuxPerUnit(ephemeris::Vector up,double seconds){
    if(!twilightEnabled())return 250.f;
    return GroundCard::survey(up,ephemeris::position(0,seconds),ephemeris::stars(seconds)).luxPerUnit();
}
}
