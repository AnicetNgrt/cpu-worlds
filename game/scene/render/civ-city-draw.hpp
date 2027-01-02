#pragma once
#include "parts.hpp"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <future>
#include <map>
#include <mutex>
#include <thread>
#include <sched.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "screen-size.hpp"
#include "city-samples.hpp"
#include "city-apertures.hpp"
#include "crew-pieces.hpp"
#include <stdexcept>
#include <unordered_map>
#include "civ-turn.hpp"
#include "civ-skystore.hpp"
// Renderer side of the new city: packs rays, asks civ-city.cpp what is hit, lights it with the engine's own field and shadows.
// Drawn BEFORE the plants and the air: plants stand in front of houses, haze, cloud, rain and film come from the engine.
#include <algorithm>
#include <array>
#include <map>
#include "civ-switch.hpp"
#include "civ-places.hpp"
#include "foliage-path.hpp"
#include "garden.hpp"
#include "civ-planetlight.hpp"      // light from below for everything high over Pelagos
#if __has_include("civ-bedtree.hpp")
#define CIV_LOAD_FILL                                              // the plant group's civ-load.hpp: fill() takes one place after another
#endif
#include "civ-bedsoil.hpp"
#include "civ-towns.hpp"
#ifdef CIV_SKYLIGHT                                              // only with a tested civ/light/sky-N; by its author not reliable with real day values yet (22 December)
#include "civ-skylight.hpp"
#endif
#include <atomic>
#include <chrono>
#include <memory>
#include "civ-wash.hpp"
#include "civ-lamplight.hpp"                                    // a70b2d80e634ea75e: one lamp source for houses, ways, land, plants and water
#include <mutex>
#include <optional>
#include <vector>
#include <array>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <vector>
namespace peri::civcitydraw {
constexpr int lanes=int(sizeof(F)/sizeof(float));
inline F take(const float* p){F v;std::memcpy(&v,p,sizeof v);return v;}
inline V take(const float (&p)[3][civcity::most]){return V(take(p[0]),take(p[1]),take(p[2]));}
inline void give(float* p,F v){std::memcpy(p,&v,sizeof v);}
// The body the place stands on: 0 Pelagos (usual), 1 Aurelia, 2 Cinder, 3 Vesper, 4 Glacia. Of the place in this view.
inline thread_local int here=0;inline int home(){return here;}   // set by City::get() and by every call into City, from the place of this view
inline float lowest(){return home()==0?7790.f:-1.e9f;}          // Pelagos: nothing is lit below the sea
inline thread_local const geo::Frame* landFrame=nullptr;         // set by draw(), for the thin layers of the same rays
// Light on built surfaces off Pelagos. foliage::Field::at() knows only the air of Pelagos, so its members are filled from what the renderer's own ground uses there.
//   Cinder: lunar.hpp (suns without air, starlight), light returned by the ground. The light of Pelagos in its sky: glowOf() below.
//   Vesper: igneous.hpp, main and second sun through its gas and dust, its sky. STAND-IN: mean dust everywhere, no clouds, no ash columns.
//   Glacia: glacial.hpp for the main sun, the frame's solved dome for the sky. Its ground has no second sun, so walls have none either.
//   Aurelia: STAND-IN, suns above the clouds only; its own functions come with the call before the gas.
// PERI_CIV_BASE=1, Glacia: the fixed light the renderer gives its own snow and ice on top of sun and sky (`fresh` in firn.hpp, same numbers, exposure .3). Without it our walls stand black on ice that is lit, in shade and at night.
inline bool baseOn(){static const bool on=[]{const char* q="0";return q&&std::atoi(q)==1;}();return on;}
inline V iceBase(F mu){return V(.0034f,.0062f,.0112f)+V(.023f,.047f,.102f)*(smooth(-.21f,.164f,mu)*.811f);}
inline const V iceGround(.62f,.68f,.72f);
struct OpenSky {int body=-1;double seconds=0;};
inline thread_local OpenSky openSky{};      // the world and clock this thread is drawing, for peri_civ_open
}
extern "C" void peri_civ_open(const double* at,double* share);      // scene.cpp, arriving.hpp
namespace peri::civcitydraw {
struct NightLight {float low=0,high=0;NightLight(){const char* q=std::getenv("PERI_CIV_NIGHTLIGHT");if(q&&(std::sscanf(q,"%f/%f",&low,&high)<2||!(low>0&&high>low)))low=high=0;}bool on()const{return high>0;}static const NightLight& it(){static const NightLight s;return s;}};
inline F lightOf(V a){return a.x*.2126f+a.y*.7152f+a.z*.0722f;}
inline const V nightBase(.0034f,.0062f,.0112f);      // the part of iceBase that is left at night. The rest belongs to dusk: faded in too, walls would swell up blue between dusk and night
// The share of nightBase that is given: by the light of the sky and the main sun on level ground. One function for walls (otherWorld) and for snow on them, which takes the same amount out again.
inline F nightShare(V up,V main,F mu){const float w=geo::shadeworld::watts();const V sky=landFrame&&landFrame->dome?landFrame->dome->ambient(up):V(.08f,.13f,.2f)*(smooth(-.115f,.047f,mu)*w);static const float low=NightLight::it().low,high=NightLight::it().high,half=std::sqrt(low*high),a=half/(half+high),b=half/(half+low);const F seen=lightOf(sky)+lightOf(main)*sat(mu);return smooth(a,b,F(half)/(seen+half));}      // by factors, not by equal steps: at dusk the light falls to a tenth in seconds, and walls would light up all at once
// The day sky of Vesper as it is drawn, by the main sun's height: measured pictures of the sky, weighed for level ground. The formula below it gave two to three times too much.
struct VesperSky {
    struct Row {float mu,c[3];};std::vector<Row> row;
    VesperSky(){const char* q=std::getenv("PERI_CIV_VESPERSKY");while(q&&*q){Row r;int n=0;if(std::sscanf(q,"%f:%f/%f/%f%n",&r.mu,&r.c[0],&r.c[1],&r.c[2],&n)<4||(!row.empty()&&r.mu<=row.back().mu)){row.clear();break;}row.push_back(r);q+=n;if(*q==';')++q;}if(row.size()<2)row.clear();}
    V light(F mu)const{V a(row[0].c[0],row[0].c[1],row[0].c[2]);for(size_t i=1;i<row.size();++i){const Row &p=row[i-1],&r=row[i];a=a+V(r.c[0]-p.c[0],r.c[1]-p.c[1],r.c[2]-p.c[2])*sat((mu-p.mu)*(1.f/(r.mu-p.mu)));}return a;}
    static const VesperSky& it(){static const VesperSky s;return s;}
};
// PERI_CIV_VESPERDOME=1: the light houses on Vesper get from the sky is the mean of the sky as the renderer draws it over their place, at the picture's own time. It takes the place of the two formulas below, by day and by night.
void domeAt(const Camera& c,const double* at,std::array<float,3>& to);      // scene.cpp. at: metres, the world's axes. First number below 0: not known, the formulas hold
inline const std::array<float,3> noDome{{-1.f,0.f,0.f}};
inline thread_local std::array<float,3> vesperDome=noDome;      // of the place being drawn; set wherever `here` is
IN_CITYLIGHT void otherWorld(foliage::Field& q,V up,F metres,float seconds)
#ifdef PART_CITYLIGHT
{
    const int id=home();q.normal=up;q.sun=key();q.amber=sunlight();q.first[0]=q.first[1]=q.first[2]=V(0);q.wet=q.coverage=q.moment=0;q.orbital=nullptr;q.onSite.mask=0;q.diffuse=V(0);q.sector[0]=q.sector[1]=F(0);q.aperture=nullptr;(void)seconds;      // the field is kept per thread: nothing of the world drawn before may stay
    const F mu=dot(up,q.sun),mu2=dot(up,q.amber),day=smooth(-.115f,.047f,mu),day2=smooth(-.041f,.029f,mu2);
    const float w=geo::shadeworld::watts(),w2=geo::shadeworld::companion();V main(0),second(0),sky(0),ground(.14f);bool solved=false;
    if(id==2){main=V(1.084f,1.032f,.978f)*w;second=V(.112f,.0683f,.0314f)*w2;sky=V(.0036f,.0047f,.0077f)*sat(mu+.17f)*w;ground=V(.143f,.132f,.121f);}
    else if(id==3){
        using Gas=spectral::Vesper;const F high=hi(0.f,metres*1.e-6f-Gas::datum);const auto m=Gas::mixture(volcanism::Sheet{});
        main=Gas::sunlight(m,high,mu)*(1.112f*w);second=Gas::sunlight(m,high,mu2)*V(.154f,.077f,.042f)*w2;if(vesperDome[0]>=0)sky=V(vesperDome[0],vesperDome[1],vesperDome[2]);else if(!VesperSky::it().row.empty())sky=VesperSky::it().light(mu)*w;else sky=(Gas::ambient().light(high,mu)*.781f+V(.035f,.023f,.019f))*(day*w);
        {static const bool say=std::getenv("PERI_CIV_SKYSAY")!=nullptr;if(say){static std::mutex door;static float last=-9;std::lock_guard<std::mutex> hold(door);if(std::fabs(mu.v[0]-last)>1.e-4f){last=mu.v[0];std::fprintf(stderr,"VESPERSKY mu %.4f second %.4f watts %.4f light %.4f %.4f %.4f\n",mu.v[0],mu2.v[0],w,sky.x.v[0],sky.y.v[0],sky.z.v[0]);}}}ground=V(.09f,.068f,.057f);
    }else if(id==4){main=V(.893f,.959f,1.023f)*geo::firn::airOf(metres,mu)*w;ground=iceGround;solved=landFrame&&landFrame->dome;if(!solved)sky=V(.08f,.13f,.2f)*day*w;}
    else{main=radiometry::primary();second=radiometry::amber();sky=V(.02f,.018f,.016f)*day*w;ground=V(.5f,.4f,.3f);}
    main=main*day;second=second*day2;
    const bool starry=id!=1&&nightfall::Eye::used>0.f&&any(nightfall::depth(up)>0.f);
    if(solved){
        const auto& dome=*landFrame->dome;sky=dome.ambient(up);const V x=norm(cross(up,V(.123f,.871f,.476f))),y=cross(up,x),a=dome.ambient(x),b=dome.ambient(-x),c=dome.ambient(y),d=dome.ambient(-y),ex=(a-b)*.5f,ey=(c-d)*.5f;
        q.first[0]=ex*x.x+ey*y.x;q.first[1]=ex*x.y+ey*y.y;q.first[2]=ex*x.z+ey*y.z;
    }
    if(id==4){const auto& night=NightLight::it();const F seen=lightOf(sky)+lightOf(main)*sat(mu);
        {static const bool say=std::getenv("PERI_CIV_SKYSAY")!=nullptr;if(say){static std::mutex door;static float last=-9;std::lock_guard<std::mutex> hold(door);if(std::fabs(mu.v[0]-last)>1.e-4f){last=mu.v[0];const V b=iceBase(mu);std::fprintf(stderr,"NIGHTLIGHT mu %.4f seen %.5f sky %.5f %.5f %.5f ice %.5f %.5f %.5f\n",mu.v[0],seen.v[0],sky.x.v[0],sky.y.v[0],sky.z.v[0],b.x.v[0],b.y.v[0],b.z.v[0]);}}}
        if(night.on())sky=sky+nightBase*(nightfall::left(mu)*nightShare(up,main,mu));else if(baseOn())sky=sky+iceBase(mu);}
    {static const float air=[]{const char* q=std::getenv("PERI_CIV_AIRGLOW");return q?float(std::atof(q)):0.f;}();if(id==3&&air>0&&vesperDome[0]<0)sky=sky+V(.10f,.014f,.004f)*air;}
    if(starry){      // the same stars as on the ground round the town
        const V x=norm(cross(up,V(.123f,.871f,.476f))),y=cross(up,x),ex=(nightfall::starlit(x,up,id)-nightfall::starlit(-x,up,id))*.5f,ey=(nightfall::starlit(y,up,id)-nightfall::starlit(-y,up,id))*.5f;
        sky=sky+nightfall::starlit(up,up,id);q.first[0]=q.first[0]+ex*x.x+ey*y.x;q.first[1]=q.first[1]+ex*x.y+ey*y.y;q.first[2]=q.first[2]+ex*x.z+ey*y.z;
    }
    q.keyLight=main;q.red=second;q.primary=any((main.x+main.y+main.z)>1.e-6f);q.warm=any((second.x+second.y+second.z)>1.e-6f);
    q.up=sky;q.down=ground*(main*sat(mu)+second*sat(mu2)+sky);q.rim=(q.up+q.down)*.5f;q.fill=foliage::display(q.up);q.sunRGB=foliage::display(q.keyLight);
}
#else
;
#endif
inline void lightAt(foliage::Field& q,V up,F metres,float seconds,const pelagic::Eclipse* eclipse,F width){
    if(home()==0){q.at(up,hi(7790.f,metres),seconds,eclipse,width);planetlight::apply(q,up,hi(7790.f,metres),seconds);}else otherWorld(q,up,metres,seconds);
}
// Pelagos stands in Cinder's sky and lights its nights. Without the shadow of mountains; the open share of the sky stands for it.
inline V glowOf(V n,V up,F metres,float seconds){return home()==2?geo::planetglow::irradiance(seconds,n,up,metres):V(0);}
// Before the first garden is made: closes the engine's ground for wild plants and stones where we build, and plants our beds.
IN_START void settle()
#ifdef PART_START
{
    if(!civcity::ready()){                                       // places are listed but not prepared: untouched nature; the picture tool prepares by itself
        const char* q=std::getenv("PERI_CIV_PREPARE");if(!q||*q!='1')return;civcity::prepareAll();
    }
    static const bool done=[]{
        static const peri::civ::World world{
            [](peri::civ::D3 from,peri::civ::D3 way,double far,double& t,peri::civ::D3& normal,bool& wall){
                const double a[3]={from.x,from.y,from.z},b[3]={way.x,way.y,way.z};double n[3];if(!civcity::touch(a,b,far,t,n,wall))return false;normal={n[0],n[1],n[2]};return true;
            },
            [](peri::civ::D3 up){geo::Frame f;f.init(0,up.x,up.y,up.z);return geo::planets[0][0]*1.e6+f.scalarHeight*1.e6;}};
        std::string why;const char *place=nullptr,*beds=nullptr;if(!civcity::planted(place,beds))return true;      // plants and their ground: the first place on Pelagos only
        std::vector<const char*> others,theirs;for(int k=1;const char* q=civcity::plantedNext(k);++k){others.push_back(q);theirs.push_back(civcity::plantedBeds(k));}
        if(!peri::civ::plantTowns(place,beds,&world,others,why,theirs)){std::fprintf(stderr,"PERI_CIV plants: %s\n",why.c_str());std::exit(9);}
        std::fprintf(stderr,"PERI_CIV: %zu beds, %zu walls or edges for climbers\n",peri::civ::growth().beds.size(),peri::civ::growth().vines.size());return true;
    }();
    (void)done;
}
#else
;
#endif
#define PERI_CIV_SKY_PART 1
struct Lit {V all,main,second,diffuse;};                             // linear; main and second: the part that comes straight from each sun
// THE one light call for built surfaces. Same field as ground and plants (foliage::Field): both suns after air, cloud and eclipse,
// the measured sky dome, light returned by the ground. Lobe and dome reading: light agent, deck-gorge-3/render/civ-light.hpp.
// peri::geo::groundLight can replace the inside later.
// bounced: light from walls around, times the matt colour. mirrored: lit walls seen in a smooth surface. room: suns that came in through a window.
inline thread_local int shadeHere=-1;                              // the rule of the place this thread draws right now, set together with `here`; -1: none yet
inline int shadeOf(const civcity::View& v){const char* q=civcity::setting(v,"PERI_CIV_SHADE");return q?std::atoi(q):0;}
inline int shadeRule(){static const int n=[]{const char* q=std::getenv("PERI_CIV_SHADE");return q?std::atoi(q):0;}();return shadeHere<0?n:shadeHere;}
inline thread_local int sheenNow=0;      // the rule of the place whose stone is lit at this moment
inline int sheenRule(){return sheenNow;}
inline Lit light(const foliage::Field& field,const civcity::Hits& h,V d,V up,V flat,V raw,F variance,F main,F second,F open,F mirror,V bounced,V mirrored,V room,V face,V toward,F upper=F(-1.f),F lower=F(-1.f),const peri::civ::LampLight* local=nullptr,F receiver=F(1),V ground=V(1.f)){
    // upper, lower: PERI_CIV_SHADE, visibility of sky and land; below 0: the joint opening for both
    // face: true normal of the hit, the one the open share belongs to; flat may be a rounded edge's own.
    const F t=take(h.t);const V albedo=take(h.colour);
    const V view=-d,n=norm(raw+view*hi(0.f,.001f-dot(raw,view)));
    const F metal=take(h.metal),rough=hi(.045f,lo(1.f,take(h.rough))),nv=hi(.02f,dot(n,view)),a2=lo(1.f,sq(sq(rough))+variance);
    const V f0=mix(V(.04f),albedo,metal),matt=albedo*(1.f-metal);
    const auto contributes=[](V q){return any(hi(absF(q.x),hi(absF(q.y),absF(q.z)))>0.f);};
    const V day=take(h.day);
    const bool window=contributes(day),diffuse=window||contributes(matt);
    V again(1.f);
    if(diffuse&&bounceLight::on()){      // what the walls around pass on among themselves. Their reflectance is read from the light that really comes from them, never from this surface: a pale bulb under a dark hood must not light itself
        const F shut=sat(1.f-open);const V got=foliage::positive(bounced+field.up*take(h.around)+field.down*ground*take(h.aroundLand)),fell=foliage::positive((field.primary?field.keyLight*.25f:V(0))+(field.warm?field.red*.25f:V(0))+field.up);
        const auto share=[&](F a,F b){return lo(.5f,a/hi(1.e-7f,b*hi(.05f,shut)));};
        if(any((shut>0.f)&(hi(got.x,hi(got.y,got.z))>0.f)))again=bounceLight::again(V(share(got.x,fell.x),share(got.y,fell.y),share(got.z,fell.z)),shut);
    }
    const auto fresnel=[&](F c){const F m=1.f-sat(c);return f0+(V(1.f)-f0)*(sq(sq(m))*m);};
    const auto skySheen=[&](F c){if(!(sheenRule()&1))return fresnel(c);const F m=1.f-sat(c),g=1.f-rough;return f0+(V(hi(g,f0.x),hi(g,f0.y),hi(g,f0.z))-f0)*(sq(sq(m))*m);};
    const auto dome=[&](V q){
        const F k=dot(q,up);const V low=mix(field.down,field.rim,sat(1.f+k)),top=mix(field.rim,field.up,sat(k));
        return foliage::positive(sel(k>0.f,top,low)+field.offAxis(q));
    };
    const V back=d-n*(2.f*dot(n,d));
    V soft(0),ambient(0);
    if(diffuse){
#ifdef CIV_SKYLIGHT
        soft=matt*peri::civ::skyLight(field,up,face,n,open,toward,take(h.around))+day*peri::civ::skyLight(field,up,face,n,open,toward,V(0));
#else
        if(shadeRule()){
            ambient=field.ambient(n);
            const V whole=ambient,most=field.down*(1.f-sat((1.f+dot(field.normal,n))*.5f)),land(lo(whole.x,most.x),lo(whole.y,most.y),lo(whole.z,most.z));
            soft=(matt+day)*((whole-land)*sel(upper<0.f,open,upper)+land*ground*sel(lower<0.f,open,lower));
            if(shadeRule()>1)soft=soft+matt*again*(field.up*take(h.around)+field.down*ground*take(h.aroundLand));
        }else{
            ambient=dome(n);
            soft=(matt+day)*ambient*open+matt*ambient*take(h.around);
        }
#endif
    }
    // An ordinary opaque surface has neither transmitted nor mirrored
    // wall light. Preserve the order of every nonzero term of the dome.
    const V around=take(h.mirrorAround),beyond=take(h.beyond);
    const V reflection=any(absF(mirror)>0.f)?dome(back)*mirror:V(0);
    const V walls=contributes(around)?dome(up)*around:V(0);
    const V cloth=contributes(beyond)?dome(-n)*beyond:V(0);
    // Diffuse transport from visible paving and neighbouring walls.
    // The local fields already carry site colour, both suns and sky.
    // Exchange their reflected power with the visible wall area in
    // linear units. Direct beams, mirrors and emission are unchanged.
    if(diffuse){
        const F downView=sat(.5f-.5f*dot(n,up));
        const F skySeen=sat(sel(upper<0.f,open,upper));
        const F landSeen=sat(sel(lower<0.f,open,lower));
        const F shelter=1.f-sat(open);
        const V paving=foliage::positive(field.down*ground);
        const V indirect=shadeRule()>1?field.up*take(h.around)+paving*take(h.aroundLand):V(0);
        const V receive=foliage::positive(indirect+bounced);
        const F exchange=downView*(.74f*landSeen+.43f*skySeen);
        const V wallReturn=receive*again*(.39f+.32f*shelter);
        // A street floor faces little of the ground hemisphere. It still
        // receives the returning upper lobe measured on its walls,
        // including a second diffuse exchange with the paving.
        const F floorArea=sat(dot(n,up));
        const V rear=foliage::positive((shadeRule()>1?field.up*take(h.around):V(0))+bounced);
        const V floorReturn=(rear+paving*(shelter*skySeen))*
            (floorArea*(.61f+.33f*shelter));
        soft=soft+matt*(wallReturn+paving*exchange+floorReturn);
    }
    const V sky=soft+(reflection+mirrored+walls)*skySheen(nv)*(1.f-.5f*rough)+cloth;
    const auto star=[&](V to,V beam,F seen){
        const F front=smooth(0.f,.02f,dot(flat,to)),c=sat(dot(n,to))*front;
        const V half=norm(to+view);const F nh=sat(dot(n,half)),q=nh*nh*(a2-1.f)+1.f,k=sq(rough+1.f)*.125f;
        const F lobe=a2/hi(1.e-7f,q*q)*.25f/((nv*(1.f-k)+k)*(c*(1.f-k)+k));
        return (matt+fresnel(dot(half,view))*lobe)*beam*(c*seen);
    };
    Lit out;out.main=field.primary&&any(absF(main)>0.f)?star(field.sun,field.keyLight,main):V(0);out.second=field.warm&&any(absF(second)>0.f)?star(field.amber,field.red,second):V(0);
    out.all=sky+out.main+out.second+matt*again*bounced+room+take(h.glow);
    {static const bool roomDay=[]{const char* e="1";return e&&*e=='1';}();if(roomDay&&window){      // light from sunlit streets and walls goes through the window too: the wall's own terms, for each shade rule
        V in=again*bounced;
#ifdef CIV_SKYLIGHT
        in=in+peri::civ::skyLight(field,up,face,n,open,toward,take(h.around))-peri::civ::skyLight(field,up,face,n,open,toward,V(0));
#else
        if(shadeRule()>1)in=in+again*(field.up*take(h.around)+field.down*ground*take(h.aroundLand));else if(!shadeRule())in=in+dome(n)*take(h.around);
#endif
        out.all=out.all+day*foliage::positive(in);}}
    // Only the visible upper dome can disappear behind a nearby
    // contact. Preserve lower return, electric light and reflection.
    out.diffuse=V(0);
    if(diffuse&&home()==0&&(geo::Garden::plantedLight()&1)){
        const F tilt=dot(n,field.normal);
        const V lowerReturn=field.down*(shadeRule()?1.f-sat((1.f+tilt)*.5f):sat(-tilt));
#ifdef CIV_SKYLIGHT
        ambient=shadeRule()?field.ambient(n):dome(n);
#endif
        const V top=foliage::positive(ambient-lowerReturn);
        const V openTop=matt*top*(shadeRule()?sel(upper<0.f,open,upper):open);
        out.diffuse=V(lo(soft.x,openTop.x),lo(soft.y,openTop.y),lo(soft.z,openTop.z));
    }
    // SNOW ON BUILT THINGS, Glacia: roughness above 1.25 marks it (elsewhere it never passes 1). The same powder formula as the engine's own ground (firn.hpp, glacial.hpp), or heaps turn red at dusk on snow that
    // is blue, and black at night. Measured 22 Dec 2026 on a white plate: ground per plate .70 .80 1.03 by day, 5.9 23 38 at dusk. Colour and gloss of the surface are not used; light from walls and lamps comes on top.
    if(home()==4){const auto snow=take(h.rough)>1.25f;if(any(snow)){
        const F term=smooth(-.21f,.164f,dot(up,field.sun)),wide=lo(1.f,open+(take(h.around[0])+take(h.around[1])+take(h.around[2]))*(1.f/3.f));
        V fill=dome(n)*open+dome(n)*take(h.around)+bounced;
        if(const bool night=NightLight::it().on();night||baseOn()){const F k=dot(n,up);const V b=night?nightBase*(nightfall::left(dot(up,field.sun))*nightShare(up,field.keyLight,dot(up,field.sun))):iceBase(dot(up,field.sun));const V low=b*iceGround,rim=(b+low)*.5f;fill=foliage::positive(fill-mix(mix(low,rim,sat(1.f+k)),mix(rim,b,sat(k)),sat(k*1.e6f))*(V(1.f)*open+take(h.around)));}      // powder() adds it itself: never twice
        const V powder=geo::skylight::energy(geo::firn::powder(dot(d,field.sun),nv,dot(n,field.sun),F(.5f),F(.33f),F(.3f),F(.58f),main*term*geo::shadeworld::watts(),term*wide,fill,F(.12f),F(.35f),F(0.f),geo::firn::airOf(take(h.height),dot(up,field.sun)),nightfall::left(dot(up,field.sun))));
        const V base=V(.0034f,.0062f,.0112f)*(nightfall::left(dot(up,field.sun))*(1.f-wide));                     // the formula's fixed base light belongs to open ground: under a sledge only the open share of it
        out.all=mix(out.all,foliage::positive(powder-base)+room+take(h.glow),sat((take(h.rough)-1.25f)*4.f));}}
    static const bool glassLamp=[]{const char* q="1";return q&&*q=='1';}();
    const V lampOn=glassLamp?albedo*(1.f-metal*sat((.3f-rough)*5.f)):albedo;      // a smooth mirror has no matt part: it shows the lamps by its mirror ray
    if(local){
        if(any(receiver>0.f))out.all=out.all+local->incident(d*t,n,view,rough,receiver,&face).front*lampOn;
    }else if(metropolis::lampReady()){const metropolis::ShipLight own_;const peri::civ::LampLight::Front only_(receiver);if(any(receiver>0.f)||!peri::civ::LampLight::Front::now)out.all=out.all+metropolis::lampLight(d*t,n,view,rough).front*lampOn;}
    return out;
}
#include "civ-settled.hpp"
#include "civ-bedlight.hpp"
// All lamps that are on, traced directly: rays to those worth over 8 % of a point's light, the rest without shadow. For test pictures; the stored light replaces it.
struct Lamps {
    peri::civ::LampLight light;const civcity::View* view=nullptr;std::shared_ptr<const civcity::View> keep;V shift=V(0);
    // ---- PERI_CIV_LAMPCELLS
    using Town=peri::civ::LampTown;using Cells=peri::civ::LampCells<Town::Lamp>;
    static bool wants(const civcity::View& v,const char* n){const char* q=civcity::setting(v,n);return q&&*q=='1';}
    static Town::Lamp lampFrom(const civcity::LampSpot& a){Town::Lamp l;l.at={a.at[0],a.at[1],a.at[2]};l.power={a.power[0],a.power[1],a.power[2]};l.size=a.size;l.aim={a.aim[0],a.aim[1],a.aim[2]};l.edge=a.edge;l.full=a.full;l.reach=a.reach;if(const double n=civcity::dusk::length(a);n>1.5){const float k=float(1/n);l.aim={l.aim.x*k,l.aim.y*k,l.aim.z*k};l.rank=float(n);}return l;}
    static Cells::Open wallsOf(const civcity::View& v){if(!civcity::opens(v))return nullptr;return [](const void* who,const double a[3],const double b[3]){return who?civcity::openTo(*static_cast<const civcity::View*>(who),a,b):1.f;};}
    // Which two functions fill a cell. Other choices are entered here.
    static Cells::Rules rulesOf(const civcity::View& v){Cells::Rules r;if(wants(v,"PERI_CIV_LAMPCHOOSE"))r.choose=Cells::Rules::byShare;r.quarters=wants(v,"PERI_CIV_LAMPREST");return r;}
    // From the town's list: lamps by the cell they hang in, looked up round the cell that is asked for, in the order of the list.
    static std::shared_ptr<Cells> cellsOf(const std::shared_ptr<Town>& list,const civcity::View& v){const Town& town=*list;
        struct Where {std::unordered_map<int64_t,std::vector<int>> by;float reach=0;};auto w=std::make_shared<Where>();for(int n=0;n<int(town.lamp.size());++n){const auto& l=town.lamp[size_t(n)];w->reach=std::max(w->reach,l.reach);w->by[Town::keyOf(int(std::floor(l.at.x/Town::cell)),int(std::floor(l.at.y/Town::cell)),int(std::floor(l.at.z/Town::cell)))].push_back(n);}
        const std::weak_ptr<const Town> it=list;      // the store hangs on this list, so it must not hold it; the thread that fills ahead may still have the store when the list has gone
        return Cells::make([w,it](const void*,const double lo[3],const double hi[3],std::vector<Town::Lamp>& out){const auto t=it.lock();if(!t)throw std::runtime_error("list of lamps has gone");
            const int far=int(std::ceil(w->reach/Town::cell)),c[3]={int(std::lround(lo[0]/Town::cell)),int(std::lround(lo[1]/Town::cell)),int(std::lround(lo[2]/Town::cell))};std::vector<int> n;
            for(int k=-far;k<=far;++k)for(int j=-far;j<=far;++j)for(int i=-far;i<=far;++i){const auto e=w->by.find(Town::keyOf(c[0]+i,c[1]+j,c[2]+k));if(e!=w->by.end())n.insert(n.end(),e->second.begin(),e->second.end());}
            std::sort(n.begin(),n.end());out.reserve(n.size());for(int e:n)out.push_back(t->lamp[size_t(e)]);},wallsOf(v),rulesOf(v));
    }
    // A list that differs from a kept one only behind its first lamps (a vehicle or boat with a lamp has moved): the sorting of those first lamps is kept and the rest added.
    // Up to three sortings per place, newest first. Under the one lock of lampsOf, as the kept lists. PERI_CIV_LAMPADD=0: every list from the beginning.
    template <class Each> static void sorted(Town& town,int place,Each each){
        if(town.visibleCells())return;
        using Lamp=Town::Lamp;static_assert(sizeof(Lamp)==64);const std::vector<Lamp>& all=town.lamp;const int n=int(all.size());      // the finished lamps are compared, all that the lists are made from: with PERI_CIV_LAMPSLIM=1 no raw list is kept
        static const bool on=[]{const char* q="1";return !q||*q!='0';}();if(!on){town.lists();return;}
        struct Base {std::vector<Lamp> first;Town::Sorting done;};static std::map<int,std::vector<std::shared_ptr<const Base>>> of;auto& base=ofPlace(of,place);
        const auto same=[&](const std::vector<Lamp>& q){size_t i=0;const size_t e=std::min(q.size(),size_t(n));while(i<e&&!std::memcmp(&q[i],&all[i],sizeof(Lamp)))++i;return i;};
        const auto enough=[&](size_t k){return k>=64&&k*4>=size_t(n)*3;};
        size_t mine=0;while(mine<base.size()&&!(same(base[mine]->first)==base[mine]->first.size()&&enough(base[mine]->first.size())))++mine;
        if(mine==base.size()){size_t k=0;each([&](const std::vector<Lamp>& q){k=std::max(k,same(q));});if(!enough(k)){town.lists();return;}
            auto b=std::make_shared<Base>();b->first.assign(all.begin(),all.begin()+std::ptrdiff_t(k));town.add(b->done,int(k));if(base.size()>=3)base.pop_back();base.insert(base.begin(),std::move(b));}
        else std::rotate(base.begin(),base.begin()+std::ptrdiff_t(mine),base.begin()+std::ptrdiff_t(mine)+1);
        Town::Sorting s=base[0]->done;town.add(s,n);town.finish(s);
    }
    // PERI_CIV_LAMPMOVE: the lists of all lamps in front of the first one that moves, made once for each state of the lamps (six per place, newest first, as warmLamps() makes them). Null: this place marks no lamp as moving.
    // The mark comes from the city (glowing() in civ-city.cpp): the length of the aim is 4.25 instead of 4, which means the same everywhere else. Moving lamps stand at the end of the list.
    // Under the one lock of lampsOf, as the kept lists; a finished one is only ever read.
    // The maps by place are shared by all towns; what they hold belongs to one town and is used under that town's gate (shelfOf). Only the look into the map is guarded here.
    template <class Map> static typename Map::mapped_type& ofPlace(Map& all,int place){static std::mutex door;std::lock_guard<std::mutex> hold(door);return all[place];}
    // One such list. Its lamps never change; the sorting is made once, by the first picture that needs it with the whole crew, or before that by the thread that works ahead. A picture never waits for the slow thread: that one drops its work and the picture makes the list.
    struct Fixed {
        const std::shared_ptr<Town> town=std::make_shared<Town>();std::mutex door;std::condition_variable told;enum {open,ahead,making,ready} state=open;std::atomic<bool> stop{false};
        bool same(const std::vector<Town::Lamp>& q)const{return q.size()==town->lamp.size()&&!std::memcmp(q.data(),town->lamp.data(),q.size()*sizeof(Town::Lamp));}
        void put(decltype(state) to){{std::lock_guard<std::mutex> hold(door);state=to;}told.notify_all();}
        void need(){
            {std::unique_lock<std::mutex> hold(door);while(state!=ready&&state!=open){if(state==ahead)stop=true;told.wait(hold);}if(state==ready)return;state=making;}
            try{town->lists();}catch(...){put(open);throw;}
            if(std::getenv("PERI_CIV_LAMPLIST"))std::fprintf(stderr,"LAMPS: %zu lamps sorted for good by a picture\n",town->lamp.size());
            put(ready);
        }
        // In pieces, so that a picture never waits long for it to let go. The same lists as from lists(): add() goes on exactly where it stopped.
        void before(const std::atomic<bool>& end){
            {std::lock_guard<std::mutex> hold(door);if(state!=open)return;state=ahead;}
            bool whole=true;try{
                if(town->localLists([&]{return stop||end;})){put(ready);return;}
                typename Town::Sorting s;const int n=int(town->lamp.size());for(int e=0;e<n;){if(stop||end){whole=false;break;}e=std::min(n,e+1024);town->add(s,e);}if(whole)town->finish(s);}catch(...){put(open);throw;}
            if(std::getenv("PERI_CIV_LAMPLIST"))std::fprintf(stderr,"LAMPS: %zu lamps %s\n",town->lamp.size(),whole?"sorted for good ahead":"left to the picture that needs them");
            put(whole?ready:open);
        }
    };
    using Kept=std::vector<std::shared_ptr<Fixed>>;static Kept& fixedKept(int place){static std::map<int,Kept>& of=*new std::map<int,Kept>;return ofPlace(of,place);}
    // door: only for looking and putting down. gate: what is kept of this town is looked through or changed; never held while a list of fixed lamps is being made.
    struct Held {std::array<double,13> key;std::weak_ptr<Lamps> lamps;};struct Making {std::array<double,13> key;std::shared_future<std::shared_ptr<Lamps>> done;};
    struct Shelf {std::mutex door,gate;std::vector<Held> held;std::vector<Making> making;std::pair<std::array<std::shared_ptr<Lamps>,4>,size_t> newest{};/* several cameras may be drawn at once */std::array<double,13> dark{{1e300}};};
    static Shelf& shelfOf(int place){static std::map<int,Shelf> all;return ofPlace(all,civcity::several()?place:0);}
    static size_t staying(const civcity::LampSpot* all,size_t n){size_t k=0;for(;k<n;++k){const double a=civcity::dusk::length(all[k]);if(a>4.125&&a<4.375)break;}return k;}      // lamps in front of the first one that moves
    // The hours a town knows beside those of the start. At the start only their lamps are noted, as the difference to a list that is kept anyway; the first picture of the town sends the thread off, which sorts them on idle time.
    // The thread asks the town nothing: preparing a view for another hour would change what the pictures of this moment are using.
    struct Ahead {
        struct Part {std::shared_ptr<Fixed> rest;std::vector<Town::Lamp> lamp;std::vector<int> at;size_t many=0;};      // the whole: many lamps, lamp[i] at place at[i], those of rest in between in their order
        std::mutex door;std::condition_variable told;std::map<int,std::vector<Part>> noted;std::deque<int> want;std::atomic<bool> end{false};std::thread run;
        static Ahead& get(){static Ahead& a=*new Ahead;return a;}
        void note(int place,const std::vector<Town::Lamp>& all){      // before the first picture, one thread
            const Kept& base=fixedKept(place);if(base.empty()||all.size()<64)return;for(const auto& f:base)if(f->same(all))return;
            Part p;p.many=all.size();for(const auto& f:base){const auto& q=f->town->lamp;if(q.size()>=all.size()||(p.rest&&q.size()<=p.rest->town->lamp.size()))continue;size_t at=0;for(size_t i=0;i<all.size()&&at<q.size();++i)at+=!std::memcmp(&all[i],&q[at],sizeof(Town::Lamp));if(at==q.size())p.rest=f;}
            const std::vector<Town::Lamp> none;const auto& q=p.rest?p.rest->town->lamp:none;p.lamp.reserve(all.size()-q.size());p.at.reserve(all.size()-q.size());size_t at=0;for(size_t i=0;i<all.size();++i)if(at<q.size()&&!std::memcmp(&all[i],&q[at],sizeof(Town::Lamp)))++at;else{p.lamp.push_back(all[i]);p.at.push_back(int(i));}
            std::lock_guard<std::mutex> hold(door);auto& to=noted[place];for(const Part& o:to)if(o.many==p.many&&o.rest==p.rest&&o.at==p.at)return;to.push_back(std::move(p));
        }
        void seen(int place){std::lock_guard<std::mutex> hold(door);if(end||noted.find(place)==noted.end()||std::find(want.begin(),want.end(),place)!=want.end())return;want.push_back(place);
            if(!run.joinable())try{run=std::thread([this]{work();});}catch(const std::system_error&){noted.clear();want.clear();return;}      // no thread to be had: every list when it is needed
            told.notify_one();}
        // The whole list again, put with the town's kept ones. Null: there is no room for another.
        static std::shared_ptr<Fixed> whole(int place,const Part& p){
            auto f=std::make_shared<Fixed>();{std::vector<Town::Lamp>& to=f->town->lamp;to.reserve(p.many);size_t a=0,b=0;for(size_t i=0;i<p.many;++i)to.push_back(a<p.at.size()&&size_t(p.at[a])==i?p.lamp[a++]:p.rest->town->lamp[b++]);}
            std::lock_guard<std::mutex> hold(shelfOf(place).gate);Kept& base=fixedKept(place);for(const auto& o:base)if(o->same(f->town->lamp))return o;if(base.size()>=6)return nullptr;base.push_back(f);return f;
        }
        // At the start: the other hours of a town with few lamps are sorted now. 64 bytes a lamp and hour, and the lists of its cells: 3 MB and those lists for the most lamps taken here.
        // A larger town keeps the way above: the thread makes its other hours from its first picture on.
        static constexpr size_t few=50000;
        void now(int place){
            std::vector<Part> mine;{std::lock_guard<std::mutex> hold(door);const auto i=noted.find(place);if(i==noted.end())return;for(const Part& p:i->second)if(p.many>few)return;mine=std::move(i->second);noted.erase(i);}
            for(const Part& p:mine)if(const auto f=whole(place,p))f->need();
        }
        void work(){
            sched_param low{};if(sched_setscheduler(0,SCHED_IDLE,&low))setpriority(PRIO_PROCESS,id_t(syscall(SYS_gettid)),19);
            while(true){std::vector<Part> now;int place;{std::unique_lock<std::mutex> hold(door);told.wait(hold,[&]{return end||!want.empty();});if(end)return;place=want.front();want.pop_front();const auto i=noted.find(place);if(i==noted.end())continue;now=std::move(i->second);noted.erase(i);}
                for(Part& p:now)try{if(end)return;const auto f=whole(place,p);if(!f)continue;
                    f->before(end);p=Part{};}catch(const std::exception& e){std::fprintf(stderr,"PERI_CIV: a list of lamps ahead of its hour was not made: %s\n",e.what());}}
        }
        static void shutdown(){Ahead& a=get();{std::lock_guard<std::mutex> hold(a.door);a.end=true;}a.told.notify_all();if(a.run.joinable())a.run.join();}
    };
    // gate: this town's, held by the caller; let go while the list is made or waited for.
    template <class From> static std::shared_ptr<const Town> fixedOf(const civcity::LampSpot* all,int n,int place,From from,std::unique_lock<std::mutex>* gate){
        Kept& base=fixedKept(place);const size_t n_=size_t(n);std::shared_ptr<Fixed> found;
        const size_t k=staying(all,n_);
        if(k==n_&&base.empty())return nullptr;                   // nothing has moved here yet: the old way
        for(size_t m=0;m<base.size()&&!found;++m){const auto& f=base[m]->town->lamp;if(f.size()!=k)continue;size_t i=0;for(;i<k;++i){const auto l=from(all[i]);if(std::memcmp(&l,&f[i],sizeof l))break;}
            if(i==k){std::rotate(base.begin(),base.begin()+std::ptrdiff_t(m),base.begin()+std::ptrdiff_t(m)+1);found=base[0];}}
        if(!found){if(k<64)return nullptr;found=std::make_shared<Fixed>();found->town->lamp.reserve(k);for(size_t i=0;i<k;++i)found->town->lamp.push_back(from(all[i]));if(base.size()>=6)base.pop_back();base.insert(base.begin(),found);}
        struct Open {std::unique_lock<std::mutex>* g;explicit Open(std::unique_lock<std::mutex>* q):g(q){if(g)g->unlock();}~Open(){if(g)g->lock();}};{const Open now(gate);found->need();}return found->town;
    }
    bool dayTime=false,searched=false;
    // Once the view is held: this picture's own cells.
    void open(const std::shared_ptr<const civcity::View>& v){
        std::shared_ptr<Cells> s=light.town?light.town->store:nullptr;
        if(searched){auto& kept=civcity::keptFor(*v,dayTime);if(!kept){const bool day=dayTime;kept=Cells::make([day](const void* who,const double lo[3],const double hi[3],std::vector<Town::Lamp>& out){std::vector<civcity::LampSpot> a;civcity::lampsIn(*static_cast<const civcity::View*>(who),lo,hi,day,a);out.reserve(a.size());for(const auto& q:a)out.push_back(lampFrom(q));},wallsOf(*v),rulesOf(*v));}s=std::static_pointer_cast<Cells>(kept);}
        if(s){light.cells=std::make_shared<Cells::Picture>(s,v);static const bool tell=std::getenv("PERI_CIV_LAMPLIST")!=nullptr;if(tell)s->tell(civcity::nameOf(*v));}
    }
    static bool openBetween(const civcity::View& v,const double a[3],const double b[3]){civcity::Probe q{};alignas(64) float use[civcity::most]{},r[civcity::most]{};double w[3],l=0;for(int k=0;k<3;++k)w[k]=b[k]-a[k],l+=w[k]*w[k];l=std::sqrt(l);if(!(l>.002))return true;for(int k=0;k<3;++k)q.o[k][0]=a[k],q.d[k][0]=float(w[k]/l);q.far[0]=float(l);use[0]=-2;civcity::lampShade(v,q,.025f,1,use,-1,r);return r[0]<.5f;}
    static std::shared_ptr<const peri::civ::LampTable> tableOf(const civcity::View& v){      // each town's file under its own lock: nobody waits for another town's
        const char* file=civcity::setting(v,"PERI_CIV_LAMPTABLE");if(!file||!*file||!std::strcmp(file,"0"))return nullptr;struct Slot {std::mutex door;bool looked=false;std::shared_ptr<const peri::civ::LampTable> it;};static std::map<int,Slot> kept;Slot& mine=ofPlace(kept,civcity::numberOf(v));std::lock_guard<std::mutex> hold(mine.door);if(mine.looked)return mine.it;
        mine.looked=true;auto& to=mine.it;civcity::Probe q{};alignas(64) float use[civcity::most]{},r[civcity::most]{};use[0]=-9;q.far[0]=1;q.d[1][0]=1;civcity::lampShade(v,q,.025f,1,use,-1,r);std::string why;
        if(r[0]!=.625f)why="its program is too old for lamp tables";else to=peri::civ::LampTable::load(file,[&](const double a[3],const double b[3]){return openBetween(v,a,b);},why);
        if(to)std::fprintf(stderr,"LAMPTABLE %s: %d lamps, side %d, %.1f MB\n",civcity::nameOf(v),to->count,to->N,double(to->bytes)/1e6);else std::fprintf(stderr,"PERI_CIV FAULT: LAMPTABLE %s: NOT USED, %s: all rays as before\n",civcity::nameOf(v),why.c_str());return to;
    }
    bool set(const civcity::View& v,std::unique_lock<std::mutex>* gate=nullptr){      // gate: this town's, if other threads may ask for its lamps now
        const bool cells=wants(v,"PERI_CIV_LAMPCELLS");searched=cells&&civcity::searches(v);if(searched){const civcity::Chart c_=civcity::chart(v);const auto& up=c_.up;const auto& s_=civcity::dusk::suns();const auto high=[&](int a){return double(s_.v[a])*up[0]+double(s_.v[a+1])*up[1]+double(s_.v[a+2])*up[2];};dayTime=!civcity::dusk::dark(high(0),high(3),s_.share);}
        const civcity::LampSpot* all=nullptr;const int n=searched?-1:civcity::lamps(v,all);/* -1: no list at all, the city is asked cell by cell */if(!n)return false;view=&v;
        static const bool keepList=[]{const char* q="1";return q&&*q=='1';}(),tellTime=std::getenv("PERI_CIV_CHECK")!=nullptr;
        struct Sorted {std::vector<civcity::LampSpot> last;std::shared_ptr<const peri::civ::LampTown> kept;};static std::map<int,std::array<Sorted,6>> of;      // under this town's gate; the last six lists per place, newest first: day, evening and night, each with and without the street lamps
        std::array<Sorted,6>& kept=ofPlace(of,civcity::numberOf(v));
        const auto since=std::chrono::steady_clock::now();const bool slim_=peri::civ::LampTown::slim();const auto lampOf_=[](const civcity::LampSpot& q_){peri::civ::LampTown::Lamp l;l.at={q_.at[0],q_.at[1],q_.at[2]};l.power={q_.power[0],q_.power[1],q_.power[2]};l.size=q_.size;l.aim={q_.aim[0],q_.aim[1],q_.aim[2]};l.edge=q_.edge;l.full=q_.full;l.reach=q_.reach;if(const double a=civcity::dusk::length(q_);a>1.5){const float k=float(1/a);l.aim={l.aim.x*k,l.aim.y*k,l.aim.z*k};l.rank=float(a);}return l;};
        // PERI_CIV_LAMPSLIM=1: no second copy of the raw list only for comparing. The new list goes through the same conversion and is compared with the finished lamps bit by bit: all that the lists are made from.
        static_assert(sizeof(peri::civ::LampTown::Lamp)==64);
        const std::shared_ptr<const Town> fixed_=Town::moves()&&keepList&&slim_&&!cells&&n>0?fixedOf(all,n,civcity::numberOf(v),lampOf_,gate):nullptr;const int from_=fixed_?int(fixed_->lamp.size()):0;
        const auto fits=[&](const Sorted& q){if(!keepList||!q.kept)return false;if(q.kept->base||fixed_){if(q.kept->base!=fixed_||q.kept->count()!=size_t(n))return false;for(int i=from_;i<n;++i){const auto l=lampOf_(all[i]);if(std::memcmp(&l,&q.kept->lamp[size_t(i-from_)],sizeof l))return false;}return true;}if(!slim_)return q.last.size()==size_t(n)&&!std::memcmp(q.last.data(),all,sizeof(civcity::LampSpot)*size_t(n));if(q.kept->lamp.size()!=size_t(n))return false;for(int i=0;i<n;++i){const auto l=lampOf_(all[i]);if(std::memcmp(&l,&q.kept->lamp[size_t(i)],sizeof l))return false;}return true;};size_t mine=0;while(mine<kept.size()&&!fits(kept[mine]))++mine;const bool same=mine<kept.size();if(same&&mine)std::rotate(kept.begin(),kept.begin()+std::ptrdiff_t(mine),kept.begin()+std::ptrdiff_t(mine)+1);
        std::shared_ptr<peri::civ::LampTown> town;if(!same){town=std::make_shared<peri::civ::LampTown>();if(slim_&&n>0)town->lamp.reserve(size_t(n-from_));for(int i=from_;i<n;++i)town->lamp.push_back(lampOf_(all[i]));}
        const civcity::Chart c=civcity::chart(v);light.x={c.east[0],c.east[1],c.east[2]};light.y={c.up[0],c.up[1],c.up[2]};light.z={c.north[0],c.north[1],c.north[2]};light.eye={float(c.eye[0]),float(c.eye[1]),float(c.eye[2])};light.now=civcity::dusk::above(c.up);
        {static const bool own_=[]{const char* q="1";return q&&std::atoi(q)!=0;}();const auto& s_=civcity::dusk::suns();const double up_[3]={double(c.up[0]),double(c.up[1]),double(c.up[2])},sun_[3]={double(s_.v[0]),double(s_.v[1]),double(s_.v[2])};light.now.hour=peri::civ::localHour(up_,sun_,civcity::bodyOf(v),own_);}      // for the lamps that go out in the night
        {if(const char* w=civcity::setting(v,"PERI_CIV_LAMPSHARE"))light.share=float(std::atof(w));if(const char* w=civcity::setting(v,"PERI_CIV_LAMPFADE"))light.fade=float(std::atof(w));const char* q=civcity::setting(v,"PERI_CIV_LAMPSOFT");light.softOwn=q?float(std::atof(q)):0.f;q=civcity::setting(v,"PERI_CIV_LAMPEDGE");light.edgeOwn=q?std::atoi(q):0;q=civcity::setting(v,"PERI_CIV_LAMPWEAK");light.weakOwn=q?std::atoi(q):-1;q=civcity::setting(v,"PERI_CIV_LAMPLEAK");light.leakOwn=q?float(std::atof(q)):-1.f;q="1";light.fullOwn=q?float(std::atof(q)):-1.f;}light.scene=view;light.table=tableOf(v);if(searched){static const auto none=std::make_shared<const Town>();light.town=none;}else if(same)light.town=kept[0].kept;else{if(std::getenv("PERI_CIV_LAMPLIST"))for(const Sorted& q:kept)if(q.kept){size_t other=0;for(size_t i=0;i<std::min(q.last.size(),size_t(n));++i)other+=std::memcmp(&q.last[i],all+i,sizeof(civcity::LampSpot))!=0;std::fprintf(stderr,"LAMPS: new list of %d for place %d, a kept one has %zu, %zu differ\n",n,civcity::numberOf(v),q.last.size(),other);}if(cells)town->store=cellsOf(town,v);else if(fixed_)town->over(fixed_);else if(keepList)sorted(*town,civcity::numberOf(v),[&](auto use){for(const Sorted& q:kept)if(q.kept)use(q.kept->lamp);});else town->lists();light.town=std::move(town);if(keepList){std::rotate(kept.begin(),kept.end()-1,kept.end());if(!slim_)kept[0].last.assign(all,all+n);kept[0].kept=light.town;}}
        if(tellTime)std::fprintf(stderr,"PERI_CIV: list of lamps %s in %.3f s\n",same?"kept, compared":"sorted",std::chrono::duration<double>(std::chrono::steady_clock::now()-since).count());
        light.blocked=[](const void* s,V from,V to,F far,F live){
            civcity::Probe q;alignas(64) float a[3][civcity::most],use[civcity::most];give(a[0],from.x);give(a[1],from.y);give(a[2],from.z);give(q.d[0],to.x);give(q.d[1],to.y);give(q.d[2],to.z);give(q.far,far);give(use,live);
            for(int i=0;i<lanes;++i){for(int k=0;k<3;++k)q.o[k][i]=a[k][i];if(!(use[i]>0))q.far[i]=0;}
            if(peri::civ::LampLight::movers)for(int i=0;i<lanes;++i)use[i]=-use[i];
            alignas(64) float r[civcity::most]{};civcity::lampShade(*static_cast<const civcity::View*>(s),q,.025f,lanes,use,peri::civ::LampLight::asked,r);return take(r);      // a lamp is a ball of 5 cm, not a point
        };
        return true;
    }
};
// Each town's first list with lamps and that of the day are made here, before the first picture. The lamps of its other hours are only noted;
// their lists are made after the town's first picture, on idle time (Lamps::Ahead). A picture that needs one earlier makes it itself.
// Answers with a view of every place by day, for what else is made before the first picture (town-tables.hpp).
IN_CITYLIGHT std::vector<std::shared_ptr<const civcity::View>> warmLamps()
#ifdef PART_CITYLIGHT
{
    static std::mutex one;std::lock_guard<std::mutex> hold(one);std::vector<std::shared_ptr<const civcity::View>> places;int body=0;double m[3],half=0;const char* own_="1";const bool own=own_&&std::atoi(own_)!=0;      // axis as in civ-turn.hpp
    for(int k=0;civcity::placeAt(k,body,m,half);++k){const peri::civ::Axis axis_=peri::civ::turnAxis(body,own);const double* axis=axis_.q;
        const auto unit=[](std::array<double,3> q){const double l=std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]);for(double& e:q)e/=l;return q;};const auto cross=[](const std::array<double,3>& p,const std::array<double,3>& q){return std::array<double,3>{p[1]*q[2]-p[2]*q[1],p[2]*q[0]-p[0]*q[2],p[0]*q[1]-p[1]*q[0]};};
        const std::array<double,3> u=unit({m[0],m[1],m[2]}),pole=unit({axis[0],axis[1],axis[2]});const double h=u[0]*pole[0]+u[1]*pole[1]+u[2]*pole[2];const auto noon=unit({u[0]-pole[0]*h,u[1]-pole[1]*h,u[2]-pole[2]*h}),side=cross(pole,noon),east=unit(cross(pole,u));const auto right=cross(east,u);
        Camera q{};q.w=64;q.h=32;q.time=20297;q.tanHalf=.55f;q.nearBody=body;for(int i=0;i<3;++i)q.nearEye[i]=(m[i]+u[i]*300)*1e-6;
        q.up={float(u[0]),float(u[1]),float(u[2])};q.forward={float(east[0]),float(east[1]),float(east[2])};q.right={float(-right[0]),float(-right[1]),float(-right[2])};
        bool loaded=false;const auto see=[&](double hour,bool street){const double turn=(12-hour)*3.14159265358979323846/12;float a[3],b[3];for(int i=0;i<3;++i){a[i]=float(noon[i]*std::cos(turn)+side[i]*std::sin(turn));b[i]=street?a[i]:float(u[i]);}return civcity::prepare(q,a,b,.0046f,.0046f);};
        for(const auto& w:{std::pair<double,bool>{2.5,true},{2.5,false},{21,false},{18.7,true},{21,true},{12.5,false}}){      // hour; street lamps on: then the second sun is down too
            if(loaded && w.first!=12.5)continue;
            if(const auto v=see(w.first,w.second)){Lamps t;loaded=t.set(*v)||loaded;if(w.first==12.5)places.push_back(v);}
        }
        if(loaded&&Lamps::Town::moves()&&Lamps::Town::slim()){
            for(const auto& w:{std::pair<double,bool>{21,true},{21,false},{2.5,false}})if(const auto v=see(w.first,w.second);v&&!Lamps::wants(*v,"PERI_CIV_LAMPCELLS")){const civcity::LampSpot* all=nullptr;const int n=civcity::lamps(*v,all);if(n<=0)continue;
                std::vector<Lamps::Town::Lamp> stay;const size_t many=Lamps::staying(all,size_t(n));stay.reserve(many);for(size_t i=0;i<many;++i)stay.push_back(Lamps::lampFrom(all[i]));Lamps::Ahead::get().note(civcity::numberOf(*v),stay);}
            see(12.5,false);                                         // the town is left as it was: in the state of the day
        }
    }
    return places;
}
#else
;
#endif
// PERI_CIV_PLATES=FILE: Codex's check. White matt plates up, down and to four sides, by light() above. Numbers must repeat field.ambient(n).
inline void writePlates(const foliage::Field& field,V up){
    static const char* name=std::getenv("PERI_CIV_PLATES");if(!name)return;static std::mutex one;static bool made=false;std::lock_guard<std::mutex> hold(one);if(made)return;made=true;
    std::FILE* to=std::fopen(name,"w");if(!to)return;
    civcity::Hits h;std::memset(&h,0,sizeof h);for(int i=0;i<civcity::most;++i){h.t[i]=100;h.rough[i]=1;for(int c=0;c<3;++c)h.colour[c][i]=1;}
    const V x=norm(cross(up,V(.123f,.871f,.476f))),y=cross(up,x),all[6]={up,-up,x,-x,y,-y};const char* names[6]={"up","down","side1","side2","side3","side4"};
    const auto put=[&](const char* what,V q){std::fprintf(to," %s %.6f %.6f %.6f",what,q.x.v[0],q.y.v[0],q.z.v[0]);};
    for(int k=0;k<6;++k){
        const V n=all[k];const auto plate=[&](float first,float second,float sky,float land){return light(field,h,-n,up,n,n,F(0),F(first),F(second),F(1),F(0),V(0),V(0),V(0),n,n*.6666667f,F(sky),F(land));};
        const Lit bare=plate(0,0,1,1),both=plate(1,1,1,1),noMain=plate(0,1,1,1),noLand=plate(0,0,1,0),noSky=plate(0,0,0,1);
        std::fprintf(to,"%s",names[k]);put("ambient",field.ambient(n));put("plate",bare.all);put("suns",both.all);put("direct1",both.main);put("direct2",both.second);put("nomain",noMain.all);put("noland",noLand.all);put("nosky",noSky.all);std::fputc('\n',to);
    }
    put("field.up",field.up);put("field.down",field.down);put("field.rim",field.rim);std::fputc('\n',to);std::fclose(to);
}
// PERI_CIV_DOME=FILE: the engine's own sky at the first built point of each picture, nothing scaled. For the light agent's conversion.
inline void writeDome(const geo::Frame& f,const foliage::Field& field,F height,float seconds){
    static const char* name=std::getenv("PERI_CIV_DOME");if(!name)return;
    static std::mutex one;static std::vector<float> done;std::lock_guard<std::mutex> hold(one);
    for(float q:done)if(q==seconds)return;done.push_back(seconds);
    using namespace geo::skylight;const auto dome=Dome::forGround(f,seconds);std::FILE* to=std::fopen(name,"a");if(!to)return;
    const float h=height.v[0];std::fprintf(to,"seconds %.9g\nheight %.9g\n",seconds,h);
    const auto put=[&](const char* what,int k,Vec v){std::fprintf(to,"%s %d %.9g %.9g %.9g\n",what,k,v.x,v.y,v.z);};
    if(dome){
        const float low=std::min(1.f,std::max(0.f,(8050.f-h)/2650.f)),high=std::min(1.f,std::max(0.f,(h-8050.f)/3050.f));
        const auto blend=[&](Vec c,Vec l,Vec u){return Vec{c.x+(l.x-c.x)*low+(u.x-c.x)*high,c.y+(l.y-c.y)*low+(u.y-c.y)*high,c.z+(l.z-c.z)*low+(u.z-c.z)*high};};
        put("east",0,dome->east);put("north",0,dome->north);put("zenith",0,dome->zenith);std::fprintf(to,"weights low(5400) %.9g high(11100) %.9g\n",low,high);
        for(int k=0;k<16;++k)put("color",k,blend(dome->color[k],dome->low.color[k],dome->high.color[k]));
        for(int k=0;k<9;++k)put("diffuse",k,blend(dome->diffuse[k],dome->low.diffuse[k],dome->high.diffuse[k]));
        const Weather sky=medium(0,point(dome->zenith),h,seconds);const float up[9]={2,5,10,20,30,45,60,75,90};
        for(float e:up)for(int j=0;j<16;j+=int(sizeof(F)/4)){
            alignas(64) float x[16],y[16],z[16],c[3][16];
            for(int i=0;i<int(sizeof(F)/4);++i){const double a=(j+i)*6.283185307179586/16,b=e*.017453292519943295;const D d=point(dome->east)*(std::cos(a)*std::cos(b))+point(dome->north)*(std::sin(a)*std::cos(b))+point(dome->zenith)*std::sin(b);x[i]=float(d.x);y[i]=float(d.y);z[i]=float(d.z);}
            const V l=energy(trace(sky,V(packet(x),packet(y),packet(z))));extract(c[0],l.x);extract(c[1],l.y);extract(c[2],l.z);
            for(int i=0;i<int(sizeof(F)/4);++i)std::fprintf(to,"trace %g %g  %.9g %.9g %.9g  %.9g %.9g %.9g\n",e,(j+i)*22.5,x[i],y[i],z[i],c[0][i],c[1][i],c[2][i]);
        }
    }else std::fprintf(to,"no dome here\n");
    const auto lane=[](V v){return Vec{v.x.v[0],v.y.v[0],v.z.v[0]};};
    put("field.up",0,lane(field.up));put("field.rim",0,lane(field.rim));put("field.down",0,lane(field.down));for(int k=0;k<3;++k)put("field.first",k,lane(field.first[k]));
    std::fclose(to);
}
struct HallEye {float day=1.f,eye=1.f,shown=0.f,most=0.f,hot=0.f;};
inline void hallLight(foliage::Field& q,float k){if(k==1.f)return;q.keyLight=q.keyLight*k;q.red=q.red*k;q.up=q.up*k;q.down=q.down*k;q.rim=q.rim*k;q.fill=foliage::display(foliage::positive(q.up));q.sunRGB=foliage::display(foliage::positive(q.keyLight));if(k<=0.f)q.primary=q.warm=false;}
struct City {
    HallEye hall;      // scale of sun and sky light for an eye in a closed hall, see hallScale()
    bedsoil::Eye rooted;
    std::shared_ptr<const civcity::View> view;const pelagic::Eclipse* eclipse=nullptr;float seconds=0;int body=0,shade=0;
    explicit operator bool()const{return bool(view);}
    std::shared_ptr<Lamps> lamps;std::shared_ptr<const void> whole;      // whole: what remote() prepared once for all strips of this picture
    // PERI_CIV_SEVERAL: the other places of this picture. Their walls ask only their own lamps; land and plants ask all of them.
    std::vector<City> others;
    std::vector<int> averaged;      // places integrated over a detector footprint; their shade, light, air and thin layers stay here
    bool given(const City& q)const{if(averaged.empty()||!q.view)return false;const int n=civcity::numberOf(*q.view);for(int k:averaged)if(k==n)return true;return false;}
    void alone(std::optional<metropolis::LampScope>& scope)const{if(lamps)scope.emplace(lamps.get(),[](const void* o,V p,V n,V view,F rough){return static_cast<const Lamps*>(o)->light.incident(p,n,view,rough);},body);else scope.emplace();}
    template<class Do> void each(const Do& make)const{{std::optional<metropolis::LampScope> own;alone(own);make(*this,true);}for(const City& q:others){std::optional<metropolis::LampScope> own;q.alone(own);make(q,false);}here=body;vesperDome=skyOwn;}
    // Another world with towns of light: its towns, seen by a camera in its frame; `turn`: how our rays read there.
    struct Abroad {int body=0;bool turned=false;Vec x,y,z;std::shared_ptr<const Weather> air;std::vector<std::shared_ptr<const civcity::View>> away;std::vector<std::array<float,4>> cones;std::vector<float> least;};std::vector<Abroad> abroad;std::shared_ptr<const Weather> ourAir;
    IN_NEWCITY void overseas(int id,const Camera& q,const Camera& c,bool turned,Vec x,Vec y,Vec z)
#ifdef PART_NEWCITY
    {      // call it with the astronomy of world `id` in force
        alignas(64) float a[3][civcity::most],b[3][civcity::most];const V k=key(),s=sunlight();give(a[0],k.x);give(a[1],k.y);give(a[2],k.z);give(b[0],s.x);give(b[1],s.y);give(b[2],s.z);const float m[3]={a[0][0],a[1][0],a[2][0]},w[3]={b[0][0],b[1][0],b[2][0]};
        Abroad t;t.body=id;t.turned=turned;t.x=x;t.y=y;t.z=z;t.away=civcity::lightsFrom(q,m,w,geo::shadeworld::sourceRadius(0),geo::shadeworld::sourceRadius(1));if(t.away.empty())return;t.air=mediumOf(q,id);
        for(const auto& v:t.away){float e[4];civcity::coneOf(q,*v,e);t.cones.push_back({e[0],e[1],e[2],e[3]});t.least.push_back(.5f*civcity::metresTo(q,*v)*1e-6f);}
        if(!ourAir&&c.nearBody>=0&&c.nearBody<=4)ourAir=mediumOf(c,c.nearBody);abroad.push_back(std::move(t));
    }
#else
    ;
#endif
    // given: worlds whose towns are in the pixel already; only: this world alone, its air comes later; ours: put our own air in front.
    void beyond(V d,F width,V& color,F depth,unsigned given=0,int only=-1,bool ours=true)const{
        static const std::shared_ptr<const Weather> later;
        const int was=here;for(const Abroad& t:abroad){if((given>>t.body&1)||(only>=0&&t.body!=only))continue;const V e=t.turned?V(t.x)*d.x+V(t.y)*d.y+V(t.z)*d.z:d;
            for(size_t i=0;i<t.away.size();++i){const auto& q=t.cones[i];if(q[3]>-1.5f&&!any(e.x*q[0]+e.y*q[1]+e.z*q[2]>q[3]))continue;const auto open=depth>t.least[i];if(!any(open))continue;
                here=t.body;V black(0.f);points(*t.away[i],only>=0?later:t.air,e,width,black,depth,depth,0,true,true);V more=black*black;if(!any((more.x+more.y+more.z)>0.f))continue;
                if(ourAir&&ours){V white(1.f),none(0.f);ourAir->apply(d,F(1.f),width,white,0.f,nullptr,nullptr,0,0,1.f);ourAir->apply(d,F(1.f),width,none,0.f,nullptr,nullptr,0,0,1.f);const V left=white*white-none*none;more=V(more.x*sat(left.x),more.y*sat(left.y),more.z*sat(left.z));}
                color=sel(open&((more.x+more.y+more.z)>0.f),foliage::display(color*color+more),color);}}
        here=was;
    }
    bool dots=false;std::shared_ptr<const Weather> clearAir;std::vector<std::shared_ptr<const civcity::View>> away;std::vector<std::array<float,4>> cones;float eyeAt[3]{};      // cones: which pixels a far town can touch
    // aa4e9a1c895aca90e: things at Aurelia (in its clouds, its rings, its orbit). Light from the engine's own radiance there:
    // both suns through the recorded cloud, glow of the deck below, neighbouring planets. Null everywhere else, and always null unless PERI_CIV_GAS=1.
    std::shared_ptr<const radiometry::Context> gas;
    // PERI_CIV_ROUGHSHEEN, asked once for each place
    int sheenHere()const{if(!view)return 0;static std::array<std::atomic<int>,64> kept{};const int k=civcity::numberOf(*view)&63;int v=kept[size_t(k)].load(std::memory_order_relaxed);
        if(!v){const char* q="1";v=1+(q?std::atoi(q)&1:0);kept[size_t(k)].store(v,std::memory_order_relaxed);}return v-1;}
    template<class... A> Lit light(const foliage::Field& f,const A&... a)const{struct Hold {int was=sheenNow;~Hold(){sheenNow=was;}} hold;sheenNow=sheenHere();return ::peri::civcitydraw::light(f,a...);}
    void overGas(const Camera& c){if(!view)return;const char* q_="1";if(q_&&*q_=='1'&&home()==1&&c.nearBody==1){auto q=std::make_shared<radiometry::Context>();q->prepare(c,1);gas=std::move(q);const char* deck_=civcity::setting(*view,"PERI_CIV_GASDECK");if(deck_&&*deck_=='1')deckLight();}}
    // The planet's light at the eye, as mean over its visible disc: on a face that looks down, and on an upright one (mean over all ways it may turn). part: 0 in the clouds, 1 from 3 % of the radius above them.
    struct Deck {float part=0,down[3]{},rim[3]{};};std::shared_ptr<const Deck> deck;
    void deckLight(){
        deck=nullptr;const V p=gas->fromEye(V(0));const double x=p.x.v[0],y=p.y.v[0],z=p.z.v[0],r=std::sqrt(x*x+y*y+z*z),R=double(F(world[1].radius).v[0]);if(!(r>R*1.005))return;
        const double u[3]={x/r,y/r,z/r},k=std::min(1.,(r/R-1.005)/.025);double a[3]={u[1]*.31-u[2]*.12,u[2]*.94-u[0]*.31,u[0]*.12-u[1]*.94};{const double l=std::sqrt(a[0]*a[0]+a[1]*a[1]+a[2]*a[2]);for(double& q:a)q/=l;}const double b[3]={u[1]*a[2]-u[2]*a[1],u[2]*a[0]-u[0]*a[2],u[0]*a[1]-u[1]*a[0]};
        constexpr int many=256;const double scale=R/r,low=std::sqrt(1-scale*scale),each=2*(1-low)/many;double down[3]{},rim[3]{};       // each: a direction's share of the sky, over pi
        for(int first=0;first<many;first+=lanes){V n(0);double c[lanes],s[lanes];
            for(int i=0;i<lanes;++i){const double h=1-(1-low)*(first+i+.5)/many,q=std::sqrt(1-h*h),f=2.399963229728653*(first+i),t=r*h-std::sqrt(std::max(0.,R*R-r*r*q*q));c[i]=h;s[i]=q;const double g[3]={-u[0]*h+(a[0]*std::cos(f)+b[0]*std::sin(f))*q,-u[1]*h+(a[1]*std::cos(f)+b[1]*std::sin(f))*q,-u[2]*h+(a[2]*std::cos(f)+b[2]*std::sin(f))*q};n.x.v[i]=float((x+g[0]*t)/R);n.y.v[i]=float((y+g[1]*t)/R);n.z.v[i]=float((z+g[2]*t)/R);}
            n=norm(n);const V l=gas->radiance(n*F(float(r)),-n,-n,F(.7f),false).diffuse;const auto add=[&](const F& e,int j){for(int i=0;i<lanes;++i){const double v=std::max(0.,double(e.v[i]))/(scale*scale)*each;down[j]+=v*c[i];rim[j]+=v*s[i]/M_PI;}};add(l.x,0);add(l.y,1);add(l.z,2);}
        auto q=std::make_shared<Deck>();q->part=float(k*k*(3-2*k));for(int j=0;j<3;++j){q->down[j]=float(down[j]);q->rim[j]=float(rim[j]);}
        if(const char* say=civcity::setting(*view,"PERI_CIV_CHECK");say&&*say=='1'){const V o=gas->radiance(p,-norm(p),-norm(p),F(.7f),false).diffuse;std::fprintf(stderr,"PERI_CIV_GASDECK: radius %.4f of %.4f, straight below %.4f %.4f %.4f, over the disc down %.4f %.4f %.4f level %.4f %.4f %.4f\n",r,R,o.x.v[0],o.y.v[0],o.z.v[0],down[0],down[1],down[2],rim[0],rim[1],rim[2]);}
        deck=std::move(q);
    }
    struct GasSky {float up[3],down[3],level[3],east[3],north[3];};std::shared_ptr<const GasSky> drawn;      // PERI_CIV_GASDRAWN, light on faces up, down, level; half the difference of opposite level faces
    static void axes(V up,V& east,V& north){east=norm(cross(up,V(.31f,.12f,.94f)));north=cross(up,east);}
    template<class Giant,class Behind> void skyAsDrawn(const Giant& giant,const Camera& c,const Behind& behind){
        if(!gas)return;const char* q_="1";if(!q_||*q_!='1')return;
        const std::array<double,4> key{{c.nearEye[0],c.nearEye[1],c.nearEye[2],c.preciseTime()}};
        constexpr int many=512,fine=8192,batch=8;      // batch: packets of the fine directions in one piece
        struct Job {std::array<double,4> key;std::vector<std::array<float,3>> own,through,back;std::shared_ptr<const GasSky> sky;pieces::Crew crew;};
        static std::mutex one;static std::array<std::shared_ptr<Job>,8> kept;static size_t turn=0;std::shared_ptr<Job> job;
        {std::lock_guard<std::mutex> hold(one);for(const auto& k:kept)if(k&&k->key==key&&!k->crew.failed()){job=k;break;}
            if(!job){job=std::make_shared<Job>();job->key=key;job->own.resize(many);job->through.resize(many);job->back.resize(fine);kept[turn++%kept.size()]=job;}}
        if(job->crew.done()){drawn=job->sky;return;}
        const char* rings_="1";const bool ringed=!(rings_&&*rings_=='0');const auto began=std::chrono::steady_clock::now();const V up=norm(gas->fromEye(V(0)));V east,north;axes(up,east,north);const float u[3]={up.x.v[0],up.y.v[0],up.z.v[0]},e[3]={east.x.v[0],east.y.v[0],east.z.v[0]},n[3]={north.x.v[0],north.y.v[0],north.z.v[0]};
        // Direction i of `of`, as parts along east, up and north.
        const auto at=[](int i,int of,float& x,float& y,float& z){const double h=1-2*(i+.5)/of,r=std::sqrt(1-h*h),a=2.399963229728653*i;y=float(h);x=float(r*std::cos(a));z=float(r*std::sin(a));};
        const auto ways=[&](int first,int of){V d(0);for(int i=0;i<lanes;++i){float x,y,z;at(first+i,of,x,y,z);d.x.v[i]=e[0]*x+u[0]*y+n[0]*z;d.y.v[i]=e[1]*x+u[1]*y+n[1]*z;d.z.v[i]=e[2]*x+u[2]*y+n[2]*z;}return d;};
        const auto sides=[](float x,float y,float z,double (&w)[6]){w[0]=y;w[1]=-y;w[2]=x;w[3]=-x;w[4]=z;w[5]=-z;};
        constexpr int coarse=many/lanes,wide=lanes*batch;
        job->crew.run(coarse+(ringed?fine/wide:0),[&](int piece){
            if(piece<coarse){const int first=piece*lanes;const V d=ways(first,many);
                V color(0);F depth(100000.f);giant.trace(d,F(.02f),color,depth);V white(1);if(ringed){F depth_(100000.f);giant.trace(d,F(.02f),white,depth_);}
                for(int i=0;i<lanes;++i){const float a_[3]={color.x.v[i],color.y.v[i],color.z.v[i]},b_[3]={white.x.v[i],white.y.v[i],white.z.v[i]};for(int j=0;j<3;++j){job->own[size_t(first+i)][size_t(j)]=a_[j];job->through[size_t(first+i)][size_t(j)]=b_[j]-a_[j];}}
                return;}
            const int from=(piece-coarse)*wide;
            for(int first=from;first<from+wide;first+=lanes){const V d=ways(first,fine);V color(0);F depth(100000.f);behind(d,color,depth);
                for(int i=0;i<lanes;++i)job->back[size_t(first+i)]={{color.x.v[i],color.y.v[i],color.z.v[i]}};}
        },[&]{                                                   // the sums in the order of the directions
        double sum[6][3]{},all[6]{};
        for(int i=0;i<many;++i){float x,y,z;at(i,many,x,y,z);double w[6];sides(x,y,z,w);const auto& c=job->own[size_t(i)];const double c_[3]={c[0],c[1],c[2]};for(int k=0;k<6;++k)if(w[k]>0){all[k]+=w[k];for(int j=0;j<3;++j)sum[k][j]+=w[k]*c_[j]*c_[j];}}      // the picture holds the root of the light
        if(ringed){static const std::vector<std::uint16_t> nearest_=[&]{std::vector<std::uint16_t> v(fine);const auto at=[](int i,int of,float (&q)[3]){const double h=1-2*(i+.5)/of,r=std::sqrt(1-h*h),a=2.399963229728653*i;q[0]=float(r*std::cos(a));q[1]=float(h);q[2]=float(r*std::sin(a));};std::vector<std::array<float,3>> c_(many);for(int k=0;k<many;++k){float q[3];at(k,many,q);c_[size_t(k)]={q[0],q[1],q[2]};}
                for(int i=0;i<fine;++i){float q[3];at(i,fine,q);float best=-2;for(int k=0;k<many;++k){const auto& g=c_[size_t(k)];const float s_=q[0]*g[0]+q[1]*g[1]+q[2]*g[2];if(s_>best){best=s_;v[size_t(i)]=std::uint16_t(k);}}}return v;}();
            double more[6][3]{},of_[6]{};
            for(int i=0;i<fine;++i){float x,y,z;at(i,fine,x,y,z);double w[6];sides(x,y,z,w);const size_t k_=nearest_[size_t(i)];const auto& c=job->back[size_t(i)];const double c_[3]={c[0],c[1],c[2]};
                for(int k=0;k<6;++k)if(w[k]>0){of_[k]+=w[k];for(int j=0;j<3;++j){const double a=job->own[k_][size_t(j)],b=a+job->through[k_][size_t(j)]*c_[j];more[k][j]+=w[k]*(b*b-a*a);}}}
            for(int k=0;k<6;++k)for(int j=0;j<3;++j)sum[k][j]+=more[k][j]*all[k]/of_[k];}
        auto s=std::make_shared<GasSky>();for(int j=0;j<3;++j){double g[6];for(int k=0;k<6;++k)g[k]=sum[k][j]/all[k];s->up[j]=float(g[0]);s->down[j]=float(g[1]);s->level[j]=float((g[2]+g[3]+g[4]+g[5])*.25);s->east[j]=float((g[2]-g[3])*.5);s->north[j]=float((g[4]-g[5])*.5);}
        static const bool tell=std::getenv("PERI_CIV_CHECK")!=nullptr;if(tell)std::fprintf(stderr,"PERI_CIV_GASDRAWN: up %.4f %.4f %.4f level %.4f %.4f %.4f down %.4f %.4f %.4f in %.2f ms\n",s->up[0],s->up[1],s->up[2],s->level[0],s->level[1],s->level[2],s->down[0],s->down[1],s->down[2],std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count());
        job->sky=std::move(s);job->own={};job->through={};job->back={};
        });
        drawn=job->sky;
    }
    IN_CITYLIGHT V gasField(foliage::Field& field,V d,F t)const
#ifdef PART_CITYLIGHT
    {                  // returns the local up
        const V p=gas->fromEye(d*t),up=norm(p),side=norm(cross(up,V(.31f,.12f,.94f)));const F soft(.7f);
        // The drawn sky replaces all three diffuse terms. Above the
        // cloud blend, Context::radiance's directSky is exactly one.
        // Keep both stellar beams and apply their disc transits in
        // the existing neighbour loop. Mixed packets use the full path.
        const F distance=sqrtF(hi(.00001f,dot(p,p))),altitude=distance-world[1].radius;
        const bool exterior=drawn&&gas->body==1&&radiometry::Context::resolved()&&
                            radiometry::Transit::enabled()&&all(altitude>.215f);
        radiometry::Sample level{V(0),V(0),V(0),V(0)},below=level,above=level;
        if(exterior){
            const V n=p*(1/distance);
            const F h=hi(0,altitude-radiometry::base(1));
            const F mu=dot(n,peri::key()),sun=dot(n,sunlight());
            const V direct=radiometry::beam(1,n,h,mu,.0055f,gas->seconds);
            const V rim=radiometry::beam(1,n,h,sun,.0029f,gas->seconds);
            above.key=radiometry::primary()*direct;
            above.secondary=radiometry::amber()*rim;
        }else above=gas->radiance(p,up,up,soft,false);
        if(!drawn){level=gas->radiance(p,side,side,soft,false);below=gas->radiance(p,-up,-up,soft,false);}
        field=foliage::Field{};field.normal=up;field.sun=key();field.amber=sunlight();field.up=above.diffuse;field.rim=level.diffuse;field.down=below.diffuse;
        if(deck){const F k(deck->part);field.down=mix(below.diffuse,V(deck->down[0],deck->down[1],deck->down[2]),k);const V turned=level.diffuse+(V(deck->rim[0],deck->rim[1],deck->rim[2])-below.diffuse*.5f)*k;field.rim=V(hi(turned.x,F(0.f)),hi(turned.y,F(0.f)),hi(turned.z,F(0.f)));}
        if(drawn){                                               // other worlds' light stays on top: the clouds alone were asked
            V near3[3]{V(0),V(0),V(0)};const V faces[3]{up,side,-up};const V absolute=V(world[1].pos)+p;
            if(radiometry::Context::resolved()){                 // radiometry::Context::neighbours, its light on a face alone, three faces in one sweep
                const V at=absolute-V(world[1].pos);
                for(int j=0;j<gas->count;++j){const auto& q=gas->discs[j];const V center=q.center-at;
                    if(exterior){
                        above.key=above.key*radiometry::occultation(q.id,center,peri::key(),q.radius,false);
                        above.secondary=above.secondary*radiometry::occultation(q.id,center,sunlight(),q.radius,true);
                    }
                    const F far=hi(.0001f,len(center));const V aim=center*(1/far);const F ratio=sat(q.radius/far),mu=hi(-1,lo(1,dot(q.local(-aim),q.white))),phase=sq(.5f+.5f*mu)*(.93f-.226f*mu);
                    for(int k=0;k<3;++k){const F facing=sat(dot(aim,faces[k])+.227f*ratio);near3[k]=near3[k]+radiometry::Context::mean(q.id)*(phase*sq(ratio)*facing);}}
            }else for(int k=0;k<3;++k){radiometry::Sample s{V(0),V(0),V(0),V(0)};gas->neighbours(s,absolute,faces[k],faces[k],soft,false);near3[k]=s.diffuse;}const GasSky& g=*drawn;const auto of=[](const float (&q)[3]){return V(q[0],q[1],q[2]);};
            field.up=of(g.up)+near3[0];field.rim=of(g.level)+near3[1];field.down=of(g.down)+near3[2];V east,north;axes(up,east,north);const V a=of(g.east),b=of(g.north);
            field.first[0]=a*east.x+b*north.x;field.first[1]=a*east.y+b*north.y;field.first[2]=a*east.z+b*north.z;
        }
        field.keyLight=above.key;field.red=above.secondary;const auto lit=[](V q){return any(q.x+q.y+q.z>1.e-6f);};field.primary=lit(field.keyLight);field.warm=lit(field.red);return up;
    }
#else
    ;
#endif
    // Before giant.integrate(), which then puts the real cloud in front of us by our depth.
    // For the plants of a place in the clouds: its own suns and sky, the shade of its own walls, and what lies behind the leaves.
    struct Behind {bool on=false;F hit=0.f,open=1.f;V main=V(0),second=V(0),sky=V(0);};
    static Behind& behind(){static thread_local Behind b;return b;}
    void greenLight(V d,F depth)const{
        auto& flux=foliage::flux;const auto& b=behind();static thread_local foliage::Field field;const V up=gasField(field,d,lo(F(60.f),depth*1.e6f));(void)up;
        // how much sky and which sun reach each leaf: Garden::settle() asks ground() below
        flux=field;flux.fill=foliage::display(flux.up);flux.sunRGB=foliage::display(flux.keyLight);flux.city=this;
        flux.cast=[](const void* q,V a,F t,F w,V,F cover){return static_cast<const City*>(q)->ground(a,t,cover,w);};
        if(b.on)geo::Garden::civReceive(b.hit,depth,b.main,b.second,b.sky,F(0));
    }
    IN_NEWCITY void drawGas(V d,F width,V& color,F& depth)const
#ifdef PART_NEWCITY
    {
        if(!gas)return;behind().on=false;here=body;vesperDome=skyOwn;shadeHere=shade;civcity::Rays r;pack(r,d,lo(1.e9f,depth*1.e6f),width);civcity::Hits h;std::memset(&h,0,sizeof h);const unsigned bits=civcity::trace(*view,r,lanes,h);if(!bits)return;
        alignas(64) float on[civcity::most];
#if defined(__AVX512F__)
        static_assert(lanes==16 && civcity::most==16);
        const Mask hits=Mask(bits);
        give(on,mask(F(1),hits));
        if(!all(hits)){
            give(h.flat[1],sel(hits,take(h.flat[1]),F(1)));
            give(h.normal[1],sel(hits,take(h.normal[1]),F(1)));
            give(h.edge[1],sel(hits,take(h.edge[1]),F(1)));
            give(h.rough,sel(hits,take(h.rough),F(1)));
            give(h.t,sel(hits,take(h.t),F(100)));
        }
#else
        for(int i=0;i<civcity::most;++i){on[i]=bits>>i&1?1.f:0.f;if(!on[i])h.flat[1][i]=h.normal[1][i]=h.edge[1][i]=1.f,h.rough[i]=1.f,h.t[i]=100.f;}
#endif
        {F inside_(0);civwash::sheltered(h.rough,inside_);}
        if(::peri::civ::ring::shift())bedsoil::Contact::dress(rooted,h,r,bits);
        const auto seen=take(on)>.5f;const F t=take(h.t);static thread_local foliage::Field field;const V up=gasField(field,d,t);
        const auto suns=[&](const float (&q)[2][3][civcity::most]){V sum(0);if(field.primary)sum=sum+field.keyLight*take(q[0]);if(field.warm)sum=sum+field.red*take(q[1]);return sum;};
        const V bounced=suns(h.bounce),mirrored=suns(h.mirrorLit),room=suns(h.sunIn),face=take(h.flat),toward=take(h.toward);const F open=take(h.sky),mirror=take(h.mirror);
        Lit lit=light(field,h,d,up,face,take(h.normal),F(0),take(h.main),take(h.second),open,mirror,bounced,mirrored,room,face,toward,take(h.skySeen),take(h.landSeen));
        const F share=mask(take(h.share),seen);
        if(any(share>0.f)){const V round=take(h.edge);lit.all=mix(lit.all,light(field,h,d,up,round,round,take(h.variance),take(h.edgeMain),take(h.edgeSecond),open,mirror,bounced,mirrored,room,face,toward,take(h.skySeen),take(h.landSeen)).all,share);}
        const F pane=mask(take(h.pane),seen);
        if(any(pane>0.f)){
            civcity::Hits g;std::memset(&g,0,sizeof g);for(int i=0;i<civcity::most;++i)g.rough[i]=.05f,g.t[i]=h.pane[i]>0?h.paneT[i]:100.f;
            const V n=sel(pane>0.f,take(h.paneN),up);lit.all=lit.all+light(field,g,d,up,n,n,F(0),take(h.paneMain),take(h.paneSecond),F(0),take(h.paneMirror),V(0),V(0),V(0),n,V(0)).all*pane;
        }
        color=sel(seen,foliage::display(lit.all),color);depth=sel(seen,t*1.e-6f,depth);
        if(::peri::civ::ring::shift()){
            const auto part=[&](V q){return V(sat(q.x/hi(1.e-6f,lit.all.x)),sat(q.y/hi(1.e-6f,lit.all.y)),sat(q.z/hi(1.e-6f,lit.all.z)));};auto& b=behind();b={true,take(on),open,part(lit.main),part(lit.second),part(lit.diffuse)};
        }
    }
#else
    ;
#endif
    // PERI_CIV_SHIPLAMPS=1: a ship works out its own lamps' light; leaves have to ask it. Only for leaves: soil and walls of the ship carry that light already.
    static bool shipLamps(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}
    void fromShip(V p,V n,metropolis::LampFlux& sum)const{
        if(!view||metropolis::ShipLight::skip||!civcity::hasLampsAt(*view))return;const bool both=metropolis::PlantsAsk::now==2;      // leaves are lit through, all else from the front only
       
        constexpr int lanes=int(sizeof(F)/4);static_assert(lanes<=civcity::most);const civcity::Chart c=civcity::chart(*view);alignas(64) float x[3][civcity::most]{},a[3][civcity::most]{},b[3][civcity::most]{},px[civcity::most]{},one[3][civcity::most]{},two[3][civcity::most]{};
        const V e(c.east[0],c.east[1],c.east[2]),u(c.up[0],c.up[1],c.up[2]),w(c.north[0],c.north[1],c.north[2]);const F far=len(p);const V at(dot(p,e),dot(p,u),dot(p,w)),m(dot(n,e),dot(n,u),dot(n,w));const F l=1.f/sqrtF(hi(1.e-12f,dot(m,m)));
        const auto* const wanted=metropolis::LampWanted::now;int id[civcity::most],count=0;
        for(int i=0;i<lanes;++i){if(wanted&&!(wanted->live.v[i]>0))continue;const float s=l.v[i];if(!std::isfinite(at.x.v[i]+at.y.v[i]+at.z.v[i]+s))continue;const int k=count++;id[k]=i;x[0][k]=float(at.x.v[i]+c.eye[0]);x[1][k]=float(at.y.v[i]+c.eye[1]);x[2][k]=float(at.z.v[i]+c.eye[2]);
            a[0][k]=m.x.v[i]*s;a[1][k]=m.y.v[i]*s;a[2][k]=m.z.v[i]*s;for(int j=0;j<3;++j)b[j][k]=-a[j][k];px[k]=std::max(1e-4f,far.v[i]*.0006f);}
        if(!count)return;civcity::lampsAt(*view,count,x,a,px,one);if(both)civcity::lampsAt(*view,count,x,b,px,two);
        V f(0),g(0);for(int k=0;k<count;++k){const int i=id[k];f.x.v[i]=one[0][k];f.y.v[i]=one[1][k];f.z.v[i]=one[2][k];g.x.v[i]=two[0][k];g.y.v[i]=two[1][k];g.z.v[i]=two[2][k];}
        sum.front=sum.front+f;sum.back=sum.back+g;
    }
    void shine(std::optional<metropolis::LampScope>& scope)const{    // body 0: Codex's switch for lamps that belong to the world, not to one scene
        if(shipLamps())metropolis::ShipLight::owner=nullptr;
        if(shipLamps()&&view&&civcity::hasLampsAt(*view)){metropolis::ShipLight::owner=this;
            scope.emplace(this,[](const void* o,V p,V n,V view_,F rough){const City& c=*static_cast<const City*>(o);metropolis::LampFlux sum;if(c.lamps)sum=c.lamps->light.incident(p,n,view_,rough);
                for(const City& q:c.others)if(q.lamps){const auto more=q.lamps->light.incident(p,n,view_,rough);sum.front=sum.front+more.front;sum.back=sum.back+more.back;}c.fromShip(p,n,sum);return sum;},body);return;
        }
        if(!others.empty()){
            bool any_=bool(lamps);for(const City& q:others)any_|=bool(q.lamps);if(!any_)return;
            scope.emplace(this,[](const void* o,V p,V n,V view,F rough){const City& c=*static_cast<const City*>(o);metropolis::LampFlux sum;if(c.lamps)sum=c.lamps->light.incident(p,n,view,rough);
                for(const City& q:c.others)if(q.lamps){const auto more=q.lamps->light.incident(p,n,view,rough);sum.front=sum.front+more.front;sum.back=sum.back+more.back;}return sum;},body);if(shipLamps())metropolis::ShipLight::owner=this;return;
        }
        if(lamps){scope.emplace(lamps.get(),[](const void* o,V p,V n,V view,F rough){return static_cast<const Lamps*>(o)->light.incident(p,n,view,rough);},body);if(shipLamps())metropolis::ShipLight::owner=lamps.get();}
    }
    // One list of lamps per view. The first strip makes it while the others wait; it goes when its view has gone and the next picture asks.
    // One list per picture, not one per strip. The newest stays until another view comes; older ones live as long as somebody draws with them.
    IN_CITYLIGHT static std::shared_ptr<Lamps> lampsOf(const std::shared_ptr<const civcity::View>& view,const Camera& c,const float (&a)[3],const float (&b)[3])
#ifdef PART_CITYLIGHT
    {
        using Making=Lamps::Making;Lamps::Shelf& shelf=Lamps::shelfOf(civcity::numberOf(*view));auto& held=shelf.held;auto& dark=shelf.dark;
        const std::array<double,13> key{{c.nearEye[0],c.nearEye[1],c.nearEye[2],c.preciseTime(),double(c.tanHalf),a[0],a[1],a[2],b[0],b[1],b[2],double(civcity::numberOf(*view)),double(civcity::shareOf(*view))/* depends on the height of the picture */}};/* the suns too: the day can move while the scene time stands still */std::promise<std::shared_ptr<Lamps>> promise;
        {std::shared_future<std::shared_ptr<Lamps>> other;{std::lock_guard<std::mutex> hold(shelf.door);
            if(key==dark)return nullptr;                             // no lamp burns in this view
            for(size_t i=held.size();i--;)if(held[i].lamps.expired())held.erase(held.begin()+i);
            for(const auto& h:held)if(h.key==key)if(auto l=h.lamps.lock())return l;
            for(const Making& m:shelf.making)if(m.key==key)other=m.done;
            if(!other.valid())shelf.making.push_back({key,promise.get_future().share()});}
            if(other.valid())return other.get();}
        const auto over=[&](const std::shared_ptr<Lamps>& made_,bool good){std::lock_guard<std::mutex> hold(shelf.door);auto& m=shelf.making;for(size_t i=m.size();i--;)if(m[i].key==key)m.erase(m.begin()+std::ptrdiff_t(i));if(!good)return;if(!made_){dark=key;return;}
            held.push_back({key,made_});static const size_t many=[]{const char* q=std::getenv("PERI_CIV_HELD");const int n=q?std::atoi(q):4;return size_t(n<1?1:n>4?4:n);}();shelf.newest.first[shelf.newest.second++%many]=made_;};
        try{auto made=make(view,c,shelf);over(made,true);promise.set_value(made);return made;}catch(...){over(nullptr,false);promise.set_exception(std::current_exception());throw;}
    }
#else
    ;
#endif
    // The list itself. Null: no lamp burns in this view.
    static std::shared_ptr<Lamps> make(const std::shared_ptr<const civcity::View>& view,const Camera& c,Lamps::Shelf& shelf){
        Lamps::Ahead::get().seen(civcity::numberOf(*view));std::unique_lock<std::mutex> gate(shelf.gate);
        {civcity::dusk::Share got;const char* q=civcity::setting(*view,"PERI_CIV_CLOUDLAMPS");if(q&&*q=='1'){const civcity::Chart k=civcity::chart(*view);double at[3],to[2];for(int i=0;i<3;++i)at[i]=c.nearEye[i]*1e6-(k.east[i]*k.eye[0]+k.up[i]*k.eye[1]+k.north[i]*k.eye[2]);peri_civ_open(at,to);got={to[0],to[1]};}civcity::dusk::suns().share=got;}
        auto made=std::make_shared<Lamps>();made->light.zoom=c.tanHalf/.55f;made->light.stored=civcity::handsOver(*view);made->light.ownShare=civcity::shareOf(*view);
        static const bool tell=std::getenv("PERI_CIV_CHECK")!=nullptr;const bool any=made->set(*view,&gate);if(tell)std::fprintf(stderr,"PERI_CIV: list of lamps made for this view, %zu lamps\n",any?made->light.town->count():size_t(0));
        if(!any)return nullptr;
        made->keep=view;made->open(view);return made;
    }
    std::array<float,3> skyOwn=noDome;
    static std::array<float,3> domeOf(const Camera& c,const civcity::View& v){
        std::array<float,3> to=noDome;if(civcity::bodyOf(v)!=3)return to;const civcity::Chart k=civcity::chart(v);double at[3];
        for(int i=0;i<3;++i)at[i]=c.nearEye[i]*1e6-(k.east[i]*k.eye[0]+k.up[i]*k.eye[1]+k.north[i]*k.eye[2]);domeAt(c,at,to);return to;}
    // Camera, clock and suns are the same for every call of a picture. A call that finds a finished answer takes it. Nobody waits here:
    // a call that comes while the answer is still being made goes the whole way, where all threads share the work. What the way leaves in the thread is set here too.
    // Another world's places have their own store in remote().
    // A prepared source is specific to its place and the complete light
    // and weather epoch. Two selected towns can have identical cameras.
    using CameraKey=std::array<double,33>;
    static CameraKey cameraKey(const Camera& c,float now){
        const V k_=key(),s_=sunlight();
        return {{c.nearEye[0],c.nearEye[1],c.nearEye[2],c.preciseTime(),double(now),double(c.nearBody),double(c.tanHalf),double(c.w),double(c.h),c.forward.x,c.forward.y,c.forward.z,c.up.x,c.up.y,c.up.z,c.right.x,c.right.y,c.right.z,k_.x.v[0],k_.y.v[0],k_.z.v[0],s_.x.v[0],s_.y.v[0],s_.z.v[0],
            double(civcity::onlyPlace),ephemeris::solarTime(c.preciseTime()),ephemeris::solarSpeed(),double(atmosphere::fields[0].active),double(atmosphere::fields[0].previousActive),double(synoptic::circulation.revision),double(synoptic::hydrometeors.revision),double(geo::transport::Wind::version()),double(pelagic::Eclipse::epoch)}};
    }
    IN_NEWCITY static City get(const Camera& c,const pelagic::Eclipse& e,float now)
#ifdef PART_NEWCITY
    {
        if(civcity::elsewhere||!::civ::on()||c.nearBody<0||c.nearBody>4)return whole_(c,e,now);
        struct Whole {CameraKey key;City city;std::vector<int> drawn;};static std::mutex door;static std::vector<std::weak_ptr<const Whole>> held;const V k_=key(),s_=sunlight();
        const auto mine=cameraKey(c,now);
        const auto find=[&]{std::shared_ptr<const Whole> had;for(const auto& q:held)if(auto w=q.lock())if(w->key==mine){had=std::move(w);break;}return had;};
        std::shared_ptr<const Whole> had;{std::lock_guard<std::mutex> hold(door);had=find();}
        if(had){
            openSky={c.nearBody,c.preciseTime()};City t=had->city;t.eclipse=&e;t.rooted=bedsoil::Eye{};if(c.nearBody==0)t.rooted.start(c);for(City& o:t.others){o.eclipse=&e;o.rooted=t.rooted;}
            const float m[3]={k_.x.v[0],k_.y.v[0],k_.z.v[0]},w[3]={s_.x.v[0],s_.y.v[0],s_.z.v[0]};civcity::dusk::suns(m,w);here=t.view?t.body:0;if(t.view)vesperDome=t.skyOwn;civcity::drawnNow=had->drawn;t.whole=std::move(had);return t;}
        City t=whole_(c,e,now);auto w=std::make_shared<Whole>();w->key=mine;w->city=t;w->drawn=civcity::drawnNow;w->city.eclipse=nullptr;w->city.rooted=bedsoil::Eye{};for(City& o:w->city.others){o.eclipse=nullptr;o.rooted=bedsoil::Eye{};}
        {std::lock_guard<std::mutex> hold(door);if(!find()){for(size_t i=held.size();i--;)if(held[i].expired())held.erase(held.begin()+std::ptrdiff_t(i));held.push_back(w);}}t.whole=std::move(w);return t;
    }
#else
    ;
#endif
    // A sparse acceleration structure, never a lighting cache. Its only
    // input is the source program's lamp and emissive primitive stream.
    // Rays see whatever those primitives have become at the current time.
    struct LampsInView {
        Vec front,right,up;
        int w,h;
        float scale;
        samples::Apertures support{0,0,1};
        void project(double x,double y,double hx,double hy){support.add(x,y,hx,hy);}
        CameraKey key;
        int source;
        std::once_flag prepared;
        static std::shared_ptr<LampsInView> get(const Camera& c,const civcity::View& v,float now){
            const auto pose=City::cameraKey(c,now);
            const int which=civcity::numberOf(v);
            static std::mutex guard;
            static std::vector<std::weak_ptr<LampsInView>> live;
            std::shared_ptr<LampsInView> to;
            {
                std::lock_guard<std::mutex> hold(guard);
                for(size_t i=live.size();i--;){
                    if(auto p=live[i].lock()){
                        if(p->key==pose&&p->source==which){to=std::move(p);break;}
                    }else live.erase(live.begin()+std::ptrdiff_t(i));
                }
                if(!to){
                    to=std::make_shared<LampsInView>(c,pose,which);
                    live.push_back(to);
                }
            }
            // No lock spans a city program. All strips of a picture see
            // the complete immutable map, including the first to draw.
            std::call_once(to->prepared,[&]{to->build(c,v);});
            return to;
        }
        LampsInView(const Camera& c,const CameraKey& pose,int which):
            front(c.forward),right(c.right),up(c.up),w(c.w),h(c.h),
            scale(.5f*c.h/c.tanHalf),key(pose),source(which){}
        void build(const Camera& c,const civcity::View& v){
            // Small towns trace several children per detector. Index
            // lights at that same pitch so a whole block of houses
            // cannot mask a single emissive child inside the detector.
            int grid=1;
            std::vector<civcity::FarTown> list;civcity::seenTowns(c,list);
            for(const auto& item:list)if(item.place==source){
                const double distance=std::max(1.,std::hypot(item.way[0],item.way[1],item.way[2]));
                const float diameter=float(2.*samples::aperture(item,list)*scale/distance);
                grid=1<<int(std::ceil(samples::level(diameter)));
                break;
            }
            support=samples::Apertures(w,h,grid);
            const auto chart=civcity::chart(v);
            const auto turn=[&](Vec p){
                return Vec{
                    float(p.x*chart.east[0]+p.y*chart.east[1]+p.z*chart.east[2]),
                    float(p.x*chart.up[0]+p.y*chart.up[1]+p.z*chart.up[2]),
                    float(p.x*chart.north[0]+p.y*chart.north[1]+p.z*chart.north[2])};
            };
            const Vec x=turn(right),y=turn(up),z=turn(front);
            const auto direction=[&](Vec p,const double* b){
                return p.x*(b[0]-chart.eye[0])+p.y*(b[1]-chart.eye[1])+p.z*(b[2]-chart.eye[2]);
            };
            const auto add=[&](const double* b){
                double du[3],dv[3],dd[3];
                for(int i=0;i<3;++i){
                    const double* s=b+3*(1+i);
                    const auto axis=[&](Vec p){return p.x*s[0]+p.y*s[1]+p.z*s[2];};
                    du[i]=axis(x);dv[i]=axis(y);dd[i]=axis(z);
                }
                // For an axis e, sup |e.P| over this source. Applying
                // it to east - projectedEast * front removes most of the
                // overhang of the old enclosing sphere. The nearest point
                // along front conservatively bounds perspective division.
                const auto extent=[&](const double a[3]){
                    if(b[12]==1.)return std::sqrt(a[0]*a[0]+a[1]*a[1]+a[2]*a[2]);
                    if(b[12]==2.)return std::sqrt(a[0]*a[0]+a[2]*a[2])+std::abs(a[1]);
                    return std::abs(a[0])+std::abs(a[1])+std::abs(a[2]);
                };
                const double d=direction(z,b),reach=extent(dd);
                if(!(d>reach))return;
                const double u=direction(x,b)/d,v=direction(y,b)/d;
                for(int i=0;i<3;++i){
                    du[i]-=u*dd[i];
                    dv[i]-=v*dd[i];
                }
                // Material density belongs to the source. It is measured
                // in world space, independently of the observer's zoom.
                unsigned rate=0;
                if(b[13]>0.){
                    double square=0.;
                    for(int i=3;i<12;++i)square+=b[i]*b[i];
                    rate=std::max(1u,unsigned(std::ceil(2.*std::sqrt(square)/b[13])));
                }
                if(b[12]==1.){
                    // Perspective projection of the affine unit sphere:
                    // complete the square in the dual tangent conic.
                    // Subtracting the central direction above avoids
                    // cancellation at large distances and tiny radii.
                    const auto inner=[](const double a[3],const double b[3]){
                        return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
                    };
                    const double inv=1./((d-reach)*(d+reach));
                    const double dx=-inner(du,dd)*inv,dy=-inner(dv,dd)*inv;
                    const double hx=std::sqrt(inner(du,du)*inv+dx*dx);
                    const double hy=std::sqrt(inner(dv,dv)*inv+dy*dy);
                    if(hx>0.&&hy>0.){
                        const double rho=(inner(du,dv)*inv+dx*dy)/(hx*hy);
                        support.add(w*.5+scale*(u+dx),h*.5-scale*(v+dy),hx*scale,hy*scale,rho,0,rate,float(b[14]));
                    }
                }else if(b[12]==0.){
                    support.box(w*.5+scale*u,h*.5-scale*v,scale,d,du,dv,dd,reach,rate,float(b[14]));
                }else support.tube(w*.5+scale*u,h*.5-scale*v,extent(du)*scale/(d-reach),
                    extent(dv)*scale/(d-reach),scale,d,du,dv,dd,rate,float(b[14]));
            };
            const int covered=civcity::emitterBounds(v,(void*)&add,[](void* context,const double* b){
                (*static_cast<decltype(add)*>(context))(b);
            });
            const civcity::LampSpot* lamps=nullptr;
            const int n=civcity::lamps(v,lamps);
            for(int i=std::clamp(covered,0,n);i<n;++i){
                const auto& l=lamps[i];
                const double b[]{l.at[0],l.at[1],l.at[2]};
                const double d=direction(z,b),r=std::sqrt(3.)*l.size;
                if(!(d>r&&r>0))continue;
                const double u=direction(x,b)/d,v=direction(y,b)/d;
                const double half=scale*r*(1.+std::max(std::abs(u),std::abs(v)))/(d-r);
                project(w*.5+scale*u,h*.5-scale*v,half,half);
            }
        }

