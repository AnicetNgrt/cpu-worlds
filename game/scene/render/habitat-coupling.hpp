#pragma once
#include "habitat-convoy.hpp"

namespace peri::yard {
// All dimensions are metres. The exterior shoulder is a vehicle support.
// A separate human-sized transfer ring is attached to the pressure plate.
// Local +Z points away from the hull. The flight solver keeps the region
// beyond Z=19 clear all the way across this landing pad.
struct PortKit:Convoy {
    void capture(const Axes& hub,double reach){
        // 800 mm clear passage, compliant ring and three alignment
        // guides inside a rigid independent set of twelve restraints.
        const auto flange=hub.shift({0,0,reach});
        axial(flange,graphite,-1.16,.11,1.26);
        axial(flange,ceramic,.05,.22,1.09);
        axial(flange,titanium,.21,.45,.79);
        axial(flange,brass,.415,.492,.736);
        axial(flange,core,.489,.501,.648);
        axial(flange,shield,.5,.518,.48);
        axial(flange,laminate,.51,.525,.398);
        if(!resolved(flange,1.14))return;
        for(int i=0;i<3;i++){
            const auto part=flange.roll(i*tau/3.);
            loft(part,burnish,{.32,0,.681,.374,.108,.13},{.589,0,.621,.296,.071,.11});
            loft(part,brass,{.588,0,.621,.291,.066,.14},{.811,0,.538,.156,.056,.22});
            box(part,shield,{0,.59,.757},{.194,.062,.154});
            box(part,caution,{0,.626,.754},{.127,.022,.141});
            if(!resolved(part,.35))continue;
            for(int j=0;j<4;j++){
                const auto hook=part.roll((j+.5)*tau/12.);
                box(hook,graphite,{0,.92,.283},{.258,.305,.32});
                box(hook,titanium,{0,.842,.452},{.167,.227,.098});
                axial(hook.shift({0,.94,0}),oxidized,.422,.473,.038);
            }
        }
        if(!resolved(flange,.35))return;
        for(int s:{-1,1}){
            const auto latch=flange.shift({s*.973,0.,0.});
            shaft(latch,caution,{0,-.139,.397},{0,.139,.397},.028);
            for(double u:{-1.,1.})shaft(latch,titanium,{0,u*.139,.397},{0,u*.139,.121},.023);
        }
    }

    void vehicle(const Axes& root,int tint,int key){
        axial(root,graphite,-3.,2.8,14.31);
        axial(root,shield,2.4,6.86,13.69);
        axial(root,burnish,6.61,7.92,12.88);
        axial(root,heatTile,7.72,8.07,12.39);
        axial(root,oxidized,8.,8.34,9.86);
        axial(root,composite,8.28,8.65,7.64);
        axial(root,brass,8.44,9.01,5.86);
        axial(root,shield,8.84,9.41,5.52);
        axial(root,thermal,9.25,10.36,3.8);
        if(!resolved(root,7.1))return;
        for(int i=0;i<12;i++){
            const auto p=root.roll((i+.5)*tau/12.);
            int skin=i%4==0?tint:(i+key)%3?ceramic:enamel;
            loft(p,skin,{7.08,0,11.02,2.84,1.93,.18},{11.91,0,11.24,2.58,1.41,.2});
            box(p,graphite,{0,11.08,12.03},{3.99,2.1,.61});
            if(i%4==0){
                box(p,caution,{0,11.31,12.31},{3.44,1.35,.17});
                box(p,lampIce,{0,11.47,12.41},{1.37,.35,.08});
            }
            if(!resolved(p,2.48))continue;
            const auto arm=p.shift({0,9.33,9.44});
            shaft(arm,shield,{0,1.37,-1.61},{0,-1.95,2.43},.677);
            shaft(arm,titanium,{0,-1.49,1.81},{0,-3.02,3.01},.453);
            loft(arm,burnish,{2.22,0,-3.38,.831,.71,.22},{3.28,0,-3.13,.661,.632,.11});
            for(double x:{-1.,1.}){
                const auto seat=p.shift({x*1.53,10.81,12.34});
                axial(seat,brass,-.1,.086,.293);
                axial(seat,shield,.065,.132,.179);
            }
            if(i%4==2){
                box(p,lampHeat,{0,11.32,12.35},{1.05,.26,.072});
                box(p,placard,{0,10.81,12.35},{1.64,.52,.056});
            }
        }
        for(int j=0;j<3;j++){
            const auto p=root.roll((.5+j)*tau/3.);
            loft(p,graphite,{8.26,0,3.86,1.35,1.77,.4},{10.71,0,3.45,1.11,1.25,.25});
            box(p,tint,{0,3.2,10.76},{1.94,1.63,.18});
            box(p,placard,{0,3.31,10.87},{.91,.73,.081});
            for(double x:{-1.,1.}){
                shaft(p,titanium,{x*1.24,6.23,8.26},{x*1.23,3.21,10.73},.171);
                shaft(p,brass,{x*1.23,3.21,10.73},{x*.62,1.06,10.87},.091);
            }
        }
        capture(root,10.63);
    }

