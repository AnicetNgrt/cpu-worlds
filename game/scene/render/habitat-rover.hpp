#pragma once
#include "habitat-complex.hpp"
namespace peri::metropolis::frontier {
// Pressurized survey rovers, spoil carriers and the long-haul shift bus.
// The eight-wheel chassis keeps the seat capsule separate from the deck,
// leaving the exposed trailing arms and wire wheels visible from the street.
struct Rover:Yard {
    void wheels(const Axes& a,double r,double travel,double hz,double reach,int livery){
        const double phase=travel/r;
        for(int k:{-1,1}){
            const auto leg=a.shift({k*hz,r,.0}).yaw(k*tau*.25);
            axial(leg,seal,-.163,.158,r);stamp(lunar::tread);
            if(reach>172.)continue;
            beam(a,bronze,{k*(hz-.34),r+.318,.352},{k*(hz-.103),r,-.08},.11,.087);
            beam(a,iron,{k*(hz-.53),r+.19,-.218},{k*(hz-.1),r,-.067},.135,.099);
            const auto tire=leg.roll(-k*phase);
            axial(tire,visorRim,.146,.168,r*.798);
            axial(tire,iron,.161,.182,r*.703);
            axial(tire,gunmetal,.173,.193,r*.574);
            axial(tire,enameled,.18,.21,r*.318);
            axial(tire,livery,.21,.227,r*.189);
            if(reach>64.)continue;
            for(int j=0;j<8;j++){
                auto spoke=tire.roll(j*tau/8);
                box(spoke,iron,{.411*r,0,.196},{.355*r,.06*r,.031});
                box(spoke,bronze,{.697*r,0,.17},{.09*r,.07*r,.044});
            }
            box(leg,gunmetal,{0,r+.12,-.061},{2.361*r,.128,.462});
            box(leg,livery,{0,r+.159,.165},{1.769*r,.064,.017});
            for(int s:{-1,1}){
                const auto flap=leg.shift({s*r*.991,r,.0}).roll(-s*.486);
                box(flap,iron,{.012*s,-.056,-.092},{.376*r,.117,.4});
            }
        }
    }
    void cab(const Axes& a,double w,double r,double range,int livery,bool heavy){
        // Front collector, pressure instrument chamber, three-piece visor,
        // lock ring and lidar hazard mast. The bumper terminates at z = 0.
        const double height=2*r+.134;
        auto f=a.shift({0,height,-.105});
        skin(f,enameled,{
            {-2.501,0,.564,w*.385,.764,.33},
            {-2.093,0,.569,w*.439,.916,.359},
            {-.704,0,.584,w*.451,.932,.367},
            {-.261,0,.416,w*.416,.677,.318},
            {-.042,0,.254,w*.336,.411,.421}
        });
        skin(f,visor,{
            {-1.874,0,.854,w*.442,.403,.381},
            {-.706,0,.923,w*.461,.528,.269},
            {-.137,0,.74,w*.417,.401,.311},
            {.017,0,.516,w*.353,.187,.326}
        });
        box(f,livery,{0,.17,-1.211},{.917*w,.242,1.673});
        box(f,gunmetal,{0,-.116,-.198},{.779*w,.31,.375});
        if(range>249.)return;
        box(f,livery,{0,-.09,-.074},{.681*w,.114,.146});stamp(lunar::caution);
        box(f,vent,{0,.112,-.084},{.528*w,.188,.161});stamp(lunar::ventilator);
        beam(f,enameled,{0,.303,.027},{0,.641,.057},.066,.067);
        beam(f,enameled,{0,.641,.057},{0,1.171,-.104},.069,.071);
        beam(f,enameled,{0,1.152,-.128},{0,1.462,-.718},.066,.07);
        box(f,gunmetal,{0,1.455,-1.28},{w*.68,.223,1.091});
        box(f,bronze,{0,1.607,-1.293},{w*.522,.17,.978});
        for(int s:{-1,1}){
            double x=s*.367*w;
            beam(f,enameled,{x*.927,.341,.043},{x*.998,.881,-.043},.083,.116);
            beam(f,enameled,{x*.998,.881,-.043},{x*1.095,1.409,-.736},.081,.132);
            beam(f,enameled,{x*.992,.894,-.069},{x*1.191,.887,-.665},.069,.066);
            beam(f,enameled,{x*1.191,.887,-.665},{x*1.194,.82,-1.711},.066,.063);
            box(f,iron,{s*w*.44,.737,-1.796},{.134,1.073,.176});
            box(f,basalt,{x,.051,-.079},{.216,.223,.171});
            auto headlamp=f.shift({x,.069,.006}).pitch(.187);
            box(headlamp,bronze,{0,0,-.041},{.192,.134,.092});
            box(headlamp,worklight,{0,0,.017},{.17,.102,.049});
            box(f,cool,{s*w*.462,.219,-.623},{.031,.066,.213});
            if(range<109.){
                shaft(f,iron,{x*.918,1.119,-1.716},{x*.918,2.01,-1.716},.038);
                box(f,s>0?saffron:stop,{x*.918,2.014,-1.716},{.101,.123,.119});
                auto door=f.shift({s*w*.446,.61,-1.423}).yaw(s*tau*.25);
                box(door,seal,{0,0,.041},{.651,1.142,.092});
                box(door,enameled,{0,0,.084},{.536,.986,.091});
                box(door,visor,{0,.193,.151},{.467,.484,.057});stamp(lunar::visorLens);
                box(door,iron,{.079,-.181,.157},{.19,.056,.071});
            }
        }
        if(range<81.){
            shaft(f,iron,{0,1.437,-.992},{0,1.971,-.992},.057);
            box(f,enameled,{0,1.989,-.992},{.517,.189,.251});
            box(f,visor,{0,1.984,-.866},{.403,.127,.067});
            sign(f,heavy?redRock:groundControl,{0,1.524,-.592},.987,.157);
        }
    }
    void run(const Actor& who,const Axes& a,double range){
        const bool heavy=who.kind==Kind::Freight,bus=who.kind==Kind::Bus;
        const double l=heavy?9.:bus?11.973:4.8,w=heavy?2.45:bus?2.5:2.22;
        const double r=heavy?.577:bus?.5:.414;
        const double hz=w*.5-.211;
        const int livery=heavy?saffron:bus?patina:who.variant%2?brick:patina;
        identity=1413+seed(who.id)%91;
        box(a,iron,{0,r+.128,0},{w*.602,r*.84,l-.491});
        box(a,gunmetal,{0,r*1.783,0},{w*.891,r*.414,l-.238});
        if(range<371.){
            int pairs=heavy?4:bus?5:3;
            double offset=l*.5-r-.25;
            for(int i=0;i<pairs;++i){
                double z=offset*(i*2./(pairs-1)-1.);
                // Distances are local to the lane. Rotation remains stable
                // through a stop, independent of the snapshot cadence.
                double traveled=a.base.dp(a.z);
                wheels(a.shift({0,0,z}),r,traveled,hz,range,livery);
            }
        }else box(a,basalt,{0,r*.58,0},{w*.914,r*.86,l-.381});
        cab(a.shift({0,0,l*.5}),w,r,range,livery,heavy);
        auto bay=a.shift({0,2*r+.081,-1.21});
        double segment=l-2.67;
        if(heavy){
            barrel(bay,iron,-.272,.419,w*.694,segment*.927,.123,1.24,1.05);
            barrel(bay,livery,.338,1.653,w*.829,segment*.969,.073,1.162,1.022);
            box(bay,gunmetal,{0,1.694,0},{w*.945,.154,segment*.963});
            if(who.variant%3){
                barrel(bay,moss,1.71,2.193,w*.868,segment*.891,.19,.38,.594);stamp(lunar::ore);
            }
            if(range<210.)for(double s:{-1.,1.}){
                for(int j=-2;j<=2;j++){
                    double z=j*segment*.198;
                    beam(bay,iron,{s*w*.419,.341,z},{s*w*.489,1.628,z},.091,.131);
                }
                beam(bay,piston,{s*w*.423,.257,1.56},{s*w*.456,1.609,2.91},.131,.186);
            }
        }else{
            const double b=.5*segment,h=bus?1.194:.831;
            skin(bay,enameled,{{-b,0,h*.53,.39*w,.696*h,.34},{-b+.461,0,h*.574,.451*w,.857*h,.36},
                              {b-.179,0,h*.574,.451*w,.857*h,.36},{b+.102,0,h*.436,.399*w,.734*h,.313}});
            box(bay,livery,{0,.418,0},{w*.911,.19,segment-.39});
            box(bay,gunmetal,{0,h*1.437,0},{.537*w,.118,.854*segment});
            box(bay,meeting,{0,h*1.506,0},{.501*w,.109,.829*segment});
            if(range<230.){
                for(int k:{-1,1}){
                    auto side=bay.shift({k*.45*w,0,0}).yaw(k*tau*.25);
                    if(bus)for(int j=-3;j<=3;j++){
                        box(side,seal,{j*1.126,.985,0},{.93,.682,.107});
                        box(side,visor,{j*1.126,.991,.047},{.799,.547,.061});stamp(lunar::visorLens);
                    }else{
                        box(side,iron,{0,.773,.055},{1.165,.711,.098});
                        box(side,vent,{0,.773,.113},{.986,.557,.036});stamp(lunar::ventilator);
                    }
                }
                auto rear=bay.shift({0,.593,-b}).yaw(tau*.5);
                axial(rear,iron,-.131,.062,.519);axial(rear,tiles,.059,.128,.411);
                axial(rear,visor,.113,.171,.172);stamp(lunar::visorLens);
            }
        }
        if(range<261.)for(int s:{-1,1}){
            box(a,iron,{s*w*.359,2*r+.114,-l*.5+.083},{.373,.18,.215});
            box(a,stop,{s*w*.359,2*r+.114,-l*.5-.031},{.254,.111,.063});
        }
    }
};
}
