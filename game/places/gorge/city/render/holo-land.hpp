#pragma once
// Few large holograms for squares, landing places and halls (A058), at most one to a square, with dark city between them. Projector, sheets and points are those of holo-work.hpp;
// here everything stands still that is not the figure's own slow movement: no stammer, no torn strips, no points dealt anew.
// THE RULE: the culture chooses the figure, the place chooses size, height and colour. Name: holo-CULTURE-PLACE.
//   culture  gorge: the tide creature   guild: the bell that calls a fair, with rings of writing in our own script   any other: none, until it has a figure of its own
//   place    square: 44 m, high over the roofs, water blue-green (guild: trade)   landing: 26 m, traffic amber   hall: 7 m, water
// Placed by lines `form NAME x y z spin seed` in the file PERI_CIV_HOLO; without it none exists. Origin: the ground under the projector.
#include "civ/worlds/engine/glow-form.hpp"
#include "civ/worlds/engine/holo-giant.hpp"
#include "holo-bell.hpp"
#include <cstdio>
#include <cstring>
#include <cstdlib>
namespace civcity::land {
namespace g=civ::glow;
// A moment of the hologram's clock in which none of its strips is torn; the figure itself has already been posed for the true time.
template<class M> double calm(const g::Hologram<M>& h){
    const int a=int(std::floor(h.motif.lo.y/(h.cell*4)))-1,b=int(std::floor(h.motif.hi.y/(h.cell*4)))+1;
    for(int tick=0;tick<4000;++tick){bool torn=false;for(int j=a;j<=b&&!torn;++j)torn=g::rnd(j,tick,int(h.id%997)+871)<.010;if(!torn)return (tick+.5)/18;}
    return .5/18;
}
// The creature as light and not as a shell: its flanks are thin, so that the city shows through; where one looks along the skin it is bright (sheets() divides by the slant);
// two slow swells run from head to tail, one in five seconds.
// Light from above to below: the back shines, the belly is nearly dark. The lines are a little uneven, and about every eight seconds a piece of the body fades out for a second and comes back.
struct Drifter:g::Leviathan {
#ifdef HOLO_TRY
    static double pace(){static const double a=std::atof(std::getenv("PACE"));return a;}
#else
    static constexpr double pace(){return .5;}
#endif
    double when,gone=0,at=0;
    Drifter(unsigned id_,double now,double S,g::Tone t):g::Leviathan(id_,now*pace(),S,t),when(now){       // 1.6: one bend of the body runs through it in nine seconds
        lo.y=-.52;hi.y=.54;lo.z=-.78;hi.z=.78;      // the fins swing further than the giant's own box: at the lowest point of the beat it cut them off flat
        const double u=now/8+g::rnd(int(id_%997),0,881);const int n=int(std::floor(u));const double start=.1+.7*g::rnd(n,int(id_%997),882),x=(u-n-start)*8;at=.15+.65*g::rnd(n,int(id_%997),883);if(x>0&&x<1.4){const double k=std::sin(M_PI*x/1.4);gone=.75*k*k;}}
    double alive(P q,double s)const{const double e=(s-at)/.10;return (.70+.30*std::sin(g::tau_*(1.6*s-when*.2)))*(1-gone*std::exp(-e*e))*(.72+.56*g::noise(q.x*13+when*.05,q.y*17+q.z*11,884))*(.22+1.56*g::noise(s*3.4-when*.11,int(id%997)*.37,885));}      // the last factor: long stretches of the body and of the tail threads grow faint and strong again, some ten seconds each
#ifdef HOLO_TRY
    static double soften(int i){static const double a=std::atof(std::getenv("SOFT_BODY")),b=std::atof(std::getenv("SOFT_FINE"));return i==0?a:b;}
#else
    static double soften(int i){return i==0?1.5:3.;}
#endif
    // From afar the fine lines are gone and a body of even light would be a sticker. There it gets its depth back: the skin thin where one looks straight through it and bright at the edge, a dark belly,
    // the inner parts stronger than the skin, and broad layers of light that rise slowly through it (one passes in eight seconds).
    P paint(int i,P q,double px,double& dense)const{
        const double far=g::soft((px*(i==3?.5:1)-.0016)/.0026),slant=dense;P v=near(i,q,px,dense);if(far<=0)return v;
        const double s=(1-q.x)/1.8,ry=std::max(.01,at_(ry_,s)),top=std::clamp((q.y-lift(s))/ry,-1.,1.),layer=1+.75*g::keep(.10,px)*std::sin(g::tau_*((q.y+.45*q.x)/.10-when*.125));      /* the layers lie aslant, so that some eight of them cross the body */
        double k=layer;if(i==0){const double e=1-std::min(1.,slant);k*=(.30+1.25*e*e)*(.30+1.05*g::soft((top+.75)/1.5));}else if(i==3)k*=.50;
        else{      // the fine ribs would melt into one grey area: from afar only a bright spine is left, and broad ribs that grow faint towards back and belly, in the colour of the body
            const double core=std::exp(-g::sq_(top/.22)),rib=.5+.5*g::keep(.11,px)*std::sin(g::tau_*q.x/.11);k*=2.6*core+(1-core)*(.10+.75*rib*std::exp(-g::sq_(top/.75)));
            const double l=(v.x+v.y+v.z)/3,m=std::max(1e-6,(tone.main.x+tone.main.y+tone.main.z)/3);v=g::mix(v,tone.main*(l/m),.75*far*(1-core));}
        return v*(1+(k-1)*far);}
    P near(int i,P q,double px,double& dense)const{const double slant=dense;dense=1;      // comes in as how squarely the skin is met (1 square, 0 outline)
        const double s=(1-q.x)/1.8,top=(q.y-lift(s))/std::max(.01,at_(ry_,s));const P v=i==3?fin(q,px*soften(3),dense):g::Leviathan::paint(i,q,px*soften(i),dense);      // painted lines as if seen from further away: wider and fainter, so that a beating fin does not make them flash
        if(i==0&&s>0&&s<.30){double mark=0;const P bare=v+tone.pale*oldEye(q,s,px*soften(0));P r=bare*(alive(q,s)*(.14+.62*g::soft((top+.9)/1.8)));r={std::max(r.x,0.),std::max(r.y,0.),std::max(r.z,0.)};mark=head(q,s,px*soften(0));{const double k=std::min(1.,slant/.55);mark*=k*k;}      /* no marks where the skin turns away: there they broke into a dotted line */return r+tone.pale*(mark*.60*(.55+.45*std::min(1.3,alive(q,s))));}      // the marks of the head do not sink into the dark of the belly
        return v*(alive(q,s)*(i==0?.14+.62*g::soft((top+.9)/1.8):i==1?.75:i==2?1.35:i==3?.60:.85));}
    // The fins of the giant without its dark bands across: between the rays they cut rows of black holes. A skin of light, a little brighter along the rays.
    P fin(P q,double px,double& dense)const{
        const double s=(1-q.x)/1.8,z=q.z-sway(s),rz=at_(rz_,s),e0=std::abs(z);dense=1;if(e0<rz*.75)return {0,0,0};
        static const double from[4]={.17,.36,.53,.68},length[4]={.60,.42,.32,.23},chord[4]={.135,.10,.075,.055};
        for(int k=0;k<4;++k){const double e=e0/length[k];if(e>1.06)continue;const double lead=from[k]+(.26*std::pow(e,1.35)+.05*std::sin(w*.9-2-e*2)*e)*length[k],wide=chord[k]*std::pow(std::max(.02,1.06-e),.55),t=(s-lead)/wide;if(t<-.04||t>1.1)continue;
            const double count=k<2?11:8,gap=wide*1.8/count,line=g::band(g::wave_(t*count),.10,px/std::max(.002,gap)),seen=g::keep(gap,px),bead=std::exp(-g::sq_(g::wave_(e*3-w*.35-k*.2)/.10)),ray=std::floor(t*count),own=.25+1.35*g::rnd(int(ray),k,907),patch=.35+1.3*g::noise(t*2.6+k*3,e*3.1-when*.06,908),tip=1-.88*g::soft((e-.15)/.85);      /* every ray has its own strength, the skin between them is thicker here and thinner there, and all of it dies away towards the tip */
            dense=std::clamp(1.25-g::soft((e-.45)/.6)-.8*g::soft((t-.55)/.5),.04,1.);
            return g::mix(tone.main,tone.deep,.9*e)*(tip*(.24*patch+seen*(.85*line*own*(.6+.4*patch)-.12*patch))*g::soft((1.1-t)/.12)*g::soft((1.06-e)/.08))+tone.pale*(1.5*tip*g::band((t-.02)*wide*1.8,.0035,px)*(.7+.9*bead));}
        return {0,0,0};}
    // The head: the giant's eye, a target of hard rings, is taken out; instead a soft almond of light round a dark pupil, a mouth line, and five gill slits behind it.
    double oldEye(P q,double s,double px)const{const double ee=std::hypot(1.8*(s-.075),(around(q,s)-1.50)*at_(ry_,s));return -(2.6*g::hoop(ee,.0125,.0022,px)+1.2*g::hoop(ee,.018,.0010,px)+3.4*g::hoop(ee,.003,.003,px));}
    double around(P q,double s)const{return std::abs(std::atan2((q.z-sway(s))/at_(rz_,s),(q.y-lift(s))/at_(ry_,s)));}      // 0 back, half pi flank, pi belly
    // It hangs high over the square and is seen from below: eye, mouth and gills sit under the middle of the flank.
    double head(P q,double s,double px)const{
        const double ry=at_(ry_,s),aa=around(q,s),a=1.8*(s-.085),b=(aa-1.92)*ry;double v=0;
        const double r=std::hypot(a*.70,b*1.20+.22*a),R2=.0165*.0165+.5*px*px,p2=.0075*.0075+.5*px*px;v+=4.4*std::exp(-r*r/R2)*(1-.92*(.0075*.0075/p2)*std::exp(-r*r/p2));
        const double mouth=(aa-2.62+20*(s-.02)*(s-.02))*ry;v+=1.5*g::band(mouth,.0036,px)*g::soft((.125-s)/.05)*g::soft((s-.004)/.02);
        for(int k=0;k<5;++k){const double x=1.8*(s-.150-.016*k)+.055*(aa-2.05)*(aa-2.05);v+=(1.25-.15*k)*g::band(x,.0030,px)*g::soft((.66-.05*k-std::abs(aa-2.05))/.45);}
        return v;}
    unsigned meets(P,P,double)const{return 0;}      // without the seven small fish: at this distance they were torn white specks that beat twice a second
    static constexpr double farSide=.40;
    static double calm(int i,double dense,double woven){return i==3?.80*dense+.20*woven:woven;}      // fins: the rays alone draw them; points that drop out between rays and scan lines looked like the holes of a sieve
    P coarse(P e,P d,double px)const{return g::Leviathan::coarse(e,d,px)*.45;}
    P still(int i,P q)const{const double s=(1-q.x)/1.8,z=q.z-sway(s);return i==3?P{q.x,std::abs(z),0}:P{q.x,q.y-lift(s),z};}      // fins: lines along the body, counted outwards
};
// The sheets of holo-work.hpp, but the fine lines belong to the body and move with it: in space they stood still, and a fin that beats through them made them run over it as moire.
// They also fade 1.8 times nearer, before they get as fine as the pixels.
template<class M> auto still(const M& m,int i,P q,int)->decltype(m.still(i,q)){return m.still(i,q);}
template<class M> P still(const M&,int,P q,long){return q;}
template<class M> auto farOf(const M& m,int)->decltype(m.farSide+0.){return m.farSide;}
template<class M> double farOf(const M&,long){return 1.18;}
template<class M> auto calmOf(const M& m,int i,double dense,double woven,int)->decltype(m.calm(i,dense,woven)){return m.calm(i,dense,woven);}
template<class M> double calmOf(const M&,int,double,double woven,long){return woven;}
template<class M> struct Quiet:g::Hologram<M> {
    using Base=g::Hologram<M>;using Base::Base;using Base::time;using Base::motif;using Base::gather;
    static P mix(P a,P b,double t){return a+(b-a)*t;}
    P torn(P q,int tick)const{return Base::torn(q,tick);}
    P sheets(P e,P d,double a,double b,double px)const{
        const double l[3]={motif.lo.x,motif.lo.y,motif.lo.z},h[3]={motif.hi.x,motif.hi.y,motif.hi.z},p[3]={e.x,e.y,e.z},q_[3]={d.x,d.y,d.z};for(int i=0;i<3;++i){if(std::abs(q_[i])<1e-12){if(p[i]<l[i]||p[i]>h[i])return {0,0,0};continue;}const double u=(l[i]-p[i])/q_[i],v=(h[i]-p[i])/q_[i];a=std::max(a,std::min(u,v));b=std::min(b,std::max(u,v));}if(a>=b)return {0,0,0};
        constexpr int N=M::sheets;double f[N],g[N],low=1e9;const int tick=int(std::floor(time*18));const double least=std::max({.009,(b-a)/60,.45*px});P skin{0,0,0},rest{0,0,0},q=torn(e+d*a,tick),near_=q;const unsigned mask=motif.meets(e,d,px+.11);motif.field(q,f,mask);double t=a;low=f[0];int crossed=0;
        while(t<b){double s=1e9;for(double v:f)s=std::min(s,std::abs(v));s=std::min(std::clamp(.8*s,least,.16),b-t+1e-9);const P w=torn(e+d*(t+s),tick);motif.field(w,g,mask);if(g[0]<low)low=g[0],near_=w;
            for(int i=0;i<N;++i)if((f[i]<0)!=(g[i]<0)&&std::abs(g[i]-f[i])<.7){const P c=mix(q,w,f[i]/(f[i]-g[i]));const double wide=px/std::max(.35,std::min(1.,std::abs(g[i]-f[i])/s));double dense=farOf(motif,0)<1?std::min(1.,std::abs(g[i]-f[i])/s):1;P v=motif.paint(i,c,wide,dense);dense*=gather;if(!i&&farOf(motif,0)<1)v=v*(f[i]>0?1.18:farOf(motif,0));      /* the far flank and the far eye shine only faintly through the near one */
v={std::max(v.x,0.),std::max(v.y,0.),std::max(v.z,0.)};if(!(v.x+v.y+v.z>0))continue;v=v*(calmOf(motif,i,dense,this->weave(still(motif,i,c,0),dense,wide*1.8,tick),0)/std::max(.25,std::min(1.,std::abs(g[i]-f[i])/s)));if(i)rest=rest+v;else skin=skin+v,++crossed;}
            t+=s;q=w;std::copy(g,g+N,f);}
        const double cover=std::clamp(.5-low/std::max(px,.002),0.,1.);if(!crossed&&cover>0&&low>-.55*px){double dense=farOf(motif,0)<1?0:1;P v=motif.paint(0,near_,px,dense);v={std::max(v.x,0.),std::max(v.y,0.),std::max(v.z,0.)};skin=v*(M::rim*this->weave(still(motif,0,near_,0),dense,px*1.8,tick));}      // the outline: half a pixel of it lies outside
        return skin*cover+rest;
    }
};
// Daylight drowns it: a faint shimmer of three hundredths while a sun stands above 12 degrees, whole when both are 6 below the horizon, no step in between: the same span in which the street lamps come up (civ-dusk.hpp). Asked in burning() of civ-city.cpp.
inline double evening(double a,double b){const double t=std::clamp((std::max(a,b)+.105)/.313,0.,1.);return 1-.97*t*t*(3-2*t);}
struct Fades {virtual ~Fades()=default;virtual std::shared_ptr<const Form> faded(double gain)const=0;};
struct Size {double S,raise,ring,lamp;g::Use use;};               // half length of the figure; metres it is lifted; size of the projector on the ground; power of its light
// The beam: one even, very faint cone of light from the ring of lenses to the belly, brightest at the projector, with fine dust drifting up through it. No smoke, no patches: its strength depends only on the
// place in the cone. As long as the body above and narrow across it. The ray is cut to a pyramid round the cone (straight sides, so exactly), then 14 even steps through a soft bell curve.
template<class M> P smoke(const g::Hologram<M>& h,double when,P e,P d,double a,double b,double px){
    const P foot=h.base;const double top=std::max(-.10,h.motif.lo.y*.8),H=top-foot.y;if(H<=0)return {0,0,0};
    const double r0=.8*h.r0,gx=(.44-r0)/H,gz=(.13-r0)/H,m=2.1;const P o=e-foot;
    const auto cut=[&](double p,double q){/* keeps p+q*t>=0 */if(std::abs(q)<1e-12){if(p<0)b=a-1;return;}const double t=-p/q;if(q>0)a=std::max(a,t);else b=std::min(b,t);};
    cut(o.y,d.y);cut(H-o.y,-d.y);for(int s=-1;s<2;s+=2){cut(m*(r0+gx*o.y)+s*o.x,m*gx*d.y+s*d.x);cut(m*(r0+gz*o.y)+s*o.z,m*gz*d.y+s*d.z);}
    if(!(a<b))return {0,0,0};
    constexpr int N=14;const double dt=(b-a)/N;double sum=0;for(int i=0;i<N;++i){const P q=o+d*(a+(i+.5)*dt);const double k=q.y,x=q.x/(r0+gx*k),z=q.z/(r0+gz*k),n=x*x+z*z;if(n>m*m)continue;
        sum+=(std::exp(-1.5*n)-std::exp(-1.5*m*m))*(.042+.30*std::exp(-k/.10)+.70*std::exp(-k/.030))/(1.45*(r0+gz*k))*g::soft(k/.012)*g::soft((H-k)/(.30*H));}
    const P c=o+d*(.5*(a+b));double dust=0;if(px<.004){      // round motes of a few centimetres, one to a cell of thirty, rising slowly; under a pixel they grow fainter instead of flashing, and are gone before the cells get fine
        const double u=(c.x+.37*c.z)*70;const int iu=int(std::floor(u));const double w=(c.y-when*.0116)*70+7*g::rnd(iu,0,915);const int iw=int(std::floor(w));/* every column starts at a height of its own, so no rows */const double mx=.12+.76*g::rnd(iu,iw,911),my=.12+.76*g::rnd(iu,iw,912),big=.0008+.0012*g::rnd(iu,iw,913),r=std::sqrt(big*big+.4*px*px)*70,q=std::hypot(u-iu-mx,w-iw-my)/r;
        if(g::rnd(iu,iw,914)<.36)dust=(.4+1.6*g::rnd(iu,iw,916))*g::soft(std::min({u-iu,iu+1-u,w-iw,iw+1-w})/.10)*std::exp(-q*q)*(big*70/r)*(big*70/r)*g::soft((1.6*.3/r-1)/.6)*g::soft((.004-px)/.002);}
    const double grey=(h.tone.main.x+h.tone.main.y+h.tone.main.z)/3;return (h.tone.main*.85+P{grey,grey,grey}*.15)*(sum*dt*(1+3.5*dust));
}
// The figure over a small ring of lenses. The beams are a faint veil. Its light on walls and ground is ONE lamp of the ordinary list, because a cell keeps only its 24 strongest;
// it hangs under the figure and shines down on the square in a soft cone: strongest round the projector, fading outwards, and nearly nothing on the house fronts above the ground floor.
template<class M> struct Tall final:Form,glow::Bright,Fades {
    double gain=1;std::shared_ptr<const Form> faded(double k)const override{auto q=std::make_shared<Tall>(*this);q->gain=k;return q;}
    Quiet<M> h;g::Hologram<M> rays;std::shared_ptr<const g::RingProjector> box;P lift,high;Size z;      // rays: only for the beams, which aim a little into the figure and fade there
    double when;Tall(Size z_,unsigned seed,double now):when(now),h(z_.S,seed,now,false,z_.use),rays(h),box(g::keptBy<g::RingProjector>(uint64_t(seed)<<16|uint64_t(z_.ring*100),[&]{return std::make_shared<g::RingProjector>(z_.ring,seed,g::even({.10,.80,1.}));})),lift{0,box->foot(),0},high{0,box->foot()+z_.raise,0},z(z_){
        h.cell=std::min(.017,.16/z.S);h.r0=g::RingProjector::ring(z.ring)/z.S;h.aim({0,-M::up-z.raise/z.S,0});h.time=calm(h);rays=h;rays.motif.lo.y=.25;lo=box->lo+lift;hi=box->hi+lift;}
    bool trace(P o,P d,double from,double far,double pixel,FormHit& r)const override{g::Shine s;if(!box->trace(o-lift,d,from,far,pixel,s))return false;glow::give(s,r);r.glow=r.glow*(g::lensSeen(-d.y)*(1-civ::wall::part::soft((r.t*pixel-.012)/.03)));
        // the iron collar under the lenses carries a ring of light, seen from every side: it shows where the picture comes from. Thinner than a pixel it fades instead of flashing
        const double K=g::RingProjector::scale(z.ring);const P q=o-lift+d*r.t;if(q.y>-.245*K&&q.y<-.165*K&&std::hypot(q.x,q.z)>.37*K&&std::hypot(q.x,q.z)<.42*K)r.glow=r.glow+g::even({.10,.80,1.})*(45*g::unit_*(1-civ::wall::part::soft((r.t*pixel-.04)/.08)));return true;}
    bool blocks(P o,P d,double from,double far,double)const override{civ::Hit q;q.t=far;return box->body.tree->trace(o-lift,d,from,q,true);}
    // Its light on the ground NEVER changes, to the last bit: the engine sorts all lamps of the city anew (seconds) when one of them differs from the picture before. So it neither sways nor breathes nor fades by day; daylight outshines it by itself.
    std::vector<g::Spot> spots()const override{/* only what spills beside the lenses: about three metres of ground round the foot, so weak that the street lamps win. The projector shines upwards */const g::Hologram<M> fixed(z.S,h.id,0,false,z.use);const auto a=fixed.spots();P hue{0,0,0};for(const auto& q:a)hue=hue+q.power;hue=g::even(hue);g::Spot o;o.at={0,box->foot()+.09*z.S,0};o.aim={0,-1,0};o.edge=-.35;o.full=.96;o.size=.02*z.S+.2;o.reach=std::clamp(1.35*o.at.y,1.5,5.);o.power=hue*(.012*z.lamp);
        // The figure itself is the light: two equal lamps in its belly, a third of the body before and behind the middle, shining to all sides. So walls, paving, awnings and people get the same light, falling off with distance.
        std::vector<g::Spot> all{o};for(double s:{-1.,1.}){g::Spot u=o;u.at={s*.40*z.S,high.y+.45*std::max(0.,(M::up+fixed.motif.lo.y)*z.S),0};u.aim={0,-1,0};u.edge=-1;u.full=-.99;u.size=.04*z.S+.2;const double white=.35,mean=(hue.x+hue.y+hue.z)/3;u.reach=std::max(3.,1.5*u.at.y);u.power=(hue*(1-white)+P{mean,mean,mean}*white)*(.022*z.lamp);all.push_back(u);}return all;}
    bool volume(P& a,P& b)const override{a=h.lo+high;b=h.hi+high;return true;}
    P air(P o,P d,double from,double far,double pixel)const override{
        o=o-high;double a=from,b=far;{const double p[3]={o.x,o.y,o.z},q[3]={d.x,d.y,d.z},x[3]={h.lo.x,h.lo.y,h.lo.z},y[3]={h.hi.x,h.hi.y,h.hi.z};for(int i=0;i<3;++i){if(std::abs(q[i])<1e-12){if(p[i]<x[i]||p[i]>y[i])return {0,0,0};continue;}const double s=(x[i]-p[i])/q[i],t=(y[i]-p[i])/q[i];a=std::max(a,std::min(s,t));b=std::min(b,std::max(s,t));}if(a>=b)return {0,0,0};}
        const double k=1/z.S;const P e{o.x*k,o.y*k-M::up,o.z*k};a*=k;b*=k;const double px=std::max(1e-5,(a+b)*.5*pixel);P r{0,0,0};
        if constexpr(g::Coarse<M>::has){const double t=g::soft((px-.022)/.014);if(t<1)r=h.sheets(e,d,a,b,px)*(1-t);if(t>0)r=r+h.motif.coarse(e,d,px)*t;}
        else{const int n=px<.030?1:2;if(n==1)r=h.sheets(e,d,a,b,px);else{const P s=(std::abs(d.y)<.9?P{0,1,0}:P{1,0,0}).cross(d).unit(),v=d.cross(s);for(int i=0;i<4;++i)r=r+h.sheets(e,(d+s*(pixel*((i%2+.5)/2-.5))+v*(pixel*((i/2+.5)/2-.5))).unit(),a,b,px/2)*.25;}}
        r=r*(1-.45*g::soft((px-.0016)/.0075));      // from far away more of the city shows through it
        return (r+smoke(rays,when,e,d,a,b,px)*.10)*(h.shell*gain*g::unit_);}
};
enum Place {Square,Landing,Hall};
inline Size sizeOf(int place,bool guild){static const Size creature[3]={{22,14,13,12,g::Water},{13,7,6,3,g::Traffic},{3.5,.4,2.2,.6,g::Water}},bell[3]={{7,7,6,4,g::Trade},{5,5,5,3,g::Traffic},{2.2,.4,2.,.6,g::Trade}};return (guild?bell:creature)[place];}
template<int P_> std::shared_ptr<const Form> creature(unsigned seed,double t){return std::make_shared<Tall<Drifter>>(sizeOf(P_,false),seed,t);}
template<int P_> std::shared_ptr<const Form> bell(unsigned seed,double t){return std::make_shared<Tall<g::Bell>>(sizeOf(P_,true),seed,t);}
inline Make maker(const std::string& name){
    static const char* const place[3]={"square","landing","hall"};static const Make made[2][3]={{&creature<0>,&creature<1>,&creature<2>},{&bell<0>,&bell<1>,&bell<2>}};
    for(int c=0;c<2;++c)for(int p=0;p<3;++p)if(name==std::string(c?"holo-guild-":"holo-gorge-")+place[p])return made[c][p];
    return nullptr;
}
}
