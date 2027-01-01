// A source-only change has to affect every angular scale. Also cover
// folding, unequal cell areas, mixed SIMD footprints and the final root.
#include "../scene/core.h"
#include "../scene/render/directional-power.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <array>
using namespace peri;
using namespace peri::footprint;
static long checks;
void closeTo(double a,double b,double tol){
    if(!(std::abs(a-b)<=tol)){
        std::fprintf(stderr,"observed %.14g, expected %.14g after %ld checks\n",a,b,checks);
        std::abort();
    }
    checks++;
}
template<int N> void test(){
    double area=0;
    for(int y=0;y<N;y++)for(int x=0;x<N;x++){
        double a=Octahedron<N>::area(x,y);
        assert(a>0&&std::isfinite(a));
        closeTo(a,Octahedron<N>::area(y,N-1-x),0);
        area+=a;
    }
    const double sphere=4*std::acos(-1.);
    closeTo(area,sphere,1.e-10);
    int map[N*N]{};
    const int x=N/4+1,y=N/2+1;
    auto read=[&](const auto& sky,F u,F v,F levelArea){
        return sky.read(u,v,F(1.f),levelArea*(4.f/((N-1)*(N-1))));
    };
    const float u=2.f*x/(N-1)-1,v=2.f*y/(N-1)-1;
    for(int change:{0,55,147,255,1,0}){
        map[y*N+x]=change|(change<<16);
        DirectionalPower<N> sky(map);
        double light=change*change/(255.*255);
        double cell=Octahedron<N>::area(x,y);
        // Every interior parent centre is a quadrature point of its own.
        for(int s=1;s<=N;s*=2){
            const int a=(x/s)*s,b=(y/s)*s;
            double omega=0.;
            for(int j=b;j<b+s;j++)for(int i=a;i<a+s;i++)omega+=Octahedron<N>::area(i,j);
            V q=read(sky,(2.f*a+s-1)/(N-1)-1,(2.f*b+s-1)/(N-1)-1,float(s*s));
            closeTo(q.x.v[0],cell*light/omega,2.e-5*light+1.e-12);
            closeTo(q.z.v[0],q.x.v[0],0);
            closeTo(q.y.v[0],0,0);
            if(change)assert(read(sky,u,v,float(s*s)).x.v[0]>0.f);
            V left=read(sky,u,v,float(s*s)*(1.f-1.e-6f));
            V right=read(sky,u,v,float(s*s)*(1.f+1.e-6f));
            closeTo(left.x.v[0],right.x.v[0],2.e-6);
        }
        closeTo(read(sky,.7f,-.2f,4.f*N*N).x.v[0],cell*light/sphere,1.e-6);
    }
    // A black/white edge carries half power. Averaging the companded
    // values would produce a quarter here.
    map[y*N+x]=255;
    DirectionalPower<N> edge(map);
    closeTo(read(edge,(2.f*x+1)/(N-1)-1,v,0.f).x.v[0],.5,2.e-5);
    // Deliberately different hemispheres and undersampled directions.
    // The two edges that meet on the sphere must remain joined.
    for(int j=0;j<N;j++)for(int i=0;i<N;i++){
        const int iy=(i==0||i==N-1)?std::min(j,N-1-j):j;
        const int ix=(j==0||j==N-1)?std::min(i,N-1-i):i;
        map[j*N+i]=(ix*53+iy*91)%256;
    }
    DirectionalPower<N> sky(map);
    for(float side:{-1.f,1.f})for(int step=-16;step<=16;step++){
        F q(float(step)/16.f);
        F sizes;
        for(int k=0;k<16;k++)sizes.v[k]=std::exp2(.8f*k-1.f);
        V a=read(sky,side,q,sizes),b=read(sky,side,-q,sizes);
        V c=read(sky,q,side,sizes),d=read(sky,-q,side,sizes);
        for(int k=0;k<16;k++){
            closeTo(a.x.v[k],b.x.v[k],2.e-6);
            closeTo(c.x.v[k],d.x.v[k],2.e-6);
            closeTo(a.x.v[k],read(sky,side,q,sizes.v[k]).x.v[0],0.);
        }
    }
}
int main(){
    test<8>();test<16>();test<32>();test<64>();test<128>();test<256>();
    std::printf("Directional radiance: %ld checks\n",checks);
}
