#pragma once
// A limb in normalized muscle coordinates is the union of balls
// centred at (s,0,0), -h <= s <= +h, of radius 1 + slope*s.
// The two end spheres and the cone that envelopes them have identical
// normals at their seams. Scaling the local y/z axes makes the ends
// anisotropic without changing contact in this normalized metric.
namespace peri::fauna {
struct Envelope {
    float half=0,slope=0;
#if !defined(PERI_FAUNA_SKELETON)
    struct Beam {
        V position,ray,closest,across;
        F invQ,base,projection;
        F A,B,C,u,radial,gap;
        float half,slope,slant;
        Beam(const Envelope& e,V p,V q):
          position(p),ray(q),half(e.half),slope(e.slope),slant(1.f-slope*slope){
            invQ=1.f/hi(1.e-15f,dot(q,q));
            base=-dot(p,q)*invQ;
            projection=q.x*invQ;
            closest=p+q*base;
            across=V(1,0,0)-q*projection;
            A=slant-q.x*projection;
            B=closest.x+slope;
            C=dot(closest,closest)-1.f;
            u=hi(-half,lo(half,B/hi(1.e-12f,A)));
            radial=1.f+slope*u;
            V offset=closest-across*u;
            gap=dot(offset,offset)-sq(radial);
        }
        V closestPoint()const{return closest-across*u;}
        F metric(F s)const{
            V offset=closest-across*s;
            return dot(offset,offset)-sq(1.f+slope*s);
        }
        // Minimize the first contact time over the admissible end
        // spheres and the sole interior extremum. The quotient for u
        // switches to its conjugate near cancellation so a ray nearly
        // parallel to the side does not produce a long seam.
        template<bool rear>
        F root()const{
            constexpr float sign=rear?1.f:-1.f;
            F edge=base+projection*u+sign*sqrtF(hi(0.f,-gap*invQ));
            auto candidate=[&](F s,auto include){
                F q=metric(s);
                F t=base+projection*s+sign*sqrtF(hi(0.f,-q*invQ));
                auto valid=include&(q<0.f);
                edge=sel(valid,rear?hi(t,edge):lo(t,edge),edge);
            };
            auto real=(gap<0.f);
            candidate(F(-half),real);candidate(F(half),real);
            F det=sq(B)-A*C;
            F shift=-sign*ray.x*sqrtF(hi(0.f,invQ*det/slant));
            F sum=B+shift;
            auto safe=(B*shift<0.f)|(absF(sum)<1.e-6f);
            F numerator=sel(safe,B-shift,C+det/slant),denominator=sel(safe,A,sum);
            auto defined=absF(denominator)>1.e-10f;
            F s=numerator/sel(defined,denominator,F(1));
            candidate(hi(-half,lo(half,s)),defined&real&(det>0.f)&(absF(s)<half));
            return edge;
        }
    };
    void field(V p,V& local,F& r)const{
        F s=hi(-half,lo(half,(p.x+slope)*(1.f/(1.f-slope*slope))));
        local=V(p.x-s,p.y,p.z);
        r=1.f+slope*s;
    }
#endif
};
}
