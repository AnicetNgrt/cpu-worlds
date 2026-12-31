#pragma once
#include "parts.hpp"
#include "maps.hpp"
#include "braid-track.hpp"
#include "particulate.hpp"
#include "screen-size.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace peri::ringsim {
// Distances in renderer units (1000 km). One second is one orbital second.
// A uniform 1000 kg/m^3 planet of radius 16,000 km has GM ~1.145e15 SI.
inline constexpr double GM=.001145;
inline constexpr float outerRadius=34.98f,innerRadius=18.94f;
inline constexpr float iceHalf=.0000085f, dustHalf=.0019f;
inline constexpr double twoPi=6.2831853071795864769;
inline double omega(double r){return std::sqrt(GM/(r*r*r));}

struct D {
    double x,y,z;
    D()=default;
    D(Vec p):x(p.x),y(p.y),z(p.z){}
    D(double x,double y,double z):x(x),y(y),z(z){}
    D operator+(D b)const{return {x+b.x,y+b.y,z+b.z};}
    D operator-(D b)const{return {x-b.x,y-b.y,z-b.z};}
    D operator*(double k)const{return {x*k,y*k,z*k};}
    double dp(D v)const{return x*v.x+y*v.y+z*v.z;}
    D cp(D v)const{return {y*v.z-z*v.y,z*v.x-x*v.z,x*v.y-y*v.x};}
    double length()const{return std::sqrt(dp(*this));}
    D unit()const{return (*this)*(1./length());}
    Vec f()const{return {float(x),float(y),float(z)};}
};
inline D local(const Camera& c){
    return c.nearBody==1?D(c.nearEye[0],c.nearEye[1],c.nearEye[2]):D(c.pos)-D(world[1].pos);
}
// E(-x) on [0,20], repeated squaring of a fourth-order expansion. Avoid
// subtracting nearly equal transmittances in the grazing transmission lobe.
inline F expNeg(F x){
    F y=lo(20.f,hi(0.f,x))*(-1.f/64.f);
    return sq(pow32(1+y*(1+y*(.5f+y*(.16666667f+y*.04166667f)))));
}
inline F exprel(F x){
    return sel(x<.018f,1-x*(.5f-x*(.16666667f-x*.04166667f)),(1-expNeg(x))/hi(.018f,x));
}
inline F occultation(V pos,V l,F footprint,float angle=.0051f){
    F span=hi(0,-dot(pos,l));
    F w=.081f+span*angle+footprint*.63f;
    F radius=len(pos+l*span);
    return ease(sat(.5f+(radius-16.05f)*(.5f/w)));
}
struct Zone {F tau,ice,dust,area;};
#include "filaments.hpp"
// Same normal optical depth for the observer and for direct illumination
// projected onto the gas giant. Blur the shadow by a finite stellar disc.
inline F shadow(V n,V k,F footprint,float radius=-1){
    // The projected crossing uses signed direction. Optical depth is
    // positive from either face, including after the seasonal equinox.
    const F incidence=dot(k,ringAxis());
    F transit=-dot(n,ringAxis())/signCopy(hi(.000001f,absF(incidence)),incidence);
    V p=(n+k*transit)*16;
    F r=len(p);
    auto active=(transit>0)&(r>innerRadius-.5f)&(r<outerRadius+.5f);
    if(!any(active))return 0;
    F angle=radius;
    if(radius<0.f){
        const auto& star=ephemeris::sun();
        angle=float(star.mainAngle);
        if(ephemeris::enabled())
            angle=sel(dot(k,lightVector(star.amber))>dot(k,lightVector(star.key)),float(star.amberAngle),angle);
    }
    F w=hi(.024f,16*(footprint+absF(transit)*angle*2));
    auto z=zone(r,w);
    return mask(z.area*(1-expNeg((z.tau+z.dust)/hi(.0001f,absF(incidence)))),active);
}
inline F hg(F cosine,float g){
    F y=1+g*g-2*g*cosine;
    return (1-g*g)/(y*sqrtF(y));
}
inline F phase(F cos,F fines){
    F ice=.58f*hg(cos,-.39f)+.26f*hg(cos,.31f)+.16f+.33f/(1+317*(1+cos));
    return mix(ice,.35f+.65f*hg(cos,.82f),fines);
}
// Power-of-two azimuthal periods keep the 2*pi seam closed. Split the
// phase at the eye in double precision. Only local displacements travel
// through the vector registers, preserving centimetres at 25,000 km.
struct WakeGrid {
    int col,row,period;
    float p00,p01,p10,p11;
    float fx,fy,rateX,rateY;
    void anchor(double r,double angle,int k,int seed,float rx,float ry){
        rateX=rx;rateY=ry;
        period=1<<k;
        auto split=[&](double v,int mask,int& base,float& f){
            base=int(int64_t(std::floor(v))&mask)+seed;
            f=float(v-std::floor(v));
        };
        split(period*(r*rateX+angle/twoPi),period-1,col,fx);
        split(period*(2*angle/twoPi-r*rateY),(period<<1)-1,row,fy);
        auto h=[](uint32_t x){
            x^=x>>16; x*=0x7feb352du; x^=x>>15;
            x*=0x846ca68bu;return float(int32_t(x^(x>>16)))*4.65661287e-10f;
        };
        uint32_t a=(col&(period-1))*501125321u;
        uint32_t b=((col+1)&(period-1))*501125321u;
        uint32_t c=(row&(2*period-1))*1136930381u;
        uint32_t d=((row+1)&(2*period-1))*1136930381u;
        p00=h(a+c); p01=h(b+c); p10=h(a+d); p11=h(b+d);
    }
    inline F sample(F dr,F turns,F width)const{
        F x=dr*rateX+turns,y=turns*2-dr*rateY;
        float k=float(period);
        F amp=smooth(1.63f,.28f,width*(k*rateX));
        if(!any(amp>0))return 0;
        x=x*k+fx;y=y*k+fy;
        F i=floorF(x),j=floorF(y),u=ease(x-i),v=ease(y-j);
        if(all((absF(i)<.5f)&(absF(j)<.5f)))
            return mix(mix(p00,p01,u),mix(p10,p11,u),v)*amp;
        auto wrap=[](I value,int cells,int prime){
            return muli(_mm512_and_si512(value,ivec(cells-1)),prime);
        };
        I a=addi(toI(i),ivec(col)),b=addi(toI(j),ivec(row));
        I x0=wrap(a,period,501125321), x1=wrap(addi(a,ivec(1)),period,501125321);
        I y0=wrap(b,period<<1,1136930381), y1=wrap(addi(b,ivec(1)),period<<1,1136930381);
        auto h=[](I v){return toF(hash(v))*4.65661287e-10f;};
        return mix(mix(h(addi(x0,y0)),h(addi(x1,y0)),u),mix(h(addi(x0,y1)),h(addi(x1,y1)),u),v)*amp;
    }
};
struct Pattern {
    WakeGrid stream,grid[6];
    float ageRate=0;
    void anchor(double r,double angle,double age,int seed){
        double shift=omega(r)*age;
        ageRate=float(shift);
        stream.anchor(r,angle-shift,10,seed+2317,.0168f,.00348f);
        constexpr int power[]={13,15,18,21,24,27};
        constexpr float across[]={.0179f,.0241f,.0168f,.0212f,.0139f,.0176f};
        constexpr float along[]={.0056f,.0027f,.0038f,.0022f,.0054f,.0047f};
        for(int i=0;i<6;i++)grid[i].anchor(r,angle-shift,power[i],seed+i*317,across[i],along[i]);
    }
    F evaluate(F dr,F dphi,F shear,F footprint)const{
        F turns=(dphi+shear*ageRate)*(1.f/6.28318530718f);
        const float levels[6]={.37f,.54f,.66f,.69f,.74f,.79f};
        // Long, gently meandering wakes carry the short-scale texture
        // with them as their Keplerian pitch changes.
        F bend=stream.sample(dr,turns,footprint);
        F sum=.372f*bend;
        dr=dr+.000791f*bend;
        turns=turns+.0000164f*bend;
        for(int i=0;i<6;++i)sum=sum+levels[i]*grid[i].sample(dr,turns,footprint);
        return sum;
    }
};
struct Wake {
    Pattern a,b;
    float blend=0;
    void init(D ex,D axis,double radius,double time){
        if(radius<6)return;
        D x=axis.cp(D(0,1,0)).unit();
        double bearing=std::atan2(ex.dp(axis.cp(x)),ex.dp(x));
        auto segment=int(std::floor(time/480.));
        double t=time-segment*480.;
        float u=float(std::max(0.,(t-426.)/54.));
        blend=u*u*(3.f-2.f*u);
        a.anchor(radius,bearing,t,(segment&65535)*17011);
        if(blend>0)b.anchor(radius,bearing,t-480.,((segment+1)&65535)*17011);
    }
    inline F detail(F r0,F r,F dr,F across,F along,F footprint,F travel)const{
        F visibility=smooth(7.6f,3.8f,travel);
        if(!any((visibility>0)&(footprint<.096f)))return 0;
        F a0=sqrtF(r0),a1=sqrtF(hi(1,r));
        F shear=dr*(r0+r+a0*a1)/hi(1.f,(a0+a1)*r*a1);
        F p=lo(.75f,hi(-.75f,across/hi(2.f,r0+along)));
        F t=sq(p);
        F angle=p*(1-t*(.33331f-t*(.1993f-t*(.13465f-t*.072817f))));
        F out=a.evaluate(dr,angle,shear,footprint);
        if(blend>0)out=mix(out,b.evaluate(dr,angle,shear,footprint),blend);
        return out*visibility;
    }
};

