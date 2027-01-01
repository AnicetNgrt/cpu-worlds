// On x86-64-v4
// c++ -std=c++17 -O2 -march=x86-64-v4 game/test/polar-tiers.cpp -o /tmp/polar-tiers && /tmp/polar-tiers
#ifdef NDEBUG
#error Assertions required
#endif
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>
#include <cassert>
struct Vec {float x,y,z;};
#include "../scene/render/simd.hpp"

// Exercise the real refinement, envelope and strip builder on analytic
// heights. No planet assets or previous-frame state are used in this test.
namespace peri {
struct Horizon {
    static constexpr int lanes=16,blockRows=32,steps=64,groups=1,tiers=6;
    static constexpr int stripe=groups*lanes,spokes=stripe;
    static bool fineRidges(){return true;}
    struct Frame {
        int id=0;
        float low=-10000.f,clearance=125.f,level=7790.f,r=1.e7f,eye=r+level+clearance;
        Vec up{0,0,1};
    } frame;
    struct Key {
        struct Lens {
            float upper=1.f,lower=-1.f,arrival=1.f,ceiling=1.f;
            float sample(int i)const{return i*(4.f/spokes);}
        } lens;
        float projection=.00063f;
    } key;
    struct TestPressure {
        int type=0;
        F sampleBed(const Frame&,V p,F range,F band,F* clearance=nullptr)const{
            if(clearance)*clearance=-1.f;
            F height=0.f;
            for(int j=0;j<16;j++){
                const float t=p.x.v[j],phase=.34f*j;
                if(type==1)height.v[j]=.12f*(t-20.f)+.025f*std::sin(12*t+phase);
                if(type==2)height.v[j]=2.1f*std::sin(.46f*t+phase)+.08f*std::sin(6*t);
                if(type==3)height.v[j]=t<16.f+j*.3f?-14.f:t<35.f?3.5f+.05f*t:-.6f;
                if(type==4)height.v[j]=std::sin(1.37f*t+phase)*band.v[j]*2.f+
                                            .5f*std::cos(.87f*range.v[j]-phase);
                if(type==5)height.v[j]=std::floor(t*.4f)*.1f+(j==7?2.1f*std::sin(.42f*t):0.f);
            }
            return height;
        }
    } pressure;
    struct ProbeBlock {
        static constexpr int width=32;
        ProbeBlock* next;
        int first;
        F top;
        unsigned active=0;
        struct Rows {F value[blockRows][width+1];};
        std::unique_ptr<Rows> rows;
    };
    struct Construction {std::atomic<ProbeBlock*> probes{nullptr};};
    mutable Construction work[tiers][groups];
    Vec a{1,0,0},b{0,1,0};
    int levels=1,firstSample=1,ends[tiers]{};
    mutable int published=-1;
    bool continues(int part)const{return part+1<levels;}
    float lattice[(steps+1)*6]{};
    F nativeEdge[groups]{};
    std::unique_ptr<float[]> samples{new float[stripe*(steps+2)]{}};
    static F gather(const float* t,F ix){return _mm512_i32gather_ps(toI(ix),t,4);}
    static F extent(F radius){return radius;}
    int beginAt(int part)const{return part?ends[part-1]+1:firstSample;}
    void ready(int group,int part)const{assert(group==0&&part<=published);}
    F sag(F t)const{return -sq(t)/(frame.r+sqrtF(frame.r*frame.r-sq(t)));}
#include "../scene/render/polar-detail.hpp"
};
using Fine=Horizon::Fine;
static std::vector<Fine::Knot> unpack(const Fine::Strip& strip){
    std::vector<Fine::Knot> out;
    auto& p=strip.points;
    for(size_t i=p.size();i>0;){
        out.push_back(Fine::End::read(&p[i-1]));
        i-=p[i-1].starts()?3u:1u;
    }
    std::reverse(out.begin(),out.end());
    return out;
}
static bool same(const Fine::Knot& a,const Fine::Knot& b){
    return a.t0==b.t0&&a.t1==b.t1&&a.y0==b.y0&&a.y1==b.y1;
}
struct Rail {
    Horizon h;
    Fine guide;
    using List=std::vector<Fine::Knot>;
    List path[16];
    Rail(int terrain,int factor,bool sliced,int stage,bool concurrent,bool cached,int pivot):
      guide(factor,cached){
        h.frame.clearance=18.f;
        h.frame.eye=h.frame.r+h.frame.level+h.frame.clearance;
        h.key.projection=.0156f/float(factor)*1.5f;
        h.pressure.type=terrain;
        h.levels=sliced?3:1;
        if(sliced){h.ends[0]=pivot;h.ends[1]=pivot+16;}
        h.ends[h.levels-1]=64;
        if(stage==1)h.key.lens.upper=-.51f;
        if(stage==2)h.key.lens.ceiling=-.49f;
        if(stage==3)h.key.lens.lower=-.58f;
        for(int i=0;i<=64;i++)h.lattice[i]=4.7f+i*.71f;
        build(concurrent);
        if(cached){
            std::vector<float> first(h.samples.get(),h.samples.get()+h.stripe*66);
            build(!concurrent);
            assert(std::equal(first.begin(),first.end(),h.samples.get()));
        }
        for(int lane=0;lane<16;lane++)for(int part=0;part<h.levels;part++){
            const auto v=unpack(guide.spine[part][lane]);
            path[lane].insert(path[lane].end(),v.begin(),v.end());
        }
    }
    void build(bool prepared){
        auto at=[&](int i){return h.samples.get()+h.stripe*i;};
        V forward(1,0,0),up(0,0,1);
        F edge=-1.f;
        _mm512_storeu_ps(at(0),edge.v);
        for(int i=1;i<=64;i++){
            F t=h.lattice[i];
            Fine::Interval c{h,guide,nullptr,forward,up,t,t,-1,-1};
            const F raw=c.midpoint(t,-.6f,-.5f);
            _mm512_storeu_ps(at(i),raw.v);
        }
        for(int part=0;part<h.levels;part++){
            int begin=h.beginAt(part),end=h.ends[part];
            if(prepared)for(int start=begin;start<=end;start+=h.blockRows)
                guide.prepare(h,h.work[part][0],0,part,start,std::min(start+h.blockRows-1,end),0,0.f,1.f,forward);
            guide.merge(h,begin,end,0,0.f,1.f,forward,edge,0,part);
            for(int i=begin;i<=end;i++){
                edge=hi(edge,F(_mm512_loadu_ps(at(i))));
                _mm512_storeu_ps(at(i),edge.v);
            }
            h.published=part;
        }
    }
};
static void compare(const Rail& a,const Rail& b){
    assert(std::equal(a.h.samples.get(),a.h.samples.get()+a.h.stripe*66,b.h.samples.get()));
    for(int lane=0;lane<16;++lane){
        const auto& A=a.path[lane];const auto& B=b.path[lane];
        assert(A.size()==B.size());
        for(size_t j=0;j<A.size();j++)assert(same(A[j],B[j]));
        auto check=[&](float y){
            auto p=a.guide.rise(a.h,lane,0,y),q=b.guide.rise(b.h,lane,0,y);
            assert(p.spoke==q.spoke&&p.lower==q.lower);
            assert((p.mark==nullptr)==(q.mark==nullptr));
            if(p.mark)assert(same(Fine::End::read(p.mark),Fine::End::read(q.mark)));
        };
        for(int j=0;j<=41;j++)check(-1.f+float(j)*.05f);
        for(const auto& item:A){check(item.y0);check(item.y1);}
    }
}
}
int main(){
    using namespace peri;
    int count=0;
    for(int terrain=0;terrain<6;++terrain)
        for(int factor:{2,16,32,64})
            for(int stage=0;stage<4;stage++){
                Rail first(terrain,factor,false,stage,false,false,0);
                for(int pivot:{8,17,31,32}){
                    Rail second(terrain,factor,true,stage,pivot%2==0,pivot<30,pivot);
                    compare(first,second);
                    count++;
                }
            }
    std::printf("Matched %d tier splits, all knots, crossings, envelopes and cached relights\n",count);
}
