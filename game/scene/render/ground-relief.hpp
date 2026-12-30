#pragma once
#include "town-maps.hpp"
// Included after erosion.hpp. Pelagos, always. The 30 m size of the land made
// round pits of one width on every hill and plain (pits-2: with it out, the
// round shadows fall to a fifth and less at nine places, six of them random; no
// other size makes them). Water and creep fill such holes wherever soil or
// rubble lies, which is up to the slope loose ground can hold. There this size
// goes. Bare rock steeper than that keeps it until it has a true form of its own.
// One rule from slope and rock. Rivers, lakes, shores and everything built keep
// the ground they were made on: the rule fades out there with a continuous
// slope. A town with a map keeps its plots, streets and walls; every other
// place keeps 3 km round it. The same function gives the height under a ray, a
// foot, a root and a shadow.
namespace peri::relief {
constexpr bool on(){return true;}
constexpr float SHARE=.04f,ROCK=1.f;
constexpr int TOWNS=int(sizeof(TOWN)/sizeof(TOWN[0]));
struct Origin {
    struct Near {const TownMap* m;float u,v;};
    Vec to[erosion::PLACES]{};float reach[erosion::PLACES]{};int count=0;Near map[TOWNS]{};int maps=0;
    void init(double x,double y,double z){
        count=0;maps=0;
        for(const auto& m:TOWN){
            const double k=m.radius*1.e-7,below=m.radius-(x*m.o[0]+y*m.o[1]+z*m.o[2])*k; // the map lies at the town's own height
            if(below<4.5e3)map[maps++]={&m,float(((x*m.e[0]+y*m.e[1]+z*m.e[2])*k-m.u0)/TOWN_CELL-1.),float(((x*m.f[0]+y*m.f[1]+z*m.f[2])*k-m.v0)/TOWN_CELL-1.)};
        }
        const auto& projection=erosion::projection();
        for(int i=0;i<erosion::PLACES;i++){
            const auto& q=erosion::PLACE[i];
            const double r=projection.radius[i],k=projection.scale[i],a=q[0]*k-x,b=q[1]*k-y,c=q[2]*k-z;
            if(!(a*a+b*b+c*c<3.e5*3.e5))continue;
            bool mapped=false;for(const auto& m:TOWN)mapped=mapped||(q[0]*m.o[0]+q[1]*m.o[1]+q[2]*m.o[2])/r>1.-2.e-8; // within 2 km of a map's middle the map says it
            if(!mapped){reach[count]=float(q[3])+erosion::KEEP;to[count++]={float(a),float(b),float(c)};}
        }
    }
    static F cell(const uint8_t* t,I at){
#ifdef __AVX512F__
        return F(_mm512_cvtepi32_ps(_mm512_and_si512(_mm512_i32gather_epi32(at,t,1),_mm512_set1_epi32(255))))*(1.f/255.f);
#else
        return F(_mm512_cvtepi32_ps(_mm512_and_si512(_mm512_i32gather_epi32(reinterpret_cast<const int*>(t),at,1),_mm512_set1_epi32(255))))*(1.f/255.f);
#endif
    }
    // 1 on free ground, 0 on ground somebody built on. grad: its slope
    F free(V p,V& grad)const{
        F w(1.f);grad=V(0.f);
        for(int k=0;k<count;k++){V d=V(to[k])-p;w=w*smooth(reach[k],reach[k]+6000.f,sqrtF(dot(d,d)));}
        for(int k=0;k<maps;k++){
            const TownMap& m=*map[k].m;const float inv=float(1./TOWN_CELL);
            const V e(Vec{float(m.e[0]),float(m.e[1]),float(m.e[2])}),f(Vec{float(m.f[0]),float(m.f[1]),float(m.f[2])});
            const F u=dot(p,e)*inv+map[k].u,v=dot(p,f)*inv+map[k].v,i=floorF(u),j=floorF(v),s=u-i,t=v-j;
            const float nu=float(m.nu-3),nv=float(m.nv-3);
            const auto in=(i>-.5f)&(j>-.5f)&(i<nu+.5f)&(j<nv+.5f);if(!any(in))continue;
            const I at=addi(toI(lo(F(nu),hi(F(0.f),i))),muli(toI(lo(F(nv),hi(F(0.f),j))),m.nu));
            const F s1=1.f-s,t1=1.f-t;
            const F a[3]={.5f*s1*s1,.5f+s*s1,.5f*s*s},b[3]={.5f*t1*t1,.5f+t*t1,.5f*t*t},da[3]={s-1.f,1.f-2.f*s,s},db[3]={t-1.f,1.f-2.f*t,t};
            F q(0.f),qu(0.f),qv(0.f);
            for(int r=0;r<3;r++)for(int c=0;c<3;c++){const F z=cell(m.cell,addi(at,ivec(r*m.nu+c)));q=q+z*a[c]*b[r];qu=qu+z*da[c]*b[r];qv=qv+z*a[c]*db[r];}
            q=mix(F(1.f),sat(q),mask(F(1.f),in));
            const F own=q*q*(3.f-2.f*q),turn=mask(6.f*q*(1.f-q)*inv,in);
            grad=grad*own+(e*qu+f*qv)*(turn*w);w=w*own;
        }
        return w;
    }
};
// Two sizes of the land were cut into steps along their own lines of equal value, not along level beds: the 134 m band into terraces (kind 7), and the
// hard bed of fields.hpp into a ridge beside a trough. Every bump and hollow got rings like contour lines. Soil has no such steps and real beds lie
// level (rock-steps.hpp), so both go here, everywhere but at places.
// Terrace: metres the 134 m band stands above (+) or below its own smooth form, and what the steps add to its slope. at: the band's smooth value, grad: slope with steps
struct Terrace {F height;V slope;};
inline Terrace terrace(F at,V grad,F metres,F footprint){
    const F q=at*3.1f,f=q-floorF(q),t=sat((f-.281f)*2.21f),rate=mix(F(.062f*3.1f),F(.221f*3.1f),smooth(.125f,.018f,footprint*(1.f/134.f)))*(2.21f*6.f*t*(1.f-t)-1.f),fade=smooth(47.f,24.f,footprint);
    return {(t*t*(3.f-2.f*t)-f)*(metres*fade),grad*(rate/(1.f+rate)*fade)};
}
// The hard bed (hardbed::Contact, same numbers): step height and its change with depth.
struct Bed {F depth,u2,gate;explicit Bed(F at):depth(at-19.03006f),u2(sq(depth*(1.f/14.f))),gate(hi(0.f,1.f-u2)){}F relief()const{return (1.24f*depth)*(gate*gate*gate);}F slope()const{return 1.24f*(gate*gate)*(1.f-7.f*u2);}};
// guide: slope of the bands from 94 km to 516 m (the short steps of the 134 m band are steep on every plain and say nothing about soil). high: metres over the sea, head: level of the lake here, both on the finished land.
// parent, tilt: depth in the folded beds without the 30 m band, and its slope; bench: strength of the hard bed. steps: terraces of the 134 m band. wild: 0 at a place, which keeps its steps and with them its ground to the bit. lifted: metres of finished land for a metre of this size, more than one on uplifted hills. hump, dip: today's 30 m band about its mean, and its slope. land: the slope before this.
inline F shape(const Origin& o,V p,V n,V guide,F footprint,F high,F head,F parent,V tilt,F hump,V dip,const Terrace& steps,V land,F bench,F lifted,F wild,V& slope){
    slope=V(0.f);const F lift=(high-head-1.f)*(1.f/9.f),q0=sat(lift),foot=q0*q0*(3.f-2.f*q0);F h(0.f);
    if(!any(foot>0.f)||!any(footprint<48.f))return h;
    V edge;const V g=guide-n*dot(n,guide);const F S=sqrtF(dot(g,g)+1.e-8f),rock=smooth(.50f,.90f,S),free=o.free(p,edge),keep=free*foot;
    if(!any(keep>0.f))return h;
    const F share=mix(F(SHARE),F(ROCK),rock);
    h=(share-1.f)*hump*lifted;
    slope=dip*((share-1.f)*lifted);
    // The hard bed is cut by the same 30 m size and prints its round patches a second time as little steps: it takes the calmed size too.
    const Bed was(parent+.42f*hump),now(parent+.42f*share*hump);const F left=1.f-wild;
    h=h+bench*(now.relief()*left-was.relief())-steps.height*(lifted*wild);
    slope=slope+((tilt+dip*(.42f*share))*(now.slope()*left)-(tilt+dip*.42f)*was.slope())*bench-steps.slope*(lifted*wild);
    slope=slope*keep+edge*(h*foot);slope=slope+land*(h*free*(6.f/9.f)*q0*(1.f-q0));slope=slope-n*dot(n,slope);
    return h*keep;
}
}
