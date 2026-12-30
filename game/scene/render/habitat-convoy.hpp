#pragma once
#include "habitat-cradle.hpp"

namespace peri::yard {
// Kalyx, a 2.35 km transfer and processing ship. Axes in metres relative
// to the camera. The two rotating sections never move the boat deck.
// Keep in sync with server/habitat-orbit.mjs::convoyGap.
inline Axes kalyx(Pt hub){
    return Axes::from(hub+Pt{2770,-1185,2290},{-.784,.128,.61},alongY).roll(.28);
}
struct Convoy:Repair {
    // All load-bearing members and silhouettes are present at every
    // distance. Attach small fittings to the nearest sections only.
    static bool at(const Axes& a,double r){return a.base.dp(a.base)<r*r;}
    void pallet(const Axes& side,int material,double length,int number){
        // Removable, chamfered thermal shielding on a common stand-off.
        const Axes body=side.yaw(tau*.25);
        const double half=.5*length;
        const double width=5.81;
        loft(body,graphite,{-half,0,0,2.1,width,.47},{half,0,0,2.1,width,.47});
        loft(body,material,{-half+.42,-2.61,0,1.08,width-.44,.44},
                           { half-.42,-2.61,0,1.08,width-.44,.44});
        if(!at(side,728.))return;
        for(int s:{-1,1}){
            box(side,oxidized,{s*(half-1.11),0,3.54},{.84,10.38,.71});
            box(side,carbon,{s*(half-1.17),-.67,4.13},{.57,5.67,1.23});
            if(!at(side,254.))continue;
            for(int j:{-1,1}){
                const auto latch=side.shift({s*(half-1.16),j*3.47,4.16});
                axial(latch,brass,-.68,.26,.56);
                axial(latch,graphite,.22,.38,.28);
            }
        }
        box(side,placard,{.21,-.51,3.84},{2.83,1.14,.42});
        if(number%3==0)box(side,burnish,{0,4.37,3.68},{length-3.71,.56,.47});
    }
    void arrayRoom(const Axes& bridge,const Axes& a){
        // The transfer pilot on the roof can read two floors of
        // equipment, protective brows, an open frame and a service
        // bridge. Keep all geometry within the surveyed envelope.
        box(bridge,shield,{0,5.23,24.71},{43.14,12.41,23.36});
        box(bridge,carbon,{0,10.36,26.24},{42.57,5.73,22.17});
        box(bridge,ceramic,{0,13.07,29.3},{39.7,1.43,18.19});
        box(bridge,panorama,{0,9.37,36.69},{36.84,4.78,1.68});
        box(bridge,graphite,{0,11.67,37.42},{38.87,1.264,3.8});
        box(bridge,brass,{0,6.32,37.19},{38.15,.42,2.4});
        box(bridge,thermal,{0,4.87,36.11},{38.08,2.34,2.64});
        for(int i=-4;i<=4;i++){
            const Axes front=bridge.shift({i*3.76,9.46,37.72});
            box(front,titanium,{0.,-.16,0.},{.39,4.67,.67});
            box(front,graphite,{1.44,-4.73,.11},{1.91,1.66,1.28});
            box(front,i%4?lampIce:lampHeat,{1.44,-4.58,.78},{1.17,.23,.11});
        }
        // Two pairs of convergence booms. Each passes through three
        // anchored supports and terminates in an optical assembly.
        for(int s:{-1,1}){
            const auto eye=bridge.shift({s*10.,20.,60.});
            const Pt p0={s*16.,17.,-12.},p1={s*10.,20.,60.};
            const auto yoke=bridge.shift(p0);
            shaft(yoke,graphite,{0.,-9.,0.},{0.,.61,0.},1.53);
            shaft(yoke,brass,{0.,.52,0.},{0.,1.4,0.},1.72);
            auto sight=bridge.shift({s*11.83,19.1,38.});
            shaft(sight,graphite,{0.,.01,0.},{0.,-8.,-3.1},1.31);
            shaft(sight,titanium,{0.,0.,0.},{0.,-8.,-16.4},.72);
            shaft(bridge,graphite,{s*14.14,17.,18.},{s*14.,6.,14.},1.41);
            for(double x:{-1.,1.}){
                shaft(eye,titanium,{x*.71,.0,-3.9},{x*2.7,-8.84,-9.6},.32);
                shaft(eye,composite,{x*2.7,-8.84,-9.6},{x*2.72,-42.,-9.69},.658);
                shaft(eye,brass,{x*2.7,-9.2,-9.6},{x*2.72,-11.4,-9.6},1.19);
            }
            axial(eye,film,-6.2,-1.34,1.61);
            axial(eye,cerulean,-2.14,1.29,1.91);
            axial(eye,carbon,1.22,2.78,2.16);
            axial(eye,cabin,2.53,2.96,1.62);
            oval(eye,s<0?lampStop:lampGo,{s*2.1,0.,1.37},{.84,.93,.87});
            if(!resolved(eye,2.87))continue;
            for(int j=0;j<7;j++){
                double t=(j+.37)/7.;
                Pt focus=p0+(p1-p0)*t;
                shaft(bridge,thermal,focus,focus+(p1-p0)*.023,1.071);
                shaft(bridge,cerulean,focus+Pt{1.*s,-.64,0.},focus+Pt{.46*s,-1.1,11.},.171);
            }
            for(int j=0;j<6;j++){
                const auto pad=eye.roll(j*tau/6.);
                box(pad,thermal,{0,1.94,.04},{1.41,.63,2.48});
                box(pad,titanium,{0,1.79,2.28},{1.24,.89,1.62});
                box(pad,brass,{0,1.72,3.11},{.52,.46,.184});
            }
        }
        // The dorsal mast carries a star tracker. The black hood,
        // collimator and illuminated receiver share the same axis.
        const auto mast=a.shift({-21.,157.,931.});
        const auto feed=mast.shift({-10,40,-9}).yaw(-.21);
        axial(feed,graphite,25.9,27.26,3.25);
        axial(feed,titanium,27.1,27.46,2.83);
        axial(feed,cabin,27.43,27.53,2.479);
        for(int j=0;j<12;j++){
            auto leaf=feed.roll(tau*j/12.);
            box(leaf,j%3?thermal:brass,{0,3.39,10.41},{1.48,.61,20.86});
            box(leaf,shield,{0,3.87,23.96},{1.87,1.14,7.96});
            box(leaf,j%3?graphite:lampIce,{0,3.,27.72},{1.22,.56,.69});
        }
        for(int j=0;j<6;j++){
            double x=-9.-9.06*j,z=-11.-8.56*j,y=30.77-j*1.69;
            auto strut=mast.shift({x,y,z});
            shaft(strut,film,{.17,0.,0.},{1.72,-14.9+.43*j,-2.87},.91);
            box(strut,graphite,{0,.1,0.},{2.47,4.81,5.44});
            box(strut,titanium,{.92,1.2,-.141},{3.96,2.04,3.45});
            box(strut,placard,{0,.37,2.84},{1.76,1.61,.38});
            if(j%2==0)box(strut,lampHeat,{0,.53,3.03},{1.12,.33,.15});
        }
        auto end=mast.shift({-73.,19.,-71.}).yaw(-.413).pitch(.031);
        for(int i=0;i<12;i++){
            auto arm=end.roll(i*tau/12.);
            shaft(arm,brass,{0,8.11,-4.},{0,7.56,18.87},.54);
            loft(arm,i%2?titanium:thermal,{16.04,0,6.65,1.58,.96,.2},{23.85,0,6.41,1.36,.71,.3});
            box(arm,i%4?graphite:lampHeat,{0,5.9,24.13},{1.32,.93,.32});
        }
    }
    void canopy(const Axes& a){
        // Tapered heat-breaking layers extend to the docking sight.
        skin(a,shield,{
            {987,0,119,38,12,.51},{1030,0,122,41,12,.31},
            {1081,0,87,31,16,.47},{1151,0,20,19,19,.51},
            {1179,0,-13,15,12,.44}});
        skin(a,oxidized,{
            {997,0,117,43,9,.46},{1031,0,118,45,12,.61},
            {1081,0,84,38,9,.36},{1147,0,22,29,8,.35}});
        for(int s:{-1,1}){
            // Armored chines. Alternating removable tiles share the
            // inclined hull datum and reveal dark piping in the joints.
            auto wall=a.shift({78.6*s,18,1074.}).yaw(1.2562*s);
            box(wall,graphite,{0.,1.76,-1.34},{96.,64.,4.97});
            box(wall,oxidized,{0.,-16.64,1.07},{95.,13.,2.71});
            box(wall,grill,{0.,-15.67,2.98},{91.,8.17,2.68});
            for(int j=0;j<3;j++){
                double z=j*4.44;
                shaft(wall,j==1?graphite:burnish,{-44.,-16+z-4.,5.24},{44.,-16+z-4.,5.24},1.49);
            }
            for(int j=0;j<4;j++){
                const auto fastening=wall.shift({s*(j*22.-33.),1.,1.49});
                if(!focal&&!at(fastening,1960.)){
                    box(fastening,ceramic,{0.,7.,2.11},{21.31,32.13,3.1});
                    continue;
                }
                pallet(fastening.shift({0,-4.23,0}),j==1?enamel:ceramic,21.7,j);
                pallet(fastening.shift({0,7.88,0}),j==3?composite:ceramic,21.7,3-j);
                pallet(fastening.shift({0,19.94,0}),j%3?ceramic:enamel,21.7,j);
                box(fastening,shield,{10.13,-17.4,4.07},{2.1,14.61,3.87});
                box(fastening,caution,{9.97,-17.6,6.14},{1.01,6.7,.32});
                box(fastening,lampHeat,{9.97,-14.45,6.31},{.7,.85,.39});
            }
            const auto upper=a.shift({17.*s,103.,1058.}).pitch(-.9514);
            for(int j=0;j<5;j++){
                auto tile=upper.shift({0.,j*11.91-23.1,0});
                if(focal||at(tile,2260.))pallet(tile,j%3?ceramic:enamel,29.,j);
                else box(tile,ceramic,{0,0,1.4},{29.,11.1,4.54});
            }
            // High-gain interferometer baseline, dissimilar ports.
            auto boom=a.shift({s*29.,68.,1110.});
            shaft(boom,shield,{0,-17.,-23.},{s*9.,7.,-4.},6.12);
            shaft(boom,titanium,{s*9.,7.,-4.},{5.*s,-26.,32.},2.68);
            shaft(boom,brass,{s*9.,7.,-6.},{5.*s,-26.,30.},1.37);
            box(boom,cerulean,{8.*s,3.,-4.},{10.7,19.1,14.3});
            auto sensor=boom.shift({11.*s,11.,0.});
            axial(sensor,shield,-6.,11.,6.1);
            axial(sensor,brass,10.,15.,6.3);
            axial(sensor,carbon,14.,19.,5.86);
            axial(sensor,cabin,18.,20.,4.3);
            if(!at(boom,902.))continue;
            for(int k=0;k<8;k++){
                const auto cleat=sensor.roll(k*tau/8.);
                box(cleat,graphite,{0,6.17,17.},{2.46,1.21,6.7});
                box(cleat,lampIce,{0,6.14,20.},{1.17,.54,1.11});
            }
            shaft(boom,carbon,{s*7.,13.,1.},{s*4.,-25.,36.},.94);
            for(int j=0;j<5;j++)box(boom,titanium,{s*7.,-6.*j+3.,j*6.6},{8.9,1.7,1.23});
        }
        // Ribbed pressure lock and extendible soft seal.
        const auto tip=a.shift({0,-31,1184});
        for(int i=0;i<16;++i){
            if(!focal&&!at(tip,2870.)&&i%2)continue;
            const auto panel=tip.roll(i*tau/16.);
            box(panel,i%3?carbon:oxidized,{0,19.87,-7.75},{6.36,5.14,13.93});
            box(panel,thermal,{0,20.39,-3.04},{5.11,4.66,6.61});
            if(i%4==0)box(panel,lampIce,{0,20.12,.37},{3.11,1.39,1.21});
            if(!focal&&!at(tip,868.))continue;
            shaft(panel,titanium,{0,13.14,-1.8},{0,18.43,1.22},.51);
            box(panel,shield,{0,14.93,-.33},{.94,4.71,.97});
        }
        axial(tip,graphite,-1.,2.,12.11);
        axial(tip,brass,1.7,2.1,10.88);
        axial(tip,heatTile,2.,2.45,9.78);
        axial(tip,airlock,2.,2.58,6.96);
        // Long, offset radar boom above the outer bridge. The holed
        // yoke carries a sensor train and the forward whipple shield.
        const auto crown=a.shift({-21.,157.,931.});
        shaft(crown,carbon,{-6.,0.,4.},{-9.,36.,-11.},3.);
        shaft(crown,thermal,{7.,0.,-25.},{-8.,36.,-11.},2.1);
        box(crown,composite,{-9.,37.,-11.},{18.,8.,11.46});
        auto feed=crown.shift({-10,40,-9}).yaw(-.21);
        axial(feed,titanium,-13.,23.,3.46);
        axial(feed,graphite,21.,26.,4.33);
        if(!(tower()&8))oval(feed,lampIce,{0.,0.,26.8},{3.8,3.8,3.1});
        shaft(crown,conduit,{-9.,31.,-11.},{-73.,19.,-71.},1.51);
        shaft(crown,titanium,{-31.,0.,-54.},{-73.,19.,-71.},1.02);
        const auto eye=crown.shift({-73.,19.,-71.}).yaw(-.413).pitch(.031);
        axial(eye,shield,-12.,11.,8.1);
        axial(eye,burnish,8.,14.,8.34);
        axial(eye,thermal,12.,22.,7.14);
        axial(eye,carbon,21.,24.,6.45);
        axial(eye,cabin,23.,25.,4.18);
        if(focal||at(crown,1621.)){
            for(int k=0;k<7;k++){
                double x=-9.-9.06*k,z=-11.-8.56*k;
                shaft(crown,oxidized,{x,30.77-k*1.69,z},{x+1.68,16.-k*1.26,z-2.7},.67);
                shaft(crown,graphite,{x+1.68,16.-k*1.26,z-2.7},{x-9.17,29.03-k*1.69,z-8.51},.68);
                box(crown,caution,{x,30.77-k*1.69,z},{3.32,4.27,3.6});
            }
            shaft(crown,oxidized,{-7.,16.,-14.},{-72.,7.9,-74.},1.2);
        }
    }
    void bow(const Axes& a){
        canopy(a);
        skin(a,composite,{
            {710,0,-12,49,54,.36},{812,0,13,74,89,.29},
            {881,0,24,88,113,.42},{1026,0,29,79,99,.29},
            {1137,0,-6,53,56,.36},{1178,0,-32,23,20,.62}});
        skin(a,heatTile,{
            {739,0,-45,31,34,.5},{914,0,-61,56,37,.31},
            {1084,0,-57,58,27,.26},{1171,0,-39,28,21,.48}});
        // A raised, pressure-isolated command citadel over the forward
        // stores. Observation floors are recessed behind the prow brow.
        skin(a,ceramic,{
            {768,0,72,18,14,.36},{845,0,111,55,42,.53},
            {915,0,117,54,49,.55},{983,0,119,35,28,.26}});
        skin(a,panorama,{
            {827,0,121,35,11,.45},{895,0,139,59,16,.47},
            {965,0,133,47,10,.31},{999,0,123,24,6,.47}});
        skin(a,ceramic,{
            {829,0,129,38,7,.54},{893,0,153,67,10,.55},
            {969,0,144,51,6,.26},{1010,0,123,20,7,.54}});
        const Axes bridge=a.shift({0,157,901});
        box(bridge,graphite,{0,7,0},{46,12,65});
        if(tower()&8)arrayRoom(bridge,a);
        box(bridge,ceramic,{0,13,6},{41,5,43});
        shaft(bridge,conduit,{-17,8,-11},{-17,37,-12},1.63);
        oval(bridge,lampStop,{-17,37,-12},{2.5,2.4,2.5});
        for(int s:{-1,1}){
            // Distinct port/starboard thermal shields. A band of run
            // lights at the lower edge separates the keel from the bow.
            skin(a,s<0?ceramic:enamel,{
                {771,s*41.,17,11,45,.38},{852,s*65.,22,26,82,.31},
                {957,s*76.,29,23,87,.43},{1030,s*65.,23,26,75,.39},
                {1118,s*51.,12,12,43,.27},{1146,s*39.,-13,13,28,.35}});
            skin(a,graphite,{
                {811,s*65.,-15,13,12,.17},{955,s*93.,-19,13,17,.32},
                {1046,s*74.,-18,18,14,.35},{1128,s*48.,-9,11,11,.47}});
            loft(a,stateroom,{907,s*91.,-19,9,7,.35},{955,s*99.,-19,9,8,.35});
            loft(a,panorama,{955,s*99.,-19,9,8,.35},{1044,s*87.,-18,8,7,.31});
            loft(a,emblem,{861,s*76.,31,20,59,.21},{887,s*76.,34,24,66,.21});
            loft(a,cerulean,{883,s*75.,34,27,65,.19},{895,s*75.,34,27,65,.19});
            auto plate=a.shift({s*97.,44,945}).yaw(s*tau*.25);
            box(plate,graphite,{0,0,0},{73,39,6});
            box(plate,registry,{0,0,3.8},{61,35,2.4});
            auto light=s<0?lampStop:lampGo;
            oval(a,light,{s*108.,-17,965},{3.6,3.6,5});
            // Off-axis lidar pod and folding instrument outriggers.
            shaft(a,shield,{33.*s,-56,1072},{82.*s,-87,1034},5.7);
            auto instrument=a.shift({87.*s,-89,1042});
            axial(instrument,thermal,-31,17,11);
            axial(instrument,carbon,14,24,12.5);
            axial(instrument,panorama,22,25,8.1);
            axial(instrument,brass,-32,-28,12);
            if(!focal&&!at(plate,1720))continue;
            for(int i=0;i<9;i++){
                double z=903+13.3*i;
                double x=(z<958?99.6-(958-z)*.072:99.6-(z-958)*.128)*s;
                box(a,titanium,{x,10,z},{3.4,14,7.3});
                box(a,graphite,{x+s*1.78,10,z+1.5},{.76,9,2.6});
                box(a,lampIce,{x+s*2.08,11,z+1.35},{.38,1.4,1.2});
            }
            shaft(a,graphite,{s*44.,128,834},{s*17.,175,889},1.17);
            shaft(a,burnish,{s*16.,174,889},{s*10.,177,961},.64);
            for(int i=0;i<6;i++){
                auto pod=bridge.shift({s*(6.1+4*i),3,-31+i*11.});
                axial(pod,thermal,-2.36,3.7,3.35);
                axial(pod,carbon,3.1,4.7,2.88);
            }
            if(!at(plate,520)&&!resolved(plate,3.8))continue;
            box(plate,caution,{27,-21,3.05},{10,1.24,2.12});
            for(int i=0;i<8;i++){
                box(plate,oxidized,{-31.+8.68*i,20.22,.62},{.35,2.44,6.6});
                box(plate,caution,{-31.+8.68*i,21.32,3.82},{.78,.41,.81});
            }
        }
        axial(a.shift({0,-31,0}),shield,1167,1179,22.64);
        axial(a.shift({0,-31,0}),burnish,1178,1181,18.75);
        axial(a.shift({0,-31,0}),ceramic,1179,1183,16.75);
        axial(a.shift({0,-31,0}),heatTile,1182,1185,7.17);
    }
    void drum(const Axes& ship,int side,double t){
        constexpr int sectors=24;
        const double arc=tau/sectors;
        const double radius=side<0?202.:164.,delta=radius*std::tan(.5*arc);
        const double omega=side*std::sqrt(8.56/radius);
        const Axes axle=ship.shift({0,0,532.+side*105.}).roll(t*omega);
        axial(axle,graphite,-53,53,56);
        axial(axle,thermal,-39.8,39.8,59);
        axial(axle,shield,-23.35,23.35,61.32);
        for(int s:{-1,1})axial(axle,brass,s*34.,s*39.,60.82);
        for(int i=0;i<sectors;i++){
            const Axes spoke=axle.roll(arc*i);
            const Axes floor=spoke.shift({0,radius,0});
            const double half=i%3==0?31.:24.;
            // One rigid pressure vessel per bearing. A wider service
            // module every three sectors feeds the twin lift shafts.
            if(i%3==0){
                box(spoke,shield,{0,radius*.5+22,0},{18,radius-55,22});
                for(int s:{-1,1}){
                    shaft(spoke,ceramic,{s*11.,53,0},{s*9.,radius-7,0},5.48);
                    shaft(spoke,titanium,{s*8.,56,12.*s},{s*43.,radius-12,s*17.},2.33);
                    shaft(spoke,oxidized,{s*2.,48,-s*36.},{s*2.,radius-11,-s*14.},1.53);
                }
                oval(spoke,ceramic,{0,radius-27.,0},{41.,56.,51.});
                if(at(floor,1050.)){
                    for(int j:{-1,1})for(int k=0;k<4;k++){
                        double start=62.+(radius-97)*.25*k;
                        shaft(spoke,conduit,{-9.,start,j*10.4},{9.,start+(radius-97)*.25,j*10.4},.46);
                        box(spoke,cerulean,{0,start,j*10.2},{25,3,5});
                        box(spoke,lampIce,{0,start,j*12.53},{6,.57,.61});
                    }
                }
            }
            const auto o=floor.yaw(tau*.25);
            const auto paint=(i%3==0?ceramic:(i+side)%3==0?enamel:thermal);
            const double rim=1.07*delta;
            loft(o,paint,{-rim,0,0,half,13.3,.366},{rim,0,0,half,13.3,.366});
            box(floor,graphite,{0,12.42,0},{2.15*delta,5.6,half*1.1});
            for(int s:{-1,1}){
                identity=44+i;
                box(floor,(i+s)%4?stateroom:greenhouse,{0,-.7,s*half},{delta*1.68,9.3,1.81});
                identity=24;
                shaft(floor,titanium,{-delta*1.09,12.81,s*(half-6.)},{delta*1.09,12.81,s*(half-6.)},1.97);
            }
            if(i%3==0){
                box(floor,emblem,{0,14.7,0},{14.27,3,41.1});
                box(floor,i%2?lampHeat:lampIce,{0,15.95,19.*side},{5.87,1.9,2.1});
            }
            if(!at(floor,1560.))continue;
            for(int s:{-1,1}){
                auto gasket=floor.shift({s*.886*delta,0,0});
                box(gasket,graphite,{0,0,0},{2.8,23.61,2.*half+1.93});
                box(gasket,titanium,{0,0,0},{1.26,25,2.*half+2.68});
                box(floor,shield,{0,6.1,s*(half-.34)},{delta*1.58,2,4.52});
                box(floor,burnish,{0,-7.42,s*(half-.11)},{delta*1.75,1,3.8});
                if(!at(floor,560.))continue;
                for(int j=-4;j<=4;j++){
                    double x=delta*j*.19;
                    box(floor,titanium,{x,-.55,s*(half+.76)},{.46,10.1,.88});
                    box(floor,lampHeat,{x,5.43,s*(half+1.68)},{.125,.19,.477});
                }
                box(floor,composite,{0,14.378,7.99*s},{delta*1.28,3.27,5.2});
                box(floor,grill,{0,16.18,7.99*s},{delta*1.21,.86,4.82});
            }
        }
    }
    // A transfer deck with 14 service bays of 43.2 m per side. One
    // stack holds 3.2 m reinforced cryoenclosures and 40 ft containers.
    void stores(const Axes& c,int i,int level){
        constexpr double span=43.2;
        const int base[8]={cerulean,shield,emblem,thermal,enamel,graphite,composite,oxidized};
        auto id=[=](int j){return base[(i*3+j*5+(level>0?2:5))&7];};
        auto a=c.shift({0,0,(i-6.5)*span});
        box(a,graphite,{5,0,0},{28.3,25.9,42.4});
        box(a,id(0),{0,0,0},{21.33,21.6,42.1});
        box(a,shield,{-11.27,0,21.1},{4.25,28.41,1.14});
        box(a,carbon,{-11.27,0,-20.3},{2.4,26.8,1.61});
        if(!at(a,1820.)){
            for(int j=0;j<3;j++)
                box(a,id(j+1),{-11.37,level*2.,(j-1)*13.2},{2.91,17.4,12.76});
            return;
        }
        // Match the sheet skins exactly to the distant grouped stacks.
        // Counterposed opening mechanisms leave headroom for a spreader.
        for(int j=-1;j<2;j++){
            auto row=a.shift({-11.37,2.*level,j*13.2});
            if(!at(row,745)){
                box(row,id(j+2),{0,0,0},{2.91,17.4,12.76});
                box(row,titanium,{-.76,0,-6.14},{1.63,17.8,.31});
                for(int q=-2;q<=2;q++)box(row,graphite,{-1.36,q*2.9,0},{.46,.08,12.52});
                continue;
            }
            for(int k=0;k<6;k++){
                auto can=row.shift({0,(k-2.5)*2.9,0});
                int m=(k+i*3+j*7)%7?id(j+2):id(j+3);
                box(can,m,{0,0,0},{2.91,2.77,12.19});
                if(!at(can,254))continue;
                for(int s:{-1,1}){
                    box(can,graphite,{-1.401,s*1.307,0},{.264,.173,12.22});
                    box(can,m,{-1.47,0,5.916*s},{.244,2.67,.275});
                    box(can,burnish,{-1.588,0,5.896*s},{.104,2.43,.074});
                }
                box(can,placard,{-1.467,.823,-4.88},{.043,.53,1.42});
                if(!at(can,92.))continue;
                for(int j=-16;j<=16;j++)
                    box(can,m,{-1.457,0,.331*j},{.085,2.42,.206});
            }
        }
    }
    static Pt head(double t,int side){
        const double alpha=cycle(t+47.*side,184.);
        const double z=-237.+474.*(step((alpha-8.)/74.)-step((alpha-99.)/74.));
        return {-69.,side*62.,z};
    }
    void hold(const Axes& a,double t){
        box(a,interior,{46.,0,0},{75.5,124.,669.});
        for(int s:{-1,1}){
            const auto beam=a.shift({0,s*79.,0});
            for(int j:{-1,1}){
                const double x=87.5*j;
                box(beam,graphite,{x,0,0},{18.,21.,708.});
                shaft(beam,ceramic,{x,-10.7*s,-345},{x,-10.7*s,345},6.82);
                shaft(beam,brass,{x,12.6*s,-347},{x,12.6*s,347},4.51);
            }
            for(int k=0;k<12;k++){
                const auto truss=beam.shift({0,0,k*56.-308.});
                shaft(truss,titanium,{-89.,0,k%2?-28.:28.},{89,0,k%2?28.:-28.},2.91);
                shaft(truss,carbon,{-89,0,-28},{87.,0,-28},3.92);
                box(truss,graphite,{9.5,3.*s,0},{121,14.4,55.8});
                box(truss,(k+s)%4?heatTile:oxidized,{9.,12.*s,0},{117,5.9,54.1});
                if(focal||at(truss,1680)){
                    box(truss,grill,{29.,15.*s,0},{53,.85,42.1});
                    box(truss,ceramic,{-23.1,14.6*s,0},{24.8,1.01,49.34});
                    box(truss,lampIce,{-39.,15.2*s,0},{.72,1.93,31.7});
                }
            }
            for(int i=0;i<14;i++)stores(a.shift({-5.,s*36.5,0}),i,s);
            // The bay ends transfer axial thrust into the four chords.
            auto cap=a.shift({0,0,338.*s});
            loft(cap,shield,{-27,0,0,96,88,.23},{27,0,0,96,88,.23});
            axial(cap,graphite,-32,32,56.);
            axial(cap,ceramic,-17,17,93.);
            axial(cap,titanium,-9,9,94.);
            box(cap,burnish,{-98.,1.,0},{6.,118.,29.});
            auto path=a.shift({-69.,s*62.,0});
            shaft(path,graphite,{0,0,-312},{0,0,312},3.18);
            shaft(path,oxidized,{-2.95,0,-313},{-2.95,0,313},1.66);
            double alpha=cycle(t+47.*s,184.);
            double z=head(t,s).z;
            const auto crane=path.shift({0,0,z});
            // Lens under the exposed end of the spreader shoe.
            box(crane,lampHeat,{-16.98,-13.02*s,0},{1.48,.43,8.7});
            box(crane,emblem,{0,0,0},{57.23,9.82,21.62});
            box(crane,graphite,{0,-6.43*s,0},{38.,6.15,19.65});
            box(crane,titanium,{-5,-10.78*s,0},{26.,4.11,18.3});
            box(crane,caution,{-2,-12.86*s,0},{27.8,2.76,16.3});
            const double move=11.+9.*(step((alpha-82.)/6.)-step((alpha-91.)/6.));
            const auto load=crane.shift({1.,-(14.31+move)*s,0});
            for(int i:{-1,1})for(int j:{-1,1})
                shaft(crane,burnish,{11.*i,-10.*s,5.4*j},{11.*i,-(14.5+move)*s,5.4*j},.48);
            box(load,shield,{0,0,0},{24.46,2.76,14.03});
            box(load,thermal,{0,-5.32*s,0},{22.7,8.35,12.88});
            for(int j=-2;j<=2;j++){
                const auto p=load.shift({5.56*j,0,0});
                box(p,titanium,{0,-5.28*s,0},{.47,9.08,13.21});
                if(!at(load,952))continue;
                box(p,emblem,{0,-10.16*s,0},{1.33,1.25,13.19});
                box(p,lampHeat,{0,-.8*s,6.99},{2.383,.6,.317});
                if(at(p,251.)&&j!=0){
                    box(p,placard,{0,-5.27*s,6.65},{.338,1.66,.25});
                    box(p,brass,{0,-3.94*s,6.74},{.26,.98,.18});
                }
            }
            if(!focal&&!at(cap,1370))continue;
            for(int j=-4;j<=4;j++){
                auto p=cap.shift({-101.,j*12.44,0}).yaw(-tau*.25);
                axial(p,graphite,-2.,1.1,5.27);
                axial(p,titanium,.8,1.9,4.52);
                axial(p,j%3?airlock:grill,1.6,2.,4.12);
                box(p,lampHeat,{6.68,0,.92},{.95,4.27,1.56});
            }
        }
        for(int i=0;i<12;i++){
            double z=i*56-308;
            box(a,graphite,{6,0,z},{7,36,52.4});
            // These fixed cargo galleries belong to Meridian. The
            // 30..54 range identifies moving planetary convoys.
            identity=92+i;
            box(a,i%3?stateroom:panorama,{1.9,0,z},{2.6,24,47.79});
            identity=24;
            box(a,shield,{4.,0,z+26.},{12,115,3.54});
            for(int s:{-1,1}){
                box(a,graphite,{-5.12,s*15.61,z},{7.4,2.4,9.3});
                box(a,s>0?lampIce:lampHeat,{-8.9,s*14.64,z},{.78,.81,4.44});
            }
            if(!focal&&!at(a.shift({3.,0,z}),1210.))continue;
            for(int s:{-1,1}){
                box(a,titanium,{-.64,s*12.92,z},{4.48,2.11,51.72});
                box(a,lampIce,{-2.63,s*12.17,z},{1.46,.85,38.69});
            }
        }
    }
    void reservoir(const Axes& c,int tone,int code){
        axial(c,tone,-98.6,98.6,38.3);
        for(int s:{-1,1}){
            oval(c,tone,{0,0,s*98.6},{76.6,76.6,55.8});
            axial(c,graphite,s*122.,s*130.,12.48);
            axial(c,titanium,s*129.5,s*132.,10.1);
        }
        for(int i=-2;i<=2;i++){
            const double z=i*47.;
            axial(c,graphite,z-3.1,z+3.1,39.14);
            axial(c,i==0?emblem:titanium,z-1.8,z+1.8,39.65);
        }
        auto p=c.roll(code*tau*.25);
        shaft(p,brass,{0,40.,-94.},{0,40.,94.},2.1);
        for(int s:{-1,1}){
            shaft(p,titanium,{0,40.,94.*s},{0,5.,130.*s},2.1);
            shaft(p,brass,{0,5.,130.*s},{0,-26.,130.*s},1.6);
        }
        if(!focal&&!at(c,1824.))return;
        for(int i=0;i<6;i++){
            auto side=c.roll(i*tau/6.-.21);
            shaft(side,oxidized,{0,39.,-99.},{0,39.,99.},.93);
            if(!at(side,840.))continue;
            for(int j=-2;j<=2;j++){
                double z=j*47.;
                box(side,graphite,{0,39.,z},{7.2,3.54,8.2});
                box(side,brass,{0,41.,z},{5.4,1.53,5.1});
                box(side,lampHeat,{0,41.81,z},{2.48,.67,.91});
            }
            box(side,enamel,{0,39.,23.4},{6.62,1.91,31.43});
            box(side,emblem,{0,40.13,18.1},{6.33,.81,4.73});
            box(side,grill,{0,40.14,31.9},{6.17,.77,8.47});
        }
    }
    void condenser(const Axes& a){
        axial(a,carbon,-934,-357,52.3);
        for(int i=0;i<6;i++){
            auto mount=a.roll(i*tau/6.+.094);
            auto tank=mount.shift({0,92.,-513});
            reservoir(tank,i%3==0?enamel:thermal,0);
            for(int s:{-1,1}){
                const double z=-513.+s*139.;
                box(mount,carbon,{0,81.,z},{26,77,12});
                shaft(mount,burnish,{-8.,52.,z},{-8.,117.,z},5.7);
                shaft(mount,titanium,{-37.,96.,z},{37.,96.,z},4.75);
                shaft(mount,graphite,{-41.,70.,z+6.},{-9.,108.,z},3.45);
                if(!at(tank,713.))continue;
                box(mount,brass,{0,102.,z},{27,12,16});
                box(mount,radiator,{0,119.,z},{23,5.5,8.8});
                oval(mount,lampIce,{0,122.,z},{2.6,1.34,2.77});
            }
        }
        // Segmented, staggered banks of heat pipes around the shielded
        // engine section. A clear space between each bank exposes the
        // collector and return headers all the way to the reactor.
        for(int s:{-1,1})for(int sign:{-1,1}){
            double angle=sign*(s<0?2.54:.6016);
            const Axes bank=a.roll(angle).shift({0,0,-782});
            shaft(bank,oxidized,{0,48.,0},{0,455.,0},7.38);
            for(int j:{-1,1}){
                shaft(bank,titanium,{0,40.,j*94.},{0,258.,j*72.},4.4);
                shaft(bank,shield,{0,68.,j*85.},{0,414.,j*85.},3.2);
                for(int i=0;i<7;i++){
                    const double y=88.+52*i;
                    auto vane=bank.shift({0,y+23.,j*44.});
                    box(vane,carbon,{0,0,0},{4.1,50.7,81.4});
                    box(vane,radiator,{0,0,0},{6.2,48.6,79.8});
                    if(!at(vane,1800.))continue;
                    box(vane,titanium,{0,0,39.89*j},{7.1,48.84,1.71});
                    for(int m:{-1,1})
                        shaft(vane,burnish,{0,m*22.,-41.},{0,m*22.,41.},3.49);
                    if(!at(vane,514.))continue;
                    for(int k=-3;k<=3;k++){
                        double z=9.96*k;
                        box(vane,oxidized,{0,0,z},{7.11,47.51,.64});
                        box(vane,graphite,{0,-21.67,z},{7.35,2.81,7.13});
                        box(vane,lampHeat,{0,-21.91,z},{7.57,.79,1.87});
                    }
                }
            }
            oval(bank,emblem,{0,455,0},{19.5,20.3,25.9});
            oval(bank,lampStop,{0,466,0},{4.3,4.32,4.31});
        }
        for(int i=0;i<5;i++){
            double z=-675-i*57.17;
            axial(a,i%2?graphite:thermal,z-26.,z+26.,i==4?86.:69.3);
            axial(a,brass,z-6.,z+6.,i==4?88.:74.);
        }
    }
    void drives(const Axes& a){
        axial(a,shield,-1003,-924,117.6);
        axial(a,titanium,-945,-931,125.8);
        axial(a,heatTile,-985,-974,128.8);
        axial(a,brass,-998,-995,121.5);
        for(int k=0;k<6;k++){
            const auto o=a.roll(k*tau/6.+.231).shift({0,92,-1008});
            shaft(o,graphite,{-14.,15.,-38.},{-14.,57.,71.},7.3);
            shaft(o,titanium,{14.,15.,-38.},{14.,23.,68.},7.1);
            axial(o,graphite,-74,31,34.9);
            axial(o,oxidized,-67,-12,36.73);
            axial(o,thermal,-42,-23,38.17);
            axial(o,brass,-30,-24,38.54);
            bell(o.shift({0,0,-54}),42.1,102.2,false,at(o,1320));
            if(!at(o,953.))continue;
            for(int i=0;i<8;i++){
                auto loop=o.roll(i*tau/8.);
                shaft(loop,titanium,{0,38.9,12.},{0,38.9,-51.},1.17);
                shaft(loop,burnish,{0,38.9,-51.},{0,21.,-72.},1.17);
                box(loop,shield,{0,39.,-7.},{11.,7.,23.6});
                box(loop,grill,{0,42.,-7.},{9.5,2.7,21.9});
                box(loop,lampHeat,{0,43.72,1.},{1.82,.98,1.62});
            }
        }
        axial(a,graphite,-1105,-985,43.28);
        axial(a,ceramic,-1082,-1010,44.82);
        axial(a,shield,-1092,-1073,46.21);
        axial(a,oxidized,-1114,-1096,41.11);
        axial(a,grill,-1121,-1111,39.19);
        axial(a,core,-1121.36,-1113,21.75);
    }
    static Pt escort(double t,int side){
        const double a=cycle(t+side*64.,194.);
        const double along=step((a-24.)/58.)-step((a-117.)/58.);
        const double cast=step((a-14.)/14.)-step((a-82.)/14.)+
                          step((a-103.)/14.)-step((a-171.)/14.);
        return {-146.-38.*cast,side*(49.+50.*cast),side*(-252.+504.*along)};
    }
    static Pt lighter(double t){
        double u=cycle(t+92.,519.);
        double run=step((u-93.)/167.)-step((u-281.)/196.);
        return {-154.-483.*run,-10.-59.*run,67.+113.*run};
    }
    // Both ends use the same three outboard silo valves as the
    // planet-side cargo exchanges. Here the lighter holds parallel to
    // the carrier, transferring coolant to the independent condenser.
    void transferStrip(const Axes& ship,double side,double seal){
        const auto frame=ship.shift({0.,0.,.75}).yaw(side*tau*.25);
        box(frame,graphite,{0.,0.,side>0?26.4:29.},{45.,13.,side>0?4.7:8.18});
        for(double x:{-17.,0.,17.}){
            const auto outlet=frame.shift({x,0.,0.});
            const double face=23.76-5.52*seal;
            axial(outlet,shield,24.,side>0?28.:31.,5.2);
            axial(outlet,thermal,face+.43,26.8,2.77);
            axial(outlet,brass,face+.17,face+.6,2.47);
            axial(outlet,hose,face,face+.27,2.06);
            if(!at(outlet,890.)&&!resolved(outlet,2.27))continue;
            for(int j=0;j<6;++j){
                const auto jack=outlet.roll(j*tau/6.);
                shaft(jack,titanium,{0.,2.46,face+.53},{0.,4.31,26.},.29);
                box(jack,seal>.99?lampGo:lampIce,{0.,4.44,24.01},{.69,.55,.41});
            }
        }
    }
    void transferWorks(const Axes& a,double t){
        const double p=cycle(t+92.,519.);
        const double attach=step((p-479.)/11.)+1.-step((p-78.)/11.);
        const double discharge=step((p-261.)/5.)-step((p-274.)/5.);
        const auto dock=a.shift({-154.,-10.,67.});
        const auto remote=a.shift({-637.,-69.,180.});
        transferStrip(dock,1.,attach);
        transferStrip(remote,-1.,discharge);
        for(double s:{-1.,1.}){
            // Vertical pipes leave the existing transfer aisle clear.
            shaft(dock,shield,{27.,-3.,s*18.},{27.,-61.,s*18.},2.4);
            shaft(dock,thermal,{27.,-61.,s*18.},{59.,-71.,s*18.},3.);
            shaft(dock,brass,{23.,-2.,s*18.},{23.,-61.,s*18.},1.13);
            const auto pack=remote.shift({-83.,0.,s*49.});
            box(remote,graphite,{-43.,11.,s*24.},{8.,6.,7.});
            box(remote,lampIce,{-39.,11.,s*24.},{.62,4.61,4.33});
            pressure(pack.pitch(-tau*.25),21.42,83.,thermal);
            shaft(pack,graphite,{0.,-23.,0.},{0.,23.,0.},23.41);
            shaft(pack,brass,{0.,-5.,0.},{0.,5.,0.},24.);
            for(double end:{-1.,1.}){
                shaft(pack,titanium,{0.,end*37.,0.},{31.,0.,-s*49.},4.06);
                shaft(pack,brass,{0.,end*47.,0.},{0.,end*47.,-s*49.},2.);
            }
            const auto panel=pack.shift({0.,0.,s*57.});
            shaft(panel,titanium,{0.,0.,-s*41.},{0.,0.,s*37.},3.41);
            for(double top:{-1.,1.}){
                const auto vane=panel.shift({0.,top*24.,0.}).roll(.31*top);
                box(vane,graphite,{0.,0.,0.},{3.,44.,73.});
                box(vane,radiator,{0.,0.,0.},{3.47,41.,70.});
                box(vane,lampIce,{0.,0.,s*36.7},{1.41,31.,.84});
            }
        }
        const auto block=remote.shift({-68.,0.,0.}).yaw(tau*.25);
        skin(block,shield,{{-37.,0.,0.,43.,23.,.37},{5.,0.,0.,52.,23.,.44},
            {38.,0.,0.,22.,6.,.27}});
        loft(block,panorama,{-24.,0.,15.,42.,12.,.41},{20.,0.,11.,31.,8.,.44});
        axial(block,oxidized,25.,38.,7.41);
        // Each of the two launches visits its own pair of handoff
        // points. Their long rail is shared with the crane, outside
        // the swept loading machinery and the central inspection slot.
        for(double s:{-1.,1.})for(double end:{-1.,1.}){
            const auto pier=a.shift({-146.,s*49.,end*252.}).yaw(tau*.25);
            shaft(pier,graphite,{0.,s*28.,60.},{0.,0.,19.},4.11);
            shaft(pier,brass,{0.,s*28.,31.},{0.,0.,19.},1.44);
            axial(pier,ceramic,12.,23.,6.38);
            axial(pier,shield,10.,14.,4.);
            axial(pier,hose,noseFace+.044,11.,1.58);
            axial(pier.shift({0.,noseAxis,0.}),brass,noseFace,noseFace+.044,.151);
            for(double side:{-1.,1.}){
                box(pier,cerulean,{side*5.,0.,14.},{3.07,5.24,5.37});
                box(pier,lampIce,{side*5.,0.,11.25},{1.66,1.31,.27});
            }
        }
    }
    void tender(const Axes& a,int serviceSide=0){
        // A 118 m unpressurised feeder. The pods and crew blister ride
        // narrow keels clear of the service equipment on the belly.
        skin(a,ceramic,{
            {19,0,-1,7,5,.37},{37,0,1.3,12.7,8.7,.54},
            {46,0,.4,10.5,7.3,.51},{54.5,0,-1.7,4.42,3.8,.47}});
        skin(a,panorama,{{33,0,7,6,2.7,.36},{41,0,7.9,9,3.3,.47},{49.2,0,3.7,4,1.3,.61}});
        box(a,graphite,{0,-3.6,-6.8},{13,6.65,79.7});
        box(a,shield,{0,4.4,-5.7},{7.4,6.71,75.1});
        box(a,cerulean,{0,6.1,-4.76},{8.27,5.86,45.21});
        for(int s:{-1,1}){
            auto engine=a.shift({11.32*s,0,-38.});
            axial(engine,shield,-13.1,14.7,7.61);
            axial(engine,thermal,-7.2,13.,7.96);
            axial(engine,emblem,3.,9.,8.18);
            box(engine,graphite,{-7.7*s,0,-1.2},{10.31,13.2,15.77});
            bell(engine.shift({0,0,-8.2}),7.26,16.9,false,at(engine,475));
            const auto silo=a.shift({s*10.4,0,.75});
            axial(silo,thermal,-24.11,21.79,6.91);
            oval(silo,thermal,{0,0,21.83},{13.8,13.8,8.1});
            for(int j=-1;j<2;j++)axial(silo,graphite,j*18.3-1.,j*18.3+1.,7.71);
            box(silo,emblem,{0,-6.44,-.68},{7.27,2.74,46.7});
            // The longitudinal pipe and marker pass over the three
            // pressure seats. Both stay inboard of the contact plane.
            shaft(silo,brass,{6.4*s,3.64,-24.},{6.4*s,3.64,18.},.66);
            oval(silo,s<0?lampStop:lampGo,{6.87*s,3.66,18.86},{1.31,1.56,1.53});
            const bool close=at(silo,1240.)&&(at(silo,420.)||resolved(silo,4.2));
            if(close||s==serviceSide)for(int i=-1;i<=1;i++){
                // One saddle per seat at all scales. The three end faces
                // meet the depot hoses at 18.24 m from the centreline.
                const auto port=silo.shift({s*6.14,0,i*17.}).yaw(s*tau*.25);
                axial(port,graphite,-1.7,.98,3.41);
                axial(port,burnish,.94,1.60,2.77);
                axial(port,airlock,1.56,1.70,2.14);
                if(close)box(port,lampIce,{0,2.43,1.566},{.54,.34,.14});
            }
            if(!at(silo,1240.))continue;
            shaft(a,titanium,{s*14.19,3.77,-4.1},{s*9.21,4.02,36.31},.716);
            box(a,enamel,{s*9.24,2.77,29.24},{6.15,3.01,12.36});
            box(a,grill,{s*9.24,4.12,28.46},{4.25,.78,9.43});
            box(a,lampIce,{s*9.24,4.25,34.8},{2.61,.62,1.05});
            box(a,shield,{s*7.7,-8.3,24.2},{2.51,4.11,13.33});
            if(!close)continue;
            shaft(a,shield,{s*4.,8.,19.91},{s*4.,13.4,20.11},.24);
            oval(a,lampHeat,{s*4.,13.77,20.11},{.51,.64,.59});
        }
        if(focal||at(a,1200.)){
            for(int j=-1;j<2;j++)tank(a.shift({0,10.51,j*15.}).yaw(.25*tau),j?thermal:brass,at(a,275)||resolved(a,1.19));
            auto lock=a.shift({0,-1.8,54.3});
            // The broad shoulder stops 60 mm behind the outer support
            // of a closed piston. Jaws bear on the 2.98 m radius neck.
            axial(lock,graphite,-2.,.96,3.57);
            axial(lock,burnish,.84,1.93,2.98);
            axial(lock,airlock,1.83,2.14,2.26);
        }
    }
    void carrier(const Axes& a,double t){
        const int saved=identity;
        identity=24;
        axial(a,graphite,353,750,36.);
        for(int i=0;i<6;i++)axial(a,thermal,365.+i*62.,412.+i*62.,39.);
        bow(a);
        for(int side:{-1,1})drum(a,side,t);
        hold(a,t);
        condenser(a);
        drives(a);
        identity=22;
        transferWorks(a,t);
        for(int side:{-1,1}){
            auto o=a.shift(escort(t,side)).yaw(.25*tau);
            // The navigation light sits on the shoulder behind the
            // charging contact. It clears the post even at hard dock.
            oval(o,lampIce,{0.,.204,8.08},{.47,.238,.376});
            launch(o,side<0?3:6,at(o,343.),at(o,86.),false);
        }
        tender(a.shift(lighter(t)));
        identity=saved;
    }
};
}
