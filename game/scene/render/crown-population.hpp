#pragma once
// Included in peri::geo after ecology.hpp. The angular density solve is
// independent of the camera. The two forms of each growth habit compete
// for exactly the same branch of the lottery used by the rooted tree.
#include "stature.hpp"
namespace crownPopulation {
template<class T> struct Branches {T pine,fan,rare,pendant,broad;};
// Metres that a common tree has at an age from 0 to 1: saplings in a young patch, giants in an old one. stems: young trees stand
// close and most of them die as the others grow. tallness: mean of the squared height of all stems times age^n.
inline constexpr float SAPLING=1.6f,GROWN=13.5f,CLOSE=1.30f,THINNED=.48f;
inline float tall(float age){return SAPLING+GROWN*age;}
inline float stems(float age){return CLOSE-THINNED*age;}
inline constexpr float squared(int n){return SAPLING*SAPLING/(n+1.f)+2.f*SAPLING*GROWN/(n+2.f)+GROWN*GROWN/(n+3.f);}
inline constexpr float tallness(int n){return CLOSE*squared(n)-THINNED*squared(n+1);}
inline float ease1(float q){q=std::clamp(q,0.f,1.f);return q*q*(3.f-2.f*q);}
inline F ease1(F q){return ease(sat(q));}
template<class T> inline Branches<T> forms(T pine,T broad,T pioneer,T alluvial,T dry,T mature,T frost,T age){
    // Needle-bearing uplands retain wind- and snow-shedding skirts.
    // Open dry ridges select wide, flat-topped fans. A moist pioneer
    // bank instead supports recurved fronds and lowland curtains.
    T frostLine=ease1(1.81f*pine+.83f*frost+.51f*dry-.182f);
    T shade=ease1(4.0f*broad-1.22f);
    T bank=ease1(4.42f*alluvial-2.962f)*(1.f-frost)*(1.f-.61f*pine);
    T springs=bank*ease1(5.5f*pioneer-.37f);
    T open=ease1(1.35f*dry+.71f*pioneer-.63f*alluvial+.24f);
    T old=ease1(1.62f*mature-.475f);
    T coppice=shade*old*(.43f+.57f*bank);
    // Each age dependence is affine. The population integrates it
    // exactly against width squared and again against width x height.
    return {.042f+.806f*frostLine+.106f*(1.f-age),
            .041f+.908f*open,
            .026f+.837f*ease1(.81f*springs+.844f*coppice),
            .047f+.923f*springs,
            .071f+.646f*ease1(.38f+.62f*shade+.31f*dry-.747f*bank)+.211f*(1.f-age)};
}
// Secondary architecture within one allometric guild. Weight two
// competing habits without changing the existing stature lottery or
// consuming another seed. This affine form preserves age covariance.
template<class T> inline T architecture(Branches<T>& p,T exposure){
    T opening=ecology::clamp(exposure);
    T refuge=ecology::clamp(-exposure);
    T follow=1.f-.604f*(opening+refuge);
    p.pine=p.pine*follow+.604f*opening;
    p.broad=p.broad*follow+.604f*opening;
    p.fan=p.fan*(1.f-.59f*(opening+refuge))+.59f*opening;
    p.pendant=p.pendant*(1.f-.381f*(opening+refuge))+.381f*refuge;
    return follow;
}
inline constexpr Vec cast[8]={
    {.916f,.924f,.967f},{1.052f,.954f,.873f},{.873f,.914f,.947f},{.917f,1.083f,1.194f},
    {1.048f,.883f,.748f},{.814f,.941f,1.112f},{1.218f,.937f,.628f},{.871f,.974f,1.148f}
};
inline constexpr float gain[8]={1.246f,1.116f,1.008f,.905f,1.126f,1.159f,.975f,.972f};
inline Vec pigment(int form,float tint){
    const Vec g=cast[form];
    float age=tint-.5f;
    return {g.x*(1.f+.42f*age),g.y*(1.f+.141f*age),g.z*(1.f-.293f*age)};
}
// A root inherits one colour response. Units here are square-root
// reflectance, as in tint() and the branch shader. Wax, chlorophyll,
// carotenoid and anthocyanin responses share the existing physiological
// gradients. Indigo is a speculative lowland analogue on this world.
// The same frequency law is integrated for a whole parent and sampled
// once per tree, independently of form, age, wind and viewing distance.
inline constexpr Vec response[]={
    {1.f,1.f,1.f},       // green
    {.85f,1.11f,1.81f},  // blue wax on cold needles
    {.58f,1.16f,1.35f},  // deep humid evergreen
    {1.15f,1.20f,.74f},  // dry golden woodland
    {1.29f,.85f,.63f},   // bronze scrub
    {1.60f,.64f,.77f},   // red coppice
    {1.20f,.69f,2.18f}   // indigo
};
inline constexpr int families=sizeof(response)/sizeof(response[0]);
template<class T> struct Pool {
    T weight[families];
    T total()const{
        T t=weight[0];
        for(int i=1;i<families;i++)t=t+weight[i];
        return t;
    }
};
template<class T>
inline Pool<T> lineages(T pine,T broad,T pioneer,T soil,T dry,T mature,T latitude,T h){
    T cold=ease1(.011f*pine);
    T shade=ease1(.010f*broad);
    T sun=ease1(.0092f*pioneer);
    T upland=ease1((h-8080.f)*.00116f+.84f*latitude*latitude);
    T humid=ease1(1.95f*soil-.715f);
    T arid=ease1(2.40f*dry-.671f);
    T warm=ease1(1.23f-2.67f*latitude*latitude-(h-8010.f)*.00061f);
    T clear=sun*(1.f-humid)*arid;
    T wet=shade*humid*(1.f-cold);
    T lowland=1.f-upland;
    T green=.171f+1.178f*(1.f-cold)*(1.f-.79f*clear)*(1.f-.73f*wet)
           +.482f*(1.f-mature)*lowland;
    Pool<T> pool{{green,
             .007f+2.42f*cold*(.29f+.71f*upland),
             .009f+1.98f*wet*(.311f+.689f*upland)*mature,
             .008f+2.67f*clear*mature*warm*(.36f+.64f*lowland),
             .007f+1.89f*clear*(1.f-.73f*mature)*(.241f+.759f*upland),
             .004f+2.53f*shade*(1.f-warm)*(.47f+.53f*upland),
             .005f+1.81f*wet*warm*lowland*sun}};
    // Establishment and persistence use the same local fitness.
    // Allow a small independent seed supply at habitat boundaries.
    for(auto& q:pool.weight)q=q*q+.004f;
    return pool;
}
inline uint8_t inherit(const Pool<float>& pool,float quantile){
    float target=quantile*pool.total(),sum=0.f;
    for(int i=0;i<families-1;i++){
        sum+=pool.weight[i];
        if(target<sum)return uint8_t(i);
    }
    return families-1;
}
// PGT2 stores the projected power of recruited stands. The high bit
// travels with the seed in a live tree. Legacy PGT1, CRW1 and old
// explicit shoots keep their original response and lookup tables.
inline constexpr uint8_t ecotype=128;
// The pendent and weeping habits carry a red sheath. Green leaf
// tissue still absorbs red light between those sheaths. In particular
// never multiply the base shoot's warm return by a second, independent
// carotenoid tint. Components are square roots of relative power.
inline constexpr Vec chlorophyll[8]={
    {2.61f,1.29f,1.03f},{1.80f,1.40f,2.21f},{2.88f,1.43f,1.10f},{.81f,1.51f,2.13f},
    {2.31f,1.35f,1.35f},{2.22f,1.36f,1.71f},{2.12f,1.42f,1.72f},{.76f,1.50f,2.03f}
};
inline constexpr Vec ecotypes[families+1]={
    {1.f,1.f,1.f},            // resident
    {.964f,1.000f,1.160f},    // wax bloom
    {.839f,.957f,1.063f},     // shade
    {1.139f,1.006f,.843f},    // carotenoid
    {1.207f,.943f,.872f},     // persistent dry sheath
    {1.200f,.880f,.900f},     // red-brown
    {.960f,.930f,1.080f},     // grey bloom
    {1.080f,1.000f,.720f}     // birch, see birch.hpp
};
template<class T> inline Pool<T> niche(const Pool<T>& p,int form,T exposure){
    constexpr float affinity[4][6]={
        {1.51f,.61f,.48f,.64f,.051f,.12f}, // needle
        {.62f,1.31f,.91f,.8f,.42f,1.24f},  // broad
        {.37f,.71f,1.47f,1.24f,.28f,.61f}, // fan
        {.48f,.63f,.83f,1.14f,1.76f,.42f}  // pendant
    };
    const float* a=affinity[form&3];
    // Shade and frost favour wax. A sun-facing shoulder admits more
    // persistent leaves. Fertile ground retains a resident seed bank
    // even when a specialised colonist is exceptionally competitive.
    T cool=1.f-.72f*exposure,hot=1.f+.77f*exposure;
    return {{.614f+p.weight[0]+.43f*p.weight[5],
        .641f*a[0]*cool*p.weight[1], .681f*a[1]*cool*p.weight[2],
        .417f*a[2]*hot*p.weight[3],  .566f*a[3]*hot*(p.weight[4]+.415f*p.weight[5]),
        .017f*a[4]*p.weight[5],     .025f*a[5]*p.weight[6]}};
}
// Fixed planetary seed rain. Interpolate founder draws in Cartesian
// material coordinates, avoiding any seams between the six root charts.
// Normalising by the sum of squared interpolation weights keeps a cell
// centre as diverse as a corner. The same marginal distribution is then
// used in the continental integral above the dispersal scale.
inline float founder(uint32_t n){
    n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;n^=n>>16;
    return (float((n&1023u)+((n>>10)&1023u)+((n>>20)&1023u))-1534.5f)*(1.f/512.f);
}
inline float seedRain(const double* dir,double radius,double wavelength,uint32_t salt){
    constexpr uint32_t step[3]={0x7ca3ab1du,0xa37e4235u,0xb5297a4du};
    float f[3],variance=1.f;
    for(int k=0;k<3;k++){
        double x=dir[k]*(radius/wavelength);
        int i=int(std::floor(x));
        salt+=uint32_t(i)*step[k];
        float t=ease1(float(x-i));
        f[k]=t;variance*=1.f-2.f*t*(1.f-t);
    }
    auto row=[&](uint32_t h){return founder(h)*(1.f-f[0])+founder(h+step[0])*f[0];};
    auto slab=[&](uint32_t h){return row(h)*(1.f-f[1])+row(h+step[1])*f[1];};
    return (slab(salt)*(1.f-f[2])+slab(salt+step[2])*f[2])/std::sqrt(variance);
}
inline uint8_t recruit(const Pool<float>& p,int form,const double* dir,double radius,uint32_t tree,float aspect){
    // Related founders share a catchment and a shorter dispersal front.
    // The remaining independent draw admits occasional immigrant seeds.
    float catchment=seedRain(dir,radius,148.,0x867fe783u);
    float colony=seedRain(dir,radius,43.,0x636bb641u);
    float pressure=.775f*catchment+.587f*colony+.234f*founder(tree^0x7d0cf419u);
    float rank=.5f+.5f*std::erf(.70710678118f*pressure);
    return ecotype|inherit(niche(p,form,aspect),rank);
}
inline Vec adapt(Vec p,int form,uint8_t family){
    if(family&ecotype){
        Vec reference=cast[form],k=chlorophyll[form],r=ecotypes[family&7u];
        // Bits 3–6 carry 15 hydration levels. Zero is the integral of
        // the seven lineages before local root exposure is applied.
        const unsigned level=(family>>3)&15u;
        if(level)r=community::foliage(r,float(level-1)*(1.f/14.f));
        // Persistent, waxy cohorts keep a tighter spectral spread.
        // Cuticle renewal varies between successive flushes, sharing
        // the actual inherited tint rather than a new spatial draw.
        const float age=(form&3)==3?.61f:form==0||form==4?.49f:.55f;
        return {(reference.x+age*(p.x-reference.x))*k.x*r.x,
                (reference.y+age*(p.y-reference.y))*k.y*r.y,
                (reference.z+age*(p.z-reference.z))*k.z*r.z};
    }
    if(!family)return p;
    Vec f=response[family];
    // Carotenoid-rich forms start amber. Limit the additional red
    // response to keep even their sunlit shoot tips below unit albedo.
    float red=(form&3)==3?1.f+.42f*(f.x-1.f):f.x;
    return {p.x*red,p.y*f.y,p.z*f.z};
}
inline int foliageForm(int form,uint8_t family){return (family&ecotype)&&(family&7u)==7u?5:form;}
inline Vec tint(int form,float hue,uint8_t family=0){
    form=foliageForm(form,family);
    const Vec base[4]={{.122f,.221f,.148f},{.216f,.298f,.118f},{.159f,.271f,.173f},{.412f,.238f,.083f}};
    Vec a=base[form&3],b=adapt(pigment(form,hue),form,family);
    return {a.x*b.x,a.y*b.y,a.z*b.z};
}
// Snow lies on the upper side of the boughs and slides off the needles. What is seen of a crown stays mostly dark: LADEN is the share of snow in its root of reflectance.
inline constexpr float LADEN=.16f;
// What a day makes of the colour of leaves. dry: 0 to 1 thirst, on to 2 leaves that have fallen and bare twigs, below 0 snow on the boughs.
inline constexpr float TWIGS[3]={.330f,.300f,.265f},HELD[3]={.760f,.790f,.820f};
inline Vec senesce(Vec p,float dry){
    if(dry<0.f){const float a=-LADEN*dry;return {p.x+a*(HELD[0]-p.x),p.y+a*(HELD[1]-p.y),p.z+a*(HELD[2]-p.z)};}
    if(dry>1.f){const float a=std::min(1.f,dry-1.f);p=senesce(p,1.f);return {p.x+a*(TWIGS[0]-p.x),p.y+a*(TWIGS[1]-p.y),p.z+a*(TWIGS[2]-p.z)};}
    if(dry<.001f)return p;
    float a=dry*ease1(.17f+(p.y-.76f*p.x-.21f*p.z)*5.f);
    // Without its green a leaf is brown: half again as much red as green, a third as much blue.
    return {p.x+a*((.30f*p.x+.80f*p.y)-p.x),p.y+a*(.90f*p.y-p.y),p.z+a*((.35f*p.z+.30f*p.y)-p.z)};
}
inline Vec albedo(int form,float hue,float seed,float dry,uint8_t family=0){
    form=foliageForm(form,family);
    Vec t=senesce(tint(form,hue,family),dry);
    float s=(.61f+.56f*hue+.163f*seed)*gain[form];
    return {t.x*s,t.y*s,t.z*s};
}
// E[(a+b*drought)^2] for the entire pigment distribution. Integrating
// in reflected power prevents mixing reddish and waxy trees into grey.
struct Color {
    Vec base{},linear{},square{};
    explicit Color(int form,uint8_t family=0){
        form=foliageForm(form,family);
        constexpr int count=32;
        for(int i=0;i<count;i++){
            float hue=(i+.5f)/count;
            Vec a=tint(form,hue,family),b=senesce(a,1.f);
            float mean=.61f+.56f*hue+.163f*.5f;
            float w=(mean*mean+(.163f*.163f/12.f))*gain[form]*gain[form]/count;
            auto sum=[&](float x,float y,float& c,float& d,float& e){
                c+=x*x*w;d+=2.f*x*(y-x)*w;e+=(y-x)*(y-x)*w;
            };
            sum(a.x,b.x,base.x,linear.x,square.x);
            sum(a.y,b.y,base.y,linear.y,square.y);
            sum(a.z,b.z,base.z,linear.z,square.z);
        }
    }
    V at(F drought)const{return V(base)+drought*(V(linear)+V(square)*drought);}
};
struct Palette {
    Color color[8];
    explicit Palette(uint8_t n):color{Color(0,n),Color(1,n),Color(2,n),Color(3,n),
                                    Color(4,n),Color(5,n),Color(6,n),Color(7,n)}{}
};
inline const Palette table[families]={Palette(0),Palette(1),Palette(2),Palette(3),Palette(4),Palette(5),Palette(6)};
inline const auto& colors=table[0].color;
inline const Palette colonists[families]={
    Palette(ecotype),Palette(ecotype+1),Palette(ecotype+2),Palette(ecotype+3),
    Palette(ecotype+4),Palette(ecotype+5),Palette(ecotype+6)};
// Mean squared radial extent of CrownForms::moments over its 48 scaffold
// seeds per form. lab/cover/groves.cpp checks this against the real buds.
inline constexpr float formArea[8]={1.427759759f,1.974820f,1.648803f,1.740116f,1.630956518f,2.061315f,1.900826322f,1.048442f};
inline constexpr float formSide[8]={0.370674461f,0.514845f,0.323005f,0.503194f,0.655052263f,0.475659f,0.215270488f,0.464004f};
// E[r * y] and the integrated projected opacity divided by the area
// of the enclosing moment ellipsoid at a 19 cm footprint. All eight
// curves come from the same branch field. See lab/cover/profile.cpp.
inline constexpr float formCenter[8]={0.836399595f,0.920873f,1.017278f,0.845498f,0.681989963f,0.926530f,1.154716114f,0.684942f};
inline constexpr float topOpacity[8]={0.862865561f,0.776600f,0.751500f,0.774900f,0.963676982f,0.779000f,0.730559748f,0.926000f};
inline constexpr float edgeOpacity[8]={0.442548560f,0.562700f,0.749800f,0.585100f,0.451800321f,0.602900f,0.527811235f,0.697000f};
struct Profile {
    F aspect=1.f,height=2.f,fill=1.f;
};
struct Stand {
    V pigment;
    F section;
};
struct Mixture {
    F cohort[8],area,section;
    F stretch=1.f,needles=0.f,forks=0.f;
    // At a grazing angle each ellipsoid covers a section proportional
    // to radius times height. At nadir the section is radius squared.
    // Include the second age moment. The independent radius jitter uses
    // E[a]/E[a^2], where a is uniform on [.77,1.14].
    Profile profile()const{
        constexpr float jitter=.955f/.92343333333f;
        // Integral of smoothstep(1.136 - .673 r^2) over a unit disc
        // including the soft edge, divided by pi.
        constexpr float prior=(1.136f-.5f)/.673f;
        F edge=0.f,center=0.f,top=0.f;
        for(int k=0;k<8;k++){
            float span=(k&3)==0?1.f/(.178f*.884f):(k&3)==2?1.f/.371f:1.f/.307f;
            F lateral=cohort[k]*stretch;
            if(k==0)lateral=lateral+needles;
            if(k==4)lateral=lateral-needles;
            if(k==1)lateral=lateral+forks;
            if(k==5)lateral=lateral-forks;
            edge=edge+lateral*(formSide[k]*span*jitter*((k&3)==0?.947f:1.f)*edgeOpacity[k]);
            top=top+cohort[k]*(formArea[k]*topOpacity[k]);
            center=center+lateral*(formCenter[k]*span*jitter);
        }
        return {edge/top,center/area,top/(prior*area)};
    }
};
inline Mixture distribution(const ecology::Field& g,F latitude,F h,F exposure=0.f){
    F timber=g.tree(),soil=ecology::reserve(g),dry=ecology::drought(g);
    F alpine=ease(sat((h-8110.f)*(1.f/1580.f)+.78f*absF(latitude)-.19f));
    F mature=smooth(.117f,.732f,timber);
    F vigor=sat(.683f*mature+.33f*soil-.177f*alpine-.435f*dry);
    F p=243.f*g.conifer,b=244.f*g.deciduous+127.f*g.humid,f=276.f*g.savanna+95.f*g.humid;
    F pine=(18.f+p)*(.64f+2.7f*alpine);
    F broad=(26.f+b)*(1.36f-.89f*alpine);
    F fan=(4.f+f)*(.96f+.29f*soil);
    // Integrate squared height tall(a)^2 (A+B a^3)^2 and its first two age moments over uniform ages in [0,1].
    F A=.83f+.524f*vigor,B=.481f*vigor;
    const auto moment=[&](int n){return tallness(n)*sq(A)+2.f*tallness(n+3)*A*B+tallness(n+6)*sq(B);};
    F h2=moment(0);
    F age=moment(1)/h2;
    auto chance=forms(p/255.f,b/255.f,f/255.f,soil,dry,mature,smooth(8570.f,9434.f,h),age);
    F remaining=architecture(chance,exposure);
    constexpr float needle=.178f*.884f,fanSpan=.371f,round=.307f;
    F needleArea=pine*(needle*needle);
    F fanArea=fan*(fanSpan*fanSpan);
    F rareArea=broad*sq(F(round))*chance.rare;
    F broadArea=broad*sq(F(round))-rareArea;
    Mixture census{{needleArea*(1.f-sat(chance.pine)),broadArea*(1.f-chance.broad),
        fanArea*(1.f-sat(chance.fan)),rareArea*(1.f-chance.pendant),
        needleArea*sat(chance.pine),broadArea*chance.broad,fanArea*sat(chance.fan),rareArea*chance.pendant},0.f,0.f};
    F area=0.f;
    for(int k=0;k<8;k++)area=area+census.cohort[k]*formArea[k];
    // pi times shell thickness / cell area times the independent radial
    // and height jitter second moments and the integral of the soft disc.
    constexpr float coefficient=.06643166823f;
    // Survival is 1/w^2. The top section still integrates H^2, while
    // side section integrates H^2*(u+v*a)/w. A linear choice of form
    // therefore also needs the second age moment in the side section.
    F a2=moment(2)/h2;
    auto size=timber::habit(soil,dry,mature,alpine,F(1));
    census.stretch=size.height(age)/size.width;
    F shift=size.leader*(a2-age*age)/size.width*remaining;
    census.needles=needleArea*(.106f*shift);
    census.forks=broadArea*(.211f*shift);
    census.area=area;
    census.section=(coefficient*h2)*area/(pine+broad+fan);
    return census;
}
// c: share of the trees that come up as conifers whatever their guild (new cold land, ranges-trees.hpp). The number of trees stays, their crowns narrow.
inline void evergreen(Mixture& m,F c){
    constexpr float span[4]={.178f*.884f,.307f,.371f,.307f};
    F area=0.f;
    for(int k=0;k<8;k++)if(k&3){
        const float thin=(span[0]*span[0])/(span[k&3]*span[k&3]);
        m.cohort[k&4]=m.cohort[k&4]+m.cohort[k]*(c*thin);
        m.cohort[k]=m.cohort[k]*(1.f-c);
    }
    m.needles=m.needles+m.forks*(c*(.106f/.211f)*((span[0]*span[0])/(span[1]*span[1])));
    m.forks=m.forks*(1.f-c);
    for(int k=0;k<8;k++)area=area+m.cohort[k]*formArea[k];
    m.section=m.section*(area/hi(1.e-6f,m.area));m.area=area;
}
inline Stand estimate(const ecology::Field& g,F latitude,F h,F climateDrought,bool regional=false,bool grouped=false,F needle=F(0.f)){
    auto census=distribution(g,latitude,h);
    if(any(needle>0.f))evergreen(census,needle);
    F drought=(.329f*climateDrought+.671f*ecology::drought(g))*.84f;
    V power(0);
    if(regional){
        const auto pool=lineages(243.f*g.conifer,244.f*g.deciduous+127.f*g.humid,
                                 276.f*g.savanna+95.f*g.humid,ecology::reserve(g),ecology::drought(g),
                                 smooth(.117f,.732f,g.tree()),latitude,h);
        if(grouped){
            // Conditional expectation in reflected power. A needle stand
            // and its invading fan trees have different seed banks.
            for(int k=0;k<8;k++){
                const auto p=niche(pool,k,F(0));
                V family(0);
                for(int j=0;j<families;j++)
                    family=family+colonists[j].color[k].at(drought)*p.weight[j];
                power=power+family*((census.cohort[k]*formArea[k])/p.total());
            }
        }else{
            for(int j=0;j<families;j++){
                V family(0);
                for(int k=0;k<8;k++)family=family+(census.cohort[k]*formArea[k])*table[j].color[k].at(drought);
                power=power+family*pool.weight[j];
            }
            power=power*(1.f/pool.total());
        }
    }else{
        for(int k=0;k<8;k++)power=power+(census.cohort[k]*formArea[k])*colors[k].at(drought);
    }
    power=power*(1.f/census.area);
    return {{sqrtF(power.x),sqrtF(power.y),sqrtF(power.z)},census.section};
}
}
#include "leaf-moments.hpp"
