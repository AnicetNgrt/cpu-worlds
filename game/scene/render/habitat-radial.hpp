#pragma once
#include "habitat-craft.hpp"

namespace peri::yard {
// Two independent pressurised cars run down either side of one spoke.
// All coordinates below are in the rotating structure, metres and s.
struct RadialLine {
    static constexpr double inner=176.,outer=704.,centre=22.51,period=183.;
    static constexpr int glassMark=144;
    struct Stroke {double x,hub,rim;};
    static Stroke stroke(double t,int spoke,int side){
        const double turn=t/period+spoke/6.+(side<0?.5:0.);
        const double phase=std::abs(std::remainder(turn,1.));
        const double u=std::clamp((phase-.051)/.398,0.,1.);
        const double v=u*u*u*(10.+u*(6.*u-15.));
        auto capture=[](double x){
            const double a=std::clamp((.043-x)/.026,0.,1.);
            return a*a*(3.-2.*a);
        };
        return {outer-(outer-inner)*v,capture(.5-phase),capture(phase)};
    }
    static void build(Kit& yard,const Axes& spoke,double time,int arm,int s,bool nearHub=false){
        const double side=s;
        const auto travel=stroke(time,arm,s);
        const auto a=spoke.shift({0.,side*centre,0.});
        const auto car=a.shift({travel.x,0.,0.});
        const bool near=nearHub||yard.resolved(car,3.8)||car.base.size()<1300.;
        // The rails and steel collar shoes stay clear of the service
        // spine. Each wheel axle is 0.83 m above the running face.
        for(double z:{-2.54,2.54}){
            yard.shaft(a,burnish,{160.,-side*5.56,z},{720.,-side*5.56,z},.63);
            for(int j=0;j<8;j++){
                const auto foot=a.shift({145.2+j*86.,-side*6.86,z});
                yard.box(foot,graphite,{0.,0.,0.},{3.4,2.61,1.71});
            }
        }
        // The pressure head moves to the position of the receiving disc
        // only after braking. In transit both heads clear the wheelbase.
        for(double end:{-1.,1.}){
            const double at=end<0?inner:outer;
            const double grip=end<0?travel.hub:travel.rim;
            const auto dock=a.shift({at,0.,0.}).yaw(end*tau*.25);
            const double stop=23.18-(23.18-14.54)*grip;
            yard.axial(dock,shield,25.,end<0?73.:88.,6.82);
            yard.axial(dock,thermal,24.,31.3,7.27);
            yard.axial(dock,brass,stop+1.23,26.,3.36);
            yard.axial(dock,graphite,stop+.34,stop+1.71,3.89);
            yard.axial(dock,hose,stop,stop+.47,2.67);
            if(near){
                for(double z:{-1.,1.}){
                    yard.shaft(dock,ceramic,{z*4.86,0.,25.},{z*3.48,0.,stop+1.29},.44);
                    yard.box(dock,grip>.998?lampGo:lampIce,{z*5.27,0.,23.98},{1.4,3.4,.51});
                }
            }
            const auto cap=car.yaw(end*tau*.25);
            yard.axial(cap,thermal,9.21,12.41,4.52);
            yard.axial(cap,brass,11.31,11.89,4.78);
            yard.axial(cap,graphite,12.21,14.18,3.98);
            yard.axial(cap,airlock,14.,14.54,2.59);
            if(!near)continue;
            for(double z:{-2.54,2.54}){
                const auto axle=car.shift({end*8.01,-side*4.1,z});
                yard.axial(axle,graphite,-.52,.52,.83);
                yard.axial(axle,titanium,-.63,.63,.36);
                yard.box(axle,burnish,{0.,side*.87,0.},{1.83,1.91,.73});
            }
        }
        yard.shaft(car,ceramic,{-10.4,0.,0.},{10.4,0.,0.},4.18);
        const Axes cabin{car.base,car.z*(-side),car.x*(-1.),car.y*side};
        yard.box(cabin,graphite,{0.,1.61,3.71},{5.87,4.18,2.14});
        yard.box(cabin,windshield,{0.,1.66,4.81},{4.57,2.49,.21});
        yard.parts.back().origin=float(glassMark+2*arm+(s>0));
        yard.box(cabin,caution,{0.,-.24,4.52},{6.13,.97,1.1});
        yard.box(cabin,thermal,{0.,3.21,4.58},{5.64,.58,.72});
        if(!near)return;
        for(double z:{-1.,1.}){
            yard.box(cabin,lampIce,{z*2.37,3.25,4.99},{.63,.38,.35});
            yard.box(cabin,lampHeat,{z*2.64,-.24,5.08},{.62,.45,.34});
            yard.box(cabin,graphite,{0.,z*6.31,4.07},{5.,4.68,.74});
            yard.box(cabin,grill,{0.,z*6.31,4.46},{4.48,4.13,.19});
            yard.shaft(cabin,titanium,{z*4.06,-9.6,1.08},{z*4.06,9.6,1.08},.35);
            if(car.base.size()>420.&&!yard.resolved(car,.41))continue;
            // Slotted louvers and a raised guard over the brake cooler.
            const auto radiator=cabin.shift({0.,z*6.31,4.46});
            for(int j=-3;j<=3;j++){
                const auto fin=radiator.shift({0.,.525*j,.151}).pitch(-.51*z);
                yard.box(fin,oxidized,{0.,0.,0.},{4.32,.224,.19});
            }
            for(double x:{-1.,1.}){
                yard.box(radiator,titanium,{x*2.228,0.,.147},{.159,4.441,.37});
                yard.shaft(cabin,burnish,{x*3.1,z*9.39,2.52},{x*2.22,z*8.46,4.56},.19);
                for(double y:{-1.813,0.,1.813})
                    yard.box(radiator,brass,{x*2.228,y,.318},{.26,.24,.211});
            }
            yard.shaft(cabin,graphite,{-1.59,z*9.126,4.096},{1.59,z*9.126,4.096},.3);
            yard.shaft(cabin,lampIce,{-1.159,z*9.126,4.188},{1.159,z*9.126,4.188},.279);
        }
        if(car.base.size()<290.||yard.resolved(car,.145)){
            const int prior=yard.identity;
            yard.identity=2*arm+(s>0)+1;
            yard.box(cabin,marker,{0.,-.24,5.095},{2.31,.738,.146});
            yard.identity=prior;
        }
    }
};
}
