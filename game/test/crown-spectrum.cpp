// Build with game.build.SCENE from game/scene plus -DPART_ALL -O1,
// -ffunction-sections -fdata-sections -Wl,--gc-sections. Run with
// the same game data and resolved environment as the drawing worker.
// Compare the measured transfer with direct terminal colours on the same aperture.
#include "core.h"
#include "terrain.hpp"
#include "habitat-window.hpp"
#include "aurelia.hpp"
#include "iris.hpp"
#include "ring-path.hpp"
#include "bounds.hpp"
#include "garden.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>

// The native unit fixture runs a wilderness patch without the optional
// city dynamic library. Full-frame tests keep the published city index.
namespace civcity {
bool ready(){return false;}
bool placeAt(int,int&,double(&)[3],double&){return false;}
}
int main(){
    using namespace peri;
    using Stand=geo::Garden::Sward;
    auto now=[](){return std::chrono::steady_clock::now();};
    const auto t0=now();
    using Source=geo::Garden;
    double worst=0.,interpolation=0.;
    unsigned long long probes=0;
    for(int k=0;k<Stand::variants;k++){
        Stand plant{};
        plant.grow(k);
        const auto frac=plant.field.projected,alpha=plant.field.packing;
        std::printf("form %2d culms %4d projected %.6f packing %.6f\n",k,plant.count,frac,alpha);
        assert(frac>0.f&&alpha>0.f);
        const Vec ink{.143f,.37f,.207f};
        const bool field=k%3!=1;
        const float tone=float((7*k)%33)/32.f;
        const float other=float((3*k)%32+.5f)/32.f;
        Vec mean{},slope{},off{},offSlope{};
        plant.field.response(ink,tone,field,mean,slope);
        plant.field.response(ink,other,field,off,offSlope);
        double total[2][3]{},sum=0.;
        unsigned one=~0u;
        for(int i=0;i<16;i++){
            const float up=(i+.5f)/16.f,flat=std::sqrt(1.f-up*up),a=2.39996323f*i;
            Stand::Projection measure({flat*std::cos(a),up,flat*std::sin(a)});
            for(int j=0;j<plant.count;j++){
                const auto& q=plant.culms[j];
                const float width=Stand::fibre()?std::clamp(q.width,.0015f,.005f):q.width;
                Stand::terminals(q.base,q.knee,q.arch,q.tip,q.across,width,[&](Vec p,Vec t,Vec side,float l,float r,int joint,Vec d0,Vec d1,float swell){
                    Source::curvedBands(p,t,l,r,{}, {},0.f,1.f,d0,d1,1.f,1.f,swell,
                        [&](Vec a,Vec b,float left,float right,Vec,Vec,float u,float du,auto...){
                            measure.emit(a,b,side,left,right,unsigned(3*j+joint),u,du);
                        });
                });
            }
            for(const auto& hit:measure.witness)if(hit.key!=~0u){
                const auto index=hit.key/3,band=hit.key%3;
                if(band&&one==~0u)one=index;
                for(int s=0;s<2;s++){
                    Vec joints[4];
                    plant.field.colours(plant.culms[index],ink,s?other:tone,field,joints);
                    const auto v=Source::blend(joints[band],joints[band+1],hit.u);
                    total[s][0]+=double(v.x)*v.x;
                    total[s][1]+=double(v.y)*v.y;
                    total[s][2]+=double(v.z)*v.z;
                }
                ++probes;
                sum+=1.;
            }
        }
        assert(sum>0.&&one!=~0u);
        for(int s=0;s<2;s++){
            const auto v=s?off:mean;
            const auto reference=total[s];
            const double error=std::max({std::abs(v.x-reference[0]/sum),std::abs(v.y-reference[1]/sum),std::abs(v.z-reference[2]/sum)});
            if(s)interpolation=std::max(interpolation,error);else worst=std::max(worst,error);
        }
        const float old=plant.culms[one].tone;
        plant.culms[one].tone+=.51f;
        plant.observe();
        Vec q{},dq{};
        plant.field.response(ink,tone,field,q,dq);
        assert(q.x!=mean.x||q.y!=mean.y||q.z!=mean.z);
        assert(plant.field.projected==frac);
        plant.culms[one].tone=old;
        int n=plant.count;
        plant.count=n/2;
        plant.observe();
        assert(plant.field.projected<frac&&plant.field.packing<alpha);
        plant.count=0;
        plant.observe();
        assert(plant.field.projected==0.f&&plant.field.packing==0.f);
        plant.field.response(ink,tone,field,q,dq);
        assert(q.x==0.f&&q.y==0.f&&q.z==0.f);
        plant.count=n;
        plant.observe();
        assert(plant.field.projected==frac&&plant.field.packing==alpha);
        plant.field.response(ink,tone,field,q,dq);
        assert(q.x==mean.x&&q.y==mean.y&&q.z==mean.z);
    }
    std::printf("terminal touches %llu maximum absolute error %.6g, midpoint %.6g\n",probes,worst,interpolation);
    assert(worst<2.e-6&&interpolation<.0005);
    const auto t1=now();
    std::printf("all crown round trips %.5g s\n",std::chrono::duration<double>(t1-t0).count());
}
