#pragma once
#include "habitat-coupling.hpp"
#include "habitat-orbits.hpp"
#include "habitat-survey.hpp"

// Each physical orbit has one absolute moving frame. Subtraction is in
// double precision before any part enters the camera-relative SIMD tree.
namespace peri::yard {
struct Watch {
    using Orbit=fleet::Pose;
    using Track=fleet::Track;
    static unsigned staging(){
        static const unsigned bits=[]{
            const char* p=std::getenv("PERI_HABITAT_STAGE");
            return p?unsigned(std::atoi(p)&7):7u;
        }();
        return bits;
    }
    // Test whether *any* primary fleet surface could reach this worker.
    // Once a view is admitted it still receives the complete set of
    // casters and reflection surfaces. The five planes include the
    // worker's own overlap and a guard for the projection at its edges.
    struct Window {
        Pt planes[5];
        Window(const Camera& c,const colonies::Aperture& view){
            const auto f=point(c.forward),r=point(c.right),u=point(c.up);
            const double tangent=2.*c.tanHalf/c.h;
            planes[0]=f;
            planes[1]=r+f*((.5*c.w-view.x0+5)*tangent);
            planes[2]=f*((view.x1-.5*c.w+5)*tangent)-r;
            planes[3]=u+f*((view.y1-.5*c.h+5)*tangent);
            planes[4]=f*((.5*c.h-view.y0+5)*tangent)-u;
        }
        bool contains(const Axes& frame,Pt half)const{
            for(Pt n:planes){
                double d=frame.base.dp(n);
                if(d>=0)continue;
                double reach=std::abs(frame.x.dp(n))*half.x+std::abs(frame.y.dp(n))*half.y+
                    std::abs(frame.z.dp(n))*half.z;
                if(d+reach < -.025-2.e-6*reach)return false;
            }
            return true;
        }
        struct Band {double x=0.,y=0.;};
        static constexpr unsigned sectors=16;
        static const auto& supports(int outfit){
            // Every longitudinal band touched by a loft receives
            // both end sections and the complete rectangular support.
            // Scale and reflect it with the same Keplerian chart as
            // CityShip. The metre allowance includes the exposed docks,
            // engine nozzles, tram heads and fittings on its shoulders.
            static const auto bands=[]{
                constexpr int n=fleet::ships*fleet::worlds;
                static_assert(std::size(keel::crown)==n);
                std::array<std::array<Band,sectors>,n> all{};
                for(int i=0;i<n;i++){
                    for(auto plan:{keel::section[i%fleet::ships],keel::crown[i]})
                    for(auto p=plan.first;p!=plan.last;++p){
                        const auto& a=p->l;const auto& b=p->r;
                        const double x=std::max(std::abs(a.x),std::abs(b.x))+std::max(a.w,b.w);
                        const double y=std::max(std::abs(a.y),std::abs(b.y))+std::max(a.h,b.h);
                        for(unsigned k=0;k<sectors;k++){
                            if(b.z<double(k)*2000./sectors-1000.||a.z>double(k+1)*2000./sectors-1000.)continue;
                            auto& bin=all[i][k];
                            bin.x=std::max(bin.x,x);bin.y=std::max(bin.y,y);
                        }
                    }
                }
                return all;
            }();
            return bands[outfit];
        }
        static Pt half(const Track& q,unsigned k){
            const auto v=supports((q.ordinal/fleet::ships)*fleet::ships+q.style)[k];
            return {v.x*q.city.beam+1120.,v.y*q.city.scale+860.,q.city.half/sectors+760.};
        }
        static double along(const Track& q,unsigned k){
            return q.city.half*((2.*k+1.)/sectors-1.);
        }
        static std::pair<Axes,Pt> feeder(const Track& q,const Axes& lead){
            const auto& b=q.city;
            const double y=b.y+(b.half+187.)*b.s,z=b.z+(b.half+187.)*b.c;
            auto a=lead.shift({0.,.5*(y-1480.),.5*(z-q.half-1720.)});
            return {a,Pt{2450.,.5*std::abs(y+1480.)+700.,.5*std::abs(z+q.half+1720.)+700.}};
        }
        bool operator()(const Track& q,const Orbit&,const Axes& lead,bool service,bool city,bool shuttle)const{
            if(!(staging()&2))return true;
            if(service&&contains(lead,{3110,2480,q.half+5280.}))return true;
            if(shuttle){
                auto a=feeder(q,lead);
                if(contains(a.first,a.second))return true;
            }
            if(!city)return false;
            const auto origin=CityShip::cityFrame(lead,q.city);
            for(unsigned k=0;k<sectors;k++)
                if(contains(origin.shift({0,0,along(q,k)}),half(q,k)))return true;
            return false;
        }
    };
    static Pt pointOf(ephemeris::Vector v){return {v.x,v.y,v.z};}
    static Pt eye(const Camera& c,int w){
        if(c.nearBody==w)return Pt{c.nearEye[0],c.nearEye[1],c.nearEye[2]}*1.e6;
        return (point(c.pos)-point(world[w].pos))*1.e6;
    }
    static bool sphere(Pt p,double radius,double zoom,const Camera& c,const colonies::Aperture& view){
        const double z=p.dp(point(c.forward));
        if(z+radius<.018)return false;
        if(z<radius)return true;
        const double x=p.dp(point(c.right)),y=-p.dp(point(c.up));
        auto touches=[&](double k,int a,int b,double half){
            const double n=k-radius,m=k+radius;
            return n*zoom<=(b+2-half)*(n<0?z-radius:z+radius)&&
                   m*zoom>=(a-2-half)*(m<0?z+radius:z-radius);
        };
        return touches(x,view.x0,view.x1,.5*c.w)&&touches(y,view.y0,view.y1,.5*c.h);
    }
    // A conservative horizon veto. The analytic surface traces still own
    // true depth, including terrain, the rings and atmospheric segments.
    static bool hidden(Pt p,Pt eye,double r,double extent){
        const double sq=p.dp(p),at=-p.dp(eye);
        if(at<=0||at>=sq)return false;
        const double min=r-extent-120000.;
        return (eye+p*(at/sq)).dp(eye+p*(at/sq))<min*min;
    }
    template<class Receive> static bool each(const Camera& c,colonies::Aperture view,Receive receive){
        if(!fleet::enabled()||c.nearBody==-2)return false;
        const double zoom=.5*c.h/c.tanHalf;
        const double t=c.preciseTime();
        const int observer=c.nearBody>=0?c.nearBody:ephemeris::body();
        for(int i=0;i<fleet::worlds;i++){
            if(ephemeris::travelling()&&ephemeris::domain(i)!=ephemeris::domain(observer))continue;
            const Pt e=eye(c,i);
            const double high=fleet::track(i,4).radius;
            const double range=high+zoom*4.2*fleet::flagship[i];
            if(e.dp(e)>range*range)continue;
            for(int j=0;j<fleet::ships;j++){
                const auto& tr=fleet::track(i,j);
                const auto q=fleet::at(tr,t);
                const Pt p=pointOf(q.center)-e;
                // Include tenders in the broad phase even if the primary
                // hull is outside this worker's rectangle. Site crews and
                // reflected hulls stay present around a visiting player.
                const Axes lead{p,pointOf(q.local.x),pointOf(q.local.y),pointOf(q.local.z)};
                const auto city=CityShip::cityFrame(lead,tr.city);
                const double margin=tr.half+5140.,extent=tr.city.half*1.26;
                const bool service=p.dp(p)<=zoom*zoom*tr.half*tr.half*9.&&
                    (p.dp(p)<=12600.*12600.||sphere(p,margin,zoom,c,view))&&
                    !hidden(p,e,fleet::radius[i],margin);
                // Include the eight transfer lanes even when neither
                // terminal is in this aperture. At most 13.6 km ahead.
                const auto ferry=lead.at({0.,0.,-8400.});
                const bool shuttle=p.dp(p)<(14000.+zoom*257.)*(14000.+zoom*257.)&&
                    sphere(ferry,8000.,zoom,c,view)&&!hidden(ferry,e,fleet::radius[i],8000.);
                const auto at=city.base;
                const bool capital=at.dp(at)<=zoom*zoom*extent*extent*11.&&
                    (at.dp(at)<extent*extent||sphere(at,extent,zoom,c,view))&&
                    !hidden(at,e,fleet::radius[i],extent);
                if((service||capital||shuttle)&&receive(tr,q,lead,service,capital,shuttle))return true;
            }
        }
        return false;
    }
    static bool present(const Camera& c){
        if(!fleet::enabled())return false;
        // A camera's admission test is shared by many independent tiles.
        struct Tag {
            bool ready=false;
            double t=0.;
            int observer=-3;
            Vec pos{},forward{},up{},right{};
            float lens=0;
            int w=0,h=0,near=-3;
            double eye[3]{};
            bool yes=false;
            colonies::Aperture aperture{};
        };
        static thread_local Tag v;
        auto eq=[](Vec a,Vec b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
        const auto aperture=colonies::workerFrame.cover(c.w,c.h);
        if(!v.ready||!v.aperture.contains(aperture)||!aperture.contains(v.aperture)||
           v.t!=c.preciseTime()||v.observer!=ephemeris::body()||v.near!=c.nearBody||
           !eq(v.pos,c.pos)||!eq(v.forward,c.forward)||!eq(v.up,c.up)||!eq(v.right,c.right)||
           c.w!=v.w||c.h!=v.h||v.lens!=c.tanHalf||
           v.eye[0]!=c.nearEye[0]||v.eye[1]!=c.nearEye[1]||v.eye[2]!=c.nearEye[2]){
            v={true,c.preciseTime(),ephemeris::body(),c.pos,c.forward,c.up,c.right,c.tanHalf,c.w,c.h,c.nearBody,
               {c.nearEye[0],c.nearEye[1],c.nearEye[2]},each(c,aperture,Window(c,aperture)),aperture};
        }
        return v.yes;
    }
};

struct Armada:SurveyBench {
    using Track=fleet::Track;
    bool docked=false;
    const Track* nearestTrack=nullptr;
    Axes quay;
    Pt focus{};
    double nearest=1.e30,chart=0,cityRadius=0;
    bool detail(const Axes& p,double distance)const{return at(p,distance*scale);}
    double scale=1.;
    static int livery(int key){
        constexpr int options[]={enamel,cerulean,brass,battered,shield,laminate};
        return options[key%6];
    }
    // Six interlocking forward sections form a tapered, layered bow.
    // The bridge glazing is recessed behind a pressure brow and paired
    // docking radars. The spines are separated from the crew spaces.
    void conning(const Axes& a,const Track& q){
        const double h=q.half;
        const int paint=livery(q.key);
        const auto tip=a.shift({0,0,h});
        const double b=(q.style==2?.70:1.)*(87.+3*(q.key%6));
        skin(a,shield,{{h*.51,0,9,38,31,.65},{h-262,0,17,b*.76,56,.41},
            {h-169,0,26,b,82,.59},{h-51,0,1.5,b*.69,48,.46},{h,0,-12,b*.28,24,.51}});
        skin(tip,ceramic,{{-299,0,54,b*.42,21,.58},{-199,0,92,b*.72,51,.65},
                         {-81,0,83,b*.58,27,.56},{-26,0,34,b*.32,15,.41}});
        skin(tip,panorama,{{-260.,0,93,b*.63,14,.62},{-179.,0,117,b*.8,11,.45},
                           {-88.,0,96,b*.675,9,.51},{-44.,0,60,b*.43,6,.64}});
        skin(tip,composite,{{-260.,0,119,b*.57,13,.4},{-185.,0,137,b*.85,14,.44},
                            {-83.,0,114,b*.68,12,.5},{-43.,0,71,b*.45,8,.44}});
        for(int sign:{-1,1}){
            const double s=sign;
            skin(tip,s>0?paint:thermal,{{-357.,s*b*.53,46,16,29,.31},{-188.,s*b*.96,41,21,54,.43},
                {-78.,s*b*.79,22.,18,47,.39},{-4.,s*b*.41,-1,12,23,.51}});
            loft(tip,emblem,{-196.,s*b*.96,41,23,56,.43},{-159.,s*b*.925,36.,22,53,.42});
            const auto eye=tip.shift({s*b*.36,-15.,-3.});
            axial(eye,titanium,-65.,2.,11.);
            axial(eye,brass,-2.,4.,11.4);
            axial(eye,cabin,4.,5.,8.81);
            auto prow=tip.shift({s*b*.747,24.,-76.});
            oval(prow,s>0?lampGo:lampStop,{s*18.,0,5.},{4.,3.,5.});
            if(!focal&&!detail(tip,9900.))continue;
            for(int k=0;k<8;k++){
                const auto window=tip.shift({s*b*(.79-.012*k),117.-2.4*k,-180.+12.*k}).yaw(s*tau*.25).roll(.169*s);
                box(window,carbon,{0,0,0},{1.8,24.2,6});
                box(window,titanium,{0,0,3.1},{.8,23,1.6});
            }
            const auto mast=tip.shift({s*36,141,-204});
            const double height=s>0?87.:44.;
            shaft(mast,graphite,{0,-12.,0},{0,height,0},2.12);
            shaft(mast,oxidized,{-16.,-12.,10.},{0,height,0},1.42);
            for(double d:{.47,.67,1.}){
                shaft(mast,titanium,{-9.,height*d,0},{9.,height*d,0},.78);
                box(mast,thermal,{0,height*d,0},{16.,4.7,2.4});
            }
            oval(mast,lampIce,{0,height+2.,0},{2.1,2.1,2.1});
            if(!detail(prow,2000.))continue;
            for(int j=0;j<6;j++){
                const auto p=tip.shift({s*b*(1.15-.021*j),17.,-182.+16.*j}).yaw(1.405*s);
                box(p,titanium,{0,0,0},{15.8,34.,3.72});
                box(p,shield,{0,0,2.21},{14.3,31.,1.16});
                box(p,j==2?caution:grill,{0,1.1,2.88},{11.9,22.17,.23});
            }
        }
    }
    // The metrology frame is outside two thermal locks. Flights dock
    // nose-in on the central collar. Guides and hydraulic actuators sit
    // on either side of the traffic envelope. All lengths are metres.
    void throat(const Axes& a,const Track& q){
        const int paint=livery(q.key);
        const auto block=a.shift({0,0,q.half*.44});
        axial(block,shield,-139.,165.,52.);
        axial(block,composite,-87.,107.,59.);
        for(int side:{-1,1}){
            const auto leg=block.yaw(side*.25*tau);
            skin(leg,ceramic,{{17.,0,0,87,64,.53},{83.,0,8,79.,56,.33},
                {126.,0,12,67.,46,.48},{143.,0,13,65.,46,.44}});
            skin(leg,paint,{{57.,0,-41.,82.,11.,.43},{90.,0,-43.,81.,13.,.37},
                {154.,0,-33.,76.,12.,.46}});
            loft(leg,stateroom,{67.,0,49.,85.,12.,.47},{132.,0,41.,75.,12.,.31});
            loft(leg,graphite,{131.,0,38.,73.,17.,.49},{151.,0,37.,76.,18.,.53});
            box(leg,panorama,{0,42.,151.},{124.,8.,3.});
            box(leg,thermal,{0,48.,152.},{138.,6.,14.});
            for(int i:{-1,1}){
                const auto arm=leg.shift({i*70.,-18.,128.});
                shaft(leg,shield,{i*176.,-13.,0.},{i*70.,-18.,132.},9.);
                shaft(leg,brass,{i*150.,-28.,0.},{i*61.,-26.,121.},2.1);
                axial(arm,shield,-21.,54.,12.);
                axial(arm,ceramic,9.,61.,11.);
                axial(arm,paint,47.,56.,11.1);
                if(tower()&4){
                    axial(arm,shield,59.,61.65,8.21);
                    axial(arm,burnish,61.45,62.21,6.43);
                    axial(arm,carbon,62.2,62.28,6.14);
                    axial(arm,cabin,62.23,62.79,4.52);
                    for(int n=0;n<6;n++){
                        auto arc=arm.roll((n+.5)*tau/6.);
                        box(arc,i<0?lampIce:lampHeat,{0,5.21,62.40},{2.37,.64,.34});
                    }
                }else oval(arm,i<0?lampIce:lampHeat,{0,0,61.},{6.,6.,2.});
                box(arm,graphite,{0,-11.,17.},{14.,12.,67.});
                shaft(arm,carbon,{0,0,44.},{0,54.,18.},3.);
                if(!detail(arm,3600.))continue;
                for(int j=0;j<7;j++){
                    const double z=-12.+j*11.2;
                    axial(arm,j%3?burnish:oxidized,z,z+.73,12.41);
                    box(arm,lampIce,{i*-12.,0.,z+2.},{.54,.99,4.2});
                    box(arm,grill,{0,-11.,z+1.24},{13.,13.,5.44});
                }
                for(int j=0;j<6;j++){
                    auto horn=arm.roll(j*tau/6.);
                    shaft(horn,brass,{0,9.,-21.},{0,9.,57.},.48);
                    box(horn,carbon,{0,8.4,60.},{2.18,3.,5.6});
                }
                for(int j=0;j<15;j++){
                    const Axes p=leg.shift({i*(j*4.+1.2),42.,152.8});
                    box(p,graphite,{0,0,0},{.22,8.,.61});
                    if(detail(p,720.)){
                        box(p,titanium,{0,-1.,.51},{.11,4.4,.51});
                        box(p,lampHeat,{1.,-3.68,.23},{1.37,.32,.54});
                    }
                }
            }
            // Low shields hold three overhead floodlights just above
            // the alignment crossbars. Keep all beams below the glass.
            for(int j:{-1,0,1}){
                const auto hood=leg.shift({37.*j,34.,180.});
                shaft(hood,thermal,{0,12.,-29.},{0,.8,-1.},2.1);
                shaft(hood,burnish,{0,-1.,-28.},{0,1.,-.3},1.3);
                box(hood,carbon,{0,0,0},{9.,3.,5.});
                if(tower()&4){
                    // The emitting face ends at 32.10 m. Open fins run
                    // along the edge without blocking the down-light.
                    for(double dx:{-1.,1.}){
                        box(hood,j?lampIce:lampHeat,{dx*1.94,-1.69,0},{3.42,.42,3.8});
                        shaft(hood,brass,{dx*3.96,-1.22,-1.99},{dx*3.96,-1.22,2.01},.29);
                    }
                }else box(hood,j?lampIce:lampHeat,{0,-1.64,0},{7.4,.51,3.8});
                if(!detail(hood,940.))continue;
                for(int i=-3;i<=3;i++)
                    box(hood,titanium,{i*1.22,1.71,0.},{.34,.83,4.76});
            }
            // Segmented, positively anchored gallery and independent
            // feed/return runs. Short vertical ribs divide the shutters.
            for(int i=0;i<15;i++){
                const auto sill=leg.shift({(i-7)*9.41,31.,151.});
                box(sill,i%6?shield:paint,{0,0,1.39},{9.04,11.3,2.88});
                box(sill,i%4?grill:oxidized,{0,.2,3.14},{8.27,8.48,.67});
                box(sill,titanium,{0,-.7,3.56},{7.19,.25,.34});
                if(detail(sill,660.)){
                    shaft(sill,brass,{-3.24,2.17,3.73},{3.24,2.17,3.73},.37);
                    box(sill,graphite,{0,-2.61,4.},{5.84,2.04,.69});
                    box(sill,i%3?caution:lampHeat,{0,-2.31,4.42},{2.5,.58,.21});
                }
            }
            for(double y:{25.,37.}){
                shaft(leg,brass,{-71.,y,154.},{71.,y,154.},.73);
                shaft(leg,burnish,{-71.,y+.92,154.},{71.,y+.92,154.},.64);
            }
            if(detail(leg,1610.)){
                for(int j=0;j<18;j++){
                    const auto e=leg.shift({-67.+j*7.73,-37.4,151.});
                    box(e,graphite,{0,0,4.},{7.33,16.,4.91});
                    box(e,j%4?shield:thermal,{0,.1,6.41},{6.76,14.7,.74});
                    box(e,grill,{0,-1.82,6.91},{5.17,6.8,.4});
                    box(e,caution,{0,5.91,7.14},{4.7,.51,.23});
                }
                for(double s:{-1.,1.}){
                    const auto edge=leg.shift({s*67.,14.1,151.});
                    for(double dx:{-1.,1.}){
                        shaft(edge,thermal,{dx*1.24,11.,0},{dx*1.24,-22.,0},1.04);
                        box(edge,burnish,{dx*1.24,-13.,0},{2.33,4.,2.34});
                        box(edge,caution,{dx*1.24,-12.,0},{2.47,1.81,2.52});
                    }
                }
            }
            // Removable, individually numbered containers on equal
            // 4.48 x 9.79 m hardpoints below the reception gallery.
            box(leg,graphite,{0,-19.2,154.},{117.,2.2,26.8});
            for(int i=0;i<11;i++){
                auto pallet=leg.shift({i*10.51-52.55,-15.71,155.});
                box(pallet,i%3?paint:composite,{0,0,0},{9.794,4.48,4.48});
                if(!detail(pallet,1100.))continue;
                box(pallet,carbon,{0,0,2.29},{9.27,3.98,.16});
                for(int k=0;k<4;k++){
                    const auto panel=pallet.shift({k*2.28-3.42,0,2.33});
                    box(panel,k%3?thermal:brass,{0.,0.,0.},{2.1,3.71,.19});
                }
                box(pallet,placard,{-1.24,.71,2.45},{1.18,.92,.11});
                box(pallet,lampHeat,{0,-2.61,2.81},{1.88,.18,.23});
            }
            for(int j:{-1,0,1}){
                auto seal=leg.shift({j*35.,5.4,143.});
                if(tower()&4){
                    // Narrow return light just ahead of the lower sill.
                    auto lamp=leg.shift({j*35.,-10.23,160.31});
                    box(lamp,graphite,{0.,-.43,0.},{8.9,.98,2.77});
                    box(lamp,lampHeat,{0.,.09,0.},{5.84,.137,1.33});
                    for(double d:{-1.,1.}){
                        shaft(lamp,shield,{d*3.93,-.33,1.28},{d*3.93,-.7,-10.51},.328);
                        shaft(lamp,titanium,{d*3.93,-.33,.68},{d*3.93,-2.61,-3.76},.213);
                    }
                }
                if(tower()&2){
                    int role=j*side<0?q.style:(q.style+1+(q.key%4))%5;
                    if(!j)vehicle(seal,paint,q.key);
                    else install(seal,paint,role,q.key);
                    continue;
                }
                axial(seal,carbon,-12.,4.,14.);
                axial(seal,shield,3.,8.,13.61);
                axial(seal,brass,7.44,9.,12.77);
                axial(seal,oxidized,8.,13.,11.21);
                axial(seal,heatTile,12.,13.84,10.73);
                axial(seal,airlock,13.,14.02,6.14);
                if(!detail(seal,4700.))continue;
                for(int k=0;k<18;k++){
                    auto ring=seal.roll(k*tau/18.);
                    box(ring,k%3?titanium:caution,{0,12.,10.4},{2.03,1.44,6.22});
                    box(ring,k%3?carbon:lampIce,{0,11.44,13.71},{.83,.77,1.34});
                    if(!detail(ring,511.))continue;
                    shaft(ring,graphite,{-1.92,10.,10.8},{-1.11,8.,13.4},.18);
                    shaft(ring,burnish,{-1.11,8.,13.4},{-.41,7.9,14.4},.14);
                    box(ring,brass,{-.21,7.9,14.32},{.72,.47,.36});
                    for(double dx:{-.7,.7}){
                        auto nut=ring.shift({dx,12.48,13.51});
                        axial(nut,shield,-.12,.07,.17);
                        axial(nut,titanium,.05,.11,.11);
                    }
                }
            }
            for(double x:{-50.,50.}){
                if(tower()&4){
                    double bearing=std::copysign(57.,x);
                    box(leg,graphite,{bearing,16.9,147.2},{13.6,9.87,9.54});
                    box(leg,registry,{bearing,16.9,152.14},{12.3,8.46,.56});
                    box(leg,carbon,{bearing,22.01,152.8},{13.81,.61,2.61});
                    box(leg,lampIce,{bearing,21.64,153.51},{6.7,.23,.61});
                    continue;
                }
                box(leg,graphite,{x,17.4,145.},{23.,13.,4.71});
                box(leg,registry,{x,17.4,147.44},{21.,11.68,.51});
                if(!detail(leg,1360.))continue;
                for(int i=-1;i<=1;i++){
                    box(leg,shield,{x+i*6.,25.,148.},{4.,1.24,2.83});
                    box(leg,lampIce,{x+i*6.,24.39,148.7},{3.47,.21,1.1});
                }
            }
        }
    }
    void power(const Axes& a,const Track& q){
        const int skinType=livery(q.key);
        const auto stern=a.shift({0,0,-q.half});
        const int bells=3+q.key%4;
        const double radius=94.+bells*3.;
        axial(stern,shield,154.,306.,91.);
        axial(stern,carbon,69.,232.,56.);
        axial(stern,ceramic,77.,209.,61.);
        axial(stern,heatTile,31.,104.,33.);
        axial(stern,burnish,23.,54.,28.);
        axial(stern,reactor,21.,29.,17.);
        for(int i=0;i<bells;i++){
            const Axes root=stern.roll(i*tau/bells+.404);
            const Axes drive=root.shift({0,radius,83.});
            shaft(root,graphite,{0,25,244.},{0,radius,98.},24.);
            shaft(root,thermal,{0,42,284.},{0,radius,195.},18.);
            axial(drive,shield,-24.,116.,39.);
            axial(drive,skinType,33.,91.,40.1);
            axial(drive,brass,42.,49.,41.42);
            if(detail(drive,23800.)){
                bell(drive,44.,81.,false,detail(drive,2400.));
                for(int j=0;j<9;j++){
                    auto petal=drive.roll(j*tau/9.);
                    shaft(petal,burnish,{0,38.,-31.},{0,43.,108.},2.8);
                    box(petal,thermal,{0,40.,17.},{16.,4.1,37.});
                }
            }else axial(drive,burnish,-80.,-14.,39.);
        }
        // Fixed root collectors. The spars bridge the hot central stack
        // via a graphite bus. A row is made of paired 73 m array wings.
        const int count=q.style==3?6:q.style==2?2:4;
        const double height=302.+(q.key%5)*69.;
        for(int i=0;i<count;i++){
            const double yaw=i*tau/count+.211;
            const auto wing=a.roll(yaw).shift({0,0,-q.half*.675});
            shaft(wing,carbon,{0,0,0},{0,height,0},9.1);
            shaft(wing,thermal,{0,39.,-91.},{0,height*.69,-94.},4.41);
            shaft(wing,titanium,{0,41.,92.},{0,height*.73,97.},5.7);
            shaft(wing,oxidized,{0,height,-99.},{0,height,99.},4.2);
            const int bays=int(std::round((height-78.)/73.));
            const double width=(height-78.)/bays;
            for(int j=0;j<bays;j++){
                const auto row=wing.shift({0.,78.+(j+.5)*width,0.});
                for(double s:{-1.,1.}){
                    const auto section=row.shift({0.,0.,s*52.4}).yaw(.17*s);
                    box(section,graphite,{0,0,0},{3.32,width-2.,92.});
                    box(section,i%2?radiator:solar,{0,0,0},{4.66,width-4.,90.});
                    if(!detail(section,2400.))continue;
                    shaft(section,titanium,{0.,0.,-48.},{0.,0.,48.},1.57);
                    for(int k=-3;k<=3;k++){
                        box(section,k?oxidized:brass,{0.,0.,k*14.64},{5.11,width-3.,.84});
                    }
                }
            }
            oval(wing,lampHeat,{0,height+2.7,0},{6.,4.,7.});
        }
    }
    void garden(const Axes& a,const Track& q,double t){
        // Habitat rows wrap around opposite-handed bearings. Only the
        // mechanical rotation uses the walkable local seconds clock.
        const double radius=432.+q.key%4*32.;
        for(int s:{-1,1}){
            const auto hub=a.shift({0,0,q.half*(s<0?-.278:.138)});
            const auto wheel=hub.roll((s*std::sqrt(9.80665/radius))*t+q.key*.377);
            axial(hub,graphite,-118.,118.,102.);
            axial(hub,brass,-85.,85.,109.);
            axial(hub,ceramic,-64.,64.,114.);
            const int spokes=6+(q.key%3);
            for(int j=0;j<spokes;j++){
                const auto arm=wheel.roll(j*tau/spokes);
                shaft(arm,shield,{0,82.,0},{0,radius,0},18.71);
                for(double sign:{-1.,1.}){
                    shaft(arm,thermal,{0,77.,sign*89.},{0,radius-21.,sign*46.},10.8);
                    shaft(arm,oxidized,{0,78.,sign*76.},{0,radius-32.,0},4.75);
                }
                oval(arm,lampIce,{0,radius+51.,0},{6.,4.,11.});
                if(!detail(arm,9600.))continue;
                for(int k=0;k<8;k++){
                    double y=133.+(radius-192.)*k/7.;
                    box(arm,titanium,{0,y,0},{46.,11.,166.-k*8.});
                    box(arm,glassSkin(q,k),{0,y+3.,0},{47.,6.,52.});
                }
            }
            const int sectors=spokes*6;
            // Each octagonal pressure bay is joined by a short radiation
            // shield. 2Ï€r / N is evaluated at the outermost contact.
            const double tangent=std::tan(.5*tau/sectors);
            for(int j=0;j<sectors;j++){
                const auto axis=wheel.roll(j*tau/sectors);
                const auto u=axis.shift({0,radius,0});
                double w=(radius+49.)*tangent;
                const int paint=(j%6==0)?livery(q.key):ceramic;
                skin(u,composite,{{-103.,0,8,w*.836,26,.42},{-54.,0,0,w,47.,.53},
                    {49.,0,0,w,47.,.57},{103.,0,8,w*.82,26.,.44}});
                loft(u,paint,{-86.,0,28.,w,22.,.19},{88.,0,28.,w,22.,.19});
                for(double side:{-1.,1.}){
                    double z=side*98.;
                    box(u,stateroom,{0,11.,z},{w*1.78,24.,18.});
                    box(u,thermal,{0,27.,z},{w*1.94,11.,24.});
                    box(u,greenhouse,{0,-24.,z*.74},{w*1.65,33.,35.});
                    if(!detail(u,3700.))continue;
                    for(double dx:{-.65,0.,.65}){
                        box(u,graphite,{w*dx,12.,side*106.},{1.37,36.,4.51});
                        shaft(u,brass,{w*dx,-11.,side*106.},{w*dx,-41.,side*84.},.94);
                    }
                }
                box(u,j%3?thermal:emblem,{w*.88,47.,0},{11.,11.,176.});
                if(!detail(u,1270.))continue;
                for(int k=-3;k<=3;k++){
                    const auto vent=u.shift({-.1*w,50.4,k*22.});
                    box(vent,shield,{0,0,0},{w*1.46,6.,21.});
                    box(vent,k%4?ceramic:grill,{0,3.8,0},{w*1.42,2.,18.});
                    box(vent,carbon,{0,4.87,0},{22.,.46,3.18});
                }
            }
        }
    }
    static int glassSkin(const Track& q,int k){
        return (q.key+k)%3?panorama:thermal;
    }
    void cisterns(const Axes& a,const Track& q){
        const int n=5+q.key%3;
        for(int row:{-1,0,1})for(int j=0;j<n;j++){
            const double r=91.+(q.key%5)*6.;
            const double y=2.15*r;
            const auto arm=a.roll((j+.121+.14*row)*tau/n).shift({0,0,(row*.245-.105)*q.half});
            const auto p=arm.shift({0,y,0});
            const double z=q.half*.056;
            shaft(arm,graphite,{0.,22.,-62.},{0.,y,-38.},24.);
            shaft(arm,titanium,{0.,37.,77.},{0.,y,28.},16.);
            const int paint=(j+row+9)%4?thermal:livery(q.key);
            axial(p,paint,-z,z,r);
            for(double s:{-1.,1.}){
                const auto end=p.shift({0,0,z*s});
                oval(end,paint,{0,0,0},{2*r,2*r,1.35*r});
                axial(end,oxidized,-6.,6.,r+2.1);
                axial(end,brass,-2.,2.,r+2.53);
                if(!detail(p,9200.))continue;
                for(int k=0;k<6;k++){
                    const auto tube=p.roll(k*tau/6.);
                    shaft(tube,titanium,{0,r+2.,z*s},{0,r*.60,(z+r*.6)*s},2.4);
                    shaft(tube,burnish,{0,r+2.,z*s},{0,r+2.,0},2.8);
                }
            }
            const auto fill=p.shift({0,r,0});
            box(fill,shield,{0,0,0},{48.,21.,46.});
            box(fill,paint,{0,9.,0},{37.,13.,37.});
            box(fill,registry,{0,16.,0},{33.,1.,14.});
            oval(fill,lampHeat,{0,17.,16.},{6.,7.,6.});
            if(!detail(fill,1330.))continue;
            for(int k=-2;k<=2;k++){
                const auto valve=fill.shift({k*7.,13.,-24.});
                axial(valve,brass,-14.,16.,3.);
                axial(valve,graphite,-17.,-11.,3.41);
                axial(valve,caution,-18.,-16.,3.72);
            }
        }
    }
    void dryrail(const Axes& a,const Track& q,double t){
        // Parallel traversers serve each of two staggered cargo rails.
        const int bays=7+q.key%4;
        const double step=.686*q.half/bays;
        const auto yard=a.shift({0.,0.,-.109*q.half});
        for(double s:{-1.,1.}){
            const auto rail=yard.shift({s*199.,0.,0.});
            box(rail,shield,{0,-73.,0.},{78.,36.,.78*q.half});
            for(int j=0;j<bays;j++){
                const auto bay=rail.shift({0.,0.,(j+.5-.5*bays)*step});
                shaft(bay,oxidized,{0.,-71.,0.},{-s*192.,-8.,0.},15.);
                shaft(bay,thermal,{s*47.,-75.,0.},{-s*138.,-28.,0.},8.);
                box(bay,composite,{0.,-37.,0.},{236.,41.,step-3.});
                if(((j+q.key)*7+(s>0?5:3))%9==0)continue;
                const int decks=2+(j+q.key)%3;
                for(int k=0;k<decks;k++){
                    const auto rack=bay.shift({0.,-1.+k*34.,0.});
                    box(rack,carbon,{0,0,0},{222.,32.,step-7.7});
                    for(int i=0;i<5;i++){
                        const auto can=rack.shift({(i-2)*43.7,0.,0.});
                        int paint=(i+k+j)%4==0?thermal:livery((i+j+q.key)%6);
                        box(can,paint,{0,0,0},{41.,34.,step-9.1});
                        if(!detail(can,2300.))continue;
                        for(double v:{-1.,1.}){
                            box(can,graphite,{v*18.6,0.,0.},{1.52,36.,step-6.3});
                            box(can,grill,{0,0,v*(.5*step-4.2)},{32.,24.,1.1});
                        }
                        box(can,registry,{s*20.61,0,0},{.4,11.,21.});
                    }
                }
            }
            const auto track=rail.shift({s*119.,140.,0.});
            box(track,titanium,{0,0,0},{14.,23.,.75*q.half});
            shaft(track,burnish,{0,16.,-.37*q.half},{0,16.,.37*q.half},5.);
            for(double v:{-1.,1.}){
                const auto tower=track.shift({0.,0.,v*.37*q.half});
                shaft(tower,thermal,{0,-148.,0.},{0,46.,0.},13.);
                shaft(tower,graphite,{0,41.,0.},{-s*279.,-133.,0.},9.);
                box(tower,livery(q.key),{0,41.,0.},{56.,32.,49.});
                box(tower,panorama,{0,39.,0.},{59.,13.,53.});
                oval(tower,lampHeat,{0,61.,0.},{6.,6.,7.});
            }
            const double az=.279*std::sin(t*.017+s*2.7+q.key);
            const auto hoist=track.shift({0.,31.,q.half*az});
            const auto gantry=hoist.shift({-s*83.,0.,0.});
            for(double d:{-1.,1.}){
                const auto boom=gantry.shift({0.,0.,d*14.14});
                shaft(boom,caution,{-126.,7.,0},{126.,7.,0},3.87);
                shaft(boom,shield,{-126.,-9.,0},{126.,-9.,0},3.56);
                for(int j=0;j<16;j++){
                    const double x=-126.+15.75*j;
                    const double cross=j%2?7.:-9.;
                    shaft(boom,burnish,{x,cross,0},{x+15.75,-2.-cross,0},1.66);
                    if(j%4==0)shaft(boom,thermal,{x,7.,-d*29.},{x,7.,0.},3.);
                }
                const auto axle=gantry.shift({d*112.,0.,0.}).roll(.5*tau);
                axial(axle,shield,-19.,19.,14.);
                axial(axle,caution,-17.,17.,15.);
                axial(axle,thermal,-21.,21.,6.);
                oval(gantry,lampHeat,{d*114.,16.,0.},{4.,4.,5.});
            }
            const auto upper=gantry.shift({s*84.,33.,-19.});
            box(upper,graphite,{0.,-27.,0.},{20.,43.,32.});
            box(upper,thermal,{0.,-3.,0.},{32.,24.,29.});
            box(upper,panorama,{0.,3.2,0.},{34.,7.53,31.});
            box(upper,caution,{0.,9.,0.},{37.,4.11,36.});
            shaft(gantry,shield,{s*26.,53.,0.},{s*73.,7.,0.},5.12);
            shaft(gantry,burnish,{s*26.,53.,0.},{-s*61.,7.,0.},2.72);
            shaft(gantry,titanium,{s*26.,53.,0.},{-s*114.,8.,0.},1.77);
            box(gantry,thermal,{s*26.,54.,0.},{19.,11.,22.});
            oval(gantry,lampHeat,{s*26.,61.,0.},{3.,4.,3.});
            box(hoist,graphite,{-s*99.,-21.,0.},{47.,31.,34.});
            shaft(hoist,brass,{-s*99.,-11.,0},{-s*99.,-48.,0},4.);
            box(hoist,thermal,{-s*99.,-51.,0.},{65.,8.,43.});
            box(hoist,lampIce,{-s*99.,-55.,0.},{58.,2.,29.});
        }
    }
    void forge(const Axes& a,const Track& q){
        // Independent annealing rails are supported from the deep
        // Vierendeel frame. The apron stays clear of the aft radiator.
        const int bones=10+q.key%5;
        const double spacing=q.half*.688/bones;
        const int color=livery(q.key);
        for(double s:{-1.,1.}){
            const auto beam=a.shift({s*201.,-14.,-.094*q.half});
            for(double d:{-1.,1.}){
                const double z=d*.357*q.half;
                shaft(beam,graphite,{0.,0.,z},{-s*193.,12.,z+d*124.},38.);
                shaft(beam,shield,{0.,0.,z},{-s*134.,97.,z-d*93.},13.);
                axial(beam.shift({0.,0.,z}),titanium,-91.,91.,39.);
            }
            axial(beam,brass,-.39*q.half,.39*q.half,29.);
            // Tiered heat exchangers stand open to space. Each hot
            // segment ties into a return rail beneath a raised plenum.
            const auto links=beam.shift({0.,0.,.409*q.half});
            for(int j=0;j<7;j++){
                const auto relief=links.roll(tau*j/7.);
                shaft(relief,brass,{0.,39.,-162.},{0.,39.,12.},3.);
                shaft(relief,burnish,{0.,39.,12.},{0.,17.,34.},3.);
            }
            axial(links,carbon,-43.,31.,36.4);
            axial(links,ceramic,-18.,17.,37.77);
            axial(links,brass,13.,21.,38.82);
            axial(links,grill,28.,34.,24.);
            axial(links,lampHeat,34.,36.,9.);
            for(int j=0;j<bones;j++){
                const auto kiln=beam.shift({0.,0.,spacing*(j+.5-.5*bones)});
                // Successive condenser banks have different process
                // temperatures. Open the spaces between banks for the
                // backbone and collector, and stagger the cooling fins.
                const bool open=(j+q.key)%4==2;
                const double spread=-s*(.11+.078*((j+q.key)%3)+.116*(j%2));
                const auto rib=kiln.roll(spread);
                const double shape=std::sin((j+1)*.92*tau*.5/(bones+1));
                const double rise=(390.+17.*(q.key%6))*shape+108.;
                const int finish=(j%3==0)?burnish:((j%3==1)?radiator:solar);
                box(kiln,heatTile,{0,0,0},{111.,103.,spacing-12.});
                axial(kiln,reactor,-.5*spacing,.5*spacing,36.);
                box(kiln,color,{0,-46.,0.},{93.,27.,spacing-5.});
                for(double d:{-1.,1.}){
                    const double h=rise*(d<0?.58:1.)*(open?.42:1.);
                    const auto spar=rib.shift({0.,d*h*.5,0.});
                    const double span=spacing*.382;
                    shaft(spar,oxidized,{0.,-.5*h,-span},{0.,.5*h,-span},6.);
                    shaft(spar,thermal,{0.,-.5*h,span},{0.,.5*h,span},6.);
                    box(spar,shield,{0,0,0},{9.,h,6.});
                    box(spar,j%4?composite:color,{0,d*(.5*h-13.),0},{27.,24.,2.11*span});
                    const int bays=std::max(2,int(h/59));
                    const double step=h/bays;
                    for(int i=0;i<bays;i++){
                        const auto plate=spar.shift({0.,d*(i+.5-.5*bays)*step,0.}).yaw(.17*s);
                        box(plate,graphite,{0.,0.,0.},{7.,step-4.,span*2.});
                        box(plate,finish,{0.,0.,0.},{7.43,step-7.,span*1.82});
                        if(!detail(plate,3400.))continue;
                        shaft(plate,j%2?thermal:brass,{0,.5*step-2.,-span},{0,.5*step-2.,span},4.41);
                        if((j+i)%3==0){
                            box(plate,shield,{0,.44*step,0},{13.6,4.52,18.3});
                            box(plate,lampHeat,{0,.44*step,0},{14.1,2.1,7.22});
                        }
                    }
                    if(detail(spar,6400.)){
                        const auto pad=spar.shift({0,d*.5*h,0});
                        box(pad,thermal,{0.,0.,0.},{23.,13.,17.});
                        oval(pad,lampIce,{0.,d*7.,0.},{4.,4.,5.});
                    }
                }
            }
        }
        // The control deck bridges the two annealing lines.
        const auto bridge=a.shift({0.,103.,-.109*q.half});
        shaft(bridge,thermal,{0,-96.,0},{0,84.,0},22.);
        shaft(bridge,brass,{-116.,-91.,0.},{0.,49.,0.},8.);
        box(bridge,shield,{0.,68.,0.},{147.,47.,142.});
        box(bridge,panorama,{0.,73.,0.},{151.,17.,145.});
        box(bridge,composite,{0.,91.,0.},{164.,11.,156.});
    }
    void array(const Axes& a,const Track& q){
        // Faceted parabolic collecting surface. A three-point suspended
        // feed is held over each focus. The two facing dishes share the
        // main optical bench and an internal cryogenic return.
        const double r=417.+(q.key%5)*31.;
        for(int s:{-1,1}){
            const auto dish=a.shift({0,0,s<0?-.221*q.half:.02*q.half}).yaw(s*.25*tau);
            const auto root=dish.shift({0.,0.,240.});
            axial(dish,oxidized,0.,231.,35.);
            axial(dish,shield,70.,121.,53.);
            axial(dish,livery(q.key),126.,211.,43.);
            axial(dish,graphite,189.,260.,63.);
            for(int j=0;j<24;j++){
                const auto spoke=root.roll(j*tau/24.);
                const double f=.57*r;
                const double h=r*r/(4.*f);
                const double width=std::tan(.5*tau/24.);
                const int parts=6;
                for(int k=0;k<parts;k++){
                    const double y0=r*(k+1)/(parts+1),y1=r*(k+2)/(parts+1);
                    const double z0=y0*y0/(4.*f),z1=y1*y1/(4.*f);
                    const auto plate=spoke.shift({0.,y0,z0}).pitch(-std::atan2(y1-y0,z1-z0));
                    const double step=std::hypot(y1-y0,z1-z0);
                    loft(plate,j%6?gold:brass,{0,0,0,width*y0,1.7,.12},{step-.65,0,0,width*y1,1.7,.12});
                    shaft(spoke,shield,{width*y0,y0,z0-3.},{width*y1,y1,z1-3.},3.);
                    if(!detail(spoke,3900.))continue;
                    box(plate,titanium,{0.,-2.7,.5*step},{width*(y0+y1),2.1,1.7});
                }
                // Keep the ribs behind the collecting surface. A straight
                // chord from the hub to the rim crosses the parabola twice.
                // Each chord now spans at most two of seven radial bays,
                // so the maximum sag above the curve is h / 49 < 4.85 m.
                Pt foot{0.,21.,-26.};
                for(int index:{2,4,6,7}){
                    const double y=r*index/7.,z=y*y/(4.*f);
                    Pt support{0.,y,z-(index==7?13.:19.)};
                    shaft(spoke,oxidized,foot,support,5.7);
                    shaft(spoke,titanium,support,{0.,y,z-1.6},3.18);
                    foot=support;
                }
                if(j%8==0){
                    shaft(spoke,thermal,{0,r,h-2.},{0,0,f},5.6);
                    box(spoke,lampIce,{0,r,h},{8.,7.,6.});
                }
            }
            axial(root,graphite,.57*r-33.,.57*r+54.,29.);
            axial(root,thermal,.57*r-4.,.57*r+23.,32.);
            axial(root,brass,.57*r-38.,.57*r-21.,26.);
            axial(root,cabin,.57*r-49.,.57*r-38.,22.);
        }
    }
    void convoy(const Track& q,const fleet::Pose& state,const Axes& a,double t){
        const int old=identity;
        identity=30+q.ordinal;
        const double h=q.half;
        const double d=a.base.size();
        if(d<nearest&&(!cityRadius||d<12600.)){
            nearest=d;focus=a.base;chart=(h+5220.)/255.;
            nearestTrack=&q;quay=a;cityRadius=0;
        }
        docked=true;
        const double pixels=980.*scale*h/std::max(1.,d);
        depots(a,q,state,t,980.*scale);
        axial(a,graphite,-h+197.,h-142.,43.);
        // At long range, one envelope per actual major assembly. A
        // service launch becomes fully articulated before the 18-m
        // hull crosses four angular samples.
        if(!focal&&pixels<9.){
            axial(a,shield,-h+2.,h-4.,99.);
            axial(a,livery(q.key),-.415*h,.236*h,q.style==2?189.:136.);
            if(q.style==0){
                for(double sign:{-1.,1.})axial(a,thermal,sign*.204*h-73.,sign*.204*h+73.,452.);
            }
            identity=old;
            return;
        }
        if(pixels>=56.)parts.reserve(parts.size()+3800u);
        for(int k=0;k<8;k++){
            const double z=h*(-.68+.19*k);
            axial(a,k%3?thermal:livery(q.key),z,z+.17*h,50.);
            axial(a,brass,z-6.,z+6.,53.);
            if(!focal&&pixels<41.)continue;
            for(int j=0;j<4;j++){
                const auto spine=a.roll(j*tau*.25+.28);
                shaft(spine,carbon,{0,55.,z-11.},{0,55.,z+.2*h},5.7);
                shaft(spine,titanium,{0,54.,z+12.},{54.,0,z+.17*h},4.52);
            }
        }
        power(a,q);conning(a,q);throat(a,q);
        if(pixels>3.)survey(a,q,t,980.*scale,livery(q.key));
        switch(q.style){
            case 0:garden(a,q,t);break;
            case 1:cisterns(a,q);break;
            case 2:dryrail(a,q,t);break;
            case 3:forge(a,q);break;
            default:array(a,q);break;
        }
        identity=21;
        if(pixels>3.)for(int j=0;j<3;j++){
            const auto p=a.shift(Watch::pointOf(fleet::escort(q,state,j)));
            if(p.base.size()>980.*scale*265.)continue;
            if(focal||detail(p,18400.))tender(p);
            else loft(p,thermal,{-62.,0,0,18.,13.,.6},{55.,0,0,11.,7.,.6});
        }
        if(pixels>16.)for(int j=0;j<2;j++){
            const auto p=a.shift(Watch::pointOf(fleet::launch(q,t,j))).yaw(j?tau*.25:-tau*.25);
            if(p.base.size()>980.*scale*42.)continue;
            if(focal||detail(p,7980.))launch(p,q.key+j,detail(p,343.),detail(p,86.),false);
            else oval(p,thermal,{0,0,0},{5.,4.,18.});
        }
        identity=old;
    }
    void addFleet(const Camera& c,const colonies::Aperture& view){
        scale=std::clamp(.5*c.h/(980.*c.tanHalf),.063,32.);
        const double lens=.5*c.h/c.tanHalf;
        Watch::each(c,view,[&](const Track& q,const fleet::Pose& state,const Axes& a,bool service,bool city,bool shuttle){
            if(service)convoy(q,state,a,c.preciseTime());
            if(city){
                const auto origin=cityFrame(a,q.city);
                const double distance=origin.base.size();
                if((cityRadius&&distance<nearest)||(!cityRadius&&nearest>=12600.)){
                    nearest=distance;focus=origin.base;cityRadius=q.city.half;
                    nearestTrack=nullptr;chart=cityRadius*1.26/255.;
                }
                docked=true;
                metropolisHull(origin,q,lens,c.preciseTime());
            }
            if(shuttle)transfer(a,q,c.preciseTime(),lens);
            return false;
        });
    }
};
}
