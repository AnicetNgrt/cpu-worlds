#pragma once
// The ground of one island as ONE surface: heights on a grid, blended before they are stored, so nothing lies on top of anything else. PERI_MOON_FIELD=0: the pieces of dust as before.
// Search: boxes of heights in steps of two (highest and lowest per square), down to the single cell, there the exact point on the bilinear patch. The direction of the surface is mixed smoothly from the four corners, so no cell shows.
#include "solid.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <thread>
#include <vector>
namespace moonfield {
using civ::P;
inline bool on(){static const bool k=[]{const char* q=std::getenv("PERI_MOON_FIELD");return !q||*q!='0';}();return k;}
inline double soft(double a,double b,double v){v=std::clamp((v-a)/(b-a),0.,1.);return v*v*(3-2*v);}
struct Bed {double x,z,r,fall,y;};      // something presses its own level into the ground: flat within r, back to the land over fall metres
struct Heap {double x,z,a,b,c,s,h;};      // a drift of dust: half axes a and b, direction, height
struct Calm {double x,z,r,fall;};      // worked ground: whole within r, back to wild land over fall
struct Strip {double ax,az,ay,bx,bz,by,r,fall;};      // a piece of road: level across it, its own slope along it
struct Field {
    std::vector<Strip> strips;double riser=0,reach=0;      // riser: slopes of 5 to 30 % are cut into level steps of this height, within reach of the middle; 0: none
    static constexpr float Hole=-1e6f;
    int n=0;double step=50,e0=0;float low=0,top=0;std::vector<float> h;std::vector<unsigned char> pale,clay,worn,calm;std::vector<short> rim;struct Level {int n;std::vector<float> lo,hi;};std::vector<Level> level;
    size_t at(int i,int k)const{return size_t(k)*size_t(n)+size_t(i);}
    // raw(x,z,pale,clay,inside): height before blending; inside: metres to the edge of the land, below 0 outside
    template<class Raw> void build(double half,double cell,Raw raw,const std::vector<Heap>& heaps,const std::vector<Bed>& beds,const std::vector<Heap>& yards={},const std::vector<Heap>& banks={}){
        step=cell;n=int(2*half/step)+2;e0=-step*(n-1)/2;const size_t N=size_t(n)*size_t(n);std::vector<float> a(N),in(N),p(N),c(N);
        const int hands=std::clamp(int(std::thread::hardware_concurrency()),1,8);const auto rows=[&](auto fn){std::vector<std::thread> t;for(int w=0;w<hands;++w)t.emplace_back([&,w]{for(int k=w;k<n;k+=hands)fn(k);});for(auto& q:t)q.join();};
        rows([&](int k){for(int i=0;i<n;++i){double u=0,v=0,d=0;const size_t q=at(i,k);a[q]=float(raw(e0+i*step,e0+k*step,u,v,d));p[q]=float(u);c[q]=float(v);in[q]=float(d);}});
        for(const Heap& m:heaps){const double R=std::max(m.a,m.b);each(m.x,m.z,R,[&](size_t q,double x,double z){const double u=((x-m.x)*m.c+(z-m.z)*m.s)/m.a,v=(-(x-m.x)*m.s+(z-m.z)*m.c)/m.b,t=u*u+v*v;if(t<1)a[q]+=float(m.h*(1-t)*(1-t));});}
        const int r=std::max(1,int(std::lround(55/step)));for(auto* f:{&a,&p,&c})for(int pass=0;pass<2;++pass){std::vector<float> b(N);      // two boxes one after the other: a tent of about 110 m each way. Where all is level within that distance it stays exactly level
            rows([&](int k){for(int i=0;i<n;++i){double s=0;for(int j=-r;j<=r;++j)s+=(*f)[at(std::clamp(i+j,0,n-1),k)];b[at(i,k)]=float(s/(2*r+1));}});
            rows([&](int k){for(int i=0;i<n;++i){double s=0;for(int j=-r;j<=r;++j)s+=b[at(i,std::clamp(k+j,0,n-1))];(*f)[at(i,k)]=float(s/(2*r+1));}});}
        if(riser>0){std::vector<float> b=a;std::vector<int> cut_(size_t(n),0),open_(size_t(n),0);rows([&](int k){for(int i=2;i<n-2;++i){const size_t q=at(i,k);if(k<2||k>=n-2||in[q]<140)continue;const double x=e0+i*step,z=e0+k*step,far_=std::hypot(x,z);if(far_>reach)continue;const double g=std::hypot(double(a[at(i+2,k)]-a[at(i-2,k)]),double(a[at(i,k+2)]-a[at(i,k-2)]))/(4*step),m=soft(.045,.085,g)*(1-soft(.40,.52,g))*(1-soft(.8*reach,reach,far_));++open_[size_t(k)];if(m<=0)continue;if(m>.5)++cut_[size_t(k)];const double u=a[q]/riser,f=std::floor(u);b[q]+=float((riser*(f+soft(.50,1,u-f))-a[q])*m);}});a=std::move(b);long c=0,w=0;for(int k=0;k<n;++k)c+=cut_[size_t(k)],w+=open_[size_t(k)];std::fprintf(stderr,"moon: ground cut into steps: %ld of %ld points within reach, step %.0f m\n",c,w,riser);}
        for(const Bed& m:beds)each(m.x,m.z,m.r+m.fall,[&](size_t q,double x,double z){const double w=1-soft(m.r,m.r+m.fall,std::hypot(x-m.x,z-m.z));a[q]+=float((m.y-a[q])*w);});
        if(!strips.empty()){std::vector<float> near_(N,1e9f),to(N,0);std::vector<float> keep(N,0);      // every corner of the ground takes the height of the nearest point of road
            for(const Strip& m:strips){const double L=std::hypot(m.bx-m.ax,m.bz-m.az);each((m.ax+m.bx)/2,(m.az+m.bz)/2,m.r+m.fall+L/2,[&](size_t q,double x,double z){const double t=std::clamp(((x-m.ax)*(m.bx-m.ax)+(z-m.az)*(m.bz-m.az))/std::max(1e-6,L*L),0.,1.),l=std::hypot(x-m.ax-(m.bx-m.ax)*t,z-m.az-(m.bz-m.az)*t);if(l<near_[q]){near_[q]=float(l);to[q]=float(m.ay+(m.by-m.ay)*t);keep[q]=float(1-soft(m.r,m.r+m.fall,l));}});}
            for(size_t q=0;q<N;++q)if(keep[q]>0)a[q]+=(to[q]-a[q])*keep[q];}
        for(const Heap& m:banks){const double R=std::max(m.a,m.b);each(m.x,m.z,R,[&](size_t q,double x,double z){const double u=((x-m.x)*m.c+(z-m.z)*m.s)/m.a,v=(-(x-m.x)*m.s+(z-m.z)*m.c)/m.b,e=u*u+v*v;if(e<1)a[q]+=float(m.h*(1-e)*(1-e));});}      // earth from the digging, banked beside the buildings when all is built
        worn.assign(N,0);for(const Heap& m:yards){const double R=std::max(m.a,m.b);each(m.x,m.z,R,[&](size_t q,double x,double z){const double u=((x-m.x)*m.c+(z-m.z)*m.s)/m.a,v=(-(x-m.x)*m.s+(z-m.z)*m.c)/m.b,e=u*u+v*v;if(e<1)worn[q]=(unsigned char)std::min(255.,worn[q]+(255-worn[q])*m.h*(1-e));});}      // where people build, dig and drive
        h.resize(N);rim.resize(N);pale.resize(N);clay.resize(N);low=1e9f;top=-1e9f;for(size_t q=0;q<N;++q){const double out=std::max(0.,45-double(in[q])),drop=out<110?out*out/220:out-55;rim[q]=short(std::clamp(4*(470-out),-4000.,4000.));h[q]=out>640?Hole:float(a[q]-1.7*drop);if(h[q]>Hole)low=std::min(low,h[q]),top=std::max(top,h[q]);pale[q]=(unsigned char)(std::clamp(p[q],0.f,1.f)*255);clay[q]=(unsigned char)(std::clamp(c[q],0.f,1.f)*255);}      // the edge of an island is a wall of rock; it bends over 110 m, a sharp bend would show the grid as teeth
        Level l;l.n=n-1;l.lo.resize(size_t(l.n)*size_t(l.n));l.hi=l.lo;for(int k=0;k<l.n;++k)for(int i=0;i<l.n;++i){const float q[4]={h[at(i,k)],h[at(i+1,k)],h[at(i,k+1)],h[at(i+1,k+1)]};const size_t w=size_t(k)*size_t(l.n)+size_t(i);const float s=*std::min_element(q,q+4);l.lo[w]=s<=Hole?1e9f:s;l.hi[w]=s<=Hole?-1e9f:*std::max_element(q,q+4);}
        level.push_back(std::move(l));while(level.back().n>4){const Level& f=level.back();Level g;g.n=(f.n+1)/2;g.lo.assign(size_t(g.n)*size_t(g.n),1e9f);g.hi.assign(g.lo.size(),-1e9f);for(int k=0;k<f.n;++k)for(int i=0;i<f.n;++i){const size_t w=size_t(k)*size_t(f.n)+size_t(i),v=size_t(k/2)*size_t(g.n)+size_t(i/2);g.lo[v]=std::min(g.lo[v],f.lo[w]);g.hi[v]=std::max(g.hi[v],f.hi[w]);}level.push_back(std::move(g));}
        std::vector<float>().swap(level[0].lo);std::vector<float>().swap(level[0].hi);      // a single cell: from its corners, see hit()
    }
    template<class Fn> void each(double x,double z,double R,Fn fn){for(int k=std::max(0,int(std::ceil((z-R-e0)/step)));k<n&&e0+k*step<=z+R;++k)for(int i=std::max(0,int(std::ceil((x-R-e0)/step)));i<n&&e0+i*step<=x+R;++i)fn(at(i,k),e0+i*step,e0+k*step);}
    double settle(const std::vector<Calm>& all){calm.assign(h.size(),0);for(const Calm& m:all)each(m.x,m.z,m.r+m.fall,[&](size_t q,double x,double z){calm[q]=std::max(calm[q],(unsigned char)(255*(1-soft(m.r,m.r+m.fall,std::hypot(x-m.x,z-m.z)))));});double s=0,n_=0;for(size_t q=0;q<h.size();++q)if(h[q]>Hole)s+=calm[q]/255.,++n_;return s/std::max(1.,n_);}
    double calmAt(double x,double z)const{if(calm.empty())return 0;const double u=(x-e0)/step,v=(z-e0)/step;const int i=std::clamp(int(u),0,n-2),k=std::clamp(int(v),0,n-2);const double a=std::clamp(u-i,0.,1.),b=std::clamp(v-k,0.,1.);return ((calm[at(i,k)]*(1-a)+calm[at(i+1,k)]*a)*(1-b)+(calm[at(i,k+1)]*(1-a)+calm[at(i+1,k+1)]*a)*b)/255;}
    size_t bytes()const{size_t q=h.size()*9+calm.size();for(const Level& l:level)q+=l.lo.size()*8;for(const Marks& m:marks)q+=m.bytes();return q;}
    double height(double x,double z)const{const double u=(x-e0)/step,v=(z-e0)/step;const int i=std::clamp(int(u),0,n-2),k=std::clamp(int(v),0,n-2);const double a=u-i,b=v-k;return (h[at(i,k)]*(1-a)+h[at(i+1,k)]*a)*(1-b)+(h[at(i,k+1)]*(1-a)+h[at(i+1,k+1)]*a)*b;}
    // o,d in the island's own axes. Nearest point with from < t < far, from above or below.
    bool hit(P o,P d,double from,double far,double& t)const{
        if(!n)return false;const double side=step*(n-1),lim[3][2]={{e0,e0+side},{low-.01,top+.01},{e0,e0+side}},O[3]={o.x,o.y,o.z},D[3]={d.x,d.y,d.z};double a=from,b=far;
        for(int j=0;j<3;++j){if(std::abs(D[j])<1e-13){if(O[j]<lim[j][0]||O[j]>lim[j][1])return false;continue;}double p=(lim[j][0]-O[j])/D[j],q=(lim[j][1]-O[j])/D[j];if(p>q)std::swap(p,q);a=std::max(a,p);b=std::min(b,q);}
        if(!(a<b))return false;const double U=(o.x-e0)/step,V=(o.z-e0)/step,du=d.x/step,dv=d.z/step,nudge=1e-5/std::max(1e-7,std::max(std::abs(du),std::abs(dv)));      // a hundred thousandth of a cell
        int L=int(level.size())-1;
        for(int turn=0;turn<20000&&a<b;++turn){const double m=std::min(b,a+std::min(nudge,1e3)),u=U+du*m,v=V+dv*m;const int i=std::clamp(int(std::floor(u)),0,n-2),k=std::clamp(int(std::floor(v)),0,n-2);const Level& l=level[size_t(L)];const int I=i>>L,K=k>>L;const double w=double(1<<L);
            double e=b;if(du>1e-15)e=std::min(e,((I+1)*w-U)/du);else if(du<-1e-15)e=std::min(e,(I*w-U)/du);if(dv>1e-15)e=std::min(e,((K+1)*w-V)/dv);else if(dv<-1e-15)e=std::min(e,(K*w-V)/dv);e=std::max(e,m);
            const double y0=o.y+d.y*a,y1=o.y+d.y*e;const size_t q=size_t(K)*size_t(l.n)+size_t(I);float under,over;if(L)under=l.lo[q],over=l.hi[q];else{const size_t w0=at(I,K),w1=w0+size_t(n);const float a0=h[w0],a1=h[w0+1],a2=h[w1],a3=h[w1+1];under=std::min(std::min(a0,a1),std::min(a2,a3));if(under<=Hole)under=1e9f,over=-1e9f;else over=std::max(std::max(a0,a1),std::max(a2,a3));}
            if(std::min(y0,y1)>over||std::max(y0,y1)<under){a=e;if(L+1<int(level.size()))++L;continue;}
            if(L){--L;continue;}
            const double h0=h[at(i,k)],h1=h[at(i+1,k)],h2=h[at(i,k+1)],h3=h[at(i+1,k+1)],A=h1-h0,B=h2-h0,C=h3-h1-h2+h0,u0=U-i,v0=V-k;      // o.y+d.y s = h0+A u+B v+C u v
            const double q2=-C*du*dv,q1=d.y-A*du-B*dv-C*(u0*dv+v0*du),q0=o.y-h0-A*u0-B*v0-C*u0*v0;double s[2]={1e30,1e30};
            if(std::abs(q2)<1e-14){if(std::abs(q1)>1e-14)s[0]=-q0/q1;}else{const double g=q1*q1-4*q2*q0;if(g>=0){const double r=std::sqrt(g),f=-.5*(q1+(q1<0?-r:r));s[0]=f/q2;if(f!=0)s[1]=q0/f;if(s[0]>s[1])std::swap(s[0],s[1]);}}
            for(double c:s)if(c>from&&c<far&&c>=a-nudge&&c<=e+nudge){const double p=std::clamp(u0+du*c,0.,1.),r=std::clamp(v0+dv*c,0.,1.);if((rim[at(i,k)]*(1-p)+rim[at(i+1,k)]*p)*(1-r)+(rim[at(i,k+1)]*(1-p)+rim[at(i+1,k+1)]*p)*r<0)continue;t=c;return true;}      // the lower end of the wall follows a smooth line, not the cells
            a=e;}
        return false;}
    // TRACKS AND SCORCH on a map of its own, finer than the heights. Each level is the mean of the one below, so a track narrower than a pixel keeps its share and never flickers.
    struct Stroke {double x0,z0,x1,z1,w,k;bool burn=false;};struct Dots {int n;std::vector<unsigned char> wear,burn;};struct Marks {int n=0,wide=0;std::vector<uint32_t> where;std::vector<unsigned char> dot;      // where: the square of 16 x 16 dots, 0: empty; dot: wear, burn, wear, burn ..
        void pack(const Dots& m){n=m.n;wide=(n+15)/16;where.assign(size_t(wide)*size_t(wide),0);uint32_t used_=1;for(int pass=0;pass<2;++pass){if(pass)dot.assign(size_t(used_)*512,0);for(int K=0;K<wide;++K)for(int I=0;I<wide;++I){uint32_t& to=where[size_t(K)*size_t(wide)+size_t(I)];if(pass&&!to)continue;bool any=false;for(int k=16*K;k<std::min(n,16*K+16);++k)for(int i=16*I;i<std::min(n,16*I+16);++i){const size_t q=size_t(k)*size_t(n)+size_t(i);if(pass){unsigned char* d=&dot[size_t(to)*512+size_t((k&15)*32+(i&15)*2)];d[0]=m.wear[q];d[1]=m.burn[q];}else any|=m.wear[q]||m.burn[q];}if(!pass&&any)to=used_++;}}}
        const unsigned char* get(int i,int k)const{return &dot[size_t(where[size_t(k>>4)*size_t(wide)+size_t(i>>4)])*512+size_t((k&15)*32+(i&15)*2)];}
        size_t bytes()const{return where.size()*4+dot.size();}};double fine=0;std::vector<Marks> marks;
    void draw(const std::vector<Stroke>& all,double cell){
        const double side=step*(n-1);fine=cell;Dots m;m.n=int(side/cell)+1;const size_t N=size_t(m.n)*size_t(m.n);m.wear.assign(N,0);m.burn.assign(N,0);
        for(const Stroke& s:all){const double dx=s.x1-s.x0,dz=s.z1-s.z0,l2=dx*dx+dz*dz;const auto cellOf=[&](double v){return std::clamp(int((v-e0)/cell),0,m.n-1);};std::vector<unsigned char>& to=s.burn?m.burn:m.wear;
            for(int k=cellOf(std::min(s.z0,s.z1)-s.w);k<=cellOf(std::max(s.z0,s.z1)+s.w);++k)for(int i=cellOf(std::min(s.x0,s.x1)-s.w);i<=cellOf(std::max(s.x0,s.x1)+s.w);++i){const double x=e0+(i+.5)*cell-s.x0,z=e0+(k+.5)*cell-s.z0,u=l2>0?std::clamp((x*dx+z*dz)/l2,0.,1.):0,q=std::hypot(x-u*dx,z-u*dz);if(q>=s.w)continue;
                unsigned char& c=to[size_t(k)*size_t(m.n)+size_t(i)];c=std::max(c,(unsigned char)(255*std::clamp(s.k,0.,1.)*(1-soft(s.w*.45,s.w,q))));}}
        marks.clear();std::vector<Dots> all_;const auto keep_=[&]{marks.emplace_back();marks.back().pack(all_.back());};all_.push_back(std::move(m));keep_();while(all_.back().n>8){const Dots& f=all_.back();Dots g;g.n=f.n/2;g.wear.resize(size_t(g.n)*size_t(g.n));g.burn.resize(g.wear.size());for(int k=0;k<g.n;++k)for(int i=0;i<g.n;++i){const size_t a=size_t(2*k)*size_t(f.n)+size_t(2*i),q[4]={a,a+1,a+size_t(f.n),a+size_t(f.n)+1};int u=2,v=2;for(size_t c:q)u+=f.wear[c],v+=f.burn[c];const size_t w=size_t(k)*size_t(g.n)+size_t(i);g.wear[w]=(unsigned char)(u/4);g.burn[w]=(unsigned char)(v/4);}all_.push_back(std::move(g));keep_();}
    }
    void trace(double x,double z,double w,double& wear,double& burn)const{      // w: width of the pixel on the ground
        wear=burn=0;if(marks.empty())return;const double l=std::clamp(std::log2(std::max(1.,w/fine)),0.,double(marks.size()-1));const int a=std::min(int(l),int(marks.size())-1),b=std::min(a+1,int(marks.size())-1);const double f=l-a;
        for(int j=0;j<2;++j){const double part=j?f:1-f;if(!(part>0))continue;const Marks& m=marks[size_t(j?b:a)];const double c=fine*double(1<<(j?b:a)),u=(x-e0)/c-.5,v=(z-e0)/c-.5;const int i=std::clamp(int(std::floor(u)),0,m.n-2),k=std::clamp(int(std::floor(v)),0,m.n-2);const double p=std::clamp(u-i,0.,1.),q=std::clamp(v-k,0.,1.);const unsigned char *g0=m.get(i,k),*g1=m.get(i+1,k),*g2=m.get(i,k+1),*g3=m.get(i+1,k+1);
            const auto mix=[&](int c){return ((g0[c]*(1-p)+g1[c]*p)*(1-q)+(g2[c]*(1-p)+g3[c]*p)*q)/255;};wear+=part*mix(0);burn+=part*mix(1);}}
    double used(double x,double z)const{const double u=(x-e0)/step,v=(z-e0)/step;const int i=std::clamp(int(u),0,n-2),k=std::clamp(int(v),0,n-2);const double a=std::clamp(u-i,0.,1.),b=std::clamp(v-k,0.,1.);return ((worn[at(i,k)]*(1-a)+worn[at(i+1,k)]*a)*(1-b)+(worn[at(i,k+1)]*(1-a)+worn[at(i+1,k+1)]*a)*b)/255;}
    // true: normal of the patch itself; smooth: mixed from the slopes at the four corners. pale, clay: 0..1
    void skin(double x,double z,P& flat,P& smooth,double& pale_,double& clay_)const{
        const double u=(x-e0)/step,v=(z-e0)/step;const int i=std::clamp(int(u),0,n-2),k=std::clamp(int(v),0,n-2);const double a=std::clamp(u-i,0.,1.),b=std::clamp(v-k,0.,1.);const auto H=[&](int p,int q){return double(h[at(std::clamp(p,0,n-1),std::clamp(q,0,n-1))]);};const auto mix=[&](double e,double f,double g,double j){return (e*(1-a)+f*a)*(1-b)+(g*(1-a)+j*a)*b;};
        const double h0=H(i,k),h1=H(i+1,k),h2=H(i,k+1),h3=H(i+1,k+1);flat=P{-((h1-h0)*(1-b)+(h3-h2)*b),step,-((h2-h0)*(1-a)+(h3-h1)*a)}.unit();
        double gx[4],gz[4];for(int j=0;j<4;++j){const int p=i+(j&1),q=k+(j>>1);const double m=H(p,q);const auto slope=[&](double lo_,double hi_){const bool l=lo_>Hole,r=hi_>Hole;return l&&r?(hi_-lo_)*.5:r?hi_-m:l?m-lo_:0.;};gx[j]=slope(H(p-1,q),H(p+1,q));gz[j]=slope(H(p,q-1),H(p,q+1));}
        smooth=P{-mix(gx[0],gx[1],gx[2],gx[3]),step,-mix(gz[0],gz[1],gz[2],gz[3])}.unit();pale_=mix(pale[at(i,k)],pale[at(i+1,k)],pale[at(i,k+1)],pale[at(i+1,k+1)])/255;clay_=mix(clay[at(i,k)],clay[at(i+1,k)],clay[at(i,k+1)],clay[at(i+1,k+1)])/255;}
};
}
