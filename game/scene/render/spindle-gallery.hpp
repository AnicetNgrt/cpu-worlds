#pragma once
#include "habitat-rays.hpp"
#include "metal.hpp"
#include "habitat-crew.hpp"
#if __has_include("habitat-portrait.hpp")
#include "habitat-portrait.hpp"
#endif
#include "spindle-dial.hpp"
#include "spindle-aperture.hpp"
#include "spindle-sun.hpp"
#include "spindle-mirrors.hpp"
// Two observation decks are part of the actual moving car. No camera
// attachment or screen overlay is required to see the cabin from outside.
// The acceleration tree uses deck-local metres, independent of elevation.
namespace peri::lift {
inline F stripes(F,float,float,F);
struct Gallery {
    using Tree=yard::paths::Tree;
    using Kit=yard::Kit;
    using Axes=yard::Axes;
    using Pt=colonies::Pt;
    using Hit=colonies::Surface;
    enum Finish { coal,clay,copper,bone,aluminium,walnut,leather,seal,bakelite,pearl,
                  cold,incandescent,signal,led,ink,rubber,fabric,hide,stitch,weave,
                  enamel,grip,reed,brass,bolt,display,edgeLight,planter,leaf };
    static constexpr double pi=spindle::pi;
    static constexpr double pitch=4.12;
    static constexpr double radius=4.07;
    static constexpr double low=-5.95,high=2.49;
    static constexpr double carpet=1.598,shoe=1.61;
    static constexpr float innerRadius=1.848f,outerRadius=3.546f,innerY=1.846f,outerY=1.702f;
    Tree tree;
    SunChart::Cabin sunlight;
    CabinMirrors mirrors;
    RadialSource inner,outer;
    struct Rider {
        unsigned pilot;
        Pt feet;
        double yaw;
        float speed=0,phase=0,sharing=0;
    };
    static metropolis::Gesture stride(const Axes& place,float speed,float sharing=0){
        metropolis::Gesture gesture{};
        if(speed<=0&&sharing<=0)return gesture;
        // The circular aisle ends at the radial exits. Blend through
        // lateral sidesteps without curving the straight release walk.
        const auto p=place.base;
        const double r2=p.x*p.x+p.z*p.z;
        if(r2>=2.67*2.67&&r2<=3.17*3.17){
            double across=std::abs(p.dp(place.z));
            double bend=1.-metropolis::ease01((across-.025)/.53);
            gesture.curvature=float(bend*p.dp(place.x)/r2);
            const auto r=std::sqrt(r2);
            gesture.across={p.dp(place.x)/r,0,p.dp(place.z)/r};
            gesture.low=2.331-r;gesture.high=3.36-r;
            double offset=std::abs(.923879532511*p.x-.382683432365*p.z);
            gesture.guide=metropolis::ease01((offset-.11)/.42);
            gesture.narrow=sharing*metropolis::ease01((std::abs(r-2.9235)-.085)/.115);
            gesture.turnTo(r<2.9235?1.:-1.);
        }
        return gesture;
    }
    // Both halves of the turnaround have a protected boarding window.
    // Close the two seals and recover the landing plate before lateral
    // travel. The end bearing is on its stop throughout either release.
    struct Release {
        double gate,plate;
        double length()const{return .53+1.353*plate;}
        double support(double x,double z)const{
            if(plate<=0.)return shoe;
            // The tread is 12 mm above the fixed receiver. Ease the
            // centre of support over one sole width at the tread edge.
            const double along=std::abs(.382683432365*x+.923879532511*z);
            const double across=std::abs(.923879532511*x-.382683432365*z);
            const double margin=std::min(3.45+length()-along,.5635-across);
            const double s=std::clamp(.5+margin/.116,0.,1.);
            return shoe+(carpet-shoe)*s*s*(3.-2.*s);
        }
        Release(int id,double t){
            double phase=std::fmod(t+14080.*id/12.+7040.-6792.,7040.);
            double leg=phase<188.?phase:phase-188.;
            auto smooth=[](double x){
                x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);
            };
            double gap=std::min(leg,68.-leg);
            plate=smooth(gap*.25);
            gate=smooth((gap-4.)*.125);
        }
    };
    // The operator's two pressure gates are offset from the express
    // conductors. Each carries its own lower kick panel, sightline seal,
    // insulated handhold and edge switches, all on the same carriage.
    static void portal(Kit& q,Axes bay,Release lock){
        // The pad stays under the sill between releases. The tongue
        // and its edge lighting slide continuously out of that pocket.
        {
            const double length=lock.length();
            q.box(bay,bakelite,{0,-1.659,3.456+.5*length},{1.17,.102,length});
            q.box(bay,rubber,{0,-1.608,3.456+.5*length},{1.127,.02,length-.012});
            for(double s:{-1.,1.})
                q.box(bay,led,{s*.536,-1.597,3.456+.5*length},{.018,.006,length-.026});
            q.box(bay,brass,{0,-1.603,3.426+length},{1.141,.017,.041});
            // The friction bands are fixed to the moving tongue.
            // Clip each sliver against the leading edge of the pad.
            auto band=[&](Finish paint,double z,double y,double w,double h,double depth){
                double front=z+.5*depth,back=std::max(3.948,z-.5*depth);
                if(front>back+.00001)
                    q.box(bay,paint,{0,y,.5*(back+front)},{w,h,front-back});
            };
            for(int i=1;i<=7;i++){
                double z=3.456+length-i*.188;
                band(grip,z,-1.596,.917,.006,.027);
                band(aluminium,z-.032,-1.595,.904,.005,.009);
            }
            for(double s:{-1.,1.})for(int i=0;i<3;i++){
                double z=3.553+.132*i;
                auto marker=bay.shift({s*.107,-1.591,z}).yaw(s*.46);
                q.box(marker,edgeLight,{0,0,0},{.234,.004,.024});
            }
        }
        for(double s:{-1.,1.}){
            auto leaf=bay.shift({s*(.343+.692*lock.gate),0,3.859-.085*lock.gate});
            q.box(leaf,enamel,{0,-1.281,0},{.684,.62,.107});
            q.box(leaf,reed,{0,-1.041,-.052},{.682,.098,.084});
            q.box(leaf,brass,{0,-.993,-.057},{.682,.013,.081});
            q.box(leaf,seal,{-s*.326,-.407,0},{.042,2.371,.112});
            q.box(leaf,aluminium,{-s*.319,-.422,-.061},{.02,2.251,.017});
            q.box(leaf,ink,{0,-1.312,-.06},{.509,.237,.023});
            for(int i=0;i<4;i++)q.box(leaf,aluminium,{0,-1.382+i*.046,-.074},{.487,.017,.011});
            q.shaft(leaf,brass,{-.293,-.591,-.246},{.293,-.591,-.246},.024);
            q.shaft(leaf,grip,{-.178,-.591,-.246},{.178,-.591,-.246},.029);
            for(double k:{-.263,.263})
                q.shaft(leaf,aluminium,{k,-.591,-.246},{k,-1.163,-.053},.019);
            q.box(leaf,coal,{0,.903,0},{.686,.262,.074});
            q.box(leaf,lock.gate>.961?signal:incandescent,{0,.871,-.041},{.472,.029,.012});
        }
    }
    // Resolve the seated skeleton from the loaded cushion. Keep the
    // toes within the original footwell as the hips move over the pan.
    static constexpr double cushionHeight=.455,seatRadius=1.661;
    // Cloth, timber and enamel are cut in lots of four cars. Identical
    // elevations and bulkheads share their tooling. The seats, linings
    // and floor boards are finished to the individual service number.
    struct FinishSet {
        alignas(64) float red[64],green[64],blue[64];
        float run,crossgrain;
        void set(int i,Vec c){red[i]=c.x;green[i]=c.y;blue[i]=c.z;}
        explicit FinishSet(int id=0){
            static_assert(leaf<40&&metropolis::cotton>=40&&metropolis::visorPort<64);
            for(int i=0;i<64;i++)
                set(i,i<40?Vec{.218f,.249f,.285f}:Vec{.212f,.305f,.369f});
            set(clay,{.492f,.273f,.165f});
            set(copper,{.757f,.551f,.361f});
            set(bone,{.872f,.844f,.773f});
            set(aluminium,{.714f,.766f,.821f});
            for(int k:{seal,rubber,ink})set(k,{.059f,.068f,.085f});
            set(stitch,{.623f,.512f,.356f});
            set(weave,{.095f,.115f,.123f});
            set(grip,{.117f,.164f,.151f});
            set(brass,{.715f,.485f,.274f});
            set(bolt,{.354f,.399f,.404f});
            set(metropolis::cotton,{.793f,.724f,.621f});
            set(metropolis::legwear,{.124f,.152f,.164f});
            set(metropolis::band,{.192f,.334f,.305f});
            set(metropolis::sleeve,{.469f,.246f,.201f});
            set(metropolis::highViz,{.868f,.439f,.107f});
            set(metropolis::ocher,{.637f,.408f,.147f});
            set(metropolis::reflector,{.779f,.856f,.849f});
            for(int k:{metropolis::boots,metropolis::glove})set(k,{.107f,.085f,.073f});
            set(metropolis::visorHead,{.571f,.662f,.659f});
            struct Dye { Vec planks,rib,shell,headrest,cloth,bolster,sill; };
            static constexpr Dye lot[]={
                {{.279f,.183f,.131f},{.574f,.346f,.209f},{.097f,.147f,.157f},{.162f,.126f,.098f},
                 {.138f,.216f,.203f},{.361f,.202f,.145f},{.479f,.695f,.614f}},
                {{.341f,.208f,.133f},{.614f,.439f,.234f},{.083f,.147f,.204f},{.129f,.126f,.109f},
                 {.113f,.238f,.318f},{.264f,.294f,.301f},{.672f,.728f,.694f}},
                {{.361f,.283f,.202f},{.752f,.586f,.319f},{.181f,.171f,.154f},{.189f,.123f,.083f},
                 {.422f,.298f,.196f},{.217f,.275f,.246f},{.577f,.652f,.695f}},
                {{.264f,.172f,.123f},{.479f,.292f,.173f},{.131f,.153f,.169f},{.128f,.113f,.115f},
                 {.324f,.166f,.174f},{.175f,.204f,.276f},{.597f,.542f,.419f}}
            };
            const auto& dye=lot[id%4];
            const int batch=id/4;
            const auto& accent=lot[(id+batch)%4];
            set(walnut,dye.planks);set(reed,dye.rib);set(bakelite,dye.shell);
            set(leather,dye.headrest);set(hide,dye.bolster);
            set(fabric,accent.cloth);set(enamel,accent.sill);
            const double angle=(batch*2+(id&1))*pi*.25;
            run=float(std::cos(angle));crossgrain=float(std::sin(angle));
        }
        V swatch(F skin)const{
            // The six low bits are the physical material. The upper
            // bits carry a stable passenger ID through the same tree.
            I key=toI(hi(0,skin-1));
#ifdef __AVX512F__
            I i=_mm512_and_si512(key,ivec(63));
            auto get=[&](const float* p)->F{return _mm512_i32gather_ps(i,p,4);};
#else
            I i=_mm512_and_si512(key,ivec(63));
            auto get=[&](const float* p)->F{return _mm512_i32gather_ps(p,i,4);};
#endif
            return {get(red),get(green),get(blue)};
        }
        static const FinishSet& get(int id){
            static const auto sets=[]{
                std::array<FinishSet,spindle::shuttles> table;
                for(int i=1;i<spindle::shuttles;i++)table[i]=FinishSet(i);
                return table;
            }();
            return sets[id];
        }
    };
    struct Journey {
        const Gallery& cabin;
        const FinishSet& finish;
        Dial dial;
        Release lock;
        bool landing;
        Tree passengers;
        bool indexed=false;
        SunChart sun[2];
        MobileAperture inner,outer;
        // Shoe and gate share one passenger tree for the whole stop.
        // The station faces the opposite way at the lunar terminal.
        const Tree* station=nullptr;
        float side=1,shift=0;
        Journey(int id,double t,const std::vector<Rider>& riders,bool outside=false):
            cabin(get(id)),finish(FinishSet::get(id)),dial(id,t),lock(id,t),landing(outside){
            // Build only the moving people again. A car keeps the same
            // occupants, body proportions and clothes across a solver tick.
            Kit group;
            auto person=[&](unsigned token,const Axes& place,civic::Action posture,float speed=0,float phase=0,float sharing=0){
                civic::Actor subject{};
                subject.id=token;
                subject.kind=civic::Kind::Person;
                subject.action=posture;
                subject.variant=token*0x7feb352du;
                subject.phase=float(token%97)*(1.f/97.f);
                subject.speed=speed;subject.gait=phase;
                subject.forward={0,0,1};subject.up={0,1,0};
                metropolis::Crew actor;
#if __has_include("habitat-portrait.hpp")
                auto gait=stride(place,speed,sharing);
                if(posture==civic::Action::Sit)gait.footwell=.37;
                actor.citizen(subject,t/spindle::si,{7,0,0},cushionHeight,gait);
#else
                actor.citizen(subject,t/spindle::si,{7,0,0});
#endif
                for(auto f:actor.parts){
                    f.mid=place.at(f.mid);
                    f.u=place.dir(f.u);f.v=place.dir(f.v);f.w=place.dir(f.w);
                    f.skin=(f.skin&63)+int(token)*64;
                    group.parts.push_back(f);
                }
            };
            if(!landing)for(int j=0;j<2;++j)for(int k:{0,3,5}){
                int i=(k+id+j*3)%8;
                auto seat=Axes{}.yaw((i+.5)*pi*.25).shift({0,-1.598-pitch*j,seatRadius});
                person(7000u+17*id+8*j+i,seat,civic::Action::Sit);
            }
            // A co-rider stands by their own window. A zero-speed
            // standing rig follows the horizontal facing of the pilot.
            for(const auto& r:riders)
                person(65536u+r.pilot,Axes{}.shift(r.feet).yaw(r.yaw),civic::Action::Travel,r.speed,r.phase,r.sharing);
            if(!landing)for(int j:{0,1})for(int i:{0,4})
                portal(group,Axes{}.yaw((i+.5)*pi*.25).shift({0,-pitch*j,0}),lock);
            passengers.build(group.parts);
            if(!landing){
                inner.build(passengers,innerRadius,innerY,pitch);
                outer.build(passengers,outerRadius,outerY,pitch);
            }
        }
    };
    // The operator's terminal is mounted on a captive gimbal so the
    // entire window centre stays open. Nothing is camera-attached.
    static void console(Kit& q,const Axes& bay,int family=0){
        // Keep the text chart right handed on the port-side gimbal.
        const double side=(family&1)?-1.:1.;
        const auto axis=bay.shift({.443*side,-.478,3.79}).yaw(.32*side).pitch(.574);
        q.shaft(bay,aluminium,{.489*side,-1.12,3.782},{.461*side,-.515,3.844},.045);
        q.shaft(bay,brass,{.434*side,-1.12,3.782},{.432*side,-.542,3.82},.022);
        q.oval(axis,coal,{0,0,.068},{.174,.115,.127});
        q.box(axis,reed,{0,0,.018},{.417,.242,.062});
        q.box(axis,brass,{0,0,.002},{.409,.233,.041});
        q.box(axis,coal,{0,0,-.013},{.405,.228,.029});
        q.box(axis,seal,{-.014*side,.01,-.029},{.337,.177,.008});
        q.box(axis,display,{-.014*side,.01,-.034},{.320,.160,.009});
        for(int i=0;i<5;i++){
            double y=.072-i*.034;
            q.shaft(axis,bolt,{.176*side,y,-.031},{.176*side,y,-.043},.011);
            q.shaft(axis,i==1?signal:i==3?incandescent:seal,{.176*side,y,-.042},{.176*side,y,-.046},.006);
        }
        for(double x:{-.188,.188})for(double y:{-.099,.099})
            q.shaft(axis,aluminium,{x,y,-.027},{x,y,-.031},.0037);
        for(int i=0;i<8;i++){
            q.box(axis,bolt,{side*(-.148+.032*i),-.091,-.031},{.024,.012,.008});
            q.box(axis,i==3?signal:aluminium,{side*(-.147+.032*i),-.091,-.035},{.015,.002,.001});
        }
        q.box(axis,edgeLight,{.121*side,-.091,-.03},{.054,.003,.004});
    }
    // The compressed bladder and fibre laminate sit behind a bronze lip.
    // The capsule has two levels, each independently pressure-tight.
    static void deck(Kit& q,int floor,int family=0){
        const auto anchor=Axes{}.shift({0,-pitch*floor,0});
        // Extend the heads through the sleeve. The roof of the lower
        // saloon seats against the upper floor and the outer two heads
        // overlap the two cut ends of the moving cylinder by 8 mm.
        const double sole=floor?low+pitch-.008:-1.81;
        const double head=floor?pitch-1.802:high+.008;
        q.shaft(anchor,coal,{0,sole,0},{0,-1.65,0},4.18);
        q.shaft(anchor,aluminium,{0,-1.65,0},{0,-1.626,0},3.91);
        q.shaft(anchor,rubber,{0,-1.626,0},{0,-1.606,0},3.76);
        q.shaft(anchor,walnut,{0,-1.606,0},{0,-1.598,0},3.33);
        q.shaft(anchor,coal,{0,2.053,0},{0,head,0},4.19);
        q.shaft(anchor,aluminium,{0,2.197,0},{0,2.273,0},4.224);
        q.shaft(anchor,copper,{0,2.209,0},{0,2.234,0},4.237);
        q.shaft(anchor,brass,{0,-1.794,0},{0,-1.736,0},4.202);
        q.shaft(anchor,bone,{0,2.007,0},{0,2.074,0},3.62);
        q.shaft(anchor,copper,{0,1.951,0},{0,2.007,0},2.31);
        q.shaft(anchor,bakelite,{0,1.902,0},{0,1.968,0},2.18);
        q.shaft(anchor,pearl,{0,1.888,0},{0,1.908,0},1.97);
        q.shaft(anchor,coal,{0,1.84,0},{0,1.895,0},1.73);
        q.shaft(anchor,leather,{0,-1.61,0},{0,1.893,0},1.174);
        q.shaft(anchor,bakelite,{0,-1.59,0},{0,-1.204,0},1.177);
        q.shaft(anchor,copper,{0,-1.269,0},{0,-1.195,0},1.216);
        q.shaft(anchor,aluminium,{0,1.181,0},{0,1.893,0},1.247);
        q.shaft(anchor,incandescent,{0,1.124,0},{0,1.187,0},1.271);
        q.shaft(anchor,coal,{0,.93,0},{0,1.13,0},1.27);
        for(int i=0;i<8;i++){
            // Spun mullions around a ring of eight separate panoramic
            // windows. Every handrail terminates inside its stanchion.
            auto rib=anchor.yaw(i*pi*.25);
            auto bay=anchor.yaw((i+.5)*pi*.25);
            for(double s:{-1.,1.}){
                auto dog=bay.yaw(.136*s);
                q.box(dog,coal,{0,2.172,4.204},{.436,.268,.108});
                q.box(dog,enamel,{0,2.172,4.263},{.385,.227,.072});
                q.box(dog,seal,{0,2.183,4.305},{.25,.093,.027});
                q.box(dog,s>0?led:edgeLight,{0,2.184,4.319},{.176,.034,.014});
                for(double u:{-.15,.15})q.shaft(dog,bolt,{u,2.174,4.285},{u,2.174,4.315},.024);
            }
            const bool exit=i==0||i==4;
            auto arc=[&](int mat,double r,double y,double w,double h){
                const double span=r*std::tan(pi*.125)+.5*w;
                if(exit&&y<0){
                    for(double s:{-1.,1.})
                        q.box(bay,mat,{s*.5*(span+.693),y,r},{span-.693,h,w});
                }else q.box(bay,mat,{0,y,r},{2*span,h,w});
            };
            auto strut=[&](int mat,Pt a,Pt b,double r){q.shaft(rib,mat,a,b,r);};
            strut(coal,{0,-1.768,4.0},{0,2.184,4.0},.175);
            strut(aluminium,{0,-1.656,3.825},{0,2.019,3.825},.102);
            strut(copper,{0,-1.45,3.729},{0,1.729,3.729},.049);
            for(int s:{-1,1}){
                strut(seal,{s*.137,-1.62,3.91},{s*.137,2.05,3.91},.064);
                strut(copper,{s*.128,1.521,3.972},{s*.299,2.037,3.514},.059);
                strut(aluminium,{s*.036,-1.62,3.565},{s*.127,-.406,3.976},.081);
                q.box(rib,matte(i,s),{s*.151,.499,3.821},{.038,1.76,.051});
            }
            q.box(rib,bone,{0,1.541,3.604},{.33,.429,.299});
            q.box(rib,seal,{0,1.437,3.446},{.254,.149,.061});
            q.box(rib,incandescent,{0,1.421,3.406},{.187,.089,.029});
            q.box(rib,ink,{0,.91,3.643},{.186,.321,.095});
            q.box(rib,cold,{0,.932,3.587},{.079,.229,.018});
            arc(enamel,3.846,-1.37,.213,.604);
            arc(bakelite,3.757,-1.108,.248,.082);
            arc(reed,3.791,-1.041,.238,.075);
            arc(brass,3.789,-1.006,.243,.012);
            arc(seal,3.884,-.981,.059,.022);
            arc(coal,3.861,1.902,.358,.39);
            arc(incandescent,3.653,1.789,.041,.046);
            arc(bone,3.514,1.983,.121,.121);
            arc(led,3.457,-1.561,.037,.019);
            // The turning envelope at the outer edge of the aisle
            // clears both the grips and each diagonal brace foot.
            constexpr double rail=3.57;
            auto length=rail*std::tan(pi*.125);
            if(exit){
                q.box(bay,coal,{0,.919,3.944},{1.725,.303,.196});
                q.box(bay,edgeLight,{0,1.091,3.894},{1.443,.019,.091});
                q.box(bay,brass,{0,-1.614,3.697},{1.403,.026,.798});
                for(double s:{-1.,1.}){
                    q.shaft(bay,brass,{s*.843,-.591,rail},{s*(length+.025),-.591,rail},.025);
                    q.shaft(bay,brass,{s*.843,-.591,rail},{s*.843,-.591,3.772},.025);
                    q.box(bay,seal,{s*.752,-.322,3.922},{.108,2.556,.155});
                    q.box(bay,edgeLight,{s*.708,-.305,3.823},{.016,2.46,.019});
                }
            }else{
                q.shaft(bay,brass,{-length-.025,-.591,rail},{length+.025,-.591,rail},.025);
                q.shaft(bay,grip,{-.392,-.591,rail},{.392,-.591,rail},.030);
            }
            q.shaft(rib,seal,{0,-.591,3.67},{0,-.591,3.977},.069);
            if(!exit)console(q,bay,family);
            for(int sign:{-1,1}){
                double s=sign;
                if(!exit){
                    q.shaft(bay,brass,{s*.384,-.591,rail},{s*.424,-.591,rail},.032);
                    q.shaft(bay,seal,{s*.411,-.591,rail},{s*.419,-.591,rail},.034);
                }
                // Swept jamb, timber inner surface and independent
                // gasket around each sightline. Pad below the grab bar.
                Axes mullion=bay.shift({s*.842,0,3.907}).yaw(s*.48);
                q.box(mullion,coal,{0,.38,0},{.108,2.808,.098});
                q.box(mullion,aluminium,{0,.38,-.045},{.089,2.766,.054});
                q.box(mullion,reed,{0,.378,-.077},{.059,2.691,.044});
                q.box(mullion,edgeLight,{-s*.036,.485,-.069},{.005,2.476,.009});
                q.shaft(mullion,brass,{0,-.988,-.078},{0,-.428,-.175},.019);
                q.shaft(mullion,brass,{0,-.428,-.175},{0,.117,-.175},.019);
                q.shaft(mullion,grip,{0,-.383,-.175},{0,.088,-.175},.025);
                q.shaft(mullion,brass,{0,.117,-.175},{0,.264,-.08},.019);
                for(double y:{-.426,.117}){
                    q.oval(mullion,brass,{0,y,-.175},{.047,.048,.048});
                    q.shaft(mullion,bolt,{0,y,-.191},{0,y,-.203},.008);
                }
                for(double y:{-.842,.343,.896,1.456})
                    q.shaft(mullion,bolt,{0,y,-.09},{0,y,-.105},.005);
                q.box(bay,seal,{s*1.204,-.599,rail},{.073,.081,.072});
                q.shaft(bay,aluminium,{s*1.204,-.594,rail},{s*1.183,-1.179,3.778},.032);
                q.shaft(bay,brass,{s*1.204,-.594,rail},{s*.861,-.876,3.811},.016);
            }
            for(int s:{-1,1})for(int j=exit?2:0;j<3;j++){
                // Separate the two innermost returns. Each removable
                // grille has five blades within the same sealed recess.
                double x=s*(.235+j*.505);
                q.box(bay,seal,{x,-1.376,3.735},{.405,.291,.029});
                auto grille=bay.shift({x,-1.376,3.713});
                if(family==1){
                    for(int k=-2;k<=2;k++)
                        q.box(grille,aluminium,{k*.073,0,0},{.023,.245,.02});
                }else if(family==2){
                    auto louver=grille.roll(s*.204);
                    for(int k=-2;k<=2;k++)
                        q.box(louver,aluminium,{0,k*.041,0},{.318,.016,.02});
                }else if(family==3){
                    for(int k=-1;k<=1;k++)
                        q.box(grille,aluminium,{0,k*.077,0},{.317,.026,.02});
                    for(double dx:{-.174,.174})
                        q.box(grille,brass,{dx,0,0},{.018,.223,.02});
                }else for(int k=0;k<5;k++)
                    q.box(grille,aluminium,{0,-.104+k*.046,0},{.371,.016,.02});
            }
            // Flush guidance strips leave the full turning surface
            // clear under both shoes as the passenger crosses a rib.
            q.box(rib,seal,{0,-1.6069,2.53},{.027,.019,2.24});
            q.box(rib,copper,{.037,-1.6079,2.53},{.018,.021,2.18});
            q.box(rib,led,{.031,-1.6038,1.882},{.092,.014,.286});
            q.box(rib,aluminium,{0,1.932,2.96},{.317,.173,2.147});
            q.box(rib,coal,{0,1.823,2.977},{.218,.072,1.819});
            q.box(rib,incandescent,{0,1.767,3.183},{.119,.043,.946});
            // Acceleration couch. Fixed aluminium seat pan, a raked back
            // with a separate lumbar insert, side restraint pads and
            // articulated thigh supports are dimensioned from the deck.
            const int pad=(i+floor+family)%3?hide:fabric;
            auto chair=bay.shift({0,-1.118,1.411});
            auto pan=chair.shift({0,-.092,.066});
            q.box(pan,bakelite,{0,-.183,-.033},{.674,.153,.61});
            q.box(pan,aluminium,{0,-.117,.04},{.713,.036,.587});
            q.skin(pan,leather,{
                {-.242,0,-.071,.341,.077,.367},{.206,0,-.025,.379,.098,.336},
                {.296,0,-.046,.34,.079,.517},{.327,0,-.096,.28,.036,.68}});
            auto back=chair.shift({0,.378,-.119}).pitch(-.11);
            auto vertical=Axes{back.base,back.x,back.z,back.y};
            q.skin(vertical,bakelite,{
                {-.46,0,.002,.341,.069,.364},{.15,0,-.014,.344,.104,.449},
                {.492,0,-.014,.369,.111,.561},{.655,0,-.036,.313,.088,.679},
                {.714,0,-.039,.245,.044,.742}});
            // Individual upholstered ribs carry a recessed line of
            // stitching at their joint. Keep lateral supports continuous.
            for(int j=0;j<7;j++){
                double y=-.323+j*.113;
                double reach=.107+.038*std::exp(-.71*(j-1.)*(j-1.));
                double width=.211+.006*std::min(j,4);
                auto cushion=back.shift({0,y,reach});
                q.skin(cushion,pad,{{-.113,0,0,width,.06,.298},{.018,0,0,width,.055,.275},
                    {.036,0,0,width-.026,.043,.384},{.041,0,0,width-.043,.029,.591}});
                q.shaft(cushion,stitch,{-.164,-.034,.039},{.164,-.034,.039},.0026);
            }
            auto pillow=back.shift({0,0,-.069});
            q.skin(pillow,leather,{{-.018,0,.53,.312,.176,.41},{.101,0,.53,.336,.172,.51},
                               {.167,0,.525,.287,.142,.54}});
            q.skin(pillow,pad,{{.139,0,.529,.239,.131,.43},{.191,0,.529,.214,.108,.54},
                              {.207,0,.529,.18,.072,.69}});
            for(int s:{-1,1}){
                q.oval(pan,pad,{s*.152,.035,.086},{.299,.133,.451});
                auto shoulder=vertical.shift({s*.267,.11,0}).roll(-s*.314);
                q.skin(shoulder,pad,{{-.41,0,.038,.071,.082,.351},{-.095,0,.053,.085,.084,.294},
                                     {.237,0,.049,.107,.075,.357},{.393,0,.014,.078,.056,.523}});
                q.shaft(back,aluminium,{s*.305,-.406,.064},{s*.33,.393,.021},.021);
                q.shaft(back,copper,{s*.272,-.183,.246},{s*.282,.204,.212},.006);
                auto head=pillow.shift({s*.264,.529,.237}).yaw(-s*.21);
                q.oval(head,leather,{0,0,0},{.135,.268,.268});
                q.oval(head,aluminium,{s*.037,.012,-.051},{.085,.15,.184});
                q.shaft(head,seal,{s*.054,.006,-.047},{s*.091,.006,-.047},.061);
                q.shaft(head,copper,{s*.091,.006,-.047},{s*.098,.006,-.047},.033);
                auto arm=pan.shift({s*.351,.192,.141});
                q.shaft(arm,aluminium,{0,-.302,.01},{0,-.018,.145},.023);
                q.shaft(arm,copper,{0,-.24,-.082},{0,-.014,.07},.017);
                q.skin(arm,bakelite,{{-.21,0,-.005,.046,.039,.41},{.12,0,0,.052,.044,.42},
                                    {.214,0,-.044,.044,.029,.53}});
                q.oval(arm,leather,{0,.038,-.014},{.094,.05,.302});
                q.box(arm,signal,{0,.014,.171},{.045,.019,.027});
                q.box(arm,copper,{0,-.021,.204},{.069,.016,.018});
                // Park each unused restraint beside its bolster and
                // outboard of the occupant's shoulder and lap.
                auto strap=back.shift({s*.322,.031,.168}).roll(s*.022);
                q.box(strap,weave,{0,0,0},{.055,.726,.012});
                q.box(strap,stitch,{s*.022,0,.006},{.002,.718,.002});
                q.box(strap,aluminium,{0,.149,.007},{.076,.046,.021});
                q.box(strap,weave,{0,.151,.02},{.057,.017,.007});
                q.box(strap,bakelite,{0,-.34,.016},{.079,.104,.04});
                q.box(strap,clay,{0,-.328,.041},{.055,.045,.019});
                q.shaft(strap,aluminium,{s*.027,.316,0},{s*.027,.395,-.097},.009);
            }
            auto panel=bay.shift({0,.465,1.192});
            q.box(panel,copper,{0,0,0},{.644,.617,.085});
            q.box(panel,coal,{0,0,.052},{.615,.585,.075});
            q.box(panel,seal,{0,.017,.098},{.558,.398,.023});
            q.box(panel.yaw(pi),display,{0,.033,-.113},{.491,.245,.012});
            q.box(panel,incandescent,{-.194,-.173,.115},{.101,.012,.007});
            for(int j=0;j<7;j++){
                q.box(panel,j%4?seal:clay,{-.232+.077*j,-.238,.11},{.043,.038,.053});
                q.box(panel,j%3?led:signal,{-.232+.077*j,-.232,.137},{.026,.004,.002});
            }
            q.box(panel,led,{.16,-.173,.115},{.13,.006,.007});
        }
    }
    static int matte(int i,int s){return ((i+s)&2)?bone:aluminium;}
    explicit Gallery(int family=0){
        Kit q;
        for(int i=0;i<2;i++)deck(q,i,family);
        tree.build(q.parts,true);
        mirrors.build(tree);
        inner.build(tree,innerRadius,innerY,.078f);
        outer.build(tree,outerRadius,outerY,.061f);
    }
    // Build the immutable geometry once per tooling family. Every
    // observer, reflection, shadow and light uses the same service.
    static const Gallery& get(int id=0){
        switch(id&3){
            case 1:{static const Gallery g(1);return g;}
            case 2:{static const Gallery g(2);return g;}
            case 3:{static const Gallery g(3);return g;}
            default:{static const Gallery g;return g;}
        }
    }
    F transmitted(const Journey& trip,V p,V d,F length)const{
        Hit h(length);
        tree.intersect(h,p,d);
        if(!all(h.skin>0))trip.passengers.intersect(h,p,d);
        return sel(h.skin>0,F(0),F(1));
    }
    V platform(const Journey& trip,Metal& m,V start,V n,V key,V fill,F keyPower,F fillPower)const{
        const V axis(1,trip.side,trip.side);
        V base=(start+V(trip.shift,0,0))*axis;
        auto source=[&](V d,F power,V tint){
            if(!any((power>0)&(dot(n,d)>0)))return V(0);
            Hit h(F(116));
            if(trip.station)trip.station->intersect(h,base,d*axis);
            if(!trip.landing&&!all(h.skin>0))tree.intersect(h,start,d);
            if(!all(h.skin>0))trip.passengers.intersect(h,start,d);
            return m.light(d)*tint*mask(power,h.skin<.5f);
        };
        V sun=source(key,keyPower,V(1.34f,1.26f,1.16f));
        V second=source(fill,fillPower,V(.24f,.164f,.088f));
        V ambient=V(.096f,.137f,.171f)*(.52f+.48f*sat(.5f-.5f*n.y*trip.side));
        return sun+second+m.albedo*ambient;
    }
    F radial(const Journey& trip,const RadialSource& source,V eye,V d,V n,
             F length,F row,F radius,F angle)const{
        const F inlet=dot(n,d);
        if(!any(inlet>0))return 1.f;
        const F along=hi(.001f,length-source.lip);
        // The small return above a diffuser sees the light from behind
        // and lies outside the downward-facing half of its chart.
        if(any((eye.y>row+source.height)&(inlet>0)))return transmitted(trip,eye,d,along);
        F power=source.open(eye,row,radius,angle,length,inlet);
        auto on=(inlet>0)&(power>0);
        if(!any(on))return power;
        const auto& moving=source.radial==innerRadius?trip.inner:trip.outer;
        const V p=eye-n*.0018f;
        F dx=radius-source.radial,dy=source.height+row-p.y;
        on=on&(moving.active(MobileAperture::column(p,row),dx,dy)|(dy<0)|(radius<.001f));
        if(any(on)){
            Hit mobile(mask(along,on));
            trip.passengers.intersect(mobile,eye,d);
            power=sel(mobile.skin>0,0,power);
        }
        return power;
    }
    V diffusers(const Journey& trip,Metal& m,V p,V n,F floor,F line,bool bounce,V energy)const{
        const V start=p+n*.0018f;
        V spread=V(p.x,0,p.z)*(1.f/hi(.00001f,line));
        F angle=bounce?F(0):RadialSource::longitude(p);
        // A circular diffuser. The closest part is specular and the
        // remote arc contributes a broad, cooler first diffuse bounce.
        V rim=spread*innerRadius+V(F(0),floor+innerY,F(0));
        V delta=rim-p;
        F distance2=hi(.012f,dot(delta,delta));
        V dir=delta*(1/sqrtF(distance2));
        F visibility=1;
        if(!bounce)visibility=radial(trip,inner,start,dir,n,sqrtF(distance2),floor,line,angle);
        F bare=m.alpha2;
        m.alpha2=hi(bare,.021f/(distance2+.18f));
        V direct=m.light(dir)*V(.926f,.901f,.849f);
        energy=energy+direct*(visibility*2.7f/(1.31f+distance2));
        V wall=spread*outerRadius+V(F(0),floor+outerY,F(0));
        V beam=unitOrZero(wall-p);
        F dist=hi(.001f,dot(wall-p,wall-p));
        F seeing=1;
        if(!bounce)seeing=radial(trip,outer,start,beam,n,sqrtF(dist),floor,line,angle);
        m.alpha2=hi(bare,.014f/(dist+.19f));
        energy=energy+m.light(beam)*V(1.48f,.562f,.173f)*(seeing*1.18f/(.84f+dist));
        m.alpha2=bare;
        return energy;
    }
    V diffuse(const Journey& trip,const Hit& hit,V p,V d,F width,V key,V fill,F keyPower,F fillPower,F altitude,bool bounce)const{
        V n=unitOrZero(hit.n);
        auto mat=[&](Finish s){return absF(hit.skin-float(1+s))<.25f;};
        V col=trip.finish.swatch(hit.skin);
        auto occupant=hit.skin>64.f;
        if(any(occupant)){
            V tint=col;
            F region=-33000.f-hit.origin;
            tint=sel(((region>-.5f)&(region<4.5f))|((region>31.5f)&(region<8223.5f)),
                     V(.669f,.428f,.307f),tint);
            tint=sel(absF(region-1)<.25f,V(.122f,.092f,.067f),tint);
            tint=sel(absF(region-2)<.25f,V(.473f,.224f,.187f),tint);
            tint=sel(absF(region-3)<.25f,V(.804f,.776f,.743f),tint);
            tint=sel(absF(region-4)<.25f,V(.104f,.108f,.091f),tint);
            col=sel(occupant,tint,col);
        }
        auto garment=occupant&((hit.origin>-32999.5f)|((hit.origin< -33006.5f)&(hit.origin> -33012.5f)));
        auto cloth=mat(weave)|mat(hide)|mat(fabric)|mat(leather)|mat(grip)|garment;
        if(any(cloth)&&!bounce){
            // Cloth moves with the limb. The seating retains its fixed
            // loom direction, even when both share one ray packet.
            V warp=sel(garment,hit.coordinates,p);
            V normal=sel(garment,hit.normal,n);
            F ax=absF(normal.x),az=absF(normal.z);
            F u=sel(ax>az,warp.z,warp.x);
            F v=sel((ax+az)<.19f,warp.z,warp.y);
            F w=hi(.000017f,width*lo(5.f,1.f/hi(.013f,-dot(n,d))));
            F a=stripes(u+.679f*v,.00293f,.42f,w);
            F b=stripes(v-.681f*u,.00243f,.51f,w);
            F noise=(a-.42f)*(.832f-b)+(b-.51f)*.147f;
            F band=stripes(u*.436f+v,.039f,.069f,w);
            F curl=smooth(.0081f,.00017f,w);
            F pigment=1.f+noise*.324f+.042f*(band-.069f);
            col=sel(cloth,col*pigment,col);
            F nap=sq(1-sat(-dot(n,d)));
            col=sel(cloth,col+V(.057f,.053f,.042f)*(nap*curl),col);
            V tangent=unitOrZero(cross(n,sel(garment,hit.chartV,V(0,1,0))));
            n=sel(cloth,unitOrZero(n+(tangent*(a-.42f)+cross(tangent,n)*(b-.51f))*(curl*.169f)),n);
        }
        auto conductor=mat(copper)|mat(aluminium)|mat(coal)|mat(brass)|mat(bolt);
        F metal=sel(conductor,F(.94f),F(.027f));
        F rough=sel(mat(aluminium),F(.229f),sel(mat(copper),F(.18f),sel(mat(bakelite)|mat(ink),F(.151f),F(.498f))));
        rough=sel(cloth,F(.727f),rough);
        auto wood=mat(walnut)|mat(reed);
        if(any(wood)){
            // Quartersawn bands, with a continuous drift through each
            // board. Integrate the narrow growth rings at a distance.
            F across=sel(mat(walnut),p.z*trip.finish.run+p.x*trip.finish.crossgrain,p.y+.043f*p.x);
            F along=sel(mat(walnut),p.x*trip.finish.run-p.z*trip.finish.crossgrain,p.x);
            F plank=floorF((across+.04f)*5.5f);
            F f=across+.01f*absF(along+.12f*plank)+.001f*along*along;
            F grain=stripes(f+.0613f*plank,.011f,.34f,width);
            F darker=frac(.7589f*plank)-.5f;
            F gap=mask(stripes(across+.04f,1.f/5.5f,.014f,width),mat(walnut));
            col=sel(wood,col*(1.06f+.229f*darker-.23f*grain-.73f*gap),col);
            rough=sel(wood,.23f+.037f*grain+.31f*gap,rough);
        }
#if __has_include("habitat-portrait.hpp")
        if(!bounce&&any(occupant)){
            F region=-33000.f-hit.origin;
            F id=floorF((hit.skin-1)*(1.f/64.f)),size=hi(.00037f,width);
            metropolis::tailoring(hit,region,id,size,col,metal,rough);
            if(metropolis::hasPortrait(region))
                metropolis::portrait(hit,id,region,size,n,col,metal,rough);
        }
#endif
        auto dark=mat(ink)|mat(bakelite);
        auto fixture=mat(pearl)|mat(cold)|mat(incandescent)|mat(signal)|mat(led)|mat(edgeLight);
        const F dash=mask(1.f,fixture);
        V lamp=sel(mat(incandescent),V(3.21f,1.58f,.52f),V(.72f,1.163f,1.40f));
        lamp=sel(mat(signal),V(.273f,1.68f,.671f),lamp);
        lamp=sel(mat(led),V(.086f,.492f,.551f),lamp);
        lamp=sel(mat(edgeLight),V(1.37f,.71f,.276f),lamp);
        Metal m(n,d,col,metal,rough,.000025f);
        m.alpha2=hi(.00008f,pow4(rough)+sq(lo(.012f,width*.1f)));
        V start=p+n*.0018f;
        if(trip.landing)return platform(trip,m,start,n,key,fill,keyPower,fillPower);
        V energy=lamp*dash,readout(0);
        if(any(mat(display))){
            readout=bounce?V(.028f,.076f,.084f):trip.dial.light(hit,width/hi(.18f,-dot(n,d)));
            if(all(mat(display)))return readout;
        }
        F floor=sel(p.y<-1.88f,F(-4.12f),F(0));
        F line=sqrtF(sq(p.x)+sq(p.z));
        energy=diffusers(trip,m,p,n,floor,line,bounce,energy);
        const V rings=energy;
        auto solar=[&](int source,V axis,F power,V tint){
            if(!any((power>.001f)&(dot(n,axis)>0)))return;
            // A solar ray from inside must leave through a window. Solve
            // against the inner cylinder before tracing a detailed shadow.
            F den=hi(.000001f,sq(axis.x)+sq(axis.z));
            F proj=p.x*axis.x+p.z*axis.z;
            F gap=sq(float(radius))-sq(line);
            F reach=(sqrtF(sq(proj)+den*gap)-proj)/den;
            F y=p.y-floor+reach*axis.y;
            F closest=lo(hi(0,-proj/den),reach);
            F offset=sq(p.x+closest*axis.x)+sq(p.z+closest*axis.z);
            // This is a conservative rejection test. Points on the
            // 1.174 m trunk may round to either side of its own radius.
            // Leave a 5 mm margin for the exact occlusion query below.
            auto window=(y>-.995f)&(y<1.864f)&(offset>1.169f*1.169f);
            auto exposed=window|(line>3.98f)|(p.y-floor>1.899f)|(p.y-floor< -1.6f);
            F light=mask(power,exposed&(dot(n,axis)>0));
            if(!any(light>.001f))return;
            F length=mask(13.f,light>.001f);
            F open=bounce?F(1):trip.indexed?
                trip.sun[source].open(sunlight,tree,trip.passengers,start,axis,length):
                transmitted(trip,start,axis,length);
            energy=energy+m.light(axis)*tint*(open*light);
        };
        solar(0,key,keyPower,V(1.72f,1.56f,1.35f));
        solar(1,fill,fillPower,V(.201f,.118f,.078f));
        // Finite blue planetary irradiance at the actual deck altitude.
        F omega=sq(float(spindle::sea)/hi(float(spindle::sea),float(spindle::sea)+altitude));
        F phase=.079f+.921f*sat(.5f+.5f*key.y);
        F daylight=omega*sat(.5f-.5f*n.y)*phase;
        V irradiance=mix(V(.109f,.074f,.052f),V(.074f,.124f,.162f),sat(.51f+.49f*n.y));
        V sky=V(.107f,.269f,.47f)*daylight;
        F contact=smooth(.98f,1.81f,line)*smooth(-1.707f,-1.34f,p.y-floor);
        V bounceLight=V(.248f,.151f,.077f)*(.18f+.36f*sat(n.y));
        energy=energy+m.albedo*(irradiance+sky+bounceLight)*((.16f+.84f*m.nonmetal)*(.68f+.32f*contact));
        // Brushed metal catches a broad reflection of the illuminated
        // ceiling and the floor, beyond the two small local sources.
        V returnRay=d-n*(2*dot(d,n));
        V ambient=mix(V(.046f,.025f,.016f),V(.169f,.197f,.201f),sat(.51f+.49f*returnRay.y));
        energy=energy+ambient*m.f0*(.46f+.22f*contact);
        const auto shiny=((conductor|wood|dark)&(rough<.455f))|mat(brass);
        if(!bounce&&any(shiny)){
            V r=d-n*(2*dot(n,d));
            Hit paired(mask(14.f,shiny));
            mirrors.cast(tree,paired,start,r);
            trip.passengers.intersect(paired,start,r);
            V refl=sky*1.62f+irradiance*.15f;
            if(any((paired.skin>0)&shiny)){
                V q=start+r*paired.t;
                refl=sel(paired.skin>0,diffuse(trip,paired,q,r,width+.013f,key,fill,keyPower,fillPower,altitude,true),refl);
            }
            // Integrate unresolved glints into the rough lobe. A narrow
            // specular spike on a reflected screw must not become an
            // entire bright stripe along a cylindrical handrail.
            refl=refl*(1.f/(1.f+maxComp(refl)*(.39f+2.56f*rough)));
            // A detector cell covers a finite arc on a round strut.
            // Integrate toward the broad ceiling/floor irradiance
            // once that arc spans about two degrees of surface normal.
            auto cylinder=(absF(hit.kind-1)<.25f)&(absF(hit.normal.y)<.2f);
            F arc=mask(width/(hi(.14f,m.nv)*hi(.002f,hit.extents.x)),cylinder);
            refl=mix(ambient*.82f,refl,1.f/(1.f+sq(arc*28.f)));
            energy=energy+schlick(m.f0,m.nv)*refl*mask(1.f-rough,shiny);
        }
        // A passenger crossing the pressure seal progressively receives
        // station light. The gate-side and shoe-side poses share this
        // very same transfer even when the controller changes owner.
        if(trip.station&&any(occupant&(line>3.74f))){
            V outside=platform(trip,m,start,n,key,fill,keyPower,fillPower);
            // Retain the direct, occlusion-tested light from inside
            // while the traveller is visible through the open gate.
            if(!bounce)outside=outside+rings*float(trip.lock.gate);
            energy=mix(energy,outside,mask(smooth(3.74f,4.52f,line),occupant));
        }
        return sel(mat(display),readout,energy);
    }
    inline void first(const Journey& trip,Hit& h,V eye,V d)const{
        if(!trip.landing)tree.intersect<true>(h,eye,d);
        trip.passengers.intersect<true>(h,eye,d);
    }
    template<class Exterior>
    void draw(const Journey& trip,V eye,V d,F width,F altitude,V sun,V amber,F keyPower,F fillPower,V& color,F& depth,Exterior&& outside,const Hit* prior=nullptr)const{
        Hit fresh(hi(0,depth*1.e6f));
        if(!prior)first(trip,fresh,eye,d);
        const Hit& h=prior?*prior:fresh;
        V surface=eye+d*h.t;
        if(any((h.skin<.5f)|(sq(surface.x)+sq(surface.z)>float(radius*radius-.0001))))outside();
        auto visible=(h.skin>0)&(h.t<depth*1.e6f);
        if(any(visible)){
            V linear=diffuse(trip,h,surface,d,width*h.t,sun,amber,keyPower,fillPower,altitude,false);
            color=sel(visible,displayMetal(linear),color);
            depth=sel(visible,h.t*1.e-6f,depth);
        }
        if(trip.landing)return;
        // Laminated window. Transmission preserves the actual cable,
        // ascending cars, the planet and stars traced by the world pass.
        // Specular reflection traces from the cylindrical inner face.
        F den=hi(1.e-8f,sq(d.x)+sq(d.z));
        F a=eye.x*d.x+eye.z*d.z;
        F offset=sq(eye.x)+sq(eye.z)-float(radius*radius);
        F discriminant=a*a-den*offset;
        F t=(sel(offset<0,F(1),F(-1))*sqrtF(hi(0,discriminant))-a)/den;
        F z=eye.y+d.y*t;
        F row=sel(z<-1.88f,z+float(pitch),z);
        auto pane=(t>.008f)&(t<depth*1.e6f)&(row>-.995f)&(row<1.864f)&(discriminant>0);
        if(trip.lock.gate>0){
            F across=absF((eye.x+d.x*t)*.92387953f-(eye.z+d.z*t)*.38268343f);
            pane=pane&((across>float(.691*trip.lock.gate))|(row>.781f));
        }
        if(!any(pane))return;
        V p=eye+d*mask(t,pane);
        V n=unitOrZero(V(p.x,0,p.z))*sel(offset<0,F(-1),F(1));
        V r=d-n*(2*dot(n,d)),start=p+n*.002f;
        Hit spec(mask(13.f,pane));
        mirrors.cast(tree,spec,start,r);
        trip.passengers.intersect(spec,start,r);
        V reflection(0);
        if(any(pane&(spec.skin>0))){
            V q=start+r*spec.t;
            V energy=diffuse(trip,spec,q,r,width*(t+spec.t),sun,amber,keyPower,fillPower,altitude,true);
            reflection=sel(spec.skin>0,energy,V(0));
        }
        F fresnel=.009f+.991f*pow5(1-sat(-dot(n,d)));
        V view=color*color*V(.925f,.962f,.97f);
        color=sel(pane,sqrt3(mix(view,reflection,fresnel)),color);
    }
};
}
