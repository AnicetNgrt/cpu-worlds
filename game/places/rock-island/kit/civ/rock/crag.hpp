#pragma once
#include "stones.hpp"
#include <atomic>
#include <cstdio>
#include <thread>
// A CRAG: bare rock that breaks through Glacia's ice, grown from a seed. Tilted beds of hard and soft rock, worn by ice from one side
// (long smooth back, steep plucked lee), cut by running water, broken into ledges. One height field for makers and for the picture:
//   Crag c(seed,radius,height);  c.at(x,z)            metres above the ice at its foot, middle at 0,0
//   c.trace(o,d,from,far,pixel,hit)                   nearest surface; roughness finer than the grid is part of the shape, not painted
#include "civ/structure/solid.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>
namespace civ::rock {
// The terrain's own broken rock (render/arete.hpp, Codex): four radial supports on two interlocked lattices, value and gradient-free here. About -.3 to .35, sharp ridges.
struct Broken {
    static uint32_t bits(uint32_t x){x=(x^(x>>16))*0x7feb352du;x=(x^(x>>15))*0x846ca68bu;return x^(x>>16);}
    static double at(uint32_t seed,double x,double y,double z){
        constexpr uint32_t X=501125321u,Y=1136930381u,Z=1720413743u;const double a=std::floor(x),b=std::floor(y),c=std::floor(z);seed+=uint32_t(int64_t(a))*X+uint32_t(int64_t(b))*Y+uint32_t(int64_t(c))*Z;x-=a;y-=b;z-=c;double sum=0,all=0;
        const auto radial=[&](uint32_t key,double p,double q,double r){const uint32_t h=bits(key);const auto v=[&](int n){return (double((h>>n)&255)-127.5)*(1./128);};const double f=std::max(0.,(.5-p*p)-(q*q+r*r)),w=f*f;sum+=w*(.71*v(0)+p*.91*v(8)+q*.91*v(16)+r*.91*v(24));all+=w;};
        const auto pair=[&](uint32_t key,double p,double q,double r){radial(key,p,q,r);const double e=std::abs(p),f=std::abs(q),g=std::abs(r);if(e>f&&e>g){const int s=p<0?-1:1;p-=s;key+=uint32_t(s)*X;}else if(f>g){const int s=q<0?-1:1;q-=s;key+=uint32_t(s)*Y;}else{const int s=r<0?-1:1;r-=s;key+=uint32_t(s)*Z;}radial(key,p,q,r);};
        const uint32_t i=x>.5,j=y>.5,k=z>.5;pair(seed+i*X+j*Y+k*Z,x-i,y-j,z-k);pair(seed+0x68281ff5u,x-.5,y-.5,z-.5);const double v=sum/all,u=v-.098;return .328+.455*v-.887*std::sqrt(u*u+.0016);
    }
};
struct Crag {
    static constexpr int N=1024;double cell,half,tall,flow=0,dipX=0,dipZ=0;unsigned seed;            // flow: direction the glacier comes from
    std::vector<float> h,cover;struct Range {float lo,hi;};std::vector<std::vector<Range>> level;std::vector<double> bed,hard;
#ifdef ROCK_UNSET                                                           // memcheck.cpp only: a value nobody works out has to show, not hide behind a zero
    struct Hit {double t;P flat,normal,at;double snow,joint,bedTone,ice,rubble,hue;};
#else
    struct Hit {double t=0;P flat,normal,at;double snow=0,joint=0,bedTone=0,ice=0,rubble=0,hue=0;};
#endif
    struct Hole {P c,u,v,w,h;};std::vector<Hole> holes;                  // rock left out: the halls
    struct Rope {P a,b,c;double r;};std::vector<Rope> ropes;Stones blocks_;std::vector<std::array<double,3>> clear;                // cable ways of the place that stands on this rock, parabolas; drawn by the form as a share of the pixel
    static uint32_t mix(uint32_t a){a^=a>>16;a*=0x7feb352du;a^=a>>15;a*=0x846ca68bu;return a^a>>16;}
    double rnd(int i,int j,int k)const{return mix(uint32_t(i)*0x9e3779b1u^mix(uint32_t(j)*0x85ebca6bu^mix(uint32_t(k)*0xc2b2ae35u^seed)))/4294967296.;}
    double noise(double x,double y,double z)const{                          // 0..1, smooth
        const double a=std::floor(x),b=std::floor(y),c=std::floor(z);const int i=int(a),j=int(b),k=int(c);const auto s=[](double t){return t*t*t*(t*(t*6-15)+10);};const double u=s(x-a),v=s(y-b),w=s(z-c);
        // The eight corners are rnd(i,j,k), with what neighbours share worked out once: 14 scrambles instead of 24, the last eight side by side.
        struct Kept {int i=0,j=0,k=0;uint32_t seed=0;bool any=false;double g[8];};static thread_local Kept kept_[128];Kept& c_=kept_[(uint32_t(i)*0x9e3779b1u^uint32_t(j)*0x85ebca6bu^uint32_t(k)*0xc2b2ae35u^seed*0x27d4eb2fu)>>25];
        if(!(c_.any&&c_.i==i&&c_.j==j&&c_.k==k&&c_.seed==seed)){const uint32_t k0=mix(uint32_t(k)*0xc2b2ae35u^seed),k1=mix(uint32_t(k+1)*0xc2b2ae35u^seed),j0=uint32_t(j)*0x85ebca6bu,j1=uint32_t(j+1)*0x85ebca6bu,m[4]={mix(j0^k0),mix(j1^k0),mix(j0^k1),mix(j1^k1)},i0=uint32_t(i)*0x9e3779b1u,i1=uint32_t(i+1)*0x9e3779b1u;
        uint32_t g[8];for(int n=0;n<4;++n){g[n]=i0^m[n];g[n+4]=i1^m[n];}for(int n=0;n<8;++n)g[n]=mix(g[n]);for(int n=0;n<8;++n)c_.g[n]=g[n]/4294967296.;c_.i=i;c_.j=j;c_.k=k;c_.seed=seed;c_.any=true;}
        const double* const g=c_.g;double e[4];for(int n=0;n<4;++n)e[n]=g[n]*(1-u)+g[n+4]*u;
        return (e[0]*(1-v)+e[1]*v)*(1-w)+(e[2]*(1-v)+e[3]*v)*w;
    }
    double fold(double x,double z,double size,int n,int k)const{double s=0,a=.5,top=0;for(int i=0;i<n;++i){s+=a*(1-std::abs(2*noise(x/size,k+i*7.3,z/size)-1));top+=a;size*=.48;a*=.52;}return s/top;}
    std::function<double(double,double)> ice0;                              // the ice as measured round the place, metres above the floor; empty: level
    Crag(unsigned seed_,double radius,double height,std::function<double(double,double)> ground={}):cell(2.4*radius/N),half(1.2*radius),tall(height),seed(mix(seed_*2654435761u+17)),h(size_t(N)*N),ice0(std::move(ground)){
        flow=rnd(1,2,3)*2*M_PI;const double dip=.10+.16*rnd(4,5,6),dir=rnd(7,8,9)*2*M_PI;dipX=dip*std::cos(dir);dipZ=dip*std::sin(dir);
        for(double y=-.4*tall;y<1.6*tall;){bed.push_back(y);hard.push_back(rnd(int(bed.size()),11,12));y+=4+30*std::pow(rnd(int(bed.size()),13,14),2.);}
        struct Horn {double x,z,top;int n;double c[7],s[7],lean[7];};std::vector<Horn> horn;const int horns=4+int(rnd(3,1,51)*3);
        for(int i=0;i<horns;++i){Horn q;const double a=i*2.4+rnd(i,2,51)*1.2,far=i?radius*(.16+.30*rnd(i,3,51)):0;q.x=far*std::cos(a);q.z=far*std::sin(a);q.top=tall*(i?.88-.60*far/radius-.22*rnd(i,4,51):1.02);q.n=5+int(rnd(i,5,51)*2.99);
            for(int f=0;f<q.n;++f){const double b=(f+.75*rnd(i,f,52))*2*M_PI/q.n,up=std::cos(b-flow);q.c[f]=std::cos(b);q.s[f]=std::sin(b);q.lean[f]=(tall/radius)*(1.55+1.5*rnd(i,f,53))*(up>0?1-.35*up:1-.9*up);}horn.push_back(q);}
        for(int j=0;j<N;++j)for(int i=0;i<N;++i){
            const double x=(i-N*.5)*cell,z=(j-N*.5)*cell;const double wx=x+.20*radius*(noise(x/(.5*radius),1.5,z/(.5*radius))-.5)*1.1,wz=z+.20*radius*(noise(x/(.5*radius),9.5,z/(.5*radius))-.5)*1.1;
            // Horns: each a stump of planes that lean differently; the ice has ground the side it comes from flat and plucked the lee steep.
            double y=-.35*tall;for(const Horn& q:horn){double most=-1e9;for(int f=0;f<q.n;++f)most=std::max(most,((wx-q.x)*q.c[f]+(wz-q.z)*q.s[f])*q.lean[f]);const double v=q.top-most;const double m=.05*tall,e=std::clamp(.5+.5*(v-y)/m,0.,1.);y=y*(1-e)+v*e+m*e*(1-e);}
            const double r=std::hypot(x,z)/radius,rib=fold(wx,wz,.30*radius,2,31),gully=std::pow(1-std::abs(2*noise(wx/(.085*radius),4.4,wz/(.085*radius))-1),4);
            y+=tall*(.26*(rib-.5)-.006*gully)*std::clamp((y+.05*tall)/(.3*tall),0.,1.);y-=std::max(0.,r-.9)*1.6*tall;       // it ends inside its own field
            h[size_t(j)*N+i]=float(y);
        }
        lies();wear();blocky();ledges();for(int k=0;k<2;++k)settle();stones();shore(radius);pyramid();
    }
    // Where rock and ice meet. The glacier comes from `flow`: it piles up there and breaks into tilted blocks. In the lee the ice carries away
    // what falls from the walls: a tail of stones that grows thinner. cover: 0 rock, 1 ice, -1 rubble.
    static double smooth_(double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);}
    void shore(double radius){
        cover.assign(size_t(N)*N,0.f);
        for(int j=0;j<N;++j)for(int i=0;i<N;++i){
            const double x=(i-N*.5)*cell,z=(j-N*.5)*cell,r=std::hypot(x,z)/radius,a=std::atan2(z,x)-flow,c=std::cos(a);float& q=h[size_t(j)*N+i];const double sink=std::max(0.,r-.62)*radius*.9,base=ice0?ice0(x,z):0.;if(r>1.18)q=std::max(q,float(base-6-sink));if(r>1.18)continue;if(r<.45){if(q<base-6){q=float(base-6);cover[size_t(j)*N+i]=1;}continue;}const double in_=smooth_((r-.45)/.15);      // slopes away under the ice: a cliff here made the smooth surface swing up into a ring of stakes
            const double edge=std::clamp((1.18-r)/.14,0.,1.),up=std::clamp((c-.05)/.75,0.,1.),lee=std::clamp((-c-.45)/.5,0.,1.);
            const double along=x*std::cos(flow)+z*std::sin(flow),across=-x*std::sin(flow)+z*std::cos(flow);          // blocks: broken across the push, each tilted its own way
            const double bx=along/11+1.3*noise(across/60,3,along/60),bz=across/19,ix=std::floor(bx),iz=std::floor(bz+.5*std::fmod(std::abs(ix),2.));const double tilt=(bx-ix)*(.5+rnd(int(ix),41,int(iz)))+(bz-std::floor(bz))*(rnd(int(ix),42,int(iz))-.5);
            const double near_=std::clamp((.98-r)/.30,0.,1.),block=noise(x/47,8,z/47)*rnd(int(ix),43,int(iz));const double ice=base-6*(1-up*in_)-9*(1-edge)-sink*(1-up*edge)+in_*up*edge*(1.5+3*near_+near_*near_*(15*block+5*tilt));      // whole and smooth far out, broken only against the rock
            const double tail=std::clamp((1.0-r)/.38,0.,1.),stones=base-6-sink*(1-.8*lee*tail)+in_*lee*tail*(9.5*noise(x/(.11*radius),6,z/(.11*radius))+5*fold(x,z,17,4,71)-7*std::abs(across)/(.42*radius));      // runs out in patches, no rim
            if(ice>q&&ice>=stones){q=float(ice);cover[size_t(j)*N+i]=1;}else if(stones>q){q=float(stones);cover[size_t(j)*N+i]=-1;}
        }
    }
    // Rain and melt water: drops run downhill, take rock where they are fast and leave it where they slow down.
    void wear(){
        uint32_t s=seed|1u;const auto next=[&]{s^=s<<13;s^=s>>17;s^=s<<5;return s/4294967296.;};
        for(int n=0;n<3000;++n){
            double x=2+next()*(N-5),z=2+next()*(N-5),dx=0,dz=0,speed=1,water=1,load=0;
            for(int step=0;step<70;++step){
                const int i=int(x),j=int(z);const double u=x-i,v=z-j;const size_t q=size_t(j)*N+i;const double a=h[q],b=h[q+1],c=h[q+N],e=h[q+N+1];
                const double gx=(b-a)*(1-v)+(e-c)*v,gz=(c-a)*(1-u)+(e-b)*u,y=(a*(1-u)+b*u)*(1-v)+(c*(1-u)+e*u)*v;
                dx=dx*.12-gx*.88;dz=dz*.12-gz*.88;const double l=std::hypot(dx,dz);if(l<1e-6)break;dx/=l;dz/=l;const double X=x+dx,Z=z+dz;if(X<2||Z<2||X>N-3||Z>N-3)break;
                const int I=int(X),J=int(Z);const double U=X-I,V=Z-J;const size_t Q=size_t(J)*N+I;const double y1=(h[Q]*(1-U)+h[Q+1]*U)*(1-V)+(h[Q+N]*(1-U)+h[Q+N+1]*U)*V,fall=y-y1;
                const double most=std::max(fall/cell,.02)*speed*water*1.6;double give=0;
                if(fall<0){give=std::min(load,-fall);}else if(load>most)give=(load-most)*.25;else give=-std::min((most-load)*.28,fall*.8);
                load-=give;const double w[4]={(1-u)*(1-v),u*(1-v),(1-u)*v,u*v};h[q]+=float(give*w[0]);h[q+1]+=float(give*w[1]);h[q+N]+=float(give*w[2]);h[q+N+1]+=float(give*w[3]);
                speed=std::sqrt(std::max(0.,speed*speed+fall*.4));water*=.975;x=X;z=Z;
            }
        }
    }
    // Broken rock instead of grooves: the terrain's lattice in space, not in plan, so a steep wall gets shoulders, cracks and overhang-like steps at every height.
    // Meant as metres out of the wall; in a height field that is more metres up, the steeper the wall.
    void blocky(){
        const std::vector<float> o=h;for(int j=1;j<N-1;++j)for(int i=1;i<N-1;++i){const size_t q=size_t(j)*N+i;const double y=o[q];if(y<-20)continue;const double x=(i-N*.5)*cell,z=(j-N*.5)*cell,gx=(o[q+1]-o[q-1])/(2*cell),gz=(o[q+N]-o[q-N])/(2*cell),steep=std::sqrt(1+gx*gx+gz*gz);
            double out=0,size=78,much=17;for(int k=0;k<4;++k){out+=much*(Broken::at(seed+k*7919u,x/size+.31*k,(y+.25*x)/(size*.8),z/size-.17*k)-.06);size*=.41;much*=.45;}
            out+=3.2*block(x,y,z,17,101)+1.5*block(x,y,z,7.5,102);h[q]=float(y+out*std::min(steep,3.2)*std::clamp((y+5)/25,0.,1.));}
    }
    // Jointed rock: three sets of cracks, two steep ones that cross and one that dips across them, cut it into blocks; each stands out or back a little on its own. -.5 to .5
    double block(double x,double y,double z,double size,int k)const{
        const double a=2*M_PI*rnd(k,1,61),b=a+1.0+.5*rnd(k,2,61),w=.35*(noise(x/(3*size),y/(3*size)+k,z/(3*size))-.5)*2;
        const double p=(x*std::cos(a)+z*std::sin(a)+.45*y)/size+w,q=(x*std::cos(b)+z*std::sin(b)-.65*y)/(1.35*size)-w,r_=(y+.5*(x*std::sin(a)-z*std::cos(a)))/(.8*size)+w;
        return rnd(int(std::floor(p)),k*31+int(std::floor(q)),int(std::floor(r_)))-.5;
    }
    // After the streets are cut: where less than `least` metres of rock are left over a cut, it goes altogether, down to the floor. So nothing thin hangs, and the back wall rises into the open.
    // Steep faces: what is narrower than about 10 m along the wall would be a fold from top to bottom. It is evened out along the contour only, so walls keep their steepness; blocks and beds come from layered().
    void iron(){
        const std::vector<float> was=h;const int R=5,far=4;for(int j=R+far;j<N-R-far;++j)for(int i=R+far;i<N-R-far;++i){const size_t q=size_t(j)*N+i;if(was[q]<-20)continue;
            const double gx=(was[q+far]-was[q-far])/(2*far*cell),gz=(was[q+size_t(far)*N]-was[q-size_t(far)*N])/(2*far*cell),g=std::hypot(gx,gz),part=smooth_((g-1.1)/1.2);if(part<=0)continue;const double tx=-gz/g,tz=gx/g;double sum=0,all=0;
            for(int a=-R;a<=R;++a){const double w=R+1-std::abs(a),x=i+a*tx,z=j+a*tz;const int k=int(x),l=int(z);const double u=x-k,v=z-l;const float* f=&was[size_t(l)*N+k];const double y=(f[0]*(1-u)+f[1]*u)*(1-v)+(f[N]*(1-u)+f[N+1]*u)*v;if(std::abs(y-was[q])>14)continue;sum+=w*y;all+=w;}
            if(all>0)h[q]+=float(part*(sum/all-was[q]));}
    }
    void unroof(double least){
        iron();
        std::vector<float> sunk(h.size(),1e9f);std::vector<const Hole*> all;for(const Hole& q:holes)all.push_back(&q);std::sort(all.begin(),all.end(),[](const Hole* a,const Hole* b){return a->c.y+a->h.y>b->c.y+b->h.y;});
        for(const Hole* q:all){const double reach=std::hypot(q->h.x,q->h.z)+cell,top_=q->c.y+q->h.y,low=q->c.y-q->h.y-.3;const int i0=std::max(0,int((q->c.x-reach)/cell+N*.5)),i1=std::min(N-1,int((q->c.x+reach)/cell+N*.5)+1),j0=std::max(0,int((q->c.z-reach)/cell+N*.5)),j1=std::min(N-1,int((q->c.z+reach)/cell+N*.5)+1);
            for(int j=j0;j<=j1;++j)for(int i=i0;i<=i1;++i){const P e{(i-N*.5)*cell-q->c.x,0,(j-N*.5)*cell-q->c.z};if(std::abs(e.dot(q->u))>q->h.x+.6*cell||std::abs(e.dot(q->w))>q->h.z+.6*cell)continue;float& v=h[size_t(j)*N+i];if(v>low&&v<top_+least)v=float(low);if(v<=low+.01)sunk[size_t(j)*N+i]=std::min(sunk[size_t(j)*N+i],float(low));}}
        // The edge of what was taken away follows every wrinkle of the slope and would stand as a row of fins, 40 m high. Fins narrower than about 8 m go too.
        for(int turn=0;turn<3;++turn){const std::vector<float> was=sunk;const int R=4;for(int j=R;j<N-R;++j)for(int i=R;i<N-R;++i){const size_t q=size_t(j)*N+i;if(was[q]<1e8f||h[q]<0)continue;int cut=0,all_=0;float low=1e9f;for(int b=-R;b<=R;++b)for(int a=-R;a<=R;++a){if(a*a+b*b>R*R+1)continue;++all_;const float v=was[size_t(j+b)*N+i+a];if(v<1e8f){++cut;low=std::min(low,std::max(v,h[size_t(j+b)*N+i+a]));}}
            if(cut*100>all_*54&&h[q]>low+3){h[q]=low;sunk[q]=low;}}}
        // The cut then falls 40 m from one grid point to the next, and its face shows the steps of the grid as organ pipes. Over 4 m beside it the height goes down with the smoothed outline: one even wall, which the beds break up.
        {const int R=4;const std::vector<float> was=h;for(int j=R;j<N-R;++j)for(int i=R;i<N-R;++i){const size_t q=size_t(j)*N+i;if(sunk[q]<1e8f||was[q]<0)continue;double in_=0,all_=0,low=0;for(int b=-R;b<=R;++b)for(int a=-R;a<=R;++a){const double w=std::max(0.,1-std::hypot(a,b)/(R+.5));if(w<=0)continue;all_+=w;const float v=sunk[size_t(j+b)*N+i+a];if(v<1e8f){in_+=w;low+=w*v;}}
            if(in_<=0)continue;low/=in_;if(was[q]>low+2)h[q]=float(low+(was[q]-low)*smooth_(1.08-2.1*in_/all_));}}
        foot();layered();for(int turn=0,calm_=0;turn<6&&calm_<2;++turn)calm_=drop(turn&1?.5:0.)>0?0:calm_+1;pyramid();      // the beds stay as they are, or new lumps come loose
    }
    // Scree: stones break off steep rock, roll down the fall line and stop where it is no steeper than they can lie (about 35 degrees). They fill the foot of the walls and the gullies.
    void stones(){
        rest.assign(size_t(N)*N,0.f);uint32_t s=seed^0x5bd1e995u;s|=1u;const auto next=[&]{s^=s<<13;s^=s>>17;s^=s<<5;return s/4294967296.;};
        for(int n=0;n<260000;++n){int i=2+int(next()*(N-5)),j=2+int(next()*(N-5));{const size_t q=size_t(j)*N+i;const double gx=(h[q+1]-h[q-1])/(2*cell),gz=(h[q+N]-h[q-N])/(2*cell);if(h[q]<4||gx*gx+gz*gz<1.7*1.7)continue;}
            for(int step=0;step<600;++step){const size_t q=size_t(j)*N+i;int bi=0,bj=0;double fall=0;for(int b=-1;b<2;++b)for(int a=-1;a<2;++a)if(a||b){const double f=(h[q]-h[size_t(j+b)*N+i+a])/(cell*(a&&b?1.41421356:1.));if(f>fall){fall=f;bi=a;bj=b;}}
                if(fall<.70){h[q]+=.16f;rest[q]+=.16f;break;}i+=bi;j+=bj;if(i<2||j<2||i>N-3||j>N-3)break;}}
    }
    std::vector<float> rest;                                                // metres of loose stones on the rock
    double bedded(double y,double x,double z)const{return y-dipX*x-dipZ*z+7*(noise(x/90,3,z/90)-.5)+4*(noise(x/17,29,z/17)-.5);}
    // Hard beds stand as walls, soft ones wear back to ledges.
    void ledges(){
        std::vector<float> crown(h),row(h.size());const int R=int(26/cell);for(int j=0;j<N;++j)for(int i=0;i<N;++i){float v=-1e9f;for(int a=std::max(0,i-R);a<=std::min(N-1,i+R);++a)v=std::max(v,h[size_t(j)*N+a]);row[size_t(j)*N+i]=v;}
        for(int j=0;j<N;++j)for(int i=0;i<N;++i){float v=-1e9f;for(int a=std::max(0,j-R);a<=std::min(N-1,j+R);++a)v=std::max(v,row[size_t(a)*N+i]);crown[size_t(j)*N+i]=v;}
        for(int j=0;j<N;++j)for(int i=0;i<N;++i){
            float& q=h[size_t(j)*N+i];if(q<-20)continue;const double x=(i-N*.5)*cell,z=(j-N*.5)*cell,y=bedded(q,x,z);const size_t k=size_t(std::upper_bound(bed.begin(),bed.end(),y)-bed.begin());if(k<1||k>=bed.size())continue;
            const double a=bed[k-1],e=bed[k],t=(y-a)/(e-a),p=1.4+2.8*hard[k-1]*(.4+.9*noise(x/40,17,z/40));const double c=t<.5?.5*std::pow(2*t,p):1-.5*std::pow(2-2*t,p);const double much=std::clamp((noise(x/75,23+q/60,z/75)-.42)*3,.0,1.);q+=float((c-t)*(e-a)*(.50+.28*much)*std::clamp((crown[size_t(j)*N+i]-q-6)/30.,0.,1.));       // a wall breaks into ledges here and stays whole there
        }
    }
    void settle(){                                                        // loose rock comes to rest: nothing but walls stays steeper than it can stand
        std::vector<float> o=h;for(int j=1;j<N-1;++j)for(int i=1;i<N-1;++i){const size_t q=size_t(j)*N+i;const double m=(o[q-1]+o[q+1]+o[q-N]+o[q+N])*.25;h[q]=float(o[q]+(m-o[q])*.22);}
    }
    void pyramid(){
        static std::atomic<uint64_t> next{1};
        boundsKey=next.fetch_add(1,std::memory_order_relaxed);
        level.assign(1,std::vector<Range>(size_t(N)*N));for(int j=0;j<N;++j)for(int i=0;i<N;++i){float lo=1e9f,hi=-1e9f;for(int b=-1;b<3;++b)for(int a=-1;a<3;++a){const float v=h[size_t(std::clamp(j+b,0,N-1))*N+std::clamp(i+a,0,N-1)];lo=std::min(lo,v);hi=std::max(hi,v);}level[0][size_t(j)*N+i]={lo-1.2f,hi+1.2f};auto& w=level[0][size_t(j)*N+i];const float more=.27f*(hi-lo);w.lo-=more;w.hi+=more;}
        const std::vector<Range> plain=loose.empty()?std::vector<Range>{}:level[0];
        if(!loose.empty()){const int R=int(most_/cell)+1;auto& f=level[0];std::vector<Range> g(f);for(int turn=0;turn<2;++turn){for(int j=0;j<N;++j)for(int i=0;i<N;++i){Range w{1e9f,-1e9f};for(int a=-R;a<=R;++a){const Range& e=f[turn?size_t(std::clamp(j+a,0,N-1))*N+i:size_t(j)*N+std::clamp(i+a,0,N-1)];w.lo=std::min(w.lo,e.lo);w.hi=std::max(w.hi,e.hi);}g[size_t(j)*N+i]=w;}f=g;}}      // the beds move a spot sideways by up to most_: what a box holds must reach as far
        if(!loose.empty())tighten(plain);
        for(int n=N/2;n>=1;n/=2){const auto& p=level.back();std::vector<Range> q(size_t(n)*n);for(int j=0;j<n;++j)for(int i=0;i<n;++i){Range r{1e9f,-1e9f};for(int b=0;b<2;++b)for(int a=0;a<2;++a){const Range& e=p[size_t(2*j+b)*2*n+2*i+a];r.lo=std::min(r.lo,e.lo);r.hi=std::max(r.hi,e.hi);}q[size_t(j)*n+i]=r;}level.push_back(std::move(q));}
    }
    // The boxes above allow for every move a bed could make, so on a steep wall they were 20 m and more too high and every ray searched through empty air (22 Dec 2026: four fifths of all time at the rock island).
    // Here each column is asked where the rock really begins and ends: solid below lo, air above hi. A box then covers its own four corners and the next ones round them, and the fine relief.
    void tighten(const std::vector<Range>& plain){
        auto& f=level[0];const std::vector<Range> wide=f;std::vector<Range> col(size_t(N)*N,Range{1e9f,-1e9f});const auto moved=[&](int i,int j){const Loose& q=loose[size_t(j)*N+i];return std::max(q.much,q.step)>.004f;};
        const auto each=[&](auto&& one){std::atomic<int> next{0};std::vector<std::thread> t;for(int k=0;k<8;++k)t.emplace_back([&]{for(int j;(j=next++)<N;)one(j);});for(auto& q:t)q.join();};
        each([&](int j){for(int i=0;i<N;++i){const size_t q=size_t(j)*N+i;bool any=false;for(int b=-1;b<2;++b)for(int a=-1;a<2;++a)any=any||moved(std::clamp(i+a,0,N-1),std::clamp(j+b,0,N-1));if(!any)continue;
            const double x=(i-N*.5)*cell,z=(j-N*.5)*cell,r=std::max(20.,std::hypot(x,z));double lo=1e9,hi=-1e9;for(int s=-9;s<=9;++s){const double m=1-s*(most_/9)/r,y=grid(x*m,z*m);lo=std::min(lo,y);hi=std::max(hi,y);}lo-=.6;hi+=.6;      // base() is the plain ground somewhere on this short line
            const double step=.3;double top=hi,low=lo;while(top>lo&&top>base({x,top,z}))top-=step;while(low<hi&&low<=base({x,low,z}))low+=step;col[q]={float(std::min(low-step,top)),float(std::max(top+step,low))};}});
        each([&](int j){for(int i=0;i<N;++i){const size_t q=size_t(j)*N+i;Range w{1e9f,-1e9f};bool any=false;for(int b=-1;b<3;++b)for(int a=-1;a<3;++a){const Range& e=col[size_t(std::clamp(j+b,0,N-1))*N+std::clamp(i+a,0,N-1)];if(e.lo>e.hi)continue;any=true;w.lo=std::min(w.lo,e.lo);w.hi=std::max(w.hi,e.hi);}
            const Range& p=plain[q];if(!any){f[q]=p;continue;}const float more=1.2f+.12f*(w.hi-w.lo);w={std::min(w.lo-more,p.lo),std::max(w.hi+more,p.hi)};f[q]={std::max(w.lo,wide[q].lo),std::min(w.hi,wide[q].hi)};}});
    }
    // Smooth through the grid points; gradient included.
    double grid(double x,double z,double* gx=nullptr,double* gz=nullptr)const{
        const double a=std::clamp(x/cell+N*.5,1.,N-2.001),b=std::clamp(z/cell+N*.5,1.,N-2.001);const int i=int(a),j=int(b);const double u=a-i,v=b-j;
        const auto w=[](double t,double* q,double* g){q[0]=((2-t)*t-1)*t/2;q[1]=((3*t-5)*t*t+2)/2;q[2]=((4-3*t)*t+1)*t/2;q[3]=(t-1)*t*t/2;g[0]=(4*t-3*t*t-1)/2;g[1]=(9*t*t-10*t)/2;g[2]=(8*t-9*t*t+1)/2;g[3]=(3*t*t-2*t)/2;};
        double wu[4],gu[4],wv[4],gv[4];w(u,wu,gu);w(v,wv,gv);double y=0,dx=0,dz=0;for(int q=0;q<4;++q){const float* p=&h[size_t(j+q-1)*N+i-1];double r=0,s=0;for(int k=0;k<4;++k){r+=p[k]*wu[k];s+=p[k]*gu[k];}y+=r*wv[q];dx+=s*wv[q];dz+=r*gv[q];}
        if(gx)*gx=dx/cell;if(gz)*gz=dz/cell;return y;
    }
    // Cuts and joints can leave a lump that hangs on nothing. On a lattice of a metre round the town: what is not joined to the mountain falls, that is, it becomes a cut of its own.
    int drop(double off=0){                                                // off: the lattice moved by that much, or what hangs on a single lattice point is taken for joined
        if(holes.empty())return 0;P a{1e9,1e9,1e9},b{-1e9,-1e9,-1e9};for(const Hole& q:holes){const double r=std::max(q.h.x,q.h.z)*1.42+7;a={std::min(a.x,q.c.x-r),std::min(a.y,q.c.y-q.h.y-7),std::min(a.z,q.c.z-r)};b={std::max(b.x,q.c.x+r),std::max(b.y,q.c.y+q.h.y+40),std::max(b.z,q.c.z+r)};}
        a.x=std::floor(std::max(a.x,-half+8));a.z=std::floor(std::max(a.z,-half+8));a.y=std::floor(a.y);a=a+P{off,off,off};b.x=std::min(b.x,half-8);b.z=std::min(b.z,half-8);const int X=int(b.x-a.x)+1,Y=int(b.y-a.y)+1,Z=int(b.z-a.z)+1;if(X<3||Y<3||Z<3||size_t(X)*size_t(Y)*size_t(Z)>120000000u)return 0;
        std::vector<uint8_t> s(size_t(X)*size_t(Y)*size_t(Z));const auto id=[&](int i,int j,int k){return (size_t(k)*size_t(Y)+size_t(j))*size_t(X)+size_t(i);};std::vector<std::thread> pool;const int R=int(most_/cell)+2;
        for(int w=0;w<8;++w)pool.emplace_back([&,w]{for(int k=w;k<Z;k+=8)for(int i=0;i<X;++i){const double x=a.x+i,z=a.z+k;const int ci=int(x/cell+N*.5),cj=int(z/cell+N*.5);float lo=1e9f,hi=-1e9f;for(int f=std::max(0,cj-R);f<=std::min(N-1,cj+R+1);++f)for(int e=std::max(0,ci-R);e<=std::min(N-1,ci+R+1);++e){const float v=h[size_t(f)*N+e];lo=std::min(lo,v);hi=std::max(hi,v);}
            for(int j=0;j<Y;++j){const double y=a.y+j;s[id(i,j,k)]=y<=lo?1:y>hi?0:y<=base({x,y,z});}}});
        for(auto& q:pool)q.join();
        for(const Hole& q:holes){const double r=q.h.size();const auto from=[&](double v,double o){return std::max(0,int(v-r-o));};const auto to=[&](double v,double o,int m){return std::min(m-1,int(v+r-o)+1);};
            for(int k=from(q.c.z,a.z);k<=to(q.c.z,a.z,Z);++k)for(int j=from(q.c.y,a.y);j<=to(q.c.y,a.y,Y);++j)for(int i=from(q.c.x,a.x);i<=to(q.c.x,a.x,X);++i){const P e=P{a.x+i,a.y+j,a.z+k}-q.c;if(std::abs(e.dot(q.u))<q.h.x&&std::abs(e.dot(q.v))<q.h.y&&std::abs(e.dot(q.w))<q.h.z)s[id(i,j,k)]=0;}}
        int fell=0;long much=0;std::vector<size_t> st;for(size_t n=0;n<s.size();++n){if(s[n]!=1)continue;st.assign(1,n);s[n]=2;bool deep=false;long m=0;int lo[3]={1<<30,1<<30,1<<30},hi[3]={-1,-1,-1};
            while(!st.empty()){const size_t q=st.back();st.pop_back();const int c[3]={int(q%size_t(X)),int(q/size_t(X)%size_t(Y)),int(q/size_t(X)/size_t(Y))};++m;deep|=!c[1]||!c[0]||!c[2]||c[0]==X-1||c[2]==Z-1;for(int k=0;k<3;++k){lo[k]=std::min(lo[k],c[k]);hi[k]=std::max(hi[k],c[k]);}
                const auto go=[&](bool in,size_t t){if(in&&s[t]==1){s[t]=2;st.push_back(t);}};go(c[0]>0,q-1);go(c[0]<X-1,q+1);go(c[1]>0,q-size_t(X));go(c[1]<Y-1,q+size_t(X));go(c[2]>0,q-size_t(X)*size_t(Y));go(c[2]<Z-1,q+size_t(X)*size_t(Y));}
            if(!deep&&m<3000&&fell<60){++fell;much+=m;const P c{a.x+(lo[0]+hi[0])*.5,a.y+(lo[1]+hi[1])*.5,a.z+(lo[2]+hi[2])*.5};holes.push_back({c,{1,0,0},{0,1,0},{0,0,1},{(hi[0]-lo[0])*.5+.9,(hi[1]-lo[1])*.5+.9,(hi[2]-lo[2])*.5+.9}});}}
        std::fprintf(stderr,"rock: %d loose lumps taken away, %ld m3\n",fell,much);return fell;
    }
    // THE FOOT. The ice presses against the rock and breaks: a belt of tilted slabs, high in some places, gone in others; and what fell from the walls lies frozen in before them, as angular blocks.
    void foot(){
        if(!ice0)return;std::vector<float> far(h.size(),1e6f),ice(h.size());for(int j=0;j<N;++j)for(int i=0;i<N;++i){const size_t q=size_t(j)*N+i;ice[q]=float(ice0((i-N*.5)*cell,(j-N*.5)*cell));if(h[q]>ice[q]+1.5f&&cover[q]<.5f)far[q]=0;}
        const float a=float(cell),b=float(cell*1.41421356);for(int j=1;j<N-1;++j)for(int i=1;i<N-1;++i){float& v=far[size_t(j)*N+i];v=std::min({v,far[size_t(j)*N+i-1]+a,far[size_t(j-1)*N+i]+a,far[size_t(j-1)*N+i-1]+b,far[size_t(j-1)*N+i+1]+b});}      // distance to bare rock, there and back
        for(int j=N-2;j>0;--j)for(int i=N-2;i>0;--i){float& v=far[size_t(j)*N+i];v=std::min({v,far[size_t(j)*N+i+1]+a,far[size_t(j+1)*N+i]+a,far[size_t(j+1)*N+i+1]+b,far[size_t(j+1)*N+i-1]+b});}
        std::vector<float> add(h.size(),-1e6f);std::vector<signed char> as(h.size(),0);
        for(int j=1;j<N-1;++j)for(int i=1;i<N-1;++i){const size_t q=size_t(j)*N+i;const double d=far[q];if(d<=0||d>24)continue;const double x=(i-N*.5)*cell,z=(j-N*.5)*cell;const double press=std::clamp((noise(x/55,61,z/55)-.42)*2.6,0.,1.),wide=9+13*noise(x/40,62,z/40);if(d>wide||press<=0)continue;
}
        // What is only one or two grid points wide can only stand there as a spike: it goes. The rest gets edges a grid step wide.
        for(int turn=0;turn<3;++turn){const std::vector<float> was=add;for(int j=1;j<N-1;++j)for(int i=1;i<N-1;++i){const size_t q=size_t(j)*N+i;if(was[q]<-1e5f)continue;int n=0;for(int b=-1;b<2;++b)for(int a_=-1;a_<2;++a_)n+=(a_||b)&&was[size_t(j+b)*N+i+a_]>-1e5f;if(n<5){add[q]=-1e6f;as[q]=0;}}}
        {const std::vector<float> was=add;for(int j=1;j<N-1;++j)for(int i=1;i<N-1;++i){const size_t q=size_t(j)*N+i;if(was[q]<-1e5f)continue;double sum=0;for(int b=-1;b<2;++b)for(int a_=-1;a_<2;++a_){const size_t k=size_t(j+b)*N+i+a_;sum+=was[k]>-1e5f?double(was[k]):double(ice[k]);}add[q]=float(.45*was[q]+.55*sum/9);}}
        // Where the ice presses it breaks into plates that climb over each other: steep and crowded at the rock, flatter and fewer farther out. Exact bodies, because one height every .84 m made cardboard of them.
        for(int n=0,made=0;n<60000&&made<1500;++n){const double x0=(rnd(n,91,1)-.5)*(N-40),z0=(rnd(n,91,2)-.5)*(N-40);const int i=int(x0+N*.5),j=int(z0+N*.5);const size_t q=size_t(j)*N+i;const double d=far[q];if(d<=.3||d>24)continue;const double x=x0*cell,z=z0*cell,press=std::clamp((noise(x/55,61,z/55)-.42)*2.6,0.,1.),wide=9+13*noise(x/40,62,z/40);if(d>wide||rnd(n,91,3)>press*(1.15-d/wide))continue;
            bool way=false;for(const auto& w:clear)way=way||std::hypot(x-w[0],z-w[1])<w[2]*.8;if(way)continue;++made;const double gx=far[q+1]-far[q-1],gz=far[q+N]-far[q-N],near_=1-d/wide;const double half=.35+2.9*std::pow(rnd(n,91,4),3.);
            blocks_.plate(x,z,ice[q],half,.14+.16*half*(.5+rnd(n,91,5)),std::atan2(-gz,-gx)+(rnd(n,91,6)-.5)*2.4,(.10+.75*rnd(n,91,7))*(.35+.65*near_),mix(uint32_t(n)*2246822519u^seed));}
        // Fallen rock lies in heaps before the walls it broke from: many small ones, few large, the large ones near the wall. Each is a block of its own (stones.hpp), not a bump in this map. None where people pass.
        for(int n=0,made=0;n<40000&&made<1500;++n){const double x0=(rnd(n,68,1)-.5)*(N-40),z0=(rnd(n,68,2)-.5)*(N-40);const int i=int(x0+N*.5),j=int(z0+N*.5);const size_t q=size_t(j)*N+i;const double d=far[q];if(d<.8||d>60||rnd(n,68,3)>std::exp(-d/14))continue;const double x=x0*cell,z=z0*cell;
            if(noise(x/19,81,z/19)<.36+.22*rnd(n,68,9)||h[q]>ice[q]+.6)continue;bool way=false;for(const auto& w:clear)way=way||std::hypot(x-w[0],z-w[1])<w[2];if(way)continue;++made;
            blocks_.add(x,z,ice[q],(.28+3.6*std::pow(rnd(n,68,4),6.)+.7*rnd(n,68,5)*rnd(n,68,6))*(d>22?.7:1.),mix(uint32_t(n)*2654435761u^seed));}
        for(size_t q=0;q<h.size();++q)if(add[q]>h[q]&&far[q]>0){h[q]=add[q];cover[q]=as[q]==1?1.f:0.f;}
    }
    // LAYERS. One height per spot can only make a steep wall wavy from side to side: every bump runs straight down as a fold. So the beds move sideways: a hard one stands out by up to 3 m, a soft one
    // is worn back, as a function of the height within the tilted beds. That gives ledges, undersides and shadows across the wall. much: how far a spot takes part (broken along the wall, 0 near streets
    // and halls); wave: how the beds bend, the same as in bedded().
    struct Loose {float much,wave,step=0;};std::vector<Loose> loose;std::vector<float> jut;double jut0=0;static constexpr double fine_=.25,most_=3.4;
    void layered(){
        jut0=bed.front();const int n=int((bed.back()-jut0)/fine_)+2;std::vector<float> raw(static_cast<size_t>(n));size_t k=0;double next=jut0;int b=0;double small=0;
        for(int i=0;i<n;++i){const double s=jut0+i*fine_;while(k+1<bed.size()&&s>=bed[k+1])++k;if(s>=next){small=rnd(b,71,1)-.5;next=s+1.3+3.6*rnd(b,72,1);++b;}raw[size_t(i)]=float((hard[std::min(k,hard.size()-1)]-.5)*3.6+small*1.5);}
        jut.assign(raw.size(),0.f);for(int i=0;i<n;++i){float v=0;for(int a=-1;a<2;++a)v+=raw[size_t(std::clamp(i+a,0,n-1))];jut[size_t(i)]=v/3;}      // the edge of a bed is worn round over half a metre
        loose.assign(size_t(N)*N,{0.f,0.f});std::vector<float> calm(size_t(N)*N,1.f);
        for(const Hole& q:holes){const double reach=std::hypot(q.h.x,q.h.z)+16;const int i0=std::max(0,int((q.c.x-reach)/cell+N*.5)),i1=std::min(N-1,int((q.c.x+reach)/cell+N*.5)+1),j0=std::max(0,int((q.c.z-reach)/cell+N*.5)),j1=std::min(N-1,int((q.c.z+reach)/cell+N*.5)+1);
            for(int j=j0;j<=j1;++j)for(int i=i0;i<=i1;++i){const P e{(i-N*.5)*cell-q.c.x,0,(j-N*.5)*cell-q.c.z};const double away=std::hypot(std::max(0.,std::abs(e.dot(q.u))-q.h.x),std::max(0.,std::abs(e.dot(q.w))-q.h.z));float& v=calm[size_t(j)*N+i];v=std::min(v,float(smooth_((away-.8)/3.4)));}}
        for(int j=0;j<N;++j)for(int i=0;i<N;++i){const size_t q=size_t(j)*N+i;const double x=(i-N*.5)*cell,z=(j-N*.5)*cell;const double bare=1-std::clamp(std::max(double(std::abs(cover[q])),rest[q]/.8),0.,1.);loose[q]={float(calm[q]*bare*std::clamp(.15+1.25*noise(x/13,51,z/13),.2,1.2)),float(bedded(0,x,z)+dipX*x+dipZ*z),float(calm[q]*bare*std::clamp((noise(x/48,52,z/48)-.24)*2.4,.34,1.))};}
    }
    // Blocks of three sizes, in places whole and in places shattered; the lattice itself is bent, so no two rows run alike.
    // The same blocks with joints that have a width: the step from one to the next runs over a fifteenth of a block. As a jump it was a slit without a floor: seen from far, black dots in rows and a black gash 15 m long (22 Dec 2026).
    struct Lie {double ca,sa,cb,sb;};Lie lie_[3];      // how the cracks of the three sizes lie; asked for at every step of every ray, so not worked out there
    void lies(){for(int k=7;k<10;++k){const double a=2*M_PI*rnd(k,1,61),b=a+1.0+.5*rnd(k,2,61);lie_[k-7]={std::cos(a),std::sin(a),std::cos(b),std::sin(b)};}}
    double ledged(double x,double y,double z,double size,int k)const{
        const Lie& q=lie_[k-7];const double w=.35*(noise(x/(3*size),y/(3*size)+k,z/(3*size))-.5)*2;
        const double c[3]={(x*q.ca+z*q.sa+.45*y)/size+w,(x*q.cb+z*q.sb-.65*y)/(1.35*size)-w,(y+.5*(x*q.sa-z*q.ca))/(.8*size)+w};int i[3];double t[3];
        for(int n=0;n<3;++n){i[n]=int(std::floor(c[n]));t[n]=c[n]-i[n];}
        // All seven other coefficients are zero up to the joint.
        if(std::max(t[0],std::max(t[1],t[2]))<=.93)return rnd(i[0],k*31+i[1],i[2])-.5;
        for(int n=0;n<3;++n)t[n]=smooth_((t[n]-.93)/.07);
        double s=0;for(int n=0;n<8;++n){const double e=(n&1?t[0]:1-t[0])*(n&2?t[1]:1-t[1])*(n&4?t[2]:1-t[2]);if(e>0)s+=e*rnd(i[0]+(n&1),k*31+i[1]+(n>>1&1),i[2]+(n>>2));}return s-.5;
    }
    double cracked(P p)const{
        const double a=9*(noise(p.x/31,p.y/27+7,p.z/31)-.5),b=9*(noise(p.x/29+5,p.y/33,p.z/29)-.5),x=p.x+a,y=p.y+.6*b,z=p.z+b,some=noise(p.x/24,p.y/19,p.z/24);
        return 3.6*ledged(x,y,z,23,7)+(some>.35?2.2*std::clamp((some-.35)*4,0.,1.)*ledged(x,y,z,9,8):0.)+(some>.52?1.0*std::clamp((some-.52)*5,0.,1.)*ledged(x,y,z,3.4,9):0.);
    }
    double base(P p)const{
        if(loose.empty()||p.y<3)return grid(p.x,p.z);const double a=std::clamp(p.x/cell+N*.5,0.,N-1.001),b=std::clamp(p.z/cell+N*.5,0.,N-1.001);const int i=int(a),j=int(b);const double u=a-i,v=b-j;const Loose* q=&loose[size_t(j)*N+i];
        const double much=(q[0].much*(1-u)+q[1].much*u)*(1-v)+(q[N].much*(1-u)+q[N+1].much*u)*v;if(much<.01)return grid(p.x,p.z);const double wave=(q[0].wave*(1-u)+q[1].wave*u)*(1-v)+(q[N].wave*(1-u)+q[N+1].wave*u)*v;
        const double s=std::clamp((p.y-dipX*p.x-dipZ*p.z+wave-jut0)/fine_,0.,double(jut.size())-1.001);const size_t k=size_t(s);const double step=(q[0].step*(1-u)+q[1].step*u)*(1-v)+(q[N].step*(1-u)+q[N+1].step*u)*v;
        const double out=std::clamp((jut[k]+(jut[k+1]-jut[k])*(s-double(k)))*much+(step>1e-6?cracked(p)*step:0.),-most_,most_)*std::min(1.,(p.y-3)/10);
        const double m=1-out/std::max(20.,std::hypot(p.x,p.z));return grid(p.x*m,p.z*m);
    }
    // Blocks and cracks smaller than the grid. Each octave leaves once it is finer than the pixel.
    double rough(double x,double y,double z,double px)const{
        double s=0,size=2.6,a=.62;for(int i=0;i<6;++i){const double keep=std::clamp(1.6-2.2*px/size,0.,1.);if(keep<=0)break;const double n=noise(x/size+i*13.7,y/(size*.62),z/size);s+=keep*a*(i<3?.5-std::abs(2*n-1):n-.5);size*=.44;a*=.46;}return s;
    }
    double at(double x,double z)const{return std::abs(x)>half||std::abs(z)>half?-tall:grid(x,z);}
    double gap(P p,double px)const{const double y=base(p);return p.y-y>1.3||p.y-y<-1.3?p.y-y:p.y-y-rough(p.x,p.y,p.z,px);}
    // Streets and halls are cut out of the rock as boxes. From a point inside one: how far to where the ray leaves the last of them (they overlap), and which wall it meets there.
    // Until 22 Dec 2026 nobody asked: deep in the mountain no outer surface is near, so rays from a street flew through solid rock and the ice behind the mountain showed between the houses.
    double leave(P o,P d,double t,P& wall)const{
        for(int turn=0;turn<64;++turn){const P p=o+d*(t+2e-3);double most=-1;for(const Hole& q:holes){const P e=p-q.c;const double a[3]={e.dot(q.u),e.dot(q.v),e.dot(q.w)},h[3]={q.h.x,q.h.y,q.h.z},b[3]={d.dot(q.u),d.dot(q.v),d.dot(q.w)};if(std::abs(a[0])>=h[0]||std::abs(a[1])>=h[1]||std::abs(a[2])>=h[2])continue;
                double out=1e30;int k=0;for(int i=0;i<3;++i)if(std::abs(b[i])>1e-12){const double x=((b[i]>0?h[i]:-h[i])-a[i])/b[i];if(x<out){out=x;k=i;}}if(out>most){most=out;const P n=k==0?q.u:k==1?q.v:q.w;wall=n*(b[k]>0?-1.:1.);}}
            if(most<0)return t;t+=2e-3+most;}
        return t;
    }
    // gap(p,px)<=0 without the whole relief: an octave is only computed while those still missing could turn the answer round.
    // An occupancy entry may only answer a sign question. The first
    // encounter, all ambiguous boxes, hit refinement and material normals
    // use the ordinary surface evaluation.
    uint64_t boundsKey=0;
    struct Span {
        double lo,hi;
        static Span around(double v,double r){return {v-r,v+r};}
        void add(double v){lo=std::min(lo,v);hi=std::max(hi,v);}
        Span operator+(Span b)const{return {lo+b.lo,hi+b.hi};}
        Span operator*(double k)const{return k>=0?Span{lo*k,hi*k}:Span{hi*k,lo*k};}
        Span product(Span b)const{
            Span c=*this*b.lo,z=*this*b.hi;c.add(z.lo);c.add(z.hi);return c;
        }
        Span clip(double a,double b)const{return {std::clamp(lo,a,b),std::clamp(hi,a,b)};}
    };
    // Restrict the Catmull-Rom polynomial to [l,r]. Its four Bernstein
    // coefficients enclose it over that entire interval.
    static Span cubicBox(double a,double b,double c,double d,double l,double r){
        const double k=.5*(c-a),m=a-2.5*b+2*c-.5*d,n=.5*(d-a)+1.5*(b-c);
        const auto f=[&](double t){return ((n*t+m)*t+k)*t+b;};
        const auto g=[&](double t){return (3*n*t+2*m)*t+k;};
        double p=f(l),q=f(r),w=(r-l)/3;
        Span range{p,p};range.add(q);range.add(p+w*g(l));range.add(q-w*g(r));
        return range;
    }
    Span gridBox(Span x,Span z)const{
        auto cv=[&](double t){return std::clamp(t/cell+N*.5,1.,N-2.001);};
        const double a=cv(x.lo-.00001),b=cv(x.hi+.00001),c=cv(z.lo-.00001),d=cv(z.hi+.00001);
        Span range{1e100,-1e100};
        for(int i=int(a);i<=int(b);++i){
            const double l=std::max(a-i,0.),r=std::min(b-i,1.);
            for(int j=int(c);j<=int(d);++j){
                Span u[4];
                for(int k=0;k<4;++k){
                    const float* t=&h[size_t(j+k-1)*N+i-1];
                    u[k]=cubicBox(t[0],t[1],t[2],t[3],l,r);
                }
                const double s=std::max(c-j,0.),t=std::min(d-j,1.);
                // Outer Catmull-Rom weights are negative. Inner ones are positive.
                range.add(cubicBox(u[0].lo,u[1].hi,u[2].hi,u[3].lo,s,t).hi);
                range.add(cubicBox(u[0].hi,u[1].lo,u[2].lo,u[3].hi,s,t).lo);
            }
        }
        return range;
    }
    // A quintic value noise has partial derivatives bounded by 1.875
    // per grid unit. Warp the entire box before checking joint crossings.
    Span crackBox(P p,double e)const{
        const double a=9*(noise(p.x/31,p.y/27+7,p.z/31)-.5);
        const double b=9*(noise(p.x/29+5,p.y/33,p.z/29)-.5);
        const double x=p.x+a,y=p.y+.6*b,z=p.z+b;
        const double de=1.876*e+1.e-9,da=9*de*(2./31+1./27),db=9*de*(2./29+1./33);
        const double ex=e+da,ey=e+.6*db,ez=e+db;
        const auto bed=[&](double size,int k)->Span{
            const Lie& q=lie_[k-7];
            const double w=.7*(noise(x/(3*size),y/(3*size)+k,z/(3*size))-.5);
            const double dw=.7*1.876*(ex+ey+ez)/(3*size)+1.e-8;
            const double c[3]={(x*q.ca+z*q.sa+.45*y)/size+w,
                (x*q.cb+z*q.sb-.65*y)/(1.35*size)-w,(y+.5*(x*q.sa-z*q.ca))/(.8*size)+w};
            const double d[3]={(std::abs(q.ca)*ex+std::abs(q.sa)*ez+.45*ey)/size+dw,
                (std::abs(q.cb)*ex+std::abs(q.sb)*ez+.65*ey)/(1.35*size)+dw,
                (ey+.5*(std::abs(q.sa)*ex+std::abs(q.ca)*ez))/(.8*size)+dw};
            int i[3];
            for(int n=0;n<3;++n){
                i[n]=int(std::floor(c[n]));
                if(c[n]-d[n]<i[n]||c[n]+d[n]>i[n]+.93)return {-.500001,.500001};
            }
            const double v=rnd(i[0],k*31+i[1],i[2])-.5;
            return {v,v};
        };
        const Span some=Span::around(noise(p.x/24,p.y/19,p.z/24),de*(2./24+1./19));
        Span result=bed(23,7)*3.6;
        if(some.hi>.35)result=result+bed(9,8).product(((some+Span{-.35,-.35})*4).clip(0,1))*2.2;
        if(some.hi>.52)result=result+bed(3.4,9).product(((some+Span{-.52,-.52})*5).clip(0,1));
        return result;
    }
    Span offsetBox(P p,double e)const{
        if(loose.empty()||p.y+e<3)return {0,0};
        const auto coord=[&](double x){return std::clamp(x/cell+N*.5,0.,N-1.001);};
        const double a=coord(p.x-e),b=coord(p.x+e),c=coord(p.z-e),d=coord(p.z+e);
        if(b-a>1||d-c>1)return {-most_,most_};
        Span much{1e10,-1e10},wave=much,step=much;
        // Extrema of a bilinear field are at clipped grid-cell corners.
        for(int j=0;j<=1+(int(d)>int(c));++j)for(int i=0;i<=1+(int(b)>int(a));++i){
            const double x=i==0?a:i==1?b:std::floor(b);
            const double z=j==0?c:j==1?d:std::floor(d);
            const Loose* q=&loose[size_t(z)*N+int(x)];
            const double u=x-int(x),v=z-int(z);
            const auto part=[&](float Loose::*f){
                return (q[0].*f*(1-u)+q[1].*f*u)*(1-v)+(q[N].*f*(1-u)+q[N+1].*f*u)*v;};
            much.add(part(&Loose::much));wave.add(part(&Loose::wave));step.add(part(&Loose::step));
        }
        if(much.hi<.009999)return {0,0};
        Span s=Span::around(p.y-dipX*p.x-dipZ*p.z-jut0,e*(1+std::abs(dipX)+std::abs(dipZ))+1.e-6);
        s=((s+wave)*(1./fine_)).clip(0,double(jut.size())-1.001);
        const auto val=[&](double t){const size_t k=size_t(t);return jut[k]+(jut[k+1]-jut[k])*(t-double(k));};
        Span parts{val(s.lo),val(s.lo)};parts.add(val(s.hi));
        for(size_t k=size_t(s.lo)+1;k<=size_t(s.hi);++k)parts.add(jut[k]);
        parts=parts+Span{-.00001,.00001};
        Span out=parts.product(much);
        if(step.hi>.00000099){
            Span q=crackBox(p,e).product(step);
            if(step.lo<.00000101)q.add(0.);
            out=out+q;
        }
        if(much.lo<.010001)out.add(0.);
        out=out.clip(-most_,most_);
        const double r=std::hypot(p.x,p.z);
        out=out.product(Span::around((p.y-3)/10,e/10).clip(0,1));
        return out.product(Span{1./std::max(20.,r+1.415*e),1./std::max(20.,r-1.415*e)});
    }
    int proveBox(P p,double e)const{
        const Span m=Span{1,1}+offsetBox(p,e)*(-1);
        const Span hbox=gridBox(Span::around(p.x,e).product(m),Span::around(p.z,e).product(m));
        // All six rough octaves combined are less than 0.575 m.
        if(p.y-e>hbox.hi+.576)return 1;
        if(p.y+e<hbox.lo-.576)return 2;
        return 3;
    }
    int knownSide(P p)const{
        if(!boundsKey||!(std::max(std::abs(p.x),std::max(std::abs(p.y),std::abs(p.z)))<130000.))return 3;
        const int x=int(std::floor(p.x*4)),y=int(std::floor(p.y*4)),z=int(std::floor(p.z*4));
        const auto word=[](int v){return uint64_t(unsigned(v)&0xfffff);};
        const uint64_t id=(uint64_t(1)<<63)|(word(x)<<42)|(word(y)<<22)|(word(z)<<2);
        const auto index=(unsigned(x)*0x9e3779b1u^unsigned(y)*0x85ebca6bu^unsigned(z)*0xc2b2ae35u)>>16;
        struct Side {uint64_t key=0;uint64_t stamps[65536]={};uint8_t seen[65536];};
        static thread_local Side cache;
        if(cache.key!=boundsKey){
            std::fill_n(cache.stamps,65536,uint64_t(0));
            cache.key=boundsKey;
        }
        auto& tag=cache.stamps[index];
        if((tag&~uint64_t(3))!=id){tag=id;cache.seen[index]=1;return 3;}
        if(tag!=id)return int(tag&3);
        if(++cache.seen[index]<9)return 3;
        const int side=proveBox({.25*x+.125,.25*y+.125,.25*z+.125},.12500001);
        tag=id+side;
        return side;
    }

