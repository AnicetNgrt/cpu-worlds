// Inside peri::geo. A weathered fracture of the existing eight rock
// measurements. The signed difference from their original tricubic
// interpolation follows the old pressure solve, just like settled debris.
namespace jointbed {
inline const bool enabled=[](){
    auto flag="1";
    return flag&&*flag=='1';
}();
// Snow is a static pressure surface, independent of the view and the live
// weather clock. Smooth eddies in two transverse directions bend the common
// transport coordinate. Keep its long phase relative to the terrain frame.
struct WindOrigin {
    float a=0,b=0,c=0;
    float sway=0,curl=0,eddy=0;
    float u=0,v=0,w=0;
    int32_t salt=0;
};
inline const bool landForms=[](){
    const char* v="1";return v&&v[0]=='1'&&!v[1];
}();


struct Origin { float x,y,z; int32_t salt; WindOrigin drift{}; };
struct Relief {
    F h=0,amount=0,pebble=0,chip=0,humus=0,frozen=0;
    V gradient=V(0);
};
template<class T> struct Shape { T h,x,y,z; };
template<class T> struct Axis { T p,dp; };
template<class T> struct Mix { T rack,fines,crust,seal=T(0),mat=T(0); };
inline double cut(double x){return std::clamp(x,0.,1.);}
inline F cut(F x){return sat(x);}
inline double mag(double x){return std::abs(x);}
inline F mag(F x){return absF(x);}
inline double norm1(double x){return std::sqrt(x);}
inline F norm1(F x){return sqrtF(x);}
template<class T> inline T ramp(T x){x=cut(x);return x*x*(3.f-2.f*x);}
template<class T> inline Axis<T> axis(T t){
    // Keep a broad planar core to the local ramp. The outer quarter
    // has a matched first derivative and flattens at shared faces.
    T s=t*(1.f-t);
    return {t*t*(3.f-2.f*t)+1.5f*s*s*(1.f-2.f*t),s*(9.f-15.f*s)};
}
template<bool slope,class T> inline Shape<T> line(Axis<T> x,Axis<T> y,Axis<T> z,
        T a,T b,T c,T d,T e,T f,T g,T h){
    T dx=b-a,ex=d-c,fx=f-e,gx=h-g;
    T r=a+dx*x.p,s=c+ex*x.p,t=e+fx*x.p,u=g+gx*x.p;
    T m=r+(s-r)*y.p,n=t+(u-t)*y.p;
    if constexpr(slope){
        T p=dx+(ex-dx)*y.p,q=fx+(gx-fx)*y.p;
        return {m+(n-m)*z.p,(p+(q-p)*z.p)*x.dp,
            ((s-r)+((u-t)-(s-r))*z.p)*y.dp,(n-m)*z.dp};
    }
    return {m+(n-m)*z.p,0.f,0.f,0.f};
}
// Opposed wall pairs, cut by a shallow cap. I plus a skew-symmetric
// matrix cannot shorten a displacement. Even the widest three walls
// fit inside a ball of radius < .381 in local coordinates. With maximum
// translation .109375 the rim vanishes before every shared cell face.
// Length of a loose stone as a share of the longest, from a number of its cell: few large, many small
template<class T> inline T clast(T e){T r=.5f+.5f*e;return .78f+.22f*r*r;}
inline constexpr float clastMean=0.00052044f;
// Loose stones come in two classes of size, cells of 43 and of 10 cm. The larger ones stand higher
inline constexpr float tall(int k){return k==12?float(1.5*6.1796875*height[12]):float(6.1796875*height[13]);}
// Stones gather in the hollows of the wider rock height and are gone from its humps
template<class T> inline T gather(T low){return ramp(.62f-1.25f*low);}
inline double side(double x){return x<0.?-1.:1.;}
inline F side(F x){return sel(x<0.f,F(-1.f),F(1.f));}
template<bool slope,class T>
inline Shape<T> flake(T u,T v,T w,T a,T b,T c,T d,T e,T f,T g,T h,const Shape<T>& U){
    const T size=clast(e),grow=1.f/size;
    const T x0=(u-.5f-.109375f*a)*grow,y0=(v-.5f-.109375f*b)*grow,z0=(w-.5f-.109375f*c)*grow;
    // every stone has its own direction and its own three widths
    // It has come to rest on its flat side: the thin way points up (U, in the axes of the cells), tilted a little; about 3 in 100 stand on edge. Round the upright it is turned freely
    const T tip=.28f+1.6f*ramp((mag(b)-.96f)*50.f),tx=U.h+tip*d,ty=U.x+tip*g,tz=U.y+tip*f,tl=1.f/norm1(tx*tx+ty*ty+tz*tz+.000001f),r6=tx*tl,r7=ty*tl,r8=tz*tl;
    const T sg=side(r8),k0=(0.f-1.f)/(sg+r8),k1=r6*r7*k0,k2=1.f/norm1(h*h+c*c+.000001f),co=h*k2,si=c*k2;
    const T p0=1.f+sg*r6*r6*k0,p1=sg*k1,p2=0.f-sg*r6,q0=k1,q1=sg+r7*r7*k0,q2=0.f-r7;
    const T r0=co*p0+si*q0,r1=co*p1+si*q1,r2=co*p2+si*q2,r3=co*q0-si*p0,r4=co*q1-si*p1,r5=co*q2-si*p2;
    const T x=r0*x0+r1*y0+r2*z0,y=r3*x0+r4*y0+r5*z0,z=r6*x0+r7*y0+r8*z0;
    const T wide=.86f+.14f*mag(a),deep=.76f+.24f*mag(b),thin=.68f+.32f*mag(c);
    T ax=.375f*d,ay=.25f*e,az=.4375f*f;
    auto wall=[](T r,T width,T dx,T dy,T dz)->Shape<T>{
        T n=norm1(r*r+.0001220703125f);
        if constexpr(!slope)return {width-n,0.f,0.f,0.f};
        T q=(0.f-r)/n;
        return {width-n,q*dx,q*dy,q*dz};
    };
    auto meet=[](Shape<T> x,Shape<T> y)->Shape<T>{
        T a=cut(.5f+16.f*(x.h-y.h));
        T v=x.h+a*(y.h-x.h)-.03125f*a*(1.f-a);
        if constexpr(!slope)return {v,0.f,0.f,0.f};
        return {v,x.x+a*(y.x-x.x),x.y+a*(y.y-x.y),x.z+a*(y.z-x.z)};
    };
    const T nx=x+ax*y+ay*z,ny=y-ax*x+az*z,nz=z-ay*x-az*y;
    const T wx=(.234375f+.0234375f*g)*wide,wy=(.1875f+.0234375f*h)*deep,wz=(.1640625f+.015625f*d)*thin;
    if constexpr(std::is_same_v<T,F>){
        // Every wall uses sqrt(r*r+1/8192), so its support is strictly
        // inside this open slab. A miss still carries the mean fill.
        if(!any((absF(nx)<wx)&(absF(ny)<wy)&(absF(nz)<wz)))return {-clastMean,0.f,0.f,0.f};
    }
    auto one=wall(nx,wx,T(1),ax,ay);
    auto two=wall(ny,wy,0.f-ax,T(1),az);
    auto three=wall(nz,wz,0.f-ay,0.f-az,T(1));
    Shape<T> cap{.1328125f+.1328125f*g*x+.2421875f*h*y+.3125f*c*z,
                 .1328125f*g,.2421875f*h,.3125f*c};
    auto q=meet(meet(meet(one,two),three),cap);
    T p=cut(32.f*q.h),force=1.f+.375f*g;
    // Remove the long-run mean of the dislodged material. The depth
    // grows from zero slope at the toe to the actual planar gradient.
    T height=(q.h*p-.015625f*p*p)*force*size-clastMean;
    if constexpr(!slope)return {height,0.f,0.f,0.f};
    return {height,(q.x*r0+q.y*r3+q.z*r6)*p*force,(q.x*r1+q.y*r4+q.z*r7)*p*force,(q.x*r2+q.y*r5+q.z*r8)*p*force};
}
// The fragment occupies the space the old rounded clast would
// have occupied in the weathered bed. Roots bind the lower faces and
// permanent ice buries the entire piece. Its mean is carried as fill.
template<class T> inline T exposure(const Mix<T>& p){
    return (1.f-p.seal)*(1.f-.75f*p.mat)*(.6875f+.3125f*ramp(p.rack));
}
// Adjacent loads compete. A small tensile opening follows a zero of
// their signed resultant, not the edges or diagonals of lattice cells.
// The unsigned stress is retained in compressive grains on both sides.
template<bool slope,class T> inline Shape<T> split(int id,int k,T u,T v,T w,
        T a,T b,T c,T d,T e,T f,T g,T h,Shape<T>& carrier,T mat=T(0)){
    auto x=axis(u),y=axis(v),z=axis(w);
    auto r=line<slope>(x,y,z,a,b,c,d,e,f,g,h);
    auto q=line<slope>(x,y,z,mag(a),mag(b),mag(c),mag(d),mag(e),mag(f),mag(g),mag(h));
    carrier=r;
    T contact=norm1(r.h*r.h+.00390625f);
    T t=cut((.25f-contact)*5.3333333333f);
    float width=id==4?.03125f:id==3?.125f:id==2?.0625f:.078125f;
    // The thin chips bury their lower edges in the neighbouring matrix.
    float lift=k<13?.3125f:.46875f,side=k<13?.3125f:.375f;
    float compact=k<13?.453125f:.671875f;
    T value=lift*r.h+compact*(q.h-.5f)+side*(contact-.28125f)-
           width*(t*t*(3.f-2.f*t)-.28125f);
    // Two limiting faces, the rising shear plane and a retreating cap.
    // Apart from a short transition at the toe and rim they remain
    // planar in stress space. A stronger cap retains a taller chip.
    T shear=0.f,cement=0.f;
    if(k>=13){
        T force=q.h-.5f;
        T face=1.4375f*r.h+.5625f*force-.15625f;
        T cap=.40625f-.25f*r.h+.84375f*force;
        constexpr float radius=.09375f;
        T q0=cut(.5f+(face-cap)*(1.f/(2.f*radius)));
        T zone=face+q0*(cap-face)-radius*q0*(1.f-q0);
        T reach=cut(.5f+zone*(1.f/(2.f*radius)));
        T block=reach*zone+radius*reach*(1.f-reach);
        float rise=k==13?.84375f:.5625f;
        value=value+rise*(block-.1015625f);
        if constexpr(slope){
            shear=rise*reach*(1.4375f-1.6875f*q0);
            cement=rise*reach*(.5625f+.28125f*q0);
        }
    }
    // A compacted organic matrix spans the tensile opening. Retain the
    // local signed load and the pressure of its individual constituents.
    // The binder fills in the open shear wall at a change of sign.
    T fill=0.f;
    if(id==0&&k>=12){
        fill=mat*(k==12?.5f:k==13?1.f:.8125f);
        T skin=.21875f*r.h+.53125f*(q.h-.5f)+.125f*(r.h*r.h-.125f);
        value=value+fill*(skin-value);
    }
    if constexpr(slope){
        T g=lift+(side+width*32.f*t*(1.f-t))*(r.h/contact)+shear;
        T weight=compact+cement;
        if(id==0&&k>=12){
            g=g+fill*(.21875f+.25f*r.h-g);
            weight=weight+fill*(.53125f-weight);
        }
        return {value,r.x*g+q.x*weight,r.y*g+q.y*weight,r.z*g+q.z*weight};
    }
    return {value,0.f,0.f,0.f};
}
template<bool slope,class T> inline Shape<T> breakage(int id,int k,T u,T v,T w,
        T a,T b,T c,T d,T e,T f,T g,T h,T mat=T(0)){
    Shape<T> parent;
    return split<slope>(id,k,u,v,w,a,b,c,d,e,f,g,h,parent,mat);
}
// Share of the joints that stands out of the soil, from the tangent of the coarse land: none up to 35 degrees, all from 60
template<class T> inline T bare(T tangent){return ramp((tangent-.70f)*(1.f/1.03f));}
template<class T> inline T amplitude(int id,int k,Mix<T> q){
    if(k==11)return .15625f*q.rack;
    if(k==12)return .0625f*(q.rack+.25f*q.fines);
    if(k==13)return .02734375f*(.5625f*q.rack+q.fines);
    return .0068359375f*(.375f*q.rack+.75f*q.fines+.5f*q.crust);
}
template<class T> inline Mix<T> substrate(int id,T timber,T meadow,T scrub,T stress,T ice,T energy,T deposit){
    if(id==2){
        T fresh=ramp((energy-.125f)*1.5f);
        return {.296875f+.625f*fresh,.21875f+.28125f*deposit,.5f+.25f*fresh};
    }
    if(id==3){
        T broken=ramp((energy-.15625f)*1.3125f);
        return {.375f+.6875f*broken,.1875f+.25f*broken,.25f+.75f*deposit};
    }
    if(id==4){
        T crush=ramp(energy*1.5625f);
        return {.140625f+.671875f*crush,.0625f+.15625f*crush,.09375f+.3125f*deposit};
    }
    // Permanent cover and burial budget. A seasonal change in apparent
    // brightness cannot cause a discontinuity in a walker's ground.
    T ridge=ramp((energy-.09375f)*2.25f);
    T frost=1.f-.75f*cut(ice);
    T wood=ramp(timber*1.5625f);
    T root=ramp((.5625f*timber+meadow)*1.625f);
    T dust=ramp(stress+scrub-.375f)*(1.f-wood);
    // Only the persistent cover controls compaction. Dry, ice-rich
    // or broken slopes expose the rock instead of the organic mantle.
    T bound=ramp(.5f*root+.9375f*wood+.125f*scrub);
    T mat=bound*(1.f-ridge)*(1.f-.625f*dust)*(1.f-cut(ice));
    T talus=.25f+.6875f*ridge+.0625f*deposit;
    return {(talus-.125f*wood*(1.f-ridge))*frost,
         (.296875f+.34375f*root+.390625f*wood-.15625f*dust+.15625f*ridge)*frost,
         (.125f+.5f*wood+.25f*root+.375f*dust)*frost,ramp(cut((ice-.625f)*3.2f)),mat};
}
inline I read(const uint32_t* data,I index){
#ifdef __AVX512F__
    return _mm512_i32gather_epi32(index,data,4);
#else
    return _mm512_i32gather_epi32(reinterpret_cast<const int*>(data),index,4);
#endif
}
template<class T> struct Address;
template<> struct Address<double>{
    double x,y;
    int i,W;
    Address(double a,double b,double c,int n){
        W=n+2;
        double r=1./(std::abs(a)+std::abs(b)+std::abs(c)),fold=std::max(0.,-b);
        double u=(1.+(a+(a<0?-fold:fold))*r)*(.5*n)+.5;
        double v=(1.+(c+(c<0?-fold:fold))*r)*(.5*n)+.5;
        x=ramp(u-int(u));y=ramp(v-int(v));i=int(u)+int(v)*W;
    }
    auto panel(const uint32_t* stream)const{
        return [this,stream](int bit,int bits=8,int gain=255){return channel(stream,bit,bits,gain);};
    }
    double channel(const uint32_t* stream,int bit,int bits=8,int gain=255)const{
        if(!stream)return 0.;
        auto value=[&](int k){return double((stream[i+k]>>bit)&((1u<<bits)-1));};
        double a=value(0)+(value(1)-value(0))*x,b=value(W)+(value(W+1)-value(W))*x;
        return (a+(b-a)*y)/gain;
    }
};
template<> struct Address<F>{
    F x,y;
    I i;
    int W,common;
    Address(F a,F b,F c,int n){
        W=n+2;
        F r=1.f/(absF(a)+absF(b)+absF(c)),fold=hi(0.f,-b);
        F u=(1.f+(a+sel(a<0.f,-fold,fold))*r)*(.5f*n)+.5f;
        F v=(1.f+(c+sel(c<0.f,-fold,fold))*r)*(.5f*n)+.5f;
        F s=lo(float(n),hi(0.f,floorF(u))),t=lo(float(n),hi(0.f,floorF(v)));
        x=ramp(u-s);y=ramp(v-t);i=addi(toI(s),muli(toI(t),W));
        // Compare integer offsets, including the low bits of large charts.
        // Only zero XOR converts to a float of magnitude below one half.
        __builtin_memcpy(&common,&i,sizeof common);
        if(any(absF(toF(xori(i,ivec(common))))>.5f))common=-1;
    }
    struct Panel {
        I a,b,c,d;
        F x,y;
        F operator()(int bit,int bits=8,int gain=255)const{
            auto value=[&](I word){return toF(shr(word,bit)&ivec((1<<bits)-1));};
            return mix(mix(value(a),value(b),x),mix(value(c),value(d),x),y)*(1.f/gain);
        }
    };
    Panel panel(const uint32_t* stream)const{
        // Share only the source words. Every channel still has its original
        // four integers, fractions and normalization, including mixed rays.
        if(!stream)return {ivec(0),ivec(0),ivec(0),ivec(0),F(0.f),F(0.f)};
        if(common>=0){
            const auto* p=stream+common;
            return {ivec(int(p[0])),ivec(int(p[1])),ivec(int(p[W])),ivec(int(p[W+1])),x,y};
        }
        return {read(stream,i),read(stream+1,i),read(stream+W,i),read(stream+W+1,i),x,y};
    }
    F channel(const uint32_t* stream,int bit,int bits=8,int gain=255)const{
        return panel(stream)(bit,bits,gain);
    }
};
template<class T> inline Mix<T> province(int id,T x,T y,T z){
    const auto& data=biosphere::active;
    const auto& chart=plates::pelagos();
    if(id){
        const auto* table=paleo::archive(id);
        if(!table)return substrate(id,T(0),T(0),T(0),T(0),T(0),T(0),T(0));
        Address<T> bank(x,y,z,table->n);
        auto bed=bank.panel(table->geometry);
        return substrate(id,T(0),T(0),T(0),T(0),T(0),bed(24),bed(16));
    }
    T trees=0,herbs=0,scrub=0,dry=0,snow=0,fold=0,elevation=0;
    auto pressure=[&](const Address<T>& plate){
        fold=plate.channel(chart.bed,24,7,80);
        elevation=cut(plate.channel(chart.channels,0,15,9600));
    };
    if(data.header){
        Address<T> b(x,y,z,data.header->n);
        auto crown=b.panel(data.trees);
        trees=crown(0)+crown(8)+crown(16);
        auto meadow=b.panel(data.herbs);
        herbs=meadow(0)+meadow(24);
        scrub=meadow(16);
        auto climate=b.panel(data.regime);
        dry=climate(16);
        snow=climate(24);
        if(chart.channels){
            if(chart.header->n==data.header->n)pressure(b);
            else pressure(Address<T>(x,y,z,chart.header->n));
        }
    }else if(chart.channels)pressure(Address<T>(x,y,z,chart.header->n));
    return substrate(0,trees,herbs,scrub,dry,snow,fold,elevation);
}
inline Mix<F> province(int id,V n){return province(id,n.x,n.y,n.z);}
// Once even the broadest joint has filtered out, Pelagos uses
// only the frozen share. Its sole source is the climate panel.
inline F snowSeal(V p){
    const auto& data=biosphere::active;
    if(!data.header)return F(0.f);
    Address<F> bank(p.x,p.y,p.z,data.header->n);
    F ice=bank.channel(data.regime,24);
    return ramp(cut((ice-.625f)*3.2f));
}
inline double whole(double a){return std::floor(a);}
inline F whole(F a){return floorF(a);}
inline double sign41(double a){return a<0.?-1.:1.;}
inline F sign41(F a){return sel(a<0.f,F(-1.f),F(1.f));}
template<class T> inline Axis<T> turn(T a){
    T x=a-whole(a)-.5f,y=1.f-4.f*mag(x);
    return {y*(1.5f-.5f*y*y),-6.f*sign41(x)*(1.f-y*y)};
}
// A continuous wind sheet carries isolated drifts. A drift has a steep
// windward cap and a soft tail. Its section dies with zero slope before
// reaching another cell, for all centre offsets and three independent radii.
template<bool slope,class T> inline Shape<T> snowFace(int k,T vy,T vz,T u,T v,T w,
        T a,T b,T c,T d,T e,T f,T g,T h,Shape<T>& carrier,T detail=T(1)){
    carrier=line<slope>(axis(u),axis(v),axis(w),a,b,c,d,e,f,g,h);
    if(k==11)return carrier;
    // Each lee end narrows, veers and bends within its own patch. Even
    // at maximum tilt the shoulder terminates before the shared boundary.
    const T ix=4.375f+.6875f*b,iy=3.375f+1.0625f*e,iz=3.5f+1.125f*c;
    const T y=(v-.5f)*iy+(.46875f*iy-1.f)*a;
    const T z=(w-.5f)*iz+(.46875f*iz-1.f)*g;
    const T dir=y*vy+z*vz;
    const T sweep=.34375f*b+.328125f*f,bow=.28125f*c-.1875f*d;
    const T pinch=1.f+.3125f*dir;
    const T free=(u-.5f)*ix+(.484375f*ix-1.75f)*d+dir*(sweep+bow*dir);
    const T x=free*pinch;
    const T rise=cut(1.f-(x*x+y*y+z*z));
    const T lee=1.f-.5625f*dir;
    const T mass=(.875f+.5625f*h)*(.875f+.4375f*f);
    const float ground=k==12?.875f:k==13?.828125f:.84375f;
    const float deposit=k==12?.375f:k==13?.46875f:.515625f;
    const T lip=mass*deposit*detail,amount=lip*rise*lee;
    Shape<T> p{ground*carrier.h+amount*rise*lee,T(0),T(0),T(0)};
    if constexpr(slope){
        const T normal=-4.f*amount*lee;
        const T steer=pinch*(sweep+2.f*bow*dir)+.3125f*free;
        const T tail=normal*x*steer-1.125f*amount*rise;
        p.x=ground*carrier.x+ix*normal*x*pinch;
        p.y=ground*carrier.y+iy*(normal*y+tail*vy);
        p.z=ground*carrier.z+iz*(normal*z+tail*vz);
    }
    return p;
}
inline double spanOf(int k){return k==11?wavelength[11]:k==12?.71875:k==13?.296875:.115234375;}
inline double runOf(int k){return k==11?3.5:k==12?2.96875:k==13?3.21875:4.03125;}
// Broad bands of soft snow persist between groups. The group amplitude
// changes more slowly than a crest, with a nonzero background.
template<class T> inline Shape<T> sastrugi(int k,T recent,T parent){
    if(k==11)return {T(.8125f),T(0),T(0),T(0)};
    float steep=k==12?.25f:k==13?.4375f:.3125f;
    float back=k==14?.375f:-.1875f;
    float strength=k==12?.5625f:k==13?1.03125f:1.125f;
    float base=k==12?.5f:k==13?.359375f:.390625f;
    T r=cut(.421875f+steep*recent+back*parent);
    T change=6.f*strength*r*(1.f-r);
    return {base+strength*(r*r*(3.f-2.f*r)),steep*change,back*change,T(0)};
}
// The local snow surface is measured from the top of the settled
// pack. Only a fragment high enough to emerge scours a hollow and
// casts a drift. Read its upstream cells on the *same* warped grid as
// the rock. The three overlapping sections are a partition of unity.
// Their common support is strictly inside each sampled voxel:
// hypot(1.75,1.55+.11) < (.5-.17)*7.53 m. A tail can therefore cross
// a voxel boundary, overlap another drift and taper out without a seam.
template<class T> struct Source { T x,y,z,a,b,c,d,open; typename boulder::Word<T>::type seed; };
template<bool slope,class T,class Read>
inline Shape<T> leeBank(T u,T v,T w,T nx,T ny,T nz,T rock,T& buried,Read read){
    const T wx=-.36f*nz-.48f*ny,wy=.48f*nx-.8f*nz,wz=.8f*ny+.36f*nx;
    T wind=wx*wx+wy*wy+wz*wz,inv=1.f/norm1(1.e-9f+wind);
    const auto& m=basis[10];
    auto project=[&](int i){return (T(m[i])*wx+T(m[i+1])*wy+T(m[i+2])*wz)*inv;};
    auto radial=[&](int i){return T(m[i])*nx+T(m[i+1])*ny+T(m[i+2])*nz;};
    const T tx=project(0),ty=project(3),tz=project(6);
    const T sx=ty*radial(6)-tz*radial(3),sy=tz*radial(0)-tx*radial(6),sz=tx*radial(3)-ty*radial(0);
    T depth=0.f;
    Shape<T> out{T(0),T(0),T(0),T(0)};
    // The snow on top of the block, measured from the top of the pack.
    Shape<T> pillow{T(-9.f),T(0),T(0),T(0)};
    const T nu=radial(0),nv=radial(3),nw=radial(6);
    const T supply=ramp(64.f*wind);
    for(int j=0;j<3;++j){
        constexpr float cell=7.53f;
        const float reach=2.9375f*j;
        auto src=read(u-(reach/cell)*tx,v-(reach/cell)*ty,w-(reach/cell)*tz);
        T a=src.a,b=src.b,c=src.c,d=src.d;
        T x=(src.x-.5f-.17f*a)*cell+reach*tx;
        T y=(src.y-.5f-.17f*b)*cell+reach*ty;
        T z=(src.z-.5f-.17f*c)*cell+reach*tz;
        T t=tx*x+ty*y+tz*z;
        T thick=.53125f+.125f*a-.0625f*c;
        if(!j)depth=thick;
        // A block stands as high as this ground cuts it, not as high as
        // it is: ask it at the point of the ground nearest its middle.
        const T off=(x*nu+y*nv+z*nw)*(1.f/cell);
        const T own=boulder::raised<false,T>(src.seed,a,b,c,.5f+.17f*a+off*nu,.5f+.17f*b+off*nv,.5f+.17f*c+off*nw,.05f,0.f,0.f).h;
        T peak=.05f+1.2f*cut((own-.05f)*(1.f/1.2f));
        T relief=ramp((peak-thick+.08203125f)*2.4375f)*src.open*supply;
        T breeze=cut(.5f+.31f*b-.25f*c+.18f*a);
        T scale=1.f/(peak*(1.75f+2.75f*breeze));      // the tail settles within two to four heights
        // A maximum of 7.6 m keeps the tapered end in the last section.
        scale=scale+cut((1.f/7.6f)-scale);
        T e=cut(t*scale);
        T bend=a*.4140625f*e*(1.f-e);
        T width=(1.375f+.125f*b+.046875f*c)*(1.f-.484375f*e);
        T rx=x-t*tx-bend*sx,ry=y-t*ty-bend*sy,rz=z-t*tz-bend*sz;
        T iw=1.f/width,iw2=iw*iw;
        T q=cut(1.f-(rx*rx+ry*ry+rz*rz)*iw2);
        T rise=cut((t+.875f)*.625f);
        T front=ramp(rise),back=1.f-ramp(e);
        T cross=q*q,lo=cut((t-reach-1.1875f)*(1.f/.5625f));
        T hi=cut((t-reach+1.75f)*(1.f/.5625f));
        T weight=j==0?1.f-ramp(lo):j==1?ramp(hi)-ramp(lo):ramp(hi);
        T dose=(.359375f-cut(.421875f-.5f*peak))*relief;      // the drift behind it, up to 36 cm
        out.h=out.h+weight*front*back*dose*cross;
        if constexpr(slope){
            T de=scale;
            T curve=.4140625f*a*de*(1.f-2.f*e);
            T dw=-.484375f*de*(1.375f+.125f*b+.046875f*c);
            T lower=lo*(1.f-lo),upper=hi*(1.f-hi);
            T dwgt=(6.f/.5625f)*(j==0?0.f-lower:j==1?upper-lower:upper);
            T da=(dwgt*front+weight*(3.75f*rise*(1.f-rise)))*back-weight*front*(6.f*e*(1.f-e)*de);
            T grad=(-4.f*cell)*dose*q*weight*front*back*iw2;
            T along=rx*tx+ry*ty+rz*tz;
            T lateral=rx*sx+ry*sy+rz*sz;
            T drift=along+cut(t*1.e6f)*(curve*lateral+(1.f-q)*width*dw);
            T gx=cell*dose*cross*da-grad*drift;
            out.x=out.x+grad*rx+gx*tx;
            out.y=out.y+grad*ry+gx*ty;
            out.z=out.z+grad*rz+gx*tz;
        }
        if(!j){
            // A pillow 12 cm thick on the top faces, rolled over at its
            // rim, 6 cm in from the edges. The steep faces stay bare.
            const auto rest=boulder::raised<slope,T>(src.seed,a,b,c,src.x,src.y,src.z,.30f,.06f,.12f);
            pillow.h=rest.h-9.f*(1.f-src.open)-thick;
            if constexpr(slope){pillow.x=rest.x*cell;pillow.y=rest.y*cell;pillow.z=rest.z*cell;}
            T lip=cut(1.f-.421875f*(x*x+y*y+z*z));
            T face=cut(.375f-.75f*t);
            T loss=.0703125f*relief;
            out.h=out.h-loss*lip*lip*ramp(face);
            if constexpr(slope){
                T gr=1.6875f*cell*loss*lip*ramp(face);
                T gl=4.5f*cell*loss*lip*lip*face*(1.f-face);
                out.x=out.x+gr*x+gl*tx;
                out.y=out.y+gr*y+gl*ty;
                out.z=out.z+gr*z+gl*tz;
            }
        }
    }
    // Bare stone against its snow: a narrow seam, so the lip stays.
    constexpr float seam=.0390625f;
    const T over=pillow.h-(rock-depth),snowy=cut(.5f+.5f*over/seam);
    const T delta=rock-depth+snowy*(over+(1.f-snowy)*seam)-out.h;
    const T reach=.140625f;
    const T cap=cut(.5f+.5f*delta/reach);
    const T pack=1.f-cap,held=cap*snowy;
    out.h=out.h+cap*(delta+pack*reach)-rock;
    buried=1.f-cap*(1.f-snowy);      // all but the bare stone
    if constexpr(slope){out.x=out.x*pack+pillow.x*held;out.y=out.y*pack+pillow.y*held;out.z=out.z*pack+pillow.z*held;}
    return out;
}
inline double bankAt(double x,double y,double z,double previous,double old){
    double buried=0.;
    const auto& b=basis[10];
    auto point=[&](int k){return (b[k]*x+b[k+1]*y+b[k+2]*z)/wavelength[10];};
    double u=point(0)+.391*previous,v=point(3)-.277*previous,w=point(6)+.197*previous;
    return leeBank<false>(u,v,w,x*1.e-7,y*1.e-7,z*1.e-7,old,buried,[](double x,double y,double z){
        double i=std::floor(x),j=std::floor(y),k=std::floor(z);
        bool removed=clearing::plan.mask&&clearing::plan.has(int(i),int(j),int(k));
        uint32_t f=uint32_t(int64_t(i))*pitchX+uint32_t(int64_t(j))*pitchY+uint32_t(int64_t(k))*pitchZ+
          uint32_t(int(planets[0][3])+10*231)*0x29184e6du;
        return Source<double>{x-i,y-j,z-k,corner(f),corner(f+pitchX),corner(f+pitchY),corner(f+pitchX+pitchY),removed?0.:1.,f};
    }).h;
}

inline double winterAnchors(Origin* saved,double x,double y,double z,Mix<double> q){
    const double X=.8*x-.36*y+.48*z,Y=-.6*x-.48*y+.64*z,Z=.8*y+.6*z;
    const double a=Y/673.,b=Z/413.,c=(.53125*X+.6875*Y-.4375*Z)/19.;
    const double sy=(Y*.9375+Z*.34375)/37.+.21875*turn(b).p;
    const double sz=(Z*.875-Y*.4375)/21.+.15625*turn(a).p;
    const double eddy=(Y*.375-Z*.84375)/5.125-.34375*turn(sz).p+.21875*turn(c).p;
    const double D=X+38.*turn(a).p+23.*turn(b).p+1.484375*turn(sy).p+.78125*turn(sz).p+.234375*turn(eddy).p;
    const double wind=.3125+.765625*ramp(.453125+.609375*turn(c).p+.296875*turn(a).p+.375*(q.rack-.125));
    const double vy=(Z*.140625-Y*.046875)*1.e-7,vz=(-Y*.1015625-Z*.0234375)*1.e-7;
    const double unit=1./std::sqrt(.0009765625+vy*vy+vz*vz);
    double sum=0.,fold=0.,prior=0.;
    for(int k=11;k<=14;++k){
        double cell=spanOf(k);
        double stretch=runOf(k);
        double u=D/cell,v=(Y*.140625+Z*.046875)*stretch/cell,w=(Z*.1015625-Y*.0234375)*stretch/cell;
        const double a0=u,b0=v,c0=w;
        u+=.5*fold+.3125*prior;v+=-.1875*fold+.21875*prior;w+=.15625*fold-.171875*prior;
        double i=std::floor(u),j=std::floor(v),l=std::floor(w);
        uint32_t t=uint32_t(3161+k*231)*0x29184e6du+
          uint32_t(int64_t(i))*pitchX+uint32_t(int64_t(j))*pitchY+uint32_t(int64_t(l))*pitchZ;
        auto& m=saved[k-11].drift;
        m={float(a-std::floor(a)),float(b-std::floor(b)),float(c-std::floor(c)),
            float(sy-std::floor(sy)),float(sz-std::floor(sz)),float(eddy-std::floor(eddy)),
            float(a0-i),float(b0-j),float(c0-l),int32_t(t)};
        uint32_t s=t+pitchZ;
        Shape<double> parent;
        auto f=snowFace<false>(k,vy*unit,vz*unit,u-i,v-j,w-l,corner(t),corner(t+pitchX),corner(t+pitchY),
            corner(t+pitchX+pitchY),corner(s),corner(s+pitchX),corner(s+pitchY),corner(s+pitchX+pitchY),parent);
        sum+=amplitude(0,k,q)*f.h*sastrugi(k,fold,prior).h;
        prior=fold;fold=parent.h;
    }
    return sum*wind;
}
template<bool slope> inline Relief winter(const Origin* origin,V p,F foot,Mix<F> q,V radial){
    Relief out;
    const auto& home=origin[0].drift;
    const V X(.8f,-.36f,.48f),Y(-.6f,-.48f,.64f),Z(0.f,.8f,.6f);
    const V C=X*.53125f+Y*.6875f-Z*.4375f;
    const F x=dot(p,X),y=dot(p,Y),z=dot(p,Z);
    auto a=turn(home.a+y*(1.f/673.f)),b=turn(home.b+z*(1.f/413.f)),c=turn(home.c+dot(C,p)*(1.f/19.f));
    F da=a.p-turn(F(home.a)).p,db=b.p-turn(F(home.b)).p;
    auto sy=turn(home.sway+(.9375f*y+.34375f*z)*(1.f/37.f)+.21875f*db);
    auto sz=turn(home.curl+(.875f*z-.4375f*y)*(1.f/21.f)+.15625f*da);
    auto eddy=turn(home.eddy+(.375f*y-.84375f*z)*(1.f/5.125f)-
                   .34375f*(sz.p-turn(F(home.curl)).p)+.21875f*(c.p-turn(F(home.c)).p));
    F bent=x+.234375f*(eddy.p-turn(F(home.eddy)).p)+38.f*da+23.f*db+1.484375f*(sy.p-turn(F(home.sway)).p)+.78125f*(sz.p-turn(F(home.curl)).p);
    F l=.140625f*y+.046875f*z,j=.1015625f*z-.0234375f*y;
    F core=sat(.453125f+.609375f*c.p+.296875f*a.p+.375f*(q.rack-.125f));
    F wind=.3125f+.765625f*ease(core);
    V flow=X+Y*(38.f/673.f*a.dp)+Z*(23.f/413.f*b.dp),line1=Y*.140625f+Z*.046875f,line2=Z*.1015625f-Y*.0234375f;
    if constexpr(slope){
        V side=Y*(.9375f/37.f)+Z*(.34375f/37.f+(.21875f/413.f)*b.dp);
        V along=Z*(.875f/21.f)+Y*(-.4375f/21.f+(.15625f/673.f)*a.dp);
        V gust=(Y*.375f-Z*.84375f)*(1.f/5.125f)-along*(.34375f*sz.dp)+C*((.21875f/19.f)*c.dp);
        flow=flow+side*(1.484375f*sy.dp)+along*(.78125f*sz.dp)+gust*(.234375f*eddy.dp);
    }
    F vy=.140625f*dot(radial,Z)-.046875f*dot(radial,Y);
    F vz=-.1015625f*dot(radial,Y)-.0234375f*dot(radial,Z);
    F unit=1.f/sqrtF(.0009765625f+vy*vy+vz*vz);
    F fold=0.f,prior=0.f;V stretch(0.f),earlier(0.f);
    for(int k=11;k<=14;++k){
        float dl=float(spanOf(k)),scale=1.f/dl;
        float full=(k==11?.046875f:.25f)*dl,outer=(k==11?.375f:.75f)*dl;
        if(!any(foot<outer))break;
        const auto& m=origin[k-11].drift;
        float length=float(runOf(k));
        F u=m.u+bent*scale+(.5f*fold+.3125f*prior);
        F v=m.v+l*(scale*length)+(-.1875f*fold+.21875f*prior);
        F w=m.w+j*(scale*length)+(.15625f*fold-.171875f*prior);
        F a0=floorF(u),b0=floorF(v),c0=floorF(w);
        I t=addi(addi(muli(toI(a0),pitchX),muli(toI(b0),pitchY)),addi(muli(toI(c0),pitchZ),ivec(m.salt)));
        I s=addi(t,ivec(pitchZ));
        Shape<F> next;
        auto f=snowFace<slope>(k,vy*unit,vz*unit,u-a0,v-b0,w-c0,corner(t),corner(addi(t,ivec(pitchX))),corner(addi(t,ivec(pitchY))),
            corner(addi(t,ivec(pitchX+pitchY))),corner(s),corner(addi(s,ivec(pitchX))),corner(addi(s,ivec(pitchY))),
            corner(addi(s,ivec(pitchX+pitchY))),next,
            // A ridge occupies only a fraction of the parent wave. Integrate
            // this narrow part before the much broader bed loses definition.
            smooth(.3046875f*dl,.0390625f*dl,foot));
        auto cover=sastrugi(k,fold,prior);
        F original=amplitude(0,k,q)*smooth(outer,full,foot);
        prior=fold;fold=next.h;
        F signal=original*cover.h;
        out.h=out.h+signal*f.h;
        if constexpr(slope){
            auto g=[&](Shape<F> r){
                return (flow*r.x+(line1*r.y+line2*r.z)*length)*scale+
                    stretch*(.5f*r.x-.1875f*r.y+.15625f*r.z)+
                    earlier*(.3125f*r.x+.21875f*r.y-.171875f*r.z);
            };
            out.gradient=out.gradient+g(f)*signal+(stretch*cover.x+earlier*cover.y)*(original*f.h);
            V now=g(next);earlier=stretch;stretch=now;
            if(k>=13)out.chip=out.chip+signal*f.h;
        }
    }
    if constexpr(slope){
        V polar=(C*(.609375f/19.f*c.dp)+Y*(.296875f/673.f*a.dp))*(4.59375f*core*(1.f-core));
        out.gradient=out.gradient*wind+polar*out.h;
        out.chip=out.chip*wind;
    }
    out.h=out.h*wind;
    return out;
}

template<bool rooting=false> inline double anchors(Origin* saved,int id,double x,double y,double z,double chip=spectra[0][13].mean,double out=1.){
    auto q=province(id,x,y,z);
    double sum=0.,warp=0.,low=0.;const double still=1./std::sqrt(x*x+y*y+z*z);
    // A scalar root has no displaced ray to consume the saved phases.
    // The final octave has no daughter or loose stones of its own.
    const int last=rooting&&id==0&&out==0.?13:14;
    for(int k=11;k<=last;++k){
        auto& b=basis[k];
        auto project=[&](int j){return (x*b[j]+y*b[j+1]+z*b[j+2])/wavelength[k];};
        double u=project(0),v=project(3),w=project(6);
        // Salt refers to the displaced cell. Store the unshifted
        // phase relative to that cell. The packed solve then bends
        // each sample by its own parent, including the origin once.
        const double a=u,b0=v,c=w;
        u+=.375*warp;v-=.3125*warp;w+=.25*warp;
        double i=std::floor(u),j=std::floor(v),m=std::floor(w);
        uint32_t t=uint32_t(int(planets[id][3])+k*231)*0x29184e6du+
          uint32_t(int64_t(i))*pitchX+uint32_t(int64_t(j))*pitchY+uint32_t(int64_t(m))*pitchZ;
        saved[k-11]={float(a-i),float(b0-j),float(c-m),int32_t(t)};
        uint32_t s=t+pitchZ;
        Shape<double> next;
        auto chip=split<false>(id,k,u-i,v-j,w-m,
            corner(t),corner(t+pitchX),corner(t+pitchY),corner(t+pitchX+pitchY),
            corner(s),corner(s+pitchX),corner(s+pitchY),corner(s+pitchX+pitchY),next,q.mat);
        warp=next.h;
        if(k<13)low+=(k==11?.9:.6)*warp;
        sum+=amplitude(id,k,q)*chip.h*out;
        if(id==0&&(k==12||k==13)){
            auto stone=flake<false>(u-i,v-j,w-m,
                corner(t),corner(t+pitchX),corner(t+pitchY),corner(t+pitchX+pitchY),
                corner(s),corner(s+pitchX),corner(s+pitchY),corner(s+pitchX+pitchY),
                {(x*b[0]+y*b[1]+z*b[2])*still,(x*b[3]+y*b[4]+z*b[5])*still,(x*b[6]+y*b[7]+z*b[8])*still,0.});
            sum+=double(tall(k))*exposure(q)*gather(low)*stone.h;
        }
    }
    if(landForms&&id==0&&(!rooting||q.seal!=0.)){
        double bare=winterAnchors(saved,x,y,z,q);
        sum+=q.seal*(bare-sum);
    }
    // Exchange only the exposed mass. The archived bed and the
    // pressure solve still use the original clast, including its toe.
    if(id==0)sum-=height[13]*(chip-double(spectra[0][13].mean));
    if(id==2)sum*=1.-survey::Preserve::at(x,y,z).old;
    return sum;
}
template<bool slope> inline Relief evaluate(const Origin* origin,int id,V p,V up,F foot,const survey::Band& saved,F share=F(1.f)){
    Relief out;
    if(id==1)return out;
    if(!any(foot<.375f*float(wavelength[11]))){
        if(landForms&&id==0&&any(foot<1.12f*float(wavelength[10])))
            out.frozen=snowSeal(up+p*float(1.e-6/planets[id][0]));
        return out;
    }
    auto q=province(id,up+p*float(1.e-6/planets[id][0]));
    out.amount=mask(q.rack,foot<.375f*float(wavelength[11]));
    if constexpr(slope)if(id==0){
        // Fine litter settles beside the small faces. A chip remains
        // visible where its top emerges above the local dry envelope.
        F retained=smooth(.04f,.47f,q.mat)*sat(.58f+.62f*q.fines);
        out.humus=retained*(.0065f*smooth(.104f,.019f,foot));
    }
    const bool frozen=landForms&&id==0&&any(q.seal>0.f);
    if(frozen)out.frozen=q.seal;
    if(frozen&&!any(q.seal<1.f)){
        auto coat=winter<slope>(origin,p,foot,q,up+p*1.e-7f);
        coat.amount=out.amount;
        coat.frozen=out.frozen;
        coat.humus=out.humus;
        return coat;
    }
    auto fragments=[&](auto hidden){
        constexpr bool covered=decltype(hidden)::value;
        F warp=0,low=0;V prev(0.f),lowWay(0.f);
        for(int k=11;k<=(covered?13:14);++k){
            float w=float(wavelength[k]);
            // A projected diameter still resolves the plate through a quarter
            // of a cell. Integrate out the thin faces smoothly by three
            // quarters. Retain the broadest plate's original aperture.
            float full=(k==11?.046875f:.25f)*w,outer=(k==11?.375f:.75f)*w;
            if(!any(foot<outer))break;
            auto& a=origin[k-11];
            auto& plane=projectionTable[id][k];
            V X(plane.u),Y(plane.v),Z(plane.w);
            F u=a.x+dot(p,X),v=a.y+dot(p,Y),z=a.z+dot(p,Z);
            u=u+.375f*warp;v=v-.3125f*warp;z=z+.25f*warp;
            F i=floorF(u),j=floorF(v),m=floorF(z);
            I t=addi(addi(muli(toI(i),pitchX),muli(toI(j),pitchY)),addi(muli(toI(m),pitchZ),ivec(a.salt)));
            I s=addi(t,ivec(pitchZ));
            Shape<F> next{},chip{};
            if constexpr(covered){
                // Only 11 and 12 carry the coordinates and sorting weight
                // of a later flake. No chip contributes under a complete cover.
                if(k<13)next=line<slope>(axis(u-i),axis(v-j),axis(z-m),
                    corner(t),corner(addi(t,ivec(pitchX))),corner(addi(t,ivec(pitchY))),corner(addi(t,ivec(pitchX+pitchY))),
                    corner(s),corner(addi(s,ivec(pitchX))),corner(addi(s,ivec(pitchY))),corner(addi(s,ivec(pitchX+pitchY))));
            }else chip=split<slope>(id,k,u-i,v-j,z-m,
                corner(t),corner(addi(t,ivec(pitchX))),corner(addi(t,ivec(pitchY))),corner(addi(t,ivec(pitchX+pitchY))),
                corner(s),corner(addi(s,ivec(pitchX))),corner(addi(s,ivec(pitchY))),corner(addi(s,ivec(pitchX+pitchY))),next,q.mat);
            warp=next.h;
            if(k<13)low=low+warp*(k==11?.9f:.6f);
            F signal=0.f;
            if constexpr(!covered){
                signal=amplitude(id,k,q)*smooth(outer,full,foot)*share;
                out.h=out.h+chip.h*signal;
            }
            Shape<F> stone{0.f,0.f,0.f,0.f};
            F yield=0.f,there=0.f;
            if(id==0&&(k==12||k==13)){
                there=exposure(q)*smooth(outer,full,foot*(1.f/clast(corner(s))));F gain=there*gather(low);
                if(any((there>0.f)&((.62f-1.25f*low)>0.f)))
                    stone=flake<slope>(u-i,v-j,z-m,
                        corner(t),corner(addi(t,ivec(pitchX))),corner(addi(t,ivec(pitchY))),corner(addi(t,ivec(pitchX+pitchY))),
                        corner(s),corner(addi(s,ivec(pitchX))),corner(addi(s,ivec(pitchY))),corner(addi(s,ivec(pitchX+pitchY))),
                        Shape<F>{dot(up,X)*w,dot(up,Y)*w,dot(up,Z)*w,F(0.f)});
                yield=tall(k)*gain;
                out.h=out.h+stone.h*yield;
                if constexpr(slope)out.pebble=hi(out.pebble,sat((stone.h+clastMean)*(6.1796875f*gain)));
            }
            // A broad tilted shelf drains a complete patch. Sorting of
            // neighbouring grains responds only to the smaller exposures.
            if constexpr(slope&&!covered)if(k>=13)out.chip=out.chip+chip.h*signal;
            if constexpr(slope){
                auto gradient=[&](Shape<F> q){
                    return X*q.x+Y*q.y+Z*q.z+prev*(.375f*q.x-.3125f*q.y+.25f*q.z);
                };
                if constexpr(!covered)out.gradient=out.gradient+gradient(chip)*signal;
                if(id==0&&(k==12||k==13)){const F t=sat(.62f-1.25f*low);out.gradient=out.gradient+gradient(stone)*yield-lowWay*(stone.h*tall(k)*there*(6.f*1.25f*t*(1.f-t)));}
                prev=gradient(next);if(k<13)lowWay=lowWay+prev*(k==11?.9f:.6f);
            }
        }
    };
    if(id==0&&!any(share>0.f)){
        if(any(foot<.75f*float(wavelength[12])))fragments(std::true_type{});
    }else fragments(std::false_type{});
    if(frozen){
        auto coat=winter<slope>(origin,p,foot,q,up+p*1.e-7f);
        // Keep saturated ice and snow-free grains exactly unchanged when
        // a neighbouring ray crosses the edge of the snow field.
        auto cover=[&](F old,F now){
            return sel(q.seal<1.f,sel(q.seal>0.f,mix(old,now,q.seal),old),now);
        };
        out.h=cover(out.h,coat.h);
        if constexpr(slope){
            out.gradient=V(cover(out.gradient.x,coat.gradient.x),cover(out.gradient.y,coat.gradient.y),cover(out.gradient.z,coat.gradient.z));
            out.chip=cover(out.chip,coat.chip);
        }
    }
    if(id==2){
        if constexpr(slope)out.gradient=out.gradient*(1.f-saved.old)-saved.gradient*out.h;
        out.h=out.h*(1.f-saved.old);
        if constexpr(slope)out.chip=out.chip*(1.f-saved.old);
    }
    return out;
}
}
