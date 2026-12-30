#pragma once
namespace peri::lift {
// A circular emitter and a receiver determine one vertical plane. Mark
// the directions in that plane occupied by each moving leaf. A clear
// bit proves the segment cannot meet a rider or either moving door.
// Set bits still require the finite, exact visibility query.
struct MobileAperture {
    static constexpr int cols=128,rows=32;
    std::array<int,2*cols> occupied{};
    void build(const yard::paths::Tree& tree,float radius,float height,float pitch){
        const auto angle=[](float x,float z){
            float t=std::abs(z)/std::max(.00001f,std::abs(x)+std::abs(z));
            if(x<0)t=2-t;
            return (z<0?4-t:t)*(cols*.25f);
        };
        auto low=[](float a,float b){return std::max(0.f,std::max(a,-b));};
        auto high=[](float a,float b){return std::max(-a,b);};
        for(const auto& leaf:tree.nodes){
            if(!leaf.count)continue;
            // The shading ray begins 1.8 mm along the surface normal
            // from its meridian. Enclose that whole translated segment.
            constexpr float guard=.0025f;
            const auto& a=leaf.range.low;
            const auto& b=leaf.range.high;
            const float x=a.x-guard,z=a.z-guard,X=b.x+guard,Z=b.z+guard;
            const float near=std::sqrt(low(x,X)*low(x,X)+low(z,Z)*low(z,Z))-radius;
            const float far=std::sqrt(high(x,X)*high(x,X)+high(z,Z)*high(z,Z))-radius;
            int begin=0,end=cols-1;
            if(x>0||X<0||z>0||Z<0){
                // Unwrap about an interior direction before taking the
                // extrema, including leaves straddling zero longitude.
                const float centre=angle(x+X,z+Z);
                float l=centre,r=centre;
                for(float u:{x,X})for(float v:{z,Z}){
                    const float t=angle(u,v);
                    const float m=t-centre>cols*.5f?t-cols:t-centre< -cols*.5f?t+cols:t;
                    l=std::min(l,m);r=std::max(r,m);
                }
                begin=int(std::floor(l-.001f));end=int(std::floor(r+.001f));
            }
            for(int deck=0;deck<2;++deck){
                const float top=height-pitch*deck;
                if(top<a.y-guard||(!deck&&b.y+guard< -1.88f))continue;
                const float y=std::max(0.f,top-b.y-guard),Y=std::max(0.f,top-a.y+guard);
                auto bin=[&](float dx,float dy,float bias){
                    if(std::abs(dx)+dy<.0001f)return bias<0?0:rows-1;
                    return std::clamp(int((rows*.5f)*(1+dx/(std::abs(dx)+dy))+bias),0,rows-1);
                };
                int lo=bin(near,near>0?Y:y,-.001f);
                int hi=bin(far,far>0?y:Y,.001f);
                unsigned arc=(~0u<<lo)&(~0u>>(rows-1-hi));
                for(int i=begin;i<=end;++i)occupied[(i&(cols-1))+deck*cols]|=int(arc);
            }
        }
    }
    static F column(V p,F row){
        F t=absF(p.z)/hi(.00001f,absF(p.x)+absF(p.z));
        t=sel(p.x<0,2-t,t);
        return lo(float(cols)-.0001f,sel(p.z<0,4-t,t)*(cols*.25f))+mask(float(cols),row< -1.f);
    }
    auto active(F column,F dx,F dy)const{
        F slope=dx/hi(.0001f,absF(dx)+hi(0,dy));
        I bit=toI(lo(rows-.0001f,hi(0,(rows*.5f)*(1+slope))));
#ifdef __AVX512F__
        I cells=_mm512_i32gather_epi32(toI(column),occupied.data(),4);
        return _mm512_test_epi32_mask(cells,_mm512_sllv_epi32(ivec(1),bit));
#else
        I cells=_mm512_i32gather_epi32(occupied.data(),toI(column),4);
        return F(_mm512_castsi256_ps(_mm512_srav_epi32(_mm512_sllv_epi32(cells,_mm512_sub_epi32(ivec(31),bit)),ivec(31))));
#endif
    }
};
// A radial beam from a ring light never leaves its meridian plane.
// The two decks use six ordinary bays and two pressure gates.
// Parameterize that 2-D family of rays by azimuth and elevation, not
// the camera. Pre-trace the stationary casters once and combine them
// with the actual moving passengers on every lighting query.
struct RadialSource {
    using Hit=colonies::Surface;
    using Tree=yard::paths::Tree;
    static constexpr int cols=176,rows=192,lanes=sizeof(F)/sizeof(float);
    static constexpr int plane=(rows+1)*(cols+1);
    std::array<float,2*plane> blocker{};
    float radial,height,lip;
    void build(const Tree& tree,float radius,float y,float inset){
        radial=radius;height=y;lip=inset;
        // Grid nodes include both sides of the physical bay boundary.
        // The last SIMD packet overlaps the preceding endpoint.
        for(int gate=0;gate<2;++gate)for(int x=0;x<=cols;++x){
            float t=float(x)/cols;
            V unit=unitOrZero(gate?V(t,0,1):V(1,0,-t));
            const V origin=unit*radius+V(0,y,0);
            for(int j=0;j<=rows;j+=lanes){
                int first=std::min(j,rows+1-lanes);
                F u;
                for(int l=0;l<lanes;++l)u.v[l]=(first+l)*(2.f/rows)-1.f;
                V beam=unitOrZero(unit*u+V(F(0),absF(u)-1,F(0)));
                Hit ray(8.f);
                tree.intersect(ray,origin+beam*inset,beam);
                for(int l=0;l<lanes;l++)
                    blocker[plane*gate+x+(first+l)*(cols+1)]=ray.t.v[l]+inset;
            }
        }
    }
    static F longitude(V p){
        F x=absF(p.x),z=absF(p.z);
        F r=lo(x,z)/hi(.001f,hi(x,z));
        return sel(p.x*p.z*(x-z)>0,(1-r)/(1+r),r)*cols;
    }
    F open(V p,F row,F radius,F angle,F distance,F mu)const{
        F dx=radius-radial,dy=height+row-p.y;
        F u=hi(0,lo(cols-.0001f,angle));
        F v=hi(0,lo(rows-.0001f,(rows*.5f)*(1+dx/hi(.001f,absF(dx)+hi(.001f,dy)))));
        F x=floorF(u),y=floorF(v);
        auto gate=(p.x*p.z>0)&(absF(p.x)<absF(p.z));
        I index=toI(y*(cols+1)+x+mask(float(plane),gate));
        F half=.0029f+distance*.0093f;
        F test=distance-half/hi(.156f,sat(mu));
        auto visible=[&](int i){
            const float* ptr=blocker.data()+i;
#ifdef __AVX512F__
            F t=_mm512_i32gather_ps(index,ptr,4);
#else
            F t=_mm512_i32gather_ps(ptr,index,4);
#endif
            return sat(.5f+(t-test)/half);
        };
        F l=mix(visible(0),visible(1),u-x),r=mix(visible(cols+1),visible(cols+2),u-x);
        return mix(l,r,v-y);
    }
};
}
