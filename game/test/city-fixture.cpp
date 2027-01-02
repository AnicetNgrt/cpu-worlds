// See city-fixture.py for assembling the game's normal include map.
#include "steps.hpp"
#include "civ-fixture.hpp"
#include <cassert>
#include <cstdio>
#include <array>

using namespace civ;
namespace fixture=peri::civ::fixture;

static constexpr P X{1,0,0},Y{0,1,0},Z{0,0,1};
static int checks=0;
static bool close(P a,P b){return (a-b).size()<1.e-9;}
static Solid solid(P c,P h,int material,int shape){
    Solid s;
    s.mat=material;s.kind=shape;
    s.c=c;s.h=h;s.u=X;s.v=Y;s.w=Z;
    return s;
}
static Copy copy(int id,P offset,double angle,double sx,double sy,bool mirror=false){
    Copy c;
    c.part=id;c.at=offset;
    c.u=P{std::cos(angle),std::sin(angle),0}*(mirror?-1.:1.);
    c.v={-std::sin(angle),std::cos(angle),0};c.w=Z;
    c.sx=sx;c.sy=sy;c.sz=.95;
    return c;
}
static void check(fixture::Tree& tree,int phase,int shape,int depth,int motion){
    Forest f;
    Part room;
    // A real, dark member exists at all times. No metadata describes its lamp.
    room.solid.push_back(solid(P{-4,0,0},P{.125,.125,.125},Pave,Box));
    if(phase)room.solid.push_back(solid(P{phase==2?.5:1.,.125,0},
        P{phase==2?.045:.09,.27,.12},phase==3?Dark:Lamp,shape));
    int root=f.add(std::move(room));
    std::vector<Copy> steps;
    for(int j=0;j<depth;++j){
        Part q;
        auto c=copy(root,{motion*.02,.6,.35},.31+j*.2+motion*.001,
                    j%2?.8:1.25,j%2?1.1:.9,!(j%3));
        steps.push_back(c);q.copy.push_back(c);
        root=f.add(std::move(q));
    }
    Part row;
    for(int i=-1;i<=1;++i)row.copy.push_back(copy(root,{i*100.,2.,3.},0,1,1));
    root=f.add(std::move(row));
    tree.compile(f,root,Lamp);
    int count=0;
    const auto body=[&](const Solid& s,P at,P u,P v,P w){
        assert(phase>0&&phase!=3);
        assert(s.mat==Lamp&&s.kind==shape);
        const auto place=[&](P p){
            const auto one=[](const Copy& c,P t){
                return c.at+c.u*(t.x*c.sx)+c.v*(t.y*c.sy)+c.w*(t.z*c.sz);
            };
            for(const auto& step:steps)p=one(step,p);
            return one(f.part[size_t(root)].copy[size_t(count)],p);
        };
        assert(close(at,place(s.c)));
        assert(close(at+u,place(s.c+s.u*s.h.x)));
        assert(close(at+v,place(s.c+s.v*s.h.y)));
        assert(close(at+w,place(s.c+s.w*s.h.z)));
        // In the actual fine tracer a pick just inside the rim must hit this
        // solid and one just outside must miss. Use several source distances.
        for(double dist:{3.,300.,3000.,30000.})for(double edge:{-.99,-.01,.99,1.01}){
            const auto d=w.unit();
            Found h;
            const bool hit=f.trace(root,at+u*edge-d*dist,d,.001,h);
            assert(hit==(edge<1.));
            if(hit)assert(h.what==&s&&h.mat==Lamp);
            ++checks;
        }
        ++count;
    };
    assert(tree.visit(f,P{},X,Y,Z,body));
    assert(count==((phase==1||phase==2)?3:0));
    int published=0;
    const auto visit=[](void* context,const double* b){
        assert(b[13]==fixture::pitch()&&b[14]==0.);
        ++*static_cast<int*>(context);
    };
    const int prefix=fixture::publish<P>(tree,f,Oval,Cylinder,9,&published,visit,
        [](const Solid& s){return s.mat==Lamp;});
    assert(prefix==9&&published==count);
    // Rebuilding a different forest must never read obsolete indices.
    f.part.emplace_back();
    assert(!tree.visit(f,P{},X,Y,Z,body));
}
// An articulated instance can change its pose without rebuilding its source tree.
// Compare its published support with the forward map of the real half axes.
// Choose a second luminous finish by editing the material response alone.
using ApertureHull=std::array<double,15>;
using ApertureHulls=std::vector<ApertureHull>;
static int placements;
static void assembly(int shape){
    fixture::Tree tree;
    const auto visit=[](void* context,const double* b){
        ApertureHull h;
        std::copy(b,b+h.size(),h.begin());
        static_cast<ApertureHulls*>(context)->push_back(h);
    };
    ApertureHulls initial;
    for(int phase:{0,1,2,3,4,0}){
        Forest f;
        Part left,right;
        left.solid.emplace_back(solid(P{-.42,-.22,.31},P{.2,.7,.5},Lamp,shape));
        right.solid.emplace_back(solid(P{.18,.34,-.1},P{.65,.17,.27},Dark,shape));
        if(phase)right.solid.emplace_back(solid(P{.5,0,.2},P{.01,.04,.05},phase==4?Pave:Lamp,shape));
        int a=f.add(std::move(left)),b=f.add(std::move(right));
        Part cabin;
        cabin.copy.push_back(copy(b,{1,2,3},.19,-1.1,1.3));
        int c=f.add(std::move(cabin));
        const auto radiant=[&](int mat){return mat==Lamp?(phase==2?7.5:2.5):
                                                  mat==Dark&&phase==3?1.25:0.;};
        tree.compileIf(f,-1,[&](const Solid& s){return radiant(s.mat)>0.;});
        ApertureHulls trail;
        for(int frame=0;frame<24;++frame){
            ApertureHulls record;
            const auto body=copy(a,{3,5,7},.3*frame,1.5,.9,true);
            const auto joint=copy(c,{9,2,frame*.05},-.16*frame,1.1,1.3);
            const auto nested=f.part[size_t(c)].copy[0];
            const auto carry=[](const Copy& q,P p){
                return q.at+q.u*(p.x*q.sx)+q.v*(p.y*q.sy)+q.w*(p.z*q.sz);};
            const auto mount=[](fixture::Placement<P> host,const Copy& q){
                return host.child(q.at,q.u*q.sx,q.v*q.sy,q.w*q.sz);};
            const fixture::Placement<P> world{&record,visit,P{},X,Y,Z};
            const auto base=mount(world,body);
            assert(base.project(tree,f,a,Oval,Cylinder,radiant));
            assert(mount(base,joint).project(tree,f,c,Oval,Cylinder,radiant));
            assert(!base.project(tree,f,-1,Oval,Cylinder,radiant));
            size_t index=0;
            for(int root:{a,b})for(const auto& s:f.part[size_t(root)].solid){
                if(!radiant(s.mat))continue;
                const auto actual=[&](P p){
                    if(root==b)p=carry(joint,carry(nested,p));
                    return carry(body,p);};
                const auto& h=record.at(index++);
                const P at{h[0],h[1],h[2]};
                assert(close(at,actual(s.c)));
                assert(close(at+P{h[3],h[4],h[5]},actual(s.c+s.u*s.h.x)));
                assert(close(at+P{h[6],h[7],h[8]},actual(s.c+s.v*s.h.y)));
                assert(close(at+P{h[9],h[10],h[11]},actual(s.c+s.w*s.h.z)));
                assert(h[12]==(shape==Oval?1.:shape==Cylinder?2.:0.));
                assert(h[13]==0.&&h[14]==radiant(s.mat));
                ++placements;
            }
            assert(index==record.size());
            assert(index==size_t(phase==0||phase==4?1:phase==3?3:2));
            trail.insert(trail.end(),record.begin(),record.end());
        }
        if(initial.empty())initial=trail;
        else if(phase==0||phase==4)assert(trail==initial);
        else assert(trail!=initial);
    }
}


