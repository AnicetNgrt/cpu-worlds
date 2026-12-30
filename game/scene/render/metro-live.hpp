#pragma once
#include "parts.hpp"
#include "retirement.hpp"
#include "city-yard.hpp"
#include "metro-circulator.hpp"
#include "citizens.hpp"
#include "habitat-crew.hpp"
#include "metro-saloon.hpp"
#include "metro-flux.hpp"
#include <unordered_map>
#include <functional>
#include <memory>
#include <mutex>

namespace peri::metropolis::metro {
using colonies::Pt;
using civic::Kind;
using civic::traffic::Stamp;
using yard::Kit;
using yard::Axes;

struct Unit {
    Pt p;
    double yaw,grade,length;
    uint32_t id;
    Kind kind;
    float speed,cycle,load;
    int side;
    double seconds,perceived;
    // A rail carriage or an articulated body is shared by the camera,
    // reflection and all stellar tiles of its exact shutter instant.
    struct Pose {
        std::once_flag ready,light;
        std::vector<colonies::Form> parts;
        std::shared_ptr<const RailLight::Bundle> field;
    };
    std::shared_ptr<Pose> pose;
    civic::Action activity=civic::Action::Travel;
    float seatHeight=.444f;
    Gesture gesture{};
    bool indoor=false;
    bool reversed=false;
    // Passenger yaw after grade. A four-wheel road chassis uses this
    // slot for its signed curvature instead. The two left wheel phases
    // share cycle and the other pair share load.
    union {float bearing=0;float curvature;};
    // A guideway takes one snapshot per world clock. Nearby cameras
    // and shadow passes may share this local car. Neither eye position
    // nor crop can displace an actor. A changed shutter, doorway opening,
    // occupancy or avatar-detail bin issues a new immutable pose.
    std::shared_ptr<Pose> cabin(int world)const{
        struct Directory {
            std::mutex guard;
            uint32_t line=0;
            int bin=0,world=-1;
            double instant=0,span=0;
            float aperture=0,occupied=0;
            std::weak_ptr<Pose> present;
        };
        static std::array<Directory,257> store;
        // The seating detail changes independently of the car shell.
        // Two eyes may share a shutter only within both sets of grades.
        int tier=perceived<4.7?0:perceived<11?1:perceived<29?2:perceived<44?3:
                 perceived<78?4:perceived<103?5:perceived<=118.?6:7;
        auto& bank=store[(id+world*127u+unsigned(tier)*17u)%store.size()];
        std::lock_guard<std::mutex> hold(bank.guard);
        if(bank.world==world&&bank.line==id&&bank.bin==tier&&bank.instant==seconds&&
           bank.span==length&&bank.aperture==cycle&&bank.occupied==load)
            if(auto q=bank.present.lock())return q;
        auto fresh=std::make_shared<Pose>();
        bank.instant=seconds;bank.line=id;bank.bin=tier;bank.world=world;bank.span=length;
        bank.aperture=cycle;bank.occupied=load;bank.present=fresh;
        return fresh;
    }
    static constexpr int paint[9]={enameled,rust,iron,basalt,patina,obsidian,limestone,bronze,saffron};
    void train(Kit& out,Axes frame,int level,int coat)const{
        // Reversible guided car. The deck, sliding pockets, bay positions
        // and interior all use the same local datum as the arrival ramp.
        double l=length*.5;
        int line=id%4==0?int(highViz):id%4==1?int(ocher):id%4==2?patina:brick;
        int pearly=id%5==1?int(polymer):int(enameled);
        out.box(frame,gunmetal,{0,.17,0},{length-.81,.321,1.725});
        out.box(frame,footway,{0,.352,0},{length-.281,.124,2.173});
        out.box(frame,pearly,{0,2.543,0},{length-.312,.244,2.237});
        out.box(frame,iron,{0,2.703,0},{length-1.11,.108,1.84});
        int n=int((length-8.28)/1.406)+1;
        double spacing=(length-8.28)/n;
        for(int s:{-1,1}){
            auto home=frame.yaw(s*plan::tau*.25);
            // Sloped end shield and anti-climber beam. The leading and
            // trailing pressure doors remain fixed when a car reverses.
            out.loft(home,coat,{l-1.031,0,.81,1.117,.485,.184},{l,0,.728,.869,.364,.286});
            out.loft(home,visor,{l-.94,0,1.75,1.107,.694,.158},{l-.411,0,1.72,.968,.556,.217});
            auto brow=home.shift({0,1.68,l-.231}).pitch(-.375);
            out.box(brow,visor,{0,0,0},{1.795,1.34,.059});
            out.loft(home,pearly,{l-.88,0,2.512,1.088,.164,.243},{l-.38,0,2.343,.894,.08,.327});
            out.box(home,iron,{0,.572,l-.018},{1.602,.097,.192});
            out.box(home,obsidian,{0,.895,l-.002},{1.588,.183,.072});
            for(int k:{-1,1}){
                out.box(home,polymer,{k*.543,.913,l+.039},{.414,.066,.059});
                out.parts.back().origin=Carriage::code((s<0)==reversed?Carriage::headlight:Carriage::taillight);
                out.box(brow,coat,{k*.891,0,.007},{.089,1.39,.067});
            }
            auto wall=frame.shift({0,0,s*1.082});
            out.box(wall,coat,{0,.816,0},{length-7.03,.921,.128});
            out.box(wall,line,{0,1.14,.073*s},{length-7.11,.158,.041});
            if(s==-side)out.box(wall,coat,{0,.779,0},{length-1.57,.839,.109});
            out.box(wall,gunmetal,{0,2.337,0},{length-1.423,.196,.12});
            out.box(wall,pearly,{0,2.461,.047*s},{length-1.96,.122,.069});
            if(!level){
                out.box(wall,visor,{0,1.75,0},{length-1.626,.998,.076});
            }else{
                // Recessed load-bearing mullions, with sight lines
                // through the seating bay to the other side of the car.
                out.box(wall,visor,{0,1.306,0},{length-5.892,.157,.075});
                out.box(wall,visor,{0,2.162,0},{length-1.833,.217,.078});
                for(int j=0;j<=n;j++){
                    double x=(j-n*.5)*spacing;
                    out.box(wall,seal,{x,1.721,0},{.121,1.158,.144});
                    out.box(wall,iron,{x,1.733,s*.073},{.08,1.075,.068});
                }
                out.box(wall,coat,{0,.453,s*.009},{length-.952,.116,.147});
                out.box(wall,seal,{0,1.241,s*.022},{length-7.058,.061,.123});
                out.box(wall,warm,{0,2.305,-.235*s},{length-1.986,.088,.106});
                if(level>=2)for(int j=0;j<n;j++){
                    double x=(j+.5-n*.5)*spacing;
                    out.box(frame,legwear,{x,.686,s*.761},{spacing-.089,.149,.452});
                    out.box(frame,band,{x,.983,s*.92},{spacing-.121,.636,.109});
                    auto light=civic::traffic::variant(id+2699*(2*j+(s>0)));
                    if(float(light&255)<load*255.f){
                        out.oval(frame,light%3?sleeve:highViz,{x,1.081,s*.715},{.43,.626,.355});
                        out.oval(frame,visorRim,{x,1.487,s*.651},{.242,.312,.227});
                        if(level>2){
                            out.oval(frame,visor,{x,1.491,s*.588},{.225,.188,.19});
                            out.shaft(frame,iron,{x,1.44,.63*s},{x,1.244,.683*s},.073);
                            for(int k:{-1,1})
                                out.shaft(frame,band,{x+k*.198,1.2,.721*s},{x+k*.207,.78,.536*s},.073);
                        }
                    }
                }
            }
            if(level>=1){
                out.box(brow,seal,{0,-.583,.037},{1.792,.091,.072});
                out.box(brow,warm,{0,.558,.034},{.94,.054,.047});
                out.box(home,iron,{0,.367,l-.21},{.799,.193,.342});
                out.box(home,bronze,{0,.352,l-.029},{.298,.162,.213});
                out.box(home,iron,{0,.174,l-1.71},{1.569,.29,1.981});
                out.box(home,vent,{0,2.774,l-2.24},{1.14,.153,2.168});
            }
            if(level>=2){
                for(int k:{-1,1}){
                    out.box(home,iron,{k*.726,2.81,l-2.24},{.111,.131,2.279});
                    out.box(home,iron,{k*.89,.613,l-.458},{.118,.16,.651});
                    out.box(home,stop,{k*.852,.997,l-.071},{.061,.071,.074});
                    out.shaft(home,gunmetal,{-.62,.164,l-1.71+k*.62},{.62,.164,l-1.71+k*.62},.16);
                    out.box(home,vent,{k*.744,.2,l-1.724},{.179,.247,1.765});
                    if(level>2){
                        out.shaft(brow,seal,{k*.651,-.521,.096},{k*.43,-.11,.096},.022);
                        out.box(brow,gunmetal,{k*.437,-.098,.091},{.771,.04,.031});
                        out.box(home,polymer,{k*.641,.824,l+.053},{.284,.026,.031});
                    }
                }
                out.box(home,seal,{0,2.338,l-.41},{.866,.084,.144});
                out.box(home,line,{0,1.034,l+.008},{.754,.076,.033});
            }
        }
        // Apertures slide clear of both doorways. Continuity of the
        // plinth and glazing does not depend on the angle of approach.
        for(int end:{-1,1}){
            double x=end*(l-2.49);
            auto door=frame.shift({x,0,side*1.138});
            out.box(door,footway,{0,.375,side*.206},{1.72,.075,.52});
            out.box(door,cycle<.85f?stop:cool,{0,2.467,0},{1.49,.117,.077});
            for(int h:{-1,1}){
                double slide=h*(.375+.706*cycle);
                out.box(door,pearly,{slide,.876,side*.074},{.738,.932,.074});
                out.box(door,visor,{slide,1.743,side*.074},{.738,.809,.074});
                out.box(door,coat,{slide,2.257,side*.074},{.738,.233,.074});
                out.box(door,seal,{h*.768,1.412,0},{.076,1.967,.084});
                if(level>=2){
                    out.box(door,line,{slide,1.32,side*.129},{.717,.097,.025});
                    out.box(door,gunmetal,{slide-h*.334,1.43,.113*side},{.037,1.959,.047});
                    out.box(door,coat,{h*1.106,1.319,-.061*side},{.578,1.976,.078});
                    out.shaft(door,bronze,{h*.738,.429,-.222*side},{h*.738,2.399,-.222*side},.029);
                    out.box(door,polymer,{h*.923,1.25,side*.046},{.083,.139,.036});
                }
            }
        }
        out.box(frame,iron,{0,2.786,0},{length-6.2,.092,.927});
    }
    void feeder(Kit& out,Axes frame,int level,int coat)const{
        bool bus=kind==Kind::Bus,goods=kind==Kind::Freight;
        double l=length*.5,h=bus?2.45:goods?2.26:1.75;
        auto hub=[&](double x,int s){
            auto a=frame.shift({x,.322,Circulator::wheel*s});
            if(side==1&&curvature!=0.)
                a=a.yaw(-std::atan2(x*curvature,1.-s*Circulator::wheel*curvature));
            return a;
        };
        uint32_t style=civic::traffic::variant(id+1417);
        int stripe=style%3==0?highViz:(style%3==1?ocher:polymer);
        double slope=bus?.204:.365+.086*double(style%4);
        double end=l-.726;
        double waist=bus?1.054:.984;
        auto vehicle=frame.yaw(plan::tau*.25);
        auto facing=vehicle;
        auto tail=frame.yaw(-plan::tau*.25);
        auto hood=[&](Axes a,int skin,double z,double alpha,Pt p,Pt half){
            out.box(a.shift({0,0,z}).pitch(alpha),skin,p,half);
        };
        // Full-width, structurally separate sill, glazed passenger cabin
        // and rain gutter. The cap tapers fore and aft into crash cells.
        out.loft(vehicle,gunmetal,{-l+.21,0,.397,.771,.138,.187},{l-.241,0,.366,.788,.117,.146});
        out.skin(vehicle,coat,{
            {-l,0,.585,.754,.203,.213},{-l+.26,0,.628,.91,.342,.197},
            {end,0,.623,.911,waist-.622,.149},
            {l-.137,0,.64,.852,.244,.21},{l,0,.652,.716,.137,.242}});
        double z1=l-.313-slope*.66;
        if(!goods){
            out.skin(vehicle,visor,{
                {-l+.091,0,.5*(waist+h-.149),.799,.5*(h-waist-.199),.192},
                {-l+.274,0,.5*(waist+h-.103),.891,.5*(h-waist-.081),.143},
                {z1-.083,0,.5*(waist+h-.097),.877,.5*(h-waist-.059),.125},
                {z1+.161,0,(waist+h-.195)*.5,.841,(h-waist-.148)*.5,.159}});
            out.loft(vehicle,coat,{-l+.134,0,h-.096,.849,.092,.408},
                                  {z1+.208,0,h-.091,.85,.091,.421});
        }else{
            out.loft(vehicle,iron,{-l+.075,0,1.386,.935,.958,.098},{.688,0,1.387,.931,.957,.092});
            out.loft(vehicle,visor,{.699,0,1.497,.858,.519,.114},{z1+.161,0,1.429,.862,.552,.12});
            out.loft(vehicle,coat,{.671,0,2.104,.881,.148,.36},{z1+.223,0,2.048,.116+.742,.121,.442});
            h=2.118;
        }
        // Inclined laminated screen, recessed grille and paired beams.
        const double a=(h-.102)-.865,c=std::sqrt(a*a+slope*slope);
        auto glass=vehicle.shift({0,.865+.5*a,z1+.104+.5*slope}).pitch(-std::atan(slope/a));
        out.box(glass,visor,{0,0,0},{1.59,c,.049});
        out.loft(vehicle,obsidian,{l-.191,0,.711,.803,.179,.213},{l+.048,0,.67,.727,.099,.321});
        for(int s:{-1,1}){
            out.box(glass,coat,{s*.81,0,.008},{.076,c+.045,.085});
            out.box(vehicle,polymer,{s*.516,.731,l+.048},{.336,.052,.044});
            out.parts.back().origin=Carriage::code(Carriage::roadlight);
            out.box(tail,polymer,{s*.655,.712,l+.002},{.142,.166,.046});
            out.parts.back().origin=Carriage::code(Carriage::taillight);
            for(int j:{-1,1}){
                const double axle=j*(l-.807);
                if(side==1)out.shaft(hub(axle,s),seal,{0,0,-.110*s},{0,0,.110*s},.32);
                else out.shaft(frame,seal,{axle,.322,.716*s},{axle,.322,.936*s},.32);
            }
        }
        if(!level)return;
        out.box(vehicle,gunmetal,{0,.451,l-.052},{1.488,.138,.185});
        for(int s:{-1,1}){
            auto a=frame.shift({0,0,s*.899});
            out.box(a,iron,{-.13,.961,0},{length-.71,.066,.056});
            out.box(a,stripe,{-.028,.574,0},{length-.796,.089,.059});
            int n=goods?2:bus?6:3;
            double back=goods?.741:-l+.303;
            for(int k=0;k<=n;k++){
                double x=back+(z1-back)*double(k)/n;
                out.box(a,coat,{x,.5*(h+.868),-.025*s},{.087,h-.901,.089});
                if(level>1&&k<n){
                    out.box(a,seal,{x-.068,.708,.012*s},{.014,.436,.034});
                    out.box(a,iron,{x+.146,.878,.026*s},{.192,.048,.045});
                }
            }
            if(goods&&level>=2){
                int n=style%2?7:4;
                for(int j=0;j<=n;j++){
                    double x=-l+.154+(.575+l-.154)*double(j)/n;
                    out.box(a,j==0||j==n?stripe:gunmetal,{x,1.601,s*.061},{.078,1.42,.09});
                }
                out.box(a,stripe,{-.941,1.202,s*.084},{2.829,.156,.068});
            }
            for(int j:{-1,1}){
                const double x=j*(l-.807);
                auto axle=side==1?hub(x,s).shift({0,0,.123*s}):frame.shift({x,.322,.949*s});
                out.shaft(axle,iron,{0,0,-.021*s},{0,0,.008*s},.246);
                out.shaft(axle,bronze,{0,0,.007*s},{0,0,.022*s},.13);
                if(level>2){
                    double phase=side==1&&s>0?load:cycle;
                    for(int i=0;i<6;i++)out.box(axle.roll(i*plan::tau/6.-phase*plan::tau),gunmetal,
                         {0,.156,.014*s},{.068,.174,.017});
                    out.shaft(axle,seal,{0,0,.015*s},{0,0,.031*s},.055);
                    for(int k=0;k<8;k++){
                        // Centre the mudguard on the top half of the
                        // wheel. The lower half is exposed to the road.
                        double a=(k-3.5)*plan::tau/16.;
                        out.box(axle.roll(a),coat,{0,.366,-.024*s},{.162,.052,.162});
                    }
                }
            }
            if(level>=2){
                out.box(a,gunmetal,{z1+.078,1.214,.081*s},{.148,.091,.24});
                out.box(a,coat,{z1+.132,1.341,.225*s},{.174,.268,.133});
                out.box(a,visor,{z1+.044,1.342,.228*s},{.018,.223,.118});
                out.box(vehicle,reflector,{s*.556,.534,l+.028},{.225,.057,.063});
                out.box(vehicle,visorRim,{s*.718,.848,l-.118},{.162,.119,.201});
                out.box(tail,stop,{s*.681,1.024,l-.084},{.093,.439,.132});
            }
        }
        if(level>=2){
            hood(facing,gunmetal,l+.064,0,{0,.582,0},{.527,.119,.041});
            hood(facing,polymer,l+.089,0,{0,.594,0},{.354,.074,.006});
            out.box(glass,seal,{0,-c*.441,.042},{1.584,.096,.073});
            auto crown=vehicle.shift({0,h+.062,goods?1.21:-.387});
            out.box(crown,gunmetal,{0,0,0},{1.14,.122,goods?.724:1.746});
            out.box(crown,vent,{0,.094,.084},{.887,.113,goods?.63:1.265});
            out.box(crown,coat,{0,.061,-.144},{1.165,.049,.102});
            if(bus)out.box(glass,warm,{0,.396*c,.031},{.768,.065,.028});
        }
        if(level>=3){
            for(int i=0;i<7;i++)
                out.box(vehicle,seal,{(i-3)*.116,.681,l+.072},{.081,.018,.012});
            for(int i:{-1,1}){
                out.shaft(glass,iron,{i*.341,-c*.45,.072},{i*.341+.146,-c*.36,.075},.011);
                out.box(glass.yaw(0),seal,{i*.341+.069,-c*.361,.075},{.49,.018,.019});
                out.box(tail,polymer,{i*.31,.547,l+.031},{.39,.078,.057});
            }
        }
    }
    void walk(Kit& out,Axes frame,bool suit)const{
        // The first pass writes directly into its reserved page or
        // shadow buffer. Retain one tightly sized local copy for other
        // tiles, with no accumulation of world-coordinate subtraction.
        const auto first=out.parts.size();
        bool built=false;
        auto emit=[&]{
            articulate(out,frame,suit);
            built=true;
            if(pose)pose->parts.assign(out.parts.begin()+first,out.parts.end());
        };
        if(!pose)emit();
        else std::call_once(pose->ready,emit);
        if(!built)out.parts.insert(out.parts.end(),pose->parts.begin(),pose->parts.end());
        for(size_t i=first;i<out.parts.size();i++)out.parts[i].mid=out.parts[i].mid+frame.base;
    }
    void articulate(Kit& out,Axes frame,bool suit)const{
        auto point=[](Pt a){return civic::Point{float(a.x),float(a.y),float(a.z)};};
        civic::Actor subject;
        subject.id=id;subject.kind=Kind::Person;
        subject.action=activity;
        subject.variant=civic::traffic::variant(id);
        subject.gait=cycle;subject.speed=speed;subject.phase=load;
        // The rig works locally so the body keeps its sub-millimetre
        // details even when its deck is 30 km from the capital datum.
        subject.forward=point(frame.x);
        subject.up=point(frame.y);
        Crew town;
        town.parts.swap(out.parts);
        size_t first=town.parts.size();
        double range=perceived;
        if(suit&&!indoor)town.person(subject,seconds,{range,0,0},true,seatHeight,gesture);
        else town.citizen(subject,seconds,{range,0,0},seatHeight,gesture);
        for(size_t i=first;i<town.parts.size();i++){
            auto& shape=town.parts[i];
            // Reversible through signed page transitions, including
            // the expression snapshot and garment dye.
            if(shape.origin<=-33000.f)shape.origin=5300000.f+(-33000.f-shape.origin);
            else shape.origin=5300016.f;
        }
        out.parts.swap(town.parts);
    }
    // Both strip-light charts and the primary mesh start with the same
    // local forms. A light query never needs a second transformed copy.
    const std::vector<colonies::Form>& saloon(Kit& local,unsigned level,int body)const{
        auto build=[&]{
            local.identity=int((id&32767)+1);
            int use=perceived<44?4:perceived<103?3:perceived<187?2:std::min(int(level),1);
            int colour=paint[civic::traffic::variant(id+uint32_t(body*7361))%9];
            Saloon{local,length*.5,cycle,load,seconds,perceived,id,side,body,use,colour}.build();
        };
        if(!pose){build();return local.parts;}
        std::call_once(pose->ready,[&]{build();pose->parts.swap(local.parts);});
        return pose->parts;
    }
    IN_TOWN void draw(Kit& out,Pt origin,unsigned level,int body)const
#ifdef PART_TOWN
    {
        int previous=out.identity;
        out.identity=int((id&32767)+1);
        auto frame=Axes{p-origin}.yaw(yaw).roll(grade);
        auto first=out.parts.size();
        int colour=paint[civic::traffic::variant(id+uint32_t(body*7361))%9];
        if(kind==Kind::Shuttle&&std::abs(side)==4){
            bool train=(id&0x40000000u)!=0;
            tenancy::QuayBank gate{length,train,train?5.36:4.08,id&0x3fffffffu,side/4};
            gate.moving(out,frame,seconds,level);
            out.identity=previous;
            return;
        }
        if(kind==Kind::Shuttle&&side){
            // Platforms keep their own hardware and station users.
            // Every rider's body is drawn once by its personal unit.
            if(std::abs(side)==2)
                conurbation::Incline::gate(out,frame,side/2,level,cycle,load);
            else conurbation::Incline::car(out,frame,grade,side,level,colour,visor,cycle);
            for(auto n=first;n<out.parts.size();++n)
                if((out.parts[n].skin&63)!=letter)out.parts[n].origin=5300020.f;
            out.identity=previous;
            return;
        }
        if(kind==Kind::Tram&&(Saloon::policy()&1)){
            // Relative coefficients keep camera and absolute shadow casts
            // on the same local curve. The unit belongs to a single eye
            // and world instant, irrespective of how many cuts read it.
            auto place=[&](colonies::Form& f){
                // Exchange the two lamp circuits on a reversing car.
                // Keep the shared body and the door side fixed.
                if(f.origin==Carriage::code(Carriage::headlight)&&(f.mid.x<0)!=reversed)
                    f.origin=Carriage::code(Carriage::taillight);
                f.mid=frame.at(f.mid);f.u=frame.dir(f.u);f.v=frame.dir(f.v);f.w=frame.dir(f.w);
            };
            if(!pose){
                // Local forms appended to this output are private to it.
                saloon(out,level,body);
                for(auto n=first;n<out.parts.size();++n)place(out.parts[n]);
            }else{
                Kit local;
                const auto& cabin=saloon(local,level,body);
                if(out.parts.capacity()<first+cabin.size())
                    out.parts.reserve(std::max(out.parts.capacity()*2,first+cabin.size()));
                for(auto f:cabin){
                    place(f);out.parts.push_back(f);
                }
            }
            out.identity=previous;
            return;
        }
        if(kind==Kind::Tram)train(out,frame,level,colour);
        else if(kind==Kind::Person){
            // On a crossfall, turn about the pavement normal. Yawing
            // first would pitch each heel off the ramp in the hairpin.
            if(side==3)frame=frame.yaw(length);
            if(bearing!=0)frame=frame.yaw(bearing);
            walk(out,frame,body!=0);
        }
        else feeder(out,frame,level,colour);
        unsigned marker=5300020u;
        if(kind!=Kind::Person)for(auto n=first;n<out.parts.size();++n)
            if(!Carriage::lamp(out.parts[n].origin))out.parts[n].origin=float(marker);
        out.identity=previous;
    }
#else
    ;
#endif
};
struct Board {
    using Group=std::vector<Unit>;
    std::unordered_map<uint64_t,Group> visible;
    std::unordered_map<uint64_t,Group> tenants;
    // Large planetary districts materialize the same roster for a
    // shadow, a reflection or a primary ray on first demand.
    struct District {
        virtual bool limit(unsigned,const Parcel&,Pt&,Pt&)const{return false;}
        // A temporary view can emit the distant road layer without
        // retaining an expanded board. Real traffic and close people
        // still need the permanent group of the current shutter.
        virtual bool direct(unsigned,const Parcel&)const{return false;}
        virtual bool pavement(const Parcel&,Pt&)const{return false;}
        virtual void pedestrians(Kit&,const Parcel&)const{}
        virtual const Group* find(const Parcel&)const=0;
        virtual ~District()=default;
    };
    std::shared_ptr<const District> local;
    static int policy(){return Saloon::policy();}
    static unsigned routePolicy(){
        static const unsigned bits=[]{
            const char* p=std::getenv("PERI_TRANSIT_PAGES");
            return p?unsigned(std::atoi(p)&3):0u;
        }();
        return bits;
    }
    // Snapshot IDs are ordered by kind and stable identity. Index the
    // pedestrian prefix once for the two possible lane choices. Every
    // shutter keeps the endpoint data alive until its last query retires.
    struct Roster {
        static constexpr unsigned none=~0u;
        struct Ticket {unsigned left,right,next[2];};
        std::vector<Stamp> past,present;
        std::vector<Ticket> people;
        std::vector<unsigned> first[2];
        using Frame=civic::traffic::Frame;
        static unsigned prefix(const Frame& f){
            static_assert(unsigned(Kind::Person)==0);
            auto it=std::lower_bound(f.people.begin(),f.people.end(),1u<<28,
                [](const Stamp& a,unsigned tag){return a.tag<tag;});
            return unsigned(it-f.people.begin());
        }
        explicit Roster(const Frame& a,const Frame& b,unsigned na,unsigned nb,size_t lanes):
            past(a.people.begin(),a.people.begin()+na),present(b.people.begin(),b.people.begin()+nb){
            first[0].assign(lanes,none);first[1].assign(lanes,none);
            people.reserve(std::max(na,nb));
            // Prepending in reverse stable-ID order reproduces the forward
            // merge, including births, departures and a change of lane.
            while(na||nb){
                auto u=na?past[na-1].tag:0u,v=nb?present[nb-1].tag:0u;
                const bool left=na&&(!nb||u>=v),right=nb&&(!na||v>=u);
                auto i=left?--na:none,j=right?--nb:none;
                Ticket row{i,j,{none,none}};
                unsigned l=i==none?present[j].lane:past[i].lane;
                unsigned r=j==none?l:present[j].lane;
                for(int s=0;s<2;s++){
                    auto x=s?r:l;
                    if(x>=lanes)continue;
                    row.next[s]=first[s][x];first[s][x]=unsigned(people.size());
                }
                people.push_back(row);
            }
        }
        static std::shared_ptr<const Roster> acquire(int body,const Frame& a,const Frame& b,size_t lanes){
            unsigned na=prefix(a),nb=prefix(b);
            if(!na&&!nb)return {};
            struct Index{std::mutex guard;std::shared_ptr<const Roster> roster;};
            static std::array<Index,5> cities;
            auto& base=cities[unsigned(body)%cities.size()];
            std::lock_guard<std::mutex> hold(base.guard);
            auto& p=base.roster;
            // A sequence number can be repeated after an interest change.
            // Compare just the immutable indexed prefixes, byte for byte.
            auto same=[](const std::vector<Stamp>& saved,const Frame& f,unsigned n){
                return saved.size()==n&&(!n||!std::memcmp(saved.data(),f.people.data(),n*sizeof(Stamp)));
            };
            if(!p||p->first[0].size()!=lanes||!same(p->past,a,na)||!same(p->present,b,nb))
                p=std::make_shared<Roster>(a,b,na,nb,lanes);
            return p;
        }
    };
    struct Route {
        std::once_flag ready;
        std::vector<Group> parts;
        Group& operator[](uint64_t page){
            unsigned slot=unsigned(page>>32);
            if(slot>=parts.size())parts.resize(slot+1);
            return parts[slot];
        }
    };
    struct Walkers {
        std::shared_ptr<const Roster> roster;
        unsigned side;
        std::unique_ptr<Route[]> routes;
        std::function<void(Route&,unsigned)> prepare;
        Walkers(std::shared_ptr<const Roster> p,unsigned k):
            roster(std::move(p)),side(k),routes(new Route[roster->first[k].size()]){}
    };
    std::shared_ptr<Walkers> walkers;
    const Group* platform(uint64_t page)const{
        auto lane=unsigned(page),segment=unsigned(page>>32);
        if(walkers){
            const auto& first=walkers->roster->first[walkers->side];
            if(lane<first.size()&&first[lane]!=Roster::none){
                auto& row=walkers->routes[lane];
                std::call_once(row.ready,[&]{
                    walkers->prepare(row,lane);
                    // Residents precede vehicles, transfers and peers in
                    // the original stable merge. Keep every tie identical.
                    for(unsigned j=0;j<row.parts.size();j++)if(!row.parts[j].empty()){
                        auto at=visible.find(civil::address(lane,j));
                        if(at!=visible.end())row.parts[j].insert(row.parts[j].end(),at->second.begin(),at->second.end());
                    }
                });
                if(segment<row.parts.size()&&!row.parts[segment].empty())return &row.parts[segment];
            }
        }
        auto it=visible.find(page);
        return it==visible.end()?nullptr:&it->second;
    }


