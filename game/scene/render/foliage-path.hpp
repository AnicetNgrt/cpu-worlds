#pragma once
#include "parts.hpp"
#include "foliage-light.hpp"
#include "habitat-lamp.hpp"
#include "airlight.hpp"
#include "crown-volume.hpp"
#include "atmosphere-transit.hpp"


#include "civ-bounce.hpp"
namespace peri::foliage {
// Row-zero evaluation of the same irradiance table. At h=0 the
// upper gas and diffuse rows have exactly zero weight. Use the same
// projected disc, moment interpolation and multi-bounce series.
namespace boundary {
// Return some of the intercepted primary beam to the lower hemisphere.
// For slant optical depth t = -log(L) use the Slab transport coefficient
// in 1 / (1 + .12 mu t). The first scattering direction has mean cosine
// .72*.689 - .28*.27 from Medium::incident. The returned fraction is
// bounded by .71024, even at grazing incidence or complete extinction.
// The diagonal [4/4] Pade approximation to -2 log(sqrt(L)) gives a
// finite effective thickness for an opaque column with h >= 1.
inline F cloudReturn(F L,F mu){
    F u=sat(mu),v=sat(L);
    F s=sqrtF(v);
    F q=1.f+v;
    F h=q*(q+16.f*s)+34.f*v;
    F column=(1.f-v)*(q+6.4f*s);
    return ((.5f+.21024f*u)*h)/(h+u*column);
}
// Altitude of the receiver in the fixed set of eleven pressure
// interfaces also used by Eclipse::ground. This is a geometric index,
// independent of how wide the detector's projected support becomes.
inline F shell(F h){
    return sat((h-.00749f)*(1/.00181f))+sat((h-.00930f)*(1/.00135f))
               +sat((h-.01065f)*(1/.00115f))+sat((h-.0118f)*(1/.0014f))
               +sat((h-.01320f)*(1/.00175f))+sat((h-.01495f)*(1/.00195f))
               +sat((h-.01690f)*(1/.0021f))+sat((h-.019f)*(1/.0026f))
               +sat((h-.02160f)*(1/.00310f))+sat((h-.02470f)*(1/.00305f))
               +sat((h-.02775f)*(1/.00385f));
}
inline V gas(F mu,bool second){
    using Path=radiometry::GasPath;
    F d=hi(0,mu+float(Path::disk));
    if(!any(d>0.f))return V(0);
    F x=lo(Path::nx-1,d/(d+float(Path::step))*(Path::nx-1)*
                         (1+float(Path::step)/(1+float(Path::disk))));
    F u=lo(Path::nx-2,floorF(x));
    const auto& path=radiometry::solar<0>();
    if(all(absF(u-u.v[0])<.5f)){
        const auto& row=path.decoded[int(second)][int(u.v[0])];
        V t=(V(row.start)+V(row.delta)*(x-u))*(1.f/1023);
        return t*t;
    }
    I idx=toI(u);
    auto* row=path.ray[int(second)];
    V t=mix(radiometry::Coefficients::unpack(row,idx),
            radiometry::Coefficients::unpack(row+1,idx),x-u)*(1.f/1023);
    return t*t;
}
inline radiometry::Coefficients::Field moments(F mu,V albedo,V direct){
    namespace data=radiometry::data;
    using Coeff=radiometry::Coefficients;
    constexpr int stride=data::nx*data::ny;
    constexpr float scale=.5f/(1023.f*1023.f);
    F x=Coeff::angle(mu);
    F u=lo(data::nx-2,floorF(x));
    I idx=toI(u);
    auto unpack=[&](int c){return Coeff::unpack(data::p0::light+c,idx);};
    auto surface=[&](int c){
        V a=unpack(c*stride),b=unpack(c*stride+1);
        return mix(a*a*scale,b*b*scale,x-u);
    };
    auto bounce=[](int c){
        unsigned cell=data::p0::reflection[data::ny*c];
        V t(float(cell&1023u),float((cell>>10)&1023u),float(cell>>20));
        return t*t*(1.f/(1023.f*1023.f));
    };
    if(all(absF(u-u.v[0])<.5f)){
        // Interpolate the exact decoded first row, independently at
        // each receiver's solar angle. Keep lamp and diffuse units
        // separate even when they read the same two endpoint words.
        int i=int(u.v[0]);
        const auto& grid=Coeff::prepared<data::p0::light>();
        auto row=[&](int k){
            const auto& c=grid.rows[stride*k+i];
            return V(c.start)+V(c.delta)*(x-u);
        };
        const auto& origin=grid.surface[i];
        V floor=(V(origin.start)+V(origin.delta)*(x-u))*scale;
        V intensity=albedo*(floor+direct*hi(0.f,mu));
        V slab=bounce(1),r=V(1)-slab*albedo;
        V source(intensity.x/r.x,intensity.y/r.y,intensity.z/r.z);
        return {row(0)+bounce(0)*source,row(1)+slab*source,row(2)+bounce(2)*source,row(3)};
    }
    V sky=surface(1),slab=bounce(1);
    // Lamp source is mix(a^2,b^2,u)*s while the sky is
    // mix(a^2*s,b^2*s,u). Preserve both orders exactly.
    V a=unpack(stride),b=unpack(stride+1);
    V intensity=albedo*(mix(a*a,b*b,x-u)*scale+direct*hi(0,mu));
    V r=V(1)-slab*albedo;
    V source(intensity.x/r.x,intensity.y/r.y,intensity.z/r.z);
    V da=(unpack(3*stride)-V(512.f))*(1.f/8192.f);
    V db=(unpack(3*stride+1)-V(512.f))*(1.f/8192.f);
    return {surface(0)+bounce(0)*source,sky+slab*source,
            surface(2)+bounce(2)*source,mix(da,db,x-u)};
}
// The weather's lower pressure plane already stores the vertical
// integral. At sea level and over low shores its upper interpolation
// weight is exactly zero for both vapor and precipitation.
inline F lower(V n,F h,V axis,F mu,float seconds){
    V pos=n*(10.f+h);
    F a=dot(pos,axis),level=.55f*.0316f+.45f*hi(.0078f,lo(h,.0316f));
    F range=hi(0,sqrtF(sq(a)+sq(10.f+level)-dot(pos,pos))-a);
    nimbus::Chart q(nimbus::uv(pos+axis*range));
    nimbus::Stack stack(seconds);
    auto& weather=synoptic::hydrometeors;
    I idx=toI(q.cell);
    int slot=int(q.cell.v[0]);
    bool uniform=all(absF(q.cell-F(slot))<.5f);
    auto fetch=[&](const uint32_t* src){
        auto at=[&](int i){
            if(uniform)return F(src[slot+i]>>16);
            return toF(shr(met::word(src+i,idx),16));
        };
        return mix(mix(at(0),at(1),q.u),mix(at(641),at(642),q.u),q.v);
    };
    F cloud=fetch(stack.fresh),rain=fetch(weather.current.fallout.data());
    if(stack.prior){
        cloud=mix(fetch(stack.prior),cloud,stack.phase);
        rain=mix(fetch(weather.past.fallout.data()),rain,stack.phase);
    }
    return nimbus::Stack::direct(cloud*(1.f/1800.f)+.051300f*(rain*(1.f/512.f)),mu);
}
}

// Both layers describe the same population. When the front estimate
// still draws (1 - transfer) of the area, the back estimate is sampled
// through the remaining aperture. Their composite preserves total area.
inline float behind(float area,float transfer){
    float moved=area*transfer;
    return moved/std::max(.0000001f,(1.f-area)+moved);
}
inline F behind(F area,F transfer){
    F moved=area*transfer;
    return moved/hi(.0000001f,(1.f-area)+moved);
}
// Shared local incident field. The stellar radii, eclipses, cloud
// columns, direct color and ground bounce are those of the terrain
// and sky solution at the same epoch. The near canopy uses the
// measured dome instead of resampling that field for every blade.
inline bool projectedGap(){
    static const bool enabled=[](){
        const char* flag="1";
        return flag&&flag[0]=='1'&&flag[1]=='\0';
    }();
    return enabled;
}
inline bool landEnabled(){
    static const bool enabled=[](){
        const char* flag="1";
        return flag&&flag[0]=='1'&&flag[1]=='\0';
    }();
    return enabled;
}
inline bool seePlanets(){
    static const bool active=[](){
        const char* s="1";
        return s&&*s&&*s!='0';
    }();
    return active;
}
using Shell=CrownVolume<16,9>;
#include "planet-angles.hpp"
// PERI_CIV_LAMPDEPTH: how much lamp light comes through the leaves that stand above. over: leaf area above this point, set by whoever knows it; else the share of sky it sees tells.
struct LampDepth {
    static float slant(){static const float k=[]{const char* q=std::getenv("PERI_CIV_LAMPDEPTH");return q?std::max(0.f,float(std::atof(q))):0.f;}();return k;}
    static inline thread_local const F* over=nullptr;
    static F fall(F x){F q=1.f/(1.f+x*(1.f/16.f));q=q*q;q=q*q;q=q*q;return q*q;}      // exp(-x) for 0 to 4
    static V through(F leaves,V given){const auto dim=[&](F g){return fall(leaves*(.55f*slant())*sqrtF(1.f-lo(.9f,hi(0.f,g))));};return V(dim(given.x),dim(given.y),dim(given.z));}      // light that a leaf sends on helps the next one
};
struct LandTransport {
    Vec normal{},lower{},horizontal{},first[3]{},sky{},edge{},dipole[3]{};
    Vec mixed[3]{};
    Vec shift{},leaf{};
    int worlds=0;
    WorldLobe returned[2];
    int index[2]={-1,-1};
    const Shell* cover=nullptr;
    float fade=0.f,skyFade=0.f,adaptation=0.f;
    F closure(V p,F distant=0.f)const{
        if(!cover||!cover->filled)return distant;
        F outer=dot(p,p);
        F contact=smooth((Shell::radius-9.f)*(Shell::radius-9.f),.28f*(Shell::radius-9.f)*(Shell::radius-9.f),outer);
        return (1.f-contact)*distant+cover->closure(V(shift),p);
    }
};
#include "planet-return.hpp"
inline thread_local const LandTransport* localReturn=nullptr;
struct DiffuseScope {
    const LandTransport* saved=localReturn;
    const SkyWorlds* savedLight=worldLight;
    float savedDetail=NightBudget::resolved;
    DiffuseScope(){localReturn=nullptr;worldLight=nullptr;NightBudget::resolved=0.f;}
    ~DiffuseScope(){localReturn=saved;worldLight=savedLight;NightBudget::resolved=savedDetail;}
};
// A lane belongs to one rooted plant, not one pixel. Its circular
// soil footprint is the same one used for the shoot's interception.
struct SoilDisk {
    static constexpr int lanes=sizeof(F)/sizeof(float);
    V at=V(0),normal=V(0,1,0),rho=V(0);
    F radius=1.f,sky=0.f,key=0.f,amber=0.f;
    struct Hit {const SoilDisk* disk=nullptr; int lane=0;};
    struct Memo {const SoilDisk* disk;const void* screen;V difference;};
    static Memo* memory(){
        static thread_local Memo entries[64]{};
        return entries;
    }
    static void reset(){for(int i=0;i<64;i++)memory()[i].disk=nullptr;}
    // The integral of direction over a circular emitter is half the
    // closed contour integral of (r cross dr)/|r|². Match this vector
    // with an angular cap. The centre, grazing edge and far-field area
    // are continuous even for a blade bent away from its own root.
    template<bool sparse>
    static void project(Hit hit,V p,V n,V view,V oriented,F coherent,V difference,
                        V& front,V& rear){
        const auto& d=*hit.disk;
        const int i=hit.lane;
        auto lane=[&](V a){return V(a.x.v[i],a.y.v[i],a.z.v[i]);};
        const V axis=lane(d.normal),r=lane(d.at)-p;
        const F h=hi(0.f,-dot(r,axis));
        const V t=r+axis*h;
        const F t2=dot(t,t),R2=sq(F(d.radius.v[i]));
        const F q=h*h+t2-R2;
        const F D=sqrtF(hi(1.e-19f,q*q+4.f*h*h*R2));
        const V toward=t*((2.f*h*R2)/(D*(D+q+2.f*R2)))-axis*(.5f*(1.f-q/D));
        const F area=sat(sqrtF(dot(toward,toward)));
        const V pole=toward*(1.f/hi(.000001f,area));
        const F z=sat(absF(dot(pole,oriented)));
        const F c=sqrtF(sat(1.f-area));
        F sum=z*area;
        auto partial=z*z<area;
        if(any(partial)){
            // Close the projected ellipse with its arc on the horizon.
            // The opposite projections differ by the exact vector moment.
            F y=sqrtF(hi(1.e-19f,area-z*z));
            F cap=(met::angle(y,c)-c*y+sum*met::angle(y,-c*z))*(1.f/3.14159265358979f);
            sum=sel(partial,hi(sum,2.f*cap-sum),sum);
        }
        if constexpr(sparse){
            // Integrate the projected distribution of unoriented plates
            // over the cap through the fourth Legendre moment.
            F a=sat(sq(dot(view,pole)));
            F P2=.5f*(3.f*a-1.f),P4=.125f*((35.f*a-30.f)*a+3.f);
            F random=1.f-c+c*area*(.15625f*P2+.001953125f*(7.f*c*c-3.f)*P4);
            sum=mix(random,sum,coherent);
        }
        F signedArea=dot(n,toward);
        front=positive(front+difference*sat(.5f*(sum+signedArea)));
        rear=positive(rear+difference*sat(.5f*(sum-signedArea)));
    }
};
struct Field {
    V normal=V(0,1,0),sun=V(0,1,0),amber=V(0,-1,0);
    V up=V(.16f),down=V(.031f),rim=V(.08f),keyLight=V(.56f),red=V(0);
    V fill=V(.23f),sunRGB=V(.72f);
    F wet=0,coverage=0,moment=0;
    bool warm=false,primary=false;
    V first[3]={V(0),V(0),V(0)};
    // Retain the azimuthal first moment of the solved sky hemisphere.
    // The projected zenith moment is already in the axial model.
    inline V offAxis(V n)const{
        return first[0]*n.x+first[1]*n.y+first[2]*n.z;
    }
    F skyWeight=0.f;
    // E[n (n.up)] projected into the receiver tangent plane. This part
    // is even on opposite faces and integrates to zero at each tilt.
    inline V mixedSky(V normalMoment)const{
        if(!localReturn||!any(skyWeight>0.f))return V(0);
        const V t=normalMoment-normal*dot(normalMoment,normal);
        const auto* q=localReturn->mixed;
        return (V(q[0])*t.x+V(q[1])*t.y+V(q[2])*t.z)*skyWeight;
    }
    // Opposite faces differ by the exact vector moment of the
    // incident field. The symmetric quadratic interpolates both
    // horizontal faces and preserves the spherical mean.
    struct Response {V even,odd;};
    const LandTransport* orbital=nullptr;
    GroundWorlds onSite;
    V diffuse=V(0);
    V stars=V(0),starside=V(0);      // share of the night sky in up and in rim
    F sector[2]={F(0),F(0)};
    void lightFrom(const LandTransport& p,F strength){
        orbital=&p;
        diffuse=up;
        for(int i=0;i<p.worlds;i++){
            const auto& beam=p.returned[i];
            sector[i]=strength*beam.opening.sample(normal);
            up=up+V(beam.hue)*(sector[i]*beam.incidence(normal));
        }
    }
    inline Response projected(V n,F z,F z2,V normalMoment)const{
        if(onSite.mask){
            V even=mix(rim,(diffuse+down)*.5f,z2);
            V odd=offAxis(n)+(diffuse-down)*(.5f*z);
            onSite.project(n,normal,even,odd);
            return {even+mixedSky(normalMoment),odd};
        }
        if(orbital){
            V even=mix(rim,(diffuse+down)*.5f,z2);
            V odd=offAxis(n)+(diffuse-down)*(.5f*z);
            F residual=sat(1.f-dot(n,n));
            for(int i=0;i<orbital->worlds;i++)
                orbital->returned[i].project(n,residual,sector[i],even,odd);
            return {even+mixedSky(normalMoment),odd};
        }
        // Preserve the cosine projection's first horizon correction
        // while keeping the zenith, nadir and integral fixed.
        return {mix(rim,(up+down)*.5f,z2)+mixedSky(normalMoment),offAxis(n)+(up-down)*(.5f*z)};
    }
    inline Response projected(V n,F z,F z2)const{return projected(n,z,z2,n*z);}

