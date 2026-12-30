#pragma once
// A boulder of the rings, about 1 across half its length, as a distance from its middle for every direction: faces it broke along, edges ground soft, craters, then grain.
// One function for both sides: void-city.hpp sets doors on it, my-forms.hpp (`village-rocks`) draws it. Coarse part stored on a cube of 6 x 129 x 129 numbers (.4 MB a shape).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace civ::sky {
struct RockShape {
    static constexpr int N=128;std::vector<float> r;double most=0,step=9;unsigned key;                       // step: longest step of a ray in it, short where walls are steep
    static double hash(int x,int y,int z,unsigned k){uint32_t h=uint32_t(x)*0x8da6b343u^uint32_t(y)*0xd8163841u^uint32_t(z)*0xcb1ab31fu^k*0x9e3779b9u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return h/4294967296.;}
    static double noise(P p,unsigned k){const double fx=std::floor(p.x),fy=std::floor(p.y),fz=std::floor(p.z);const int x=int(fx),y=int(fy),z=int(fz);const auto s=[](double t){return t*t*t*(t*(t*6-15)+10);};const double u=s(p.x-fx),v=s(p.y-fy),w=s(p.z-fz);
        const auto e=[&](int i,int j,int l){return hash(x+i,y+j,z+l,k);};const auto m=[](double a,double b,double t){return a+(b-a)*t;};return m(m(m(e(0,0,0),e(1,0,0),u),m(e(0,1,0),e(1,1,0),u),v),m(m(e(0,0,1),e(1,0,1),u),m(e(0,1,1),e(1,1,1),u),v),w);}
    // cut: one side sawn off flat this far from the middle (0: none), the side of +y
    explicit RockShape(unsigned seed,double cut=0,bool hollow=false):r(size_t(6)*(N+1)*(N+1)),key(seed*2654435761u+17){
        int count=0;const auto rnd=[&]{return hash(++count,71,5,key);};const auto dir=[&]{P v;do v={2*rnd()-1,2*rnd()-1,2*rnd()-1};while(v.size()>1||v.size()<.2);return v.unit();};
        struct Face {P n;double d;};std::vector<Face> face;const P len=cut>0?P{1,0,0}:dir();const double stretch=1.25+.55*rnd();const int F=19;
        for(int i=0;i<F;++i){const double y=1-(i+.5)*2/F,q=2.399963*i,e=std::sqrt(1-y*y);P n=(P{e*std::cos(q),y,e*std::sin(q)}+dir()*.45).unit();const double c=n.dot(len),d=(.62+.34*rnd())*std::sqrt(1+(stretch*stretch-1)*c*c);face.push_back({n,d});}
        struct Bowl {P n;double w,h;};std::vector<Bowl> bowl;for(int i=0;i<13;++i){const double w=.06+.30*rnd()*rnd();bowl.push_back({dir(),w,w*(.10+.12*rnd())});}
        for(int f=0;f<6;++f)for(int j=0;j<=N;++j)for(int i=0;i<=N;++i){const P n=way(f,2.*i/N-1,2.*j/N-1);double s=0;for(const Face& q:face){const double c=n.dot(q.n)/q.d;if(c>0){double t=c*c;t*=t;t*=t;s+=t*t*t;}}      // power 24: edges round over about a tenth
            double R=std::pow(s,-1/24.);const P p=n*R;double a=.085,q=2.2;for(int o=0;o<4;++o){const double v=noise(p*q+P{9.1*o,3.7*o,1.3*o},key+unsigned(o));R+=a*(o%2?1-2*std::abs(2*v-1):2*v-1);a*=.47;q*=2.1;}
            for(const Bowl& b:bowl){const double c=std::acos(std::clamp(n.dot(b.n),-1.,1.))/b.w;if(c<1.5)R+=b.h*(c<1?c*c*1.25-1:.25*(1.5-c)*2);}
            if(hollow){const double a=std::acos(std::clamp(n.y,-1.,1.))+.05*(noise(n*4.,key+9)-.5),in=.30+.035*std::floor(a*9)+.02*noise(n*9.,key+8);const double q=std::clamp((a-.56)/.07,0.,1.);if(q<1)R=std::min(R,in+(R-in)*q);}      // cut out from the open side, in benches
            else if(cut>0&&n.y>.02)R=std::min(R,cut/n.y);r[at(f,i,j)]=float(R);most=std::max(most,R);}
        if(hollow)step=.02;const double k=1.05/most;for(float& q:r)q=float(q*k);most=1.05;
    }
    static size_t at(int f,int i,int j){return (size_t(f)*(N+1)+size_t(j))*(N+1)+size_t(i);}
    static P way(int f,double u,double v){const double s=f&1?-1:1;return (f<2?P{s,u,v}:f<4?P{v,s,u}:P{u,v,s}).unit();}
    double coarse(P n)const{const double x=std::abs(n.x),y=std::abs(n.y),z=std::abs(n.z);int f;double u,v;if(x>=y&&x>=z){f=n.x<0;u=n.y/x;v=n.z/x;}else if(y>=z){f=2+(n.y<0);u=n.z/y;v=n.x/y;}else{f=4+(n.z<0);u=n.x/z;v=n.y/z;}
        const double a=std::clamp((u+1)*.5*N,0.,N-1e-6),b=std::clamp((v+1)*.5*N,0.,N-1e-6);const int i=int(a),j=int(b);const double s=a-i,t=b-j;return (r[at(f,i,j)]*(1-s)+r[at(f,i+1,j)]*s)*(1-t)+(r[at(f,i,j+1)]*(1-s)+r[at(f,i+1,j+1)]*s)*t;}
    // fine: smallest thing that counts, in units of the rock. Grain begins where the stored cube ends.
    double radius(P n,double fine)const{double R=coarse(n);const P p=n*R;double q=26,a=.0125;for(int o=0;o<8&&1/q>fine;++o){const double fade=std::min(1.,(1/q-fine)*q*1.5),v=noise(p*q,key+20u+unsigned(o));R+=a*fade*(o%2?1-2*std::abs(2*v-1):2*v-1);q*=2.13;a*=.45;}return R;}
};
struct RockAt {P c;double s;int shape;P u,v,w;};      // u, v, w: the rock's own axes in the place
}
