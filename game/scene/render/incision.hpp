// Within peri::geo::fan. A material-space height displacement from
// regional, ridge and gully scale runoff. Absolute integer addresses stay
// independent of small camera rotations, views and world time.
#include "incision-store.hpp"
namespace incision {
struct Port {
    Vec to{};
    float radius=0;
    double taper=1;
    double init(double x,double y,double z){
        constexpr double sites[][3]={
            {-5952848.,6133399.,5190859.},
            {-8572008.,1255391.,4994463.}
        };
        double best=1.e30;
        for(auto& site:sites){
            double a=x-site[0],b=y-site[1],c=z-site[2];
            double d=a*a+b*b+c*c;
            if(d<best){best=d;to={float(a),float(b),float(c)};}
        }
        double t=std::clamp((best-4096.*4096.)/(11600.*11600.-4096.*4096.),0.,1.);
        double gap=std::max(0.,std::sqrt(best)-11604.);
        radius=float(gap*gap);
        return taper=t*t*(3.-2.*t);
    }
    template<bool grad> inline F weight(V dp,F mass,V& dm)const{
        if(radius>0&&!any(dot(dp,dp)>radius))return mass;
        constexpr float inv=1.f/(11600.f*11600.f-4096.f*4096.f);
        V v=V(to)+dp;
        F t=sat((dot(v,v)-4096.f*4096.f)*inv);
        F a=ease(t);
        if constexpr(grad)dm=dm*a+v*(12.f*inv*t*(1-t)*mass);
        return mass*a;
    }
};
// Integrate each eroded chart over footprints twice as wide as its
// child texels. Coordinates below are cell centered. The wrap is the
// physical mass boundary of the erosion solve. A separable [1 3 3 1]
// kernel keeps the mean of every complete level and avoids box aliasing.
// Regenerate monotone derivatives from the filtered heights, including
// the last/first seam. The original, contact-resolution chart stays
// mapped in place and serves all sub-texel queries.
struct ErosionPyramid {
    int width=0,levels=0,stride=0;
    uint32_t first[16]{};
    std::vector<uint32_t> table;
    explicit ErosionPyramid(const Map& map){
        if(!map.header)return;
        width=map.header->n;
        for(int n=width>>1;n;n>>=1){
            first[++levels]=stride;
            stride+=(n+1)*(n+1);
        }
        table.resize(3*stride);
        auto value=[](uint32_t word){return int32_t(word<<20)>>20;};
        auto slope=[](int l,int r){
            if(l*r<=0)return 0;
            const int a=std::abs(l),b=std::abs(r);
            const int q=std::min(511,(2*a*b+(a+b)/2)/(a+b));
            return l>0?q:-q;
        };
        for(unsigned sheet=0;sheet<3;++sheet){
            const auto* src=map.words+map.header->cells*sheet;
            for(int level=1;level<=levels;++level){
                const int n=width>>level,m=2*n-1;
                auto* dst=table.data()+sheet*stride+first[level];
                for(int y=0;y<n;y++){
                    auto strip=[&](int row,int x){
                        const auto* line=src+(row&m)*(m+2);
                        return value(line[(x-1)&m])+3*value(line[x])+
                               3*value(line[x+1])+value(line[(x+2)&m]);
                    };
                    for(int x=0;x<n;x++){
                        int sum=strip(2*y-1,2*x)+3*strip(2*y,2*x)+3*strip(2*y+1,2*x)+strip(2*y+2,2*x);
                        int h=(sum+(sum<0?31:32))>>6;
                        dst[y*(n+1)+x]=uint32_t(h)&4095u;
                    }
                }
                auto at=[&](int x,int y){return value(dst[(x&(n-1))+(n+1)*(y&(n-1))]);};
                for(int y=0;y<n;y++){
                    for(int x=0;x<n;x++){
                        int c=at(x,y);
                        int dx=slope(c-at(x-1,y),at(x+1,y)-c);
                        int dy=slope(c-at(x,y-1),at(x,y+1)-c);
                        dst[y*(n+1)+x]|=((uint32_t(dx)&1023u)<<12)|(uint32_t(dy)<<22);
                    }
                    dst[y*(n+1)+n]=dst[y*(n+1)];
                }
                std::copy(dst,dst+n+1,dst+n*(n+1));
                src=dst;
            }
        }
    }
};
inline const ErosionPyramid erosion(active);
struct Phase {
    int a=0,b=0;
    float x=0,y=0,base=0,anchor=0,residue=0;
    double du=0,dv=0;
    float centre[4][3];
    double init(double u,double v,int layer){
        const auto* h=active.header;int m=h->n-1,w=h->n+1;
        double i=.88*u-.474*v,j=.474*u+.88*v;
        int p=int(std::floor(i)),q=int(std::floor(j));
        a=p&m;b=q&m;
        i-=p;j-=q;x=float(i);y=float(j);
        auto* chart=active.words+layer*h->cells+a+w*b;
        auto at=[&](int n){
            uint32_t v=chart[n];
            return lithosphere::Knot<double>{double(int32_t(v<<20)>>20),
                   double(int32_t(v<<10)>>22),double(int32_t(v)>>22),0.,0.};
        };
        for(int j=0;j<4;j++){
            auto r=at((j&1)+(j>>1)*w);
            centre[j][0]=float(r.h);centre[j][1]=float(r.x);centre[j][2]=float(r.y);
        }
        auto hxy=lithosphere::hermite<true>(i,j,at(0),at(1),at(w),at(w+1));
        du=(.88*hxy.hx+.474*hxy.hy)/16.;
        dv=(-.474*hxy.hx+.88*hxy.hy)/16.;
        base=float(hxy.h/16.);anchor=float(int(hxy.h));residue=float(hxy.h-anchor);
        return hxy.h/16.;
    }
    // The address and blend are per lane. A frame split or a change
    // in the neighbouring player's view cannot select a different mip.
    template<bool grad> inline F level(F p,F q,int layer,V ux,V vx,V& normal,F inv,I k)const{
        const auto& atlas=erosion;
        F u=(p+(float(a)+.5f))*inv-.5f;
        F v=(q+(float(b)+.5f))*inv-.5f;
        F i=floorF(u),j=floorF(v);
        I n=toI(inv*float(atlas.width));
        I mask=addi(n,ivec(-1)),step=addi(n,ivec(1));
        I x=toI(i)&mask,y=toI(j)&mask;
#ifdef __AVX512F__
        I offset=_mm512_permutexvar_epi32(k,_mm512_loadu_si512(atlas.first));
#else
        I offset=_mm512_i32gather_epi32(reinterpret_cast<const int*>(atlas.first),k,4);
#endif
        I spot=addi(offset,addi(x,_mm512_mullo_epi32(step,y)));
        const auto* base=atlas.table.data()+layer*atlas.stride;
        auto c=lithosphere::CellWords::read(base,spot,addi(spot,step));
        auto field=lithosphere::hermite<grad>(u-i,v-j,unpackSlope(c.a),unpackSlope(c.b),unpackSlope(c.c),unpackSlope(c.d));
        if constexpr(grad)normal=(ux*(.055f*field.hx+.029625f*field.hy)
                                   +vx*(-.029625f*field.hx+.055f*field.hy))*inv;
        return drainage?.0625f*field.h-this->base:.0625f*field.h;
    }
    template<bool grad> inline F filtered(F u,F v,int layer,V ux,V vx,V& normal,F ratio)const{
        if(!any(ratio>1.f))return shape<grad>(u,v,layer,ux,vx,normal);
        F p=x+.88f*u-.474f*v,q=y+.474f*u+.88f*v;
        F target=hi(1.f,lo(float(erosion.width),ratio));
        I bits=shr(_mm512_castps_si512(target.v),23);
        // The clipped scale lies in [1,width]. Its unbiased binary
        // exponent is the lower level, and the inverse scale is an
        // exactly representable power of two in this range.
        I k=_mm512_min_epi32(ivec(erosion.levels-1),addi(bits,ivec(-127)));
        I word=_mm512_slli_epi32(_mm512_sub_epi32(ivec(127),k),23);
        F inv;__builtin_memcpy(&inv.v,&word,sizeof word);
        F w=smooth(1.f,2.f,target*inv);
        V da(0),db(0);
        F loVal=0;
        auto mip=toF(k)>0.f;
        if(!all(mip))loVal=shape<grad>(u,v,layer,ux,vx,da);
        if(any(mip)){
            V dc(0);
            F current=level<grad>(p,q,layer,ux,vx,dc,lo(.5f,inv),_mm512_max_epi32(ivec(1),k));
            loVal=sel(mip,current,loVal);
            if constexpr(grad)da=sel(mip,dc,da);
        }
        F high=level<grad>(p,q,layer,ux,vx,db,.5f*inv,addi(k,ivec(1)));
        if constexpr(grad)normal=mix(da,db,w);
        return mix(loVal,high,w);
    }
    template<bool grad> inline F shape(F u,F v,int layer,V ux,V vx,V& slope)const{
        const auto* h=active.header;
        F p=x+.88f*u-.474f*v,q=y+.474f*u+.88f*v;
        // A ray packet wholly inside the reference material cell reads
        // four identical knots in every lane. Preserve the Hermite order
        // and all per-lane coordinates without an indexed vector gather.
        if(!any((p<0)|(q<0)|(p>.99999994f)|(q>.99999994f))){
            auto knot=[&](int n){
                const auto& r=centre[n];
                return lithosphere::Knot<F>{drainage?r[0]-anchor:r[0],r[1],r[2],0,0};
            };
            auto field=lithosphere::hermite<grad>(p+0.f,q+0.f,knot(0),knot(1),knot(2),knot(3));
            if constexpr(grad)slope=ux*(.055f*field.hx+.029625f*field.hy)
                                   +vx*(-.029625f*field.hx+.055f*field.hy);
            return drainage?.0625f*(field.h-residue):.0625f*field.h;
        }
        F i=floorF(p),j=floorF(q);
        I m=ivec(h->n-1);
        I A=addi(ivec(a),toI(i))&m,B=addi(ivec(b),toI(j))&m;
        int w=h->n+1;
        I spot=addi(A,muli(B,w));
        const auto* base=active.words+h->cells*layer;
        // Preserve the displacement from the current cell's origin.
        // Quantized knots are exact integers here. Apply the fractional
        // residue only after interpolation, while still in cell units.
        auto c=lithosphere::CellWords::read(base,spot,addi(spot,ivec(w)));
        auto knot=[&](I word){
            auto v=unpackSlope(word);
            if(drainage)v.h=v.h-anchor;
            return v;
        };
        auto field=lithosphere::hermite<grad>(p-i,q-j,knot(c.a),knot(c.b),knot(c.c),knot(c.d));
        if constexpr(grad)slope=ux*(.055f*field.hx+.029625f*field.hy)
                                   +vx*(-.029625f*field.hx+.055f*field.hy);
        return drainage?.0625f*(field.h-residue):.0625f*field.h;
    }
};
struct Cartesian {
    Phase relief,flank,floor;
    double init(double x,double y,double z,double hill,double summit,double ridge){
        double east=.797*x-.561*y+.227*z,north=.429*x+.883*y+.184*z,axis=-.304*x-.049*y+.975*z;
        double p=relief.init(-summit/620.-axis/2180.-north/4357.,north/701.32+east/1420.+.00013*ridge,0);
        double a=flank.init(-summit/55.+.000891*axis+.0341*p,
                            east/97.+.00275*ridge+.00515*p+.000913*north,1);
        double b=floor.init((-ridge-.997*a)/12.3+.00472*east-.0126*p,
                            north/25.-.0035*summit+.0712*a-.0381*p,2);
        double t=std::clamp((hill-8047.)/406.,0.,1.);
        return t*t*(3.-2.*t)*(.126*(hill-8047.)+1.65*p+2.26*a+.696*b);
    }
    Vec support(Vec g,Vec mid,Vec rim,double altitude)const{
        if(altitude<=8047.)return g;
        double t=std::clamp((altitude-8047.)/406.,0.,1.),gate=t*t*(3.-2.*t);
        auto part=[&](double slope,double m,double r,double east,double north,double axis){
            double p=relief.du*(-m/620.-axis/2180.-north/4357.)+
                     relief.dv*(north/701.32+east/1420.+.00013*r);
            double a=flank.du*(-m/55.+.000891*axis+.0341*p)+
                     flank.dv*(east/97.+.00275*r+.00515*p+.000913*north);
            double b=floor.du*((-r-.997*a)/12.3+.00472*east-.0126*p)+
                     floor.dv*(north/25.-.0035*m+.0712*a-.0381*p);
            return float(slope+gate*(.126*slope+1.65*p+2.26*a+.696*b));
        };
        return {part(g.x,mid.x,rim.x,.797,.429,-.304),part(g.y,mid.y,rim.y,-.561,.883,-.049),
                part(g.z,mid.z,rim.z,.227,.184,.975)};
    }
    template<bool grad> inline F change(F h,V dp,F footprint,F mid,F rim,V gm,V gr,V normal,V& slope)const{
        F t=sat(h*(1.f/406)),mask=ease(t);
        F p=0,a=0,b=0;
        V gp(0),ga(0),gb(0);
        constexpr float cell[3]={766.00f,96.00f,24.00f};
        {
            V E(.797f,-.561f,.227f),N(.429f,.883f,.184f),T(-.304f,-.049f,.975f);
            F east=dot(E,dp),north=dot(N,dp),axis=dot(T,dp);
            V u(0),v(0);
            if constexpr(grad){
                u=gm*(-1.f/620)-T*(1.f/2180)-N*(1.f/4357);
                v=N*(1.f/701.32f)+E*(1.f/1420)+gr*.00013f;
            }
            p=relief.filtered<grad>(-mid*(1.f/620)-axis*(1.f/2180)-north*(1.f/4357),
                                 north*(1.f/701.32f)+east*(1.f/1420)+.00013f*rim,0,u,v,gp,footprint*(1.f/cell[0]));
            {
                F d=p-relief.base;
                if constexpr(grad){
                    u=gm*(-1.f/55)+T*.000891f+gp*.0341f;
                    v=E*(1.f/97)+gr*.00275f+gp*.00515f+N*.000913f;
                }
                a=flank.filtered<grad>(-mid*(1.f/55)+.000891f*axis+.0341f*d,
                                    east*(1.f/97)+.00275f*rim+.00515f*d+.000913f*north,1,u,v,ga,footprint*(1.f/cell[1]));
                {
                    F f=a-flank.base;
                    if constexpr(grad){
                        u=(-gr-ga*.997f)*(1.f/12.3f)+E*.00472f-gp*.0126f;
                        v=N*(1.f/25)-gm*.0035f+ga*.0712f-gp*.0381f;
                    }
                    b=floor.filtered<grad>((-rim-.997f*f)*(1.f/12.3f)+.00472f*east-.0126f*d,
                                        north*(1.f/25)-.0035f*mid+.0712f*f-.0381f*d,2,u,v,gb,footprint*(1.f/cell[2]));
                }
            }
        }
        F profile=.126f*h+1.65f*p+2.26f*a+.696f*b;
        if constexpr(grad){
            F gate=(6.f/406.f)*t*(1.f-t);
            slope=normal*(gate*profile+.126f*mask)+gp*(1.65f*mask)+ga*(2.26f*mask)+gb*(.696f*mask);
        }
        return mask*profile;
    }
};
// One orthogonal material projection. Addresses, derivatives and
// chart mip phases all use the same local east/north coordinates.
// Scale the integrated fluvial, side slope and gully responses from
// cell-space into metres. Coarse mountains contain the largest relief.
inline const double divideGain=drainage?11.2:1.65;
inline const double slopeGain=drainage?5.72:2.26;
inline const double gullyGain=drainage?1.817:.696;
struct Facet {
    Phase relief,flank,floor;
    double raw=0.;
    double init(double e,double n,double mid,double rim,int face){
        double p=relief.init(e*0.001289817232376-n*0.000201044386423-mid*0.001713215797553+359.78934*face,
                            e*0.000201044386423+n*0.001289817232376+rim*0.001163817305272+856.15934*face,0);
        double a=flank.init(-e*0.006552083333333+n*0.00809375-mid*0.00426556285265+p*0.0826608+751.25934*face,
                            e*0.00809375+n*0.006552083333333+rim*0.002614933215059+p*0.048402+1247.62934*face,1);
        double b=floor.init(e*0.0305+n*0.028375-rim*0.007674559805707+p*0.034393-a*0.0384+1142.72934*face,
                            -e*0.028375+n*0.0305-mid*0.005734712857475-p*0.036494+a*0.0259668+1639.09934*face,2);
        return raw=p*divideGain+a*slopeGain+b*gullyGain;
    }
    inline double partial(double E,double N,double gm,double gr)const{
        double gp=relief.du*(E*0.001289817232376-N*0.000201044386423-gm*0.001713215797553)
                 +relief.dv*(E*0.000201044386423+N*0.001289817232376+gr*0.001163817305272);
        double ga=flank.du*(-E*0.006552083333333+N*0.00809375-gm*0.00426556285265+gp*0.0826608)
                 +flank.dv*(E*0.00809375+N*0.006552083333333+gr*0.002614933215059+gp*0.048402);
        double gb=floor.du*(E*0.0305+N*0.028375-gr*0.007674559805707+gp*0.034393-ga*0.0384)
                 +floor.dv*(-E*0.028375+N*0.0305-gm*0.005734712857475-gp*0.036494+ga*0.0259668);
        return gp*divideGain+ga*slopeGain+gb*gullyGain;
    }
    template<bool grad> inline F change(F e,F n,F footprint,F mid,F rim,
                                V E,V N,V gm,V gr,V& normal)const{
        V gp(0),ga(0),gb(0),u(0),v(0);
        if constexpr(grad){
            u=E*0.001289817232376f-N*0.000201044386423f-gm*0.001713215797553f;
            v=E*0.000201044386423f+N*0.001289817232376f+gr*0.001163817305272f;
        }
        F p=relief.filtered<grad>(e*0.001289817232376f-n*0.000201044386423f-mid*0.001713215797553f,
                            e*0.000201044386423f+n*0.001289817232376f+rim*0.001163817305272f,0,u,v,gp,footprint*(1.f/766));
        F p0=p; if(!drainage)p=p-relief.base;
        if constexpr(grad){
            u=-E*0.006552083333333f+N*0.00809375f-gm*0.00426556285265f+gp*0.0826608f;
            v=E*0.00809375f+N*0.006552083333333f+gr*0.002614933215059f+gp*0.048402f;
        }
        F a=flank.filtered<grad>(-e*0.006552083333333f+n*0.00809375f-mid*0.00426556285265f+p*0.0826608f,
                            e*0.00809375f+n*0.006552083333333f+rim*0.002614933215059f+p*0.048402f,1,u,v,ga,footprint*(1.f/96));
        F a0=a; if(!drainage)a=a-flank.base;
        if constexpr(grad){
            u=E*0.0305f+N*0.028375f-gr*0.007674559805707f+gp*0.034393f-ga*0.0384f;
            v=-E*0.028375f+N*0.0305f-gm*0.005734712857475f-gp*0.036494f+ga*0.0259668f;
        }
        F b=floor.filtered<grad>(e*0.0305f+n*0.028375f-rim*0.007674559805707f+p*0.034393f-a*0.0384f,
                            -e*0.028375f+n*0.0305f-mid*0.005734712857475f-p*0.036494f+a*0.0259668f,2,u,v,gb,footprint*(1.f/24));
        if constexpr(grad)normal=gp*float(divideGain)+ga*float(slopeGain)+gb*float(gullyGain);
        return p0*float(divideGain)+a0*float(slopeGain)+b*float(gullyGain);
    }
};
// The planet cannot be covered with one unbroken, nonsingular plane.
// Project onto the two shortest components in an orthonormal frame.
// Adjacent projections overlap through C1 windows. The sum of squared
// weights is one, retaining relief energy at every great-circle join.
// Port and legacy-height protection are applied after this operation.
// Limit the amount of rock that can be incised by material available
// above the coastal shelf. The profile joins it with zero height and
// zero slope. Its vertical derivative remains positive after including
// the parent height and it cannot cut a false connection to sea level.
struct RockBudget {
    static constexpr double uplift=0.364,band=135.,protect=1.11;
    double height,base,weight,reference;
    RockBudget(double head,double profile){
        const double h=std::max(0.,head),gate=h/(h+band);
        const double area=h*h+64.,guard=protect*profile;
        const double inv=1./std::sqrt(area+guard*guard);reference=inv;
        const double signal=profile*inv;
        height=h*gate*(uplift+signal);
        base=gate*((2.-gate)*(uplift+signal)-h*h*inv*inv*signal);
        weight=h*gate*area*inv*inv*inv;
    }
};
// Residual variance of the coupled relief, flank and floor after
// filtering. 65,536 equal-solid-angle highland samples of PGE model
// 22001, before the local rock budget. Includes shear between bands,
// projections onto the planet tangent and cross-terms from warping.
// Each tabulated octave doubles the physical width of a 24 m cell.
struct Unresolved {
    inline static constexpr float height2[]={
        0.f,33.4238f,186.1145f,1158.675f,3929.787f,10722.966f,25875.15f,48846.08f,
        79640.11f,131031.88f,194750.58f,236022.60f,252421.72f,257434.88f,258744.28f,258985.85f};
    inline static constexpr float grade2[]={
        0.f,.019041576f,.032150804f,.065848865f,.098610393f,.128102902f,.149591686f,.161245926f,
        .165234839f,.166930425f,.167801267f,.168015777f,.168041456f,.168043905f,.168044059f,.168044068f};
    static inline void transport(Missing& missing,F width,F gain,F response){
        // The incoming spectrum mixes geological and weathering detail.
        // Use the mean of the uplifted and unaffected variances. Applying
        // the squared Jacobian to all bands overestimated highland RMS
        // slope by ~12% against 25 subpixel samples per footprint.
        F transfer=1.f+.5f*gain*(2.f+gain);
        missing.slope=missing.slope*transfer;
        missing.height=missing.height*transfer;
        if(!any(width>24.f))return;
        F ratio=lo(32768.f,hi(1.f,width*(1.f/24.f)));
        F octave=lo(14.f,toF(shr(_mm512_castps_si512(ratio.v),23))-127.f);
        I bits=muli(toI(127.f-octave),1<<23);
        F inv;__builtin_memcpy(&inv.v,&bits,sizeof bits);
        F alpha=smooth(1.f,2.f,ratio*inv);
        I k=toI(octave);
        auto second=[&](const float* a){
#ifdef __AVX512F__
            auto values=_mm512_loadu_ps(a);
            F left=_mm512_permutexvar_ps(k,values);
            F right=_mm512_permutexvar_ps(addi(k,ivec(1)),values);
#else
            F left=_mm512_i32gather_ps(a,k,4);
            F right=_mm512_i32gather_ps(a+1,k,4);
#endif
            return mix(left,right,alpha);
        };
        F area=sq(response);
        missing.slope=missing.slope+area*second(grade2);
        missing.height=missing.height+area*second(height2);
    }
};
// Sediment trapping and drainage lower an alpine catchment relative to
// its rising flanks. Set the incision budget from the *fixed spill*
// above the shelf, never from eye altitude. The dry sill and the shelf
// retain both value and slope. The strongest bed derivative is below one.
inline constexpr double subsidence=0.364;
inline double scour(double bed,const basin::Pool& p){
    const double reserve=p.brim-257.;
    if(reserve<=0.||bed<=8047.)return 0.;
    const double t=std::min(1.,(bed-8047.)/reserve);
    return subsidence*reserve*(1.-p.rim)*(t*t*(3.-2.*t));
}
// RockBudget::base is the response of the old relief to another
// metre of substrate. Mobile surface debris has not undergone that
// uplift. Keep negative responses in hollows, where the parent erodes.
struct Settlement {
    F inherited=0,release=0;
    V gradient=V(0);
    static inline float fraction(double base){
        double t=std::clamp(base/RockBudget::uplift,0.,1.);
        return float(base*t*(2.-t));
    }
};
struct Mantle {
    static constexpr double axes[3][3]={{.36,.48,-.80},{-.80,.60,0.},{.48,.64,.60}};
    static constexpr double width=6.25;
    Facet faces[3]{};
    double origin[3]{},w[3]{},dw[3][3]{},raw=0.;
    float interior=0,head=0,reference=0,mass=0,settlement=0,inherited=0;
    int primary=0;

