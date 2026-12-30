#pragma once
#include "simd.hpp"
#include <algorithm>
#include <cmath>

namespace peri::geo::terrace {
// Survey frame in body-centred metres. The platform is a plane through
// the balanced datum. Geocentric radius increases towards its corners.
struct Lot {
    double radius,level,width,depth,feather;
    double x[3],up[3],z[3];
};
inline constexpr Lot sites[]={
    {1420000.,6542.485,1510.,745.,500.,
     {-0.9248004327417395,0.03151691789802711,-0.3791448845585297},{-0.36062477230608236,0.2449032003160807,0.8999845532419587},{0.12121853488587427,0.9690351419639799,-0.2151208042913828}},
    {14000000.,8584.156,1135.,860.,500.,
     {-0.19233717794298702,-0.9508084260100639,-0.24283687324867426},{-0.5484413229786665,-0.10105462412114652,0.830060285878769},{-0.8137681028587553,0.29283322894097713,-0.5020260698386724}},
    {11000000.,8202.716,776.,465.,500.,
     {0.9768018958051893,0.16070993578924228,-0.14152869988099787},{-0.023534858422278544,0.7374627808758671,0.6749775976000064},{0.21284775495746075,-0.6559885390473301,0.7241373280311671}}
};
inline double project(const double* v,double a,double b,double c){return a*v[0]+b*v[1]+c*v[2];}
// Public scalar input is a unit surface normal. Positive margin
// reserves room beyond the finished platform for a rock's support.
inline double weight(int id,double a,double b,double c,double margin=0.){
    if(id<2||id>4)return 0.;
    const auto& q=sites[id-2];
    const double r=q.radius+q.level;
    if(std::abs(a-q.up[0])*r>3840.+margin*2.||std::abs(b-q.up[1])*r>3840.+margin*2.||
       std::abs(c-q.up[2])*r>3840.+margin*2.)return 0.;
    double x=std::max(0.,std::abs(r*project(q.x,a,b,c))-q.width-margin);
    double z=std::max(0.,std::abs(r*project(q.z,a,b,c))-q.depth-margin);
    double t=std::clamp(1.-std::sqrt(x*x+z*z)/q.feather,0.,1.);
    return t*t*(3.-2.*t);
}
struct Grade {
    const Lot* lot=nullptr;
    Vec east{},north{},offset{};
    float localX=0,localZ=0,scale=0,cut=0;
    double init(int id,double a,double b,double c,double ground,double texture){
        lot=id>=2&&id<=4?sites+id-2:nullptr;
        if(!lot)return ground;
        const auto& q=*lot;
        const double r=q.radius+q.level;
        double x=r*project(q.x,a,b,c),z=r*project(q.z,a,b,c);
        double da=(a-q.up[0])*q.radius,db=(b-q.up[1])*q.radius,dc=(c-q.up[2])*q.radius;
        offset={float(da),float(db),float(dc)};
        double limit=std::max(0.,std::sqrt(da*da+db*db+dc*dc)-3410.);
        cut=float(limit*limit);
        scale=float(r/q.radius);
        auto basis=[&](const double* v){return Vec{float(v[0])*scale,float(v[1])*scale,float(v[2])*scale};};
        east=basis(q.x);north=basis(q.z);localX=float(x);localZ=float(z);
        double w=terrace::weight(id,a,b,c);
        if(w==0.)return ground;
        // Exact correction written without subtracting two planetary radii.
        double h2=(x*x+z*z)/(r*r),cosine=std::sqrt(1.-h2);
        double plane=q.level+(x*x+z*z)/(r*cosine*(1.+cosine));
        double small=std::clamp(texture,-.338,.338)*.518;
        return ground+w*(plane+small-ground);
    }
    inline F blend(F x,F z,F& tx,F& tz,F& radial)const{
        tx=hi(0.f,absF(x)-float(lot->width));
        tz=hi(0.f,absF(z)-float(lot->depth));
        radial=sqrtF(tx*tx+tz*tz);
        return sat(1.f-radial*(1.f/float(lot->feather)));
    }
    inline F weight(V dp)const{
        if(!lot||(cut>0&&!any(dot(dp,dp)>cut)))return 0.f;
        V physical=dp+V(offset);
        F x=localX+dot(dp,V(east)),z=localZ+dot(dp,V(north));
        F tx,tz,gap;
        F t=blend(x,z,tx,tz,gap);
        return mask(t*t*(3.f-2.f*t),dot(physical,physical)<3410.f*3410.f);
    }
    template<bool shade> inline void apply(V p,float base,F& layer,F fine,V fineSlope,V& g,V& bed,F& variance,F& rough)const{
        if(!lot||(cut>0&&!any(dot(p,p)>cut)))return;
        V position=V(offset)+p;
        auto projects=dot(position,position)<3410.f*3410.f;
        if(!any(projects))return;
        F x=localX+dot(p,V(east)),z=localZ+dot(p,V(north));
        F tx,tz,r;
        F t=mask(blend(x,z,tx,tz,r),projects);
        F w=t*t*(3.f-2.f*t);
        if(!any(w>0.f))return;
        F inv=float(1./(lot->radius+lot->level));
        F square=x*x+z*z,cosine=sqrtF(hi(.5f,1.f-square*inv*inv));
        F datum=float(lot->level-double(base));
        F target=datum+square*inv/(cosine*(1.f+cosine))+.518f*lo(.338f,hi(-.338f,fine));
        if constexpr(shade){
            F derivative=(-6.f/float(lot->feather))*t*(1.f-t)/hi(.00001f,r);
            V shoulder=(V(east)*signCopy(tx,x)+V(north)*signCopy(tz,z))*derivative;
            V plane=(V(east)*x+V(north)*z)*(inv/(cosine*cosine*cosine));
            V transition=shoulder*(target-layer);
            V small=mask(fineSlope*.518f,absF(fine)<.338f);
            g=g*(1.f-w)+(plane+small)*w+transition;
            bed=bed*(1.f-w)+plane*w+transition;
            F atten=sq(1.f-.482f*w);
            variance=variance*atten;rough=rough*atten;
        }
        layer=sel(w>.9999999f,target,layer+w*(target-layer));
    }
};
}
