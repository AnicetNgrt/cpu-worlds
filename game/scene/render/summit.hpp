// Included from terrain.hpp within peri::geo.
// Coupled direct, returned diffuse and rough specular terrain lighting.
namespace summit {
using Light=shadeworld::Lighting;

inline Light sample(const Frame& frame,const Intersection& hit,const Horizon* horizon,F fallback,F dry,F mu){
    auto surface=hit;
    if(!newland::shelter.lands.empty()&&any(dry<1.f))dry=hi(dry,newland::shaded(hit.up,7790.f-(hit.field.raw+frame.level),surface));
    const float scale=shadeworld::shadowScale(frame);
    // The local polar survey ends at 182 km. The planetary solar map
    // remains registered independently using the precise crust origin.
    if(!horizon&&(scale>=1.f||frame.altitude<=182000.f))return {fallback,1,0};
    F support=smooth(-.151f,-.062f,mu)*smooth(.196f,.087f,hit.t*scale)
             *smooth(182000.f,143000.f,frame.altitude*scale)*dry;
    if(!any((support>0.f)&(hit.coverage>0.f)))return {fallback,1,0};
    surface.coverage=surface.coverage*support;
    const auto& g=surface.field;
    F sheet=0;
    F metres=hit.t*1.e6f;
    if(any((g.riverWet>0.f)&(metres<126.f))){
        F separation=g.bed-(frame.low+g.lake);
        F moving=sel(g.lake>0.f,smooth(1.f/256.f,.15f,separation),F(1));
        sheet=g.riverWet*smooth(-.21f,-1.62f,g.margin)*smooth(126.f,43.f,metres)
              *smooth(.65f,3.8f,g.raw+(frame.level-7790.f))*moving;
    }
    auto measured=shadeworld::query(frame,surface,horizon,0,0.f,sheet);
    return shadeworld::blend({fallback,1,0},measured,support);
}

// Adjacent walls intercept a portion of the ambient sky. Account for
// their illuminated projected area separately from sky view. The page
// stores irradiance weighted by occluded solid angle over each octave.
inline V returnLight(Light rays,F nDotUp,F ice,F moss){
    F enclosure=1.f-rays.open;
    F steep=sat(1.f-nDotUp);
    F view=sat(enclosure+.37f*steep*rays.open);
    F flux=lo(view,hi(0.f,rays.hit)+(.151f+.146f*rays.open)*steep);
    V stone=mix(V(.203f,.134f,.091f),V(.059f,.145f,.051f),moss);
    V adjacent=mix(stone,V(.589f,.656f,.743f),ice);
    return adjacent*(flux/(1.f-.227f*ice*view));
}

// Isotropic GGX with height-correlated Smith visibility. The half-width
// includes unresolved slopes and the finite solar disk. Surface colors
// are in square-root light units elsewhere, so integrate energy first.
inline V reflection(const Frame& f,V d,V n,V radial,Light rays,F daylight,F variance,F polish,F cone){
    F nv=sat(-dot(n,d)),nl=sat(dot(n,key()));
    F square=lo(.891f,.384f-.327f*polish+.291f*variance+sq(hi(0.f,cone))*.011f);
    F g1=sqrtF(square+(1.f-square)*sq(nl));
    F g2=sqrtF(square+(1.f-square)*sq(nv));
    F smith=1.f/hi(.003f,2.f*(nv*g1+nl*g2));
    V half=key()-d;
    half=half*(1.f/sqrtF(hi(.00001f,dot(half,half))));
    F h=sat(dot(n,half));
    F f0=.039f-.015f*polish;
    auto schlick=[&](F cosine){F a=1.f-cosine;return f0+(1.f-f0)*pow4(a)*a;};
    F distribution=square/sq(1.f+(square-1.f)*sq(h));
    F spec=schlick(sat(dot(half,key())))*nl*smith*distribution*rays.vis;
    F horizon=smooth(-.021f,.086f,dot(radial,key()));
    V sun=V(1.038f,.978f,.891f)*(spec*horizon)*shadeworld::watts();
    V mirror=d-n*(2.f*dot(n,d));
    F axis=dot(radial,mirror);
    V sky=V(.103f,.177f,.321f)*daylight;
    F local=smooth(84000.f,37000.f,f.altitude)*smooth(38.f,7.f,cone);
    if(f.dome&&any(local>0.f)){
        V lookup=f.dome->specular(mirror,lo(.65f,sqrtF(square)));
        sky=mix(sky,lookup,local);
    }
    V diffuse=V(.053f,.061f,.037f)*daylight;
    V around=mix(diffuse,sky,rays.open*smooth(-.24f,.33f,axis));
    F schlickSky=f0+(1.f-f0)*pow4(1.f-nv)*(1.f-nv)*sq(1.f-square);
    return sun+around*(schlickSky/(1.f+.51f*square));
}

inline V surface(const Frame& f,const Intersection& hit,V d,V ng,V ground,F h,F grain,F slope,
                 F outcrop,F visibility,F direct,F diffuse,F sheet,F growth,F cone,F rough,Light rays,F high,const brook::Face& wall){
    V radial=hit.up;
    F dry=smooth(7789.84f,7790.46f,h)*(1.f-hit.field.riverWet);
    F bare=sat(.46f*outcrop+.72f*hit.field.rock+.159f*slope+.104f*grain);
    F leaf=sat(growth)*(1.f-bare)*(1.f-high);
    F angle=sat(dot(ng,radial));
    F opening=sat(rays.open*(.507f+.493f*angle));
    F shadow=sq(1.f-sat(diffuse));
    V back=returnLight(rays,angle,high,leaf);
    F daylight=smooth(-.17f,.11f,dot(radial,key()));
    F enclosure=1.f-(1.f-opening)*(.21f+.731f*shadow);
    V energy=ground*ground*enclosure;
    V diffuseGain=mix(V(.19f,.17f,.14f),V(.441f,.521f,.64f),high);
    // Snow above the reach can return a bright blue sky. Multiply
    // that returning radiance by the exposed face's own albedo.
    diffuseGain=mix(diffuseGain,wall.reflectance,wall.area);
    energy=energy+back*diffuseGain*((.81f+.38f*shadow)*daylight)*shadeworld::watts();
    F mineral=dry*bare*(1.f-.83f*high)*smooth(293.f,52.f,cone);
    if(any(mineral>.0f)){
        F polish=sat(.05f+.61f*sheet+.11f*grain+.281f*hit.field.riverCover);
        V spec=reflection(f,d,ng,radial,rays,daylight,rough,polish,cone);
        energy=energy+spec*((.51f+.38f*polish)*mineral);
    }
    F fade=dry*smooth(184.f,87.f,cone);
    return mix(ground,skylight::display(skylight::positive(energy)),fade);
}
inline V snow(V ground,F h){
    F high=smooth(8840.f,10280.f,h);
    F luma=ground.x*.263f+ground.y*.641f+ground.z*.096f;
    F limb=hi(0.f,luma-.451f);
    F correction=1.47f*sq(limb)/(1.f+1.47f*limb);
    return ground*(1.f-high*correction/hi(.451f,luma));
}

// Pair a grain slope with its complementary facet. Their projected
// areas add to the projection of the coarse surface in every direction.
// This keeps a fine lobe from seeing through the back of a rock.
struct FacetPair {
    V normal,fine,mirror;
    F c;
    FacetPair(V coarse,V relief,V view){
        normal=norm(coarse);
        F u=dot(normal,relief);
        V slope=relief-normal*u;
        // Limit unsupported slopes to sixty degrees. Blend the facet
        // towards its base as its silhouette crosses the incident eye.
        V n=normal*hi(.00001f,hi(u,sqrtF(dot(slope,slope)*(1.f/3.f))))+slope;
        F v=hi(.00001f,dot(view,normal));
        fine=norm(n*v+normal*hi(.0f,.001f*v-dot(view,n)));
        c=sat(dot(fine,normal));
        mirror=normal*(2*c)-fine;
    }
    inline V ambient(const foliage::Field& source)const{
        auto law=[](F z){
            F u=z*z;
            return u+.08203125f*(1.f-u)*(1.f-5.f*u);
        };
        F z=dot(normal,source.normal),p=dot(fine,source.normal);
        V a=(source.up+source.down)*.5f-source.rim;
        V e=source.rim+a*law(z);
        V half=source.offAxis(normal)+(source.up-source.down)*(.5f*z);
        // Even part of the projected cosine integrates exactly as the
        // difference of the two slopes. For the linear odd field the
        // visible transverse moment contracts by 1 - 2*theta/pi.
        V pair=(e+half)*c;
        V change=a*(.5f*(law(p)-law(2*c*z-p)));
        F theta=met::angle(sqrtF(hi(0.f,1.f-sq(c))),c);
        V transverse=fine-normal*c;
        V odd=source.offAxis(transverse)+(source.up-source.down)*(.5f*(p-c*z));
        V value=pair+change+odd*(1.f-.63661977236758f*theta);
        return foliage::positive(V(lo(value.x,2.f*pair.x),lo(value.y,2.f*pair.y),lo(value.z,2.f*pair.z)));
    }
    inline F aperture(V direction,float radius)const{
        F p=dot(fine,direction),u=dot(normal,direction),q=2.f*c*u-p;
        // Away from a horizon use the exact point-source projection.
        auto soft=(absF(p)<radius)|(absF(u)<radius)|(absF(q)<radius);
        F area=lo(sat(p),2.f*c*sat(u));
        if(!any(soft))return area;
        // Integral of the positive first moment over a circular disc.
        auto disc=[&](F x){
            F t=x/radius,g=hi(0.f,1.f-t*t);
            return hi(0.f,x*radiometry::disk(t)+(.2122065908f*radius)*g*sqrtF(g));
        };
        F one=disc(p);
        F share=one/hi(.0000001f,one+disc(q));
        return sel(soft,2.f*c*disc(u)*share,area);
    }
};
// deep: under crowns it gets the same light as the ground and the leaves there, with what comes through the crowns and back from the ground.
inline V facets(const Frame& f,V d,V base,V relief,V mat,F depth,F wet,F height,bool deep=false){
    auto p=Ray(f,d,0.f).at(depth);
    V up=norm(V(f.up)+p.dp*(1.f/f.r));
    auto& field=foliage::flux;
    const auto& incident=field.skyAt(d*depth);
    FacetPair facet(base,relief,-d);
    V n=facet.fine;
    F nv=sat(-dot(d,n)),rough=.387f-.316f*wet;
    F f0=.039f-.015f*wet,polish=.371f+.531f*wet;
    F view=sqrtF(rough+(1.f-rough)*sq(nv));
    V rho=mat*mat*(.98f-.346f*wet);
    auto fresnel=[&](F mu){
        return f0+(1.f-f0)*pow4(1.f-mu)*(1.f-mu);
    };
    auto star=[&](V direction,V power,int index){
        F nl=facet.aperture(direction,shadeworld::sourceRadius(index));
        V half=direction-d;
        half=half*(1.f/sqrtF(hi(.00001f,dot(half,half))));
        F h=sat(dot(n,half));
        F lobe=rough/sq(1.f+(rough-1.f)*sq(h));
        F geom=nl/hi(.003f,2.f*(nv*sqrtF(rough+(1.f-rough)*sq(nl))+nl*view));
        F fres=fresnel(sat(dot(half,direction)));
        return power*(rho*nl+V(1)*(geom*lobe*fres*polish));
    };
    field.sample.main=incident.primary?star(incident.sun,incident.keyLight,0):V(0);
    field.sample.second=incident.warm?star(incident.amber,incident.red,1):V(0);
    V mirror=d-n*(2.f*dot(n,d));
    F sky=smooth(-.24f,.33f,dot(up,mirror));
    V upper=incident.up;
    V diffuse=facet.ambient(incident);
    if(field.resolve){
        V point=d*depth;
        field.resolve(field.screenMap,point,field.coneAngle,field.sample.main,field.sample.second);
        if(const auto* local=foliage::localReturn;local&&local->cover&&local->cover->filled){
            // Preserve the slope pair's projected area. Only replace
            // the blocked upper hemisphere by the foliage seen there.
            F cover=local->closure(point);
            V leaf(local->leaf);if(deep)leaf=incident.understorey(leaf,cover);
            F top=sat(.5f+.5f*dot(n,incident.normal));
            V low=incident.down*(facet.c*(1.f-top));
            diffuse=diffuse+(leaf*(facet.c*top)-foliage::positive(diffuse-low))*cover;
            upper=mix(upper,leaf,cover);
        }
    }
    V indirect=mix(incident.down,upper,sky)*(fresnel(nv)*polish/(1.f+.51f*rough));
    F openness=.431f+.569f*height;
    field.sample.sky=(rho*diffuse+indirect)*openness;
    V radiance=field.sample.main+field.sample.second+field.sample.sky;
    if(metropolis::pelagosLamps()){
        radiance=radiance+metropolis::lampFront(d*depth,n,-d,.793f-.371f*(.19f+.27f*wet))*rho*openness;
    }
    return skylight::display(skylight::positive(radiance));
}

}
