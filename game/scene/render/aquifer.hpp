#pragma once
// A shallow valley aquifer extends beyond the bank actually cut by
// flowing water. Use the same stream graph, including surveyed turns,
// but interpolate the long-term piezometric head between the two nodes.
// This retains recharge from a losing stream as a weak influence while
// a discontinuous hydraulic jump cannot directly sustain distant trees.
namespace aquifer {
template<class T> inline bool present(T d){
    if constexpr(std::is_same_v<T,F>)return any(d<5476.f);
    else return d<5476.f;
}
template<class T> inline T supply(const hydro::Arc& a,Vec base,Vec rem,T x,T y,T z,T height){
    using hydro::ramp;using hydro::confined;
    if(a.flow+std::max(0.f,a.df)<=14.f)return T(0);
    T u=((base.x-a.base.x)+x)+(rem.x-a.rest.x);
    T v=((base.y-a.base.y)+y)+(rem.y-a.rest.y);
    T w=((base.z-a.base.z)+z)+(rem.z-a.rest.z);
    const Vec e=a.along,b=a.across;
    T axial=u*e.x+v*e.y+w*e.z;
    T t=confined(axial*a.inv),s=t*(1.f-t);
    T bend=s*((1.f-t)*a.k0-t*a.k1+4.f*s*(a.sweep+a.curve*(2.f*t-1.f)));
    T dx=axial-t*a.length,dy=u*b.x+v*b.y+w*b.z-bend;
    T d2=dx*dx+dy*dy;
    if(!present(d2))return T(0);
    T water=a.level+a.dz*t;
    T depth=height-water;
    T flux=a.flow+a.df*t;
    T established=ramp((flux-14.f)*(1.f/15.f));
    T drain=ramp((water-1.f)*(1.f/9.f))*ramp((10.f-depth)*.135f)*ramp((depth-.08f)*.81f);
    T continuity=1.f-.87f*ramp(T((std::abs(a.dz)*a.inv-.017f)*12.f));
    T spread=confined(flux*(1.f/90.f));
    T basin=ramp((5476.f-d2)*(1.f/5010.f));
    T lateral=basin*(spread+(1.f-spread)*basin);
    return lateral*established*continuity*drain;
}
template<class T> inline T sample(const hydro::Chart& c,float x,float y,T a,T b,T d,T h){
    int i=int(std::floor(x*(1.f/hydro::width)));
    int j=int(std::floor(y*(1.f/hydro::width)));
    auto& tile=hydro::fetch({c.face,c.i+i,c.j+j});
    auto section=tile.wide.at(x-i*hydro::width,y-j*hydro::width);
    T result=0;
    for(uint16_t k:section)
        result=upper(result,supply(tile.arcs[k],c.base,c.rest,a,b,d,h));
    return result;
}
inline float storage(const hydro::Chart& c,float bed){
    if(!c.active||bed<=0.f||c.empty>74.f)return 0.f;
    return c.taper()*sample(c,c.x,c.y,0.f,0.f,0.f,bed);
}
// The receiver sees the unresolved aquifer on exactly the
// local hydraulic footprint. Never retire its contribution on the
// lateral camera displacement, which would cut across a tilted ray.
inline F storage(const hydro::Chart& c,V p,F bed,F range=0.f){
    if(!c.active)return F(0.f);
    float dry=std::max(0.f,c.empty-74.f);
    auto active=(bed>0.f)&(dot(p,p)>dry*dry-.0001f)&(range<10300.f);
    if(!any(active))return F(0.f);
    F s=p.x,t=p.y,z=p.z;
    c.align(s,t,z);
    F x=c.x+c.ax.move(s,z),y=c.y+c.ay.move(t,z);
    F taper=smooth(10300.f,5800.f,range);
    if(c.edge){
        F u=lo(float(hydro::limit-c.i*hydro::width)-x,float(hydro::limit+c.i*hydro::width)+x);
        F v=lo(float(hydro::limit-c.j*hydro::width)-y,float(hydro::limit+c.j*hydro::width)+y);
        // The channel solver changes acceleration face on the far
        // side of a fold. Retain the same split physical point and
        // per-ray support there, even for a sparse grazing packet.
        auto beyond=active&(lo(u,v)<-150.f);
        if(any(beyond)){
            F far=mask(F(1),beyond),keep=mask(taper,active);
            F result=0.f;
            for(int k=0;k<int(sizeof(F)/4);k++){
                if(keep.v[k]<=0.f)continue;
                const float dx=p.x.v[k],dy=p.y.v[k],dz=p.z.v[k],b=bed.v[k];
                if(far.v[k]>0.f){
                    hydro::Chart other;
                    other.init(double(c.base.x)+c.rest.x+dx,
                               double(c.base.y)+c.rest.y+dy,
                               double(c.base.z)+c.rest.z+dz);
                    other.base=c.base;other.rest=c.rest;
                    result.v[k]=(keep.v[k]*other.taper())*sample(other,other.x,other.y,dx,dy,dz,b);
                }else result.v[k]=(keep.v[k]*smooth(4270.f,7430.f,hi(u,v)).v[k])*
                                          sample(c,x.v[k],y.v[k],dx,dy,dz,b);
            }
            return result;
        }
        taper=taper*smooth(4270.f,7430.f,hi(u,v));
    }
    if(!any(active))return F(0.f);
    taper=mask(taper,active);
    // The local projected width is bounded by twice the physical reach.
    // 2*74 + 22 + the projection guard fits in the 176 m mesh apron.
    float ax=hydro::value(x),ay=hydro::value(y);
    if(!any(hi(absF(x-ax),absF(y-ay))>22.f))
        return taper*sample(c,ax,ay,p.x,p.y,p.z,bed);
    F result=0.f;
    for(int k=0;k<int(sizeof(F)/4);k++){
        if(taper.v[k]<=0.f)continue;
        float gain=sample(c,x.v[k],y.v[k],float(p.x.v[k]),float(p.y.v[k]),float(p.z.v[k]),float(bed.v[k]));
        result.v[k]=taper.v[k]*gain;
    }
    return result;
}
} // namespace aquifer
