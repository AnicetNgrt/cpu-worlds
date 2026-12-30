#pragma once
// Somebody who is made when the first ray reaches the room he can take up. Until then only that room is known (roomOf() in people-form.hpp), which costs next to nothing.
// Whoever is not seen and throws no shadow into the picture is never made. Included by people-maker.hpp, after people-form.hpp.
#include <atomic>
#include <cmath>
#include <cstdio>
#include <memory>
#include <mutex>
#include "people-form.hpp"
namespace civcity::people {
struct Later final : FarForm {
    using Maker_=std::shared_ptr<const Form>(*)(unsigned,double);
    Maker_ make;unsigned seed;double time;
    mutable std::once_flag once;mutable std::shared_ptr<const Form> held;mutable const FarForm* made=nullptr;
    Later(Maker_ m,unsigned s,double t,P a,P b):make(m),seed(s),time(t){lo=a;hi=b;}
    const FarForm& real()const{std::call_once(once,[&]{held=make(seed,time);made=static_cast<const FarForm*>(held.get());
            const P a=made->lo,b=made->hi;if(a.x<lo.x||a.y<lo.y||a.z<lo.z||b.x>hi.x||b.y>hi.y||b.z>hi.z){static std::atomic<int> said{0};if(said++<3)std::fprintf(stderr,"PERI_CIV people: FAULT, somebody reaches out of his room, seed %u, time %.3f\n",seed,time);}});return *made;}
    // His own box, asked as Posed::near() in civ-city.cpp asks it: a ray that misses it is turned away as it was without the room around it.
    static bool near(const Form& f,P o,P d,double from,double far){
        const double a[3]={o.x,o.y,o.z},b[3]={d.x,d.y,d.z},l[3]={f.lo.x,f.lo.y,f.lo.z},h[3]={f.hi.x,f.hi.y,f.hi.z};
        for(int i=0;i<3;++i){
            if(std::abs(b[i])<1e-12){if(a[i]<l[i]||a[i]>h[i])return false;continue;}
            const double p=(l[i]-a[i])/b[i],q=(h[i]-a[i])/b[i];from=std::max(from,std::min(p,q));far=std::min(far,std::max(p,q));
        }
        return from<=far;
    }
    bool trace(P o,P d,double from,double far,double pixel,FormHit& h)const override{const FarForm& f=real();return near(f,o,d,from,far)&&f.trace(o,d,from,far,pixel,h);}
    bool blocks(P o,P d,double from,double far,double pixel)const override{const FarForm& f=real();return near(f,o,d,from,far)&&f.blocks(o,d,from,far,pixel);}
    bool average(P d,FormHit& h,double& share)const override{return real().average(d,h,share);}
    void places(P (&at)[spots])const override{real().places(at);}
    void own(P at,P normal,double seen,OwnLight& l)const override{real().own(at,normal,seen,l);}
    void shaded(P at,P normal,const P (&side)[3],OwnLight& l)const override{real().shaded(at,normal,side,l);}
    double covers(P o,P d,double from,double far,double wide,P& colour)const override{return real().covers(o,d,from,far,wide,colour);}
    double beside(P at,P normal)const override{return real().beside(at,normal);}
#ifdef CIV_FORM_EIGHT
    bool eights(P o,double pixel)const override{return real().eights(o,pixel);}
    unsigned eight(P o,const P* d,double from,double far,double pixel,FormHit* h)const override{return real().eight(o,d,from,far,pixel,h);}
#endif
};
// Time 0 is the loader, who asks for everybody once so that every head is there before the first picture: he gets the person himself.
inline std::shared_ptr<const Form> later(const char* name,Later::Maker_ make,unsigned seed,double t){
    P a,b;if(t==0||!civ::life::roomOf(name,a,b,place::run,place::rise))return make(seed,t);
    const std::string_view k=name;if(k=="walker"||k.substr(0,4)=="suit")return make(seed,t);      // the walker's room is 14 m long; a suit has lamps of its own, which are looked for in every picture
    return std::allocate_shared<Later>(civ::life::Again<Later>(),make,seed,t,a,b);
}
// Somebody on a lap: the room goes with the place on the way.
inline std::shared_ptr<const Form> laterLap(Later::Maker_ make,unsigned n,double t){
    if(t==0)return make(n,t);const civ::life::Lap& l=civ::life::laps().at(n);const civ::life::Circuit& r=*l.way;const civ::life::Circuit::At o=r.at(r.lap(l.start+r.speed*std::fmod(t,r.length/r.speed)));
    const P m{o.x-r.p[0][0],o.y-r.p[1][0],o.z-r.p[2][0]};return std::allocate_shared<Later>(civ::life::Again<Later>(),make,n,t,m+P{-1.1,-.6,-1.1},m+P{1.1,2.4,1.1});
}
}
