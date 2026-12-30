#pragma once
#include "maps.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace peri::meter {
// Give subdued gradients a stationary, zero-mean rounding threshold.
// Assign ranks on a torus by taking the most clustered point then the
// largest void. The two halves are complements around middle grey.
// Every tiled detector sees one immutable threshold at an address.
struct NightPlate {
    static int mode(){
        static const int value=[](){
            const char* p="3";
            return p&&p[0]>='1'&&p[0]<='3'&&!p[1]?p[0]-'0':0;
        }();
        return value;
    }
    static const float* table(){
        constexpr int N=16,L=N*N;
        struct Sheet {
            alignas(64) float t[32*48];
            Sheet(){
                int on[L]{},key[L]{},sum[L]{},order[L]{};
                unsigned h=78234721u;
                for(int i=0;i<L;++i){
                    h^=h<<13;h^=h>>17;h^=h<<5;
                    const int j=int(h%unsigned(i+1));
                    key[i]=key[j];key[j]=i;
                }
                // Addition and removal visit the identical square. No
                // floating recurrence or architecture-dependent ordering.
                auto scatter=[&](int i,int s){
                    static constexpr int k[]={256,200,95,28,5,1};
                    on[i]+=s;
                    for(int v=-5;v<=5;++v){
                        const int row=((i/N+v)&(N-1))*N;
                        for(int u=-5;u<=5;++u)
                            sum[row+((i+u)&(N-1))]+=s*k[std::abs(v)]*k[std::abs(u)];
                    }
                };
                auto select=[&](int which){
                    int best=-1,cost=0;
                    for(int j=0;j<L;++j){
                        const int i=key[j],c=which?-sum[i]:sum[i];
                        if(on[i]==which&&(best<0||c<cost)){best=i;cost=c;}
                    }
                    return best;
                };
                for(int i=0;i<L/2;++i)scatter(key[i],1);
                for(int pass=0;pass<L;++pass){
                    const int cluster=select(1);scatter(cluster,-1);
                    const int gap=select(0);scatter(gap,1);
                    if(gap==cluster)break;
                }
                for(int j=L/2;j-->0;){order[j]=select(1);scatter(order[j],-1);}
                for(int j=0;j<L/2;++j)scatter(order[j],1);
                for(int j=L/2;j<L;++j){order[j]=select(0);scatter(order[j],1);}
                // Give one chroma footprint a single rounding rank.
                // All four luminances remain independently sampled.
                for(int j=0;j<L;++j){
                    int q=2*((order[j]/N)*48+order[j]%N);
                    t[q]=t[q+1]=t[q+48]=t[q+49]=((j+.5f)/L-.5f)*(1.f/255.f);
                }
                for(int v=0;v<32;++v)for(int j=0;j<16;++j)t[v*48+32+j]=t[v*48+j];
            }
        };
        static const Sheet sheet;
        return sheet.t;
    }
    static float openness(float gain,float terrain){
        const float u=std::min(1.f,std::max(0.f,(gain-1.f)*.53f));
        return terrain*(u*u*(3.f-2.f*u));
    }
    struct Readout {
        // These are detector state, independent of the ray, tile or
        // active player. Resolve once after integrating the aperture.
        const float* offsets=nullptr;
        // One multiplier of the exposure for the entire view. The
        // diffuse meter is normalized to the open daylight reference.
        // Taper over the darkest 1/20 of that range, with zero slope
        // at both ends. At most 1.17 stops, before the film shoulder.
        float exposure=1.f;
        void meter(float gain,float flux){
            const float u=std::clamp(1.f-20.f*flux,0.f,1.f);
            exposure=1.f+1.25f*openness(gain,coverage)*u*u*(3.f-2.f*u);
        }
        float coverage=0.f,amplitude=0.f;
        inline void prepare(float gain,float flux,float active){
            coverage=0.f;amplitude=0.f;offsets=nullptr;exposure=1.f;
            if(!(active>0.f))return;
            const int selection=mode();
            if((selection==1||selection==2)&&flux<1.55f)coverage=active;
            meter(gain,flux);
            if(selection>=2){
                const float u=std::clamp(1.55f-flux,0.f,1.f);
                amplitude=openness(gain,active)*.72f*(u*u*(3.f-2.f*u));
                if(amplitude>0.f)offsets=table();
            }
        }
        inline V grain(V developed,int x,int y)const{
            if(!offsets)return developed;
            F amount=smooth(.28f,.04f,maxComp(developed))*amplitude;
            F threshold;
            std::memcpy(&threshold,offsets+48*(y&31)+(x&31),sizeof(F));
            F q=threshold*amount;
            return V(developed.x+q,developed.y+q,developed.z+q);
        }
    };
};
}