        struct Bounds:samples::Aperture{float u,v,side;};
        Mask inspect(V d,F width,Bounds* out)const{
            if(support.empty())return 0;
            const F frontCos=dot(d,V(front)),k=scale/hi(frontCos,1.e-7f);
            const F x=dot(d,V(right))*k+.5f*w,y=.5f*h-dot(d,V(up))*k,pitch=width*k;
            Mask on=(frontCos>0.f)&(x>-.5f)&(x<float(w)+.5f)&(y>-.5f)&(y<float(h)+.5f),marked=0;
            while(on){
                const int i=__builtin_ctz(on);on&=on-1;
                const float a=x.v[i],b=y.v[i],side=pitch.v[i];
                if(!(side>0.f))continue;
                // When the detector grid and the original primary ray
                // agree, preserve the exact integer centre despite ray
                // direction rounding at the ends of wide cameras.
                const float u=std::floor(a)+.5f,v=std::floor(b)+.5f;
                const bool aligned=std::abs(side-1.f)<1.e-5f&&
                    std::abs(u-a)<.001f&&std::abs(v-b)<.001f;
                const auto box=aligned?support.at(u,v,1.):support.at(a,b,side);
                if(box.valid()&&box.weight()>0.f){
                    out[i]={box,aligned?u:a,aligned?v:b,aligned?1.f:side};marked|=1u<<i;
                }
            }
            return marked;
        }
    };
    std::shared_ptr<LampsInView> beacons;
    void solveBeams(const civcity::View& v,V d,F width,V& color,F depth,civcity::Hits& h,unsigned bits)const{
        if(!beacons)return;
        const auto& map=*beacons;
        const V z=take(h.glow);
        LampsInView::Bounds bounds[16];
        const Mask use=map.inspect(d,width,bounds);
        if(!use)return;
        // A projected box locates support only. Count emitted radiance
        // exclusively from true nearest hits of the living city program.
        const bool direct=civcity::sourceOnly(v);
        constexpr int n=2;
        alignas(64) float value[3][16]{},centre[3][16]{};
        int parent[16];float uq[16],vq[16],aq[16],wq[16];
        int used=0;float area[16]{},coverage[16]{};
        const auto flush=[&]{
            if(!used)return;
            for(int j=used;j<16;++j)parent[j]=parent[0],uq[j]=uq[0],vq[j]=vq[0],aq[j]=aq[0];
            const I ix=_mm512_loadu_si512(parent);
            const auto pick=[&](F a){return F(_mm512_permutexvar_ps(ix,a.v));};
            const V aim(pick(d.x),pick(d.y),pick(d.z));
            const F pitch=pick(width);
            const V path=aim+V(map.right)*(take(uq)*pitch)+V(map.up)*(take(vq)*pitch);
            // Negative area denotes a request for the original ray's
            // direct component, not a new sample. Keep its exact bits.
            const F areaQ=take(aq),k=sel(areaQ<0.f,F(1.f),1.f/hi(len(path),1.e-8f));
            civcity::Rays r;
            pack(r,sel(areaQ<0.f,aim,path*k),pick(depth)*1.e6f,pitch*k*sqrtF(hi(areaQ,-areaQ)));
            civcity::Hits child{};
            const unsigned active=civcity::traceEmission(v,r,used,child);
            for(int j=0;j<used;++j){
                const int i=parent[j];
                if(aq[j]<0.f){
                    if((active>>j)&1)
                        for(int l=0;l<3;++l)centre[l][i]=child.glow[l][j];
                    continue;
                }
                const float w=k.v[j]*k.v[j]*k.v[j]*wq[j];
                if(!direct)area[i]+=w;
                if((active>>j)&1)
                    for(int l=0;l<3;++l)value[l][i]+=child.glow[l][j]*w;
            }
            used=0;
        };
        Mask live=use;
        while(live){
            const int i=__builtin_ctz(live);live&=live-1;
            const auto sample=[&](float x,float y,float pitch,float weight){
                parent[used]=i;uq[used]=x;vq[used]=y;aq[used]=pitch;wq[used]=weight;
                if(++used==16)flush();
            };
            const auto part=[&](float x,float y,float a,float b,int cols,float share=1.f){
                if(!(a>0.f&&b>0.f))return;
                const float k=1.f/cols;
                for(int j=0;j<cols*cols;++j){
                    sample(x+((j%cols)+.5f)*(a*k),y+((j/cols)+.5f)*(b*k),
                           a*b*k*k,a*b*k*k*share);
                }
            };
            coverage[i]=bounds[i].weight();
            const auto& b=bounds[i];
            const float sparse=direct?map.support.sparse(b.u,b.v,b.side,b,sample):0.f;
            if(sparse<1.f)part(b.x0,b.y0,b.x1-b.x0,b.y1-b.y0,n,1.f-sparse);
            if(direct){
                // The rest of the aperture cannot contain a selected
                // source. Keep all received and reflected light at the
                // primary sample, even where a bulb crosses the pixel.
                area[i]=1.f;
                if(((bits>>i)&1)&&(z.x.v[i]>0.f||z.y.v[i]>0.f||z.z.v[i]>0.f)
                   &&b.x0<=0.f&&b.x1>=0.f&&b.y0<=0.f&&b.y1>=0.f){
                    parent[used]=i;uq[used]=vq[used]=0.f;aq[used]=-1.f;
                    if(++used==16)flush();
                }
                continue;
            }
            // The original sample represents the complementary area only
            // when outside the projected emitter. Otherwise integrate the
            // four disjoint pieces left around it with real rays.
            if(b.x0>0.f||b.x1<0.f||b.y0>0.f||b.y1<0.f){
                const float other=std::max(0.f,1.f-(b.x1-b.x0)*(b.y1-b.y0));
                if((bits>>i)&1)for(int j=0;j<3;++j)value[j][i]+=other*h.glow[j][i];
                area[i]+=other;
                continue;
            }
            part(-.5f,-.5f,b.x0+.5f,1.f,1);
            part(b.x1,-.5f,.5f-b.x1,1.f,1);
            part(b.x0,-.5f,b.x1-b.x0,b.y0+.5f,1);
            part(b.x0,b.y1,b.x1-b.x0,.5f-b.y1,1);
        }
        flush();
        const V average=take(value)*(1.f/hi(take(area),1.e-10f));
        const Mask front=use&Mask(bits),other=use&~Mask(bits);
        const V lit=direct?V(hi(F(0.f),z.x-take(centre[0])),hi(F(0.f),z.y-take(centre[1])),
                             hi(F(0.f),z.z-take(centre[2])))+average:average;
        const V resolved=sel(front,mix(z,lit,take(coverage)),z);
        give(h.glow[0],resolved.x);give(h.glow[1],resolved.y);give(h.glow[2],resolved.z);
        color=sel(other,foliage::display(color*color+average*take(coverage)),color);
    }