// The outermost resolved grains are finite solids above and below the
// unresolved ice. A ray traverses their circular-orbit bins in physical
// order. Sector phase is recomputed on crossing a radial boundary, since
// neighbouring semimajor axes have different angular velocities.
inline bool resolvedIce(){
    static const bool enabled=[](){
        const char* text="1";
        return text&&*text=='1'&&!text[1];
    }();
    return enabled;
}

template<int bits> struct GrainBand {
    static constexpr int sectors=1<<bits;
    static constexpr double stride=(25.*twoPi)/sectors;
    int x0,y0;
    float fx,fy,shear,aspect,layer;
    // The full projected support is 3.7 km plus a cell traversal halo.
    // Keep an integer sector and a small fractional phase separately. A
    // large age multiplied by a radial offset otherwise consumes the
    // sub-cell bits of every ray long before one orbital season elapses.
    static constexpr int half=bits==25?1024:4096;
    static_assert((half-32)*stride>.0037);
    std::vector<int> sectorsAt;
    int primary=0,advance=0;
    int roll=0,slope=0;
    // Angular velocity in 2^-32 turns per physical second. Inclination
    // and spin phase stay attached to the orbiting material, independent
    // of the current view and the azimuth wrap.
    void clock(double time){
        auto turns=[&](int speed){
            return int(uint32_t(std::llround(std::remainder(time*speed,4294967296.))));
        };
        roll=turns(bits==25?243713:333383);
        slope=turns(bits==25?1043:1501);
    }
    struct Rotation {
        V axis;
        F sine,cosine;
        V turn(V v,F angle)const{return v*cosine+cross(axis,v)*angle+axis*(dot(v,axis)*(1-cosine));}
    };
    Rotation orient(I id)const{
        I tilt=hash(xori(id,ivec(0x7d36b721)));
        auto value=[&](int shift){return toF(_mm512_and_si512(shr(tilt,shift),ivec(255)))-127.5f;};
        V n=norm(V(value(0),value(8),value(16)));
        I speed=shr(hash(xori(id,ivec(0x1e6f4a19))),22);
        F v=toF(addi(addi(ivec(roll),muli(speed,slope)),tilt))*0x1p-31f;
        F phase=absF(v);
        F x=signCopy(lo(phase,1-phase),v)*3.14159265358979323846f;
        F z=x*x;
        F s=x*(1+z*(-.16666666667f+z*(.0083333333333f+z*(-.00019841269841f+
            z*(2.7557319224e-6f+z*(-2.50521084e-8f))))));
        F c=1+z*(-.5f+z*(.041666666667f+z*(-.001388888889f+
            z*(2.48015873e-5f+z*(-2.7557319224e-7f+z*2.0876757e-9f)))));
        return {n,s,signCopy(c,.5f-phase)};
    }
    std::vector<float> fractionAt;
    static bool direct(){
        static const bool enabled=[](){
            const char* text="1";
            return text&&*text=='1';
        }();
        return enabled;
    }
    void assign(double bearing,double time){
        sectorsAt.resize(2*half);
        // A shared integer shear keeps the projected phase inside a
        // signed Q16.16 word through several seasons. Fall back to the
        // direct sector table whenever its residual would not fit.
        double center=(x0+.5)*stride;
        double w=omega(center);
        int64_t phase=int64_t(std::floor((bearing-w*time)*(sectors/twoPi)));
        int64_t delta=int64_t(std::nearbyint(1.5*w*time*25./center));
        primary=int(phase&(sectors-1));
        advance=int(delta&(sectors-1));
        fractionAt.clear();
        bool fits=true;
        for(int i=0;i<2*half;++i){
            int row=x0+i-half;
            double radius=(row+.5)*stride;
            uint32_t x=uint32_t(row+19813);
            x=(x^(x>>16))*0x7feb352du;
            x=(x^(x>>15))*0x846ca68bu;
            double jitter=((x^(x>>16))>>8)*0x1p-24;
            double u=(bearing-omega(radius)*time)*(sectors/twoPi)+jitter;
            double packed=std::nearbyint((u-double(phase+delta*(i-half)))*65536.);
            if(packed>2147483647.||packed< -2147483648.){fits=false;break;}
            sectorsAt[i]=int(packed);
        }
        if(fits)return;
        fractionAt.resize(2*half);
        for(int i=0;i<2*half;++i){
            int row=x0+i-half;
            auto hash=[](uint32_t x){
                x=(x^(x>>16))*0x7feb352du;
                x=(x^(x>>15))*0x846ca68bu;
                return x^(x>>16);
            };
            // Same row hash and same Kepler law as the local expansion.
            // Every observer shares this inertial guiding centre.
            double jitter=(hash(row+19813)>>8)*0x1p-24;
            double radius=(row+.5)*stride;
            double u=(bearing-omega(radius)*time)*(sectors/twoPi)+jitter;
            double first=std::floor(u);
            sectorsAt[i]=int(int64_t(first)&(sectors-1));
            fractionAt[i]=float(u-first);
        }
    }
    void init(D ex,D axis,double radius,double time,float z){
        D base=axis.cp(D(0,1,0)).unit();
        double bearing=std::atan2(ex.dp(axis.cp(base)),ex.dp(base));
        double r=radius/stride;
        double phase=(bearing-omega(radius)*time)*(sectors/twoPi);
        x0=int(std::floor(r));y0=int(int64_t(std::floor(phase))&(sectors-1));
        fx=float(r-x0);fy=float(phase-std::floor(phase));
        aspect=float(radius/25.);
        shear=float(omega(radius)*time/aspect);
        layer=z;
        if(resolvedIce())clock(time);
        if(direct()){
            assign(bearing,time);
            fy=0;
        }
    }
    // A conservative angular footprint of the ballistic particles.
    // The local DDA still computes position, coverage and light. The
    // table only rejects directions with no reachable outer sphere.
    struct Sight {
        static constexpr int cols=128,rows=72;
        std::vector<float> marks;
        Vec f,right,up;
        float tx=0,ty=0,pitch=0;
        bool blank(V d,F pixel)const{
            F z=dot(d,V(f));
            F inv=1/hi(.5f,z);
            F x=dot(d,V(right))*inv*tx+float(cols/2);
            F y=dot(d,V(up))*inv*ty+float(rows/2);
            I ix=toI(lo(float(cols-1),hi(0,x)));
            I iy=toI(lo(float(rows-1),hi(0,y)));
            I k=addi(ix,muli(iy,cols));
#if defined(__AVX512F__)
            F seen(_mm512_i32gather_ps(k,marks.data(),4));
#else
            F seen(_mm512_i32gather_ps(marks.data(),k,4));
#endif
            return !any((absF(dot(d,d)-1)>1.e-5f)|(pixel>pitch)|(z<.92f)|(z>1.006f)|(x<0)|(x>float(cols)-.0001f)|(y<0)|(y>float(rows)-.0001f)|(seen>0));
        }
    } sight;
    static bool gated(){
        static const bool on=[](){
            const char *p="1";
            return p&&*p=='1'&&!p[1];
        }();
        return on;
    }
    void survey(const Camera& c,D ex,D ey,D n,float height,float radial,int seed){
        auto& gate=sight;
        gate.marks.clear();
        if(!gated()||sectorsAt.empty()||c.tanHalf>.054f||c.tanHalf<.003f||
           c.w<320||c.w>4096||c.h<240||c.h>2304||radial<18.f||radial>36.f)return;
        D f(c.forward),r(c.right),up(c.up);
        double det=f.dp(r.cp(up));
        if(!(std::abs(std::abs(det)-1.)<.0001&&
             std::abs(f.dp(f)-1.)<.0001&&std::abs(r.dp(r)-1.)<.0001&&std::abs(up.dp(up)-1.)<.0001&&
             std::abs(f.dp(r))<.0001&&std::abs(f.dp(up))<.0001&&std::abs(r.dp(up))<.0001&&
             std::isfinite(c.tanHalf)&&std::isfinite(radial)&&std::isfinite(height)))return;
        double scaleX=double(c.tanHalf)*c.w/c.h,scaleY=c.tanHalf;
        gate.f=c.forward;gate.right=c.right;gate.up=c.up;
        gate.tx=float(gate.cols*.5/scaleX);
        gate.ty=float(gate.rows*.5/scaleY);
        gate.pitch=2.1f*c.tanHalf/c.h;
        D d0=r.cp(up)*(1./det);
        D u0=up.cp(f)*((scaleX+.00001)/det);
        D v0=f.cp(r)*((scaleY+.00001)/det);
        double mu=d0.dp(n);
        double cosine=std::abs(mu)-std::abs(u0.dp(n))-std::abs(v0.dp(n));
        if(cosine<.067)return;
        float z=std::copysign(layer,std::abs(height)>layer?height:float(mu))-height;
        if(mu*z<=0)return;
        double low=1e8,high=-1e8,south=1e8,north=-1e8;
        for(int i=0;i<4;i++){
            D d=d0+u0*(i&1?1.:-1.)+v0*(i&2?1.:-1.);
            D at=d*(z/d.dp(n));
            double a=at.dp(ex),b=at.dp(ey);
            low=std::min(low,a);high=std::max(high,a);
            south=std::min(south,b);north=std::max(north,b);
        }
        double tmax=std::min(.00371,1.016*std::abs(z)/cosine);
        if(tmax<.74*stride)return;
        // The entire traversal lies within .514 / mu cells of the
        // shell intercept. Extra cells cover polar curvature and phase.
        double halo=2.+.532/cosine;
        int x1=int(std::floor(fx+low/stride-halo));
        int x2=int(std::ceil (fx+high/stride+halo));
        double ymin=(south/stride-halo)/aspect;
        double ymax=(north/stride+halo)/aspect;
        if(x1<=-half||x2>=half||double(x2-x1+1)*(ymax-ymin+3)>24000)return;
        auto& bounds=gate.marks;
        bounds.assign(gate.cols*gate.rows,0.f);
        double pixel=tmax*gate.pitch/stride;
        for(int i=x1;i<=x2;i++){
            int q=sectorsAt[i+half];
            uint32_t lift=uint32_t(q);
            float extra;
            if(fractionAt.empty()){
                lift=uint32_t(primary)+uint32_t(i)*uint32_t(advance)+uint32_t(q>>16);
                extra=float(q&65535)*(1.f/65536.f);
            }else extra=fractionAt[i+half];
            int y1=int(std::floor(ymin+extra));
            int y2=int(std::ceil(ymax+extra));
            for(int j=y1;j<=y2;j++){
                uint32_t row=uint32_t(i+x0+seed),column=(uint32_t(j)+lift)&(sectors-1);
                uint32_t id=row*501125321u+column*1136930381u;
                id=(id^(id>>16))*0x7feb352du;
                id=(id^(id>>15))*0x846ca68bu;
                id^=id>>16;
                auto digit=[&](int bit){return float((id>>bit)&255)*(1.f/255.f);};
                float shade=digit(24);
                if(shade<.147f)continue;
                float size=.047f+.158f*shade*shade;
                float bx=size+.013f,by=size/aspect+.013f;
                double x=(double(i)+bx+(1-2*bx)*digit(0)-fx)*stride;
                double y=(double(j)+by+(1-2*by)*digit(8)-extra)*aspect*stride;
                double angle=y/radial;
                D point=ex*(x-(radial+x)*(.5*angle*angle))
                       +ey*((radial+x)*angle)
                       +n*(z+(digit(16)-.5f)*.601f*stride);
                // The projected cell spans the full detector shoulder.
                // Include changes of polar basis, rounding of the cell
                // offset and the two different longitudinal traversals.
                double pad=(size+.021+.72*pixel)*stride;
                double forward=point.dp(f);
                if(forward<=-pad)continue;
                if(forward<=1.05*pad){bounds.clear();return;}
                auto spread=[&](double value,int m,float weight,int& a,int& b){
                    double x=value/forward;
                    double radius=(1.001+std::abs(x))*pad/(forward-pad);
                    a=std::max(0,int(std::floor(m*.5+(x-radius)*weight-.0006)));
                    b=std::min(m-1,int(std::floor(m*.5+(x+radius)*weight+.0006)));
                };
                int a,b,y0,y3;
                spread(point.dp(r),gate.cols,gate.tx,a,b);
                spread(point.dp(up),gate.rows,gate.ty,y0,y3);
                if(a>b||y0>y3)continue;
                for(int v=y0;v<=y3;v++)std::fill_n(bounds.data()+v*gate.cols+a,b-a+1,1.f);
            }
        }
        if(std::count(bounds.begin(),bounds.end(),1.f)>int(bounds.size()*.81))bounds.clear();
    }
    inline F orbit(F slot,I& meridian)const{
        if(!sectorsAt.empty()){
            // Inactive SIMD lanes can lie outside the chart. The
            // power-of-two mask addresses valid storage even for these.
            I ix=_mm512_and_si512(addi(toI(slot),ivec(half)),ivec(2*half-1));
            if(fractionAt.empty()){
#if defined(__AVX512F__)
                I phase=_mm512_i32gather_epi32(ix,sectorsAt.data(),4);
#else
                I phase=_mm512_i32gather_epi32(sectorsAt.data(),ix,4);
#endif
                meridian=addi(addi(ivec(primary),muli(toI(slot),advance)),_mm512_srai_epi32(phase,16));
                return toF(_mm512_and_si512(phase,ivec(65535)))*(1.f/65536.f);
            }
#if defined(__AVX512F__)
            meridian=_mm512_i32gather_epi32(ix,sectorsAt.data(),4);
            return F(_mm512_i32gather_ps(ix,fractionAt.data(),4));
#else
            meridian=_mm512_i32gather_epi32(sectorsAt.data(),ix,4);
            return F(_mm512_i32gather_ps(fractionAt.data(),ix,4));
#endif
        }
        meridian=ivec(y0);
        F offset=slot+(.5f-fx);
        F u=offset*(float(stride/25.)/aspect);
        // n(a) = n0 * (1 + da/a0)^(-3/2). At <8 km from the
        // camera this series is more accurate than a float subtraction.
        F drift=offset*shear*(1.5f-u*(1.875f-2.1875f*u));
        return drift+rand(addi(toI(slot),ivec(x0+19813)));
    }
    inline F draw(V& color,V d,V n,V ex,V ey,F eyeHeight,F r0,F depth,F pixel,
                  F exposure,F secondaryExposure,F density,V light,V glint,int seed,F available)const{
        if(resolvedIce())
            return trace<true>(color,d,n,ex,ey,eyeHeight,r0,depth,pixel,exposure,secondaryExposure,
                               density,light,glint,seed,available);
        return trace<false>(color,d,n,ex,ey,eyeHeight,r0,depth,pixel,exposure,secondaryExposure,
                            density,light,glint,seed,available);
    }
    template<bool solids>
    inline F trace(V& color,V d,V n,V ex,V ey,F eyeHeight,F r0,F depth,F pixel,
                  F exposure,F secondaryExposure,F density,V light,V glint,int seed,F available)const{
        F vz=dot(d,n),mu=absF(vz);
        // The two surfaces stay fixed in the world. Once inside, trace
        // the exiting face instead of swapping the entire layer at h=0.
        auto outside=absF(eyeHeight)>layer;
        F z=sel(outside,signCopy(layer,eyeHeight),signCopy(layer,vz));
        F t=(z-eyeHeight)/signCopy(hi(.000001f,mu),vz);
        F cone=hi(.00002f,t*pixel*float(1./stride));
        F blend=sel(outside|(eyeHeight*vz>0),1,smooth(layer,layer-.000010f,absF(eyeHeight)));
        F fade=smooth(.073f,.179f,mu)*smooth(.481f,.118f,cone)*smooth(.0037f,.0009f,t)
              *smooth(float(.74*stride),float(2.42*stride),t)*blend;
        auto active=(t>0)&(t<depth+float(2.*stride))&(fade>.00001f)&(density>.004f);
        if(!any(active))return 0;
        if(!sight.marks.empty()&&sight.blank(d,pixel))return 0;
        F dx=dot(d,ex),dy=dot(d,ey);
        F a=t*dx,b=t*dy;
        F radius=sqrtF(sq(r0+a)+sq(b));
        F dr=a+sq(b)/hi(1.f,radius+r0+a);
        F p=b/hi(1.f,r0+a),angle=p*(1-sq(p)*(1.f/3));
        F x=dr*float(1./stride)+fx,y=angle*float(sectors/twoPi)+fy;
        F ax=(r0+a)/radius,ay=b/radius;
        F vx=ax*dx+ay*dy,vy=ax*dy-ay*dx;
        V dir(vx,vy,vz);
        F sx=signCopy(1,vx),sy=signCopy(1,vy);
        F u=x*sx,v=y*sy;
        F du=hi(.000001f,absF(vx)),dv=hi(.000001f,absF(vy)/aspect);
        F ix=1/du,iy=1/dv;
        F span=.514f/hi(.073f,mu);
        F start=-span;
        F i=floorF(u+du*start);
        auto slot=[&](F cell,F sign){return sign*(cell+.5f)-.5f;};
        I meridian;
        F jShift=v+sy*orbit(slot(i,sx),meridian);
        F j=floorF(jShift+dv*start);
        F opacity=0,grade=0,porosity=0;
        const F column=fade*sat(density*1.36f)*.944f*available;
        // A cell whose widest possible fragment spans only a few
        // samples belongs to the diffuse column. Retain its transmission
        // after interval integration until the clasts resolve.
        F cover=mix(column,F(1),smooth(.15f,.069f,cone));
        F transfer=column/hi(.000001f,cover);
        V normal(0);
        #pragma GCC unroll 1
        for(int steps=0;steps<22;steps++){
            auto live=active&(start<span)&(opacity<.99999f);
            if(!any(live))break;
            I globalX=addi(toI(slot(i,sx)),ivec(x0+seed));
            I globalY=_mm512_and_si512(addi(toI(slot(j,sy)),meridian),ivec(sectors-1));
            I id=hash(addi(muli(globalX,501125321),muli(globalY,1136930381)));
            auto digit=[&](int bit){return toF(_mm512_and_si512(shr(id,bit),ivec(255)))*(1.f/255.f);};
            F shade=digit(24);
            F radius=.047f+.158f*sq(shade);
            F border=radius+.013f;
            F borderY=radius/aspect+.013f;
            F px=i+border+(1-2*border)*digit(0),py=j+borderY+(1-2*borderY)*digit(8);
            // Jitter is defined in positive world coordinates even when
            // the ray traverses the lattice in the negative direction.
            px=sel(sx>0,px,2*i+1-px);py=sel(sy>0,py,2*j+1-py);
            V center((px-u)*sx,(py-jShift)*sy*aspect,(digit(16)-.5f)*.601f);
            // The triaxial metric has eigenvalues >= 1. Its angular
            // coverage cannot exceed this inflated spherical support.
            V offset=center-dir*dot(center,dir);
            auto survives=live&(dot(offset,offset)<sq(radius+(solids?.667f:.561f)*cone+.00043f));
            F fill=0;
            if(any(survives)){
                fill=smooth(.148f,.34f,shade)*smooth(.264f,.739f,digit(6)+.163f*density);
                if constexpr(solids){
                    // The broad column is an expected cross-section. Once
                    // the orbiting fragments resolve, concentrate their area
                    // on individual solids with a stable rank per fragment.
                    F u=toF(hash(xori(id,ivec(0x54f903b7))))*0x1p-32f+.5f;
                    F a=fill*transfer;
                    F ratio=cone/radius;
                    F fraction=smooth(.425f,.104f,ratio);
                    a=a+.081f*a*(1-a)*smooth(.429f,.225f,ratio);
                    F slope=2.35f+6.75f*smooth(.225f,.059f,ratio);
                    auto share=[&](F x){return ease(sat(.5f+x*slope));};
                    fill=mix(a,sat(share(a-u)-share(-a-u)+share(a+u-2)),fraction);
                }
            }
            if(any(survives&(fill>0))){
                // Slightly triaxial ballistic grains, with the minor axis
                // varying independently of the size and scatter albedo.
                Rotation pose{};
                V toward=dir,target=center;
                if constexpr(solids){
                    pose=orient(id);
                    toward=pose.turn(dir,-pose.sine);
                    target=pose.turn(center,-pose.sine);
                }
                V metric(1+.593f*digit(3),1+.416f*digit(12),1+.479f*digit(21));
                if constexpr(solids){
                    V fresh(1+.309f*digit(3),1+.128f*digit(12),1+.163f*digit(21));
                    metric=mix(metric,fresh,smooth(.448f,.179f,cone/radius));
                }
                V gradient=metric*toward;
                F inv=1/dot(toward,gradient);
                F travel=dot(target,gradient)*inv;
                V q=toward*travel-target;
                F d2=dot(q,q*metric);
                F coverage=sat(.5f+(sq(radius)-d2-.191f*sq(cone))/(2.2f*radius*cone));
                coverage=coverage*sat(radius*2.15f/cone)*fill;
                F extent=sqrtF((sq(radius)-d2)*inv);
                F hit=travel-extent;
                coverage=mask(coverage,live&(t+hit*float(stride)<depth));
                V face=metric*(q-toward*extent);
                F speck=0,material=digit(14);
                if(solids&&any((fill>0)&survives&(cone<radius*.484f)&
                               (d2<sq(radius+.79f*cone+.00044f)))){
                    F ratio=cone/radius;
                    F detail=smooth(.484f,.261f,ratio);
                    // The cleavage normals and pore field have the same material
                    // identity as the orbiting cell. The slabs can only remove
                    // material, preserving the culling and neighbour supports.
                    struct Cap {V axis;F denom,first,last;};
                    auto cleavage=[&](I code){
                        auto random=[&](int bit){return toF(_mm512_and_si512(shr(code,bit),ivec(255)))*(1.f/255.f);};
                        V axis=norm(V(random(0),random(8),random(16))-V(.5f));
                        F slope=dot(axis,toward),denom=hi(.00001f,absF(slope));
                        F a=(.418f+.393f*random(24))*radius;
                        F b=(.859f-.327f*random(4))*radius;
                        return Cap{-axis*signCopy(1.f,slope),denom,sel(slope>0,a,b),sel(slope>0,b,a)};
                    };
                    const Cap pa=cleavage(hash(xori(id,ivec(0x4825f2e3))));
                    const Cap pb=cleavage(hash(xori(id,ivec(0x565c418d))));
                    const Cap pc=cleavage(hash(xori(id,ivec(0x6c438acf))));
                    V pointSum(0),mean(0);
                    V bore(0);
                    F crater=0;
                    {
                        I code=hash(xori(id,ivec(0x235f793c)));
                        auto raw=[&](int bit){return toF(_mm512_and_si512(shr(code,bit),ivec(255)))*(1.f/255.f);};
                        bore=norm(V(raw(0),raw(8),raw(16))-V(.5f))*((.706f+.197f*digit(16))*radius);
                        crater=smooth(.19f,.072f,ratio)*smooth(.31f,.55f,raw(24))*(.245f+.293f*digit(10))*radius;
                    }
                    F openness=0;
                    auto pencil=[&](V at,F closest,F cone){
                        F dist=dot(at,at*metric);
                        F span=sqrtF((sq(radius)-dist)*inv);
                        F score=sat(.5f+(sq(radius)-dist-.191f*sq(cone))/(2.2f*radius*cone));
                        V normal0=metric*(at-toward*span);
                        F offset=-span,far=span,overlap=radius;
                        auto slab=[&](const Cap& cap){
                            F proj=dot(at,cap.axis);
                            F first=(proj-cap.first)/cap.denom;
                            F last=(proj+cap.last)/cap.denom;
                            overlap=lo(overlap,lo(far-first,last-offset)*cap.denom);
                            F cosine=hi(.00001f,-dot(normal0,toward));
                            F scale=hi(.000001f*cone,cone*len(cap.axis*cosine-normal0*cap.denom));
                            F cross=(first-offset)*cap.denom*cosine;
                            normal0=mix(normal0,cap.axis*radius,ease(sat(.5f+cross/scale)));
                            offset=hi(offset,first);
                            far=lo(far,last);
                        };
                        slab(pa);slab(pb);
                        slab(pc);
                        if(any(crater>0)){
                            // A round breakout removes a volume from the
                            // solid. Its open wall faces the lost material.
                            V towardPit=bore-at;
                            F axial=dot(towardPit,toward);
                            V side=towardPit-toward*axial;
                            F chord=sqrtF(sq(crater)-dot(side,side));
                            F wall=axial+chord;
                            F rim=lo(crater-len(side),chord-absF(offset-axial));
                            F cut=ease(sat(.5f+rim/hi(.00001f,cone)));
                            cut=mask(cut,crater>0);
                            normal0=mix(normal0,(side-toward*chord)*(radius/hi(.0001f,crater)),cut);
                            overlap=mix(overlap,lo(overlap,far-wall),cut);
                            offset=mix(offset,wall,cut);
                        }
                        offset=lo(offset,span);
                        score=score*ease(sat(.5f+overlap/cone));
                        score=mask(score,live&(t+(closest+offset)*float(stride)<depth));
                        pointSum=pointSum+(at+toward*offset)*score;
                        mean=mean+normal0*score;
                        openness=openness+score;
                    };
                    {
                        F invZ=1/(1+absF(toward.z)),sign=signCopy(1,toward.z);
                        F uv=-toward.x*toward.y*invZ;
                        V xAxis(1-sq(toward.x)*invZ,uv,-sign*toward.x);
                        V yAxis(uv,1-sq(toward.y)*invZ,-sign*toward.y);
                        constexpr int count=4;
                        #pragma GCC unroll 1
                        for(int k=0;k<count;k++){
                            V step=(xAxis*(k&1?.25f:-.25f)+yAxis*(k&2?.25f:-.25f))*cone;
                            F delta=-dot(step,gradient)*inv;
                            pencil(q+step+toward*delta,travel+delta,cone*.5f);
                        }
                    }
                    // Integrate the projected material over the visible cap
                    // before forming a normal or consulting the surface field.
                    F area=openness*.25f;
                    coverage=mix(coverage,area*fill,detail);
                    V point=pointSum*(1/hi(.000001f,radius*openness));
                    V facet=mean*(1/sqrtF(hi(.0000001f,dot(mean,mean))));
                    F width=ratio*(.5f+.5f/hi(.26f,-dot(toward,facet)));
                    if(any((coverage>0)&(detail>0))){
                        auto bed=particulate::fracture(point,facet,width,digit(12));
                        material=sat(material+detail*(.238f*bed.facet+.172f*bed.vein+.081f*bed.grit-.32f*bed.cavity));
                        face=mix(face,bed.n*radius,detail);
                        speck=detail*(.235f*bed.facet+.221f*bed.vein+.15f*bed.grit-.439f*bed.cavity);
                    }
                }
                if constexpr(solids)face=pose.turn(face,pose.sine);
                F weight=(1-opacity)*coverage;
                normal=normal+face*weight;
                grade=grade+weight*material;
                porosity=porosity+weight*speck;
                opacity=opacity+weight;
            }
            F tx=(i+1-u)*ix,ty=(j+1-jShift)*iy;
            auto radial=tx<ty;
            start=lo(tx,ty);
            if(any(live&radial)){
                i=sel(radial,i+1,i);
                jShift=sel(radial,v+sy*orbit(slot(i,sx),meridian),jShift);
                j=sel(radial,floorF(jShift+dv*start),j+1);
            }else j=j+1;
        }
        if(!any(opacity>.00001f))return 0;
        F invMagnitude=1/sqrtF(hi(.0000001f,dot(normal,normal)));
        V normed=normal*invMagnitude;
        V world=(ex*ax+ey*ay)*normed.x+(ey*ax-ex*ay)*normed.y+n*normed.z;
        F exposureA=sat(dot(world,light))*(.76f*exposure)+sat(dot(world,glint))*(.112f*secondaryExposure);
        V half=light-d;
        F spec=pow16(sat(dot(world,half)/sqrtF(hi(.00001f,dot(half,half)))));
        F flavor=grade/hi(.0001f,opacity);
        V al=mix(V(.416f,.347f,.293f),V(.899f,.942f,.993f),flavor);
        V crystal=al*(.124f+exposureA)+V(.054f,.081f,.121f)+V(.273f,.239f,.211f)*(spec*exposure);
        if constexpr(solids){
            // Each visible face carries its radius. Averaging opposing
            // normals shortens the sum and broadens the ice return.
            F polish=smooth(.38f,.085f,cone*opacity*invMagnitude);
            spec=mix(3.f/19.f,spec,polish*(.12f+.40f*flavor));
            F returnLight=sat(-dot(world,ex));
            F grazing=sat(1+dot(world,d));
            F shine=exposure*sat(dot(world,light));
            F rim=.15f*exposure*sq(grazing)*sat(.18f+dot(d,light))*flavor;
            F companion=.112f*secondaryExposure*sat(dot(world,glint));
            V matrix=mix(V(.192f,.138f,.105f),V(.914f,.967f,1.016f),flavor);
            F cool=.23f+.77f*sat(.5f+.5f*normed.z);
            V sky=V(.008f,.015f,.025f)+V(.075f,.058f,.038f)*(returnLight*(.34f+.66f*exposure))
                 +V(.041f,.053f,.066f)*(cool*exposure);
            V visible=V(1,.961f,.902f)*(.773f*shine+.152f*shine/(.6f+sat(dot(world,light))+1-grazing)+rim)
                     +V(.987f,.688f,.43f)*companion;
            V e=(matrix*(sky+visible)+V(.217f,.205f,.192f)*(shine*spec))*
                hi(.19f,.882f+1.21f*porosity/hi(.0001f,opacity));
            crystal=V(sqrtF(e.x),sqrtF(e.y),sqrtF(e.z));
        }
        if constexpr(solids)opacity=opacity*cover;
        F weight=solids?opacity:fade*opacity*sat(density*1.36f)*.944f;
        color=mix(color,crystal,weight);
        return weight;
    }
};

