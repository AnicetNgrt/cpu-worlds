#pragma once
#include "parts.hpp"
#include "metro.hpp"
#include "metro-transfer.hpp"
#include "city-shore.hpp"
#include "habitat-parcel.hpp"
#include "habitat-piazza.hpp"
#include "habitat-rain-gardens.hpp"
#include "city-terraces.hpp"
#include "habitat-gutter.hpp"

namespace peri::metropolis {
namespace civil {
using colonies::Pt;
using yard::Kit;
using yard::Axes;
using plan::Point;
inline uint64_t address(unsigned index,unsigned sub=0){
    // Separate page groups use different layers of the same stable index.
    return uint64_t(index)|(uint64_t(sub)<<32);
}
// Both the address and its solids reserve the same lift landing.
inline int harbourEnd(const plan::Port& port,const CityFabric& town){
    if(unsigned(port.deck)>=town.islands.size())return 0;
    auto e=town.islands[port.deck].e;
    if(double n=port.n.dot(e.right());std::abs(n)>.99)return n>0.?1:-1;
    if(double n=port.n.dot(e);std::abs(n)>.99)return n>0.?2:-2;
    return 0;
}
inline double landingWidth(const plan::Span& route){
    return (route.lane&&route.distance>=73.?5.36:4.08)+2.80;
}
// The stationary landing is part of the bridge page. Its two cars
// belong to that same page but are posed at the world shutter instant.
// Reconstruct the bearing in exactly the local frame used by liftHouse.
struct QuayAddress {
    Pt p;
    double yaw,rise;
    unsigned line;
    int end;
    bool rail;
    tenancy::QuayBank bank()const{return {rise,rail,rail?5.36:4.08,line,end};}
    Axes axes(Pt origin={})const{return Axes{p-origin}.yaw(yaw);}
    template<class Yield> static void each(const Parcel& lot,Yield&& emit){
        if(lot.family!=10||!tenancy::QuayBank::enabled())return;
        const int id=lot.style;
        if(id!=0&&id!=2)return;
        const auto line=unsigned(lot.seed),section=unsigned(lot.seed>>32);
        const auto& spans=plan::routes(id).spans;
        if(line>=spans.size())return;
        const auto& span=spans[line];
        const auto h=elevation(span,id,int(line));
        if(section&&section+1!=unsigned(h.count))return;
        const auto& town=fabric(id);
        const bool train=span.lane&&span.distance>=73.;
        const double step=span.distance/h.count;
        auto axis=Axes{lot.p}.yaw(lot.yaw);
        for(int end:{-1,1}){
            if(end<0?section!=0:section+1!=unsigned(h.count))continue;
            const auto& port=end<0?span.a:span.b;
            if(!harbourEnd(port,town))continue;
            const double feet=.95+std::max(0.,port.y-h.low-.95);
            const double rise=(end<0?h.y0:h.y1)-h.low-feet;
            const Pt p=axis.at({end*.5*step,feet,0.});
            emit(QuayAddress{p,lot.yaw+(end<0?.5*plan::tau:0.),rise,line,end,train});
        }
    }
};
IN_TOWN std::vector<Parcel> lots(int id)
#ifdef PART_TOWN
{
    auto& p=fabric(id);auto& network=plan::routes(id);
    if(id&&network.spans.size()!=std::size(plan::crossings))throw std::runtime_error("Invalid crossing count");
    std::vector<Parcel> result;result.reserve(p.lots.size()+p.decks.size()+p.streets.size()+3*network.spans.size()+128);
    result.insert(result.end(),p.lots.begin(),p.lots.end());
    auto add=[&](uint64_t seed,int program,Point pos,double floor,double w,double d,double h,double yaw,unsigned detail){
        result.push_back({seed,{pos.x,floor,pos.z},w,d,h,yaw,program,id,.77,detail});
    };
    for(unsigned i=0;i<p.decks.size();i++){
        auto& deck=p.decks[i];auto& m=p.islands[i];
        double base=deck.low-(id?3.5:9.);
        // The conservative support of a loft extends beyond the wide
        // end by the centre displacement of the narrower section.
        double extra=.51*std::abs(m.bow(1)-m.bow(-1))+2.;
        add(address(i),8,m.p,base,(m.x+extra)*2,m.z*2,deck.y-base+4.4,std::atan2(-m.e.z,m.e.x),4);
        for(unsigned j=deck.firstStreet;j<deck.lastStreet;j++){
            auto& lane=p.streets[j];auto t=lane.b-lane.a;
            add(address(j),9,(lane.a+lane.b)*.5,deck.y-.1,t.length(),lane.width,8.,std::atan2(-t.z,t.x),4);
        }
    }
    for(unsigned i=0;i<network.spans.size();i++){
        auto& q=network.spans[i];
        auto h=elevation(q,id,i);
        Point t=q.b.p-q.a.p;
        for(int j=0;j<h.count;j++){
            double a=h.y0+(h.y1-h.y0)*(double(j)/h.count);
            double b=h.y0+(h.y1-h.y0)*(double(j+1)/h.count);
            bool landing=(!j&&harbourEnd(q.a,p))||(j==h.count-1&&harbourEnd(q.b,p));
            double width=landing?std::max(14.8,2.*landingWidth(q)+.04):14.8;
            add(address(i,j),10,q.a.p+t*((j+.5)/h.count),h.low,
                q.distance/h.count+24.,width,std::max(a,b)+12.-h.low,std::atan2(-t.z,t.x),4);
        }
    }
    for(int i=0;i<20;i++){
        double angle=plan::tau*i*.05;
        add(address(i),11,plan::direction(angle)*94.,id?-34.:-40.,164.,56.,512.,-angle,4);
    }
    auto& belt=land::foreshore(id);
    result.insert(result.end(),belt.lots.begin(),belt.lots.end());
    for(auto& q:result)q.world=id;
    piazza::append(id,result);
    return result;
}
#else
;
#endif
struct Construction {
    const Parcel& lot;
    Kit& kit;
    unsigned level;
    int body,index,sub;
    Axes world;
    double length,depth,rise;
    Construction(Kit& out,const Parcel& q):lot(q),kit(out),level(q.detail),body(q.style),
        index(int(uint32_t(q.seed))),sub(int(q.seed>>32)),world(Axes{q.p}.yaw(q.yaw)),
        length(q.width),depth(q.depth),rise(q.height){}
    void box(const Axes& axes,int material,double x,double y,double z,double u,double v,double w){
        if(u>.001&&v>.001&&w>.001)kit.box(axes,material,{x,y,z},{u,v,w});
    }
    void inlay(unsigned section,double gauge){
        // The section is independent of LOD so resurfacing never affects
        // an opening's identity during a transfer between two levels.
        unsigned token=architecture::choice(lot.seed,unsigned(lot.family))&31u;
        kerbside::stamp(kit,section,token,gauge);
    }
    void pipe(const Axes& axes,int m,Pt p,Pt q,double r){
        kit.shaft(axes,m,p,q,r);
    }
    // The foreshore follows the dry parcels, including orientation changes
    // and inlet cuts. The high view and the shadow rays use the same edges.
    #include "city-littoral.hpp"
    void terrace(){
        auto& m=fabric(body).islands[index];
        auto& bank=land::foreshore(body).banks[index];
        if(!body){
            littoral(m,bank);
            yard::gardens::bank(kit,world,lot,bank,unsigned(index),level);
            return;
        }
        int rock=body?iron:basalt;
        int wall=body?(index%3==0?rust:basalt):index%4?limestone:brick;
        int road=body?basalt:index%13==0?moss:footway;
        double ledge=rise-std::min(rise*.19,2.18);
        plan::Draw seed{m.seed^0x7d989241becull};
        for(int i=1;i<bank.count;i++){
            const auto& l=bank.edge[i-1];const auto& r=bank.edge[i];
            auto frame=[](const land::Margin& q,double a,double b,double inset){
                return Kit::Frame{q.z,.5*(q.right-q.left),.5*(a+b),.5*q.span()-inset,.5*(b-a),0.};
            };
            auto pad=[&](int mat,double bottom,double top,double inset){
                kit.loft(world,mat,frame(l,bottom,top,inset),frame(r,bottom,top,inset));
            };
            // The stepped toe widens toward the waterline. Shells share
            // their cross-sections exactly, with no view-dependent tessellation.
            pad(rock,0.,ledge,.0);
            pad(wall,ledge-.04,rise-.27,.66);
            const size_t top=kit.parts.size();
            pad(road,rise-.38,rise,1.);
            piazza::calibrate(kit,world,top,m.ward,true);
            if(!level||body)continue;
            for(int side:{-1,1}){
                Point p{side<0?-l.left:l.right,l.z};
                Point q{side<0?-r.left:r.right,r.z};
                double distance=(p-q).length();
                if(distance<3.1)continue;
                Point dir=(p-q)*(side/distance),middle=(p+q)*.5;
                auto quay=world.shift({middle.x,rise,middle.z}).yaw(std::atan2(-dir.z,dir.x));
                bool steps=seed.index(4)==0,lamps=seed.index(4)<2;
                double walk=distance-2.9;
                box(quay,steps?limestone:iron,0,-.43,-.87,walk,.85,1.56);
                if(steps){
                    for(int t=0;t<4;t++)
                        box(quay,wall,0,-.92-t*.41,-.09+t*.73,walk-.33*t,.54,1.11);
                }
                if(level>1){
                    int sections=std::max(1,int(walk/12.));
                    double s=walk/sections;
                    for(int j=0;j<sections;j++){
                        double x=-.5*walk+s*(j+.5);
                        box(quay,j%4?limestone:patina,x,-.18,-.34,s-.07,.355,.99);
                        if(lamps)box(quay,index%4?warm:cool,x,-.375,.15,s*.83,.147,.13);
                        box(quay,iron,x,-1.34,.154,.53,1.92,.516);
                        if(level>2){
                            box(quay,patina,x,-.303,-.91,1.12,.33,1.08);
                            box(quay,iron,x,-.134,-.91,.54,.24,.63);
                        }
                    }
                }
            }
        }
    }
    // The span crosses the city above the footway. Its bearing faces
    // inland, with a lift on either side. Give the lifts a level landing
    // in the span's chart and bring the street parapet up to its two
    // outer corners. The open part faces the street at any bridge angle.
    struct Landing {
        // X points inland along the span. Z points to the bearing's
        // right. (a,b) is the street tangent in that frame. Signed
        // distance out over the harbour is -b*X+a*Z.
        double a=0.,b=0.,width=0.;
        static constexpr double front=-5.78,back=7.75,lip=.068,seat=.66;
        double retreat=0.;
        static double recession(const plan::Island& block,int hand){
            if(std::abs(hand)==1)return 0.;
            // The bearing line follows the public slab. It can project
            // beyond the smaller breakwater that carries it.
            return block.x-block.walkway(block.z-block.turn()+.26,hand>0?1:-1)-.23;
        }
        static unsigned address(int hand){return (std::abs(hand)==2?2u:0u)+(hand>0);}
        static Landing of(const plan::Span& route,int end,const CityFabric& town){
            auto u=(route.b.p-route.a.p)*(end/route.distance);
            auto n=(end>0?route.b:route.a).n;
            auto& port=end>0?route.b:route.a;
            int hand=harbourEnd(port,town);
            return {u.right().dot(n),-u.dot(n),landingWidth(route),
                    hand?recession(town.islands[port.deck],hand):0.};
        }
        static Landing at(int body,unsigned deck,int hand){
            struct Links {
                std::once_flag once;
                std::vector<std::array<unsigned,4>> index;
            };
            static Links cities[2];
            const auto& town=fabric(body);
            auto& city=cities[body?1:0];
            std::call_once(city.once,[&]{
                city.index.resize(town.islands.size());
                for(unsigned j=0;j<town.network.spans.size();j++){
                    const auto& q=town.network.spans[j];
                    for(int e:{-1,1}){
                        const auto& port=e>0?q.b:q.a;
                        if(int s=harbourEnd(port,town))city.index[port.deck][address(s)]=1+2*j+(e>0);
                    }
                }
            });
            unsigned key=city.index[deck][address(hand)];
            if(!key)return {};
            --key;
            return of(town.network.spans[key/2],key&1?1:-1,town);
        }
        // Clip the same four guard centrelines in both constructors.
        // The hull owns the two returns. The bridge owns the landing
        // and any edge seaward of the join, inside its original support.
        template<class Edge,class Join> void boundary(Edge edge,Join join)const{
            const double w=width-lip,x=front+lip,y=back-lip,d=seat+retreat;
            Point corners[]={{x,-w},{x,w},{y,w},{y,-w}};
            for(unsigned k=0;k<4;k++){
                Point p=corners[k],q=corners[(k+1)%4];
                double l=-b*p.x+a*p.z+d,r=-b*q.x+a*q.z+d;
                if(l<0.&&r<0.)continue;
                if(l<0.||r<0.){
                    Point cross=p+(q-p)*(l/(l-r));
                    join(a*cross.x+b*cross.z);
                    if(l<0.)p=cross;else q=cross;
                }
                edge(p,q);
            }
        }
    };
    // Both sides of the bearing use the same height datum. The
    // transfer tread stands 42 mm proud of the street, leaving 1.098 m
    // of guard above it. The coping stays within the stone footprint.
    struct Parapet {
        static constexpr double top=1.14,cap=.16,wall=top-cap;
        static constexpr double mid=.5*wall,grip=top-.5*cap;
        static constexpr double toe=.040;
        // A terminal runs past the backs of shops. Use a slim stone
        // parapet and a narrower coping from the turn to the landing.
        // Set the outside face 86 mm onto the actual walking loft.
        static constexpr double setback=.238,stoneHalf=.152,metalHalf=.121;
    };
    void landingGuard(const Axes& face,double gate,double y,int hand,int stone,int metal){
        auto landing=Landing::at(body,unsigned(index),hand);
        double step=Landing::recession(fabric(body).islands[index],hand);
        const bool terminal=std::abs(hand)==2;
        const double axisStone=terminal?.23+Parapet::setback:.81;
        const double axisMetal=terminal?axisStone:.85;
        const double slab=terminal?Parapet::stoneHalf:.58;
        const double cap=terminal?Parapet::metalHalf:.455;
        if(!landing.width){
            box(face,stone,gate,y+Parapet::mid,-axisStone-step,24.,Parapet::wall,2.*slab);
            box(face,metal,gate,y+Parapet::grip,-axisMetal-step,24.,Parapet::cap,2.*cap);
            return;
        }
        // The return thins towards the guard at the landing, freeing
        // the approach to each lift. Its outside toe stays on the loft.
        auto axis=face.yaw(.25*plan::tau);
        landing.boundary([](Point,Point){},[&](double u){
            const double r=std::copysign(12.,u);
            auto taper=[&](int mat,double up,double h,double side,double wide,double thin){
                Kit::Frame outer{gate+r,side+step,y+up,wide,h,0.};
                Kit::Frame joint{gate+u,Landing::seat+step,y+up,thin,h,0.};
                if(r<0.)kit.loft(axis,mat,outer,joint);
                else kit.loft(axis,mat,joint,outer);
            };
            taper(stone,Parapet::mid,Parapet::mid,axisStone,slab,.063);
            taper(metal,Parapet::grip,.5*Parapet::cap,axisMetal,cap,.047);
        });
    }
    void landingPlate(const plan::Span& q,int end,const Axes& pier,double low,int stone,int metal){
        const auto& port=end>0?q.b:q.a;
        if(!harbourEnd(port,fabric(body)))return;
        auto landing=Landing::of(q,end,fabric(body));
        Axes bank{pier.at({0.,port.y-low,0.}),pier.x*end,pier.y,pier.z*end};
        using L=Landing;
        box(bank,footway,.5*(L::back+L::front),-.138,0.,L::back-L::front,.36,2.*landing.width);
        if(!level)return;
        landing.boundary([&](Point p,Point q){
            auto c=(p+q)*.5;
            double x=std::abs(p.x-q.x),z=std::abs(p.z-q.z);
            box(bank,stone,c.x,Parapet::mid+.5*Parapet::toe,c.z,
                x+.126,Parapet::wall-Parapet::toe,z+.126);
            box(bank,metal,c.x,Parapet::grip,c.z,x+.094,Parapet::cap,z+.094);
        },[](double){});
    }


