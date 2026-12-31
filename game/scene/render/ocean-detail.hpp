#include "parts.hpp"
#include "ripple-atlas.hpp"
// Included in Skyline. Integrate the unresolved slope lobe against the
// physical buildings, pylons and decks in the current city frame. The
// direct solar lobe stays in ocean.hpp. These paths only supply radiance
// missing from the filtered sky and distant terrain.
struct WetRay {
    using Selected=decltype(F(0)>F(1));
    const Skyline& town;
    V p,up,incident;
    F pixel;
    __attribute__((noinline)) V difference(V d,Selected selected,F spread)const{
        auto useful=selected&(dot(up,d)>.0001f);
        if(!any(useful))return V(0);
        F reach=lo(5400.f,520.f/hi(.001f,d.y));
        Surface hit(mask(reach,useful));
        town.rays.trace<true>(hit,p,d);
        auto valid=useful&(hit.skin>.5f)&(hit.t>.002f);
        if(!any(valid))return V(0);
        F dist=mask(hit.t,valid);
        V target=p+d*dist;
        V n=unitOrZero(hit.n);
        F cone=sqrtF(sq(pixel)+sq((spread+.00031f)*dist));
        F light=town.rays.visibility(target,n,cone);
        yard::paths::Contact bounce{&town.rays,target};
        V L=Glaze{true,0,town.sky.get()}.shade(hit,d,cone,light,true,&bounce);
        V shaded=displayMetal(L*1.59f);
        F edge=smooth(5360.f,2380.f,dist)*smooth(.0f,.027f,dot(up,d));
        return mask((shaded*shaded-incident)*edge,valid);
    }
    // Reflect the resolved normal at the actual water intersection on
    // every native ray. A pair of wider beams accounts for the projected
    // specular tail. The lower hemisphere is folded only at grazing
    // incidence, where submerged normals cannot be seen from above.
    V detail(V d,V view,Selected useful,F slope,int mode)const{
        auto horizon=[&](V ray,F soften){
            F elevation=dot(ray,up);
            F clipped=.5f*(elevation+sqrtF(sq(elevation)+sq(soften)));
            return unitOrZero(ray+up*(clipped-elevation));
        };
        F incidence=sat(dot(view,up));
        F opening=sqrtF(.000001f+sq(slope)*.038f);
        V center=horizon(d,opening);
        F width=lo(.011f,.071f*slope+.0008f);
        if(mode==24)return difference(center,useful,width);
        V east=unitOrZero(cross(view,up));
        V rise=unitOrZero(cross(center,east));
        F broad=lo(.184f,(.476f+.57f*incidence)*slope);
        F thin=broad*hi(.172f,incidence);
        auto pair=[&](V offset,F softness){
            V first=horizon(center+offset,opening);
            V second=horizon(center-offset,opening);
            return .5f*(difference(first,useful,softness)+difference(second,useful,softness));
        };
        V along=rise*broad+east*(thin*.618f);
        V across=rise*(-.557f*broad)+east*thin;
        V base=difference(center,useful,width);
        if(mode==25)return mix(base,pair(along,.42f*broad),F(.463f));
        V near=pair(along,.28f*broad);
        V side=pair(across,.25f*broad);
        V total=base*.382f+near*.316f+side*.302f;
        if(mode==26)return total;
        V far=pair(rise*(2.5f*broad),.54f*broad);
        V wing=pair(east*(2.1f*thin),.4f*broad);
        return total*.749f+far*.138f+wing*.113f;
    }
    V integral(V d,V view,Selected useful,F slope,int pairs)const{
        // Slope probability is the projected GGX normal distribution.
        // Match antipodal slopes in a low-discrepancy disk. The Jacobian
        // from half vector to radiance direction changes the weight by
        // (v.h)/(n.h). Terms common to all samples divide out. Estimate
        // the conditional mean, leaving total Fresnel power to traceSea.
        V half=unitOrZero(view+d);
        V axis=unitOrZero(cross(view,half));
        V rise=cross(half,axis);
        F denom=F(0);
        V delta(0);
        F spread=.78f*slope/std::sqrt(float(2*pairs+1));
        auto add=[&](V micro,F cosine){
            F angle=sat(dot(view,micro));
            V beam=micro*(angle*2)-view;
            F tilt=sat(dot(half,beam));
            F gate=sat(dot(beam,up));
            F ct=sqrtF(.4375f+.5625f*sq(angle));
            F f=.5f*(sq((.75f*angle-ct)/(.75f*angle+ct))+sq((angle-.75f*ct)/(angle+.75f*ct)));
            F smith=2*tilt/hi(.00001f,tilt+sqrtF(sq(slope)+(1-sq(slope))*sq(tilt)));
            F weight=f*smith*angle*smooth(.0f,.007f,gate)/hi(.025f,cosine);
            denom=denom+weight;
            delta=delta+difference(beam,useful&(weight>0),spread)*weight;
        };
        add(half,F(1));
        for(int i=0;i<pairs;++i){
            float phi=(i+.5f)*1.94161104f;
            float radius=std::sqrt(float(2*i+2)/float(2*(pairs-i)-1));
            V az=rise*std::cos(phi)+axis*std::sin(phi);
            F r=slope*radius;
            F c=1/sqrtF(1+sq(r));
            add((half+az*r)*c,c);
            add((half-az*r)*c,c);
        }
        return delta*(1/hi(1.e-7f,denom));
    }
};
IN_RAIL static V ocean(const void* ptr,V ambient,V location,V beam,V normal,
                                         F pixel,F roughness,F coverage)
#ifdef PART_RAIL
{
    const auto& town=*static_cast<const Skyline*>(ptr);
    V local=town.axes.local(location);
    V p=V(town.eye.f())+local;
    V d=town.axes.local(beam);
    F bound=dot(p,p);
    auto useful=(coverage>.0001f)&(bound<sq(F(34800)))&(pixel<18.f);
    if(!any(useful))return ambient;
    F fade=smooth(18.f,6.f,pixel)*smooth(34800.f*34800.f,30900.f*30900.f,bound);
    if((!town.town||!::ephemeris::enabled())&&town.eye.dp(town.eye)>79000.*79000.){
        float tail=float(town.fractionalRange());
        if(tail>=1.f)return ambient;
        fade=fade*(1.f-tail);
    }
    WetRay ray{town,p,town.axes.local(normal),ambient*ambient,pixel};
    int mode=waterMode();
    if(mode>=24&&mode<=28){
        F core=mode==28?.127f+.201f*smooth(.0f,.059f,pixel):F(1);
        V delta=ray.detail(d,unitOrZero(-local),useful,roughness,mode==28?24:mode);
        if(mode==28)delta=mix(delta,town.interpolate(local,d,ray.up,ray.incident,roughness,23),core);
        return sel(useful,daylight::root(ray.incident+delta*fade),ambient);
    }
    if(mode>=8){
        V delta=town.interpolate(local,d,ray.up,ray.incident,roughness,mode);
        V result=daylight::root(ray.incident+delta*fade);
        return sel(useful,result,ambient);
    }
    int pairs=mode==2?1:mode==3?2:mode==4?4:mode==5?8:mode==6?32:64;
    V delta=mode==1?ray.difference(d,useful,.78f*roughness):
        ray.integral(d,unitOrZero(-local),useful,roughness,pairs);
    return daylight::root(ray.incident+delta*fade);
}
#else
;
#endif
