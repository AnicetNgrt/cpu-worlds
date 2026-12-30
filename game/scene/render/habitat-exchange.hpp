#pragma once
#include "habitat-coupling.hpp"
#include "habitat-orbits.hpp"

namespace peri::yard {
// Two independent cargo exchanges accompany each service vessel. The
// collector's hinge is the local radial. Its active side faces the true
// stellar meridian even when neither end of the route is in this view.
struct Exchange:PortKit {
    static Axes siloAxis(const Axes& ship,double sign){
        // The three outboard seals on the reusable feeder are spaced at
        // 17 m. Each seat is 10.4 + 6.14 + 1.70 m from its centreline.
        return ship.shift({0.,0.,.75}).yaw(-sign*tau*.25);
    }
    void couplers(const Axes& lane,const fleet::Track& q,double sign,
                  const fleet::Passage& move,double lens){
        const auto ship=lane.pitch(-q.city.phase).yaw(tau*.5);
        const auto frame=siloAxis(ship,sign);
        const double tip=31.64-13.4*move.feed;
        for(int j=-1;j<=1;++j){
            const auto seal=frame.shift({j*17.,0.,0.});
            // The retracted pressure face is still outside its housing.
            // A segmented guard surrounds a real opening for the head.
            axial(seal,shield,34.,48.,6.83);
            axial(seal,carbon,33.68,38.,5.50);
            axial(seal,thermal,tip+2.,36.,3.18);
            axial(seal,brass,tip+1.01,tip+2.9,3.69);
            axial(seal,graphite,tip+.29,tip+1.22,2.79);
            axial(seal,hose,tip,tip+.36,2.02);
            if(seal.base.size()>lens*3.1)continue;
            for(int k=0;k<16;++k){
                const auto rim=seal.roll(k*tau/16.);
                box(rim,k%4?carbon:burnish,{0.,5.56,32.27},{2.27,.62,3.72});
            }
            for(int k=0;k<8;++k){
                const auto arm=seal.roll((k+.5)*tau/8.);
                const Pt base={0.,4.91,34.15},pin={0.,4.15,tip+1.95};
                shaft(arm,oxidized,base,pin,.211);
                shaft(arm,burnish,base,(base+pin)*.5,.298);
                box(arm,thermal,{0.,3.86,tip+1.91},{1.07,1.12,1.35});
                box(arm,k%2?caution:move.feed>.995?lampGo:lampIce,
                    {0.,4.22,tip+1.24},{.74,.44,.22});
            }
            // The bellows folds close along the same constant-length
            // ring train. No ring is added or deleted through the stroke.
            for(int k=0;k<11;k++){
                const double z=tip+3.1+(37.4-tip-3.1)*(k+.5)/11.;
                const double half=std::min(.19,(37.4-tip-3.1)*.04);
                axial(seal,k%2?carbon:hose,z-half,z+half,3.42);
            }
        }
    }
    void collectorWing(const Axes& base,double angle,int tint,double lens){
        // Pressure conduits from the rack feed the fixed bearing plates.
        // Leave the entire swept disk between them clear for the panels.
        for(double top:{-1.,1.}){
            const auto spar=base.shift({0.,126.*top,0.});
            box(spar,graphite,{0.,0.,369.},{19.,18.,222.});
            shaft(spar,brass,{11.,0.,266.},{11.,0.,471.},3.);
            shaft(spar,thermal,{-11.,0.,266.},{-11.,0.,471.},3.);
            box(spar,tint,{0.,0.,469.},{29.,21.,27.});
        }
        const auto fork=base.shift({0.,0.,477.}).yaw(angle);
        shaft(fork,graphite,{0.,-135.,0.},{0.,135.,0.},9.);
        shaft(fork,burnish,{0.,-82.,0.},{0.,82.,0.},11.);
        for(double s:{-1.,1.}){
            const auto paddle=fork.shift({79.*s,0.,0.});
            box(paddle,shield,{0.,0.,0.},{137.,216.,4.83});
            box(paddle,solar,{0.,0.,2.34},{134.1,212.,.66});
            box(paddle,radiator,{0.,0.,-2.37},{134.1,212.,.74});
            if(paddle.base.size()>lens*47.)continue;
            for(int k=-3;k<=3;k++){
                const double y=35.55*k;
                box(paddle,ceramic,{0.,y,0.},{137.4,1.71,7.88});
                shaft(paddle,brass,{-66.3,y,-4.32},{66.3,y,-4.32},1.06);
            }
            for(int k=-2;k<=2;k++)
                box(paddle,graphite,{k*33.54,0.,2.58},{1.18,214.,2.11});
            shaft(paddle,titanium,{s*67.,-110.,0.},{s*67.,110.,0.},1.52);
            box(paddle,tint,{s*65.6,0.,0.},{5.,26.,7.14});
            for(double end:{-1.,1.})
                oval(paddle,lampIce,{s*67.,end*110.,0.},{2.1,2.1,2.1});
        }
    }
    void gasRack(const Axes& bay,double sign,int tint,double lens){
        const auto tank=bay.shift({sign*91.,0.,239.}).pitch(-tau*.25);
        axial(tank,thermal,-73.,73.,29.9);
        for(double end:{-1.,1.}){
            oval(tank,thermal,{0.,0.,end*72.},{59.8,59.8,57.4});
            axial(tank,shield,end*68.-5.,end*68.+5.,31.3);
            box(tank,graphite,{-sign*31.,0.,end*68.},{40.,24.,16.});
            shaft(tank,titanium,{0.,0.,end*94.},{0.,0.,end*107.},7.);
            shaft(tank,brass,{0.,0.,end*106.},{-sign*41.,0.,end*106.},3.4);
        }
        axial(tank,tint,-15.,15.,30.4);
        if(tank.base.size()>lens*23.)return;
        for(int k=0;k<10;++k){
            const auto strap=tank.roll(k*tau/10.);
            shaft(strap,k%3?burnish:brass,{0.,30.,-68.},{0.,30.,68.},1.28);
            for(double end:{-1.,1.}){
                shaft(strap,graphite,{0.,30.,end*72.},{0.,24.,end*91.},1.76);
                shaft(strap,thermal,{0.,24.,end*91.},{0.,5.,end*101.},1.76);
            }
        }
    }
    void apron(const Axes& base,const fleet::Passage& move,int tint,double lens){
        // Local +z runs outboard from the feeder toward the accumulator.
        skin(base,shield,{{36.,0.,0.,31.,19.,.46},{59.,0.,0.,47.,27.,.51},
            {112.,0.,0.,56.,44.,.33},{205.,0.,0.,64.,61.,.26}});
        loft(base,thermal,{47.,0.,10.,34.,12.,.31},{113.,0.,27.,57.,32.,.37});
        loft(base,tint,{108.,0.,44.,58.,15.,.41},{202.,0.,34.,62.,18.,.38});
        loft(base,panorama,{75.,0.,32.,36.,8.,.31},{122.,0.,39.,55.,14.,.28});
        if(base.base.size()>lens*36.)return;
        int signal=move.feed>.995?lampGo:move.position>.94?lampHeat:lampIce;
        box(base,core,{0.,0.,36.1},{51.2,28.2,4.6});
        for(double sign:{-1.,1.}){
            const auto shoulder=base.shift({sign*58.,0.,0.});
            shaft(shoulder,carbon,{0.,0.,211.},{0.,0.,68.},11.32);
            shaft(shoulder,brass,{0.,0.,114.},{0.,0.,58.},7.47);
            axial(shoulder,ceramic,55.,83.,11.);
            axial(shoulder,graphite,53.,59.,8.81);
            axial(shoulder,signal,52.7,53.27,5.8);
            for(double h:{-1.,1.}){
                shaft(shoulder,graphite,{0.,0.,68.},{-sign*5.,h*48.,187.},4.);
                shaft(shoulder,thermal,{0.,0.,68.},{-sign*25.,h*9.,49.},4.);
            }
            if(base.base.size()>lens*9.)continue;
            box(shoulder,registry,{sign*10.4,.2,69.},{1.69,8.5,15.2});
            for(int j=-3;j<=3;j++)
                box(shoulder,carbon,{.0,1.34*j,52.43},{14.7,.32,.88});
        }
    }
    void depots(const Axes& lead,const fleet::Track& q,const fleet::Pose& body,double t,double lens){
        const double distance=lead.base.size();
        if(distance>lens*3340.+6200.)return;
        const auto sun=fleet::collector(q,body,t);
        constexpr int options[]={cerulean,brass,battered,thermal,enamel};
        for(double sign:{-1.,1.}){
            const auto home=lead.shift({2211.*sign,-1480.,-q.half-1720.});
            const auto base=home.yaw(sign*tau*.25);
            const int tint=options[(q.key+(sign>0?1:0))%5];
            const double angle=std::atan2(-sign*sun.z,sign*sun.x);
            const auto spine=base.pitch(-tau*.25);
            skin(spine,ceramic,{{-635,0,-227,22,32,.48},{-542,0,-219,53,60,.51},
                {-90,0,-221,55,61,.38},{86,0,-213,67,65,.4},{547,0,-226,51,59,.46},
                {635,0,-227,27,32,.35}});
            for(double s:{-1.,1.}){
                const auto link=base.shift({s*53.,0.,210.});
                shaft(link,graphite,{0.,-578.,0.},{0.,578.,0.},12.4);
                shaft(link,brass,{12.*s,-563.,0.},{12.*s,563.,0.},6.31);
            }
            for(int j=0;j<4;++j){
                const double row=317.*(j-1.5);
                const auto bay=base.shift({0.,row,0.});
                const auto p=fleet::passage(q,t,2*j+(sign>0));
                if(bay.base.size()>lens*228.){
                    loft(bay,shield,{36.,0.,0.,33.,24.,.41},{201.,0.,0.,61.,58.,.4});
                    box(bay,thermal,{0.,0.,237.},{226.,191.,51.});
                    for(double h:{-126.,126.})box(bay,graphite,{0.,h,367.},{19.,18.,222.});
                    const auto panel=bay.shift({0.,0.,477.}).yaw(angle);
                    box(panel,solar,{0.,0.,0.},{294.,217.,5.});
                    shaft(panel,graphite,{0.,-131.,0.},{0.,131.,0.},11.);
                    continue;
                }
                apron(bay,p,tint,lens);
                collectorWing(bay,angle,tint,lens);
                for(double s:{-1.,1.})gasRack(bay,s,tint,lens);
                if(bay.base.size()<lens*19.)couplers(home.shift({0.,row,0.}),q,sign,p,lens);
            }
        }
    }
};
}
