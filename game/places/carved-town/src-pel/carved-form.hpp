#pragma once
// form carved x y z spin 0       rock with a town cut into it, from the file named by PERI_CIV_CARVED in the place's settings (@ is the place's folder).
// Gives surface only: bed colour, crust of the weather, fresh cuts, soot, wash, water. Light comes from the engine.
#include "civ-form.hpp"
#include "carved/brick.hpp"
#include "carved/light.hpp"
#include "carved/beam.hpp"
#include "carved/bedding.hpp"
#include "carved/building.hpp"
#include <atomic>
#include <unordered_map>
#include <map>
#include <mutex>
namespace civcity::carving {
using carved::V3;
inline double sat(double x){return x<0?0:x>1?1:x;}
inline double ramp(double a,double b,double x){const double t=sat((x-a)/(b-a));return t*t*(3-2*t);}
inline uint32_t hash(uint32_t a){a^=a>>16;a*=0x7feb352du;a^=a>>15;a*=0x846ca68bu;return a^a>>16;}
inline double rnd(int a,int b,int c){return hash(uint32_t(a)*0x9e3779b1u^hash(uint32_t(b)*0x85ebca6bu^hash(uint32_t(c)+0x1b873593u)))*(1/4294967296.);}
// The eight corners of a cell at once: the same hashes and the same straight lines as the plain code below it, number for number.
#if defined(__AVX2__)
[[gnu::always_inline]] inline __m256i hash8(__m256i a){a=_mm256_xor_si256(a,_mm256_srli_epi32(a,16));a=_mm256_mullo_epi32(a,_mm256_set1_epi32(int(0x7feb352du)));a=_mm256_xor_si256(a,_mm256_srli_epi32(a,15));a=_mm256_mullo_epi32(a,_mm256_set1_epi32(int(0x846ca68bu)));return _mm256_xor_si256(a,_mm256_srli_epi32(a,16));}
[[gnu::always_inline]] inline double corners(int i,int j,int k,int salt,double u,double v,double w){
    const uint32_t c0=hash(uint32_t(k)+0x1b873593u),c1=hash(uint32_t(k+1)+0x1b873593u),b0=uint32_t(j*7919+salt)*0x85ebca6bu,b1=uint32_t((j+1)*7919+salt)*0x85ebca6bu,a0=uint32_t(i)*0x9e3779b1u,a1=uint32_t(i+1)*0x9e3779b1u;
    const uint32_t h0=hash(b0^c0),h1=hash(b1^c0),h2=hash(b0^c1),h3=hash(b1^c1);
    const __m256i h=_mm256_xor_si256(hash8(_mm256_setr_epi32(int(a0^h0),int(a0^h1),int(a0^h2),int(a0^h3),int(a1^h0),int(a1^h1),int(a1^h2),int(a1^h3))),_mm256_set1_epi32(int(0x80000000u)));
    const __m256d half=_mm256_set1_pd(2147483648.),unit=_mm256_set1_pd(1/4294967296.),l=_mm256_mul_pd(_mm256_add_pd(_mm256_cvtepi32_pd(_mm256_castsi256_si128(h)),half),unit),r=_mm256_mul_pd(_mm256_add_pd(_mm256_cvtepi32_pd(_mm256_extracti128_si256(h,1)),half),unit);
    const __m256d x=_mm256_add_pd(l,_mm256_mul_pd(_mm256_sub_pd(r,l),_mm256_set1_pd(u)));alignas(32) double q[4];_mm256_store_pd(q,x);
    const double a=q[0]+(q[1]-q[0])*v,b=q[2]+(q[3]-q[2])*v;return (a+(b-a)*w)*2-1;}
#endif
inline double noise(double px,double py,double pz,int salt){const double x=std::floor(px),y=std::floor(py),z=std::floor(pz);const auto e=[](double t){return t*t*(3-2*t);};const double u=e(px-x),v=e(py-y),w=e(pz-z);const int i=int(x),j=int(y),k=int(z);
#if defined(__AVX2__)
    return corners(i,j,k,salt,u,v,w);
#endif
    const auto at=[&](int a,int b,int c){return rnd(i+a,(j+b)*7919+salt,k+c);};
    const auto m=[](double a,double b,double t){return a+(b-a)*t;};return m(m(m(at(0,0,0),at(1,0,0),u),m(at(0,1,0),at(1,1,0),u),v),m(m(at(0,0,1),at(1,0,1),u),m(at(0,1,1),at(1,1,1),u),v),w)*2-1;}
struct Rock final:Form {
    std::shared_ptr<const carved::Pack> pack;std::shared_ptr<const carved::FarLight> glow;std::unique_ptr<const carved::Beams> beams;std::unique_ptr<std::atomic<uint32_t>[]> shade;      // shade: for every patch and sun, whether the sun stood free when last asked, and for which place of the sun
    std::unique_ptr<const carved::Bedding> bedding;      // the natural wall's own unevenness, none outside canyon country
    P land{0,0,0};      // land: the colour of the uncut rock beside this one, from earth.hpp by the maker
    std::unordered_map<int,std::vector<int>> at;building::Site people;struct Hue {P paint,lime;};std::unordered_map<int,Hue> hue;      // openings and rooms by squares of 4 m of the wall; the colours of each family
    static int key(int x,int y){return x*4096+y;}
    static building::Site folk(){building::Site s;if(!building::read(std::getenv("PERI_CIV_TONE"),s)){s=building::Site{};s.on=true;s.rock=building::RedSandstone;s.rock2=building::Limestone;s.wood=building::Cedar;s.warm=27;s.rain=180;s.sun=.95;s.snow=0;s.wealth=.45;s.age=.6;s.culture=6;}return s;}
    explicit Rock(std::shared_ptr<const carved::Pack> p):pack(std::move(p)),people(folk()){const P lime=building::mix(building::paint(building::Limewash).c,building::stone(people.rock).cut,.22);
        for(int i=0;i<pack->head.spare;++i){const auto& s=pack->sign[i];const double a=s.x+s.s*s.z0,b=s.x+s.s*s.z1,r=s.half+.7;for(int x=int(std::floor((std::min(a,b)-r)/4));x<=int(std::floor((std::max(a,b)+r)/4));++x)for(int y=int(std::floor((s.y-.7)/4));y<=int(std::floor((s.y+s.top+(s.soot>0?4.6:.7))/4));++y)at[key(x,y)].push_back(i);
            if(!hue.count(s.house)){const auto c=building::coat(people,building::Plastered,unsigned(s.house)+7u);const double k=.95+.08*building::luck(unsigned(s.house),5);hue[s.house]={c.c,lime*k};}}
        if(pack->head.layers>2)land={pack->layer[0].pad,pack->layer[1].pad,pack->layer[2].pad};lo={pack->lo.x,pack->lo.y,pack->lo.z};hi={pack->hi.x,pack->hi.y,pack->hi.z};}
    static double fold(V3 p,const carved::Head& h){return p.y+h.dip[0]*p.x+h.dip[1]*p.z+.30*noiseMaker(p.x/70,0,p.z/70,11)+.15*noiseMaker(p.x/17,p.y/40,p.z/17,12)+.25*noiseMaker(p.x/41,p.y/11,p.z/41,13);}
    // the maker's own noise, so that colours lie exactly on the beds that stand out
    static double noiseMaker(double px,double py,double pz,int salt){const double x=std::floor(px),y=std::floor(py),z=std::floor(pz);const auto e=[](double t){return t*t*t*(t*(t*6-15)+10);};const double u=e(px-x),v=e(py-y),w=e(pz-z);const int i=int(x),j=int(y),k=int(z);
#if defined(__AVX2__)
        return corners(i,j,k,salt,u,v,w);
#endif
        const auto at=[&](int a,int b,int c){return rnd(i+a,(j+b)*7919+salt,k+c);};
        const auto m=[](double a,double b,double t){return a+(b-a)*t;};return m(m(m(at(0,0,0),at(1,0,0),u),m(at(0,1,0),at(1,1,0),u),v),m(m(at(0,0,1),at(1,0,1),u),m(at(0,1,1),at(1,1,1),u),v),w)*2-1;}
    // Colour of the beds between two heights: the mean over what a pixel covers, so nothing flickers from afar.
    P bedColour(double y,double wide)const{const auto* l=pack->layer;const int n=int(pack->head.layers);const double a=y-wide/2,b=y+wide/2;int i=0,j=n-1;while(i<j){const int m=(i+j+1)/2;(l[m].y<=a?i:j)=(l[m].y<=a?m:m-1);}P sum{0,0,0};double all=0;for(;i<n;++i){const double s=std::max(a,i?double(l[i].y):-1e9),e=std::min(b,i+1<n?double(l[i+1].y):1e9);if(l[i].y>b&&all>0)break;const double w=std::max(1e-6,e-s);sum=sum+P{l[i].rgb[0],l[i].rgb[1],l[i].rgb[2]}*w;all+=w;}return sum*(1/all);}
    void surface(V3 p,double foot,double cell,FormHit& h)const{
        double m[4];pack->marks(p,m);const double cut=sat(m[0]);double soot=0,wash=0,wet=sat(m[2]);
        // hands: which outline is this point inside of, or beside
        double frame=0,low=0,foot_=9;const Hue* own=nullptr;if(const auto e=at.find(key(int(std::floor(p.x/4)),int(std::floor(p.y/4))));e!=at.end())for(int i:e->second){const auto& s=pack->sign[i];const P q{p.x-s.x,p.y-s.y,p.z-s.z};const double x=q.x*s.c-q.z*s.s,z=q.x*s.s+q.z*s.c,over=q.y-s.top,soft=std::max(.012,foot);if(z<s.z0-.3||z>s.z1+.12)continue;
            const double a_=std::abs(x),rise=s.top-s.spring;double g;if(rise<.35*s.half)g=std::max({a_-s.half,q.y-s.top,-q.y-.02});else if(q.y<s.spring)g=std::max(a_-s.half,-q.y-.02);else if(s.kind&1){const double R=(rise*rise+s.half*s.half)/(2*s.half);g=std::hypot(a_+R-s.half,q.y-s.spring)-R;}else g=(std::hypot(a_/s.half,(q.y-s.spring)/rise)-1)*std::min<double>(s.half,rise);
            const double hand=.018*noise(p.x/.31,p.y/.31,p.z/.31,31);
            if(s.wash>0){if(s.half>2.4&&s.z0<-20){const double end=-.35+.95*noise(p.x/2.6,p.y/1.9,p.z/2.6,54)+.50*noise(p.x/.75,p.y/.6,p.z/.75,55)+.14*noise(p.x/.17,p.y/.14,p.z/.17,47),k=s.wash*(1-ramp(end,end+soft+.03,g));if(k>wash){wash=k;foot_=q.y;own=&hue.at(s.house);low=s.dado>0?1-ramp(s.dado-soft,s.dado+soft,q.y+hand):0;}}      // a large panel: the coat has crumbled at its edge, here half a metre inside, there it runs on over the bare rock
            else{const double far_=.62;const double reach=far_*std::max(.12,.55+.95*noise(p.x/1.9,p.y/1.5,p.z/1.9,54)+.35*noise(p.x/.6,p.y/.5,p.z/.6,55)),k=s.wash*(1-ramp(reach*.55,reach+soft,g+far_*(.32*noise(p.x/.75,p.y/.6,p.z/.75,46)+.11*noise(p.x/.17,p.y/.14,p.z/.17,47))));if(k>wash){wash=k;foot_=q.y;own=&hue.at(s.house);low=s.dado>0?1-ramp(s.dado-soft,s.dado+soft,q.y+hand):0;}}}
            if(s.frame>0&&g>.0&&q.y>-.05){const double k=1-ramp(s.frame-soft*.5,s.frame+soft*.5,g+hand);if(k>frame){frame=k;own=&hue.at(s.house);}}
            if(s.soot>0&&over>-.5&&over<4.5&&z<s.z0+3.2){const double k=s.soot*ramp(4.5,0,over)*std::exp(-std::pow((x-.25*noise(p.y/1.5,2,5,52))/(s.half*(.8+.3*std::max(0.,over))),2));soot=std::max(soot,k);}}
        if(!own&&m[3]>.02&&!hue.empty()){wash=.9*sat(m[3])*(.62+.38*ramp(-.35,.15,noise(p.x/4.5+p.z/4.5,p.y/3.1,2.,93)));own=&hue.begin()->second;}      // lime on a wall that is no opening (the Well)
        double rubbed=0;
        const V3 smooth=pack->normal(p,std::max({cell*(.75+.85*ramp(.2,.6,wash)),.05,foot*.7}));      // plaster is drawn smooth by hand: its slope over more than a cell, else the cells show as scales
       P n{smooth.x,smooth.y,smooth.z};h.flat=n;
        const auto seen=[&](double size){return 1-ramp(.25,.7,foot/size);};                      // a pattern narrower than two pixels has gone into its mean
        const double y=fold(p,pack->head);
        // thin bands inside every bed, slightly crossed
        const double t=y+.10*(p.x*.21+p.z*.13)*(noise(p.x/9,y/3.1,p.z/9,3)),band=(foot<.7*.34?noise(p.x/26,t/.34,p.z/26,4)*seen(.34):0.)*.55+(foot<.7*1.15?noise(p.x/40,t/1.15,p.z/40,5)*seen(1.15):0.);
        // where one colour meets the next: thrown a little at every upright joint, wandering between, here a hard line and there a soft change over metres; and rain has drawn the colour of the bed above down over the one below
        const double g_=p.x/11.5+.8*noiseMaker(p.y/26,p.x/60,3.,21);const int j_=int(std::floor(g_));const double thrown=.34*(rnd(j_,0,22)-.5)+.14*noise(p.x/6.3,y/(3.1+7*cut),p.z/6.3,30)+.14*(foot<.7*.9?noise(p.x/.9,y/.7,p.z/.9,32)*seen(.9):0.),wide=.45+1.8*cut;
        // how level the rock is over a metre and a half, not over a lump: on the lumpy underside of a gallery the small slope drew a ring of bed colour round every lump
        const V3 broad_=pack->normal(p,std::max(.8,foot));const double level_=std::abs(n.y)>.22?ramp(.34,.66,std::abs(broad_.y)):0.,flat_=std::max(ramp(.45,.92,std::abs(n.y)),level_);if(h.flat.y<-.20){const P b_{broad_.x,broad_.y,broad_.z};const V3 middle_=pack->normal(p,std::max(.35,foot));const P m_{middle_.x,middle_.y,middle_.z},to=m_+(b_-m_)*ramp(.55,.85,b_.dot(h.flat));const double k=ramp(.55,.85,m_.dot(h.flat))*ramp(.20,.50,-h.flat.y);if(k>0)h.calm=(h.flat+(to-h.flat)*k).unit();}      // a ledge narrower than the broad scale takes the middle one: else every cell of its underside gathers light its own way (hatching in the Well)
        P c=bedColour(y+thrown*(1-.7*flat_),std::max(wide+6.5*flat_,foot*1.2));      // on a floor or a ceiling the edge of a bed would wander about like a line on a map: there the colour is the mean of what lies near
        {const double side=1-std::abs(n.y),line=ramp(-.05,.55,noise((p.x+p.z*.7)/1.15,y/16,1.5,33)+.4*(foot<.7*.33?noise((p.x+p.z*.7)/.33,y/7,2.5,34)*seen(.33):0.)),k=(line*seen(1.15)+.38*(1-seen(1.15)))*side*(1-level_)*(1-cut)*(.35+.65*ramp(-.3,.5,noise(p.x/14,y/10,4.5,35)));if(k>.02)c=c+(bedColour(y+thrown+2.2+2.4*rnd(j_,1,23),2.6)-c)*(.62*k);}
        c=c*(1+(.07+.18*ramp(.05,.55,noise(p.x/60,y/15,p.z/60,53)))*band*(1-.85*flat_)*(bedding?1-.7*sat(1-cut):1));      // the fine lines come in bundles, with plain rock between, as on the wall beside
        if(foot<.05){const double leaf=noise(p.x/7,t/.085,p.z/7,62)*seen(.085),side=1-std::abs(n.y);c=c*(1+.13*leaf*side*(1-.35*cut));n=(n+P{0,.20*leaf*side*(1-.5*cut),0}).unit();}
        const double mottled=.5*(foot<.7*2.3?noise(p.x/2.3,p.y/2.3,p.z/2.3,6)*seen(2.3):0.)+.5*(foot<.7*.41?noise(p.x/.41,p.y/.41,p.z/.41,7)*seen(.41):0.),grain=(foot<.7*.021?noise(p.x/.021,p.y/.021,p.z/.021,8)*seen(.021):0.);c=c*(1+.09*mottled+.10*grain);
        // The town's fine layers end nowhere at a line: they come out of the soft wall beside over some 100 m, in tongues along the beds, early here and late there. 0 at the border, 1 in the middle.
        const double deep_=std::min({p.x-pack->lo.x,pack->hi.x-p.x,(pack->hi.y-p.y)*1.6})+34*noise(p.x/47,p.y/9.5,p.z/47,57)+13*noise(p.x/15,p.y/3.1,p.z/15,58),fine_=ramp(6,112,deep_);
        // weather: old faces have a dark warm crust where they lie open, runs below the ledges, dust on what lies flat
        const double old=1-cut;
        double varnished=0;
        // the cliff's own stains: brown clouds of every size from 40 m down to 2 m, as on the wall beside; the same all over
        const double crust=.1;      // one crust on all old faces, that of the wall beside
        if(bedding){const double wall_=old*ramp(.35,.75,1-std::abs(n.y))*(1-level_);c=P{c.x*(1-.44*.12*old),c.y*(1-.55*.12*old),c.z*(1-.64*.12*old)};if(wall_>.02){const double face_[3]={n.x,n.y,n.z};const auto k=bedding->look(p.x,p.y,p.z,face_,foot);const double much=1-.20*fine_;      // full at the border, as on the wall beside, else the town is a calm panel in a cloudy cliff; a little less in the middle, where real ledges cast shade of their own
            c=c*(1+((1+k.tone)*std::max(.66*fine_,k.light)-1)*wall_);n=(n-P{k.tilt[0],k.tilt[1],k.tilt[2]}*(wall_*much)).unit();}}
        else{const double q=.46*noise(p.x/38,p.y/22,p.z/38,42)+.52*noise(p.x/14,p.y/9,p.z/14,43)+.42*(foot<.7*5.2?noise(p.x/6.,p.y/3.6,p.z/6.,44)*seen(4.):0.)+.24*(foot<.7*1.9?noise(p.x/2.4,p.y/.7,p.z/2.4,45)*seen(1.4):0.),k=old*ramp(-.10,.62,q);c=P{c.x*(1-.44*k),c.y*(1-.55*k),c.z*(1-.64*k)};}
        const double up=n.y,face=1-std::abs(up),run=ramp(.05,.62,noise(p.x/1.7+p.z/1.7,y/19,3.5,9))*face*seen(1.7),varnish=crust*old*face*(.30+.45*run+.18*noise(p.x/11,p.y/7,p.z/11,10));
        c=P{c.x*(1-.42*varnish),c.y*(1-.55*varnish),c.z*(1-.60*varnish)};
        // Joints and thin layers of bare rock by the canyon's own rule (a64aea, ground/canyons/put-wall6.py; the shape in town.hpp uses the same numbers). What is thinner than the baked cells lives here, as shade and slope: a joint is a dark notch that ends at the soft layer above and below, a layer catches light on its upper edge.
        if(const double wall_=old*ramp(.35,.75,face)*(1-level_)*(bedding?.25+.75*fine_:1);wall_>.05&&foot<1.3){
            const auto one=[](int k,int salt){return 2*rnd(k,salt,97)-1;};const auto layer=[&](double z,double metres,int salt,double soft){const double q=z/metres,i=std::floor(q),e=ramp(.5-soft,.5+soft,q-i);return one(int(i),salt)*(1-e)+one(int(i)+1,salt)*e;};
            const auto block=[&](double x,double metres,int salt,double& own){const double q=x/metres,i=std::floor(q),t=q-i,off=(t-(.2+.6*rnd(int(i),salt,0)))*metres,w=metres*(.016+.012/(metres+.4))*(.35+1.9*std::pow(rnd(int(i),salt,3),2)),e=ramp(-.14,.14,off);own=(2*rnd(int(i),salt,1)-1)*(1-e)+(2*rnd(int(i)+1,salt,1)-1)*e;const double soft=std::max(w*1.9+.02,foot*.8);return rnd(int(i),salt,2)>.5?(1-ramp(w*.3,soft,std::abs(off)))*std::min(1.,2*w/soft+.15):0.;};
            const double way=p.x+.30*noiseMaker(p.x/6.1,p.y/6.1,p.z/6.1,111)+.11*noiseMaker(p.x/1.3,p.y/1.3,p.z/1.3,112);double bigOwn,smallOwn;const double bigGap=block(way,13,97,bigOwn),smallGap=block(way,2.9,99,smallOwn)*seen(.5);
            const double level=p.y+pack->head.dip[0]*p.x+pack->head.dip[1]*p.z+.12*noiseMaker(p.x/38,p.y/38,p.z/38,65)+.30*bigOwn+.09*smallOwn,e_=std::max(.05,foot*.6);
            const double strong=ramp(-.25,.20,layer(level,6.3,93,.13)),firm=ramp(-.10,.35,layer(level,1.9,94,.16)),many=ramp(-.20,.45,noiseMaker(p.x/41,p.y/41,p.z/41,96)),last=.15+1.05*ramp(-.25,.45,noiseMaker(p.x/17,p.y/17,p.z/17,115)),open_=.35+.75*ramp(-.40,.40,noiseMaker(p.x/8.3,p.y/8.3,p.z/8.3,116));
            const auto body=[&](double z){return .17*layer(z,1.9,94,.16)*seen(1.3)+.06*layer(z,.55,95,.30)*seen(.4);};const double slope=last*(body(level+e_)-body(level-e_))/(2*e_),gap=open_*std::max(.95*strong*bigGap,.70*many*firm*smallGap);
            n=(n+P{0,-.85*slope*wall_,0}).unit();c=c*((1-.52*gap*wall_)*(1+std::clamp(-.22*slope,-.16,.16)*wall_));}
        // Desert varnish: where rain comes over a lip it leaves dark curtains, in groups, broad ones with thin ones between, longest under the strong layers; they thin out downwards. A tint of the rock's own colour.
        if(const double wall_=old*ramp(.55,.85,face)*(1-level_);wall_>.05){const double x=p.x+.30*noise(p.x/3,p.y/9,1.,70)+.05*noise(p.x/.6,p.y/2.2,1.,78),group=ramp(-.02,.40,noise(p.x/13,p.y/70,3.,72)),length_=ramp(-.30,.35,noise(p.x/4.5,p.y/21,7.,76)),
                strand=ramp(-.10,.45,.62*noise(x/1.7,p.y/75,4.,73)+.42*(foot<.7*.62?noise(x/.62,p.y/44,5.,74)*seen(.62):0.)+.26*(foot<.7*.21?noise(x/.21,p.y/26,6.,75)*seen(.21):0.)),k=wall_*group*strand*length_;
            c=P{c.x*(1-.50*k),c.y*(1-.60*k),c.z*(1-.66*k)};varnished=k;}
        const double dust=ramp(.55,.93,up)*(.55+.25*(foot<.7*.9?noise(p.x/.9,0,p.z/.9,11)*seen(.9):0.));const P sand=(bedColour(y,8)+P{.10,.075,.045})*1.05;c=c+(sand-c)*(dust*(1-wash*.5));
        // a floor that is walked on: pale and rubbed where feet go, sand and grit blown into the corners, darker in the worn places
        if(const double floor_=cut*ramp(.6,.93,up);floor_>.03){const double corner=ramp(.46,.20,pack->at(p+V3{0,.5,0}))*(.6+.4*noise(p.x/.5,1,p.z/.5,36)),patch=.5+.5*(foot<.7*2.6?noise(p.x/2.6,3,p.z/2.6,37)*seen(2.6):0.),scuff=(foot<.7*.16?noise(p.x/.16,5,p.z/.16,38)*seen(.16):0.);const P mean=bedColour(y,14),grit=(mean+P{.16,.125,.075})*1.12;c=c+(grit*(.90+.12*scuff)-c)*(floor_*std::clamp(.38+.30*patch+.55*corner,0.,.95));c=c*(1-.16*floor_*(1-patch)*(1-corner));}
        // fresh cuts are paler, and carry the strokes of the pick: short ones, each with its own length, depth and place, some missing; the arm's direction turns from one spot to the next. Never rows that run on.
        if(cut>.02){c=c*(1+.16*cut);const double along=std::abs(n.x)>std::abs(n.z)?p.z:p.x,here=(1-ramp(.06,.30,foot/.075))*ramp(-.35,.25,noise(p.x/2.1+p.z/2.1,p.y/1.4,6.,77))*cut*(1-ramp(.28,.52,std::abs(up)))*(1-std::max(frame,ramp(.06,.38,wash)));
            if(here>.01){const int patch=int(std::floor(along/.85+.6*noise(p.y/.7,along/.9,2,21))),lift=int(std::floor(p.y/.62+.6*noise(along/.7,p.y/.9,5,22)));const double lean=.15+.8*rnd(patch,lift,23)*(rnd(patch,lift,12)<.93?1:-.4),wide=.050+.040*rnd(patch,lift,24);
                const double row=(p.y+along*lean)/wide+.9*noise(along/.33,p.y/.21,7,25);const int r=int(std::floor(row));const double f=row-r,len=.13+.16*rnd(r,patch,26),pos=along/len+rnd(r,lift,27);const int k=int(std::floor(pos));const double q=pos-k,luck=rnd(r*31+patch,k*17+lift,28),deep=(luck<.52?0:.25+.75*luck)*std::min(1.,4*std::min(q,1-q)),shape=(f<.72?f/.72:(1-f)/.28)-.5;
                c=c*(1+.13*shape*deep*here);n=(n+P{0,-.13*here*deep*(f<.72?1:-2.2),0}).unit();
                // courses: every arm's height the cutter began anew, and the wall steps a finger's breadth
                const double course=(p.y+.10*noise(along/2.3,p.y/3,7,58))/.86,q0=course-std::floor(course),edge=std::exp(-std::pow((q0-.03)/.035,2))*here*ramp(-.35,.2,noise(along/3.1,std::floor(course),2,59));c=c*(1-.24*edge);n=(n+P{0,.30*edge,0}).unit();}
            if(foot<.03&&std::abs(up)<.45){const V3 out{p.x+n.x*.28,0,p.z+n.z*.28};double high=9;for(const double h_:{.35,.65,.95,1.25,1.55,1.85})if(pack->at(V3{out.x,p.y-h_,out.z})<0){high=h_;break;}
                if(high<3){const double rub=std::exp(-std::pow((high-1.12)/.36,2))*ramp(-.5,.25,noise(along/1.7,1,p.y/2,60))*(1-ramp(.015,.03,foot)),dirt_=ramp(.65,.2,high);c=c*(1-.17*rub-.20*dirt_*(.6+.4*noise(along/.4,p.y/.3,4,61)));n=(n+(P{smooth.x,smooth.y,smooth.z}-n)*(.75*rub)).unit();rubbed=rub;}}}
        // limewash inside, the family's own earth round its doors and along the foot of its rooms; both worn where shoulders pass, stained below
        if(own&&(wash>.02||frame>.02)){
            // plaster falls for a reason: at the foot, where water stands in the wall, under a ledge that drips, along a few cracks. There in pieces of every size; elsewhere it is whole
            const double wide_=foot<.7*1.7?noise(p.x/1.7,p.y/1.3,p.z/1.7,14)*seen(1.7):0.,crack_=std::abs(noise(p.x/2.6,p.y/4.1,p.z/2.6,63)),some=ramp(.05,.40,noise(p.x/7,p.y/6,p.z/7,64)),drip=pack->at(p+V3{n.x*.22,.75,n.z*.22})<.02?1.:0.;
            const double why=std::max({ramp(1.35,.10,foot_+.45*wide_),ramp(.12,.50,wet),.75*drip,.70*some*(1-ramp(.02,.16,crack_))}),piece=.75*wide_+.50*(foot<.7*.5?noise(p.x/.5,p.y/.42,p.z/.5,15)*seen(.5):0.)+.24*(foot<.7*.13?noise(p.x/.13,p.y/.11,p.z/.13,48)*seen(.13):0.),end_=1.15-1.20*why;
            const double fray=(1-ramp(end_-.04,end_+.04+foot,piece))*(1-.8*some*(1-ramp(.008,.022+foot*.5,crack_))*seen(.06)),level=1-ramp(.55,.9,up),k=std::max(frame,ramp(.1,.6,wash))*(.25+.75*fray)*level;const double tone=1+.09*mottled+.07*noise(p.x/3.7,p.y/5,p.z/3.7,16)+.05*(foot<.7*.22?noise(p.x/.22,p.y/.5,p.z/.22,48)*seen(.22):0.);const P with=frame>.02?own->paint:own->lime+(own->paint-own->lime)*low;c=c+(with*tone-c)*(.92*k);
            // rain and hands: grey runs below ledges and sills, a yellowed tone where smoke goes by, chips to the bare rock
            {const double run=ramp(.05,.55,noise((p.x+p.z)/.42,p.y/3.6,3.5,56))*(1-std::abs(up)),old_=ramp(-.1,.6,noise(p.x/2.7,p.y/2.1,p.z/2.7,57));c=P{c.x*(1-k*(.20*run+.10*old_)),c.y*(1-k*(.23*run+.17*old_)),c.z*(1-k*(.26*run+.28*old_))};}
            // the foot of a limewashed wall: splashed with street dirt, rubbed off in patches
            const double dirt=k*ramp(.62,.02,foot_-.16*noise(p.x/.45,2,p.z/.45,49)-.06*(foot<.7*.12?noise(p.x/.12,p.y/.12,p.z/.12,50)*seen(.12):0.));if(dirt>.01)c=c+(bedColour(y,8)*.72-c)*(.60*dirt);}
        if(soot>.02){const double k=sat(soot*(1.05+.35*noise(p.x/.5,p.y/1.1,p.z/.5,16)));c=c+(P{.030,.026,.024}-c)*(.82*k);}
        h.rough=.88-.30*rubbed-.14*varnished;
        // small relief of the bare rock
        const double e=std::max(.012,foot);if(foot<.12){const auto rough=[&](V3 q){return .018*(foot<.7*.15?noise(q.x/.19,q.y/.12,q.z/.19,17)*seen(.15):0.)+.006*(foot<.7*.04?noise(q.x/.045,q.y/.035,q.z/.045,18)*seen(.04):0.);};const double r0=rough(p),k=(1-.7*wash)*(1-.5*cut);const P g{(rough(p+V3{e,0,0})-r0)/e,(rough(p+V3{0,e,0})-r0)/e,(rough(p+V3{0,0,e})-r0)/e};n=(n-(g-n*g.dot(n))*k).unit();}
        wet=sat(wet*(1+.15*noise(p.x/.8,p.y/1.6,p.z/.8,19)));if(wet>.03){const double q=ramp(.12,.6,wet),grey=.27*c.x+.66*c.y+.07*c.z;c=(P{grey,grey,grey}+(c-P{grey,grey,grey})*1.2)*(1-.36*q);h.rough=.88-.66*q*(1-.75*ramp(.008,.05,foot));      // far away the small wet faces look every way at once: a broad sheen, no single white sparks
            // where it never dries: moss and maidenhair green, only near the damp line
            const double fine=(foot<.7*.09?noise(p.x/.09,p.y/.12,p.z/.09,20)*seen(.09):0.),tuft=.5*fine+.6*(foot<.7*.4?noise(p.x/.38,p.y/1.1,p.z/.38,24)*seen(.4):0.)+.45*noise(p.x/.9,p.y/5.5,p.z/.9,63),lush=ramp(.18,1.05,wet),moss=lush*lush*ramp(.55-.95*lush,1.15-.75*lush,tuft+.35)*(1-ramp(.8,1,up)*.5)*.78;
            const P young{.120,.150,.040},old_{.045,.070,.026};c=c+((old_+(young-old_)*sat(.45+.6*tuft))*(1+.35*fine+.2*grain)-c)*moss;h.rough+=(.9-h.rough)*moss;}
        // towards the land the engine's own ground takes over, in tongues and not along a line; `bare` is that ground's share
        if(double s=carved::rim(p,pack->lo,pack->hi);s<1){s=sat(s);const double w=noise(p.x/13,p.y/9,p.z/13,51)+.5*noise(p.x/4.1,p.y/2.6,p.z/4.1,52);h.bare=1-ramp(.10,.95,s+.75*w*s*(1-s));}
        h.normal=n;h.colour={std::clamp(c.x,.01,.9),std::clamp(c.y,.01,.9),std::clamp(c.z,.01,.9)};
    }
    bool trace(P o,P d,double from,double far,double pixel,FormHit& out)const override{
        double t=0,cell=.25;int face=0;const V3 a{o.x,o.y,o.z},b{d.x,d.y,d.z};if(!pack->trace(a,b,from,far,pixel,t,cell,face))return false;
        out=FormHit{};out.t=t;
        // a ray that only gathers light: colour and all later bounces of this patch are known (light.hpp)
        if(glow&&pixel>.1&&!face){const V3 p=a+b*t,n=pack->normal(p,std::max(cell*.75,.05));carved::Four& q=held();carved::around(*glow,*pack,p,n,q);
            if(q.n){using carved::unroot;double colour[3]{},sky[3]{};for(int k=0;k<q.n;++k){const carved::Far& w=glow->far[q.f[k]->far];for(int j=0;j<3;++j){colour[j]+=q.w[k]*unroot(q.f[k]->colour[j]);sky[j]+=q.w[k]*unroot(w.sky[j]);}}const carved::Near* f=q.f[0];out.flat=out.normal={n.x,n.y,n.z};out.colour={colour[0],colour[1],colour[2]};out.rough=.88;out.rest=this;out.restAt=unsigned(f-glow->near);out.restSky={sky[0],sky[1],sky[2]};if(out.flat.dot(d)>0)out.flat=(out.flat-d*(1.02*out.flat.dot(d))).unit();if(wide){Last& l=last();l.p=p;l.flat=out.flat;l.t=t;}return true;}}
        surface(a+b*t,t*pixel,cell,out);
        if(inMirror&&glow&&!face){const V3 p=a+b*t,n=pack->normal(p,std::max(cell*.75,.05));carved::Four& q=held();carved::around(*glow,*pack,p,n,q);if(q.n){double sky[3]{};for(int k=0;k<q.n;++k)for(int j=0;j<3;++j)sky[j]+=q.w[k]*carved::unroot(glow->far[q.f[k]->far].sky[j]);out.rest=this;out.restAt=unsigned(q.f[0]-glow->near);out.restSky={sky[0],sky[1],sky[2]};}}      // seen in water: the light from around is known here too; the straight sun is asked at the very spot (put-mirror.py)
        if(face){P n{0,0,0};(std::abs(face)==1?n.x:std::abs(face)==2?n.y:n.z)=face>0?1:-1;out.flat=out.normal=n;}
        if(out.flat.dot(d)>0){out.flat=out.flat-d*(1.02*out.flat.dot(d));out.flat=out.flat.unit();}return true;}
    bool blocks(P o,P d,double from,double far,double pixel)const override{if(beams&&far>60&&beams->cut(*pack,{o.x,o.y,o.z},{d.x,d.y,d.z},far))return true;const V3 a{o.x,o.y,o.z},b{d.x,d.y,d.z};
        // Near the border this rock is a skin over the land that the eye no longer sees (`bare` in surface). What cannot be seen throws no shadow either: else the land under it lies dark up to the straight edge of the box.
        double t=0,cell;int face;
        const auto solid=[&](V3 q){if(!(q.x>pack->lo.x&&q.y>pack->lo.y&&q.z>pack->lo.z&&q.x<pack->hi.x&&q.y<pack->hi.y&&q.z<pack->hi.z))return false;return pack->value(pack->find(q),q)<0;};
        const auto skin=[&](double& s){for(int n=0;n<400&&s<far;++n,s+=.5){const V3 q=a+b*s;if(!solid(q))return false;if(carved::rim(q,pack->lo,pack->hi)>carved::SKIN)return true;}return false;};      // on through the skin: out into the air, or into rock that counts
        if(const V3 q=a+b*from;carved::rim(q,pack->lo,pack->hi)<carved::SKIN&&solid(q)&&skin(from))return true;
        for(int k=0;k<20;++k){if(from>=far||!pack->trace(a,b,from,far,pixel,t,cell,face,true))return false;if(carved::rim(a+b*t,pack->lo,pack->hi)>carved::SKIN)return true;from=t+.05;if(skin(from))return true;from+=.02;}return false;}
    static carved::Four& held(){static thread_local carved::Four q;return q;}
    struct Last {V3 p;P flat;double t=0;};static Last& last(){static thread_local Last q;return q;}
    // Sunlight over an area. The engine sends the same few gathering rays from every point; a far one that asks one single spot for its sun hits a small sunlit patch or misses it, and the patch's outline shows on every wall around, once for each ray (the Well, round 20).
    // Such a ray stands for some metres of wall. It gets the mean straight sunlight there: over boxes of 4 m, by the six ways a wall can face, run over from box to box. A near ray keeps its one spot, so rooms and corners stay exact.
    // A box holds up to 24 of the baked patches. Its mean is worked out when first asked for and depends on box and sun alone, never on who asks: five players see what one sees.
    struct Wide {std::vector<int> cell;struct Box {uint32_t patch[24];int n=0;float plane=0;};std::vector<Box> box;std::unique_ptr<std::atomic<uint64_t>[]> mean;int nx=0,ny=0,nz=0;};
    std::unique_ptr<Wide> wide;
    void widen(){auto w=std::make_unique<Wide>();const auto& h=pack->head;w->nx=h.n[0];w->ny=h.n[1];w->nz=h.n[2];w->cell.assign(size_t(w->nx)*size_t(w->ny)*size_t(w->nz)*6,-1);std::vector<std::array<uint32_t,24>> luck;std::vector<double> sum;std::vector<int> many;
        for(uint32_t i=0;i<glow->head.slots;++i){const carved::Near& f=glow->near[i];if(f.key==~0u)continue;const V3 c=carved::farCorner(*pack,f.key)-pack->lo;const int side=int(f.key%6),x=int(c.x/carved::ROOT),y=int(c.y/carved::ROOT),z=int(c.z/carved::ROOT);int& at_=w->cell[((size_t(y)*size_t(w->nz)+size_t(z))*size_t(w->nx)+size_t(x))*6+size_t(side)];if(at_<0){at_=int(w->box.size());w->box.emplace_back();luck.push_back({});sum.push_back(0);many.push_back(0);}
            auto& b=w->box[size_t(at_)];auto& l=luck[size_t(at_)];sum[size_t(at_)]+=side<2?c.x:side<4?c.y:c.z;++many[size_t(at_)];const uint32_t q=hash(f.key);if(b.n<24){l[size_t(b.n)]=q;b.patch[b.n++]=i;}else{const auto m=std::max_element(l.begin(),l.end());if(q<*m){b.patch[m-l.begin()]=i;*m=q;}}}
        for(size_t i=0;i<w->box.size();++i)w->box[i].plane=float(sum[i]/many[i]+carved::PATCH/2);w->mean=std::make_unique<std::atomic<uint64_t>[]>(w->box.size()*2);wide=std::move(w);}
    static uint32_t moment(P sun,V3& d){const int x=int(std::lround(sun.x*290)),y=int(std::lround(sun.y*290)),z=int(std::lround(sun.z*290));d=V3{double(x),double(y),double(z)}.unit();return hash(uint32_t(x)*0x9e3779b1u^hash(uint32_t(y)*0x85ebca6bu^hash(uint32_t(z)+77u)))|1u;}
    // The other sun of this moment, as this thread last saw it. Two suns, two places to remember an answer: a new answer never pushes out the other sun's (picked by a hash, both suns met in one place at some hours and the Well took nine times as long, round 23).
    template<int Memory>static uint32_t otherSun(uint32_t when){static thread_local uint32_t now=0,before=0;if(when!=now){before=now;now=when;}return before;}
    double area(V3 p,P n,P sun)const{      // mean of (sunlit share times slant) around p
        if(sun.y<-.02)return 0;const Wide& w=*wide;V3 s;const uint32_t when=moment(sun,s),other=otherSun<0>(when);const V3 a=p-pack->lo;const double g[3]={a.x/carved::ROOT-.5,a.y/carved::ROOT-.5,a.z/carved::ROOT-.5},m[3]={n.x,n.y,n.z},at_[3]={a.x,a.y,a.z};const int size[3]={w.nx,w.ny,w.nz};int base[3];double part[3];for(int k=0;k<3;++k){base[k]=int(std::floor(g[k]));part[k]=g[k]-base[k];}double sum=0,all=0;
        for(int c=0;c<8;++c){int q[3];double share=1;bool in=true;for(int k=0;k<3;++k){const int up=c>>k&1;q[k]=base[k]+up;share*=up?part[k]:1-part[k];in&=q[k]>=0&&q[k]<size[k];}if(!in||share<.003)continue;
            for(int k=0;k<3;++k){const double much=share*m[k]*m[k];if(much<.003)continue;const int id=w.cell[((size_t(q[1])*size_t(w.nz)+size_t(q[2]))*size_t(w.nx)+size_t(q[0]))*6+size_t(k*2+(m[k]>0?0:1))];if(id<0)continue;const auto& b=w.box[size_t(id)];const double off=b.plane-at_[k],weight=much*std::exp(-off*off/4);
                auto* two=&w.mean[size_t(id)*2];uint64_t had=two[0].load(std::memory_order_relaxed);const uint32_t first=uint32_t(had>>32);if(first!=when)had=two[1].load(std::memory_order_relaxed);float v;if(uint32_t(had>>32)==when){const uint32_t bits=uint32_t(had);std::memcpy(&v,&bits,4);}
                else{double lit=0;for(int i=0;i<b.n;++i){const carved::Near& f=glow->near[b.patch[i]];const V3 r=V3{double(f.n[0]),double(f.n[1]),double(f.n[2])}.unit();const double z=r.dot(s);if(z>0&&free(b.patch[i],s))lit+=z;}v=float(lit/b.n);uint32_t bits;std::memcpy(&bits,&v,4);two[first==other?1:0].store(uint64_t(when)<<32|bits,std::memory_order_relaxed);}
                sum+=weight*v;all+=weight;}}
        return all>1e-6?sum/all:-1;}
    bool free(unsigned at,V3 d)const{const carved::Near& f=glow->near[at];const V3 c=carved::farCorner(*pack,f.key),n=V3{double(f.n[0]),double(f.n[1]),double(f.n[2])}.unit(),p=c+V3{double(f.at[0]),double(f.at[1]),double(f.at[2])}*(carved::PATCH/255)+n*.015;double t,cell;int face;return !pack->trace(p,d,1e-3,600,.05,t,cell,face,true);}
    // Does this patch see the sun? Asked once for every place of the sun (steps of a fifth of a degree), then remembered. The answer depends on patch and sun alone, never on who asked first.
    bool restSees(unsigned at,int which,P sun)const override{return wide?false:sees(at,which,sun);}      // with areas the sun's straight part comes with restSun
    bool sees(unsigned at,int which,P sun)const{if(sun.y<-.02)return false;const int x=int(std::lround(sun.x*290)),y=int(std::lround(sun.y*290)),z=int(std::lround(sun.z*290));const uint32_t when=(hash(uint32_t(x)*0x9e3779b1u^hash(uint32_t(y)*0x85ebca6bu^hash(uint32_t(z)+77u)))|1u)<<1,other=otherSun<1>(when);(void)which;auto* two=&shade[size_t(at)*2];uint32_t had=two[0].load(std::memory_order_relaxed);const uint32_t first=had&~1u;if(first!=when)had=two[1].load(std::memory_order_relaxed);if((had&~1u)==when)return had&1u;
        const carved::Near& f=glow->near[at];const V3 c=carved::farCorner(*pack,f.key),n=V3{double(f.n[0]),double(f.n[1]),double(f.n[2])}.unit(),d=V3{double(x),double(y),double(z)}.unit(),p=c+V3{double(f.at[0]),double(f.at[1]),double(f.at[2])}*(carved::PATCH/255)+n*.015;double t,cell;int face;const bool free=!pack->trace(p,d,1e-3,600,.05,t,cell,face,true);two[first==other?1:0].store(when|(free?1u:0u),std::memory_order_relaxed);return free;}
    P restSun(unsigned at,P sun)const override{P s=later(at,sun);if(!wide||inMirror)return s;const Last& q=last();const double z=std::max(0.,q.flat.dot(sun)),far_=ramp(6,14,q.t);double e=0;if(far_>0){const double m=area(q.p,q.flat,sun);if(m<0)return s+P{1,1,1}*(z>0&&sees(at,sun.x>0,sun)?z:0.);e=far_*m;}if(far_<1&&z>0&&sees(at,sun.x>0,sun))e+=(1-far_)*z;return s+P{1,1,1}*e;}
    P later(unsigned at,P sun)const{if(static std::atomic<int> told{0};told<2){static std::mutex say;std::lock_guard<std::mutex> hold(say);static P was{0,0,0};if(told<2&&(told==0||was.dot(sun)<.99999)){was=sun;++told;std::fprintf(stderr,"PERI_CIV: carved light, sun %.6f %.6f %.6f\n",sun.x,sun.y,sun.z);}}// asked right after the ray came back, by the same thread: then for the same four patches
        const carved::Four& q=held();const auto one=[&](const carved::Near& near_){const carved::Far& f=glow->far[near_.far];int i[4];double w[4];carved::between({sun.x,sun.y,sun.z},i,w);double s=0;for(int k=0;k<4;++k)s+=w[k]*carved::unroot(f.sun[i[k]]);s*=f.scale*std::clamp(1+sun.y*12,0.,1.);return P{carved::unroot(f.tint[0]),carved::unroot(f.tint[1]),carved::unroot(f.tint[2])}*s;};
        if(!q.n||q.f[0]!=glow->near+at)return one(glow->near[at]);P s{0,0,0};for(int k=0;k<q.n;++k)s=s+one(*q.f[k])*q.w[k];return s;}
    static std::shared_ptr<const Form> make(unsigned,double){
        const char* name=std::getenv("PERI_CIV_CARVED");if(!name||!*name)return nullptr;
        static std::mutex one;static std::map<std::string,std::weak_ptr<const Form>> held;std::lock_guard<std::mutex> hold(one);auto& q=held[name];if(auto f=q.lock())return f;
        auto g=std::make_shared<Rock>(std::make_shared<const carved::Pack>(name));if(const char* l=std::getenv("PERI_CIV_CARVEDLIGHT");l&&*l&&std::strcmp(l,"0")){g->glow=std::make_shared<const carved::FarLight>(l,*g->pack);g->shade=std::make_unique<std::atomic<uint32_t>[]>(size_t(g->glow->head.slots)*2);if(const char* o=std::getenv("PERI_CIV_CARVEDAREA");!o||std::strcmp(o,"0"))g->widen();}if(const char* l=std::getenv("PERI_CIV_CARVEDBEDDING");l&&*l&&std::strcmp(l,"0")){auto b=std::make_unique<const carved::Bedding>(l);if(b->any)g->bedding=std::move(b);}if(const char* l=std::getenv("PERI_CIV_CARVEDBEAM");l&&*l&&std::strcmp(l,"0"))g->beams=std::make_unique<const carved::Beams>();std::shared_ptr<const Rock> f=g;q=f;std::fprintf(stderr,"PERI_CIV: carved rock %s, %.0f MB, %u bricks\n",name,double(f->pack->bytes)/1e6,f->pack->head.bricks);return f;}
};
}
