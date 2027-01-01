#pragma once
#include "simd.hpp"
#include "octahedron.hpp"
#include <memory>

namespace peri::footprint {

// Immutable radiance on the sphere. The packed vertices encode square-root
// RGB. Integrate their *power* over the sphere before any companding. The
// native map remains the only source, also for the other sky consumers.
template<int N> class DirectionalPower {
    static_assert(N>=2&&N<=8192);
    using Tree=Parents<N>;
    struct RGB {
        float r,g,b;
        RGB operator+(RGB q)const{return {r+q.r,g+q.g,b+q.b};}
        RGB operator*(float s)const{return {r*s,g*s,b*s};}
    };
    using Cell=Integral<RGB,float>;
    static_assert(sizeof(Cell)==4*sizeof(float));
    const int* const data;
    std::unique_ptr<Cell[]> parents{new Cell[Tree::count]};
    V fine(F u,F v)const{
        F x=u*(N-1),y=v*(N-1);
        I ix=toI(lo(x,N-2)),iy=toI(lo(y,N-2));
        F tx=x-toF(ix),ty=y-toF(iy);
        I index=addi(ix,muli(iy,N));
        auto get=[&](int off){return _mm512_i32gather_epi32(index,data+off,4);};
        I a=get(0),b=get(1),c=get(N),d=get(N+1);
        auto ch=[&](int shift){
            auto un=[&](I word){return sq(toF(_mm512_and_si512(shr(word,shift),ivec(255))));};
            return mix(mix(un(a),un(b),tx),mix(un(c),un(d),tx),ty);
        };
        return V(ch(0),ch(8),ch(16));
    }
    V coarse(int level,F u,F v)const{
        const int n=N>>level;
        const Cell* p=parents.get()+Tree::offset(level);
        if(n==1){
            auto c=p->value();
            return V(c.r,c.g,c.b);
        }
        // Parent centres lie half way between their outer children.
        // At the last half cell the other neighbour is on the other
        // side of the folded seam. The two sides share the seam vertex.
        const float h=float(1<<level);
        auto centre=[=](F q){
            F x=(q*(N-1)+.5f)*(1.f/h)-.5f;
            return x+(lo(x,0.f)+hi(x-(n-1),0.f))*(1.f/(h-1));
        };
        F x=centre(u),y=centre(v);
        F l=floorF(x),b=floorF(y),tx=x-l,ty=y-b;
        auto at=[=](F a,F b){
            // Mirroring about the fold in either axis also reverses
            // the other coordinate. At a corner both reflections apply.
            I cx=toI(lo(hi(a,0),n-1)),cy=toI(lo(hi(b,0),n-1));
            Mask crossX=(a<0)|(a>n-1),crossY=(b<0)|(b>n-1);
            I ix=_mm512_mask_blend_epi32(crossY,cx,_mm512_sub_epi32(ivec(n-1),cx));
            I iy=_mm512_mask_blend_epi32(crossX,cy,_mm512_sub_epi32(ivec(n-1),cy));
            return muli(addi(ix,muli(iy,n)),4);
        };
        I a=at(l,b),c=at(l,b+1),d=at(l+1,b+1),e=at(l+1,b);
        auto channel=[&](const float* base){
            auto get=[&](I index){return F(_mm512_i32gather_ps(index,base,4));};
            return mix(mix(get(a),get(e),tx),mix(get(c),get(d),tx),ty);
        };
        F inv=1.f/channel(&p->area);
        return V(channel(&p->total.r),channel(&p->total.g),channel(&p->total.b))*inv;
    }
public:
    explicit DirectionalPower(const int (&map)[N*N]):data(map){
        Octahedron<N>::collect(parents.get(),[&](int x,int y){
            const auto value=uint32_t(data[x+y*N]);
            auto light=[=](int shift){float s=float((value>>shift)&255);return s*s;};
            return RGB{light(0),light(8),light(16)};
        });
    }
    // u,v in [-1,1]. For unit d the solid-angle Jacobian of the chart
    // is |d|_1 cubed. Match the second moment between successive cells,
    // whose areas and per-axis variances both quadruple at each step.
    V read(F u,F v,F l1,F solidAngle)const{
        u=sat(.5f+.5f*u);v=sat(.5f+.5f*v);
        F ratio=solidAngle*sq(.5f*(N-1))/cube(l1);
        V result=fine(u,v);
        for(int k=1;k<=Tree::levels&&any(ratio>1.f);k++){
            const V q=coarse(k,u,v);
            result=sel(~(ratio<4.f),q,mix(result,q,sat((ratio-1.f)*(1.f/3))));
            ratio=ratio*.25f;
        }
        return result*(1.f/(255.f*255.f));
    }
};
}
