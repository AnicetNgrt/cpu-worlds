#pragma once
// Everything that glows, as Forms of civ/engine/render/civ-form.hpp: names for maker(), spots for the lamp source, light that stands in the air.
//   brush-0..5 enamel-0..5 neon-0..5 opal-0..5 points-0..5   street signs of sign-kit.hpp; the seed is Owner::pack(trade, script, age, number, who, lamp)
//   throw-0..4                                  picture thrown on the wall below, the wall beside, the paving, a curtain of mist, a column of steam; same seed
//   holo-counter (22 cm wide, on its own shelf: z = 0 the wall) holo-shop (1.1 m) holo-front (3 m) holo-square (9 m)          motif from the trade; same seed; origin on what the projector stands on
//   sign-tubes sign-board sign-tram screen-arrivals screen-tide lamp-<trade> cut-0 cut-1 letters-0..2      older ones, any seed
//   holo-stall holo-tide holo-tram holo-hand    creature, cabin and hand of holo-work.hpp, any seed
// Wall forms: z = 0 the wall, z > 0 the street, y = 0 middle of the sign (throw: the arm). brush-3 stands on the ground: y = 0 is the paving.
#include "civ-form.hpp"
#include "holo-kit.hpp"
#include "screen.hpp"
#include <algorithm>
#include <array>
#include <string>
namespace civcity::glow {
namespace g=civ::glow;
// What a glowing form has besides its body. Ask with dynamic_cast<const Bright*>(form), once per form and not once per ray.
struct Bright {virtual ~Bright()=default;virtual std::vector<g::Spot> spots()const=0;virtual bool wanders()const{return false;}      // true: its lamps move or change from moment to moment

