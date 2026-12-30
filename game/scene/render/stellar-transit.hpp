#pragma once
#include "voxel.hpp"
#include "ephemeris.hpp"
// Clearance of a spherical occultor against the normalized projected
// stellar photosphere. Linear limb coefficient 0.55 as in LightTransport.
namespace peri::radiometry {
struct Transit {
    static bool enabled(){
        static const bool active=[](){
            const char* p="1";
            return p&&*p=='1'&&!p[1]&&ephemeris::enabled();
        }();
        return active;
    }
    static inline float angle(bool secondary){
        const auto& lamp=ephemeris::sun();
        return float(secondary?lamp.amberAngle:lamp.mainAngle);
    }
    static inline bool secondary(float radius){
        // Fixed radii in legacy callers are emitter labels. Fleet
        // lighting instead passes the exact ephemeris radius.
        return radius==.0029f||(radius!=.0055f&&radius==angle(true));
    }
    static inline float sine(float a){return a*(1-a*a*(1.f/6));}
    static constexpr float pi=3.14159265358979323846f;
    static constexpr float limb=.55f,base=1-limb,norm=1/(1-limb/3.f);
    static inline F arc(F c){
        // Chebyshev interpolation of acos(x)/(pi*sqrt(1-x)) on [0,1].
        const F x=lo(1,absF(c));
        F y=.499999936044f+x*(-.068303568586f+x*(.028239845236f+
            x*(-.015483972110f+x*(.008466341520f+x*(-.003463106564f+x*.000702718729f)))));
        y=y*sqrtF(1-x);
        return sel(c<0,1-y,y);
    }
    static inline F outer(F r){
        F x=hi(0,1-r*r);
        return x*(base+(2*limb/3.f)*sqrtF(x))*norm;
    }
    static inline F circles(F st,F ct,F sb,F cb,F t,float a){
        // The small occultor can lie entirely inside the photosphere.
        // Clip each stellar annulus over its actual azimuth. Rationalize
        // close cosines to retain precision at long range.
        struct Point {float x,w;};
        constexpr Point knots[]={
            {0.99902760693f,0.01213717667f},
            {0.97471269215f,0.13430506694f},
            {0.86744496938f,0.40921150548f},
            {0.64208396195f,0.66883604682f},
            {0.35791603805f,0.66883604682f},
            {0.13255503062f,0.40921150548f},
            {0.02528730785f,0.13430506694f},
            {0.00097239307f,0.01213717667f},
        };
        F lo=::peri::lo(1,absF(t));
        F hi=::peri::lo(1,(st*cb+ct*sb)*(1/a));
        F full=outer(hi)+sel(st>sb,1-outer(lo),0);
        F width=::peri::hi(0,hi-lo),q=sb*sb-st*st;
        F sum=0;
        for(auto [x,w]:knots){
            F r=lo+width*x,y=r*a;
            F z=sqrtF(1-y*y);
            F cosphi=(q-sq(ct*y))/::peri::hi(1.e-30f,(ct*z+cb)*st*y);
            sum=sum+arc(cosphi)*r*(base+limb*sqrtF(1-r*r))*w;
        }
        return sat(full+width*sum);
    }
    static inline F segment(F t,F c){
        // t=sin(theta-beta)/sin(a). At transverse coordinate y the
        // spherical limb falls at -t-c y^2+O(c^3 y^4). The next two
        // terms integrate this curvature against the limb profile.
        t=hi(-1,lo(1,t));
        F g=sqrtF(1-t*t);
        F plain=arc(-t)+t*g*(1/pi);
        F soft=.5f+t*(.75f-.25f*t*t);
        F correction=c*cube(g)*((2.f*base/(3*pi))+.125f*limb*g
            -c*t*(base/pi+.1875f*limb*g));
        return sat(norm*(base*plain+(2*limb/3.f)*soft+correction));
    }
    static inline F opening(F st,F ct,F sb,F cb,float a){
        // theta is the separation of disc centres and beta the
        // occultor's angular radius. a is sin(stellar radius).
        F t=sel(st*sb+ct*cb<0,1,(st*cb-ct*sb)*(1/a));
        if(!any(t<1))return 1;
        if(!any(t>-1))return 0;
        F large=segment(t,lo(.125f,(.5f*a)*ct/hi(1.e-12f,sb)));
        F q=large;
        if(any(sb<8*a)){
            F small=circles(st,ct,sb,cb,t,a);
            q=sel(sb<8*a,mix(small,large,smooth(5*a,8*a,sb)),large);
        }
        return sel(t<1,sel(t>-1,q,0),1);
    }
    static inline F shadow(V center,V lamp,float radius,float angle){
        const float a=sine(angle);
        F axis=dot(center,lamp);
        V p=center-lamp*axis;
        F b2=dot(p,p);
        // 1/cos(a) < 1.0001 for the binary's angular radii.
        F support=1.0001f*(radius+axis*a);
        auto check=(axis>0)&(b2<support*support);
        if(!any(check))return 1;
        F r2=dot(center,center);
        F inv=1/sqrtF(hi(1.e-18f,r2));
        F st=sqrtF(b2)*inv,ct=axis*inv;
        F sb=lo(1,radius*inv),cb=sqrtF(r2-sq(F(radius)))*inv;
        return sel(check,opening(st,ct,sb,cb,a),1);
    }
};
}
