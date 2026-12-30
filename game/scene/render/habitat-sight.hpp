#pragma once
#include "habitat-window.hpp"
#include "habitat-geometry.hpp"
#include <immintrin.h>
#include <cstdlib>
#include <cstdint>

namespace peri::colonies::sight {
// The camera may be working on a slice, a rectangle, or its entire view.
// Only *primary* rays pass through this index. The world-space mesh stays
// complete for rays scattered into a different part of a building.
inline bool enabled(){
    static const bool result=[](){
        const auto* v="1";
        return !v||v[0]!='0'||v[1];
    }();
    return result;
}
struct Box {
    Pt mid,half;
    double radius;
    static Box of(const Form& s){
        auto h=s.half;
        auto half=[&](double x,double y,double z){
            return std::abs(x*h.x)+std::abs(y*h.y)+std::abs(z*h.z);
        };
        return {s.mid,{half(s.u.x,s.v.x,s.w.x),half(s.u.y,s.v.y,s.w.y),half(s.u.z,s.v.z,s.w.z)},h.size()};
    }
};
inline constexpr unsigned lanes=sizeof(F)/sizeof(float);
struct alignas(sizeof(F)) Bundle {
    float x[lanes],y[lanes],z[lanes],a[lanes],b[lanes],c[lanes],radius[lanes];
    void set(unsigned i,const Box& box){
        x[i]=float(box.mid.x);y[i]=float(box.mid.y);z[i]=float(box.mid.z);
        a[i]=float(box.half.x);b[i]=float(box.half.y);c[i]=float(box.half.z);
        radius[i]=float(box.radius);
    }
    Box merged(unsigned n)const{
        Pt lo{1.e60,1.e60,1.e60},hi=lo*(-1.);
        double maxRadius=0.;
        for(unsigned j=0;j<n;++j){
            Pt m{x[j],y[j],z[j]},h{a[j],b[j],c[j]};
            Pt l=m-h,r=m+h;
            lo={std::min(lo.x,l.x),std::min(lo.y,l.y),std::min(lo.z,l.z)};
            hi={std::max(hi.x,r.x),std::max(hi.y,r.y),std::max(hi.z,r.z)};
            maxRadius=std::max(maxRadius,double(radius[j]));
        }
        return {(hi+lo)*.5,(hi-lo)*.5,maxRadius};
    }
};
struct Field {
    struct Axis {
        Vec dir,extent;
        explicit Axis(Pt p):dir(p.f()),extent{float(std::abs(p.x)),float(std::abs(p.y)),float(std::abs(p.z))}{}
    };
    float guard,gain,left,right,top,bottom;
    Vec eye;
    Axis x,y,z;
    // District::project inflates by one pixel, then truncates to integers.
    // Two pixels cover truncation at either edge. The metre guard covers
    // conversion and the roundoff of all enclosing boxes. None of these
    // computations determine a hit or a pixel value.
    Field(Pt origin,Pt r,Pt u,Pt f,int w,int h,double zoom,Aperture clip,double tolerance):
        guard(float(tolerance+origin.size()*.000004)),gain(float(zoom/.237)),
        left(float((.5*w+2.-clip.x0)/zoom)),right(float((clip.x1+2.-.5*w)/zoom)),
        top(float((.5*h+2.-clip.y0)/zoom)),bottom(float((clip.y1+2.-.5*h)/zoom)),
        eye(origin.f()),x(r),y(u),z(f){}
    unsigned mask(const Bundle& q)const{
        using W=F;
        auto v=[](float x){return F(x);};
        auto fma=[](F a,F b,F c){return F(_mm512_fmadd_ps(a.v,b.v,c.v));};
        auto proj=[&](Vec ax,W a,W b,W c){
            return fma(a,v(ax.x),fma(b,v(ax.y),c*v(ax.z)));
        };
        W a=W(_mm512_load_ps(q.x))-v(eye.x),b=W(_mm512_load_ps(q.y))-v(eye.y),c=W(_mm512_load_ps(q.z))-v(eye.z);
        W A=W(_mm512_load_ps(q.a)),B=W(_mm512_load_ps(q.b)),C=W(_mm512_load_ps(q.c));
        W depth=proj(z.dir,a,b,c),dz=proj(z.extent,A,B,C)+v(guard);
        W near=depth-dz,far=depth+dz;
        // Project independent x, y and z support intervals, exactly as
        // the scalar path does. A plane/box test alone would be tighter
        // and could clip the support of an oblique, thin projected form.
        W spanX=proj(x.extent,A,B,C)+v(guard),ox=proj(x.dir,a,b,c);
        W spanY=proj(y.extent,A,B,C)+v(guard),oy=proj(y.dir,a,b,c);
        auto good=(far>.018f)&(W(_mm512_load_ps(q.radius))*v(gain)>near);
        auto clip=[&](float slope,W side){
            good=good&(fma(slope>=0?far:near,v(slope),side)>0.f);
        };
        clip(left,spanX+ox);clip(right,spanX-ox);
        clip(top,spanY-oy);clip(bottom,spanY+oy);
#ifdef __AVX512F__
        return good;
#else
        return unsigned(_mm512_movemask_ps(good.v));
#endif
    }
};
// One SIMD vector per branch. In-order traversal preserves source order,
// including coincident geometry and equal-distance material ties.
struct Index {
    std::array<std::vector<Bundle>,11> levels;
    unsigned count=0,height=0;
    double guard=.01;
    template<class Make> void build(unsigned n,Make make){
        count=n;height=0;
        double scale=1.;
        unsigned last=n;
        for(;n;){
            auto& row=levels[height];
            row.resize((n+lanes-1)/lanes);
            for(unsigned i=0;i<n;++i){
                auto q=height?levels[height-1][i].merged(std::min(lanes,last-i*lanes)):make(i);
                row[i/lanes].set(i%lanes,q);
                if(!height)scale=std::max(scale,q.mid.size()+q.half.size());
            }
            if(n<=lanes)break;
            last=n;n=unsigned(row.size());++height;
        }
        guard=.005+scale*.000008;
    }
    void build(const std::vector<Form>& source){
        if(enabled())build(unsigned(source.size()),[&](unsigned i){return Box::of(source[i]);});
    }
    template<class Clip,class Emit> void visit(const Clip& field,Emit& emit,unsigned tier,unsigned group)const{
        auto mask=field.mask(levels[tier][group]);
        while(mask){
            auto n=group*lanes+unsigned(__builtin_ctz(mask));
            mask&=mask-1;
            if(tier){
                if(n>=levels[tier-1].size())break;
                visit(field,emit,tier-1,n);
            }else{
                if(n>=count)break;
                emit(n);
            }
        }
    }
    template<class Clip,class Emit> void query(const Clip& field,Emit emit)const{
        if(count)visit(field,emit,height,0);
    }
};
}
