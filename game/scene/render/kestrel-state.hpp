#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
// The orbital integrator and render workers share this wire layout. Coordinates
// are SI metres relative to the pair's freely falling centre of mass. Only the
// knots are public. The full symplectic state remains on the physics VM.
namespace kestrel {
constexpr uint32_t magic=0x3154534bu;
constexpr uint32_t command=0x3144534bu;
constexpr int count=224, vents=32, knots=64, grains=vents*knots;
constexpr double span=10, rate=40, cadence=span/rate, pi=3.141592653589793238;
constexpr double origin[3]={-.0452,.0142,.062};
struct XYZ{
    double x,y,z;
    XYZ operator+(XYZ b)const{return {x+b.x,y+b.y,z+b.z};}
    XYZ operator-(XYZ b)const{return {x-b.x,y-b.y,z-b.z};}
    XYZ operator*(double k)const{return {x*k,y*k,z*k};}
    XYZ operator/(double k)const{return {x/k,y/k,z/k};}
    double dot(XYZ v)const{return x*v.x+y*v.y+z*v.z;}
    XYZ cross(XYZ v)const{return {y*v.z-z*v.y,z*v.x-x*v.z,x*v.y-y*v.x};}
    double mag2()const{return dot(*this);}
    double length()const{return std::sqrt(mag2());}
    XYZ norm()const{return (*this)/std::max(1e-20,length());}
};
const XYZ star=XYZ{-.39,.20,1}.norm();
inline uint32_t hash(uint32_t x){
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu;return x^(x>>16);
}
inline double sample(uint32_t x){return double(hash(x))*(1./4294967296.);}
inline XYZ axis(int id){
    if(!id)return XYZ{.23,.86,-.455}.norm();
    if(id==1)return XYZ{-.14,.706,.68}.norm();
    return XYZ{sample(37+id*3)-.5,sample(18+id*3)-.5,sample(id*3)-.5}.norm();
}
inline double spin(int id){
    return 2*pi/(id==0?14600.:id==1?22700.:11000.+34000.*sample(472+id));
}
struct Basis{
    XYZ x,y,z;
    Basis(int id,double t){
        z=axis(id);
        const XYZ a=z.cross(std::abs(z.x)<.8?XYZ{1,0,0}:XYZ{0,1,0}).norm(),b=z.cross(a);
        const double phase=t*spin(id)+6.28*sample(id*164+37);
        x=a*std::cos(phase)+b*std::sin(phase);
        y=z.cross(x);
    }
    XYZ local(XYZ v)const{return {v.dot(x),v.dot(y),v.dot(z)};}
    XYZ world(XYZ p)const{return x*p.x+y*p.y+z*p.z;}
};
// Distinct compact aggregates for the unresolved family. Both active
// vent hosts retain their measured envelopes and all vent mouths.
struct Aggregate {XYZ scale;double excavation;};
inline Aggregate aggregate(int id){
    if(id<2)return {{1,1,1},0};
    uint32_t seed=8723u+31u*uint32_t(id);
    double q=sample(seed+3);
    return {{1.+.242*sample(seed),1.+.419*sample(seed+1),1.+.352*sample(seed+2)},.415*q*q};
}
// Double-precision companion of swarm::RockFrame::shape. The vent mouths and
// contact envelope are cut from exactly the same field as the visible rock.
inline double lattice(XYZ p){
    double a=std::floor(p.x),b=std::floor(p.y),c=std::floor(p.z);
    auto curve=[](double t){return t*t*(3-2*t);};
    double u=curve(p.x-a),v=curve(p.y-b),w=curve(p.z-c);
    constexpr uint32_t dx=501125321,dy=1136930381,dz=1720413743;
    uint32_t t=dx*uint32_t(int32_t(a))+0x6412b95fu,s=dy*uint32_t(int32_t(b)),r=dz*uint32_t(int32_t(c));
    auto h=[](uint32_t q){return int32_t((q^(q>>15))*0x27d4eb2du)*(1./2147483648.);};
    auto row=[&](uint32_t q){return h(q+t)*(1-u)+h(q+t+dx)*u;};
    auto plane=[&](uint32_t q){return row(q+s)*(1-v)+row(q+s+dy)*v;};
    return plane(r)*(1-w)+plane(r+dz)*w;
}
inline double surface(int i,XYZ p){
    auto material=aggregate(i);
    p={p.x*material.scale.x,p.y*material.scale.y,p.z*material.scale.z};
    double a=XYZ{(p.x+.207)*1.264,p.y*1.315,(p.z-.028)*1.434}.length()-.94;
    double b=XYZ{(p.x-.408)*1.49,(p.y+.104)*1.78,(p.z+.091)*1.69}.length()-.863+material.excavation;
    double h=std::clamp(.5+(b-a)*2.12,0.,1.);
    double f=b+(a-b)*h-.236*h*(1-h);
    double cuts=std::max({.697*p.y-.717*p.x-.807,p.z+.22*p.y-.63,.251*p.x-.685*p.y-.566*p.z-.65,p.x+.32*p.z-.875});
    double bowls=std::max(.402-(p-XYZ{-.46,.599,-.639}).length(),.283-(p-XYZ{.634,-.572,.283}).length());
    double variation=sample(421+i*12)*12;
    auto q=p+XYZ{variation,variation*2.176,.14};
    return std::max({f*.71,cuts,bowls})+.076*lattice(q*4.4)+.020*lattice(q*12.7);
}
inline double radius(int i,XYZ normal){
    double a=.25,b=1.154;
    for(int k=0;k<34;k++){
        double r=.5*(a+b);
        if(surface(i,normal*r)<0)a=r;else b=r;
    }
    return b;
}
struct Rock {float x,y,z,r,vx,vy,vz,alive;};
struct Point {float x,y,z,r,tau,shade;};
struct Snapshot {
    uint32_t tag,size,tick,hits;
    uint32_t ejected,returned,visible,active;
    double when,energy;
    float separation,watts,light,simMs;
    Rock solids[count];
    Point dust[grains];
};
static_assert(sizeof(Snapshot)==64+32*count+24*grains);
struct Record{
    double start;
    Snapshot data;
};
// New knots arrive on the same socket as the cameras, never in the middle
// of one command. A whole image uses exactly one pair of knots.
struct Ephemeris {
    static constexpr int history=16;
    Record samples[history]{};
    unsigned used=0;
    bool insert(const Record& p){
        if(p.data.tag!=magic||p.data.size!=sizeof(Snapshot)||!std::isfinite(p.start))return false;
        if(used){
            auto& prev=samples[(used-1)%history];
            if(p.start<prev.start)return false;
            if(p.start==prev.start)return p.data.tick==prev.data.tick;
        }
        samples[used++%history]=p;
        return true;
    }
    struct Segment{
        const Snapshot *a,*b;
        double mix;
        double time()const{return a->when+(b->when-a->when)*mix;}
        XYZ position(int index)const{
            auto& p=a->solids[index];auto& q=b->solids[index];
            const double t=mix,u=1-t,h=t*t*(3-2*t);
            const double scale=t*u*(b->when-a->when);
            return XYZ{p.x,p.y,p.z}*(1-h)+XYZ{q.x,q.y,q.z}*h+
                (XYZ{p.vx,p.vy,p.vz}*u-XYZ{q.vx,q.vy,q.vz}*t)*scale;
        }
    };
    Segment segment(double t)const{
        if(!used)return {};
        unsigned last=used-1,begin=used-std::min(unsigned(history),used);
        const auto* b=&samples[last%history];
        while(last>begin&&t<b->start){
            auto& p=samples[--last%history];
            if(t>=p.start)return {&p.data,&b->data,(t-p.start)/(b->start-p.start)};
            b=&p;
        }
        return {&b->data,&b->data,0};
    }
};
inline Ephemeris timeline;
}
