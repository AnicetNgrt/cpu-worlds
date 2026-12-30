#pragma once
// The bed under a drawn crust. A `form` is drawn, but never solid: whoever comes near walks under it. So under the skin lie plates, ordinary bodies, never seen: each follows the slope of the skin and stays
// a quarter of a metre below it everywhere, small where the skin is rough, large where it is smooth. People hover 1.9 m over what carries them, so .9 m between a plate and the highest point of the skin over it
// still keeps the eye a metre clear of the rock.
//   bed(b, crust, ground, skip, rule)    b: the maker's bodies, with b.at = 0 and b.yaw = 0 (the place's own chart); ground(x, z): height of the measured land; skip(x, z, size): true where nobody can come, such as under decks;
//   rule(x, z): {how far the skin may rise over a plate, the smallest plate}: fine where people walk, coarse where only ships come
// Bow city: `BowCity::bed()` in bow.hpp. Lava bridge: once for each of bridgeCrust(record, seed, 0) and (record, seed, 1).
#include "crust.hpp"
namespace civ::rock {
struct BedTold {int plates=0,rough=0;double worst=0;int blocks=0;};
template<class Ground,class Skip,class Rule> BedTold bed(Build& b,const Crust& c,Ground ground,Skip skip,Rule rule,double largest=8){
    BedTold told;const auto seen=[&](double x,double z){return std::max(c.grid(x,z),ground(x,z));};
    const auto plate=[&](auto&& self,double x,double z,double s)->void{
        if(skip(x,z,s))return;const double lap=std::min(.25,s*.12),r=s/2+lap;const int n=std::max(3,int(2*r/.27)+1);double m=0,ax=0,az=0,sq=0,over=0;std::vector<double> h(size_t(n)*n);
        for(int j=0;j<n;++j)for(int i=0;i<n;++i){const double q=-r+2*r*i/(n-1),o=-r+2*r*j/(n-1),y=seen(x+q,z+o);h[size_t(j)*n+i]=y;m+=y;ax+=q*y;az+=o*y;sq+=q*q;over=std::max(over,y-ground(x+q,z+o));}
        if(over<.12)return;m/=n*n;ax/=sq;az/=sq;const auto [slack,smallest]=rule(x,z);double least=1e9,most=-1e9;for(int j=0;j<n;++j)for(int i=0;i<n;++i){const double q=-r+2*r*i/(n-1),o=-r+2*r*j/(n-1),e=h[size_t(j)*n+i]-(m+ax*q+az*o);least=std::min(least,e);most=std::max(most,e);}
        if(most-least>slack&&s>smallest*1.01){for(int e:{-1,1})for(int o:{-1,1})self(self,x+e*s/4,z+o*s/4,s/2);return;}
        told.worst=std::max(told.worst,most-least);told.rough+=most-least>1.6;++told.plates;const P v=P{-ax,1,-az}.unit(),u=P{1,ax,0}.unit(),w=u.cross(v);const double thick=.35+std::min(2.5,(most-least)/2),top=m+least-.25;      // the finest relief of the skin, up to .16 m, is not in its grid
        
        Solid& o=b.put(Box,{0,0,0},{r*std::sqrt(1+ax*ax),thick,r*std::sqrt(1+az*az)},Granite);o.u=u;o.v=v;o.w=w;o.c=P{x,top,z}-v*thick;};
    for(double z=c.cz-c.half+largest/2;z<c.cz+c.half;z+=largest)for(double x=c.cx-c.half+largest/2;x<c.cx+c.half;x+=largest)plate(plate,x,z,largest);
    // Between plates and old ground lies a hollow, and ships slipped in under the rim and found no way out. So it is filled: upright blocks, each inside its own field and under the lowest skin there, so none can
    // come out of a slope as a tilted plate would. They reach 4.6 m into the land: its record has a point every 10 m, and between them the real land lies up to 3.7 m lower.
    const auto fill=[&](auto&& self,double x,double z,double s)->void{
        if(skip(x,z,s))return;const int n=int(s/.27)+2;double least=1e9,most=-1e9,land=1e9,over=0;for(int j=0;j<n;++j)for(int i=0;i<n;++i){const double q=x-s/2+s*i/(n-1),o=z-s/2+s*j/(n-1),y=seen(q,o),g=ground(q,o);least=std::min(least,y);most=std::max(most,y);land=std::min(land,g);over=std::max(over,y-g);}
        if(over<.12)return;if(most-least>1.3&&s>2.01){for(int e:{-1,1})for(int o:{-1,1})self(self,x+e*s/4,z+o*s/4,s/2);return;}
        const double top=least-.3,low=land-4.6;++told.blocks;Solid& o=b.put(Box,{0,0,0},{s/2,(top-low)/2,s/2},Granite);o.u={1,0,0};o.v={0,1,0};o.w={0,0,1};o.c=P{x,(top+low)/2,z};};
          // only to compare pictures with and without them
    for(double z=c.cz-c.half+largest/2;z<c.cz+c.half;z+=largest)for(double x=c.cx-c.half+largest/2;x<c.cx+c.half;x+=largest)fill(fill,x,z,largest);
    return told;
}
}
