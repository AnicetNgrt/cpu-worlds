#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include "../scene/render/civ-solar-contact.hpp"
namespace {
struct D {
    double x,y,z;
    D operator+(D b)const{return {x+b.x,y+b.y,z+b.z};}
    D operator-(D b)const{return {x-b.x,y-b.y,z-b.z};}
    D operator*(double k)const{return {x*k,y*k,z*k};}
    double dot(D b)const{return x*b.x+y*b.y+z*b.z;}
    D cross(D b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    D unit()const{return *this*(1./std::sqrt(dot(*this)));}
};
double cdf(double x){
    x=std::clamp(x,-1.,1.);
    return .5+(std::asin(x)+x*std::sqrt(1.-x*x))/std::acos(-1.);
}
}
int main(){
    using namespace peri::solarContact;
    double m[4]{},s[4][4]{};
    for(int i=0;i<8;i++){
        const auto p=point(i);
        const double a[]={p.x,p.y,p.u,p.v};
        for(int j=0;j<4;j++){
            m[j]+=a[j]/8;
            for(int k=0;k<4;k++)s[j][k]+=a[j]*a[k]/8;
        }
    }
    for(int j=0;j<4;j++){
        assert(std::abs(m[j])<1e-14);
        for(int k=0;k<4;k++)assert(std::abs(s[j][k]-(j==k?(j<2?1./12:.25):0.))<1e-14);
    }
    for(unsigned n:{5u,6u,11u,32u,128u}){
        for(unsigned i=0;i<n;++i){
            const auto a=refined(2*i,n),b=refined(2*i+1,n);
            assert(std::abs(a.x)<=.5&&std::abs(a.y)<=.5&&a.u*a.u+a.v*a.v<=1.);
            assert(a.x==-b.x&&a.y==-b.y&&a.u==-b.u&&a.v==-b.v);
        }
    }
    // A real opaque half-plane sweeps across a detector. At this incidence
    // the exact visible fraction is the convolution of a box and a disc.
    constexpr D contact{0,0,0},ray{0,-1,0},sun{0,1,0},right{1,0,0},over{0,0,1};
    constexpr double distance=128.;
    double e=0,one=0,step=0,peak=0,total=0;
    int count=0;
    for(double aperture:{0.,.0625,.25,.5,1.})for(double radius:{0.,.05,.2,.6,1.}){
        if(!aperture&&!radius)continue;
        for(int phi=0;phi<12;phi++){
            const double yaw=phi*std::acos(-1.)/12;
            const D t=right*std::cos(yaw)+over*std::sin(yaw),b=over*std::cos(yaw)-right*std::sin(yaw);
            const auto response=[&](double edge,double opacity){
                return transmitted(contact,sun,ray,distance,aperture/distance,t,b,sun,radius/distance,[&](D a,D d){
                    assert(std::abs(a.y)<1.e-10);
                    const D p=a+d*(distance/d.y);
                    return t.dot(p)<edge?1.-opacity:1.;
                });
            };
            assert(response(-3.,1.)>.99999999&&response(3.,1.)<1e-9);
            assert(std::abs(response(3.,.25)-.75)<1.e-12);
            assert(std::abs(response(3.,0.)-1.)<1.e-12);
            double prev=1.;
            for(int i=-512;i<=512;i++){
                const double edge=(i+.123456)*(.5*aperture+radius)/512;
                double ref=0.;
                if(!radius)ref=std::clamp(.5-edge/aperture,0.,1.);
                else for(int j=0;j<128;j++)ref+=cdf((((j+.5)/128-.5)*aperture-edge)/radius)/128.;
                const double now=response(edge,1.);
                const double old=edge<0?1.:0.;
                assert(now>=-1e-13&&now<=1.+1e-13&&now<=prev+1e-13);
                step=std::max(step,std::abs(now-prev));prev=now;
                e+=(now-ref)*(now-ref);one+=(old-ref)*(old-ref);
                peak=std::max(peak,std::abs(now-ref));total+=now-ref;count++;
            }
        }
    }
    assert(e<.1*one&&step<.251&&std::abs(total/count)<1.e-4);
    for(int n:{0,1,8,9,23,64}){
        int count=0;
        const double open=transmitted(contact,sun,ray,distance,.001,right,over,sun,.01,
            [&](D,D){++count;return .25;},n);
        assert(std::abs(open-.25)<1.e-12);
        assert(count==std::max(8,(n+1)/2*2));
    }
    std::printf("%d positions, rms %.6g -> %.6g, peak %.6g, step %.6g, mean %+.6g\n",count,std::sqrt(one/count),std::sqrt(e/count),peak,step,total/count);
}