    static inline V basis(int i){return V(float(axes[i][0]),float(axes[i][1]),float(axes[i][2]));}
    template<bool point> double init(double x,double y,double z,double hill,double summit,double ridge){
        double q[3];primary=0;
        for(int i=0;i<3;i++){
            const double* r=axes[i];
            origin[i]=r[0]*x+r[1]*y+r[2]*z;
            q[i]=origin[i]*origin[i]*1.e-14;
            if(q[i]>q[primary])primary=i;
        }
        double gap=q[primary]-std::max(q[(primary+1)%3],q[(primary+2)%3])-.5/width;
        // |d(n_i² - n_j²)/dx| <= 2/R for points on the sphere.
        interior=float(std::max(0.,gap*4.99e6-40.));
        interior*=interior;
        double scale=0.;
        for(int i=0;i<3;i++){
            int u=(i+1)%3,v=(i+2)%3;
            double a=std::clamp(.5+width*(q[i]-q[u]),0.,1.);
            double b=std::clamp(.5+width*(q[i]-q[v]),0.,1.);
            double c=a*a*(3.-2.*a),d=b*b*(3.-2.*b);
            w[i]=c*d;
            // A rooted support and a drainage node stay at one position.
            // A camera's later rays can cross the chart seam.
            if(!point||w[i]>0.)faces[i].init(origin[u],origin[v],summit,ridge,i);
            else{faces[i].raw=0.;for(double& d:dw[i])d=0.;continue;}
            scale+=w[i]*w[i];
            for(int j=0;j<3;j++){
                double g=origin[i]*axes[i][j];
                dw[i][j]=(d*a*(1.-a)*(g-origin[u]*axes[u][j])
                         +c*b*(1.-b)*(g-origin[v]*axes[v][j]))*(width*12.e-14);
            }
        }
        double inv=1./std::sqrt(scale);
        raw=0.;
        for(int i=0;i<3;i++){w[i]*=inv;raw+=w[i]*faces[i].raw;}
        for(int j=0;j<3;j++){
            double g=0.;
            for(int i=0;i<3;i++)g+=dw[i][j]*w[i];
            for(int i=0;i<3;i++)dw[i][j]=inv*(dw[i][j]-w[i]*g);
        }
        double t=std::clamp((hill-8047.)/406.,0.,1.);
        if(drainage){
            RockBudget support(hill-8047.,raw);
            head=float(std::max(0.,hill-8047.));
            reference=float(support.reference);mass=float(support.height);
            settlement=Settlement::fraction(support.base);inherited=float(support.base);
            return support.height;
        }
        return t*t*(3.-2.*t)*(.126*(hill-8047.)+raw);
    }
    Vec support(Vec g,Vec mid,Vec rim,double altitude)const{
        if(altitude<=8047.)return g;
        double t=std::clamp((altitude-8047.)/406.,0.,1.);
        double mask=t*t*(3.-2.*t),gate=t*(1.-t)*(6./406.);
        auto part=[&](int j,double a,double m,double r){
            double slope=drainage?0.:.126*a;
            for(int i=0;i<3;i++)if(w[i]>0.){
                slope+=w[i]*faces[i].partial(axes[(i+1)%3][j],axes[(i+2)%3][j],m,r);
                slope+=dw[i][j]*faces[i].raw;
            }
            if(drainage){
                RockBudget apportioned(altitude-8047.,raw);
                return float(a+apportioned.base*a+apportioned.weight*slope);
            }
            return float(a+mask*slope+gate*a*(.126*(altitude-8047.)+raw));
        };
        return {part(0,g.x,mid.x,rim.x),part(1,g.y,mid.y,rim.y),part(2,g.z,mid.z,rim.z)};
    }

