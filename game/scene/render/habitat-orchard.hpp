#pragma once
#include "habitat-craft.hpp"

namespace peri::yard {
// A passenger railway on both axial faces of the rotating pressure ring.
// Rails are regular chords tangent to a circle concentric with the wheel.
// The bogies spring radially with that chord and stop at the real bays.
struct Orchard:Kit {
    static constexpr double angle=tau/64.;
    static constexpr double running=797.;
    static constexpr double interval=22.73;
    static constexpr int saloonMark=48,cabMark=96;
    struct Crossing {double sleeve,door;};
    static Crossing crossing(double phase){
        const auto smooth=[](double f){const double a=std::clamp(f,0.,1.);return a*a*(3.-2.*a);};
        return {smooth(phase/.039)-smooth((phase-.156)/.039),
            smooth((phase-.041)/.018)-smooth((phase-.136)/.018)};
    }
    static double carriage(double time,int car,int side){
        const double phase=time/interval+car*.173+side*.41;
        const double bay=std::floor(phase);
        const double u=std::clamp((phase-bay-.195)/.805,0.,1.);
        // Zero velocity and acceleration at both ends of a 78 m run.
        // This leaves 4.43 s for the pressure sleeve and the inspector.
        return 8.*car+side*(bay+u*u*u*(10.+u*(6.*u-15.)));
    }
    static double radius(double station){
        // Ease the suspended body across rail mitres. The independent
        // wheels below keep tracking the two actual straight segments.
        const double d=std::abs(std::remainder(station,1.));
        const double u=std::max(0.,(d-.36)/.14);
        const double turn=(d-.14*u*u*u*(1.-.5*u))*angle;
        return running/std::cos(turn);
    }
    static double axle(double station,double x,double along){
        const double a=std::remainder(station,1.)*angle;
        auto rail=[&](double turn){
            return (running+x+along*std::sin(turn))/std::cos(turn);
        };
        return std::min({rail(a),rail(a-angle),rail(a+angle)})-radius(station);
    }
    void trams(const Axes& wheel,double time){
        for(int side:{-1,1})for(int k=0;k<8;++k){
            const double at=carriage(time,k,side);
            const auto spoke=wheel.roll(std::remainder(at,64.)*angle);
            const Axes car{spoke.at({radius(at),0,side*67.9}),spoke.x,spoke.z*side,spoke.y*side};
            if(!resolved(car,32.)&&car.base.size()>2700.)continue;
            const int colour=(k+int(side>0))%3?ceramic:cerulean;
            const int identity=2*k+int(side>0);
            const double clock=time/interval+k*.173+side*.41;
            const double phase=clock-std::floor(clock);
            const auto stop=crossing(phase);
            // +x follows the rail, +y faces the axis of the wheel.
            // The common floor is 1.36 m outboard of the car centre.
            const Axes cabin{car.base,car.z,car.x*(-1.),car.y};
            skin(car,colour,{{-15.1,0.,-.7,2.1,1.27,.41},{-11.2,.1,0.,4.51,2.71,.32},
                 {10.5,.1,0.,4.51,2.71,.32},{15.71,0.,-.44,2.18,1.28,.56}});
            box(cabin,graphite,{0.,.21,2.67},{20.7,4.53,.28});
            box(cabin,panorama,{0.,.21,2.81},{20.3,4.24,.23});
            parts.back().origin=float(saloonMark+2*identity+phase);
            loft(car,windshield,{10.79,0.,1.24,4.22,1.31,.41},{14.31,0.,.97,2.84,.77,.42});
            parts.back().origin=float(cabMark+identity);
            box(car,graphite,{0.,-2.67,0.},{7.59,1.59,22.64});
            box(car,k%3?brass:emblem,{3.11,2.61,-2.1},{1.71,.51,12.41});
            const auto seal=car.shift({.42,0.,0.}).pitch(.25*tau);
            const double tip=4.03+2.055*stop.sleeve;
            axial(seal,shield,3.33,3.93,1.41);
            axial(seal,thermal,3.7,tip,1.19);
            axial(seal,brass,tip-.21,tip+.04,1.23);
            axial(seal,hose,tip+.01,tip+.09,1.17);
            for(double s:{-1.,1.}){
                box(car,lampIce,{s*1.72,-.34,15.77},{.78,.47,.29});
                box(car,lampStop,{s*1.65,-.27,-15.07},{1.07,.62,.34});
            }
            if(!resolved(car,1.38)&&car.base.size()>610.)continue;
            for(double s:{-1.,1.}){
                const auto truck=car.shift({0.,-3.23,s*8.74});
                box(truck,oxidized,{0.,0.,0.},{7.79,1.28,5.63});
                for(double x:{-2.49,2.49}){
                    shaft(truck,burnish,{x,.13,0.},{x,-1.23,0.},.62);
                    for(double z:{-1.6,1.6}){
                        const double h=axle(at,x,side*(s*8.74+z));
                        shaft(truck,graphite,{h-.48,-.98,z},{h+.48,-.98,z},.91);
                    }
                }
                for(int j=-2;j<3;j++)
                    box(car,shield,{s*4.74,1.13,4.04*j},{.19,2.66,.27});
                box(car,registry,{s*3.1,2.83,6.41},{1.35,.29,5.08});
                box(cabin,stop.door>.99?lampGo:lampIce,{s*9.41,2.46,2.77},{1.17,.142,.25});
            }
            if(!resolved(car,.77)&&car.base.size()>290.)continue;
            for(int j=-3;j<=3;++j){
                box(car,graphite,{3.18,2.94,1.54*j-2.06},{1.39,.17,.97});
                box(car,grill,{3.18,3.07,1.54*j-2.06},{1.16,.13,.71});
            }
        }
    }
    void platform(const Axes& cell,int j,int side){
        const double s=side;
        constexpr double x=running-837.;
        const auto track=cell.shift({x,0.,s*62.31});
        for(double r:{-2.49,2.49}){
            const double h=(running+r)*std::tan(.5*angle);
            shaft(track,burnish,{r,-h,0.},{r,h,0.},.47);
        }
        // A passenger crosses the pressure wall below the running face.
        // Signals are on the shoulder, outside the rolling envelope.
        box(track,graphite,{0.,0.,-s*3.61},{9.5,23.,5.79});
        // The hose face at 67.9 - 6.175 m seats exactly on the
        // platform at 62.31 - .585 m between the two running rails.
        axial(track.shift({.42,0.,0.}),airlock,-s*.8,-s*.585,1.18);
        box(track,oxidized,{-7.2,0.,-s*2.83},{4.8,28.3,6.74});
        box(track,j%8?lampIce:lampHeat,{-7.1,0.,s*.68},{.86,21.4,.31});
        if(!resolved(track,1.2)&&track.base.size()>450.)return;
        for(int i=-4;i<=4;++i){
            if(i)box(track,shield,{0.,8.41*i,-s*3.08},{7.68,.64,5.69});
            else for(double r:{-1.,1.})box(track,shield,{.42+2.42*r,0.,-s*3.08},{2.09,.64,5.69});
            if(i%3==0)box(track,caution,{-7.18,i*2.74,s*.81},{2.54,1.98,.37});
        }
        for(double end:{-1.,1.}){
            const auto signal=track.shift({-7.3,end*12.,s*.57});
            box(signal,carbon,{0.,0.,s*.59},{2.79,3.62,1.03});
            box(signal,lampHeat,{0.,0.,s*1.17},{1.68,1.72,.23});
        }
    }
    static bool planted(int j){return std::abs(std::remainder(j*angle,tau/6.))>=.142;}
    static constexpr int glassMark=4096,glassTypes=12;
    static constexpr std::array<Frame,5> canopy(int variant){
        const int side=variant%2?1:-1;
        const double x=side*14.,rise=2.92+.19*(variant/2);
        return {{{-33.,x-2.*side,.12,3.6,.94,.52},
                 {-19.,x-.8*side,2.46,9.82,3.39,.51},
                 {7.,x+1.4*side,rise,10.84,4.49,.54},
                 {22.,x+.86*side,2.63,9.11,3.16,.52},
                 {33.,x-.61*side,.34,4.14,.91,.34}}};
    }
    void nursery(const Axes& cell,int j){
        if(!planted(j))return;
        if(!resolved(cell,14.)&&cell.base.size()>1700.)return;
        // Apparent gravity points outwards. A pair of unequal pressure
        // gardens looks in towards the hub across a dry transfer alley.
        const Axes terrace{cell.at({-53.,0.,0.}),cell.z,cell.x*(-1.),cell.y};
        for(int side:{-1,1}){
            const double x=side*14.;
            const int variant=2*((j+2*side+5)%6)+(side>0);
            const auto rows=canopy(variant);
            const double apex=rows[2].y+rows[2].h;
            for(int i=0;i<4;i++){
                loft(terrace,greenhouse,rows[i],rows[i+1]);
                parts.back().origin=glassMark+4*variant+i;
            }
            if(!resolved(cell,1.44)&&cell.base.size()>530.)continue;
            for(int i=0;i<4;i++){
                const auto& a=rows[i];const auto& b=rows[i+1];
                shaft(terrace,brass,{a.x,a.y+a.h,a.z},{b.x,b.y+b.h,b.z},.39);
                for(double s:{-1.,1.}){
                    Pt root{a.x+s*a.w,a.y,a.z},tip{b.x+s*b.w,b.y,b.z};
                    shaft(terrace,oxidized,root,tip,.46);
                    if(i==0)continue;
                    Pt crown{a.x+s*a.w*.47,a.y+a.h,a.z};
                    shaft(terrace,thermal,root,crown,.45);
                    shaft(terrace,thermal,crown,{a.x,a.y+a.h,a.z},.39);
                }
            }
            box(terrace,graphite,{x+1.4*side,apex,7.},{3.7,.74,2.31});
            box(terrace,lampHeat,{x+1.4*side,apex+.44,7.},{1.9,.35,1.21});
        }
    }
};
}
