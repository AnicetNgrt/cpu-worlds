#pragma once
// Shape of a cloth in a flat box: sag between bars, scallops between ties, folds, wind. A height over the box's middle plane, met exactly by a ray.
// Needs only P and Solid from civ/structure/solid.hpp. Box: u across, v the cloth's normal (up for an awning), w along the fall, h.y = room() at least.
// Awning: bars at both ends of w (and at equal parts between, `spans`). Hung: fastened at -w, free at +w.
#include "../../structure/solid.hpp"
namespace civ::sag {
struct Air {double now=0,wind=2;};                                // seconds; wind in m/s at the cloth
inline double rnd(int a,int b,unsigned c){unsigned h=unsigned(a)*0x9e3779b1u^unsigned(b)*0x85ebca6bu^c*0xc2b2ae35u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;h*=0x297a2d39u;h^=h>>15;return h/4294967296.;}
inline double ease(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
inline double noise(double x,double y,unsigned k){const int i=int(std::floor(x)),j=int(std::floor(y));const double u=ease(x-i),v=ease(y-j);return (rnd(i,j,k)*(1-u)+rnd(i+1,j,k)*u)*(1-v)+(rnd(i,j+1,k)*(1-u)+rnd(i+1,j+1,k)*u)*v;}
inline double line(double x,unsigned k){const int i=int(std::floor(x));const double u=ease(x-i);return rnd(i,0,k)*(1-u)+rnd(i+1,0,k)*u;}
struct Hang {
    double X=1,Z=1;                                              // half width, half length of the fall
    bool hung=false;int spans=1;
    double sag=.05,folds=1;                                      // sag as a share of one span; folds 0 tight .. 1 loose
    unsigned seed=1;double most=0;Air air;double g_=-1,k_=-1;     // g_, k_: kept by still()
    Hang still()const{Hang h=*this;h.g_=gust();h.k_=tight();return h;}      // for many calls at one moment
    // most: how far it may leave the middle plane, metres; 0: as far as it likes
    static constexpr double tie=.31;
    double span()const{return 2*Z/spans;}
    double gust()const{if(g_>=0)return g_;const double w=std::min(1.,air.wind/9),t=air.now;return w*(.62+.24*std::sin(.71*t+seed%7)+.14*std::sin(1.93*t+seed%5));}      // never the same twice in a minute
    double waves(double x,double z)const{                        // folds: two wavelengths, wandering, uneven in strength
        const double l=hung?.135:.52,p=seed%17,a=x+(hung?.035:.17)*line(x/(hung?.31:.93),seed+9)+(hung?.012:.05)*(std::sin((hung?5.1:3.4)*z+1.7*x+p)+.6*std::sin((hung?9.7:6.9)*z-2.3*x+1.3*p)),m=.35+1.3*line(x/(l*2.3)+.3*z,seed+4);
        return m*(.65*std::sin(6.2832*a/l+seed%6)+.35*std::sin(6.2832*a/(l*.47)+1.7+1.1*std::sin(2.1*x/l+.7*p)));
    }
    double height(double x,double z)const{return tight()*loose(x,z);}      // metres along v
    double tight()const{return k_>=0?k_:most>0?std::min(1.,most/wants()):1.;}      // near a wall everything about it is smaller: sag, folds and wind
    double loose(double x,double z)const{
        const double g=gust(),t=air.now,c=1.1+.28*air.wind;      // waves run with the wind
        if(hung){const double d=z+Z,L=2*Z,r=std::clamp(d/L,-.1,1.1);
            return folds*.021*(.35+.65*ease(d/.45))*waves(x,z)+g*r*r*(.055*std::min(L,2.2)*(.4+std::sin(1.9*t+.8*x-1.6*d))+.016*std::sin(6.2832*(d*.9+x*.35-c*t)/.62));}
        const double q=std::clamp((z/(2*Z)+.5),0.,1.)*spans,s=q-std::min(std::floor(q),spans-1.),B=4*s*(1-s),bar=std::min(s,1-s)*span(),free=std::exp(-(X-std::abs(x))/.28);
        return -sag*span()*B*(.78+.44*line(x/1.2,seed+1))+folds*.015*(.30+.70*B)*waves(x,z)-.013*folds*(.5-.5*std::cos(6.2832*x/tie))*std::exp(-bar/.09)
            +g*B*(.020*std::sin(6.2832*(z*.8+x*.45-c*t)/1.15)+.030*std::sin(1.3*t+.9*x)+.022*free*std::sin(6.2832*(z-c*1.3*t)/.55));
    }
    // Half the height the box needs, so that the cloth never leaves it.
    // Independent of time and wind, so stored boxes stay valid.
    double room()const{return most>0?std::min(most,wants()):wants();}
    double wants()const{constexpr double g=1;return hung?folds*.021*1.65+g*(.055*std::min(2*Z,2.2)*1.4*1.21+.016*1.21):std::max(sag*span()*1.22+folds*.038+g*.072,folds*.025+g*.072);}
    // How steep it can get: with this no crossing is stepped over.
    double steep()const{const double g=std::min(1.,air.wind/9);return tight()*slope(g);}
    double slope(double g)const{
        if(hung)return folds*(.021*(1.65*6.2832*(.65/.135+.35/.063)*1.15+4.)*.95)+g*(.055*std::min(2*Z,2.2)*(1.8+2.8/(2*Z)*1.)+.17+.04/(2*Z));
        return sag*4.9+sag*span()*.55+folds*(.015*1.65*6.2832*(.65/.52+.35/.244)*1.25+.014+.075/span()+.013*(6.2832/tie*.5+1/.09)*.72)+g*(.17+.29+.29/span());}
    P normal(double x,double z,double px)const{const double e=std::max(.0015,.5*px),x0=std::max(-X,x-e),x1=std::min(X,x+e),z0=std::max(-Z,z-e),z1=std::min(Z,z+e);return P{-(height(x1,z)-height(x0,z))/std::max(1e-9,x1-x0),1,-(height(x,z1)-height(x,z0))/std::max(1e-9,z1-z0)}.unit();}
};
struct Meet {double t=1e30,x=0,z=0;int side=1,turns=0;};          // side: 1 the ray meets the face towards +v, -1 the other one
// o, d in the box's own frame, metres from its middle: x along u, y along v, z along w. d need not be a unit vector.
inline bool meet(const Hang& h_,P o,P d,double from,double to,Meet& r){
    const Hang h=h_.still();const double R=h.room();double a=from,b=to;for(int k=0;k<3;++k){const double p=k==0?o.x:k==1?o.y:o.z,q=k==0?d.x:k==1?d.y:d.z,m=k==0?h.X:k==1?R:h.Z;if(std::abs(q)<1e-15){if(std::abs(p)>m)return false;continue;}double s=(-m-p)/q,e=(m-p)/q;if(s>e)std::swap(s,e);a=std::max(a,s);b=std::min(b,e);}
    if(!(a<b))return false;const auto gap=[&](double t){return o.y+d.y*t-h.height(o.x+d.x*t,o.z+d.z*t);};
    const double L=h.steep()*.75,pace=std::abs(d.y)+L*std::hypot(d.x,d.z),least=2e-5/d.size();double t=a,g=gap(t);const bool above=g>0;
    for(int i=0;i<400;++i){++r.turns;
        const double step=std::max(std::abs(g)/pace,least*(1+.03*i*i));double n=t+step;const bool last=n>=b;if(last)n=b;const double e=gap(n);
        if((e>0)!=above){double lo=t,hi=n,x=g,y=e;const double fine=4e-6/d.size();int kept=0;for(int k=0;k<24&&hi-lo>fine&&y!=0;++k){const double m=k%4==3?(lo+hi)/2:std::clamp(lo+(hi-lo)*x/(x-y),lo,hi),q=gap(m);if((q>0)==above){lo=m;x=q;if(kept==1)y*=.5;kept=1;}else{hi=m;y=q;if(kept==-1)x*=.5;kept=-1;if(std::abs(q)<2e-7)break;}}
            r.t=hi;r.x=o.x+d.x*r.t;r.z=o.z+d.z*r.t;r.side=above?1:-1;return true;}
        if(last)return false;t=n;g=e;}
    return false;
}
// The same as civ::meet for a Solid that is a cloth. s[0]: 1 hung; s[1]: spans; s[2]: sag; s[3]: folds; s[4]: seed; s[5]: most.
// copy: number of the copy the solid belongs to, so that the same awning on two houses does not move in step. dir may have any length; t is in its measure.
inline Hang hang(const Solid& q,Air air={},unsigned copy=0){Hang h;h.X=q.h.x;h.Z=q.h.z;h.hung=q.s[0]>.5;h.spans=std::max(1,int(q.s[1]+.5));h.sag=q.s[2];h.folds=q.s[3];h.seed=(unsigned(q.s[4])*31u+copy*0x9e3779b1u)%100003u;h.most=q.s[5];h.air=air;return h;}
inline bool meet(const Solid& q,P o,P dir,double from,double to,double& t,P& normal,Air air={},unsigned copy=0){
    const P p=o-q.c;Meet m;const Hang h=hang(q,air,copy);if(!meet(h,{p.dot(q.u),p.dot(q.v),p.dot(q.w)},{dir.dot(q.u),dir.dot(q.v),dir.dot(q.w)},from,to,m))return false;t=m.t;const P n=h.normal(m.x,m.z,0)*double(m.side);normal=q.u*n.x+q.v*n.y+q.w*n.z;return true;
}
}