// A pair of narrow, populated bands straddle the swept pilot corridor.
// Each moonlet clears two trailing lanes, with material compressed at
// their edges. The inner lane drifts prograde and the outer one lags.
struct Moonlet {
    D center;
    float along,across,height,radius,coverage,tint,angle;
    inline F wake(F u,F v,F width)const{
        auto close=(absF(u-along)<8.01f*radius)&(absF(v-across)<18.94f*radius)&(width<4.02f*radius);
        if(!any(close))return 0;
        F x=(u-along)/radius,y=(v-across)/radius;
        F tail=absF(y);
        F reach=smooth(18.9f,2.1f,tail)*smooth(4.f,.2f,width/radius)*smooth(7.98f,5.67f,absF(x));
        if(!any((reach>0)&(absF(x)<8)))return 0;
        F offset=x+signCopy(2.42f+.082f*tail,y);
        F scale=1/(.92f+width/radius+.026f*tail);
        F trough=bell(offset*scale);
        F edge=bell((absF(offset)-1.44f)*(1.56f*scale));
        F entry=smooth(.62f,3.8f,tail);
        return (edge*.718f-.91f*trough)*reach*entry*coverage;
    }
};
// put-rings.py: where the picture meets the ring plane, and how many times it is enlarged against 1x at 1080 rows. zoom 1 = the old path.
struct RingAim {
    double zoom=1.,radius=0.,turn=0.,far=0.,sine=1.,x=0.,y=0.;
    static double gain(const Camera& c){
        static const bool on=screen::by("rings");
        return on?std::max(1.,screen::pixels(c,1.,1.)*(2.*.55/1080.)):1.;
    }
    void find(const Camera& c,D ex,D ey,D n,double r,double h){
        const double z=gain(c);
        if(!(z>1.))return;
        double best=1e300;
        for(int i=0;i<81;i++){
            const double u=(i%9-4)*.25,v=(i/9-4)*.25;
            const D d=(D(c.forward)+D(c.right)*(u*c.tanHalf*c.w/c.h)+D(c.up)*(v*c.tanHalf)).unit();
            const double s=d.dp(n),t=std::abs(s)>1.e-12?-h/s:-1.;
            if(!(t>0.)||u*u+v*v>=best)continue;
            const double a=r+d.dp(ex)*t,b=d.dp(ey)*t,q=std::sqrt(a*a+b*b);
            if(q<innerRadius||q>outerRadius)continue;
            best=u*u+v*v;zoom=z;radius=q;turn=std::atan2(b,a);far=t;sine=std::abs(s);x=a-r;y=b;
        }
    }
};
struct Shepherds {
    Moonlet sample[10];
    int count=0;
    void init(D ex,D ey,D n,double radius,double altitude,double time,const RingAim& aim){
        const bool zoomed=aim.zoom>1.;
        // The eye that would see the same picture without zoom.
        const double nearRadius=zoomed?aim.radius:radius,nearHeight=zoomed?aim.far/aim.zoom:altitude;
        if(std::abs(nearRadius-25.)>.0054||std::abs(nearHeight)>.0078)return;
        D basis=n.cp(D(0,1,0)).unit();
        double bearing=std::atan2(ex.dp(n.cp(basis)),ex.dp(basis));
        auto h=[](uint32_t x){
            x^=x>>16; x*=0x7feb352du; x^=x>>15;
            x*=0x846ca68bu;return x^(x>>16);
        };
        auto ease=[](double t){
            t=std::clamp(t,0.,1.);return t*t*(3.-2.*t);
        };
        double fade=ease((.0054-std::abs(nearRadius-25.))/.0038)*ease((.0078-std::abs(nearHeight))/.0054);
        for(int side=0;side<2;side++){
            double a=side?25.000289:24.999786;
            double travel=omega(a)*time;
            int sectors=side?93421:162877;
            double step=twoPi/sectors;
            double near=std::remainder(zoomed?bearing+aim.turn-travel:bearing-travel,twoPi)/step;
            int j0=int(std::floor(near));
            for(int j=j0-2;j<=j0+2;++j){
                uint32_t seed=h(uint32_t((j+sectors)%sectors)+unsigned(side)*183073u);
                auto rand=[&](){seed=h(seed+72187u);return double(seed>>8)/16777216.;};
                double phi=rand()*twoPi;
                double epicycle=.000028*std::cos(phi+travel);
                double delta=(j+.21+.58*rand()-near)*step-.000056*std::sin(phi+travel)/a;
                double z=.000037*std::sin(phi+travel+rand()*1.34);
                double dx=(a+epicycle)*std::cos(zoomed?delta+aim.turn:delta)-radius,dy=(a+epicycle)*std::sin(zoomed?delta+aim.turn:delta);
                double visible=ease((2.12-std::abs(delta)/step)/.82)*fade;
                double size=11.+34.*rand();
                auto& q=sample[count++];
                q={ex*dx+ey*dy+n*(z-altitude),float(dx),float(dy),float(z),
                   float(size*1.e-6),float(visible),float(rand()),float(std::remainder(twoPi*rand()+time*.017,twoPi))};
            }
        }
    }
};

