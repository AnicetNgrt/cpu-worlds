#pragma once
#include "simd.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace peri::footprint {

// Partition a population between individual intersections and an integrated
// optical field. The unit of measure is projected area before a primitive is
// duplicated in the acceleration structure. If a member of radius r resolves
// by smoothstep(t,2t,r), this gives the exact remaining share of the same
// members at any positive detector radius t. No assumed size distribution.
//
// Between two successive events (r/2 or r), the sum is cubic in 1/t.
// Express it about the left endpoint k in (t-k)/t for good conditioning.
// The directory is just an index. It does not sample the polynomial.
class ProjectedArea {
    static constexpr int bins=4096;
    struct Part {
        double mass[4]={};
        void take(double r,double w) {
            for(double& m:mass){m+=w;w*=r;}
        }
    };
    struct Atom {float r;double area;};
    std::vector<float> knot,coeff;
    std::vector<int> start;
    float first=0,scale=0;
public:
    float maximum=0;
    template<class Emit> void rebuild(Emit emit){
        std::vector<Atom> atoms;
        double total=0;
        emit([&](float radius,double area){
            if(radius>0 && area>0 && std::isfinite(radius) && std::isfinite(area)){
                atoms.push_back({radius,area});
                total+=area;
            }
        });
        knot.clear();coeff.clear();start.clear();
        maximum=0;
        if(atoms.empty())return;
        std::sort(atoms.begin(),atoms.end(),[](Atom l,Atom r){return l.r<r.r;});
        maximum=atoms.back().r;
        first=.5f*atoms.front().r;
        scale=bins/maximum;
        Part left,right;
        size_t a=0,b=0;
        knot.push_back(0);
        coeff.assign(4,0);
        while(a<atoms.size()){
            const float k=b==atoms.size()?atoms[a].r:std::min(atoms[a].r,.5f*atoms[b].r);
            while(b<atoms.size()&&atoms[b].r<=2.*k){
                right.take(atoms[b].r,atoms[b].area);++b;
            }
            while(a<atoms.size()&&atoms[a].r<=k){
                left.take(atoms[a].r,atoms[a].area);++a;
            }
            knot.push_back(k);
            if(a==atoms.size()){
                coeff.insert(coeff.end(),{1,0,0,0});
                break;
            }
            double m[4];
            double d=total;
            for(int i=0;i<4;i++){m[i]=(right.mass[i]-left.mass[i])/d;d*=k;}
            coeff.push_back(float(left.mass[0]/total-4*m[0]+12*m[1]-9*m[2]+2*m[3]));
            coeff.push_back(float(-12*m[1]+18*m[2]-6*m[3]));
            coeff.push_back(float(-9*m[2]+6*m[3]));
            coeff.push_back(float(-2*m[3]));
        }
        // Directory entries are formed with the same float multiply as the
        // lookup, even for an event exactly on the edge of a bucket.
        size_t j=0;
        for(int i=0;i<=bins+1;i++){
            while(j+1<knot.size()&&knot[j+1]*scale<float(i))++j;
            start.push_back(int(j));
        }
    }
    void build(const std::vector<float>& radii){
        rebuild([&](auto add){for(float r:radii)add(r,double(r)*r);});
    }
    F unresolved(F x)const{
        if(!maximum)return F(1.f);
        if(!any(x>first))return F(0.f);
        if(!any(x<maximum))return F(1.f);
        const F t=hi(0.f,lo(x,maximum));
        const I s=toI(lo(t*scale,F(bins)));
        I l=_mm512_i32gather_epi32(s,start.data(),4);
        I r=_mm512_i32gather_epi32(s,start.data()+1,4);
        while(_mm512_cmpgt_epi32_mask(r,l)){
            const I m=shr(addi(addi(l,r),ivec(1)),1);
            const F k=_mm512_i32gather_ps(m,knot.data(),4);
            const Mask above=k>t;
            l=_mm512_mask_mov_epi32(m,above,l);
            r=_mm512_mask_sub_epi32(r,above,m,ivec(1));
        }
        const F k=_mm512_i32gather_ps(l,knot.data(),4);
        const F u=(t-k)/hi(first,t);
        auto term=[&](int i)->F{return _mm512_i32gather_ps(muli(l,4),coeff.data()+i,4);};
        return sat(term(0)+u*(term(1)+u*(term(2)+u*term(3))));
    }
};
}
