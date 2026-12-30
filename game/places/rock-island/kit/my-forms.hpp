#pragma once
// Forms of the agent `rock`: `form crag 0 0 0 0 SEED` in place.txt draws the rock that the island city is built into,
// `form crustbridge` and `form crustbow` the cooled lava round the feet of the bridge and round the wedge of the bow city.
#include "civ/rock/cragform.hpp"
#include "hand-board.hpp"      // reference for left and right, only for tests: city.py hand=x,y,z
#include "civ/rock/crust.hpp"
#include "civ/rock/lip.hpp"
#include "civ/rock/snowcover.hpp"
#include "civ/rock/ashquarry.hpp"
#include "civ/rock/watchers.hpp"
namespace civcity::my {
// PERI_ROCK_SEARCH=0: shadow rays go through the old search (trace without a hit). Same answers; only for comparing times in one program.
inline bool quick(){static const bool q=[]{const char* v=std::getenv("PERI_ROCK_SEARCH");return !v||std::atoi(v)!=0;}();return q;}
struct CragForm final:Form {
    std::shared_ptr<civ::rock::Crag> rock;
    explicit CragForm(unsigned seed,bool needle=false):rock(needle?civ::rock::needleOf(seed):civ::rock::cragOf(seed)){const auto& r=rock->level.back()[0];lo={-rock->half,r.lo,-rock->half};hi={rock->half,r.hi,rock->half};}
    // The sample is anchored in object metres. Use one field for the
    // exposed mineral and for the slope of each flake. Removing a band
    // removes its slope with it, leaving the mean reflectance unchanged.
    struct Chip {
        double colour=1, chips=0, quartz=0;
        P slope{};
    };
    void grain(Chip& out,P p,P u,P v,P w,double scale,double footprint,
               double albedo,double relief,int salt)const{
        const double t=std::clamp(1.42-2.67*footprint/scale,0.,1.);
        if(t<=0)return;
        const double weight=t*t*(3-2*t);
        const double x=p.dot(u)/scale,y=p.dot(v)/scale,z=p.dot(w)/scale;
        const int i=int(std::floor(x)),j=int(std::floor(y)),k=int(std::floor(z));
        // A small linear component carries the cut into the edges of a
        // pocket. The smoothed component rounds the exposed lip.
        const auto shape=[](double t){return t*(.28+.72*t*(3-2*t));};
        const auto derivative=[](double t){return .28+4.32*t*(1-t);};
        const double a=shape(x-i),b=shape(y-j),c=shape(z-k);
        double value[2],dx[2],dy[2];
        for(int m=0;m<2;m++){
            const double r00=rock->rnd(i,j+salt,k+m),r10=rock->rnd(i+1,j+salt,k+m);
            const double r01=rock->rnd(i,j+1+salt,k+m),r11=rock->rnd(i+1,j+1+salt,k+m);
            const double low=r00+(r10-r00)*a,high=r01+(r11-r01)*a;
            value[m]=low+(high-low)*b;
            dx[m]=(r10-r00)*(1-b)+(r11-r01)*b;
            dy[m]=high-low;
        }
        const double q=value[0]+(value[1]-value[0])*c-.5;
        const P g=u*(derivative(x-i)*(dx[0]*(1-c)+dx[1]*c))+
                 v*(derivative(y-j)*(dy[0]*(1-c)+dy[1]*c))+
                 w*(derivative(z-k)*(value[1]-value[0]));
        const double s=std::sqrt(q*q+.0008);
        out.colour*=1+(q+.65*(.143-s))*albedo*weight;
        out.slope=out.slope+g*(relief*weight*(.57-.67*q/s));
        out.chips+=q*weight;
        out.quartz+=weight*std::clamp(7*(q-.25),0.,1.);
    }
    Chip minerals(P p,P d,P n,double px)const{
        Chip f;
        const double footprint=px*std::min(3.,1./std::sqrt(std::max(.08,std::abs(n.dot(d)))));
        if(footprint>.195)return f;
        const P layer=P{-rock->dipX,1.,-rock->dipZ}.unit();
        const P cut=layer.cross({.482,.333,.813}).unit();
        const P along=layer.cross(cut);
        grain(f,p,along*.74,layer*1.53,cut,.358,footprint,.53,.126,303);
        grain(f,p,(along+cut*.71)*.81,layer*1.33,(cut-along*.71)*.81,.122,footprint,.65,.23,611);
        grain(f,p,{.42,.84,.35},{-.87,.31,.4},{.24,-.48,.84},.044,footprint,.59,.21,981);
        grain(f,p,{.68,-.71,-.18},{.72,.60,.36},{-.16,-.37,.91},.012,footprint,.63,.18,1089);
        return f;
    }
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        civ::rock::Crag::Hit q;if(!rock->trace(o,d,from,far,pixel,&q))return false;if(civ::rock::placeOnly){h=FormHit{};h.t=q.t;h.flat=q.flat;h.massif=true;return true;}
        const double px=std::max(.004,pixel*q.t);const P p=q.at;const auto mix=[](P a,P b,double t){return a+(b-a)*t;};
        // Two kinds of beds, dark and pale, stained along the joints; lichenless, frost bitten. Fine grain only where the pixel can show it.
        // Each bed its own stone: slate, warm brown, pale sand. Below the ledges water has drawn rust and dark damp streaks; in sheltered places lichen.
        P c=mix({.092,.092,.098},{.225,.208,.190},q.bedTone);c=mix(c,q.hue<.5?P{.070,.076,.088}:P{.205,.150,.102},.75*std::abs(q.hue-.5)*2);const double broad=rock->noise(p.x/38,p.y/9,p.z/38),mid=rock->noise(p.x/3.1,p.y/1.3,p.z/3.1);c=c*(.72+.36*broad+.24*mid);
        const Chip ff=minerals(p,d,q.normal,px);
        const double upright=std::clamp(1.5-1.9*q.flat.y,0.,1.);if(upright>0&&q.ice<=0){const double where=std::clamp((rock->noise(p.x/21,p.y/34,p.z/21)-.46)*4,0.,1.),run=rock->noise(p.x/2.3,p.y/26,p.z/2.3),thin=rock->noise(p.x/.7,p.y/15,p.z/.7)-.5;
            c=mix(c,P{.215,.105,.048},.32*upright*where*std::clamp((run-.52+.25*thin+.22*ff.chips)*5,0.,1.));const double wet=std::clamp((rock->noise(p.x/27+9,p.y/50,p.z/27)-.50)*4,0.,1.)*std::clamp((.47-run+.25*thin)*5,0.,1.);c=c*(1-.33*upright*wet);}
        if(q.ice<=0&&p.y<150){const double grown=std::clamp((rock->noise(p.x/14,p.y/14+5,p.z/14)-.52)*4,0.,1.)*std::clamp((rock->noise(p.x/1.1,p.y/1.1,p.z/1.1)-.45)*4,0.,1.)*std::clamp((150-p.y)/60,0.,1.);c=mix(c,P{.235,.215,.085},.38*grown);}
        const double torn=q.joint*std::clamp((rock->noise(p.x/6.5,p.y/6.5,p.z/6.5)-.45)*4,0.,1.);c=mix(c,P{.17,.105,.065},.35*torn*mid);c=c*(1-.35*torn);
        const double rime=std::clamp((rock->noise(p.x/1.7,p.y/1.7,p.z/1.7)-.42)*2.2,0.,1.)*std::clamp(.35+.65*(q.normal.x*std::cos(rock->flow)+q.normal.z*std::sin(rock->flow)),0.,1.);c=mix(c,P{.62,.68,.74},.34*rime);
        if(q.rubble>0)c=c*(.75+.5*mid);
        if(q.ice>0){const double deep=std::clamp(1.25-q.flat.y,0.,1.);c=mix(P{.70,.80,.87},P{.26,.50,.63},deep*(.55+.45*mid));}          // broken faces show the blue inside
        if(q.ice<=0){
            c=c*ff.colour+P{.032,.034,.038}*ff.quartz;
            const P delta=ff.slope-q.normal*q.normal.dot(ff.slope);
            const double face=std::clamp(-4*q.normal.dot(d),0.,1.);
            const P detailed=(q.normal-delta*(face*(1.-q.snow))).unit();
            q.normal=detailed;
        }
        c=mix(c,P{.80,.85,.90},q.ice>0?q.snow*.8:q.snow);h=FormHit{};h.t=q.t;h.flat=q.flat;h.massif=true;h.normal=mix(q.normal,q.flat,.75*q.snow).unit();h.colour=c;h.rough=q.ice>0?.34+.5*q.snow:.92-.25*rime*(1-q.snow);static const bool marked=[]{const char* v=std::getenv("PERI_CIV_SNOW");return v&&std::atoi(v)==1;}();if(marked&&q.ice<=0&&q.snow>.02)h.rough=1.25+.25*q.snow;return true;      // the scene lights snow like its own ground, by its share
    }
    virtual double coarseShadow()const{return .16;}      // Crag::blocks looks at the rock in steps of 16 cm
    bool blocks(P o,P d,double from,double far,double pixel)const override{return quick()?rock->blocks(o,d,from,far,std::max(pixel,.004)):rock->trace(o,d,from,far,std::max(pixel,.004),nullptr);}
    static std::shared_ptr<const Form> make(unsigned seed,double){static std::mutex one;static std::map<std::string,std::shared_ptr<const Form>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[civ::rock::siteKey(seed)];if(!q)q=std::make_shared<CragForm>(seed);return q;}
    static std::shared_ptr<const Form> needle(unsigned seed,double){static std::mutex one;static std::map<std::string,std::shared_ptr<const Form>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[civ::rock::siteKey(seed)];if(!q)q=std::make_shared<CragForm>(seed,true);return q;}
};
struct CrustForm final:Form {
    std::vector<std::shared_ptr<civ::rock::Crust>> part;unsigned seed;civ::rock::Record land;
    CrustForm(bool bridge,unsigned s):seed(s){
        const auto g=civ::rock::Record::open();land=g;if(bridge)for(int i:{0,1})part.push_back(civ::rock::bridgeCrust(g,s,i));else part.push_back(civ::rock::bowCrust(g,s));
        lo={1e9,1e9,1e9};hi={-1e9,-1e9,-1e9};for(const auto& q:part){lo={std::min(lo.x,q->cx-q->half),std::min(lo.y,q->low),std::min(lo.z,q->cz-q->half)};hi={std::max(hi.x,q->cx+q->half),std::max(hi.y,q->top),std::max(hi.z,q->cz+q->half)};}
    }
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        civ::rock::Crust::Hit q{},r{};const civ::rock::Crust* on=nullptr;for(const auto& c:part)if(c->trace(o,d,from,far,pixel,&r)){q=r;far=r.t;on=c.get();}if(!on)return false;
        if(civ::rock::placeOnly){h=FormHit{};h.t=q.t;h.flat=q.flat;return true;}
        const double px=std::max(.004,pixel*q.t);const P p=q.at;const auto mix=[](P a,P b,double t){return a+(b-a)*t;};const auto n=[&](double size,unsigned k){return civ::rock::noise3(p.x/size,p.y/size,p.z/size,seed+k);};const auto keep=[&](double size){return std::clamp(1.5-2*px/size,0.,1.);};
        // Set against the engine's own black boulders in one picture (lb8-at2, 22 Dec): they are bluer and half as bright as a neutral grey of .036 comes out here.
        // Young skin is black and shines like glass; with the years ash settles in the hollows and iron rusts out of the breaks. Colours of worlds/engine/wall.hpp (rock::young, ash, rusty).
        const double broad=n(23,1),mid=n(2.7,2),flat=std::clamp((q.flat.y-.70)/.25,0.,1.),old=q.old;P c=P{.035,.032,.038}*(.75+.55*broad+.5*(mid-.5)*keep(2.7));
        c=mix(c,P{.070,.071,.077},std::clamp(flat*(.10+.50*old)*(.35+1.1*n(5.5,3))-.08,0.,.5));c=mix(c,P{.125,.060,.038},std::clamp((1-flat)*(.12+.35*old)*(n(1.9,4)*1.6-.35),0.,.5));
        // In the shade no light shows the relief: hollows hold black, broken edges are pale, clinker lies in patches.
        c=c*(1+std::clamp(5.5*q.fine,-.55,.60));if(px<.5)c=c*(1+.7*(n(.46,9)-.5)*keep(.46));if(px<.12)c=c*(1+.9*(n(.11,5)-.5)*keep(.11));if(px<.03)c=c*(1+.7*(n(.022,6)-.5)*keep(.022));
        P normal=q.normal;
        // The skin close up, by the same rule that shapes the big floes (skinAt), at two smaller sizes: broken plates, ropes, open joints. Seen from above, so it fades on steep breaks. In the shade colour has to carry it:
        // every plate froze in its own hour and has its own grey, crests of ropes are worn pale, joints are black or full of ash.
        const double top=std::clamp((q.flat.y-.30)/.30,0.,1.);
        // Ropes, clinker or smooth: one of the three leads, over stretches of some ten to thirty metres.
        const double lead=.62*n(29,61)+.38*n(8,62),ropes_=std::clamp((lead-.53)*9,0.,1.),clinker=std::clamp((.51-lead)*9,0.,1.),down=std::atan2(p.z-part[0]->cz,p.x-part[0]->cx);      // pushed outwards, off the rock
        if(top>0)for(int size_=0;size_<3;++size_){const double size=size_==2?.40:size_?1.05:3.4,wave=size_?.17:.46,k=top*(size_==2?clinker:size_?.25+.75*std::max(ropes_,clinker):.55+.45*std::max(ropes_,clinker))*std::clamp(1.6-3.2*px/size,0.,1.);if(k<=0)continue;const unsigned id=seed+21+size_;const auto a=civ::rock::skinAt(p.x,p.z,size,wave,id,0.,down);
            const double e=std::max(.012*size,px),m=k*(size_?.75:1.)*std::clamp(1.5-px/(.25*size),0.,1.);if(m>0&&!civ::rock::colourOnly){const double x=(civ::rock::skinAt(p.x+e,p.z,size,wave,id,0.,down).h-a.h)/e,z=(civ::rock::skinAt(p.x,p.z+e,size,wave,id,0.,down).h-a.h)/e,l=std::hypot(x,z),t=m*std::min(1.,1.1/std::max(1e-6,l));normal=(normal-P{x*t,0,z*t}).unit();}
            c=c*(1+k*(size_?.35:.75)*(a.pick-.45));if(a.pick>.72&&!size_)c=mix(c,P{.070,.046,.036},.45*k);
            c=c*(1+std::clamp(1.7*a.rope,-.65,.75)*k*std::clamp(1.5-px/(.6*wave),0.,1.));
            const double open=std::clamp(1.5*a.crack-.10-.75*n(size_?.7:1.9,35+size_),0.,1.)*k,full=std::clamp(3.*(n(size_?3.1:7.3,31+size_)-.50)+.30*old,0.,1.);c=mix(c,mix(P{.007,.006,.007},P{.150,.146,.142}*(.75+.5*n(.09,33)),full),open*(size_?.7:.9));}
        // Within a few steps: gas bubbles burst open in the skin, and grit. Rounded folds without them read as leather.
        if(px<.03){const double k=std::clamp(1.5-px/.016,0.,1.),fine=std::clamp(1.5-px/.007,0.,1.),patch=std::clamp(2.2*n(.8,41)-.45,.15,1.);
            const double hole=std::clamp((n(.055,42)-.60)*9,0.,1.)*k+std::clamp((n(.021,43)-.62)*9,0.,1.)*fine*.8;c=c*(1-.78*std::min(1.,hole*patch));
            const double e=std::max(.004,px);const auto high=[&](double x,double y,double z){return k*.030*civ::rock::Crust::broken(civ::rock::noise3(x/.075,y/.075,z/.075,seed+44),2)+fine*.012*civ::rock::Crust::broken(civ::rock::noise3(x/.026,y/.026,z/.026,seed+45),3);};
            const double h0=high(p.x,p.y,p.z);if(!civ::rock::colourOnly){P g{(high(p.x+e,p.y,p.z)-h0)/e,(high(p.x,p.y+e,p.z)-h0)/e,(high(p.x,p.y,p.z+e)-h0)/e};g=g-normal*g.dot(normal);const double l=g.size();normal=(normal-g*(std::min(1.,.9/std::max(1e-6,l))*(.35+.65*patch))).unit();}
            const auto grain=[&](double size,unsigned q){return std::clamp((n(size,q)-.5)*3.6,-.5,.5);};c=c*std::max(.25,1+k*.55*grain(.034,46)+fine*.65*grain(.0125,47)+7*h0);}
        h=FormHit{};h.t=q.t;h.flat=q.flat;h.normal=normal;h.colour=c;h.rough=std::clamp(.95+.06*(mid-.5),.92,.98);h.still=part.size()==1?this:nullptr;if(civ::rock::colourOnly)return true;
        // Where it still touches the melt the crust is red hot: the lowest hand of a rim and the bottoms of cracks near it. Gone a metre or two above; none on old, cold ground.
        const double over=std::max(0.,p.y-land.at(p.x,p.z)),hot=std::exp(-over/.24)*std::clamp(.55-q.fine*9,.12,1.)*std::clamp(1.1-1.3*old,0.,1.)*(.35+1.3*n(1.3,8));if(hot>.004)h.glow=P{.62,.085,.010}*hot;return true;
    }
    // Relief no finer than what shadow rays see of it (Crust::blocks: 12 cm).
    bool ground(double x,double z,P& at,P& flat)const override{if(part.size()!=1)return false;const auto& c=*part[0];if(std::abs(x-c.cx)>c.half-2*c.cell||std::abs(z-c.cz)>c.half-2*c.cell)return false;
        double gx,gz;const double h=c.grid(x,z,&gx,&gz);double y=h;for(int i=0;i<4;++i)y=h+c.rough({x,y,z},.12);at={x,y,z};flat=P{-gx,1,-gz}.unit();return true;}
    bool blocks(P o,P d,double from,double far,double pixel)const override{for(const auto& c:part)if(quick()?c->blocks(o,d,from,far,std::max(pixel,.004)):c->trace(o,d,from,far,std::max(pixel,.004),nullptr))return true;return false;}
    template<bool Bridge> static std::shared_ptr<const Form> make(unsigned seed,double){static std::mutex one;static std::map<std::string,std::shared_ptr<const Form>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[civ::rock::siteKey(seed)];if(!q)q=std::make_shared<CrustForm>(Bridge,seed);return q;}
};
// The rock round the niches: height field over the plane of the wall. Its own axes: x along the wall, y outwards, z up.
struct LipForm final:Form {
    std::shared_ptr<civ::rock::Cliff> wall;std::vector<civ::rock::Lip> part;unsigned seed;
    P in(P p)const{return {p.x,-wall->in*p.z,p.y};}P out(P p)const{return {p.x,p.z,-wall->in*p.y};}
    explicit LipForm(unsigned s):wall(std::make_shared<civ::rock::Cliff>(civ::rock::Record::open())),part(civ::rock::lips(*wall,s)),seed(s){
        lo={1e9,1e9,1e9};hi={-1e9,-1e9,-1e9};for(const auto& l:part){const auto& q=*l.rock;for(double y:{q.low,q.top}){const P a=out({0,y,0});lo.z=std::min(lo.z,a.z);hi.z=std::max(hi.z,a.z);}lo.x=std::min(lo.x,q.cx-q.half);hi.x=std::max(hi.x,q.cx+q.half);lo.y=std::min(lo.y,q.cz-q.half);hi.y=std::max(hi.y,q.cz+q.half);}
        if(part.empty()){lo={0,-1e6,0};hi={1,-1e6+1,1};}
    }
    bool trace(P o_,P d_,double from,double far,double pixel,FormHit& h)const override{
        const P o=in(o_),d=in(d_);civ::rock::Crust::Hit q{},r{};bool any=false;for(const auto& l:part)if(l.rock->trace(o,d,from,far,pixel,&r)){q=r;far=r.t;any=true;}if(!any)return false;
        const double px=std::max(.004,pixel*q.t);const P p=q.at;const auto mix=[](P a,P b,double t){return a+(b-a)*t;};const auto n=[&](double size,unsigned k){return civ::rock::noise3(p.x/size,p.y/size,p.z/size,seed+k);};const auto keep=[&](double size){return std::clamp(1.5-2*px/size,0.,1.);};
        const double broad=n(17,1),mid=n(2.3,2),bed=civ::rock::noise3(p.x/40,1.5,p.z/1.4,seed+3);P c=mix({.129,.079,.086},{.185,.121,.132},.6*broad+.4*bed)*(.8+.4*mid);c=mix(c,P{.070,.064,.062},std::clamp(1.6*n(6,4)-.7,0.,.7));      // rusted skin, dark basalt where it broke
        c=c*(1-.72*q.old);if(px<.12)c=c*(1+.45*(n(.13,5)-.5)*keep(.13));if(px<.03)c=c*(1+.4*(n(.024,6)-.5)*keep(.024));
        h=FormHit{};h.t=q.t;h.flat=out(q.flat);h.normal=out(q.normal);h.colour=c;h.rough=.9;return true;
    }
    bool blocks(P o,P d,double from,double far,double pixel)const override{const P a=in(o),b=in(d);for(const auto& l:part)if(quick()?l.rock->blocks(a,b,from,far,std::max(pixel,.004)):l.rock->trace(a,b,from,far,std::max(pixel,.004),nullptr))return true;return false;}
    static std::shared_ptr<const Form> make(unsigned seed,double){static std::mutex one;static std::map<std::string,std::shared_ptr<const Form>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[civ::rock::siteKey(seed)];if(!q)q=std::make_shared<LipForm>(seed);return q;}
};
// The ash cone with its benches. Outside grey ash with scoria; in the cut faces the layers of every eruption: pale pumice, dark sand, rusty bands, a line of black glass.
struct AshForm final:Form {
    std::shared_ptr<civ::rock::Crust> hill;unsigned seed;
    explicit AshForm(unsigned s):hill(civ::rock::ashHill(civ::rock::Record::open(),s)),seed(s){lo={hill->cx-hill->half,hill->low,hill->cz-hill->half};hi={hill->cx+hill->half,hill->top,hill->cz+hill->half};}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        civ::rock::Crust::Hit q;if(!hill->trace(o,d,from,far,pixel,&q))return false;
        const double px=std::max(.004,pixel*q.t);const P p=q.at;const auto mix=[](P a,P b,double t){return a+(b-a)*t;};const auto n=[&](double x,double y,double z,unsigned k){return civ::rock::noise3(x,y,z,seed+k);};const auto keep=[&](double size){return std::clamp(1.5-2*px/size,0.,1.);};
        P c=mix({.020,.0125,.0135},{.036,.024,.025},n(p.x/27,p.y/27,p.z/27,1));c=mix(c,P{.055,.022,.016},std::clamp(1.8*n(p.x/41,p.y/19,p.z/41,2)-1.,0.,.6));
        if(q.old>.5){
            const double y=p.y+.055*p.x-.03*p.z+3.2*(n(p.x/60,.5,p.z/60,3)-.5)+.25*(n(p.x/4,.5,p.z/4,4)-.5);const auto layer=[&](double thick,unsigned k){return civ::rock::noise3(std::floor(y/thick)*3.7,k+.5,.5,seed+k);};
            const double a=layer(1.9,11)*keep(1.9)+.5*(1-keep(1.9)),e=layer(.37,12)*keep(.37)+.5*(1-keep(.37));c=mix({.034,.026,.030},{.135,.108,.112},.65*a+.35*e);c=mix(c,P{.090,.036,.024},layer(2.7,13)>.72?.7*keep(2.7):.12);if(layer(.9,14)>.88)c=mix(c,P{.03,.03,.032},.8*keep(.9));
            if(q.flat.y>.7){const double dust=.55+.4*n(p.x/3,.5,p.z/3,5);c=mix(c,P{.062,.048,.050},dust);}                    // the floor of a bench: trodden dust
            else{const double g=y/.62-std::floor(y/.62);c=c*(1-.35*keep(.12)*std::exp(-std::min(g,1-g)*.62/.02));c=c*(1-.28*std::clamp(2.2*n(p.x/1.1,p.y/11,p.z/1.1,6)-1.1,0.,1.)*keep(1.1));}      // marks of the saw, one lift over the other; dark runs
        }
        if(px<.12)c=c*(1+.5*(n(p.x/.12,p.y/.12,p.z/.12,7)-.5)*keep(.12));if(px<.03)c=c*(1+.4*(n(p.x/.022,p.y/.022,p.z/.022,8)-.5)*keep(.022));
        h=FormHit{};h.t=q.t;h.flat=q.flat;h.normal=q.normal;h.colour=c;h.rough=.95;return true;
    }
    bool blocks(P o,P d,double from,double far,double pixel)const override{return quick()?hill->blocks(o,d,from,far,std::max(pixel,.004)):hill->trace(o,d,from,far,std::max(pixel,.004),nullptr);}
    static std::shared_ptr<const Form> make(unsigned seed,double){static std::mutex one;static std::map<std::string,std::shared_ptr<const Form>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[civ::rock::siteKey(seed)];if(!q)q=std::make_shared<AshForm>(seed);return q;}
};
// The cable ways of a rock town. A rope of 9 cm is a third of a pixel at 300 m: as a solid bar it broke into dots. Here every rope hides exactly the share of the pixel it covers, spread
// over a pixel's own weight (a tent two pixels wide), as the elevator's line does (civ/cable/line-v1, render/civ-line.hpp): it glides and never steps, and near by it is as wide as it is.
struct RopeForm final:Form {
    std::shared_ptr<civ::rock::Crag> rock;
    explicit RopeForm(unsigned seed):rock(civ::rock::cragOf(seed)){const auto g=civ::rock::Record::open();const double m=(g.nx-1)*.5*g.step;const auto& r=rock->level.back()[0];lo={-m,-60,-m};hi={m,r.hi+30,m};}
    bool trace(P,P,double,double,double,FormHit&)const override{return false;}
    bool blocks(P,P,double,double,double)const override{return false;}      // 9 cm shut out a hundredth of the sun's disc on the ground 100 m below
    static double tent(double s){s=std::clamp(s,-1.,1.);return s<0?.5*(1+s)*(1+s):1-.5*(1-s)*(1-s);}
    int veils(P o,P d,double from,double far,double pixel,FormVeil* out,int most)const override{
        int n=0;for(const auto& q:rock->ropes){
            // Box first, wider by two pixels at its far side.
            const double a[3]={q.a.x,q.a.y,q.a.z},b[3]={q.b.x,q.b.y,q.b.z},c[3]={q.c.x,q.c.y,q.c.z},p[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z};double t0=from,t1=far;const double wide=q.r+2*pixel*((q.b-o).size()+(q.a-q.c).size());bool miss=false;
            for(int k=0;k<3&&!miss;++k){const double l=std::min({a[k],b[k],c[k]})-wide,h=std::max({a[k],b[k],c[k]})+wide;if(std::abs(v[k])<1e-12){miss=p[k]<l||p[k]>h;continue;}double e=(l-p[k])/v[k],f=(h-p[k])/v[k];if(e>f)std::swap(e,f);t0=std::max(t0,e);t1=std::min(t1,f);miss=t0>t1;}
            if(miss)continue;
            const auto at=[&](double s){const double m=1-s;return q.a*(m*m)+q.b*(2*m*s)+q.c*(s*s);};const auto away=[&](double s){const P w=at(s)-o;const double t=w.dot(d);const P e=w-d*t;return e.dot(e)/std::max(1.,t*t);};      // as an angle: near and far pieces count alike
            double s=0,best=1e300;constexpr int parts=16;for(int k=0;k<=parts;++k){const double e=away(double(k)/parts);if(e<best){best=e;s=double(k)/parts;}}
            double l=std::max(0.,s-1./parts),h=std::min(1.,s+1./parts);for(int k=0;k<26;++k){const double x=l+(h-l)*.381966,y=h-(h-l)*.381966;if(away(x)<away(y))h=y;else l=x;}s=.5*(l+h);
            const P w=at(s)-o;const double t=w.dot(d);if(t<=from||t>=far)continue;const double foot=std::max(1e-6,pixel*t),off=(w-d*t).size()/foot,half=q.r/foot,share=tent(half-off)-tent(-half-off);if(share<.004)continue;
            const P along=((q.b-q.a)*(1-s)+(q.c-q.b)*s).unit();P face=d*-1.+along*d.dot(along);if(face.dot(face)<1e-9)face=P{0,1,0};
            FormVeil z;z.t=t;z.share=std::min(1.,share);z.flat=face.unit();z.colour={.055,.053,.050};z.rough=.55;if(n<most)out[n++]=z;}
        std::sort(out,out+n,[](const FormVeil& x,const FormVeil& y){return x.t<y.t;});return n;
    }
    double open(P,P,double,double)const override{return 1;}
    static std::shared_ptr<const Form> make(unsigned seed,double){static std::mutex one;static std::map<std::string,std::shared_ptr<const Form>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[civ::rock::siteKey(seed)];if(!q)q=std::make_shared<RopeForm>(seed);return q;}
};
// Fallen blocks at the foot of the crag (civ/rock/stones.hpp), of the same rock: grain, rust, rime to windward, snow on top, ice where they stand in it.
struct StoneForm final:Form {
    std::shared_ptr<civ::rock::Crag> rock;civ::rock::Record land;
    explicit StoneForm(unsigned seed):rock(civ::rock::cragOf(seed)),land(civ::rock::Record::open()){double a=1e9,b=-1e9;for(float v:land.h){a=std::min(a,double(v));b=std::max(b,double(v));}lo={-rock->half,a-8,-rock->half};hi={rock->half,b+10,rock->half};}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        civ::rock::Stones::Hit q;if(!rock->blocks_.trace(o,d,from,far,pixel,&q))return false;const auto& s=*q.on;const P p=q.at;const double px=std::max(.003,pixel*q.t);const auto mix=[](P a,P b,double t){return a+(b-a)*t;};const auto keep=[&](double size){return std::clamp(1.5-2*px/size,0.,1.);};const auto pick=[&](unsigned k){return civ::rock::Stones::pick(s.key,k);};
        const double tone=pick(81),hue=pick(82),mid=rock->noise(p.x/.9,p.y/.9,p.z/.9);P c=mix({.092,.092,.098},{.225,.208,.190},tone);c=mix(c,hue<.5?P{.070,.076,.088}:P{.205,.150,.102},1.5*std::abs(hue-.5));c=c*(.74+.5*mid);
        if(px<.12)c=c*(1+.34*(rock->noise(p.x/.11,p.y/.11,p.z/.11)-.5)*keep(.11));if(px<.03)c=c*(1+.3*(rock->noise(p.x/.021,p.y/.021,p.z/.021)-.5)*keep(.021));
        const double bed=(p.y+.3*(p.x-s.c.x)*(pick(83)-.5)+.3*(p.z-s.c.z)*(pick(84)-.5))/(.16+.3*pick(85));c=c*(1-.16*keep(.12)*std::clamp(1-std::abs(bed-std::floor(bed)-.5)*9,0.,1.));      // its own beds, tilted as it fell
        const double over=p.y-land.at(p.x,p.z);const P wind{std::cos(rock->flow),0,std::sin(rock->flow)};const double rime=std::clamp((rock->noise(p.x/.8,p.y/.8+3,p.z/.8)-.38)*2.4,0.,1.)*std::clamp(.25+.75*q.flat.dot(wind),0.,1.);c=mix(c,P{.62,.68,.74},.5*rime);
        const double skin=std::clamp((.30+.35*mid-over)/.18,0.,1.);c=mix(c,P{.36,.50,.58},.75*skin);                                                         // frozen in: clear ice climbs a hand's breadth
        if(s.ice){      // a plate: snow and frost on its upper side, along the broken edge clear ice, blue where the way through it is long, with layers from the years it froze in
            const double lay=(p-s.c).dot(s.face[0]),capped=std::clamp((lay-(s.off[0]-s.cap)+.10*(rock->noise(p.x/.3,p.y/.3,p.z/.3)-.35))/.02,0.,1.)*(s.cap>.04?1.:0.),up=std::abs(q.flat.dot(s.face[0])),band=rock->noise(p.x/2,lay/.035,p.z/2),white=std::clamp(.5+1.2*(rock->noise(p.x/.7,p.y/.7,p.z/.7)-.5)+.5*rime,0.,1.);{const double crack=rock->noise(p.x/.16,p.y/.5,p.z/.16),thick=std::clamp((s.off[1]*2-.22)/.35,0.,1.),layer=std::clamp(.5+.8*std::sin(lay/.045+3*rock->noise(p.x/.8,lay/.09,p.z/.8)),0.,1.)*keep(.14),chalk=std::clamp(.35+.9*(band-.5)+1.3*(crack-.45)+.5*(mid-.5)-.30*thick+.45*(layer-.35),0.,1.);c=up>.9?mix(P{.42,.52,.58},P{.74,.80,.85},white):mix(mix(P{.30,.37,.41},P{.12,.235,.29},thick),P{.60,.67,.71},chalk);c=mix(c,P{.80,.85,.90},capped);if(capped>.5)q.normal=mix(q.normal,P{0,1,0},.25).unit();};if(px<.05)c=c*(1+.22*(rock->noise(p.x/.035,p.y/.035,p.z/.035)-.5)*keep(.035));}
        P n=q.normal;if(px<.08){const double e=.03,k=.05*keep(.09),a=rock->noise(p.x/.09,p.y/.09,p.z/.09);n=(n-P{rock->noise((p.x+e)/.09,p.y/.09,p.z/.09)-a,rock->noise(p.x/.09,(p.y+e)/.09,p.z/.09)-a,rock->noise(p.x/.09,p.y/.09,(p.z+e)/.09)-a}*(k/e*.09*4)).unit();}
        const double lies=q.normal.y-.62-.20*std::max(0.,q.flat.dot(wind))+.55*(rock->noise(p.x/.55,p.y/.55+9,p.z/.55)-.5),snow=std::clamp(lies*7,0.,1.);c=mix(c,P{.80,.85,.90},snow);
        h=FormHit{};h.t=q.t;h.flat=q.flat;h.normal=mix(n,q.normal,.7*snow).unit();h.colour=c;h.rough=s.ice?.30+.35*mid:std::clamp(.92-.5*skin-.2*rime,.3,.95);static const bool marked=[]{const char* v=std::getenv("PERI_CIV_SNOW");return v&&std::atoi(v)==1;}();if(marked&&snow>.02)h.rough=1.25+.25*snow;return true;
    }
    bool blocks(P o,P d,double from,double far,double pixel)const override{return rock->blocks_.trace(o,d,from,far,std::max(pixel,.004),nullptr);}
    static std::shared_ptr<const Form> make(unsigned seed,double){static std::mutex one;static std::map<std::string,std::shared_ptr<const Form>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[civ::rock::siteKey(seed)];if(!q)q=std::make_shared<StoneForm>(seed);return q;}
};
// The snow that lies on a town: roofs, drifts, post feet (civ/rock/snowcover.hpp). Marked by its share, so the scene lights it like its own ground.
struct SnowForm final:Form {
    std::shared_ptr<civ::rock::SnowCover> snow;
    explicit SnowForm(unsigned seed):snow(civ::rock::snowOf(seed)){const auto g=civ::rock::Record::open();const double m=(g.nx-1)*.5*g.step;double a=1e9,b=-1e9;for(float v:g.h){a=std::min(a,double(v));b=std::max(b,double(v));}lo={-m,a-2,-m};hi={m,b+14,m};}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{
        civ::rock::SnowCover::Hit q;if(!snow->trace(o,d,from,far,pixel,&q))return false;h=FormHit{};h.t=q.t;h.flat=h.normal=q.normal;const P p=q.at;const double px=pixel*q.t;
        if(px<.05){const auto n=[&](double x,double y,double z){return civ::rock::noise3(x/.085,y/.085,z/.085,77);};const double e=.02,k=.055*std::clamp(1.5-px/.03,0.,1.),m=n(p.x,p.y,p.z);h.normal=(h.normal-P{n(p.x+e,p.y,p.z)-m,n(p.x,p.y+e,p.z)-m,n(p.x,p.y,p.z+e)-m}*(k/e*.085)).unit();}      // packed grain
        double hollow=0;      // -.75 to .75: how deep in the fine furrows; there less of the sky is seen, so the relief shows in the shade too
        if(px<.12){const P w=snow->wind;const double a=p.x*w.x+p.z*w.z,b=p.x*w.z-p.z*w.x;const auto n=[&](double x,double y){return civ::rock::noise3(x/.44,2.5,y/.14,78)+.5*civ::rock::noise3(x/.15,4.5,y/.055,79)*std::clamp(1.5-px/.025,0.,1.);};const double e=.02,k=.022*std::clamp(1.5-px/.06,0.,1.),m=n(a,b),da=(n(a+e,b)-m)*k/e,db=(n(a,b+e)-m)*k/e;hollow=std::clamp(1.5-px/.06,0.,1.)*(m-.75);h.normal=(h.normal-P{w.x*da+w.z*db,0,w.z*da-w.x*db}).unit();}      // the wind's fine furrows
        if(px<.30){const P w=snow->wind;const double a=p.x*w.x+p.z*w.z,b=p.x*w.z-p.z*w.x,keep=std::clamp(1.5-px/.15,0.,1.);const auto n=[&](double x,double y){return civ::rock::noise3(x/1.7,6.5,y/.62,85)+.45*civ::rock::noise3(x/.66,9.5,y/.31,86);};const double e=.06,k=.038*keep,m=n(a,b),da=(n(a+e,b)-m)*k/e,db=(n(a,b+e)-m)*k/e;hollow=std::clamp(hollow+1.1*keep*(m-.72),-1.1,1.1);h.normal=(h.normal-P{w.x*da+w.z*db,0,w.z*da-w.x*db}).unit();}      // and its long ripples, half a metre apart: seen from farther off, and in the shade by the sky alone
        double bare=0;
        if(q.field){      // where the snow runs out, the ice of the glacier: dark and clear, white threads of old cracks, bubbles, hoar in flat patches. The rim is dust, not a sheet's edge
            const auto n=[&](double s,double y){return civ::rock::noise3(p.x/s,y,p.z/s,83);};const double grit=px<.06?n(.045,3.5)-.5:0,mid=n(1.7,5.5),fine=n(.33,7.5);bare=1-std::clamp((q.deep+.012*grit+.016*(fine-.5)-.004)/.030,0.,1.);
            if(bare>0){P c=P{.075,.135,.175}+(P{.22,.33,.40}-P{.075,.135,.175})*std::clamp(.9*mid+.5*(fine-.5),0.,1.);
                if(px<.10){const auto a=civ::rock::skinAt(p.x+.25*(fine-.5),p.z+.25*(mid-.5),1.9,1,91),b=civ::rock::skinAt(p.x,p.z+.12*(fine-.5),.57,1,92);const double wide=std::max(.012,.7*px),old=std::exp(-std::pow(a.edge/wide,2.))*(.35+.65*fine),thin=std::exp(-std::pow(b.edge/std::max(.006,.7*px),2.))*std::clamp(3*mid-1.4,0.,1.)*std::clamp(1.5-px/.03,0.,1.);c=c+(P{.55,.66,.73}-c)*std::clamp(.75*old*std::min(1.,.012/wide*1.6)+.45*thin,0.,.8);}
                const double dots=px<.03?std::clamp(9*(n(.028,9.5)-.74),0.,1.)*std::clamp(2*mid-.6,0.,1.):0,hoar=std::clamp((.6*mid+.4*fine+.35*grit-.50)*5,0.,1.);c=c+(P{.60,.70,.76}-c)*std::clamp(.5*dots+.55*hoar,0.,.85);
                const double share=1-bare;h.colour=c+(P{.80,.85,.90}*(.90+.10*share)-c)*share;h.colour=h.colour+(P{.17,.15,.13}-h.colour)*std::clamp(q.dirt*(.75+1.1*grit)*.7,0.,.8);static const bool marked_=[]{const char* v=std::getenv("PERI_CIV_SNOW");return v&&std::atoi(v)==1;}();h.rough=bare>.5?.30+.45*hoar+.25*(1-bare):marked_?1.25+.25*share:.95;if(bare>.5)h.normal=(h.normal*.12+q.normal*.88).unit();return true;}}
        const double share=std::clamp(q.deep/.035,.25,1.);h.colour=P{.80,.85,.90}*(.90+.10*share);if(q.dirt>0){const double g=px<.06?civ::rock::noise3(p.x/.045,3.5,p.z/.045,83)-.5:0;h.colour=h.colour+(P{.24,.21,.18}-h.colour)*std::clamp(q.dirt*(.8+.4*g)*.42,0.,.45);}static const bool marked=[]{const char* v=std::getenv("PERI_CIV_SNOW");return v&&std::atoi(v)==1;}();{const double crust=px<.2?civ::rock::noise3(p.x/.42,8.5,p.z/.42,84)-.5:0;// grain at three sizes: in the shade, where no sun draws the relief, it is all that tells snow from paint
            const double lump=px<.10?(civ::rock::noise3(p.x/.17,12.5,p.z/.15,87)-.5)*std::clamp(1.5-px/.07,0.,1.):0,corn=px<.03?(civ::rock::noise3(p.x/.034,14.5,p.z/.034,88)-.5)*std::clamp(1.5-px/.018,0.,1.):0;h.colour=h.colour*(1+.26*std::min(hollow,.45)+.17*crust+.17*lump+.16*corn);}h.rough=marked?1.25+.25*share:.95;return true;
    }
    double coarseShadow()const override{return .11;}      // the height map of the snow has a point every 11 cm
    bool blocks(P o,P d,double from,double far,double pixel)const override{return snow->trace(o,d,from,far,std::max(pixel,.002),nullptr);}
    static std::shared_ptr<const Form> make(unsigned seed,double){static std::mutex one;static std::map<std::string,std::shared_ptr<const Form>> all;std::lock_guard<std::mutex> hold(one);auto& q=all[civ::rock::siteKey(seed)];if(!q)q=std::make_shared<SnowForm>(seed);return q;}
};
inline std::shared_ptr<const Form> handBoard(unsigned s,double){return std::make_shared<HandBoard>(s);}
// Two neutral blocks for judging light against paint, only for tests (city.py plates=x,y,z): left white, 80 of 100 thrown back, right grey, 18 of 100. 5 m wide and high, no grain, no gloss.
struct TestPlates final:Form {
    TestPlates(){lo={-5.5,0,-6};hi={5.5,5,0};}
    bool trace(P o,P d,double from,double far,double,FormHit& h)const override{bool any=false;for(int e:{0,1}){double t=0;int s=0;if(!HandBoard::slab(o,d,{e?.5:-5.5,0,-6},{e?5.5:-.5,5,0},from,far,t,s))continue;h=FormHit{};h.t=far=t;h.flat=h.normal=P{s==0?(d.x>0?-1.:1.):0,s==1?(d.y>0?-1.:1.):0,s==2?(d.z>0?-1.:1.):0};const double c=e?.18:.80;h.colour={c,c,c};h.rough=1;static const bool snowy=std::getenv("PERI_PLATES_SNOW")!=nullptr;if(snowy&&!e){h.colour={.80,.85,.90};h.rough=1.5;}any=true;}return any;}
};
inline std::shared_ptr<const Form> testPlates(unsigned,double){return std::make_shared<TestPlates>();}
inline Make maker(const std::string& name){return name=="plates"?&testPlates:name=="handboard"?&handBoard:name=="crag"?&CragForm::make:name=="ropes"?&RopeForm::make:name=="snow"?&SnowForm::make:name=="stones"?&StoneForm::make:name=="needle"?&CragForm::needle:name=="crustbridge"?&CrustForm::make<true>:name=="crustbow"?&CrustForm::make<false>:name=="cliffrock"?&LipForm::make:name=="ashhill"?&AshForm::make:nullptr;}
}
