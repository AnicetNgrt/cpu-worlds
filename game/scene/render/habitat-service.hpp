#pragma once
#include "habitat-orchard.hpp"

namespace peri::yard {
// Physical turnaround points for the existing Meridian lanes. Station
// coordinates remain inertial. The three transfer mechanisms are driven
// from the ship clock, including before epoch zero and after a wrap.
struct Service:Orchard {
    static double wrapAt(double t,double period){return t-period*std::floor(t/period);}
    static double eased(double f){
        const double t=std::clamp(f,0.,1.);
        return t*t*(3.-2.*t);
    }
    struct Taxi {double travel,capture,thrust;};
    static Taxi passage(double t,int i){
        const auto phase=wrapAt(t+44.*i,176.);
        const auto b=88.-std::abs(phase-88.);
        const auto u=std::clamp((b-32.)/46.,0.,1.);
        return {.5-.5*std::cos(u*tau*.5),eased((b-79.)/4.),
            u>0.&&u<1.?-std::cos(u*tau*.5):0.};
    }
    // A pressure conduit on the outside of the non-rotating spindle
    // reaches the four research pods at the other end of the taxi run.
    // The central inspection lock at z = -332 m remains clear.
    void spindleExtension(const Axes& back){
        for(int i=0;i<4;i++){
            const auto leg=back.roll(tau*(i*.25+.125));
            shaft(leg,shield,{27.,0.,304.},{43.,0.,348.},5.7);
            shaft(leg,titanium,{43.,0.,346.},{43.,0.,614.},4.51);
            shaft(leg,brass,{43.,5.42,346.},{43.,5.42,614.},1.63);
            for(int j=0;j<7;j++){
                const auto c=leg.shift({43.,0.,352.+j*38.});
                axial(c,j%2?thermal:brass,-5.,5.,5.61);
                if(c.base.size()>focal*19.+3400.)continue;
                box(c,graphite,{0.,5.44,0.},{5.45,7.37,7.2});
                box(c,lampIce,{.0,9.3,.0},{1.37,.64,4.4});
            }
            // Transverse webs brace all four trunks against shear.
            for(double z:{348.,474.,590.})shaft(leg,graphite,{43.,0.,z},{0.,43.,z},3.18);
        }
        axial(back,graphite,590.,635.,51.);
        axial(back,ceramic,593.,618.,54.);
        axial(back,panorama,619.,626.,52.);
        axial(back,thermal,627.,633.,55.);
        axial(back,shield,632.,645.,42.);
        axial(back,gold,644.,646.,35.);
    }
    void researchPod(const Axes& lane,const Taxi& taxi,int i){
        const auto end=lane.shift({0.,0.,614.25});
        shaft(end,graphite,{36.,16.,0.},{150.,16.,0.},7.18);
        shaft(end,brass,{46.,12.,6.},{137.,12.,6.},1.83);
        shaft(end,shield,{48.,0.,-15.},{137.,16.,0.},3.);
        const auto lab=end.shift({142.,16.,0.});
        skin(lab,ceramic,{{-25.,0.,1.,6.,5.,.53},{-15.,0.,0.,12.,8.,.45},
            {9.,0.,0.,12.,8.,.42},{21.,0.,1.,9.,6.,.41}});
        loft(lab,panorama,{-21.,0.,2.,9.,5.,.34},{10.,0.,1.,12.81,7.7,.45});
        box(lab,i%2?cerulean:brass,{0.,8.17,.4},{22.,2.71,31.48});
        const auto aperture=lab.shift({0.,1.,21.});
        axial(aperture,graphite,-.4,.77,4.14);
        axial(aperture,brass,.58,1.31,3.54);
        axial(aperture,core,1.14,1.48,2.77);
        axial(aperture,cabin,1.35,1.58,2.31);
        if(aperture.base.size()<focal*5.+730.)for(int j=0;j<12;j++){
            const auto eye=aperture.roll(j*tau/12.);
            box(eye,shield,{0.,3.86,.89},{.73,.79,.69});
            box(eye,j%3?burnish:lampHeat,{0.,3.86,1.19},{.42,.51,.47});
        }
        for(double s:{-1.,1.}){
            const auto arm=lab.shift({s*15.3,1.,2.});
            axial(arm,shield,-19.,12.,4.51);
            axial(arm,thermal,-14.,16.,4.81);
            axial(arm,brass,13.,15.,5.11);
            axial(arm,graphite,16.,19.,3.16);
            axial(arm,taxi.capture>.99?lampGo:lampIce,18.86,19.37,1.43);
            box(arm,carbon,{-s*4.,1.,4.},{7.8,4.91,17.1});
        }
        // The receiving face moves down onto the launch's dorsal hatch
        // only after it has stopped. The same cockpit and its occupants
        // remain aboard as it undocks and returns to the fixed spindle.
        const auto lock=end.shift({142.,0.,.14}).pitch(-tau*.25);
        axial(lock,graphite,6.6,11.3,3.55);
        dorsalLink(lock,taxi.capture,6.6,3.55,lock.base.size()<=focal*4.+760.);
    }
    // The freighter carries the same tank for the whole round trip.
    // Refill through the sole plate whilst on the home deck, unload
    // through the upper valve into an outboard orbital accumulator.
    struct Supply {double u,seal,volume,drive;};
    static Supply shipment(double t){
        const double phase=wrapAt(t+112.,192.);
        const double lag=wrapAt(phase+7.,192.);
        const double v=(48.5-std::abs(phase-97.5))/37.;
        return {eased(v),eased((phase-87.)/4.)-eased((phase-104.)/4.),
                eased(lag/10.)-eased((lag-99.)/11.),
                v>0&&v<1.?1.-2.*v:0.};
    }
    void cargoValve(const Axes& tank,double fill){
        const auto throat=tank.pitch(-tau*.25);
        axial(throat,graphite,.87,1.16,.52);
        axial(throat,brass,1.14,1.236,.368);
        axial(throat,hose,1.219,1.265,.23);
        if(tank.base.size()>focal*3.+350.)return;
        for(double s:{-1.,1.}){
            const auto meter=tank.shift({0.,.103,s*1.082});
            box(meter,graphite,{0.,0.,0.},{3.47,.38,.16});
            box(meter,core,{0.,0.,s*.081},{3.11,.224,.029});
            const double length=.055+2.99*fill;
            box(meter,lampIce,{.5*length-1.52,0.,s*.104},{length,.163,.027});
            for(int n=-3;n<=3;n++)
                box(meter,brass,{.51*n,-.157,s*.087},{.041,.066,.064});
        }
    }
    void discharge(const Axes& end,const Supply& trip){
        const auto outlet=end.shift({0.,5.2355,0.}).pitch(-tau*.25);
        const double d=4.5-4.5*trip.seal;
        axial(outlet,titanium,5.,11.,1.41);
        axial(outlet,brass,d+.36,6.31,.472);
        axial(outlet,hose,d,d+.59,.307);
        for(double s:{-1.,1.}){
            const auto bracket=end.shift({s*23.,18.,0.});
            axial(bracket,ceramic,-8.,11.,7.14);
            axial(bracket,shield,-9.,-7.,7.28);
            axial(bracket,panorama,-7.,-4.,7.46);
            axial(bracket,thermal,8.,14.,6.7);
            shaft(bracket,titanium,{0.,.0,0.},{0.,15.,-18.},2.63);
            box(bracket,graphite,{0.,16.,-21.},{19.,12.,11.});
            box(bracket,solar,{0.,22.3,-21.},{27.,1.33,26.});
            shaft(bracket,brass,{-s*5.,-1.,-5.},{-s*22.,-2.,-5.},1.);
            box(bracket,trip.seal>.99?lampGo:lampHeat,{-s*4.,-5.5,-8.},{1.12,1.,4.1});
            axial(bracket,graphite,13.93,14.31,5.84);
            axial(bracket,brass,14.2,14.55,4.92);
            axial(bracket,cabin,14.53,14.67,4.21);
            box(end,graphite,{s*11.4,12.31,0.},{3.56,1.04,3.98});
            box(end,s<0?lampIce:lampHeat,{s*11.4,11.78,0.},{3.19,.18,2.96});
            if(bracket.base.size()<focal*8.+540.)for(int j=0;j<12;j++){
                const auto ring=bracket.roll((j+.5)*tau/12.);
                box(ring,titanium,{0.,5.73,14.27},{1.12,1.08,.88});
                box(ring,j%3?caution:lampIce,{0.,5.72,14.69},{.61,.48,.26});
            }
        }
        shaft(end,graphite,{-28.,16.,0.},{28.,16.,0.},3.89);
        shaft(end,brass,{0.,13.,0.},{0.,16.,-5.},1.);
        // External cryogenic bottles, suspended aft of the flight path.
        for(int k=-2;k<=2;++k){
            const auto rack=end.shift({9.*k,13.,-24.});
            const auto can=rack.pitch(-tau*.25);
            axial(can,thermal,-16.,13.,3.83);
            for(double s:{-1.,1.}){
                axial(can,brass,s*11.-.66,s*11.+.66,4.12);
                oval(can,thermal,{0.,0.,s*13.},{7.66,7.66,7.34});
            }
            shaft(rack,titanium,{0,4,.0},{0.,3.,24.},1.43);
            shaft(rack,brass,{0.,8.,1.},{0.,5.,13.},.62);
        }
    }
    void transversal(const Axes& ship,double force){
        // The freighter holds its attitude throughout crane transfer.
        // Mirrored lateral jets push across the aisle, then brake it.
        for(double s:{-1.,1.})for(double side:{-1.,1.}){
            const auto jet=ship.shift({side*14.,-.87,s*6.66}).yaw(s<0?tau*.5:0.);
            axial(jet,graphite,-1.7,.51,.89);
            axial(jet,burnish,.42,1.23,.84);
            axial(jet,core,1.19,1.34,.66);
            if(s*force>.01)axial(jet,exhaust,1.33,1.38,.54*std::sqrt(s*force));
        }
    }
};
}