    static City whole_(const Camera& c,const pelagic::Eclipse& e,float now){
        openSky={c.nearBody,c.preciseTime()};City t;if(c.nearBody==0)t.rooted.start(c);here=0;if(!::civ::on()||c.nearBody<0||c.nearBody>4)return t;
        alignas(64) float a[3][civcity::most],b[3][civcity::most];const V k=key(),s=sunlight();
        give(a[0],k.x);give(a[1],k.y);give(a[2],k.z);give(b[0],s.x);give(b[1],s.y);give(b[2],s.z);
        const float m[3]={a[0][0],a[1][0],a[2][0]},w[3]={b[0][0],b[1][0],b[2][0]};
        civcity::dusk::suns(m,w);t.view=civcity::prepare(c,m,w,geo::shadeworld::sourceRadius(0),geo::shadeworld::sourceRadius(1));t.eclipse=&e;t.seconds=now;if(t.view)t.body=here=civcity::bodyOf(*t.view),t.shade=shadeOf(*t.view),t.skyOwn=domeOf(c,*t.view),vesperDome=t.skyOwn;static const bool some=[]{const char* p="1";return p&&std::atoi(p)==1;}();
        const bool early=civcity::anyLights(),town=t.view&&civcity::several()&&c.nearBody!=1;std::vector<std::shared_ptr<const civcity::View>> more;civcity::drawnNow.clear();
        if(early&&t.view){civcity::drawnNow.push_back(civcity::numberOf(*t.view));if(town)more=civcity::others(c,m,w,geo::shadeworld::sourceRadius(0),geo::shadeworld::sourceRadius(1),*t.view);for(const auto& v:more)civcity::drawnNow.push_back(civcity::numberOf(*v));}      // which towns stand in this picture has to be known before the stored light is asked
        if(some){t.dots=t.view&&pointed(*t.view);t.away=civcity::faraway(c,m,w,geo::shadeworld::sourceRadius(0),geo::shadeworld::sourceRadius(1),t.view.get());if(t.dots||!t.away.empty())t.clearAir=mediumOf(c,c.nearBody);}
        else if(civcity::anyLights()){t.away=civcity::faraway(c,m,w,geo::shadeworld::sourceRadius(0),geo::shadeworld::sourceRadius(1),t.view.get());if(!t.away.empty())t.clearAir=mediumOf(c,c.nearBody);}
        if(telling()){if(!t.clearAir)t.clearAir=mediumOf(c,c.nearBody);for(int k=0;k<3;++k)t.eyeAt[k]=float(c.nearEye[k]*1e6);}
        if(t.view){t.lamps=lampsOf(t.view,c,m,w);t.settled.set(*t.view);}t.homeOf(c);
        if(t.view)t.beacons=LampsInView::get(c,*t.view,now);
        if(town&&!early)more=civcity::others(c,m,w,geo::shadeworld::sourceRadius(0),geo::shadeworld::sourceRadius(1),*t.view);
        for(auto& v:more){      // not at Aurelia: its things need the light of the clouds
            City q;q.rooted=t.rooted;q.view=v;q.eclipse=&e;q.seconds=now;q.body=here=civcity::bodyOf(*v);q.shade=shadeOf(*v);q.skyOwn=domeOf(c,*v);q.dots=some&&pointed(*v);q.clearAir=t.clearAir?t.clearAir:q.dots?mediumOf(c,c.nearBody):nullptr;q.lamps=lampsOf(v,c,m,w);q.settled.set(*v);q.homeOf(c);
            if(q.view)q.beacons=LampsInView::get(c,*q.view,now);
            for(size_t i=t.away.size();i--;)if(civcity::numberOf(*t.away[i])==civcity::numberOf(*v))t.away.erase(t.away.begin()+std::ptrdiff_t(i));t.others.push_back(std::move(q));here=t.body;}
        for(const auto& v:t.away){float q[4];civcity::coneOf(c,*v,q);t.cones.push_back({q[0],q[1],q[2],q[3]});}      // after the last change of `away`
        return t;
    }
    // The places of another world, seen by a camera in its frame. Call it with that world's astronomy in force. What the near world left in this thread stays as it was.
    IN_CITYLIGHT static City remote(const Camera& q,const pelagic::Eclipse& e,float now,civcity::dusk::Suns& theirs)
#ifdef PART_CITYLIGHT
    {
        const auto drawn=civcity::drawnNow;const auto suns=civcity::dusk::suns();const int was=here,wasShade=shadeHere;
        if(!civcity::anySeen(q))return City{};
        // Every strip of a picture has the same camera, clock and suns: the first one prepares, the others take its answer.
        struct Whole {CameraKey key;City city;civcity::dusk::Suns suns;};
        static std::mutex door;static std::vector<std::weak_ptr<const Whole>> held;
        const auto mine=cameraKey(q,now);
        {std::shared_ptr<const Whole> had;{std::lock_guard<std::mutex> hold(door);for(const auto& q_:held)if(auto w=q_.lock())if(w->key==mine){had=std::move(w);break;}}
            if(had){City t=had->city;t.whole=had;theirs=had->suns;t.eclipse=&e;for(City& o:t.others)o.eclipse=&e;return t;}}
        struct Away {Away(){civcity::elsewhere=true;}~Away(){civcity::elsewhere=false;}};
        City t;{const Away away_;t=get(q,e,now);}theirs=civcity::dusk::suns();t.rooted=bedsoil::Eye{};t.away.clear();t.cones.clear();t.dots=false;for(City& o:t.others){o.rooted=bedsoil::Eye{};o.dots=false;}      // stored light has its own way: overseas()
        civcity::drawnNow=drawn;civcity::dusk::suns()=suns;here=was;shadeHere=wasShade;
        {auto w=std::make_shared<Whole>();w->key=mine;w->city=t;w->suns=theirs;w->city.eclipse=nullptr;for(City& o:w->city.others)o.eclipse=nullptr;std::lock_guard<std::mutex> hold(door);for(size_t i=held.size();i--;)if(held[i].expired())held.erase(held.begin()+std::ptrdiff_t(i));held.push_back(w);t.whole=std::move(w);}
        return t;
    }
#else
    ;
#endif
    static void pack(civcity::Rays& r,V d,F metres,F pixel){give(r.d[0],d.x);give(r.d[1],d.y);give(r.d[2],d.z);give(r.far,metres);give(r.pixel,pixel);}
    // a4a82a43f56ca54be: no ground colour behind houses. A first hit found before the ground was coloured; draw() takes it only if traced with the same limits.
    struct Held {civcity::Hits h;alignas(64) float far[civcity::most];unsigned bits=0;bool made=false;};
    // The city's answer for this packet, asked for by civ-cut-land.hpp before the land was final. bodies() takes it where the final land cannot change it: the same limit, or a hit in front of both limits.
    struct Asked {civcity::Rays r;civcity::Hits h;unsigned bits=0;const void* view=nullptr;unsigned long long stamp=0;};
    static Asked& asked(){static thread_local Asked a;return a;}
    // Clip refinement of a current-view opaque packet. A tree node can be consumed
    // only when every leaf is already final and the projected depth fits a quarter pixel.
    static unsigned retainCut(const civcity::Rays& r,const float* previous,const civcity::Hits& h,unsigned bits,int a,int end){
        const unsigned block=((1u<<(end-a))-1)<<a;
        bool all=true;
        const float ta=h.t[a],tb=h.t[end-1];
        for(int i=a;i<end;++i){
            if(previous[i]==r.far[i])continue;
            const float t=h.t[i],step=t*r.pixel[i];
            if(!(bits>>i&1)||!(t>.02f&&step>0&&t<1.e12f)||h.bare[i]>0||h.hall[i]!=0||h.dug[i]!=0||h.lift[i]!=0||
               h.pane[i]!=0||h.share[i]!=0||!(t+std::max(2.e-6f*t,.25f*step)<std::min(previous[i],r.far[i]))){all=false;break;}
            if(end-a>1){
                const float predict=ta+(tb-ta)*(float(i-a)/float(end-a-1));
                if(!(std::abs(t-predict)<=.25f*step)){all=false;break;}
            }
        }
        if(all)return block;
        if(end-a<=1)return 0;
        const int half=(a+end)/2;
        return retainCut(r,previous,h,bits,a,half)|retainCut(r,previous,h,bits,half,end);
    }
    bool refineCut(const civcity::Rays& r,const float* old,Held& h)const{
        const unsigned keep=retainCut(r,old,h.h,h.bits,0,lanes);
        if(!keep)return false;
        if(keep==(1u<<lanes)-1)return true;
        civcity::Rays sub{};int lane[civcity::most],n=0;
        for(int i=0;i<lanes;++i)if(!(keep>>i&1)){
            lane[n]=i;for(int k=0;k<3;++k)sub.d[k][n]=r.d[k][i];
            sub.pixel[n]=r.pixel[i];sub.far[n++]=r.far[i];
        }
        for(int i=n;i<civcity::most;++i){
            for(int k=0;k<3;++k)sub.d[k][i]=sub.d[k][n-1];
            sub.pixel[i]=sub.pixel[n-1];sub.far[i]=sub.far[n-1];
        }
        civcity::Hits fresh{};const unsigned bits=civcity::trace(*view,sub,n,fresh);
        h.bits&=keep;
        constexpr size_t row=sizeof(float)*civcity::most;
        static_assert(sizeof(civcity::Hits)%row==0);
        auto* dst=reinterpret_cast<unsigned char*>(&h.h);
        const auto* src=reinterpret_cast<const unsigned char*>(&fresh);
        for(int j=0;j<n;++j){
            h.bits|=((bits>>j)&1u)<<lane[j];
            for(size_t p=0;p<sizeof(civcity::Hits);p+=row)
                std::memcpy(dst+p+sizeof(float)*lane[j],src+p+sizeof(float)*j,sizeof(float));
        }
        return true;
    }
    bool known(const civcity::Rays& r,Held& held)const{
        if(!cutland::now||!cutland::now->built)return false;Asked& a=asked();if(a.stamp!=cutland::now->stamp||a.view!=view.get())return false;a.stamp=0;
        if(std::memcmp(a.r.d,r.d,sizeof r.d)||std::memcmp(a.r.pixel,r.pixel,sizeof(float)*lanes))return false;
        for(int i=0;i<lanes;++i)if(a.r.far[i]!=r.far[i]){const bool hit=a.bits>>i&1;if(!hit||!(a.h.t[i]<r.far[i]&&a.h.t[i]<a.r.far[i])||a.h.lift[i]>0||a.h.dug[i]>0||a.h.hall[i]>0||a.h.bare[i]>0){
                held.h=a.h;held.bits=a.bits;
                return refineCut(r,a.r.far,held);
            }}
        held.h=a.h;held.bits=a.bits;return true;
    }
    // PERI_CIV_LANDCUT=1, 2 or 3 in a place's settings: civ-cut-land.hpp. Null: nobody asks for it.
    std::shared_ptr<const cutland::Sites> cutLand()const{
        if(!view||gas)return nullptr;std::shared_ptr<cutland::Sites> made;
        const auto add=[&](const civcity::View& v){
            const char* on="1";const int how=on?std::atoi(on):0;if((how<1||how>3)&&!cutland::inside())return;const char* name=civcity::setting(v,"PERI_CIV_PLACE");if(!name)return;
            auto cuts=cutland::Cuts::of(name);if(cuts->all.empty())return;const auto c=civcity::chart(v);cutland::Site s;s.cuts=cuts;s.sight=how>0&&how<4&&(how&1);s.shade=how>0&&how<4&&(how&2);
            for(int k=0;k<3;++k){s.eye[k]=c.eye[k];s.ax[0][k]=c.east[k];s.ax[1][k]=c.up[k];s.ax[2][k]=c.north[k];}
            if(!made){made=std::make_shared<cutland::Sites>();made->body=body;}made->sight|=s.sight;made->shade|=s.shade;made->all.push_back(std::move(s));};
        add(*view);for(const City& q:others)if(q.view&&q.body==body)add(*q.view);
        if(made&&made->sight){static std::atomic<unsigned long long> count{0};made->stamp=++count;
            made->built=[this,stamp=made->stamp](V d,F width,F limit,float* at){       // halls and bare ground let the land show: they hide nothing
                Asked& a=asked();here=body;vesperDome=skyOwn;pack(a.r,d,limit,width);std::memset(&a.h,0,sizeof a.h);a.bits=civcity::trace(*view,a.r,lanes,a.h);a.view=view.get();a.stamp=stamp;
                for(int i=0;i<lanes;++i)at[i]=a.bits>>i&1&&a.h.t[i]<a.r.far[i]&&!(a.h.hall[i]>0||a.h.bare[i]>0)?a.h.t[i]:1.e30f;};}
        return made;
    }
    static bool hiding(){static const bool on=[]{const char* p="1";return p&&*p=='1';}();return on;}
    // PERI_CIV_WASH: what this picture's water needs to ask about our walls. False: off, or no place on Pelagos in this view.
    const civwash::Reader* foot=nullptr;
    IN_NEWCITY bool wash(civwash::Reader& r,const geo::Frame& f,double time)
#ifdef PART_NEWCITY
    {
        if(!civwash::on()||!view||gas||body!=0||!civcity::middle(*view,r.origin))return false;here=body;vesperDome=skyOwn;const civcity::Chart c=civcity::chart(*view);
        r.view=view.get();r.frame=&f;r.axes=c;r.number=civcity::numberOf(*view);
        for(int k=0;k<3;++k)r.eye[k]=c.eye[k];r.east=V(c.east[0],c.east[1],c.east[2]);r.up=V(c.up[0],c.up[1],c.up[2]);r.north=V(c.north[0],c.north[1],c.north[2]);r.boats(time);r.picture=civwash::pictureNumber(r.number,time,r.eye);foot=&r;return true;
    }
#else
    ;
#endif
    // A speculative packet is also the normal bodies() result, even if a gap
    // or a transmissive lane forces the full terrain pass. Preserve its identity.
    IN_NEWCITY bool covers(V d,F width,F limit,Held& held,bool checkDepth)const
#ifdef PART_NEWCITY
    {
        const int before=here,rule=shadeHere;const auto dome=vesperDome;
        here=body;vesperDome=skyOwn;shadeHere=shade;
        civcity::Rays r;pack(r,d,limit*1.e6f,width);
        if(!known(r,held)){
            std::memset(&held.h,0,sizeof held.h);
            held.bits=civcity::trace(*view,r,lanes,held.h);
        }
        std::memcpy(held.far,r.far,sizeof(float)*lanes);held.made=true;
        here=before;shadeHere=rule;vesperDome=dome;
        if(held.bits!=(1u<<lanes)-1)return false;
        // The bare fraction is the only term that reads colour under a
        // solid city hit. A lift changes the shadow query at the hit. It
        // does not expose a pixel of the old hill. The same applies to
        // the rounded edge and to the mirror contribution on a window
        // with a solid wall behind it. Glass against land sets bare > 0.
        const auto& h=held.h;
        for(int i=0;i<lanes;++i){
            const float t=h.t[i];
            if(!(t>.02f && t<1.e12f && !(h.bare[i]>0.f)))return false;
            if(t+.02f<r.far[i]){
                // Keep the separation in both render and world units.
                if(checkDepth && !(t*1.e-6f<limit.v[i]*.999998f))return false;
            }else{
                // A cut may reach a wall BEHIND the original hill. Only
                // the city trace can establish that it opened this ray.
                // Preserve grazing contacts and ordinary terrain ties.
                if(!((body==0||body==2) && (h.hall[i]>0.f||h.dug[i]>0.f||h.lift[i]>0.f)
                    && t>r.far[i]+.02f && t*1.e-6f>limit.v[i]*1.000002f))return false;
                if(checkDepth && !others.empty())return false;
            }
        }
        return true;
    }
#else
    ;
#endif
    // PERI_CIV_POINTS: lamps smaller than a pixel. The switch belongs to the place in view; `away`: the other places on this body, as points only.
    static bool pointed(const civcity::View& v){const char* p="1";return p&&std::atoi(p)==1;}
    // The air at the eye depends on the place of the eye, the clock and the weather alone. The first call of a picture makes it, the others take it.
    static std::shared_ptr<const Weather> mediumOf(const Camera& c,int body){
        struct Kept {std::array<double,20> key;std::once_flag once;std::shared_ptr<const Weather> air;};static std::mutex door;static std::shared_ptr<Kept> held[8];static unsigned next=0;const V k_=key(),s_=sunlight();const auto& f_=atmosphere::fields[0];
        const std::array<double,20> mine{{c.nearEye[0],c.nearEye[1],c.nearEye[2],c.preciseTime(),double(body),k_.x.v[0],k_.y.v[0],k_.z.v[0],s_.x.v[0],s_.y.v[0],s_.z.v[0],ephemeris::solarTime(c.preciseTime()),ephemeris::solarSpeed(),double(ephemeris::body()),
            double(f_.active),double(f_.previousActive),double(synoptic::circulation.revision),double(synoptic::hydrometeors.revision),double(geo::transport::Wind::version()),double(pelagic::Eclipse::epoch)}};
        std::shared_ptr<Kept> mine_;{std::lock_guard<std::mutex> hold(door);for(const auto& q:held)if(q&&q->key==mine){mine_=q;break;}if(!mine_){mine_=std::make_shared<Kept>();mine_->key=mine;held[next++&7]=mine_;}}
        std::call_once(mine_->once,[&]{const double r=std::sqrt(c.nearEye[0]*c.nearEye[0]+c.nearEye[1]*c.nearEye[1]+c.nearEye[2]*c.nearEye[2]);
            mine_->air=std::make_shared<const Weather>(geo::skylight::medium(body,geo::shadeworld::D{c.nearEye[0]/r,c.nearEye[1]/r,c.nearEye[2]/r},(r-double(geo::planets[body][0]))*1.e6,c.preciseTime()));});
        return mine_->air;}
    // PERI_CIV_LANDSTEPS: the ground under a town seen from above 105 km, found with this many steps. See put-home.py.
    static float landFrom(){static const float n=[]{const char* q=std::getenv("PERI_CIV_LANDFROM");return q?std::max(7000.f,float(std::atof(q))):105000.f;}();return n;}      // see put-low.py
    static int landSteps(){static const int n=[]{const char* q=std::getenv("PERI_CIV_LANDSTEPS");return q?std::max(0,std::min(64,std::atoi(q))):0;}();return n;}
    settled::Town settled;      // what the weather leaves on this town
    std::shared_ptr<const geo::Frame> homeGround;float homeShift[3]{},homeAbove=0;
    // Once for each town, each under its own lock.
    static std::shared_ptr<const geo::Frame> groundOf(int number,int body,const double (&m)[3],double far,const Camera& c){
        struct Slot {std::once_flag once;std::shared_ptr<const geo::Frame> it;};static std::map<int,Slot> kept;Slot& mine=Lamps::ofPlace(kept,number);
        std::call_once(mine.once,[&]{Camera lens=c;for(int k=0;k<3;++k)lens.nearEye[k]=m[k]/far*(far+6000.)*1.e-6;lens.tanHalf=.55f;lens.h=1080;auto made=std::make_shared<geo::Frame>();made->camera(body,lens);mine.it=made;});return mine.it;
    }
    void homeOf(const Camera& c){
        homeGround=nullptr;if(!landSteps()||!view||body<0||body>4||body==1||c.nearBody!=body)return;int b=0;double m[3],half=0;if(!civcity::placeAt(civcity::numberOf(*view),b,m,half)||b!=body)return;
        const double far=std::sqrt(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]),eye=std::sqrt(c.nearEye[0]*c.nearEye[0]+c.nearEye[1]*c.nearEye[1]+c.nearEye[2]*c.nearEye[2]),radius=geo::planets[body][0]*1.e6;if(!(far>0)||!(eye*1.e6-radius>landFrom()))return;
        const auto frame=groundOf(civcity::numberOf(*view),body,m,far,c);
        homeGround=frame;for(int k=0;k<3;++k)homeShift[k]=float((c.nearEye[k]/eye-m[k]/far)*radius);homeAbove=float(eye*1.e6-radius-frame->scalarHeight*1.e6);
    }
    F groundUnder(const geo::Frame& f,V d,F width,F pixel,F depth,Held& held)const{
        here=body;vesperDome=skyOwn;shadeHere=shade;civcity::Rays r;pack(r,d,depth*1.e6f,width);if(held.made&&!std::memcmp(held.far,r.far,sizeof(float)*lanes))return depth;      // traced before the ground was looked for
        pack(r,d,depth*1.e6f+4000.f,width);std::memset(&held.h,0,sizeof held.h);const unsigned bits=held.bits=civcity::trace(*view,r,lanes,held.h);std::memcpy(held.far,r.far,sizeof(float)*lanes);held.made=true;if(!bits)return depth;
        alignas(64) float on[civcity::most]{};for(int i=0;i<lanes;++i)on[i]=bits>>i&1?1.f:0.f;
        const geo::Ray ray(f,d,pixel);const F down=0.f-ray.cosine;const geo::Frame& own=*homeGround;const V shift(homeShift[0],homeShift[1],homeShift[2]);
        // A ray past the limb has no ground distance. Check it before
        // forming the squared radial distance, even in a packet with
        // other rays that did hit the town. Keep its original depth.
        const F distance=depth*1.e6f;
        const auto candidate=(take(on)>.5f)&(down>.1f)&(distance>0.f)&(distance<1.e9f);
        if(!any(candidate))return depth;
        F x=sel(candidate,distance,F(0.f));
        const auto over_=[&](const geo::Point& at,F wide){const V q=at.dp+shift;return F(homeAbove)+at.delta-geo::evaluate<false>(own,q,sqrtF(dot(q,q)+F(3.6e7f)),wide).bed;};
        geo::Point p=ray.at(x);F g=over_(p,ray.footprint(x));
        const F use=sel(candidate&(g<1500.f)&(g>-1500.f),F(1),F(0));if(!any(use>.5f))return depth;
        F a=x,b=x,over=1.f,below=-1.f,hasOver=0.f,hasBelow=0.f,moving=use;const F slant=hi(.1f,down);
        for(int k=0;k<landSteps();++k){
            const F cell=ray.footprint(x);moving=sel(absF(g)<lo(F(.05f),cell*.1f),F(0),moving);if(!any(moving>.5f))break;
            const F out=sel(g>0.f,F(1),F(0));a=sel(out>.5f,x,a);over=sel(out>.5f,g,over);hasOver=hi(hasOver,out);b=sel(out>.5f,b,x);below=sel(out>.5f,below,g);hasBelow=hi(hasBelow,1.f-out);
            const F between=a+(b-a)*hi(.1f,lo(.9f,over/hi(.001f,over-below)));
            const F single=sel(out>.5f,x+hi(g*.7f/slant,cell*.1f),x-hi(absF(g)*1.3f/slant,cell*.1f));
            x=sel(moving>.5f,sel((hasOver>.5f)&(hasBelow>.5f),between,single),x);
            p=ray.at(x);g=over_(p,ray.footprint(x));
        }
        return sel(use>.5f,x*1.e-6f,depth);
    }
    // What groundUnder() found, seen only as far as the ground: the nearest wall in front of it stays the nearest, one behind it is gone.
    static void upTo(V d,F width,F ground,Held& held){
        civcity::Rays r;pack(r,d,ground*1.e6f,width);for(int i=0;i<lanes;++i)if(!(held.h.t[i]<r.far[i]))held.bits&=~(1u<<i);
        std::memcpy(held.far,r.far,sizeof(float)*lanes);
    }
    void first(const geo::Frame& f,const geo::Horizon* horizon,V d,F width,F pixel,V& color,F& depth,Held& held,bool refine=false)const{
        if(homeGround&&f.altitude>landFrom()){
            const F ground=groundUnder(f,d,width,pixel,depth,held);F mine=ground;upTo(d,width,ground,held);bodies(f,horizon,d,width,pixel,color,mine,held,refine);
            if(dots)points(*view,clearAir,d,width,color,ground,mine,held.bits,false,false);
            depth=sel(mine<ground,mine,depth);return;
        }
        if(!dots){bodies(f,horizon,d,width,pixel,color,depth,held,refine);return;}
        const F land=depth;bodies(f,horizon,d,width,pixel,color,depth,held,refine);points(*view,clearAir,d,width,color,land,depth,held.bits,false,false);
    }
    // all: whatever stands behind the lamp, in one go
    static void points(const civcity::View& v,const std::shared_ptr<const Weather>& medium,V d,F width,V& color,F land,F depth,unsigned bits,bool late,bool all){
        civcity::Rays r;pack(r,d,lo(1.e9f,land*1.e6f),width);alignas(64) float add[3][civcity::most]{},back[civcity::most]{},metres[civcity::most]{};give(back,all?F(1.e30f):lo(1.e9f,depth*1.e6f));
        if(!civcity::points(v,r,lanes,bits,back,late,add,metres))return;
        V more=take(add)*civcity::riseOf(v);
        if(late&&medium){                                               // the engine's own air from the eye to the lamp: what is left of white minus what is left of black
            const F far=hi(1.e-6f,take(metres)*1.e-6f);V white(1.f),black(0.f);medium->apply(d,far,width,white,0.f,nullptr,nullptr,0,0,1.f);medium->apply(d,far,width,black,0.f,nullptr,nullptr,0,0,1.f);
            const V left=white*white-black*black;more=V(more.x*sat(left.x),more.y*sat(left.y),more.z*sat(left.z));
        }
        color=sel((more.x+more.y+more.z)>0.f,foliage::display(color*color+more),color);
    }
    static std::FILE* telling(){static std::FILE* const f=[]{const char* q=std::getenv("PERI_CIV_RAWFAR");return q&&*q?std::fopen(q,"wb"):nullptr;}();return f;}
    bool farther()const{return !away.empty()||!abroad.empty()||telling();}
    // Called just before the air of world `id` is put over the pixel, far worlds first, `nearest` last: town light as it leaves the ground. See put-under.py.
    void under(int id,int nearest,unsigned& given,V d,F width,V& color,F depth)const{
        if((abroad.empty()&&away.empty())||given>>31)return;
        static const std::shared_ptr<const Weather> later;
        if(id!=nearest){if(!abroad.empty())beyond(d,width,color,depth,given,id,false);given|=1u<<id;return;}
        if(!abroad.empty())beyond(d,width,color,depth,given,-1,false);
        const int was=here;
        for(size_t i=0;i<away.size();++i){const auto& v=away[i];const auto& q=cones[i];if(q[3]>-1.5f&&!any(d.x*q[0]+d.y*q[1]+d.z*q[2]>q[3]))continue;here=civcity::bodyOf(*v);points(*v,later,d,width,color,depth,depth,0,true,true);}
        here=was;given|=1u<<31;
    }
    void distant(V d,F width,V& color,F depth,unsigned given=0)const{
        if(!abroad.empty()&&!(given>>31))beyond(d,width,color,depth,given);
        if(!(given>>31))for(size_t i=0;i<away.size();++i){const auto& v=away[i];const auto& q=cones[i];if(q[3]>-1.5f&&!any(d.x*q[0]+d.y*q[1]+d.z*q[2]>q[3]))continue;here=civcity::bodyOf(*v);points(*v,clearAir,d,width,color,depth,depth,0,true,true);}
        if(std::FILE* to=telling()){
            const F far=lo(1.e9f,depth*1.e6f);V white(1.f),black(0.f),left(0.f);if(clearAir){clearAir->apply(d,hi(1.e-6f,far*1.e-6f),width,white,0.f,nullptr,nullptr,0,0,1.f);clearAir->apply(d,hi(1.e-6f,far*1.e-6f),width,black,0.f,nullptr,nullptr,0,0,1.f);left=white*white-black*black;}
            const V all=color*color;float out[lanes][13];for(int i=0;i<lanes;++i){const float q[13]={eyeAt[0],eyeAt[1],eyeAt[2],d.x.v[i],d.y.v[i],d.z.v[i],all.x.v[i],all.y.v[i],all.z.v[i],far.v[i],left.x.v[i],left.y.v[i],left.z.v[i]};std::memcpy(out[i],q,sizeof q);}
            static std::mutex one;std::lock_guard<std::mutex> hold(one);std::fwrite(out,sizeof out,1,to);
        }
    }
    IN_NEWCITY void bodies(const geo::Frame& f,const geo::Horizon* horizon,V d,F width,F pixel,V& color,F& depth,Held& held,bool refine)const
