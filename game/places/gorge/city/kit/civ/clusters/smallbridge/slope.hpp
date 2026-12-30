#pragma once
// slope.hpp: what carries a street or a stair that stands clear of the land. The street itself (steps, paving) stays the plan's own `way`; this is the masonry under and beside it:
//   solid wall in courses where the drop is small, level arches on piers where it is deeper, tie arches between tall piers, a string course along the edge and a parapet on open sides.
//   SlopeStreet q{...};  std::vector<civ::Copy> c=civ::slopeStreet(kit,q);      once, while the town is being built. Empty with q.fault set if nothing can stand.
// land: heights left (+w of the engine's way) and right of the street, one row for every step along it, in the metres of a and b. busy: something passes below there, no pier may stand.
#include "../works-sure.hpp"
#include "small.hpp"
#include <array>
namespace civ {
struct SlopeStreet {
    struct Row {double left,right;bool busy;double legL=0,lowL=0,legR=0,lowR=0,top=-1e9;bool legs=false;};      // busy rows: free places for a leg beside the lower street (offset to the left and right, land there) and the height that must stay clear
    P a,b;                                                          // middle of the street, start and end
    double width=4;
    bool openLeft=true,openRight=true;                              // false: a house or another street joins there: the masonry keeps out of it
    std::vector<Row> land;                                          // at least 2 rows, evenly spaced from a to b
    std::vector<std::array<double,3>> rails;                        // parapets to build: side (+1 left, -1 right), from, to in metres along the street
    unsigned seed=1;
    int railStone=-1;                                               // stone of the parapets: that of the plan's walls they replace; -1: the masonry's own
    std::string fault;
    int arches=0,piers=0,gates=0,flights=0;                                           // filled in
    double tallest=0,widest=0;                                      // filled in: height of the tallest pier, widest arch
    double bare=0;                                                  // filled in: metres left without support, because something below leaves no room
};
namespace slopestreet {
constexpr double Slab=1.0,Solid_=3.2,Deep=.9;                       // the engine's slab is 1 m thick; below Solid_ a plain wall is built; foundations go Deep into the ground
struct Maker {
    Build& b;
    Dice& d;
    SlopeStreet& q;
    double L,rise,W;
    int m,trim;
    double y(double x)const{return rise*std::clamp(x/L,0.,1.);}
    double at(double x,int side)const{                              // land, relative to the start of the street; side 0: the lower of both
        const double t=std::clamp(x/L,0.,1.)*double(q.land.size()-1);
        const size_t i=std::min(size_t(t),q.land.size()-2);
        const double f=t-double(i);
        const double l=q.land[i].left*(1-f)+q.land[i+1].left*f-q.a.y,r=q.land[i].right*(1-f)+q.land[i+1].right*f-q.a.y;
        return side>0?l:side<0?r:std::min(l,r);
    }
    double lowest(double x0,double x1,int side)const{
        double r=1e9;
        for(int i=0;i<=8;++i)r=std::min(r,at(x0+(x1-x0)*i/8,side));
        return r;
    }
    bool busy(double x0,double x1)const{
        const double k=double(q.land.size()-1)/L;
        const int i0=std::max(0,int(std::floor(x0*k))),i1=std::min(int(q.land.size())-1,int(std::ceil(x1*k)));
        for(int i=i0;i<=i1;++i)if(q.land[size_t(i)].busy)return true;
        return false;
    }
    double drop(double x)const{return y(x)-Slab-at(x,0);}
    double out(int e)const{return (e>0?q.openLeft:q.openRight)?W+.42:W-.02;}      // outer face of the masonry on side e
    int stone(){return d.odds(.06)?int(Cast):d.odds(.05)?int(Granite):m;}
    // One upright piece of face wall on side e from low to high, in courses, and a closed core behind both.
    void face(double x0,double x1,double low,double high,int e){
        if(high-low<.05)return;
        const int n=std::max(1,int(std::lround((high-low)/.52)));
        for(int j=0;j<n;++j){
            const double y0=low+(high-low)*j/n,y1=low+(high-low)*(j+1)/n,o=out(e)-d.of(0,.03),in=out(e)-.4;
            const int s=stone();
            b.box(x0+.005,x1-.005,y0+.005,y1-.005,std::min(e*o,e*in),std::max(e*o,e*in),s);
        }
    }
    void core(double x0,double x1,double low,double high){
        if(high-low>.05)b.box(x0,x1,low,high,-out(-1)+.06,out(1)-.06,m);
    }
    double under(double x0,double x1)const{return std::min(y(x0),y(x1))-.12;}      // top of a face piece: beside the slab, just below the string course's upper edge
    double inside(double x0,double x1)const{return std::min(y(x0),y(x1))-.55;}     // top of the core: well inside the slab, never through the paving
    void solid(double x0,double x1){
        const int n=std::max(1,int(std::lround((x1-x0)/1.25)));
        for(int i=0;i<n;++i){
            const double p=x0+(x1-x0)*i/n,r=x0+(x1-x0)*(i+1)/n;
            for(int e:{-1,1})face(p,r,lowest(p,r,e)-Deep,under(p,r),e);
            core(p,r,lowest(p,r,0)-Deep,inside(p,r));
        }
    }
    // A pier from the land to `top`, thicker towards the foot, a cap of trim where the arch springs.
    void pier(double x,double half,double top,double capAt){
        const double low=lowest(x-half-.5,x+half+.5,0)-Deep;
        double ground=-1e9;                                         // highest land at the pier: the base stands clear of it
        for(int side:{-1,1})ground=std::max({ground,at(x-half,side),at(x+half,side)});
        const double foot=top-ground>4?ground+d.of(.45,.8):-1e9;    // top of the base; none under short piers
        int next=2+int(d.of(0,6));                                  // courses until the next band: every pier has its own rhythm
        for(double y0=low;y0<top-.02;){
            const bool band=--next<0;
            double y1=y0+(band?d.of(.26,.5):d.of(.46,.78));
            if(y0<foot-.02&&y1>foot-.2)y1=foot;
            if(y1>top-.25)y1=top;
            const double g=std::min(.026*std::max(0.,top-y1),.55)+d.of(0,.025)+(y1<=foot+.01?.18:0);
            int s=stone();
            if(band){                                               // a third of the bands is repaired or worn away, the others differ in tone
                const double t=d.of(0,1);
                s=t<.36?m:t<.66?int(Granite):t<.86?trim:int(Quarry);
                next=4+int(d.of(0,8));
            }
            b.box(x-half-g,x+half+g,y0+.005,y1-.005,-out(-1)-(q.openRight?g*.6:0),out(1)+(q.openLeft?g*.6:0),s);
            y0=y1;
        }
        b.box(x-half+.02,x+half-.02,low,top,-out(-1)+.05,out(1)-.05,m);      // closed core behind the joints
        b.box(x-half-.14,x+half+.14,capAt-.17,capAt+.05,-out(-1)-(q.openRight?.1:0),out(1)+(q.openLeft?.1:0),trim);
        q.tallest=std::max(q.tallest,top-low-Deep);
        ++q.piers;
    }
    // A level arch between two piers: springs at `spring`, rises `high`; above it the wall up to the street, or up to `lid` for a tie arch.
    void arch(double x0,double x1,double spring,double high,double thick,const double* lid=nullptr){
        const double run=x1-x0;
        const int n=std::max(11,int(run/.5)|1);
        const auto on=[&](double t){return P{x0+run*t,spring+high*std::sqrt(std::max(0.,1-(2*t-1)*(2*t-1))),0};};
        const auto part=[&](int i){return .5-.5*worksure::cos(M_PI*double(i)/n);};      // the same length of ring for every stone
        for(int i=0;i<n;++i){
            const P p=on(part(i)),r=on(part(i+1)),mid=(p+r)*.5,along=(r-p).unit(),over{-along.y,along.x,0};
            const double l=(r-p).size()/2;
            const bool key=i==n/2;
            for(int e:{-1,1}){
                const double o=d.of(.03,.07)+(key?.06:0);
                if(!(e>0?q.openLeft:q.openRight))continue;
                Solid& s=b.put(Box,mid+over*(thick/2+(key?.04:0))+P{0,0,e*(out(e)-.25+o)},{l*.985,thick/2+(key?.07:0),.25},key?trim:stone());
                s.u=along;s.v=over;s.w={0,0,1};
            }
            Solid& s=b.put(Box,mid+over*(thick/2+.02)+P{0,0,(out(1)-out(-1))/2},{l+.03,thick/2-.02,(out(1)+out(-1))/2-.05},m);
            s.u=along;s.v=over;s.w={0,0,1};
            const double low=std::max(p.y,r.y)+thick*.6;
            for(int e:{-1,1})face(p.x,r.x,low,lid?*lid:under(p.x,r.x),e);
            core(p.x,r.x,std::max(p.y,r.y)+thick*.5,lid?*lid-.02:inside(p.x,r.x));
        }
        q.widest=std::max(q.widest,run);
        ++q.arches;
    }
    double clear(double x0,double x1)const{                          // what the streets below need between x0 and x1, relative to a
        const double k=double(q.land.size()-1)/L;
        const int i0=std::max(0,int(std::floor(x0*k))),i1=std::min(int(q.land.size())-1,int(std::ceil(x1*k)));
        double r=-1e9;
        for(int i=i0;i<=i1;++i)if(q.land[size_t(i)].busy)r=std::max(r,q.land[size_t(i)].top-q.a.y);
        return r;
    }
    const SlopeStreet::Row* gateAt(double x)const{                   // a row with room for two legs, and height for a cross arch above the lower street
        const auto& t=q.land[size_t(std::clamp(std::lround(x/L*double(q.land.size()-1)),0l,long(q.land.size())-1))];
        return t.legs&&t.top-q.a.y<y(x)-Slab-1.75?&t:nullptr;
    }
    void leg(double x,double half,double z,double land,double top){
        const double low=land-q.a.y-Deep;
        int next=2+int(d.of(0,6));
        for(double y0=low;y0<top-.02;){
            const bool band=--next<0;
            double y1=y0+(band?d.of(.26,.5):d.of(.46,.78));
            if(y1>top-.25)y1=top;
            const double g=std::min(.02*std::max(0.,top-y1),.3)+d.of(0,.02);
            int s=stone();
            if(band){
                const double t=d.of(0,1);
                s=t<.4?m:t<.7?int(Granite):trim;
                next=4+int(d.of(0,8));
            }
            b.box(x-half-g,x+half+g,y0+.005,y1-.005,z-.62-g,z+.62+g,s);
            y0=y1;
        }
        b.box(x-half+.02,x+half-.02,low,top,z-.58,z+.58,m);
        q.tallest=std::max(q.tallest,top-low-Deep);
    }
    // Gateway over the lower street: a leg on either side of it and a cross arch that carries the pier above. top: where that pier begins.
    void gate(double x,double half,double top,const SlopeStreet::Row& t){
        const double za=-t.legR,zb=t.legL,z0=za+.62,z1=zb-.62,run=z1-z0,thick=.42,crown=top-thick-.1;
        leg(x,half,za,t.lowR,top);
        leg(x,half,zb,t.lowL,top);
        const double high=std::clamp(std::min(run*.42,crown-(t.top-q.a.y)),.12,8.),spring=crown-high;
        const int n=std::max(9,int(run/.5)|1);
        const auto on=[&](int i){const double f=.5-.5*worksure::cos(M_PI*double(i)/n);return P{0,spring+high*std::sqrt(std::max(0.,1-(2*f-1)*(2*f-1))),z0+run*f};};
        for(int i=0;i<n;++i){
            const P p=on(i),r=on(i+1),along=(r-p).unit(),across{1,0,0},over=along.cross(across),mid=(p+r)*.5;
            const double l=(r-p).size()/2;
            for(int e:{-1,1}){
                Solid& s=b.put(Box,mid+over*(thick/2)+P{x+e*(half-.2+d.of(.03,.07)),0,0},{.2,thick/2,l*.985},i==n/2?trim:stone());
                s.u=across;s.v=over;s.w=along;
            }
            Solid& s=b.put(Box,mid+over*(thick/2+.02)+P{x,0,0},{half-.05,thick/2-.02,l+.02},m);
            s.u=across;s.v=over;s.w=along;
            const double low=std::max(p.y,r.y)+thick*.6;
            if(top-low>.04)b.box(x-half+.03,x+half-.03,low,top,p.z,r.z,stone());
        }
        b.box(x-half-.12,x+half+.12,top-.1,top+.1,za-.74,zb+.74,trim);
        ++q.gates;
    }
    // Short flight with no room for any leg: its underside becomes a shallow vault between its two ends, deep at the ends and thin in the middle.
    void flight(double x0,double x1){
        const double run=x1-x0,deep=std::clamp(std::min(y(x0),y(x1))-Slab-.2-clear(x0,x1),0.,std::min(1.1,run*.09));      // never into the head room of the street below
        const int n=std::max(9,int(run/.55)|1);
        const auto on=[&](int i){const double t=double(i)/n,k=2*t-1;return P{x0+run*t,y(x0+run*t)-Slab-.12-deep*k*k,0};};
        for(int i=0;i<n;++i){
            const P p=on(i),r=on(i+1),along=(r-p).unit(),over{-along.y,along.x,0},mid=(p+r)*.5;
            const double l=(r-p).size()/2,top=std::min(y(p.x),y(r.x))-Slab+.1;
            if(std::min(p.y,r.y)-.04<clear(p.x,r.x)-.15)continue;     // the street below needs even these centimetres: here the slab stays as it is
            for(int e:{-1,1})if(e>0?q.openLeft:q.openRight){
                Solid& s=b.put(Box,mid+over*.16+P{0,0,e*(out(e)-.25+d.of(.02,.05))},{l*.985,.2,.25},i==n/2?trim:stone());
                s.u=along;s.v=over;s.w={0,0,1};
                face(p.x,r.x,std::max(p.y,r.y)+.2,under(p.x,r.x),e);
            }
            Solid& s=b.put(Box,mid+over*.18+P{0,0,(out(1)-out(-1))/2},{l+.02,.18,(out(1)+out(-1))/2-.05},m);
            s.u=along;s.v=over;s.w={0,0,1};
            core(p.x,r.x,std::min(p.y,r.y)+.1,std::max(top,inside(p.x,r.x)));
        }
        ++q.flights;
    }
    void rail(int e,double x0,double x1,int cap){                    // on top of the string course: low wall of stones with one sloping cap, posts at the ends and every 9 m or so
        const double z=e*(W+.22);
        const int m=q.railStone>=0?q.railStone:this->m;
        const auto post=[&](double x){
            b.box(x-.24,x+.24,y(x)-.8,y(x)+1.14,z-.24,z+.24,m);
            b.box(x-.29,x+.29,y(x)+1.14,y(x)+1.25,z-.29,z+.29,cap);
        };
        const int n=std::max(1,int(std::lround((x1-x0)/9)));
        for(int i=0;i<n;++i){
            const double p=x0+(x1-x0)*i/n,r=x0+(x1-x0)*(i+1)/n;
            const int stones=std::max(1,int(std::lround((r-p)/1.4)));
            tilted({p,y(p),z},{r,y(r),z},-.4,.93,.15,m);             // closed core
            for(int k=0;k<stones;++k){
                const double s=p+(r-p)*k/stones+.005,t=p+(r-p)*(k+1)/stones-.005;
                const double hz=.19-d.of(0,.012);
                const int mat=d.odds(.05)?int(Granite):m;                // no cast stone here: its coarse grain reads as a patch at arm's length
                tilted({s,y(s),z},{t,y(t),z},-.42,.9,hz,mat);
                const double up=1.04+d.of(-.006,.006);
                tilted({s,y(s),z},{t,y(t),z},.9,up,.25,cap);
            }
            post(p+(i==0?.24:0));
        }
        post(x1-.24);
    }
    void tilted(P p,P r,double low,double high,double hz,int mat){
        const P u=(r-p).unit(),v=P{0,0,1}.cross(u);
        Solid& s=b.put(Box,(p+r)*.5+P{0,(low+high)/2,0},{(r-p).size()/2,(high-low)/2*std::abs(v.y),hz},mat);
        s.u=u;s.v=v;s.w=u.cross(v);
    }
    void edge(int e,double x0,double x1){                            // the string course: long stones along the edge, 6 cm proud of the wall; hides the stepped top of the courses
        if(!(e>0?q.openLeft:q.openRight))return;
        const int n=std::max(1,int(std::lround((x1-x0)/1.7)));
        for(int i=0;i<n;++i){
            const double p=x0+(x1-x0)*i/n+.004,r=x0+(x1-x0)*(i+1)/n-.004,z=e*(W+.24);
            tilted({p,y(p),z},{r,y(r),z},-.42-rise_step(),-.02,.24,trim);
        }
    }
    double rise_step()const{return std::min(.5,std::abs(rise)/L*.7);}
    bool make(){
        double x=0;
        const double end=L,half0=.55;
        int guard=0;
        while(x<end-.05&&++guard<4000){
            if(drop(x)<Solid_){                                     // solid wall up to where it gets deep
                double t=x;
                while(t<end&&drop(t)<Solid_)t+=.5;
                t=std::min(t,end);
                if(!busy(x,t)){solid(x,t);x=t;continue;}
                // something passes below a low street: leave it open there, wall on both sides of it
                double s=x;
                while(s<t&&!busy(s,s+.5))s+=.5;
                if(s>x+.4)solid(x,s);
                double o=s;
                while(o<t&&busy(o,o+.5))o+=.5;
                if(o-s>3&&!beams(s,std::min(o,L))&&o-s>14)q.bare+=o-s;
                x=std::max(o,s+.5);
                continue;
            }
            double t=x;                                             // deep stretch: from x to where it is shallow again
            while(t<end&&drop(t)>=Solid_*.85)t+=.5;
            t=std::min(t,end);
            double deepest=0;
            for(double s=x;s<=t;s+=.5)deepest=std::max(deepest,drop(s));
            const double level=std::clamp(1-std::abs(rise)/L/.2,0.,1.);           // 1: a level street, 0: steeper than 1 in 5
            const double want=std::clamp(4.6+deepest*(.22+.42*level),5.,11.5+14.5*level)*(1+d.of(-.06,.06));      // high level bridges get wide bays, steep stairs narrow ones
            const double half=std::clamp(half0+deepest*.018+std::max(0.,want-11.5)*.035,.6,1.9);
            const int n=std::max(1,int(std::lround((t-x)/want)));
            if(t-x<=16&&busy(x+.6,t-.6)){                         // nowhere to stand below a short flight?
                bool any=false;
                for(double s=x+half+.6;s<t-half-.6&&!any;s+=.5)any=!busy(s-half-.6,s+half+.6)||gateAt(s);
                if(!any){flight(x,t);x=t;continue;}
            }
            std::vector<double> foot;                               // middles of the piers, the two ends included
            std::vector<const SlopeStreet::Row*> gates;              // for every pier: null, or the row whose legs carry it
            for(int i=0;i<=n;++i){foot.push_back(x+(t-x)*i/n+(i&&i<n?d.of(-.13,.13)*(t-x)/n:0));gates.push_back(nullptr);}      // no two bays alike: a pier stands where the ground was good
            for(size_t i=0;i<foot.size();++i)if(busy(foot[i]-half-.6,foot[i]+half+.6)){      // step aside, at most 60 % of a bay
                bool found=false;
                const auto fits=[&](double c){return c>=x&&c<=t&&(i==0||c>=foot[i-1]+2*half+1.5)&&(i+1>=foot.size()||c<=foot[i+1]-2*half-1.5);};
                const auto aside=[&](double most){for(double o=.5;o<most&&!found;o+=.5)for(int s:{-1,1})if(fits(foot[i]+s*o)&&!busy(foot[i]+s*o-half-.6,foot[i]+s*o+half+.6)){foot[i]+=s*o;found=true;break;}};
                aside(want*.25);                                     // first a short step to free ground, then a gateway over the lower street, then a long step
                for(double o=0;o<want*.5&&!found;o+=.5)for(int s:{-1,1})if(fits(foot[i]+s*o)&&gateAt(foot[i]+s*o)&&gateAt(foot[i]+s*o-half)&&gateAt(foot[i]+s*o+half)){foot[i]+=s*o;gates[i]=gateAt(foot[i]);found=true;break;}
                aside(want*.6);
                if(!found){foot.erase(foot.begin()+long(i));gates.erase(gates.begin()+long(i));--i;}
            }
            if(foot.empty()){q.bare+=t-x;x=t;continue;}
            const auto wide=[&](size_t i){return foot[i+1]-foot[i]>42;};           // too wide for one arch: stays open
            if(foot.front()>x+.3)solid_or_open(x,foot.front());
            if(foot.back()<t-.3)solid_or_open(foot.back(),t);
            std::vector<double> springs;
            for(size_t i=0;i+1<foot.size();++i){
                const double x0=foot[i]+half,x1=foot[i+1]-half,run=x1-x0,thick=.38+run*(run>16?.028:.022);
                const double crown=std::min(y(x0),y(x1))-Slab-.12-thick;                      // highest point of the opening
                const double room=crown-std::max(lowest(x0,x1,0),std::min(at(x0,0),at(x1,0)));
                const double need=clear(x0,x1)+(gates[i]||gates[i+1]?.95:0),high=std::max(.15,std::min(std::clamp(room*.62,.5,run*.5),crown-need));
                if(crown-.15<clear(x0,x1)-.15){                       // no height for an arch: a flat vault as far as there is room
                    springs.push_back(std::min(y(foot[i]),y(foot[i+1]))-Slab-.3);
                    flight(x0,x1);
                    continue;
                }
                if(wide(i)){springs.push_back(std::min(y(foot[i]),y(foot[i+1]))-Slab-.6);q.bare+=run;continue;}
                springs.push_back(crown-high);
                arch(x0,x1,crown-high,high,thick);
                if(foot.size()>4&&i&&i+2<foot.size()&&run<11&&room<11&&room>2.8&&!busy(x0,x1)&&!gates[i]&&!gates[i+1]&&d.odds(.16))walled(x0,x1,crown-high,high,thick);
            }
            for(size_t i=0;i<foot.size();++i){
                const double left=i>0?springs[i-1]:springs.empty()?y(foot[i])-2:springs[i],right=i<springs.size()?springs[i]:left;
                const double p0=std::max(0.,foot[i]-half),p1=std::min(L,foot[i]+half);
                if(gates[i])gate((p0+p1)/2,(p1-p0)/2,std::min(left,right),*gates[i]);
                else pier((p0+p1)/2,(p1-p0)/2,std::min(left,right),std::min(left,right));
                const double low=std::min(left,right);
                for(int e:{-1,1})face(p0,p1,low,under(p0,p1),e);      // from the lower springing up to the street
                core(p0,p1,low,inside(p0,p1));
                if(std::abs(left-right)>.4)b.box(p0-.12,p1+.12,std::max(left,right)-.17,std::max(left,right)+.05,-out(-1)-(q.openRight?.08:0),out(1)+(q.openLeft?.08:0),trim);
            }
            for(size_t i=0;i+1<foot.size();++i){                      // tall piers are tied together every 13 m
                const double x0=foot[i]+half,x1=foot[i+1]-half,run=x1-x0,floor=std::max(at(foot[i],0),at(foot[i+1],0));
                if(!wide(i)&&!busy(x0,x1))for(double top=springs[i]-9;top-run*.5-2>floor&&!busy(x0,x1);top-=13){
                    const double lid=top;
                    arch(x0,x1,top-.75-run*.42,run*.42,.42,&lid);
                }
            }
            x=t;
        }
        return guard<4000;
    }
    // A bay walled up between its piers, set back 45 cm; every other one is a store with a door on the side where the ground is higher.
    void walled(double x0,double x1,double spring,double high,double thick){
        const double run=x1-x0,mid=(x0+x1)/2;
        const int n=std::max(4,int(std::lround(run/1.1)));
        for(int i=0;i<n;++i){
            const double p=x0+run*i/n,r=x0+run*(i+1)/n,t=2*std::max(std::abs(p-mid),std::abs(r-mid))/run;
            const double top=spring+high*std::sqrt(std::max(0.,1-t*t))+thick*.5,low=lowest(p,r,0)-Deep;
            const int k=std::max(1,int(std::lround((top-low)/.5)));
            for(int j=0;j<k;++j){
                const double y0=low+(top-low)*j/k,y1=low+(top-low)*(j+1)/k,a=d.of(0,.03),c=d.of(0,.03);
                b.box(p+.004,r-.004,y0+.004,y1-.004,-out(-1)+.45+a,out(1)-.45-c,stone());
            }
        }
        const int e=at(mid,1)>at(mid,-1)?1:-1;
        const double sill=std::max(at(mid-.6,e),at(mid+.6,e))+.08,face_=out(e)-.45;
        if(d.odds(.5)&&(e>0?q.openLeft:q.openRight)&&spring+high-sill>2.9&&std::abs(at(mid-.8,e)-at(mid+.8,e))<.5){
            const auto plate=[&](double a,double c,double y0,double y1,double deep,int mat){b.box(mid+a,mid+c,y0,y1,std::min(e*(face_-.1),e*(face_+deep)),std::max(e*(face_-.1),e*(face_+deep)),mat);};
            for(int i=0;i<5;++i)plate(-.55+.22*i+.004,-.55+.22*(i+1)-.004,sill,sill+2.1,.05,Timber);
            for(double h:{.4,1.65})plate(-.5,.5,sill+h,sill+h+.07,.065,Rust);
            for(int k:{-1,1})plate(k*.7-.14,k*.7+.14,sill-.1,sill+2.12,.11,trim);
            plate(-.95,.95,sill+2.12,sill+2.4,.13,trim);
            plate(-.95,.95,sill-.4,sill,.3,trim);
        }
    }
    // Where a lower street leaves no room for piers: beams across, let into the hillside on the higher side.
    bool beams(double x0,double x1){
        const int n=std::max(1,int(std::lround((x1-x0)/2.6)));
        int made=0;
        for(int i=0;i<n;++i){
            const double x=x0+(x1-x0)*(i+.5)/n,low=y(x)-Slab,deep=std::min(.42,low-clear(x-.4,x+.4)-.06);
            const int e=at(x,1)>at(x,-1)?1:-1;
            if(deep<.14||at(x,e)<low-1.1||!(e>0?q.openLeft:q.openRight))continue;
            const double z0=-e*(W-.05),z1=e*(W+1.5);
            b.box(x-.2,x+.2,low-deep,low+.15,std::min(z0,z1),std::max(z0,z1),trim);
            b.box(x-.45,x+.45,at(x,e)-Deep,low+.1,std::min(e*(W+.45),z1),std::max(e*(W+.45),z1),m);      // the stone block that holds it down in the slope
            ++made;
        }
        return made*2>=n;
    }
    void solid_or_open(double x0,double x1){if(!busy(x0,x1))solid(x0,x1);else if(x1-x0>1.5&&x1-x0<=16)flight(x0,x1);else q.bare+=x1-x0;}      // between the last pier and the end, over a lower street: a vault, no bare slab
};
}
inline std::vector<Copy> slopeStreet(HouseKit& kit,SlopeStreet& q){
    std::vector<Copy> made;
    const P way=q.b-q.a;
    const double L=worksure::hypot(way.x,way.z);
    q.fault.clear();
    if(!(L>=.8))q.fault="shorter than 0.8 m";
    else if(!(q.width>=1&&q.width<=30))q.fault="width "+std::to_string(q.width);
    else if(q.land.size()<2)q.fault="no land heights";
    else if(std::abs(way.y)/L>1.2)q.fault="too steep";
    if(!q.fault.empty())return made;
    uint64_t k=q.seed*2654435761ull+7;
    for(double v:{q.a.x,q.a.y,q.a.z,q.b.x,q.b.y,q.b.z,q.width})k=(k^uint64_t(std::llround(v*100)+(1ll<<32)))*0x9e3779b97f4a7c15ull,k^=k>>29;
    Dice d(k|1);
    Dice quarter(uint64_t(std::llround(q.a.x/160)*73856093ll^std::llround(q.a.z/160)*19349663ll)|1);      // streets near each other are built of the same stone
    Build b;
    const int m=quarter.odds(.5)?int(Lime):int(Quarry),trim=m==Lime?int(Pale):int(Granite);
    slopestreet::Maker s{b,d,q,L,way.y,q.width/2,m,trim};
    for(double x=0;x<=L;x+=1)if(s.drop(x)>110){q.fault="more than 110 m high: a building of its own";return made;}
    if(!s.make()){if(q.fault.empty())q.fault="no end";return made;}
    s.edge(1,0,L);
    s.edge(-1,0,L);
    for(const auto& r:q.rails)if(r[2]-r[1]>.7)s.rail(r[0]>0?1:-1,r[1],r[2],trim);
    Copy c;
    c.part=kit.lib.f.add(b.take());
    c.at=q.a;
    c.u=P{way.x,0,way.z}*(1/L);
    c.v={0,1,0};
    c.w=c.u.cross(c.v);
    c.sx=c.sy=c.sz=1;
    c.seed=unsigned(k>>32)|1u;
    made.push_back(c);
    return made;
}
}
