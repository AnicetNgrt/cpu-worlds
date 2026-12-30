#pragma once
#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <thread>
#include <vector>
// People for the real engine: civcity::Form (civ/engine/render/civ-form.hpp) around street.hpp and crowd.hpp. Surface only, no light.
// Own axes of the form: x right, y up, z AHEAD of the person (people.hpp looks along -z: turned here by half a circle). Feet on y = 0.
// Which level: by what a pixel covers, so binoculars bring the close form back. Between two levels outline and colour change over a stretch.
#include "far-light.hpp"
#include "place-air.hpp"
#include "street.hpp"
#include "table.hpp"
#include "groups.hpp"
#include "pilot.hpp"
#include "shape.hpp"
#include "quick-light.hpp"
#include "rays.hpp"
#include "walk.hpp"
#include "suit.hpp"
#include "circuit.hpp"
#include "home.hpp"
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <string_view>
#include <vector>
#ifdef CIV_FORM_EIGHT
#define CIV_EIGHT_OVER override
#else
#define CIV_EIGHT_OVER                                                         // an engine without the switch: only our own tests call it
#endif
namespace civ::life {
// Heads are kept for good, one for each face and age. While `headsAsked` is set, a maker on this thread only notes which head it needs.
struct HeadNeed {std::array<float,18> key;Who who;};
struct HeadShelf {std::map<std::array<float,18>,std::unique_ptr<Head>> made;std::mutex one;};
inline HeadShelf& headShelf(){static HeadShelf s;return s;}
inline thread_local std::vector<HeadNeed>* headsAsked=nullptr;
// make(i) for i below n calls makers. The heads they need are made side by side; of several who share one, the first in the list gives it its shape, as when they are made one after the other.
template<class Make> void warmHeads(size_t n,Make make){
    std::vector<std::vector<HeadNeed>> need(n);const auto each=[](size_t m,auto work){std::atomic<size_t> next{0};const auto run=[&]{for(size_t i;(i=next.fetch_add(1))<m;)work(i);};std::vector<std::thread> crew;for(size_t k=1;k<std::min<size_t>({m,8,std::max(1u,std::thread::hardware_concurrency())});++k)crew.emplace_back(run);run();for(auto& t:crew)t.join();};
    each(n,[&](size_t i){headsAsked=&need[i];make(i);headsAsked=nullptr;});
    HeadShelf& shelf=headShelf();std::map<std::array<float,18>,const Who*> first;for(const auto& l:need)for(const HeadNeed& q:l)if(!shelf.made.count(q.key))first.emplace(q.key,&q.who);
    std::vector<std::pair<std::array<float,18>,const Who*>> list(first.begin(),first.end());std::vector<std::unique_ptr<Head>> head(list.size());each(list.size(),[&](size_t i){head[i]=std::make_unique<Head>(*list[i].second);});
    {std::lock_guard<std::mutex> hold(shelf.one);for(size_t i=0;i<list.size();++i){auto& h=shelf.made[list[i].first];if(!h)h=std::move(head[i]);}}
}
struct Passing final : civcity::FarForm {
    Passer q;Quick fast;V shift;V hue[3];float share_[3]={0,0,0};V spot[8];float high[4];                    // shift: added to the person's own place (stairs); means seen from ahead, from the side, from above
    using Q=civcity::P;using Hit_=civcity::FormHit;
    static V in(Q p){return {float(-p.x),float(p.y),float(-p.z)};}
    static Q out(V p){return Q{double(-p.x),double(p.y),double(-p.z)};}
    // Up to where people are drawn in their fine form: metres at 1920 x 1080 without zoom, at half that height half as far. PEOPLE_FINE=m to compare.
    static float edge(){static const float m=[]{const char* e=std::getenv("PEOPLE_FINE");const float v=e?float(std::atof(e)):0;return v>1?v:6.5f;}();return m;}
    static float seen(double pixel){return float(pixel/.001019*6.5/edge());}                 // times the way: distance as it would look without zoom
    Passing(const Passing&)=delete;                                               // fast points into q
    explicit Passing(Passer p,V move={0,0,0},bool baked=true):q(std::move(p)),fast(q.f),shift(move){
        // PEOPLE_HEAD=0: the old head from simple shapes (no baking, .4 s less a person). PEOPLE_GREY=1: without hair and colour. Baked here, in the maker, before any thread draws.
        if(const char* e=std::getenv("PEOPLE_HEAD");baked&&!(e&&*e=='0')){const std::array<float,18> key=Net::from(q.p.w);if(headsAsked)headsAsked->push_back({key,q.p.w});else{HeadShelf& shelf=headShelf();std::lock_guard<std::mutex> hold(shelf.one);auto& h=shelf.made[key];      // the age belongs to it: roles give the same seed other ages
        if(!h)h=std::make_unique<Head>(q.p.w);q.p.skin=h.get();}}
        if(on("PEOPLE_GREY")){q.p.grey=true;q.p.w.hair=Shaved;q.p.w.beard=0;q.p.w.cap=false;}
        V a,b;q.f.box(a,b);a=a+shift;b=b+shift;lo={double(-b.x),double(a.y),double(-b.z)};hi={double(-a.x),double(b.y),double(-a.z)};means();buttons();spread();}
    static bool on(const char* name){const char* e=std::getenv(name);return e&&*e=='1';}
    // Everything is made with the person, nothing at the first ray: no thread ever waits for another (BUDGET.md).
    // Means from three sides, no rays: each body's own outline and colour; `cover` is what is left where they hide each other (meancheck.cpp).
    void means(){static constexpr float cover[3]={.414f,.358f,.207f};const V e=q.f.hi-q.f.lo;for(int k=0;k<3;++k){const V d=k==0?V{0,0,1}:k==1?V{1,0,0}:V{0,1,0};float sum=0;V c;
            for(int i=0;i<q.f.n;++i){const Prim& p=q.f.q[i];float a;if(p.egg_){const V u{dot(d,p.f.x)/p.r.x,dot(d,p.f.y)/p.r.y,dot(d,p.f.z)/p.r.z};a=3.14159f*p.r.x*p.r.y*p.r.z*len(u);}else{const V b=p.b-p.a;a=(p.ra+p.rb)*len(b-d*dot(b,d))+1.5708f*(p.ra*p.ra+p.rb*p.rb);}sum+=a;c=c+q.f.hue[p.m]*a;}
            const float box=k==0?e.x*e.y:k==1?e.z*e.y:e.x*e.z;share_[k]=std::min(.9f,cover[k]*sum/std::max(1e-6f,box));hue[k]=c*(1/std::max(1e-6f,sum));}}
    // The six buttons of a shirt at once, each let down onto the cloth from in front.
    void buttons(){Person& p=q.p;p.btns=0;if(p.w.coat>0?p.w.front!=1:(p.w.scarf||p.w.cut>=2))return;const float aside=p.w.coat>0?Tailor::aside*p.H:0.f;const Shape S(p);alignas(32) float y[8],t[8];for(int i=0;i<8;++i)y[i]=.065f*p.H-.052f*p.H*std::min(i,5);const W from=W(p.che.o)+W(p.che.x)*F8(aside)+W(p.che.y)*F8(_mm256_load_ps(y))+W(p.che.z)*F8(-.25f),to(p.che.z);F8 T(0.f);
        F8 d;for(int n=0;n<60;++n){d=S.outer(from+to*T,.001f);const M8 on=(d>F8(.0004f))&(T<F8(.3f));if(!any(on))break;T=T+sel(on,d*F8(.85f),F8(0.f));}alignas(32) float left[8];_mm256_store_ps(left,d.v);
        _mm256_store_ps(t,T.v);for(int i=0;i<6;++i)if(t[i]<.3f&&std::abs(left[i])<.002f)p.btn[p.btns++]=p.che.out({aside,y[i],t[i]-.25f});}
    // The 8 spots of far-light.hpp, and how much of each a place on the body takes.
    void spread(){const Person& p=q.p;const V feet=(p.foot[0].o+p.foot[1].o)*.5f+V{0,.10f*p.k,0};const V at[4]={feet,p.pel.o,p.che.o,p.hd.o},back[4]={p.pel.z,p.pel.z,p.che.z,p.hd.z};const float deep[4]={.20f,.20f,.20f,.17f};
        for(int i=0;i<4;++i){V b{back[i].x,0,back[i].z};b=unit(b)*(deep[i]*p.k);spot[2*i]=at[i]-b+shift;spot[2*i+1]=at[i]+b+shift;high[i]=at[i].y+shift.y;}for(int i=1;i<4;++i)high[i]=std::max(high[i],high[i-1]+.12f);}
    void places(Q (&at)[civcity::spots])const override{for(int i=0;i<8;++i)at[i]=out(spot[i]);}
    void own(Q at,Q normal,double seen_,civcity::OwnLight& l)const override{l.stored=ease(7.f,10.f,float(seen_));if(l.stored<=0)return;const V p=in(at),n=in(normal);l.sky=Shade::shelter(fast,p-shift,n);lay(p,n,l.mix);}
    void shaded(Q at,Q normal,const Q (&side)[3],civcity::OwnLight& l)const override{const V p=in(at),n=in(normal),s[3]={in(side[0]),in(side[1]),in(side[2])};Shade::sides(fast,p-shift,n,s,l.free);lay(p,n,l.mix);}
    void lay(V p,V n,float (&mix_)[8])const{for(float& x:mix_)x=0;int i=p.y<high[1]?0:p.y<high[2]?1:2;const float u=ease(high[i],high[i+1],p.y);for(int k=0;k<2;++k){const int j=2*(i+k);const V mid=(spot[j]+spot[j+1])*.5f,ahead=unit(spot[j]-spot[j+1]);const float f=ease(-1.f,1.f,dot(p-mid,ahead)*(1/.16f)*.5f+dot(n,ahead)*.5f),w=k?u:1-u;mix_[j]+=w*f;mix_[j+1]+=w*(1-f);}}
    double covers(Q o,Q d,double from,double far,double wide,Q& colour)const override{int m;const float s=Shade::shade(fast,in(o)-shift,in(d),float(from),float(std::min(far,1e4)),float(wide),m);if(s>0){const V c=q.f.hue[m];colour={c.x,c.y,c.z};}return s;}
    double beside(Q at,Q normal)const override{return Shade::shelter(fast,in(at)-shift,in(normal));}
    // Through a strong lens a person can be 100 km away: from 12 m on the ray begins just before the box, worked out in 64 bit, so that the outline does not depend on rounding.
    double begin(Q O,Q D,double from)const{const Q c=(lo+hi)*.5;const double s=(c-O).dot(D)-(hi-lo).size()*.5-.1;return s-from>12?s:from;}
    // Locks and curls as a direction of the surface, for the part of their height that is not there as a body (grown() in people.hpp).
    V lumped(V p,V n,float w,float g)const{const Who& o=q.p.w;const V c=q.p.hd.in(p)*(1/q.p.hs);if(g<=0||(c.y<.05f&&c.z<-.05f))return n;const bool curly=o.hair==Curly;
        auto lump=[&](V e){if(!curly)return .0052f*combed1(o,e,float(o.seed%23));const Curl1 c_=curl1(e,float(o.seed%29));return .0085f*c_.dome*(c_.each*.5f+.75f);};
        const float at=lump(c),s=std::max(.0015f,.45f*w);return unit(n-q.p.hd.turn(V{lump(c+V{s,0,0})-at,lump(c+V{0,s,0})-at,lump(c+V{0,0,s})-at}*(g/s)));}
    // The simple form with the same threads, checks, dust and strands as the fine one: both ask the same function, so nothing appears or goes on the way. w: width of a picture point there.
    // Curls are only a direction here: the bumps of the fine form, not its outline.
    Look plain(V p,V n,int m,float w)const{int kind=0;Look a=q.f.look(p,n,m,w,&kind);if(!kind||w>.028f)return a;const float u=ease(.016f,.028f,w);
        if(kind!=Locks){if(kind==Shirt||kind==Trouser||kind==Vest||kind==Scarf)a.hue=mix(q.p.look(p,a.n,kind,w,false).hue,a.hue,u);return a;}
        const Look b=q.p.look(p,n,Locks,w,false);const V v=lumped(p,b.n,w,keep(.02f,w));
        a.hue=mix(b.hue,a.hue,u);a.rough=mix(b.rough,a.rough,u);a.gloss=mix(b.gloss,a.gloss,u);a.soft=mix(b.soft,a.soft,u);a.n=unit(v*(1-u)+a.n*u);return a;}
    bool trace(Q O,Q D,double from,double far,double pixel,Hit_& h)const override{
        from=begin(O,D,from);if(far<=from)return false;
        const V d=in(D),o=in(O+D*from)-shift;const float most=float(std::min(far-from,1e4)),px=float(pixel),before=float(from);
        // Rays for sky and walls (pixel .4, no eye ray has more than .1) meet the simple bodies only, like shadows: a place on the simple cloth can lie under the
        // fine one, and a ray that began there was stopped at once. Half of every shirt beyond 7.75 m was black in the shade (darkcheck.cpp).
        const bool coarse=pixel>.1;
        // Surely beyond the close form: the simple bodies alone, asked once.
        if(coarse||seen(pixel)*(dot(q.f.mid-o,d)+before-1.5f)>9.f){float t;int m;V n;if(!fast.trace(o,d,most,t,m,&n,255,coarse?own():0.f))return false;const Look a=coarse?q.f.look(o+d*t,n,m,px*(t+before)):plain(o+d*t,n,m,px*(t+before));V fine=a.n;if(dot(n,d)>0)n=n-d*(1.001f*dot(n,d));if(dot(fine,d)>0)fine=n;h.t=from+t;h.flat=out(unit(n));h.normal=out(unit(fine));h.colour={a.hue.x,a.hue.y,a.hue.z};h.glow={0,0,0};h.rough=a.rough;h.metal=0;h.soft=a.soft;return true;}
        float t1;int m1;V n1;if(dot(q.f.mid-o,d)-float((hi-lo).size())*.5f-.1f>most||!q.f.trace(o,d,1e4f,.05f,t1,m1))return false;      // t1 is no safe measure against the limit: the swollen body met first can lie behind the real surface
                                          // nobody near this ray
        const float level=ease(6.5f,9.f,seen(pixel)*(t1+before));bool simple=false,close=false;float tc=0;int mc=0;V nc;Look a,b;const float reach=level>0&&level<1?1e4f:most;
        const bool carries=q.f.from[7]<q.f.from[8];float th=1e9f;int mh=0;V nh;const bool held=level>0&&level<1&&carries&&fast.trace(o,d,reach,th,mh,&nh,128);      // between the levels both surfaces must be known, also when the caller's limit lies between them
        if(level>0||q.f.from[7]<q.f.from[8]){simple=fast.trace(o,d,reach,t1,m1,&n1,held?127:level>0?255:128);if(simple)a=plain(o+d*t1,n1,m1,px*(t1+before));}      // what they carry is exact at every distance
        if(level<1){int part=127;Shape S(q.p);if(level>0)S.melt=&q.f,S.level=level;if(S.surface(q.f,o,d,reach,px,tc,mc,before,&part)){close=true;const V p=o+d*tc;float wide=std::max(.0003f,.45f*px*(tc+before));if(q.p.skin&&mc==Skin&&len(p-q.p.hd.o)<.17f){const V h=q.p.hd.in(p)*(1/q.p.hs);wide=std::max(wide,h.z<-.066f&&std::abs(h.x)<.052f&&h.y<.030f&&h.y>-.082f?.0011f:.0024f);}
            S.level=0;nc=S.normal(p,wide,part);      // direction of the close cloth, mixed below with the evened one of the simple form: the melting surface itself has a crease wherever two simple bodies meet
            b=q.p.look(p,nc,mc,px*(tc+before),level<=0);      // while melting, p can lie under the close cloth: that is not the lining
            if(mc==Locks)b.n=lumped(p,b.n,px*(tc+before),keep(.02f,px*(tc+before))*(1-grown(px*(tc+before))));}}
        if(level<=0&&simple&&close){if(t1<tc)close=false;else simple=false;}
        if(held&&th<most){const float body=close?tc:1e9f;
            if(th<body){const Look l=q.f.look(o+d*th,nh,mh,px*(th+before));V n=nh,fine=l.n;if(dot(n,d)>0)n=n-d*(1.001f*dot(n,d));if(dot(fine,d)>0)fine=n;h.t=from+th;h.flat=out(unit(n));h.normal=out(unit(fine));h.colour={l.hue.x,l.hue.y,l.hue.z};h.glow={0,0,0};h.rough=l.rough;h.metal=0;h.soft=l.soft;return true;}}
        if(level>0&&level<1){if(!close)return false;if(simple&&std::abs(t1-tc)>.05f)simple=false;}                                    // between the levels the melting surface alone decides (Shape::melt); colours of the simple form only where it lies at the same place
        if(!simple&&!close)return false;
        const float w=simple&&close?level:simple?1.f:0.f,t=close?tc:t1;if(!(t<most))return false;V n=simple&&close?unit(nc*(1-w)+n1*w):simple?n1:nc,fine=simple&&close?unit(b.n*(1-w)+a.n*w):simple?a.n:b.n;if(dot(n,d)>0)n=n-d*(1.001f*dot(n,d));if(dot(fine,d)>0)fine=n;
        const V c=simple&&close?mix(b.hue,a.hue,w):simple?a.hue:b.hue;h.t=from+t;h.flat=out(unit(n));h.normal=out(unit(fine));h.colour={c.x,c.y,c.z};h.glow={0,0,0};h.rough=simple&&close?mix(b.rough,a.rough,w):simple?a.rough:b.rough;h.metal=0;h.soft=simple&&close?mix(b.soft,a.soft,w):simple?a.soft:b.soft;return true;}
    // Eight neighbouring rays from one eye together (rays.hpp): only where the whole person is in the close form and nearer than 12 m. Same direction,
    // colour and things carried as in trace(). All eight are always worked out: the answer must not depend on who asked (regions of a picture).
    bool eights(Q O,double pixel)const CIV_EIGHT_OVER{const float a=len(q.f.mid-(in(O)-shift));return a<24.f&&seen(pixel)*(a+1.3f)<6.5f;}
    unsigned eight(Q O,const Q* D,double from,double far_,double pixel_,Hit_* h)const CIV_EIGHT_OVER{
        const V o=in(O)-shift;unsigned got=0;const unsigned on=255;const float px=float(pixel_);
        V d[8];float in_[8][7];int ask=0;for(int i=0;i<8;++i){d[i]=in(D[i]);for(float& v:in_[i])v=1e9f;if(on>>i&1&&q.f.enter(o,d[i],float(std::min(far_,1e4)),.03f,in_[i]))ask|=1<<i;}
        const bool carries=q.f.from[7]<q.f.from[8];if(!ask&&!carries)return 0;const Shape S(q.p);Eight r;if(ask)march(S,o,d,in_,ask,px,.9f,3,r);
        for(int i=0;i<8;++i)if(on>>i&1){const float least=float(from),most=float(std::min(far_,1e4)),p_=px;float t1=0;int m1=0;V n1;bool simple=carries&&fast.trace(o,d[i],most,t1,m1,&n1,128)&&t1>least,close=(r.on>>i&1)&&r.t[i]>least;if(simple&&close){if(t1<r.t[i])close=false;else simple=false;}if(!simple&&!close)continue;
            const float t=simple?t1:r.t[i];if(!(t<most))continue;const V p=o+d[i]*t;V n=n1;Look a;if(simple)a=q.f.look(p,n1,m1,p_*t);
            else{const int m=int(r.m[i]);n=r.n[i];if(q.p.skin&&m==Skin&&len(p-q.p.hd.o)<.17f){const V e=q.p.hd.in(p)*(1/q.p.hs);n=S.normal(p,std::max(std::max(.0003f,.45f*p_*t),e.z<-.066f&&std::abs(e.x)<.052f&&e.y<.030f&&e.y>-.082f?.0011f:.0024f),127);}a=q.p.look(p,n,m,p_*t);if(m==Locks)a.n=lumped(p,a.n,p_*t,keep(.02f,p_*t)*(1-grown(p_*t)));}
            V fine=a.n;if(dot(n,d[i])>0)n=n-d[i]*(1.001f*dot(n,d[i]));if(dot(fine,d[i])>0)fine=n;Hit_& b=h[i];b.t=t;b.flat=out(unit(n));b.normal=out(unit(fine));b.colour={a.hue.x,a.hue.y,a.hue.z};b.glow={0,0,0};b.rough=a.rough;b.metal=0;b.soft=a.soft;got|=1u<<i;}
        return got;}
    // Shadows: always the simple bodies. A ray that starts inside one of them (the skin differs by millimetres) is not stopped by that one.
    // pixel: width of a picture point at the start of the ray, in metres; 0: not known. Close up the shadow falls from the same fine surface the eye sees.
    bool blocks(Q O,Q D,double from,double far,double pixel)const override{from=begin(O,D,from);if(far<=from)return false;float t;int m;
        if(pixel>0&&seen(pixel)<9){const V o=in(O+D*from)-shift,d=in(D);const float most=float(std::min(far-from,1e4)),wide=float(pixel);if(q.f.from[7]<q.f.from[8]&&fast.trace(o,d,most,t,m,nullptr,128,own(),true))return true;if(Shade::pass(fast,o,d,.05f,most)<-.016f)return true;Shape S(q.p);S.level=ease(6.5f,9.f,seen(pixel));if(S.level>0)S.melt=&q.f;return S.surface(q.f,o,d,most,wide*.5f,t,m,1);}      // the same melting surface the eye sees
        return fast.trace(in(O+D*from)-shift,in(D),float(std::min(far-from,1e4)),t,m,nullptr,255,own(),true);}
    static float own(){static const float r=[]{const char* e=std::getenv("PEOPLE_SHADE");return e&&*e=='o'?0.f:.014f;}();return r;}
    bool average(Q D,Hit_& h,double& share)const override{const V d=in(D);const V a{std::abs(d.z),std::abs(d.x),std::abs(d.y)};const V e=(q.f.hi-q.f.lo);const float A[3]={a.x*e.x*e.y,a.y*e.z*e.y,a.z*e.x*e.z},all=std::max(1e-6f,A[0]+A[1]+A[2]);V c;float s=0,w=0;for(int k=0;k<3;++k){const float g=A[k]*share_[k];s+=g;c=c+hue[k]*g;w+=g;}
        const Q b=hi-lo;share=s/std::max(1e-6,double(a.x)*b.x*b.y+double(a.y)*b.z*b.y+double(a.z)*b.x*b.z);(void)all;c=c*(1/std::max(1e-6f,w));h.colour={c.x,c.y,c.z};h.glow={0,0,0};h.normal=h.flat=D*-1.;h.rough=.9;h.metal=0;return true;}
};
// Memory of people from earlier picture times is used again: fresh memory cost as much as making the person. Never read before it is written anew.
template<class T> struct Again {using value_type=T;Again()=default;template<class U> Again(const Again<U>&){}
    struct Store {std::mutex one;std::vector<void*> free;};static Store& store(){static Store* s=new Store;return *s;}
    T* allocate(size_t n){if(n==1){Store& s=store();std::lock_guard<std::mutex> hold(s.one);if(!s.free.empty()){void* p=s.free.back();s.free.pop_back();return static_cast<T*>(p);}}return static_cast<T*>(::operator new(n*sizeof(T),std::align_val_t(64)));}
    void deallocate(T* p,size_t n){if(n==1){Store& s=store();std::lock_guard<std::mutex> hold(s.one);if(s.free.size()<4096){s.free.push_back(p);return;}}::operator delete(p,std::align_val_t(64));}
    template<class U> bool operator==(const Again<U>&)const{return true;}template<class U> bool operator!=(const Again<U>&)const{return false;}};
// Makers. time: seconds; a still picture may leave it out. The climber's origin is the front edge of a tread, z up the stairs.
template<class T> std::shared_ptr<const civcity::Form> passing(T&& p,V move={0,0,0},bool baked=true){return std::allocate_shared<Passing>(Again<Passing>(),std::forward<T>(p),move,baked);}
// Somebody on the way: starts at the origin, walks `metres` straight ahead (+z), stands there. since: seconds since the start; the answer depends on nothing else.
// Seconds until they stand: walkSeconds(). slope: metres up per metre ahead. Several stretches one after the other: each its own form, begin the next when this one stands.
inline Way wayOf(const Who& w,double metres,double speed,double slope=0){return Way(metres,speed,.8,sizeOf(w,slope));}
inline double walkSeconds(unsigned seed,double metres,double speed,int work=Leisure,double slope=0){return wayOf(someone(seed,Place{},-1,work),metres,speed,slope).end();}
// The street: a cool summer day in the gorge city, 10 degrees (civ/CLIMATE-GORGE.md). PEOPLE_AIR=degrees for another place. Indoors nobody wears a coat.
// What a people dyes with: four strong dyes for the one good piece, five for shirts and skirts. OURS, set for the eight cultures of civ/history; PEOPLE_CULTURE=<name> in a place's settings.
inline void dyes(Place& q){struct Set {const char* name;V v[4];};static const Set all[8]={
        {"neon",{{.030f,.170f,.185f},{.300f,.040f,.110f},{.400f,.220f,.035f},{.045f,.060f,.190f}}},{"monolith",{{.360f,.200f,.060f},{.300f,.095f,.035f},{.030f,.052f,.105f},{.430f,.360f,.240f}}},
        {"terrace",{{.085f,.170f,.045f},{.440f,.250f,.035f},{.300f,.065f,.045f},{.110f,.200f,.270f}}},{"vault",{{.280f,.060f,.035f},{.050f,.100f,.210f},{.045f,.140f,.130f},{.120f,.135f,.045f}}},
        {"cable",{{.420f,.150f,.030f},{.036f,.070f,.165f},{.400f,.300f,.045f},{.085f,.150f,.175f}}},{"disc",{{.480f,.440f,.360f},{.360f,.110f,.075f},{.045f,.200f,.200f},{.150f,.050f,.120f}}},
        {"carver",{{.290f,.055f,.036f},{.036f,.070f,.165f},{.420f,.205f,.040f},{.140f,.045f,.070f}}},{"shipwright",{{.028f,.055f,.130f},{.310f,.050f,.035f},{.430f,.280f,.030f},{.045f,.150f,.130f}}}};
    // PEOPLE_DYES=r,g,b/r,g,b/r,g,b/r,g,b: a place's own four dyes (reflected light, 0 to 1), before PEOPLE_CULTURE. PEOPLE_BRIGHT=0..1: more dyed pieces a person. Both need PERI_CIV_PEOPLECOLOUR=1.
    if(const char* b=std::getenv("PEOPLE_BRIGHT"))if(*b)q.bright=std::clamp(float(std::atof(b)),0.f,1.f);
    if(const char* c=std::getenv("PEOPLE_DYES"))if(*c){V v[4];int n=0;const char* p=c;for(;n<4;++n){int used=0;if(std::sscanf(p,"%f,%f,%f%n",&v[n].x,&v[n].y,&v[n].z,&used)!=3||v[n].x<0||v[n].y<0||v[n].z<0||v[n].x>.8f||v[n].y>.8f||v[n].z>.8f)break;p+=used;if(*p=='/')++p;}
        if(n==4&&!*p){for(int i=0;i<4;++i)q.vivid[i]=q.dye[i]=v[i];q.dye[4]=V{.40f,.36f,.29f};return;}std::fprintf(stderr,"PERI_CIV: PEOPLE_DYES wants four colours r,g,b/r,g,b/r,g,b/r,g,b from 0 to .8: %s\n",c);}
    const char* e=std::getenv("PEOPLE_CULTURE");if(!e||!*e)return;for(const Set& s:all)if(!std::strcmp(s.name,e)){static const float share[8]={.42f,.30f,.34f,.30f,.33f,.33f,.30f,.34f};q.strong=share[&s-all];for(int i=0;i<4;++i)q.vivid[i]=s.v[i],q.dye[i]=s.v[i];q.dye[4]=V{.40f,.36f,.29f};return;}      // strong: how many of a hundred wear a strong dye
    std::fprintf(stderr,"PERI_CIV: PEOPLE_CULTURE=%s is not known, the common dyes stay\n",e);}
inline const Place& street(){static const Place p=[]{Place q;const char* e=std::getenv("PEOPLE_AIR");q.air=e&&*e?float(std::atof(e)):newLook()?PlaceAir::here():10.f;q.spread=.44f;if(newLook())dyes(q);return q;}();return p;}
enum Load {None,Stick,OnBack,OnHead};
// What somebody has with them on the way. Stick: its tip has one place on the ground for every step of the left foot, so it cannot slide either.
inline Passer loaded(Who w,const Way& way,double since,float slope,int load){
    if(load==OnHead)w.cap=false;Stance s=stepping(w,way,since,{0,1.45f,-4},false,slope);const Turn g({0,0,0},0);const float H=w.tall,k=H/1.72f;
    if(load==Stick){const double t=std::clamp(since,0.,way.end());const Way::Foot f=way.foot(1,way.gait(t),H);const float z=f.ahead+.10f*k;const V tip=g(.25f*k,1.4f*f.up+slope*z,z),grip=g(.235f*k,s.hips.y-.035f*H,.13f*k+.42f*f.ahead),ax=unit(grip-tip);s.lean+=.07f;
        s.hand[0]=hold(grip-ax*.02f,across(g.dir(-.25f,-.15f,1),ax),across(g.dir(-1,0,-.2f),ax),.0125f,k,ax);s.hand[0].pole=g.dir(.5f,-.2f,-1);Passer q(w,s);q.f.thing(Wood,tip,grip+ax*.035f,.0095f,.0125f);const V side=unit(cross(ax,g.r));q.f.thing(Wood,grip+ax*.035f-side*.045f,grip+ax*.030f+side*.055f,.0135f,.0115f);q.f.close();return q;}
    if(load==OnBack){s.lean+=.13f;s.tilt+=.03f;const Person b(w,s,false);const float out=(.066f*mix(1,b.bw,.6f)+.010f)*H;
        for(int i=0;i<2;++i){const float e=i?-1.f:1.f;const V at=b.che.out(V{e*.062f*H,.030f*H,-out-.012f});s.hand[i]=hold(at,unit(b.che.y*.75f-b.che.x*(e*.5f)-b.che.z*.2f),unit(b.che.z),.011f,k,b.che.y);s.hand[i].pole=g.dir(e*.7f,-1,-.1f);}
        Passer q(w,s);const Frame& c=q.p.che;const float R=.135f*k;const V low=c.out(V{0,-.115f*H,out+R*.92f}),top=c.out(V{0,.115f*H,out+R*1.12f}),up=unit(top-low);q.f.thing(Straw,low,top,R*.84f,R*1.10f,true);q.f.thing(Wood,top-up*.012f,top+up*.012f,R*1.14f,R*1.14f,true);q.f.thing(Scarf,top-up*.05f,top+up*.055f,R*.80f,R*.62f);
        for(float e:{1.f,-1.f}){const V a=c.out(V{e*.055f*H,.112f*H,out*.55f}),m=c.out(V{e*.058f*H,.120f*H,-.012f*H}),n=c.out(V{e*.062f*H,.030f*H,-out-.008f}),z=c.out(V{e*.085f*H,-.060f*H,-out*.35f});q.f.thing(Wood,a,m,.011f,.011f);q.f.thing(Wood,m,n,.011f,.011f);q.f.thing(Wood,n,z,.011f,.011f);}
        q.f.hue[Straw]={.40f,.28f,.13f};q.f.hue[Scarf]=mix(w.under,V{.45f,.38f,.27f},.5f);q.f.close();return q;}
    if(load==OnHead){s.lean*=.5f;s.look=g(0,1.55f,6);const Person b(w,s,false);const V up=unit(b.hd.y+V{0,1.5f,0}),low=b.hd.o+b.hd.y*(.128f*b.hs)+up*.022f;const float R=.185f*k;
        s.hand[0]=rest(low+up*.075f+g.r*(R*1.06f+.014f),unit(V{0,1,0}-g.r*.15f+g.f*.15f),g.r*-1.f,.45f);s.hand[0].pole=g.dir(1,-.7f,.1f);Passer q(w,s);
        q.f.thing(Scarf,low-up*.026f,low+up*.004f,.072f*k,.076f*k,true);q.f.thing(Straw,low,low+up*.150f,R*.80f,R*1.06f,true);q.f.thing(Wood,low+up*.142f,low+up*.162f,R*1.11f,R*1.11f,true);for(int i=0;i<5;++i){const float a=i*1.2566f+float(w.seed%7);q.f.thing(Scarf,low+up*.150f+g.r*(same::cos(a)*R*.52f)+g.f*(same::sin(a)*R*.52f),low+up*.176f+g.r*(same::cos(a)*R*.50f)+g.f*(same::sin(a)*R*.50f),.052f,.044f);}
        q.f.hue[Straw]={.42f,.30f,.14f};q.f.hue[Scarf]={.42f,.13f,.04f};q.f.close();return q;}
    return Passer(w,s);}
inline std::shared_ptr<const civcity::Form> walkingForm(unsigned seed,double metres,double speed,double since,float slope=0,int work=Leisure,int load=None){const Who w=someone(seed,street(),-1,work);const Way way=wayOf(w,metres,speed,slope);
    const float gone=float(way.road(std::clamp(since,0.,way.last)));return passing(loaded(w,way,since,slope,load),V{0,slope*gone,-gone});}
// Walker number n of laps(), seen from the first point of its route: only the game time decides where on the lap it is.
inline std::shared_ptr<const civcity::Form> lapForm(unsigned n,double time){const Lap& l=laps().at(n);const Circuit& r=*l.way;const double s=r.lap(l.start+r.speed*std::fmod(time,r.length/r.speed));const Circuit::At o=r.at(s);const Who w=lapper(l.seed,street());
    return passing(Passer(w,lapping(w,r,s,time)),V{-float(o.x-r.p[0][0]),float(o.y-r.p[1][0]),-float(o.z-r.p[2][0])});}
// Number n of homes(), seen from their seat: at the table, on the way home, inside (nobody), on the way back.
inline float seatOf(std::string_view k){return k.size()==10?((k[8]-'0')*10+(k[9]-'0'))*.01f:.45f;}      // bencher:50 sits on a bench 50 cm high, 44 to 52; bencher on one of 45
inline Passer leaver(const Home& h,double time){return h.how==FromBench?bencher(h.seed,street(),time,h.seat,true):h.how==FromTalk?anybody(h.seed,street(),time,Talks):hamper(h.seed,street(),time);}
inline Passer leaving(const Home& h,int state,double t,double time,V& at){at=V{0,0,0};Passer q=leaver(h,time);if(state==0)return q;
    Meal m;m.w=q.p.w;m.s=q.p.s;for(HandPose& x:m.s.hand)x.loose=0;/* already clear of the trunk */m.holds=false;const bool back=state>3;const Circuit& r=back?*h.in:*h.out;
    if(state==1||state==5){const Stance end=homeward::shifted(homeward::strolling(m.w,r,back?h.to[1]:h.from[0],time,at,h.how),at);at=V{0,0,0};const float u=sat(float(t/Home::Up));if(h.how==FromBench){const Stance b=homeward::upright(m.w,h.seed);if(u<.5f)return Passer(m.w,homeward::offBench(m.w,m.s,b,u*2));m.s=b;return homeward::turning(m,end,.62f+.76f*(u-.5f));}const Stance s=homeward::turning(m,end,u).p.s;return homeward::finished(m,s,h.how,h.seed);}
    const double s=back?h.to[1]-homeward::road(t,r.speed):h.from[0]+homeward::road(t,r.speed);return homeward::finished(m,homeward::strolling(m.w,r,s,time,at,h.how),h.how,h.seed);}
inline std::shared_ptr<const civcity::Form> leavingForm(const Home& h,int state,double t,double time){V at;Passer q=leaving(h,state,t,time,at);return passing(std::move(q),at);}
inline std::shared_ptr<const civcity::Form> homeForm(unsigned n,double time){const Home& h=homes().at(n);double t=0;const int state=whereabouts(h,dayHour(),t);if(state==3){if(time==0){if(h.how>=10)(void)leavingForm(h,0,0,0);else (void)passing(atTable(h.seed,street(),0,h.how,h.right));}return nullptr;}/* time 0: the call at the start, which bakes the heads; who is inside then would else be baked at the first step out of the door */if(h.how>=10)return leavingForm(h,state,t,time);
    Meal m;Passer sits=atTable(h.seed,street(),mealAt(time,state,t),h.how,h.right,&m);if(h.how<7&&m.w.coat>0){m.w.coat=0;m.w.vest=true;}if(state==0)return passing(std::move(sits));      // whoever sits has taken the coat off, and carries on without it
    const bool back=state>3;const Circuit& r=back?*h.in:*h.out;V at;
    if(state==1||state==5){Stance end=homeward::shifted(homeward::onWay(m.w,r,back?h.to[1]:h.from[0],time,at,m.holds),at);const float u=float(t/Home::Up);return passing(h.how>6?homeward::turning(m,end,u):homeward::rising(m,end,u,h.right));}
    const double s=back?h.to[1]-homeward::road(t,r.speed):h.from[0]+homeward::road(t,r.speed);const homeward::Manner y=m.holds?homeward::manner(h.seed,h.right,homeward::road(t,r.speed)):homeward::Manner{};const Stance q=homeward::onWay(m.w,r,s,time,at,m.holds,y);return passing(homeward::drawn(m,q,homeward::inBowl(m,homeward::bowlAt(m.w,q,y))),at);}
inline std::shared_ptr<const civcity::Form> streetPerson(const char* name,unsigned seed,double time=3.7,float run=.30f,float rise=.165f,float sill=1.02f,float deep=.40f){
    const std::string_view k=name;if(k.size()==8&&k.substr(0,6)=="diner:"&&k[6]>='0'&&k[6]<='8')return passing(atTable(seed,street(),time,k[6]-'0',k[7]=='r'));const Place at=k=="reader"||k=="diner"||k=="cook"||k=="pilot"?Place{}:street();
    if(k.size()==10&&k.substr(0,7)=="circle:"&&k[7]>='2'&&k[7]<='5'&&k[9]>='0'&&k[9]<k[7])return passing(circle(seed,k[7]-'0',k[9]-'0',at,time));
    if(k=="counter:0"||k=="counter:1"||k=="counter:2")return passing(counter(seed,k[8]-'0',at,time));
    if(k=="pair:0"||k=="pair:1")return passing(pair(seed,k[5]-'0',at,time));
    if(k=="suit")return suitForm(seed,time,SuitStands);if(k=="suitrail")return suitForm(seed,time,SuitRail);if(k=="suitcarry")return suitForm(seed,time,SuitCarries);if(k=="suitpush")return suitForm(seed,time,SuitPushes);if(k=="suitclimb")return suitForm(seed,time,SuitClimbs);if(k=="suitsit")return suitForm(seed,time,SuitSits);
    if(k=="elder")return passing(elder(seed,at,time));
    if(k=="hamper")return passing(hamper(seed,at,time));
    if(k=="bun")return passing(bun(seed,at,time));
    if(k=="sweeper")return passing(sweeper(seed,at,time));
    if(k=="talker"||k=="listener")return passing(talker(seed,at,time,k=="talker"));
    if(k=="climber"){V moved;const double g=time*.55;Passer p=climber(seed,at,g-std::floor(g/3)*3,run,rise,moved);return passing(std::move(p),moved);}      // six steps, then again from below
    if(k=="leaner")return passing(leaner(seed,at,time,sill,deep));
    if(k=="walker"){const double speed=1.05+.40*rnd(int(seed),71);return walkingForm(seed,14,speed,std::fmod(time+rnd(int(seed),72)*9.,walkSeconds(seed,14,speed)+2));}      // for stills: 14 m, a pause, again from the start
    if(k=="stander")return passing(lone(seed,at,time));
    if(k=="speaker")return passing(anybody(seed,at,time,Talks));
    if(k=="worker")return passing(anybody(seed,at,time,Inspects,Workshop));
    if(k=="seller")return passing(keeper(seed,at,time));
    if(k.substr(0,7)=="bencher")return passing(bencher(seed,at,time,seatOf(k),true));
    if(k=="reader")return passing(reader(seed,at,time,.45f));                    // indoors: book in both hands
    if(k=="diner")return passing(diner(seed,at,time,.45f,.74f));                 // seat .45, table top .74, its edge .30 m ahead
    if(k=="cook")return passing(cook(seed,at,time,.90f));                        // worktop .90, pot .36 m ahead
    if(k=="pilot")return passing(pilot(seed,at,time));
    return nullptr;}
// At a shop's counter: 0 keeper, 1 customer in front, 2 the next one. All three at the middle of the counter, on the floor, same turn and seed; the keeper looks along +z.
// top, deep: finished height (.80 to 1.05) and depth (.28 to .60) of the counter in metres. Keep .4 m in the middle of its top clear. Simple heads: nothing baked.
inline std::shared_ptr<const civcity::Form> counterPerson(int which,unsigned seed,double time,float top,float deep){return passing(counter(seed,std::clamp(which,0,2),which==0?Place{}:street(),time,std::clamp(top,.80f,1.05f),std::clamp(deep,.28f,.60f)),V{0,0,0},false);}
// People in rooms, seen through a window from 2 m on: with the simple head (nothing baked, 2.3 MB less each). reader, diner, cook, worker, bencher; others: nullptr.
inline std::shared_ptr<const civcity::Form> indoorPerson(const char* name,unsigned seed,double time){const Place at;const std::string_view k=name;const V o{0,0,0};
    if(k=="reader")return passing(reader(seed,at,time,.45f),o,false);
    if(k=="diner")return passing(diner(seed,at,time,.45f,.74f),o,false);
    if(k=="cook")return passing(cook(seed,at,time,.90f),o,false);
    if(k=="worker")return passing(anybody(seed,at,time,Inspects,Workshop),o,false);
    if(k.substr(0,7)=="bencher")return passing(bencher(seed,at,time,seatOf(k),true),o,false);
    return nullptr;}
// Room a person of this kind can take up at any age, build, moment: known without making anybody. Form axes, feet at the origin, z ahead. False: kind unknown.
inline bool roomOf(const char* name,civcity::P& lo,civcity::P& hi,float run=.30f,float rise=.165f){const std::string_view k=name;double side=.75,tall=2.10,ahead=0;
    if(k.substr(0,7)=="circle:"||k.substr(0,8)=="counter:")side=1.85;else if(k.substr(0,5)=="pair:")side=1.05;else if(k=="elder"||k=="hamper"||k=="bun")side=.80;
    else if(k.substr(0,7)=="bencher"||k=="pilot"||k=="reader"||k.substr(0,5)=="diner"){side=.90;tall=1.60;}else if(k=="leaner")ahead=.15;else if(k=="suit"||k=="suitrail"||k=="suitcarry"||k=="suitsit")side=.80;else if(k=="suitpush")side=1.05;else if(k=="suitclimb"){side=.80;tall=4.90;}else if(k=="sweeper")side=1.05;else if(k!="talker"&&k!="listener"&&k!="climber"&&k!="stander"&&k!="speaker"&&k!="worker"&&k!="seller"&&k!="cook"&&k!="walker")return false;
    lo={-side,-.10,-side};hi={side,tall,side+ahead};if(k=="walker"){hi.z+=14;lo.y=-.13;}if(k=="climber"){lo.z-=.30;hi.z+=6*run+.15;hi.y+=6*rise;}return true;}
// For a craft with its own measures. Place it on the cabin floor under the hips; +z is where the pilot looks.
inline std::shared_ptr<const civcity::Form> pilotForm(unsigned seed,double time,const Cabin& c={}){return passing(pilot(seed,Place{},time,c));}
}
