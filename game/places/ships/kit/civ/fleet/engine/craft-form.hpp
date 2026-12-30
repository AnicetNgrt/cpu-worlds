#pragma once
// A freight craft as a civcity::Form (civ/engine/render/civ-form.hpp). Origin: pad level under the middle, z to the bow.
// Wants a `form craft-<people> x y z spin seed` line in place.txt; forms/civ-forms.hpp shows how it is made known.
//   PERI_CIV_CRAFTS   folder with <people>-<seed>.craft, usual fleet/craft
// The pane in front of a hit is handed over where FormHit has the fields for it; colour and glow behind it are dimmed here.
#include <array>
#include <map>
#include "civ-form.hpp"
#include "craft.hpp"
#include <cstdlib>
#include <map>
#include <mutex>
#include <thread>
#include <algorithm>
#include <unordered_map>
#include <vector>
namespace craft {
template<class H> auto glass(H& h,const Seen& s,int)->decltype(h.pane,void()){h.pane=s.pane;h.paneT=s.paneT;h.paneN=s.paneN;}
template<class H> void glass(H&,const Seen&,long){}
// STAND-IN until the shared lamp light is there: the strip lamps in the hold and cabin light the craft itself, nothing outside.
// Direct light only, shadow rays through the real parts, so the channel, its caps and the load cut it off.
// Soft edges: along each line of light the ends of its visible stretches are searched for, so the light fades as the stretch shrinks.
struct Tube {P a,b,tint;double r;int piece;P open,side;double wide=0;};      // open: way out of the channel, side: across it, wide: its width; 0 without a channel
constexpr double Back=.5;                                         // share of the light thrown into the channel that comes out again
constexpr double Lumen=1450,Unit=80;                             // light of a strip per metre of tube; candela per square metre of brightness 1 (night light agent)
struct Standing final:civcity::Form {
    Craft c;std::vector<Tube> tubes;
    static double candela(const Tube& q){return Lumen*(q.b-q.a).size()/(M_PI*M_PI);}      // square to an evenly bright tube
    // Light of one line from A to B on a surface at o; per: candela per metre square to it. lip: an evenly bright opening facing `open`.
    double line(P o,P n,P A,P B,double per,double stop,bool lip,P open,int& seen)const{
        const P along=B-A;const double L=along.size();const P axis=along*(1/L);
        const auto free=[&](double k){const P to=A+along*k-o;const double l=to.size();if(l<stop+.004)return true;const P d=to*(1/l);return d.dot(n)>0&&!(lip&&d.dot(open)>=0)&&!c.blocked(o,d,1e-4,l-stop)&&!civcity::guestBlocks(o,d,1e-4,l-stop);};
        const auto gives=[&](double k){const P to=A+along*k-o;const double l=to.size();if(l<.004)return 0.;const P d=to*(1/l);const double e=d.dot(axis);return std::max(0.,d.dot(n))*(lip?std::max(0.,-d.dot(open)):std::sqrt(std::max(0.,1-e*e)))/std::max(.01,l*l);};
        constexpr int N=5;const double at[N]={.01,.25,.5,.75,.99};bool ok[N];seen=0;for(int i=0;i<N;++i)seen+=ok[i]=free(at[i]);if(!seen)return 0;
        double sum=0;const auto add=[&](double a,double b){const double m=(a+b)/2,h=(b-a)*.288675;sum+=(b-a)*.5*(gives(m-h)+gives(m+h));};
        for(int i=0;i+1<N;++i){const double a=i?at[i]:0,b=i+2<N?at[i+1]:1;if(ok[i]&&ok[i+1]){add(a,b);continue;}if(!ok[i]&&!ok[i+1])continue;
            double lit=ok[i]?at[i]:at[i+1],dark=ok[i]?at[i+1]:at[i];for(int j=0;j<5;++j){const double m=(lit+dark)/2;(free(m)?lit:dark)=m;}const double edge=(lit+dark)/2;if(ok[i])add(a,edge);else add(edge,b);}
        return sum*per*L;
    }
    P lit(P x,P n)const{                                          // light on a surface, as brightness of a white one
        P sum{0,0,0};const P o=x+n*.004;
        for(const Tube& q:tubes){
            if(!dayPiece.empty()&&!civcity::lens.dark&&dayPiece[size_t(q.piece)])continue;      // a tube that is off lights nothing
            const P mid=(q.a+q.b)*.5-x;const double L=(q.b-q.a).size(),far=mid.size();if(far>4)continue;
            if(std::max({(q.a-o).dot(n),(q.b-o).dot(n)})<-q.wide)continue;const double near=std::max(.1,far-L/2);if(2*candela(q)/(near*near)<.5)continue;
            int seen=0;double lux=line(o,n,q.a,q.b,candela(q)/L,q.r+.002,false,{},seen);
            if(q.wide>0){const double per=Lumen*.5*Back/M_PI/2;const P lip=q.open*.0135;for(double w:{-.36,.36}){const P off=lip+q.side*(q.wide*w);int k=0;lux+=line(o,n,q.a+off,q.b+off,per,.002,true,q.open,k);}}
            sum=sum+q.tint*(lux/M_PI/Unit);
        }
        return sum;
    }
    // Light of the giant's own lamps (`flood`) on a point. Floodlights stand in groups by place: every lamp counts, the six strongest groups get a shadow ray each to
    // their strongest lamp, the others take over how open those six are. Of the small round lamps the two strongest get a ray. No chance anywhere, so no grain. Fades to nothing at `reach`.
    double cell=0;std::unordered_map<long long,std::vector<int>> cells;std::vector<int> every;
    static long long key(double x,double y,double z){return ((long long)(x)+1048576)*4398046511104LL+((long long)(y)+1048576)*2097152LL+((long long)(z)+1048576);}
    void sortFloods(){
        for(size_t i=0;i<c.floods.size();++i)every.push_back(int(i));static const bool on=[]{const char* q=std::getenv("PERI_CIV_FLOODGRID");return !q||std::atoi(q);}();if(!on||every.empty())return;
        std::vector<double> r;for(const Flood& f:c.floods)r.push_back(f.reach);std::nth_element(r.begin(),r.begin()+r.size()/2,r.end());double e=std::clamp(r[r.size()/2],16.,512.);
        const auto count=[&](double e){double n=0;for(const Flood& f:c.floods)n+=std::pow(2*f.reach/e+1,3);return n;};while(count(e)>3e6)e*=1.25;cell=e;
        for(size_t i=0;i<c.floods.size();++i){const Flood& f=c.floods[i];const P a=(f.at-P{f.reach,f.reach,f.reach})*(1/e),b=(f.at+P{f.reach,f.reach,f.reach})*(1/e);
            for(double x=std::floor(a.x);x<=b.x;++x)for(double y=std::floor(a.y);y<=b.y;++y)for(double z=std::floor(a.z);z<=b.z;++z){const P q{f.at.x-std::clamp(f.at.x,x*e,(x+1)*e),f.at.y-std::clamp(f.at.y,y*e,(y+1)*e),f.at.z-std::clamp(f.at.z,z*e,(z+1)*e)};if(q.dot(q)<=f.reach*f.reach*(1+1e-9))cells[key(x,y,z)].push_back(int(i));}}
        size_t n=0,most=0;for(const auto& q:cells)n+=q.second.size(),most=std::max(most,q.second.size());std::fprintf(stderr,"PERI_CIV flood grid: %zu lamps, cells of %.0f m, %zu in use, %zu entries, most in one %zu\n",c.floods.size(),e,cells.size(),n,most);}
    const std::vector<int>& reaching(P x)const{static const std::vector<int> none;if(!(cell>0))return every;const auto q=cells.find(key(std::floor(x.x/cell),std::floor(x.y/cell),std::floor(x.z/cell)));return q==cells.end()?none:q->second;}
    static bool restOn(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_LAMPREST");return q&&std::atoi(q)>0;}();return on;}
    P flood(P x,P n,double px)const{
        const std::vector<int>& list=reaching(x);if(list.empty())return {0,0,0};
        struct Best {double w=0,top=0;int i=-1;P l{0,0,0};} g[40],most[2],room[5];P rest{0,0,0},inRoom{0,0,0};const int many=std::min(c.groups,40);
        for(const int i:list){const Flood& f=c.floods[size_t(i)];const P to=f.at-x;const double d2=to.dot(to);if(d2>f.reach*f.reach)continue;if(!dayFlood.empty()&&!civcity::lens.dark&&dayFlood[size_t(i)])continue;const double d=std::sqrt(d2),a=to.dot(n)/d;if(a<=0)continue;const double b=f.flat?-to.dot(f.aim)/d:1;if(b<=0)continue;
            const double q=d/f.reach,w=a*b*(1-q*q)*(1-q*q)/(d2+.3*f.size*f.size),e=w*std::max({f.power.x,f.power.y,f.power.z});
            if(f.group>=0&&f.group<many){Best& t=g[f.group];t.w+=e;t.l=t.l+f.power*w;if(e>t.top)t.top=e,t.i=int(i);}
            else if(!f.flat&&(f.reach<64||restOn())){if(restOn())inRoom=inRoom+f.power*w;Best me{e,e,int(i),f.power*w};for(Best& t:room)if(me.w>t.w)std::swap(me,t);}
            else{Best me{e,e,int(i),f.power*w};for(Best& t:most)if(me.w>t.w)std::swap(me,t);if(me.i>=0)rest=rest+me.l;}}
        const P from=x+n*(.02+px);const auto open=[&](const Best& t){const Flood& f=c.floods[size_t(t.i)];const P to=f.at+f.aim*(f.flat?std::abs(f.h.dot(f.aim))+.05:0)-from;const double l=to.size(),stop=l-(f.flat?0:f.size*1.01);return stop<=0||(!c.blocked(from,to*(1/l),1e-3,stop,-1)&&!civcity::guestBlocks(from,to*(1/l),1e-3,stop));};
        P sum{0,0,0};double all=0,free=0;for(int k=0;k<6;++k){Best* t=nullptr;for(int i=0;i<many;++i)if(g[i].i>=0&&(!t||g[i].w>t->w))t=&g[i];if(!t||t->w<2e-4)break;all+=t->w;if(open(*t))free+=t->w,sum=sum+t->l;t->i=-1;}
        const double share=all>0?free/all:0;for(int i=0;i<many;++i)if(g[i].i>=0)sum=sum+g[i].l*share;
        all=free=0;for(const Best& t:most)if(t.w>2e-4){all+=t.w;if(open(t))free+=t.w,sum=sum+t.l;}
        if(!restOn()){for(int k=0;k<4;++k){const Best& t=room[k];const double own=t.w-room[4].w;if(t.i>=0&&own>2e-4&&open(t))sum=sum+t.l*(own/t.w);}}
        else{double asked=0,seen=0;P left=inRoom;for(int k=0;k<4;++k){const Best& t=room[k];if(t.i<0||!(t.w>2e-4))continue;const double own=t.w-room[4].w,part=std::max(0.,own/t.w);const bool sees=open(t);asked+=t.w;if(sees)seen+=t.w,sum=sum+t.l*part;left=left-t.l*part;}      // lamprest-patch.py
            if(asked>0)sum=sum+left*(seen/asked);}
        return sum+rest*(all>0?free/all:0);}
    // Lamps of a giant from far away, see far-patch.py. Bunches keep the search short.
    struct Bunch {P c;double r;std::vector<int> i;};std::vector<Bunch> bunches;
    static bool farOn(){static const bool on=[]{const char* q=std::getenv("PERI_CIV_FARLOOK");return q&&std::atoi(q)>0;}();return on;}
    static double farShare(double foot){const double q=std::clamp((foot-60)/80,0.,1.);return q*q*(3-2*q);}
    void bunch(){static const bool points=[]{const char* q=std::getenv("PERI_CIV_POINTS");const char* e=std::getenv("PERI_CIV_POINTVIEW");return q&&std::atoi(q)>0&&!(e&&*e&&std::atoi(e)<=0);}();if(!farOn()||points)return;std::map<long long,std::vector<int>> by;for(size_t i=0;i<c.floods.size();++i){const P a=c.floods[i].at*(1/4000.);by[key(std::floor(a.x),std::floor(a.y),std::floor(a.z))].push_back(int(i));}
        for(auto& q:by){P m{0,0,0};for(int i:q.second)m=m+c.floods[size_t(i)].at;m=m*(1./double(q.second.size()));double r=0;for(int i:q.second)r=std::max(r,(c.floods[size_t(i)].at-m).size());bunches.push_back({m,r,std::move(q.second)});}}
    P beacons(P o,P d,double far,double pixel,double& where)const{
        P sum{0,0,0};static const double gain=[]{const char* q=std::getenv("PERI_CIV_LAMPFAR");return q?std::atof(q):1.;}();
        struct Known {const void* who=nullptr;P o{0,0,0};std::vector<signed char> free;};static thread_local Known known;      // whether the hull stands before a lamp: the same for every pixel of a picture
        for(const Bunch& g:bunches){
            const P m=g.c-o;const double a=m.dot(d),wide=g.r+2.5*pixel*std::max(0.,a+g.r);if(a+g.r<=0||m.dot(m)-a*a>wide*wide||pixel*(a+g.r)<=60)continue;
            for(const int i:g.i){
                const Flood& f=c.floods[size_t(i)];const P to=f.at-o;const double t=to.dot(d),w=pixel*t;if(t<=0||w<=60||far<t-1000-2*w)continue;const double r2=std::max(0.,to.dot(to)-t*t)/(w*w);if(r2>6.25)continue;
                const P back=to*(-1/to.size());const double turned=f.flat?f.aim.dot(back):1;if(turned<=0)continue;
                if(known.who!=this||known.o.x!=o.x||known.o.y!=o.y||known.o.z!=o.z){known.who=this;known.o=o;known.free.assign(c.floods.size(),-1);}
                signed char& free=known.free[size_t(i)];if(free<0)free=!c.blocked(f.at+(f.flat?f.aim*(std::abs(f.h.dot(f.aim))+.05):back*(f.size*1.01)),back,1e-3,std::min(to.size(),2*(hi-lo).size()),-1);if(!free)continue;
                sum=sum+f.power*(turned*farShare(w)*gain*M_PI/(w*w)*std::exp(-r2/.72)/2.262);where=std::min(where,t);}      // candela over the pixel's area; a spot .6 pixels wide, so it glides from pixel to pixel
        }
        return sum;}
    // Far windows (civ-points): wall cells of the house fronts, and their lit openings by the same rule as in look().
    struct Cell_ {int piece;signed char axis,sign;float x,y,w,h;};std::vector<Cell_> cells_;
    static lit_opening::Front frontOf(const Piece& q,int axis,int sign,double hour,bool dark,bool all=false){const double h[3]={q.h.x,q.h.y,q.h.z};return {2*h[2-axis],2*h[1],lit_opening::mixed(std::uint64_t(q.front)*64+axis*2+(sign>0)),hour,dark,all};}
    void findCells(){const char* s=std::getenv("PERI_CIV_WINPOINTS");if(!s||std::atoi(s)<=0)return;for(size_t i=0;i<c.piece.size();++i){const Piece& q=c.piece[i];if(!(q.front>=0&&q.shape==RoundBox)||q.f.y.y<.999)continue;const double h[3]={q.h.x,q.h.y,q.h.z};
        for(int a:{0,2})for(int sg:{-1,1}){const double W=2*h[2-a],H=2*h[1];if(!(W>5&&H>5)&&!bayFront(h[a],W/2,H/2))continue;const double nx=std::max(1.,std::round(W/48)),ny=std::max(1.,std::round(H/48));for(double x=0;x<nx;++x)for(double y=0;y<ny;++y)cells_.push_back({int(i),(signed char)a,(signed char)sg,float(x*W/nx),float(y*H/ny),float(W/nx),float(H/ny)});}}
        std::fprintf(stderr,"PERI_CIV: %zu wall cells with windows\n",cells_.size());if(!cells_.empty())bright();}
    static P atOf(const Piece& p,int axis,int sign,double x,double y){const double h[3]={p.h.x,p.h.y,p.h.z};double l[3];l[2-axis]=x-h[2-axis];l[1]=y-h[1];l[axis]=sign*h[axis];return p.f.b+p.f.out(P{l[0],l[1],l[2]});}
    void walls(std::vector<civcity::FormWall>& to)const override{for(size_t i=0;i<cells_.size();++i){const Cell_& w=cells_[i];const Piece& p=c.piece[size_t(w.piece)];civcity::FormWall f;f.at=atOf(p,w.axis,w.sign,w.x+w.w/2,w.y+w.h/2);f.out=p.f.out(w.axis==0?P{double(w.sign),0,0}:P{0,0,double(w.sign)});f.across=p.f.out(w.axis==0?P{0,0,1}:P{1,0,0});f.half[0]=w.w/2;f.half[1]=w.h/2;f.id=int(i);to.push_back(f);}}
    // How bright an opening is, seen along a slope, against lumen * glass / wall of its room: means over many rooms of the same sort, by what look() really shows. Sorts: window 0-2 and loggia 3-5 by cloth, stairs 6.
    static constexpr int Nodes=17,Sorts=7,Sample=200;static std::vector<std::array<float,3>>& table(){static std::vector<std::array<float,3>> t(size_t(Nodes*Nodes*Sorts));return t;}
    static double slope(int i){const double u=.85*(2.*i/(Nodes-1)-1);return u/(1-std::abs(u));}
    static int sortOf(const lit_opening::Place& p,const lit_opening::Cell& r){return p.kind==lit_opening::Stairs?6:(p.kind==lit_opening::Loggia?3:0)+r.cloth;}
    static double nominal(const lit_opening::Cell& r){return r.lumen*(r.u1-r.u0)*(r.v1-r.v0)/(r.w*r.h);}      // times 1/m2 of its cell; the cell's area falls out
    void bright()const{static std::once_flag one;std::call_once(one,[&]{std::vector<std::pair<lit_opening::Front,std::array<double,2>>> room[Sorts];
            for(std::uint64_t s=1;s<20000;++s){const lit_opening::Front f{60,30,lit_opening::mixed(s*977),21,true,true};for(int k=0;k<12;++k){const double x=60*lit_opening::part(s,60+k),y=30*lit_opening::part(s,80+k);const auto p=lit_opening::place(f,x,y);if(p.kind!=lit_opening::Window&&p.kind!=lit_opening::Loggia&&p.kind!=lit_opening::Stairs)continue;auto& to=room[sortOf(p,lit_opening::behind(f,p))];if(to.size()<size_t(Sample))to.push_back({f,{x-p.x,y-p.y}});}}
            std::atomic<int> next{0};std::vector<std::thread> crew;for(unsigned t=0;t<std::max(1u,std::thread::hardware_concurrency());++t)crew.emplace_back([&]{for(int i;(i=next++)<Nodes*Nodes*Sorts;){const int sort=i/(Nodes*Nodes),a=i%Nodes,b=i/Nodes%Nodes;const P d=P{slope(a),slope(b),1}.unit();P sum{0,0,0};double all=0;
                for(const auto& [f,at]:room[sort]){const auto p=lit_opening::place(f,at[0]+1e-3,at[1]+1e-3);const auto r=lit_opening::behind(f,p);const P w=lit_opening::tint<P>(r.tone);const auto h=lit_opening::seeOne(f,at[0]+1e-3,at[1]+1e-3,d,2.5,P{.45,.45,.45},false);sum=sum+P{h.light.x/w.x,h.light.y/w.y,h.light.z/w.z}*(p.w*p.h);all+=nominal(r);}
                if(all>0){const auto ln=[&](double q){return float(std::log(std::max(q/all,1e-9)));};table()[size_t(i)]={ln(sum.x),ln(sum.y),ln(sum.z)};}}});
            for(auto& q:crew)q.join();});}
    void lights(int id,P d,double hour,bool dark,std::vector<civcity::FormLight>& to)const override{
        if(!dark)return;const Cell_& w=cells_[size_t(id)];const Piece& q=c.piece[size_t(w.piece)];const auto f=frontOf(q,w.axis,w.sign,hour,dark);const P l=q.f.turn(d);const double g[3]={l.x,l.y,l.z},in=-w.sign*g[w.axis];if(!(in>.005))return;
        const auto at=[](double s){const double u=s/(1+std::abs(s));return std::clamp((u/.85+1)*.5*(Nodes-1),0.,Nodes-1-1e-6);};const double fx=at(g[2-w.axis]/in),fy=at(g[1]/in);const int ix=int(fx),iy=int(fy);P by[Sorts];for(int k=0;k<Sorts;++k){by[k]={0,0,0};for(int a=0;a<2;++a)for(int b=0;b<2;++b){const auto& t=table()[size_t((k*Nodes+iy+b)*Nodes+ix+a)];by[k]=by[k]+P{t[0],t[1],t[2]}*((a?fx-ix:1-fx+ix)*(b?fy-iy:1-fy+iy));}by[k]={std::exp(by[k].x),std::exp(by[k].y),std::exp(by[k].z)};}
        const double ns=std::max(1.,std::round(f.H/3.2)),sh=f.H/ns,n=std::max(1.,std::round(f.W/30)),wide=f.W/n;if(sh<2.3)return;const auto edge=[&](double k){return k<=0?0.:k>=n?f.W:(k+.4*(lit_opening::part(f.seed,100+int(k))-.5))*wide;};      // as place() divides the front
        for(double s=std::max(0.,std::floor(w.x/wide)-1);s<n&&edge(s)<w.x+w.w;++s){const double x0=edge(s),x1=edge(s+1);if(x1<=w.x)continue;const std::uint64_t seed=lit_opening::mixed(f.seed^(std::uint64_t(s+1)<<32));const double use=lit_opening::part(seed,1),gap=std::min(.2*(x1-x0),1.2+2.4*lit_opening::part(seed,2)),bay=use<.46?3.7+1.8*lit_opening::part(seed,4):2.9+1.1*lit_opening::part(seed,4),all=x1-x0-2*gap,nb=std::max(1.,std::floor(all/bay)),pw=all/nb;if(pw<1.6)continue;
            for(double k=0;k<nb;++k){const double x=x0+gap+(k+.5)*pw;if(x<w.x||x>=w.x+w.w)continue;
                for(double j=std::max(0.,std::ceil(w.y/sh-.5));j<ns&&(j+.5)*sh<w.y+w.h;++j){const auto p=lit_opening::place(f,x,(j+.5)*sh);if(p.kind!=lit_opening::Window&&p.kind!=lit_opening::Loggia&&p.kind!=lit_opening::Stairs)continue;const auto r=lit_opening::behind(f,p);if(!r.on)continue;
                    const P t=lit_opening::tint<P>(r.tone),b=by[sortOf(p,r)]*nominal(r);const double left=x-p.x+(p.kind==lit_opening::Loggia?.16:0);to.push_back({atOf(q,w.axis,w.sign,left+(r.u0+r.u1)/2,j*sh+(r.v0+r.v1)/2),{b.x*t.x,b.y*t.y,b.z*t.z},q.f.out(w.axis==0?P{0,0,(r.u1-r.u0)/2}:P{(r.u1-r.u0)/2,0,0}),(r.v1-r.v0)/2});}}}}
    explicit Standing(const std::string& file):c(Craft::load(file)){findCells();sortFloods();bunch();daylight();lo=c.low();hi=c.high();
        for(size_t i=0;i<c.piece.size();++i){const Piece& p=c.piece[i];if(p.kind!=Lamp||p.shape!=Exact||p.s.kind!=civ::Cylinder||p.s.h.y<.12||p.s.h.x>.02)continue;
            const double bright=.2126*p.tint.x+.7152*p.tint.y+.0722*p.tint.z;tubes.push_back({p.s.c-p.s.v*p.s.h.y,p.s.c+p.s.v*p.s.h.y,p.tint*(1/bright),p.s.h.x,int(i)});}
        // Which way the channel is open: the free directions round the middle of the tube.
        for(Tube& q:tubes){const P axis=(q.b-q.a).unit(),u=(std::abs(axis.y)<.9?P{0,1,0}:P{1,0,0}).cross(axis).unit(),v=axis.cross(u),m=(q.a+q.b)*.5;P sum{0,0,0};int free=0;
            for(int i=0;i<32;++i){const double w=(i+.5)*M_PI/16;const P d=u*std::cos(w)+v*std::sin(w);if(!c.blocked(m,d,q.r+.001,.05))sum=sum+d,++free;}
            if(free&&free<28&&sum.size()>.5){q.open=sum.unit();q.side=axis.cross(q.open).unit();q.wide=q.r/.26;}}}
    static constexpr bool Layered=
#ifdef CIV_VEILS
        true;
    int veils(P o,P d,double from,double far,double pixel,civcity::FormVeil* out,int most)const override{
        Layer l[8];const int n=c.layers(o,d,from,far,pixel,l,std::min(most,8));for(int i=0;i<n;++i)out[i]={l[i].t,l[i].share,l[i].flat,l[i].colour,{0,0,0},l[i].rough,l[i].metal};
        if(!bunches.empty()&&n<most&&civcity::lens.dark){double t=1e30;const P s=beacons(o,d,far,pixel,t);if(s.x+s.y+s.z>1e-7){constexpr double share=.004;out[n]={std::min(t,far*.99999),share,d*-1.,{0,0,0},s*(1/share),1,0};return n+1;}}
        return n;}
    double open(P o,P d,double from,double far)const override{return c.open(o,d,from,far);}
#else
        false;
#endif
    std::vector<char> dayPiece,dayFlood;      // 1: daylight reaches this lamp
    static bool wanted(){static const bool on=[]{const char* s=std::getenv("PERI_CIV_LAMPDAY");return s&&std::atoi(s)>0;}();return on;}
    void daylight(){
        if(!wanted())return;bool sky=false;for(const Piece& q:c.piece)sky=sky||q.water;if(!sky)return;
        const auto reached=[&](P at){int free=0;for(int k=0;k<17;++k){const double w=k*M_PI/4;const P d=k==16?P{0,1,0}:k<8?P{.7071*std::cos(w),.7071,.7071*std::sin(w)}:P{.9063*std::cos(w),.4226,.9063*std::sin(w)};if(!c.blocked(at,d,.35,400))++free;}static const bool wide=[]{const char* s=std::getenv("PERI_CIV_LAMPDAY");return s&&std::atoi(s)>1;}();
            if(wide&&free<3){int lit=0;for(int k=0;k<8;++k){const double w=k*M_PI/4+.2;const P d{.9397*std::cos(w),-.3420,.9397*std::sin(w)};if(!c.blocked(at,d,.35,40))continue;double a=.35,b=40;for(int i=0;i<12;++i){const double m=(a+b)/2;(c.blocked(at,d,.35,m)?b:a)=m;}if(a>2.5&&!c.blocked(at+d*(a-.05),P{0,1,0},.02,400))++lit;}if(lit>=3)return char(1);}
            return char(free>=3);};
        std::map<std::array<double,3>,char> known;const auto at=[&](P q){const std::array<double,3> k{q.x,q.y,q.z};const auto i=known.find(k);return i!=known.end()?i->second:known[k]=reached(q);};
        dayPiece.assign(c.piece.size(),0);size_t n=0;for(size_t i=0;i<c.piece.size();++i)if(c.piece[i].kind==Lamp)n+=size_t(dayPiece[i]=at(c.piece[i].shape==Exact?c.piece[i].s.c:c.piece[i].f.b));
        size_t m=0;for(const Flood& f:c.floods){dayFlood.push_back(at(f.at));m+=size_t(dayFlood.back());}
        std::fprintf(stderr,"PERI_CIV lamps by day: %zu places looked at, %zu bodies and %zu of %zu lamps go out in daylight\n",known.size(),n,m,c.floods.size());}
    bool out(int i)const{return !dayPiece.empty()&&!civcity::lens.dark&&dayPiece[size_t(i)];}
    bool trace(P o,P d,double from,double far,double pixel,civcity::FormHit& out)const override{
        Seen s;s.t=far;if(!c.trace(o,d,from,s,false,Layered?pixel:-1))return false;
        const Look k=c.look(s,o+d*s.t,s.t*pixel/std::max(.15,std::abs(s.n.dot(d))),d);
        out.t=s.t;out.flat=s.n;out.normal=k.normal;out.colour=k.colour*s.through;out.glow=mul(k.tint,k.colour)*((this->out(s.piece)?0:k.glow)*4*s.through)+k.light*s.through;out.opening=k.opening*s.through;out.room=k.room;out.rough=k.rough;out.metal=k.metal;out.spread=k.spread;out.out[0]=k.out[0];out.out[1]=k.out[1];out.wide=k.wide;glass(out,s,0);
        out.bulb=0;if(const Piece& p=c.piece[size_t(s.piece)];bodyOf(p)){const P h=halfOf(p);out.bulb=std::max({h.x,h.y,h.z});}
        if(!bunches.empty()&&civcity::lens.dark&&c.piece[s.piece].kind==Lamp)out.glow=out.glow*(1-farShare(s.t*pixel));      // counted as a point
        for(const Tube& q:tubes)if(q.piece==s.piece&&!this->out(s.piece))out.glow=q.tint*(candela(q)/(2*q.r*(q.b-q.a).size())/Unit*s.through);      // the tube looks as bright as it shines
        if(pixel<.015&&c.piece[s.piece].kind!=Lamp)out.glow=out.glow+mul(k.colour,lit(o+d*s.t,s.n))*((1-.7*k.metal)*s.through);   // coarser rays only ask for bounced light
        if(!c.floods.empty()&&pixel<.1&&c.piece[s.piece].kind!=Lamp)out.glow=out.glow+mul(k.colour,flood(o+d*s.t,k.normal.dot(s.n)>.2?k.normal:s.n,s.t*pixel))*((1-.7*k.metal)*s.through);
        return true;   // 4: a guess until the light agent sets it
    }
    bool litBox(P& a,P& b)const override{
        a={1e30,1e30,1e30};b=a*-1.;const auto add=[&](P p,double r){a={std::min(a.x,p.x-r),std::min(a.y,p.y-r),std::min(a.z,p.z-r)};b={std::max(b.x,p.x+r),std::max(b.y,p.y+r),std::max(b.z,p.z+r)};};
        for(const Flood& f:c.floods)add(f.at,f.reach);for(const Tube& q:tubes)add((q.a+q.b)*.5,4);return a.x<=b.x;}
    P lamplight(P x,P n,double px,double angle)const override{                 // as in trace()
        P sum{0,0,0};if(angle<.015)sum=sum+lit(x,n);if(!c.floods.empty()&&angle<.1)sum=sum+flood(x,n,px);return sum;}
    static constexpr bool bodyOf(const Piece& p){return p.kind==Lamp&&(p.shape==RoundBox||p.shape==Exact);}
    static P halfOf(const Piece& p){return p.shape==RoundBox?p.h:p.s.h;}
    bool burns(int i,bool dark)const override{return dark||dayPiece.empty()||!dayPiece[size_t(i)];}
    void bulbs(std::vector<civcity::FormBulb>& to)const override{          // the same brightness as in trace()
        for(size_t i=0;i<c.piece.size();++i){const Piece& p=c.piece[i];if(!bodyOf(p))continue;const P h=halfOf(p);civcity::FormBulb b;b.at=p.mid;b.id=int(i);b.wide=std::max({h.x,h.y,h.z});
            b.glow=mul(p.tint,P{.75,.72,.66})*(p.glow*4);for(const Tube& q:tubes)if(q.piece==int(i))b.glow=q.tint*(candela(q)/(2*q.r*(q.b-q.a).size())/Unit);
            b.tube=p.shape==Exact&&p.s.kind==civ::Cylinder&&h.y>4*h.x;b.r=p.shape==Exact&&p.s.kind==civ::Oval?b.wide:h.size();if(b.tube)b.axis=p.s.v*h.y;b.area=b.tube?M_PI*h.x*h.y:M_PI*b.r*b.r*1.0201;to.push_back(b);}}
    double shows(P o,P d,double from,double far,int id)const override{Seen s;s.t=far;return c.trace(o,d,from,s,false,Layered?0:-1)&&s.piece==id?s.t:1e30;}
    bool blocks(P o,P d,double from,double far,double)const override{return c.blocked(o,d,from,far,Layered?0:-1);}       // clear glass lets light pass
};
inline std::shared_ptr<const civcity::Form> stand(const char* people,unsigned seed){
    // Ask once for every craft of place.txt before the first picture (BUDGET.md): the first call reads the file, later ones only look it up.
    // The lock is held for the look-up only; a craft being read holds up nobody but those who want that same one.
    struct Slot {std::once_flag once;std::shared_ptr<const civcity::Form> form;};
    static std::mutex gate;static std::map<std::string,std::shared_ptr<Slot>> known;const std::string name=std::string(people)+"-"+std::to_string(seed);std::shared_ptr<Slot> q;
    {std::lock_guard<std::mutex> hold(gate);auto& s=known[name];if(!s)s=std::make_shared<Slot>();q=s;}
    std::call_once(q->once,[&]{try{const char* f=std::getenv("PERI_CIV_CRAFTS");q->form=std::make_shared<Standing>(std::string(f?f:"fleet/craft")+"/"+name+".craft");}catch(const std::exception& e){std::fprintf(stderr,"PERI_CIV: %s\n",e.what());std::exit(9);}});      // never silently without it
    return q->form;
}
inline std::shared_ptr<const civcity::Form> vault(unsigned seed,double){return stand("vault",seed);}         // a civcity::Make; so far only seed 1 is stored
}