    template<bool grad> inline F change(F h,V dp,F footprint,F mid,F rim,V gm,V gr,V normal,V& slope,F localHeight,
                                       Missing& missing,F exposure,V exposureSlope,Settlement* fine)const{
        F t=sat(h*(1.f/406)),mask=ease(t);
        F profile=0;
        V derivative(0);
        F local[3]={dot(dp,basis(0)),dot(dp,basis(1)),dot(dp,basis(2))};
        F weight[3]={F(0),F(0),F(0)};
        V tilt[3]={V(0),V(0),V(0)};
        if(interior>0.f && all(dot(dp,dp)<interior))weight[primary]=F(1);
        else{
            // Subtract squared face coordinates at the same precision as
            // init(). Rounding each absolute coordinate before squaring
            // would shift the seam even at the observer's own position.
            double q[3];
            F x[3],dq[3],norm=0.f;
            for(int i=0;i<3;i++){
                q[i]=origin[i]*origin[i]*1.e-14;
                F r=local[i]*1.e-7f;
                x[i]=float(origin[i]*1.e-7)+r;
                dq[i]=r*(float(origin[i]*2.e-7)+r);
            }
            for(int i=0;i<3;i++){
                int u=(i+1)%3,v=(i+2)%3;
                F a=sat(float(.5+width*(q[i]-q[u]))+float(width)*(dq[i]-dq[u]));
                F b=sat(float(.5+width*(q[i]-q[v]))+float(width)*(dq[i]-dq[v]));
                F c=ease(a),d=ease(b);
                weight[i]=c*d;
                norm=norm+sq(weight[i]);
                if constexpr(grad){
                    V g=basis(i)*x[i];
                    tilt[i]=((g-basis(u)*x[u])*(d*a*(1.f-a))
                            +(g-basis(v)*x[v])*(c*b*(1.f-b)))*float(width*12.e-7);
                }
            }
            F inv=1.f/sqrtF(norm);
            V g(0);
            for(int i=0;i<3;i++){
                weight[i]=weight[i]*inv;
                if constexpr(grad)g=g+tilt[i]*weight[i];
            }
            if constexpr(grad)for(int i=0;i<3;i++)tilt[i]=(tilt[i]-g*weight[i])*inv;
        }
        // A separable [1 3 3 1]/8 pyramid has variance (4^k-1)/4
        // in native cells along either axis. A square detector of width
        // w has variance w²/12. Match the coarse limits by 1/sqrt(3).
        F widthMetres=drainage?footprint*.577350269f:footprint;
        for(int i=0;i<3;i++)if(any(weight[i]>0.f)){
            int u=(i+1)%3,v=(i+2)%3;
            V active(0);
            F sample=faces[i].change<grad>(local[u],local[v],widthMetres,mid,rim,
                                           basis(u),basis(v),gm,gr,active);
            profile=profile+sample*weight[i];
            if constexpr(grad)derivative=derivative+active*weight[i]+tilt[i]*(drainage?sample+float(faces[i].raw):sample);
        }
        if(drainage){
            F delta=profile;
            if(!all(dot(dp,dp)<interior))for(int i=0;i<3;i++)
                delta=delta+(weight[i]-float(w[i]))*float(faces[i].raw);
            profile=delta+float(raw);
            F positive=hi(0,h),gate=positive/(positive+float(RockBudget::band));
            F area=sq(positive)+64.f;
            F inv=1.f/sqrtF(area+sq(float(RockBudget::protect)*profile));
            F signal=profile*inv,uplift=float(RockBudget::uplift)+signal;
            F base=gate*((2.f-gate)*uplift-sq(positive*inv)*signal);
            if(fine){
                F t=sat(base*(1.f/float(RockBudget::uplift)));
                F take=base*t*(2.f-t);
                fine->inherited=base*exposure;
                fine->release=take*exposure;
                if constexpr(grad){
                    // The curvature of the budget couples the parent rise
                    // and the independent slope of the eroded sheet.
                    F ds=sq(float(RockBudget::protect)*signal);
                    F area=sq(positive*inv);
                    F rise=gate*(2.f-gate-area);
                    F byProfile=inv*(rise*(1.f-ds)+2.f*gate*area*ds);
                    F dg=(1.f-gate)/(positive+float(RockBudget::band));
                    F byHeight=dg*(2.f*(1.f-gate)*uplift-area*signal)-
                         (signal*positive*sq(inv))*(2.f*gate*(1.f-area)+rise);
                    fine->gradient=exposureSlope*take+
                         (normal*byHeight+derivative*byProfile)*(exposure*t*(4.f-3.f*t));
                }
            }
            if constexpr(grad){
                F weight=positive*gate*area*inv*inv*inv;
                slope=normal*base+derivative*weight;
                Unresolved::transport(missing,widthMetres,base*exposure,weight*exposure);
            }
            // Rationalize differences of h^2/(h+b) and of p/sqrt(A)
            // analytically. Otherwise subtracting two kilometre-scale
            // elevations destroys a significant part of a near footprint.
            const float p0=float(raw),b=float(RockBudget::band),protect=float(RockBudget::protect);
            F dh=head>0.f?localHeight:positive;
            F dQ=dh*(1.f-((b*b)/(head+b))/(positive+b));
            F dA=dh*(positive+head)+(protect*protect)*(delta*(profile+p0));
            F dSignal=inv*(delta-((p0*reference*reference)*inv*dA)/(inv+reference));
            return sel(h>0,dQ*(float(RockBudget::uplift)+p0*reference)+positive*gate*dSignal,-mass);
        }
        profile=profile+.126f*h;
        if constexpr(grad){
            F gate=(6.f/406.f)*t*(1.f-t);
            slope=normal*(gate*profile+.126f*mask)+derivative*mask;
        }
        return mask*profile;
    }
};
// The setting is immutable for a worker lifetime. A simulation epoch
// must use the same material projection in collision and all row shards.
inline const bool mantleActive=[]{
    if(drainage)return true;
    const char* gate="1";
    return gate&&gate[0]=='1'&&gate[1]=='\0';
}();
struct Sheet {
    Cartesian legacy{};
    Mantle mantle{};
    template<bool point> double init(double x,double y,double z,double hill,double summit,double ridge){
        if(mantleActive)return mantle.init<point>(x,y,z,hill,summit,ridge);
        return legacy.init(x,y,z,hill,summit,ridge);
    }
    Vec support(Vec g,Vec mid,Vec rim,double altitude)const{
        if(mantleActive)return mantle.support(g,mid,rim,altitude);
        return legacy.support(g,mid,rim,altitude);
    }
    template<bool grad> inline F change(F h,V dp,F footprint,F mid,F rim,V gm,V gr,V normal,V& slope,F localHeight,
                                       Missing& missing,F exposure,V exposureSlope,Settlement* fine)const{
        if(mantleActive)return mantle.change<grad>(h,dp,footprint,mid,rim,gm,gr,normal,slope,localHeight,missing,exposure,exposureSlope,fine);
        return legacy.change<grad>(h,dp,footprint,mid,rim,gm,gr,normal,slope);
    }
};
}
struct Coordinates {
    Legacy legacy;
    incision::Sheet sheet;
    incision::Port port;
    double fraction=0;
    float origin=0;
    template<bool rooting=false> double init(double x,double y,double z,double bed,double summit,double ridge,double modern=-1.){
        if(!incision::ready())return legacy.init(x,y,z,bed,summit,ridge);
        if(modern<0)modern=lithosphere::steer(x,y,z);
        fraction=modern*port.init(x,y,z);
        // A ray may leave its original watershed. A trunk has a single
        // fixed support and only needs the charts with positive weight.
        double old=(rooting&&fraction>=1.)?0.:legacy.init(x,y,z,bed,summit,ridge);
        double fresh=(rooting&&fraction<=0.)?0.:sheet.init<rooting>(x,y,z,bed,summit,ridge);
        double result=fraction>=1.?fresh:fraction<=0.?old:old+fraction*(fresh-old);
        origin=float(result);
        return result;
    }
    Vec support(Vec g,Vec mid,Vec rim,double altitude)const{
        if(fraction<=0.)return legacy.support(g,mid,rim,altitude);
        auto b=sheet.support(g,mid,rim,altitude);
        if(fraction>=1.)return b;
        auto a=legacy.support(g,mid,rim,altitude);
        auto mix=[&](float x,float y){return float(x+fraction*(double(y)-x));};
        return {mix(a.x,b.x),mix(a.y,b.y),mix(a.z,b.z)};
    }
    template<bool grad> inline F change(F start,V dp,F footprint,F mid,F rim,
                                       V gm,V gr,V normal,V& slope,Missing& missing,F modern=1,V dm=V(0),F localHeight=0,incision::Settlement* fine=nullptr)const{
        if(!incision::ready())return legacy.change<grad>(start,dp,footprint,mid,rim,gm,gr,normal,slope);
        F h=start-origin;
        if(!any(h>0))return -origin;
        F w=port.weight<grad>(dp,modern,dm);
        F a=0,b=0,old=0;
        V ga(0),gb(0);
        if(any(w<1)){
            F before=fraction==0.?start:h+legacy.offset;
            old=legacy.change<grad>(before,dp,footprint,mid,rim,gm,gr,normal,ga);
            a=old+legacy.offset;
        }
        if(any(w>0))b=sheet.change<grad>(h,dp,footprint,mid,rim,gm,gr,normal,gb,localHeight,missing,w,dm,fine);
        if(incision::drainage){
            if(fraction>=1.&&!any(w<1)){
                if constexpr(grad)slope=gb;
                return b;
            }
            F delta=b;
            b=b+sheet.mantle.mass;
            if constexpr(grad)slope=sel(w<1,mix(ga,gb,w)+dm*(b-a),gb);
            F difference=sel(w<1,mix(a,b,w),b)-origin;
            return fraction==0.?sel(w>0,difference,old):fraction>=1.?sel(w<1,difference,delta):difference;
        }
        if constexpr(grad)slope=sel(w<1,mix(ga,gb,w)+dm*(b-a),gb);
        F change=sel(w<1,mix(a,b,w),b)-origin;
        return fraction==0.?sel(w>0,change,old):change;
    }
};
