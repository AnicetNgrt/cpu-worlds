#pragma once
#include <algorithm>
#include <cmath>
// Does a ray meet a simple solid at all? For rays of light: no step by step walk, one formula each. The ray: o + d*t, d of length 1, t between from and far. grow: how much the solid is wider for this ray.
namespace peri::solid {
template<class V> inline float dot3(const V& a,const V& b){return a.x*b.x+a.y*b.y+a.z*b.z;}
template<class V> inline bool ball(const V& m,const V& d,float r,float from,float far){const float t=std::clamp(-dot3(m,d),from,far);const V p{m.x+d.x*t,m.y+d.y*t,m.z+d.z*t};return dot3(p,p)<=r*r;}      // m: from the middle to o
// A rod from a to b, ra and rb wide, with round ends.
template<class V> inline bool rod(const V& o,const V& d,const V& a,const V& b,float ra,float rb,float from,float far){
    const V m{o.x-a.x,o.y-a.y,o.z-a.z};if(ball(m,d,ra,from,far)||ball(V{o.x-b.x,o.y-b.y,o.z-b.z},d,rb,from,far))return true;
    V u{b.x-a.x,b.y-a.y,b.z-a.z};const float l=std::sqrt(dot3(u,u));if(!(l>1e-6f))return false;u={u.x/l,u.y/l,u.z/l};
    const float s=dot3(m,u),e=dot3(d,u);float t0=from,t1=far;      // the stretch of the ray between the ends
    if(std::fabs(e)>1e-7f){float p=-s/e,q=(l-s)/e;if(p>q)std::swap(p,q);t0=std::max(t0,p);t1=std::min(t1,q);}else if(s<0||s>l)return false;
    if(t0>t1)return false;
    const V n{m.x-u.x*s,m.y-u.y*s,m.z-u.z*s},w{d.x-u.x*e,d.y-u.y*e,d.z-u.z*e};const float k=(rb-ra)/l,r=ra+k*s,g=k*e;
    const float A=dot3(w,w)-g*g,B=dot3(n,w)-r*g,C=dot3(n,n)-r*r;const auto in=[&](float t){return (A*t+2*B)*t+C<=0;};
    return A>1e-9f?in(std::clamp(-B/A,t0,t1)):in(t0)||in(t1);
}
// A box about the middle, r half its sizes; o and d along its sides.
template<class V> inline bool box(const V& o,const V& d,const V& r,float from,float far){
    const float O[3]={o.x,o.y,o.z},D[3]={d.x,d.y,d.z},R[3]={r.x,r.y,r.z};
    for(int k=0;k<3;++k){if(std::fabs(D[k])<1e-9f){if(std::fabs(O[k])>R[k])return false;continue;}const float i=1/D[k];float p=(-R[k]-O[k])*i,q=(R[k]-O[k])*i;if(p>q)std::swap(p,q);from=std::max(from,p);far=std::min(far,q);}return from<=far;
}
// An egg about the middle, r its three radii; o and d along them.
template<class V> inline bool egg(const V& o,const V& d,const V& r,float from,float far){
    const V m{o.x/r.x,o.y/r.y,o.z/r.z},w{d.x/r.x,d.y/r.y,d.z/r.z};const float t=std::clamp(-dot3(m,w)/dot3(w,w),from,far);const V p{m.x+w.x*t,m.y+w.y*t,m.z+w.z*t};return dot3(p,p)<=1;
}
}
