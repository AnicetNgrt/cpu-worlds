#pragma once
#include <complex>
// A projected dispersive spectrum. Each angular node represents a fan of
// adjacent wavevectors. An inverse FFT gives the complex envelope on the
// plane bisecting the fan. Endpoints share a C2 periodic spline. The
// moments and phase are continuous through the observer's tile changes.
namespace peri::geo::packets {
struct Fan {
    static constexpr int N=128, M=31;
    using Z=std::complex<float>;
    struct Plan {
        Z w[N];
        int perm[N];
        Plan(){
            for(int i=0;i<N;++i){
                int r=0;
                for(int bit=1;bit<N;bit*=2)r=r*2+((i&bit)!=0);
                perm[i]=r;
                float a=i*6.28318530718f/N;
                w[i]={std::cos(a),std::sin(a)};
            }
        }
        void solve(Z* a)const{
            for(int m=1;m<N;m*=2)for(int j=0;j<N;j+=2*m){
                for(int k=0;k<m;++k){
                    auto x=a[j+k],y=a[j+k+m]*w[k*(N/(2*m))];
                    a[j+k]=x+y;a[j+k+m]=x-y;
                }
            }
        }
    };
    float re[N+4],im[N+4],lagC,lagS;
    Vec slope;
    // Dispersion, quadrature and initial phase are properties of
    // the carrier. Only the time rotation changes the envelope.
    struct Shape {
        struct Term {double forward,reverse,rate,scale;};
        Term terms[2*M+1];
        Vec slope;
        float lagC,lagS,gain;
        template<class Node> void init(int index,const Node& main){
            constexpr double tau=6.283185307179586;
            auto raw=[](double t){return t-std::floor(t);};
            auto unit=[](Vec a){float h=1.f/std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);return Vec{a.x*h,a.y*h,a.z*h};};
            const Vec a=main.axis;
            const double twist=tau*raw(.381+index*.1341727);
            Vec b=unit({float(.59*std::cos(twist)-.7*a.y),float(.47*std::sin(twist)+a.x),float(-.453+a.z*.241)});
            const float q0=a.x*b.x+a.y*b.y+a.z*b.z;
            if(std::abs(q0)>.439f)b=unit({b.x-.71f*a.x*q0,b.y-.71f*a.y*q0,b.z-.71f*a.z*q0});
            const double turns=18.55+9.71*raw(.53+.6193122*index);
            const double width=main.frequency/turns;
            slope={float(N*width*b.x),float(N*width*b.y),float(N*width*b.z)};
            float omega=float(tau*main.rate*1.41);
            lagC=std::cos(omega);lagS=std::sin(omega);
            double norm=0;
            for(int k=-M;k<=M;++k){
                const double cosAngle=a.x*b.x+a.y*b.y+a.z*b.z;
                double relative=k/turns;
                double q=main.k*std::sqrt(1.+relative*(2*cosAngle+relative));
                double rate=std::sqrt(9.80665*q+.000074*q*q*q);
                double j=index*77+k;
                const double A=tau*raw(std::sin(754.011*j+153.73)*13751.447);
                const double B=tau*raw(std::sin(81.313*j+19.161)*21135.318);
                double env=.5+.5*std::cos((tau*.5/(M+1))*k);
                norm+=env*env;
                const double scale=env*(1.+6.57974*(k*k)/double(N*N));
                terms[k+M]={A,B,rate,scale};
            }
            gain=float(1./std::sqrt(norm));
        }
    };
    void prepare(const Shape& shape,double clock,bool reverse){
        static const Plan plan;
        slope=shape.slope;
        lagC=shape.lagC;lagS=reverse?-shape.lagS:shape.lagS;
        Z a0[N]{};
        for(int k=-M;k<=M;++k){
            const auto& q=shape.terms[k+M];
            double t=clock*q.rate;
            double phase=reverse?q.reverse+t:q.forward-t;
            a0[plan.perm[(k+N)%N]]=Z(float(q.scale*std::cos(phase)),float(q.scale*std::sin(phase)));
        }
        plan.solve(a0);
        for(int i=0;i<N+4;++i){
            auto d=a0[(i+N-1)%N];
            re[i]=d.real()*shape.gain;im[i]=d.imag()*shape.gain;
        }
    }
    static float anchor(double x,double y,double z,Vec slope){
        double q=(x*slope.x+y*slope.y+z*slope.z)/N;
        return float((q-std::floor(q))*N);
    }
    struct Sample {F re,im,dr,di;};
    Sample operator()(V p,float shift)const{
        F x=frac((dot(V(slope),p)+shift)*(1.f/N))*N;
        F i=lo(N-1,floorF(x)),s=x-i,t=1-s;
        I key=toI(i);
        auto at=[&](const float* base){
#ifdef __AVX512F__
            return F(_mm512_i32gather_ps(key,base,4));
#else
            return F(_mm512_i32gather_ps(base,key,4));
#endif
        };
        F w0=cube(t)*(1.f/6),w3=cube(s)*(1.f/6),w1=(4-6*sq(s)+3*cube(s))*(1.f/6),w2=1-w0-w1-w3;
        F d0=-.5f*sq(t),d3=.5f*sq(s),d1=-2*s+1.5f*sq(s),d2=0-d0-d1-d3;
        auto resolve=[&](const float* field,F& v,F& dv){
            F a=at(field),b=at(field+1),c=at(field+2),d=at(field+3);
            v=w0*a+w1*b+w2*c+w3*d;
            dv=d0*a+d1*b+d2*c+d3*d;
        };
        Sample r;
        resolve(re,r.re,r.dr);resolve(im,r.im,r.di);
        return r;
    }
};
}
