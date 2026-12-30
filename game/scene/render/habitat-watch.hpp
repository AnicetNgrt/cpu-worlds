#pragma once
#include "habitat-shutter.hpp"
#include "ephemeris.hpp"
#include "ground-meter.hpp"
#include "habitat-craft.hpp"
#include "habitat-material.hpp"

namespace peri::metropolis {
// All phases are locked to the same geodetic meridian as the settlement.
// The phase continues through a polar night or midnight sun. Photocells
// independently measure daylight from both visible stellar discs.
struct Watch {
    float night=0,homes=0,work=0,shops=0,twilight=0;
    // Power is in the units of the original city lighting. Faces
    // are amplitudes, while all illumination and scatter use power.
    float unitPower=1.f,unitFace=1.f;
    static bool active(){
        static const bool result=[](){
            const char* p="1";
            return ::ephemeris::enabled()&&(!p||(p[0]=='1'&&!p[1]));
        }();
        return result;
    }
    void set(const Camera& c,const yard::Axes* frame=nullptr){
        set(c,frame,c.preciseTime());
    }
    void set(const Camera& c,const yard::Axes* frame,double epoch){
        unitPower=unitFace=1.f;
        const int body=c.nearBody;
        if(!active()||body<0||body>4)return;
        auto at=frame?frame->y:body==0?civic::haven::up:body==1?colonies::Up:
            colonies::basis(geo::terrace::sites[body-2].up);
        const ::ephemeris::Vector up{at.x,at.y,at.z};
        if(body==0&&meter::twilightEnabled()){
            // A coarse tile and a worker inside a street share the same
            // chart pole and precise shutter. Only the duty calculation
            // below uses the older compact clock when requested.
            unitPower=250.f/meter::groundLuxPerUnit(up,epoch);
            unitFace=std::sqrt(unitPower);
        }
        auto sun=::ephemeris::at(body,yard::shutter(c));
        auto axis=::ephemeris::table[body].axis.unit();
        const double a=up.dot(sun.key),b=up.dot(sun.amber);
        const double hour=12.+std::atan2(up.dot(axis.cross(sun.key)),
            a-up.dot(axis)*sun.key.dot(axis))*12./3.141592653589793;
        const auto smooth=[](double x){
            x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);
        };
        auto interval=[&](double start,double end,double span){
            return smooth((hour-start)/span)*smooth((end-hour)/span);
        };
        const double horizon=body==1?-.083:body==2?-.009:-.026;
        const double photons=sun.mainFlux*std::max(0.,a-horizon+.061)
                +.112*sun.amberFlux*std::max(0.,b-horizon+.061);
        night=float(1.-smooth(photons*5.26));
        twilight=float(1.-smooth(photons*2.7));
        const double opening=interval(4.4,10.6,2.4);
        const double supper=interval(15.3,24.,2.8);
        homes=float(.115+.53*opening+.673*supper+.22*interval(8.7,17.1,2.1));
        work=float(.13+.62*interval(5.3,20.2,2.2));
        shops=float(.31+.56*interval(5.8,23.5,2.4));
    }
    template<class Rank>
    void rooms(F id,F cell,F floor,F mixedX,F mixedY,F skin,F& strength,V& light,Rank&& dice)const{
        auto is=[&](int mat){return absF(skin-float(mat))<.5f;};
        auto residenceWing=is(residence)|is(lounge);
        auto arcade=is(galleria)|is(waterglass)|(floor<.5f);
        auto industrial=is(skylight)|is(vertical)|is(atrium);
        F match=sel(residenceWing,F(homes),sel(arcade,F(shops),F(work)));
        match=sel(industrial,F(.382f),match);
        F group=floorF(cell*(1.f/3));
        F floorSeed=dice(id+109.f,floor+.158f);
        F tenant=dice(group+id*43.f,floor*2.39f+.19f);
        F role=dice(group+id*157.f+.21f,floor*2.831f+.59f);
        // Whole buildings keep a shift pattern and a supplier colour,
        // with smaller departures for individual apartments and floors.
        F service=dice(id+273.f,49.94f);
        F house=dice(id+971.f,21.08f);
        match=sat(match*(.52f+.83f*service));
        F rank=.81f*tenant+.19f*floorSeed;
        F awake=smooth(-.081f,.081f,match-rank);
        F strengthAt=awake*(.438f+.534f*role);
        F filter=sat(.49f*mixedX+.54f*mixedY);
        F active=mix(strengthAt,match*.706f,filter);
        F color=sel(residenceWing,F(.11f),sel(arcade,F(.375f),F(.657f)));
        color=sel(industrial,F(.731f),color);
        F temp=sat(color+.59f*(house-.5f)+(.48f*(role-.5f)+.21f*(floorSeed-.5f))*(1-filter));
        V source=mix(V(1.f,.594f,.296f),V(.712f,.881f,1.f),temp);
        strength=mix(strength,active,twilight);
        light=mix(light,source,twilight);
    }
};
}