#ifdef PART_NEWCITY
    {
        here=body;vesperDome=skyOwn;shadeHere=shade;civcity::Rays r;pack(r,d,depth*1.e6f,width);
        if((!held.made||std::memcmp(held.far,r.far,sizeof(float)*lanes))&&!known(r,held)){std::memset(&held.h,0,sizeof held.h);held.bits=civcity::trace(*view,r,lanes,held.h);}
        civcity::Hits& h=held.h;const unsigned bits=held.bits;
        if(refine)solveBeams(*view,d,width,color,depth,h,bits);
        if(!bits)return;
        alignas(64) float on[civcity::most];
#if defined(__AVX512F__)
        static_assert(lanes==16 && civcity::most==16);
        const Mask hits=Mask(bits);
        give(on,mask(F(1),hits));
        if(!all(hits)){
            give(h.flat[1],sel(hits,take(h.flat[1]),F(1)));
            give(h.normal[1],sel(hits,take(h.normal[1]),F(1)));
            give(h.edge[1],sel(hits,take(h.edge[1]),F(1)));
            give(h.height,sel(hits,take(h.height),F(home()==0?7790.f:0.f)));
            give(h.rough,sel(hits,take(h.rough),F(1)));
            give(h.t,sel(hits,take(h.t),F(100)));
        }
#else
        for(int i=0;i<civcity::most;++i){on[i]=bits>>i&1?1.f:0.f;if(!on[i])h.flat[1][i]=h.normal[1][i]=h.edge[1][i]=1.f,h.height[i]=home()==0?7790.f:0.f,h.rough[i]=1.f,h.t[i]=100.f;}
#endif
        const auto seen=take(on)>.5f;const F t=take(h.t);
        F shelter(0);civwash::sheltered(h.rough,shelter);
        if(foot){                                                       // the wet foot of what stands in the water: darker, smoother
            const F wet=foot->damp(d*t,t*width,bits)*(1.f-shelter);
            if(any(wet>0.f)){const F slime=.26f*smooth(.55f,1.f,wet);constexpr float film[3]={.034f,.036f,.027f};for(int k=0;k<3;++k)give(h.colour[k],mix(take(h.colour[k])*(1.f-wet*(.40f+.03f*float(k))),F(film[k]),slime));give(h.rough,mix(take(h.rough),lo(take(h.rough),F(.17f)),wet));}
        }
        // Mountains and the gorge's own walls: the engine's shadow and openness at this point in the air.
        landFrame=&f;geo::Ray ray(f,d,pixel);const geo::Point point=ray.at(t);geo::Intersection contact{};
        const V shift=take(h.shift);contact.dp=point.dp+shift;contact.up=norm(V(f.up)+point.dp*(1/f.r));contact.field.bed=point.delta+f.clearance+dot(shift,contact.up);contact.coverage=F(1);contact.t=t*1.e-6f;
        bool landKnown=false;F landKept(0);const auto landHere=[&]()->F{if(!landKnown){landKept=geo::evaluate<false>(f,point.dp,t,ray.footprint(t)).bed;landKnown=true;}return landKept;};      // the height of the land here, asked once
        F lift=take(h.lift);const F dug=mask(take(h.dug),seen);
        if(any(dug>0.f)){const F ground=landHere();lift=sel(dug>0.f,hi(F(0),ground-(point.delta+f.clearance)),lift);}      // the hill that stood here must not shadow what stands in its place
        contact.field.bed=contact.field.bed+lift;bool cutHere=false;geo::Intersection cutSecond{},cutOpen{};
        F rimMain(1),rimSecond(1);if(cutland::now&&cutland::now->body==f.id){     // civ-cut-land.hpp: what stands in a cut asks the land's shadow where the way to each sun leaves the cuts
            const F height=point.delta+f.clearance,asked=mask(F(1),seen);cutSecond=cutOpen=contact;F inCut(0);
            const auto reached=[&](int k){F q=hi(hi(take(k?h.second:h.main),take(k?h.edgeSecond:h.edgeMain)),take(k?h.paneSecond:h.paneMain));for(int j=0;j<3;++j)q=hi(hi(q,hi(take(h.bounce[k][j]),take(h.mirrorLit[k][j]))),hi(take(h.sunIn[k][j]),take(h.paneLit[k][j])));return q>0.f;};      // where this sun gives no light, straight or thrown back, its shadow changes nothing
            const auto out=[&](geo::Intersection& to,V sun,F& rim,int which){
                F in(0);const V way=cutland::clear(d*t,take(h.flat),sun,asked,in);inCut=hi(inCut,in);const auto on=in>.5f;if(!any(on))return false;
                const V at=point.dp+way;to.dp={sel(on,at.x,to.dp.x),sel(on,at.y,to.dp.y),sel(on,at.z,to.dp.z)};const auto lit=on&reached(which);if(any(lit)){const F reach=ray.footprint(t),over=geo::evaluate<false>(f,at,t,reach).bed-(height+dot(way,contact.up));rim=sel(lit,1.f-smooth(0.f,1.f,over/(.02f+.006f*sqrtF(dot(way,way))+reach)),F(1));if(!horizon&&any(lit&(rim>0.f)))rim=rim*sel(lit,cutland::beyond(f,at,d*t+way,height+dot(way,contact.up)+hi(F(0.f),over),sun,t,reach,mask(F(1.f),lit&(rim>0.f))),F(1));}to.field.bed=sel(on,height+hi(lift,dot(way,contact.up)),to.field.bed);return true;};
            cutHere=out(cutSecond,sunlight(),rimSecond,1);if(cutHere)out(contact,key(),rimMain,0);
            if(cutHere){const F ground=landHere();cutOpen.field.bed=sel(inCut>.5f,hi(cutOpen.field.bed,ground),cutOpen.field.bed);}      // the open sky is asked at the place itself, on top of the land that is gone
        }
        std::optional<geo::terrestrial::Column> soilHere;if(home()==0&&(settled.on||bounceLight::on()))soilHere=geo::terrestrial::sample(contact.up);      // the land's own state at this spot
        if(settled.on)settled::lie(h,settled,f,contact,d*t,t*width,point.delta+f.clearance-landHere(),soilHere?&*soilHere:nullptr,seen);
        const V face=take(h.flat);V toward=take(h.toward);
        F main=take(h.main),second=take(h.second),open=take(h.sky),landMain=1.f,landSecond=1.f,landOpen=1.f,upper=take(h.skySeen),lower=take(h.landSeen);const F free=upper;
        static thread_local foliage::Field field;lightAt(field,contact.up,take(h.height),seconds,eclipse,t*width);hallLight(field,hall.day);
        {static const int off=[]{const char* q="0";return q?std::atoi(q):0;}();if(off&1)field.primary=false;if(off&2)field.warm=false;}      // for tests only: 1 main sun, 2 second sun off on built things
        static std::FILE* const note=[]{const char* q=std::getenv("PERI_CIV_LIGHT");return q?std::fopen(q,"w"):nullptr;}();      // light before the film, for measuring
        if(horizon){
            // The hall replaces contact visibility at its exit. Above ground,
            // keep each ray that can receive direct, reflected or window light.
            // Bed and snow shaders can read sunlight even without a lit field.
            const F live=take(on);
            const auto inHall=take(h.hall)>0.f;
            const bool beds=home()==0&&rooted.source;
            const auto beam=[&](int k){
                if(note)return live;      // the diagnostic also reports unlit directions
                if(!(k?field.warm:field.primary)&&!beds&&(k||home()!=4))return F(0);
                F q=absF(k?second:main);
                if(all(q>0.f))return live;
                q=hi(q,hi(absF(take(k?h.edgeSecond:h.edgeMain)),absF(take(k?h.paneSecond:h.paneMain))));
                for(int j=0;j<3;++j){
                    const F walls=hi(absF(take(h.bounce[k][j])),absF(take(h.mirrorLit[k][j])));
                    const F glass=hi(absF(take(h.sunIn[k][j])),absF(take(h.paneLit[k][j])));
                    q=hi(q,hi(walls,glass));
                }
                return mask(live,q>0.f);
            };
            const F use[2]={beam(0),beam(1)};
            // A hill can hide sky, including its mirror image. Sky in a cut
            // comes from the original point on top of the removed land.
            F sky=hi(absF(open),absF(upper));
            if(!all(sky>0.f)){
                sky=hi(sky,hi(absF(take(h.mirror)),absF(take(h.paneMirror))));
                sky=hi(sky,hi(absF(toward.x),hi(absF(toward.y),absF(toward.z))));
            }
            sky=note?live:mask(live,sky>0.f);
            const F outside=sel(inHall,F(0),use[0]);
            const bool wantsSun=any(outside>0.f),wantsSky=any(sky>0.f);
            if(wantsSun&&wantsSky&&!cutHere){
                contact.coverage=hi(outside,sky);
                const auto land=geo::shadeworld::query(f,contact,horizon);
                landMain=land.vis;landOpen=land.open;
            }else{
                if(wantsSun){
                    contact.coverage=outside;
                    landMain=geo::shadeworld::sunOnly(f,contact,horizon);
                }
                if(wantsSky){
                    auto& top=cutHere?cutOpen:contact;
                    top.coverage=sky;
                    landOpen=geo::shadeworld::skyOnly(f,top,horizon);
                }
            }
            open=open*landOpen;toward=toward*landOpen;upper=upper*landOpen;
            auto& other=cutHere?cutSecond:contact;
            other.coverage=sel(inHall,F(0),use[1]);
            if(any(other.coverage>0.f))landSecond=geo::shadeworld::sunOnly(f,other,horizon,1);
            contact.coverage=F(1);      // bed sampling and the lower hemisphere keep their original receivers
            landMain=landMain*rimMain;landSecond=landSecond*rimSecond;
            if(any(inHall&seen))for(int k=0;k<2;++k){
                const F asked=mask(use[k],inHall);
                if(!any(asked>0.f))continue;
                const V way=take(h.leave[k]);geo::Intersection out_=contact;out_.dp=point.dp+way;out_.field.bed=point.delta+f.clearance+dot(way,contact.up);
                const F above=geo::evaluate<false>(f,out_.dp,t,ray.footprint(t)).bed-out_.field.bed;
                out_.coverage=sel(above>.05f,F(0),asked);
                F lit_(0);
                if(any(out_.coverage>0.f))lit_=sel(above>.05f,F(0),geo::shadeworld::sunOnly(f,out_,horizon,k));
                (k?landSecond:landMain)=sel(inHall,lit_,k?landSecond:landMain);
            }
        }
        if(!horizon){landMain=landMain*rimMain;landSecond=landSecond*rimSecond;}
        if(home()==0)writeDome(f,field,hi(7790.f,take(h.height)),seconds);
        const auto suns=[&](const float (&q)[2][3][civcity::most]){
            V sum(0);if(field.primary)sum=sum+field.keyLight*take(q[0])*landMain;if(field.warm)sum=sum+field.red*take(q[1])*landSecond;return sum;
        };
        writePlates(field,contact.up);
        V ground(1.f);static const bool landSun=[]{const char* q="1";return !q||*q!='0';}();
        if(landSun&&shadeRule()>1&&horizon){
            // Both contacts use the same coverage. With no lane asking,
            // lookupEpoch returns the open sky at both ticks. Keep the
            // irradiance ratio below even when the sources are dark.
            const F wants=sel(lower+take(h.aroundLand[0])+take(h.aroundLand[1])+take(h.aroundLand[2])>0.f,F(1),F(0));
            F vis(1.f),open_(1.f);
            if(any(wants>0.f)){
                const F high=hi(F(20.f),point.delta+f.clearance-landHere());
                const V side=norm(cross(contact.up,V(.123f,.871f,.476f))),level=face-contact.up*dot(face,contact.up);const F out=sqrtF(dot(level,level)),turn=smooth(.05f,.3f,out);
                const V way=norm(side*(1.f-turn)+level*(turn/hi(out,F(1.e-4f))));vis=0.f;open_=0.f;
                const F wide_=hi(t,high*.0625f/f.projection);
                for(int k=0;k<2;++k){
                    geo::Intersection far_=contact;far_.coverage=wants;far_.dp=point.dp+way*(high*(k?2.f:.5f)*(k?turn*2.f-1.f:F(1.f)));far_.up=norm(V(f.up)+far_.dp*(1/f.r));
                    far_.t=wide_*1.e-6f;far_.field.bed=geo::evaluate<false>(f,far_.dp,wide_,ray.footprint(wide_)).bed;const auto q=geo::shadeworld::query(f,far_,horizon);vis=vis+q.vis*.5f;open_=open_+q.open*.5f;
                }
            }
            const V top=foliage::positive(field.up),one=field.primary?field.keyLight*sat(dot(contact.up,field.sun)):V(0),two=field.warm?field.red*sat(dot(contact.up,field.amber)):V(0),some=top*open_+(one+two)*vis,all=top+one+two;
            ground=V(some.x/hi(all.x,F(1.e-7f)),some.y/hi(all.y,F(1.e-7f)),some.z/hi(all.z,F(1.e-7f)));
        }
        foliage::Field own;const foliage::Field* ownField=&field;
        if(bounceLight::on()&&home()==0){      // the light from below in the colour of the land or water that lies here
            const auto& c=*soilHere;const V leaf=c.foliage*c.foliage,earth=mix(geo::terrestrial::floorPower(c),leaf,sat(c.crowns));
            const F wet=smooth(.16f,-.35f,landHere()+f.level-7790.f),u1=sat(dot(contact.up,field.sun)),u2=sat(dot(contact.up,field.amber));
            const V one=field.primary?field.keyLight:V(0),two=field.warm?field.red:V(0),top=foliage::positive(field.up);
            const V dry=foliage::saturate(earth)*(one*u1+two*u2+top),sea=bounceLight::water(one*u1,u1,top)+bounceLight::water(two*u2,u2,V(0));
            own=field;own.down=mix(dry,sea,wet);own.rim=foliage::positive(field.rim+(own.down-field.down)*.5f);ownField=&own;
        }
        if(home()==0&&any(take(h.height)>9290.f)){if(ownField==&field){own=field;ownField=&own;}ground=mix(ground,V(1.f),planetlight::apply(own,contact.up,hi(7790.f,take(h.height)),seconds));}
        V bounced=shadeRule()==1?V(0):suns(h.bounce);if(shadeRule()>2)bounced=bounced+field.down*(sat((1.f+dot(field.normal,face))*.5f)*free*(1.f-landOpen));
        const V mirrored=suns(h.mirrorLit),room=suns(h.sunIn);const F mirror=lo(take(h.mirror),landOpen);
        static const bool receive=[]{const char* q="1";return q&&std::strcmp(q,"1")==0;}();
        const auto* local=receive&&lamps&&metropolis::LampScope::current.owner==lamps.get()?&lamps->light:nullptr;
        std::optional<metropolis::LampWanted> lampsFor_;lampsFor_.emplace(seen,17);Lit lit=light(*ownField,h,d,contact.up,take(h.flat),take(h.normal),F(0),lo(main,landMain),lo(second,landSecond),open,mirror,bounced,mirrored,room,face,toward,upper,lower,local,take(on),ground);
        if(home()==0&&rooted.source){
            bedsoil::Contact plot;
            if(plot.trace(rooted,h,r,bits)){
                const auto p=plot.sample(f,contact,d,take(h.normal),face,take(h.height),t*width,
                                         field,lo(main,landMain),lo(second,landSecond),open);
                V returnLight=bounced;
                if(shadeRule()>1)returnLight=returnLight+field.up*take(h.around)+ownField->down*ground*take(h.aroundLand);
                plot.apply(p,d,t,returnLight,local,lit);
            }
        }
        lampsFor_.reset();const F share=mask(take(h.share),seen);
        if(any(share>0.f)){                                             // rounded edge: mix the two lights, never the normals
            const metropolis::LampWanted lampsFor_(share>0.f,18);const V round=take(h.edge);const Lit e=light(*ownField,h,d,contact.up,round,round,take(h.variance),lo(take(h.edgeMain),landMain),lo(take(h.edgeSecond),landSecond),open,mirror,bounced,mirrored,room,face,toward,upper,lower,local,share,ground);
            lit.all=mix(lit.all,e.all,share);lit.main=mix(lit.main,e.main,share);lit.second=mix(lit.second,e.second,share);lit.diffuse=mix(lit.diffuse,e.diffuse,share);
        }
        if(home()==2){const V n=take(h.normal);lit.all=lit.all+take(h.colour)*(1.f-take(h.metal))*glowOf(n,contact.up,take(h.height),seconds)*open;}
        const F pane=mask(take(h.pane),seen);
        if(any(pane>0.f)){                                              // clear glass in front of the hit: only what it mirrors is added here
            civcity::Hits g;std::memset(&g,0,sizeof g);for(int i=0;i<civcity::most;++i)g.rough[i]=.05f,g.t[i]=h.pane[i]>0?h.paneT[i]:100.f;
            const auto held=pane>0.f;const V n=sel(held,take(h.paneN),contact.up);
            const int how_=civcity::glassMirror();if(how_)std::memcpy(g.mirrorAround,h.paneAround,sizeof g.mirrorAround);const metropolis::LampWanted lampsFor_(held,19);const Lit m=light(field,g,d,contact.up,n,n,F(0),lo(take(h.paneMain),landMain),lo(take(h.paneSecond),landSecond),F(0),lo(take(h.paneMirror),landOpen),V(0),how_?suns(h.paneLit):V(0),V(0),n,V(0),F(-1.f),F(-1.f),local,F(0));
            float faces_[civcity::most];for(int i=0;i<civcity::most;++i){faces_[i]=1;if(!how_||i>=lanes||!(h.pane[i]>0))continue;const double c=std::max(.02,std::min(1.,std::abs(double(h.paneN[0][i])*d.x.v[i]+double(h.paneN[1][i])*d.y.v[i]+double(h.paneN[2][i])*d.z.v[i]))),one=(.04+.96*std::pow(1-c,5))*.975;faces_[i]=how_==2?0.f:float((how_==3?1.:civcity::glassBoth(c))/one);}
            lit.all=lit.all+m.all*(pane*take(faces_));
        }
        if(note){
            static std::mutex one;std::lock_guard<std::mutex> hold(one);const V n=take(h.normal),out=lit.all;const V sun=field.keyLight,red=field.red,low=field.down,rim=field.rim,top=field.up,off=field.offAxis(n);
            for(int i=0;i<lanes;++i)if(bits>>i&1){
                std::fprintf(note,"%.6f %.6f %.6f %.3f",d.x.v[i],d.y.v[i],d.z.v[i],t.v[i]);
                for(const V* q:{&out,&n,&top,&rim,&low,&off,&sun,&red})std::fprintf(note," %.5f %.5f %.5f",q->x.v[i],q->y.v[i],q->z.v[i]);
                std::fprintf(note," %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.5f %.5f\n",open.v[i],landOpen.v[i],main.v[i],h.colour[0][i],dot(n,contact.up).v[i],landMain.v[i],second.v[i],landSecond.v[i],h.skySeen[i],h.landSeen[i],h.around[0][i],suns(h.bounce).x.v[i]);
            }
        }
        if(hall.eye!=1.f){F k_(hall.eye);if(hall.hot>0.f){const float raise=1.f-1.f/std::max(1.f,hall.day*hall.eye);const F r_=hi(lit.all.x,hi(lit.all.y,lit.all.z))*F(hall.eye*raise/hall.hot);k_=k_*(F(1.f-raise)+F(raise)/sqrtF(sqrtF(F(1.f)+sq(sq(r_)))));}lit.all=lit.all*k_;lit.main=lit.main*k_;lit.second=lit.second*k_;lit.diffuse=lit.diffuse*k_;}
        const F bare=mask(hi(take(h.bare),F(0.f)),seen);                 // the land behind is lit already: its own soil, grass and shadow. Below 0 it says how wide a piece is, not how much land shows
        const V ours=any(bare>0.f)?sel(bare>0.f,foliage::display(mix(lit.all,color*color,bare)),foliage::display(lit.all)):foliage::display(lit.all);
        auto& flux=foliage::flux;
        const bool shareLight=home()==0&&(geo::Garden::plantedLight()&1);
        if(shareLight&&any(bare>0.f)){
            // A gap in paving transmits already illuminated terrain.
            // Interpolate powers before taking their fractions.
            const V ground=color*color;
            lit.main=mix(lit.main,ground*flux.soilKey,bare);
            lit.second=mix(lit.second,ground*flux.soilWarm,bare);
            lit.diffuse=mix(lit.diffuse,ground*flux.soilSky,bare);
            lit.all=mix(lit.all,ground,bare);
        }
        color=sel(seen,ours,color);depth=sel(seen,t*1.e-6f,depth);
        // Tell the plants what lies behind them here, so that leaves shade walls and streets as they shade soil.
        const auto part=[&](V q){return V(sat(q.x/hi(1.e-6f,lit.all.x)),sat(q.y/hi(1.e-6f,lit.all.y)),sat(q.z/hi(1.e-6f,lit.all.z)));};
        geo::Garden::civReceive(take(on),depth,part(lit.main),part(lit.second),part(lit.diffuse),bare);
        flux.receiverMask=sel(seen,shareLight?flux.receiverMask*bare:F(0),flux.receiverMask);                 // the ground's light field does not describe a wall above it
    }
