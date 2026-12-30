// Sweep a sphere of linearly varying radius along a finite axis. The
// minimizer of projected clearance is a useful coverage witness, but
// the first visible ray can strike a different station.
struct ShootHit {
    F along,rd,a,linear,u,t,dist,radius;
    float halfSpan,tilt;
    ShootHit(V center,V axis,V ray,float length,float base,float ratio){
        halfSpan=length;
        along=dot(ray,center);
        rd=dot(ray,axis);
        // Keep the displacement in the plane orthogonal to the ray.
        // Subtracting length squared from world distance squared loses
        // millimetre shoots when their axis points near the observer.
        V p=center-ray*along,k=axis-ray*rd;
        float middle=base*(.5f+.5f*ratio);
        float slope=base*(ratio-1.f)*(.5f/length);
        tilt=1.f-slope*slope;
        // Projected clearance at station z is a*z*z-2*linear*z+c.
        // For a concave quadratic the closer endpoint wins.
        a=dot(k,k)-slope*slope;
        linear=middle*slope-dot(p,k);
        u=lo(length,hi(-length,linear/hi(1.e-18f,a)));
        u=sel(a>1.e-18f,u,sel(linear>0.f,length,-length));
        V h=p+k*u;
        radius=middle+slope*u;
        dist=dot(h,h)-radius*radius;
        t=along+rd*u;
        // A ray within a milliradian of a straight shoot can graze
        // its whole length. A submicrometre transverse error then
        // becomes a millimetre of depth error. Re-form the projected
        // quadratic in double precision only in this narrow band.
        if(any(absF(a)<1.e-6f))axial(center,axis,ray,base,ratio);
    }
    void axial(const V& c,const V& w,const V& ray,float base,float ratio){
        double middle=.5*base*(1.+ratio),slope=.5*base*(ratio-1.)/halfSpan;
        double l=halfSpan;
        for(int i=0;i<int(sizeof(F)/sizeof(float));++i){
            if(std::abs(a.v[i])>=1.e-6f)continue;
            double x=ray.x.v[i],y=ray.y.v[i],z=ray.z.v[i];
            double inv=1./(x*x+y*y+z*z);
            double center=(c.x.v[i]*x+c.y.v[i]*y+c.z.v[i]*z)*inv;
            double axis=(w.x.v[i]*x+w.y.v[i]*y+w.z.v[i]*z)*inv;
            double px=c.x.v[i]-x*center,py=c.y.v[i]-y*center,pz=c.z.v[i]-z*center;
            double kx=w.x.v[i]-x*axis,ky=w.y.v[i]-y*axis,kz=w.z.v[i]-z*axis;
            double A=kx*kx+ky*ky+kz*kz-slope*slope;
            double B=middle*slope-(px*kx+py*ky+pz*kz);
            double s=A>0?std::clamp(B/A,-l,l):B>0?l:-l;
            px+=s*kx;py+=s*ky;pz+=s*kz;
            double r=middle+slope*s;
            a.v[i]=float(A);linear.v[i]=float(B);u.v[i]=float(s);
            radius.v[i]=float(r);dist.v[i]=float(px*px+py*py+pz*pz-r*r);
            t.v[i]=float(center+axis*s);
        }
    }
    // The projected clearance is d^2-r^2. A subpixel taper is a
    // stripe of width 2r seen through a detector of pitch h. Its
    // response must tend to zero linearly with r, without developing
    // holes as it moves between rows. Integrate both sides of the
    // stripe, using a cardinal tent below a pixel and the square
    // detector's axial box above it. Both kernels have unit mass.
    inline F lineBound(F pitch)const{
        return pitch*(2.f*radius+pitch);
    }
    inline F lineArea(F pitch)const{
        F center=sqrtF(hi(0.f,dist+radius*radius));
        F scale=1.f/pitch;
        F near=(radius-center)*scale;
        F far=(radius+center)*scale;
        F box=sat(.5f+near)-sat(.5f-far);
        F y=1.f-sat(far);
        F edge=.5f*sq(1.f-sat(absF(near)));
        F tent=sel(near<0.f,edge,1.f-edge)-.5f*sq(y);
        F fine=smooth(.761f,.19f,radius*scale);
        return sat(box+(tent-box)*fine);
    }
    F front(F filter,F& station)const{
        float l=halfSpan;
        F gap=hi(-dist,filter);
        F cap=sqrtF(gap);
        if(tilt<1.e-6f){
            station=u;
            return t-cap;
        }
        // In the local station y=z-u and eye-facing offset x=t-s,
        // squared clearance is -gap+x*x+2*(p+rd*x)*y+tilt*y*y.
        // Minimize in y, taking the first contact on either round cap
        // or the common tangent. The conjugate root avoids cancellation
        // when a taper is almost parallel to the ray.
        F p=a*u-linear;
        F y=sel(rd>0.f,-l,l)-u;
        F h=gap-y*(2.f*p+a*y);
        F tip=sqrtF(h)-rd*y;
        F side=(p*p+tilt*gap)/hi(1.e-18f,sqrtF(tilt*(p*p+a*gap))-p*rd);
        F x=sel((h>0.f)&((p+rd*tip+tilt*y)*rd>0.f),tip,side);
        x=sel((absF(u)>l*.9999999f)&((p+rd*cap)*u<0.f),cap,x);
        station=lo(l,hi(-l,u-(p+rd*x)/tilt));
        return t-x;
    }
};
