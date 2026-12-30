#pragma once
namespace peri::foliage {
// Opening for an upper hemisphere with constant radiance, normalized
// by the projected area of the sky at a horizontal receiver. Sites
// are on a Cartesian lattice locked to the spinning planet.
template<int N=16,int Step=6> struct CrownVolume {
    static_assert(N%16==0&&N>=16);
    static constexpr int plane=N*N,count=N*plane;
    static constexpr float radius=(N/2-1)*Step;
    using D=::ephemeris::Vector;
    D origin{};
    bool filled=false;
    alignas(64) float weight[count]{};
    static D lattice(D eye){
        return {std::round(eye.x/Step)*Step,std::round(eye.y/Step)*Step,std::round(eye.z/Step)*Step};
    }
    template<class Index> static inline F fetch(const float* column,Index at){
#ifdef __AVX512F__
        return _mm512_i32gather_ps(at,column,4);
#else
        return _mm512_i32gather_ps(column,at,4);
#endif
    }
    inline F closure(V shift,V p)const{
        if(!filled)return 0.f;
        F dist=dot(p,p);
        constexpr float outer=radius-Step;
        if(!any(dist<outer*outer))return 0.f;
        V q=(shift+p)*(1.f/Step)+V(float(N/2));
        F x=lo(float(N-1)-.0001f,hi(0.f,q.x));
        F y=lo(float(N-1)-.0001f,hi(0.f,q.y));
        F z=lo(float(N-1)-.0001f,hi(0.f,q.z));
        F u=frac(x),v=frac(y),w=frac(z);
        I index=addi(toI(x),addi(muli(toI(y),N),muli(toI(z),plane)));
        int first;
        __builtin_memcpy(&first,&index,sizeof(first));
        F eclipse;
        if(all(absF(toF(xori(index,ivec(first))))<.5f)){
            auto one=[&](int layer){
                const float* t=weight+layer*plane+first;
                return mix(mix(F(t[0]),F(t[1]),u),mix(F(t[N]),F(t[N+1]),u),v);
            };
            eclipse=mix(one(0),one(1),w);
        }else{
            auto many=[&](int layer){
                const float* t=weight+layer*plane;
                return mix(mix(fetch(t,index),fetch(t+1,index),u),
                           mix(fetch(t+N,index),fetch(t+N+1,index),u),v);
            };
            eclipse=mix(many(0),many(1),w);
        }
        return eclipse*smooth(outer*outer,.28f*outer*outer,dist);
    }
    template<class Forest> void build(const Forest& trees){
        origin=trees.anchor;
        filled=!trees.list.empty();
        if(!filled)return;
        __builtin_memset(weight,0,sizeof(weight));
        const D local=origin.unit();
        const V normal{F(float(local.x)),F(float(local.y)),F(float(local.z))};
        constexpr int rays=sizeof(F)/4;
        F lane;
        for(int i=0;i<rays;i++)lane.v[i]=float(i-N/2)*Step;
        constexpr float range=Forest::reach,range2=range*range;
        const auto coord=[](int i){return float(i-N/2)*Step;};
        const auto cell=[](float d){return std::clamp(int(d*(1.f/Step)+float(N/2)),0,N-1);};
        for(const auto& branch:trees.list){
            Vec c=branch.center,b=branch.root;
            if(!(branch.radial>1.e-6f&&branch.axial>1.e-6f))continue;
            const int z0=cell(b.z-range),z1=cell(b.z+range);
            const float top=std::sqrt(branch.axial+branch.radial);
            for(int iz=z0;iz<=z1;iz++){
                float z=coord(iz),vz=c.z-z;
                float z2=(b.z-z)*(b.z-z);
                if(z2>=range2)continue;
                float dy=std::sqrt(range2-z2);
                const int y0=cell(b.y-dy),y1=cell(b.y+dy);
                for(int iy=y0;iy<=y1;iy++){
                    float y=coord(iy),vy=c.y-y;
                    float dist2=z2+(b.y-y)*(b.y-y);
                    if(dist2>=range2)continue;
                    float tilt=vy*float(local.y)+vz*float(local.z);
                    float dx=std::sqrt(range2-dist2);
                    if(tilt+float(local.x)*(c.x-b.x)+std::abs(float(local.x))*dx < -top)continue;
                    int x0=cell(b.x-dx)&~(rays-1),x1=cell(b.x+dx);
                    for(int ix=x0;ix<=x1;ix+=rays){
                        F x=F(float(ix*Step))+lane;
                        F along=F(tilt)+normal.x*(c.x-x);
                        F root=sq(b.x-x)+dist2;
                        if(!any((along>-top)&(root<range2)))continue;
                        // Ellipsoidal silhouette area pi*r*sqrt(h² + (r²−h²)cos²).
                        // Limit the angular extent when the receiver is inside
                        // the crown. Fold the horizontal limb over its disc.
                        V delta(c.x-x,vy,vz);
                        F d2=hi(.00001f,dot(delta,delta));
                        F unit=1.f/sqrtF(d2);
                        F mu=sat(absF(dot(delta,V(branch.axis))*unit));
                        F r2=sqrtF(branch.radial*(branch.axial+(branch.radial-branch.axial)*sq(mu)));
                        F area=r2/(d2+r2);
                        F zenith=along*unit;
                        F admitted=sat(.5f+.5f*zenith/sqrtF(hi(1.e-12f,area)));
                        F projected=.5f*(zenith+sqrtF(sq(zenith)+(1.f-sq(zenith))*(.25f*area)));
                        F cover=area*admitted*projected*smooth(range2,46.f*46.f,root);
                        float* dst=weight+iz*plane+iy*N+ix;
                        F total;
                        __builtin_memcpy(&total,dst,sizeof(F));
                        total=total+cover;
                        __builtin_memcpy(dst,&total,sizeof(F));
                    }
                }
            }
        }
        // Independent, overlapping porous crowns. Convert mean optical
        // depth to probability before interpolation at foliage boundaries.
        for(int i=0;i<count;i+=rays){
            F a;
            __builtin_memcpy(&a,weight+i,sizeof(F));
            F b=1.f+a*(.5f+a*(.125f+a*(1.f/48.f+a/384.f)));
            a=1.f-1.f/(b*b);
            __builtin_memcpy(weight+i,&a,sizeof(F));
        }
    }
};
}
