#pragma once
#include "habitat-rays.hpp"
#include <atomic>
#include <memory>

// A small object may not cross any of the four world-surface grid rays.
// Its fallback is an irradiance volume, evaluated lazily from the same
// scene. Do not copy a single scalar sky term onto the whole object.
// The six lobes contain a *change* from unoccluded sky. A free volume
// therefore contributes exactly zero, including at a change of scale.
namespace peri::yard::paths {
struct Shelter {
    struct Axis {
        Vec change;
        float range,square;
    };
    struct Probe { Axis side[6]; };
    struct Gate {std::atomic<uint64_t> tag{0};};
    static constexpr int bins=8192,lanes=int(sizeof(F)/4);
    static_assert(lanes==8||lanes==16);
    std::unique_ptr<Probe[]> data;
    std::unique_ptr<Gate[]> gates;
    static int mode(){
        static const int m=[](){
            const char* p=std::getenv("PERI_HABITAT_SHELTER");
            return p?std::atoi(p):1;
        }();
        return m;
    }
    void prepare(){
        if(!mode())return;
        data.reset(new Probe[bins]);
        gates=std::make_unique<Gate[]>(bins);
    }
    // A Fibonacci sphere independent of lane width, paired by antipode.
    // Order nearby directions together so the BVH descends fewer boxes.
    static constexpr int samples=32;
    struct Sphere {
        V block[samples/lanes];
        Sphere(){
            struct Direction{float v[3];};
            Direction d[samples];
            for(int i=0;i<samples/2;i++){
                double t=(2.*i+1.)/samples,k=std::sqrt(1.-t*t),a=(i+1.317)*2.399963229728653;
                int j=2*i;
                d[j]={{float(k*std::cos(a)),float(t),float(k*std::sin(a))}};
                for(int u=0;u<3;u++)d[j+1].v[u]=-d[j].v[u];
            }
            auto key=[](Direction p){
                return 4*(p.v[0]<0)+2*(p.v[1]<0)+(p.v[2]<0);
            };
            std::stable_sort(d,d+samples,[&](Direction p,Direction q){return key(p)<key(q);});
            for(int i=0;i<samples;i++){
                auto& b=block[i/lanes];
                b.x.v[i%lanes]=d[i].v[0];b.y.v[i%lanes]=d[i].v[1];b.z.v[i%lanes]=d[i].v[2];
            }
        }
    };
    template<class Field,class Next>
    __attribute__((noinline)) void build(Probe& probe,V eye,float spacing,
                           const Scene& scene,const Field& light,Next& receiver)const{
        static const Sphere sphere;
        struct Sum {
            Pt sky{},loss{},returning{};
            double weight=0,first=0,second=0;
        };
        Sum sums[6];
        constexpr float depth=106.f;
        for(auto d:sphere.block){
            Surface ray(depth);
            F density=scene.diffuse(ray,eye,d);
            V sky=light.lookup(d),incoming(0);
            auto struck=(ray.skin>0);
            F factor=mask((1-density)*smooth(depth,.76f*depth,ray.t),struck);
            if(any(struck)){
                V point=eye+d*mask(ray.t,struck);
                F width=.0024f+ray.t*.055f;
                F visibility=scene.visibility(point,unitOrZero(ray.n),width);
                incoming=receive<true>(receiver,scene,ray,d,width,visibility,point);
                incoming=incoming*(1/(1+hi(0,maxComp(incoming)-1.87f)*.51f));
            }
            auto lane=[](V v,int i){return Pt{v.x.v[i],v.y.v[i],v.z.v[i]};};
            for(int j=0;j<lanes;j++){
                float direction[3]{d.x.v[j],d.y.v[j],d.z.v[j]};
                double f=factor.v[j],reach=std::clamp(double(ray.t.v[j]/spacing),0.,1.93);
                auto ambient=lane(sky,j);
                for(int u=0;u<3;u++){
                    double w=std::abs(direction[u]);
                    auto& s=sums[2*u+(direction[u]<0)];
                    s.weight+=w;s.first+=w*reach;s.second+=w*reach*reach;
                    s.sky=s.sky+ambient*w;
                    if(f>0){
                        s.loss=s.loss+ambient*(f*w);
                        s.returning=s.returning+lane(incoming,j)*(f*w);
                    }
                }
            }
        }
        for(int i=0;i<6;i++){
            const Sum& s=sums[i];
            auto& out=probe.side[i];
            double k=1./s.weight;
            float m=i%2?-1.f:1.f;
            V d=i<2?V(m,0,0):i<4?V(0,m,0):V(0,0,m);
            auto base=light.ambient(d);
            auto diff=[&](float a,double sky,double loss,double arrival){
                return float(k*arrival-a*std::clamp(loss/std::max(sky,1.e-7),0.,1.));
            };
            out.change=Vec{diff(base.x.v[0],s.sky.x,s.loss.x,s.returning.x),
                           diff(base.y.v[0],s.sky.y,s.loss.y,s.returning.y),
                           diff(base.z.v[0],s.sky.z,s.loss.z,s.returning.z)};
            out.range=float(s.first*k);out.square=float(s.second*k);
        }
    }
    template<class Field,class Next>
    inline const Probe& locate(Probe& spare,int i,int j,int k,int power,V ref,
                            const Scene& scene,const Field& light,Next& receiver)const{
        uint64_t key=uint64_t(unsigned(i)&0x7ffffu)|(uint64_t(unsigned(j)&0x7ffffu)<<19)
                     |(uint64_t(unsigned(k)&0x7ffffu)<<38)|(uint64_t(power+8)<<57);
        uint64_t h=key*0x9e3779b97f4a7c15ull;
        h^=h>>30;h*=0xbf58476d1ce4e5b9ull;h^=h>>26;
        uint64_t ready=key|(uint64_t(1)<<63);
        float spacing=float(1<<power);
        auto bake=[&](Probe& p){
            build(p,ref+V(float(i),float(j),float(k))*spacing,spacing,scene,light,receiver);
        };
        for(unsigned q=0;q<14;q++){
            unsigned slot=(h+q)&(bins-1);
            auto& gate=gates[slot].tag;
            auto current=gate.load(std::memory_order_acquire);
            if(!current&&gate.compare_exchange_strong(current,key,std::memory_order_acq_rel)){
                bake(data[slot]);gate.store(ready,std::memory_order_release);
                return data[slot];
            }
            if(current==ready)return data[slot];
            if(current==key){
                for(int wait=0;wait<72;wait++){
                    _mm_pause();
                    if(gate.load(std::memory_order_acquire)==ready)return data[slot];
                }
                break;
            }
        }
        bake(spare);
        return spare;
    }
    // A leaf is a thin interface. Both sides share a position, eight
    // interpolation taps and their visibility moments. Keep two lobes:
    // transmission sees the opposite hemisphere of the same volume.
    template<class Field,class Next>
    __attribute__((noinline)) void tissue(V p,V n,F need,V ref,const Scene& scene,const Field& light,
                                    Next& receiver,int power,V& front,V& back)const{
        float spacing=float(1<<power);
        V local=(p-ref)*(1.f/spacing);
        auto active=(need>.0001f)&(maxComp(absV(local))<262141.f);
        local=sel(active,local,V(0));
        V base(floorF(local.x),floorF(local.y),floorF(local.z));
        V f=local-base,facing(0),behind(0);
        F forward=0,reverse=0;
        auto bits=umbra::Table::bits;
        unsigned pending=bits(active);
        while(pending){
            int lane=__builtin_ctz(pending);
            int i=int(base.x.v[lane]),j=int(base.y.v[lane]),k=int(base.z.v[lane]);
            auto selected=active&(absF(base.x-float(i))<.5f)&(absF(base.y-float(j))<.5f)&(absF(base.z-float(k))<.5f);
            pending&=~bits(selected);
            for(unsigned q=0;q<8;q++){
                int a=q&1,b=(q>>1)&1,c=q>>2;
                V delta=V(float(a),float(b),float(c))-f;
                F w=mask((a?f.x:1-f.x)*(b?f.y:1-f.y)*(c?f.z:1-f.z),selected);
                if(!any(w>1.e-6f))continue;
                Probe spare;
                const auto& cell=locate(spare,i+a,j+b,k+c,power,ref,scene,light,receiver);
                F mean=0,second=0;
                V sunward(0),inward(0);
                auto axis=[&](F value,F d,int index){
                    const Axis& plus=cell.side[index];
                    const Axis& minus=cell.side[index+1];
                    V lo(minus.change),hi(plus.change);
                    sunward=sunward+sel(value>0,hi,lo)*sq(value);
                    inward=inward+sel(value>0,lo,hi)*sq(value);
                    mean=mean+sq(d)*sel(d<0,F(plus.range),F(minus.range));
                    second=second+sq(d)*sel(d<0,F(plus.square),F(minus.square));
                };
                axis(n.x,delta.x,0);axis(n.y,delta.y,2);axis(n.z,delta.z,4);
                F length2=hi(.00001f,dot(delta,delta));
                mean=mean/length2;second=second/length2;
                F variance=hi(.018f,second-sq(mean));
                F transfer=variance/(variance+sq(hi(0,sqrtF(length2)-mean)));
                w=w*transfer*transfer;
                F tilt=dot(delta,n);
                F lo=w*smooth(-.52f,.14f,tilt),hi=w*smooth(-.52f,.14f,-tilt);
                facing=facing+sunward*lo;behind=behind+inward*hi;
                forward=forward+lo;reverse=reverse+hi;
            }
        }
        front=facing*(need/hi(.03125f,forward));
        back=behind*(need/hi(.03125f,reverse));
    }
    template<class Field,class Next>
    __attribute__((noinline)) V gather(V p,V n,F need,V ref,const Scene& scene,const Field& light,
                                    Next& receiver,int power)const{
        float spacing=float(1<<power);
        V local=(p-ref)*(1.f/spacing)+n*.186f;
        auto active=(need>.0001f)&(maxComp(absV(local))<262141.f);
        local=sel(active,local,V(0));
        V base(floorF(local.x),floorF(local.y),floorF(local.z));
        V f=local-base,out(0);
        F norm(0);
        auto bits=umbra::Table::bits;
        unsigned pending=bits(active);
        while(pending){
            int lane=__builtin_ctz(pending);
            int i=int(base.x.v[lane]),j=int(base.y.v[lane]),k=int(base.z.v[lane]);
            auto selected=active&(absF(base.x-float(i))<.5f)&(absF(base.y-float(j))<.5f)&(absF(base.z-float(k))<.5f);
            pending&=~bits(selected);
            for(unsigned q=0;q<8;q++){
                int a=q&1,b=(q>>1)&1,c=q>>2;
                V delta=V(float(a),float(b),float(c))-f;
                F w=mask((a?f.x:1-f.x)*(b?f.y:1-f.y)*(c?f.z:1-f.z),selected);
                w=w*smooth(-.52f,.14f,dot(delta,n));
                if(!any(w>1.e-6f))continue;
                Probe spare;
                const auto& cell=locate(spare,i+a,j+b,k+c,power,ref,scene,light,receiver);
                auto axis=[&](F value,int index){
                    V front(cell.side[index].change),back(cell.side[index+1].change);
                    return sel(value>0,front,back)*sq(value);
                };
                V difference=axis(n.x,0)+axis(n.y,2)+axis(n.z,4);
                F mean=0,second=0;
                auto moments=[&](F value,int index){
                    const Axis& plus=cell.side[index];
                    const Axis& minus=cell.side[index+1];
                    mean=mean+sq(value)*sel(value<0,F(plus.range),F(minus.range));
                    second=second+sq(value)*sel(value<0,F(plus.square),F(minus.square));
                };
                moments(delta.x,0);moments(delta.y,2);moments(delta.z,4);
                F length2=hi(.00001f,dot(delta,delta));
                mean=mean/length2;second=second/length2;
                F variance=hi(.018f,second-sq(mean));
                F transfer=variance/(variance+sq(hi(0,sqrtF(length2)-mean)));
                w=w*transfer*transfer;
                out=out+difference*w;norm=norm+w;
            }
        }
        return out*(need/hi(.03125f,norm));
    }
};
}
