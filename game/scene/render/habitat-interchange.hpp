#pragma once
#include "habitat-craft.hpp"
#include "habitat-material.hpp"
#include "habitat-parcel.hpp"
namespace peri::metropolis::terminal {
using yard::Kit;
using yard::Axes;
using colonies::Pt;
inline unsigned options(){
    static const unsigned mode=[]{
        const char* p=std::getenv("PERI_FABRIC_TRANSFER");
        return p?unsigned(std::atoi(p)&3):3u;
    }();
    return mode;
}
// A ring segment is centred 94 metres from the cable. The original slab,
// lift bores, rail and approach volumes remain the source of clearance.
// Each sector owns the same radial envelope in the presentation and
// shadow trees. Nothing protrudes beyond its conservative parcel bounds.
inline void outfit(Kit& out,const Parcel& q){
    if(q.detail<1||!(options()&1))return;
    const unsigned sector=unsigned(q.seed),tier=q.detail;
    const bool lunar=q.style!=0;
    const int frame=lunar?iron:gunmetal;
    const int white=lunar?limestone:enameled;
    const int trim=lunar?saffron:patina;
    const auto a=Axes{q.p}.yaw(q.yaw).shift({-94.,lunar?49.:52.,0.});
    auto member=[&](int mat,Pt p,Pt d){out.box(a,mat,p,d);};
    auto bar=[&](int mat,Pt p,Pt end,double r){out.shaft(a,mat,p,end,r);};
    // Load path from the outer girder to each transfer pier. Sea
    // caissons have a timber-colour rising guard and black fender.
    for(double sign:{-1.,1.}){
        bar(frame,{128,-18.3,sign*5.},{154,-7.33,sign*17.},1.18);
        if(tier>=2){
            member(frame,{155.4,-7.71,sign*17.},{8.9,3.8,5.3});
            member(lunar?basalt:obsidian,{157.67,-4.32,sign*16.36},{3.59,6.17,4.27});
            if(!lunar){
                member(rust,{159.56,-8.16,sign*16.36},{.48,1.31,5.08});
                bar(obsidian,{160.08,-7.15,sign*16.36},{160.08,-.42,sign*16.36},.79);
            }
        }
    }
    const bool gantry=sector%5==0,flight=sector%5==3;
    // The hoist towers have diagonal lattice members and pressurised
    // galleries. A storage and access cowl straddles both main legs.
    if(gantry){
        member(frame,{59.,139.6,0},{16.34,4.07,24.21});
        member(white,{58.7,141.98,0.},{13.6,1.24,21.82});
        member(vertical,{59.61,138.3,0},{15.73,2.63,23.01});
        for(double sign:{-1.,1.}){
            const auto leg=[&](double v){return Pt{96.-37.*v,139.*v,sign*(12.-6.*v)};};
            const auto stays=[&](double v){return Pt{55.+4.*v,139.*v,sign*(8.6-2.6*v)};};
            for(unsigned k=0;k<6;k++){
                double v=(k+.5)/7.,u=(k+1.5)/7.;
                bar(frame,leg(k%2?u:v),stays(k%2?v:u),.582);
            }
            bar(iron,leg(.035),leg(.113),3.94);
            bar(frame,leg(.921),leg(.983),3.83);
            if(tier<2)continue;
            // Hoist shoes and adjustment flanges are axial sleeves, so
            // there is a real overlap with the load-bearing cylinders.
            for(double t:{.125,.348,.572,.791,.904}){
                bar(frame,leg(t-.008),leg(t+.008),3.64);
                bar(white,leg(t+.004),leg(t+.0087),3.77);
            }
            bar(obsidian,leg(.073)+Pt{3.28,0,sign*1.14},
                         leg(.978)+Pt{3.28,0,sign*1.14},.335);
            bar(iron,leg(.073)+Pt{3.16,0,sign*1.77},
                         leg(.978)+Pt{3.16,0,sign*1.77},.17);
            for(double h:{10.,38.,66.,94.,122.}){
                member(frame,{57.4,h,sign*7.7},{13.7,1.46,7.53});
                member(trim,{57.4,h+.8,sign*11.41},{13.6,.89,.23});
                if(tier>=3){
                    member(railing,{57.4,h+1.89,sign*11.41},{13.6,.089,.092});
                    for(double dx:{-6.64,-3.32,0.,3.32,6.64})
                        member(railing,{57.4+dx,h+1.37,sign*11.41},{.081,1.11,.079});
                    member(cool,{57.4,h+.164,sign*11.51},{3.66,.14,.12});
                }
            }
            member(iron,{58.4,143.41,sign*7.14},{10.43,2.1,3.36});
            member(vent,{58.4,144.61,sign*7.14},{9.72,.47,3.});
            member(trim,{58.4,139.26,sign*12.23},{11.03,1.73,.32});
            member(warm,{58.4,138.24,sign*12.21},{12.7,.19,.24});
        }
        // Exposed face of the maintenance car, on two inclined guides.
        const double level=36.+double((sector*13+1)%47);
        for(double sign:{-1.,1.})
            bar(iron,{49.8,12.14,sign*2.85},{53.4,137.92,sign*2.85},.374);
        member(obsidian,{48.+.032*level,level,0},{5.4,8.52,6.34});
        member(white,{46.+.032*level,level,0},{3.11,7.95,6.6});
        member(vertical,{44.21+.032*level,level+1.17,0},{.53,3.27,5.34});
    }else{
        const double crown=flight?47.:29.+(sector%3)*7.;
        for(double sign:{-1.,1.}){
            // Weather doors, pressure bays and service galleries address
            // the sequence of radial transfer platforms.
            member(frame,{100.62,crown*.48,sign*10.},{1.37,crown*.88,8.21});
            member(office,{101.36,crown*.704,sign*10.},{.67,6.2,7.41});
            member(trim,{101.68,crown*.704-3.52,sign*10.},{.74,1.12,8.85});
            member(iron,{101.61,crown*.704+3.46,sign*10.},{.55,.61,7.96});
            if(flight){
                member(white,{81.,crown-3.1,sign*14.15},{40.1,4.12,1.63});
                member(office,{81.,crown-2.48,sign*14.91},{39.12,2.18,.44});
                for(double x:{62.,74.,86.,98.})
                    bar(frame,{x,crown-9.,sign*13.},{x,crown+.3,sign*15.1},.531);
            }else{
                member(frame,{80.7,crown+2.18,sign*10.},{19.5,2.99,6.69});
                member(vent,{80.7,crown+3.76,sign*10.},{17.34,.34,5.12});
                if(tier>1){
                    member(iron,{94.3,crown+1.7,sign*10.},{5.92,1.9,5.26});
                    member(roof,{94.4,crown+2.84,sign*10.},{6.19,.47,5.51});
                    for(double r:{65.,68.4})bar(white,{r,crown+.77,sign*10.},{r,crown+4.31,sign*10.},1.36);
                }
            }
        }
    }
    if(tier<2)return;
    // Avoid the four-metre enclosed track. Roof parapets and suspended
    // service trays run parallel to the circulating hall.
    for(double s:{-1.,1.}){
        member(frame,{144.+s*7.36,14.31,0},{.27,.68,45.55});
        member(iron,{144.+s*6.66,14.49,0},{.37,.26,45.35});
        member(frame,{157.12,.98,s*14.31},{2.84,1.79,15.3});
        member(trim,{157.12,1.94,s*14.31},{2.93,.27,15.44});
        if(tier>2){
            member(obsidian,{158.86,.431,s*15.12},{.21,.97,17.92});
            member(iron,{158.86,1.47,s*15.12},{.14,.18,17.93});
            for(int i=0;i<7;i++)
                member(railing,{158.91,.826,s*(6.34+2.89*i)},{.096,1.51,.1});
            member(vent,{157.11,2.13,s*14.31},{2.35,.24,12.62});
        }
    }
}
}
