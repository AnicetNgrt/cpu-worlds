#pragma once
#include "habitat-boardwalk.hpp"
// Datum is the calm geoid. X increases along the jetty and Z points out
// to the fairway. Every berth and threshold comes from the street graph.
namespace peri::metropolis {
namespace port=civic::haven;
inline Pt shore(Key i){return metres(port::stops[i].p);}
namespace ship {
// The short-sea shuttle is double ended. Deck 2 crosses the bridge at
// +6.20 m on both bows. Loading vehicles use a separate lower ramp.
inline void ferry(Corpus& g,const Axes& a,double range,double t,double speed){
    constexpr double w=10.6;
    auto span=[&](int mat,double y,double high,double length,double width,double end){
        g.skin(a,mat,{
            {-.5*length,0,y,end,.5*high,.25},
            {-.5*length+10,0,y,width,.5*high,.097},
            {.5*length-10,0,y,width,.5*high,.097},
            {.5*length,0,y,end,.5*high,.25}});
    };
    span(gunmetal,-1.47,5.32,93.94,10.36,5.96);
    span(brick,.72,.69,94.,10.4,6.12);
    span(enameled,3.271,4.59,93.7,10.21,6.03);
    for(int deck=0;deck<3;deck++){
        const double y=5.86+deck*3.431,b=deck==0?93.83:deck==1?85.7:82.1;
        span(iron,y-.146,.303,b,w-.23*deck,6.33);
        span(enameled,y+.148,.374,b+.24,w-.26*deck,6.41);
        if(deck==2)break;
        span(enameled,y+1.714,3.243,77.1-1.42*deck,w-1.48-.32*deck,7.37);
        span(waterglass,y+1.956,1.719,77.41-1.42*deck,w-1.412-.32*deck,7.47);
    }
    for(double s:{-1.,1.}){
        const auto side=s<0?a.yaw(tau*.5):a;
        g.box(side,brick,{0,10.46,-5.46},{4.24,10.84,5.88});
        g.box(side,iron,{0,16.18,-5.46},{4.43,.93,6.21});
        for(double x:{-1.,1.})g.drum(side.shift({x,0,-5.46}),vent,17.64,2.4,.78,.9);
        g.chamfer(side.shift({0,0,29}),enameled,12.85,15.46,12.68,6.83,.18,1.26,1.);
        g.chamfer(side.shift({0,0,29}),waterglass,15.46,17.51,16.,6.87,.21,1.03,1.16);
        g.box(side,enameled,{0,17.71,29},{16.34,.436,8.13});
        g.shaft(side,iron,{0,17.8,29},{0,24.3,29},.18);
        g.shaft(side,enameled,{-2.68,21.31,29},{2.68,21.31,29},.149);
        g.oval(side,warm,{0,24.23,29},{.39,.24,.39});
        g.box(side,waterglass,{0,3.64,43.13},{9.62,2.32,2.08});
        if(range<900){
            g.box(side,patina,{0,17.956,29},{16.43,.198,8.24});
            g.box(side,enameled,{0,17.999,29},{2.07,.371,4.06});
            g.drum(side.shift({0,0,30.77}),iron,18.417,.79,.42,.42);
            g.box(side,enameled,{0,18.82,30.77},{4.682,.283,.423});
            for(double sign:{-1.,1.}){
                g.oval(side,enameled,{sign*5.77,18.427,27.13},{1.63,1.52,1.63});
                g.shaft(side,enameled,{sign*7.121,17.62,31.23},{sign*7.512,21.35,31.6},.058);
                g.shaft(side,iron,{sign*6.92,17.7,30.25},{sign*.2,23.41,29.3},.027);
                g.box(side,iron,{sign*4.238,19.1,31.1},{.213,2.37,.277});
                g.box(side,sign>0?stop:cool,{sign*4.238,20.291,31.1},{.284,.268,.322});
                g.box(side,patina,{sign*5.476,12.341,40.887},{4.78,.41,.511});
            }
            g.box(side,patina,{0,12.317,40.917},{11.91,.427,.52});
            g.box(side,enameled,{0,11.38,38.84},{14.62,.212,3.12});
            g.box(side,warm,{0,8.57,39.53},{6.444,.052,.129});
            g.box(side,bronze,{0,10.378,38.08},{14.77,.221,.481});
            g.sign(side,pelagos,{0,14.61,32.899},6.32,1.01);
            for(int j=-7;j<=7;++j){
                const double z=j*3.871;
                for(int d=0;d<2;++d)
                    g.box(side,enameled,{w-1.4-d*.32,7.802+3.43*d,z},{.144,2.61,.251});
                g.box(side,iron,{w-.391,3.6,z},{.219,1.19,2.37});
                g.box(side,enameled,{w-.21,7.711,z},{.164,3.49,.18});
            }
            for(int i=-2;i<=2;++i){
                g.box(side,limestone,{i*3.12,16.48,33.01},{.231,2.02,.16});
                g.box(side,enameled,{i*3.08,7.51,40.93},{.214,3.31,.27});
            }
            for(double x:{-5.62,5.62})g.shaft(side,gunmetal,{x,5.72,44.1},{x,8.98,44.1},.147);
            g.sign(side,ramp,{0,8.991,42.96},4.75,.846);
            auto life=side.shift({8.23,13.07,-17.});
            g.oval(life,saffron,{0,.854,0},{2.94,2.11,9.12});
            g.box(life,enameled,{0,.761,0},{3.08,.291,8.41});
            for(double z:{-2.,2.})g.box(life,iron,{0,1.752,z},{2.12,.241,.15});
        }
        if(range<238.){
            for(double y:{6.19,9.632}){
                g.boardwalk(side.shift({w-.36,y,0.}).yaw(tau*.25),36,1.759);
                for(double k:{-1.,1.})g.boardwalk(side.shift({k*4.74,y,41.115}),4,.691);
            }
            g.box(side,gunmetal,{0,7.487,38.882},{5.184,2.54,.63});
            for(double sign:{-1.,1.}){
                const auto port=side.shift({sign*2.589,6.17,39.311});
                g.box(port,enameled,{0,1.236,0},{.471,2.612,.512});
                g.box(port,warm,{-sign*.217,1.207,.336},{.026,2.36,.064});
                auto lock=port.shift({sign*1.466,0,.491});
                g.hatch(lock,entry,true);
                g.shaft(port,iron,{0,.062,.36},{0,.062,6.32},.031);
                g.box(port,saffron,{0,.038,4.117},{.213,.042,6.26});
                g.box(port,enameled,{-sign*1.44,.227,4.61},{.89,.349,1.86});
                g.box(port,gunmetal,{-sign*1.44,.416,4.612},{.938,.049,1.84});
            }
            for(int k=-3;k<=3;k++){
                double x=k*1.987;
                g.box(side,iron,{x,10.743,40.715},{.142,1.507,.177});
                g.box(side,enameled,{x,13.114,40.647},{.14,.391,.418});
            }
            for(int q=0;q<7;q++)
                g.box(side,iron,{0,6.2,46.111-q*.134},{8.5,.013,.041});
        }
    }
}
inline void freight(Corpus& g,const Axes& a,int id){
    static constexpr int color[]={brick,enameled,patina,vertical,brick,iron,saffron,patina,bronze,rust};
    g.box(a,color[id%std::size(color)],{0,1.296,0},{12.192,2.592,2.438});
    // A negative discriminator reserved for box corrugation, never lofts.
    g.parts.back().origin=-32001;
}
inline void foreground(Corpus& g,Pt eye,double time);
}
struct Waterfront:Strand {
    void hillside(Key i){
        const auto& q=port::areas[i];
        const auto& d=port::details[i];
        auto a=Axes{metres(q.centre)}.yaw(d.face<0?tau*.5:0.);
        double w=q.width,b=q.depth,h=q.height;
        int n=d.style;
        identity=21+seed(i,34)%431;
        if(q.use==Use::Quay)return;
        if(q.use==Use::Garden){
            // A recessed square. Stone beds bound the planted court.
            box(a,footway,{0,-1.57,0},{w,3.24,b});
            box(a,moss,{0,.154,-.6},{w-3.1,.38,b-4.9});
            for(double side:{-1.,1.}){
                box(a,limestone,{side*(w*.5-1.36),.301,-1.04},{.483,.751,b-2.27});
                for(int j=0;j<4;j++){
                    auto top=a.shift({side*(w*.43-1.86),0,(j-1.5)*5.21});
                    double high=3.12+seed(i,j)%10*.37;
                    drum(top,rust,high*.42,high,.19,.19);
                    oval(top,moss,{0,high,0},{3.57,5.76,3.84});
                }
            }
            return;
        }
        if(q.district==8){
            box(a,limestone,{0,1.1,0},{w-.78,2.2,b-1.42});
            box(a,waterglass,{0,.5*h,0},{w-.416,h-.34,b-1.61});
            for(int j=-4;j<=4;j++){
                double x=w*j/8.31;
                box(a,enameled,{x,.5*h,0},{.736,h,b-1.514});
                box(a,patina,{x,.09+h,0},{1.4,.732,b+.63});
            }
            for(double s:{-1.,1.})box(a,bronze,{0,.704*h,s*b*.5},{w,.479,.586});
            for(double y:{.051*h,h-.57}){
                box(a,limestone,{0,y,0},{w+.238,1.02,b-1.431});
            }
            box(a,skylight,{0,h+.155,0},{w-1.1,.693,b-1.31});
            return;
        }
        if(w<6.){
            box(a,iron,{0,.5*h,0},{w,h,b});
            box(a,vent,{0,2.17,0},{w+.09,1.713,b+.13});
            box(a,saffron,{0,h-.232,0},{w+.41,.414,b+.48});
            return;
        }
        box(a,basalt,{0,-1.21,0},{w,3.61,b});
        if(q.district==0){
            int m=n%3?brick:limestone;
            box(a,m,{0,h*.45,0},{w,.91*h,b});
            for(int j=-2;j<=2;j++){
                double x=w*j/5;
                box(a,vent,{x,3.54,.5*b},{7.12,6.54,.274});
                box(a,iron,{x,7.04,.5*b},{8.32,.42,1.4});
                auto roof=a.shift({x,0,0});
                chamfer(roof,roofMat(n+j),.898*h,1.104*h,w*.199,b+.69,.01,.17,.994,4.8,0);
                box(roof,waterglass,{4.71,h,0},{1.473,2.33,b+.071});
            }
            box(a,waterglass,{0,h*.742,0},{w+.264,1.689,b+.231});
            for(double k:{-1.,1.})box(a,iron,{k*.46*w,h*.5,0},{1.21,h,b+.892});
            return;
        }
        bool hiRise=h>39.,dwelling=q.use==Use::Home||q.use==Use::Hotel;
        int trim=n%6==1?patina:n%4==0?bronze:n%6==0?brick:limestone;
        box(a,galleria,{0,2.363,0},{w-.3,4.72,b-.18});
        box(a,trim,{0,4.43,0},{w+.238,.543,b+.39});
        for(double s:{-1.,1.})box(a,trim,{s*(.5*w-.632),2.174,0},{1.27,4.39,b+.03});
        if(hiRise){
            // Interlocking stepped towers align their terraces to whole
            // levels. A glazed set-back crown frames the wind lantern.
            const double level=(h-4.7)/(d.floors-1),side=(n%2)?1.:-1.;
            double top=4.7;
            for(int j=0;j<3;j++){
                double y=j==2?h:4.7+level*std::round((j?.8:.41)*(d.floors-1));
                auto floors=a.shift({side*.042*w*j,0,0});
                double wx=w*(1-.108*j),bz=b*(1-.126*j);
                chamfer(floors,n%3?office:lounge,top,y,wx,bz,.21,.952,.977);
                chamfer(floors,j?limestone:bronze,y-.534,y+.42,wx+.582,bz+.319,.21);
                for(double s:{-1.,1.}){
                    strut(floors,trim,{s*(wx*.397),top,bz*.5},{s*(wx*.311),y,bz*.497},.87,1.26);
                    strut(floors,enameled,{s*(wx*.397),top,-bz*.5},{s*(wx*.313),y,-bz*.497},.72,.91);
                }
                top=y;
            }
            box(a,vertical,{-side*.338*w,.5*h,-1.41},{.089*w,h+1.04,b*.52});
            chamfer(a,patina,h,h+5.73,w*.391,b*.49,.29,.45,.82);
            if(n%2){
                shaft(a,iron,{0,h,1.03},{0,h+25.37,1.03},.38);
                oval(a,stop,{0,h+25.371,1.03},{.51,.44,.51});
            }
            return;
        }
        box(a,dwelling?residence:n%2?office:lounge,{0,(h+4.71)*.5,0},{w-.43,h-4.71,b-.314});
        for(double side:{-1.,1.}){
            double x=(w*.5-(n%3==0?1.95:.86))*side;
            box(a,trim,{x,(h+4.71)*.5,0},{n%3==0?3.9:1.72,h-4.69,b+.112});
        }
        box(a,limestone,{0,h-.251,0},{w+.29,.522,b+.564});
        if(n%7<4){
            // A folded ridge gives each row-house a distinct street profile.
            int m=roofMat(n);
            double rise=n%2?3.91:2.63;
            for(double s:{-1.,1.}){
                strut(a,m,{0,h,s*(b*.5+.514)},{0,h+rise,0},.287,w+.436);
                parts.back().origin=-32002;
            }
            chamfer(a,trim,h,h+rise-.19,w-.58,b-.27,.01,.998,.02);
            box(a,limestone,{.28*w,h+rise-.61,-.22*b},{.917,3.527,1.24});
            box(a,bronze,{.28*w,h+rise+1.14,-.22*b},{1.218,.277,1.49});
        }else{
            box(a,roof,{0,h+.039,0},{w-.591,.13,b-.45});
            box(a,patina,{-.165*w,h+1.183,-.176*b},{.39*w,2.434,.411*b});
            box(a,vent,{.251*w,h+.791,-.121*b},{4.03,1.58,5.44});
        }
    }
    static int roofMat(int n){return n%5==1?patina:n%3==0?rust:brick;}
    void roadway(){
        // A 6.6% approach climbs out of the bay. Cut and fill are continuous
        // through junctions and terminate against the original bed.
        const Axes a{{-192,6.20,34.5}};
        auto incline=a.pitch(std::atan(.066));
        constexpr double depth=773.5;
        box(incline,footway,{0,-25,-depth*.5},{1748.,50,depth});
        box(a,footway,{0,-21.,63.745},{1748,42,127.51});
        box(a,paving,{-480.,-20.,132.},{770.,40.,15.});
        for(auto& q:port::roads){
            Pt p=shore(q.a),r=shore(q.b);
            Pt direction=r-p;
            auto draw=[&](Pt u,Pt v){
                Pt f=v-u;
                auto road=Axes::from((u+v)*.5,f,alongY);
                if(std::abs(f.z)<.001&&v.z<34.5){
                    // Across the shelf, roll the cross-section with grade.
                    road=road.roll((f.x>0?1.:-1.)*std::atan(.066));
                }
                box(road,highway,{0,-.489,0},{q.w+1.94,1.,f.size()+.333});
            };
            if((p.z-34.5)*(r.z-34.5)<0){
                auto m=p+direction*((34.5-p.z)/direction.z);
                m.y=6.2;
                draw(p,m);draw(m,r);
            }else draw(p,r);
        }
        // Curbs, cast-iron bollards and rubber fenders act as scale cues.
        for(int j=0;j<147;j++){
            const double x=11.721*j-1049,z=x< -288?174.:162.;
            const Axes edge{{x,6.2,z}};
            if(std::abs(std::abs(x)-102)<15||(x>372&&x<616))continue;
            box(edge,limestone,{0,-.53,0},{11.712,1.08,.72});
            box(edge,iron,{0,-3.96,-.214},{1.04,7.931,1.09});
            box(edge,gunmetal,{0,-4.99,.508},{1.761,5.871,.73});
            if(x< -291){
                drum(edge,bronze,.371,.782,.373,.373);
                drum(edge,iron,.737,.172,.51,.51);
            }else{
                box(edge,basalt,{0,.548,-.17},{11.69,.097,.128});
                for(int k=-2;k<=2;k++)box(edge,bronze,{k*2.351,.55,-.17},{.17,1.162,.166});
                shaft(edge,bronze,{-5.88,1.121,-.17},{5.84,1.121,-.17},.062);
            }
        }
        tracks();
    }
    void tracks(){
        for(auto& q:port::tracks){
            auto a=Axes{shore(q.u)}.yaw(tau*.25);
            box(a,track,{0,-1.314,48.},{7.4,1.427,96.32});
            for(double s:{-3.63,3.63})box(a,limestone,{s,-1.27,48.},{.41,1.73,96.32});
            for(double x:{18.,48.,78.}){
                box(a,limestone,{0,-8.6,x},{1.84,14.18,1.44});
                for(double s:{-1.,1.})strut(a,enameled,{s*.54,-6.14,x},{s*3.25,-2.,x},.961,1.1);
                box(a,bronze,{0,-6.13,x},{1.996,.45,1.64});
            }
        }
        for(const auto& q:port::platforms){
            const auto upper=shore(q.high),lower=shore(q.low);
            auto deck=Axes{shore(q.rail)};
            double travel=upper.y-lower.y;
            // Keep the 2.4 m well clear where it meets the upper landing.
            box(deck,footway,{0,-.39,-4.831},{36,.78,3.502});
            for(double side:{-1.,1.}){
                box(deck,footway,{side*9.72,-.39,-8.25},{16.83,.78,3.5});
                box(deck,iron,{side*10.4,-1.051,-7.11},{15.87,.641,5.91});
                box(deck,bronze,{side*10.4,.986,-9.873},{15.9,.096,.166});
                for(double x:{5.61,13.68})
                    waiting(deck,side*x,-9.327,6.311,1,iron,tramway);
            }
            box(deck,iron,{0,-1.18,-4.31},{36,.81,2.38});
            box(deck,bronze,{0,-.183,-3.083},{36,.338,.073});
            const Axes car{lower};
            for(double side:{-1.,1.}){
                box(car,iron,{side*1.391,.5*travel+1.77,0},{.227,travel+3.51,2.791});
                box(car,waterglass,{side*1.557,.5*travel,0},{.162,travel+1.61,2.861});
            }
            box(car,enameled,{0,travel+3.441,0},{3.74,.412,3.22});
            sign(car.yaw(tau*.5),lift,{0,2.839,1.298},2.84,.456);
        }
    }
    void slips(){
        for(double x:port::boarding){
            const Axes gate{{x,6.2,162}};
            box(gate,footway,{0,-.782,31.},{25,1.564,62});
            box(gate,iron,{0,-1.91,31.},{23.41,.701,61});
            for(double side:{-1.,1.}){
                const auto edge=gate.shift({side*10.14,0,0});
                for(int j=0;j<=5;j++){
                    double z=j*11.+3.;
                    shaft(edge,basalt,{0,-47,z},{0,-1,z},1.42);
                    shaft(edge,bronze,{0,-2.61,z},{0,-2.21,z},1.684);
                    box(edge,enameled,{0,3.463,z},{.57,6.91,.598});
                    strut(edge,iron,{0,4.11,z},{-side*3.11,7.54,z},.21,.22);
                    strut(edge,limestone,{0,7.,z},{-side*10.22,8.35,z},.418,.346);
                }
                boardwalk(gate.shift({side*12.23,0,31.}).yaw(tau*.25),30,2.034);
                strut(gate,skylight,{side*10.958,7.391,31},{0,8.76,31},.293,62.2);
                for(double z:{47.,53.})box(edge,gunmetal,{0,-5.356,z},{1.47,10.81,1.293});
                for(double z:{15.,31.,45.})bench(edge.shift({-side*1.24,0,z}).yaw(-side*tau*.25));
                box(gate,saffron,{side*3.21,.005,31},{.122,.016,61.999});
            }
            sign(gate,x<0?gate01:gate02,{0,5.173,.47},6.37,1.024);
            sign(gate.yaw(tau*.5),departures,{0,5.213,.17},6.83,1.117);
            for(double s:{-1.,1.})shaft(gate,iron,{s*2.93,5.51,0},{s*2.93,8.23,0},.072);
        }
        for(auto& q:port::vertiports){
            auto a=Axes{{q[0],q[1],q[2]}};
            box(a,paving,{0,-1.392,-7.5},{78,2.784,78});
            for(double s:{-1.,1.}){
                box(a,limestone,{s*30.,-25,0},{6,50,59});
                box(a,iron,{s*31.,-3,0},{4,4,62});
            }
            drum(a,tarmac,.015,.03,24,24);
            for(int j=0;j<20;j++){
                double x=25.3*std::cos(j*tau/20),z=25.3*std::sin(j*tau/20);
                box(a,(j%5)?cool:warm,{x,.183,z},{.18,.357,.18});
            }
        }
    }
    void pierHall(){
        // Shops occupy a double-loaded seawall with open pier gates
        // every 96 m. Keep both walking lanes at 105.5 and 147.5 m.
        for(int j=-2;j<2;j++){
            const double x=7.67+(j+.5)*96.;
            const Axes row{{x,6.2,118.21}};
            const unsigned id=2471+j;
            for(int i=0;i<5;i++){
                double left=(i-2.5)*11.4,right=left+11.4;
                auto height=[&](int t){
                    return 3.9+5.66*std::pow(std::cos((t+.382*j)*.511),2.0);
                };
                double h=height(i),q=height(i+1);
                int paint=(i+j)%3?waterglass:brick;
                gallery(row,galleria,left,2.035,0,4.101,10.804,right,2.035,0,4.101,10.804,.073,id);
                gallery(row,gunmetal,left,4.11,0,.37,11.147,right,4.11,0,.37,11.147,.082,id);
                gallery(row,paint,left,4.14+h*.5,-.362,h,9.12,
                                  right,4.14+q*.5,-.362,q,9.12,.167,id+i);
                gallery(row,iron,left,4.28+h,-.362,.561,9.263,
                                 right,4.28+q,-.362,.561,9.263,.092,id);
            }
            for(int s:{-1,1}){
                const auto wall=s>0?row:row.yaw(.5*tau);
                // Pressure entry, baggage service and tide gauge.
                hatch(wall.shift({s*7.51,0,5.403}),s>0?market:coffee);
                hatch(wall.shift({s*-21.7,0,5.403}),departures);
                box(wall,gunmetal,{s*14.37,2.74,5.468},{6.246,1.838,.162});
                sign(wall,j<0?gate01:gate02,{s*14.37,2.98,5.559},5.73,.866);
                box(wall,warm,{s*14.37,2.147,5.558},{5.87,.022,.021});
                for(double q:{-7.5,-15.})bench(wall.shift({s*q,0,6.12}));
                // A solid end returns to the seawall. Neither end is
                // a covered walkway. The centre of the ferry gate is open.
                auto tip=row.shift({s*28.88,0,-.879});
                drum(tip,basalt,1.749,3.54,4.281,4.15);
                drum(tip,iron,3.61,.274,4.316,4.27);
                drum(tip,meeting,4.671,1.972,3.741,3.712);
                oval(tip,gunmetal,{0,5.547,0},{7.997,1.913,7.99});
            }
        }
    }
    void cargoShip(int id){
        const auto& d=port::cargo[id];
        feeder(Axes{{d[0],0,d[1]}}.yaw(tau*.25),id);
    }
    void feeder(const Axes& hull,int id){
        const Axes shipBase=hull.yaw(-tau*.25);
        auto plates=[&](int mat,double bottom,double top,double side){
            double h=.5*(top-bottom),m=.5*(top+bottom);
            skin(hull,mat,{
                {-84.99,0,m+.43,9.3,h,.28},{-73.4,0,m,13.4+side,h,.21},
                {-58.4,0,m,13.52+side,h,.21},{48.7,0,m,13.52+side,h,.21},
                {63.5,0,m,12.41+side,h,.18},{76.1,0,m+.68,8.36+side,h,.19},
                {85.,0,m+1.07,1.08+side,h,.29}});
        };
        plates(rust,-9.5,.87,-.47);
        plates(gunmetal,.69,5.87,0.);
        plates(id?patina:brick,2.4,5.37,.043);
        plates(iron,5.57,6.03,.08);
        // Stern superstructure, shielded exhaust, bridge wing and mast.
        auto stern=shipBase.shift({-70.3,6.08,0});
        for(int k=0;k<6;k++){
            double w=14.16-.314*k,b=23.21-1.11*k,y=3.12*k;
            box(stern,enameled,{0,y+1.54,0},{w,3.126,b});
            box(stern,waterglass,{0,y+1.99,0},{w+.093,.923,b+.149});
            box(stern,limestone,{0,y+3.01,0},{w+.699,.215,b+.842});
            for(int j=-2;j<=2;j++)box(stern,enameled,{j*2.412,y+1.856,0},{.372,1.51,b+.271});
        }
        box(stern,enameled,{3.16,19.37,0},{8.92,1.91,26.8});
        chamfer(stern.shift({3.16,0,0}),waterglass,20.31,22.69,8.91,26.34,.138,1.254,1.034);
        box(stern,enameled,{3.16,22.77,0},{11.464,.394,27.87});
        for(int j=-2;j<=2;j++)box(stern,iron,{j*1.71+3.12,21.46,0},{.142,2.33,26.941});
        box(stern,id?brick:patina,{-9.8,11.,0},{5.6,22.,6.97});
        box(stern,iron,{-9.8,21.81,0},{5.82,1.427,7.27});
        for(double z:{-1.71,1.71})drum(stern.shift({-9.83,0,z}),gunmetal,23.21,3.21,1.26,1.41);
        shaft(stern,iron,{3,22,0},{3,30.77,0},.231);
        shaft(stern,enameled,{3,26.33,-4.76},{3,26.33,4.76},.203);
        oval(stern,warm,{3,30.84,0},{.462,.366,.461});
        for(int j=0;j<10;j++){
            double x=(j-4.5)*12.39+3.63;
            box(shipBase,limestone,{x,6.243,0},{12.34,.471,25.04});
            for(int k=0;k<10;k++){
                const double z=(k-4.5)*2.481;
                int layers=1+int(seed(j+id,k)%5);
                if(k<2)layers=std::min(3,layers);
                if(k>7&&j>=4&&j<7)layers=5;
                for(int l=0;l<layers;++l)
                    ship::freight(*this,shipBase.shift({x,6.48+2.608*l,z}),seed(j*11+k,l+id*144));
            }
        }
        auto fore=shipBase.shift({76.4,6.9,0});
        for(double s:{-1.,1.}){
            drum(fore.shift({-2.,0,s*4.}),iron,.684,1.32,1.49,1.49);
            shaft(fore,enameled,{4.7,0,s*1.26},{5.24,8.,0},.167);
        }
        box(fore,enameled,{5.18,7.82,0},{.62,.286,6.53});
        for(double s:{-1.,1.})oval(fore,s>0?cool:stop,{5.18,8.,s*3.12},{.46,.356,.41});
    }
    void hoist(double x){
        const Axes a{{x,6.2,0}};
        for(double s:{-1.,1.}){
            auto tower=a.shift({s*7.31,0,0});
            for(double z:{132.,162.}){
                box(tower,gunmetal,{0,1.48,z},{3.674,2.71,10.36});
                for(double dz:{-3.63,3.63})box(tower,iron,{0,.327,z+dz},{3.761,.748,1.34});
                strut(tower,brick,{0,2.68,z},{-s*3.53,39.6,(z-147)*.58+147},2.71,2.49);
                strut(tower,enameled,{0,2.68,z},{-s*3.53,39.67,(z-147)*.58+147},2.96,.83);
                strut(tower,brick,{-s*.48,9.13,z},{-s*5.31,67.77,151},1.53,1.487);
            }
            strut(tower,brick,{-s*.43,9.34,135.2},{-s*.43,9.34,158.8},1.761,1.812);
            auto bridge=a.shift({s*3.61,0,0});
            for(double y:{39.,43.1})box(bridge,brick,{0,y,169.5},{1.492,1.18,126.});
            for(int k=0;k<21;++k){
                double z=106.5+6*k;
                strut(bridge,brick,{0,k%2?39.:43.,z},{0,k%2?43.:39.,z+6},.493,.49);
            }
            for(double z:{107.,121.,178.,209.,232.}){
                shaft(bridge,iron,{-s*1.612,67.5,151},{0,43.32,z},.161);
            }
            box(bridge,enameled,{0,41.,232.36},{1.55,5.33,.79});
            oval(bridge,stop,{0,43.51,232.29},{.574,.711,.556});
        }
        box(a,brick,{0,67.5,151},{6.451,1.862,3.15});
        box(a,enameled,{0,41.02,114},{12.43,6.17,13.92});
        box(a,iron,{0,40.,115.59},{12.82,1.53,11.44});
        box(a,saffron,{0,39.1,139},{8.747,2.181,6.01});
        box(a,waterglass,{5.286,37.31,161.478},{2.63,3.889,4.28});
        box(a,enameled,{5.286,39.03,161.478},{2.74,.81,4.76});
        oval(a,warm,{0,68.78,151},{.821,.437,.791});
    }
    void jetty(double x){
        const Axes arm{{x,0,0}};
        box(arm,basalt,{0,-27,331},{18,59.3,338});
        box(arm,paving,{0,2.43,331},{17.1,1.04,338});
        box(arm,limestone,{x<0?-8.:8.,3.77,331},{1.75,2.29,338});
        // Interlocking cast blocks, seated on the sloping riprap.
        for(int j=0;j<81;j++){
            double z=165+4.14*j;
            for(double s:{-1.,1.}){
                int r=seed(j,x<0?193:142);
                auto rock=arm.shift({s*(9.+.21*(r%8)),.428+.15*(r%11),z})
                             .yaw(.7*(r%17)).roll(.2*(seed(j,9)%8)-.25);
                chamfer(rock,basalt,-5.3,1.6,6.53,7.36,.34,.79,.69);
                auto unit=rock.shift({1.9,-1.28,-1.6}).pitch(.32);
                box(unit,(r%4)?basalt:iron,{0,0,0},{5.11,2.32,2.09});
            }
        }
        auto beacon=arm.shift({0,0,494});
        drum(beacon,basalt,2.96,2.91,10.96,10.96);
        chamfer(beacon,enameled,4.,23.24,12.61,12.61,.574,.57,.57);
        chamfer(beacon,x<0?brick:patina,13.09,16.91,10.31,10.31,.577,.926,.926);
        drum(beacon,iron,23.27,.889,5.27,5.27);
        drum(beacon,waterglass,25.18,3.32,3.54,3.54);
        drum(beacon,x<0?stop:cool,25.68,.73,3.59,3.59);
        drum(beacon,enameled,27.02,.443,4.07,4.07);
        oval(beacon,patina,{0,27.12,0},{7.42,4.58,7.42});
        shaft(beacon,iron,{0,28.5,0},{0,33.,0},.089);
    }
    void harbor(){
        roadway();
        for(Key k=0;k<std::size(port::areas);k++)hillside(k);
        identity=17;
        slips();
        pierHall();
        promenade();
        for(int i=0;i<2;++i){
            cargoShip(i);
            for(double x:port::cranes[i])hoist(x);
        }
        for(int j=0;j<8;j++){
            const Axes row{{-1008.+j*96.,6.2,81}};
            for(int x=0;x<5;x++)for(int z=-7;z<=7;z++){
                if(z==0||z==1)continue;
                int count=1+seed(j*102+x,z+21)%4;
                for(int k=0;k<count;k++){
                    ship::freight(*this,row.shift({(x-2)*12.784,k*2.614,z*2.757}),
                                  seed(j*780+x*23+z,k));
                }
            }
        }
        jetty(-204.);
        jetty(305.);
    }
};
namespace ship {
// The spreader follows a lifted, translated and lowered cycle, with
// horizontal travel interlocked until it clears the five-high deck loads.
inline void foreground(Corpus& g,Pt eye,double time){
    for(auto& row:port::cranes)for(double x:row){
        double t=std::fmod(time+17300.+3.84*x,84.);
        t=t>42.?84.-t:t;
        auto move=[](double t){
            auto u=std::clamp(t,0.,1.);
            return u*u*(3.-2.*u);
        };
        double z=119.+89.*move((t-13.)/17.);
        double y=6.2+(1.824+26.*move(t/13.)-11.*move((t-30.)/12.));
        const Axes a{{x,y,z}};
        g.box(a,iron,{0,45.17-y,0},{9.2,1.33,6.57});
        g.box(a,saffron,{0,2.996,0},{11.64,.722,2.59});
        freight(g,a,seed(int(x+2000)));
        for(double l:{-1.,1.})for(double k:{-1.,1.})
            g.shaft(a,gunmetal,{l*5.261,3.21,k*.97},{l*3.88,45.06-y,k*.97},.051);
    }
    for(Key i=0;i<std::size(port::areas);i++){
        auto& q=port::areas[i];
        if(q.use==Use::Quay||q.use==Use::Garden)continue;
        const Pt v=metres(q.centre);
        if((v-eye).size()>164.)continue;
        int direction=port::details[i].face;
        auto face=Axes{v}.yaw((q.district==8||direction<0)?tau*.5:0.);
        if(q.district==8)continue;
        if(q.district==0)g.hatch(face.shift({0,0,.5*q.depth-.35}),metropolis::freight,q.width<7.);
    }
}
}
}
