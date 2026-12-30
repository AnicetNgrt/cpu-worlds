// civ-lie.hpp   WHERE A PATTERN LIES ON A CURVED STONE. Grain and clouds need no direction, only a place; so on curved parts they are asked in space and no longer in a frame that turns with the normal.
// The fault: a=p.dot(along(n)). Round a tower whose axis runs through the origin, along is at right angles to p everywhere: a is 0 all the way round and only the height is left. That is the streak.
// lie(p,n):            as today, bit for bit.
// lie(p,n,&face):      a rounded box: a and b come from the flat side it belongs to. On the rounding the pattern goes over into the one in space; both sides meet there without a seam. n equal to face: bit for bit as today.
// lie(p,n,nullptr,true): a round body: grain and clouds in space. a and b stay as they are, for joints and courses.
// p: place in the part's own metres; n: rounded normal; face: true outward normal of the flat side, for a battered wall the battered one.
#pragma once
namespace civ::skin {
inline double rnd3(int a,int b,int c,unsigned k){return rnd(a,b,k^unsigned(c)*0x9e3779b9u);}
// Smooth noise in space, 0 to 1, spread as wide as noise() in the plane.
inline double noise3(double x,double y,double z,unsigned k){
    const double fx=std::floor(x),fy=std::floor(y),fz=std::floor(z);const int i=int(fx),j=int(fy),l=int(fz);const double u=soft(x-fx),v=soft(y-fy),w=soft(z-fz);double s[2];
    for(int m=0;m<2;++m){const double a=rnd3(i,j,l+m,k);const double b=rnd3(i+1,j,l+m,k);const double c=rnd3(i,j+1,l+m,k);const double d=rnd3(i+1,j+1,l+m,k);const double low=a*(1-u)+b*u,high=c*(1-u)+d*u;s[m]=low*(1-v)+high*v;}
    return .5+1.16*((s[0]*(1-w)+s[1]*w)-.5);
}
struct Lie {double a=0,b=0,round=0;P p,along,v;bool flat=false;};
inline Lie lie(P p,P n,const P* face=nullptr,bool curved=false){
    Lie q;const P f=face?*face:n;q.flat=std::abs(f.y)>.7;const P up=q.flat?P{0,0,1}:P{0,1,0};q.along=up.cross(f).unit();q.v=f.cross(q.along);q.a=p.dot(q.along);q.b=p.dot(q.v);q.p=p;
    if(curved)q.round=1;else if(face){const double off=1-n.dot(f);q.round=off>1e-6?soft(off/.20):0;}      // .20: 37 degrees, well before the middle of the edge at 45
    return q;
}
// Two patterns mixed keep their contrast.
inline double both(double plane,double space,double t){return (plane*(1-t)+space*t)/std::sqrt(t*t+(1-t)*(1-t));}
// In place of noise(a/sa,b/sb,k): sa along the wall, sb up it.
inline double cloud(const Lie& q,double sa,double sb,unsigned k){
    if(q.round<=0)return noise(q.a/sa,q.b/sb,k);const double s=noise3(q.p.x/sa,q.p.y/(q.flat?sa:sb),q.p.z/(q.flat?sb:sa),k);if(q.round>=1)return s;
    return .5+both(noise(q.a/sa,q.b/sb,k)-.5,s-.5,q.round);
}
// In place of grain(a,b,size,n,px,k). across: a second, independent one (today grain(b,a,...)).
inline double grain(const Lie& q,double size,int n,double px,unsigned k,bool across=false){
    if(q.round<=0)return across?grain(q.b,q.a,size,n,px,k):grain(q.a,q.b,size,n,px,k);
    double s=0,w=.5,l=size;const P p=q.p+P{.37,.61,.83}*(size*(across?7.:1.));for(int i=0;i<n;++i){const double f=keep(l,px);if(f<=0)break;s+=w*f*(noise3(p.x/l,p.y/l,p.z/l,k+unsigned(i))-.5);l*=.47;w*=.62;}
    if(q.round>=1)return s;return both(across?grain(q.b,q.a,size,n,px,k):grain(q.a,q.b,size,n,px,k),s,q.round);
}
inline Lie moved(const Lie& q,double a,double b){Lie m=q;m.p=q.p+q.along*(a-q.a)+q.v*(b-q.b);m.a=a;m.b=b;return m;}
inline double grainAt(const Lie& q,double a,double b,double size,int n,double px,unsigned k){return q.round<=0?grain(a,b,size,n,px,k):grain(moved(q,a,b),size,n,px,k);}
inline double cloudAt(const Lie& q,double a,double b,double sa,double sb,double more,unsigned k){if(q.round<=0)return noise(a/sa+more,b/sb,k);return cloud(moved(q,a+more*sa,b),sa,sb,k);}
}