    const Unit* closest(Pt eye,bool* tie=nullptr)const{
        if(!(policy()&4))return nullptr;
        const Unit* best=nullptr;
        double distance=1.e10;
        for(auto& bin:visible)for(auto& car:bin.second){
            if(car.kind!=Kind::Tram||!car.pose)continue;
            auto at=Axes{car.p}.yaw(car.yaw).roll(car.grade);
            auto delta=eye-car.p;
            double near=std::max(0.,std::abs(delta.dp(at.x))-car.length*.5);
            double d=near*near+std::pow(delta.dp(at.y)-1.4,2)+std::pow(delta.dp(at.z),2);
            if(d<distance&&(d<625.)){best=&car;distance=d;if(tie)*tie=false;}
            else if(tie&&best&&d==distance)*tie=true;
        }
        return best;
    }
    static constexpr uint64_t roadMask=uint64_t(1)<<63;
    // A transfer can span two traffic pages. Select by physical deck
    // coordinates so the shadows cross the joint with the passenger.
    void casters(const Unit& car,const Axes& frame,int body,Kit& out)const{
        const auto local=[&](Pt p){return Pt{p.dp(frame.x),p.dp(frame.y),p.dp(frame.z)};};
        for(const auto& bin:visible)for(const auto& rider:bin.second){
            if(!rider.indoor||rider.kind!=Kind::Person)continue;
            auto p=local(rider.p-car.p);
            if(std::abs(p.x)>car.length*.5+.85||std::abs(p.y-Saloon::floor)>.35||
               std::abs(p.z)>(car.cycle>.001f?3.81:2.08))continue;
            rider.draw(out,car.p,4,body);
        }
        for(auto& f:out.parts){
            f.mid=local(f.mid);f.u=local(f.u);f.v=local(f.v);f.w=local(f.w);
        }
    }
    // Keep an individual with the same rig and chart through the sill.
    // A platform passenger belongs to the platform's own page even when
    // their carriage and its page have travelled across the city.
    Unit& person(uint64_t page,Pt position,double yaw,double grade,double bearing,
                unsigned id,double distance,double velocity,Pt eye,double zoom,double t){
        const double range=(position-eye).size()*920./zoom;
        // Keep gait phase monotone when slowing down. Dividing the
        // accumulated distance by a changing stride reverses the feet.
        constexpr double step=1.36;
        const float phase=float((civic::traffic::variant(id)&255u)/256.);
        auto& rider=visible[page].emplace_back(Unit{position,yaw,grade,.55,id,Kind::Person,
            float(velocity),float(std::fmod(distance/step+phase,1.)),phase,0,t,range});
        rider.indoor=true;rider.bearing=float(bearing);
        if(range<55.)rider.pose=std::make_shared<Unit::Pose>();
        return rider;
    }
    void transfer(const plan::Span& route,unsigned lane,unsigned tag,int body,
                  double along,Pt eye,double zoom,double instant,uint32_t seed,double t){
        Link link(route,body,int(lane));
        if(!link.rail)return;
        Transfer paths(link);
        const int car=(tag-1u)&1;
        double yaw=std::atan2(-link.axis.z,link.axis.x),grade=std::atan(link.grade);
        double clock=Transfer::clock(seed,lane,instant,paths.trip);
        Pt base{link.start.x,link.bottom+Transfer::carBase,link.start.z};
        auto frame=Axes{base}.yaw(yaw).roll(grade);
        const double vehicle=along*link.run/link.span;
        const double offset=(car?1.:-1.)*lateral;
        const int pages=civil::elevation(route,body,lane).count;
        for(int end:{-1,1}){
            const auto group=paths.at(clock,car,end,vehicle);
            for(int k=0;k<3;++k){
                const auto& r=group[k];
                auto p=frame.at({r.along,Transfer::row,offset+r.across});
                int seg=std::clamp(int(r.along*pages/paths.run),0,pages-1);
                unsigned id=0x06000000u+8*tag+unsigned(3*(end>0)+r.token);
                const auto step=paths.steps(clock,car,end,k);
                auto& rider=person(civil::address(lane,seg),p,yaw,grade,r.bearing,id,0.,step.drive,eye,zoom,t);
                rider.cycle=float(step.phase);
                rider.gesture.planted=true;
                for(int i=0;i<2;++i){
                    const auto& c=step.sole[i];
                    rider.gesture.contact[i]={float(c.x),float(c.z),float(c.yaw)};
                }
            }
        }
    }
    // Close peers carry metre-precision offsets in the existing camera.
    // Only the exact standing eye positions can be carriage occupants.
    // Scan before adding anyone, since a new passenger can reallocate
    // the same page as the car used to locate them.
    std::unique_ptr<Camera> aboard(const Camera& c,const Axes& axes,Pt eye,double zoom,double t,int body=0){
        if(::peri::retirement::active().mask&64u)return {};
        if(!c.count)return {};
        struct Seat {uint64_t page;Pt p;double yaw,grade,bearing;float look,speed=0,phase=0;double offset=0;};
        std::array<Seat,16> seats{};
        unsigned mask=0;
        auto local=[&](Vec p){
            Pt q{p.x,p.y,p.z};
            return Pt{q.dp(axes.x),q.dp(axes.y),q.dp(axes.z)};
        };
        // A passenger is still on the same supported floor after the
        // train pulls away. Recover the actual route from the signed
        // gait record so this contact is independent of car visibility.
        for(int j=0;j<c.count;++j){
            const auto& guest=c.ships[j];
            if(!(guest.id&colonies::walkCycle)||!(guest.id&colonies::portRelative))continue;
            const float suit=body==2?6.f:8.f;
            const bool free=(body==0||body==2)&&guest.up.x>=suit&&guest.up.x<=suit+1.f;
            if(!free&&!(guest.up.x< -1.f&&guest.up.x> -65536.f))continue;
            const unsigned tag=free?0u:unsigned(-guest.up.x);
            unsigned lane=(tag-1u)/2;
            const auto& map=plan::routes(body).spans;
            if(free){
                // A pilot lifting away from the platform retains the
                // local light and clothing. Use the fixed bridge, never
                // a moving car, and keep the actual height of flight.
                const auto point=eye+local(guest.pos)*1.e6;
                double best=1.82;
                for(unsigned k=0;k<map.size();k++){
                    const auto& span=map[k];
                    if(!span.lane||span.distance<73.)continue;
                    const double dx=point.x-span.a.p.x,dz=point.z-span.a.p.z;
                    const auto side=span.b.p-span.a.p;
                    const double along=dx*side.x+dz*side.z;
                    if(along<0||along>span.distance*span.distance)continue;
                    const double across=std::abs(dz*side.x-dx*side.z);
                    if(across<(Transfer::edge-.13)*span.distance||across>Transfer::back*span.distance)continue;
                    auto h=civil::elevation(span,body,k);
                    const double floor=h.y0+(h.y1-h.y0)*along/(span.distance*span.distance);
                    const double gap=std::abs(point.y-floor-Transfer::carBase-1.811);
                    if(gap<best){best=gap;lane=k;}
                }
            }
            if(lane>=map.size())continue;
            auto& route=map[lane];
            Link g(route,body,int(lane));
            const double yaw=std::atan2(-g.axis.z,g.axis.x),grade=std::atan(g.grade);
            auto a=Axes{{g.start.x,g.bottom+Transfer::carBase,g.start.z}}.yaw(yaw).roll(grade);
            auto p=eye-a.base+local(guest.pos)*1.e6;
            const double x=p.dp(a.x),z=p.dp(a.z);
            double lift=p.dp(a.y)-1.811;
            if(x<0||x>g.run||std::abs(z)>Transfer::back||std::abs(lift)>(free?1.81:.096))continue;
            int pages=civil::elevation(route,body,lane).count;
            int seg=std::clamp(int(x*pages/g.run),0,pages-1);
            auto f=local(guest.forward);
            double face=guest.up.y>.02?guest.up.z:std::atan2(-f.dp(a.z),f.dp(a.x));
            float look=float(f.dp(a.yaw(face).z));
            seats[j]={civil::address(lane,seg),a.at({x,Saloon::floor+(free?lift:0.),z}),yaw,grade,face,look,
                       guest.up.y,free?guest.up.x-suit:colonies::passengerPhase(guest,tag),z};
            mask|=1u<<j;
        }
        // Walking guests have already been assigned. A seated guest
        // normally belongs to exactly one tram. Detect ambiguity before
        // adding anyone so a rare tie can retain the original hash order.
        const unsigned standing=mask;
        for(const auto& [page,vehicles]:visible)for(const auto& car:vehicles){
            if(car.kind!=Kind::Tram)continue;
            auto a=Axes{car.p}.yaw(car.yaw).roll(car.grade);
            for(int j=0;j<c.count;++j){
                const auto& guest=c.ships[j];
                if(!(guest.id&colonies::portRelative)||((walkers?standing:mask)&(1u<<j)))continue;
                // A released pilot in a suit can pass through an old seat coordinate.
                if((guest.id&colonies::walkCycle)&&guest.up.x>=2.f&&guest.up.x<=9.f)continue;
                auto p=eye-car.p+local(guest.pos)*1.e6;
                double x=p.dp(a.x);
                const double pitch=std::min(.858,(.5*car.length-1.92)/8.);
                // Accept the two schedules during a rolling release.
                auto slot=[&](double stride){return std::abs(x)<=8*stride+.029&&
                    std::abs(x-stride*std::round(x/stride))<.029;};
                if(std::abs(p.dp(a.y)-1.811)>.029||std::abs(p.dp(a.z))>.029||
                    !(slot(pitch)||slot(.435)))continue;
                if(mask&(1u<<j)){
                    walkers.reset();decltype(visible){}.swap(visible);
                    gather(body,eye,zoom,t,false);
                    return aboard(c,axes,eye,zoom,t,body);
                }
                // Stand down the aisle with the shoulders clear of the
                // next rider. Their head turns with the pilot's gaze.
                double face=x<-.1?-1.:1.;
                float look=float(local(guest.forward).dp(a.z)*face);
                seats[j]={page,a.at({x,Saloon::floor,0}),car.yaw,car.grade,face<0?Saloon::pi:0.,look};
                mask|=1u<<j;
            }
        }
        if(!mask)return {};
        auto outside=std::make_unique<Camera>(c);
        outside->count=0;
        for(int j=0;j<c.count;++j){
            const auto& guest=c.ships[j];
            if(!(mask&(1u<<j))){outside->ships[outside->count++]=guest;continue;}
            const auto& seat=seats[j];
            person(seat.page,seat.p,seat.yaw,seat.grade,seat.bearing,
                   0x07000000u+(unsigned(guest.id)&65535u),0,seat.speed,eye,zoom,t);
            auto& rider=visible[seat.page].back();
            rider.gesture.looking=seat.look;
            Saloon::aisle(rider.gesture,seat.offset,seat.bearing);
            rider.cycle=seat.phase;
        }
        if(c.count==16)outside->ships[15]={};
        return outside;
    }
    const Group* find(const Parcel& lot)const{
        if(local)return local->find(lot);
        if(lot.family<8){
            if(tenants.empty())return nullptr;
            auto it=tenants.find(lot.seed);
            return it==tenants.end()?nullptr:&it->second;
        }
        if(walkers&&(lot.family==10||lot.family==14||lot.family==15))return platform(lot.seed);
        if(visible.empty()||(lot.family!=9&&lot.family!=10&&lot.family!=14&&lot.family!=15))return nullptr;
        auto it=visible.find(lot.family==9?roadMask|lot.seed:lot.seed);
        return it==visible.end()?nullptr:&it->second;
    }
    // The district's lines and departure offsets are immutable. Resolve
    // them at the same pair of authoritative meeting times as the quay
    // fleet. A different sightline, a later cache hit or a new observer
    // never starts a fresh vehicle, advances an odometer or shifts phase.
    void avenues(int body,Pt eye,double zoom,double instant,double seconds){
        const auto& lines=circulators(body);
        const double far=std::max(2100.,9.2*zoom);
        for(unsigned i=0;i<lines.size();++i){
            const auto& line=lines[i];
            Pt origin{line.junction.x,line.height,line.junction.z};
            auto d=origin-eye;
            if(d.dp(d)>(line.bound+far)*(line.bound+far))continue;
            for(unsigned j=0;j<line.number;++j){
                unsigned tag=Circulator::name(i,j);
                bool goods=civic::traffic::variant(tag+95u)%5==0;
                auto state=line.travel(j,instant,goods);
                Pt p{state.center.x,line.height,state.center.z};
                double r=(p-eye).size();
                if(r>far)continue;
                double yaw=std::atan2(-state.forward.z,state.forward.x);
                auto spin=[](double metres){
                    double x=metres/(Circulator::tyre*plan::tau);
                    return float(x-std::floor(x));
                };
                auto& v=visible[roadMask|state.road].emplace_back(Unit{p,yaw,0.,goods?5.16:4.19,
                    tag,goods?Kind::Freight:Kind::Van,float(state.speed),
                    spin(state.travelled.left),spin(state.travelled.right),1,seconds,r*920./zoom});
                v.curvature=float(state.curvature);
            }
        }
    }
    // Only public landings have rolling gear. The list keeps parcel
    // indices, never references into a retiring camera or worker cache.
    template<class Survey> void motors(int body,const Survey& atlas,double t){
        if(!tenancy::QuayBank::enabled()||(body!=0&&body!=2))return;
        struct Point {unsigned id;civil::QuayAddress face;};
        struct Bank {std::once_flag ready;std::vector<Point> list;};
        static Bank docks[2];
        auto& table=docks[body>>1];
        const auto& lots=atlas.city.lots;
        std::call_once(table.ready,[&]{
            for(unsigned id=0;id<lots.size();++id)
                civil::QuayAddress::each(lots[id],[&](const auto& p){table.list.push_back({id,p});});
        });
        for(const auto& item:table.list){
            const auto& lot=lots[item.id];
            // Use exactly the transition chosen by primary and secondary
            // rays, including fine coverage during the overlap interval.
            if(!atlas.level(lot))continue;
            const auto& a=item.face;
            auto id=a.line|(a.rail?0x40000000u:0u);
            visible[lot.seed].push_back({a.p,a.yaw,0.,a.rise,id,Kind::Shuttle,
                                         0.f,0.f,0.f,a.end*4,t,0.,{}});
        }
    }
    void gather(int body,Pt eye,double zoom,double t,bool indexed=false){
#ifdef PERI_CIVIC
        using namespace civic::traffic;
        auto sample=timeline(city(body)).window(t);
        auto& b=sample.now;
        if(!b.stats.sequence||int(b.stats.city)!=city(body))return;
        auto& a=sample.before.stats.sequence?sample.before:b;
        const double radius=std::min(57000.,std::max(2100.,zoom*12.));
        double dt=b.when-a.when;
        float w=dt>0?clamp(float((t-a.when)/dt),0,1):1;
        double instant=a.stats.simulation+w*(b.stats.simulation-a.stats.simulation);
        auto& network=plan::routes(body).spans;
        const auto& roads=fabric(body).streets;
        size_t i=0,j=0;
        auto add=[body,eye,zoom,t,dt,w,radius,instant,seed=b.stats.seed,&network,&roads]
            (auto& bins,Board* owner,const Stamp& left,const Stamp& right,double continuation=0.){
            Kind kind=Kind(left.tag>>28);
            // The same early return excludes seat occupants, the transfer
            // walk, headlamps and remote car geometry at every detail level.
            if(kind==Kind::Tram&&(::peri::retirement::active().mask&64u))return;
            double distance=kind==Kind::Tram?radius:std::min(radius,zoom*5.8);
            Pt delta{left.x*double(factor)-eye.x,left.y*double(factor)-eye.y,left.z*double(factor)-eye.z};
            if(kind!=Kind::Person&&delta.dp(delta)>(distance+72.)*(distance+72.))return;
            auto current=mix(left,right,w,float(dt));
            auto lane=(w<.5f?left:right).lane;
            auto tag=left.tag&0x0fffffffu;
            Pt p{current.p.x,current.p.y,current.p.z};
            double d=(p-eye).size();
            if(kind!=Kind::Person&&d>=distance)return;
            double size=kind==Kind::Bus?5.96:kind==Kind::Freight?5.16:4.19;
            double yaw=std::atan2(-current.forward.z,current.forward.x);
            double grade=0.;
            float cycle=current.gait;
            int side=0;
            bool reversed=false;
            uint64_t key=roadMask|lane;
            if(kind==Kind::Tram||kind==Kind::Person){
                if(lane>=network.size())return;
                const auto& q=network[lane];
                auto h=civil::elevation(q,body,lane);
                Point position{p.x,p.z};
                auto axis=(q.b.p-q.a.p)*(1./q.distance);
                double x=(position-q.a.p).dot(axis);
                double slope=(h.y1-h.y0)/q.distance;
                if(kind==Kind::Tram){
                    // Direction of travel changes at the stop. This car's
                    // fixed axis and two-sided housing never turn around.
                    size=q.distance>=370?21.6:q.distance>=170?15.6:10.8;
                    side=(tag-1u)&1u?1:-1;
                    reversed=current.forward.x*axis.x+current.forward.z*axis.z<0;
                    yaw=std::atan2(-axis.z,axis.x);
                    grade=std::atan(slope);
                    auto fixed=q.a.p+axis*x+axis.right()*(lateral*side);
                    p={fixed.x,h.y0+slope*x+.2795,fixed.z};
                    cycle=(left.gait+(int(right.gait)-left.gait)*w)/1024.f;
                    if((Saloon::policy()&3)==3)
                        owner->transfer(q,lane,tag,body,x,eye,zoom,instant,seed,t);
                }
                if(kind==Kind::Person){
                    const double dir=current.forward.x*axis.x+current.forward.z*axis.z<0?-1.:1.;
                    const double along=std::hypot(1.,slope),ds=continuation*current.speed;
                    x+=dir*ds/along;
                    if(x<-.002||x>q.distance+.002)return;
                    x=std::clamp(x,0.,q.distance);
                    double z=(position-q.a.p).dot(axis.right());
                    double line=dir*(.5+std::clamp(std::round((std::abs(z)-.57)/.976),0.,2.));
                    auto passage=Passageway::at(std::min(x,q.distance-x)*along,line);
                    auto fixed=q.a.p+axis*x+axis.right()*passage.z;
                    p={fixed.x,h.y0+slope*x+.066*along,fixed.z};
                    double dz=(x>.5*q.distance?-1.:1.)*passage.slope*along;
                    yaw=std::atan2(-axis.z,axis.x)+(dir<0?.5*plan::tau:0.)-std::atan(dz);
                    grade=std::atan(slope*dir/std::hypot(1.,dz));
                    double k=current.gait+ds/std::clamp(.57+.57*current.speed,.85,1.48);
                    cycle=float(k-std::floor(k));
                    current.speed*=std::hypot(1.,passage.slope);
                }
                int seg=std::clamp(int(x*h.count/q.distance),0,h.count-1);
                key=civil::address(lane,seg);
            }else{
                if(lane>=roads.size()||kind>Kind::Tram)return;
                // Wheel centres are .322 m over the pivot, tyre radius
                // .320 m. Place them on the actual 32 + 1 mm wearing
                // surface, avoiding height quantization in the stamp.
                p.y=fabric(body).decks[roads[lane].deck].y+.031;
                // The center crosses the bend continuously. Choose the
                // actual closest street here, independent of tick phase.
                if(left.lane!=right.lane&&left.lane<roads.size()&&right.lane<roads.size()){
                    auto dist=[&](unsigned index){
                        auto& q=roads[index];
                        auto s=Point{p.x,p.z}-q.a,v=q.b-q.a;
                        return std::abs(s.dot(v.right()))/v.length();
                    };
                    key=roadMask|(dist(left.lane)<dist(right.lane)?left.lane:right.lane);
                }
            }
            auto& vehicle=bins[key].emplace_back(Unit{p,yaw,grade,size,tag,kind,current.speed,cycle,current.phase,side,t,d*920./zoom});
            vehicle.activity=current.action;
            vehicle.reversed=reversed;
            if(kind==Kind::Tram&&(Saloon::policy()&1)&&vehicle.perceived<187.)
                vehicle.pose=vehicle.cabin(body);
        };
        if(indexed){
            // Only kind Person can occur in an indexed prefix. Rail
            // transfers remain eager and have a live Board owner.
            if(auto roster=Roster::acquire(body,a,b,network.size())){
                i=roster->past.size();j=roster->present.size();
                const unsigned side=w<.5f?0u:1u;
                walkers=std::make_shared<Walkers>(roster,side);
                walkers->prepare=[add,roster,w,dt,side](Route& route,unsigned lane){
                    auto k=roster->first[side][lane];
                    while(k!=Roster::none){
                        const auto& q=roster->people[k];
                        if(q.left==Roster::none){
                            auto& x=roster->present[q.right];
                            add(route,nullptr,x,x,(w-1.)*dt);
                        }else if(q.right==Roster::none){
                            auto& x=roster->past[q.left];
                            add(route,nullptr,x,x,w*dt);
                        }else add(route,nullptr,roster->past[q.left],roster->present[q.right]);
                        k=q.next[side];
                    }
                };
            }
        }
        while(i<a.people.size()||j<b.people.size()){
            unsigned u=i<a.people.size()?a.people[i].tag:~0u;
            unsigned v=j<b.people.size()?b.people[j].tag:~0u;
            if(u==v)add(visible,this,a.people[i++],b.people[j++]);
            else if(u<v){
                if(!(u>>28))add(visible,this,a.people[i],a.people[i],w*dt);
                else if(w<.5f)add(visible,this,a.people[i],a.people[i]);
                ++i;
            }else{
                if(!(v>>28))add(visible,this,b.people[j],b.people[j],(w-1.)*dt);
                else if(w>=.5f)add(visible,this,b.people[j],b.people[j]);
                ++j;
            }
        }
        avenues(body,eye,zoom,instant,t);
        // Without eager walkers the hash bucket iteration of trams can
        // change. Fall back on an exact nearest-car tie.
        if(walkers&&(policy()&4)){
            bool tie=false;closest(eye,&tie);
            if(tie){
                walkers.reset();decltype(visible){}.swap(visible);
                gather(body,eye,zoom,t,false);
            }
        }
#endif
    }
    static void append(Kit& out,const Group* units,Pt origin,unsigned detail,int body){
        if(!units)return;
        size_t count=0;
        for(const auto& a:*units)if(a.kind==Kind::Person){
            double r=a.perceived;
            count+=body&&!a.indoor?(r<13?225:r<44?103:r<70?39:r<=126?20:4):
                                  (r<11?122:r<29?91:r<78?59:r<=118?22:4);
        }
        out.parts.reserve(out.parts.size()+count);
        for(const auto& actor:*units)actor.draw(out,origin,detail,body);
    }
};
}
