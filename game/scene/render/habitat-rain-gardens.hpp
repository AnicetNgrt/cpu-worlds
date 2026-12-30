#pragma once
#include "habitat-piazza.hpp"
#include "habitat-basin.hpp"

// Upper plots on the reclaimed land. Shore engineering owns the terraces
// and the first ten metres inland. These gardens occupy only the dry gaps
// between addresses, with a continuous service aisle around each basin.
namespace peri::yard::gardens {
using metropolis::piazza::Apron;
using metropolis::plan::Point;
using metropolis::plan::Draw;
using metropolis::land::Belt;
using metropolis::land::Bank;
using metropolis::Parcel;

struct Keep {
    Apron a;
    double gap;
    int bank=-1;
    int deck=-1;

    // The dry deck is cut back for turning ships. The two sides have
    // different slopes. Keep all four oblique faces as well as the axial
    // envelope when assigning the lower public ground beside those cuts.
    template<class Test>
    bool contour(Test test)const{
        if(deck<0)return true;
        const auto& m=metropolis::fabric(0).islands[deck];
        const double turn=m.turn();
        for(int s:{-1,1}){
            double slope=m.bow(s)/turn;
            double offset=m.x+(m.z-turn)*slope;
            double norm=std::sqrt(1.+slope*slope);
            for(double end:{-1.,1.}){
                Point v=m.e*double(s)+m.e.right()*(slope*end);
                if(!test(v,offset,norm))return false;
            }
        }
        return true;
    }
    bool near(const Apron& area,double margin)const{
        if(!area.near(a,gap+margin))return false;
        Point d=area.p-a.p;
        return contour([&](Point v,double offset,double norm){
            return d.dot(v)<offset+area.radius(v)+norm*(gap+margin);
        });
    }
};

// One immutable spatial index covers the terminal, the viaducts, the high
// decks, all lower addresses and the *other* islands' overlapping shelves.
// The broad pages of the shadow and reflection passes see this same index.
struct Catchments {
    static constexpr int side=160;
    const Belt& shelf;
    std::vector<Keep> space;
    std::vector<std::vector<unsigned>> index;
    static int bin(double x){return std::clamp(int(80.+x/420.),0,side-1);}
    template<class Visit>
    static bool bins(const Apron& a,double gap,Visit visit){
        double x=a.radius({1,0})+1.5*gap,z=a.radius({0,1})+1.5*gap;
        int right=bin(a.p.x+x),end=bin(a.p.z+z);
        for(int j=bin(a.p.z-z);j<=end;j++)
            for(int i=bin(a.p.x-x);i<=right;i++)
                if(!visit(j*side+i))return false;
        return true;
    }
    void add(Apron area,double gap,int bank=-1,int deck=-1){
        unsigned i=unsigned(space.size());
        space.push_back({area,gap,bank,deck});
        bins(area,gap,[&](int k){index[k].push_back(i);return true;});
    }
    Catchments(const Belt& belt):shelf(belt),index(side*side){
        const auto& town=metropolis::fabric(0);
        const auto& track=metropolis::plan::routes(0);
        space.reserve(17*town.islands.size());
        add({{0,0},{1,0},211.,211.},7.);
        for(const auto& item:track.spans){
            Point d=item.b.p-item.a.p;
            double l=d.length();
            if(l>.001)add({(item.a.p+item.b.p)*.5,d*(1./l),.5*l+14.2,8.2},3.41);
        }
        for(unsigned n=0;n<town.islands.size();n++){
            const auto& m=town.islands[n];
            add({m.p,m.e,m.x,m.z},6.82,-1,int(n));
            for(int j=track.starts[n];j<track.starts[n+1];j++){
                const auto& p=track.portals[j];
                add({p.p,p.n,town.decks[n].edge+3.1,8.3},2.68);
            }
            if(belt.first[n]>=belt.first[n+1])continue;
            const auto& b=belt.banks[n];
            const auto& q=belt.lots[belt.first[n]];
            Point centre{q.p.x,q.p.z};
            // Each interval is linear. Project a group of intervals
            // conservatively, retaining the recesses of the shoreline.
            for(int j=0;j+1<b.count;){
                double l=b.edge[j].left,r=b.edge[j].right,z=b.edge[j].z;
                do{
                    ++j;
                    l=std::max(l,b.edge[j].left);
                    r=std::max(r,b.edge[j].right);
                }while(j+1<b.count&&b.edge[j].z-z<78.);
                add({centre+m.e*(.5*(r-l))+m.e.right()*(.5*(b.edge[j].z+z)),
                     m.e,.5*(r+l),.5*(b.edge[j].z-z)},3.45,int(n));
            }
        }
    }
    static const Catchments& table(){
        static const Catchments all(metropolis::land::foreshore(0));
        return all;
    }
    bool open(unsigned n,const Apron& area,double gap)const{
        // Every lower address on a different island is already inside
        // its shelf envelope. Walk only the recorded ranges on this
        // bank, without storing a second copy of the whole city map.
        for(unsigned j=shelf.first[n]+1;j<shelf.first[n+1];++j){
            const auto& q=shelf.lots[j];
            double bound=.5*(q.width+q.depth)+area.x+area.z+4.41+gap;
            if(std::abs(q.p.x-area.p.x)>bound||std::abs(q.p.z-area.p.z)>bound)continue;
            if(area.near(Apron::of(q),4.41+gap))return false;
        }
        return bins(area,gap,[&](int k){
            for(unsigned i:index[k]){
                const auto& f=space[i];
                if(f.bank!=int(n)&&f.near(area,gap))return false;
            }
            return true;
        });
    }
    std::vector<Keep> collect(unsigned n,const Apron& area)const{
        std::vector<unsigned> ids;
        bins(area,.1,[&](int k){
            for(unsigned i:index[k]){
                const auto& f=space[i];
                if(f.bank!=int(n)&&f.near(area,.1))ids.push_back(i);
            }
            return true;
        });
        std::sort(ids.begin(),ids.end());
        ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
        std::vector<Keep> result;
        result.reserve(ids.size()+18+shelf.first[n+1]-shelf.first[n]);
        for(unsigned j=shelf.first[n]+1;j<shelf.first[n+1];++j)
            result.push_back({Apron::of(shelf.lots[j]),4.41});
        for(unsigned i:ids)result.push_back(space[i]);
        return result;
    }
};

// Scan along the grade at fixed transverse width. A hull or a rail
// reservation removes exactly one interval, including at a skew crossing.
struct Reach {
    struct Range {double l,r;};
    std::vector<Range> cut;
    std::vector<Keep> uses;
    struct Clip {
        Point v;
        double radius,spread,rate;
        bool place(metropolis::piazza::Survey::Interval& lim,Point d,double depth,double gap)const{
            double t=d.dot(v),r=radius+depth*spread+gap+.023;
            if(std::abs(rate)<1.e-10)return std::abs(t)<r;
            double lo=(r+t)/-rate,hi=(r-t)/rate;
            if(rate<0.)std::swap(lo,hi);
            lim.a=std::max(lim.a,lo);
            lim.b=std::min(lim.b,hi);
            return lim.b>lim.a;
        }
    };
    struct Bound {Point p;double radius,gap;Clip across,along,side;};
    std::vector<Bound> bounds;
    bool row(const Bank& edge,double z,double depth,Range& land){
        double first=z-depth-10.14,last=z+depth+10.14;
        if(first<=edge.edge[0].z||last>=edge.edge[edge.count-1].z)return false;
        // Erode the strip by a square. Both end stations and all knots
        // inside it must support the same dry width on a concave turn.
        int i=1;
        while(edge.edge[i].z<first)++i;
        auto at=[&](double z){
            const auto& l=edge.edge[i-1];
            const auto& r=edge.edge[i];
            double t=(z-l.z)/(r.z-l.z);
            return Range{-(l.terrace[0]*(1.-t)+r.terrace[0]*t-10.14),
                          l.terrace[1]*(1.-t)+r.terrace[1]*t-10.14};
        };
        land=at(first);
        // Each interior station is exactly a knot of the piecewise
        // linear terrace. Only the two partial intervals need division.
        for(;edge.edge[i].z<last;++i){
            land.l=std::max(land.l,-(edge.edge[i].terrace[0]-10.14));
            land.r=std::min(land.r,edge.edge[i].terrace[1]-10.14);
        }
        auto end=at(last);
        land.l=std::max(land.l,end.l);
        land.r=std::min(land.r,end.r);
        return land.r-land.l>8.;
    }
    template<class Emit>
    void openings(Point p,Point e,double depth,Range land,Emit emit){
        cut.clear();
        // A station cannot intersect a reservation on a different
        // cross-section. The search rate on that normal is identically
        // zero. Eliminate those rows before solving the oblique axes.
        const Point normal=e.right();
        const double half=depth*std::abs(normal.dot(normal));
        // All stations in a reach have the same normal. Newly occupied
        // fields are appended, leaving earlier supports unchanged.
        if(bounds.empty())bounds.reserve(uses.capacity());
        while(bounds.size()<uses.size()){
            const auto& item=uses[bounds.size()];
            const auto& q=item.a;
            auto cut=[&](Point v){
                return Clip{v,q.radius(v),std::abs(v.dot(normal)),e.dot(v)};
            };
            bounds.push_back({q.p,q.radius(normal),item.gap,cut(e),cut(q.e),cut(q.e.right())});
        }
        for(unsigned j=0;j<bounds.size();++j){
            const auto& hit=bounds[j];
            Point d=p-hit.p;
            if(std::abs(d.dot(normal))>=hit.radius+half+hit.gap+.023)continue;
            const auto& item=uses[j];
            auto lim=metropolis::piazza::Survey::Interval{land.l,land.r};
            if(!hit.across.place(lim,d,depth,hit.gap))continue;
            bool block=hit.along.place(lim,d,depth,hit.gap)&&hit.side.place(lim,d,depth,hit.gap);
            if(block&&item.contour([&](Point v,double offset,double norm){
                auto r=offset+depth*std::abs(v.dot(e.right()))+(item.gap+.023)*norm;
                return metropolis::piazza::Survey::trim(lim,d.dot(v),e.dot(v),r);
            }))cut.push_back({lim.a,lim.b});
        }
        std::sort(cut.begin(),cut.end(),[](auto a,auto b){return a.l<b.l;});
        double cursor=land.l;
        for(auto q:cut){
            if(q.l>cursor+8.)emit(cursor,q.l);
            cursor=std::max(cursor,q.r);
        }
        if(land.r>cursor+8.)emit(cursor,land.r);
    }
};
struct Grove {
    std::once_flag once;
    struct Field {
        Apron a;
        uint64_t seed;
        float water;
    };
    std::vector<Field> plots;
    void survey(unsigned i,const Bank& edge){
        auto& shelf=metropolis::land::foreshore(0);
        auto& town=metropolis::fabric(0);
        if(shelf.first[i]>=shelf.first[i+1]||edge.count<2)return;
        auto& m=town.islands[i];
        auto& root=shelf.lots[shelf.first[i]];
        auto climate=metropolis::tenancy::Demand::publicRealm(town,i,0,3697,2.*m.x,.57);
        double wet=std::clamp(.243+.413*climate.residents+.327*climate.service+
                   .203*climate.capital+.188*climate.accent(603)-.21*climate.exposed,.18,.98);
        Point anchor{root.p.x,root.p.z};
        Reach river;
        river.uses=Catchments::table().collect(i,Apron::of(root));
        double length=edge.edge[edge.count-1].z-edge.edge[0].z;
        double area=0.;
        for(int k=1;k<edge.count;k++){
            const auto& a=edge.edge[k-1];
            const auto& b=edge.edge[k];
            area+=(a.terrace[0]+a.terrace[1]+b.terrace[0]+b.terrace[1])*.5*(b.z-a.z);
        }
        double gap=std::max(0.,area-4.*m.x*m.z);
        int target=std::clamp(int(1.7+gap*(.57+.56*wet)/16120.),3,14);
        Draw dice{m.seed^0xb4a1fdf97691223bull};
        double run=dice.u();
        // Compare contiguous strips by useful root area before building
        // a garden. If the first random station claims the middle of
        // every opening, most of the soil becomes inaccessible slivers.
        struct Strip {double yield;Apron a;};
        std::vector<Strip> proposals;
        proposals.reserve(72);
        for(unsigned pass=0;pass<3&&int(plots.size())<target;++pass){
            proposals.clear();
            for(unsigned j=0;j<33;++j){
                run+=.618033988749894848;
                if(run>1.)run-=1.;
                double deep=pass==0?dice.pick(17.3,38.4):pass==1?dice.pick(8.7,19.7):dice.pick(3.43,9.3);
                double z=edge.edge[0].z+run*length;
                Reach::Range land;
                if(!river.row(edge,z,deep,land))continue;
                Point base=anchor+m.e.right()*z;
                river.openings(base,m.e,deep,land,[&](double l,double r){
                    double open=r-l;
                    if(open<std::min(17.,1.4*deep))return;
                    double along=deep*dice.pick(2.42,5.97),
                           across=open*dice.pick(.414,.493);
                    double span=std::min(across,std::min(86.,along));
                    double u=dice.pick(l+span+.038,r-span-.038);
                    Apron a{base+m.e*u,m.e,span,deep};
                    if(a.x<a.z){std::swap(a.x,a.z);a.e=a.e.right();}
                    double score=span*deep*dice.pick(.81,1.08);
                    proposals.push_back({score,a});
                });
            }
            std::sort(proposals.begin(),proposals.end(),[](auto& a,auto& b){
                return a.yield>b.yield;
            });
            for(auto& q:proposals){
                Apron a=q.a;
                bool taken=false;
                for(auto& p:plots)if(a.near(p.a,4.27)){taken=true;break;}
                if(taken||!Catchments::table().open(i,a,0.))continue;
                if(dice.index(2))a.e=a.e*(-1.);
                double water=std::clamp(wet+dice.pick(-.19,.176),.13,.97);
                plots.push_back({a,dice.next(),float(water)});
                river.uses.push_back({a,4.27});
                if(int(plots.size())>=target)break;
            }
        }
    }
    static const Grove& at(unsigned i){
        auto& shelf=metropolis::land::foreshore(0);
        static auto all=std::make_unique<Grove[]>(shelf.banks.size());
        auto& self=all[i];
        std::call_once(self.once,[&]{self.survey(i,shelf.banks[i]);});
        return self;
    }
};

inline bool clear(unsigned i,const Apron& a,double gap=0.){
    if(!Catchments::table().open(i,a,gap))return false;
    for(const auto& g:Grove::at(i).plots)
        if(a.near(g.a,gap))return false;
    return true;
}
inline void bank(Kit& out,const Axes& axes,const Parcel&,const Bank& shelf,unsigned i,unsigned level){
    auto& belt=metropolis::land::foreshore(0);
    auto& q=belt.lots[belt.first[i]];
    auto& plan=Grove::at(i);
    for(const auto& f:plan.plots){
        // Use the canonical chart when the atlas rebases q.p to zero.
        Point delta=f.a.p-Point{q.p.x,q.p.z};
        Point e=f.a.e;
        Axes ground{axes.base+Pt{delta.x,shelf.grade,delta.z},
                    {e.x,0,e.z},alongY,{-e.z,0,e.x}};
        Basin{out,ground,f.a.x,f.a.z,9.12,f.seed,level,f.water}.build();
    }
}
}
