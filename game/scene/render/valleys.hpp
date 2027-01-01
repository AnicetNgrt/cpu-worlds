#pragma once
#include "simd.hpp"
#include "ranges.hpp"
#include "valley-file.hpp"
// Solved valleys and mountains over all of Pelagos, PERI_VALLEYS: metres added to the older land, in cells of about a kilometre
// (valley-file.hpp has the format, planets/live/valleys.cpp makes the file). The finer rules of the ground lie on top and follow
// the slope of the new land. 0 on the sea, on lakes and big rivers and on the ground of places.
// A function of the point and of the width of the ray alone, one shape from orbit to the foot.
namespace peri::valleys {
using File=cw::live::Relief;
inline const File active=[]{
    File f;const char* path=std::getenv("PERI_VALLEYS");if(!path||!*path)return f;
    size_t bytes=0;const uint32_t* at=ranges::Map::open(path,bytes);
    if(!plates::active.header||!f.open(at,bytes,plates::active.header->check)||f.head->tiles>0x7fffffffu/(File::WIDE*File::WIDE))throw std::runtime_error("PERI_VALLEYS does not fit the land");
    return f;
}();
inline bool on(){return active.head;}
inline double height(double x,double y,double z){const double p[3]={x,y,z};return on()?active.add(p,0):0.;}
// Does new land stand anywhere on a square this wide?
inline bool stands(double x,double y,double z,double width){
    if(!on())return false;
    const double p[3]={x,y,z};int k=0;for(double c=M_PI/2*1.e7/(256<<active.head->level);c<width&&k+1<int(active.head->levels);c*=2)k++;
    return active.add(p,k)!=0.;
}
// atan2 for d>=0, exact near 0
inline F angle(F n,F d){
    const F a=absF(n);const auto steep=a>d;const F t=sel(steep,d,a)/hi(sel(steep,a,d),1.e-20f),s=t*t;
    F r=.00282363896f;for(float c:{-.0159569029f,.0425049886f,-.0748900920f,.106347933f,-.142027363f,.199926957f,-.333331019f})r=r*s+c;
    r=r*s*t+t;r=sel(steep,1.57079633f-r,r);return sel(n<0.f,0.f-r,r);
}
// One eye and the packets of rays around it. On every face of the cube angles are taken from the point of the face nearest to the eye,
// so that small distances stay exact.
struct Origin {
    static constexpr int LEVELS=9,LANES=sizeof(F)/4;
    struct Axis {Vec a,b;float n,d,west,east;float whole[LEVELS],part[LEVELS];};
    Axis axis[6][2];Vec centre{};double rise=0;float own=0.f,reference=0.f;Vec tilt{};
    void init(double x,double y,double z){
        rise=0;own=reference=0.f;tilt={0.f,0.f,0.f};if(!on())return;
        const double r=1/std::sqrt(x*x+y*y+z*z),c[3]={x*r,y*r,z*r};centre={float(c[0]),float(c[1]),float(c[2])};
        for(int f=0;f<6;f++)for(int k=0;k<2;k++){
            const double* n=File::N[f];const double* u=k?File::V[f]:File::U[f];Axis& q=axis[f][k];
            double up=0,side=0;for(int j=0;j<3;j++)up+=c[j]*n[j],side+=c[j]*u[j];
            const double t=up>0?std::clamp(side/up,-1.,1.):0.;double a[3],b[3];for(int j=0;j<3;j++)a[j]=(u[j]-t*n[j])*1.e-7,b[j]=(n[j]+t*u[j])*1.e-7;
            q.a={float(a[0]),float(a[1]),float(a[2])};q.b={float(b[0]),float(b[1]),float(b[2])};q.n=float(side-t*up);q.d=float(up+t*side);
            const double at=(std::atan(t)*(4/M_PI)+1)/2;q.west=float(at*(M_PI/2));q.east=float((1-at)*(M_PI/2));
            for(int l=0;l<int(active.head->levels);l++){const double w=at*double(256<<(int(active.head->level)-l))-.5;q.whole[l]=float(std::floor(w));q.part[l]=float(w-std::floor(w));}
        }
        rise=height(x,y,z);reference=float(std::floor(rise/active.head->unit));own=float(double(reference)*active.head->unit-rise);
        F h(0.f);V slope(0.f);add<true>(V(0.f),F(0.f),h,slope);
        const auto one=[](F v){alignas(64) float t[LANES];__builtin_memcpy(t,&v.v,sizeof(F));return t[0];};tilt={one(slope.x),one(slope.y),one(slope.z)};
    }
    // One level on one face, in steps of the file from the eye's height; du dv: slope for each cell. Where no tile is, the change is 0.
    template<bool grad> F level(int face,int l,F a,F b,F& du,F& dv)const{
        using R=ranges::Origin;constexpr float SIDE=File::SIDE;
        const int n=256<<(int(active.head->level)-l),t=n/File::SIDE;const Axis &u=axis[face][0],&v=axis[face][1];const float scale=float(n*(2/M_PI));
        const F x=a*scale+u.part[l],y=b*scale+v.part[l],i=floorF(x),j=floorF(y),s=x-i,w=y-j;
        const F X=hi(-1.f,lo(float(n-1),i+u.whole[l])),Y=hi(-1.f,lo(float(n-1),j+v.whole[l])),tx=floorF(hi(0.f,X)*(1.f/SIDE)),ty=floorF(hi(0.f,Y)*(1.f/SIDE));
        const I tile=_mm512_castps_si512(R::table(reinterpret_cast<const float*>(active.index[l]),toI((float(face*t)+ty)*float(t)+tx)).v);const F live=mask(F(1.f),toF(tile)>.5f);
        if(!any(live>0.f)){if constexpr(grad)du=dv=0.f;return F(-reference);}
        I at=addi(muli(toI(hi(0.f,toF(tile)-1.f)),File::WIDE*File::WIDE),toI((Y-ty*SIDE+float(File::BORDER-1))*float(File::WIDE)+(X-tx*SIDE+float(File::BORDER-1))));
        const F s1=1.f-s,w1=1.f-w;
        F wx[4]={s1*s1*s1*(1.f/6),(4.f-6.f*s*s+3.f*s*s*s)*(1.f/6),0,s*s*s*(1.f/6)};wx[2]=1.f-wx[0]-wx[1]-wx[3];
        F wy[4]={w1*w1*w1*(1.f/6),(4.f-6.f*w*w+3.f*w*w*w)*(1.f/6),0,w*w*w*(1.f/6)};wy[2]=1.f-wy[0]-wy[1]-wy[3];
        F dx[4],dy[4];if constexpr(grad){dx[0]=-.5f*s1*s1;dx[3]=.5f*s*s;dx[1]=1.5f*s*s-2.f*s;dx[2]=0.f-dx[0]-dx[1]-dx[3];dy[0]=-.5f*w1*w1;dy[3]=.5f*w*w;dy[1]=1.5f*w*w-2.f*w;dy[2]=0.f-dy[0]-dy[1]-dy[3];}
        F h=0,hu=0,hv=0;
        // A close group of rays often fits in one spline patch. The
        // first tile also backs missing tiles, so check live separately.
#ifdef __AVX512F__
        const int start=_mm_cvtsi128_si32(_mm512_castsi512_si128(at));
        if(all(live>0.f)&&all(_mm512_cmpeq_epi32_mask(at,ivec(start)))){
            for(int m=0;m<4;m++){
                const auto* rowData=active.data+start+m*File::WIDE;
                F row=0,slope=0;
                for(int k=0;k<4;k++){
                    const F c=float(rowData[k])-reference;
                    row=row+wx[k]*c;if constexpr(grad)slope=slope+dx[k]*c;
                }
                h=h+wy[m]*row;if constexpr(grad){hu=hu+wy[m]*slope;hv=hv+dy[m]*row;}
            }
        }else
#endif
        for(int m=0;m<4;m++){
            I four[4];R::words(active.data,at,four[0],four[1]);R::words(active.data,addi(at,ivec(2)),four[2],four[3]);F row=0,slope=0;
            for(int k=0;k<4;k++){const F c=toF(four[k])*live-reference;row=row+wx[k]*c;if constexpr(grad)slope=slope+dx[k]*c;}
            h=h+wy[m]*row;if constexpr(grad){hu=hu+wy[m]*slope;hv=hv+dy[m]*row;}
            at=addi(at,ivec(File::WIDE));
        }
        if constexpr(grad){du=hu*scale;dv=hv*scale;}
        return h;
    }
    // Change of height from the eye's foot to p, and its slope.
    template<bool grad> void add(V p,F footprint,F& layer,V& slope)const{
        const V d=V(centre)+p*1.e-7f,m=absV(d);const Mask isx=(m.x>m.y-1.e-20f)&(m.x>m.z-1.e-20f),isy=m.y>m.z-1.e-20f;      // as in the file's own reader: x before y before z
        const F face=sel(isx,sel(d.x>0.f,F(0.f),F(1.f)),sel(isy,sel(d.y>0.f,F(2.f),F(3.f)),sel(d.z>0.f,F(4.f),F(5.f))));
        const float top=float(active.head->levels-1),fine=float((256<<active.head->level)*(1.25*2/M_PI*1.e-7));
        // Between two levels both are mixed: the mean is as wide as the ray.
        F l=0.f,part=0.f;const F wide=footprint*fine;
        const bool coarse=any(wide>1.f);
        if(coarse){F r=hi(1.f,wide),e=0.f;for(int z=0;z<int(top);z++){const auto big=r>1.9999999f;r=sel(big,r*.5f,r);e=sel(big,e+1.f,e);}l=e;part=sel(e>top-.5f,F(0.f),lo(1.f,r-1.f));}
        F h(0.f);V g(0.f);
        for(int f=0;f<6;f++){
            const F here=mask(F(1.f),absF(face-float(f))<.5f);if(!any(here>0.f))continue;
            const Axis &u=axis[f][0],&v=axis[f][1];
            const F nu=dot(p,V(u.a))+u.n,cu=dot(p,V(u.b))+u.d,nv=dot(p,V(v.a))+v.n,cv=dot(p,V(v.b))+v.d,a=angle(nu,cu),b=angle(nv,cv);
            // Same change of coordinates as File::add. Measure the distance from the eye's
            // reference angle so a step of a metre across a face stays exact.
            const F dx=lo(u.west+a,u.east-a),dy=lo(v.west+b,v.east-b);
            const float width=float((M_PI/4)/(256<<active.head->level));
            const bool edge=any((here>0.f)&(lo(dx,dy)<width));
            F A=a,B=b,au(1.f),av(0.f),bu(0.f),bv(1.f);
            if(edge){
                const auto component=[&](const double* q){return d.x*float(q[0])+d.y*float(q[1])+d.z*float(q[2]);};
                const F n=component(File::N[f]),x=component(File::U[f]),y=component(File::V[f]);
                const F ia=1.f/hi(n*n+x*x,1.e-20f),ib=1.f/hi(n*n+y*y,1.e-20f),fa=n*x*ia,fb=n*y*ib;
                const F sx=hi(0.f,1.f-dx*(1.f/width)),sy=hi(0.f,1.f-dy*(1.f/width));
                const F ex=dx*sx*sx,ey=dy*sy*sy;
                A=a+fa*ey;B=b+fb*ex;
                if constexpr(grad){
                    au=1.f+(n*n-x*x)*ia*ey;bv=1.f+(n*n-y*y)*ib*ex;
                    av=fa*sy*(3.f*sy-2.f)*sel(y>0.f,-1.f,1.f);
                    bu=fb*sx*(3.f*sx-2.f)*sel(x>0.f,-1.f,1.f);
                }
            }
            F hu(0.f),hv(0.f);
            // At ground level only the finest map contributes.
            if(!coarse){
                F du,dv;h=h+here*level<grad>(f,0,A,B,du,dv);
                if constexpr(grad){hu=here*du;hv=here*dv;}
            }else for(int k=0;k<int(active.head->levels);k++){
                const F w=here*(mask(1.f-part,absF(l-float(k))<.5f)+mask(part,absF(l-float(k-1))<.5f));if(!any(w>0.f))continue;
                F du,dv;h=h+w*level<grad>(f,k,A,B,du,dv);if constexpr(grad){hu=hu+w*du;hv=hv+w*dv;}
            }
            if constexpr(grad)if(edge){const F da=hu*au+hv*bu;hv=hv*bv+hu*av;hu=da;}
            if constexpr(grad){hu=hu/hi(nu*nu+cu*cu,1.e-20f);hv=hv/hi(nv*nv+cv*cv,1.e-20f);g=g+(V(u.a)*cu-V(u.b)*nu)*hu+(V(v.a)*cv-V(v.b)*nv)*hv;}
        }
        layer=layer+(h*active.head->unit+own);if constexpr(grad)slope=slope+g*active.head->unit;
    }
};
}