#else
    ;
#endif
    // Thin layers (rotors, cages, cables), after plants, air and rain: each stands in front of what is there with its own share, in linear light.
    // STAND-IN: they get no haze of their own yet (nothing within 150 m), the whole open sky, no light off walls and no shadow of the land.
    static bool veilAir(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}      // PERI_CIV_VEILAIR=1: each layer behind the air of its own distance; through(color before the film, distance in Mm)
    static bool gasVeil(){static const bool on=[]{const char* q="1";return q&&*q=='1';}();return on;}      // PERI_CIV_GASVEIL=1: inside a gas giant its cloud stands in front of each layer, instead of cutting layers off where it covers 44 %
    void draw(const geo::Frame& f,const geo::Horizon* horizon,V d,F width,F pixel,V& color,F& depth,Held& held)const{
        landFrame=&f;      // for every packet, also one that hits nothing solid: its thin layers come next and are lit by this sky
        if(others.empty()){if(!given(*this))first(f,horizon,d,width,pixel,color,depth,held,true);return;}
        each([&](const City& q,bool main){if(given(q))return;if(main){q.first(f,horizon,d,width,pixel,color,depth,held,true);return;}Held mine;q.first(f,horizon,d,width,pixel,color,depth,mine,true);});
    }
    template<class Air> void veil(V d,F width,V& color,F depth,const Air& through)const{if(others.empty())veilOne(d,width,color,depth,through);else each([&](const City& q,bool){q.veilOne(d,width,color,depth,through);});}
    void air(V d,F width,V& color,F depth)const{if(others.empty())airOne(d,width,color,depth);else each([&](const City& q,bool){q.airOne(d,width,color,depth);});}
    // A ground hit needs both direct masks. Only the plant callback
    // consumes the separate sky sample, immediately after asking for
    // its own distance. Preserve the final sample across task boundaries.
    struct LandSky {
        const City& owner;
        bool first=true;
        mutable bool pending=false;
        unsigned which=0;
        V d{};
        F t{};
    };
    void finishSky(const LandSky& last)const{
        if(!last.pending)return;
        const int before=here;const auto dome=vesperDome;
        std::fill_n(peri::civ::plantSky(),lanes,1.f);
        if(last.which){
            const auto one=[&](const City& town){
                here=town.body;vesperDome=town.skyOwn;
                town.skyAt(last.d,last.t,last.which);
            };
            one(*this);for(const City& town:others)one(town);
        }
        here=before;vesperDome=dome;
    }
    std::array<F,2> ground(V d,F t,F alpha,F width,LandSky* terrain=nullptr)const{
        // Keep the first lookup where it is. It can initialise the sky
        // table for each town belonging to this view.
        if(terrain&&terrain->first){terrain->first=false;terrain=nullptr;}
        if(terrain){terrain->pending=true;terrain->d=d;terrain->t=t;terrain->which=0;}
        else std::fill_n(peri::civ::plantSky(),lanes,1.f);
        auto open=groundOne(d,t,alpha,width,terrain);
        for(const City& q:others){
            const auto more=q.groundOne(d,t,alpha,width,terrain);
            open={open[0]*more[0],open[1]*more[1]};
        }
        here=body;vesperDome=skyOwn;return open;
    }
    template<class Air> void veilOne(V d,F width,V& color,F depth,const Air& through)const{here=body;vesperDome=skyOwn;shadeHere=shade;
        civcity::Rays r;pack(r,d,depth*1.e6f,width);civcity::Veil q[civcity::veilsMost];const int n=civcity::veils(*view,r,lanes,q);if(!n)return;
        const civcity::Chart c=civcity::chart(*view);const V up(c.up[0],c.up[1],c.up[2]);static thread_local foliage::Field field;V all=color*color;const V behind=all;F left(1.f);
        const civcity::Veil* with=nullptr;                      // clouds: a companion entry (metal 3) carries what the next layer mirrors
        for(int k=0;k<n;++k){
            if(gas&&q[k].metal[0]>2.5f){with=&q[k];continue;}
            civcity::Hits h;std::memset(&h,0,sizeof h);std::memcpy(h.t,q[k].t,sizeof h.t);std::memcpy(h.colour,q[k].colour,sizeof h.colour);std::memcpy(h.glow,q[k].glow,sizeof h.glow);std::memcpy(h.rough,q[k].rough,sizeof h.rough);std::memcpy(h.metal,q[k].metal,sizeof h.metal);
            if(gas)gasField(field,d,take(h.t));else{lightAt(field,up,take(q[k].height),seconds,eclipse,take(h.t)*width);if(hall.day!=1.f&&field.primary)for(auto& row:h.glow)for(float& g:row)g*=hall.day;hallLight(field,hall.day);}const V n_=take(q[k].flat);
            F clear(1);V shown(0);
            if(with){
                std::memcpy(h.mirrorAround,with->colour,sizeof h.mirrorAround);clear=take(with->height)-7790.f;
                if(field.primary)shown=shown+take(with->glow)*field.keyLight;if(field.warm)shown=shown+V(take(with->main),take(with->second),take(with->rough))*field.red;with=nullptr;
            }
            const metropolis::LampWanted lampsFor_(take(q[k].share)>0.f,20);const metropolis::VeilAsk thin_(metropolis::VeilAsk::level()>1?hi(all.x,hi(all.y,all.z))*metropolis::VeilAsk::faint()/hi(1.e-6f,take(q[k].share)):F(0));const Lit lit=light(field,h,d,up,n_,n_,F(0),take(q[k].main),take(q[k].second),F(1),clear,V(0),shown,V(0),n_,n_*.6666667f);V own=lit.all*F(hall.eye);if(veilAir()||(gas&&gasVeil())){V film=foliage::display(own);through(film,take(h.t)*1.e-6f);own=film*film;}all=mix(all,own,take(q[k].share));left=left*(F(1.f)-take(q[k].share));
        }
        // In a hall the light of a sunlit shaft of air stays below white: what the thin layers ADD is bounded softly, what stands behind them keeps its share
        if(hall.most>0.f){const V kept=behind*left,added=all-kept;const F r_=hi(added.x,hi(added.y,added.z))*F(1.f/hall.most);all=kept+added*(F(1.f)/sqrtF(sqrtF(F(1.f)+sq(sq(r_)))));}
        color=foliage::display(all);
    }
    // Last thing before the film: light in the air, over land, houses, plants, water and sky alike.
    IN_NEWCITY void airOne(V d,F width,V& color,F depth)const
