#pragma once
// Halls carved into the land's rock. A hollow is empty space with rock all round it, open only at its mouth.
// Line of the EXTRA file (PERI_CIV_EXTRA, eng.py extra=FILE), because the plant side refuses unknown words in the place file:  hollow x y z spin tilt width height depth arch front mat seed
//   x y z        middle of the mouth on its floor: metres east, height as for houses, metres NORTH
//   spin tilt    radians; at spin 0 the hall runs north, at pi/2 east; tilt > 0: the floor climbs inwards
//   width height depth   metres; arch 1: round vault (height is its top, at least width/2), 0: flat ceiling
//   front        metres before the mouth where the land is taken away too, for a cliff that bulges
//   mat          material of the rock (enum Mat), seed: its pattern
// Several hollows that touch or overlap are one space: nave, aisles, doorway, stair shaft.
// Limits today: the eye must be outside (the renderer's own land still closes the hall from within); a hollow has straight walls.
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <string>
#include <vector>
namespace civcity {
struct Hollow {
    civ::P at,ax[3];double half,tall,deep,front;bool arch;int mat;unsigned key;
    Hollow(const double* v):at{v[0],v[1],v[2]},half(v[5]/2),tall(v[6]),deep(v[7]),front(v[9]),arch(v[8]>.5),mat(int(v[10])),key(unsigned(v[11])*2654435761u|1u){
        const double c=std::cos(v[3]),s=std::sin(v[3]),k=std::cos(v[4]),r=std::sin(v[4]);ax[0]={c,0,-s};ax[2]={s*k,r,c*k};ax[1]=ax[2].cross(ax[0]);
    }
    civ::P turn(civ::P q)const{return {q.dot(ax[0]),q.dot(ax[1]),q.dot(ax[2])};}
    civ::P into(civ::P q)const{return turn(q-at);}
    civ::P back(civ::P q)const{return ax[0]*q.x+ax[1]*q.y+ax[2]*q.z;}
    double spring()const{return tall-half;}
    void box(civ::P& lo,civ::P& hi)const{lo={-half,0,0};hi={half,tall,deep};}      // in the hollow's own axes: all rock a ray can meet lies on or in it
    bool section(double x,double y,double e)const{return std::abs(x)<=half+e&&y>=-e&&y<=tall+e&&(!arch||y<=spring()||std::hypot(x,y-spring())<=half+e);}
    bool holds(civ::P q,double low,double e)const{return q.z>=low-e&&q.z<=deep+e&&section(q.x,q.y,e);}
    // Where a ray from inside leaves (o, d in the hollow's axes), the normal into the space, and whether that is the mouth.
    double leave(civ::P o,civ::P d,double low,civ::P& n,bool& mouth)const{
        double t=1e30;mouth=false;const auto side=[&](double room,double speed,civ::P m,bool open){if(speed>1e-12)if(const double q=std::max(0.,room/speed);q<t){t=q;n=m;mouth=open;}};
        side(half-o.x,d.x,{-1,0,0},false);side(half+o.x,-d.x,{1,0,0},false);side(tall-o.y,d.y,{0,-1,0},false);side(o.y,-d.y,{0,1,0},false);side(deep-o.z,d.z,{0,0,-1},false);side(o.z-low,-d.z,{0,0,1},true);
        if(arch){
            const double y=o.y-spring();
            if(y+d.y*t>0&&std::hypot(o.x+d.x*t,y+d.y*t)>half){             // it meets the vault first
                const double A=d.x*d.x+d.y*d.y,B=o.x*d.x+y*d.y,C=o.x*o.x+y*y-half*half,D=B*B-A*C;
                if(A>1e-18&&D>=0){t=std::max(0.,(-B+std::sqrt(D))/A);n=civ::P{-(o.x+d.x*t),-(y+d.y*t),0}.unit();mouth=false;}
            }
        }
        return t;
    }
};
struct Hollows {
    std::vector<Hollow> all;
    bool empty()const{return all.empty();}
    // Search tree over the halls' boxes, the space before the mouth included. It only leaves out halls that cannot matter, so every answer is the one of the plain walk through `all`.
    // plant() once, when `all` is complete and before threads ask. Without it, or if halls were added since, everything still works by the plain walk, and the log says so once.
    struct Node {civ::P lo,hi;int at,count;};                         // count 0: children at, at+1; else halls order[at] ...
    std::vector<Node> node;std::vector<int> order;size_t counted=0;
    static constexpr size_t FEW=20;                                   // up to so many halls the plain walk is the faster way: no tree then
    static constexpr double SPARE=1e-3;                               // metres round each box: far more than the edges of holds() and all rounding
    void plant(size_t few=FEW){
        node.clear();order.clear();counted=all.size();if(all.size()<=few)return;std::vector<civ::P> lo,hi;
        for(const Hollow& q:all){
            const civ::P h{q.half,q.tall/2,(q.deep+q.front)/2},m=q.at+q.back({0,q.tall/2,(q.deep-q.front)/2}),*x=q.ax;
            const civ::P r{std::abs(x[0].x)*h.x+std::abs(x[1].x)*h.y+std::abs(x[2].x)*h.z+SPARE,std::abs(x[0].y)*h.x+std::abs(x[1].y)*h.y+std::abs(x[2].y)*h.z+SPARE,std::abs(x[0].z)*h.x+std::abs(x[1].z)*h.y+std::abs(x[2].z)*h.z+SPARE};
            order.push_back(int(order.size()));lo.push_back(m-r);hi.push_back(m+r);
        }
        const auto least=[](civ::P a,civ::P b){return civ::P{std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};};const auto most=[](civ::P a,civ::P b){return civ::P{std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};};
        node.push_back({{},{},0,int(all.size())});
        for(size_t i=0;i<node.size();++i){                            // node grows while we walk
            const int from=node[i].at,n=node[i].count;civ::P a=lo[size_t(order[size_t(from)])],b=hi[size_t(order[size_t(from)])],u=a+b,v=u;
            for(int k=from;k<from+n;++k){const size_t j=size_t(order[size_t(k)]);a=least(a,lo[j]);b=most(b,hi[j]);u=least(u,lo[j]+hi[j]);v=most(v,lo[j]+hi[j]);}
            node[i].lo=a;node[i].hi=b;if(n<=2)continue;
            const civ::P w=v-u;const int way=w.x>=w.y&&w.x>=w.z?0:w.y>=w.z?1:2;const auto mid=[&](int k){const civ::P c=lo[size_t(k)]+hi[size_t(k)];return way==0?c.x:way==1?c.y:c.z;};
            std::sort(order.begin()+from,order.begin()+from+n,[&](int p,int q){const double x=mid(p),y=mid(q);return x<y||(x==y&&p<q);});
            const int half=n/2,next=int(node.size());node[i].at=next;node[i].count=0;node.push_back({{},{},from,half});node.push_back({{},{},from+half,n-half});
        }
    }
    bool planted()const{
        if(counted==all.size())return !node.empty();
        static std::atomic<bool> said{false};if(!said.load(std::memory_order_relaxed)&&!said.exchange(true))std::fprintf(stderr,"PERI_CIV: WARNING, no search tree for %zu halls: hollows.plant() is missing after the last one. Right pictures, but slow\n",all.size());
        return false;
    }
    // use(number) for every hall whose box holds p, in any order, until it says true.
    template<class Use> bool round(civ::P p,Use use)const{
        if(!planted()){for(size_t i=0;i<all.size();++i)if(use(int(i)))return true;return false;}
        int wait[64],n=0;wait[n++]=0;
        while(n){const Node& e=node[size_t(wait[--n])];if(p.x<e.lo.x||p.x>e.hi.x||p.y<e.lo.y||p.y>e.hi.y||p.z<e.lo.z||p.z>e.hi.z)continue;if(!e.count){wait[n++]=e.at+1;wait[n++]=e.at;continue;}for(int k=e.at;k<e.at+e.count;++k)if(use(order[size_t(k)]))return true;}
        return false;
    }
    // Nearest mouth the ray goes in through after `from` and before `first`; first becomes its distance.
    bool enters(civ::P o,civ::P d,double from,double& first)const{
        bool any=false;const auto ask=[&](const Hollow& q){const civ::P a=q.into(o),b=q.turn(d);if(b.z<=1e-12)return;const double s=-a.z/b.z;if(s>from&&s<first&&q.section(a.x+b.x*s,a.y+b.y*s,0)){first=s;any=true;}};
        if(!planted()){for(const Hollow& q:all)ask(q);return any;}
        const double O[3]={o.x,o.y,o.z},D[3]={d.x,d.y,d.z};double I[3];bool flat[3];for(int i=0;i<3;++i){flat[i]=std::abs(D[i])<1e-30;I[i]=flat[i]?0:1/D[i];}
        const auto reach=[&](const Node& e){                          // where the ray comes into the box, 1e300 if it misses it
            const double L[3]={e.lo.x,e.lo.y,e.lo.z},H[3]={e.hi.x,e.hi.y,e.hi.z};double a=from,b=first;
            for(int i=0;i<3;++i){if(flat[i]){if(O[i]<L[i]||O[i]>H[i])return 1e300;continue;}double u=(L[i]-O[i])*I[i],v=(H[i]-O[i])*I[i];if(u>v)std::swap(u,v);if(u>a)a=u;if(v<b)b=v;}
            return a<=b?a:1e300;};
        struct Later {int i;double t;} wait[64];int n=0;if(const double t=reach(node[0]);t<1e300)wait[n++]={0,t};
        while(n){
            const Later w=wait[--n];if(w.t>first)continue;const Node& e=node[size_t(w.i)];if(e.count){for(int k=e.at;k<e.at+e.count;++k)ask(all[size_t(order[size_t(k)])]);continue;}
            const double p=reach(node[size_t(e.at)]),q=reach(node[size_t(e.at+1)]);const Later x{e.at,p},y{e.at+1,q};const bool turn=p<q;const Later& far_=turn?y:x;const Later& near_=turn?x:y;if(far_.t<1e300)wait[n++]=far_;if(near_.t<1e300)wait[n++]=near_;
        }
        return any;
    }
    const Hollow* at(civ::P p)const{int best=int(all.size());round(p,[&](int i){const Hollow& q=all[size_t(i)];if(i<best&&q.holds(q.into(p),-q.front,0))best=i;return false;});return best<int(all.size())?&all[size_t(best)]:nullptr;}      // the first in the list; with the space before the mouth
    // Metres from a point in a hall to the open air; an aisle whose own mouth lies in another hall counts from that one's mouth. 0 outside.
    double depth(civ::P p)const{double far=0;for(const Hollow& q:all){const civ::P e=q.into(p);if(!q.holds(e,0,.1))continue;double more=0;for(const Hollow& o:all)if(&o!=&q&&o.holds(o.into(q.at),0,.1))more=std::max(more,o.into(q.at).z);far=std::max(far,e.z+more);}return far;}
    // First rock a ray meets inside our halls. land: the ray starts where the engine's land is cut away; otherwise it starts anywhere and may enter through a mouth.
    bool rock(civ::P o,civ::P d,double from,civ::Found& h,bool land=false)const{
        double t=from;const auto low=[&](const Hollow& q){return land?-q.front:0.;};
        const civ::P start=o+d*t;if(!round(start,[&](int i){const Hollow& q=all[size_t(i)];return q.holds(q.into(start),low(q),1e-7);})){
            if(land)return false;double first=h.t;if(!enters(o,d,from,first))return false;t=first;
        }
        const bool tree=planted();const Hollow* last=nullptr;civ::P n;bool mouth=false;
        for(int step=0;step<64&&t<h.t;++step){                             // from space to space, until no other one goes on
            double best=t+1e-6;const Hollow* next=nullptr;civ::P m;bool open=false;
            const civ::P here=o+d*t;int near[64],n_=0;bool full=!tree;       // all halls that hold this point, in the order of the list: equal walls are decided by it
            if(tree)round(here,[&](int i){const Hollow& q=all[size_t(i)];if(!q.holds(q.into(here),low(q),1e-6))return false;if(n_==64)return full=true;int k=n_++;for(;k&&near[k-1]>i;--k)near[k]=near[k-1];near[k]=i;return false;});
            for(int k_=0,end=full?int(all.size()):n_;k_<end;++k_){
                const Hollow& q=all[size_t(full?k_:near[k_])];const civ::P a=q.into(here),b=q.turn(d);if(!q.holds(a,low(q),1e-6))continue;civ::P k;bool g;const double s=t+q.leave(a,b,low(q),k,g);if(s>best||(!next&&!last&&s>=t)){best=std::max(best,s);next=&q;m=k;open=g;}
            }
            if(!next)break;last=next;n=m;mouth=open;t=best;
        }
        if(!last||mouth||t>=h.t)return false;
        h=civ::Found{};h.t=t;h.n=last->back(n);h.ln=n;h.mat=last->mat;h.key=last->key;h.owner=last->key;h.hit=true;h.local=last->into(o+d*t);for(int i=0;i<3;++i)h.ax[i]=last->ax[i];return true;
    }
};
}
