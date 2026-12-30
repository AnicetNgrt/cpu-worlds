#pragma once
#include "habitat-complex.hpp"

namespace peri::metropolis::frontier {
// All cranes run in closed cycles. Position is a pure function of replicated
// model time. A rebalanced Cinder picture has the same bucket on every VM.
struct Driver:Yard {
    static double phase(double s){return s-std::floor(s);}
    void counterdrill(const Axes& foot,double t,double range){
        // Rolling head and counterweight are suspended from guide rails
        // clear of the main shaft. The skin carries a rotating gold sleeve.
        double weight=.5+.5*std::cos(t*.199);
        for(int s:{-1,1}){
            double fraction=s<0?weight:1.-weight;
            auto well=foot.shift({s*6.66,0,-1.7});
            shaft(well,iron,{0,8.,0},{0,67.,0},.52);
            double y=12.8+47*fraction;
            auto pod=well.shift({0,y,0});
            barrel(pod,gunmetal,-3.15,-1.4,2.38,4.7,.35,1.58,1.39);
            barrel(pod,saffron,-1.493,2.17,3.717,6.519,.21);
            box(pod,iron,{0,2.304,0},{4.196,.419,6.84});
            if(range<411.)for(double x:{-1.,1.}){
                box(pod,vent,{x*1.89,.477,0},{.137,1.861,4.741});stamp(lunar::ventilator);
                box(pod,cool,{x*1.934,1.418,0},{.099,.19,1.81});
            }
            shaft(foot,bronze,{s*14.89,8.,20.841},{s*9.689,61.,15.15},.251);
            for(double x:{-1.6,1.6})
                shaft(foot,iron,{x+s*14.71,7.,20.274},{x+s*9.691,63.,15.27},.271);
            auto hoist=foot.shift({s*(14.72-4.91*fraction),y,20.44-4.904*fraction});
            box(hoist,gunmetal,{0,0,0},{5.293,4.8,4.511});
            box(hoist,enameled,{0,.17,.742},{5.912,3.138,4.673});
            box(hoist,visor,{0,.336,3.13},{4.728,1.552,.201});
            box(hoist,saffron,{0,-1.04,3.161},{5.067,.651,.261});stamp(lunar::caution);
            for(double u:{-1.,1.})
                box(hoist,s>0?cool:warm,{u*2.347,.227,3.167},{.182,.941,.21});
            beam(foot,iron,{s*9.691,63.,15.27},{s*9.691,63.,1.87},.714,.83);
            beam(foot,bronze,{s*9.691,63.,15.27},{s*9.691,52.,7.313},.431,.443);
            auto crank=foot.shift({s*5.52,74.884,0}).yaw(s*tau*.25).roll(t*.419*s);
            axial(crank,iron,-4.961,5.08,4.913);
            axial(crank,enameled,5.,5.391,4.541);
            axial(crank,gunmetal,5.314,5.531,3.841);
            axial(crank,saffron,5.471,5.814,1.271);
            for(int j=0;j<7;j++){
                auto spoke=crank.roll(j*tau/7.);
                box(spoke,iron,{0,2.437,5.562},{.271,3.216,.165});
                box(spoke,bronze,{0,4.031,5.561},{.682,.612,.202});
            }
        }
        auto crown=foot.shift({0,0,0}).yaw(.53*t);
        for(int k=0;k<8;k++){
            auto grinder=crown.yaw(k*tau/8);
            box(grinder,bronze,{0,10.96,12.2},{4.011,3.269,15.8});
            box(grinder,iron,{0,11.419,18.066},{5.471,3.917,3.71});
            barrel(grinder,gunmetal,12.94,14.,8.12,8.17,.23,.718,.71);
        }
    }
    void conveyor(const Axes& a,double t,double range){
        // Matched hopper pitch and chain length. Slots enter below the
        // feed canopy and disappear into the next processing building.
        auto belt=a.shift({0,0,44.}).pitch(-.086);
        const double advance=phase(t*.0237);
        for(int i=0;i<11;i++){
            double z=phase(advance+i/11.)*82.-17.;
            auto bay=belt.shift({0,12.431,z});
            box(bay,iron,{0,.356,0},{5.279,.711,6.088});
            barrel(bay,brick,.612,2.076,4.899,5.719,.071,1.118,1.109);
            barrel(bay,moss,2.011,2.777,5.139,5.912,.165,.271,.531);stamp(lunar::ore);
            if(range<310.)for(int j=0;j<4;j++){
                auto b=bay.shift({std::sin(double(i)*j),2.441,std::cos(double(i+1)*j)});
                oval(b,basalt,{0,0,0},{1.31,1.204,1.712});stamp(lunar::ore);
            }
        }
    }
    void operations(Pt eye,double time){
        identity=1397;
        for(int k=0;k<2;k++){
            Axes q{{-1275.+224*k,0,-139}};
            double d=(eye-q.base).size();
            if(d>4600.)continue;
            double t=time+9.357*k;
            counterdrill(q,t,d);
            conveyor(q.yaw(k?-.433:0.),t,d);
        }
    }
    // A close access layer carries the emergency breather, the pair of
    // hydraulic dogs, reinforced sill, status lamps and hot-cold umbilicals.
    void entry(const Axes& door,int cap,bool broad,double d){
        double r=broad?2.16:1.55,h=broad?2.35:1.79;
        auto a=door.shift({0,h,0});
        for(int s:{-1,1}){
            auto post=a.shift({s*1.51*r,-h+1.311,.121});
            box(post,gunmetal,{0,0,0},{.41,.671,.311});
            box(post,vent,{0,0,.151},{.313,.481,.062});stamp(lunar::ventilator);
            box(post,warm,{0,.23,.191},{.291,.032,.017});
            shaft(post,bronze,{s*.329,-1.211,-.186},{s*.329,1.536,-.186},.038);
            box(post,iron,{s*.329,-1.118,-.18},{.187,.225,.161});
            box(post,tiles,{s*.329,1.436,-.18},{.183,.255,.161});
            if(d>81.)continue;
            auto boxroom=post.shift({s*.83,-.031,-.251});
            box(boxroom,iron,{0,0,0},{.793,1.826,.283});
            box(boxroom,gunmetal,{0,-.771,-.74},{.51,1.426,1.489});
            box(boxroom,enameled,{0,0,.143},{.68,1.716,.224});
            box(boxroom,cap,{0,.283,.273},{.671,.221,.028});
            box(boxroom,iron,{0,.612,.281},{.546,.311,.037});
            box(boxroom,visor,{0,.641,.313},{.487,.196,.03});
            box(boxroom,cool,{0,.718,.334},{.347,.013,.024});
            box(boxroom,gunmetal,{0,-.191,.247},{.461,.064,.101});
            for(int i=-2;i<=2;++i){
                box(boxroom,s>0?iron:bronze,{i*.103,-.456,.274},{.048,.191,.087});
            }
            sign(boxroom,s>0?pump:clasp,{0,1.071,.223},.721,.133);
            for(int k=0;k<9;++k){
                auto rim=a.roll((.036+k*.053)*tau);
                double x=r*1.094*s;
                box(rim,gunmetal,{x,0,.029},{.113,.161,.077});
                axial(rim.shift({x,0,.068}),iron,-.029,.025,.048);
            }
            if(d<48.)for(int k=0;k<14;++k){
                auto ring=a.shift({.36*r*s,.11*r,.133}).roll(k*tau/14.);
                axial(ring.shift({.214*r,0,.081}),iron,-.024,.027,.028);
            }
        }
        if(d>63.)return;
        auto lamp=door.shift({0,h+r+.447,-.064});
        box(lamp,gunmetal,{0,0,0},{2.1,.135,.523});
        box(lamp,warm,{0,-.068,.17},{1.724,.031,.17});
        box(door,gunmetal,{0,.066,.757},{2.849,.131,.432});
        box(door,saffron,{0,.131,.779},{2.804,.019,.369});stamp(lunar::caution);
    }
    void thresholds(Pt eye){
        for(int k=0;k<int(std::size(R::areas));k++){
            const auto& b=R::areas[k];
            const auto& m=R::buildings[k];
            auto center=metres(b.centre);
            if((eye-center).size()>191.)continue;
            auto face=districtAxes(center,m.yaw);
            auto door=face.shift({0,0,b.depth*.5+(m.layout==1?2.408:m.layout==2?2.51:1.947)});
            double range=(eye-door.base).size();
            if(range>111.)continue;
            int color=b.district==0?brick:b.district==1?saffron:patina;
            identity=1100+k;
            entry(door,color,m.layout!=1,range);
        }
    }
};
}
