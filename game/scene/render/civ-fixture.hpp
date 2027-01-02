#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace peri::civ::fixture {
// The emitter shader and its required sampling density have one source.
// A monochrome finish can use an infinite pitch.
struct Wave {
    double x,y,z,metres;
    template<class P> double sample(P p)const{return .5+.5*std::sin((p.x*x+p.y*y+p.z*z)/metres);}
    double pitch()const{return M_PI*.5*metres/std::sqrt(x*x+y*y+z*z);}
};
inline constexpr Wave coat{.61,.33,.72,1.9},paint{-.42,.81,.41,3.1},wear{.27,-.55,.79,2.3};
inline double pitch(){return std::min({coat.pitch(),paint.pitch(),wear.pitch()});}

// Index the same immutable parts as the fine tracer. Store only the
// indices of actual sources and copies reaching them. Instancing a
// million lamps does not allocate a million world-space hulls.
class Tree {
    std::vector<std::vector<int>> live;
    int root=-1;
    // Keep source indices across packing. The fine tracer's Part::what
    // reads either the original Solid or its lossless compact storage.
    // Kits without packing expose only the original vector.
    template<class Part> static auto count(const Part& p,int)->decltype(p.bodies()){
        return p.bodies();
    }
    template<class Part> static size_t count(const Part& p,long){return p.solid.size();}
    template<class Part> static auto solid(const Part& p,size_t i,int)->decltype(*p.what(i)){
        return *p.what(i);
    }
    template<class Part> static const auto& solid(const Part& p,size_t i,long){
        return p.solid[i];
    }
public:
    template<class F,class M> void compile(const F& forest,int which,M lamp){
        compileIf(forest,which,[&](const auto& s){return s.mat==lamp;});
    }
    template<class F,class Test> void compileIf(const F& forest,int which,const Test& relevant){
        root=-1;
        live.clear();live.resize(forest.part.size());
        std::vector<unsigned char> built(live.size());
        const auto gather=[&](const auto& self,int id)->void{
            if(built[size_t(id)])return;
            built[size_t(id)]=1;
            const auto& q=forest.part[size_t(id)];
            auto& out=live[size_t(id)];
            for(size_t i=0;i<count(q,0);++i)
                if(relevant(solid(q,i,0)))out.push_back(int(i));
            for(size_t i=0;i<q.copy.size();++i){
                const int child=q.copy[i].part;
                self(self,child);
                if(!live[size_t(child)].empty())out.push_back(-1-int(i));
            }
        };
        if(which<0)for(size_t i=0;i<live.size();++i)gather(gather,int(i));
        else gather(gather,which);
        root=which;
    }

    // A reduced source owns a whole branch only when it contains every
    // emitting leaf, and no path can exceed the integrator's path storage.
    // Unknown or missing sources always remain in the direct aperture.
    struct Ownership {
        struct Part {
            int levels=0;
            std::vector<int> reduced;
        };
        std::vector<Part> parts;
        bool whole(int id,unsigned depth,unsigned limit)const{
            if(size_t(id)>=parts.size())return false;
            const int n=parts[size_t(id)].levels;
            return n>0&&depth<=limit&&unsigned(n)<=limit-depth+1;
        }
        bool contains(int id,int k)const{
            if(k<0||size_t(id)>=parts.size())return false;
            const auto& p=parts[size_t(id)];
            return std::binary_search(p.reduced.begin(),p.reduced.end(),k);
        }
    };
    template<class F,class Included>
    Ownership ownership(const F& f,const Included& included)const{
        Ownership q;
        q.parts.resize(live.size());
        const auto mark=[&](const auto& self,int id)->int{
            auto& p=q.parts[size_t(id)];
            if(p.levels)return p.levels;
            int levels=1;
            p.levels=-1;
            for(int i:live[size_t(id)]){
                if(i<0)continue;
                if(included(id,i))p.reduced.push_back(i);
                else levels=-1;
            }
            for(int i:live[size_t(id)])if(i<0){
                const int child=f.part[size_t(id)].copy[size_t(-1-i)].part;
                const int n=self(self,child);
                if(n<0)levels=-1;
                else if(levels>0)levels=std::max(levels,n+1);
            }
            return p.levels=levels;
        };
        if(root>=0)mark(mark,root);
        return q;
    }

