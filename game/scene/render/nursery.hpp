#pragma once
// Included from fields.hpp after the double-precision watershed sampler.
// Match the same geological recurrence and preserve scalar summation order
// within each site. Sites in the pinned watershed retain the scalar path.
namespace nursery {
using D=hydro::bulk::D;
using Q=hydro::bulk::Q;
using S=hydro::bulk::S;
using Grid=hydro::section::Row<D,Q,S>;
constexpr int lanes=Grid::lanes;
using Float=float __attribute__((vector_size(lanes*4)));
using Long=int64_t __attribute__((vector_size(lanes*8)));
inline Float narrow(D x){return __builtin_convertvector(x,Float);}
inline D magnitude(D x){return x<0.?-x:x;}
struct Sample{D h,u,v,w;};
struct Roots{
    // The snow seal in jointbed::anchors also consumes the local chip
    // height at k=13, including when a full seed batch supplies the bed.
    Float dx[10],dy[10],dz[10],origin[octaves],base[3];      // base: the smooth value of bands 11, 12 and 8, without their steps
    D bed,plate,ridge,summit,apron,weathering;

    // The local unit cube is small enough for 32-bit lattice arithmetic
    // except for the two finest bands. Match the scalar int64_t conversion
    // before reduction modulo 2^32 on those high-frequency bands.
    static Q code(D q,int k){
        if(k<15)return Grid::codes(q);
        Long direct=__builtin_convertvector(q,Long);
        return (Q)__builtin_convertvector(direct,S);
    }
    static Sample ridgeField(Q seed,D x,D y,D z,bool continental){
        D value{},weight{},gx{},gy{},gz{},du{},dv{},dw{};
        auto radial=[&](Q key,D x,D y,D z){
            Q q=(key^(key>>16))*0x7feb352du;
            q=(q^(q>>15))*0x846ca68bu;q=q^(q>>16);
            auto at=[&](int n){return (__builtin_convertvector((q>>n)&255u,D)-127.5)*(1./128);};
            D h=(.5-x*x)-(y*y+z*z);
            D a=h>0.?h:D{},f=a*a;
            D i=.91*at(8),j=.91*at(16),k=.91*at(24);
            D p=.71*at(0)+x*i+y*j+z*k;
            value+=p*f;weight+=f;
            D u=(-4.*a)*x,v=(-4.*a)*y,w=(-4.*a)*z;
            du=du+u*p+f*i;dv=dv+v*p+f*j;dw=dw+w*p+f*k;
            gx+=u;gy+=v;gz+=w;
        };
        auto pair=[&](Q key,D x,D y,D z){
            radial(key,x,y,z);
            D a=magnitude(x),b=magnitude(y),c=magnitude(z);
            auto fx=(a>b)&(a>c),fy=(b>c)&~fx;
            D dx=fx?(x<0.?-1.:1.):0.;
            D dy=fy?(y<0.?-1.:1.):0.;
            D dz=(fx|fy)?0.:(z<0.?-1.:1.);
            key+=Grid::codes(dx)*pitchX+Grid::codes(dy)*pitchY+Grid::codes(dz)*pitchZ;
            radial(key,x-dx,y-dy,z-dz);
        };
        D i=x>.5?1.:0.,j=y>.5?1.:0.,k=z>.5?1.:0.;
        pair(seed+Grid::codes(i)*pitchX+Grid::codes(j)*pitchY+Grid::codes(k)*pitchZ,x-i,y-j,z-k);
        pair(seed+0x68281ff5u,x-.5,y-.5,z-.5);
        D inv=1./weight,v=value*inv;
        D h,scale;
        if(continental){h=.0887+.434*v;scale=inv*.434;}
        else{
            D u=v-.098,s=Grid::root4(u*u+.0016);
            h=.328+.455*v-.887*s;
            scale=inv*(.455-.887*u/s);
        }
        return {h,(du-v*gx)*scale,(dv-v*gy)*scale,(dw-v*gz)*scale};
    }
    static Sample slopeField(Q seed,D x,D y,D z,int k,Float* tint=nullptr){
        if(k==2||types[0][k]==5)return ridgeField(seed,x,y,z,k==2);
        D a=Grid::hash(seed),b=Grid::hash(seed+pitchX),c=Grid::hash(seed+pitchY),d=Grid::hash(seed+pitchX+pitchY);
        seed+=pitchZ;
        D e=Grid::hash(seed),f=Grid::hash(seed+pitchX),g=Grid::hash(seed+pitchY),h=Grid::hash(seed+pitchX+pitchY);
        D u=Grid::cubic(x),v=Grid::cubic(y),w=Grid::cubic(z);
        D p0=a+(b-a)*u,q0=c+(d-c)*u,p1=e+(f-e)*u,q1=g+(h-g)*u;
        D h0=p0+(q0-p0)*v,h1=p1+(q1-p1)*v;
        D val=h0+(h1-h0)*w;
        if(tint)*tint=narrow(val);
        D a0=(b-a)+(d-c-(b-a))*v,a1=(f-e)+(h-g-(f-e))*v;
        D du=6.*x*(1.-x)*(a0+(a1-a0)*w);
        D dv=6.*y*(1.-y)*((q0-p0)+(q1-p1-(q0-p0))*w);
        D dw=6.*z*(1.-z)*(h1-h0);
        D result=val,gain=D{}+1.;
        if(types[0][k]==1){
            D r=Grid::root4(val*val+.0025);
            result=.53-1.42*r;gain=-1.42*val/r;
        }else if(types[0][k]==7){
            D q=val*3.1,f=q-Grid::floor4(q),t=Grid::limit4((f-.281)*2.21);
            result=val+.221*(Grid::cubic(t)-f);
            gain=1.+.221*3.1*(2.21*6.*t*(1.-t)-1.);
        }else if(types[0][k]==8){
            D r=Grid::root4(val*val+.0009);
            result=.68*val-.54*r+.14;
            gain=.68-.54*val/r;
        }
        return {result,gain*du,gain*dv,gain*dw};
    }
    static D elevation(Q seed,D x,D y,D z,int kind,bool block=false,Float* tint=nullptr){
        if(kind==3){
            D a=Grid::hash(seed),b=Grid::hash(seed+pitchX),c=Grid::hash(seed+pitchY),d=Grid::hash(seed+pitchX+pitchY);
            D s=5.29+1.91*d;
            D dx=(x-.5-.17*a)*s,dy=(y-.5-.17*b)*s,dz=(z-.5-.17*c)*s;
            if(block){
                D out{};
                for(int l=0;l<lanes;l++)out[l]=boulder::value<false,double>(uint32_t(seed[l]),a[l],b[l],c[l],x[l],y[l],z[l]).h;
                return out;
            }
            D p0=.63*dx+.79*dy-.32*dz,p1=.71*dz-.47*dx+.21*dy;
            D facet=.29*magnitude(p0)+.18*magnitude(p1);
            D q=Grid::limit4(1.-dx*dx-dy*dy-dz*dz-facet);
            return q*(1.54-.54*q)*(.71-.29*d);
        }
        D value=Grid::lattice(seed,x,y,z);
        if(tint)*tint=narrow(value);
        if(kind==2){
            D p=x+.39*value,t=p-Grid::floor4(p+.5);
            D e=t*(8.-16.*magnitude(t)),r=e*(.775+.225*magnitude(e));
            return .183*r+.817*value;
        }
        if(kind==7){
            D q=value*3.1,f=q-Grid::floor4(q);
            return value+.221*(Grid::cubic(Grid::limit4((f-.281)*2.21))-f);
        }
        if(kind==1)return .53-1.42*Grid::root4(value*value+.0025);
        return value;
    }
    __attribute__((noinline)) void solve(D x,D y,D z){
        constexpr double R=planets[0][0]*1.e6;
        D scale=R/Grid::root4(x*x+y*y+z*z);
        x*=scale;y*=scale;z*=scale;
        D warp{};
        plate=ridge=summit=apron=D{};
        bed=D{}+planets[0][1];
        Float pu{},pv{},pw{};
        for(int k=0;k<octaves;k++){
            const auto& b=basis[k];
            const double w=wavelength[k]<0?-wavelength[k]*R:wavelength[k];
            D u=(x*b[0]+y*b[1]+z*b[2])/w+.391*warp;
            D v=(x*b[3]+y*b[4]+z*b[5])/w-.277*warp;
            D l=(x*b[6]+y*b[7]+z*b[8])/w+.197*warp;
            D i=Grid::floor4(u),j=Grid::floor4(v),m=Grid::floor4(l);
            Q seed=code(i,k)*pitchX+code(j,k)*pitchY+code(m,k)*pitchZ+
                   uint32_t(int(planets[0][3])+k*231)*0x29184e6du;
            if(k<10){
                Sample s=slopeField(seed,u-i,v-j,l-m,k,k==8?base+2:nullptr);
                warp=s.h;
                auto slope=[&](int a){return narrow((b[a]*s.u+b[a+3]*s.v+b[a+6]*s.w)*height[k]/w);};
                Float coupling=narrow((s.u*.391-s.v*.277+s.w*.197)*height[k]);
                dx[k]=slope(0)+coupling*pu;
                dy[k]=slope(1)+coupling*pv;
                dz[k]=slope(2)+coupling*pw;
                pu=dx[k]/float(height[k]);pv=dy[k]/float(height[k]);pw=dz[k]/float(height[k]);
            }else warp=elevation(seed,u-i,v-j,l-m,types[0][k],k==10,(k==11||k==12)?base+(k-11):nullptr);
            if(k==10&&clearing::plan.mask){
                for(int l=0;l<lanes;l++)
                    if(warp[l]>0.&&clearing::plan.has(int(i[l]),int(j[l]),int(m[l])))warp[l]=0.;
            }
            if(k==9)weathering=warp*height[k];
            if(k<14||jointbed::landForms)origin[k]=narrow(warp);
            bed+=warp*height[k];
            if(k<4)plate+=warp*basinWeight[k];
            if(k>=3&&k<=6)ridge+=warp*height[k];
            if(k==5)summit=ridge;
            if(k>=7&&k<=8&&plates::pelagos().bed)apron+=warp*height[k];
        }
    }
    void restore(int lane,Stratum* layers)const{
        for(int k=0;k<10;k++)layers[k].gradient={dx[k][lane],dy[k][lane],dz[k][lane]};
        for(int k=10;k<octaves;k++)layers[k].gradient={};      // as Stratum::setup leaves them for a root: the shore sums the slopes of all bands
        for(int k=5;k<(jointbed::landForms?octaves:14);k++)layers[k].origin=origin[k][lane];      // 5: the shore asks how hard the rock is
        layers[11].originTint=base[0][lane];layers[12].originTint=base[1][lane];layers[8].originTint=base[2][lane];
    }
};
static_assert([](){
    constexpr int bands[]={0,0,1,0,5,5,1,8,7,0,3,2,7,3,0,1,0};
    for(int k=0;k<octaves;k++)if(bands[k]!=types[0][k])return false;
    return wavelength[14]>.006&&wavelength[9]>=30&&wavelength[10]<30;
}());
} // namespace nursery
