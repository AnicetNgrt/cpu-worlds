#pragma once
#include "habitat-pages.hpp"
namespace peri::metropolis::paging {
// One conservative list of reachable terminal nodes per image cell.
// A terminal node enters the normal packet code as a unit. In particular
// each deferred shoot retains the ordering and scope of its enclosing leaf.
struct PageProjection {
    using Aperture=colonies::Aperture;
    struct Group {Vec lo,hi;const Primitive* item;unsigned count,at;};
    struct Span {unsigned id,first,end;};
    const Page* source=nullptr;
    Aperture frame;
    Vec eye{};
    bool rotated=false;
    static constexpr int cw=16,ch=16;
    int nx=0,base=0;
    std::vector<Group> groups;
    std::vector<Vec> local;
    std::vector<unsigned> items,offsets;
    static Vec sub(Vec a,Vec b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
    static Vec mul(Vec a,float s){return {a.x*s,a.y*s,a.z*s};}
    static Vec cross3(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
    static float dot3(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
    struct Axis {
        Vec neg,pos;
        explicit Axis(Vec v):neg{std::min(v.x,0.f),std::min(v.y,0.f),std::min(v.z,0.f)},
                             pos{std::max(v.x,0.f),std::max(v.y,0.f),std::max(v.z,0.f)}{}
        float high(Vec lo,Vec hi)const{return dot3(lo,neg)+dot3(hi,pos);}
    };
    void build(int w,int h,double zoom,Vec origin,Vec right,Vec up,Vec forward,
               const Page& page,Aperture requested=colonies::workerFrame){
        groups.clear();local.clear();items.clear();
        source=&page;
        eye=origin;
        frame=requested.cover(w,h);
        int start=frame.x0/cw,top=frame.y0/ch;
        nx=(frame.x1+cw-1)/cw-start;
        base=top*nx+start;
        offsets.assign(size_t(nx)*((frame.y1+ch-1)/ch-top)+1,0);
        const auto& mesh=page.mesh;
        const auto& a=page.alignment;
        rotated=!a.nodes.empty()&&std::max(std::abs(eye.x),std::abs(eye.z))<=4096.f;
        auto turn=[&](Vec p){return rotated?Vec{p.x*a.c-p.z*a.s,p.y,p.x*a.s+p.z*a.c}:p;};
        if(mesh.nodes.empty())return;
        auto box=[&](unsigned i){
            const auto& r=mesh.nodes[i].range;
            return rotated?a.nodes[i].box(r):r;
        };
        Vec ray=turn(eye);
        auto root=box(0);
        Vec l=sub(root.low,ray),r=sub(root.high,ray);
        float margin=.00016f*(1.f+std::sqrt(dot3(l,l)+dot3(r,r)));
        Vec R=turn(right),U=turn(up),front=turn(forward);
        float determinant=dot3(R,cross3(U,front));
        float sign=std::abs(determinant)>.1f?std::copysign(1.f,determinant):0;
        // The signed dual axes keep the image coordinates valid after
        // the optional building rotation, including small basis skew.
        Vec x=mul(cross3(U,front),sign),y=mul(cross3(R,front),sign),z=mul(cross3(R,U),sign);
        auto plane=[&](Vec v,float edge,float pad){
            Vec n=sub(mul(v,edge*float(zoom)),mul(z,-pad));
            float length=std::sqrt(dot3(n,n));
            return Axis(length>0?mul(n,1.f/length):Vec{});
        };
        const float cx=w*.5f,cy=h*.5f;
        const Axis planes[]={plane(x,1,cx-frame.x0+2),plane(x,-1,frame.x1-cx+2),
                             plane(y,1,cy-frame.y0+2),plane(y,-1,frame.y1-cy+2)};
        const Axis X(x),Y(y),Z(z);
        auto outside=[&](Vec lo,Vec hi){
            for(const auto& plane:planes)if(plane.high(lo,hi)<-margin)return true;
            return false;
        };
        std::vector<Span> spans;
        for(unsigned j=0;j<mesh.nodes.size();){
            const auto& node=mesh.nodes[j];
            auto range=box(j++);
            const Vec lo=sub(range.low,ray),hi=sub(range.high,ray);
            if(outside(lo,hi)){
                if(!node.count)j=node.offset;
                continue;
            }
            if(!node.count)continue;
            int x0=frame.x0,x1=frame.x1-1,y0=frame.y0,y1=frame.y1-1;
            // A box straddling the eye plane covers the worker. Otherwise
            // use the conservative interval of each numerator over depth.
            const float near=Z.high(hi,lo)-margin,far=Z.high(lo,hi)+margin;
            if(near>0.f){
                auto limit=[&](const Axis& v,float mid,int& first,int& last){
                    float l=v.high(hi,lo)-margin,r=v.high(lo,hi)+margin;
                    float a=mid-2.f+float(zoom)*l/(l>0?far:near);
                    float b=mid+2.f+float(zoom)*r/(r>0?near:far);
                    if(a>last||b<first)return false;
                    first=int(std::max(float(first),a));last=int(std::min(float(last),b));
                    return true;
                };
                if(!limit(X,cx,x0,x1)||!limit(Y,cy,y0,y1))continue;
            }
            const unsigned id=groups.size();
            const auto* items=mesh.leaves.data()+node.offset;
            groups.push_back({lo,hi,items,node.count,unsigned(local.size())});
            for(unsigned k=0;k<node.count;++k){
                const auto& b=items[k];Vec p=sub(eye,b.p);
                local.push_back({dot3(p,b.u),dot3(p,b.v),dot3(p,b.w)});
            }
            for(int y=y0/ch;y<=y1/ch;++y){
                unsigned first=y*nx+x0/cw-base,end=y*nx+x1/cw-base+1;
                ++offsets[first];--offsets[end];spans.push_back({id,first,end});
            }
        }
        unsigned live=0,total=0;
        for(auto& o:offsets){live+=o;o=total;total+=live;}
        items.resize(total);auto next=offsets;
        for(auto& s:spans)
            for(unsigned i=s.first;i<s.end;++i)items[next[i]++]=s.id;
    }
    bool accepts(int x,int y)const{
        constexpr int lanes=sizeof(F)/sizeof(float);
        return x>=frame.x0&&x+lanes<=frame.x1&&y>=frame.y0&&y<frame.y1&&x%cw<=cw-lanes;
    }
    __attribute__((noinline)) void primary(int x,int y,Surface& hit,V d,V scale,colonies::LeafPass& shoots)const{
        int cell=y/ch*nx+x/cw-base;
        unsigned i=offsets[cell],end=offsets[cell+1];
        if(i==end)return;
        if(rotated){
            auto inv=[](F a){return 1/signCopy(hi(absF(a),1.e-16f),a);};
            V dir=source->alignment.turn(d);
            scale=V(inv(dir.x),scale.y,inv(dir.z));
        }
        // An admitted leaf was reachable through every ancestor at an
        // equal or larger depth limit. Preserve each child in tree order.
        for(;i<end;++i){
            const auto& g=groups[items[i]];
            const V a=V(g.lo)*scale,b=V(g.hi)*scale;
            F near=hi(lo(a.x,b.x),hi(lo(a.y,b.y),lo(a.z,b.z)));
            F far=lo(hi(a.x,b.x),lo(hi(a.y,b.y),hi(a.z,b.z)));
            if(!any(lo(far,hit.t)>hi(near,.00072f)))continue;
            for(unsigned k=0;k<g.count;++k){
                const auto& shape=g.item[k];
                if(shape.type>1&&colonies::nursery::leaves(shape.origin))shoots.keep(shape);
                else Surface::query<true,false,true,false,false,true,true>(shape,d,V(local[g.at+k]),hit.t,&hit);
            }
        }
    }
};
}
