#pragma once
#include <atomic>
#include <cstdlib>
#include <mutex>
#include "city-energy.hpp"
#include "city-incline.hpp"
#include "terrain.hpp"
#include "joint.hpp"
#include "habitat-gutter.hpp"
#include "habitat-cycle.hpp"
#include "habitat-planting.hpp"

namespace peri::metropolis::conurbation {
struct Bench {
    double y,bottom;
    uint32_t bearing=0;
    float depth=0;
    // Open foundations over a local river gorge. The high-altitude
    // settlement catalogue and the transverse grades stay unchanged.
    // Hydrology resolves small channels only near the ground.
    static Point pier(unsigned i,double x,double z){
        return {x*((i%8+.5)*.25-1.),z*((i/8+.5)*.5-1.)};
    }
    void supports(const Town& t,const Block& d){
        if(t.body)return;
        double datum=t.radius+t.ground;
        auto axis=[&](Point p,double h){
            return (t.up*std::sqrt(h*h-p.dot(p))+t.east*p.x+t.south*p.z).unit();
        };
        auto center=axis(d.p,datum)*t.radius;
        geo::hydro::Chart scan;
        scan.init(center.x,center.y,center.z);
        scan.prepare();
        if(scan.empty>std::hypot(d.x,d.z)+3.)return;
        for(unsigned i=0;i<32;++i){
            auto a=pier(i,d.x,d.z);
            auto p=d.local(a.x,a.z);
            const double rr=p.dot(p);
            double cut=0.,below=0.;
            for(int j=0;j<2;++j){
                auto n=axis(p,datum+cut)*10.008;
                geo::Frame f;
                f.init<true>(0,n.x,n.y,n.z);
                double h=f.scalarHeight*1.e6,r=t.radius+h;
                cut=h-t.ground;
                below=bottom-cut+rr/(r+std::sqrt(r*r-rr));
                if(below<.8)break;
                if(j&&below>1.6){
                    bearing|=1u<<i;
                    // Keep the plinth below the local bed and allow for
                    // grade across the footing, even at shallow water.
                    depth=std::max(depth,float(std::ceil(below-f.bedOffset+6.)));
                }
            }
        }
    }
    // The elevation field does not include free-standing pillars or
    // ice shards. Clip the support planes of each outcrop to the entire
    // rectangular block in its own local frame. Evaluating each plane at
    // its most permissive corner retains an upper bound even at a lip.
    void crowns(const Town& town,const Block& d){
        using geo::strata::D;
        auto v=[](Pt p){return D{p.x,p.y,p.z};};
        const D up=v(town.up),origin=v(town.radial(d.p))*town.radius;
        const D centre=up*(town.radius+town.ground)+v(town.east*d.p.x+town.south*d.p.z);
        auto axis=[&](Point v){return town.east*v.x+town.south*v.z;};
        const D a=v(axis(d.e)),b=v(axis(d.e.right()));
        // Smaller talus fits inside the residual deck allowance. For
        // larger joints include the scatter, radial shell and full cap.
        for(int layer:{1,2,3}){
            double cell=geo::strata::spacing[layer];
            auto range=[&](double centre,double u,double v){
                double w=(d.x*std::abs(u)+d.z*std::abs(v))/cell+1.53;
                return std::pair{int(std::floor(centre/cell-w)),int(std::floor(centre/cell+w))};
            };
            auto [ax,bx]=range(origin.x,a.x,b.x);
            auto [ay,by]=range(origin.y,a.y,b.y);
            auto [az,bz]=range(origin.z,a.z,b.z);
            for(int i=ax;i<=bx;i++)for(int j=ay;j<=by;j++)for(int k=az;k<=bz;k++){
                geo::strata::Site s;
                if(!s.pick(town.body,layer,i,j,k,town.radius))continue;
                auto delta=s.up*town.radius-origin;
                if(std::abs(a.scalar(delta))>d.x+4.*s.radius||
                   std::abs(b.scalar(delta))>d.z+4.*s.radius)continue;
                for(int l=0;l<s.count;l++){
                    geo::strata::Polytope q;
                    q.form(s,l,town.radius);
                    auto offset=centre-q.center;
                    double h=-offset.scalar(up);
                    if(h+q.extent<=y||std::abs(a.scalar(offset))>d.x+q.extent||
                       std::abs(b.scalar(offset))>d.z+q.extent)continue;
                    double low=h-q.extent,high=h+q.extent;
                    for(int f=0;f<q.count&&low<=high;f++){
                        auto n=q.normals[f];
                        double t=n.scalar(up);
                        double room=q.offsets[f]-n.scalar(offset)+
                            d.x*std::abs(n.scalar(a))+d.z*std::abs(n.scalar(b));
                        if(t>1.e-10)high=std::min(high,room/t);
                        else if(t< -1.e-10)low=std::max(low,room/t);
                        else if(room<0.)low=high+1.;
                    }
                    if(low<=high)y=std::max(y,high);
                }
            }
        }
    }
    // The planning grid is centred at the nominal sphere. The settlement
    // itself sits in a flat chart through its physical altitude, and the
    // vertical below a far corner can miss that sample by many metres.
    // Test the rough littoral and folded-volcanic fields independently,
    // preserving the existing grade as long as it carries the foundation.
    static bool rough(const Town& t){
        return t.body==0||geo::types[t.body][8]==13;
    }
    static double groundAt(const Town& t,Point p,double axial){
        double h=t.land(p*(t.radius/axial)).ground;
        double r=t.radius+h,r2=p.dot(p);
        return h-t.ground-r2/(r+std::sqrt(r*r-r2));
    }
    void check(const Town& t,const Block& d){
        if(!rough(t))return;
        constexpr double spacing=26.;
        const int n=std::max(3,int(std::ceil((d.x+d.x)/spacing)));
        const int m=std::max(3,int(std::ceil((d.z+d.z)/spacing)));
        const double datum=t.radius+t.ground;
        const double room=t.body?13.5:5.2;
        const double foot=t.body?5.:7.4;
        for(int i=0;i<=n;i++)for(int j=0;j<=m;j++){
            auto p=d.local(d.x*(2.*i/n-1.),d.z*(2.*j/m-1.));
            double h=groundAt(t,p,std::sqrt(datum*datum-p.dot(p)));
            if(h+room+1.>y||h-foot-1.<bottom){
                h=groundAt(t,p,datum+h);
                y=std::max(y,h+room);
                bottom=std::min(bottom,h-foot);
            }
        }
        // Narrow volcanic lips can remain entirely inside a survey cell.
        // Look between the support points nearest the deck, then close
        // in on a crest to within a metre. Preserve an existing street
        // unless its surveyed crest conflicts with the utility fascia.
        if(t.body){
            double proposed=y;
            const double a=d.x/n,b=d.z/m;
            auto sample=[&](Point p){
                double h=groundAt(t,p,datum);
                return h+4.>y?groundAt(t,p,datum+h):h;
            };
            for(int i=0;i<n;++i)for(int j=0;j<m;++j){
                double x=(2*i+1)*a-d.x,z=(2*j+1)*b-d.z;
                double peak=sample(d.local(x,z));
                if(peak+std::hypot(a,b)<y)continue;
                double dx=a*.5,dz=b*.5;
                for(int l=0;l<4&&peak+2.*std::hypot(dx,dz)>y-2.;l++){
                    double sx=x,sz=z;
                    for(int u=-1;u<=1;++u)for(int v=-1;v<=1;++v){
                        if(!u&&!v)continue;
                        double k=sample(d.local(sx+u*dx,sz+v*dz));
                        if(k>peak){x=sx+u*dx;z=sz+v*dz;peak=k;}
                    }
                    dx*=.5;dz*=.5;
                }
                proposed=std::max(proposed,peak+1.52);
            }
            y=proposed;
        }
    }
    Bench(const Town& town,const Block& d){
        y=-1.e6;bottom=1.e6;
        double sea=0;
        // Survey every corner and each street at quarter points. Steep
        // off-world fields need extra interior gauges beyond the lanes.
        for(int i=-2;i<=2;i++)for(int j=-2;j<=2;j++){
            if(!town.body&&i&&j&&((i%2)||(j%2)))continue;
            auto p=d.local(i*.5*d.x,j*.5*d.z);
            auto s=town.land(p);
            auto project=[&](double level){
                double r=town.radius+level;
                return level-town.ground-p.dot(p)/(r+std::sqrt(r*r-p.dot(p)));
            };
            double h=project(s.ground);
            y=std::max(y,h);bottom=std::min(bottom,h);
            if(!town.body&&s.ground-s.bed>1.)sea+=1.;
        }
        double relief=y-bottom;
        if(town.body>=2)crowns(town,d);
        double apron=town.body>=3?8.3:town.body==2?4.7:5.2;
        y+=apron+std::min(32.,.22*relief)+(sea?5.8:0.);
        bottom-=8.8+std::min(42.,.31*relief);
    }
    // A cliff between blocks can carry its own freestanding outcrop.
    // Survey the moving floor's full clearance against that interval.
    // The lower bound is monotone in both deck heights, so independent
    // raises for adjacent spans commute and cannot lower another route.
    double bridgeRise(const Town& t,const Plan::Link& line,const Bench& other)const{
        auto a=t.street.blocks[line.from].end(line.start);
        auto b=t.street.blocks[line.to].end(line.end);
        if(y>other.y)std::swap(a,b);
        double h=std::min(y,other.y),rise=std::abs(y-other.y),need=0.;
        auto span=b-a;
        double width=span.length();
        auto axis=span*(1./width);
        auto limit=[&](double x){
            double bus=(x-Incline::inset-3.23)/(width-2.*Incline::inset);
            double pod=(x-Incline::inset-2.13)/(width-2.*Incline::inset);
            return h+rise*std::max(0.,std::min(bus,pod))-1.19;
        };
        for(double u:{.05,.24,.5,.76,.95}){
            auto p=a+span*u;
            double ground=t.land(p).ground,r=t.radius+ground;
            double z=ground-t.ground-p.dot(p)/(r+std::sqrt(r*r-p.dot(p)));
            need=std::max(need,z-limit(width*u));
        }
        // The moving cabin cannot follow a crest between sparse site
        // samples. Check the lateral extent of both cabin tracks in the
        // same tangent chart as the platform and keep the first wheel
        // contact clear, including the horizontal nose over a rising rail.
        if(rough(t)){
            auto across=axis.right();
            double datum=t.radius+t.ground;
            int n=std::max(3,int(std::ceil(width/8.)));
            for(int i=1;i<n;i++){
                double x=width*i/n;
                auto p=a+axis*x;
                double lower=limit(x);
                for(double lateral:{-2.7,2.7}){
                    auto site=p+across*lateral;
                    double z=site.dot(site);
                    double R=std::sqrt(datum*datum-z);
                    double local=groundAt(t,site,R);
                    need=std::max(need,local+1.18-lower);
                }
            }
        }
        if(!t.body)return need;
        Bench probe=*this;
        auto excess=[&](double x,double length){
            Block envelope{};
            envelope.p=a+axis*(x+.5*length);envelope.e=axis;
            envelope.x=.5*length;envelope.z=5.8;
            double floor=limit(x);
            probe.y=floor;
            probe.crowns(t,envelope);
            return probe.y-floor;
        };
        // Most crossings have no obstruction at their lowest point.
        // Subdivide the rare occupied envelopes for a tighter bound.
        if(excess(0.,width)>need){
            int n=int(width/4.)+1;
            double pitch=width/n;
            for(int i=0;i<n;i++)need=std::max(need,excess(i*pitch,pitch));
        }
        return need;
    }
};
inline std::vector<Bench> grading(const Town& t){
    std::vector<Bench> deck;
    deck.reserve(t.street.blocks.size());
    for(const auto& block:t.street.blocks)deck.emplace_back(t,block);
    std::vector<double> rise(deck.size());
    for(const auto& link:t.street.links){
        double h=deck[link.from].bridgeRise(t,link,deck[link.to]);
        for(int i:{link.from,link.to})rise[i]=std::max(rise[i],h);
    }
    for(unsigned i=0;i<rise.size();i++){
        deck[i].y+=rise[i];
        deck[i].check(t,t.street.blocks[i]);
        deck[i].supports(t,t.street.blocks[i]);
    }
    return deck;
}
// The landing catalogue needs only the first deck and its incident links.
inline Bench stationGrade(const Town& t){
    Bench root(t,t.street.blocks.front());
    double rise=0.;
    for(auto& line:t.street.links){
        if(!line.from){
            Bench neighbor(t,t.street.blocks[line.to]);
            rise=std::max(rise,root.bridgeRise(t,line,neighbor));
        }else if(!line.to){
            Bench neighbor(t,t.street.blocks[line.from]);
            rise=std::max(rise,neighbor.bridgeRise(t,line,root));
        }
    }
    root.y+=rise;
    root.check(t,t.street.blocks.front());
    return root;
}
// The survey contains only fixed mineral contacts and static bridge
// clearances. Keep one immutable record per block. Geometry, shadows, atmosphere
// and actual traffic continue to run through the normal live paths.
struct Foundations {
    std::once_flag install;
    std::atomic<bool> ready{false};
    const Directory* region=nullptr;
    std::vector<std::vector<Bench>> charts;
    static Foundations& book(int body){
        static Foundations worlds[5];
        return worlds[body];
    }
    static int policy(){
        static const int level=[]{
            auto q="2";
            if(!q||!q[0]||q[1])return 0;
            return q[0]=='1'?1:q[0]=='2'?2:0;
        }();return level;
    }
    static void prepare(const Directory& d){
        if(!policy()||d.body<0||d.body>4)return;
        auto& table=book(d.body);
        std::call_once(table.install,[&](){
            table.region=&d;
            table.charts.resize(d.towns.size());
            const size_t limit=policy()==1?128:0;
            #pragma omp parallel for schedule(dynamic,1)
            for(int i=0;i<int(d.towns.size());++i){
                auto& t=d.towns[i];
                if(t.street.blocks.size()>=limit)table.charts[i]=grading(t);
            }
            table.ready.store(true,std::memory_order_release);
        });
    }
    static const std::vector<Bench>* find(const Town& t){
        if(t.body<0||t.body>4)return nullptr;
        auto& q=book(t.body);
        if(!q.ready.load(std::memory_order_acquire))return nullptr;
        auto& src=q.region->towns;
        // Don't subtract unrelated pointers. Offline tools can construct
        // a second directory with the same body ID and different charts.
        for(size_t i=0;i<src.size();++i)if(&src[i]==&t)
            return q.charts[i].size()==t.street.blocks.size()?&q.charts[i]:nullptr;
        return nullptr;
    }
};

// Work in the same tangent chart as the platform and both bridge
// landings. An empty side has no opening. At an occupied side the
// interior and exterior guards overlap on the actual bearing of the link.
struct Verge {
    static constexpr double ledge=.15,inset=.58,half=.195;
    // The survey leaves 7.5 m at the ends of the frontage and 3.7 m
    // behind it. Retain the chamfer wherever the occupied corner can
    // still support a continuous 3.16 m verge normal to that diagonal.
    static double bevel(double x,double z){
        double u=1./(x-ledge),v=1./(z-ledge);
        return std::min(.113,(7.5-ledge)*u+(3.7-ledge)*v-3.16*std::sqrt(u*u+v*v));
    }
    static unsigned shift(int side){return unsigned((std::abs(side)==1?0:12)+(side>0?6:0));}
    static unsigned bearing(Point facing,Point travel){
        // Plan::interchange requires cos^2 >= .685. Thus |tan| < .679.
        // Six bits bound the tangential landing error to 44 mm at
        // either rail. The end return overlaps by more than twice that.
        double skew=facing.right().dot(travel)/facing.dot(travel);
        return unsigned(std::clamp(int(std::round(skew*45.))+32,1,63));
    }
    static double turn(unsigned mark){return (int(mark)-32)*(1./45.);}
    // Each of the four six-bit codes is an integer. The entire
    // descriptor is exactly representable in the unused east slot of
    // a family-14 parcel. No address or collision format changes.
    static unsigned mark(unsigned record,int side){return (record>>shift(side))&63;}
    static void surround(yard::Kit& kit,const yard::Axes& at,const Parcel& q,int shell,int stone){
        const unsigned gates=unsigned(q.east);
        double x=.5*q.width,z=.5*q.depth;
        const double X=x-ledge,Z=z-ledge,d=inset-ledge,g=bevel(x,z);
        const double c=std::sqrt(1./(X*X)+1./(Z*Z));
        // The loft clips at |u|/X+|v|/Z = 2-g. Parallel offset of the
        // three planes gives the two mitres of each diagonal return.
        const double tx=X*(1.-g-d*(c-1./Z)),tz=Z*(1.-g-d*(c-1./X));
        auto fence=[&](Point a,Point b,int material,double top){
            auto e=b-a;
            const double length=e.length();
            e=e*(1./length);
            const auto v=at.dir({e.x,0.,e.z}),w=at.dir({-e.z,0.,e.x});
            auto bar=yard::Axes{at.at({.5*(a.x+b.x),0.,.5*(a.z+b.z)}),v,at.y,w};
            kit.box(bar,material,{0.,.5*(top-.078),0.},{length+.38,top+.078,2.*half});
            if(q.detail>=2)
                kit.box(bar,material==stone?shell:bronze,{0.,top+.021,0.},{length+.35,.112,.314});
        };
        // A low-detail terrace can omit the metal coping. The stone
        // alone clears the 22 mm street crown by at least 1.09 m.
        for(int s:{-1,1}){
            for(int t:{-1,1})fence({s*(x-inset),t*tz},{s*tx,t*(z-inset)},shell,1.140);
            for(int axis:{1,2}){
                const int side=s*axis;
                const Point n=axis==1?Point{double(s),0.}:Point{0.,double(s)};
                const Point mid=n*((axis==1?x:z)-inset),lateral=n.right();
                const double span=axis==1?tz:tx;
                const int coat=axis==1?shell:stone;
                const double h=axis==1?1.129:1.116;
                unsigned k=mark(gates,side);
                if(!k)fence(mid-lateral*span,mid+lateral*span,coat,h);
                else{
                    const double a=turn(k),c=std::sqrt(1.+a*a);
                    for(int t:{-1,1}){
                        const double edge=t*5.49*c-inset*a;
                        fence(mid+lateral*edge,mid+lateral*(t*span),coat,h);
                    }
                }
            }
        }
    }
    static void landing(yard::Kit& kit,const yard::Axes& axes,const Parcel& q){
        const double run=.5*Incline::span(q);
        for(int end:{-1,1}){
            unsigned mark=(unsigned(q.join)>>(end<0?0:6))&63;
            if(!mark)continue;
            double a=turn(mark);
            for(int s:{-1,1}){
                // Local +Z changes handedness between the two outward
                // directions. The gentle crossing has a longer footway
                // on one side. The two-car stations have two short bays.
                double join=-end*s*5.49*a-inset*std::sqrt(1.+a*a);
                double l=std::max(-Incline::wing+.048,join-.204);
                double r=s<0&&!Incline::needed(q)?Incline::inset+.110:2.245;
                if(l>=r-.036)continue;
                double x=end*(run-.5*(l+r)),y=end<0?q.west:q.east;
                kit.box(axes,iron,{x,y+.526,s*5.49},{r-l,1.182,.274});
                if(q.detail>=2)kit.box(axes,bronze,{x,y+1.146,s*5.49},{r-l,.095,.236});
            }
        }
    }
};


inline std::vector<Parcel> parcels(const Town& town){
    const auto& blocks=town.street.blocks;
    std::vector<Parcel> lots;
    auto prepared=Foundations::find(town);
    auto local=prepared?std::vector<Bench>{}:grading(town);
    const auto& footing=prepared?*prepared:local;
    lots.reserve(blocks.size()*18);
    std::vector<unsigned> access(blocks.size());
    for(const auto& l:town.street.links){
        const auto& from=blocks[l.from];const auto& to=blocks[l.to];
        auto a=from.end(l.start),b=to.end(l.end);
        access[l.from]|=Verge::bearing(a-from.p,b-a)<<Verge::shift(l.start);
        access[l.to]|=Verge::bearing(b-to.p,a-b)<<Verge::shift(l.end);
    }
    unsigned position=0;
    for(const auto& d:blocks){
        auto& deck=footing[position++];
        double yaw=std::atan2(-d.e.z,d.e.x);
        d.parcels(town.body,deck.y,[&](const Parcel& q){lots.push_back(q);});
        // Family 14 is both a cut terrace and the local traffic page.
        // Leave headroom for its signals and vehicles. All geometry is
        // relative to the deck's own survey, including the pressure locks.
        Parcel avenue{d.seed,{d.p.x,deck.bottom,d.p.z},2.*d.x,2.*d.z,
                     deck.y-deck.bottom+8.,yaw,14,town.body,d.flow,4u};
        avenue.world=town.body;
        avenue.east=float(access[position-1]);
        avenue.datum=deck.y-deck.bottom;
        // For service terraces the join word is the footing mask and
        // west is its extension beneath the existing masonry. Move only
        // the page's lower bound, preserving the lane's physical datum.
        if(deck.bearing){
            avenue.join=int(deck.bearing);
            avenue.west=deck.depth;
            avenue.p.y-=deck.depth;
            avenue.datum+=deck.depth;
            avenue.height+=deck.depth;
        }
        lots.push_back(avenue);
    }
    for(const auto& line:town.street.links){
        auto& root=blocks[line.from];
        auto& d=blocks[line.to];
        auto a=root.end(line.start),b=d.end(line.end),v=b-a,c=(a+b)*.5;
        auto& at=footing[line.from];auto& deck=footing[line.to];
        double low=std::min(at.y,deck.y)-3.4,hi=std::max(at.y,deck.y)+7.3;
        Parcel pass{line.seed,{c.x,low,c.z},v.length()+2.*Incline::wing,11.6,hi-low,
                    std::atan2(-v.z,v.x),15,town.body,.5*(root.flow+d.flow),4u};
        pass.world=town.body;
        // A family-15 crossing carries both matching codes in join.
        pass.join=int(Verge::mark(access[line.from],line.start)|
                      (Verge::mark(access[line.to],line.end)<<6));
        // The extra chart width owns the flared entrances on both
        // thresholds, including the oblique cut against each deck.
        pass.datum=Incline::wing;
        pass.west=float(at.y-low);pass.east=float(deck.y-low);
        lots.push_back(pass);
    }
    return lots;
}

struct PublicWorks {
    const Parcel& lot;
    yard::Kit& kit;
    yard::Axes axes;
    double x,z;
    using Axes=yard::Axes;
    PublicWorks(yard::Kit& house,const Parcel& q):
        lot(q),kit(house),axes(Axes{q.p}.yaw(q.yaw)),x(.5*q.width),z(.5*q.depth){}
    void terrace(){
        auto axes=this->axes.shift({0.,lot.west,0.});
        double h=lot.datum-lot.west;
        int body=lot.world;
        int stone=body==2?basalt:body==3?brick:body==4?iron:limestone;
        int casing=body==0?patina:body==2?gunmetal:body==3?bronze:enameled;
        int deck=body==0?footway:body==2?iron:tarmac;
        auto ground=Axes{axes.base,axes.x,axes.z,axes.y};
        const double cut=Verge::bevel(x,z);
        auto platform=[&](int mat,double bottom,double top,double foot,double brow){
            kit.loft(ground,mat,{bottom,0.,0.,x-foot,z-foot,cut},{top,0.,0.,x-brow,z-brow,cut});
        };
        // Battered mineral foot, continuous utility level and a projecting
        // parapet. Where the ground rises it occludes the buried faces.
        // A narrow cutwater, battered shaft and flared shoulder. The
        // open channels remain traversable below the existing deck.
        if(lot.west>0.f){
            const double e=lot.west;
            const double r=std::min({.037*x,.072*z,1.56+.023*e});
            const double shell=std::min(.28*e,6.+r*.85);
            const double collar=std::min(.19*e,3.4);
            for(unsigned i=0;i<32;++i)if(unsigned(lot.join)&(1u<<i)){
                auto p=Bench::pier(i,x,z);
                auto pile=[&](int mat,double bottom,double top,double foot,double brow){
                    kit.loft(ground,mat,{bottom,p.x,p.z,r*foot,r*.81*foot,.52},
                                         {top,p.x,p.z,r*brow,r*.81*brow,.52});
                };
                pile(basalt,-e,-e+collar,1.4,1.19);
                pile(stone,-e+collar-.1,-shell+.1,1.2,.88);
                pile(stone,-shell,.68,.88,2.38);
                if(lot.detail>=2)pile(iron,-.42,-.17,2.4,2.47);
            }
        }
        platform(basalt,0.,h*.46,.2,3.8);
        platform(stone,h*.43,h-1.42,3.8,1.71);
        platform(casing,h-1.47,h-.38,1.53,.39);
        platform(deck,h-.41,h,.33,.15);
        auto at=axes.shift({0.,h,0.});
        Verge::surround(kit,at,lot,casing,stone);
        unsigned token=unsigned(lot.seed);
        kerbside::roadbed(kit,at,token,highway,deck,2*x-.12,10.26,4.56,.016,0.,true);
        for(int sign:{-1,1}){
            kit.box(at,tarmac,{0,.011,sign*(z+4.41)*.5},{10.88,.022,z-4.54});
            if(kerbside::streets()&1)
                kit.parts.back().origin=kerbside::chart(7,kerbside::terminal+(token&31u),sign);
            for(int j:{-1,1}){
                // Keep both the centre crossing and each link approach
                // clear. Promenades continue behind the lamp standards.
                double run=x-14.4;
                if(run>1.6&&lot.detail>=1){
                    auto edge=at.shift({j*(9.+.5*run),.001,sign*4.56}).yaw(sign<0?.5*plan::tau:0.);
                    kerbside::collector(kit,edge,run,token,stone,sign>0?cool:warm,lot.detail);
                }
            }
            int n=Power::fixtures(x);
            for(int half:{-1,1})for(int j=0;j<n;j++){
                double p=half*(8.4+(j+.5)*(x-13.)/n);
                auto here=at.shift({p,0,sign*5.13});
                kit.box(here,iron,{0,2.52,0},{.17,5.04,.17});
                kit.box(here,sign<0?warm:cool,{0,4.981,-sign*.43},{1.08,.165,.71});
                kit.parts.back().origin=sign<0?5925364.f:5925365.f;
                if(lot.detail<2)continue;
                kit.box(here,casing,{0,5.134,-sign*.33},{1.27,.154,.93});
                kit.box(here,stone,{0,.31,0},{.418,.62,.44});
                if(lot.detail<3)continue;
                kit.box(here,bronze,{0,.65,0},{.46,.06,.47});
                auto plate=here.shift({.102,2.19,0}).yaw(.25*plan::tau);
                kit.box(plate,letter,{0,0,0},{.39,.146,.055});
                kit.parts.back().origin=Legend::transit;
                kit.box(here,iron,{0,4.77,-sign*.24},{.16,.19,.56});
            }
        }
        if(lot.detail>=1){
            int n=int((x-.84)/3.1);
            for(int j=-n;j<=n;j++)if(std::abs(j)>2)
                kit.box(at,tiles,{j*3.1,.023,0},{1.52,.012,.132});
            for(int side:{-1,1})for(int k=-5;k<=5;k++)
                kit.box(at,footway,{side*7.53,.028,k*.771},{1.62,.019,.338});
        }
        // Girdle each exposed cliff with stepped terracotta rain gardens,
        // pressure glazing and mechanical piers cut into the same skirt.
        if(lot.detail>=1)for(int side:{-1,1}){
            auto face=at.yaw(side<0?.5*plan::tau:0.);
            int count=std::max(1,std::min(7,int(.43*h/5.5)));
            for(int i=0;i<count;i++){
                double t=(i+.5)/count;
                double u=-(1.62+t*(.49*h-1.62));
                double depth=z-1.23-2.06*t;
                for(int s:{-1,1}){
                    double length=.83*x-8.;
                    kit.box(face,i%2?vent:waterglass,{s*(8.+length*.5),u,depth},
                            {length,std::min(2.36,.26*h/count),.67});
                    kit.box(face,body?casing:moss,{s*(8.+length*.5),u-.16,depth+.53},{length,.17,.56});
                }
            }
        }
        if(lot.detail>=3)for(int s:{-1,1})for(int j:{-1,1}){
            double along=8.+.37*(x-14.);
            auto stand=at.shift({j*along,0,s*8.46});
            kit.box(stand,casing,{0,.303,0},{4.51,.606,1.28});
            kit.box(stand,body?tiles:moss,{0,.651,0},{4.23,.17,1.06});
            kit.box(stand,stone,{0,.397,-s*.895},{4.58,.126,.583});
            kit.box(stand,warm,{0,.278,-s*.953},{4.36,.081,.087});
            if(!body){
                unsigned seed=token+221u*(s+1)+73u*(j+1);
                yard::arboretum::plant(kit,stand.shift({0,.736,0}).yaw(s>0?.5*plan::tau:0.),
                    {3.91,.713,1.01},seed,int(lot.detail)-2,.74,.51,0.);
                double bay=8.+.72*(x-14.);
                if(bay-along>4.6&&seed%5==1){
                    auto rack=at.shift({j*bay,.001,s*8.46}).yaw(s>0?.5*plan::tau:0.);
                    kerbside::dock(kit,rack,seed,lot.detail);
                }
            }
            for(int k=-4;k<=4;k++)
                kit.box(stand,iron,{k*.46,.472,-s*.881},{.073,.028,.53});
        }
    }
    void climb(){
        Incline guide(lot);
        guide.build(kit,axes);
        Verge::landing(kit,axes,lot);
        if(Incline::needed(lot))return;
        // The gentle crossing has uninterrupted pavement on its
        // negative-Z side. Both bearings tie into the same end slabs.
        x=.5*guide.run;
        auto axis=axes.yaw(.25*plan::tau);
        auto band=[&](int m,double y,double h,double side,double width,double bevel){
            kit.loft(axis,m,{-x,side,lot.west+y,width,h,bevel},
                            {x,side,lot.east+y,width,h,bevel});
        };
        band(iron,-1.111,.986,3.687,1.977,.274);
        band(footway,-.16,.179,3.687,2.029,.05);
        for(double edge:{1.817,5.34}){
            band(lot.world?gunmetal:limestone,.425,.435,edge,.142,.06);
            band(bronze,.878,.044,edge,.143,.16);
            band(railing,1.157,.066,edge,.117,.06);
            int steps=int(x/2.1)+1;
            for(int j=0;j<steps;j++){
                double t=(j+.5)/steps,y=lot.west+(lot.east-lot.west)*t;
                kit.box(axes,iron,{x*(2.*t-1.),y+.976,-edge},{.147,.424,.147});
            }
            if(lot.detail<2)continue;
            for(int j:{-1,1}){
                double y=j<0?lot.west:lot.east;
                kit.box(axes,iron,{j*x,y+.603,-edge},{.172,1.216,.256});
                kit.box(axes,cool,{j*x,y+1.238,-edge},{.178,.062,.197});
            }
        }
    }
    void construct(){
        int prior=kit.identity;
        kit.identity=1+int(architecture::choice(lot.seed,81)&0x7fffu);
        size_t first=kit.parts.size();
        if(lot.family==14)terrace();else climb();
        unsigned code=0x400000u|((unsigned(lot.seed)&127u)<<12)|(3u<<9)|187u;
        for(size_t j=first;j<kit.parts.size();j++){
            auto& tag=kit.parts[j].origin;
            // The letter shader reads a legend address directly.
            if((kit.parts[j].skin&63)!=letter&&(tag<5505024.f||tag>=6356992.f))tag=float(code);
        }
        kit.identity=prior;
    }
};
}
