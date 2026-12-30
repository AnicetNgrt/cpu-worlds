#pragma once
#include "habitat-rays.hpp"
#include "habitat-window.hpp"
namespace peri::lift {
// A visible point of a local slab is t*d in [lo,hi], t positive.
// Eliminate t between each pair of coordinates. Every remaining test
// is a homogeneous linear inequality on direction and therefore a
// half-plane in the image. No near clipping or corner division.
struct CabinLens {
    using Tree=yard::paths::Tree;
    using Surface=colonies::Surface;
    using Primitive=colonies::Primitive;
    colonies::Aperture aperture;
    static constexpr int width=16,height=12;
    struct Group {
        const Primitive* item;
        float distance;
        unsigned node;
        Vec local;
    };
    struct Span {unsigned id,first,end;};
    int nx=0,ny=0,base=0;
    Vec eye{};
    struct Node {Vec low,high;};
    std::vector<Group> groups;
    std::vector<Node> nodes;
    std::vector<unsigned> offsets,items;
    static float dot3(Vec v,Vec w){return v.x*w.x+v.y*w.y+v.z*w.z;}
    static Vec scaled(Vec v,float k){return {v.x*k,v.y*k,v.z*k};}
    static Vec sub(Vec a,Vec b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
    void build(int w,int h,double zoom,Vec origin,Vec right,Vec up,Vec forward,
               std::initializer_list<const Tree*> meshes){
        eye=origin;
        aperture=colonies::workerFrame.cover(w,h);
        // Keep cell edges aligned with the full image, allocating
        // only rows and columns actually covered by this worker.
        const int left=aperture.x0/width,top=aperture.y0/height;
        nx=(aperture.x1+width-1)/width-left;
        ny=(aperture.y1+height-1)/height;
        base=top*nx+left;
        offsets.assign(size_t(nx)*(ny-top)+1,0);groups.clear();nodes.clear();
        std::vector<Span> spans;
        spans.reserve(size_t(aperture.y1-aperture.y0)*8);
        const float cx=w*.5f,cy=h*.5f;
        auto bound=[&](const Primitive& b,unsigned node){
            const Vec mid=sub(eye,b.p);
            const Vec p={dot3(mid,b.u),dot3(mid,b.v),dot3(mid,b.w)};
            const float size=std::sqrt(dot3(mid,mid));
            const float eps=.00004f*(1.f+size);
            struct Axis {Vec d;float lo,hi;};
            auto axis=[&](Vec n,float size,float x){
                float bias=1.f+eps/size;
                return Axis{scaled(n,x>0?-1.f:1.f),std::abs(x)-bias,std::abs(x)+bias};
            };
            Axis a[]={axis(b.u,b.size.x,p.x),axis(b.v,b.size.y,p.y),axis(b.w,b.size.z,p.z)};
            float ymin=aperture.y0,ymax=aperture.y1;
            struct Edge {float base,slope;};
            Edge left[9],rightEdge[9];
            int nl=0,nr=0;
            auto clip=[&](Vec n){
                float x=dot3(n,right),y=-dot3(n,up),z=float(zoom)*dot3(n,forward);
                // Include one neighbouring pixel to absorb rounding in
                // normalized directions and in the two scalar divisions.
                z+=std::abs(x)+std::abs(y);
                float c=z+x*((x>0?aperture.x1:aperture.x0)-cx);
                if(c + std::abs(y)*cy<0)return false;
                if(y>0)ymin=std::max(ymin,cy-c/y);
                if(y<0)ymax=std::min(ymax,cy-c/y);
                if(ymin>ymax)return false;
                if(z-std::abs(x)*cx-std::abs(y)*cy<0&&std::abs(x)>std::abs(y)*1.e-5f){
                    const float slope=-y/x;
                    Edge e{cx-z/x,slope};
                    if(x>0)left[nl++]=e;
                    else rightEdge[nr++]=e;
                }
                return true;
            };
            for(const auto& v:a)if(v.lo>0&&!clip(v.d))return;
            // Point each coordinate toward its slab. From inside a
            // slab only its bounds at the other coordinate's first
            // admissible t matter. Outside, both ends can limit t.
            auto pair=[&](Axis u,Axis v){
                if(u.lo<=0)std::swap(u,v);
                if(u.lo<=0)return true;
                if(!clip(sub(scaled(u.d,v.hi),scaled(v.d,u.lo))))return false;
                return clip(sub(scaled(v.d,v.lo>0?u.hi:u.lo),scaled(u.d,v.lo)));
            };
            if(!pair(a[0],a[1])||!pair(a[0],a[2])||!pair(a[1],a[2]))return;
            unsigned id=groups.size();
            int first=int(ymin)/height,last=std::min(ny-1,int(ymax)/height);
            for(int j=first;j<=last;++j){
                float y0=j*height-cy,y1=y0+height;
                float l=aperture.x0,r=aperture.x1-1;
                for(int i=0;i<nl;++i){
                    const auto e=left[i];
                    l=std::max(l,e.base+e.slope*(e.slope>0?y0:y1));
                }
                for(int i=0;i<nr;++i){
                    const auto e=rightEdge[i];
                    r=std::min(r,e.base+e.slope*(e.slope>0?y1:y0));
                }
                if(l>r)continue;
                unsigned x=j*nx+int(l)/width-base,X=j*nx+int(r)/width+1-base;
                ++offsets[x];--offsets[X];spans.push_back({id,x,X});
            }
            if(!spans.empty()&&spans.back().id==id){
                float bound=std::max({a[0].lo*b.size.x,a[1].lo*b.size.y,a[2].lo*b.size.z,
                                     size-std::sqrt(dot3(b.size,b.size))});
                groups.push_back({&b,std::max(0.f,bound-.006f),node,p});
            }
        };
        // A worker normally sees only a narrow slice of the cabin.
        // Use the dual camera axes so the four clipping planes also
        // work for a slightly skewed basis. Include two extra pixels
        // and a world-space roundoff margin outside the worker frame.
        auto cross3=[](Vec a,Vec b){return Vec{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};};
        const Vec X=cross3(up,forward),Y=cross3(forward,right),Z=cross3(right,up);
        const float det=dot3(Z,forward);
        struct Plane { Vec neg,pos; };
        auto plane=[&](Vec axis,float sign,float pad){
            Vec v=sub(scaled(axis,sign*float(zoom)),scaled(Z,-pad));
            const float length=std::sqrt(dot3(v,v));
            v=std::abs(det)>.1f&&length>0?scaled(v,std::copysign(1.f/length,det)):Vec{};
            return Plane{{std::min(v.x,0.f),std::min(v.y,0.f),std::min(v.z,0.f)},
                         {std::max(v.x,0.f),std::max(v.y,0.f),std::max(v.z,0.f)}};
        };
        const Plane planes[]={plane(X,1,cx-aperture.x0+2),plane(X,-1,aperture.x1-cx+2),
                              plane(Y,-1,cy-aperture.y0+2),plane(Y,1,aperture.y1-cy+2)};
        // Preserve the tree's order, including equal-depth material
        // ties. Each survivor retains exactly the original slab test.
        for(auto root:meshes)for(auto src=root;src;src=src->upper){
            if(src->nodes.empty())continue;
            const auto& box=src->nodes.front().range;
            const Vec a=sub(box.low,eye),b=sub(box.high,eye);
            const float margin=.00016f*(1.f+std::sqrt(dot3(a,a)+dot3(b,b)));
            auto outside=[&](Vec lo,Vec hi){
                for(auto& p:planes)if(dot3(lo,p.neg)+dot3(hi,p.pos)<-margin)return true;
                return false;
            };
            for(unsigned i=0;i<src->nodes.size();){
                const auto& leaf=src->nodes[i++];
                const Vec lo=sub(leaf.range.low,eye),hi=sub(leaf.range.high,eye);
                if(outside(lo,hi)){
                    if(!leaf.count)i=leaf.offset;
                    continue;
                }
                if(!leaf.count)continue;
                const unsigned k=nodes.size();
                const size_t count=groups.size();
                for(unsigned j=0;j<leaf.count;++j)bound(src->leaves[leaf.offset+j],k);
                if(groups.size()>count)nodes.push_back({lo,hi});
            }
        }
        unsigned live=0,total=0;
        for(size_t i=0;i<offsets.size();++i){
            live+=offsets[i];offsets[i]=total;total+=live;
        }
        items.resize(total);auto at=offsets;
        for(const auto a:spans)
            for(unsigned x=a.first;x<a.end;++x)items[at[x]++]=a.id;
    }
    bool accepts(int x,int y)const{
        constexpr int lanes=sizeof(F)/sizeof(float);
        return x>=aperture.x0&&x+lanes<=aperture.x1&&y>=aperture.y0&&y<aperture.y1&&
               x%width<=width-lanes;
    }
    template<bool railway=false>
    __attribute__((noinline)) void primary(int x,int y,Surface& hit,V d)const{
        const int k=(y/height)*nx+x/width-base;
        auto inv=[](F a){return 1/signCopy(hi(absF(a),1.e-16f),a);};
        const V scale(inv(d.x),inv(d.y),inv(d.z));
        unsigned prior=~0u;
        F near=0,far=0;
        for(unsigned i=offsets[k];i<offsets[k+1];++i){
            const auto& g=groups[items[i]];
            if(!any(hit.t>g.distance))continue;
            // A leaf and its siblings share both endpoints. Compare
            // against the current closest depth for every primitive.
            if(g.node!=prior){
                prior=g.node;
                const auto& node=nodes[prior];
                const V a=V(node.low)*scale,b=V(node.high)*scale;
                near=hi(lo(a.x,b.x),hi(lo(a.y,b.y),lo(a.z,b.z)));
                far=lo(hi(a.x,b.x),lo(hi(a.y,b.y),hi(a.z,b.z)));
            }
            if(!any(lo(far,hit.t)>hi(near,.00072f)))continue;
            // The eye is fixed in the cabin for the entire shutter.
            // Reuse the same three slab coordinates used by projection.
            Surface::query<true,!railway,railway,false,false,true>(*g.item,d,V(g.local),hit.t,&hit);
        }
    }
};
}
