#pragma once
// Islands of any outline. An island is a rim (a polygon, corners about 47 m apart, with bays cut into it), a quay with a planted walk along it, rows of houses that follow the rim inwards with
// garden courts between them, and parks where rows no longer fit. Towers have spots of their own: the rows run right up to their feet, so every tower grows out of its quarter.
// Chart of an island: metres, x along its length, y up from the water, z across. Rims run so that the land lies to the left. One random draw per statement: the city is the same from every compiler.
#include "quarter.hpp"
#include <array>
namespace civ::sea {
struct V {double x=0,z=0;};
struct Isle {
    int part=-1,level=0;double reach=0,wide=0,length=0,land=0,high=0;struct Top {double x,z,r,high;};std::vector<Top> tops;std::vector<std::vector<V>> cells;      // cells: a town of several islands stored as one, their rims
    std::vector<V> rim;struct Foot {double x,z,r;};std::vector<Foot> foot;      // foot: circles that cover it, for the room it needs
};
struct Spot {double x=0,z=0,r=0;int part=-1;double high=0,yaw=0;};      // a tower's place on an island: a stored tower, or a mass of its own when high > 0, or nothing yet (it is set down later)
struct Isles {
    static constexpr double deck=Quarters::deck,D=10.5;
    Quarters& q;Build& b;Dice& d;double land=0,open=0;int homes=0,crowns=0;bool leafy=true;std::vector<int> tree,grove,pier;
    explicit Isles(Quarters& q_):q(q_),b(q_.b),d(q_.d){}
    static double cross(V a,V c){return a.x*c.z-a.z*c.x;}
    static double area(const std::vector<V>& p){double s=0;for(size_t i=0;i<p.size();++i)s+=cross(p[i],p[(i+1)%p.size()]);return s/2;}
    static double gap(const std::vector<V>& p,V a){double r=1e18;for(size_t i=0;i<p.size();++i){const V s=p[i],e=p[(i+1)%p.size()];const double x=e.x-s.x,z=e.z-s.z,t=std::clamp(((a.x-s.x)*x+(a.z-s.z)*z)/std::max(1e-9,x*x+z*z),0.,1.);r=std::min(r,std::hypot(s.x+x*t-a.x,s.z+z*t-a.z));}return r;}
    static bool in(const std::vector<V>& p,V a){bool r=false;for(size_t i=0,j=p.size()-1;i<p.size();j=i++)if((p[i].z>a.z)!=(p[j].z>a.z)&&a.x<(p[j].x-p[i].x)*(a.z-p[i].z)/(p[j].z-p[i].z)+p[i].x)r=!r;return r;}
    // The rim moved inwards; corners that would fold over are dropped. Empty when nothing is left.
    static std::vector<V> inset(const std::vector<V>& p,double off){
        std::vector<V> r;const size_t n=p.size();for(size_t i=0;i<n;++i){const V a=p[(i+n-1)%n],o=p[i],c=p[(i+1)%n];const double l0=std::hypot(o.x-a.x,o.z-a.z),l1=std::hypot(c.x-o.x,c.z-o.z);if(l0<1e-6||l1<1e-6)continue;
            const V n0{-(o.z-a.z)/l0,(o.x-a.x)/l0},n1{-(c.z-o.z)/l1,(c.x-o.x)/l1};const double k=off/std::max(.35,1+n0.x*n1.x+n0.z*n1.z);const V m{o.x+(n0.x+n1.x)*k,o.z+(n0.z+n1.z)*k};if(in(p,m)&&gap(p,m)>=off*.93-.02)r.push_back(m);}
        if(r.size()<3||area(r)<120)r.clear();return r;}
    // ---- outlines
    static std::vector<V> smooth(const std::vector<V>& p,double step){std::vector<V> r;for(size_t i=0;i<p.size();++i){const V a=p[i],c=p[(i+1)%p.size()];const int n=std::max(1,int(std::lround(std::hypot(c.x-a.x,c.z-a.z)/step)));for(int k=0;k<n;++k)r.push_back({a.x+(c.x-a.x)*k/n,a.z+(c.z-a.z)*k/n});}return r;}
    static std::vector<V> disc(double R,double e,double rough,Dice& d){const int n=std::max(R<45?6:8,int(2*M_PI*R/46));const double a0=d.of(0,6),a1=d.of(0,6),a2=d.of(0,6);std::vector<V> r;for(int i=0;i<n;++i){const double own=d.of(-1,1),a=2*M_PI*(i+.18*own*(rough>.1?1:0))/n,k=R*(1+rough*(.5*std::sin(2*a+a0)+.45*std::sin(3*a+a1)+.35*std::sin(5*a+a2)+.40*own));r.push_back({k*std::cos(a)*e,k*std::sin(a)/e});}return r;}
    static V spine(double L,double bend,double t){const double a=bend*(t-.5);if(std::abs(bend)<.02)return V{L*(t-.5),0};const double R=L/bend;return V{R*std::sin(a),R*(1-std::cos(a))};}
    static std::vector<V> blade(double L,double W,double bend,double taper,double uneven,Dice& d){      // along an arc that turns by `bend`; round ends; uneven: the width swells and shrinks
        const int n=std::max(3,int(L/46));const double p0=d.of(0,6),p1=d.of(0,6);const auto half=[&](double t,double s){return W*.5*(1-taper*std::pow(std::abs(2*t-1),2.2))*(1+uneven*(.6*std::sin(t*L/190+p0+s)+.4*std::sin(t*L/83+p1+2*s)));};
        std::vector<V> r;const auto side=[&](double t,double s){const double a=bend*(t-.5);const V c=spine(L,bend,t);const double h=half(t,s)*s;r.push_back({c.x-std::sin(a)*h,c.z+std::cos(a)*h});};
        for(int i=0;i<=n;++i)side(double(i)/n,-1);{const double a=bend*.5,h=half(1,0);const V c=spine(L,bend,1);for(double g:{-.9,0.,.9})r.push_back({c.x+std::cos(a)*h*.72*std::cos(g)-std::sin(a)*h*std::sin(g)*.86,c.z+std::sin(a)*h*.72*std::cos(g)+std::cos(a)*h*std::sin(g)*.86});}
        for(int i=n;i>=0;--i)side(double(i)/n,1);{const double a=-bend*.5,h=half(0,0);const V c=spine(L,bend,0);for(double g:{.9,0.,-.9})r.push_back({c.x-std::cos(a)*h*.72*std::cos(g)-std::sin(a)*h*std::sin(g)*.86,c.z-std::sin(a)*h*.72*std::cos(g)+std::cos(a)*h*std::sin(g)*.86});}return r;}
    static std::vector<V> crescent(double R,double thick,double mouth){const double a0=mouth/2,a1=2*M_PI-mouth/2,r=R-thick;const int n=std::max(8,int((a1-a0)*R/46)),m=std::max(6,int((a1-a0)*r/44));std::vector<V> p;for(int i=0;i<=n;++i){const double a=a0+(a1-a0)*i/n;p.push_back({R*std::cos(a),R*std::sin(a)});}const double c=R-thick/2;p.push_back({c*std::cos(a1),c*std::sin(a1)+thick*.28});
        for(int i=m;i>=0;--i){const double a=a0+(a1-a0)*i/m;p.push_back({r*std::cos(a),r*std::sin(a)});}p.push_back({c*std::cos(a0),c*std::sin(a0)-thick*.28});return p;}
    static std::vector<V> corners(double R,int n,double e,double cut,double turn_){std::vector<V> p;for(int i=0;i<n;++i){const auto at=[&](int k){const double a=turn_+2*M_PI*k/n;return V{R*std::cos(a)*e,R*std::sin(a)/e};};const V o=at(i),a=at(i-1),c=at(i+1);p.push_back({o.x+(a.x-o.x)*cut,o.z+(a.z-o.z)*cut});p.push_back({o.x+(c.x-o.x)*cut,o.z+(c.z-o.z)*cut});}return smooth(p,47);}
    static std::vector<V> wedge(double L,double w0,double w1,double cut){const V c[4]={{-L/2,-w0/2},{L/2,-w1/2},{L/2,w1/2},{-L/2,w0/2}};std::vector<V> p;for(int i=0;i<4;++i){const V o=c[i],a=c[(i+3)%4],e=c[(i+1)%4];const double la=std::hypot(a.x-o.x,a.z-o.z),le=std::hypot(e.x-o.x,e.z-o.z);p.push_back({o.x+(a.x-o.x)*cut/la,o.z+(a.z-o.z)*cut/la});p.push_back({o.x+(e.x-o.x)*cut/le,o.z+(e.z-o.z)*cut/le});}return smooth(p,47);}
    // Bays: small harbours cut into the rim, one or two quay lengths wide
    static std::vector<V> bays(std::vector<V> p,int every,double deepest,Dice& d){
        if(area(p)<0)std::reverse(p.begin(),p.end());std::vector<V> r;const size_t n=p.size();int wait=int(d.of(1,every+.99));for(size_t i=0;i<n;++i){const V a=p[i];r.push_back(a);if(--wait>0)continue;
            const bool broad=d.odds(.4)&&i+2<n;const V c=p[(i+(broad?2:1))%n];const double l=std::hypot(c.x-a.x,c.z-a.z);if(l<34){wait=1;continue;}wait=1+int(d.of(every*.6,every*1.6));const double deep=d.of(.45,1)*deepest,f=d.of(.17,.26),g=d.of(.17,.26);const V t{(c.x-a.x)/l,(c.z-a.z)/l},m{-t.z,t.x};const auto at=[&](double s,double k){return V{a.x+t.x*s+m.x*k,a.z+t.z*s+m.z*k};};
            r.push_back(at(l*f,0));r.push_back(at(l*f+2,deep));r.push_back(at(l*(1-g)-2,deep));r.push_back(at(l*(1-g),0));if(broad)++i;}
        return r;}
    // ---- plants. STAND-INS until the planter's own trees stand in the beds (every planted strip has a bed of the same size): crowns in lumps on real trunks. Broad shore trees, palms, mangroves on stilt roots, slim she-oaks.
    void plants(){
        for(int v=0;v<7;++v){const int kind=v<3?0:v<5?1:v==5?2:3;
            if(kind==0){const double h=d.of(7,10.5),lean=d.of(-.8,.8);b.rod({0,-.3,0},{lean,h*.55,lean*.4},.26,Bark);for(int i=0;i<4;++i){const double a=1.57*i+d.of(-.4,.4),r=d.of(1.8,3.2);b.rod({lean*.8,h*.42,lean*.3},{lean+r*std::cos(a),h*.72,r*std::sin(a)},.12,Bark);}
                for(int i=0;i<11;++i){const double a=2.4*i+d.of(-.5,.5),r=std::sqrt((i+.5)/11)*d.of(3.6,4.6),y=h*(.92-.20*r/4.6)+d.of(-.6,.5),s=d.of(1.3,2.2),f=d.of(.55,.8),k=d.of(.8,1.15),t=d.of(0,3);b.put(Oval,{lean+r*std::cos(a),y,lean*.4+r*std::sin(a)},{s,s*f,s*k},SeaCrown,t);}}
            else if(kind==1){const double h=d.of(8,13),lean=d.of(1,2.6);const P top{lean,h,0};b.tube({0,-.3,0},{lean*.15,h*.55,0},top,.17,Bark);const int n=13;for(int i=0;i<n;++i){const double a=2*M_PI*i/n+d.of(-.15,.15),l=d.of(2.6,3.5),fall=d.of(.15,.85);P x{std::cos(a)*std::cos(fall),std::sin(.35-fall),std::sin(a)*std::cos(fall)};x=x.unit();for(int k=0;k<2;++k){const P u=(x-P{0,k*.55,0}).unit(),c=top+x*(l*.42)+(k?x*(l*.36)+u*(l*.30):P{0,0,0});Solid& s=b.put(Oval,c,{l*(k?.36:.46),.07,k?.30:.42},SeaCrown);s.u=u;s.w=u.cross({0,1,0}).unit();s.v=s.w.cross(u);}}}
            else if(kind==2){for(int i=0;i<9;++i){const double a=.7*i+d.of(-.2,.2),r=d.of(1.1,2.3);b.tube({r*std::cos(a),-1.4,r*std::sin(a)},{r*.7*std::cos(a),1.2,r*.7*std::sin(a)},{0,2.,0},.06,Bark);}b.rod({0,1.8,0},{.2,3.6,0},.15,Bark);for(int i=0;i<8;++i){const double a=2.4*i,r=std::sqrt((i+.5)/8)*2.6,y=4.2-.12*r*r+d.of(-.3,.3),s=d.of(1.,1.6),t=d.of(0,3);b.put(Oval,{r*std::cos(a),y,r*std::sin(a)},{s,s*.66,s*.9},SeaCrown,t);}}
            else{const double h=d.of(11,15);b.rod({0,-.3,0},{.2,h*.93,0},.18,Bark);for(int i=0;i<9;++i){const double t=i/8.,y=h*(.28+.70*t),r=(1.9*(1-t)+.35)*d.of(.75,1.2),a=2.4*i,x=.5*r*std::cos(a),z=.5*r*std::sin(a),s=d.of(0,3);b.put(Oval,{x,y,z},{r,h*.085,r*.85},SeaCrown,s);}}
            tree.push_back(q.kit.lib.f.add(b.take()));}
        for(int v=0;v<5;++v){for(int i=0;i<9;++i){const double a=2.4*i+d.of(-.4,.4),r=1.5+std::sqrt((i+.3)/9)*8.6,s=d.of(.72,1.22),yaw=d.of(0,6.28),k=d.of(0,1);const int t=v==4?(k<.8?5:3):v==3?(k<.75?3+int(k*2.6):0):k<.62?int(k*4.8):k<.78?6:3+int((k-.78)*9);b.place(tree[size_t(std::min(t,6))],{r*std::cos(a),0,r*std::sin(a)},yaw,s,s,s);}grove.push_back(q.kit.lib.f.add(b.take()));}
    }
    void plant(int part,double x,double y,double z){if(!leafy)return;const double yaw=d.of(0,6.28),s=d.of(.82,1.24);b.place(part,{x,y,z},yaw,s,s,s);++crowns;}
    // Landing stages: planks on piles, lamp at the head, boats alongside. They reach out towards -z from the quay.
    void piers(){for(int v=0;v<4;++v){const double L=16+9*v,w=v%2?2.1:1.5;for(double z=0;z<L;z+=.5)b.box(-w,w,1.1,1.2,-z-.47,-z,Timber);for(int s:{-1,1}){b.box(s*(w-.3)-.09,s*(w-.3)+.09,.8,1.1,-L,.5,Timber);for(double z=1.5;z<L;z+=4){const double up=d.odds(.4)?2.1:1.35;b.rod({s*w,-5,-z},{s*w,up,-z},.15,Timber);}}
            b.place(q.post,{w-.35,1.2,-L+.8},M_PI);b.box(-w,w,1.2,5,.0,.35,Granite);for(int i=0;i<8;++i)b.box(-w+.3,w-.3,1.0,1.2+.47*(i+1),-.3-.32*(8-i),-.3-.32*(7-i),Granite);for(int s:{-1,1})for(double z=7;z<L-3;z+=11)if(d.odds(.8)){const int k=int(d.of(0,1.999));const double e=d.of(-.06,.06);q.boat(s*(w+1.7),-z,M_PI/2+e,k);}if(v>1)b.place(q.use.thing[ShoreUse::Nets],{0,1.2,-L*.5});pier.push_back(q.kit.lib.f.add(b.take()));}}
    // ---- houses, each with the ground it takes
    struct Plot {V c,u,v;double a,e;};std::vector<Plot> plots;const std::vector<V>* rim_=nullptr;std::vector<Spot> spots;double edge_=3.4;
    bool room(const Plot& p)const{
        for(int i:{-1,1})for(int j:{-1,1}){const V c{p.c.x+p.u.x*p.a*i+p.v.x*p.e*j,p.c.z+p.u.z*p.a*i+p.v.z*p.e*j};if(!in(*rim_,c)||gap(*rim_,c)<edge_)return false;}
        for(const Spot& s:spots){const double x=s.x-p.c.x,z=s.z-p.c.z,u=std::max(0.,std::abs(x*p.u.x+z*p.u.z)-p.a),v=std::max(0.,std::abs(x*p.v.x+z*p.v.z)-p.e);if(std::hypot(u,v)<s.r+3.2)return false;}
        for(const Plot& o:plots){const double x=o.c.x-p.c.x,z=o.c.z-p.c.z;if(std::hypot(x,z)>std::hypot(o.a,o.e)+std::hypot(p.a,p.e))continue;bool apart=false;const V ax[4]={p.u,p.v,o.u,o.v};for(const V& n:ax){const double r=p.a*std::abs(n.x*p.u.x+n.z*p.u.z)+p.e*std::abs(n.x*p.v.x+n.z*p.v.z)+o.a*std::abs(n.x*o.u.x+n.z*o.u.z)+o.e*std::abs(n.x*o.v.x+n.z*o.v.z);if(std::abs(x*n.x+z*n.z)>r-.25){apart=true;break;}}if(!apart)return false;}
        return true;}
    bool house(V front,V into,double wide,double deep,double high){
        const V t{into.z,-into.x};const Plot p{{front.x+into.x*deep/2,front.z+into.z*deep/2},t,into,wide/2,deep/2};if(!room(p))return false;plots.push_back(p);
        double more=0;for(const Spot& s:spots)more=std::max(more,std::exp(-std::max(0.,std::hypot(s.x-p.c.x,s.z-p.c.z)-s.r-8)/42));high=.8+3.3*std::round((std::min(41.,high*(1+1.1*more)+7*more)-.8)/3.3);      // higher towards the towers
        const double spin=std::atan2(into.x,into.z);Lot l;l.plan=true;l.at={4016+std::round(front.x*4+400*q.count),0,-2472+std::round(front.z*4)};l.low=-.3;l.wide=wide;l.deep=deep;l.high=high;l.epoch=int(d.of(0,4.999));l.seed=unsigned(d.next()>>33);l.use=d.odds(more>.3?.85:.55)?1:0;
        const auto c=q.kit.at(l,{p.c.x,deck,p.c.z},spin);b.copies.insert(b.copies.end(),c.begin(),c.end());++homes;return true;}
    // A terraced garden in place of a house: three steps of earth behind stone walls, stairs in the middle, trees
    bool terrace(V front,V into,double wide,double deep){
        const V t{into.z,-into.x};const Plot p{{front.x+into.x*deep/2,front.z+into.z*deep/2},t,into,wide/2,deep/2};if(!room(p))return false;plots.push_back(p);const P at=b.at;const double yaw=b.yaw;b.at=at+b.turn({p.c.x,0,p.c.z});b.yaw=yaw+std::atan2(into.x,into.z);const double e=deep/3;
        for(int k=0;k<3;++k){const double z=-deep/2+e*k,y=deck+.6+1.5*k;b.box(-wide/2,wide/2,deck-.3,y,z,deep/2,Ashlar);for(int s:{-1,1}){const double a=s<0?-wide/2+.3:.9,c=s<0?-.9:wide/2-.3;b.box(a,c,deck,y+.05,z+.3,z+e-.02,SeaGarden);if(c-a>1)b.bed(a+.1,c-.1,y+.06,z+.4,z+e-.1,1.1,30,.6,.8);const double x=d.of(a,c),g=d.of(0,1);if(g<.8)plant(tree[size_t(g<.45?int(g*6.6):g<.65?3+int((g-.45)*9):6)],x,y,z+e*.5);}
            for(int j=0;j<4;++j)b.box(-.8,.8,deck,y-1.5*(3-j)/4.,z-.32*(4-j),z-.32*(3-j)+.01,Granite);}
        b.at=at;b.yaw=yaw;open+=wide*deep*.85;return true;}
    double gardens=.13;int masses_=0;
    // A row along a line that runs like the rim. outward: fronts look to the rim, bodies lie behind them; else fronts look inwards.
    void bracket(V p,V into){const P at=b.at;const double yaw=b.yaw;b.at=at+b.turn({p.x,deck,p.z});b.yaw=yaw+std::atan2(-into.x,-into.z);      // an iron arm on a plate in the wall, a hooded lamp at its end, 3.4 m over the lane
        b.box(-.09,.09,3.35,3.95,-.12,.05,Dark);b.rod({0,3.85,0},{0,3.85,.72},.022,Dark);b.rod({0,3.42,.03},{0,3.83,.5},.014,Dark);b.rod({0,3.85,.72},{0,3.7,.72},.014,Dark);Houses2::hood(b,{0,3.45,.72},.14);b.at=at;b.yaw=yaw;}
    void row(const std::vector<V>& p,bool outward,double lo,double hi,int alley){
        const size_t n=p.size();const auto dir=[&](size_t i){const V a=p[i%n],c=p[(i+1)%n];const double l=std::max(1e-9,std::hypot(c.x-a.x,c.z-a.z));return V{(c.x-a.x)/l,(c.z-a.z)/l};};double wave=d.of(0,6);
        for(size_t i=0;i<n;++i){const V a=p[i],c=p[(i+1)%n],t=dir(i),before=dir(i+n-1),after=dir(i+1),in_{-t.z,t.x};const double l=std::hypot(c.x-a.x,c.z-a.z);const auto need=[&](V u,V v){const double s=std::atan2(cross(u,v),u.x*v.x+u.z*v.z);const double k=outward?s:-s;return k>0?D*std::tan(std::min(k,1.4)/2):0.;};
            double from=need(before,t)+.15;const double to=l-need(t,after)-.15;if(alley>0&&int(i)%alley==0)from+=3.6;const V into=outward?in_:V{-in_.x,-in_.z};
            for(double s=from;s<to-5.4;){double w=d.of(6,15.5);if(to-s-w<6.3)w=std::min(20.,to-s);wave+=.35;const double back=d.of(0,.9),own=d.of(-.32,.32),g=d.of(0,1),h=.8+3.3*std::round(std::clamp(lo+(hi-lo)*(.5+.32*std::sin(wave)+own),lo,hi)),m=s+w/2;
                if(g>1-gardens&&w>8&&terrace({a.x+t.x*m,a.z+t.z*m},into,w-.4,D-1)){s+=w;continue;}
                if(g<.05||house({a.x+t.x*m+into.x*back,a.z+t.z*m+into.z*back},into,w-(g>.88?.6:0),D-1,h)){if(!(g<.05)&&skin::rnd(int(i)*331+int(s*4),int(n),89)<.5)bracket({a.x+t.x*(m+w*.31)+into.x*back,a.z+t.z*(m+w*.31)+into.z*back},into);s+=w;}else s+=3.1;}}}
    // Level stretches of a region: for every strip of z the pieces of x inside it. all: whatever any part of the strip covers; else only what all of it covers. Tower spots are left out if asked.
    std::vector<std::array<double,4>> strips(const std::vector<V>& p,double step,bool all,bool cut=false)const{
        std::vector<std::array<double,4>> r;if(p.size()<3)return r;double lo=1e18,hi=-1e18;for(V a:p){lo=std::min(lo,a.z);hi=std::max(hi,a.z);}const int n=std::max(1,int(std::ceil((hi-lo)/step)));const double h=(hi-lo)/n;
        for(int i=0;i<n;++i){const double z0=lo+h*i,z1=z0+h;std::vector<std::pair<double,double>> now;bool first=true;for(int k=0;k<5;++k){const double z=z0+h*(k+.02)/4.04;std::vector<double> x;for(size_t j=0;j<p.size();++j){const V a=p[j],c=p[(j+1)%p.size()];if((a.z>z)!=(c.z>z))x.push_back(a.x+(c.x-a.x)*(z-a.z)/(c.z-a.z));}std::sort(x.begin(),x.end());std::vector<std::pair<double,double>> s;for(size_t j=0;j+1<x.size();j+=2)s.push_back({x[j],x[j+1]});
                if(all)now.insert(now.end(),s.begin(),s.end());else if(first)now=s;else{std::vector<std::pair<double,double>> both;for(auto& a:now)for(auto& c:s){const double u=std::max(a.first,c.first),v=std::min(a.second,c.second);if(v>u)both.push_back({u,v});}now=both;}first=false;}
            std::sort(now.begin(),now.end());std::vector<std::pair<double,double>> out;for(auto& a:now)if(!out.empty()&&a.first<=out.back().second+.01)out.back().second=std::max(out.back().second,a.second);else out.push_back(a);
            if(cut)for(const Spot& s:spots){const double z=std::clamp(s.z,z0,z1)-s.z,R=s.r+2.5;if(std::abs(z)>=R)continue;const double w=std::sqrt(R*R-z*z);std::vector<std::pair<double,double>> rest;for(auto& a:out){if(a.second<=s.x-w||a.first>=s.x+w){rest.push_back(a);continue;}if(a.first<s.x-w)rest.push_back({a.first,s.x-w});if(a.second>s.x+w)rest.push_back({s.x+w,a.second});}out=rest;}
            for(auto& a:out)r.push_back({a.first,a.second,z0,z1});}
        return r;}
    static V middle(const std::vector<V>& p,double& room){V best{0,0};room=-1;double x0=1e18,x1=-1e18,z0=1e18,z1=-1e18;for(V a:p){x0=std::min(x0,a.x);x1=std::max(x1,a.x);z0=std::min(z0,a.z);z1=std::max(z1,a.z);}for(int i=0;i<=40;++i)for(int j=0;j<=40;++j){const V a{x0+(x1-x0)*i/40,z0+(z1-z0)*j/40};if(!in(p,a))continue;const double g=gap(p,a);if(g>room+1e-6){room=g;best=a;}}return best;}
    // A planted strip along a line: kerb, soil, a bed for the planter, trees every few metres
    void hedge(V a,V c,double wide,double every,bool big){
        const double l=std::hypot(c.x-a.x,c.z-a.z);if(l<4||wide<1.2)return;const V t{(c.x-a.x)/l,(c.z-a.z)/l},m{(a.x+c.x)/2,(a.z+c.z)/2};const Plot p{m,t,{-t.z,t.x},l/2,wide/2};const double keep=edge_;edge_=1.;const bool ok=room(p);edge_=keep;if(!ok)return;
        const P at=b.at;const double yaw=b.yaw;b.at=at+b.turn({m.x,0,m.z});b.yaw=yaw+std::atan2(-t.z,t.x);for(int e:{-1,1}){b.box(-l/2,l/2,deck-.3,deck+.34,e>0?wide/2-.22:-wide/2,e>0?wide/2:-wide/2+.22,Granite);b.box(e>0?l/2-.22:-l/2,e>0?l/2:-l/2+.22,deck-.3,deck+.34,-wide/2+.22,wide/2-.22,Granite);}b.box(-l/2+.22,l/2-.22,deck-.3,deck+.27,-wide/2+.22,wide/2-.22,SeaGarden);b.bed(-l/2+.3,l/2-.3,deck+.28,-wide/2+.3,wide/2-.3,1.2,30,.6,.7);open+=l*wide;
        const int n=std::max(1,int(l/every));for(int i=0;i<n;++i){const double x=-l/2+l*(i+.5)/n+d.of(-1,1),k=d.of(0,1);const int kind=big?(k<.6?int(k*5):k<.85?3+int((k-.6)*8):6):(k<.5?3+int(k*4):k<.85?int((k-.5)*8.5):6);plant(tree[size_t(std::min(kind,6))],x,deck+.3,0);}b.at=at;b.yaw=yaw;}
    // A park: one green ground with winding paths, a pond where there is room, groves with clearings between them
    void park(const std::vector<V>& p){
        if(p.empty())return;double got=0;for(const auto& s:strips(p,6,false,true)){const double w=s[1]-s[0];if(w<1.5)continue;b.box(s[0],s[1],deck-.3,deck+.13,s[2]-.01,s[3]+.01,SeaGarden);if(w>4)b.bed(s[0]+.5,s[1]-.5,deck+.14,s[2]+.2,s[3]-.2,1.4,40,.6,.7);got+=w*(s[3]-s[2]);}open+=got;if(got<60)return;
        double room_;const V m=middle(p,room_);std::vector<V> way;const int paths=got>9000?4:got>2500?2:1;for(int k=0;k<paths;++k){const size_t i=size_t(d.next()%p.size()),j=(i+p.size()/2+size_t(d.next()%std::max<size_t>(1,p.size()/4)))%p.size();const double bow=d.of(-.3,.3);const V a=p[i],c=p[j];const V o{(a.x+c.x)/2-(c.z-a.z)*bow+(m.x-(a.x+c.x)/2)*.5,(a.z+c.z)/2+(c.x-a.x)*bow+(m.z-(a.z+c.z)/2)*.5};
            const double l=std::hypot(c.x-a.x,c.z-a.z);const int n=std::max(3,int(l*1.15/5));V last=a;for(int s=1;s<=n;++s){const double t=double(s)/n,w=1-t;const V e{w*w*a.x+2*w*t*o.x+t*t*c.x,w*w*a.z+2*w*t*o.z+t*t*c.z};const V u{e.x-last.x,e.z-last.z};const double g=std::hypot(u.x,u.z);const V x{(e.x+last.x)/2,(e.z+last.z)/2};if(g>.1&&in(p,x)){b.put(Box,{x.x,deck-.05,x.z},{g/2+.7,.22,1.4},Pave,std::atan2(-u.z,u.x));way.push_back(x);}last=e;}}
        V pond{1e9,1e9};double pool=0;if(room_>17){pool=std::min(room_*.42,24.);const double a=d.of(0,6.28),r=room_*.3;pond={m.x+r*std::cos(a),m.z+r*std::sin(a)};bool ok=true;for(const Spot& s:spots)ok=ok&&std::hypot(s.x-pond.x,s.z-pond.z)>s.r+pool+4;if(ok){b.drum(pond.x,pond.z,deck-.2,deck+.19,pool,pool*.78,Dark);b.ring(pond.x,pond.z,deck-.2,deck+.34,pool+.5,pool*.78+.5,.55,Granite);}else pool=0;}
        double x0=1e18,x1=-1e18,z0=1e18,z1=-1e18;for(V a:p){x0=std::min(x0,a.x);x1=std::max(x1,a.x);z0=std::min(z0,a.z);z1=std::max(z1,a.z);}const double box=(x1-x0)*(z1-z0);std::vector<V> stood;const auto free=[&](V a,double r){if(!in(p,a)||gap(p,a)<r*.55)return false;for(const Spot& s:spots)if(std::hypot(s.x-a.x,s.z-a.z)<s.r+r)return false;if(std::hypot(pond.x-a.x,pond.z-a.z)<pool+r*.7)return false;for(V w:way)if(std::hypot(w.x-a.x,w.z-a.z)<1.5+r*.62)return false;for(V o:stood)if(std::hypot(o.x-a.x,o.z-a.z)<r*1.5)return false;return true;};
        const int big=int(box/230),small=int(box/45);for(int i=0;i<big;++i){const double x=d.of(x0,x1),z=d.of(z0,z1);const int k=int(d.of(0,pool>0&&std::hypot(x-pond.x,z-pond.z)<pool+22?4.999:3.999));if(skin::noise(x/34+q.count,z/34,77)<.36||!free({x,z},9.6))continue;stood.push_back({x,z});plant(grove[size_t(k)],x,deck+.1,z);}
        for(int i=0;i<small;++i){const double x=d.of(x0,x1),z=d.of(z0,z1);const int k=int(d.of(0,6.999));if(!free({x,z},4.4))continue;stood.push_back({x,z});plant(tree[size_t(k)],x,deck+.1,z);}}
    // ---- the whole island. rings: how many pairs of rows before the park begins (-1: to the end)
    Isle make(std::vector<V> rim,int level,int rings,std::vector<Spot> towers={},double shore=.35){
        if(area(rim)<0)std::reverse(rim.begin(),rim.end());++q.count;Isle o;o.level=level;o.rim=rim;rim_=&o.rim;spots=std::move(towers);plots.clear();const size_t n=rim.size();o.land=area(rim);land+=o.land;double x0=1e18,x1=-1e18,z0=1e18,z1=-1e18;for(V a:rim){o.reach=std::max(o.reach,std::hypot(a.x,a.z));x0=std::min(x0,a.x);x1=std::max(x1,a.x);z0=std::min(z0,a.z);z1=std::max(z1,a.z);}o.length=x1-x0;o.wide=z1-z0;
        const bool tiny=o.reach<62;const double walk=tiny?5.2:11.;edge_=tiny?3.:4.2;
        // Quays, and a walk under trees along them
        for(size_t i=0;i<n;++i){const V a=rim[i],c=rim[(i+1)%n];const double l=std::hypot(c.x-a.x,c.z-a.z);if(l<1)continue;const V t{(c.x-a.x)/l,(c.z-a.z)/l},in_{-t.z,t.x};const double yaw=std::atan2(in_.x,in_.z);const int k=std::max(1,int(std::lround(l/47)));
            const auto at=[&](double s,double inward,double y)->P{return {a.x+t.x*s+in_.x*inward,y,a.z+t.z*s+in_.z*inward};};
            for(int j=0;j<k;++j){const double s=l*(j+.5)/k,w=l/k,e=w/47;const bool full=w>34,low=full&&d.odds(shore),steps=!low&&w>24&&d.odds(.3);const int sort=int(d.of(0,2.999)),other=int(d.of(0,2.999));b.place(low?q.store[sort]:steps?q.stairs[sort%2]:q.wall[sort+(other>1)],at(s,0,0),yaw,e);
                if(low){b.place(q.landing[other],at(s,-4.4,0),yaw,e);if(d.odds(.7)){const double u=d.of(-7,7);const int kind=d.odds(.75)?int(d.of(0,1.999)):2;const P m=at(s+u,-7,0);q.boat(m.x,m.z,yaw,kind);}if(d.odds(.4)){const double u=d.of(-12,12);const P m=at(s+u,-2.4,0);q.goods(m.x,m.z,yaw,Quarters::land);}}
                else if(w>12&&d.odds(.45)){const double u=d.of(-.3,.3)*w;const P m=at(s+u,-2.1,0);q.boat(m.x,m.z,yaw,0);}
                if(level==0&&!tiny&&!low&&!steps&&w>24&&leafy&&d.odds(.38)){      // a shore that is left to the mangroves: mud held by stones, stilt roots in the water
                    const double in2=-3.1;const P m=at(s,in2,0);b.put(Box,{m.x,-1.5,m.z},{w*.44,1.35,2.9},SeaGarden,std::atan2(-t.z,t.x));for(double u=-.40;u<.41;u+=.135){const double off=d.of(-5.2,-1.6),v=d.of(-1,1);const P p=at(s+u*w+v,off,-.1);plant(tree[5],p.x,p.y,p.z);}open+=w*.88*5.8;land+=w*.88*5.8;}
                if(w>15)for(double u:{-.28,.2}){const double v=d.of(-1,1);b.place(q.post,at(s+u*w+v,1.3,deck),yaw);}else if(w>8)b.place(q.post,at(s,1.3,deck),yaw);if(w>15&&d.odds(.55)){const double u=d.of(-.4,.4)*w,v=d.of(2.3,3.);const P m=at(s+u,v,deck);q.goods(m.x,m.z,yaw,deck);}if(w>24&&d.odds(.2)){const double u=d.of(-4,4);const P m=at(s+u,2.7,deck);b.place(q.rack,m,yaw);}
                if(!tiny&&w>13)for(double u:{-.245,.245}){const P p=at(s+(u-.20)*w,5.7,0),m=at(s+(u+.20)*w,5.7,0);hedge({p.x,p.z},{m.x,m.z},3.4,7.,false);}}}
        // Ground, in flat strips up to the quays
        for(const auto& s:strips(inset(rim,8),8,true))b.box(s[0],s[1],-7,deck-.012,s[2]-.02,s[3]+.02,Pave);
        // Towers first, then streets that follow the rim: a row to the water, a garden court behind it, a row to the inner lane
        for(const Spot& s:spots){if(s.part>=0)b.place(s.part,{s.x,deck-1,s.z},s.yaw);else if(s.high>0){const double w=s.r*1.32,k=d.of(.82,1.);while(q.next_%SeaTowers::All==SeaTowers::Cistern&&++masses_%2)++q.next_;q.mass(q.next_++,s.x,s.z,w,w*k,deck,s.high);}}
        static const double low[4]={1.6,2.6,4.2,5.8},high[4]={5.2,7.8,10.2,11.8};double off=walk;int pairs=0;std::vector<std::vector<V>> lanes_;std::vector<V> left=inset(rim,off);
        while(!left.empty()&&(rings<0||pairs<rings)){double wide;middle(left,wide);if(wide<8)break;const double court=(level<2?12.:10.)+d.of(-1,3.);
            row(left,true,low[level],high[level],3);const auto back=inset(rim,off+2*D+court);if(!back.empty()&&wide>2*D+court+3){row(back,false,low[level]*.9,high[level]*.82,3);
                const auto mid=inset(rim,off+D+court/2);for(size_t i=0;i<mid.size();++i){const V a=mid[i],c=mid[(i+1)%mid.size()];const double l=std::hypot(c.x-a.x,c.z-a.z);if(l>9)hedge({a.x+(c.x-a.x)*3.2/l,a.z+(c.z-a.z)*3.2/l},{c.x-(c.x-a.x)*3.2/l,c.z-(c.z-a.z)*3.2/l},court-2.2,8.5,true);}
                const double lane=d.of(4.6,7.);off+=2*D+court+lane;}else off+=D+3.2;
            ++pairs;lanes_.push_back(inset(rim,off-.8));left=inset(rim,off);for(size_t i=0;i<left.size();++i){const V a=left[i],c=left[(i+1)%left.size()];const Plot p{{(a.x+c.x)/2,(a.z+c.z)/2},{1,0},{0,1},.3,.3};if(d.odds(.7)&&room(p))b.place(q.post,{p.c.x,deck,p.c.z},std::atan2(a.z-c.z,c.x-a.x));}}
        for(const auto& line:lanes_){const size_t n=line.size();double rest=9;for(size_t i=0;i<n;++i){const V a=line[i],c=line[(i+1)%n];const double l=std::hypot(c.x-a.x,c.z-a.z);if(l<1e-6)continue;for(double s=rest;;s+=18){if(s>=l){rest=s-l;break;}const Plot p{{a.x+(c.x-a.x)*s/l,a.z+(c.z-a.z)*s/l},{1,0},{0,1},.25,.25};if(room(p))b.place(q.post,{p.c.x,deck,p.c.z},std::atan2(a.z-c.z,c.x-a.x));}}}      // lanes: a post every 18 m
        // Round every tower's foot: a market, stairs up to its doors, trees
        for(const Spot& s:spots){const double R=s.r+4.4;const int m=int(2*M_PI*R/7.2);for(int i=0;i<m;++i){const double a=2*M_PI*i/m,g=d.of(0,1);const V c{s.x+R*std::cos(a),s.z+R*std::sin(a)};const Plot p{c,{-std::sin(a),std::cos(a)},{std::cos(a),std::sin(a)},1.4,1.1};if(!room(p)||g>.8)continue;if(g<.38)b.place(q.use.thing[ShoreUse::Stall],{c.x,deck,c.z},M_PI/2-a);else if(g<.5)b.place(q.use.thing[ShoreUse::Baskets],{c.x,deck,c.z},a);else if(g<.72){b.drum(c.x,c.z,deck-.2,deck+.42,1.3,1.3,Granite);b.drum(c.x,c.z,deck-.2,deck+.45,1.1,1.1,SeaGarden);plant(tree[size_t(int(g*1000)%7)],c.x,deck+.3,c.z);open+=5;}else b.place(q.post,{c.x,deck,c.z},a);}}
        park(left);
        // Circles that cover it
        if(o.reach>430){const double g=150;for(double x=x0+g/2;x<x1+g/2;x+=g)for(double z=z0+g/2;z<z1+g/2;z+=g){bool any=false;for(int i=-1;i<=1&&!any;++i)for(int j=-1;j<=1&&!any;++j)any=in(rim,{x+i*g*.42,z+j*g*.42});if(any)o.foot.push_back({x,z,g*.72});}}      // large ones: many small circles, so that their harbours stay free for others
        else if(o.length<1.45*o.wide&&o.length>.69*o.wide){const double cx=(x0+x1)/2,cz=(z0+z1)/2;double r=0;for(V a:rim)r=std::max(r,std::hypot(a.x-cx,a.z-cz));o.foot.push_back({cx,cz,r*.985});}
        else{const bool along=o.length>o.wide;const int k=std::max(2,int(std::ceil(1.9*(along?o.length/o.wide:o.wide/o.length))));const auto fine=smooth(rim,8);for(int i=0;i<k;++i){const double u0=along?x0+(x1-x0)*i/k:z0+(z1-z0)*i/k,u1=u0+(along?(x1-x0):(z1-z0))/k;double a0=1e18,a1=-1e18;for(const V& a:fine){const double u=along?a.x:a.z,v=along?a.z:a.x;if(u>=u0-4&&u<=u1+4){a0=std::min(a0,v);a1=std::max(a1,v);}}if(a1<a0)continue;const double cu=(u0+u1)/2,cv=(a0+a1)/2,r=std::hypot((u1-u0)/2,(a1-a0)/2)*.93;o.foot.push_back(along?Isle::Foot{cu,cv,r}:Isle::Foot{cv,cu,r});}}
        o.part=q.kit.lib.f.add(b.take());rim_=nullptr;return o;}
};
}