    bool under(P p,double px)const{
        const int side=knownSide(p);
        
        if(side!=3)return side==2;
        return underFull(p,px);
    }
    bool underFull(P p,double px)const{
        const double y=p.y-base(p);if(y>1.3||y<-1.3)return y<=0;double size=2.6,a=.62,part[6],wide[6],rest=0;int n=0;for(int i=0;i<6;++i){const double keep=std::clamp(1.6-2.2*px/size,0.,1.);if(keep<=0)break;part[n]=keep*a;wide[n++]=size;rest+=keep*a*.5;size*=.44;a*=.46;}
        double s=0;for(int i=0;i<n;++i){if(y>s+rest+1e-9)return false;if(y<s-rest-1e-9)return true;const double k=noise(p.x/wide[i]+i*13.7,p.y/(wide[i]*.62),p.z/wide[i]);s+=part[i]*(i<3?.5-std::abs(2*k-1):k-.5);rest-=part[i]*.5;}
        return y-s<=0;
    }
    // Yes or no, for shadow: the same answer as trace(...,nullptr). Like Crust::blocks: the cell that stopped the last similar ray first, no order, and done as soon as the ray dips below all a box holds.
    bool blocks(P o,P d,double from,double far,double pixel)const{
        const int top_=int(level.size())-1;const auto over=[](double v){return 1/(std::abs(v)<1e-12?std::copysign(1e-12,v):v);};const double ix=over(d.x),iy=over(d.y),iz=over(d.z);
        {const Range& r=level.back()[0];const double x0=(-half-o.x)*ix,x1=(half-o.x)*ix,z0=(-half-o.z)*iz,z1=(half-o.z)*iz,y0=(r.lo-o.y)*iy,y1=(r.hi-o.y)*iy;const double e=std::max(std::max(std::min(x0,x1),std::min(z0,z1)),std::max(std::min(y0,y1),from)),f=std::min(std::min(std::max(x0,x1),std::max(z0,z1)),std::min(std::max(y0,y1),far));if(e>f+1e-9*(1+std::abs(f)))return false;}
        const bool above=!under(o+d*from,pixel*from);
        const auto cut=[&](double at){P n;const double t=leave(o,d,at,n);if(t>=far)return false;return under(o+d*t,std::max(.16,pixel*t))||blocks(o,d,t+1e-3,far,pixel);};      // from inside a street or hall: its wall, or out into the open and on
        if(!above&&!holes.empty()&&open(o+d*from))return cut(from);
        double way=1e30;const auto leaf=[&](int i,int j){
            const Range& r=level[0][size_t(j)*N+i];const double lo[3]={i*cell-half,r.lo,j*cell-half},hi[3]={(i+1)*cell-half,r.hi,(j+1)*cell-half},p[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z};double a=from,b=far;
            for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(p[k]<lo[k]||p[k]>hi[k])return false;continue;}double e=(lo[k]-p[k])/v[k],f=(hi[k]-p[k])/v[k];if(e>f)std::swap(e,f);a=std::max(a,e);b=std::min(b,f);}if(a>b)return false;
            const double px=std::max(.16,pixel*a);double was=a;bool ua=under(o+d*a,px);if(above&&ua&&a>from+1e-6){if(holes.empty()||!open(o+d*a))return true;way=std::min(way,a);return false;}
            for(int k=1;k<=5;++k){const double c=a+(b-a)*k/5;const bool ub=under(o+d*c,px);
                if(!ua&&ub){if(holes.empty())return true;double p=was,q=c,gp=gap(o+d*p,px),gq=gap(o+d*q,px);for(int m=0;m<2;++m){const double t=p+(q-p)*std::clamp(gp/(gp-gq),.08,.92),g=gap(o+d*t,px);if(g>0){p=t;gp=g;}else{q=t;gq=g;}}if(!open(o+d*q))return true;way=std::min(way,q);return false;}
                was=c;ua=ub;}
            return false;};
        struct Last {const Crag* of=nullptr;int i=0,j=0;};static thread_local Last last[64];Last& was=last[(d.x>0)|(d.z>0)<<1|(std::abs(d.x)>std::abs(d.z))<<2|std::clamp(int(d.y*8),0,7)<<3];
        // The remembered cell may only answer where the search below would look too. Until 23 Dec 2026 it also answered for rays that had gone in through a street and passed under that cell, which the search leaves out:
        // then the answer hung on what this thread had drawn before, and five players at once got other pictures than one alone.
        const auto asked=[&](int i,int j){const double x0=(i*cell-half-o.x)*ix,x1=((i+1)*cell-half-o.x)*ix,z0=(j*cell-half-o.z)*iz,z1=((j+1)*cell-half-o.z)*iz,e=std::max(std::max(std::min(x0,x1),std::min(z0,z1)),from),f=std::min(std::min(std::max(x0,x1),std::max(z0,z1)),far);if(e>f)return false;
            const Range& r=level[0][size_t(j)*N+i];const double ye=o.y+d.y*e,yf=o.y+d.y*f;return std::min(ye,yf)<=r.hi&&std::max(ye,yf)>=r.lo;};
        if(was.of==this&&(holes.empty()||asked(was.i,was.j))&&leaf(was.i,was.j))return true;
        struct Item {int l,i,j;};Item st[96];int n=0;st[n++]={top_,0,0};
        while(n){
            const Item q=st[--n];if(!q.l){if(leaf(q.i,q.j)){was={this,q.i,q.j};return true;}continue;}
            const int l=q.l-1;const double s=cell*(1<<l);double x[3],z[3];for(int k=0;k<3;++k){x[k]=((2*q.i+k)*s-half-o.x)*ix;z[k]=((2*q.j+k)*s-half-o.z)*iz;}
            const Range* const at=&level[size_t(l)][size_t(2*q.j)*(N>>l)+2*q.i];for(int k=0;k<4;++k){
                const int i=k&1,j=k>>1;const double e=std::max(std::max(std::min(x[i],x[i+1]),std::min(z[j],z[j+1])),from),f=std::min(std::min(std::max(x[i],x[i+1]),std::max(z[j],z[j+1])),far);if(e>f+1e-9*(1+std::abs(f)))continue;
                const Range& r=at[size_t(j)*(N>>l)+i];const double ye=o.y+d.y*e,yf=o.y+d.y*f,least=std::min(ye,yf);if(least>r.hi+1e-6)continue;
                if(least<r.lo-1e-6){if(above&&e<=f&&holes.empty())return true;if(std::max(ye,yf)<r.lo-1e-6)continue;}
                st[n++]={l,2*q.i+i,2*q.j+j};}
        }
        return way<1e29&&cut(way);
    }
    bool open(P p)const{for(const Hole& q:holes){const P e=p-q.c;if(std::abs(e.dot(q.u))<q.h.x&&std::abs(e.dot(q.v))<q.h.y&&std::abs(e.dot(q.w))<q.h.z)return true;}return false;}
    bool trace(P o,P d,double from,double far,double pixel,Hit* out)const{
        struct Item {int l,i,j;double a,b;};Item st[96];int n=0;const int top=int(level.size())-1;const auto span=[&](int l,int i,int j,double& a,double& b){
            const double s=cell*(1<<l);const Range& r=level[size_t(l)][size_t(j)*(N>>l)+i];const double lo[3]={i*s-half,r.lo,j*s-half},hi[3]={(i+1)*s-half,r.hi,(j+1)*s-half},p[3]={o.x,o.y,o.z},v[3]={d.x,d.y,d.z};a=from;b=far;
            for(int k=0;k<3;++k){if(std::abs(v[k])<1e-12){if(p[k]<lo[k]||p[k]>hi[k])return false;continue;}double e=(lo[k]-p[k])/v[k],f=(hi[k]-p[k])/v[k];if(e>f)std::swap(e,f);a=std::max(a,e);b=std::min(b,f);}return a<=b;};
        const bool above=!under(o+d*from,pixel*from);
        const auto cut=[&](double at){P wall;const double t=leave(o,d,at,wall);if(t>=far)return false;const double px=std::max(.002,pixel*t);if(gap(o+d*t,px)>0)return trace(o,d,t+1e-3,far,pixel,out);
            if(out){fill(*out,o+d*t,t,px);out->flat=wall;out->snow=out->ice=out->rubble=0;      // hewn, not planed: the same roughness as outside, along the wall
                const P p=o+d*t;const double e=std::max(.02,px*.6),r=rough(p.x,p.y,p.z,px);P g{(rough(p.x+e,p.y,p.z,px)-r)/e,(rough(p.x,p.y+e,p.z,px)-r)/e,(rough(p.x,p.y,p.z+e,px)-r)/e};g=g-wall*g.dot(wall);out->normal=(wall-g*.7).unit();}return true;};
        if(!above&&!holes.empty()&&std::abs(o.x+d.x*from)<half&&std::abs(o.z+d.z*from)<half&&open(o+d*from))return cut(from);
        Item root{top,0,0,0,0};if(!span(top,0,0,root.a,root.b))return false;st[n++]=root;
        while(n){
            const Item q=st[--n];if(q.l>0){Item c[4];int m=0;for(int k=0;k<4;++k){Item e{q.l-1,2*q.i+(k&1),2*q.j+(k>>1),0,0};if(span(e.l,e.i,e.j,e.a,e.b))c[m++]=e;}std::sort(c,c+m,[](const Item& a,const Item& b){return a.a>b.a;});for(int k=0;k<m;++k)st[n++]=c[k];continue;}
            const double px=std::max(out?.002:.16,pixel*q.a);const int steps=!out?5:px>.6?3:px>.12?6:14;      // light rays (out empty) only ask whether: a hundred of them per pixel, fine steps there were most of the time of a picture
            double a=q.a;bool ua=under(o+d*a,px);
            if(above&&ua&&q.a>from+1e-6){if(!holes.empty()&&open(o+d*a))return cut(a);if(out)fill(*out,o+d*a,a,px);return true;}      // came in below the surface between two cells: this is it, never look on through the rock
            for(int k=1;k<=steps;++k){
                const double b=q.a+(q.b-q.a)*k/steps;const bool ub=under(o+d*b,px);
                if(!ua&&ub){
                    double p=a,r=b,gp=gap(o+d*a,px),gr=gap(o+d*b,px);for(int m=0;m<(out?7:2);++m){const double t=p+(r-p)*std::clamp(gp/(gp-gr),.08,.92),g=gap(o+d*t,px);if(g>0){p=t;gp=g;}else{r=t;gr=g;}}
                    const P at=o+d*r;if(!holes.empty()&&open(at))return cut(r);if(out)fill(*out,at,r,px);return true;
                }
                a=b;ua=ub;
            }
        }
        return false;
    }
    void fill(Hit& q,P p,double t,double px)const{
        double gx,gz,gy=0;if(loose.empty())grid(p.x,p.z,&gx,&gz);else{const double w=std::max(.12,px*.7),c=base(p);gx=(base({p.x+w,p.y,p.z})-c)/w;gz=(base({p.x,p.y,p.z+w})-c)/w;gy=(base({p.x,p.y+w,p.z})-c)/w;}q.t=t;q.at=p;q.flat=P{-gx,1-gy,-gz}.unit();if(placeOnly){q.normal=q.flat;return;}const double e=std::max(.012,px*.6);const double r=rough(p.x,p.y,p.z,px);
        const P g{(rough(p.x+e,p.y,p.z,px)-r)/e,(rough(p.x,p.y+e,p.z,px)-r)/e,(rough(p.x,p.y,p.z+e,px)-r)/e};q.normal=P{-gx-g.x,1-gy-g.y,-gz-g.z}.unit();
        const double y=bedded(p.y,p.x,p.z)+5*(noise(p.x/19,p.y/19,p.z/19)-.5)+1.6*(noise(p.x/4.3,p.y/4.3,p.z/4.3)-.5);const size_t k=size_t(std::clamp<ptrdiff_t>(std::upper_bound(bed.begin(),bed.end(),y)-bed.begin(),1,ptrdiff_t(bed.size())-1));const double low=y-bed[k-1],high=bed[k]-y,edge=std::min(low,high),soft=std::min(3.,.3*(bed[k]-bed[k-1]));const size_t by=low<high?(k>=2?k-2:k-1):std::min(k,hard.size()-1);const double m=.5*std::clamp(1-edge/soft,0.,1.);q.bedTone=(1-m)*hard[k-1]+m*hard[by];q.hue=(1-m)*rnd(int(k-1),91,1)+m*rnd(int(by),91,1);q.joint=std::clamp(1-edge/std::max(.18,px),0.,1.)*std::clamp(1.2-px/.5,0.,1.);
        {const int i=std::clamp(int(p.x/cell+N*.5+.5),0,N-1),j=std::clamp(int(p.z/cell+N*.5+.5),0,N-1);const double k=cover[size_t(j)*N+i];q.ice=std::max(0.,k);q.rubble=std::max(0.,-k);if(!rest.empty())q.rubble=std::max(q.rubble,std::clamp(rest[size_t(j)*N+i]/.8,0.,1.));}
        // Snow lies where the ground is flat enough and out of the wind; a finger's breadth less on every bump.
        // Bumps finer than a few pixels must not decide pixel by pixel: that frayed every edge of the snow.
        // A crack a hand wide holds no drift: how flat it is counts over a metre and a half, or every joint is drawn with a white pen.
        double level_=q.flat.y;if(!loose.empty()){const double w=1.5,gx_=(base({p.x+w,p.y,p.z})-base({p.x-w,p.y,p.z}))/(2*w),gz_=(base({p.x,p.y,p.z+w})-base({p.x,p.y,p.z-w}))/(2*w);level_=std::min(level_,1/std::sqrt(1+gx_*gx_+gz_*gz_)+.06);}
        const double fine=.45*std::clamp(1.3-px/.25,0.,1.),lie=level_*(1-fine)+std::min(q.normal.y,level_+.1)*fine;const double lee=.16*std::clamp(-(q.flat.x*std::cos(flow)+q.flat.z*std::sin(flow)),-.3,1.);const double e_=6,hollow=std::clamp((grid(p.x+e_,p.z)+grid(p.x-e_,p.z)+grid(p.x,p.z+e_)+grid(p.x,p.z-e_)-4*grid(p.x,p.z))/14,-.3,1.)*.30;q.snow=std::clamp((lie-.60+lee+hollow+.16*(noise(p.x/7,2,p.z/7)-.5)+.10*(noise(p.x/.9,5,p.z/.9)-.5)*std::clamp(1.5-px/.5,0.,1.))/(.10+.10*std::clamp(px/.4,0.,1.)),0.,1.);
    }
};
}
