#pragma once
#include "parts.hpp"
#include "fields.hpp"
#include "ephemeris.hpp"
#include "city-corridors.hpp"
#include "city-exchange.hpp"
#include "habitat-parcel.hpp"
#include <numeric>

namespace peri::metropolis::conurbation {
using colonies::Pt;
using plan::Point;
using plan::Draw;

// A single address has one terrain datum, a right-handed local chart and
// one public street plan. Broad orbital filtering only integrates its
// leases. It never relocates or invents a district.
struct Location {
    int body;
    Pt up,east,south;
    double radius;
    Location(int id,Pt n):body(id),up(n),radius(1.e6*geo::planets[id][0]){
        east=(std::abs(up.y)<.82?colonies::alongY:colonies::alongX).cp(up).unit();
        south=east.cp(up);
    }
    Pt radial(Point p)const{return (up*radius+east*p.x+south*p.z).unit();}
    struct Survey {double ground,bed,lake;};
    Survey land(Point p)const{
        // Site-only radial sample. Request the static basin and uncut
        // substrate without materializing a local 128 m stream chart at
        // each candidate. Watershed incision only lowers its dry sill.
        Pt q=radial(p)*(radius*1.e-6+.055);
        geo::Frame f;
        f.init(body,q.x,q.y,q.z);
        double h=f.scalarHeight*1.e6;
        return {h,h+f.bedOffset,f.lakeStage};
    }
};

struct Climate : Location {
    uint64_t seed;
    double ground,coast=0.,drainage=0.,relief=0.,rank=0.,trade=0.;
    std::array<double,9> bed{};
    std::array<double,9> regional{};
    Point bearing{};
    static constexpr double reach=2600.;
    Climate(int id,Pt n,uint64_t key,Survey centre):Location(id,n),seed(key),ground(centre.ground){
        double low=1.e6,high=-1.e6,water=0,pressure=0;
        for(int j=-1;j<2;j++)for(int i=-1;i<2;i++){
            int a=3*(j+1)+i+1;
            auto sample=i||j?land({i*reach,j*reach}):centre;
            bed[a]=sample.bed-ground;
            low=std::min(low,bed[a]);high=std::max(high,bed[a]);
            water+=sample.ground-sample.bed>1.;
            pressure+=sample.lake>0.;
        }
        relief=(high-low)/reach;
        if(!id){
            coast=std::min(1.,std::min(water,9.-water)*.66);
            drainage=std::min(1.,pressure*.27);
        }
        Point slope{bed[5]-bed[3],bed[7]-bed[1]};
        Draw rng{seed};
        bearing=slope.length()>2.?slope.right()*(1./slope.length()):plan::direction(rng.u()*plan::tau);
        if(rng.index(2))bearing=bearing*(-1.);
        const auto axis=::ephemeris::table[body].axis.unit();
        double polar=std::abs(n.x*axis.x+n.y*axis.y+n.z*axis.z);
        double supply=id==0?.23+.36*coast+.24*drainage+.26*(1.-polar):
                      id==2?.38+.23*polar+.25*std::min(1.,relief*2.):
                      id==3?.44+.24*std::min(1.,relief)+.23*(1.-polar):
                            .34+.38*polar+.18*std::min(1.,relief);
        rank=std::clamp(supply/(.83+.73*relief)+rng.pick(-.11,.22),.15,1.);
    }
    void hinterland(){
        // Larger centres need a second contour survey beyond their core.
        for(int j=-1;j<2;j++)for(int i=-1;i<2;i++){
            int k=3*(j+1)+i+1;
            regional[k]=i||j?land({i*reach*3.,j*reach*3.}).bed-ground:bed[4];
        }
    }
    Point gradient(Point p,bool regionalSurvey)const{
        // Bilinear reconstruction of the surveyed contour tensor. Near
        // shore use the submerged bed as well as exposed ground so the
        // seaward branch continues to curve around the same headland.
        auto slope=[&](const std::array<double,9>& h,double r){
            double x=std::clamp(p.x/r+1.,0.,1.999999);
            double z=std::clamp(p.z/r+1.,0.,1.999999);
            int i=int(x)+3*int(z);x-=int(x);z-=int(z);
            double a=h[i+1]-h[i],b=h[i+3]-h[i];
            double d=h[i+4]-h[i+1]-b;
            return Point{(a+d*z)/r,(b+d*x)/r};
        };
        auto local=slope(bed,reach);
        if(!regionalSurvey)return local;
        double t=fraction(p.length()/reach-.52);
        return local*(1.-t)+slope(regional,3.*reach)*t;
    }
    yard::Axes chart()const{return {up*((radius+ground)*1.e-6),east,up,south};}
};

struct Block {
    Point p,e;
    double x,z;
    uint64_t seed;
    int parent,port,use,style;
    double value,flow;
    Point local(double u,double v)const{return p+e*u+e.right()*v;}
    Point end(int which)const{
        return std::abs(which)==1?local(which*x,0.):local(0.,which*.5*z);
    }
    double radius(Point v)const{return std::abs(e.dot(v))*x+std::abs(e.right().dot(v))*z;}
    bool apart(const Block& b,double gap=4.)const{
        Point d=p-b.p;
        if(std::abs(d.x)>590.||std::abs(d.z)>590.)return true;
        for(Point v:{e,e.right(),b.e,b.e.right()})
            if(std::abs(d.dot(v))>=radius(v)+b.radius(v)+gap)return true;
        return false;
    }
    // A public passage runs between both rows. A transverse cut connects
    // side feeders. Narrow tenements share party walls and a cornice,
    // cargo plots are deep and detached, interchanges attract vertical
    // mixtures rather than a fixed caste of waterfront towers.
    template<class Take> void parcels(int body,double floor,Take&& emit)const{
        Draw draw{seed^0xe6b0139da330582full};
        double theta=std::atan2(-e.z,e.x);
        double demand=fraction(.63*value+.45*flow);
        for(int side:{-1,1})for(int face:{-1,1}){
            double span=x-14.4;
            int role=draw.u()<(face>0?.66:.43)?use:draw.u()<.43?1:draw.index(7);
            double threshold=.48+.41*((seed>>3)&255)/255.;
            bool anchor=demand>threshold&&face==(seed&2?1:-1)&&side==(seed&1?1:-1);
            if(anchor)role=7;
            bool join=!anchor&&draw.u()<(role==1?.74:.33);
            double beat=role==1?draw.pick(12.,29.):role==0||role==3?draw.pick(26.,50.):draw.pick(34.,81.);
            int count=anchor?1:std::clamp(int(span/beat+.5),1,std::min(int(span/13.),16));
            double cuts[16],sum=0.;
            for(int j=0;j<count;j++)sum+=cuts[j]=draw.pick(.85,1.15);
            double start=6.9;
            double back=(z-14.)*draw.pick(.76,.97);
            int kind=draw.u()<.83?style:(style+1+draw.index(11))&127;
            Parcel left{};bool last=false;
            for(int j=0;j<count;j++){
                double segment=cuts[j]*span/sum;
                double u=face*(start+.5*segment);start+=segment;
                double width=segment-(join?0.:std::min(.2*segment,draw.pick(1.13,4.52)));
                int type=!anchor&&!join&&draw.index(7)==0?draw.index(7):role;
                double depth=join?back:(z-14.)*draw.pick(.64,1.);
                double v=side*(10.3+.5*depth);
                Point world=local(u,v);
                double frontage=1.-std::abs(u)/x;
                double mass=std::sqrt(width*depth),storey=pitch(type);
                double cap=std::min(1210.,mass*(type==7?6.2:2.31));
                static constexpr double height[]={29.,17.,45.,38.,13.,31.,16.,108.};
                double scale=.43+demand*(1.09+frontage)+.16*flow;
                double top=anchor?mass*(1.41+4.41*demand)*draw.pick(.72,1.08):
                    height[type]*scale*draw.pick(.74,1.27);
                double rise=storey*std::max(2.,std::floor(std::min(cap,top)/storey));
                Parcel lot{draw.next(),{world.x,floor,world.z},width,depth,rise,
                           theta+(side>0?.5*plan::tau:0.),type,kind,
                           std::clamp(draw.pick(.36,.63)+demand*.39,.27,.99),4u,0,-side*u};
                lot.world=body;
                if(last){
                    if(join){
                        auto& a=lot.datum>left.datum?left:lot;
                        auto& b=lot.datum>left.datum?lot:left;
                        a.join|=2;b.join|=1;a.east=b.west=float(.78*std::min(a.height,b.height));
                    }
                    emit(left);
                }
                left=lot;last=true;
            }
            if(last)emit(left);
        }
    }
};

// A growing network with finite land. Continue on cheap contours, open a
// new branch where a corridor fills, and stop branches that would tunnel
// through another block or sever its link. A second pass sends the local
// catchments back through the tree. The trunk therefore gains traffic
// and height by connecting to real destinations.
struct Plan {
    std::vector<Block> blocks;
    struct Link {
        int from,to,start,end;
        uint64_t seed;
    };
    std::vector<Link> links;
    static double support(Point a,Point b,Point p){
        auto v=b-a;double t=fraction((p-a).dot(v)/v.dot(v));
        auto d=p-(a+v*t);return d.dot(d);
    }
    static bool crossing(Point a,Point b,Point c,Point d){
        auto edge=[](Point a,Point b,Point p){return (b-a).right().dot(p-a);};
        if(edge(a,b,c)*edge(a,b,d)<0&&edge(c,d,a)*edge(c,d,b)<0)return true;
        return std::min({support(a,b,c),support(a,b,d),support(c,d,a),support(c,d,b)})<16.*16.;
    }
    // Give parallel branches a way to exchange people without sending
    // them back to the root. Both available station throats must face
    // the same gap. Test every span against all parcels and other rails.
    void interchange(){
        int n=int(blocks.size());
        std::vector<unsigned> occupied(n);
        auto flag=[](int side){return 1u<<(2+side);};
        links.reserve(n+n/4);
        for(int j=1;j<n;j++){
            const Block& d=blocks[j];
            links.push_back({d.parent,j,d.port,-1,d.seed^0xb713d292a65cebc5ull});
            occupied[j]|=flag(-1);occupied[d.parent]|=flag(d.port);
        }
        struct Option {double cost;int i,j,a,b;};
        std::vector<Option> options;
        for(int j=1;j<n;j++)for(int i=0;i<j;++i){
            auto& first=blocks[i];auto& second=blocks[j];
            auto v=first.p-second.p;
            if(v.dot(v)>610.*610.||second.parent==i)continue;
            for(int a:{1,-1,2,-2})if(!(occupied[i]&flag(a))){
                auto p=first.end(a),start=p-first.p;
                for(int b:{1,2,-2})if(!(occupied[j]&flag(b))){
                    auto q=second.end(b),end=q-second.p;
                    Point path=q-p;
                    double d=path.dot(path);
                    if(d<22.*22.||d>146.*146.)continue;
                    double x=path.dot(start),z=-path.dot(end);
                    if(x<=0.||z<=0.||x*x<.685*d*start.dot(start)||z*z<.685*d*end.dot(end))continue;
                    options.push_back({d/(.46+first.flow+second.flow),i,j,a,b});
                }
            }
        }
        std::stable_sort(options.begin(),options.end(),[](auto& a,auto& b){return a.cost<b.cost;});
        for(auto& o:options){
            if((occupied[o.i]&flag(o.a))||(occupied[o.j]&flag(o.b)))continue;
            auto p=blocks[o.i].end(o.a),q=blocks[o.j].end(o.b);
            auto clear=[&]{
                for(int k=0;k<n;k++)if(k!=o.i&&k!=o.j){
                    const Block& d=blocks[k];
                    auto v=p-d.p;
                    if(v.dot(v)>435.*435.)continue;
                    if(plan::segmentHits(p,q,{d.p,d.e,d.x,d.z,0,0},7.8))return false;
                }
                for(auto& line:links){
                    auto a=blocks[line.from].end(line.start);
                    auto d=p-a;
                    if(d.dot(d)>350.*350.)continue;
                    if(crossing(p,q,a,blocks[line.to].end(line.end)))return false;
                }
                return true;
            };
            if(!clear())continue;
            occupied[o.i]|=flag(o.a);occupied[o.j]|=flag(o.b);
            auto& a=blocks[o.i];auto& b=blocks[o.j];
            links.push_back({o.i,o.j,o.a,o.b,a.seed^b.seed^0x73b8f5d411218469ull});
            double flow=.27*(.33+.67*(a.flow+b.flow));
            a.flow+=flow*(1.-a.flow);b.flow+=flow*(1.-b.flow);
        }
    }
    IN_TOWN void grow(Climate& site)
#ifdef PART_TOWN
    {
        Draw draw{site.seed^0x694fa93342de2903ull};
        double size=draw.u();
        int count=int(16.+(46.+252.*size*size*size*size)*(.51*site.rank+.49*site.trade));
        // The upper tail forms much larger urban regions. Small and
        // medium ports retain their own catchments and distinct ridges.
        if(size>.955)count+=int(790.*site.rank*std::pow((size-.955)/.045,1.43));
        bool regional=count>127;
        if(regional)site.hinterland();
        blocks.reserve(count);
        double metro=fraction(.28+.39*site.rank+.33*site.trade);
        blocks.push_back({{0,0},site.bearing,draw.pick(141.,189.),draw.pick(70.,102.),
                          draw.next(),-1,0,3,draw.index(128),metro,1.});
        struct Front {int start,port,arm;double bend;};
        std::vector<Front> heads;
        for(int side:{1,-1,2,-2})heads.push_back({0,side,0,draw.pick(-.28,.28)});
        auto intersects=[&](const Block& q,Point a,Point b){
            for(auto& d:blocks){
                Point v=q.p-d.p;
                if(v.dot(v)>710.*710.)continue;
                if(!q.apart(d))return true;
                if(d.parent>=0){
                    Point c=blocks[d.parent].end(d.port),f=d.end(-1);
                    if(crossing(a,b,c,f))return true;
                    plan::Island box{q.p,q.e,q.x,q.z,0,0};
                    if(plan::segmentHits(c,f,box,7.8))return true;
                }
                if(&d!=&blocks[q.parent]){
                    plan::Island box{d.p,d.e,d.x,d.z,0,0};
                    if(plan::segmentHits(a,b,box,7.8))return true;
                }
            }
            return false;
        };
        while(!heads.empty()&&int(blocks.size())<count){
            unsigned next=draw.index(int(heads.size()));
            auto h=heads[next];
            heads[next]=heads.back();heads.pop_back();
            auto& prev=blocks[h.start];
            Point a=prev.end(h.port);
            Point tangent=(a-prev.p)*(1./(std::abs(h.port)==1?prev.x:prev.z));
            double width=draw.pick(89.,174.)*(h.arm<3?1.12:.98);
            double side=draw.pick(47.,91.)*(h.arm<3?1.09:.94);
            double flow=draw.pick(.76,1.19);
            double gap=draw.pick(19.,63.);
            auto gradient=site.gradient(a+tangent*(width+gap),regional);
            double slope=gradient.length();
            Point along=gradient.right()*(1./std::max(.0001,slope));
            if(along.dot(tangent)<0)along=along*(-1.);
            // Resolve the sign ambiguity of a contour using its incoming
            // street. A coast attracts through routes more than a side alley.
            double align=std::min(.56,(.29+.23*site.coast)*slope/(.063+slope));
            double bend=h.bend*.83+draw.pick(-.114,.114)+align*along.dot(tangent.right());
            int use=prev.use,style=prev.style;
            if(h.arm==0||draw.index(5)==0){
                use=draw.index(8);
                if(site.body==0&&site.coast>.1&&draw.u()<.33)use=4;
                if(site.body>=2&&draw.u()<.38)use=site.body==3?6:5;
                style=(style+1+draw.index(34))&127;
            }
            for(int trial=0;trial<5;trial++){
                double turn=std::clamp(bend+(trial?draw.pick(-.65,.65):0.),-.71,.71);
                Point e=tangent*std::cos(turn)+tangent.right()*std::sin(turn);
                double loft=gap+std::abs(std::sin(turn))*side;
                Point b=a+(tangent+e)*(.5*loft);
                auto p=b+e*width;
                if(p.dot(p)>16500.*16500.)break;
                double cost=1.+1.81*std::abs(gradient.dot(e))+.00033*p.length();
                Block candidate{p,e,width,side,draw.next(),h.start,h.port,use,style,
                                fraction(metro*flow/cost),0.};
                if(!intersects(candidate,a,b)){
                    int id=int(blocks.size());blocks.push_back(candidate);
                    if(draw.u()>.049)heads.push_back({id,1,h.arm+1,bend*.58});
                    for(int s:{2,-2})if(draw.u()<(h.arm<3?.24:.42)||heads.size()<3)
                        heads.push_back({id,s,0,draw.pick(-.21,.21)});
                    break;
                }
                width=std::max(72.,width*.88);side=std::max(39.,side*.87);
            }
        }
        for(int j=int(blocks.size())-1;j>=0;--j){
            auto& d=blocks[j];
            double jobs=d.x*d.z*(.6+d.value)/8000.;
            if(d.parent>=0)blocks[d.parent].flow+=.87*(jobs+d.flow);
            d.flow=(d.flow+jobs)/(4.+d.flow+jobs);
        }
        interchange();
    }
#else
    ;
#endif
};
}
