#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#ifdef __AVX2__
#include <immintrin.h>
#endif

namespace civ::extent {
// A perspective rectangle enclosing both the structure tree and the
// current forms. The eye is the apex. A packet can miss this place
// without rotating or intersecting its rays one at a time.
struct Bounds {
    double lo[3]{},hi[3]{};
    bool any=false,bad=false;
    template<class P> void add(P x,P y){
        const double a[3]={x.x,x.y,x.z},b[3]={y.x,y.y,y.z};
        for(int i=0;i<3;++i){
            if(!(a[i]<=b[i]&&a[i]>=-1e9&&b[i]<=1e9))bad=true;
            lo[i]=any?std::min(lo[i],a[i]):a[i];
            hi[i]=any?std::max(hi[i],b[i]):b[i];
        }
        any=true;
    }
};
struct Cone {
    struct Side {float x,y,z;};
    Side inward[4]{};
    float margin=0;
    template<class P,class Rotate> void set(const Bounds& box,P eye,double scale,Rotate outside){
        margin=0;
        if(!box.any||box.bad||!(scale>1&&scale<1e10))return;
        const double origin[3]={eye.x,eye.y,eye.z};
        double a[3],b[3],near=0;
        int k=-1;
        for(int i=0;i<3;++i){
            if(!(std::abs(origin[i])<=1.e9))return;
            const double pad=.01+2.e-6*(1+std::max(std::abs(box.lo[i]),std::abs(box.hi[i])));
            a[i]=box.lo[i]-origin[i]-pad;
            b[i]=box.hi[i]-origin[i]+pad;
            const double gap=std::max(a[i],-b[i]);
            if(gap>near){near=gap;k=i;}
        }
        if(k<0)return;
        // Project on the plane normal to the axis that separates the
        // box most from the eye. Both ends of every edge are in front.
        const double sign=a[k]>0?1.:-1.,far=std::max(b[k],-a[k]);
        for(int i=0;i<4;++i){
            const int j=(k+1+i/2)%3;
            const double edge=i%2?b[j]:-a[j];
            double n[3]{};
            n[j]=i%2?-1.:1.;
            n[k]=sign*std::max(edge/near,edge/far);
            const P d=outside(P{n[0],n[1],n[2]});
            const double len=d.size();
            if(!(len>1e-8&&len<1e12))return;
            inward[i]={float(d.x/len),float(d.y/len),float(d.z/len)};
        }
        // Keep a fringe for pixel-centre form queries and rounded axes.
        margin=float(2./scale+.00002);
    }
    template<class Rays> bool misses(const Rays& r,int lanes)const{
        if(margin==0)return false;
        int i=0;
#ifdef __AVX2__
        for(;i+8<=lanes;i+=8){
            const auto x=_mm256_loadu_ps(r.d[0]+i);
            const auto y=_mm256_loadu_ps(r.d[1]+i);
            const auto z=_mm256_loadu_ps(r.d[2]+i);
            const auto sign=_mm256_set1_ps(-0.f);
            const auto span=_mm256_andnot_ps(sign,x)+_mm256_andnot_ps(sign,y)+_mm256_andnot_ps(sign,z);
            const auto limit=_mm256_set1_ps(-margin)*span;
            bool outside=false;
            for(auto s:inward){
                const auto t=x*_mm256_set1_ps(s.x)+y*_mm256_set1_ps(s.y)+z*_mm256_set1_ps(s.z);
                if(_mm256_movemask_ps(_mm256_cmp_ps(t,limit,_CMP_LT_OQ))==255){outside=true;break;}
            }
            if(!outside)return false;
        }
#endif
        for(;i<lanes;++i){
            const float x=r.d[0][i],y=r.d[1][i],z=r.d[2][i];
            const float limit=-margin*(std::abs(x)+std::abs(y)+std::abs(z));
            bool outside=false;
            for(auto s:inward)if(x*s.x+y*s.y+z*s.z<limit){outside=true;break;}
            if(!outside)return false;
        }
        return true;
    }
};
template<class View> void prepare(Cone& cone,const View& v,int clear,int core){
    cone.margin=0;
    if(v.probe||v.test||!v.at.hollows.empty()||v.at.root<0)return;
    const auto& parts=v.at.kit.lib.f.part;
    Bounds box;
    const auto include=[&](int i){
        if(i<0)return;
        if(std::size_t(i)>=parts.size()){box.bad=true;return;}
        const auto& p=parts[i];
        // The build unions every solid and transformed instance into
        // this box before packing the tree, including eight-way layouts.
        box.add(p.box.lo,p.box.hi);
    };
    include(v.at.root);
    include(clear);
    const auto& forms=*v.forms;
    if(core<0||std::size_t(core)>forms.all.size())return;
    if(!forms.node.empty())box.add(forms.node[0].lo,forms.node[0].hi);
    else if(core>0)return;
    for(std::size_t i=core;i<forms.all.size();++i){
        const auto b=forms.around(forms.all[i]);
        box.add(b.lo,b.hi);
    }
    cone.set(box,v.eye,v.scale,[&](auto n){return v.at.outside(n);});
}
}