// Keep each overlapping segment separate. A bright ring behind an opaque
// fragment stays hidden when several fractional edges pass in front.
// The per-ray sort is independent of the order in which the belt is binned.
struct Particles {
    struct Layer {F t,a; V color;};
    static constexpr int limitCount=16;
    Layer layer[limitCount];
    F d0,opaque,far;
    int count;
    inline void clear(F distance){
        d0=opaque=far=distance;count=0;
    }
    inline F limit()const{return opaque;}
    inline void insert(F t,F a,V rgb){
        d0=sel(a>0,lo(d0,t),d0);
        opaque=sel(a>.99999f,t,opaque);
        Layer next{sel(a>0,t,far),a,mask(rgb,a>0)};
        for(int i=0;i<count;++i){
            auto& prev=layer[i];
            auto first=next.t<prev.t;
            Layer hold=prev;
            prev.t=lo(next.t,prev.t);
            prev.a=sel(first,next.a,prev.a);
            prev.color=sel(first,next.color,prev.color);
            next.t=hi(next.t,hold.t);
            next.a=sel(first,hold.a,next.a);
            next.color=sel(first,hold.color,next.color);
            next.a=mask(next.a,prev.a<.99999f);
            if(!any(next.a>0))return;
        }
        if(count<limitCount)layer[count++]=next;
    }
    static int coverageMode(){
        static const int mode=[](){
            const char* text=std::getenv("PERI_RING_COVER");
            return text?std::clamp(std::atoi(text),0,2):0;
        }();
        return mode;
    }
    // A solid contact has no contribution from a still brighter layer
    // behind it. Select the endpoint exactly to avoid cancellation in
    // a+(b-a)*t at t=1, especially against a finite stellar surface.
    inline static V over(V background,V source,F alpha){
        V blended=mix(background,source,alpha);
        return coverageMode()?sel(alpha<1,blended,source):blended;
    }
    bool sealed()const{
        if(!count)return false;
        auto open=layer[0].a<1;
        for(int i=1;i<count&&any(open);++i)open=open&(layer[i].a<1);
        return !any(open);
    }
    void truncate(F cap){
        d0=lo(d0,cap);
        opaque=lo(opaque,cap);
        far=cap;
        for(int i=0;i<count;++i)layer[i].t=lo(layer[i].t,cap);
    }
    inline V composite(V behind)const{
        for(int i=count;i-->0;)behind=over(behind,layer[i].color,layer[i].a);
        return behind;
    }
};

