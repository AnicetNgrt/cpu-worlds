#pragma once
#include "habitat-stamps.hpp"
// The three half-buried pressure courts are the heart of a lunar ore port.
// All measurements are metres above the balanced local construction grade.
namespace peri::metropolis::frontier {
namespace R=civic::ravel;
struct Yard:Corpus {
    // Chamfered metal stock, gusseted framework and pressure fittings are
    // common to the expedition yards. A front face looks down local +Z.
    void stamp(lunar::Mark label){parts.back().origin=static_cast<int>(label);}
    void barrel(const Axes& a,int m,double l,double h,double width,double depth,
                double fraction=.21,double sx=.98,double sz=.98,double dx=0.,double dz=0.){
        chamfer(a,m,l,h,width,depth,fraction,sx,sz,dx,dz);
    }
    void beam(const Axes& a,int m,Pt p,Pt q,double w,double h){strut(a,m,p,q,w,h);}
    void gallery(const Axes& a,double l,double h,double w,double z){
        for(int side:{-1,1}){
            double x=side*w*.5;
            box(a,iron,{x,.5*(l+h),z},{.129,h-l,.154});
            box(a,saffron,{x,.5*(l+h)+.119,z+.082},{.057,(h-l)*.74,.026});
        }
        box(a,enameled,{0,h,z},{w+.124,.092,.183});
    }
    void lock(const Axes& door,int cap,Legend title,bool wide=false){
        const double r=wide?2.16:1.55,h=wide?2.35:1.79;
        auto a=door.shift({0,h,0});
        axial(a,iron,-2.14,-.393,r*1.28);
        axial(a,enameled,-.68,-.08,r*1.26);
        axial(a,cap,-.41,.016,r*1.148);
        axial(a,gunmetal,-.21,.058,r*1.054);
        axial(a,tiles,.038,.129,r);stamp(lunar::hatch);
        box(a,basalt,{0,0,.135},{.061,r*1.968,.043});
        for(int s:{-1,1}){
            double x=.36*r*s;
            auto p=a.shift({x,.11*r,.133});
            axial(p,basalt,-.041,.051,.245*r);
            axial(p,bronze,.031,.087,.20*r);
            axial(p,skylight,.082,.107,.173*r);stamp(lunar::visorLens);
            box(p,iron,{0,-.418*r,.071},{.641*r,.058,.114});
            box(p,cap,{s*.043,-.402*r,.112},{.29*r,.084,.085});
            box(a,iron,{s*r*1.32,-h+.768,0},{.183,2.01,.317});
            box(a,cool,{s*r*1.32,-h+1.79,0},{.134,.241,.191});
        }
        // The dust hood carries an amber task strip above the pressure
        // door. The opaque lip and the two carriers occlude both stars.
        const auto hood=a.shift({0,r*1.052+.377,.382});
        box(hood,iron,{0,.029,0},{1.923*r,.13,.667});
        box(hood,warm,{0,-.052,.116},{1.632*r,.046,.163});
        box(hood,cap,{0,-.041,.318},{1.963*r,.142,.066});
        for(int s:{-1,1}){
            box(hood,gunmetal,{s*.874*r,-.07,.066},{.092,.194,.562});
            beam(hood,bronze,{s*.921*r,.024,-.206},{s*.918*r,-.31,-.282},.095,.071);
        }
        sign(a,title,{0,r*1.052,.147},r*1.891,.46);
        box(door,footway,{0,.056,-.376},{r*2.7,.117,2.1});
        box(door,saffron,{0,.12,.476},{r*1.943,.033,.212});stamp(lunar::caution);
    }
    void road(Pt p,Pt q,double width,bool motor,bool trim=true){
        const double l=(p-q).size();
        if(l<.01)return;
        Pt n=(q-p).unit();
        if(std::abs(n.y)>.96){
            Pt b=p.y<q.y?p:q;
            auto a=districtAxes(b);
            for(double i:{-1.,1.})for(double j:{-1.,1.})
                box(a,i*j>0?iron:gunmetal,{i*1.749,l*.5+1.414,j*1.749},{.206,l+3.089,.21});
            box(a,gunmetal,{0,l+2.904,0},{3.927,.293,3.942});
            for(double i:{-1.,1.}){
                box(a,bronze,{i*1.881,l*.5,0},{.145,l,.201});
                box(a,cool,{i*1.88,l+2.712,0},{.283,.161,2.25});
            }
            return;
        }
        const auto a=Axes::from((p+q)*.5,n,alongY);
        const double h=p.y>5?.72:motor?.593:.713;
        box(a,motor?highway:footway,{0,-.5*h,0},{width,h,l+.012});
        if(trim&&l>6)for(double s:{-1.,1.}){
            box(a,motor?iron:gunmetal,{s*(.5*width-.062),-.043,0},{.138,.102,l});
            box(a,motor?limestone:saffron,{s*(.5*width-.208),.002,0},{.046,.011,l});
            if(p.y>5.&&l>14.){
                box(a,iron,{s*(.5*width-.084),1.066,0},{.112,.101,l});
                for(int j=0;j<=int(l/5);j++)box(a,iron,{s*(.5*width-.084),.537,l*(j/double(int(l/5))-.5)},{.084,1.138,.091});
            }
        }
        if(!motor&&p.y<2){
            const auto corner=districtAxes(p);
            drum(corner,footway,-h*.5-.004,h,.5*width,.5*width);
        }
    }
    void rail(Pt p,Pt q){
        const double distance=(p-q).size();
        auto a=Axes::from((p+q)*.5,(q-p).unit(),alongY);
        box(a,iron,{0,-1.84,0},{5.97,.91,distance+.04});
        box(a,track,{0,-1.07,0},{6.27,.64,distance+.05});
        for(double side:{-1.,1.}){
            box(a,enameled,{side*2.91,-.76,0},{.287,.63,distance+.04});
            box(a,bronze,{side*1.66,-.578,0},{.503,.393,distance+.04});
            box(a,iron,{side*1.66,-.32,0},{.591,.139,distance+.04});
        }
        const int steps=std::max(1,int(distance/31.4));
        for(int k=0;k<steps;k++){
            double z=distance*((k+.5)/steps-.5);
            const auto wx=a.at({0,0,z});
            if(std::abs(wx.x+950)<5.1||std::abs(wx.x-964)<5.1)z+=6.498;
            auto b=a.shift({0,-p.y,z});
            if(std::abs(a.at({0,0,z}).x)<10.1)continue;
            barrel(b,iron,-.29,1.32,4.21,3.11,.25,.71,.72);
            barrel(b,limestone,.84,p.y-4.1,2.63,2.134,.31,.73,.68);
            barrel(b,gunmetal,p.y-4.2,p.y-2.214,2.47,1.986,.25,2.07,1.21);
            box(b,saffron,{0,1.41,0},{2.714,.318,2.231});
        }
    }
    void platform(Pt p,int station){
        const auto center=districtAxes(p);
        for(double s:{-1.,1.}){
            auto a=s>0?center:center.yaw(.5*tau);
            box(a,footway,{0,-.412,5.835},{39,.824,5.51});
            box(a,gunmetal,{0,-1.026,5.18},{38, .585,5.83});
            box(a,saffron,{0,.013,3.6},{38.7,.026,.29});
            for(double x:{-15.,-4.33,4.33,15.}){
                waiting(a,x,7.957,5.641,-1,s>0?saffron:brick,station%2?oreRail:groundControl);
            }
            const Pt lift={9.6,-p.y+.542,9.6};
            auto lower=a.at(lift),upper=a.at({9.6,0,9.6});
            road(lower,upper,2.4,false);
            box(a,footway,{9.6,-.294,9.39},{3.46,.587,3.872});
            box(a,gunmetal,{9.6,-.629,9.532},{3.62,.28,4.12});
            sign(a,metropolis::lift,{9.6,2.57,10.866},1.42,.451);
        }
    }
};
struct Ravel:Yard {
    void residence(const Axes& a,const civic::Area& b,unsigned i){
        const double w=b.width,h=b.height,d=b.depth;
        const int shell=b.district==1?enameled:b.district==0?limestone:tiles;
        const int color=b.district==0?brick:b.district==1?saffron:patina;
        // Layered regolith shoulders shield the occupied volume. A split
        // daylight slot follows the crown of the unpressurised outer skin.
        barrel(a,basalt,-1.18,1.464,w+2.55,d+1.87,.15,.943,.974);
        barrel(a,moss,1.21,h*.72,w+2.331,d+.39,.19,.749,.94);
        auto vat=a.shift({0,h*.48,0});
        skin(vat,shell,{{-.51*d,0,0,w*.339,h*.312,.31},
                         {-.43*d,0,.8,w*.41,h*.442,.39},
                         {.431*d,0,.8,w*.41,h*.442,.39},
                         {.514*d,0,0,w*.341,h*.413,.28}});
        barrel(a,shell,h*.77,h+1.06,w*.681,d*.817,.18,.79,.927);
        barrel(a,gunmetal,h+.844,h+1.437,w*.337,d*.713,.13,.91,.94);
        box(a,meeting,{0,h+1.46,0},{w*.286,.18,d*.671});
        for(int k=0;k<6;k++){
            double z=d*((k+.5)/6-.5);
            box(a,shell,{0,h+1.22,z},{w*.537,.391,.386});
            for(double side:{-1.,1.}){
                Pt p{side*w*.289,h+1.106,z},q{side*w*.467,h*.613,z};
                beam(a,shell,p,q,.41,.38);
                beam(a,iron,q,{side*w*.555,.098,z},.476,.44);
                box(a,color,q,{.824,.557,.536});
            }
        }
        auto face=a.shift({0,0,d*.5+.191});
        barrel(face,gunmetal,1.92,h*.794,w*.748,2.764,.17,.96,.83);
        for(double x:{-1.,1.}){
            const auto flank=face.shift({x*w*.283,0,1.16});
            box(flank,shell,{0,h*.445,0},{.167*w,h*.813,.978});
            box(flank,color,{0,h*.36,.547},{.17*w,.571,.135});
            box(flank,basalt,{0,h*.597,.568},{w*.147,h*.19,.212});
            box(flank,waterglass,{0,h*.597,.685},{w*.131,h*.164,.105});
            for(double y:{.511,.683})
                box(flank,enameled,{0,h*y,.753},{w*.162,.104,.28});
            shaft(flank,bronze,{x*1.87,.31,.47},{x*1.87,h*.811,.47},.131);
        }
        box(face,enameled,{0,h*.59,1.23},{w*.334,h*.36,.943});
        box(face,iron,{0,h*.576,1.81},{w*.282,h*.229,.295});
        box(face,skylight,{0,h*.567,1.998},{w*.253,h*.187,.245});
        box(face,color,{0,4.07,2.003},{6.281,.419,1.616});
        Legend label=b.use==Use::Home?(i%2?habNorth:habSouth):b.use==Use::Lab?polarLab:b.use==Use::Clinic?clinic:
                     b.use==Use::School?quarters:b.use==Use::Shop?stores:locks;
        lock(face.shift({0,0,2.217}),color,label);
        heating(a,w,h,d,color,seed(i,12));
        control(a,w,h,d,color,b.use,i);
    }
    void refuge(const Axes& a,const civic::Area& b,int j){
        const int accent=j==1?patina:j==2?brick:saffron;
        const double r=b.width*.5;
        drum(a,basalt,1.382,4.341,r*1.045,r*1.045);
        drum(a,enameled,5.497,4.183,r,r);
        drum(a,gunmetal,7.991,1.241,r*1.04,r*1.04);
        drum(a,accent,8.826,.528,r*1.048,r*1.048);
        drum(a,atrium,10.542,3.103,r*.873,r*.873);
        drum(a,iron,12.41,.936,r*.937,r*.937);
        oval(a,j==1?skylight:tiles,{0,12.458,0},{r*1.746,j==1?26.:17.,r*1.746});
        // The spherical pressure wall seats in a laminated collar.
        // Stepped exposed lips meet the existing pressure lock.
        for(int k=0;k<4;k++){
            double width=r*(1.015+.009*std::cos(k*1.436));
            drum(a,k==2?accent:gunmetal,4.899+.528*k,.558,width,width);
        }
        for(int n=0;n<12;n++){
            auto bay=a.yaw(n*tau/12.);
            box(bay,iron,{0,8.927,r*.988},{2.394,.398,1.152});
            box(bay,cool,{0,8.918,r*.988+.573},{1.891,.065,.044});
        }
        if(j!=1){
            drum(a,gunmetal,20.68,1.511,5.38,5.38);
            drum(a,accent,21.581,.422,4.947,4.947);
            drum(a,iron,23.91,4.84,1.648,1.648);
            shaft(a,iron,{0,26,0},{0,40.5,0},.091);
            shaft(a,stop,{0,40.5,0},{0,40.791,0},.204);
            drum(a,iron,25.79,.641,1.258,1.258);
            drum(a,tiles,26.246,.614,.827,.827);
            drum(a,accent,26.571,.163,.848,.848);
        }
        lock(a.shift({0,0,r+2.51}),accent,j==1?greenRoom:j==2?clinic:polarLab,true);
    }
// Ravel's occupied floors have two escape systems. The uncovered walkways
// carry suited workers at grade. A segmented clear-span pressure duct links
// the upper floors to the core and to the settlement on either side.
    void sleeve(Pt p,Pt q,int cap,bool support=false){
        auto a=Axes::from(p,q-p,alongY);
        double l=(q-p).size();
        shaft(a,enameled,{0,0,-.8},{0,0,l+.8},2.07);
        box(a,iron,{0,-1.774,.5*l},{3.941,.734,l+1.6});
        box(a,bronze,{0,1.944,.5*l},{1.081,.37,l+1.6});
        for(int s:{-1,1})box(a,skylight,{s*2.016,.134,.5*l},{.241,1.162,l+.416});
        int n=std::max(2,int(std::round(l/6.5)));
        for(int i=0;i<n;++i){
            double z=i*l/n;
            axial(a,i%3?iron:cap,z-.281,z+.315,2.273);
            if(i%3==0)axial(a,iron,z-.11,z+.11,2.348);
            if(!support||i==0||i==n-1||i%4)continue;
            Axes base=a.shift({0,0,z});
            for(int s:{-1,1}){
                const double x=4.31*s;
                box(base,gunmetal,{x,-6.827,0},{1.614,2.317,1.898});
                beam(base,tiles,{x,-6.731,0},{s*1.65,-1.031,0},.69,.781);
            }
        }
    }
    void vacuum(){
        for(int g=0;g<3;g++){
            const double x=g==0?-343:g==2?343:0;
            const double z=g==0?-103:g==2?-116:-86;
            const double radius=(g==0?82.:g==1?91.:78.)+18.;
            const int cap=g==0?brick:g==1?saffron:patina;
            auto origin=districtAxes({x,7.194,z});
            for(int j=0;j<20;j++){
                const auto arm=origin.yaw(tau*j/20);
                const Pt u=arm.at({0,0,radius});
                const Pt v=origin.yaw(tau*(j+1)/20).at({0,0,radius});
                if(j%5==4||j%5==0)sleeve(u,v,cap);
                else shaft(Axes{},iron,u,v,1.87);
                if(j==3||j==8||j==13||j==18){
                    const double reach=radius-21.7;
                    sleeve(arm.at({0,0,20.2}),arm.at({0,0,radius}),cap);
                    for(int i=1;i<=2;i++){
                        const double at=21.7+i*reach*.337;
                        auto b=arm.shift({0,0,at});
                        barrel(b,iron,-8.483,-6.18,4.52,4.25,.25,.79,.78);
                        barrel(b,tiles,-6.718,-1.63,3.722,3.82,.31,.52,.52);
                        barrel(b,cap,-4.731,-4.331,3.116,3.214);
                    }
                }
            }
        }
        // Two articulated transfer corridors. Their supports straddle the
        // EVA paths and stop short of the end bays.
        sleeve({-264.,7.194,-103.},{-90.,7.194,-86.},brick,true);
        sleeve({90.,7.194,-86.},{261.,7.194,-116.},patina,true);
    }
    void heating(const Axes& a,double w,double h,double d,int tone,int code){
        // External radiator bank, process face and three fluid couplings.
        const auto rear=a.shift({0,0,-d*.5}).yaw(.5*tau);
        const double r=.765*w;
        box(rear,iron,{0,.442*h,.224},{r,.706*h,1.289});
        box(rear,vent,{0,.422*h,.911},{.86*r,.429*h,.169});stamp(lunar::ventilator);
        for(int j=-1;j<=1;j++){
            auto u=rear.shift({j*r*.319,.691*h,1.037});
            box(u,j?tone:gunmetal,{0,0,0},{.292*r,.852,.312});
            box(u,j?vent:warm,{0,0,.187},{.267*r,j?.459:.105,.146});
            box(u,iron,{0,-2.61,.096},{.302,4.971,.348});
            shaft(u,bronze,{.224,-.61,.252},{.224,-4.71,.252},.11);
        }
        for(int k:{-1,1}){
            const auto leg=rear.shift({k*r*.381,0,1.289});
            double y=h*.327;
            shaft(leg,iron,{0,.71,0},{0,y+.87,0},.229);
            box(leg,enameled,{0,y,0},{1.31,1.21,.87});
            axial(leg.shift({0,y,.517}),bronze,-.29,.214,.42);
            axial(leg.shift({0,y,.617}),gunmetal,.182,.264,.321);
        }
        if(code%3){
            auto roof=a.shift({w*.251*(code%2?1.:-1.),h+.417,0});
            double height=code%3==2?4.7:2.99;
            box(roof,gunmetal,{0,.52,0},{1.198,1.491,7.42});
            box(roof,tone,{0,.91,0},{1.33,.291,7.66});
            for(double z:{-2.066,2.066}){
                auto radiator=roof.shift({0,.69,z}).roll(.193);
                box(radiator,basalt,{0,height*.51,0},{.312,height,3.71});
                for(double s:{-1.,1.}){
                    box(radiator,s<0?iron:tiles,{s*.142,height*.51,0},{.128,.931*height,3.52});
                    box(radiator,tone,{0,height*.51,s*1.893},{.379,height+.14,.191});
                }
                box(radiator,iron,{0,height*1.014,0},{.391,.163,3.81});
            }
        }
    }
    void control(const Axes& a,double w,double h,double d,int tint,civic::Use purpose,unsigned i){
        const auto roof=a.shift({0,h+1.18,0});
        if(purpose==Use::Lab||purpose==Use::Office){
            drum(roof,iron,1.62,3.17,w*.299,w*.299);
            drum(roof,tint,3.3,.57,w*.32,w*.32);
            drum(roof,enameled,5.87,4.83,w*.287,w*.287);
            drum(roof,skylight,6.179,1.84,w*.301,w*.301);
            drum(roof,iron,8.483,.61,w*.319,w*.319);
            oval(roof,tiles,{0,8.341,0},{w*.581,5.87,w*.581});
            shaft(roof,iron,{0,9.,0},{0,16.33,0},.211);
            shaft(roof,stop,{0,16.03,0},{0,16.59,0},.316);
            for(double s:{-1.,1.}){
                auto feed=roof.shift({w*.15*s,0,0});
                shaft(feed,enameled,{0,9.,0},{0,13.418,0},.09);
                double l=s>0?4.4:1.04;
                box(feed,vent,{0,13.1,0},{.71,l,1.116});
            }
        }else if(purpose==Use::Clinic||purpose==Use::Shop){
            barrel(roof,iron,-.213,2.839,w*.626,d*.674,.14,1.086,1.116);
            barrel(roof,tiles,2.843,4.919,w*.678,d*.748,.134,.966,.951);
            barrel(roof,atrium,3.081,4.426,w*.692,d*.759,.143,1.01,1.02);
            box(roof,tint,{0,4.87,0},{.628*w,.413,.691*d});
            box(roof,meeting,{0,5.16,0},{.571*w,.223,.519*d});
        }else{
            if(i%5==0){
                const auto pedestal=roof.shift({0,0,-.281*d});
                drum(pedestal,enameled,1.78,4.12,2.6,2.6);
                drum(pedestal,bronze,3.83,.69,2.922,2.922);
                drum(pedestal,tiles,4.918,1.71,2.471,2.471);
                oval(pedestal,tiles,{0,5.81,0},{4.91,3.16,4.91});
                shaft(pedestal,iron,{0,5.81,0},{0,10.44,0},.179);
                box(pedestal,iron,{0,9.573,0},{3.7,.146,.271});
                shaft(pedestal,stop,{0,10.431,0},{0,10.717,0},.18);
            }
        }
    }
    void build();
};
}

