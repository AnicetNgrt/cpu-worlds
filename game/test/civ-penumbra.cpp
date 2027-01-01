#include "../scene/render/civ-penumbra.hpp"
#include <cassert>
#include <cstdio>

namespace {
constexpr int N=16;
struct alignas(64) Probe {double o[3][N];float d[3][N],far[N];};
struct Trial {
    Probe p{};
    float live[N]{},value[N]{},out[N+1]{};
    int calls=0;
    unsigned seen=0;
    Trial(double step=.005){
        for(int i=0;i<N;++i){
            const double x=i*step,l=std::hypot(5.,x);
            p.o[0][i]=42710+x;
            p.d[0][i]=float(-x/l);
            p.d[1][i]=float(5./l);
            p.far[i]=float(l);
            live[i]=1;
            value[i]=float(i)/64;
        }
    }
    void run(int n=N,int lamp=7,float radius=.025f){
        const auto original=p;
        out[n]=-99;
        civ::penumbra::resolve<N>(p,radius,n,live,lamp,out,[&](const Probe& q,const float* use,float* result){
            assert(++calls<=2);
            for(int i=0;i<n;++i){
                result[i]=0;
                if(use[i]==0){assert(q.far[i]==0);continue;}
                assert(use[i]==live[i]&&q.far[i]==p.far[i]);
                for(int k=0;k<3;++k)assert(q.o[k][i]==p.o[k][i]&&q.d[k][i]==p.d[k][i]);
                assert(!(seen>>i&1));seen|=1u<<i;
                result[i]=value[i];
            }
        });
        assert(out[n]==-99&&std::memcmp(&p,&original,sizeof p)==0);
        for(int i=0;i<n;++i)assert(out[i]==(live[i]==0?0:value[i]));
    }
};

void gaps(){
    for(int n=1;n<=N;++n)for(unsigned mask=0;mask<(1u<<n);++mask){
        Trial t;
        for(int i=0;i<n;++i)if(!(mask>>i&1))t.live[i]=t.p.far[i]=0;
        t.run(n);
        assert(t.calls==1&&!(t.seen&~mask));
        const unsigned ends=mask&~((mask>>1)&(mask<<1));
        assert((ends&t.seen)==ends);
    }
}
void boundaries(){
    Trial plane;plane.run();
    assert(plane.seen==0x9111&&plane.calls==1);
    Trial ridge;ridge.value[4]=1;ridge.run();
    assert((ridge.seen&0x1ff)==0x1ff&&ridge.calls==2);
    Trial unknown;unknown.value[8]=-1;unknown.run();
    assert((unknown.seen&0x1ff0)==0x1ff0&&unknown.calls==2);
    Trial bend;bend.p.o[2][2]=.04;
    bend.run(5);assert(bend.seen==31);
    Trial aim;aim.p.d[2][2]=.001f;
    aim.run(5);assert(aim.seen==31);
    Trial wide(.007);wide.run();assert(wide.seen==65535);
    Trial mixed;mixed.live[2]=.85f;mixed.run(5);assert(mixed.seen==31);
    Trial point;for(float& l:point.live)l=.5f;
    point.run();assert(point.seen==65535);
    Trial movers;movers.live[14]=-.5f;movers.run();assert(movers.seen==65535);
    Trial key;key.run(N,-1);assert(key.seen==65535);
    Trial zero;zero.run(N,1,0);assert(zero.seen==65535);
}
}
int main(){
    gaps();boundaries();
    std::puts("Lamp spans, gaps, discontinuities and repeat rays passed");
}
