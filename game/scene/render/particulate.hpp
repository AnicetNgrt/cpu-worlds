#pragma once
#include "maps.hpp"
// A value and its analytic local slope from one 3-D lattice evaluation.
// The slope is in cells. Band-limit the value and slope together so the
// normal and the mineral variations wash out over the same footprint.
namespace peri::particulate {
struct Sample {F value;V slope;};
inline Sample grain(V p){
    F x=floorF(p.x),y=floorF(p.y),z=floorF(p.z);
    F u=p.x-x,v=p.y-y,w=p.z-z;
    F a=ease(u),b=ease(v),c=ease(w);
    constexpr int dx=501125321,dy=1136930381,dz=1720413743;
    I t=addi(addi(muli(toI(x),dx),muli(toI(y),dy)),addi(muli(toI(z),dz),ivec(0x6412b95f)));
    auto at=[&](uint32_t off){
        I s=addi(t,ivec(int(off)));
        return toF(muli(xori(s,shr(s,15)),0x27d4eb2d))*0x1p-31f;
    };
    F h000=at(0),h100=at(dx),h010=at(dy),h110=at(dx+dy);
    F h001=at(dz),h101=at(unsigned(dx)+dz),h011=at(unsigned(dy)+dz),h111=at(unsigned(dx)+dy+dz);
    F x00=mix(h000,h100,a),x10=mix(h010,h110,a),x01=mix(h001,h101,a),x11=mix(h011,h111,a);
    F gx0=mix(h100-h000,h110-h010,b),gx1=mix(h101-h001,h111-h011,b);
    F y0=mix(x00,x10,b),y1=mix(x01,x11,b);
    V gradient(mix(gx0,gx1,c)*u*(1-u),mix(x10-x00,x11-x01,c)*v*(1-v),(y1-y0)*w*(1-w));
    return {mix(y0,y1,c),gradient*6};
}
struct Crust {V n;F facet,vein,cavity,grit;};
inline Crust fracture(V p,V n,F cone,F seed){
    Crust out{n,0,0,0,0};
    F cover=smooth(.41f,.081f,cone);
    if(!any(cover>0))return out;
    V offset(seed*41.51f,seed*29.57f,seed*71.74f);
    V q=p+offset;
    auto first=grain(q*3.89f);
    F ridge=first.value;
    V gradient=first.slope;
    F detail=smooth(.127f,.026f,cone),fines=smooth(.043f,.007f,cone);
    F chips=0,grit=0;
    if(any(detail>0)){
        auto branch=grain(V(q.z+q.y*.147f,q.x-.171f*q.z,q.y)*11.83f);
        chips=branch.value*detail;
        gradient=gradient+V(branch.slope.y,branch.slope.z+.147f*branch.slope.x,
                            branch.slope.x-.171f*branch.slope.y)*(.74f*detail);
        if(any(fines>0)){
            auto pores=grain(q*37.31f);
            grit=pores.value*fines;
            gradient=gradient+pores.slope*(fines*(.38f+.52f*sat(.5f-chips)));
            F micro=smooth(.0081f,.0019f,cone);
            if(any(micro>0)){
                auto dust=grain(q*149.13f);
                grit=grit+.69f*dust.value*micro;
                gradient=gradient+dust.slope*(.61f*micro);
                F sand=smooth(.0024f,.00042f,cone);
                if(any(sand>0)){
                    auto fleck=grain(q*587.3f);
                    grit=grit+.43f*fleck.value*sand;
                    gradient=gradient+fleck.slope*(.38f*sand);
                }
            }
        }
    }
    // A fractured dark matrix, small pits and a pale mineralised seam.
    // The negative slope near the fault carves both of its facing walls.
    F field=ridge+.186f*chips+.041f*grit;
    F split=field+.293f*seed-.09f;
    F distance=absF(split);
    F band=.034f+1.36f*cone;
    F edge=bell((distance-band*.99f)/band)*detail;
    F vein=bell(distance/band)*detail;
    F cavity=smooth(-.265f,-.67f,.78f*field+.49f*chips+.32f*grit);
    F slope=(.192f+.132f*cavity+.132f*seed+.24f*edge*signCopy(1,split))*cover;
    V tangent=gradient-n*dot(n,gradient);
    out.n=sel(cover>0,norm(n-tangent*slope+V(1.e-7f)),n);
    out.facet=field*cover;out.vein=vein;
    out.cavity=cavity*cover;
    out.grit=.62f*chips+.38f*grit;
    return out;
}
} // namespace peri::particulate
