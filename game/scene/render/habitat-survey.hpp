#pragma once
#include "habitat-keel.hpp"

namespace peri::yard {
// Two launches carry flight crews from the existing central locks to
// the forward optical benches. The identity and the flight deck are the
// same through a visit. Their paths bow above and below the transfer
// chord on opposite legs so the service arm never has to turn around.
struct SurveyBench:CityShip {
    void lockTube(const Axes& bay,double grip,double lens){
        const auto axis=bay.shift({0.,14.6+noseAxis,0.});
        const double end=177.8+(203.-noseFace-177.8)*grip;
        axial(axis,shield,138.,164.,2.85);
        axial(axis,thermal,161.,173.,2.42);
        axial(axis,carbon,172.,175.,2.77);
        axial(axis,brass,175.,end-1.,1.28);
        axial(axis,graphite,end-1.,end-.193,1.50);
        axial(axis,burnish,end-.193,end-.038,.629);
        axial(axis,hose,end-.038,end,.151);
        if(axis.base.size()>lens*3.)return;
        for(int i=0;i<6;i++){
            const auto leg=axis.roll(i*tau/6.);
            shaft(leg,burnish,{0.,2.18,175.},{0.,2.18,end-.909},.13);
            box(leg,titanium,{0.,1.87,end-.779},{.383,1.04,.26});
            box(leg,grip>.998?lampGo:lampIce,{0.,2.53,175.11},{.52,.23,.22});
        }
    }
    void bridge(const Axes& bow,double dock,int tint,double lens){
        // z points across the beam. The bearing is bolted into the
        // inclined conning armour and carries a narrow pressurised link.
        const auto joint=bow.shift({0.,81.,0.});
        // The narrowest rail tender has less than 28 m of beam at
        // gallery height. Land both feet inside its pressure spine.
        shaft(bow,shield,{0.,28.,14.},{0.,81.,61.},8.9);
        for(double side:{-1.,1.})
            shaft(bow,thermal,{8.*side,26.,21.},{8.*side,78.,93.},3.);
        axial(joint,graphite,28.,365.,6.72);
        axial(joint,thermal,89.,351.,7.14);
        shaft(joint,burnish,{8.,-3.,43.},{8.,-3.,354.},1.82);
        shaft(joint,brass,{-8.,-2.,43.},{-8.,-2.,354.},1.73);
        if(joint.base.size()<lens*38.){
            for(int j=0;j<13;j++){
                const auto elbow=joint.shift({0.,0.,111.+j*19.7});
                axial(elbow,j%3?shield:tint,-1.47,1.47,8.44);
                if(j%3==0)axial(elbow,stateroom,2.4,8.9,7.44);
                if(elbow.base.size()<lens*4.3)
                    box(elbow,lampHeat,{0.,8.42,0.},{2.04,.34,1.71});
            }
        }
        const auto lab=bow.shift({0.,0.,374.});
        shaft(lab,shield,{0.,81.,-21.},{0.,42.,-1.},8.);
        shaft(lab,titanium,{0.,79.,-61.},{0.,43.,0.},3.);
        skin(lab,ceramic,{{-24.,0.,73.,8.7,14.,.29},{-14.,0.,59.,14.,21.,.31},
            {4.,0.,49.,18.,22.,.41},{21.,0.,53.,9.,13.,.32}});
        loft(lab,panorama,{-16.,0.,50.,13.,6.,.38},{17.,0.,43.,16.,7.,.38});
        loft(lab,tint,{-16.,0.,37.,15.,7.,.37},{13.,0.,36.,17.,6.,.51});
        const auto seal=lab.shift({0.,14.6,.14}).pitch(-tau*.25);
        axial(seal,graphite,10.8,22.,4.47);
        dorsalLink(seal,dock,10.8,4.47,lab.base.size()<lens*4.);
        if(lab.base.size()>lens*14.)return;
        // The small central acquisition scope sits between two long
        // baseline receivers. Three retaining dogs grip the lens hood.
        const auto scope=lab.shift({0.,56.,0.});
        axial(scope,graphite,18.,22.3,5.92);
        axial(scope,brass,22.,22.84,5.44);
        axial(scope,burnish,22.55,23.12,4.93);
        axial(scope,core,22.88,23.2,4.39);
        axial(scope,cabin,23.06,23.27,3.54);
        for(int j=0;j<3;j++){
            const auto dog=scope.roll(j*tau/3.);
            box(dog,shield,{0.,5.46,21.98},{1.57,2.52,2.83});
            box(dog,caution,{0.,5.44,23.42},{1.18,1.81,.16});
        }
        for(double s:{-1.,1.}){
            shaft(lab,brass,{s*6.96,60.,21.44},{s*6.96,47.,21.44},.65);
            box(lab,shield,{s*6.9,45.,21.21},{2.5,4.7,2.14});
            box(lab,lampIce,{s*6.9,45.,22.18},{1.66,1.21,.46});
            const auto sensor=lab.shift({s*18.,45.,1.});
            axial(sensor,titanium,-14.,16.,4.83);
            axial(sensor,brass,14.,19.,5.);
            axial(sensor,core,18.,20.,4.07);
            axial(sensor,cabin,19.,20.3,3.54);
            axial(sensor,shield,-19.,-11.,3.19);
            box(sensor,lampIce,{0.,-3.68,16.},{2.,3.,1.2});
            shaft(lab,shield,{s*14.,45.,0.},{s*9.,64.,-8.},3.);
            const auto arm=lab.shift({s*9.,32.,0.});
            box(arm,shield,{0.,0.,0.},{7.4,5.6,18.7});
            box(arm,dock>.997?lampGo:lampIce,{0.,-2.88,0.},{5.11,.53,15.92});
            shaft(arm,brass,{0.,.0,0.},{-s*7.,-4.1,.14},.7);
        }
    }
    void survey(const Axes& ship,const fleet::Track& q,double t,double lens,int colour){
        for(int k=0;k<2;k++){
            const double side=k?-1.:1.;
            const auto cycle=fleet::rotation(q,t,k);
            lockTube(ship.shift({0.,0.,.44*q.half}).yaw(side*tau*.25),cycle.home,lens);
            bridge(ship.shift({0.,0.,.678*q.half}).yaw(side*tau*.25),cycle.bow,colour,lens);
        }
    }
};
}
