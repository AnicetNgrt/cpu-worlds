#pragma once
// Included inside geo::brook once the surface packet and light field
// are available. All lengths are metres in the geodetic chart.
namespace alluvium {
// A world cell used both by the rising channel wave and by the
// illuminated gravels. Cancel the observer-relative warp exactly as
// in the elevation sampler, before choosing the integer lattice.
struct Parcel {
    F x,y,z;
    I t;
    Parcel(const Frame& f,int index,V p,uint32_t salt){
        const auto& s=f.layers[index];
        const float h=f.layers[index-1].origin;
        F u=dot(V(s.axisU),p)+s.phaseX-.391f*h;
        F v=dot(V(s.axisV),p)+s.phaseY+.277f*h;
        F w=dot(V(s.axisW),p)+s.phaseZ-.197f*h;
        F i=floorF(u),j=floorF(v),k=floorF(w);
        x=u-i;y=v-j;z=w-k;
        t=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),
            addi(muli(toI(k),pitchZ),ivec(int32_t(uint32_t(s.salt)+salt))));
    }
    inline F roll(uint32_t delta)const{
        return corner(addi(t,ivec(int32_t(delta))));
    }
};
// The Hessian of a trilinearly blended cubic packet. Only the long
// ripple band reaches this path, after spatial and temporal exposure.
struct Curve {
    F xx,yy,zz,xy,xz,yz;
    Curve(const Parcel& q,ParcelClock::Phase phase){
        auto at=[&](uint32_t salt){
            return q.roll(salt)*phase.s+q.roll(salt+0x749afae1u)*phase.c;
        };
        // A corner offset is an unsigned lattice address modulo 2^32.
        constexpr uint32_t px=pitchX,py=pitchY,pz=pitchZ;
        F a=at(0),b=at(px),c=at(py),d=at(px+py);
        F e=at(pz),f=at(pz+px),g=at(pz+py),h=at(pz+px+py);
        F x=q.x,y=q.y,z=q.z;
        F u=x*x*(3.f-2.f*x),v=y*y*(3.f-2.f*y),w=z*z*(3.f-2.f*z);
        F du=6.f*x*(1.f-x),dv=6.f*y*(1.f-y),dw=6.f*z*(1.f-z);
        F db=mix(b-a,d-c,v),df=mix(f-e,h-g,v);
        F ac=mix(a,b,u),bd=mix(c,d,u),eg=mix(e,f,u),fh=mix(g,h,u);
        xx=6.f*(1.f-2.f*x)*mix(db,df,w);
        yy=6.f*(1.f-2.f*y)*mix(bd-ac,fh-eg,w);
        zz=6.f*(1.f-2.f*z)*(mix(eg,fh,v)-mix(ac,bd,v));
        xy=du*dv*mix((d-c)-(b-a),(h-g)-(f-e),w);
        xz=du*dw*(df-db);
        yz=dv*dw*((fh-eg)-(bd-ac));
    }
};
// Trace the inverse stellar path through the same depth and moving
// water as the camera. The projected 2x2 determinant is computed with
// tr(H)-n.H.n and n.cof(H).n, independent of the tangent basis.
inline F focus(const Frame& f,V site,V n,V k,V flow,F depth,F width,F response){
    constexpr int layer=12;
    const auto& s=f.layers[layer];
    const auto& clock=parcelClock(f.riverTime);
    const auto& epoch=clock.drift;
    F kd=sat(dot(k,n));
    F mu=sqrtF(.4375f+.5625f*sq(kd));
    V p=site+(k-n*kd)*(.75f*depth/mu);
    F mixin=smooth(.5f,0.f,absF(F(epoch.a)));
    auto make=[&](float age,uint32_t salt){
        return Curve(Parcel(f,layer,p-flow*(age*(1.f/.718f)),salt),clock.crest);
    };
    Curve a=make(epoch.a,0x4353bd1au+epoch.first);
    Curve b=make(epoch.b,0x9a71d742u+epoch.second);
    F xx=mix(b.xx,a.xx,mixin),yy=mix(b.yy,a.yy,mixin),zz=mix(b.zz,a.zz,mixin);
    F xy=mix(b.xy,a.xy,mixin),xz=mix(b.xz,a.xz,mixin),yz=mix(b.yz,a.yz,mixin);
    F x=dot(n,V(s.axisU))*s.wavelengthMeters;
    F y=dot(n,V(s.axisV))*s.wavelengthMeters;
    F z=dot(n,V(s.axisW))*s.wavelengthMeters;
    F tr=xx+yy+zz-xx*sq(x)-yy*sq(y)-zz*sq(z)-2.f*(xy*x*y+xz*x*z+yz*y*z);
    F det=sq(x)*(yy*zz-sq(yz))+sq(y)*(xx*zz-sq(xz))+sq(z)*(xx*yy-sq(xy))
          +2.f*(x*y*(xz*yz-xy*zz)+x*z*(xy*yz-xz*yy)+y*z*(xy*xz-yz*xx));
    F ref=depth*(1.f-.75f*kd/mu)*(.063f*s.scale)*response;
    F jac=1.f-ref*tr+sq(ref)*det;
    // Finite disc and shutter width bound the fold. Normalize to the
    // response of the uncurved sheet with that same aperture.
    F blur=.143f+sat(width*4.5f+.09f*depth);
    return sqrtF((1.f+sq(blur))/(sq(jac)+sq(blur)))-1.f;
}
// A submerged bar sorts its grains by the Shields threshold.
// tau = rho Cf U² and tau* = tau / ((rho_s-rho) g D).
// The stone density ratio is 2.65. With Cf=.0062 and threshold
// .045, the mobility length is measured in metres. This estimates
// the local armouring diameter, not the current suspended mass.
struct Sorting {
    F mobile,exposure,tone;
    Sorting(F bulkSpeed,F deposit){
        mobile=(.0062f/(1.65f*9.81f*.045f))*sq(bulkSpeed);
        exposure=mobile/(mobile+.028f);
        tone=sat(.65f-.23f*exposure+.17f*deposit);
    }
    F occupancy(float diameter,F cover)const{
        F d=.35f+.65f*mobile/(mobile+.12f*diameter);
        F settled=diameter/(diameter+.45f*mobile);
        F area=.11f+.89f*sat(.28f+.77f*d*settled-.54f*cover);
        return area;
    }
};
struct Floor {
    V normal,point;
    F sand=0,occ=1,stone=0,tone=0,support=0,average=0;
    Floor(const Frame& f,V site,V n,F width,F column,F speed,F deposit,V direction,const Sorting& graded){
        point=site;normal=n;
        support=smooth(7.5f,1.64f,width)*smooth(15.f,4.7f,column);
        if(!any(support>0.f))return;
        V slope(0);
        F glint=0;
        auto fines=[&](int j,float weight,uint32_t salt){
            const auto& t=f.layers[j];
            F keep=smooth(.89f*t.wavelengthMeters,.24f*t.wavelengthMeters,width);
            if(!any(keep>0.f))return;
            auto basis=t;
            basis.kind=0;basis.salt=int32_t(uint32_t(t.salt)+salt);
            auto h=sample<true,true>(basis,site,-f.layers[j-1].origin);
            slope=slope+(V(t.axisU)*h.du+V(t.axisV)*h.dv+V(t.axisW)*h.dw)*
                        (keep*(weight*.23f*t.wavelengthMeters));
            glint=glint+h.h*(weight*keep);
        };
        fines(10,.41f,0x653594d1u);fines(11,.57f,0x1af37043u);
        fines(12,.46f,0x5cf30b82u);fines(13,.31f,0xa18a3d91u);
        fines(14,.217f,0x7622172fu);
        fines(15,.149f,0x149a3a2du);
        F carry=sat(.19f+.75f*graded.exposure-.47f*deposit-.16f*glint);
        sand=sat(graded.tone+.49f*glint);
        // Sorted clasts live in three independent oblique lattices.
        // Each rounded cap has compact support inside its owner cell.
        // Height, normal, oxidation and the projected contact fringe
        // all use the same local quadratic, with a filtered perimeter.
        auto clasts=[&](int j,float amp,uint32_t salt){
            const auto& t=f.layers[j];
            F ratio=width*t.scale;
            F keep=smooth(.51f,.11f,ratio)*smooth(0.f,.44f,column*t.scale);
            F occupied=graded.occupancy(.57f*t.wavelengthMeters,deposit);
            keep=keep*occupied;
            // The submerged clast population contributes its mean
            // area even on a footprint containing many cells.
            F mass=.079f*(1.f-smooth(.51f,.11f,ratio))*amp*occupied;
            average=average+(1.f-average)*mass;
            if(!any(keep>0.f))return;
            Parcel a(f,j,site,salt);
            F hue=a.roll(0x73bcafcdu);
            F shape=a.roll(0xd41b5137u);
            F radius=(.181f+.255f*sat(.43f+.41f*shape+.18f*glint))*(.91f+.09f*carry);
            F free=.469f-radius;
            F x=a.x-.5f+free*a.roll(0xef56cc29u);
            F y=a.y-.5f+free*a.roll(0xda74ca53u);
            F z=a.z-.5f+free*a.roll(0x1c342805u);
            // Rounded, jointed cobbles. Imbrication and one worn
            // planar edge perturb the same positive quadratic that
            // supplies the rim and bed normal. Neither the support
            // nor its derivative extends into an adjacent cell.
            F jx=a.roll(0xc6f14ba3u),jy=a.roll(0xdca43879u),jz=a.roll(0x84b9a2edu);
            // Flow-aligned imbrication. The low upstream face and
            // steeper downstream joint belong to this same stone.
            V bend=direction+n*(.28f+.319f*shape);
            F sorted=graded.exposure*.64f;
            auto align=[&](F old,Vec axis){
                return mix(old,dot(V(axis),bend)*t.wavelengthMeters,sorted);
            };
            jx=align(jx,t.axisU);jy=align(jy,t.axisV);jz=align(jz,t.axisW);
            F projection=x*jx+y*jy+z*jz;
            F blade=.28f+sq(.83f-hue*.61f);
            F nx=jy+.57f*jz,ny=jz-.71f*jx,nz=.57f*jx-.71f*jy;
            F fracture=hi(0.f,x*nx+y*ny+z*nz-radius*(.44f+.19f*shape));
            F facet=2.9f*fracture;
            F r2=sq(x)+sq(y)+sq(z)+blade*sq(projection)+fracture*facet;
            F rim=r2-sq(radius);
            F soft=.0032f+.91f*ratio*radius;
            // Convolve the stone's apparent ellipse with the ray
            // footprint. Preserve its area instead of the centre
            // intensity when the ellipse becomes subpixel.
            F variance=sq(ratio)*(.127f+.083f*blade);
            F widened=sq(radius)+variance;
            F fraction=sq(radius)/widened;
            F silhouette=fraction*ease(sat(.5f+.5f*(widened-r2)/(soft+variance)));
            F c=keep*silhouette*amp;
            F bound=smooth(.5f,.462f,hi(absF(a.x-.5f),hi(absF(a.y-.5f),absF(a.z-.5f))));
            c=c*bound;
            F t1=blade*projection;
            V out=(V(t.axisU)*(x+t1*jx+facet*nx)+V(t.axisV)*(y+t1*jy+facet*ny)
                 +V(t.axisW)*(z+t1*jz+facet*nz))*t.wavelengthMeters;
            F lift=.52f/sqrtF(.012f+hi(0.f,-rim));
            lift=lift*(.74f/(1.f+3.46f*sq(ratio)));
            slope=slope*(1.f-.65f*c)-out*(lift*c);
            tone=mix(tone,hue+.21f*glint+.34f*sat(facet*9.4f),c);
            F shelter=1.f-.28f*keep*amp*bound*ease(sat(1.f-absF(rim)/(.018f+soft)));
            occ=occ*shelter;
            stone=stone+(1.f-stone)*c;
        };
        clasts(13,.94f,0x6458326bu);
        clasts(12,.69f,0x9367be79u);
        clasts(11,.37f,0xbb3423a7u);
        clasts(14,.71f,0x9fe0c97du);
        stone=stone+(1.f-stone)*average;
        normal=norm(n-(slope-n*dot(n,slope)));
    }
};
}
