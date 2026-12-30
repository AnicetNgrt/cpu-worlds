#pragma once
// SNOW THAT THE WIND LAYS DOWN ROUND WHAT STANDS IN ITS WAY, for every settlement on snow. Lengths and heights are measured ones, in heights T of the obstacle (ground to roof); the wind is the one of the place.
// Sources, read in the full text:
//  [T] R. D. Tabler, Controlling Blowing and Drifting Snow with Snow Fences and Road Design, 2003, sections 3.8.4 and 3.8.5: SOLID fences.
//  [M] H. Mitsuhashi and others, Snow control studies of elevated buildings in the Antarctic, Annals of Glaciology 4, 1983, p. 188-191: two huts on legs at Syowa, one winter (April to November 1978), mean wind 6.9 m/s, 62 days of heavy blizzard.
// What is NOT measured there and is an assumption of ours is marked ASSUMED.
#include "ground.hpp"
#include "snowcover.hpp"
#include <fstream>
#include <map>
namespace civ::rock {
// The wind that carries the snow at this place: a line `wind X Z SPEED` in the file GROUND.wind, X Z where it blows to in the town's frame. Made ahead from the planet's own air, weighted by what the wind carries,
// speed to the power 3.8 ([T] eq. 3.4). Lines `trail X Z`: where people have business outside.
struct Blown {bool known=false;double x=1,z=0,speed=0;std::vector<P> goals;};
inline Blown blown(){
    Blown r;std::ifstream f(site().ground+".wind");std::string k;
    while(f>>k){double x=0,z=0;if(k=="wind"&&f>>x>>z>>r.speed){const double l=std::hypot(x,z);if(l>1e-9){r.known=true;r.x=x/l;r.z=z/l;}}else if(k=="trail"&&f>>x>>z)r.goals.push_back({x,0,z});else f.clear();std::string rest;std::getline(f,rest);}
    return r;
}
// at: middle on the ground; along: its long axis; deep: half its depth; gap: open height under it / height; top: place along it, height; before, after: how far the same row goes on.
struct Obstacle {
    P at,along;double half=13,deep=2.8,gap=.17;std::vector<std::array<double,2>> top;int row=0;double before=0,after=0;
    double height(double a)const{if(top.empty())return 5;if(a<=top.front()[0])return top.front()[1];for(size_t i=1;i<top.size();++i)if(a<=top[i][0]){const double s=(a-top[i-1][0])/std::max(1e-6,top[i][0]-top[i-1][0]);return top[i-1][1]*(1-s)+top[i][1]*s;}return top.back()[1];}
};
struct Clear {P a,b;double half;};      // kept free by shovel: from a to b
struct DriftLaw {
    std::vector<Obstacle> all;std::vector<Clear> clear;P wind{1,0,0};unsigned seed=0;
    static double ease(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
    double depth(P p,const std::vector<const Obstacle*>& near,const std::vector<const Clear*>& ways)const{
        // ASSUMED: at the end of a row the drift does not stop at one line for the whole row (seen from 860 m the town stood on a plate with a ruled edge). Its nose reaches 1 T past the wall as before, fingers of it up to 3 T more, longer along the wind than across.
        const double A=p.x*wind.x+p.z*wind.z,B=p.x*wind.z-p.z*wind.x,finger=std::clamp(1.9*noise3(A/19,21.5,B/6.5,seed+11)+.7*noise3(A/6.,23.5,B/2.1,seed+11)-.75,0.,1.35);
        double best=0;
        for(const Obstacle* o:near){
            P n{-o->along.z,0,o->along.x};if(n.dot(wind)<0)n=n*-1.;const P q{p.x-o->at.x,0,p.z-o->at.z};const double across=n.dot(wind),b=q.dot(n);
            const double a=q.dot(o->along)-b*wind.dot(o->along)/std::max(.35,across);      // the drift lies down the wind from the wall, also when the wind comes at a slant
            const double T=o->height(std::clamp(a,-o->half,o->half)),out=std::abs(a)-o->half-1.7;const bool goesOn=(a<0?o->before:o->after)>0;if(out>0&&goesOn)continue;
            const double end=std::min(a+o->half+o->before,o->half-a+o->after)/T;if(end<-4)continue;const double e_=std::clamp(end,-1.,9.)-9,wing=.42*finger*std::pow(std::clamp((end+4)/4.,0.,1.),1.4),E=std::max(std::sqrt(std::max(0.,1-.01*e_*e_))*(end<2?.60+.40*std::clamp((end+1)/3,0.,1.):1.),end<1?wing:0.);if(E<=0)continue;      // rounding of the drift at the ends of a row: [T] eq. 3.21
            const double notch=goesOn?1-.45*std::exp(-std::pow((o->half+1.7-std::abs(a))/1.6,2.)):1;      // ASSUMED: through the gap between two sledges the wind blows some of it away
            double y=0;const double s=(b-o->deep)/T,w=(-b-o->deep)/T,L=5*E;
            // lee. [M]: length 5 T; ridge about 1 m high, 6 m behind a hut of 4.5 m = .22 T at 1.33 T; bare scoop close to a hut the wind can pass under. [T] 3.8.4: tail concave
            if(s>0){const double c=std::min(1.33,.5*L);if(s<L)y=.22*T*E*(s<c?ease((s-.2)/std::max(.05,c-.2)):std::pow((L-s)/(L-c),1.35));}
            // windward. [T] 3.8.4: at a solid wall it grows here first, in the first stage out to 5 T with a hollow before the wall. The less the more open the foot ([T] 3.8.5.2.3, no number given): ASSUMED as deep as in the lee at a closed foot, none at .33 T, straight in between
            else if(w>0&&w<L){const double f=std::clamp(1-o->gap/.33,0.,1.);y=.22*T*E*f*(w<1?.35+.65*ease((w-.1)/.9):std::pow((L-w)/std::max(.05,L-1),1.35));}
            best=std::max(best,y*notch);
        }
        if(best<=0)return 0;best*=.70+.42*noise3(A/11,1.5,B/5,seed)+.18*noise3(A/3.1,3.5,B/1.1,seed);best+=.10*std::min(1.,best/.3)*(noise3(A/2.9+1.6*noise3(A/9,1.5,B/9,seed),7.5,B/.75,seed)-.5);      // ASSUMED: unevenness, mean 1
        // ASSUMED: where the drift is thin the wind has cut it into strips with bare ice between them; under a deep one nothing shows.
        {const double thin=1-ease((best-.25)/.55),strip=.65*noise3(A/15+.5*noise3(A/7,25.5,B/7,seed+13),27.5,B/2.7,seed+13)+.35*noise3(A/4.6,29.5,B/.95,seed+13);best-=.62*thin*std::clamp((strip-.42)/.22,0.,1.)*std::min(best,.5);best-=.10*thin*strip;if(best<=0)return 0;}
        for(const Clear* w:ways){const double ex=w->b.x-w->a.x,ez=w->b.z-w->a.z,s=std::clamp(((p.x-w->a.x)*ex+(p.z-w->a.z)*ez)/std::max(1e-6,ex*ex+ez*ez),0.,1.),d=std::hypot(p.x-w->a.x-s*ex,p.z-w->a.z-s*ez)-w->half+.7*(noise3(p.x/1.4,15.5,p.z/1.4,seed+3)-.5);const double side_=.05+.70*std::max(0.,d),k=.55,m=std::max(0.,k-std::abs(best-side_))/k;best=std::min(best,side_)-.25*k*m*m;}      // dug free; the sides stand at 35 degrees, loose snow holds no more
        return best;
    }
    void lay(SnowCover& cover,const std::function<double(double,double)>& ground)const{
        if(all.empty())return;const double step=.24,size=24,far_=5.2*7.5;const int n=int(size/step+.5)+1;const P side=wind.cross({0,1,0});std::map<std::array<int,2>,int> cells;
        for(const auto& o:all){const double u=o.at.x*wind.x+o.at.z*wind.z,v=o.at.x*side.x+o.at.z*side.z,r=o.half+far_;for(int i=int(std::floor((u-r)/size));i<=int(std::floor((u+r)/size));++i)for(int j=int(std::floor((v-r)/size));j<=int(std::floor((v+r)/size));++j)cells[{i,j}]=1;}
        std::vector<std::array<int,2>> todo;for(const auto& c:cells)todo.push_back(c.first);std::vector<SnowCover::Piece> made(todo.size());std::atomic<int> next{0};
        const auto one=[&](int k){
            const double u0=(todo[size_t(k)][0]+.5)*size,v0=(todo[size_t(k)][1]+.5)*size;const P mid=wind*u0+side*v0;std::vector<const Obstacle*> near;for(const auto& o:all)if(std::hypot(o.at.x-mid.x,o.at.z-mid.z)<o.half+far_+17)near.push_back(&o);if(near.empty())return;
            std::vector<const Clear*> ways;for(const auto& w:clear){const double ex=w.b.x-w.a.x,ez=w.b.z-w.a.z,s=std::clamp(((mid.x-w.a.x)*ex+(mid.z-w.a.z)*ez)/std::max(1e-6,ex*ex+ez*ez),0.,1.);if(std::hypot(mid.x-w.a.x-s*ex,mid.z-w.a.z-s*ez)<w.half+21)ways.push_back(&w);}
            SnowCover::Piece q;q.u=wind;q.v={0,1,0};q.w=side;q.c={u0,0,v0};q.step=step;q.nx=q.nz=n;q.x0=q.z0=-.5*(n-1)*step;q.deep.resize(size_t(n)*n);q.base=q.deep;double low=1e9,top=-1e9;
            for(int j=0;j<n;++j)for(int i=0;i<n;++i){const P p=mid+wind*(q.x0+i*step)+side*(q.z0+j*step);const double t=depth(p,near,ways)-.03,g=ground(p.x,p.z);const size_t m=size_t(j)*n+i;q.deep[m]=float(t);q.base[m]=float(g);if(t>0){low=std::min(low,g);top=std::max(top,g+t);if(t>.5)q.shade=true;}}
            if(top<low)return;q.lo={q.x0,low-.02,q.z0};q.hi={-q.x0,top+.01,-q.z0};made[size_t(k)]=std::move(q);
        };
        std::vector<std::thread> t;for(int i=0;i<4;++i)t.emplace_back([&]{for(int k;(k=next++)<int(todo.size());)one(k);});for(auto& q:t)q.join();
        int many=0;for(auto& q:made)if(q.nx){cover.add(std::move(q));++many;}      // in the order of the places: the same on every machine
        std::fprintf(stderr,"rock: drifts by the wind law round %zu obstacles, %d pieces\n",all.size(),many);
    }
};
}