    void transfer(const Axes& a,int paint,int key){
        // A two-storey adaptable gangway with smaller release
        // bearings. Windows follow the 3.32 m cabin pitch.
        box(a,graphite,{0,0,2.45},{27.8,25.9,8.34});
        for(int s:{-1,1}){
            const auto o=a.shift({s*11.64,0,7.74});
            shaft(o,thermal,{0,-11.6,0},{0,10.64,0},2.16);
            for(int k=-2;k<=2;k++)
                shaft(o,(k+key)%3?paint:shield,{0,4.76*k,0},{0,4.76*k+1.031,0},2.29);
            box(o,shield,{0,1.17,2.15},{2.44,18.3,.51});
            box(o,lampIce,{0,1.17,2.43},{.349,18.,.078});
            box(o,brass,{0,-9.41,2.1},{2.27,1.83,.72});
        }
        for(int j=0;j<3;j++){
            const auto end=a.shift({0.,j*3.73+1.39,7.47});
            box(end,j==1?greenhouse:panorama,{0,0,0},{19.86,3.72,1.72});
            box(end,shield,{0,1.65,.3},{20.3,.61,2.67});
            for(int k=-2;k<=2;k++)box(end,enamel,{k*3.64,0,.93},{.31,3.66,.47});
        }
        loft(a,ceramic,{5.44,0,11.69,13.71,1.98,.31},{12.21,0,11.91,9.76,1.43,.34});
        const auto gate=a.shift({0,-5.61,7.12});
        for(int i=0;i<5;i++){
            axial(gate,i&1?shield:thermal,.94*i-.88,.94*i+.09,5.02-i*.21);
        }
        axial(gate,brass,3.79,4.17,3.96);
        axial(gate,graphite,4.14,4.24,3.81);
        capture(gate,4.43);
    }

    void manifold(const Axes& a,int paint,int key){
        box(a,shield,{0,0,3.06},{27.74,24.51,7.61});
        for(int k=0;k<4;k++){
            double x=6.9*k-10.35;
            const auto line=a.shift({x,-.65,8.97});
            shaft(line,k==1||k==2?film:thermal,{0,-9.,0},{0,8.31,0},3.12);
            for(int s:{-1,1}){
                oval(line,brass,{0,s*8.46,0},{6.04,4.8,6.04});
                shaft(line,s>0?paint:graphite,{0,s*7.9,0},{0,s*6.37,0},3.28);
                auto elbow=line.shift({0,s*8.93,2.65});
                shaft(elbow,burnish,{0,.06,0},{s*(k%2?1.8:-1.8),s*2.7,.67},.61);
            }
            if(!resolved(line,4.8))continue;
            for(int j=0;j<4;j++){
                double y=j*3.19-5.19;
                shaft(line,shield,{0,y,0},{0,y+.391,0},3.217);
                box(line,j==1?placard:graphite,{0,y+.47,3.17},{1.88,.97,.18});
            }
        }
        for(int j=0;j<3;j++){
            double y=j==0?10.:j==1?-8.8:9.;
            auto returnLine=a.shift({0,y,12.32});
            shaft(returnLine,j==2?caution:burnish,{-13.,0,0},{13.,0,0},j==2?.28:.59);
            for(int k=-1;k<=1;k++)shaft(returnLine,carbon,{k*10.-.17,0,0},{k*10.+.17,0,0},.68);
        }
        for(int s:{-1,1}){
            auto intake=a.shift({s*6.741,s*2.29,11.2});
            axial(intake,shield,-2.61,2.36,3.49);
            axial(intake,graphite,2.02,3.33,3.27);
            axial(intake,brass,3.11,3.49,2.871);
            axial(intake,heatTile,3.36,3.56,2.79);
            for(int i=0;i<3;i++){
                const auto part=intake.shift({(i-1)*1.34,.0,3.42});
                axial(part,titanium,-.13,.34,.61);
                axial(part,i==1?caution:cerulean,.332,.51,.49);
                axial(part,core,.497,.58,.272);
            }
        }
    }