    virtual bool volume(P& lo,P& hi)const{(void)lo;(void)hi;return false;}                                                     // box of the light in the air, in the form's axes; false: air() is always nothing
    virtual bool asks(P eye,double pixel)const{(void)eye;(void)pixel;return true;}                                            // eye in the form's axes; false: from there air() is nothing for every ray
    virtual P air(P o,P d,double from,double far,double pixel)const{(void)o;(void)d;(void)from;(void)far;(void)pixel;return {0,0,0};}};   // to add to whatever lies at `far`, linear, before the film
// A lens is bright only for who looks into its beam; from the side it is a dark glass. c: cosine between its axis and the way to the eye.
}
namespace civ::glow {inline double lensSeen(double c){return .02+.98*wall::part::soft((c-.62)/.30);}}
namespace civcity::glow {
inline bool give(const g::Shine& s,FormHit& h){h=FormHit{};h.t=s.t;h.flat=s.flat;h.normal=s.normal;h.colour=s.colour;h.glow=s.glow;h.rough=s.rough;h.metal=s.metal;return true;}
template<class S> struct Lit final:Form,Bright {
    S sign;template<class... A> explicit Lit(A... a):sign(a...){lo=sign.lo;hi=sign.hi;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{g::Shine s;return sign.trace(o,d,from,far,pixel,s)&&give(s,h);}
    bool blocks(P o,P d,double from,double far,double)const override{civ::Hit h;h.t=far;return sign.body.tree->trace(o,d,from,h,true);}
    const civ::Tree* solids()const override{return sign.body.tree.get();}
    std::vector<g::Spot> spots()const override{return sign.spots;}
};
struct Kit final:Form,Bright {
    g::Maker sign;Kit(int craft,int var,unsigned seed,double t):sign(craft,var,seed,t){lo=sign.lo;hi=sign.hi;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{g::Shine s;return sign.trace(o,d,from,far,pixel,s)&&give(s,h);}
    // A shadow ray needs the plate, not its tubes.
    bool blocks(P o,P d,double from,double far,double)const override{return sign.blocks(o,d,from,far);}
    std::vector<g::Spot> spots()const override{return sign.spots;}
    bool volume(P& a,P& b)const override{a=lo;b=hi;if(sign.shines())return true;if(sign.f->hood.empty())return false;a={1e9,1e9,1e9};b=a*-1.;for(const auto& h:sign.f->hood){a={std::min(a.x,h.at.x-.1),std::min(a.y,h.at.y-.1),std::min(a.z,h.at.z-.1)};b={std::max(b.x,h.at.x+.1),std::max(b.y,h.at.y+.1),std::max(b.z,h.at.z+.1)};}return true;}
    bool asks(P eye,double pixel)const override{return sign.gives(eye,pixel);}
    P air(P o,P d,double from,double far,double pixel)const override{return sign.air(o,d,from,far,pixel);}
};
struct Thrown final:Form,Bright {
    g::Throw sign;Thrown(int where,unsigned seed,double t):sign(where,seed,t){lo=sign.bodyLo;hi=sign.bodyHi;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{g::Shine s;if(!sign.trace(o,d,from,far,pixel,s))return false;give(s,h);h.glow=h.glow*(g::lensSeen(-d.dot((sign.at.c-sign.lens).unit()))*(1-civ::wall::part::soft((h.t*pixel-.012)/.03)));return true;}
    bool blocks(P o,P d,double from,double far,double)const override{civ::Hit h;h.t=far;return sign.body.tree->trace(o,d,from,h,true);}
    const civ::Tree* solids()const override{return sign.body.tree.get();}
    std::vector<g::Spot> spots()const override{return sign.spots;}
    bool volume(P& a,P& b)const override{a=sign.lo;b=sign.hi;return true;}
    P air(P o,P d,double from,double far,double pixel)const override{return sign.light(o,d,from,far,pixel);}
};
template<class L> struct InAir final:Form,Bright {                // a hologram over its ring of lenses
    L light;std::shared_ptr<const g::RingProjector> box;P lift;
    InAir(L l,double size,unsigned seed):light(std::move(l)),box(g::keptBy<g::RingProjector>(uint64_t(seed)<<16|uint64_t(size*100),[&]{return std::make_shared<g::RingProjector>(size,seed,g::even({.10,.80,1.}));})),lift{0,box->foot(),0}{lo=box->lo+lift;hi=box->hi+lift;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{g::Shine s;if(!box->trace(o-lift,d,from,far,pixel,s))return false;give(s,h);h.glow=h.glow*(g::lensSeen(-d.y)*(1-civ::wall::part::soft((h.t*pixel-.012)/.03)));return true;}
    bool blocks(P o,P d,double from,double far,double)const override{civ::Hit h;h.t=far;return box->body.tree->trace(o-lift,d,from,h,true);}
    static std::vector<g::Spot> of(const g::Quick& q){return q.spots;}template<class M> static std::vector<g::Spot> of(const g::Hologram<M>& q){return q.spots();}
    std::vector<g::Spot> spots()const override{auto a=of(light);for(auto& q:a)q.at=q.at+lift;return a;}
    bool volume(P& a,P& b)const override{a=light.lo+lift;b=light.hi+lift;return true;}
    P air(P o,P d,double from,double far,double pixel)const override{return light.light(o-lift,d,from,far,pixel);}
};
struct OnShelf final:Form,Bright {                                // the small one: on a bracket shelf by the door, z = 0 the wall, y = 0 the board
    InAir<g::Quick> holo;std::shared_ptr<const g::Body> shelf;P at{0,.012,.20};
    OnShelf(unsigned seed,double t):holo(g::Quick(.11,-1,seed,t),.11,seed),shelf(g::keptBy<g::Body>(uint64_t(seed)<<8|251u,[&]{auto b=std::make_shared<g::Body>();const g::Body::Skin wood{civ::Timber},iron{civ::Dark};b->id=seed|1u;b->box({-.19,-.024,.012},{.19,.0,.34},wood);for(double x:{-.13,.13}){b->box({x-.012,-.20,0},{x+.012,.03,.006},iron);b->rod({x,-.030,.006},{x,-.030,.30},.006,iron);b->rod({x,-.19,.006},{x,-.032,.26},.005,iron);}b->cable({.06,.012,.26},{.15,-.12,.006},.05,.004,{civ::Dark,{.02,.02,.021},{},.6});b->close();return b;})){lo=shelf->lo;hi=shelf->hi;const P a=holo.lo+at,c=holo.hi+at;lo={std::min(lo.x,a.x),std::min(lo.y,a.y),std::min(lo.z,a.z)};hi={std::max(hi.x,c.x),std::max(hi.y,c.y),std::max(hi.z,c.z)};}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{g::Shine s;int i;bool any=false;if(shelf->trace(o,d,from,far,pixel,s,i))give(s,h),far=h.t,any=true;FormHit q;if(holo.trace(o-at,d,from,far,pixel,q))h=q,any=true;return any;}
    bool blocks(P o,P d,double from,double far,double pixel)const override{civ::Hit h;h.t=far;return shelf->tree->trace(o,d,from,h,true)||holo.blocks(o-at,d,from,far,pixel);}
    std::vector<g::Spot> spots()const override{auto a=holo.spots();for(auto& q:a)q.at=q.at+at;return a;}
    bool volume(P& a,P& b)const override{holo.volume(a,b);a=a+at;b=b+at;return true;}
    P air(P o,P d,double from,double far,double pixel)const override{return holo.air(o-at,d,from,far,pixel);}
};
using Made=std::shared_ptr<const Form>;
template<int C> Made kitMake(unsigned seed,double t){return std::make_shared<Kit>(C/6,C%6,seed,t);}
template<int W> Made throwMake(unsigned seed,double t){return std::make_shared<Thrown>(W,seed,t);}
template<int T> Made lampMake(unsigned seed,double t){return std::make_shared<Lit<g::Lantern>>(seed,t,T);}
template<int K> Made quickMake(unsigned seed,double t){static constexpr double size[4]={.11,.55,1.5,4.5};return std::make_shared<InAir<g::Quick>>(g::Quick(size[K],-1,seed,t),size[K],seed);}
template<int... I> constexpr std::array<Make,sizeof...(I)> kits(std::integer_sequence<int,I...>){return {{&kitMake<I>...}};}
template<int... I> constexpr std::array<Make,sizeof...(I)> lamps_(std::integer_sequence<int,I...>){return {{&lampMake<I>...}};}
inline Make maker(const std::string& name){
    static const auto kit=kits(std::make_integer_sequence<int,30>{});static const auto lamp=lamps_(std::make_integer_sequence<int,int(g::trades)>{});static const char* const craft[5]={"brush-","enamel-","neon-","opal-","points-"};
    for(int c=0;c<5;++c){const std::string s=craft[c];if(name.size()==s.size()+1&&name.compare(0,s.size(),s)==0){const int v=name.back()-'0';return v>=0&&v<6?kit[size_t(c*6+v)]:nullptr;}}
    for(int k=0;k<g::trades;++k)if(name==g::lampName[k])return lamp[size_t(k)];
    static const Make thrown[5]={&throwMake<0>,&throwMake<1>,&throwMake<2>,&throwMake<3>,&throwMake<4>};if(name.size()==7&&name.compare(0,6,"throw-")==0&&name[6]>='0'&&name[6]<'5')return thrown[name[6]-'0'];
    if(name=="holo-counter")return [](unsigned seed,double t)->Made{return std::make_shared<OnShelf>(seed,t);};if(name=="holo-shop")return &quickMake<1>;if(name=="holo-front")return &quickMake<2>;if(name=="holo-square")return &quickMake<3>;
    if(name=="sign-tubes")return [](unsigned seed,double t)->Made{return std::make_shared<Lit<g::Tubes>>(seed,t);};
    if(name=="sign-board")return [](unsigned seed,double t)->Made{return std::make_shared<Lit<g::Painted>>(seed,t);};
    if(name=="sign-tram")return [](unsigned seed,double t)->Made{return std::make_shared<Lit<g::LightBox>>(seed,t);};
    if(name=="cut-0")return [](unsigned seed,double t)->Made{return std::make_shared<Lit<g::Cut>>(seed,t,false);};
    if(name=="cut-1")return [](unsigned seed,double t)->Made{return std::make_shared<Lit<g::Cut>>(seed,t,true);};
    if(name=="letters-0")return [](unsigned seed,double t)->Made{return std::make_shared<Lit<g::Letters>>(seed,t,0,1.1,4.);};
    if(name=="letters-1")return [](unsigned seed,double t)->Made{return std::make_shared<Lit<g::Letters>>(seed,t,1,1.1,4.);};
    if(name=="letters-2")return [](unsigned seed,double t)->Made{return std::make_shared<Lit<g::Letters>>(seed,t,2,1.1,4.);};
    if(name=="screen-arrivals")return [](unsigned seed,double t)->Made{return std::make_shared<Lit<g::Screen>>(seed,t,g::Screen::Arrivals,.010);};
    if(name=="screen-tide")return [](unsigned seed,double t)->Made{return std::make_shared<Lit<g::Screen>>(seed,t,g::Screen::Tide,.016);};
    if(name=="holo-stall")return [](unsigned seed,double t)->Made{using H=g::Hologram<g::Creature>;return std::make_shared<InAir<H>>(H(.62,seed,t,false,g::Trade),.62,seed);};
    if(name=="holo-tide")return [](unsigned seed,double t)->Made{using H=g::Hologram<g::Creature>;return std::make_shared<InAir<H>>(H(24.,seed,t,true,g::Water),24.,seed);};
    if(name=="holo-tram")return [](unsigned seed,double t)->Made{using H=g::Hologram<g::Cabin>;return std::make_shared<InAir<H>>(H(2.4,seed,t,false,g::Traffic),2.4,seed);};
    if(name=="holo-hand")return [](unsigned seed,double t)->Made{using H=g::Hologram<g::Hand>;return std::make_shared<InAir<H>>(H(6.5,seed,t,false,g::Faith),6.5,seed);};
    return nullptr;
}
// Who shines in the air along a ray. Without this every pixel would ask every sign. Filled once per picture, for its eye; then a look-up costs a few nanoseconds where nothing is.
struct Airy {
    struct One {const Bright* form;P at;double c=1,s=0;P mid;double radius=0;P lo,hi;
        P into(P v)const{return {c*v.x-s*v.z,v.y,s*v.x+c*v.z};}};         // spin as Stand: 0: the form's z looks north, its x east
    static constexpr int side=64;std::vector<One> all;std::vector<unsigned> from;std::vector<unsigned short> list;P eye;
    static int tile(P d){const double x=std::abs(d.x),y=std::abs(d.y),z=std::abs(d.z);int f;double u,v,m;if(x>=y&&x>=z)f=d.x<0,m=x,u=d.y,v=d.z;else if(y>=z)f=2+(d.y<0),m=y,u=d.x,v=d.z;else f=4+(d.z<0),m=z,u=d.x,v=d.y;const auto k=[&](double q){return std::min(side-1,int((q/m*.5+.5)*side));};return (f*side+k(v))*side+k(u);}
    static P middle(int n){const int f=n/(side*side);const double u=((n%side)+.5)/side*2-1,v=((n/side%side)+.5)/side*2-1,s=f&1?-1:1;return (f<2?P{s,u,v}:f<4?P{u,s,v}:P{u,v,s}).unit();}
    void add(const Form* form,P at,double spin){const auto* b=dynamic_cast<const Bright*>(form);P a,h;if(!b||!b->volume(a,h))return;One o;o.form=b;o.at=at;o.c=std::cos(spin);o.s=std::sin(spin);const P m=(a+h)*.5;o.mid=at+P{o.c*m.x+o.s*m.z,m.y,o.c*m.z-o.s*m.x};o.radius=(h-a).size()*.5;o.lo=a;o.hi=h;all.push_back(o);}
    void set(P eye_,double pixel){
        tree.clear();order.resize(all.size());for(size_t i=0;i<all.size();++i)order[i]=int(i);if(!all.empty())grow(0,int(all.size()));
        eye=eye_;const int n=6*side*side;std::vector<std::vector<unsigned short>> hold(static_cast<size_t>(n));for(size_t i=0;i<all.size();++i){const P q=all[i].mid-eye;const double far=q.size(),R=all[i].radius+1.5*far*pixel;const One& o=all[i];if(!o.form->asks(o.into(eye-o.at),pixel))continue;const P e=o.into(eye-o.at);const bool every=far<=R*1.001;const P w=every?P{0,1,0}:q*(1/far);const double wide=every?4.:std::asin(R/far)+1.5/side;static const std::vector<P> way=[]{std::vector<P> v(6*side*side);for(size_t k=0;k<v.size();++k)v[k]=middle(int(k));return v;}();const double least=wide>=M_PI?-2.:std::cos(wide);for(int k=0;k<n;++k){if(!every&&way[size_t(k)].dot(w)<least)continue;const P v=o.into(way[size_t(k)]);const double more=(1.5*pixel+1.45/side)*(far+all[i].radius);double t0=0,t1=1e9;const double p_[3]={e.x,e.y,e.z},v_[3]={v.x,v.y,v.z},l_[3]={o.lo.x-more,o.lo.y-more,o.lo.z-more},h_[3]={o.hi.x+more,o.hi.y+more,o.hi.z+more};for(int c=0;c<3;++c){const double iv=1/(std::abs(v_[c])<1e-12?1e-12:v_[c]),x=(l_[c]-p_[c])*iv,y=(h_[c]-p_[c])*iv;t0=std::max(t0,std::min(x,y));t1=std::min(t1,std::max(x,y));}if(t0<=t1)hold[size_t(k)].push_back((unsigned short)i);}}
        from.assign(1,0);list.clear();for(const auto& h:hold){list.insert(list.end(),h.begin(),h.end());from.push_back(unsigned(list.size()));}}
    bool empty()const{return all.empty();}
    // The same along any other ray, for mirrors: o where it starts, before: metres from the eye to there, spread: opening of the ray by the mirror's roughness.
    // Boxes in a tree; the forms that are only given by their share at the eye's distance are asked again at the mirror's.
    struct Branch {P lo,hi;int a,b;};std::vector<Branch> tree;std::vector<int> order;
    int grow(int a,int e){const int me=int(tree.size());tree.push_back({});P lo{1e30,1e30,1e30},hi=lo*-1.;for(int i=a;i<e;++i){const One& q=all[size_t(order[size_t(i)])];lo={std::min(lo.x,q.mid.x-q.radius),std::min(lo.y,q.mid.y-q.radius),std::min(lo.z,q.mid.z-q.radius)};hi={std::max(hi.x,q.mid.x+q.radius),std::max(hi.y,q.mid.y+q.radius),std::max(hi.z,q.mid.z+q.radius)};}
        Branch b{lo,hi,a,a-e};if(e-a>2){const bool x=hi.x-lo.x>hi.z-lo.z;const int m=(a+e)/2;std::nth_element(order.begin()+a,order.begin()+m,order.begin()+e,[&](int p,int q){const One& u=all[size_t(p)];const One& v=all[size_t(q)];return x?u.mid.x<v.mid.x:u.mid.z<v.mid.z;});b.a=grow(a,m);b.b=grow(m,e);}tree[size_t(me)]=b;return me;}
    P along(P o,P d,double far,double pixel,double before,double spread)const{
        P sum{0,0,0};if(tree.empty())return sum;const auto inv=[](double e){return 1/(std::abs(e)<1e-12?1e-12:e);};const double ix=inv(d.x),iy=inv(d.y),iz=inv(d.z);int st[64],n=0;st[n++]=0;
        while(n){const Branch& b=tree[size_t(st[--n])];const double ax=(b.lo.x-o.x)*ix,bx=(b.hi.x-o.x)*ix,ay=(b.lo.y-o.y)*iy,by=(b.hi.y-o.y)*iy,az=(b.lo.z-o.z)*iz,bz=(b.hi.z-o.z)*iz;if(std::max({std::min(ax,bx),std::min(ay,by),std::min(az,bz),0.})>std::min({std::max(ax,bx),std::max(ay,by),std::max(az,bz),far+.6}))continue;
            if(b.b>=0){st[n++]=b.a;st[n++]=b.b;continue;}
            for(int i=b.a;i<b.a-b.b;++i){const One& q=all[size_t(order[size_t(i)])];const double t=std::max(.2,(q.mid-o).dot(d));sum=sum+q.form->air(q.into(o-q.at),q.into(d),.004,far,pixel*(1+before/t)+spread);}}
        return sum;}
    // d: unit, from the eye, in the city's chart. far: where the ray ended. pixel as everywhere: width per metre.
    P light(P d,double far,double pixel)const{P sum{0,0,0};if(list.empty())return sum;const int k=tile(d);for(unsigned i=from[size_t(k)];i<from[size_t(k)+1];++i){const One& o=all[list[i]];const P q=o.mid-eye;const double t=q.dot(d)/d.dot(d),R=o.radius+1.5*t*pixel;const P off=q-d*t;if(off.dot(off)>R*R)continue;const P e=o.into(eye-o.at),w=o.into(d);const double more=1.5*std::max(0.,t)*pixel;double t0=0,t1=1e9;const double p_[3]={e.x,e.y,e.z},v_[3]={w.x,w.y,w.z},l_[3]={o.lo.x-more,o.lo.y-more,o.lo.z-more},h_[3]={o.hi.x+more,o.hi.y+more,o.hi.z+more};for(int c=0;c<3;++c){const double iv=1/(std::abs(v_[c])<1e-12?1e-12:v_[c]),x=(l_[c]-p_[c])*iv,y=(h_[c]-p_[c])*iv;t0=std::max(t0,std::min(x,y));t1=std::min(t1,std::max(x,y));}if(t0>t1||t0>far+more+.6)continue;sum=sum+o.form->air(e,w,.02,far,pixel);}return sum;}
};
}
