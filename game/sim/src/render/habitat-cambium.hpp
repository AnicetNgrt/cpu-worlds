#pragma once
// Each architectural section is a capped, offset elliptical paraboloid.
// All coordinates are normalized to a conservative, oriented envelope.
// Y spans -1..1 and X,Z translate linearly with height. A strictly
// concave squared radius keeps each ray's occupied interval connected.
namespace peri::colonies {
struct Cambium {
    float sx,sz,b,a,ox,oz,c;
    explicit Cambium(const Loft& s):sx(s.x),sz(s.z),b(s.dx),a(s.dz),ox(s.ox),oz(s.oz),c(s.cut){}
    inline V local(V q)const{return {(q.x-q.y*ox)*sx,q.y,(q.z-q.y*oz)*sz};}
    inline F inside(V q)const{return (c+q.y*(b-a*q.y))-(sq(q.x)+sq(q.z));}
    inline F project(V p,V d,F inv)const{return ((.5f*b-a*p.y)*d.y-p.x*d.x-p.z*d.z)*inv;}
    inline F reciprocal(V d)const{return 1/hi(1.e-28f,sq(d.x)+sq(d.z)+a*sq(d.y));}
    inline V gradient(V q)const{
        F u=q.x*sx,v=q.z*sz;
        return {u,a*q.y-b*.5f-(ox*u+oz*v),v};
    }
    inline bool sweep(V start,V velocity,F limit,F epsilon,F& near,F& far,V& normal)const{
        V p=local(start),d=local(velocity);
        F inv=reciprocal(d),mid=project(p,d,inv);
        F iv=1/signCopy(hi(1.e-21f,absF(d.y)),d.y);
        F loCap=-p.y*iv-absF(iv),hiCap=-p.y*iv+absF(iv);
        F closest=lo(hiCap,hi(loCap,mid));
        F support=inside(p+d*closest);
        auto valid=(support>0.f)&(hiCap>epsilon)&(loCap<limit);
        if(!any(valid))return false;
        // Solve around the closest point in the capped interval. The
        // discriminant uses the short vector to the clipped closest
        // point rather than the difference of two long, squared ranges.
        F radius=sqrtF(hi(0.f,support)*inv+sq(mid-closest));
        near=sel(valid,hi(loCap,mid-radius),F(1.e23f));
        far=lo(hiCap,mid+radius);
        F t=sel(near>epsilon,near,far);
        V q=p+d*t;
        normal=sel(sel(near>epsilon,loCap-near,far-hiCap)>-.000001f,V(0,signCopy(1,q.y),0),gradient(q));
        return true;
    }
};
}