    inline V ambient(V n)const{
        F z=dot(normal,n);
        F u=z*z;
        u=u+.08203125f*(1.f-u)*(1.f-5.f*u);
        auto q=projected(n,z,u);
        return positive(q.even+q.odd);
    }
    // Illuminate the upper hemisphere with the same gas and cloud dome
    // seen in reservoirs. The lower hemisphere is the reflected light of
    // actual ground. Interpolate the two supports independently.
    inline F reflectLand(bool broad=false){
        const auto* p=localReturn;
        const V step=(normal-V(p->normal))*1.e7f;
        const F d2=dot(step,step);
        F air=smooth(47200.f*47200.f,4900.f*4900.f,d2)*p->skyFade;
        skyWeight=air;
        F land=smooth(900.f*900.f,160.f*160.f,d2)*p->fade;
        if(!any((air+land)>0.f))return F(0.f);
        V skyRim=rim-down*.5f;
        up=mix(up,V(p->sky),air);
        if(p->worlds&&!broad)lightFrom(*p,air);
        down=mix(down,V(p->lower),land);
        rim=mix(skyRim,V(p->edge),air)+down*(.5f*(1.f-land))+V(p->horizontal)*land;
        for(int i=0;i<3;i++)first[i]=mix(first[i],V(p->dipole[i]),air)+V(p->first[i])*land;
        return land;
    }
    // A solid angle hidden by an intervening crown contains its
    // reflected and transmitted light, not another patch of sky.
    // The local horizon has already removed (1-opened) of the sky.
    // Overlap by the smaller covered angle to avoid doing that twice.
    // Diffuse transport through foliage. Incident sunlight is projected
    // onto the top of the stand. A low sun cannot brighten its underside
    // through the planet. Downward transmission has a broad component
    // from gaps between leaves and a coloured one from the leaves.
    inline V understorey(V returned,F cover)const{
        // Starlight has no beam that could come through in spots: below a crown it is only what the gaps show of the sky.
        const V daylight=positive(up-stars*.85f);
        const V beams=(primary?keyLight*sat(dot(normal,sun)):V(0))+
                      (warm?red*sat(dot(normal,amber)):V(0));
        const V ground=positive(down);
        const F closed=sat(cover);
        // Scattered light travels sideways from lit gaps into the part of
        // the understory that is screened from both stars. Split top and
        // side flux using canopy area, without opening a new direct ray.
        const F links=closed*(.39f-.16f*closed);
        const F edge=4.f*closed*(1.f-closed);
        const F skyPass=.44f-.15f*closed+.18f*edge;
        // Lit canopy edges are extended sources. Use the measured horizontal
        // irradiance separately from the already screened zenith.
        const V side=positive(rim-ground*.5f-starside*.85f);
        const V lumen=daylight*skyPass+ground*(.74f+.22f*edge)+side*(.66f+.18f*edge);
        // Light passing through a leaf combines with returned local pigment.
        // Ground light reaches the underside without crossing the crown.
        const V backlit=positive(beams)*V(.141f,.216f,.103f);
        const V transmitted=backlit*(.72f-.20f*closed+.31f*edge);
        // Two additional diffuse round trips between floor and crown.
        // Each loses transmitted and absorbed power before the next.
        return (positive(returned)+lumen+transmitted)*(1.f+links*(1.f+links));
    }
    inline V closure(V source,F z,F opened,F cover,V returnLight)const{
        return closure(source,z,opened,cover,returnLight,understorey(returnLight,cover));
    }
    // Both faces of a leaf share the light below the same crown.
    inline V closure(V source,F z,F opened,F cover,V returnLight,V below)const{
        F a=.5f*(1.f+z);
        V upper=positive(source-down*(1.f-a));
        F additional=hi(0.f,cover-(1.f-opened));
        // Only newly occluded solid angle can replace sky with a
        // reflected ray. Nothing returns through a sealed opening.
        // Obstacles local to a root still see the luminous undersides
        // of surrounding leaves. Exclude the portion already hidden
        // from the upper dome. Carry reflected power through the hole.
        const F visible=lo(opened,sat(additional));
        const V wrapped=positive(returnLight)*(a*(1.f-opened)*sat(cover)*opened);
        return positive(source*opened-upper*additional)+below*(a*visible)+wrapped;
    }
    inline V groundSky(V n,V p,F stand,V pigment,V& upper)const{
        upper=up;
        V response=ambient(n);
        if(!landEnabled())return response;
        F cover=sat(stand),range=dot(p,p);
        if(localReturn&&localReturn->cover)cover=localReturn->closure(p,cover);
        if(!any(cover>0.f))return response;
        // A lamina seen from below. The visible pigment is an amplitude,
        // sampled on the same geographic stand as the surface.
        V rho=pigment*pigment;
        V bounced=rho*(down*.5f+up*.125f+keyLight*(.082f*sat(dot(normal,sun)))+
                                   red*(.082f*sat(dot(normal,amber))));
        if(localReturn&&localReturn->cover)bounced=mix(bounced,V(localReturn->leaf),smooth(160.f*160.f,56.f*56.f,range));
        // The rough interface and the diffuse layer below it face
        // the same canopy aperture. No reflected sky comes through a
        // leaf twice.
        upper=mix(up,understorey(bounced,cover),cover);
        return closure(response,dot(n,normal),F(1),cover,bounced);
    }
    // Irradiance is a geodetic field. Resolve the same two atmospheric
    // columns and their directional moments for a root, a crown and
    // the ground seen through them. Directions are in body axes.
    static inline V(*landFloor)(V n,V fixed)=nullptr;      // PERI_LAND_FLOOR, see land-floor.hpp
    const pelagic::Eclipse* aperture=nullptr;
    IN_LIGHT void at(V n,F h,float seconds,const pelagic::Eclipse* eclipse,F footprintMetres=0,const float* cloud=nullptr)
#ifdef PART_LIGHT
    {
        aperture=eclipse;
        normal=n;sun=key();amber=sunlight();
        primary=warm=false;
        F height=h*1.e-6f;
        F z=hi(0.f,height-.00779f);
        V floor(.087f,.142f,.063f);if(landFloor)floor=landFloor(n,floor);
        orbital=nullptr;
        skyWeight=0.f;stars=starside=V(0);
        V night=NightBudget::glow(n);
        up=night;down=night*floor;rim=(up+down)*.5f;
        first[0]=V(0);first[1]=V(0);first[2]=V(0);
        const bool sea=!any(z>0.f);
        const bool lower=atmosphere::fields[0].valid()&&nimbus::water()&&!any(z>.000320f);
        auto star=[&](V axis,V incident,bool second,V& direct){
            F mu=dot(normal,axis);
            // No gas, twilight or horizon return in the zero-angle
            // cell of the lowest row. Never cull elevated twilight.
            if(sea&&!any(mu>-.27f)){direct=V(0);return false;}
            V unoccluded=sea?boundary::gas(mu,second):
                         radiometry::beam(0,normal,z,mu,second?.0029f:.0055f,seconds);
            F light=1.f;
            auto reached=(mu>-.059f)&(unoccluded.x+unoccluded.y+unoccluded.z>.000001f);
            if(any(reached)&&nearsky::there()){
                // The observer, ground, water, canopy and masonry have
                // the same two sources at every distance. The older
                // coarse atlas describes a different atmosphere.
                const double instant=eclipse&&eclipse->nearest?eclipse->now:double(seconds);
                const auto& lamps=ephemeris::sun();
                float radius=float(second?lamps.amberAngle:lamps.mainAngle);
                const F cone=footprintMetres*1.e-6f;
                const F span=sel(reached,height,F(.09f));
                light=sel(reached,nearsky::shade(normal,normal*(10.f+height),span,axis,instant,cone,radius,::synoptic::revision()),light);
            }else if(any(reached)){
                // Keep the solved spectral beam and diffuse moments at
                // every scale. Project shadow support onto the receiver.
                // A zero-cone atlas lookup for an orbital texel would
                // build an entire 44-slice volume behind each sample.
                F local=smooth(1800.f,320.f,footprintMetres);
                V p=normal*(10.f+height);
                bool volume=!second&&eclipse&&eclipse->supportWeight>0.f&&atmosphere::fields[0].valid();
                // The broad level's limb only uses the hydrostatic
                // column on the nightward edge. Its coefficient is
                // exactly zero on the illuminated side of the disc.
                bool fallback=!volume||any(reached&((local>0.f)|
                              (dot(p,eclipse->beam)<.085f*eclipse->radius)));
                // The detailed chart has no coarse contribution on
                // narrow daylight footprints. A fully admitted packed
                // beam also replaces the entire fine sample. Require
                // saturation across the packet before omitting either.
                if(volume&&fallback){
                    if(eclipse->covered(p,height,footprintMetres*1.e-6f))fallback=false;
                    else if(cloud&&all(dot(p,eclipse->beam)>.17f*eclipse->radius))fallback=false;
                }
                F broad=1;
                if(fallback)broad=lower?boundary::lower(normal,height,axis,mu,seconds):
                    radiometry::visibility<0>(normal,height,axis,seconds,nullptr);
                if(volume){
                    F cone=footprintMetres*1.e-6f;
                    F fine=broad;
                    if(any(reached&(local>0.f))){
                        if(cloud){
                            // The packed beam becomes fully visible above
                            // mu=.084. Give the angular reconstruction the
                            // same projected width as it hands off.
                            F share=smooth(.084f,.168f,dot(p,eclipse->beam)*(1.f/eclipse->radius));
                            fine=F(*cloud);
                            if(any(share<1.f))fine=mix(eclipse->ground(p,height,broad,cone),fine,share);
                        }else fine=eclipse->ground(p,height,broad,cone);
                    }
                    // The atlas stores solved droplet transmission, not the
                    // unresolved vertical condensate. Project planetary
                    // samples into its broad levels to preserve cloud gaps.
                    if(any(reached&(local<1.f))){
                        F shell=sel(reached&(local<1.f),boundary::shell(height),F(11));
                        broad=eclipse->visibility(p,shell,broad,cone);
                    }
                    broad=sel(local>.99999994f,fine,sel(local>0.f,mix(broad,fine,local),broad));
                }
                light=sel(reached,broad,light);
            }
            direct=incident*unoccluded*light;
            V ground=(sea?unoccluded:boundary::gas(mu,second))*light;
            auto coefficients=sea?boundary::moments(mu,floor,ground):
                                  radiometry::Coefficients(0).read(z,mu,floor,ground);
            // Cloud droplets return a portion of the intercepted beam
            // to the lower hemisphere. Use projected power so a grazing
            // sun cannot supply daylight to a shadowed winter slope.
            V intercepted=incident*unoccluded*(hi(0.f,mu)*(1.f-light));
            const bool column=!second&&eclipse&&eclipse->supportWeight>0.f&&
                              atmosphere::fields[0].valid()&&nimbus::water();
            F returnFraction=column?boundary::cloudReturn(light,mu):.157f+.174f*light;
            V scatter=intercepted*returnFraction;
            V diffuse=incident*coefficients.sky+scatter;
            V reflected=incident*coefficients.ground+scatter*floor;
            // E[z²] = 1/3 over all receiver orientations. Recover
            // the equatorial value from the mean and polar values.
            V edge=incident*(coefficients.mean*1.5f-(coefficients.sky+coefficients.ground)*.25f);
            up=up+diffuse;down=down+reflected;
            // The overcast sky L(u) is proportional to 1 + 2u.
            // Unit zenith irradiance gives a spherical mean 3/7.
            // Interpolate the equatorial coefficient from that mean.
            if(column){
                // A vertical overcast column occludes the clear-sky
                // angular moment in proportion to its projected cover.
                // Leave the clear twilight field intact at the horizon.
                V covered=incident*(coefficients.sky*(11.f/28.f)+coefficients.ground*.5f);
                F veil=sat(1.f-light);
                rim=rim+edge+scatter*((floor+V(1))*.5f);
                rim=rim+(covered-edge)*(veil*sat(mu))-scatter*((3.f/28.f)*veil);
            }else rim=rim+edge+scatter*((floor+V(1))*.5f);
            V tangent=axis-normal*mu;
            tangent=tangent*(1.f/sqrtF(hi(.0001f,dot(tangent,tangent))));
            V gradient=incident*coefficients.tangent*(2.f*light);
            first[0]=first[0]+gradient*tangent.x;
            first[1]=first[1]+gradient*tangent.y;
            first[2]=first[2]+gradient*tangent.z;
            auto active=(direct.x+direct.y+direct.z)>.000001f;
            direct=sel(active,direct,V(0));
            return any(active);
        };
        // A body between one of the emitters and this surface removes
        // irradiance before either the clear-air or cloud calculation.
        // Evaluate at the receiver, including each star's own parallax.
        V white=radiometry::primary(),companion=radiometry::amber();
        if(const auto* path=radiometry::AtmosphereTransit::get(ephemeris::time())){
            auto incident=path->at(normal*(10.f+height));
            white=white*incident.key;
            companion=companion*incident.rim;
        }
        primary=star(sun,white,false,keyLight);
        warm=star(amber,companion,true,red);
        // The stars and the galaxy, brighter from one side, so slopes and stones keep a dark one. The solution near the eye holds the same light (arbor-solve.hpp).
        if(nightfall::Eye::used>0.f&&any(nightfall::depth(n)>0.f)){
            const V sky=nightfall::starlit(n,n,0),east=norm(cross(n,V(.123f,.871f,.476f))),north=cross(n,east);
            const V e=nightfall::starlit(east,n,0),w=nightfall::starlit(-east,n,0),a=nightfall::starlit(north,n,0),b=nightfall::starlit(-north,n,0),ex=(e-w)*.5f,ey=(a-b)*.5f;
            stars=sky;starside=(e+w+a+b)*.25f;
            up=up+sky;down=down+sky*floor;rim=rim+starside+sky*floor*.5f;
            first[0]=first[0]+ex*east.x+ey*north.x;first[1]=first[1]+ex*east.y+ey*north.y;first[2]=first[2]+ex*east.z+ey*north.z;
        }
        const bool remote=worldLight&&ephemeris::body()==0;
        F ground=localReturn?reflectLand(remote):F(0.f);
        onSite.mask=0;
        if(remote){
            diffuse=up;
            onSite.apply(*worldLight,normal,height,footprintMetres,up);
            // Where the fitted ground transport has a measured local
            // opening, blend those two estimates of the same illumination.
            // Its finite support never clips the remote incident light.
            if(localReturn&&localReturn->worlds&&any(ground>0.f)){
                F entry[2]={F(0),F(0)};
                for(int i=0;i<localReturn->worlds;i++)
                    entry[i]=localReturn->returned[i].opening.sample(normal);
                onSite.blend(localReturn,entry,1.f-ground);
                up=diffuse;
                for(unsigned bits=onSite.mask;bits;bits&=bits-1){
                    const auto& beam=onSite.disc[__builtin_ctz(bits)];
                    up=up+beam.energy*sat(dot(beam.axis,normal));
                }
            }
        }
    }
#else
    ;
#endif
    // The local column is solved at the observer's ground position.
    // Once a resolved branch leaves that support it must sample the
    // weather at the branch itself, even against sky or a distant hill.
    float eyeRadius=0.f,eyeLevel=0.f,stamp=0.f,clearance=0.f;
    F coneAngle=0.f;
    template<class Local> inline void airPlane(const Local& f,float seconds){
        clearance=f.clearance;
        stamp=seconds;
        eyeRadius=f.eye;
        eyeLevel=f.level+clearance;
    }
    const Field& skyAt(V p)const{
        if(eyeRadius<=0.f)return *this;
        // An inactive lane can hold an arbitrarily distant ray miss.
        p=sel(dot(p,p)<1.e13f,p,V(0));
        V u=absV((p+normal*clearance)*(1.f/224.f));
        F detail=smooth(.61f,1.f,u.x+u.y+u.z);
        if(!any(detail>0.f))return *this;
        static thread_local Field result;
        airAt(p,detail,result);
        return result;
    }
    // Weather, dome and ground return change over hundreds of metres.
    // Along one bundle of rays solve them at fixed distances 4 m apart
    // and keep the last four: all leaves of one crown share a solution.
    // The distances do not depend on which leaf asked first.
    static inline thread_local uint32_t epoch=0;
    const Field& skyAlong(V p,V view,unsigned lanes)const{
        if(eyeRadius<=0.f)return *this;
        const Mask live=Mask(lanes)&(dot(p,p)<1.e13f);
        p=mask(p,live);
        const auto near=[&](V q){
            const V u=absV((q+normal*clearance)*(1.f/224.f));
            return smooth(.61f,1.f,u.x+u.y+u.z);
        };
        if(!any((near(p)>0.f)&live))return *this;
        F node=4.f*floorF(.25f*len(p)+.5f);
        struct Key {V ray,normal,up,down,rim,key;};
        struct Kept {Key key;F node;const void *land,*worlds;float level,stamp,detail;uint32_t epoch=0;bool live=false;Field field;};
        static thread_local Kept kept[4];
        static thread_local unsigned next=0;
        const Key now{view,normal,up,down,rim,keyLight};
        for(auto& k:kept){
            if(!k.live||k.epoch!=epoch||k.land!=localReturn||k.worlds!=worldLight||k.level!=eyeLevel||
               k.stamp!=stamp||k.detail!=NightBudget::resolved||__builtin_memcmp(&k.key,&now,sizeof now))continue;
            if(!any((absF(k.node-node)>.5f)&live)){k.field.wet=wet;return k.field;}
        }
        // Rays without a leaf take the distance of the first one that has.
        node=sel(live,node,F(node.v[__builtin_ctz(unsigned(live))]));
        Kept& k=kept[next++&3u];
        k.key=now;k.node=node;k.land=localReturn;k.worlds=worldLight;k.level=eyeLevel;
        k.stamp=stamp;k.detail=NightBudget::resolved;k.epoch=epoch;k.live=true;
        const V at=view*(-node);
        airAt(at,near(at),k.field);
        return k.field;
    }
    __attribute__((noinline)) void airAt(V p,F detail,Field& result)const{
        F radial=dot(p,p)+(2.f*eyeRadius)*dot(normal,p);
        F rise=radial/(sqrtF(eyeRadius*eyeRadius+radial)+eyeRadius);
        V local=norm(normal+p*(1.f/eyeRadius));
        result.at(local,hi(7790.f,rise+eyeLevel),stamp,aperture,coneAngle*len(p));
        result.wet=wet;
        if(all(detail>.99999994f))return;
        // One weather support spans the dry and wet return, angular
        // coefficients and both spectral sources. A full lane retains
        // the independently solved values on either SIMD width.
        auto extend=[&](V root,V& full){
            full=sel(detail>.99999994f,full,mix(root,full,detail));
        };
        if(worldLight&&(result.onSite.mask||orbital)){
            result.onSite.blend(orbital,sector,detail);
            extend(orbital?diffuse:up,result.diffuse);
        }
        if(result.orbital&&orbital==result.orbital){
            for(int i=0;i<orbital->worlds;i++)
                result.sector[i]=sel(detail>.99999994f,result.sector[i],mix(sector[i],result.sector[i],detail));
            extend(diffuse,result.diffuse);
        }
        extend(normal,result.normal);
        extend(keyLight,result.keyLight);
        extend(red,result.red);
        extend(up,result.up);
        extend(rim,result.rim);
        extend(down,result.down);
        result.skyWeight=sel(detail>.99999994f,result.skyWeight,mix(skyWeight,result.skyWeight,detail));
        for(int i=0;i<3;i++)extend(first[i],result.first[i]);
        result.primary|=primary;
        result.warm|=warm;
    }
    template<class Local> void begin(const Local& f,const pelagic::Eclipse& eclipse,float seconds){
        SoilDisk::reset();++epoch;
        visible={};sample={};city=nullptr;cast=nullptr;
        at(V(f.up),F(std::max(7790.f,f.level)),seconds,&eclipse);
        fill=display(up);
        sunRGB=display(keyLight);
        airPlane(f,seconds);
    }
    // Keep incident channels separate until the front optical layer
    // has been selected. A terrain cast at the optical centroid then
    // blocks only that star, never a lamp or the light of its companion.
    struct Contribution {
        V main=V(0),second=V(0),sky=V(0);
        inline void push(const Contribution& q,F a){
            main=mix(main,q.main,a);second=mix(second,q.second,a);sky=mix(sky,q.sky,a);
        }
        inline void sum(const Contribution& q,F a){
            main=main+q.main*a;second=second+q.second*a;sky=sky+q.sky*a;
        }
        inline void scale(F s){main=main*s;second=second*s;sky=sky*s;}
    };
    mutable Contribution sample;
    Contribution visible;
    using Cast=std::array<F,2>(*)(const void*,V,F,F,V,F);
    Cast cast=nullptr;
    const void* city=nullptr;
    // Evaluate each illuminated layer where the ray actually met
    // it. Interpolating one shadow lookup between the depths of
    // unrelated leaves samples empty space when coverage changes.
    using Resolve=void(*)(const void*,V,F,V&,V&,const void*);
    // Soil, spray and exposed rock are outside individual tree crowns.
    // Their ordinary five-argument calls never receive a root.
    struct Reception {
        Resolve run=nullptr;
        explicit operator bool()const{return run!=nullptr;}
        void operator=(Resolve transfer){run=transfer;}
        void operator()(const void* map,V p,F angle,V& white,V& amber,const void* branch=nullptr)const{
            run(map,p,angle,white,amber,branch);
        }
    } resolve{};
    const void* screenMap=nullptr;
    F screened=1.f;
    F soil=0.f,soilDepth=0.f;
    F standGap=0.f,overhead=1.f,cool=1.f;
    V groundBounce=V(0);
    V projectedGrade=V(0);
    // A shoot and the visible soil just beneath it share the same
    // resolved crown shadow. Outside this footprint a crest, sky
    // or another hill can be visible through the shoot instead.
    inline F sameRoot(V p)const{
        auto valid=soil>.0001f;
        F range=len(p);
        F delta=absF(range-soilDepth*1.e6f);
        return mask(smooth(8.f,.6f,delta)*smooth(9.f,25.f,range),valid);
    }
    V soilKey=V(0),soilWarm=V(0),soilSky=V(0);
    // At low angles the ray can meet a different storm from the one
    // under the camera. Reuse the same solved receiver for a projected
    // crown and the ground beneath it. The fallback is the local sky
    // when the blades silhouette against the sky or an opaque model.
    Field* receiver=nullptr;
    // Fully submerged lanes keep local sky lighting for the projected
    // canopy, even if an adjacent ray requires a remote land receiver.
    F receiverMask=1.f;
    const Field* crownLight=nullptr;
    const Field& skyAtCrown()const{return crownLight?*crownLight:*this;}
    inline void receiveCrown(){
        crownLight=nullptr;
        if(!receiver)return;
        auto valid=(soil>.99999f)&(receiverMask>0.f);
        if(!any(valid))return;
        if(!all(valid)){
            // A packet can straddle the shore or a tower. Complete
            // missing lanes from the local sky independently of SIMD
            // width and the workers' clipping boundaries.
            Field& q=*receiver;
            q.normal=sel(valid,q.normal,normal);
            q.wet=sel(valid,q.wet,wet);
            q.skyWeight=sel(valid,q.skyWeight,skyWeight);
            q.up=sel(valid,q.up,up);q.down=sel(valid,q.down,down);q.rim=sel(valid,q.rim,rim);
            for(int j=0;j<3;j++)q.first[j]=sel(valid,q.first[j],first[j]);
            q.keyLight=sel(valid,q.keyLight,keyLight);
            q.red=sel(valid,q.red,red);
            q.primary|=primary;q.warm|=warm;
        }
        crownLight=receiver;
    }
    inline F surface(F depth){
        auto present=(soil>0.f)&(absF(depth-soilDepth)<1.e-12f);
        soil=mask(soil,present);
        soilKey=sel(present,soilKey,V(0));
        soilWarm=sel(present,soilWarm,V(0));
        soilSky=sel(present,soilSky,V(0));
        return soil;
    }
    // Attenuate each direct beam by its own visibility. The optional
    // stone form factor applies to diffuse skylight alone. Keep the
    // local ground return, electric light and foreground radiance.
    bool adjusted=false;
    V groundLoss;
    inline void groundShadow(V& color,F blocked,F hit,F amberBlocked=0.f,bool moreShadows=true,F closure=0.f){
        auto valid=((blocked>0.f)|(amberBlocked>0.f)|(closure>0.f))&(soil>0.f)&(absF(hit-soilDepth)<1.e-12f);
        if(!any(valid))return;
        F loss=mask(sat(blocked),valid);
        F other=mask(sat(amberBlocked),valid);
        F sky=mask(sat(closure),valid);
        if(landEnabled()){
            overhead=overhead*(1.f-loss);
            cool=cool*(1.f-other);
        }
        V drop=saturate(soilKey*loss+soilWarm*other+soilSky*sky);
        V power=color*color;
        V substrate=positive(power-visible.main-visible.second-visible.sky);
        color=sel(valid,display(power-substrate*drop),color);
        if(moreShadows){
            V inv(1.f/hi(.000001f,1.f-drop.x),1.f/hi(.000001f,1.f-drop.y),1.f/hi(.000001f,1.f-drop.z));
            soilKey=soilKey*(1.f-loss)*inv;
            soilWarm=soilWarm*(1.f-other)*inv;
            soilSky=soilSky*(1.f-sky)*inv;
        }
        groundLoss=adjusted?groundLoss+(V(1)-groundLoss)*drop:drop;
        adjusted=true;
    }
    inline void mark(F alpha,F metres){
        // Commit incoming power only to active projected lanes.
        alpha=mask(alpha,screened>0.f);
        visible.push(sample,alpha);
        coverage=coverage+(1.f-coverage)*alpha;
        moment=moment*(1.f-alpha)+mask(metres*alpha,alpha>0.f);
    }
    // Every contact in a packet samples the same shutter, with the
    // actual bed slope and pigment and each star's own resolved aperture.
    // The analytic shoot term already excludes SunBrush's resolved share.
    __attribute__((noinline)) V soilDifference(SoilDisk::Hit hit)const{
        const auto& bed=*hit.disk;
        auto& m=SoilDisk::memory()[(reinterpret_cast<uintptr_t>(&bed)>>6)%64];
        if(m.disk!=&bed||m.screen!=screenMap){
            V n=bed.normal;
            V a=primary?keyLight*sat(dot(n,sun)):V(0);
            V b=warm?red*sat(dot(n,amber)):V(0);
            if(resolve)resolve(screenMap,bed.at,F(0.f),a,b);
            V sky=closure(ambient(n),dot(normal,n),1.f-bed.sky,
                          localReturn->closure(bed.at),V(localReturn->leaf));
            V power=bed.rho*(sky+a*(1.f-bed.key)+b*(1.f-bed.amber));
            // Hand the aperture back to the wider field at the near
            // limit of sameRoot. Equal local radiance is an identity.
            m.difference=(power-down)*smooth(9.f,6.88f,len(bed.at));
            m.screen=screenMap;m.disk=&bed;
        }
        const int i=hit.lane;
        const V e=m.difference;
        return V(e.x.v[i],e.y.v[i],e.z.v[i]);
    }
    // A shoot with no independently traced solar aperture has just
    // one measured opening. Use it for both stars. Solid receivers
    // still provide their own beam. Directional callers below supply
    // a separate opening and never multiply it by the same gap twice.
    template<int family,bool sparse=false>
    inline V shade(V color,V n,V view,V p,F opened,F gloss=.53f)const{
        return shade<family,sparse>(color,n,view,p,opened,gloss,
                                   family==0?F(1.f):sat(opened));
    }
    template<int family,bool sparse=false> inline V shade(V color,V n,V view,V p,F opened,F gloss,F exposure,F hidden=0.f,const Field* point=nullptr,F timber=0.f,V* crownFlux=nullptr,const void* emitter=nullptr)const{
        return shade<family,sparse>(color,n,view,p,opened,gloss,exposure,hidden,point,timber,crownFlux,emitter,opened);
    }
    // Both directional apertures are absolute when supplied. A leaf
    // can see the companion through a gap while most of its sky is shut.
    template<int family,bool sparse=false> inline V shade(V color,V n,V view,V p,F opened,F gloss,F exposure,F hidden,const Field* point,F timber,V* crownFlux,const void* emitter,F warmExposure,SoilDisk::Hit bed={},unsigned receivers=~0u)const{
        constexpr bool leaf=family!=0;
        constexpr bool canopy=family>=2;
        // Aggregated stands alone are tied to the terrain sample.
        const auto& site=point?*point:family==3?skyAtCrown():family==1&&receivers?skyAlong(p,view,receivers):skyAt(p);
        // A trilinear density gradient can be arbitrarily short. Restore
        // physical cosines and orient the visible side toward the ray.
        F length2=dot(n,n);
        n=sel(length2>.000001f,n*(1.f/sqrtF(hi(.000001f,length2))),view);
        F face=dot(n,view);
        n=sel(face<0.f,-n,n);
        face=sat(absF(face));
        V oriented=n;
        F coherent=1.f;
        if constexpr(family==4||family==6){
            // A visible population of unoriented laminae has density
            // (n.view) / pi on the front hemisphere. Its first moment
            // is 2/3 view. Coherent leaf normals retain their own pole.
            // Project the aligned fraction with its actual cosine.
            // A randomly oriented lamina contributes half its area.
            F aligned=lo(.953f,length2);
            F projected=aligned*face;
            coherent=projected/(projected+.5f*(1.f-aligned));
            // A resolved leaf is one two-sided surface. Only the
            // unresolved projected area has a distribution of normals.
            if constexpr(family==6)
                coherent=mix(coherent,sat(length2),sat(hidden)*(1.f-sat(timber)));
            n=mix(view*(2.f/3.f),oriented,coherent);
            face=sat(dot(n,view));
        }
        if constexpr(family==3){
            // A filtered crown is a distribution of visible normals.
            // Keep the first moment measured on the branch field. At
            // grazing incidence the exposed silhouette is its upper
            // half, whose unit semicircle has centroid 4/(3 pi).
            F mu=sat(dot(view,site.normal));
            // Orthographic projection weights the lit hemisphere by
            // (1 + mu). Its transverse first moment scales as sin(theta).
            // Where other trees hide the lower branches, move that
            // centroid towards the exposed outer part of the crown.
            F rise=(.42441318f+.238f*hidden)*sqrtF((1.f-mu)/(1.f+mu));
            n=n*.337f+site.normal*rise;
            // Transfer the same height response as TreeRange::draw.
            F upper=.51f*rise;
            opened=sat(opened+.463f*upper);
            color=color*(1.f+.379f*upper);
            face=sat(dot(n,view));
        }
        F tilt=dot(n,site.normal),z2=tilt*tilt;
        if constexpr(family==4||family==6){
            // Projected isotropic laminae have second moment
            // (I + view view^T) / 4. Average the normal distribution,
            // not the square of its shortened first moment.
            F diffuse=.25f*(1.f+sq(dot(view,site.normal)));
            F seen=sq(dot(oriented,site.normal));
            {
                // E[z^4] over the projected hemisphere of leaves.
                F c=sq(dot(view,site.normal));
                F fourth=.125f+.25f*c-c*c*(1.f/24.f);
                diffuse=diffuse+.08203125f*(1.f-6.f*diffuse+5.f*fourth);
                seen=seen+.08203125f*(1.f-seen)*(1.f-5.f*seen);
            }
            z2=mix(diffuse,seen,coherent);
        }else if constexpr(family==3){
            F length=sat(dot(n,n)),theta=z2;
            z2=z2+(1.f-length)*(1.f/3.f);
            {
                F f=(35.f*theta-30.f*length)*theta+3.f*length*length;
                z2=z2+.01171875f*(f-12.f*theta+4.f*length);
            }
        }else z2=z2+.08203125f*(1.f-z2)*(1.f-5.f*z2);
        V normalMoment=n*tilt;
        if constexpr(family==4||family==6){
            // Same projected second moment as z2. The isotropic part
            // lies along up and vanishes on the tangent plane.
            normalMoment=mix(view*(.25f*dot(view,site.normal)),oriented*dot(oriented,site.normal),coherent);
        }
        auto projected=site.projected(n,tilt,z2,normalMoment);
        V light=positive(projected.even+projected.odd)*opened;
        V back=positive(projected.even-projected.odd)*opened;
        F rooted=0;
        if constexpr(family==1||sparse){
            if(landEnabled()&&localReturn)rooted=sameRoot(p);
            if constexpr(family==1)if(receivers)rooted=mask(rooted,Mask(receivers));
        }
        if constexpr(family!=3){
            // The projected stand remains over a rooted lamina when the
            // local crown volume is empty or outside its measured range.
            if(localReturn&&((localReturn->cover&&localReturn->cover->filled)||
                ((family==1||sparse)&&projectedGap()))){
                F occulted=localReturn->closure(p,rooted*standGap);
                if(any(occulted>0.f)){
                    V leafLight(localReturn->leaf);
                    if constexpr(family==1||sparse){
                        if(!localReturn->cover)leafLight=groundBounce;
                        else leafLight=mix(leafLight,groundBounce,
                            rooted*smooth(50.f*50.f,132.f*132.f,dot(p,p)));
                    }
                    const V below=site.understorey(leafLight,occulted);
                    light=site.closure(positive(projected.even+projected.odd),tilt,opened,occulted,leafLight,below);
                    back=site.closure(positive(projected.even-projected.odd),-tilt,opened,occulted,leafLight,below);
                }
            }
        }
        if constexpr(family==1||sparse){
            if(bed.disk&&localReturn)
                SoilDisk::project<sparse>(bed,p,n,view,oriented,coherent,
                                          soilDifference(bed)*opened,light,back);
        }
        F halfAngle=.0f;
        V rho=color*color,tau(0);
        if constexpr(leaf){
            // Reflect and transmit through one cuticle. Layered crowns
            // also absorb along an unresolved path through the clump.
            const Membrane tissue=foliage::tissue(color,face,site.wet,gloss);
            rho=tissue.reflected;
            tau=tissue.transmitted;
            if constexpr(family==6){
                // The covered area separates single membranes, stacked
                // laminae and actual axes. Bare wood transmits no sky.
                F layered=.158f+.468f*opened*opened;
                tau=tau*(mix(layered,F(1.f),hidden)*(1.f-timber));
                V bark=V(.232f,.158f,.096f)*(1.f-.237f*site.wet);
                rho=mix(rho,bark*bark,timber);
            }else if constexpr(canopy&&!sparse)tau=tau*(.158f+.468f*opened*opened);
            halfAngle=.21f-.103f*gloss-.041f*site.wet;
        }
        if constexpr(leaf)back=diffusePath(light,back);
        sample.sky=light*rho+back*tau;
        auto star=[&](V direction,V power){
            F cos=dot(n,direction);
            F front=hi(.0f,cos),through=hi(.0f,-cos);
            if constexpr(family==4||family==6){
                // Projected mean absolute cosine for isotropic leaves
                // is 4/(3 pi) times sqrt(1-c*c)+c*asin(c). Fit in c*c
                // with exact endpoints and hemispherical mean. The
                // resulting half-cosine error is under 0.00028.
                F u=sat(sq(dot(view,direction)));
                F mean=.424413182f+u*(.217f+u*(-.006197724f+.031451209f*u));
                F magnitude=mean+(absF(dot(oriented,direction))-mean)*coherent;
                front=hi(.0f,.5f*(magnitude+cos));
                through=hi(.0f,.5f*(magnitude-cos));
            }else if constexpr(canopy){
                // First clamped cosine moment of an unresolved spray.
                // Integrating opposite signs separately prevents the
                // shaded side from acting as an extra forward emitter.
                F variance=.059f+.094f*sq(1.f-opened);
                F spread=variance*(1.f-sq(cos));
                if constexpr(family==3){
                    // Sum of the three coordinate variances of unit
                    // normals is 1 - |E[n]|². Retain the unresolved
                    // spread along each axis after the branch average.
                    spread=hi(spread,(1.f-dot(n,n))*(1.f/3.f));
                }
                F magnitude=sqrtF(sq(cos)+spread);
                front=.5f*(magnitude+cos);
                through=.5f*(magnitude-cos);
            }
            // A visible branch does not open a second path for sunlight.
        // Through a resolved back face use its actual incidence. In
        // a projected distribution the two integrals stay separate.
            if constexpr(family==1)through=leafPath(through);
            else if constexpr(family==4||family==6){
                // For random projected plates E(mu^2)=(1+v^2)/4.
                // Integrate the long oblique path in the rear lobe.
                // At a resolved tip this is exactly leafPath(-mu).
                const F v2=sq(dot(view,direction));
                const F spread2=.25f*(1.f+v2);
                const F moment=mix(spread2,sq(dot(oriented,direction)),coherent);
                const F path=sat(moment/hi(.00001f,front+through));
                through=through*(.383f+.617f*path);
            }
            V response=rho*front+tau*through;
            if constexpr(family==1||family==6){
                V sum=direction+view;
                F h=sat(dot(sum,n)/sqrtF(hi(.0001f,dot(sum,sum))));
                F lobe=halfAngle/sq(1.f-(1.f-halfAngle)*sq(h));
                F strength=(.013f+.01f*site.wet)*gloss*front/hi(.35f,face+front);
                if constexpr(family==6)strength=strength*(coherent*hidden*(1.f-timber));
                response=response+V(1)*(strength*lobe);
            }
            return response*power;
        };
        sample.main=site.primary?star(site.sun,site.keyLight*sat(exposure)):V(0);
        sample.second=site.warm?star(site.amber,site.red*sat(warmExposure)):V(0);
        if constexpr(family==1||sparse){
            if(landEnabled()&&localReturn&&any(rooted>0.f)){
                // Resolve the light incident on a stand, then distribute the
                // fraction intercepted by its crown between downward
                // transmission and return from the neighbouring ground.
                const V caught=(sample.main*(1.f-overhead)+sample.second*(1.f-cool))*rooted;
                const V tint=site.localAlbedo()*.66f+V(.041f,.076f,.027f);
                sample.sky=sample.sky+positive(caught)*tint;
                sample.main=sample.main*(1.f-rooted*(1.f-overhead));
                sample.second=sample.second*(1.f-rooted*(1.f-cool));
            }
        }
        if(resolve){
            // A narrow leaf may touch just one pixel. Extrapolating its
            // plane across the other rays can cross the horizon and
            // force lookups in unrelated shadow maps. Supply one real
            // crossing for those lanes, retaining each visible hit.
            V target=p;
            if constexpr(family==1){
                if(receivers&&!all(Mask(receivers))){
                    const int k=__builtin_ctz(receivers);
#if defined(__AVX512F__)
                    auto fill=[&](F a){return F(_mm512_mask_permutexvar_ps(a.v,~receivers,ivec(k),a.v));};
                    target=V(fill(p.x),fill(p.y),fill(p.z));
#else
                    target=sel(Mask(receivers),p,V(p.x.v[k],p.y.v[k],p.z.v[k]));
#endif
                }
            }
            resolve(screenMap,target,coneAngle,sample.main,sample.second,emitter);
        }
        V result=sample.main+sample.second+sample.sky;
        if(metropolis::pelagosLamps()){
            metropolis::PlantsAsk plants(2);auto lamp=metropolis::lampLight(p,(family==4||family==6)?oriented:n,view,.793f-.371f*gloss);
            // The aggregate crown resolves natural visibility after
            // this evaluation. Preserve its own unshadowed lamp term.
            if constexpr(family==3||family==4){
                if(crownFlux)*crownFlux=lamp.front*rho+lamp.back*tau;
            }
            if(LampDepth::slant()>0.f){const V let=LampDepth::over?LampDepth::through(*LampDepth::over,rho+tau):V(sat(opened),sat(opened),sat(opened));lamp.front=lamp.front*let;lamp.back=lamp.back*let;}
            result=result+lamp.front*rho+lamp.back*tau;
        }
        return result;
    }
    // Fractions carried here are already premultiplied by the
    // projected area. Keep the energy of the underlying layer and
    // electric light unchanged when a natural object hides a star.
    // Integrate light reaching a blocker from neighbouring surfaces.
    // The projected incident field normalises the returned hemispheres.
    // Each channel stays below unity, even in a bright snow basin.
    inline V localAlbedo()const{
        const V incident=positive(up)
              +(primary?positive(keyLight)*sat(dot(normal,sun)):V(0))
              +(warm?positive(red)*sat(dot(normal,amber)):V(0));
        const V wall=positive(rim-down*.5f);
        const V secondary=positive(down)*.84f+wall*.63f;
        const V sum=incident+secondary*2.35f;
        return V(secondary.x/hi(.000001f,sum.x),secondary.y/hi(.000001f,sum.y),
                 secondary.z/hi(.000001f,sum.z));
    }
    inline void screen(V& color,F keyBeam,F redBeam,F openness){
        V total=color*color;
        V known=visible.main+visible.second+visible.sky;
        auto limited=[](F known,F all){return lo(1.f,all/hi(.0000001f,known));};
        V scale(limited(known.x,total.x),limited(known.y,total.y),limited(known.z,total.z));
        visible.main=visible.main*scale;
        visible.second=visible.second*scale;
        visible.sky=visible.sky*scale;
        // Intercepted flux scatters off the intervening surface. Carry
        // diffuse return separately from the remaining direct lobes.
        const V shade=visible.main*(1.f-keyBeam)+visible.second*(1.f-redBeam);
        const V dome=visible.sky*(1.f-openness);
        const V back=localAlbedo();
        V loss=shade+dome-(shade*.78f+dome*1.25f)*back;
        visible.main=visible.main*keyBeam;
        visible.second=visible.second*redBeam;
        visible.sky=visible.sky*openness;
        color=sel(coverage>.0001f,display(total-loss),color);
    }
    // A partially covered surface still receives the two shadows at
    // its actual depth. Its power below the foliage already contains
    // the uncovered fraction. Never attenuate the resolved leaves twice.
    inline F bedRange(F range)const{
        F bed=sel(soil>.0001f,soilDepth*1.e6f,range);
        return sel(coverage>.99999f,F(96),bed);
    }
    inline void screenBed(V& color,V tint,V background,F bed,F warmBed,bool update,F closure=0.f){
        F active=coverage+(1.f-coverage)*soil;
        if(!any(active>.0001f)){color=background;return;}
        V power=color*color;
        V residual=positive(power-visible.main-visible.second-visible.sky);
        V white=tint*sat(bed),amber=tint*sat(warmBed);
        // soilSky is the remaining diffuse sky above ground return.
        // Do not multiply the stored sky by the full foliage mask a
        // second time. Local occlusion loses direct light, but returns
        // the colour of the canopy and the ground into that solid angle.
        const V screenDirect=positive(soilKey*white+soilWarm*amber);
        const V skyMask=positive(soilSky*closure);
        const V returnRatio=localAlbedo();
        const V fromScreen=(screenDirect*.78f+skyMask*1.25f)*returnRatio;
        V cut=saturate(screenDirect+skyMask-fromScreen);
        V blocked=residual*cut;
        V behind=positive(residual*(V(1)-cut));
        V delta=(background*background-power)*(1.f-active);
        delta=V(hi(delta.x,-behind.x),hi(delta.y,-behind.y),hi(delta.z,-behind.z));
        color=sel(active>.0001f,display(power-blocked+delta),background);
        if(update){
            V inv(1.f/hi(.000001f,1.f-cut.x),1.f/hi(.000001f,1.f-cut.y),1.f/hi(.000001f,1.f-cut.z));
            soilKey=soilKey*(V(1)-white)*inv;
            soilWarm=soilWarm*(V(1)-amber)*inv;
            soilSky=soilSky*(1.f-closure)*inv;
        }
    }
    inline void intercept(V& color,F shade,V attenuation,V background){
        F active=coverage+(1.f-coverage)*soil;
        if(!any(active>.0001f)){color=background;return;}
        // Resolve microgeometry and its background separately. An
        // opaque shaded leaf cannot cast away its own diffuse fill.
        V power=color*color;
        V loss=attenuation*sat(shade);
        // Any previously projected contact darkening is already in
        // power. Filter only the direct part still present in the bed.
        V substrate=positive(power-visible.main-visible.second-visible.sky);
        V blocked=(visible.main+substrate*soilKey*(1.f-coverage))*loss;
        visible.main=visible.main*(V(1)-loss);

        V behind=positive(power-visible.main-visible.second-visible.sky-blocked);
        V legacy=background*background-power;
        V change=legacy*(1.f-active);
        change=V(hi(change.x,-behind.x),hi(change.y,-behind.y),hi(change.z,-behind.z));
        V result=display(power-blocked+change);
        color=sel(active>.0001f,result,background);
    }
    inline V composite(V behind,V power,F alpha,F metres){
        mark(alpha,metres);
        V result=display(mix(behind*behind,power,alpha));
        return sel(alpha>0.f,result,behind);
    }
};
inline thread_local Field flux;
// A terminal and the stars illuminating it share the same optical order.
// A partially covered surface still passes its open fraction to every
// farther surface. Its projected coverage does not decide which of two
// contacts is closer. Preserve the existing depth test for solid blockers.
struct BranchLight {
    struct Contact { F time,transmit,weight; };
    struct Signal { V power; Field::Contribution light; };
    // Each executing thread reuses this storage across packets. Retain
    // the first sample in place so a single crossing has no queue cost.
    bool active=false,filled=false;
    F area,front,reach;              // reach: farthest contact laid so far
    Contact first;
    Signal source;
    std::vector<Contact> layers;
    std::vector<Signal> values;
    inline void begin(){active=true;filled=false;pending.clear();}
    // What the contacts nearer than this distance leave of the ray.
    inline F openBefore(F metres)const{
        if(!filled)return F(1.f);
        F open=sel(first.time<metres,first.transmit,F(1.f));
        for(const auto& c:layers)open=open*sel(c.time<metres,c.transmit,F(1.f));
        return open;
    }
    // Rays on which the contacts nearer than this distance leave nothing.
    // The bound is the one from which a ray counts as closed further on.
    static constexpr float nothing=.000016f;
    using Rays=decltype(F(0.f)>0.f);
    inline Rays closed(F metres)const{
        auto full=area>1.f-nothing;
        if(!active||!filled||!any(full))return F(0.f)>1.f;
        return full&~(openBefore(metres)>nothing);
    }
    // Nothing from here on can be seen on any ray of the packet.
    inline bool shut(float metres)const{
        return active&&filled&&metres>0.f&&all(area>1.f-nothing)&&all(closed(F(metres)));
    }
    inline void lay(V energy,F alpha,F metres,F hold,F& depth){
        auto include=(alpha>0.f)&(flux.screened>0.f);
        if(!any(include))return;
        alpha=mask(sat(alpha),include);
        metres=mask(metres,include);
        F contact=sel(include,hold,depth);
        F open=1.f-alpha;
        if(!filled){
            area=alpha;
            front=contact;
            first={metres,open,alpha};reach=metres;
            source={energy,flux.sample};
            layers.clear();
            values.clear();
            filled=true;
        }else{
            // A sample i has fraction a_i times the product of the
            // open fractions ahead of it. One comparison per pair
            // updates the farther contact only, separately in each
            // lane. Ties keep their original deposition order.
            // Behind everything laid so far, no earlier share changes and
            // the light left over is already known.
            F weight=alpha;
            const bool last=!any(include&(metres<reach));
            reach=hi(reach,metres);
            auto cross=[&](Contact& prior){
                auto ahead=metres<prior.time;
                prior.weight=sel(ahead,prior.weight*open,prior.weight);
                weight=sel(ahead,weight,weight*prior.transmit);
            };
            if(last)weight=alpha*(1.f-area);
            else{cross(first);for(auto& prior:layers)cross(prior);}
            if(any(weight>0.f)){
                layers.push_back({metres,open,weight});
                values.push_back({energy,flux.sample});
            }
            area=area+(1.f-area)*alpha;
            front=lo(front,contact);
        }
        // Keep the unresolved ray available to a second crown. Report
        // the nearer half-opacity surface to the rest of the scene.
        depth=sel(area>.99999994f,front,depth);
    }
    struct Integral {
        V power;
        Field::Contribution light;
        F time,mass;
    };
    inline Integral integrated()const{
        V power=source.power*first.weight;
        F time=first.time*first.weight;
        auto light=source.light;
        light.scale(first.weight);
        for(size_t i=0;i<layers.size();++i){
            F amount=layers[i].weight;
            power=power+values[i].power*amount;
            light.sum(values[i].light,amount);
            time=time+layers[i].time*amount;
        }
        return {power,light,time,area};
    }
    // A shoot and the resolved blades replacing it are two
    // measurements of one column of foliage. Postpone its deposit
    // until the sibling cards have returned their joint absorption.
    struct Pending {
        const void* owner;
        F mass,time;
        Signal signal;
    };
    std::vector<Pending> pending;
    inline void project(const void* owner,V energy,F alpha,F metres){
        auto valid=(alpha>0.f)&(flux.screened>0.f);
        if(!any(valid))return;
        pending.push_back({owner,mask(sat(alpha),valid),mask(metres,valid),{energy,flux.sample}});
    }
    inline void emit(V energy,F alpha,F metres,F& depth){
        lay(energy,alpha,metres,sel(alpha>.48f,metres*1.e-6f,depth),depth);
    }
    inline void join(const void* owner,const BranchLight& blades,float fraction,F& depth){
        if(!blades.filled)return;
        Pending* hit=nullptr;
        if(fraction<1.f){
            for(auto& p:pending){
                if(p.owner!=owner)continue;
                hit=&p;
                break;
            }
        }
        // Evaluate the same conditional signal in every active lane.
        // Another ray may cross additional leaves in this packet.
        auto q=blades.integrated();
        q.power=q.power*fraction;
        q.light.scale(F(fraction));
        q.mass=q.mass*fraction;
        q.time=q.time*fraction;
        if(hit){
            // Only a ray that actually crossed the replacement leaves
            // may consume its projected tip here. Other rays keep the
            // original contact in traversal order until publish().
            auto matched=blades.area>0.f;
            F share=mask(hit->mass,matched);
            q.mass=q.mass+share;
            q.power=q.power+hit->signal.power*share;
            q.light.sum(hit->signal.light,share);
            q.time=q.time+hit->time*share;
            hit->mass=sel(matched,0.f,hit->mass);
            if(!any(hit->mass>0.f))hit->owner=nullptr;
        }
        F inv=1.f/hi(.0000001f,q.mass);
        q.light.scale(inv);
        flux.sample=q.light;
        emit(q.power*inv,sat(q.mass),q.time*inv,depth);
    }
    inline void publish(V& color,F& depth){
        for(const auto& p:pending)if(p.owner){
            flux.sample=p.signal.light;
            emit(p.signal.power,p.mass,p.time,depth);
        }
        if(!filled)return;
        auto q=integrated();
        auto& power=q.power;
        auto& light=q.light;
        F metre=q.time;
        F open=1.f-area;
        color=sel(area>0.f,display(power+color*color*open),color);
        // An optically solid cluster can consist entirely of thin
        // shoots. If no single shoot held depth, at least terminate
        // the accumulated opaque path at the absorption centroid.
        F contact=metre*1.e-6f/hi(.000001f,area);
        // A projected fringe can lie closer than the solid centre
        // crossing. Its contribution moves the optical centroid but
        // cannot replace an actual depth with an averaged one.
        depth=sel(front<depth,front,sel(area>.999983f,lo(depth,contact),depth));
        flux.visible.scale(open);
        flux.visible.sum(light,F(1));
        flux.coverage=flux.coverage+(1.f-flux.coverage)*area;
        flux.moment=flux.moment*open+metre;
        filled=false;
    }
    inline void finish(V& color,F& depth){
        publish(color,depth);
        active=false;
    }
};
inline thread_local BranchLight branchLight,leafLight;

// The uncovered part of a leaf pixel may see open sky through tens
// of kilometres of air. Integrate both visible segments separately.
// Opaque leaves, adjacent ground and clipped solids keep a single path.
#define PERI_RECEIVER_SPLIT 1
struct Layers {
    // At a fractional terrain edge two independent rays reach the eye.
    // Keep the near terrain and the entire through-ray until *after*
    // transport. A one-percent gap can see thousands of km of air.
    bool hasRim=false;
    bool clipped=false;
    V plane;
    F relief;
    inline void shape(V q,F weight){plane=q;relief=weight;clipped=true;}
    inline const V* clip()const{return clipped&&hasRim?&plane:nullptr;}
    V frontBed,outer;
    F area,terrain,rear;
    static inline bool skyline(){
        static const bool enabled=[]{
            const char* text="1";
            return text&&std::atoi(text)>0;
        }();
        return enabled;
    }
    inline void cut(V ground,F distance,F trans,F& alpha){
        auto split=(alpha>.000001f)&(alpha<.999999f)&(distance>0.f)&(trans>.999999f);
        if(!any(split))return;
        hasRim=true;
        area=mask(alpha,split);
        terrain=distance;
        frontBed=ground;
        // Continue the uncovered ray through the ordinary sky and
        // remote surface renderer. It carries unit conditional weight.
        alpha=sel(split,0.f,alpha);
    }
    inline void compose(V& color,F& depth){
        if(!hasRim)return;
        auto active=(area>0.f)&(depth>terrain);
        area=mask(area,active);
        hasRim=any(active);
        outer=color;
        rear=depth;
        color=sel(active,frontBed,color);
        depth=sel(active,terrain,depth);
    }
    // Preserve the actual tissue return on a transparent street crown.
    // Recovering it by subtracting a bright HDR sky loses precision.
    bool hasStreet=false;
    F streetMask=0;
    V street;
    // Fog and rain end at two different surfaces beneath a filtered
    // leaf. A sealed building can skip the garden pass entirely. Keep
    // this packet's occlusion here, including any cultivated crown
    // that replaces a wild leaf. The first moment is in metres.
    struct Path {
        F opacity=0,moment=0;
        F metres()const{return moment/hi(.00001f,opacity);}
    } precipitation;
    void urban(V color,F depth,F accounted,V display,F near,F w){
        auto present=(w>0.f)&(near>0.f);
        if(!any(present))return;
        auto partial=present&(w<.999998f)&(depth>near+.000002f);
        F fraction=mask(w,partial);
        precipitation.opacity=sel(present,fraction,precipitation.opacity);
        precipitation.moment=sel(present,near*(1.e6f*fraction),precipitation.moment);
        if(!any(partial)&&!any(maskAlpha>0.f))return;
        F ground=mask(flux.soil,absF(depth-flux.soilDepth)<1.e-12f);
        back=sel(partial,color,back);
        base=sel(partial,depth,base);
        bed=sel(partial,accounted+(1.f-accounted)*ground,bed);
        front=sel(partial,near,front);
        limit=sel(present,near,limit);
        maskAlpha=sel(present,fraction,maskAlpha);
        if(hasStreet)street=sel(partial,display,street);
        else street=display;
        streetMask=sel(present,mask(1.f,partial),streetMask);
        hasStreet=true;
    }
    V back=V(0);
    F base=0,maskAlpha=0,limit=0,front=0,bed=0;
    void remember(V color,F depth){back=color;base=depth;bed=flux.surface(depth);}
    void resolve(F depth){
        precipitation={flux.coverage,flux.moment};
        if(flux.adjusted){
            // Make the through-ray used by angular edge transport the
            // same one that was originally composed behind the leaf.
            back=display(back*back*(V(1)-flux.groundLoss));
        }
        F opacity=flux.coverage;
        F dist=flux.moment*1.e-6f/hi(.000001f,opacity);
        auto divided=(opacity>.000016f)&(opacity<.999984f)&(dist>0.f)&(base>dist+.00023f);
        if(hasRim){
            auto aperture=(area>0.f)&(absF(base-terrain)<1.e-12f);
            divided=divided|(aperture&(opacity>.000016f)&(opacity<.999984f)&(dist>0.f));
            area=sel(aperture&(opacity>.999983f),0.f,area);
        }
        maskAlpha=mask(opacity,divided);
        limit=depth;front=sel(divided,dist,F(0));
    }
    template<class Air,class Beam> inline bool transport(const Air& air,Beam* beam,
                       const Camera& camera,V ray,F width,V& color,F depth,F dust,
                       F covered,int x,int y,float space)const {
        auto divided=(maskAlpha>0.f)&(absF(limit-depth)<1.e-12f);
        bool leaves=any(divided);
        if(!leaves&&!hasRim)return false;
        // The compound color is stored as the square root of the
        // area integral. Recover the front term in linear power.
        V power=color*color-back*back*(1.f-maskAlpha);
        V local=display(power*(1.f/hi(.000001f,maskAlpha)));
        if(hasStreet)local=sel(streetMask>0.f,street,local);
        V remote=sel(divided,back,color);
        F far=sel(divided,base,depth);
        F near=sel(divided,front,F(0));
        air.apply(ray,far,width,remote,sel(far<space,F(1),dust),beam,&camera,x,y,sel(divided,bed,covered));
        if(hasRim){
            auto active=(area>0.f)&(absF(far-terrain)<1.e-12f);
            if(any(active)){
                F distance=sel(active,rear,F(0));
                V background=outer;
                air.apply(ray,distance,width,background,sel(distance<space,F(1),dust),
                          beam,&camera,x,y,F(0),sel(active,area,F(0)));
                V exposed=display(mix(background*background,remote*remote,area));
                remote=sel(active,exposed,remote);
            }
        }
        if(!leaves){color=remote;return true;}
        air.apply(ray,near,width,local,F(1),beam,&camera,x,y,F(1));
        V merged=display(mix(remote*remote,local*local,maskAlpha));
        color=sel(divided,merged,remote);
        return true;
    }
};
}
