// Heights and distances along one ray over a planet. Read inside namespace pelagic.
// A local pressure ray knows the camera height independently of its
// rounded world position. Along this ray delta = |eye+s*d|^2 - R^2.
// In the near field evaluate it relative to the reference sphere.
struct Radial {
    float radius,eye,weight,offset;
    F pivot;
    static inline F add(F x,F y,F z){
#ifdef __AVX512F__
        return F(_mm512_fmadd_ps(x.v,y.v,z.v));
#else
        return F(_mm256_fmadd_ps(x.v,y.v,z.v));
#endif
    }
    inline Radial(float r,float h,F along):radius(r),eye(h),pivot(along){
        // Along an orbital ray, height uses the original nearest
        // point. The camera-relative expansion is best conditioned
        // only within a few hundred km of the pressure shell.
        float u=std::clamp((.36f-std::abs(h))*(1.f/.24f),0.f,1.f);
        weight=u*u*(3.f-2.f*u);
        offset=float(double(h)*(2.*r+h));
    }
    inline F height(V position,F distance)const{
        if(!(weight>0))return len(position)-radius;
        F delta=add(distance,distance-2.f*pivot,offset);
        F u=delta*(1.f/(radius*radius));
        // 2/(1+sqrt(1+u)) through the second order. The omitted
        // contribution is below 0.7 mm in the 31.6 km water shell.
        F local=(delta*(.5f/radius))*add(u,add(u,.125f,-.25f),1.f);
        if(weight>=1.f)return local;
        return mix(len(position)-radius,local,weight);
    }
    inline F difference(F z)const{
        return (z-eye)*(2.f*radius+eye+z);
    }
    inline F root(F z,F impact)const{
        if(!(weight>0))return sqrtF(sq(radius+z)-impact);
        F span=add(pivot,pivot,difference(z));
        if(weight>=1.f)return sqrtF(span);
        return sqrtF(mix(sq(radius+z)-impact,span,weight));
    }
    template<class M> inline F site(F z,F rise,M outbound)const{
        F raw=sel(outbound,pivot+rise,pivot-rise);
        if(!(weight>0))return raw;
        // Use the product of the two roots for the one nearest
        // the eye. A negative discriminant keeps the tangent.
        F sign=sel(outbound,F(1),F(-1));
        F small=sign*difference(z)/hi(1.e-12f,rise+absF(pivot));
        F local=sel((sign*pivot<0)&(rise>0),small,raw);
        return weight>=1.f?local:mix(raw,local,weight);
    }
    inline F enter(F z,F rise)const{return site(z,rise,F(0)>0);}
    inline F exit(F z,F rise)const{return site(z,rise,F(1)>0);}
    inline F side(F z,F squared,F distance)const{
        if(!(weight>0))return squared-sq(radius+z);
        F joint=(z-eye)*(2.f*radius+eye+z);
        F near=(distance-2.f*pivot)*distance-joint;
        if(weight>=1.f)return near;
        return mix(squared-sq(radius+z),near,weight);
    }

};