    // The top of the hull consists of three lofts. Their seam lies
    // slightly beyond the analytical turn in the island plan. Reuse
    // the two *actual* endpoints of each bevel for the inward offset.
    void prow(const CityFabric& town,const plan::Island& block,double y,int stone,int metal){
        const double z=block.z-.23,h=block.z-block.turn()+.26;
        const double axis=(town.streets[town.decks[index].firstStreet+9].a-block.p).dot(block.e.right());
        auto barrier=[&](Point a,Point b){
            Point d=b-a,middle=(a+b)*.5;
            double n=d.length();
            if(n<.002)return;
            Axes frame=world.shift({middle.x,y,middle.z}).yaw(std::atan2(-d.z,d.x));
            box(frame,stone,0.,Parapet::mid,0.,n+.096,Parapet::wall,2.*Parapet::stoneHalf);
            box(frame,metal,0.,Parapet::grip,0.,n+.082,Parapet::cap,2.*Parapet::metalHalf);
        };
        for(int s:{-1,1}){
            Point p{block.walkway(z,s),z},q{block.walkway(h,s),h};
            Point t=q-p;
            auto n=t.right()*(1./t.length());
            // Intersections of the three parallel offsets. Their common
            // centrelines meet on the stone at both ends of each bevel.
            const double inset=Parapet::setback;
            p=p-Point{inset*n.x/(1.+n.z),inset};
            q=q-Point{inset,inset*n.z/(1.+n.x)};
            for(int j:{-1,1}){
                const double r=block.x-block.bow(s)-4.;
                barrier({s*r,j*p.z},{s*p.x,j*p.z});
                barrier({s*p.x,j*p.z},{s*q.x,j*q.z});
                barrier({s*q.x,j*q.z},{s*q.x,axis+j*12.});
            }
            // On a short face the tangent points toward -s Z. The
            // corridor is the extension of street nine in the deck plan.
            Axes face=world.yaw(s*.25*plan::tau).shift({0,0,block.x});
            landingGuard(face,-s*axis,y,s*2,stone,metal);
        }
    }


