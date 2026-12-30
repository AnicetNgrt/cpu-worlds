#include "civ-trim.hpp"
#include <memory>
#include <new>
#include "core.h"
extern "C" int peri_rt_packets(const float*,float,int,int,int,int,int,float*);
#include "maps.hpp"
#include "sky-cache.hpp"
#include "between-target.hpp"
#include "terrain.hpp"
#include "rootpack.hpp"
#include "contact-cache.hpp"
#include "civ-cut-land.hpp"
#include "ship.hpp"
#include "station.hpp"
// civ{
#include "civ-old.hpp"
// civ}
#include "habitat-drydock.hpp"
#include "weather.hpp"
#include "vents.hpp"
#include "sky-worker.hpp"
#include "aurelia.hpp"
#include "catalogue.hpp"
#ifdef PERI_PACKED_SKY
#include "star-raster.hpp"
#endif
#include "spacetime.hpp"
#include "orbit-map.hpp"
#include "wing-horizon.hpp"
#include "iris.hpp"
#include "traffic.hpp"
#include "nightglow.hpp"
#include "shared-views.hpp"

extern "C" peri_glow::Grid* peri_glow_bind(peri_glow::Grid* now) noexcept {
    auto* previous=peri_glow::sensor;
    peri_glow::sensor=now;
    return previous;
}

extern "C" void peri_air87_draw(const atmosphere::Field*,const Camera*,
                               bool,float,bool,bool,unsigned) __attribute__((weak));