    void cargo(const Axes& a,int paint,int key){
        box(a,graphite,{0,-.52,2.4},{27.82,24.8,7.44});
        for(int s:{-1,1}){
            const auto beam=a.shift({s*11.31,0,9.3});
            box(beam,paint,{0,0,0},{4.39,26.64,8.48});
            box(beam,graphite,{0,1.51,4.47},{2.31,22.26,.82});
            shaft(beam,titanium,{0,-10.51,5.32},{0,11.67,5.32},.78);
            box(beam,brass,{0,11.09,5.41},{3.99,2.21,3.11});
            box(beam,caution,{0,-10.6,4.36},{4.4,2.13,3.46});
            box(beam,shield,{0,4.38,4.12},{4.52,6.27,5.11});
            box(beam,lampIce,{0,5.91,6.72},{2.69,.55,.18});
            if(!resolved(beam,4.17))continue;
            for(int j=0;j<4;j++)box(beam,carbon,{0,2.31+.8*j,6.73},{3.41,.349,.22});
        }
        for(int j=0;j<2;j++){
            const double x=j==0?-4.47:4.47;
            for(int k=0;k<4;k++){
                const auto p=a.shift({x,-8.71+5.33*k,8.88});
                int m=(key+j*2+k)%4;
                box(p,m==0?titanium:m==1?cerulean:m==2?caution:enamel,{0,0,0},{8.27,4.86,7.61});
                box(p,shield,{0,.17,3.8},{7.44,4.,.23});
                for(auto s:{-1,1}){
                    box(p,m&1?ceramic:brass,{s*1.82,.16,3.95},{3.49,3.58,.22});
                    shaft(p,titanium,{s*.64,-1.69,4.119},{s*.64,2.,4.119},.117);
                }
                if(!resolved(p,2.27))continue;
                box(p,placard,{1.9,.94,4.086},{1.21,.93,.067});
                box(p,graphite,{-1.71,-.61,4.109},{1.86,.836,.126});
            }
        }
        lattice(a,{-9.73,11.31,9.92},{9.73,11.31,9.92},2.68,.301,4,brass);
        box(a,burnish,{0.,-.83,14.61},{22.5,2.16,2.71});
        for(int k:{-1,1}){
            box(a,caution,{k*7.31,-.81,15.49},{2.96,2.34,2.88});
            box(a,carbon,{k*7.31,-.83,16.98},{1.15,1.91,.182});
        }
    }

    void rejector(const Axes& a,int paint,int key){
        // Three banks of thermostatic shutters. Each blade has an open
        // line of sight to space and a fixed thermal pipe at its root.
        box(a,shield,{0,-.41,2.51},{28.63,25.9,8.76});
        for(int j=0;j<3;j++){
            const auto bank=a.shift({(j-1)*9.19,.06,7.71});
            box(bank,film,{0,0,0},{8.91,24.17,2.12});
            box(bank,heatTile,{0,.14,.92},{8.49,22.71,.681});
            for(int s:{-1,1})shaft(bank,j==1?paint:brass,{s*4.29,-12.,1.4},{s*4.29,12.,1.4},.42);
            for(int k=0;k<11;k++){
                auto blade=bank.shift({0,-9.6+k*1.96,2.43}).pitch(.37+.11*j+.066*((key+k)%3));
                box(blade,k%3?radiator:oxidized,{0,0,0},{7.97,1.91,.271});
                if(!resolved(blade,3.31))continue;
                shaft(blade,titanium,{-4.23,0,-.19},{4.23,0,-.19},.21);
                box(blade,k%5==1?paint:titanium,{0,-.895,.12},{7.97,.127,.164});
            }
        }
        for(double y:{-11.81,11.93}){
            shaft(a,shield,{-14.37,y,10.01},{14.37,y,10.01},1.26);
            for(int k=-4;k<=4;k++)shaft(a,brass,{k*3.32-.33,y,10.01},{k*3.32+.33,y,10.01},1.36);
        }
    }

    void instrument(const Axes& a,int paint,int key){
        // Distinct optical bores, with sunshades offset from the bores
        // and a hinged metrology arm above the larger instrument.
        box(a,graphite,{0,0,2.13},{28.62,25.83,7.62});
        for(int j=0;j<3;j++){
            auto tube=a.shift(j==0?Pt{-5.26,-1.22,5.26}:Pt{8.52,j==1?6.24:-5.2,5.18});
            double r=j?4.97:8.61;
            axial(tube,j==1?paint:film,-2.14,9.72,r);
            axial(tube,ceramic,6.91,9.81,r*1.013);
            axial(tube,carbon,9.73,10.03,r*.929);
            axial(tube,burnish,9.93,10.22,r*.743);
            axial(tube,cabin,10.14,10.31,r*.721);
            for(int i=0;i<12;i++){
                auto ring=tube.roll(i*tau/12.);
                box(ring,i%3?titanium:brass,{0,r,3.91},{.64,1.29,6.73});
                box(ring,i==0?paint:graphite,{0,r*.842,11.57},{r*.386,r*.137,3.7});
                if(i%4==0)shaft(ring,shield,{0,.18*r,11.83},{0,.83*r,12.49},.181);
            }
            axial(tube,graphite,10.21,12.01,r*.211);
            axial(tube,titanium,11.89,12.14,r*.174);
        }
        const auto mast=a.shift({-5.,11.37,10.31});
        shaft(mast,ceramic,{-8.7,0,0},{8.3,0,0},.92);
        for(int i=0;i<3;i++){
            auto eye=mast.shift({i*6.37-6.37,0,.81});
            axial(eye,paint,-.42,1.16,1.21);
            axial(eye,i==key%3?lampGo:carbon,1.09,1.23,.843);
        }
    }
    void install(Axes base,int tint,int role,int key){
        if(!resolved(base,27.)){
            axial(base,shield,-4.41,9.94,13.47);
            return;
        }
        switch(role){
            case 0:transfer(base,tint,key);return;
            case 1:manifold(base,tint,key);return;
            case 2:cargo(base,tint,key);return;
            case 3:rejector(base,tint,key);return;
            default:instrument(base,tint,key);return;
        }
    }
};
}
