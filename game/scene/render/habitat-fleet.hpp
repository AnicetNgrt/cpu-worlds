#pragma once
#include "habitat-crew.hpp"
namespace peri::metropolis {
using civic::Kind;
struct Fleet: Crew {
    // All road and rail models use the road surface at the centre of the
    // vehicle as their pivot. A vehicle remains the same length at any LOD.
    void axle(const Axes& a,double offset,double width,double r,double phase,bool train,bool detail){
        for(int k:{-1,1}){
            auto axis=a.shift({k*(width*.5-.105),r,offset}).yaw(k*tau*.25);
            axial(axis,train?iron:seal,-.124,.081,r);
            if(!detail)continue;
            axial(axis,gunmetal,.078,.099,r*.674);
            axial(axis,visorCollar,.093,.122,r*.469);
            axial(axis,seal,.117,.127,r*.18);
            if(!train){
                for(int j=0;j<5;j++){
                    auto spoke=axis.roll(j*tau/5.-phase*k);
                    box(spoke,iron,{0,.385*r,.13},{.072*r,.475*r,.016});
                }
            }
        }
    }
    void stripe(const Axes& a,int mat,double y,double z,double t,double len,double width,double depth=.04){
        for(int k:{-1,1})box(a,mat,{.5*width*k,y,z},{depth,t,len});
    }
    void serviceTruck(const Actor& who,const Axes& a,double r,double t,int livery){
        const bool heavy=who.kind==Kind::Freight,near=r<121;
        const double w=heavy?2.45:1.93,h=heavy?3.11:1.95,l=heavy?9.:4.8;
        const double rim=heavy?.437:.327;
        if(r>360.){
            box(a,livery,{0,h*.38,0},{w,h*.64,l});
            box(a,visor,{0,h*.746,l*.279},{w*.939,h*.29,.293*l});
            if(heavy)box(a,enameled,{0,2.38,-1.246},{2.442,2.66,6.058});
            return;
        }
        auto end=a.shift({0,0,.5*l});
        auto rear=a.shift({0,0,-.5*l}).yaw(.5*tau);
        box(a,seal,{0,rim+.094,0},{w*.817,rim+.115,l-.281});
        box(a,iron,{0,rim+.27,0},{w*.86,.31,l-.071});
        if(heavy){
            // Short transfer cab, rear lock posts and one standard rack.
            box(a,enameled,{0,1.044,-1.27},{2.494,.251,6.204});
            box(a,livery,{0,1.226,3.126},{2.363,1.055,2.618});
            box(a,visor,{0,2.237,3.15},{2.335,1.121,2.598});
            box(a,livery,{0,2.938,3.14},{2.411,.292,2.68});
            box(a,vent,{0,3.32,2.859},{1.976,.529,1.643});
            stripe(a,enameled,2.164,3.92,1.316,.11,2.32);
            stripe(a,enameled,2.237,2.21,1.199,.393,2.342);
            auto tank=a.shift({0,1.185+2.591*.5,-1.273});
            axial(tank,enameled,-2.899,2.917,1.153);
            for(double z:{-3.029,-1.21,1.21,3.029}){
                if(std::abs(z)>2.){
                    for(int e:{-1,1}){
                        box(tank,livery,{1.14*e,0,z},{.144,2.556,.138});
                        box(tank,livery,{0,e*1.214,z},{2.421,.149,.143});
                    }
                }else axial(tank,iron,z-.063,z+.063,1.179);
            }
            axial(tank,seal,-2.946,-2.886,.437);
            axial(tank,bronze,-2.998,-2.941,.226);
            for(double offset:{2.987,-1.69,-2.967})axle(a,offset,w,rim,t*who.speed/rim,false,near);
        }else{
            loft(a,livery,{-2.389,0,.827,.942,.409,.168},{1.852,0,.778,.942,.357,.162});
            loft(a,livery,{1.852,0,.778,.942,.357,.162},{2.4,0,.68,.783,.249,.159});
            loft(a,visor,{-2.31,0,1.46,.931,.374,.128},{1.199,0,1.439,.929,.366,.15});
            loft(a,visor,{1.199,0,1.439,.929,.366,.15},{2.016,0,1.092,.891,.123,.36});
            loft(a,enameled,{-2.4,0,1.297,.943,.618,.132},{.322,0,1.291,.943,.617,.108});
            box(a,enameled,{0,1.841,.672},{1.724,.13,1.264});
            stripe(a,iron,1.449,.437,.76,.087,1.844);
            stripe(a,gunmetal,1.13,-1.07,.062,2.601,1.871);
            stripe(a,livery,1.519,-1.07,.339,2.613,1.864);
            stripe(a,bronze,1.023,.618,.053,.29,1.889);
            axle(a,1.373,w,rim,t*who.speed/rim,false,near);
            axle(a,-1.541,w,rim,t*who.speed/rim,false,near);
        }
        for(double k:{-1.,1.}){
            Pt p{k*.341*w,h*.392,-.044};
            box(end,visorRim,p,{w*.249,.17,.13});
            box(end,worklight,p+Pt{0,0,.063},{w*.181,.081,.044});
            box(rear,stop,{k*.367*w,.738,0},{.153,.27,.12});
            if(near){
                box(a,seal,{k*.484*w,.761,0},{.056,.066,l*.783});
                box(end,visorRim,{k*.492*w,h*.573,-.688},{.14,.187,.246});
                box(end,iron,{k*.445*w,h*.561,-.689},{.34,.056,.046});
            }
        }
        box(end,iron,{0,.466,-.073},{w*.891,.216,.141});
        box(end,vent,{0,.773,-.039},{w*.301,.261,.115});
        if(near)sign(end,service,{0,h*.972,heavy?-.039:-.921},1.079,.176);
    }
    static constexpr double portals[3]={-4.1,.01,4.23};
    static double opening(const Actor& who){
        if(who.kind!=Kind::Tram||who.action!=Action::Board)return 0.;
        const double phase=std::min(double(who.phase),1.-double(who.phase));
        // A 13 s dwell, including 0.39 s brake interlock at each end.
        return ease01((phase-.03)/.0675);
    }
    static int boardingSide(const Axes& a){
        // Cars retain their increasing-line heading in both directions.
        // Select the outward doors by physical offset from the line.
        double nearest=4.4;
        int side=0;
        if(std::abs(a.base.y-19.)<.6){
            for(auto& q:civic::haven::platforms){
                const auto v=a.base-metres(civic::haven::stops[q.rail].p);
                if(v.dp(v)<nearest){
                    nearest=v.dp(v);
                    side=v.dp(a.x)>0.?1:-1;
                }
            }
            return side;
        }
        for(auto& q:site::platforms){
            const auto v=a.base-where(q.track);
            if(v.dp(v)<nearest){
                nearest=v.dp(v);
                side=v.dp(a.x)>0.?1:-1;
            }
        }
        return side;
    }
    void tram(const Actor& who,const Axes& a,double r,int livery,int platformSide=0){
        constexpr double w=2.65,h=2.26,half=5.821;
        const double opened=opening(who);
        const int stopSide=opened>0.?(platformSide?platformSide:boardingSide(a)):0;
        // The entire coupled train fits inside a 12.5 m sphere. Its
        // smoked panels and closed leaves are opaque. An exterior ray
        // can reach the furniture only through an open portal. Keep
        // every visible fitting and aperture at its physical dimension.
        const bool cabin=stopSide!=0||r<=12.5;
        for(double origin:{-6.07,6.07}){
            const auto c=a.shift({0,0,origin});
            // Railhead below the platform datum. The interior, platform and
            // sill share one continuous foot plane during the entire dwell.
            box(c,iron,{0,-.268,0},{2.301,.279,11.31});
            box(c,footway,{0,-.078,0},{w,.156,half*2});
            box(c,enameled,{0,2.495,0},{w,.291,half*2});
            box(c,vent,{0,2.778,0},{2.16,.309,7.83});
            box(c,livery,{0,2.321,0},{2.676,.153,half*2});
            for(int k:{-1,1}){
                const auto end=c.shift({0,0,half*k}).yaw(k<0?tau*.5:0.);
                box(end,livery,{0,.438,-.069},{w,.876,.154});
                box(end,visor,{0,1.572,-.069},{w-.035,1.396,.152});
                for(double dx:{-.912,.912}){
                    box(end,origin*k>0?worklight:stop,{dx,.548,.021},{.354,.119,.042});
                    box(end,enameled,{dx,1.658,-.053},{.064,1.367,.165});
                }
                if(origin*k>0.)sign(end,k>0?linesNorth:linesSouth,{0,2.422,.018},1.921,.323);
                auto bogie=c.shift({0,-.60,k*3.539});
                axle(bogie,0,2.272,.314,0,true,true);
                for(double x:{-.917,.917})box(c,iron,{x,-.285,k*3.458},{.35,.247,1.34});
                const bool open=stopSide==k;
                const double amount=open?opened:0.;
                // Omit solid panels at all three doors. The view through a
                // doorway includes the far leaves, poles and passenger seats.
                double first=-half;
                for(int d=0;d<4;d++){
                    double last=d==3?half:portals[d]-.673;
                    double Z=(last+first)*.5,w0=last-first;
                    const auto panel=c.shift({k*(w*.5-.039),0,Z});
                    box(panel,livery,{0,.446,0},{.078,.892,w0});
                    box(panel,visor,{0,1.592,0},{.049,1.355,w0});
                    box(panel,bronze,{k*.031,.906,0},{.025,.067,w0});
                    box(panel,gunmetal,{k*.026,2.186,0},{.052,.133,w0});
                    if(d==1||d==2){
                        box(panel,iron,{0,1.582,0},{.084,1.384,.081});
                        if(cabin){
                            auto row=c.shift({k*.983,0,Z});
                            box(row,iron,{0,.187,0},{.359,.376,2.34});
                            box(row,patina,{0,.433,0},{.549,.117,2.479});
                            box(row,patina,{k*.237,.791,0},{.082,.681,2.499});
                            for(double off:{-1.144,0.,1.144}){
                                box(row,bronze,{-.063*k,.647,off},{.41,.03,.051});
                                if(off)shaft(row,enameled,{-.252*k,.015,off},{-.252*k,h,off},.022);
                            }
                        }
                    }
                    first=last+1.346;
                }
                for(double z:portals){
                    auto door=c.shift({k*w*.5,0,z}).yaw(k*tau*.25);
                    for(double dx:{-1.,1.}){
                        // Distance between the two inner gaskets is 1.30 m
                        // when fully open. Panels slide over adjacent glazing.
                        auto leaf=door.shift({dx*(.335+.652*amount),0,.017+.034*amount});
                        box(leaf,gunmetal,{0,1.128,0},{.671,2.256,.042});
                        box(leaf,visor,{0,1.475,.021},{.537,1.274,.019});
                        box(leaf,saffron,{0,.119,.027},{.61,.059,.022});
                        box(leaf,seal,{-dx*.323,1.119,.022},{.021,2.23,.035});
                        if(cabin){
                            box(leaf,iron,{0,.462,-.032},{.569,.651,.036});
                            box(leaf,visor,{0,1.476,-.039},{.536,1.275,.032});
                        }
                        box(door,seal,{dx*.681,1.13,-.033},{.051,h,.083});
                    }
                    box(door,open?cool:bronze,{0,2.297,.067},{1.352,.048,.045});
                    if(open)box(door,saffron,{0,-.031,.057*amount},{1.316,.062,.123*amount});
                }
                box(c,warm,{.724*k,2.326,0},{.127,.071,11.4});
                if(cabin){
                    shaft(c,bronze,{.554*k,2.004,-5.24},{.554*k,2.004,5.24},.022);
                    for(double z:{-4.88,-1.03,1.013,5.007})
                        shaft(c,bronze,{.554*k,2.,z},{.554*k,2.291,z},.023);
                }
            }
        }
        box(a,gunmetal,{0,1.116,0},{2.262,2.543,.728});
        for(int j=-2;j<=2;j++)box(a,seal,{0,1.201,j*.11},{2.49,2.461,.062});
    }
    void carrier(const Actor& who,const Axes& a,double range,double t,int livery){
        if(who.kind==Kind::Tram){tram(who,a,range,livery);return;}
        const bool near=range<182;
        constexpr double w=2.5,l=11.973;
        const auto& car=a;
        auto tail=car.shift({0,0,-l*.5}).yaw(.5*tau),cab=car.shift({0,0,l*.5});
        box(car,gunmetal,{0,.47,0},{w*.86,.382,l-.318});
        box(car,livery,{0,.935,0},{w,.961,l});
        box(car,visor,{0,2.024,0},{w-.078,1.379,l-.096});
        box(car,enameled,{0,2.88,0},{w,.476,l-.19});
        box(car,vent,{0,3.16,0},{w-.416,.272,l*.617});
        stripe(car,bronze,1.358,0,.107,l-.053,w);
        if(range>430.)return;
        axle(car,3.511,w,.41,who.speed*t/.41,false,near);
        axle(car,-3.512,w,.41,who.speed*t/.41,false,near);
        for(int j=-4;j<=4;j++)stripe(car,iron,2.072,j*1.36,1.287,.092,w-.024);
        for(double k:{-1.,1.}){
            auto end=cab.shift({k*.858,0,0});
            box(end,worklight,{0,1.201,0},{.366,.122,.115});
            box(tail,stop,{k*.856,1.191,-.012},{.21,.159,.119});
            if(!near)continue;
            for(double z:{-4.1,.01,4.23}){
                auto door=car.shift({k*w*.5,0,z}).yaw(k*tau*.25);
                box(door,seal,{0,1.551,.012},{1.354,2.23,.063});
                for(double dx:{-.312,.312}){
                    box(door,gunmetal,{dx,1.553,.061},{.599,2.168,.064});
                    box(door,visor,{dx,1.819,.096},{.483,1.244,.031});
                    box(door,saffron,{dx,.561,.103},{.476,.044,.036});
                }
            }
        }
        if(near){
            sign(cab,transit,{0,2.82,-.046},1.769,.318);
            sign(tail,transit,{0,2.82,-.046},1.769,.318);
        }
    }
    void launchBoat(const Actor& who,const Axes& a,double r,double t,int livery){
        bool near=r<210.;
        if(who.kind==Kind::Launch){
            auto begin=parts.size();
            launch(a,who.id,r<161,r<51,who.speed>.09);
            static constexpr int remap[]={
                cotton,enameled,enameled,visorPort,gunmetal,bronze,bronze,iron,basalt,patina,
                limestone,visor,visor,waterglass,band,iron,gunmetal,saffron,seal,vent,iron,
                visor,cool,warm,stop,route,worklight,bronze,basalt,gunmetal,obsidian,atrium,
                tiles,worklight,visorCollar,piston,bronze,gunmetal,enameled,visor,iron,reinforce,iron};
            static_assert(std::size(remap)==yard::laminate+1);
            for(size_t j=begin;j<parts.size();j++){
                int m=parts[j].skin&63;
                parts[j].skin=64*identity+(m==yard::emblem?livery:remap[m]);
            }
            return;
        }
        // Pilots can see this short-haul crew ferry pass and hover from
        // below. Main thrust is split between axial and four lift nacelles.
        if(who.kind==Kind::Shuttle){
            skin(a,enameled,{
                {-6.62,0,.165,1.56,1.114,.43},{-4.931,0,.1,1.861,1.563,.42},
                {3.71,0,.124,1.924,1.576,.45},{5.11,0,.019,1.798,1.43,.46},
                {6.999,0,-.483,.873,.624,.39}
            });
            skin(a,visor,{
                {3.58,0,.59,1.705,1.161,.49},{4.411,0,.605,1.665,1.117,.59},
                {6.431,0,-.169,1.274,.687,.39}
            });
            loft(a,basalt,{-6.34,0,-1.082,1.686,.428,.21},{5.51,0,-1.18,1.659,.362,.31});
            stripe(a,livery,-.331,-.574,.524,8.74,3.8,.114);
            stripe(a,visor,.679,-.68,.632,7.997,3.693,.277);
            for(int side:{-1,1}){
                const auto engine=a.shift({side*1.092,.236,-6.14});
                axial(engine,gunmetal,-.844,.919,.659);
                axial(engine,bronze,-.851,-.699,.672);
                axial(engine,seal,-.875,-.85,.429);
                axial(engine,who.speed>.09?worklight:visorPort,-.897,-.876,.297);
                for(double z:{-3.54,2.38}){
                    const auto lift=a.shift({side*2.569,-.12,z});
                    box(lift,iron,{-side*.857,0,0},{1.37,.658,1.362});
                    drum(lift,livery,-.324,1.029,.872,.891);
                    drum(lift,bronze,.179,.119,.884,.899);
                    drum(lift,seal,.279,.129,.728,.717);
                    drum(lift,vent,.337,.058,.614,.617);
                    drum(lift,basalt,-.898,.28,.727,.719);
                    drum(lift,who.speed>.09?cool:seal,-1.05,.05,.611,.611);
                    if(near){
                        for(int b=0;b<8;b++){
                            auto vane=lift.yaw(t*4.77+b*tau/8);
                            box(vane,iron,{0,.385,.374},{.121,.064,.427});
                        }
                        box(lift,side>0?stop:cool,{side*.869,-.053,0},{.097,.098,.21});
                    }
                }
                if(near){
                    const auto door=a.shift({side*1.937,0,-.57}).yaw(side*tau*.25);
                    box(door,seal,{0,0,0},{1.403,2.317,.138});
                    box(door,enameled,{0,.06,.073},{1.266,2.093,.079});
                    box(door,visor,{0,.504,.129},{.963,.851,.076});
                    sign(door,lowRail,{0,-.514,.116},.94,.188);
                    for(int j:{-3,-2,-1,1,2,3}){
                        box(a,iron,{side*1.938,.691,j*1.07-.669},{.143,.741,.056});
                    }
                    box(a,worklight,{side*1.097,-.357,6.37},{.318,.086,.36});
                }
            }
            if(r<250.){
                double deployed=ease01((12.-who.p.y)/10.);
                for(int sign:{-1,1})for(double z:{-3.812,3.297}){
                    double x=sign*1.166;
                    shaft(a,visorCollar,{x,-1.29,z},{x,-1.862*deployed-1.42*(1-deployed),z},.113);
                    box(a,gunmetal,{x,-1.921*deployed-1.42*(1-deployed),z},{.472,.158,.776});
                }
            }
            return;
        }
        // A tanker carries two exposed pressure tubes between a service
        // head, a ballistic shield and the propulsion truss.
        double length=who.kind==Kind::Hauler?80.:28.;
        double R=length/28.;
        for(int k:{-1,1}){
            auto half=a.shift({k*2.091*R,0,0});
            axial(half,enameled,-9.6*R,9.6*R,1.957*R);
            for(double z:{-10.12,-6.,0.,6.,10.12})
                axial(half,bronze,(z-.23)*R,(z+.23)*R,2.047*R);
            axial(half,iron,-11.3*R,-9.46*R,1.812*R);
            axial(half,livery,-13.7*R,-11.2*R,1.689*R);
            axial(half,visorCollar,-13.9*R,-13.63*R,1.733*R);
            axial(half,cool,-14*R,-13.88*R,1.147*R);
        }
        box(a,iron,{0,-1.77*R,0},{6.661*R,1.321*R,21.13*R});
        loft(a,livery,{8.82*R,0,0,3.85*R,2.46*R,.4},{13.52*R,0,.17*R,2.116*R,1.213*R,.31});
        loft(a,visor,{10.13*R,0,1.018*R,2.21*R,1.77*R,.3},{13.97*R,0,.631*R,1.71*R,.613*R,.44});
    }
    void addActor(const Actor& who,double t,Pt eye){
        if(who.kind==Kind::Person){person(who,t,eye);return;}
        Pt p=metres(who.p);
        Pt forward=metres(who.forward);
        Pt up=metres(who.up);
        if(forward.dp(forward)<.001)forward=alongZ;
        if(forward.cp(up).size()<.05)up=std::abs(forward.z)<.79?alongZ:alongY;
        const auto axis=Axes::from(p,forward,up);
        const double r=(p-eye).size();
        if(r>57000.)return;
        int previous=identity;
        identity=17+seed(who.id,1)%127;
        int hues[]={patina,saffron,enameled,lounge,brick,enameled,iron};
        int livery=hues[(who.variant+who.id)%std::size(hues)];
        if(who.kind==Kind::Van||who.kind==Kind::Freight)serviceTruck(who,axis,r,t,livery);
        else if(who.kind==Kind::Bus||who.kind==Kind::Tram)carrier(who,axis,r,t,who.kind==Kind::Bus?patina:brick);
        else if(who.kind==Kind::Ferry&&std::abs(who.p.y)<1.9f)
            ship::ferry(*this,axis,r,t,who.speed);
        else if(who.kind==Kind::Hauler&&std::abs(who.p.y)<5.f){
            Waterfront shipyard;
            shipyard.parts.swap(parts);
            shipyard.identity=identity;
            shipyard.feeder(axis,who.id%2);
            shipyard.parts.swap(parts);
        }else launchBoat(who,axis,r,t,livery);
        identity=previous;
    }
};
}
