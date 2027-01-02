#pragma once
#include "beam-hull.hpp"
#include <algorithm>
#include <cstddef>
#include <limits>
#include <numeric>
#include <cassert>
#include <type_traits>
#include <utility>
#include <vector>

namespace peri::footprint {

// Capacity bounds the number of supporting planes on ONE convex part.
// There is no limit on the number, width or depth of overlapping parts.
// Each carries its source payload. A payload may refer back to a real
// leaf's material, shape, instance transform and lighting program.
template<unsigned Capacity,class Payload> struct BeamStack {
    using Hull=BeamHull<Capacity>;
    using Plane=typename Hull::Plane;
    using Polygon=typename Hull::Polygon;
    using Point=Aperture::Point;
    using Portion=Aperture::Portion;
    using Extent=Bounds<double>;
    using Id=std::size_t;
    struct Face {
        Polygon region;
        Plane depth;
        Extent bounds;
        Payload source;
    };
    std::vector<Face> face;

    static Plane minus(Plane a,Plane b){return {a.a-b.a,a.b-b.b,a.c-b.c,0.};}
    static double distance(double z){
        return z>0.?1./z:std::numeric_limits<double>::infinity();
    }
    static Extent extent(const Polygon& p,Plane z){
        const auto a=p.ring[0];
        double lo=z.at(a),hi=lo;
        Extent b{a.u,a.v,a.u,a.v,0.,0.};
        for(unsigned i=1;i<p.n;++i){
            const auto v=p.ring[i];const auto w=z.at(v);
            lo=std::min(lo,w);hi=std::max(hi,w);
            b.left=std::min(b.left,v.u);b.right=std::max(b.right,v.u);
            b.top=std::min(b.top,v.v);b.bottom=std::max(b.bottom,v.v);
        }
        b.nearDepth=distance(hi);b.farDepth=distance(lo);
        return b;
    }

    // Surface z is inverse ray distance across a convex CCW patch.
    void put(const Polygon& p,Plane z,Payload source){
        if(p.n>=3)face.push_back({p,z,extent(p,z),std::move(source)});
    }
    template<class Make> void append(const Hull& hull,Make make,double from=0.){
        hull.faces({},[&](unsigned i,const Polygon& p,Plane z){put(p,z,make(i));},from);
    }

private:
    // The line through two consecutive corners, negative on the inside.
    static Plane side(const Polygon& p,unsigned i){
        const auto a=p.ring[i],b=p.ring[i+1<p.n?i+1:0];
        const double x=b.v-a.v,y=a.u-b.u;
        return {-x*a.u-y*a.v,x,y,0.};
    }
    static bool contains(const Face& f,Point p,Plane rear){
        if(f.depth.at(p)<rear.at(p))return false;
        for(unsigned i=0;i<f.region.n;++i)if(side(f.region,i).at(p)>0.)return false;
        return true;
    }
    static bool apart(const Extent& a,const Extent& b){
        return a.left>=b.right||a.right<=b.left||a.top>=b.bottom||a.bottom<=b.top;
    }

    // Work on disjoint convex pieces. A cut by a convex polygon can add
    // at most one corner per clipping plane, plus the depth cut. Fan out
    // any larger result so the next cut always has room, even after
    // arbitrarily many previous occluders.
    using Scratch=typename BeamHull<2*Capacity+8>::Polygon;
    struct Pieces {
        std::vector<Polygon> cells,next;
        static void keep(std::vector<Polygon>& out,const Scratch& r){
            if(r.n<3)return;
            for(unsigned i=1;i+1<r.n;){
                out.emplace_back();auto& p=out.back();
                p.ring[0]=r.ring[0];p.n=1;
                for(;p.n<Capacity+6&&i<r.n;++i)p.ring[p.n++]=r.ring[i];
                --i;
            }
        }
        // Split a convex cell. The half outside is already safe. If a
        // later edge proves the intersection empty, undo the splits.
        void cut(const Polygon& p,Plane depth,const Polygon* region,bool discard){
            const Id start=next.size();
            Scratch q;q.n=p.n;
            for(unsigned i=0;i<p.n;++i)q.ring[i]=p.ring[i];
            const unsigned last=region?region->n:0;
            for(unsigned i=0;i<=last;++i){
                const Plane line=i?side(*region,i-1):depth;
                const double r=.5*(std::abs(line.b)+std::abs(line.c));
                if(line.a<=-r)continue;
                double lo=line.at(q.ring[0]),hi=lo;
                for(unsigned j=1;j<q.n;++j){
                    const double v=line.at(q.ring[j]);lo=std::min(lo,v);hi=std::max(hi,v);
                }
                if(hi<=0.)continue;
                if(lo>=0.){next.resize(start+1);next.back()=p;return;}
                auto outside=q;
                if(outside.clip({-line.a,-line.b,-line.c,0.}))keep(next,outside);
                if(!q.clip({line.a,line.b,line.c,0.})){
                    next.resize(start+1);next.back()=p;return;
                }
            }
            if(!discard)keep(next,q);
        }
        // A wall cut by many overlapping silhouettes may already have
        // hundreds of visible pieces. Keep the vertex lists of all
        // untouched pieces in place. IDs retain the original mask and
        // fragment order, including for exactly coplanar sources.
        std::vector<Extent> bounds;
        std::vector<Id> visible,after,spare;
        bool indexed=false;
        bool occlude(Plane front,Plane delta,const Face& mask){
            if(!indexed){
                if(cells.size()<=4){
                    divide(delta,&mask.region,true);
                    return !cells.empty();
                }
                indexed=true;bounds.clear();spare.clear();
                visible.resize(cells.size());
                for(Id i=0;i<cells.size();++i){
                    bounds.push_back(extent(cells[i],front));
                    visible[i]=i;
                }
            }
            const auto& g=mask.bounds;
            // The broad bounds only nominate an early rejection.
            // Certify it against the same half-spaces as cut(). A
            // nearly collinear mask can have a narrower bounding box
            // than its rounded clipping planes. Preserve all uncertain
            // cases, including zero-length sides, for the exact cut.
            const auto separate=[](const Plane& p,const Extent& q){
                const double pad=64.*std::numeric_limits<double>::epsilon()*
                    (std::abs(p.a)+std::abs(p.b)+std::abs(p.c));
                return p.a+p.b*(p.b>0.?q.left:q.right)+p.c*(p.c>0.?q.top:q.bottom)>pad;
            };
            const auto separated=[&](const Extent& q){
                if(separate(delta,q))return true;
                for(unsigned j=0;j<mask.region.n;++j)
                    if(separate(side(mask.region,j),q))return true;
                return false;
            };
            after.clear();
            for(auto i:visible){
                const auto& q=bounds[i];
                if((q.farDepth<g.nearDepth||q.right<g.left||g.right<q.left||
                   q.bottom<g.top||g.bottom<q.top)&&separated(q)){
                    after.push_back(i);continue;
                }
                next.clear();cut(cells[i],delta,&mask.region,true);
                spare.push_back(i);
                for(const auto& part:next){
                    Id j;
                    if(!spare.empty()){
                        j=spare.back();spare.pop_back();
                        cells[j]=part;bounds[j]=extent(part,front);
                    }else{
                        j=cells.size();cells.push_back(part);
                        bounds.push_back(extent(part,front));
                    }
                    after.push_back(j);
                }
            }
            after.swap(visible);
            return !visible.empty();
        }
        void finish(){
            if(!indexed)return;
            indexed=false;
            next.clear();
            for(auto i:visible)next.push_back(cells[i]);
            cells.swap(next);
        }
        void divide(Plane depth,const Polygon* mask,bool discard){
            next.clear();
            for(auto& q:cells)cut(q,depth,mask,discard);
            cells.swap(next);
        }
    };
    // Index projected supports without moving payloads or changing the
    // input order used by exactly coplanar faces. A bound only rejects.
    struct Branch {Extent bounds;Id left,right;};
    struct Index {
        const std::vector<Face>& faces;
        std::vector<Id> order;
        std::vector<Branch> branches;
        explicit Index(const std::vector<Face>& f):faces(f){
            if(f.size()<=8)return;
            order.resize(f.size());std::iota(order.begin(),order.end(),Id{});
            build(0,f.size());
        }
        Id build(Id first,Id end){
            auto b=faces[order[first]].bounds;
            for(Id i=first+1;i<end;++i)b=b.joined(faces[order[i]].bounds);
            const Id k=branches.size();branches.push_back({b,0,0});
            if(end-first<=8)return k;
            const bool x=b.right-b.left>b.bottom-b.top;
            const auto mid=first+(end-first)/2;
            std::nth_element(order.begin()+first,order.begin()+mid,order.begin()+end,
                [&](Id i,Id j){
                    const auto& a=faces[i].bounds;const auto& b=faces[j].bounds;
                    return x?a.left+a.right<b.left+b.right:a.top+a.bottom<b.top+b.bottom;
                });
            const auto left=build(first,mid),right=build(mid,end);
            branches[k].left=left;branches[k].right=right;
            return k;
        }
        template<class Visit>
        bool visit(Extent b,Id first,Id end,Id node,const Visit& read)const{
            if(end-first>8){
                const auto& k=branches[node];
                if(!b.overlaps(k.bounds))return true;
                const auto mid=first+(end-first)/2;
                return visit(b,first,mid,k.left,read)&&visit(b,mid,end,k.right,read);
            }
            for(Id j=first;j<end;++j){
                const auto i=order.empty()?j:order[j];
                const auto& g=faces[i].bounds;
                if(b.overlaps(g)&&!apart(b,g)&&!read(i))return false;
            }
            return true;
        }
    };

    // Every nonempty path starts in one and only one of these patches.
    // Slanted or crossing depth orders are clipped in the same chart.
    template<class Receive> void fronts(Plane rear,Receive receive)const{
        Index index(face);Pieces p;
        for(Id i=0;i<face.size();++i){
            const auto& f=face[i];
            const auto back=minus(rear,f.depth);
            if(f.region.n<Capacity+6){
                p.cells.resize(1);p.cells.front()=f.region;
                if(!p.cells.front().clip(back))continue;
            }else{
                Scratch cut;cut.n=f.region.n;
                for(unsigned j=0;j<cut.n;++j)cut.ring[j]=f.region.ring[j];
                if(!cut.clip({back.a,back.b,back.c,0.}))continue;
                p.cells.clear();Pieces::keep(p.cells,cut);
            }
            auto b=f.bounds;b.nearDepth=0.;
            index.visit(b,0,face.size(),0,[&](Id j){
                if(i==j)return true;
                const auto& g=face[j];const auto dz=minus(f.depth,g.depth);
                if(dz.a==0.&&dz.b==0.&&dz.c==0.&&i<j)return true;
                if(dz.a>=.5*(std::abs(dz.b)+std::abs(dz.c))&&dz.a>0.)return true;
                return p.occlude(f.depth,dz,g);
            });
            p.finish();
            if(!p.cells.empty())receive(index,i,p);
        }
    }

public:
    // Opaque receivers need only the foremost patches.
    template<class Lens,class Receive>
    void visit(const Lens& beam,Plane rear,Receive receive)const{
        fronts(rear,[&](const Index&,Id i,const Pieces& p){
            const auto& f=face[i];
            for(auto& q:p.cells){
                const auto s=q.sample(beam);
                if(s.area>0.)receive(f.source,s,distance(f.depth.at({s.u,s.v})));
            }
        });
    }

    // Partition a front patch at every partly transmitted surface and
    // wherever their order changes. An ordered ray is composited before
    // it joins a sibling. This preserves holes through aligned layers.
    // The optional empty path is also the identity for composition.
    template<class Lens,class Read,class Response>
    auto resolve(const Lens& beam,Plane rear,Read read,Response empty)const{
        using Image=Cluster<decltype(empty.power),double,decltype(empty.clear)>;
        Polygon box;box.begin();
        const auto bounds=extent(box,rear);
        auto result=Image::leaf(bounds,empty,0.);
        std::vector<Id> below;
        struct At {double z;Id id;};
        std::vector<At> path;
        fronts(rear,[&](const Index& index,Id i,Pieces& p){
            const auto& f=face[i];auto b=f.bounds;
            b.farDepth=std::numeric_limits<double>::infinity();
            below.clear();
            index.visit(b,0,face.size(),0,[&](Id j){
                if(i==j)return true;
                const auto& g=face[j];const auto dz=minus(g.depth,f.depth);
                if(dz.a==0.&&dz.b==0.&&dz.c==0.&&j<i)return true;
                if(dz.a>0.&&dz.a>=.5*(std::abs(dz.b)+std::abs(dz.c)))return true;
                p.divide(minus(rear,g.depth),&g.region,false);
                below.push_back(j);return true;
            });
            // After silhouette cuts, an interior point tests membership
            // of the entire cell. Only coincident layers can exchange depth.
            for(Id a=1;a<below.size();++a)for(Id k=0;k<a;++k){
                const auto& g=face[below[a]];const auto& h=face[below[k]];
                if(!g.bounds.overlaps(h.bounds))continue;
                const Plane line=minus(g.depth,h.depth);
                if(std::abs(line.a)>=.5*(std::abs(line.b)+std::abs(line.c)))continue;
                p.next.clear();
                for(const auto& q:p.cells){
                    Point c{};
                    for(unsigned j=0;j<q.n;++j){c.u+=q.ring[j].u;c.v+=q.ring[j].v;}
                    c.u/=q.n;c.v/=q.n;
                    if(contains(g,c,rear)&&contains(h,c,rear))p.cut(q,line,nullptr,false);
                    else p.next.push_back(q);
                }
                p.cells.swap(p.next);
            }
            for(const auto& q:p.cells){
                const Portion s=q.sample(beam);
                if(!(s.area>0.))continue;
                const Point c{s.u,s.v};
                path.clear();
                for(const auto j:below)if(contains(face[j],c,rear))
                    path.push_back({face[j].depth.at(c),j});
                std::sort(path.begin(),path.end(),[](At a,At b){
                    return a.z>b.z||(a.z==b.z&&a.id<b.id);
                });
                Response hit=read(f.source,s,distance(f.depth.at(c)));
                Extent range=extent(q,f.depth);
                for(const auto a:path){
                    const auto& g=face[a.id];
                    hit=hit.over(read(g.source,s,distance(a.z)));
                    range=range.joined(extent(q,g.depth));
                }
                const auto leaf=Image::leaf(range,hit,s.area);
                result=result.measure.area>0.?result+leaf:leaf;
            }
        });
        const double open=beam.area()-result.measure.area;
        if(open>0.)result=result+Image::leaf(bounds,empty,open);
        return result;
    }
    template<class Lens,class Read>
    auto resolve(const Lens& beam,Plane rear,Read read)const{
        using Response=std::decay_t<decltype(read(std::declval<const Payload&>(),Portion{},0.))>;
        return resolve(beam,rear,read,Response{{},1.});
    }
};
}
