#pragma once
// Smooth bodies of a craft: superellipse sections along z, a smooth curve between them. Hulls, shells of one section, and round bars bent along one.
#include <algorithm>
#include <array>
#include <cmath>
#include "packs.hpp"
#include "solid.hpp"
namespace craft {
using civ::P;
struct Sec {double x=0,y=0,w=1,t=1,b=1,n=2;};
struct Bent {
    static constexpr int N=64;std::array<Sec,N+1> s;std::array<double,N+1> hold{};double z0=0,z1=1,grow=0,wall=0,floor=-99,r=0;int half=0;bool open=false,constant=false;      // constant: one section all along
    Sec at(double z)const{
        const double q=std::clamp((z-z0)/(z1-z0),0.,1.)*N;const int i=std::min(N-1,int(q));const double t=q-i;const Sec &a=s[std::max(0,i-1)],&b=s[i],&c=s[i+1],&d=s[std::min(N,i+2)];
        const auto f=[&](double Sec::*m){const double A=a.*m,B=b.*m,C=c.*m,D=d.*m;return .5*(2*B+(C-A)*t+(2*A-5*B+4*C-D)*t*t+(3*B-A-3*C+D)*t*t*t);};
        Sec o{f(&Sec::x),f(&Sec::y),std::max(.002,f(&Sec::w)),std::max(.002,f(&Sec::t)),std::max(.002,f(&Sec::b)),f(&Sec::n)};o.w+=grow;o.t+=grow;o.b+=grow;return o;
    }
    // Bounds near each node (four segments to both sides), from the largest slope and the smallest size of the curve itself:
    // hold: change of the gauge with z, per unit of gauge; tilt: slope of the middle line; wide, high: change of the half sizes with
    // their middle; bend: share of the changing exponent; lowW, lowH: smallest half sizes.
    std::array<double,N+1> tilt{},wide{},high{},bend{},lowW{},lowH{};
    void settle(){const double dz=(z1-z0)/N;struct Cut {double w=0,h=0,x=0,y=0,n=0,W=1e9,H=1e9,E=1e9;};std::array<Cut,N> cut;
        for(int i=0;i<N;++i){const Sec &a=s[std::max(0,i-1)],&b=s[i],&c=s[i+1],&d=s[std::min(N,i+2)];
            const auto steep=[&](double Sec::*m){const double A=a.*m,B=b.*m,C=c.*m,D=d.*m,p=C-A,q=2*(2*A-5*B+4*C-D),r=3*(3*B-A-3*C+D);const auto f=[&](double t){return std::abs(.5*(p+q*t+r*t*t))/dz;};double v=std::max(f(0),f(1));if(std::abs(r)>1e-15){const double t=-q/(2*r);if(t>0&&t<1)v=std::max(v,f(t));}return v;};
            Cut& k=cut[i];k.w=steep(&Sec::w);k.h=std::max(steep(&Sec::t),steep(&Sec::b));k.x=steep(&Sec::x);k.y=steep(&Sec::y);k.n=steep(&Sec::n);
            for(int j=0;j<=16;++j){const Sec o=at(z0+dz*(i+j/16.));k.W=std::min(k.W,o.w);k.H=std::min({k.H,o.t,o.b});k.E=std::min(k.E,o.n);}
            k.W=std::max(.002,k.W-k.w*dz/32);k.H=std::max(.002,k.H-k.h*dz/32);}
        for(int i=0;i<=N;++i){lowW[i]=lowH[i]=1e9;for(int j=std::max(0,i-4);j<=std::min(N-1,i+3);++j){const Cut& k=cut[j];const double e=.7*k.n/(k.E*k.E);
            hold[i]=std::max(hold[i],((k.w+k.x)/k.W+(k.h+k.y)/k.H+e)*1.02);tilt[i]=std::max(tilt[i],k.y*1.02);wide[i]=std::max(wide[i],(k.w+k.x)*1.02);high[i]=std::max(high[i],(k.h+k.y)*1.02);bend[i]=std::max(bend[i],e);lowW[i]=std::min(lowW[i],k.W);lowH[i]=std::min(lowH[i],k.H);}}}
    // Slices, first sixteen and then each of them in four, each held by a box and an ellipse round it: x and y from the finely sampled curve, widened by what it can change between two samples.
    std::array<Packs::Pack,2> rough{};std::array<Packs::Pack,8> fine{};
    void cutup(){sliced<16>(rough);sliced<64>(fine);}
    template<int Cuts> void sliced(std::array<Packs::Pack,size_t(Cuts/8)>& slice){const double dz=(z1-z0)/N,loss=1e-5+1e-6*(z1-z0+std::abs(z0));
        for(int half=0;half<Cuts/8;++half)slice[size_t(half)]=Packs::packed(0,8,loss,[&](int i){const int c=8*half+i;double box[4]={1e30,-1e30,1e30,-1e30},mid[4]={1e30,-1e30,1e30,-1e30},w=0,h=0,X=0,Y=0,over=1;
            for(int j=c*N/Cuts*16;j<=(c+1)*N/Cuts*16;++j){const Sec o=at(z0+dz*j/16.);const int n=std::clamp(j/16,0,N);const double x=wide[n]*dz/16+1e-3,y=(high[n]+tilt[n])*dz/16+1e-3;X=std::max(X,x);Y=std::max(Y,y);w=std::max(w,o.w);h=std::max({h,o.t,o.b});over=std::max(over,std::pow(2.,.5-1/o.n));
                mid[0]=std::min(mid[0],o.x);mid[1]=std::max(mid[1],o.x);mid[2]=std::min(mid[2],o.y);mid[3]=std::max(mid[3],o.y);box[0]=std::min(box[0],o.x-o.w-x);box[1]=std::max(box[1],o.x+o.w+x);box[2]=std::min(box[2],(this->half>0?o.y:o.y-o.b)-y);box[3]=std::max(box[3],(this->half<0?o.y:o.y+o.t)+y);}
            Packs::Hold q;q.x={1,0,0};q.y={0,1,0};q.z={0,0,1};q.c={(box[0]+box[1])/2,(box[2]+box[3])/2,z0+(z1-z0)*(c+.5)/Cuts};q.h={(box[1]-box[0])/2,(box[3]-box[2])/2,(z1-z0)/Cuts/2+1e-3};q.mid={(mid[0]+mid[1])/2-q.c.x,(mid[2]+mid[3])/2-q.c.y,0};
            const double large=over*(1+std::hypot(((mid[1]-mid[0])/2+X)/w,((mid[3]-mid[2])/2+Y)/h));q.out[0]=w*large;q.out[1]=h*large;return q;});}
    bool reach(P p,P d,double& a,double& c)const{const P o=p+d*a;const __m256 q[3]={_mm256_set1_ps(float(o.x)),_mm256_set1_ps(float(o.y)),_mm256_set1_ps(float(o.z))},v[3]={_mm256_set1_ps(float(d.x)),_mm256_set1_ps(float(d.y)),_mm256_set1_ps(float(d.z))};double in=1e300,out=-1e300;const float end=float(c-a)*1.000001f+1e-6f;
        for(size_t i=0;i<2;++i){__m256 A,B;const int some=Packs::ask(rough[i],q,v,end,A,B);for(size_t j=0;j<4;++j)if(some>>(2*j)&3){int hit=Packs::ask(fine[4*i+j],q,v,end,A,B);alignas(32) float x[8],y[8];_mm256_store_ps(x,A);_mm256_store_ps(y,B);for(;hit;hit&=hit-1){const int k=__builtin_ctz(hit);in=std::min(in,double(x[k]));out=std::max(out,double(y[k]));}}}
        if(in>out)return false;c=std::min(c,a+out+1e-6);a+=std::max(0.,in-1e-6);return true;}
    static double gauge(const Sec& s,double x,double y,double less=0){const double X=std::abs(x-s.x)/std::max(1e-3,s.w-less),Y=std::abs(y-s.y)/std::max(1e-3,(y>s.y?s.t:s.b)-less);return s.n==2?std::sqrt(X*X+Y*Y):std::pow(std::pow(X,s.n)+std::pow(Y,s.n),1/s.n);}
    struct Term {double v,rate;int id;};
    // How far a ray at p with direction d may go without meeting matter; 0 inside matter. id: which face is next.
    double free(P p,P d,int& id,bool sure=false,bool* leap=nullptr)const{
        const Sec s=at(p.z);const double adz=std::abs(d.z),h=half>0?s.t:half<0?s.b:std::min(s.t,s.b),slope=hold[std::clamp(int((p.z-z0)/(z1-z0)*N+.5),0,N)];const int node=std::clamp(int((p.z-z0)/(z1-z0)*N+.5),0,N);const double W=sure?lowW[node]:s.w,H=sure?lowH[node]:h,G=gauge(s,p.x,p.y);
        const double cell=(z1-z0)/N*3.5/std::max(1e-9,adz);double go=0;
        const auto thin=[&](double go){return std::min(p.z-z0,z1-p.z)<.12+adz*go||half&&wall>0&&std::abs(p.y-s.y)<2*wall+std::abs(d.y)*go;};
        const double v=G-1;if(v>0){go=v/(std::abs(d.x)/W+std::abs(d.y)/H+adz*slope*std::max(1.,G)+1e-9);id=0;const double held=go;if(!sure){
            // The section is convex, so the tangent along the ray never lies beyond the first meeting with a constant section.
            const double e=1e-5,D=(gauge(at(p.z+d.z*e),p.x+d.x*e,p.y+d.y*e)-G)/e;const double tip=open||adz<1e-9?1e9:std::max(5e-4,.3*(d.z>0?z1-p.z:p.z-z0)/adz),most=std::min(tip,open||wall<=0?1e9:wall*.9);if(D<-1e-6)go=std::max(go,std::min(most,-v/D));else go=std::max(go,std::min(most,.03));if(leap&&go>held*1.01&&thin(go))*leap=true;}}   // where the section changes: never further than the wall is thick
        if(half){const double q=half>0?s.y-p.y:p.y-s.y;if(q>0){const double g=q/(std::abs(d.y)+adz*tilt[node]+1e-9);if(g>go)go=g,id=1;}}
        if(go>0)return std::min(go*.92,cell);
        if(wall<=0)return 0;
        const double g=gauge(s,p.x,p.y,wall),a=std::max(1e-3,W-wall),c=std::max(1e-3,H-wall);if(g>=1)return 0;
        double most=(1-g)/(std::abs(d.x)/a+std::abs(d.y)/c+adz*(wide[node]/a+high[node]/c+bend[node])+1e-9);id=2;
        if(!sure){const double e=1e-5,held=most,D=(gauge(at(p.z+d.z*e),p.x+d.x*e,p.y+d.y*e,wall)-g)/e;if(D>1e-6)most=std::max(most,std::min(wall,(1-g)/D));if(leap&&most>held*1.01&&thin(most))*leap=true;}             // a step no longer than the wall is thick cannot jump it
        const auto room=[&](double q,double rate,int n){if(q<=0)return false;const double e=q/(rate+1e-9);if(e<most)most=e,id=n;return true;};
        if(floor>-90&&!room(p.y-floor,std::abs(d.y),3))return 0;
        if(!open&&(!room(p.z-z0-wall,adz,4)||!room(z1-wall-p.z,adz,5)))return 0;
        return std::min(most*.92,cell);
    }
    // Ends of the stretch of a ray inside a constant section, taken less by `less`: from a (outside) towards b. 1e300: the ray passes it.
    double edge(P p,P d,double less,double a,double b)const{
        if(even()){const double iw=1/std::max(1e-3,s[0].w+grow-less),ih=1/std::max(1e-3,s[0].t+grow-less),x=(p.x-s[0].x)*iw,y=(p.y-s[0].y)*ih,u=d.x*iw,v=d.y*ih,A=u*u+v*v,m=-(x*u+y*v)/std::max(1e-300,A),X=x+u*m,Y=y+v*m,left=1-X*X-Y*Y;      // measured where the ray is nearest: stable from far away
            if(left<0)return 1e300;const double h=std::sqrt(left/std::max(1e-300,A)),t=b>a?m-h:m+h;return (b>a?t<a||t>b:t>a||t<b)?1e300:t;}
        const Sec& c=s[0];const double w=std::max(1e-3,c.w+grow-less),t=std::max(1e-3,c.t+grow-less),u=std::max(1e-3,c.b+grow-less),way=b>a?1:-1,dx=d.x/w;double s_=a;
        for(int n=0;n<80;++n){const double x=(p.x+d.x*s_-c.x)/w,y0=p.y+d.y*s_-c.y,h=y0>0?t:u,y=y0/h,X=std::abs(x),Y=std::abs(y),ex=x<0?-dx:dx,ey=(y<0?-d.y:d.y)/h;double G,D;
            if(c.n==2){G=std::sqrt(X*X+Y*Y);D=(X*ex+Y*ey)/std::max(1e-300,G);}else{const double m=std::max(X,Y),i=X/m,j=Y/m,pi=std::pow(i,c.n-1),pj=std::pow(j,c.n-1),q=std::pow(pi*i+pj*j,1/c.n);G=m*q;D=(pi*ex+pj*ey)*q/(pi*i+pj*j);}
            if(G<=1+1e-13)return s_;
            if(D*way>=0)return 1e300;const double go=(G-1)/-D;s_+=go;if((b-s_)*way<0)return 1e300;if(std::abs(go)<1e-11*std::max(1.,std::abs(s_)))return s_;}
        return s_;
    }
    bool within(P p,double less)const{const Sec& c=s[0];const double x=std::abs(p.x-c.x)/std::max(1e-3,c.w+grow-less),y0=p.y-c.y,y=std::abs(y0)/std::max(1e-3,(y0>0?c.t:c.b)+grow-less);return c.n==2?x*x+y*y<=1:std::pow(x,c.n)+std::pow(y,c.n)<=1;}
    // First entry into the wall at or after `from`. id as in normal(), 6: an end face.
    bool shell(P p,P d,double a,double b,double from,double to,double& t,int& id)const{
        double lo=a,hi=b;id=0;{const double i=1/(std::abs(d.z)<1e-14?1e-14:d.z),x=(z0-p.z)*i,y=(z1-p.z)*i;if(std::min(x,y)>=lo-1e-5)lo=std::min(x,y),id=6;hi=std::min(hi,std::max(x,y));}
        if(half){const double g=(p.y-s[0].y)*half,r=d.y*half;if(std::abs(r)<1e-14){if(g<0)return false;}else{const double x=-g/r;if(r>0){if(x>=lo-1e-5)lo=x,id=1;}else hi=std::min(hi,x);}}
        if(lo>=hi||hi<=from||lo>=to)return false;
        if(!within(p+d*lo,0)){lo=edge(p,d,0,lo,hi);if(lo>1e299)return false;id=0;}
        const bool hollow=wall>0&&within(p+d*lo,wall);
        if(!hollow&&lo>=from){t=lo;return lo<to;}
        if(!within(p+d*hi,0))hi=edge(p,d,0,hi,lo);
        if(wall<=0||within(p+d*hi,wall))return false;                       // leaves through the open end, or no hollow
        const double back=edge(p,d,wall,hi,lo);if(back>1e299||back<from||back>=to||back>=hi)return false;t=back;id=2;return true;
    }
    P normal(P p,int id)const{
        if(constant&&even()&&id<=2){if(id==1)return {0,double(-half),0};const double less=id==2?wall:0,w=std::max(1e-3,s[0].w+grow-less),h=std::max(1e-3,s[0].t+grow-less);return P{(p.x-s[0].x)/(w*w),(p.y-s[0].y)/(h*h),0}.unit()*(id==2?-1.:1.);}
        const double e=2e-5;const auto slope=[&](auto f){return P{f(P{p.x+e,p.y,p.z})-f(P{p.x-e,p.y,p.z}),f(P{p.x,p.y+e,p.z})-f(P{p.x,p.y-e,p.z}),f(P{p.x,p.y,p.z+e})-f(P{p.x,p.y,p.z-e})}.unit();};
        if(id==1){const double z=std::clamp(p.z,z0+e,z1-e);return P{0,double(-half),half*(at(z+e).y-at(z-e).y)/(2*e)}.unit();}      // the cut plane follows the middle line, which may slope
        if(id==3)return {0,1,0};
        if(id==4)return {0,0,1};
        if(id==5)return {0,0,-1};
        const double less=id==2?wall:0,z=std::clamp(p.z,z0+e,z1-e);const P n=slope([&](P q){return gauge(at(z+q.z-p.z),q.x,q.y,less);});return id==2?n*-1.:n;
    }
    bool even()const{return s[0].n==2&&s[0].t==s[0].b;}
    // First place of a ray between a and c where it meets the bar. A ray that starts in the bar must leave it first.
    bool ring(P p,P d,double a,double c,double& t)const{
        double from[2]={a,1e300},to[2]={c,-1e300},cap=0;
        if(even()){      // only where the ray is between the ellipses that hold the bar on both sides: bar() is never less than |gauge-1| times the smallest radius, less r
            const Sec& s=this->s[0];const double m=std::min(s.w,s.t),e=(r+1e-5)/m,iw=1/s.w,ih=1/s.t,x=(p.x-s.x)*iw,y=(p.y-s.y)*ih,u=d.x*iw,v=d.y*ih,A=std::max(1e-300,u*u+v*v),k=-(x*u+y*v)/A,X=x+u*k,Y=y+v*k,G=X*X+Y*Y,out=(1+e)*(1+e)-G,in=e<1?(1-e)*(1-e)-G:-1;
            if(out<=0)return false;const double h=std::sqrt(out/A);a=std::max(a,k-h);c=std::min(c,k+h);from[0]=a;to[0]=c;if(in>0){const double g=std::sqrt(in/A);to[0]=std::min(c,k-g);from[1]=std::max(a,k+g);to[1]=c;}cap=std::sqrt(.6*r*m);}
        for(int part=0;part<2;++part){
            const double end=to[part];double s=from[part];if(s>=end)continue;double k=bar(p+d*s),was=s,before=k;bool in=k<0;if(k>end-s)continue;
            for(int n=0;n<400&&s<end;++n){
                if(in){if(k>0)in=false;was=s;before=k;s+=std::max(1e-4,std::abs(k));k=bar(p+d*s);if(in)before=k,was=s;continue;}
                if(k<4e-6){if(k<-4e-6&&before>0)for(int j=0;j<60&&(k<0||k>=4e-6);++j){const double q=j&1?(was+s)/2:was+(s-was)*before/(before-k),g=bar(p+d*q);if(g>=4e-6)was=q,before=g;else s=q,k=g;}t=s;return true;}
                // The next step: what bar() promises, or the place where the last two distances point, a little before it. A bar bulges towards the ray, so it lies beyond that place.
                double step=k*.95;const double q=(before-k)/(s-was);if(s>was&&q>1e-3)step=std::max(step,std::min(k/q*.98,cap));was=s;before=k;s+=step;k=bar(p+d*s);}}
        return false;}
    // Round bar along a section: distance, true near the bar and never too long outside.
    double bar(P p)const{
        const Sec& s=this->s[0];if(s.n==2){const double y0=p.y-s.y,iw=1/std::max(1e-3,s.w),ih=1/std::max(1e-3,y0>0?s.t:s.b),X=std::abs(p.x-s.x)*iw,Y=std::abs(y0)*ih,G=std::sqrt(X*X+Y*Y);double e=(G-1)*std::min({s.w,s.t,s.b});
            if(G>1||s.w==s.t&&s.w==s.b&&G>.3){const double a=X*iw,b=Y*ih;e=(G-1)*G/std::max(1e-9,std::sqrt(a*a+b*b));}double v=std::sqrt(e*e+p.z*p.z)-r;if(half)v=std::max(v,(s.y-p.y)*half);return v;}
        const double w=s.w,h=p.y>s.y?s.t:s.b,X=std::abs(p.x-s.x)/w,Y=std::abs(p.y-s.y)/h,G=gauge(s,p.x,p.y);double e=(G-1)*std::min({s.w,s.t,s.b});
        if(G>1||s.n==2&&s.w==s.t&&s.w==s.b&&G>.3){const double k=std::pow(G,1-s.n),a=k*std::pow(X,s.n-1)/w,b=k*std::pow(Y,s.n-1)/h;e=(G-1)/std::max(1e-9,std::hypot(a,b));}
        double v=std::hypot(e,p.z)-r;if(half)v=std::max(v,(s.y-p.y)*half);return v;
    }
};
}
