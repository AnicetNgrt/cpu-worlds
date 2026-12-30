#pragma once
#include "habitat-rays.hpp"
#include <atomic>
#include <memory>

namespace peri::yard {
// A plane reflects a camera into a virtual eye. Every specular query
// through the pane belongs to a cone from this eye, up to the small
// normal bias at the receiver. Bins hold ordered original primitives,
// never reflected pixels. Test the cone again for every packet so a
// bevel, a different pane or a rough reflection keeps the full tree.
struct Silver {
    using Tree=paths::Tree;
    static constexpr int cols=48,rows=32,limit=20;
    static constexpr float step=16.f,spill=.41f;
    struct Cell {
        unsigned count=0;
        const Primitive* refs[limit];
        void add(const Primitive& p){
            if(count<limit)refs[count++]=&p;
            else count=limit+1;
        }
    };
    const Tree* tree=nullptr;
    const std::vector<Form>* parts=nullptr;
    Pt normal{},right{},up{},forward{},eye{};
    double depth=0.;
    std::atomic<int> ready{0};
    std::unique_ptr<Cell[]> cells;
    int left=0,rightEdge=cols-1,bottom=0,top=rows-1;
    void crop(double u0,double u1,double v0,double v1){
        const auto clamp=[](double t,int count){
            return int(std::clamp(std::floor(t*step+.5*count),0.,count-1.));
        };
        left=clamp(u0,cols);rightEdge=clamp(u1,cols);
        bottom=clamp(v0,rows);top=clamp(v1,rows);
    }