#ifdef PART_NEWCITY
    {here=body;vesperDome=skyOwn;if(dots)points(*view,clearAir,d,width,color,depth,depth,0,true,false);
        // PERI_CIV_SKY=FILE: brightness of the visible sky before the film, and the light the field gives open ground. For measuring only; draws nothing different.
        static std::FILE* const sky=[]{const char* q=std::getenv("PERI_CIV_SKY");return q?std::fopen(q,"w"):nullptr;}();
        if(sky){
            const civcity::Chart c=civcity::chart(*view);const V up(c.up[0],c.up[1],c.up[2]),all=color*color,k=key(),s=sunlight();foliage::Field f;f.at(up,F(float(c.eye[1])+7790.f),seconds,eclipse,F(1.f));
            const F high=dot(d,up),toMain=dot(d,k),toSecond=dot(d,s),mainHigh=dot(k,up),secondHigh=dot(s,up),clear=F(1.f)-mask(F(1.f),depth<F(farT));const V top=foliage::positive(f.up+f.offAxis(up)),main=f.primary?f.keyLight*sat(mainHigh):V(0),second=f.warm?f.red*sat(secondHigh):V(0);
            static std::mutex one;std::lock_guard<std::mutex> hold(one);
            for(int i=0;i<lanes;++i){
                std::fprintf(sky,"%.3f %.0f %.5f %.5f %.5f %.5f %.5f",double(seconds),clear.v[i],high.v[i],toMain.v[i],toSecond.v[i],mainHigh.v[i],secondHigh.v[i]);
                for(const V* q:std::initializer_list<const V*>{&all,&top,&f.rim,&f.down,&main,&second})std::fprintf(sky," %.7g %.7g %.7g",q->x.v[i],q->y.v[i],q->z.v[i]);
                std::fputc('\n',sky);
            }
        }
        // PERI_CIV_RAW=FILE: linear light of every pixel before the film, 10 floats each: eye (the city's metres), direction (planet's axes), red green blue, distance in metres (sky: 1e9).
        static std::FILE* const raw=[]{const char* q=std::getenv("PERI_CIV_RAW");return q?std::fopen(q,"wb"):nullptr;}();
        if(raw){
            const civcity::Chart c=civcity::chart(*view);const V all=color*color;const F far=lo(1.e9f,depth*1.e6f);float out[lanes][10];
            for(int i=0;i<lanes;++i){const float q[10]={float(c.eye[0]),float(c.eye[1]),float(c.eye[2]),d.x.v[i],d.y.v[i],d.z.v[i],all.x.v[i],all.y.v[i],all.z.v[i],far.v[i]};std::memcpy(out[i],q,sizeof q);}
            static std::mutex one;std::lock_guard<std::mutex> hold(one);std::fwrite(out,sizeof out,1,raw);
        }
        civcity::Rays r;pack(r,d,lo(1.e9f,depth*1.e6f),width);alignas(64) float add[3][civcity::most]{};if(!civcity::air(*view,r,lanes,add))return;
        const V more=take(add);color=sel((more.x+more.y+more.z)>0.f,foliage::display(color*color+more),color);
    }
