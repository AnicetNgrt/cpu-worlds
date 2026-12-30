#pragma once
#include "habitat-coupling.hpp"
#include "habitat-orbits.hpp"
#include "habitat-keel-data.hpp"
#include "habitat-exchange.hpp"

namespace peri::yard {
// Each convoy has a sister city on the same circular track. The origin of
// the pilot's pose stays with the lead vessel all the way through docking.
// Polling another simulation or rounding to integral positions would make
// the two hulls slip apart at orbital velocity.
struct CityShip:Exchange {
    using Station=fleet::Track::Capital;
    static Axes cityFrame(const Axes& lead,const Station& b){
        return lead.shift({0,b.y,b.z}).pitch(-b.phase);
    }
    static Frame locate(const Station& b,Frame p,double sign){
        return {p.z*b.scale,sign*p.x*b.beam,p.y*b.scale,p.w*b.beam,p.h*b.scale,p.corner};
    }
    static double distanceTo(const Axes& a,Pt start,Pt end){
        const Pt d=end-start;
        return (a.base+start+d*std::clamp(-(a.base+start).dp(d)/std::max(1.e-9,d.dp(d)),0.,1.)).size();
    }
    // A hard line follows the actual slope of each panel, so the feeder
    // and handrails lie on the exposed surface even across a long taper.
    void conduitRun(const Axes& a,Frame l,Frame r,int material,int serial,double lens){
        for(int side:{-1,1}){
            const auto p=Pt{l.x+side*l.w,l.y,l.z};
            const auto q=Pt{r.x+side*r.w,r.y,r.z};
            const Pt b=a.dir(p),c=a.dir(q);
            const double range=distanceTo(a,b,c);
            if(range>lens*55.)continue;
            const auto axis=(q-p).unit();
            Pt tangent=Pt{double(side),0.,0.};
            const auto normal=(tangent-axis*axis.dp(tangent)).unit();
            const auto transverse=axis.cp(normal);
            const Axes strip{a.at(p),a.dir(normal),a.dir(transverse),a.dir(axis)};
            const double span=(q-p).size();
            // The spine has a shallow inset and service lines. Lateral
            // segmentation restricts primary and reflected bounds alike.
            const int n=std::max(1,int(std::ceil(span/1670.)));
            const double step=span/n;
            for(int j=0;j<n;j++){
                const auto block=strip.shift({0,0,(j+.5)*step});
                const double nearest=std::max(.0,block.base.size()-.5*step);
                if(nearest>lens*55.)continue;
                box(block,graphite,{.4,0,0},{9.,24.,step-.75});
                box(block,material,{4.83,6.,0},{3.92,7.3,step-1.6});
                if(nearest>lens*17.)continue;
                shaft(block,brass,{5.,-7.,-.5*step},{5.,-7.,.5*step},1.88);
                box(block,stateroom,{5.7,.34,0},{2.85,4.14,step-4.1});
                // A lock every 96 m, illuminated from a recessed fascia.
                const int m=std::max(1,int(step/96.));
                for(int k=0;k<m;k++){
                    const auto lock=block.shift({5.22,0,(k+.5-.5*m)*(step/m)});
                    if(!resolved(lock,13.2))continue;
                    box(lock,carbon,{0,0,0},{5.,25.,11.1});
                    box(lock,(serial+k)%5?thermal:emblem,{1.9,0,0},{5.3,24.,7.3});
                    box(lock,grill,{4.3,4.,0},{2.1,10.7,6.6});
                    box(lock,side>0?lampIce:lampHeat,{5.2,1.1,0},{.9,.94,5.8});
                    if(!resolved(lock,2.1))continue;
                    const auto seal=lock.yaw(tau*.25);
                    axial(seal,shield,4.,5.9,2.5);
                    axial(seal,brass,5.8,6.12,2.18);
                    axial(seal,airlock,6.,6.24,2.08);
                    for(double dx:{-1.,1.}){
                        box(lock,burnish,{5.,-4.,dx*2.7},{1.61,12.,1.6});
                        box(lock,caution,{5.9,-8.,dx*2.7},{.38,1.57,1.47});
                    }
                }
            }
        }
    }
    // The survey crew traverses the pressure apron, stops at each
    // service post and plugs into its diagnostic port. The same dwell
    // repeats across the signed phase wrap in either direction of time.
    struct Inspection {
        double x,plug;
        static Inspection at(double clock,int berth){
            const double phase=clock/(87.+4.*(berth%5))+2.37*berth/tau;
            const double p=std::abs(phase-std::round(phase));
            auto smooth=[](double t){
                const double u=std::clamp(t,0.,1.);
                return u*u*u*(10.+u*(6.*u-15.));
            };
            // Both velocity and acceleration vanish before engagement.
            return {93.-186.*smooth((p-.074)/.352),
                    smooth((.068-std::min(p,.5-p))/.035)};
        }
    };
    void inspectionWay(const Axes& track){
        // Narrow webs leave both shoulders of the round rails free.
        // The ties sit behind the rollers and seat into the flat sill.
        for(double side:{-1.,1.}){
            const auto beam=track.shift({0.,side*2.11,0.});
            shaft(beam,burnish,{-110.,0,0},{110.,0,0},.68);
            box(beam,graphite,{0.,0.,-1.04},{220.,.32,1.});
            for(double end:{-108.,108.}){
                box(beam,shield,{end,0.,.04},{1.37,2.38,2.46});
                box(beam,caution,{end,0.,1.32},{1.08,1.92,.17});
            }
            const auto post=track.shift({93.*side,5.48,0.});
            axial(post,graphite,-1.82,-.21,1.06);
            axial(post,brass,-.27,.13,.86);
            axial(post,airlock,.08,.21,.65);
        }
        for(int j=-7;j<=7;++j)
            box(track,graphite,{15.*j,0.,-1.59},{.87,6.6,.38});
    }
    void inspectionTrucks(const Axes& track,double x,bool close){
        // With no gravity, a wheel riding on top is insufficient. A
        // second roller engages the lower outboard quadrant at 4:3.
        // The two unit contact normals have opposite vertical signs.
        // Axial rotation comes from actual carriage displacement.
        for(double end:{-1.,1.}){
            const auto truck=track.shift({x+end*5.79,0.,0.});
            shaft(truck,oxidized,{0.,-3.98,1.38},{0.,3.98,1.38},.24);
            for(double s:{-1.,1.}){
                const auto drive=truck.shift({0.,s*2.11,1.38}).pitch(-tau*.25).roll(x/.7);
                axial(drive,carbon,-.38,.38,.7);
                const auto root=truck.shift({0.,s*(2.11+.8*1.09),-.6*1.09});
                const Axes axle{root.base,root.x,root.y*.8-root.z*(s*.6),root.y*(s*.6)+root.z*.8};
                const auto roller=axle.roll(-s*x/.41);
                axial(roller,carbon,-.26,.26,.41);
                axial(axle,brass,.26,1.55,.155);
                shaft(truck,titanium,{0.,s*3.912,.586},{0.,s*3.912,1.38},.216);
                shaft(truck,shield,{0.,s*1.12,1.38},{0.,s*1.12,2.58},.32);
                if(!close)continue;
                const auto hub=drive.shift({0.,0.,s*.43});
                axial(hub,brass,-.054,.054,.51);
                box(hub,caution,{.363,0.,s*.08},{.224,.139,.064});
                box(roller,brass,{.281,0.,.281},{.154,.121,.056});
                oval(truck,burnish,{0.,s*3.912,1.38},{.64,.64,.64});
            }
        }
    }
    void inspectionCab(const Axes& track,const Inspection& at,int berth,bool close){
        const auto car=track.shift({at.x,0.,3.02});
        box(car,shield,{0,0,.7},{15.7,6.8,2.6});
        loft(car,ceramic,{1.9,0,0,6.7,4.1,.37},{6.7,.1,.2,5.9,3.8,.29});
        box(car,windshield,{0,.61,6.71},{10.4,2.83,.22});
        parts.back().origin=float(128+berth);
        box(car,graphite,{0,-1.7,6.89},{11.6,1.51,.64});
        for(double side:{-1.,1.}){
            box(car,lampIce,{side*4.4,-1.59,7.37},{1.31,.53,.42});
            if(!close)continue;
            const auto truck=car.shift({side*5.79,0.,0.});
            shaft(truck,oxidized,{0.,-.82,4.88},{.57*side,5.23,1.91},.24);
            oval(truck,lampHeat,{.57*side,5.23,1.91},{.73,.73,.61});
        }
        const auto head=track.shift({at.x,5.48,0.});
        shaft(head,shield,{0.,-2.58,5.31},{0.,0.,3.56},.74);
        axial(head,graphite,2.76,4.07,.84);
        const double tip=.21+1.83*(1.-at.plug);
        axial(head,brass,tip+.2,2.98,.49);
        axial(head,hose,tip,tip+.28,.62);
        if(close)axial(head,at.plug>.999?lampGo:lampIce,4.04,4.19,.57);
    }
    void transferRail(const Axes& port,double clock,int berth,double lens){
        const auto track=port.shift({0.,65.,72.6});
        const auto at=Inspection::at(clock,berth);
        bool close=track.at({at.x,0.,3.02}).size()<lens*3.4;
        inspectionWay(track);
        inspectionTrucks(track,at.x,close);
        inspectionCab(track,at,berth,close);
    }
    void grapples(const Axes& port,double latch,double d,double lens){
        // An approaching feeder's 5.96 m pressure flange clears the
        // stowed jaws. A two-stage collar closes behind its mating face.
        for(int j=0;j<8;++j){
            const auto arm=port.roll((j+.5)*tau/8.);
            const double grip=7.21-3.94*latch;
            // The rod and shoe slide ahead of the fixed track. Its
            // bearing stays attached to the socket through the stroke.
            box(arm,shield,{0.,8.55,129.03},{1.54,1.66,4.14});
            box(arm,graphite,{0.,6.11,130.84},{1.35,5.9,.39});
            shaft(arm,oxidized,{0.,8.55,131.37},{0.,grip,131.37},.31);
            box(arm,j%2?burnish:caution,{0.,grip,131.37},{1.21,.58,.588});
            shaft(arm,brass,{-.89,8.52,131.21},{.89,8.52,131.21},.34);
            if(d>lens*1.6)continue;
            box(arm,latch>.98?lampGo:lampIce,{0.,8.53,131.62},{.67,.31,.23});
        }
    }
    void bayFront(const Axes& front,const fleet::Track& q,double lens,double clock){
        // Eight ports are registered to the corresponding moving ferry.
        // Transfer booms reach the capture face at z = +130 m. Approach
        // fines use local metre distances, independent of the city size.
        for(int i=0;i<8;i++){
            const double s=i%2?1.:-1.,y=((i>>1)-1.5)*188.;
            const Axes port=front.shift({s*491.,y,0});
            const double d=port.base.size();
            if(d>lens*540.)continue;
            loft(port,shield,{-16,0,0,177,91,.38},{47,0,0,147,79,.34});
            loft(port,ceramic,{45,0,0,148,81,.26},{61,0,0,144,72,.19});
            box(port,core,{0,0,61.},{253.,93.,6.});
            box(port,panorama,{0,53.,62.},{214.,14.,6.});
            box(port,thermal,{0,66.,63.},{227.,12.,16.});
            axial(port,burnish,60.,91.,39.);
            axial(port,graphite,86.,107.,34.);
            axial(port,brass,99.,106.,35.);
            axial(port,airlock,106.,111.,29.);
            axial(port,thermal,110.,127.,13.);
            axial(port,graphite,126.,130.,8.);
            axial(port,cabin,129.8,130.56,6.14);
            if(d>lens*45.)continue;
            const auto transfer=fleet::passage(q,clock,i);
            const int signal=transfer.latch>.98?lampGo:transfer.position<.04?lampHeat:lampIce;
            if(d<lens*21.)transferRail(port,clock,i,lens);
            if(d<lens*6.)grapples(port,transfer.latch,d,lens);
            for(double sign:{-1.,1.}){
                const auto bracket=port.shift({sign*95.,2.,66.});
                loft(bracket,shield,{-9.,0.,0,27,42,.35},{22.,-sign*7.,1,21,31,.31});
                loft(bracket,cerulean,{21.,-sign*7.,1,22,32,.31},{51.,-sign*24.,0,11,14,.37});
                box(bracket,panorama,{-sign*10.,7.,23.},{41.,17.,11.});
                box(bracket,registry,{-sign*4.,-17.,23.},{23.,13.,2.});
                box(bracket,graphite,{-sign*24.,.5,51.},{17.,21.,3.8});
                box(bracket,signal,{-sign*24.,6.2,53.},{12.3,3.6,.65});
                box(bracket,sign>0?lampGo:lampStop,{-sign*24.,-2.,53.},{10.2,8.6,.67});
                if(d>lens*14.)continue;
                for(int j=-2;j<3;j++)
                    box(bracket,carbon,{-sign*24.,-2.+1.78*j,53.48},{13.6,.51,1.32});
                for(double upper:{-1.,1.}){
                    const auto joint=Pt{-sign*19.8,upper*13.,48.};
                    const auto socket=Pt{sign*10.,upper*35.4,6.};
                    shaft(bracket,oxidized,socket,joint,1.66);
                    shaft(bracket,brass,socket+(joint-socket)*.16,socket+(joint-socket)*.63,2.27);
                    oval(bracket,graphite,joint,{5.4,4.7,5.9});
                    box(bracket,thermal,{sign*10.,upper*35.4,6.},{11.,8.7,9.3});
                }
                box(bracket,registry,{-sign*9.,7.,35.5},{12.2,7.1,1.4});
                for(int j=0;j<8;++j){
                    const auto tongue=port.shift({sign*(24.+j*13.8),52.,66.});
                    box(tongue,graphite,{0.,0.,0.},{.96,15.,3.71});
                    box(tongue,lampIce,{.26,7.,.74},{1.41,.84,3.54});
                }
            }
            if(d>lens*15.)continue;
            for(int j=0;j<16;++j){
                const auto flank=port.roll(j*tau/16.);
                shaft(flank,j%2?brass:oxidized,{0,33.,91.},{0,16.,124.},2.48);
                box(flank,carbon,{0,29.,108.},{7.4,3.71,7.9});
                box(flank,(q.key+j)%4?signal:lampHeat,{0,29.,112.},{4.7,2.1,1.22});
                // Alternating stations carry the moving shoes above.
                if(d>lens*2.7||j%2)continue;
                box(flank,carbon,{0,7.6,128.},{1.92,1.3,6.22});
                box(flank,j%3?burnish:caution,{0,7.6,131.},{1.72,1.1,1.18});
            }
        }
    }
    void metropolisHull(const Axes& a,const fleet::Track& q,double lens,double clock){
        const auto& b=q.city;
        const int saved=identity;
        identity=60+q.ordinal;
        // The hull is followed by the orbital equipment for this world.
        // Keep the original order of all coincident core surfaces.
        const int outfit=(q.ordinal/fleet::ships)*fleet::ships+q.style;
        const bool fit=a.base.size()<1.29*b.half+lens*55.;
        for(auto plan:{keel::section[q.style],keel::crown[outfit]})
        for(auto p=plan.first;p!=plan.last;++p){
            for(int side=p->mirror?-1:1;side<=1;side+=2){
                const auto l=locate(b,p->l,side),r=locate(b,p->r,side);
                loft(a,p->skin,l,r);
                if(!fit||r.z-l.z<170.*b.scale||p->skin==brass||p->skin==stateroom||p->skin==panorama)continue;
                conduitRun(a,l,r,p->skin==ceramic?cerulean:thermal,int(p-plan.first),lens);
            }
        }
        // Two recessed power banks fill the ends of the refractory shoes.
        // Ducts cut the dark face at the scale of a passenger terminal.
        for(double sign:{-1.,1.}){
            const auto foot=a.shift({sign*79.*b.beam,-10.*b.scale,-b.half});
            for(int i=-1;i<=1;i++){
                const double r=b.scale*(i==0?11.2:8.);
                const auto drive=foot.shift({i*20.*b.beam,0,0});
                axial(drive,shield,-4.,11.,r*1.14);
                axial(drive,graphite,-6.,-2.,r*1.07);
                axial(drive,brass,-7.,-4.,r*.942);
                axial(drive,core,-9.,-5.,r*.89);
                axial(drive,exhaust,-10.,-7.,r*.77);
                if(drive.base.size()>lens*55.)continue;
                for(int k=0;k<16;k++){
                    const auto seam=drive.roll(tau*k/16.);
                    box(seam,burnish,{0,.92*r,-8.},{.273*r,.18*r,17.});
                    box(seam,carbon,{0,.84*r,-12.},{.147*r,.08*r,9.});
                }
            }
        }
        bayFront(a.shift({0,0,b.half}),q,lens,clock);
        identity=saved;
    }
    void transfer(const Axes& lead,const fleet::Track& q,double t,double lens){
        const int old=identity;
        identity=30+q.ordinal;
        for(int i=0;i<8;++i){
            const auto o=fleet::shuttle(q,t,i);
            const auto p=lead.shift({o.x,o.y,o.z}).pitch(-q.city.phase).yaw(tau*.5);
            const double r=p.base.size();
            if(r>lens*257.)continue;
            if(r<lens*53.){
                tender(p,r<=lens*9.?(i%2?-1:1):0);
            }
            else{
                loft(p,thermal,{-57.,0,0,19.,8.,.61},{42.,0,0,13.,8.,.45});
                loft(p,ceramic,{41.,0,0,13.,8.,.45},{55.,0,0,3.6,3.6,.41});
            }
        }
        identity=old;
    }
};
}