    void hull(){
        const auto& site=fabric(body);
        const auto& bank=site.decks[index];
        const auto& m=site.islands[index];
        const auto& w=site.wards[m.ward];
        const double y=lot.height-4.4;
        const double z=m.z,t=m.turn();
        const int stone=body?((w.style&3)==2?rust:basalt):((w.style&7)==3?enameled:limestone);
        const int oxidized=body?bronze:patina;
        auto fill=[&](int mat,double bottom,double top,double reach,double inset,bool walk=false){
            if(top<=bottom+.002)return;
            double up=(bottom+top)*.5,h=(top-bottom)*.5;
            auto at=[&](double k){
                double a=walk?m.walkway(k,-1):m.limit(k,-1,inset);
                double b=walk?m.walkway(k,1):m.limit(k,1,inset);
                return Kit::Frame{k,.5*(b-a),up,.5*(a+b),h,0.};
            };
            auto first=at(-z+reach),left=at(-z+t-inset),right=at(z-t+inset),last=at(z-reach);
            kit.loft(world,mat,first,left);
            kit.loft(world,mat,left,right);
            kit.loft(world,mat,right,last);
        };
        // Black basalt batter at the wash line, weathered exposed rock on
        // the moon. The upper town floats well above a recessed lower quay.
        const double toe=body?std::max(2.,y*.46):std::min(y-6.1,10.05);
        fill(body?basalt:iron,0.,toe+.18,.8,.84);
        fill(stone,toe,y-1.6,6.1,6.35);
        fill(body?iron:bronze,y-1.6,y-.33,2.1,2.13);
        const size_t upper=kit.parts.size();
        fill(body?basalt:footway,y-.33,y,.23,.26,true);
        piazza::calibrate(kit,world,upper,w.style+3u*w.use,false);
        if((kerbside::streets()&2)&&(piazza::options()&8)&&
           unsigned(index)<32768/3&&kit.parts.size()==upper+3){
            // Preserve the ward recipe and longitudinal phase. A
            // half step in the other coordinate selects a surveyed
            // section, exact under the signed page transition.
            for(unsigned j=0;j<3;j++)
                kit.parts[upper+j].origin=float(0x5c0000u|(((w.style+3u*w.use)&7u)<<15)|
                                                (3u*unsigned(index)+j))+.5f;
        }
        if((kerbside::streets()&5)==5){
            // Two unextended rectangles leave an exterior wedge at
            // every feeder bend. Fill only that reveal from the hull.
            // Each return sits below both tangents and their gutters.
            for(unsigned k=bank.firstStreet;k<bank.firstStreet+8&&k<kerbside::terminal;k++){
                const auto& road=site.streets[k];
                auto span=road.b-road.a;
                auto u=span*(1./span.length());
                auto delta=road.b-m.p;
                Axes seat{world.base+Pt{delta.x,y,delta.z},Pt{u.x,0.,u.z},
                          colonies::alongY,Pt{-u.z,0.,u.x}};
                // A rare crossing immediately beside the prow has
                // its own flat support. Reserve that full approach.
                bool free=true;
                for(unsigned j=bank.firstStreet+8;j<bank.lastStreet;++j){
                    auto& arm=site.streets[j];
                    auto v=arm.b-arm.a,d=road.b-arm.a;
                    auto gap=d-v*std::clamp(d.dot(v)/v.dot(v),0.,1.);
                    if(gap.length()<=4.6+.5*arm.width){free=false;break;}
                }
                if(!free)continue;
                auto cap=[&](double radius,double top,int stone){
                    kit.put(1,stone,seat,{0,.5*top-.003,0},{2.*radius,top+.006,2.*radius});
                    kit.parts.back().origin=kerbside::chart(2,k,1);
                };
                cap(4.6,.0161,body?paving:footway);
                cap(2.58,.0313,highway);
            }
        }
        if(!body&&(kerbside::streets()&8)&&(piazza::options()&1)){
            auto& gardens=kerbside::Residual::deck(index);
            // Isolated builders can bypass districtLots. Recover the
            // same full survey in that case, independent of call order.
            std::call_once(gardens.once,[&]{
                piazza::Survey planner(0);
                planner.fill(index,[](const Parcel&){});
                gardens.place(planner,index);
            });
            for(const auto& c:gardens.beds)c.build(kit,world.base+Pt{0.,y,0.},level);
        }
        if(!level)return;
        prow(site,m,y,stone,oxidized);
        // Harbour level alternates between inlets with a boat landing and
        // occupied glazed cutting faces. Each bank inherits the local land use.
        for(int s:{-1,1}){
            const int near=-s;
            double a=m.x-m.bow(near)-4.,b=m.x-m.bow(s)-4.;
            double span=a+b;
            if(span<14.)continue;
            Axes face=world.yaw(s>0?0.:.5*plan::tau).shift({0,0,z});
            double x=(b-a)*.5;
            double slot=std::min(5.2,.41*(y-1.6-toe)),lintel=y-1.72;
            box(face,body?obsidian:waterglass,x,lintel-slot*.5,-5.95,span,slot,.42);
            box(face,oxidized,x,lintel-slot-.26,-5.41,span,.53,1.66);
            box(face,stone,x,.5*(toe+lintel-slot-.53),-4.9,span,lintel-slot-.53-toe,2.61);
            // The town-side lift landing or a continuous parapet
            // occupies the middle street. Preserve the outer returns.
            auto port=site.streets[bank.firstStreet+8].a;
            double gate=(port-m.p).dot(m.e)*s;
            double step=y-1.6;
            for(int j:{-1,1}){
                double l=j<0?-a:gate+12.,h=j<0?gate-12.:b;
                if(h-l<4.)continue;
                double c=.5*(l+h),size=h-l;
                box(face,stone,c,y+Parapet::mid,-.81,size,Parapet::wall,1.16);
                box(face,oxidized,c,y+Parapet::grip,-.85,size,Parapet::cap,.91);
                if(level>1)box(face,w.use==3?cool:warm,c,step-.188,-2.61,size,.184,.22);
            }
            landingGuard(face,gate,y,s,stone,oxidized);
            if(level<2)continue;
            plan::Draw roll{m.seed^uint64_t(s>0?0x4eedbe4u:0x9ea316bu)};
            for(double u=-a;u+5.<b;){
                double size=std::min(b-u,roll.pick(6.7,15.2));
                bool pier=roll.index(5)==0;
                double w=std::min(size-.8,pier?5.4:2.55);
                double c=u+size*.5;
                // Carved shutters between windows; the sea wall slopes
                // outward all the way to a sacrificial lower rubbing strake.
                kit.profile(face,stone,{c,toe-.3,-3.95},{c,lintel,-4.88},w*.5,2.48,1.,.61,.062);
                if(level>2){
                    box(face,bronze,u+.25,lintel-.5*slot,-5.5,.31,slot,.56);
                    if(!pier){
                        box(face,lounge,u+.25*size,lintel-.69*slot,-5.65,size*.36,.35*slot,.24);
                        box(face,office,u+.78*size,lintel-.55*slot,-5.67,size*.19,.68*slot,.21);
                    }
                }
                u+=size;
            }
            if(!body){
                double dock=std::min(span*.75,112.);
                double x0=x+std::clamp(gate-x,-.12*span,.12*span);
                box(face,basalt,x0,toe+.25,-2.41,dock,.51,4.71);
                for(double u=1.6;u<dock-1.;u+=4.5){
                    double x1=x0-.5*dock+u;
                    box(face,obsidian,x1,toe-.44,-.58,1.1,2.68,.78);
                    if(level>2)kit.profile(face,bronze,{x1,toe+.47,-1.47},{x1,toe+1.14,-1.47},.26,.26,1.,.74,.22);
                    if(level>3)box(face,warm,x1,toe+.53,-1.16,.85,.047,.067);
                }
            }
        }
    }
    void thoroughfare(){
        const auto& town=fabric(body);
        const auto& s=town.streets[index];
        const auto& deck=town.decks[s.deck];
        const double x=length*.5,z=depth*.5;
        int n=index-int(deck.firstStreet);
        bool avenue=s.main,quay=n<8;
        tenancy::Demand shopping;
        if(level>1)shopping=tenancy::Demand::publicRealm(town,s.deck,body,unsigned(n),
            length,avenue?.924:quay?.703:.332);
        double road=quay?3.11:avenue?4.7:1.75;
        double top=.1+(quay?.032:avenue?.018:.009);
        unsigned token=architecture::choice(lot.seed,unsigned(lot.family))&31u;
        // The outside tyre crosses the end plane by up to .303 m
        // on a six-metre radius. Provide a shoulder past the tangent.
        double paved=quay?length+2.*.396:length;
        kerbside::roadbed(kit,world,token,quay?highway:tarmac,body?paving:footway,paved,z,road,top,.1,false,unsigned(index));
        if(!level)return;
        double start=-x+std::min(.28*length,4.5),end=x-std::min(.28*length,4.5);
        // Clearance at every oblique intersection is determined from both
        // road widths and the sine of the real crossing angle.
        struct Gap {double lo,hi;};
        std::array<Gap,22> gaps{};
        int count=0;
        auto center=(s.a+s.b)*.5;
        auto e=(s.b-s.a)*(1./length);
        for(unsigned j=deck.firstStreet;j<deck.lastStreet;j++){
            if(j==unsigned(index))continue;
            auto& lane=town.streets[j];
            auto axis=lane.b-lane.a;
            double extent=axis.length();
            axis=axis*(1./extent);
            double sine=e.dot(axis.right());
            if(std::abs(sine)<1.e-7)continue;
            double offset=(lane.a-center).dot(axis.right())/sine;
            double along=(center+e*offset-lane.a).dot(axis);
            if(along<-depth||along>extent+depth)continue;
            double half=(.5*lane.width+z*std::abs(axis.dot(e)))/std::abs(sine)+.25;
            gaps[count++]={offset-half,offset+half};
        }
        std::sort(gaps.begin(),gaps.begin()+count,[](auto a,auto b){return a.lo<b.lo;});
        auto run=[&](double a,double b){
            if(b-a<1.6)return;
            double u=(a+b)*.5,r=b-a;
            for(int k:{-1,1}){
                auto side=world.shift({u,top,k*road}).yaw(k<0?yard::tau*.5:0.);
                kerbside::collector(kit,side,r,token,body?bronze:limestone,
                                    body||avenue?warm:cool,level);
                if(level<2)continue;
                if(tenancy::places()&2)
                    tenancy::verge(kit,world,lot,u,r,z-road,top,k,road,avenue,shopping);
                else if(avenue&&r>9.){
                    double l=std::min(r-1.,16.);
                    box(world,basalt,u,top+.25,k*(z-1.3),l,.5,2.);
                    box(world,body?vent:moss,u,top+.57,k*(z-1.3),l-.25,.23,1.78);
                }
                if(level>=3&&r>6.){
                    double pit=k*(road+.7);
                    for(double h=a+1.6;h<b-1.5;h+=18.){
                        // Street standards occupy the kerb. Leave the walking
                        // lane clear when this strip already has its own lights.
                        if(avenue&&(!(tenancy::places()&2)||!(tenancy::boulevard()&2))){
                            kit.profile(world,gunmetal,{h,top,pit},{h,top+3.41,pit+.27*k},.23,.25,1.,.49,.18);
                            box(world,bronze,h,top+3.63,pit+.25*k,.54,.67,.42);
                            box(world,warm,h,top+3.66,pit+.04*k,.41,.42,.09);
                        }
                    }
                }
            }
        };
        for(int j=0;j<count;j++){
            run(start,std::min(end,gaps[j].lo));
            start=std::max(start,gaps[j].hi);
        }
        run(start,end);
    }
    // A continuous haunched viaduct. The section opens under every reach,
    // with deeper webs next to the landing, a ballasted pontoon at sea or a
    // flared rock abutment ashore. Both rail axes follow metro::Link.
    void transferHall(const Axes& bed,double half,int hand,int railTint,int ceiling,bool lift=false){
        // Incoming and departing streams follow fixed lanes all the way
        // to the lift. The clerestory and both bends protect the private
        // end even when looking from above or down a neighbouring lane.
        using Guide=metro::Passageway;
        auto base=bed.shift({hand*half,0,0});
        auto axis=base.yaw(-hand*.25*plan::tau);
        auto trim=[&](int mat,double t,double y,double z,double w,double h,double d){
            box(base,mat,-hand*t,y,z,w,h,d);
        };
        // End the blind return just before the moving passenger shaft.
        // No bend or floor used by an occupied lane changes.
        trim(footway,lift?-.373:-.399,.006,0,lift?.746:.798,.12,6.81);
        trim(railTint,lift?-.564:-.765,1.52,-Guide::swing,.104,3.072,5.62);
        trim(ceiling,lift?3.745:3.632,3.119,0.,lift?8.721:8.947,.285,6.93);
        trim(railTint,Guide::lip+.02,2.81,-Guide::swing,.285,.363,5.65);
        const double stops[]={lift?-.602:-.8,Guide::start,Guide::start+.25*Guide::run,
            Guide::start+.75*Guide::run,Guide::start+Guide::run,
            Guide::start+1.25*Guide::run,Guide::start+1.75*Guide::run,Guide::lip};
        for(int j=-3;j<=3;j++){
            auto wall=[&](double t){
                return Kit::Frame{t,hand*Guide::at(t,j).z,1.491,.028,1.504,.04};
            };
            for(unsigned k=1;k<std::size(stops);k++)
                kit.loft(axis,std::abs(j)==3?railTint:ceiling,wall(stops[k-1]),wall(stops[k]));
            if(level>1)trim(bronze,Guide::lip,1.384,Guide::at(Guide::lip,j).z,.086,2.667,.078);
            if(level>1&&j<3){
                double z=Guide::at(Guide::lip,j+.5).z;
                bool inbound=(j>=0)==(hand>0);
                trim(inbound?warm:cool,Guide::lip+.169,2.798,z,.033,.062,.64);
                if(level>2)trim(iron,lift?-.485:-.684,1.254,z,.051,2.386,.812);
            }
        }
    }
#include "city-channel-spans.hpp"
    void bridge(){
        const auto& q=plan::routes(body).spans[index];
        auto h=elevation(q,body,index);
        bool rail=q.lane&&q.distance>=73.;
        tenancy::Demand platform;
        if(tenancy::places()&4){
            auto& town=fabric(body);
            unsigned nearSide=sub*2<h.count?q.a.deck:q.b.deck;
            if(nearSide>=town.islands.size())nearSide=sub*2<h.count?q.b.deck:q.a.deck;
            platform=tenancy::Demand::publicRealm(town,nearSide,body,
                110u+unsigned(sub),q.distance,rail?1.:.624);
        }
        double span=q.distance/h.count,x=.5*span;
        double grade=(h.y1-h.y0)/q.distance;
        double rise=h.y0+grade*span*(sub+.5)-h.low;
        double alpha=std::atan(grade);
        auto bed=world.shift({0,rise,0}).roll(alpha);
        auto longAxis=bed.yaw(.25*plan::tau);
        double u=x/std::cos(alpha);
        double half=rail?5.36:4.08;
        double rib=std::min({.140*u,5.25,rise*.14});
        int metal=(index%5<2?bronze:body?iron:gunmetal);
        const int white=body?(index%9==0?rust:limestone):enameled;
        const int shade=body?iron:patina;
        const int lamp=body?(index%2?warm:saffron):cool;
        // Leave an expansion joint between the haunches on the
        // bearing. The running deck above stays continuous.
        auto segment=[&](double v,double w){
            auto part=[&](double t){
                double deep=1.09+rib*std::pow(std::abs(t),3.);
                return Kit::Frame{t*(u-.016),0.,-.5*deep,half-.39,.5*deep,.62};
            };
            kit.loft(longAxis,white,part(v),part(w));
        };
        // Include all arched faces at every magnification.
        const double breaks[]={-1.,-.91,-.76,-.55,0.,.55,.76,.91,1.};
        for(int j=0;j<8;j++)segment(breaks[j],breaks[j+1]);
        box(bed,rail?track:footway,0,-.091,0,2*u,.314,2*half-.19);
        inlay(rail?1:0,rail?metro::lateral:0.);
        unsigned halls=0;
        if(tenancy::QuayBank::enabled()&&(!sub||sub+1==h.count)){
            const auto& city=fabric(body);
            if(!sub&&harbourEnd(q.a,city))halls|=1;
            if(sub+1==h.count&&harbourEnd(q.b,city))halls|=2;
        }
        if(!rail){
            if(!sub)transferHall(bed,u,-1,shade,white,halls&1);
            if(sub==h.count-1)transferHall(bed,u,1,shade,white,halls&2);
        }else if(rail&&(sub==0||sub+1==h.count)){
            // Both curb tops meet the rolled car floor. The car's
            // .2795 m datum was raised vertically, so project it along
            // the span as well as onto the normal before adding the deck.
            using Landing=metro::Transfer;
            metro::Link link(q,body,index);
            const double top=Landing::row+Landing::carBase*std::cos(alpha);
            const double centre=.5*(Landing::edge+Landing::back);
            const double breadth=Landing::back-Landing::edge;
            const double reach=.5*link.vehicle+Landing::extra;
            for(double end:{-1.,1.}){
                if(end<0?sub!=0:sub+1!=h.count)continue;
                double station=end*(u-link.stopAt)+Landing::carBase*std::sin(alpha);
                for(double side:{-1.,1.}){
                    auto apron=bed.shift({station,0.,side*centre});
                    const double bedTop=top-.062;
                    box(apron,iron,0,(bedTop+.056)*.5,0,2*reach,bedTop-.056,breadth);
                    box(apron,footway,0,top-.031,0,2*reach,.062,breadth);
                    box(apron,bronze,0,top+.001,-side*(breadth*.5-.176),2*reach,.002,.083);
                    for(double dir:{-1.,1.}){
                        // The side apron returns to the pedestrian
                        // walkway with the same gradient at either end.
                        auto ramp=apron.yaw(dir*plan::tau*.25);
                        kit.loft(ramp,footway,{reach,0,(top+.052)*.5,breadth*.5,(top-.052)*.5,0},
                                 {reach+Landing::slope,0,.059,breadth*.5,.007,0});
                        const double gate=dir*(link.vehicle*.5-Landing::gate);
                        box(apron,body?warm:cool,gate,top-.134,-side*(breadth*.5+.003),1.5,.052,.009);
                        if(level>=2)for(double sign:{-1.,1.}){
                            box(apron,white,gate+sign*.752,top+.001,0,.026,.002,breadth-.457);
                            box(apron,white,gate+sign*.955,top+.001,side*.226,.356,.002,.04);
                        }
                    }
                }
            }
        }
        for(int s:{-1,1}){
            double z=s*(half-.19);
            auto stops=tenancy::bridge(kit,bed,lot,u,half,s,rail,platform,halls);
            // Alternating cantilever luminaires seat on the crest of
            // the tide wall. A socket is never placed in a boarding
            // opening or in the swept envelope of the train.
            if(level>=2&&u>4.5){
                const int posts=std::max(1,int(2.*u/(rail?12.85:11.42)+.5));
                const double pitch=2.*u/posts;
                const int previous=kit.identity;
                for(int j=0;j<posts;j++){
                    if(((j+sub*posts+index)&1)!=(s>0))continue;
                    double x=pitch*(j+.5)-u;
                    if(stops.open(x,.57)){
                        if(!stops.open(x+2.14,.57)&&x+2.14<u-1.1)x+=2.14;
                        else if(!stops.open(x-2.14,.57)&&x-2.14>1.1-u)x-=2.14;
                        else continue;
                    }
                    double t=x/u;
                    double wave=.6+.34*std::sin((sub+.5+.5*t)*plan::tau+s*.82+index*.13);
                    auto socket=bed.shift({x,0,z+.36*s*wave}).yaw(s>0?.5*plan::tau:0.);
                    auto h=rail?5.12:4.38;
                    kit.identity=201+int(architecture::choice(lot.seed,331+j)%37u);
                    kit.profile(socket,metal,{0,.441,0},{0,h-.362,.146},.089,.112,.983,.591,.047);
                    kit.shaft(socket,metal,{0,h-.43,.141},{0,h+.075,.245},.063);
                    kit.shaft(socket,metal,{0,h+.075,.245},{0,h+.075,.645},.053);
                    box(socket,shade,0,h+.04,.824,.395,.116,.874);
                    box(socket,body?cool:warm,0,h-.043,.885,.321,.063,.633);
                    kit.parts.back().origin=5925361.f;
                    if(level>2){
                        kit.shaft(socket,white,{0,h+.073,.489},{0,h+.137,1.076},.045);
                        box(socket,metal,0,h+.093,1.239,.361,.095,.073);
                    }
                }
                kit.identity=previous;
            }
            double c=s*x;
            double height=rise+c*grade;
            bool end=s==1?sub==h.count-1:sub==0;
            if(end||s==1){
                auto pier=world.shift({c,0,0});
                double feet=end?std::max(0.,(s==1?q.b:q.a).y-h.low-.95):0.;
                double lower=height-feet;
                double shoulder=height-std::min(1.02,lower*.15);
                if(end){
                    tenancy::liftHouse(kit,pier,lot,platform,s,rail,half,feet,height,
                        halls&(s<0?1:2),s*grade);
                    landingPlate(q,s,pier,h.low,white,metal);
                }else{
                    double keel=body?0.:std::min(9.,.42*height);
                    if(!body){
                        kit.profile(pier,iron,{0,0.,0},{0,keel,0},8.3,6.45,.73,.96,.29);
                        if(level)kit.profile(pier,rust,{0,keel-.75,0},{0,keel+.5,0},8.56,6.58,.95,1.,.04);
                    }
                    double join=keel+.58*(shoulder-keel);
                    kit.profile(pier,white,{0,keel,0},{0,join,0},6.6,4.87,1.,.43,.04);
                    kit.profile(pier,white,{0,join-.13,0},{0,shoulder,0},9.72,half,.30,.99,.03);
                    if(level)kit.profile(pier,shade,{0,join-.7,0},{0,join+.7,0},3.17,2.49,.97,1.,.09);
                }
            }
            // The tide wall rises smoothly from hip height at a lookout to
            // shoulder height at a landing. A broad return holds the lights.
            stops.between(-u,u,[&](double l,double h){
                box(bed,shade,.5*(l+h),.28,z+.089*s,h-l-.044,.56,.31);
            });
            if(rail){
                double lane=s*metro::lateral;
                box(bed,iron,0,.13925,lane,2*u,.1465,.55);
                box(bed,track,0,.246,lane,2*u,.067,.37);
                if(level>1)box(bed,bronze,0,.148,lane+s*.315,2*u,.11,.08);
            }
            auto at=[&](double t,int band){
                double wave=.6+.34*std::sin((sub+.5+.5*t)*plan::tau+s*.82+index*.13);
                double l=.32,r=.97+.55*wave;
                if(band==1){l=r;r+=.121;}
                // The lamp is a narrow lens seated under the rail.
                // Its downward face and sides stay clear of the casting.
                else if(band==2){r=l;l-=.082;}
                return Kit::Frame{t*u,-z-.36*s*wave,(l+r)*.5,
                                  band==1?.24:band==2?.115:.144,(r-l)*.5,.18};
            };
            constexpr int count=6;
            for(int j=0;j<count;j++){
                double a=2.*j/count-1.,b=2.*(j+1)/count-1.;
                stops.between(a*u,b*u,[&](double l,double h){
                    auto lower=l==a*u?a:l/u,upper=h==b*u?b:h/u;
                    if(h-l<.001)return;
                    kit.loft(longAxis,white,at(lower,0),at(upper,0));
                    if(level)kit.loft(longAxis,metal,at(lower,1),at(upper,1));
                    if(level>=2)kit.loft(longAxis,lamp,at(lower,2),at(upper,2));
                });
            }
            if(level>1){
                // The fascia stops before each movement joint.
                // Its lower lip clears the deepest shoulder web, whose
                // heel is .702 m below the horizontal station datum.
                box(bed,shade,0,-.452,z-s*.11,2*u-.05,.574,.42);
                box(bed,metal,0,-.422,z+s*.121,2*u-.112,.19,.09);
                box(bed,lamp,0,-.18,z+s*.104,2*u-.112,.078,.115);
                // Tactile studs and paint are recessed at a public
                // exit. A boot crossing the outer rail must never
                // meet a separate raised heel on top of the ramp.
                if(halls&&!rail){
                    stops.between(-u,u,[&](double l,double h){
                        box(bed,white,.5*(l+h),.072,z-.59*s,h-l,.012,.08);
                    });
                }else box(bed,white,0,.072,z-(halls?.508:.59)*s,2*u,.012,.08);
            }
            if(level>=3){
                int n=std::max(1,int(u*.33));
                for(int k=0;k<n;k++){
                    double a=u*(2.*(k+.5)/n-1.);
                    if(!halls||rail||!stops.open(a,.39))
                        box(bed,body?warm:cool,a,.083,z-s*.41,.68,.032,.105);
                    if(rail)box(bed,gunmetal,a,.114,s*metro::lateral,.49,.108,1.34);
                    if(level==4){
                        box(bed,iron,a,-.346,z+s*.11,.39,.344,.17);
                        box(bed,enameled,a,-.39,z+s*.204,.27,.11,.03);
                    }
                }
            }
        }
        if(!body)shelter(q,h,bed,u,half,rail);
    }
    // A pressure port at the base of the elevator. Twenty sectors leave
    // an open central bore for the moving strand. The track is on the
    // outside. A group of five is a single flood compartment with one
    // elevated control house, two inclined elevators and two intake courts.
    void interchange(){
        const double f=body?49.:52.;
        const int group=index/5,k=index%5;
        const double sw=std::tan(plan::tau/40.);
        const auto base=world.shift({-94.,f,0});
        const Axes radial=base.yaw(plan::tau*.25);
        auto course=[&](int mat,double p,double q,double lo,double hi,double setback=0.){
            auto e=[&](double u){return Kit::Frame{u,0.,.5*(lo+hi),u*sw-setback,.5*(hi-lo),0.};};
            kit.loft(radial,mat,e(p),e(q));
        };
        int rock=body?basalt:gunmetal;
        int plaster=body?(group==2?brick:limestone):enameled;
        int glaze=body?atrium:waterglass;
        int film=body?bronze:patina;
        int lux=body?warm:cool;
        // The circular pressure drum, tidal return and outer concourse
        // close the entire annulus. Loading bays face the water.
        course(rock,18.,165.,-f,-10.7);
        course(plaster,17.4,159.2,-11.,-2.);
        course(glaze,16.9,160.,-7.9,-3.3);
        course(rock,16.,163.,-2.2,-.39);
        course(footway,16.,162.8,-.4,.02);
        course(iron,17.2,46.,0.,4.7);
        course(plaster,17.,45.5,4.7,7.2);
        // Unequal raised neighbourhoods compose a continuous amphitheatre.
        double height=std::array<double,5>{59.,123.,317.,189.,84.}[k];
        height*=std::array<double,4>{.72,1.15,.84,1.0}[group]*(body?.83:1.);
        double top=std::min(421.,height);
        double sweep=(group%2==0?1.:-1.)*(k==2?4.:1.);
        double fall=k==2?.37:k==1?.62:.87;
        double contour=std::min(1.,height/191.);
        double inward=63.+11.*contour;
        // Sculpted outer shell, a recessed residential band down its
        // centre, and an independent core bounding the elevator approach.
        kit.profile(base,plaster,{96.,-.1,0},{inward,top,sweep},48.,11.1,1.,fall,.12);
        kit.profile(base,glaze,{105.,.2,0},{inward+13.,top*.90,sweep},37.4,13.3,.76,fall,.21);
        kit.profile(base,film,{62.,4.,-4.1},{49.,top*.92,-3.2},29.,5.11,.81,.61,.09);
        kit.profile(base,rock,{104.,.01,-1.1},{107.,top*.32,1.01},39.,15.5,.99,.67,.05);
        kit.profile(base,glaze,{119.,.2,0},{112.,top*.29,0},28.,16.8,.93,.62,.18);
        if(k==2){
            kit.profile(base,bronze,{57.,6.,0},{51.,top+28.,0},14.,7.,1.,.26,.09);
            kit.profile(base,atrium,{51.,top-8.,0},{51.,top+22.,0},9.71,6.45,.75,.35,.36);
        }
        if(!level)return;
        // The outer windows share the sloping structural datum. There
        // is no open colonnade. The crown, crest and floor diaphragms
        // meet the solid pressure hull along their entire inner faces.
        course(lux,159.93,160.11,-4.01,-3.77,.04);
        course(bronze,161.78,162.37,0.,1.16,.06);
        for(int t=0;t<3;t++){
            double r=123.-t*9.;
            double y=4.+t*(5.+11.*contour);
            kit.profile(base,plaster,{r,y-1.6,0},{r-.41,y,0},28.+t*1.1,17.4-t*.79,1.,.97,.027);
            if(level>1)kit.profile(base,k==2?warm:bronze,{r,y-.61,0},{r-.32,y-.39,0},28.16+t*1.1,17.59-t*.79,.94,.98,.014);
        }
        course(footway,22.6,43.2,7.2,7.46);
        course(lux,18.1,18.7,7.2,7.44);
        if(level<2)return;
        for(int k=0;k<6;k++){
            double t=k/6.;
            double y=6.+t*(top-10.);
            double r=94.+t*(inward-94.);
            double a=1.-t*(1.-fall);
            kit.profile(base,k%3?film:limestone,{r,y-1.,sweep*t},{r-.22,y+.07,sweep*t},42.*a+5.1,12.*a+.81,.99,.96,.04);
        }
        for(int s:{-1,1}){
            double z=s*17.4;
            kit.profile(base,plaster,{141.,0.,z},{129.,13.4,s*15.25},11.,4.18,1.,.68,.04);
            kit.profile(base,glaze,{145.,.12,z},{134.,12.5,s*15.74},8.7,4.24,.96,.48,.18);
            box(base,bronze,149.,1.29,z*.78,3.54,2.58,2.7);
            box(base,lux,149.,2.71,z*.78,3.1,.22,2.14);
            if(level>2){
                for(int j=0;j<4;j++){
                    double slot=4.+5.75*j;
                    box(base,obsidian,164.1,-13.,s*slot,1.83,6.14,1.8);
                    box(base,letter,160.23,-4.88,s*slot,.32,1.2,3.32);
                    box(base,lux,160.94,-2.14,s*slot,1.,.23,3.32);
                }
                for(int j=0;j<13;j++){
                    double xp=32.4+j*.748;
                    box(base,limestone,xp,6.35+j*.21,s*4.12,.77,2.3,1.84);
                    box(base,bronze,xp-.39,7.39+j*.21,s*4.12,.068,.12,1.84);
                }
            }
        }
        if(level<3)return;
        for(double r=98.;r<139.;r+=4.24){
            for(int s:{-1,1}){
                double z=s*(r*sw-1.);
                box(base,iron,r,.56,z,3.69,1.12,1.89);
                box(base,footway,r,1.16,z,3.8,.24,1.99);
                if(level>3)box(base,lux,r+.17,1.27,z,3.1,.16,.29);
            }
        }
    }
};
}
inline std::vector<Parcel> districtLots(int id){return civil::lots(id);}
IN_TOWN void developSite(yard::Kit& out,const Parcel& lot)
#ifdef PART_TOWN
{
    if(lot.family<8){developParcel(out,lot);return;}
    if(lot.family==14||lot.family==15){conurbation::PublicWorks(out,lot).construct();return;}
    if(lot.family==13){piazza::Court(out,lot).construct();return;}
    const size_t first=out.parts.size();
    int prior=out.identity;
    out.identity=1+int(architecture::choice(lot.seed,81)&0x7fffu);
    civil::Construction job(out,lot);
    if(lot.family==8)job.hull();
    else if(lot.family==9)job.thoroughfare();
    else if(lot.family==10)job.bridge();
    else if(lot.family==12)job.terrace();
    else job.interchange();
    const unsigned marker=0x400000u|((unsigned(lot.seed)&127u)<<12)|((lot.family==11?3u:0u)<<9)|(lot.family==11?228u:174u);
    for(size_t i=first;i<out.parts.size();i++){
        auto& form=out.parts[i];
        // Preserve the tread marker and four directed gallery and
        // service-light lenses on bridge and roadside concessions.
        if(form.origin>=5505024.f&&form.origin<=6356998.f)continue;
        if(!(form.origin>=4194304.f&&form.origin<4718592.f))form.origin=float(marker);
    }
    out.identity=prior;
}
#else
;
#endif
}
