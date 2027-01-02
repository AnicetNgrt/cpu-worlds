// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Integrate every emitted terminal against the same physical aperture
// read by the native renderer. The scales between the knots are held out.
#define PERI_ROOTS_ONLY 1
#include "core.h"
#include "terrain.hpp"
#include "habitat-window.hpp"
#include "aurelia.hpp"
#include "iris.hpp"
#include "ring-path.hpp"
#include "bounds.hpp"
#include "garden.hpp"
#include <filesystem>
#include <map>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <thread>
#include <atomic>

// The native unit fixture runs a wilderness patch without the optional
// city dynamic library. Full-frame tests keep the published city index.
namespace civcity {
bool ready(){return false;}
bool placeAt(int,int&,double(&)[3],double&){return false;}
}
using namespace peri;
using G=peri::geo::Garden;
using Forms=G::CrownForms;

using B=Forms::Boughs;

// Two orthogonal cuts and the top, sampled through the runtime decoder.
template<int N> double section(const Forms::Anatomy& f,const B& stock,const B& layers,int index,float target,bool adjusted){
    static_assert(N%16==0);
    const auto* high=layers.upper();
    const float span=B::extent*B::spacing;
    const float dx=span/N;
    const float length=index==2?1.f:std::max(layers.stretch,high->stretch);
    const float dy=dx*length;
    double m=0.;
    const V d(index==0?Vec{0,0,1}:index==1?Vec{1,0,0}:Vec{0,1,0});
    for(int y=0;y<N;y++){
        F v=(y+.5f-.5f*N)*dy;
        for(int x=0;x<N;x+=16){
            F u;
            for(int i=0;i<16;i++)u.v[i]=(i+x+.5f-.5f*N)*dx;
            V p=index==0?V(u,v,0.f):index==1?V(0.f,v,u):V(u,0.f,v);
            auto shot=adjusted?layers.exposed(p,d,target):stock.measure(p,d);
            for(int i=0;i<16;i++){
                assert(std::isfinite(shot.mass.v[i])&&shot.mass.v[i]>=0.f&&shot.mass.v[i]<=1.000001f);
                m+=shot.mass.v[i];
            }
        }
    }
    return m*dx*dy*f.width*(index==2?f.width:f.height);
}
int main(){
    struct Totals {double sum=0.,old=0.,next=0.,base=0.,bias=0.;int count=0;};
    Totals t[4][3];
    size_t bytes=0,extra=0;
    for(int k=0;k<G::Scaffold::models/Forms::perKind;k++){
        const int species=std::min(k,Forms::kinds-1);
        const uint8_t family=k>=Forms::kinds?geo::birch::line|geo::crownPopulation::ecotype:0;
        for(int i=0;i<Forms::perKind;i++){
            const B* root=Forms::boughs(species,i,family);
            root->prepare();
            // The same physical chart owns the shared face of the intervals.
            assert(root->pair(root->aspect*.75f)->upper()==root->pair(root->aspect));
            assert(root->pair(root->aspect*1.25f)->upper()->aspect==root->aspect*2.f);
            int kind=0;
            for(float ratio:{.76f,1.f,1.32f,1.82f}){
                Forms::Anatomy f;
                f.grow(species,i,family,ratio);
                const float target=f.width/f.height;
                const B* layers=root->pair(target);
                assert(layers->aspect<=target&&target<=layers->upper()->aspect);
                for(int index=0;index<3;index++){
                    const double exact=index==0?Forms::tissueArea<96>(f,f.east,f.axis,f.north):
                                       index==1?Forms::tissueArea<96>(f,f.north,f.axis,f.east):
                                                Forms::tissueArea<96>(f,f.east,f.north,f.axis);
                    const double a=section<96>(f,*root,*layers,index,target,false);
                    const double b=section<96>(f,*root,*layers,index,target,true);
                    auto& q=t[kind][index];
                    q.count++;q.sum+=exact;q.old+=std::abs(a-exact);q.next+=std::abs(b-exact);
                    q.base+=a-exact;q.bias+=b-exact;
                }
                kind++;
            }
            auto size=[](const B* p){return sizeof(*p)+4*p->signal.capacity();};
            bytes+=size(root);
            extra+=size(root->wide.get())+size(root->narrow.get());
        }
    }
    for(auto& row:t)for(auto& x:row)
        std::printf("cut %ld %ld n %d old %.4f%% actual %.4f%% signed %.4f%% %.4f%%\n",
                    &row-t,&x-row,x.count,100.*x.old/x.sum,100.*x.next/x.sum,100.*x.base/x.sum,100.*x.bias/x.sum);
    for(int cut=0;cut<3;cut++)for(int k=0;k<4;k++){
        const auto& q=t[k][cut];
        assert(q.count==G::Scaffold::models&&q.sum>0.);
        assert(q.next<.035*q.sum);
        if(k!=1&&cut!=2)assert(q.next<.22*q.old);
    }
    std::printf("All species. Base %zu extra %zu bytes\n",bytes,extra);
}
