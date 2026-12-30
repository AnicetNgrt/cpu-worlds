#pragma once
// Included after terrestrial.hpp inside peri::geo. No view-specific
// reassignment of soil, rock, grass, canopy or snow is permitted here.
namespace terrestrial {
inline V archived(Column& column,const Frame& frame,V dp,F footprint,F ground){
    if(!cover::active.roots)return rootPower(floorPower(column));
    const auto* origin=frame.crust.xyz;
    auto& cache=cover::pages();
    V bed(0),leaves(0);
    // A close view often puts the whole vector on one 5 by 5 panel.
    // Reuse only a matching, fully refined panel at the final level.
    const cover::Smooth* adjacent=nullptr;
    auto read=[&](cover::Coord uv,float width){
        constexpr int last=cover::deepest*3;
        // Exact finest branch of Hierarchy::query. The clamp to 10um
        // cannot cross this exponent threshold, even for an empty ray.
        static_assert(.00001f*float(2./cover::spacing)<1.f/float(1u<<last));
        if(width*float(2./cover::spacing)>=1.f/float(1u<<last))
            return cache.query(uv,width);
        constexpr int k=last-1,n=cover::size<<k;
        double x=uv.u*n,y=uv.v*n;
        cover::Index p={std::min(n-1,int(x)),std::min(n-1,int(y))};
        if(!adjacent||!(adjacent->address==p))adjacent=&cache.at(p,k);
        return adjacent->template point<1>(float(4*(x-p.x)),float(4*(y-p.y)));
    };
    // When the whole packet shares four knots, one SIMD blend per
    // output channel has the same rounding as the native spectral blend.
    constexpr int lanes=sizeof(F)/sizeof(float),last=cover::deepest*3;
    constexpr int size=cover::size<<(last-1);
    bool vector=all(ground>0.f)&&all(footprint*float(2./cover::spacing)<1.f/float(1u<<last));
    cover::Coord coords[lanes];
    cover::Index first{};
    int knot=0;
    F dx,dy;
    // Keep hypot and atan2 on the original Cartesian doubles. The
    // equal-area projection that follows uses the same operations on
    // each half of a full packet. A signed zero chooses its original side.
    constexpr int half=lanes/2;
    if(all(ground>0.f)){
        using T=__m512d;
        using U=uint64_t __attribute__((vector_size(sizeof(F))));
        auto signedLike=[](T magnitude,T side){
            U x,y;
            __builtin_memcpy(&x,&magnitude,sizeof(x));
            __builtin_memcpy(&y,&side,sizeof(y));
            constexpr uint64_t sign=uint64_t(1)<<63;
            x=(x&~sign)|(y&sign);
            __builtin_memcpy(&magnitude,&x,sizeof(x));
            return magnitude;
        };
        for(int start=0;start<lanes;start+=half){
            auto lift=[&](F f){
                using Q=float __attribute__((vector_size(sizeof(F)/2)));
                Q p;
                __builtin_memcpy(&p,reinterpret_cast<const char*>(&f.v)+start*sizeof(float),sizeof(p));
                return __builtin_convertvector(p,T);
            };
            const T x=lift(dp.x)+origin[0],y=lift(dp.y)+origin[1],z=lift(dp.z)+origin[2];
            T r{},angle{};
            for(int j=0;j<half;++j){
                r[j]=std::hypot(x[j],z[j]);
                angle[j]=std::atan2(std::abs(z[j]),std::abs(x[j]));
            }
            const T length=_mm512_sqrt_pd(y*y+r*r);
            const T azimuth=angle*(2./cover::pi);
            const T divisor=length*(length+signedLike(y,T{}));
            const T radius=r/_mm512_sqrt_pd(_mm512_max_pd(divisor,_mm512_set1_pd(1.e-40)));
            const T a=radius*(1.-azimuth),b=radius*azimuth;
            const T u=.5+.5*signedLike(y<0.?1.-b:a,x);
            const T v=.5+.5*signedLike(y<0.?1.-a:b,z);
            for(int j=0;j<half;++j)coords[start+j]={u[j],v[j]};
        }
    }else{
        for(int j=0;j<lanes;j++)if(ground.v[j]>0)
            coords[j]=cover::map({origin[0]+double(dp.x.v[j]),origin[1]+double(dp.y.v[j]),origin[2]+double(dp.z.v[j])});
    }
    for(unsigned j=0;j<sizeof(F)/sizeof(float);j++){
        if(!(ground.v[j]>0))continue;
        const auto uv=coords[j];
        if(!vector)continue;
        if(!std::isfinite(uv.u+uv.v)){vector=false;continue;}
        double u=uv.u*size,v=uv.v*size;
        cover::Index p={std::min(size-1,int(u)),std::min(size-1,int(v))};
        float x=float(4*(u-p.x)),y=float(4*(v-p.y));
        int a=std::min(3,int(x)),b=std::min(3,int(y));
        int cell=5*b+a;
        if(!j){first=p;knot=cell;}
        else if(!(first==p)||cell!=knot){vector=false;continue;}
        dx.v[j]=x-a;dy.v[j]=y-b;
    }
    if(vector){
        const auto* p=cache.at(first,last-1).node+knot;
        auto get=[&](float a,float b,float c,float d){
            F bottom=F(a)+F(b-a)*dx,top=F(c)+F(d-c)*dx;
            return bottom+(top-bottom)*dy;
        };
        auto area=[&](int k){
            return get(p[0].area[k],p[1].area[k],p[5].area[k],p[6].area[k])*(1.f/255.f);
        };
        auto power=[&](int k){
            return get(p[0].power[k],p[1].power[k],p[5].power[k],p[6].power[k]);
        };
        auto crown=[&](int k){
            return get(p[0].crown[k],p[1].crown[k],p[5].crown[k],p[6].crown[k]);
        };
        column.rock=area(0);column.grass=area(1);column.trees=area(2);column.frost=area(3);
        bed=V(power(0),power(1),power(2));
        leaves=V(crown(0),crown(1),crown(2));column.crowns=crown(3);
    }else for(int j=0;j<lanes;j++){
        if(!(ground.v[j]>0.f))continue;
        auto uv=coords[j];
        if(!std::isfinite(uv.u+uv.v))continue;
        const auto result=read(uv,footprint.v[j]);
        const auto weights=result.area*(1.f/255.f);
        column.rock.v[j]=weights[0];
        column.grass.v[j]=weights[1];
        column.trees.v[j]=weights[2];
        column.frost.v[j]=weights[3];
        bed.x.v[j]=result.power[0];bed.y.v[j]=result.power[1];bed.z.v[j]=result.power[2];
        leaves.x.v[j]=result.crown[0];leaves.y.v[j]=result.crown[1];leaves.z.v[j]=result.crown[2];
        column.crowns.v[j]=result.crown[3];
    }
    column.cover=column.grass+column.trees;
    column.soilCover=hi(0.f,1.f-column.cover-column.frost-column.rock);
    if(!cover::active.projected()){
        // PCO1 before CRW1 holds only habitat. Reconstruct the two layers
        // from the resident ecology and the same analytic root integral.
        V n=V(frame.up)+dp*(1.f/frame.r);
        F h=7790.f+column.elevation;
        auto forest=stand(column,n,h);
        column.crowns=projected(column.guilds,column.trees,shelter(n,h),forest.section);
        column.foliage=forest.pigment;
        column.albedo=rootPower(mix(bed,column.foliage*column.foliage,column.crowns));
        return rootPower(bed);
    }
    // Both layers were integrated through the same equal-area hierarchy.
    // When the woody mass vanishes its pigment is unobservable. The floor
    // of a fully closed grove is still required for rays below the leaves.
    column.albedo=rootPower(bed+leaves);
    column.foliage=rootPower(leaves*(1.f/hi(.000001f,column.crowns)));
    F open=1.f-column.crowns;
    V floor=bed*(1.f/hi(.000001f,open));
    if(any(open<.000001f))floor=sel(open<.000001f,floorPower(column),floor);
    return rootPower(floor);
}
// The archive holds the planet's cover in cells of 8.7 km. Where the land sheet knows better, the column stays as it was sampled there.
inline V close(Column& column,const Frame& frame,V dp,F footprint,F ground){
    const V n=V(frame.up)+dp*(1.f/frame.r);const F known=landplants::inside(n);Column own=column;V floor=archived(column,frame,dp,footprint,ground);if(!any(known>0.f))return floor;
    const F h=7790.f+own.elevation;const auto forest=stand(own,n,h);own.foliage=forest.pigment;own.crowns=projected(own.guilds,own.trees,shelter(n,h),forest.section);
    F Column::* const shares[]={&Column::rock,&Column::grass,&Column::trees,&Column::frost,&Column::crowns,&Column::cover,&Column::soilCover};for(auto s:shares)column.*s=mix(column.*s,own.*s,known);
    column.foliage=mix(column.foliage,own.foliage,known);floor=mix(floor,rootPower(floorPower(own)),known);column.albedo=rootPower(mix(floor*floor,column.foliage*column.foliage,column.crowns));return floor;
}
}
