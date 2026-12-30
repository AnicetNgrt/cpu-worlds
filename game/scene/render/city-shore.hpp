#pragma once
#include "parts.hpp"
#include "city-route.hpp"
#include <utility>

// Reclamation occurs after civil routing. A canal and its two paths are
// reserved first. A district can extend its streets onto the lower berm
// only where the actual frontage and its setback fit. The same choice of
// property, access, family and tenure feeds the transport and night maps.
namespace peri::metropolis {
namespace land {
using plan::Point;
using plan::Island;
using plan::Draw;
struct Allocation {
    std::vector<Island> bounds;
    static constexpr int N=200;
    std::vector<std::vector<unsigned>> table;
    int bucket(double a)const{return std::clamp(int(100.+a/340.),0,N-1);}
    Allocation():table(N*N){bounds.reserve(131072);}
    bool include(Island b,bool protect=false){
        double u=b.radius({1,0})+3.,v=b.radius({0,1})+3.;
        int x0=bucket(b.p.x-u),x1=bucket(b.p.x+u);
        int y0=bucket(b.p.z-v),y1=bucket(b.p.z+v);
        if(!protect)for(int j=y0;j<=y1;j++)for(int i=x0;i<=x1;i++){
            for(auto k:table[j*N+i])if(!b.apart(bounds[k],1.70))return false;
        }
        for(int j=y0;j<=y1;j++)for(int i=x0;i<=x1;i++)table[j*N+i].push_back(unsigned(bounds.size()));
        bounds.push_back(b);
        return true;
    }
};
// The shore is a common free boundary. Surveyed lots, the bridge abutment
// and the first inhabited terrace have a fixed footprint. The two edges of
// the bank can spread outward with the current. Their inner obstacle is the
// projection of every inhabited rect onto each crossed interval. This keeps
// the support valid under linear interpolation, including between knots.
struct Margin {
    double z,left,right;
    float terrace[2]{},reserve[2]{};
    double span()const{return left+right;}
};
struct Bank {
    static constexpr int maxCount=15;
    int count=0;
    std::vector<Margin> edge;
    enum Coast:unsigned char {Quay,Reed,Steps,Pointbar};
    Coast mode[2]{};
    double grade=0.;
    void estuary(const Island&,std::vector<Parcel>&,size_t);
    // Atlas bounds include the larger of the two section widths PLUS
    // the centre delta. Keep this conservative for very asymmetric quays.
    double bound=0.;
    double west=0.,east=0.;
    void solve(int body,const Island& site,std::vector<Parcel>& lots,size_t base){
        if(!body){estuary(site,lots,base);return;}
        edge.resize(maxCount);
        auto& root=lots[base];
        grade=root.height;
        double w=.5*root.width,d=.5*root.depth;
        Point anchor{root.p.x,root.p.z};
        Draw r{site.seed^0x73dd4f1cf533e21full};
        Point axis=site.e,normal=axis.right();
        double begin=1.e6,end=-1.e6;
        auto survey=[&](auto put){
            // Central blocks have their own piled foundation. Overlap the
            // retaining wall at their feet so adjacent streets share ground.
            auto c=site.p-anchor;
            put(c.dot(axis),c.dot(normal),site.x*.84,site.z*.91,7.);
            for(size_t j=base+1;j<lots.size();j++){
                auto& a=lots[j];
                Point p=Point{a.p.x,a.p.z}-anchor;
                Point u=plan::direction(-a.yaw),v=u.right();
                auto project=[&](Point k){return .5*(a.width*std::abs(u.dot(k))+a.depth*std::abs(v.dot(k)));};
                put(p.dot(axis),p.dot(normal),project(axis),project(normal),4.8);
            }
        };
        survey([&](double,double z,double,double b,double s){
            begin=std::min(begin,z-b-s);end=std::max(end,z+b+s);
        });
        double along=body?0.:std::exp(-.000092*anchor.length());
        double flood=std::clamp(.24+along*.39+r.pick(-.11,.21),.12,.84);
        double lo=std::min(-d,begin-7.),hi=std::max(d,end+7.);
        begin+=std::max(-89.,lo-begin)*(body?.06:flood)+r.pick(-9.,-4.);
        end+=std::min(103.,hi-end)*(body?.08:std::min(.89,flood*r.pick(.4,1.76)))+r.pick(3.,16.);
        int n=std::clamp(int(4.+(end-begin)/71.)+r.index(4),5,maxCount-1);
        count=n+1;
        double dz=(end-begin)/n;
        for(int i=0;i<=n;i++){
            // Vary the distance between bends, but don't permit a reversal.
            double z=begin+dz*(i+(i&&i<n?r.pick(-.268,.268):.0));
            edge[i]={z,11.,11.};
        }
        survey([&](double x,double z,double a,double b,double setback){
            for(int i=0;i<n;i++){
                if(z+b+setback<edge[i].z||z-b-setback>edge[i+1].z)continue;
                for(int j:{i,i+1}){
                    auto& q=edge[j];
                    q.left=std::max(q.left,a-x+setback);
                    q.right=std::max(q.right,a+x+setback);
                }
            }
        });
        // The narrowest admissible bank is often very jagged. Integrate
        // a slope-limited diffusion with a unilateral (dry parcel) constraint.
        // Active wharves stay rectilinear. Exposed slopes acquire wider toes.
        double flow=std::cos(.52)*axis.x+std::sin(.52)*axis.z;
        for(int side:{-1,1}){
            double bias=r.pick(-.62,.75);
            double toe=(body?5.8:12.3)*(1.-.39*flow*side);
            bool estuary=!body&&anchor.length()>740.;
            bool tidal=estuary&&r.index(5)!=0;
            double seed[maxCount]={},u[maxCount]={},v[maxCount]={};
            for(int i=0;i<=n;i++){
                auto& q=edge[i];
                seed[i]=side<0?q.left:q.right;
                double x=(2.*i-n)/n;
                double bank=std::max(0.,w-seed[i]);
                double wedge=std::max(.0,1.24-std::abs(x+.33*bias));
                double drift=tidal?bank*std::min(1.34,wedge*(flood+r.pick(.05,.71))):0.;
                double floor=seed[i]+toe*r.pick(.58,1.51);
                seed[i]=std::max(floor,floor+drift+std::min(43.,toe*1.6)*r.pick(-.73,.79));
                u[i]=seed[i];
            }
            double a=tidal?.87:.60,slope=tidal?1.39:2.48;
            for(int it=0;it<13;it++){
                for(int i=0;i<=n;i++){
                    int l=std::max(0,i-1),h=std::min(n,i+1);
                    double dl=edge[i].z-edge[l].z,dh=edge[h].z-edge[i].z;
                    double avg=(u[l]*dh+u[h]*dl)/(dl+dh);
                    double free=seed[i]+a*(avg-seed[i]);
                    v[i]=std::max({seed[i],free,u[l]-dl*slope,u[h]-dh*slope});
                }
                std::copy(v,v+n+1,u);
            }
            for(int i=0;i<=n;i++){
                double extent=u[i];
                if(body==0&&anchor.length()<650.)extent=std::min(extent,std::max(seed[i],w+3.));
                if(side<0)edge[i].left=extent;
                else edge[i].right=extent;
            }
        }
        for(int i=0;i<=n;i++){
            auto q=edge[i];
            west=std::max(west,q.left);east=std::max(east,q.right);
            if(!i)continue;
            auto p=edge[i-1];
            double shift=.5*std::abs(p.right-q.right+q.left-p.left);
            bound=std::max(bound,std::max({p.left,p.right,q.left,q.right})+shift);
        }
        root.width=2.*(bound+6.);
        root.depth=2.*(std::max(-begin,end)+6.);
    }
};
#include "city-estuary.hpp"
struct Belt {
    std::vector<Bank> banks;
    std::vector<Parcel> lots;
    std::vector<unsigned> first;
    // The limit on top of a caisson is set by the *local* spherical sea.
    // Avoid a common planar slab across a 60 km field. The smaller structures
    // use their home district's grade, not the roof of a passing transit link.
    IN_TOWN explicit Belt(int id)
#ifdef PART_TOWN
    {
        auto& f=fabric(id);auto& g=plan::routes(id);
        const auto& islands=f.islands;
        Allocation sites;
        for(auto& d:islands)sites.include(d,true);
        sites.include({{0,0},{1,0},176.,176.,-1,0},true);
        for(auto& q:g.spans){
            auto e=(q.b.p-q.a.p)*(1./q.distance);
            sites.include({(q.a.p+q.b.p)*.5,e,.5*q.distance+11.,10.4,-1,0},true);
        }
        lots.reserve(90000);
        banks.resize(islands.size());
        for(unsigned i=0;i<islands.size();i++){
            first.push_back(unsigned(lots.size()));
            const auto& d=islands[i];
            auto& w=f.wards[d.ward];
            const auto& board=f.decks[i];
            auto at=d.p;
            Draw r{d.seed^0xb2c373670d97694full};
            const double yaw=std::atan2(-d.e.z,d.e.x);
            const double central=std::exp(-at.dot(at)/(2.*5300.*5300.));
            const double reach=(.46+.47*central+.28*r.u())*(id?.76:1.);
            // A colony grows across a set of intersecting low terraces.
            // Opposite edges of a canal seldom have the same age or height.
            double width=d.x+(id?92.:179.)*reach;
            double breadth=d.z+(id?91.:221.)*reach;
            if(id){
                double limit=.64*std::min(d.x,d.z)+55.;
                width=std::min(width,d.x+limit);breadth=std::min(breadth,d.z+limit);
            }
            double offset=r.pick(-.24,.24)*(breadth-d.z);
            double off=r.pick(-.26,.26)*(width-d.x);
            Point p=d.world(off,offset);
            double radius=std::max(width,breadth);
            // Keep the terminal bore and the nav channel clear.
            if(id==0&&p.length()<radius+213.){
                double reduced=std::clamp((p.length()-204.)/radius,.0,1.);
                width*=reduced;breadth*=reduced;
            }
            const double surface=spindle::sea;
            auto sea=[&](Point q){return std::sqrt(surface*surface-q.dot(q))-surface;};
            double base=(id?board.low-27.:sea(p)-10.);
            double y=(id?board.low+.42*(board.high-board.low)+2.4:sea(p)+r.pick(2.42,5.12));
            if(width<91.||breadth<87.||y<=base+.4)continue;
            lots.push_back({i,{p.x,base,p.z},width*2,breadth*2,y-base,yaw,12,id,.5,2u});
            // Multiple traditions can meet at a landing. A terrace takes
            // the alignment of the street above, the end face or the bend.
            auto permit=[&](Point q,Point axis,double a,double b){
                if(q.length()+std::hypot(a,b)>32060.)return false;
                for(int sign:{-1,1})for(int s:{-1,1}){
                    auto c=q+axis*(a*sign)+axis.right()*(b*s)-p;
                    auto u=d.e.dot(c),v=d.e.right().dot(c);
                    if(u*u/(width*width)+v*v/(breadth*breadth)>.87)return false;
                }
                return sites.include({q,axis,a,b,int(i),0});
            };
            auto occupy=[&](Point q,Point dir,double a,double b,int role,int style,double strength){
                if(!permit(q,dir,a,b))return false;
                double storey=role==1?3.26:role==7?4.08:3.88;
                double floors=std::clamp(std::floor(strength*std::sqrt(a*b)/storey),2.,63.);
                double k=r.pick(.61,.96);
                double phi=std::atan2(-dir.z,dir.x);
                lots.push_back({r.next(),{q.x,y,q.z},2*a,2*b,storey*floors,phi,role,style,k,4u});
                return true;
            };
            double strength=(.87+.86*central)*w.wealth;
            for(int side=0;side<4;side++){
                auto axis=side==0?d.e:side==1?d.e.right():side==2?d.e*(-1.):d.e.right()*(-1.);
                double along=side%2?d.z:d.x;
                double from=side%2?d.x:d.z;
                double limit=side%2?width:breadth;
                double high=(limit-from)+(p-d.p).dot(axis.right())-9.;
                if(high<21.)continue;
                double u=from+3.;
                int counter=0;
                for(;u<from+high-13.&&counter<4;counter++){
                    double depth=std::min(r.pick(27.,69.),from+high-u);
                    double baseAlong=-along-r.pick(.1,.45)*from;
                    int role=r.index(3)?(w.use==4?4:w.use==5?5:1):r.index(7);
                    int style=(w.style+(r.index(3)?0:29))%128;
                    if(!counter&&central>.53&&r.index(7)==0)role=7;
                    double run=role==4||role==7?52.:role==1?32.:43.;
                    double factor=strength*(role==7?2.45:role==4?.47:1.04)*(.97-.13*counter);
                    for(double h=baseAlong;h<along+.35*from;){
                        double a=run*r.pick(.51,1.22),b=.5*depth;
                        double z=u+b;
                        auto q=d.world(0,0)+axis*(h+a)+axis.right()*z;
                        auto score=factor*r.pick(.45,1.51);
                        bool taken=occupy(q,axis,a,b,role,style,score);
                        if(!taken&&a>14.){
                            auto moved=q-axis*(a*.56);
                            taken=occupy(moved,axis,.44*a,b,role,style,score);
                            if(taken)a*=.44;
                        }
                        h+=taken?2.*a+r.pick(1.86,5.35):a*.93;
                    }
                    u+=depth+r.pick(5.,11.);
                }
            }
            banks[i].solve(id,d,lots,first.back());
        }
        first.push_back(unsigned(lots.size()));
    }
#else
    ;
#endif
};
inline const Belt& foreshore(int id){
    if(id==2){static const Belt moon(2);return moon;}
    static const Belt port(0);return port;
}
}
}
