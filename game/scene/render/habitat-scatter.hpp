#pragma once
#include "habitat-roadglass.hpp"
#include "habitat-emitters.hpp"

namespace peri::metropolis {
// Only the weak optical wings are accumulated here. A separate chart
// per lens keeps camera projection out of the shared transport. Work
// from visible apertures in angular measure, independent of the worker
// rectangle, detector traversal order and prior frames.
struct LampScatter {
    using Pt=colonies::Pt;
    using Scene=yard::paths::Scene;
    static constexpr int grid=8,depth=6,pad=4;
    struct Level {
        int width=0,height=0;
        std::vector<Vec> light;
        void init(int w,int h,int pitch){
            width=(w+pitch-1)/pitch+2*pad+1;
            height=(h+pitch-1)/pitch+2*pad+1;
            light.assign(size_t(width)*height,Vec{});
        }
        static void add(Vec& a,Vec b,float t){
            a.x+=t*b.x;a.y+=t*b.y;a.z+=t*b.z;
        }
        // Positive cardinal weights sum to one and preserve the
        // projected centroid for every sub-pixel shift.
        static void cubic(float t,float* w){
            float s=1.f-t;
            w[0]=s*s*s*(1.f/6);w[3]=t*t*t*(1.f/6);
            w[1]=(4.f+t*t*(3*t-6.f))*(1.f/6);
            w[2]=(4.f+s*s*(3*s-6.f))*(1.f/6);
        }
        void deposit(float x,float y,float power,Vec c){
            x+=pad;y+=pad;
            if(x<1||y<1||x>=width-2||y>=height-2||power<=0)return;
            int a=int(x),b=int(y);
            float u[4],v[4];
            cubic(x-a,u);cubic(y-b,v);
            for(int j=0;j<4;j++){
                Vec* row=light.data()+(b+j-1)*width+a-1;
                float t=power*v[j];
                for(int i=0;i<4;i++)add(row[i],c,u[i]*t);
            }
        }
        void fold(const Level& coarse){
            // Exact dyadic subdivision of the tent reconstruction.
            for(int j=0;j<height;j++){
                int y=(j+pad)>>1;
                const Vec* p=coarse.light.data()+coarse.width*y;
                Vec* q=light.data()+j*width;
                for(int i=0;i<width;i++){
                    int x=(i+pad)>>1;
                    float t=(i&1)?.5f:1.f;
                    t*=j&1?.5f:1.f;
                    add(q[i],p[x],t);
                    if(i&1)add(q[i],p[x+1],t);
                    if(j&1){
                        add(q[i],p[x+coarse.width],t);
                        if(i&1)add(q[i],p[x+coarse.width+1],t);
                    }
                }
            }
        }
    };
    Level field;
    // The solar disc uses four normalized Moffat wings. For a finite
    // lamp accumulate their positive scale mixture on a dyadic mesh:
    // a^2/(pi*(a^2+r^2)^2) = integral exp(-t) G(a/sqrt(2t)) dt.
    // Cubic deposition followed by tent reconstruction has variance
    // pitch^2/2. Keep the two tail bins so no power is created or lost.
    static void spectrum(float pixels,float* w){
        float prior=0.f;
        for(int i=0;i<depth-1;i++){
            float s=pixels/float(grid<<i);
            auto P=[&](float a){return std::exp(-.5f*(s*a)*(s*a));};
            float level=.000118f*P(.003f)+.000280f*P(.012f)+
                        .000120f*P(.061f)+.000024f*P(.155f);
            w[i]=level-prior;prior=level;
        }
        w[depth-1]=std::max(0.f,RoadGlass::scatter-prior);
    }
    void prepare(int w,int h,double zoom,Pt right,Pt up,Pt front,
                 const Lanterns& bank,const Scene& scene){
        if(!scene.ready())return;
        constexpr int lanes=sizeof(F)/4;
        std::array<Level,depth> atlas;
        auto point=[](Vec v){return Pt{v.x,v.y,v.z};};
        float reachX=float((.5*w+512)/zoom),reachY=float((.5*h+512)/zoom);
        for(const auto& l:bank.bulbs){
            if(!l.road||l.half<=0||l.breadth<=0)continue;
            Pt n=point(l.normal),a=point(l.tangent),b=a.cp(n);
            Pt centre=point(l.at)+n*l.depth;
            float radius=l.half+l.breadth;
            float z=float(centre.dp(front));
            if(z+radius<.01f||std::abs(centre.dp(right))>reachX*(z+radius)+radius||
               std::abs(centre.dp(up))>reachY*(z+radius)+radius)continue;
            float range=float(centre.size());
            if(range>72.f+radius||-centre.dp(n)<.105*(range-radius))continue;
            float pixels=float(zoom)/std::max(.157f,z);
            int nx=std::clamp(2+int(l.half*pixels*.52f),3,44);
            int ny=std::clamp(2+int(l.breadth*pixels*.52f),3,44);
            int count=nx*ny;
            float weights[depth];
            float angular=pixels*range;
            spectrum(angular*std::sqrt(std::max(1.f,range/std::max(.157f,z))),weights);
            for(int k=0;k<count;k+=lanes){
                F u,v;
                for(int j=0;j<lanes;j++){
                    int m=std::min(count-1,j+k);
                    u.v[j]=l.half*((2.f*(m%nx)+1)/nx-1.f);
                    v.v[j]=l.breadth*((2.f*(m/nx)+1)/ny-1.f);
                }
                V p=V(centre.f())+V(l.tangent)*u+V(b.f())*v;
                F distance=len(p);
                V d=p*(1/hi(1.e-6f,distance));
                F level=sat(-dot(d,V(l.normal))),across=-dot(d,V(l.tangent));
                F c=dot(d,V(front.f()));
                F energy=Causeway::optics(level,across)*smooth(72.f,48.f,distance);
                F t=mask(distance-.002f,(energy>0)&(c>.03f));
                if(!any(t>0))continue;
                auto sight=Lanterns::shadowOf(scene,scene.eye,d,t,Lanterns::hint(l))>0;
                F ppu=float(zoom)/hi(.025f,c);
                F amplitude=mask(energy*sq(ppu)/(hi(.00001f,sq(distance))*hi(.025f,c)),sight);
                amplitude=amplitude*(bank.exposure*RoadGlass::white/count);
                V flux=CrossBeam::power(l,level,across)*amplitude;
                F x=.5f*w+ppu*dot(d,V(right.f()));
                F y=.5f*h-ppu*dot(d,V(up.f()));
                for(int j=0;j<lanes&&k+j<count;j++){
                    if(!(amplitude.v[j]>0))continue;
                    Vec rgb{flux.x.v[j],flux.y.v[j],flux.z.v[j]};
                    if(atlas[0].light.empty())for(int i=0;i<depth;i++)atlas[i].init(w,h,grid<<i);
                    for(int i=0;i<depth;i++){
                        float pitch=float(grid<<i);
                        atlas[i].deposit(x.v[j]/pitch,y.v[j]/pitch,weights[i]/(pitch*pitch),rgb);
                    }
                }
            }
        }
        if(atlas[0].light.empty())return;
        for(int i=depth-1;i>0;i--)atlas[i-1].fold(atlas[i]);
        field=std::move(atlas[0]);
    }
    bool occupied(int x,int y)const{
        if(field.light.empty())return false;
        int stride=field.width;
        const Vec* p=field.light.data()+((y/8)+pad)*stride+x/8+pad;
        for(int i=0;i<3;i++)if(p[i].x+p[stride+i].x>0.f)return true;
        return false;
    }
    static Vec sample(Vec a,Vec b,float v){
        return {a.x+(b.x-a.x)*v,a.y+(b.y-a.y)*v,a.z+(b.z-a.z)*v};
    }
    inline void apply(V& color,int x,int y)const{
        if(field.light.empty())return;
        int stride=field.width;
        const Vec* p=field.light.data()+((y/8)+pad)*stride+x/8+pad;
        float v=((y&7)+.5f)*.125f;
        Vec a=sample(p[0],p[stride],v),b=sample(p[1],p[stride+1],v);
        Vec c=sample(p[2],p[stride+2],v);
        if(a.x+a.y+a.z+b.x+b.y+b.z+c.x+c.y+c.z<1.e-12f)return;
        static const F t=[]{
            F x;
            for(unsigned i=0;i<sizeof(F)/4;i++)x.v[i]=(i+.5f)*.125f;
            return x;
        }();
        V wing=mix(V(a),V(b),lo(t,1.f))+(V(c)-V(b))*hi(0.f,t-1.f);
        V pwr=color*color+wing;
        color=V(sqrtF(pwr.x),sqrtF(pwr.y),sqrtF(pwr.z));
    }
};
}
