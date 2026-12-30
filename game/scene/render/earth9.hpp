#pragma once
// earth.hpp   the natural colour and structure of soil and rock on Pelagos, one function for everybody.
// Geology chooses the rock (seven provinces), water, slope, sun and climate make soil, sand, scree and silt out of it.
// Pure: no file, no clock, no camera, no state. The same direction gives the same ground near and far, for all players.
// Works with float alone (makers, servers) and with the engine's packet F (include render/simd.hpp first).
// ALL COLOURS ARE SQUARE ROOTS OF LINEAR REFLECTANCE, like terrestrial::Column. Square them for linear light.
#include <cmath>
#include "earth.hpp"
namespace peri::earth9 {
inline float sat(float x){return x<0?0:x>1?1:x;}
inline float lo(float a,float b){return a<b?a:b;}
inline float hi(float a,float b){return a>b?a:b;}
inline float absF(float x){return std::fabs(x);}
inline float floorF(float x){return std::floor(x);}
inline float sqrtF(float x){return std::sqrt(x>0?x:0);}
inline float mix(float a,float b,float t){return a+(b-a)*t;}
inline float ease(float x){return x*x*(3-2*x);}
inline float smooth(float a,float b,float t){return ease(sat((t-a)*(1.f/(b-a))));}

template<class T> struct Rgb {
    T x,y,z;
    Rgb operator+(const Rgb& b)const{return {x+b.x,y+b.y,z+b.z};}
    Rgb operator*(T k)const{return {x*k,y*k,z*k};}
};
template<class T> inline Rgb<T> blend(const Rgb<T>& a,const Rgb<T>& b,T t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};}