#else
    ;
#endif
    std::array<F,2> groundOne(V d,F t,F alpha,F width,LandSky* terrain)const{here=body;vesperDome=skyOwn;                         // our shadow on land and plants
        alignas(64) float a[civcity::most],b[civcity::most],use[civcity::most];civcity::Rays r;pack(r,d,t*1.e6f,width);give(use,alpha);
        unsigned which=0;for(int i=0;i<lanes;++i)which|=unsigned(use[i]>0)<<i;if(!which)return {F(1),F(1)};
        if(terrain)terrain->which=which;
        else skyAt(d,t,which);
        civcity::shadow(*view,r,lanes,which,a,b);return {take(a),take(b)};
    }
    // The stored sky of this place, civ-skystore.hpp: read once per place, by the start (town-tables.hpp) or by the first picture that asks. Null: none.
    const peri::civ::AirTable* storedSky()const{
        if(!peri::civ::SkyStore::folder())return nullptr;
        int b=body;double m[3],half=2e5;bool there=civcity::placeAt(civcity::numberOf(*view),b,m,half);if(!there)there=civcity::middle(m);if(!there)return nullptr;
        const civcity::Chart c=civcity::chart(*view);peri::civ::SkyStore::Site s{b,{m[0],m[1],m[2]},{c.east[0],c.east[1],c.east[2]},{c.up[0],c.up[1],c.up[2]},{c.north[0],c.north[1],c.north[2]},half};
        return peri::civ::SkyStore::of(civcity::numberOf(*view),s,[this](const double* from,const peri::civ::D3* way,const float* far,int count){
            here=body;vesperDome=skyOwn;unsigned hit=0;constexpr int wide=std::min(16,civcity::most);
            for(int k=0;k<count;k+=wide){civcity::Probe p;const int n=std::min(wide,count-k);for(int i=0;i<civcity::most;++i){const int j=k+i%n;for(int e=0;e<3;++e)p.o[e][i]=from[e];p.d[0][i]=way[j].x;p.d[1][i]=way[j].y;p.d[2][i]=way[j].z;p.far[i]=far[j];}
                hit|=(civcity::blocked(*view,p,n)&((1u<<n)-1))<<k;}
            return hit;});
    }
    IN_CITYLIGHT void skyAt(V d,F t,unsigned which)const
#ifdef PART_CITYLIGHT
    {
        // Share of the sky that houses leave free, for the plants' light: stored values, and 64 rays of 80 m, spread by the cosine about the vertical, where none is stored. From 5 cm before the leaf.
        float* sky=peri::civ::plantSky();
        static const bool only=std::getenv("PERI_PLANT_SKY")!=nullptr;      // TRIAL: rays for everything, to compare
        const auto planted=[&](double (&o)[3]){int b=0;double m[3],half=0;if(body!=0||!civcity::middle(o))return false;return !civcity::placeAt(civcity::numberOf(*view),b,m,half)||(b==0&&m[0]==o[0]&&m[1]==o[1]&&m[2]==o[2]);};double o[3]{};
        const peri::civ::AirTable* store=only?nullptr:storedSky();      // worked out once for this place: civ-skystore.hpp
        const bool asks=gas?civcity::middle(o):(peri::civ::PlantSky::active()||only)&&planted(o);
        if(asks||store){
            const civcity::Chart c=civcity::chart(*view);for(int k=0;k<3;++k)o[k]+=c.eye[0]*c.east[k]+c.eye[1]*c.up[k]+c.eye[2]*c.north[k];
            unsigned open=which;
            if(store){const V go(dot(d,V(c.east[0],c.east[1],c.east[2])),dot(d,V(c.up[0],c.up[1],c.up[2])),dot(d,V(c.north[0],c.north[1],c.north[2])));
                for(int i=0;i<lanes;++i)if(which>>i&1){const double m=double(t.v[i])*1e6-.05,p[3]={c.eye[0]+go.x.v[i]*m,c.eye[1]+go.y.v[i]*m,c.eye[2]+go.z.v[i]*m};float q;if(store->read(p,0,1,&q)){sky[i]=q;open&=~(1u<<i);}}}
            if(!asks)open=0;      // no table, no rays before: what the store does not know keeps the whole sky
            if(!only&&!gas)for(int i=0;i<lanes;++i)if(open>>i&1){const double m=double(t.v[i])*1e6-.05;const float q=peri::civ::PlantSky::at({o[0]+d.x.v[i]*m,o[1]+d.y.v[i]*m,o[2]+d.z.v[i]*m});if(q>=0){sky[i]=q;open&=~(1u<<i);}}
            static std::atomic<size_t> asked{0},missed{0};static const bool count=[]{const bool on=std::getenv("PERI_PLANT_COUNT")!=nullptr;if(on)std::atexit([]{std::fprintf(stderr,"PERI_CIV plant sky: %zu points asked, %zu by rays\n",asked.load(),missed.load());});return on;}();
            if(count){asked+=size_t(__builtin_popcount(which));missed+=size_t(__builtin_popcount(open));}
            if(open){
                const auto in=[](V q,const float (&e)[3]){return dot(q,V(e[0],e[1],e[2]));};const V way(in(d,c.east),in(d,c.up),in(d,c.north));int free[civcity::most]{};constexpr int n=peri::civ::PlantSky::rays;
                // Keep exactly the same 64 directions at each unanswered point.
                // The scalar blocked() path also walks the world for each filler
                // lane, so submit only origins which actually need a ray.
                civcity::Probe p{};
                int source[civcity::most],count=0;
                for(int i=0;i<lanes;++i)if(open>>i&1){
                    const double m=double(t.v[i])*1e6-.05;
                    p.o[0][count]=c.eye[0]+way.x.v[i]*m;
                    p.o[1][count]=c.eye[1]+way.y.v[i]*m;
                    p.o[2][count]=c.eye[2]+way.z.v[i]*m;
                    p.far[count]=80.f;source[count++]=i;
                }
                for(int k=0;k<n;++k){
                    const float s=(k+.5f)/n,turn=2.3999632f*k,flat=std::sqrt(s),up=std::sqrt(1.f-s);
                    const float x=flat*std::cos(turn),z=flat*std::sin(turn);
                    for(int i=0;i<count;++i){p.d[0][i]=x;p.d[1][i]=up;p.d[2][i]=z;}
                    const unsigned hit=civcity::blocked(*view,p,count);
                    for(int i=0;i<count;++i)free[source[i]]+=!(hit>>i&1);
                }
                for(int i=0;i<lanes;++i)if(open>>i&1)sky[i]=float(free[i])/n;
            }
        }
    }
#else
    ;
#endif
};
// A town uses the current city's source at every scale. The remote camera
// keeps its local coordinates small, so a nearby window survives an orbital
// zoom. The projected detector footprint always belongs to the original eye.
struct FarOne {
    struct Kept {
        City::CameraKey key;
        std::once_flag once;
        City city;
        civcity::dusk::Suns suns;
        geo::Frame frame;
        decltype(geo::skylight::Dome::forGround(std::declval<geo::Frame&>(),0.)) dome;
        std::shared_ptr<geo::Horizon> horizon;
    };
    int place;
    Vec way;
    float radius,sine,far,near,grow,across,level;
    Camera eye;
    // The prepared town on this world's camera belongs to scene.cpp's
    // enclosing strip and lives through this Remote's last call.
    const City* direct=nullptr;
    std::shared_ptr<Kept> kept;
    City city;

    FarOne(const Camera& q,const civcity::FarTown& t,double spread):place(t.place),eye(q){
        const double l=std::max(1.,std::hypot(t.way[0],t.way[1],t.way[2]));
        const double stand=std::max(1.,std::min(l,64.*t.half));
        double w[3];
        for(int k=0;k<3;++k){
            w[k]=t.way[k]/l;
            eye.nearEye[k]=q.nearEye[k]+w[k]*(l-stand)*1.e-6;
        }
        way={float(w[0]),float(w[1]),float(w[2])};
        far=float(l*1.e-6);near=float(stand*1.e-6);grow=float(l/stand);
        const double pixel=2.*q.tanHalf/q.h;
        radius=float(t.half/l)+2.e-7f;
        sine=radius+float(2.*pixel);
        across=float(2.*t.half/l);
        level=samples::level(float((2.*spread/l)/pixel));
        eye.tanHalf=q.tanHalf*grow;
        if(l>stand){
            // Preserve roll from the detector, including near the poles.
            const auto unit=[](Vec p){
                const float n=std::sqrt(p.x*p.x+p.y*p.y+p.z*p.z);
                return Vec{p.x/n,p.y/n,p.z/n};
            };
            const auto cross_=[](Vec p,Vec q){
                return Vec{p.y*q.z-p.z*q.y,p.z*q.x-p.x*q.z,p.x*q.y-p.y*q.x};
            };
            eye.forward=way;eye.right=unit(cross_(q.up,way));eye.up=unit(cross_(way,eye.right));
            eye.w=eye.h=std::max(16,int(std::ceil(1.5*across/pixel)+2)&~1);
            eye.tanHalf=float(pixel*grow*eye.h*.5);
        }
    }
    bool make(const pelagic::Eclipse& e,float now){
        struct Only {
            int was;
            Only(int p):was(civcity::onlyPlace){civcity::onlyPlace=p;}
            ~Only(){civcity::onlyPlace=was;}
        } only(place);
        const auto mine=City::cameraKey(eye,now);
        {
            static std::mutex door;
            static std::vector<std::shared_ptr<Kept>> held;
            std::lock_guard<std::mutex> hold(door);
            for(size_t i=0;i<held.size();++i)if(held[i]->key==mine){
                kept=held[i];held.erase(held.begin()+std::ptrdiff_t(i));break;
            }
            if(!kept){
                kept=std::make_shared<Kept>();kept->key=mine;
                if(held.size()>=16)held.erase(held.begin());
            }
            held.push_back(kept);
        }
        std::call_once(kept->once,[&]{
            kept->city=City::remote(eye,e,now,kept->suns);kept->city.eclipse=nullptr;
            if(!kept->city)return;
            kept->frame.camera(eye.nearBody,eye);
            if(eye.nearBody!=2){
                kept->dome=geo::skylight::Dome::forGround(kept->frame,eye.preciseTime());
                kept->frame.dome=kept->dome.get();
            }
            kept->horizon=geo::horizonFor(eye,kept->frame,&kept->frame.detector);
        });
        city=kept->city;city.eclipse=&e;return bool(city);
    }
    Mask overlaps(V d,float support)const{
        if(radius>=1.f)return 0xffff;
        const V m(way);const F c=dot(d,m);const V off=d-m*c;
        return (c>0.f)&(dot(off,off)<support*support);
    }
    F density(V d,F width)const{
        if(radius>=1.f)return F(level);
        const V m(way);const F c=dot(d,m);const V off=d-m*c;
        const F a=sat(2.f+(radius-len(off))/hi(width,1.e-12f));
        return mask(level*a*a*(3.f-2.f*a),c>0.f);
    }
    // A child owns one real direction. Test and light it with the very
    // same kit, moving actors, shadow rays, lamps and material as a close view.
    void leaf(const geo::Frame& f,const geo::Horizon* h,V d,F width,F pixel,Mask used,
              V& color,F& depth,const pelagic::Eclipse& eclipse,float now,bool refine){
        Mask inside=used&overlaps(d,radius);
        if(!inside)return;
        const V m(way);
        const F along=dot(d,m);
        const bool shifted=!direct&&grow>1.f;
        const V v=shifted?norm(m*along+(d-m*along)*grow):d;
        const F c=shifted?dot(v,m):along;
        const F limit=shifted?((depth*along-far)+near)/hi(c,1.e-8f):depth;
        inside&=limit>0.f;
        if(!inside)return;
        if(!direct&&!kept)make(eclipse,now);
        if(!direct&&!city)return;
        const City& source=direct?*direct:city;
        const auto& frame=direct?f:kept->frame;
        const auto* horizon=direct?h:kept->horizon.get();
        const auto previous=civcity::dusk::suns();
        if(!direct)civcity::dusk::suns()=kept->suns;
        std::optional<metropolis::LampScope> own;source.alone(own);
        landFrame=&frame;
        City::Held held;
        V seen=color;
        const F asked=sel(inside,limit,F(1.e-6f));
        F stop=asked;
        const float k=shifted?grow:1.f;
        source.first(frame,horizon,v,width*k,pixel*k,seen,stop,held,refine);
        if(!direct)civcity::dusk::suns()=previous;
        color=sel(inside,seen,color);
        const F actual=shifted?(far+(stop*c-near))/hi(along,1.e-8f):stop;
        depth=sel(inside&(stop<asked),lo(depth,actual),depth);
    }
};

