#pragma once
// PERI_CIV_ROOFREST=1: nothing stands on a roof without the roof. Off or unset: every byte as before.
// The great works set tanks, masts, air intakes and roof machines at a planned height, before anybody knows whether a roof was built there.
// When the work is finished, each of them looks straight down from its own feet: a roof under all feet: it stays; the roof lies up to `most` lower: it is set down on it; no level roof: it is left out.
#include "../structure/house_at.hpp"
#include <cstdio>
#include <cstdlib>
namespace civ::rest {
inline bool on(){static const bool k=[]{const char* q=std::getenv("PERI_CIV_ROOFREST");return q&&*q=='1';}();return k;}
// Tanks and masts that roofs() builds from single bodies: which bodies belong together, where they stand and how wide.
struct Loose {size_t from,to;double x,y,z,foot;};
inline std::vector<Loose>& loose(){static thread_local std::vector<Loose> all;return all;}
inline void note(const Build& b,size_t from,double x,double y,double z,double foot){if(on())loose().push_back({from,b.all.size(),x,y,z,foot});}
inline void settle(HouseKit& kit,Build& b){
    if(!on())return;
    std::vector<Loose> own;own.swap(loose());
    constexpr double above=1.2,level=.35;const auto& old=kit.kit.old;
    const auto foot=[&](int part,double& x,double& z){x=z=0;if(part==old.mast)return true;if(part==old.tank){x=z=.7;return true;}if(part==old.intake){x=.7;z=.5;return true;}for(int k:old.roofpod)if(part==k){x=2.8;z=1.6;return true;}return false;};
    double fx=0,fz=0;std::vector<char> is(b.copies.size(),0),part(b.all.size(),0);bool any=!own.empty();for(size_t i=0;i<is.size();++i)if(foot(b.copies[i].part,fx,fz))is[i]=1,any=true;
    if(!any)return;
    for(const Loose& q:own)for(size_t i=q.from;i<q.to;++i)part[i]=1;
    Part bare;for(size_t i=0;i<part.size();++i)if(!part[i])bare.solid.push_back(b.all[i]);for(size_t i=0;i<is.size();++i)if(!is[i])bare.copy.push_back(b.copies[i]);
    const int probe=kit.lib.f.add(std::move(bare));int stay=0,down=0,out=0;
    // The roof under all feet, at most `most` below: 1 level, 0 none or uneven. `free`: level this far outside the feet too, clear of edges, walls and domes.
    const auto roof=[&](P at,P u,P w,double x,double z,double most,double& y,double free=0){double lo=1e30,hi=-1e30;const int feet=x>0?(free>0?9:5):(free>0?5:1);for(int k=0;k<feet;++k){const double g=k>4||x<=0?free:0;const P o=at+u*(k?(k&1?1:-1)*(x+g):0)+w*(k?(k&2?1:-1)*(z+g):0)+P{0,above,0};Found h;h.t=above+most;if(!kit.lib.f.trace(probe,o,{0,-1,0},0,h))return false;lo=std::min(lo,o.y-h.t);hi=std::max(hi,o.y-h.t);}y=lo;return hi-lo<=level;};
    // What stands well stays. Otherwise its own place, then the nearest of 24 round it, first with free roof round the feet, then without.
    const auto find=[&](P at,P u,P w,double x,double z,double most,P& to){double y;if(roof(at,u,w,x,z,most,y)&&std::abs(y-at.y)<=level){to={at.x,y,at.z};return true;}for(double free:{.5,0.})for(int r=0;r<=3;++r)for(int k=0;k<(r?8:1);++k){const double t=k*M_PI/4;const P q=at+P{1.6*r*std::cos(t),0,1.6*r*std::sin(t)};if(roof(q,u,w,x,z,most,y,free)){to={q.x,y,q.z};return true;}}return false;};
    const auto tell=[&](P at,const char* what,double fall){static const bool loud=[]{const char* q=std::getenv("PERI_CIV_ROOFTELL");return q&&*q=='1';}();if(loud)std::fprintf(stderr,"PERI_CIV_ROOFREST at %.1f %.1f %.1f: %s %.2f\n",at.x,at.y,at.z,what,fall);};
    std::vector<Copy> keep;keep.reserve(is.size());
    for(size_t i=0;i<is.size();++i){Copy c=b.copies[i];if(!is[i]){keep.push_back(c);continue;}foot(c.part,fx,fz);P to;
        if(!find(c.at,c.u,c.w,fx*c.sx,fz*c.sz,16,to)){++out;tell(c.at,"left out",0);continue;}
        if(std::abs(to.y-c.at.y)<=level&&to.x==c.at.x&&to.z==c.at.z)++stay;else{++down;tell(c.at,"set down",c.at.y-to.y);c.at=to;c.name=0;}keep.push_back(c);}
    std::vector<char> gone(b.all.size(),0);
    for(const Loose& q:own){const P at{q.x,q.y,q.z};P to;if(!find(at,{1,0,0},{0,0,1},q.foot,q.foot,60,to)){++out;tell(at,"left out",0);for(size_t i=q.from;i<q.to;++i)gone[i]=1;continue;}
        if(std::abs(to.y-at.y)<=level&&to.x==at.x&&to.z==at.z){++stay;continue;}++down;tell(at,"set down",at.y-to.y);for(size_t i=q.from;i<q.to;++i){b.all[i].c=b.all[i].c+(to-at);b.all[i].name=0;}}
    std::vector<Solid> all;all.reserve(b.all.size());for(size_t i=0;i<b.all.size();++i)if(!gone[i])all.push_back(b.all[i]);b.all=std::move(all);
    kit.lib.f.part.pop_back();                                     // the probe was the last part: all later parts keep their numbers
    b.copies=std::move(keep);std::fprintf(stderr,"PERI_CIV_ROOFREST: %d stay, %d set down, %d left out\n",stay,down,out);
}
}
