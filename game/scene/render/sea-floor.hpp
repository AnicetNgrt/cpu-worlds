#pragma once
// The floor of the open sea, seen through hundreds of metres of water, is asked at a net of points over a block of the picture and read between them.
// Only where the whole block is certainly deep: every point of the net, and no island near. Elsewhere each ray asks for itself. Included from terrain.hpp within peri::geo.
namespace seafloor {
constexpr int wideX=64,wideY=32,stepX=16,stepY=8,columns=wideX/stepX+1,rows=wideY/stepY+1,parts=sizeof(Surface)/sizeof(F);
constexpr float deep=80.f;                       // metres of water over every point of the net
// How the picture lies before the eye; set by the renderer. `name` changes with every strip it draws.
struct Sight {Vec ahead,right,up;float half=0;int w=0,h=0;long long name=0;V toward(F x,F y)const{return norm(V(ahead)+V(up)*((F(float(h))-2.f*y)*half)+V(right)*((2.f*x-F(float(w)))*half));}};
inline thread_local Sight sight{};
struct Net {long long name=-1;int x=-1,y=-1;bool sure=false;alignas(64) float at[rows][columns][parts];};
#ifdef PART_GROUND
template<class Meet> __attribute__((noinline)) void cast(Net& net,const Frame& f,Meet&& meet){
    net.sure=false;static_assert(sizeof(Surface)%sizeof(F)==0);alignas(64) float x[32]{},y[32]{};for(int k=0;k<32;++k){const int q=std::min(k,rows*columns-1);x[k]=float(net.x+q%columns*stepX);y[k]=float(net.y+q/columns*stepY);}
    float alpha[32];float far=0;Vec first{},point[32];
    for(int half=1;half>=0;--half){      // the lower rows first: where they end in the sky there is no sea
        Surface s;V dp;const F a=meet(sight.toward(F(_mm512_load_ps(x+16*half)),F(_mm512_load_ps(y+16*half))),s,dp);_mm512_storeu_ps(alpha+16*half,a.v);
        alignas(64) float q[3][16];_mm512_store_ps(q[0],dp.x.v);_mm512_store_ps(q[1],dp.y.v);_mm512_store_ps(q[2],dp.z.v);const auto* from=reinterpret_cast<const float*>(&s);
        const Mask on=a>0.f;const F water=F(7790.f-f.level)-s.raw;if(any(on&((water<deep+4.f*sqrtF(hi(0.f,s.heightVariance)))|(s.lake>0.f)|(s.riverWet>0.f)|(s.riverCover>0.f)|(s.coral>0.f))))return;
        for(int k=0;k<16;++k){const int n=16*half+k;point[n]={q[0][k],q[1][k],q[2][k]};if(n<rows*columns)for(int p=0;p<parts;++p)net.at[n/columns][n%columns][p]=from[16*p+k];}
    }
    const int last=(rows-1)*columns;for(int i=0;i<columns;++i)if(!(alpha[last+i]>0.f))return;
    // Over the horizon the net goes on as in its last row under it.
    for(int j=rows-2;j>=0;--j)for(int i=0;i<columns;++i)if(!(alpha[j*columns+i]>0.f)){std::memcpy(net.at[j][i],net.at[j+1][i],sizeof net.at[j][i]);point[j*columns+i]=point[(j+1)*columns+i];}
    first=point[last+columns/2];for(int k=0;k<rows*columns;++k){const float a=point[k].x-first.x,b=point[k].y-first.y,c=point[k].z-first.z;far=std::max(far,a*a+b*b+c*c);}
    if(isles::on()){double e[3];double l=0;for(int i=0;i<3;++i)l+=f.crust.xyz[i]*f.crust.xyz[i];l=1./std::sqrt(l);const float dp[3]={first.x,first.y,first.z};for(int i=0;i<3;++i)e[i]=f.crust.xyz[i]*l+dp[i]*1.e-7;if(isles::near(e[0],e[1],e[2],std::sqrt(far)+200.))return;}
    net.sure=true;
}
// `meet(d, field, point)`: today's rules for the rays d; returns their share of ground.
template<class Meet> inline bool read(const Frame& f,V d,int x,int y,Surface& to,Meet&& meet){
    const Sight& s=sight;if(f.id!=0||x<0||y<0||(x&15)||!(s.half>0.f))return false;
    static thread_local Net net;const int bx=x&~(wideX-1),by=y&~(wideY-1);
    if(net.name!=s.name||net.x!=bx||net.y!=by){net.name=s.name;net.x=bx;net.y=by;cast(net,f,meet);}
    if(!net.sure)return false;
    const F lane=_mm512_setr_ps(.5f,1.5f,2.5f,3.5f,4.5f,5.5f,6.5f,7.5f,8.5f,9.5f,10.5f,11.5f,12.5f,13.5f,14.5f,15.5f);
    {const V same=s.toward(F(float(x))+lane,F(y+.5f))-d;if(any(dot(same,same)>1.e-8f))return false;}      // another world's eye
    const int i=(x-bx)/stepX,j=(y-by)/stepY;const float v=(y-by+.5f)/stepY-j;const F u=lane*(1.f/stepX);auto* out=reinterpret_cast<F*>(&to);
    for(int p=0;p<parts;++p){const float a=net.at[j][i][p]+(net.at[j+1][i][p]-net.at[j][i][p])*v,b=net.at[j][i+1][p]+(net.at[j+1][i+1][p]-net.at[j][i+1][p])*v;out[p]=F(a)+F(b-a)*u;}
    return true;
}
#endif
}
