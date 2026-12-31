#pragma once
// earth.hpp   the natural colour and structure of soil and rock on Pelagos, one function for everybody.
// Geology chooses the rock (seven provinces), water, slope, sun and climate make soil, sand, scree and silt out of it.
// Pure: no file, no clock, no camera, no state. The same direction gives the same ground near and far, for all players.
// Works with float alone (makers, servers) and with the engine's packet F (include render/simd.hpp first).
// ALL COLOURS ARE SQUARE ROOTS OF LINEAR REFLECTANCE, like terrestrial::Column. Square them for linear light.
#include <cmath>
namespace peri::earth {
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
                                               // soil is half of the place, half of all others: rivers and wind mix it
    float bedded,bedMetres;                    // 0 massive .. 1 in layers, and how thick one layer is
    float blockMetres,stones,joints,soft;      // size of fallen blocks, stones per ground 0..1, open joints 0..1, rounded 0..1
};
inline constexpr Rock ROCK[PROVINCES]={
    {"grey granite",  {.300f,.277f,.214f},{.385f,.317f,.221f},{.250f,.201f,.134f},{.455f,.415f,.345f},.05f,9.f, 3.0f,.55f,.70f,.25f},
    {"white chalk",   {.620f,.600f,.535f},{.470f,.440f,.365f},{.352f,.297f,.217f},{.640f,.610f,.530f},.75f,1.6f, .50f,.40f,.35f,.45f},
    {"red sandstone", {.330f,.170f,.108f},{.455f,.335f,.196f},{.317f,.209f,.134f},{.450f,.250f,.145f},1.0f,4.0f,1.40f,.35f,.45f,.30f},
    {"black basalt",  {.102f,.102f,.088f},{.152f,.126f,.086f},{.258f,.196f,.127f},{.114f,.112f,.099f},.45f,7.0f, .70f,.85f,.90f,.10f},
    {"ochre clay",    {.360f,.283f,.190f},{.262f,.188f,.128f},{.318f,.253f,.182f},{.460f,.372f,.262f},.35f,2.2f, .15f,.08f,.10f,.95f},
    {"blue slate",    {.222f,.230f,.234f},{.295f,.280f,.240f},{.268f,.220f,.154f},{.275f,.275f,.268f},.95f, .4f, .35f,.75f,.60f,.05f},
    {"yellow loess",  {.480f,.395f,.255f},{.355f,.280f,.170f},{.357f,.282f,.179f},{.530f,.440f,.285f},.20f,3.0f, .10f,.05f,.05f,1.0f},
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
    T basalt=T(0.f);        // 1: this spot is a volcano of its own, not the rock of the region
    T fringe=T(0.f);        // -1..1, any fine noise fixed to the planet: lets two provinces interlock at their border; 0 is fine
};
template<class T> struct Ground {
    Rgb<T> rock,rock2,soil,sand,scree;   // ready for this spot: weathered, wetted, bleached. Square roots of linear reflectance.
    T bedded,bedMetres,blockMetres,stones,joints,soft;
    T moss;                               // 0..1, share of moss or lichen on rock (shade and water); its colour is lichen()
    T weight[PROVINCES];                  // sum 1
};
// Sand that the wind laid comes from a whole country and is nearly all quartz, whatever rock lies below: linear reflectance, from the rules of planets/materials
// for worn grains with a thin coat of iron, yellow where it is cold and redder where it is warm, more of it from clay. Red sandstone sheds the red grains it is made of.
template<class T> inline Rgb<T> blown(const T* weight,T celsius){
    const T warm=smooth(-10.f,30.f,celsius),clay=weight[OCHRE_CLAY],red=weight[RED_SANDSTONE];const float* own=ROCK[RED_SANDSTONE].sand;
    const auto one=[&](float cold,float hot,float clayCold,float clayHot,float stone){const T pale=cold+(hot-cold)*warm;return pale+(clayCold-cold+((clayHot-clayCold)-(hot-cold))*warm)*clay+(stone-pale)*red;};
    return {one(.455f,.445f,.447f,.438f,own[0]),one(.414f,.373f,.379f,.346f,own[1]),one(.325f,.270f,.279f,.239f,own[2])};
}
template<class T> inline Rgb<T> lichen(T dry){return blend(Rgb<T>{T(.470f),T(.480f),T(.375f)},Rgb<T>{T(.56f),T(.55f),T(.43f)},dry);}
// Wet mineral is darker and a little stronger in colour, never a mirror colour of its own.
template<class T> inline Rgb<T> wetted(const Rgb<T>& c,T w){
    T k=T(1.f)-w*.30f,y=c.x*.27f+c.y*.66f+c.z*.07f,s=T(1.f)+w*.18f;
    return {hi(T(.02f),(y+(c.x-y)*s)*k),hi(T(.02f),(y+(c.y-y)*s)*k),hi(T(.02f),(y+(c.z-y)*s)*k)};
}
namespace detail {
template<class T> inline T part(T x){return x-floorF(x);}
template<class T> inline T corner(T x,T y,T z){
    x=part(x*.1031f);y=part(y*.1030f);z=part(z*.0973f);
    T d=x*(z+31.32f)+y*(y+31.32f)+z*(x+31.32f);x=x+d;y=y+d;z=z+d;
    return part((x+y)*z)*2.f-1.f;
}
template<class T> inline T noise(T x,T y,T z,float salt){
    T i=floorF(x),j=floorF(y),k=floorF(z),u=ease(x-i),v=ease(y-j),w=ease(z-k);
    // Only the integer cell and salt enter corner(). Keep one lane's
    // eight results. Reuse them only when every lane is in that same cell.
    // The fractional coordinates and every later material input stay live.
    constexpr bool packet=sizeof(T)==32||sizeof(T)==64;
    struct alignas(64) Cell {float x,y,z,at[8];unsigned salt;bool valid;};
    Cell* fill=nullptr;
    auto first=[](const T& a){float q;__builtin_memcpy(&q,&a,sizeof(q));return q;};
    auto join=[&](T l0,T l1,T h0,T h1){
        l0=l0+(l1-l0)*v;h0=h0+(h1-h0)*v;return l0+(h0-l0)*w;
    };
    if constexpr(packet){
        // The nine fixed salts occupy distinct slots. The full key is
        // checked even on a collision. One KiB per rendering thread.
        static thread_local Cell cells[16]{};
        unsigned tag;__builtin_memcpy(&tag,&salt,sizeof(tag));
        Cell& r=cells[((tag>>18)^(tag>>23))&15u];
        // Floor coordinates are integral. Distinct finite cells differ
        // by at least 1, and unordered comparisons always miss.
        auto same=[](T a,float b){return absF(a-T(b))<.5f;};
        using Bits=decltype(same(i,r.x));
        if(r.valid&&r.salt==tag&&(same(i,r.x)&same(j,r.y)&same(k,r.z))==Bits(-1)){
            auto edge=[&](int p){const T a0(r.at[p]),a1(r.at[p+1]);return a0+(a1-a0)*u;};
            return join(edge(0),edge(2),edge(4),edge(6));
        }
        fill=&r;r.x=first(i);r.y=first(j);r.z=first(k);r.salt=tag;r.valid=true;
    }
    i=i+(611.f+salt);j=j+(613.f+salt*2.f);k=k+(617.f+salt*3.f);
    auto edge=[&](float b,float c,int p){
        T a0=corner(i,j+b,k+c),a1=corner(i+1.f,j+b,k+c);
        if constexpr(packet){fill->at[p]=first(a0);fill->at[p+1]=first(a1);}
        return a0+(a1-a0)*u;
    };
    T l0=edge(0,0,0),l1=edge(1,0,2),h0=edge(0,1,4),h1=edge(1,1,6);
    return join(l0,l1,h0,h1);
}
}
// The seven weights, sum 1. Regions some 200 to 600 km wide, borders a few km wide.
// span is the angular width of a square of equal area. Point samples have span zero.
// Return the ratio of the original to the filtered contact width.
template<class T> inline T provinces(T nx,T ny,T nz,const Spot<T>& s,T* w,T span=T(0.f)){
    using detail::noise;
    // The two finer steps make a border wander by some 5 to 15 km: without them it follows the noise's own grid for 100 km at a time.
    // A cubic value field has variance (26/35)^3/3. Averaging over a square
    // removes (7/13)*width^2 of that variance to first order in cell units.
    // Approximate the retained amplitude and account for the rest at contacts.
    const T area=span*span*(7.f/13.f);
    auto gain=[&](float k){return T(1.f)/sqrtF(T(1.f)+area*(k*k));};
    const T broad=gain(21),local=gain(64),bend=gain(170),fine=gain(430),last=gain(1150);
    T q=noise(nx*170.f,ny*170.f,nz*170.f,41.f)*.10f*bend+noise(ny*430.f,nz*430.f,nx*430.f,43.f)*.09f*fine+noise(nz*1150.f,nx*1150.f,ny*1150.f,47.f)*.06f*last+s.fringe*.035f,a[3];
    for(int k=0;k<3;k++){const float b=float(k)*7.f;a[k]=noise(nx*21.f,ny*21.f,nz*21.f,3.f+b)*broad+noise(nx*64.f,ny*64.f,nz*64.f,5.f+b)*.42f*local+q*(k==1?-1.f:1.f);}
    // seven directions far apart from each other in the space of the three fields
    static constexpr float D[PROVINCES][3]={{.10f,.99f,.10f},{-.93f,.20f,.30f},{.88f,.10f,.47f},{.30f,-.30f,-.91f},{.42f,-.80f,.43f},{-.45f,.35f,-.82f},{-.60f,-.62f,.50f}};
    const T warm=smooth(6.f,20.f,s.celsius),high=smooth(300.f,2200.f,s.metres),old=T(1.f)-s.relief;
    const T bias[PROVINCES]={s.relief*.26f+high*.14f-.04f,old*.08f-high*.10f,s.dry*.20f-.10f,high*.05f-.03f,warm*.16f-high*.22f-.04f,s.relief*.22f-.06f,old*.10f+s.dry*.08f-high*.26f};
    T best(-9.f);
    for(int k=0;k<PROVINCES;k++){w[k]=a[0]*D[k][0]+a[1]*D[k][1]+a[2]*D[k][2]+bias[k];best=hi(best,w[k]);}
    // The two-way quadratic contact has variance (2-pi+2*ln(2))/14^2.
    // Average squared separation of neighbouring D across their common edges
    // is 1.524 for independent bands and 1.669 along the shared (+,-,+) bend.
    auto lost=[](T g){return T(1.f)-g*g;};
    const T field=lost(broad)+(.42f*.42f)*lost(local);
    const T wander=.01f*lost(bend)+.0081f*lost(fine)+.0036f*lost(last);
    const T resolved=T(1.f)/sqrtF(T(1.f)+166.836f*field+182.706f*wander);
    const T sharp=T(14.f)*resolved;
    T sum(0.f);
    for(int k=0;k<PROVINCES;k++){T t=sat((w[k]-best)*sharp+1.f);w[k]=t*t;sum=sum+w[k];}
    for(int k=0;k<PROVINCES;k++)w[k]=w[k]/sum*(T(1.f)-s.basalt)+(k==BASALT?s.basalt:T(0.f));
    return resolved;
}
template<class T> inline Ground<T> ground(T nx,T ny,T nz,const Spot<T>& s,T span=T(0.f)){
    Ground<T> g;provinces(nx,ny,nz,s,g.weight,span);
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
    // the second soil of soluble and of wind-laid ground: clay left over from dissolved chalk, dark steppe earth on loess; in hollows and in large patches
    const T left=smooth(-.40f,.40f,s.hollow*.45f+s.fringe)*(T(1.f)-steep);
    soil=blend(soil,Rgb<T>{T(.545f),T(.385f),T(.265f)},left*g.weight[CHALK]*.72f);
    soil=blend(soil,Rgb<T>{T(.385f),T(.318f),T(.240f)},left*g.weight[YELLOW_LOESS]*.62f);
    soil=blend(soil,c[0],sat(steep*.75f+smooth(0.f,-1.f,s.hollow)*.35f));
    static constexpr float IRON[PROVINCES]={.50f,.42f,0.f,1.f,.55f,.60f,.35f};
    T iron(0.f);for(int k=0;k<PROVINCES;k++)iron=iron+g.weight[k]*IRON[k];
    const T laterite=iron*smooth(13.f,22.f,s.celsius)*smooth(.35f,.70f,damp)*(T(1.f)-smooth(.80f,.98f,damp)*.6f);
    const Rgb<T> red{T(.490f),T(.370f),T(.280f)};
    const T early=g.weight[BASALT]*smooth(13.f,22.f,s.celsius)*smooth(.28f,.60f,damp)*(T(1.f)-smooth(.80f,.98f,damp)*.6f);
    soil=blend(soil,red,hi(laterite*.45f,early*.35f));c[0]=blend(c[0],red,laterite*.34f);c[1]=blend(c[1],red,laterite*.45f);c[3]=blend(c[3],red*T(1.08f),laterite*.45f);
    g.scree=blend(blend(c[0],c[1],T(.25f)),c[2],T(.22f));
    g.scree=g.scree*T(1.05f);                                 // fresh breaks are paler than old faces
    g.rock=wetted(c[0],s.wet);g.rock2=wetted(c[1],s.wet);g.soil=wetted(soil,s.wet);g.sand=wetted(c[3],s.wet);g.scree=wetted(g.scree,s.wet);
    g.moss=sat(smooth(.45f,.95f,T(1.f)-s.dry-s.sunny*.18f+s.wet*.12f))*smooth(-8.f,2.f,s.celsius)*.55f;
    return g;
}
}