    static double support(const Form& s,Pt n){
        return std::abs(n.dp(s.u))*s.half.x+std::abs(n.dp(s.v))*s.half.y+std::abs(n.dp(s.w))*s.half.z;
    }
    void insert(const Form& q,const Primitive& p){
        // The per-lane check permits at most 12 mm between the line
        // and virtual eye. It also enforces a positive departure bias.
        // Keep the tested support in double and bound float projection.
        const auto center=q.mid-eye;
        const double precision=4.8e-6*(center.size()+q.half.size());
        const double pad=.041+precision;
        const double end=normal.dp(q.mid)+depth+support(q,normal);
        if(end+pad<0.||(q.type==0&&end+precision<.00048))return;
        const double z=forward.dp(center),dz=support(q,forward)+pad;
        const double a=z-dz,b=z+dz;
        if(b<=0.)return;
        auto interval=[&](Pt axis,int count,int& first,int& last){
            const double x=axis.dp(center),w=support(q,axis)+pad;
            const double lo=x-w,hi=x+w;
            const double left=lo>=0.?lo/b:a<=0.?-1.e20:lo/a;
            const double right=hi<=0.?hi/b:a<=0.?1.e20:hi/a;
            const double l=left*step+.5*count-spill-.001;
            const double r=right*step+.5*count+spill+.001;
            if(r<0.||l>=count)return false;
            first=int(std::max(0.,l));last=int(std::min(count-1.,r));
            return true;
        };
        int x0,x1,y0,y1;
        if(!interval(right,cols,x0,x1)||!interval(up,rows,y0,y1))return;
        x0=std::max(left,x0);x1=std::min(rightEdge,x1);
        y0=std::max(bottom,y0);y1=std::min(top,y1);
        for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)cells[y*cols+x].add(p);
    }
    struct Plane {
        Pt n;
        double d;
        bool outside(const paths::Range& b,double pad)const{
            return d+n.x*(n.x<0.?b.low.x:b.high.x)+n.y*(n.y<0.?b.low.y:b.high.y)+
                     n.z*(n.z<0.?b.low.z:b.high.z)<-pad;
        }
    };
    // Both actor subtrees have finished by the first reflected ray.
    // Other workers can use the normal path during this short build.
    __attribute__((noinline)) bool build(){
        int expected=0;
        if(!ready.compare_exchange_strong(expected,1))return false;
        cells=std::make_unique<Cell[]>(cols*rows);
        const auto plane=[&](Pt axis){
            auto n=axis.unit();return Plane{n,-n.dp(eye)};
        };
        // Clip the tree to the worker's reflected cone before looking
        // at individual fittings. The crop is only an acceleration.
        // A ray starting in another cell always uses normal traversal.
        const Plane clip[]={{normal,depth},
            plane(right-forward*((left-.5*cols-spill-.002)/step)),
            plane(forward*((rightEdge+1-.5*cols+spill+.002)/step)-right),
            plane(up-forward*((bottom-.5*rows-spill-.002)/step)),
            plane(forward*((top+1-.5*rows+spill+.002)/step)-up)};
        for(const auto* branch=tree;branch;branch=branch->upper){
            if(branch->original.size()!=branch->leaves.size())return false;
            for(size_t i=0;i<branch->nodes.size();){
                const auto& node=branch->nodes[i];
                if(!node.count){
                    const auto& box=node.range;
                    const double reach=std::max({std::abs(box.low.x),std::abs(box.low.y),std::abs(box.low.z),
                        std::abs(box.high.x),std::abs(box.high.y),std::abs(box.high.z)});
                    const double pad=.07+2.2e-5*reach;
                    bool outside=false;
                    for(auto& face:clip)if(face.outside(box,pad)){outside=true;break;}
                    i=outside?node.offset:i+1;
                    continue;
                }
                for(unsigned j=node.offset;j<node.offset+node.count;j++)
                    insert((*parts)[branch->original[j]],branch->leaves[j]);
                ++i;
            }
        }
        ready.store(2,std::memory_order_release);
        return true;
    }
    __attribute__((noinline)) bool trace(Surface& ray,V p,V d){
        const V k(normal.f()),q=p-V(eye.f());
        const F dn=dot(k,d),foot=dot(k,p)+float(depth);
        const F z=dot(d,V(forward.f()));
        const F radius=dot(d,d);
        const auto live=ray.t>0;
        if(!any(live))return true;
        if(any(live&((dn<.0001f)|(foot<.00108f)|(foot>.02f)|(z<.35f)|(dot(q,d)<0))))return false;
        V e=cross(q,d);
        if(any(live&(dot(e,e)>.000144f*radius)))return false;
        const F inv=step/hi(.35f,z);
        const F x=dot(d,V(right.f()))*inv+.5f*cols,y=dot(d,V(up.f()))*inv+.5f*rows;
        int j=0;
        constexpr int lanes=sizeof(F)/4;
        while(j<lanes&&!(ray.t.v[j]>0))++j;
        if(j>=lanes||!(std::abs(x.v[j])<cols+1&&std::abs(y.v[j])<rows+1))return false;
        const int col=int(x.v[j]),row=int(y.v[j]);
        if(col<left||col>rightEdge||row<bottom||row>top)return false;
        auto out=(absF(x-(col+.5f))>.5f+spill)|(absF(y-(row+.5f))>.5f+spill);
        if(any(live&out))return false;
        const int status=ready.load(std::memory_order_acquire);
        if(status!=2&&(status!=0||!build()))return false;
        const auto& cell=cells[row*cols+col];
        if(cell.count>limit)return false;
        for(unsigned i=0;i<cell.count;i++)ray.sample<true,true>(*cell.refs[i],d,p);
        return true;
    }
    void enable(Tree& actors,const std::vector<Form>& source,Pt f,Pt r,Pt u){
        static const bool allowed=[](){
            auto arg="1";
            return !arg||arg[0]=='1';
        }();
        if(!allowed||actors.original.empty())return;
        double score=.046;
        for(const auto& part:source){
            if(part.type>3)return;
            if(part.type!=0)continue;
            const int kind=part.skin&63;
            if(kind!=panorama&&kind!=greenhouse&&kind!=stateroom&&kind!=windshield&&kind!=cabin&&kind!=solar)continue;
            const double d=part.w.dp(part.mid);
            const double h=std::abs(d)-part.half.z;
            if(h<.2||h>220.)continue;
            const auto n=part.w*(d<0.?1.:-1.);
            const auto p=part.mid+n*part.half.z;
            const double cosine=-f.dp(n);
            if(f.dp(p)<.12*h||cosine<.18)continue;
            const double extent=std::min(part.half.x,2.*h)*std::min(part.half.y,2.*h);
            const double area=extent/(p.dp(p)+.01);
            if(area<.046)continue;
            // A station window behind a passing vehicle can be much
            // bigger than its windshield. Prefer the actual nearest
            // planar opening crossed by the centre ray.
            const auto off=f*(h/cosine)-p;
            const bool center=std::abs(off.dp(part.u))<part.half.x&&std::abs(off.dp(part.v))<part.half.y;
            const double rank=center?10.+cosine/h:area;
            if(rank<=score)continue;
            depth=h;normal=n;eye=n*(-2.*h);score=rank;
        }
        if(!depth)return;
        auto reflect=[&](Pt d){return d-normal*(2.*normal.dp(d));};
        forward=reflect(f);right=reflect(r);up=reflect(u);
        tree=&actors;parts=&source;
        actors.sheet=this;
        actors.reflect=[](void* state,Surface& ray,V p,V d){
            return static_cast<Silver*>(state)->trace(ray,p,d);
        };
    }
};
}