namespace peri::metropolis::frontier {
struct Plant:Yard {
    void fuel(const Axes& a,int j){
        // A transfer trench lies outside the touchdown circle. Its outward
        // arms connect two segregated cryogens to the tower umbilical.
        const auto yard=a.shift({-61.,.119,-18.});
        barrel(yard,gunmetal,-1.,1.43,18.3,34.4,.15,.953,.937);
        for(double s:{-1.,1.}){
            const auto silo=yard.shift({0,0,s*7.45});
            double h=19.+(s>0?5.:0.);
            drum(silo,iron,1.485,2.1,5.1,5.1);
            drum(silo,tiles,(2.+h)*.5,h-2.,4.763,4.763);
            oval(silo,enameled,{0,h,0},{9.516,7.428,9.516});
            for(int k=0;k<5;k++){
                double y=h-(h-3.)*k/4;
                drum(silo,(k%4==0)?(s>0?brick:patina):iron,y,.421,4.892,4.892);
                box(silo,saffron,{5.07,y,0},{1.309,.212,2.85});
            }
            shaft(silo,bronze,{5.24,.816,1.77},{5.24,h+1.197,1.77},.343);
            shaft(silo,iron,{5.24,h+.84,1.77},{2.22,h+.84,1.77},.337);
            shaft(silo,gunmetal,{5.24,2.73,1.77},{18.63,2.73,1.77},.316);
            shaft(silo,bronze,{18.63,2.73,1.77},{18.63,2.73,-s*7.45+5.8},.316);
            box(silo,vent,{-5.88,2.9,3.8},{1.75,2.91,2.14});stamp(lunar::ventilator);
        }
        auto pump=yard.shift({1.447,0,13.69});
        barrel(pump,enameled,-.12,4.86,8.36,5.621,.19,.961,.912);
        box(pump,gunmetal,{0,3.2,2.82},{6.774,1.262,.211});
        sign(pump,j?metropolis::pump:stores,{0,3.39,3.01},4.33,.868);
        auto service=a.shift({-62.,0,-39.}).yaw(tau*.5);
        for(double s:{-1.,1.}){
            shaft(service,iron,{s*.516,2.41,0},{s*.516,2.41,73.},.372);
            shaft(service,bronze,{s*.516,2.41,73.},{s*.516,0,73.},.409);
        }
        for(int k=0;k<10;++k){
            const double z=2.2+k*7.8;
            box(service,basalt,{0,.2,z},{3.421,.817,2.142});
            box(service,tiles,{0,1.216,z},{1.22,1.91,.713});
            box(service,iron,{0,2.18,z},{2.23,.281,.94});
        }
        auto lamp=a.shift({45.,0,16.7});
        drum(lamp,iron,1.1,2.89,2.71,2.71);
        shaft(lamp,enameled,{0,1.2,0},{0,24.1,0},.551);
        for(double side:{-1.,1.}){
            box(lamp,gunmetal,{side*.264,23.57,0},{2.36,2.11,4.571});
            box(lamp,cool,{side*1.573,23.64,0},{.21,1.184,3.897});
        }
        box(lamp,stop,{0,25.11,0},{.663,.833,.733});
    }
    void fieldKit(){
        for(double x:{-532.,532.}){
            auto service=Axes{{x,0,427}};
            for(double s:{-1.,1.}){
                const auto well=service.shift({s*24.,0,1.266});
                barrel(well,iron,-.889,1.331,37.31,16.28,.19,.932,.892);
                for(int j=0;j<4;j++){
                    auto bank=well.shift({(j-1.5)*7.84,0,0});
                    barrel(bank,tiles,.951,5.461,6.41,11.136,.16,.99,.96);
                    box(bank,saffron,{0,4.63,5.48},{4.989,.414,.229});
                    box(bank,vent,{0,2.91,5.583},{4.332,2.718,.181});stamp(lunar::ventilator);
                    box(bank,iron,{0,5.43,0},{5.811,.486,8.687});
                    drum(bank,iron,5.672,.612,2.14,2.14);
                    drum(bank,basalt,6.101,.376,1.844,1.844);
                }
                for(double y:{1.86,2.57,3.28}){
                    shaft(well,bronze,{0,y,-5.88},{0,y,-19.11},.271);
                    shaft(well,iron,{10.,y,-5.88},{10.,y,-19.28},.285);
                }
            }
        }
        // The combiner masts are in open service strips. Their lateral
        // footprint leaves both ends of each maintenance bridge clear.
        for(int side:{-1,1})for(int unit=0;unit<3;unit++){
            const double x=side*(303.+408.*unit);
            auto mast=Axes{{x,0,344.}};
            barrel(mast,basalt,-.461,1.488,9.71,9.53,.168,.806,.817);
            barrel(mast,iron,1.141,21.13,3.644,3.521,.095,.46,.484);
            for(double y:{7.,14.,21.}){
                barrel(mast,enameled,y-.427,y+.641,5.21,5.84,.148,.839,.853);
                box(mast,saffron,{0,y+.151,0},{10.321,.674,.51});
                for(double x:{-4.9,4.9})box(mast,bronze,{x,y+.936,0},{.512,1.184,.519});
            }
            box(mast,stop,{0,21.7,0},{.724,.616,.452});
        }
        for(double side:{-1.,1.})for(int i=0;i<2;++i){
            const double x=side*(303.+408.*i);
            for(double delta:{-4.9,4.9}){
                Pt p{x+delta,22.69,344};
                for(int j=1;j<=9;j++){
                    const double f=j/9.;
                    Pt q{x+delta+side*408*f,22.69-4.*10.44*f*(1-f),344};
                    shaft(Axes{},iron,p,q,.093);p=q;
                }
            }
        }
    }
    void relief(const Axes& a,int cap,double width,double height,double depth){
        auto rooftop=a.shift({.267*width,height*1.004,0});
        barrel(rooftop,gunmetal,-1.62,1.668,13.761,9.325,.142,.91,.891);
        box(rooftop,cap,{0,1.916,0},{11.91,.776,8.376});
        for(double s:{-1.,1.}){
            auto u=rooftop.shift({3.009*s,2.25,0});
            drum(u,gunmetal,.38,1.51,2.266,2.266);
            drum(u,vent,1.147,.17,2.093,2.093);stamp(lunar::ventilator);
        }
        const auto back=a.shift({0,0,-.5*depth}).yaw(.5*tau);
        for(int k=0;k<5;++k){
            auto door=back.shift({(k-2.)*width*.172,0,.98});
            barrel(door,gunmetal,.418,height*.821,width*.158,3.871,.097,.94,.691);
            box(door,vent,{0,height*.421,1.82},{width*.116,height*.477,.478});stamp(lunar::ventilator);
            box(door,bronze,{0,height*.751,1.194},{width*.148,.667,.793});
            box(door,warm,{0,height*.691,1.638},{width*.087,.161,.294});
        }
    }
    void hangar(const Axes& a,const civic::Area& b,unsigned i,int plan){
        double w=b.width,d=b.depth,h=b.height;
        const int cap=plan==5?saffron:plan==6?patina:plan==3?brick:enameled;
        barrel(a,iron,-1.36,2.4,w+2.35,d+2.463,.13,.98,.989);
        auto bay=a.shift({0,h*.414,0});
        skin(bay,tiles,{{-.49*d,0,.0,w*.472,h*.453,.13},
                        {-.443*d,0,.342,w*.49,h*.471,.28},
                        {.425*d,0,.342,w*.49,h*.471,.28},
                        {.499*d,0,.042,w*.473,h*.407,.11}});
        int n=int(w/7.8);
        for(int k=0;k<=n;k++){
            double x=(k/double(n)-.5)*w*.894;
            box(a,iron,{x,.368*h,0},{.537,.717*h,d+1.41});
            box(a,enameled,{x,.865*h,0},{.723,.794,d*.839});
        }
        barrel(a,gunmetal,h*.829,h*.994,w*.785,d*.45,.156,.98,.74);
        box(a,meeting,{0,h+.005,0},{w*.685,.284,d*.329});
        for(int j:{-1,1}){
            const auto v=a.shift({w*.251*j,0,d*.5});
            box(v,gunmetal,{0,h*.409,.717},{w*.353,h*.778,1.731});
            box(v,tiles,{0,h*.32,1.523},{w*.332,h*.59,.373});
            box(v,skylight,{0,h*.689,1.577},{w*.326,h*.114,.535});
            box(v,cap,{0,h*.585,1.77},{w*.334,.759,.416});
            for(int k=0;k<8;++k){
                double y=h*(.063+.06*k);
                box(v,iron,{0,y,1.721},{w*.331,.084,.173});
            }
            for(double s:{-1.,1.})box(v,warm,{s*w*.169,h*.346,1.834},{.223,h*.451,.107});
        }
        auto lobby=a.shift({0,0,d*.5});
        box(lobby,basalt,{0,h*.396,.489},{w*.121,h*.819,1.032});
        box(lobby,cap,{0,5.296,1.078},{w*.133,.444,2.01});
        Legend use=plan==3?(i%2?cutter:forge):plan==4?polarLab:plan==5?airPort:plan==6?freight:storage;
        lock(lobby.shift({0,0,1.947}),cap,use,true);
        sign(lobby,use,{0,h*.741,1.191},w*.105,1.09);
        for(double s:{-1.,1.}){
            auto tool=a.shift({s*w*.49,0,0});
            for(int j=0;j<4;j++){
                double z=d*(j*.225-.35);
                box(tool,gunmetal,{0,.386*h,z},{1.497,.78*h,1.34});
                box(tool,bronze,{0,.399*h,z},{1.864,h*.063,1.792});
            }
        }
        relief(a,cap,w,h,d);
        if(plan==5){
            auto tower=a.shift({8.,h*.948,-1.});
            barrel(tower,enameled,0.,26.,7.574,8.1,.244,.748,.731);
            barrel(tower,iron,25.,30.,8.318,9.,.16,2.151,1.64);
            barrel(tower,vertical,29.514,34.8,17.832,14.4,.22,1.234,1.226);
            barrel(tower,saffron,34.58,35.6,22.58,18.336,.22);
            barrel(tower,enameled,35.5,37.24,21.609,17.681,.32,.747,.82);
            for(double s:{-1.,1.}){
                shaft(tower,iron,{6.*s,36.,0},{6.*s,49.,0},.17);
                shaft(tower,stop,{6.*s,48.,0},{6.*s,49.,0},.302);
            }
        }
    }
    void pad(Pt center,int index){
        Axes a{center};
        drum(a,iron,-.553,1.083,45.6,45.6);
        drum(a,gunmetal,-.127,.334,42.7,42.7);
        drum(a,tarmac,.086,.164,32.,32.);
        for(int j=0;j<32;j++){
            auto arc=a.yaw(j*tau/32);
            box(arc,j%8?tiles:saffron,{0,.084,37.81},{6.623,.094,.72});
            box(arc,iron,{0,.173,42.04},{.62,.581,.49});
            box(arc,j%4?cool:stop,{0,.513,42.04},{.497,.176,.362});
            if(j%4==0)box(arc,enameled,{0,.181,27.184},{1.42,.113,8.367});
        }
        auto gantry=a.shift({-39,0,-12});
        for(double x:{-1.,1.}){
            box(gantry,iron,{x*3.1,23.5,0},{.734,48.841,4.27});
            box(gantry,saffron,{x*3.1,39.,0},{1.032,5.781,4.278});
            for(double z:{-1.,1.})for(int j=0;j<9;j++){
                const double y=j*5.2;
                beam(gantry,tiles,{-x*2.997,y,2.296*z},{x*2.997,y+5.199,2.296*z},.238,.197);
            }
        }
        box(gantry,gunmetal,{0,47.41,0},{10.693,1.786,9.037});
        box(gantry,stop,{0,49.071,0},{.476,2.296,.476});
        for(double y:{8.61,18.122,27.136,36.874}){
            box(gantry,iron,{0,y,0},{10.157,.914,6.851});
            shaft(gantry,bronze,{4.48,y+.17,1.131},{12.163,y+2.537,5.312},.38);
            box(gantry,tiles,{12.16,y+2.69,5.326},{2.54,1.52,1.995});
        }
        // Low retaining berm followed by sacrificial segmented blast tiles.
        for(int i=-5;i<=5;i++){
            const double yaw=i*.216;
            auto edge=a.yaw(yaw).shift({0,0,63.});
            barrel(edge,moss,-1.66,9.483,15.2,24.47,.038,.86,.216);
            box(edge.shift({0,4.27,-7.11}).pitch(.748),gunmetal,{0,0,0},{12.341,.42,13.16});
            box(edge,tiles,{0,9.383,0},{13.243,.469,6.364});
        }
        fuel(a,index);
        auto gate=a.shift({0,0,67.1});sign(gate,Legend(gate01+index),{0,7.88,0},8.3,1.29);
    }
    void mine(){
        for(int j=0;j<2;j++){
            Axes a{{-1275.+224*j,0,-139}};
            barrel(a,moss,-.92,4.381,97.,94.,.331,.77,.71);
            drum(a,gunmetal,4.379,2.239,32.8,32.8);
            drum(a,iron,6.73,3.407,29.092,29.092);
            drum(a,bronze,8.37,1.468,25.987,25.987);
            drum(a,buried,8.512,1.381,23.711,23.711);
            for(double s:{-1.,1.}){
                for(double z:{-1.,1.}){
                    Pt p{s*21.57,6.,z*14.19},q{s*7.978,68.043,z*7.652};
                    beam(a,iron,p,q,2.143,1.618);
                    for(int i=0;i<6;i++){
                        Pt a0=p+(q-p)*(i/6.),a1=p+(q-p)*((i+1)/6.);
                        beam(a,i%2?brick:bronze,a0,{-a1.x,a1.y,a1.z},.536,.548);
                        beam(a,enameled,a0,{a1.x,a1.y,-a1.z},.53,.61);
                    }
                }
            }
            for(int i=0;i<4;i++){
                double y=17.+i*15.3;
                double r=22.-i*3.33;
                for(double s:{-1.,1.}){
                    box(a,iron,{0,y,10.329*s},{r*2,.622,6.142});
                    box(a,iron,{(r-1.837)*s,y,0},{3.674,.622,14.518});
                }
                box(a,saffron,{0,y+.151,13.52},{r*2,.846,.547});
            }
            box(a,tiles,{0,67.74,0},{24.381,4.211,22.941});
            box(a,brick,{0,70.071,0},{26.233,.646,23.4});
            sign(a,j?drillB:drillA,{0,67.38,11.629},16.6,2.81);
            shaft(a,iron,{0,9.,0},{0,66.,0},2.91);
            for(int k=0;k<6;k++){
                auto u=a.yaw(k*tau/6);
                shaft(u,bronze,{0,8.6,13.},{0,66.,4.38},.319);
                box(u,saffron,{0,10.33,21.741},{9.311,2.654,2.18});
            }
            auto conveyor=a.yaw(j?-.433:0.).shift({0,0,44.}).pitch(-.086);
            box(conveyor,gunmetal,{0,11.57,23.},{6.12,1.34,81.934});
            for(double s:{-1.,1.}){
                box(conveyor,saffron,{s*3.12,12.43,23.},{.261,2.1,82.31});
                for(int k=0;k<6;k++){
                    double z=-4.+k*13.;
                    box(conveyor,iron,{s*3.,3.583,z},{.787,17.101,.714});
                    if(k<5){
                        beam(conveyor,iron,{s*3.,2.71,z},{s*3.,10.17,z+13},.251,.281);
                        beam(conveyor,enameled,{s*3.,10.17,z},{s*3.,2.71,z+13},.264,.293);
                    }
                }
                shaft(conveyor,iron,{s*3.54,10.464,-13.1},{s*3.54,10.464,63.},.316);
                shaft(conveyor,bronze,{s*3.64,9.451,-13.1},{s*3.64,9.451,63.},.179);
            }
        }
        for(int i=0;i<5;i++){
            Axes tank{{-906.+i*53.,0,-163}};
            barrel(tank,gunmetal,-1.,4.4,34.,32.,.31,.84,.83);
            const double h=39.+(i%3)*7;
            drum(tank,enameled,4.4+h*.5,h,11.437,11.437);
            oval(tank,tiles,{0,4.4+h,0},{22.87,14.462,22.87});
            for(double y:{7.06,9.421,4.1+h})
                drum(tank,i%2?saffron:patina,y,1.944,11.632,11.632);
            for(int s:{-1,1}){
                shaft(tank,iron,{s*8.01,2.11,9.684},{s*8.01,h+4.384,9.684},.512);
                shaft(tank,bronze,{s*8.01,4.11,9.684},{s*8.01,4.11,110.},.414);
                shaft(tank,iron,{s*8.01,4.11,110.},{s*8.01,0,110.},.439);
                box(tank,gunmetal,{s*8.01,.72,110.},{3.941,1.848,4.511});
                for(auto z:{20.,39.,58.,77.,96.}){
                    shaft(tank,iron,{s*8.01,-.694,z},{s*8.01,4.329,z},.241);
                    box(tank,iron,{s*8.01,4.11,z},{1.37,1.28,.197});
                }
                for(int k=0;k<7;k++){
                    double y=4.+(h-1)*k/7.;
                    box(tank,gunmetal,{s*11.737,y,0},{.814,.457,5.981});
                    beam(tank,iron,{s*11.984,y,2.7},{s*11.984,y+(h-1)/7.,-2.7},.24,.19);
                    shaft(tank,bronze,{s*12.049,y,2.893},{s*12.049,y+(h-1)/7.,2.893},.349);
                }
            }
        }
    }
    void power(){
        auto N=colonies::lotLocal(2,Pt{-.82,.34,-.085}.unit());
        for(int row=0;row<5;row++)for(int col=0;col<39;col++){
            double x=(col-19)*68.,z=394.+row*67.;
            if((std::abs(std::abs(x)-532)<83&&row<2)||std::abs(x)<54)continue;
            Axes a=Axes::from({x,10.217,z},N,alongY);
            shaft(a,iron,{0,0,-.54},Pt{-11.*a.x.y,-11.*a.y.y,-11.*a.z.y},.61);
            box(a,gunmetal,{0,0,0},{38.916,17.994,.79});
            for(double side:{-1.,1.}){
                box(a,meeting,{side*9.711,0,.448},{19.039,17.776,.237});
                box(a,iron,{side*19.479,0,0},{.179,18.264,1.117});
            }
            for(int j=-2;j<=2;j++){
                box(a,limestone,{j*7.91,0,.546},{.086,17.981,.163});
                beam(a,iron,{0,-1.,-1.6},{j*7.623,6.,-.684},.197,.288);
            }
        }
    }
};
inline void Ravel::build(){
    parts.reserve(22000);
    identity=1041;
    for(const auto& l:R::lanes){
        Pt p=metres(R::stops[l.from].p),q=metres(R::stops[l.to].p);
        if(l.modes==civic::Rail)rail(p,q);
        if(l.modes==civic::Motor)road(p,q,l.width,true);
        if(l.modes==civic::Walk){
            if((R::stops[l.from].modes&civic::Rail)||(R::stops[l.to].modes&civic::Rail))continue;
            if(std::abs(p.y-q.y)>2&&std::abs(p.y-11.86)<.1)continue;
            if(std::abs(p.y-q.y)>2&&std::abs(q.y-11.86)<.1)continue;
            road(p,q,l.width,false);
        }
    }
    for(int k=0;k<int(std::size(R::platforms));k++)platform(metres(R::stops[R::platforms[k]].p),k);
    identity=1045;vacuum();
    Plant works;works.identity=1047;
    for(unsigned i=0;i<std::size(R::areas);i++){
        const auto& b=R::areas[i];const auto& m=R::buildings[i];
        Axes a=districtAxes(metres(b.centre),m.yaw);
        identity=works.identity=1100+i;
        if(m.layout==1)residence(a,b,i);
        else if(m.layout==2)refuge(a,b,b.district);
        else works.hangar(a,b,i,m.layout);
    }
    works.identity=1099;
    for(int i=0;i<3;i++)works.pad(metres(R::stops[R::pads[i]].p)-alongY*2.01,i);
    works.mine();works.power();works.fieldKit();
    parts.insert(parts.end(),works.parts.begin(),works.parts.end());
}
}
