#pragma once
#include "habitat-craft.hpp"
#include "habitat-material.hpp"
#include <cmath>

namespace peri::metropolis::kerbside {
using yard::Kit;
using yard::Axes;
using colonies::Pt;

inline void cycle(Kit& out,const Axes& stand,unsigned seed){
    const int paint=seed&1?saffron:seed&2?patina:enameled;
    auto tube=[&](int mat,Pt p,Pt q,double r){out.shaft(stand,mat,p,q,r);};
    constexpr int n=24;
    constexpr double arc=yard::tau/n,tyre=.026,rim=.316;
    const double contact=rim*std::cos(.5*arc)+tyre;
    const Pt rear={-.54,contact,0},front={.54,contact,0};
    for(auto at:{rear,front}){
        auto point=[&](double angle){return at+Pt{rim*std::cos(angle),rim*std::sin(angle),0};};
        for(int i=0;i<n;++i){
            Pt p=point((i-.5)*arc),q=point((i+.5)*arc);
            Pt d=(q-p)*.023;
            tube(obsidian,p-d,q+d,tyre);
        }
        for(int i=0;i<5;i++){
            double t=.5*arc+i*.1*yard::tau;
            tube(iron,point(t),point(t+yard::tau*.5),.0035);
        }
        tube(bronze,at+Pt{0,0,-.074},at+Pt{0,0,.074},.039);
    }
    // Step-through frame, fork, head tube, pedals and chain guard.
    const Pt crank={-.096,.306,0},seat={-.242,.848,0};
    const Pt head={.379,.768,0},bar={.327,1.072,0};
    tube(paint,crank,seat,.031);
    tube(paint,crank,head,.042);
    tube(paint,{-.143,.478,0},{.356,.821,0},.018);
    // Both dropouts straddle the tyre. Join the seat stays to their
    // bridge above the rear wheel and the fork to the steerer crown.
    tube(paint,{-.226,.788,-.055},{-.226,.788,.055},.018);
    tube(paint,{.39,.742,-.057},{.39,.742,.057},.024);
    tube(iron,head,bar,.023);
    tube(bronze,{.391,.736,0},{.359,.905,0},.037);
    tube(iron,{-.23,.804,0},{-.251,.93,0},.019);
    out.oval(stand,heartwood,{-.221,.934,0},{.272,.081,.178});
    tube(gunmetal,bar+Pt{0,0,-.256},bar+Pt{0,0,.256},.016);
    for(double sign:{-1.,1.}){
        Pt offset={0,0,.056*sign};
        tube(paint,crank+offset,rear+offset,.017);
        tube(paint,{-.226,.788,.055*sign},rear+offset,.012);
        tube(paint,front+offset,{.39,.742,.057*sign},.019);
        tube(heartwood,bar+Pt{0,0,sign*.251},bar+Pt{-.104,.017,.278*sign},.024);
        Pt arm=crank+Pt{0.,0.,.089*sign};
        Pt end=arm+Pt{.116*sign,.072*sign,0};
        tube(iron,arm,end,.012);
        out.box(stand,gunmetal,end+Pt{0,0,.045*sign},{.069,.026,.117});
    }
    tube(gunmetal,crank+Pt{0,0,-.083},crank+Pt{0,0,.083},.081);
    tube(iron,crank+Pt{0,0,.073},rear+Pt{0,0,.073},.022);
    // The saddle rail is fixed to the rack. A pannier rides on a pair
    // of stays from the rear axle with the reflector at its outer end.
    tube(bronze,{-.217,.739,-.162},{-.217,.739,.018},.026);
    tube(iron,rear+Pt{0,0,.06},{-.684,.696,.06},.013);
    tube(iron,rear+Pt{0,0,-.06},{-.684,.696,-.06},.013);
    out.box(stand,iron,{-.571,.704,0},{.437,.032,.271});
    out.box(stand,stop,{-.789,.704,0},{.017,.041,.092});
    if(seed&4){
        out.loft(stand,heartwood,{-.143,-.592,.819,.169,.107,.116},
                                {.143,-.592,.819,.169,.107,.116});
        out.box(stand,bronze,{-.592,.922,0},{.357,.027,.306});
        for(int j:{-1,1})
            out.box(stand,iron,{-.592+.101*j,.823,0},{.018,.224,.299});
    }
}

// Entire dock fits x = ±1.42, z = ±.39. It faces the shops' walk
// and is always reached from that walk without crossing traffic.
inline void dock(Kit& out,const Axes& stand,unsigned seed,unsigned detail){
    if(detail<3)return;
    const double z=-.162;
    auto rail=[&](Pt a,Pt b){out.shaft(stand,iron,a,b,.032);};
    for(double x:{-.411,.411}){
        out.box(stand,bronze,{x,.021,z},{.186,.042,.212});
        rail({x,.031,z},{x,.841,z});
        out.oval(stand,iron,{x,.841,z},{.067,.067,.067});
    }
    rail({-.411,.841,z},{.411,.841,z});
    rail({-.411,.739,z},{.411,.739,z});
    out.box(stand,basalt,{1.14,.039,z},{.37,.078,.31});
    out.profile(stand,iron,{1.14,.052,z},{1.14,1.218,z},.125,.114,1.,.541,.182);
    out.box(stand,bronze,{1.14,.981,-.061},{.286,.347,.134});
    out.box(stand,obsidian,{1.14,.997,.016},{.248,.242,.029});
    out.box(stand,warm,{1.14,1.078,.037},{.157,.016,.016});
    out.shaft(stand,bronze,{1.14,1.192,z},{1.14,1.307,z},.041);
    auto panel=stand.shift({1.14,1.296,z}).pitch(.481);
    out.box(panel,iron,{0,0,0},{.53,.042,.439});
    out.box(panel,obsidian,{0,.023,0},{.493,.012,.399});
    if(detail>3){
        for(int j:{-1,0,1})out.box(panel,bronze,{.124*j,.03,0},{.006,.004,.402});
        for(int j:{-1,1})out.box(panel,iron,{0,.029,.067*j},{.503,.004,.006});
        out.box(stand,iron,{1.14,.969,.032},{.144,.071,.011});
        for(int j=0;j<4;++j)
            out.box(stand,j<2+int(seed%3)?cool:basalt,{1.092+.032*j,.969,.041},{.022,.042,.008});
        out.box(stand,bronze,{1.14,.589,z},{.181,.037,.184});
        if(seed%7)cycle(out,stand,seed);
    }
}
}
