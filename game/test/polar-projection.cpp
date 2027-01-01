// On x86-64-v4
// c++ -std=c++17 -O2 -march=x86-64-v4 game/test/polar-projection.cpp -o /tmp/polar-projection && /tmp/polar-projection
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
#include <limits>
#include <mutex>
#include <vector>
#include <cassert>
struct Vec {float x,y,z;};
#include "../scene/render/simd.hpp"

// Exercise the real refinement, envelope and strip builder on analytic
// heights. No planet assets or previous-frame state are used in this test.
namespace peri {
struct Horizon {
    static constexpr int lanes=16,blockRows=32,steps=64,groups=2,tiers=1;
    static constexpr int stripe=groups*lanes,spokes=stripe;
    static bool fineRidges(){return true;}
    struct Frame {
        int id=0;
        float low=-1.38f,clearance=125.f,level=7790.f,r=1.e7f,eye=r+level+clearance;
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
        F sampleBed(const Frame&,V,F,F)const{return 0.f;}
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
    int levels=1,firstSample=0;
    float lattice[(steps+1)*6]{};
    F nativeEdge[groups]{};
    std::unique_ptr<float[]> samples{new float[stripe*(steps+2)]{}};
    static F gather(const float* t,F ix){return _mm512_i32gather_ps(toI(ix),t,4);}
    static F extent(F radius){return radius;}
    static int beginAt(int){return 0;}
    bool continues(int)const{return false;}
    void ready(int,int)const{std::abort();}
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
static void testEndpoints(){
    Horizon h;
    Fine data(16,false);
    auto& strip=data.spine[0][0];
    // Zero distance still needs a restart marker. Otherwise the next
    // pop would strand the two auxiliary entries in an empty strip.
    strip.append({-.25f,.125f,0.f,0.f});
    assert(strip.back().y0==-.25f&&strip.back().t1==0.f);
    strip.pop();
    assert(strip.points.empty());
    std::vector<Fine::Knot> input;
    float t=.1f,y=-.82f;
    for(int k=0;k<8192;++k){
        float x=t+(k%53==0?1.f:0.f),v=y-(k%37==0?.01f:0.f);
        Fine::Knot point{v,y+.00015f,x,x+.03125f};
        input.push_back(point);strip.append(point);
        y=point.y1;t=point.t1;
    }
    assert(strip.points.size()*sizeof(Fine::End)<input.size()*sizeof(Fine::Knot)*.56);
    auto copy=unpack(strip);
    assert(copy.size()==input.size());
    assert(!std::memcmp(copy.data(),input.data(),copy.size()*sizeof(Fine::Knot)));
    for(size_t k=0;k<input.size();++k)for(float at:{input[k].y1,std::nextafter(input[k].y1,-1.f)}){
        auto strike=data.rise(h,0,0,at);
        size_t expected=k+(at==input[k].y1);
        assert(strike.lower==(expected?input[expected-1].y1:-2.f));
        if(expected==input.size()){assert(!strike.mark);continue;}
        assert(strike.mark);
        auto line=Fine::End::read(strike.mark);
        assert(!std::memcmp(&line,&input[expected],sizeof(line)));
    }
    for(size_t i=input.size();i>0;--i){
        auto line=strip.back();
        assert(!std::memcmp(&line,&input[i-1],sizeof(line)));
        strip.pop();
    }
    assert(strip.points.empty());
    // Simulate a handoff and a subsequent extension of its first chord.
    strip.append({.25f,.5f,6.f,10.f});
    strip.low=0;strip.high=1;
    strip.save({.5f,.75f,10.f,14.f},.001f);
    assert(strip.points.size()==3&&strip.back().t0==6.f&&strip.back().t1==14.f);
    std::printf("Matched %zu ordered contacts, restart boundaries and exact endpoints\n",input.size()*2);
}
static void checkArc(int form,double r,double h,float pitch,int n){
    Fine::Strip strip;
    std::vector<Fine::Knot> source;
    const float tolerance=.072f*pitch;
    auto angle=[&](double t){
        const double sag=-t*t/(r+std::sqrt(r*r-t*t));
        double gap=sag-h;
        if(form==1)gap+=.017*h*std::sin(12.*std::log(t/h));
        if(form==2)gap+=.003*h*std::sin(31.*t/std::sqrt(r*h));
        return float(gap/std::sqrt(t*t+gap*gap));
    };
    float t0=float(.45*h),y0=angle(t0);
    int gaps=0;
    for(int k=1;k<=n;k++){
        const double u=double(k)/n;
        const float t1=float(.45*h*std::pow(.985*std::sqrt(2.*r*h)/(.45*h),u));
        const float y1=angle(t1);
        if(k%467!=0&&y1>y0){
            Fine::Knot mark{y0,y1,t0,t1};
            strip.save(mark,tolerance);
            source.push_back(mark);
        }else ++gaps;
        y0=y1;t0=t1;
    }
    auto knots=unpack(strip);assert(gaps>0&&knots.size()<source.size());
    const double eps=std::numeric_limits<float>::epsilon();
    size_t i=0;
    for(auto line:knots){
        assert(i<source.size());
        assert(source[i].y0==line.y0&&source[i].t0==line.t0);
        const double d=double(line.t1)-line.t0,g=double(line.y1)-line.y0;
        assert(d>0.&&g>0.);
        for(;;){
            const auto& knot=source[i];
            const double elevation=line.y0+g*((double(knot.t1)-line.t0)/d);
            const double radius=line.t0+d*((double(knot.y1)-line.y0)/g);
            assert(std::abs(elevation-knot.y1)<=tolerance+eps*8.);
            assert(std::abs(radius-knot.t1)<=double(knot.t1)*(.25*tolerance+eps*8.));
            ++i;
            if(knot.t1==line.t1){assert(knot.y1==line.y1);break;}
            assert(i<source.size());
            assert(source[i].t0==knot.t1&&source[i].y0==knot.y1);
        }
    }
    assert(i==source.size());
}

static void crossing(){
    Horizon h;
    h.frame.level=h.frame.clearance=0.f;
    h.key.projection=.00252f;
    Fine data(16,false);
    auto side=[&](int i,float x){
        data.spine[0][i].points.clear();
        data.spine[0][i].append({-.01f,.01f,x-1.f,x+1.f});
    };
    auto guessAt=[&](F w){
        F a=990.f,b=1010.f,x=1000.f,fall=.4f,rank=.5f;
        data.contact(h,0,F(0),F(1),w,F(0),F(1),F(1),a,b,x,fall,F(1),rank);
        return x;
    };
    F w;
    const float weights[]={0,.0001f,.01f,.0625f,.125f,.1875f,.249f,.25f,.251f,.49f,.4999f,.5f,.5001f,.75f,.999f,1.f};
    for(int i=0;i<16;++i)w.v[i]=weights[i];
    // Two distant ridges can interpolate to the interval centre even
    // though neither belongs to this part of the ray.
    side(0,400.f);side(1,1600.f);
    auto x=guessAt(w);
    for(int i=0;i<16;++i)assert(x.v[i]==1000.f);
    side(0,400.f);side(1,1005.f);
    x=guessAt(w);
    side(0,1005.f);side(1,400.f);
    auto mirror=guessAt(1.f-w);
    for(int i=0;i<16;++i){
        double t=std::min(1.,4.*weights[i]);
        assert(std::abs(x.v[i]-(1000.+5.*t*t*(3.-2.*t)))<.001);
        assert(std::abs(x.v[i]-mirror.v[i])<.001f);
    }
    // A genuinely connected surface remains continuously interpolated.
    side(0,995.f);side(1,1005.f);
    x=guessAt(w);
    for(int i=0;i<16;++i)assert(std::abs(x.v[i]-(995.f+10.f*w.v[i]))<.001f);
}
}
int main(){
    peri::crossing();
    peri::testEndpoints();
    for(int form=0;form<3;++form)
        for(double r:{1737400.,6371000.,71492000.})
            for(double h:{2.,137.,4096.})
                for(float pitch:{.001f,.00032f,.0001f,.00003f})
                    peri::checkArc(form,r,h,pitch,4096);
    std::puts("Continuous spoke support and all 108 angular and radial chord tests passed");
}
