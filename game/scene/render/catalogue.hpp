#pragma once
#include "parts.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include "maps.hpp"

// A magnitude-limited synthetic neighbourhood in parsecs. A point source
// retains its 3-D location, colour, luminosity class and integrated flux.
// The index is conservative over every ray in a full SIMD packet. It is
// independent of pixel alignment, the owner's CPU and the camera chart.
namespace peri::stellar {
constexpr double pi=3.14159265358979323846;
struct Sample {
    Vec direction;
    float parsec;
    float absolute,apparent,temperature,attenuation;
    Vec energy;
    float support;
};
struct RNG {
    uint64_t bits=0x9ca76b15e6948f35ull;
    double uniform(){
        bits^=bits>>12;bits^=bits<<25;bits^=bits>>27;
        return double((bits*2685821657736338717ull)>>11)*0x1p-53;
    }
    double signedUnit(){return 2*uniform()-1;}
    double normal(){return (uniform()+uniform()+uniform()+uniform()-2)*1.7320508075688772;}
};
struct XYZ {
    double x,y,z;
    XYZ operator*(double k)const{return {x*k,y*k,z*k};}
    XYZ operator+(XYZ b)const{return {x+b.x,y+b.y,z+b.z};}
    XYZ cross(XYZ b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    double length()const{return std::sqrt(x*x+y*y+z*z);}
    XYZ unit()const{return *this*(1/length());}
};
struct Census {
    std::vector<Sample> objects;
    // Same physical disc as galaxy.hpp, observer 21 pc above its plane.
    const XYZ pole=XYZ{-.471,1,-.101}.unit();
    const XYZ along=pole.cross(XYZ{.008,.104,1}).unit();
    const XYZ center=along.cross(pole);
    RNG random;
    // Photometric selection is made after distance and extinction. Use
    // mid-band Planck samples relative to the primary's white balance.
    static double colour(double wavelength,double T){
        const double a=1.438776877e7/wavelength;
        return std::expm1(a/5800.)/std::expm1(a/T);
    }
    static constexpr double limit=7.96;
    // Test extinction in SIMD batches of distinct stars. Rejection by
    // the unattenuated magnitude is conservative since tau >= 0. Keep
    // insertion order independent of the worker's SIMD width.
    struct Candidate { XYZ p;double absolute,temp,r; };
    static constexpr int lanes=sizeof(F)/sizeof(float);
    Candidate pending[lanes];
    int countPending=0;
    void accept(const Candidate& c,double integrated){
        const auto& [p,absolute,temp,r]=c;
        const double z=std::abs(p.z)/114.;
        const double dust=1.086*integrated+.00079*std::max(0.,r-1380.)*(z<1e-6?1:-std::expm1(-z)/z);
        const double apparent=absolute+5*std::log10(.1*r)+dust;
        if(apparent>=limit)return;
        const XYZ dir=(center*p.x+along*p.y+pole*p.z)*(1/r);
        const double g=colour(550,temp);
        double red=colour(627,temp)/g*std::exp(.178*dust);
        double blue=colour(462,temp)/g*std::exp(-.30*dust);
        const double magnitude=std::pow(10.,-.4*apparent);
        const double flux=photometry::zero*magnitude/(.2126*red+.7152+.0722*blue);
        const double extent=.0031+.0055*std::min(1.,std::sqrt(magnitude*7.));
        objects.push_back({{float(dir.x),float(dir.y),float(dir.z)},float(r),
            float(absolute),float(apparent),float(temp),float(dust),
            {float(red*flux),float(flux),float(blue*flux)},float(extent)});
    }
    void flush(){
        if(!countPending)return;
        V look(0);
        F reach(0);
        for(int i=0;i<countPending;i++){
            const auto& [p,absolute,temp,r]=pending[i];
            look.x.v[i]=float(-p.x/r);look.y.v[i]=float(p.y/r);look.z.v[i]=float(p.z/r);
            reach.v[i]=float(.001*r);
        }
        const F tau=nearbyDust<false>(look,reach).column;
        for(int i=0;i<countPending;i++)accept(pending[i],tau.v[i]);
        countPending=0;
    }
    void append(XYZ p,double absolute,double temp){
        double r=p.length();
        if(r<1.10||absolute+5*std::log10(.1*r)>=limit)return;
        pending[countPending++]={p,absolute,temp,r};
        if(countPending==lanes)flush();
    }
    IN_AIR Census()
#ifdef PART_AIR
    {
        // Approximate solar-neighbourhood visual luminosity function,
        // per pc^3 per magnitude. Bright bins mix giants and young stars.
        // Generate only the volume observable at the bright edge of a
        // bin. Rejection by vertical scale height precedes extinction.
        objects.reserve(55000);
        for(int m=-5;m<=12;m++){
            const double M=double(m);
            double rho=M<0?.00010*std::exp(1.48*M):M<5?.00010*std::exp(.705*M):.0034*std::exp(.16*(M-5));
            const double radius=10*std::pow(10.,(limit-M+.5)/5);
            const int count=int(4*pi/3*radius*radius*radius*rho+random.uniform());
            for(int j=0;j<count;j++){
                double a=random.uniform()*2*pi,z=random.signedUnit(),r=radius*std::cbrt(random.uniform());
                double h=r*std::sqrt(std::max(0.,1-z*z));
                XYZ p{h*std::cos(a),h*std::sin(a),z*r};
                double mag=m+.5*random.signedUnit();
                bool giant=(mag<2.8&&random.uniform()<(mag< -2?.19:.68));
                double height=giant?(mag< -2?120.:284.):std::clamp(120.+48.*mag,54.,327.);
                if(random.uniform()>=std::exp(-std::abs(p.z+21)/height))continue;
                double kelvin=giant?4450+mag*197+random.normal()*426:
                    5770*std::exp((4.83-mag)*(mag<.5?.163:.105)+random.normal()*.045);
                append(p,mag,std::clamp(kelvin,2820.,39700.));
            }
        }
        // Open associations. A common distance and core radius produce
        // very different angular sizes without a screen-space noise term.
        for(int group=0;group<118;group++){
            const double phi=random.uniform()*2*pi;
            const double r=78+std::sqrt(random.uniform())*1280;
            const XYZ center{r*std::cos(phi),r*std::sin(phi),random.normal()*71-21};
            const double width=.78+4*random.uniform();
            const int n=28+int(295*random.uniform());
            const double turnoff=-4.+random.uniform()*5;
            for(int i=0;i<n;++i){
                XYZ dp{random.normal(),random.normal(),random.normal()};
                const double mag=5.+std::log(.001+random.uniform()*.999)*1.65;
                if(mag<turnoff)continue;
                const double size=width*(.58+1.6*random.uniform());
                append(center+dp*size,mag,5900*std::exp((4.9-mag)*.157));
            }
        }
        flush();
    }
#else
    ;
#endif
};
struct Index {
    static constexpr int side=288, faceSize=side*side, size=6*faceSize;
    // Largest chord from the middle ray to any lane for 1080p, tan=.55.
    static constexpr float reach=.00825f;
    std::vector<uint32_t> offsets,ids;
    static int bin(float x){return std::clamp(int((x+1)*(.5f*side)),0,side-1);}
    static int cell(float x,float y,float z){
        const float ax=std::abs(x),ay=std::abs(y),az=std::abs(z);
        int face=0;
        float u=y,v=z,k=ax;
        if(ay>ax&&ay>=az){face=2+(y<0);u=z;v=x;k=ay;}
        else if(az>ax&&az>ay){face=4+(z<0);u=x;v=y;k=az;}
        else face=x<0;
        return face*faceSize+bin(v/k)*side+bin(u/k);
    }
    template<class Callback> static void visit(const Sample& star,Callback add){
        const auto d=star.direction;
        const float coord[3]={d.x,d.y,d.z};
        const float bound=reach+star.support+.00002f;
        const float radius=bound+1.415f/side;
        for(int axis=0;axis<3;axis++){
            const float k=std::abs(coord[axis]);
            if(k<.577349f-bound)continue;
            const int face=axis*2+(coord[axis]<0);
            const float u=coord[(axis+1)%3]/k,v=coord[(axis+2)%3]/k;
            const float x=bound*(1+std::abs(u))/(k-bound),y=bound*(1+std::abs(v))/(k-bound);
            if(u-x>1||u+x< -1||v-y>1||v+y< -1)continue;
            const int x0=bin(u-x),x1=bin(u+x),y0=bin(v-y),y1=bin(v+y);
            for(int j=y0;j<=y1;j++)for(int i=x0;i<=x1;i++){
                const float a=(i+.5f)*(2.f/side)-1,b=(j+.5f)*(2.f/side)-1;
                const float den=1.f/std::sqrt(1+a*a+b*b);
                const float s=den-k,t=a*den-u*k,w=b*den-v*k;
                if(s*s+t*t+w*w<=radius*radius)add(face*faceSize+j*side+i);
            }
        }
    }
    explicit Index(const std::vector<Sample>& stars):offsets(size+1){
        for(const auto& star:stars)visit(star,[&](int i){offsets[i+1]++;});
        for(int i=0;i<size;i++)offsets[i+1]+=offsets[i];
        ids.resize(offsets.back());
        std::vector<uint32_t> next=offsets;
        for(uint32_t s=0;s<stars.size();s++)visit(stars[s],[&](int i){ids[next[i]++]=s;});
    }
};
// Cardinal cubic B-spline. Translates at integer pixel centres form a
// partition of unity and reproduce the centroid exactly. The point
// source never brightens or fades solely by crossing a pixel boundary.
inline F aperture(F x){
    const F r=absF(x);
    return (cube(hi(0,2-r))-4*cube(hi(0,1-r)))*(1.f/6);
}
struct Detector {
    V forward,side,up;
    float focal=0;
    void prepare(const Camera& c){
        forward=inertial(V(c.forward));
        side=inertial(V(c.right));
        up=inertial(V(c.up));
        focal=.5f*c.h/c.tanHalf;
    }
};
struct Sky {
    Census census;
    Index index{census.objects};
    inline V render(V d,F cone,const Detector* camera=nullptr)const{
        constexpr int lanes=sizeof(F)/sizeof(float),mid=lanes/2;
        const int address=Index::cell(d.x.v[mid],d.y.v[mid],d.z.v[mid]);
        const uint32_t first=index.offsets[address],last=index.offsets[address+1];
        // Directions can spread across many cells at a large lens
        // magnification. Gather a sorted union only in that case.
        const V v=d-V(d.x.v[mid],d.y.v[mid],d.z.v[mid]);
        const float reach=camera?Index::reach-std::max(0.f,2.829f/camera->focal-.0031f):Index::reach;
        if(any(dot(v,v)>sq(F(std::max(0.f,reach)))))return broad(d,cone,camera);
        if(first==last)return V(0);
        return points(d,cone,index.ids.data()+first,index.ids.data()+last,camera);
    }
    __attribute__((noinline)) V broad(V d,F cone,const Detector* camera)const{
        constexpr int lanes=sizeof(F)/sizeof(float);
        std::vector<uint32_t> list;
        int prev=-1;
        for(int i=0;i<lanes;i++){
            int cell=Index::cell(d.x.v[i],d.y.v[i],d.z.v[i]);
            if(cell==prev)continue;
            list.insert(list.end(),index.ids.begin()+index.offsets[cell],index.ids.begin()+index.offsets[cell+1]);
            prev=cell;
        }
        if(list.empty())return V(0);
        std::sort(list.begin(),list.end());
        auto end=std::unique(list.begin(),list.end());
        return points(d,cone,list.data(),list.data()+(end-list.begin()),camera);
    }
    inline V points(V d,F cone,const uint32_t* p,const uint32_t* end,const Detector* camera)const{
        V sum(0);
        for(;p!=end;++p){
            const auto& star=census.objects[*p];
            const V dif=d-V(star.direction);
            const F chord2=dot(dif,dif);
            const float support=camera?std::max(star.support,2.829f/camera->focal):star.support;
            if(!any(chord2<F(support*support)))continue;
            F core;
            if(camera&&camera->focal>245.f){
                // Exact projective offset. Use the source's solid angle
                // throughout its support, including the corner of the lens.
                const V s(star.direction);
                const F front=hi(.00001f,dot(s,camera->forward));
                const F scale=camera->focal/front;
                const V parallel=dif-d*(dot(dif,camera->forward)/hi(.00001f,dot(d,camera->forward)));
                const F x=dot(parallel,camera->side)*scale;
                const F y=dot(parallel,camera->up)*scale;
                core=aperture(x)*aperture(y)*(sq(scale)/front);
            }else{
                // Radial Moffat filter for arbitrary non-raster ray probes.
                const F inv=1/(1.e-8f+sq(1.46f*cone));
                core=(.954929659f*inv)/pow4(1+chord2*inv);
                core=core*smooth(1,.7f,chord2*(1.f/(support*support)));
            }
            // A small fraction lands in the optical scattering wing.
            constexpr float a2=.00145f*.00145f;
            const float inv=1.f/(star.support*star.support);
            const F wing=(a2/float(pi))*(1+a2*inv)*smooth(1,.75f,chord2*inv)/sq(a2+chord2);
            sum=sum+V(star.energy)*(.985f*core+.015f*wing);
        }
        return sum;
    }
};
inline const Sky& field(){
    static const Sky sky;
    return sky;
}
inline V skyLight(V atlas,V d,F pixel,const Detector* eye=nullptr){
    return photometry::diffuse(atlas)+field().render(d,pixel,eye);
}
}