    // Transform every semiaxis separately. Nested nonuniform and
    // mirrored copies can create sheared ellipses and tilted tubes.
    template<class F,class P,class V>
    bool visit(const F& f,P origin,P x,P y,P z,const V& body)const{
        return visitFrom(f,root,origin,x,y,z,body);
    }
    template<class F,class P,class V>
    bool visitFrom(const F& f,int first,P origin,P x,P y,P z,const V& body)const{
        return visitInstances(f,first,origin,x,y,z,
            [&](const auto& s,P at,P a,P b,P c,unsigned){body(s,at,a,b,c);},
            [](unsigned owner,const auto&){return owner;});
    }
    template<class F,class P,class V,class Key>
    bool visitInstances(const F& f,int first,P origin,P x,P y,P z,const V& body,const Key& next)const{
        return visitThrough(f,first,origin,x,y,z,
            [&](const auto& s,P p,P a,P b,P c,unsigned owner,int,int){body(s,p,a,b,c,owner);},
            next,[](const auto&,P,P,P,P,int,unsigned){return true;});
    }
    template<class F,class P,class V,class Key,class Test>
    bool visitThrough(const F& f,int first,P origin,P x,P y,P z,const V& body,
                      const Key& next,const Test& reached)const{
        if(first<0||size_t(first)>=live.size()||live.size()!=f.part.size())return false;
        const auto each=[&](const auto& self,int id,P at,P u,P v,P w,unsigned owner)->void{
            const auto& q=f.part[size_t(id)];
            if(!reached(q,at,u,v,w,id,owner))return;
            const auto turn=[&](P e){return u*e.x+v*e.y+w*e.z;};
            for(int i:live[size_t(id)]){
                if(i<0){
                    const auto& c=q.copy[size_t(-1-i)];
                    self(self,c.part,at+turn(c.at),turn(c.u*c.sx),turn(c.v*c.sy),turn(c.w*c.sz),next(owner,c));
                }else{
                    const auto& s=solid(q,size_t(i),0);
                    body(s,at+turn(s.c),turn(s.u*s.h.x),turn(s.v*s.h.y),turn(s.w*s.h.z),owner,id,i);
                }
            }
        };
        each(each,first,origin,x,y,z,1u);
        return true;
    }
};

// An existing integral of a city's actual visible lamp surfaces can own
// the far contribution. The same transition weights the remaining direct
// aperture, its centre-ray subtraction and the visibility of every copy.
// A query without that integral still admits all of its source geometry.
struct Reach {
    static constexpr double resolved=.7,integrated=3.;
    static double combined(double width){
        if(!(width>resolved))return 0.;
        if(width>=integrated)return 1.;
        const double x=std::log(width/resolved)/std::log(integrated/resolved);
        return x*x*(3-2*x);
    }
    template<class P> static double width(P way,P front,double focal,double t){
        return focal>0?t*way.dot(front)/focal:0.;
    }
    template<class P> static bool possible(P centre,P a,P b,P c,P front,P right,P up,
                                          double focal,double w,double h,bool grouped){
        if(!(focal>0.&&w>0.&&h>0.))return true;
        const auto half=[&](P n){return std::abs(n.dot(a))+std::abs(n.dot(b))+std::abs(n.dot(c));};
        const double at=front.dot(centre),extent=half(front);
        if(at+extent<0.)return false;
        // Bound the whole transformed support, not only its centre.
        if(grouped&&at-extent>integrated*focal+1.e-4)return false;
        const auto outside=[&](P n){return n.dot(centre)+half(n)<-1.e-4;};
        const P x=front*(.5*w+1.),y=front*(.5*h+1.);
        return !(outside(x+right*focal)||outside(x-right*focal)||
                 outside(y+up*focal)||outside(y-up*focal));
    }
};


// Pixel average of the actual frosted cover on this face.
// The thin cross-section is Gaussian and the long axis uses a
// seventh-order shoulder. Clip both integrals at the true edges.
inline double frosted(double x,double r,double w,bool along){
    const double a=std::max(r,1.e-4);
    const double u=x/a,d=.5*w/a;
    const double lo=std::clamp(u-d,-1.,1.),hi=std::clamp(u+d,-1.,1.);
    if(!(hi-lo>1.e-5)){
        const double z=std::clamp(std::abs(u),0.,1.);
        return along?1.-.9*std::pow(z,7):.012+.988*std::exp(-5.5*z*z);
    }
    const auto integral=[&](double z){
        if(along)return z*(1.-(.9/8.)*std::pow(std::abs(z),7));
        const double k=std::sqrt(5.5);
        return .012*z+.988*.5*std::sqrt(M_PI)/k*std::erf(k*z);
    };
    return (integral(hi)-integral(lo))/(hi-lo);
}

