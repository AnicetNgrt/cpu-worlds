#pragma once
#include <algorithm>
#include <array>
#include "city-relief.hpp"
#include <cmath>
#include <cstdint>
#include <vector>

// The terminal network is generated in the same tangent chart as the
// moving tether. The layout is independent of camera, resolution and date.
// Half extents and distances are metres. An axis points along local east,
// and street fronts on the +Z side face clockwise from that axis.
namespace peri::metropolis::plan {
constexpr double tau=6.2831853071795864769;
struct Point {
    double x,z;
    Point operator+(Point q)const{return {x+q.x,z+q.z};}
    Point operator-(Point q)const{return {x-q.x,z-q.z};}
    Point operator*(double k)const{return {x*k,z*k};}
    double dot(Point q)const{return x*q.x+z*q.z;}
    double length()const{return std::sqrt(dot(*this));}
    Point right()const{return {-z,x};}
};
inline Point direction(double a){return {std::cos(a),std::sin(a)};}
inline double elevation(Point p){
    double x=std::clamp(p.x*.002+64.,.0,127.999);
    double z=std::clamp(p.z*.002+64.,.0,127.999);
    int i=int(x),j=int(z);x-=i;z-=j;
    auto h=[&](int k){return basinHeights[k][i]*(1.-x)+basinHeights[k][i+1]*x;};
    return h(j)*(1.-z)+h(j+1)*z;
}
struct ReliefCentre {
    Point p;
    double bore,score;
    int use;
};
inline std::vector<ReliefCentre> centres(){
    std::vector<ReliefCentre> sites,picked;
    for(int z=-51;z<=51;z++)for(int x=-51;x<=51;x++){
        Point p{x*500.,z*500.};
        if(p.length()<5440.||p.length()>25500.)continue;
        for(double r:{1500.,2500.,3750.,5000.}){
            double h=elevation(p),avg=0.,m=0.;
            for(int i=0;i<16;i++){
                double g=elevation(p+direction(i*tau/16.)*r)-h;
                m+=g*g;avg+=g;
            }
            avg*=.0625;
            // Seek true basins, and then the shoulders of large uplifts.
            double spread=std::sqrt(std::max(0.,.0625*m-avg*avg));
            double value=(avg>0?avg:-.56*avg)/(68.+spread);
            sites.push_back({p,r,value,avg>0?1:6});
        }
    }
    std::stable_sort(sites.begin(),sites.end(),[](auto& a,auto& b){return a.score>b.score;});
    for(auto s:sites){
        bool far=true;
        for(auto& q:picked)if((s.p-q.p).length()<3490.+.74*(s.bore+q.bore)){far=false;break;}
        if(far)picked.push_back(s);
        if(picked.size()>=17)break;
    }
    return picked;
}
struct Draw {
    uint64_t counter;
    uint64_t next(){
        uint64_t h=(counter+=0x9e3779b97f4a7c15ull);
        h=(h^(h>>30))*0xbf58476d1ce4e5b9ull;
        h=(h^(h>>27))*0x94d049bb133111ebull;
        return h^(h>>31);
    }
    double u(){return (next()>>11)*0x1.p-53;}
    double pick(double a,double b){return a+u()*(b-a);}
    int index(int n){return int((next()>>32)*uint64_t(n)>>32);}
};
struct Ward {
    Point p;
    double angle,influence,wealth;
    int use,line,parent;
    uint32_t style;
};
struct Island {
    Point p,e;
    double x,z;
    int ward;
    uint64_t seed;
    Point world(double a,double b)const{return p+e*a+e.right()*b;}
    double radius(Point v)const{return std::abs(e.dot(v))*x+std::abs(e.right().dot(v))*z;}
    // Symmetric end cuts in local Z, independently sized port/starboard
    // setbacks. This section is shared by the hull, shops, traffic and quays.
    double bow(int sign)const{
        Draw r{seed^uint64_t(sign<0?0xaba993:0x5638ac)};
        return std::min(.60*x,r.pick(.15,.83)*z);
    }
    double turn()const{
        Draw r{seed^0x3e719492ull};
        return std::min(.57*z,r.pick(.24,.67)*x);
    }
    double limit(double b,int side,double inset=0.)const{
        double slope=bow(side)/turn();
        return x-inset-std::max(0.,(std::abs(b)-z+turn())*slope+inset*(std::sqrt(1.+slope*slope)-1.));
    }
    // The upper public slab crosses the line of the retaining wall.
    // Carry the plan's bevel slope through the two end stations
    // instead of trimming twice at their shared corners. Keep the
    // plate, the setback of the parapet and the paving survey together.
    static constexpr double ledge=.82;
    double walkway(double station,int side)const{
        const double turnIn=z-turn()+.26;
        return x+ledge-std::max(0.,std::abs(station)-turnIn)*(bow(side)/turn());
    }
    bool apart(const Island& b,double gap)const{
        auto d=p-b.p;
        if(std::abs(d.x)>965||std::abs(d.z)>965)return true;
        for(auto v:{e,e.right(),b.e,b.e.right()})
            if(std::abs(d.dot(v))>=radius(v)+b.radius(v)+gap)return true;
        return false;
    }
};
struct Plan {
    int id;
    std::vector<Ward> wards;
    std::vector<Island> islands;
    // A site lies along a directed contour. Its asymmetric corners are cut
    // back for ships to round the breakwater or to fit a crater's talus.
    explicit Plan(int body):id(body){
        Draw stream{id?0x4b4d617265393333ull:0x344c6167756e614bull};
        constexpr int N=80;
        auto bucket=[](double x){return std::clamp(int(40+x/900.),1,N-2);};
        std::vector<std::vector<int>> bins(N*N);
        islands.reserve(3200);
        auto site=[&](Point p,Point course,int ward,double a,double b){
            if(p.length()<205.+std::hypot(a,b)||p.length()>30250.)return false;
            Island q{p,course,a,b,ward,stream.next()};
            int j=bucket(p.x),k=bucket(p.z);
            for(int y=std::max(0,k-2);y<=std::min(k+2,N-1);y++)for(int x=std::max(0,j-2);x<=std::min(j+2,N-1);x++)
                for(int s:bins[y*N+x])if(!q.apart(islands[s],id?15.7:20.8))return false;
            bins[k*N+j].push_back(int(islands.size()));
            islands.push_back(q);
            return true;
        };
        // Build an occupied run of quay. Advance with the actual half length
        // of the civil works. Recover clipped turns with a smaller infill site.
        // Steer satellite towns from the tangent at the landing, not the origin.
        auto quay=[&](int line,int parent,double length,double density,int use,auto path){
            int head=-1,ward=-1,prev=parent;
            double begin=0.,next=0.,bay=stream.pick(.73,1.12);
            for(double d=0.;d<length;){
                double a=stream.pick(183.,358.)*std::min(bay,1.);
                double b=stream.pick(126.,227.)*bay;
                Point p=path(d);
                auto tangent=path(d+30.)-path(d-30.);
                double angle=std::atan2(tangent.z,tangent.x);
                if(d>next||ward<0){
                    if(ward>=0)prev=ward;
                    int sector=(d==0||stream.index(3))?use:stream.index(8);
                    if(stream.index(7)==0)sector=3;
                    double fill=density*stream.pick(.74,1.28);
                    double breadth=stream.pick(.72,1.11);
                    wards.push_back({p,angle,breadth,fill,sector,line,prev,uint32_t(stream.index(128))});
                    begin=d;next=d+stream.pick(1110.,2920.);bay=breadth;
                    ward=int(wards.size())-1;
                }
                if(id){
                    double cost=1.e10;Point opt=p;double phi=angle;
                    for(double shift:{-230.,-105.,0.,105.,230.})for(double turn:{-.43,-.21,0.,.21,.43}){
                        Point o=p+direction(angle).right()*shift;
                        auto e=direction(angle+turn);
                        double h=elevation(o),lo=h,hi=h;
                        for(int u:{-1,1})for(int v:{-1,1}){
                            double f=elevation(o+e*(u*a)+e.right()*(v*b));
                            lo=std::min(lo,f);hi=std::max(hi,f);
                        }
                        double score=hi-lo+.042*std::abs(shift)+21.*std::abs(turn);
                        if(score<cost){cost=score;opt=o;phi=angle+turn;}
                    }
                    p=opt;angle=phi;
                }
                auto axis=direction(angle);
                double extra=std::abs(axis.right().dot(path(d+2.*a)-p));
                bool taken=false;
                for(int j=0;j<4;j++){
                    Point s=p;
                    if(j>0)s=s+axis.right()*stream.pick(-63.,63.);
                    if(site(s,axis,ward,a,b)){taken=true;break;}
                    a=std::max(115.,a*.87);
                    b=std::max(86.,b*.91);
                }
                if(taken){
                    if(head<0)head=ward;
                    double berth=id?stream.pick(21.,52.):stream.pick(24.,73.);
                    d+=a+246.+berth+std::min(extra*.4,112.);
                }else d+=stream.pick(96.,169.);
                if(ward==int(wards.size())-1&&!taken&&d-begin<200.){
                    wards.pop_back();ward=-1;
                }
            }
            return head;
        };
        int line=0;
        // Eccentric basins. Nested contours share microtopography, including
        // coves and headlands. Different basins have independent harmonics.
        auto basin=[&](Point centre,double start,double ratio,double yaw,double width,int belts,int use,int parent){
            double phi=stream.pick(-tau,tau);
            int core=parent;
            auto basis=direction(yaw);
            for(int band=0;band<belts;band++){
                double r=width+band*(id?405.:418.);
                double opening=band==0?.86:stream.pick(.39,.94);
                double offset=band?stream.pick(-.27,.27):0.;
                auto path=[&](double d){
                    double a=start+offset+d/r;
                    double fold=std::min(.155,r/15900.);
                    double delta=fold*(.52*std::sin(3*a+phi)+.38*std::sin(5*a-.6*phi)+.1*std::sin(11*a+phi));
                    double s=(1.+delta)*r;
                    return centre+basis*(s*std::cos(a))+basis.right()*(ratio*s*std::sin(a));
                };
                double weight=band?std::max(.52,1.7-.16*band):1.34;
                int role=band<2?use:band%4==1?3:stream.index(8);
                int k=quay(line++,core,tau*opening*r,weight,role,path);
                if(k>=0)core=k;
            }
            return core;
        };
        int root=basin({0,0},id?1.12:-.28,id?.91:.77,id?.43:-.38,670.,id?6:5,id?5:7,-1);
        if(id){
            auto sites=centres();
            // The first excavation lies nearest the cable. Each following
            // settlement extends an existing ridge route. Penalize gradients
            // as well as length. Avoid imposing the same radial connections
            // on two completely different mountain systems.
            std::vector<std::pair<Point,int>> built={{{0.,0.},root}};
            while(!sites.empty()){
                int i=-1,j=-1;
                double best=1.e12;
                for(int s=0;s<int(sites.size());s++)for(int w=0;w<int(built.size());w++){
                    Point p=sites[s].p,q=built[w].first;
                    double cost=(p-q).length()+.91*std::abs(elevation(q)-elevation(p));
                    if(cost<best){best=cost;i=s;j=w;}
                }
                auto site=sites[i];sites.erase(sites.begin()+i);
                const Point p=built[j].first;const auto source=built[j].second;
                Point e=site.p-p;
                double r=e.length();
                e=e*(1./r);
                double bend=0.,budget=1.e9;
                for(double trial:{0.,.06,-.06,.12,-.12,.18,-.18,.25,-.25}){
                    double total=r*trial*trial,prev=elevation(p);
                    for(int step=1;step<=20;step++){
                        double t=step*.05;
                        Point q=p+e*(t*r)+e.right()*(trial*r*std::sin(.5*tau*t));
                        double next=elevation(q);
                        total+=std::abs(next-prev)+.013*(next-prev)*(next-prev);prev=next;
                    }
                    if(total<budget){budget=total;bend=trial;}
                }
                auto path=[&](double d){
                    return p+e*d+e.right()*(bend*r*std::sin(d*.5*tau/r));
                };
                int edge=quay(line++,source,r,1.,site.use==6?6:3,path);
                double first=stream.pick(-tau,tau);
                double ratio=stream.pick(.86,1.);
                double width=site.bore*(site.use==6?.6:.42);
                int belts=std::clamp(int(site.bore*.0015)+2,4,9);
                double yaw=std::atan2(e.z,e.x);
                int centre=basin(site.p,first,ratio,yaw,width,belts,site.use,edge);
                built.push_back({site.p,centre});
            }
        }else{
            // Aster has a narrow outer storm barrier and two sheltered lobes.
            // Inside, reclaimed land grows at the forks of a branching delta.
            auto east=direction(.52),south=east.right();
            for(int side:{-1,1}){
                for(int k=0;k<5;k++){
                    double y=side*(8740.+k*424.);
                    auto barrier=[&](double d){
                        double x=d-22800.;
                        return east*x+south*(y*(.95+.19*std::cos(x*.000211))+
                            830.*std::sin(.00046*x+side*.4)+x*.078);
                    };
                    quay(line++,root,45400.,.81,k==4?4:k==2?1:0,barrier);
                }
            }
            for(int branch:{-1,1}){
                for(int reach=-3;reach<=3;reach++){
                    double taper=(reach==0?28300.:stream.pick(15300.,26700.));
                    double phi=stream.pick(-.47,.47);
                    auto main=[&](double d){
                        double s=reach*(1950.+295.*std::sin(phi+d*.00044));
                        return east*(branch*d)+south*(s+1290.*std::sin(d*.00038+phi)+.064*d*branch);
                    };
                    int edge=quay(line++,root,taper,1.2,reach==0?7:reach%2?1:3,main);
                    for(double d=3200.;d<taper;d+=stream.pick(1670.,3990.)){
                        Point p=main(d);
                        int side=stream.index(2)?-1:1;
                        double curve=stream.pick(.00016,.00043)*side;
                        auto spur=[&](double l){
                            double x=(std::sin(l*curve-.33)+std::sin(.33))/curve;
                            double y=(std::cos(.33)-std::cos(l*curve-.33))/curve;
                            return p+east*(x*.5+side*y*.866)+south*(side*x*.866-y*.5);
                        };
                        double length=stream.pick(1580.,6590.);
                        int family=stream.index(8);
                        quay(line++,edge,length,.84,family,spur);
                    }
                }
            }
            for(int j=0;j<18;j++){
                double a=stream.pick(-.8,.8)+((j&1)?tau*.5:0.);
                double r=stream.pick(10020.,25240.);
                double z=stream.pick(.57,.84);
                auto p=direction(a+.52)*r;
                if(j%3==0)p=south*(j%2?-1.:1.)*r*.77+east*stream.pick(-12300.,14800.);
                int belts=3+stream.index(4);
                basin(p,a,z,a,stream.pick(986.,1920.),belts,j%4==3?5:1,root);
            }
            // Bridge long straits with occupied locks. Derive their placement
            // from the Minimum Spanning Tree of actual settled sites. The
            // service model has one shuttle per direction on a local span.
            // A 9 km uninterrupted link would leave an eight-minute headway.
            const int n=int(islands.size());
            std::vector<int> from(n,-1);
            std::vector<double> cost(n,1.e20);
            cost[0]=0.;
            for(int step=0;step<n;step++){
                int k=-1;double best=1.e30;
                for(int j=0;j<n;j++)if(cost[j]>=0.&&cost[j]<best){best=cost[j];k=j;}
                cost[k]=-1.;
                Point p=islands[k].p;
                for(int j=0;j<n;j++)if(cost[j]>=0.){
                    Point d=islands[j].p-p;
                    if(double q=d.dot(d);q<cost[j]){cost[j]=q;from[j]=k;}
                }
                if(best<1450.*1450.||from[k]<0)continue;
                Point q=islands[from[k]].p,delta=p-q;
                double length=delta.length();
                Point axis=delta*(1./length);
                double bend=stream.pick(-.122,.122)*length;
                int steps=std::max(2,int(length/836.+.5));
                int parent=islands[from[k]].ward;
                for(int j=1;j<steps;j++){
                    double t=double(j)/steps;
                    Point stop=q+delta*t+axis.right()*(bend*std::sin(.5*tau*t));
                    auto turn=axis+axis.right()*(bend*.5*tau/length*std::cos(.5*tau*t));
                    double a=std::atan2(turn.z,turn.x);
                    int ix=int(wards.size());
                    wards.push_back({stop,a,.78,.8,j%3?3:4,line,parent,uint32_t(stream.index(128))});
                    if(site(stop,direction(a),ix,144.,93.))parent=ix;
                    else wards.pop_back();
                }
                line++;
            }
        }
    }
};
}
