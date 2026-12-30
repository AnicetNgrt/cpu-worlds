#pragma once
// Each bead is an elongated world-space spheroid following a ballistic
// path. A stream shares impact velocity and a parcel of entrained water.
// Transparent jet fragments cover a fraction of a ray. Never write an
// opaque animal depth for a thin, scattered sheet.
struct Bead {
    Vec center,axis;
    Bounds clip;
    float radius,axial,opacity;
    void gather(V ray,F depth,F pixel,F live,F& area,V& moment,F& range)const{
        V source=V(center),tangent=V(axis);
        F at=dot(source,ray);
        V q=ray*at-source;
        F u=dot(tangent,q),v=dot(tangent,ray);
        F inv=1.f/hi(.001f,1.f-axial*v*v);
        F offset=(u*axial*v-dot(ray,q))*inv;
        F t=at+offset;
        auto allow=(t>.002f)&(t<depth)&(live>0.f);
        if(!any(allow))return;
        V close=q+ray*offset;
        F rho=hi(0.f,dot(close,close)-axial*sq(dot(tangent,close)));
        F width=hi(.00001f,t*pixel);
        F blur=hi(.000001f,radius*width);
        F cone=sat(.5f+(radius*radius-rho)*(.5f/blur));
        // A projected ellipsoid smaller than a pixel contributes its
        // area. The projected major axis changes with view direction.
        F projected=sqrtF((1.f-axial*v*v)/hi(.001f,1.f-axial));
        F resolved=sat((float(tau)*.5f*radius*radius)*projected/sq(width));
        F amount=mask(cone*resolved*opacity,allow);
        if(!any(amount>0.f))return;
        F back=sqrtF(hi(0.f,(radius*radius-rho)*inv));
        V p=close-ray*back;
        V normal=p-tangent*(dot(tangent,p)*axial);
        normal=normal*(1.f/sqrtF(hi(1.e-16f,dot(normal,normal))));
        F weight=(1.f-area)*amount;
        area=area+weight;
        moment=moment+normal*weight;
        range=range+weight*hi(.002f,t-back);
    }
};
struct Spray {
    // Surface energy and each droplet share the time and direction of
    // the same event. Impact has a shorter, stronger column than launch.
    template<class Emit> static void form(const Breach& b,const Lens& lens,const Emit& emit){
        if(b.age>1.514f)return;
        D n=wide(b.normal),ahead=wide(b.along),side=wide(b.across);
        double speed=b.alongSpeed,lift=b.upSpeed,r=b.radius;
        const double amount=b.landing?1.:.77;
        double spread=std::min(.258,.79*r/lift);
        constexpr int rays=29;
        for(int i=0;i<rays;i++){
            int base=218*i;
            auto draw=[&](int k){return b.burst.draw(base+k);};
            double angle=tau*(i+.79*draw(0))/rays;
            double direction=std::cos(angle),transverse=std::sin(angle);
            D radial=ahead*direction+side*transverse;
            double launch=spread*((draw(1)-.5)*1.57+(b.landing?.413:.03));
            double prop=(b.landing?.042:.246)+draw(2)*.184;
            double lateral=(.59+1.42*draw(3))*(.916+.144*direction);
            double upward=lift*(.358+.516*draw(4))*amount;
            int cells=4+int(5.*draw(5));
            for(int j=0;j<cells;j++){
                int k=8+10*j;
                double q=(j+.37*draw(k))/cells;
                double dt=launch+.125*q;
                double t=b.age-dt;
                if(t<0.)continue;
                double vz=upward*(1.-.536*q)*(.91+.211*draw(k+1));
                double z=t*(vz-.5*b.gravity*t);
                if(z<-.038)continue;
                double vx=prop*speed*(.91+.176*draw(k+2));
                double vr=lateral*(1.-.384*q+.239*draw(k+3));
                D drift=ahead*vx+radial*vr;
                D foot=wide(b.center)+ahead*(speed*launch*.68)+radial*(r*(.363+.31*draw(k+4)));
                D pos=foot+drift*t+n*z;
                D velocity=drift+n*(vz-b.gravity*t);
                D axis=velocity.unit();
                double radius=r*(.011+.038*q*q)*(.52+.851*draw(k+5));
                double aspect=1.+(.016+.026*q)*velocity.length()/std::max(.0081,radius);
                aspect=std::min(aspect,5.64);
                double broad=radius*aspect;
                double opacity=b.visibility*amount*(.498+.353*draw(k+6))*ease(t/.044)*ease((z+.038)/.058);
                if(opacity<.00001)continue;
                // The sub-pixel bound is a bound on ray contribution,
                // independent of which render packet owns the sample.
                double distance=std::max(.002,pos.dp(lens.forward)-broad);
                double projected=radius*lens.focal/distance;
                if(projected*projected*aspect*opacity<.000042)continue;
                auto clip=lens.ellipsoid(pos,Basis::forward(axis,n),{broad,radius,radius});
                if(clip.empty())continue;
                emit(Bead{pos.f32(),axis.f32(),clip,float(radius),float(1.-1./(aspect*aspect)),float(opacity)});
            }
        }
    }
};