// Profiles shared by the sharp shader and the footprint integral.
// Varying sources keep their visible faces separate and are never
// combined into a stratum of constant, equally bright sources.
struct Emission {
    double value;
    bool uniform;
};

// An assembly supplies the same pose that its ray traversal consumes.
// Geometry is indexed once. Every pose transforms the live half axes,
// including when a robot carries a lamp on a moving joint.
template<class P> struct Placement {
    void* context;
    void (*visit)(void*,const double*);
    P at,x,y,z;
    P turn(P p)const{return x*p.x+y*p.y+z*p.z;}
    Placement child(P p,P a,P b,P c)const{
        return {context,visit,at+turn(p),turn(a),turn(b),turn(c)};
    }
    template<class Forest,class Kind,class Profile,class Key>
    bool projectInstances(const Tree& tree,const Forest& f,int root,Kind oval,Kind cylinder,
                          const Profile& light,const Key& next)const{
        return tree.visitInstances(f,root,at,x,y,z,[&](const auto& s,P p,P a,P b,P c,unsigned owner){
            const auto response=light(s.mat,owner);
            if(!(response.value>0.))return;
            const double hull[]{p.x,p.y,p.z,a.x,a.y,a.z,b.x,b.y,b.z,c.x,c.y,c.z,
                s.kind==oval?1.:s.kind==cylinder?2.:0.,
                response.uniform?0.:std::numeric_limits<double>::infinity(),
                response.uniform?response.value:0.};
            visit(context,hull);
        },next);
    }
    template<class Forest,class Kind,class Profile>
    bool project(const Tree& tree,const Forest& f,int root,Kind oval,Kind cylinder,
                 const Profile& light)const{
        return projectInstances(tree,f,root,oval,cylinder,
            [&](int m,unsigned){return Emission{light(m),true};},
            [](unsigned owner,const auto&){return owner;});
    }
};

// The common fixed-assembly form. A material that starts or stops
// emitting in the fine shader changes this index at the next build.
// Read the forest through its owner so a moved form cannot retain a
// pointer to its previous storage.
template<class Base,class Model,auto Oval,auto Cylinder>
struct FixedForm:Base {
    Tree sources;
    void indexSources(){
        const auto& q=static_cast<const Model&>(*this);
        sources.compileIf(q.f,q.root,[](const auto& s){return Model::emission(s.mat).value>0.;});
    }
    bool emitterBounds(const typename Base::Emitters& to)const override{
        const auto& q=static_cast<const Model&>(*this);
        return to.projectInstances(sources,q.f,q.root,Oval,Cylinder,
            [](int m,unsigned){return Model::emission(m);},
            [](unsigned owner,const auto&){return owner;});
    }
};


// The returned prefix also contains indirect metadata such as lamp
// hoods. It remains available for lighting, never as a second emitter.
template<class P,class F,class Kind,class Visitor,class Active>
int publish(const Tree& tree,const F& f,Kind oval,Kind cylinder,
            size_t prefix,void* context,Visitor visit,const Active& active){
    const bool ready=tree.visit(f,P{},P{1,0,0},P{0,1,0},P{0,0,1},
        [&](const auto& s,P p,P a,P b,P c){
            if(!active(s))return;
            const double hull[]{p.x,p.y,p.z,a.x,a.y,a.z,b.x,b.y,b.z,c.x,c.y,c.z,
                s.kind==oval?1.:s.kind==cylinder?2.:0.,pitch(),0.};
            visit(context,hull);
        });
    return ready?int(prefix):0;
}

template<class Hit> bool radiant(const Hit& h){
    return h.glow.x>0||h.glow.y>0||h.glow.z>0;
}
template<class Hits> bool lit(const Hits& h,int i){
    return h.glow[0][i]>0.f||h.glow[1][i]>0.f||h.glow[2][i]>0.f;
}
} // namespace peri::civ::fixture
