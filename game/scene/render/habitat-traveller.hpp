#pragma once
#include "habitat-crew.hpp"
#include "habitat-portrait.hpp"
#include "citizens.hpp"

namespace peri::yard {
// Reserve an integer interval above static lot, foliage and signage tags.
// The low 14 bits retain the garment panel or complete face expression.
constexpr int wearerMark=0xc00000;
constexpr int wearerCount=metropolis::visorPort-metropolis::cotton+1;
inline void clothing(const Surface& hit,F width,F id,V& n,V& paint,F& metal,F& rough){
    auto active=(hit.origin>float(wearerMark-1))&(hit.origin<float(wearerMark+wearerCount*16384));
    if(!any(active))return;
    F address=sel(active,hit.origin-float(wearerMark),F(16));
    F slot=floorF(address*(1.f/16384.f)),region=address-slot*16384.f;
    auto swatch=[&](int mat){return absF(slot-float(mat-metropolis::cotton))<.25f;};
    V tint(.212f,.305f,.369f);
    tint=sel(swatch(metropolis::cotton),V(.793f,.724f,.621f),tint);
    tint=sel(swatch(metropolis::legwear),V(.124f,.152f,.164f),tint);
    tint=sel(swatch(metropolis::band),V(.192f,.334f,.305f),tint);
    tint=sel(swatch(metropolis::sleeve),V(.469f,.246f,.201f),tint);
    tint=sel(swatch(metropolis::highViz),V(.868f,.439f,.107f),tint);
    tint=sel(swatch(metropolis::ocher),V(.637f,.408f,.147f),tint);
    tint=sel(swatch(metropolis::reflector),V(.779f,.856f,.849f),tint);
    tint=sel(swatch(metropolis::boots)|swatch(metropolis::glove),V(.107f,.085f,.073f),tint);
    tint=sel(swatch(metropolis::visorHead),V(.571f,.662f,.659f),tint);
    paint=sel(active,tint,paint);
    metal=sel(active,.03f,metal);
    rough=sel(active,.74f,rough);
    n=sel(active,unitOrZero(hit.n),n);
    metropolis::tailoring(hit,region,id,width,paint,metal,rough);
    if(metropolis::hasPortrait(region))
        metropolis::portrait(hit,id,region,width,n,paint,metal,rough);
}
// A remote suit uses the same articulated actor as the public galleries.
// Its origin is the observer-relative pilot position in metres. Only
// the local vertical needs the observer's double precision body frame.
inline bool traveller(Kit& out,const Camera& c,const Ship& guest,Pt p,double t){
    if(!(guest.id&colonies::walkCycle)||!(guest.up.x>=2.f&&guest.up.x<=9.f))return false;
    const int tag=2*int(.5f*guest.up.x);
    if(guest.up.x>tag+1.f)return false;
    if(tag==2&&(c.nearBody<0||c.nearBody>4||c.nearBody==1))return true;
    const auto axis=::ephemeris::lunar;
    const Pt up=tag==2?(Pt{c.nearEye[0],c.nearEye[1],c.nearEye[2]}+p*1.e-6).unit():
        Pt{axis.x,axis.y,axis.z}*(tag==6?-1.:1.);
    const auto east=(std::abs(up.y)<.82?alongY:alongX).cp(up).unit();
    const auto south=east.cp(up);
    const auto facing=east*std::sin(guest.up.z)+south*std::cos(guest.up.z);
    const auto feet=p-up*(tag==2?1.77:tag==4?1.61:1.397);
    civic::Actor peer{};
    peer.id=(guest.id&65535)+(tag<6?0x10000:0x07000000);
    peer.kind=civic::Kind::Person;
    peer.forward={0,0,1};
    peer.up={0,1,0};
    peer.gait=guest.up.x-tag;
    peer.speed=guest.up.y;
    peer.action=civic::Action::Travel;
    metropolis::Crew crew;
    auto place=Axes::from(feet,facing,up);
    const Pt eye{p.size(),0,0};
    if(tag==2)crew.person(peer,t,eye,true);
    else{
        // Keep clothing, complexion and the body clock across the
        // last step from the moving car or its fixed platform.
        if(tag==4){
            peer.variant=peer.id*0x7feb352du;
            peer.phase=float(peer.id%97)*(1.f/97.f);
        }else{
            peer.variant=civic::traffic::variant(peer.id);
            peer.phase=float(peer.variant&255u)*(1.f/256.f);
        }
        crew.citizen(peer,t,eye);
    }

    // Deck cloth and orbital materials have separate palette indices.
    // Use diffuse workwear and a polished visor on the personal suit.
    constexpr int suit[]={
        enamel,graphite,titanium,caution,brass,carbon,cerulean,cerulean,
        film,gold,graphite,thermal,titanium,enamel,graphite,carbon,
        enamel,brass,composite,lampIce,titanium,thermal,carbon,graphite
    };
    static_assert(sizeof(suit)/sizeof(int)==metropolis::visorPort-metropolis::cotton+1);
    for(auto part:crew.parts){
        part.mid=place.at(part.mid);
        part.u=place.dir(part.u);
        part.v=place.dir(part.v);
        part.w=place.dir(part.w);
        const int cloth=(part.skin&63)-metropolis::cotton;
        if(tag!=2&&cloth>=0&&cloth<=metropolis::visorPort-metropolis::cotton){
            // Cloth and expression fit in the integer precision of a
            // single float. Use a valid base material for every cast.
            const int wearer=tag==4?int(peer.id):part.skin>>6;
            part.skin=wearer*64+fabric;
            float mark=part.origin<=-33000.f?-33000.f-part.origin:16.f;
            part.origin=float(wearerMark+cloth*16384)+mark;
        }else part.skin=cloth>=0&&cloth<=metropolis::visorPort-metropolis::cotton?suit[cloth]:enamel;
        out.parts.push_back(part);
    }
    return true;
}
}