struct SimpleForm {
    using Emitters=fixture::Placement<P>;
    virtual bool emitterBounds(const Emitters&)const{return false;}
    virtual ~SimpleForm()=default;
};
struct Cluster final:fixture::FixedForm<SimpleForm,Cluster,Oval,Cylinder> {
    Forest f;
    int root;
    static inline bool painted=false;
    static fixture::Emission emission(int mat){
        if(mat==Lamp)return {2.5,true};
        if(mat==Dark&&painted)return {9.,false};
        return {0.,false};
    }
    Cluster(){
        Part q;
        q.solid.emplace_back(solid(P{-2,0,0},P{.125,.125,.125},Lamp,Cylinder));
        q.solid.emplace_back(solid(P{2,0,0},P{.25,.25,.25},Dark,Box));
        root=f.add(std::move(q));
        indexSources();
    }
};
static void profile(){
    ApertureHulls original;
    for(bool lit:{false,true,false}){
        Cluster::painted=lit;
        const Cluster source;
        const SimpleForm& base=source;
        ApertureHulls captures;
        const auto visit=[](void* context,const double* b){
            ApertureHull h;
            std::copy(b,b+h.size(),h.begin());
            static_cast<ApertureHulls*>(context)->push_back(h);
        };
        assert(base.emitterBounds({&captures,visit,P{},X,Y,Z}));
        assert(captures.size()==(lit?2u:1u));
        for(const auto& h:captures){
            Found pick;
            assert(source.f.trace(source.root,P{h[0],h[1],h[2]-10},Z,.001,pick));
            const auto response=Cluster::emission(pick.mat);
            assert(response.value>0.);
            if(pick.mat==Dark){
                assert(lit&&std::isinf(h[13])&&h[14]==0.);
            }else assert(h[13]==0.&&h[14]==response.value);
        }
        if(original.empty())original=captures;
        else assert((captures!=original)==lit);
    }
    // Numerically integrate the same sharp lens profile, including
    // clipped intervals at either physical edge of the casing.
    for(bool along:{false,true})for(double radius:{.009,.12,3.8})for(int i=-18;i<=18;++i)
        for(double width:{.01,.035,.15,.65,1.,1.4,2.,4.,100.}){
            const double x=i*.05;
            const double a=std::max(-1.,x-width*.5),b=std::min(1.,x+width*.5);
            const int count=4096;
            double sum=0.;
            for(int j=0;j<count;++j){
                const double t=std::abs(a+(j+.5)*(b-a)/count);
                sum+=along?1.-.9*std::pow(t,7):.012+.988*std::exp(-5.5*t*t);
            }
            const double seen=fixture::frosted(x*radius,radius,width*radius,along);
            assert(std::abs(seen-sum/count)<2.e-7);
        }
}
#ifdef VERIFY_OWNER
static void owners(){
    Forest f;
    Part room;
    room.solid.emplace_back(solid(P{0,0,0},P{.125,.125,.125},Lamp,Box));
    int leaf=f.add(std::move(room));
    Part block;
    for(int i=0;i<36;++i){
        auto c=copy(leaf,{2.*i,0.,0.},.17*i,1.,1.,i%2);
        c.seed=unsigned(i*79+14);
        block.copy.push_back(c);
    }
    int root=f.add(std::move(block));
    fixture::Tree tree;
    tree.compileIf(f,-1,[](const Solid& s){return s.mat==Lamp;});
    int count=0;
    const auto sample=[&](const Solid& s,P p,P,P,P,unsigned owner){
        Found pick;
        assert(f.trace(root,p-Z*9.,Z,.001,pick));
        assert(pick.owner==owner&&pick.what==&s);
        ++count;
    };
    assert(tree.visitInstances(f,root,P{},X,Y,Z,sample,
        [](unsigned key,const Copy& c){return c.owner(key);}));
    assert(count==36);
}
#endif


int main(){
    profile();
#ifdef VERIFY_OWNER
    owners();
#endif
    for(int shape:{Box,Cylinder,Oval})assembly(shape);
    std::printf("%d moving emitter poses and edits verified\n",placements);
    fixture::Tree tree;
    for(int shape:{Box,Cylinder,Oval})for(int depth:{0,1,4,16})
        for(int frame=0;frame<24;++frame)for(int phase:{0,1,2,3,0})
            check(tree,phase,shape,depth,frame);
    const auto& base=fixture::coat;
    const fixture::Wave changed{base.x,base.y,base.z,base.metres*.5};
    assert(changed.pitch()==base.pitch()*.5);
    assert(changed.sample(X)!=base.sample(X));
    std::printf("%d fine-ray checks passed through fixture edits and nested motion\n",checks);
}