// The same optical table used for grazing rays and unresolved grains.
// Signed locations are co-orbital metres. Each independently advected
// endpoint has its own shear, including just before a periodic remap.
inline F deposit(const braid::OpticalDepth& measure,F X,F Y){
    constexpr int n=braid::OpticalDepth::side;
    F x=X*float(n/braid::lx)+F(n*.5f);
    F y=(Y+X*measure.tilt)*float(n/braid::ly)+F(n*.5f);
    F i=floorF(x),j=floorF(y),u=x-i,v=y-j;
    auto wrap=[](I q){return _mm512_and_si512(q,ivec(n-1));};
    I l=wrap(toI(i)),r=wrap(addi(toI(i),ivec(1)));
    I a=muli(wrap(toI(j)),n),b=muli(wrap(addi(toI(j),ivec(1))),n);
    auto at=[&](I ix,I iy){
#if defined(__AVX512F__)
        return F(_mm512_i32gather_ps(addi(ix,iy),measure.field,4));
#else
        return F(_mm512_i32gather_ps(measure.field,addi(ix,iy),4));
#endif
    };
    return mix(mix(at(l,a),at(r,a),u),mix(at(l,b),at(r,b),u),v);
}
// Compose two unit-determinant shears in the shearing sheet. They break
// the visible 449 x 599 m tile repetition without changing column area.
// The inverse used for the deposit is analytic. Angular harmonics have
// integer winding numbers, so bearings on either side of pi agree.
struct Streamlines {
    float k1=0,k2=0;
    float phase1=0,phase2=0;
    void init(double bearing,double radius){
        double a=std::round(radius*(180127./25.e6)),b=std::round(radius*(469331./25.e6));
        k1=float(a/radius);k2=float(b/radius);
        phase1=float(std::remainder(bearing*a,twoPi));
        phase2=float(std::remainder(bearing*b,twoPi));
    }
    static float wave(float angle){
        float t=angle*.15915494309f+.5f;
        float x=t-std::floor(t)-.5f;
        float s=x*(8-16*std::abs(x));
        return s*(.775f+.225f*std::abs(s));
    }
    float dx(float y)const{return 10*wave(y*k1+phase1)+3.5f*wave(y*k2+phase2);}
    float dy(float x)const{return 13*wave(x*(1.f/216)+.83f)+8*wave(x*(1.f/113));}
    void inverse(F& x,F& y)const{
        x=x-(10*sine(y*k1+phase1)+3.5f*sine(y*k2+phase2));
        y=y-(13*sine(x*(1.f/216)+.83f)+8*sine(x*(1.f/113)));
    }
};
// Reuse a collisional shearing-sheet solution in a family of neighbouring
// orbital frames. Their origins advance at the local Kepler rates. Each
// track has an integer number of longitudinal solver boxes, keeping the
// angular seam closed. In transition zones the two weights sum to one.
// This is statistical continuation of a local simulation, not an N-body
// integration of every metre of the entire ring.
struct Track {
    Streamlines warp;
    double x,y,circumradius;
    float low,high;
    // The local collision calculation runs 40 times faster than the
    // orbital frame. Reusing its sliding boundaries over kilometres
    // lends a co-orbiting observer the accumulated shear of every copy.
    // Keep every visible site within half a solver box of a real
    // guiding centre. Irregular spacing avoids periodic seam lines.
    static constexpr double stride=307.;
    static constexpr float overlap=18.4f;
    static constexpr int reach=15;
    static int index(double r){return int(std::round((r-25.)*(1.e6/stride)));}
    static double center(int j){
        if(!j)return 0;
        uint32_t v=uint32_t(j)*0x97e388efu;
        v=(v^(v>>17))*0x589965cdu;v^=v>>12;
        return j*stride+104.*(double(v)/4294967296.-.5);
    }
    bool init(int j,double r,double bearing,double t){
        double middle=center(j);
        x=(r-25.)*1.e6-middle;
        low=float(.5*(center(j-1)-middle));high=float(.5*(center(j+1)-middle));
        if(x<low-overlap-3700||x>high+overlap+3700)return false;
        double guide=25.+middle*1.e-6;
        double phase=bearing-omega(guide)*t;
        circumradius=std::round(guide*1.e6*twoPi/braid::ly)*(braid::ly/twoPi);
        // Independent, permanent longitude offsets keep the same
        // physical snapshot from lining up in adjacent charts at t=0.
        uint32_t seed=uint32_t(j)*0x6a09e667u;
        seed=(seed^(seed>>13))*0x9e3779b9u;
        phase+=(double(seed)/4294967296.)*(braid::ly/circumradius);
        y=braid::wrap(phase*circumradius,braid::ly);
        warp.init(phase,circumradius);
        return true;
    }
    float weight(double local)const{
        float u=std::clamp(.5f+float(std::min(local-low,high-local))*(.5f/overlap),0.f,1.f);
        return u*u*(3-2*u);
    }
    F density(const braid::Segment& field,F dr,F across,F radial)const{
        F X=dr*1.e6f+float(x);
        F area=ease(sat(.5f+lo(X-low,high-X)*(.5f/overlap)));
        if(!any(area>0))return 0;
        F Y=across*(float(circumradius)/hi(1.f,radial));
        warp.inverse(X,Y);
        Y=Y+float(y);
        F a=deposit(*field.left,X,Y),b=deposit(*field.right,X,Y);
        return mix(a,b,float(field.ratio))*area;
    }
};
// Orthographic light-space cells around the observer. The equatorial
// shadow can be many metres away from the visible surface of a nearby
// chip. Retain the actual blocker positions for that finite volume.
struct LocalShadow {
    static constexpr int side=16;
    static constexpr float step=6,range=side*step*.5f;
    struct Caster {Vec center;float u,v,depth,radius,alpha;};
    struct Link {int id,next;};
    D sun,x,y;
    bool active=false;
    float angle=0;
    int head[side*side];
    std::vector<Caster> bodies;
    std::vector<Link> links;
    static int cell(double u){return int(std::floor(u/step))+side/2;}
    void setup(bool close,D star,float cone){
        active=close;
        if(!active)return;
        sun=star.unit();angle=cone;
        x=sun.cp(std::abs(sun.z)<.83?D(0,0,1):D(0,1,0)).unit();y=sun.cp(x);
        std::fill_n(head,side*side,-1);
        bodies.clear();links.clear();
    }
    void add(D center,double r,float alpha){
        if(!active||alpha<=.0001f)return;
        center=center*1.e6;
        double depth=center.dp(sun),radius=.692e6*r;
        if(depth<=-range)return;
        double reach=radius+6+angle*(std::max(0.,depth)+range);
        double u=center.dp(x),v=center.dp(y);
        if(std::abs(u)>range+reach||std::abs(v)>range+reach)return;
        const int id=int(bodies.size());
        bodies.push_back({center.f(),float(u),float(v),float(depth),float(radius),alpha});
        int i0=std::max(0,cell(u-reach)),i1=std::min(side-1,cell(u+reach));
        int j0=std::max(0,cell(v-reach)),j1=std::min(side-1,cell(v+reach));
        for(int j=j0;j<=j1;++j)for(int i=i0;i<=i1;++i){
            int& first=head[j*side+i];
            links.push_back({id,first});first=int(links.size())-1;
        }
    }
    template<class Shield> void cast(D p,float size,Shield& s)const{
        if(!active||p.dp(p)>=range*range)return;
        float u=float(p.dp(x)),v=float(p.dp(y)),depth=float(p.dp(sun));
        int i=std::clamp(cell(u),0,side-1),j=std::clamp(cell(v),0,side-1);
        int start=head[j*side+i];
        if(start<0)return;
        auto area=[&](float distance,float radius,float penumbra){
            float a=std::clamp((size+radius+penumbra-distance)/
                                (2*(std::min(size,radius)+penumbra)),0.f,1.f);
            return a*a*(3-2*a)*std::min(1.f,(radius*radius)/(size*size));
        };
        float near=std::clamp((range-float(p.length()))*(1.f/16),0.f,1.f);
        float weight=near*near*(3-2*near);
        float best=0;
        if(s.radius>0){
            D d(s.to);
            best=area(float((d-sun*sun.dp(d)).length()),.887f*s.radius,0);
        }
        // Keep the dominant silhouette for exact contact projection.
        // Weaker overlaps attenuate the remaining beam statistically.
        for(int k=start;k>=0;k=links[k].next){
            const auto& a=bodies[links[k].id];
            float along=a.depth-depth;
            if(along<=0)continue;
            float dx=a.u-u,dy=a.v-v,pen=angle*along;
            float limit=a.radius+size+pen;
            if(dx*dx+dy*dy>=limit*limit)continue;
            float keep=weight*a.alpha*std::min(1.f,a.radius*a.radius/std::max(.00001f,pen*pen));
            float score=area(std::sqrt(dx*dx+dy*dy),a.radius,pen)*keep;
            if(score>best){
                s.transmit*=1-.88f*best;
                s.to=(D(a.center)-p).f();
                s.radius=a.radius*(1.f/.887f)*std::sqrt(keep);best=score;
            }else s.transmit*=1-.88f*score;
        }
    }
};
struct Column {F entry,exit,nd,slope;};
// Match flight's double-precision pole. Casting the axis to float
// before projecting the eye offsets the crossing by up to 13 cm.
inline D pole(){return D(-.28,.94,.20).unit();}
struct Ring {
    D axis,origin,ex,ey;
    double height,radial,time;
    ephemeris::Light stellar;
    Track tracks[2*Track::reach+1];
    int trackCount=0;
    V p,N,rad,tan;
    Wake wake;
    Shepherds shepherds;
    RingAim aim;
    GrainBand<25> large;
    GrainBand<27> fine;
    bool resolve=false;
    bool physical=false;
    float visibility=0,response=0;
    braid::Segment grains{};
#include "ring-aperture.hpp"
    // Keep material, pressure and illumination referenced to the same
    // observer, including the two partial shoulders of the ring chart.
    static void align(const Camera& c,double time,D axis,D& origin,
                      D& ex,D& ey,double& height,double& radial){
        height=origin.dp(axis);
        D flat=origin-axis*height;
        radial=flat.length();
        ex=radial<1.e-8?axis.cp(D(0,1,0)).unit():flat.unit();
        ey=axis.cp(ex);
        // ringLocal rotates the nearby eye to the rounded wire time.
        // TMS1/MOT1 restore the shutter. Undo exactly that rotation once
        // so every orbit, epicycle, shadow and guiding centre uses it.
        // With a full peer list the legacy eye and float time stay paired.
        double shift=double(c.time)-time;
        if(c.nearBody==1&&shift!=0&&radial>18.63&&radial<35.37&&std::abs(height)<.62){
            auto fade=[](double t){
                t=std::clamp(t,0.,1.);return t*t*(3.-2.*t);
            };
            double edge=std::max({0.,19.-radial,radial-35.});
            double turn=fade(1.-edge/.37)*fade((.62-std::abs(height))/.56)*omega(radial)*shift;
            ex=ex*std::cos(turn)-ey*std::sin(turn);
            ey=axis.cp(ex);
            origin=ex*radial+axis*height;
        }
    }
    static D eyeAt(const Camera& c){
        D position=local(c),ex,ey;
        double height,radial;
        align(c,c.preciseTime(),pole(),position,ex,ey,height,radial);
        return position;
    }
    // A precise packet carries a local eye turned with the legacy
    // float date. Match the physical observer once for anchored objects.
    // A moving ring always takes the original wire camera in align().
    static Camera station(const Camera& c){
        Camera eye=c;
        if(c.nearBody==1 && double(c.time)!=c.preciseTime()){
            const D p=eyeAt(c);
            eye.nearEye[0]=p.x;
            eye.nearEye[1]=p.y;
            eye.nearEye[2]=p.z;
        }
        return eye;
    }
    IN_GIANT explicit Ring(const Camera& c)
#ifdef PART_GIANT
    :axis(pole()),origin(local(c)),time(c.preciseTime()),stellar(ephemeris::at(1,time)){
        align(c,time,axis,origin,ex,ey,height,radial);
        aim.find(c,ex,ey,axis,radial,height);shepherds.init(ex,ey,axis,radial,height,time,aim);
        if(radial>8. && std::abs(height)<8.)wake.init(ex,axis,radial,time);
        resolve=std::abs(height)<.0041&&radial>18.5&&radial<35.5;
        // Sample the collision knots once for deposition and all solids.
        if(resolve&&radial>innerRadius-.009&&radial<outerRadius+.009
           &&(grains=braid::timeline.sample(time))){
            physical=true;
            float a=std::clamp(float((.0041-std::abs(height))/.0022),0.f,1.f);
            response=a*a*(3-2*a);
            D base=axis.cp(D(0,1,0)).unit();
            double angle=std::atan2(ex.dp(axis.cp(base)),ex.dp(base));
            int j=Track::index(radial);
            for(int k=j-Track::reach;k<=j+Track::reach;++k)
                if(tracks[trackCount].init(k,radial,angle,time))++trackCount;
            visibility=1;
        }
        if(resolve){
            large.init(ex,axis,radial,time,.0000116f);
            fine.init(ex,axis,radial,time,.0000134f);
            large.survey(c,ex,ey,axis,float(height),float(radial),75633);
            fine.survey(c,ex,ey,axis,float(height),float(radial),318151);
        }
        p=origin.f();N=axis.f();rad=ex.f();tan=ey.f();
        detector.init(c,radial,height,resolve);
    }
#else
    ;
#endif
    inline F coverage(V d)const{
        if(!(visibility>0))return 0;
        // A ray leaving the sheet can still intersect near grains. The
        // old midplane test discarded the entire swarm at exactly h=0.
        float h=std::abs(float(height*1.e6));
        F approach=dot(d,N)*(height<0?1.f:-1.f);
        F reach=std::max(0.f,h-7.f)/hi(.00001f,approach);
        return visibility*hi(smooth(39.f,7.f,h),smooth(842.f,306.f,reach));
    }
    inline Column path(V d,F far,Column& tail)const{
        F nd=dot(d,N),slope=dot(d,rad);
        F ny=hi(1.e-13f,absF(nd)),sig=signCopy(1,nd);
        F h=float(height)*sig;
        F loT=hi(0,(-dustHalf-h)/ny),hiT=lo(far,(dustHalf-h)/ny);
        // Intersect the actual outside of the finite annular cylinder.
        F k=hi(.0000001f,1-sq(nd));
        F b=slope*float(radial);
        F det=sq(b)-k*float(radial*radial-outerRadius*outerRadius);
        F r=sqrtF(det);
        F entry=hi(loT,(-b-r)/k);
        F exit=lo(hiT,(-b+r)/k);
        exit=sel(det>0,exit,-1);
        // The hole can remove the middle of the visible segment, or
        // remove all of it when the midplane falls in front of the giant.
        F inner=sq(b)-k*float(radial*radial-innerRadius*innerRadius);
        F inside=sqrtF(inner);
        F left=(-b-inside)/k,right=(-b+inside)/k;
        auto split=(inner>0)&(left<exit)&(right>entry);
        tail={sel(split,hi(entry,right),exit),exit,nd,slope};
        return {entry,sel(split,lo(left,exit),exit),nd,slope};
    }
    // The local optical depth along a physical (not projected) segment.
    // y0,y1 are the signed heights at the two ends of the ray. Express
    // them as fractions of the slab before subtracting near-tangent roots.
    IN_GIANT F integrate(V d,V& color,F depth,F pixel,const Column& q,F shade,V& backdrop,Particles* rocks,bool second=false)const
#ifdef PART_GIANT
    {
        F rockAlpha=rocks&&rocks->count?rocks->layer[0].a:F(0);
        auto active=(q.exit>q.entry)&((q.entry<depth)|(rockAlpha<.99999f));
        if(!any(active))return 0;
        const F nd=q.nd,mu=absF(nd),sgn=signCopy(1,nd),h=float(height)*sgn;
        const F incidence=hi(mu,1.e-11f);
        // Stop the optical path at the closest fully opaque fragment.
        // In the plane the continuation can lie kilometres behind a
        // grain less than one metre from the observer.
        const F step=rocks?lo(q.exit,rocks->limit()):q.exit;
        F y0=hi(-dustHalf,h+q.entry*incidence);
        F y1=lo(dustHalf,h+step*incidence);
        // A compact parabolic vertical mass distribution. Factor the
        // difference of cubic CDFs so short intervals, including a ray
        // parallel to the plane inside the layer, retain their depth.
        auto fraction=[&](F y,float H){return sat(.5f+y*(.5f/H));};
        auto columnLength=[&](F end,F y,float H){
            F a=fraction(y0,H),b=fraction(y,H);
            F length=sel((absF(y0)<H)&(absF(y)<H),(end-q.entry)*(.5f/H),(b-a)/incidence);
            F profile=(a+b)*3-2*(sq(a)+a*b+sq(b));
            return hi(0,length)*profile;
        };
        constexpr float driftHalf=.000187f;
        F ice=columnLength(step,y1,iceHalf);
        F fine=columnLength(step,y1,dustHalf);
        F mist=columnLength(step,y1,driftHalf);
        F t=hi(q.entry,lo(step,-h/incidence));
        // For rays travelling away from the equatorial plane, sample the
        // reduced halo at a finite path length instead of at the observer.
        F local=lo(.012f,(step-q.entry)*.167f);
        t=sel((mu<.0000003f)|(h>0),q.entry+local,t);
        // An observer embedded in the bed sees a finite segment, even
        // on a grazing trajectory. Its centroid and projected footprint
        // approach those of a line segment continuously on either side.
        F extent=hi(0,step-q.entry);
        F nearField=smooth(.000182f,.000076f,extent)*smooth(.000049f,.000009f,absF(y0));
        t=mix(t,q.entry+extent*.5f,nearField);
        if(std::abs(height)<.000028){
            // In the ice the first moment of the clipped parabolic column
            // remains continuous as the observer crosses h=0. Integrate
            // over the near part at grazing angles where the infinite
            // equatorial intersection ceases to be representative.
            F start=lo(step,hi(q.entry,(-iceHalf-h)/incidence));
            F end=hi(start,lo(lo(step,start+.000152f),(iceHalf-h)/incidence));
            F middle=.5f*(start+end),half=.5f*(end-start);
            F m=(h+incidence*middle)*(1/iceHalf),u=incidence*half*(1/iceHalf);
            F centroid=middle-half*(2*m*u/hi(.00001f,3-3*sq(m)-sq(u)));
            F embedded=smooth(.000028f,iceHalf,absF(y0))*smooth(.00001f,.03f,ice);
            t=mix(t,hi(start,lo(end,centroid)),embedded);
            nearField=hi(nearField,embedded);
        }
        F along=t*dot(d,rad),across=t*dot(d,tan);
        F rr=hi(0,sq(float(radial)+along)+sq(across));
        F radius=sqrtF(rr);
        F dr=along+sq(across)/hi(1.e-6f,radius+float(radial)+along);
        V point=p+d*t;
        F derivative=(q.slope*float(radial)+t*(1-sq(nd)))/hi(.09f,radius);
        F pixelScale=hi(1.e-8f,pixel*t);
        F footprint=lo(4.8f,pixelScale*sqrtF(1+sq(derivative/hi(mu,pixel*.38f))));
        // The haze fills thousands of metres above the ice. Its opacity
        // samples the local wakes through a much longer line integral
        // than the compact layer of grit and rocks below.
        F body=smooth(.03f,.74f,ice)*smooth(.00011f,.00147f,mu);
        F drift=lo(.037f,.000327f*sqrtF(1-sq(mu))/hi(.0001f,mu));
        body=mix(body,1,nearField);
        footprint=mix(footprint,pixelScale,nearField);
        drift=lo(drift,extent*.23f);
        F aperture=hi(footprint,(1-body)*drift);
        F beltDetail=body+(1-body)*smooth(.0067f,.000037f,drift)*.209f;
        auto sample=[&](){
            if(!physical||second)return zone(radius,aperture);
            auto near=(absF(dr)<.018f)&(aperture<Spectrum::step);
            if(!any(near))return zone(radius,aperture);
            Zone a=Spectrum::get().local(radial,mask(dr,near));
            if(all(near))return a;
            Zone b=zone(radius,aperture);
            return Zone{sel(near,a.tau,b.tau),sel(near,a.ice,b.ice),
                        sel(near,a.dust,b.dust),sel(near,a.area,b.area)};
        };
        Zone z=sample();
        F tau=z.tau;
        F grit=0;
        if(radial>8. && std::abs(height)<8. && any(beltDetail>0)){
            F pathBlur=lo(.0024f,.000000812f*sqrtF(1-sq(mu))/hi(.0041f,mu));
            F wakeWidth=sqrtF(sq(aperture)+sq(lo(pathBlur,extent*.124f)));
            grit=wake.detail(float(radial),radius,dr,across,along,wakeWidth,t)*beltDetail;
            tau=tau*hi(.041f,1+grit*.473f);
            z.ice=sat(z.ice+.116f*grit);
            z.dust=z.dust*hi(.12f,1+.48f*grit);
        }
        if(shepherds.count && any(beltDetail>0)){
            F sculpt=0;
            for(int i=0;i<shepherds.count;++i)
                sculpt=sculpt+shepherds.sample[i].wake(dr,across,aperture)*beltDetail;
            tau=tau*hi(.042f,1+sculpt);
            z.ice=sat(z.ice+.196f*sculpt);
            z.dust=z.dust*hi(.126f,1+.637f*sculpt);
        }
        F projected=dot(d,tan);
        F wake=projected*.35f+q.slope*.937f;
        tau=tau*(.824f+.276f*sq(wake)+.175f*sq(mu));
        F resolved=physical&&!second?coverage(d):F(0);
        F patch=0,mass=1;
        if(physical&&!second){
            F width=mix(hi(footprint,t*pixel/hi(.001f,mu)),pixelScale,nearField);
            patch=response*body*smooth(.00363f,.00126f,t)*smooth(.00038f,.00006f,width);
            F weight=patch*smooth(.000061f,.000012f,width);
            if(any(weight>.00001f)){
                F v=0;
                // Walk out from the eye. A close packet usually stays
                // inside one chart even at a grazing angle.
                F at=dr*1.e6f;
                int mid=trackCount/2;
                for(int i=mid;i>=0;--i){
                    const Track& chart=tracks[i];
                    v=v+chart.density(grains,dr,across,float(radial)+along);
                    if(all(at>float(chart.low+Track::overlap-chart.x+.01)))break;
                }
                if(any(at>float(tracks[mid].high-Track::overlap-tracks[mid].x-.01))){
                    for(int i=mid+1;i<trackCount;++i){
                        const Track& chart=tracks[i];
                        v=v+chart.density(grains,dr,across,float(radial)+along);
                        if(all(at<float(chart.high-Track::overlap-chart.x-.01)))break;
                    }
                }
                mass=mix(1.f,lo(2.56f,v*float(1./braid::optical)),weight);
            }
            // Replace the optically represented portion with projected
            // solids. Denser material retains its unresolved population.
            tau=mix(tau,z.tau,patch*.81f);
            tau=(tau-lo(tau,Spectrum::represented(z.tau,mu))*resolved)*mass;
        }
        F halo=z.dust*4.83f;
        F activeDepth=lo(64.f,tau*ice+z.dust*fine+halo*mist);
        F alpha=mask(1-expNeg(activeDepth),active);
        if(!any(alpha>0))return 0;
        V primary=key(),secondary=sunlight();
        F primaryCos=dot(d,primary),secondaryCos=dot(d,secondary);
        F sun=occultation(point,primary,footprint,float(stellar.mainAngle))*mix(shade,1,nearField);
        F amber=occultation(point,secondary,footprint,float(stellar.amberAngle));
        F albedo=.519f+.399f*z.ice;
        F column=tau+z.dust+halo;
        auto solarDepth=[&](F y){
            F u=ease(fraction(-sgn*y,iceHalf)),v=ease(fraction(-sgn*y,driftHalf));
            F w=ease(fraction(-sgn*y,dustHalf));
            return (tau*u+halo*v+z.dust*w)/hi(1.e-7f,column);
        };
        F entry=solarDepth(y0),exit=solarDepth(y1);
        F fines=sat((z.dust*fine+halo*mist)/hi(1.e-6f,tau*ice+z.dust*fine+halo*mist));
        F diffuseEscape=expNeg(column*sqrtF(3*(1-albedo)));
        auto illuminate=[&](V l,F cosine){
            const F elevation=dot(N,l);
            const F inbound=sel(elevation<0,1-entry,entry);
            const F outbound=sel(elevation<0,1-exit,exit);
            const F indirect=mix(1,diffuseEscape,inbound);
            F slant=column/hi(.000001f,absF(elevation));
            F x=inbound*slant, y=activeDepth+outbound*slant;
            F integral=expNeg(lo(x,y))*activeDepth*exprel(absF(y-x));
            F direct=albedo*.25f*phase(cosine,fines)*integral;
            // Diffuse second and higher orders under a two-stream escape
            // approximation. The unlit face receives the transmitted term.
            F absorbed=1-expNeg(slant);
            F bounce=albedo*absorbed*.56f;
            F diffuse=(.236f*albedo*bounce/(1-bounce))*indirect;
            return direct+alpha*diffuse;
        };
        F beam=sun*illuminate(primary,primaryCos);
        F fill=amber*illuminate(secondary,secondaryCos);
        if(ephemeris::enabled()){
            beam=beam*float(ephemeris::sun().mainFlux);
            fill=fill*float(ephemeris::sun().amberFlux);
        }
        F planet=sat(.5f-.5f*dot(primary,point)/hi(radius,1.f));
        F shine=(.019f+.083f*sq(planet))*sq(16.f/hi(radius,16.f));
        V al=mix(V(.461f,.279f,.177f),V(1.001f,1.016f,1.052f),z.ice);
        // Mineral content controls the broad tonal changes. Multiple
        // scattering loses more energy in dark, crowded wake troughs.
        F reflectance=sat(.156f+.724f*z.ice+.157f*grit-9.16f*z.dust);
        V reflected=V(1,.968f,.943f)*beam+V(.112f,.070f,.037f)*fill;
        V power=al*(reflected+(V(.009f,.019f,.044f)+V(.893f,.593f,.356f)*shine)*alpha);
        V rgb=power*((.836f+.917f*reflectance+.09f*entry)/hi(.00001f,alpha));
        rgb=V(sqrtF(rgb.x),sqrtF(rgb.y),sqrtF(rgb.z));
        rgb=rgb*V(1.002f,.981f,.969f);
        if(physical&&!second){
            // Integrate the unresolved area of the grain population.
            // Multiple impacts make the whole column optically thick
            // before a single projected layer would become opaque.
            F intercept=1-expNeg(hi(0,mass)*1.32f);
            F reflected=(.617f+.47f*intercept)*(.91f+.09f*sat(.5f+grit));
            rgb=mix(rgb,rgb*V(.89f,.925f,.962f)*reflected,patch*sat(z.tau*2));
        }
        alpha=alpha*z.area;
        if(rocks && any(rockAlpha>0)){
            auto opacityAt=[&](F hit){
                F end=lo(step,hit),stop=h+end*incidence;
                F path=tau*columnLength(end,stop,iceHalf)+z.dust*columnLength(end,stop,dustHalf)
                      +halo*columnLength(end,stop,driftHalf);
                return mask((1-expNeg(path))*z.area,active);
            };
            backdrop=mix(backdrop,rgb,alpha);
            color=backdrop;
            for(int i=rocks->count;i-->0;){
                auto& item=rocks->layer[i];
                F front=opacityAt(item.t);
                item.color=mix(item.color,rgb,front);
                color=Particles::over(color,item.color,item.a);
                alpha=mix(alpha,front,item.a);
            }
        }else color=mix(color,rgb,alpha);
        if(resolve&&!second&&any(resolved<1)){
            V base=color;
            F keyExposure=sun*float(stellar.mainFlux),fillExposure=amber*float(stellar.amberFlux);
            F a=large.draw(color,d,N,rad,tan,float(height),float(radial),depth,pixel,keyExposure,fillExposure,tau,primary,secondary,75633,1-resolved);
            F b=this->fine.draw(color,d,N,rad,tan,float(height),float(radial),depth,pixel,keyExposure,fillExposure,tau,primary,secondary,318151,1-resolved);
            F total=1-(1-alpha)*(1-a)*(1-b);
            if(physical){
                // A partially resolved lane may share a SIMD packet
                // with a fully resolved neighbour. Preserve exact endpoints
                // and never decide the last fade using the other lanes.
                color=sel(resolved<1,resolvedIce()?color:mix(color,base,resolved),base);
                alpha=sel(resolved<1,resolvedIce()?total:mix(total,alpha,resolved),alpha);
            }else alpha=total;
        }
        return alpha;
    }
#else
    ;
#endif
};
}