// One other world with places in this picture.
struct Remote {
    // What the usual way draws already is not drawn a second time.
    void leave(const City& city){const auto drawn=[&](int n){if(city.view&&civcity::numberOf(*city.view)==n)return true;for(const City& o:city.others)if(o.view&&civcity::numberOf(*o.view)==n)return true;return false;};for(size_t i=towns.size();i--;)if(drawn(towns[i].place))towns.erase(towns.begin()+std::ptrdiff_t(i));}
    // On the camera's own world a town small in the picture gets the same average as one on another world; the wide ones stay with the usual way.
    IN_NEWCITY void share(City& city,const Camera& q)
#ifdef PART_NEWCITY
    {
        city.averaged.clear();
        for(size_t i=towns.size();i--;){
            FarOne& t=towns[i];
            const auto select=[&](const City& candidate){
                if(candidate.view&&civcity::numberOf(*candidate.view)==t.place)t.direct=&candidate;
            };
            select(city);for(const City& c:city.others)select(c);
            if(t.direct&&!(t.level>0.f)){
                towns.erase(towns.begin()+std::ptrdiff_t(i));
            }else if(t.direct)city.averaged.push_back(t.place);
        }
    }
#else
    ;
#endif
    std::vector<FarOne> towns;const pelagic::Eclipse* dark=nullptr;float moment=0;
    IN_NEWCITY bool apart(const Camera& q,const pelagic::Eclipse& e,float now)
#ifdef PART_NEWCITY
    {std::vector<civcity::FarTown> to;const int n=civcity::seenTowns(q,to);if(n<0)return false;right=q.right;up=q.up;forward=q.forward;std::sort(to.begin(),to.end(),[](const auto& a,const auto& b){const auto l=[](const auto& t){return t.way[0]*t.way[0]+t.way[1]*t.way[1]+t.way[2]*t.way[2];};return l(a)>l(b);});for(const auto& t:to)towns.emplace_back(q,t,samples::aperture(t,to));dark=&e;moment=now;return true;}
#else
    ;
#endif
    int body=0;bool turned=false;Vec x,y,z;City city;civcity::dusk::Suns suns;std::vector<std::array<float,4>> balls;      // balls: way to each place and the sine of its radius
    // Made by the first ray that passes one of its towns, in the astronomy of its own world. A strip without such a ray pays nothing.
    std::optional<Camera> later;const pelagic::Eclipse* shadow=nullptr;float clock=0;
    static void ball(std::vector<std::array<float,4>>& to,const Camera& q,const double (&m)[3],double half){const double l=std::sqrt(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]);to.push_back({float(m[0]/l),float(m[1]/l),float(m[2]/l),l<=1.5*half?2.f:float(1.5*half/l+4.*q.tanHalf/q.h+1e-6)});}
    bool wait(const Camera& q,const pelagic::Eclipse& e,float now){std::vector<std::array<double,4>> to;const int n=civcity::seenBalls(q,to);if(n<0)return false;for(const auto& b:to){const double m[3]={b[0],b[1],b[2]};ball(balls,q,m,b[3]);}later=q;shadow=&e;clock=now;return true;}
    void make(){const Camera q=*later;later.reset();city=City::remote(q,*shadow,clock,suns);if(!city)balls.clear();}
    // Sines, not cosines: between the planets a town is a hundred-thousandth of a radian wide, and single numbers near one end far above that.
    void aim(const Camera& q){const auto one=[&](const City& t){int b=0;double m[3],half=0;if(!civcity::placeAt(civcity::numberOf(*t.view),b,m,half))return;double l=0;for(int k=0;k<3;++k){m[k]-=q.nearEye[k]*1e6;l+=m[k]*m[k];}l=std::sqrt(l);balls.push_back({float(m[0]/l),float(m[1]/l),float(m[2]/l),l<=1.5*half?2.f:float(1.5*half/l+4.*q.tanHalf/q.h+1e-6)});};one(city);for(const City& t:city.others)one(t);}
    V turn(V d)const{return turned?V(x)*d.x+V(y)*d.y+V(z)*d.z:d;}
    Vec right,up,forward;
    struct Group {std::vector<size_t> member;};
    std::vector<Group> groups;
    // Overlapping projected outlines must share a detector and a depth
    // test, even when their centres sort in the opposite order.
    void partition(){
        groups.clear();
        for(size_t i=0;i<towns.size();++i){
            const auto touches=[&](size_t k){
                const auto& a=towns[i];const auto& b=towns[k];
                const float x=a.way.x-b.way.x,y=a.way.y-b.way.y,z=a.way.z-b.way.z;
                const float radius=a.sine+b.sine;
                return radius>=1.f||x*x+y*y+z*z<=2.f*radius*radius;
            };
            Group g{{i}};
            for(size_t j=groups.size();j--;){
                const auto& v=groups[j].member;
                if(!std::any_of(v.begin(),v.end(),touches))continue;
                g.member.insert(g.member.end(),v.begin(),v.end());
                groups.erase(groups.begin()+std::ptrdiff_t(j));
            }
            groups.push_back(std::move(g));
        }
    }

    // One world may already have contributed terrain or a foreground object.
    // Keep that receiver available independently to every child.
    struct Receiver {
        V key,warm,sky,bounce;
        F gap,overhead,cool,mask,soil;
        static Receiver get(){
            const auto& f=foliage::flux;
            return {f.soilKey,f.soilWarm,f.soilSky,f.groundBounce,
                    f.standGap,f.overhead,f.cool,f.receiverMask,f.soil};
        }
        void set(F depth)const{
            auto& f=foliage::flux;
            f.soilKey=key;f.soilWarm=warm;f.soilSky=sky;f.groundBounce=bounce;
            f.standGap=gap;f.overhead=overhead;f.cool=cool;f.receiverMask=mask;
            f.soil=soil;f.soilDepth=depth;
        }
        Receiver operator+(const Receiver& b)const{
            return {key+b.key,warm+b.warm,sky+b.sky,bounce+b.bounce,
                    gap+b.gap,overhead+b.overhead,cool+b.cool,mask+b.mask,soil+b.soil};
        }
        Receiver operator*(F s)const{
            return {key*s,warm*s,sky*s,bounce*s,gap*s,overhead*s,cool*s,mask*s,soil*s};
        }
        Receiver lit(V power)const{
            return {key*power,warm*power,sky*power,bounce,gap,overhead,cool,mask,soil};
        }
    };
    struct Return {
        samples::Return<V,F> front;
        Receiver receiver;
        Return operator+(const Return& b)const{return {front+b.front,receiver+b.receiver};}
        Return operator*(F s)const{return {front*s,receiver*s};}
    };
    IN_NEWCITY void project(const geo::Frame& f,const geo::Horizon* h,V e,F width,F pixel,V& color,F& depth)
#ifdef PART_NEWCITY
    {
        if(groups.empty())partition();
        for(const auto& group:groups){
            Mask active=0;
            for(size_t j:group.member)active|=towns[j].overlaps(e,towns[j].sine);
            if(!active)continue;
            // Only a pixel that can actually touch the smaller place
            // needs its denser quadrature. Neighbouring lanes and a
            // remote town at the other end of a cluster cannot alter it.
            F density(0.f);
            for(size_t j:group.member)density=hi(density,towns[j].density(e,width));
            const V x(right),y(up),z(forward);
            F x0=-.5f,y0=-.5f,dx=1.f,dy=1.f;
            // A subpixel town can fall between every regularly spaced ray.
            // Restrict the quadrature to a conservative perspective bounding
            // box. Its omitted area transmits the background in full.
            if(any(density>0.f)){
                F l=.5f,b=.5f,r=-.5f,t=-.5f;
                const F centre=dot(e,z),step=1.f/hi(width,1.e-12f);
                for(size_t j:group.member){
                    const auto& town=towns[j];
                    const V m(town.way);
                    const float c=dot(m,z).v[0],radius=town.across*.5f;
                    if(!(c>radius)){l=b=-.5f;r=t=.5f;break;}
                    const Mask touches=town.overlaps(e,town.sine);
                    const auto span=[&](V axis,F& low,F& high){
                        const float q=dot(m,axis).v[0]/c;
                        const F u=(centre*q-dot(e,axis))*step;
                        const F half=(radius*(1.f+std::abs(q))/(c-radius))*centre*step;
                        low=sel(touches,lo(low,hi(-.5f,u-half)),low);
                        high=sel(touches,hi(high,lo(.5f,u+half)),high);
                    };
                    span(x,l,r);span(y,b,t);
                }
                const F weight=sat(density);
                x0=-.5f+weight*(l+.5f);y0=-.5f+weight*(b+.5f);
                dx=hi(0.f,1.f+weight*(r-l-1.f));dy=hi(0.f,1.f+weight*(t-b-1.f));
            }
            const F portion=mask(dx*dy,active);
            if(!any(portion>0.f))continue;
            const int was=here,shade=shadeHere;
            const auto before=landFrame;
            const auto dome=vesperDome;const auto open=openSky;
            const Receiver ground=Receiver::get();
            const F soilDepth=foliage::flux.soilDepth;
            const V behind=color*color;
            std::optional<Return> sample;
            for(int n=0;n<=3;++n){
                const F d=absF(density-float(n));
                const Mask used=(d<1.f)&(portion>0.f);
                if(!used)continue;
                const auto read=[&](samples::Cell q){
                    const F u=x0+dx*(q.x+.5f),v=y0+dy*(q.y+.5f);
                    const V direction=e+x*(u*width)+y*(v*width);
                    const Mask middle=(absF(u)+absF(v))<1.e-10f;
                    const F k=sel(middle,F(1),1.f/hi(len(direction),1.e-8f));
                    const V ray=sel(middle,e,direction*k);
                    const F scale=q.side*sqrtF(hi(dx*dy,1.e-12f));
                    ground.set(soilDepth);
                    V seen=color;F stop=depth;
                    for(size_t j:group.member)
                        towns[j].leaf(f,h,ray,width*k*scale,pixel*scale,used,seen,stop,*dark,moment,true);
                    const Mask hit=(stop<depth);
                    const V power=seen*seen;
                    const F clear=sel(hit,F(0),F(1));
                    const Return value{{{power-behind*clear,clear},mask(stop,hit)},Receiver::get().lit(power)};
                    return footprint::integrate(value,k*k*k*(q.side*q.side));
                };
                const F a=sat(1.f-d);
                const auto value=samples::integral({0,0,1},n,read).value()*(a*a*(3.f-2.f*a));
                sample=sample?*sample+value:value;
            }
            if(!sample)continue;
            const auto& s=*sample;
            here=was;shadeHere=shade;landFrame=before;vesperDome=dome;openSky=open;
            // Include the complement of the clipped aperture. Averages of
            // normals or unassociated colours would darken partial roof edges.
            const auto front=s.front*portion;
            // A packet of entirely clear children has no surface at all,
            // even if two independent sums of solid angles round apart.
            const F cover=mask(sat(portion-front.light.clear),front.range>0.f);
            const V power=front.light.power+behind*(1.f-cover);
            const Mask changed=(cover>0.f)|(front.light.power.x>0.f)|
                (front.light.power.y>0.f)|(front.light.power.z>0.f);
            color=sel(changed,foliage::display(power),color);
            // Subsequent atmospheric transport uses a continuous
            // apparent distance. Interpolate inverse range, so even a
            // roof against an infinitely distant sky has a finite limit.
            const F surface=front.range/hi(cover,1.e-10f);
            const F receiver=surface*(1.f-cover)+depth*cover;
            depth=sel(cover>0.f,lo(depth,depth*(surface/hi(receiver,1.e-10f))),depth);
            const auto parts=(ground.lit(behind)*(1.f-portion)+s.receiver*portion);
            const V inverse(1.f/hi(power.x,1.e-8f),1.f/hi(power.y,1.e-8f),1.f/hi(power.z,1.e-8f));
            const Receiver restored=parts.lit(inverse);
            const F weight=sel(changed,F(1),F(0));
            (ground*(1.f-weight)+restored*weight).set(sel(cover>0.f,depth,soilDepth));
        }
    }
#else
    ;
#endif

    // The land over there is as coarse as a pixel, the place is not: look a little behind the land, so that the land's own rounding does not swallow streets.
    void draw(const geo::Frame& f,const geo::Horizon* horizon,V d,F width,F pixel,V& color,F& depth){
        if(!towns.empty()){project(f,horizon,turn(d),width,pixel,color,depth);return;}
        const V e=turn(d);bool near=false;for(const auto& q:balls){const V m(q[0],q[1],q[2]);const F along=dot(e,m);const V off=e-m*along;near|=any((along>0.f)&(dot(off,off)<q[3]*q[3]));if(near)break;}if(!near)return;if(later){make();if(!city)return;}
        const int was=here,wasShade=shadeHere;const auto sunsWere=civcity::dusk::suns();civcity::dusk::suns()=suns;std::optional<metropolis::LampScope> own;if(city.others.empty())city.alone(own);V seen=color;const F land=depth;F far=sel(depth<F(farT),depth*(1.f+2.f*width)+F(3.e-5f),depth);City::Held held;const F asked=far;
        city.draw(f,horizon,e,width,pixel,seen,far,held);const auto hit=far<asked;color=sel(hit,seen,color);depth=sel(hit,lo(far,land),land);here=was;shadeHere=wasShade;civcity::dusk::suns()=sunsWere;
    }
};
// Shared incident-light meter for a surface camera among buildings.
// The same eye and motion time can have different astronomical dates.
IN_NEWCITY float eyeShade(const City& city,const Camera& c,const geo::Frame& frame,const pelagic::Eclipse& eclipse)
#ifdef PART_NEWCITY
{
    if(!city||city.gas||city.body!=c.nearBody)return 0.f;
    struct Seen {std::vector<double> key;float value;};static std::mutex gate;static std::vector<Seen> seen;
    std::vector<double> key{c.nearEye[0],c.nearEye[1],c.nearEye[2],c.preciseTime(),
        ephemeris::solarTime(c.preciseTime()),double(c.nearBody),double(civcity::numberOf(*city.view))};
    for(const City& q:city.others)key.push_back(civcity::numberOf(*q.view));
    std::lock_guard<std::mutex> hold(gate);for(const Seen& q:seen)if(q.key==key)return q.value;
    using D=std::array<double,3>;const auto from=[](V q){return D{{double(q.x.v[0]),double(q.y.v[0]),double(q.z.v[0])}};};const auto dot3=[](const D& a,const D& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
    const auto cross3=[](const D& a,const D& b){return D{{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]}};};const auto unit=[&](D a){const double l=1/std::sqrt(dot3(a,a));for(double& q:a)q*=l;return a;};
    static thread_local foliage::Field light;light=foliage::Field{};
    if(city.body==0)light.at(V(frame.up),F(std::max(7790.f,frame.level)),c.time,&eclipse);
    else{
        const int place=here;const auto* land=landFrame;const auto sky=vesperDome;
        here=city.body;landFrame=&frame;vesperDome=city.skyOwn;
        otherWorld(light,V(frame.up),F(frame.level),c.time);
        here=place;landFrame=land;vesperDome=sky;
    }
    const auto bright=[](V a){return double(.2126f*a.x.v[0]+.7152f*a.y.v[0]+.0722f*a.z.v[0]);};
    const D up=unit(from(V(frame.up))),sun[2]={unit(from(light.sun)),unit(from(light.amber))};const double sky=std::max(0.,bright(light.up)),beam[2]={light.primary?bright(light.keyLight)*std::max(0.,dot3(up,sun[0])):0.,light.warm?bright(light.red)*std::max(0.,dot3(up,sun[1])):0.},total=sky+beam[0]+beam[1];
    // Let the night meter take over as local irradiance vanishes.
    const double x=std::clamp(total/.04,0.,1.),day=x*x*(3-2*x);float value=0.f;
    if(day>0){
        const double eye[3]={c.nearEye[0]*1.e6,c.nearEye[1]*1.e6,c.nearEye[2]*1.e6};
        const auto open=[&](const double* e,const D& d,double far){if(civcity::stands(*city.view,e,d.data(),far))return false;for(const City& q:city.others)if(civcity::stands(*q.view,e,d.data(),far))return false;return true;};
        const auto round=[&](const D& m,D& a,D& b){a=unit(cross3(std::abs(m[1])<.9?D{{0,1,0}}:D{{1,0,0}},m));b=cross3(m,a);};
        const auto way=[](const D& m,const D& a,const D& b,double z,double r,double f){D d;for(int k=0;k<3;++k)d[k]=m[k]*z+a[k]*r*std::cos(f)+b[k]*r*std::sin(f);return d;};
        // Points of a level circle of 2 m, the middle counts most, the rim nothing; a point counts only if nothing stands between it and the eye.
        constexpr int points=32,skyRays=3,sunRays=2;D a,b,sa[2],sb[2];round(up,a,b);for(int k=0;k<2;++k)round(sun[k],sa[k],sb[k]);
        double weight=0,seesAll=0,all[2]={},in[2]={};
        for(int p=0;p<points;++p){
            const double q=(p+.5)/points,far=2*std::sqrt(q),w=1-q;const D out=way(up,a,b,0,1,2.399963*p);if(!open(eye,out,far))continue;
            const double e[3]={eye[0]+out[0]*far,eye[1]+out[1]*far,eye[2]+out[2]*far};weight+=w;const int turn=p*37%points;
            for(int j=0;j<skyRays;++j){const int i=j*points+turn;const double z=(i+.5)/(skyRays*points);if(open(e,way(up,a,b,std::sqrt(1-z),std::sqrt(z),2.399963*i),600))seesAll+=w/skyRays;}
            // A cone of 20 degrees round each sun, the middle counts most, its rim nothing: a roof's edge comes in over some metres of walking, without a step.
            for(int k=0;k<2;++k)if(beam[k]>0)for(int j=0;j<sunRays;++j){const int i=j*points+turn;const double z=(i+.5)/(sunRays*points),r=.35*std::sqrt(z),v=w*(1-z)*(1-z);const D d=way(sun[k],sa[k],sb[k],std::sqrt(1-r*r),r,2.399963*i);if(dot3(d,up)<=.01)continue;all[k]+=v;if(open(e,d,600))in[k]+=v;}
        }
        if(weight<=0){if(seen.size()>=16)seen.erase(seen.begin());seen.push_back({key,0.f});return 0.f;}      // the camera inside a wall
        const double sees=seesAll/weight;double got=sky*sees;for(int k=0;k<2;++k)if(beam[k]>0)got+=beam[k]*(all[k]>0?in[k]/all[k]:1.);
        // Use the field's measured lower-hemisphere return as a proxy
        // for blocked directions. This only changes camera sensitivity.
        got+=std::max(0.,bright(light.down))*(1.-sees);
        const double most=2.,less=std::max(0.,-std::log2(std::clamp(got/total,1e-4,1.)));
        value=float(std::exp2(day*most*std::tanh(less/most))-1.);
        static const bool tell=std::getenv("PERI_CIV_CHECK")!=nullptr;if(tell)std::fprintf(stderr,"EYESHADE: time %.4f, open ground %.4f (sky %.4f, suns %.4f %.4f), here %.3f of it, sky seen %.3f, opens by %.3f stops\n",c.preciseTime(),total,sky,beam[0],beam[1],got/total,sees,std::log2(1+value));
    }
    if(seen.size()>=16)seen.erase(seen.begin());seen.push_back({key,value});return value;
}
#else
;
#endif
// DAYLIGHT IN A CLOSED HALL. The scene gives daylight in suns (white in full sun = 1.36, about 130,000 lux) and lamps so that white under 250 lux = 1: one linear picture, two scales, 382 apart. In the open the eye's own opening bridges them.
// In a hall that the sun reaches only by an opening nothing did: 930 lux at noon were shown darker than 60 lux of lamps. For an eye in a closed hall all light of sun and sky on built things is therefore brought to the lamps' scale,
// (x 382), and then EVERYTHING the eye sees there, daylight, lamps, glass, mist and the land behind, is dimmed alike by E = 1/(1+382 y/m), but never so far that sunlight is shown darker than in the open (382 E >= 1, softly): lamps and daylight keep their real ratio. The light of Pelagos on Cinder is left as it was: it is worked out without shadows and would paint hard patches into a shaft at night. y: mean daylight that comes to the eye from 384 fixed directions of the real scene, m: mean of a day picture. Depends on place and time only: same for every look, strip and player. The meter is told how bright the daylight in the hall is now shown (Iris::addLight, a70b), or the eye would open twice at dusk. Both factors go to 1 with the closedness of the room: no line at a door; nothing changes in the open.
IN_NEWCITY HallEye hallScale(const Camera& seenBy,const pelagic::Eclipse& eclipse,F width,F pixel,double closed)
#ifdef PART_NEWCITY
{
    if(closed<=0.)return {};constexpr int rays=384;
    struct Seen {std::array<double,5> key;std::once_flag first;std::mutex door;City city;civcity::dusk::Suns suns;double y[2][rays]{};HallEye value;pieces::Crew crew;};static std::mutex gate;static std::vector<std::shared_ptr<Seen>> seen;
    const std::array<double,5> key{{seenBy.nearEye[0],seenBy.nearEye[1],seenBy.nearEye[2],seenBy.preciseTime(),double(seenBy.nearBody)}};std::shared_ptr<Seen> job;
    {std::lock_guard<std::mutex> hold(gate);for(const auto& q:seen)if(q->key==key&&!q->crew.failed()){job=q;break;}
        if(!job){job=std::make_shared<Seen>();job->key=key;if(seen.size()>=16)seen.erase(seen.begin());seen.push_back(job);}}
    if(job->crew.done())return job->value;
    // A small camera of its own at the same place, always the same way round: neither the direction of the look nor the zoom, the size or the strip of the picture changes the reading.
    Camera c=seenBy;c.w=c.h=64;c.tanHalf=1.;c.forward={1.,0.,0.};c.up={0.,1.,0.};c.right={0.,0.,1.};
    // The first thread asks for the town, each thread draws with its own copy. The last one lets the town go; who comes later finds no piece left.
    std::call_once(job->first,[&]{civcity::dusk::Suns s;City t=City::remote(c,eclipse,c.time,s);t.eclipse=nullptr;for(City& q:t.others)q.eclipse=nullptr;job->suns=s;job->city=std::move(t);});
    City city;{std::lock_guard<std::mutex> hold(job->door);city=job->city;}const civcity::dusk::Suns suns=job->suns;city.eclipse=&eclipse;for(City& q:city.others)q.eclipse=&eclipse;
    auto made=std::make_unique<geo::Frame>();geo::Frame& frame=*made;frame.camera(c.nearBody,c);
    decltype(geo::skylight::Dome::forGround(frame,0.)) dome;if(c.nearBody!=2){dome=geo::skylight::Dome::forGround(frame,c.preciseTime());frame.dome=dome.get();}
    const auto horizonOwn=geo::horizonFor(c,frame,&frame.detector);const geo::Horizon* horizon=horizonOwn.get();
    struct Back {int was=here,shade=shadeHere;civcity::dusk::Suns suns=civcity::dusk::suns();~Back(){here=was;shadeHere=shade;civcity::dusk::suns()=suns;}} back_;
    std::optional<metropolis::LampScope> own;if(city){civcity::dusk::suns()=suns;city.alone(own);}
    const V up=norm(V(frame.up)),side=norm(cross(up,V(.123f,.871f,.476f))),ahead=cross(up,side);constexpr int each=rays/lanes;
    job->crew.run(2*each,[&](int piece){if(!city)return;const int pass=piece/each,i=piece%each*lanes;city.hall={pass?0.f:1.f,1.f};for(City& q:city.others)q.hall=city.hall;
        V d;for(int k=0;k<lanes;++k){const double z=1.-2.*(i+k+.5)/rays,r=std::sqrt(1.-z*z),a=2.399963229728653*(i+k);d.x.v[k]=float(r*std::cos(a));d.y.v[k]=float(z);d.z.v[k]=float(r*std::sin(a));}
        V color(0);F depth(2.e-2f);City::Held held;city.draw(frame,horizon,norm(side*d.x+up*d.y+ahead*d.z),width,pixel,color,depth,held);
        const V back=color*color;for(int l=0;l<lanes;++l){const double y=.2126*back.x.v[l]+.7152*back.y.v[l]+.0722*back.z.v[l];job->y[pass][i+l]=std::isfinite(y)?std::min(y,4.):0.;}
    },[&]{double got[2]={};for(int pass=0;pass<2;++pass)for(double y:job->y[pass])got[pass]+=y;
    const double day=std::max(0.,(got[0]-got[1])/rays),lamps=got[1]/rays,dim=1./(1.+382.*day/.16),back=std::pow(std::pow(382.*dim,4.)+1.,.25)/382.,shut=std::clamp(closed,0.,1.);const HallEye value{float(std::exp(shut*std::log(382.))),float(std::exp(shut*std::log(back))),float(382.*day*back*shut),float(.35*std::min(1.e6,.16/std::max(382.*day*back*shut,1.e-9))),float(.3*std::min(1.e6,.16/std::max(382.*day*back*shut,1.e-9)))};
    job->value=value;std::lock_guard<std::mutex> hold(job->door);job->city=City{};});
    return job->value;
}
#else
;
#endif
}
#ifdef PART_NEWCITY
// The renderer's own land for places that stand on it (moon agent): direction from the body's middle, any length; metres over the body's radius. Only while a place is built, not for rays.
namespace civcity {double landHeight(int body,double x,double y,double z){const double r=std::sqrt(x*x+y*y+z*z);peri::geo::Frame f;f.init(body,x/r,y/r,z/r);return f.scalarHeight*1.e6;}}

// The river's surface at one point beside a moored boat, for civ-city.cpp's fleet: the same evaluation and the same displacement as the picture's, seen from 8 m straight above. One frame per boat is kept, only its clock turns.
extern "C" int periCivWaterAt(const double at[3],const float off[3],double time,float out[5]){
    using namespace peri;struct Key {long long x,y,z;bool operator<(const Key& k)const{return x!=k.x?x<k.x:y!=k.y?y<k.y:z<k.z;}};static std::mutex gate;static std::map<Key,std::unique_ptr<geo::Frame>> known;static std::map<const geo::Frame*,double> tuned;std::lock_guard<std::mutex> hold(gate);
    const double l=std::sqrt(at[0]*at[0]+at[1]*at[1]+at[2]*at[2]);auto& f=known[Key{std::llround(at[0]*16),std::llround(at[1]*16),std::llround(at[2]*16)}];
    if(!f){f=std::make_unique<geo::Frame>();Camera c{};c.w=1920;c.h=1080;c.tanHalf=.55f;c.time=float(time);c.nearBody=0;for(int k=0;k<3;++k)c.nearEye[k]=at[k]*(1+8/l)*1e-6;c.pos={world[0].pos.x+float(c.nearEye[0]),world[0].pos.y+float(c.nearEye[1]),world[0].pos.z+float(c.nearEye[2])};f->camera(0,c);}
    f->now=float(time);f->exposure=time;f->riverTime=time;f->drift(time);const V up(f->up),p=V(F(off[0]),F(off[1]),F(off[2]))-up*F(8.f);const F t=len(p);const V d=p*(1.f/t);
    geo::Ray ray(*f,d,F(.001f));const geo::Point q=ray.at(t);geo::Surface s=geo::evaluate<true>(*f,q.dp,t,F(.03f));
    const float under=(s.lake.v[0]>0?s.raw-(F(f->low)+s.lake):F(f->level-7790.f)-s.lake+s.raw).v[0];
    if(!(s.riverWet.v[0]>.02f)&&under<-.35f){                        // a lake or the sea: the wave train that lifts the picture's surface
        if(auto& t0=tuned[f.get()];t0!=time){t0=time;f->sea.prepare(at[0]*(1+8/l)*1e-6,at[1]*(1+8/l)*1e-6,at[2]*(1+8/l)*1e-6,time);}
        const V n=norm(up+q.dp*(1/f->r));const auto w=geo::littoral::train(*f,-n,n,q.dp,F(.02f),F(1.f),F(under),s.lake);
        out[0]=w.height.v[0];out[1]=w.gradient.x.v[0];out[2]=w.gradient.y.v[0];out[3]=w.gradient.z.v[0];out[4]=-under;return 1;
    }
    if(!(s.riverWet.v[0]>.02f))return 0;
    const V n=norm(up+q.dp*(1/f->r)),before=s.normal;const F raw=s.raw;geo::brook::displace(*f,q.dp,-n,n,F(8.f),s);const V g=s.normal-before;
    out[0]=(s.raw-raw).v[0];out[1]=g.x.v[0];out[2]=g.y.v[0];out[3]=g.z.v[0];out[4]=s.riverDepth.v[0]>0?s.riverDepth.v[0]:3.f;return 1;
}
extern "C" void periCivHulls(double time,int count,const washtrack::Track* all){
    using namespace peri::civwash;auto f=std::make_shared<Fleet>();f->time=time;f->all.assign(all,all+count);std::lock_guard<std::mutex> hold(fleetGate());auto& q=fleets();for(auto& e:q)if(e->time==time){e=std::move(f);return;}q.push_back(std::move(f));if(q.size()>12)q.erase(q.begin());
}
#endif