enum Province {GRANITE,CHALK,RED_SANDSTONE,BASALT,OCHRE_CLAY,SLATE,YELLOW_LOESS,PROVINCES};
struct Rock {
    const char* name;
    float rock[3],rock2[3],soil[3],sand[3];   // face, second bed or vein, dry mineral soil, sand and silt: linear reflectance
    float bedded,bedMetres;                    // 0 massive .. 1 in layers, and how thick one layer is
    float blockMetres,stones,joints,soft;      // size of fallen blocks, stones per ground 0..1, open joints 0..1, rounded 0..1
};
inline constexpr Rock ROCK[PROVINCES]={
    {"grey granite",  {.300f,.285f,.268f},{.385f,.300f,.255f},{.235f,.195f,.148f},{.455f,.415f,.345f},.05f,9.f, 3.0f,.55f,.70f,.60f},
    {"white chalk",   {.620f,.600f,.535f},{.470f,.440f,.365f},{.400f,.360f,.280f},{.640f,.610f,.530f},.75f,1.6f, .50f,.40f,.35f,.45f},
    {"red sandstone", {.330f,.170f,.108f},{.500f,.355f,.245f},{.330f,.185f,.115f},{.450f,.250f,.145f},1.0f,4.0f,1.40f,.35f,.45f,.30f},
    {"black basalt",  {.070f,.068f,.070f},{.135f,.092f,.074f},{.112f,.084f,.064f},{.092f,.088f,.088f},.45f,7.0f, .70f,.85f,.90f,.10f},
    {"ochre clay",    {.390f,.265f,.125f},{.275f,.150f,.082f},{.350f,.225f,.105f},{.480f,.340f,.175f},.35f,2.2f, .15f,.08f,.10f,.95f},
    {"blue slate",    {.130f,.145f,.166f},{.215f,.212f,.190f},{.185f,.172f,.138f},{.275f,.275f,.268f},.95f, .4f, .35f,.75f,.60f,.05f},
    {"yellow loess",  {.480f,.395f,.255f},{.355f,.280f,.170f},{.410f,.330f,.205f},{.530f,.440f,.285f},.20f,3.0f, .10f,.05f,.05f,1.0f},
};
// What the caller knows about the spot. Defaults: a dry, level, temperate plain.
template<class T> struct Spot {
    T metres=T(100.f);      // above mean water, of the regional land (not of one stone)
    T relief=T(.2f);        // 0 old plain .. 1 young mountains
    T dry=T(.5f);           // 0 always wet .. 1 desert
    T celsius=T(12.f);      // mean temperature here
    T slope=T(0.f);         // tangent of the slope
    T hollow=T(0.f);        // -1 crest, 0 slope, 1 valley floor
    T sunny=T(0.f);         // -1 faces the pole, 1 faces the equator
    T wet=T(0.f);           // 1 at the water's edge or under spray, 0 three wave heights away
    T fringe=T(0.f);        // -1..1, any fine noise fixed to the planet: lets two provinces interlock at their border; 0 is fine
};
template<class T> struct Ground {
    Rgb<T> rock,rock2,soil,sand,scree;   // ready for this spot: weathered, wetted, bleached. Square roots of linear reflectance.
    T bedded,bedMetres,blockMetres,stones,joints,soft;
    T moss;                               // 0..1, share of moss or lichen on rock (shade and water); its colour is lichen()
    T weight[PROVINCES];                  // sum 1
};
template<class T> inline Rgb<T> lichen(T dry){return blend(Rgb<T>{T(.36f),T(.42f),T(.22f)},Rgb<T>{T(.56f),T(.55f),T(.43f)},dry);}
// Wet mineral is darker and a little stronger in colour, never a mirror colour of its own.
template<class T> inline Rgb<T> wetted(const Rgb<T>& c,T w){
    T k=T(1.f)-w*.30f,y=c.x*.27f+c.y*.66f+c.z*.07f,s=T(1.f)+w*.18f;
    return {hi(T(.02f),(y+(c.x-y)*s)*k),hi(T(.02f),(y+(c.y-y)*s)*k),hi(T(.02f),(y+(c.z-y)*s)*k)};
}
// Both palettes use the same province lattice, with independent
// climate and material weights downstream of the interpolation.
namespace detail {
using ::peri::earth::detail::part;
using ::peri::earth::detail::corner;
using ::peri::earth::detail::noise;
}
// The seven weights, sum 1. Regions some 200 to 600 km wide, borders a few km wide.
template<class T> inline void provinces(T nx,T ny,T nz,const Spot<T>& s,T* w){
    using detail::noise;
    T q=noise(nx*170.f,ny*170.f,nz*170.f,41.f)*.10f+s.fringe*.035f,a[3];
    for(int k=0;k<3;k++){const float b=float(k)*7.f;a[k]=noise(nx*21.f,ny*21.f,nz*21.f,3.f+b)+noise(nx*64.f,ny*64.f,nz*64.f,5.f+b)*.42f+q*(k==1?-1.f:1.f);}
    // seven directions far apart from each other in the space of the three fields
    static constexpr float D[PROVINCES][3]={{.10f,.99f,.10f},{-.93f,.20f,.30f},{.88f,.10f,.47f},{.30f,-.30f,-.91f},{.42f,-.80f,.43f},{-.45f,.35f,-.82f},{-.60f,-.62f,.50f}};
    const T warm=smooth(6.f,20.f,s.celsius),high=smooth(300.f,2200.f,s.metres),old=T(1.f)-s.relief;
    const T bias[PROVINCES]={s.relief*.26f+high*.14f-.04f,old*.08f-high*.10f,s.dry*.20f-.10f,high*.05f-.03f,warm*.16f-high*.22f-.04f,s.relief*.22f-.06f,old*.10f+s.dry*.08f-high*.26f};
    T best(-9.f);
    for(int k=0;k<PROVINCES;k++){w[k]=a[0]*D[k][0]+a[1]*D[k][1]+a[2]*D[k][2]+bias[k];best=hi(best,w[k]);}
    T sum(0.f);
    for(int k=0;k<PROVINCES;k++){T t=sat((w[k]-best)*14.f+1.f);w[k]=t*t;sum=sum+w[k];}
    for(int k=0;k<PROVINCES;k++)w[k]=w[k]/sum;
}
template<class T> inline Ground<T> ground(T nx,T ny,T nz,const Spot<T>& s){
    Ground<T> g;provinces(nx,ny,nz,s,g.weight);
    Rgb<T> c[4];for(auto& q:c)q={T(0.f),T(0.f),T(0.f)};
    g.bedded=g.bedMetres=g.blockMetres=g.stones=g.joints=g.soft=T(0.f);
    for(int k=0;k<PROVINCES;k++){
        const Rock& r=ROCK[k];const T w=g.weight[k];const float* from[4]={r.rock,r.rock2,r.soil,r.sand};
        for(int j=0;j<4;j++){c[j].x=c[j].x+w*from[j][0];c[j].y=c[j].y+w*from[j][1];c[j].z=c[j].z+w*from[j][2];}
        g.bedded=g.bedded+w*r.bedded;g.bedMetres=g.bedMetres+w*r.bedMetres;g.blockMetres=g.blockMetres+w*r.blockMetres;
        g.stones=g.stones+w*r.stones;g.joints=g.joints+w*r.joints;g.soft=g.soft+w*r.soft;
    }
    for(auto& q:c)q={sqrtF(q.x),sqrtF(q.y),sqrtF(q.z)};
    // rock: the dry sunny side gets a warm crust, the shaded wet side greys
    const T varnish=s.dry*smooth(-.2f,.8f,s.sunny)*.10f,steep=smooth(.35f,1.1f,s.slope);
    for(int j=0;j<2;j++){c[j]={c[j].x*(T(1.f)+varnish*.25f),c[j].y*(T(1.f)-varnish*.35f),c[j].z*(T(1.f)-varnish)};}
    // soil: humus where water stays, pale crust where it dries out, thin and stony on slopes and crests
    const T damp=sat(T(1.f)-s.dry+s.hollow*.22f-s.sunny*.08f-s.slope*.25f),cold=smooth(4.f,-4.f,s.celsius);
    const Rgb<T> humus{T(.300f),T(.240f),T(.170f)},peat{T(.200f),T(.165f),T(.130f)};
    Rgb<T> soil=blend(c[2],blend(humus,peat,cold*.7f),smooth(.34f,.92f,damp)*.78f);
    soil=blend(soil,c[3],smooth(.30f,.05f,damp)*sat(s.hollow*.6f+.35f)*(T(1.f)-steep)*.55f);
    soil=blend(soil,c[0],sat(steep*.75f+smooth(0.f,-1.f,s.hollow)*.35f));
    g.scree=blend(blend(c[0],c[1],T(.25f)),c[2],T(.22f));
    g.scree=g.scree*T(1.05f);                                 // fresh breaks are paler than old faces
    g.rock=wetted(c[0],s.wet);g.rock2=wetted(c[1],s.wet);g.soil=wetted(soil,s.wet);g.sand=wetted(c[3],s.wet);g.scree=wetted(g.scree,s.wet);
    g.moss=sat(smooth(.45f,.95f,T(1.f)-s.dry-s.sunny*.18f+s.wet*.12f))*smooth(-8.f,2.f,s.celsius)*.55f;
    return g;
}
}