namespace peri {
namespace metropolis {inline V unresolved(int id,V n,F footprint,V c,V ray,F distance);}
constexpr float farT=100000.f;
// The centre ray of a partially covered detector can entirely miss the
// ice. Aim the covered ray at the centroid of its vertical interval.
inline V coveredIce(V ray,V vertical,F width,F fraction){
    V down=ray*dot(vertical,ray)-vertical;
    F projection=dot(down,down);
    F offset=(.5f*width)*(1.f-fraction)/sqrtF(hi(1.e-10f,projection));
    V direction=norm(ray+down*offset);
    return sel((fraction>.000001f)&(fraction<.999999f),direction,ray);
}
#ifdef PERI_PACKED_SKY
__attribute__((always_inline))
#endif
inline V sky(const Maps& maps,V d,F pixel
#ifdef PERI_PACKED_SKY
             ,const stellar::StarRaster* sheet=nullptr,int x=-1,int y=-1
#else
             ,int x=-1,int y=-1
#endif
             ,const V* terrain=nullptr,const F* relief=nullptr){
    const V stars=inertial(d);
    const auto* detector=ephemeris::travelling()?&orbitmap::observer.detector:nullptr;
    const V atlas=maps.sky.sample(stars).c;
#ifdef PERI_PACKED_SKY
    const V background=sheet?
        photometry::diffuse(atlas)+sheet->render(stellar::field(),stars,pixel,*detector,x,y):
        stellar::skyLight(atlas,stars,pixel,detector);
#else
    const V background=stellar::skyLight(atlas,stars,pixel,detector);
#endif
    if(ephemeris::travelling())return orbitmap::observer.sky(d,pixel,background,x,y,terrain,relief);
    return LightTransport::star(d,pixel,background);
}
#ifdef PERI_PACKED_SKY
// On a cache miss the conservative span test has already ruled out
// all foreground objects. Generate four packets without repeating their
// visibility, depth and compositing branches.
__attribute__((noinline)) inline void unobstructed(const Maps& maps,V row,V forward,V right,F lanes,
                                                  int x,int w,float pixel,uint8_t* out,const meter::Iris& iris,
                                                  const stellar::StarRaster* sheet,int y){
#ifdef PERI_SKY_ASM_READY
    sky_worker::Incident incident[4];
    const auto* eye=ephemeris::travelling()?&orbitmap::observer.detector:nullptr;
    if(sky_worker::span(maps.sky,stellar::field(),eye,sheet,row,forward,right,lanes,x,w,pixel,y,incident)){
        for(int i=0;i<4;i++){
            const auto& a=incident[i];
            const V color=eye?orbitmap::observer.sky(a.d,a.width,a.background,x+i*16,y):
                              LightTransport::star(a.d,a.width,a.background);
            iris.capture(out+i*48,color,x+i*16,y,16);
        }
        return;
    }
#endif
    #pragma GCC unroll 4
    for(int i=0;i<4;i++){
        V d=norm(row+right*((lanes+F(2*(x+i*16)-w))*pixel));
        F cone=2*pixel*dot(d,forward);
        iris.capture(out+i*48,sky(maps,d,cone,sheet,x+i*16,y),x+i*16,y,16);
    }
}
#endif
inline int physicalLimb(){
    static const int mode=[](){
        const char* p="1";
        return p&&meter::linear()&&(*p=='1'||*p=='2')&&p[1]==0?int(*p-'0'):0;
    }();
    return mode;
}
// Refine the aperture of a luminous background through a terrain edge.
// The existing contact continues to own depth, water and foreground light.
__attribute__((noinline)) static F summitArea(const geo::Frame& frame,geo::Horizon& h,
        const LightTransport::Detector& detector,V d,F pixel,F az,F alpha,F& active,V& aperture){
    constexpr int lanes=geo::Horizon::lanes,stripe=geo::Horizon::stripe;
    constexpr int spokes=geo::Horizon::spokes;
    int first=0;
    while(first<lanes&&!(active.v[first]>0.f))++first;
    if(first==lanes)return alpha;
    const auto live=active>0.f;
    az=sel(live,az,F(az.v[first]));
    const F ix=floorF(az),j=sel(ix>spokes-1.5f,0.f,ix+1.f),mixX=az-ix;
    int prior=-1;
    for(int k=0;k<lanes;++k){
        int i=int(ix.v[k]),group=i/lanes;
        if(group!=prior){h.ready(group,h.levels-1);prior=group;}
        if((i%lanes)==lanes-1){
            prior=(group+1)%geo::Horizon::groups;
            h.ready(prior,h.levels-1);
        }
    }
    const int run=h.lastSample-h.firstSample+1;
    auto column=[&](F i){return i+floorF(i*(1.f/stripe))*float(run*stripe);};
    auto at=[&](F slot,F row){return h.gather(h.samples.get(),slot+(row-(h.firstSample-1))*stripe);};
    const F a=column(ix),b=column(j);
    const F left=at(a,F(h.lastSample)),right=at(b,F(h.lastSample));
    const V up(frame.up);
    const F r=dot(d,up),tx=dot(d,V(h.a)),ty=dot(d,V(h.b));
    const F radius=hi(1.e-6f,sqrtF(sq(tx)+sq(ty)));
    const F support=hi((h.key.lens.grid?6.e-8f:.00001f),pixel*radius);
    const F gap=(mix(left,right,mixX)-r)/support;
    // Leave the opening untouched where the native contact is absent,
    // a nearer layer owns the coverage, or the skyline is far away.
    active=active*smooth(0.f,.1f,alpha)*smooth(1.f,.7f,absF(gap))
                 *smooth(.03f,0.f,absF(sat(.5f+gap)-alpha));
    if(!any(active>0.f))return alpha;
    auto summit=[&](F index,F slot,F peak){
        // The visibility column is a prefix maximum. Find the first
        // physical knot attaining the final angle on this meridian.
        F low=h.firstSample-1,high=h.lastSample;
        for(int i=1;i<run;i*=2){
            const F mid=floorF((low+high)*.5f);
            const auto open=at(slot,mid)<peak;
            low=sel(open,mid,low);
            high=sel(open,high,mid);
        }
        F q=index*(4.f/spokes);
        if(h.key.lens.grid)for(int i=0;i<lanes;++i)q.v[i]=h.key.lens.sample(int(index.v[i]));
        const F x=absF(q-2.f)-1.f,y=sel(q>3.f,q-4.f,1.f-absF(q-1.f));
        const V bearing=norm(V(h.a)*x+V(h.b)*y);
        const F t=h.extent(h.gather(h.lattice,h.gather(h.axisAt,index)+high)*h.gather(h.reciprocal,index));
        const F dz=h.sag(t);
        const V dp=bearing*t+up*dz;
        // The final clipped polygon integrates over the whole sensor.
        // Resolve its edge to one sixteenth of a detector before clipping.
        const F band=hi(.00001f,t*(h.key.projection*(1.f/16.f)));
        const F level=h.pressure.sampleBed(frame,dp,t,band);
        const F scale=1.f+(level+frame.level)*(1.f/frame.r);
        const F xw=t*scale,yw=(level-frame.clearance)+dz*scale;
        return yw/sqrtF(hi(1.e-12f,sq(xw)+sq(yw)));
    };
    const F l=summit(ix,a,left),u=summit(j,b,right);
    // Differentiate the octahedral azimuth and the normalized ray in
    // both detector directions. The signed skyline gaps are affine to
    // first order. Their area over a square has two quadratic tails.
    const F slope=(u-l)*(h.key.lens.grid?float(h.key.lens.grid):spokes*.25f)/hi(.00001f,sq(absF(tx)+absF(ty)));
    auto derivative=[&](V axis){
        const F site=slope*(tx*dot(axis,V(h.b))-ty*dot(axis,V(h.a)));
        const F radial=dot(up,axis)-r*dot(d,axis);
        return site-radial;
    };
    const F gradX=derivative(V(detector.right)),gradY=derivative(V(detector.up));
    const F dx=absF(gradX),dy=absF(gradY);
    const F major=hi(1.e-6f,hi(dx,dy)),minor=lo(dx,dy);
    const F z=(mix(l,u,mixX)-r)/hi(1.e-8f,pixel);
    const F edge=.5f*(major+minor)-absF(z);
    const F tip=.5f*sq(hi(0.f,edge))/(major*hi(1.e-8f,minor));
    const F area=sel(edge<minor,sel(z>0.f,1.f-tip,tip),sat(.5f+z/major));
    const F final=mix(alpha,area,active);
    // Invert the projected square's CDF after the coverage taper.
    // The clipped light therefore sees exactly the aperture left open.
    const F tail=lo(final,1.f-final);
    const F pad=.5f*(major+minor)-sqrtF(hi(0.f,2.f*major*minor*tail));
    const F bias=sel(major*tail<.5f*minor,sel(final>.5f,pad,0.f-pad),major*(final-.5f));
    const auto valid=(active>0.f)&(final>.000001f)&(final<.999999f);
    aperture=sel(valid,V(gradX,gradY,bias),V(0.f));
    return final;
}

// A displaced polar ice contact can change the city ray limit before draw.
// Match banquise::draw's complete broad phase, including its cold map guard.
namespace geo::banquise {
inline bool couldReachLand(const View& v,V d,F depth){
    for(const Field& field:v.maps){
        const Map& m=field.m;const F L=float(m.l),R=float(m.R),alt=float(m.alt),mu=dot(d,V(m.n_)),seen=depth*1.e6f;
        const auto down=[&](F top){      // first distance at which the ray is `top` over the sea, coming from above
            const F b=L*mu,c=(alt-top)*(L+R+top),q=b*b-c;return sel((q>0.f)&(b<0.f),c/(-b+sqrtF(q)),F(1.e12f));};
        const bool shelves=m.shelf>0;const float high=130.f+1.55f*std::sqrt(1.6f*m.shelf);const float top=float(shelves?high:60.);
        F t=sel(F(alt)>F(top),down(top),F(.05f)),sea=down(0.f);F limit=seen;{F h,x,y;m.at(d,lo(seen,1.e7f),h,x,y);limit=sel((h<2.6f)&(sea<1.e11f)&(sea<seen*3.f+400.f),hi(seen,sea*1.0001f+1.f),seen);}      // the crest of a swell does not stand above the ice: ice lies on the water and stills it
        M alive=(t<limit)&(t<1.e11f)&(t<8.e6f*1.f+F(alt)*4.f);
        if(!any(alive))continue;
        // Outside the cold part of the sea nothing is asked.
        {F h,x,y;m.at(d,lo(sea,limit),h,x,y);const F r=sqrtF(sq(x+float(m.X0))+sq(y+float(m.Y0)));alive=alive&((r<float(m.edge)*1.02f)|(sqrtF(sq(F(float(m.X0)))+sq(F(float(m.Y0))))<float(m.edge)*1.02f));if(!any(alive))continue;}
        return true;
    }
    return false;
}
}
// Match the dry branch in littoral::traceSea and carry the precise projected
// hillside into stand optics even though no colour survives under the building.
inline bool dryCityGrade(const geo::Frame& f,const geo::Intersection& hit,V d,F pixel,V& projected){
    const auto& s=hit.field;const V n=hit.up;
    if(geo::submerged::view.active&&any(s.riverCover>0.f))return false;
    const V g=s.normal-n*dot(n,s.normal);
    const V ng=norm(n-g);
    const F metres=hi(.00001f,pixel*hit.t*1.e6f);
    const F footprint=metres/hi(.163f,-dot(d,ng));
    const F slope=sqrtF(sq(len(g))+.71f*s.slopeVariance);
    const F slopeMeters=footprint*hi(.023f,slope);
    F delta=sel(s.lake>0.f,s.raw-(f.low+s.lake),(f.level-7790.f-s.lake)+s.raw);
    delta=delta-geo::shoal::sounding(f,s);
    const F tangent=dot(d,g)/hi(.092f,absF(dot(n,d)));
    const F physical=sqrtF(.41666667f*sq(metres)*(dot(g,g)+sq(tangent)));
    const F scatter=mix(slopeMeters,physical,smooth(.58f,31.f,metres));
    const F span=hi(.017f,sqrtF(5*s.heightVariance+sq(scatter)));
    if(any(delta<span+.73f))return false;
    // A planted city plot can reuse the volcanic exposure from terrain.
    // On solved rock it depends on detailed grain. Use the full path there.
    if(volcano::enabled()&&f.solved.count&&volcano::at(f.solved,hit.dp,footprint).any)return false;
    F land=1.f,current=-1.f;
    geo::shoal::mouth(f,s,land,current);
    const V grade=s.divideGradient-n*dot(n,s.divideGradient);
    projected=grade*(sat(land)*sat(1.f-s.riverWet));
    return true;
}
// Sphere SDF has a closed form first zero along the ray. Its minimum
// signed value on the half line also drives the gaseous scattering shell.
template<class Solid,class Shelter>
inline void planet(const geo::Frame& frame,geo::Horizon* horizon,int id,V o,V d,V& color,F& depth,F& trans,F time,F pixel,float local,const geo::rootpack::Finish* ready,const sunshower::Window* storm,geo::contact_cache::Record* table,int x,int y,Solid&& solid,Shelter&& shelter,geo::igneous::Ember* ember,foliage::Layers* aperture=nullptr,daylight::LandSample* receipt=nullptr){
    const Body& b=world[id]; V p=o-V(b.pos);
    F t=-dot(p,d), r=b.radius;
    V q=p+d*t;
    F h=dot(q,q), signed2=h-r*r;
    F radial=dot(p,p)-r*r;
    F height2=sel(t>0,signed2,radial);
    Mask vis=(trans>0)&(height2<.343f*r*r);
    if(!any(vis))return;
    F w=hi(.000001f,t*pixel*r);
    F H=.018f;
    Mask hit=((t>0)&(signed2<(2*r+H)*H+w)|(F(frame.altitude)<17800.f))&vis;
    if(any(hit)){
        geo::DrySample* dry=nullptr;
        geo::Intersection contact=ready?ready->contact(frame,d,pixel,horizon):
            (id==0&&table?table->trace(frame,d,pixel,horizon,x,y,dry):geo::trace(frame,d,pixel,horizon,x,y));
        if((id==4||id==3)&&aperture&&horizon&&frame.altitude<=105000.f){
            F fraction=contact.coverage;
            if(any((fraction>.000001f)&(fraction<.999999f))){
                // For a centre above the skyline, the last distant
                // interval is an empty search result. Trace the visible
                // fraction before testing foreground geometry or light.
                d=coveredIce(d,V(frame.up),pixel,fraction);
                contact=geo::polarTrace(frame,*horizon,d,pixel,nullptr,nullptr,x,y);
                contact.coverage=fraction;
            }
        }
        if(cutland::now&&cutland::through(frame,d,pixel,contact,horizon))dry=nullptr;      // civ: the land that a town's plan has cut away
        // Accept a dry material before swell and pack ice move the hit.
        if(dry&&!all((contact.field.raw+(frame.level-7790.f))-contact.field.lake>1.f))dry=nullptr;
        geo::packice::Prepared sheet;
        if(id==0)geo::packice::contact(frame,horizon,d,contact,&sheet);
        F surface=contact.t;
        F alpha=mask(contact.coverage,hit);
        if(aperture&&id==0&&horizon&&!horizon->detail&&frame.altitude<105000.f&&ephemeris::travelling()){
            const auto& scope=orbitmap::observer;
            auto near=[&](const LightTransport::Disk& disk){
                const V offset=d-disk.axis;
                return dot(offset,offset)<sq(pixel+disk.radius);
            };
            const auto viable=(alpha>0.f)&(trans>.999999f)&(surface>.008f)&
                              (near(scope.sources.main)|near(scope.sources.amber));
            if(any(viable)){
                const F energy=maxComp(scope.sources.linear(d,pixel,V(0),&scope.plate,x,y));
                F active=mask(smooth(4.f,16.f,energy)*smooth(.008f,.025f,surface)*
                    smooth(105000.f,92000.f,F(frame.altitude)),viable);
                V slice(0);
                alpha=summitArea(frame,*horizon,scope.plate,d,pixel,contact.az,alpha,active,slice);
                if(any((absF(slice.x)+absF(slice.y))>0.f))aperture->shape(slice,active);
            }
        }
        if(aperture&&id==0&&ephemeris::travelling()&&frame.altitude>105000.f){
            // A central ray can strike the sea while a corner of the
            // detector sees the stellar surface. Test the actual support
            // of the projected square at the closest point of approach.
            const F cone=hi(.000001f,t*pixel);
            const F reach=frame.r*1.e-6f+.00779f;
            const F depthToSea=reach-sqrtF(h);
            auto band=hit&(t>0.f)&(absF(depthToSea)<cone)&(trans>.999999f);
            if(any(band)){
                const auto& sensor=orbitmap::observer;
                const F energy=maxComp(sensor.sources.linear(d,pixel,V(0),&sensor.plate,x,y));
                const auto exposed=band&(energy>4.f);
                if(any(exposed)){
                    const V normal=q*(1.f/hi(.001f,sqrtF(h)));
                    const F ax=absF(dot(normal,V(sensor.plate.right)));
                    const F ay=absF(dot(normal,V(sensor.plate.up)));
                    const F longSide=hi(1.e-5f,hi(ax,ay)),shortSide=lo(ax,ay);
                    const F z=depthToSea/cone;
                    const F edge=.5f*(longSide+shortSide)-absF(z);
                    const F corner=.5f*sq(hi(0.f,edge))/(longSide*hi(1.e-8f,shortSide));
                    const F inside=sel(edge<shortSide,sel(z>0.f,1.f-corner,corner),
                                       sat(.5f+z/longSide));
                    const F sea=mask(smooth(105000.f,182000.f,F(frame.altitude))*
                                     smooth(.5f,.01f,contact.field.bed-frame.low)*
                                     smooth(4.f,16.f,energy),exposed);
                    alpha=mix(alpha,inside,sea);
                    const auto cut=(sea>0.f)&(alpha>.000001f)&(alpha<.999999f);
                    if(any(cut)){
                        const F tail=lo(alpha,1.f-alpha);
                        const F pad=.5f*(longSide+shortSide)-sqrtF(hi(0.f,2.f*longSide*shortSide*tail));
                        const F bias=sel(longSide*tail<.5f*shortSide,sel(alpha>.5f,pad,0.f-pad),longSide*(alpha-.5f));
                        aperture->shape(sel(cut,V(0.f-dot(normal,V(sensor.plate.right)),
                            0.f-dot(normal,V(sensor.plate.up)),bias),V(0.f)),sea);
                    }
                }
            }
        }
        V c(0);
        // Contact includes the displaced bed, water surface and ice. Use
        // exactly the depth limit the ordinary material path would retain.
        metropolis::LampWanted::covered=0;
        if(solid(id,sel(alpha>.5f,surface,depth),color,depth,contact,d,pixel,alpha,trans,dry)){
            trans=0;
            return;
        }
        if(any(alpha>0)){
            // Terrain contact precedes shading, including swell and pack
            // ice. Each stellar path has its own physical occultation.
            F ashAmber=1.f;
            auto aperture=shelter(id,surface,contact,alpha,ashAmber,d);
            const metropolis::LampWanted lampsSeen_{metropolis::LampWanted::Hidden{}};
            c=geo::material(frame,contact,d,pixel,time,horizon,storm,dry,aperture.transmission[0],id==3?ashAmber:aperture.transmission[1],aperture.water,&sheet,ember,aperture.skyClosure,receipt);
            if(receipt){
                // Partial skyline apertures can include another body.
                receipt->range=surface;
                receipt->area=mask(receipt->area,(trans*alpha)>.999999f);
            }
        }
        {   // civ sea: the older settlements' far light
            const V far=metropolis::unresolved(id,contact.up,pixel*surface*1.e6f,c,d,surface*1.e6f);
            static const auto sea=[]{struct{float x,y,z,r2;}q{0,0,0,-1};const char* a="1";const char* b="1";if(a&&b&&std::atoi(a)==1&&std::atoi(b)==1){const double o[3]={5617736.046661,6085880.717216,-5617736.046661},l=std::sqrt(o[0]*o[0]+o[1]*o[1]+o[2]*o[2]),r=225000/l;q.x=float(o[0]/l);q.y=float(o[1]/l);q.z=float(o[2]/l);q.r2=float(r*r);}return q;}();
            F keep(0);if(sea.r2>0&&id==0){const V away=contact.up-V(sea.x,sea.y,sea.z);keep=sel(dot(away,away)<sea.r2,F(1),keep);}
            for(const auto& z:civold_ground::zones())if(z.body==id){const V away=contact.up-V(float(z.u[0]),float(z.u[1]),float(z.u[2]));const float r=float((z.r+32400.)/(world[id].radius*1.e6));keep=sel(dot(away,away)<r*r,F(1),keep);}
            c=sel(keep>0.f,c,far);
        }
        if(aperture){
            if(id!=0||foliage::Layers::skyline())aperture->cut(c,surface,trans,alpha);
            else{
                // At a photosphere a subpixel clearing can outshine the
                // entire foreground. Preserve both optical paths, including
                // the far chord, until they can be added in linear power.
                const auto edge=(alpha>.000001f)&(alpha<.999999f)&
                                (surface>0.f)&(trans>.999999f);
                if(any(edge)){
                    const auto lamp=ephemeris::travelling()?orbitmap::observer.sources:
                        LightTransport::Binary(ephemeris::sun());
                    const auto exposed=edge&(maxComp(lamp.linear(d,pixel,V(0),ephemeris::travelling()?&orbitmap::observer.plate:nullptr,x,y))>4.f);
                    F area=mask(alpha,exposed);
                    aperture->cut(c,surface,trans,area);
                    alpha=sel(exposed,area,alpha);
                }
            }
        }
        color=color+mask(c*(trans*alpha),hit);
        trans=trans*(1-alpha);
        depth=sel(alpha>.5f,surface,depth);
    }
    if(id==2||(id==3&&volcanism::valid()))return;
    if(physicalLimb()&&(id==0||(id==4&&atmosphere::fields[0].valid())))return;
    Mask outside=(trans>0)&vis;
    if(any(outside)){
        V n=sel(t>0,q,p)*(1/r);
        V glow=id==0?V(.071f,.42f,.99f):id==1?V(1.11f,.514f,.208f):
               id==4?V(.23f,.86f,1.f):V(.81f,.325f,.079f);
        F a=hi(0,height2/(r*r));
        F haze=(.84f/(1+138*a)+.11f/(1+12*a))*sq(sat(1-a*2.91f));
        // Only the front half of a tangent column remains when the
        // closest point is at the camera. Continue into upward rays with a
        // rational approximation to the outgoing slant column.
        F f=t*(1/r);
        F visibleColumn=sel(f>0,.5f+.5f*smooth(0,.19f,f),.5f/(1-9*f));
        haze=haze*visibleColumn;
        haze=haze*(id==2?.11f:.32f);
        F side=id==0?.48f:.11f;
        color=color+glow*mask(trans*haze*(side+.9f*sat(dot(n,key()))+.61f*sat(dot(n,sunlight()))),outside);
    }
}
inline F ringPencil(const ringsim::Ring& ring,V d,V& color,F& depth,F pixel,ringsim::Particles* rocks,F distant,F shadow,V backdrop,F after=0,bool farSide=false){
    ringsim::Column tail;
    auto q=ring.path(d,distant,tail);
    if(farSide){
        q.entry=hi(q.entry,after);
        tail.entry=hi(tail.entry,after);
    }
    F back=0;
    if(any(tail.exit>tail.entry))
        back=ring.integrate(d,color,depth,pixel,tail,shadow,backdrop,rocks,true);
    F t=q.exit;
    Mask m=(t>0)&(q.entry<t);
    if(!any(m))return back;
    F front=ring.integrate(d,color,depth,pixel,q,shadow,backdrop,rocks,farSide);
    return back*(1-front)+front;
}
inline F rings(const ringsim::Ring& ring,V d,V& color,F& depth,F pixel,ringsim::Particles* rocks,F distant,F shadow,V backdrop,F after=0,bool farSide=false){
    if(ring.detector.count&&!rocks){
        F opacity;
        auto trace=[&](V ray,V& value){
            return ringPencil(ring,ray,value,depth,pixel,nullptr,distant,shadow,backdrop,after,farSide);
        };
        if(ring.edge(d,color,pixel,distant,after,opacity,trace))return opacity;
    }
    return ringPencil(ring,d,color,depth,pixel,rocks,distant,shadow,backdrop,after,farSide);
}
// The atmospheric sphere lies entirely inside the annular hole. A
// tangent sightline can cross ring, gas and ring again. Put the far arc
// behind the entire atmospheric transfer even when the first 46 percent
// of the gas has not yet been reached. The pressure horizon is opaque,
// so only the thin band around the limb needs two compositing passes.
struct Limb {
    F stop,alpha;
    explicit Limb(F distant):stop(distant),alpha(0){}
    inline void behind(const ringsim::Ring& model,V d,F pixel,V& color,F distant){
        constexpr float base=Aurelia::R+Aurelia::bottom,cap=Aurelia::R+Aurelia::top;
        F center=-dot(model.p,d);
        V closest=model.p+d*center;
        F r2=dot(closest,closest);
        auto grazing=(center>0)&(center<distant)&(r2>base*base)&(r2<cap*cap);
        if(!any(grazing))return;
        stop=sel(grazing,center,distant);
        F far=mask(distant,grazing);
        alpha=rings(model,d,color,far,pixel,nullptr,far,1,color,center,true);
    }
};

}
namespace peri {
// The two roots along a ray multiply to |center-eye|^2 - R^2. The
// non-overlapping globes can be composed front-to-back in that order.
struct Bounds {
    int id, x0, x1, y0, y1;
    float order;
    float local=0;
    bool row(int y)const {return y>=y0 && y<y1;}
    bool packet(int x)const {return x+15>=x0 && x<x1;}
};
inline Bounds project(const Camera& c,int id,Vec center,float r) {
    Vec p{center.x-c.pos.x,center.y-c.pos.y,center.z-c.pos.z};
    auto dotp=[p](Vec v){return p.x*v.x+p.y*v.y+p.z*v.z;};
    float z=dotp(c.forward);
    Bounds b{id,0,c.w,0,c.h,dotp(p)-r*r};
    if(z<=-r){b.y1=0;return b;}
    if(z<=r+.0001f)return b;
    float zz=z*z-r*r, f=.5f*c.h/(c.tanHalf*zz);
    auto axis=[&](float a,int span,int& min,int& max){
        float offset=f*r*std::sqrt(zz+a*a),midpoint=span*.5f+f*z*a;
        min=int(std::max(-16.f,std::min(float(span+16),midpoint-offset-2.f)));
        max=int(std::max(-16.f,std::min(float(span+16),midpoint+offset+2.f)));
    };
    axis(dotp(c.right),c.w,b.x0,b.x1);axis(-dotp(c.up),c.h,b.y0,b.y1);
    return b;
}
// Outside an enclosing sphere the visible interval on a scanline
// satisfies a*x*x + 2*b*x + c <= 0. Keep the original rectangle when
// the interval can cross the eye plane.
inline Bounds interval(Bounds box,const Camera& cam,double a,double b,double c){
    if(a<=.000001)return box;
    double d=b*b-a*c;
    if(d<0){
        box.x0=cam.w+32; box.x1=-32;return box;
    }
    double s=std::sqrt(d);
    double scale=.5*cam.h/(double(cam.tanHalf)*a);
    double mid=.5*cam.w-scale*b;
    int x0=int(std::clamp(mid-scale*s-2.,-16.,double(cam.w+16)));
    int x1=int(std::clamp(mid+scale*s+2.,-16.,double(cam.w+16)));
    box.x0=std::max(box.x0,x0);box.x1=std::min(box.x1,x1);
    return box;
}
inline double dp(Vec a,Vec b){return double(a.x)*b.x+double(a.y)*b.y+double(a.z)*b.z;}
inline Vec offset(Vec a,Vec b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Bounds sphereRow(Bounds box,const Camera& cam,Vec row,Vec center,double radius){
    Vec u=cam.right,p=offset(cam.pos,center);
    double q=dp(p,p)-radius*radius;
    if(q<=0)return box;
    double x=dp(p,u),z=dp(p,row);
    return interval(box,cam,q*dp(u,u)-x*x,q*dp(u,row)-x*z,q*dp(row,row)-z*z);
}
inline Bounds discRow(Bounds box,const Camera& cam,Vec row){
    Vec u=cam.right,p=offset(cam.pos,world[1].pos);
    double a=dp(u,ringNormal),b=dp(row,ringNormal),s=dp(p,ringNormal);
    if(std::abs(s)<1.9)return box;
    double radius=world[1].radius*2.19+(std::sqrt(dp(p,p))+35.04)*ringsim::dustHalf/(std::abs(s)-ringsim::dustHalf);
    double v=dp(p,p)-radius*radius,pu=dp(p,u),pz=dp(p,row);
    double aa=a*a*v-2*a*s*pu+s*s*dp(u,u);
    double ab=a*b*v-(a*pz+b*pu)*s+s*s*dp(u,row);
    double bb=b*b*v-2*b*s*pz+s*s*dp(row,row);
    return interval(box,cam,aa,ab,bb);
}
}
#include "debris.hpp"
#include "sleet.hpp"
#include "kestrel.hpp"
#include "garden.hpp"
#include "arbor-solve.hpp"
#include "neighbour-light.hpp"
#include "caverns.hpp"
#include "outcrops.hpp"
#include "loft.hpp"
#include "meteor.hpp"
#include "valley.hpp"
#include "showers.hpp"
#include "parhelia.hpp"
#include "habitat.hpp"
#include "city-lights.hpp"
#include "port-air.hpp"

#include "aurora.hpp"
#include "staging.hpp"
#include "ship-points.hpp"
#include "habitat-prime.hpp"
#include "spindle-view.hpp"
#include "habitat-skyline.hpp"
#include "habitat-urban-flux.hpp"
#include "fauna.hpp"
#include "port-survey.hpp"
#include "shore-port.hpp"
int surveyHarbor(){return peri::metropolis::tide::survey();}
#include "city-landing.hpp"
// civ{
#include "civ-city-draw.hpp"
// civ}
// cable{
#include "civ-cable-draw.hpp"
#include "civ-sun-gives.hpp"
// cable}
// line{
#include "civ-line.hpp"
// line}
int surveyTowns(){
    using namespace peri::metropolis;
    if(!Skyline::enabled()||!(conurbation::policy()&2))return 2;
    int count=0;
    for(int id:{0,2,3,4})count+=conurbation::departures(settlements(id));
    return count?0:1;
}
void warmSettlements(){
    using namespace peri::metropolis;
    if(!Skyline::enabled()||!(conurbation::policy()&2))return;
#if defined(PERI_NATIVE) && defined(__cpp_exceptions)
    (void)peri::yard::paths::TreeStorage<peri::colonies::Primitive>::source();
    (void)peri::yard::paths::TreeStorage<peri::yard::paths::Tree::Node>::source();
#endif
    // The survey uses permanent terrain fields only. Simulation streams
    // and pilot cameras need not be connected at worker start.
    for(int id:{0,2,3,4})conurbation::Foundations::prepare(settlements(id));
}
namespace peri {
inline int observing(const Camera& c){
    if(c.nearBody>=0)return c.nearBody;
    if(ephemeris::travelling()&&c.nearBody<=-16&&c.nearBody>=-21)return -16-c.nearBody;
    int which=5;
    float best=1.e30f;
    for(int i=0;i<6;i++){
        const Body& b=i==5?meridian:world[i];
        const Vec a=offset(c.pos,b.pos);
        const float gap=std::sqrt(dp(a,a))-b.radius;
        if(gap<best){best=gap;which=i;}
    }
    return which;
}
}
#include "sensor81.inc"
#include "clear57.inc"
#include "psky84.hpp"
static const peri::Maps& peri_host_maps(){static const peri::Maps saved;return saved;}
extern "C" int peri_live_sky(){return peri_share_sky(peri_host_maps().sky,peri::stellar::field());}
extern "C" int peri_live_tile(const uint8_t*,int,int,int,int,uint8_t*,int);
void render(const Camera& c,int y0,int y1,uint8_t* rgb){const civtrim::Scope atWork;
    renderWindow(c,0,c.w,y0,y1,rgb);
}
void renderWindow(const Camera& c,int left,int rightEdge,int y0,int y1,uint8_t* rgb){const civtrim::Scope atWork;
    renderStrided(c,left,rightEdge,y0,y1,rgb,rightEdge-left);
}
void renderStrided(const Camera& c,int left,int rightEdge,int y0,int y1,uint8_t* rgb,int stride){const civtrim::Scope atWork;
    // Every packet, including the sky and lens footprints, uses the
    // same lane origin as a full view. Contain both partial packets in
    // scratch storage so neighbouring cuts can render concurrently.
    if(left>=rightEdge||y0>=y1)return;
    if((left&15)||((rightEdge&15)&&rightEdge!=c.w)){
        const int x0=left&~15,x1=std::min(c.w,(rightEdge+15)&~15);
        const size_t width=x1-x0;
        std::unique_ptr<uint8_t[]> buffer(new uint8_t[3*width*(y1-y0)]);
        const peri_glow::Clip clip(left,rightEdge);
        renderStrided(c,x0,x1,y0,y1,buffer.get(),int(width));
        for(int y=0;y<y1-y0;++y)
            std::memcpy(rgb+3*stride*y,buffer.get()+3*(width*y+left-x0),3*(rightEdge-left));
        return;
    }
    using namespace peri;
    const foliage::DiffuseScope landScope{};
    const ephemeris::SolarScope solarClock(c);
    sharedviews::Band reuse(c,left,rightEdge,y0,y1,rgb,stride);
    if(reuse.complete)return;
    // Bright bands need a fresh optical sample on each camera ticket.
    // Continue sharing all bands with zero excess light.
    const auto litBefore=peri_glow::litPackets;
    const int observer=c.nearBody==-2?5:(ephemeris::enabled()?observing(c):c.nearBody);
    ephemeris::bind(observer,c.preciseTime());
    const Maps& maps=peri_host_maps();
    auto cache=skyCache(c);
    gr::prepare();
    float lampsHere=0.f;
    {float q[3]{};if(cabledraw::lamplight(c,q))lampsHere+=.2126f*q[0]+.7152f*q[1]+.0722f*q[2];}
    meter::Iris iris(c,observer,lampsHere);
    const float oxygen=physicalLimb()>1?nightglow::zenith*iris.starlight:0.f;
    civcity::starSense=civcity::starRule()?iris.starlight:0.f;civcity::lineAngle=c.tanHalf*(2.f/1080.f);
    if(civcity::starRule()){static const bool tell=std::getenv("PERI_CIV_CHECK")!=nullptr;static thread_local double seen[2]{};if(tell&&(seen[0]!=c.nearEye[0]||seen[1]!=c.preciseTime())){seen[0]=c.nearEye[0];seen[1]=c.preciseTime();std::fprintf(stderr,"PERI_CIV star rule: eye %.6f time %.2f starlight %.5f gain %.4f, lamps as stars x %.1f\n",c.nearEye[0],c.preciseTime(),iris.starlight,iris.gain,std::max(1.f,727.3f*iris.starlight));}}
    if(c.nearBody==-2)return gr::draw(maps,c,left,rightEdge,y0,y1,rgb,stride,iris,yard::Exposure::get(c));
    const bool separated=ephemeris::travelling();
    const int domain=ephemeris::domain(observer);
    auto here=[&](int id){return !separated||domain==ephemeris::domain(id);};
    if(separated)orbitmap::observer.begin(c,observer,iris.starlight);
#ifdef PERI_PACKED_SKY
    stellar::StarStrip survey(c,left,rightEdge,y0,y1);
#endif
    const orbitmap::Family charts(c,observer);
    const Camera& jove=charts.camera(1);
    const Camera stationEye=ringsim::Ring::station(c);
    auto* prepared=staging::lookup(c);
    static const bool overlap=[](){
        const char* text=std::getenv("PERI_LAUNCH");
        return !text||text[0]!='0';
    }();
    const unsigned task=overlap&&prepared?prepared->arrive():8;
    // Independent immutable camera queries can run while other callers
    // initialize shared sky, ground and local cover. Never wait for a
    // particular worker. Every original query remains available below.
    std::shared_ptr<const metropolis::Skyline> first;
    if(task==1&&(here(0)||here(3)||here(4))){
        auto saved=colonies::nursery::flex;
        first=metropolis::Skyline::prepare(c);
        colonies::nursery::flex=saved;
        ephemeris::bind(observer,c.preciseTime());
    }
    // Select once, before filtering the roster for the other observers.
    bool livePassage=false;
    const auto getLift=[&](){
        auto view=here(0)?lift::View::get(c):nullptr;
        if(here(0)&&cabledraw::on()){
            livePassage=lift::View::livePassage(c,view.get());
            if(!livePassage)view.reset();
        }
        return view;
    };
    std::optional<decltype(lift::View::get(c))> earlyLift;
    std::optional<decltype(colonies::District::get(c))> earlyDistrict;
    std::optional<decltype(yard::Exposure::get(c))> earlyOrbit;
    auto settlements=[&](){
        earlyLift.emplace(getLift());
        auto& rise=*earlyLift;
        const auto& railView=rise&&rise->offboard?*rise->offboard:c;
        if(railView.count&&here(0)){
            auto saved=colonies::nursery::flex;
            first=metropolis::Skyline::prepare(railView);
            colonies::nursery::flex=saved;
            ephemeris::bind(observer,c.preciseTime());
        }
        const auto& query=first&&first->transport->offboard?*first->transport->offboard:railView;
        earlyDistrict.emplace(colonies::District::get(query));
        if(task==2)earlyOrbit.emplace(yard::Exposure::get(query));
        ephemeris::bind(observer,c.preciseTime());
    };
    if(task==2)settlements();
    std::optional<staging::Sky> fallback;
    const auto& airSeed=prepared&&(staging::mode()&2)?prepared->air.get(charts):fallback.emplace(charts);
    const auto& weather=airSeed.weather;
    const auto& giant=airSeed.giant;
    if(peri_air87_draw)peri_air87_draw(atmosphere::fields,&c,weather[4].dynamic,
                                      weather[4].tau,giant.travel.to!=nullptr,nimbus::synopticWind(),
                                      synoptic::circulation.current.header.sequence);
// civ{ first of all threads: the town of this moment, kept in its own store. The others need it last, so nobody waits while there is other work.
    if(task==0&&::civ::on()&&c.nearBody>=0&&c.nearBody<=4){
        const auto saved=colonies::nursery::flex;
        civcitydraw::settle();
        (void)civcitydraw::City::get(stationEye,weather[0].eclipse,c.time);
        colonies::nursery::flex=saved;
        ephemeris::bind(observer,c.preciseTime());
    }
// civ}
    Aurelia::Beam beam(jove,&c);
    beam.window(y0,y1);
    pelagic::Beam marine(charts.camera(0));
    const float pixel=c.tanHalf/c.h;
    static const bool iceSky=[]{
        const char* p="1";
        return p&&p[0]=='1'&&!p[1];
    }();
    const bool glacierRim=iceSky&&c.nearBody==4;
    static const bool moltenSky=[]{
        const char* p="1";
        return p&&p[0]=='1'&&!p[1];
    }();
    const bool volcanicRim=moltenSky&&c.nearBody==3&&volcanism::valid();
    const float rtBasis[9]={c.forward.x,c.forward.y,c.forward.z,c.right.x,c.right.y,c.right.z,c.up.x,c.up.y,c.up.z};
    const V right=c.right, up=c.up, forward=c.forward, o=c.pos;
    const F lanes=_mm512_setr_ps(1,3,5,7,9,11,13,15,17,19,21,23,25,27,29,31);
    Bounds bodies[5];
    geo::Frame frames[5];
    bool nearFrameReady=false;
    glaciology::Crystals suspended;
    std::shared_ptr<const aurora::Curtains> curtains;
    std::shared_ptr<const geo::meteoric::Shower> cloud;
    std::shared_ptr<const geo::skylight::Dome> domes[5];
    std::shared_ptr<geo::Horizon> horizons[5];
    int count=0;
    for(int i=0;i<5;i++){
        if(!here(i)&&!charts.all)continue;
        const Camera& lens=charts.camera(i);
        Bounds b=project(lens,i,world[i].pos,world[i].radius*1.16f);
        if(b.y0>=y1 || b.y1<=y0 || b.x1<0 || b.x0>c.w)continue;
        float h=std::sqrt(std::max(0.f,b.order+world[i].radius*world[i].radius*(1.16f*1.16f)))-world[i].radius;
        float gain=std::clamp((1.53f-h)/1.13f,0.f,1.f);
        b.local=gain*gain*(3-2*gain);
        if(i!=1){
            ephemeris::Scope scope(i,c.preciseTime());
            if(prepared&&(staging::mode()&1))frames[i]=prepared->ground[i].get(i,lens);
            else frames[i].camera(i,lens);
            nearFrameReady|=i==c.nearBody;
            if(i==0&&foliage::planetReach())foliage::NightBudget::meter(frames[0]);
            if(i==2){
                cloud=geo::meteoric::Shower::get(lens);
                if(cloud&&!cloud->scatter.nodes.empty())frames[i].ashShadow=&cloud->scatter;
            }
            if(i==0||i==3||i==4){
                domes[i]=geo::skylight::Dome::forGround(frames[i],c.preciseTime());
                frames[i].dome=domes[i].get();
            }
            horizons[i]=geo::horizonFor(lens,frames[i],&frames[i].detector);
            if(i==4)curtains=aurora::Curtains::get(lens);
            if(i==4&&c.nearBody==4)suspended.init(c,frames[i]);
        }
        int j=count++;
        while(j && bodies[j-1].order>b.order){bodies[j]=bodies[j-1];--j;}
        bodies[j]=b;
    }
#ifdef PERI_SOLAR_WING
    if(separated&&nearFrameReady&&horizons[c.nearBody])
        orbitmap::summit::apply(orbitmap::observer,*horizons[c.nearBody]);
#endif
    const int firstRow=(y0+7)&~7;
    bool primed=false;
    if(task>=3&&task<8&&firstRow<y1&&horizons[0]&&c.nearBody==0&&
       frames[0].clearance<=740.f&&rightEdge-left>=112){
        settlements();
        if(!*earlyDistrict||!(*earlyDistrict)->berth()){
            horizons[0]->prime(c,left,rightEdge,firstRow,&frames[0].detector);
            primed=true;
        }
    }
    auto repeated=geo::contact_cache::acquire(c,horizons[0],left);
#ifdef PERI_PACKED_SKY
    auto terrainHistory=(c.nearBody>=2&&c.nearBody<=4)
        ?geo::rootpack::History::acquire(c,horizons[c.nearBody],left):nullptr;
#endif
    // A telephoto branch layer also uses the planetary light
    // charts when its local terrain horizon has already retired.
// civ{
    if(::civ::on())civcitydraw::settle();
// civ}
    auto garden=(c.nearBody==0&&nearFrameReady&&
                 (horizons[0]||geo::GroveLens(frames[0]).beyondHorizon(frames[0])))
        ?geo::Garden::forCamera(c,frames):nullptr;
    if(garden)garden->ready(left,rightEdge,y0,y1);
    geo::Garden* extended=nullptr;
    foliage::flux.aperture=&weather[0].eclipse;
    std::optional<geo::Garden::Wind> surfaceWind;
    if(garden&&c.nearBody==0){
        frames[0].riverImage=garden->riverImage.get();
        frames[0].lakeTrees=garden->lakeTrees.get();
        frames[0].wind=&garden->currentWind;
        foliage::flux.begin(frames[0],weather[0].eclipse,c.time);
        foliage::bindLand(c,frames[0],foliage::neighbours);
        foliage::flux.wet=F(std::clamp(.646f*garden->air.flow.q+.354f*garden->air.cloud,0.f,1.f));
    }else if(c.nearBody==0&&nearFrameReady){
        // A telephoto ray can still resolve the bent grass and short
        // waves after the local terrain horizon has retired. Keep the
        // same wind harmonics without loading any scatter or root tiles.
        // The narrowest possible pixel uses the highest terrain point.
        auto& f=frames[0];
        if((f.altitude-10420.f)*f.pixelScale()<1800.f){
            auto& wind=surfaceWind.emplace();
            wind.begin(c,f.up,geo::Garden::SurfaceAir::sample(c,f));
            f.wind=&wind;
            // A shore or submerged eye can have wind and no polar
            // horizon or scatter. Near-water incident light still uses
            // this observer's local sky and both stellar directions.
            if(geo::littoral::localIncident(f)&&geo::littoral::energySea()){
                foliage::flux.begin(f,weather[0].eclipse,c.time);
                foliage::bindLand(c,f,foliage::neighbours);
            }
        }
        // The angular illumination of the surface survives the end
        // of the garden and its zoom-dependent reach. The same dome
        // and planet beams already fade continuously from 37 to 84 km.
        static const bool reach=[]{
            const char* flag="1";
            return flag&&std::atoi(flag)!=0;
        }();
        if(reach&&!foliage::localReturn&&f.dome&&foliage::landEnabled()&&ephemeris::enabled()){
            foliage::flux.begin(f,weather[0].eclipse,c.time);
            foliage::bindLand(c,f,foliage::neighbours);
        }
    }
    if(foliage::localReturn)iris.forest=foliage::localReturn->adaptation;
    if(foliage::planetReach()){
        for(int i=0;i<count;++i)if(bodies[i].id==0){foliage::bindPlanets(c);break;}
    }
    auto outcrops=(c.nearBody>=2&&c.nearBody<=4&&(horizons[c.nearBody]||(nearFrameReady&&geo::strata::Outcrops::gain(frames[c.nearBody])>1.)))
        ?geo::strata::Outcrops::get(c,frames):nullptr;
    auto animals=fauna::Menagerie::get(c,nearFrameReady?&frames[c.nearBody]:nullptr);
    geo::littoral::passage::Scope waterColumn;
    caverns::View openings;openings.init(c,left,rightEdge,y0,y1);
    auto eruptions=here(c.nearBody==0?0:3)?geo::igneous::Eruptions::get(c):nullptr;
    if(eruptions)frames[eruptions->body()].ashShadow=&eruptions->shadow;
    auto lofted=nearFrameReady&&c.nearBody>=2&&c.nearBody<=4?geo::loft::Air::get(c,frames[c.nearBody]):nullptr;
    if(lofted&&c.nearBody==4&&(!lofted->iceShadow.nodes.empty()||!lofted->iceShadow.marks.empty()))frames[4].ashShadow=&lofted->iceShadow;
    auto haze=(c.nearBody==0&&horizons[0])?geo::valley::Bank::get(c,frames[0]):nullptr;
    const geo::banquise::View seaIce(c);
    auto showers=here(0)?geo::showers::Sheet::get(c,weather[0].weather,&weather[0]):nullptr;
    auto tether=earlyLift?std::move(*earlyLift):getLift();
    const Camera& railView=tether&&tether->offboard?*tether->offboard:c;
    auto skyline=(here(0)||here(3)||here(4))?metropolis::Skyline::prepare(railView):nullptr;
// civ{ nothing old beneath anything new, see civ-old.hpp
    if(skyline&&(skyline->town?civold_ground::cleared(skyline->body,skyline->town->up,skyline->town->power.extent)
                              :civold_ground::cleared(skyline->body,metropolis::Municipal::pole(skyline->body),32400.)))skyline.reset();
// civ}
    const Camera& traffic=skyline&&skyline->transport->offboard?*skyline->transport->offboard:railView;
    auto district=earlyDistrict?std::move(*earlyDistrict):colonies::District::get(traffic);
// civ{
    if(district&&(c.nearBody==1?civold_ground::cityGone():civold_ground::cleared(c.nearBody,metropolis::cityZenith(c.nearBody),8200.)))district.reset();
    
    auto city=civcitydraw::City::get(stationEye,weather[0].eclipse,c.time);
    civcity::drawnElsewhere.clear();
    std::vector<civcitydraw::Remote> worldsAway;                                // PERI_CIV_WORLDS: the places of the other worlds in this picture
    if(::civ::on()&&civcity::allWorlds())for(int k=0;k<count;++k){
        static const bool ringToo=peri::screen::by("ring");const int i=bodies[k].id;if(i==c.nearBody||(i==1&&!(ringToo&&civcity::farTowns())))continue;const auto& lens=charts.lens[i];Camera q=charts.camera(i);const auto eye=orbitmap::eyeAt(c,observer,i);
        q.nearEye[0]=eye.x;q.nearEye[1]=eye.y;q.nearEye[2]=eye.z;q.nearBody=i;ephemeris::Scope scope(i,c.preciseTime());
        civcitydraw::Remote t;t.body=i;t.turned=lens.rotated;t.x=lens.x;t.y=lens.y;t.z=lens.z;if(civcity::farTowns()&&t.apart(q,weather[0].eclipse,c.time)){if(!t.towns.empty()){for(const auto& o:t.towns)civcity::drawnElsewhere.push_back(o.place);worldsAway.push_back(std::move(t));}continue;}if(civcity::worldsLate()&&t.wait(q,weather[0].eclipse,c.time)){if(!t.balls.empty())worldsAway.push_back(std::move(t));continue;}t.city=civcitydraw::City::remote(q,weather[0].eclipse,c.time,t.suns);if(t.city){t.aim(q);if(t.city.view)civcity::drawnElsewhere.push_back(civcity::numberOf(*t.city.view));for(const auto& o:t.city.others)if(o.view)civcity::drawnElsewhere.push_back(civcity::numberOf(*o.view));worldsAway.push_back(std::move(t));}
    }
    if(::civ::on()&&civcity::anyLights())for(int i=0;i<5;++i){                      // towns of light on the other worlds
        if(i==c.nearBody||(!here(i)&&!charts.all)||!civcity::lightsAt(i))continue;
        const auto& lens=charts.lens[i];Camera q=charts.camera(i);
        if(!lens.rotated&&c.nearBody>=0&&c.nearBody<5){const Vec a=world[c.nearBody].pos,b=world[i].pos;q.nearEye[0]=double(a.x)-b.x+c.nearEye[0];q.nearEye[1]=double(a.y)-b.y+c.nearEye[1];q.nearEye[2]=double(a.z)-b.z+c.nearEye[2];}
        else{q.nearEye[0]=double(q.pos.x)-world[i].pos.x;q.nearEye[1]=double(q.pos.y)-world[i].pos.y;q.nearEye[2]=double(q.pos.z)-world[i].pos.z;}
        q.nearBody=i;ephemeris::Scope scope(i,c.preciseTime());city.overseas(i,q,c,lens.rotated,lens.x,lens.y,lens.z);
    }
    city.overGas(stationEye);std::optional<ringsim::Ring> ringsOver;city.skyAsDrawn(giant,stationEye,[&](V d,V& color,F& depth){if(!ringsOver)ringsOver.emplace(jove);
        // The rings are far finer than one direction of 512, so 8192 directions, each with a fine pixel (a wide one loses a third of their light). At night that is 4 % under 32768 directions; 512 with 64 fine looks each stay a quarter too dark.
        rings(*ringsOver,d,color,depth,F(.001f),nullptr,F(100000.f),F(1),V(0));});
    civcitydraw::Remote ownFar;ownFar.body=c.nearBody;                          // towns of this world that are too small for the usual way
    if(::civ::on()&&civcity::farTowns()&&civcity::allWorlds()&&c.nearBody>=0&&c.nearBody<5&&c.nearBody!=1&&ownFar.apart(stationEye,weather[0].eclipse,c.time)){static const bool every=peri::screen::by("owntowns");if(every&&!city.gas)ownFar.share(city,stationEye);else ownFar.leave(city);}
    const auto cutLand=city.cutLand();const cutland::Scope cutScope(cutLand.get());
    if(iris.neutral){
        // The grove and building meters each estimate the loss of the
        // same incident field. Use the larger measured loss so a shaded
        // street under trees does not count the same blocked sky twice.
        float shade=iris.forest;
        if(city&&nearFrameReady)
            shade=std::max(shade,civcitydraw::eyeShade(city,c,frames[c.nearBody],weather[0].eclipse));
        if(shade>0.f)iris.gain*=std::sqrt(1.f+shade);
    }
    alignas(64) uint8_t rt908[908];
    peri::rt57::sensor(c,y0,y1,iris,orbitmap::observer.sources,rt908);
    if(peri_live_tile(rt908,left,rightEdge,y0,y1,rgb,stride)==1){reuse.publish();return;}
    geo::Frame floating;geo::Garden* green=nullptr;
    if(const auto* s=city&&city.gas&&c.nearBody==1?::peri::civ::ring::shift():nullptr){
        double far=0;for(int k=0;k<3;k++){const double q=stationEye.nearEye[k]*1.e6-s->middle[k];far+=q*q;}
        if(far<s->reach*s->reach){
            Camera there=stationEye;there.nearBody=0;for(int k=0;k<3;k++)there.nearEye[k]+=s->v[k]*1.e-6;
            floating.camera(0,there);city.rooted.start(there);geo::Garden::afloat=true;green=geo::Garden::forCamera(there,&floating);geo::Garden::afloat=false;
        }
    }
// civ}
// cable{
    const auto trunk=tether||livePassage?cabledraw::Trunk{}:cabledraw::Trunk::get(c,weather[0].eclipse,charts,here(0));
// cable}
// line{
    // The spindle and its sunlight live in the joint Pelagos/Cinder
    // chart, even when the observer has crossed to another world.
    const auto thread=[&]()->std::shared_ptr<const cableline::Line>{
        if(trunk||!cableline::on()||(!here(0)&&!charts.all))return {};
        if(!charts.lens[0].rotated)return cableline::Line::get(c);
        ephemeris::Scope scope(0,c.preciseTime());
        return cableline::Line::get(charts.camera(0));
    }();
// line}
    std::optional<lift::Gallery::Hit> cabin;
    if(tether&&tether->aboard())cabin.emplace(F(16));
    const bool vacuum=cabin&&tether->inVacuum();
    auto lampWindow=metropolis::connectLamps(skyline.get(),district.get());
// civ{
    if(city&&nearFrameReady&&c.nearBody>=0&&c.nearBody<5&&c.nearBody!=1){double at_[3];const double shut=cabledraw::roomClosed(c,at_);if(shut>0.){const auto k=civcitydraw::hallScale(c,weather[0].eclipse,F(.02f),F(.01f),shut);city.hall=k;for(auto& q:city.others)q.hall=k;iris.addLight(7.2f*k.shown*(.0125f+.3875f*iris.surround));}}
    std::optional<metropolis::LampScope> cityLamps;if(city)city.shine(cityLamps);
// civ}
    if(garden&&skyline&&skyline->body==0){
        foliage::flux.city=skyline.get();
        foliage::flux.cast=[](const void* ctx,V d,F t,F width,V up,F cover){
            return static_cast<const metropolis::Skyline*>(ctx)->groundVisibility(d,t,width,up,cover);
        };
    }
// civ{
    civcitydraw::City::LandSky landSky{city};
    if(city&&garden){
        foliage::flux.city=&landSky;
        foliage::flux.cast=[](const void* q,V d,F t,F width,V,F cover){
            const auto& batch=*static_cast<const civcitydraw::City::LandSky*>(q);
            batch.pending=false;
            return batch.owner.ground(d,t,cover,width);
        };
    }
// civ}
    metropolis::tide::Station harbor;
    if(skyline&&!skyline->town&&skyline->body==0&&metropolis::tide::enabled()){
        harbor={&metropolis::tide::Tide::get(),V(skyline->axes.x.f()),V(skyline->axes.z.f()),
                float(skyline->eye.x),float(skyline->eye.z),1.f-float(skyline->fractionalRange())};
        frames[0].boundary={&harbor,metropolis::tide::Station::ask};
    }
    std::shared_ptr<metropolis::portwater::Harbor> ferry;
    if(district&&district->coast&&std::abs(district->eye.y)<245.
        &&metropolis::tide::enabled()&&(geo::littoral::ShorePatch::policy()&2)){
        ferry=metropolis::portwater::Harbor::get(district);
        frames[0].boundary={ferry.get(),metropolis::portwater::Harbor::ask};
    }
// civ{
    civwash::Reader washing;std::optional<wash::Scope> washed;
    if(city&&city.wash(washing,frames[0],c,c.preciseTime())){
        washed.emplace(wash::Query{&washing,civwash::Reader::touch,civwash::Reader::soft});
        washing.before=frames[0].boundary;frames[0].boundary={&washing,civwash::Reader::ask};
    }
// civ}
    auto sheet=(c.nearBody==0&&horizons[0])?
        geo::littoral::ShorePatch::get(c,frames[0],*horizons[0],ferry):nullptr;
    frames[0].waterSheet=sheet.get();
    auto focus=(c.nearBody==0&&horizons[0])?
        geo::littoral::WaterWindow::get(c,frames[0],ferry):nullptr;
    frames[0].waterWindow=focus.get();
    // A vegetation composite or translucent solid could depend on the
    // old background. Keep the original evaluation order for these views.
    static const int hide=[](){const char* v=std::getenv("PERI_HIDDEN");return v?std::atoi(v):3;}();
    if(hide&&skyline&&!district&&!openings.grid&&garden&&garden->foreground&&c.nearBody==skyline->body)
        {garden=geo::Garden::forCamera(c,frames,true);if(garden)garden->ready(left,rightEdge,y0,y1);}
    const bool screen=hide&&skyline&&!district&&!openings.grid&&c.nearBody==skyline->body
        &&skyline->eye.dp(skyline->eye)<78500.*78500.
        &&[&](){
            if(!garden)return true;
            if(garden->body||(garden->leafColumns&&hide<2))return false;
            for(int i=0;i<garden->nParts;i++){
                const auto& g=garden->nParts==1?*garden:*garden->parts[i];
                if(g.stands.active&&g.stands.noted)return false;
            }
            return true;
        }();
    colonies::PortAir coast,quay;
    if(here(0)&&!civold_ground::cleared(0,metropolis::cityZenith(0),8200.))coast.prepare(0,c,left,rightEdge,y0,y1);
    if(here(1)&&!civold_ground::airGone())quay.prepare(1,c,left,rightEdge,y0,y1);
    auto orbit=earlyOrbit?std::move(*earlyOrbit):yard::Exposure::get(traffic);
    const bool berth=nearFrameReady&&district&&district->berth();
    const int lead=(y0+7)&~7;
    if(!primed&&lead<y1&&horizons[0]&&c.nearBody==0&&!berth)
        horizons[0]->prime(c,left,rightEdge,lead,&frames[0].detector);
    // A close hull tends to fill whole packets. The distant wheel at
    // launch leaves most packets mixed and uses the existing ordering.
    const bool shipyard=orbit&&c.nearBody==5&&
        (orbit->frame.base.size()<1430.||yard::kalyx(orbit->frame.base).base.size()<2040.);
    // The highest possible terrain sample is frame.high above the
    // local datum. Its enclosing sphere gives a direction-independent
    // lower bound in metres, common to every ray in this strip. Leave
    // guard room for the finite contact solve. Keep the ordinary order
    // for unsurveyed nearby geometry and the near-ground horizon pass.
    // Ring, gas and other media still composite against the actual hit.
    float clearTo=0.f;
    if(hide&&orbit&&!shipyard&&!district&&!garden&&!outcrops&&!openings.grid&&!lofted){
        clearTo=farT*1.e6f;
        for(int i=0;i<count;i++){
            const int id=bodies[i].id;
            if(id==1)continue;
            const auto& g=frames[id];
            if(horizons[id]&&g.altitude<=105000.f){clearTo=0.f;break;}
            clearTo=std::min(clearTo,.9f*(g.clearance-g.high)-8.f);
        }
    }
    const int orbital=prepared?staging::orbital():0;
    const auto* system=here(5)?((orbital&12)?prepared->binary.get(c).system.get():swarm::Field::get(c)):nullptr;
    ships::Points points;points.prepare(traffic,here);
    std::vector<peri::traffic::Box> convoys;std::shared_ptr<const peri::traffic::Picture> convoy;if(peri::traffic::on())convoy=peri::traffic::prepare(railView,c.preciseTime(),left,rightEdge,y0,y1,convoys);
    const bool saloon=skyline&&skyline->vehicle.aboard&&traffic.count==0&&!district&&!openings.grid
        &&!system&&c.nearBody==skyline->body&&!skyline->town&&skyline->eye.dp(skyline->eye)<=79000.*79000.;
    std::optional<ringsim::Ring> own;
    const auto& ringView=(orbital&1)?*prepared->annulus.get(jove).ring:own.emplace(jove);
    constexpr double atmosphereRadius=Aurelia::R+Aurelia::top;
    const bool withinClouds=ringView.origin.dp(ringView.origin)<atmosphereRadius*atmosphereRadius;
    const bool cableFront=trunk&&(here(1)||charts.all)&&trunk.outer+world[1].radius*2.19
        <std::sqrt(ringView.origin.dp(ringView.origin));
    // A subpixel fill leaves the original opaque depth. If the entire
    // line lies in front of Aurelia and its rings, composite the fill
    // after them, then apply the foreground atmosphere normally.
    const bool lineInFront=thread&&!cabin&&(here(1)||charts.all)&&thread->outer+world[1].radius*2.19
        <std::sqrt(ringView.origin.dp(ringView.origin));
    float ice=Belt::density(ringView);
    const Belt* belt=nullptr;
    int* sizes=nullptr;
    uint16_t (*indices)[Belt::capacity]=nullptr;
    if(here(1)&&ice&&c.w<=8192){
        if(orbital&2){
            belt=prepared->ice.get(c,ringView,ice).view.get();
            // The projected floes and light-space blockers are shared.
            // Every worker fills its own row selection in source order.
            static thread_local std::unique_ptr<Belt::Rows> rows;
            if(!rows)rows.reset(new Belt::Rows);
            sizes=rows->n;indices=rows->list;
        }else{
            belt=Belt::forCamera(c,ringView,ice);
            sizes=belt->n;indices=belt->list;
        }
    }
    auto* flecks=here(1)?sleet::Swarm::get(c,ringView,left,rightEdge,y0,y1,belt?&belt->casters:nullptr):nullptr;
    Bounds ring=(here(1)||charts.all)?project(jove,1,world[1].pos,world[1].radius*2.19f):Bounds{};
    // Visit the neighbouring rows of a geographic patch before the
    // next strip. Keep the 64-pixel sky spans intact even when a worker
    // begins partway through one. Ring particle lists retain row order.
    constexpr int patch=64;
    const bool local=c.nearBody==0&&here(0)&&cover::active.roots&&!belt&&left%16==0;
    const auto next=[&](int x){
        return local?std::min(rightEdge,(x/patch+1)*patch):rightEdge;
    };
    for(int band=y0;band<y1;band+=8)
    for(int start=left;start<rightEdge;start=next(start)){
    for(int y=band;y<std::min(y1,band+8);y++){
        const int stop=next(start);
        if(belt)belt->select(y,c.w,sizes,indices);
        SkyRow cached(cache.get(),y);
        V row=forward+up*((c.h-2*y-1)*pixel);
        float v=(c.h-2*y-1)*pixel;
        Vec ray0={c.forward.x+c.up.x*v,c.forward.y+c.up.y*v,c.forward.z+c.up.z*v};
        Bounds active[5];
        Bounds annulus=ring.row(y)?discRow(ring,jove,charts.lens[1].turn(ray0)):ring;
        int n=0;
        for(int i=0;i<count;i++)if(bodies[i].row(y)){
            const Body& b=world[bodies[i].id];
            const auto& lens=charts.lens[bodies[i].id];
            active[n++]=sphereRow(bodies[i],*lens.cam,lens.turn(ray0),b.pos,b.radius*1.16);
        }
        // Along a ray the product of the two intersections of an
        // enclosing sphere is |eye-center|Ãƒâ€šÃ‚Â² - RÃƒâ€šÃ‚Â². These bounds are
        // disjoint. Insert the entire giant system, rings included, at
        // its true position among the participating planetary media.
        int front=0;
        while(front<n&&active[front].order<ring.order)front++;
#ifdef PERI_PACKED_SKY
        // Mark every 16-pixel packet that could be affected by geometry.
        // The near ring uses separate bins and always takes the full path.
        // No complete sky leaf fits a short strip. A full projected
        // occupant also certifies that none can be clear. Use the
        // original exact packet tests on either kind of row.
        const bool fullLeaf=((start+63)&~63)+64<=stop;
        const bool solidRow=city||trunk||(n==1&&active[0].x0<=start&&active[0].x1>=stop);
        const bool useSpans=!belt && !district && c.w<=4096 && fullLeaf && !solidRow;
        uint64_t occupied[4];
        // The coverage hierarchy stores one bit per sixteen-ray leaf.
        // Four sibling leaves share a parent. Four such parents share a
        // coarse node, and four coarse nodes form a 1024-pixel root.
        uint64_t bins[10][4];
        int layer=9;
        if(useSpans){
            std::memset(occupied,0,sizeof occupied);
            std::memset(bins,0,sizeof bins);
            auto cover=[&](Bounds b){
                if(b.x1<=0)return;
                int first=std::max(0,b.x0)>>4;
                int last=(std::min(c.w,b.x1)-1)>>4;
                if(first>last)return;
                for(int k=first>>6;k<=(last>>6);k++){
                    int a=std::max(0,first-k*64),b=std::min(63,last-k*64);
                    bins[layer][k]|=(~uint64_t(0)<<a)&(~uint64_t(0)>>(63-b));
                }
            };
            for(int i=0;i<n;++i){layer=i;cover(active[i]);}layer=9;
            if(orbit)orbit->cover(occupied,y);
            if(animals)animals->cover(occupied,y);
            if(tether)tether->cover(occupied,y);
// line{
            if(thread)thread->cover(occupied,y);
// line}
            if(skyline)skyline->cover(occupied,y);
// civ{
// civ}
// cable{
// cable}
            layer=5;if(system&&system->extent.row(y))cover(system->extent);
            layer=6;for(int i=0;i<points.count;i++)if(points.all[i].box.row(y))cover(points.all[i].box);
            layer=7;for(const auto& q:convoys)if(y>=q.y0&&y<q.y1)cover(Bounds{0,std::max(q.x0,0),std::min(q.x1,c.w),q.y0,q.y1,0.f});
            layer=8;if(annulus.row(y))cover(annulus);
            for(int j=0;j<4;j++)for(int k=0;k<9;k++)occupied[j]|=bins[k][j];
        }
        int cutEnd=-1;
        unsigned cutMask=~0u; int cutRoot=-1;uint64_t cutChange=0;
#endif
#ifdef PERI_PACKED_SKY
        geo::rootpack::Batch roots;
        roots.memory=terrainHistory.get();roots.rowNumber=y;
        struct Stamp {V color;F depth;};
        constexpr int packets=geo::rootpack::Batch::limit;
        Stamp visible[packets];
        unsigned held=0;
#endif
        alignas(64) float rtLight[4*64];
        int rtEnd=-1,rtFirst=0;
        for(int x=start;x<stop;x+=16){
#ifdef PERI_PACKED_SKY
            constexpr int span=4;
            int group=x>>4;
            int first=group&~(span-1);
            const bool clear=useSpans && (first+span)*16<=stop &&
                !(occupied[first>>6]&(uint64_t((1<<span)-1)<<(first&63)));
            if(group==first && clear){
                uint8_t* pixels=rgb+((y-y0)*stride+x-left)*3;
                if(cached.tags && cached.tags[first]==4)std::memcpy(pixels,cached.slot(first),48*span);
                else{
                    // RT57 returns developed bytes. Keep calibrated sky in
                    // linear light through the same iris as occupied spans.
                    if(iris.neutral||!peri::rt57::drawClear(rt908,x,y,pixels))
                        unobstructed(maps,row,forward,right,lanes,x,c.w,pixel,pixels,iris,
                                     survey.get(orbitmap::observer.detector),y);
                    if(cached.tags){
                        std::memcpy(static_cast<void*>(cached.slot(first)),pixels,48*span);
                        cached.tags[first]=4;
                    }
                }
                x+=(span-1)*16;
                continue;
            }
            // The first slot of a former clear span contains RGB bytes.
            // Invalidate it before attempting any floating-point load.
            if(group==first && cached.tags && cached.tags[first]==4)cached.tags[first]=0;
#endif
            // Select the coarsest node with invariant membership.
            // Any mixed projected edge descends to exact packet resolution.
            unsigned members=~0u;
#ifdef PERI_PACKED_SKY
            if(useSpans){
                if(group>=cutEnd){
                    if(cutRoot!=(group>>6)||((cutChange>>(group&63))&1u)){
                    unsigned m=0;uint64_t change=0;
                    for(int k=0;k<9;k++){
                        uint64_t bits=bins[k][group>>6];
                        unsigned hit=(bits>>(group&63))&1u;
                        m|=hit<<k;change|=bits^(uint64_t(0)-hit);
                    }
                        cutChange=change;cutRoot=group>>6;cutMask=m;
                    }
                    uint64_t change=cutChange;
                    int off=group&63;
                    int bits=!change?6:((change>>(off&48))&65535)==0?4:((change>>(off&60))&15)==0?2:0;
                    cutEnd=((group>>bits)+1)<<bits;
                }
                members=cutMask;
            }
#endif
            const auto touches=[&](int i){return members==~0u?active[i].packet(x):!!(members&(1u<<i));};
            V d;
            F width;
            const geo::rootpack::Finish* prepared=nullptr;
#ifdef PERI_PACKED_SKY
            if(!berth&&c.nearBody>=2&&c.nearBody<=4&&horizons[c.nearBody]&&frames[c.nearBody].altitude<=105000.f){
                prepared=roots.get(frames[c.nearBody],*horizons[c.nearBody],x,rightEdge,row,right,forward,lanes,c.w,pixel);
                d=roots.packet[(x-roots.first)>>4].dir;
                width=2*pixel*dot(d,forward);
            }else
#endif
            {
                if(x>=rtEnd){
                    rtFirst=x;
                    const int count=std::min(4,(stop-x+15)/16);
                    rtEnd=x+16*peri_rt_packets(rtBasis,c.tanHalf,c.w,c.h,x,y,count,rtLight);
                }
                if(x<rtEnd){
                    const float* packet=rtLight+4*(x-rtFirst);
                    static_assert(sizeof(V)==192 && sizeof(F)==64);
                    __builtin_memcpy(&d,packet,192);
                    __builtin_memcpy(&width,packet+48,64);
                } else {
                    d=norm(row+right*((lanes+F(2*x-c.w))*pixel));
                    width=2*pixel*dot(d,forward);
                }
            }
            F depth=farT, trans=1;
            V color(0);
            geo::igneous::Ember ember;
            const bool inside=cabin&&tether->enclosed(d,width,color,*cabin,x,y);
            if(inside&&vacuum){
                between::store(x,y,depth,c.w-x);
                iris.capture(rgb+((y-y0)*stride+x-left)*3,color,x,y,std::min(c.w-x,int(sizeof(F)/sizeof(float))));
                continue;
            }
            // Test the city before the expensive bed and canopy. A packet
            // touching a pilot hull, the horizon or an unverified coast is
            // drawn through the standard planetary path instead.
            F illuminated=0;
            foliage::Layers leaf;
            daylight::LandSample bank;
            // Use the detector's measured fraction of clear horizon.
            bank.horizon=1.f-iris.surround;
            foliage::flux.soil=0.f;
            if(foliage::landEnabled()){
                foliage::flux.standGap=0.f;
                foliage::flux.overhead=1.f;
                foliage::flux.cool=1.f;
            }
            geo::mineralLight::clear();
            geo::submerged::view.begin(garden&&garden->hasBottom(x,y));
            if(animals&&animals->school)animals->lane(waterColumn.position,x,y,width);
            F* coverage=district&&district->moons.survey&&(c.nearBody==0||c.nearBody==4)?&illuminated:nullptr;
            bool enclosed=inside;
            if(inside)depth=cabin->t*1.e-6f;
            bool gas=false;
            for(int i=0;i<n;i++)gas|=active[i].id==1&&touches(i);
            const bool disc=members==~0u?(annulus.row(y)&&annulus.packet(x)):!!(members&256u);
            if(cableFront)trunk.defer=gas||disc;
            bool sealed=false;
            if(!inside&&saloon){
                sealed=skyline->saloon(x,y,d,width,color,depth,illuminated,c.nearBody==0?&leaf:nullptr);
                enclosed=sealed;
            }
#ifdef PERI_PACKED_SKY
            // A projected wall that fully covers this packet in the
            // surveyed terrace cannot expose the terrain. Still trace
            // every packet with a gap, peer or unverified AA sample.
            if(!inside&&berth&&c.nearBody==2&&horizons[2]&&frames[2].altitude<=105000.f){
                if(roots.first<0||x>=roots.last){
                    held=0;
                    int count=std::min(packets,(rightEdge-x+15)/16);
                    for(int i=0;i<count;++i){
                        int ix=x+i*16;
                        if(district->list(ix,y).empty()||(orbit&&!orbit->list(ix,y).empty()))continue;
                        V dir=norm(row+right*((lanes+F(2*ix-c.w))*pixel));
                        auto& entry=visible[i];
                        entry={V(0),F(farT)};
                        if(district->draw(ix,y,dir,2*pixel*dot(dir,forward),entry.color,entry.depth,true))
                            held|=1u<<i;
                    }
                    roots.solve(frames[2],*horizons[2],x,rightEdge,row,right,forward,lanes,c.w,pixel,held);
                }
                int i=(x-roots.first)>>4;
                if(held&(1u<<i)){
                    enclosed=true;
                    color=visible[i].color;depth=visible[i].depth;
                }else prepared=&roots.packet[i].result;
            }else
#endif
            if(!inside&&berth&&(!orbit||orbit->list(x,y).empty())){
                enclosed=district->draw(x,y,d,width,color,depth,true,coverage);
                if(!enclosed){color=V(0);depth=farT;illuminated=0;}
            }
            V frontHull(0);
            F hullDepth=farT;
            const bool hull=!inside&&!sealed&&(shipyard||clearTo>0.f)&&[&](){
                auto group=orbit->list(x,y);
                return !group.empty()&&(shipyard||orbit->limits[*group.begin()].ordered<clearTo);
            }();
            if(hull){
                // Evaluate each occupied packet once, retaining its
                // colour and depth through the background pass at gaps
                // and silhouettes. Only certified packets can skip it.
                orbit->draw(x,y,d,width,color,depth);
                enclosed=all(depth<(shipyard?.27f:clearTo*1.e-6f));
                if(!enclosed){
                    frontHull=color;hullDepth=depth;
                    color=V(0);depth=farT;
                }
            }
            auto solid=[&](int body,F limit,V& rgb,F& z){
                if(!screen||body!=c.nearBody||system||(orbit&&!orbit->list(x,y).empty()))return false;
                // Allocating a foliage grid says nothing about whether a
                // plant covers this packet. Test all active ground and
                // canopy bins before admitting a screen-space early out.
                // A shadow-only fragment cannot advance the depth cap.
                if(garden&&garden->leafColumns){
                    garden->openAt(y);
                    const int leaf=garden->leafAt(x>>4,y/8);
                    const int bin=garden->tileAt(x/32,y/geo::Garden::rowSize);
                    for(int i=0;i<garden->nParts;i++){
                        const auto& g=garden->nParts==1?*garden:*garden->parts[i];
                        if(!g.leafBin[leaf].empty()||g.sprigsAt(x>>4,y/8)||!g.spray.empty()||(g.late&&g.late->any)||
                           g.tiles[bin].size()>size_t(g.shadows[bin]))return false;
                    }
                }
                if(outcrops){
                    using O=geo::strata::Outcrops;
                    const auto& rocks=outcrops->bins[(y/O::binHeight)*outcrops->stride+x/O::binWidth].solids;
                    if(!rocks.empty()){
                        if(hide<3)return false;
                        // The bin can extend well past the projected
                        // stone. Match the first two predicates in
                        // Outcrops::draw and Block::cast exactly.
                        F bound=limit*1.e6f;
                        for(int i:rocks){
                            const auto& b=outcrops->blocks[i];
                            if(!b.screen.row(y)||!b.screen.packet(x))continue;
                            V centre(b.centre);
                            F t=dot(centre,d);
                            V delta=centre-d*t;
                            if(any((dot(delta,delta)<b.extent*b.extent)&
                                   (t> -b.extent)&(t<bound+b.extent)))return false;
                        }
                    }
                }
                if(skyline->seal(x,y,d,width,rgb,limit,&illuminated,c.nearBody==0?&leaf:nullptr)){
                    sealed=true;z=limit;return true;
                }
                return false;
            };
            auto shelter=[&](int body,F t,const geo::Intersection& surface,F alpha,F& ashAmber,V ray){
                V up=surface.up;
                geo::littoral::LightAperture a;
                if(skyline&&body==skyline->body){
                    a.transmission=skyline->groundVisibility(d,t,width,up,alpha);
                    if(body==0){
                        if(skyline->mirrors())a.water={skyline.get(),metropolis::Skyline::ocean};
                        if(geo::littoral::harborLight()&&ephemeris::enabled())
                            a.water.weather=&weather[0];
                    }
                }
                if(body==0&&ferry){
                    using Mirror=metropolis::portwater::Harbor;
                    const int opts=geo::littoral::ShorePatch::policy();
                    if(opts&4)a.transmission=Mirror::occlusion(*district,d,t,width,up,alpha);
                    if(opts&8)a.water={district.get(),Mirror::mirror};
                    if(geo::littoral::harborLight()&&ephemeris::enabled())
                        a.water.weather=&weather[0];
                }
// civ{
                if(city&&body==city.body){
                    auto* batch=body==0&&garden&&c.nearBody==0&&!city.gas?&landSky:nullptr;
                    const auto open=city.ground(d,t,alpha,width,batch);
                    a.transmission={a.transmission[0]*open[0],a.transmission[1]*open[1]};
                }
// civ}
                // Project onto the real snow receiver before the BSDF.
                // A crystal intercepts the primary beam, not the ambient
                // environment, a secondary star, lamps or reflection.
                if(body==4&&c.nearBody==4&&outcrops){
                    F through=outcrops->snowPass(x,y,ray,width,t,alpha);
                    a.transmission={a.transmission[0]*through,a.transmission[1]};
                }
                if(animals&&body==c.nearBody&&body>=2)
                    animals->occlude(x,y,d,width,t,alpha,a,ashAmber,surface);
                return a;
            };
// civ{
            civcitydraw::City::Held held;
            auto covered=[&](int body,F limit,V& rgb,F& z,const geo::Intersection& land,
                             V localRay,F pixelWidth,F coverage_,F incoming,const geo::DrySample* cache){
                if(solid(body,limit,rgb,z))return true;
                // Keep all partial apertures, active material caches, lava,
                // home-ground refinement and independently averaged towns.
                if(!city||body!=city.body||body!=c.nearBody||body!=observer||city.gas||
                   city.homeGround||city.given(city)||body==3||leaf.hasRim||
                   !all((coverage_>.99999994f)&(incoming>.99999994f)&(limit>0.f)))return false;
                // Keep the first fill of the dry material cache. Only published
                // samples are read-only for the rest of this page generation.
                if(cache&&cache->state.load(std::memory_order_acquire)<2)return false;
                const bool litRock=body>=2&&outcrops&&metropolis::worldLamps(body);
                V projected(0.f);
                if(body==0){
                    if(!(geo::Garden::plantedLight()&1))return false;
                    if(!dryCityGrade(frames[body],land,localRay,pixelWidth,projected))return false;
                }
                if(seaIce.active&&geo::banquise::couldReachLand(seaIce,d,limit))return false;
                if(!city.covers(d,width,limit,held,cache||litRock))return false;
                if(body==0){
                    auto& optical=foliage::flux;
                    if(volcano::enabled())volcano::openRock=F(0);
                    optical.projectedGrade=projected;
                    optical.receiver=nullptr;optical.receiverMask=F(0);
                }
                z=limit;return true;
            };
#define solid covered
// civ}
            const bool boxed=!enclosed&&!sealed&&!hull&&trunk&&!(orbit&&!orbit->list(x,y).empty())&&trunk.boxed(d,width);
            if(boxed){trunk.draw(d,width,color,depth);enclosed=true;}
            if(!enclosed){
                if(lofted&&c.nearBody<=3)frames[c.nearBody].emitters=lofted->grid.lookup(x,y);
                for(int i=0;i<n;i++)if(touches(i)){
                    if(active[i].id==1)continue;
                    const int body=active[i].id;
                    const geo::rootpack::Finish* ready=body==c.nearBody?prepared:nullptr;
                    if(body!=observer)ephemeris::bind(body,c.preciseTime());
                    const auto& lens=charts.lens[body];
                    planet(frames[body],horizons[body].get(),body,V(lens.cam->pos),lens.turn(d),color,depth,trans,c.time,width,active[i].local,ready,&weather[0].weather,repeated.get(),x,y,solid,shelter,
                           body==3&&geo::igneous::apertureEnabled()?&ember:nullptr,
                           (body==0&&c.nearBody==0&&foliage::Layers::skyline())||
                           (body==4&&glacierRim)||(body==3&&volcanicRim)?&leaf:nullptr,body==0?&bank:nullptr);
                    if(body!=observer)ephemeris::bind(observer,c.preciseTime());
                    if(!any(trans>0))break;
                }
// civ{
#undef solid
// civ}
                if(!sealed){
#ifdef PERI_PACKED_SKY
                if(survey.pending||survey.data){
                    if(any(trans>0)){
                        const auto* sheet=survey.get(orbitmap::observer.detector);
                        color=color+sky(maps,d,width,sheet,x,y,leaf.clip(),&leaf.relief)*trans;
                    }
                }else
#endif
                {
                    // Preserve the generator's shared-sky lookup on this
                    // packet, including the exact detector for a cache miss.
                    const auto sky=[&](const Maps& atlas,V direction,F step){
                        return peri::sky(atlas,direction,step,
#ifdef PERI_PACKED_SKY
                                         nullptr,
#endif
                                         x,y,leaf.clip(),&leaf.relief);
                    };
                    if(any(trans>0)){
                int idx=x/16;
                V radiance;
                if(cached.valid && cached.valid[idx]){
                    radiance=cached.colors[idx];
                }else{
                    radiance=sky(maps,d,width);
                    if(cached.valid){cached.colors[idx]=radiance;cached.valid[idx]=1;}
                }
                color=color+radiance*trans;
            }
                }
                // A Glacia edge carries the whole farther ray through
                // the other planets, star field, debris and atmosphere.
                if(leaf.hasRim&&!glacierRim&&!volcanicRim)leaf.compose(color,depth);
                if(animals&&animals->school)animals->freshwater(x,y,d,width,color,depth);
                if(lofted&&c.nearBody==3)lofted->current.draw(frames[3],x,y,d,width,color,depth,c.time);
                if(seaIce.active)geo::banquise::draw(frames[0],seaIce,d,width,color,depth,&weather[0].eclipse,c.time);
// civ{
                const bool chips_=geo::strata::crystal::Built::on()&&city&&!city.gas&&c.nearBody==4;const F ground_=depth;
                if(city&&city.hall.day!=1.f)color=sel(depth<F(farT),color*F(std::sqrt(city.hall.day*city.hall.eye)),color);      // land and worlds behind: the same eye; stars stay
                if(city&&!city.gas)city.draw(frames[city.body],horizons[city.body].get(),d,width,pixel,color,depth,held);
                if(!ownFar.towns.empty())ownFar.draw(frames[ownFar.body],horizons[ownFar.body].get(),d,width,pixel,color,depth);
                geo::strata::crystal::Built::known=chips_;if(chips_)geo::strata::crystal::Built::bare=sel(depth<ground_,F(0),F(1));
// civ}
// worlds{
                for(auto& far:worldsAway)for(int i=0;i<n;++i)if(active[i].id==far.body&&touches(i)){
                    ephemeris::bind(far.body,c.preciseTime());far.draw(frames[far.body],horizons[far.body].get(),d,width,pixel,color,depth);ephemeris::bind(observer,c.preciseTime());}
// worlds}
// cable{
                if(trunk)trunk.draw(d,width,color,depth);
// cable}
                if(garden){
                    // Evaluate this after every other source of opaque
                    // depth. The strict comparison rejects unordered lanes.
                    auto* stand=garden;
                    if(garden->foreground&&(geo::submerged::view.active||
                       !all((depth>0.f)&(depth<geo::Garden::nearLimit*1.e-6f)))){
                        if(!extended)extended=geo::Garden::forCamera(c,frames,true);
                        stand=extended;
                    }
                    if(c.nearBody==0)leaf.remember(color,depth);
                    bool splitMist=false;
                    illuminated=illuminated+(1.f-illuminated)*leaf.bed;
                    auto& resolve=foliage::flux;
                    if(c.nearBody==0&&foliage::landEnabled()){
                        resolve.screenMap=stand;
                        resolve.resolve=[](const void* active,V p,F pixel,V& white,V& amber,const void* source){
                            F radius=dot(p,p);
                            const auto* crown=static_cast<const geo::Garden::CrownBeam*>(source);
                            const float stop=crown?2.e7f:66.f;
                            auto valid=(radius>.00000001f)&(radius<stop*stop);
                            if(!any(valid))return;
                            const auto& g=*static_cast<const geo::Garden*>(active);
                            F r=sqrtF(sel(valid,radius,F(9216.f)));
                            V dir=sel(valid,p*(1.f/r),V(0));
                            if(g.brush.active&&g.brush.filled&&any(r<6.88f)){
                                F herb=g.brush.blocked(dir,r,pixel);
                                white=white*(1.f-sat(herb));
                            }
                            if(crown||g.dapple.active()){
                                std::pair<F,F> q{F(0),F(0)};
                                if(g.dapple.active())q=g.dapple.attenuationAt(dir,r,pixel);
                                if(crown)crown->receive(sel(valid,p,V(0)),r,pixel,q.first,q.second);
                                // Direct light follows the open share. Diffuse and
                                // transmitted light have their own transport.
                                white=white*(1.f-sat(q.first));
                                amber=amber*(1.f-sat(q.second));
                            }
                        };
                    }
                    stand->draw(x,y,lanes,d,width,color,depth,&frames[0],horizons[0].get(),&illuminated,&splitMist);
                    if(!animals||c.nearBody!=0)resolve.resolve=nullptr;
                    if(c.nearBody==0)leaf.resolve(depth);
                    if(splitMist)stand->dapple.passage(d,depth,color,leaf);
                }
                if(outcrops)outcrops->draw(frames[c.nearBody],horizons[c.nearBody].get(),x,y,d,width,color,depth,c.time);
                if(animals)animals->draw(frames,horizons[c.nearBody].get(),giant,weather[0].eclipse,
                    bool(garden),x,y,d,width,color,depth,illuminated,leaf);
                if(animals&&garden&&c.nearBody==0)foliage::flux.resolve=nullptr;
                if(openings.grid)openings.draw(x,y,d,width,color,depth);
                if(hull){
                    color=sel(hullDepth<depth,frontHull,color);
                    depth=lo(hullDepth,depth);
                }else if(orbit)orbit->draw(x,y,d,width,color,depth);
                if(district)district->draw(x,y,d,width,color,depth,false,coverage);
                }
            }
// civ{
            // An older building or ship that fills the whole packet ends it early (enclosed, sealed). What we have built may stand in front of it, so it is still asked, up to that depth.
            if(civold_ground::behind()&&!boxed&&!inside&&city&&!city.gas&&(sealed||enclosed)){const F was=depth;city.draw(frames[city.body],horizons[city.body].get(),d,width,pixel,color,depth,held);illuminated=sel(depth<was,F(0),illuminated);}
// civ}
            if(!inside){
                if(system&&(members==~0u?(system->extent.row(y)&&system->extent.packet(x)):!!(members&32u)))system->draw(x,y,d,width,color,depth);
                if((members&64u)&&points.count)points.draw(x,y,d,color,depth);
                if((members&128u)&&convoy){                                             // PERI_TRAFFIC: ships on their way between the places (traffic.hpp)
                    constexpr int many=int(sizeof(F)/sizeof(float));bool some=members!=~0u;if(!some)for(const auto& q:convoys)some=some||(y>=q.y0&&y<q.y1&&x<q.x1&&x+many>q.x0);
                    if(some){alignas(64) float o[4][many];const V was=color*color;std::memcpy(o[0],&was.x,sizeof o[0]);std::memcpy(o[1],&was.y,sizeof o[1]);std::memcpy(o[2],&was.z,sizeof o[2]);std::memcpy(o[3],&depth,sizeof o[3]);
                        if(peri::traffic::draw(*convoy,x,y,many,o[0],o[1],o[2],o[3])){V now(0);F far;std::memcpy(&now.x,o[0],sizeof o[0]);std::memcpy(&now.y,o[1],sizeof o[1]);std::memcpy(&now.z,o[2],sizeof o[2]);std::memcpy(&far,o[3],sizeof o[3]);
                            const auto changed=(now.x<was.x)|(was.x<now.x)|(now.y<was.y)|(was.y<now.y)|(now.z<was.z)|(was.z<now.z);color=sel(changed,V(sqrtF(now.x),sqrtF(now.y),sqrtF(now.z)),color);illuminated=sel(far<depth,F(0),illuminated);depth=far;}}
                }
                if(skyline&&!sealed)skyline->draw(x,y,d,width,color,depth,&illuminated,c.nearBody==0?&leaf:nullptr);
                if(tether){
                    // Coverage belongs to its receiver. A nearer opaque
                    // car, cable or landing still needs its own weather.
                    const F prior=depth;
                    tether->draw(x,y,d,width,color,depth,cabin?&*cabin:nullptr);
                    illuminated=sel(depth<prior,F(0),illuminated);
                }
// line{
                if(thread&&!cabin&&!trunk&&!lineInFront)thread->draw(x,y,d,color,depth,charts.lens[0]);
// line}
// cable{
                if(trunk&&!boxed&&(sealed||enclosed)){const F was=depth;trunk.draw(d,width,color,depth);illuminated=sel(depth<was,F(0),illuminated);}
// cable}
            }
            unsigned given=0;                                       // worlds whose town light is in the pixel
            auto atmosphere=[&](int i,F dust){
                const int id=active[i].id;
                if(id==1||!touches(i))return;
                if(city.farther())city.under(id,c.nearBody,given,d,width,color,depth);
                ephemeris::Scope scope(id,c.preciseTime());
                const V ray=charts.lens[id].turn(d);
                if(id==2){if(cloud)cloud->draw(x,y,ray,width,color,depth);return;}
                const F lit=sel(depth<farT,F(1),dust);
                V ion(0);
                if(id==4&&curtains)ion=curtains->draw(x,y,ray,depth,color);
                F accounted=id==c.nearBody?illuminated:F(0);
                if(id==0&&!garden){
                    F bed=foliage::flux.surface(depth);
                    accounted=accounted+(1.f-accounted)*bed;
                }
                nightglow::Transfer path{weather[id],id==0?oxygen:0.f,id==0&&any(bank.area>0.f)?&bank:nullptr};
                if(id==0&&id==c.nearBody&&(garden||leaf.hasRim||leaf.hasStreet)&&
                    leaf.transport(path,&marine,*charts.lens[id].cam,ray,width,color,depth,dust,accounted,x,y,farT))return;
                path.apply(ray,depth,width,color,lit,&marine,charts.lens[id].cam,x,y,accounted);
                if(id==4&&curtains)color=aurora::Curtains::illuminate(color,ion);
                if(id==4&&suspended.on)suspended.apply(d,depth,width,color);
                if(((id==4&&glacierRim)||(id==3&&volcanicRim))&&leaf.hasRim){
                    // The terrain sees only the short column to the crest.
                    // Preserve the full slant path through volcanic dust
                    // or ice haze for the exposed photosphere until here.
                    // Keep the original result under a nearer occluder.
                    auto open=(leaf.area>0.f)&(depth>leaf.terrain);
                    if(any(open)){
                        F stop=sel(open,leaf.terrain,F(0));
                        V ice=sel(open,leaf.frontBed,V(0));
                        V local=ray;
                        if(horizons[id]&&frames[id].altitude<=105000.f)
                            local=coveredIce(ray,V(frames[id].up),width,leaf.area);
                        V glow(0);
                        if(id==4&&curtains)glow=curtains->draw(x,y,local,stop,ice);
                        path.apply(local,stop,width,ice,F(1),&marine,charts.lens[id].cam,x,y,F(0));
                        if(id==4&&curtains)ice=aurora::Curtains::illuminate(ice,glow);
                        if(id==4&&suspended.on)suspended.apply(local,stop,width,ice);
                        V light=mix(color*color,ice*ice,leaf.area);
                        color=sel(open,foliage::display(light),color);
                        depth=sel(open&(leaf.area>.5f),stop,depth);
                    }
                }
            };
            for(int i=n-1;i>=front;i--)atmosphere(i,0);
            const bool ringFrame=ephemeris::enabled()&&observer!=1&&(gas||disc);
            if(ringFrame)ephemeris::bind(1,c.preciseTime());
            const V ringRay=(gas||disc)?charts.lens[1].turn(d):d;
// civ{
            if(city)city.drawGas(d,width,color,depth);                  // before cloud and rings: both are put in front of us by depth
            if(green){
                city.greenLight(d,depth);const auto lampsHere=metropolis::LampScope::current;metropolis::LampScope own(lampsHere.owner,lampsHere.sample,0);
                geo::Garden::afloat=true;green->draw(x,y,lanes,d,width,color,depth);geo::Garden::afloat=false;
            }
// civ}
            Limb limb(depth);
            // The broadest populated belt reaches 13.25*.224 Mm, plus
            // under .05 Mm of solid radius. The live near swarm is local
            // to a kilometre and the moonlet corridor lies at 25 Mm.
            // From here all local solids lie in front of the gas shell.
            const bool afterIce=gas&&disc&&!withinClouds&&flecks&&ringView.radial>20.&&
                                c.nearBody==1&&ringsim::Particles::coverageMode()>=2;
            if(gas&&!withinClouds&&!afterIce){
                if(disc)limb.behind(ringView,ringRay,width,color,depth);
                giant.integrate(beam,jove,x,y,ringRay,width,color,depth);
            }
            V backdrop=color;
            F distant=depth,shadow=1;
            ringsim::Particles layers;
            ringsim::Particles* rocks=nullptr;
            // Inside the sheet, nearby opaque ice hides much of the
            // wider belt. Keep projected shadows first, then use the
            // contact distance to reject hidden fragment marches.
            bool iceFirst=flecks&&disc&&std::abs(ringView.height)<.000012;
            if(belt){
                const int k=x>>4;
                F denominator=dot(d,ringView.N);
                F sunHit=lo(99.f,hi(0,-float(ringView.height)/signCopy(hi(.000001f,absF(denominator)),denominator)));
                V surface=d*sunHit;
                for(int i=0;i<sizes[k];i++){
                    const Floe& rock=belt->rocks[indices[k][i]];
                    if(!iceFirst&&rock.screen.row(y)&&rock.screen.packet(x)){
                        if(!rocks){rocks=&layers;layers.clear(distant);}
                        floe(rock,d,width,layers);
                    }
                    if(rock.umbra.row(y)&&rock.umbra.packet(x)){
                        F attenuation=FloeCast::enabled()?rock.cast.integrate(rock,surface,width*sunHit,d,denominator):
                                                              floeUmbra(rock,surface,width*sunHit);
                        shadow=shadow*attenuation;
                    }
                }
            }
            if(flecks&&disc){
                if(!rocks)layers.clear(distant);
                flecks->draw(x,y,d,width,shadow,ringView.coverage(d),layers);
                if(iceFirst&&belt){
                    const int k=x>>4;
                    for(int i=0;i<sizes[k];i++){
                        const Floe& rock=belt->rocks[indices[k][i]];
                        if(rock.screen.row(y)&&rock.screen.packet(x))floe(rock,d,width,layers);
                    }
                }
                if(layers.count)rocks=&layers;
            }
            if(afterIce){
                bool hidden=rocks&&layers.sealed()&&all(layers.limit()<3.2f);
                if(hidden){
                    // A grazing ray may still have a second arc behind
                    // the giant. Keep that limb on the full path.
                    F center=-dot(ringView.p,ringRay);
                    V closest=ringView.p+ringRay*center;
                    constexpr float base=Aurelia::R+Aurelia::bottom;
                    hidden=all(center>0)&&all(dot(closest,closest)<base*base);
                }
                if(hidden)distant=layers.limit();
                else{
                    limb.behind(ringView,ringRay,width,color,depth);
                    giant.integrate(beam,jove,x,y,ringRay,width,color,depth);
                    distant=depth;
                    backdrop=color;
                    if(rocks)layers.truncate(distant);
                }
            }
            if(rocks){
                depth=layers.d0;
                color=layers.composite(backdrop);
            }
            F dust=0;
            if(disc){
                F near=rings(ringView,ringRay,color,depth,width,rocks,lo(distant,limb.stop),shadow,backdrop);
                dust=near+(1-near)*limb.alpha;
            }
            const F beforeGas=depth;if(gas&&withinClouds)giant.integrate(beam,jove,x,y,ringRay,width,color,depth);const F behindGas=depth;
            if(ringFrame)ephemeris::bind(observer,c.preciseTime());
            if(lineInFront)thread->draw(x,y,d,color,depth,charts.lens[0]);
            if(cableFront&&trunk.fill)trunk.finish(color,depth);
            for(int i=front-1;i>=0;i--)atmosphere(i,dust);
            if(eruptions)eruptions->draw(x,y,d,width,depth,color,weather[eruptions->body()]);
            if(lofted&&c.nearBody==3)lofted->molten(x,y,d,width,color,depth);
            if(lofted)lofted->draw(x,y,d,width,color,depth);
            // Clip the local mist against opaque depth, then composite
            // it in front of the distant air on both sides of the horizon.
            coast.transport(x,y,d,depth,color);
            quay.transport(x,y,d,depth,color);
            if(haze){
                const auto& hall=weather[0].indoors;const F still=hall.any()?hall.inside(charts.lens[0].turn(d),F(0))*hall.inside(charts.lens[0].turn(d),depth*.9999f):F(0);
                if(!all(still>0.f)){const V clear=color;haze->draw(x,y,d,width,color,depth,garden?&leaf:nullptr);if(any(still>0.f))color=sel(still>0.f,clear,color);}
            }
            if(showers)showers->draw(x,y,lanes,d,width,color,depth,garden?&leaf:nullptr);
            if(skyline&&!skyline->wings.field.light.empty())skyline->wings.apply(color,x,y);
// civ{
            if(city){
                const auto through=[&](V& seen,F far){                  // the air between us and something of the city at this distance; no leaves: they are in the picture already
                    if(gas&&withinClouds&&city.gasVeil()){F z=far;giant.integrate(beam,jove,x,y,ringRay,width,seen,z);}
                    if(!city.veilAir())return;
                    const int id=city.body;for(int i=0;i<n;++i)if(active[i].id==id&&id!=1&&id!=2&&touches(i)){
                        ephemeris::Scope scope(id,c.preciseTime());nightglow::Transfer{weather[id],id==0?oxygen:0.f}.apply(charts.lens[id].turn(d),far,width,seen,F(1),&marine,charts.lens[id].cam,x,y,F(0),F(0));
                        if(id==4&&suspended.on)suspended.apply(d,far,width,seen);}
                    coast.transport(x,y,d,far,seen);quay.transport(x,y,d,far,seen);
                    if(haze)haze->draw(x,y,d,width,seen,far,nullptr);
                    if(showers)showers->draw(x,y,lanes,d,width,seen,far,nullptr);
                };
                civcitydraw::landFrame=&frames[city.body];city.veil(d,width,color,gas&&withinClouds&&city.gasVeil()?sel(depth<behindGas,depth,beforeGas):depth,through);city.air(d,width,color,depth);}if(city.farther())city.distant(d,width,color,depth,given);      // PERI_CIV_POINTS
// civ}
            between::store(x,y,depth,c.w-x);
            iris.capture(rgb+((y-y0)*stride+x-left)*3,ember.open?ember.develop(iris,color,depth,x,y,std::min(16,c.w-x)):color,x,y,std::min(16,c.w-x),ember.open);
        }
    }
    }
// civ{
    city.finishSky(landSky);
// civ}
    if(peri_glow::litPackets==litBefore)reuse.publish();
}

void renderBeamBegin(const Camera* c,int count){const civtrim::Scope atWork;
    const ephemeris::SolarScope solarClock(count>0?ephemeris::solarFrame(*c):ephemeris::SolarFrame{});
    peri::sharedviews::begin(c,count);
    peri::staging::begin(c,count);
    peri::Aurelia::SharedBeams::begin(c,count);
    peri::pelagic::Beam::begin(c,count);
}
// civ{
#include "start-tables.hpp"
#include "town-tables.hpp"
#include "civ-prepare.hpp"
// civ}

#include "arriving.hpp"
#include <chrono>
#include <mutex>
// PERI_CIV_VESPERDOME=1. Mean over the sky, weighed for level ground, of what a ray from the place outwards collects: 64 fixed rays, the same for every camera, strip and player. No sun discs.
namespace peri::civcitydraw {
void domeAt(const Camera& c,const double* at,std::array<float,3>& to){
    static const bool on=[]{const char* q="1";return q&&*q=='1';}();if(!on||!volcanism::valid())return;
    // One answer for the same place, moment and weather. Rounded to a centimetre: the place is worked out from the eye.
    const auto& f=atmosphere::fields[0];const double when=c.preciseTime();std::array<double,8> key{std::round(at[0]*100),std::round(at[1]*100),std::round(at[2]*100),when,double(f.preciseFraction(when)),double(f.current.size()),0,0};
    {const size_t n=f.current.size();for(size_t i=0;i<16;++i)key[6]=key[6]*1.37+double(f.current[n*i/16]);}
    struct Held {std::array<double,8> key;std::array<float,3> light;};static std::mutex door;static std::vector<Held> held;static size_t next=0;std::lock_guard<std::mutex> hold(door);
    for(const Held& h:held)if(h.key==key){to=h.light;return;}
    const auto t0=std::chrono::steady_clock::now();
    const double x=std::round(at[0]*100)*.01,y=std::round(at[1]*100)*.01,z=std::round(at[2]*100)*.01,r=std::sqrt(x*x+y*y+z*z),s=(1.+60./r)*1e-6;      // 60 m over the place
    Camera q=c;q.nearBody=3;q.nearEye[0]=x*s;q.nearEye[1]=y*s;q.nearEye[2]=z*s;
    ephemeris::Scope scope(3,when);const auto air=std::make_unique<Weather>(q,3);const V up(float(x/r),float(y/r),float(z/r)),e=norm(cross(up,V(.123f,.871f,.476f))),n=cross(up,e);
    constexpr int rays=64;double sum[3]{};
    for(int i=0;i<rays;i+=lanes){
        V d;for(int k=0;k<lanes;++k){const double u=(i+k+.5)/rays,a=(i+k)*2.399963229728653,w=std::sqrt(u);d.x.v[k]=float(w*std::cos(a));d.y.v[k]=float(std::sqrt(1.-u));d.z.v[k]=float(w*std::sin(a));}
        V got(0.f);air->apply(norm(e*d.x+up*d.y+n*d.z),F(100000.f),F(.05f),got,F(1));for(int k=0;k<lanes;++k){sum[0]+=got.x.v[k];sum[1]+=got.y.v[k];sum[2]+=got.z.v[k];}
    }
    for(int k=0;k<3;++k)to[size_t(k)]=float(sum[k]/rays);
    if(held.size()<32)held.push_back({key,to});else held[next++%32]={key,to};
    static const bool say=std::getenv("PERI_CIV_SKYSAY")!=nullptr;if(say)std::fprintf(stderr,"VESPERDOME %.3f light %.5f %.5f %.5f in %.2f ms\n",when,to[0],to[1],to[2],std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count());
}
}
// Places are objects of their own: they ask by this name. at: metres, axes of the world this thread is drawing.
extern "C" void peri_civ_open(const double* at,double* share){
    const auto& o=peri::civcitydraw::openSky;const auto q=peri::arriving::at(o.body,{at[0],at[1],at[2]},o.seconds);share[0]=q.main;share[1]=q.second;
    static const bool tell=std::getenv("PERI_CIV_CHECK")!=nullptr;static thread_local double said=-1;
    if(tell&&said!=share[0]+2*share[1]){said=share[0]+2*share[1];std::fprintf(stderr,"PERI_CIV: of the two suns %.4f and %.4f arrive\n",share[0],share[1]);}
}

extern "C" const uint32_t* peri_live_annual(size_t* count){
    const auto& grid=peri::geo::climate::annual().grid;
    *count=grid.size();
    return grid.data();
}
