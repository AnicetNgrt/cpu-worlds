#ifndef PERI_PLANT_COMMUNITY
#define PERI_PLANT_COMMUNITY 1

// In peri::geo after ecology.hpp. An enduring land unit. Pressure, cloud
// shadow and view do not decide which plants establish or change their hue.
// The aperture attenuates only the unresolved part of the spatial variation.
namespace community {
inline float unit(float x){return std::clamp(x,0.f,1.f);}
inline F unit(F x){return sat(x);}
template<class T> inline T ramp(T x){x=unit(x);return x*x*(3.f-2.f*x);}
// Trilinear 3D field with the same unsigned corner hash and order in
// scalar recruitment and SIMD receivers. Smooth at integer boundaries.
// No periodic projection, chart edge or camera-relative origin enters.
inline F humus(F x,F y,F z){return noise(V(x,y,z));}
inline float humus(float x,float y,float z){
    float a=std::floor(x),b=std::floor(y),c=std::floor(z);
    auto fade=[](float d){return d*d*(3.f-2.f*d);};
    float u=fade(x-a),v=fade(y-b),w=fade(z-c);
    constexpr uint32_t dx=501125321u,dy=1136930381u,dz=1720413743u;
    uint32_t cell=uint32_t(int(a))*dx+uint32_t(int(b))*dy+uint32_t(int(c))*dz+0x6412b95fu;
    auto h=[](uint32_t t){return float(int32_t((t^(t>>15))*0x27d4eb2du));};
    auto row=[&](uint32_t t){float q=h(t);return q+(h(t+dx)-q)*u;};
    auto slab=[&](uint32_t t){float q=row(t);return q+(row(t+dy)-q)*v;};
    float q=slab(cell);
    return (q+(slab(cell+dz)-q)*w)*0x1p-31f;
}

// Annual lateral establishment follows zonal exposure and local contour
// levels. Project onto the fixed spin axis without longitude cuts, then
// compress crosswind spacing. The terrain itself bends the plant fronts.
// Broad and fine fluctuations are sign symmetric. Conserve mean fraction
// by blending each unresolved octave back to a uniform intensity.
#define PERI_PLANT_SWATH 1
template<class P,class T> inline T swath(const P& n,T h,T footprint){
    constexpr auto axis=::ephemeris::polar;
    T latitude=n.x*float(axis.x)+n.y*float(axis.y)+n.z*float(axis.z);
    T change=latitude*291658.f+(h-7790.f)*.0785f;
    T a=n.x*139741.f+float(axis.x)*change;
    T b=n.y*139741.f+float(axis.y)*change;
    T c=n.z*139741.f+float(axis.z)*change;
    T wind=humus(a,b,c);
    T bank=humus(c*2.293f+a*.492f,a*2.59f-b*.51f,b*2.131f-c*.852f);
    T room=wind*ramp((52.f-footprint)*.024f)+bank*.671f*ramp((19.f-footprint)*.068f);
    return 2.f*ramp(.5f+room*.92f);
}
inline float density(Vec n,float h,float footprint=0.f){return swath(n,h,footprint);}
inline F density(V n,F h,F footprint){return swath(n,h,footprint);}
// Local high-precision address of an establishment cell. The absolute
// coordinates enter only the integer hash and fractional origin. A close
// observer moves the sub-cell offset, never the global integer lattice.
#define PERI_ADMISSION_LOCAL 1
struct Grain {
    unsigned code;
    Vec phase;
    Grain(double x,double y,double z){
        constexpr uint32_t dx=501125321u,dy=1136930381u,dz=1720413743u;
        int a=int(std::floor(x)),b=int(std::floor(y)),c=int(std::floor(z));
        code=uint32_t(a)*dx+uint32_t(b)*dy+uint32_t(c)*dz+0x6412b95fu;
        phase={float(x-a),float(y-b),float(z-c)};
    }
    float here()const{
        auto fade=[](float d){return d*d*(3.f-2.f*d);};
        float u=fade(phase.x),v=fade(phase.y),w=fade(phase.z);
        constexpr uint32_t dx=501125321u,dy=1136930381u,dz=1720413743u;
        auto h=[](uint32_t t){return float(int32_t((t^(t>>15))*0x27d4eb2du));};
        auto row=[&](uint32_t t){float q=h(t);return q+(h(t+dx)-q)*u;};
        auto slab=[&](uint32_t t){float q=row(t);return q+(row(t+dy)-q)*v;};
        float q=slab(code);
        return (q+(slab(code+dz)-q)*w)*0x1p-31f;
    }
    F along(V dp)const{
        V p=dp+V(phase);
        F a=floorF(p.x),b=floorF(p.y),c=floorF(p.z);
        F u=ease(p.x-a),v=ease(p.y-b),w=ease(p.z-c);
        constexpr int dx=501125321,dy=1136930381,dz=1720413743;
        I t=addi(muli(toI(a),dx),ivec(int32_t(code))),s=muli(toI(b),dy),r=muli(toI(c),dz);
        auto h=[](I q){return toF(muli(xori(q,shr(q,15)),0x27d4eb2d));};
        auto row=[&](I q){return mix(h(addi(q,t)),h(addi(addi(q,t),ivec(dx))),u);};
        auto plane=[&](I q){return mix(row(addi(q,s)),row(addi(addi(q,s),ivec(dy))),v);};
        return mix(plane(r),plane(addi(r,ivec(dz))),w)*0x1p-31f;
    }
};
template<class T> struct Bands{
    T a,b,c;
    Bands(T x,T y,T z,T h){
        constexpr auto p=::ephemeris::polar;
        T lift=(x*T(p.x)+y*T(p.y)+z*T(p.z))*T(.0291658)+h*T(.0785);
        a=x*T(.0139741)+T(p.x)*lift;
        b=y*T(.0139741)+T(p.y)*lift;
        c=z*T(.0139741)+T(p.z)*lift;
    }
    T u()const{return c*T(2.293)+a*T(.492);}
    T v()const{return a*T(2.59)-b*T(.51);}
    T w()const{return b*T(2.131)-c*T(.852);}
};
struct Bed {
    double x,y,z;
    Grain wind,bank;
    Bed(const double* p,const Bands<double>& root):
        x(p[0]),y(p[1]),z(p[2]),wind(root.a,root.b,root.c),bank(root.u(),root.v(),root.w()){}
    Bed(const double* p,double h):Bed(p,Bands<double>(p[0],p[1],p[2],h)){}
};
inline float density(const double* p,double h){
    Bed site(p,h-7790.);
    return 2.f*ramp(.5f+(site.wind.here()+site.bank.here()*.671f)*.92f);
}
inline F densityAt(F wind,F bank,F footprint){
    F room=wind*ramp((52.f-footprint)*.024f)+bank*.671f*ramp((19.f-footprint)*.068f);
    return 2.f*ramp(.5f+room*.92f);
}
inline F density(const double* p,V dp,F h,F footprint){
    // Identical immutable chart for all samples in a view. Revisited
    // positions reconstitute exactly the same corner addresses.
    static thread_local Bed base(p,0.);
    if(base.x!=p[0]||base.y!=p[1]||base.z!=p[2])base=Bed(p,0.);
    Bands<F> q(dp.x,dp.y,dp.z,h-7790.f);
    F wind=base.wind.along(V(q.a,q.b,q.c));
    F bank=base.bank.along(V(q.u(),q.v(),q.w()));
    return densityAt(wind,bank,footprint);
}
// The basal layer is measured per unit horizontal ground. Repeated leaf
// contact fills gaps between separate stools. Upright straw remains after
// summer water deficit. Dead mineral, bare rock and ice carry no seedbed.
#define PERI_PLANT_MEADOW 1
#define PERI_PLANT_DISTANT_MEADOW 1
template<class T> struct Cover { T live,litter,wood; };
template<class T> inline Cover<T> meadow(T sward,T woodland,T dry){
    T wood=ramp((woodland-.032f)*1.76f);
    T spent=ramp((dry-.186f-.097f*wood)*1.472f);
    T litter=sward*(.112f+.165f*wood+(.727f-.121f*wood)*spent);
    return {sward-litter,litter,wood};
}
// Ground that carries trees or meadow in the long-term plant map feeds a
// closed sward. A dry climate makes it shorter and paler, not thinner.
// Only land without mapped plants and open ground in true desert stay bare.
template<class T> inline T fed(T herbs,T woodland,T dry){
    const T shade=ramp((woodland-.032f)*1.76f);
    const T desert=ramp((dry-.78f)*5.f)*(1.f-shade);
    return ramp((herbs-.05f)*6.f)*(1.f-desert)*(.92f-.10f*shade);
}
// Land that is truly dry by the drought of the whole year. No sea air helps it.
template<class T> inline T parched(T drought){return ramp((drought-.90f)*10.f);}
// The floor of a light wood is closed up to the trunks: where trees live, grass and herbs live between them. One number for
// the seeds and the ground, by the trees alone, so that a thin share of grass in the map or its drought cannot bare the floor.
// Under a closed roof of crowns a green blade gets too little light: litter, moss and a few ferns take half of its place.
template<class T> inline T roofed(T trees){return 1.f-.50f*ramp((trees-.60f)*4.f);}
template<class T> inline T underwood(T trees,T drought){return .92f*ramp((trees-.06f)*10.f)*(1.f-parched(drought))*roofed(trees);}
// The damp air of a warm sea closes the sward where the map plants little.
template<class T> inline T coastal(T herbs){
    return .92f*ramp((herbs-.01f)*40.f);
}
// The desert map refuses roots by its dryness. Kept turf (a damp coast, the lawn of a town, a wet bank) takes them back.
// standing: the share of the roots that is left. The seeds draw lots with it, the paint of the ground takes the same share
// of its sward away: no green floor where the roots are refused, no roots missing where the floor is turf.
template<class T> inline T standing(T barren,T turf){return 1.f-.965f*barren*(1.f-turf);}
// What the ground of a meadow draws of its grass, 0 to 1. forestFloor::meadow() and clumps() draw by these numbers and the soft
// bodies of the clumps give way by the same ones: neither a gap nor grass twice. down: sine of the angle at which the eye
// looks down. pixel: its width there in metres. face: that width over its length on the ground.
inline float more(float a,float b){return std::max(a,b);}
inline F more(F a,F b){return hi(a,b);}
template<class T> inline T rows(T metres,T down,T pixel){
    const T over=ramp((down-.20f)*(1.f/.22f)),start=13.f-8.f*over,end=22.f-12.5f*over;
    return ramp((metres-start)/(end-start))*ramp((.34f-pixel)*(1.f/.18f))*ramp((.12f-pixel)*(1.f/.06f))*
        (1.f-ramp((down-.06f)*(1.f/.16f))*ramp((pixel-.03f)*(1.f/.04f)));
}
template<class T> inline T faced(T down,T pixel,T face){
    return more(ramp((down-.06f)*(1.f/.16f)),ramp((face-.15f)*5.f)*ramp((pixel-.06f)*(1.f/.06f)));
}
template<class T> inline T tussocks(T metres,T faced){return ramp((metres-18.f)*(1.f/27.f))*faced;}
template<class T> inline T bank(T cover,T margin){return ramp(2.f*cover*ramp((4.8f-margin)*.259f));}
// The part of the red in heath::colony() that comes from dry scrub. Water in the ground takes it away.
template<class T,class Pools> inline T scrubRed(const Pools& p,T latitude2){
    const T cold=ramp((latitude2-.213f)*2.31f),scrub=.20f*T(p.scrub)*(1.f-cold);
    return scrub/(scrub+.34f*T(p.tundra)+.26f*cold*T(p.sedges)+1.e-6f);
}
// How far this air reaches: over the whole low land of the warm belt, beside rivers and lagoons as well.
template<class T> inline T seaAir(T latitude2,T above){
    return ramp((.40f-latitude2)*8.f)*ramp((120.f-above)*(1.f/80.f));
}
// Low ground by a warm sea: turf and open sand lie side by side in patches of
// a few metres. The seeds of the garden, the colour of the ground and the sand
// of the beach all ask these functions, so green never lies without its grass.
// sandy: 0 inland, 1 on the lowest ground. turfed: the share that is turf.
template<class T> inline T sandy(T latitude2,T above,T river){
    return ramp((.27f-latitude2)*10.f)*ramp((3.4f-above)*(1.f/1.6f))*(1.f-unit(river*1.6f));
}
// Damp air from a warm sea reaches higher than its sand.
template<class T> inline T damp(T latitude2,T above,T river){
    return ramp((.27f-latitude2)*10.f)*ramp((60.f-above)*(1.f/40.f))*(1.f-unit(river*1.6f));
}
template<class T> inline T turfed(T sandy,T lump){
    return ramp(.5f+(1.05f-sandy)*2.2f+lump*ramp(sandy*4.f)*1.3f);
}
// Waves run up to 1.6 m over the sea and keep the strand bare, except on the banks of a river.
template<class T> inline T unsalted(T above,T river){
    const T bank=unit(river*1.6f);
    return bank+(1.f-bank)*ramp((above-1.6f)*.55f);
}
// Behind a beach (shoreline.hpp, inland: metres from its end up the land) plants stand by the salt that the wind carries: first grass that holds the blown sand of the
// dunes, then low shrubs, then wood. The painted ground, the drawn trees and the seeds of the grass ask these three.
template<class T> inline T duneGrass(T inland){return ramp((inland+4.f)*(1.f/12.f))*ramp((95.f-inland)*(1.f/50.f));}
template<class T> inline T scrub(T inland){return ramp((inland-28.f)*(1.f/34.f))*ramp((210.f-inland)*(1.f/90.f));}
template<class T> inline T wood(T inland){return ramp((inland-55.f)*(1.f/110.f));}
// What the sea leaves of the trees at a place `above` metres over it, `lift` metres more on an island. The drawn trees and the server's ask this one.
template<class T> inline T landward(T inland,T above,T lift,T coast){
    const T safe=ramp((above-1.f+lift)*(1.f/19.f)),sheltered=wood(inland)*ramp((above-.5f)*.8f);
    return safe+(sheltered-safe)*coast;
}
inline float lump(const double* p){
    return .64f*Grain(p[0]/6.7,p[1]/6.7,p[2]/6.7).here()+.36f*Grain(p[0]/1.9,p[1]/1.9,p[2]/1.9).here();
}
inline F lump(const double* p,V dp,F footprint){
    const Grain wide(p[0]/6.7,p[1]/6.7,p[2]/6.7),fine(p[0]/1.9,p[1]/1.9,p[2]/1.9);
    return wide.along(dp*F(1.f/6.7f))*ramp((6.7f-footprint)*.3f)*.64f+fine.along(dp*F(1.f/1.9f))*ramp((1.9f-footprint)*.9f)*.36f;
}
// Kept grass stands on soil that people brought and water. It closes 1.7 m above the sea, wild turf at 2.7 m.
// Below .9 m the beach stays bare for both. town: how far the ground belongs to a town.
template<class T> inline T watered(T above,T river,T town){
    const T wild=unsalted(above,river);
    return wild+(1.f-wild)*town*ramp((above-1.6f)*1.25f);
}
// The ground of a town is kept as grass wherever the map plants anything.
// kept: that share, for seeds and ground alike. lawn: the sward on it.
template<class T> inline T kept(T herbs){return ramp((herbs-.02f)*14.f);}
// Only a true desert, by the drought of its whole year, has none.
template<class T> inline T lawn(T herbs,T drought){
    return .92f*kept(herbs)*(1.f-parched(drought));
}
template<class T> inline T standing(T herbs,T woodland,T dry,T grant){
    T shade=ramp((woodland-.032f)*1.76f);
    T stress=ramp((dry-.53f-.105f*shade)*2.18f);
    T exposure=unit(herbs*(1.245f-.218f*shade)+.109f*woodland);
    T root=exposure*(1.f-.741f*stress);
    // Short, exposed roots lose the new cohort first in a dry season.
    // Woodland shade delays that loss. Older stalks still contribute
    // straw according to the same allocation in meadow().
    T limited=ramp((dry-.487f-.143f*shade)*2.77f);
    root=root*(1.f-.639f*limited);
    // Four intersecting leaves per basal patch. Linear redistribution
    // around the contact mean conserves expected area as the wind-shaped
    // part of the footprint becomes unresolved.
    T gap=1.f-root;
    T sheet=1.f-(gap*gap)*(gap*gap);
    T reserve=sheet-.81f*sheet*shade*.25f;
    T move=reserve*(1.f-reserve)*1.06f;
    const T found=unit(reserve+(grant-1.f)*move);
    return found+unit(fed(herbs,woodland,dry)-found);
}
// One crop for live leaves, filtered clumps and the unresolved field.
// The four species amounts are in the same units as the root survey.
template<class Color,class T> inline Color straw(Color local,T moisture,T age,
        T grass,T tundra,T scrub,T sedges){
    const T total=grass+tundra+scrub+sedges;
    const Color donor{.420f*grass+.345f*tundra+.405f*scrub+.245f*sedges,
                      .430f*grass+.345f*tundra+.380f*scrub+.345f*sedges,
                      .265f*grass+.245f*tundra+.275f*scrub+.195f*sedges};
    constexpr float deposit=.072f*255.f;
    const T inv=1.f/(total+deposit);
    const T fresh=unit(age+.16f*moisture);
    const T f=ramp(total*(1.f/61.f))*.674f;
    const auto channel=[&](T in,T mass,float dry,float wet,T response){
        const T tissue=dry+moisture*(wet-dry);
        const T mature=((mass+deposit*tissue)*inv)*response;
        return in+f*(mature-in);
    };
    return {channel(local.x,donor.x,.500f,.235f,1.106f-.315f*fresh),
            channel(local.y,donor.y,.430f,.290f,.874f+.346f*fresh),
            channel(local.z,donor.z,.300f,.165f,.911f+.18f*moisture)};
}
// Same tissue response for single shoots and unresolved colonies.
template<class T> inline T shootWater(T stress,T marsh,T patch){
    return unit(1.f-stress+.42f*marsh+.26f*patch);
}
template<class T> inline T shootAge(T zone,T water,T grass,T patch){
    return unit(.46f*zone+.30f*water+.51f*grass+.25f*patch);
}
template<class Color,class T> inline Color culm(T moisture,T age,
        T grass,T tundra,T scrub,T sedges){
    const Color raw{.510f+moisture*(.235f-.510f),.445f+moisture*(.360f-.445f),
                    .350f+moisture*(.165f-.350f)};
    return straw(raw,moisture,age,grass,tundra,scrub,sedges);
}
// Thirst past 1 is sleep: the green has gone back into the roots, whatever the kind, the age and the wax of the leaf, and straw is left.
template<class Color,class T> inline Color sleeping(Color living,T stress){
    const T gone=unit((stress-1.f)*2.f);
    return {living.x+gone*(.49f-living.x),living.y+gone*(.40f-living.y),living.z+gone*(.27f-living.z)};
}
// Share of whole blades that have cured on the stalk in dry ground. Three
// in four are straw, the rest grey-green. The filtered stand and the far
// ground carry the mean of the same blades.
template<class T> inline T cured(T water){return .72f*ramp((.86f-water)*1.8f);}
// About every fourth tuft has begun to dry, in moist turf much less than in dry ground.
template<class T> inline T spent(T lot,T water){return .36f*ramp((lot-.68f)*4.f)*(1.f-.60f*ramp((water-.50f)*4.f));}
template<class Color,class T> inline Color tipAverage(Color living,T water){
    // Area integral of the three trapezoids of the modelled blade.
    const T f=.250806f*unit((1.f-water)*.71f+.33f*.47f);
    const T cure=.85f*cured(water);
    const auto channel=[&](T c,float spent,float dead){
        const T mid=(c+cure*(dead-c))*.975f;
        return mid+f*(spent-mid);
    };
    return {channel(living.x,.560f,.515f),channel(living.y,.480f,.451f),channel(living.z,.350f,.340f)};
}
template<class T> struct Site {
    T green,straw,wax,bud,shade;
    T vigor()const{
        return unit(.09f+.73f*green+.27f*bud-.19f*straw+.06f*shade);
    }
    // Square-root reflectance of surviving tissue. Dried blades lose green,
    // wax reflects short wavelengths and shaded leaves retain chlorophyll.
    // Keeping each channel proportional to the material prevents emission.
    template<class P> P herb(const P& p)const{
        // All established leaves share a chlorophyll window and short-wave
        // absorption. The stress pigments keep a fraction of their parental
        // hue. A dry sheath retains more red and less short-wave reflectance.
        T live=green*(1.f-.62f*straw);
        T x=p.x*(.75f-.084f*live-.061f*shade)+p.y*(.205f+.128f*straw+.037f*bud);
        T y=p.y*(.851f+.067f*live-.091f*straw+.041f*bud-.064f*shade)+p.x*.111f;
        T z=p.z*(.625f-.132f*straw-.039f*shade)+p.y*(.119f+.067f*wax+.027f*shade);
        return {unit(x),unit(y),unit(z)};
    }
};
template<class T,class P,class G>
inline Site<T> region(const P& n,T h,const G& g,T shelter,T water,T footprint){
    // Regional moisture and the local fresh-water lens condition growth.
    // The finer contours follow bed elevation, with lateral phases in fixed
    // body coordinates. No chart orienting axis or camera origin is used.
    T dry=unit(.041f+T(g.scrub)*1.35f+T(g.grass)*.47f+T(g.savanna)*1.04f-T(g.humid)*.51f);
    T wet=unit(.115f+T(g.sedges)*1.42f+T(g.humid)*1.37f+T(g.deciduous)*.917f+
               T(g.conifer)*.61f+T(g.grass)*.41f+T(g.savanna)*.279f);
    T shade=ramp((shelter-.045f)*1.62f);
    // Site association follows a slowly varying moisture regime and
    // narrower contour ribbons. Each is a distinct 3D field in fixed
    // body coordinates. The broad domain distorts the smaller one.
    T ridge=humus(n.x*7217.f+n.z*1286.f,n.y*9349.f-n.x*1643.f,n.z*8107.f+n.y*1167.f);
    T relief=(h-7790.f)*.0221f;
    T belt=humus(n.z*30497.f-n.y*5115.f+ridge*.94f,
                 n.x*25211.f+n.z*4783.f+relief,n.y*46307.f-n.x*2701.f+ridge*.72f+relief);
    T site=.415f*ridge*ramp((1870.f-footprint)*.00072f)+.242f*belt*ramp((307.f-footprint)*.0042f);
    T reserve=unit(.33f+.651f*wet-.414f*dry+.075f*shade+.482f*water+site);
    T green=ramp((reserve-.054f)*1.25f);
    T straw=(1.f-green)*unit(.298f+.75f*dry+.24f*T(g.tundra)-.19f*site);
    T wax=unit(.054f+.27f*dry+.52f*T(g.sedges)+.23f*T(g.conifer)+.34f*T(g.tundra)+.074f*water);
    T bud=unit(green*(.676f-.32f*shade)+.286f*site+.15f*water);
    return {green,straw,wax,bud,shade};
}
// Leaf pigments respond to a common season-long water reserve. In the
// unresolved layer the gains multiply the measured mean *power*. In
// individual shoots they multiply each root-reflectance endpoint.
template<class P,class T> inline P foliage(const P& p,T vigor){
    T a=vigor-.5f;
    return {p.x*(1.f-.32f*a),p.y*(1.f+.129f*a),p.z*(1.f+.048f*a)};
}
inline uint8_t tissue(const Site<float>& patch){
    return uint8_t((1+int(patch.vigor()*14.f+.5f))<<3);
}
inline Site<F> field(V n,F h,const ecology::Field& g,F shelter,F water,F footprint){
    return region(n,h,g,shelter,water,footprint);
}
inline Site<float> sample(Vec n,float h,const ecology::Pools<double>& g,float shelter,float water){
    return region(n,h,g,shelter,water,0.f);
}
}
#endif
