#pragma once
// The surface of a Person as one template: T = V asks one place, T = W eight places at once. The same rules as Person::field; levels.cpp
// compares both. When it holds there, Person::field goes and only this stays, so that no second description can drift away.
#include "people.hpp"
#include "lanes.hpp"
#include "head.hpp"
#include "crowd.hpp"
namespace civ::life {
inline W in(const Frame& f,W p){const W q=p-f.o;return {dot(q,f.x),dot(q,f.y),dot(q,f.z)};}
inline V in(const Frame& f,V p){return f.in(p);}
template<class F> F sq(F a){return a*a;}
template<class T> Of<T> rod(T p,V a,V b,float ra,float rb,Of<T>* along=nullptr){const V d=b-a;const float m=1/std::max(1e-9f,dot(d,d));const T q=p-a;const Of<T> t=sat(dot(q,d)*m);if(along)*along=t;return len(q-T(d)*t)-(t*(rb-ra)+ra);}
template<class T> Of<T> rod(T p,const Bone& b,Of<T>* along=nullptr){return rod(p,b.a,b.b,b.ra,b.rb,along);}
template<class T> Of<T> ovoid(T p,V r){using F=Of<T>;const T a=p*V{1/r.x,1/r.y,1/r.z},g=a*V{1/r.x,1/r.y,1/r.z};const F k0=len(a);return k0*(k0-1.f)/max_(len(g),F(1e-6f));}
// PERI_CIV_BODYSEARCH=1: what lies surely behind something nearer by a cheap bound is not worked out, and the walk back to an earlier surface only starts where one was near. Off: as before, to the bit.
inline const bool briefly=[]{const char* e=std::getenv("PERI_CIV_BODYSEARCH");return e&&std::atoi(e)>0;}();
template<class F> F lensOf(F x,F y,float half,float rise){const float R=(half*half+rise*rise)/(2*rise),dd=R-rise;y=abs_(y);x=abs_(x);return sel(x<F(half),sqrt_(x*x+sq(y+dd))-R,sqrt_(sq(x-half)+y*y));}
#ifdef PEOPLE_COUNT
static long packs=0;
#endif
// Curls: rows of small locks from the crown downwards, about 2 cm each, every one wound into a ring; warped, so that no grid shows. dome 0..1 (mean .46, round tops, narrow valleys), ring -1..1, each: the lock's own number.
template<class T> struct CurlOf {Of<T> dome,ring,each,turn;};
template<class T> CurlOf<T> curls(T q,float se){using F=Of<T>;using C=CurlOf<T>;
    const F n1=noise(q*31.f+T(V{se,0,0}))-.5f,n2=noise(q*31.f+T(V{0,se,7}))-.5f;const F x=q.x,y=q.y-.034f,z=q.z-.012f,up=y*.94f+z*.34f,bk=z*.94f-y*.34f;
    const F th=(atan2_(sqrt_(x*x+bk*bk),up)+n1*.30f)*7.4f,az=atan2_(x,bk)+n2*.34f,row=round_(th),dy=th-row,n=max_(round_(sin_(row*(1/7.4f))*46.f),F(1.f)),sh=sin_(row*2.4f+se)*.5f,at=az*n*.15915494f+sh,j=round_(at),dx=at-j,aj=(j-sh)*6.2831853f/n;
    C c;const F peak=F(1.f)-(cos_(dx*6.2831853f)*.5f+.5f)*(cos_(dy*6.2831853f)*.5f+.5f);c.dome=F(1.f)-peak*peak*peak;c.each=noise(T{cos_(aj)*9.f+17.f,sin_(aj)*9.f,row*3.7f});const F a=atan2_(dy,dx);c.turn=sqrt_(dx*dx+dy*dy+1e-6f)*13.f+sel(c.each>F(.5f),a,a*-1.f)+c.each*6.f;c.ring=sin_(c.turn);return c;}
// A fold in cloth: a narrow ridge, a wide valley (mean about 0, -.5 to 1.1). A plain sine made cushions.
template<class F> F fold_(F wave){const F t=wave*.5f+.5f;return t*t*t*1.6f-.5f;}
// hairWay of people.hpp, eight at once.
template<class T> T hairWayOf(T q,int style,float part){using F=Of<T>;const F R(.085f),least(.004f);if(style==Bun){const F y=q.y-.02f,z=q.z-.012f,b=y*.953f-z*.303f,r=max_(sqrt_(q.x*q.x+b*b),least),k=R/r;return T{q.x*k,y*.303f+z*.953f-r,b*k};}
    const F t=ease(.02f,.105f,q.y),z1=t*.028f+.012f,x=q.x-t*part,zc=part!=0?max_(min_(q.z,z1),z1-t*.090f):z1,dz=q.z-zc,r=max_(sqrt_(x*x+dz*dz),least),k=R/r;return T{x*k,q.y-r,dz*k+(zc-z1)};}
struct Shape {
    const Person& P;const Who& w;const Stance& s;const float H,k,hs,bw,f_,out_;
    explicit Shape(const Person& p):P(p),w(p.w),s(p.s),H(p.H),k(p.k),hs(p.hs),bw(p.bw),f_((p.w.shape+1)/2),out_(p.proud()){}
    // On the way to the simple form the close surface melts into the simple bodies (level 0: close, 1: exactly those bodies), so that no outline can switch:
    // neither coat nor hem nor hair. One level for a whole ray, its direction and its shadow; set by Passing.
    const Figure* melt=nullptr;float level=0;
    template<class F> struct Best {F d{1e9f},m{0.f};void take(F e,F kind){const auto c=e<d;d=sel(c,e,d);m=sel(c,kind,m);}};
    template<class T> Of<T> torso(T p)const{
        using F=Of<T>;const T a=in(P.pel,p),b=in(P.mid,p),c=in(P.che,p);const float fat=w.build*w.build;
        F d=ovoid(a-V{0,-.004f*H,.004f*H},V{mix(.093f,.106f,f_)*bw,.066f,mix(.066f,.070f,f_)*bw}*H);d=smin(d,ovoid(b-V{0,0,-.010f*H*fat},V{mix(.079f,.070f,f_)*bw,.080f,(.055f+.030f*fat)*bw}*H),.055f*H);
        d=smin(d,ovoid(c,V{(mix(.095f,.085f,f_)-P.slim)*mix(1,bw,.6f),.112f,mix(.066f,.060f,f_)*mix(1,bw,.6f)}*H),.050f*H);const T m{abs_(c.x),c.y,c.z};if(w.age>14&&f_>.5f)d=smin(d,ovoid(m-V{.043f,.020f,-.048f}*H,V{.036f,.036f,.030f}*(H*mix(.7f,1.15f,w.build+.3f))),.022f*H);if(any(c.z>F(0.f)))d=sel(c.z>F(0.f),smin(d,ovoid(m-V{.047f,.040f,.043f}*H,V{.026f,.044f,.0185f}*H),.012f*H)+exp_(-sq(c.x*(1/(.013f*H))))*ease(0,.03f*H,c.z)*(.0055f*k),d);
        d=smin(d,rod(p,mix(P.sh[0],P.che.o,.10f),mix(P.sh[1],P.che.o,.10f),.031f*H,.031f*H),.045f*H);return smin(d,rod(m,V{0,.128f,.012f}*H,V{.075f,.098f,.006f}*H,.026f*H,.024f*H),.03f*H);}
    template<class T> Of<T> folds(T p,V a,V b,float at,float squeeze,V inner,float width,float px)const{
        using F=Of<T>;const V d=unit(b-a);const F along=dot(p-a,d);const T q=p-a-T(d)*along;const F in_=dot(q,inner)/max_(len(q),F(1e-9f)),s_=(along-at)*(1/(.075f*k));F f(0.f);
        if(P.fresh&&squeeze>0)squeeze=std::max(squeeze,.42f);          // cloth is never smooth at the elbow, even on a hanging arm
        if(squeeze>.12f){const float L=.029f*k;const F g=exp_(-(s_*s_))*squeeze*(in_*.45f+.55f);f=g*((P.fresh?.0122f:.0074f)*keep(L,px))*sin_(along*(3.1f/L)+noise(p*28.f)*2.2f+abs_(in_)*1.6f);}
        const float deep=(.55f+.9f*w.loose);if(width*keep(.03f,px)<=0)return f*deep;const float few=P.fresh?.55f:1.f;const T r{dot(p,d)*(7.f*few)+float(w.seed%17),dot(p,inner)*(26.f*few),dot(p,cross(d,inner))*(26.f*few)};const F ridge=F(1.f)-abs_(noise(r)*2.f-1.f);return (f+(ridge*ridge-.42f)*(.0062f*width*keep(.03f,px)))*deep;}
    template<class T> Of<T> legFolds(T p,int i,float easy,float px)const{                                    // as Person::legFolds
        using F=Of<T>;const Person::Leg& g=P.lg[i];const T a=p-P.hip[i],b=p-P.kn[i];const F far_=max_(len(b),F(1e-6f)),way=dot(b,g.round),shin=ease(-.03f*k,.03f*k,way),in_=dot(b,g.inner)/far_;const float bent=sat(P.knee[i]/1.5f),id=float(w.seed%17);F f(0.f);
        if(bent>.12f){const float L=.029f*k;f=exp_(-(sq(far_*(1/(.075f*k)))))*ease(.55f,.95f,in_)*sin_(way*(3.1f/L)+noise(b*20.f)*1.5f)*(.0064f*bent*keep(L,px));}
        const F r1=F(1.f)-abs_(noise(T{dot(a,g.th)*4.f+id,dot(a,g.tx)*22.f,dot(a,g.ty)*22.f})*2.f-1.f),r2=F(1.f)-abs_(noise(T{dot(b,g.ca)*4.f+id,dot(b,g.cx)*22.f,dot(b,g.cy)*22.f+5.f})*2.f-1.f);
        const T q=a-T(g.th)*dot(a,g.th);const F top_=ease(-.1f,.6f,dot(q,g.up)/max_(len(q),F(1e-6f)))*g.sit;f=f+mix((r1*r1-.42f)*(F(1.f)-top_*.8f),(r2*r2-.42f)*(1-.35f*g.sit),shin)*(.0065f*keep(.03f,px));
        f=f*(.55f+.9f*w.loose);if(g.sit>0)f=f-ease(.6f,-.7f,in_)*exp_(-(far_*far_*(1/(.0100f*k*k))))*(.25f*easy*g.sit);return f;}
    // The apron below the waist: one cloth over both thighs, it hangs across the gap between them.
    template<class T> Of<T> apronFall(T p)const{using F=Of<T>;F q[2];for(int i=0;i<2;++i)q[i]=smin(rod(p,P.hip[i],P.kn[i],.052f*H,.040f*H),rod(p,P.kn[i],mix(P.kn[i],P.an[i],.45f),.040f*H,.044f*H),.03f*H);return min_(smin(q[0],q[1],.16f*H),legs(p,.03f))-.010f*k;}
    template<class T> Of<T> lapOf(T p,Of<T>& below)const{using F=Of<T>;F d(1e9f);if(newLook()){if(P.lg[0].sit<=0&&P.lg[1].sit<=0)return d;const F on=legs(p,.004f)-.0062f*k;for(int i=0;i<2;++i){const Person::Leg& g=P.lg[i];if(g.sit<=0)continue;const T q=p-P.hip[i];const F edge=min_(F(g.lap)-dot(q,g.th)+sin_(dot(q,g.tx)*24.f)*.004f,dot(q,g.up)+.015f*H);d=min_(d,smax(max_(on,rod(p,P.hip[i],P.kn[i],.075f*H,.065f*H)),-edge,.003f));}return d;}const float easy=(.0055f+.008f*w.loose)*k,m=mix(.92f,1.16f,w.build);for(int i=0;i<2;++i){const Person::Leg& g=P.lg[i];if(g.sit<=0)continue;const T q=p-P.hip[i];const F r=rod(p,P.hip[i],P.kn[i],.048f*H*m+easy,.0305f*H*m+easy)-.004f*k,edge=min_(F(g.lap)-dot(q,g.th)+sin_(dot(q,g.tx)*24.f)*.004f,dot(q,g.up)+.015f*H);d=min_(d,smax(r,-edge,.003f));below=max_(below,min_(r+.005f*k,edge));}return d;}
    template<class F> static F close(F e){return F(1.f)-ease(.022f,.045f,e);}
    template<class T> Of<T> draped(T p,Of<T> body)const{using F=Of<T>;F d=smin(body,ovoid(in(P.pel,p)-P.hangC(),P.hangR()),.012f*H);
        if(P.fresh&&w.age>14&&f_>.5f){const float m=H*mix(.7f,1.15f,w.build+.3f);const T q=in(P.che,p);d=smin(d,smin(rod(q,V{-.042f*H,.020f*H,-.047f*H},V{.042f*H,.020f*H,-.047f*H},.0300f*m,.0300f*m),rod(q,V{-.040f*H,-.048f*H,-.036f*H},V{.040f*H,-.048f*H,-.036f*H},.0300f*m,.0300f*m),.050f*H),.045f*H);}      // cloth spans the breast and falls from it to the belt, it does not sink in between or below
        const float r=P.hipR();if(r<=0)return d;      // it lies over hips and thighs wherever they are: with the weight on one leg skirt or trousers stood out beside the hem
        F q[2];for(int i=0;i<2;++i)q[i]=rod(p,P.hip[i],mix(P.hip[i],P.kn[i],.45f),r,r*.96f);return smin(d,smin(q[0],q[1],(w.skirt?.16f:.012f)*H),.030f*H);}
    template<class T> Of<T> topRaw(T p,float px,Of<T>* given=nullptr)const{                                    // given: torso(p), where it is known already
        using F=Of<T>;const float easy=(.0075f+.007f*w.loose)*k,full=.318f*H,cut=w.sleeve*full,l1=.170f*H,fine=keep(.03f,px);const F body=draped(p,given?*given:torso(p))-easy;F raw[2],g[2],over[2],least=body;
        for(int i=0;i<2;++i){F t;const Bone u=P.upper(i,easy*.95f);F e=rod(p,u,&t);g[i]=t*l1;
            if(cut>l1*1.02f){const Bone f=P.fore(i,easy*.8f);F t2;const F e2=rod(p,f,&t2);g[i]=sel(e2<e,t2*(.148f*H)+l1,g[i]);const T h=p-P.el[i];const F end=dot(h,unit(P.wr[i]-P.el[i]))-(cut-l1),up=min_(end,F(.020f*H)-dot(h,unit(P.sh[i]-P.el[i])));over[i]=sel(e<e2,up,end);raw[i]=smin(smax(e,up,.004f),smax(e2,end,.004f),.022f*H);}      // the end of the sleeve cuts the forearm only: with the elbow bent its plane went through the upper arm too, and the skin came out there
            else{over[i]=dot(p-P.sh[i],unit(P.el[i]-P.sh[i]))-cut;e=e-ease(.3f,1.f,g[i]*(1/std::max(.01f,cut)))*(.010f*k);raw[i]=smax(e,over[i],.004f);}
            least=min_(least,raw[i]);}
        const auto out=least>F(.045f);const F safe=least-.032f;if(all(out))return safe;
        const F here=close(body);F d=body;
        if(fine>0&&any(here>F(0.f))){const T a=in(P.mid,p);const F ang=atan2_(a.x,-a.z),low=ease(.10f*H,-.10f*H,a.y),on=here*fine;
            d=d-low*sin_(ang*9.f+noise(T{ang*2.f,a.y*6.f,F(3.f)})*3.f)*(.0040f*(.3f+w.loose))*on;const float bent=.0052f*sat(std::abs(s.lean-s.tilt)*1.6f);if(bent>1e-5f)d=d-exp_(-(a.y*a.y)*(1/(.0022f*H)))*sin_(a.y*(1/(.0065f*H))+cos_(ang)*2.f)*bent*on;
            d=d-folds(p,P.pel.o,P.che.o,.08f*H,0,P.mid.z*-1.f,.75f,px)*here;
            if(P.fresh){const T h=in(P.che,p);for(float e_:{1.f,-1.f}){const F u=h.x*(-e_)+.098f*H,v=h.y*(-1.f)+.080f*H,r=sqrt_(u*u+v*v+1e-6f),way=atan2_(u,v);d=d-sin_(way*(6.2f+.9f*e_)+float(w.seed%7)*(e_>0?1.f:2.3f)+e_)*ease(.035f*H,.080f*H,r)*(F(1.f)-ease(.11f*H,.21f*H,r))*ease(.012f*H,.060f*H,h.x*e_)*on*(.0042f*k);}}}
        for(int i=0;i<2;++i){F e=raw[i];const F on=close(e);if(any(on>F(0.f))){if(cut>l1*1.02f)e=e-ease(-.052f*k,-.048f*k,over[i])*on*.0016f;
                if(fine>0){const V along=unit(P.wr[i]-P.sh[i]);const float flat_=(1-along.y*along.y)*(1-sat(P.bend[i]*1.4f));const T h=p-P.sh[i];const F low=dot(h,along)*along.y-h.y;e=e-ease(0,.030f*k,low)*on*(.0085f*k*w.loose*flat_*fine);}      // slack cloth hangs below the arm
                if(fine>0){const F f_=folds(p,P.sh[i],P.el[i],l1,sat(P.bend[i]/1.7f),unit(unit(P.sh[i]-P.el[i])+unit(P.wr[i]-P.el[i])),1,px)*on;e=e-(colours()&&cut<full*.8f?f_*ease(-.006f*k,-.060f*k,over[i]):f_);}
                if(cut>l1*1.02f&&cut<full*.8f)e=e-ease(.045f*k,.01f*k,abs_(g[i]-cut+.02f*k))*on*.0045f;}
            if(P.fresh&&cut>l1*1.02f){const F skin=min_(rod(p,P.fore(i)),rod(p,P.upper(i)))-.0020f*k,end=dot(p-P.el[i],unit(P.wr[i]-P.el[i]))-(cut-l1);e=min_(e,max_(skin,end));}      // no fold sinks below the skin: at the wrist of a bent arm it showed in patches
            d=smin(d,e,.028f*H);}
        return sel(out,safe,d);}
    template<class T> Of<T> neckline(T c)const{const float deep=w.cut==2?.030f:.012f;return rod(c,V{0,.170f*H,.020f*H},V{0,(.118f-deep*.4f)*H,-(.030f+deep)*H},.044f*H,w.cut==2?.034f*H:.040f*H);}
    template<class T> Of<T> top(T p,float px,Of<T>* given=nullptr)const{using F=Of<T>;const F raw=topRaw(p,px,given);const auto out=raw>F(.045f);if(all(out))return raw;const T a=in(P.pel,p);const F edge=a.y-Person::shirtEnd*H-sin_(a.x*22.f)*.006f;F d=smax(raw-sel(raw<F(.03f),(F(1.f)-ease(.0075f*k,.0095f*k,abs_(edge-.0085f*k)))*(.0036f*k*keep(.015f,px)),F(0.f)),-edge,.003f);const F o=neckline(in(P.che,p));
        d=d-sel(d<F(.03f),(F(1.f)-ease(.010f*k,.014f*k,abs_(o-.012f*k)))*(.0028f*k*keep(.02f,px)),F(0.f));d=smax(d,-o,.003f);if(const float a=keep(.010f,px);a>0)d=smin(d,sqrt_(sq(o-.0025f*k)+sq(raw-.0010f*k))-.0036f*k*a,.0018f);return sel(out,raw,d);}
    // ---- the coat: one cloth from the shoulders over both legs, with sleeves. bulk: without sleeves and openings; open: as Tailor::open.
    template<class T> Of<T> coatOpen(T a,T c)const{using F=Of<T>;const Tailor& q=P.ct;if(q.front==3)return F(.2f);const F up=ease(0,.10f*H,a.y),x=abs_(mix(a.x,c.x,up)),y=mix(a.y-.172f*H,c.y,up),v=x-(y-(q.front==0?.026f:.078f)*H)*.42f;const F r=q.front==2?min_(v,x-(sat((F(.10f*H)-y)*(1/(.36f*H)))*.042f+.013f)*H):v;return sel(mix(a.z,c.z,up)>F(-.012f*H),F(.2f),r);}
    template<class T> Of<T> bulk(T p,Of<T> body)const{using F=Of<T>;const Tailor& c=P.ct;F q[2];for(int i=0;i<2;++i){const V e=c.end[i]+unit(c.end[i]-(w.coat<.5f?P.hip[i]:P.kn[i]))*(.030f*H);q[i]=w.coat<.5f?rod(p,P.hip[i],e,.060f*H-P.narrow,.063f*H-.5f*P.narrow):smin(rod(p,P.hip[i],P.kn[i],.060f*H-P.narrow,.061f*H),rod(p,P.kn[i],e,.061f*H,.069f*H),.05f*H);q[i]=smin(q[i],rod(p,P.hip[i],c.drop[i],.060f*H-P.narrow,c.wide),.03f*H);}      // the cloth follows the legs, but it also falls straight from the hips
        F t=draped(p,body);if(c.front!=0)for(float e:{1.f,-1.f}){const Person::Fall l=P.fall(e);const V a=P.che.out(l.from),b=P.pel.out(l.to);if(P.waist>0){float rm;const V m=P.fallMid(a,b,l.r0,l.r1,rm);t=smin(t,smin(rod(p,a,m,l.r0,rm),rod(p,m,b,rm,l.r1),.03f*H),.020f*H);}else t=smin(t,rod(p,a,b,l.r0,l.r1),.020f*H);}
        return smin(t-c.easy,smin(q[0],q[1],.16f*H)-w.thick*.6f,.022f*H);}
    // cover: how far everything worn below must stay inside; m: Coat, or Shirt where the tunic shows.
    template<class T> Of<T> coat(T p,float px,Of<T> body,Of<T>& cover,Of<T>& m)const{
        using F=Of<T>;const Tailor& c=P.ct;const T a=in(P.pel,p),h=in(P.che,p);F d=bulk(p,body);m=F(float(Coat));F edge=p.y-c.low+sin_(a.x*17.f)*(.005f*k);const F o=neckline(h);if(P.fresh)edge=edge+(sin_(a.x*9.f+c.w1)*.010f+sin_(a.z*14.f+c.w2)*.007f)*k;F arm(1e9f);
        for(int i=0;i<2;++i){const V along=unit(P.wr[i]-P.el[i]);F e=smin(rod(p,P.upper(i,c.arm*(P.fresh?.92f:1.1f))),rod(p,P.fore(i,c.arm)),.022f*H);const F cut=dot(p-P.el[i],along)-c.cuff;e=smax(e,cut,.005f);if(P.fresh&&keep(.014f,px)>0){const V down=unit(P.el[i]-P.sh[i]);const F set=(dot(p-P.sh[i],down)-.004f*H)*(1/(.0055f*k));e=e+exp_(-(set*set))*(.0036f*k*keep(.014f,px));const T b_=p-P.el[i];const float bent=sat(P.bend[i]/1.4f);if(bent>.15f){const V in_=unit(unit(P.sh[i]-P.el[i])+unit(P.wr[i]-P.el[i]));const F far_=len(b_),s_=dot(b_,down);e=e-exp_(-sq(far_*(1/(.062f*k))))*ease(-.1f,.7f,dot(b_,in_)/max_(far_,F(1e-4f)))*fold_(sin_(s_*(1/(.0042f*k))+noise(p*26.f)*2.4f))*(.0052f*bent*k*keep(.014f,px));}}
            const F on=close(e);if(keep(.03f,px)>0&&any(on>F(0.f))){e=e-folds(p,P.sh[i],P.el[i],.170f*H,sat(P.bend[i]/1.5f),unit(unit(P.sh[i]-P.el[i])+unit(P.wr[i]-P.el[i])),.45f,px)*on*(P.fresh?.95f:.6f);const V way=unit(P.wr[i]-P.sh[i]);const T s_=p-P.sh[i];const F low=dot(s_,way)*way.y-s_.y;e=e-ease(0,.030f*k,low)*on*(.0062f*k*(1-way.y*way.y)*(1-sat(P.bend[i]*1.4f))*keep(.03f,px));}
            arm=min_(arm,e);}
        cover=min_(min_(d+.009f*k,edge),o);const F near_=min_(d,arm);const auto out=near_>F(.055f);if(all(out))return near_-.030f;
        const F on=close(d);if(any(on>F(0.f))){if(keep(.05f,px)>0){const V low=(c.end[0]+c.end[1])*.5f;const T g=p-low;const F ang=atan2_(dot(g,P.pel.x),dot(g,P.pel.z)),fall=ease(P.pel.o.y+.03f*H,c.low,p.y);const F wave_=sin_(ang*(P.fresh?7.f:5.f)+(P.fresh?s.twist*3.f:0.f)+noise(T{ang*1.2f,p.y*1.5f,F(5.f+float(w.seed%11))})*3.f);d=d-fall*(P.fresh?fold_(wave_)*(fall*.6f+.6f):wave_)*(.013f-.25f*w.thick)*(P.fresh?1.35f:1.f)*on*keep(.05f,px);if(P.waist>0){const F w_=(a.y-.075f*H)*(1/(.055f*H));d=d-exp_(-(w_*w_))*sin_(atan2_(a.x,a.z)*7.f+a.y*9.f+noise(p*6.f)*4.f)*(.0060f*k*P.waist)*on*keep(.03f,px);}      // few wide folds from the hips down
                for(float e_:{1.f,-1.f}){const F u=h.x*(-e_)+.105f*H,v=h.y*(-1.f)+.085f*H,r=sqrt_(u*u+v*v+1e-6f),way=atan2_(u,v);d=d-sin_(way*6.f+float(w.seed%7)+e_)*ease(.035f*H,.090f*H,r)*(F(1.f)-ease(.15f*H,.30f*H,r))*ease(0.f,.035f*H,h.x*e_)*on*(.0074f*k*keep(.03f,px));}      // the shoulder carries the cloth: folds run from there
                if(c.front==0){const F y_=in(P.mid,p).y;d=d-exp_(-(y_*y_)*(1/(.0060f*k*k)))*(P.fresh?fold_(sin_(ang*17.f+noise(p*9.f)*3.f))*1.5f:sin_(ang*17.f))*on*(.0040f*k*keep(.03f,px));
                    d=d-exp_(-sq((y_-.038f*H)*(1/(.024f*H))))*on*(.0085f*k)-ease(.0f,-.05f*H,y_)*ease(-.30f*H,-.06f*H,y_)*sin_(ang*10.f+noise(T{ang*1.5f,F(2.f),F(float(w.seed%13))})*3.f)*on*(.0062f*k*keep(.03f,px));      // bloused above, pleats below
                    d=d-sel((a.z<F(0.f))&(y_<F(-.012f*H)),ease(-.0010f,.0010f,F(.040f*H)-a.x)*(F(1.f)-ease(.03f*k,.08f*k,F(.040f*H)-a.x)),F(0.f))*(.0034f*k*keep(.01f,px))*on;}}      // gathered by the belt; one side lies over the other
            const F y=in(P.mid,p).y;
            if(c.front==0)d=d+(exp_(-(y*y)*(1/(.0007f*k*k)))*.0075f*k-(F(1.f)-ease(.0145f*k,.0165f*k,abs_(y)))*(.0065f*k))*on;      // the belt draws it in
            if(c.front==3&&keep(.014f,px)>0){const F s_=atan2_(a.x,a.z)*3.1830989f;const F u_=F(1.f)-abs_(s_-round_(s_))*2.f;d=d+u_*u_*(.0042f*k*keep(.020f,px))*on;}      // quilted from shoulder to hem, 20 seams round the body: every field between two seams is a cushion, the seam its lowest line
            if(P.fresh&&c.front==1&&keep(.014f,px)>0){const F r_=(Tailor::rowTop*H-h.y)*(1/(Tailor::rowStep*H)),j_=round_(r_),up_=(r_-j_)*(Tailor::rowStep*H),x_=abs_(mix(a.x,h.x,ease(0,.10f*H,a.y))-Tailor::aside*H),ray=up_*(1/(.006f*H))-x_*(1/(.030f*H))*sin_(j_*2.7f+1.f);d=d-sel((h.z<F(0.f))&(r_>F(-.5f))&(r_<F(4.5f)),exp_(-(ray*ray))*ease(.004f*H,.014f*H,x_)*exp_(-sq(x_*(1/(.044f*H)))),F(0.f))*(.0044f*k*keep(.014f,px))*on;}
            if(P.fresh&&(c.front==1||c.front==2)&&keep(.010f,px)>0){const F x_=abs_(h.x),rise=h.y-.020f*H,lap=max_(x_-(rise*.62f+.016f*H),max_(rise*-1.f,x_*.55f+h.y-.128f*H));d=d-sel(h.z<F(0.f),F(1.f)-ease(-.0016f*k,.0010f*k,lap),F(0.f))*(.0052f*k*keep(.010f,px))*on;}      // lapels: a second cloth with an edge
            if(c.front==1){const F x=mix(a.x,h.x,ease(0,.10f*H,a.y))-.016f*H;d=d-sel(h.z<F(0.f),(ease(-.0010f,.0010f,x))*(F(1.f)-ease(.012f*k,.030f*k,x)),F(0.f))*(.0028f*k*keep(.01f,px))*on;}}      // one edge lies on the other
        if(c.front!=0&&keep(.014f,px)>0){const F on_=sel(a.z>F(.01f*H),on,F(0.f));d=d+exp_(-sq(a.x*(1/(.0045f*k))))*on_*(.0036f*k*keep(.014f,px));if(c.front!=3){const F e=max_(abs_(a.x)-.056f*H,abs_(a.y-.050f*H)-.0125f*H);d=d-(F(1.f)-ease(-.0012f*k,.0008f*k,e))*on_*(.0042f*k*keep(.014f,px));d=d-exp_(-sq((a.y-.012f*H)*(1/(.030f*H))))*sin_(a.x*(1/(.0085f*H))+noise(p*9.f)*2.f)*ease(.10f*H,.03f*H,abs_(a.x))*on_*(.0036f*k*keep(.03f,px));}}      // behind: the middle seam, the half belt and the folds it gathers
        if(c.front!=2&&keep(.014f,px)>0){const F x=abs_(abs_(a.x)-.066f*H)-.031f*H,y=abs_(a.y+.018f*H+(abs_(a.x)-.066f*H)*.12f)-.0125f*H,e=max_(x,y);d=d-sel(a.z<F(-.004f*H),F(1.f)-ease(-.0012f*k,.0006f*k,e),F(0.f))*(.0034f*k*keep(.014f,px))*on;}      // pocket flaps
        const F open=coatOpen(a,h);const auto tunic=(open<F(0.f))&(d<arm-.004f);d=d+(F(1.f)-ease(-.0030f,.0030f,open))*(.0080f*k);m=sel(tunic,F(float(Shirt)),m);
        const F shut=d;d=smax(d,-edge,.005f);d=smax(d,-o,.004f);if(const float r=keep(.012f,px);r>0)d=smin(d,sqrt_(sq(o-.0045f*k)+sq(shut-.0020f*k))-.0085f*k*r,.003f);
        d=smin(d,arm,.011f*H);return sel(out,near_-.030f,d*(F(1.f)-ease(.02f*H,-.08f*H,a.y)*.55f));}
    // What the buttons lie on.
    template<class T> Of<T> outer(T p,float px)const{if(w.coat<=0)return top(p,px);Of<T> a,b;return coat(p,px,torso(p),a,b);}
    // Hats: knitted cap (2), headcloth knotted at the nape (3), cap with ear flaps and a tuft (4). Head metres.
    template<class T> Of<T> hatOf(T q,float px)const{using F=Of<T>;const F ax=abs_(q.x);const T m{ax,q.y,q.z};F d;
        if(w.hat==3){const F edge=q.y+q.z*.600f-.0060f;d=smin(ovoid(q-V{0,.034f,.014f},V{.0850f,.0990f,.1060f}),ovoid(q-V{0,-.022f,.050f},V{.070f,.062f,.052f}),.020f);if(w.hair==Bun)d=smin(d,ovoid(q-V{0,.055f,.122f},V{.042f,.039f,.038f}),.022f);if(const float a=keep(.012f,px);a>0)d=d-(sin_(edge*105.f+ax*26.f+noise(q*38.f)*3.f)*.0017f+(noise(q*T(V{22,60,34}))-.5f)*.0040f)*a;d=smax(d,-edge*.86f,.005f);
            d=smin(d,ovoid(q-V{0,-.050f,.106f},V{.0200f,.0150f,.0150f}),.006f);for(float e:{1.f,-1.f})d=smin(d,rod(T{q.x,q.y,q.z*1.6f},V{e*.004f,-.054f,.110f*1.6f},V{e*.026f,-.128f-.010f*e,.104f*1.6f},.0095f,.0170f)*.7f,.006f);return d;}
        if(w.hat==5){const F front=q.z+q.y*.200f+.035f;d=smin(ovoid(q-V{0,.020f,.018f},V{.0990f,.1230f,.1160f}),rod(q,V{0,-.050f,.034f},V{0,-.115f,.042f},.0760f,.0800f),.026f);d=smin(d,ovoid(q-V{0,.082f,.082f},V{.050f,.050f,.056f}),.040f);d=smin(d,ovoid(q-V{0,-.142f,.034f},V{.1300f,.0360f,.1020f}),.028f);      // a blunt point behind, and below it lies on the shoulders
            if(const float a=keep(.018f,px);a>0){const F round=atan2_(q.x,q.z),low=ease(.02f,-.10f,q.y);d=d-(sin_(q.y*70.f+ax*46.f+noise(q*14.f)*4.f)*(low*.0042f+.0016f)+sin_(round*11.f+noise(q*12.f)*4.f)*ease(-.02f,.09f,q.y)*.0026f+(noise(q*T(V{16,34,16}))-.5f)*.0070f)*a;d=d+exp_(-sq(q.x*(1/.0040f)))*ease(.02f,.06f,q.z)*(.0034f*a);}      // rings where it sags at the neck, tucks towards the crown, the seam pressed in
           const F skin_=d;d=smax(d,front*-1.f,.008f);
            F fur=sqrt_(sq(skin_+.004f)+sq(front))-.0150f;if(const float a=keep(.007f,px);a>0)fur=fur-(noise(q*T(V{170,170,170}))-.5f)*(.0080f*a);return smin(d,fur*.85f,.004f);}      // hood of the coat with fur round the face
        const F edge=q.y+q.z*.240f-.0340f,az=atan2_(q.x,q.z);d=ovoid(q-V{0,.038f,.011f},V{.0850f,.1040f,.1060f})-(F(1.f)-ease(.026f,.032f,edge))*.0060f;if(const float a=keep(.006f,px);a>0)d=d-sin_(az*62.f)*(.0010f*a);d=smax(d,-edge*.9f,.006f);
        if(w.hat==4){d=smin(d,rod(T{m.x*1.5f,m.y,m.z},V{.082f*1.5f,.030f,.010f},V{.078f*1.5f,-.050f,-.002f},.0250f,.0190f)*.66f,.010f);d=smin(d,len(q-V{0,.146f,.012f})-.0185f-(noise(q*260.f)-.5f)*(.007f*keep(.004f,px)),.006f);}
        return d;}
    template<class T> Of<T> legs(T p,float px,bool bare=false)const{
        using F=Of<T>;const float easy=bare?0:(w.skirt?.010f:.0055f+.008f*w.loose)*k,m=mix(.92f,1.16f,w.build);const T a=in(P.pel,p);const F d=ovoid(a-V{0,-.012f*H,.004f*H},V{mix(.093f,.107f,f_)*bw,.068f,.065f*bw}*H)-easy;F part[2];
        for(int i=0;i<2;++i){const V hip=P.hip[i],kn=P.kn[i],an=P.an[i];const F e0=rod(p,hip,kn,.048f*H*m+easy,.0305f*H*m+easy);F e=smin(e0,rod(p,kn,an+(an-kn)*.02f,.0300f*H*m+easy*1.2f,(bare||w.skirt?.0185f:P.cuffR)*H+easy*1.1f),.020f*H);const F on=close(e);
            if(bare||w.skirt){const V calf=mix(kn,an,.30f)-unit(cross(unit(an-kn),P.foot[i].x))*(-.010f*H);e=smin(e,ovoid(in(P.foot[i],p)-P.foot[i].in(calf),V{.024f,.055f,.024f}*H),.02f*H);}
            else{const V d1=unit(an-kn);const F over=dot(p-an,d1)+.004f*k;e=smax(e,over,.004f);if(keep(.03f,px)>0&&any(on>F(0.f))){e=e-legFolds(p,i,easy,px)*on*1.15f;
                    e=e-exp_(-(max_(-over,F(0.f))*(1/(.05f*k))))*sin_(over*(1/(.0110f*k))+noise(p*20.f)*2.5f)*on*(.0068f*keep(.02f,px)*(.4f+w.loose));}}
            part[i]=e;}
        const F all_=smin(smin(part[0],part[1],.012f*H),d,.05f*H);if(bare)return all_;F free_(1.f);if(!w.skirt)for(int i=0;i<2;++i)if(P.lg[i].sit>0)free_=min_(free_,F(1.f)-ease(.02f*H,.06f*H,dot(p-P.hip[i],P.lg[i].th))*P.lg[i].sit);return all_+tucked(a.y)*free_;}
    template<class F> F tucked(F y)const{return ease(Person::shirtEnd*H-.004f*H,Person::shirtEnd*H+.020f*H,y)*(.014f*k);}
    template<class T> Of<T> skirt(T p,float px)const{
        using F=Of<T>;const float hem=.62f;F d=ovoid(in(P.pel,p)-V{0,-.004f*H,0},V{.104f*bw,.064f,.076f*bw}*H)-.010f*k;F q[2];const V low=mix(mix(P.kn[0],P.an[0],hem),mix(P.kn[1],P.an[1],hem),.5f);
        for(int i=0;i<2;++i){const V e=mix(P.kn[i],P.an[i],hem+.05f);q[i]=smin(rod(p,P.hip[i],P.kn[i],.062f*H-P.tuck-.6f*(P.tuck>0?P.narrow:0),.060f*H-P.tuck),rod(p,P.kn[i],e,.060f*H-P.tuck,.070f*H-P.tuck),.05f*H);}
        d=smin(d,smin(q[0],q[1],.16f*H),.06f*H);if(w.coat>0)d=d+.0075f*H;const auto out=d>F(.045f);const F on=close(d);const F safe=d-.024f;      // under a coat the skirt lies closer
        if(keep(.05f,px)>0&&any(on>F(0.f))){const T a=p-low;const F ang=atan2_(dot(a,P.pel.x),dot(a,P.pel.z)),fall=ease(P.pel.o.y,low.y,p.y);d=d-(fall*sin_(ang*11.f+noise(T{ang*1.5f,p.y*3.f,F(5.f)})*4.f)*.013f+(noise(p*18.f)-.5f)*.004f)*on*keep(.05f,px);}
        return smax(sel(out,safe,d)+tucked(in(P.pel,p).y),F(low.y)-p.y,.004f);}
    template<class T> Of<T> palm(T p,int i,float px,Of<T>* nail)const{
        using F=Of<T>;const Frame& f=P.hand[i];const float u=k*mix(1.02f,.94f,f_);const T q=in(f,p)*(1/u);V j[5][4];for(int g=0;g<5;++g)for(int e=0;e<4;++e)j[g][e]=f.in(P.fj[i][g][e])*(1/u);
        F d(1e9f);for(int g=0;g<4;++g)d=smin(d,rod(q,V{j[g][0].x*.52f,.004f,0},j[g][0],.0125f,.0098f),.010f);
        d=smin(d,ovoid(q-V{.019f,.036f,.009f},V{.0135f,.027f,.0125f}),.014f);d=smin(d,ovoid(q-V{-.021f,.034f,.006f},V{.0105f,.028f,.0105f}),.012f);
        if(keep(.012f,px)<=0){for(int g=0;g<5;++g){d=min_(d,rod(q,j[g][0],j[g][2],.0085f,.0075f));d=min_(d,rod(q,j[g][2],j[g][3],.0075f,.0066f));}return d*u;}
        for(int g=0;g<5;++g){static const float R[5]={.0088f,.0091f,.0086f,.0076f,.0108f};const V a=j[g][0],b=j[g][1],c=j[g][2],e=j[g][3];const float r=R[g];
            F h=smin(rod(q,a,b,r*1.04f,r*.93f),rod(q,b,c,r*.95f,r*.86f),.0035f);h=smin(h,rod(q,c,e-unit(e-c)*(r*.5f),r*.87f,r*.74f),.003f);h=smin(h,len(q-b)-r*1.03f,.003f);d=smin(d,h,g==4?.013f:.0055f);
            if(nail&&keep(.006f,px)>0){const V dn=unit(e-c),z0=g==4?unit(V{.35f,-.1f,-1}):V{0,0,-1},back=unit(z0-dn*dot(z0,dn)),mid=e-dn*(r*.55f)+back*(r*.66f),sd=cross(dn,back);const T v=q-mid;*nail=min_(*nail,ovoid(T{dot(v,sd),dot(v,dn),dot(v,back)},V{r*.58f,r*.80f,r*.17f})*u);}}
        return d*u;}
    template<class T> Of<T> skull(T q,float px)const{
        using F=Of<T>;const F ax=abs_(q.x);const T m{ax,q.y,q.z};const float old=ease(38,78,w.age),kid=w.young(),fat=w.build;
        F d=ovoid(q-V{0,.034f,.012f},V{.0745f,.0900f,.0955f});d=smin(d,ovoid(q-V{0,-.030f,-.026f},V{.0565f*mix(1,w.jaw,.5f)+.006f*fat,.0790f,.0610f}),.035f);
        d=smin(d,rod(m,V{.0475f*w.jaw+.004f*fat,-.052f,-.006f},V{.012f,-.0985f-.004f*(w.chin-1)*10*.1f,-.068f},.0165f,.0150f),.032f);d=smin(d,ovoid(q-V{0,-.0985f,-.0720f-.004f*(w.chin-1)*5*.2f},V{.0165f*w.jaw,.0140f,.0140f}),.018f);
        d=smin(d,ovoid(m-V{.0430f,-.0200f,-.0625f},V{.0190f,.0150f+.006f*fat+.005f*kid,.0150f}*mix(1,w.cheek,.6f)),.030f);d=smin(d,rod(m,V{.010f,.0240f,-.0860f},V{.045f,.0215f,-.0690f},.0072f*w.brow,.0060f*w.brow),.016f);
        if(kid<1)d=smax(d,-(ovoid(m-V{.052f,-.050f,-.078f},V{.012f,.022f,.010f})+(.0035f+.004f*(fat+kid))),.028f);
        d=smax(d,-ovoid(m-V{.0315f*w.gap,.0035f,-.0990f},V{.0185f,.0125f,.0165f}),.014f);
        if(keep(.02f,px)<=0)return smin(d,rod(q,V{0,.012f,-.083f},V{0,-.030f,-.107f*mix(1,w.noseL,.25f)},.006f,.0095f),.008f);
        const float nl=.0192f*w.noseL,tip=-.0855f-nl;d=smin(d,rod(q,V{0,.0140f,-.0835f},V{0,-.0225f,tip+.0040f},.0064f,.0082f),.0135f);d=smin(d,len(q-V{.0006f*w.crook,-.0290f,tip+.0030f})-.0100f*mix(1,w.noseW,.5f),.010f);d=smin(d,ovoid(m-V{.0122f*w.noseW,-.0345f,tip+.0165f},V{.0066f*w.noseW,.0070f,.0098f}),.0055f);
        d=smax(d,-ovoid(m-V{.0062f*w.noseW,-.0415f,tip+.0100f},V{.0031f*w.noseW,.0050f,.0044f}),.0025f);d=smin(d,ovoid(q-V{0,-.0630f,-.0800f},V{.0270f,.0200f,.0140f}),.014f);
        const float open=.0050f*s.talk,fl=w.lip;const F y=q.x*q.x*(.0045f*s.smile/(.0225f*.0225f))-.0640f;d=smax(d,-rod(q,V{0,-.0430f,tip+.0090f},V{0,-.0545f,-.0990f},.0016f,.0020f),.0035f);
        // Lips follow the mouth's line: moved up and down with it, so their ends stay constants.
        const T l{m.x,m.y-y,m.z};d=smin(d,rod(l,V{.0035f,.0040f*fl,-.0948f},V{.0205f,.0008f,-.0838f},.0034f*fl,.0014f),.0040f);d=smin(d,rod(l,V{0,-.0052f*fl-open,-.0935f},V{.0185f,-.0010f-open*.4f,-.0835f},.0046f*fl,.0014f),.0042f);
        d=smax(d,-ovoid(T{q.x,q.y-y+open*.4f,q.z+.0960f},V{.0218f,.0008f+open*.75f,.0120f}),.0020f);
        const T e=m-V{.0315f*w.gap,.0040f,-.0745f};const F sl=e.y-e.x*(w.slant+.05f);const float R=.0122f,wide=.0150f,hi=(.0066f*w.eye-.0014f*old)*(1-.93f*s.blink)*(1-.18f*s.smile);const F half=lensOf(e.x-.0004f,sl+.0004f,wide,hi),ball=len(e);
        F lid=smax(ball-(R+.0021f),-half,.0014f);d=smin(d,smax(lid,e.z-.004f,.004f),.0055f);d=smax(d,-(ball-(R+.0004f)),.0008f);
        d=d+(F(1.f)-ease(.0012f,.0030f,abs_(sqrt_(sq(e.x*.8f)+sl*sl)-.0098f)))*ease(0,.002f,sl)*(.0008f*keep(.004f,px));
        if(old>0||s.smile>.3f){const float g=std::max(old,.5f*s.smile);d=d+exp_(-sq(rod(m,V{.0175f*w.noseW,-.032f,-.090f},V{.0310f,-.066f,-.0740f},0,0)*(1/.0032f)))*(.0017f*g);d=d-exp_(-sq(rod(m,V{.022f,-.0125f,-.0850f},V{.042f,-.0130f,-.0745f},0,0)*(1/.0045f)))*(.0016f*old);}
        return d;}
    template<class T> Of<T> nostrils(Of<T> d,T q,float px)const{using F=Of<T>;if(keep(.008f,px)<=0)return d;const float wide=1+(w.noseW-1)*.8f,z0=-.1000f-(w.noseL-1)*.019f;const T m{abs_(q.x)-.0078f*wide,q.y+.0385f,q.z-z0};return smax(d,-ovoid(T{m.x+m.z*.35f,m.y,m.z},V{.0032f*wide,.0062f,.0056f}),.0022f);}
    template<class T> Of<T> ears(T q)const{using F=Of<T>;const F X=abs_(q.x)-.0745f,Y=q.y+.002f,Z=q.z-.010f,a=X*.921f-Z*.390f,b=X*.390f+Z*.921f,y=(Y+b*.18f)*(1/w.ear),z=b*(1/w.ear);const F r=sqrt_(sq(y*(1/.0290f))+sq(z*(1/.0170f))),rim=sqrt_(sq((r-1.f)*.0185f)+sq(a-.0030f))-.0030f;
        F d=smax(ovoid(T{a,y,z},V{.0052f,.0290f,.0172f}),-ovoid(T{a-.0068f,y-.002f,z+.001f},V{.0062f,.0205f,.0112f}),.002f);d=smin(d,rim+ease(-.012f,-.026f,y)*.0045f,.0025f);d=smin(d,ovoid(T{a-.001f,y+.0255f,z+.004f},V{.0042f,.0078f,.0068f}),.004f);d=smin(d,ovoid(T{a-.0025f,y+.003f,z+.0125f},V{.0028f,.0052f,.0036f}),.003f);
        // The inner fold: runs inside the rim along the back, forks above and ends over the lobe; in front of it the deep bowl.
        const F in_=sqrt_(sq((y-.001f)*(1/.0195f))+sq((z-.0005f)*(1/.0100f)));d=smin(d,sqrt_(sq((in_-1.f)*.0118f)+sq(a-.0036f))-.0019f+ease(.001f,-.004f,z)*.004f,.0022f);d=smin(d,rod(T{a,y,z},V{.0032f,.0085f,.0070f},V{.0024f,.0150f,-.0060f},.0017f,.0011f),.002f);
        return smax(d,-ovoid(T{a-.0050f,y+.004f,z+.0030f},V{.0085f,.0098f,.0068f}),.0016f);}
    template<class T> Of<T> locks(T q,float px,Of<T> face)const{
        using F=Of<T>;if(w.hair==Shaved&&w.beard<=0&&!w.cap)return F(1e9f);const F f=-q.z,line=mix(mix(F(-.058f),F(.010f),ease(-.070f,-.018f,f)),(F(1.f)-ease(0,.02f,abs_(abs_(q.x)-.03f))*.5f)*(.026f*w.recede)+.066f,ease(.022f,.074f,f))+(w.hair!=Curly&&keep(.012f,px)>0?noise(T{q.x*85.f+float(w.seed%19),q.y*40.f,q.z*85.f})*(.0085f*keep(.012f,px)):F(0.f));
        const F shell=ovoid(q-V{0,.034f,.012f},V{.0745f,.0900f,.0955f});F d(1e9f),early(0.f);bool can=false;
        if(w.hair<Bob&&w.beard<=0){can=true;const float th=w.hair==Curly?.055f:.018f;early=sel(shell>F(th+.012f),shell-th,sel(q.y<line-.040f,(line-q.y)*.7f-.020f,F(-1.f)));if(all(early>F(-1.f)))return early;}
        if(w.hair!=Shaved){const float th=w.hair==Short?.0110f:w.hair==Curly?.030f:w.hair==Bob?.017f:w.hair==Long?.015f:.0095f;const F az=atan2_(q.x,q.z);
            F bald(0.f);if(w.recede>.55f)bald=ease(.022f,.100f,q.y+max_(f,F(-.02f))*.40f);const F root=w.hair==Curly?ease(-.004f,.040f,q.y-line):ease(-.002f,.056f,q.y-line),full=F(1.f)-bald;d=mix(shell,face,sat(bald*2.f))-full*mix(F(.12f),F(1.f),root)*th;
            const bool combed=w.hair!=Curly;const T a_=combed?hairWayOf(q,w.hair,partOf(w)):q;if(combed){const float part=partOf(w);const F side=q.x-part;d=d-(noise(T{a_.x*46.f+float(w.seed%23),a_.y*7.f,a_.z*46.f})-.5f)*full*(.0052f*grown(px)*(1-.4f*w.recede));
                if(const float a=.0009f*keep(.009f,px);a>0)d=d-(noise(T{a_.x*160.f,a_.y*9.f,a_.z*160.f+float(w.seed%31)})-.5f)*full*a;if(w.recede>.55f&&keep(.004f,px)>0)d=d+sat(bald*2.f)*(F(1.f)-ease(0.f,.5f,noise(T{a_.x*360.f,a_.y*9.f,a_.z*360.f+(float(w.seed%13)+.5f)})+.34f-bald*.86f-ease(.6f,1.f,bald)*.60f))*.0016f-sat(bald*2.f)*full*.0004f-bald*.0009f;if(const float a=.0003f*keep(.0030f,px);a>0)d=d-(noise(T{a_.x*400.f,a_.y*21.f,a_.z*400.f})-.5f)*a;
                if(part!=0)d=d+exp_(-(side*side)*(1/(.0042f*.0042f)))*ease(.080f,.100f,q.y)*ease(.020f,-.010f,q.z)*(.0060f*keep(.008f,px));}
            else if(const float a=.0052f*keep(.02f,px)*grown(px);a>0){const CurlOf<T> c=curls(q,float(w.seed%29));d=d-((c.dome-.46f)*(c.each*1.1f+.45f)*a+c.dome*c.ring*(.0021f*keep(.0045f,px)))*full;}
            const F nape=ease(-.01f,.04f,q.z)*1.3f+1.f;d=smax(d,(line-q.y+(noise(T{az*55.f+sin_(q.y*60.f)*.8f,q.y*20.f,F(2.f)})-.5f)*nape*.009f+(noise(T{az*19.f,F(3.f),F(2.f)})-.5f)*nape*.007f)*.7f,w.hair==Curly?.018f:.006f);
            const T m{abs_(q.x),q.y,q.z};const float ka=keep(.012f,px),kb=keep(.005f,px);auto strand=[&](F e){if(ka<=0)return e;return e-(noise(T{a_.x*70.f,a_.y*5.f,a_.z*70.f})-.5f)*(.0026f*ka)-(noise(T{a_.x*300.f,a_.y*7.f,a_.z*300.f})-.5f)*(.0008f*kb);};const auto ends=[&](F e,float from,float to,float tip){if(ka<=0)return e;return e+ease(from,to,q.y)*(noise(T{a_.x*tip,F(2.f),a_.z*tip})*(.72f/tip*ka)+noise(T{a_.x*290.f,F(6.f),a_.z*290.f})*(.0016f*kb));};
            if(w.hair==Bob){d=smin(d,ends(strand(smax(rod(m,V{.066f,.02f,.018f},V{.068f,-.075f,.022f},.022f,.020f),-(q.z+.030f),.012f)),-.050f,-.090f,80.f),.02f);d=smin(d,ends(strand(ovoid(q-V{0,-.030f,.062f},V{.070f,.065f,.036f})),-.050f,-.090f,80.f),.02f);}
            if(w.hair==Long){d=smin(d,ends(strand(rod(T{q.x*.62f,q.y,q.z},V{0,.0f,.060f},V{0,-.190f,.070f},.046f,.030f)),-.140f,-.215f,58.f),.03f);d=smin(d,ends(strand(rod(m,V{.066f,.02f,.018f},V{.060f,-.12f,.030f},.020f,.014f)),-.075f,-.130f,58.f),.02f);}
            if(w.hair==Bun)d=smin(d,ovoid(q-V{0,.055f,.122f},V{.034f,.031f,.030f})-sin_(az*3.f+atan2_(q.x,q.y-.055f)*9.f)*(.002f*keep(.01f,px)),.008f);}
        if(w.beard>0&&keep(.012f,px)>0){const bool jaw_=newLook();const auto on=(face<F(.05f))&(q.y<F(jaw_?(w.cap?.050f:.022f):0.f));if(any(on)){const F mx=abs_(q.x),side=jaw_?ease(.036f,.020f,f)*ease(.046f,.056f,mx):F(0.f);F edge=ease(-.030f,-.066f,q.y+ease(.050f,.015f,mx)*.022f+(noise(T{q.x*90.f,q.y*90.f,F(5.f)})-.5f)*.010f);if(jaw_)edge=max_(edge,side*.30f)*mix(F(.30f),F(1.f),ease(.004f,.044f,f));const F tuft=noise(T{q.x*130.f,q.y*45.f,q.z*130.f});
                F b=face-((edge*(tuft*.7f+.65f))*(.0030f+.0100f*w.beard)+.0008f);if(keep(.003f,px)>0)b=b-(noise(T{q.x*520.f,q.y*120.f,q.z*520.f})-.5f)*(.0018f*keep(.003f,px));b=smax(b,-ovoid(T{q.x,q.y+.0650f,F(0.f)},V{.0245f,.0098f*w.lip,1}),.003f);const F up=mix(F(-.048f),F(-.036f),ease(.03f,.06f,mx))+(noise(T{q.x*42.f,q.z*42.f,F(6.f)})-.5f)*.010f+side*(w.cap?.078f:.050f);if(const float a=keep(.004f,px);a>0){const F full=ease(-.002f,.020f,up-q.y)*ease(-.120f,-.096f,q.y),hair=noise(T{(q.x-q.z)*300.f,q.y*70.f+mx*90.f,(q.x+q.z)*300.f});b=b+(F(1.f)-ease(0.f,.45f,hair+full*1.1f-.45f))*(.0030f*a);}b=b-(noise(T{q.x*75.f,q.y*28.f,q.z*75.f})-.5f)*(.0060f*w.beard);b=smax(b,(q.y-up)*.8f,.004f);if(jaw_)b=smax(b,(F(.004f)-f+max_(F(-.036f)-q.y,F(0.f))*.42f+(noise(T{q.y*85.f,q.z*60.f,F(8.f)})-.5f)*.009f)*.8f,.004f);else b=smax(b,F(.004f)-f,.006f);b=smax(b,-(sqrt_(sq(mx)+sq((q.y+.033f)*1.15f))-.0195f),.004f);b=smax(b,(F(-.118f)-q.y+(noise(T{q.x*70.f,F(2.f),q.z*70.f})-.5f)*.012f)*.8f,.006f);d=sel(on,min_(d,b),d);}}
        return can?sel(early>F(-1.f),early,d):d;}
    template<class T> Of<T> capOf(T q)const{const Of<T> a=smax(ovoid(q-V{0,.036f,.010f},V{.0835f,.1000f,.1045f}),Of<T>(.050f)-q.y-q.z*.06f,.006f);return min_(a,smax(ovoid(q-V{0,.049f,-.075f},V{.066f,.0052f,.070f}),q.z+.045f,.003f));}
    template<class T> Of<T> shoe(T p,int i,float px,Of<T>& m)const{
        using F=Of<T>;T q=in(P.foot[i],p)*(1/H);if(s.heel[i]>0){const F a=ease(-.040f,-.064f,q.z)*s.heel[i],c=cos_(a),n=sin_(a),z=q.z+.055f;q=T{q.x,q.y*c+z*n,z*c-q.y*n-.055f};}
        const F a=q.z,half=mix(F(.0195f),F(.0265f),ease(.05f,-.045f,a))*mix(F(1.f),F(.55f),ease(-.062f,-.098f,a));F up=ovoid(q-V{0,.0150f,-.052f},V{.0265f,.0200f,.0400f});up=smin(up,ovoid(q-V{0,.020f,.026f},V{.0215f,.0300f,.0300f}),.022f);up=smin(up,rod(q,V{0,.024f,-.030f},V{0,.050f,.016f},.0165f,.0205f),.016f);up=smax(up,q.y-.058f+q.z*.1f,.002f);up=smax(up,F(.0055f)-q.y,.0015f);
        if(keep(.004f,px)>0){const auto on=(q.z<F(.010f))&(q.z>F(-.045f))&(abs_(q.x)<F(.013f));if(any(on)){const F s_=(q.z+.040f)*(1/.0085f),e=abs_(s_-round_(s_))*.0085f;up=up-sel(on,(F(1.f)-ease(.0010f,.0022f,e))*(F(1.f)-ease(.009f,.012f,abs_(q.x)))*.0013f,F(0.f));}}
        const F x=abs_(q.x)-half,y=abs_(q.y-.0040f)-.0042f,z=max_(F(-.0905f)-a,a-.0560f);const F sole=sqrt_(sq(max_(x,F(0.f)))+sq(max_(y,F(0.f)))+sq(max_(z+ease(.6f,1,abs_(q.x)/half)*.012f,F(0.f))))+min_(F(0.f),max_(max_(x,y),z))-.0012f;const auto lower=sole<up;m=sel(lower,F(float(Sole)),F(float(Shoe)));return sel(lower,sole,up)*H;}
    template<class T> Of<T> vestHole(T c)const{using F=Of<T>;const T m{abs_(c.x),c.y,c.z};F v=min_(rod(m,V{.128f,.070f,0}*H,V{.132f,-.01f,0}*H,.052f*H,.040f*H),rod(c,V{0,.17f,0}*H,V{0,-.02f,-.09f}*H,.055f*H,.012f*H));return sel(c.z<F(0.f),min_(v,m.x-.0045f*k-max_(F(0.f),-c.y)*.03f),v);}
    // Neck with the two muscles from behind the ear to the inner end of the collarbone; between them stays the hollow over the breastbone.
    template<class T> Of<T> neckOf(T p)const{const float nk=mix(.0345f,.0290f,f_)*(1-.10f*w.young())*H*mix(1,bw,.5f);Of<T> b=rod(p,P.neck-P.che.y*(.02f*H),P.hd.out(V{0,-.045f,.012f}*hs),nk*1.12f,nk*.94f);
        if(P.skin)for(float e:{1.f,-1.f})b=smin(b,rod(p,P.hd.out(V{e*.055f,-.050f,.024f}*hs),P.che.out(V{e*.012f,.106f,-.038f}*H),(.0050f-.0010f*f_)*H,.0016f*H),.008f*H);return b+ease(0.f,.012f*k,neckline(in(P.che,p)))*(.008f*k);}      // under the cloth it sinks
    // Distance and stuff. parts: which balls (Person::ball) may matter here.
    template<class T> Best<Of<T>> operator()(T p,float px,int parts=127)const{
        using F=Of<T>;Best<F> r;auto far=[&](int i){const Person::Ball& B=P.ball[i];if(!(parts>>i&1))return true;const F b=len(p-B.c)-B.r;if(all(b>F(.025f))){r.take(b,float(Nothing));return true;}return false;};
        if(!far(0)){const T q=in(P.hd,p)*(1/hs);const F away=ovoid(q-V{0,-.012f,w.cap?-.02f:.0f},V{.110f,.155f,w.cap?.165f:.140f});
            if(w.hair<Bob&&w.hat<2&&all(away>F(.03f)))r.take((away-.012f)*hs,float(Nothing));
            else{F sk=P.skin?smin(nostrils(P.skin->at(q),q,px),neckOf(p)*(1/hs),.012f):skull(q,px);F hat(1e9f);
                if(w.hat>1){hat=hatOf(q,px);const F over=w.hat==5?q.z+q.y*.200f+.035f:w.hat==3?q.y+q.z*.600f-.0060f:q.y+q.z*.240f-.0340f;sk=sel(over>F(.016f),max_(sk,hat+.0035f),sk);}      // whatever the skull's shape: under the hat it stays 3 mm inside
                F crown(1e9f);if(w.cap){crown=ovoid(q-V{0,.036f,.010f},V{.0835f,.1000f,.1045f});sk=sel(q.y+q.z*.06f>F(.050f),max_(sk,crown+.0035f),sk);}      // the forehead stays under the cap
                const auto side=abs_(q.x)>F(.052f);r.take((any(side)?sel(side,smin(sk,ears(q),.004f),sk):sk)*hs,float(Skin));
                if(keep(.012f,px)>0){const T e{abs_(q.x)-.0315f*w.gap,q.y-.0040f,q.z+.0745f};F ball=len(e)-.0122f;if(P.skin){const auto r_=q.x>F(0.f);const T g{sel(r_,F(P.gaze[0].x),F(-P.gaze[1].x)),sel(r_,F(P.gaze[0].y),F(P.gaze[1].y)),sel(r_,F(P.gaze[0].z),F(P.gaze[1].z))};ball=smin(ball,len(e-g*F(.0054f))-.0077f,.0008f);}r.take(ball*hs,float(Eye));const auto on=(sk<F(.02f))&(q.z<F(-.03f));
                    if(!P.grey&&any(on)){const F hair=noise(T{(abs_(q.x)+q.y*.7f)*950.f,q.y*260.f,F(3.f)})-.5f;const F u=(abs_(q.x)-.0125f*w.gap)*(1/(.0285f*w.gap)),t=sat(u),y=sin_(t*2.35f)*(Person::browArch(w)+.004f*w.slant)*(F(1.f)-t*.12f)+(Person::browFoot(w)+.0025f*s.smile),half=mix(F(.0036f),F(.0010f),t*t)*(mix(.8f,1.15f,w.brow-.5f>0?sat(w.brow-.5f):0)*mix(1.f,.55f,w.young()));
                        const F brow=sqrt_(sq(max_(F(0.f),abs_(u-.5f)-.5f)*.0285f)+sq(q.y-y))-half;r.take(sel(on,smax(sk-(hair*(.0011f*keep(.002f,px))+.0004f),brow+hair*.0052f,.0006f)*hs,F(1e9f)),float(Locks));}}
                if(w.cap)r.take(capOf(q)*hs,float(Cap));if(w.hat>1)r.take(hat*(hs*.85f),float(w.hat==3||w.hat==5?Hood:Cap));
                if(w.veil){const F e=ovoid(q-V{0,-.058f,-.044f},V{.0600f,.0600f,.0560f});F v=smin(sk-.0050f,e,.016f);if(keep(.012f,px)>0)v=v-sin_(q.y*150.f+abs_(q.x)*34.f+noise(q*22.f)*4.f)*(.0014f*keep(.012f,px));v=smax(v,q.y+.0165f+abs_(q.x)*.16f,.004f);v=smax(v,q.z-.030f,.004f);r.take(v*(hs*.8f),float(Scarf));}
                F l=locks(q,px,sk);if(w.cap)l=max_(l,max_(q.y-.052f,(crown+.0015f-max_(F(.052f)-q.y,F(0.f))*.9f)*.55f));if(w.hat==5)l=max_(l,q.z+q.y*.200f+.029f);else if(w.hat>1)l=max_(l,q.y+q.z*(w.hat==3?.600f:.240f)-(w.hat==3?.0110f:.0400f));r.take(l*(hs*.85f),float(Locks));}}
        F under(-1.f);                                                       // above its hem the shirt lies over trousers and skirt, whatever the hips do
        if(!far(3)){const T c=in(P.che,p),a=in(P.pel,p);F body=torso(p),t;if(w.coat>0){F stuff;t=coat(p,px,body,under,stuff);r.take(t,stuff);}else{t=top(p,px,&body);r.take(t,float(Shirt));under=min_(t+.004f*k-out_,a.y-Person::shirtEnd*H-sin_(a.x*22.f)*.006f);}
            auto bare=(c.y>F(.055f*H))|(a.y<F(-.030f*H));for(int i=0;i<2;++i)bare=bare|((dot(p-P.el[i],unit(P.wr[i]-P.el[i]))>F((w.sleeve*.318f-.170f)*H-.03f))&(len(p-mix(P.el[i],P.wr[i],w.sleeve<.6f?.0f:.6f))<F(.24f*H)));bare=bare&(t<F(.32f));
            if(any(bare)){F b=smin(body+ease(.03f*H,-.03f*H,a.y)*(.022f*k),neckOf(p),.022f*H);const T m{abs_(c.x),c.y,c.z};b=smin(b,rod(m,V{.016f*H,.101f*H,-.041f*H},V{.080f*H,.106f*H,-.016f*H},.0018f*H,.0018f*H),.008f*H)+ease(0.f,.012f*k,neckline(c))*(.008f*k);for(int i=0;i<2;++i)b=min_(b,smin(rod(p,P.fore(i)),rod(p,P.upper(i)),.012f*H));F of_=F(float(Skin));if(w.gloves)for(int i=0;i<2;++i)of_=sel(len(p-P.wr[i])<F(.085f*k),F(float(Glove)),of_);r.take(sel(bare,b,max_(b,F(.03f))),sel(bare,of_,F(float(Nothing))));}      // a glove reaches up under the cuff
            else r.take(max_(min_(rod(p,P.fore(0)),rod(p,P.fore(1))),F(.03f)),float(Nothing));      // no skin here, but never step over an arm
            if(w.vest){F v=draped(p,body)-(.0145f+.007f*w.loose)*k;const F on=close(v);if(any(on>F(0.f)))v=v-folds(p,P.pel.o,P.che.o,0,0,P.mid.z*-1.f,.45f,px)*on*.7f;v=smax(v,-vestHole(c),.004f);v=smax(v,F(Person::vestEnd*H)-a.y,.004f);r.take(v,float(Vest));}
            if(w.apron&&(!briefly||any(max_(max_(a.z+.015f*H,(abs_(a.x)-(P.fresh?mix(F(.098f*H),F(.062f*H),ease(.01f*H,.13f*H,a.y)):sel(a.y>F(.07f*H),F(.062f*H),F(.098f*H))))*(P.fresh?.9f:1.f)),max_(a.y-.175f*H,F(mix(P.kn[0],P.kn[1],.5f).y-.05f*H)-p.y))<r.d+1e-5f))){const F body_=draped(p,body),shirt_=topRaw(p,.03f,&body),bib_=P.fresh?ease(.015f*H,.060f*H,a.y):F(0.f);F v=min_(body_-(F(1.f)-bib_)*((.017f+.007f*w.loose)*k),apronFall(p));v=min_(v,max_(shirt_-.005f*k,body_-.030f*k)+(F(1.f)-bib_)*.05f);v=max_(v,F(.0004f)-shirt_);v=smax(v,a.z+.015f*H,.004f);v=smax(v,(abs_(a.x)-(P.fresh?mix(F(.098f*H),F(.062f*H),ease(.01f*H,.13f*H,a.y)):sel(a.y>F(.07f*H),F(.062f*H),F(.098f*H))))*(P.fresh?.9f:1.f),.004f);v=smax(v,a.y-.175f*H,.004f);v=smax(v,F(mix(P.kn[0],P.kn[1],.5f).y-.05f*H)-p.y,.004f);r.take(v,float(Apron));}
            if(w.apron&&P.fresh){const F ax=abs_(a.x),strap0=max_(ax-.056f*H,sel(a.z<F(0.f),F(.160f*H),F(-.005f*H))-a.y),band0=max_(abs_(a.y-.008f*H)-.013f*k,F(-.014f*H)-a.z);if(!briefly||any(min_(strap0,band0)<r.d+1e-5f)){
                const F body_=draped(p,body),shirt_=topRaw(p,.03f,&body),on=max_(shirt_-.0045f*k,body_-.030f*k),x=ax-mix(F(.050f*H),F(.040f*H),ease(.17f*H,.30f*H,a.y)),strap=max_(abs_(x)-.0085f*k,sel(a.z<F(0.f),F(.165f*H),F(0.f))-a.y),band=max_(abs_(a.y-.008f*H)-.011f*k,F(-.012f*H)-a.z);r.take(smax(on,min_(strap,band),.003f),float(Apron));}}
            if(w.shawl){const F x=abs_(c.x),low=mix(x*.35f-.050f*H,x*1.15f-.185f*H,ease(-.03f*H,.03f*H,c.z));if(!briefly||any((low-c.y)*.8f<r.d+1e-5f)){const float g=(w.coat>0?P.ct.arm*1.1f:(.0075f+.007f*w.loose)*k*.95f)+(colours()?.0200f:.0155f)*k;const F high=ease(.03f*H,.10f*H,c.y);const auto bridge=[&](F a_,F b_){const F h_=max_(F(1.f)-abs_(a_-b_)*mix(F(1/(.095f*H)),F(1/(.026f*H)),high),F(0.f));return min_(a_,b_)-h_*h_*mix(F(.02375f*H),F(.0065f*H),high);};F v=bridge((w.coat>0?bulk(p,body):draped(p,body)-((w.vest?.0145f:.0075f)+.007f*w.loose)*k)-(colours()?.0140f:.0095f)*k,min_(rod(p,P.upper(0,g)),rod(p,P.upper(1,g))));const F on=close(v);
                if(any(on>F(0.f))&&keep(.03f,px)>0){const F r=sqrt_(sq(c.x)+sq(c.y-.13f*H)+1e-6f),way=atan2_(c.x,F(.13f*H)-c.y);const F back_=ease(-.02f*H,.03f*H,c.z),wide=ease(.105f*H,.150f*H,x),ripple=noise(T{c.x*7.f,c.y*7.f,c.z*7.f+F(float(w.seed%9))})*4.2f,lay=(c.x+.055f*H)*.91f-(c.y+.12f*H)*.41f,turned=F(0.f)-(c.x+.055f*H)*.80f-(c.y+.12f*H)*.60f,fall=c.y-low;const auto wave=[&](F ph){return (sqrt_(sq(sin_(ph*.5f))+.035f)*2.2f-1.52f)*mix(F(.25f),F(1.f),ease(.30f,.62f,noise(T{ph*.21f,x*5.f,F(float(w.seed%11))})));};const F hang=wave((c.y-c.x*c.x*(3.2f/H))*(62.f/k)+ripple),across_=wave(mix(turned,lay,ease(-.008f,.008f,lay))*(88.f/k)+ripple),down=wave(c.z*(92.f/k)+c.y*(16.f/k)+ripple);v=v-(mix(mix(across_,hang,back_),down,wide)*ease(.02f*H,.10f*H,r)*(.0058f*k)+(F(1.f)-back_)*ease(-.0050f,.0050f,lay)*(F(1.f)-wide)*(.0026f*k)+(F(1.f)-ease(.003f,.011f,abs_(fall-.008f)))*(.0014f*k))*on*keep(.03f,px);}
                v=smax(v,low-c.y,.004f);r.take(v*.8f,float(Scarf));}}
            else if(w.scarf){const T n=c-V{0,.118f*H,-.004f*H};const F e=atan2_(n.x,-n.z),out=sqrt_(n.x*n.x+sq(n.z*1.05f))-.050f*H,ring=sqrt_(sq(out-(w.coat>0?.0045f*H:0.f))+sq((n.y+cos_(e)*(.016f*H))*.75f))-(w.coat>0?.0215f:.0175f)*H;F v=ring;if(keep(.02f,px)>0)v=v-sin_(e*3.f+atan2_(n.y,sqrt_(n.x*n.x+n.z*n.z)-.05f*H)*3.f+noise(T{e*2.f,n.y*20.f,F(1.f)})*4.f)*(.0040f*k*keep(.02f,px));if(w.hat==5){const T e_=in(P.hd,p)*(1/hs);v=smax(v,(e_.z+e_.y*.200f-.020f)*(hs*.98f),.006f);}r.take(v*.8f,float(Scarf));      // behind it lies under the hood
                const F u=sat((F(.100f*H)-c.y)*(1/(.13f*H)));if(const F over=max_(max_(abs_(c.x-(u*.0089f+.0222f)*H)-(u*.0048f+.0222f)*H,F(-.036f*H)-c.y),max_(c.y-.108f*H,c.z+.02f*H));!briefly||any(over*.8f<r.d+1e-5f)){F on_=(w.coat>0?bulk(p,body)-.010f*k:draped(p,body)-((w.vest?.0145f:.0075f)+.007f*w.loose+.010f)*k);if(keep(.012f,px)>0)on_=on_-sin_(c.x*260.f)*(.0014f*keep(.012f,px));      // its end lies on the cloth, however the body leans
                F z=smax(abs_(c.x-(u*.0089f+.0222f)*H)-(u*.0048f+.0222f)*H,on_,.004f);z=smax(z,F(-.036f*H)-c.y,.003f);z=smax(z,c.y-.108f*H,.003f);r.take(smax(z,c.z+.02f*H,.003f)*.8f,float(Scarf));}}
            if(keep(.008f,px)>0)for(int i=0;i<P.btns;++i){const T q=p-P.btn[i];const F e=dot(q,P.che.z),b=len(q-T(P.che.z)*e);r.take(max_(b-(w.coat>0?.0094f:.0055f)*k,abs_(e)-(w.coat>0?.0034f:.0022f)*k)-.0006f,float(Button));}}
        if(!far(4)){if(w.skirt){if(!briefly||any(under*.35f<r.d))r.take(max_(skirt(p,px),under)*.35f,float(Trouser));if(const F over=max_(in(P.pel,p).y-(Person::shirtEnd*H-.020f*k),under);!briefly||any(over<r.d))r.take(max_(max_(legs(p,px,true)-(w.boots?.0075f*k:0.f),in(P.pel,p).y-(Person::shirtEnd*H-.020f*k)),under),float(w.boots?Shoe:Skin));}else{F below=under;const F lap=lapOf(p,below);if(!briefly||any(below*.85f<r.d))r.take(max_(legs(p,px),below)*.85f,float(Trouser));r.take(lap*.85f,float(Shirt));}}
        for(int i=0;i<2;++i){if(!far(1+i)){F nail(1e9f);const F e=palm(p,i,px,&nail);if(w.gloves)r.take(e-.0017f*k,float(Glove));else{r.take(e,float(Skin));r.take(nail,float(Nail));}}if(!far(5+i)){F m;const F d=shoe(p,i,px,m);r.take(s.heel[i]>0?d*.7f:d,m);}}
        if(melt&&level>0){const Best<F> e=bodies(p,parts);r.d=mix(r.d,e.d,level);r.m=sel(r.m>F(0.f),r.m,e.m);}
        return r;}
    // Distance to the simple bodies of the Figure with their hems, hat edges and hairline, as Figure::trace meets them.
    template<class T> Best<Of<T>> bodies(T p,int parts)const{
        using F=Of<T>;const Figure& f=*melt;Best<F> r;const T c=in(P.hd,p)*(1/hs);
        for(int g=0;g<7;++g){if(!(parts>>g&1)||f.from[g]==f.from[g+1])continue;const F b=len(p-P.ball[g].c)-P.ball[g].r;if(all(b>F(.025f))){r.take(b,F(float(Nothing)));continue;}
            for(int i=f.from[g];i<f.from[g+1];++i){const Prim& q=f.q[i];F d;if(q.egg_)d=ovoid(in(q.f,p),q.r);else{d=rod(p,q.a,q.b,q.ra,q.rb);if(q.cut){const float l=std::sqrt(q.m0);const F y=dot(p-q.a,(q.b-q.a)*(1/l));d=max_(d,max_(-y,y-l));}}
                if(q.hung)d=max_(d,f.ct.low-p.y);else if(q.m==Trouser)d=max_(d,f.hem-p.y);
                if(q.dome&&w.hat==5)d=max_(d,(c.z*-1.f-c.y*.200f-.035f)*(hs*.98f));else if(q.dome)d=max_(d,(w.hat==3?c.z*-.600f+.0060f-c.y:w.hat==2||w.hat==4?c.z*-.240f+.0340f-c.y:c.z*-.060f+.050f-c.y)*hs);
                if(q.m==Locks&&i==f.from[0]+6){const F e=-c.z,line=mix(mix(F(-.058f),F(.010f),ease(-.070f,-.018f,e)),F(.066f+.026f*w.recede),ease(.022f,.074f,e));d=max_(d,(line-c.y)*(.7f*hs));if(w.recede>.55f)d=max_(d,(ease(.045f,.095f,c.y+max_(e,F(-.02f))*.40f)-.5f)*.03f);if(w.cap)d=max_(d,(c.y-.052f)*hs);if(w.hat==5)d=max_(d,(c.z+c.y*.200f+.034f)*(hs*.98f));else if(w.hat>1)d=max_(d,(c.y-(w.hat==3?c.z*-.600f+.0060f:c.z*-.240f+.0340f)-.004f)*hs);}
                r.take(d,F(float(q.m)));}}
        return r;}
    // A flat ray can dip into a fold, come out and go in again a few millimetres on: look once at the 14 mm before a hit and take the first dip.
    // Where two places leave room for a dip between them, that stretch is looked at once more, finer.
    void earlier(V o,V d,float pix,int parts,float& t,int& m)const{const float g=.0018f,s=std::max(0.f,t-8*g),end=t-1e-4f;alignas(32) static const float step[8]={0,1,2,3,4,5,6,7};alignas(32) float D[8],M[8];
        const auto look=[&](float a,float w){const Best<F8> n=(*this)(W(o)+W(d)*(F8(_mm256_load_ps(step))*w+a),pix,parts);_mm256_store_ps(D,n.d.v);_mm256_store_ps(M,n.m.v);
#ifdef PEOPLE_COUNT
            ++packs;
#endif
            for(int i=0;i<8&&a+w*i<end;++i)if(D[i]<0&&M[i]>0){t=a+w*i-(i&&D[i-1]>0?w*(-D[i])/(D[i-1]-D[i]):0.f);m=int(M[i]);return true;}return false;};
        if(look(s,g))return;int k=-1;float low=.35f*g;for(int i=0;i<8&&s+g*i<end;++i)if(D[i]>0&&D[i]<low&&(i==0||D[i-1]>=D[i])&&(i==7||D[i+1]>=D[i])){low=D[i];k=i;}
        if(k>=0)look(std::max(0.f,s+g*(k-1)),g*2/7);}
    // First surface along one ray, asking eight places of it at a time. first: from Figure::enter, where each part begins to matter.
    bool trace(V o,V d,float most,float px,float& t,int& m,float before=0,const float* first=nullptr,int* stuff=nullptr,bool* beyond=nullptr)const{
        float a=0,b=-1,in_[7],out_[7];if(first){a=1e9f;for(int i=0;i<7;++i)a=std::min(a,first[i]);}for(int i=0;i<7;++i){if(first&&first[i]>1e8f){in_[i]=1e9f;out_[i]=-1e9f;continue;}const V q=P.ball[i].c-o;const float m1=dot(q,d),R=P.ball[i].r+.020f;const V side=q-d*m1;const float h=R*R-dot(side,side);if(h<=0){in_[i]=1e9f;out_[i]=-1e9f;}else{const float e=std::sqrt(h);in_[i]=first?std::max(first[i],m1-e):m1-e;out_[i]=m1+e;b=std::max(b,m1+e);}}
        t=a;float gap=.012f;const float stop=most+.016f;      // earlier() looks 14 mm back: only beyond that is nothing left to find
        int back=0;alignas(32) static const float step[8]={0,1,2,3,4,5,6,7};const F8 I(_mm256_load_ps(step));
        for(int n=0;n<240&&t<b&&t<stop;++n){int parts=0;float next=1e9f;for(int j=0;j<7;++j){if(t+7*gap<in_[j])next=std::min(next,in_[j]);else if(t<=out_[j])parts|=1<<j;}if(!parts){if(next>=b)return false;t=next+1e-5f;continue;}
            const float pix=px*(t+before);const F8 T=I*gap+t;const Best<F8> n8=(*this)(W(o)+W(d)*T,pix,parts);alignas(32) float D[8],M[8];_mm256_store_ps(D,n8.d.v);_mm256_store_ps(M,n8.m.v);
            const float close_=.00025f+std::min(.22f*pix,.0012f+.025f*pix),fine=std::max(.0026f,.8f*pix),least=std::max(.0004f,.12f*pix);bool again=false;
#ifdef PEOPLE_COUNT
            ++packs;
#endif
            // Begun inside: the simple body was too thin here, so step back out and come again.
            if(D[0]<-.0005f&&M[0]>0&&t>0&&back<3){++back;t=std::max(0.f,t-.05f);for(float& v:in_)v-=.05f;gap=.012f;continue;}
            // Two neighbours far enough from everything leave no room for a surface between them (.72: slope of the field); else look at that stretch finely.
            for(int i=0;i<8;++i){const float at=t+gap*i;
                if(D[i]<close_&&M[i]>0){if(i==0||gap<fine||D[i]>-.0002f){m=int(M[i]);if(stuff)*stuff=parts;t=i&&D[i]<0?at-gap*(-D[i])/std::max(1e-6f,D[i-1]-D[i]):at;
                    if(briefly&&i&&gap<.0019f){int q=-1;float low=.35f*gap;for(int j=0;j<i;++j)if(D[j]>0&&D[j]<low&&(j==0||D[j-1]>=D[j])&&D[j+1]>=D[j]){low=D[j];q=j;}if(q>=0)earlier(o,d,pix,parts,t,m);}else      // these places are as close together as earlier() would take them
                    earlier(o,d,pix,parts,t,m);if(beyond)*beyond=t>=most;return t<most;}t=at-gap;again=true;break;}
                if(i<7&&!(D[i+1]<close_&&M[i+1]>0)&&(D[i]+D[i+1])*.72f<gap){                              // something may hide between these two
                    if(gap>=fine||(gap>=least&&(i==0||D[i-1]>=D[i])&&(i==6||D[i+2]>=D[i+1]))){t=at;again=true;break;}
                    (void)at;}}                                                                          // left open: earlier() looks if a hit follows
            if(again){gap*=1/7.f;continue;}
            const float at=t+gap*7,safe=std::max(D[7]*.72f,.0002f+.05f*pix);t=std::min(at+safe,std::max(next,at)+1e-5f);gap=std::clamp(D[7]*.7f,std::max(.0012f,.5f*pix),.022f);}
        return false;}
    // The same surface found slowly, one place after the other, without the simple bodies: only to check the fast way.
    bool slow(V o,V d,float most,float px,float& t,int& m)const{float in_[7],out_[7],a=1e9f,b=-1;for(int i=0;i<7;++i){const V q=P.ball[i].c-o;const float m1=dot(q,d),R=P.ball[i].r+.020f;const V side=q-d*m1;const float h=R*R-dot(side,side);in_[i]=1e9f;out_[i]=-1e9f;if(h>0){const float e=std::sqrt(h);in_[i]=m1-e;out_[i]=m1+e;a=std::min(a,m1-e);b=std::max(b,m1+e);}}
        t=std::max(0.f,a);for(int n=0;n<2000&&t<b&&t<most+.001f;++n){int parts=0;float next=1e9f;for(int j=0;j<7;++j){if(t<in_[j])next=std::min(next,in_[j]);else if(t<=out_[j])parts|=1<<j;}if(!parts){if(next>=b)return false;t=next+1e-5f;continue;}
            const float pix=px*t;const auto q=(*this)(o+d*t,pix,parts);if(q.d<.00025f+std::min(.22f*pix,.0012f+.025f*pix)&&q.m>0){m=int(q.m);return t<most;}t=std::min(t+std::max(q.d*.5f,.0002f),next+1e-5f);}return false;}
    // The first surface, entered through the simple bodies. The net: where those are hit but nothing was found, search again without any shortcut.
    template<class Fig> bool surface(const Fig& f,V o,V d,float most,float px,float& t,int& m,float before=0,int* stuff=nullptr)const{
        float first[7];if(!f.enter(o,d,1e9f,.03f,first))return false;bool beyond=false;if(trace(o,d,most,px,t,m,before,first,stuff,&beyond))return true;if(beyond)return false;      // a surface is there, behind the limit: no second search, it would end a hair earlier
        float s;int q;return f.trace(o,d,most+.1f,0,s,q,nullptr,0,7)&&      // the simple body may lie behind the limit while the fine surface lies before it
trace(o,d,most,px,t,m,before,nullptr,stuff);}
    V normal(V p,float e,int parts=127)const{alignas(32) static const float X[8]={1,-1,-1,1,1,-1,-1,1},Y[8]={-1,-1,1,1,-1,-1,1,1},Z[8]={-1,1,-1,1,1,-1,1,-1};const F8 x(_mm256_load_ps(X)),y(_mm256_load_ps(Y)),z(_mm256_load_ps(Z));const F8 d=(*this)(W(p)+W(x,y,z)*(e*.8f),e,parts).d;V n;for(int i=0;i<8;++i){const float v=d.at(i);n=n+V{X[i],Y[i],Z[i]}*v;}return unit(n);}      // all eight corners: smoother than four, at the same price
};
}
