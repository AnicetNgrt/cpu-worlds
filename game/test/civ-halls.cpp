// Build with a place's structure and render headers. A row of overlapping
// chambers exercises both indexed and direct walks, including equal exits.
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <numeric>
#include <random>
#include <string>
#include "steps.hpp"
#include "civ-hollow.hpp"

using civcity::Hollow;
using civcity::Hollows;
using civ::Found;
using civ::P;

static bool section(const Hollow& q,double x,double y,double e){
    return std::abs(x)<=q.half+e&&y>=-e&&y<=q.tall+e&&
           (!q.arch||y<=q.spring()||std::hypot(x,y-q.spring())<=q.half+e);
}

// The six planes tested independently in their original order.
static double leave(const Hollow& q,civ::P o,civ::P d,double low,civ::P& n,bool& mouth){
    double t=1e30;
    mouth=false;
    const auto plane=[&](double room,double speed,civ::P m,bool open){
        if(speed>1e-12)if(const double a=std::max(0.,room/speed);a<t){
            t=a;n=m;mouth=open;
        }
    };
    plane(q.half-o.x,d.x,{-1,0,0},false);plane(q.half+o.x,-d.x,{1,0,0},false);
    plane(q.tall-o.y,d.y,{0,-1,0},false);plane(o.y,-d.y,{0,1,0},false);
    plane(q.deep-o.z,d.z,{0,0,-1},false);plane(o.z-low,-d.z,{0,0,1},true);
    if(q.arch){
        const double y=o.y-q.spring();
        if(y+d.y*t>0&&std::hypot(o.x+d.x*t,y+d.y*t)>q.half){
            const double A=d.x*d.x+d.y*d.y,B=o.x*d.x+y*d.y,C=o.x*o.x+y*y-q.half*q.half,D=B*B-A*C;
            if(A>1e-18&&D>=0){
                t=std::max(0.,(-B+std::sqrt(D))/A);
                n=civ::P{-(o.x+d.x*t),-(y+d.y*t),0}.unit();
                mouth=false;
            }
        }
    }
    return t;
}

// Keep the separate entrance and exit passes as a reference. A mouth
// counts only when the point at the start is outside all the chambers.
static bool reference(const Hollows& rooms,P o,P d,double from,Found& h,bool land){
    const auto low=[&](const Hollow& q){return land?-q.front:0.;};
    const auto holds=[&](const Hollow& q,P p,double e){
        return p.z>=low(q)-e&&p.z<=q.deep+e&&section(q,p.x,p.y,e);
    };
    double t=from;
    bool inside=false;
    for(const auto& q:rooms.all)if(holds(q,q.into(o+d*t),1e-7)){inside=true;break;}
    if(!inside){
        if(land)return false;
        t=h.t;
        for(const auto& q:rooms.all){
            P p=q.into(o),v=q.turn(d);
            if(v.z<=1e-12)continue;
            double s=-p.z/v.z;
            if(s>from&&s<t&&section(q,p.x+s*v.x,p.y+s*v.y,0))t=s;
        }
    }
    const Hollow* last=nullptr;
    P normal;bool mouth=false;
    for(int i=0;i<64&&t<h.t;++i){
        double best=t+1e-6;
        const Hollow* next=nullptr;
        for(const auto& q:rooms.all){
            const P a=q.into(o+d*t);
            if(!holds(q,a,1e-6))continue;
            P n;bool open;
            const double s=t+leave(q,a,q.turn(d),low(q),n,open);
            if(s>best||(!next&&!last&&s>=t)){
                best=std::max(best,s);normal=n;next=&q;mouth=open;
            }
        }
        if(!next)break;
        last=next;t=best;
    }
    if(!last||mouth||t>=h.t)return false;
    h.t=t;h.n=last->back(normal);h.ln=normal;h.local=last->into(o+d*t);h.mat=last->mat;h.key=last->key;
    for(int i=0;i<3;++i)h.ax[i]=last->ax[i];
    return true;
}

static bool same(P a,P b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
int main(){
    std::mt19937_64 random(0xb72b10a);
    const auto uniform=[&](){return double(random()>>11)*0x1p-53;};
    for(double r:{1e-270,1e-10,.125,3.,500.,1e12,1e260}){
        for(int i=0;i<1000;++i){
            const double a=6.28*uniform(),x=r*std::cos(a),y=r*std::sin(a);
            const double s=std::hypot(x,y);
            for(double edge:{s,std::nextafter(s,0.),std::nextafter(s,1e300),.25*r,4*r})
                assert(Hollow::inVault(x,y,edge)==(s<=edge));
        }
    }
    int hits=0,misses=0;
    for(int count:{1,6,25,72}){
        Hollows rooms;
        const P shift=count>6?P{200000.25,-474000.,350000.875}:P{};
        for(int i=0;i<count;++i){
            const int k=count==72||i==1?0:i;
            double v[]={shift.x+4*(k%5),shift.y+.15*k,shift.z+7*(k/5),.17*k,.03*k,
                        14.,17.,11.,double(k%3!=2),3.,double(i+3),double(i+1)};
            rooms.all.emplace_back(v);
        }
        rooms.plant();
        const auto check=[&](P o,P d,double from,double far,bool land){
            Found a,b;a.t=b.t=far;
            const bool hit=reference(rooms,o,d,from,a,land);
            assert(hit==rooms.rock(o,d,from,b,land));
            if(!land)assert(hit==rooms.stops(o,d,from,far));
            assert(a.t==b.t);
            if(!hit){++misses;return;}
            ++hits;
            assert(b.hit&&a.mat==b.mat&&a.key==b.key&&b.owner==a.key);
            assert(same(a.n,b.n)&&same(a.ln,b.ln)&&same(a.local,b.local));
            for(int i=0;i<3;++i)assert(same(a.ax[i],b.ax[i]));
        };
        for(int i=0;i<24000;++i){
            const auto& q=rooms.all[size_t(i%count)];
            const P start{uniform()*20-10,uniform()*21-2,uniform()*30-10};
            const P way=P{uniform()-.5,uniform()-.5,uniform()-.5}.unit();
            check(q.at+q.back(start),q.back(way),i%3?.001:0.,i%5?100.:uniform()*12,bool(i&1));
        }
        for(const double z:{-3.,-1e-6,-1e-7,0.,1e-7,1e-6,11.,11.+1e-7,11.+1e-6})
            for(const double x:{0.,7.,-7.,7.+1e-7})for(const double y:{0.,1e-6,10.,17.})
                for(const P d:{P{0,0,1},P{0,0,-1},P{1,0,0},P{0,1,0},P{1e-13,1,0}})
                    for(double far:{.01,7.,11.,1e10})for(bool land:{true,false})
                        check(shift+P{x,y,z},d,0.,far,land);
    }
    assert(hits>10000&&misses>10000);
    std::printf("carved halls, %d hits and %d misses\n",hits,misses);
}
