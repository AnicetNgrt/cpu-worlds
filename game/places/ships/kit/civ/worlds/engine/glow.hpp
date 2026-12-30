#pragma once
// Glowing things of the city: neon tubes on a housing, a painted board with its own lamps, a light box. Screens: screen.hpp. Holograms: holo.hpp.
// Every one gives surface, own light and housing for a ray, and a list of spots for the shared lamp source, computed from the same luminances.
// Own light in the engine's unit: white under 250 lux = 1, so 1 cd/m2 = pi/250. Script is invented: strokes by rule, no letters.
// Near: tubes, holders, ink. Once they are finer than a pixel their light goes over into its blurred sum on the housing, then into the mean.
// Axes of a sign: y up, wall z = 0, street z > 0. Blade signs stand square to the wall and show both faces, x < 0 and x > 0.
#include "metal.hpp"
#include "wood.hpp"
#include <map>
#include <memory>
#include <mutex>
#include <vector>
namespace civ::glow {
using namespace wall::part;using wall::sq_;
constexpr double unit_=3.14159265358979/250;
inline double lum(P c){return .2126*c.x+.7152*c.y+.0722*c.z;}
inline P even(P c){return c*(1/lum(c));}                          // the colour at luminance 1
inline P times(P a,P b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
struct Shine {double t=1e30;P flat{0,0,1},normal{0,0,1},colour{.5,.5,.5},glow;double rough=.6,metal=0;};
// One spot for the shared source. power: cd/250 per colour; aim, edge, full as LampLight::Lamp; reach: metres.
struct Spot {P at,power,aim{0,-1,0};double size=.1,edge=-1,full=-.99,reach=60;};
struct Panel {P c,right,up,out;P into(P p)const{const P q=p-c;return {q.dot(right),q.dot(up),q.dot(out)};}P turn(P d)const{return {d.dot(right),d.dot(up),d.dot(out)};}P back(P d)const{return right*d.x+up*d.y+out*d.z;}};
// A stroke in the plane of a sign: straight, or an arc of a circle (x0,y0 centre, x1 radius, a0..a1).
struct Stroke {
    bool arc=false;double x0=0,y0=0,x1=0,y1=0,a0=0,a1=0;int tint=0,tube=0,wide=0;
    double length()const{return arc?x1*(a1-a0):std::hypot(x1-x0,y1-y0);}
    P at(double t)const{if(!arc)return {x0+(x1-x0)*t,y0+(y1-y0)*t,0};const double a=a0+(a1-a0)*t;return {x0+x1*std::cos(a),y0+x1*std::sin(a),0};}
    double off(double x,double y)const{                          // distance to the stroke, exact
        if(!arc){const double a=x1-x0,b=y1-y0,t=std::clamp(((x-x0)*a+(y-y0)*b)/std::max(1e-12,a*a+b*b),0.,1.);return std::hypot(x-x0-a*t,y-y0-b*t);}
        const double m=(a0+a1)/2,q=std::remainder(std::atan2(y-y0,x-x0)-m,2*M_PI),half=(a1-a0)/2;if(std::abs(q)<=half)return std::abs(std::hypot(x-x0,y-y0)-x1);const P e=at(q>0?1:0);return std::hypot(x-e.x,y-e.y);}
};
inline Stroke line(double x0,double y0,double x1,double y1,int tint,int tube){Stroke s;s.x0=x0;s.y0=y0;s.x1=x1;s.y1=y1;s.tint=tint;s.tube=tube;return s;}
inline Stroke bow(double x,double y,double r,double a0,double a1,int tint,int tube){Stroke s;s.arc=true;s.x0=x;s.y0=y;s.x1=r;s.a0=a0;s.a1=a1;s.tint=tint;s.tube=tube;return s;}
// Three ways of writing, each from a thing its people handle. A word fills a box w by h around x, y; every stroke is one bent tube, one brush line or one cut.
// Rope: the gorge. A word is a slack line from hold to hold; from it hang cords of unlike length with knots, ending in a hook, a ring or a weight; some are tied together.
inline void rope(std::vector<Stroke>& o,double x,double y,double w,double h,unsigned id,int tint,int& tube){
    const auto r=[&](int k){return rnd(int(id),k,711);};const double top=y+h/2,sag=(.10+.07*r(1))*std::min(w,1.6*h),R=(w*w/4+sag*sag)/(2*sag),half=std::asin(std::min(1.,w/2/R)),cy=top-sag+R,pi=M_PI;
    const auto line_=[&](double a){return cy-std::sqrt(std::max(0.,R*R-(a-x)*(a-x)));};o.push_back(bow(x,cy,R,-pi/2-half,-pi/2+half,tint,tube++));
    const int n=std::clamp(int(std::lround(w/h*(1.7+.9*r(2)))),2,7);double before=0,foot=0;for(int i=0;i<n;++i){
        const double a=x+w*((i+.5+.42*(r(10+i)-.5))/n-.5),t=line_(a),full=t-(y-h/2),len=full*(i%2?.38+.25*r(20+i):.70+.30*r(20+i)),e=.075*h;const int end=int(r(30+i)*3.999);const double low=t-len;const int side=r(40+i)<.5?-1:1;
        if(end==0){o.push_back(line(a,t,a,low+e,tint,tube));o.push_back(side>0?bow(a+e,low+e,e,-pi,0,tint,tube++):bow(a-e,low+e,e,-pi,0,tint,tube++));}
        else if(end==1){o.push_back(line(a,t,a,low+2*e,tint,tube));o.push_back(bow(a,low+e,e,0,2*pi,tint,tube++));}
        else if(end==2){o.push_back(line(a,t,a,low,tint,tube++));o.push_back(line(a-1.5*e,low,a+1.5*e,low,tint,tube++));}
        else o.push_back(line(a,t,a,low,tint,tube++));
        const int knots=len>.55*full?1+(r(50+i)<.45):0;for(int k=0;k<knots;++k){const double q=t-len*(.36+.24*k);o.push_back(line(a-.9*e,q-.35*e,a+.9*e,q+.35*e,tint,tube++));}
        if(i&&r(60+i)<.45){const double g=a-before,q=std::max(foot,low)+.30*h;if(q<t-.16*h&&g>.1*h){const double b=.28*g,Q=(g*g/4+b*b)/(2*b),v=std::asin(std::min(1.,g/2/Q));o.push_back(bow((a+before)/2,q-b+Q,Q,-pi/2-v,-pi/2+v,tint,tube++));}}
        before=a;foot=low;}
}
// Stack: people who build with slabs and beams. Leaning beams on short posts, laid from the ground up; the words grow like walls and never bend.
inline void stack(std::vector<Stroke>& o,double x,double y,double w,double h,unsigned id,int tint,int& tube){
    const auto r=[&](int k){return rnd(int(id),k,712);};const int cols=std::clamp(int(std::lround(w/h*1.25)),1,5);const double c=w/cols;for(int i=0;i<cols;++i){
        const double a=x-w/2+c*(i+.5),b=.36*c;const int rows=2+int(r(1+i)*1.999);const double step=h/rows;for(int k=0;k<rows;++k){const int q=10+i*17+k*5;const double y0=y-h/2+step*k,y1=y0+step*.62,lean=(r(q)-.5)*.35*step,cut=r(q+1)<.35?0:1;
            o.push_back(line(a-b,y1-lean,a+b*(cut?1:.25),y1+lean*(cut?1:.25),tint,tube++));const double p=a+b*(r(q+2)<.5?-.72:.55);o.push_back(line(p,y0,p,y1-.10*step,tint,tube++));if(r(q+3)<.35)o.push_back(line(p+(p>a?-1:1)*b*.95,y0+.05*step,p+(p>a?-1:1)*b*.35,y1-.16*step,tint,tube++));}}
}
// Rings: people of the stations. One broken ring inside the other, read from the inside out; ticks say which gap is meant.
inline void ring(std::vector<Stroke>& o,double x,double y,double w,double h,unsigned id,int tint,int& tube){
    const int n=std::max(1,int(std::lround(w/h)));const double c=w/n,R=.48*std::min(c,h);for(int i=0;i<n;++i){const double a=x-w/2+c*(i+.5);const auto r=[&](int k){return rnd(int(id)+31*i,k,713);};
        for(int k=0;k<3;++k){const double q=R*(1-.33*k),gap=.35+.5*r(k+1)+.25*k,at=2*M_PI*std::floor(r(k+5)*8)/8;if(k==2&&r(9)<.4)continue;o.push_back(bow(a,y,q,at+gap,at+2*M_PI-gap,tint,tube++));if(r(k+12)<.6){const double t=at+M_PI+.8*(r(k+15)-.5);o.push_back(line(a+q*std::cos(t),y+q*std::sin(t),a+(q-.20*R)*std::cos(t),y+(q-.20*R)*std::sin(t),tint,tube++));}}}
}
// Light of a thin glowing line on a plane at distance h: exact for a straight piece that shines like a matt rod. For 1 cd per metre: lux.
struct Piece_ {double x0,y0,x1,y1,l;int tint,tube;};
inline double onPlane(const Piece_& q,double x,double y,double h){
    const double ux=(q.x1-q.x0)/q.l,uy=(q.y1-q.y0)/q.l,a=x-q.x0,b=y-q.y0,s=a*ux+b*uy,p=a*uy-b*ux,r2=p*p+h*h,r=std::sqrt(r2);const auto F=[&](double e){return e/(2*r2*(r2+e*e))+std::atan(e/r)/(2*r2*r);};return h*r*(F(q.l-s)-F(-s));
}
inline std::vector<Piece_> pieces(const std::vector<Stroke>& all){
    std::vector<Piece_> o;for(const Stroke& s:all){const int n=s.arc?std::max(1,int(std::ceil((s.a1-s.a0)/.75))):1;for(int i=0;i<n;++i){const P a=s.at(double(i)/n),b=s.at(double(i+1)/n);Piece_ q{a.x,a.y,b.x,b.y,std::hypot(b.x-a.x,b.y-a.y),s.tint,s.tube};if(q.l>1e-6)o.push_back(q);}}return o;
}
// ---- housings: plain solids with the materials of metal.hpp and wood.hpp
struct Body {
    struct Skin {int mat=Dark;P paint{-1,0,0},glow;double rough=-1;};
    std::vector<Solid> solid;std::vector<Skin> skin;std::unique_ptr<Tree> tree;P lo{1e9,1e9,1e9},hi{-1e9,-1e9,-1e9};unsigned id=1;
    Solid& add(int kind,P c,P h,Skin s,P v={0,1,0},P u={1,0,0}){Solid q;q.kind=kind;q.c=c;q.h=h;q.v=v.unit();q.u=(u-q.v*u.dot(q.v)).unit();q.w=q.u.cross(q.v);q.mat=s.mat;solid.push_back(q);skin.push_back(s);return solid.back();}
    void box(P a,P b,Skin s){add(Box,(a+b)*.5,(b-a)*.5,s);}
    void rod(P a,P b,double r,Skin s){const P d=b-a;add(Cylinder,(a+b)*.5,{r,d.size()/2,r},s,d,std::abs(d.y)>.9*d.size()?P{1,0,0}:P{0,1,0});}
    void cable(P a,P b,double sag,double r,Skin s){                // hanging: a parabola in the upright plane through both ends
        const P m=(a+b)*.5,d=b-a;const double run=std::hypot(d.x,d.z);const P u=run>1e-6?P{d.x/run,0,d.z/run}:P{1,0,0};Solid& q=add(Tube,m-P{0,sag/2,0},{run/2+r*1.5,std::abs(d.y)/2+sag/2+r*1.5,r*1.02},s,{0,1,0},u);
        const double k[8]={-run/2,-d.y/2+sag/2,0,-sag*1.5,run/2,d.y/2+sag/2,r,0};std::copy(k,k+8,q.s);}
    void close(){for(const Solid& q:solid){const P e=q.reach();lo={std::min(lo.x,q.c.x-e.x),std::min(lo.y,q.c.y-e.y),std::min(lo.z,q.c.z-e.z)};hi={std::max(hi.x,q.c.x+e.x),std::max(hi.y,q.c.y+e.y),std::max(hi.z,q.c.z+e.z)};}lo=lo-P{.03,.03,.03};hi=hi+P{.03,.03,.03};tree=std::make_unique<Tree>(solid);}
    bool trace(P o,P d,double from,double far,double pixel,Shine& s,int& which)const{
        Hit h;h.t=far;if(!tree->trace(o,d,from,h))return false;which=h.id;return dress(h,o,d,pixel,s);
    }
    bool dress(const Hit& h,P o,P d,double pixel,Shine& s)const{       // surface of a hit that is already known
        s=Shine{};s.t=h.t;s.flat=h.n;const Solid& q=solid[h.id];const Skin& k=skin[h.id];const double px=std::max(1e-5,h.t*pixel/std::max(.15,std::abs(h.n.dot(d))));const Weather w{.5,.42,.4,.35,{.43,.335,.235}};Surface f;
        if(q.mat==Timber)f=wood::surface(q,o+d*h.t,h.n,px,id*31u+unsigned(h.id),w);else{metal::Use u;u.paint=k.paint;f=metal::surface(q,o+d*h.t,h.n,px,id*31u+unsigned(h.id),w,u);}
        s.normal=f.normal;s.colour=f.colour;s.rough=k.rough>=0?k.rough:f.rough;s.metal=f.metal;s.glow=k.glow;return true;
    }
};
struct Sign {
    Body body;std::vector<Spot> spots;P lo,hi;virtual ~Sign()=default;virtual bool trace(P o,P d,double from,double far,double pixel,Shine& s)const=0;
    void bounds(){lo=body.lo;hi=body.hi;}
};
inline double mix_(double a,double b,double t){return a+(b-a)*t;}
inline double inkAt(double d,double px){return std::clamp(.5-d/std::max(px,.0008),0.,1.);}
inline double plate_(double x,double y,double a,double b,double r){const double p=std::abs(x)-a+r,q=std::abs(y)-b+r;return std::hypot(std::max(p,0.),std::max(q,0.))+std::min(std::max(p,q),0.)-r;}
// Light of all steady tubes of a sign on its sheet, summed once per sign: layer 0 at the tubes' distance (what the sheet gets), then the tubes' own
// light spread over .018, .036 ... metres. The spread layers are scaled to the exact mean, so nothing is lost over the edge of the sheet.
struct Glare {
    struct Layer {int w=0,h=0;std::vector<P> v;P mean;};Layer layer[7];double A=1,B=1;static constexpr double first=.018;
    P get(int k,double x,double y)const{const Layer& l=layer[k];const double u=std::clamp((x/A+1)/2*l.w-.5,0.,l.w-1.),v=std::clamp((y/B+1)/2*l.h-.5,0.,l.h-1.);const int i=std::min(int(u),l.w-2),j=std::min(int(v),l.h-2);const double a=u-i,b=v-j;const P* q=&l.v[size_t(j)*l.w+i];return mix(mix(q[0],q[1],a),mix(q[l.w],q[l.w+1],a),b);}
    P spread(double x,double y,double h)const{const double e=std::clamp(std::log2(std::max(h,first)/first),0.,5.);const int k=std::min(4,int(e));return mix(get(k+1,x,y),get(k+2,x,y),e-k);}
    template<class F> void fill(double a,double b,double near_,P whole,F light){A=a;B=b;for(int k=0;k<7;++k){Layer& l=layer[k];const double h=k?first*std::pow(2.,k-1):near_,step=.6*h;l.w=std::max(4,int(std::ceil(2*A/step)));l.h=std::max(4,int(std::ceil(2*B/step)));l.v.resize(size_t(l.w)*l.h);P sum{0,0,0};for(int j=0;j<l.h;++j)for(int i=0;i<l.w;++i){const P c=light(A*(2*(i+.5)/l.w-1),B*(2*(j+.5)/l.h-1),h);l.v[size_t(j)*l.w+i]=c;sum=sum+c;}l.mean=sum*(1./l.v.size());
        if(k){const double f=lum(whole)/std::max(1e-9,lum(l.mean));for(P& c:l.v)c=c*f;l.mean=l.mean*f;}}}
};
// One value per sign number, made once and kept; only things that do not change with time go in here.
template<class T,class F> std::shared_ptr<const T> kept(unsigned id,F make){static std::mutex lock;static std::map<unsigned,std::shared_ptr<const T>> all;std::lock_guard<std::mutex> hold(lock);auto& e=all[id];if(!e)e=make();return e;}
// ---- 1. Cookshop: blade sign of bent tubes. A bowl with steam over a column of script. Housing of painted sheet, transformer on top, holders, caps.
struct Tubes final:Sign {
    static constexpr double A=.42,B=1.16,T=.065,D=.042,R=.0062;     // half width, half height, half depth; tube in front of the sheet; its radius
    static constexpr double mid=.86;double time;std::vector<Stroke> stroke;std::vector<Piece_> piece;std::vector<double> level;Panel face[2];P tint[3],mean,moving;double candela[3];std::shared_ptr<const Glare> glare;std::vector<Piece_> restless;size_t holders=0;
    // A tired tube: steady for seconds, then a short stammer. dead: one that nobody has replaced.
    static bool steady(unsigned id,int tube){const double r=rnd(int(id),tube,702);return r<.05||r>.13;}
    static double alive(unsigned id,int tube,double t){const double r=rnd(int(id),tube,702);if(r<.05)return 0;if(r>.13)return 1;const double slow=noise(t/3.1,tube,703);if(slow<.56)return .9;return rnd(int(std::floor(t*17)),tube,704)<.45?.12:.8;}
    Tubes(unsigned id,double now):time(now){
        body.id=id;const P red{1.,.018,.004},ice{.42,.80,1.},green{.05,1.,.30};tint[0]=even(red);tint[1]=even(ice);tint[2]=even(id%3==1?P{1.,.27,.02}:green);
        const double cd[3]={620,900,700};for(int i=0;i<3;++i)candela[i]=cd[i]*2*R;                                          // cd per metre of tube, seen from the front
        int n=0;const double by=.62;stroke.push_back(bow(0,by,.25,M_PI*1.04,M_PI*1.96,0,n));stroke.push_back(line(-.31,by+.012,.31,by+.012,0,n++));stroke.push_back(line(-.10,by-.285,.10,by-.285,0,n++));
        for(int k=-1;k<2;++k){const double x=.13*k,y=by+.09+.02*(k==0);stroke.push_back(bow(x+.045,y+.055,.055,M_PI*.62,M_PI*1.38,1,n));stroke.push_back(bow(x-.045,y+.150,.055,-M_PI*.38,M_PI*.38,1,n++));}
        for(int k=0;k<3;++k)rope(stroke,0,.02-.40*k,.60,.31,id*7+unsigned(k),0,n);stroke.push_back(line(-.30,-1.06,.30,-1.06,2,n++));stroke.push_back(line(-.30,-1.025,.12,-1.025,2,n++));
        level.resize(size_t(n));for(int i=0;i<n;++i)level[size_t(i)]=alive(id,i,now);piece=pieces(stroke);
        P sum{0,0,0};double w=0;for(const Piece_& q:piece){sum=sum+tint[q.tint]*(candela[q.tint]*q.l*level[size_t(q.tube)]);w+=q.l;}mean=sum*(1/(4*A*B));
        for(const Piece_& q:piece)if(!steady(id,q.tube)){restless.push_back(q);moving=moving+tint[q.tint]*(candela[q.tint]*q.l*level[size_t(q.tube)]/(4*A*B));}
        glare=kept<Glare>(id,[&]{auto g=std::make_shared<Glare>();g->fill(A,B,D,mean-moving,[&](double x,double y,double h){return sum_(piece,x,y,h,[&](const Piece_& q){return steady(id,q.tube);});});return g;});
        const Body::Skin sheet{Hull,id%2?P{.050,.085,.080}:P{.085,.040,.035}},rim{Dark},iron{Dark},box{Hull,{.17,.18,.165}},clay{Hull,{.50,.46,.38},{},.35},rubber{Dark,{.02,.02,.021},{},.6};
        body.box({-T,-B,mid-A},{T,B,mid+A},sheet);                   // solid 0: the sheet housing
        const double e=.013,o=T+.017;for(double y:{-B,B})body.box({-o,y-e,mid-A-e},{o,y+e,mid+A+e},rim);for(double z:{mid-A,mid+A})body.box({-o,-B,z-e},{o,B,z+e},rim);
        for(double y:{-.78,.80}){body.rod({0,y,-.02},{0,y,mid-A},.021,iron);body.box({-.07,y-.10,0},{.07,y+.10,.012},iron);for(double b:{-.07,.07})body.rod({.045,y+b,.010},{.045,y+b,.022},.010,iron);}
        body.rod({0,.80-.62,.02},{0,.78,mid-A-.02},.011,iron);
        body.box({-.075,B+.02,mid-.20},{.075,B+.17,mid+.13},box);for(int k=0;k<5;++k)body.box({-.079,B+.045+.022*k,mid-.15},{.079,B+.053+.022*k,mid+.05},iron);
        for(double z:{mid+.17,mid+.24}){body.rod({0,B,z},{0,B+.085,z},.013,clay);body.rod({0,B+.03,z},{0,B+.036,z},.021,clay);body.cable({0,B+.085,z},{0,B+.10,mid+.12},.012,.0035,rubber);}
        body.cable({0,B+.10,mid-.20},{0,B+.32,.0},.11,.0075,rubber);body.rod({0,B+.32,-.02},{0,B+.32,.035},.024,box);
        holders=body.solid.size();
        for(int s:{-1,1}){Panel& f=face[s>0];f.c={s*(T+D),0,mid};f.right={0,0,double(-s)};f.up={0,1,0};f.out={double(s),0,0};
            for(const Stroke& q:stroke){const int m=std::max(1,int(std::lround(q.length()/.24)));const auto spot=[&](double t,double h){const P a=q.at(t);return f.c+f.right*a.x+f.up*a.y+f.out*h;};
                for(int i=0;i<m;++i){const double t=(i+.5)/m;body.rod(spot(t,-D),spot(t,-R*.8),.0034,clay);}
                if(!(q.arc&&q.a1-q.a0>6.2))for(double t:{0.,1.}){body.rod(spot(t,-D),spot(t,R*.9),R*1.32,rubber);}}}
        body.close();bounds();lo=lo-P{.01,.01,.01};hi=hi+P{.01,.01,.01};
        for(int s:{-1,1})for(int k:{-1,1}){Spot q;q.at={s*(T+D+.02),k*.55,mid};q.aim={double(s),0,0};q.size=.38;q.edge=-.06;q.full=.75;q.reach=45;P p{0,0,0};for(const Piece_& a:piece)if((a.y0+a.y1>0)==(k>0))p=p+tint[a.tint]*(candela[a.tint]*a.l*(rnd(int(id),a.tube,702)<.05?0:1));q.power=p*(1/250.);spots.push_back(q);}
    }
    // Light of all tubes on the sheet at distance h, lux; the same sum with h of a pixel's width blurs the tubes themselves.
    template<class W> P sum_(const std::vector<Piece_>& all,double x,double y,double h,W want)const{P s{0,0,0};for(const Piece_& q:all){const double g=level[size_t(q.tube)];if(g>0&&want(q))s=s+tint[q.tint]*(candela[q.tint]*g*onPlane(q,x,y,h));}return s;}
    P extra(double x,double y,double h)const{return sum_(restless,x,y,h,[](const Piece_&){return true;});}
    bool trace(P o,P d,double from,double far,double pixel,Shine& s)const override{
        int id=-1;const bool solid=body.trace(o,d,from,far,pixel,s,id);double end=solid?s.t:far;bool tube=false;
        const auto gone=[](double px){return soft((px-.008)/.020);};         // 0: tubes drawn as bodies, 1: only their blurred light
        const auto sheet=[&](double x,double y,double px,P colour,P& back,P& blur){const double k=keep(1.6,px),h=std::max(.018,.55*px);const P whole=glare->layer[0].mean+moving*(M_PI*M_PI/2);if(k<=0){back=times(colour,whole)*(1/M_PI);blur=mean;return;}
            back=times(colour,mix(whole,glare->get(0,x,y)+extra(x,y,D),k))*(1/M_PI);blur=mix(mean,gone(px)>0?glare->spread(x,y,h)+extra(x,y,h)*(2/(M_PI*M_PI)):P{},k);};
        for(const Panel& f:face){
            const P a=f.into(o),b=f.turn(d);if(b.z>-1e-9)continue;const double t0=std::max(from,(.016-a.z)/b.z),px0=std::max(1e-5,t0*pixel),r=std::clamp(.5*px0,R,.015);if(t0>=end||gone(px0)>=1)continue;
            double t=std::max(from,(r-a.z)/b.z);const double stop=std::min(end,(-r-a.z)/b.z);if(t>=stop)continue;const P m=a+b*((t+stop)/2);const double reach=(stop-t)/2*std::hypot(b.x,b.y)+r;if(std::abs(m.x)>A+reach||std::abs(m.y)>B+reach)continue;
            const Stroke* close_[96];int n=0;for(const Stroke& q:stroke)if(n<96&&q.off(m.x,m.y)<reach)close_[n++]=&q;if(!n)continue;
            for(int k=0;k<64&&t<stop;++k){
                const P p=a+b*t;double best=1e9;const Stroke* w=nullptr;for(int j=0;j<n;++j){const double e=close_[j]->off(p.x,p.y);if(e<best)best=e,w=close_[j];}const double gap=std::hypot(best,p.z)-r;
                if(gap>=r*2e-3){t+=gap;continue;}
                const double h=1e-5;P g{(w->off(p.x+h,p.y)-w->off(p.x-h,p.y))/(2*h)*best,(w->off(p.x,p.y+h)-w->off(p.x,p.y-h))/(2*h)*best,p.z};g=g.unit();if(g.dot(b)>=0)break;
                const double share=R/r,px=t*pixel,on=level[size_t(w->tube)],body_=1-gone(px),rim=.10+1.97*std::pow(std::abs(g.dot(b)),6.);const P paint=body.skin[0].paint;P back,blur;sheet(p.x,p.y,px,paint,back,blur);
                s=Shine{};s.t=t;s.flat=s.normal=f.back(g);s.colour=mix(paint,on>.5?P{.30,.29,.28}:P{.36,.36,.34},share);s.rough=.12;s.glow=(tint[w->tint]*(candela[w->tint]/(2*R)*on*mix_(1,rim,soft((2*R/px-1.5)/2))*share*body_)+back*(1-share)+blur*(1-body_))*unit_;end=t;tube=true;break;
            }
        }
        if(tube)return true;if(!solid)return false;
        if(id==0&&std::abs(s.flat.x)>.9){const Panel& f=face[s.flat.x>0];const P p=f.into(o+d*s.t);P back,blur;sheet(p.x,p.y,s.t*pixel/std::max(.15,std::abs(s.flat.dot(d))),s.colour,back,blur);s.glow=(back+blur*gone(s.t*pixel))*unit_;}
        else if(size_t(id)>=holders){                                // holders and caps go into the sheet with the tubes, or they would hide the blurred light
            const double g=gone(s.t*pixel);if(g>0){const Panel& f=face[(o+d*s.t).x>0];const P p=f.into(o+d*s.t);if(std::abs(p.x)<A&&std::abs(p.y)<B){const P paint=body.skin[0].paint;P back,blur;sheet(p.x,p.y,s.t*pixel,paint,back,blur);s.glow=mix(s.glow,(back+blur*g)*unit_,g);s.colour=mix(s.colour,paint,g);s.normal=mix(s.normal,f.out,g).unit();}}}
        return true;
    }
};
// ---- 2. Workshop for boats and lifts: boards painted by hand, a screw propeller between two groups of script, and two hooded lamps on bent arms.
struct Painted final:Sign {
    static constexpr double A=1.22,B=.33,Z=.10,H=.018;std::vector<Stroke> stroke;P mean;Panel face;unsigned id;
    Painted(unsigned id_,double):id(id_){
        body.id=id;face={{0,0,Z+H},{1,0,0},{0,1,0},{0,0,1}};int n=0;for(int k:{-1,1})rope(stroke,k*.72,0,.76,.37,id*5+unsigned(k+9),0,n);
        const Body::Skin wood{Timber},iron{Dark},hood{Hull,id%2?P{.055,.12,.10}:P{.20,.055,.035}};body.box({-A,-B,Z-H},{A,B,Z+H},wood);
        for(double x:{-.85,.85}){body.box({x-.03,-B+.05,0},{x+.03,B-.05,Z-H},{Timber});for(double y:{-.2,.2})body.rod({x,y,Z+H-.002},{x,y,Z+H+.004},.009,iron);}
        for(double x:{-.62,.62}){const P foot{x,B+.10,0},top{x,B+.36,.16},tip{x,B+.30,.50},bulb{x,B+.16,.56},axis=(P{0,-1,-.62}).unit();body.box({x-.035,B+.03,0},{x+.035,B+.17,.010},iron);body.rod(foot,top,.009,iron);body.rod(top,tip,.009,iron);body.rod(tip,bulb-axis*.07,.009,iron);
            Solid& h=body.add(Curve,bulb-axis*.045,{.105,.052,.105},hood,axis*-1.);const double k[8]={1,1,-.42,.06,0,0,.50,0};std::copy(k,k+8,h.s);body.rod(bulb-axis*.115,bulb-axis*.075,.024,iron);
            const P warm=even({1.,.60,.27});const double L=6500,r=.032;body.add(Oval,bulb,{r,r*1.1,r},{Hull,{.8,.78,.7},warm*(L*unit_),.3},axis*-1.);
            Spot q;q.at=bulb;q.aim=axis;q.size=.055;q.edge=.05;q.full=.45;q.reach=22;q.power=warm*(L*M_PI*r*r*1.8/250);spots.push_back(q);}      // 1.8: what the white inside of the hood throws after it
        body.cable({-.62,B+.17,.012},{.62,B+.17,.012},.05,.005,{Dark,{.02,.02,.021},{},.6});body.close();bounds();
        P sum{0,0,0};for(int j=0;j<24;++j)for(int i=0;i<90;++i){Surface f=wood::surface(body.solid[0],{A*(2*(i+.5)/90-1),B*(2*(j+.5)/24-1),Z+H},{0,0,1},.02,id*31u,Weather{.5,.42,.4,.35,{.43,.335,.235}});sum=sum+paint(A*(2*(i+.5)/90-1),B*(2*(j+.5)/24-1),.012,f.colour);}mean=sum*(1/2160.);
    }
    P paint(double x,double y,double px,P wood)const{
        const P ground=id%2?P{.47,.41,.29}:P{.10,.20,.21},mark=id%2?P{.30,.065,.035}:P{.60,.50,.30},dark{.045,.05,.055};P c=ground*(1+.22*grain(x*.5,y,.12,4,px,811)+.14*(noise(x/.35,y/.012,812)-.5)*keep(.024,px));double cover_=.96;
        const double hand=.0035*(noise(x/.05,y/.05,813)-.5)*keep(.1,px);double e=1e9;for(const Stroke& s:stroke)e=std::min(e,s.off(x,y));e+=hand-(.017+.007*noise(x/.09,y/.07,814));c=mix(c,mark*(1+.3*(noise(x/.006,y/.05,815)-.5)*keep(.012,px)),inkAt(e,px));
        const double r=std::hypot(x,y),a=std::atan2(y,x);double w=1e9;for(int k=0;k<3;++k){const double q=std::remainder(a-.5-2.0944*k-1.6*r,2*M_PI),u=r*std::cos(q),v=r*std::sin(q),t=std::clamp((u-.03)/.20,0.,1.);w=std::min(w,std::abs(v)-.075*std::pow(t,.6)*std::sqrt(std::max(0.,1-t))-(t<1?0:std::hypot(u-.23,v)));}
        w=std::max(w,r-.235);w=std::min(w,r-.040);w=std::max(w,.016-r)+hand;c=mix(c,mark,inkAt(w,px));c=mix(c,dark,.9*inkAt(std::abs(r-.272+hand)-.006,px));c=mix(c,dark,.85*inkAt(std::abs(plate_(x,y,A-.045,B-.04,.05)+hand)-.005,px));
        // Paint goes along the grain first, most at the lower edge where the water hangs.
        const double low=std::exp(-(y+B)/.10),edge=std::exp(-(A-std::abs(x))/.05),n=.5+.55*(noise(x/.11,y/.011,816)-.5)*keep(.022,px)+.45*(noise(x/.4,y/.06,817)-.5)*keep(.12,px),k=keep(.02,px),amount=.10+.45*low+.25*edge,bare=k*wall::Wall::eaten(amount,n)+(1-k)*amount;cover_*=1-bare;
        const double run=std::max(0.,noise(x/.022,y/.6,818)-.62)*keep(.044,px)*2;c=c*(1-.35*run*soft((B-y)/.3));return mix(wood,c,cover_);
    }
    bool trace(P o,P d,double from,double far,double pixel,Shine& s)const override{
        int i=-1;if(!body.trace(o,d,from,far,pixel,s,i))return false;
        if(i==0&&s.flat.z>.9){const P p=o+d*s.t;const double px=s.t*pixel/std::max(.15,std::abs(s.flat.dot(d))),k=keep(.30,px);s.colour=k>0?mix(mean,paint(p.x,p.y,px,s.colour),k):mean;s.rough=.62;}
        const Solid& q=body.solid[size_t(i)];if(q.kind==Curve&&s.flat.dot(q.v)<-.9)s.glow=even({1.,.62,.30})*(900*unit_),s.colour={.75,.73,.68};      // white enamel right behind the bulb
        return true;
    }
};
// ---- 3. Stop of the cable tram: a box with two opal faces, three tubes inside that do not match, ink on the glass, dirt and flies at the bottom.
struct LightBox final:Sign {
    static constexpr double A=.29,B=.40,V=.364,T=.10,F=.088,mid=.66;std::vector<Stroke> stroke;P mean;unsigned id;double blink;
    LightBox(unsigned id_,double now):id(id_){
        body.id=id;const double r=noise(now/5.3,double(id%91),821);blink=r>.70&&rnd(int(std::floor(now*13)),int(id),822)<.4?.25:1;int n=0;rope(stroke,0,-.165,.44,.18,id*3,0,n);
        const Body::Skin iron{Hull,{.045,.075,.085}},pane{Hull,{.62,.62,.58},{},.16},steel{Dark};body.box({-F,-B,mid-A},{F,B,mid+A},pane);                    // solid 0: both glass faces
        for(double z:{mid-A-.014,mid+A+.014})body.box({-T,-B-.01,z-.016},{T,B+.01,z+.016},iron);for(double y:{-B-.012,B+.012}){body.rod({0,y,mid-A-.03},{0,y,mid+A+.03},T,iron);}
        for(double z:{mid-.2,mid+.2}){body.rod({0,B+.08,z},{0,B+.27,z},.008,steel);body.rod({0,B+.115,z},{0,B+.13,z},.016,steel);}body.rod({0,B+.27,-.02},{0,B+.27,mid+A},.019,steel);body.rod({0,B-.05,.02},{0,B+.26,.36},.011,steel);body.box({-.065,B+.17,0},{.065,B+.37,.012},steel);
        body.cable({0,B+.10,mid-.08},{.03,B+.38,.01},.10,.006,{Dark,{.02,.02,.021},{},.6});for(int s:{-1,1})for(double z:{mid-A-.014,mid+A+.014})for(double y:{-.33,0.,.33})body.rod({s*(T-.002),y,z},{s*(T+.004),y,z},.006,steel);
        body.close();bounds();const double now_=blink;blink=1;const P all=*kept<P>(id,[&]{P sum{0,0,0};for(int j=0;j<160;++j)for(int i=0;i<116;++i)sum=sum+face(A*(2*(i+.5)/116-1),V*(2*(j+.5)/160-1),.003);return std::make_shared<P>(sum*(1/18560.));});blink=now_;mean=all*(blink<1?.835:1);
        for(int s:{-1,1}){Spot q;q.at={s*(T+.03),0,mid};q.aim={double(s),0,0};q.size=.27;q.edge=-.06;q.full=.75;q.reach=30;q.power=all*(4*A*V/250);spots.push_back(q);}
    }
    // Luminance of the face, cd/m2.
    P face(double x,double y,double px)const{
        static const P tube[3]={even({.82,1.,.98}),even({.86,1.,.90}),even({1.,.86,.74})};const double much[3]={1,.92,.55*blink};P l{0,0,0};for(int k=0;k<3;++k){const Piece_ q{.185*(k-1),-B+.05,.185*(k-1),B-.05,2*B-.10,0,0};l=l+tube[k]*(much[k]*onPlane(q,x,y,.075)*11+2*much[k]);}
        const double soot=k_(x,y,px);P c=l*(.39*(1-soot));double e=1e9;for(const Stroke& s:stroke)e=std::min(e,s.off(x,y));e-=.0150;const P ink{.018,.028,.036},amber{.95,.44,.05};
        const double X=x+.0,Yc=.145;double g=plate_(X,y-Yc+.02,.150,.085,.032);for(int k=-1;k<2;++k)g=std::max(g,-plate_(X-.092*k,y-Yc,.034,.036,.010));                                             // cabin with three windows
        const double rope=.020*(X/.24)+.305;g=std::min(g,std::abs(y-rope)-.0090);g=std::min(g,std::max(std::abs(X)-.0110,std::abs(y-.265)-.045));for(int k:{-1,1})g=std::min(g,std::hypot(X-.045*k,y-rope+.004)-.019);
        const double t=1-inkAt(std::min(g,e),px),band=inkAt(std::abs(y+.335)-.028,px);c=times(c,mix(P{1,1,1},amber,band));return times(c,mix(ink,{1,1,1},t));
    }
    double k_(double x,double y,double px)const{                    // dust along the lower rim, flies that got in
        double s=.55*std::exp(-std::max(0.,y+V)/.022)+.25*std::exp(-(A-std::abs(x))/.012)+.14*noise(x/.12,y/.2,823);if(y<-V+.045){const int i=int(std::floor(x/.016));if(rnd(i,int(id),824)<.4)s+=.7*keep(.0056,px)*inkAt(std::hypot(x-(i+.5)*.016,(y+V-.006-.02*rnd(i,int(id),825))*1.6)-.0028,px);}return std::min(.95,s);
    }
    bool trace(P o,P d,double from,double far,double pixel,Shine& s)const override{
        int i=-1;if(!body.trace(o,d,from,far,pixel,s,i))return false;
        if(i==0&&std::abs(s.flat.x)>.9){const P p=o+d*s.t;const double px=s.t*pixel/std::max(.15,std::abs(s.flat.dot(d))),k=keep(.16,px);s.normal=s.flat;s.colour={.10,.10,.095};s.rough=.16;s.glow=(k>0?mix(mean,face(s.flat.x>0?mid-p.z:p.z-mid,p.y,px),k):mean)*unit_;}
        return true;
    }
};
}
