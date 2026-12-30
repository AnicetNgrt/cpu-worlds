#pragma once
#include "../render/braid-state.hpp"
#include <complex>
#include <vector>
#include <immintrin.h>
// Physical Hill coordinates in metres and peculiar velocities m/s with
// the circular flow (-1.5 * Omega * x) subtracted. One label per particle
// survives all cell, box and remap crossings.
namespace braid {
// Scale both the continuous and particle forces by the same individual
// masses. The average mass and total normal optical depth are held fixed.
struct Distribution {
    double r[count],weight[count];
    double largest=0,rho=0;
    int index=0;
    Distribution(){set(0);}
    void set(int spec){
        if(spec<0||spec>3)std::abort();
        double v=0;
        index=spec;
        largest=0;
        for(int i=0;i<count;i++){
            double a=radiusFor(i,spec);
            r[i]=a;v+=a*a*a;
            largest=std::max(largest,a);
        }
        rho=mass*count/((4*pi/3)*v);
        for(int i=0;i<count;i++)weight[i]=(r[i]*r[i]*r[i])*(count/v);
    }
};
inline Distribution sizes;
struct Body {double x,y,z,u,v,w;};
struct Force {double x,y,z;};
inline void normalize(Body& a,double shift){
    if(std::abs(a.x)>=.5*lx){
        double i=std::floor(a.x/lx+.5);
        a.x-=i*lx;
        a.y+=i*shift;
    }
    a.y=wrap(a.y,ly);
}
inline void drift(Body& a,double seconds){
    // Solve the unforced epicycle exactly. A vertical oscillator keeps
    // the same principal frequency in this spherical central potential.
    double s=std::sin(freq*seconds),c=std::cos(freq*seconds);
    double sn=s/freq,cn=(1-c)/freq;
    const auto [x,y,z,u,v,w]=a;
    a.x=x+u*sn+2*v*cn;
    a.y=y-shear*x*seconds+v*(4*sn-3*seconds)-2*u*cn;
    a.z=z*c+w*sn;
    a.u=c*u+2*s*v;
    a.v=c*v-.5*s*u;
    a.w=c*w-freq*z*s;
}
using Mode=std::complex<double>;
template<int n> struct Transform {
    Mode phase[n/2];
    int rev[n];
    Transform(){
        for(int i=0;i<n/2;i++)phase[i]=std::polar(1.,-2*pi*i/n);
        for(int i=0;i<n;i++){
            int k=0;
            for(int j=1;j<n;j<<=1)k=k*2+((i&j)!=0);
            rev[i]=k;
        }
    }
    void apply(Mode* p,bool inverse)const{
        for(int i=0;i<n;i++)if(i<rev[i])std::swap(p[i],p[rev[i]]);
        for(int half=1;half<n;half*=2){
            for(int j=0;j<half;j++){
                Mode w=phase[j*(n/(2*half))];
                if(inverse)w=std::conj(w);
                for(int k=j;k<n;k+=2*half){
                    Mode a=p[k],b=p[k+half]*w;
                    p[k]=a+b;p[k+half]=a-b;
                }
            }
        }
        if(inverse)for(int i=0;i<n;i++)p[i]*=1./n;
    }
};
template<int size=256> struct Mesh {
    // Smooth force of a Plummer sheet solved in shearing Fourier modes.
    // In coordinates (x,Y=y+s*x) the physical wavevector is
    // (kx+s*ky,ky). The 2-D sheet has potential -2*pi*G*Sigma / |k|.
    // Packing x and y accelerations in real + imaginary needs a single IFFT.
    static constexpr int n=size;
    static constexpr double soft=8.5;
    Mode data[n*n];
    double k[n],cic[n];
    Transform<n> fft;
    struct Point {int i,j;double fx,fy;};
    Point locations[count];
    Mesh(){
        for(int i=0;i<n;i++){
            k[i]=2*pi*(i>n/2?i-n:i);
            double a=k[i]/(2*n);
            cic[i]=i?std::pow(a/std::sin(a),4.):1.;
        }
    }
    void sweep(bool inverse){
        #pragma omp parallel
        {
            #pragma omp for
            for(int i=0;i<n;i++)fft.apply(data+i*n,inverse);
            #pragma omp for
            for(int j=0;j<n;j++){
                alignas(64) Mode column[n];
                for(int i=0;i<n;i++)column[i]=data[i*n+j];
                fft.apply(column,inverse);
                for(int i=0;i<n;i++)data[i*n+j]=column[i];
            }
        }
    }
    void sheet(const Body* a,Force* acc,double tilt,double weight){
        static_assert(n>0&&!(n&(n-1)));
        for(auto& d:data)d=Mode{};
        for(int i=0;i<count;i++){
            double x=(a[i].x/lx+.5)*n;
            double y=((a[i].y+tilt*a[i].x)/ly+2.5)*n;
            int u=int(x),v=int(y);
            double fx=x-u,fy=y-v;
            int x0=u&(n-1),x1=(u+1)&(n-1),y0=(v&(n-1))*n,y1=((v+1)&(n-1))*n;
            locations[i]={x0,y0,fx,fy};
            double w=sizes.weight[i];
            data[y0+x0]+=w*(1-fx)*(1-fy);
            data[y0+x1]+=w*fx*(1-fy);
            data[y1+x0]+=w*(1-fx)*fy;
            data[y1+x1]+=w*fx*fy;
        }
        sweep(false);
        #pragma omp parallel for
        for(int j=0;j<n;j++)for(int i=0;i<n;i++){
            auto& d=data[j*n+i];
            if((!i&&!j)||i==n/2||j==n/2){d={};continue;}
            double ky=k[j]/ly,kx=k[i]/lx+tilt*ky,r=std::sqrt(kx*kx+ky*ky);
            // Undo assignment and recovery windows through the shared passband.
            double gain=std::min(cic[i]*cic[j],3.);
            d*=Mode(-ky,kx)*((2*pi*G*mass*n*n/(lx*ly))*std::exp(-soft*r)*gain/r);
        }
        sweep(true);
        #pragma omp parallel for
        for(int i=0;i<count;i++){
            auto [x0,y0,fx,fy]=locations[i];
            int x1=(x0+1)&(n-1),y1=(y0+n)&(n*n-1);
            Mode a=(data[y0+x0]*(1-fx)+data[y0+x1]*fx)*(1-fy)
                  +(data[y1+x0]*(1-fx)+data[y1+x1]*fx)*fy;
            acc[i].x+=weight*a.real();acc[i].y+=weight*a.imag();
        }
    }
    void solve(const Body* a,Force* acc,double shift){
        // Equivalent lattice bases bracket the remap. A C1 blend prevents
        // changes of CIC support from impulsively kicking a wake.
        double t=std::clamp((std::abs(shift)/ly-.37)/.26,0.,.5);
        double b=t*t*(3-2*t);
        sheet(a,acc,shift/lx,1-b);
        if(b>0)sheet(a,acc,(shift-std::copysign(ly,shift))/lx,b);
    }
};
// Cell bins in physical, unsheared coordinates. The two radial boundaries
// link to different azimuthal neighbours as the periodic box slides.
template<int nx,int ny> struct Cells {
    static constexpr double dx=lx/nx,dy=ly/ny;
    int start[nx*ny+1],indices[count],cursor[nx*ny];
    void rebuild(const Body* a){
        std::fill_n(start,nx*ny+1,0);
        auto index=[](const Body& b){
            int x=std::clamp(int((b.x+.5*lx)/dx),0,nx-1);
            int y=std::clamp(int((b.y+.5*ly)/dy),0,ny-1);
            return x*ny+y;
        };
        for(int i=0;i<count;i++)start[index(a[i])+1]++;
        for(int i=0;i<nx*ny;i++){
            start[i+1]+=start[i];cursor[i]=start[i];
        }
        for(int i=0;i<count;i++)indices[cursor[index(a[i])]++]=i;
    }
    template<class Visitor>
    void near(int cell,double shift,Visitor visit)const{
        int u=cell/ny,v=cell%ny;
        for(int j=u-1;j<=u+1;j++){
            int side=(j>=nx)-(j<0);
            double offset=side*shift/dy;
            int row=int(std::floor(offset));
            int x=(j-side*nx)*ny;
            for(int i=v+row-1;i<=v+row+1+(side!=0);i++){
                int across=(i>=ny)-(i<0);
                int k=x+(i-across*ny);
                visit(start[k],start[k+1],side*lx,across*ly-side*shift);
            }
        }
    }
};
}
